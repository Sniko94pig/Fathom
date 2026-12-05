#include "vr/panel_ui.h"
#include "ui/icons.h"
#include "ui/menu.h"
#include "ui/ui.h"
#include "vr/icons.h"
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>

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

namespace {

const float kW = 800.0f;
const float kM = 4.0f;
const float kSide = 178.0f;
const float kTop = 60.0f;

core::Model* model = nullptr;
std::mutex* mlock = nullptr;
ui::Menu* menu = nullptr;
Hooks hooks;
std::atomic<int> presses{0};
Tab tab = Tab::Survival;
bool tabSet = false;
std::string page;
int lastKey = -1000;
double unloadArmed = -100.0;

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

struct RowState {
    bool pressed;
    float hv;
    float av;
};

RowState RowFrame(const char* id, ImVec2 pos, float w, float h, bool enabled) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImGui::SetCursorScreenPos(pos);
    ImGui::PushID(id);
    ImGui::SetNextItemAllowOverlap();
    bool pressed = ImGui::InvisibleButton("r", ImVec2(w, h));
    bool hov = ImGui::IsItemHovered() && enabled;
    bool act = ImGui::IsItemActive() && enabled;
    float hv = Ease(ImGui::GetID("h"), hov ? 1.0f : 0.0f, 18.0f);
    float av = Ease(ImGui::GetID("a"), act ? 1.0f : 0.0f, 30.0f);
    ImGui::PopID();
    ImVec2 b(pos.x + w, pos.y + h);
    dl->AddRectFilled(pos, b, White(0.04f + 0.035f * hv + 0.05f * av), S(7));
    if (av > 0.01f) dl->AddRect(pos, b, Accent(0.55f * av), S(7), S(1.5f));
    if (hv > 0.01f) dl->AddRectFilled(ImVec2(pos.x + S(5), pos.y + S(10)), ImVec2(pos.x + S(8), b.y - S(10)), Accent(hv), S(1.5f));
    return {pressed && enabled, hv, av};
}

void RowText(ImDrawList* dl, ImVec2 pos, float w, float h, const char* label, const char* hint, float dim, float reserve, ImU32 hintCol) {
    float tw = w - S(18) - reserve;
    if (hint && hint[0]) {
        ui::TextFit(dl, T().medium, 14.0f, ImVec2(pos.x + S(14), pos.y + S(9)), tw, White(0.96f * dim), label);
        ui::TextFit(dl, T().regular, 11.5f, ImVec2(pos.x + S(14), pos.y + S(28)), tw, hintCol, hint);
    } else {
        ImVec2 ts = Measure(T().medium, 14.0f, label);
        ui::TextFit(dl, T().medium, 14.0f, ImVec2(pos.x + S(14), pos.y + (h - ts.y) * 0.5f), tw, White(0.96f * dim), label);
    }
}

void ToggleRow(Feature& f, ImVec2 pos, float w) {
    bool enabled = f.available && !f.building;
    float h = RowHeight(f);
    RowState st = RowFrame(f.id.c_str(), pos, w, h, enabled);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    float dim = enabled ? 1.0f : 0.42f;
    if (f.building) {
        RowText(dl, pos, w, h, f.label.c_str(), f.hint.c_str(), dim, ui::BuildingWidth() + S(12), White(0.48f * dim));
        ui::Building(dl, ImVec2(pos.x + w - S(12), pos.y + h * 0.5f));
        return;
    }
    bool missing = !f.available;
    ImVec2 ss = ui::SwitchSize();
    RowText(dl, pos, w, h, f.label.c_str(), missing ? f.missing.c_str() : f.hint.c_str(), dim, ss.x + S(18),
            missing ? Danger(0.8f) : White(0.48f * dim));
    ImGui::PushID(f.id.c_str());
    float t = Ease(ImGui::GetID("t"), f.on ? 1.0f : 0.0f, 16.0f, f.on ? 1.0f : 0.0f);
    ImGui::PopID();
    ImVec2 sp(pos.x + w - S(12) - ss.x, pos.y + std::floor((h - ss.y) * 0.5f));
    if (missing) Icon(dl, ImVec2(sp.x + ss.x - S(10), sp.y + ss.y * 0.5f), S(15), White(0.3f), ICON_LOCK);
    else ui::Switch(dl, sp, t, dim);
    if (st.pressed) Toggle(f, !f.on);
}

void SliderRow(Feature& f, ImVec2 pos, float w) {
    bool enabled = f.available && !f.building;
    float h = RowHeight(f);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    float dim = enabled ? 1.0f : 0.42f;
    dl->AddRectFilled(pos, ImVec2(pos.x + w, pos.y + h), White(0.04f), S(7));
    ui::Text(dl, T().medium, 14.0f, ImVec2(pos.x + S(14), pos.y + S(10)), White(0.96f * dim), f.label.c_str());
    if (f.building) {
        ui::Building(dl, ImVec2(pos.x + w - S(12), pos.y + S(19)));
        return;
    }
    float mx = model->sliderMax(f);
    char buf[40];
    std::snprintf(buf, sizeof(buf), f.fmt.c_str(), f.value);
    bool moved = std::fabs(f.value - f.def) > 0.001f;
    if (f.available)
        ui::TextRight(dl, T().semibold, 13.5f, ImVec2(pos.x + w - S(14), pos.y + S(11)), moved ? Accent(dim) : White(0.6f * dim), buf);
    else
        ui::TextRight(dl, T().medium, 12.0f, ImVec2(pos.x + w - S(14), pos.y + S(12)), Danger(0.8f), "Not available");

    ImGui::PushID(f.id.c_str());
    float bw = S(42), bh = S(30), by = pos.y + h - S(10) - bh;
    ImVec2 mp(pos.x + S(10), by), pp(pos.x + w - S(10) - bw, by);
    float nv = f.value;
    bool change = false;
    if (Step("m", ICON_MINUS, mp, ImVec2(bw, bh), enabled && f.value > f.min + 1e-4f)) {
        nv = std::round((f.value - f.step) / f.step) * f.step;
        change = true;
    }
    if (Step("p", ICON_PLUS, pp, ImVec2(bw, bh), enabled && f.value < mx - 1e-4f)) {
        nv = std::round((f.value + f.step) / f.step) * f.step;
        change = true;
    }
    float kr = S(7);
    float x0 = mp.x + bw + S(14) + kr, x1 = pp.x - S(14) - kr, ty = by + bh * 0.5f;
    ImGui::SetCursorScreenPos(ImVec2(x0 - kr, by));
    ImGui::InvisibleButton("s", ImVec2(std::max(1.0f, x1 - x0 + kr * 2.0f), bh));
    bool act = ImGui::IsItemActive() && enabled;
    bool hov = ImGui::IsItemHovered() && enabled;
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
    dl->AddRectFilled(ImVec2(x0 - kr, ty - S(2)), ImVec2(x1 + kr, ty + S(2)), White(0.10f * dim), S(2));
    dl->AddRectFilled(ImVec2(x0 - kr, ty - S(2)), ImVec2(kx, ty + S(2)), Accent(dim), S(2));
    float kw = S(4) + S(1) * hv, kh = S(10) + S(2) * hv;
    if (act) dl->AddCircleFilled(ImVec2(kx, ty), S(14), Accent(0.18f));
    dl->AddRectFilled(ImVec2(kx - kw, ty - kh), ImVec2(kx + kw, ty + kh), White(dim), S(2));
    if (change) {
        nv = std::clamp(nv, std::min(f.min, f.def), mx);
        core::SetValue(*model, f, nv);
    }
}

void ActionRow(Feature& f, ImVec2 pos, float w) {
    const Page* pg = FindPage(f.id);
    bool enabled = f.available && !f.building;
    float h = RowHeight(f);
    RowState st = RowFrame(f.id.c_str(), pos, w, h, enabled && pg);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    float dim = enabled ? 1.0f : 0.42f;
    if (f.building) {
        RowText(dl, pos, w, h, f.label.c_str(), f.hint.c_str(), dim, ui::BuildingWidth() + S(12), White(0.48f * dim));
        ui::Building(dl, ImVec2(pos.x + w - S(12), pos.y + h * 0.5f));
        return;
    }
    float bw = S(96), bh = S(34);
    bool missing = !f.available;
    RowText(dl, pos, w, h, f.label.c_str(), missing ? f.missing.c_str() : f.hint.c_str(), dim, bw + S(14),
            missing ? Danger(0.8f) : White(0.48f * dim));
    const char* label = pg ? "Open" : f.actionLabel.c_str();
    Btn style = Listed(hooks.danger, f.id) ? Btn::Danger : Btn::Tint;
    std::string bid = "act_" + f.id;
    bool go = ui::Button(bid.c_str(), label, ImVec2(pos.x + w - S(12) - bw, pos.y + std::floor((h - bh) * 0.5f)), ImVec2(bw, bh), style,
                         pg ? ICON_CHEVRON_RIGHT : nullptr, enabled);
    if (pg && enabled && (go || st.pressed)) {
        page = pg->id;
    } else if (go) {
        Run(f);
    }
}

void Background(ImDrawList* dl, ImVec2 p, ImVec2 q) {
    float r = S(16);
    dl->AddRectFilled(p, q, Bg(0.975f), r);
    dl->AddRectFilled(p, ImVec2(p.x + S(kSide), q.y), White(0.03f), r, ImDrawFlags_RoundCornersLeft);
    dl->AddLine(ImVec2(p.x + S(kSide), p.y + S(1)), ImVec2(p.x + S(kSide), q.y - S(1)), White(0.07f));
    dl->AddRect(p, q, White(0.10f), r, S(1.5f));
    dl->AddRectFilled(ImVec2(p.x + S(24), p.y), ImVec2(q.x - S(24), p.y + S(3)), Accent(), S(1.5f));
}

void Sidebar(ImDrawList* dl, ImVec2 p, ImVec2 q) {
    float w = S(kSide);
    ImVec2 lp(p.x + S(20), p.y + S(20));
    ui::Para(dl, lp, ImVec2(lp.x + S(34), lp.y + S(32)), Accent());
    Icon(dl, ImVec2(lp.x + S(17), lp.y + S(16)), S(18), White(), ICON_WAVES);
    ui::Upper(dl, T().semibold, 14, ImVec2(lp.x + S(44), lp.y), White(0.97f), "Fathom");
    ui::Text(dl, T().regular, 11, ImVec2(lp.x + S(44), lp.y + S(18)), White(0.45f), model->gameName.c_str());

    std::vector<Tab> order = model->tabs;
    if (std::find(order.begin(), order.end(), Tab::Settings) == order.end()) order.push_back(Tab::Settings);
    if (!tabSet || std::find(order.begin(), order.end(), tab) == order.end()) {
        tab = order.front();
        tabSet = true;
    }
    float top = p.y + S(76), th = S(44), gap = S(5);
    int idx = 0;
    for (int i = 0; i < (int)order.size(); ++i)
        if (order[i] == tab) idx = i;
    float fi = Ease(ImGui::GetID("tabsel"), (float)idx, 18.0f, (float)idx);
    float iy = top + fi * (th + gap);
    ui::Para(dl, ImVec2(p.x + S(12), iy), ImVec2(p.x + w - S(12), iy + th), Accent());
    for (int i = 0; i < (int)order.size(); ++i) {
        Tab t = order[i];
        bool sel = i == idx;
        ImVec2 tp(p.x + S(12), top + i * (th + gap));
        ImGui::SetCursorScreenPos(tp);
        ImGui::PushID(i);
        if (ImGui::InvisibleButton("tab", ImVec2(w - S(24), th))) {
            if (tab != t || !page.empty()) {
                tab = t;
                page.clear();
            }
        }
        float hv = Ease(ImGui::GetID("h"), ImGui::IsItemHovered() ? 1.0f : 0.0f, 18.0f);
        float a = Ease(ImGui::GetID("a"), sel ? 1.0f : 0.0f, 18.0f, sel ? 1.0f : 0.0f);
        ImGui::PopID();
        if (hv > 0.01f && a < 0.99f) ui::Para(dl, tp, ImVec2(tp.x + w - S(24), tp.y + th), White(0.05f * hv * (1 - a)));
        ImU32 col = ui::Mix(ImVec4(1, 1, 1, 0.58f + 0.34f * hv), ImVec4(1, 1, 1, 1), a);
        Icon(dl, ImVec2(tp.x + S(26), tp.y + th * 0.5f), S(17), col, TabIcon(t));
        ImFont* font = sel ? T().semibold : T().medium;
        ImVec2 ts = Measure(font, 14.0f, TabName(t));
        ui::Text(dl, font, 14.0f, ImVec2(tp.x + S(48), tp.y + (th - ts.y) * 0.5f), col, TabName(t));
    }

    float by = q.y - S(64);
    bool good = false;
    std::string st = hooks.status ? hooks.status(good) : std::string();
    dl->AddLine(ImVec2(p.x + S(14), by - S(10)), ImVec2(p.x + w - S(14), by - S(10)), White(0.07f));
    if (!st.empty()) {
        ui::Diamond(dl, ImVec2(p.x + S(26), by + S(9)), S(4), good ? Accent() : White(0.35f));
        ui::TextFit(dl, T().medium, 12, ImVec2(p.x + S(38), by + S(1)), w - S(50), White(0.75f), st.c_str());
    }
    if (!hooks.hideHint.empty())
        ui::TextFit(dl, T().regular, 11, ImVec2(p.x + S(20), by + S(27)), w - S(32), White(0.38f), hooks.hideHint.c_str());
}

void TopBar(ImDrawList* dl, ImVec2 a, ImVec2 b) {
    const Page* pg = page.empty() ? nullptr : FindPage(page);
    float x = a.x + S(22);
    float cy = a.y + S(kTop) * 0.5f;
    if (pg) {
        ImVec2 bp(x, cy - S(17));
        ImGui::SetCursorScreenPos(bp);
        bool back = ImGui::InvisibleButton("back", ImVec2(S(40), S(34)));
        float hv = Ease(ImGui::GetID("backh"), ImGui::IsItemHovered() ? 1.0f : 0.0f, 18.0f);
        bool act = ImGui::IsItemActive();
        ui::Para(dl, bp, ImVec2(bp.x + S(40), bp.y + S(34)), act ? Accent(0.3f) : White(0.06f + 0.06f * hv));
        ui::ParaLine(dl, bp, ImVec2(bp.x + S(40), bp.y + S(34)), act ? Accent(0.7f) : White(0.1f));
        Icon(dl, ImVec2(bp.x + S(20), cy), S(18), White(0.92f), VRI_CHEVRON_LEFT);
        if (back) page.clear();
        x += S(52);
    }
    const char* title = pg ? pg->title.c_str() : TabName(tab);
    ImVec2 ts = ui::MeasureUpper(T().semibold, 20, title);
    float ty = cy - ts.y * 0.5f - S(3);
    ui::Upper(dl, T().semibold, 20, ImVec2(x, ty), White(0.98f), title);
    dl->AddRectFilled(ImVec2(x, ty + ts.y + S(5)), ImVec2(x + S(36), ty + ts.y + S(8)), Accent());
    int n = model->activeCount();
    char buf[32];
    std::snprintf(buf, sizeof(buf), "%d active", n);
    ImVec2 ps = Measure(T().medium, 12, buf);
    float pw = ps.x + S(44);
    Pill(dl, ImVec2(b.x - S(22) - pw, cy), ICON_ZAP, buf, n > 0 ? Accent() : White(0.55f), n > 0 ? Accent(0.14f) : White(0.05f));
}

void FeatureList(Tab t, ImVec2 a, ImVec2 b) {
    std::vector<std::pair<std::string, std::vector<Feature*>>> groups;
    for (Feature& f : model->features) {
        if (f.tab != t || Listed(hooks.hidden, f.id) || Listed(hooks.prefs, f.id)) continue;
        auto it = std::find_if(groups.begin(), groups.end(), [&](const auto& g) { return g.first == f.group; });
        if (it == groups.end()) {
            groups.push_back({f.group, {}});
            it = groups.end() - 1;
        }
        it->second.push_back(&f);
    }
    if (groups.empty()) {
        Empty(a, b, ICON_INFO, "Nothing here yet");
        return;
    }
    float y = a.y;
    float gap = S(8), colGap = S(12);
    float colW = std::floor((b.x - a.x - colGap) * 0.5f);
    for (auto& g : groups) {
        if (!g.first.empty()) y += Banner(ImVec2(a.x, y), b.x - a.x, g.first.c_str());
        std::vector<Feature*>& list = g.second;
        size_t n = list.size();
        std::vector<float> hs(n);
        float total = 0.0f;
        for (size_t i = 0; i < n; ++i) {
            hs[i] = RowHeight(*list[i]);
            total += hs[i] + gap;
        }
        size_t split = n;
        float best = 1e9f, run = 0.0f;
        for (size_t k = 0; k <= n; ++k) {
            float worst = std::max(run, total - run);
            if (worst < best) {
                best = worst;
                split = k;
            }
            if (k < n) run += hs[k] + gap;
        }
        float y0 = y, y1 = y;
        for (size_t i = 0; i < n; ++i) {
            bool left = i < split;
            float& cy = left ? y0 : y1;
            FeatureRow(*list[i], ImVec2(left ? a.x : a.x + colW + colGap, cy), colW);
            cy += hs[i] + gap;
        }
        y = std::max(y0, y1) + S(6);
    }
}

void SettingsPage(ImVec2 a, ImVec2 b) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    float colGap = S(12);
    float colW = std::floor((b.x - a.x - colGap) * 0.5f);
    float y = a.y;
    std::vector<Feature*> prefs;
    for (const std::string& id : hooks.prefs)
        if (Feature* f = model->find(id)) prefs.push_back(f);
    if (!prefs.empty()) {
        float h = S(40) + S(6);
        for (Feature* f : prefs) h += RowHeight(*f) + S(6);
        float ry = Card(ImVec2(a.x, y), colW, h, "VR panel");
        for (Feature* f : prefs) {
            FeatureRow(*f, ImVec2(a.x + S(8), ry), colW - S(16));
            ry += RowHeight(*f) + S(6);
        }
        y += h + S(12);
    }
    {
        float h = S(40) + S(40) * 2 + S(10);
        float ry = Card(ImVec2(a.x, y), colW, h, "Fathom");
        float bw = colW - S(32);
        if (ui::Button("alloff", "Turn everything off", ImVec2(a.x + S(16), ry), ImVec2(bw, S(34)), Btn::Ghost, ICON_X)) {
            core::DisableAll(*model);
            Notify("Everything switched off", ICON_X);
        }
        ry += S(40);
        double now = Seconds();
        bool armed = now - unloadArmed < 3.0;
        if (ui::Button("unload", armed ? "Press again to unload" : "Unload Fathom", ImVec2(a.x + S(16), ry), ImVec2(bw, S(34)), Btn::Danger,
                       VRI_LOG_OUT)) {
            if (armed) {
                unloadArmed = -100.0;
                model->requestUnload = true;
                Notify("Unloading Fathom", VRI_LOG_OUT);
            } else {
                unloadArmed = now;
            }
        }
    }
    if (!hooks.controls.empty()) {
        float x = a.x + colW + colGap;
        float row = S(31);
        float h = S(40) + row * hooks.controls.size() + S(8);
        float ry = Card(ImVec2(x, a.y), colW, h, "Controls");
        float half = std::floor((colW - S(32)) * 0.46f);
        for (const auto& c : hooks.controls) {
            ui::TextFit(dl, T().semibold, 12.0f, ImVec2(x + S(16), ry + S(6)), half - S(6), White(0.92f), c.first.c_str());
            ui::TextFit(dl, T().regular, 12.0f, ImVec2(x + S(16) + half, ry + S(6)), colW - S(32) - half, White(0.55f), c.second.c_str());
            ry += row;
        }
    }
}

void Content(ImVec2 a, ImVec2 b) {
    int key = (int)tab;
    if (!page.empty()) {
        key = 1000;
        for (size_t i = 0; i < hooks.pages.size(); ++i)
            if (hooks.pages[i].id == page) key = 1000 + (int)i;
    }
    if (key != lastKey) {
        lastKey = key;
        ui::SetAnim(ImGui::GetID("fade"), 0.0f);
    }
    float fade = Ease(ImGui::GetID("fade"), 1.0f, 13.0f);
    a.y += std::floor((1.0f - fade) * S(10));
    ImGui::PushStyleVar(ImGuiStyleVar_Alpha, ImGui::GetStyle().Alpha * fade);
    if (!page.empty()) {
        const Page* pg = FindPage(page);
        if (pg && pg->draw) pg->draw(a, b);
        else page.clear();
    } else if (tab == Tab::Settings) {
        SettingsPage(a, b);
    } else {
        FeatureList(tab, a, b);
    }
    ImGui::PopStyleVar();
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
    Reset();
}

void Reset() {
    page.clear();
    tabSet = false;
    lastKey = -1000;
    unloadArmed = -100.0;
    repeatId = 0;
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
    dl->AddRectFilled(pos, ImVec2(pos.x + w, pos.y + h), White(0.035f), S(8));
    dl->AddRectFilled(ImVec2(pos.x + S(12), pos.y), ImVec2(pos.x + w - S(12), pos.y + S(2)), White(0.09f));
    if (!title) return pos.y + S(10);
    ui::Title(dl, ImVec2(pos.x + S(16), pos.y + S(14)), title);
    return pos.y + S(40);
}

float Banner(ImVec2 pos, float w, const char* text) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    float h = S(34);
    dl->AddRectFilled(pos, ImVec2(pos.x + w, pos.y + h), Accent(0.11f), S(7));
    dl->AddRectFilled(ImVec2(pos.x + S(5), pos.y + S(8)), ImVec2(pos.x + S(8), pos.y + h - S(8)), Accent(), S(1.5f));
    Icon(dl, ImVec2(pos.x + S(26), pos.y + h * 0.5f), S(15), Accent(), ICON_TRIANGLE_ALERT);
    ImVec2 ts = Measure(T().medium, 12.5f, text);
    ui::TextFit(dl, T().medium, 12.5f, ImVec2(pos.x + S(42), pos.y + (h - ts.y) * 0.5f), w - S(54), Accent(), text);
    return h + S(10);
}

float RowHeight(const Feature& f) {
    if (f.kind == Kind::Slider) return S(f.building ? 50.0f : 74.0f);
    bool two = !f.hint.empty() || (!f.available && !f.building);
    return two ? S(52) : S(42);
}

void FeatureRow(Feature& f, ImVec2 pos, float w) {
    switch (f.kind) {
    case Kind::Toggle: ToggleRow(f, pos, w); break;
    case Kind::Slider: SliderRow(f, pos, w); break;
    default: ActionRow(f, pos, w); break;
    }
}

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
    Sidebar(dl, p, q);
    ImVec2 ca(p.x + S(kSide), p.y), cb(q.x, q.y);
    TopBar(dl, ca, ImVec2(cb.x, ca.y + S(kTop)));
    Content(ImVec2(ca.x + S(18), ca.y + S(kTop) + S(6)), ImVec2(cb.x - S(18), cb.y - S(14)));
    ImGui::End();
    ImGui::PopStyleVar();
    Cursor();
    if (ImGui::IsMouseClicked(0) && ImGui::IsAnyItemActive()) presses.fetch_add(1);
}

}
