#pragma once

#include <functional>
#include <memory>
#include <string>

// Where the radio sounds from in the spatial mode, relative to the listener's head.
struct SpatialParams {
  float azimuth = 30.0f;    // degrees, 0 = ahead, + = right, +-180 = behind
  float elevation = 30.0f;  // degrees, + = above
  float distance = 1.0f;    // metres, 1 = full level
  bool cabin = true;        // short reverb and a small-loudspeaker filter
  // Follow a window of ED Overlay Board in VR (see VrSpeaker.h): the sound then stays at its place in the
  // cockpit when the head moves. The values above apply while there is no such window.
  bool vrSpeaker = true;
  std::string vrWindow;  // its name, "" = any name containing "lautsprecher" or "speaker"
  bool operator==(const SpatialParams&) const = default;
};

// Plays a stream as a positional sound source over headphones: Windows' AudioGraph decodes it (same
// formats as MediaPlayer), mixes it down to mono and renders it with a head-related transfer function.
// Every stream has a worker thread of its own that owns all audio objects; the methods never block.
class SpatialPlayer {
 public:
  enum class Event { Buffering, Playing, Ended, NetworkError, FormatError, DeviceError, OtherError };
  // called on the worker thread; never again for a stream once Stop() has returned
  using Callback = std::function<void(Event, const std::string& detail)>;

  ~SpatialPlayer() { Stop(); }
  void Play(const std::string& url, Callback cb);
  void Stop();
  void Shutdown();  // Stop() and wait a moment until the audio objects are gone
  void Levels(float& left, float& right) const;  // of the stream, independent of the volume
  void SetGain(double gain);
  void SetParams(const SpatialParams& p);

 private:
  struct Session;
  static void Run(std::shared_ptr<Session> s);
  std::shared_ptr<Session> session_;
  std::shared_ptr<Session> last_;
  double gain_ = 1.0;
  SpatialParams params_;
};
