#include "game/internal.h"
#include "ingame/log.h"
#include <windows.h>
#include <algorithm>
#include <cmath>

namespace cp {

namespace {

constexpr int kMul = 2;

enum class Mode { None, Fly, Noclip };

Mode mode = Mode::None;
bool landing = false;
bool releasing = false;
double landTime = 0;
double lastIdle = 0;
double lastNote = 0;
ModSet& carrier = *new ModSet;
red::Value& holder = *new red::Value;
V3 lastGround;
bool haveGround = false;
float fall = 0;
bool prevFly = false;

bool Paused() {
    return !st.alive || st.flags.dead || st.flags.vehicle || st.flags.scene || st.flags.workspot || st.flags.swimming || st.flags.photo ||
           st.flags.menu;
}

void Hold(bool on) {
    PsmBool(st.player, "ForceIdle", on);
    lastIdle = st.time;
    if (on && holder.Object() != st.player) holder = red::Weak(st.player);
    if (!on) holder.Reset();
}

void Start(Mode m) {
    if (mode == Mode::None) {
        carrier.Add(st.player, "CanJump", kMul, 0.0f);
        carrier.Add(st.player, "CanCrouch", kMul, 0.0f);
        Hold(true);
    }
    mode = m;
    landing = false;
    releasing = false;
    landTime = 0;
    haveGround = false;
    fall = 0;
    LOG("%s on", m == Mode::Fly ? "fly" : "noclip");
}

void Stop() {
    if (mode == Mode::None && !holder.valid() && carrier.Empty()) return;
    if (st.player) Hold(false);
    holder.Reset();
    carrier.Clear();
    if (mode != Mode::None) LOG("%s off", mode == Mode::Fly ? "fly" : "noclip");
    mode = Mode::None;
    landing = false;
    releasing = false;
}

void ReleaseOld() {
    void* old = holder.Alive() ? holder.Object() : nullptr;
    if (old && old != st.player) PsmBool(old, "ForceIdle", false);
    holder.Reset();
    carrier.Clear();
    mode = Mode::None;
    landing = false;
    releasing = false;
}

bool Key(int vk) { return KeyDown(vk); }

float Axis(int pos, int neg) { return (Key(pos) ? 1.0f : 0.0f) - (Key(neg) ? 1.0f : 0.0f); }

float Yaw() {
    float y = 0;
    GetYaw(st.player, y);
    return y;
}

void NoteOnce(const char* text) {
    if (st.time - lastNote < 6.0) return;
    lastNote = st.time;
    Note(text);
}

bool GroundBelow(const V3& p, float depth, V3& hit) { return Ray({p.x, p.y, p.z + 0.3f}, {p.x, p.y, p.z - depth}, hit); }

V3 Collide(V3 pos, V3 delta) {
    for (int iter = 0; iter < 2; ++iter) {
        float len = Len(delta);
        if (len < 1e-4f) break;
        V3 dir = Mul(delta, 1.0f / len);
        float best = len;
        bool hitAny = false;
        V3 hitN{0, 0, 0};
        for (float h : {0.25f, 0.95f, 1.65f}) {
            V3 a = Add(pos, {0, 0, h});
            V3 b = Add(a, Mul(dir, len + 0.4f));
            V3 hit, n;
            if (Ray(a, b, hit, &n)) {
                float d = Dist(a, hit) - 0.4f;
                if (d < best) {
                    best = std::max(0.0f, d);
                    hitN = n;
                    hitAny = true;
                }
            }
        }
        if (!hitAny) return Add(pos, delta);
        pos = Add(pos, Mul(dir, best));
        V3 rest = Sub(delta, Mul(dir, best));
        float nl = Len(hitN);
        if (nl < 1e-4f) break;
        hitN = Mul(hitN, 1.0f / nl);
        delta = Sub(rest, Mul(hitN, Dot(rest, hitN)));
    }
    return pos;
}

void FlyStep() {
    V3 cam, f, r;
    float fov = 0;
    if (!Camera(cam, f, r, fov)) return;
    float fw = Axis('W', 'S'), sd = Axis('D', 'A'), up = (Key(VK_SPACE) ? 1.0f : 0.0f) - (Key(VK_CONTROL) ? 1.0f : 0.0f);
    V3 wish = Add(Add(Mul(f, fw), Mul(r, sd)), {0, 0, up});
    float wl = Len(wish);
    if (wl < 1e-3f) return;
    wish = Mul(wish, 1.0f / wl);
    float speed = 4.0f * std::clamp(Value("fly_speed"), 1.0f, 10.0f) * (Key(VK_SHIFT) ? 2.5f : 1.0f);
    V3 next = Collide(st.pos, Mul(wish, speed * st.dt));
    Teleport(st.player, next, Yaw());
}

void NoclipStep() {
    V3 cam, f, r;
    float fov = 0;
    if (!Camera(cam, f, r, fov)) return;
    V3 ff = Norm({f.x, f.y, 0}), rr = Norm({r.x, r.y, 0});
    V3 wish = Add(Mul(ff, Axis('W', 'S')), Mul(rr, Axis('D', 'A')));
    float wl = Len(wish);
    V3 pos = st.pos;
    bool moving = wl > 1e-3f;
    if (moving) {
        wish = Mul(wish, 1.0f / wl);
        float walk = std::max(1.0f, Value("walk_speed"));
        float speed = (Key(VK_SHIFT) ? 8.0f : 4.0f) * walk;
        pos = Add(pos, Mul(wish, speed * st.dt));
    }
    V3 hit;
    if (Ray({pos.x, pos.y, st.pos.z + 0.7f}, {pos.x, pos.y, st.pos.z - 3.0f}, hit)) {
        pos.z = hit.z;
        fall = 0;
        lastGround = pos;
        haveGround = true;
    } else if (Ray({pos.x, pos.y, st.pos.z + 0.7f}, {pos.x, pos.y, st.pos.z - 1000.0f}, hit)) {
        fall = std::min(fall + 9.8f * st.dt, 30.0f);
        pos.z = std::max(hit.z, st.pos.z - fall * st.dt);
    } else {
        fall = 0;
        if (haveGround) pos = lastGround;
        else pos.z = st.pos.z;
        NoteOnce("There is no ground here, so Noclip keeps you where you are");
    }
    if (!moving && std::fabs(pos.z - st.pos.z) < 0.01f && Dist(pos, st.pos) < 0.01f) return;
    Teleport(st.player, pos, Yaw());
}

bool LandStep() {
    landTime += st.dt;
    V3 hit;
    bool ground = GroundBelow(st.pos, 1000.0f, hit);
    if (!ground) {
        NoteOnce("There is no ground under you. Fly over solid ground to land, or turn Fly back on");
        return false;
    }
    float above = st.pos.z - hit.z;
    if (above <= 0.35f) return true;
    if (landTime > 20.0) {
        Teleport(st.player, {st.pos.x, st.pos.y, hit.z + 0.05f}, Yaw());
        return true;
    }
    float speed = std::clamp(above * 0.8f, 8.0f, 60.0f);
    float step = std::min(speed * st.dt, above - 0.05f);
    V3 next = Collide(st.pos, {0, 0, -step});
    Teleport(st.player, next, Yaw());
    return false;
}

bool Grounded(V3& p) {
    V3 g;
    if (!Ray({p.x, p.y, p.z + 0.7f}, {p.x, p.y, p.z - 0.6f}, g)) return false;
    p.z = g.z;
    return true;
}

bool FreeHere(V3& spot, float maxRadius) {
    V3 half{0.3f, 0.3f, 0.8f};
    V3 here = st.pos;
    if (Grounded(here) && !Blocked(Add(here, {0, 0, 0.95f}), half)) {
        spot = here;
        return true;
    }
    for (float rad : {0.6f, 1.2f, 2.0f, 3.0f, 4.5f, 6.0f}) {
        if (rad > maxRadius) break;
        for (int k = 0; k < 8; ++k) {
            float a = k * 3.14159265f / 4.0f;
            V3 p{st.pos.x + std::cos(a) * rad, st.pos.y + std::sin(a) * rad, st.pos.z};
            if (!Grounded(p)) continue;
            if (!Blocked(Add(p, {0, 0, 0.95f}), half)) {
                spot = p;
                return true;
            }
        }
    }
    return false;
}

}

void MovementInit() {
    Ready("fly", true);
    Ready("noclip", true);
}

void MovementTick() {
    if (!st.inGame || !st.player) return;
    bool same = holder.Alive() && holder.Object() == st.player;
    if (st.newPlayer && !same && (mode != Mode::None || holder.valid() || !carrier.Empty())) ReleaseOld();
    bool fly = On("fly"), noclip = On("noclip");
    if (fly && noclip) {
        if (!prevFly) TurnOff("noclip", "");
        else TurnOff("fly", "");
        fly = On("fly");
        noclip = On("noclip");
    }
    prevFly = fly;
    if (Paused()) {
        bool release = st.flags.dead || !st.alive || st.flags.vehicle || st.flags.swimming;
        if (release && mode != Mode::None) Stop();
        return;
    }
    if (fly && mode != Mode::Fly) Start(Mode::Fly);
    if (noclip && mode != Mode::Noclip && !fly) Start(Mode::Noclip);
    if (mode == Mode::None) return;
    if (st.time - lastIdle > 0.25) Hold(true);
    if (mode == Mode::Fly && fly) {
        landing = false;
        FlyStep();
        return;
    }
    if (mode == Mode::Fly) {
        if (!landing) {
            landing = true;
            landTime = 0;
        }
        if (LandStep()) Stop();
        return;
    }
    if (noclip) {
        releasing = false;
        NoclipStep();
        return;
    }
    releasing = true;
    V3 spot;
    if (FreeHere(spot, 3.0f)) {
        if (Dist(spot, st.pos) > 0.05f) Teleport(st.player, spot, Yaw());
        Stop();
        return;
    }
    NoteOnce("Walk out of the wall to finish turning Noclip off");
    NoclipStep();
}

void MovementOff() {
    if (mode == Mode::None && !holder.valid() && carrier.Empty()) return;
    if (st.player && mode == Mode::Fly) {
        V3 hit;
        if (GroundBelow(st.pos, 1000.0f, hit) && st.pos.z - hit.z > 0.4f) Teleport(st.player, {st.pos.x, st.pos.y, hit.z + 0.05f}, Yaw());
    }
    if (st.player && mode == Mode::Noclip) {
        V3 spot;
        V3 hit;
        if (FreeHere(spot, 6.0f)) {
            if (Dist(spot, st.pos) > 0.05f) Teleport(st.player, spot, Yaw());
        } else if (haveGround) {
            Teleport(st.player, lastGround, Yaw());
        } else if (GroundBelow(st.pos, 1000.0f, hit)) {
            Teleport(st.player, {st.pos.x, st.pos.y, hit.z + 0.05f}, Yaw());
        }
    }
    Stop();
}

}
