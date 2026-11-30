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
double landStart = 0;
double releaseStart = 0;
double lastIdle = 0;
double lastNote = 0;
ModSet carrier;
V3 lastGround;
bool haveGround = false;
float fall = 0;
bool prevFly = false, prevNoclip = false;

bool Paused() { return !st.alive || st.flags.dead || st.flags.vehicle || st.flags.scene || st.flags.workspot || st.flags.swimming || st.flags.photo; }

void Hold(bool on) {
    PsmBool(st.player, "ForceIdle", on);
    lastIdle = st.time;
}

void Start(Mode m) {
    if (mode == Mode::None) {
        carrier.Add(st.player, "CanJump", kMul, 0.0f);
        carrier.Add(st.player, "CanCrouch", kMul, 0.0f);
        Hold(true);
        haveGround = false;
        fall = 0;
    }
    mode = m;
    landing = false;
    releasing = false;
    LOG("%s on", m == Mode::Fly ? "fly" : "noclip");
}

void Stop() {
    if (mode == Mode::None) return;
    if (st.player) Hold(false);
    carrier.Clear();
    LOG("%s off", mode == Mode::Fly ? "fly" : "noclip");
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
    V3 ff{f.x, f.y, 0}, rr{r.x, r.y, 0};
    ff = Norm(ff);
    rr = Norm(rr);
    V3 wish = Add(Mul(ff, Axis('W', 'S')), Mul(rr, Axis('D', 'A')));
    float wl = Len(wish);
    V3 pos = st.pos;
    if (!haveGround) {
        lastGround = pos;
        haveGround = true;
    }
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
    } else {
        fall = std::min(fall + 9.8f * st.dt, 10.0f);
        pos.z = st.pos.z - fall * st.dt;
        if (pos.z < lastGround.z - 50.0f) {
            pos = lastGround;
            fall = 0;
        }
    }
    if (!moving && std::fabs(pos.z - st.pos.z) < 0.01f) return;
    Teleport(st.player, pos, Yaw());
}

bool LandStep() {
    V3 hit;
    float above = 1e9f;
    if (Ray(Add(st.pos, {0, 0, 0.3f}), Add(st.pos, {0, 0, -300.0f}), hit)) above = st.pos.z - hit.z;
    if (above <= 0.35f) return true;
    if (st.time - landStart > 15.0) return true;
    float step = std::min(8.0f * st.dt, above == 1e9f ? 8.0f * st.dt : above - 0.05f);
    V3 next = Collide(st.pos, {0, 0, -step});
    Teleport(st.player, next, Yaw());
    return false;
}

bool FreeHere(V3& spot) {
    V3 half{0.3f, 0.3f, 0.85f};
    if (!Blocked(Add(st.pos, {0, 0, 0.95f}), half)) {
        spot = st.pos;
        return true;
    }
    for (float rad : {0.6f, 1.2f, 2.0f, 3.0f}) {
        for (int k = 0; k < 8; ++k) {
            float a = k * 3.14159265f / 4.0f;
            V3 p{st.pos.x + std::cos(a) * rad, st.pos.y + std::sin(a) * rad, st.pos.z};
            V3 g;
            if (Ray({p.x, p.y, p.z + 0.7f}, {p.x, p.y, p.z - 3.0f}, g)) p.z = g.z;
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
    if (!st.inGame || !st.player) {
        mode = Mode::None;
        carrier.list.clear();
        return;
    }
    if (st.newPlayer) {
        mode = Mode::None;
        landing = false;
        releasing = false;
        carrier.list.clear();
    }
    bool fly = On("fly"), noclip = On("noclip");
    if (fly && noclip) {
        if (!prevFly) TurnOff("noclip", "");
        else TurnOff("fly", "");
        fly = On("fly");
        noclip = On("noclip");
    }
    prevFly = fly;
    prevNoclip = noclip;
    if (Paused()) {
        if (mode != Mode::None && (st.flags.dead || !st.alive || st.flags.vehicle)) {
            carrier.Clear();
            mode = Mode::None;
            landing = false;
            releasing = false;
        }
        return;
    }
    if (fly && mode != Mode::Fly) Start(Mode::Fly);
    if (noclip && mode != Mode::Noclip && !fly) Start(Mode::Noclip);
    if (mode == Mode::None) return;
    if (st.time - lastIdle > 0.25) Hold(true);
    if (mode == Mode::Fly && !fly) {
        if (!landing) {
            landing = true;
            landStart = st.time;
        }
        if (LandStep()) Stop();
        return;
    }
    if (mode == Mode::Noclip && !noclip) {
        if (!releasing) {
            releasing = true;
            releaseStart = st.time;
        }
        V3 spot;
        if (FreeHere(spot)) {
            if (Dist(spot, st.pos) > 0.05f) Teleport(st.player, spot, Yaw());
            Stop();
            return;
        }
        if (st.time - lastNote > 6.0) {
            lastNote = st.time;
            Note("Walk out of the wall to finish turning Noclip off");
        }
        NoclipStep();
        return;
    }
    if (mode == Mode::Fly) FlyStep();
    else NoclipStep();
}

void MovementOff() {
    if (mode == Mode::None) return;
    if (st.player && mode == Mode::Fly) {
        V3 hit;
        if (Ray(Add(st.pos, {0, 0, 0.3f}), Add(st.pos, {0, 0, -300.0f}), hit) && st.pos.z - hit.z > 0.4f)
            Teleport(st.player, {st.pos.x, st.pos.y, hit.z + 0.05f}, Yaw());
    }
    if (st.player && mode == Mode::Noclip) {
        V3 spot;
        if (FreeHere(spot) && Dist(spot, st.pos) > 0.05f) Teleport(st.player, spot, Yaw());
    }
    Stop();
}

}
