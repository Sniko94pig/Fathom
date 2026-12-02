#include "ingame/esp.h"
#include "imgui.h"
#include "ui/ui.h"
#include <algorithm>
#include <cmath>
#include <mutex>

namespace esp {

namespace {

std::mutex lock;
Panel current;

ImU32 LevelColor(int level, float a) {
    if (level >= 2) return ui::Danger(a);
    if (level == 1) return IM_COL32(255, 176, 96, (int)(255 * a));
    return ui::White(a);
}

}

void Publish(Panel&& p) {
    std::lock_guard<std::mutex> g(lock);
    current = std::move(p);
}

void Clear() {
    std::lock_guard<std::mutex> g(lock);
    current = Panel{};
}

void Draw(float scale) {
    std::lock_guard<std::mutex> g(lock);
    if (!current.on || current.rows.empty()) return;
    const ui::Theme& t = ui::T();
    if (!t.semibold || !t.regular) return;
    ImDrawList* dl = ImGui::GetBackgroundDrawList();
    ImVec2 screen = ImGui::GetIO().DisplaySize;
    float s = std::clamp(scale, 0.5f, 3.0f);
    float pad = 12 * s, nameSize = 15 * s, placeSize = 13 * s, rowH = 22 * s, titleSize = 11 * s;
    float nameW = 0, placeW = 0;
    for (const Row& r : current.rows) {
        nameW = std::max(nameW, ui::Measure(t.semibold, nameSize, r.name.c_str()).x);
        placeW = std::max(placeW, ui::Measure(t.regular, placeSize, r.place.c_str()).x);
    }
    float w = pad * 2 + nameW + 16 * s + placeW;
    float h = pad * 2 + titleSize + 8 * s + rowH * (float)current.rows.size();
    ImVec2 a(16 * s, 64 * s), b(a.x + w, a.y + h);
    dl->AddRectFilled(a, b, ui::Bg(0.82f), 10 * s);
    dl->AddRect(a, b, ui::White(0.08f), 10 * s, 1.0f);
    ui::Upper(dl, t.semibold, titleSize, ImVec2(a.x + pad, a.y + pad), ui::Accent(), "Animatronics");
    float y = a.y + pad + titleSize + 8 * s;
    for (const Row& r : current.rows) {
        ui::Text(dl, t.semibold, nameSize, ImVec2(a.x + pad, y + (rowH - nameSize) * 0.5f), LevelColor(r.level, 1.0f), r.name.c_str());
        ui::Text(dl, t.regular, placeSize, ImVec2(a.x + pad + nameW + 16 * s, y + (rowH - placeSize) * 0.5f),
                 r.level >= 1 ? LevelColor(r.level, 0.95f) : ui::White(0.75f), r.place.c_str());
        y += rowH;
    }
    if (current.warning.empty()) return;
    float wsz = 18 * s;
    ImVec2 ts = ui::Measure(t.semibold, wsz, current.warning.c_str());
    float pulse = 0.75f + 0.25f * std::sin((float)ImGui::GetTime() * 6.0f);
    ImVec2 wa((screen.x - ts.x) * 0.5f - 18 * s, 18 * s), wb(wa.x + ts.x + 36 * s, wa.y + ts.y + 16 * s);
    dl->AddRectFilled(wa, wb, ui::Danger(0.85f * pulse), 10 * s);
    ui::Text(dl, t.semibold, wsz, ImVec2(wa.x + 18 * s, wa.y + 8 * s), ui::White(), current.warning.c_str());
}

}
