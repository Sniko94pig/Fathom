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

int Target(bool& vehicle) {
    vehicle = false;
    if (!st.ped || !st.alive) return 0;
    if (st.vehicle) {
        if (!st.driver) return 0;
        vehicle = true;
        return st.vehicle;
    }
    return st.ped;
}

Hit Probe(const V3& a, const V3& b, int ignore) {
    Hit h;
    int handle = n::START_EXPENSIVE_SYNCHRONOUS_SHAPE_TEST_LOS_PROBE(a.x, a.y, a.z, b.x, b.y, b.z, kProbeWorld, ignore, 7);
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
    g_flyWasOn = On("fly");
    bool vehicle = false;
    int e = On("fly") && !On("noclip") ? Target(vehicle) : 0;
    if (e && (st.cutscene || st.switching || !n::IS_PLAYER_CONTROL_ON(st.player))) {
        FlyRelease(Let::Fall);
        return;
    }
    if (!e) {
        FlyRelease(On("noclip") ? Let::Stop : Let::Fall);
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
        fresh = justOn && !vehicle && !clip.active;
        LOG("fly on for %s %d", vehicle ? "vehicle" : "ped", e);
    }
    Input in = ReadInput();
    float yaw = 0;
    V3 dir = MoveDir(in, yaw);
    float speed = (vehicle ? 20.0f : 12.0f) * std::clamp(Value("fly_speed"), 1.0f, 10.0f) * (in.fast ? 2.5f : 1.0f);
    bool airborne = n::IS_ENTITY_IN_AIR(e) != 0;
    if (vehicle) {
        float dt = std::min(st.dt, 0.05f);
        if (!fly.flying) {
            if (!(in.up > 0)) return;
            fly.flying = true;
            fly.vel = n::GET_ENTITY_VELOCITY(e);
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
        if (in.any()) {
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
    int e = On("noclip") ? Target(vehicle) : 0;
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
    float speed = 8.0f * std::clamp(Value("noclip_speed"), 1.0f, 10.0f) * (in.fast ? 3.0f : 1.0f);
    float dt = std::min(st.dt, 0.05f);
    clip.vel = Add(clip.vel, Mul(Sub(Mul(dir, speed), clip.vel), 1.0f - std::exp(-dt * 10.0f)));
    if (!in.any() && Len(clip.vel) < 0.2f) clip.vel = {0, 0, 0};
    if (Len(clip.vel) > 1e-4f) {
        V3 p = n::GET_ENTITY_COORDS(e, false);
        V3 q = Add(p, Mul(clip.vel, dt));
        MoveKeepingTasks(e, q.x, q.y, q.z);
    }
    if (vehicle) n::SET_ENTITY_HEADING(e, yaw);
    else FaceTo(e, yaw);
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
}

void MovementTick() {
    ClipTick();
    FlyTick();
    CushionTick();
    WalkTick();
    JumpTick();
}

void MovementOff() {
    WalkRelease();
    ClipRelease(Let::Settle);
    FlyRelease(Let::Settle);
    if (cushion.on) SettleOnGround(cushion.vehicle ? cushion.vehicle : cushion.ped, false);
    CushionEnd();
    JumpDone();
}

}
