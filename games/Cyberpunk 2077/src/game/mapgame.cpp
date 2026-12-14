#include "game/internal.h"
#include "imgui.h"
#include "imgui_internal.h"
#include "ingame/log.h"
#include "ingame/overlay.h"
#include "map/cr2w.h"
#include "map/mapdata.h"
#include "ui/icons.h"
#include <windows.h>
#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <mutex>
#include <thread>
#include <unordered_map>

namespace cp {

namespace {

constexpr int kBase = 4096;
constexpr int kTile = 512;

std::atomic<int> loadState{0};
std::atomic<bool> placesReady{false};
std::atomic<bool> cancelAll{false};
std::thread* loader = nullptr;
cpmap::World world;
std::atomic<uint64_t> baseTex{0};
float bx0 = 0, by0 = 0, bx1 = 0, by1 = 0;
int baseW = 0, baseH = 0;

struct View {
    float x0 = 0, y0 = 0, x1 = 0, y1 = 0;
    int w = 0, h = 0;
};

std::mutex detailLock;
std::condition_variable detailCv;
std::thread* detailWorker = nullptr;
bool detailQuit = false;
View detailWant;
uint64_t detailWantTag = 0;
uint64_t nextTag = 1;
std::atomic<bool> detailCancel{false};
std::atomic<bool> detailRendering{false};
std::unordered_map<uint64_t, View> detailViews;
uint64_t detailTex = 0;
View detailHave;
bool detailValid = false;
View lastAsked;
double lastAskAt = 0;
double viewChangedAt = 0;
View lastSeen;

struct Job {
    bool active = false;
    V3 target;
    bool exactZ = false;
    double start = 0;
    float yaw = 0;
    std::string name;
    int settled = 0;
    float top = 0, bottom = 0;
    std::vector<V3> spots;
    bool chosen = false;
    bool verified = false;
    V3 landing;
    int landIndex = -1;
    std::vector<int> bad;
    bool haveCand = false;
    int candIndex = -1;
    float candZ = 0;
    double candSince = 0;
    double nextScan = 0;
    double landedAt = 0;
    bool distant = false;
    float gridGround = 0, gridTop = 0;
    bool gridKnown = false;
    int lastReport = -1;
};

struct NameJob {
    std::vector<std::pair<std::string, std::string>> districts;
    std::vector<uint64_t> ft;
};

struct Anchor {
    float x = 0, y = 0, z = 0, fx = 0, fy = 0;
};

struct Names {
    std::unordered_map<std::string, std::string> districts;
    std::unordered_map<uint64_t, std::string> ft;
};

struct LandmarkSpot {
    float x, y;
};

const LandmarkSpot kLandmarks[] = {
    {-1470.20f, 1063.66f}, {-1447.67f, 43.01f},    {485.90f, 1223.15f},    {154.04f, 577.06f},    {-1774.87f, -510.81f},
    {-1328.77f, -1003.60f}, {-2188.23f, -2206.69f}, {-644.58f, 886.11f},    {-1159.44f, 2014.97f}, {222.00f, 1077.96f},
    {-1396.31f, 1277.96f}, {283.00f, 799.81f},     {-1861.23f, -1935.82f}, {879.58f, -2990.63f},  {-890.72f, -82.93f},
    {-72.89f, 1987.44f},   {-1624.68f, -332.66f},  {-1878.33f, -1627.22f}, {1633.79f, -737.53f},  {-701.38f, 953.52f},
    {-1658.76f, 998.70f},  {-304.26f, 222.74f},    {-736.02f, -979.37f},   {2535.21f, -96.26f},   {1801.80f, 2247.83f},
    {3080.58f, -2224.60f}, {-301.21f, 1088.13f},   {-1514.95f, -5080.08f}, {3201.53f, 620.69f},   {-2393.80f, 88.89f},
    {-1480.51f, 2957.45f},
};

Job job;
bool undoValid = false;
V3 undoPos;
float undoYaw = 0;
std::vector<Anchor> anchors;
std::vector<std::pair<float, float>> inexact;
std::mutex namesLock;
std::condition_variable namesCv;
bool namesReady = false;
Names names;

const char* KindIcon(cpmap::PlaceKind k) {
    switch (k) {
    case cpmap::PlaceKind::District: return PIC_TOWN;
    case cpmap::PlaceKind::FastTravel: return PIC_FASTTRAVEL;
    case cpmap::PlaceKind::Ripperdoc: return PIC_CHIP;
    case cpmap::PlaceKind::GunShop: return PIC_GUN;
    case cpmap::PlaceKind::ClothingShop: return PIC_SHIRT;
    case cpmap::PlaceKind::Apartment: return PIC_APARTMENT;
    case cpmap::PlaceKind::Landmark: return PIC_MONUMENT;
    case cpmap::PlaceKind::Food:
    case cpmap::PlaceKind::Bar: return PIC_SHOP;
    case cpmap::PlaceKind::Medpoint: return PIC_HOSPITAL;
    case cpmap::PlaceKind::JunkShop: return PIC_TOOLBOX;
    case cpmap::PlaceKind::MeleeShop: return PIC_BLADE;
    case cpmap::PlaceKind::NetShop: return PIC_TERMINAL;
    case cpmap::PlaceKind::Glamdoc:
    case cpmap::PlaceKind::Fixer: return PIC_PERSON;
    case cpmap::PlaceKind::CarDealer: return PIC_CAR;
    case cpmap::PlaceKind::Tarot: return PIC_GEM;
    case cpmap::PlaceKind::Stash: return PIC_CHEST;
    case cpmap::PlaceKind::Psycho: return PIC_BOSS;
    case cpmap::PlaceKind::Gig: return PIC_MISSION;
    case cpmap::PlaceKind::Crime: return PIC_POLICE;
    default: return PIC_PIN;
    }
}

core::MarkerType KindMarker(cpmap::PlaceKind k) {
    switch (k) {
    case cpmap::PlaceKind::FastTravel: return core::MarkerType::Vehicle;
    case cpmap::PlaceKind::Ripperdoc:
    case cpmap::PlaceKind::GunShop:
    case cpmap::PlaceKind::ClothingShop:
    case cpmap::PlaceKind::Food:
    case cpmap::PlaceKind::Bar:
    case cpmap::PlaceKind::Medpoint:
    case cpmap::PlaceKind::JunkShop:
    case cpmap::PlaceKind::MeleeShop:
    case cpmap::PlaceKind::NetShop:
    case cpmap::PlaceKind::Glamdoc:
    case cpmap::PlaceKind::Fixer:
    case cpmap::PlaceKind::CarDealer: return core::MarkerType::Base;
    case cpmap::PlaceKind::Apartment: return core::MarkerType::Beacon;
    default: return core::MarkerType::Place;
    }
}

bool Same(const View& a, const View& b, float tol) {
    float w = std::max(1e-3f, a.x1 - a.x0);
    return std::fabs(a.x0 - b.x0) < w * tol && std::fabs(a.x1 - b.x1) < w * tol && std::fabs(a.y0 - b.y0) < w * tol &&
           std::fabs(a.y1 - b.y1) < w * tol && std::abs(a.w - b.w) <= 2 && std::abs(a.h - b.h) <= 2;
}

void BuildBase() {
    float ex = world.maxX - world.minX, ey = world.maxY - world.minY;
    if (ex <= 0 || ey <= 0) return;
    float scale = (float)kBase / std::max(ex, ey);
    int w = std::max(kTile, (int)std::ceil(ex * scale / kTile) * kTile);
    int h = std::max(kTile, (int)std::ceil(ey * scale / kTile) * kTile);
    w = std::min(w, kBase);
    h = std::min(h, kBase);
    bx0 = world.minX;
    by0 = world.minY;
    bx1 = world.minX + w / scale;
    by1 = world.minY + h / scale;
    std::vector<std::vector<uint8_t>> levels(1);
    levels[0].assign((size_t)w * h * 4, 0);
    std::vector<uint8_t> tile;
    for (int ty = 0; ty < h; ty += kTile)
        for (int tx = 0; tx < w; tx += kTile) {
            if (cancelAll) return;
            float x0 = bx0 + tx / scale, y0 = by0 + ty / scale;
            float x1 = bx0 + (tx + kTile) / scale, y1 = by0 + (ty + kTile) / scale;
            if (!cpmap::Render(world.scene, x0, y0, x1, y1, kTile, kTile, tile, 2, &cancelAll)) return;
            for (int y = 0; y < kTile; ++y)
                std::memcpy(levels[0].data() + ((size_t)(ty + y) * w + tx) * 4, tile.data() + (size_t)y * kTile * 4, (size_t)kTile * 4);
        }
    cpmap::DrawLabels(levels[0], w, h, bx0, by0, bx1, by1, world.labels, 3.0f);
    int lw = w, lh = h;
    while (lw > 1 || lh > 1) {
        std::vector<uint8_t> next;
        cpmap::Downsample(levels.back(), lw, lh, next);
        lw = std::max(1, lw / 2);
        lh = std::max(1, lh / 2);
        levels.push_back(std::move(next));
    }
    baseW = w;
    baseH = h;
    overlay::SetMapLevels(std::move(levels), w, h);
    LOG("map: base picture %dx%d covering %.0f..%.0f, %.0f..%.0f", w, h, bx0, bx1, by0, by1);
}

std::string RecordKey(void* getter, void* ctx, uint64_t id, const char* field) {
    if (!getter || !ctx || !id) return {};
    red::Value rec = red::CallV(getter, ctx, {red::A(id)});
    void* r = rec.Object();
    void* fn = r ? red::MethodOf(r, field, 0) : nullptr;
    if (!fn) return {};
    red::Value s = red::CallV(fn, r, {});
    return s.valid() ? red::StringText(s.data()) : std::string();
}

std::string Text(const std::string& key) {
    if (key.empty()) return {};
    if (key.rfind("LocKey#", 0) == 0) {
        uint64_t n = std::strtoull(key.c_str() + 7, nullptr, 10);
        auto it = world.text.find(n);
        return it != world.text.end() ? it->second : std::string();
    }
    auto it = world.textKeys.find(key);
    return it != world.textKeys.end() ? it->second : key;
}

std::string TextOr(const char* key, const char* fallback) {
    auto it = world.textKeys.find(key);
    return it != world.textKeys.end() && !it->second.empty() ? it->second : std::string(fallback);
}

void ResolveNames(const NameJob& job) {
    Names n;
    void* ctx = GameSystem("GetPlayerSystem");
    void* districtFn = M("TweakDBInterface", "GetDistrictRecord", 1);
    void* ftFn = M("TweakDBInterface", "GetFastTravelPointRecord", 1);
    for (const auto& [pretty, key] : job.districts)
        if (!n.districts.count(pretty)) n.districts[pretty] = RecordKey(districtFn, ctx, red::Tweak("Districts." + key), "LocalizedName");
    for (uint64_t id : job.ft)
        if (id && !n.ft.count(id)) n.ft[id] = RecordKey(ftFn, ctx, id, "DisplayName");
    size_t keyed = 0;
    for (auto& [id, key] : n.ft)
        if (!key.empty()) ++keyed;
    LOG("map: text keys from the game for %zu districts and %zu of %zu fast travel points", n.districts.size(), keyed, n.ft.size());
    {
        std::lock_guard<std::mutex> g(namesLock);
        names = std::move(n);
        namesReady = true;
    }
    namesCv.notify_all();
}

bool IsLandmark(float x, float y) {
    for (const LandmarkSpot& l : kLandmarks)
        if (std::fabs(l.x - x) < 3.0f && std::fabs(l.y - y) < 3.0f) return true;
    return false;
}

std::string AreaName(float x, float y) {
    for (int pass = 0; pass < 2; ++pass)
        for (const cpmap::DistrictArea& d : world.districts)
            if (d.main == (pass == 1) && d.Contains(x, y)) return d.name;
    return {};
}

void BuildPlaces() {
    Names n;
    {
        std::lock_guard<std::mutex> g(namesLock);
        if (namesReady) n = names;
    }
    auto district = [&](const std::string& pretty) {
        auto it = n.districts.find(pretty);
        std::string t = it != n.districts.end() ? Text(it->second) : std::string();
        return t.empty() ? pretty : t;
    };
    for (cpmap::Label& l : world.labels) {
        std::string text = district(l.text);
        if (cpmap::CanDraw(text)) l.text = text;
    }
    std::unordered_map<std::string, const cpmap::DistrictArea*> areaOf;
    for (const cpmap::DistrictArea& d : world.districts) areaOf.emplace(d.name, &d);
    inexact.clear();
    for (cpmap::Place& p : world.places) {
        if (p.kind != cpmap::PlaceKind::District) continue;
        auto it = areaOf.find(p.name);
        const cpmap::RawPin* best = nullptr;
        float bestD = 1e30f;
        if (it != areaOf.end())
            for (const cpmap::RawPin& pin : world.pins)
                if (pin.kind == cpmap::PlaceKind::FastTravel && it->second->Contains(pin.x, pin.y)) {
                    float d = std::hypot(pin.x - it->second->cx, pin.y - it->second->cy);
                    if (d < bestD) {
                        bestD = d;
                        best = &pin;
                    }
                }
        if (best) {
            p.x = best->x;
            p.y = best->y;
            p.z = best->z;
        } else {
            inexact.push_back({p.x, p.y});
        }
    }
    for (cpmap::DistrictArea& d : world.districts) d.name = district(d.name);
    std::unordered_map<std::string, std::string> cats;
    for (const cpmap::VariantInfo& v : cpmap::kVariants) cats[v.variant] = TextOr(v.key, v.fallback);
    std::string apartment = TextOr("UI-MappinTypes-Apartment", "Apartment");
    std::string rent = TextOr("UI-MappinTypes-ApartmentToPurchase", "Apartment for rent");
    std::string ft = TextOr("UI-MappinTypes-FastTravel", "Fast travel");
    std::vector<std::pair<int, cpmap::Place>> out;
    for (cpmap::Place p : world.places) {
        if (p.kind != cpmap::PlaceKind::District) continue;
        p.name = district(p.name);
        out.push_back({0, p});
    }
    std::vector<const cpmap::RawPin*> kept;
    auto closeTo = [&](const cpmap::RawPin& a, cpmap::PlaceKind kind, float r) {
        for (const cpmap::RawPin* b : kept)
            if (b->kind == kind && std::fabs(a.x - b->x) < r && std::fabs(a.y - b->y) < r) return true;
        return false;
    };
    std::vector<const cpmap::RawPin*> order;
    for (const cpmap::RawPin& p : world.pins)
        if (p.variant != "Zzz05_ApartmentToPurchaseVariant") order.push_back(&p);
    for (const cpmap::RawPin& p : world.pins)
        if (p.variant == "Zzz05_ApartmentToPurchaseVariant") order.push_back(&p);
    anchors.clear();
    for (const cpmap::RawPin* pp : order) {
        const cpmap::RawPin& p = *pp;
        cpmap::Place pl;
        pl.x = p.x;
        pl.y = p.y;
        pl.z = p.z;
        pl.hasZ = true;
        std::string area = AreaName(p.x, p.y);
        int group = 6;
        switch (p.kind) {
        case cpmap::PlaceKind::FastTravel: {
            auto it = n.ft.find(p.record);
            std::string name = it != n.ft.end() ? Text(it->second) : std::string();
            if (name.empty()) name = area.empty() ? ft : ft + " - " + area;
            pl.name = name;
            bool landmark = IsLandmark(p.x, p.y);
            pl.kind = landmark ? cpmap::PlaceKind::Landmark : cpmap::PlaceKind::FastTravel;
            group = landmark ? 1 : 6;
            anchors.push_back({p.x, p.y, p.z, p.fx, p.fy});
            break;
        }
        case cpmap::PlaceKind::Apartment: {
            if (closeTo(p, cpmap::PlaceKind::Apartment, 40.0f)) continue;
            const std::string& cat = p.variant == "Zzz05_ApartmentToPurchaseVariant" ? rent : apartment;
            pl.name = area.empty() ? cat : cat + " - " + area;
            pl.kind = cpmap::PlaceKind::Apartment;
            group = 2;
            break;
        }
        default: {
            const cpmap::VariantInfo* v = cpmap::FindVariant(p.variant);
            if (!v || closeTo(p, p.kind, v->merge)) continue;
            const std::string& cat = cats[v->variant];
            pl.name = area.empty() ? cat : cat + " - " + area;
            pl.kind = p.kind;
            group = v->group;
            break;
        }
        }
        kept.push_back(pp);
        out.push_back({group, pl});
    }
    std::stable_sort(out.begin(), out.end(), [](const auto& a, const auto& b) {
        if (a.first != b.first) return a.first < b.first;
        return a.second.name < b.second.name;
    });
    world.places.clear();
    for (auto& [g, p] : out) world.places.push_back(std::move(p));
    LOG("map: %zu places in the list", world.places.size());
}

void PublishPlaces() {
    WithModel([](core::Model& m) {
        m.places.clear();
        std::vector<core::Marker> keep;
        for (const core::Marker& k : m.markers)
            if (k.type == core::MarkerType::Player) keep.push_back(k);
        m.markers = keep;
        for (const cpmap::Place& p : world.places) {
            core::Location l;
            l.name = p.name;
            l.x = p.x;
            l.y = -p.y;
            l.z = p.z;
            l.icon = KindIcon(p.kind);
            m.places.push_back(l);
            if (p.kind == cpmap::PlaceKind::District) continue;
            core::Marker mk;
            mk.type = KindMarker(p.kind);
            mk.name = p.name;
            mk.x = p.x;
            mk.y = -p.y;
            mk.z = p.z;
            mk.icon = KindIcon(p.kind);
            m.markers.push_back(mk);
        }
    });
}

void Failed(const std::string& why) {
    LOG("map: could not read the game's map: %s", why.c_str());
    loadState = 3;
    WithModel([&](core::Model& m) { m.mapWords.empty = "The game's map could not be read: " + why; });
}

void LoadBody() {
    std::string why;
    double t0 = Now();
    if (!cpmap::LoadWorld(world, why, &cancelAll)) {
        Failed(why);
        return;
    }
    LOG("map: %s in %.1f s", world.summary.c_str(), Now() - t0);
    NameJob nj;
    for (const cpmap::DistrictArea& d : world.districts) nj.districts.push_back({d.name, d.key});
    for (const cpmap::RawPin& pin : world.pins)
        if (pin.kind == cpmap::PlaceKind::FastTravel && pin.record) nj.ft.push_back(pin.record);
    Post([nj] { ResolveNames(nj); });
    {
        std::unique_lock<std::mutex> g(namesLock);
        namesCv.wait_for(g, std::chrono::seconds(20), [] { return namesReady || cancelAll.load(); });
    }
    if (cancelAll) return;
    BuildPlaces();
    std::unordered_map<uint64_t, std::string>().swap(world.text);
    std::unordered_map<std::string, std::string>().swap(world.textKeys);
    placesReady = true;
    PublishPlaces();
    BuildBase();
    if (cancelAll) return;
    loadState = 2;
    LOG("map: ready in %.1f s", Now() - t0);
}

void LoadMain() {
    try {
        LoadBody();
    } catch (const std::exception& e) {
        Failed(std::string("error while drawing it (") + e.what() + ")");
    } catch (...) {
        Failed("unknown error while drawing it");
    }
}

void DetailBody() {
    for (;;) {
        View v;
        uint64_t tag = 0;
        {
            std::unique_lock<std::mutex> g(detailLock);
            detailCv.wait(g, [] { return detailQuit || detailWantTag != 0; });
            if (detailQuit) return;
            v = detailWant;
            tag = detailWantTag;
            detailWantTag = 0;
            detailCancel = false;
        }
        detailRendering = true;
        std::vector<uint8_t> img;
        bool ok = cpmap::Render(world.scene, v.x0, v.y0, v.x1, v.y1, v.w, v.h, img, 2, &detailCancel);
        if (ok) cpmap::DrawLabels(img, v.w, v.h, v.x0, v.y0, v.x1, v.y1, world.labels, 1.0f);
        detailRendering = false;
        if (!ok) continue;
        {
            std::lock_guard<std::mutex> g(detailLock);
            detailViews[tag] = v;
        }
        overlay::SetDetail(std::move(img), v.w, v.h, tag);
    }
}

void DetailMain() {
    try {
        DetailBody();
    } catch (const std::exception& e) {
        detailRendering = false;
        LOG("map: close-ups stopped after an error: %s", e.what());
    } catch (...) {
        detailRendering = false;
        LOG("map: close-ups stopped after an unknown error");
    }
}

void AskDetail(const View& v) {
    std::lock_guard<std::mutex> g(detailLock);
    detailWant = v;
    detailWantTag = nextTag++;
    detailCancel = true;
    detailCv.notify_one();
}

bool FindFloor(const V3& at, float hint, float top, float bottom, bool preferSky, float& floorZ, int& scanned) {
    std::vector<float> floors;
    float z = top;
    for (int i = 0; i < 24 && z > bottom; ++i) {
        V3 hit;
        if (!Ray({at.x, at.y, z}, {at.x, at.y, bottom}, hit)) break;
        floors.push_back(hit.z);
        z = hit.z - 0.3f;
    }
    scanned = (int)floors.size();
    float best = 0, bestScore = 1e30f, sky = -1e30f;
    bool any = false, anySky = false;
    for (float f : floors) {
        V3 hit;
        if (Ray({at.x, at.y, f + 0.2f}, {at.x, at.y, f + 1.95f}, hit)) continue;
        if (Blocked({at.x, at.y, f + 0.95f}, {0.3f, 0.3f, 0.8f})) continue;
        float score = std::fabs(f - hint);
        if (score < bestScore) {
            bestScore = score;
            best = f;
            any = true;
        }
        if (preferSky && f > sky && !Ray({at.x, at.y, f + 2.0f}, {at.x, at.y, f + 80.0f}, hit)) {
            sky = f;
            anySky = true;
        }
    }
    if (anySky) floorZ = sky;
    else if (any) floorZ = best;
    return any || anySky;
}

const char* TeleportBlocked() {
    if (st.flags.dead || !st.alive) return "V can't be moved right now";
    if (st.flags.vehicle) return "Get out of the vehicle first, then teleport";
    if (st.flags.scene || st.flags.workspot) return "Finish what V is doing first, then teleport";
    return nullptr;
}

bool RoofLoaded(const V3& at, float top) {
    V3 hit;
    return Ray({at.x, at.y, top + 8.0f}, {at.x, at.y, top - 6.0f}, hit);
}

void ShiftJob(double d) {
    job.start += d;
    job.candSince += d;
    job.landedAt += d;
    job.nextScan += d;
}

bool Inexact(float x, float y) {
    for (const auto& [ix, iy] : inexact)
        if (std::fabs(ix - x) < 0.5f && std::fabs(iy - y) < 0.5f) return true;
    return false;
}

std::vector<V3> Spots(float x, float y, float z, bool exact, bool ready) {
    std::vector<V3> out;
    const Anchor* a = nullptr;
    if (exact && ready)
        for (const Anchor& k : anchors)
            if (std::fabs(k.x - x) < 0.5f && std::fabs(k.y - y) < 0.5f) a = &k;
    if (a && (a->fx != 0 || a->fy != 0)) {
        float rx = a->fy, ry = -a->fx;
        out.push_back({x + a->fx * 1.5f, y + a->fy * 1.5f, z});
        out.push_back({x - a->fx * 1.5f, y - a->fy * 1.5f, z});
        out.push_back({x + rx * 1.3f, y + ry * 1.3f, z});
        out.push_back({x - rx * 1.3f, y - ry * 1.3f, z});
    }
    out.push_back({x, y, z});
    for (float r : {1.5f, 3.0f})
        for (int k = 0; k < 8; ++k) {
            float ang = k * 3.14159265f / 4.0f;
            out.push_back({x + std::cos(ang) * r, y + std::sin(ang) * r, z});
        }
    return out;
}

void StartJob(float mx, float my, float mz, bool useZ, const std::string& name) {
    if (!st.inGame || !st.player) {
        Note("Load a save first, then teleport");
        return;
    }
    if (const char* why = TeleportBlocked()) {
        Note(why);
        return;
    }
    if (st.flags.photo) {
        Note("Close photo mode first, then teleport");
        return;
    }
    float wx = mx, wy = -my;
    bool ready = placesReady.load();
    if (useZ && ready && Inexact(wx, wy)) useZ = false;
    float g = 0, top = 0;
    bool have = ready && world.heights.Sample(wx, wy, g, top);
    float z = useZ ? mz : (have ? g : st.pos.z);
    float yaw = 0;
    GetYaw(st.player, yaw);
    if (!job.active) {
        undoValid = true;
        undoPos = st.pos;
        undoYaw = yaw;
        WithModel([](core::Model& m) { m.canUndoTeleport = true; });
    }
    job = Job{};
    job.active = true;
    job.target = {wx, wy, z};
    job.exactZ = useZ;
    job.start = Now();
    job.yaw = yaw;
    job.name = name;
    job.top = useZ ? z + 3.0f : std::max(z, have ? top : z) + 8.0f;
    job.bottom = useZ ? z - 8.0f : z - 60.0f;
    job.spots = Spots(wx, wy, z, useZ, ready);
    job.distant = Dist(st.pos, {wx, wy, z}) > 150.0f;
    job.gridKnown = have;
    job.gridGround = g;
    job.gridTop = top;
    Teleport(st.player, {wx, wy, z + 1.0f}, yaw);
    LOG("teleport: %s to %.1f %.1f %.1f (%s), scan %.1f..%.1f", name.c_str(), wx, wy, z,
        useZ ? "exact" : have ? "ground from map" : "current height", job.top, job.bottom);
}

void JobTick() {
    if (!job.active || !st.inGame || !st.player) {
        job.active = false;
        return;
    }
    if (const char* why = TeleportBlocked()) {
        job.active = false;
        LOG("teleport stopped: %s", why);
        return;
    }
    if (st.flags.photo || st.flags.menu) {
        ShiftJob(st.dt);
        return;
    }
    double now = Now();
    double t = now - job.start;
    V3 at = job.target;
    if (!job.chosen && t > 20.0) {
        LOG("teleport: no steady floor found near %.1f %.1f, moved back", at.x, at.y);
        job.active = false;
        if (undoValid) Teleport(st.player, {undoPos.x, undoPos.y, undoPos.z + 0.2f}, undoYaw);
        Note("No safe floor was found there, so you were moved back");
        return;
    }
    if (job.chosen) {
        Teleport(st.player, job.landing, job.yaw);
        if (!job.verified) {
            if (now - job.landedAt < 1.0) return;
            if (Blocked(Add(job.landing, {0, 0, 0.95f}), {0.3f, 0.3f, 0.8f})) {
                LOG("teleport: the landing spot turned out to be blocked, looking again");
                job.bad.push_back(job.landIndex);
                job.chosen = false;
                job.haveCand = false;
                return;
            }
            job.verified = true;
        }
        if (++job.settled >= 3) {
            LOG("teleport: landed at %.1f %.1f %.1f after %.2f s", job.landing.x, job.landing.y, job.landing.z, t);
            job.active = false;
        }
        return;
    }
    if (now < job.nextScan) {
        Teleport(st.player, {at.x, at.y, at.z + 1.0f}, job.yaw);
        return;
    }
    job.nextScan = now + 0.25;
    int scannedAll = 0;
    for (int i = 0; i < (int)job.spots.size(); ++i) {
        if (std::find(job.bad.begin(), job.bad.end(), i) != job.bad.end()) continue;
        const V3& spot = job.spots[(size_t)i];
        float floor = 0;
        int scanned = 0;
        bool ok = FindFloor(spot, at.z, job.top, job.bottom, !job.exactZ, floor, scanned);
        scannedAll += scanned;
        if (!ok) continue;
        if (!job.haveCand || job.candIndex != i || std::fabs(job.candZ - floor) > 0.3f) {
            job.haveCand = true;
            job.candIndex = i;
            job.candZ = floor;
            job.candSince = now;
        }
        bool settledScan = now - job.candSince >= 0.5 || t > 8.0;
        bool waited = t >= (job.distant ? 1.5 : 0.3);
        bool roofPending = !job.exactZ && job.distant && job.gridKnown && job.gridTop > job.gridGround + 3.0f && floor < job.gridTop - 2.0f &&
                           t < 6.0 && !RoofLoaded(at, job.gridTop);
        if (settledScan && waited && !roofPending) {
            job.chosen = true;
            job.landIndex = i;
            job.landing = {spot.x, spot.y, floor + 0.05f};
            job.landedAt = now;
            job.settled = 0;
            Teleport(st.player, job.landing, job.yaw);
            LOG("teleport: floor found %.1f m from the target at height %.1f", Dist({spot.x, spot.y, 0}, {at.x, at.y, 0}), floor);
            return;
        }
        Teleport(st.player, {at.x, at.y, at.z + 1.0f}, job.yaw);
        return;
    }
    job.haveCand = false;
    if (scannedAll == 0 && t > 10.0 && (int)t != job.lastReport) {
        job.lastReport = (int)t;
        LOG("teleport: still waiting for the ground to load at %.1f %.1f", at.x, at.y);
    }
    Teleport(st.player, {at.x, at.y, at.z + 1.0f}, job.yaw);
}

void UpdatePlayer() {
    if (!st.inGame) return;
    float yaw = 0;
    GetYaw(st.player, yaw);
    float r = yaw * 3.14159265f / 180.0f;
    float sa = std::atan2(-std::cos(r), -std::sin(r));
    V3 p = st.pos;
    WithModel([&](core::Model& m) {
        core::Marker* me = nullptr;
        for (core::Marker& k : m.markers)
            if (k.type == core::MarkerType::Player) me = &k;
        if (!me) {
            m.markers.insert(m.markers.begin(), core::Marker{});
            me = &m.markers.front();
            me->type = core::MarkerType::Player;
            me->name = "You";
        }
        me->x = p.x;
        me->y = -p.y;
        me->z = p.z;
        me->yaw = sa;
        m.inWorld = true;
    });
}

}

void MapInit(core::Model& m) {
    cpmap::SetClassifier([](const std::string& t) {
        void* ty = red::Type(t);
        if (!ty) return cpmap::TypeKind::Unknown;
        red::Kind k = red::KindOf(ty);
        if (k == red::Kind::Enum) return cpmap::TypeKind::Enum;
        if (k == red::Kind::BitField) return cpmap::TypeKind::BitField;
        if (k == red::Kind::Class) return cpmap::TypeKind::Struct;
        return cpmap::TypeKind::Unknown;
    });
    m.mapDrawn = true;
    m.mapWords.chips = {"Fast travel", "Shops", "V's homes", "Places"};
    m.mapWords.empty = "Drawing the map from your game...";
    m.mapWords.photos = "";
    m.mapWords.photosMore = "";
    m.mapWords.search = "Search places";
    m.teleport = [](float x, float y, float z, bool useZ) { Post([=] { StartJob(x, y, z, useZ, useZ ? "place" : "map point"); }); };
    m.undoTeleport = [] {
        Post([] {
            if (!undoValid || !st.player) return;
            if (const char* why = TeleportBlocked()) {
                Note(why);
                return;
            }
            if (st.flags.photo) {
                Note("Close photo mode first, then teleport");
                return;
            }
            job.active = false;
            Teleport(st.player, {undoPos.x, undoPos.y, undoPos.z + 0.2f}, undoYaw);
            undoValid = false;
            WithModel([](core::Model& mm) { mm.canUndoTeleport = false; });
        });
    };
    Ready("map", true);
}

void MapTick() {
    if (loadState == 0 && st.inGame) {
        loadState = 1;
        loader = new std::thread(LoadMain);
        detailWorker = new std::thread(DetailMain);
    }
    UpdatePlayer();
    JobTick();
}

void MapOff() {
    job.active = false;
}

void MapTexture(uint64_t tex) {
    baseTex = tex;
    WithModel([&](core::Model& m) {
        m.mapTexture = tex;
        m.mapMinX = bx0;
        m.mapMinY = by0;
        m.mapMaxX = bx1;
        m.mapMaxY = by1;
    });
}

void MapAfterMenu() {
    uint64_t base = baseTex.load();
    if (!base || loadState != 2) return;
    ImGuiContext* ctx = ImGui::GetCurrentContext();
    if (!ctx) return;
    for (ImGuiWindow* win : ctx->Windows) {
        if (!win || !win->Active || !win->DrawList) continue;
        ImDrawList* dl = win->DrawList;
        for (ImDrawCmd& cmd : dl->CmdBuffer) {
            if (cmd.UserCallback || cmd.ElemCount != 6 || cmd.TexRef._TexData || cmd.TexRef._TexID != (ImTextureID)base) continue;
            ImDrawVert* v[6];
            float px0 = 1e30f, py0 = 1e30f, px1 = -1e30f, py1 = -1e30f;
            for (int k = 0; k < 6; ++k) {
                v[k] = &dl->VtxBuffer[(int)(cmd.VtxOffset + dl->IdxBuffer[(int)cmd.IdxOffset + k])];
                px0 = std::min(px0, v[k]->pos.x);
                py0 = std::min(py0, v[k]->pos.y);
                px1 = std::max(px1, v[k]->pos.x);
                py1 = std::max(py1, v[k]->pos.y);
            }
            if (px1 - px0 < 2 || py1 - py0 < 2) return;
            float cx0 = std::max(px0, cmd.ClipRect.x), cy0 = std::max(py0, cmd.ClipRect.y);
            float cx1 = std::min(px1, cmd.ClipRect.z), cy1 = std::min(py1, cmd.ClipRect.w);
            if (cx1 - cx0 < 2 || cy1 - cy0 < 2) return;
            auto toMap = [&](float sx, float sy, float& mx, float& my) {
                mx = bx0 + (sx - px0) / (px1 - px0) * (bx1 - bx0);
                my = by0 + (sy - py0) / (py1 - py0) * (by1 - by0);
            };
            View vis;
            toMap(cx0, cy0, vis.x0, vis.y0);
            toMap(cx1, cy1, vis.x1, vis.y1);
            vis.w = (int)std::ceil(cx1 - cx0);
            vis.h = (int)std::ceil(cy1 - cy0);
            float texels = (vis.x1 - vis.x0) / (bx1 - bx0) * baseW;
            bool magnified = vis.w > texels * 1.15f;
            double now = Now();
            if (!Same(vis, lastSeen, 0.002f)) {
                lastSeen = vis;
                viewChangedAt = now;
            }
            if (magnified && now - viewChangedAt > 0.12 && !Same(vis, lastAsked, 0.002f)) {
                View want = vis;
                float mxw = (vis.x1 - vis.x0) * 0.15f, myw = (vis.y1 - vis.y0) * 0.15f;
                want.x0 -= mxw;
                want.x1 += mxw;
                want.y0 -= myw;
                want.y1 += myw;
                want.w = std::min(4096, (int)std::ceil(vis.w * 1.3f));
                want.h = std::min(4096, (int)std::ceil(vis.h * 1.3f));
                lastAsked = vis;
                lastAskAt = now;
                AskDetail(want);
            }
            if (!magnified || !detailValid || !detailTex) return;
            const View& d = detailHave;
            if (vis.x0 < d.x0 || vis.y0 < d.y0 || vis.x1 > d.x1 || vis.y1 > d.y1) return;
            float dpx = d.w / (d.x1 - d.x0);
            float needPx = vis.w / (vis.x1 - vis.x0);
            if (dpx < needPx * 0.7f) return;
            float u0 = (vis.x0 - d.x0) / (d.x1 - d.x0), u1 = (vis.x1 - d.x0) / (d.x1 - d.x0);
            float w0 = (vis.y0 - d.y0) / (d.y1 - d.y0), w1 = (vis.y1 - d.y0) / (d.y1 - d.y0);
            for (int k = 0; k < 6; ++k) {
                ImDrawVert* p = v[k];
                bool right = p->pos.x > (px0 + px1) * 0.5f, bottom = p->pos.y > (py0 + py1) * 0.5f;
                p->pos.x = right ? cx1 : cx0;
                p->pos.y = bottom ? cy1 : cy0;
                p->uv.x = right ? u1 : u0;
                p->uv.y = bottom ? w1 : w0;
            }
            cmd.TexRef = ImTextureRef((ImTextureID)detailTex);
            return;
        }
    }
}

void MapDetailReady(uint64_t tex, uint64_t tag) {
    std::lock_guard<std::mutex> g(detailLock);
    auto it = detailViews.find(tag);
    if (it == detailViews.end()) return;
    detailHave = it->second;
    detailViews.clear();
    detailTex = tex;
    detailValid = true;
}

bool MapBusy() {
    bool running = (loader && loader->joinable()) || (detailWorker && detailWorker->joinable());
    if (running) {
        {
            std::lock_guard<std::mutex> g(namesLock);
            cancelAll = true;
        }
        namesCv.notify_all();
        {
            std::lock_guard<std::mutex> g(detailLock);
            detailQuit = true;
            detailCancel = true;
        }
        detailCv.notify_all();
        if (loader && loader->joinable()) loader->join();
        if (detailWorker && detailWorker->joinable()) detailWorker->join();
    }
    return false;
}

}
