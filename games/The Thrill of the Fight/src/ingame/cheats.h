#pragma once
#include "ingame/mono.h"
#include "ingame/unity.h"
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

namespace tt {

using mono::Object;
using un::Quat;
using un::Vec3;

struct Snap;
struct World;

struct Ctx {
    const Snap* snap = nullptr;
    const World* w = nullptr;
    bool stopping = false;
    bool handBusy = false;
    float dt = 0.0f;
    double now = 0.0;
    int frame = -1;

    bool on(const std::string& id) const;
    float value(const std::string& id, float fallback = 1.0f) const;
    void Note(const std::string& text) const;
};

void Note(const std::string& text);
const std::wstring& Folder();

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

struct Settle {
    un::Hold obj;
    int first = -1;
    bool Ready(Object* o, int frame, int wait = 30) {
        if (!o) {
            Reset();
            return false;
        }
        if (obj.get() != o) {
            obj.set(o);
            first = frame;
        }
        return frame < first || frame - first >= wait;
    }
    void Reset() {
        obj.reset();
        first = -1;
    }
};

inline void Force(Object* o, un::Fd& f, float want, bool on, Scaled& s) {
    if (!f.ok()) return;
    Object* held = s.obj.get();
    if (s.obj.held() && (held != o || !on)) Unscale(s, f);
    if (!on || !o) return;
    Keep(o, f, s);
    if (f.Get<float>(o) != want) f.Set<float>(o, want);
    s.written = f.Get<float>(o);
}

}
