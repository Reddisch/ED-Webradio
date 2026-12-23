#include "App.h"

#include "Http.h"
#include "Lang.h"
#include "Log.h"
#include "Util.h"

#include <dwmapi.h>
#include <dxgi1_2.h>
#include <windowsx.h>

#include <imgui.h>
#include <imgui_impl_dx11.h>
#include <imgui_impl_win32.h>

#include <cmath>
#include <thread>

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

namespace {

App* g_app = nullptr;

LRESULT CALLBACK StaticWndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
  return g_app ? g_app->WndProc(hwnd, msg, wp, lp) : DefWindowProcW(hwnd, msg, wp, lp);
}

constexpr int kDefaultWidth = 560, kDefaultHeight = 820;
constexpr int kMinWidth = 380, kMinHeight = 600;
// VR window, in pixels (independent of the desktop scaling: the pixel size is the resolution in VR)
constexpr int kVrDefaultWidth = 560, kVrDefaultHeight = 820;
constexpr int kVrMinWidth = 300, kVrMinHeight = 360;

// VR window text size: follows the width (a bigger window = sharper in VR, same layout), but never so
// big that the list below the controls shows fewer than 3 entries. Everything above the list takes
// about 20 text heights, 3 list rows about 6.5.
constexpr float kVrHeightInFonts = 26.8f;
float VrFontSize(const Surface& s, float scale) {
  const float byWidth = s.width / 19.0f * scale;
  const float byHeight = s.height / kVrHeightInFonts;
  return std::round(std::clamp(std::min(byWidth, byHeight), 12.0f, 96.0f));
}

// Restores the previous ImGui context when leaving the scope (window messages can arrive while the
// other window's frame is being built).
struct ContextGuard {
  ImGuiContext* prev = ImGui::GetCurrentContext();
  ~ContextGuard() { ImGui::SetCurrentContext(prev); }
};

}  // namespace

// ---------------------------------------------------------------------------
// startup / main loop
// ---------------------------------------------------------------------------

int App::Run(HINSTANCE instance, int show) {
  g_app = this;
  instance_ = instance;
  SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);

  const std::wstring dir = DataDir();
  LogInit(dir + L"\\EDWebradio.log");
  Log("ED Webradio %s, data folder %s", EDWR_VERSION, Narrow(dir).c_str());
  cfgPath_ = dir + L"\\config.json";
  if (!cfg_.Load(cfgPath_)) cfg_.Save(cfgPath_);
  SetLanguage();

  IMGUI_CHECKVERSION();
  if (!RegisterClasses(instance) || !CreateDevice()) {
    MessageBoxW(nullptr, L"Direct3D 11 is not available.", L"ED Webradio", MB_ICONERROR);
    return 1;
  }
  if (!CreateSurface(main_, show)) return 1;
  hwnd_ = main_.hwnd;
  ApplyVrWindow();

  if (!player_.Init(hwnd_))
    MessageBoxW(hwnd_, L"Windows media playback is not available (Media Feature Pack missing?).", L"ED Webradio",
                MB_ICONWARNING);
  ApplyVolume();
  player_.SetSpatial(cfg_.s.spatial, cfg_.s.spatialPos);
  hotkeys_.Apply(hwnd_, cfg_.s.hotkeys);
  media_.Start();
  media_.SetPreferred(cfg_.s.mediaSource);
  if (cfg_.s.playerMode) {
    player_.SetOverlayEnabled(false);
    media_.SetActive(true);
  }

  if (!cfg_.s.lastUrl.empty()) {
    const int i = cfg_.Find(cfg_.s.lastUrl);
    if (i >= 0) {
      current_ = cfg_.stations[i];
      selected_ = i;
    } else {
      current_ = Station{};
      current_.url = cfg_.s.lastUrl;
      current_.name = cfg_.s.lastUrl;
    }
    hasCurrent_ = true;
  }
  if (!cfg_.s.playerMode && (cfg_.s.autoplay || startCommand == Cmd::Play || startCommand == Cmd::PlayStop) &&
      hasCurrent_)
    PlayStation(current_);

  while (running_) {
    MSG msg;
    while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
      if (msg.message == WM_QUIT) running_ = false;
      TranslateMessage(&msg);
      DispatchMessageW(&msg);
    }
    if (!running_) break;
    const double start = NowSeconds();
    if (vrPending_) {
      vrPending_ = false;
      ApplyVrWindow();
    }
    Tick();
    Frame();
    // ~40 frames per second is plenty for the overlay and keeps the GPU load tiny
    const double left = 0.025 - (NowSeconds() - start);
    if (left > 0.001) MsgWaitForMultipleObjects(0, nullptr, FALSE, (DWORD)(left * 1000), QS_ALLINPUT);
  }

  ReleaseFocus();
  mediaVol_.Restore();
  media_.Stop();
  coverSrv_ = nullptr;
  icy_.Stop();
  player_.Shutdown();
  hotkeys_.Clear();
  SaveWindowRect(main_);
  SaveWindowRect(vr_);
  if (dirty_) cfg_.Save(cfgPath_);
  DestroySurface(vr_);
  DestroySurface(main_);
  context_ = nullptr;
  device_ = nullptr;
  Log("bye");
  return 0;
}

bool App::RegisterClasses(HINSTANCE instance) {
  WNDCLASSEXW wc{sizeof(wc)};
  wc.style = CS_CLASSDC;
  wc.lpfnWndProc = StaticWndProc;
  wc.hInstance = instance;
  wc.hIcon = LoadIconW(instance, L"IDI_APP");
  wc.hIconSm = (HICON)LoadImageW(instance, L"IDI_APP", IMAGE_ICON, 16, 16, 0);
  wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
  wc.hbrBackground = CreateSolidBrush(RGB(8, 6, 4));
  wc.lpszClassName = kWindowClass;
  if (!RegisterClassExW(&wc)) return false;
  wc.lpszClassName = kVrWindowClass;
  return RegisterClassExW(&wc) != 0;
}

bool App::CreateSurface(Surface& s, int show) {
  const bool vr = &s == &vr_;
  s.vr = vr;
  const int* rect = vr ? cfg_.s.vrRect : cfg_.s.window;
  int x = rect[0], y = rect[1], w = rect[2], h = rect[3];
  if (w <= 0 || h <= 0) {
    const UINT dpi = GetDpiForSystem();
    w = vr ? kVrDefaultWidth : MulDiv(kDefaultWidth, dpi, 96);
    h = vr ? kVrDefaultHeight : MulDiv(kDefaultHeight, dpi, 96);
  }
  // the saved position must still be on a monitor
  RECT r{x, y, x + w, y + h};
  const bool place = (x == -1 && y == -1) || !MonitorFromRect(&r, MONITOR_DEFAULTTONULL);
  // The VR window is a tool window: no taskbar button, it normally lives behind the game.
  DWORD ex = vr ? WS_EX_TOOLWINDOW : 0;
  if (!vr && cfg_.s.alwaysOnTop) ex |= WS_EX_TOPMOST;
  s.hwnd = CreateWindowExW(ex, vr ? kVrWindowClass : kWindowClass, vr ? kVrWindowTitle : L"ED Webradio",
                           WS_POPUP | WS_THICKFRAME | WS_SYSMENU | WS_MINIMIZEBOX | (vr ? 0 : WS_MAXIMIZEBOX),
                           place ? 0 : x, place ? 0 : y, w, h, nullptr, nullptr, instance_, nullptr);
  if (!s.hwnd) return false;
  if (place) {  // center on the primary monitor; the VR window next to the main window
    RECT wa;
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &wa, 0);
    int px = wa.left + (wa.right - wa.left - w) / 2, py = wa.top + (wa.bottom - wa.top - h) / 2;
    if (vr && main_.hwnd) {
      RECT m;
      GetWindowRect(main_.hwnd, &m);
      px = m.right + 16 + w <= wa.right ? m.right + 16 : std::max<int>(wa.left, m.left - 16 - w);
      py = m.top;
    }
    SetWindowPos(s.hwnd, nullptr, px, py, w, h, SWP_NOZORDER | SWP_NOACTIVATE);
  }
  s.dpiScale = vr ? 1.0f : GetDpiForWindow(s.hwnd) / 96.0f;
  const BOOL dark = TRUE;
  DwmSetWindowAttribute(s.hwnd, 20 /*DWMWA_USE_IMMERSIVE_DARK_MODE*/, &dark, sizeof(dark));
  SetWindowPos(s.hwnd, nullptr, 0, 0, 0, 0,
               SWP_FRAMECHANGED | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
  if (!CreateSwapChain(s)) return false;

  ContextGuard guard;
  s.ctx = ImGui::CreateContext();
  ImGui::SetCurrentContext(s.ctx);
  ImGuiIO& io = ImGui::GetIO();
  io.IniFilename = nullptr;
  io.ConfigFlags |= ImGuiConfigFlags_NoMouseCursorChange;
  ImGui_ImplWin32_Init(s.hwnd);
  ImGui_ImplDX11_Init(device_.get(), context_.get());
  BuildFonts(s);
  Use(s);
  ApplyStyle();

  if (vr)
    ShowWindow(s.hwnd, SW_SHOWNOACTIVATE);
  else
    ShowWindow(s.hwnd, show == SW_SHOWMINIMIZED || show == SW_MINIMIZE ? SW_SHOWNORMAL : show);
  return true;
}

void App::DestroySurface(Surface& s) {
  if (!s.hwnd) return;
  if (s.ctx) {
    ContextGuard guard;
    if (guard.prev == s.ctx) guard.prev = nullptr;
    ImGui::SetCurrentContext(s.ctx);
    ImGui_ImplDX11_Shutdown();
    ImGui_ImplWin32_Shutdown();
    ImGui::DestroyContext(s.ctx);
  }
  if (cur_ == &s) cur_ = nullptr;
  HWND h = s.hwnd;
  const bool vr = s.vr;
  s = Surface{};
  s.vr = vr;
  DestroyWindow(h);
}

void App::ApplyVrWindow() {
  if (cfg_.s.vrWindow && !vr_.hwnd) {
    if (CreateSurface(vr_, SW_SHOWNOACTIVATE)) {
      Log("VR window open");
    } else {
      Log("cannot create the VR window");
      DestroySurface(vr_);
    }
  } else if (!cfg_.s.vrWindow && vr_.hwnd) {
    ReleaseFocus();
    SaveWindowRect(vr_);
    DestroySurface(vr_);
    Log("VR window closed");
  }
}

Surface* App::SurfaceFor(HWND hwnd) {
  if (hwnd && hwnd == main_.hwnd) return &main_;
  if (hwnd && hwnd == vr_.hwnd) return &vr_;
  return nullptr;
}

bool App::CreateDevice() {
  UINT flags = D3D11_CREATE_DEVICE_BGRA_SUPPORT;
  const D3D_FEATURE_LEVEL levels[] = {D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_0};
  HRESULT hr = D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, flags, levels, 2, D3D11_SDK_VERSION,
                                 device_.put(), nullptr, context_.put());
  if (FAILED(hr))
    hr = D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, flags, levels, 2, D3D11_SDK_VERSION,
                           device_.put(), nullptr, context_.put());
  if (FAILED(hr)) return false;
  auto dxgiDevice = device_.as<IDXGIDevice>();
  winrt::com_ptr<IDXGIAdapter> adapter;
  dxgiDevice->GetAdapter(adapter.put());
  return SUCCEEDED(adapter->GetParent(IID_PPV_ARGS(factory_.put())));
}

bool App::CreateSwapChain(Surface& s) {
  RECT rc;
  GetClientRect(s.hwnd, &rc);
  s.width = std::max<LONG>(rc.right - rc.left, 8);
  s.height = std::max<LONG>(rc.bottom - rc.top, 8);
  DXGI_SWAP_CHAIN_DESC1 sd{};
  sd.Width = s.width;
  sd.Height = s.height;
  sd.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
  sd.SampleDesc.Count = 1;
  sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
  sd.BufferCount = 2;
  sd.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
  HRESULT hr = factory_->CreateSwapChainForHwnd(device_.get(), s.hwnd, &sd, nullptr, nullptr, s.swapChain.put());
  if (FAILED(hr)) {
    sd.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;
    sd.BufferCount = 1;
    hr = factory_->CreateSwapChainForHwnd(device_.get(), s.hwnd, &sd, nullptr, nullptr, s.swapChain.put());
  }
  if (FAILED(hr)) return false;
  factory_->MakeWindowAssociation(s.hwnd, DXGI_MWA_NO_ALT_ENTER);
  CreateTarget(s);
  return true;
}

void App::CreateTarget(Surface& s) {
  winrt::com_ptr<ID3D11Texture2D> back;
  s.swapChain->GetBuffer(0, IID_PPV_ARGS(back.put()));
  device_->CreateRenderTargetView(back.get(), nullptr, s.rtv.put());
}

void App::Use(Surface& s) {
  cur_ = &s;
  fontBase_ = s.fontBase;
  fontLarge_ = s.fontLarge;
  fontSmall_ = s.fontSmall;
  fs_ = s.fs;
}

void App::Frame() {
  static double last = NowSeconds();
  time_ = NowSeconds();
  const float dt = (float)std::clamp(time_ - last, 0.0001, 0.5);
  last = time_;
  RenderSurface(main_, dt);
  if (vr_.hwnd) RenderSurface(vr_, dt);
}

void App::RenderSurface(Surface& s, float dt) {
  ContextGuard guard;
  ImGui::SetCurrentContext(s.ctx);
  if (s.resizePending) {
    s.resizePending = false;
    s.rtv = nullptr;
    s.swapChain->ResizeBuffers(0, s.width, s.height, DXGI_FORMAT_UNKNOWN, 0);
    CreateTarget(s);
  }
  // VR window: the text scales with the window width (a bigger window = sharper in VR, same layout)
  if (s.vr && !s.inSizeMove && VrFontSize(s, cfg_.s.vrScale) != s.fs) s.fontsPending = true;
  if (s.fontsPending) {
    s.fontsPending = false;
    BuildFonts(s);
    Use(s);
    ApplyStyle();
  }
  Use(s);
  ImGui_ImplDX11_NewFrame();
  // Instead of ImGui_ImplWin32_NewFrame: that one polls the real cursor position while the window
  // has the focus, which would overwrite the pointer position sent from VR by ED Overlay Board.
  ImGuiIO& io = ImGui::GetIO();
  RECT rc;
  GetClientRect(s.hwnd, &rc);
  io.DisplaySize = {(float)(rc.right - rc.left), (float)(rc.bottom - rc.top)};
  io.DeltaTime = dt;
  ImGui::NewFrame();
  if (s.vr)
    DrawVrUi();
  else
    DrawUi();
  ImGui::Render();
  const float clear[4] = {0.03f, 0.024f, 0.016f, 1.0f};
  ID3D11RenderTargetView* rtv = s.rtv.get();
  context_->OMSetRenderTargets(1, &rtv, nullptr);
  context_->ClearRenderTargetView(rtv, clear);
  ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
  s.swapChain->Present(0, 0);
}

void App::BuildFonts(Surface& s) {
  ImGuiIO& io = ImGui::GetIO();
  io.Fonts->Clear();
  if (s.vr) {
    s.builtFor = (float)s.width;
    s.fs = VrFontSize(s, cfg_.s.vrScale);
  } else {
    s.fs = std::round(19.0f * cfg_.s.uiScale * s.dpiScale);
  }

  static const ImWchar ranges[] = {
      0x0020, 0x00FF, 0x0100, 0x024F,  // Latin, Latin Extended
      0x0370, 0x03FF, 0x0400, 0x052F,  // Greek, Cyrillic
      0x1E00, 0x1EFF, 0x2010, 0x205E,  // Latin Extended Additional, punctuation
      0x20A0, 0x20CF, 0x2100, 0x214F,  // currency, letterlike symbols
      0x2190, 0x21FF, 0x2500, 0x25FF,  // arrows, box drawing, shapes
      0x2600, 0x26FF, 0x2700, 0x27BF,  // symbols, dingbats
      0,
  };
  wchar_t winDir[MAX_PATH];
  GetWindowsDirectoryW(winDir, MAX_PATH);
  const std::string fonts = Narrow(winDir) + "\\Fonts\\";
  auto exists = [](const std::string& p) { return GetFileAttributesW(Widen(p).c_str()) != INVALID_FILE_ATTRIBUTES; };
  // Bahnschrift (Windows 10+) is a narrow DIN-like font close to the cockpit look
  std::string main = fonts + "bahnschrift.ttf";
  if (!exists(main)) main = fonts + "segoeui.ttf";
  const std::string fallback = fonts + "segoeui.ttf";
  const std::string symbols = fonts + "seguisym.ttf";

  auto load = [&](float size) -> ImFont* {
    ImFontConfig cfg;
    cfg.OversampleH = 2;
    cfg.OversampleV = 1;
    ImFont* f = nullptr;
    if (exists(main)) f = io.Fonts->AddFontFromFileTTF(main.c_str(), size, &cfg, ranges);
    if (!f) {
      ImFontConfig d;
      d.SizePixels = size;
      return io.Fonts->AddFontDefault(&d);
    }
    ImFontConfig merge;
    merge.MergeMode = true;
    merge.OversampleH = 2;
    if (exists(fallback) && main != fallback) io.Fonts->AddFontFromFileTTF(fallback.c_str(), size, &merge, ranges);
    if (exists(symbols)) io.Fonts->AddFontFromFileTTF(symbols.c_str(), size, &merge, ranges);
    return f;
  };
  s.fontBase = load(s.fs);
  s.fontLarge = load(std::round(s.fs * (s.vr ? 1.4f : 1.55f)));
  s.fontSmall = load(std::round(s.fs * (s.vr ? 0.8f : 0.78f)));
  io.FontDefault = s.fontBase;
  ImGui_ImplDX11_InvalidateDeviceObjects();  // atlas texture is rebuilt on the next frame
}

void App::SetLanguage() {
  std::string lang = cfg_.s.language;
  if (lang.empty()) {
    const LANGID id = GetUserDefaultUILanguage();
    lang = PRIMARYLANGID(id) == LANG_GERMAN ? "de" : "en";
  }
  g_english = lang != "de";
}

void App::MarkDirty() {
  if (!dirty_) dirtySince_ = NowSeconds();
  dirty_ = true;
}

void App::SaveWindowRect(Surface& s) {
  if (!s.hwnd || IsIconic(s.hwnd) || IsZoomed(s.hwnd)) return;
  RECT r;
  GetWindowRect(s.hwnd, &r);
  int* dst = s.vr ? cfg_.s.vrRect : cfg_.s.window;
  const int v[4] = {r.left, r.top, r.right - r.left, r.bottom - r.top};
  if (memcmp(v, dst, sizeof(v)) != 0) {
    memcpy(dst, v, sizeof(v));
    MarkDirty();
  }
}

// ---------------------------------------------------------------------------
// window messages
// ---------------------------------------------------------------------------

LRESULT App::WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
  // Mouse input is handled here instead of the ImGui backend: ED Overlay Board sends clicks from VR
  // as posted window messages while the game keeps the focus and the real cursor stays elsewhere.
  Surface* surf = SurfaceFor(hwnd);
  ContextGuard guard;
  if (surf && surf->ctx) ImGui::SetCurrentContext(surf->ctx);
  ImGuiIO* io = surf && surf->ctx ? &ImGui::GetIO() : nullptr;
  auto cursorInside = [&] {
    POINT p;
    RECT r;
    GetCursorPos(&p);
    GetWindowRect(hwnd, &r);
    return PtInRect(&r, p) != FALSE;
  };
  switch (msg) {
    case WM_MOUSEMOVE:
      if (io) {
        io->AddMouseSourceEvent(ImGuiMouseSource_Mouse);
        io->AddMousePosEvent((float)GET_X_LPARAM(lp), (float)GET_Y_LPARAM(lp));
        if (cursorInside()) {  // real mouse: get a WM_MOUSELEAVE when it goes away
          TRACKMOUSEEVENT tme{sizeof(tme), TME_LEAVE, hwnd, 0};
          TrackMouseEvent(&tme);
        }
      }
      return 0;
    case WM_MOUSELEAVE:
      if (io && !cursorInside()) io->AddMousePosEvent(-FLT_MAX, -FLT_MAX);
      return 0;
    case WM_LBUTTONDOWN: case WM_LBUTTONDBLCLK: case WM_RBUTTONDOWN: case WM_RBUTTONDBLCLK:
    case WM_LBUTTONUP: case WM_RBUTTONUP:
      if (io) {
        const bool down = msg != WM_LBUTTONUP && msg != WM_RBUTTONUP;
        const int button = msg == WM_LBUTTONDOWN || msg == WM_LBUTTONDBLCLK || msg == WM_LBUTTONUP ? 0 : 1;
        io->AddMousePosEvent((float)GET_X_LPARAM(lp), (float)GET_Y_LPARAM(lp));
        io->AddMouseButtonEvent(button, down);
        if (down && GetForegroundWindow() == hwnd) SetCapture(hwnd);
        if (!down && GetCapture() == hwnd) ReleaseCapture();
      }
      return 0;
    case WM_MOUSEWHEEL: case WM_MOUSEHWHEEL:
      if (io) {
        POINT p{GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};  // screen coordinates
        ScreenToClient(hwnd, &p);
        io->AddMousePosEvent((float)p.x, (float)p.y);
        const float steps = (float)GET_WHEEL_DELTA_WPARAM(wp) / WHEEL_DELTA;
        if (msg == WM_MOUSEWHEEL)
          io->AddMouseWheelEvent(0, steps);
        else
          io->AddMouseWheelEvent(-steps, 0);
      }
      return 0;
    case WM_KEYDOWN: case WM_SYSKEYDOWN:
      if (learning_) {
        const UINT vk = (UINT)wp;
        if (vk == VK_ESCAPE) {
          learning_ = 0;
          hotkeys_.Apply(hwnd, cfg_.s.hotkeys);
          return 0;
        }
        if (IsModifierKey(vk)) return 0;
        UINT mods = 0;
        if (GetKeyState(VK_CONTROL) < 0) mods |= MOD_CONTROL;
        if (GetKeyState(VK_MENU) < 0) mods |= MOD_ALT;
        if (GetKeyState(VK_SHIFT) < 0) mods |= MOD_SHIFT;
        if (GetKeyState(VK_LWIN) < 0 || GetKeyState(VK_RWIN) < 0) mods |= MOD_WIN;
        const std::string name = FormatHotkey(mods, vk);
        if (!name.empty()) {
          cfg_.s.hotkeys[CmdConfigName((Cmd)learning_)] = name;
          learning_ = 0;
          hotkeys_.Apply(hwnd, cfg_.s.hotkeys);
          MarkDirty();
        }
        return 0;
      }
      break;
    default:
      break;
  }
  if (io && ImGui_ImplWin32_WndProcHandler(hwnd, msg, wp, lp)) return 1;

  switch (msg) {
    case WM_NCCALCSIZE:
      if (wp) {  // whole window is client area (own title bar); keep a frame when maximized
        if (IsZoomed(hwnd)) {
          auto* p = reinterpret_cast<NCCALCSIZE_PARAMS*>(lp);
          const int b = GetSystemMetricsForDpi(SM_CXSIZEFRAME, GetDpiForWindow(hwnd)) +
                        GetSystemMetricsForDpi(SM_CXPADDEDBORDER, GetDpiForWindow(hwnd));
          p->rgrc[0].left += b;
          p->rgrc[0].top += b;
          p->rgrc[0].right -= b;
          p->rgrc[0].bottom -= b;
        }
        return 0;
      }
      break;
    case WM_NCHITTEST: {
      POINT p{GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
      ScreenToClient(hwnd, &p);
      RECT rc;
      GetClientRect(hwnd, &rc);
      const int b = (int)(6 * (surf ? surf->dpiScale : 1.0f));
      if (!IsZoomed(hwnd)) {
        const bool l = p.x < b, r = p.x >= rc.right - b, t = p.y < b, bo = p.y >= rc.bottom - b;
        if (t && l) return HTTOPLEFT;
        if (t && r) return HTTOPRIGHT;
        if (bo && l) return HTBOTTOMLEFT;
        if (bo && r) return HTBOTTOMRIGHT;
        if (l) return HTLEFT;
        if (r) return HTRIGHT;
        if (t) return HTTOP;
        if (bo) return HTBOTTOM;
      }
      if (surf && PtInRect(&surf->caption, p)) return HTCAPTION;
      return HTCLIENT;
    }
    case WM_GETMINMAXINFO: {
      auto* mm = reinterpret_cast<MINMAXINFO*>(lp);
      const float k = surf ? surf->dpiScale : 1.0f;
      if (surf && surf->vr)
        mm->ptMinTrackSize = {kVrMinWidth, kVrMinHeight};
      else
        mm->ptMinTrackSize = {(LONG)(kMinWidth * k), (LONG)(kMinHeight * k)};
      return 0;
    }
    case WM_SIZE:
      if (wp != SIZE_MINIMIZED && surf && surf->swapChain) {
        surf->width = std::max<UINT>(LOWORD(lp), 8);
        surf->height = std::max<UINT>(HIWORD(lp), 8);
        surf->resizePending = true;
      }
      return 0;
    case WM_ENTERSIZEMOVE:
      if (surf) surf->inSizeMove = true;
      return 0;
    case WM_EXITSIZEMOVE:
      if (surf) {
        surf->inSizeMove = false;
        SaveWindowRect(*surf);
      }
      return 0;
    case WM_DPICHANGED: {
      if (!surf || surf->vr) return 0;  // the VR window keeps its pixel size
      surf->dpiScale = HIWORD(wp) / 96.0f;
      const RECT* r = reinterpret_cast<RECT*>(lp);
      SetWindowPos(hwnd, nullptr, r->left, r->top, r->right - r->left, r->bottom - r->top,
                   SWP_NOZORDER | SWP_NOACTIVATE);
      surf->fontsPending = true;
      return 0;
    }
    case WM_SYSCOMMAND:
      // A minimized window cannot be mirrored into VR: send it to the back instead.
      if ((wp & 0xFFF0) == SC_MINIMIZE) {
        SetWindowPos(hwnd, HWND_BOTTOM, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
        return 0;
      }
      if ((wp & 0xFFF0) == SC_KEYMENU) return 0;
      break;
    case WM_ACTIVATE:
      if (LOWORD(wp) == WA_INACTIVE && learning_) {
        learning_ = 0;
        hotkeys_.Apply(hwnd, cfg_.s.hotkeys);
      }
      break;
    case WM_HOTKEY:
      Execute((Cmd)wp);
      return 0;
    case WM_APP_REMOTE:
      Execute((Cmd)wp);
      return 0;
    case WM_APP_SMTC: {
      using B = winrt::Windows::Media::SystemMediaTransportControlsButton;
      switch ((B)wp) {
        case B::Play: Execute(Cmd::Play); break;
        case B::Pause: case B::Stop: Execute(Cmd::Stop); break;
        case B::Next: Execute(Cmd::Next); break;
        case B::Previous: Execute(Cmd::Prev); break;
        default: break;
      }
      return 0;
    }
    case WM_APP_PLAYER:
      OnPlayerEvent(wp);
      return 0;
    case WM_APP_RESOLVED: {
      std::unique_ptr<std::string> url(reinterpret_cast<std::string*>(lp));
      if (wp == playGen_ && resolving_ && wantPlay_) {
        resolving_ = false;
        streamUrl_ = *url;
        icy_.Start(streamUrl_);
        icyInfo_ = {};
        player_.Play(streamUrl_);
      }
      return 0;
    }
    case WM_APP_SEARCH: {
      std::unique_ptr<SearchResult> r(reinterpret_cast<SearchResult*>(lp));
      if (r->id == searchId_) {
        results_ = std::move(r->stations);
        searchState_ = r->error.empty() ? Search::Done : Search::Failed;
      }
      return 0;
    }
    case WM_CLOSE:
      if (surf && surf->vr) {  // closing the VR window (Alt+F4) only switches it off
        cfg_.s.vrWindow = false;
        vrPending_ = true;
        MarkDirty();
        return 0;
      }
      running_ = false;
      return 0;
    case WM_DESTROY:
      return 0;
    default:
      break;
  }
  return DefWindowProcW(hwnd, msg, wp, lp);
}

// ---------------------------------------------------------------------------
// radio logic
// ---------------------------------------------------------------------------

void App::Execute(Cmd c) {
  if (cfg_.s.playerMode) {
    MediaExecute(c);
    return;
  }
  switch (c) {
    case Cmd::PlayStop:
      if (wantPlay_)
        StopPlayback();
      else
        Execute(Cmd::Play);
      break;
    case Cmd::Play:
      if (wantPlay_) break;
      if (hasCurrent_)
        PlayStation(current_);
      else if (!cfg_.stations.empty())
        PlayStation(cfg_.stations[0]);
      break;
    case Cmd::Stop: StopPlayback(); break;
    case Cmd::Next: Step(+1); break;
    case Cmd::Prev: Step(-1); break;
    case Cmd::VolUp: ChangeVolume(+5); break;
    case Cmd::VolDown: ChangeVolume(-5); break;
    case Cmd::Mute:
      cfg_.s.muted = !cfg_.s.muted;
      ApplyVolume();
      MarkDirty();
      break;
    default: break;
  }
}

void App::PlayStation(const Station& st) {
  current_ = st;
  hasCurrent_ = true;
  wantPlay_ = true;
  retries_ = 0;
  retryAt_ = 0;
  errorText_.clear();
  if (cfg_.s.lastUrl != st.url) {
    cfg_.s.lastUrl = st.url;
    MarkDirty();
  }
  const int i = cfg_.Find(st.url);
  if (i >= 0) selected_ = i;
  Log("play '%s' %s", st.name.c_str(), st.url.c_str());
  StartStream();
}

void App::StartStream() {
  ++playGen_;
  player_.Stop();
  icy_.Stop();
  icyInfo_ = {};
  stateSince_ = NowSeconds();
  lastPlayerState_ = Player::State::Opening;
  resolving_ = true;
  // playlists (.pls/.m3u) are downloaded on a worker thread, then WM_APP_RESOLVED starts playback
  std::thread([hwnd = hwnd_, gen = playGen_, url = current_.url] {
    auto* resolved = new std::string(http::ResolvePlaylist(url));
    if (!PostMessageW(hwnd, WM_APP_RESOLVED, (WPARAM)gen, (LPARAM)resolved)) delete resolved;
  }).detach();
}

void App::StopPlayback(bool keepError) {
  wantPlay_ = false;
  resolving_ = false;
  retryAt_ = 0;
  ++playGen_;
  player_.Stop();
  icy_.Stop();
  if (!keepError) errorText_.clear();
}

void App::Step(int dir) {
  if (cfg_.stations.empty()) return;
  const int n = (int)cfg_.stations.size();
  int i = hasCurrent_ ? cfg_.Find(current_.url) : -1;
  i = i < 0 ? (dir > 0 ? 0 : n - 1) : (i + dir + n) % n;
  PlayStation(cfg_.stations[i]);
}

void App::ChangeVolume(int delta) {
  if (cfg_.s.playerMode) {
    if (mediaVol_.Found()) mediaVol_.SetVolume(std::clamp(mediaVol_.Volume() + delta, 0, 100));
    return;
  }
  cfg_.s.volume = std::clamp(cfg_.s.volume + delta, 0, 100);
  if (delta > 0) cfg_.s.muted = false;
  ApplyVolume();
  MarkDirty();
}

void App::OnPlayerEvent(WPARAM kind) {
  if (!wantPlay_ || resolving_) return;
  const Player::State st = player_.GetState();
  if (st != lastPlayerState_) {
    lastPlayerState_ = st;
    stateSince_ = NowSeconds();
  }
  if (st == Player::State::Playing) {
    retries_ = 0;
    errorText_.clear();
  }
  if (kind == 1 || kind == 2) {  // failed / stream ended: live radio should not end, reconnect
    switch (player_.LastFailure()) {
      case Player::Failure::Network: errorText_ = T(S::ErrNetwork); break;
      case Player::Failure::Format: errorText_ = T(S::ErrFormat); break;
      case Player::Failure::Spatial: errorText_ = T(S::ErrSpatial); break;
      case Player::Failure::Other: errorText_ = T(S::ErrOther); break;
      default: break;
    }
    if (retries_ < 5) {
      const double delay = 2.0 * (1 << retries_);
      ++retries_;
      retryAt_ = NowSeconds() + delay;
      player_.Stop();
      Log("reconnect %d in %.0f s", retries_, delay);
    } else {
      Log("giving up");
      StopPlayback(true);
      if (errorText_.empty()) errorText_ = T(S::ErrOther);
    }
  }
}

void App::Tick() {
  const double now = NowSeconds();
  if (wantPlay_ && retryAt_ > 0 && now >= retryAt_) {
    retryAt_ = 0;
    StartStream();
  }
  // watchdog: a stream that hangs while connecting/buffering for too long gets a fresh start
  if (wantPlay_ && retryAt_ == 0 && !resolving_) {
    const auto st = player_.GetState();
    if ((st == Player::State::Opening || st == Player::State::Buffering) && now - stateSince_ > 25.0) {
      Log("stalled, restarting");
      errorText_ = T(S::ErrNetwork);
      OnPlayerEvent(1);
    }
  }
  const bool playing = wantPlay_ && player_.GetState() == Player::State::Playing;
  UpdateMedia(now);
  UpdateDucking(now);
  UpdateJoystick(now);
  float levels[2]{};
  const bool spatial = player_.SpatialLevels(levels[0], levels[1]);
  meter_.Update(playing, spatial ? levels : nullptr);
  UpdateBars();
  if (hasCurrent_) {
    const auto info = icy_.Get();
    if (info.version != icyInfo_.version) icyInfo_ = info;
  }
  if (!cfg_.s.playerMode)
    player_.SetMediaInfo(icyInfo_.title.empty() ? CurrentName() : icyInfo_.title,
                         icyInfo_.title.empty() ? "ED Webradio" : CurrentName(), wantPlay_);
  if (dirty_ && now - dirtySince_ > 1.5) {
    dirty_ = false;
    cfg_.Save(cfgPath_);
  }
  if (confirmDelete_ >= 0 && now > confirmUntil_) confirmDelete_ = -1;
}

App::Disp App::Display() const {
  if (!wantPlay_) return errorText_.empty() ? Disp::Stopped : Disp::Error;
  if (retryAt_ > 0) return Disp::Retry;
  if (resolving_) return Disp::Connecting;
  switch (player_.GetState()) {
    case Player::State::Playing: return Disp::Live;
    case Player::State::Buffering: return Disp::Buffering;
    default: return Disp::Connecting;
  }
}

std::string App::CurrentName() const {
  if ((current_.name.empty() || current_.name == current_.url) && !icyInfo_.name.empty()) return icyInfo_.name;
  return current_.name;
}

// ---------------------------------------------------------------------------
// ducking: lower the radio while EDCoPilot (or another program) speaks or after game announcements
// ---------------------------------------------------------------------------

void App::ApplyVolume() {
  appliedGain_ = duckGain_;
  player_.SetVolume(cfg_.s.volume * duckGain_, cfg_.s.muted);
}

void App::UpdateDucking(double now) {
  const float dt = lastTick_ > 0 ? (float)std::min(now - lastTick_, 0.2) : 0.025f;
  lastTick_ = now;
  std::string reason;

  if (cfg_.s.duckPrograms && !cfg_.s.duckProgramNames.empty()) {
    std::string who;
    // about -36 dB: speech, but not the silence / dithering of an idle program
    if (duckMonitor_.Update(cfg_.s.duckProgramNames, &who) > 0.015f) {
      duckProgramUntil_ = now + 1.0;  // pauses between sentences do not bring the radio back up
      duckProgramWho_ = who.substr(0, who.rfind('.'));
    }
    if (now < duckProgramUntil_) reason = duckProgramWho_;
  }
  if (cfg_.s.duckJournal) {
    for (const auto& e : journal_.Poll()) {
      if (std::find(cfg_.s.duckJournalEvents.begin(), cfg_.s.duckJournalEvents.end(), e) ==
          cfg_.s.duckJournalEvents.end())
        continue;
      duckJournalUntil_ = now + cfg_.s.duckJournalSeconds;
      duckJournalEvent_ = e;
      Log("journal %s: lowering the radio for %.0f s", e.c_str(), cfg_.s.duckJournalSeconds);
    }
    if (now < duckJournalUntil_ && reason.empty()) reason = "Elite: " + duckJournalEvent_;
  }
  duckReason_ = reason;

  const float target = reason.empty() ? 1.0f : cfg_.s.duckPercent / 100.0f;
  // down within ~0.3 s, back up over ~1.5 s
  const float rate = target < duckGain_ ? dt / 0.3f : dt / 1.5f;
  duckGain_ += std::clamp(target - duckGain_, -rate, rate);
  if (std::abs(duckGain_ - appliedGain_) > 0.004f) ApplyVolume();
  mediaVol_.ApplyDuck(cfg_.s.playerMode ? duckGain_ : 1.0f);  // the controlled program is lowered too
}

// ---------------------------------------------------------------------------
// joystick: while the VR window is looked at in VR, the joystick controls the radio; Elite loses the
// focus meanwhile so it does not see the same inputs (same scheme as ED Road to Riches)
// ---------------------------------------------------------------------------

namespace {
constexpr int kJoyActions[] = {NavUp,          NavDown,        NavLeft,        NavRight,         NavSelect,
                               (int)Cmd::PlayStop, (int)Cmd::Next, (int)Cmd::Prev, (int)Cmd::VolUp, (int)Cmd::VolDown,
                               (int)Cmd::Mute};
}

const char* JoyActionName(int action) {
  switch (action) {
    case NavUp: return "menuUp";
    case NavDown: return "menuDown";
    case NavLeft: return "menuLeft";
    case NavRight: return "menuRight";
    case NavSelect: return "menuSelect";
    default: return CmdConfigName((Cmd)action);
  }
}

void App::ApplyJoyDefaults() {
  // default: the coolie hat (POV) of the first joystick that has one moves the highlight, its trigger
  // (button 1) presses the highlighted button
  for (const auto& [device, snap] : joyReader_.ReadAll()) {
    if (!joyReader_.HasPov(device)) continue;
    const std::string name = joyReader_.Name(device);
    auto& b = cfg_.s.joy.bindings;
    if (cfg_.s.joy.defaultsVersion == 1)  // replace the old defaults (hat = volume / station)
      for (Cmd c : {Cmd::VolUp, Cmd::VolDown, Cmd::Next, Cmd::Prev}) {
        const auto it = b.find(CmdConfigName(c));
        if (it != b.end() && it->second.kind == joy::Binding::Kind::Pov && it->second.device == device) b.erase(it);
      }
    b[JoyActionName(NavUp)] = {joy::Binding::Kind::Pov, 0, device, name};
    b[JoyActionName(NavRight)] = {joy::Binding::Kind::Pov, 90, device, name};
    b[JoyActionName(NavDown)] = {joy::Binding::Kind::Pov, 180, device, name};
    b[JoyActionName(NavLeft)] = {joy::Binding::Kind::Pov, 270, device, name};
    b[JoyActionName(NavSelect)] = {joy::Binding::Kind::Button, 1, device, name};
    cfg_.s.joy.defaultsVersion = 2;
    MarkDirty();
    Log("joystick: hat + trigger of '%s' assigned (menu)", name.c_str());
    return;
  }
}

// Highlight in the VR window: row 0 = radio / player, row 1 = previous / play / next, row 2 = volume - / + / mute,
// row 3 + i = station i (player: automatic, then the programs).
int App::NavListCount() const {
  return cfg_.s.playerMode ? 1 + (int)mediaInfo_.sources.size() : (int)cfg_.stations.size();
}

int App::NavCols(int row) const { return row == 0 ? 2 : row < 3 ? 3 : 1; }

void App::JoyNavigate(int action) {
  const int rows = 3 + NavListCount();
  navRow_ = std::clamp(navRow_, 0, rows - 1);
  const int cols = NavCols(navRow_);
  const int col = std::min(navCol_, cols - 1);
  switch (action) {
    case NavUp: navRow_ = navRow_ > 0 ? navRow_ - 1 : rows - 1; break;
    case NavDown: navRow_ = navRow_ < rows - 1 ? navRow_ + 1 : 0; break;
    case NavLeft:
      if (cols > 1) navCol_ = (col + cols - 1) % cols;
      break;
    case NavRight:
      if (cols > 1) navCol_ = (col + 1) % cols;
      break;
    default: break;
  }
  navScroll_ = true;
}

void App::JoyPress() {
  navRow_ = std::clamp(navRow_, 0, 2 + NavListCount());
  const int col = std::min(navCol_, NavCols(navRow_) - 1);
  flashRow_ = navRow_;
  flashCol_ = NavCols(navRow_) > 1 ? col : 0;
  flashUntil_ = NowSeconds() + 0.18;
  if (navRow_ == 0) {
    SetMode(col == 1);
  } else if (navRow_ == 1) {
    Execute(col == 0 ? Cmd::Prev : col == 1 ? Cmd::PlayStop : Cmd::Next);
  } else if (navRow_ == 2) {
    if (col == 0)
      ChangeVolume(-10);
    else if (col == 1)
      ChangeVolume(+10);
    else
      Execute(Cmd::Mute);
  } else if (cfg_.s.playerMode) {
    const int i = navRow_ - 3;
    SetMediaSource(i == 0 ? std::string() : mediaInfo_.sources[i - 1].id);
  } else {
    const Station st = cfg_.stations[navRow_ - 3];
    if (hasCurrent_ && current_.url == st.url && wantPlay_)
      StopPlayback();
    else
      PlayStation(st);
  }
}

bool App::NavFocus(int row, int col) const {
  if (!joyActive_ || !cur_ || !cur_->vr) return false;
  const int r = std::clamp(navRow_, 0, 2 + NavListCount());
  return r == row && (NavCols(r) == 1 || std::min(navCol_, NavCols(r) - 1) == col);
}

bool App::NavFlash(int row, int col) const { return time_ < flashUntil_ && flashRow_ == row && flashCol_ == col; }

void App::UpdateJoystick(double now) {
  auto& j = cfg_.s.joy;
  if (j.defaultsVersion < 2 && now >= joyDefaultsAt_) {  // no joystick yet: look again every few seconds
    joyDefaultsAt_ = now + 5.0;
    ApplyJoyDefaults();
  }

  if (joyLearning_) {
    const joy::Snapshots current = joyReader_.ReadAll();
    joy::Binding b;
    if (joy::DetectNew(joyBaseline_, current, b)) {
      b.name = joyReader_.Name(b.device);
      j.bindings[JoyActionName(joyLearning_)] = b;
      j.defaultsVersion = 2;
      joyLearning_ = 0;
      joyRepeater_.Reset();
      MarkDirty();
    } else if (now > joyLearnUntil_) {
      joyLearning_ = 0;
    } else {
      joy::StillHeld(joyBaseline_, current);  // released inputs can be learned
    }
  }

  std::vector<joy::Binding> bindings;
  std::vector<int> actions;
  for (int a : kJoyActions) {
    const auto it = j.bindings.find(JoyActionName(a));
    if (it == j.bindings.end() || !it->second.Valid()) continue;
    bindings.push_back(it->second);
    actions.push_back(a);
  }
  joy::Snapshots snaps = joyReader_.ReadFor(bindings);
  bool missing = false;
  for (const auto& b : bindings) missing |= !snaps.count(b.device);
  if (missing && now >= joyResolveAt_) {  // replugged / new device ids: find the devices by name
    joyResolveAt_ = now + 3.0;
    std::vector<joy::Binding*> ptrs;
    for (auto& [name, b] : j.bindings) ptrs.push_back(&b);
    std::vector<int> before;
    for (auto* b : ptrs) before.push_back(b->device);
    joyReader_.Resolve(ptrs);
    for (size_t i = 0; i < ptrs.size(); ++i)
      if (ptrs[i]->device != before[i]) MarkDirty();
  }
  joyHeld_.clear();
  for (size_t i = 0; i < bindings.size(); ++i)
    if (joy::Pressed(bindings[i], snaps) && std::find(joyHeld_.begin(), joyHeld_.end(), actions[i]) == joyHeld_.end())
      joyHeld_.push_back(actions[i]);

  gazeState_ = vr_.hwnd ? gaze_.State(j.overlayWindow) : joy::Gaze::NoWindow;
  joyActive_ = false;
  if (vr_.hwnd && j.enabled && !bindings.empty() && !joyLearning_) {
    const bool looking = gazeState_ == joy::Gaze::Looking;
    joyFocus_ = UpdateFocus(looking, now);
    if (looking && joyFocus_ != JoyFocus::Waiting) {
      joyActive_ = true;
      std::vector<int> repeating = {(int)Cmd::VolUp, (int)Cmd::VolDown, NavUp, NavDown, NavLeft, NavRight};
      if (navRow_ == 2 && navCol_ < 2) repeating.push_back(NavSelect);  // volume - / + repeat while held
      for (int a : joyRepeater_.Update(joyHeld_, repeating, now)) {
        if (a == NavSelect)
          JoyPress();
        else if (a >= NavUp)
          JoyNavigate(a);
        else
          Execute((Cmd)a);
      }
    } else {
      joyRepeater_.Track(joyHeld_);  // held while looking away: never fires later
    }
  } else {
    ReleaseFocus();
    joyFocus_ = JoyFocus::None;
    joyRepeater_.Track(joyHeld_);
  }
}

// Take Elite's focus while the VR window is looked at, so Elite ignores the joystick. Held: we have the
// focus; Waiting: Elite still has it, looked at too briefly (the joystick does nothing yet); None: no
// switching (off, Elite not in front, or refused by Windows - then Elite sees the inputs too).
App::JoyFocus App::UpdateFocus(bool looking, double now) {
  if (!cfg_.s.joy.takeFocus || !vr_.hwnd) {
    ReleaseFocus();
    return JoyFocus::None;
  }
  focusSwitch_.Check();
  const auto step = focusPolicy_.Update(looking, now);
  if (step == joy::FocusPolicy::Step::GiveBack && focusSwitch_.Holding()) focusSwitch_.GiveBack();
  if (!looking) return JoyFocus::None;
  if (focusSwitch_.Holding()) return JoyFocus::Held;
  if (!focusSwitch_.GameInFront()) return JoyFocus::None;  // Elite does not have the focus anyway
  if (step == joy::FocusPolicy::Step::Take && now >= focusRetry_) {
    if (focusSwitch_.Take(vr_.hwnd)) return JoyFocus::Held;
    focusRetry_ = now + 2.0;
    Log("joystick: Windows refused the focus change");
  }
  return focusSwitch_.Failed() ? JoyFocus::None : JoyFocus::Waiting;
}

void App::ReleaseFocus() {
  if (focusSwitch_.Holding()) focusSwitch_.GiveBack();
}

// ---------------------------------------------------------------------------
// player mode: YouTube Music, Spotify ... through the Windows media sessions
// ---------------------------------------------------------------------------

void App::SetMode(bool player) {
  if (cfg_.s.playerMode == player) return;
  cfg_.s.playerMode = player;
  MarkDirty();
  if (player) {
    StopPlayback();  // one music source at a time
    player_.SetOverlayEnabled(false);
    media_.SetActive(true);
    Log("mode: player");
  } else {
    if (mediaInfo_.Playing()) media_.Send(MediaRemote::Action::Pause);
    mediaKeepUntil_ = NowSeconds() + 2.0;  // so that the pause still gets sent
    mediaVol_.Restore();
    player_.SetOverlayEnabled(true);
    Log("mode: radio");
  }
}

void App::SetMediaSource(const std::string& id) {
  if (cfg_.s.mediaSource != id) {
    mediaVol_.Restore();
    cfg_.s.mediaSource = id;
    MarkDirty();
  }
  media_.SetPreferred(id);
}

void App::MediaExecute(Cmd c) {
  using A = MediaRemote::Action;
  switch (c) {
    case Cmd::PlayStop: media_.Send(A::PlayPause); break;
    case Cmd::Play: media_.Send(A::Play); break;
    case Cmd::Stop: media_.Send(A::Pause); break;
    case Cmd::Next: media_.Send(A::Next); break;
    case Cmd::Prev: media_.Send(A::Prev); break;
    case Cmd::VolUp: ChangeVolume(+5); break;
    case Cmd::VolDown: ChangeVolume(-5); break;
    case Cmd::Mute:
      if (mediaVol_.Found()) mediaVol_.SetMuted(!mediaVol_.Muted());
      break;
    default: break;
  }
}

void App::UpdateMedia(double now) {
  const bool pm = cfg_.s.playerMode;
  media_.SetActive(pm || now < mediaKeepUntil_);
  if (!pm) return;
  mediaInfo_ = media_.Get();
  mediaVol_.Update(mediaInfo_.has ? mediaInfo_.id : std::string());

  std::vector<uint8_t> px;
  int w = 0, h = 0;
  if (media_.TakeCover(coverVer_, px, w, h)) {
    coverSrv_ = nullptr;
    if (!px.empty() && w > 0 && h > 0) {
      D3D11_TEXTURE2D_DESC d{};
      d.Width = (UINT)w;
      d.Height = (UINT)h;
      d.MipLevels = 1;
      d.ArraySize = 1;
      d.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
      d.SampleDesc.Count = 1;
      d.Usage = D3D11_USAGE_IMMUTABLE;
      d.BindFlags = D3D11_BIND_SHADER_RESOURCE;
      const D3D11_SUBRESOURCE_DATA data{px.data(), (UINT)w * 4, 0};
      winrt::com_ptr<ID3D11Texture2D> tex;
      if (SUCCEEDED(device_->CreateTexture2D(&d, &data, tex.put())))
        device_->CreateShaderResourceView(tex.get(), nullptr, coverSrv_.put());
      coverW_ = w;
      coverH_ = h;
    }
  }
}

int App::CurVolume() const { return cfg_.s.playerMode ? mediaVol_.Volume() : cfg_.s.volume; }
bool App::CurMuted() const { return cfg_.s.playerMode ? mediaVol_.Muted() : cfg_.s.muted; }

void App::SetVolumeTo(int v) {
  if (cfg_.s.playerMode) {
    if (mediaVol_.Found()) mediaVol_.SetVolume(v);
    return;
  }
  cfg_.s.volume = std::clamp(v, 0, 100);
  cfg_.s.muted = false;
  ApplyVolume();
  MarkDirty();
}

bool App::Active() const { return cfg_.s.playerMode ? mediaInfo_.Playing() : wantPlay_; }

double App::MediaPos() const {
  double pos = mediaInfo_.position;
  if (mediaInfo_.Playing()) pos += NowSeconds() - mediaInfo_.sampledAt;
  return std::clamp(pos, 0.0, std::max(mediaInfo_.duration, 0.0));
}
