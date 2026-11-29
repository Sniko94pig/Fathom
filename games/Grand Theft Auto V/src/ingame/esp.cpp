#include "ingame/esp.h"
#include "ui/ui.h"
#include "imgui.h"
#include <windows.h>
#include <algorithm>
#include <cstdio>
#include <mutex>

namespace esp {

namespace {

std::mutex lock;
std::vector<Box> boxes;
ULONGLONG stamp = 0;

ImU32 Color(int kind, float alpha) {
    switch (kind) {
    case Enemy:
        return ImGui::ColorConvertFloat4ToU32(ImVec4(1.00f, 0.32f, 0.30f, alpha));
    case Police:
        return ImGui::ColorConvertFloat4ToU32(ImVec4(0.36f, 0.62f, 1.00f, alpha));
    case Friend:
        return ImGui::ColorConvertFloat4ToU32(ImVec4(0.36f, 0.90f, 0.48f, alpha));
    default:
        return ImGui::ColorConvertFloat4ToU32(ImVec4(1.00f, 1.00f, 1.00f, alpha));
    }
}

}

void Set(std::vector<Box>&& next) {
    std::lock_guard<std::mutex> g(lock);
    boxes = std::move(next);
    stamp = GetTickCount64();
}

void Clear() {
    std::lock_guard<std::mutex> g(lock);
    boxes.clear();
    stamp = 0;
}

void Draw() {
    std::vector<Box> list;
    {
        std::lock_guard<std::mutex> g(lock);
        if (boxes.empty() || GetTickCount64() - stamp > 300) return;
        list = boxes;
    }
    ImDrawList* dl = ImGui::GetBackgroundDrawList();
    ImVec2 ds = ImGui::GetIO().DisplaySize;
    if (ds.x <= 0 || ds.y <= 0) return;
    ImU32 shade = ImGui::ColorConvertFloat4ToU32(ImVec4(0, 0, 0, 0.55f));
    float thick = std::max(1.0f, ui::S(1.5f));
    for (const Box& b : list) {
        float x = b.cx * ds.x, y0 = b.top * ds.y, y1 = b.bottom * ds.y;
        float h = y1 - y0;
        if (h < 6.0f || h > ds.y * 1.5f) continue;
        float w = h * 0.42f;
        ImVec2 a(x - w * 0.5f, y0), c(x + w * 0.5f, y1);
        ImU32 col = Color(b.kind, 0.92f);
        dl->AddRect(ImVec2(a.x - 1, a.y - 1), ImVec2(c.x + 1, c.y + 1), shade, 0.0f, thick + 1.0f);
        dl->AddRect(a, c, col, 0.0f, thick);
        if (b.health >= 0.0f) {
            float bw = std::max(2.0f, ui::S(3.0f));
            ImVec2 ba(a.x - bw - ui::S(4), a.y), bb(a.x - ui::S(4), c.y);
            dl->AddRectFilled(ImVec2(ba.x - 1, ba.y - 1), ImVec2(bb.x + 1, bb.y + 1), shade);
            float fill = std::clamp(b.health, 0.0f, 1.0f);
            ImU32 hc = ImGui::ColorConvertFloat4ToU32(ImVec4(1.0f - fill * 0.7f, 0.35f + fill * 0.55f, 0.35f, 0.95f));
            dl->AddRectFilled(ImVec2(ba.x, bb.y - (bb.y - ba.y) * fill), bb, hc);
        }
        char buf[24];
        std::snprintf(buf, sizeof(buf), "%.0f m", b.dist);
        ImVec2 ts = ui::Measure(ui::T().semibold, 12, buf);
        ImVec2 tp(x - ts.x * 0.5f, c.y + ui::S(3));
        ui::Text(dl, ui::T().semibold, 12, ImVec2(tp.x + 1, tp.y + 1), shade, buf);
        ui::Text(dl, ui::T().semibold, 12, tp, col, buf);
    }
}

}
