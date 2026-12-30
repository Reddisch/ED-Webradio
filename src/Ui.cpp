// The user interface: a cockpit-style panel (amber HUD lines on black, cut corners, segmented bars).
// Large click targets, because in VR it is operated with a controller ray or a pinch.

#include "App.h"

#include "Lang.h"
#include "Util.h"

#include <imgui.h>
#include <imgui_impl_dx11.h>
#include <imgui_stdlib.h>
#include <shellapi.h>

#include <cmath>
#include <cstdio>
#include <vector>

namespace {

struct Theme {
  ImU32 accent, bright, mid, dim, faint, ghost, bg, ink, red, redDim;
  float fs = 19, line = 1;
} th;

ImU32 Rgb(const float c[3], float k, float a = 1.0f) {
  auto ch = [&](float v) { return (int)std::clamp(v * k * 255.0f, 0.0f, 255.0f); };
  return IM_COL32(ch(c[0]), ch(c[1]), ch(c[2]), (int)(a * 255));
}
ImU32 Lighten(const float c[3], float t) {
  float l[3];
  for (int i = 0; i < 3; ++i) l[i] = c[i] + (1.0f - c[i]) * t;
  return Rgb(l, 1.0f);
}
ImVec4 V4(ImU32 c) { return ImGui::ColorConvertU32ToFloat4(c); }
ImVec2 Add(ImVec2 a, ImVec2 b) { return {a.x + b.x, a.y + b.y}; }

// rectangle with the top-left and bottom-right corners cut off (the typical cockpit panel shape)
void CutPoly(ImVec2 a, ImVec2 b, float c, ImVec2 out[6]) {
  c = std::min({c, (b.x - a.x) * 0.5f, (b.y - a.y) * 0.5f});
  out[0] = {a.x + c, a.y};
  out[1] = {b.x, a.y};
  out[2] = {b.x, b.y - c};
  out[3] = {b.x - c, b.y};
  out[4] = {a.x, b.y};
  out[5] = {a.x, a.y + c};
}
void CutFill(ImDrawList* dl, ImVec2 a, ImVec2 b, float c, ImU32 col) {
  ImVec2 p[6];
  CutPoly(a, b, c, p);
  dl->AddConvexPolyFilled(p, 6, col);
}
void CutFrame(ImDrawList* dl, ImVec2 a, ImVec2 b, float c, ImU32 col, float t = 1.0f) {
  ImVec2 p[6];
  const float h = t * 0.5f;
  CutPoly({a.x + h, a.y + h}, {b.x - h, b.y - h}, c, p);
  dl->AddPolyline(p, 6, col, ImDrawFlags_Closed, t);
}

float TextW(ImFont* f, const char* s) { return f->CalcTextSizeA(f->FontSize, FLT_MAX, 0, s).x; }
float TextW(ImFont* f, const std::string& s) { return TextW(f, s.c_str()); }

std::string Ellipsize(ImFont* f, const std::string& s, float w) {
  if (TextW(f, s) <= w) return s;
  std::string r = s;
  while (!r.empty()) {
    size_t i = r.size() - 1;
    while (i > 0 && ((unsigned char)r[i] & 0xC0) == 0x80) --i;
    r.resize(i);
    if (TextW(f, r + "…") <= w) return r + "…";
  }
  return "…";
}

void Text(ImDrawList* dl, ImFont* f, ImVec2 p, ImU32 col, const std::string& s) {
  dl->AddText(f, f->FontSize, p, col, s.c_str());
}

void Marquee(ImDrawList* dl, ImFont* f, ImVec2 p, float w, ImU32 col, const std::string& text, double t) {
  const float tw = TextW(f, text);
  if (tw <= w) {
    Text(dl, f, p, col, text);
    return;
  }
  const float gap = f->FontSize * 3, period = tw + gap, speed = f->FontSize * 2.0f;
  const double hold = 2.5, cycle = hold + period / speed;
  const double ph = std::fmod(t, cycle);
  const float off = ph < hold ? 0.0f : (float)((ph - hold) * speed);
  dl->PushClipRect(p, {p.x + w, p.y + f->FontSize * 1.3f}, true);
  Text(dl, f, {p.x - off, p.y}, col, text);
  Text(dl, f, {p.x - off + period, p.y}, col, text);
  dl->PopClipRect();
}

enum Icon { IcPause, IcPlay, IcStop, IcPrev, IcNext, IcSpeaker, IcMute, IcMin, IcClose, IcPlus, IcCheck, IcUp, IcDown };

void DrawIcon(ImDrawList* dl, ImVec2 c, float s, Icon icon, ImU32 col) {
  const float h = s * 0.5f, t = std::max(1.5f, s * 0.11f);
  switch (icon) {
    case IcPlay:
      dl->AddTriangleFilled({c.x - h * 0.7f, c.y - h}, {c.x - h * 0.7f, c.y + h}, {c.x + h, c.y}, col);
      break;
    case IcPause:
      dl->AddRectFilled({c.x - h * 0.75f, c.y - h * 0.8f}, {c.x - h * 0.2f, c.y + h * 0.8f}, col);
      dl->AddRectFilled({c.x + h * 0.2f, c.y - h * 0.8f}, {c.x + h * 0.75f, c.y + h * 0.8f}, col);
      break;
    case IcStop: dl->AddRectFilled({c.x - h * 0.8f, c.y - h * 0.8f}, {c.x + h * 0.8f, c.y + h * 0.8f}, col); break;
    case IcPrev:
      dl->AddRectFilled({c.x - h, c.y - h * 0.8f}, {c.x - h + t * 1.2f, c.y + h * 0.8f}, col);
      dl->AddTriangleFilled({c.x + h, c.y - h * 0.8f}, {c.x + h, c.y + h * 0.8f}, {c.x - h * 0.6f, c.y}, col);
      break;
    case IcNext:
      dl->AddRectFilled({c.x + h - t * 1.2f, c.y - h * 0.8f}, {c.x + h, c.y + h * 0.8f}, col);
      dl->AddTriangleFilled({c.x - h, c.y - h * 0.8f}, {c.x - h, c.y + h * 0.8f}, {c.x + h * 0.6f, c.y}, col);
      break;
    case IcSpeaker:
    case IcMute: {
      const ImVec2 p[] = {{c.x - h, c.y - h * 0.32f}, {c.x - h * 0.45f, c.y - h * 0.32f}, {c.x + h * 0.1f, c.y - h * 0.85f},
                          {c.x + h * 0.1f, c.y + h * 0.85f}, {c.x - h * 0.45f, c.y + h * 0.32f}, {c.x - h, c.y + h * 0.32f}};
      dl->AddConvexPolyFilled(p, 6, col);
      if (icon == IcMute) {
        dl->AddLine({c.x + h * 0.4f, c.y - h * 0.35f}, {c.x + h, c.y + h * 0.35f}, col, t);
        dl->AddLine({c.x + h * 0.4f, c.y + h * 0.35f}, {c.x + h, c.y - h * 0.35f}, col, t);
      } else {
        dl->PathArcTo({c.x + h * 0.1f, c.y}, h * 0.5f, -0.9f, 0.9f, 8);
        dl->PathStroke(col, 0, t);
        dl->PathArcTo({c.x + h * 0.1f, c.y}, h * 0.9f, -0.9f, 0.9f, 10);
        dl->PathStroke(col, 0, t);
      }
      break;
    }
    case IcMin: dl->AddLine({c.x - h * 0.7f, c.y + h * 0.5f}, {c.x + h * 0.7f, c.y + h * 0.5f}, col, t); break;
    case IcClose:
      dl->AddLine({c.x - h * 0.6f, c.y - h * 0.6f}, {c.x + h * 0.6f, c.y + h * 0.6f}, col, t);
      dl->AddLine({c.x - h * 0.6f, c.y + h * 0.6f}, {c.x + h * 0.6f, c.y - h * 0.6f}, col, t);
      break;
    case IcPlus:
      dl->AddLine({c.x - h * 0.7f, c.y}, {c.x + h * 0.7f, c.y}, col, t);
      dl->AddLine({c.x, c.y - h * 0.7f}, {c.x, c.y + h * 0.7f}, col, t);
      break;
    case IcCheck: {
      const ImVec2 p[] = {{c.x - h * 0.7f, c.y}, {c.x - h * 0.2f, c.y + h * 0.5f}, {c.x + h * 0.7f, c.y - h * 0.5f}};
      dl->AddPolyline(p, 3, col, 0, t);
      break;
    }
    case IcUp: dl->AddTriangleFilled({c.x, c.y - h * 0.6f}, {c.x + h * 0.7f, c.y + h * 0.4f}, {c.x - h * 0.7f, c.y + h * 0.4f}, col); break;
    case IcDown: dl->AddTriangleFilled({c.x - h * 0.7f, c.y - h * 0.4f}, {c.x + h * 0.7f, c.y - h * 0.4f}, {c.x, c.y + h * 0.6f}, col); break;
  }
}

enum { BtnSelected = 1, BtnDisabled = 2, BtnDanger = 4, BtnFocus = 8 };  // BtnFocus: joystick highlight

struct BtnLook {
  ImU32 text;
  bool pressed;
};

// Frame + background of a button; returns whether it was clicked and the colour for its content.
BtnLook ButtonBase(const char* id, ImVec2 size, int flags) {
  const bool disabled = flags & BtnDisabled, danger = flags & BtnDanger, selected = flags & BtnSelected;
  const bool focus = flags & BtnFocus;
  const ImVec2 a = ImGui::GetCursorScreenPos(), b = Add(a, size);
  const bool clicked = ImGui::InvisibleButton(id, size) && !disabled;
  const bool hov = !disabled && ImGui::IsItemHovered(), held = !disabled && ImGui::IsItemActive();
  ImDrawList* dl = ImGui::GetWindowDrawList();
  const float c = std::min(size.y * 0.3f, th.fs * 0.55f);
  const ImU32 main = danger ? th.red : th.accent;
  if (selected || held)
    CutFill(dl, a, b, c, held && !selected ? th.bright : main);
  else
    CutFill(dl, a, b, c, hov ? th.faint : th.ghost);
  CutFrame(dl, a, b, c, disabled ? th.faint : (hov || selected) ? main : (danger ? th.redDim : th.dim), th.line);
  if (focus) {  // joystick highlight: bright double frame around the button
    const float t = std::max(2.0f, th.fs * 0.12f);
    if (!selected && !held) CutFill(dl, a, b, c, th.faint);
    CutFrame(dl, {a.x - t * 1.5f, a.y - t * 1.5f}, {b.x + t * 1.5f, b.y + t * 1.5f}, c + t, th.bright, t);
  }
  ImU32 text = th.accent;
  if (selected || held) text = th.ink;
  else if (disabled) text = th.dim;
  else if (danger) text = th.red;
  else if (hov || focus) text = th.bright;
  return {text, clicked};
}

bool HudButton(const char* id, const char* label, ImVec2 size, int flags = 0, ImFont* font = nullptr) {
  ImFont* f = font ? font : ImGui::GetFont();
  if (size.x <= 0) size.x = TextW(f, label) + th.fs * 1.6f;
  const ImVec2 a = ImGui::GetCursorScreenPos();
  const BtnLook look = ButtonBase(id, size, flags);
  const std::string text = Ellipsize(f, label, size.x - th.fs * 0.6f);
  const float tw = TextW(f, text);
  Text(ImGui::GetWindowDrawList(), f, {a.x + (size.x - tw) * 0.5f, a.y + (size.y - f->FontSize) * 0.5f}, look.text,
       text);
  return look.pressed;
}

bool IconButton(const char* id, Icon icon, ImVec2 size, int flags = 0, float iconScale = 0.42f) {
  const ImVec2 a = ImGui::GetCursorScreenPos();
  const BtnLook look = ButtonBase(id, size, flags);
  DrawIcon(ImGui::GetWindowDrawList(), {a.x + size.x * 0.5f, a.y + size.y * 0.5f}, size.y * iconScale, icon,
           look.text);
  return look.pressed;
}

// small square marker + label + line to the right edge
void SectionHeader(ImFont* f, const char* label) {
  ImGui::Dummy({0, th.fs * 0.35f});
  ImDrawList* dl = ImGui::GetWindowDrawList();
  const ImVec2 p = ImGui::GetCursorScreenPos();
  const float w = ImGui::GetContentRegionAvail().x;
  const float h = f->FontSize;
  dl->AddRectFilled({p.x, p.y + h * 0.25f}, {p.x + h * 0.5f, p.y + h * 0.75f}, th.accent);
  Text(dl, f, {p.x + h * 0.9f, p.y}, th.accent, label);
  const float x = p.x + h * 1.4f + TextW(f, label);
  dl->AddLine({x, p.y + h * 0.5f}, {p.x + w, p.y + h * 0.5f}, th.dim, th.line);
  ImGui::Dummy({w, h * 1.25f});
}

bool Toggle(const char* id, const char* label, bool* v) {
  ImFont* f = ImGui::GetFont();
  const float h = th.fs * 1.7f;
  const float w = ImGui::GetContentRegionAvail().x;
  const ImVec2 a = ImGui::GetCursorScreenPos();
  const bool clicked = ImGui::InvisibleButton(id, {w, h});
  const bool hov = ImGui::IsItemHovered();
  if (clicked) *v = !*v;
  ImDrawList* dl = ImGui::GetWindowDrawList();
  if (hov) CutFill(dl, a, {a.x + w, a.y + h}, th.fs * 0.4f, th.ghost);
  const float bs = th.fs * 1.0f;
  const ImVec2 b0{a.x + th.fs * 0.35f, a.y + (h - bs) * 0.5f}, b1{b0.x + bs, b0.y + bs};
  dl->AddRect(b0, b1, hov ? th.accent : th.mid, 0, 0, th.line * 1.5f);
  if (*v) dl->AddRectFilled({b0.x + bs * 0.22f, b0.y + bs * 0.22f}, {b1.x - bs * 0.22f, b1.y - bs * 0.22f}, th.accent);
  Text(dl, f, {b1.x + th.fs * 0.6f, a.y + (h - f->FontSize) * 0.5f}, hov ? th.bright : th.accent, label);
  return clicked;
}

void WrappedText(ImU32 col, const char* text) {
  ImGui::PushStyleColor(ImGuiCol_Text, col);
  ImGui::TextWrapped("%s", text);
  ImGui::PopStyleColor();
}

std::string StationDetails(const Station& st) {
  std::string s;
  auto add = [&](const std::string& part) {
    if (part.empty()) return;
    if (!s.empty()) s += "  ·  ";
    s += part;
  };
  add(st.genre);
  std::string fmt = st.codec;
  if (st.bitrate > 0) fmt += (fmt.empty() ? "" : " ") + std::to_string(st.bitrate) + " KBPS";
  add(fmt);
  add(st.country);
  return s;
}

void MediaStatusLabel(const MediaInfo& m, std::string& s, ImU32& c) {
  if (!m.has) {
    s = T(S::MsNone);
    c = th.dim;
    return;
  }
  switch (m.status) {
    case MediaInfo::Status::Playing: s = T(S::MsPlaying); c = th.bright; break;
    case MediaInfo::Status::Paused: s = T(S::MsPaused); c = th.mid; break;
    case MediaInfo::Status::Changing: s = T(S::MsChanging); c = th.mid; break;
    default: s = T(S::MsStopped); c = th.dim; break;
  }
}

}  // namespace

// ---------------------------------------------------------------------------

void App::ApplyStyle() {
  ImGuiStyle& st = ImGui::GetStyle();
  st = ImGuiStyle();
  const float f = fs_;
  st.WindowPadding = {f * 0.75f, f * 0.5f};
  st.FramePadding = {f * 0.45f, f * 0.32f};
  st.ItemSpacing = {f * 0.4f, f * 0.4f};
  st.ItemInnerSpacing = {f * 0.3f, f * 0.3f};
  st.ScrollbarSize = f * 0.6f;
  st.GrabMinSize = f * 1.0f;
  st.WindowRounding = st.ChildRounding = st.FrameRounding = st.ScrollbarRounding = st.GrabRounding = 0;
  st.PopupRounding = st.TabRounding = 0;
  st.WindowBorderSize = st.ChildBorderSize = st.PopupBorderSize = 0;
  st.FrameBorderSize = 1;
  st.AntiAliasedLines = st.AntiAliasedFill = true;
  UpdateTheme();
}

void App::UpdateTheme() {
  const float* c = cfg_.s.hud;
  th.fs = fs_;
  th.line = std::max(1.0f, std::round(fs_ / 16.0f));
  th.accent = Rgb(c, 1.0f);
  th.bright = Lighten(c, 0.45f);
  th.mid = Rgb(c, 0.72f);
  th.dim = Rgb(c, 0.42f);
  th.faint = Rgb(c, 1.0f, 0.18f);
  th.ghost = Rgb(c, 1.0f, 0.06f);
  th.bg = Rgb(c, 0.035f);
  th.bg = IM_COL32(std::min(255, (int)(8 + c[0] * 4)), std::min(255, (int)(7 + c[1] * 4)),
                   std::min(255, (int)(6 + c[2] * 4)), 255);
  th.ink = IM_COL32(8, 6, 4, 255);
  th.red = IM_COL32(255, 72, 52, 255);
  th.redDim = IM_COL32(150, 40, 30, 255);

  ImVec4* col = ImGui::GetStyle().Colors;
  col[ImGuiCol_Text] = V4(th.accent);
  col[ImGuiCol_TextDisabled] = V4(th.dim);
  col[ImGuiCol_WindowBg] = {0, 0, 0, 0};
  col[ImGuiCol_ChildBg] = {0, 0, 0, 0};
  col[ImGuiCol_PopupBg] = V4(th.bg);
  col[ImGuiCol_Border] = V4(th.dim);
  col[ImGuiCol_FrameBg] = V4(th.ghost);
  col[ImGuiCol_FrameBgHovered] = V4(th.faint);
  col[ImGuiCol_FrameBgActive] = V4(th.faint);
  col[ImGuiCol_ScrollbarBg] = V4(th.ghost);
  col[ImGuiCol_ScrollbarGrab] = V4(th.dim);
  col[ImGuiCol_ScrollbarGrabHovered] = V4(th.accent);
  col[ImGuiCol_ScrollbarGrabActive] = V4(th.bright);
  col[ImGuiCol_SliderGrab] = V4(th.accent);
  col[ImGuiCol_SliderGrabActive] = V4(th.bright);
  col[ImGuiCol_CheckMark] = V4(th.accent);
  col[ImGuiCol_TextSelectedBg] = V4(Rgb(c, 1.0f, 0.35f));
  col[ImGuiCol_NavCursor] = {0, 0, 0, 0};
}

void App::DrawUi() {
  UpdateTheme();
  const ImGuiIO& io = ImGui::GetIO();
  ImGui::SetNextWindowPos({0, 0});
  ImGui::SetNextWindowSize(io.DisplaySize);
  ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {fs_ * 0.75f, fs_ * 0.4f});
  ImGui::Begin("##root", nullptr,
               ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize |
                   ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoSavedSettings |
                   ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoScrollWithMouse |
                   ImGuiWindowFlags_NoScrollbar);
  ImGui::PopStyleVar();
  DrawBackground();
  DrawHeader(std::round(fs_ * 2.7f));
  ImGui::Dummy({0, fs_ * 0.2f});
  DrawModeSwitch(std::round(fs_ * 1.6f));
  ImGui::Dummy({0, fs_ * 0.1f});
  if (cfg_.s.playerMode)
    DrawMediaPanel(std::round(fs_ * 7.0f));
  else
    DrawNowPlaying(std::round(fs_ * 7.0f));
  ImGui::Dummy({0, fs_ * 0.1f});
  DrawSignal(std::round(fs_ * 2.6f));
  DrawTransport(std::round(fs_ * 2.6f));
  ImGui::Dummy({0, fs_ * 0.15f});
  DrawTabs(std::round(fs_ * 2.0f));

  const float remaining = ImGui::GetContentRegionAvail().y;
  ImGui::BeginChild("##content", {0, std::max(remaining, fs_ * 3)}, ImGuiChildFlags_None,
                    ImGuiWindowFlags_NoBackground);
  ImGui::Dummy({0, fs_ * 0.2f});
  if (cfg_.s.playerMode) {
    if (playerTab_ == 0)
      DrawSources(false);
    else
      DrawOptions();
  } else {
    switch (tab_) {
      case 0: DrawStations(); break;
      case 1: DrawSearch(); break;
      default: DrawOptions(); break;
    }
  }
  ImGui::Dummy({0, fs_ * 0.6f});
  ImGui::EndChild();
  ImGui::End();
}

void App::DrawBackground() {
  ImDrawList* dl = ImGui::GetBackgroundDrawList();
  const ImVec2 size = ImGui::GetIO().DisplaySize;
  dl->AddRectFilled({0, 0}, size, th.bg);
  // faint grid like a sensor display
  const float step = std::round(fs_ * 1.6f);
  const ImU32 grid = Rgb(cfg_.s.hud, 1.0f, 0.035f);
  for (float x = step; x < size.x; x += step) dl->AddLine({x, 0}, {x, size.y}, grid);
  for (float y = step; y < size.y; y += step) dl->AddLine({0, y}, {size.x, y}, grid);
  // soft glow from the top
  dl->AddRectFilledMultiColor({0, 0}, {size.x, size.y * 0.4f}, Rgb(cfg_.s.hud, 1.0f, 0.07f),
                              Rgb(cfg_.s.hud, 1.0f, 0.07f), IM_COL32(0, 0, 0, 0), IM_COL32(0, 0, 0, 0));
  // outer frame with corner brackets
  const float m = std::round(fs_ * 0.25f), L = fs_ * 1.6f, t = th.line * 2;
  dl->AddRect({m, m}, {size.x - m, size.y - m}, th.faint, 0, 0, th.line);
  const ImVec2 corners[4] = {{m, m}, {size.x - m, m}, {m, size.y - m}, {size.x - m, size.y - m}};
  for (int i = 0; i < 4; ++i) {
    const float sx = (i % 2) ? -1.0f : 1.0f, sy = (i / 2) ? -1.0f : 1.0f;
    const ImVec2 c = corners[i];
    dl->AddLine(c, {c.x + sx * L, c.y}, th.accent, t);
    dl->AddLine(c, {c.x, c.y + sy * L}, th.accent, t);
  }
}

void App::DrawHeader(float h) {
  ImDrawList* dl = ImGui::GetWindowDrawList();
  const ImVec2 p = ImGui::GetCursorScreenPos();
  const float w = ImGui::GetContentRegionAvail().x;

  // emblem: transmitter with radio waves
  const ImVec2 e{p.x + h * 0.38f, p.y + h * 0.6f};
  dl->AddCircleFilled(e, h * 0.07f, th.accent);
  for (int i = 1; i <= 3; ++i) {
    const float r = h * 0.11f * i + h * 0.02f;
    const float pulse = 0.5f + 0.5f * (float)std::sin(time_ * 3.0 - i * 0.9);
    const ImU32 c = Active() ? Rgb(cfg_.s.hud, 1.0f, 0.35f + 0.65f * pulse) : th.dim;
    dl->PathArcTo(e, r, -3.14159265f * 0.25f - 3.14159265f * 0.5f, 3.14159265f * 0.25f - 3.14159265f * 0.5f, 10);
    dl->PathStroke(c, 0, th.line * 1.6f);
  }
  dl->AddLine({e.x, e.y}, {e.x, p.y + h * 0.92f}, th.accent, th.line * 1.6f);

  const float tx = p.x + h * 0.85f;
  Text(dl, fontLarge_, {tx, p.y + h * 0.04f}, th.accent, "ED WEBRADIO");
  Text(dl, fontSmall_, {tx + fs_ * 0.05f, p.y + h * 0.04f + fontLarge_->FontSize * 1.02f}, th.mid, T(S::AppSub));

  // window buttons
  const float bs = std::round(h * 0.62f);
  const float bx = p.x + w - bs * 2 - fs_ * 0.3f;
  ImGui::SetCursorScreenPos({bx, p.y + (h - bs) * 0.4f});
  if (IconButton("##min", IcMin, {bs, bs})) SendMessageW(hwnd_, WM_SYSCOMMAND, SC_MINIMIZE, 0);
  if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", T(S::ToBack));
  ImGui::SameLine(0, fs_ * 0.3f);
  if (IconButton("##close", IcClose, {bs, bs}, BtnDanger)) PostMessageW(hwnd_, WM_CLOSE, 0, 0);
  if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", T(S::Quit));

  // galactic date and time (UTC, like in the game: year + 1286)
  SYSTEMTIME st;
  GetSystemTime(&st);
  static const char* months[] = {"JAN", "FEB", "MAR", "APR", "MAY", "JUN", "JUL", "AUG", "SEP", "OCT", "NOV", "DEC"};
  char date[32], clock[32];
  snprintf(date, sizeof(date), "%02d %s %d", st.wDay, months[(st.wMonth + 11) % 12], st.wYear + 1286);
  snprintf(clock, sizeof(clock), "%02d:%02d UTC", st.wHour, st.wMinute);
  const float rx = bx - fs_ * 0.7f;
  if (rx - std::max(TextW(fontSmall_, date), TextW(fontSmall_, clock)) > tx + TextW(fontLarge_, "ED WEBRADIO") + fs_) {
    Text(dl, fontSmall_, {rx - TextW(fontSmall_, date), p.y + h * 0.14f}, th.mid, date);
    Text(dl, fontSmall_, {rx - TextW(fontSmall_, clock), p.y + h * 0.14f + fontSmall_->FontSize * 1.15f}, th.accent,
         clock);
  }

  // underline: thick segment on the left, thin line to the right
  const float y = p.y + h - th.line;
  dl->AddLine({p.x, y}, {p.x + w, y}, th.dim, th.line);
  dl->AddRectFilled({p.x, y - th.line * 1.5f}, {p.x + w * 0.28f, y + th.line * 1.5f}, th.accent);
  dl->AddTriangleFilled({p.x + w * 0.28f, y - th.line * 1.5f}, {p.x + w * 0.28f + th.line * 6, y - th.line * 1.5f},
                        {p.x + w * 0.28f, y + th.line * 1.5f}, th.accent);

  cur_->caption = {(LONG)p.x, 0, (LONG)(bx - fs_ * 0.2f), (LONG)(p.y + h)};
  ImGui::SetCursorScreenPos(p);
  ImGui::Dummy({w, h});
}

void App::DrawNowPlaying(float h) {
  ImDrawList* dl = ImGui::GetWindowDrawList();
  const ImVec2 p = ImGui::GetCursorScreenPos();
  const float w = ImGui::GetContentRegionAvail().x;
  const float tabH = std::round(fontSmall_->FontSize * 1.45f);
  const ImVec2 a{p.x, p.y + tabH}, b{p.x + w, p.y + h};
  const float cut = fs_ * 0.9f;

  // header tab with the panel title
  const char* title = T(S::NowPlaying);
  const float tabW = TextW(fontSmall_, title) + fs_ * 1.6f;
  {
    const ImVec2 t[] = {{p.x, p.y}, {p.x + tabW, p.y}, {p.x + tabW + tabH, p.y + tabH}, {p.x, p.y + tabH}};
    dl->AddConvexPolyFilled(t, 4, th.accent);
    Text(dl, fontSmall_, {p.x + fs_ * 0.5f, p.y + (tabH - fontSmall_->FontSize) * 0.5f}, th.ink, title);
  }
  CutFill(dl, a, b, cut, th.ghost);
  CutFrame(dl, a, b, cut, th.mid, th.line);

  // status chip (top right)
  const Disp d = Display();
  std::string status;
  ImU32 sc = th.dim;
  const int dots = (int)(time_ * 3) % 4;
  switch (d) {
    case Disp::Stopped: status = T(S::StStopped); break;
    case Disp::Connecting: status = std::string(T(S::StConnecting)) + std::string(dots, '.'); sc = th.mid; break;
    case Disp::Buffering: {
      const int pct = (int)(player_.BufferProgress() * 100);
      status = std::string(T(S::StBuffering)) + (pct > 0 && pct < 100 ? " " + std::to_string(pct) + "%" : std::string(dots, '.'));
      sc = th.mid;
      break;
    }
    case Disp::Live: status = T(S::StLive); sc = th.bright; break;
    case Disp::Retry: status = std::string(T(S::StRetry)) + " " + std::to_string(retries_) + "/5"; sc = th.red; break;
    case Disp::Error: status = T(S::StError); sc = th.red; break;
  }
  {
    const float sw = TextW(fontSmall_, status);
    const float dotR = fontSmall_->FontSize * 0.28f;
    const float x = b.x - fs_ * 0.8f - sw;
    const float y = p.y + (tabH - fontSmall_->FontSize) * 0.5f;
    const bool blink = d == Disp::Live ? true : (d == Disp::Stopped ? false : std::fmod(time_, 1.0) < 0.5);
    dl->AddCircleFilled({x - dotR * 2.2f, y + fontSmall_->FontSize * 0.52f}, dotR, blink ? sc : th.faint);
    Text(dl, fontSmall_, {x, y}, sc, status);
  }

  const float pad = fs_ * 0.9f;
  const float innerW = w - pad * 2;
  float y = a.y + fs_ * 0.55f;
  if (!hasCurrent_) {
    Text(dl, fontLarge_, {a.x + pad, y}, th.dim, Ellipsize(fontLarge_, T(S::NoStation), innerW));
    Text(dl, fontBase_, {a.x + pad, y + fontLarge_->FontSize * 1.25f}, th.dim, T(S::PickStation));
  } else {
    Text(dl, fontLarge_, {a.x + pad, y}, th.bright, Ellipsize(fontLarge_, CurrentName(), innerW));
    y += fontLarge_->FontSize * 1.2f;
    // track title (or the error)
    std::string line;
    ImU32 lc = th.accent;
    if (!errorText_.empty() && (d == Disp::Error || d == Disp::Retry)) {
      line = errorText_;
      lc = th.red;
    } else if (!icyInfo_.title.empty()) {
      line = icyInfo_.title;
    } else {
      line = wantPlay_ ? T(S::NoTitle) : "";
      lc = th.dim;
    }
    // small marker in front of the title
    dl->AddTriangleFilled({a.x + pad, y + fontBase_->FontSize * 0.25f}, {a.x + pad, y + fontBase_->FontSize * 0.85f},
                          {a.x + pad + fontBase_->FontSize * 0.4f, y + fontBase_->FontSize * 0.55f}, lc);
    Marquee(dl, fontBase_, {a.x + pad + fs_ * 0.8f, y}, innerW - fs_ * 0.8f, lc, line, time_);
    y += fontBase_->FontSize * 1.45f;

    // details + save button
    Station info = current_;
    if (info.codec.empty()) info.codec = icyInfo_.codec;
    if (info.bitrate <= 0) info.bitrate = icyInfo_.bitrate;
    if (info.genre.empty()) info.genre = icyInfo_.genre;
    const bool saved = cfg_.Find(current_.url) >= 0;
    const float bh = std::round(fs_ * 1.5f);
    const char* blabel = saved ? T(S::Saved) : T(S::Save);
    const float bw = TextW(fontSmall_, blabel) + fs_ * 1.4f;
    const float detailsY = b.y - fs_ * 0.5f - bh;
    Text(dl, fontSmall_, {a.x + pad, detailsY + (bh - fontSmall_->FontSize) * 0.5f}, th.mid,
         Ellipsize(fontSmall_, StationDetails(info), innerW - bw - fs_ * 0.6f));
    ImGui::SetCursorScreenPos({b.x - pad - bw, detailsY});
    if (HudButton("##save", blabel, {bw, bh}, saved ? BtnDisabled : 0, fontSmall_)) {
      Station s = current_;
      s.name = CurrentName();
      if (s.codec.empty()) s.codec = icyInfo_.codec;
      if (s.bitrate <= 0) s.bitrate = icyInfo_.bitrate;
      cfg_.stations.push_back(s);
      selected_ = (int)cfg_.stations.size() - 1;
      MarkDirty();
    }
  }
  ImGui::SetCursorScreenPos(p);
  ImGui::Dummy({w, h});
}

void App::DrawSignal(float h) {
  ImDrawList* dl = ImGui::GetWindowDrawList();
  const ImVec2 p = ImGui::GetCursorScreenPos();
  const float w = ImGui::GetContentRegionAvail().x;

  // label column (desktop only)
  float labelW = 0;
  if (!cur_->vr) {
    labelW = TextW(fontSmall_, T(S::Signal)) + fs_ * 0.8f;
    Text(dl, fontSmall_, {p.x, p.y + (h - fontSmall_->FontSize) * 0.5f}, th.mid, T(S::Signal));
  }

  const int kBars = (int)std::size(bars_);
  const float x0 = p.x + labelW, x1 = p.x + w;
  const int n = std::clamp((int)((x1 - x0) / (fs_ * 0.62f)), 8, kBars);
  const float gap = std::max(2.0f, fs_ * 0.14f);
  const float bw = ((x1 - x0) - gap * (n - 1)) / n;
  const float segH = std::max(2.0f, std::round(fs_ * 0.16f)), segGap = std::max(1.0f, std::round(fs_ * 0.08f));
  const int segs = std::max(3, (int)((h - fs_ * 0.2f) / (segH + segGap)));

  // scanning sweep while connecting
  const Disp d = Display();
  const bool sweep = d == Disp::Connecting || d == Disp::Buffering || d == Disp::Retry;
  const float sweepPos = (float)std::fmod(time_ * 0.8, 1.0) * (n + 6) - 3;

  for (int i = 0; i < n; ++i) {
    const float bx = x0 + i * (bw + gap);
    int lit = (int)std::round(std::clamp(bars_[i * kBars / n], 0.0f, 1.0f) * segs);
    if (sweep) {
      const float dd = std::abs(i - sweepPos);
      lit = std::max(lit, dd < 3 ? (int)((1.0f - dd / 3) * segs * 0.35f) + 1 : 0);
    }
    for (int s = 0; s < segs; ++s) {
      const float y1 = p.y + h - s * (segH + segGap);
      const float y0 = y1 - segH;
      ImU32 c = th.ghost;
      if (s < lit) c = s == lit - 1 ? th.bright : (s > segs * 0.75f ? th.accent : th.mid);
      if (sweep && s < lit) c = th.dim;
      dl->AddRectFilled({bx, y0}, {bx + bw, y1}, c);
    }
  }
  ImGui::Dummy({w, h + fs_ * 0.35f});
}

// once per frame (both windows show the same bars)
void App::UpdateBars() {
  static float agc = 0.1f;  // automatic gain: the bars should move nicely at any volume
  float l = meter_.Left(), r = meter_.Right();
  if (cfg_.s.playerMode) mediaVol_.Peaks(l, r);
  const float level = std::max(l, r);
  agc = std::max(level, agc * 0.997f);
  const float norm = std::clamp(level / std::max(agc, 0.03f), 0.0f, 1.0f);
  const bool live = cfg_.s.playerMode ? mediaInfo_.Playing() : Display() == Disp::Live;
  const int n = (int)std::size(bars_);
  const double t = NowSeconds();
  for (int i = 0; i < n; ++i) {
    float target = 0;
    if (live) {
      const float wob =
          0.5f + 0.5f * (float)(std::sin(t * (5.1 + i * 0.37) + i * 1.9) * std::sin(t * (2.3 + i * 0.15) + i * 0.7));
      const float shape = 1.0f - 0.5f * (float)i / n + 0.15f * (float)std::sin(i * 0.45);
      target = norm * shape * (0.45f + 0.75f * wob);
    }
    bars_[i] = target > bars_[i] ? target : bars_[i] * 0.86f + target * 0.14f;
  }
}

void App::DrawTransport(float h) {
  ImDrawList* dl = ImGui::GetWindowDrawList();
  const ImVec2 p = ImGui::GetCursorScreenPos();
  const float w = ImGui::GetContentRegionAvail().x;
  const float gap = fs_ * 0.35f;
  const bool pm = cfg_.s.playerMode;
  const bool any = pm ? mediaInfo_.has : !cfg_.stations.empty();
  const bool playing = Active();
  const bool canPlay = pm ? mediaInfo_.has : (hasCurrent_ || any);
  const int volume = CurVolume();
  const bool muted = CurMuted();
  const bool volOk = !pm || mediaVol_.Found();

  if (IconButton("##prev", IcPrev, {h * 1.25f, h}, any ? 0 : BtnDisabled, 0.36f)) Execute(Cmd::Prev);
  ImGui::SameLine(0, gap);
  if (IconButton("##play", playing ? (pm ? IcPause : IcStop) : IcPlay, {h * 1.7f, h},
                 (playing ? BtnSelected : 0) | (canPlay ? 0 : BtnDisabled), 0.42f))
    Execute(Cmd::PlayStop);
  ImGui::SameLine(0, gap);
  if (IconButton("##next", IcNext, {h * 1.25f, h}, any ? 0 : BtnDisabled, 0.36f)) Execute(Cmd::Next);
  ImGui::SameLine(0, gap * 2.5f);
  if (IconButton("##mute", muted ? IcMute : IcSpeaker, {h, h}, (muted ? BtnDanger : 0) | (volOk ? 0 : BtnDisabled),
                 0.42f))
    Execute(Cmd::Mute);
  ImGui::SameLine(0, gap);

  // volume: segmented bar, click/drag to set, mouse wheel / swipe to change
  const ImVec2 v0 = ImGui::GetCursorScreenPos();
  const float pctW = TextW(fontBase_, "100%") + fs_ * 0.4f;
  const float vw = p.x + w - v0.x - pctW;
  if (vw > fs_ * 3) {
    ImGui::InvisibleButton("##volume", {vw, h});
    const bool hov = volOk && ImGui::IsItemHovered(), act = volOk && ImGui::IsItemActive();
    if (act) {
      const float t = std::clamp((ImGui::GetIO().MousePos.x - v0.x) / vw, 0.0f, 1.0f);
      const int v = (int)std::round(t * 20) * 5;
      if (v != volume || muted) SetVolumeTo(v);
    }
    if (hov && ImGui::GetIO().MouseWheel != 0) ChangeVolume(ImGui::GetIO().MouseWheel > 0 ? 5 : -5);

    const bool ducked = duckGain_ < 0.99f && !muted;
    std::string label = T(S::Volume);
    ImU32 lc = th.mid;
    if (!volOk) {
      label = T(S::VolNotFound);
      lc = th.dim;
    } else if (muted) {
      label = T(S::Muted);
      lc = th.red;
    } else if (ducked) {
      label = std::string(T(S::Volume)) + "  ▼ " + T(S::Ducked);
      lc = th.bright;
    }
    Text(dl, fontSmall_, {v0.x, v0.y - fontSmall_->FontSize * 0.05f}, lc, label);
    const int pips = 20;
    const float pg = std::max(2.0f, fs_ * 0.12f);
    const float pw = (vw - pg * (pips - 1)) / pips;
    const float top = v0.y + fontSmall_->FontSize * 1.15f, bottom = v0.y + h - fs_ * 0.1f;
    const int lit = volOk ? volume / 5 : 0;
    for (int i = 0; i < pips; ++i) {
      const float x = v0.x + i * (pw + pg);
      // rising height like a volume wedge
      const float y = top + (bottom - top) * 0.45f * (1.0f - (float)i / (pips - 1));
      ImU32 c = th.ghost;
      if (i < lit) c = muted ? th.dim : (i == lit - 1 ? th.bright : th.accent);
      else if (hov) c = th.faint;
      dl->AddRectFilled({x, y}, {x + pw, bottom}, c);
    }
    char pct[16];
    if (volOk)
      snprintf(pct, sizeof(pct), "%d%%", volume);
    else
      snprintf(pct, sizeof(pct), "—");
    Text(dl, fontBase_, {p.x + w - TextW(fontBase_, pct), v0.y + (h - fontBase_->FontSize) * 0.5f + fs_ * 0.3f},
         muted || !volOk ? th.dim : th.accent, pct);
  }
  ImGui::SetCursorScreenPos(p);
  ImGui::Dummy({w, h + fs_ * 0.2f});
}

void App::DrawTabs(float h) {
  ImDrawList* dl = ImGui::GetWindowDrawList();
  const ImVec2 p = ImGui::GetCursorScreenPos();
  const float w = ImGui::GetContentRegionAvail().x;
  const bool pm = cfg_.s.playerMode;
  const char* labels[] = {pm ? T(S::TabSources) : T(S::TabStations), pm ? T(S::TabOptions) : T(S::TabSearch),
                          T(S::TabOptions)};
  const int n = pm ? 2 : 3;
  int& tab = pm ? playerTab_ : tab_;
  const float gap = fs_ * 0.3f;
  const float tw = (w - gap * (n - 1)) / n;
  for (int i = 0; i < n; ++i) {
    ImGui::SetCursorScreenPos({p.x + i * (tw + gap), p.y});
    char id[16];
    snprintf(id, sizeof(id), "##tab%d", i);
    if (HudButton(id, labels[i], {tw, h}, tab == i ? BtnSelected : 0)) {
      tab = i;
      learning_ = 0;
      hotkeys_.Apply(hwnd_, cfg_.s.hotkeys);
    }
  }
  dl->AddLine({p.x, p.y + h + fs_ * 0.25f}, {p.x + w, p.y + h + fs_ * 0.25f}, th.mid, th.line);
  ImGui::SetCursorScreenPos(p);
  ImGui::Dummy({w, h + fs_ * 0.3f});
}

void App::DrawStations() {
  const float w = ImGui::GetContentRegionAvail().x;
  const float rh = std::round(fs_ * 2.55f);
  if (cfg_.stations.empty()) WrappedText(th.dim, T(S::EmptyList));

  for (int i = 0; i < (int)cfg_.stations.size(); ++i) {
    const Station& st = cfg_.stations[i];
    ImGui::PushID(i);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImVec2 a = ImGui::GetCursorScreenPos(), b{a.x + w, a.y + rh};
    const bool clicked = ImGui::InvisibleButton("##row", {w, rh});
    const bool hov = ImGui::IsItemHovered(), held = ImGui::IsItemActive();
    const bool isCurrent = hasCurrent_ && current_.url == st.url;
    const float cut = fs_ * 0.5f;
    if (isCurrent)
      CutFill(dl, a, b, cut, Rgb(cfg_.s.hud, 1.0f, held ? 0.4f : 0.24f));
    else if (hov || held)
      CutFill(dl, a, b, cut, held ? th.faint : th.ghost);
    if (hov || i == selected_ || isCurrent) CutFrame(dl, a, b, cut, isCurrent || hov ? th.accent : th.dim, th.line);
    if (isCurrent) dl->AddRectFilled({a.x + th.line, a.y + cut}, {a.x + fs_ * 0.22f, b.y - th.line}, th.accent);

    // left column: number or a little equalizer for the playing station
    const float lx = a.x + fs_ * 0.6f, colW = fs_ * 1.5f;
    if (isCurrent && wantPlay_) {
      for (int k = 0; k < 3; ++k) {
        const float hh = rh * (0.18f + 0.3f * (0.5f + 0.5f * (float)std::sin(time_ * (6 + k * 1.7) + k * 2)));
        const float x = lx + k * fs_ * 0.4f;
        dl->AddRectFilled({x, a.y + rh * 0.72f - hh}, {x + fs_ * 0.26f, a.y + rh * 0.72f}, th.bright);
      }
    } else {
      char num[8];
      snprintf(num, sizeof(num), "%02d", i + 1);
      Text(dl, fontSmall_, {lx, a.y + (rh - fontSmall_->FontSize) * 0.5f}, th.dim, num);
    }
    const float tx = lx + colW, textW = b.x - tx - fs_ * 0.6f;
    Text(dl, fontBase_, {tx, a.y + rh * 0.12f}, isCurrent ? th.bright : th.accent,
         Ellipsize(fontBase_, st.name, textW));
    Text(dl, fontSmall_, {tx, a.y + rh * 0.12f + fontBase_->FontSize * 1.12f}, th.mid,
         Ellipsize(fontSmall_, StationDetails(st), textW));

    if (clicked) {
      if (selected_ != i) {
        renaming_ = false;
        confirmDelete_ = -1;
      }
      selected_ = i;
      if (!(isCurrent && wantPlay_)) PlayStation(st);
    }

    // actions for the selected station
    if (i == selected_) {
      const float bh = std::round(fs_ * 1.75f), gap = fs_ * 0.3f;
      ImGui::Dummy({0, fs_ * 0.05f});
      if (renaming_) {
        ImGui::SetNextItemWidth(w);
        if (renameFocus_) ImGui::SetKeyboardFocusHere();
        renameFocus_ = false;
        const bool enter = ImGui::InputText("##rename", &renameBuf_, ImGuiInputTextFlags_EnterReturnsTrue);
        const float half = (w - gap) / 2;
        if (HudButton("##rok", T(S::Ok), {half, bh}) || enter) {
          if (!Trim(renameBuf_).empty()) {
            cfg_.stations[i].name = Trim(renameBuf_);
            if (isCurrent) current_.name = cfg_.stations[i].name;
            MarkDirty();
          }
          renaming_ = false;
        }
        ImGui::SameLine(0, gap);
        if (HudButton("##rcancel", T(S::Cancel), {half, bh})) renaming_ = false;
      } else {
        const float bw = (w - gap * 3) / 4;
        const int n = (int)cfg_.stations.size();
        if (HudButton("##up", T(S::Up), {bw, bh}, i > 0 ? 0 : BtnDisabled, fontSmall_)) {
          std::swap(cfg_.stations[i], cfg_.stations[i - 1]);
          selected_ = i - 1;
          MarkDirty();
        }
        ImGui::SameLine(0, gap);
        if (HudButton("##down", T(S::Down), {bw, bh}, i < n - 1 ? 0 : BtnDisabled, fontSmall_)) {
          std::swap(cfg_.stations[i], cfg_.stations[i + 1]);
          selected_ = i + 1;
          MarkDirty();
        }
        ImGui::SameLine(0, gap);
        if (HudButton("##ren", T(S::Rename), {bw, bh}, 0, fontSmall_)) {
          renaming_ = true;
          renameFocus_ = true;
          renameBuf_ = cfg_.stations[i].name;
        }
        ImGui::SameLine(0, gap);
        const bool confirm = confirmDelete_ == i;
        if (HudButton("##del", confirm ? T(S::Sure) : T(S::Remove), {bw, bh}, BtnDanger | (confirm ? BtnSelected : 0),
                      fontSmall_)) {
          if (confirm) {
            cfg_.stations.erase(cfg_.stations.begin() + i);
            selected_ = -1;
            confirmDelete_ = -1;
            MarkDirty();
            ImGui::PopID();
            break;
          }
          confirmDelete_ = i;
          confirmUntil_ = NowSeconds() + 3.0;
        }
      }
      ImGui::Dummy({0, fs_ * 0.25f});
    }
    ImGui::PopID();
  }

  ImGui::Dummy({0, fs_ * 0.3f});
  const float bh = std::round(fs_ * 1.9f);
  if (!adding_) {
    if (HudButton("##add", T(S::AddStation), {w, bh})) {
      adding_ = true;
      addName_.clear();
      addUrl_.clear();
      addError_.clear();
    }
    return;
  }
  SectionHeader(fontSmall_, T(S::AddStation) + 2);
  ImGui::TextUnformatted(T(S::Name));
  ImGui::SetNextItemWidth(w);
  ImGui::InputText("##addname", &addName_);
  ImGui::TextUnformatted(T(S::Url));
  ImGui::SetNextItemWidth(w);
  ImGui::InputTextWithHint("##addurl", "https://", &addUrl_);
  if (!addError_.empty()) WrappedText(th.red, addError_.c_str());
  const float half = (w - fs_ * 0.3f) / 2;
  if (HudButton("##addok", T(S::SaveBtn), {half, bh}, BtnSelected)) {
    const std::string url = Trim(addUrl_);
    const std::string lc = ToLower(url);
    if (lc.rfind("http://", 0) != 0 && lc.rfind("https://", 0) != 0) {
      addError_ = T(S::UrlInvalid);
    } else {
      Station st;
      st.url = url;
      st.name = Trim(addName_);
      if (st.name.empty()) {  // host name as a first guess
        const auto s = url.find("//") + 2;
        st.name = url.substr(s, url.find_first_of("/:?", s) - s);
      }
      cfg_.stations.push_back(st);
      selected_ = (int)cfg_.stations.size() - 1;
      adding_ = false;
      MarkDirty();
      PlayStation(st);
    }
  }
  ImGui::SameLine(0, fs_ * 0.3f);
  if (HudButton("##addcancel", T(S::Cancel), {half, bh})) adding_ = false;
}

void App::StartSearch(const std::string& text, bool byTag) {
  if (Trim(text).empty()) return;
  ++searchId_;
  searchState_ = Search::Running;
  searchLabel_ = Upper(Trim(text));
  results_.clear();
  SearchStations(hwnd_, searchId_, text, byTag);
  ImGui::SetScrollY(0);
}

void App::DrawSearch() {
  const float w = ImGui::GetContentRegionAvail().x;
  const float gap = fs_ * 0.3f;
  const float bh = std::round(fs_ * 1.9f);
  const float bw = TextW(fontBase_, T(S::SearchBtn)) + fs_ * 2;

  // input field, as tall as the button
  ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, {fs_ * 0.5f, (bh - fontBase_->FontSize) * 0.5f});
  ImGui::SetNextItemWidth(w - bw - gap);
  const bool enter = ImGui::InputTextWithHint("##q", T(S::SearchHint), &searchText_, ImGuiInputTextFlags_EnterReturnsTrue);
  ImGui::PopStyleVar();
  ImGui::SameLine(0, gap);
  if (HudButton("##go", T(S::SearchBtn), {bw, bh}, BtnSelected) || enter) StartSearch(searchText_, false);

  // genre chips
  ImGui::Dummy({0, fs_ * 0.1f});
  static const char* genres[] = {"ambient", "space", "electronic", "synthwave", "chillout", "lounge", "rock",
                                 "metal", "jazz", "classical", "soundtrack", "80s", "pop", "news"};
  const float ch = std::round(fs_ * 1.55f);
  float x = 0;
  for (const char* g : genres) {
    const std::string label = Upper(g);
    const float cw = TextW(fontSmall_, label) + fs_ * 1.1f;
    if (x > 0 && x + cw > w) x = 0;
    else if (x > 0) ImGui::SameLine(0, gap);
    if (HudButton(g, label.c_str(), {cw, ch}, searchLabel_ == label ? BtnSelected : 0, fontSmall_)) {
      searchText_.clear();
      StartSearch(g, true);
    }
    x += cw + gap;
  }
  ImGui::Dummy({0, fs_ * 0.15f});

  switch (searchState_) {
    case Search::Idle: WrappedText(th.mid, T(S::SearchIntro)); break;
    case Search::Running: {
      std::string s = T(S::Scanning);
      WrappedText(th.accent, s.c_str());
      break;
    }
    case Search::Failed: WrappedText(th.red, T(S::SearchError)); break;
    case Search::Done: {
      char buf[256];
      snprintf(buf, sizeof(buf), "%zu %s  —  %s", results_.size(), T(S::Results), searchLabel_.c_str());
      SectionHeader(fontSmall_, buf);
      if (results_.empty()) WrappedText(th.dim, T(S::NoResults));
      break;
    }
  }

  const float rh = std::round(fs_ * 2.55f);
  const float addW = rh;
  for (int i = 0; i < (int)results_.size(); ++i) {
    const Station& st = results_[i];
    ImGui::PushID(i);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const float rw = w - addW - gap;
    const ImVec2 a = ImGui::GetCursorScreenPos(), b{a.x + rw, a.y + rh};
    const bool clicked = ImGui::InvisibleButton("##res", {rw, rh});
    const bool hov = ImGui::IsItemHovered(), held = ImGui::IsItemActive();
    const bool isCurrent = hasCurrent_ && current_.url == st.url;
    const float cut = fs_ * 0.5f;
    if (isCurrent)
      CutFill(dl, a, b, cut, Rgb(cfg_.s.hud, 1.0f, 0.24f));
    else if (hov || held)
      CutFill(dl, a, b, cut, held ? th.faint : th.ghost);
    if (hov || isCurrent) CutFrame(dl, a, b, cut, th.accent, th.line);
    const float tx = a.x + fs_ * 0.6f, textW = rw - fs_ * 1.2f;
    Text(dl, fontBase_, {tx, a.y + rh * 0.12f}, isCurrent ? th.bright : th.accent, Ellipsize(fontBase_, st.name, textW));
    Text(dl, fontSmall_, {tx, a.y + rh * 0.12f + fontBase_->FontSize * 1.12f}, th.mid,
         Ellipsize(fontSmall_, StationDetails(st), textW));
    if (clicked && !(isCurrent && wantPlay_)) {
      PlayStation(st);
      ReportStationClick(st.uuid);
    }
    ImGui::SameLine(0, gap);
    const bool saved = cfg_.Find(st.url) >= 0;
    if (IconButton("##add", saved ? IcCheck : IcPlus, {addW, rh}, saved ? BtnDisabled : 0, 0.32f)) {
      cfg_.stations.push_back(st);
      MarkDirty();
    }
    ImGui::PopID();
  }
  if (searchState_ == Search::Done || !results_.empty()) {
    ImGui::Dummy({0, fs_ * 0.2f});
    ImGui::PushFont(fontSmall_);
    WrappedText(th.dim, T(S::Source));
    ImGui::PopFont();
  }
}

void App::DrawOptions() {
  const float w = ImGui::GetContentRegionAvail().x;
  const float gap = fs_ * 0.3f;
  const float bh = std::round(fs_ * 1.8f);

  SectionHeader(fontSmall_, T(S::Language));
  {
    const float bw = (w - gap) / 2;
    if (HudButton("##de", "DEUTSCH", {bw, bh}, !g_english ? BtnSelected : 0)) {
      cfg_.s.language = "de";
      SetLanguage();
      MarkDirty();
    }
    ImGui::SameLine(0, gap);
    if (HudButton("##en", "ENGLISH", {bw, bh}, g_english ? BtnSelected : 0)) {
      cfg_.s.language = "en";
      SetLanguage();
      MarkDirty();
    }
  }

  SectionHeader(fontSmall_, T(S::HudColor));
  {
    static const float presets[][3] = {{1.0f, 0.46f, 0.0f}, {1.0f, 0.72f, 0.12f}, {0.35f, 1.0f, 0.4f},
                                       {0.2f, 0.85f, 1.0f}, {0.38f, 0.56f, 1.0f}, {0.78f, 0.42f, 1.0f},
                                       {1.0f, 0.3f, 0.3f},  {0.9f, 0.9f, 0.92f}};
    const int n = (int)std::size(presets);
    const float sw = (w - gap * (n - 1)) / n;
    const float sh = std::min(sw, fs_ * 1.9f);
    for (int i = 0; i < n; ++i) {
      if (i) ImGui::SameLine(0, gap);
      ImGui::PushID(i);
      const ImVec2 a = ImGui::GetCursorScreenPos();
      if (ImGui::InvisibleButton("##sw", {sw, sh})) {
        memcpy(cfg_.s.hud, presets[i], sizeof(cfg_.s.hud));
        MarkDirty();
      }
      const bool hov = ImGui::IsItemHovered();
      const bool sel = std::abs(cfg_.s.hud[0] - presets[i][0]) + std::abs(cfg_.s.hud[1] - presets[i][1]) +
                           std::abs(cfg_.s.hud[2] - presets[i][2]) < 0.01f;
      ImDrawList* dl = ImGui::GetWindowDrawList();
      const float in = fs_ * 0.22f;
      CutFill(dl, {a.x + in, a.y + in}, {a.x + sw - in, a.y + sh - in}, fs_ * 0.35f, Rgb(presets[i], 1.0f));
      if (sel || hov) CutFrame(dl, a, {a.x + sw, a.y + sh}, fs_ * 0.45f, sel ? th.bright : th.mid, th.line * 1.5f);
      ImGui::PopID();
    }
    const char* names[] = {"R", "G", "B"};
    for (int i = 0; i < 3; ++i) {
      ImGui::PushID(100 + i);
      ImGui::TextUnformatted(names[i]);
      ImGui::SameLine(fs_ * 1.5f);
      ImGui::SetNextItemWidth(w - fs_ * 1.5f);
      if (ImGui::SliderFloat("##c", &cfg_.s.hud[i], 0.05f, 1.0f, "%.2f")) MarkDirty();
      ImGui::PopID();
    }
  }

  SectionHeader(fontSmall_, T(S::UiSize));
  {
    const float bw = bh * 1.4f;
    if (HudButton("##smaller", "-", {bw, bh}, cfg_.s.uiScale > 0.65f ? 0 : BtnDisabled)) {
      cfg_.s.uiScale = std::max(0.6f, std::round((cfg_.s.uiScale - 0.1f) * 10) / 10);
      main_.fontsPending = true;
      MarkDirty();
    }
    ImGui::SameLine(0, gap);
    char pct[16];
    snprintf(pct, sizeof(pct), "%d %%", (int)std::round(cfg_.s.uiScale * 100));
    const ImVec2 a = ImGui::GetCursorScreenPos();
    const float tw = fs_ * 4.5f;
    Text(ImGui::GetWindowDrawList(), fontBase_, {a.x + (tw - TextW(fontBase_, pct)) * 0.5f, a.y + (bh - fs_) * 0.5f},
         th.bright, pct);
    ImGui::Dummy({tw, bh});
    ImGui::SameLine(0, gap);
    if (HudButton("##bigger", "+", {bw, bh}, cfg_.s.uiScale < 2.45f ? 0 : BtnDisabled)) {
      cfg_.s.uiScale = std::min(2.5f, std::round((cfg_.s.uiScale + 0.1f) * 10) / 10);
      main_.fontsPending = true;
      MarkDirty();
    }
  }

  SectionHeader(fontSmall_, T(S::Behaviour));
  if (Toggle("##autoplay", T(S::Autoplay), &cfg_.s.autoplay)) MarkDirty();
  if (Toggle("##ontop", T(S::OnTop), &cfg_.s.alwaysOnTop)) {
    SetWindowPos(hwnd_, cfg_.s.alwaysOnTop ? HWND_TOPMOST : HWND_NOTOPMOST, 0, 0, 0, 0,
                 SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    MarkDirty();
  }

  SectionHeader(fontSmall_, T(S::Hotkeys));
  {
    struct Row {
      Cmd cmd;
      S label;
    };
    const Row rows[] = {{Cmd::PlayStop, S::HkPlayStop}, {Cmd::Next, S::HkNext},       {Cmd::Prev, S::HkPrev},
                        {Cmd::VolUp, S::HkVolUp},       {Cmd::VolDown, S::HkVolDown}, {Cmd::Mute, S::HkMute}};
    const float clearW = bh;
    const float assignW = TextW(fontSmall_, T(S::Assign)) + fs_ * 1.4f;
    const float labelW = std::min(w * 0.38f, fs_ * 9.0f);
    for (const auto& r : rows) {
      ImGui::PushID((int)r.cmd);
      ImDrawList* dl = ImGui::GetWindowDrawList();
      const ImVec2 a = ImGui::GetCursorScreenPos();
      Text(dl, fontBase_, {a.x, a.y + (bh - fs_) * 0.5f}, th.accent, Ellipsize(fontBase_, T(r.label), labelW - gap));
      const bool learning = learning_ == (int)r.cmd;
      std::string key;
      ImU32 kc = th.bright;
      if (learning) {
        key = T(S::PressKey);
        kc = std::fmod(time_, 0.8) < 0.4 ? th.bright : th.mid;
      } else {
        auto it = cfg_.s.hotkeys.find(CmdConfigName(r.cmd));
        key = it == cfg_.s.hotkeys.end() || it->second.empty() ? T(S::HkNone) : it->second;
        const auto state = hotkeys_.Get(r.cmd);
        if (state == Hotkeys::State::Taken) {
          key += "  (" + std::string(T(S::HkTaken)) + ")";
          kc = th.red;
        } else if (state == Hotkeys::State::Invalid) {
          key += "  (" + std::string(T(S::HkInvalid)) + ")";
          kc = th.red;
        }
      }
      const float keyW = w - labelW - assignW - clearW - gap * 2;
      Text(dl, fontSmall_, {a.x + labelW, a.y + (bh - fontSmall_->FontSize) * 0.5f}, kc,
           Ellipsize(fontSmall_, key, keyW - gap));
      ImGui::SetCursorScreenPos({a.x + w - assignW - clearW - gap, a.y});
      if (HudButton("##assign", T(S::Assign), {assignW, bh}, learning ? BtnSelected : 0, fontSmall_)) {
        if (learning) {
          learning_ = 0;
          hotkeys_.Apply(hwnd_, cfg_.s.hotkeys);
        } else {
          learning_ = (int)r.cmd;
          hotkeys_.Clear();  // so that the keys arrive here instead of triggering the hotkeys
          SetForegroundWindow(hwnd_);
        }
      }
      ImGui::SameLine(0, gap);
      if (IconButton("##clear", IcClose, {clearW, bh}, 0, 0.36f)) {
        cfg_.s.hotkeys[CmdConfigName(r.cmd)] = "";
        learning_ = 0;
        hotkeys_.Apply(hwnd_, cfg_.s.hotkeys);
        MarkDirty();
      }
      ImGui::PopID();
    }
    ImGui::PushFont(fontSmall_);
    WrappedText(th.mid, T(S::HkNote));
    ImGui::PopFont();
  }

  DrawSpatialOptions(w, bh);
  DrawDuckingOptions(w, gap, bh);
  DrawJoystickOptions(w, gap, bh);

  SectionHeader(fontSmall_, T(S::VrWindow));
  if (Toggle("##vrwin", T(S::VrShow), &cfg_.s.vrWindow)) {
    vrPending_ = true;  // the window is created / destroyed after this frame
    MarkDirty();
  }
  if (cfg_.s.vrWindow) {
    const float bw = bh * 1.4f;
    const ImVec2 a = ImGui::GetCursorScreenPos();
    Text(ImGui::GetWindowDrawList(), fontBase_, {a.x + fs_ * 0.35f, a.y + (bh - fs_) * 0.5f}, th.accent,
         T(S::VrText));
    const float frontW = TextW(fontSmall_, T(S::VrFront)) + fs_ * 1.6f;
    const float x0 = a.x + w - frontW - gap * 2 - bw * 2 - fs_ * 4.0f;
    ImGui::SetCursorScreenPos({x0, a.y});
    if (HudButton("##vrsmaller", "-", {bw, bh}, cfg_.s.vrScale > 0.65f ? 0 : BtnDisabled)) {
      cfg_.s.vrScale = std::max(0.6f, std::round((cfg_.s.vrScale - 0.1f) * 10) / 10);
      vr_.fontsPending = true;
      MarkDirty();
    }
    ImGui::SameLine(0, 0);
    char pct[16];
    snprintf(pct, sizeof(pct), "%d %%", (int)std::round(cfg_.s.vrScale * 100));
    const ImVec2 c = ImGui::GetCursorScreenPos();
    Text(ImGui::GetWindowDrawList(), fontBase_, {c.x + (fs_ * 4.0f - TextW(fontBase_, pct)) * 0.5f, c.y + (bh - fs_) * 0.5f},
         th.bright, pct);
    ImGui::Dummy({fs_ * 4.0f, bh});
    ImGui::SameLine(0, 0);
    if (HudButton("##vrbigger", "+", {bw, bh}, cfg_.s.vrScale < 1.55f ? 0 : BtnDisabled)) {
      cfg_.s.vrScale = std::min(1.6f, std::round((cfg_.s.vrScale + 0.1f) * 10) / 10);
      vr_.fontsPending = true;
      MarkDirty();
    }
    ImGui::SameLine(0, gap * 2);
    if (HudButton("##vrfront", T(S::VrFront), {frontW, bh}, vr_.hwnd ? 0 : BtnDisabled, fontSmall_) && vr_.hwnd) {
      SetWindowPos(vr_.hwnd, HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_SHOWWINDOW);
      SetForegroundWindow(vr_.hwnd);
    }
  }
  ImGui::Dummy({0, fs_ * 0.2f});
  WrappedText(th.mid, T(S::OverlayHint));

  SectionHeader(fontSmall_, T(S::DataFolder));
  {
    const std::string dir = Narrow(DataDir());
    const float bw = TextW(fontSmall_, T(S::Open)) + fs_ * 1.6f;
    const ImVec2 a = ImGui::GetCursorScreenPos();
    Text(ImGui::GetWindowDrawList(), fontSmall_, {a.x, a.y + (bh - fontSmall_->FontSize) * 0.5f}, th.mid,
         Ellipsize(fontSmall_, dir, w - bw - gap));
    ImGui::SetCursorScreenPos({a.x + w - bw, a.y});
    if (HudButton("##open", T(S::Open), {bw, bh}, 0, fontSmall_))
      ShellExecuteW(nullptr, L"open", DataDir().c_str(), nullptr, nullptr, SW_SHOWNORMAL);
  }

  ImGui::Dummy({0, fs_ * 0.6f});
  ImGui::PushFont(fontSmall_);
  WrappedText(th.dim, "ED WEBRADIO v" EDWR_VERSION "  ·  Elite Dangerous is a trademark of Frontier Developments plc. "
                      "Unofficial fan tool.");
  ImGui::PopFont();
}

// ---------------------------------------------------------------------------
// VR window: only what is needed while flying, large and high-contrast. The text size follows the
// window width, so resizing the window only changes the sharpness in VR, not the layout.
// ---------------------------------------------------------------------------

namespace {

// word wrap into at most maxLines lines, the last one gets "…" if the text does not fit
std::vector<std::string> WrapLines(ImFont* f, const std::string& text, float w, int maxLines) {
  std::vector<std::string> lines;
  std::string line;
  size_t pos = 0;
  while (pos < text.size()) {
    if ((int)lines.size() == maxLines - 1) {  // last line: everything that is left
      std::string rest = line.empty() ? text.substr(pos) : line + " " + text.substr(pos);
      lines.push_back(Ellipsize(f, Trim(rest), w));
      return lines;
    }
    size_t end = text.find(' ', pos);
    if (end == std::string::npos) end = text.size();
    const std::string word = text.substr(pos, end - pos);
    pos = end + 1;
    if (word.empty()) continue;
    const std::string candidate = line.empty() ? word : line + " " + word;
    if (TextW(f, candidate) <= w || line.empty()) {
      line = candidate;
      if (TextW(f, line) > w) {  // a single very long word
        lines.push_back(Ellipsize(f, line, w));
        line.clear();
      }
    } else {
      lines.push_back(line);
      line = word;
    }
  }
  if (!line.empty() && (int)lines.size() < maxLines) lines.push_back(line);
  return lines;
}

}  // namespace

void App::DrawVrUi() {
  UpdateTheme();
  const ImGuiIO& io = ImGui::GetIO();
  ImGui::SetNextWindowPos({0, 0});
  ImGui::SetNextWindowSize(io.DisplaySize);
  ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {fs_ * 0.6f, fs_ * 0.4f});
  ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, {fs_ * 0.3f, fs_ * 0.3f});
  ImGui::Begin("##vr", nullptr,
               ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize |
                   ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoSavedSettings |
                   ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoScrollWithMouse |
                   ImGuiWindowFlags_NoScrollbar);
  ImGui::PopStyleVar();
  DrawBackground();
  DrawVrHeader(std::round(fs_ * 1.7f));
  ImGui::Dummy({0, fs_ * 0.1f});
  DrawModeSwitch(std::round(fs_ * 1.5f));
  ImGui::Dummy({0, fs_ * 0.05f});
  if (cfg_.s.playerMode)
    DrawVrMedia(std::round(fs_ * 4.7f));
  else
    DrawVrNowPlaying(std::round(fs_ * 4.7f));
  ImGui::Dummy({0, fs_ * 0.05f});
  DrawSignal(std::round(fs_ * 1.0f));
  DrawVrTransport(std::round(fs_ * 2.5f));
  ImGui::Dummy({0, fs_ * 0.15f});
  DrawVrVolume(std::round(fs_ * 2.2f));
  SectionHeader(fontSmall_, T(cfg_.s.playerMode ? S::TabSources : S::TabStations));

  const float remaining = ImGui::GetContentRegionAvail().y;
  ImGui::PushStyleVar(ImGuiStyleVar_ScrollbarSize, fs_ * 0.7f);
  ImGui::BeginChild("##vrlist", {0, std::max(remaining, fs_ * 2)}, ImGuiChildFlags_None,
                    ImGuiWindowFlags_NoBackground);
  if (cfg_.s.playerMode)
    DrawSources(true);
  else
    DrawVrStations();
  ImGui::Dummy({0, fs_ * 0.3f});
  ImGui::EndChild();
  ImGui::PopStyleVar();
  if (joyActive_) {  // frame around the whole window: the joystick controls the radio now
    const float t = std::max(3.0f, fs_ * 0.18f);
    ImGui::GetForegroundDrawList()->AddRect({t * 0.5f, t * 0.5f}, {io.DisplaySize.x - t * 0.5f, io.DisplaySize.y - t * 0.5f},
                                            th.accent, 0, 0, t);
  }
  ImGui::End();
  ImGui::PopStyleVar();
}

void App::DrawVrHeader(float h) {
  ImDrawList* dl = ImGui::GetWindowDrawList();
  const ImVec2 p = ImGui::GetCursorScreenPos();
  const float w = ImGui::GetContentRegionAvail().x;

  // status, large and colour coded
  const Disp d = Display();
  std::string status;
  ImU32 sc = th.dim;
  const int dots = (int)(time_ * 3) % 4;
  if (cfg_.s.playerMode) MediaStatusLabel(mediaInfo_, status, sc);
  else switch (d) {
    case Disp::Stopped: status = T(S::StStopped); break;
    case Disp::Connecting: status = std::string(T(S::StConnecting)) + std::string(dots, '.'); sc = th.mid; break;
    case Disp::Buffering: status = std::string(T(S::StBuffering)) + std::string(dots, '.'); sc = th.mid; break;
    case Disp::Live: status = T(S::StLive); sc = th.bright; break;
    case Disp::Retry: status = std::string(T(S::StRetry)) + " " + std::to_string(retries_) + "/5"; sc = th.red; break;
    case Disp::Error: status = T(S::StError); sc = th.red; break;
  }
  const float r = fs_ * 0.3f;
  const bool blink = cfg_.s.playerMode ? mediaInfo_.Playing()
                                       : d == Disp::Live || (d != Disp::Stopped && std::fmod(time_, 1.0) < 0.5);
  dl->AddCircleFilled({p.x + r + fs_ * 0.1f, p.y + h * 0.5f}, r, blink ? sc : th.faint);
  Text(dl, fontBase_, {p.x + r * 2 + fs_ * 0.5f, p.y + (h - fontBase_->FontSize) * 0.5f}, sc, status);

  // UTC time on the right
  SYSTEMTIME st;
  GetSystemTime(&st);
  char clock[32];
  snprintf(clock, sizeof(clock), "%02d:%02d UTC", st.wHour, st.wMinute);
  float right = p.x + w - TextW(fontSmall_, clock);
  Text(dl, fontSmall_, {right, p.y + (h - fontSmall_->FontSize) * 0.5f}, th.mid, clock);
  auto tag = [&](const std::string& text, ImU32 col) {
    right -= fs_ * 0.8f + TextW(fontSmall_, text);
    Text(dl, fontSmall_, {right, p.y + (h - fontSmall_->FontSize) * 0.5f}, col, text);
  };
  // joystick: ◆ = it controls the radio now, ◇ = looked at, the focus follows in a moment
  if (joyActive_)
    tag("◆ JOYSTICK", th.bright);
  else if (gazeState_ == joy::Gaze::Looking && joyFocus_ == JoyFocus::Waiting)
    tag("◇ JOYSTICK", th.mid);
  if (duckGain_ < 0.99f && !CurMuted()) tag(std::string("▼ ") + T(S::Ducked), th.bright);

  const float y = p.y + h - th.line;
  dl->AddLine({p.x, y}, {p.x + w, y}, th.dim, th.line);
  dl->AddRectFilled({p.x, y - th.line * 1.5f}, {p.x + w * 0.3f, y + th.line * 1.5f}, th.accent);
  cur_->caption = {(LONG)p.x, 0, (LONG)(p.x + w), (LONG)(p.y + h)};  // drag on the desktop
  ImGui::Dummy({w, h});
}

void App::DrawVrNowPlaying(float h) {
  ImDrawList* dl = ImGui::GetWindowDrawList();
  const ImVec2 a = ImGui::GetCursorScreenPos();
  const float w = ImGui::GetContentRegionAvail().x;
  const ImVec2 b{a.x + w, a.y + h};
  const float cut = fs_ * 0.8f;
  CutFill(dl, a, b, cut, th.ghost);
  CutFrame(dl, a, b, cut, th.mid, th.line);

  const float pad = fs_ * 0.6f;
  const float innerW = w - pad * 2;
  float y = a.y + fs_ * 0.35f;
  if (!hasCurrent_) {
    Text(dl, fontLarge_, {a.x + pad, y}, th.dim, Ellipsize(fontLarge_, T(S::NoStation), innerW));
  } else {
    Text(dl, fontLarge_, {a.x + pad, y}, th.bright, Ellipsize(fontLarge_, CurrentName(), innerW));
    y += fontLarge_->FontSize * 1.25f;
    std::string line;
    ImU32 lc = th.accent;
    const Disp d = Display();
    if (!errorText_.empty() && (d == Disp::Error || d == Disp::Retry)) {
      line = errorText_;
      lc = th.red;
    } else if (!icyInfo_.title.empty()) {
      line = icyInfo_.title;
    } else if (wantPlay_) {
      line = T(S::NoTitle);
      lc = th.dim;
    }
    for (const auto& l : WrapLines(fontBase_, line, innerW, 2)) {
      Text(dl, fontBase_, {a.x + pad, y}, lc, l);
      y += fontBase_->FontSize * 1.2f;
    }
  }
  ImGui::Dummy({w, h});
}

void App::DrawVrTransport(float h) {
  const float w = ImGui::GetContentRegionAvail().x;
  const float gap = fs_ * 0.4f;
  const float side = std::round((w - gap * 2) * 0.3f);
  const float mid = w - gap * 2 - side * 2;
  const bool pm = cfg_.s.playerMode;
  const bool any = pm ? mediaInfo_.has : !cfg_.stations.empty();
  const bool playing = Active();
  const bool canPlay = pm ? mediaInfo_.has : (hasCurrent_ || any);
  auto nav = [&](int col) { return (NavFocus(1, col) ? BtnFocus : 0) | (NavFlash(1, col) ? BtnSelected : 0); };
  if (IconButton("##vprev", IcPrev, {side, h}, (any ? 0 : BtnDisabled) | nav(0), 0.34f)) Execute(Cmd::Prev);
  ImGui::SameLine(0, gap);
  if (IconButton("##vplay", playing ? (pm ? IcPause : IcStop) : IcPlay, {mid, h},
                 (playing ? BtnSelected : 0) | (canPlay ? 0 : BtnDisabled) | nav(1), 0.4f))
    Execute(Cmd::PlayStop);
  ImGui::SameLine(0, gap);
  if (IconButton("##vnext", IcNext, {side, h}, (any ? 0 : BtnDisabled) | nav(2), 0.34f)) Execute(Cmd::Next);
}

void App::DrawVrVolume(float h) {
  ImDrawList* dl = ImGui::GetWindowDrawList();
  const float w = ImGui::GetContentRegionAvail().x;
  const float gap = fs_ * 0.4f;
  const float bw = std::round(h * 1.15f);
  const int volume = CurVolume();
  const bool muted = CurMuted();
  const bool volOk = !cfg_.s.playerMode || mediaVol_.Found();

  auto nav = [&](int col) { return (NavFocus(2, col) ? BtnFocus : 0) | (NavFlash(2, col) ? BtnSelected : 0); };
  if (HudButton("##vminus", "-", {bw, h}, (volOk && volume > 0 ? 0 : BtnDisabled) | nav(0), fontLarge_))
    ChangeVolume(-10);
  ImGui::SameLine(0, gap);

  // bar: tap / drag sets the volume, swipe or stick changes it
  const ImVec2 v0 = ImGui::GetCursorScreenPos();
  const float vw = w - bw * 3 - gap * 3;
  ImGui::InvisibleButton("##vbar", {vw, h});
  const bool hov = volOk && ImGui::IsItemHovered();
  if (volOk && ImGui::IsItemActive()) {
    const float t = std::clamp((ImGui::GetIO().MousePos.x - v0.x) / vw, 0.0f, 1.0f);
    const int v = (int)std::round(t * 10) * 10;
    if (v != volume || muted) SetVolumeTo(v);
  }
  if (hov && ImGui::GetIO().MouseWheel != 0) ChangeVolume(ImGui::GetIO().MouseWheel > 0 ? 5 : -5);
  const int pips = 10;
  const float pg = std::max(2.0f, fs_ * 0.14f);
  const float pw = (vw - pg * (pips - 1)) / pips;
  const float top = v0.y + h * 0.12f, bottom = v0.y + h * 0.88f;
  const float lit = volOk ? volume / 10.0f : 0.0f;
  for (int i = 0; i < pips; ++i) {
    const float x = v0.x + i * (pw + pg);
    const float y = top + (bottom - top) * 0.5f * (1.0f - (float)i / (pips - 1));
    ImU32 c = hov ? th.faint : th.ghost;
    if (i + 0.5f < lit) c = muted ? th.dim : th.accent;
    dl->AddRectFilled({x, y}, {x + pw, bottom}, c);
  }
  char pct[16];
  snprintf(pct, sizeof(pct), "%d%%", volume);
  Text(dl, fontSmall_, {v0.x, v0.y + h * 0.12f - fontSmall_->FontSize * 0.3f},
       !volOk ? th.dim : muted ? th.red : th.bright, !volOk ? "—" : muted ? T(S::Muted) : pct);

  ImGui::SameLine(0, gap);
  if (HudButton("##vplus", "+", {bw, h}, (volOk && volume < 100 ? 0 : BtnDisabled) | nav(1), fontLarge_))
    ChangeVolume(+10);
  ImGui::SameLine(0, gap);
  if (IconButton("##vmute", muted ? IcMute : IcSpeaker, {bw, h},
                 (muted ? BtnDanger | BtnSelected : 0) | (volOk ? 0 : BtnDisabled) | nav(2), 0.42f))
    Execute(Cmd::Mute);
}

void App::DrawVrStations() {
  const float w = ImGui::GetContentRegionAvail().x;
  const float rh = std::round(fs_ * 1.85f);
  if (cfg_.stations.empty()) WrappedText(th.dim, T(S::EmptyList));
  static std::string lastCurrent;  // scroll the playing station into view when it changes
  const bool currentChanged = hasCurrent_ && current_.url != lastCurrent;
  for (int i = 0; i < (int)cfg_.stations.size(); ++i) {
    const Station& st = cfg_.stations[i];
    ImGui::PushID(i);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImVec2 a = ImGui::GetCursorScreenPos(), b{a.x + w, a.y + rh};
    const bool clicked = ImGui::InvisibleButton("##vrow", {w, rh});
    const bool hov = ImGui::IsItemHovered(), held = ImGui::IsItemActive();
    const bool isCurrent = hasCurrent_ && current_.url == st.url;
    const bool focus = NavFocus(3 + i, 0), flash = NavFlash(3 + i, 0);
    if (focus && navScroll_) {  // highlighted with the joystick: keep it fully visible
      const float top = ImGui::GetWindowPos().y, bottom = top + ImGui::GetWindowHeight();
      if (a.y < top || b.y > bottom) ImGui::SetScrollHereY(a.y < top ? 0.15f : 0.85f);
      navScroll_ = false;
    } else if (isCurrent && currentChanged && !ImGui::IsItemVisible()) {
      ImGui::SetScrollHereY(0.5f);
    }
    const float cut = fs_ * 0.5f;
    if (isCurrent)
      CutFill(dl, a, b, cut, Rgb(cfg_.s.hud, 1.0f, held || flash ? 0.45f : 0.28f));
    else if (hov || held || focus || flash)
      CutFill(dl, a, b, cut, held || flash ? th.faint : th.ghost);
    if (hov || isCurrent) CutFrame(dl, a, b, cut, th.accent, th.line);
    if (focus) {  // joystick highlight
      const float t = std::max(2.0f, fs_ * 0.12f);
      CutFrame(dl, {a.x + t * 0.5f, a.y + t * 0.5f}, {b.x - t * 0.5f, b.y - t * 0.5f}, cut, th.bright, t);
    }

    const float lx = a.x + fs_ * 0.5f;
    if (isCurrent && wantPlay_) {
      for (int k = 0; k < 3; ++k) {
        const float hh = rh * (0.15f + 0.3f * (0.5f + 0.5f * (float)std::sin(time_ * (6 + k * 1.7) + k * 2)));
        const float x = lx + k * fs_ * 0.35f;
        dl->AddRectFilled({x, a.y + rh * 0.72f - hh}, {x + fs_ * 0.22f, a.y + rh * 0.72f}, th.bright);
      }
    } else {
      char num[8];
      snprintf(num, sizeof(num), "%02d", i + 1);
      Text(dl, fontSmall_, {lx, a.y + (rh - fontSmall_->FontSize) * 0.5f}, th.dim, num);
    }
    const float tx = lx + fs_ * 1.4f;
    Text(dl, fontBase_, {tx, a.y + (rh - fontBase_->FontSize) * 0.5f}, isCurrent || focus ? th.bright : th.accent,
         Ellipsize(fontBase_, st.name, b.x - tx - fs_ * 0.5f));
    if (clicked && !(isCurrent && wantPlay_)) PlayStation(st);
    ImGui::PopID();
  }
  if (hasCurrent_) lastCurrent = current_.url;
}

// ---------------------------------------------------------------------------
// player mode panels
// ---------------------------------------------------------------------------

void App::DrawModeSwitch(float h) {
  const float w = ImGui::GetContentRegionAvail().x;
  const float gap = fs_ * 0.3f;
  const float bw = (w - gap) / 2;
  const bool pm = cfg_.s.playerMode;
  auto nav = [&](int col) { return (NavFocus(0, col) ? BtnFocus : 0) | (NavFlash(0, col) ? BtnSelected : 0); };
  ImFont* f = cur_->vr ? fontBase_ : fontSmall_;
  if (HudButton("##mradio", T(S::ModeRadio), {bw, h}, (!pm ? BtnSelected : 0) | nav(0), f)) SetMode(false);
  ImGui::SameLine(0, gap);
  if (HudButton("##mplayer", T(S::ModePlayer), {bw, h}, (pm ? BtnSelected : 0) | nav(1), f)) SetMode(true);
}

void App::DrawCover(ImDrawList* dl, const ImVec2& a, const ImVec2& b) {
  if (coverSrv_) {
    ImVec2 uv0{0, 0}, uv1{1, 1};  // centre square (video thumbnails are 16:9)
    if (coverW_ > coverH_) {
      const float k = (1.0f - (float)coverH_ / coverW_) * 0.5f;
      uv0.x = k;
      uv1.x = 1 - k;
    } else if (coverH_ > coverW_) {
      const float k = (1.0f - (float)coverW_ / coverH_) * 0.5f;
      uv0.y = k;
      uv1.y = 1 - k;
    }
    dl->AddImage((ImTextureID)(uintptr_t)coverSrv_.get(), a, b, uv0, uv1);
    dl->AddRect(a, b, th.mid, 0, 0, th.line);
    return;
  }
  const float c = (b.x - a.x) * 0.12f;
  CutFill(dl, a, b, c, th.ghost);
  CutFrame(dl, a, b, c, th.dim, th.line);
  const char* note = "♪";
  ImFont* f = fontLarge_;
  Text(dl, f, {(a.x + b.x - TextW(f, note)) * 0.5f, (a.y + b.y - f->FontSize) * 0.5f}, th.dim, note);
}

void App::DrawProgress(ImDrawList* dl, const ImVec2& p, float w) {
  if (mediaInfo_.duration <= 0) return;
  const double pos = MediaPos(), dur = mediaInfo_.duration;
  auto fmt = [](double s) {
    const int t = (int)s;
    char buf[16];
    if (t >= 3600)
      snprintf(buf, sizeof(buf), "%d:%02d:%02d", t / 3600, t / 60 % 60, t % 60);
    else
      snprintf(buf, sizeof(buf), "%d:%02d", t / 60, t % 60);
    return std::string(buf);
  };
  const std::string text = fmt(pos) + " / " + fmt(dur);
  const float tw = TextW(fontSmall_, text);
  Text(dl, fontSmall_, {p.x + w - tw, p.y - fontSmall_->FontSize * 0.55f}, th.mid, text);
  const float bw = w - tw - fs_ * 0.6f;
  if (bw < fs_ * 2) return;
  const float bh = std::max(3.0f, fs_ * 0.22f);
  dl->AddRectFilled({p.x, p.y - bh * 0.5f}, {p.x + bw, p.y + bh * 0.5f}, th.faint);
  dl->AddRectFilled({p.x, p.y - bh * 0.5f}, {p.x + bw * (float)(pos / dur), p.y + bh * 0.5f}, th.accent);
}

void App::DrawMediaPanel(float h) {
  ImDrawList* dl = ImGui::GetWindowDrawList();
  const ImVec2 p = ImGui::GetCursorScreenPos();
  const float w = ImGui::GetContentRegionAvail().x;
  const float tabH = std::round(fontSmall_->FontSize * 1.45f);
  const ImVec2 a{p.x, p.y + tabH}, b{p.x + w, p.y + h};
  const float cut = fs_ * 0.9f;

  const char* title = T(S::MediaPanel);
  const float tabW = TextW(fontSmall_, title) + fs_ * 1.6f;
  {
    const ImVec2 t[] = {{p.x, p.y}, {p.x + tabW, p.y}, {p.x + tabW + tabH, p.y + tabH}, {p.x, p.y + tabH}};
    dl->AddConvexPolyFilled(t, 4, th.accent);
    Text(dl, fontSmall_, {p.x + fs_ * 0.5f, p.y + (tabH - fontSmall_->FontSize) * 0.5f}, th.ink, title);
  }
  CutFill(dl, a, b, cut, th.ghost);
  CutFrame(dl, a, b, cut, th.mid, th.line);

  {  // status chip (top right): program + state
    std::string status;
    ImU32 sc = th.dim;
    MediaStatusLabel(mediaInfo_, status, sc);
    if (mediaInfo_.has) status = Upper(mediaInfo_.app) + "  ·  " + status;
    const float sw = TextW(fontSmall_, status);
    const float dotR = fontSmall_->FontSize * 0.28f;
    const float x = b.x - fs_ * 0.8f - sw;
    const float y = p.y + (tabH - fontSmall_->FontSize) * 0.5f;
    dl->AddCircleFilled({x - dotR * 2.2f, y + fontSmall_->FontSize * 0.52f}, dotR, mediaInfo_.Playing() ? sc : th.faint);
    Text(dl, fontSmall_, {x, y}, sc, status);
  }

  const float pad = fs_ * 0.9f;
  if (!mediaInfo_.has) {
    const float y = a.y + fs_ * 0.55f;
    Text(dl, fontLarge_, {a.x + pad, y}, th.dim, Ellipsize(fontLarge_, T(S::MediaNone), w - pad * 2));
    ImGui::SetCursorScreenPos({a.x + pad, y + fontLarge_->FontSize * 1.35f});
    ImGui::PushTextWrapPos(b.x - pad);
    ImGui::PushStyleColor(ImGuiCol_Text, th.dim);
    ImGui::TextWrapped("%s", T(S::MediaNoneHint));
    ImGui::PopStyleColor();
    ImGui::PopTextWrapPos();
    ImGui::SetCursorScreenPos(p);
    ImGui::Dummy({w, h});
    return;
  }

  const float cs = (b.y - a.y) - fs_ * 1.1f;
  const ImVec2 c0{a.x + pad * 0.8f, a.y + ((b.y - a.y) - cs) * 0.5f}, c1{c0.x + cs, c0.y + cs};
  DrawCover(dl, c0, c1);
  const float tx = c1.x + fs_ * 0.9f;
  const float innerW = b.x - pad - tx;
  float y = a.y + fs_ * 0.45f;
  const bool noTitle = mediaInfo_.title.empty();
  Text(dl, fontLarge_, {tx, y}, noTitle ? th.dim : th.bright,
       Ellipsize(fontLarge_, noTitle ? T(S::MediaNoTitle) : mediaInfo_.title, innerW));
  y += fontLarge_->FontSize * 1.2f;
  Marquee(dl, fontBase_, {tx, y}, innerW, th.accent, mediaInfo_.artist, time_);
  y += fontBase_->FontSize * 1.35f;
  if (!mediaInfo_.album.empty())
    Text(dl, fontSmall_, {tx, y}, th.mid, Ellipsize(fontSmall_, mediaInfo_.album, innerW));
  DrawProgress(dl, {tx, b.y - fs_ * 0.75f}, innerW);
  ImGui::SetCursorScreenPos(p);
  ImGui::Dummy({w, h});
}

void App::DrawVrMedia(float h) {
  ImDrawList* dl = ImGui::GetWindowDrawList();
  const ImVec2 a = ImGui::GetCursorScreenPos();
  const float w = ImGui::GetContentRegionAvail().x;
  const ImVec2 b{a.x + w, a.y + h};
  const float cut = fs_ * 0.8f;
  CutFill(dl, a, b, cut, th.ghost);
  CutFrame(dl, a, b, cut, th.mid, th.line);
  const float pad = fs_ * 0.6f;
  if (!mediaInfo_.has) {
    float y = a.y + fs_ * 0.35f;
    Text(dl, fontLarge_, {a.x + pad, y}, th.dim, Ellipsize(fontLarge_, T(S::MediaNone), w - pad * 2));
    y += fontLarge_->FontSize * 1.25f;
    for (const auto& l : WrapLines(fontBase_, T(S::MediaNoneHint), w - pad * 2, 2)) {
      Text(dl, fontBase_, {a.x + pad, y}, th.dim, l);
      y += fontBase_->FontSize * 1.2f;
    }
    ImGui::Dummy({w, h});
    return;
  }
  const float cs = h - fs_ * 0.9f;
  const ImVec2 c0{a.x + pad * 0.75f, a.y + (h - cs) * 0.5f}, c1{c0.x + cs, c0.y + cs};
  DrawCover(dl, c0, c1);
  const float tx = c1.x + fs_ * 0.6f;
  const float innerW = b.x - pad - tx;
  float y = a.y + fs_ * 0.3f;
  const bool noTitle = mediaInfo_.title.empty();
  Text(dl, fontLarge_, {tx, y}, noTitle ? th.dim : th.bright,
       Ellipsize(fontLarge_, noTitle ? T(S::MediaNoTitle) : mediaInfo_.title, innerW));
  y += fontLarge_->FontSize * 1.2f;
  Text(dl, fontBase_, {tx, y}, th.accent, Ellipsize(fontBase_, mediaInfo_.artist, innerW));
  DrawProgress(dl, {tx, b.y - fs_ * 0.65f}, innerW);
  ImGui::Dummy({w, h});
}

// The programs that can be controlled (desktop tab and VR list): automatic, then each media session.
void App::DrawSources(bool vr) {
  const float w = ImGui::GetContentRegionAvail().x;
  const float rh = std::round(fs_ * (vr ? 1.85f : 2.3f));
  const auto& src = mediaInfo_.sources;
  for (int i = 0; i <= (int)src.size(); ++i) {
    const bool autoRow = i == 0;
    const std::string id = autoRow ? std::string() : src[i - 1].id;
    const bool selected = cfg_.s.mediaSource == id;
    const bool controlled = !autoRow && mediaInfo_.has && mediaInfo_.id == id;
    const bool playing = !autoRow && src[i - 1].playing;
    ImGui::PushID(1000 + i);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImVec2 a = ImGui::GetCursorScreenPos(), b{a.x + w, a.y + rh};
    const bool clicked = ImGui::InvisibleButton("##src", {w, rh});
    const bool hov = ImGui::IsItemHovered(), held = ImGui::IsItemActive();
    const bool focus = vr && NavFocus(3 + i, 0), flash = vr && NavFlash(3 + i, 0);
    if (focus && navScroll_) {
      const float top = ImGui::GetWindowPos().y, bottom = top + ImGui::GetWindowHeight();
      if (a.y < top || b.y > bottom) ImGui::SetScrollHereY(a.y < top ? 0.15f : 0.85f);
      navScroll_ = false;
    }
    const float cut = fs_ * 0.5f;
    if (selected)
      CutFill(dl, a, b, cut, Rgb(cfg_.s.hud, 1.0f, held || flash ? 0.45f : 0.28f));
    else if (hov || held || focus || flash)
      CutFill(dl, a, b, cut, held || flash ? th.faint : th.ghost);
    if (hov || selected) CutFrame(dl, a, b, cut, th.accent, th.line);
    if (focus) {
      const float t = std::max(2.0f, fs_ * 0.12f);
      CutFrame(dl, {a.x + t * 0.5f, a.y + t * 0.5f}, {b.x - t * 0.5f, b.y - t * 0.5f}, cut, th.bright, t);
    }
    const float lx = a.x + fs_ * 0.5f;
    if (playing) {  // small level bars like the playing station
      for (int k = 0; k < 3; ++k) {
        const float hh = rh * (0.15f + 0.3f * (0.5f + 0.5f * (float)std::sin(time_ * (6 + k * 1.7) + k * 2)));
        const float x = lx + k * fs_ * 0.35f;
        dl->AddRectFilled({x, a.y + rh * 0.72f - hh}, {x + fs_ * 0.22f, a.y + rh * 0.72f}, th.bright);
      }
    } else if (controlled) {
      dl->AddCircleFilled({lx + fs_ * 0.35f, a.y + rh * 0.5f}, fs_ * 0.18f, th.accent);
    }
    const float tx = lx + fs_ * 1.4f;
    std::string right;
    if (autoRow && selected && mediaInfo_.has) right = "→ " + mediaInfo_.app;
    else if (controlled) right = "◆";
    const float rw = right.empty() ? 0 : TextW(fontSmall_, right) + fs_ * 0.6f;
    Text(dl, fontBase_, {tx, a.y + (rh - fontBase_->FontSize) * 0.5f}, selected || focus ? th.bright : th.accent,
         Ellipsize(fontBase_, autoRow ? T(S::SrcAuto) : src[i - 1].app, b.x - tx - fs_ * 0.5f - rw));
    if (!right.empty())
      Text(dl, fontSmall_, {b.x - rw, a.y + (rh - fontSmall_->FontSize) * 0.5f}, th.mid, right);
    if (clicked) SetMediaSource(id);
    ImGui::PopID();
  }
  if (src.empty()) {
    ImGui::Dummy({0, fs_ * 0.2f});
    WrappedText(th.dim, T(S::MediaNoneHint));
  }
  if (!vr) {
    ImGui::Dummy({0, fs_ * 0.3f});
    ImGui::PushFont(fontSmall_);
    WrappedText(th.mid, T(S::SourcesHint));
    ImGui::PopFont();
  }
}

// ---------------------------------------------------------------------------

int App::Stepper(const char* id, const char* label, const std::string& value, bool canDown, bool canUp, float w,
                 float bh) {
  ImDrawList* dl = ImGui::GetWindowDrawList();
  int r = 0;
  const float bw = bh * 1.4f, vw = fs_ * 5.8f;
  const ImVec2 a = ImGui::GetCursorScreenPos();
  Text(dl, fontBase_, {a.x + fs_ * 0.35f, a.y + (bh - fs_) * 0.5f}, th.accent,
       Ellipsize(fontBase_, label, w - bw * 2 - vw - fs_));
  ImGui::SetCursorScreenPos({a.x + w - bw * 2 - vw, a.y});
  ImGui::PushID(id);
  if (HudButton("##down", "-", {bw, bh}, canDown ? 0 : BtnDisabled)) r = -1;
  ImGui::SameLine(0, 0);
  const ImVec2 c = ImGui::GetCursorScreenPos();
  Text(dl, fontBase_, {c.x + (vw - TextW(fontBase_, value)) * 0.5f, c.y + (bh - fs_) * 0.5f}, th.bright, value);
  ImGui::Dummy({vw, bh});
  ImGui::SameLine(0, 0);
  if (HudButton("##up", "+", {bw, bh}, canUp ? 0 : BtnDisabled)) r = +1;
  ImGui::PopID();
  return r;
}

void App::DrawSpatialOptions(float w, float bh) {
  SectionHeader(fontSmall_, T(S::Spatial));
  if (Toggle("##spatial", T(S::SpatialOn), &cfg_.s.spatial)) {
    player_.SetSpatial(cfg_.s.spatial, cfg_.s.spatialPos);
    if (wantPlay_) StartStream();  // the other output needs a fresh connection
    MarkDirty();
  }
  if (cfg_.s.spatial) {
    SpatialParams p = cfg_.s.spatialPos;
    char v[64];
    const auto direction = [&](int az) {
      if (az == 0 || std::abs(az) == 180)
        snprintf(v, sizeof(v), "%s", T(az == 0 ? S::SpFront : S::SpBack));
      else
        snprintf(v, sizeof(v), "%d° %s", std::abs(az), T(az > 0 ? S::SpRight : S::SpLeft));
      return std::string(v);
    };
    Toggle("##spvr", T(S::SpVr), &p.vrSpeaker);
    vr::Offset o;
    const vr::Speaker speaker = p.vrSpeaker ? speaker_.Read(p.vrWindow, o) : vr::Speaker::NoGame;
    if (p.vrSpeaker) {
      std::string text;
      switch (speaker) {
        case vr::Speaker::Found: {
          constexpr float deg = 180.0f / 3.14159265f;
          const int az = (int)std::lround(std::atan2(o.x, -o.z) * deg);
          const int el = (int)std::lround(std::atan2(o.y, std::hypot(o.x, o.z)) * deg);
          text = std::string(T(S::SpVrNow)) + ": " + direction(az);
          snprintf(v, sizeof(v), ", %s %d°, %.1f m", T(S::SpHeight), el, std::hypot(o.x, o.y, o.z));
          text += v;
          break;
        }
        case vr::Speaker::NoWindow: text = T(S::SpVrNoWindow); break;
        case vr::Speaker::NoHead: text = T(S::SpVrNoHead); break;
        case vr::Speaker::NoGame:
          // the layer runs (it reports the gaze), but knows nothing about positions
          text = T(vr_.hwnd && gazeState_ != joy::Gaze::NoGame ? S::SpVrOld : S::SpVrNoGame);
          break;
      }
      ImGui::PushFont(fontSmall_);
      WrappedText(speaker == vr::Speaker::Found ? th.bright : th.mid, text.c_str());
      ImGui::PopFont();
    }
    if (speaker != vr::Speaker::Found && speaker != vr::Speaker::NoHead) {  // the fixed place
      const int az = (int)std::lround(p.azimuth), el = (int)std::lround(p.elevation);
      if (int d = Stepper("spdir", T(S::SpDirection), direction(az), true, true, w, bh)) {  // goes round in a circle
        p.azimuth += d * 15.0f;
        if (p.azimuth > 180.0f) p.azimuth -= 360.0f;
        if (p.azimuth <= -180.0f) p.azimuth += 360.0f;
      }
      snprintf(v, sizeof(v), "%+d°", el);
      if (int d = Stepper("spel", T(S::SpHeight), el == 0 ? "0°" : v, el > -90, el < 90, w, bh))
        p.elevation = std::clamp(p.elevation + d * 15.0f, -90.0f, 90.0f);
      snprintf(v, sizeof(v), "%.1f m", p.distance);
      if (int d = Stepper("spdist", T(S::SpDistance), v, p.distance > 1.0f, p.distance < 6.0f, w, bh))
        p.distance = std::clamp(p.distance + d * 0.5f, 1.0f, 6.0f);
    }
    Toggle("##spcabin", T(S::SpCabin), &p.cabin);
    if (!(p == cfg_.s.spatialPos)) {
      cfg_.s.spatialPos = p;
      player_.SetSpatial(true, p);
      MarkDirty();
    }
  }
  ImGui::PushFont(fontSmall_);
  WrappedText(th.dim, T(S::SpHint));
  ImGui::PopFont();
}

void App::DrawDuckingOptions(float w, float /*gap*/, float bh) {
  SectionHeader(fontSmall_, T(S::Duck));

  {
    const std::string v = std::to_string(cfg_.s.duckPercent) + " %";
    if (int d = Stepper("duckpct", T(S::DuckTo), v, cfg_.s.duckPercent > 0, cfg_.s.duckPercent < 90, w, bh)) {
      cfg_.s.duckPercent = std::clamp(cfg_.s.duckPercent + d * 5, 0, 90);
      MarkDirty();
    }
  }

  if (Toggle("##duckprog", T(S::DuckPrograms), &cfg_.s.duckPrograms)) MarkDirty();
  if (cfg_.s.duckPrograms) {
    if (!duckNamesEditing_) {  // show the list as text unless the user is typing in it
      duckNamesText_.clear();
      for (const auto& n : cfg_.s.duckProgramNames) duckNamesText_ += (duckNamesText_.empty() ? "" : ", ") + n;
    }
    ImGui::SetCursorPosX(ImGui::GetCursorPosX() + fs_ * 0.35f);
    ImGui::SetNextItemWidth(w - fs_ * 0.35f);
    if (ImGui::InputTextWithHint("##ducknames", "EDCoPilot", &duckNamesText_)) {
      cfg_.s.duckProgramNames.clear();
      size_t start = 0;
      while (start <= duckNamesText_.size()) {
        const size_t c = duckNamesText_.find(',', start);
        const std::string n = Trim(duckNamesText_.substr(start, c == std::string::npos ? std::string::npos : c - start));
        if (!n.empty()) cfg_.s.duckProgramNames.push_back(n);
        if (c == std::string::npos) break;
        start = c + 1;
      }
      MarkDirty();
    }
    duckNamesEditing_ = ImGui::IsItemActive();
    ImGui::PushFont(fontSmall_);
    WrappedText(th.dim, T(S::DuckProgramsHint));
    ImGui::PopFont();
  }

  if (Toggle("##duckjournal", T(S::DuckJournal), &cfg_.s.duckJournal)) MarkDirty();
  if (cfg_.s.duckJournal) {
    char v[16];
    snprintf(v, sizeof(v), "%.0f s", cfg_.s.duckJournalSeconds);
    if (int d = Stepper("ducksec", T(S::DuckSeconds), v, cfg_.s.duckJournalSeconds > 1.5f,
                        cfg_.s.duckJournalSeconds < 14.5f, w, bh)) {
      cfg_.s.duckJournalSeconds = std::clamp(cfg_.s.duckJournalSeconds + d, 1.0f, 15.0f);
      MarkDirty();
    }
    ImGui::PushFont(fontSmall_);
    WrappedText(th.dim, T(S::DuckJournalHint));
    if (!journal_.Found()) WrappedText(th.red, T(S::JournalMissing));
    ImGui::PopFont();
  }

  // live state, handy for trying it out
  ImGui::PushFont(fontSmall_);
  if (!duckReason_.empty())
    WrappedText(th.bright, (std::string("▼ ") + T(S::DuckNow) + ": " + duckReason_).c_str());
  else
    WrappedText(th.dim, T(S::DuckIdle));
  ImGui::PopFont();
}

// ---------------------------------------------------------------------------

void App::DrawJoystickOptions(float w, float gap, float bh) {
  SectionHeader(fontSmall_, T(S::JoySection));
  auto& j = cfg_.s.joy;
  if (Toggle("##joyon", T(S::JoyEnable), &j.enabled)) MarkDirty();
  if (Toggle("##joyfocus", T(S::JoyTakeFocus), &j.takeFocus)) MarkDirty();

  struct Row {
    int action;
    S label;
  };
  const Row rows[] = {{NavUp, S::NavUp},
                      {NavDown, S::NavDown},
                      {NavLeft, S::NavLeft},
                      {NavRight, S::NavRight},
                      {NavSelect, S::NavSelect},
                      {(int)Cmd::PlayStop, S::HkPlayStop},
                      {(int)Cmd::Next, S::HkNext},
                      {(int)Cmd::Prev, S::HkPrev},
                      {(int)Cmd::VolUp, S::HkVolUp},
                      {(int)Cmd::VolDown, S::HkVolDown},
                      {(int)Cmd::Mute, S::HkMute}};
  const float clearW = bh;
  const float assignW = TextW(fontSmall_, T(S::Assign)) + fs_ * 1.4f;
  const float labelW = std::min(w * 0.38f, fs_ * 9.0f);
  for (const auto& r : rows) {
    if (r.action == NavUp || r.action == (int)Cmd::PlayStop) {  // sub headings
      ImGui::Dummy({0, fs_ * 0.1f});
      ImGui::PushFont(fontSmall_);
      WrappedText(th.mid, T(r.action == NavUp ? S::JoyMenu : S::JoyDirect));
      ImGui::PopFont();
    }
    ImGui::PushID(200 + r.action);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImVec2 a = ImGui::GetCursorScreenPos();
    const bool held = std::find(joyHeld_.begin(), joyHeld_.end(), r.action) != joyHeld_.end();
    Text(dl, fontBase_, {a.x, a.y + (bh - fs_) * 0.5f}, held ? th.bright : th.accent,
         Ellipsize(fontBase_, (held ? std::string("▶ ") : std::string()) + T(r.label), labelW - gap));
    const bool learning = joyLearning_ == r.action;
    std::string text;
    ImU32 col = th.bright;
    if (learning) {
      text = T(S::JoyPress);
      col = std::fmod(time_, 0.8) < 0.4 ? th.bright : th.mid;
    } else {
      const auto it = j.bindings.find(JoyActionName(r.action));
      text = it != j.bindings.end() && it->second.Valid() ? it->second.Label(T(S::JoyButton), T(S::JoyAxis))
                                                          : std::string(T(S::HkNone));
    }
    const float textW = w - labelW - assignW - clearW - gap * 2;
    Text(dl, fontSmall_, {a.x + labelW, a.y + (bh - fontSmall_->FontSize) * 0.5f}, col,
         Ellipsize(fontSmall_, text, textW - gap));
    ImGui::SetCursorScreenPos({a.x + w - assignW - clearW - gap, a.y});
    if (HudButton("##jassign", T(S::Assign), {assignW, bh}, learning ? BtnSelected : 0, fontSmall_)) {
      if (learning) {
        joyLearning_ = 0;
      } else {
        joyLearning_ = r.action;
        joyBaseline_ = joyReader_.ReadAll();
        joyLearnUntil_ = time_ + 8.0;
      }
    }
    ImGui::SameLine(0, gap);
    if (IconButton("##jclear", IcClose, {clearW, bh}, 0, 0.36f)) {
      j.bindings.erase(JoyActionName(r.action));
      j.defaultsVersion = 2;
      if (learning) joyLearning_ = 0;
      MarkDirty();
    }
    ImGui::PopID();
  }

  // overlay window name
  ImGui::Dummy({0, fs_ * 0.15f});
  {
    const ImVec2 a = ImGui::GetCursorScreenPos();
    Text(ImGui::GetWindowDrawList(), fontBase_, {a.x + fs_ * 0.35f, a.y + (bh - fs_) * 0.5f}, th.accent,
         Ellipsize(fontBase_, T(S::JoyWindowName), w * 0.55f));
    ImGui::SetCursorScreenPos({a.x + w * 0.58f, a.y + (bh - ImGui::GetFrameHeight()) * 0.5f});
    ImGui::SetNextItemWidth(w * 0.42f);
    if (ImGui::InputTextWithHint("##joywin", "radio", &j.overlayWindow)) MarkDirty();
    ImGui::SetCursorScreenPos({a.x, a.y + bh});
  }
  ImGui::PushFont(fontSmall_);
  WrappedText(th.dim, T(S::JoyWindowHint));

  // live state, handy for trying it out
  const char* gaze = T(S::GazeNoGame);
  switch (gazeState_) {
    case joy::Gaze::NoWindow: gaze = T(S::GazeNoWindow); break;
    case joy::Gaze::NotLooking: gaze = T(S::GazeNotLooking); break;
    case joy::Gaze::Looking: gaze = T(S::GazeLooking); break;
    default: break;
  }
  std::string live = std::to_string(joyReader_.Count()) + " " + T(S::JoyDevices) + "  ·  " + T(S::JoyVr) + ": " + gaze +
                     "  ·  " + T(S::JoyHeld) + ": ";
  std::string heldNames;
  for (const auto& r : rows)
    if (std::find(joyHeld_.begin(), joyHeld_.end(), r.action) != joyHeld_.end())
      heldNames += (heldNames.empty() ? "" : ", ") + std::string(T(r.label));
  live += heldNames.empty() ? "—" : heldNames;
  if (joyActive_) live = "◆ " + live;
  WrappedText(joyActive_ ? th.bright : th.mid, live.c_str());
  WrappedText(th.dim, T(S::JoyNote));
  ImGui::PopFont();
}
