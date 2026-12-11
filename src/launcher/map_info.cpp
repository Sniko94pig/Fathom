#include "launcher/maps.h"
#include "ui/icons.h"
#include "maps/places.h"
#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <mutex>

namespace launcher::maps {

namespace {

const Kind kSn1Kinds[] = {
    {"Lifepods", ICON_LIFE_BUOY, 255, 152, 64},      {"Wrecks", ICON_SHIP, 232, 196, 120},        {"Degasi bases", ICON_HOUSE, 120, 220, 140},
    {"Alien sites", ICON_PYRAMID, 80, 226, 206},     {"Alien arches", ICON_ORBIT, 176, 142, 255}, {"Landmarks", ICON_MAP_PIN, 255, 104, 124},
};

const Kind kSotfKinds[] = {
    {"Caves", ICON_MOUNTAIN, 222, 180, 120},        {"Snow caves", ICON_MOUNTAIN_SNOW, 190, 226, 255}, {"Bunkers", ICON_WAREHOUSE, 90, 196, 255},
    {"Abandoned villages", ICON_TENT, 236, 222, 140}, {"Cannibal villages", ICON_SKULL, 255, 100, 100},
};

const Kind kSn2Kinds[] = {
    {"Signals", ICON_MAP_PIN, 255, 104, 124},    {"Lifepods", ICON_LIFE_BUOY, 255, 152, 64}, {"Black boxes", ICON_ARCHIVE, 236, 236, 240},
    {"Supply crates", ICON_BOX, 242, 200, 90},   {"Supply lockers", ICON_LOCK, 90, 196, 255}, {"Quartz chips", ICON_SPARKLES, 190, 140, 255},
    {"Terminals", ICON_ZAP, 120, 226, 150},
};

const Kind kBl3Kinds[] = {
    {bl3map::kKinds[0].name, ICON_MAP_PIN, bl3map::kKinds[0].r, bl3map::kKinds[0].g, bl3map::kKinds[0].b},
    {bl3map::kKinds[1].name, ICON_SKULL, bl3map::kKinds[1].r, bl3map::kKinds[1].g, bl3map::kKinds[1].b},
    {bl3map::kKinds[2].name, ICON_USERS, bl3map::kKinds[2].r, bl3map::kKinds[2].g, bl3map::kKinds[2].b},
    {bl3map::kKinds[3].name, ICON_BOX, bl3map::kKinds[3].r, bl3map::kKinds[3].g, bl3map::kKinds[3].b},
    {bl3map::kKinds[4].name, ICON_SPARKLES, bl3map::kKinds[4].r, bl3map::kKinds[4].g, bl3map::kKinds[4].b},
};

const Kind kGtavKinds[] = {
    {"Homes", ICON_HOUSE, 120, 220, 140},          {"Ammu-Nation", ICON_CROSSHAIR, 255, 104, 124},
    {"Car shops", ICON_WRENCH, 242, 200, 90},       {"Clothes, barbers and tattoos", ICON_SHIRT, 190, 140, 255},
    {"Hospitals and police", ICON_SHIELD, 90, 196, 255}, {"Airports and docks", ICON_PLANE, 236, 236, 240},
    {"Landmarks", ICON_LANDMARK, 255, 152, 64},     {"Countryside", ICON_MOUNTAIN, 140, 210, 110},
};

const Kind kTfKinds[] = {
    {"Caves", ICON_MOUNTAIN, 222, 180, 120},
    {"Landmarks", ICON_MAP_PIN, 255, 104, 124},
};

const Kind kS1Kinds[] = {
    {"Your properties", ICON_HOUSE, 120, 220, 140},
    {"For sale", ICON_WAREHOUSE, 242, 200, 90},
    {"Buildings", ICON_LANDMARK, 90, 196, 255},
};

const Sheet kBl3Sheets[] = {
    {"pandora.png", "Pandora", "", false},
    {"sanctuary.png", "Sanctuary III", "", false},
    {"promethea.png", "Promethea", "", false},
    {"athenas.png", "Athenas", "", false},
    {"eden6.png", "Eden-6", "", false},
    {"nekrotafeyo.png", "Nekrotafeyo", "", false},
    {"dlc_moxxis_heist.png", "Moxxi's Heist of the Handsome Jackpot", "Also shows Midnight's Cairn from the free Takedown at the Maliwan Blacksite", true},
    {"dlc_guns_love_and_tentacles.png", "Guns, Love, and Tentacles", "", true},
    {"dlc_bounty_of_blood.png", "Bounty of Blood", "", true},
    {"dlc_psycho_krieg.png", "Psycho Krieg and the Fantastic Fustercluck", "", true},
    {"dlc_guardian_breach_and_villa_ultraviolet.png", "Takedown at the Guardian Breach, Villa Ultraviolet and The Heck Hole", "Free updates and events, not paid DLC", true},
};

}

const Sheet* Sheets(int game, int& count) {
    if (game == Borderlands3) {
        count = (int)(sizeof(kBl3Sheets) / sizeof(kBl3Sheets[0]));
        return kBl3Sheets;
    }
    count = 0;
    return nullptr;
}

const char* Axis(int game) { return game == Subnautica2 || game == GrandTheftAutoV ? "Y" : "Z"; }

const char* Title(int game) {
    static const char* names[Count] = {"Subnautica", "Subnautica 2", "Sons of the Forest", "Borderlands 3", "Grand Theft Auto V", "Schedule I", "The Forest"};
    return game >= 0 && game < Count ? names[game] : "";
}

const Kind* Kinds(int game, int& count) {
    if (game == Subnautica) {
        count = (int)(sizeof(kSn1Kinds) / sizeof(kSn1Kinds[0]));
        return kSn1Kinds;
    }
    if (game == Subnautica2) {
        count = (int)(sizeof(kSn2Kinds) / sizeof(kSn2Kinds[0]));
        return kSn2Kinds;
    }
    if (game == SonsOfTheForest) {
        count = (int)(sizeof(kSotfKinds) / sizeof(kSotfKinds[0]));
        return kSotfKinds;
    }
    if (game == Borderlands3) {
        count = (int)(sizeof(kBl3Kinds) / sizeof(kBl3Kinds[0]));
        return kBl3Kinds;
    }
    if (game == GrandTheftAutoV) {
        count = (int)(sizeof(kGtavKinds) / sizeof(kGtavKinds[0]));
        return kGtavKinds;
    }
    if (game == TheForest) {
        count = (int)(sizeof(kTfKinds) / sizeof(kTfKinds[0]));
        return kTfKinds;
    }
    if (game == ScheduleI) {
        int pc = 0;
        Places(game, pc);
        count = pc > 0 ? (int)(sizeof(kS1Kinds) / sizeof(kS1Kinds[0])) : 0;
        return pc > 0 ? kS1Kinds : nullptr;
    }
    count = 0;
    return nullptr;
}

long long Stamp(int game, const std::wstring& folder) {
    if (game != ScheduleI || folder.empty()) return 0;
    long long s = 0;
    for (const wchar_t* name : {L"map.png", L"map.txt", L"places.txt"}) {
        std::error_code ec;
        auto t = std::filesystem::last_write_time(std::filesystem::path(folder) / name, ec);
        s = s * 31 + (ec ? 0 : (long long)t.time_since_epoch().count());
    }
    return s;
}

std::mutex worldLock;
float liveWorld[Count][4] = {};
bool liveSet[Count] = {};

void SetWorld(int game, float x0, float z0, float x1, float z1) {
    if (game < 0 || game >= Count) return;
    std::lock_guard<std::mutex> l(worldLock);
    liveWorld[game][0] = x0;
    liveWorld[game][1] = z0;
    liveWorld[game][2] = x1;
    liveWorld[game][3] = z1;
    liveSet[game] = x1 != x0 && z1 != z0;
}

bool Flat(int game) { return game == TheForest; }

bool World(int game, float& x0, float& z0, float& x1, float& z1) {
    if (game == ScheduleI) {
        std::lock_guard<std::mutex> l(worldLock);
        if (!liveSet[game]) return false;
        x0 = liveWorld[game][0];
        z0 = liveWorld[game][1];
        x1 = liveWorld[game][2];
        z1 = liveWorld[game][3];
        return true;
    }
    if (game == Subnautica2) {
        x0 = -4011.6f;
        x1 = -941.3f;
        z0 = 5088.9f;
        z1 = 2528.3f;
        return true;
    }
    if (game == GrandTheftAutoV) {
        x0 = -4839.6f;
        x1 = 5409.6f;
        z0 = -5027.0f;
        z1 = 8263.0f;
        return true;
    }
    float e = game == Subnautica ? 2048.0f : game == SonsOfTheForest ? 2000.0f : 0.0f;
    if (e <= 0) return false;
    x0 = z0 = -e;
    x1 = z1 = e;
    return true;
}

namespace {

void KeyOut(Image& img, int r, int g, int b, int lo, int hi) {
    const int w = img.width, h = img.height;
    if (w <= 0 || h <= 0 || hi <= lo || img.rgba.size() < (size_t)w * h * 4) return;
    uint8_t* px = img.rgba.data();
    auto dist = [&](size_t i) {
        const uint8_t* p = px + i * 4;
        return std::max({std::abs(p[0] - r), std::abs(p[1] - g), std::abs(p[2] - b)});
    };
    std::vector<uint8_t> seen((size_t)w * h, 0);
    std::vector<size_t> todo;
    auto add = [&](int x, int y) {
        size_t i = (size_t)y * w + x;
        if (seen[i] || dist(i) >= hi) return;
        seen[i] = 1;
        todo.push_back(i);
    };
    for (int x = 0; x < w; ++x) {
        add(x, 0);
        add(x, h - 1);
    }
    for (int y = 0; y < h; ++y) {
        add(0, y);
        add(w - 1, y);
    }
    while (!todo.empty()) {
        size_t i = todo.back();
        todo.pop_back();
        int x = (int)(i % w), y = (int)(i / w);
        int a = std::clamp((dist(i) - lo) * 255 / (hi - lo), 0, 255);
        px[i * 4 + 3] = (uint8_t)std::min<int>(px[i * 4 + 3], a);
        if (x > 0) add(x - 1, y);
        if (x + 1 < w) add(x + 1, y);
        if (y > 0) add(x, y - 1);
        if (y + 1 < h) add(x, y + 1);
    }
}

}

void Clear(Image& img) {
    if (img.width <= 0 || img.height <= 0 || img.rgba.size() < 4) return;
    if (img.game == Subnautica || (img.game == Subnautica2 && img.partial)) KeyOut(img, 7, 16, 31, 4, 24);
    else if (img.game == Subnautica2) KeyOut(img, 0, 0, 0, 6, 48);
    else if (img.game == Borderlands3) KeyOut(img, img.rgba[0], img.rgba[1], img.rgba[2], 4, 24);
}

}
