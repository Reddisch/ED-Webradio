#include "Config.h"

#include "Log.h"
#include "Util.h"

#include <nlohmann/json.hpp>
#include <shlobj.h>

#include <fstream>

using json = nlohmann::json;

const char* CmdConfigName(Cmd c) {
  switch (c) {
    case Cmd::PlayStop: return "playStop";
    case Cmd::Next: return "next";
    case Cmd::Prev: return "prev";
    case Cmd::VolUp: return "volumeUp";
    case Cmd::VolDown: return "volumeDown";
    case Cmd::Mute: return "mute";
    case Cmd::Play: return "play";
    case Cmd::Stop: return "stop";
    default: return "";
  }
}

void Config::Defaults() {
  s = Settings{};
  s.hotkeys = {
      {"playStop", "Ctrl+Alt+P"},          {"next", "Ctrl+Alt+PageDown"},
      {"prev", "Ctrl+Alt+PageUp"},         {"volumeUp", "Ctrl+Alt+NumpadAdd"},
      {"volumeDown", "Ctrl+Alt+NumpadSubtract"}, {"mute", "Ctrl+Alt+NumpadMultiply"},
  };
  // journal events after which the ship's voice (COVAS) or the station usually says something
  s.duckJournalEvents = {"DockingGranted", "DockingDenied", "DockingTimeout", "DockingCancelled",
                         "StartJump", "Interdicted", "Interdiction", "UnderAttack", "ShieldState",
                         "HullDamage", "HeatWarning", "HeatDamage", "CockpitBreached", "Scanned",
                         "LaunchFighter", "FighterDestroyed", "SelfDestruct", "FuelScoop"};
  stations = {
      {"Hutton Orbital Radio", "https://quincy.torontocast.com/hutton", "Elite Dangerous Community", "", "MP3", 256},
      {"SomaFM Space Station Soma", "https://ice1.somafm.com/spacestation-128-mp3", "Ambient, Electronica", "US",
       "MP3", 128},
      {"SomaFM Deep Space One", "https://ice1.somafm.com/deepspaceone-128-mp3", "Deep Ambient, Space", "US", "MP3",
       128},
      {"SomaFM Drone Zone", "https://ice1.somafm.com/dronezone-128-mp3", "Atmospheric Ambient", "US", "MP3", 128},
      {"SomaFM Groove Salad", "https://ice1.somafm.com/groovesalad-128-mp3", "Downtempo, Chillout", "US", "MP3",
       128},
      {"SomaFM Secret Agent", "https://ice1.somafm.com/secretagent-128-mp3", "Lounge, Spy Jazz", "US", "MP3", 128},
      {"Radio Paradise", "https://stream.radioparadise.com/mp3-128", "Eclectic", "US", "MP3", 128},
      {"Deutschlandfunk", "https://st01.sslstream.dlf.de/dlf/01/128/mp3/stream.mp3", "News, Kultur", "DE", "MP3",
       128},
  };
}

int Config::Find(const std::string& url) const {
  for (size_t i = 0; i < stations.size(); ++i)
    if (stations[i].url == url) return (int)i;
  return -1;
}

bool Config::Load(const std::wstring& path) {
  Defaults();
  std::ifstream f(path, std::ios::binary);
  if (!f) return false;
  try {
    const json j = json::parse(f, nullptr, true, true);
    if (j.contains("settings")) {
      const auto& o = j["settings"];
      s.language = o.value("language", s.language);
      s.volume = std::clamp(o.value("volume", s.volume), 0, 100);
      s.muted = o.value("muted", s.muted);
      if (o.contains("hudColor") && o["hudColor"].is_array() && o["hudColor"].size() == 3)
        for (int i = 0; i < 3; ++i) s.hud[i] = std::clamp(o["hudColor"][i].get<float>(), 0.0f, 1.0f);
      s.uiScale = std::clamp(o.value("uiScale", s.uiScale), 0.6f, 2.5f);
      s.autoplay = o.value("autoplay", s.autoplay);
      s.alwaysOnTop = o.value("alwaysOnTop", s.alwaysOnTop);
      s.lastUrl = o.value("lastUrl", s.lastUrl);
      if (o.contains("window") && o["window"].is_array() && o["window"].size() == 4)
        for (int i = 0; i < 4; ++i) s.window[i] = o["window"][i].get<int>();
      s.playerMode = o.value("mode", std::string("radio")) == "player";
      s.mediaSource = o.value("mediaSource", s.mediaSource);
      if (o.contains("spatial") && o["spatial"].is_object()) {
        const auto& sp = o["spatial"];
        s.spatial = sp.value("enabled", s.spatial);
        s.spatialPos.azimuth = std::clamp(sp.value("direction", s.spatialPos.azimuth), -180.0f, 180.0f);
        s.spatialPos.elevation = std::clamp(sp.value("height", s.spatialPos.elevation), -90.0f, 90.0f);
        s.spatialPos.distance = std::clamp(sp.value("distance", s.spatialPos.distance), 1.0f, 6.0f);
        s.spatialPos.cabin = sp.value("cabin", s.spatialPos.cabin);
        s.spatialPos.vrSpeaker = sp.value("vrSpeaker", s.spatialPos.vrSpeaker);
        s.spatialPos.vrWindow = sp.value("vrSpeakerWindow", s.spatialPos.vrWindow);
      }
      s.vrWindow = o.value("vrWindow", s.vrWindow);
      s.vrScale = std::clamp(o.value("vrScale", s.vrScale), 0.6f, 1.6f);
      if (o.contains("vrWindowRect") && o["vrWindowRect"].is_array() && o["vrWindowRect"].size() == 4)
        for (int i = 0; i < 4; ++i) s.vrRect[i] = o["vrWindowRect"][i].get<int>();
      s.duckPercent = std::clamp(o.value("duckPercent", s.duckPercent), 0, 100);
      s.duckPrograms = o.value("duckPrograms", s.duckPrograms);
      if (o.contains("duckProgramNames") && o["duckProgramNames"].is_array())
        s.duckProgramNames = o["duckProgramNames"].get<std::vector<std::string>>();
      s.duckJournal = o.value("duckJournal", s.duckJournal);
      s.duckJournalSeconds = std::clamp(o.value("duckJournalSeconds", s.duckJournalSeconds), 1.0f, 30.0f);
      if (o.contains("duckJournalEvents") && o["duckJournalEvents"].is_array())
        s.duckJournalEvents = o["duckJournalEvents"].get<std::vector<std::string>>();
      if (o.contains("hotkeys") && o["hotkeys"].is_object())
        for (auto it = o["hotkeys"].begin(); it != o["hotkeys"].end(); ++it)
          if (it.value().is_string()) s.hotkeys[it.key()] = it.value().get<std::string>();
      if (o.contains("joystick") && o["joystick"].is_object()) {
        const auto& jo = o["joystick"];
        s.joy.enabled = jo.value("enabled", s.joy.enabled);
        s.joy.takeFocus = jo.value("takeFocus", s.joy.takeFocus);
        s.joy.overlayWindow = jo.value("overlayWindow", s.joy.overlayWindow);
        s.joy.defaultsVersion = jo.value("defaultsVersion", jo.value("defaultsApplied", true) ? 1 : 0);
        if (jo.contains("bindings") && jo["bindings"].is_object())
          for (auto it = jo["bindings"].begin(); it != jo["bindings"].end(); ++it) {
            if (!it.value().is_object()) continue;
            joy::Binding b;
            b.kind = joy::KindFromName(it.value().value("kind", ""));
            b.value = it.value().value("value", 0);
            b.device = it.value().value("device", -1);
            b.name = it.value().value("name", "");
            if (b.Valid()) s.joy.bindings[it.key()] = b;
          }
      }
    }
    if (j.contains("stations") && j["stations"].is_array()) {
      stations.clear();
      for (const auto& o : j["stations"]) {
        Station st;
        st.name = o.value("name", "");
        st.url = o.value("url", "");
        st.genre = o.value("genre", "");
        st.country = o.value("country", "");
        st.codec = o.value("codec", "");
        st.bitrate = o.value("bitrate", 0);
        st.homepage = o.value("homepage", "");
        st.uuid = o.value("uuid", "");
        if (!st.url.empty()) stations.push_back(std::move(st));
      }
    }
    return true;
  } catch (const std::exception& e) {
    Log("config: %s - using defaults, keeping the broken file as config.json.broken", e.what());
    f.close();
    MoveFileExW(path.c_str(), (path + L".broken").c_str(), MOVEFILE_REPLACE_EXISTING);
    Defaults();
    return false;
  }
}

bool Config::Save(const std::wstring& path) const {
  json j;
  auto& o = j["settings"];
  o["language"] = s.language;
  o["volume"] = s.volume;
  o["muted"] = s.muted;
  o["hudColor"] = {s.hud[0], s.hud[1], s.hud[2]};
  o["uiScale"] = s.uiScale;
  o["autoplay"] = s.autoplay;
  o["alwaysOnTop"] = s.alwaysOnTop;
  o["lastUrl"] = s.lastUrl;
  o["window"] = {s.window[0], s.window[1], s.window[2], s.window[3]};
  o["mode"] = s.playerMode ? "player" : "radio";
  o["mediaSource"] = s.mediaSource;
  o["spatial"] = {{"enabled", s.spatial},
                  {"direction", s.spatialPos.azimuth},
                  {"height", s.spatialPos.elevation},
                  {"distance", s.spatialPos.distance},
                  {"cabin", s.spatialPos.cabin},
                  {"vrSpeaker", s.spatialPos.vrSpeaker},
                  {"vrSpeakerWindow", s.spatialPos.vrWindow}};
  o["vrWindow"] = s.vrWindow;
  o["vrScale"] = s.vrScale;
  o["vrWindowRect"] = {s.vrRect[0], s.vrRect[1], s.vrRect[2], s.vrRect[3]};
  o["duckPercent"] = s.duckPercent;
  o["duckPrograms"] = s.duckPrograms;
  o["duckProgramNames"] = s.duckProgramNames;
  o["duckJournal"] = s.duckJournal;
  o["duckJournalSeconds"] = s.duckJournalSeconds;
  o["duckJournalEvents"] = s.duckJournalEvents;
  o["hotkeys"] = s.hotkeys;
  {
    auto& jo = o["joystick"];
    jo["enabled"] = s.joy.enabled;
    jo["takeFocus"] = s.joy.takeFocus;
    jo["overlayWindow"] = s.joy.overlayWindow;
    jo["defaultsVersion"] = s.joy.defaultsVersion;
    jo["bindings"] = json::object();
    for (const auto& [action, b] : s.joy.bindings)
      if (b.Valid())
        jo["bindings"][action] = {{"kind", joy::KindName(b.kind)}, {"value", b.value}, {"device", b.device}, {"name", b.name}};
  }
  j["stations"] = json::array();
  for (const auto& st : stations) {
    json e{{"name", st.name}, {"url", st.url}};
    if (!st.genre.empty()) e["genre"] = st.genre;
    if (!st.country.empty()) e["country"] = st.country;
    if (!st.codec.empty()) e["codec"] = st.codec;
    if (st.bitrate) e["bitrate"] = st.bitrate;
    if (!st.homepage.empty()) e["homepage"] = st.homepage;
    if (!st.uuid.empty()) e["uuid"] = st.uuid;
    j["stations"].push_back(e);
  }
  const std::wstring tmp = path + L".tmp";
  {
    std::ofstream f(tmp, std::ios::binary | std::ios::trunc);
    if (!f) return false;
    f << j.dump(2, ' ', false, json::error_handler_t::replace);
    if (!f) return false;
  }
  if (!MoveFileExW(tmp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING)) {
    Log("config: cannot write (%lu)", GetLastError());
    return false;
  }
  return true;
}

std::wstring DataDir() {
  static const std::wstring dir = [] {
    wchar_t exe[MAX_PATH];
    GetModuleFileNameW(nullptr, exe, MAX_PATH);
    std::wstring d = exe;
    d = d.substr(0, d.find_last_of(L"\\/"));
    const std::wstring probe = d + L"\\.write-test";
    HANDLE h = CreateFileW(probe.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS,
                           FILE_ATTRIBUTE_TEMPORARY | FILE_FLAG_DELETE_ON_CLOSE, nullptr);
    if (h != INVALID_HANDLE_VALUE) {
      CloseHandle(h);
      return d;
    }
    PWSTR local = nullptr;
    std::wstring alt = d;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &local))) {
      alt = std::wstring(local) + L"\\EDWebradio";
      CoTaskMemFree(local);
      CreateDirectoryW(alt.c_str(), nullptr);
    }
    return alt;
  }();
  return dir;
}
