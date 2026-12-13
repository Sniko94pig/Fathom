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

bool Wanted(const std::string& path) {
    return path.rfind("entity/", 0) == 0 || path.rfind("models/", 0) == 0 || path.rfind("textures/entity/", 0) == 0;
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

void IndexArchive(const fs::path& file, const std::string& folder, std::unordered_map<std::string, Source>& index) {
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
    }
}

void IndexPack(const fs::path& root, std::unordered_map<std::string, Source>& index, const std::atomic<bool>& stop) {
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
            IndexArchive(it->path(), folder, index);
        } else if (Wanted(r)) {
            index[r] = Source{it->path(), 0, (uint64_t)it->file_size(ec), false};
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

int Make(const std::wstring& outDir, const std::wstring& packDir, const std::vector<std::string>& ids, const std::string& stamp,
         const std::atomic<bool>& stop) {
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
        if (packDir.empty()) return 0;
        fs::path packs(packDir);
        std::vector<std::pair<std::array<int, 3>, fs::path>> order;
        for (fs::directory_iterator it(packs, ec), end; !ec && it != end; it.increment(ec)) {
            if (!it->is_directory(ec)) continue;
            std::array<int, 3> v = PackVersion(it->path().filename().wstring());
            if (v[0] < 0) continue;
            order.push_back({v, it->path()});
        }
        if (order.empty()) {
            LOG("mob icons: no game packs found");
            return 0;
        }
        std::sort(order.begin(), order.end());
        std::unordered_map<std::string, Source> index;
        for (const auto& [v, p] : order) {
            if (stop.load()) return 0;
            IndexPack(p, index, stop);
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
        fs::create_directories(out, ec);
        for (fs::directory_iterator it(out, ec), end; !ec && it != end; it.increment(ec))
            if (it->path().extension() == L".png") fs::remove(it->path(), ec);
        int made = 0;
        for (const std::string& id : ids) {
            if (stop.load()) return 0;
            auto e = ents.find(id);
            if (e == ents.end()) continue;
            auto& defs = e->second;
            std::stable_sort(defs.begin(), defs.end(), [](const auto& a, const auto& b) {
                bool oa = a.first.find(".v1") != std::string::npos, ob = b.first.find(".v1") != std::string::npos;
                return oa != ob ? !oa : a.first < b.first;
            });
            std::vector<uint8_t> cell;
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
            if (found) {
                std::vector<uint8_t> png;
                if (!stbi_write_png_to_func(&Sink, &png, kCell, kCell, 4, cell.data(), kCell * 4) || png.empty()) continue;
                std::wstring name = L"mob_" + std::wstring(id.begin(), id.end()) + L".png";
                std::ofstream file(out / name, std::ios::binary | std::ios::trunc);
                if (file.write((const char*)png.data(), (std::streamsize)png.size())) ++made;
            }
        }
        std::ofstream(stampFile, std::ios::binary | std::ios::trunc) << stamp;
        LOG("mob icons: made %d of %d from the game's own textures", made, (int)ids.size());
        return made;
    } catch (...) {
        LOG("mob icons: could not be made");
        return 0;
    }
}

}
