#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace world3d {

struct Label {
    float u = 0, v = 0, depth = 0, scale = 1;
    uint32_t rgba = 0xFFFFFFFFu;
    std::string text;
};

struct Dot {
    float x = 0, y = 0;
    uint32_t rgba = 0xFFFFFFFFu;
    int kind = 0;
};

bool Marks(std::vector<Label>& labels, std::vector<Dot>& dots);

}
