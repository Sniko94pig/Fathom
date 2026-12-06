#include "ingame/roompage.h"
#include "ui/icons.h"
#include "ui/ui.h"
#include "vr/panel_ui.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace roompage {

namespace {

using namespace ui;

const char* const kRows[] = {"1234567890", "QWERTYUIOP", "ASDFGHJKL", "ZXCVBNM"};

bool Allowed(char ch) { return (ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9'); }

std::string Keep(const std::string& raw) {
    std::string out;
    for (char ch : Clean(raw))
        if (Allowed(ch) && out.size() < kMaxCode) out += ch;
    return out;
}

bool Key(const char* id, const char* label, const char* icon, ImVec2 pos, ImVec2 size, bool enabled) {
    ImGui::SetCursorScreenPos(pos);
    ImGui::PushID(id);
    bool pressed = ImGui::InvisibleButton("k", size) && enabled;
    bool hov = ImGui::IsItemHovered() && enabled;
    bool held = ImGui::IsItemActive() && enabled;
    float h = Ease(ImGui::GetID("h"), hov ? 1.0f : 0.0f, 18.0f);
    ImGui::PopID();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    float dim = enabled ? 1.0f : 0.35f;
    ImVec2 b(pos.x + size.x, pos.y + size.y);
    ImVec2 c((pos.x + b.x) * 0.5f, (pos.y + b.y) * 0.5f);
    Para(dl, pos, b, White((0.065f + 0.075f * h) * dim * (held ? 0.75f : 1.0f)));
    ParaLine(dl, pos, b, White(0.11f * dim));
    ImU32 fg = White(0.95f * dim);
    if (icon) {
        Icon(dl, c, S(18), fg, icon);
    } else {
        ImVec2 ts = Measure(T().semibold, 22, label);
        Text(dl, T().semibold, 22, ImVec2(std::floor(c.x - ts.x * 0.5f), std::floor(c.y - ts.y * 0.5f)), fg, label);
    }
    return pressed;
}

void Status(ImDrawList* dl, ImVec2 pos, float w, const View& v) {
    std::string text;
    ImU32 col = White(0.55f);
    const char* icon = ICON_GLOBE;
    if (!v.joining.empty()) {
        text = "Joining room " + v.joining;
        col = Accent();
        icon = ICON_REFRESH_CW;
    } else if (v.inRoom) {
        text = v.room.empty() ? std::string("In a room") : "In room " + v.room;
        col = Good();
        icon = ICON_CIRCLE_CHECK;
    } else if (!v.blocked.empty()) {
        text = v.blocked;
        icon = ICON_INFO;
    } else {
        text = "Not in a room";
    }
    float h = S(24);
    Icon(dl, ImVec2(pos.x + S(10), pos.y + h * 0.5f), S(14), col, icon);
    ImVec2 ts = Measure(T().medium, 13, text.c_str());
    TextFit(dl, T().medium, 13, ImVec2(pos.x + S(26), pos.y + std::floor((h - ts.y) * 0.5f)), w - S(30), col, text.c_str());
}

void CodeBox(ImDrawList* dl, ImVec2 a, ImVec2 b, const std::string& code) {
    float dx = S(10);
    vrui::Slab(dl, a, b, White(0.06f), dx);
    vrui::SlabLine(dl, a, b, code.empty() ? White(0.14f) : Accent(0.7f), dx, S(1.5f));
    float cy = (a.y + b.y) * 0.5f;
    char count[16];
    snprintf(count, sizeof count, "%d / %d", (int)code.size(), (int)kMaxCode);
    ImVec2 cs = Measure(T().medium, 12, count);
    Text(dl, T().medium, 12, ImVec2(b.x - dx - S(14) - cs.x, cy - cs.y * 0.5f), White(0.45f), count);
    float x = a.x + dx + S(18);
    if (code.empty()) {
        ImVec2 ts = Measure(T().medium, 17, "Type a room code");
        Text(dl, T().medium, 17, ImVec2(x, cy - ts.y * 0.5f), White(0.38f), "Type a room code");
        return;
    }
    ImFont* f = T().mono ? T().mono : T().semibold;
    ImVec2 ts = Measure(f, 30, code.c_str());
    Text(dl, f, 30, ImVec2(x, cy - ts.y * 0.5f), White(), code.c_str());
}

}

std::string Clean(const std::string& raw) {
    std::string out;
    out.reserve(raw.size());
    for (char ch : raw) {
        if (ch == ' ' || ch == '\t' || ch == '\r' || ch == '\n') continue;
        if (ch >= 'a' && ch <= 'z') ch = (char)(ch - 'a' + 'A');
        out += ch;
    }
    return out;
}

bool Valid(const std::string& code) {
    if (code.empty() || code.size() > kMaxCode) return false;
    for (char ch : code)
        if (!Allowed(ch)) return false;
    return true;
}

void Draw(ImVec2 a, ImVec2 b, const View& v) {
    core::Model* m = vrui::Model();
    core::Feature* join = m ? m->find("join_room") : nullptr;
    core::Feature* autoJoin = m ? m->find("auto_join") : nullptr;
    ImDrawList* dl = ImGui::GetWindowDrawList();
    float x = a.x, y = a.y, w = b.x - a.x;
    if (join && join->inputs.empty()) join->inputs = {""};
    std::string code = join ? Keep(join->inputs[0]) : std::string();
    if (join && join->inputs[0] != code) join->inputs[0] = code;
    float boxH = S(62);
    CodeBox(dl, ImVec2(x, y), ImVec2(b.x, y + boxH), code);
    y += boxH + S(6);
    Status(dl, ImVec2(x, y), w, v);
    y += S(24) + S(10);
    bool usable = join && join->available && !join->building;
    float gap = S(6);
    float keyW = std::floor((w - gap * 9) / 10), keyH = S(48);
    bool room = code.size() < kMaxCode;
    for (int r = 0; r < 4; ++r) {
        const char* keys = kRows[r];
        int n = (int)strlen(keys);
        float off = r >= 2 ? std::floor((keyW + gap) * 0.5f) : 0.0f;
        float ky = y + r * (keyH + gap);
        for (int i = 0; i < n; ++i) {
            char label[2] = {keys[i], 0};
            char id[8];
            snprintf(id, sizeof id, "rk_%c", keys[i]);
            if (Key(id, label, nullptr, ImVec2(x + off + i * (keyW + gap), ky), ImVec2(keyW, keyH), usable && room) && join) join->inputs[0] = code + keys[i];
        }
        if (r != 3) continue;
        float dx0 = x + off + n * (keyW + gap);
        if (Key("rk_del", "", ICON_ARROW_LEFT, ImVec2(dx0, ky), ImVec2(b.x - dx0, keyH), usable && !code.empty()) && join)
            join->inputs[0] = code.substr(0, code.size() - 1);
    }
    y += keyH * 4 + gap * 3 + S(12);
    float bh = S(46), clearW = std::floor((w - S(8)) / 3);
    if (Button("rk_clear", "Clear", ImVec2(x, y), ImVec2(clearW, bh), Btn::Ghost, ICON_X, usable && !code.empty()) && join) join->inputs[0].clear();
    if (Button("rk_join", "Join", ImVec2(x + clearW + S(8), y), ImVec2(b.x - x - clearW - S(8), bh), Btn::Primary, ICON_GLOBE, usable && !code.empty()) &&
        join)
        vrui::Run(*join);
    y += bh + S(12);
    if (!autoJoin) return;
    vrui::FeatureRow(*autoJoin, ImVec2(x, y), w);
    y += vrui::RowHeight(*autoJoin) + S(8);
    if (!autoJoin->on || autoJoin->building || !autoJoin->available) return;
    std::string note = v.saved.empty() ? std::string("Press Join once to pick the room for Auto join") : "Joins room " + v.saved + " when the game starts";
    TextFit(dl, T().medium, 12, ImVec2(x + S(12), y + S(2)), w - S(24), White(0.5f), note.c_str());
}

}
