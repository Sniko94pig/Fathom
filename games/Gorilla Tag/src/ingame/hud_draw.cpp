#include "ingame/hud_draw.h"
#include "ingame/hud_tiles.h"
#include "ui/icons.h"
#include "ui/ui.h"
#include "vr/icons.h"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace huddraw {

namespace {

const ImU32 kRed = IM_COL32(240, 69, 77, 255);
const ImU32 kGreen = IM_COL32(77, 219, 115, 255);
const ImU32 kGreenSoft = IM_COL32(77, 219, 115, 36);
const ImU32 kOrange = IM_COL32(250, 158, 64, 255);
const ImU32 kGray = IM_COL32(158, 161, 173, 255);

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

bool Chip(ImDrawList* dl, ImVec2& pos, float right, const char* text, ImU32 fg, ImU32 bg, bool line) {
    const ui::Theme& t = ui::T();
    float size = 21.0f, h = 38.0f, pad = 15.0f;
    ImVec2 ts = ui::MeasureUpper(t.semibold, size, text);
    float w = ts.x + pad * 2.0f;
    if (pos.x + w > right) return false;
    ImVec2 a(pos.x, pos.y - h * 0.5f), b(pos.x + w, pos.y + h * 0.5f);
    ui::Para(dl, a, b, bg);
    if (line) ui::ParaLine(dl, a, b, fg, 2.0f);
    ui::Upper(dl, t.semibold, size, ImVec2(a.x + pad, pos.y - ts.y * 0.5f), fg, text);
    pos.x += w + 8.0f;
    return true;
}

void Sign(ImDrawList* dl, const hud::Tile& tile, float h, ImU32 block, const char* icon, const char* big, float bigSize, const char* small,
          float smallSize, ImU32 mark) {
    const ui::Theme& t = ui::T();
    ImVec2 bs = ui::MeasureUpper(t.semibold, bigSize, big);
    bool two = small && small[0];
    ImVec2 ss = two ? ui::MeasureUpper(t.medium, smallSize, small) : ImVec2(0, 0);
    float bw = h, gap = two ? 44.0f : 0.0f;
    float fit = (float)tile.w() - 8.0f - (bw + 30.0f + gap + ss.x + 44.0f);
    if (bs.x > fit && bs.x > 0.0f) {
        bigSize = std::max(bigSize * 0.6f, std::floor(bigSize * std::max(fit, 1.0f) / bs.x));
        bs = ui::MeasureUpper(t.semibold, bigSize, big);
    }
    float wdt = std::min(bw + 30.0f + bs.x + gap + ss.x + 44.0f, (float)tile.w() - 8.0f);
    float cx = (tile.x0 + tile.x1) * 0.5f, cy = (tile.y0 + tile.y1) * 0.5f;
    ImVec2 a(std::floor(cx - wdt * 0.5f), cy - h * 0.5f), b(std::floor(cx + wdt * 0.5f), cy + h * 0.5f);
    ui::Para(dl, a, b, ui::Bg(0.93f));
    ui::ParaLine(dl, a, b, IM_COL32(255, 255, 255, 30), 2.0f);
    ui::Para(dl, a, ImVec2(a.x + bw, b.y), block);
    ui::Icon(dl, ImVec2(a.x + bw * 0.5f, cy), h * 0.48f, IM_COL32(255, 255, 255, 255), icon);
    float x = a.x + bw + 30.0f;
    float room = b.x - 30.0f - x;
    if (two) room -= gap + ss.x;
    dl->PushClipRect(ImVec2(x, a.y), ImVec2(x + std::max(room, 1.0f), b.y), true);
    ui::Upper(dl, t.semibold, bigSize, ImVec2(x, cy - bs.y * 0.5f), ui::White(), big);
    dl->PopClipRect();
    if (!two) return;
    x += std::min(bs.x, room);
    ui::Diamond(dl, ImVec2(x + gap * 0.5f, cy), 7.0f, mark);
    ui::Upper(dl, t.medium, smallSize, ImVec2(x + gap, cy - ss.y * 0.5f), ui::White(0.8f), small);
}

}

void Box(ImDrawList* dl) {
    const hud::Tile& t = hud::kBox;
    float m = 14.0f, len = 74.0f, th = 13.0f;
    ImVec2 a((float)t.x0 + m, (float)t.y0 + m), b((float)t.x1 - m, (float)t.y1 - m);
    ImU32 col = IM_COL32(255, 255, 255, 255);
    dl->AddRectFilled(a, b, IM_COL32(255, 255, 255, 14));
    dl->AddRect(a, b, IM_COL32(255, 255, 255, 80), 0.0f, 3.0f);
    dl->AddRectFilled(a, ImVec2(a.x + len, a.y + th), col);
    dl->AddRectFilled(a, ImVec2(a.x + th, a.y + len), col);
    dl->AddRectFilled(ImVec2(b.x - len, a.y), ImVec2(b.x, a.y + th), col);
    dl->AddRectFilled(ImVec2(b.x - th, a.y), ImVec2(b.x, a.y + len), col);
    dl->AddRectFilled(ImVec2(a.x, b.y - th), ImVec2(a.x + len, b.y), col);
    dl->AddRectFilled(ImVec2(a.x, b.y - len), ImVec2(a.x + th, b.y), col);
    dl->AddRectFilled(ImVec2(b.x - len, b.y - th), b, col);
    dl->AddRectFilled(ImVec2(b.x - th, b.y - len), b, col);
}

void SorSign(ImDrawList* dl, int state, float meters) {
    ImU32 col = kGreen;
    const char* icon = ICON_SHIELD_CHECK;
    char big[48], small[48];
    small[0] = 0;
    switch (state) {
        case SorSafe:
            snprintf(big, sizeof big, "Safe");
            snprintf(small, sizeof small, "%.1f m", meters);
            break;
        case SorNotSafe:
            col = kRed;
            icon = ICON_TRIANGLE_ALERT;
            snprintf(big, sizeof big, "Not safe");
            snprintf(small, sizeof small, "%.1f m", meters);
            break;
        case SorIt:
            col = kOrange;
            icon = VRI_TAG;
            snprintf(big, sizeof big, "You're it");
            break;
        case SorNoTaggers:
            snprintf(big, sizeof big, "Safe");
            snprintf(small, sizeof small, "No taggers");
            break;
        default:
            col = kGray;
            icon = ICON_GLOBE;
            snprintf(big, sizeof big, "No room");
            break;
    }
    Sign(dl, hud::kSor, 112.0f, col, icon, big, 62.0f, small, 46.0f, col);
}

void ModeSign(ImDrawList* dl, const std::string& mode, int players, bool inRoom) {
    std::string sub;
    if (inRoom) sub = std::to_string(players) + (players == 1 ? " player" : " players");
    Sign(dl, hud::kMode, 100.0f, ui::Accent(), ICON_GAMEPAD_2, mode.c_str(), 52.0f, sub.c_str(), 40.0f, ui::Accent());
}

void Ring(ImDrawList* dl) {
    const hud::Tile& t = hud::kRing;
    ImVec2 c((t.x0 + t.x1) * 0.5f, (t.y0 + t.y1) * 0.5f);
    float r = hud::kRingR;
    dl->AddCircleFilled(c, r, IM_COL32(255, 255, 255, 46), 128);
    dl->AddCircle(c, r - 10.0f, IM_COL32(255, 255, 255, 255), 128, 20.0f);
}

void Card(ImDrawList* dl, int slot, const CardInfo& c) {
    const ui::Theme& t = ui::T();
    hud::Tile tile = hud::CardTile(slot);
    ImVec2 a((float)tile.x0 + 8, (float)tile.y0 + 8), b((float)tile.x1 - 8, (float)tile.y1 - 8);
    float dx = 18.0f;
    Slab(dl, a, b, ui::Bg(0.94f), dx);
    SlabLine(dl, a, b, IM_COL32(255, 255, 255, 28), dx, 2.0f);
    ImVec2 stripe[4] = {ImVec2(a.x + dx, a.y), ImVec2(a.x + dx + 14.0f, a.y), ImVec2(a.x + 14.0f, b.y), ImVec2(a.x, b.y)};
    dl->AddConvexPolyFilled(stripe, 4, c.accent);
    float x = a.x + dx + 28.0f, right = b.x - 24.0f;
    ui::TextFit(dl, t.semibold, 50.0f, ImVec2(x, a.y + 14.0f), right - x, ui::White(), c.name.empty() ? "Gorilla" : c.name.c_str());
    ImVec2 chip(x - 4.0f, a.y + 112.0f);
    float cr = b.x - 14.0f;
    if (c.tagGame) {
        if (c.tagged) Chip(dl, chip, cr, "Tagged", ui::White(), kRed, false);
        else Chip(dl, chip, cr, "Not tagged", ui::White(0.7f), ui::White(0.06f), true);
    }
    if (c.master) Chip(dl, chip, cr, "Master", ui::White(), ui::Accent(), false);
    if (c.talking) Chip(dl, chip, cr, "Talking", kGreen, kGreenSoft, true);
    else if (c.muted) Chip(dl, chip, cr, "Muted", ui::White(0.6f), ui::White(0.06f), true);
    char dist[24];
    snprintf(dist, sizeof dist, "%d M", (int)std::lround(c.dist));
    ImVec2 ds = ui::Measure(t.semibold, 32.0f, dist);
    float by = b.y - 30.0f;
    ui::Text(dl, t.semibold, 32.0f, ImVec2(right - ds.x, by - ds.y * 0.5f), ui::White(0.92f), dist);
    std::string id = c.user.empty() ? std::string("No user ID") : "ID " + c.user;
    ImFont* idFont = t.mono ? t.mono : t.regular;
    ImVec2 is = ui::Measure(idFont, 24.0f, id.c_str());
    ui::TextFit(dl, idFont, 24.0f, ImVec2(x - 10.0f, by - is.y * 0.5f), right - ds.x - 24.0f - (x - 10.0f), ui::White(0.5f), id.c_str());
}

}
