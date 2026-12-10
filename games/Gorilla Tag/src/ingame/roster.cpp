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

int reportFor = -1;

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

float ToolWidth(const char* icon, const char* label) {
    float w = S(22);
    if (icon) w += S(16);
    if (label) w += ui::MeasureUpper(T().semibold, 11, label).x + (icon ? S(6) : 0.0f);
    return w;
}

bool Tool(const char* id, ImVec2 a, ImVec2 b, const char* icon, const char* label, ImU32 fg, ImU32 bg, bool enabled) {
    ImGui::SetCursorScreenPos(a);
    ImGui::PushID(id);
    bool pressed = ImGui::InvisibleButton("t", ImVec2(std::max(1.0f, b.x - a.x), std::max(1.0f, b.y - a.y))) && enabled;
    bool hov = ImGui::IsItemHovered() && enabled;
    bool held = ImGui::IsItemActive() && enabled;
    float h = ui::Ease(ImGui::GetID("h"), hov ? 1.0f : 0.0f, 18.0f);
    ImGui::PopID();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    float dim = enabled ? 1.0f : 0.35f;
    ImVec4 base = ImGui::ColorConvertU32ToFloat4(bg);
    base.w = std::min(1.0f, base.w * dim + 0.08f * h) * (held ? 0.75f : 1.0f);
    ui::Para(dl, a, b, ImGui::ColorConvertFloat4ToU32(base));
    ui::ParaLine(dl, a, b, White((0.1f + 0.12f * h) * dim));
    ImVec4 f = ImGui::ColorConvertU32ToFloat4(fg);
    f.w *= dim;
    ImU32 col = ImGui::ColorConvertFloat4ToU32(f);
    float cy = std::floor((a.y + b.y) * 0.5f);
    float w = ToolWidth(icon, label) - S(22);
    float x = std::floor((a.x + b.x) * 0.5f - w * 0.5f);
    if (icon) {
        Icon(dl, ImVec2(x + S(8), cy), S(14), col, icon);
        x += S(16) + S(6);
    }
    if (label) {
        ImVec2 ts = ui::MeasureUpper(T().semibold, 11, label);
        ui::Upper(dl, T().semibold, 11, ImVec2(x, std::floor(cy - ts.y * 0.5f)), col, label);
    }
    return pressed;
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

float Reasons(float left, float right, float cy, float bh, const Row& r, Press& out) {
    const char* full[] = {"Hate speech", "Cheating", "Toxic"};
    const char* brief[] = {"Hate", "Cheat", "Toxic"};
    float gap = S(6);
    float cw = ToolWidth(ICON_X, nullptr);
    float need = cw;
    for (const char* l : full) need += ToolWidth(nullptr, l) + gap;
    const char* const* labels = right - need >= left ? full : brief;
    float x = right - cw;
    if (Tool("cancel", ImVec2(x, cy - bh * 0.5f), ImVec2(right, cy + bh * 0.5f), ICON_X, nullptr, White(0.8f), White(0.07f), true))
        reportFor = -1;
    for (int k = 2; k >= 0; --k) {
        float w = ToolWidth(nullptr, labels[k]);
        x -= gap + w;
        char id[8] = {'r', (char)('0' + k), 0};
        if (Tool(id, ImVec2(x, cy - bh * 0.5f), ImVec2(x + w, cy + bh * 0.5f), nullptr, labels[k], r.sent[k] ? White(0.5f) : kRed,
                 r.sent[k] ? White(0.05f) : IM_COL32(240, 69, 77, 34), !r.sent[k])) {
            out.ask = Ask::Report;
            out.actor = r.actor;
            out.reason = k;
            reportFor = -1;
        }
    }
    return x - S(8);
}

void Line(ImDrawList* dl, ImVec2 ra, ImVec2 rb, const Row& r, const View& v, Press& out) {
    float dx = S(9);
    float cy = std::floor((ra.y + rb.y) * 0.5f);
    vrui::Slab(dl, ra, rb, r.local ? Accent(0.16f) : White(0.05f), dx);
    vrui::SlabLine(dl, ra, rb, r.local ? Accent(0.55f) : White(0.08f), dx, S(1.5f));
    ImU32 mark = v.gamemode ? (v.tagGame && r.tagged ? kRed : kGreen) : r.color;
    ImVec2 m[4] = {ImVec2(ra.x + dx, ra.y), ImVec2(ra.x + dx + S(7), ra.y), ImVec2(ra.x + S(7), rb.y), ImVec2(ra.x, rb.y)};
    dl->AddConvexPolyFilled(m, 4, mark);

    float nx = ra.x + S(26);
    float right = rb.x - S(14);
    bool tools = !r.local && r.actor >= 0;
    bool picking = tools && reportFor == r.actor;
    float bh = std::min(rb.y - ra.y - S(10), S(32));
    ImGui::PushID(r.actor);
    if (picking) {
        right = Reasons(nx + S(90), right, cy, bh, r, out);
    } else if (tools) {
        float bw = ToolWidth(ICON_TRIANGLE_ALERT, nullptr);
        if (Tool("report", ImVec2(right - bw, cy - bh * 0.5f), ImVec2(right, cy + bh * 0.5f), ICON_TRIANGLE_ALERT, nullptr,
                 r.reported ? kRed : White(0.8f), r.reported ? IM_COL32(240, 69, 77, 34) : White(0.07f), r.canReport))
            reportFor = r.actor;
        right -= bw + S(6);
        if (v.canMute) {
            if (Tool("mute", ImVec2(right - bw, cy - bh * 0.5f), ImVec2(right, cy + bh * 0.5f), r.muted ? VRI_VOLUME_X : VRI_VOLUME_2, nullptr,
                     r.muted ? White() : White(0.8f), r.muted ? White(0.16f) : White(0.07f), true)) {
                out.ask = r.muted ? Ask::Unmute : Ask::Mute;
                out.actor = r.actor;
            }
            right -= bw + S(6);
        }
        right -= S(4);
    }
    ImGui::PopID();

    if (!picking) {
        if (r.master) right -= Badge(dl, right, cy, VRI_CROWN, "Master", Accent(), Accent(0.16f));
        if (r.talking) right -= Badge(dl, right, cy, VRI_MIC, "Talking", kGreen, IM_COL32(77, 219, 115, 40));
        if (r.muted && !(tools && v.canMute)) right -= Badge(dl, right, cy, VRI_MIC_OFF, "Muted", White(0.85f), White(0.09f));
        if (v.tagGame) {
            if (r.tagged) right -= Badge(dl, right, cy, VRI_TAG, "Tagged", White(), v.gamemode ? kRed : White(0.18f));
            else
                right -= Badge(dl, right, cy, nullptr, "Not tagged", v.gamemode ? kGreen : White(0.7f),
                               v.gamemode ? IM_COL32(77, 219, 115, 36) : White(0.07f));
        }
        if (r.local) right -= Badge(dl, right, cy, nullptr, "You", White(), Accent());
    }

    std::string name = r.name.empty() ? std::string("Gorilla") : r.name;
    ImVec2 ns = Measure(T().semibold, 16, name.c_str());
    float space = right - nx - S(8);
    float nameW = std::min(ns.x, std::max(S(70), picking ? space : space * 0.62f));
    ui::TextFit(dl, T().semibold, 16, ImVec2(nx, std::floor(cy - ns.y * 0.5f)), nameW, White(), name.c_str());
    float ux = nx + nameW + S(12);
    if (picking || r.user.empty() || right - ux <= S(40)) return;
    ImFont* mono = T().mono ? T().mono : T().regular;
    ImVec2 us = Measure(mono, 11.5f, r.user.c_str());
    ui::TextFit(dl, mono, 11.5f, ImVec2(ux, std::floor(cy - us.y * 0.5f)), right - ux - S(8), White(0.42f), r.user.c_str());
}

}

Press Draw(ImVec2 a, ImVec2 b, const View& v, const char* warning) {
    Press out;
    ImDrawList* dl = ImGui::GetWindowDrawList();
    float x = a.x, y = a.y, w = b.x - a.x;
    if (warning) y += vrui::Banner(ImVec2(x, y), w, warning);
    if (!v.inRoom) {
        reportFor = -1;
        vrui::Empty(ImVec2(x, y), b, ICON_USERS, "Join a room to see the players");
        return out;
    }
    bool others = false, still = false;
    for (const Row& r : v.rows) {
        if (r.local) continue;
        others = true;
        if (r.actor == reportFor) still = true;
    }
    if (!still) reportFor = -1;
    float headH = S(28);
    if (v.canMute && others) {
        const char* label = v.allMuted ? "Unmute all" : "Mute all";
        const char* icon = v.allMuted ? VRI_VOLUME_2 : VRI_VOLUME_X;
        float bw = ToolWidth(icon, label), bh = S(30);
        ImVec2 ba(b.x - bw, y - S(4)), bb(b.x, y - S(4) + bh);
        if (Tool("mute_all", ba, bb, icon, label, v.allMuted ? White() : White(0.85f), v.allMuted ? White(0.16f) : White(0.07f), true))
            out.ask = v.allMuted ? Ask::UnmuteAll : Ask::MuteAll;
        headH = S(34);
    }
    Header(dl, ImVec2(x + S(4), y), v);
    y += headH;
    float gap = S(6);
    float n = (float)std::max<size_t>(v.rows.size(), 1);
    float rowH = std::clamp((b.y - y + gap) / n - gap, S(36), S(48));
    for (const Row& r : v.rows) {
        if (y + rowH > b.y + S(2)) break;
        Line(dl, ImVec2(x, y), ImVec2(x + w, y + rowH), r, v, out);
        y += rowH + gap;
    }
    return out;
}

}
