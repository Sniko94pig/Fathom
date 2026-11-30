#define STB_TRUETYPE_IMPLEMENTATION
#define STBTT_STATIC
#include "stb_truetype.h"
#include "map/labels.h"
#include <algorithm>
#include <cmath>
#include <mutex>

extern const unsigned char font_inter_semibold[];
extern const unsigned int font_inter_semibold_size;

namespace cpmap {

namespace {

stbtt_fontinfo font;
bool fontOk = false;
std::once_flag fontOnce;

void InitFont() {
    fontOk = stbtt_InitFont(&font, font_inter_semibold, stbtt_GetFontOffsetForIndex(font_inter_semibold, 0)) != 0;
}

void Blend(uint8_t* px, uint32_t color, int cover) {
    if (cover <= 0) return;
    float a = (cover / 255.0f) * ((color >> 24) / 255.0f);
    for (int c = 0; c < 3; ++c) {
        float s = (float)((color >> (8 * c)) & 0xFF);
        px[c] = (uint8_t)std::clamp(px[c] * (1 - a) + s * a + 0.5f, 0.0f, 255.0f);
    }
}

std::vector<int> Codepoints(const std::string& text) {
    std::vector<int> out;
    for (size_t i = 0; i < text.size();) {
        unsigned char c = (unsigned char)text[i];
        int cp = c, extra = 0;
        if (c >= 0xF0) {
            cp = c & 0x07;
            extra = 3;
        } else if (c >= 0xE0) {
            cp = c & 0x0F;
            extra = 2;
        } else if (c >= 0xC0) {
            cp = c & 0x1F;
            extra = 1;
        } else if (c >= 0x80) {
            cp = '?';
        }
        ++i;
        for (int k = 0; k < extra && i < text.size(); ++k, ++i) cp = (cp << 6) | ((unsigned char)text[i] & 0x3F);
        out.push_back(cp);
    }
    return out;
}

void Text(std::vector<uint8_t>& rgba, int w, int h, float cx, float cy, const std::string& utf8, float px, uint32_t color) {
    if (!fontOk || utf8.empty() || px < 6) return;
    std::vector<int> text = Codepoints(utf8);
    float scale = stbtt_ScaleForPixelHeight(&font, px);
    int ascent = 0, descent = 0, gap = 0;
    stbtt_GetFontVMetrics(&font, &ascent, &descent, &gap);
    float width = 0;
    for (size_t i = 0; i < text.size(); ++i) {
        int adv = 0, lsb = 0;
        stbtt_GetCodepointHMetrics(&font, text[i], &adv, &lsb);
        width += adv * scale;
        if (i + 1 < text.size()) width += stbtt_GetCodepointKernAdvance(&font, text[i], text[i + 1]) * scale;
    }
    float x = cx - width * 0.5f;
    float base = cy + (ascent + descent) * scale * 0.5f;
    if (x > w || x + width < 0 || base + px < 0 || base - px > h) return;
    uint32_t shadow = 0xD0000000u;
    std::vector<uint8_t> glyph;
    for (size_t i = 0; i < text.size(); ++i) {
        int ch = text[i];
        int x0 = 0, y0 = 0, x1 = 0, y1 = 0;
        float fx = x - std::floor(x);
        stbtt_GetCodepointBitmapBoxSubpixel(&font, ch, scale, scale, fx, 0, &x0, &y0, &x1, &y1);
        int gw = x1 - x0, gh = y1 - y0;
        if (gw > 0 && gh > 0 && gw < 512 && gh < 512) {
            glyph.assign((size_t)gw * gh, 0);
            stbtt_MakeCodepointBitmapSubpixel(&font, glyph.data(), gw, gh, gw, scale, scale, fx, 0, ch);
            int ox = (int)std::floor(x) + x0, oy = (int)std::floor(base) + y0;
            for (int pass = 0; pass < 2; ++pass) {
                int spread = pass == 0 ? 1 : 0;
                for (int dy = -spread; dy <= spread; ++dy)
                    for (int dx = -spread; dx <= spread; ++dx) {
                        if (pass == 0 && dx == 0 && dy == 0) continue;
                        for (int gy = 0; gy < gh; ++gy) {
                            int yy = oy + gy + dy;
                            if (yy < 0 || yy >= h) continue;
                            for (int gx = 0; gx < gw; ++gx) {
                                int xx = ox + gx + dx;
                                if (xx < 0 || xx >= w) continue;
                                int cov = glyph[(size_t)gy * gw + gx];
                                if (pass == 0) cov = cov * 3 / 5;
                                Blend(rgba.data() + ((size_t)yy * w + xx) * 4, pass == 0 ? shadow : color, cov);
                            }
                        }
                    }
            }
        }
        int adv = 0, lsb = 0;
        stbtt_GetCodepointHMetrics(&font, ch, &adv, &lsb);
        x += adv * scale;
        if (i + 1 < text.size()) x += stbtt_GetCodepointKernAdvance(&font, ch, text[i + 1]) * scale;
    }
}

}

bool CanDraw(const std::string& text) {
    std::call_once(fontOnce, InitFont);
    if (!fontOk) return false;
    for (int cp : Codepoints(text))
        if (cp != ' ' && stbtt_FindGlyphIndex(&font, cp) == 0) return false;
    return true;
}

void DrawLabels(std::vector<uint8_t>& rgba, int w, int h, float x0, float y0, float x1, float y1, const std::vector<Label>& labels,
                float sizeScale) {
    std::call_once(fontOnce, InitFont);
    if (!fontOk || w <= 0 || h <= 0 || x1 <= x0 || y1 <= y0) return;
    float kx = w / (x1 - x0), ky = h / (y1 - y0);
    for (const Label& l : labels) {
        if (kx < l.minScale) continue;
        float sx = (l.x - x0) * kx, sy = (l.y - y0) * ky;
        Text(rgba, w, h, sx, sy, l.text, l.size * sizeScale, l.color);
    }
}

}
