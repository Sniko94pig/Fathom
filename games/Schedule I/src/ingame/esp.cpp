#include "ingame/cheats.h"
#include "ingame/espview.h"
#include "ui/ui.h"
#include "imgui.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <mutex>
#include <string>
#include <vector>

namespace schedule1 {

namespace {

using il2::Class;
using il2::Method;
using il2::Object;
using un::Fld;
using un::Vec3;

enum Kind { kCustomer, kWaiting, kPolice, kDealer, kBenzies, kWorker, kSupplier, kOther, kCar, kOwnCar };

struct Mat4 {
    float m[16];
};

struct Dot {
    Vec3 pos;
    Vec3 fwd{0, 0, 1};
    float height = 1.8f, w = 0, l = 0;
    int kind = kOther;
    bool car = false;
    std::string name;
    float dist = 0;
    float health = -1;
};

struct Track {
    uint32_t h = 0;
    int kind = kOther;
    bool car = false;
    std::string name;
    float height = 1.8f, w = 0, l = 0, health = -1;
};

struct View {
    bool on = false;
    float vp[16]{};
    std::vector<Dot> dots;
    bool box = true, name = true, distance = true, health = true;
};

struct Refs {
    Class *car = nullptr, *manager = nullptr;
    Fld mAll, carVisible, carModel;
    Method *carName = nullptr, *dims = nullptr, *owned = nullptr, *w2c = nullptr, *proj = nullptr;
} R;

bool ready = false;
std::mutex viewLock;
View staged;
std::vector<Track> tracks;
double lastScan = -10.0;
bool shown = false;

bool Finite(Vec3 v) { return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z); }

bool Matrix(Method* m, Object* cam, Mat4& out) {
    if (!m) return false;
    bool ok = false;
    Object* r = un::Call(m, cam, {}, &ok);
    if (!ok || !r) return false;
    void* p = il2::Unbox(r);
    if (!p) return false;
    std::memcpy(out.m, p, sizeof(out.m));
    for (float f : out.m)
        if (!std::isfinite(f)) return false;
    return true;
}

Mat4 Mul(const Mat4& a, const Mat4& b) {
    Mat4 c{};
    for (int col = 0; col < 4; ++col)
        for (int row = 0; row < 4; ++row) {
            float s = 0;
            for (int k = 0; k < 4; ++k) s += a.m[k * 4 + row] * b.m[col * 4 + k];
            c.m[col * 4 + row] = s;
        }
    return c;
}

void FreeTracks() {
    for (Track& t : tracks)
        if (t.h) il2::Unpin(t.h);
    tracks.clear();
}

void Hide() {
    {
        std::lock_guard<std::mutex> g(viewLock);
        staged.on = false;
        staged.dots.clear();
    }
    FreeTracks();
    shown = false;
    lastScan = -10.0;
}

int NpcColorKind(Object* npc, const Snap& s, bool& want) {
    NpcKind k = KindOf(npc);
    want = false;
    switch (k) {
    case NpcKind::Customer:
        if (s.On("esp_active") && NpcWaiting(npc)) {
            want = true;
            return kWaiting;
        }
        want = s.On("esp_customers");
        return kCustomer;
    case NpcKind::Police: want = s.On("esp_police"); return kPolice;
    case NpcKind::Dealer: want = s.On("esp_dealers"); return kDealer;
    case NpcKind::Benzies: want = s.On("esp_benzies"); return kBenzies;
    case NpcKind::Worker: want = s.On("esp_workers"); return kWorker;
    case NpcKind::Supplier: want = s.On("esp_suppliers"); return kSupplier;
    default: want = s.On("esp_others"); return kOther;
    }
}

std::string CarName(Object* car) {
    Object* s = R.carName ? un::Call(R.carName, car) : nullptr;
    std::string n = s ? il2::Str(s) : std::string();
    return n.empty() ? "Car" : n;
}

void Scan(const Ctx& c, Vec3 eye, float range) {
    FreeTracks();
    for (Object* npc : Npcs()) {
        if (!npc) continue;
        Vec3 p = un::Position(npc);
        if (!Finite(p) || un::Dist(p, eye) > range + 20.0f) continue;
        bool want = false;
        int kind = NpcColorKind(npc, c.s, want);
        if (!want || !NpcUp(npc)) continue;
        Track t;
        t.h = il2::Weak(npc);
        t.kind = kind;
        t.name = NpcName(npc);
        t.height = NpcHeight(npc);
        t.health = NpcHealth(npc);
        tracks.push_back(t);
    }
    if (!c.s.On("esp_vehicles") || !R.manager) return;
    Object* mgr = Singleton(R.manager);
    if (!mgr) return;
    for (Object* car : il2::ListItems(un::Ref(mgr, R.mAll))) {
        if (!un::Alive(car)) continue;
        if (R.carVisible && !R.carVisible.isStatic && !un::Val<bool>(car, R.carVisible, true)) continue;
        Object* body = R.carModel && !R.carModel.isStatic ? un::Ref(car, R.carModel) : nullptr;
        if (body && un::Alive(body) && un::E.goActiveInHierarchy && !un::CallBool(un::E.goActiveInHierarchy, body)) continue;
        Vec3 p = un::Position(car);
        if (!Finite(p) || un::Dist(p, eye) > range + 20.0f) continue;
        Track t;
        t.h = il2::Weak(car);
        t.car = true;
        t.kind = R.owned && un::CallBool(R.owned, car) ? kOwnCar : kCar;
        t.name = CarName(car);
        Vec3 d = R.dims ? un::CallVec3(R.dims, car, {}, Vec3{2.0f, 1.6f, 4.5f}) : Vec3{2.0f, 1.6f, 4.5f};
        if (!Finite(d) || d.x < 0.5f || d.x > 20.0f || d.z < 0.5f || d.z > 40.0f) d = {2.0f, 1.6f, 4.5f};
        t.w = d.x;
        t.height = d.y;
        t.l = d.z;
        tracks.push_back(t);
    }
}

bool Supported(const std::string& id) {
    if (!ready) return false;
    static const char* ids[] = {"esp",          "esp_box",     "esp_name",     "esp_distance", "esp_health",    "esp_range",
                                "esp_customers", "esp_active", "esp_police",   "esp_dealers",  "esp_benzies",   "esp_workers",
                                "esp_suppliers", "esp_others", "esp_vehicles"};
    for (const char* s : ids)
        if (id == s) return true;
    return false;
}

bool Resolve(std::string& err) {
    R.car = un::C("Assembly-CSharp", "ScheduleOne.Vehicles", "LandVehicle");
    R.manager = un::C("Assembly-CSharp", "ScheduleOne.Vehicles", "VehicleManager");
    R.mAll = un::F(R.manager, "AllVehicles");
    R.carVisible = un::F(R.car, "<IsVisible>k__BackingField");
    R.carModel = un::F(R.car, "vehicleModel");
    R.carName = un::M(R.car, "get_VehicleName", 0);
    R.dims = un::M(R.car, "get_BoundingBoxDimensions", 0);
    R.owned = un::M(R.car, "get_IsPlayerOwned", 0);
    R.w2c = un::E.camera ? un::M(un::E.camera, "get_worldToCameraMatrix", 0) : nullptr;
    R.proj = un::E.camera ? un::M(un::E.camera, "get_projectionMatrix", 0) : nullptr;
    ready = R.w2c && R.proj && un::E.camMain && NpcsReady();
    if (!ready) err = "the camera or the people list was not found";
    return ready;
}

void Tick(const Ctx& c) {
    bool on = c.inWorld && !c.stopping && c.player && c.cheats && c.s.On("esp");
    if (!on) {
        if (shown) Hide();
        return;
    }
    Object* cam = un::MainCamera();
    Mat4 v, p;
    if (!cam || !Matrix(R.w2c, cam, v) || !Matrix(R.proj, cam, p)) {
        if (shown) Hide();
        return;
    }
    float range = std::clamp(c.s.Value("esp_range", 150.0f), 10.0f, 1000.0f);
    Vec3 eye = un::Position(cam);
    if (c.now - lastScan > 0.3) {
        Scan(c, eye, range);
        lastScan = c.now;
    }
    std::vector<Dot> dots;
    dots.reserve(tracks.size());
    for (const Track& t : tracks) {
        Object* o = il2::Pinned(t.h);
        if (!o || !un::Alive(o)) continue;
        Dot d;
        d.height = t.height;
        if (t.car) d.pos = un::Position(o);
        else if (!NpcBody(o, d.pos, d.height)) continue;
        if (!Finite(d.pos)) continue;
        d.dist = un::Dist(d.pos, eye);
        if (d.dist > range) continue;
        d.kind = t.kind;
        d.car = t.car;
        d.name = t.name;
        d.health = t.health;
        if (t.car) {
            d.w = t.w;
            d.l = t.l;
            d.fwd = un::Forward(o);
            if (!Finite(d.fwd)) d.fwd = {0, 0, 1};
        }
        dots.push_back(std::move(d));
    }
    Mat4 vp = Mul(p, v);
    std::lock_guard<std::mutex> g(viewLock);
    staged.on = true;
    std::memcpy(staged.vp, vp.m, sizeof(vp.m));
    staged.dots.swap(dots);
    staged.box = c.s.On("esp_box");
    staged.name = c.s.On("esp_name");
    staged.distance = c.s.On("esp_distance");
    staged.health = c.s.On("esp_health");
    shown = true;
}

void Release(const Ctx&) {
    Hide();
    ForgetNpcs();
}

}

const Group& EspGroup() {
    static Group g{"Esp", &Resolve, &Supported, &Tick, nullptr, &Release, nullptr, nullptr};
    return g;
}

}

namespace espview {

namespace {

using schedule1::Dot;
using un::Vec3;

bool Project(const float* vp, Vec3 p, ImVec2 ds, ImVec2& out) {
    float x = vp[0] * p.x + vp[4] * p.y + vp[8] * p.z + vp[12];
    float y = vp[1] * p.x + vp[5] * p.y + vp[9] * p.z + vp[13];
    float w = vp[3] * p.x + vp[7] * p.y + vp[11] * p.z + vp[15];
    if (w < 0.05f) return false;
    out.x = (x / w * 0.5f + 0.5f) * ds.x;
    out.y = (1.0f - (y / w * 0.5f + 0.5f)) * ds.y;
    return std::isfinite(out.x) && std::isfinite(out.y);
}

ImU32 Color(int kind, float a) {
    static const float c[10][3] = {{120, 200, 255}, {80, 255, 140}, {80, 140, 255},  {205, 125, 255}, {255, 72, 72},
                                   {60, 220, 200},  {255, 172, 64}, {205, 205, 205}, {235, 235, 235}, {110, 255, 110}};
    int k = std::clamp(kind, 0, 9);
    return IM_COL32((int)c[k][0], (int)c[k][1], (int)c[k][2], (int)(255 * a));
}

bool Rect(const float* vp, const Dot& d, ImVec2 ds, ImVec2& lo, ImVec2& hi) {
    lo = ImVec2(1e9f, 1e9f);
    hi = ImVec2(-1e9f, -1e9f);
    auto take = [&](Vec3 p) {
        ImVec2 s;
        if (!Project(vp, p, ds, s)) return false;
        lo.x = std::min(lo.x, s.x);
        lo.y = std::min(lo.y, s.y);
        hi.x = std::max(hi.x, s.x);
        hi.y = std::max(hi.y, s.y);
        return true;
    };
    if (d.car) {
        Vec3 f = un::Norm(un::Flat(d.fwd));
        if (un::Len(f) < 0.5f) f = {0, 0, 1};
        Vec3 r{f.z, 0, -f.x};
        for (int i = 0; i < 8; ++i) {
            float sx = (i & 1) ? 0.5f : -0.5f, sz = (i & 2) ? 0.5f : -0.5f, sy = (i & 4) ? 1.0f : 0.0f;
            Vec3 p = un::Add(d.pos, un::Add(un::Mul(r, sx * d.w), un::Mul(f, sz * d.l)));
            p.y += sy * d.height - d.height * 0.5f;
            if (!take(p)) return false;
        }
        return true;
    }
    ImVec2 feet, head;
    if (!Project(vp, d.pos, ds, feet) || !Project(vp, {d.pos.x, d.pos.y + d.height, d.pos.z}, ds, head)) return false;
    float h = std::fabs(feet.y - head.y);
    float w = h * 0.42f;
    float cx = (feet.x + head.x) * 0.5f;
    lo = ImVec2(cx - w * 0.5f, std::min(feet.y, head.y));
    hi = ImVec2(cx + w * 0.5f, std::max(feet.y, head.y));
    return true;
}

}

void Draw(float scale) {
    std::lock_guard<std::mutex> g(schedule1::viewLock);
    const schedule1::View& v = schedule1::staged;
    if (!v.on || v.dots.empty()) return;
    ImDrawList* dl = ImGui::GetBackgroundDrawList();
    ImVec2 ds = ImGui::GetIO().DisplaySize;
    ImFont* font = ui::T().medium ? ui::T().medium : ImGui::GetFont();
    float fs = std::clamp(13.0f * scale, 10.0f, 22.0f);
    float pad = 2.0f * std::max(1.0f, scale);
    for (const Dot& d : v.dots) {
        ImVec2 lo, hi;
        if (!Rect(v.vp, d, ds, lo, hi)) continue;
        if (hi.x < 0 || hi.y < 0 || lo.x > ds.x || lo.y > ds.y) continue;
        if (hi.x - lo.x > ds.x * 2.0f || hi.y - lo.y > ds.y * 2.0f) continue;
        float fade = std::clamp(1.2f - d.dist / 400.0f, 0.55f, 1.0f);
        ImU32 col = Color(d.kind, fade);
        ImU32 shadow = IM_COL32(0, 0, 0, (int)(150 * fade));
        if (v.box) {
            dl->AddRect(ImVec2(lo.x - 1, lo.y - 1), ImVec2(hi.x + 1, hi.y + 1), shadow, 0.0f, 3.0f);
            dl->AddRect(lo, hi, col, 0.0f, 1.5f);
        }
        float cx = (lo.x + hi.x) * 0.5f;
        if (v.name && !d.name.empty()) {
            ImVec2 ts = font->CalcTextSizeA(fs, 1e9f, 0, d.name.c_str());
            ImVec2 at(cx - ts.x * 0.5f, lo.y - ts.y - pad);
            dl->AddText(font, fs, ImVec2(at.x + 1, at.y + 1), shadow, d.name.c_str());
            dl->AddText(font, fs, at, col, d.name.c_str());
        }
        if (v.distance) {
            std::string t = std::to_string((int)std::lround(d.dist)) + " m";
            ImVec2 ts = font->CalcTextSizeA(fs * 0.9f, 1e9f, 0, t.c_str());
            ImVec2 at(cx - ts.x * 0.5f, hi.y + pad);
            dl->AddText(font, fs * 0.9f, ImVec2(at.x + 1, at.y + 1), shadow, t.c_str());
            dl->AddText(font, fs * 0.9f, at, IM_COL32(255, 255, 255, (int)(220 * fade)), t.c_str());
        }
        if (v.health && !d.car && d.health >= 0.0f) {
            float bw = 3.0f * std::max(1.0f, scale);
            ImVec2 a(lo.x - bw - 3.0f, lo.y), b(lo.x - 3.0f, hi.y);
            dl->AddRectFilled(ImVec2(a.x - 1, a.y - 1), ImVec2(b.x + 1, b.y + 1), shadow);
            float hh = (b.y - a.y) * std::clamp(d.health, 0.0f, 1.0f);
            float t = std::clamp(d.health, 0.0f, 1.0f);
            ImU32 hc = IM_COL32((int)(255 * (1.0f - t)), (int)(220 * t + 35), 60, (int)(255 * fade));
            dl->AddRectFilled(ImVec2(a.x, b.y - hh), b, hc);
        }
    }
}

void Clear() {
    std::lock_guard<std::mutex> g(schedule1::viewLock);
    schedule1::staged.on = false;
    schedule1::staged.dots.clear();
}

}
