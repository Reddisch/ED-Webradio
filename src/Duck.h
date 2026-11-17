#pragma once

#include <windows.h>

#include <cstdint>
#include <map>
#include <string>
#include <vector>

struct IAudioMeterInformation;

// Watches the audio output of other programs (e.g. EDCoPilot's voice) via their Windows audio
// sessions, the same per-program levels the Windows volume mixer shows.
class ProcessAudioMonitor {
 public:
  ~ProcessAudioMonitor();
  // names: parts of process file names ("EDCoPilot" matches EDCoPilot.exe and EDCoPilotGUI2.exe)
  // Returns the loudest current peak (0..1) of matching programs; `who` gets that program's name.
  float Update(const std::vector<std::string>& names, std::string* who = nullptr);

 private:
  struct Session {
    IAudioMeterInformation* meter;
    std::string process;
  };
  void Scan(const std::vector<std::string>& names);
  void Release();
  std::string ProcessName(DWORD pid);
  std::vector<Session> sessions_;
  std::map<DWORD, std::string> names_;  // pid -> exe name cache
  std::vector<std::string> scannedFor_;
  double nextScan_ = 0;
};

// Follows the game's journal (Saved Games\Frontier Developments\Elite Dangerous\Journal.*.log)
// and reports new events.
class JournalWatcher {
 public:
  ~JournalWatcher();
  // Call regularly; returns the names of events written since the last call.
  std::vector<std::string> Poll();
  bool Found() const { return !file_.empty(); }

 private:
  void Close();
  std::wstring dir_, file_;
  HANDLE handle_ = INVALID_HANDLE_VALUE;
  uint64_t offset_ = 0;
  std::string partial_;
  double nextDirScan_ = 0;
};
