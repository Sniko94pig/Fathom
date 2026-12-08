#include "ingame/cheats.h"
#include "ingame/log.h"
#include "ingame/patch.h"
#include <algorithm>
#include <cmath>
#include <string>

namespace schedule1 {

namespace {

using il2::Class;
using il2::Method;
using il2::Object;
using un::Fld;

struct Refs {
    Class *time = nullptr, *player = nullptr;
    Fld multiplier, sleeping;
    Method* setMultiplier = nullptr;
} R;

struct Avail {
    bool speed = false, freeze = false;
} A;

struct SpeedState {
    float base = 1.0f, written = 1.0f;
    bool have = false;
} speed;

struct FreezeState {
    patch::Hold obj;
    float orig = 1.0f;
    bool have = false;
} frozen;

bool warnedAlone = false;

bool Inst(const Fld& f) { return f && !f.isStatic; }

float TimeScale() { return un::CallFloat(un::E.getTimeScale, nullptr, {}, 1.0f); }

void SetTimeScale(float v) {
    if (un::E.setTimeScale) un::Call(un::E.setTimeScale, nullptr, {&v});
}

void ReleaseSpeed() {
    if (speed.have && std::fabs(TimeScale() - speed.written) < 1e-4f) SetTimeScale(speed.base);
    speed.have = false;
}

void Speed(float want) {
    if (!std::isfinite(want) || std::fabs(want - 1.0f) < 1e-3f) {
        ReleaseSpeed();
        return;
    }
    float cur = TimeScale();
    if (!(cur > 1e-4f)) return;
    if (!speed.have) {
        speed.base = cur;
        speed.have = true;
    } else if (std::fabs(cur - speed.written) > 1e-4f) {
        speed.base = cur;
    }
    float target = std::clamp(speed.base * want, 0.05f, 10.0f);
    if (std::fabs(cur - target) > 1e-4f) SetTimeScale(target);
    speed.written = target;
}

float Multiplier(Object* tm) { return un::Val<float>(tm, R.multiplier, 1.0f); }

void SetMultiplier(Object* tm, float v) {
    if (R.setMultiplier) un::Call(R.setMultiplier, tm, {&v});
}

void Unfreeze() {
    Object* tm = frozen.obj.get();
    if (frozen.have && tm && un::Alive(tm) && Multiplier(tm) == 0.0f) SetMultiplier(tm, frozen.orig > 0.0f ? frozen.orig : 1.0f);
    frozen.obj.reset();
    frozen.have = false;
}

void Freeze(bool want, Object* player) {
    if (want && player && Inst(R.sleeping) && un::Val<bool>(player, R.sleeping, false)) want = false;
    Object* tm = want ? Singleton(R.time) : nullptr;
    if (!want || !tm) {
        if (frozen.have) Unfreeze();
        return;
    }
    if (frozen.have && frozen.obj.get() != tm) Unfreeze();
    float cur = Multiplier(tm);
    if (!frozen.have) {
        frozen.obj.set(tm);
        frozen.orig = cur;
        frozen.have = true;
    } else if (cur != 0.0f) {
        frozen.orig = cur;
    }
    if (cur != 0.0f) SetMultiplier(tm, 0.0f);
}

bool Supported(const std::string& id) {
    if (id == "game_speed") return A.speed;
    if (id == "freeze_time") return A.freeze;
    return false;
}

bool Resolve(std::string& err) {
    R.time = un::C("Assembly-CSharp", "ScheduleOne.GameTime", "TimeManager");
    R.player = un::C("Assembly-CSharp", "ScheduleOne.PlayerScripts", "Player");
    R.multiplier = un::F(R.time, "<TimeSpeedMultiplier>k__BackingField");
    R.sleeping = un::F(R.player, "<IsSleeping>k__BackingField");
    R.setMultiplier = un::M(R.time, "SetTimeSpeedMultiplier", 1);
    A.speed = un::E.getTimeScale && un::E.setTimeScale;
    A.freeze = R.time && Inst(R.multiplier) && R.setMultiplier;
    if (!A.speed && !A.freeze) {
        err = "the game's clock was not found";
        return false;
    }
    return true;
}

void Tick(const Ctx& c) {
    bool live = c.inWorld && c.player && c.cheats && !c.stopping && c.session != core::Session::Client;
    float want = live && A.speed ? c.s.Value("game_speed", 1.0f) : 1.0f;
    bool changed = std::fabs(want - 1.0f) > 1e-3f;
    if (changed && !AloneNow()) {
        if (!warnedAlone) Note("Game speed only works when you play alone");
        warnedAlone = true;
        want = 1.0f;
    } else if (!changed || AloneNow()) {
        warnedAlone = false;
    }
    if (A.speed) Speed(want);
    if (A.freeze) Freeze(live && c.s.On("freeze_time"), c.player);
}

void Release(const Ctx&) {
    ReleaseSpeed();
    Unfreeze();
    warnedAlone = false;
}

}

const Group& WorldGroup() {
    static Group g{"World", &Resolve, &Supported, &Tick, nullptr, &Release, nullptr, nullptr};
    return g;
}

}
