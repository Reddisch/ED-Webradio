#include "App.h"

#include <shellapi.h>

#include <string>

namespace {

Cmd ParseCommand(const std::wstring& a) {
  if (a == L"--play-stop" || a == L"--toggle") return Cmd::PlayStop;
  if (a == L"--play") return Cmd::Play;
  if (a == L"--stop") return Cmd::Stop;
  if (a == L"--next") return Cmd::Next;
  if (a == L"--prev" || a == L"--previous") return Cmd::Prev;
  if (a == L"--volume-up") return Cmd::VolUp;
  if (a == L"--volume-down") return Cmd::VolDown;
  if (a == L"--mute") return Cmd::Mute;
  return (Cmd)0;
}

}  // namespace

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int show) {
  Cmd command = (Cmd)0;
  {
    int argc = 0;
    LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    for (int i = 1; argv && i < argc; ++i)
      if (Cmd c = ParseCommand(argv[i]); c != (Cmd)0) command = c;
    LocalFree(argv);
  }

  // One instance only. A second start brings the window to the front or passes its command on
  // (e.g. "EDWebradio.exe --next" from VoiceAttack, a Stream Deck or HOTAS software).
  HANDLE mutex = CreateMutexW(nullptr, TRUE, L"Local\\EDWebradio.SingleInstance");
  if (mutex && GetLastError() == ERROR_ALREADY_EXISTS) {
    HWND other = nullptr;
    for (int i = 0; i < 20 && !other; ++i) {
      other = FindWindowW(kWindowClass, nullptr);
      if (!other) Sleep(100);
    }
    if (other) {
      if (command != (Cmd)0) {
        PostMessageW(other, WM_APP_REMOTE, (WPARAM)command, 0);
      } else {
        AllowSetForegroundWindow(ASFW_ANY);
        SetForegroundWindow(other);
      }
    }
    return 0;
  }

  winrt::init_apartment(winrt::apartment_type::single_threaded);
  App app;
  app.startCommand = command;
  const int rc = app.Run(instance, show);
  if (mutex) CloseHandle(mutex);
  return rc;
}
