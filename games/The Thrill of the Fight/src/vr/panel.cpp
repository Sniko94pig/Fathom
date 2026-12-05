#include "vr/panel.h"
#include "ingame/log.h"
#include "vr/gfx.h"
#include "vr/quad.h"
#include <algorithm>
#include <cmath>

namespace vrpanel {

namespace {

using un::Fn;

Fn lrCount("UnityEngine.LineRenderer", "set_positionCount", 1);
Fn lrSetPos("UnityEngine.LineRenderer", "SetPosition", 2);
Fn lrStartW("UnityEngine.LineRenderer", "set_startWidth", 1);
Fn lrEndW("UnityEngine.LineRenderer", "set_endWidth", 1);
Fn lrStartC("UnityEngine.LineRenderer", "set_startColor", 1);
Fn lrEndC("UnityEngine.LineRenderer", "set_endColor", 1);
Fn lrWorld("UnityEngine.LineRenderer", "set_useWorldSpace", 1);
Fn rendMat("UnityEngine.Renderer", "set_sharedMaterial", 1);
Fn rendShadows("UnityEngine.Renderer", "set_shadowCastingMode", 1);
Fn rendReceive("UnityEngine.Renderer", "set_receiveShadows", 1);
Fn rendEnabled("UnityEngine.Renderer", "set_enabled", 1);
Fn graphicDefault("UnityEngine.UI.Graphic", "get_defaultGraphicMaterial", 0);
Fn setFlags("UnityEngine.Object", "set_hideFlags", 1);

enum class Mode { None, Finger, Ray };

struct Spot {
    float x = 0.0f, y = 0.0f, age = 0.0f;
};

const int kDontSave = 52;
const float kPull = 0.65f;
const float kLet = 0.45f;
const float kBeam = 0.6f;
const float kHold = 0.03f;
const float kBack = 0.1f;
const float kLinger = 0.1f;
const int kTrail = 24;

Config cfg;
vrq::Quad quad;
un::Hold texture, parent, laserGo, laser;
bool created = false;
bool laserOn = false;
float laserScale = -1.0f;
int laserLook = -1;
bool open = false;
float anim = 0.0f;
bool lastToggle = false;
float toggleCool = 0.0f;
Quat face;
bool faceInit = false;
Mode mode = Mode::None;
bool armed = false, poke = false, trigArmed = false, trigDown = false;
Vec3 aimDir{0, 0, 1};
bool aimInit = false;
Spot trail[kTrail];
int trailN = 0;
bool held = false;
float heldX = 0.0f, heldY = 0.0f, linger = 0.0f;
float px = -1.0f, py = -1.0f;
bool busy = false;
bool shown = false;
Vec3 lastC;
Quat lastFace;
float lastW = 0.0f, lastH = 0.0f;

void LaserShow(bool on) {
    Object* l = laser.get();
    if (on == laserOn || !un::Alive(l)) return;
    laserOn = on;
    rendEnabled.Call(l, {&on});
}

void LaserLook(bool hit) {
    Object* l = laser.get();
    int look = hit ? 1 : 0;
    if (look == laserLook || !un::Alive(l)) return;
    laserLook = look;
    un::Color c0{1.0f, 0.275f, 0.333f, 0.95f}, c1{1.0f, 0.275f, 0.333f, hit ? 0.8f : 0.0f};
    lrStartC.Call(l, {&c0});
    lrEndC.Call(l, {&c1});
}

void LaserSet(Vec3 a, Vec3 b, float s) {
    Object* l = laser.get();
    if (!un::Alive(l)) return;
    int i0 = 0, i1 = 1;
    lrSetPos.Call(l, {&i0, &a});
    lrSetPos.Call(l, {&i1, &b});
    if (std::fabs(s - laserScale) > 1e-3f) {
        laserScale = s;
        float w0 = 0.004f * s, w1 = 0.002f * s;
        lrStartW.Call(l, {&w0});
        lrEndW.Call(l, {&w1});
    }
}

void MakeLaser() {
    Object* go = un::NewGameObject("Fathom Pointer");
    if (!go) return;
    int flags = kDontSave;
    setFlags.Call(go, {&flags});
    un::SetLayer(go, cfg.layer);
    Object* lr = un::AddComponent(go, un::Cls("UnityEngine.LineRenderer"));
    if (!lr) {
        un::Destroy(go);
        return;
    }
    laserGo.set(go);
    laser.set(lr);
    int two = 2;
    lrCount.Call(lr, {&two});
    bool world = true;
    lrWorld.Call(lr, {&world});
    Object* mat = graphicDefault.Call(nullptr);
    if (un::Alive(mat)) rendMat.Call(lr, {mat});
    int off = 0;
    rendShadows.Call(lr, {&off});
    bool no = false;
    rendReceive.Call(lr, {&no});
    laserLook = -1;
    LaserLook(false);
    laserScale = -1.0f;
    laserOn = true;
    LaserShow(false);
}

bool MakeQuad() {
    parent.reset();
    if (!quad.Create("Fathom Menu", cfg.layer, texture.get(), false, 30000)) return false;
    quad.Show(false);
    return true;
}

void Remember(float x, float y, float dt) {
    int n = std::min(trailN, kTrail - 1);
    for (int i = n; i > 0; --i) {
        trail[i] = trail[i - 1];
        trail[i].age += dt;
    }
    trail[0] = Spot{x, y, 0.0f};
    trailN = n + 1;
}

Spot Before(float age) {
    for (int i = 0; i < trailN; ++i)
        if (trail[i].age >= age) return trail[i];
    return trail[std::max(trailN - 1, 0)];
}

void Release() {
    mode = Mode::None;
    armed = poke = trigArmed = trigDown = false;
    aimInit = false;
    trailN = 0;
    held = false;
    linger = 0.0f;
    px = py = -1.0f;
    busy = false;
    vrgfx::SetPointer(cfg.target, -1.0f, -1.0f, false, false);
    LaserShow(false);
}

}

bool Create(const Config& c, Object* tex) {
    Destroy();
    cfg = c;
    texture.set(tex);
    if (!MakeQuad()) {
        texture.reset();
        return false;
    }
    MakeLaser();
    created = true;
    open = false;
    anim = 0.0f;
    faceInit = false;
    vrgfx::SetActive(cfg.target, false);
    return true;
}

bool Alive() { return created && quad.Alive(); }

Feedback Update(const Input& in) {
    Feedback fb;
    if (!created) return fb;
    float dt = std::clamp(in.dt, 0.0f, 0.1f);
    toggleCool = std::max(0.0f, toggleCool - dt);
    bool edge = in.toggle && !lastToggle;
    lastToggle = in.toggle;
    if (edge && toggleCool <= 0.0f) {
        toggleCool = 0.3f;
        if (!open && !in.allowOpen) {
            fb.refused = true;
        } else {
            open = !open;
            if (open) fb.opened = true;
            else fb.closed = true;
        }
    }
    if (open && !in.allowOpen) {
        open = false;
        fb.closed = true;
    }
    if (!quad.Alive() && !MakeQuad()) {
        Release();
        return fb;
    }
    if (!un::Alive(laser.get())) MakeLaser();

    float target = open ? 1.0f : 0.0f;
    anim += (target - anim) * (1.0f - std::exp(-(open ? 12.0f : 16.0f) * dt));
    if (std::fabs(target - anim) < 0.004f) anim = target;
    bool vis = anim > 0.0f && in.anchorPose.valid && in.head.valid;
    quad.Show(vis);
    vrgfx::SetActive(cfg.target, vis);
    shown = false;
    if (!vis) {
        Release();
        if (!open) faceInit = false;
        return fb;
    }

    float s = in.scale > 0.05f && std::isfinite(in.scale) ? in.scale : 1.0f;
    float W = cfg.width * s, H = W * (float)cfg.texH / (float)cfg.texW;
    float k = 0.9f + 0.1f * anim;
    float dw = W * k, dh = H * k;
    Vec3 hand = in.anchorPose.pos;
    Vec3 C = un::Add(hand, Vec3{0.0f, cfg.lift * s + H * 0.5f - (1.0f - anim) * 0.03f * s, 0.0f});
    Vec3 toPanel = un::Sub(C, in.head.pos);
    if (un::Len(toPanel) < 0.05f * s) toPanel = un::Rotate(in.head.rot, Vec3{0, 0, 1});
    Quat want = un::LookRotation(toPanel, Vec3{0, 1, 0});
    if (!faceInit) {
        face = want;
        faceInit = true;
    } else {
        face = un::Slerp(face, want, 1.0f - std::exp(-12.0f * dt));
    }
    quad.SetSize(dw, dh);
    quad.SetColor({1, 1, 1, std::clamp(anim * 1.2f, 0.0f, 1.0f)});
    Object* a = in.anchor;
    if (un::Alive(a)) {
        if (parent.get() != a) {
            parent.set(a);
            quad.SetParent(a);
        }
        quad.ScaleTo(in.anchorScale);
        Quat inv = un::Inverse(in.anchorPose.rot);
        quad.SetLocalPose(un::Rotate(inv, un::Sub(C, hand)), un::QMul(inv, face));
    } else {
        if (parent.held()) {
            parent.reset();
            quad.SetParent(nullptr);
        }
        quad.SetPose(C, face);
    }

    Vec3 right = un::Rotate(face, Vec3{1, 0, 0}), up = un::Rotate(face, Vec3{0, 1, 0}), fwd = un::Rotate(face, Vec3{0, 0, 1});
    bool ready = anim > 0.92f;
    shown = true;
    lastC = C;
    lastFace = face;
    lastW = dw;
    lastH = dh;
    auto toPixel = [&](float x, float y) {
        x = std::clamp(x, -dw * 0.5f, dw * 0.5f);
        y = std::clamp(y, -dh * 0.5f, dh * 0.5f);
        px = (x / dw + 0.5f) * (float)cfg.texW;
        py = (0.5f - y / dh) * (float)cfg.texH;
    };

    bool fingerHover = false;
    float fx = 0.0f, fy = 0.0f;
    if (ready && in.fingerValid) {
        Vec3 d = un::Sub(in.finger, C);
        float x = un::Dot(d, right), y = un::Dot(d, up), front = -un::Dot(d, fwd);
        float m = 0.012f * s;
        bool inside = std::fabs(x) <= dw * 0.5f + m && std::fabs(y) <= dh * 0.5f + m;
        bool near = inside && front <= 0.07f * s && front >= -0.03f * s;
        if (mode == Mode::Finger && poke) {
            float mm = 0.03f * s;
            bool keep = std::fabs(x) <= dw * 0.5f + mm && std::fabs(y) <= dh * 0.5f + mm && front <= 0.02f * s && front >= -0.06f * s;
            if (!keep) {
                poke = false;
                armed = false;
            }
            fingerHover = keep || near;
        } else {
            fingerHover = near;
            if (near) {
                if (front > 0.016f * s) armed = true;
                else if (armed && front <= 0.008f * s) {
                    poke = true;
                    armed = false;
                }
            } else {
                armed = false;
            }
        }
        fx = x;
        fy = y;
    }

    bool beam = ready && !fingerHover && in.ray && in.fingerValid && in.aimValid;
    bool rayHit = false;
    float rx = 0.0f, ry = 0.0f;
    Vec3 tip = in.finger, end = in.finger;
    if (beam) {
        Vec3 goal = un::Norm(in.aim);
        aimDir = aimInit ? un::Norm(un::Lerp(aimDir, goal, 1.0f - std::exp(-30.0f * dt))) : goal;
        aimInit = true;
        end = un::Add(tip, un::Mul(aimDir, kBeam * s));
        float denom = un::Dot(aimDir, fwd);
        if (denom > 1e-3f) {
            float t = un::Dot(un::Sub(C, tip), fwd) / denom;
            if (t > 0.0f && t < 4.0f * s) {
                Vec3 hit = un::Add(tip, un::Mul(aimDir, t));
                Vec3 d = un::Sub(hit, C);
                float x = un::Dot(d, right), y = un::Dot(d, up);
                if (std::fabs(x) <= dw * 0.5f && std::fabs(y) <= dh * 0.5f) {
                    rayHit = true;
                    rx = x;
                    ry = y;
                    end = hit;
                }
            }
        }
    } else {
        aimInit = false;
    }

    Mode next = fingerHover ? Mode::Finger : rayHit ? Mode::Ray : Mode::None;
    if (next != mode) {
        if (next != Mode::Finger) poke = armed = false;
        mode = next;
        trigArmed = in.trigger < kLet;
        trigDown = false;
        held = false;
        linger = 0.0f;
        trailN = 0;
    }

    bool present = mode != Mode::None;
    bool down = false;
    if (present) {
        float x = mode == Mode::Finger ? fx : rx, y = mode == Mode::Finger ? fy : ry;
        bool was = trigDown;
        if (!trigArmed && in.trigger < kLet) trigArmed = true;
        if (trigArmed) {
            if (!trigDown && in.trigger >= kPull) trigDown = true;
            else if (trigDown && in.trigger <= kLet) trigDown = false;
        }
        Remember(x, y, dt);
        float r = kHold * s;
        if (trigDown && !was) {
            Spot b = Before(kBack);
            bool close = std::hypot(b.x - x, b.y - y) <= r;
            held = true;
            heldX = close ? b.x : x;
            heldY = close ? b.y : y;
            linger = 0.0f;
        }
        if (!trigDown && was && held) linger = kLinger;
        if (held && std::hypot(x - heldX, y - heldY) > r) {
            held = false;
            linger = 0.0f;
        }
        if (held) {
            x = heldX;
            y = heldY;
            if (mode == Mode::Ray) end = un::Add(C, un::Add(un::Mul(right, x), un::Mul(up, y)));
            if (!trigDown) {
                linger -= dt;
                if (linger <= 0.0f) held = false;
            }
        }
        down = poke || trigDown;
        toPixel(x, y);
    } else {
        px = py = -1.0f;
    }
    if (beam) {
        LaserLook(rayHit);
        LaserSet(tip, end, s);
        LaserShow(true);
    } else {
        LaserShow(false);
    }
    vrgfx::SetPointer(cfg.target, px, py, present, down);
    busy = mode != Mode::None;
    return fb;
}

bool IsOpen() { return open; }

bool Visible() { return created && anim > 0.0f; }

bool HandBusy() { return busy; }

bool Near(Vec3 p, float margin) {
    if (!created || !shown || !un::Finite(p)) return false;
    Vec3 d = un::Sub(p, lastC);
    float x = un::Dot(d, un::Rotate(lastFace, Vec3{1, 0, 0}));
    float y = un::Dot(d, un::Rotate(lastFace, Vec3{0, 1, 0}));
    float z = un::Dot(d, un::Rotate(lastFace, Vec3{0, 0, 1}));
    return std::fabs(x) <= lastW * 0.5f + margin && std::fabs(y) <= lastH * 0.5f + margin && std::fabs(z) <= margin;
}

void SetOpen(bool o) { open = o; }

void Hide() {
    open = false;
    anim = 0.0f;
    faceInit = false;
    shown = false;
    if (created) {
        quad.Show(false);
        vrgfx::SetActive(cfg.target, false);
        Release();
    }
}

void Destroy() {
    if (created) Release();
    shown = false;
    quad.Destroy();
    un::Destroy(laserGo.get());
    laserGo.reset();
    laser.reset();
    parent.reset();
    texture.reset();
    created = false;
    open = false;
    anim = 0.0f;
    faceInit = false;
    laserOn = false;
    laserLook = -1;
}

}
