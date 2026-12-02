#include "game/internal.h"
#include "ingame/log.h"
#include <windows.h>
#include <algorithm>
#include <cmath>

namespace gtav {

namespace {

const int kOnFoot[] = {21, 22, 30, 31, 32, 33, 34, 35, 36, 44, 144, 145, 146, 147, 148, 149, 150, 151, 152, 153, 154};
const int kInCar[] = {59, 60, 61, 62, 63, 64, 71, 72, 73, 76, 87, 88, 89, 90, 107, 108, 109, 110, 111, 112, 113};
const int kProbeWorld = 1 | 2 | 16;
const int kNoFallFlag = 150;
const int kEnterControl = 23;
const float kSkin = 0.4f;
const float kFeet = 1.0f;
const float kProbeHeights[] = {-0.75f, 0.0f, 0.65f};
const float kTakeOff = 9.6f;
const float kTouchDown = 0.3f;
const float kCarryOnFoot = 10.0f;
const float kCarryInCar = 40.0f;
const double kFallLimit = 120.0;
const float kRad = 3.14159265f / 180.0f;
const float kGravity = 9.81f;

enum class Let { Stop, Fall, Settle };

struct Input {
    float fwd = 0, side = 0, up = 0;
    bool fast = false;
    bool any() const { return fwd != 0 || side != 0 || up != 0; }
};

struct Flight {
    bool active = false;
    int entity = 0;
    bool vehicle = false;
    bool flying = false;
    bool ragdoll = true;
    bool frozen = false;
    V3 vel;
    double fallFix = 0;
} fly;

bool g_flyWasOn = false;
bool g_carFlyWasOn = false;

struct Wall {
    bool active = false;
    int vehicle = 0;
    V3 gravity{0, 0, -1};
    double grip = 0;
    double flipped = 0;
    int flips = 0;
    bool conjugate = false;
    bool checked = false;
    bool climbBroken = false;
} wall;

struct Clip {
    bool active = false;
    int entity = 0;
    bool vehicle = false;
    bool collisionWasOff = false;
    V3 vel;
} clip;

struct Walk {
    bool active = false;
    int ped = 0;
} walk;

struct Cushion {
    bool on = false;
    int ped = 0;
    int vehicle = 0;
    bool ragdoll = true;
    bool damage = true;
    double started = 0;
    double landed = 0;
    double limit = 0;
} cushion;

struct Jump {
    bool wasJumping = false;
    bool pending = false;
    double pendingAt = 0;
    bool boosted = false;
    int ped = 0;
    float fromZ = 0;
    float topZ = 0;
    float factor = 1;
    int reported = 0;
} jump;

struct Hit {
    bool hit = false;
    V3 pos;
    V3 normal;
};

float Dot(const V3& a, const V3& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }

V3 Capped(const V3& v, float most) {
    float l = Len(v);
    return l > most ? Mul(v, most / l) : v;
}

Input ReadInput() {
    Input in;
    if (On("freecam")) return in;
    in.fwd = (KeyDown('W') ? 1.0f : 0.0f) - (KeyDown('S') ? 1.0f : 0.0f);
    in.side = (KeyDown('D') ? 1.0f : 0.0f) - (KeyDown('A') ? 1.0f : 0.0f);
    in.up = (KeyDown(VK_SPACE) ? 1.0f : 0.0f) - (KeyDown(VK_CONTROL) ? 1.0f : 0.0f);
    in.fast = KeyDown(VK_SHIFT);
    return in;
}

void BlockControls(bool vehicle) {
    for (int c : kOnFoot) n::DISABLE_CONTROL_ACTION(0, c, 1);
    if (vehicle)
        for (int c : kInCar) n::DISABLE_CONTROL_ACTION(0, c, 1);
}

V3 MoveDir(const Input& in, float& yawOut) {
    V3 rot = n::GET_GAMEPLAY_CAM_ROT(2);
    V3 fwd = RotToDir(rot);
    const float d = 3.14159265f / 180.0f;
    float yaw = rot.z * d;
    V3 right{std::cos(yaw), std::sin(yaw), 0.0f};
    yawOut = rot.z;
    V3 dir = Add(Add(Mul(fwd, in.fwd), Mul(right, in.side)), V3{0, 0, in.up});
    return Len(dir) > 1e-4f ? Norm(dir) : V3{0, 0, 0};
}

int FlyTarget(bool& vehicle) {
    vehicle = false;
    if (!st.ped || !st.alive) return 0;
    if (st.vehicle) {
        if (!st.driver || !On("veh_fly") || On("veh_noclip")) return 0;
        vehicle = true;
        return st.vehicle;
    }
    return On("fly") && !On("noclip") ? st.ped : 0;
}

int ClipTarget(bool& vehicle) {
    vehicle = false;
    if (!st.ped || !st.alive) return 0;
    if (st.vehicle) {
        if (!st.driver || !On("veh_noclip")) return 0;
        vehicle = true;
        return st.vehicle;
    }
    return On("noclip") ? st.ped : 0;
}

void Level(int e, float pitch, float roll, float yaw, float dt, float rate) {
    V3 r = n::GET_ENTITY_ROTATION(e, 2);
    float k = 1.0f - std::exp(-dt * rate);
    n::SET_ENTITY_ROTATION(e, r.x + (pitch - r.x) * k, r.y + (roll - r.y) * k, r.z + std::remainder(yaw - r.z, 360.0f) * k, 2, 1);
}

Hit Probe(const V3& a, const V3& b, int ignore, int flags = kProbeWorld) {
    Hit h;
    int handle = n::START_EXPENSIVE_SYNCHRONOUS_SHAPE_TEST_LOS_PROBE(a.x, a.y, a.z, b.x, b.y, b.z, flags, ignore, 7);
    int hit = 0, entity = 0;
    shv::NVec3 end{}, normal{};
    if (n::GET_SHAPE_TEST_RESULT(handle, &hit, &end, &normal, &entity) == 2 && hit) {
        h.hit = true;
        h.pos = {end.x, end.y, end.z};
        h.normal = Norm(V3{normal.x, normal.y, normal.z});
    }
    return h;
}

V3 Allowed(int e, const V3& from, const V3& step, V3* wall) {
    float len = Len(step);
    if (len < 1e-4f) return step;
    V3 d = Mul(step, 1.0f / len);
    float reach = len + kSkin, best = reach;
    bool blocked = false;
    for (float h : kProbeHeights) {
        V3 a{from.x, from.y, from.z + h};
        Hit hit = Probe(a, Add(a, Mul(d, reach)), e);
        if (!hit.hit) continue;
        float dist = Dist(a, hit.pos);
        if (dist < best) {
            best = dist;
            blocked = true;
            if (wall) *wall = hit.normal;
        }
    }
    if (!blocked) return step;
    return Mul(d, std::clamp(best - kSkin, 0.0f, len));
}

V3 Sweep(int e, const V3& from, const V3& step) {
    V3 wall{};
    V3 first = Allowed(e, from, step, &wall);
    V3 rest = Sub(step, first);
    if (Len(rest) < 1e-3f || Len(wall) < 0.5f) return first;
    V3 slide = Sub(rest, Mul(wall, Dot(rest, wall)));
    return Add(first, Allowed(e, Add(from, first), slide, nullptr));
}

bool GroundBelow(int e, const V3& p, float& groundZ, float depth = 1.5f) {
    Hit h = Probe(p, V3{p.x, p.y, p.z - kFeet - depth}, e);
    if (!h.hit) return false;
    groundZ = h.pos.z;
    return true;
}

bool HighUp(int e) {
    V3 p = n::GET_ENTITY_COORDS(e, false);
    float gz = 0;
    return !GroundBelow(e, p, gz, 0.6f);
}

bool SettleOnGround(int e, bool fromUnderOnly) {
    if (!e || !n::DOES_ENTITY_EXIST(e)) return false;
    V3 p = n::GET_ENTITY_COORDS(e, false);
    float gz = 0;
    bool below = n::GET_GROUND_Z_FOR_3D_COORD(p.x, p.y, p.z + 1.0f, &gz, 0, 0) != 0;
    if (below && fromUnderOnly) return false;
    float wh = 0;
    if (below && n::GET_WATER_HEIGHT(p.x, p.y, p.z + 1.0f, &wh) && wh > gz) gz = wh;
    if (below && p.z - gz <= 3.0f) return false;
    if (!below) {
        float top = 0;
        if (!n::GET_GROUND_Z_FOR_3D_COORD(p.x, p.y, 1000.0f, &top, 0, 0) || top <= p.z) return false;
        gz = top;
    }
    n::SET_ENTITY_COORDS_NO_OFFSET(e, p.x, p.y, gz + 1.0f, 0, 0, 0);
    n::SET_ENTITY_VELOCITY(e, 0, 0, 0);
    return true;
}

bool OnFoot(int e) { return !n::IS_ENTITY_DEAD(e, 0) && !n::IS_PED_IN_ANY_VEHICLE(e, 1); }

bool Settled(int e) {
    return !n::IS_PED_SWIMMING(e) && !n::IS_PED_RAGDOLL(e) && !n::IS_PED_GETTING_UP(e) && !n::IS_PED_IN_COVER(e, 0) && !n::IS_PED_CLIMBING(e);
}

bool PedInAir(int p) {
    int chute = n::GET_PED_PARACHUTE_STATE(p);
    return n::IS_ENTITY_IN_AIR(p) || n::IS_PED_FALLING(p) || n::IS_PED_JUMPING(p) || n::IS_PED_IN_PARACHUTE_FREE_FALL(p) ||
           (chute >= 1 && chute <= 3);
}

void CushionEnd() {
    if (!cushion.on) return;
    int p = cushion.ped;
    if (p && n::DOES_ENTITY_EXIST(p)) {
        n::SET_PED_CAN_RAGDOLL(p, cushion.ragdoll ? 1 : 0);
        n::SET_ENTITY_CAN_BE_DAMAGED(p, cushion.damage ? 1 : 0);
        if (!(On("god_mode") && p == st.ped)) n::SET_DISABLE_HIGH_FALL_DEATH(p, 0);
    }
    cushion = Cushion{};
}

void CushionStart(int ped, int vehicle, bool ragdoll, double limit) {
    if (!ped || !n::DOES_ENTITY_EXIST(ped)) return;
    if (cushion.on && cushion.ped != ped) CushionEnd();
    if (!cushion.on) {
        cushion.on = true;
        cushion.ped = ped;
        cushion.ragdoll = ragdoll;
        cushion.damage = n::GET_ENTITY_CAN_BE_DAMAGED(ped) != 0;
    }
    cushion.vehicle = vehicle;
    cushion.started = st.time;
    cushion.landed = 0;
    cushion.limit = limit;
    n::SET_PED_CAN_RAGDOLL(ped, 0);
    n::SET_ENTITY_CAN_BE_DAMAGED(ped, 0);
    n::SET_DISABLE_HIGH_FALL_DEATH(ped, 1);
}

bool Cushioned(int e) { return cushion.on && e && (e == cushion.ped || e == cushion.vehicle); }

bool Aircraft(int v) {
    uint32_t model = n::GET_ENTITY_MODEL(v);
    return n::IS_THIS_MODEL_A_HELI(model) || n::IS_THIS_MODEL_A_PLANE(model);
}

void CushionTick() {
    if (!cushion.on) return;
    int p = cushion.ped;
    if (!n::DOES_ENTITY_EXIST(p) || n::IS_ENTITY_DEAD(p, 0) || (fly.flying && Cushioned(fly.entity)) || (clip.active && Cushioned(clip.entity))) {
        CushionEnd();
        return;
    }
    if (cushion.vehicle && (!n::DOES_ENTITY_EXIST(cushion.vehicle) || !n::IS_PED_IN_VEHICLE(p, cushion.vehicle, 0))) cushion.vehicle = 0;
    int v = cushion.vehicle;
    int body = v ? v : p;
    bool air = v ? n::IS_ENTITY_IN_AIR(v) != 0 : PedInAir(p);
    if (air && st.time - cushion.started > 1.0 && std::fabs(n::GET_ENTITY_VELOCITY(body).z) < 0.2f && !HighUp(body)) air = false;
    n::SET_DISABLE_HIGH_FALL_DEATH(p, 1);
    if (air || st.time - cushion.started < 0.3) cushion.landed = 0;
    else if (cushion.landed == 0) cushion.landed = st.time;
    bool down = !air && cushion.landed > 0 && st.time - cushion.landed > 0.6;
    if (down || st.time - cushion.started > cushion.limit) CushionEnd();
}

void MoveKeepingTasks(int e, float x, float y, float z) { n::SET_ENTITY_COORDS_NO_OFFSET(e, x, y, z, 1, 1, 0); }

void FaceTo(int e, float yaw) {
    n::SET_ENTITY_HEADING(e, yaw);
    n::SET_PED_DESIRED_HEADING(e, yaw);
}

void HoverStart(int e, bool airborne) {
    if (cushion.on && cushion.ped == e) CushionEnd();
    BlockControls(false);
    fly.flying = true;
    fly.vel = airborne ? Capped(n::GET_ENTITY_VELOCITY(e), kCarryInCar) : V3{0, 0, kTakeOff};
    n::SET_PED_CAN_RAGDOLL(e, 0);
    if (OnFoot(e) && (airborne || !Settled(e))) n::CLEAR_PED_TASKS_IMMEDIATELY(e);
    n::FREEZE_ENTITY_POSITION(e, 1);
    fly.frozen = true;
    n::SET_PED_RESET_FLAG(e, kNoFallFlag, 1);
}

void HoverEnd(int e) {
    if (fly.frozen) n::FREEZE_ENTITY_POSITION(e, 0);
    fly.frozen = false;
    n::SET_PED_CAN_RAGDOLL(e, fly.ragdoll ? 1 : 0);
    n::SET_ENTITY_VELOCITY(e, 0, 0, 0);
    fly.flying = false;
    fly.vel = {0, 0, 0};
}

void FallGuard(int e) {
    if (!OnFoot(e)) return;
    bool stuck = n::IS_PED_FALLING(e) || n::IS_PED_IN_PARACHUTE_FREE_FALL(e) || (n::IS_PED_SWIMMING(e) && !n::IS_ENTITY_IN_WATER(e));
    if (!stuck) return;
    if (st.time - fly.fallFix < 0.3) return;
    fly.fallFix = st.time;
    n::CLEAR_PED_TASKS_IMMEDIATELY(e);
    static bool told = false;
    if (!told) {
        told = true;
        LOG("a fall started while floating, put back to standing");
    }
}

void HoverTick(int e, const Input& in, const V3& dir, float yaw, float speed) {
    BlockControls(false);
    n::SET_PED_CAN_RAGDOLL(e, 0);
    n::FREEZE_ENTITY_POSITION(e, 1);
    n::SET_PED_RESET_FLAG(e, kNoFallFlag, 1);
    fly.frozen = true;
    FallGuard(e);
    float dt = std::min(st.dt, 0.05f);
    V3 p = n::GET_ENTITY_COORDS(e, false);
    float groundZ = 0;
    bool ground = GroundBelow(e, p, groundZ, 8.0f);
    float height = ground ? p.z - kFeet - groundZ : 99.0f;
    if (height > 2.5f) {
        n::DISABLE_CONTROL_ACTION(0, kEnterControl, 1);
    } else if (n::GET_VEHICLE_PED_IS_TRYING_TO_ENTER(e) || n::IS_CONTROL_JUST_PRESSED(0, kEnterControl)) {
        HoverEnd(e);
        if (height > 0.5f) CushionStart(e, 0, fly.ragdoll, 10.0);
        return;
    }
    if (in.up < 0 && height < kTouchDown) {
        MoveKeepingTasks(e, p.x, p.y, groundZ + kFeet);
        HoverEnd(e);
        FaceTo(e, yaw);
        return;
    }
    V3 want = Mul(dir, speed);
    float k = 1.0f - std::exp(-dt * 8.0f);
    fly.vel = Add(fly.vel, Mul(Sub(want, fly.vel), k));
    if (ground && fly.vel.z < 0.0f) fly.vel.z = std::max(fly.vel.z, -(1.5f + std::max(height, 0.0f) * 3.0f));
    if (!in.any() && Len(fly.vel) < 0.25f) fly.vel = {0, 0, 0};
    V3 step = Mul(fly.vel, dt);
    if (Len(step) > 1e-4f) {
        V3 move = Sweep(e, p, step);
        V3 q = Add(p, move);
        if (ground && move.z < 0.0f) q.z = std::max(q.z, groundZ + kFeet + 0.05f);
        MoveKeepingTasks(e, q.x, q.y, q.z);
        if (Len(move) < Len(step) * 0.2f) fly.vel = Mul(fly.vel, 0.5f);
    }
    FaceTo(e, yaw);
}

void FlyRelease(Let how) {
    if (!fly.active) return;
    int e = fly.entity;
    if (e && n::DOES_ENTITY_EXIST(e)) {
        bool wasFlying = fly.flying;
        bool fall = how == Let::Fall && wasFlying;
        if (fly.vehicle) {
            n::SET_VEHICLE_GRAVITY(e, 1);
            if (fall) {
                V3 v = Capped(n::GET_ENTITY_VELOCITY(e), kCarryInCar);
                n::SET_ENTITY_VELOCITY(e, v.x, v.y, v.z);
                if (st.ped && st.vehicle == e && !Aircraft(e) && HighUp(e)) CushionStart(st.ped, e, n::CAN_PED_RAGDOLL(st.ped) != 0, kFallLimit);
            }
        } else {
            if (fly.frozen && !(clip.active && clip.entity == e)) n::FREEZE_ENTITY_POSITION(e, 0);
            n::SET_PED_CAN_RAGDOLL(e, fly.ragdoll ? 1 : 0);
            if (fall && OnFoot(e)) {
                V3 v = Capped(fly.vel, kCarryOnFoot);
                n::SET_ENTITY_VELOCITY(e, v.x, v.y, v.z);
                if (HighUp(e)) CushionStart(e, 0, fly.ragdoll, kFallLimit);
            }
        }
        if (how == Let::Settle && wasFlying && (fly.vehicle || OnFoot(e))) SettleOnGround(e, false);
    }
    fly = Flight{};
}

void FlyTick() {
    bool justOn = On("fly") && !g_flyWasOn;
    bool carJustOn = On("veh_fly") && !g_carFlyWasOn;
    g_flyWasOn = On("fly");
    g_carFlyWasOn = On("veh_fly");
    bool vehicle = false;
    int e = FlyTarget(vehicle);
    if (e && (st.cutscene || st.switching || !n::IS_PLAYER_CONTROL_ON(st.player))) {
        FlyRelease(Let::Fall);
        return;
    }
    if (!e) {
        FlyRelease(clip.active && clip.entity == fly.entity ? Let::Stop : Let::Fall);
        return;
    }
    if (fly.active && fly.entity != e) FlyRelease(Let::Fall);
    bool fresh = false;
    if (!fly.active) {
        fly.active = true;
        fly.entity = e;
        fly.vehicle = vehicle;
        if (vehicle) fly.ragdoll = true;
        else if (cushion.on && cushion.ped == e) fly.ragdoll = cushion.ragdoll;
        else fly.ragdoll = n::CAN_PED_RAGDOLL(e) != 0;
        fresh = vehicle ? carJustOn : justOn && !clip.active;
        LOG("fly on for %s %d", vehicle ? "vehicle" : "ped", e);
    }
    Input in = ReadInput();
    float yaw = 0;
    V3 dir = MoveDir(in, yaw);
    float speed = vehicle ? 20.0f * std::clamp(Value("veh_fly_speed"), 1.0f, 10.0f) : 12.0f * std::clamp(Value("fly_speed"), 1.0f, 10.0f);
    speed *= in.fast ? 2.5f : 1.0f;
    bool airborne = n::IS_ENTITY_IN_AIR(e) != 0;
    if (vehicle) {
        float dt = std::min(st.dt, 0.05f);
        if (!fly.flying) {
            if (!(in.up > 0) && !(fresh && airborne)) return;
            fly.flying = true;
            fly.vel = n::GET_ENTITY_VELOCITY(e);
            if (cushion.on && Cushioned(e)) CushionEnd();
        } else if (!airborne && !in.any()) {
            fly.flying = false;
            n::SET_VEHICLE_GRAVITY(e, 1);
            return;
        }
        BlockControls(true);
        n::SET_VEHICLE_GRAVITY(e, 0);
        V3 want = Mul(dir, speed);
        fly.vel = Add(fly.vel, Mul(Sub(want, fly.vel), 1.0f - std::exp(-dt * 5.0f)));
        n::SET_ENTITY_VELOCITY(e, fly.vel.x, fly.vel.y, fly.vel.z);
        if (!Aircraft(e)) {
            float flat = std::sqrt(fly.vel.x * fly.vel.x + fly.vel.y * fly.vel.y);
            float climb = std::atan2(fly.vel.z, std::max(flat, 4.0f)) / kRad;
            float face = in.any() ? yaw : n::GET_ENTITY_HEADING(e);
            Level(e, std::clamp(climb * 0.6f, -30.0f, 30.0f), 0.0f, face, dt, in.any() ? 6.0f : 3.0f);
            n::SET_ENTITY_ANGULAR_VELOCITY(e, 0.0f, 0.0f, 0.0f);
        } else if (in.any()) {
            float h = n::GET_ENTITY_HEADING(e);
            n::SET_ENTITY_HEADING(e, h + std::remainder(yaw - h, 360.0f) * (1.0f - std::exp(-dt * 6.0f)));
        }
        return;
    }
    if (!fly.flying) {
        if (!(fresh || in.up > 0)) return;
        HoverStart(e, airborne || n::IS_PED_FALLING(e));
        return;
    }
    HoverTick(e, in, dir, yaw, speed);
}

void ClipRelease(Let how) {
    if (!clip.active) return;
    int e = clip.entity;
    if (e && n::DOES_ENTITY_EXIST(e)) {
        n::FREEZE_ENTITY_POSITION(e, 0);
        if (!clip.collisionWasOff) n::SET_ENTITY_COLLISION(e, 1, 1);
        V3 keep = how == Let::Fall && clip.vehicle && Aircraft(e) ? Capped(clip.vel, kCarryInCar) : V3{0, 0, 0};
        n::SET_ENTITY_VELOCITY(e, keep.x, keep.y, keep.z);
        if (how == Let::Settle) {
            SettleOnGround(e, false);
        } else if (how == Let::Fall && !SettleOnGround(e, true) && HighUp(e)) {
            if (!clip.vehicle && OnFoot(e)) CushionStart(e, 0, n::CAN_PED_RAGDOLL(e) != 0, kFallLimit);
            else if (clip.vehicle && st.ped && st.vehicle == e && !Aircraft(e)) CushionStart(st.ped, e, n::CAN_PED_RAGDOLL(st.ped) != 0, kFallLimit);
        }
    }
    clip = Clip{};
}

void ClipTick() {
    bool vehicle = false;
    int e = ClipTarget(vehicle);
    if (!e) {
        ClipRelease(Let::Fall);
        return;
    }
    if (clip.active && clip.entity != e) ClipRelease(Let::Fall);
    if (!clip.active) {
        clip.active = true;
        clip.entity = e;
        clip.vehicle = vehicle;
        clip.collisionWasOff = n::GET_ENTITY_COLLISION_DISABLED(e) != 0;
        LOG("noclip on for %s %d", vehicle ? "vehicle" : "ped", e);
    }
    BlockControls(vehicle);
    n::SET_ENTITY_COLLISION(e, 0, 0);
    n::FREEZE_ENTITY_POSITION(e, 1);
    n::SET_ENTITY_VELOCITY(e, 0, 0, 0);
    if (!vehicle) {
        n::SET_PED_RESET_FLAG(e, kNoFallFlag, 1);
        FallGuard(e);
    }
    Input in = ReadInput();
    float yaw = 0;
    V3 dir = MoveDir(in, yaw);
    float speed = 8.0f * std::clamp(Value(vehicle ? "veh_noclip_speed" : "noclip_speed"), 1.0f, 10.0f) * (in.fast ? 3.0f : 1.0f);
    float dt = std::min(st.dt, 0.05f);
    clip.vel = Add(clip.vel, Mul(Sub(Mul(dir, speed), clip.vel), 1.0f - std::exp(-dt * 10.0f)));
    if (!in.any() && Len(clip.vel) < 0.2f) clip.vel = {0, 0, 0};
    if (Len(clip.vel) > 1e-4f) {
        V3 p = n::GET_ENTITY_COORDS(e, false);
        V3 q = Add(p, Mul(clip.vel, dt));
        MoveKeepingTasks(e, q.x, q.y, q.z);
    }
    if (vehicle) Level(e, 0.0f, 0.0f, yaw, dt, 8.0f);
    else FaceTo(e, yaw);
}

struct Quat {
    float x = 0, y = 0, z = 0, w = 1;
};

V3 Cross(const V3& a, const V3& b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }

Quat FromBasis(const V3& r, const V3& f, const V3& u) {
    float m00 = r.x, m01 = f.x, m02 = u.x;
    float m10 = r.y, m11 = f.y, m12 = u.y;
    float m20 = r.z, m21 = f.z, m22 = u.z;
    float tr = m00 + m11 + m22;
    Quat q;
    if (tr > 0.0f) {
        float s = std::sqrt(tr + 1.0f) * 2.0f;
        q.w = 0.25f * s;
        q.x = (m21 - m12) / s;
        q.y = (m02 - m20) / s;
        q.z = (m10 - m01) / s;
    } else if (m00 > m11 && m00 > m22) {
        float s = std::sqrt(1.0f + m00 - m11 - m22) * 2.0f;
        q.w = (m21 - m12) / s;
        q.x = 0.25f * s;
        q.y = (m01 + m10) / s;
        q.z = (m02 + m20) / s;
    } else if (m11 > m22) {
        float s = std::sqrt(1.0f + m11 - m00 - m22) * 2.0f;
        q.w = (m02 - m20) / s;
        q.x = (m01 + m10) / s;
        q.y = 0.25f * s;
        q.z = (m12 + m21) / s;
    } else {
        float s = std::sqrt(1.0f + m22 - m00 - m11) * 2.0f;
        q.w = (m10 - m01) / s;
        q.x = (m02 + m20) / s;
        q.y = (m12 + m21) / s;
        q.z = 0.25f * s;
    }
    return q;
}

float Lined(int v, const V3& fwd, const V3& up) {
    shv::NVec3 f{}, r{}, u{}, p{};
    n::GET_ENTITY_MATRIX(v, &f, &r, &u, &p);
    return Dot(V3{f.x, f.y, f.z}, fwd) + Dot(V3{u.x, u.y, u.z}, up);
}

bool Orient(int v, const V3& right, const V3& fwd, const V3& up) {
    Quat q = FromBasis(right, fwd, up);
    bool telling = std::fabs(q.w) > 0.3f;
    float sign = wall.conjugate ? -1.0f : 1.0f;
    n::SET_ENTITY_QUATERNION(v, q.x * sign, q.y * sign, q.z * sign, q.w);
    if (wall.checked) return true;
    if (Lined(v, fwd, up) > 1.8f) {
        if (telling) {
            wall.checked = true;
            LOG("drive on walls: turning the car lines up");
        }
        return true;
    }
    wall.conjugate = !wall.conjugate;
    sign = -sign;
    n::SET_ENTITY_QUATERNION(v, q.x * sign, q.y * sign, q.z * sign, q.w);
    bool ok = Lined(v, fwd, up) > 1.8f;
    if (ok && telling) wall.checked = true;
    LOG("drive on walls: turning the car %s with the other rotation order", ok ? "lines up" : "does not line up");
    return ok;
}

bool WallCapable(int v) {
    uint32_t m = (uint32_t)n::GET_ENTITY_MODEL(v);
    return !n::IS_THIS_MODEL_A_HELI(m) && !n::IS_THIS_MODEL_A_PLANE(m) && !n::IS_THIS_MODEL_A_BOAT(m) && !n::IS_THIS_MODEL_A_TRAIN(m);
}

void Climb(int v, const V3& up, const V3& fwd, const Hit& face, float speed, float below, float rear) {
    V3 nu = face.normal;
    V3 nf = Sub(up, Mul(nu, Dot(up, nu)));
    if (Len(nf) < 0.2f) nf = Sub(fwd, Mul(nu, Dot(fwd, nu)));
    nf = Norm(nf);
    if (Len(nf) < 0.5f) return;
    V3 nr = Cross(nf, nu);
    V3 at = Add(Add(face.pos, Mul(nu, below + 0.15f)), Mul(nf, std::max(0.0f, rear - below) + 0.4f));
    n::SET_ENTITY_COORDS_NO_OFFSET(v, at.x, at.y, at.z, 1, 1, 0);
    if (!Orient(v, nr, nf, nu)) {
        wall.climbBroken = true;
        Note("Drive on walls could not turn this car onto the wall, it still sticks to slopes and loops");
        return;
    }
    V3 vel = Mul(nf, std::max(speed, 6.0f));
    n::SET_ENTITY_VELOCITY(v, vel.x, vel.y, vel.z);
    n::SET_ENTITY_ANGULAR_VELOCITY(v, 0.0f, 0.0f, 0.0f);
}

void WallRelease(Let how) {
    if (!wall.active) return;
    int v = wall.vehicle;
    if (v && n::DOES_ENTITY_EXIST(v)) {
        bool flown = fly.active && fly.entity == v && fly.flying;
        if (!flown) n::SET_VEHICLE_GRAVITY(v, 1);
        shv::NVec3 f{}, r{}, u{}, p{};
        n::GET_ENTITY_MATRIX(v, &f, &r, &u, &p);
        if (how == Let::Settle) {
            if (u.z < 0.7f) {
                V3 rot = n::GET_ENTITY_ROTATION(v, 2);
                n::SET_ENTITY_ROTATION(v, 0.0f, 0.0f, rot.z, 2, 1);
            }
            SettleOnGround(v, false);
            n::SET_VEHICLE_ON_GROUND_PROPERLY(v, 5.0f);
        } else if (how == Let::Fall && !flown && st.ped && HighUp(v) && (st.vehicle == v || Dist(st.pos, V3{p.x, p.y, p.z}) < 8.0f)) {
            CushionStart(st.ped, st.vehicle == v ? v : 0, n::CAN_PED_RAGDOLL(st.ped) != 0, kFallLimit);
        }
    }
    bool conjugate = wall.conjugate, checked = wall.checked, broken = wall.climbBroken;
    wall = Wall{};
    wall.conjugate = conjugate;
    wall.checked = checked;
    wall.climbBroken = broken;
}

void WallTick() {
    int v = On("wall_drive") && st.alive && st.driver ? st.vehicle : 0;
    if (v && (st.cutscene || st.switching || !n::IS_PLAYER_CONTROL_ON(st.player))) v = 0;
    if (v && (!WallCapable(v) || (fly.active && fly.entity == v && fly.flying) || (clip.active && clip.entity == v))) v = 0;
    if (wall.active && wall.vehicle != v) WallRelease(Let::Fall);
    if (!v) return;
    if (!wall.active) {
        wall.active = true;
        wall.vehicle = v;
        wall.gravity = {0, 0, -1};
        wall.grip = st.time;
        LOG("drive on walls on for vehicle %d", v);
    }
    n::SET_VEHICLE_GRAVITY(v, 0);
    float dt = n::IS_PAUSE_MENU_ACTIVE() ? 0.0f : std::clamp(n::GET_FRAME_TIME(), 0.0f, 0.05f);
    if (dt <= 0.0f) return;
    shv::NVec3 f{}, r{}, u{}, p{};
    n::GET_ENTITY_MATRIX(v, &f, &r, &u, &p);
    V3 fwd{f.x, f.y, f.z}, up{u.x, u.y, u.z}, pos{p.x, p.y, p.z};
    shv::NVec3 lo{}, hi{};
    n::GET_MODEL_DIMENSIONS(n::GET_ENTITY_MODEL(v), &lo, &hi);
    float below = std::clamp(-lo.z, 0.3f, 3.0f), front = std::clamp(hi.y, 0.5f, 8.0f), rear = std::clamp(-lo.y, 0.5f, 8.0f);
    Hit g = Probe(pos, Sub(pos, Mul(up, below + 0.9f)), v, 1 | 16);
    bool grounded = g.hit && Dot(g.normal, up) > 0.5f;
    if (grounded) {
        wall.gravity = Mul(g.normal, -1.0f);
        wall.grip = st.time;
    } else if (st.time - wall.grip > 0.5) {
        float k = 1.0f - std::exp(-dt * 2.0f);
        wall.gravity = Norm(Add(wall.gravity, Mul(Sub(V3{0, 0, -1}, wall.gravity), k)));
    }
    V3 vel = n::GET_ENTITY_VELOCITY(v);
    float speed = Dot(vel, fwd);
    if (grounded && !wall.climbBroken && speed > 2.5f && st.time - wall.flipped > 0.5) {
        V3 nose = Add(pos, Mul(fwd, front * 0.6f));
        float reach = front * 0.4f + 1.2f + speed * 0.06f;
        Hit a = Probe(nose, Add(nose, Mul(fwd, reach)), v, 1);
        bool tall = false;
        if (a.hit && Dot(a.normal, up) < 0.45f && Dot(a.normal, fwd) < -0.55f) {
            V3 high = Add(nose, Mul(up, 2.2f));
            tall = Probe(high, Add(high, Mul(fwd, reach + 0.8f)), v, 1).hit;
        }
        if (tall) {
            wall.flipped = st.time;
            wall.grip = st.time;
            wall.gravity = Mul(a.normal, -1.0f);
            Climb(v, up, fwd, a, speed, below, rear);
            if (++wall.flips <= 3) LOG("drive on walls: drove onto a surface facing %.2f %.2f %.2f", a.normal.x, a.normal.y, a.normal.z);
            return;
        }
    }
    float pull = grounded && wall.gravity.z > -0.9f ? 1.3f : 1.0f;
    vel = Add(vel, Mul(wall.gravity, kGravity * pull * dt));
    n::SET_ENTITY_VELOCITY(v, vel.x, vel.y, vel.z);
}

void WalkRelease() {
    if (!walk.active) return;
    if (walk.ped && n::DOES_ENTITY_EXIST(walk.ped)) n::SET_PED_MOVE_RATE_OVERRIDE(walk.ped, 1.0f);
    walk = Walk{};
}

void WalkTick() {
    float v = std::clamp(Value("walk_speed"), 1.0f, 10.0f);
    bool want = v > 1.001f && st.ped && st.alive && !st.vehicle && !fly.flying && !clip.active;
    if (!want || (walk.active && walk.ped != st.ped)) WalkRelease();
    if (!want) return;
    walk.active = true;
    walk.ped = st.ped;
    n::SET_PED_MOVE_RATE_OVERRIDE(st.ped, v);
}

void JumpDone() {
    if (jump.boosted && jump.reported < 3) {
        ++jump.reported;
        LOG("jump height %.1fx: rose %.1f m", jump.factor, jump.topZ - jump.fromZ);
    }
    jump.boosted = false;
    jump.ped = 0;
}

void JumpTick() {
    if (jump.boosted) {
        if (jump.ped == st.ped) jump.topZ = std::max(jump.topZ, st.pos.z);
        if (!cushion.on || cushion.ped != jump.ped) JumpDone();
    }
    float f = std::clamp(Value("jump_height"), 1.0f, 10.0f);
    bool usable = f > 1.001f && st.ped && st.alive && !st.vehicle && !fly.flying && !clip.active;
    if (!usable) {
        jump.wasJumping = false;
        jump.pending = false;
        return;
    }
    bool jumping = n::IS_PED_JUMPING(st.ped) != 0;
    if (jumping && !jump.wasJumping) {
        jump.pending = true;
        jump.pendingAt = st.time;
    }
    jump.wasJumping = jumping;
    if (!jump.pending) return;
    V3 v = n::GET_ENTITY_VELOCITY(st.ped);
    if (v.z <= 1.0f) {
        if (st.time - jump.pendingAt > 0.6) jump.pending = false;
        return;
    }
    jump.pending = false;
    if (!jump.boosted) {
        jump.boosted = true;
        jump.ped = st.ped;
        jump.fromZ = st.pos.z;
        jump.topZ = st.pos.z;
        jump.factor = f;
    }
    CushionStart(st.ped, 0, n::CAN_PED_RAGDOLL(st.ped) != 0, 20.0);
    n::SET_ENTITY_VELOCITY(st.ped, v.x, v.y, v.z * std::sqrt(f));
}

}

void MovementInit() {
    Ready("fly", true);
    Ready("noclip", true);
    Ready("walk_speed", true);
    Ready("jump_height", true);
    Ready("veh_fly", true);
    Ready("veh_noclip", true);
    Ready("wall_drive", true);
}

void MovementTick() {
    ClipTick();
    FlyTick();
    WallTick();
    CushionTick();
    WalkTick();
    JumpTick();
}

void MovementOff() {
    WalkRelease();
    ClipRelease(Let::Settle);
    FlyRelease(Let::Settle);
    WallRelease(Let::Settle);
    if (cushion.on) SettleOnGround(cushion.vehicle ? cushion.vehicle : cushion.ped, false);
    CushionEnd();
    JumpDone();
}

}
