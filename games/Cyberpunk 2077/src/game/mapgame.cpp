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
#include <condition_variable>
#include <mutex>
#include <thread>

namespace cp {

namespace {

constexpr int kBase = 4096;
constexpr int kTile = 512;

std::atomic<int> loadState{0};
std::atomic<bool> cancelAll{false};
std::thread loader;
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
std::thread detailWorker;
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
};

Job job;
bool undoValid = false;
V3 undoPos;
float undoYaw = 0;

Fn fSpatial{"gameSpatialQueriesSystem", "SyncRaycastByCollisionGroup", 6};

const char* KindIcon(cpmap::PlaceKind k) {
    switch (k) {
    case cpmap::PlaceKind::District: return ICON_MAP;
    case cpmap::PlaceKind::FastTravel: return ICON_NAVIGATION;
    case cpmap::PlaceKind::Ripperdoc: return ICON_ACTIVITY;
    case cpmap::PlaceKind::GunShop: return ICON_CROSSHAIR;
    case cpmap::PlaceKind::ClothingShop: return ICON_PACKAGE;
    case cpmap::PlaceKind::Apartment: return ICON_HOUSE;
    case cpmap::PlaceKind::Landmark: return ICON_LANDMARK;
    default: return ICON_MAP_PIN;
    }
}

core::MarkerType KindMarker(cpmap::PlaceKind k) {
    switch (k) {
    case cpmap::PlaceKind::FastTravel: return core::MarkerType::Vehicle;
    case cpmap::PlaceKind::Ripperdoc:
    case cpmap::PlaceKind::GunShop:
    case cpmap::PlaceKind::ClothingShop: return core::MarkerType::Base;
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

void LoadMain() {
    std::string why;
    double t0 = Now();
    if (!cpmap::LoadWorld(world, why, &cancelAll)) {
        LOG("map: could not read the game's map: %s", why.c_str());
        loadState = 3;
        WithModel([&](core::Model& m) { m.mapWords.empty = "The game's map could not be read: " + why; });
        return;
    }
    LOG("map: %s in %.1f s", world.summary.c_str(), Now() - t0);
    PublishPlaces();
    BuildBase();
    if (cancelAll) return;
    loadState = 2;
    LOG("map: ready in %.1f s", Now() - t0);
}

void DetailMain() {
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

void AskDetail(const View& v) {
    std::lock_guard<std::mutex> g(detailLock);
    detailWant = v;
    detailWantTag = nextTag++;
    detailCancel = true;
    detailCv.notify_one();
}

bool Raycast(const V3& from, const V3& to, V3& hit) {
    void* sq = Sys("gameSpatialQueriesSystem");
    void* fn = fSpatial.Get();
    if (!sq || !fn) return false;
    red::Vec4 a{from.x, from.y, from.z, 1}, b{to.x, to.y, to.z, 1};
    uint64_t group = red::AddName("Static");
    void* resType = red::ParamType(fn, 3);
    red::Value res(resType);
    red::Value ok;
    if (!red::Call(fn, sq, {red::A(a), red::A(b), red::A(group), red::A(res), red::N(0), red::N(0)}, &ok)) return false;
    if (!ok.Get<bool>()) return false;
    red::Vec4 p = *(red::Vec4*)res.data();
    hit = {p.x, p.y, p.z};
    return true;
}

float FloorBelow(const V3& at, float above, float below, bool& found) {
    V3 hit;
    found = Raycast({at.x, at.y, at.z + above}, {at.x, at.y, at.z - below}, hit);
    return found ? hit.z : at.z;
}

void StartJob(float mx, float my, float mz, bool useZ, const std::string& name) {
    if (!st.inGame || !st.player) {
        Note("Load a save first, then teleport");
        return;
    }
    float wx = mx, wy = -my;
    float g = 0, top = 0;
    bool have = world.heights.Sample(wx, wy, g, top);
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
    Teleport(st.player, {wx, wy, z + 1.0f}, yaw);
    LOG("teleport: %s to %.1f %.1f %.1f (%s)", name.c_str(), wx, wy, z, useZ ? "exact" : have ? "ground from map" : "current height");
}

void JobTick() {
    if (!job.active || !st.inGame || !st.player) {
        job.active = false;
        return;
    }
    double t = Now() - job.start;
    bool found = false;
    V3 at = job.target;
    float floor = FloorBelow(at, job.exactZ ? 3.0f : 40.0f, job.exactZ ? 10.0f : 120.0f, found);
    if (found) {
        float z = floor + 0.05f;
        Teleport(st.player, {at.x, at.y, z}, job.yaw);
        if (++job.settled >= 3) {
            LOG("teleport: landed at %.1f %.1f %.1f after %.2f s", at.x, at.y, z, t);
            job.active = false;
        }
        return;
    }
    if (t > 6.0) {
        LOG("teleport: no floor found under %.1f %.1f, left at %.1f", at.x, at.y, at.z);
        job.active = false;
        return;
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
    m.mapWords.chips = {"Fast travel", "Shops", "V's homes", "Landmarks"};
    m.mapWords.empty = "Drawing the map from your game...";
    m.mapWords.photos = "";
    m.mapWords.photosMore = "";
    m.mapWords.search = "Search places";
    m.teleport = [](float x, float y, float z, bool useZ) { Post([=] { StartJob(x, y, z, useZ, useZ ? "place" : "map point"); }); };
    m.undoTeleport = [] {
        Post([] {
            if (!undoValid || !st.player) return;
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
        loader = std::thread(LoadMain);
        detailWorker = std::thread(DetailMain);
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
    if (loader.joinable() || detailWorker.joinable()) {
        cancelAll = true;
        {
            std::lock_guard<std::mutex> g(detailLock);
            detailQuit = true;
            detailCancel = true;
        }
        detailCv.notify_all();
        if (loader.joinable()) loader.join();
        if (detailWorker.joinable()) detailWorker.join();
    }
    return false;
}

}
