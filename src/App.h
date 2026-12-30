#pragma once

#include "Config.h"
#include "Duck.h"
#include "Hotkeys.h"
#include "Icy.h"
#include "Joystick.h"
#include "Media.h"
#include "Player.h"
#include "VrSpeaker.h"
#include "RadioBrowser.h"

#include <d3d11.h>
#include <dxgi1_2.h>
#include <windows.h>
#include <winrt/base.h>

#include <cstdint>
#include <string>
#include <vector>

struct ImFont;
struct ImDrawList;
struct ImVec2;
struct ImGuiContext;

constexpr UINT WM_APP_RESOLVED = WM_APP + 4;  // wParam: generation, lParam: std::string* (stream URL)
constexpr UINT WM_APP_REMOTE = WM_APP + 5;    // wParam: Cmd (from a second program start with a command)
// joystick actions besides the Cmds: move the highlight in the VR window, press the highlighted button
enum JoyNav : int { NavUp = 101, NavDown, NavLeft, NavRight, NavSelect };
const char* JoyActionName(int action);  // config name, Cmds as for the hotkeys
constexpr wchar_t kWindowClass[] = L"EDWebradioWindow";
constexpr wchar_t kVrWindowClass[] = L"EDWebradioVrWindow";
constexpr wchar_t kVrWindowTitle[] = L"ED Webradio VR";  // ED Overlay Board: "titleContains": "Webradio VR"

// One window with its own swap chain, Dear ImGui context and fonts.
struct Surface {
  bool vr = false;
  HWND hwnd = nullptr;
  winrt::com_ptr<IDXGISwapChain1> swapChain;
  winrt::com_ptr<ID3D11RenderTargetView> rtv;
  ImGuiContext* ctx = nullptr;
  ImFont* fontBase = nullptr;
  ImFont* fontLarge = nullptr;
  ImFont* fontSmall = nullptr;
  float fs = 19.0f;       // base font size in pixels
  float dpiScale = 1.0f;
  float builtFor = 0;     // VR: window width the fonts were built for
  RECT caption{};         // draggable header area (client pixels)
  UINT width = 0, height = 0;
  bool resizePending = false, fontsPending = false, inSizeMove = false;
};

class App {
 public:
  int Run(HINSTANCE instance, int show);
  LRESULT WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
  Cmd startCommand = (Cmd)0;  // command line of the first start (--play)

 private:
  enum class Disp { Stopped, Connecting, Buffering, Live, Retry, Error };

  // windows, rendering
  bool RegisterClasses(HINSTANCE instance);
  bool CreateSurface(Surface& s, int show);
  void DestroySurface(Surface& s);
  bool CreateDevice();
  bool CreateSwapChain(Surface& s);
  void CreateTarget(Surface& s);
  void BuildFonts(Surface& s);
  void ApplyStyle();
  void Frame();
  void RenderSurface(Surface& s, float dt);
  void Use(Surface& s);  // make s the surface the UI code draws into
  Surface* SurfaceFor(HWND hwnd);
  void SaveWindowRect(Surface& s);
  void SetLanguage();
  void ApplyVrWindow();  // open/close the VR window according to the settings

  // radio
  void Execute(Cmd c);
  void PlayStation(const Station& st);
  void StartStream();
  void StopPlayback(bool keepError = false);
  void Step(int dir);
  void ChangeVolume(int delta);
  void ApplyVolume();   // set volume x ducking -> player
  void UpdateDucking(double now);
  // joystick in the VR window (looked at in VR -> the joystick controls the radio)
  enum class JoyFocus { None, Waiting, Held };
  void UpdateJoystick(double now);
  JoyFocus UpdateFocus(bool looking, double now);
  void ReleaseFocus();
  void ApplyJoyDefaults();
  void JoyNavigate(int action);
  void JoyPress();
  bool NavFocus(int row, int col) const;  // highlighted by the joystick (row 0 transport, 1 volume, 2+ stations)
  bool NavFlash(int row, int col) const;  // just pressed with the joystick
  void DrawJoystickOptions(float w, float gap, float bh);
  int NavListCount() const;  // rows below volume: stations or (automatic + sources)
  int NavCols(int row) const;

  // player mode (remote for YouTube Music, Spotify ... via the Windows media sessions)
  void SetMode(bool player);
  void SetMediaSource(const std::string& id);
  void MediaExecute(Cmd c);
  void UpdateMedia(double now);
  int CurVolume() const;  // radio volume or the controlled program's volume
  bool CurMuted() const;
  void SetVolumeTo(int v);
  bool Active() const;     // radio playing / program playing
  double MediaPos() const;  // seconds, estimated between the updates
  void DrawModeSwitch(float h);
  void DrawMediaPanel(float h);
  void DrawVrMedia(float h);
  void DrawSources(bool vr);
  void DrawCover(ImDrawList* dl, const ImVec2& a, const ImVec2& b);
  void DrawProgress(ImDrawList* dl, const ImVec2& p, float w);  // p.y = centre line
  void DrawDuckingOptions(float w, float gap, float bh);
  void DrawSpatialOptions(float w, float bh);
  // "label   - value +" row, returns -1 / 0 / +1
  int Stepper(const char* id, const char* label, const std::string& value, bool canDown, bool canUp, float w,
              float bh);
  void OnPlayerEvent(WPARAM kind);
  void Tick();
  Disp Display() const;
  std::string CurrentName() const;  // station name, or the name the stream sends when unknown
  void MarkDirty();

  // UI (Ui.cpp)
  void DrawUi();
  void DrawVrUi();
  void DrawVrHeader(float height);
  void DrawVrNowPlaying(float height);
  void DrawVrTransport(float height);
  void DrawVrVolume(float height);
  void DrawVrStations();
  void UpdateBars();
  void DrawBackground();
  void DrawHeader(float height);
  void DrawNowPlaying(float height);
  void DrawSignal(float height);
  void DrawTransport(float height);
  void DrawTabs(float height);
  void DrawStations();
  void DrawSearch();
  void DrawOptions();
  void StartSearch(const std::string& text, bool byTag);
  void UpdateTheme();

  // --- state ---
  HINSTANCE instance_ = nullptr;
  HWND hwnd_ = nullptr;  // main (desktop) window, receives the app messages
  Surface main_, vr_;
  bool vrPending_ = false;
  winrt::com_ptr<ID3D11Device> device_;
  winrt::com_ptr<ID3D11DeviceContext> context_;
  winrt::com_ptr<IDXGIFactory2> factory_;
  // the surface being drawn (copied from Use())
  Surface* cur_ = nullptr;
  ImFont* fontBase_ = nullptr;
  ImFont* fontLarge_ = nullptr;
  ImFont* fontSmall_ = nullptr;
  float fs_ = 20.0f;
  bool running_ = true;

  Config cfg_;
  std::wstring cfgPath_;
  bool dirty_ = false;
  double dirtySince_ = 0;

  Player player_;
  AudioMeter meter_;
  IcyWatcher icy_;
  IcyWatcher::Info icyInfo_;
  Hotkeys hotkeys_;

  // playback
  Station current_;
  bool hasCurrent_ = false;
  bool wantPlay_ = false;
  bool resolving_ = false;
  uint64_t playGen_ = 0;
  std::string streamUrl_;  // resolved
  int retries_ = 0;
  double retryAt_ = 0;
  double stateSince_ = 0;
  Player::State lastPlayerState_ = Player::State::Idle;
  std::string errorText_;
  float bars_[40]{};

  // ducking (lower the radio while EDCoPilot or the game speaks)
  ProcessAudioMonitor duckMonitor_;
  JournalWatcher journal_;
  double duckProgramUntil_ = 0, duckJournalUntil_ = 0;
  float duckGain_ = 1.0f;     // 1 = normal, duckPercent/100 = fully ducked (smoothed)
  float appliedGain_ = -1.0f;
  std::string duckReason_;    // what lowered the radio (shown in the UI)
  std::string duckProgramWho_, duckJournalEvent_;
  bool duckNamesEditing_ = false;
  std::string duckNamesText_;  // editor text for the program list
  double lastTick_ = 0;

  // player mode
  MediaRemote media_;
  MediaInfo mediaInfo_;
  MediaVolume mediaVol_;
  winrt::com_ptr<ID3D11ShaderResourceView> coverSrv_;
  uint64_t coverVer_ = 0;
  int coverW_ = 0, coverH_ = 0;
  double mediaKeepUntil_ = 0;  // keep polling a moment after leaving the player mode (pause command)

  // UI state
  int tab_ = 0;
  int playerTab_ = 0;
  int selected_ = -1;
  bool renaming_ = false;
  bool renameFocus_ = false;
  std::string renameBuf_;
  int confirmDelete_ = -1;
  double confirmUntil_ = 0;
  bool adding_ = false;
  std::string addName_, addUrl_, addError_;
  std::string searchText_;
  std::vector<Station> results_;
  enum class Search { Idle, Running, Done, Failed } searchState_ = Search::Idle;
  uint64_t searchId_ = 0;
  std::string searchLabel_;
  int learning_ = 0;  // Cmd being assigned, 0 = none

  // joystick
  joy::Reader joyReader_;
  joy::GazeReader gaze_;
  vr::SpeakerReader speaker_;  // only for the display in the options, the player has its own
  joy::FocusPolicy focusPolicy_;
  joy::FocusSwitcher focusSwitch_;
  joy::Repeater joyRepeater_;
  joy::Gaze gazeState_ = joy::Gaze::NoGame;
  JoyFocus joyFocus_ = JoyFocus::None;
  bool joyActive_ = false;      // the joystick drives the radio right now (VR window looked at)
  std::vector<int> joyHeld_;    // Cmds whose inputs are held (live display)
  int joyLearning_ = 0;         // Cmd being learned, 0 = none
  joy::Snapshots joyBaseline_;
  int navRow_ = 1, navCol_ = 1;  // highlight in the VR window: starts on play / stop
  bool navScroll_ = false;        // scroll the highlighted station into view
  int flashRow_ = -1, flashCol_ = -1;
  double flashUntil_ = 0;
  double joyLearnUntil_ = 0, joyDefaultsAt_ = 0, joyResolveAt_ = 0, focusRetry_ = 0;
  double time_ = 0;
};
