#pragma once

#include <windows.h>

#include <winrt/Windows.Media.h>
#include <winrt/Windows.Media.Playback.h>

#include <atomic>
#include <mutex>
#include <string>
#include <vector>

struct IAudioMeterInformation;

constexpr UINT WM_APP_PLAYER = WM_APP + 1;  // wParam: 0 = state changed, 1 = failed, 2 = ended
constexpr UINT WM_APP_SMTC = WM_APP + 2;    // wParam: SystemMediaTransportControlsButton

// Stream playback with the Windows media engine (MP3, AAC, HLS, ...) plus the Windows media
// overlay / media keys (SystemMediaTransportControls).
class Player {
 public:
  enum class State { Idle, Opening, Buffering, Playing };
  enum class Failure { None, Network, Format, Other };

  bool Init(HWND hwnd);
  void Shutdown();
  void Play(const std::string& url);
  void Stop();
  void SetVolume(float percent, bool muted);  // percent of the volume bar (0..100)

  State GetState() const { return state_.load(); }
  float BufferProgress() const { return buffering_.load(); }
  Failure LastFailure() const { return failure_.load(); }
  std::string LastError() const;

  // Windows media overlay (also reacts to the keyboard's media keys)
  void SetMediaInfo(const std::string& title, const std::string& artist, bool playing);
  // off in the player mode: the media keys / overlay then go straight to the controlled program
  void SetOverlayEnabled(bool on);

 private:
  HWND hwnd_ = nullptr;
  winrt::Windows::Media::Playback::MediaPlayer player_{nullptr};
  winrt::Windows::Media::SystemMediaTransportControls smtc_{nullptr};
  std::atomic<State> state_{State::Idle};
  std::atomic<float> buffering_{0.0f};
  std::atomic<Failure> failure_{Failure::None};
  mutable std::mutex mutex_;
  std::string error_;
  std::string smtcTitle_, smtcArtist_;
  int smtcPlaying_ = -1;
};

// Peak levels of this program's own audio output (for the signal display).
class AudioMeter {
 public:
  ~AudioMeter();
  void Update(bool playing);
  float Left() const { return left_; }
  float Right() const { return right_; }

 private:
  void Scan();
  void Release();
  std::vector<IAudioMeterInformation*> meters_;
  double nextScan_ = 0;
  float left_ = 0, right_ = 0;
};
