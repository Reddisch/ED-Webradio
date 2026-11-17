#include "Hotkeys.h"

#include "Log.h"
#include "Util.h"

#include <vector>

namespace {

struct KeyName {
  const char* name;
  UINT vk;
};

const std::vector<KeyName>& Keys() {
  static const std::vector<KeyName> keys = [] {
    std::vector<KeyName> k = {
        {"Numpad0", VK_NUMPAD0}, {"Numpad1", VK_NUMPAD1}, {"Numpad2", VK_NUMPAD2}, {"Numpad3", VK_NUMPAD3},
        {"Numpad4", VK_NUMPAD4}, {"Numpad5", VK_NUMPAD5}, {"Numpad6", VK_NUMPAD6}, {"Numpad7", VK_NUMPAD7},
        {"Numpad8", VK_NUMPAD8}, {"Numpad9", VK_NUMPAD9}, {"NumpadAdd", VK_ADD}, {"NumpadSubtract", VK_SUBTRACT},
        {"NumpadMultiply", VK_MULTIPLY}, {"NumpadDivide", VK_DIVIDE}, {"NumpadDecimal", VK_DECIMAL},
        {"Home", VK_HOME}, {"End", VK_END}, {"PageUp", VK_PRIOR}, {"PageDown", VK_NEXT}, {"Insert", VK_INSERT},
        {"Delete", VK_DELETE}, {"Pause", VK_PAUSE}, {"ScrollLock", VK_SCROLL}, {"Up", VK_UP}, {"Down", VK_DOWN},
        {"Left", VK_LEFT}, {"Right", VK_RIGHT}, {"Space", VK_SPACE}, {"Enter", VK_RETURN}, {"Tab", VK_TAB},
        {"Backspace", VK_BACK},
    };
    static char names[26 + 10 + 24][4];
    int n = 0;
    for (char c = 'A'; c <= 'Z'; ++c, ++n) {
      names[n][0] = c;
      names[n][1] = 0;
      k.push_back({names[n], (UINT)c});
    }
    for (char c = '0'; c <= '9'; ++c, ++n) {
      names[n][0] = c;
      names[n][1] = 0;
      k.push_back({names[n], (UINT)c});
    }
    for (int f = 1; f <= 24; ++f, ++n) {
      snprintf(names[n], sizeof(names[n]), "F%d", f);
      k.push_back({names[n], (UINT)(VK_F1 + f - 1)});
    }
    return k;
  }();
  return keys;
}

}  // namespace

bool IsModifierKey(UINT vk) {
  switch (vk) {
    case VK_SHIFT: case VK_LSHIFT: case VK_RSHIFT:
    case VK_CONTROL: case VK_LCONTROL: case VK_RCONTROL:
    case VK_MENU: case VK_LMENU: case VK_RMENU:
    case VK_LWIN: case VK_RWIN:
      return true;
    default:
      return false;
  }
}

bool ParseHotkey(const std::string& text, UINT& modifiers, UINT& vk) {
  modifiers = 0;
  vk = 0;
  size_t start = 0;
  const std::string t = Trim(text);
  if (t.empty()) return false;
  while (start <= t.size()) {
    size_t plus = t.find('+', start);
    if (plus == start && plus + 1 == t.size()) plus = std::string::npos;  // key "+" itself is not supported
    std::string part = ToLower(Trim(t.substr(start, plus == std::string::npos ? std::string::npos : plus - start)));
    if (part == "ctrl" || part == "control") {
      modifiers |= MOD_CONTROL;
    } else if (part == "alt") {
      modifiers |= MOD_ALT;
    } else if (part == "shift") {
      modifiers |= MOD_SHIFT;
    } else if (part == "win") {
      modifiers |= MOD_WIN;
    } else {
      if (vk) return false;
      for (const auto& k : Keys())
        if (ToLower(k.name) == part) vk = k.vk;
      if (!vk) return false;
    }
    if (plus == std::string::npos) break;
    start = plus + 1;
  }
  return vk != 0;
}

std::string FormatHotkey(UINT modifiers, UINT vk) {
  const char* name = nullptr;
  for (const auto& k : Keys())
    if (k.vk == vk) name = k.name;
  if (!name) return {};
  std::string s;
  if (modifiers & MOD_CONTROL) s += "Ctrl+";
  if (modifiers & MOD_ALT) s += "Alt+";
  if (modifiers & MOD_SHIFT) s += "Shift+";
  if (modifiers & MOD_WIN) s += "Win+";
  return s + name;
}

void Hotkeys::Clear() {
  if (hwnd_)
    for (const auto& [id, st] : state_)
      if (st == State::Ok) UnregisterHotKey(hwnd_, id);
  state_.clear();
}

void Hotkeys::Apply(HWND hwnd, const std::map<std::string, std::string>& keys) {
  Clear();
  hwnd_ = hwnd;
  for (int c = (int)Cmd::PlayStop; c < (int)Cmd::Count; ++c) {
    auto it = keys.find(CmdConfigName((Cmd)c));
    if (it == keys.end() || Trim(it->second).empty()) continue;
    UINT mods = 0, vk = 0;
    if (!ParseHotkey(it->second, mods, vk)) {
      state_[c] = State::Invalid;
      Log("hotkey %s: cannot parse '%s'", CmdConfigName((Cmd)c), it->second.c_str());
      continue;
    }
    const bool repeat = (Cmd)c == Cmd::VolUp || (Cmd)c == Cmd::VolDown;
    if (RegisterHotKey(hwnd, c, mods | (repeat ? 0 : MOD_NOREPEAT), vk)) {
      state_[c] = State::Ok;
    } else {
      state_[c] = State::Taken;
      Log("hotkey %s '%s': already used by another program", CmdConfigName((Cmd)c), it->second.c_str());
    }
  }
}

Hotkeys::State Hotkeys::Get(Cmd c) const {
  auto it = state_.find((int)c);
  return it == state_.end() ? State::None : it->second;
}
