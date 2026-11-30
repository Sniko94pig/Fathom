#include "game/internal.h"
#include "game/tweak.h"
#include "ingame/log.h"
#include <cmath>

namespace cp {

namespace {

constexpr int kAdd = 0;
constexpr int kMul = 2;
const char* kHealthSource = "FathomInfHealth";

struct Slot {
    ModSet mods;
    bool applied = false;
    float value = 1.0f;
};

Slot health, stamina, speed, jump, dbl, stealth;
uint64_t cleanedFor = 0;
double invisCheck = 0;
double heatCheck = 0;

const char* kAirStates[] = {"jump",         "doubleJump",          "fall",         "chargeJump",    "hoverJump",
                            "dodgeAir",     "slideFall",           "unsecureFootingFall", "airThrusters", "airHover",
                            "superheroFall", "ladderJump",         "coolExitJump", "bodySlamJump"};
const char* kLandings[] = {"hardLandingHeight", "veryHardLandingHeight", "deathLanding"};

bool GodMode(bool add) {
    void* gm = GameSystem("GetGodModeSystem");
    red::Value eid = EntityIdOf(st.player);
    if (!gm || !eid.valid()) return false;
    uint64_t src = CN(kHealthSource);
    if (add) {
        void* fn = M("gameGodModeSystem", "AddGodMode", 3);
        int64_t immortal = E("gameGodModeType", "Immortal");
        return fn && red::Call(fn, gm, {red::A(eid), red::N(immortal), red::A(src)});
    }
    void* fn = M("gameGodModeSystem", "ClearGodMode", 2);
    return fn && red::Call(fn, gm, {red::A(eid), red::A(src)});
}

void Release(Slot& s) {
    s.mods.Clear();
    s.applied = false;
}

void HealthTick() {
    bool on = On("unlimited_health");
    if (st.newPlayer) {
        health.applied = false;
        health.mods.list.clear();
    }
    if (!on) {
        if (health.applied) {
            GodMode(false);
            Release(health);
            LOG("unlimited health off");
        } else if (st.playerHash && cleanedFor != st.playerHash) {
            cleanedFor = st.playerHash;
            GodMode(false);
        }
        return;
    }
    if (!health.applied) {
        bool g = GodMode(true);
        health.mods.Add(st.player, "HasSecondHeart", kMul, 0.0f);
        health.applied = true;
        cleanedFor = 0;
        LOG("unlimited health on (immortal %s)", g ? "set" : "failed");
    }
    if (!st.alive || st.flags.dead) return;
    if (PoolValue(st.player, "Health", true) < 99.9f) PoolToMax(st.player, "Health");
}

void StaminaTick() {
    bool on = On("unlimited_stamina");
    if (st.newPlayer) {
        stamina.applied = false;
        stamina.mods.list.clear();
    }
    if (!on) {
        if (stamina.applied) Release(stamina);
        return;
    }
    if (!stamina.applied) {
        stamina.mods.Add(st.player, "CanIgnoreStamina", kAdd, 1.0f);
        stamina.mods.Add(st.player, "IsSprintStaminaFree", kAdd, 1.0f);
        stamina.mods.Add(st.player, "IsDodgeStaminaFree", kAdd, 1.0f);
        stamina.applied = true;
        LOG("unlimited stamina on (%zu modifiers)", stamina.mods.list.size());
    }
    if (st.alive && PoolValue(st.player, "Stamina", true) < 99.9f) PoolToMax(st.player, "Stamina");
}

void RamTick() {
    if (!On("unlimited_ram") || !st.alive) return;
    float cur = PoolValue(st.player, "Memory", false);
    float max = PoolMax(st.player, "Memory");
    if (max > 0 && cur < max - 0.01f) PoolToMax(st.player, "Memory");
}

void RaiseFlat(const std::string& name, float factor) {
    uint64_t id = tdb::Id(name);
    float orig = 0;
    if (tdb::Changed(id)) tdb::Restore(id);
    if (!tdb::ReadFloat(id, orig)) return;
    float got = 0;
    if (!tdb::SetFloat(id, orig * factor, got)) LOG("could not raise %s", name.c_str());
}

void SpeedTick() {
    float k = Value("walk_speed");
    bool on = k > 1.001f;
    if (st.newPlayer) {
        speed.applied = false;
        speed.mods.list.clear();
    }
    if (!on) {
        if (speed.applied) {
            Release(speed);
            tdb::Restore(tdb::Id("BaseStats.MaxSpeed.max"));
            tdb::Restore(tdb::Id("BaseStats.MaxSpeedModifierHelper.max"));
            LOG("walk speed back to normal");
        }
        return;
    }
    if (speed.applied && std::fabs(speed.value - k) < 0.001f) return;
    Release(speed);
    speed.mods.Add(st.player, "MaxSpeed", kMul, k);
    speed.mods.Add(st.player, "Acceleration", kMul, k);
    float cap = 15.0f, got = 0;
    uint64_t capId = tdb::Id("BaseStats.MaxSpeed.max");
    if (tdb::Changed(capId)) tdb::Restore(capId);
    tdb::ReadFloat(capId, cap);
    bool raised = tdb::SetFloat(capId, std::max(cap * k, 50.0f), got);
    uint64_t helperId = tdb::Id("BaseStats.MaxSpeedModifierHelper.max");
    float helper = 0, got2 = 0;
    if (tdb::Changed(helperId)) tdb::Restore(helperId);
    if (tdb::ReadFloat(helperId, helper) && helper > 0) tdb::SetFloat(helperId, std::max(helper * k, 50.0f), got2);
    speed.applied = true;
    speed.value = k;
    LOG("walk speed %.2fx (speed cap %.1f -> %s %.1f)", k, cap, raised ? "raised to" : "kept, could not raise", raised ? got : cap);
}

void JumpTick() {
    float k = Value("jump_height");
    bool on = k > 1.001f;
    if (st.newPlayer) {
        jump.applied = false;
        jump.mods.list.clear();
    }
    if (!on) {
        if (jump.applied) {
            Release(jump);
            for (const char* s : kAirStates)
                for (const char* l : kLandings) tdb::Restore(tdb::Id(std::string("playerStateMachineLocomotion.") + s + "." + l));
            LOG("jump height back to normal");
        }
        return;
    }
    if (jump.applied && std::fabs(jump.value - k) < 0.001f) return;
    Release(jump);
    jump.mods.Add(st.player, "JumpHeight", kMul, k);
    jump.mods.Add(st.player, "FallDamageReduction", kAdd, 1.0f);
    for (const char* s : kAirStates)
        for (const char* l : kLandings) RaiseFlat(std::string("playerStateMachineLocomotion.") + s + "." + l, k * 1.6f);
    jump.applied = true;
    jump.value = k;
    LOG("jump height %.2fx", k);
}

void DoubleJumpTick() {
    bool on = On("infinite_double_jump");
    uint64_t countId = tdb::Id("playerStateMachineLocomotion.doubleJump.numberOfMultiJumps");
    if (st.newPlayer) {
        dbl.applied = false;
        dbl.mods.list.clear();
    }
    if (!on) {
        if (dbl.applied) {
            Release(dbl);
            tdb::Restore(countId);
            LOG("unlimited double jump off");
        }
        return;
    }
    if (!dbl.applied) {
        dbl.mods.Add(st.player, "HasDoubleJump", kAdd, 1.0f);
        dbl.mods.Add(st.player, "HasChargeJump", kMul, 0.0f);
        dbl.mods.Add(st.player, "HasAirHover", kMul, 0.0f);
        int32_t got = 0;
        bool raised = tdb::SetInt(countId, 999, got);
        if (!raised) raised = tdb::SetInt(countId, 50, got);
        dbl.applied = true;
        LOG("unlimited double jump on (air jumps %s %d)", raised ? "raised to" : "kept at", raised ? got : 1);
    }
    if (st.alive && !st.flags.scene && !st.flags.vehicle) PsmInt(st.player, "currentNumberOfJumps", 0);
}

bool CamoActive() {
    void* fn = M("gameStatusEffectSystem", "ObjectHasStatusEffectWithTag", 2);
    if (!fn) return false;
    red::Value who = red::Wrap(st.player, red::ParamType(fn, 0));
    uint64_t tag = CN("CamoActiveOnPlayer");
    red::Value r;
    if (!who.valid() || !red::Call(fn, nullptr, {red::A(who), red::A(tag)}, &r)) return false;
    return r.Get<bool>();
}

void SetInvisible(bool v) {
    void* fn = red::MethodOf(st.player, "SetInvisible", 1);
    if (fn) red::Call(fn, st.player, {red::N(v ? 1 : 0)});
}

bool IsInvisible() {
    void* fn = red::MethodOf(st.player, "IsInvisible", 0);
    if (!fn) return false;
    return red::CallV(fn, st.player, {}).Get<bool>();
}

void ClearHeat() {
    void* prevention = ScriptSystem("PreventionSystem");
    if (!prevention) return;
    void* stage = red::MethodOf(prevention, "GetHeatStage", 0);
    if (!stage) return;
    int64_t heat = red::CallV(stage, prevention, {}).Get<uint8_t>();
    int64_t zero = E("EPreventionHeatStage", "Heat_0");
    if (heat == zero || zero < 0) return;
    red::Value req = red::New("SetWantedLevel");
    if (!req.Object()) return;
    red::SetNum(req.Object(), "m_wantedLevel", zero);
    void* queue = M("ScriptGameInstance", "QueueScriptableSystemRequest", 3);
    uint64_t sysName = CN("PreventionSystem");
    if (queue && red::Call(queue, nullptr, {red::A(st.game), red::A(sysName), red::A(req)})) LOG("stealth: police heat cleared");
}

void StealthTick() {
    bool on = On("stealth");
    if (st.newPlayer) {
        stealth.applied = false;
        stealth.mods.list.clear();
    }
    if (!on) {
        if (stealth.applied) {
            Release(stealth);
            if (!CamoActive()) SetInvisible(false);
            LOG("stealth off");
        }
        return;
    }
    if (!stealth.applied) {
        stealth.mods.Add(st.player, "Visibility", kMul, 0.0001f);
        stealth.mods.Add(st.player, "CanWalkSilently", kAdd, 1.0f);
        stealth.mods.Add(st.player, "CanRunSilently", kAdd, 1.0f);
        SetInvisible(true);
        stealth.applied = true;
        invisCheck = st.time;
        heatCheck = 0;
        LOG("stealth on (%zu modifiers)", stealth.mods.list.size());
    }
    if (st.time - invisCheck > 0.25) {
        invisCheck = st.time;
        if (!IsInvisible()) SetInvisible(true);
    }
    if (st.time - heatCheck > 1.0) {
        heatCheck = st.time;
        ClearHeat();
    }
}

}

void PlayerInit() {
    for (const char* id : {"unlimited_health", "unlimited_stamina", "unlimited_ram", "walk_speed", "jump_height", "infinite_double_jump", "stealth"})
        Ready(id, true);
}

void PlayerTick() {
    if (!st.inGame || !st.player) return;
    HealthTick();
    StaminaTick();
    RamTick();
    SpeedTick();
    JumpTick();
    DoubleJumpTick();
    StealthTick();
}

void PlayerOff() {
    if (st.player) {
        if (health.applied) GodMode(false);
        if (stealth.applied && !CamoActive()) SetInvisible(false);
    }
    Release(health);
    Release(stamina);
    Release(speed);
    Release(jump);
    Release(dbl);
    Release(stealth);
}

}
