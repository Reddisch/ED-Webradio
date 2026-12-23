#include "Player.h"

#include "Log.h"
#include "Util.h"

#include <audiopolicy.h>
#include <cmath>
#include <endpointvolume.h>
#include <mmdeviceapi.h>
#include <SystemMediaTransportControlsInterop.h>

#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Media.Core.h>

using namespace winrt;
using namespace winrt::Windows::Media;
using namespace winrt::Windows::Media::Playback;

bool Player::Init(HWND hwnd) {
  hwnd_ = hwnd;
  try {
    player_ = MediaPlayer();
    player_.AudioCategory(MediaPlayerAudioCategory::Media);
    player_.CommandManager().IsEnabled(false);  // we drive the media overlay ourselves (per window)
    player_.AutoPlay(true);
    player_.MediaFailed([this](MediaPlayer const&, MediaPlayerFailedEventArgs const& a) {
      if (spatialActive_) return;
      std::string msg = Narrow(std::wstring(a.ErrorMessage()));
      const HRESULT hr = a.ExtendedErrorCode();
      Failure f = Failure::Other;
      switch (a.Error()) {
        case MediaPlayerError::NetworkError: f = Failure::Network; break;
        case MediaPlayerError::DecodingError:
        case MediaPlayerError::SourceNotSupported: f = Failure::Format; break;
        default: break;
      }
      {
        std::lock_guard lock(mutex_);
        char buf[32];
        snprintf(buf, sizeof(buf), "0x%08lX", (unsigned long)hr);
        error_ = msg.empty() ? std::string(buf) : Trim(msg) + " (" + buf + ")";
      }
      Log("media failed: error %d, %s", (int)a.Error(), error_.c_str());
      failure_ = f;
      state_ = State::Idle;
      PostMessageW(hwnd_, WM_APP_PLAYER, 1, 0);
    });
    player_.MediaEnded([this](MediaPlayer const&, auto&&) {
      if (spatialActive_) return;
      Log("media ended");
      state_ = State::Idle;
      PostMessageW(hwnd_, WM_APP_PLAYER, 2, 0);
    });
    player_.PlaybackSession().PlaybackStateChanged([this](MediaPlaybackSession const& s, auto&&) {
      if (spatialActive_) return;
      State st = State::Idle;
      switch (s.PlaybackState()) {
        case MediaPlaybackState::Opening: st = State::Opening; break;
        case MediaPlaybackState::Buffering: st = State::Buffering; break;
        case MediaPlaybackState::Playing: st = State::Playing; break;
        default: break;
      }
      state_ = st;
      PostMessageW(hwnd_, WM_APP_PLAYER, 0, 0);
    });
    player_.PlaybackSession().BufferingProgressChanged(
        [this](MediaPlaybackSession const& s, auto&&) { buffering_ = (float)s.BufferingProgress(); });
  } catch (const hresult_error& e) {
    Log("MediaPlayer: %s", Narrow(std::wstring(e.message())).c_str());
    return false;
  }

  try {
    auto interop = get_activation_factory<SystemMediaTransportControls, ISystemMediaTransportControlsInterop>();
    check_hresult(interop->GetForWindow(hwnd, guid_of<SystemMediaTransportControls>(), put_abi(smtc_)));
    smtc_.IsEnabled(true);
    smtc_.IsPlayEnabled(true);
    smtc_.IsPauseEnabled(true);
    smtc_.IsStopEnabled(true);
    smtc_.IsNextEnabled(true);
    smtc_.IsPreviousEnabled(true);
    smtc_.PlaybackStatus(MediaPlaybackStatus::Stopped);
    smtc_.ButtonPressed([hwnd](SystemMediaTransportControls const&,
                               SystemMediaTransportControlsButtonPressedEventArgs const& a) {
      PostMessageW(hwnd, WM_APP_SMTC, (WPARAM)a.Button(), 0);
    });
  } catch (const hresult_error& e) {
    Log("media overlay not available: %s", Narrow(std::wstring(e.message())).c_str());
    smtc_ = nullptr;
  }
  return true;
}

void Player::Shutdown() {
  spatial_.Shutdown();
  try {
    if (player_) {
      player_.Pause();
      player_.Source(nullptr);
      player_.Close();
    }
    if (smtc_) smtc_.IsEnabled(false);
  } catch (...) {
  }
  player_ = nullptr;
  smtc_ = nullptr;
}

void Player::Play(const std::string& url) {
  if (!player_) return;
  failure_ = Failure::None;
  buffering_ = 0;
  {
    std::lock_guard lock(mutex_);
    error_.clear();
  }
  spatialActive_ = spatialWanted_;
  if (spatialWanted_) {
    PlaySpatial(url);
    return;
  }
  try {
    state_ = State::Opening;
    auto source = Core::MediaSource::CreateFromUri(Windows::Foundation::Uri(Widen(url)));
    player_.Source(MediaPlaybackItem(source));
    player_.Play();
  } catch (const hresult_error& e) {
    std::lock_guard lock(mutex_);
    error_ = Narrow(std::wstring(e.message()));
    failure_ = Failure::Other;
    state_ = State::Idle;
    Log("play %s: %s", url.c_str(), error_.c_str());
    PostMessageW(hwnd_, WM_APP_PLAYER, 1, 0);
  }
}

void Player::PlaySpatial(const std::string& url) {
  state_ = State::Opening;
  spatial_.Play(url, [this](SpatialPlayer::Event e, const std::string& detail) {
    using E = SpatialPlayer::Event;
    if (e == E::Playing || e == E::Buffering) {
      state_ = e == E::Playing ? State::Playing : State::Buffering;
      PostMessageW(hwnd_, WM_APP_PLAYER, 0, 0);
      return;
    }
    Log("spatial: %s", detail.c_str());
    {
      std::lock_guard lock(mutex_);
      error_ = detail;
    }
    switch (e) {
      case E::NetworkError: failure_ = Failure::Network; break;
      case E::FormatError: failure_ = Failure::Format; break;
      case E::DeviceError: failure_ = Failure::Spatial; break;
      case E::OtherError: failure_ = Failure::Other; break;
      default: break;
    }
    state_ = State::Idle;
    PostMessageW(hwnd_, WM_APP_PLAYER, e == E::Ended ? 2 : 1, 0);
  });
}

void Player::SetSpatial(bool on, const SpatialParams& p) {
  spatialWanted_ = on;
  spatial_.SetParams(p);
}

bool Player::SpatialLevels(float& left, float& right) const {
  if (!spatialActive_) return false;
  spatial_.Levels(left, right);
  return true;
}

void Player::Stop() {
  spatial_.Stop();
  if (!player_) return;
  try {
    player_.Pause();
    player_.Source(nullptr);
  } catch (...) {
  }
  state_ = State::Idle;
}

void Player::SetVolume(float percent, bool muted) {
  if (!player_) return;
  // perceived loudness: a slight curve makes the lower half of the bar more useful
  const double v = std::pow(std::clamp(percent, 0.0f, 100.0f) / 100.0, 1.6);
  player_.Volume(v);
  player_.IsMuted(muted);
  spatial_.SetGain(muted ? 0.0 : v);
}

std::string Player::LastError() const {
  std::lock_guard lock(mutex_);
  return error_;
}

void Player::SetMediaInfo(const std::string& title, const std::string& artist, bool playing) {
  if (!smtc_) return;
  try {
    if ((int)playing != smtcPlaying_) {
      smtcPlaying_ = playing;
      smtc_.PlaybackStatus(playing ? MediaPlaybackStatus::Playing : MediaPlaybackStatus::Stopped);
    }
    if (title != smtcTitle_ || artist != smtcArtist_) {
      smtcTitle_ = title;
      smtcArtist_ = artist;
      auto du = smtc_.DisplayUpdater();
      du.Type(MediaPlaybackType::Music);
      du.MusicProperties().Title(Widen(title));
      du.MusicProperties().Artist(Widen(artist));
      du.Update();
    }
  } catch (...) {
  }
}

void Player::SetOverlayEnabled(bool on) {
  if (!smtc_) return;
  try {
    smtc_.IsEnabled(on);
    smtcPlaying_ = -1;
    smtcTitle_.clear();
  } catch (...) {
  }
}

// ---------------------------------------------------------------------------

AudioMeter::~AudioMeter() { Release(); }

void AudioMeter::Release() {
  for (auto* m : meters_) m->Release();
  meters_.clear();
}

void AudioMeter::Scan() {
  Release();
  com_ptr<IMMDeviceEnumerator> en;
  if (FAILED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, IID_PPV_ARGS(en.put())))) return;
  com_ptr<IMMDeviceCollection> devices;
  if (FAILED(en->EnumAudioEndpoints(eRender, DEVICE_STATE_ACTIVE, devices.put()))) return;
  UINT count = 0;
  devices->GetCount(&count);
  const DWORD self = GetCurrentProcessId();
  for (UINT i = 0; i < count; ++i) {
    com_ptr<IMMDevice> dev;
    com_ptr<IAudioSessionManager2> mgr;
    com_ptr<IAudioSessionEnumerator> sessions;
    if (FAILED(devices->Item(i, dev.put())) ||
        FAILED(dev->Activate(__uuidof(IAudioSessionManager2), CLSCTX_ALL, nullptr, mgr.put_void())) ||
        FAILED(mgr->GetSessionEnumerator(sessions.put())))
      continue;
    int n = 0;
    sessions->GetCount(&n);
    for (int k = 0; k < n; ++k) {
      com_ptr<IAudioSessionControl> ctl;
      if (FAILED(sessions->GetSession(k, ctl.put()))) continue;
      auto ctl2 = ctl.try_as<IAudioSessionControl2>();
      DWORD pid = 0;
      if (!ctl2 || FAILED(ctl2->GetProcessId(&pid)) || pid != self) continue;
      if (auto meter = ctl.try_as<IAudioMeterInformation>()) meters_.push_back(meter.detach());
    }
  }
}

void AudioMeter::Update(bool playing, const float* levels) {
  const double now = NowSeconds();
  if (playing && !levels && now >= nextScan_) {
    Scan();
    nextScan_ = now + (meters_.empty() ? 1.0 : 5.0);  // the session appears shortly after playback starts
  }
  float l = 0, r = 0;
  if (playing && levels) {
    l = levels[0];
    r = levels[1];
  } else if (playing) {
    for (auto* m : meters_) {
      UINT ch = 0;
      float peaks[8]{};
      if (FAILED(m->GetMeteringChannelCount(&ch)) || ch == 0) continue;
      ch = std::min<UINT>(ch, 8);
      if (FAILED(m->GetChannelsPeakValues(ch, peaks))) continue;
      l = std::max(l, peaks[0]);
      r = std::max(r, ch > 1 ? peaks[1] : peaks[0]);
    }
  }
  // fast attack, slow release
  left_ = l > left_ ? l : left_ * 0.88f + l * 0.12f;
  right_ = r > right_ ? r : right_ * 0.88f + r * 0.12f;
}
