#include "Media.h"

#include "Log.h"
#include "Util.h"

#include <audiopolicy.h>
#include <endpointvolume.h>
#include <mmdeviceapi.h>
#include <shcore.h>
#include <wincodec.h>

#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Media.Control.h>
#include <winrt/Windows.Storage.Streams.h>

#include <chrono>
#include <cmath>

using winrt::com_ptr;
namespace wmc = winrt::Windows::Media::Control;
namespace wss = winrt::Windows::Storage::Streams;

namespace {

std::string Alnum(const std::string& s) {
  std::string r;
  for (unsigned char c : s)
    if (std::isalnum(c)) r += (char)std::tolower(c);
  return r;
}

bool IsHex16(const std::string& s) {
  if (s.size() != 16) return false;
  for (unsigned char c : s)
    if (!std::isxdigit(c)) return false;
  return true;
}

std::string ExeStem(DWORD pid) {
  std::string name;
  if (HANDLE p = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid)) {
    wchar_t buf[MAX_PATH];
    DWORD size = MAX_PATH;
    if (QueryFullProcessImageNameW(p, 0, buf, &size)) {
      std::wstring w(buf, size);
      w = w.substr(w.find_last_of(L"\\/") + 1);
      if (w.size() > 4 && _wcsicmp(w.c_str() + w.size() - 4, L".exe") == 0) w.resize(w.size() - 4);
      name = Narrow(w);
    }
    CloseHandle(p);
  }
  return name;
}

// Does the program `stem` (exe name without .exe) belong to the media session `id`?
bool Matches(const std::string& id, const std::string& stem) {
  const std::string s = Alnum(stem);
  if (s.size() < 3) return false;
  if (IsHex16(id)) return s == "firefox";  // Firefox reports a hash as its id
  std::string i = ToLower(id);
  if (i.size() > 4 && i.compare(i.size() - 4, 4, ".exe") == 0) i.resize(i.size() - 4);
  return Alnum(i).find(s) != std::string::npos;
}

bool DecodeCover(const wss::IRandomAccessStream& ras, std::vector<uint8_t>& out, int& w, int& h) {
  com_ptr<IStream> stream;
  if (FAILED(CreateStreamOverRandomAccessStream(winrt::get_unknown(ras), IID_PPV_ARGS(stream.put())))) return false;
  com_ptr<IWICImagingFactory> f;
  if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(f.put()))))
    return false;
  com_ptr<IWICBitmapDecoder> dec;
  com_ptr<IWICBitmapFrameDecode> frame;
  if (FAILED(f->CreateDecoderFromStream(stream.get(), nullptr, WICDecodeMetadataCacheOnLoad, dec.put())) ||
      FAILED(dec->GetFrame(0, frame.put())))
    return false;
  UINT fw = 0, fh = 0;
  frame->GetSize(&fw, &fh);
  if (!fw || !fh) return false;
  com_ptr<IWICBitmapSource> src = frame;
  constexpr UINT kMax = 360;  // plenty for the panel, keeps the texture small
  if (std::max(fw, fh) > kMax) {
    const double k = (double)kMax / std::max(fw, fh);
    const UINT nw = std::max<UINT>(1, (UINT)std::lround(fw * k)), nh = std::max<UINT>(1, (UINT)std::lround(fh * k));
    com_ptr<IWICBitmapScaler> sc;
    if (FAILED(f->CreateBitmapScaler(sc.put())) ||
        FAILED(sc->Initialize(frame.get(), nw, nh, WICBitmapInterpolationModeFant)))
      return false;
    src = sc;
    fw = nw;
    fh = nh;
  }
  com_ptr<IWICFormatConverter> conv;
  if (FAILED(f->CreateFormatConverter(conv.put())) ||
      FAILED(conv->Initialize(src.get(), GUID_WICPixelFormat32bppRGBA, WICBitmapDitherTypeNone, nullptr, 0,
                              WICBitmapPaletteTypeCustom)))
    return false;
  out.resize((size_t)fw * fh * 4);
  if (FAILED(conv->CopyPixels(nullptr, fw * 4, (UINT)out.size(), out.data()))) return false;
  w = (int)fw;
  h = (int)fh;
  return true;
}

}  // namespace

std::string MediaAppName(const std::string& id) {
  const std::string l = ToLower(id);
  struct Known {
    const char* part;
    const char* name;
  };
  static const Known known[] = {
      {"youtube-music", "YouTube Music"}, {"youtubemusic", "YouTube Music"}, {"youtube music", "YouTube Music"},
      {"spotify", "Spotify"},            {"msedge", "Edge"},               {"chrome", "Chrome"},
      {"firefox", "Firefox"},            {"opera", "Opera"},               {"brave", "Brave"},
      {"vivaldi", "Vivaldi"},            {"applemusic", "Apple Music"},    {"itunes", "iTunes"},
      {"zunemusic", "Media Player"},     {"tidal", "TIDAL"},               {"deezer", "Deezer"},
      {"amazon", "Amazon Music"},        {"vlc", "VLC"},                   {"foobar", "foobar2000"},
      {"musicbee", "MusicBee"},          {"winamp", "Winamp"},             {"aimp", "AIMP"},
  };
  for (const auto& k : known)
    if (l.find(k.part) != std::string::npos) return k.name;
  if (IsHex16(id)) return "Firefox";
  std::string s = id;
  if (const auto bang = s.find('!'); bang != std::string::npos) {  // packaged app: "Publisher.App_hash!Id"
    s = s.substr(0, bang);
    s = s.substr(0, s.find('_'));
    if (const auto dot = s.find_last_of('.'); dot != std::string::npos) s = s.substr(dot + 1);
  }
  if (s.size() > 4 && ToLower(s.substr(s.size() - 4)) == ".exe") s.resize(s.size() - 4);
  return s.empty() ? id : s;
}

// ---------------------------------------------------------------------------- remote

void MediaRemote::Start() {
  if (thread_.joinable()) return;
  quit_ = false;
  thread_ = std::thread([this] { Run(); });
}

void MediaRemote::Stop() {
  if (!thread_.joinable()) return;
  {
    std::lock_guard lock(mutex_);
    quit_ = true;
  }
  cv_.notify_all();
  thread_.join();
}

void MediaRemote::SetActive(bool on) {
  {
    std::lock_guard lock(mutex_);
    if (active_ == on) return;
    active_ = on;
    wake_ = true;
  }
  cv_.notify_all();
}

void MediaRemote::SetPreferred(const std::string& id) {
  {
    std::lock_guard lock(mutex_);
    preferred_ = id;
    wake_ = true;
  }
  cv_.notify_all();
}

void MediaRemote::Send(Action a) {
  {
    std::lock_guard lock(mutex_);
    actions_.push_back(a);
  }
  cv_.notify_all();
}

MediaInfo MediaRemote::Get() const {
  std::lock_guard lock(mutex_);
  return info_;
}

bool MediaRemote::TakeCover(uint64_t& version, std::vector<uint8_t>& rgba, int& w, int& h) const {
  std::lock_guard lock(mutex_);
  if (version == info_.coverVersion) return false;
  version = info_.coverVersion;
  rgba = cover_;
  w = coverW_;
  h = coverH_;
  return true;
}

void MediaRemote::Run() {
  winrt::init_apartment(winrt::apartment_type::multi_threaded);
  wmc::GlobalSystemMediaTransportControlsSessionManager mgr{nullptr};
  double nextManagerTry = 0;
  std::string coverKey;  // id + title + artist + album of the cover we have
  int coverTries = 0;    // browsers often send the picture a moment after the title
  uint64_t coverCounter = 0;

  for (;;) {
    std::vector<Action> actions;
    std::string preferred;
    {
      std::unique_lock lock(mutex_);
      cv_.wait_for(lock, std::chrono::milliseconds(active_ ? 400 : 1000),
                   [&] { return quit_ || wake_ || !actions_.empty(); });
      if (quit_) break;
      wake_ = false;
      actions.swap(actions_);
      preferred = preferred_;
      if (!active_) continue;
    }

    MediaInfo info;
    std::vector<uint8_t> cover;
    int cw = 0, ch = 0;
    bool coverChanged = false;
    try {
      if (!mgr && NowSeconds() >= nextManagerTry) {
        nextManagerTry = NowSeconds() + 5.0;
        mgr = wmc::GlobalSystemMediaTransportControlsSessionManager::RequestAsync().get();
        Log("media sessions available");
      }
      if (mgr) {
        info.ready = true;
        std::vector<wmc::GlobalSystemMediaTransportControlsSession> list;
        for (const auto& s : mgr.GetSessions()) {
          const std::string id = Narrow(std::wstring(s.SourceAppUserModelId()));
          if (ToLower(id).find("edwebradio") != std::string::npos) continue;  // ourselves
          MediaSource src{id, MediaAppName(id), false};
          try {
            src.playing = s.GetPlaybackInfo().PlaybackStatus() ==
                          wmc::GlobalSystemMediaTransportControlsSessionPlaybackStatus::Playing;
          } catch (...) {
          }
          info.sources.push_back(src);
          list.push_back(s);
        }
        // which one: the chosen program, else the one that plays (Windows' current one first), else Windows' pick
        int pick = -1;
        if (!preferred.empty())
          for (size_t i = 0; i < info.sources.size(); ++i)
            if (info.sources[i].id == preferred) pick = (int)i;
        std::string currentId;
        if (auto cur = mgr.GetCurrentSession()) currentId = Narrow(std::wstring(cur.SourceAppUserModelId()));
        if (pick < 0 && preferred.empty()) {
          for (size_t i = 0; i < info.sources.size() && pick < 0; ++i)
            if (info.sources[i].playing && info.sources[i].id == currentId) pick = (int)i;
          for (size_t i = 0; i < info.sources.size() && pick < 0; ++i)
            if (info.sources[i].playing) pick = (int)i;
          for (size_t i = 0; i < info.sources.size() && pick < 0; ++i)
            if (info.sources[i].id == currentId) pick = (int)i;
          if (pick < 0 && !info.sources.empty()) pick = 0;
        }
        if (pick >= 0) {
          auto s = list[pick];
          for (Action a : actions) {
            try {
              switch (a) {
                case Action::PlayPause: s.TryTogglePlayPauseAsync().get(); break;
                case Action::Play: s.TryPlayAsync().get(); break;
                case Action::Pause: s.TryPauseAsync().get(); break;
                case Action::Next: s.TrySkipNextAsync().get(); break;
                case Action::Prev: s.TrySkipPreviousAsync().get(); break;
              }
            } catch (...) {
            }
          }
          info.has = true;
          info.id = info.sources[pick].id;
          info.app = info.sources[pick].app;
          using PS = wmc::GlobalSystemMediaTransportControlsSessionPlaybackStatus;
          const auto pb = s.GetPlaybackInfo();
          switch (pb.PlaybackStatus()) {
            case PS::Playing: info.status = MediaInfo::Status::Playing; break;
            case PS::Paused: info.status = MediaInfo::Status::Paused; break;
            case PS::Changing:
            case PS::Opened: info.status = MediaInfo::Status::Changing; break;
            default: info.status = MediaInfo::Status::Stopped; break;
          }
          const auto controls = pb.Controls();
          info.canPlayPause = controls.IsPlayPauseToggleEnabled() || controls.IsPlayEnabled() || controls.IsPauseEnabled();
          info.canNext = controls.IsNextEnabled();
          info.canPrev = controls.IsPreviousEnabled();
          try {
            const auto tl = s.GetTimelineProperties();
            const double end = std::chrono::duration<double>(tl.EndTime() - tl.StartTime()).count();
            double pos = std::chrono::duration<double>(tl.Position() - tl.StartTime()).count();
            if (info.status == MediaInfo::Status::Playing) {
              const auto since = winrt::clock::now() - tl.LastUpdatedTime();
              const double age = std::chrono::duration<double>(since).count();
              if (age > 0 && age < 3600) pos += age;
            }
            if (end > 1) {
              info.duration = end;
              info.position = std::clamp(pos, 0.0, end);
            }
          } catch (...) {
          }
          info.sampledAt = NowSeconds();

          const auto props = s.TryGetMediaPropertiesAsync().get();
          if (props) {
            info.title = Narrow(std::wstring(props.Title()));
            info.artist = Narrow(std::wstring(props.Artist()));
            info.album = Narrow(std::wstring(props.AlbumTitle()));
            if (info.artist.empty()) info.artist = Narrow(std::wstring(props.AlbumArtist()));
            const std::string key = info.id + "\n" + info.title + "\n" + info.artist + "\n" + info.album;
            if (key != coverKey) {
              coverKey = key;
              coverTries = 0;
              coverChanged = true;  // new track: drop the old picture at once
            }
            if (coverChanged || (coverTries > 0 && coverTries < 12)) {
              ++coverTries;
              if (const auto thumb = props.Thumbnail()) {
                try {
                  const auto stream = thumb.OpenReadAsync().get();
                  if (DecodeCover(stream, cover, cw, ch)) {
                    coverTries = 99;  // done
                    coverChanged = true;
                  }
                } catch (...) {
                }
              }
            }
          }
        } else {
          if (!coverKey.empty()) coverChanged = true;
          coverKey.clear();
        }
      }
    } catch (const winrt::hresult_error& e) {
      Log("media sessions: %s", Narrow(std::wstring(e.message())).c_str());
      mgr = nullptr;
      info = MediaInfo{};
    } catch (...) {
      mgr = nullptr;
      info = MediaInfo{};
    }

    std::lock_guard lock(mutex_);
    if (coverChanged) {
      cover_ = std::move(cover);
      coverW_ = cw;
      coverH_ = ch;
      ++coverCounter;
    }
    info.coverVersion = cover_.empty() ? 0 : coverCounter;
    info_ = std::move(info);
  }
}

// ---------------------------------------------------------------------------- volume

void MediaVolume::Release() {
  for (auto& s : sessions_) {
    s.volume->Release();
    if (s.meter) s.meter->Release();
  }
  sessions_.clear();
}

void MediaVolume::Scan() {
  Release();
  if (id_.empty()) return;
  com_ptr<IMMDeviceEnumerator> en;
  if (FAILED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, IID_PPV_ARGS(en.put())))) return;
  com_ptr<IMMDeviceCollection> devices;
  if (FAILED(en->EnumAudioEndpoints(eRender, DEVICE_STATE_ACTIVE, devices.put()))) return;
  UINT count = 0;
  devices->GetCount(&count);
  const DWORD self = GetCurrentProcessId();
  std::vector<std::pair<DWORD, bool>> checked;  // pid -> matches
  for (UINT i = 0; i < count; ++i) {
    com_ptr<IMMDevice> dev;
    com_ptr<IAudioSessionManager2> mgr;
    com_ptr<IAudioSessionEnumerator> list;
    if (FAILED(devices->Item(i, dev.put())) ||
        FAILED(dev->Activate(__uuidof(IAudioSessionManager2), CLSCTX_ALL, nullptr, mgr.put_void())) ||
        FAILED(mgr->GetSessionEnumerator(list.put())))
      continue;
    int n = 0;
    list->GetCount(&n);
    for (int k = 0; k < n; ++k) {
      com_ptr<IAudioSessionControl> ctl;
      if (FAILED(list->GetSession(k, ctl.put()))) continue;
      auto ctl2 = ctl.try_as<IAudioSessionControl2>();
      DWORD pid = 0;
      if (!ctl2 || FAILED(ctl2->GetProcessId(&pid)) || pid == 0 || pid == self) continue;
      bool match = false, known = false;
      for (const auto& [p, m] : checked)
        if (p == pid) {
          match = m;
          known = true;
        }
      if (!known) {
        match = Matches(id_, ExeStem(pid));
        checked.push_back({pid, match});
      }
      if (!match) continue;
      auto vol = ctl.try_as<ISimpleAudioVolume>();
      if (!vol) continue;
      auto meter = ctl.try_as<IAudioMeterInformation>();
      sessions_.push_back({vol.detach(), meter ? meter.detach() : nullptr});
    }
  }
}

void MediaVolume::Update(const std::string& id) {
  const double now = NowSeconds();
  if (id != id_) {
    Restore();
    id_ = id;
    base_ = -1;
    nextScan_ = 0;
  }
  if (now >= nextScan_) {
    nextScan_ = now + 2.0;
    Scan();
    if (gain_ < 1.0f) Write();  // new sessions (a new tab) get the lowered level too
  }
  // not lowered: follow changes made in the Windows mixer or in the program itself
  if (gain_ >= 1.0f && !sessions_.empty()) {
    float v = 0;
    BOOL m = FALSE;
    if (SUCCEEDED(sessions_[0].volume->GetMasterVolume(&v))) base_ = (int)std::lround(v * 100);
    if (SUCCEEDED(sessions_[0].volume->GetMute(&m))) muted_ = m != FALSE;
  } else if (sessions_.empty() && gain_ >= 1.0f) {
    base_ = -1;
  }
}

void MediaVolume::Write() {
  if (base_ < 0) return;
  const float v = std::clamp(base_ / 100.0f * gain_, 0.0f, 1.0f);
  for (auto& s : sessions_) s.volume->SetMasterVolume(v, nullptr);
}

void MediaVolume::SetVolume(int v) {
  base_ = std::clamp(v, 0, 100);
  if (muted_ && v > 0) SetMuted(false);
  Write();
}

void MediaVolume::SetMuted(bool m) {
  muted_ = m;
  for (auto& s : sessions_) s.volume->SetMute(m, nullptr);
}

void MediaVolume::ApplyDuck(float gain) {
  const float g = gain >= 0.996f ? 1.0f : gain;
  if (g == gain_ || (g < 1.0f && std::abs(g - gain_) < 0.004f)) return;
  gain_ = g;
  Write();
}

void MediaVolume::Restore() {
  if (gain_ < 1.0f) {
    gain_ = 1.0f;
    Write();
  }
}

void MediaVolume::Peaks(float& l, float& r) const {
  l = r = 0;
  for (const auto& s : sessions_) {
    if (!s.meter) continue;
    UINT ch = 0;
    float peaks[8]{};
    if (FAILED(s.meter->GetMeteringChannelCount(&ch)) || ch == 0) continue;
    ch = std::min<UINT>(ch, 8);
    if (FAILED(s.meter->GetChannelsPeakValues(ch, peaks))) continue;
    l = std::max(l, peaks[0]);
    r = std::max(r, ch > 1 ? peaks[1] : peaks[0]);
  }
}
