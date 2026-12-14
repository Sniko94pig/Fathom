#include "ingame/cheats.h"
#include "ingame/log.h"
#include "ingame/patch.h"
#include "ui/icons.h"
#include <windows.h>
#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

namespace schedule1 {

namespace {

using il2::Class;
using il2::Method;
using il2::Object;
using un::Fld;
using un::Quat;
using un::RayHit;
using un::Vec3;

const float kPi = 3.14159265f;
const int kMask = ~(1 << 2);
const float kSky = 150.0f;
const float kTop = 600.0f;
const float kMargin = 0.35f;
const float kRingStep = 3.0f;
const float kRingMax = 30.0f;
const float kBand = 3.0f;
const float kFlySpeed = 20.0f;
const float kFlyBoost = 2.5f;
const float kFlyTurn = 1.6f;
const int kPerClick = 10;
const int kMaxSpawned = 30;
const Vec3 kDown{0, -1, 0};

using RayFn = bool (*)(const Vec3*, const Vec3*, RayHit*, float, int, int, const void*);

struct Refs {
    Class *car = nullptr, *manager = nullptr, *player = nullptr, *movement = nullptr, *box = nullptr, *input = nullptr, *loader = nullptr;
    Fld vRb, vBox, vTop, vGear, vDriver, vGuid;
    Fld mPrefabs, mOwned;
    Fld pmVehicle, lPath;
    Method *name = nullptr, *code = nullptr, *dims = nullptr, *setTransform = nullptr, *exitCar = nullptr, *occupied = nullptr,
           *parked = nullptr, *exitParkNet = nullptr, *exitPark = nullptr, *destroy = nullptr, *spawn = nullptr, *setServer = nullptr,
           *setLocal = nullptr, *isOwned = nullptr;
    Method *pmTeleport = nullptr, *inVehicle = nullptr, *isTyping = nullptr;
    Method *boxCenter = nullptr, *trPoint = nullptr, *trInverse = nullptr, *rbAngular = nullptr, *rbRotation = nullptr;
} R;

struct Avail {
    bool car = false, speed = false, fly = false, flip = false, withCar = false, foot = false, bring = false, spawn = false;
} A;

struct Size {
    float w = 2.2f, h = 1.8f, l = 4.8f, pivot = 0.9f;
};

struct Spot {
    Vec3 g;
    float yaw = 0;
};

struct Undo {
    bool have = false;
    bool withCar = false;
    Vec3 pos, feet;
    Quat rot;
    patch::Hold car;
};

struct Pending {
    bool on = false;
    bool known = false;
    bool remember = true;
    Vec3 target;
    double since = 0;
    int outFrames = 0;
};

RayFn rayFn = nullptr;
core::Model* mdl = nullptr;
std::mutex* mlock = nullptr;
patch::Scaled topState, gearState;
patch::Hold flyRb;
bool flyGravity = true;
float flyYaw = 0;
double lastUpright = -10.0;
double lastList = -10.0;
std::vector<core::Item> shown;
std::vector<uint32_t> spawned;
using CarId = std::array<uint8_t, 16>;
std::vector<CarId> carsWaiting;
std::wstring carsFile;
bool carsRead = false;
bool carsDirty = false;
double carsDirtyAt = 0.0;
std::vector<uint32_t> guestCars;
ULONGLONG guestCarsAt = 0;
Undo undo;
Pending pend;

bool Inst(const Fld& f) { return f && !f.isStatic; }

bool Finite(Vec3 v) { return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z); }

bool Ray(Vec3 o, Vec3 d, float dist, RayHit& hit) {
    hit = RayHit{};
    if (rayFn) return rayFn(&o, &d, &hit, dist, kMask, 1, un::E.raycast);
    return un::Raycast(o, d, dist, hit, kMask, 1);
}

bool V3(Method* m, void* self, std::initializer_list<void*> args, Vec3& out) {
    if (!m) return false;
    bool ok = false;
    Object* r = un::Call(m, self, args, &ok);
    if (!ok || !r) return false;
    out = il2::Result<Vec3>(r, Vec3{});
    return Finite(out);
}

float Flat2(Vec3 a, Vec3 b) {
    float dx = a.x - b.x, dz = a.z - b.z;
    return std::sqrt(dx * dx + dz * dz);
}

Vec3 Fwd(float yaw) { return {std::sin(yaw), 0, std::cos(yaw)}; }

Vec3 Rgt(float yaw) { return {std::cos(yaw), 0, -std::sin(yaw)}; }

Quat YawQuat(float yaw) { return {0, std::sin(yaw * 0.5f), 0, std::cos(yaw * 0.5f)}; }

float YawOf(Object* o) {
    Vec3 f = un::Forward(o);
    return std::atan2(f.x, f.z);
}

float ViewYaw(Object* player) {
    Object* cam = un::MainCamera();
    Vec3 f = cam ? un::Forward(cam) : un::Forward(player);
    if (std::fabs(f.x) + std::fabs(f.z) < 1e-3f) f = un::Forward(player);
    return std::atan2(f.x, f.z);
}

std::string Text(Method* m, Object* o) {
    Object* s = m && o ? un::Call(m, o) : nullptr;
    return s ? il2::Str(s) : std::string();
}

std::string Name(Object* car) {
    std::string n = Text(R.name, car);
    return n.empty() ? "car" : n;
}

std::string Code(Object* car) { return Text(R.code, car); }

Size SizeOf(Object* car) {
    Size s;
    if (!car) return s;
    Vec3 d;
    if (V3(R.dims, car, {}, d) && d.x > 0.5f && d.y > 0.5f && d.z > 0.5f && d.x < 20.0f && d.y < 20.0f && d.z < 40.0f) {
        s.w = d.x;
        s.h = d.y;
        s.l = d.z;
    }
    s.pivot = s.h * 0.5f;
    Object* box = un::Ref(car, R.vBox);
    Object* bt = box ? un::TransformOf(box) : nullptr;
    Object* ct = un::TransformOf(car);
    Vec3 c, w, l;
    if (bt && ct && V3(R.boxCenter, box, {}, c) && V3(R.trPoint, bt, {&c}, w) && V3(R.trInverse, ct, {&w}, l)) {
        float p = s.h * 0.5f - l.y;
        if (std::isfinite(p) && p > -1.0f && p < 6.0f) s.pivot = p;
    }
    return s;
}

Object* LocalCar(Object* player) {
    Object* mv = player ? PlayerMovementOf(player) : nullptr;
    Object* car = mv ? un::Ref(mv, R.pmVehicle) : nullptr;
    return un::Alive(car) ? car : nullptr;
}

bool IsDriver(Object* car) { return car && (!Inst(R.vDriver) || un::Val<bool>(car, R.vDriver, false)); }

bool InCar(Object* player) {
    if (!player) return false;
    if (R.inVehicle && un::CallBool(R.inVehicle, player)) return true;
    return LocalCar(player) != nullptr;
}

bool Occupied(Object* car) { return R.occupied && un::CallBool(R.occupied, car); }

bool Typing() { return R.isTyping && un::CallBool(R.isTyping, nullptr); }

float Axis(int plus, int minus) { return (KeyDown(plus) ? 1.0f : 0.0f) - (KeyDown(minus) ? 1.0f : 0.0f); }

bool Blocked(Vec3 a, Vec3 b, bool both) {
    Vec3 d = un::Sub(b, a);
    float len = un::Len(d);
    if (len < 0.01f) return false;
    Vec3 n = un::Mul(d, 1.0f / len);
    RayHit h;
    if (Ray(a, n, len, h)) return true;
    return both && Ray(b, un::Mul(n, -1.0f), len, h);
}

bool GroundNear(float x, float z, float level, Vec3& out) {
    RayHit h;
    if (!Ray({x, level + kSky, z}, kDown, kSky + kBand + 3.0f, h)) return false;
    if (std::fabs(h.point.y - level) > kBand || h.normal.y < 0.75f) return false;
    out = h.point;
    return true;
}

bool Fits(Vec3 g, float yaw, const Size& s) {
    float hw = s.w * 0.5f + kMargin, hl = s.l * 0.5f + kMargin;
    Vec3 f = Fwd(yaw), r = Rgt(yaw);
    float top = g.y + kSky;
    RayHit h;
    for (int i = -1; i <= 1; ++i)
        for (int j = -2; j <= 2; ++j) {
            Vec3 p = un::Add(g, un::Add(un::Mul(r, hw * (float)i), un::Mul(f, hl * 0.5f * (float)j)));
            if (!Ray({p.x, top, p.z}, kDown, kSky + 1.5f, h)) return false;
            if (h.point.y > g.y + 0.45f || h.point.y < g.y - 0.6f || h.normal.y < 0.75f) return false;
        }
    float levels[2] = {0.6f, std::clamp(s.h * 0.8f, 1.0f, 2.4f)};
    for (float lv : levels) {
        Vec3 b{g.x, g.y + lv, g.z};
        auto at = [&](float x, float z) { return un::Add(b, un::Add(un::Mul(r, x), un::Mul(f, z))); };
        Vec3 c0 = at(-hw, -hl), c1 = at(hw, -hl), c2 = at(hw, hl), c3 = at(-hw, hl);
        Vec3 lines[8][2] = {{c0, c1}, {c1, c2}, {c2, c3}, {c3, c0}, {c0, c2}, {c1, c3}, {at(0, -hl), at(0, hl)}, {at(-hw, 0), at(hw, 0)}};
        for (auto& ln : lines)
            if (Blocked(ln[0], ln[1], true)) return false;
    }
    return true;
}

bool FindSpot(Vec3 g0, float yaw0, const Size& s, Spot& out) {
    float yaws[2] = {yaw0, yaw0 + kPi * 0.5f};
    for (float y : yaws)
        if (Fits(g0, y, s)) {
            out = {g0, y};
            return true;
        }
    Vec3 eye{g0.x, g0.y + 1.0f, g0.z};
    Spot first;
    int firstRing = -1;
    int rings = (int)(kRingMax / kRingStep);
    for (int k = 1; k <= rings; ++k) {
        if (firstRing >= 0 && k > firstRing + 3) break;
        float rad = kRingStep * (float)k;
        int n = std::max(8, (int)(2.0f * kPi * rad / kRingStep));
        float turn = (k % 2) ? 0.0f : kPi / (float)n;
        for (int i = 0; i < n; ++i) {
            float a = turn + 2.0f * kPi * (float)i / (float)n;
            Vec3 g;
            if (!GroundNear(g0.x + std::sin(a) * rad, g0.z + std::cos(a) * rad, g0.y, g)) continue;
            bool clear = !Blocked(eye, {g.x, g.y + 1.0f, g.z}, false);
            if (firstRing >= 0 && !clear) continue;
            for (float y : yaws) {
                if (!Fits(g, y, s)) continue;
                if (clear) {
                    out = {g, y};
                    return true;
                }
                first = {g, y};
                firstRing = k;
                break;
            }
        }
    }
    if (firstRing < 0) return false;
    out = first;
    return true;
}

bool SpotNear(Vec3 t, float level, float yaw, const Size& s, Spot& sp) {
    Vec3 g;
    if (!GroundNear(t.x, t.z, level, g)) g = {t.x, level, t.z};
    return FindSpot(g, yaw, s, sp);
}

bool TopSurface(float x, float z, RayHit& h) { return Ray({x, kTop, z}, kDown, kTop * 2.0f, h); }

bool CarGround(Vec3 target, bool known, Vec3& g) {
    RayHit h;
    if (known) {
        g = Ray({target.x, target.y + 1.0f, target.z}, kDown, 40.0f, h) ? h.point : target;
        return true;
    }
    if (!TopSurface(target.x, target.z, h)) return false;
    g = h.point;
    for (int i = 0; i < 4; ++i) {
        RayHit b;
        if (!Ray({g.x, g.y - 0.05f, g.z}, kDown, 40.0f, b)) break;
        if (g.y - b.point.y < 2.5f) break;
        g = b.point;
    }
    return true;
}

bool FlatAt(Vec3 p) {
    const float d = 0.35f;
    Vec3 offs[4] = {{d, 0, 0}, {-d, 0, 0}, {0, 0, d}, {0, 0, -d}};
    RayHit h;
    for (Vec3 o : offs) {
        if (!Ray({p.x + o.x, p.y + 1.0f, p.z + o.z}, kDown, 1.6f, h)) return false;
        if (std::fabs(h.point.y - p.y) > 0.5f) return false;
    }
    return true;
}

bool StandSpot(Vec3 target, bool known, Vec3& feet) {
    RayHit h;
    if (known) {
        feet = Ray({target.x, target.y + 1.0f, target.z}, kDown, 40.0f, h) ? h.point : target;
        feet.y += 0.05f;
        return true;
    }
    if (!TopSurface(target.x, target.z, h)) return false;
    Vec3 first = h.point, p = h.point;
    float above = kTop;
    for (int i = 0; i < 6; ++i) {
        if (h.normal.y > 0.5f && above - p.y >= 2.0f && FlatAt(p)) {
            feet = {p.x, p.y + 0.05f, p.z};
            return true;
        }
        above = p.y;
        if (!Ray({p.x, p.y - 0.05f, p.z}, kDown, 200.0f, h)) break;
        p = h.point;
    }
    feet = {first.x, first.y + 0.05f, first.z};
    return true;
}

void Unpark(Object* car) {
    if (!R.parked || !un::CallBool(R.parked, car)) return;
    bool no = false;
    if (R.exitParkNet) un::Call(R.exitParkNet, car, {nullptr, &no});
    else if (R.exitPark) un::Call(R.exitPark, car, {&no});
}

void Still(Object* car) {
    Object* rb = un::Ref(car, R.vRb);
    if (!un::Alive(rb)) return;
    if (un::E.rbGetKinematic && un::CallBool(un::E.rbGetKinematic, rb)) return;
    Vec3 zero{};
    if (un::E.rbSetVelocity) un::Call(un::E.rbSetVelocity, rb, {&zero});
    if (R.rbAngular) un::Call(R.rbAngular, rb, {&zero});
}

bool PlaceAt(Object* car, Vec3 pos, Quat rot) {
    if (GuestNow()) {
        if (car == LocalCar(LocalPlayer()) && IsDriver(car)) {
            un::Call(R.setLocal ? R.setLocal : R.setTransform, car, {&pos, &rot});
        } else if (R.setServer) {
            un::Call(R.setServer, car, {&pos, &rot});
        } else {
            return false;
        }
        Still(car);
        return true;
    }
    Unpark(car);
    un::Call(R.setTransform, car, {&pos, &rot});
    Still(car);
    return true;
}

bool Place(Object* car, const Spot& sp, const Size& s) {
    return PlaceAt(car, {sp.g.x, sp.g.y + s.pivot + 0.15f, sp.g.z}, YawQuat(sp.yaw));
}

void DropGuestCars() {
    for (uint32_t h : guestCars) il2::Unpin(h);
    guestCars.clear();
    guestCarsAt = 0;
}

std::vector<Object*> OwnedCars(Object* mgr) {
    std::vector<Object*> out;
    if (!GuestNow()) {
        if (guestCarsAt) DropGuestCars();
        if (mgr)
            for (Object* car : il2::ListItems(un::Ref(mgr, R.mOwned)))
                if (un::Alive(car)) out.push_back(car);
        return out;
    }
    ULONGLONG now = GetTickCount64();
    if (!guestCarsAt || now - guestCarsAt > 1000) {
        DropGuestCars();
        guestCarsAt = now;
        if (R.isOwned)
            for (Object* car : un::FindAll(R.car))
                if (un::Alive(car) && un::CallBool(R.isOwned, car)) guestCars.push_back(il2::Pin(car));
    }
    for (uint32_t h : guestCars) {
        Object* car = il2::Pinned(h);
        if (car && un::Alive(car)) out.push_back(car);
    }
    return out;
}

void ExitCar(Object* car) {
    if (car && R.exitCar) un::Call(R.exitCar, car);
}

std::string Meters(float d) { return std::to_string((int)std::lround(d)) + " m"; }

bool FootTeleport(const Ctx& c, Vec3 target, bool known, bool remember, std::string& result) {
    Object* mv = PlayerMovementOf(c.player);
    if (!mv || !R.pmTeleport) {
        result = "Teleport is not ready yet";
        return false;
    }
    Vec3 feet;
    if (!StandSpot(target, known, feet)) {
        result = "No ground found there";
        return false;
    }
    Vec3 from = un::Position(c.player);
    bool yes = true, ok = false;
    un::Call(R.pmTeleport, mv, {&feet, &yes}, &ok);
    if (!ok) {
        result = "That did not work this time";
        return false;
    }
    if (remember) {
        undo.have = true;
        undo.withCar = false;
        undo.feet = from;
        undo.car.reset();
    }
    return true;
}

bool CarTeleport(const Ctx& c, Object* car, Vec3 target, bool known, std::string& result) {
    Vec3 g0;
    if (!CarGround(target, known, g0)) {
        result = "No ground found there";
        return false;
    }
    Size s = SizeOf(car);
    Spot sp;
    if (!FindSpot(g0, YawOf(car), s, sp)) {
        result = "No room for the car there";
        return false;
    }
    undo.have = true;
    undo.withCar = true;
    undo.pos = un::Position(car);
    undo.rot = un::Rotation(car);
    undo.feet = un::Position(c.player);
    undo.car.set(car);
    if (!Place(car, sp, s)) {
        undo.have = false;
        undo.car.reset();
        result = "That did not work this time";
        return false;
    }
    float d = Flat2(sp.g, g0);
    if (d > 4.0f) result = "The car did not fit there, it is parked " + Meters(d) + " away";
    return true;
}

void RunPending(const Ctx& c) {
    if (!c.player || !c.cheats) {
        pend = Pending{};
        return;
    }
    if (InCar(c.player)) {
        pend.outFrames = 0;
        if (c.now - pend.since > 3.0) {
            pend = Pending{};
            Note("Could not get out of the car, try again");
        }
        return;
    }
    if (++pend.outFrames < 3) return;
    Pending p = pend;
    pend = Pending{};
    std::string result;
    FootTeleport(c, p.target, p.known, p.remember, result);
    if (!result.empty()) Note(result);
}

void StopCarFly() {
    Object* rb = flyRb.get();
    if (rb && un::Alive(rb) && un::E.rbSetGravity) {
        bool g = flyGravity;
        un::Call(un::E.rbSetGravity, rb, {&g});
    }
    flyRb.reset();
}

void FlyCar(Object* car, float dt, float mult) {
    Object* rb = un::Ref(car, R.vRb);
    if (!un::Alive(rb)) return;
    if (flyRb.get() != rb) {
        StopCarFly();
        flyGravity = un::CallBool(un::E.rbGetGravity, rb, {}, true);
        flyRb.set(rb);
        flyYaw = YawOf(car);
    }
    if (un::CallBool(un::E.rbGetGravity, rb, {}, false)) {
        bool no = false;
        un::Call(un::E.rbSetGravity, rb, {&no});
    }
    if (un::E.rbGetKinematic && un::CallBool(un::E.rbGetKinematic, rb)) return;
    bool input = !Typing();
    float turn = input ? Axis('D', 'A') : 0.0f;
    float f = input ? Axis('W', 'S') : 0.0f;
    float u = input ? Axis(VK_SPACE, VK_CONTROL) : 0.0f;
    flyYaw += turn * kFlyTurn * dt;
    float speed = kFlySpeed * std::max(1.0f, mult) * (input && KeyDown(VK_SHIFT) ? kFlyBoost : 1.0f);
    Vec3 want = un::Add(un::Mul(Fwd(flyYaw), f * speed), Vec3{0, u * speed * 0.7f, 0});
    Vec3 cur = un::E.rbGetVelocity ? un::CallVec3(un::E.rbGetVelocity, rb, {}, Vec3{}) : Vec3{};
    if (!Finite(cur)) cur = Vec3{};
    float k = 1.0f - std::exp(-6.0f * std::max(dt, 0.001f));
    Vec3 v = un::Add(cur, un::Mul(un::Sub(want, cur), k));
    un::Call(un::E.rbSetVelocity, rb, {&v});
    Vec3 zero{};
    if (R.rbAngular) un::Call(R.rbAngular, rb, {&zero});
    Quat q = YawQuat(flyYaw);
    if (R.rbRotation) un::Call(R.rbRotation, rb, {&q});
}

void Upright(Object* car, double now) {
    if (now - lastUpright < 1.0 || !un::E.trUp) return;
    Object* t = un::TransformOf(car);
    if (!t) return;
    Vec3 up = un::CallVec3(un::E.trUp, t, {}, Vec3{0, 1, 0});
    if (!Finite(up) || up.y >= 0.45f) return;
    lastUpright = now;
    Vec3 p = un::Position(car);
    p.y += 1.0f;
    PlaceAt(car, p, YawQuat(YawOf(car)));
}

bool Same(const std::vector<core::Item>& a, const std::vector<core::Item>& b) {
    if (a.size() != b.size()) return false;
    for (size_t i = 0; i < a.size(); ++i)
        if (a[i].id != b[i].id || a[i].name != b[i].name) return false;
    return true;
}

std::vector<core::Item> ListCars() {
    std::vector<core::Item> items;
    Object* mgr = Singleton(R.manager);
    if (!mgr) return items;
    if (A.bring) {
        std::unordered_map<std::string, int> seen;
        for (Object* car : OwnedCars(mgr)) {
            std::string n = Name(car);
            int k = ++seen[n];
            core::Item it;
            it.id = "own:" + std::to_string(un::InstanceId(car));
            it.name = k > 1 ? n + " " + std::to_string(k) : n;
            it.category = "Your cars";
            it.desc = "Brings this car next to you";
            items.push_back(it);
        }
    }
    if (A.spawn) {
        for (Object* pf : il2::ListItems(un::Ref(mgr, R.mPrefabs))) {
            if (!un::Alive(pf)) continue;
            std::string code = Code(pf);
            if (code.empty()) continue;
            core::Item it;
            it.id = "new:" + code;
            it.name = Name(pf);
            it.category = "New cars";
            it.desc = GuestNow() ? "Only works as host" : "Spawns a new car next to you. It is yours and stays in your save";
            items.push_back(it);
        }
    }
    return items;
}

void Publish(const Ctx& c) {
    if (!mdl || !mlock) return;
    bool want = c.inWorld && !c.stopping;
    if (want && !c.s.menuOpen && !shown.empty()) return;
    if (c.now - lastList < 1.0) return;
    lastList = c.now;
    std::vector<core::Item> items;
    if (want) items = ListCars();
    if (Same(items, shown)) return;
    std::unique_lock<std::mutex> g(*mlock, std::try_to_lock);
    if (!g.owns_lock()) {
        lastList = -10.0;
        return;
    }
    mdl->worldItems = items;
    mdl->worldCategories = {"Your cars", "New cars"};
    shown = std::move(items);
}

Object* OwnedById(Object* mgr, int id) {
    for (Object* car : OwnedCars(mgr))
        if (un::InstanceId(car) == id) return car;
    return nullptr;
}

Object* PrefabFor(Object* mgr, const std::string& code) {
    for (Object* pf : il2::ListItems(un::Ref(mgr, R.mPrefabs)))
        if (un::Alive(pf) && Code(pf) == code) return pf;
    return nullptr;
}

bool IdOf(Object* car, CarId& id) {
    if (!car || !Inst(R.vGuid)) return false;
    id = un::Val<CarId>(car, R.vGuid);
    for (uint8_t b : id)
        if (b) return true;
    return false;
}

int HexDigit(char ch) {
    if (ch >= '0' && ch <= '9') return ch - '0';
    if (ch >= 'a' && ch <= 'f') return ch - 'a' + 10;
    if (ch >= 'A' && ch <= 'F') return ch - 'A' + 10;
    return -1;
}

std::wstring CarsFile() {
    if (GuestNow() || !Inst(R.lPath)) return {};
    Object* lm = Singleton(R.loader);
    std::string path = lm ? il2::Str(un::Ref(lm, R.lPath)) : std::string();
    std::vector<std::string> parts;
    std::string cur;
    for (char ch : path) {
        if (ch == '/' || ch == '\\') {
            if (!cur.empty()) parts.push_back(cur);
            cur.clear();
        } else {
            cur += std::isalnum((unsigned char)ch) || ch == '-' ? ch : '_';
        }
    }
    if (!cur.empty()) parts.push_back(cur);
    if (parts.size() < 2) return {};
    std::string key = parts[parts.size() - 2] + "_" + parts.back();
    if (key.size() > 120) key.resize(120);
    std::wstring dir = Folder() + L"\\spawned cars";
    CreateDirectoryW(dir.c_str(), nullptr);
    return dir + L"\\" + std::wstring(key.begin(), key.end()) + L".txt";
}

void ReadCars() {
    if (carsRead) return;
    std::wstring file = CarsFile();
    if (file.empty()) return;
    std::string text;
    HANDLE h = CreateFileW(file.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) {
        DWORD e = GetLastError();
        if (e != ERROR_FILE_NOT_FOUND && e != ERROR_PATH_NOT_FOUND) return;
    } else {
        text.assign(256 * 1024, '\0');
        DWORD got = 0;
        BOOL ok = ReadFile(h, text.data(), (DWORD)text.size(), &got, nullptr);
        CloseHandle(h);
        if (!ok) return;
        text.resize(got);
    }
    carsFile = file;
    carsRead = true;
    carsWaiting.clear();
    size_t i = 0;
    while (i < text.size()) {
        size_t e = text.find('\n', i);
        if (e == std::string::npos) e = text.size();
        std::string line = text.substr(i, e - i);
        i = e + 1;
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.size() != 32) continue;
        CarId id{};
        bool good = true;
        for (size_t k = 0; k < id.size() && good; ++k) {
            int hi = HexDigit(line[k * 2]), lo = HexDigit(line[k * 2 + 1]);
            good = hi >= 0 && lo >= 0;
            id[k] = (uint8_t)(hi * 16 + lo);
        }
        if (good && std::find(carsWaiting.begin(), carsWaiting.end(), id) == carsWaiting.end()) carsWaiting.push_back(id);
    }
}

void WriteCars() {
    if (!carsRead || carsFile.empty()) return;
    std::string text;
    auto add = [&](const CarId& id) {
        static const char* kDigits = "0123456789abcdef";
        for (uint8_t b : id) {
            text += kDigits[b >> 4];
            text += kDigits[b & 15];
        }
        text += "\r\n";
    };
    for (uint32_t h : spawned) {
        CarId id;
        if (IdOf(il2::Pinned(h), id)) add(id);
    }
    for (const CarId& id : carsWaiting) add(id);
    if (text.empty()) {
        DeleteFileW(carsFile.c_str());
        return;
    }
    std::wstring tmp = carsFile + L".tmp";
    HANDLE f = CreateFileW(tmp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f == INVALID_HANDLE_VALUE) {
        LOG("vehicles: could not save the spawned cars list");
        return;
    }
    DWORD put = 0;
    BOOL ok = WriteFile(f, text.data(), (DWORD)text.size(), &put, nullptr);
    CloseHandle(f);
    if (!ok || put != (DWORD)text.size() || !MoveFileExW(tmp.c_str(), carsFile.c_str(), MOVEFILE_REPLACE_EXISTING)) {
        DeleteFileW(tmp.c_str());
        LOG("vehicles: could not save the spawned cars list");
    }
}

void WriteCarsWhenReady(double now) {
    if (!carsDirty) return;
    bool ready = true;
    for (uint32_t h : spawned) {
        Object* car = il2::Pinned(h);
        CarId id;
        if (car && un::Alive(car) && !IdOf(car, id)) ready = false;
    }
    if (!ready && now - carsDirtyAt < 5.0) return;
    carsDirty = false;
    WriteCars();
}

void FindCars() {
    ReadCars();
    if (carsWaiting.empty()) return;
    for (Object* car : OwnedCars(Singleton(R.manager))) {
        CarId id;
        if (!IdOf(car, id)) continue;
        auto it = std::find(carsWaiting.begin(), carsWaiting.end(), id);
        if (it == carsWaiting.end()) continue;
        carsWaiting.erase(it);
        bool known = false;
        for (uint32_t h : spawned) known = known || il2::Pinned(h) == car;
        if (!known) spawned.push_back(il2::Pin(car));
    }
}

int AliveSpawned() {
    FindCars();
    std::vector<uint32_t> keep;
    for (uint32_t h : spawned) {
        Object* o = il2::Pinned(h);
        if (o && un::Alive(o)) keep.push_back(h);
        else il2::Unpin(h);
    }
    spawned.swap(keep);
    return (int)spawned.size();
}

void BringCar(const Ctx& c, int id) {
    Object* car = OwnedById(Singleton(R.manager), id);
    if (!car || !c.player) {
        Note("That car is gone");
        return;
    }
    if (car == LocalCar(c.player)) {
        Note("You are already in that car");
        return;
    }
    if (Occupied(car)) {
        Note("Someone is using that car");
        return;
    }
    Size s = SizeOf(car);
    Vec3 me = un::Position(c.player);
    float view = ViewYaw(c.player);
    Vec3 t = un::Add(me, un::Mul(Fwd(view), s.w * 0.5f + 3.0f));
    Spot sp;
    if (!SpotNear(t, me.y, view + kPi * 0.5f, s, sp)) {
        Note("No room for the car here, try a more open spot");
        return;
    }
    if (!Place(car, sp, s)) {
        Note("That did not work this time");
        return;
    }
    float d = Flat2(sp.g, me);
    std::string name = Name(car);
    Note(d > 12.0f ? "Your " + name + " is parked " + Meters(d) + " away" : "Your " + name + " is here");
}

void SpawnCars(const Ctx& c, const std::string& code, int wanted) {
    Object* mgr = Singleton(R.manager);
    if (!mgr || !c.player || !R.spawn) {
        Note("Cars are not ready yet");
        return;
    }
    Object* prefab = PrefabFor(mgr, code);
    if (!prefab) {
        Note("That car was not found");
        return;
    }
    std::string name = Name(prefab);
    int alive = AliveSpawned();
    int n = SpawnCap(wanted, alive, kPerClick, kMaxSpawned);
    if (n <= 0) {
        Note("You already have " + std::to_string(alive) + " spawned cars. Remove some, or turn on Remove spawn limits");
        return;
    }
    Size s = SizeOf(prefab);
    Vec3 me = un::Position(c.player);
    float view = ViewYaw(c.player);
    Vec3 ahead = un::Add(me, un::Mul(Fwd(view), s.w * 0.5f + 3.0f));
    bool owned = true;
    int made = 0;
    for (int i = 0; i < n; ++i) {
        int k = (i + 1) / 2;
        float side = (i % 2) ? 1.0f : -1.0f;
        Vec3 t = un::Add(ahead, un::Mul(Rgt(view), side * (float)k * (s.l + 1.5f)));
        Spot sp;
        if (!SpotNear(t, me.y, view + kPi * 0.5f, s, sp)) break;
        Vec3 pos{sp.g.x, sp.g.y + s.pivot + 0.15f, sp.g.z};
        Quat q = YawQuat(sp.yaw);
        Object* str = il2::NewString(code.c_str());
        Object* car = str ? un::Call(R.spawn, mgr, {str, &pos, &q, &owned}) : nullptr;
        if (!un::Alive(car)) break;
        spawned.push_back(il2::Pin(car));
        Still(car);
        ++made;
    }
    if (made == 0) {
        Note("No room for a car here, try a more open spot");
        return;
    }
    carsDirty = true;
    carsDirtyAt = c.now;
    std::string msg = "Spawned " + std::to_string(made) + " x " + name;
    if (made < n) msg += ", no room for more";
    else if (n < wanted) msg += alive + made >= kMaxSpawned ? ", the spawn limit is reached" : ", the most at once";
    Note(msg);
}

bool Supported(const std::string& id) {
    if (id == "car_speed") return A.speed;
    if (id == "car_fly") return A.fly;
    if (id == "car_noflip") return A.flip;
    if (id == "teleport_car") return A.withCar;
    if (id == "bring_car" || id == "vehicle_spawner") return A.bring || A.spawn;
    return false;
}

bool Resolve(std::string& err) {
    R.car = un::C("Assembly-CSharp", "ScheduleOne.Vehicles", "LandVehicle");
    R.manager = un::C("Assembly-CSharp", "ScheduleOne.Vehicles", "VehicleManager");
    R.player = un::C("Assembly-CSharp", "ScheduleOne.PlayerScripts", "Player");
    R.movement = un::C("Assembly-CSharp", "ScheduleOne.PlayerScripts", "PlayerMovement");
    R.box = un::C("UnityEngine.PhysicsModule", "UnityEngine", "BoxCollider");
    R.input = un::C("Assembly-CSharp", "ScheduleOne", "GameInput");

    R.vRb = un::F(R.car, "Rb");
    R.vBox = un::F(R.car, "boundingBox");
    R.vTop = un::F(R.car, "TopSpeed");
    R.vGear = un::F(R.car, "diffGearing");
    R.vDriver = un::F(R.car, "<LocalPlayerIsDriver>k__BackingField");
    R.mPrefabs = un::F(R.manager, "VehiclePrefabs");
    R.mOwned = un::F(R.manager, "PlayerOwnedVehicles");
    R.pmVehicle = un::F(R.movement, "<CurrentVehicle>k__BackingField");
    R.vGuid = un::F(R.car, "<GUID>k__BackingField");
    R.loader = un::C("Assembly-CSharp", "ScheduleOne.Persistence", "LoadManager");
    R.lPath = un::F(R.loader, "<LoadedGameFolderPath>k__BackingField");

    R.name = un::M(R.car, "get_VehicleName", 0);
    R.code = un::M(R.car, "get_VehicleCode", 0);
    R.dims = un::M(R.car, "get_BoundingBoxDimensions", 0);
    R.setTransform = un::M(R.car, "SetTransform", {"UnityEngine.Vector3", "UnityEngine.Quaternion"});
    R.exitCar = un::M(R.car, "ExitVehicle", 0);
    R.occupied = un::M(R.car, "get_IsOccupied", 0);
    R.parked = un::M(R.car, "get_isParked", 0);
    R.exitParkNet = un::M(R.car, "ExitPark_Networked", 2);
    R.exitPark = un::M(R.car, "ExitPark", 1);
    R.destroy = un::M(R.car, "DestroyVehicle", 0);
    R.spawn = un::M(R.manager, "SpawnAndReturnVehicle", 4);
    R.setServer = un::M(R.car, "SetTransform_Server", {"UnityEngine.Vector3", "UnityEngine.Quaternion"});
    R.setLocal = un::M(R.car, "RpcLogic___SetTransform_3848837105", 2);
    R.isOwned = un::M(R.car, "get_IsPlayerOwned", 0);
    R.pmTeleport = un::M(R.movement, "Teleport", {"UnityEngine.Vector3", "System.Boolean"});
    R.inVehicle = un::M(R.player, "get_IsInVehicle", 0);
    R.isTyping = StaticMethod(R.input, "get_IsTyping", 0);
    R.boxCenter = un::M(R.box, "get_center", 0);
    R.trPoint = un::E.transform ? un::M(un::E.transform, "TransformPoint", {"UnityEngine.Vector3"}) : nullptr;
    R.trInverse = un::E.transform ? un::M(un::E.transform, "InverseTransformPoint", {"UnityEngine.Vector3"}) : nullptr;
    R.rbAngular = un::E.rigidbody ? un::M(un::E.rigidbody, "set_angularVelocity", 1) : nullptr;
    R.rbRotation = un::E.rigidbody ? un::M(un::E.rigidbody, "set_rotation", 1) : nullptr;
    rayFn = un::E.raycast ? (RayFn)il2::MethodPointer(un::E.raycast) : nullptr;

    A.car = R.car && Inst(R.vRb) && R.setTransform && Inst(R.pmVehicle) && un::E.raycast;
    A.speed = A.car && Inst(R.vTop) && Inst(R.vGear);
    A.fly = A.car && un::E.rbSetVelocity && un::E.rbSetGravity && un::E.rbGetGravity;
    A.flip = A.car && un::E.trUp;
    A.foot = R.pmTeleport != nullptr && un::E.raycast;
    A.withCar = A.car && A.foot;
    A.bring = A.car && R.manager && Inst(R.mOwned);
    A.spawn = A.car && R.manager && Inst(R.mPrefabs) && R.spawn && R.code;

    const char* ids[] = {"car_speed", "car_fly", "car_noflip", "teleport_car", "bring_car"};
    bool any = A.foot;
    for (const char* id : ids) {
        if (Supported(id)) any = true;
        else LOG("Cars: %s is not available", id);
    }
    if (!A.foot) LOG("Cars: teleport is not available");
    if (!any) err = "the game's cars were not found";
    return any;
}

void Tick(const Ctx& c) {
    Object* player = c.inWorld && !c.stopping ? c.player : nullptr;
    bool live = player != nullptr && c.cheats;
    Object* car = live && A.car ? LocalCar(player) : nullptr;
    Object* driving = car && IsDriver(car) ? car : nullptr;
    float mult = driving ? c.s.Value("car_speed", 1.0f) : 1.0f;
    if (!std::isfinite(mult)) mult = 1.0f;
    if (A.speed) {
        patch::Scale(driving, R.vTop, mult, topState);
        patch::Scale(driving, R.vGear, mult, gearState);
    }
    bool fly = driving && A.fly && c.s.On("car_fly");
    if (fly) FlyCar(driving, c.dt, mult);
    else if (flyRb.held()) StopCarFly();
    if (driving && !fly && A.flip && c.s.On("car_noflip")) Upright(driving, c.now);
    if (pend.on) RunPending(c);
    if (c.inWorld) WriteCarsWhenReady(c.now);
    Publish(c);
}

void Release(const Ctx& c) {
    patch::Unscale(topState, R.vTop);
    patch::Unscale(gearState, R.vGear);
    StopCarFly();
    pend = Pending{};
    undo.have = false;
    undo.car.reset();
    if (carsDirty) WriteCars();
    carsDirty = false;
    for (uint32_t h : spawned) il2::Unpin(h);
    spawned.clear();
    carsWaiting.clear();
    carsFile.clear();
    carsRead = false;
    DropGuestCars();
    lastUpright = -10.0;
    lastList = -10.0;
    if (mdl && mlock && !shown.empty()) {
        std::unique_lock<std::mutex> g(*mlock, std::try_to_lock);
        if (g.owns_lock()) {
            mdl->worldItems.clear();
            shown.clear();
        }
    }
    (void)c;
}

void Wire(core::Model& m, std::mutex& lock) {
    mdl = &m;
    mlock = &lock;
    m.worldCategories = {"Your cars", "New cars"};
    if (!A.bring && !A.spawn) return;
    m.spawnWorld = [](const core::Item& it, int n) {
        if (!InWorldNow()) {
            Note("Load a save first");
            return;
        }
        if (it.id.rfind("own:", 0) == 0) {
            int id = std::atoi(it.id.c_str() + 4);
            Queue("bring_car", [id](const Ctx& c) { BringCar(c, id); });
            return;
        }
        if (it.id.rfind("new:", 0) != 0) return;
        if (GuestNow()) {
            Note("Only works as host");
            return;
        }
        std::string code = it.id.substr(4);
        int count = std::max(1, n);
        Backup([code, count] { Queue("spawn_car", [code, count](const Ctx& c) { SpawnCars(c, code, count); }); });
    };
}

}

const Group& VehicleGroup() {
    static Group g{"Cars", &Resolve, &Supported, &Tick, nullptr, &Release, &Wire, nullptr};
    return g;
}

bool Teleport(const Ctx& c, Vec3 target, bool knownHeight, std::string& result) {
    result.clear();
    if (!c.player || !Finite(target) || !A.foot) {
        result = "Your character is not ready yet";
        return false;
    }
    Object* car = A.car ? LocalCar(c.player) : nullptr;
    if (car && A.withCar && c.s.On("teleport_car") && IsDriver(car)) return CarTeleport(c, car, target, knownHeight, result);
    if (car || InCar(c.player)) {
        ExitCar(car);
        pend = Pending{};
        pend.on = true;
        pend.known = knownHeight;
        pend.remember = true;
        pend.target = target;
        pend.since = c.now;
        return true;
    }
    return FootTeleport(c, target, knownHeight, true, result);
}

bool UndoTeleport(const Ctx& c, std::string& result) {
    result.clear();
    if (!undo.have) {
        result = "Nothing to undo";
        return false;
    }
    if (!c.player) {
        result = "Your character is not ready yet";
        return false;
    }
    Object* ucar = undo.car.get();
    bool withCar = undo.withCar;
    Vec3 pos = undo.pos, feet = undo.feet;
    Quat rot = undo.rot;
    undo.have = false;
    undo.car.reset();
    Object* car = A.car ? LocalCar(c.player) : nullptr;
    if (withCar && ucar && un::Alive(ucar) && car == ucar && IsDriver(car)) {
        if (PlaceAt(car, pos, rot)) return true;
        result = "That did not work this time";
        return false;
    }
    if (car || InCar(c.player)) {
        ExitCar(car);
        pend = Pending{};
        pend.on = true;
        pend.known = true;
        pend.remember = false;
        pend.target = feet;
        pend.since = c.now;
        return true;
    }
    return FootTeleport(c, feet, true, false, result);
}

bool CanUndoTeleport() { return undo.have; }

int RemoveSpawnedCars(int& skipped) {
    FindCars();
    carsWaiting.clear();
    skipped = 0;
    int removed = 0;
    Object* mgr = Singleton(R.manager);
    Object* owned = mgr ? un::Ref(mgr, R.mOwned) : nullptr;
    Method* drop = owned ? il2::FindMethod(il2::ClassOf(owned), "Remove", 1) : nullptr;
    Object* mine = LocalCar(LocalPlayer());
    std::vector<uint32_t> keep;
    for (uint32_t h : spawned) {
        Object* car = il2::Pinned(h);
        if (!car || !un::Alive(car)) {
            il2::Unpin(h);
            continue;
        }
        if (car == mine || Occupied(car)) {
            ++skipped;
            keep.push_back(h);
            continue;
        }
        if (drop) un::Call(drop, owned, {car});
        bool ok = false;
        if (R.destroy) un::Call(R.destroy, car, {}, &ok);
        if (!ok) un::Destroy(un::GameObjectOf(car));
        il2::Unpin(h);
        ++removed;
    }
    spawned.swap(keep);
    WriteCars();
    return removed;
}

void CarMarkers(std::vector<core::Marker>& out) {
    if (!A.bring) return;
    std::unordered_map<std::string, int> seen;
    for (Object* car : OwnedCars(Singleton(R.manager))) {
        Vec3 p = un::Position(car);
        if (!Finite(p)) continue;
        std::string n = Name(car);
        int k = ++seen[n];
        core::Marker mk;
        mk.type = core::MarkerType::Vehicle;
        mk.icon = PIC_CAR;
        mk.name = k > 1 ? n + " " + std::to_string(k) : n;
        Vec3 f = un::Forward(car);
        mk.x = p.x;
        mk.y = -p.z;
        mk.z = p.y;
        mk.yaw = std::fabs(f.x) + std::fabs(f.z) > 1e-4f ? std::atan2(-f.z, f.x) : 0.0f;
        out.push_back(mk);
    }
}

bool CanTeleport() { return A.foot; }

bool CarSideSpot(Vec3 target, Vec3& out) {
    if (!A.bring || !Finite(target)) return false;
    Object* mine = LocalCar(LocalPlayer());
    for (Object* car : OwnedCars(Singleton(R.manager))) {
        if (car == mine) continue;
        Vec3 p = un::Position(car);
        if (!Finite(p) || un::Dist(p, target) > 0.75f) continue;
        Size s = SizeOf(car);
        float yaw = YawOf(car);
        Vec3 r = Rgt(yaw), f = Fwd(yaw);
        Vec3 dirs[4] = {un::Mul(r, -1.0f), r, un::Mul(f, -1.0f), f};
        float reach[4] = {s.w * 0.5f + 0.9f, s.w * 0.5f + 0.9f, s.l * 0.5f + 0.9f, s.l * 0.5f + 0.9f};
        for (int i = 0; i < 4; ++i) {
            Vec3 q = un::Add(p, un::Mul(dirs[i], reach[i]));
            RayHit h;
            if (!Ray({q.x, p.y + 2.0f, q.z}, kDown, 8.0f, h) || h.normal.y < 0.6f) continue;
            if (h.point.y > p.y + 0.5f || h.point.y < p.y - 4.0f) continue;
            RayHit up;
            if (Ray({h.point.x, h.point.y + 0.1f, h.point.z}, {0, 1, 0}, 1.8f, up)) continue;
            out = h.point;
            return true;
        }
        return false;
    }
    return false;
}

}
