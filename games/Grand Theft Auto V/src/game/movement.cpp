#include "game/internal.h"
#include "ingame/log.h"
#include <windows.h>
#include <algorithm>

namespace gtav {

namespace {

const int kOnFoot[] = {21, 22, 30, 31, 32, 33, 34, 35, 36, 44, 144, 145, 146, 147, 148, 149, 150, 151, 152, 153, 154};
const int kInCar[] = {59, 60, 61, 62, 63, 64, 71, 72, 73, 76, 87, 88, 89, 90, 107, 108, 109, 110, 111, 112, 113};

struct Input {
    float fwd = 0, side = 0, up = 0;
    bool fast = false;
    bool any() const { return fwd != 0 || side != 0 || up != 0; }
};

const char* const kFlyDict = "skydive@base";
const char* const kFlyClip = "free_idle";

struct Flight {
    bool active = false;
    int entity = 0;
    bool vehicle = false;
    bool flying = false;
    bool ragdoll = true;
    ULONGLONG liftAt = 0;
    ULONGLONG poseAsk = 0;
    ULONGLONG poseStart = 0;
    bool posePlayed = false;
    bool poseOff = false;
} fly;

bool g_poseMissing = false;
bool g_poseAsked = false;
bool g_flyWasOn = false;

struct Clip {
    bool active = false;
    int entity = 0;
    bool vehicle = false;
    bool collisionWasOff = false;
} clip;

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

void SettleOnGround(int e) {
    if (!e || !n::DOES_ENTITY_EXIST(e)) return;
    V3 p = n::GET_ENTITY_COORDS(e, false);
    float gz = 0;
    bool below = n::GET_GROUND_Z_FOR_3D_COORD(p.x, p.y, p.z + 1.0f, &gz, 0, 0) != 0;
    float wh = 0;
    if (below && n::GET_WATER_HEIGHT(p.x, p.y, p.z + 1.0f, &wh) && wh > gz) gz = wh;
    if (below && p.z - gz <= 3.0f) return;
    float top = 0;
    if (!below) {
        if (!n::GET_GROUND_Z_FOR_3D_COORD(p.x, p.y, 1000.0f, &top, 0, 0)) return;
        if (top <= p.z) return;
        gz = top;
    }
    n::SET_ENTITY_COORDS_NO_OFFSET(e, p.x, p.y, gz + 1.0f, 0, 0, 0);
    n::SET_ENTITY_VELOCITY(e, 0, 0, 0);
}

void PoseReset() {
    fly.poseAsk = 0;
    fly.poseStart = 0;
    fly.posePlayed = false;
    fly.poseOff = false;
}

void FlyPose(int e) {
    if (g_poseMissing || fly.poseOff) return;
    if (!g_poseAsked) {
        g_poseAsked = true;
        if (!n::DOES_ANIM_DICT_EXIST(kFlyDict)) {
            g_poseMissing = true;
            LOG("fly pose not found, flying without it");
            return;
        }
    }
    ULONGLONG now = GetTickCount64();
    if (!fly.poseStart) fly.poseStart = now;
    bool loaded = n::HAS_ANIM_DICT_LOADED(kFlyDict) != 0;
    if (loaded && n::IS_ENTITY_PLAYING_ANIM(e, kFlyDict, kFlyClip, 3)) {
        fly.posePlayed = true;
        return;
    }
    if (!fly.posePlayed && now - fly.poseStart > 4000) {
        fly.poseOff = true;
        static bool told = false;
        if (!told) {
            told = true;
            LOG("fly pose did not play, flying without it");
        }
        return;
    }
    if (!loaded) {
        n::REQUEST_ANIM_DICT(kFlyDict);
        return;
    }
    if (now - fly.poseAsk >= 500) {
        fly.poseAsk = now;
        n::TASK_PLAY_ANIM(e, kFlyDict, kFlyClip, 4.0f, -4.0f, -1, 1, 0.0f, 0, 0, 0);
    }
}

bool OnFoot(int e) { return !n::IS_ENTITY_DEAD(e, 0) && !n::IS_PED_IN_ANY_VEHICLE(e, 1); }

void FlyStand(int e) {
    n::SET_PED_GRAVITY(e, 1);
    n::SET_PED_CAN_RAGDOLL(e, fly.ragdoll ? 1 : 0);
    if (OnFoot(e)) n::CLEAR_PED_TASKS_IMMEDIATELY(e);
    else if (n::IS_ENTITY_PLAYING_ANIM(e, kFlyDict, kFlyClip, 3)) n::STOP_ANIM_TASK(e, kFlyDict, kFlyClip, -4.0f);
    fly.flying = false;
    PoseReset();
}

void FlyRelease(bool settle) {
    if (!fly.active) return;
    int e = fly.entity;
    if (e && n::DOES_ENTITY_EXIST(e)) {
        bool wasFlying = fly.flying;
        if (fly.vehicle) {
            n::SET_VEHICLE_GRAVITY(e, 1);
        } else if (wasFlying) {
            FlyStand(e);
        } else {
            n::SET_PED_GRAVITY(e, 1);
            n::SET_PED_CAN_RAGDOLL(e, fly.ragdoll ? 1 : 0);
        }
        if (settle && wasFlying && (fly.vehicle || OnFoot(e))) SettleOnGround(e);
    }
    if (g_poseAsked && n::HAS_ANIM_DICT_LOADED(kFlyDict)) n::REMOVE_ANIM_DICT(kFlyDict);
    fly = Flight{};
}

void FlyTick() {
    bool justOn = On("fly") && !g_flyWasOn;
    g_flyWasOn = On("fly");
    bool vehicle = false;
    int e = On("fly") && !On("noclip") ? Target(vehicle) : 0;
    if (!e) {
        FlyRelease(!On("noclip"));
        return;
    }
    if (fly.active && fly.entity != e) FlyRelease(true);
    bool fresh = false;
    if (!fly.active) {
        fly.active = true;
        fly.entity = e;
        fly.vehicle = vehicle;
        fly.ragdoll = vehicle ? true : n::CAN_PED_RAGDOLL(e) != 0;
        fresh = justOn && !vehicle && !clip.active;
        LOG("fly on for %s %d", vehicle ? "vehicle" : "ped", e);
    }
    Input in = ReadInput();
    float yaw = 0;
    V3 dir = MoveDir(in, yaw);
    float speed = (vehicle ? 20.0f : 12.0f) * std::clamp(Value("fly_speed"), 1.0f, 10.0f) * (in.fast ? 2.5f : 1.0f);
    bool airborne = n::IS_ENTITY_IN_AIR(e) != 0;
    if (vehicle) {
        if (!fly.flying) {
            if (!(in.up > 0)) return;
            fly.flying = true;
        } else if (!airborne && !in.any()) {
            fly.flying = false;
            n::SET_VEHICLE_GRAVITY(e, 1);
            return;
        }
        BlockControls(true);
        n::SET_VEHICLE_GRAVITY(e, 0);
        V3 v = Mul(dir, speed);
        n::SET_ENTITY_VELOCITY(e, v.x, v.y, v.z);
        if (in.any()) n::SET_ENTITY_HEADING(e, yaw);
        return;
    }
    if (!fly.flying) {
        if (!(fresh || in.up > 0 || airborne)) return;
        fly.flying = true;
        PoseReset();
        fly.liftAt = GetTickCount64();
        n::SET_PED_CAN_RAGDOLL(e, 0);
        n::SET_PED_GRAVITY(e, 0);
        if (!airborne) {
            V3 p = n::GET_ENTITY_COORDS(e, false);
            n::SET_ENTITY_COORDS_NO_OFFSET(e, p.x, p.y, p.z + 1.5f, 0, 0, 0);
        }
        n::SET_ENTITY_VELOCITY(e, 0, 0, 0);
        return;
    }
    if (!airborne && in.up <= 0 && (in.up < 0 || !in.any()) && GetTickCount64() - fly.liftAt > 500) {
        FlyStand(e);
        return;
    }
    BlockControls(false);
    n::SET_PED_CAN_RAGDOLL(e, 0);
    n::SET_PED_GRAVITY(e, 0);
    FlyPose(e);
    V3 v = Mul(dir, speed);
    n::SET_ENTITY_VELOCITY(e, v.x, v.y, v.z);
    n::SET_ENTITY_HEADING(e, yaw);
}

void ClipRelease(bool settle) {
    if (!clip.active) return;
    int e = clip.entity;
    if (e && n::DOES_ENTITY_EXIST(e)) {
        n::FREEZE_ENTITY_POSITION(e, 0);
        if (!clip.collisionWasOff) n::SET_ENTITY_COLLISION(e, 1, 1);
        n::SET_ENTITY_VELOCITY(e, 0, 0, 0);
        if (settle) SettleOnGround(e);
    }
    clip = Clip{};
}

void ClipTick() {
    bool vehicle = false;
    int e = On("noclip") ? Target(vehicle) : 0;
    if (!e) {
        ClipRelease(!(On("fly") && !clip.vehicle));
        return;
    }
    if (clip.active && clip.entity != e) ClipRelease(true);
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
    Input in = ReadInput();
    float yaw = 0;
    V3 dir = MoveDir(in, yaw);
    float speed = 8.0f * std::clamp(Value("noclip_speed"), 1.0f, 10.0f) * (in.fast ? 3.0f : 1.0f);
    V3 p = n::GET_ENTITY_COORDS(e, false);
    if (in.any()) {
        V3 q = Add(p, Mul(dir, speed * std::min(st.dt, 0.05f)));
        n::SET_ENTITY_COORDS_NO_OFFSET(e, q.x, q.y, q.z, 0, 0, 0);
    }
    n::SET_ENTITY_HEADING(e, yaw);
}

}

void MovementInit() {
    Ready("fly", true);
    Ready("noclip", true);
}

void MovementTick() {
    ClipTick();
    FlyTick();
}

void MovementOff() {
    ClipRelease(true);
    FlyRelease(true);
}

bool MovementBusy() { return fly.active || clip.active; }

}
