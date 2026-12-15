#include "ui/ui.h"
#include "ui/icons.h"
#include "imgui_stdlib.h"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <cstdlib>
#include <string>
#include <unordered_map>

extern const unsigned char font_inter_regular[];
extern const unsigned int font_inter_regular_size;
extern const unsigned char font_inter_medium[];
extern const unsigned int font_inter_medium_size;
extern const unsigned char font_inter_semibold[];
extern const unsigned int font_inter_semibold_size;
extern const unsigned char font_lucide[];
extern const unsigned int font_lucide_size;

namespace ui {

namespace {
Theme g_theme;
std::unordered_map<ImGuiID, float> g_anim;
std::string g_tip;
std::string g_tipShown;
float g_tipAnim = 0.0f;

int DigitsOnly(ImGuiInputTextCallbackData* data) {
    return data->EventChar >= '0' && data->EventChar <= '9' ? 0 : 1;
}

ImU32 Mul(ImVec4 c, float a) {
    c.w *= a * ImGui::GetStyle().Alpha;
    if (c.w < 0) c.w = 0;
    if (c.w > 1) c.w = 1;
    return ImGui::ColorConvertFloat4ToU32(c);
}

ImVec2 Snap(ImVec2 p) {
    return ImVec2(std::floor(p.x + 0.5f), std::floor(p.y + 0.5f));
}
}

Theme& T() {
    return g_theme;
}

void LoadFonts() {
    ImGuiIO& io = ImGui::GetIO();
    ImFontConfig cfg;
    cfg.FontDataOwnedByAtlas = false;
    g_theme.regular = io.Fonts->AddFontFromMemoryTTF((void*)font_inter_regular, (int)font_inter_regular_size, 14.0f, &cfg);
    g_theme.medium = io.Fonts->AddFontFromMemoryTTF((void*)font_inter_medium, (int)font_inter_medium_size, 14.0f, &cfg);
    g_theme.semibold = io.Fonts->AddFontFromMemoryTTF((void*)font_inter_semibold, (int)font_inter_semibold_size, 14.0f, &cfg);
    g_theme.icons = io.Fonts->AddFontFromMemoryTTF((void*)font_lucide, (int)font_lucide_size, 16.0f, &cfg);
    io.FontDefault = g_theme.regular;
}

void LoadMonoFont() {
    ImGuiIO& io = ImGui::GetIO();
    char* win = nullptr;
    size_t len = 0;
    std::string dir = _dupenv_s(&win, &len, "WINDIR") == 0 && win ? win : "C:\\Windows";
    free(win);
    dir += "\\Fonts\\";
    for (const char* name : {"CascadiaMono.ttf", "consola.ttf"}) {
        std::string p = dir + name;
        if (std::ifstream(p, std::ios::binary).good()) {
            g_theme.mono = io.Fonts->AddFontFromFileTTF(p.c_str(), 14.0f);
            if (g_theme.mono) return;
        }
    }
    g_theme.mono = g_theme.regular;
}

void ApplyStyle() {
    ImGuiStyle& st = ImGui::GetStyle();
    st.FontSizeBase = S(14);
    st.FontScaleMain = 1.0f;
    st.WindowRounding = 0;
    st.ChildRounding = 0;
    st.FrameRounding = S(2);
    st.WindowBorderSize = 0;
    st.ChildBorderSize = 0;
    st.FrameBorderSize = 0;
    st.ItemSpacing = ImVec2(0, 0);
    st.ScrollbarSize = S(5);
    st.ScrollbarRounding = 0;
    st.DisabledAlpha = 1.0f;
    st.AntiAliasedLines = true;
    st.AntiAliasedFill = true;
    st.CircleTessellationMaxError = 0.15f;
    st.CurveTessellationTol = 0.6f;
    st.Colors[ImGuiCol_Text] = ImVec4(1, 1, 1, 0.94f);
    st.Colors[ImGuiCol_TextDisabled] = ImVec4(1, 1, 1, 0.36f);
    st.Colors[ImGuiCol_WindowBg] = ImVec4(0, 0, 0, 0);
    st.Colors[ImGuiCol_ChildBg] = ImVec4(0, 0, 0, 0);
    st.Colors[ImGuiCol_Border] = ImVec4(0, 0, 0, 0);
    st.Colors[ImGuiCol_FrameBg] = ImVec4(0, 0, 0, 0);
    st.Colors[ImGuiCol_FrameBgHovered] = ImVec4(0, 0, 0, 0);
    st.Colors[ImGuiCol_FrameBgActive] = ImVec4(0, 0, 0, 0);
    st.Colors[ImGuiCol_ScrollbarBg] = ImVec4(0, 0, 0, 0);
    st.Colors[ImGuiCol_ScrollbarGrab] = ImVec4(1, 1, 1, 0.12f);
    st.Colors[ImGuiCol_ScrollbarGrabHovered] = ImVec4(1, 1, 1, 0.20f);
    st.Colors[ImGuiCol_ScrollbarGrabActive] = ImVec4(1, 1, 1, 0.28f);
    st.Colors[ImGuiCol_TextSelectedBg] = ImVec4(g_theme.accent.x, g_theme.accent.y, g_theme.accent.z, 0.35f);
    st.Colors[ImGuiCol_NavCursor] = ImVec4(0, 0, 0, 0);
    st.Colors[ImGuiCol_InputTextCursor] = g_theme.accent;
}

float S(float v) {
    return std::floor(v * g_theme.scale + 0.5f);
}

float Dt() {
    return ImGui::GetIO().DeltaTime;
}

ImU32 Accent(float a) {
    return Mul(g_theme.accent, a);
}

ImU32 White(float a) {
    return Mul(ImVec4(1, 1, 1, 1), a);
}

ImU32 Black(float a) {
    return Mul(ImVec4(0, 0, 0, 1), a);
}

ImU32 Bg(float a) {
    return Mul(g_theme.bg, a);
}

ImU32 Danger(float a) {
    return Mul(g_theme.danger, a);
}

ImU32 Good(float a) {
    return Mul(g_theme.good, a);
}

ImU32 Mix(const ImVec4& a, const ImVec4& b, float t, float alpha) {
    ImVec4 c(a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t, a.w + (b.w - a.w) * t);
    return Mul(c, alpha);
}

float Ease(ImGuiID id, float target, float speed, float init) {
    auto it = g_anim.find(id);
    if (it == g_anim.end()) it = g_anim.emplace(id, init).first;
    float& v = it->second;
    v += (target - v) * (1.0f - std::exp(-speed * Dt()));
    if (std::fabs(target - v) < 0.002f) v = target;
    return v;
}

void SetAnim(ImGuiID id, float v) {
    g_anim[id] = v;
}

ImVec2 Measure(ImFont* font, float size, const char* text) {
    ImGui::PushFont(font, S(size));
    ImVec2 r = ImGui::CalcTextSize(text, nullptr, false, -1.0f);
    ImGui::PopFont();
    return r;
}

void Text(ImDrawList* dl, ImFont* font, float size, ImVec2 pos, ImU32 col, const char* text, float wrap) {
    ImGui::PushFont(font, S(size));
    dl->AddText(ImGui::GetFont(), ImGui::GetFontSize(), Snap(pos), col, text, nullptr, wrap);
    ImGui::PopFont();
}

void TextRight(ImDrawList* dl, ImFont* font, float size, ImVec2 rightTop, ImU32 col, const char* text) {
    ImVec2 sz = Measure(font, size, text);
    Text(dl, font, size, ImVec2(rightTop.x - sz.x, rightTop.y), col, text);
}

bool TextFit(ImDrawList* dl, ImFont* font, float size, ImVec2 pos, float maxW, ImU32 col, const char* text) {
    if (Measure(font, size, text).x <= maxW) {
        Text(dl, font, size, pos, col, text);
        return false;
    }
    std::string s = text;
    while (!s.empty()) {
        s.pop_back();
        while (!s.empty() && (s.back() & 0xC0) == 0x80) s.pop_back();
        while (!s.empty() && (s.back() == ' ' || s.back() == ',' || s.back() == ':' || s.back() == '.' || s.back() == ';')) s.pop_back();
        std::string t = s + "\xe2\x80\xa6";
        if (Measure(font, size, t.c_str()).x <= maxW) {
            Text(dl, font, size, pos, col, t.c_str());
            return true;
        }
    }
    return true;
}

float FitSize(ImFont* font, float size, const char* text, float maxW, float minSize) {
    while (size > minSize && Measure(font, size, text).x > maxW) size = std::max(minSize, size - 0.5f);
    return size;
}

bool TextBox(ImDrawList* dl, ImFont* font, float size, float minSize, ImVec2 a, ImVec2 b, ImU32 col, const char* text) {
    float w = b.x - a.x, h = b.y - a.y;
    float fs = FitSize(font, size, text, w, minSize);
    ImVec2 ts = Measure(font, fs, text);
    if (ts.x <= w) {
        Text(dl, font, fs, ImVec2(a.x, a.y + (h - ts.y) * 0.5f), col, text);
        return false;
    }
    ImGui::PushFont(font, S(minSize));
    float line = ImGui::GetFontSize();
    ImVec2 ws = ImGui::CalcTextSize(text, nullptr, false, w);
    ImGui::PopFont();
    if (ws.y <= line * 2.0f + 0.5f && ws.y <= h && ws.x <= w) {
        Text(dl, font, minSize, ImVec2(a.x, a.y + (h - ws.y) * 0.5f), col, text, w);
        return false;
    }
    return TextFit(dl, font, fs, ImVec2(a.x, a.y + (h - ts.y) * 0.5f), w, col, text);
}

void Icon(ImDrawList* dl, ImVec2 center, float size, ImU32 col, const char* icon) {
    if (IsPicto(icon)) {
        Picto(dl, center, size, col, icon);
        return;
    }
    ImGui::PushFont(g_theme.icons, size);
    ImVec2 sz = ImGui::CalcTextSize(icon);
    dl->AddText(ImGui::GetFont(), ImGui::GetFontSize(), Snap(ImVec2(center.x - sz.x * 0.5f, center.y - sz.y * 0.5f)), col, icon);
    ImGui::PopFont();
}

void Glow(ImDrawList* dl, ImVec2 a, ImVec2 b, float rounding, const ImVec4& col, float strength, float spread) {
    int n = (int)spread;
    if (n < 1 || strength <= 0.0f) return;
    for (int i = n; i >= 1; --i) {
        float t = (float)i / (float)n;
        float al = strength * (1.0f - t) * (1.0f - t) * 0.42f;
        if (al < 0.004f) continue;
        dl->AddRect(ImVec2(a.x - i, a.y - i), ImVec2(b.x + i, b.y + i), Mul(col, al), rounding + i, 1.6f);
    }
}

float Slant(float h) {
    return std::floor(h * 0.18f + 0.5f);
}

void Para(ImDrawList* dl, ImVec2 a, ImVec2 b, ImU32 col) {
    float dx = Slant(b.y - a.y);
    ImVec2 pts[4] = {ImVec2(a.x + dx, a.y), ImVec2(b.x, a.y), ImVec2(b.x - dx, b.y), ImVec2(a.x, b.y)};
    dl->AddConvexPolyFilled(pts, 4, col);
}

void ParaLine(ImDrawList* dl, ImVec2 a, ImVec2 b, ImU32 col, float thickness) {
    float dx = Slant(b.y - a.y);
    float o = thickness * 0.5f;
    dl->PathLineTo(ImVec2(a.x + dx + o, a.y + o));
    dl->PathLineTo(ImVec2(b.x - o, a.y + o));
    dl->PathLineTo(ImVec2(b.x - dx - o, b.y - o));
    dl->PathLineTo(ImVec2(a.x + o, b.y - o));
    dl->PathStroke(col, thickness, ImDrawFlags_Closed);
}

void Diamond(ImDrawList* dl, ImVec2 c, float r, ImU32 col) {
    ImVec2 pts[4] = {ImVec2(c.x, c.y - r), ImVec2(c.x + r, c.y), ImVec2(c.x, c.y + r), ImVec2(c.x - r, c.y)};
    dl->AddConvexPolyFilled(pts, 4, col);
}

namespace {
std::string Caps(const char* text) {
    std::string s = text ? text : "";
    for (char& c : s)
        if (c >= 'a' && c <= 'z') c = (char)(c - 'a' + 'A');
    return s;
}
}

void Upper(ImDrawList* dl, ImFont* font, float size, ImVec2 pos, ImU32 col, const char* text) {
    Text(dl, font, size, pos, col, Caps(text).c_str());
}

ImVec2 MeasureUpper(ImFont* font, float size, const char* text) {
    return Measure(font, size, Caps(text).c_str());
}

bool UpperFit(ImDrawList* dl, ImFont* font, float size, ImVec2 pos, float maxW, ImU32 col, const char* text) {
    return TextFit(dl, font, size, pos, maxW, col, Caps(text).c_str());
}

void Title(ImDrawList* dl, ImVec2 pos, const char* text) {
    Para(dl, ImVec2(pos.x, pos.y + S(1)), ImVec2(pos.x + S(6), pos.y + S(12)), Accent());
    Upper(dl, g_theme.semibold, 11.5f, ImVec2(pos.x + S(13), pos.y), White(0.92f), text);
}

ImVec2 SwitchSize() {
    return ImVec2(S(62), S(22));
}

void Switch(ImDrawList* dl, ImVec2 pos, float t, float dim) {
    ImVec2 sz = SwitchSize();
    ImVec2 b(pos.x + sz.x, pos.y + sz.y);
    float half = std::floor(sz.x * 0.5f);
    Para(dl, pos, b, White(0.05f * dim));
    ParaLine(dl, pos, b, White(0.09f * dim));
    float hx = pos.x + half * t;
    Para(dl, ImVec2(hx, pos.y), ImVec2(hx + (sz.x - half), b.y), Mix(ImVec4(1, 1, 1, 0.13f), g_theme.accent, t, dim));
    ImVec2 fs = Measure(g_theme.semibold, 9.5f, "OFF");
    ImVec2 ns = Measure(g_theme.semibold, 9.5f, "ON");
    float ty = pos.y + (sz.y - fs.y) * 0.5f;
    Text(dl, g_theme.semibold, 9.5f, ImVec2(pos.x + (half - fs.x) * 0.5f, ty), White((0.3f + 0.62f * (1.0f - t)) * dim), "OFF");
    Text(dl, g_theme.semibold, 9.5f, ImVec2(pos.x + half + (sz.x - half - ns.x) * 0.5f, ty), White((0.3f + 0.68f * t) * dim), "ON");
}

bool Button(const char* id, const char* label, ImVec2 pos, ImVec2 size, Btn style, const char* icon, bool enabled) {
    ImGui::SetCursorScreenPos(pos);
    ImGui::PushID(id);
    bool pressed = ImGui::InvisibleButton("b", size) && enabled;
    bool hov = ImGui::IsItemHovered() && enabled;
    bool held = ImGui::IsItemActive() && enabled;
    float h = Ease(ImGui::GetID("h"), hov ? 1.0f : 0.0f, 18.0f);
    ImGui::PopID();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    float dim = enabled ? 1.0f : 0.38f;
    float press = held ? 0.85f : 1.0f;
    ImU32 bg, fg, line = 0;
    switch (style) {
    case Btn::Primary:
        bg = Mix(g_theme.accent, ImVec4(1, 0.45f, 0.5f, 1), 0.25f * h, dim * press);
        fg = White(dim);
        break;
    case Btn::Tint:
        bg = Accent((0.13f + 0.09f * h) * dim * press);
        line = Accent(0.42f * dim);
        fg = Accent(dim);
        break;
    case Btn::Act:
        bg = Accent((0.62f + 0.24f * h) * dim * press);
        fg = White(dim);
        break;
    case Btn::Danger:
        bg = Danger((0.10f + 0.10f * h) * dim * press);
        line = Danger(0.42f * dim);
        fg = Danger(dim);
        break;
    default:
        bg = White((0.055f + 0.05f * h) * dim * press);
        line = White(0.08f * dim);
        fg = White(0.92f * dim);
        break;
    }
    ImVec2 b(pos.x + size.x, pos.y + size.y);
    Para(dl, pos, b, bg);
    if (line) ParaLine(dl, pos, b, line);
    bool caps = style == Btn::Primary;
    ImFont* font = caps ? g_theme.semibold : g_theme.medium;
    std::string text = caps ? Caps(label) : std::string(label);
    float iw = icon ? S(22) : 0.0f;
    float room = std::max(0.0f, size.x - Slant(size.y) - S(16) - iw);
    float fs = FitSize(font, 13, text.c_str(), room, 11);
    ImVec2 ts = Measure(font, fs, text.c_str());
    float x = pos.x + (size.x - std::min(ts.x, room) - iw) * 0.5f;
    if (icon) Icon(dl, ImVec2(x + S(8), pos.y + size.y * 0.5f), S(15), fg, icon);
    if (TextFit(dl, font, fs, ImVec2(x + iw, pos.y + (size.y - ts.y) * 0.5f), room, fg, text.c_str()) && hov) Tip(label);
    return pressed;
}

bool IconButton(const char* id, const char* icon, ImVec2 pos, float size, bool enabled, bool danger) {
    ImGui::SetCursorScreenPos(pos);
    ImGui::PushID(id);
    bool pressed = ImGui::InvisibleButton("b", ImVec2(size, size)) && enabled;
    bool hov = ImGui::IsItemHovered() && enabled;
    float h = Ease(ImGui::GetID("h"), hov ? 1.0f : 0.0f, 18.0f);
    ImGui::PopID();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    float dim = enabled ? 1.0f : 0.38f;
    ImVec2 b(pos.x + size, pos.y + size);
    dl->AddRectFilled(pos, b, danger ? Danger(0.06f + 0.12f * h) : White((0.05f + 0.06f * h) * dim));
    dl->AddRect(pos, b, danger ? Danger(0.2f + 0.3f * h) : White(0.08f * dim));
    ImU32 fg = danger ? Mix(ImVec4(1, 1, 1, 0.6f), g_theme.danger, h, dim) : White((0.65f + 0.3f * h) * dim);
    Icon(dl, ImVec2(pos.x + size * 0.5f, pos.y + size * 0.5f), S(15), fg, icon);
    return pressed;
}

float ChipWidth(const char* label) {
    return Measure(g_theme.medium, 12, label).x + S(28);
}

bool Chip(const char* id, const char* label, ImVec2 pos, bool selected, float width) {
    float w = width > 0 ? width : ChipWidth(label);
    float hgt = S(28);
    ImGui::SetCursorScreenPos(pos);
    ImGui::PushID(id);
    bool pressed = ImGui::InvisibleButton("c", ImVec2(w, hgt));
    float h = Ease(ImGui::GetID("h"), ImGui::IsItemHovered() ? 1.0f : 0.0f, 18.0f);
    float s = Ease(ImGui::GetID("s"), selected ? 1.0f : 0.0f, 18.0f, selected ? 1.0f : 0.0f);
    ImGui::PopID();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 b(pos.x + w, pos.y + hgt);
    Para(dl, pos, b, Mix(ImVec4(1, 1, 1, 0.05f + 0.04f * h), g_theme.accent, s));
    if (s < 0.99f) ParaLine(dl, pos, b, White(0.08f * (1.0f - s)));
    float room = std::max(0.0f, w - Slant(hgt) - S(12));
    float fs = FitSize(g_theme.medium, 12, label, room, 10.5f);
    ImVec2 ts = Measure(g_theme.medium, fs, label);
    TextFit(dl, g_theme.medium, fs, ImVec2(pos.x + (w - std::min(ts.x, room)) * 0.5f, pos.y + (hgt - ts.y) * 0.5f), room,
            Mix(ImVec4(1, 1, 1, 0.62f + 0.3f * h), ImVec4(1, 1, 1, 1), s), label);
    return pressed;
}

bool Segmented(const char* id, const char* const* labels, int count, int* index, ImVec2 pos, float width) {
    float hgt = S(36);
    float pad = S(4);
    float cell = (width - pad * 2) / (float)count;
    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->AddRectFilled(pos, ImVec2(pos.x + width, pos.y + hgt), White(0.04f));
    dl->AddRect(pos, ImVec2(pos.x + width, pos.y + hgt), White(0.07f));
    ImGui::PushID(id);
    float fi = Ease(ImGui::GetID("sel"), (float)*index, 18.0f, (float)*index);
    ImVec2 sp(pos.x + pad + cell * fi, pos.y + pad);
    Para(dl, sp, ImVec2(sp.x + cell, sp.y + hgt - pad * 2), Accent());
    bool changed = false;
    for (int i = 0; i < count; ++i) {
        ImVec2 cp(pos.x + pad + cell * i, pos.y + pad);
        ImGui::SetCursorScreenPos(cp);
        ImGui::PushID(i);
        if (ImGui::InvisibleButton("s", ImVec2(cell, hgt - pad * 2)) && *index != i) {
            *index = i;
            changed = true;
        }
        float h = Ease(ImGui::GetID("h"), ImGui::IsItemHovered() ? 1.0f : 0.0f, 18.0f);
        float a = Ease(ImGui::GetID("a"), *index == i ? 1.0f : 0.0f, 18.0f, *index == i ? 1.0f : 0.0f);
        ImGui::PopID();
        std::string cap = Caps(labels[i]);
        float room = std::max(0.0f, cell - Slant(hgt - pad * 2) - S(12));
        float fs = FitSize(g_theme.semibold, 12, cap.c_str(), room, 10);
        ImVec2 ts = Measure(g_theme.semibold, fs, cap.c_str());
        float al = 0.55f + 0.2f * h + 0.45f * a;
        TextFit(dl, g_theme.semibold, fs, ImVec2(cp.x + (cell - std::min(ts.x, room)) * 0.5f, cp.y + (hgt - pad * 2 - ts.y) * 0.5f), room,
                White(al > 1.0f ? 1.0f : al), cap.c_str());
    }
    ImGui::PopID();
    return changed;
}

bool Input(const char* id, std::string* value, const char* hint, ImVec2 pos, float width, const char* icon, bool digits) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    float hgt = S(36);
    ImGui::PushID(id);
    ImGuiID fid = ImGui::GetID("f");
    float padL = icon ? S(36) : S(12);
    ImGui::PushFont(g_theme.regular, S(13));
    float fh = ImGui::GetFontSize();
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(0, S(4)));
    ImGui::SetCursorScreenPos(ImVec2(pos.x + padL, pos.y + (hgt - fh) * 0.5f - S(4)));
    ImGui::SetNextItemWidth(width - padL - S(12));
    ImDrawListSplitter split;
    split.Split(dl, 2);
    split.SetCurrentChannel(dl, 1);
    bool changed = digits ? ImGui::InputTextWithHint("##in", hint, value, ImGuiInputTextFlags_CallbackCharFilter, DigitsOnly)
                          : ImGui::InputTextWithHint("##in", hint, value);
    bool active = ImGui::IsItemActive();
    bool hov = ImGui::IsMouseHoveringRect(pos, ImVec2(pos.x + width, pos.y + hgt));
    ImGui::PopStyleVar();
    ImGui::PopFont();
    float f = Ease(fid, active ? 1.0f : 0.0f, 18.0f);
    split.SetCurrentChannel(dl, 0);
    ImVec2 b(pos.x + width, pos.y + hgt);
    dl->AddRectFilled(pos, b, White(0.05f + (hov ? 0.02f : 0.0f)));
    dl->AddRect(pos, b, f > 0.01f ? Mix(ImVec4(1, 1, 1, 0.08f), g_theme.accent, f, 0.9f) : White(0.08f));
    if (f > 0.01f) dl->AddRectFilled(ImVec2(pos.x, b.y - S(2)), b, Accent(f));
    if (icon) Icon(dl, ImVec2(pos.x + S(18), pos.y + hgt * 0.5f), S(15), White(0.45f + 0.3f * f), icon);
    split.Merge(dl);
    ImGui::PopID();
    return changed;
}

float BuildingWidth() {
    return MeasureUpper(g_theme.semibold, 10.5f, "Being built").x + S(40);
}

void Building(ImDrawList* dl, ImVec2 rightCenter) {
    float w = BuildingWidth();
    float h = S(22);
    ImVec2 a(rightCenter.x - w, rightCenter.y - h * 0.5f);
    ImVec2 b(rightCenter.x, rightCenter.y + h * 0.5f);
    Para(dl, a, b, ImGui::ColorConvertFloat4ToU32(ImVec4(0.98f, 0.74f, 0.30f, 0.14f)));
    ImU32 col = ImGui::ColorConvertFloat4ToU32(ImVec4(0.98f, 0.74f, 0.30f, 0.95f));
    Icon(dl, ImVec2(a.x + S(16), rightCenter.y), S(12), col, ICON_HAMMER);
    ImVec2 ts = MeasureUpper(g_theme.semibold, 10.5f, "Being built");
    Upper(dl, g_theme.semibold, 10.5f, ImVec2(a.x + S(27), rightCenter.y - ts.y * 0.5f), col, "Being built");
}

void Tip(const char* text) {
    g_tip = text;
}

void DrawTip() {
    bool want = !g_tip.empty();
    if (want) g_tipShown = g_tip;
    g_tip.clear();
    float target = want ? 1.0f : 0.0f;
    g_tipAnim += (target - g_tipAnim) * (1.0f - std::exp(-18.0f * Dt()));
    if (g_tipAnim < 0.02f || g_tipShown.empty()) return;
    ImGui::PushStyleVar(ImGuiStyleVar_Alpha, g_tipAnim);
    ImDrawList* dl = ImGui::GetForegroundDrawList();
    ImVec2 vp = ImGui::GetMainViewport()->Size;
    float wrap = std::min(S(420), vp.x - S(40));
    ImGui::PushFont(g_theme.regular, S(12));
    ImVec2 ts = ImGui::CalcTextSize(g_tipShown.c_str(), nullptr, false, wrap);
    ImGui::PopFont();
    ImVec2 m = ImGui::GetIO().MousePos;
    ImVec2 p(m.x + S(14), m.y + S(18));
    ImVec2 sz(ts.x + S(22), ts.y + S(14));
    if (p.x + sz.x > vp.x - S(8)) p.x = std::max(S(8), vp.x - S(8) - sz.x);
    if (p.y + sz.y > vp.y - S(8)) p.y = std::max(S(8), m.y - S(10) - sz.y);
    ImVec2 q(p.x + sz.x, p.y + sz.y);
    dl->AddRectFilled(p, q, Bg(0.97f));
    dl->AddRect(p, q, White(0.10f));
    dl->AddRectFilled(p, ImVec2(p.x + S(2), q.y), Accent());
    Text(dl, g_theme.regular, 12, ImVec2(p.x + S(12), p.y + S(7)), White(0.9f), g_tipShown.c_str(), wrap);
    ImGui::PopStyleVar();
}

}

