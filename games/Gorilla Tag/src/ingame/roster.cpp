#include "ingame/roster.h"
#include "ui/icons.h"
#include "ui/ui.h"
#include "vr/icons.h"
#include "vr/panel_ui.h"
#include <algorithm>
#include <cmath>

namespace roster {

namespace {

using ui::Accent;
using ui::Icon;
using ui::Measure;
using ui::S;
using ui::T;
using ui::White;

const ImU32 kRed = IM_COL32(240, 69, 77, 255);
const ImU32 kGreen = IM_COL32(77, 219, 115, 255);

float Badge(ImDrawList* dl, float right, float cy, const char* icon, const char* text, ImU32 fg, ImU32 bg) {
    ImVec2 ts = ui::MeasureUpper(T().semibold, 11, text);
    float iw = icon ? S(17) : 0.0f;
    float h = S(24), w = ts.x + S(22) + iw;
    ImVec2 a(right - w, cy - h * 0.5f);
    ui::Para(dl, a, ImVec2(right, cy + h * 0.5f), bg);
    float x = a.x + S(11);
    if (icon) {
        Icon(dl, ImVec2(x + S(6), cy), S(12), fg, icon);
        x += iw;
    }
    ui::Upper(dl, T().semibold, 11, ImVec2(x, std::floor(cy - ts.y * 0.5f)), fg, text);
    return w + S(5);
}

void Header(ImDrawList* dl, ImVec2 p, const View& v) {
    size_t n = v.rows.size();
    std::string count = std::to_string(n) + (n == 1 ? " player" : " players");
    ImVec2 cs = ui::MeasureUpper(T().semibold, 14, count.c_str());
    ui::Upper(dl, T().semibold, 14, p, Accent(), count.c_str());
    if (v.mode.empty()) return;
    float x = p.x + cs.x + S(14);
    ui::Diamond(dl, ImVec2(x, p.y + cs.y * 0.5f), S(4), White(0.35f));
    ui::Upper(dl, T().semibold, 14, ImVec2(x + S(12), p.y), White(0.6f), v.mode.c_str());
}

void Line(ImDrawList* dl, ImVec2 ra, ImVec2 rb, const Row& r, const View& v) {
    float dx = S(9);
    float cy = std::floor((ra.y + rb.y) * 0.5f);
    vrui::Slab(dl, ra, rb, r.local ? Accent(0.16f) : White(0.05f), dx);
    vrui::SlabLine(dl, ra, rb, r.local ? Accent(0.55f) : White(0.08f), dx, S(1.5f));
    ImU32 mark = v.gamemode ? (v.tagGame && r.tagged ? kRed : kGreen) : r.color;
    ImVec2 m[4] = {ImVec2(ra.x + dx, ra.y), ImVec2(ra.x + dx + S(7), ra.y), ImVec2(ra.x + S(7), rb.y), ImVec2(ra.x, rb.y)};
    dl->AddConvexPolyFilled(m, 4, mark);

    float right = rb.x - S(14);
    if (r.master) right -= Badge(dl, right, cy, VRI_CROWN, "Master", Accent(), Accent(0.16f));
    if (r.talking) right -= Badge(dl, right, cy, VRI_MIC, "Talking", kGreen, IM_COL32(77, 219, 115, 40));
    if (r.muted) right -= Badge(dl, right, cy, VRI_MIC_OFF, "Muted", White(0.85f), White(0.09f));
    if (v.tagGame) {
        if (r.tagged) right -= Badge(dl, right, cy, VRI_TAG, "Tagged", White(), v.gamemode ? kRed : White(0.18f));
        else right -= Badge(dl, right, cy, nullptr, "Not tagged", v.gamemode ? kGreen : White(0.7f), v.gamemode ? IM_COL32(77, 219, 115, 36) : White(0.07f));
    }
    if (r.local) right -= Badge(dl, right, cy, nullptr, "You", White(), Accent());

    float nx = ra.x + S(26);
    std::string name = r.name.empty() ? std::string("Gorilla") : r.name;
    ImVec2 ns = Measure(T().semibold, 16, name.c_str());
    float space = right - nx - S(8);
    float nameW = std::min(ns.x, std::max(S(70), space * 0.62f));
    ui::TextFit(dl, T().semibold, 16, ImVec2(nx, std::floor(cy - ns.y * 0.5f)), nameW, White(), name.c_str());
    float ux = nx + nameW + S(12);
    if (r.user.empty() || right - ux <= S(40)) return;
    ImFont* mono = T().mono ? T().mono : T().regular;
    ImVec2 us = Measure(mono, 11.5f, r.user.c_str());
    ui::TextFit(dl, mono, 11.5f, ImVec2(ux, std::floor(cy - us.y * 0.5f)), right - ux - S(8), White(0.42f), r.user.c_str());
}

}

void Draw(ImVec2 a, ImVec2 b, const View& v, const char* warning) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    float x = a.x, y = a.y, w = b.x - a.x;
    if (warning) y += vrui::Banner(ImVec2(x, y), w, warning);
    if (!v.inRoom) {
        vrui::Empty(ImVec2(x, y), b, ICON_USERS, "Join a room to see the players");
        return;
    }
    Header(dl, ImVec2(x + S(4), y), v);
    y += S(28);
    float gap = S(6);
    float n = (float)std::max<size_t>(v.rows.size(), 1);
    float rowH = std::clamp((b.y - y + gap) / n - gap, S(36), S(48));
    for (const Row& r : v.rows) {
        if (y + rowH > b.y + S(2)) break;
        Line(dl, ImVec2(x, y), ImVec2(x + w, y + rowH), r, v);
        y += rowH + gap;
    }
}

}
