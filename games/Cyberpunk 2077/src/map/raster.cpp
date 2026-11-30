#include "map/raster.h"
#include <algorithm>
#include <cmath>

namespace cpmap {

uint32_t Rgba(int r, int g, int b, int a) {
    auto c = [](int v) { return (uint32_t)std::clamp(v, 0, 255); };
    return c(r) | (c(g) << 8) | (c(b) << 16) | (c(a) << 24);
}

uint32_t Shade(uint32_t c, float k) {
    int r = (int)((c & 0xFF) * k), g = (int)(((c >> 8) & 0xFF) * k), b = (int)(((c >> 16) & 0xFF) * k);
    return Rgba(r, g, b, (int)(c >> 24));
}

uint32_t Mix(uint32_t a, uint32_t b, float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    auto ch = [&](int s) { return (int)(((a >> s) & 0xFF) * (1 - t) + ((b >> s) & 0xFF) * t + 0.5f); };
    return Rgba(ch(0), ch(8), ch(16), ch(24));
}

void Scene::Build(float cellSize) {
    cell = cellSize;
    if (tris.empty()) {
        gw = gh = 0;
        cellStart.clear();
        cellItems.clear();
        return;
    }
    if (maxX <= minX || maxY <= minY) {
        minX = minY = 1e30f;
        maxX = maxY = -1e30f;
        for (const Tri& t : tris)
            for (int k = 0; k < 3; ++k) {
                minX = std::min(minX, t.x[k]);
                maxX = std::max(maxX, t.x[k]);
                minY = std::min(minY, t.y[k]);
                maxY = std::max(maxY, t.y[k]);
            }
    }
    gw = std::max(1, (int)std::ceil((maxX - minX) / cell));
    gh = std::max(1, (int)std::ceil((maxY - minY) / cell));
    std::vector<uint32_t> counts((size_t)gw * gh + 1, 0);
    auto range = [&](const Tri& t, int& cx0, int& cy0, int& cx1, int& cy1) {
        float ax = std::min({t.x[0], t.x[1], t.x[2]}), bx = std::max({t.x[0], t.x[1], t.x[2]});
        float ay = std::min({t.y[0], t.y[1], t.y[2]}), by = std::max({t.y[0], t.y[1], t.y[2]});
        cx0 = std::clamp((int)std::floor((ax - minX) / cell), 0, gw - 1);
        cx1 = std::clamp((int)std::floor((bx - minX) / cell), 0, gw - 1);
        cy0 = std::clamp((int)std::floor((ay - minY) / cell), 0, gh - 1);
        cy1 = std::clamp((int)std::floor((by - minY) / cell), 0, gh - 1);
    };
    for (const Tri& t : tris) {
        int cx0, cy0, cx1, cy1;
        range(t, cx0, cy0, cx1, cy1);
        for (int cy = cy0; cy <= cy1; ++cy)
            for (int cx = cx0; cx <= cx1; ++cx) ++counts[(size_t)cy * gw + cx];
    }
    cellStart.assign((size_t)gw * gh + 1, 0);
    for (size_t i = 0; i < (size_t)gw * gh; ++i) cellStart[i + 1] = cellStart[i] + counts[i];
    cellItems.assign(cellStart.back(), 0);
    std::vector<uint32_t> fill(cellStart.begin(), cellStart.end() - 1);
    for (uint32_t i = 0; i < (uint32_t)tris.size(); ++i) {
        int cx0, cy0, cx1, cy1;
        range(tris[i], cx0, cy0, cx1, cy1);
        for (int cy = cy0; cy <= cy1; ++cy)
            for (int cx = cx0; cx <= cx1; ++cx) cellItems[fill[(size_t)cy * gw + cx]++] = i;
    }
}

namespace {

inline void Put(uint32_t* px, uint32_t c) {
    uint32_t a = c >> 24;
    if (a >= 255) {
        *px = c;
        return;
    }
    if (a == 0) return;
    uint32_t d = *px;
    float t = a / 255.0f;
    auto ch = [&](int s) { return (uint32_t)(((d >> s) & 0xFF) * (1 - t) + ((c >> s) & 0xFF) * t + 0.5f); };
    *px = ch(0) | (ch(8) << 8) | (ch(16) << 16) | 0xFF000000u;
}

void Fill(uint32_t* buf, int W, int H, float ax, float ay, float bx, float by, float cx, float cy, uint32_t color, float* depth = nullptr,
          float za = 0, float zb = 0, float zc = 0) {
    float area = (bx - ax) * (cy - ay) - (by - ay) * (cx - ax);
    if (std::fabs(area) < 1e-9f) return;
    if (area < 0) {
        std::swap(bx, cx);
        std::swap(by, cy);
        std::swap(zb, zc);
        area = -area;
    }
    int x0 = std::max(0, (int)std::floor(std::min({ax, bx, cx})));
    int x1 = std::min(W - 1, (int)std::ceil(std::max({ax, bx, cx})));
    int y0 = std::max(0, (int)std::floor(std::min({ay, by, cy})));
    int y1 = std::min(H - 1, (int)std::ceil(std::max({ay, by, cy})));
    if (x0 > x1 || y0 > y1) return;
    float e0a = by - ay, e0b = ax - bx, e0c = bx * ay - ax * by;
    float e1a = cy - by, e1b = bx - cx, e1c = cx * by - bx * cy;
    float e2a = ay - cy, e2b = cx - ax, e2c = ax * cy - cx * ay;
    float inv = 1.0f / area;
    for (int y = y0; y <= y1; ++y) {
        float py = y + 0.5f;
        float px = x0 + 0.5f;
        float w0 = -(e0a * px + e0b * py + e0c);
        float w1 = -(e1a * px + e1b * py + e1c);
        float w2 = -(e2a * px + e2b * py + e2c);
        uint32_t* row = buf + (size_t)y * W;
        float* drow = depth ? depth + (size_t)y * W : nullptr;
        for (int x = x0; x <= x1; ++x) {
            if (w0 >= 0 && w1 >= 0 && w2 >= 0) {
                if (drow) {
                    float z = (w1 * za + w2 * zb + w0 * zc) * inv;
                    if (z >= drow[x]) {
                        drow[x] = z;
                        Put(row + x, color);
                    }
                } else {
                    Put(row + x, color);
                }
            }
            w0 -= e0a;
            w1 -= e1a;
            w2 -= e2a;
        }
    }
}

}

bool Render(const Scene& s, float x0, float y0, float x1, float y1, int w, int h, std::vector<uint8_t>& out, int ss,
            const std::atomic<bool>* cancel) {
    if (w <= 0 || h <= 0 || x1 <= x0 || y1 <= y0) return false;
    ss = std::clamp(ss, 1, 4);
    int W = w * ss, H = h * ss;
    std::vector<uint32_t> buf((size_t)W * H, s.background);
    std::vector<float> depth;
    if (!s.depthZ.empty()) depth.assign((size_t)W * H, -1e30f);
    float kx = W / (x1 - x0), ky = H / (y1 - y0);
    std::vector<uint32_t> list;
    if (s.gw > 0 && s.gh > 0) {
        int cx0 = std::clamp((int)std::floor((x0 - s.minX) / s.cell), 0, s.gw - 1);
        int cx1 = std::clamp((int)std::floor((x1 - s.minX) / s.cell), 0, s.gw - 1);
        int cy0 = std::clamp((int)std::floor((y0 - s.minY) / s.cell), 0, s.gh - 1);
        int cy1 = std::clamp((int)std::floor((y1 - s.minY) / s.cell), 0, s.gh - 1);
        bool outside = x1 < s.minX || x0 > s.maxX || y1 < s.minY || y0 > s.maxY;
        if (!outside) {
            for (int cy = cy0; cy <= cy1; ++cy)
                for (int cx = cx0; cx <= cx1; ++cx) {
                    size_t c = (size_t)cy * s.gw + cx;
                    list.insert(list.end(), s.cellItems.begin() + s.cellStart[c], s.cellItems.begin() + s.cellStart[c + 1]);
                }
            std::sort(list.begin(), list.end());
            list.erase(std::unique(list.begin(), list.end()), list.end());
        }
    }
    size_t n = 0;
    for (uint32_t i : list) {
        if (cancel && (++n & 4095) == 0 && cancel->load()) return false;
        const Tri& t = s.tris[i];
        if (t.depth >= 0 && !depth.empty() && (size_t)t.depth + 2 < s.depthZ.size()) {
            const float* z = s.depthZ.data() + t.depth;
            Fill(buf.data(), W, H, (t.x[0] - x0) * kx, (t.y[0] - y0) * ky, (t.x[1] - x0) * kx, (t.y[1] - y0) * ky, (t.x[2] - x0) * kx,
                 (t.y[2] - y0) * ky, t.color, depth.data(), z[0], z[1], z[2]);
        } else {
            Fill(buf.data(), W, H, (t.x[0] - x0) * kx, (t.y[0] - y0) * ky, (t.x[1] - x0) * kx, (t.y[1] - y0) * ky, (t.x[2] - x0) * kx,
                 (t.y[2] - y0) * ky, t.color);
        }
    }
    for (const Line& l : s.lines) {
        float ax = (l.x0 - x0) * kx, ay = (l.y0 - y0) * ky, bx = (l.x1 - x0) * kx, by = (l.y1 - y0) * ky;
        float half = std::max(0.5f, l.width * ss * 0.5f);
        if (std::max(ax, bx) < -half || std::min(ax, bx) > W + half || std::max(ay, by) < -half || std::min(ay, by) > H + half) continue;
        float dx = bx - ax, dy = by - ay, len = std::sqrt(dx * dx + dy * dy);
        if (len < 1e-4f) continue;
        float nx = -dy / len * half, ny = dx / len * half;
        float ex = dx / len * half * 0.5f, ey = dy / len * half * 0.5f;
        ax -= ex;
        ay -= ey;
        bx += ex;
        by += ey;
        Fill(buf.data(), W, H, ax + nx, ay + ny, bx + nx, by + ny, bx - nx, by - ny, l.color);
        Fill(buf.data(), W, H, ax + nx, ay + ny, bx - nx, by - ny, ax - nx, ay - ny, l.color);
    }
    out.assign((size_t)w * h * 4, 0);
    const float inv = 1.0f / (ss * ss);
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            float r = 0, g = 0, b = 0;
            for (int j = 0; j < ss; ++j) {
                const uint32_t* row = buf.data() + (size_t)(y * ss + j) * W + (size_t)x * ss;
                for (int i = 0; i < ss; ++i) {
                    uint32_t c = row[i];
                    r += c & 0xFF;
                    g += (c >> 8) & 0xFF;
                    b += (c >> 16) & 0xFF;
                }
            }
            uint8_t* o = out.data() + ((size_t)y * w + x) * 4;
            o[0] = (uint8_t)(r * inv + 0.5f);
            o[1] = (uint8_t)(g * inv + 0.5f);
            o[2] = (uint8_t)(b * inv + 0.5f);
            o[3] = 255;
        }
    }
    return true;
}

void Downsample(const std::vector<uint8_t>& src, int w, int h, std::vector<uint8_t>& dst) {
    int nw = std::max(1, w / 2), nh = std::max(1, h / 2);
    dst.assign((size_t)nw * nh * 4, 0);
    for (int y = 0; y < nh; ++y)
        for (int x = 0; x < nw; ++x) {
            int sx = std::min(x * 2, w - 1), sy = std::min(y * 2, h - 1);
            int sx1 = std::min(sx + 1, w - 1), sy1 = std::min(sy + 1, h - 1);
            for (int c = 0; c < 4; ++c) {
                int v = src[((size_t)sy * w + sx) * 4 + c] + src[((size_t)sy * w + sx1) * 4 + c] + src[((size_t)sy1 * w + sx) * 4 + c] +
                        src[((size_t)sy1 * w + sx1) * 4 + c];
                dst[((size_t)y * nw + x) * 4 + c] = (uint8_t)((v + 2) / 4);
            }
        }
}

}
