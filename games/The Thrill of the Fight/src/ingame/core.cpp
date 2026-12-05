#include "ingame/groups.h"
#include "ingame/totf.h"
#include <algorithm>
#include <cmath>

namespace ttcore {

namespace {

using tt::Ctx;
using tt::Hand;
using tt::World;
using un::Fd;
using un::Fn;
using un::Vec3;

struct Request {
    bool want = false;
    Vec3 target;
    int priority = 0;
    bool noHit = false;
};

struct GloveState {
    Vec3 off;
    bool active = false;
    bool noHit = false;
};

Fd fistCooldown("TotF.PlayerFist", "collisionCooldownCounter");
Fd drift("TotF.PlayerController", "<driftProtection>k__BackingField");
Fn prefsGetInt("UnityEngine.PlayerPrefs", "GetInt", 2);
Fn analyticsGet("UnityEngine.Analytics.Analytics", "get_enabled", 0);
Fn analyticsSet("UnityEngine.Analytics.Analytics", "set_enabled", 1);

Fd calFloats[] = {
    {"TotF.PlayerController", "maximumRecordedForceForCalibration"},
    {"TotF.PlayerController", "calibrationForce"},
    {"TotF.PlayerController", "maximumRecordedHookForceForCalibration"},
    {"TotF.PlayerController", "calibrationHookForce"},
    {"TotF.PlayerController", "temporaryCalibrationForce"},
    {"TotF.PlayerController", "temporaryCalibrationHookForce"},
    {"TotF.PlayerController", "maximumRecordedTemporaryForce"},
    {"TotF.PlayerController", "maximumRecordedTemporaryHookForce"},
    {"TotF.PlayerController", "<effectiveMassModifier>k__BackingField"},
    {"TotF.PlayerController", "<effectiveHookMassModifier>k__BackingField"},
};
Fd calInts[] = {
    {"TotF.PlayerController", "punchCountThisRound"},
    {"TotF.PlayerController", "hookCountThisRound"},
    {"TotF.PlayerController", "calibrationPunchCount"},
    {"TotF.PlayerController", "temporaryPunchCount"},
    {"TotF.PlayerController", "calibrationHookCount"},
    {"TotF.PlayerController", "temporaryHookCount"},
};
const int kFloats = sizeof(calFloats) / sizeof(calFloats[0]);
const int kInts = sizeof(calInts) / sizeof(calInts[0]);
const int kHighFloats = 4;
const int kZeroFloats = 6;
const int kRoundFloats = 8;
const int kZeroInts = 2;
const int kMass = 8;
const int kHookMass = 9;
const float kMaxForce = 3600.0f;

Request requests[2];
GloveState gloves[2];
double busyUntil = 0.0;
bool calibrationOk = false;
un::Hold guarded;
float savedFloats[kFloats] = {};
un::Hold driftOwner;
int driftSaved = 0;
bool analyticsKnown = false;
bool analyticsWas = true;
int analyticsCheck = 0;

bool Changed(float v) { return std::fabs(v - 1.0f) > 1e-3f; }

bool WantGuard(const Ctx& c) {
    if (Changed(c.value("arm_extender", 1.0f)) || c.on("hit_spam") || Changed(c.value("game_speed", 1.0f)) || Changed(c.value("height", 1.0f)))
        return true;
    for (const GloveState& g : gloves)
        if (g.active) return true;
    return false;
}

void Targets(mono::Object* p, int massIndex, int maxIndex, int forceIndex) {
    float mass = calFloats[massIndex].Get<float>(p);
    bool changed = mass != savedFloats[massIndex] && std::isfinite(mass) && mass > 0.0f;
    float force = changed ? kMaxForce / mass : savedFloats[forceIndex];
    calFloats[forceIndex].Set<float>(p, force);
    calFloats[maxIndex].Set<float>(p, changed ? force : savedFloats[maxIndex]);
    if (changed) LOG("punch force was changed in the game's settings, its calibration follows the new value");
}

void Unguard() {
    mono::Object* p = guarded.get();
    if (un::Alive(p)) {
        Targets(p, kMass, 0, 1);
        Targets(p, kHookMass, 2, 3);
        for (int i = kHighFloats; i < kRoundFloats; ++i) calFloats[i].Set<float>(p, 0.0f);
        for (int i = 0; i < kInts; ++i) calInts[i].Set<int>(p, 0);
        LOG("punch calibration given back, this round's calibration starts fresh");
    }
    guarded.reset();
}

void Guard(const Ctx& c) {
    mono::Object* p = c.w->player;
    bool want = calibrationOk && p && !c.stopping && WantGuard(c);
    if (guarded.held() && (!want || guarded.get() != p)) Unguard();
    if (!want) return;
    if (!guarded.held()) {
        for (int i = 0; i < kFloats; ++i) savedFloats[i] = calFloats[i].Get<float>(p);
        guarded.set(p);
        LOG("punch calibration paused while a module changes how punches land");
    }
    for (int i = 0; i < kHighFloats; ++i)
        if (calFloats[i].Get<float>(p) != 1e9f) calFloats[i].Set<float>(p, 1e9f);
    for (int i = kHighFloats; i < kZeroFloats; ++i)
        if (calFloats[i].Get<float>(p) != 0.0f) calFloats[i].Set<float>(p, 0.0f);
    for (int i = 0; i < kZeroInts; ++i)
        if (calInts[i].Get<int>(p) != 0) calInts[i].Set<int>(p, 0);
}

void Analytics(const Ctx& c) {
    if (c.stopping || !analyticsGet.ok() || !analyticsSet.ok()) return;
    if (analyticsKnown && ++analyticsCheck < 300) return;
    analyticsCheck = 0;
    bool on = analyticsGet.Bool(nullptr, {}, false);
    if (!analyticsKnown) {
        analyticsKnown = true;
        analyticsWas = on;
        LOG("game analytics %s, kept off while the menu is loaded", on ? "was on" : "was already off");
    }
    if (on) {
        bool off = false;
        analyticsSet.Call(nullptr, {&off});
    }
}

void AnalyticsBack() {
    if (!analyticsKnown) return;
    analyticsKnown = false;
    if (!analyticsWas || !analyticsSet.ok()) return;
    bool on = true;
    analyticsSet.Call(nullptr, {&on});
    LOG("game analytics switched back on");
}

void KeepCooldown(mono::Object* fist, float atLeast) {
    if (!un::Alive(fist) || !fistCooldown.ok()) return;
    if (fistCooldown.Get<float>(fist) < atLeast) fistCooldown.Set<float>(fist, atLeast);
}

int DriftSetting() {
    mono::Object* key = prefsGetInt.ok() ? un::Str("DriftProtection") : nullptr;
    if (!key) return driftSaved;
    int def = driftSaved;
    int v = prefsGetInt.Val<int>(nullptr, {key, &def}, -1);
    return v >= 0 ? v : driftSaved;
}

void DriftBack() {
    mono::Object* p = driftOwner.get();
    if (un::Alive(p) && drift.Get<int>(p) == 0) {
        int want = DriftSetting();
        if (want != 0) drift.Set<int>(p, want);
    }
    driftOwner.reset();
}

void Drift(const Ctx& c) {
    mono::Object* p = c.w->player;
    bool want = drift.ok() && p && (gloves[0].active || gloves[1].active);
    if (driftOwner.held() && (!want || driftOwner.get() != p)) DriftBack();
    if (!want) return;
    int cur = drift.Get<int>(p);
    if (!driftOwner.held()) {
        driftOwner.set(p);
        driftSaved = cur;
    }
    if (cur != 0) {
        driftSaved = cur;
        drift.Set<int>(p, 0);
    }
}

void ReleaseGloves() {
    for (int i = 0; i < 2; ++i) {
        tt::GloveRestore(i);
        gloves[i] = GloveState{};
        requests[i] = Request{};
    }
}

void TickGloves(const Ctx& c) {
    const World& w = *c.w;
    if (c.handBusy) busyUntil = c.now + 0.35;
    bool rightBusy = c.now < busyUntil;
    for (int i = 0; i < 2; ++i) {
        const Hand& h = i == 0 ? w.left : w.right;
        Request r = requests[i];
        requests[i] = Request{};
        GloveState& g = gloves[i];
        bool busy = i == 1 && rightBusy;
        if (!w.ready || !h.fist || !h.target || !h.ctrl) {
            if (g.active) tt::GloveRestore(i);
            g = GloveState{};
            continue;
        }
        Vec3 base = tt::GloveBase(h, i);
        Vec3 want{};
        bool wanted = r.want && !busy && un::Finite(r.target) && un::Finite(base);
        if (wanted) {
            want = un::Sub(r.target, base);
            float cap = 2.6f * w.scale;
            float len = un::Len(want);
            if (len > cap) want = un::Mul(want, cap / len);
        }
        float k = 1.0f - std::exp(-14.0f * std::max(c.dt, 0.0f));
        g.off = un::Lerp(g.off, want, k);
        if (wanted) g.noHit = r.noHit || (g.noHit && un::Len(un::Sub(g.off, want)) > 0.04f * w.scale);
        if (!wanted && un::Len(g.off) < 0.004f) {
            if (g.active) tt::GloveRestore(i);
            g = GloveState{};
        } else {
            tt::GloveSet(i, h.target, h.ctrl, g.off);
            g.active = true;
            if (!wanted && un::Len(g.off) < 0.04f) g.noHit = false;
        }
        if (g.noHit || busy) KeepCooldown(h.fist, busy ? 0.2f : 0.15f);
    }
}

}

bool Resolve() {
    calibrationOk = true;
    for (Fd& f : calFloats) calibrationOk = f.ok() && calibrationOk;
    for (Fd& f : calInts) calibrationOk = f.ok() && calibrationOk;
    if (!calibrationOk) LOG("punch calibration fields not found, modules that change punches cannot pause it");
    fistCooldown.ok();
    if (!drift.ok()) LOG("drift protection field not found, moved gloves may be pulled back when it is on");
    return true;
}

bool Supported(const std::string& id) {
    (void)id;
    return false;
}

void Glove(int hand, Vec3 target, int priority, bool noHit) {
    if (hand < 0 || hand > 1) return;
    Request& r = requests[hand];
    if (r.want && r.priority > priority) return;
    r.want = true;
    r.target = target;
    r.priority = priority;
    r.noHit = noHit;
}

void Tick(const Ctx& c) {
    if (c.stopping) return;
    TickGloves(c);
    Drift(c);
    Guard(c);
    Analytics(c);
}

void Release(const Ctx& c) {
    ReleaseGloves();
    DriftBack();
    busyUntil = 0.0;
    Unguard();
    if (c.stopping) AnalyticsBack();
}

void Action(const std::string& id, const std::vector<std::string>& in, const Ctx& c) {
    (void)id;
    (void)in;
    (void)c;
}

std::string Result(const std::string& id, const std::vector<std::string>& in) {
    (void)id;
    (void)in;
    return {};
}

}
