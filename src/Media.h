#pragma once
// "Player" mode: remote control for other music programs (YouTube Music in the browser or as an app,
// Spotify, Media Player ...) through the Windows media sessions - the same ones the Windows media
// overlay shows - plus their per-program volume in the Windows volume mixer.

#include <windows.h>

#include <condition_variable>
#include <cstdint>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

struct IAudioMeterInformation;
struct ISimpleAudioVolume;

struct MediaSource {
  std::string id;   // AppUserModelId reported by the program
  std::string app;  // display name ("YouTube Music", "Chrome", ...)
  bool playing = false;
};

struct MediaInfo {
  enum class Status { None, Stopped, Paused, Playing, Changing };
  bool ready = false;  // the Windows media session manager is available
  bool has = false;    // a program is being controlled
  std::string id, app, title, artist, album;
  Status status = Status::None;
  bool canPlayPause = false, canNext = false, canPrev = false;
  double position = 0, duration = 0;  // seconds; duration 0 = unknown
  double sampledAt = 0;               // NowSeconds() of `position`
  uint64_t coverVersion = 0;          // changes with each new cover (0 = none)
  std::vector<MediaSource> sources;   // all programs with a media session
  bool Playing() const { return has && status == Status::Playing; }
};

// Talks to the Windows media sessions on its own (MTA) thread; the UI thread only reads snapshots.
class MediaRemote {
 public:
  enum class Action { PlayPause, Play, Pause, Next, Prev };
  ~MediaRemote() { Stop(); }
  void Start();
  void Stop();
  void SetActive(bool on);                    // inactive: no polling
  void SetPreferred(const std::string& id);   // "" = automatic (what plays right now)
  void Send(Action a);
  MediaInfo Get() const;
  // Copies the cover if it differs from `version`; false if unchanged. Empty pixels = no cover.
  bool TakeCover(uint64_t& version, std::vector<uint8_t>& rgba, int& w, int& h) const;

 private:
  void Run();
  std::thread thread_;
  mutable std::mutex mutex_;
  std::condition_variable cv_;
  bool quit_ = false, active_ = false, wake_ = false;
  std::string preferred_;
  std::vector<Action> actions_;
  MediaInfo info_;
  std::vector<uint8_t> cover_;
  int coverW_ = 0, coverH_ = 0;
};

// Volume of the controlled program in the Windows volume mixer (all its audio sessions). With a
// browser this is the whole browser, all tabs.
class MediaVolume {
 public:
  ~MediaVolume() { Release(); }
  void Update(const std::string& id);  // follow the program; rescans every 2 s
  bool Found() const { return !sessions_.empty(); }
  int Volume() const { return base_ < 0 ? 0 : base_; }  // 0..100, the level without ducking
  bool Muted() const { return muted_; }
  void SetVolume(int v);
  void SetMuted(bool m);
  void ApplyDuck(float gain);  // 1 = not lowered
  void Restore();              // undo the ducking (leaving the player mode, exit)
  void Peaks(float& l, float& r) const;

 private:
  struct Session {
    ISimpleAudioVolume* volume;
    IAudioMeterInformation* meter;
  };
  void Scan();
  void Release();
  void Write();
  std::vector<Session> sessions_;
  std::string id_;
  double nextScan_ = 0;
  int base_ = -1;
  bool muted_ = false;
  float gain_ = 1.0f;
};

std::string MediaAppName(const std::string& id);
