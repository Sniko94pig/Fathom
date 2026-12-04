#include "game/internal.h"
#include "game/tweak.h"
#include "ingame/log.h"
#include <algorithm>
#include <cmath>

namespace cp {

namespace {

constexpr int kAdd = 0;
constexpr int kMul = 2;

struct Spec {
    const char* stat;
    int type;
    float value;
};

struct Slot {
    ModSet mods;
    bool applied = false;
    float value = 1.0f;
    double retry = 0;
};

Slot& health = *new Slot;
Slot& stamina = *new Slot;
Slot& speed = *new Slot;
Slot& jump = *new Slot;
Slot& dbl = *new Slot;
Slot& stealth = *new Slot;
Slot& ride = *new Slot;
uint64_t rideHash = 0;
double invisCheck = 0;
double heatCheck = 0;
double flatRetry = 0;
float speedFlat = 1.0f, jumpFlat = 1.0f;
bool dblFlat = false;
red::Value& hidden = *new red::Value;

const char* kAirStates[] = {"jump",         "doubleJump",          "fall",         "chargeJump",    "hoverJump",
                            "dodgeAir",     "slideFall",           "unsecureFootingFall", "airThrusters", "airHover",
                            "superheroFall", "ladderJump",         "coolExitJump", "bodySlamJump"};
const char* kLandings[] = {"hardLandingHeight", "veryHardLandingHeight", "deathLanding"};

bool AddAll(Slot& s, std::initializer_list<Spec> specs) {
    for (const Spec& m : specs)
        if (!s.mods.Add(st.player, m.stat, m.type, m.value)) {
            s.mods.Clear();
            s.retry = st.time + 1.0;
            return false;
        }
    return true;
}

void Release(Slot& s) {
    s.mods.Clear();
    s.applied = false;
    s.retry = 0;
}

bool Due(const Slot& s) { return st.time >= s.retry; }

bool RaiseFlat(uint64_t id, float factor, float floor) {
    if (tdb::Changed(id)) tdb::Restore(id);
    float orig = 0, got = 0;
    if (!tdb::ReadFloat(id, orig)) return false;
    return tdb::SetFloat(id, std::max(orig * factor, floor), got);
}

bool SpeedFlats(float k) {
    uint64_t cap = tdb::Id("BaseStats.MaxSpeed.max"), helper = tdb::Id("BaseStats.MaxSpeedModifierHelper.max");
    if (k <= 1.001f) {
        tdb::Restore(cap);
        tdb::Restore(helper);
        return true;
    }
    bool ok = RaiseFlat(cap, k, 50.0f);
    float h = 0;
    if (tdb::ReadFloat(helper, h) && h > 0) RaiseFlat(helper, k, 50.0f);
    LOG("speed cap %s for %.2fx", ok ? "raised" : "could not be raised", k);
    return ok;
}

bool JumpFlats(float k) {
    bool ok = true;
    for (const char* s : kAirStates)
        for (const char* l : kLandings) {
            uint64_t id = tdb::Id(std::string("playerStateMachineLocomotion.") + s + "." + l);
            if (k <= 1.001f) tdb::Restore(id);
            else if (!RaiseFlat(id, k * 1.6f, 0.0f)) ok = false;
        }
    return ok;
}

bool DoubleFlat(bool on) {
    uint64_t id = tdb::Id("playerStateMachineLocomotion.doubleJump.numberOfMultiJumps");
    if (!on) {
        tdb::Restore(id);
        return true;
    }
    int32_t got = 0;
    bool ok = tdb::SetInt(id, 999, got) || tdb::SetInt(id, 50, got);
    LOG("air jumps %s %d", ok ? "raised to" : "kept at", ok ? got : 1);
    return ok;
}

void FlatsTick() {
    if (!tdb::Ready() || st.time < flatRetry) return;
    bool failed = false;
    float ks = Value("walk_speed") > 1.001f ? Value("walk_speed") : 1.0f;
    if (std::fabs(ks - speedFlat) > 0.001f) {
        if (SpeedFlats(ks)) speedFlat = ks;
        else failed = true;
    }
    float kj = Value("jump_height") > 1.001f ? Value("jump_height") : 1.0f;
    if (On("infinite_double_jump")) kj = std::max(kj, 20.0f);
    if (std::fabs(kj - jumpFlat) > 0.001f) {
        bool ok = JumpFlats(kj);
        jumpFlat = kj;
        if (!ok) LOG("some landing heights could not be raised");
    }
    bool d = On("infinite_double_jump");
    if (d != dblFlat) {
        if (DoubleFlat(d)) dblFlat = d;
        else failed = true;
    }
    if (failed) flatRetry = st.time + 2.0;
}

bool CamoActive(void* who) {
    void* fn = M("gameStatusEffectSystem", "ObjectHasStatusEffectWithTag", 2);
    if (!fn || !who) return false;
    red::Value w = red::Wrap(who, red::ParamType(fn, 0));
    uint64_t tag = CN("CamoActiveOnPlayer");
    red::Value r;
    if (!w.valid() || !red::Call(fn, nullptr, {red::A(w), red::A(tag)}, &r)) return false;
    return r.Get<bool>();
}

void SetInvisible(void* who, bool v) {
    void* fn = who ? red::MethodOf(who, "SetInvisible", 1) : nullptr;
    if (fn) red::Call(fn, who, {red::N(v ? 1 : 0)});
}

bool IsInvisible(void* who) {
    void* fn = who ? red::MethodOf(who, "IsInvisible", 0) : nullptr;
    if (!fn) return false;
    return red::CallV(fn, who, {}).Get<bool>();
}

void Hide() {
    SetInvisible(st.player, true);
    if (hidden.Object() != st.player) hidden = red::Weak(st.player);
}

void Reveal() {
    void* who = hidden.Alive() ? hidden.Object() : nullptr;
    if (who && !CamoActive(who)) SetInvisible(who, false);
    hidden.Reset();
}

void HealthTick() {
    if (!On("unlimited_health")) {
        if (health.applied) {
            Release(health);
            LOG("unlimited health off");
        }
        return;
    }
    if (!health.applied && Due(health)) {
        health.applied = AddAll(health, {{"IsInvulnerable", kAdd, 1.0f}});
        if (health.applied) LOG("unlimited health on");
    }
    if (!st.alive || st.flags.dead) return;
    if (PoolValue(st.player, "Health", true) < 99.9f) PoolToMax(st.player, "Health");
}

void RideTick() {
    void* vehicle = nullptr;
    red::Value keep;
    if (On("unlimited_health") && st.flags.vehicle && st.alive) {
        void* fn = G("GetMountedVehicle", 1);
        red::Value who = fn ? red::Wrap(st.player, red::ParamType(fn, 0)) : red::Value();
        if (who.valid()) keep = red::CallV(fn, nullptr, {red::A(who)});
        vehicle = keep.Alive() ? keep.Object() : nullptr;
    }
    uint64_t hash = vehicle ? EntityHash(vehicle) : 0;
    if (hash && hash == rideHash && ride.applied) return;
    if (ride.applied || !ride.mods.Empty()) {
        Release(ride);
        rideHash = 0;
        LOG("car protection off");
    }
    if (!vehicle || !Due(ride)) return;
    if (ride.mods.Add(vehicle, "IsInvulnerable", kAdd, 1.0f)) {
        ride.applied = true;
        rideHash = hash;
        LOG("car protection on while V is inside");
    } else {
        ride.retry = st.time + 1.0;
    }
}

void StaminaTick() {
    if (!On("unlimited_stamina")) {
        if (stamina.applied) {
            Release(stamina);
            LOG("unlimited stamina off");
        }
        return;
    }
    if (!stamina.applied && Due(stamina)) {
        stamina.applied =
            AddAll(stamina, {{"CanIgnoreStamina", kAdd, 1.0f}, {"IsSprintStaminaFree", kAdd, 1.0f}, {"IsDodgeStaminaFree", kAdd, 1.0f}});
        if (stamina.applied) LOG("unlimited stamina on");
    }
    if (st.alive && PoolValue(st.player, "Stamina", true) < 99.9f) PoolToMax(st.player, "Stamina");
}

void RamTick() {
    if (!On("unlimited_ram") || !st.alive) return;
    float cur = PoolValue(st.player, "Memory", false);
    float max = PoolMax(st.player, "Memory");
    if (max > 0 && cur < max - 0.01f) PoolToMax(st.player, "Memory");
}

void SpeedTick() {
    float k = Value("walk_speed");
    if (k <= 1.001f) {
        if (speed.applied) {
            Release(speed);
            LOG("walk speed back to normal");
        }
        return;
    }
    if (speed.applied && std::fabs(speed.value - k) < 0.001f) return;
    if (!Due(speed)) return;
    Release(speed);
    speed.applied = AddAll(speed, {{"MaxSpeed", kMul, k}, {"Acceleration", kMul, k}});
    speed.value = k;
    if (speed.applied) LOG("walk speed %.2fx", k);
}

void JumpTick() {
    float k = Value("jump_height");
    if (k <= 1.001f) {
        if (jump.applied) {
            Release(jump);
            LOG("jump height back to normal");
        }
        return;
    }
    if (jump.applied && std::fabs(jump.value - k) < 0.001f) return;
    if (!Due(jump)) return;
    Release(jump);
    jump.applied = AddAll(jump, {{"JumpHeight", kMul, k}, {"FallDamageReduction", kAdd, 1.0f}});
    jump.value = k;
    if (jump.applied) LOG("jump height %.2fx", k);
}

void DoubleJumpTick() {
    if (!On("infinite_double_jump")) {
        if (dbl.applied) {
            Release(dbl);
            LOG("unlimited double jump off");
        }
        return;
    }
    if (!dbl.applied && Due(dbl)) {
        dbl.applied = AddAll(dbl, {{"HasDoubleJump", kAdd, 1.0f}, {"HasChargeJump", kMul, 0.0f}, {"HasAirHover", kMul, 0.0f}});
        if (dbl.applied) LOG("unlimited double jump on");
    }
    if (st.alive && !st.flags.scene && !st.flags.vehicle) PsmInt(st.player, "currentNumberOfJumps", 0);
}

bool ClearHeat() {
    void* prevention = ScriptSystem("PreventionSystem");
    if (!prevention) return false;
    void* stage = red::MethodOf(prevention, "GetHeatStage", 0);
    if (!stage) return false;
    int64_t heat = red::CallV(stage, prevention, {}).Get<uint8_t>();
    int64_t zero = E("EPreventionHeatStage", "Heat_0");
    if (heat == zero || zero < 0) return false;
    red::Value req = red::New("SetWantedLevel");
    if (!req.Object()) return false;
    red::SetNum(req.Object(), "m_wantedLevel", zero);
    void* queue = M("ScriptGameInstance", "QueueScriptableSystemRequest", 3);
    uint64_t sysName = CN("PreventionSystem");
    if (!queue || !red::Call(queue, nullptr, {red::A(st.game), red::A(sysName), red::A(req)})) return false;
    LOG("stealth: police heat cleared");
    return true;
}

void StealthTick() {
    if (!On("stealth")) {
        if (stealth.applied || hidden.valid()) {
            Release(stealth);
            Reveal();
            LOG("stealth off");
        }
        return;
    }
    if (!stealth.applied && Due(stealth)) {
        stealth.applied =
            AddAll(stealth, {{"Visibility", kMul, 0.0001f}, {"CanWalkSilently", kAdd, 1.0f}, {"CanRunSilently", kAdd, 1.0f}});
        if (stealth.applied) LOG("stealth on");
    }
    if (st.time - invisCheck > 0.25) {
        invisCheck = st.time;
        if (!hidden.valid() || !IsInvisible(st.player)) Hide();
    }
    if (st.time - heatCheck > 1.0) {
        heatCheck = st.time;
        if (ClearHeat()) heatCheck = st.time + 4.0;
    }
}

}

void PlayerInit() {
    for (const char* id : {"unlimited_health", "unlimited_stamina", "unlimited_ram", "walk_speed", "jump_height", "infinite_double_jump", "stealth"})
        Ready(id, true);
}

void PlayerTick() {
    FlatsTick();
    if (!st.inGame || !st.player) return;
    if (st.newPlayer) {
        for (Slot* s : {&health, &stamina, &speed, &jump, &dbl, &stealth, &ride}) Release(*s);
        rideHash = 0;
        Reveal();
    }
    HealthTick();
    RideTick();
    StaminaTick();
    RamTick();
    SpeedTick();
    JumpTick();
    DoubleJumpTick();
    StealthTick();
}

void PlayerOff() {
    for (Slot* s : {&health, &stamina, &speed, &jump, &dbl, &stealth, &ride}) Release(*s);
    rideHash = 0;
    Reveal();
    SpeedFlats(1.0f);
    JumpFlats(1.0f);
    DoubleFlat(false);
    speedFlat = 1.0f;
    jumpFlat = 1.0f;
    dblFlat = false;
}

}
