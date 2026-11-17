#pragma once

#include "Config.h"

#include <windows.h>

#include <map>
#include <string>

// "Ctrl+Alt+P" <-> modifiers + virtual key
bool ParseHotkey(const std::string& text, UINT& modifiers, UINT& vk);
std::string FormatHotkey(UINT modifiers, UINT vk);  // empty if the key has no name
bool IsModifierKey(UINT vk);

// System-wide hotkeys (RegisterHotKey): work while the game has the focus. WM_HOTKEY wParam = (int)Cmd.
class Hotkeys {
 public:
  enum class State { None, Ok, Invalid, Taken };
  void Apply(HWND hwnd, const std::map<std::string, std::string>& keys);
  void Clear();
  State Get(Cmd c) const;

 private:
  HWND hwnd_ = nullptr;
  std::map<int, State> state_;
};
