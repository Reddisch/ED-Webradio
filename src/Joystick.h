#pragma once
// Joystick and gaze input for the VR window (ported from "ED Road to Riches", vr_input.py).
//
// * Joystick: the WinMM joystick API - one POV hat, 32 buttons and 6 axes per device. A coolie hat
//   that reports as four buttons instead of a POV hat can be learned the same way.
// * Gaze: ED Overlay Board's layer publishes which overlay window the user is looking at in the
//   shared memory "Local\EDOverlayBoard.Gaze.v1" (GazeIpc.h in that project).
// * Focus: Windows hands joystick input to every program, but Elite ignores it while it is not the
//   foreground window. While the VR window is looked at, the focus is moved to it (and back after).

#include <windows.h>

#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace joy {

constexpr int kAxes = 6;  // X, Y, Z, R, U, V

struct Binding {
  enum class Kind { None, Pov, Button, Axis };
  Kind kind = Kind::None;
  int value = 0;     // Pov: 0/90/180/270 degrees, Button: 1-based number, Axis: axis * 2 + (1 = positive)
  int device = -1;   // WinMM joystick id
  std::string name;  // device name, to find the device again when its id changes
  bool Valid() const { return kind != Kind::None && device >= 0; }
  std::string Label(const char* buttonWord, const char* axisWord) const;  // "Hat ↑ · T.Flight Hotas X"
};

const char* KindName(Binding::Kind k);  // "pov", "button", "axis" (config.json)
Binding::Kind KindFromName(const std::string& s);

struct Snapshot {
  int pov = -1;           // hundredths of a degree, -1 = centered
  uint32_t buttons = 0;   // bit 0 = button 1
  float axes[kAxes]{};    // -1 .. 1
  uint32_t axisMask = 0;  // axes the device has
};
using Snapshots = std::map<int, Snapshot>;  // device id -> state (only devices that answered)

class Reader {
 public:
  bool Read(int device, Snapshot& out);
  Snapshots ReadAll();               // all connected devices (the list is refreshed every 2 s)
  Snapshots ReadFor(const std::vector<Binding>& bindings);
  std::string Name(int device);
  bool HasPov(int device);
  int Count();
  // A device got a different id (replugged, reboot): find it again by name.
  void Resolve(std::vector<Binding*> bindings);

 private:
  struct Caps {
    bool ok = false;
    std::string name;
    bool pov = false;
    uint32_t min[kAxes]{}, max[kAxes]{};
    uint32_t mask = 0;
  };
  const Caps& GetCaps(int device);
  void Scan();
  std::map<int, Caps> caps_;
  std::vector<int> present_;
  uint64_t scannedAt_ = 0;
};

bool Pressed(const Binding& b, const Snapshots& snaps);
// The first button / hat direction / axis direction pressed since `baseline`.
bool DetectNew(const Snapshots& baseline, const Snapshots& current, Binding& out);
// Shrink a learning baseline to what is still held, so a released input can be learned.
void StillHeld(Snapshots& baseline, const Snapshots& current);

// Turns held inputs into actions: once on press, then auto-repeat (if wanted).
// Track() is used while the window is not looked at: inputs pressed meanwhile count as already held,
// so e.g. a hat held while flying never changes the station when the gaze arrives.
class Repeater {
 public:
  std::vector<int> Update(const std::vector<int>& pressed, const std::vector<int>& repeating, double now);
  void Track(const std::vector<int>& pressed);
  void Reset() { held_.clear(); }

 private:
  void Release(const std::vector<int>& pressed);
  std::map<int, double> held_;  // action -> next repeat time (huge = no repeat)
};

enum class Gaze { NoGame, NoWindow, NotLooking, Looking };

class GazeReader {
 public:
  ~GazeReader();
  // windowName: name of the window in ED Overlay Board; empty = any name containing "radio"
  Gaze State(const std::string& windowName);

 private:
  HANDLE mapping_ = nullptr;
  const uint8_t* view_ = nullptr;
  uint64_t nextTry_ = 0;
};

// When to take the focus from the game and when to give it back (no Windows calls).
// Looked at for `dwell` seconds -> take; looked away for `grace` seconds -> give back.
class FocusPolicy {
 public:
  enum class Step { None, Take, GiveBack };
  Step Update(bool looking, double now);

 private:
  double dwell_ = 0.5, grace_ = 0.3;
  double lookingSince_ = -1, awaySince_ = -1;
};

// Moves the keyboard / joystick focus between Elite Dangerous and the VR window.
class FocusSwitcher {
 public:
  bool Holding() const { return game_ != nullptr; }
  bool Failed() const { return failed_; }
  bool GameInFront();
  bool Take(HWND ours);  // false if the game is not in front or Windows refused
  void GiveBack();
  void Check();  // forget the game window when the focus went elsewhere meanwhile (alt-tab, click)

 private:
  bool Activate(HWND hwnd);
  bool OursInFront();
  HWND game_ = nullptr;
  bool failed_ = false;
};

}  // namespace joy
