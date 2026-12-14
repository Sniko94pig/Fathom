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

struct Face {
    int prio = 0;
    float area = 0;
    float tw = 0, th = 0;
    float u = 0, v = 0, w = 0, h = 0;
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
           path.rfind("textures/items/", 0) == 0 || path.rfind("textures/blocks/", 0) == 0 || IsMap(path);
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
        if (!Wanted(path)) continue;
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

void AddCubes(const Json& bone, int prio, const Geometry& g, std::vector<Face>& out) {
    auto cubes = bone.find("cubes");
    if (cubes == bone.end() || !cubes->is_array()) return;
    for (const Json& c : *cubes) {
        if (!c.is_object()) continue;
        auto size = c.find("size");
        if (size == c.end() || !size->is_array() || size->size() != 3 || !Nums(*size, 3)) continue;
        float w = (*size)[0].get<float>(), h = (*size)[1].get<float>(), d = (*size)[2].get<float>();
        Face f;
        auto uv = c.find("uv");
        if (uv == c.end()) continue;
        if (Nums(*uv, 2)) {
            f.u = (*uv)[0].get<float>() + d;
            f.v = (*uv)[1].get<float>() + d;
            f.w = w;
            f.h = h;
        } else if (uv->is_object()) {
            auto n = uv->find("north");
            if (n == uv->end() || !n->is_object()) continue;
            auto a = n->find("uv"), s = n->find("uv_size");
            if (a == n->end() || s == n->end() || !a->is_array() || !s->is_array() || a->size() < 2 || s->size() < 2) continue;
            if (!Nums(*a, 2) || !Nums(*s, 2)) continue;
            f.u = (*a)[0].get<float>();
            f.v = (*a)[1].get<float>();
            f.w = (*s)[0].get<float>();
            f.h = (*s)[1].get<float>();
        } else {
            continue;
        }
        auto inf = c.find("inflate");
        bool inflated = inf != c.end() && inf->is_number() && inf->get<float>() > 0;
        f.prio = prio + (inflated ? 5 : 0);
        f.area = std::fabs(f.w * f.h);
        f.tw = g.tw;
        f.th = g.th;
        out.push_back(f);
    }
}

void Faces(const std::unordered_map<std::string, Geometry>& geos, const std::string& id, int depth, std::vector<Face>& out) {
    auto it = geos.find(id);
    if (it == geos.end() || depth > 6) return;
    const Geometry& g = it->second;
    std::vector<const Json*> heads, others;
    for (const Json& b : g.bones) {
        if (!b.is_object()) continue;
        auto n = b.find("name");
        std::string name = n != b.end() && n->is_string() ? Lower(n->get<std::string>()) : std::string();
        if (name == "head") heads.push_back(&b);
        else if (name.find("head") != std::string::npos) others.push_back(&b);
    }
    for (const Json* b : heads) AddCubes(*b, depth * 2, g, out);
    for (const Json* b : others) AddCubes(*b, 10 + depth * 2, g, out);
    if (!g.parent.empty()) {
        std::vector<Face> up;
        Faces(geos, g.parent, depth + 1, up);
        for (Face& f : up) f.prio += 2;
        out.insert(out.end(), up.begin(), up.end());
    }
    if (depth == 0)
        for (const Json& b : g.bones)
            if (b.is_object()) AddCubes(b, 50, g, out);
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

bool Crop(const Image& img, const Face& f, std::vector<uint8_t>& cell) {
    float sx = f.tw > 0 ? img.w / f.tw : 1.0f, sy = f.th > 0 ? img.h / f.th : 1.0f;
    int x0 = (int)std::lround(f.u * sx), y0 = (int)std::lround(f.v * sy);
    int x1 = (int)std::lround((f.u + f.w) * sx), y1 = (int)std::lround((f.v + f.h) * sy);
    if (x0 < 0 || y0 < 0 || x1 > img.w || y1 > img.h || x1 - x0 < 2 || y1 - y0 < 2) return false;
    int cw = x1 - x0, ch = y1 - y0, solid = 0;
    for (int y = y0; y < y1; ++y)
        for (int x = x0; x < x1; ++x)
            if (img.px[((size_t)y * img.w + x) * 4 + 3] > 0) ++solid;
    if (solid * 10 < cw * ch * 6) return false;
    int s = std::max(cw, ch), ox = (s - cw) / 2, oy = (s - ch) / 2;
    cell.assign((size_t)kCell * kCell * 4, 0);
    for (int y = 0; y < kCell; ++y)
        for (int x = 0; x < kCell; ++x) {
            int qx = x * s / kCell - ox, qy = y * s / kCell - oy;
            if (qx < 0 || qy < 0 || qx >= cw || qy >= ch) continue;
            const uint8_t* src = &img.px[((size_t)(y0 + qy) * img.w + x0 + qx) * 4];
            uint8_t* dst = &cell[((size_t)y * kCell + x) * 4];
            std::memcpy(dst, src, 3);
            dst[3] = src[3] ? 255 : 0;
        }
    return true;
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
        if (img.px[i + 3]) continue;
        img.px[i] = (uint8_t)(img.px[i] * r / 255);
        img.px[i + 1] = (uint8_t)(img.px[i + 1] * g / 255);
        img.px[i + 2] = (uint8_t)(img.px[i + 2] * b / 255);
        img.px[i + 3] = 255;
    }
}

bool Terrain(const Lookup& l, const std::string& key, Image& img) {
    auto e = l.terrain.find(key);
    if (e == l.terrain.end()) return false;
    std::string path, color;
    if (!First(e->second, path, color) || !LoadTexture(*l.index, path, img) || img.w <= 0) return false;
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

std::vector<std::string> Split(const std::string& s) {
    std::vector<std::string> out;
    size_t a = 0;
    while (a <= s.size()) {
        size_t b = s.find(',', a);
        if (b == std::string::npos) b = s.size();
        out.push_back(s.substr(a, b - a));
        a = b + 1;
    }
    return out;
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
    return version + " 2 " + buf;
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
                bool oa = a.first.find(".v1") != std::string::npos, ob = b.first.find(".v1") != std::string::npos;
                return oa != ob ? !oa : a.first < b.first;
            });
            Cell cell;
            bool found = false;
            for (const auto& def : defs) {
                try {
                    std::string tex = TextureOf(def.second), geo = GeometryOf(def.second);
                    if (tex.empty() || geo.empty()) continue;
                    std::vector<Face> faces;
                    Faces(geos, geo, 0, faces);
                    std::stable_sort(faces.begin(), faces.end(),
                                     [](const Face& a, const Face& b) { return a.prio != b.prio ? a.prio < b.prio : a.area > b.area; });
                    Image img;
                    if (faces.empty() || !LoadTexture(index, tex, img)) continue;
                    for (const Face& f : faces)
                        if (Crop(img, f, cell)) {
                            found = true;
                            break;
                        }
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
