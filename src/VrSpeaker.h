#pragma once

#include <windows.h>

#include <cstdint>
#include <string>

// The "loudspeaker" in VR: a window of ED Overlay Board (usually just a picture) that is moved around in
// the cockpit with the controllers. The board's layer publishes where the head and its windows are in the
// shared memory "Local\EDOverlayBoard.Poses.v1" (PoseIpc.h in that project).
namespace vr {

struct Offset {  // metres, seen from the head: +x = right, +y = up, -z = ahead
  float x = 0, y = 0, z = 0;
};

// NoGame: VR is not running, or ED Overlay Board is too old. NoHead: the headset is not tracked right now.
enum class Speaker { NoGame, NoWindow, NoHead, Found };

class SpeakerReader {
 public:
  SpeakerReader() = default;
  SpeakerReader(const SpeakerReader&) = delete;
  SpeakerReader& operator=(const SpeakerReader&) = delete;
  ~SpeakerReader();
  // windowName "" = the first window with "lautsprecher" or "speaker" in its name; `out` is only set with Found
  Speaker Read(const std::string& windowName, Offset& out);

 private:
  HANDLE mapping_ = nullptr;
  const uint8_t* view_ = nullptr;
  uint64_t nextTry_ = 0;
};

// Lower-case name of an overlay window: is it a loudspeaker?
bool IsSpeakerName(const std::string& lowerName);

}  // namespace vr
