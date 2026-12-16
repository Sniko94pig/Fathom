#ifdef FATHOM_LAUNCHER_SHOTS
#include "launcher/art.h"
#include "launcher/games.h"
#include "launcher/home.h"
#include "launcher/soon.h"
#include "launcher/logview.h"
#include "stb_image.h"
#include <cstdlib>
#include <fstream>
#include <chrono>
#include <thread>
#endif
#include "preview/sample.h"
#include "ui/atlas.h"
#include "ui/icons.h"
#include "ui/menu.h"
#include "core/sn1_features.h"
#include "core/sotf_features.h"
#include "core/mc_features.h"
#include "core/ultrakill_features.h"
#include "core/gd_features.h"
#include "core/bl3_features.h"
#include "core/gtav_features.h"
#include "core/cyberpunk_features.h"
#include "core/fnaf1_features.h"
#include "core/gorillatag_features.h"
#include "core/thrillofthefight_features.h"
#include "core/schedule1_features.h"
#include "core/theforest_features.h"
#include "core/mcbe_features.h"
#include "maps/places.h"
#include "maps/sheets.h"
#include "ui/ui.h"
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <functional>
#include <iterator>
#include <string>
#include <vector>

namespace {

struct Canvas {
    int w = 0, h = 0;
    std::vector<float> px;
};

inline float Edge(const ImVec2& a, const ImVec2& b, float x, float y) {
    return (b.x - a.x) * (y - a.y) - (b.y - a.y) * (x - a.x);
}

inline bool Owns(const ImVec2& a, const ImVec2& b) {
    float dx = b.x - a.x, dy = b.y - a.y;
    return dy > 0 || (dy == 0 && dx < 0);
}

void Sample(const ImTextureData* tex, float u, float v, float out[4]) {
    float fx = u * tex->Width - 0.5f, fy = v * tex->Height - 0.5f;
    int x0 = (int)std::floor(fx), y0 = (int)std::floor(fy);
    float tx = fx - x0, ty = fy - y0;
    const unsigned char* pix = (const unsigned char*)tex->Pixels;
    int bpp = tex->BytesPerPixel;
    float acc[4] = {0, 0, 0, 0};
    for (int j = 0; j < 2; ++j)
        for (int i = 0; i < 2; ++i) {
            int x = std::clamp(x0 + i, 0, tex->Width - 1), y = std::clamp(y0 + j, 0, tex->Height - 1);
            float wgt = (i ? tx : 1 - tx) * (j ? ty : 1 - ty);
            const unsigned char* p = pix + (size_t)(y * tex->Width + x) * bpp;
            if (bpp == 4) {
                for (int c = 0; c < 4; ++c) acc[c] += wgt * p[c];
            } else {
                acc[0] += wgt * 255;
                acc[1] += wgt * 255;
                acc[2] += wgt * 255;
                acc[3] += wgt * p[0];
            }
        }
    for (int c = 0; c < 4; ++c) out[c] = acc[c] / 255.0f;
}

void Triangle(Canvas& cv, const ImTextureData* tex, ImDrawVert v0, ImDrawVert v1, ImDrawVert v2, const ImVec4& clip) {
    float area = Edge(v0.pos, v1.pos, v2.pos.x, v2.pos.y);
    if (area == 0) return;
    if (area < 0) {
        std::swap(v1, v2);
        area = -area;
    }
    int x0 = std::max((int)std::floor(std::min({v0.pos.x, v1.pos.x, v2.pos.x})), (int)clip.x);
    int y0 = std::max((int)std::floor(std::min({v0.pos.y, v1.pos.y, v2.pos.y})), (int)clip.y);
    int x1 = std::min((int)std::ceil(std::max({v0.pos.x, v1.pos.x, v2.pos.x})), (int)clip.z);
    int y1 = std::min((int)std::ceil(std::max({v0.pos.y, v1.pos.y, v2.pos.y})), (int)clip.w);
    bool o0 = Owns(v1.pos, v2.pos), o1 = Owns(v2.pos, v0.pos), o2 = Owns(v0.pos, v1.pos);
    float c0[4], c1[4], c2[4];
    for (int c = 0; c < 4; ++c) {
        c0[c] = ((v0.col >> (8 * c)) & 0xFF) / 255.0f;
        c1[c] = ((v1.col >> (8 * c)) & 0xFF) / 255.0f;
        c2[c] = ((v2.col >> (8 * c)) & 0xFF) / 255.0f;
    }
    bool flatUv = v0.uv.x == v1.uv.x && v0.uv.x == v2.uv.x && v0.uv.y == v1.uv.y && v0.uv.y == v2.uv.y;
    float flat[4];
    if (flatUv) Sample(tex, v0.uv.x, v0.uv.y, flat);
    float inv = 1.0f / area;
    for (int y = y0; y < y1; ++y) {
        float py = y + 0.5f;
        for (int x = x0; x < x1; ++x) {
            float pxl = x + 0.5f;
            float w0 = Edge(v1.pos, v2.pos, pxl, py), w1 = Edge(v2.pos, v0.pos, pxl, py), w2 = Edge(v0.pos, v1.pos, pxl, py);
            if (w0 < 0 || w1 < 0 || w2 < 0) continue;
            if ((w0 == 0 && !o0) || (w1 == 0 && !o1) || (w2 == 0 && !o2)) continue;
            w0 *= inv;
            w1 *= inv;
            w2 *= inv;
            float t[4];
            if (flatUv) {
                t[0] = flat[0];
                t[1] = flat[1];
                t[2] = flat[2];
                t[3] = flat[3];
            } else {
                Sample(tex, w0 * v0.uv.x + w1 * v1.uv.x + w2 * v2.uv.x, w0 * v0.uv.y + w1 * v1.uv.y + w2 * v2.uv.y, t);
            }
            float a = (w0 * c0[3] + w1 * c1[3] + w2 * c2[3]) * t[3];
            if (a <= 0) continue;
            float* d = &cv.px[(size_t)(y * cv.w + x) * 3];
            for (int c = 0; c < 3; ++c) {
                float s = (w0 * c0[c] + w1 * c1[c] + w2 * c2[c]) * t[c];
                d[c] = s * a + d[c] * (1 - a);
            }
        }
    }
}

void UpdateTextures(ImDrawData* dd) {
    if (!dd->Textures) return;
    for (ImTextureData* t : *dd->Textures) {
        if (t->Status == ImTextureStatus_WantCreate || t->Status == ImTextureStatus_WantUpdates) {
            t->SetTexID((ImTextureID)(intptr_t)t);
            t->SetStatus(ImTextureStatus_OK);
        } else if (t->Status == ImTextureStatus_WantDestroy && t->UnusedFrames > 0) {
            t->SetTexID(ImTextureID_Invalid);
            t->SetStatus(ImTextureStatus_Destroyed);
        }
    }
}

void Raster(ImDrawData* dd, Canvas& cv) {
    float fs = dd->FramebufferScale.x;
    for (ImDrawList* list : dd->CmdLists) {
        for (const ImDrawCmd& cmd : list->CmdBuffer) {
            if (cmd.UserCallback) continue;
            const ImTextureData* tex = (const ImTextureData*)(intptr_t)cmd.GetTexID();
            if (!tex) continue;
            ImVec4 clip((cmd.ClipRect.x - dd->DisplayPos.x) * fs, (cmd.ClipRect.y - dd->DisplayPos.y) * fs,
                        (cmd.ClipRect.z - dd->DisplayPos.x) * fs, (cmd.ClipRect.w - dd->DisplayPos.y) * fs);
            clip.x = std::max(clip.x, 0.0f);
            clip.y = std::max(clip.y, 0.0f);
            clip.z = std::min(clip.z, (float)cv.w);
            clip.w = std::min(clip.w, (float)cv.h);
            if (clip.z <= clip.x || clip.w <= clip.y) continue;
            const ImDrawIdx* idx = list->IdxBuffer.Data + cmd.IdxOffset;
            const ImDrawVert* vtx = list->VtxBuffer.Data + cmd.VtxOffset;
            for (unsigned i = 0; i + 2 < cmd.ElemCount; i += 3) {
                ImDrawVert a = vtx[idx[i]], b = vtx[idx[i + 1]], c = vtx[idx[i + 2]];
                for (ImDrawVert* v : {&a, &b, &c}) {
                    v->pos.x = (v->pos.x - dd->DisplayPos.x) * fs;
                    v->pos.y = (v->pos.y - dd->DisplayPos.y) * fs;
                }
                Triangle(cv, tex, a, b, c, clip);
            }
        }
    }
}

bool SavePng(const Canvas& cv, const std::string& path) {
    std::vector<unsigned char> out((size_t)cv.w * cv.h * 3);
    for (size_t i = 0; i < out.size(); ++i) out[i] = (unsigned char)std::clamp(cv.px[i] * 255.0f + 0.5f, 0.0f, 255.0f);
    return stbi_write_png(path.c_str(), cv.w, cv.h, 3, out.data(), cv.w * 3) != 0;
}

struct Shot {
    const char* name;
    std::function<void(core::Model&, ui::Menu&)> setup;
    ImVec2 mouse;
    std::function<void(core::Model&, ui::Menu&, int)> during;
};

}

#ifdef FATHOM_LAUNCHER_SHOTS
void LoadShotCovers(launcher::Home& home);

void LoadShotArt(launcher::Home& home, const std::string& outDir) {
    size_t set = 0;
    if (getenv_s(&set, nullptr, 0, "FATHOM_SHOT_ART") == 0 && set > 0) {
        LoadShotCovers(home);
        return;
    }
    static std::vector<std::pair<long long, launcher::Art>> loaded;
    static bool done = false;
    if (!done) {
        done = true;
        std::vector<std::pair<int, int>> wanted;
        for (const auto& g : launcher::Games()) wanted.push_back({g.appId, launcher::art::Capsule});
        for (const auto& g : launcher::Games()) wanted.push_back({g.appId, launcher::art::Hero});
        std::wstring dir(outDir.begin(), outDir.end());
        launcher::art::Start(wanted, dir + L"/art_cache");
        size_t got = 0;
        for (int wait = 0; wait < 600 && got < wanted.size(); ++wait) {
            launcher::art::Image img;
            bool any = false;
            while (launcher::art::Take(img)) {
                any = true;
                ++got;
                if (img.width <= 0) {
                    home.artMissing[launcher::ArtKey(img.appId, img.kind)] = true;
                    continue;
                }
                ImTextureData* t = IM_NEW(ImTextureData)();
                t->Format = ImTextureFormat_RGBA32;
                t->Width = img.width;
                t->Height = img.height;
                t->BytesPerPixel = 4;
                t->Pixels = (unsigned char*)IM_ALLOC(img.rgba.size());
                std::memcpy(t->Pixels, img.rgba.data(), img.rgba.size());
                loaded.push_back({launcher::ArtKey(img.appId, img.kind), {(ImTextureID)(intptr_t)t, (float)img.width, (float)img.height}});
            }
            if (!any) std::this_thread::sleep_for(std::chrono::milliseconds(100));
        }
        launcher::art::Stop();
    }
    for (const auto& [k, a] : loaded) home.art[k] = a;
}

void LoadShotPicture(const std::string& path, launcher::MapPic& pic, const char* note, bool partial, int game = -1) {
    int w = 0, h = 0, n = 0;
    unsigned char* px = stbi_load(path.c_str(), &w, &h, &n, 4);
    pic.loaded = true;
    pic.note = note;
    pic.partial = partial;
    if (!px) return;
    pic.bg = IM_COL32(px[0], px[1], px[2], 255);
    launcher::maps::Image img;
    img.game = game;
    img.partial = partial;
    img.width = w;
    img.height = h;
    img.rgba.assign(px, px + (size_t)w * h * 4);
    stbi_image_free(px);
    launcher::maps::Clear(img);
    ImTextureData* t = IM_NEW(ImTextureData)();
    t->Format = ImTextureFormat_RGBA32;
    t->Width = w;
    t->Height = h;
    t->BytesPerPixel = 4;
    t->Pixels = (unsigned char*)IM_ALLOC((size_t)w * h * 4);
    std::memcpy(t->Pixels, img.rgba.data(), (size_t)w * h * 4);
    pic.tex = (ImTextureID)(intptr_t)t;
    pic.w = (float)w;
    pic.h = (float)h;
}

void LoadShotCovers(launcher::Home& home) {
    static std::unordered_map<long long, launcher::Art> loaded;
    static bool done = false;
    if (!done) {
        done = true;
        char* dir = nullptr;
        size_t len = 0;
        if (_dupenv_s(&dir, &len, "FATHOM_SHOT_ART") || !dir) return;
        std::string base = dir;
        free(dir);
        std::vector<int> ids = {launcher::art::kFortnite};
        for (const launcher::GameDef& g : launcher::Games()) ids.push_back(g.appId);
        for (int id : ids) {
            std::string path = base + "/" + (id == launcher::art::kFortnite ? "fortnite_icon.img" : std::to_string(id) + "_capsule.jpg");
            int w = 0, h = 0, n = 0;
            unsigned char* px = stbi_load(path.c_str(), &w, &h, &n, 4);
            if (!px) continue;
            ImTextureData* t = IM_NEW(ImTextureData)();
            t->Format = ImTextureFormat_RGBA32;
            t->Width = w;
            t->Height = h;
            t->BytesPerPixel = 4;
            t->Pixels = (unsigned char*)IM_ALLOC((size_t)w * h * 4);
            std::memcpy(t->Pixels, px, (size_t)w * h * 4);
            stbi_image_free(px);
            launcher::Art a;
            a.tex = (ImTextureID)(intptr_t)t;
            a.w = (float)w;
            a.h = (float)h;
            loaded[launcher::ArtKey(id, launcher::art::Capsule)] = a;
        }
    }
    for (const auto& [k, a] : loaded) home.art[k] = a;
}

void LoadShotMaps(launcher::Home& home) {
    static launcher::MapPic pics[launcher::maps::Count];
    static std::vector<launcher::MapPic> sheets;
    static bool done = false;
    if (!done) {
        done = true;
        int sc = 0;
        const launcher::maps::Sheet* list = launcher::maps::Sheets(launcher::maps::Borderlands3, sc);
        sheets.resize(sc);
        for (int s = 0; s < sc; ++s) LoadShotPicture(std::string("games/Borderlands 3/src/maps/") + list[s].file, sheets[s], "", false, launcher::maps::Borderlands3);
        if (sc > 0) pics[launcher::maps::Borderlands3] = sheets[0];
        LoadShotPicture("assets/maps/subnautica.jpg", pics[0], "The whole map, drawn from Subnautica's world files.", false, launcher::maps::Subnautica);
        LoadShotPicture("assets/maps/sonsoftheforest.jpg", pics[2], "The whole island, drawn from the game's terrain.", false, launcher::maps::SonsOfTheForest);
        LoadShotPicture("assets/maps/subnautica2.jpg", pics[1], "The whole map of Subnautica 2, with the name of every area.", false, launcher::maps::Subnautica2);
        LoadShotPicture("assets/maps/theforest.jpg", pics[launcher::maps::TheForest], "The whole map of The Forest, with every cave.", false, launcher::maps::TheForest);
        LoadShotPicture("assets/maps/fortnite.jpg", pics[launcher::maps::Fortnite], "A map to look at: Fathom has no mods for Fortnite and never touches the game. The island changes often, so yours can look different.", false, launcher::maps::Fortnite);
        LoadShotPicture("games/Grand Theft Auto V/src/map/map.png", pics[launcher::maps::GrandTheftAutoV], "The whole map of Los Santos and Blaine County, for Story Mode.", false, launcher::maps::GrandTheftAutoV);
    }
    for (int g = 0; g < launcher::maps::Count; ++g) home.mapPics[g] = pics[g];
    home.mapSheets[launcher::maps::Borderlands3] = sheets;
    LoadShotCovers(home);
}
#endif

void Live(core::Model& m, std::initializer_list<const char*> ons, std::initializer_list<std::pair<const char*, float>> values) {
    m.inWorld = true;
    for (core::Feature& f : m.features) f.available = true;
    for (const char* id : ons)
        if (core::Feature* f = m.find(id)) core::SetFeature(m, *f, true);
    for (const auto& [id, v] : values)
        if (core::Feature* f = m.find(id)) core::SetValue(m, *f, v);
}

std::function<void(core::Model&, ui::Menu&, int)> Toasts(const char* a, const char* b) {
    return [a, b](core::Model&, ui::Menu& u, int f) {
        if (f == 60) u.Notify(a, ICON_CHECK);
        if (f == 75) u.Notify(b, ICON_CHECK);
    };
}

void FillShotSheets(core::Model& m, int here) {
    static std::vector<core::MapSheet> sheets;
    if (sheets.empty()) {
        for (const bl3map::SheetInfo& s : bl3map::kSheets) {
            core::MapSheet ms;
            ms.name = s.name;
            ms.note = s.note;
            ms.dlc = s.dlc;
            int w = 0, h = 0, n = 0;
            std::string path = std::string("games/Borderlands 3/src/maps/") + s.file;
            unsigned char* px = stbi_load(path.c_str(), &w, &h, &n, 4);
            if (px) {
                ImTextureData* t = IM_NEW(ImTextureData)();
                t->Format = ImTextureFormat_RGBA32;
                t->Width = w;
                t->Height = h;
                t->BytesPerPixel = 4;
                t->Pixels = (unsigned char*)IM_ALLOC((size_t)w * h * 4);
                std::memcpy(t->Pixels, px, (size_t)w * h * 4);
                stbi_image_free(px);
                ms.texture = (uint64_t)(intptr_t)t;
                ms.w = w;
                ms.h = h;
            } else {
                ms.failed = true;
            }
            sheets.push_back(ms);
        }
    }
    static const char* icons[] = {PIC_SIGNPOST, PIC_BOSS, PIC_PERSON, PIC_CHEST, PIC_GEM, PIC_DATABOX, PIC_ALIEN, PIC_SIGNAL};
    m.mapSheets = sheets;
    m.sheetKinds.clear();
    for (int k = 0; k < bl3map::KindCount; ++k) {
        core::SheetKind sk;
        sk.name = bl3map::kKinds[k].name;
        sk.icon = icons[k];
        sk.r = bl3map::kKinds[k].r;
        sk.g = bl3map::kKinds[k].g;
        sk.b = bl3map::kKinds[k].b;
        m.sheetKinds.push_back(sk);
    }
    m.sheetSpots.clear();
    for (const bl3map::Spot& s : bl3map::kSpots)
        for (int i = 0; i < (int)std::size(bl3map::kSheets); ++i) {
            if (std::strcmp(bl3map::kSheets[i].file, s.sheet) != 0) continue;
            core::SheetSpot sp;
            sp.sheet = i;
            sp.kind = s.kind;
            sp.name = s.name;
            sp.note = s.note;
            sp.u = s.u;
            sp.v = s.v;
            m.sheetSpots.push_back(sp);
            break;
        }
    m.mapSheetHere = here >= 0 ? 0 : -1;
    m.mapSpotHere = here;
}

void GtavShotMap(core::Model& m) {
    struct P { const char* name; float x, y; const char* icon; bool home; };
    static const P ps[] = {
        {"Ammu-Nation Pillbox Hill", 20, 1110, PIC_GUN, false},
        {"Ammu-Nation Sandy Shores", 1693, -3760, PIC_GUN, false},
        {"Ammu-Nation Paleto Bay", -330, -6080, PIC_GUN, false},
        {"Michael's house", -815, -178, PIC_HOUSE, true},
        {"Franklin's house", 7, -536, PIC_HOUSE, true},
        {"Trevor's trailer", 1974, -3815, PIC_HOUSE, true},
        {"Los Santos International Airport", -1037, 2737, PIC_PLANE, false},
        {"Mount Chiliad", 501, -5604, PIC_MOUNTAIN, false},
        {"Vanilla Unicorn", 128, 1290, "\xee\x8b\xa3", false},
        {"Del Perro Pier", -1600, 1050, PIC_ANCHOR, false},
    };
    m.places.clear();
    m.markers.clear();
    for (const P& q : ps) {
        core::Location l;
        l.name = q.name;
        l.x = q.x;
        l.y = q.y;
        l.icon = q.icon;
        m.places.push_back(l);
        core::Marker k;
        k.type = q.home ? core::MarkerType::Base : core::MarkerType::Place;
        k.name = q.name;
        k.x = q.x;
        k.y = q.y;
        k.icon = q.icon;
        m.markers.push_back(k);
    }
    core::Marker me;
    me.type = core::MarkerType::Player;
    me.x = -200;
    me.y = 600;
    m.markers.push_back(me);
    m.mapDrawn = true;
    m.mapWords.chips = {"Vehicles", "Houses", "Waypoint", "Places"};
    m.mapWords.empty = "Click anywhere to teleport";
    m.mapWords.search = "Search places";
    m.mapWords.photos = "";
    m.mapWords.photosMore = "";
}

std::function<void(core::Model&, ui::Menu&, int)> Clicks(std::vector<ImVec2> at) {
    return [at](core::Model&, ui::Menu&, int f) {
        for (size_t i = 0; i < at.size(); ++i) {
            int k = 4 + (int)i * 12;
            if (f == k) ImGui::GetIO().AddMousePosEvent(at[i].x, at[i].y);
            if (f == k + 1) ImGui::GetIO().AddMouseButtonEvent(0, true);
            if (f == k + 2) ImGui::GetIO().AddMouseButtonEvent(0, false);
        }
    };
}

#ifdef FATHOM_LAUNCHER_SHOTS
void ShowcaseApp(ui::Menu& u, int index, std::function<void(launcher::Home&)> prep) {
    static launcher::Home home;
    home.game = -1;
    home.mapGame = -1;
    LoadShotMaps(home);
    prep(home);
    static int page = 0;
    page = index;
    u.embedded = true;
    u.showGameTabs = false;
    u.homePage = [] {
        home.mine = page == 1;
        home.maps = page == 2;
        home.help = page == 3;
        home.Draw();
    };
    u.homeName = "Games";
    u.homeIcon = ICON_LAYERS;
    u.homeTabs = {{"My games", ICON_GAMEPAD_2}, {"Maps", ICON_MAP}, {"Help", ICON_CIRCLE_HELP}};
    u.homeIndex = index;
    u.onHome = true;
}
#endif

int main(int argc, char** argv) {
    std::string outDir = argc > 1 ? argv[1] : ".";
    float density = argc > 2 ? (float)std::atof(argv[2]) : 2.0f;
    float menuScale = argc > 3 ? (float)std::atof(argv[3]) : 1.0f;
    ImVec2 display(1120, 720);
    bool fill = false;
    {
        char* v = nullptr;
        size_t len = 0;
        int sw = 0, sh = 0;
        if (!_dupenv_s(&v, &len, "FATHOM_SHOT_SIZE") && v) {
            if (sscanf_s(v, "%dx%d", &sw, &sh) == 2 && sw >= 640 && sh >= 400) {
                display = ImVec2((float)sw, (float)sh);
                fill = true;
            }
            free(v);
        }
    }

    auto on = [](core::Model& m, const char* id) { core::SetFeature(m, *m.find(id), true); };

    std::vector<Shot> shots = {
        {"1-survival",
         [&](core::Model& m, ui::Menu& u) {
             on(m, "godmode");
             on(m, "infinite_oxygen");
             on(m, "unlimited_battery");
             core::SetValue(m, *m.find("player_speed"), 2.0f);
             m.find("stable_temperature")->available = false;
         },
         ImVec2(520, 220),
         [](core::Model&, ui::Menu& u, int f) {
             if (f == 60) u.Notify("Godmode on", ICON_CHECK);
             if (f == 75) u.Notify("Infinite oxygen on", ICON_CHECK);
         }},
        {"2-biomods", [&](core::Model& m, ui::Menu& u) {
             u.tab = core::Tab::Biomods;
             on(m, "zero_cooldowns");
         }, ImVec2(900, 260), nullptr},
        {"3-crafting-confirm",
         [&](core::Model& m, ui::Menu& u) {
             u.tab = core::Tab::Crafting;
             on(m, "instant_craft");
             u.Ask("Are you sure?", "Unlock all blueprints cannot be undone. Your save files are backed up first.", "Yes, do it", [] {});
         },
         ImVec2(700, 420), nullptr},
        {"4-world", [&](core::Model& m, ui::Menu& u) {
             u.tab = core::Tab::World;
             on(m, "esp");
             on(m, "vehicle_hull");
             core::SetValue(m, *m.find("game_speed"), 1.5f);
         }, ImVec2(0, 0), nullptr},
        {"5-spawner", [](core::Model&, ui::Menu& u) { u.tab = core::Tab::Spawner; }, ImVec2(470, 318),
         [](core::Model&, ui::Menu&, int f) {
             ImGuiIO& io = ImGui::GetIO();
             if (f == 40) io.AddMouseButtonEvent(0, true);
             if (f == 42) io.AddMouseButtonEvent(0, false);
             if (f == 50) io.AddMousePosEvent(480, 392);
         }},
        {"6-map", [](core::Model&, ui::Menu& u) {
             u.tab = core::Tab::Spawner;
             u.spawnSub = 1;
         }, ImVec2(528, 421), nullptr},
        {"6b-map-scan", [](core::Model& m, ui::Menu& u) {
             u.tab = core::Tab::Spawner;
             u.spawnSub = 1;
             if (m.mapScan) m.mapScan(true);
         }, ImVec2(0, 0), nullptr},
        {"7-basehub", [](core::Model& m, ui::Menu& u) {
             u.tab = core::Tab::BaseHub;
             m.ghostActive = true;
             m.ghostName = "Deep lab";
         }, ImVec2(0, 0), nullptr},
        {"9-legit", [](core::Model& m, ui::Menu& u) {
             u.tab = core::Tab::Legit;
             m.legit = true;
         }, ImVec2(0, 0), nullptr},
#ifdef FATHOM_LAUNCHER_SHOTS
        {"12-launcher-games", [&](core::Model&, ui::Menu& u) {
             static launcher::Home home;
             LoadShotArt(home, outDir);
             home.game = -1;
             u.showGameTabs = false;
             u.homePage = [] { home.Draw(); };
             u.homeName = "Games";
             u.homeIcon = ICON_LAYERS;
             u.onHome = true;
         }, ImVec2(470, 230), nullptr},
        {"76-launcher-games-az", [&](core::Model&, ui::Menu& u) {
             static launcher::Home home;
             LoadShotArt(home, outDir);
             home.game = -1;
             home.sortLocal = 1;
             u.showGameTabs = false;
             u.homePage = [] { home.Draw(); };
             u.homeName = "Games";
             u.homeIcon = ICON_LAYERS;
             u.onHome = true;
         }, ImVec2(470, 230), nullptr},
        {"77-launcher-games-favorites", [&](core::Model&, ui::Menu& u) {
             static launcher::Home home;
             LoadShotArt(home, outDir);
             home.game = -1;
             home.sortLocal = 5;
             home.favLocal = {"dyinglight", "geometrydash"};
             u.showGameTabs = false;
             u.homePage = [] { home.Draw(); };
             u.homeName = "Games";
             u.homeIcon = ICON_LAYERS;
             u.onHome = true;
         }, ImVec2(470, 230), nullptr},
        {"29-launcher-mine", [&](core::Model&, ui::Menu& u) {
             static launcher::Home home;
             LoadShotArt(home, outDir);
             home.game = -1;
             home.installed.assign(launcher::Games().size(), false);
             for (const char* id : {"subnautica2", "sonsoftheforest", "borderlands3"}) home.installed[launcher::FindGame(id)] = true;
             u.showGameTabs = false;
             u.homePage = [] {
                 home.mine = true;
                 home.Draw();
             };
             u.homeName = "Games";
             u.homeIcon = ICON_LAYERS;
             u.homeTabs = {{"My games", ICON_GAMEPAD_2}};
             u.homeIndex = 1;
             u.onHome = true;
         }, ImVec2(0, 0), nullptr},
        {"39-launcher-maps", [&](core::Model&, ui::Menu& u) {
             static launcher::Home home;
             home.game = -1;
             home.mapGame = -1;
             LoadShotMaps(home);
             u.showGameTabs = false;
             u.homePage = [] {
                 home.maps = true;
                 home.Draw();
             };
             u.homeName = "Games";
             u.homeIcon = ICON_LAYERS;
             u.homeTabs = {{"My games", ICON_GAMEPAD_2}, {"Maps", ICON_MAP}};
             u.homeIndex = 2;
             u.onHome = true;
         }, ImVec2(0, 0), nullptr},
        {"53-launcher-bl3-maps", [&](core::Model&, ui::Menu& u) {
             static launcher::Home home;
             home.game = -1;
             home.mapGame = launcher::maps::Borderlands3;
             home.mapSheet[launcher::maps::Borderlands3] = 0;
             home.mapPick[launcher::maps::Borderlands3] = 1;
             LoadShotMaps(home);
             u.showGameTabs = false;
             u.homePage = [] {
                 home.maps = true;
                 home.Draw();
             };
             u.homeName = "Games";
             u.homeIcon = ICON_LAYERS;
             u.homeTabs = {{"My games", ICON_GAMEPAD_2}, {"Maps", ICON_MAP}};
             u.homeIndex = 2;
             u.onHome = true;
         }, ImVec2(700, 300), nullptr},
        {"78-launcher-gtav-maps", [&](core::Model&, ui::Menu& u) {
             static launcher::Home home;
             home.game = -1;
             home.mapGame = launcher::maps::GrandTheftAutoV;
             LoadShotMaps(home);
             u.showGameTabs = false;
             u.homePage = [] {
                 home.maps = true;
                 home.Draw();
             };
             u.homeName = "Games";
             u.homeIcon = ICON_LAYERS;
             u.homeTabs = {{"My games", ICON_GAMEPAD_2}, {"Maps", ICON_MAP}};
             u.homeIndex = 2;
             u.onHome = true;
         }, ImVec2(700, 300), nullptr},
        {"55-launcher-map-card", [&](core::Model&, ui::Menu& u) {
             static launcher::Home home;
             home.game = -1;
             home.mapGame = launcher::maps::Subnautica;
             home.mapPick[launcher::maps::Subnautica] = 5;
             LoadShotMaps(home);
             u.showGameTabs = false;
             u.homePage = [] {
                 home.maps = true;
                 home.Draw();
             };
             u.homeName = "Games";
             u.homeIcon = ICON_LAYERS;
             u.homeTabs = {{"My games", ICON_GAMEPAD_2}, {"Maps", ICON_MAP}};
             u.homeIndex = 2;
             u.onHome = true;
         }, ImVec2(5, 5), nullptr},
        {"56-launcher-map-card-solo", [&](core::Model&, ui::Menu& u) {
             static launcher::Home home;
             home.game = -1;
             home.mapGame = launcher::maps::SonsOfTheForest;
             home.mapPick[launcher::maps::SonsOfTheForest] = 3;
             home.mapSolo[launcher::maps::SonsOfTheForest] = true;
             LoadShotMaps(home);
             u.showGameTabs = false;
             u.homePage = [] {
                 home.maps = true;
                 home.Draw();
             };
             u.homeName = "Games";
             u.homeIcon = ICON_LAYERS;
             u.homeTabs = {{"My games", ICON_GAMEPAD_2}, {"Maps", ICON_MAP}};
             u.homeIndex = 2;
             u.onHome = true;
         }, ImVec2(5, 5), nullptr},
        {"54-launcher-bl3-pick", [&](core::Model&, ui::Menu& u) {
             static launcher::Home home;
             home.game = -1;
             home.mapGame = launcher::maps::Borderlands3;
             home.mapSheet[launcher::maps::Borderlands3] = 6;
             home.mapSheetOpen = true;
             LoadShotMaps(home);
             u.showGameTabs = false;
             u.homePage = [] {
                 home.maps = true;
                 home.Draw();
             };
             u.homeName = "Games";
             u.homeIcon = ICON_LAYERS;
             u.homeTabs = {{"My games", ICON_GAMEPAD_2}, {"Maps", ICON_MAP}};
             u.homeIndex = 2;
             u.onHome = true;
         }, ImVec2(470, 330), nullptr},
        {"46-launcher-help", [&](core::Model&, ui::Menu& u) {
             static launcher::Home home;
             home.game = -1;
             home.helpOpen = 1;
             u.showGameTabs = false;
             u.homePage = [] {
                 home.help = true;
                 home.Draw();
             };
             u.homeName = "Games";
             u.homeIcon = ICON_LAYERS;
             u.homeTabs = {{"My games", ICON_GAMEPAD_2}, {"Maps", ICON_MAP}, {"Help", ICON_CIRCLE_HELP}};
             u.homeIndex = 3;
             u.onHome = true;
         }, ImVec2(0, 0), nullptr},
        {"41-launcher-map-subnautica", [&](core::Model&, ui::Menu& u) {
             static launcher::Home home;
             home.game = -1;
             char* zoom = nullptr;
             size_t len = 0;
             int gi = 0;
             _dupenv_s(&zoom, &len, "FATHOM_SHOT_GAME");
             if (zoom) {
                 gi = std::clamp(std::atoi(zoom), 0, launcher::maps::Count - 1);
                 std::free(zoom);
             }
             home.mapGame = gi;
             LoadShotMaps(home);
             _dupenv_s(&zoom, &len, "FATHOM_SHOT_ZOOM");
             if (zoom) {
                 home.mapZoom[gi] = (float)std::atof(zoom);
                 std::free(zoom);
             }
             home.mapPick[gi] = 5;
             home.mapCx[gi] = gi == 0 ? 0.49f : 0.5f;
             home.mapCy[gi] = gi == 0 ? 0.43f : 0.5f;
             u.showGameTabs = false;
             u.homePage = [] {
                 home.maps = true;
                 home.Draw();
             };
             u.homeName = "Games";
             u.homeIcon = ICON_LAYERS;
             u.homeTabs = {{"My games", ICON_GAMEPAD_2}, {"Maps", ICON_MAP}};
             u.homeIndex = 2;
             u.onHome = true;
         }, ImVec2(0, 0), nullptr},
        {"42-launcher-map-sotf", [&](core::Model&, ui::Menu& u) {
             static launcher::Home home;
             home.game = -1;
             home.mapGame = 2;
             LoadShotMaps(home);
             home.mapHidden[2][4] = true;
             home.mapSearch = "";
             u.showGameTabs = false;
             u.homePage = [] {
                 home.maps = true;
                 home.Draw();
             };
             u.homeName = "Games";
             u.homeIcon = ICON_LAYERS;
             u.homeTabs = {{"My games", ICON_GAMEPAD_2}, {"Maps", ICON_MAP}};
             u.homeIndex = 2;
             u.onHome = true;
         }, ImVec2(0, 0), nullptr},
        {"13-launcher-subnautica", [&](core::Model&, ui::Menu& u) {
             static launcher::Home home;
             LoadShotArt(home, outDir);
             home.game = 0;
             u.backName = "All games";
             u.onBack = [] {};
             u.homeName = "Subnautica 2";
             u.homePage = [] { home.Draw(); };
             u.homeIcon = ICON_PLAY;
             u.onHome = true;
         }, ImVec2(0, 0), nullptr},
        {"14-launcher-wide", [&](core::Model&, ui::Menu& u) {
             static launcher::Home home;
             LoadShotArt(home, outDir);
             home.game = -1;
             u.embedded = true;
             u.showGameTabs = false;
             u.homePage = [] { home.Draw(); };
             u.homeName = "Games";
             u.homeIcon = ICON_LAYERS;
             u.onHome = true;
         }, ImVec2(0, 0), nullptr},
        {"15-launcher-settings", [&](core::Model&, ui::Menu& u) {
             static launcher::Home home;
             static ui::Loader loader;
             loader.version = FATHOM_VERSION;
             loader.updateText = "You have the newest version";
             loader.gameFound = true;
             loader.s.accent = 1;
             loader.checkUpdates = [] {};
             loader.openHome = [] {};
             loader.openBackups = [] {};
             loader.openGame = [] {};
             loader.refreshArt = [] {};
             loader.backupSaves = [] { return std::string(); };
             loader.listBackups = [] {
                 std::vector<ui::BackupEntry> v;
                 auto add = [&v](const char* game, const char* when, const char* note, const char* size, const wchar_t* path, bool picked) {
                     ui::BackupEntry e;
                     e.game = game;
                     e.when = when;
                     e.note = note;
                     e.size = size;
                     e.path = path;
                     e.picked = picked;
                     v.push_back(e);
                 };
                 add("Sons of the Forest", "21 Nov 2026, 22:14", "", "48.2 MB", L"a", false);
                 add("Sons of the Forest", "20 Nov 2026, 18:02", "Before a revive", "47.9 MB", L"b", true);
                 add("Subnautica", "22 Nov 2026, 01:12", "", "6.4 MB", L"c", false);
                 add("Subnautica 2", "21 Nov 2026, 23:40", "", "12.8 MB", L"d", true);
                 add("Subnautica 2", "19 Nov 2026, 16:05", "", "12.1 MB", L"e", false);
                 return v;
             };
             loader.recycleBackups = [](const std::vector<std::wstring>&) { return 0; };
             loader.scanOldBuilds = [](std::string& size) {
                 size = "889.4 MB";
                 return 27;
             };
             loader.deleteOldBuilds = [] { return 0; };
             ui::T().accent = ui::AccentColor(loader.s.accent);
             u.embedded = true;
             u.showGameTabs = false;
             u.loader = &loader;
             u.homePage = [] { home.Draw(); };
             u.homeName = "Games";
             u.homeIcon = ICON_LAYERS;
             u.onHome = false;
             u.tab = core::Tab::Settings;
         }, ImVec2(0, 0), nullptr},
        {"16-launcher-sn1", [&](core::Model& m, ui::Menu& u) {
             static launcher::Home home;
             LoadShotArt(home, outDir);
             m = core::Model();
             sn1::BuildFeatures(m);
             home.game = launcher::FindGame("subnautica");
             u.embedded = true;
             u.backName = "All games";
             u.onBack = [] {};
             u.homeName = "Subnautica";
             u.homePage = [] { home.Draw(); };
             u.homeIcon = ICON_PLAY;
             u.onHome = true;
         }, ImVec2(0, 0), nullptr},
        {"21-launcher-log", [&](core::Model& m, ui::Menu& u) {
             static launcher::Home home;
             static launcher::LogView view;
             m = core::Model();
             sn1::BuildFeatures(m);
             home.game = launcher::FindGame("subnautica");
             std::string file = outDir + "/fathom.log";
             {
                 std::ofstream f(file, std::ios::binary | std::ios::trunc);
                 f << "[14:02:11.204] fathom starting\n"
                      "[14:02:11.209] game folder found\n"
                      "[14:02:11.388] waiting for the game to finish loading\n"
                      "[14:02:13.902] script runtime attached\n"
                      "[14:02:13.941] classes resolved: Player, Survival, LiveMixin, Oxygen\n"
                      "[14:02:14.012] could not find class Exosuit, Prawn Suit cheats are off\n"
                      "[14:02:14.120] render hook ready (DirectX 11)\n"
                      "[14:02:14.121] settings loaded from settings.json\n"
                      "[14:02:31.560] godmode on\n"
                      "[14:02:35.017] unlimited food on\n"
                      "[14:02:40.733] refill oxygen\n"
                      "[14:03:02.418] settings reloaded from the app\n";
             }
             view.Open(std::wstring(file.begin(), file.end()), "Subnautica");
             u.embedded = true;
             u.backName = "All games";
             u.onBack = [] {};
             u.homeName = "Subnautica";
             u.homePage = [] { home.Draw(); view.Draw(); };
             u.homeIcon = ICON_PLAY;
             u.onHome = true;
         }, ImVec2(0, 0), nullptr},
        {"22-launcher-sotf", [&](core::Model& m, ui::Menu& u) {
             static launcher::Home home;
             LoadShotArt(home, outDir);
             m = core::Model();
             sotf::BuildFeatures(m);
             home.game = launcher::FindGame("sonsoftheforest");
             u.embedded = true;
             u.backName = "All games";
             u.onBack = [] {};
             u.homeName = "Sons of the Forest";
             u.homePage = [] { home.Draw(); };
             u.homeIcon = ICON_PLAY;
             u.onHome = true;
         }, ImVec2(0, 0), nullptr},
        {"40-launcher-ultrakill", [&](core::Model& m, ui::Menu& u) {
             static launcher::Home home;
             LoadShotArt(home, outDir);
             m = core::Model();
             uk::BuildFeatures(m);
             home.game = launcher::FindGame("ultrakill");
             u.embedded = true;
             u.backName = "All games";
             u.onBack = [] {};
             u.homeName = "ULTRAKILL";
             u.homePage = [] { home.Draw(); };
             u.homeIcon = ICON_PLAY;
             u.onHome = true;
         }, ImVec2(0, 0), nullptr},
        {"48-launcher-geometrydash", [&](core::Model& m, ui::Menu& u) {
             static launcher::Home home;
             LoadShotArt(home, outDir);
             m = core::Model();
             gd::BuildFeatures(m);
             home.game = launcher::FindGame("geometrydash");
             u.embedded = true;
             u.backName = "All games";
             u.onBack = [] {};
             u.homeName = "Geometry Dash";
             u.homePage = [] { home.Draw(); };
             u.homeIcon = ICON_PLAY;
             u.onHome = true;
         }, ImVec2(0, 0), nullptr},
        {"49-launcher-borderlands3", [&](core::Model& m, ui::Menu& u) {
             static launcher::Home home;
             LoadShotArt(home, outDir);
             m = core::Model();
             bl3::BuildFeatures(m);
             home.game = launcher::FindGame("borderlands3");
             u.embedded = true;
             u.backName = "All games";
             u.onBack = [] {};
             u.homeName = "Borderlands 3";
             u.homePage = [] { home.Draw(); };
             u.homeIcon = ICON_PLAY;
             u.onHome = true;
         }, ImVec2(0, 0), nullptr},
        {"57-launcher-gtav", [&](core::Model& m, ui::Menu& u) {
             static launcher::Home home;
             LoadShotArt(home, outDir);
             m = core::Model();
             gtav::BuildFeatures(m);
             home.game = launcher::FindGame("gtav");
             u.embedded = true;
             u.backName = "All games";
             u.onBack = [] {};
             u.homeName = "Grand Theft Auto V";
             u.homePage = [] { home.Draw(); };
             u.homeIcon = ICON_PLAY;
             u.onHome = true;
         }, ImVec2(0, 0), nullptr},
        {"79-launcher-gtav-live", [&](core::Model& m, ui::Menu& u) {
             static launcher::Home home;
             LoadShotArt(home, outDir);
             m = core::Model();
             gtav::BuildFeatures(m);
             Live(m, {"god_mode", "police_blind", "unlimited_stamina"}, {{"walk_speed", 2.5f}});
             home.game = launcher::FindGame("gtav");
             home.gtavState = inject::GameState::Injected;
             home.liveLinked = true;
             u.embedded = true;
             u.remote = true;
             u.backName = "All games";
             u.onBack = [] {};
             u.homeName = "Grand Theft Auto V";
             u.homePage = [] { home.Draw(); };
             u.homeIcon = ICON_PLAY;
             u.onHome = false;
             u.tab = core::Tab::Survival;
             u.status = "Linked to the game";
             u.statusGood = true;
         }, ImVec2(0, 0), nullptr},
        {"81-launcher-gtav-live-giver", [&](core::Model& m, ui::Menu& u) {
             static launcher::Home home;
             LoadShotArt(home, outDir);
             m = core::Model();
             gtav::BuildFeatures(m);
             Live(m, {}, {});
             m.categories = {"Pistols", "SMGs", "Rifles", "Shotguns", "Throwables", "Gear", "Food"};
             m.items = {{"pistol", "Pistol", "Pistols"},
                        {"heavy_pistol", "Heavy Pistol", "Pistols"},
                        {"ap_pistol", "AP Pistol", "Pistols"},
                        {"micro_smg", "Micro SMG", "SMGs"},
                        {"assault_rifle", "Assault Rifle", "Rifles"},
                        {"carbine", "Carbine Rifle", "Rifles"},
                        {"pump_shotgun", "Pump Shotgun", "Shotguns"},
                        {"sawnoff", "Sawed-Off Shotgun", "Shotguns"},
                        {"grenade", "Grenade", "Throwables"},
                        {"sticky_bomb", "Sticky Bomb", "Throwables"},
                        {"parachute", "Parachute", "Gear"},
                        {"armor", "Body Armor", "Gear"},
                        {"candy", "Candy bar", "Food"}};
             static launcher::MapPic pics;
             if (!pics.loaded) LoadShotPicture("games/Grand Theft Auto V/src/map/icons.png", pics, "", false);
             if (pics.tex && pics.w > 0 && pics.h > 0) {
                 static const std::pair<const char*, int> cells[] = {{"pistol", 0},        {"heavy_pistol", 1}, {"ap_pistol", 2},    {"micro_smg", 7},
                                                                     {"assault_rifle", 16}, {"carbine", 17},     {"pump_shotgun", 11}, {"sawnoff", 12},
                                                                     {"grenade", 29},      {"sticky_bomb", 30}, {"parachute", 56},   {"armor", 62},
                                                                     {"candy", 63}};
                 m.iconTexture = (uint64_t)pics.tex;
                 for (const auto& [id, i] : cells) {
                     float x = (float)((i % 10) * 64), y = (float)((i / 10) * 64);
                     m.icons[id] = {(x + 0.5f) / pics.w, (y + 0.5f) / pics.h, (x + 63.5f) / pics.w, (y + 63.5f) / pics.h};
                 }
             }
             m.spawn = [](const core::Item&, int) {};
             home.game = launcher::FindGame("gtav");
             home.gtavState = inject::GameState::Injected;
             home.liveLinked = true;
             u.embedded = true;
             u.remote = true;
             u.backName = "All games";
             u.onBack = [] {};
             u.homeName = "Grand Theft Auto V";
             u.homePage = [] { home.Draw(); };
             u.homeIcon = ICON_PLAY;
             u.onHome = false;
             u.tab = core::Tab::Crafting;
             u.page = "add_items";
             u.status = "Linked to the game";
             u.statusGood = true;
         }, ImVec2(0, 0), nullptr},
        {"82-launcher-gtav-live-map", [&](core::Model& m, ui::Menu& u) {
             static launcher::Home home;
             LoadShotArt(home, outDir);
             LoadShotMaps(home);
             m = core::Model();
             gtav::BuildFeatures(m);
             Live(m, {}, {});
             const launcher::MapPic& pic = home.mapPics[launcher::maps::GrandTheftAutoV];
             m.mapDrawn = true;
             m.mapTexture = (uint64_t)pic.tex;
             m.mapMinX = -4839.6f;
             m.mapMaxX = 5409.6f;
             m.mapMinY = -8263.0f;
             m.mapMaxY = 5027.0f;
             m.mapWords.chips = {"Vehicles", "Houses", "Waypoint", "Places"};
             m.mapWords.empty = "Click anywhere to teleport";
             m.mapWords.search = "Search places";
             m.mapWords.photos = "";
             m.mapWords.photosMore = "";
             struct P {
                 const char* name;
                 const char* icon;
                 float x, y, z;
                 bool home;
             };
             static const P places[] = {{"Franklin's house", PIC_HOUSE, 10.9f, 545.7f, 175.4f, true},
                                        {"Los Santos airport", PIC_PLANE, -1034.6f, -2733.6f, 13.8f, false},
                                        {"Sandy Shores airfield", PIC_PLANE, 1747.0f, 3273.7f, 41.1f, false},
                                        {"Fort Zancudo", PIC_MILITARY, -2047.4f, 3132.1f, 32.8f, false},
                                        {"Del Perro Pier", PIC_ANCHOR, -1850.1f, -1231.7f, 13.0f, false},
                                        {"Paleto Bay pier", PIC_ANCHOR, -275.5f, 6635.8f, 7.4f, false},
                                        {"Bolingbroke Penitentiary", PIC_PRISON, 1845.9f, 2585.9f, 45.7f, false},
                                        {"Legion Square", PIC_MONUMENT, 195.2f, -933.8f, 0.0f, false},
                                        {"Police station, Mission Row", PIC_POLICE, 425.1f, -979.5f, 30.7f, false}};
             m.places.clear();
             m.markers.clear();
             core::Marker me;
             me.type = core::MarkerType::Player;
             me.name = "You";
             me.x = 210.0f;
             me.y = -820.0f;
             me.yaw = -0.6f;
             m.markers.push_back(me);
             core::Marker car;
             car.type = core::MarkerType::Vehicle;
             car.name = "Your car";
             car.x = 340.0f;
             car.y = -320.0f;
             m.markers.push_back(car);
             for (const P& p : places) {
                 m.places.push_back({p.name, p.x, -p.y, p.z, p.icon});
                 core::Marker k;
                 k.type = p.home ? core::MarkerType::Base : core::MarkerType::Place;
                 k.name = p.name;
                 k.x = p.x;
                 k.y = -p.y;
                 k.z = p.z;
                 k.icon = p.icon;
                 m.markers.push_back(k);
             }
             m.teleport = [](float, float, float, bool) {};
             m.undoTeleport = [] {};
             m.canUndoTeleport = true;
             home.game = launcher::FindGame("gtav");
             home.gtavState = inject::GameState::Injected;
             home.liveLinked = true;
             u.embedded = true;
             u.remote = true;
             u.backName = "All games";
             u.onBack = [] {};
             u.homeName = "Grand Theft Auto V";
             u.homePage = [] { home.Draw(); };
             u.homeIcon = ICON_PLAY;
             u.onHome = false;
             u.tab = core::Tab::World;
             u.page = "map";
             u.status = "Linked to the game";
             u.statusGood = true;
         }, ImVec2(0, 0), nullptr},
        {"83-launcher-gtav-giver-offline", [&](core::Model& m, ui::Menu& u) {
             static launcher::Home home;
             LoadShotArt(home, outDir);
             m = core::Model();
             gtav::BuildFeatures(m);
             home.game = launcher::FindGame("gtav");
             u.embedded = true;
             u.backName = "All games";
             u.onBack = [] {};
             u.homeName = "Grand Theft Auto V";
             u.homePage = [] { home.Draw(); };
             u.homeIcon = ICON_PLAY;
             u.onHome = false;
             u.tab = core::Tab::Crafting;
             u.page = "add_items";
             u.status = "Game not running";
             u.statusGood = false;
         }, ImVec2(0, 0), nullptr},
        {"84-launcher-sn2-live-hub", [&](core::Model& m, ui::Menu& u) {
             static launcher::Home home;
             LoadShotArt(home, outDir);
             Live(m, {}, {});
             m.previewBase = nullptr;
             m.ghostActive = false;
             home.game = 0;
             home.state = inject::GameState::Injected;
             home.liveLinked = true;
             u.embedded = true;
             u.remote = true;
             u.backName = "All games";
             u.onBack = [] {};
             u.homeName = "Subnautica 2";
             u.homePage = [] { home.Draw(); };
             u.homeIcon = ICON_PLAY;
             u.onHome = false;
             u.tab = core::Tab::BaseHub;
             u.status = "Linked to the game";
             u.statusGood = true;
         }, ImVec2(0, 0), nullptr},
        {"85-launcher-sn2-live-legit", [&](core::Model& m, ui::Menu& u) {
             static launcher::Home home;
             LoadShotArt(home, outDir);
             Live(m, {}, {});
             m.progressStats = {{"Blueprints", 34, 120}, {"Locations", 6, 18}, {"Scans", 51, 140}};
             m.progressStage = "Tier 1";
             m.progressLoaded = true;
             m.progress[0] = {{"bp_knife", "Survival knife", "Fabricator", "", true, false, 0, 0, 0, 1},
                              {"bp_seaglide", "Seaglide", "Needs 2 more fragments", "", false, false, 0, 0, 0, 2},
                              {"bp_habitat", "Habitat builder", "Fabricator", "", false, false, 0, 0, 0, 3},
                              {"bp_tank", "High capacity tank", "Needs 1 more fragment", "", false, false, 0, 0, 0, 4},
                              {"bp_fins", "Ultra glide fins", "Modification station", "", false, false, 0, 0, 0, 5},
                              {"bp_battery", "Battery", "Fabricator", "", true, false, 0, 0, 0, 6}};
             m.progressAction = [](int, const core::ProgressEntry&) {};
             home.game = 0;
             home.state = inject::GameState::Injected;
             home.liveLinked = true;
             u.embedded = true;
             u.remote = true;
             u.backName = "All games";
             u.onBack = [] {};
             u.homeName = "Subnautica 2";
             u.homePage = [] { home.Draw(); };
             u.homeIcon = ICON_PLAY;
             u.onHome = false;
             u.tab = core::Tab::Legit;
             u.status = "Linked to the game";
             u.statusGood = true;
         }, ImVec2(0, 0), nullptr},
        {"86-launcher-gtav-live-missions", [&](core::Model& m, ui::Menu& u) {
             static launcher::Home home;
             LoadShotArt(home, outDir);
             m = core::Model();
             gtav::BuildFeatures(m);
             Live(m, {}, {});
             m.progress[0] = {{"1", "Michael", "Rockford Hills", "", false, true, -812.0f, -176.0f, 37.0f, 420},
                              {"2", "Franklin", "Strawberry", "", false, true, -14.0f, 1450.0f, 29.0f, 900},
                              {"3", "Lester", "Murrieta Heights", "", false, true, 1273.0f, 1720.0f, 54.0f, 1700}};
             m.progress[1] = {{"4", "Stranger", "Vinewood Hills", "", false, true, 140.0f, -580.0f, 90.0f, 650}};
             m.progress[3] = {{"5", "Golf", "Richman", "", false, true, -1370.0f, -60.0f, 52.0f, 1200},
                              {"6", "Tennis", "Vespucci Beach", "", false, true, -1250.0f, 1600.0f, 4.0f, 1900}};
             m.progressStats = {{"Story", 3, 6}, {"Strangers and Freaks", 1, 6}, {"Heists", 0, 6}, {"Activities", 2, 6}};
             m.progressLoaded = true;
             m.progressAction = [](int, const core::ProgressEntry&) {};
             core::Marker me;
             me.type = core::MarkerType::Player;
             me.name = "You";
             me.x = 210.0f;
             me.y = -820.0f;
             m.markers.push_back(me);
             home.game = launcher::FindGame("gtav");
             home.gtavState = inject::GameState::Injected;
             home.liveLinked = true;
             u.embedded = true;
             u.remote = true;
             u.backName = "All games";
             u.onBack = [] {};
             u.homeName = "Grand Theft Auto V";
             u.homePage = [] { home.Draw(); };
             u.homeIcon = ICON_PLAY;
             u.onHome = false;
             u.tab = core::Tab::Legit;
             u.status = "Linked to the game";
             u.statusGood = true;
         }, ImVec2(0, 0), nullptr},
        {"87-launcher-doom-building", [&](core::Model& m, ui::Menu& u) {
             static launcher::Home home;
             LoadShotArt(home, outDir);
             m = core::Model();
             for (const launcher::SoonMenu& s : launcher::SoonMenus())
                 if (std::strcmp(s.id, "doom") == 0) s.build(m);
             home.game = launcher::FindGame("doom");
             u.embedded = true;
             u.backName = "All games";
             u.onBack = [] {};
             u.homeName = "DOOM + DOOM II";
             u.homePage = [] { home.Draw(); };
             u.homeIcon = ICON_PLAY;
             u.onHome = false;
             u.tab = core::Tab::Survival;
             u.status = "Being built";
             u.statusGood = false;
         }, ImVec2(0, 0), nullptr},
        {"100-launcher-mcbe", [&](core::Model& m, ui::Menu& u) {
             static launcher::Home home;
             LoadShotArt(home, outDir);
             m = core::Model();
             mcbe::BuildFeatures(m);
             home.game = launcher::FindGame("minecraftbedrock");
             u.embedded = true;
             u.backName = "All games";
             u.onBack = [] {};
             u.homeName = "Minecraft: Bedrock Edition";
             u.homePage = [] { home.Draw(); };
             u.homeIcon = ICON_PLAY;
             u.onHome = false;
             u.tab = core::Tab::Survival;
             u.status = "Game not running";
             u.statusGood = false;
         }, ImVec2(0, 0), nullptr},
        {"101-launcher-mcbe-building", [&](core::Model& m, ui::Menu& u) {
             static launcher::Home home;
             LoadShotArt(home, outDir);
             m = core::Model();
             mcbe::BuildFeatures(m);
             Live(m, {"brush"}, {});
             home.game = launcher::FindGame("minecraftbedrock");
             u.embedded = true;
             u.backName = "All games";
             u.onBack = [] {};
             u.homeName = "Minecraft: Bedrock Edition";
             u.homePage = [] { home.Draw(); };
             u.homeIcon = ICON_PLAY;
             u.onHome = false;
             u.tab = core::Tab::BaseHub;
             u.status = "Game not running";
             u.statusGood = false;
         }, ImVec2(320, 150), nullptr},
        {"104-launcher-mcbe-schematics", [&](core::Model& m, ui::Menu& u) {
             static launcher::Home home;
             LoadShotArt(home, outDir);
             m = core::Model();
             mcbe::BuildFeatures(m);
             Live(m, {"brush"}, {});
             home.game = launcher::FindGame("minecraftbedrock");
             u.embedded = true;
             u.backName = "All games";
             u.onBack = [] {};
             u.homeName = "Minecraft: Bedrock Edition";
             u.homePage = [] { home.Draw(); };
             u.homeIcon = ICON_PLAY;
             u.onHome = false;
             u.tab = core::Tab::BaseHub;
             u.page = "set_schematics";
             u.status = "Game not running";
             u.statusGood = false;
         }, ImVec2(0, 0), nullptr},
        {"105-launcher-mcbe-brush", [&](core::Model& m, ui::Menu& u) {
             static launcher::Home home;
             LoadShotArt(home, outDir);
             m = core::Model();
             mcbe::BuildFeatures(m);
             Live(m, {"brush"}, {});
             home.game = launcher::FindGame("minecraftbedrock");
             u.embedded = true;
             u.backName = "All games";
             u.onBack = [] {};
             u.homeName = "Minecraft: Bedrock Edition";
             u.homePage = [] { home.Draw(); };
             u.homeIcon = ICON_PLAY;
             u.onHome = false;
             u.tab = core::Tab::BaseHub;
             u.page = "set_brush";
             u.status = "Game not running";
             u.statusGood = false;
         }, ImVec2(0, 0), nullptr},
        {"88-launcher-schedule1-home", [&](core::Model& m, ui::Menu& u) {
             static launcher::Home home;
             LoadShotArt(home, outDir);
             m = core::Model();
             schedule1::BuildFeatures(m);
             Live(m, {}, {});
             home.game = launcher::FindGame("schedule1");
             home.installed.assign(launcher::Games().size(), false);
             home.installedWith.assign(launcher::Games().size(), nullptr);
             home.installed[home.game] = true;
             home.installedWith[home.game] = "Installed with Steam";
             home.s1Paths.found = true;
             home.s1Paths.win64 = L"C:\\Program Files (x86)\\Steam\\steamapps\\common\\Schedule I";
             home.s1Paths.folder = L"C:\\Fathom\\Schedule I";
             home.s1Paths.dll = home.s1Paths.folder + L"\\fathom_schedule1.dll";
             home.s1Paths.settings = home.s1Paths.folder + L"\\settings.json";
             home.s1Paths.log = home.s1Paths.folder + L"\\fathom.log";
             home.canUnload = true;
             home.inGameMenu = true;
             home.s1State = inject::GameState::Injected;
             home.liveLinked = true;
             u.embedded = true;
             u.remote = true;
             u.backName = "All games";
             u.onBack = [] {};
             u.homeName = "Schedule I";
             u.homePage = [] { home.Draw(); };
             u.homeIcon = ICON_PLAY;
             u.onHome = true;
             u.status = "Linked to the game";
             u.statusGood = true;
         }, ImVec2(0, 0), nullptr},
        {"98-launcher-schedule1-player", [&](core::Model& m, ui::Menu& u) {
             static launcher::Home home;
             LoadShotArt(home, outDir);
             m = core::Model();
             schedule1::BuildFeatures(m);
             Live(m, {"god_mode", "unlimited_stamina"}, {});
             home.game = launcher::FindGame("schedule1");
             home.s1State = inject::GameState::Injected;
             home.liveLinked = true;
             u.embedded = true;
             u.remote = true;
             u.backName = "All games";
             u.onBack = [] {};
             u.homeName = "Schedule I";
             u.homePage = [] { home.Draw(); };
             u.homeIcon = ICON_PLAY;
             u.onHome = false;
             u.tab = core::Tab::Survival;
             u.status = "Linked to the game";
             u.statusGood = true;
         }, ImVec2(0, 0), nullptr},
        {"102-launcher-theforest-home", [&](core::Model& m, ui::Menu& u) {
             static launcher::Home home;
             LoadShotArt(home, outDir);
             m = core::Model();
             theforest::BuildFeatures(m);
             Live(m, {}, {});
             home.game = launcher::FindGame("theforest");
             home.installed.assign(launcher::Games().size(), false);
             home.installedWith.assign(launcher::Games().size(), nullptr);
             home.installed[home.game] = true;
             home.installedWith[home.game] = "Installed with Steam";
             home.forestPaths.found = true;
             home.forestPaths.win64 = L"C:\\Program Files (x86)\\Steam\\steamapps\\common\\The Forest";
             home.forestPaths.folder = L"C:\\Fathom\\The Forest";
             home.forestPaths.dll = home.forestPaths.folder + L"\\fathom_theforest.dll";
             home.forestPaths.settings = home.forestPaths.folder + L"\\settings.json";
             home.forestPaths.log = home.forestPaths.folder + L"\\fathom.log";
             home.canUnload = true;
             home.inGameMenu = true;
             home.forestState = inject::GameState::Injected;
             home.liveLinked = true;
             u.embedded = true;
             u.remote = true;
             u.backName = "All games";
             u.onBack = [] {};
             u.homeName = "The Forest";
             u.homePage = [] { home.Draw(); };
             u.homeIcon = ICON_PLAY;
             u.onHome = true;
             u.status = "Linked to the game";
             u.statusGood = true;
         }, ImVec2(0, 0), nullptr},
        {"103-launcher-theforest-combat", [&](core::Model& m, ui::Menu& u) {
             static launcher::Home home;
             LoadShotArt(home, outDir);
             m = core::Model();
             theforest::BuildFeatures(m);
             Live(m, {"unlimited_ammo", "one_hit_kill"}, {});
             home.game = launcher::FindGame("theforest");
             home.forestState = inject::GameState::Injected;
             home.liveLinked = true;
             u.embedded = true;
             u.remote = true;
             u.backName = "All games";
             u.onBack = [] {};
             u.homeName = "The Forest";
             u.homePage = [] { home.Draw(); };
             u.homeIcon = ICON_PLAY;
             u.onHome = false;
             u.tab = core::Tab::Biomods;
             u.status = "Linked to the game";
             u.statusGood = true;
         }, ImVec2(0, 0), nullptr},
        {"106-launcher-theforest-settings", [&](core::Model& m, ui::Menu& u) {
             static launcher::Home home;
             LoadShotArt(home, outDir);
             m = core::Model();
             theforest::BuildFeatures(m);
             Live(m, {"unlimited_ammo", "one_hit_kill"}, {});
             home.game = launcher::FindGame("theforest");
             home.forestState = inject::GameState::Injected;
             home.liveLinked = true;
             u.embedded = true;
             u.remote = true;
             u.backName = "All games";
             u.onBack = [] {};
             u.homeName = "The Forest";
             u.homePage = [] { home.Draw(); };
             u.homeIcon = ICON_PLAY;
             u.onHome = false;
             u.tab = core::Tab::Settings;
             static ui::Loader shotLoader;
             u.loader = &shotLoader;
             u.showGameTabs = true;
             u.status = "Linked to the game";
             u.statusGood = true;
         }, ImVec2(0, 0), nullptr},
        {"107-launcher-theforest-unselected", [&](core::Model& m, ui::Menu& u) {
             static launcher::Home home;
             LoadShotArt(home, outDir);
             m = core::Model();
             theforest::BuildFeatures(m);
             Live(m, {}, {});
             m.unselected = true;
             m.heldCount = 5;
             home.game = launcher::FindGame("theforest");
             home.forestState = inject::GameState::Injected;
             home.liveLinked = true;
             u.embedded = true;
             u.remote = true;
             u.backName = "All games";
             u.onBack = [] {};
             u.homeName = "The Forest";
             u.homePage = [] { home.Draw(); };
             u.homeIcon = ICON_PLAY;
             u.onHome = false;
             u.tab = core::Tab::Settings;
             static ui::Loader shotLoader;
             u.loader = &shotLoader;
             u.showGameTabs = true;
             u.status = "Linked to the game";
             u.statusGood = true;
         }, ImVec2(0, 0), nullptr},
        {"89-launcher-fnaf1", [&](core::Model& m, ui::Menu& u) {
             static launcher::Home home;
             LoadShotArt(home, outDir);
             m = core::Model();
             fnaf1::BuildFeatures(m);
             home.game = launcher::FindGame("fnaf1");
             u.embedded = true;
             u.backName = "All games";
             u.onBack = [] {};
             u.homeName = "Five Nights at Freddy's";
             u.homePage = [] { home.Draw(); };
             u.homeIcon = ICON_PLAY;
             u.onHome = true;
             u.status = "Game not running";
             u.statusGood = false;
         }, ImVec2(0, 0), nullptr},
        {"90-launcher-fnaf1-office", [&](core::Model& m, ui::Menu& u) {
             static launcher::Home home;
             LoadShotArt(home, outDir);
             m = core::Model();
             fnaf1::BuildFeatures(m);
             Live(m, {}, {});
             home.game = launcher::FindGame("fnaf1");
             home.fnafState = inject::GameState::Injected;
             home.liveLinked = true;
             u.embedded = true;
             u.remote = true;
             u.backName = "All games";
             u.onBack = [] {};
             u.homeName = "Five Nights at Freddy's";
             u.homePage = [] { home.Draw(); };
             u.homeIcon = ICON_PLAY;
             u.onHome = false;
             u.tab = core::Tab::Survival;
             u.status = "Linked to the game";
             u.statusGood = true;
         }, ImVec2(0, 0), nullptr},
        {"91-launcher-gorillatag", [&](core::Model& m, ui::Menu& u) {
             static launcher::Home home;
             LoadShotArt(home, outDir);
             m = core::Model();
             gorillatag::BuildFeatures(m);
             Live(m, {"wall_climb", "no_slip"}, {{"player_speed", 1.3f}});
             home.game = launcher::FindGame("gorillatag");
             home.gtState = inject::GameState::Injected;
             home.liveLinked = true;
             u.embedded = true;
             u.remote = true;
             u.backName = "All games";
             u.onBack = [] {};
             u.homeName = "Gorilla Tag";
             u.homePage = [] { home.Draw(); };
             u.homeIcon = ICON_PLAY;
             u.onHome = false;
             u.tab = core::Tab::Survival;
             u.status = "Linked to the game";
             u.statusGood = true;
         }, ImVec2(0, 0), nullptr},
        {"92-launcher-gorillatag-esp", [&](core::Model& m, ui::Menu& u) {
             static launcher::Home home;
             LoadShotArt(home, outDir);
             m = core::Model();
             gorillatag::BuildFeatures(m);
             Live(m, {"esp", "gamemode", "sor"}, {});
             home.game = launcher::FindGame("gorillatag");
             home.gtState = inject::GameState::Injected;
             home.liveLinked = true;
             u.embedded = true;
             u.remote = true;
             u.backName = "All games";
             u.onBack = [] {};
             u.homeName = "Gorilla Tag";
             u.homePage = [] { home.Draw(); };
             u.homeIcon = ICON_PLAY;
             u.onHome = false;
             u.tab = core::Tab::World;
             u.status = "Linked to the game";
             u.statusGood = true;
         }, ImVec2(0, 0), nullptr},
        {"93-launcher-gorillatag-players", [&](core::Model& m, ui::Menu& u) {
             static launcher::Home home;
             LoadShotArt(home, outDir);
             m = core::Model();
             gorillatag::BuildFeatures(m);
             Live(m, {}, {});
             home.game = launcher::FindGame("gorillatag");
             home.gtState = inject::GameState::Injected;
             home.liveLinked = true;
             u.embedded = true;
             u.remote = true;
             u.backName = "All games";
             u.onBack = [] {};
             u.homeName = "Gorilla Tag";
             u.homePage = [] { home.Draw(); };
             u.homeIcon = ICON_PLAY;
             u.onHome = false;
             u.tab = core::Tab::BaseHub;
             u.status = "Linked to the game";
             u.statusGood = true;
         }, ImVec2(0, 0), nullptr},
        {"94-launcher-gorillatag-meta", [&](core::Model& m, ui::Menu& u) {
             static launcher::Home home;
             LoadShotArt(home, outDir);
             m = core::Model();
             gorillatag::BuildFeatures(m);
             Live(m, {}, {});
             home.game = launcher::FindGame("gorillatag");
             home.installed.assign(launcher::Games().size(), false);
             home.installedWith.assign(launcher::Games().size(), nullptr);
             home.installed[home.game] = true;
             home.installedWith[home.game] = "Installed with the Meta Horizon app";
             home.gtPaths.found = true;
             home.gtPaths.win64 = L"C:\\Program Files\\Meta Horizon\\Software\\Software\\another-axiom-gorilla-tag";
             home.gtPaths.folder = L"C:\\Fathom\\Gorilla Tag";
             home.gtPaths.dll = home.gtPaths.folder + L"\\fathom_gorillatag.dll";
             home.gtPaths.settings = home.gtPaths.folder + L"\\settings.json";
             home.gtPaths.log = home.gtPaths.folder + L"\\fathom.log";
             home.gtState = inject::GameState::Injected;
             home.liveLinked = true;
             home.canUnload = true;
             home.inGameMenu = false;
             u.embedded = true;
             u.remote = true;
             u.backName = "All games";
             u.onBack = [] {};
             u.homeName = "Gorilla Tag";
             u.homePage = [] { home.Draw(); };
             u.homeIcon = ICON_PLAY;
             u.onHome = true;
             u.status = "Linked to the game";
             u.statusGood = true;
         }, ImVec2(0, 0), nullptr},
        {"95-launcher-totf-fight", [&](core::Model& m, ui::Menu& u) {
             static launcher::Home home;
             LoadShotArt(home, outDir);
             m = core::Model();
             thrillofthefight::BuildFeatures(m);
             Live(m, {"weak_points", "hit_aura"}, {{"damage_mult", 2.5f}, {"hit_aura_range", 0.8f}});
             home.game = launcher::FindGame("thrillofthefight");
             home.totfState = inject::GameState::Injected;
             home.liveLinked = true;
             u.embedded = true;
             u.remote = true;
             u.backName = "All games";
             u.onBack = [] {};
             u.homeName = "The Thrill of the Fight";
             u.homePage = [] { home.Draw(); };
             u.homeIcon = ICON_PLAY;
             u.onHome = false;
             u.tab = core::Tab::Survival;
             u.status = "Linked to the game";
             u.statusGood = true;
         }, ImVec2(0, 0), nullptr},
        {"96-launcher-totf-spam", [&](core::Model& m, ui::Menu& u) {
             static launcher::Home home;
             LoadShotArt(home, outDir);
             m = core::Model();
             thrillofthefight::BuildFeatures(m);
             Live(m, {"hit_spam", "spam_head", "spam_block"}, {{"spam_speed", 8.0f}});
             home.game = launcher::FindGame("thrillofthefight");
             home.totfState = inject::GameState::Injected;
             home.liveLinked = true;
             u.embedded = true;
             u.remote = true;
             u.backName = "All games";
             u.onBack = [] {};
             u.homeName = "The Thrill of the Fight";
             u.homePage = [] { home.Draw(); };
             u.homeIcon = ICON_PLAY;
             u.onHome = false;
             u.tab = core::Tab::Biomods;
             u.status = "Linked to the game";
             u.statusGood = true;
         }, ImVec2(0, 0), nullptr},
        {"97-launcher-totf-meta", [&](core::Model& m, ui::Menu& u) {
             static launcher::Home home;
             LoadShotArt(home, outDir);
             m = core::Model();
             thrillofthefight::BuildFeatures(m);
             Live(m, {}, {});
             home.game = launcher::FindGame("thrillofthefight");
             home.installed.assign(launcher::Games().size(), false);
             home.installedWith.assign(launcher::Games().size(), nullptr);
             home.installed[home.game] = true;
             home.installedWith[home.game] = "Installed with the Meta Horizon app";
             home.totfPaths.found = true;
             home.totfPaths.win64 = L"C:\\Program Files\\Meta Horizon\\Software\\Software\\ian-fitz-the-thrill-of-the-fight";
             home.totfPaths.folder = L"C:\\Fathom\\The Thrill of the Fight";
             home.totfPaths.dll = home.totfPaths.folder + L"\\fathom_totf.dll";
             home.totfPaths.settings = home.totfPaths.folder + L"\\settings.json";
             home.totfPaths.log = home.totfPaths.folder + L"\\fathom.log";
             home.canUnload = true;
             home.inGameMenu = true;
             home.totfState = inject::GameState::Injected;
             home.liveLinked = true;
             u.embedded = true;
             u.remote = true;
             u.backName = "All games";
             u.onBack = [] {};
             u.homeName = "The Thrill of the Fight";
             u.homePage = [] { home.Draw(); };
             u.homeIcon = ICON_PLAY;
             u.onHome = true;
             u.status = "Linked to the game";
             u.statusGood = true;
         }, ImVec2(0, 0), nullptr},
        {"80-launcher-gtav-live-home", [&](core::Model& m, ui::Menu& u) {
             static launcher::Home home;
             LoadShotArt(home, outDir);
             m = core::Model();
             gtav::BuildFeatures(m);
             home.game = launcher::FindGame("gtav");
             home.gtavState = inject::GameState::Injected;
             home.liveLinked = true;
             u.embedded = true;
             u.backName = "All games";
             u.onBack = [] {};
             u.homeName = "Grand Theft Auto V";
             u.homePage = [] { home.Draw(); };
             u.homeIcon = ICON_PLAY;
             u.onHome = true;
             u.status = "Linked to the game";
             u.statusGood = true;
         }, ImVec2(0, 0), nullptr},
        {"63-launcher-gtav-battleye", [&](core::Model& m, ui::Menu& u) {
             static launcher::Home home;
             LoadShotArt(home, outDir);
             m = core::Model();
             gtav::BuildFeatures(m);
             home.game = launcher::FindGame("gtav");
             home.gtavBattlEye = true;
             home.gtavState = inject::GameState::Running;
             u.embedded = true;
             u.backName = "All games";
             u.onBack = [] {};
             u.homeName = "Grand Theft Auto V";
             u.homePage = [] { home.Draw(); };
             u.homeIcon = ICON_PLAY;
             u.onHome = true;
         }, ImVec2(0, 0), nullptr},
        {"68-launcher-gtav-scripthook", [&](core::Model& m, ui::Menu& u) {
             static launcher::Home home;
             LoadShotArt(home, outDir);
             m = core::Model();
             gtav::BuildFeatures(m);
             home.game = launcher::FindGame("gtav");
             home.gtavState = inject::GameState::Running;
             u.embedded = true;
             u.backName = "All games";
             u.onBack = [] {};
             u.homeName = "Grand Theft Auto V";
             u.homePage = [] { home.Draw(); };
             u.homeIcon = ICON_PLAY;
             u.onHome = true;
             u.Ask("Script Hook V is needed",
                   "No Script Hook V download was found in your Downloads folder. Press Get Script Hook V and download it on dev-c.com. "
                   "Fathom notices the download and asks before it installs it.",
                   "Get Script Hook V", [] {});
         }, ImVec2(0, 0), nullptr},
        {"75-launcher-cyberpunk", [&](core::Model& m, ui::Menu& u) {
             static launcher::Home home;
             LoadShotArt(home, outDir);
             m = core::Model();
             cyberpunk::BuildFeatures(m);
             home.game = launcher::FindGame("cyberpunk2077");
             home.cpState = inject::GameState::Running;
             u.embedded = true;
             u.backName = "All games";
             u.onBack = [] {};
             u.homeName = "Cyberpunk 2077";
             u.homePage = [] { home.Draw(); };
             u.homeIcon = ICON_PLAY;
             u.onHome = true;
         }, ImVec2(0, 0), nullptr},
        {"30-launcher-minecraft", [&](core::Model& m, ui::Menu& u) {
             static launcher::Home home;
             LoadShotArt(home, outDir);
             m = core::Model();
             mc::BuildFeatures(m);
             home.game = launcher::FindGame("minecraft");
             u.embedded = true;
             u.backName = "All games";
             u.onBack = [] {};
             u.homeName = "Minecraft: Java Edition";
             u.homePage = [] { home.Draw(); };
             u.homeIcon = ICON_PLAY;
             u.onHome = true;
         }, ImVec2(0, 0), nullptr},
        {"37-launcher-minecraft-live", [&](core::Model& m, ui::Menu& u) {
             static launcher::Home home;
             LoadShotArt(home, outDir);
             m = core::Model();
             mc::BuildFeatures(m);
             home.game = launcher::FindGame("minecraft");
             home.mcOpen = true;
             home.mcLinked = true;
             home.mcWorld = true;
             home.mcMenu = true;
             home.mcReady = true;
             home.mcGame = "26.2";
             home.mcApi = "fabric-api-0.161.0+26.2.jar";
             home.mcMods = L"C:/mods/26.2";
             u.embedded = true;
             u.backName = "All games";
             u.onBack = [] {};
             u.homeName = "Minecraft: Java Edition";
             u.homePage = [] { home.Draw(); };
             u.homeIcon = ICON_PLAY;
             u.onHome = true;
             u.status = "In a world";
             u.statusGood = true;
         }, ImVec2(0, 0), nullptr},
        {"app-maps", [&](core::Model&, ui::Menu& u) { ShowcaseApp(u, 2, [](launcher::Home&) {}); }, ImVec2(0, 0), nullptr},
        {"app-map", [&](core::Model&, ui::Menu& u) {
             ShowcaseApp(u, 2, [](launcher::Home& home) {
                 home.mapGame = 0;
                 home.mapPick[0] = 5;
                 home.mapCx[0] = 0.49f;
                 home.mapCy[0] = 0.43f;
             });
         }, ImVec2(0, 0), nullptr},
        {"app-help", [&](core::Model&, ui::Menu& u) {
             ShowcaseApp(u, 3, [](launcher::Home& home) { home.helpOpen = 1; });
         }, ImVec2(0, 0), nullptr},
        {"app-settings", [&](core::Model&, ui::Menu& u) {
             ShowcaseApp(u, 0, [](launcher::Home&) {});
             static ui::Loader loader;
             loader.version = FATHOM_VERSION;
             loader.updateText = "You have the newest version";
             loader.gameFound = true;
             loader.s.backupOnInject = true;
             loader.checkUpdates = [] {};
             loader.openHome = [] {};
             loader.openBackups = [] {};
             loader.openGame = [] {};
             loader.refreshArt = [] {};
             loader.backupSaves = [] { return std::string(); };
             loader.listBackups = [] { return std::vector<ui::BackupEntry>(); };
             loader.recycleBackups = [](const std::vector<std::wstring>&) { return 0; };
             loader.scanOldBuilds = [](std::string& size) {
                 size = "36.1 MB";
                 return 2;
             };
             loader.deleteOldBuilds = [] { return 0; };
             u.loader = &loader;
             u.onHome = false;
             u.tab = core::Tab::Settings;
         }, ImVec2(0, 0), nullptr},
#endif
        {"31-mc-combat", [](core::Model& m, ui::Menu& u) {
             m = core::Model();
             mc::BuildFeatures(m);
             u.tab = core::Tab::Biomods;
         }, ImVec2(0, 0), nullptr},
        {"32-mc-render", [](core::Model& m, ui::Menu& u) {
             m = core::Model();
             mc::BuildFeatures(m);
             u.tab = core::Tab::World;
         }, ImVec2(0, 0), nullptr},
        {"36-mc-baritone", [](core::Model& m, ui::Menu& u) {
             m = core::Model();
             mc::BuildFeatures(m);
             for (core::Feature& f : m.features) f.available = true;
             if (core::Feature* f = m.find("b_stop")) f->hint = "Mine diamond_ore, about 12 s left";
             if (core::Feature* f = m.find("b_goto")) {
                 f->hint = "You are at 120 64 -300";
                 f->inputs = {"250", "", "-1200"};
             }
             if (core::Feature* f = m.find("b_mine")) f->inputs = {"diamond_ore iron_ore", "64"};
             u.tab = core::Tab::BaseHub;
         }, ImVec2(0, 0), nullptr},
        {"38-mc-other", [](core::Model& m, ui::Menu& u) {
             m = core::Model();
             mc::BuildFeatures(m);
             for (core::Feature& f : m.features) f.available = true;
             if (core::Feature* f = m.find("autofish")) f->on = true;
             u.tab = core::Tab::Legit;
         }, ImVec2(0, 0), nullptr},
        {"33-uk-player", [](core::Model& m, ui::Menu& u) {
             m = core::Model();
             uk::BuildFeatures(m);
             u.tab = core::Tab::Survival;
         }, ImVec2(0, 0), nullptr},
        {"34-uk-movement", [](core::Model& m, ui::Menu& u) {
             m = core::Model();
             uk::BuildFeatures(m);
             u.tab = core::Tab::Crafting;
         }, ImVec2(0, 0), nullptr},
        {"35-uk-weapons", [](core::Model& m, ui::Menu& u) {
             m = core::Model();
             uk::BuildFeatures(m);
             u.tab = core::Tab::World;
         }, ImVec2(0, 0), nullptr},
        {"43-gd-player", [](core::Model& m, ui::Menu& u) {
             m = core::Model();
             gd::BuildFeatures(m);
             u.tab = core::Tab::Survival;
         }, ImVec2(0, 0), nullptr},
        {"44-gd-level", [](core::Model& m, ui::Menu& u) {
             m = core::Model();
             gd::BuildFeatures(m);
             u.tab = core::Tab::Crafting;
         }, ImVec2(0, 0), nullptr},
        {"45-gd-troll", [](core::Model& m, ui::Menu& u) {
             m = core::Model();
             gd::BuildFeatures(m);
             u.tab = core::Tab::World;
         }, ImVec2(0, 0), nullptr},
        {"58-gtav-player", [](core::Model& m, ui::Menu& u) {
             m = core::Model();
             gtav::BuildFeatures(m);
             u.tab = core::Tab::Survival;
         }, ImVec2(0, 0), nullptr},
        {"59-gtav-weapons", [](core::Model& m, ui::Menu& u) {
             m = core::Model();
             gtav::BuildFeatures(m);
             u.tab = core::Tab::Crafting;
         }, ImVec2(0, 0), nullptr},
        {"60-gtav-vehicles", [](core::Model& m, ui::Menu& u) {
             m = core::Model();
             gtav::BuildFeatures(m);
             u.tab = core::Tab::BaseHub;
         }, ImVec2(0, 0), nullptr},
        {"61-gtav-world", [](core::Model& m, ui::Menu& u) {
             m = core::Model();
             gtav::BuildFeatures(m);
             u.tab = core::Tab::World;
         }, ImVec2(0, 0), nullptr},
        {"62-gtav-troll", [](core::Model& m, ui::Menu& u) {
             m = core::Model();
             gtav::BuildFeatures(m);
             u.tab = core::Tab::Legit;
         }, ImVec2(0, 0), nullptr},
        {"67-gtav-giver", [](core::Model& m, ui::Menu& u) {
             m = core::Model();
             gtav::BuildFeatures(m);
             Live(m, {}, {});
             m.spawn = [](const core::Item&, int) {};
             m.items = {{"a", "Pistol", "Pistols"}, {"b", "Micro SMG", "SMGs"}, {"c", "Pump Shotgun", "Shotguns"},
                        {"d", "Carbine Rifle", "Assault rifles"}, {"e", "Sniper Rifle", "Sniper rifles"}, {"f", "Body armor", "Armor and items"}};
             m.categories = {"Pistols", "SMGs", "Shotguns", "Assault rifles", "Sniper rifles", "Armor and items"};
             u.tab = core::Tab::Crafting;
             u.page = "add_items";
         }, ImVec2(0, 0), nullptr},
        {"69-gtav-map", [](core::Model& m, ui::Menu& u) {
             m = core::Model();
             gtav::BuildFeatures(m);
             Live(m, {}, {});
             GtavShotMap(m);
             u.tab = core::Tab::World;
             u.page = "map";
         }, ImVec2(0, 0), nullptr},
        {"70-gtav-map-search", [](core::Model& m, ui::Menu& u) {
             m = core::Model();
             gtav::BuildFeatures(m);
             Live(m, {}, {});
             GtavShotMap(m);
             u.tab = core::Tab::World;
             u.page = "map";
         }, ImVec2(0, 0), [](core::Model& m, ui::Menu& u, int f) {
             Clicks({ImVec2(860, 153)})(m, u, f);
             if (f == 10) ImGui::GetIO().AddInputCharactersUTF8("ammu");
         }},
        {"71-cp-player", [](core::Model& m, ui::Menu& u) {
             m = core::Model();
             cyberpunk::BuildFeatures(m);
             u.tab = core::Tab::Survival;
         }, ImVec2(0, 0), nullptr},
        {"72-cp-weapons", [](core::Model& m, ui::Menu& u) {
             m = core::Model();
             cyberpunk::BuildFeatures(m);
             u.tab = core::Tab::Crafting;
         }, ImVec2(0, 0), nullptr},
        {"73-cp-progression", [](core::Model& m, ui::Menu& u) {
             m = core::Model();
             cyberpunk::BuildFeatures(m);
             u.tab = core::Tab::BaseHub;
         }, ImVec2(0, 0), nullptr},
        {"74-cp-world", [](core::Model& m, ui::Menu& u) {
             m = core::Model();
             cyberpunk::BuildFeatures(m);
             u.tab = core::Tab::World;
         }, ImVec2(0, 0), nullptr},
        {"23-sotf-player", [](core::Model& m, ui::Menu& u) {
             m = core::Model();
             sotf::BuildFeatures(m);
             u.tab = core::Tab::Survival;
         }, ImVec2(0, 0), nullptr},
        {"24-sotf-combat", [](core::Model& m, ui::Menu& u) {
             m = core::Model();
             sotf::BuildFeatures(m);
             u.tab = core::Tab::Biomods;
         }, ImVec2(0, 0), nullptr},
        {"25-sotf-building", [](core::Model& m, ui::Menu& u) {
             m = core::Model();
             sotf::BuildFeatures(m);
             u.tab = core::Tab::Crafting;
         }, ImVec2(0, 0), nullptr},
        {"26-sotf-world", [](core::Model& m, ui::Menu& u) {
             m = core::Model();
             sotf::BuildFeatures(m);
             u.tab = core::Tab::World;
         }, ImVec2(0, 0), nullptr},
        {"27-sotf-companions", [](core::Model& m, ui::Menu& u) {
             m = core::Model();
             sotf::BuildFeatures(m);
             u.tab = core::Tab::BaseHub;
         }, ImVec2(0, 0), nullptr},
        {"28-sotf-spawner", [](core::Model& m, ui::Menu& u) {
             m = core::Model();
             sotf::BuildFeatures(m);
             u.tab = core::Tab::Spawner;
         }, ImVec2(0, 0), nullptr},
        {"17-sn1-survival", [](core::Model& m, ui::Menu&) {
             m = core::Model();
             sn1::BuildFeatures(m);
         }, ImVec2(0, 0), nullptr},
        {"18-sn1-crafting", [](core::Model& m, ui::Menu& u) {
             m = core::Model();
             sn1::BuildFeatures(m);
             u.tab = core::Tab::Crafting;
         }, ImVec2(0, 0), nullptr},
        {"19-sn1-world", [](core::Model& m, ui::Menu& u) {
             m = core::Model();
             sn1::BuildFeatures(m);
             u.tab = core::Tab::World;
         }, ImVec2(0, 0), nullptr},
        {"20-sn1-spawner", [](core::Model& m, ui::Menu& u) {
             m = core::Model();
             sn1::BuildFeatures(m);
             u.tab = core::Tab::Spawner;
         }, ImVec2(0, 0), nullptr},
        {"menu-subnautica", [](core::Model& m, ui::Menu&) {
             m = core::Model();
             sn1::BuildFeatures(m);
             Live(m, {"godmode", "infinite_oxygen", "unlimited_food"}, {{"player_speed", 1.5f}});
         }, ImVec2(520, 220), Toasts("Godmode on", "Infinite oxygen on")},
        {"menu-sons-of-the-forest", [](core::Model& m, ui::Menu&) {
             m = core::Model();
             sotf::BuildFeatures(m);
             Live(m, {"godmode", "unlimited_stamina", "unlimited_hydration"}, {});
         }, ImVec2(520, 220), Toasts("Godmode on", "Unlimited stamina on")},
        {"menu-ultrakill", [](core::Model& m, ui::Menu&) {
             m = core::Model();
             uk::BuildFeatures(m);
             Live(m, {"godmode"}, {{"game_speed", 0.5f}});
         }, ImVec2(520, 220), Toasts("God mode on", "Game speed 0.5x")},
        {"menu-geometry-dash", [](core::Model& m, ui::Menu&) {
             m = core::Model();
             gd::BuildFeatures(m);
             Live(m, {"noclip", "hitboxes"}, {{"game_speed", 0.75f}});
         }, ImVec2(520, 220), Toasts("Noclip on", "Show hitboxes on")},
        {"menu-minecraft", [](core::Model& m, ui::Menu& u) {
             m = core::Model();
             mc::BuildFeatures(m);
             Live(m, {"killaura", "criticals"}, {});
             u.tab = core::Tab::Biomods;
         }, ImVec2(520, 220), Toasts("Kill aura on", "Criticals on")},
        {"menu-borderlands-3", [](core::Model& m, ui::Menu&) {
             m = core::Model();
             bl3::BuildFeatures(m);
             Live(m, {"god_mode", "unlimited_shield"}, {});
         }, ImVec2(520, 220), Toasts("God mode on", "Unlimited shield on")},
        {"50-bl3-map", [](core::Model& m, ui::Menu& u) {
             m = core::Model();
             bl3::BuildFeatures(m);
             Live(m, {}, {});
             m.mapScan = [](bool) {};
             m.mapDrawn = true;
             u.tab = core::Tab::Spawner;
             u.page = "map";
         }, ImVec2(0, 0), nullptr},
        {"51-bl3-map-scan", [](core::Model& m, ui::Menu& u) {
             m = core::Model();
             bl3::BuildFeatures(m);
             Live(m, {}, {});
             m.mapScan = [](bool) {};
             m.mapDrawn = true;
             u.tab = core::Tab::Spawner;
             u.page = "map";
             u.Ask(m.mapWords.scanTitle, m.mapWords.scanBody, "Start scan", [] {});
         }, ImVec2(0, 0), nullptr},
        {"64-bl3-all-maps", [](core::Model& m, ui::Menu& u) {
             m = core::Model();
             bl3::BuildFeatures(m);
             Live(m, {}, {});
             m.mapScan = [](bool) {};
             FillShotSheets(m, -1);
             u.tab = core::Tab::Spawner;
             u.page = "map";
         }, ImVec2(0, 0), Clicks({ImVec2(940, 153)})},
        {"65-bl3-all-maps-here", [](core::Model& m, ui::Menu& u) {
             m = core::Model();
             bl3::BuildFeatures(m);
             Live(m, {}, {});
             m.mapScan = [](bool) {};
             FillShotSheets(m, 0);
             u.tab = core::Tab::Spawner;
             u.page = "map";
         }, ImVec2(0, 0), Clicks({ImVec2(940, 153)})},
        {"66-bl3-all-maps-pick", [](core::Model& m, ui::Menu& u) {
             m = core::Model();
             bl3::BuildFeatures(m);
             Live(m, {}, {});
             m.mapScan = [](bool) {};
             FillShotSheets(m, -1);
             u.tab = core::Tab::Spawner;
             u.page = "map";
         }, ImVec2(0, 0), Clicks({ImVec2(940, 153), ImVec2(890, 226)})},
        {"52-bl3-giver", [](core::Model& m, ui::Menu& u) {
             m = core::Model();
             bl3::BuildFeatures(m);
             Live(m, {}, {});
             m.spawn = [](const core::Item&, int) {};
             m.items = {{"a", "Lucian's Call", "Assault rifles"}, {"b", "Hellwalker", "Shotguns"}, {"c", "Plaguebearer", "Heavy weapons"},
                        {"d", "Front Loader", "Shields"}, {"e", "Hex", "Grenades"}};
             u.tab = core::Tab::Spawner;
             u.page = "add_items";
         }, ImVec2(400, 369),
         [](core::Model&, ui::Menu&, int f) {
             ImGuiIO& io = ImGui::GetIO();
             if (f == 40 || f == 60) io.AddMouseButtonEvent(0, true);
             if (f == 42 || f == 62) io.AddMouseButtonEvent(0, false);
             if (f == 50) io.AddMousePosEvent(975, 360);
             if (f == 70) io.AddMousePosEvent(975, 410);
             if (f == 80) io.AddMouseButtonEvent(0, true);
             if (f == 82) io.AddMouseButtonEvent(0, false);
             if (f == 90) io.AddMousePosEvent(600, 600);
         }},
        {"10-settings", [](core::Model&, ui::Menu& u) { u.tab = core::Tab::Settings; }, ImVec2(0, 0), nullptr},
        {"11-not-host", [&](core::Model& m, ui::Menu& u) {
             m.session = core::Session::Client;
         }, ImVec2(0, 0), nullptr},
    };
    for (size_t i = 0; i < shots.size(); ++i) {
        if (std::string(shots[i].name) != "15-launcher-settings") continue;
        Shot down = shots[i];
        down.name = "47-launcher-backups";
        down.mouse = ImVec2(560, 420);
        down.during = [](core::Model&, ui::Menu&, int f) {
            if (f > 4 && f < 40) ImGui::GetIO().AddMouseWheelEvent(0.0f, -3.0f);
        };
        shots.push_back(down);
        break;
    }

    std::string only;
    {
        char* v = nullptr;
        size_t len = 0;
        if (!_dupenv_s(&v, &len, "FATHOM_SHOT_ONLY") && v) {
            only = v;
            free(v);
        }
    }
    for (const Shot& shot : shots) {
        if (!only.empty() && only != shot.name) continue;
        ImGui::CreateContext();
        ImGuiIO& io = ImGui::GetIO();
        io.IniFilename = nullptr;
        io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures | ImGuiBackendFlags_RendererHasVtxOffset;
        io.DisplaySize = display;
        io.DisplayFramebufferScale = ImVec2(density, density);
        io.DeltaTime = 1.0f / 60.0f;
        ui::T() = ui::Theme();
        ui::LoadFonts();
        ui::LoadMonoFont();

        core::Model model;
        preview::Fill(model);
        model.menuScale = menuScale;
        ui::Menu menu(model);
        if (shot.setup) shot.setup(model, menu);
        if (fill) menu.embedded = true;
        static ImTextureData* logo = [] {
            std::vector<uint8_t> px;
            int lw = 0, lh = 0;
            if (!ui::LogoPixels(px, lw, lh) || lw <= 0 || lh <= 0 || px.size() < (size_t)lw * lh * 4) return (ImTextureData*)nullptr;
            ImTextureData* t = IM_NEW(ImTextureData)();
            t->Format = ImTextureFormat_RGBA32;
            t->Width = lw;
            t->Height = lh;
            t->BytesPerPixel = 4;
            t->Pixels = (unsigned char*)IM_ALLOC((size_t)lw * lh * 4);
            std::memcpy(t->Pixels, px.data(), (size_t)lw * lh * 4);
            return t;
        }();
        if (logo && !model.logoTexture) model.logoTexture = (uint64_t)(intptr_t)logo;
        if (menu.embedded && std::strcmp(menu.homeName, "Games") == 0)
            menu.homeTabs = {{"My games", ICON_GAMEPAD_2}, {"Maps", ICON_MAP}, {"Help", ICON_CIRCLE_HELP}};
        io.AddMousePosEvent(shot.mouse.x, shot.mouse.y);

        Canvas cv;
        cv.w = (int)(display.x * density);
        cv.h = (int)(display.y * density);
        cv.px.assign((size_t)cv.w * cv.h * 3, 0.0f);
        const int frames = 120;
        for (int f = 0; f < frames; ++f) {
            if (shot.during) shot.during(model, menu, f);
            ImGui::NewFrame();
            preview::Backdrop();
            menu.Frame();
            ImGui::Render();
            ImDrawData* dd = ImGui::GetDrawData();
            UpdateTextures(dd);
            if (f == frames - 1) Raster(dd, cv);
        }
        std::string path = outDir + "/" + shot.name + ".png";
        std::printf("%s %s\n", SavePng(cv, path) ? "wrote" : "FAILED", path.c_str());
        ImGui::DestroyContext();
    }
    return 0;
}
