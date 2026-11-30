#pragma once
#include <atomic>
#include <cstdint>
#include <vector>

namespace cpmap {

struct Tri {
    float x[3];
    float y[3];
    uint32_t color;
    int32_t depth = -1;
};

struct Line {
    float x0, y0, x1, y1;
    uint32_t color;
    float width;
};

struct Scene {
    std::vector<Tri> tris;
    std::vector<float> depthZ;
    std::vector<Line> lines;
    float minX = 0, minY = 0, maxX = 0, maxY = 0;
    float cell = 64.0f;
    int gw = 0, gh = 0;
    std::vector<uint32_t> cellStart;
    std::vector<uint32_t> cellItems;
    uint32_t background = 0xFF201810u;

    void Build(float cellSize);
    bool Empty() const { return tris.empty(); }
};

bool Render(const Scene& s, float x0, float y0, float x1, float y1, int w, int h, std::vector<uint8_t>& out, int ss,
            const std::atomic<bool>* cancel = nullptr);
void Downsample(const std::vector<uint8_t>& src, int w, int h, std::vector<uint8_t>& dst);
uint32_t Rgba(int r, int g, int b, int a = 255);
uint32_t Shade(uint32_t c, float k);
uint32_t Mix(uint32_t a, uint32_t b, float t);

}
