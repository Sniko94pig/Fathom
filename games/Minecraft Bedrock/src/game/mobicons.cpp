#include "game/mobicons.h"
#include "ingame/log.h"
#include <nlohmann/json.hpp>
#include <stb_image.h>
#define STB_IMAGE_WRITE_STATIC
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include <stb_image_write.h>
#include <windows.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <unordered_map>
#include <unordered_set>

namespace mobicons {

namespace {

namespace fs = std::filesystem;
using Json = nlohmann::ordered_json;

constexpr int kCell = 64;

struct Source {
    fs::path file;
    uint64_t offset = 0;
    uint64_t size = 0;
    bool archived = false;
};

struct Geometry {
    float tw = 0, th = 0;
    std::string parent;
    Json bones;
};

std::array<int, 3> PackVersion(const std::wstring& name) {
    if (name == L"vanilla") return {0, 0, 0};
    if (name.rfind(L"vanilla_", 0) != 0) return {-1, 0, 0};
    std::array<int, 3> v{0, 0, 0};
    int part = 0;
    std::wstring num;
    for (size_t i = 8; i <= name.size(); ++i) {
        wchar_t c = i < name.size() ? name[i] : L'.';
        if (c == L'.') {
            if (num.empty() || part > 2) return {-1, 0, 0};
            v[part++] = std::stoi(num);
            num.clear();
        } else if (c >= L'0' && c <= L'9') {
            num += c;
        } else {
            return {-1, 0, 0};
        }
    }
    return part >= 2 ? v : std::array<int, 3>{-1, 0, 0};
}

using Maps = std::vector<std::pair<std::string, Source>>;

bool IsMap(const std::string& path) {
    return path == "textures/item_texture.json" || path == "textures/terrain_texture.json" || path == "blocks.json";
}

bool Wanted(const std::string& path) {
    return path.rfind("entity/", 0) == 0 || path.rfind("models/", 0) == 0 || path.rfind("textures/entity/", 0) == 0 ||
           path.rfind("textures/items/", 0) == 0 || path.rfind("textures/blocks/", 0) == 0 || path == "materials/entity.material" || IsMap(path);
}

std::string Narrow(const fs::path& p) {
    std::wstring w = p.generic_wstring();
    std::string s;
    s.reserve(w.size());
    for (wchar_t c : w) s += c < 0x80 ? (char)c : '?';
    return s;
}

void Sink(void* ctx, void* data, int size) {
    auto* v = (std::vector<uint8_t>*)ctx;
    v->insert(v->end(), (uint8_t*)data, (uint8_t*)data + size);
}

void IndexArchive(const fs::path& file, const std::string& folder, std::unordered_map<std::string, Source>& index, Maps& maps) {
    std::ifstream in(file, std::ios::binary);
    if (!in) return;
    uint8_t head[16];
    if (!in.read((char*)head, 16)) return;
    static const uint8_t magic[8] = {0x7d, 0x27, 0x25, 0xb1, 0xa0, 0x52, 0x70, 0x26};
    if (std::memcmp(head, magic, 8) != 0) return;
    uint32_t n = 0;
    std::memcpy(&n, head + 8, 4);
    if (n == 0 || n > 100000) return;
    std::vector<uint8_t> dir((size_t)n * 256);
    if (!in.read((char*)dir.data(), (std::streamsize)dir.size())) return;
    uint64_t base = 16 + (uint64_t)n * 256;
    for (uint32_t i = 0; i < n; ++i) {
        const uint8_t* e = dir.data() + (size_t)i * 256;
        size_t len = std::min<size_t>(e[0], 246);
        std::string name((const char*)e + 1, len);
        uint32_t off = 0, size = 0;
        std::memcpy(&off, e + 248, 4);
        std::memcpy(&size, e + 252, 4);
        std::string path = folder.empty() ? name : folder + "/" + name;
        if (size == 0 || !Wanted(path)) continue;
        index[path] = Source{file, base + off, size, true};
        if (IsMap(path)) maps.push_back({path, index[path]});
    }
}

void IndexPack(const fs::path& root, std::unordered_map<std::string, Source>& index, Maps& maps, const std::atomic<bool>& stop) {
    std::error_code ec;
    for (fs::recursive_directory_iterator it(root, ec), end; !ec && it != end; it.increment(ec)) {
        if (stop.load()) return;
        if (!it->is_regular_file(ec)) continue;
        fs::path rel = fs::relative(it->path(), root, ec);
        if (ec) {
            ec.clear();
            continue;
        }
        std::string r = Narrow(rel);
        if (r.rfind("__brarchive/", 0) == 0) {
            if (it->path().extension() != L".brarchive") continue;
            std::string folder = r.substr(12);
            folder = folder.substr(0, folder.size() - 10);
            IndexArchive(it->path(), folder, index, maps);
        } else if (Wanted(r)) {
            index[r] = Source{it->path(), 0, (uint64_t)it->file_size(ec), false};
            if (IsMap(r)) maps.push_back({r, index[r]});
        }
    }
}

std::string ReadSource(const Source& s) {
    std::ifstream in(s.file, std::ios::binary);
    if (!in) return {};
    if (s.size > (64ull << 20)) return {};
    std::string data((size_t)s.size, '\0');
    in.seekg((std::streamoff)s.offset);
    if (!in.read(data.data(), (std::streamsize)data.size())) return {};
    return data;
}

Json Parse(const std::string& text) {
    Json j = Json::parse(text, nullptr, false, true);
    return j.is_discarded() ? Json() : j;
}

float Num(const Json& j, const char* key) {
    auto it = j.find(key);
    return it != j.end() && it->is_number() ? it->get<float>() : 0.0f;
}

void ReadGeometries(const std::string& text, std::unordered_map<std::string, Geometry>& geos) {
    Json j = Parse(text);
    if (!j.is_object()) return;
    auto mg = j.find("minecraft:geometry");
    if (mg != j.end() && mg->is_array()) {
        for (const Json& g : *mg) {
            if (!g.is_object()) continue;
            auto d = g.find("description");
            if (d == g.end() || !d->is_object()) continue;
            auto id = d->find("identifier");
            if (id == d->end() || !id->is_string()) continue;
            Geometry geo;
            geo.tw = Num(*d, "texture_width");
            geo.th = Num(*d, "texture_height");
            auto b = g.find("bones");
            if (b != g.end() && b->is_array()) geo.bones = *b;
            geos[id->get<std::string>()] = std::move(geo);
        }
        return;
    }
    for (auto it = j.begin(); it != j.end(); ++it) {
        const std::string& key = it.key();
        if (key.rfind("geometry.", 0) != 0 || !it->is_object()) continue;
        Geometry geo;
        size_t colon = key.find(':');
        std::string name = key.substr(0, colon);
        if (colon != std::string::npos) geo.parent = key.substr(colon + 1);
        geo.tw = Num(*it, "texturewidth");
        geo.th = Num(*it, "textureheight");
        auto b = it->find("bones");
        if (b != it->end() && b->is_array()) geo.bones = *b;
        geos[name] = std::move(geo);
    }
}

std::string Lower(std::string s) {
    for (char& c : s) c = (char)std::tolower((unsigned char)c);
    return s;
}

bool Nums(const Json& a, size_t n) {
    if (!a.is_array() || a.size() < n) return false;
    for (size_t i = 0; i < n; ++i)
        if (!a[i].is_number()) return false;
    return true;
}

struct Image {
    int w = 0, h = 0;
    std::vector<uint8_t> px;
};

bool DecodeTga(const std::string& data, Image& img) {
    const uint8_t* d = (const uint8_t*)data.data();
    size_t n = data.size();
    if (n < 18) return false;
    int idLen = d[0], cmap = d[1], type = d[2];
    int w = d[12] | (d[13] << 8), h = d[14] | (d[15] << 8), bpp = d[16], desc = d[17];
    if (cmap || (type != 2 && type != 10) || (bpp != 24 && bpp != 32) || w <= 0 || h <= 0 || w > 4096 || h > 4096) return false;
    int bytes = bpp / 8;
    size_t pos = 18 + (size_t)idLen;
    std::vector<uint8_t> px((size_t)w * h * 4);
    size_t count = (size_t)w * h, i = 0;
    auto put = [&](const uint8_t* s) {
        uint8_t* o = &px[i * 4];
        o[0] = s[2];
        o[1] = s[1];
        o[2] = s[0];
        o[3] = bytes == 4 ? s[3] : 255;
        ++i;
    };
    while (i < count) {
        if (type == 2) {
            if (pos + bytes > n) return false;
            put(d + pos);
            pos += bytes;
            continue;
        }
        if (pos >= n) return false;
        uint8_t head = d[pos++];
        size_t run = (size_t)(head & 0x7f) + 1;
        if (head & 0x80) {
            if (pos + bytes > n) return false;
            for (size_t k = 0; k < run && i < count; ++k) put(d + pos);
            pos += bytes;
        } else {
            for (size_t k = 0; k < run && i < count; ++k) {
                if (pos + bytes > n) return false;
                put(d + pos);
                pos += bytes;
            }
        }
    }
    if (!(desc & 0x20))
        for (int y = 0; y < h / 2; ++y)
            std::swap_ranges(px.begin() + (size_t)y * w * 4, px.begin() + (size_t)(y + 1) * w * 4, px.begin() + (size_t)(h - 1 - y) * w * 4);
    img.w = w;
    img.h = h;
    img.px = std::move(px);
    return true;
}

bool LoadTexture(const std::unordered_map<std::string, Source>& index, const std::string& path, Image& img) {
    for (const char* ext : {".png", ".tga"}) {
        auto it = index.find(path + ext);
        if (it == index.end()) continue;
        std::string data = ReadSource(it->second);
        if (data.empty()) continue;
        if (ext[1] == 't') {
            if (DecodeTga(data, img)) return true;
            continue;
        }
        int w = 0, h = 0, n = 0;
        unsigned char* p = stbi_load_from_memory((const unsigned char*)data.data(), (int)data.size(), &w, &h, &n, 4);
        if (!p) continue;
        img.w = w;
        img.h = h;
        img.px.assign(p, p + (size_t)w * h * 4);
        stbi_image_free(p);
        return w > 0 && h > 0;
    }
    return false;
}

std::string TextureOf(const Json& desc) {
    auto t = desc.find("textures");
    if (t == desc.end() || !t->is_object() || t->empty()) return {};
    auto d = t->find("default");
    if (d != t->end() && d->is_string()) return d->get<std::string>();
    static const char* const skip[] = {"baby", "armor", "markings", "level", "saddle", "charged", "collar", "chest"};
    for (auto it = t->begin(); it != t->end(); ++it) {
        if (!it->is_string()) continue;
        bool bad = false;
        for (const char* w : skip)
            if (it.key().find(w) != std::string::npos) bad = true;
        if (!bad) return it->get<std::string>();
    }
    return t->begin()->is_string() ? t->begin()->get<std::string>() : std::string();
}

std::string GeometryOf(const Json& desc) {
    auto g = desc.find("geometry");
    if (g == desc.end() || !g->is_object() || g->empty()) return {};
    auto d = g->find("default");
    if (d != g->end() && d->is_string()) return d->get<std::string>();
    return g->begin()->is_string() ? g->begin()->get<std::string>() : std::string();
}

using Cell = std::vector<uint8_t>;
using Dict = std::unordered_map<std::string, Json>;

struct Lookup {
    const std::unordered_map<std::string, Source>* index = nullptr;
    Dict items, terrain, blocks;
};

void Merge(Dict& dst, const Json& src) {
    if (!src.is_object()) return;
    for (auto it = src.begin(); it != src.end(); ++it) {
        if (it.key() == "format_version") continue;
        auto d = dst.find(it.key());
        if (d != dst.end() && d->second.is_object() && it->is_object()) {
            for (auto k = it->begin(); k != it->end(); ++k) d->second[k.key()] = *k;
        } else {
            dst[it.key()] = *it;
        }
    }
}

void ReadMaps(const Maps& maps, Lookup& l, const std::atomic<bool>& stop) {
    for (const auto& [path, src] : maps) {
        if (stop.load()) return;
        Json j = Parse(ReadSource(src));
        if (!j.is_object()) continue;
        if (path == "blocks.json") {
            Merge(l.blocks, j);
            continue;
        }
        auto t = j.find("texture_data");
        if (t == j.end()) continue;
        Merge(path == "textures/item_texture.json" ? l.items : l.terrain, *t);
    }
}

bool First(const Json& v, std::string& path, std::string& color, int depth = 0) {
    if (depth > 4) return false;
    if (v.is_string()) {
        path = v.get<std::string>();
        return true;
    }
    if (v.is_array()) return !v.empty() && First(v[0], path, color, depth + 1);
    if (!v.is_object()) return false;
    auto t = v.find("textures");
    if (t != v.end()) return First(*t, path, color, depth + 1);
    auto p = v.find("path");
    if (p == v.end() || !p->is_string()) return false;
    path = p->get<std::string>();
    auto c = v.find("overlay_color");
    if (c != v.end() && c->is_string()) color = c->get<std::string>();
    return true;
}

void Square(Image& img) {
    if (img.h <= img.w) return;
    img.px.resize((size_t)img.w * img.w * 4);
    img.h = img.w;
}

void Tint(Image& img, const std::string& hex) {
    if (hex.size() != 7 || hex[0] != '#') return;
    char* end = nullptr;
    unsigned long v = std::strtoul(hex.c_str() + 1, &end, 16);
    if (!end || *end) return;
    uint32_t r = (v >> 16) & 255, g = (v >> 8) & 255, b = v & 255;
    for (size_t i = 0; i + 3 < img.px.size(); i += 4) {
        bool paint = img.px[i + 3] != 0;
        img.px[i + 3] = 255;
        if (!paint) continue;
        img.px[i] = (uint8_t)(img.px[i] * r / 255);
        img.px[i + 1] = (uint8_t)(img.px[i + 1] * g / 255);
        img.px[i + 2] = (uint8_t)(img.px[i + 2] * b / 255);
    }
}

bool Terrain(const Lookup& l, const std::string& key, Image& img) {
    size_t mark = key.find('#');
    auto e = l.terrain.find(key.substr(0, mark));
    if (e == l.terrain.end()) return false;
    const Json* from = &e->second;
    if (mark != std::string::npos && from->is_object() && from->contains("textures")) from = &(*from)["textures"];
    size_t which = mark == std::string::npos ? 0 : (size_t)std::atoi(key.c_str() + mark + 1);
    if (which && from->is_array() && which < from->size()) from = &(*from)[which];
    std::string path, color;
    if (!First(*from, path, color) || !LoadTexture(*l.index, path, img) || img.w <= 0) return false;
    Square(img);
    if (!color.empty()) Tint(img, color);
    return true;
}

bool Flat(const Image& img, Cell& cell) {
    int x0 = img.w, y0 = img.h, x1 = -1, y1 = -1;
    for (int y = 0; y < img.h; ++y)
        for (int x = 0; x < img.w; ++x)
            if (img.px[((size_t)y * img.w + x) * 4 + 3]) {
                x0 = std::min(x0, x);
                y0 = std::min(y0, y);
                x1 = std::max(x1, x);
                y1 = std::max(y1, y);
            }
    if (x1 < 0) return false;
    int bw = x1 - x0 + 1, bh = y1 - y0 + 1, s = std::max(bw, bh);
    int w = std::max(1, (int)std::lround(bw * 56.0 / s)), h = std::max(1, (int)std::lround(bh * 56.0 / s));
    int ox = (kCell - w) / 2, oy = (kCell - h) / 2;
    cell.assign((size_t)kCell * kCell * 4, 0);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            int sx = x0 + x * bw / w, sy = y0 + y * bh / h;
            std::memcpy(&cell[((size_t)(oy + y) * kCell + ox + x) * 4], &img.px[((size_t)sy * img.w + sx) * 4], 4);
        }
    return true;
}

void Splat(Cell& cell, float sx, float sy, const uint8_t* c, float shade) {
    int px = (int)std::floor(sx), py = (int)std::floor(sy);
    if (px < 0 || py < 0 || px >= kCell || py >= kCell || c[3] < 8) return;
    uint8_t* d = &cell[((size_t)py * kCell + px) * 4];
    d[0] = (uint8_t)(c[0] * shade);
    d[1] = (uint8_t)(c[1] * shade);
    d[2] = (uint8_t)(c[2] * shade);
    d[3] = 255;
}

const uint8_t* Texel(const Image* img, float u, float v) {
    if (!img || img->w <= 0 || img->h <= 0) return nullptr;
    int x = std::clamp((int)(u * img->w), 0, img->w - 1), y = std::clamp((int)(v * img->h), 0, img->h - 1);
    return &img->px[((size_t)y * img->w + x) * 4];
}

bool Box(const Image* top, const Image* left, const Image* right, float w, float h, Cell& cell) {
    if (!top && !left && !right) return false;
    cell.assign((size_t)kCell * kCell * 4, 0);
    float c0 = (1 - w) / 2, c1 = c0 + w;
    auto proj = [](float x, float y, float z, float& sx, float& sy) {
        sx = 32 + (x - z) * 30;
        sy = 3 + (x + z) * 15 + (1 - y) * 30;
    };
    constexpr int N = 96;
    for (int f = 0; f < 3; ++f) {
        const Image* tex = f == 0 ? left : f == 1 ? right : top;
        if (!tex) continue;
        float shade = f == 0 ? 0.82f : f == 1 ? 0.62f : 1.0f;
        for (int i = 0; i < N; ++i)
            for (int j = 0; j < N; ++j) {
                float a = (i + 0.5f) / N, b = (j + 0.5f) / N, x, y, z, u, v;
                if (f == 0) x = c0 + a * w, y = h - b * h, z = c1, u = c0 + a * w, v = 1 - h + b * h;
                else if (f == 1) x = c1, y = h - b * h, z = c1 - a * w, u = c0 + a * w, v = 1 - h + b * h;
                else x = c0 + a * w, y = h, z = c0 + b * w, u = c0 + a * w, v = c0 + b * w;
                float sx, sy;
                proj(x, y, z, sx, sy);
                if (const uint8_t* c = Texel(tex, u, v)) Splat(cell, sx, sy, c, shade);
            }
    }
    int top0 = kCell, bot = -1;
    for (int y = 0; y < kCell; ++y)
        for (int x = 0; x < kCell; ++x)
            if (cell[((size_t)y * kCell + x) * 4 + 3]) {
                top0 = std::min(top0, y);
                bot = std::max(bot, y);
            }
    if (bot < 0) return false;
    if (h < 1) {
        int dy = (kCell - (bot - top0 + 1)) / 2 - top0;
        Cell moved((size_t)kCell * kCell * 4, 0);
        for (int y = 0; y < kCell; ++y) {
            int ny = y + dy;
            if (ny < 0 || ny >= kCell) continue;
            std::memcpy(&moved[(size_t)ny * kCell * 4], &cell[(size_t)y * kCell * 4], (size_t)kCell * 4);
        }
        cell.swap(moved);
    }
    return true;
}

bool BlockFaces(const Json& entry, std::string out[3]) {
    auto t = entry.find("carried_textures");
    if (t == entry.end()) t = entry.find("textures");
    if (t == entry.end()) return false;
    if (t->is_string()) {
        out[0] = out[1] = out[2] = t->get<std::string>();
        return true;
    }
    if (!t->is_object()) return false;
    auto get = [&](const char* k) {
        auto it = t->find(k);
        return it != t->end() && it->is_string() ? it->get<std::string>() : std::string();
    };
    std::string side = get("side"), up = get("up"), south = get("south"), east = get("east");
    if (up.empty()) up = side;
    if (south.empty()) south = side;
    if (east.empty()) east = side;
    if (up.empty()) up = !south.empty() ? south : east;
    out[0] = !up.empty() ? up : south;
    out[1] = !south.empty() ? south : up;
    out[2] = !east.empty() ? east : !south.empty() ? south : up;
    return !out[0].empty() || !out[1].empty() || !out[2].empty();
}

bool Cube(const Lookup& l, const std::string keys[3], float w, float h, Cell& cell) {
    Image img[3];
    bool have[3];
    for (int i = 0; i < 3; ++i) have[i] = !keys[i].empty() && Terrain(l, keys[i], img[i]);
    return Box(have[0] ? &img[0] : nullptr, have[1] ? &img[1] : nullptr, have[2] ? &img[2] : nullptr, w, h, cell);
}

std::vector<std::string> Split(const std::string& s, char sep = ',') {
    std::vector<std::string> out;
    size_t a = 0;
    while (a <= s.size()) {
        size_t b = s.find(sep, a);
        if (b == std::string::npos) b = s.size();
        out.push_back(s.substr(a, b - a));
        a = b + 1;
    }
    return out;
}

bool Parts(const Lookup& l, const std::string& spec, Cell& cell) {
    cell.assign((size_t)kCell * kCell * 4, 0);
    std::vector<float> depth((size_t)kCell * kCell, -1e30f);
    bool any = false;
    for (const std::string& part : Split(spec, ';')) {
        std::vector<std::string> p = Split(part, ' ');
        if (p.size() != 8) return false;
        float b[6];
        for (int i = 0; i < 6; ++i) b[i] = std::clamp((float)std::atof(p[(size_t)i + 2].c_str()) / 16.0f, 0.0f, 1.0f);
        Image top, side;
        if (!Terrain(l, p[0], top) || !Terrain(l, p[1], side)) return false;
        constexpr int N = 110;
        for (int f = 0; f < 3; ++f) {
            const Image& tex = f == 2 ? top : side;
            float shade = f == 0 ? 0.82f : f == 1 ? 0.62f : 1.0f;
            for (int i = 0; i < N; ++i)
                for (int j = 0; j < N; ++j) {
                    float s = (i + 0.5f) / N, t = (j + 0.5f) / N, x, y, z, u, v;
                    if (f == 0) x = b[0] + s * (b[3] - b[0]), y = b[4] - t * (b[4] - b[1]), z = b[5], u = x, v = 1 - y;
                    else if (f == 1) x = b[3], y = b[4] - t * (b[4] - b[1]), z = b[5] - s * (b[5] - b[2]), u = 1 - z, v = 1 - y;
                    else x = b[0] + s * (b[3] - b[0]), y = b[4], z = b[2] + t * (b[5] - b[2]), u = x, v = z;
                    const uint8_t* c = Texel(&tex, u, v);
                    if (!c || c[3] < 8) continue;
                    float sx = 32 + (x - z) * 30, sy = 3 + (x + z) * 15 + (1 - y) * 30, ahead = x + y + z;
                    int px = (int)std::floor(sx), py = (int)std::floor(sy);
                    if (px < 0 || py < 0 || px >= kCell || py >= kCell) continue;
                    float& d = depth[(size_t)py * kCell + px];
                    if (ahead < d) continue;
                    d = ahead;
                    Splat(cell, sx, sy, c, shade);
                    any = true;
                }
        }
    }
    return any;
}

bool ItemCell(const Lookup& l, const std::string& id, const std::string& how, Cell& cell) {
    std::string al = how.empty() ? id : how;
    bool flat = al == "flat";
    std::string name = flat ? id : al;
    if (al.rfind("crop:", 0) == 0) {
        std::vector<std::string> p = Split(al.substr(5));
        Image img;
        if (p.size() != 5 || !LoadTexture(*l.index, p[0], img) || img.w <= 0) return false;
        double k = img.w / 64.0;
        int x = (int)std::lround(std::atoi(p[1].c_str()) * k), y = (int)std::lround(std::atoi(p[2].c_str()) * k);
        int w = (int)std::lround(std::atoi(p[3].c_str()) * k), h = (int)std::lround(std::atoi(p[4].c_str()) * k);
        if (x < 0 || y < 0 || w <= 0 || h <= 0 || x + w > img.w || y + h > img.h) return false;
        Image part;
        part.w = w;
        part.h = h;
        part.px.resize((size_t)w * h * 4);
        for (int r = 0; r < h; ++r) std::memcpy(&part.px[(size_t)r * w * 4], &img.px[((size_t)(y + r) * img.w + x) * 4], (size_t)w * 4);
        return Flat(part, cell);
    }
    if (al.rfind("box:", 0) == 0) {
        std::vector<std::string> p = Split(al.substr(4));
        auto e = l.blocks.find(id);
        std::string keys[3];
        if (p.size() != 2 || e == l.blocks.end() || !BlockFaces(e->second, keys)) return false;
        float w = std::clamp((float)std::atof(p[0].c_str()), 0.05f, 1.0f), h = std::clamp((float)std::atof(p[1].c_str()), 0.05f, 1.0f);
        return Cube(l, keys, w, h, cell);
    }
    if (al.rfind("parts:", 0) == 0) return Parts(l, al.substr(6), cell);
    if (al.rfind("cube:", 0) == 0) {
        std::vector<std::string> p = Split(al.substr(5));
        if (p.size() != 3) return false;
        std::string keys[3] = {p[0], p[1], p[2]};
        return Cube(l, keys, 1, 1, cell);
    }
    auto it = l.items.find(name);
    if (it != l.items.end()) {
        std::string path, color;
        Image img;
        if (First(it->second, path, color) && LoadTexture(*l.index, path, img) && Flat(img, cell)) return true;
    }
    auto b = l.blocks.find(name);
    std::string keys[3];
    if (b != l.blocks.end() && BlockFaces(b->second, keys)) {
        if (flat) {
            Image img;
            if (Terrain(l, keys[1], img) && Flat(img, cell)) return true;
        } else if (Cube(l, keys, 1, 1, cell)) {
            return true;
        }
    }
    for (const char* folder : {"textures/items/", "textures/blocks/"}) {
        Image img;
        if (LoadTexture(*l.index, folder + name, img) && Flat(img, cell)) return true;
    }
    return false;
}

bool BuildCell(const BuildPic& b, Cell& cell) {
    if (b.w <= 0 || b.h <= 0 || b.d <= 0 || b.at.empty() || b.at.size() != b.rgba.size()) return false;
    float a = std::min(60.0f / (b.w + b.d), 60.0f / ((b.w + b.d) * 0.5f + b.h));
    float minX = -b.d * a, maxX = b.w * a, minY = -b.h * a, maxY = (b.w + b.d) * a * 0.5f;
    float ox = (kCell - (maxX - minX)) / 2 - minX, oy = (kCell - (maxY - minY)) / 2 - minY;
    std::unordered_set<int64_t> solid;
    auto key = [](int x, int y, int z) { return ((int64_t)(x + 512) << 40) | ((int64_t)(y + 512) << 20) | (int64_t)(z + 512); };
    for (size_t i = 0; i < b.at.size(); ++i)
        if (b.rgba[i][3] == 255) solid.insert(key(b.at[i][0], b.at[i][1], b.at[i][2]));
    std::vector<size_t> order(b.at.size());
    for (size_t i = 0; i < order.size(); ++i) order[i] = i;
    std::stable_sort(order.begin(), order.end(), [&](size_t p, size_t q) {
        return b.at[p][0] + b.at[p][1] + b.at[p][2] < b.at[q][0] + b.at[q][1] + b.at[q][2];
    });
    cell.assign((size_t)kCell * kCell * 4, 0);
    int n = std::max(2, (int)std::ceil(a * 2));
    for (size_t k : order) {
        int x = b.at[k][0], y = b.at[k][1], z = b.at[k][2];
        bool open[3] = {!solid.count(key(x, y, z + 1)), !solid.count(key(x + 1, y, z)), !solid.count(key(x, y + 1, z))};
        if (!open[0] && !open[1] && !open[2]) continue;
        const std::array<uint8_t, 4>& c = b.rgba[k];
        for (int f = 0; f < 3; ++f) {
            if (!open[f]) continue;
            float shade = f == 0 ? 0.8f : f == 1 ? 0.62f : 1.0f;
            for (int i = 0; i < n; ++i)
                for (int j = 0; j < n; ++j) {
                    float s = (i + 0.5f) / n, t = (j + 0.5f) / n, wx, wy, wz;
                    if (f == 0) wx = x + s, wy = y + 1 - t, wz = z + 1.0f;
                    else if (f == 1) wx = x + 1.0f, wy = y + 1 - t, wz = z + 1 - s;
                    else wx = x + s, wy = y + 1.0f, wz = z + t;
                    float sx = ox + (wx - wz) * a, sy = oy + (wx + wz) * a * 0.5f - wy * a;
                    int px = (int)std::floor(sx), py = (int)std::floor(sy);
                    if (px < 0 || py < 0 || px >= kCell || py >= kCell) continue;
                    uint8_t* d = &cell[((size_t)py * kCell + px) * 4];
                    float al = c[3] / 255.0f;
                    for (int ch = 0; ch < 3; ++ch) d[ch] = (uint8_t)(c[ch] * shade * al + d[ch] * (1 - al));
                    d[3] = (uint8_t)std::max<int>(d[3], c[3]);
                }
        }
    }
    return true;
}

struct V3 {
    float x = 0, y = 0, z = 0;
};

V3 operator+(V3 a, V3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
V3 operator-(V3 a, V3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
V3 operator*(V3 a, float k) { return {a.x * k, a.y * k, a.z * k}; }
float Dot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
V3 Cross(V3 a, V3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }

constexpr float kRad = 3.14159265f / 180.0f;

struct Xf {
    float m[3][3] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}};
    V3 t;
    V3 Dir(V3 p) const {
        return {m[0][0] * p.x + m[0][1] * p.y + m[0][2] * p.z, m[1][0] * p.x + m[1][1] * p.y + m[1][2] * p.z,
                m[2][0] * p.x + m[2][1] * p.y + m[2][2] * p.z};
    }
    V3 At(V3 p) const { return Dir(p) + t; }
};

Xf Then(const Xf& outer, const Xf& inner) {
    Xf r;
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j) r.m[i][j] = outer.m[i][0] * inner.m[0][j] + outer.m[i][1] * inner.m[1][j] + outer.m[i][2] * inner.m[2][j];
    r.t = outer.At(inner.t);
    return r;
}

Xf Turn(V3 pivot, V3 deg) {
    Xf r;
    if (deg.x == 0 && deg.y == 0 && deg.z == 0) return r;
    float ax = -deg.x * kRad, ay = deg.y * kRad, az = -deg.z * kRad;
    Xf rx, ry, rz;
    rx.m[1][1] = rx.m[2][2] = std::cos(ax);
    rx.m[2][1] = std::sin(ax);
    rx.m[1][2] = -rx.m[2][1];
    ry.m[0][0] = ry.m[2][2] = std::cos(ay);
    ry.m[0][2] = std::sin(ay);
    ry.m[2][0] = -ry.m[0][2];
    rz.m[0][0] = rz.m[1][1] = std::cos(az);
    rz.m[1][0] = std::sin(az);
    rz.m[0][1] = -rz.m[1][0];
    r = Then(rz, Then(ry, rx));
    r.t = pivot - r.Dir(pivot);
    return r;
}

bool Vec(const Json& j, const char* key, V3& out) {
    auto it = j.find(key);
    if (it == j.end() || !Nums(*it, 3)) return false;
    out = {(*it)[0].get<float>(), (*it)[1].get<float>(), (*it)[2].get<float>()};
    return true;
}

bool Flag(const Json& j, const char* key, bool fallback) {
    auto it = j.find(key);
    return it != j.end() && it->is_boolean() ? it->get<bool>() : fallback;
}

struct Bone {
    std::string name, parent;
    V3 pivot, rot, bind, move;
    bool never = false, mirror = false;
    float inflate = 0;
    std::vector<const Json*> cubes;
    int up = -1;
    Xf world;
};

bool Skeleton(const std::unordered_map<std::string, Geometry>& geos, const std::string& id, std::vector<Bone>& bones, float& tw, float& th) {
    std::vector<const Geometry*> chain;
    std::string cur = id;
    while (chain.size() < 8) {
        auto g = geos.find(cur);
        if (g == geos.end()) break;
        chain.push_back(&g->second);
        if (g->second.parent.empty()) break;
        cur = g->second.parent;
    }
    tw = th = 0;
    for (const Geometry* g : chain)
        if (tw <= 0 && g->tw > 0) {
            tw = g->tw;
            th = g->th;
        }
    std::unordered_map<std::string, size_t> at;
    for (auto g = chain.rbegin(); g != chain.rend(); ++g)
        for (const Json& b : (*g)->bones) {
            if (!b.is_object()) continue;
            auto name = b.find("name");
            if (name == b.end() || !name->is_string()) continue;
            Bone n;
            n.name = Lower(name->get<std::string>());
            auto par = b.find("parent");
            if (par != b.end() && par->is_string()) n.parent = Lower(par->get<std::string>());
            Vec(b, "pivot", n.pivot);
            Vec(b, "rotation", n.rot);
            Vec(b, "bind_pose_rotation", n.bind);
            n.pivot.x = -n.pivot.x;
            n.rot.y = -n.rot.y;
            n.rot.z = -n.rot.z;
            n.bind.y = -n.bind.y;
            n.bind.z = -n.bind.z;
            n.never = Flag(b, "neverRender", false);
            n.mirror = Flag(b, "mirror", false);
            n.inflate = Num(b, "inflate");
            auto cubes = b.find("cubes");
            if (cubes != b.end() && cubes->is_array()) n.cubes.push_back(&*cubes);
            auto f = at.find(n.name);
            if (f != at.end()) {
                std::vector<const Json*> kept = std::move(bones[f->second].cubes);
                kept.insert(kept.end(), n.cubes.begin(), n.cubes.end());
                n.cubes = std::move(kept);
                bones[f->second] = std::move(n);
            } else {
                at[n.name] = bones.size();
                bones.push_back(std::move(n));
            }
        }
    return !bones.empty();
}

void Place(std::vector<Bone>& bones, std::vector<int>& state, int i, int depth) {
    if (state[i] == 2) return;
    state[i] = 1;
    Xf local = Turn(bones[i].pivot, bones[i].rot);
    local.t = local.t + bones[i].move;
    int up = bones[i].up;
    if (up >= 0 && depth < 64 && state[up] != 1) {
        Place(bones, state, up, depth + 1);
        bones[i].world = Then(bones[up].world, local);
    } else {
        bones[i].world = local;
        bones[i].up = -1;
    }
    state[i] = 2;
}

void Pose(std::vector<Bone>& bones) {
    std::unordered_map<std::string, int> at;
    for (size_t i = 0; i < bones.size(); ++i) at[bones[i].name] = static_cast<int>(i);
    for (Bone& b : bones) {
        auto f = b.parent.empty() ? at.end() : at.find(b.parent);
        b.up = f != at.end() ? f->second : -1;
    }
    std::vector<int> state(bones.size(), 0);
    for (size_t i = 0; i < bones.size(); ++i) Place(bones, state, static_cast<int>(i), 0);
}

bool Glob(const char* p, const char* s) {
    for (; *p; ++p, ++s) {
        if (*p == '*') {
            for (;; ++s) {
                if (Glob(p + 1, s)) return true;
                if (!*s) return false;
            }
        }
        if (*s != *p) return false;
    }
    return !*s;
}

bool Shown(const std::vector<Bone>& bones, int i, int root, const std::vector<std::string>& hide) {
    if (bones[i].never) return false;
    for (int k = i, n = 0; k >= 0 && n < 64; k = bones[k].up, ++n) {
        for (const std::string& p : hide)
            if (!p.empty() && Glob(p.c_str(), bones[k].name.c_str())) return false;
        if (k == root) return true;
    }
    return root < 0;
}

struct Quad {
    V3 p, a, b, n;
    float u = 0, v = 0, du = 0, dv = 0;
    int layer = 0;
};

struct Layer {
    Image img, over;
    uint32_t tint = 0, overTint = 0;
    int mode = 1, cut = 128;
    bool cull = false;
    float tw = 0, th = 0;
};

void Shapes(const Bone& b, const Json& list, int layer, std::vector<Quad>& out) {
    static const char* const kSide[6] = {"north", "south", "east", "west", "up", "down"};
    Xf base = Then(b.world, Turn(b.pivot, b.bind));
    for (const Json& c : list) {
        if (!c.is_object()) continue;
        V3 o, s;
        if (!Vec(c, "origin", o) || !Vec(c, "size", s)) continue;
        o.x = -(o.x + s.x);
        auto uv = c.find("uv");
        if (uv == c.end()) continue;
        auto inf = c.find("inflate");
        float g = inf != c.end() && inf->is_number() ? inf->get<float>() : b.inflate;
        V3 lo = o - V3{g, g, g}, hi = o + s + V3{g, g, g};
        Xf xf = base;
        V3 rot;
        if (Vec(c, "rotation", rot)) {
            V3 pivot = o + s * 0.5f, from;
            if (Vec(c, "pivot", from)) pivot = {-from.x, from.y, from.z};
            rot.y = -rot.y;
            rot.z = -rot.z;
            xf = Then(base, Turn(pivot, rot));
        }
        bool mirror = Flag(c, "mirror", b.mirror);
        float reg[6][4] = {};
        bool has[6] = {};
        if (Nums(*uv, 2)) {
            float u = (*uv)[0].get<float>(), v = (*uv)[1].get<float>();
            float w = std::floor(s.x + 0.001f), h = std::floor(s.y + 0.001f), d = std::floor(s.z + 0.001f);
            const float box[6][4] = {{u + d, v + d, w, h}, {u + d + d + w, v + d, w, h}, {u, v + d, d, h},
                                     {u + d + w, v + d, d, h}, {u + d, v, w, d},         {u + d + w, v + d, w, -d}};
            for (int f = 0; f < 6; ++f) {
                int from = mirror && f == 2 ? 3 : mirror && f == 3 ? 2 : f;
                std::memcpy(reg[f], box[from], sizeof(reg[f]));
                if (mirror) {
                    reg[f][0] += reg[f][2];
                    reg[f][2] = -reg[f][2];
                }
                has[f] = true;
            }
        } else if (uv->is_object()) {
            const float natural[6][2] = {{s.x, s.y}, {s.x, s.y}, {s.z, s.y}, {s.z, s.y}, {s.x, s.z}, {s.x, s.z}};
            for (int f = 0; f < 6; ++f) {
                auto face = uv->find(kSide[f]);
                if (face == uv->end() || !face->is_object()) continue;
                auto from = face->find("uv");
                if (from == face->end() || !Nums(*from, 2)) continue;
                auto size = face->find("uv_size");
                bool sized = size != face->end() && Nums(*size, 2);
                reg[f][0] = (*from)[0].get<float>();
                reg[f][1] = (*from)[1].get<float>();
                reg[f][2] = sized ? (*size)[0].get<float>() : natural[f][0];
                reg[f][3] = sized ? (*size)[1].get<float>() : natural[f][1];
                has[f] = true;
            }
        } else {
            continue;
        }
        const V3 corner[6][4] = {{{hi.x, hi.y, lo.z}, {lo.x - hi.x, 0, 0}, {0, lo.y - hi.y, 0}, {0, 0, -1}},
                                 {{lo.x, hi.y, hi.z}, {hi.x - lo.x, 0, 0}, {0, lo.y - hi.y, 0}, {0, 0, 1}},
                                 {{hi.x, hi.y, hi.z}, {0, 0, lo.z - hi.z}, {0, lo.y - hi.y, 0}, {1, 0, 0}},
                                 {{lo.x, hi.y, lo.z}, {0, 0, hi.z - lo.z}, {0, lo.y - hi.y, 0}, {-1, 0, 0}},
                                 {{hi.x, hi.y, hi.z}, {lo.x - hi.x, 0, 0}, {0, 0, lo.z - hi.z}, {0, 1, 0}},
                                 {{hi.x, lo.y, lo.z}, {lo.x - hi.x, 0, 0}, {0, 0, hi.z - lo.z}, {0, -1, 0}}};
        for (int f = 0; f < 6; ++f) {
            if (!has[f] || reg[f][2] == 0 || reg[f][3] == 0) continue;
            Quad q;
            q.p = xf.At(corner[f][0]);
            q.a = xf.Dir(corner[f][1]);
            q.b = xf.Dir(corner[f][2]);
            q.n = xf.Dir(corner[f][3]);
            q.u = reg[f][0];
            q.v = reg[f][1];
            q.du = reg[f][2];
            q.dv = reg[f][3];
            q.layer = layer;
            out.push_back(q);
        }
    }
}

void Dye(float c[3], uint32_t tint) {
    if (!tint) return;
    c[0] *= static_cast<float>((tint >> 16) & 255) / 255.0f;
    c[1] *= static_cast<float>((tint >> 8) & 255) / 255.0f;
    c[2] *= static_cast<float>(tint & 255) / 255.0f;
}

const uint8_t* At(const Image& img, float u, float v) {
    int x = std::clamp(static_cast<int>(std::floor(u * static_cast<float>(img.w))), 0, img.w - 1);
    int y = std::clamp(static_cast<int>(std::floor(v * static_cast<float>(img.h))), 0, img.h - 1);
    return &img.px[(static_cast<size_t>(y) * img.w + x) * 4];
}

bool Pixel(const Layer& l, float u, float v, float out[4]) {
    u /= l.tw;
    v /= l.th;
    const uint8_t* p = At(l.img, u, v);
    float c[3] = {static_cast<float>(p[0]), static_cast<float>(p[1]), static_cast<float>(p[2])};
    float a = static_cast<float>(p[3]);
    Dye(c, l.tint);
    if (l.over.w > 0 && l.over.h > 0) {
        const uint8_t* q = At(l.over, u, v);
        float k = static_cast<float>(q[3]) / 255.0f;
        float o[3] = {static_cast<float>(q[0]), static_cast<float>(q[1]), static_cast<float>(q[2])};
        Dye(o, l.overTint);
        for (int i = 0; i < 3; ++i) c[i] = c[i] * (1 - k) + o[i] * k;
        a = std::max(a, static_cast<float>(q[3]));
    }
    if (l.mode == 0) {
        a = 255;
    } else if (l.mode == 1) {
        if (a < static_cast<float>(l.cut)) return false;
        a = 255;
    } else if (a <= 0) {
        return false;
    }
    out[0] = c[0];
    out[1] = c[1];
    out[2] = c[2];
    out[3] = a / 255.0f;
    return true;
}

struct View {
    V3 r, u, d;
};

View Camera(float yaw, float pitch) {
    float a = yaw * kRad, b = pitch * kRad;
    View v;
    v.d = {std::sin(a) * std::cos(b), -std::sin(b), std::cos(a) * std::cos(b)};
    v.r = {-std::cos(a), 0, std::sin(a)};
    v.u = Cross(v.r, v.d);
    return v;
}

float Shade(V3 n) {
    float y2 = n.y * n.y, z2 = n.z * n.z;
    return n.x * n.x * 0.7f + (n.y > 0 ? y2 : y2 * 0.5f) + (n.z < 0 ? z2 * 0.92f : z2 * 0.7f);
}

struct Canvas {
    int n = 0;
    std::vector<float> c, z;
    explicit Canvas(int size) : n(size), c(static_cast<size_t>(size) * size * 4, 0.0f), z(static_cast<size_t>(size) * size, 1e30f) {}
};

void Render(const std::vector<Quad>& quads, const std::vector<Layer>& layers, const View& v, float k, float ox, float oy, Canvas& cv) {
    for (int pass = 0; pass < 2; ++pass)
        for (const Quad& q : quads) {
            const Layer& l = layers[static_cast<size_t>(q.layer)];
            float facing = Dot(q.n, v.d);
            bool back = facing > -0.0001f;
            if ((l.mode == 2) != (pass == 1) || (back && l.cull)) continue;
            float px = Dot(q.p, v.r) * k + ox, py = -Dot(q.p, v.u) * k + oy, pz = Dot(q.p, v.d);
            float ax = Dot(q.a, v.r) * k, ay = -Dot(q.a, v.u) * k, az = Dot(q.a, v.d);
            float bx = Dot(q.b, v.r) * k, by = -Dot(q.b, v.u) * k, bz = Dot(q.b, v.d);
            float det = ax * by - ay * bx;
            if (std::fabs(det) < 1e-6f) continue;
            int x0 = std::max(0, static_cast<int>(std::floor(std::min({px, px + ax, px + bx, px + ax + bx}))));
            int x1 = std::min(cv.n - 1, static_cast<int>(std::ceil(std::max({px, px + ax, px + bx, px + ax + bx}))));
            int y0 = std::max(0, static_cast<int>(std::floor(std::min({py, py + ay, py + by, py + ay + by}))));
            int y1 = std::min(cv.n - 1, static_cast<int>(std::ceil(std::max({py, py + ay, py + by, py + ay + by}))));
            float shade = Shade(back ? q.n * -1.0f : q.n), bias = back ? 0.01f : 0.0f;
            for (int y = y0; y <= y1; ++y)
                for (int x = x0; x <= x1; ++x) {
                    float qx = static_cast<float>(x) + 0.5f - px, qy = static_cast<float>(y) + 0.5f - py;
                    float s = (qx * by - qy * bx) / det, t = (ax * qy - ay * qx) / det;
                    if (s < 0 || s > 1 || t < 0 || t > 1) continue;
                    float depth = pz + s * az + t * bz + bias;
                    size_t i = static_cast<size_t>(y) * cv.n + x;
                    if (depth >= cv.z[i]) continue;
                    float tex[4];
                    s = std::clamp(s, 0.001f, 0.999f);
                    t = std::clamp(t, 0.001f, 0.999f);
                    if (!Pixel(l, q.u + q.du * s, q.v + q.dv * t, tex)) continue;
                    float* d = &cv.c[i * 4];
                    if (pass == 0) {
                        cv.z[i] = depth;
                        for (int ch = 0; ch < 3; ++ch) d[ch] = tex[ch] * shade;
                        d[3] = 1;
                    } else {
                        for (int ch = 0; ch < 3; ++ch) d[ch] = tex[ch] * shade * tex[3] + d[ch] * (1 - tex[3]);
                        d[3] = tex[3] + d[3] * (1 - tex[3]);
                    }
                }
        }
}

bool Draw(const std::vector<Quad>& quads, const std::vector<Layer>& layers, const View& v, Cell& cell) {
    float x0 = 1e30f, y0 = 1e30f, x1 = -1e30f, y1 = -1e30f;
    for (const Quad& q : quads) {
        const V3 pts[4] = {q.p, q.p + q.a, q.p + q.b, q.p + q.a + q.b};
        for (const V3& p : pts) {
            float sx = Dot(p, v.r), sy = -Dot(p, v.u);
            x0 = std::min(x0, sx);
            x1 = std::max(x1, sx);
            y0 = std::min(y0, sy);
            y1 = std::max(y1, sy);
        }
    }
    float span = std::max(x1 - x0, y1 - y0);
    if (!(span > 0.001f)) return false;
    constexpr int kProbe = 192;
    float k = (kProbe - 4) / span, ox = 2 - x0 * k, oy = 2 - y0 * k;
    Canvas probe(kProbe);
    Render(quads, layers, v, k, ox, oy, probe);
    int bx0 = kProbe, by0 = kProbe, bx1 = -1, by1 = -1;
    for (int y = 0; y < kProbe; ++y)
        for (int x = 0; x < kProbe; ++x)
            if (probe.c[(static_cast<size_t>(y) * kProbe + x) * 4 + 3] > 0) {
                bx0 = std::min(bx0, x);
                bx1 = std::max(bx1, x);
                by0 = std::min(by0, y);
                by1 = std::max(by1, y);
            }
    if (bx1 < 0) return false;
    float fx0 = (static_cast<float>(bx0) - ox) / k, fx1 = (static_cast<float>(bx1 + 1) - ox) / k;
    float fy0 = (static_cast<float>(by0) - oy) / k, fy1 = (static_cast<float>(by1 + 1) - oy) / k;
    constexpr int kSuper = 4, kSize = kCell * kSuper, kRoom = (kCell - 4) * kSuper;
    float k2 = static_cast<float>(kRoom) / std::max(fx1 - fx0, fy1 - fy0);
    Canvas big(kSize);
    Render(quads, layers, v, k2, kSize * 0.5f - (fx0 + fx1) * 0.5f * k2, kSize * 0.5f - (fy0 + fy1) * 0.5f * k2, big);
    cell.assign(static_cast<size_t>(kCell) * kCell * 4, 0);
    for (int y = 0; y < kCell; ++y)
        for (int x = 0; x < kCell; ++x) {
            float sum[4] = {};
            for (int j = 0; j < kSuper; ++j)
                for (int i = 0; i < kSuper; ++i) {
                    const float* s = &big.c[((static_cast<size_t>(y) * kSuper + j) * kSize + static_cast<size_t>(x) * kSuper + i) * 4];
                    for (int ch = 0; ch < 4; ++ch) sum[ch] += s[ch];
                }
            if (sum[3] <= 0) continue;
            uint8_t* d = &cell[(static_cast<size_t>(y) * kCell + x) * 4];
            for (int ch = 0; ch < 3; ++ch) d[ch] = static_cast<uint8_t>(std::min(255.0f, sum[ch] / sum[3] + 0.5f));
            d[3] = static_cast<uint8_t>(std::min(255.0f, sum[3] * 255.0f / (kSuper * kSuper) + 0.5f));
        }
    return true;
}

struct Mat {
    std::string parent;
    bool test = false, glow = false, blend = false, nocull = false;
};

using Mats = std::unordered_map<std::string, Mat>;

void ReadMats(const std::string& text, Mats& mats) {
    Json j = Parse(text);
    if (!j.is_object()) return;
    auto all = j.find("materials");
    if (all == j.end() || !all->is_object()) return;
    for (auto it = all->begin(); it != all->end(); ++it) {
        if (!it->is_object()) continue;
        const std::string& key = it.key();
        size_t colon = key.find(':');
        Mat m;
        if (colon != std::string::npos) m.parent = key.substr(colon + 1);
        for (const char* field : {"+defines", "defines", "+states", "states"}) {
            auto list = it->find(field);
            if (list == it->end() || !list->is_array()) continue;
            for (const Json& e : *list) {
                if (!e.is_string()) continue;
                const std::string& w = e.get_ref<const std::string&>();
                if (w == "ALPHA_TEST") m.test = true;
                else if (w == "USE_EMISSIVE") m.glow = true;
                else if (w == "Blending") m.blend = true;
                else if (w == "DisableCulling") m.nocull = true;
            }
        }
        mats[key.substr(0, colon)] = m;
    }
}

void Mode(const Mats& mats, std::string name, Layer& l) {
    bool test = false, glow = false, blend = false, nocull = false, found = false;
    for (int i = 0; i < 16 && !name.empty(); ++i) {
        auto f = mats.find(name);
        if (f == mats.end()) break;
        found = true;
        test = test || f->second.test;
        glow = glow || f->second.glow;
        blend = blend || f->second.blend;
        nocull = nocull || f->second.nocull;
        name = f->second.parent;
    }
    l.cut = glow ? 1 : 128;
    l.mode = !found ? 1 : blend ? 2 : test ? 1 : 0;
    l.cull = found && !nocull;
}

struct Look {
    const char* id = "";
    const char* root = "head";
    const char* tex = "";
    const char* geo = "";
    const char* hide = "";
    float yaw = 32;
    float pitch = 24;
    uint32_t tint = 0;
    const char* over = "";
    uint32_t overTint = 0;
    const char* extra = "";
    const char* pose = "";
    bool level = false;
    const char* mat = "";
};

const Look kLooks[] = {
    {.id = "horse", .hide = "muleear*", .level = true},
    {.id = "skeleton_horse", .hide = "muleear*", .level = true},
    {.id = "zombie_horse", .hide = "muleear*", .level = true},
    {.id = "donkey", .hide = "ear*", .level = true},
    {.id = "mule", .hide = "ear*", .level = true},
    {.id = "cat", .tex = "tabby"},
    {.id = "axolotl", .tex = "lucy"},
    {.id = "enderman", .hide = "hat"},
    {.id = "hoglin", .yaw = 24, .pitch = 8},
    {.id = "zoglin", .yaw = 24, .pitch = 8},
    {.id = "goat", .root = "*", .yaw = 40},
    {.id = "frog", .root = "*", .tex = "temperate"},
    {.id = "parrot", .root = "*", .tex = "red_blue"},
    {.id = "elder_guardian", .root = "*", .tex = "elder", .hide = "spike*,tail*", .pose = "eye=0,0,-8.5"},
    {.id = "guardian", .root = "*", .hide = "spike*,tail*", .pose = "eye=0,0,-8.5"},
    {.id = "happy_ghast", .root = "*", .tex = "happy_ghast"},
    {.id = "ghast", .root = "*"},
    {.id = "slime", .root = "*", .extra = "armor,default,outer"},
    {.id = "magma_cube", .root = "*"},
    {.id = "cod", .root = "*", .yaw = 60},
    {.id = "salmon", .root = "*", .yaw = 60},
    {.id = "pufferfish", .root = "*"},
    {.id = "tropicalfish", .root = "*", .yaw = 60, .tint = 0xF9801D, .over = "aPattern1", .overTint = 0xF9FFFE},
    {.id = "tadpole", .root = "*", .yaw = 60},
    {.id = "squid", .root = "*"},
    {.id = "glow_squid", .root = "*"},
    {.id = "dolphin", .root = "*", .yaw = 60},
    {.id = "turtle", .root = "*", .yaw = 45},
    {.id = "phantom", .root = "*", .hide = "wingtip*", .pitch = 30},
    {.id = "bat", .root = "*"},
    {.id = "silverfish", .root = "*", .yaw = 60, .mat = "body_layer"},
    {.id = "endermite", .root = "*", .yaw = 60},
    {.id = "shulker", .root = "*"},
    {.id = "wither", .root = "*"},
    {.id = "vex", .root = "*"},
    {.id = "allay", .root = "*"},
    {.id = "bee", .root = "*"},
    {.id = "breeze", .root = "*"},
    {.id = "armadillo", .root = "*", .yaw = 55},
    {.id = "strider", .root = "*"},
    {.id = "snow_golem", .root = "*", .pose = "arm2=0,0,0,0,180,0"},
};

const Look& LookOf(const std::string& id) {
    static const Look kPlain{};
    for (const Look& l : kLooks)
        if (id == l.id) return l;
    return kPlain;
}

std::string Named(const Json& desc, const char* field, const std::string& key) {
    auto t = desc.find(field);
    if (key.empty() || t == desc.end() || !t->is_object()) return {};
    auto k = t->find(key);
    return k != t->end() && k->is_string() ? k->get<std::string>() : std::string();
}

std::string MaterialOf(const Json& desc, const std::string& key) {
    auto m = desc.find("materials");
    if (m == desc.end() || !m->is_object() || m->empty()) return {};
    std::string name = Named(desc, "materials", key);
    if (name.empty()) name = Named(desc, "materials", "default");
    if (name.empty() && m->begin()->is_string()) name = m->begin()->get<std::string>();
    return name;
}

std::array<int, 3> Engine(const Json& desc) {
    std::array<int, 3> v{0, 0, 0};
    auto e = desc.find("min_engine_version");
    if (e == desc.end() || !e->is_string()) return v;
    size_t part = 0;
    for (char ch : e->get<std::string>()) {
        if (ch == '.') {
            if (++part > 2) break;
        } else if (ch >= '0' && ch <= '9' && v[part] < 100000) {
            v[part] = v[part] * 10 + (ch - '0');
        } else {
            break;
        }
    }
    return v;
}

struct Scene {
    const std::unordered_map<std::string, Source>* index = nullptr;
    const std::unordered_map<std::string, Geometry>* geos = nullptr;
    const Mats* mats = nullptr;
};

bool AddLayer(const Scene& sc, const Look& look, const std::string& geo, const std::string& tex, const std::string& mat, uint32_t tint,
              const std::string& over, uint32_t overTint, std::vector<Layer>& layers, std::vector<Quad>& quads) {
    std::vector<Bone> bones;
    Layer l;
    if (geo.empty() || tex.empty() || !Skeleton(*sc.geos, geo, bones, l.tw, l.th)) return false;
    if (!LoadTexture(*sc.index, tex, l.img) || l.img.w <= 0 || l.img.h <= 0) return false;
    if (l.tw <= 0) l.tw = 64;
    if (l.th <= 0) l.th = l.tw * static_cast<float>(l.img.h) / static_cast<float>(l.img.w);
    l.tint = tint;
    l.overTint = overTint;
    Mode(*sc.mats, mat, l);
    if (!over.empty() && !LoadTexture(*sc.index, over, l.over)) l.over = Image();
    for (const std::string& entry : Split(look.pose, ';')) {
        size_t eq = entry.find('=');
        if (eq == std::string::npos) continue;
        std::string name = Lower(entry.substr(0, eq));
        float v[6] = {};
        const char* at = entry.c_str() + eq + 1;
        for (int i = 0; i < 6 && *at; ++i) {
            char* end = nullptr;
            v[i] = std::strtof(at, &end);
            if (end == at) break;
            at = *end == ',' ? end + 1 : end;
        }
        for (Bone& b : bones)
            if (b.name == name) {
                b.move = {v[0], v[1], v[2]};
                b.rot = b.rot + V3{v[3], v[4], v[5]};
            }
    }
    Pose(bones);
    int root = -1;
    std::string want = Lower(look.root);
    for (size_t i = 0; i < bones.size() && want != "*"; ++i)
        if (bones[i].name == want) root = static_cast<int>(i);
    std::vector<std::string> hide = Split("*saddle*,bridle*,reins*,bit*,bag*,chest*,*rolled_up*,*sleeping*,croaking*,tongue*");
    for (const std::string& h : Split(look.hide)) hide.push_back(Lower(h));
    size_t before = quads.size();
    int layer = static_cast<int>(layers.size());
    for (size_t i = 0; i < bones.size(); ++i)
        if (Shown(bones, static_cast<int>(i), root, hide))
            for (const Json* list : bones[i].cubes) Shapes(bones[i], *list, layer, quads);
    if (quads.size() == before) return false;
    if (look.level && root >= 0) {
        Xf flat;
        for (int i = 0; i < 3; ++i)
            for (int j = 0; j < 3; ++j) flat.m[i][j] = bones[static_cast<size_t>(root)].world.m[j][i];
        for (size_t i = before; i < quads.size(); ++i) {
            Quad& q = quads[i];
            q.p = flat.Dir(q.p);
            q.a = flat.Dir(q.a);
            q.b = flat.Dir(q.b);
            q.n = flat.Dir(q.n);
        }
    }
    layers.push_back(std::move(l));
    return true;
}

void Pumpkin(const Scene& sc, std::vector<Layer>& layers, std::vector<Quad>& quads) {
    int at[3];
    const char* const tex[3] = {"textures/blocks/pumpkin_face_off", "textures/blocks/pumpkin_side", "textures/blocks/pumpkin_top"};
    for (int i = 0; i < 3; ++i) {
        Layer l;
        if (!LoadTexture(*sc.index, tex[i], l.img) || l.img.w <= 0 || l.img.h <= 0) return;
        l.tw = l.th = 16;
        l.mode = 0;
        l.cull = true;
        at[i] = static_cast<int>(layers.size());
        layers.push_back(std::move(l));
    }
    constexpr float r = 5, lo = 20.5f, hi = 30.5f;
    auto add = [&](int tx, V3 p, V3 a, V3 b, V3 n) {
        Quad q;
        q.p = p;
        q.a = a;
        q.b = b;
        q.n = n;
        q.u = q.v = 0;
        q.du = q.dv = 16;
        q.layer = at[tx];
        quads.push_back(q);
    };
    add(0, {r, hi, -r}, {-2 * r, 0, 0}, {0, lo - hi, 0}, {0, 0, -1});
    add(1, {r, hi, r}, {0, 0, -2 * r}, {0, lo - hi, 0}, {1, 0, 0});
    add(1, {-r, hi, -r}, {0, 0, 2 * r}, {0, lo - hi, 0}, {-1, 0, 0});
    add(2, {r, hi, r}, {-2 * r, 0, 0}, {0, 0, -2 * r}, {0, 1, 0});
}

bool MobCell(const Scene& sc, const std::string& id, const Json& desc, Cell& cell) {
    const Look& look = LookOf(id);
    std::string geo = Named(desc, "geometry", look.geo), tex = Named(desc, "textures", look.tex);
    if (geo.empty()) geo = GeometryOf(desc);
    if (tex.empty()) tex = TextureOf(desc);
    std::vector<Layer> layers;
    std::vector<Quad> quads;
    if (!AddLayer(sc, look, geo, tex, MaterialOf(desc, look.mat), look.tint, Named(desc, "textures", look.over), look.overTint, layers, quads))
        return false;
    std::vector<std::string> extra = Split(look.extra);
    if (extra.size() == 3)
        AddLayer(sc, look, Named(desc, "geometry", extra[0]), Named(desc, "textures", extra[1]), MaterialOf(desc, extra[2]), 0, {}, 0, layers,
                 quads);
    if (id == "snow_golem") Pumpkin(sc, layers, quads);
    return Draw(quads, layers, Camera(look.yaw, look.pitch), cell);
}

bool Save(const fs::path& file, const Cell& cell) {
    std::vector<uint8_t> png;
    if (!stbi_write_png_to_func(&Sink, &png, kCell, kCell, 4, cell.data(), kCell * 4) || png.empty()) return false;
    std::ofstream out(file, std::ios::binary | std::ios::trunc);
    return (bool)out.write((const char*)png.data(), (std::streamsize)png.size());
}

std::wstring Wide(const std::string& s) { return std::wstring(s.begin(), s.end()); }

int CountIcons(const fs::path& out) {
    int n = 0;
    std::error_code ec;
    for (fs::directory_iterator it(out, ec), end; !ec && it != end; it.increment(ec))
        if (it->path().extension() == L".png") ++n;
    return n;
}

}

std::wstring GamePacks() {
    wchar_t exe[MAX_PATH * 2] = {};
    DWORD len = GetModuleFileNameW(nullptr, exe, (DWORD)std::size(exe));
    if (!len || len >= std::size(exe)) return {};
    return (fs::path(exe).parent_path() / L"data" / L"resource_packs").wstring();
}

std::string Stamp(const std::string& version, const std::vector<std::string>& mobs, const std::vector<ItemPic>& items,
                  const std::vector<BuildPic>& builds) {
    uint64_t h = 1469598103934665603ull;
    auto mix = [&h](const void* p, size_t n) {
        for (size_t i = 0; i < n; ++i) h = (h ^ ((const uint8_t*)p)[i]) * 1099511628211ull;
    };
    auto str = [&](const std::string& s) { mix(s.data(), s.size() + 1); };
    for (const std::string& m : mobs) str(m);
    for (const ItemPic& i : items) str(i.id), str(i.how);
    for (const BuildPic& b : builds) {
        str(b.id);
        int dims[3] = {b.w, b.h, b.d};
        mix(dims, sizeof(dims));
        if (!b.at.empty()) mix(b.at.data(), b.at.size() * sizeof(b.at[0]));
        if (!b.rgba.empty()) mix(b.rgba.data(), b.rgba.size() * sizeof(b.rgba[0]));
    }
    char buf[32];
    std::snprintf(buf, sizeof(buf), "%016llx", (unsigned long long)h);
    return version + " 4 " + buf;
}

int Make(const std::wstring& outDir, const std::wstring& packDir, const std::vector<std::string>& ids, const std::vector<ItemPic>& items,
         const std::vector<BuildPic>& builds, const std::string& stamp, const std::atomic<bool>& stop) {
    try {
        fs::path out(outDir);
        std::error_code ec;
        fs::path stampFile = out / L"version.txt";
        {
            std::ifstream in(stampFile, std::ios::binary);
            std::string old((std::istreambuf_iterator<char>(in)), {});
            if (!old.empty() && old == stamp) {
                int have = CountIcons(out);
                if (have > 0) return have;
            }
        }
        std::vector<std::pair<std::array<int, 3>, fs::path>> order;
        if (!packDir.empty()) {
            fs::path packs(packDir);
            for (fs::directory_iterator it(packs, ec), end; !ec && it != end; it.increment(ec)) {
                if (!it->is_directory(ec)) continue;
                std::array<int, 3> v = PackVersion(it->path().filename().wstring());
                if (v[0] < 0) continue;
                order.push_back({v, it->path()});
            }
        }
        if (order.empty()) LOG("pictures: no game packs found");
        std::sort(order.begin(), order.end());
        std::unordered_map<std::string, Source> index;
        Maps maps;
        for (const auto& [v, p] : order) {
            if (stop.load()) return 0;
            IndexPack(p, index, maps, stop);
        }
        std::unordered_set<std::string> want(ids.begin(), ids.end());
        std::unordered_map<std::string, std::vector<std::pair<std::string, Json>>> ents;
        std::unordered_map<std::string, Geometry> geos;
        for (const auto& [path, src] : index) {
            if (stop.load()) return 0;
            if (path.size() < 5 || path.compare(path.size() - 5, 5, ".json") != 0) continue;
            if (path.rfind("entity/", 0) == 0) {
                Json j = Parse(ReadSource(src));
                if (!j.is_object()) continue;
                auto ce = j.find("minecraft:client_entity");
                if (ce == j.end() || !ce->is_object()) continue;
                auto d = ce->find("description");
                if (d == ce->end() || !d->is_object()) continue;
                auto id = d->find("identifier");
                if (id == d->end() || !id->is_string()) continue;
                std::string name = id->get<std::string>();
                if (name.rfind("minecraft:", 0) == 0) name = name.substr(10);
                if (want.count(name)) ents[name].push_back({path, *d});
            } else if (path.rfind("models/", 0) == 0) {
                ReadGeometries(ReadSource(src), geos);
            }
        }
        Lookup look;
        look.index = &index;
        ReadMaps(maps, look, stop);
        Mats mats;
        auto matFile = index.find("materials/entity.material");
        if (matFile != index.end()) ReadMats(ReadSource(matFile->second), mats);
        Scene scene;
        scene.index = &index;
        scene.geos = &geos;
        scene.mats = &mats;
        fs::create_directories(out, ec);
        for (fs::directory_iterator it(out, ec), end; !ec && it != end; it.increment(ec))
            if (it->path().extension() == L".png") fs::remove(it->path(), ec);
        int mobs = 0, things = 0, plans = 0;
        for (const std::string& id : ids) {
            if (stop.load()) return 0;
            auto e = ents.find(id);
            if (e == ents.end()) continue;
            auto& defs = e->second;
            std::stable_sort(defs.begin(), defs.end(), [](const auto& a, const auto& b) {
                std::array<int, 3> va = Engine(a.second), vb = Engine(b.second);
                if (va != vb) return va > vb;
                bool oa = a.first.find(".v1") != std::string::npos, ob = b.first.find(".v1") != std::string::npos;
                return oa != ob ? !oa : a.first < b.first;
            });
            Cell cell;
            bool found = false;
            for (const auto& def : defs) {
                try {
                    found = MobCell(scene, id, def.second, cell);
                } catch (...) {
                    found = false;
                }
                if (found) break;
            }
            if (found && Save(out / (L"mob_" + Wide(id) + L".png"), cell)) ++mobs;
        }
        for (const ItemPic& it : items) {
            if (stop.load()) return 0;
            Cell cell;
            bool ok = false;
            try {
                ok = ItemCell(look, it.id, it.how, cell);
            } catch (...) {
                ok = false;
            }
            if (ok && Save(out / (L"item_" + Wide(it.id) + L".png"), cell)) ++things;
        }
        for (const BuildPic& b : builds) {
            if (stop.load()) return 0;
            Cell cell;
            if (BuildCell(b, cell) && Save(out / (L"schem_" + Wide(b.id) + L".png"), cell)) ++plans;
        }
        std::ofstream(stampFile, std::ios::binary | std::ios::trunc) << stamp;
        LOG("pictures: %d of %d mob faces and %d of %d items from the game's own textures, %d of %d builds", mobs, (int)ids.size(), things,
            (int)items.size(), plans, (int)builds.size());
        return mobs + things + plans;
    } catch (...) {
        LOG("pictures: could not be made");
        return 0;
    }
}

}
