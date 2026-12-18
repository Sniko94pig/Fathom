#pragma once
#include "core/model.h"
#include "ingame/mono.h"
#include "ingame/unity.h"
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

namespace tf {

using mono::Object;
using un::Quat;
using un::Vec3;

struct Snap;

struct World {
    bool ready = false;
    bool loading = false;
    bool dead = false;
    bool inCave = false;
    bool cheatsAllowed = true;
    bool otherPlayers = false;
    core::Session session = core::Session::Solo;
    Object* player = nullptr;
    Object* transform = nullptr;
    Object* stats = nullptr;
    Object* fp = nullptr;
    Object* rb = nullptr;
    Object* inventory = nullptr;
    Object* camera = nullptr;
    Vec3 pos;
    Vec3 camPos;
    Vec3 camForward{0, 0, 1};
    Vec3 camRight{1, 0, 0};
};

struct Ctx {
    const Snap* snap = nullptr;
    const World* w = nullptr;
    bool stopping = false;
    bool menuOpen = false;
    bool typing = false;
    float dt = 0.0f;
    double now = 0.0;
    int frame = -1;

    bool on(const std::string& id) const;
    float value(const std::string& id, float fallback = 1.0f) const;
    bool guest() const { return w && w->session == core::Session::Client; }
    bool host() const { return w && w->session == core::Session::Host; }
    bool gameCheats() const { return !guest() || (w && w->cheatsAllowed); }
    bool ready() const { return w && w->ready && !stopping; }
    void Note(const std::string& text) const;
};

void Note(const std::string& text);
void TurnOff(const std::string& id);
const std::wstring& Folder();
float InputNumber(const std::string& id, float fallback);
bool SavesBackedUp(const std::string& id);
bool MenuOpen();

extern const char* const kHostOnly;
extern const char* const kHostCheatsOff;
extern const char* const kSoloOnly;

struct Scaled {
    un::Hold obj;
    float base = 0.0f, written = 0.0f;
};

inline void Unscale(Scaled& s, un::Fd& f) {
    Object* o = s.obj.get();
    if (un::Alive(o) && f.ok() && f.Get<float>(o) == s.written) f.Set<float>(o, s.base);
    s.obj.reset();
}

inline void Keep(Object* o, un::Fd& f, Scaled& s) {
    float cur = f.Get<float>(o);
    if (!s.obj.held()) {
        s.obj.set(o);
        s.base = cur;
    } else if (cur != s.written) {
        s.base = cur;
    }
}

inline void Scale(Object* o, un::Fd& f, float mult, Scaled& s) {
    if (!f.ok()) return;
    Object* held = s.obj.get();
    if (s.obj.held() && held != o) Unscale(s, f);
    if (!o || std::fabs(mult - 1.0f) < 1e-4f) {
        if (s.obj.held()) Unscale(s, f);
        return;
    }
    Keep(o, f, s);
    float want = s.base * mult;
    if (!std::isfinite(want)) return;
    if (f.Get<float>(o) != want) f.Set<float>(o, want);
    s.written = f.Get<float>(o);
}

inline void Force(Object* o, un::Fd& f, float want, bool on, Scaled& s) {
    if (!f.ok()) return;
    Object* held = s.obj.get();
    if (s.obj.held() && (held != o || !on)) Unscale(s, f);
    if (!on || !o) return;
    Keep(o, f, s);
    if (f.Get<float>(o) != want) f.Set<float>(o, want);
    s.written = f.Get<float>(o);
}

struct Flag {
    un::Hold obj;
    bool base = false, written = false;
    bool held = false;
};

inline void Unflag(Flag& s, un::Fd& f) {
    if (!s.held) return;
    if (f.ok()) {
        if (f.isStatic) {
            if (f.StaticVal<uint8_t>(0) == (uint8_t)s.written) {
                uint8_t v = s.base ? 1 : 0;
                mono::StaticSet(f.owner, f.f, &v);
            }
        } else {
            Object* o = s.obj.get();
            if (un::Alive(o) && (f.Get<uint8_t>(o) != 0) == s.written) f.Set<uint8_t>(o, s.base ? 1 : 0);
        }
    }
    s.obj.reset();
    s.held = false;
}

inline void SetFlag(Object* o, un::Fd& f, bool want, bool on, Flag& s) {
    if (!f.ok()) return;
    if (s.held && (!on || (!f.isStatic && s.obj.get() != o))) Unflag(s, f);
    if (!on || (!f.isStatic && !o)) return;
    bool cur = f.isStatic ? f.StaticVal<uint8_t>(0) != 0 : f.Get<uint8_t>(o) != 0;
    if (!s.held) {
        s.held = true;
        if (!f.isStatic) s.obj.set(o);
        s.base = cur;
    } else if (cur != s.written) {
        s.base = cur;
    }
    if (cur != want) {
        uint8_t v = want ? 1 : 0;
        if (f.isStatic) mono::StaticSet(f.owner, f.f, &v);
        else f.Set<uint8_t>(o, v);
    }
    s.written = want;
}

Object* FieldObj(Object* o, un::Fd& f);
float GetF(Object* o, un::Fd& f, float fallback = 0.0f);
void PutF(Object* o, un::Fd& f, float v);
bool KeyHeld(int unityKey);
bool KeyDown(int unityKey);

}
