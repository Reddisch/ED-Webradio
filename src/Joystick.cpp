#include "Joystick.h"

#include "Util.h"
#include "VrSpeaker.h"

#include <mmsystem.h>

#include <cmath>
#include <limits>

namespace joy {

namespace {

constexpr const char* kAxisNames[kAxes] = {"X", "Y", "Z", "R", "U", "V"};
constexpr double kNever = std::numeric_limits<double>::max();
constexpr float kAxisPressed = 0.5f;  // deflection that counts as "pressed"
constexpr float kAxisLearn = 0.6f;    // movement needed to learn an axis

double AngleDiff(double a, double b) { return std::abs(std::fmod(a - b + 540.0, 360.0) - 180.0); }

std::wstring ProcessName(DWORD pid) {
  HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
  if (!h) return {};
  wchar_t buf[MAX_PATH];
  DWORD size = MAX_PATH;
  std::wstring name;
  if (QueryFullProcessImageNameW(h, 0, buf, &size)) {
    name.assign(buf, size);
    name = name.substr(name.find_last_of(L"\\/") + 1);
    for (auto& c : name) c = (wchar_t)towlower(c);
  }
  CloseHandle(h);
  return name;
}

bool IsGameWindow(HWND hwnd) {
  if (!hwnd) return false;
  DWORD pid = 0;
  GetWindowThreadProcessId(hwnd, &pid);
  static HWND lastHwnd = nullptr;  // asked every frame: remember the last answer
  static DWORD lastPid = 0;
  static bool lastResult = false;
  if (hwnd != lastHwnd || pid != lastPid) {
    lastHwnd = hwnd;
    lastPid = pid;
    lastResult = ProcessName(pid) == L"elitedangerous64.exe";
  }
  return lastResult;
}

// The product name Windows shows in the game controller settings.
std::string OemName(WORD vid, WORD pid) {
  wchar_t key[160];
  swprintf_s(key, L"System\\CurrentControlSet\\Control\\MediaProperties\\PrivateProperties\\Joystick\\OEM\\VID_%04X&PID_%04X",
             vid, pid);
  for (HKEY root : {HKEY_CURRENT_USER, HKEY_LOCAL_MACHINE}) {
    wchar_t value[260];
    DWORD size = sizeof(value);
    if (RegGetValueW(root, key, L"OEMName", RRF_RT_REG_SZ, nullptr, value, &size) == ERROR_SUCCESS)
      return Narrow(value);
  }
  return {};
}

}  // namespace

// ---------------------------------------------------------------------------- bindings

const char* KindName(Binding::Kind k) {
  switch (k) {
    case Binding::Kind::Pov: return "pov";
    case Binding::Kind::Button: return "button";
    case Binding::Kind::Axis: return "axis";
    default: return "";
  }
}

Binding::Kind KindFromName(const std::string& s) {
  if (s == "pov") return Binding::Kind::Pov;
  if (s == "button") return Binding::Kind::Button;
  if (s == "axis") return Binding::Kind::Axis;
  return Binding::Kind::None;
}

std::string Binding::Label(const char* buttonWord, const char* axisWord) const {
  std::string what;
  switch (kind) {
    case Kind::Pov: {
      const char* arrow = value == 0 ? "↑" : value == 90 ? "→" : value == 180 ? "↓" : value == 270 ? "←" : "?";
      what = std::string("Hat ") + arrow;
      break;
    }
    case Kind::Button: what = std::string(buttonWord) + " " + std::to_string(value); break;
    case Kind::Axis:
      what = std::string(axisWord) + " " + kAxisNames[std::clamp(value / 2, 0, kAxes - 1)] + (value & 1 ? "+" : "−");
      break;
    default: return {};
  }
  return what + "  ·  " + (name.empty() ? "Joystick " + std::to_string(device + 1) : name);
}

bool Pressed(const Binding& b, const Snapshots& snaps) {
  const auto it = snaps.find(b.device);
  if (it == snaps.end()) return false;
  const Snapshot& s = it->second;
  switch (b.kind) {
    case Binding::Kind::Button: return b.value >= 1 && b.value <= 32 && (s.buttons >> (b.value - 1) & 1);
    case Binding::Kind::Pov: return s.pov >= 0 && AngleDiff(s.pov / 100.0, b.value) < 22.5;  // diagonals: neither
    case Binding::Kind::Axis: {
      const int axis = b.value / 2;
      if (axis < 0 || axis >= kAxes || !(s.axisMask >> axis & 1)) return false;
      return b.value & 1 ? s.axes[axis] > kAxisPressed : s.axes[axis] < -kAxisPressed;
    }
    default: return false;
  }
}

bool DetectNew(const Snapshots& baseline, const Snapshots& current, Binding& out) {
  for (const auto& [device, s] : current) {
    const auto it = baseline.find(device);
    const Snapshot before = it != baseline.end() ? it->second : Snapshot{};
    if (const uint32_t fresh = s.buttons & ~before.buttons) {
      int n = 1;
      while (!(fresh >> (n - 1) & 1)) ++n;
      out = {Binding::Kind::Button, n, device, {}};
      return true;
    }
    if (s.pov >= 0 && before.pov < 0) {
      out = {Binding::Kind::Pov, (int)std::lround(s.pov / 100.0 / 90.0) * 90 % 360, device, {}};
      return true;
    }
    if (it == baseline.end()) continue;  // axes: only relative to a known rest position
    for (int a = 0; a < kAxes; ++a) {
      if (!(s.axisMask >> a & 1)) continue;
      if (std::abs(s.axes[a] - before.axes[a]) > kAxisLearn && std::abs(s.axes[a]) > kAxisLearn) {
        out = {Binding::Kind::Axis, a * 2 + (s.axes[a] > 0 ? 1 : 0), device, {}};
        return true;
      }
    }
  }
  return false;
}

void StillHeld(Snapshots& baseline, const Snapshots& current) {
  for (const auto& [device, s] : current) {
    auto it = baseline.find(device);
    if (it == baseline.end()) {  // new device: its current state is the rest position
      baseline[device] = s;
      continue;
    }
    it->second.buttons &= s.buttons;
    if (s.pov < 0) it->second.pov = -1;
    // axes keep their rest position from the start of learning
  }
}

// ------------------------------------------------------------------------------ reader

const Reader::Caps& Reader::GetCaps(int device) {
  auto it = caps_.find(device);
  if (it != caps_.end()) return it->second;
  Caps c;
  JOYCAPSW jc{};
  if (joyGetDevCapsW(device, &jc, sizeof(jc)) == JOYERR_NOERROR) {
    c.ok = true;
    c.name = OemName(jc.wMid, jc.wPid);
    if (c.name.empty()) c.name = Narrow(jc.szPname);
    c.pov = (jc.wCaps & JOYCAPS_HASPOV) != 0;
    const UINT mins[kAxes] = {jc.wXmin, jc.wYmin, jc.wZmin, jc.wRmin, jc.wUmin, jc.wVmin};
    const UINT maxs[kAxes] = {jc.wXmax, jc.wYmax, jc.wZmax, jc.wRmax, jc.wUmax, jc.wVmax};
    const bool has[kAxes] = {true, true, (jc.wCaps & JOYCAPS_HASZ) != 0, (jc.wCaps & JOYCAPS_HASR) != 0,
                             (jc.wCaps & JOYCAPS_HASU) != 0, (jc.wCaps & JOYCAPS_HASV) != 0};
    for (int a = 0; a < kAxes; ++a) {
      c.min[a] = mins[a];
      c.max[a] = maxs[a];
      if (has[a] && maxs[a] > mins[a]) c.mask |= 1u << a;
    }
  }
  if (c.name.empty()) c.name = "Joystick " + std::to_string(device + 1);
  return caps_[device] = c;
}

bool Reader::Read(int device, Snapshot& out) {
  if (device < 0 || device >= 16) return false;
  JOYINFOEX info{};
  info.dwSize = sizeof(info);
  info.dwFlags = JOY_RETURNALL | JOY_RETURNPOVCTS;
  if (joyGetPosEx(device, &info) != JOYERR_NOERROR) return false;
  const Caps& c = GetCaps(device);
  out = Snapshot{};
  out.pov = info.dwPOV < 36000 ? (int)info.dwPOV : -1;  // 0xFFFF = centered
  out.buttons = info.dwButtons;
  out.axisMask = c.mask;
  const DWORD pos[kAxes] = {info.dwXpos, info.dwYpos, info.dwZpos, info.dwRpos, info.dwUpos, info.dwVpos};
  for (int a = 0; a < kAxes; ++a)
    if (c.mask >> a & 1)
      out.axes[a] = std::clamp((float)((double)pos[a] - c.min[a]) / (float)(c.max[a] - c.min[a]) * 2.0f - 1.0f, -1.0f, 1.0f);
  return true;
}

void Reader::Scan() {
  const uint64_t now = GetTickCount64();
  if (scannedAt_ && now - scannedAt_ < 2000) return;
  scannedAt_ = now;
  present_.clear();
  const int n = std::min<int>(joyGetNumDevs(), 16);
  for (int d = 0; d < n; ++d) {
    JOYINFOEX info{};
    info.dwSize = sizeof(info);
    info.dwFlags = JOY_RETURNBUTTONS;
    if (joyGetPosEx(d, &info) == JOYERR_NOERROR) {
      present_.push_back(d);
    } else {
      caps_.erase(d);  // a different device may show up under this id later
    }
  }
}

Snapshots Reader::ReadAll() {
  Scan();
  Snapshots r;
  for (int d : present_) {
    Snapshot s;
    if (Read(d, s)) r[d] = s;
  }
  return r;
}

Snapshots Reader::ReadFor(const std::vector<Binding>& bindings) {
  Snapshots r;
  for (const auto& b : bindings) {
    if (!b.Valid() || r.count(b.device)) continue;
    Snapshot s;
    if (Read(b.device, s)) r[b.device] = s;
  }
  return r;
}

std::string Reader::Name(int device) { return GetCaps(device).name; }
bool Reader::HasPov(int device) { return GetCaps(device).pov; }

int Reader::Count() {
  Scan();
  return (int)present_.size();
}

void Reader::Resolve(std::vector<Binding*> bindings) {
  scannedAt_ = 0;
  Scan();
  for (Binding* b : bindings) {
    if (!b->Valid() || b->name.empty()) continue;
    const bool here = std::find(present_.begin(), present_.end(), b->device) != present_.end();
    if (here && Name(b->device) == b->name) continue;
    for (int d : present_)
      if (Name(d) == b->name) {
        b->device = d;
        break;
      }
  }
}

// ---------------------------------------------------------------------------- repeater

std::vector<int> Repeater::Update(const std::vector<int>& pressed, const std::vector<int>& repeating, double now) {
  constexpr double kDelay = 0.45, kRate = 0.16;
  std::vector<int> fired;
  for (int a : pressed) {
    const bool repeats = std::find(repeating.begin(), repeating.end(), a) != repeating.end();
    auto it = held_.find(a);
    if (it == held_.end()) {
      fired.push_back(a);
      held_[a] = repeats ? now + kDelay : kNever;
    } else if (now >= it->second) {
      fired.push_back(a);
      it->second = now + kRate;
    }
  }
  Release(pressed);
  return fired;
}

void Repeater::Track(const std::vector<int>& pressed) {
  for (int a : pressed) held_.emplace(a, kNever);
  Release(pressed);
}

void Repeater::Release(const std::vector<int>& pressed) {
  for (auto it = held_.begin(); it != held_.end();)
    it = std::find(pressed.begin(), pressed.end(), it->first) == pressed.end() ? held_.erase(it) : std::next(it);
}

// -------------------------------------------------------------------------------- gaze

namespace {
constexpr uint32_t kGazeMagic = 0x5A41474F, kGazeVersion = 1;
constexpr int kGazeMax = 16, kGazeHeader = 24, kGazeEntry = 80;
constexpr size_t kGazeSize = kGazeHeader + kGazeEntry * kGazeMax;
}  // namespace

GazeReader::~GazeReader() {
  if (view_) UnmapViewOfFile(view_);
  if (mapping_) CloseHandle(mapping_);
}

Gaze GazeReader::State(const std::string& windowName) {
  if (!view_) {
    const uint64_t now = GetTickCount64();
    if (now < nextTry_) return Gaze::NoGame;
    nextTry_ = now + 2000;
    mapping_ = OpenFileMappingW(FILE_MAP_READ, FALSE, L"Local\\EDOverlayBoard.Gaze.v1");
    if (!mapping_) return Gaze::NoGame;  // the game (with the layer) has not run yet
    view_ = static_cast<const uint8_t*>(MapViewOfFile(mapping_, FILE_MAP_READ, 0, 0, kGazeSize));
    if (!view_) {
      CloseHandle(mapping_);
      mapping_ = nullptr;
      return Gaze::NoGame;
    }
    // the mapping stays open: it lives on across game restarts
  }
  uint8_t data[kGazeSize];
  bool ok = false;
  for (int attempt = 0; attempt < 4 && !ok; ++attempt) {  // a write may be in progress: read again
    const LONG before = *reinterpret_cast<const volatile LONG*>(view_ + 8);
    MemoryBarrier();
    if (before & 1) continue;
    memcpy(data, view_, kGazeSize);
    MemoryBarrier();
    ok = *reinterpret_cast<const volatile LONG*>(view_ + 8) == before;
  }
  if (!ok) return Gaze::NoGame;
  uint32_t magic, version, count;
  uint64_t heartbeat;
  memcpy(&magic, data, 4);
  memcpy(&version, data + 4, 4);
  memcpy(&count, data + 12, 4);
  memcpy(&heartbeat, data + 16, 8);
  if (magic != kGazeMagic || version != kGazeVersion) return Gaze::NoGame;
  if (heartbeat == 0 || GetTickCount64() - heartbeat > 1000) return Gaze::NoGame;

  const std::string wanted = ToLower(Trim(windowName));
  bool found = false;
  for (int i = 0; i < std::min<int>(count, kGazeMax); ++i) {
    const uint8_t* e = data + kGazeHeader + i * kGazeEntry;
    uint32_t active, looked;
    memcpy(&active, e + 64, 4);
    memcpy(&looked, e + 72, 4);
    if (!active) continue;
    const std::string name = ToLower(Trim(std::string(reinterpret_cast<const char*>(e), strnlen((const char*)e, 64))));
    // a loudspeaker picture (VrSpeaker.h) named e.g. "Radio speaker" is not the radio's window
    if (wanted.empty() ? name.find("radio") == std::string::npos || vr::IsSpeakerName(name) : name != wanted) continue;
    found = true;
    if (looked) return Gaze::Looking;
  }
  return found ? Gaze::NotLooking : Gaze::NoWindow;
}

// ------------------------------------------------------------------------------- focus

FocusPolicy::Step FocusPolicy::Update(bool looking, double now) {
  if (looking) {
    awaySince_ = -1;
    if (lookingSince_ < 0) lookingSince_ = now;
    return now - lookingSince_ >= dwell_ ? Step::Take : Step::None;
  }
  lookingSince_ = -1;
  if (awaySince_ < 0) awaySince_ = now;
  return now - awaySince_ >= grace_ ? Step::GiveBack : Step::None;
}

bool FocusSwitcher::GameInFront() { return IsGameWindow(GetForegroundWindow()); }

bool FocusSwitcher::OursInFront() {
  HWND fg = GetForegroundWindow();
  DWORD pid = 0;
  if (fg) GetWindowThreadProcessId(fg, &pid);
  return fg && pid == GetCurrentProcessId();
}

// Windows only lets the foreground program hand the focus on, so the thread input is attached to the
// foreground thread for the switch (no simulated key presses that Elite could see).
bool FocusSwitcher::Activate(HWND hwnd) {
  HWND front = GetForegroundWindow();
  if (front == hwnd) return true;
  const DWORD own = GetCurrentThreadId();
  const DWORD frontThread = front ? GetWindowThreadProcessId(front, nullptr) : 0;
  const bool attached = frontThread && frontThread != own && AttachThreadInput(own, frontThread, TRUE);
  BringWindowToTop(hwnd);
  SetForegroundWindow(hwnd);
  if (attached) AttachThreadInput(own, frontThread, FALSE);
  return GetForegroundWindow() == hwnd;
}

bool FocusSwitcher::Take(HWND ours) {
  if (Holding() || !ours || !GameInFront()) return false;
  HWND game = GetForegroundWindow();
  if (Activate(ours)) {
    game_ = game;
    failed_ = false;
    return true;
  }
  failed_ = true;
  return false;
}

void FocusSwitcher::GiveBack() {
  HWND game = game_;
  game_ = nullptr;
  failed_ = false;
  // only if the focus is still with us (the user may have moved on)
  if (game && IsWindow(game) && OursInFront()) Activate(game);
}

void FocusSwitcher::Check() {
  if (Holding() && !OursInFront()) game_ = nullptr;
}

}  // namespace joy
