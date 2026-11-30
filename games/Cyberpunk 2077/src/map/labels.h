#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace cpmap {

struct Label {
    std::string text;
    float x = 0, y = 0;
    float size = 14;
    uint32_t color = 0xFFFFFFFFu;
    float minScale = 0;
};

bool CanDraw(const std::string& text);
void DrawLabels(std::vector<uint8_t>& rgba, int w, int h, float x0, float y0, float x1, float y1, const std::vector<Label>& labels,
                float sizeScale);

}
