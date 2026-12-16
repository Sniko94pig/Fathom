#include "launcher/maps.h"
#include "stb_image.h"
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"
#include <windows.h>
#include <algorithm>
#include <atomic>
#include <climits>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <deque>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <mutex>
#include <sstream>
#include <thread>

namespace fs = std::filesystem;

namespace launcher::maps {

namespace {

const int kSubnauticaPicture = 201;
const int kSonsPicture = 202;
const int kSubnautica2Picture = 203;
const int kBorderlands3Pictures = 211;
const int kGtavPicture = 204;
const int kTheForestPicture = 205;
const int kFortnitePicture = 206;

std::thread worker;
std::atomic<bool> stopping{false};
std::atomic<bool> busy{false};
std::mutex lock;
std::deque<Image> ready;
std::string status[Count];

void SetStatus(int g, const std::string& s) {
    std::lock_guard<std::mutex> l(lock);
    status[g] = s;
}

std::string ReadAll(const fs::path& p) {
    std::ifstream in(p, std::ios::binary);
    return std::string((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
}

bool Decode(const void* data, size_t size, Image& img) {
    int w = 0, h = 0, n = 0;
    unsigned char* px = stbi_load_from_memory((const stbi_uc*)data, (int)size, &w, &h, &n, 4);
    if (!px || w <= 0 || h <= 0) {
        if (px) stbi_image_free(px);
        return false;
    }
    img.width = w;
    img.height = h;
    img.rgba.assign(px, px + (size_t)w * h * 4);
    stbi_image_free(px);
    return true;
}

bool LoadBundled(int id, Image& img) {
    HMODULE self = GetModuleHandleW(nullptr);
    HRSRC res = FindResourceW(self, MAKEINTRESOURCEW(id), MAKEINTRESOURCEW(10));
    if (!res) return false;
    HGLOBAL mem = LoadResource(self, res);
    DWORD size = SizeofResource(self, res);
    const void* data = mem ? LockResource(mem) : nullptr;
    return data && size > 64 && Decode(data, size, img);
}

void Sink(void* ctx, void* data, int size) { ((std::string*)ctx)->append((const char*)data, (size_t)size); }

bool SavePng(const fs::path& p, const std::vector<uint8_t>& rgba, int w, int h) {
    std::string png;
    if (!stbi_write_png_to_func(&Sink, &png, w, h, 4, rgba.data(), w * 4) || png.empty()) return false;
    std::error_code ec;
    fs::create_directories(p.parent_path(), ec);
    fs::path tmp = p;
    tmp += L".tmp";
    {
        std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
        if (!out) return false;
        out.write(png.data(), (std::streamsize)png.size());
        if (!out.good()) return false;
    }
    if (!MoveFileExW(tmp.c_str(), p.c_str(), MOVEFILE_REPLACE_EXISTING)) {
        fs::remove(tmp, ec);
        return false;
    }
    return true;
}

void SeaColor(float h, float* c) {
    float d = -h;
    if (d <= 0) {
        float t = std::clamp(-d / 40.0f, 0.0f, 1.0f);
        c[0] = 214 + (96 - 214) * t;
        c[1] = 196 + (134 - 196) * t;
        c[2] = 140 + (84 - 140) * t;
        return;
    }
    static const float stops[][4] = {{0, 120, 214, 214}, {15, 63, 170, 200}, {60, 36, 112, 170}, {200, 22, 66, 128}, {600, 12, 36, 82}, {1500, 6, 18, 46}};
    int i = 0;
    while (i < 4 && d > stops[i + 1][0]) ++i;
    float t = std::clamp((d - stops[i][0]) / (stops[i + 1][0] - stops[i][0]), 0.0f, 1.0f);
    for (int k = 0; k < 3; ++k) c[k] = stops[i][k + 1] + (stops[i + 1][k + 1] - stops[i][k + 1]) * t;
}

bool LoadS1(const fs::path& folder, Image& img) {
    std::string data = ReadAll(folder / L"map.png");
    if (data.empty() || !Decode(data.data(), data.size(), img)) return false;
    std::ifstream in(folder / L"map.txt");
    std::string line;
    int w = 0, h = 0, pts = 0;
    double u[2] = {}, v[2] = {}, x[2] = {}, y[2] = {};
    while (std::getline(in, line)) {
        if (sscanf_s(line.c_str(), "size %d %d", &w, &h) == 2) continue;
        double a, b, c, d;
        if (pts < 2 && sscanf_s(line.c_str(), "point %lf %lf %lf %lf", &a, &b, &c, &d) == 4) {
            u[pts] = a;
            v[pts] = b;
            x[pts] = c;
            y[pts] = d;
            ++pts;
        }
    }
    SetWorld(ScheduleI, 0, 0, 0, 0);
    if (pts == 2 && std::fabs(u[1] - u[0]) > 1 && std::fabs(v[1] - v[0]) > 1) {
        if (w <= 0 || h <= 0) {
            w = img.width;
            h = img.height;
        }
        double sx = (x[1] - x[0]) / (u[1] - u[0]), sy = (y[1] - y[0]) / (v[1] - v[0]);
        double x0 = x[0] - u[0] * sx, x1 = x[0] + (w - u[0]) * sx;
        double top = y[0] - v[0] * sy, bottom = y[0] + (h - v[0]) * sy;
        SetWorld(ScheduleI, (float)x0, (float)-bottom, (float)x1, (float)-top);
    }
    std::ifstream pin(folder / L"places.txt");
    while (std::getline(pin, line) && img.places.size() < 4000) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        std::istringstream ss(line);
        std::string tag, kind;
        double px = 0, py = 0, pz = 0;
        if (!(ss >> tag >> kind >> px >> py >> pz) || tag != "place") continue;
        int k = kind == "yours"      ? 0
                : kind == "forsale"  ? 1
                : kind == "building" ? 2
                : kind == "deaddrop" ? 3
                : kind == "supplier" ? 4
                : kind == "atm"      ? 5
                : kind == "payphone" ? 6
                                     : -1;
        if (k < 0 || !std::isfinite(px) || !std::isfinite(py) || !std::isfinite(pz) || std::fabs(px) > 1e6 || std::fabs(py) > 1e6 ||
            std::fabs(pz) > 1e6)
            continue;
        std::string name;
        std::getline(ss, name);
        size_t a = name.find_first_not_of(" \t");
        name = a == std::string::npos ? std::string() : name.substr(a);
        while (!name.empty() && (name.back() == ' ' || name.back() == '\t')) name.pop_back();
        if (name.size() > 80) {
            size_t cut = 80;
            while (cut > 0 && ((unsigned char)name[cut] & 0xC0) == 0x80) --cut;
            name.resize(cut);
        }
        for (char& ch : name)
            if ((unsigned char)ch < 32) ch = ' ';
        if (name.empty()) {
            static const char* const fallback[7] = {"Your property", "Property for sale", "Building", "Dead drop", "Supplier meetup", "ATM",
                                                    "Pay phone"};
            name = fallback[k];
        }
        img.places.push_back({k, name, (float)px, (float)pz, (float)-py});
    }
    return true;
}

bool ComposeSn2(const fs::path& folder, Image& img) {
    std::error_code ec;
    fs::path best;
    uintmax_t bestSize = 0;
    for (auto it = fs::directory_iterator(folder, ec); !ec && it != fs::directory_iterator(); it.increment(ec)) {
        std::wstring n = it->path().filename().wstring();
        if (n.rfind(L"map_", 0) != 0 || it->path().extension() != L".bin") continue;
        uintmax_t size = it->file_size(ec);
        if (size > bestSize) {
            bestSize = size;
            best = it->path();
        }
    }
    if (best.empty()) return false;
    std::string data = ReadAll(best);
    size_t cells = data.size() / 10;
    if (cells < 16) return false;
    int64_t x0 = INT_MAX, y0 = INT_MAX, x1 = INT_MIN, y1 = INT_MIN;
    for (size_t i = 0; i < cells; ++i) {
        int32_t x, y;
        std::memcpy(&x, data.data() + i * 10, 4);
        std::memcpy(&y, data.data() + i * 10 + 4, 4);
        x0 = std::min<int64_t>(x0, x);
        y0 = std::min<int64_t>(y0, y);
        x1 = std::max<int64_t>(x1, x);
        y1 = std::max<int64_t>(y1, y);
    }
    x0 -= 8;
    y0 -= 8;
    x1 += 8;
    y1 += 8;
    if (x1 - x0 + 1 > 4000 || y1 - y0 + 1 > 4000) return false;
    int cw = (int)(x1 - x0 + 1), ch = (int)(y1 - y0 + 1);
    const float none = -1e9f;
    std::vector<float> g((size_t)cw * ch, none);
    for (size_t i = 0; i < cells; ++i) {
        int32_t x, y;
        int16_t hv;
        std::memcpy(&x, data.data() + i * 10, 4);
        std::memcpy(&y, data.data() + i * 10 + 4, 4);
        std::memcpy(&hv, data.data() + i * 10 + 8, 2);
        g[(size_t)(y - y0) * cw + (x - x0)] = hv / 10.0f;
    }
    for (int pass = 0; pass < 4; ++pass) {
        std::vector<float> next = g;
        for (int y = 1; y < ch - 1; ++y)
            for (int x = 1; x < cw - 1; ++x) {
                if (g[(size_t)y * cw + x] != none) continue;
                float sum = 0;
                int n = 0;
                for (int dy = -1; dy <= 1; ++dy)
                    for (int dx = -1; dx <= 1; ++dx) {
                        float v = g[(size_t)(y + dy) * cw + x + dx];
                        if (v != none) {
                            sum += v;
                            ++n;
                        }
                    }
                if (n >= 5) next[(size_t)y * cw + x] = sum / n;
            }
        g.swap(next);
    }
    auto at = [&](int cx, int cy, float fallback) {
        if (cx < 0 || cy < 0 || cx >= cw || cy >= ch) return fallback;
        float v = g[(size_t)cy * cw + cx];
        return v == none ? fallback : v;
    };
    int ppc = std::max(cw, ch) <= 1000 ? 3 : std::max(cw, ch) <= 1500 ? 2 : 1;
    int W = cw * ppc, H = ch * ppc;
    const float bg[3] = {7, 16, 31};
    img.width = W;
    img.height = H;
    img.rgba.assign((size_t)W * H * 4, 255);
    for (int j = 0; j < H; ++j)
        for (int i = 0; i < W; ++i) {
            float fx = (i + 0.5f) / ppc - 0.5f, fy = (j + 0.5f) / ppc - 0.5f;
            int cx = (int)std::floor(fx), cy = (int)std::floor(fy);
            float tx = fx - cx, ty = fy - cy;
            float v00 = at(cx, cy, none), v10 = at(cx + 1, cy, none), v01 = at(cx, cy + 1, none), v11 = at(cx + 1, cy + 1, none);
            uint8_t* p = img.rgba.data() + ((size_t)j * W + i) * 4;
            int known = (v00 != none) + (v10 != none) + (v01 != none) + (v11 != none);
            if (!known) {
                for (int k = 0; k < 3; ++k) p[k] = (uint8_t)bg[k];
                continue;
            }
            float anyv = v00 != none ? v00 : v10 != none ? v10 : v01 != none ? v01 : v11;
            if (v00 == none) v00 = anyv;
            if (v10 == none) v10 = anyv;
            if (v01 == none) v01 = anyv;
            if (v11 == none) v11 = anyv;
            float hv = (v00 * (1 - tx) + v10 * tx) * (1 - ty) + (v01 * (1 - tx) + v11 * tx) * ty;
            float c[3];
            SeaColor(hv, c);
            float hl = at(cx - 1, cy, hv), hr = at(cx + 1, cy, hv), hu = at(cx, cy - 1, hv), hd = at(cx, cy + 1, hv);
            float shade = std::clamp(1.0f + ((hl - hr) + (hu - hd)) / 32.0f * 0.7f, 0.6f, 1.3f);
            if (std::floor(hv / 50.0f) != std::floor(hr / 50.0f) || std::floor(hv / 50.0f) != std::floor(hd / 50.0f)) shade *= 0.9f;
            float edge = known / 4.0f;
            for (int k = 0; k < 3; ++k) p[k] = (uint8_t)std::clamp(bg[k] + (c[k] * shade - bg[k]) * edge, 0.0f, 255.0f);
        }
    img.partial = true;
    return true;
}

void Push(Image&& img) {
    std::lock_guard<std::mutex> l(lock);
    ready.push_back(std::move(img));
}

void Run(Request r) {
    for (int g = 0; g < Count && !stopping; ++g) {
        if (r.only >= 0 && g != r.only) continue;
        if (g == Borderlands3) {
            int sc = 0;
            Sheets(g, sc);
            for (int s = 0; s < sc && !stopping; ++s) {
                Image one;
                one.game = g;
                one.sheet = s;
                if (!LoadBundled(kBorderlands3Pictures + s, one)) one.note = "The map could not be opened.";
                Clear(one);
                Push(std::move(one));
            }
            continue;
        }
        Image img;
        img.game = g;
        if (g == Subnautica) {
            if (LoadBundled(kSubnauticaPicture, img)) {
                img.note = "The whole map, drawn from Subnautica's world files.";
                std::error_code ec;
                fs::path png = fs::path(r.folder[g]) / L"map.png";
                if (r.found[g] && !fs::exists(png, ec)) SavePng(png, img.rgba, img.width, img.height);
            } else {
                img.note = "The map could not be opened.";
            }
        } else if (g == GrandTheftAutoV) {
            if (LoadBundled(kGtavPicture, img)) img.note = "The whole map of Los Santos and Blaine County, for Story Mode.";
            else img.note = "The map could not be opened.";
        } else if (g == ScheduleI) {
            img.stamp = Stamp(g, r.folder[g]);
            if (!r.found[g]) img.note = "Schedule I is not installed on this PC.";
            else if (LoadS1(r.folder[g], img))
                img.note = img.places.empty() ? "The game's own phone map, saved by the Fathom menu. Start Schedule I with Fathom once and its places, like your properties, the buildings you can go into, dead drops and ATMs, show here."
                                              : "The game's own phone map, saved by the Fathom menu.";
            else img.note = "Inject the Fathom menu into Schedule I once, and the map shows here.";
        } else if (g == TheForest) {
            if (LoadBundled(kTheForestPicture, img)) img.note = "The whole map of The Forest, with every cave.";
            else img.note = "The map could not be opened.";
        } else if (g == Fortnite) {
            if (LoadBundled(kFortnitePicture, img)) img.note = "A map to look at: Fathom has no mods for Fortnite and never touches the game. The island changes often, so yours can look different.";
            else img.note = "The map could not be opened.";
        } else if (g == SonsOfTheForest) {
            if (LoadBundled(kSonsPicture, img)) img.note = "The whole island, drawn from the game's terrain.";
            else img.note = "The map could not be opened.";
        } else if (LoadBundled(kSubnautica2Picture, img)) {
            img.note = "The whole map of Subnautica 2, with the name of every area.";
        } else if (!r.found[g]) {
            img.note = "Subnautica 2 is not installed on this PC.";
        } else {
            SetStatus(g, "Putting the map together");
            if (ComposeSn2(r.folder[g], img))
                img.note = "Only the places you have been to. To draw the rest, open Spawner & Map in the game menu, then Map, and press Scan whole map.";
            else
                img.note = "Nothing is drawn yet. Open Spawner & Map in the game menu, then Map, and press Scan whole map.";
        }
        SetStatus(g, "");
        Clear(img);
        Push(std::move(img));
    }
    busy = false;
}

}

void Start(const Request& r) {
    Stop();
    {
        std::lock_guard<std::mutex> l(lock);
        ready.clear();
        for (std::string& s : status) s.clear();
    }
    stopping = false;
    busy = true;
    worker = std::thread(Run, r);
}

bool Take(Image& out) {
    std::lock_guard<std::mutex> l(lock);
    if (ready.empty()) return false;
    out = std::move(ready.front());
    ready.pop_front();
    return true;
}

std::string Status(int game) {
    std::lock_guard<std::mutex> l(lock);
    return game >= 0 && game < Count ? status[game] : std::string();
}

bool Busy() { return busy.load(); }

void Stop() {
    stopping = true;
    if (worker.joinable()) worker.join();
    busy = false;
}

}
