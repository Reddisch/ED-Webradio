#include "VrSpeaker.h"

#include "Util.h"

#include <cstddef>
#include <cstring>

namespace vr {

namespace {

constexpr uint32_t kMagic = 0x534F5045, kVersion = 1;
constexpr int kMaxWindows = 16;

struct Entry {
  char name[64];
  uint32_t active, shown;
  float position[3];
  float orientation[4];
  float width, height;
  uint32_t reserved;
};
struct State {
  uint32_t magic, version;
  LONG sequence;
  uint32_t count;
  uint64_t heartbeat;
  uint32_t headValid, reserved0;
  float headPosition[3];
  float headOrientation[4];  // quaternion x, y, z, w
  uint32_t reserved1;
  Entry windows[kMaxWindows];
};
static_assert(sizeof(Entry) == 112 && sizeof(State) == 64 + 112 * kMaxWindows, "layout given by PoseIpc.h");

// v rotated by the inverse of the unit quaternion q: from the cockpit into the head's own axes
Offset InverseRotate(const float q[4], const Offset& v) {
  const float x = -q[0], y = -q[1], z = -q[2], w = q[3];
  const Offset t{2 * (y * v.z - z * v.y), 2 * (z * v.x - x * v.z), 2 * (x * v.y - y * v.x)};
  return {v.x + w * t.x + y * t.z - z * t.y, v.y + w * t.y + z * t.x - x * t.z, v.z + w * t.z + x * t.y - y * t.x};
}

}  // namespace

bool IsSpeakerName(const std::string& lowerName) {
  return lowerName.find("lautsprecher") != std::string::npos || lowerName.find("speaker") != std::string::npos;
}

SpeakerReader::~SpeakerReader() {
  if (view_) UnmapViewOfFile(view_);
  if (mapping_) CloseHandle(mapping_);
}

Speaker SpeakerReader::Read(const std::string& windowName, Offset& out) {
  if (!view_) {
    const uint64_t now = GetTickCount64();
    if (now < nextTry_) return Speaker::NoGame;
    nextTry_ = now + 1000;
    mapping_ = OpenFileMappingW(FILE_MAP_READ, FALSE, L"Local\\EDOverlayBoard.Poses.v1");
    if (!mapping_) return Speaker::NoGame;
    view_ = static_cast<const uint8_t*>(MapViewOfFile(mapping_, FILE_MAP_READ, 0, 0, sizeof(State)));
    if (!view_) {
      CloseHandle(mapping_);
      mapping_ = nullptr;
      return Speaker::NoGame;
    }
    // the mapping stays open: it lives on across game restarts
  }
  State s{};
  const auto* sequence = reinterpret_cast<const volatile LONG*>(view_ + offsetof(State, sequence));
  bool ok = false;
  for (int attempt = 0; attempt < 8 && !ok; ++attempt) {  // a write may be in progress: read again
    const LONG before = *sequence;
    MemoryBarrier();
    if (before & 1) {
      YieldProcessor();
      continue;
    }
    memcpy(&s, view_, sizeof(s));
    MemoryBarrier();
    ok = *sequence == before;
  }
  if (!ok || s.magic != kMagic || s.version != kVersion) return Speaker::NoGame;
  if (s.heartbeat == 0 || GetTickCount64() - s.heartbeat > 1000) return Speaker::NoGame;

  const std::string wanted = ToLower(Trim(windowName));
  for (const Entry& e : s.windows) {
    if (!e.active) continue;
    const std::string name = ToLower(Trim(std::string(e.name, strnlen(e.name, sizeof(e.name)))));
    if (wanted.empty() ? !IsSpeakerName(name) : name != wanted) continue;
    if (!s.headValid) return Speaker::NoHead;
    out = InverseRotate(s.headOrientation,
                        {e.position[0] - s.headPosition[0], e.position[1] - s.headPosition[1],
                         e.position[2] - s.headPosition[2]});
    return Speaker::Found;
  }
  return Speaker::NoWindow;
}

}  // namespace vr
