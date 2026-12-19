#include "vr/panel_ui.h"
#include "imgui_internal.h"
#include "ui/icons.h"
#include "ui/menu.h"
#include "ui/ui.h"
#include "vr/icons.h"
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace vrui {

using core::Feature;
using core::Kind;
using core::Tab;
using ui::Accent;
using ui::Bg;
using ui::Black;
using ui::Btn;
using ui::Danger;
using ui::Ease;
using ui::Good;
using ui::Icon;
using ui::Measure;
using ui::S;
using ui::T;
using ui::White;

void Slab(ImDrawList* dl, ImVec2 a, ImVec2 b, ImU32 col, float dx) {
    ImVec2 pts[4] = {ImVec2(a.x + dx, a.y), ImVec2(b.x, a.y), ImVec2(b.x - dx, b.y), ImVec2(a.x, b.y)};
    dl->AddConvexPolyFilled(pts, 4, col);
}

void SlabLine(ImDrawList* dl, ImVec2 a, ImVec2 b, ImU32 col, float dx, float th) {
    float o = th * 0.5f;
    dl->PathLineTo(ImVec2(a.x + dx + o, a.y + o));
    dl->PathLineTo(ImVec2(b.x - o, a.y + o));
    dl->PathLineTo(ImVec2(b.x - dx - o, b.y - o));
    dl->PathLineTo(ImVec2(a.x + o, b.y - o));
    dl->PathStroke(col, th, ImDrawFlags_Closed);
}

namespace {

const float kW = 560.0f;
const float kH = 760.0f;
const float kM = 4.0f;
const float kPad = 20.0f;
const float kGridTop = 154.0f;
const float kFoot = 70.0f;
const int kCols = 1;
const int kRows = 5;
const int kSetRows = 7;
const int kKeyRows = 9;
const char* const kKeysPage = "keybinds";
const float kRowH = 90.0f;
const float kHeadH = 26.0f;
const float kHeadGap = 8.0f;
const float kGap = 10.0f;
const float kIndent = 30.0f;
const float kMoreW = 92.0f;
const int kKidRows = 4;

core::Model* model = nullptr;
std::mutex* mlock = nullptr;
ui::Menu* menu = nullptr;
Hooks hooks;
std::atomic<int> presses{0};
Tab tab = Tab::Survival;
bool tabSet = false;
std::string page;
int pageNo = 0;
int lastKey = -1000;
double unloadArmed = -100.0;
std::string confirmId;
std::string capture;
int keyPage = 0;
std::string openId;
int openPage = 0;

double Seconds() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
ImGuiID repeatId = 0;
double repeatNext = 0.0;

bool Listed(const std::vector<std::string>& v, const std::string& id) { return std::find(v.begin(), v.end(), id) != v.end(); }

const char* TabName(Tab t) {
    if (t == Tab::Settings) return "Settings";
    for (const core::TabLabel& l : model->tabLabels)
        if (l.tab == t) return l.name.c_str();
    return "Menu";
}

const char* TabIcon(Tab t) {
    if (t == Tab::Settings) return ICON_SETTINGS;
    for (const core::TabLabel& l : model->tabLabels)
        if (l.tab == t && l.icon) return l.icon;
    return ICON_ZAP;
}

const Page* FindPage(const std::string& id) {
    for (const Page& p : hooks.pages)
        if (p.id == id) return &p;
    return nullptr;
}

void Toggle(Feature& f, bool on) {
    core::SetFeature(*model, f, on);
    if (f.counts) Notify(f.label + (f.on ? " on" : " off"), f.on ? ICON_CHECK : ICON_X);
}

ImVec2 P(float x, float y) { return ImVec2(S(x), S(y)); }

std::string Plain(const std::string& group) {
    std::string s = group;
    const char* lead = "Warning: ";
    if (s.rfind(lead, 0) == 0) {
        s = s.substr(std::strlen(lead));
        if (!s.empty() && s[0] >= 'a' && s[0] <= 'z') s[0] = (char)(s[0] - 'a' + 'A');
    }
    return s;
}

const std::string& Lookup(const std::vector<std::pair<std::string, std::string>>& v, const std::string& id) {
    static const std::string none;
    for (const auto& p : v)
        if (p.first == id) return p.second;
    return none;
}

bool Shown(const Feature& f) { return !Listed(hooks.hidden, f.id) && !Listed(hooks.prefs, f.id); }

Feature* Owner(const Feature& f) {
    const std::string& id = Lookup(hooks.parents, f.id);
    if (id.empty()) return nullptr;
    Feature* p = model->find(id);
    if (!p || p == &f || p->tab != f.tab || p->kind != Kind::Toggle || p->building || !Shown(*p)) return nullptr;
    return p;
}

std::vector<Feature*> Kids(const Feature& f) {
    std::vector<Feature*> out;
    for (Feature& k : model->features)
        if (Shown(k) && Owner(k) == &f) out.push_back(&k);
    return out;
}

std::vector<Tab> Tabs() {
    std::vector<Tab> order = model->tabs;
    if (std::find(order.begin(), order.end(), Tab::Settings) == order.end()) order.push_back(Tab::Settings);
    if (!tabSet || std::find(order.begin(), order.end(), tab) == order.end()) {
        tab = order.front();
        tabSet = true;
    }
    return order;
}

void Background(ImDrawList* dl, ImVec2 p, ImVec2 q) {
    float r = S(16);
    dl->AddRectFilled(p, q, Bg(0.98f), r);
    dl->AddRect(p, q, White(0.10f), r, S(1.5f));
    dl->AddRectFilled(ImVec2(p.x + S(24), p.y), ImVec2(q.x - S(24), p.y + S(3)), Accent(), S(1.5f));
}

void Logo(ImDrawList* dl, ImVec2 p, float size) {
    float k = size / 240.0f;
    auto at = [&](float x, float y) { return ImVec2(p.x + (x - 8.0f) * k, p.y + (y - 8.0f) * k); };
    ImVec2 q(p.x + size, p.y + size);
    float r = 24.0f * k;
    int v0 = dl->VtxBuffer.Size;
    dl->AddRectFilled(p, q, IM_COL32(32, 32, 39, 255), r);
    ImGui::ShadeVertsLinearColorGradientKeepAlpha(dl, v0, dl->VtxBuffer.Size, p, ImVec2(p.x, q.y), IM_COL32(34, 34, 41, 255), IM_COL32(21, 21, 26, 255));
    dl->AddRect(p, q, IM_COL32(60, 60, 66, 255), r, std::max(1.0f, 2.0f * k));
    const float sl = 0.2138f;
    auto left = [&](float y) { return 93.0f - sl * (y - 48.0f); };
    auto bar = [&](float ya, float yb, float right) {
        ImVec2 pts[4] = {at(left(ya), ya), at(right, ya), at(right - sl * (yb - ya), yb), at(left(yb), yb)};
        dl->AddConvexPolyFilled(pts, 4, IM_COL32(255, 255, 255, 255));
    };
    int f0 = dl->VtxBuffer.Size;
    bar(48.0f, 208.0f, 136.0f);
    bar(48.0f, 88.0f, 210.0f);
    bar(112.0f, 148.0f, 170.0f);
    ImGui::ShadeVertsLinearColorGradientKeepAlpha(dl, f0, dl->VtxBuffer.Size, at(60.0f, 48.0f), at(200.0f, 208.0f), IM_COL32(255, 77, 83, 255),
                                                  IM_COL32(255, 99, 76, 255));
}

void PanicButton(ImDrawList* dl) {
    Feature* f = model->find("panic");
    if (!f || !f->available || f->building) return;
    const char* text = "Panic";
    float h = S(28), cy = S(35);
    ImVec2 ts = ui::MeasureUpper(T().semibold, 12, text);
    float w = ts.x + S(44);
    ImVec2 a(S(kPad), cy - h * 0.5f), b(a.x + w, cy + h * 0.5f);
    ImGui::SetCursorScreenPos(a);
    bool pressed = ImGui::InvisibleButton("##panic", ImVec2(w, h));
    bool hov = ImGui::IsItemHovered(), act = ImGui::IsItemActive();
    float hv = Ease(ImGui::GetID("##panic_h"), hov ? 1.0f : 0.0f, 18.0f);
    bool lit = confirmId == f->id;
    ui::Para(dl, a, b, Danger(lit ? 1.0f : 0.14f + 0.16f * hv + (act ? 0.2f : 0.0f)));
    if (!lit) ui::ParaLine(dl, a, b, Danger(0.85f));
    ImU32 fg = lit ? White() : Danger();
    Icon(dl, ImVec2(a.x + S(18), cy), S(14), fg, VRI_POWER);
    ui::Upper(dl, T().semibold, 12, ImVec2(a.x + S(30), cy - ts.y * 0.5f), fg, text);
    if (pressed) {
        confirmId = f->id;
        capture.clear();
    }
}

void Header(ImDrawList* dl) {
    ImVec2 ts = ui::MeasureUpper(T().semibold, 28, "Fathom");
    float lw = S(34), gap = S(12);
    float x = std::floor((S(kW) - lw - gap - ts.x) * 0.5f), y = S(18);
    Logo(dl, ImVec2(x, y), lw);
    ui::Upper(dl, T().semibold, 28, ImVec2(x + lw + gap, y), White(0.98f), "Fathom");
    PanicButton(dl);

    int n = model->activeCount();
    char buf[16];
    std::snprintf(buf, sizeof(buf), "%d ON", n);
    ImVec2 bs = ui::MeasureUpper(T().semibold, 12, buf);
    float r = S(kW - kPad), w = bs.x + S(40), cy = S(35);
    ImVec2 a(r - w, cy - S(14)), b(r, cy + S(14));
    ui::Para(dl, a, b, n > 0 ? Accent() : White(0.06f));
    if (n == 0) ui::ParaLine(dl, a, b, White(0.10f));
    Icon(dl, ImVec2(a.x + S(18), cy), S(14), White(n > 0 ? 1.0f : 0.5f), ICON_ZAP);
    ui::Upper(dl, T().semibold, 12, ImVec2(a.x + S(29), cy - bs.y * 0.5f), White(n > 0 ? 1.0f : 0.55f), buf);
}

void TabStrip(ImDrawList* dl, const std::vector<Tab>& order) {
    int n = (int)order.size();
    float gap = S(6), top = S(70), h = S(42), iw = S(50);
    float total = S(kW - kPad * 2);
    float spare = std::max(0.0f, total - gap * (n - 1) - iw * n);
    std::vector<float> on(n);
    float sum = 0.0f;
    for (int i = 0; i < n; ++i) {
        bool sel = order[i] == tab;
        ImGui::PushID(i);
        on[i] = Ease(ImGui::GetID("w"), sel ? 1.0f : 0.0f, 16.0f, sel ? 1.0f : 0.0f);
        ImGui::PopID();
        sum += on[i];
    }
    float x = S(kPad);
    for (int i = 0; i < n; ++i) {
        Tab t = order[i];
        bool sel = t == tab;
        float w = std::floor(iw + (sum > 0.01f ? spare * on[i] / sum : (sel ? spare : 0.0f)));
        if (i == n - 1) w = S(kW - kPad) - x;
        ImVec2 a(x, top), b(x + w, top + h);
        x += w + gap;
        ImGui::SetCursorScreenPos(a);
        ImGui::PushID(i);
        if (ImGui::InvisibleButton("tab", ImVec2(w, h)) && (tab != t || !page.empty() || !confirmId.empty() || !openId.empty())) {
            tab = t;
            page.clear();
            openId.clear();
            confirmId.clear();
            capture.clear();
            pageNo = 0;
        }
        float hv = Ease(ImGui::GetID("h"), ImGui::IsItemHovered() ? 1.0f : 0.0f, 18.0f);
        ImGui::PopID();
        float dx = S(8);
        Slab(dl, a, b, ui::Mix(ImVec4(1, 1, 1, 0.05f + 0.05f * hv), T().accent, on[i]), dx);
        if (on[i] < 0.99f) SlabLine(dl, a, b, White(0.09f * (1.0f - on[i])), dx, S(1));
        ImU32 col = ui::Mix(ImVec4(1, 1, 1, 0.6f + 0.3f * hv), ImVec4(1, 1, 1, 1), on[i]);
        const char* name = TabName(t);
        ImVec2 ns = Measure(T().semibold, 13.5f, name);
        float cy = a.y + h * 0.5f;
        float need = S(18) + S(8) + ns.x + S(24);
        if (w >= need && on[i] > 0.4f) {
            float cx = std::floor(a.x + (w - (S(18) + S(8) + ns.x)) * 0.5f);
            Icon(dl, ImVec2(cx + S(9), cy), S(17), col, TabIcon(t));
            float ta = std::clamp((on[i] - 0.4f) / 0.6f, 0.0f, 1.0f);
            ui::Text(dl, T().semibold, 13.5f, ImVec2(cx + S(26), cy - ns.y * 0.5f), White(ta), name);
        } else {
            Icon(dl, ImVec2(a.x + w * 0.5f, cy), S(18), col, TabIcon(t));
        }
    }
}

void InfoLine(ImDrawList* dl, const std::string& warn, int pages, const char* title, int current = -1) {
    float y = S(124), right = S(kW - kPad);
    if (current < 0) current = pageNo;
    if (pages > 1) {
        char buf[32];
        std::snprintf(buf, sizeof(buf), "%d / %d", current + 1, pages);
        ImVec2 ts = Measure(T().semibold, 13, buf);
        ui::Text(dl, T().semibold, 13, ImVec2(right - ts.x, y), White(0.6f), buf);
        float step = S(14), x0 = right - ts.x - S(14) - step * (pages - 1);
        for (int i = 0; i < pages; ++i) ui::Diamond(dl, ImVec2(x0 + step * i, y + S(9)), S(4.5f), i == current ? Accent() : White(0.25f));
        right = x0 - S(18);
    }
    float left = S(kPad);
    if (title) {
        ui::Upper(dl, T().semibold, 14, ImVec2(left + S(2), y - S(1)), Accent(), title);
    } else if (!warn.empty()) {
        Icon(dl, ImVec2(left + S(8), y + S(9)), S(14), Danger(0.95f), ICON_TRIANGLE_ALERT);
        ui::TextFit(dl, T().medium, 12.5f, ImVec2(left + S(22), y + S(1)), right - left - S(22), Danger(0.95f), warn.c_str());
    }
}

struct Cell {
    bool pressed;
    float hv;
    float av;
};

Cell CellFrame(const char* id, ImVec2 a, ImVec2 b, bool enabled, bool on, bool danger, bool button) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    bool pressed = false, hov = false, act = false;
    if (button) {
        ImGui::SetCursorScreenPos(a);
        ImGui::PushID(id);
        ImGui::SetNextItemAllowOverlap();
        pressed = ImGui::InvisibleButton("c", ImVec2(b.x - a.x, b.y - a.y)) && enabled;
        hov = ImGui::IsItemHovered() && enabled;
        act = ImGui::IsItemActive() && enabled;
        ImGui::PopID();
    }
    ImGui::PushID(id);
    float hv = Ease(ImGui::GetID("ch"), hov ? 1.0f : 0.0f, 18.0f);
    float av = Ease(ImGui::GetID("ca"), act ? 1.0f : 0.0f, 30.0f);
    float ov = Ease(ImGui::GetID("co"), on ? 1.0f : 0.0f, 16.0f, on ? 1.0f : 0.0f);
    ImGui::PopID();
    float dx = S(12);
    ImVec4 base = danger ? ImVec4(T().danger.x, T().danger.y, T().danger.z, 0.10f + 0.08f * hv + 0.10f * av)
                         : ImVec4(1, 1, 1, 0.05f + 0.04f * hv + 0.06f * av);
    ImVec4 lit(T().accent.x, T().accent.y, T().accent.z, 1.0f - 0.18f * av);
    Slab(dl, a, b, ui::Mix(base, lit, ov), dx);
    if (ov < 0.99f) {
        ImVec4 line = danger ? ImVec4(T().danger.x, T().danger.y, T().danger.z, 0.45f) : ImVec4(1, 1, 1, 0.09f);
        ImVec4 hot(T().accent.x, T().accent.y, T().accent.z, 0.8f);
        SlabLine(dl, a, b, ui::Mix(line, hot, (hv + av) * 0.5f, 1.0f - ov), dx, S(1.5f));
    }
    return {pressed, hv, av};
}

void BarText(ImDrawList* dl, ImVec2 a, ImVec2 b, float reserve, const char* label, const char* hint, ImU32 labelCol, ImU32 hintCol) {
    float x = a.x + S(30), w = b.x - x - reserve;
    float cy = (a.y + b.y) * 0.5f;
    if (hint && hint[0]) {
        ui::TextFit(dl, T().semibold, 19, ImVec2(x, cy - S(24)), w, labelCol, label);
        ui::TextFit(dl, T().regular, 14, ImVec2(x, cy + S(3)), w, hintCol, hint);
    } else {
        ImVec2 ls = Measure(T().semibold, 19, label);
        ui::TextFit(dl, T().semibold, 19, ImVec2(x, cy - ls.y * 0.5f), w, labelCol, label);
    }
}

void RightTag(ImDrawList* dl, ImVec2 b, float cy, const char* text, const char* icon, ImU32 col, bool iconAfter) {
    ImVec2 ts = ui::MeasureUpper(T().semibold, 13, text);
    float r = b.x - S(34);
    if (!icon) {
        ui::Upper(dl, T().semibold, 13, ImVec2(r - ts.x, cy - ts.y * 0.5f), col, text);
        return;
    }
    if (iconAfter) {
        Icon(dl, ImVec2(r - S(8), cy), S(16), col, icon);
        ui::Upper(dl, T().semibold, 13, ImVec2(r - S(22) - ts.x, cy - ts.y * 0.5f), col, text);
    } else {
        ui::Upper(dl, T().semibold, 13, ImVec2(r - ts.x, cy - ts.y * 0.5f), col, text);
        Icon(dl, ImVec2(r - ts.x - S(14), cy), S(16), col, icon);
    }
}

void BuildingCell(Feature& f, ImVec2 a, ImVec2 b) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    CellFrame(f.id.c_str(), a, b, false, false, false, false);
    BarText(dl, a, b, ui::BuildingWidth() + S(50), f.label.c_str(), f.hint.c_str(), White(0.45f), White(0.28f));
    ui::Building(dl, ImVec2(b.x - S(32), (a.y + b.y) * 0.5f));
}

void ToggleCell(Feature& f, ImVec2 a, ImVec2 b) {
    if (f.building) {
        BuildingCell(f, a, b);
        return;
    }
    bool enabled = f.available;
    Cell c = CellFrame(f.id.c_str(), a, b, enabled, f.on, false, true);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    float cy = (a.y + b.y) * 0.5f;
    if (!enabled) {
        BarText(dl, a, b, S(70), f.label.c_str(), f.missing.c_str(), White(0.42f), Danger(0.8f));
        Icon(dl, ImVec2(b.x - S(44), cy), S(16), White(0.35f), ICON_LOCK);
        return;
    }
    BarText(dl, a, b, S(110), f.label.c_str(), f.hint.c_str(), White(), White(f.on ? 0.88f : 0.5f));
    if (f.on) RightTag(dl, b, cy, "On", ICON_CHECK, White(), false);
    else RightTag(dl, b, cy, "Off", nullptr, White(0.38f), false);
    if (c.pressed) Toggle(f, !f.on);
}

void SliderCell(Feature& f, ImVec2 a, ImVec2 b) {
    if (f.building) {
        BuildingCell(f, a, b);
        return;
    }
    bool enabled = f.available;
    bool moved = std::fabs(f.value - f.def) > 0.001f;
    CellFrame(f.id.c_str(), a, b, enabled, false, false, false);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    float x = a.x + S(30);
    if (!enabled) {
        BarText(dl, a, b, S(40), f.label.c_str(), f.missing.c_str(), White(0.42f), Danger(0.8f));
        return;
    }
    char buf[40];
    std::snprintf(buf, sizeof(buf), f.fmt.c_str(), f.value);
    ImVec2 vs = Measure(T().semibold, 20, buf);
    ui::TextFit(dl, T().semibold, 18, ImVec2(x, a.y + S(13)), b.x - S(60) - vs.x - x, White(0.97f), f.label.c_str());
    ui::Text(dl, T().semibold, 20, ImVec2(b.x - S(34) - vs.x, a.y + S(11)), moved ? Accent() : White(0.9f), buf);

    float mx = model->sliderMax(f);
    ImGui::PushID(f.id.c_str());
    float bw = S(56), bh = S(38), by = b.y - S(12) - bh;
    ImVec2 mp(a.x + S(22), by), pp(b.x - S(34) - bw, by);
    float nv = f.value;
    bool change = false;
    if (Step("m", ICON_MINUS, mp, ImVec2(bw, bh), f.value > f.min + 1e-4f)) {
        nv = std::round((f.value - f.step) / f.step) * f.step;
        change = true;
    }
    if (Step("p", ICON_PLUS, pp, ImVec2(bw, bh), f.value < mx - 1e-4f)) {
        nv = std::round((f.value + f.step) / f.step) * f.step;
        change = true;
    }
    float kr = S(6);
    float x0 = mp.x + bw + S(16) + kr, x1 = pp.x - S(16) - kr, ty = by + bh * 0.5f;
    ImGui::SetCursorScreenPos(ImVec2(x0 - kr, by));
    ImGui::InvisibleButton("s", ImVec2(std::max(1.0f, x1 - x0 + kr * 2.0f), bh));
    bool act = ImGui::IsItemActive();
    bool hov = ImGui::IsItemHovered();
    if (act && x1 > x0) {
        float u = std::clamp((ImGui::GetIO().MousePos.x - x0) / (x1 - x0), 0.0f, 1.0f);
        float v = f.min + u * (f.max - f.min);
        v = std::round(v / f.step) * f.step;
        v = std::clamp(v, f.min, mx);
        if (std::fabs(v - f.value) > 0.0001f) {
            nv = v;
            change = true;
        }
    }
    float frac = f.max > f.min ? std::clamp((f.value - f.min) / (f.max - f.min), 0.0f, 1.0f) : 0.0f;
    float k = Ease(ImGui::GetID("k"), frac, 26.0f, frac);
    float hv = Ease(ImGui::GetID("h"), hov || act ? 1.0f : 0.0f, 18.0f);
    ImGui::PopID();
    float kx = x0 + (x1 - x0) * k;
    dl->AddRectFilled(ImVec2(x0 - kr, ty - S(3)), ImVec2(x1 + kr, ty + S(3)), White(0.10f));
    dl->AddRectFilled(ImVec2(x0 - kr, ty - S(3)), ImVec2(kx, ty + S(3)), Accent());
    float kw = S(4) + S(1) * hv, kh = S(12) + S(2) * hv;
    if (act) dl->AddCircleFilled(ImVec2(kx, ty), S(15), Accent(0.18f));
    ui::Para(dl, ImVec2(kx - kw - S(2), ty - kh), ImVec2(kx + kw + S(2), ty + kh), White());
    if (change) {
        nv = std::clamp(nv, std::min(f.min, f.def), mx);
        core::SetValue(*model, f, nv);
    }
}

void ActionCell(Feature& f, ImVec2 a, ImVec2 b) {
    if (f.building) {
        BuildingCell(f, a, b);
        return;
    }
    const Page* pg = FindPage(f.id);
    bool enabled = f.available;
    bool danger = Listed(hooks.danger, f.id);
    Cell c = CellFrame(f.id.c_str(), a, b, enabled, false, danger, true);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    float dim = enabled ? 1.0f : 0.42f;
    BarText(dl, a, b, S(150), f.label.c_str(), enabled ? f.hint.c_str() : f.missing.c_str(), White(0.97f * dim),
            enabled ? White(0.5f) : Danger(0.8f));
    const char* label = pg ? "Open" : f.actionLabel.c_str();
    ImU32 col = danger ? Danger(dim) : Accent(dim);
    RightTag(dl, b, (a.y + b.y) * 0.5f, label, pg ? ICON_CHEVRON_RIGHT : danger ? VRI_LOG_OUT : ICON_ZAP, col, true);
    if (!c.pressed) return;
    if (pg) {
        page = pg->id;
    } else if (f.confirm) {
        confirmId = f.id;
        capture.clear();
    } else {
        Run(f);
    }
}

void FeatureCell(Feature& f, ImVec2 a, ImVec2 b) {
    switch (f.kind) {
    case Kind::Toggle: ToggleCell(f, a, b); break;
    case Kind::Slider: SliderCell(f, a, b); break;
    default: ActionCell(f, a, b); break;
    }
}

void FatCell(const char* id, ImVec2 a, ImVec2 b, const char* label, const char* hint, const char* icon, bool danger, bool& go) {
    Cell c = CellFrame(id, a, b, true, false, danger, true);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    BarText(dl, a, b, S(80), label, hint, danger ? Danger() : White(0.97f), White(0.5f));
    Icon(dl, ImVec2(b.x - S(44), (a.y + b.y) * 0.5f), S(20), danger ? Danger() : Accent(), icon);
    go = c.pressed;
}

void AllOffCell(ImVec2 a, ImVec2 b) {
    bool on = model->unselected;
    Cell c = CellFrame("alloff", a, b, true, on, false, true);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    float cy = (a.y + b.y) * 0.5f;
    BarText(dl, a, b, S(110), "Unselect all", core::UnselectHint(*model).c_str(), White(), White(on ? 0.88f : 0.5f));
    if (on) RightTag(dl, b, cy, "On", ICON_CHECK, White(), false);
    else RightTag(dl, b, cy, "Off", nullptr, White(0.38f), false);
    if (!c.pressed) return;
    bool any = model->waitCount() > 0;
    core::UnselectAll(*model, !on);
    if (!on) Notify("Everything is off", ICON_X);
    else if (!any) Notify("Unselect all is off", ICON_CHECK);
    else Notify(model->waitCount() ? "The rest turns back on when the game is ready" : "Your modules are back on", ICON_CHECK);
}

void ClearAllCell(ImVec2 a, ImVec2 b) {
    Cell c = CellFrame("clearall", a, b, true, false, false, true);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    float cy = (a.y + b.y) * 0.5f;
    BarText(dl, a, b, S(110), "Unselect all completely", core::ClearHint(*model).c_str(), White(), White(0.5f));
    RightTag(dl, b, cy, "Apply", nullptr, Accent(), false);
    if (!c.pressed) return;
    core::ClearAll(*model);
    Notify("Everything is off and nothing is remembered", ICON_X);
}

struct Slot {
    ImVec2 a, b;
};

std::vector<Slot> Slots(int rows = kRows) {
    std::vector<Slot> out;
    float gap = S(10);
    float x0 = S(kPad), y0 = S(kGridTop);
    float w = std::floor((S(kW - kPad * 2) - gap * (kCols - 1)) / kCols);
    float h = std::floor((S(kH - kFoot - kM) - y0 - S(8) - gap * (rows - 1)) / rows);
    for (int r = 0; r < rows; ++r)
        for (int c = 0; c < kCols; ++c) {
            ImVec2 a(x0 + c * (w + gap), y0 + r * (h + gap));
            out.push_back({a, ImVec2(a.x + w, a.y + h)});
        }
    return out;
}

struct Item {
    Feature* f = nullptr;
    const std::string* head = nullptr;
    float y = 0.0f;
};

using Sheet = std::vector<Item>;

std::vector<Sheet> Sheets(Tab t) {
    std::vector<std::pair<const std::string*, std::vector<Feature*>>> blocks;
    for (Feature& f : model->features) {
        if (f.tab != t || !Shown(f) || Owner(f)) continue;
        const std::string* s = &Lookup(hooks.sections, f.id);
        if (blocks.empty() || *blocks.back().first != *s) blocks.push_back({s, {}});
        blocks.back().second.push_back(&f);
    }
    std::vector<Sheet> out(1);
    float room = kH - kFoot - kM - kGridTop - 8.0f, used = 0.0f;
    for (const auto& b : blocks) {
        float head = b.first->empty() ? 0.0f : kHeadH + kHeadGap;
        float n = (float)b.second.size();
        float whole = head + n * kRowH + (n - 1.0f) * kGap;
        if (used > 0.0f && used + kGap + whole > room && whole <= room && used >= room * 0.5f) {
            out.emplace_back();
            used = 0.0f;
        }
        bool headed = false;
        for (Feature* f : b.second) {
            float need = (headed ? 0.0f : head) + kRowH;
            if (used > 0.0f && used + kGap + need > room) {
                out.emplace_back();
                used = 0.0f;
                headed = false;
            }
            float y = used > 0.0f ? used + kGap : 0.0f;
            if (!headed && head > 0.0f) {
                out.back().push_back({nullptr, b.first, y});
                y += head;
            }
            headed = true;
            out.back().push_back({f, nullptr, y});
            used = y + kRowH;
        }
    }
    if (out.size() > 1 && out.back().empty()) out.pop_back();
    return out;
}

void SectionHead(ImDrawList* dl, float y, const std::string& text) {
    float x0 = S(kPad), x1 = S(kW - kPad), cy = std::floor(y + S(kHeadH) * 0.5f);
    ui::Diamond(dl, ImVec2(x0 + S(8), cy), S(4), Accent());
    ImVec2 ts = ui::MeasureUpper(T().semibold, 13, text.c_str());
    ui::Upper(dl, T().semibold, 13, ImVec2(x0 + S(22), cy - std::floor(ts.y * 0.5f)), White(0.75f), text.c_str());
    float lx = x0 + S(22) + ts.x + S(14);
    if (lx < x1) dl->AddRectFilled(ImVec2(lx, cy), ImVec2(x1, cy + std::max(1.0f, S(1))), White(0.10f));
}

bool MoreButton(const Feature& f, ImVec2 a, ImVec2 b, bool open) {
    std::string id = "more_" + f.id;
    Cell c = CellFrame(id.c_str(), a, b, true, open, false, true);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    float cx = std::floor((a.x + b.x) * 0.5f), cy = std::floor((a.y + b.y) * 0.5f);
    ImU32 col = open ? White() : White(0.62f + 0.38f * c.hv);
    const char* word = open ? "Close" : "Settings";
    ImVec2 ws = ui::MeasureUpper(T().semibold, 10.5f, word);
    bool label = ws.x <= b.x - a.x - S(30);
    Icon(dl, ImVec2(cx, label ? cy - S(9) : cy), S(19), col, open ? ICON_X : ICON_SLIDERS_HORIZONTAL);
    if (label) ui::Upper(dl, T().semibold, 10.5f, ImVec2(std::floor(cx - ws.x * 0.5f), cy + S(8)), col, word);
    return c.pressed;
}

void ListCell(Feature& f, ImVec2 a, ImVec2 b, bool open) {
    if (f.kind != Kind::Toggle || f.building || Kids(f).empty()) {
        FeatureCell(f, a, b);
        return;
    }
    float sw = S(kMoreW), gap = S(8);
    ToggleCell(f, a, ImVec2(b.x - sw - gap, b.y));
    if (!MoreButton(f, ImVec2(b.x - sw, a.y), b, open)) return;
    if (open) {
        openId.clear();
    } else {
        openId = f.id;
        openPage = 0;
        capture.clear();
    }
}

void FeatureGrid(Tab t) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    std::vector<Sheet> sheets = Sheets(t);
    if (sheets.front().empty()) {
        Empty(P(kPad, kGridTop), P(kW - kPad, kH - kFoot), ICON_INFO, "Nothing here yet");
        return;
    }
    int pages = (int)sheets.size();
    pageNo = std::clamp(pageNo, 0, pages - 1);
    const Sheet& sheet = sheets[pageNo];
    std::string warn;
    for (const Item& it : sheet)
        if (it.f) {
            warn = Plain(it.f->group);
            break;
        }
    InfoLine(dl, warn, pages, nullptr);
    float x0 = S(kPad), x1 = S(kW - kPad), top = S(kGridTop), rh = std::floor(S(kRowH));
    for (const Item& it : sheet) {
        float y = std::floor(top + S(it.y));
        if (it.head) SectionHead(dl, y, *it.head);
        else ListCell(*it.f, ImVec2(x0, y), ImVec2(x1, y + rh), false);
    }
}

int OpenPages(const Feature& p) { return std::max(1, ((int)Kids(p).size() + kKidRows - 1) / kKidRows); }

void OpenView(Feature& p) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    std::vector<Feature*> kids = Kids(p);
    int pages = std::max(1, ((int)kids.size() + kKidRows - 1) / kKidRows);
    openPage = std::clamp(openPage, 0, pages - 1);
    InfoLine(dl, Plain(p.group), pages, nullptr, openPage);
    float x0 = S(kPad), x1 = S(kW - kPad), y = S(kGridTop), rh = std::floor(S(kRowH)), gap = S(kGap);
    ListCell(p, ImVec2(x0, y), ImVec2(x1, y + rh), true);
    if (openId.empty()) return;
    float ix = x0 + S(kIndent), gx = x0 + S(12), th = std::max(1.0f, S(1.5f));
    float lineTop = y + rh + S(3), lastMid = lineTop;
    y = std::floor(y + rh + gap);
    bool dim = !p.on;
    if (dim) ImGui::PushStyleVar(ImGuiStyleVar_Alpha, ImGui::GetStyle().Alpha * 0.5f);
    size_t first = (size_t)openPage * kKidRows;
    for (size_t i = first; i < kids.size() && i < first + kKidRows; ++i) {
        float mid = std::floor(y + rh * 0.5f);
        dl->AddRectFilled(ImVec2(gx, mid - th * 0.5f), ImVec2(ix + S(6), mid + th * 0.5f), White(0.16f));
        FeatureCell(*kids[i], ImVec2(ix, y), ImVec2(x1, y + rh));
        lastMid = mid;
        y = std::floor(y + rh + gap);
    }
    dl->AddRectFilled(ImVec2(gx - th * 0.5f, lineTop), ImVec2(gx + th * 0.5f, lastMid + th * 0.5f), White(0.16f));
    if (!dim) return;
    ImGui::PopStyleVar();
    std::string note = (kids.size() == 1 ? "This works while " : "These work while ") + p.label + " is on";
    if (y + S(18) <= S(kH - kFoot - kM - 6)) ui::TextFit(dl, T().medium, 12.5f, ImVec2(ix + S(6), y - S(2)), x1 - ix - S(6), White(0.5f), note.c_str());
}

std::vector<Feature*> PrefList() {
    std::vector<Feature*> out;
    for (const std::string& id : hooks.prefs)
        if (Feature* f = model->find(id)) out.push_back(f);
    return out;
}

int FirstPrefs() { return std::max(0, kSetRows - 3 - (FindPage(kKeysPage) ? 1 : 0)); }

int PrefPages() {
    int extra = (int)PrefList().size() - FirstPrefs();
    return extra > 0 ? (extra + kRows - 1) / kRows : 0;
}

int SettingsPages() { return 1 + PrefPages() + (hooks.controls.empty() ? 0 : 1); }

void SettingsGrid() {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    int pages = SettingsPages();
    pageNo = std::clamp(pageNo, 0, pages - 1);
    InfoLine(dl, std::string(), pages, nullptr);
    std::vector<Feature*> prefs = PrefList();
    size_t first = (size_t)FirstPrefs();
    int extra = PrefPages();
    if (pageNo > 0 && pageNo <= extra) {
        std::vector<Slot> slots = Slots();
        size_t from = first + (size_t)(pageNo - 1) * kRows;
        for (size_t i = from; i < prefs.size() && i - from < slots.size(); ++i) FeatureCell(*prefs[i], slots[i - from].a, slots[i - from].b);
        return;
    }
    if (pageNo > extra) {
        float x = S(kPad), w = S(kW - kPad * 2), row = S(42);
        float h = S(48) + row * hooks.controls.size() + S(12);
        float ry = Card(ImVec2(x, S(kGridTop)), w, h, "Controls");
        float lx = x + S(32), half = std::floor((w - S(56)) * 0.42f);
        for (const auto& c : hooks.controls) {
            ui::TextFit(dl, T().semibold, 14.0f, ImVec2(lx, ry + S(10)), half - S(8), White(0.95f), c.first.c_str());
            ui::TextFit(dl, T().regular, 14.0f, ImVec2(lx + half, ry + S(10)), x + w - S(24) - lx - half, White(0.6f), c.second.c_str());
            ry += row;
        }
        return;
    }
    std::vector<Slot> slots = Slots(kSetRows);
    size_t k = 0;
    bool go = false;
    if (FindPage(kKeysPage)) {
        FatCell("keybinds", slots[k].a, slots[k].b, "Keybinds", "A keyboard key for any module", ICON_KEYBOARD, false, go);
        if (go) {
            page = kKeysPage;
            keyPage = 0;
            capture.clear();
        }
        ++k;
    }
    for (size_t i = 0; i < prefs.size() && i < first && k + 3 < slots.size(); ++i) {
        FeatureCell(*prefs[i], slots[k].a, slots[k].b);
        ++k;
    }
    AllOffCell(slots[k].a, slots[k].b);
    ++k;
    ClearAllCell(slots[k].a, slots[k].b);
    ++k;
    double now = Seconds();
    bool armed = now - unloadArmed < 3.0;
    FatCell("unload", slots[k].a, slots[k].b, armed ? "Press again" : "Unload Fathom",
            armed ? "Press once more to unload" : "Takes the menu out of the game", VRI_LOG_OUT, true, go);
    if (go) {
        if (armed) {
            unloadArmed = -100.0;
            model->requestUnload = true;
            Notify("Unloading Fathom", VRI_LOG_OUT);
        } else {
            unloadArmed = now;
        }
    }
}

std::vector<Feature*> Bindable() {
    std::vector<Feature*> out;
    for (Tab t : model->tabs) {
        if (t == Tab::Settings) continue;
        for (Feature& f : model->features)
            if (f.tab == t && f.counts && !f.building && (f.kind == Kind::Toggle || f.kind == Kind::Action)) out.push_back(&f);
    }
    return out;
}

int KeyPages() { return std::max(1, ((int)Bindable().size() + kKeyRows - 1) / kKeyRows); }

void KeyRow(Feature& f, ImVec2 a, ImVec2 b) {
    bool armed = capture == f.id;
    std::string id = "kb_" + f.id;
    Cell c = CellFrame(id.c_str(), a, b, true, armed, false, true);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    float cy = (a.y + b.y) * 0.5f;
    Icon(dl, ImVec2(a.x + S(30), cy), S(15), White(armed ? 1.0f : 0.5f), TabIcon(f.tab));
    std::string k = armed ? std::string("Press a key") : f.key ? KeyName(f.key) : std::string("None");
    ImVec2 ks = ui::MeasureUpper(T().semibold, 12.5f, k.c_str());
    float ch = S(28), cw = std::max(S(70), ks.x + S(30));
    ImVec2 ca(b.x - S(26) - cw, cy - ch * 0.5f), cb(b.x - S(26), cy + ch * 0.5f);
    ImVec2 ls = Measure(T().semibold, 16, f.label.c_str());
    float lx = a.x + S(50);
    ui::TextFit(dl, T().semibold, 16, ImVec2(lx, cy - ls.y * 0.5f), ca.x - S(12) - lx, White(), f.label.c_str());
    ImU32 fg = White(0.36f);
    if (armed) {
        ui::Para(dl, ca, cb, White(0.24f));
        fg = White();
    } else if (f.key) {
        ui::Para(dl, ca, cb, White(0.10f));
        ui::ParaLine(dl, ca, cb, White(0.18f));
        fg = White(0.95f);
    } else {
        ui::ParaLine(dl, ca, cb, White(0.10f));
    }
    ui::Upper(dl, T().semibold, 12.5f, ImVec2(std::floor(ca.x + (cw - ks.x) * 0.5f), cy - ks.y * 0.5f), fg, k.c_str());
    if (c.pressed) capture = armed ? std::string() : f.id;
}

void KeybindsPage(ImVec2 a, ImVec2 b) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    std::vector<Feature*> list = Bindable();
    int pages = std::max(1, ((int)list.size() + kKeyRows - 1) / kKeyRows);
    keyPage = std::clamp(keyPage, 0, pages - 1);
    bool armed = !capture.empty();
    Icon(dl, ImVec2(a.x + S(9), a.y + S(9)), S(16), Accent(), ICON_KEYBOARD);
    ui::TextFit(dl, T().medium, 13.5f, ImVec2(a.x + S(26), a.y), b.x - a.x - S(26), White(armed ? 0.92f : 0.62f),
                armed ? "Press a key now, with the game window in front. Escape removes it" : "Tap a module, then press a key with the game window in front");
    float y = a.y + S(30), h = S(48), gap = S(6);
    size_t first = (size_t)keyPage * kKeyRows;
    for (size_t i = first; i < list.size() && i < first + kKeyRows; ++i) {
        KeyRow(*list[i], ImVec2(a.x, y), ImVec2(b.x, y + h));
        y += h + gap;
    }
}

void ConfirmView(Feature& f) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    float cx = S(kW * 0.5f), by = S(kGridTop + 18), bs = S(64);
    ui::Para(dl, ImVec2(cx - bs * 0.5f, by), ImVec2(cx + bs * 0.5f, by + bs), Danger());
    Icon(dl, ImVec2(cx, by + bs * 0.5f), S(30), White(), ICON_TRIANGLE_ALERT);
    const char* title = "Are you sure?";
    ImVec2 ts = ui::MeasureUpper(T().semibold, 26, title);
    ui::Upper(dl, T().semibold, 26, ImVec2(std::floor(cx - ts.x * 0.5f), by + bs + S(18)), White(), title);
    const std::string& body = f.hint.empty() ? f.label : f.hint;
    float maxW = S(kW - kPad * 2 - 20);
    ImVec2 hs = Measure(T().regular, 15, body.c_str());
    float hw = std::min(hs.x, maxW);
    ui::TextFit(dl, T().regular, 15, ImVec2(std::floor(cx - hw * 0.5f), by + bs + S(58)), maxW, White(0.66f), body.c_str());
    std::string word = f.actionLabel.empty() ? f.label : f.actionLabel;
    for (char& ch : word) ch = (char)std::tolower((unsigned char)ch);
    std::string yes = "Yes, " + word;
    float x0 = S(kPad), x1 = S(kW - kPad), h = S(86), y = by + bs + S(104);
    bool go = false;
    FatCell("confirm_yes", ImVec2(x0, y), ImVec2(x1, y + h), yes.c_str(), "Do it now", VRI_POWER, true, go);
    if (go) {
        confirmId.clear();
        Run(f);
        return;
    }
    y += h + S(12);
    FatCell("confirm_no", ImVec2(x0, y), ImVec2(x1, y + h), "Cancel", "Keep everything as it is", ICON_X, false, go);
    if (go) confirmId.clear();
}

int TabPages() {
    if (tab == Tab::Settings) return SettingsPages();
    return (int)Sheets(tab).size();
}

bool FootButton(const char* id, ImVec2 a, ImVec2 b, const char* label, const char* icon, bool right, bool primary, bool enabled) {
    ImGui::SetCursorScreenPos(a);
    ImGui::PushID(id);
    bool pressed = ImGui::InvisibleButton("f", ImVec2(b.x - a.x, b.y - a.y)) && enabled;
    bool hov = ImGui::IsItemHovered() && enabled;
    bool act = ImGui::IsItemActive() && enabled;
    float hv = Ease(ImGui::GetID("h"), hov ? 1.0f : 0.0f, 18.0f);
    ImGui::PopID();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    float dim = enabled ? 1.0f : 0.35f;
    bool lit = primary && enabled;
    ImU32 bg = lit ? ui::Mix(T().accent, ImVec4(1, 0.5f, 0.55f, 1), 0.25f * hv, act ? 0.8f : 1.0f) : White((0.06f + 0.05f * hv + (act ? 0.06f : 0.0f)) * dim);
    ui::Para(dl, a, b, bg);
    if (!lit) ui::ParaLine(dl, a, b, White(0.10f * dim));
    ImU32 fg = lit ? White() : White(0.9f * dim);
    ImVec2 ts = Measure(T().semibold, 15, label);
    float cy = (a.y + b.y) * 0.5f, iw = S(22);
    float x = std::floor((a.x + b.x - ts.x - iw) * 0.5f);
    if (right) {
        ui::Text(dl, T().semibold, 15, ImVec2(x, cy - ts.y * 0.5f), fg, label);
        Icon(dl, ImVec2(x + ts.x + S(14), cy), S(18), fg, icon);
    } else {
        Icon(dl, ImVec2(x + S(8), cy), S(18), fg, icon);
        ui::Text(dl, T().semibold, 15, ImVec2(x + iw, cy - ts.y * 0.5f), fg, label);
    }
    return pressed;
}

void Footer(ImDrawList* dl) {
    float y = S(kH - kFoot - kM) + S(8), h = S(48), bw = S(150);
    ImVec2 la(S(kPad), y), lb(la.x + bw, y + h);
    ImVec2 rb(S(kW - kPad), y + h), ra(rb.x - bw, y);
    bool asking = !confirmId.empty();
    bool keys = !asking && page == kKeysPage;
    bool sub = asking || !page.empty();
    Feature* op = sub || openId.empty() ? nullptr : model->find(openId);
    bool open = op != nullptr;
    int pages = keys ? KeyPages() : sub ? 1 : open ? OpenPages(*op) : TabPages();
    if (FootButton("prev", la, lb, "Back", VRI_CHEVRON_LEFT, false, false, sub || open || pageNo > 0)) {
        if (asking) {
            confirmId.clear();
        } else if (keys && keyPage > 0) {
            --keyPage;
            capture.clear();
        } else if (sub) {
            page.clear();
            capture.clear();
        } else if (open) {
            if (openPage > 0) --openPage;
            else openId.clear();
        } else {
            --pageNo;
        }
    }
    bool more = keys ? keyPage < pages - 1 : open ? openPage < pages - 1 : !sub && pageNo < pages - 1;
    if (FootButton("next", ra, rb, "Next", ICON_CHEVRON_RIGHT, true, true, more)) {
        if (keys) {
            ++keyPage;
            capture.clear();
        } else if (open) {
            ++openPage;
        } else {
            ++pageNo;
        }
    }
    float cx = S(kW * 0.5f);
    float maxW = ra.x - lb.x - S(24);
    bool good = false;
    std::string st = hooks.status ? hooks.status(good) : std::string();
    if (!st.empty()) {
        ImVec2 ts = Measure(T().medium, 12, st.c_str());
        float tw = std::min(ts.x, maxW);
        float tx = std::floor(cx - tw * 0.5f + S(6));
        ui::Diamond(dl, ImVec2(tx - S(10), y + S(17)), S(3.5f), good ? Accent() : White(0.35f));
        ui::TextFit(dl, T().medium, 12, ImVec2(tx, y + S(9)), maxW, White(0.7f), st.c_str());
    }
    if (!hooks.hideHint.empty()) {
        ImVec2 hs = Measure(T().regular, 11, hooks.hideHint.c_str());
        float hw = std::min(hs.x, maxW);
        ui::TextFit(dl, T().regular, 11, ImVec2(std::floor(cx - hw * 0.5f), y + S(28)), maxW, White(0.38f), hooks.hideHint.c_str());
    }
}

void Content(ImDrawList* dl) {
    std::vector<Tab> order = Tabs();
    TabStrip(dl, order);
    Feature* asked = confirmId.empty() ? nullptr : model->find(confirmId);
    if (!asked) confirmId.clear();
    Feature* opened = openId.empty() ? nullptr : model->find(openId);
    if (opened && (opened->tab != tab || !Shown(*opened) || Owner(*opened) || Kids(*opened).empty())) opened = nullptr;
    if (!opened) openId.clear();
    int key = (int)tab * 100 + pageNo;
    if (opened) key = 300000 + (int)(opened - model->features.data()) * 10 + openPage;
    if (!page.empty()) {
        key = 100000;
        for (size_t i = 0; i < hooks.pages.size(); ++i)
            if (hooks.pages[i].id == page) key = 100000 + (int)i * 100 + (page == kKeysPage ? keyPage : 0);
    }
    if (asked) key = 200000;
    const Page* pg = page.empty() ? nullptr : FindPage(page);
    if (!page.empty() && (!pg || !pg->draw)) {
        page.clear();
        pg = nullptr;
    }
    if (asked || page != kKeysPage) capture.clear();
    Header(dl);
    if (key != lastKey) {
        lastKey = key;
        ui::SetAnim(ImGui::GetID("fade"), 0.0f);
    }
    float fade = Ease(ImGui::GetID("fade"), 1.0f, 13.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_Alpha, ImGui::GetStyle().Alpha * fade);
    if (asked) {
        InfoLine(dl, std::string(), 1, asked->label.c_str());
        ConfirmView(*asked);
    } else if (pg) {
        bool keys = page == kKeysPage;
        InfoLine(dl, std::string(), keys ? KeyPages() : 1, pg->title.c_str(), keys ? keyPage : 0);
        pg->draw(P(kPad, kGridTop + (1.0f - fade) * 10), P(kW - kPad, kH - kFoot - kM - 6));
    } else if (opened) {
        OpenView(*opened);
    } else if (tab == Tab::Settings) {
        SettingsGrid();
    } else {
        FeatureGrid(tab);
    }
    ImGui::PopStyleVar();
    Footer(dl);
}

void Cursor() {
    ImGuiIO& io = ImGui::GetIO();
    if (!ImGui::IsMousePosValid(&io.MousePos)) return;
    ImDrawList* fg = ImGui::GetForegroundDrawList();
    ImVec2 mp = io.MousePos;
    bool dn = io.MouseDown[0];
    float pr = Ease(ImGui::GetID("##cursor"), dn ? 1.0f : 0.0f, 30.0f);
    float r = S(8) - S(2) * pr;
    fg->AddCircleFilled(mp, r + S(4), Black(0.28f));
    fg->AddCircleFilled(mp, r, ui::Mix(ImVec4(1, 1, 1, 0.92f), T().accent, pr));
    fg->AddCircle(mp, r + S(1), Black(0.4f), 0, S(1.5f));
}

}

void Setup(core::Model* m, std::mutex* lock, ui::Menu* mn, Hooks h) {
    model = m;
    mlock = lock;
    menu = mn;
    hooks = std::move(h);
    if (hooks.keybinds) hooks.pages.push_back({kKeysPage, "Keybinds", [](ImVec2 a, ImVec2 b) { KeybindsPage(a, b); }});
    Reset();
}

void Reset() {
    page.clear();
    tabSet = false;
    pageNo = 0;
    lastKey = -1000;
    unloadArmed = -100.0;
    repeatId = 0;
    confirmId.clear();
    capture.clear();
    keyPage = 0;
    openId.clear();
    openPage = 0;
}

std::string& KeyCapture() { return capture; }

bool HasPage(const std::string& id) { return FindPage(id) != nullptr; }

void ShowPage(const std::string& id) {
    page = id;
    openId.clear();
    confirmId.clear();
    capture.clear();
}

std::string KeyName(int key) {
    if (key < ImGuiKey_NamedKey_BEGIN || key >= ImGuiKey_NamedKey_END) return "None";
    const char* n = ImGui::GetKeyName((ImGuiKey)key);
    std::string out;
    for (size_t i = 0; n && n[i]; ++i) {
        unsigned char c = (unsigned char)n[i];
        if (i > 0 && std::islower((unsigned char)n[i - 1]) && (std::isupper(c) || std::isdigit(c))) out += ' ';
        out += (char)c;
    }
    return out;
}

core::Model* Model() { return model; }

int TakePresses() { return presses.exchange(0); }

void Notify(const std::string& text, const char* icon) {
    if (menu) menu->Notify(text, icon);
}

void Run(Feature& f) {
    if (!f.available || f.building) {
        Notify(f.label + (f.building ? " is still being built" : " is not available"), ICON_LOCK);
        return;
    }
    f.result.clear();
    if (f.apply) f.apply(f);
    Notify(f.result.empty() ? f.label + " done" : f.result, f.result.empty() ? ICON_CHECK : ICON_INFO);
}

float Card(ImVec2 pos, float w, float h, const char* title) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 b(pos.x + w, pos.y + h);
    float dx = S(12);
    Slab(dl, pos, b, White(0.045f), dx);
    SlabLine(dl, pos, b, White(0.09f), dx, S(1.5f));
    if (!title) return pos.y + S(12);
    ui::Diamond(dl, ImVec2(pos.x + dx + S(20), pos.y + S(25)), S(4.5f), Accent());
    ui::Upper(dl, T().semibold, 14, ImVec2(pos.x + dx + S(32), pos.y + S(15)), Accent(), title);
    return pos.y + S(48);
}

float Banner(ImVec2 pos, float w, const char* text) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    float h = S(36), dx = S(8);
    ImVec2 b(pos.x + w, pos.y + h);
    Slab(dl, pos, b, Danger(0.12f), dx);
    SlabLine(dl, pos, b, Danger(0.42f), dx, S(1.5f));
    Icon(dl, ImVec2(pos.x + S(28), pos.y + h * 0.5f), S(15), Danger(), ICON_TRIANGLE_ALERT);
    ImVec2 ts = Measure(T().medium, 13, text);
    ui::TextFit(dl, T().medium, 13, ImVec2(pos.x + S(44), pos.y + std::floor((h - ts.y) * 0.5f)), w - S(60), Danger(), text);
    return h + S(10);
}

float RowHeight(const Feature& f) { return S(f.kind == Kind::Slider && !f.building && f.available ? 96.0f : 66.0f); }

void FeatureRow(Feature& f, ImVec2 pos, float w) { FeatureCell(f, pos, ImVec2(pos.x + w, pos.y + RowHeight(f))); }

bool Step(const char* id, const char* icon, ImVec2 pos, ImVec2 size, bool enabled) {
    ImGui::SetCursorScreenPos(pos);
    ImGui::PushID(id);
    ImGui::InvisibleButton("b", size);
    ImGuiID iid = ImGui::GetItemID();
    bool hov = ImGui::IsItemHovered() && enabled;
    bool act = ImGui::IsItemActive() && enabled;
    double now = ImGui::GetTime();
    bool fire = false;
    if (enabled && ImGui::IsItemActivated()) {
        fire = true;
        repeatId = iid;
        repeatNext = now + 0.45;
    } else if (act && repeatId == iid && now >= repeatNext) {
        fire = true;
        repeatNext = now + 0.09;
    }
    float hv = Ease(ImGui::GetID("h"), hov ? 1.0f : 0.0f, 18.0f);
    ImGui::PopID();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    float dim = enabled ? 1.0f : 0.35f;
    ImVec2 b(pos.x + size.x, pos.y + size.y);
    ui::Para(dl, pos, b, act ? Accent(0.32f) : White((0.06f + 0.06f * hv) * dim));
    ui::ParaLine(dl, pos, b, act ? Accent(0.75f) : White(0.10f * dim));
    Icon(dl, ImVec2(pos.x + size.x * 0.5f, pos.y + size.y * 0.5f), S(16), act ? Accent() : White(0.92f * dim), icon);
    return fire;
}

float Pill(ImDrawList* dl, ImVec2 leftCenter, const char* icon, const char* text, ImU32 fg, ImU32 bg) {
    ImVec2 ts = Measure(T().medium, 12, text);
    float iw = icon ? S(20) : 0.0f;
    float w = ts.x + S(24) + iw, h = S(28);
    ImVec2 a(leftCenter.x, leftCenter.y - h * 0.5f), b(a.x + w, a.y + h);
    ui::Para(dl, a, b, bg);
    if (icon) Icon(dl, ImVec2(a.x + S(12) + S(7), leftCenter.y), S(14), fg, icon);
    ui::Text(dl, T().medium, 12, ImVec2(a.x + S(12) + iw, leftCenter.y - ts.y * 0.5f), fg, text);
    return w;
}

void Empty(ImVec2 a, ImVec2 b, const char* icon, const char* text) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    float cx = (a.x + b.x) * 0.5f, cy = a.y + std::min(S(120), (b.y - a.y) * 0.4f);
    Icon(dl, ImVec2(cx, cy), S(28), White(0.22f), icon);
    ImVec2 ts = Measure(T().medium, 13, text);
    ui::Text(dl, T().medium, 13, ImVec2(cx - ts.x * 0.5f, cy + S(26)), White(0.45f), text);
}

void Draw(int w, int h) {
    if (!model || !mlock) return;
    std::lock_guard<std::mutex> g(*mlock);
    T().scale = (float)w / kW;
    ui::ApplyStyle();
    ImGui::SetNextWindowPos(ImVec2(0, 0));
    ImGui::SetNextWindowSize(ImVec2((float)w, (float)h));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
    ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoSavedSettings |
                             ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoNav |
                             ImGuiWindowFlags_NoBringToFrontOnFocus;
    ImGui::Begin("##fathom_vr", nullptr, flags);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 p(S(kM), S(kM)), q((float)w - S(kM), (float)h - S(kM));
    Background(dl, p, q);
    Content(dl);
    ImGui::End();
    ImGui::PopStyleVar();
    Cursor();
    if (ImGui::IsMouseClicked(0) && ImGui::IsAnyItemActive()) presses.fetch_add(1);
}

}
