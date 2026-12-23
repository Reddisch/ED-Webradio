#pragma once

#include "Joystick.h"
#include "SpatialPlayer.h"

#include <map>
#include <string>
#include <vector>

struct Station {
  std::string name;
  std::string url;
  std::string genre;    // free text / tags
  std::string country;  // country code
  std::string codec;
  int bitrate = 0;
  std::string homepage;
  std::string uuid;  // radio-browser.info station id (search results)
};

// Hotkey actions (also used for remote commands and media keys)
enum class Cmd : int { PlayStop = 1, Next, Prev, VolUp, VolDown, Mute, Play, Stop, Count };
const char* CmdConfigName(Cmd c);  // "playStop", ...

struct Settings {
  std::string language;  // "de", "en", "" = Windows display language
  int volume = 60;       // 0..100
  bool muted = false;
  float hud[3] = {1.0f, 0.46f, 0.0f};
  float uiScale = 1.0f;
  bool autoplay = false;
  bool alwaysOnTop = false;
  std::string lastUrl;
  int window[4] = {-1, -1, 0, 0};  // x, y, width, height (0 = default)
  bool playerMode = false;   // false: internet radio, true: remote for another music program
  std::string mediaSource;   // player: AppUserModelId of the program to control, "" = automatic
  bool spatial = false;      // radio as a positional sound source (headphones)
  SpatialParams spatialPos;
  bool vrWindow = true;               // second, simplified window for VR
  float vrScale = 1.0f;               // text size in the VR window
  int vrRect[4] = {-1, -1, 0, 0};
  // lower the radio while someone speaks
  int duckPercent = 30;                              // radio volume while ducked, % of the set volume
  bool duckPrograms = true;                          // ... while these programs play sound:
  std::vector<std::string> duckProgramNames = {"EDCoPilot"};  // parts of the exe names
  bool duckJournal = false;                          // ... for a few seconds after game events
  float duckJournalSeconds = 4.0f;
  std::vector<std::string> duckJournalEvents;        // event names, see Config::Defaults()
  std::map<std::string, std::string> hotkeys;  // action name -> "Ctrl+Alt+P"
  // joystick control of the VR window while it is looked at in VR (ED Overlay Board gaze)
  struct Joy {
    bool enabled = true;
    bool takeFocus = true;      // take the focus from Elite meanwhile, so Elite ignores the joystick
    std::string overlayWindow;  // window name in ED Overlay Board, "" = any name containing "radio"
    std::map<std::string, joy::Binding> bindings;  // action name (as hotkeys) -> input
    // 0 = nothing assigned yet, 1 = old defaults (hat = volume / station), 2 = menu defaults (hat moves the
    // highlight, trigger selects) or set by the user. Below 2 the defaults are applied once a joystick is found.
    int defaultsVersion = 0;
  } joy;
};

struct Config {
  Settings s;
  std::vector<Station> stations;

  void Defaults();
  bool Load(const std::wstring& path);
  bool Save(const std::wstring& path) const;
  int Find(const std::string& url) const;  // index in stations or -1
};

// Folder for config.json and the log: next to the exe if writable, else %LOCALAPPDATA%\EDWebradio
std::wstring DataDir();
