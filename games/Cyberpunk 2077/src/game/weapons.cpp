#include "game/hooks.h"
#include "game/internal.h"
#include "game/native.h"
#include "ingame/log.h"
#include <algorithm>
#include <atomic>
#include <cmath>

namespace cp {

namespace {

constexpr int kMul = 2;

const char* kFireStats[] = {"CycleTime", "CycleTime_Burst", "CycleTime_BurstSecondary", "CycleTime_BurstMaxCharge", "ChargeTime", "PreFireTime"};
const char* kRecoilStats[] = {"RecoilKickMin",    "RecoilKickMax",           "RecoilKickMinADS",          "RecoilKickMaxADS", "RecoilMaxLength",
                              "RecoilMaxLengthADS", "RecoilDriftRandomRangeMin", "RecoilDriftRandomRangeMax", "RecoilAnimation"};
const char* kSpreadStats[] = {"SpreadDefaultX",        "SpreadDefaultY",          "SpreadMinX",             "SpreadMinY",
                             "SpreadMaxX",            "SpreadMaxY",              "SpreadChangePerShot",    "SpreadAdsDefaultX",
                             "SpreadAdsDefaultY",     "SpreadAdsMinX",           "SpreadAdsMinY",          "SpreadAdsMaxX",
                             "SpreadAdsMaxY",         "SpreadAdsChangePerShot",  "SpreadFastSpeedMin",     "SpreadFastSpeedMax",
                             "SpreadFastSpeedMinAdd", "SpreadFastSpeedMaxAdd",   "SpreadAdsFastSpeedMin",  "SpreadAdsFastSpeedMax",
                             "SpreadAdsFastSpeedMinAdd", "SpreadAdsFastSpeedMaxAdd", "SpreadAnimation",     "SmartGunSpreadMultiplier"};
const char* kChargePools[] = {"HealingItemsCharges", "GrenadesCharges", "ProjectileLauncherCharges", "OpticalCamoCharges"};

struct Hand {
    uint64_t hash = 0;
    void* obj = nullptr;
    ModSet fire, recoil, spread;
    bool ranged = false;
    float fireK = 1.0f;
    uint32_t sentCount = 0;
    double sentAt = 0;
};

Hand hands[2];
red::Value held[2];
bool ammoFlagOurs = false;
double hotkeyAt = 0;

std::atomic<void*> gPlayer{nullptr};
std::atomic<bool> gItems{false}, gDamage{false}, gKill{false};
std::atomic<float> gDamageK{1.0f};

native::Hook removeHook{"RemoveItem"};
native::Hook damageHook{"ProcessSyncStageCallbacks"};

void* Held(int i) {
    void* ts = GameSystem("GetTransactionSystem");
    void* fn = M("gameTransactionSystem", "GetItemInSlot", 2);
    held[i].Reset();
    if (!ts || !fn) return nullptr;
    red::Value who = red::Wrap(st.player, red::ParamType(fn, 0));
    uint64_t slot = red::Tweak(i == 0 ? "AttachmentSlots.WeaponRight" : "AttachmentSlots.WeaponLeft");
    if (!who.valid() || !red::Call(fn, ts, {red::A(who), red::A(slot)}, &held[i])) return nullptr;
    void* o = held[i].Object();
    if (!o || !red::Is(o, "gameweaponObject")) return nullptr;
    return o;
}

bool IsRanged(void* w) {
    void* fn = red::MethodOf(w, "IsRanged", 0);
    return fn && red::CallV(fn, w, {}).Get<bool>();
}

void ApplySet(void* w, ModSet& set, bool want, const char* const* stats, size_t n, float value) {
    if (!want) {
        set.Clear();
        return;
    }
    if (!set.Empty()) return;
    for (size_t i = 0; i < n; ++i) set.Add(w, stats[i], kMul, value);
}

red::Value WeaponArg(void* fn, int index, void* w) { return red::Wrap(w, red::ParamType(fn, index)); }

uint32_t StaticU32(const char* name, void* w) {
    void* fn = M("gameweaponObject", name, 1);
    if (!fn) return 0;
    red::Value a = WeaponArg(fn, 0, w);
    if (!a.valid()) return 0;
    return red::CallV(fn, nullptr, {red::A(a)}).Get<uint32_t>();
}

red::Value AmmoType(void* w) {
    void* fn = MO("gameweaponObject", "GetAmmoType", {"WeaponObject"});
    if (!fn) return red::Value();
    red::Value a = WeaponArg(fn, 0, w);
    if (!a.valid()) return red::Value();
    return red::CallV(fn, nullptr, {red::A(a)});
}

bool Discardable(void* w) {
    void* fn = MO("gameweaponObject", "IsDiscardable", {"WeaponObject"});
    if (!fn) return false;
    red::Value a = WeaponArg(fn, 0, w);
    return a.valid() && red::CallV(fn, nullptr, {red::A(a)}).Get<bool>();
}

void NoReload(Hand& h, void* w) {
    if (Discardable(w)) return;
    void* pending = M("gameweaponObject", "HasPendingReload", 0);
    if (pending && red::CallV(pending, w, {}).Get<bool>()) return;
    uint32_t mag = StaticU32("GetMagazineAmmoCount", w);
    uint32_t cap = StaticU32("GetMagazineCapacity", w);
    void* totalFn = M("gameweaponObject", "GetTotalAmmoCount", 0);
    int32_t total = totalFn ? red::CallV(totalFn, w, {}).Get<int32_t>() : 0;
    if (cap == 0 || mag >= cap || total <= (int32_t)mag) return;
    uint32_t want = std::min<uint32_t>(cap, (uint32_t)total);
    if (h.sentCount == want && st.time - h.sentAt < 0.4) return;
    red::Value ammo = AmmoType(w);
    red::Value evt = red::New("SetAmmoCountEvent");
    void* o = evt.Object();
    void* slot = o ? red::Field(o, "ammoTypeID") : nullptr;
    if (!slot || !ammo.valid()) return;
    std::memcpy(slot, ammo.data(), ammo.size());
    red::SetNum(o, "count", want);
    if (QueueEvent(w, evt)) {
        h.sentCount = want;
        h.sentAt = st.time;
    }
}

void AmmoFlag(bool on) {
    void* inv = GameSystem("GetInventoryManager");
    int64_t flag = E("gameEEquipmentManagerState", "InfiniteAmmo");
    if (!inv || flag < 0) return;
    void* has = M("gameInventoryManager", "HasEquipmentStateFlag", 1);
    bool set = has && red::CallV(has, inv, {red::N(flag)}).Get<bool>();
    if (on && !set) {
        void* add = M("gameInventoryManager", "AddEquipmentStateFlag", 1);
        if (add && red::Call(add, inv, {red::N(flag)})) {
            if (!ammoFlagOurs) LOG("unlimited ammo flag set");
            ammoFlagOurs = true;
        }
    } else if (!on && set && ammoFlagOurs) {
        void* fx = M("gameStatusEffectSystem", "ObjectHasStatusEffectWithTag", 2);
        bool gameOwns = false;
        if (fx) {
            red::Value who = red::Wrap(st.player, red::ParamType(fx, 0));
            uint64_t tag = CN("InfiniteAmmo");
            gameOwns = who.valid() && red::CallV(fx, nullptr, {red::A(who), red::A(tag)}).Get<bool>();
        }
        if (!gameOwns) {
            void* rem = M("gameInventoryManager", "RemoveEquipmentStateFlag", 1);
            if (rem) red::Call(rem, inv, {red::N(flag)});
        }
        ammoFlagOurs = false;
        LOG("unlimited ammo flag cleared");
    }
}

void TopUpAmmo(void* w) {
    if (Discardable(w)) return;
    void* ts = GameSystem("GetTransactionSystem");
    void* qtyFn = M("gameTransactionSystem", "GetItemQuantity", 2);
    void* give = M("gameTransactionSystem", "GiveItem", 4);
    if (!ts || !qtyFn || !give) return;
    red::Value ammo = AmmoType(w);
    if (!ammo.valid()) return;
    red::Value who = red::Wrap(st.player, red::ParamType(qtyFn, 0));
    int32_t qty = red::CallV(qtyFn, ts, {red::A(who), red::A(ammo)}).Get<int32_t>();
    uint32_t cap = std::max<uint32_t>(StaticU32("GetMagazineCapacity", w), 10);
    int32_t want = (int32_t)cap * 3;
    if (qty >= (int32_t)cap) return;
    red::Value who2 = red::Wrap(st.player, red::ParamType(give, 0));
    if (red::Call(give, ts, {red::A(who2), red::A(ammo), red::N(want - qty), red::Null()})) LOG("ammo topped up from %d to %d", qty, want);
}

void Charges() {
    bool changed = false;
    for (const char* pool : kChargePools)
        if (PoolValue(st.player, pool, true) < 99.9f) changed |= PoolToMax(st.player, pool);
    if (changed && st.time - hotkeyAt > 0.5) {
        hotkeyAt = st.time;
        void* fn = M("ConsumablesChargesHelper", "HotkeyRefresh", 1);
        if (fn) red::Call(fn, nullptr, {red::A(st.game)});
    }
}

bool PlayerObject(void* o) { return o && o == gPlayer.load(); }

void HkRemoveItem(void* ctx, void* frame, void* result, void* rtype) {
    hooks::Scope scope;
    if (!gItems.load()) {
        removeHook.original(ctx, frame, result, rtype);
        return;
    }
    native::Snapshot snap = native::Save(frame);
    std::vector<red::Value> args;
    bool skip = false;
    if (native::Read(removeHook.func, frame, args) && args.size() == 3 && PlayerObject(args[0].Object())) {
        void* typeFn = M("RPGManager", "GetItemType", 1);
        if (typeFn) {
            int64_t t = red::CallV(typeFn, nullptr, {red::A(args[1])}).Get<uint8_t>();
            for (const char* name : {"Con_Edible", "Con_Inhaler", "Con_Injector", "Con_LongLasting"})
                if (t == E("gamedataItemType", name)) skip = true;
        }
    }
    if (skip) {
        native::SkipEnd(frame);
        if (result) *(bool*)result = true;
        return;
    }
    native::Load(frame, snap);
    removeHook.original(ctx, frame, result, rtype);
}

void Multiply(void* computed, float k) {
    void* get = M("gameAttackComputed", "GetAttackValues", 0);
    void* set = M("gameAttackComputed", "SetAttackValues", 1);
    if (!get || !set) return;
    red::Value vals = red::CallV(get, computed, {});
    if (!vals.valid()) return;
    struct Arr {
        float* entries;
        uint32_t cap;
        uint32_t size;
    }* a = (Arr*)vals.data();
    if (!a->entries || a->size > 64) return;
    for (uint32_t i = 0; i < a->size; ++i) a->entries[i] *= k;
    red::Call(set, computed, {red::A(vals)});
}

bool KillAllowed(void* target) {
    if (!target || PlayerObject(target) || !red::Is(target, "ScriptedPuppet")) return false;
    void* dead = red::MethodOf(target, "IsDead", 0);
    if (dead && red::CallV(dead, target, {}).Get<bool>()) return false;
    for (void* check : {M("gameObject", "IsFriendlyTowardsPlayer", 1), M("ScriptedPuppet", "IsPlayerCompanion", 1)}) {
        if (!check) continue;
        red::Value t = red::Wrap(target, red::ParamType(check, 0));
        if (t.valid() && red::CallV(check, nullptr, {red::A(t)}).Get<bool>()) return false;
    }
    void* gm = red::System("gameGodModeSystem");
    void* hasGm = M("gameGodModeSystem", "HasGodMode", 2);
    if (gm && hasGm) {
        red::Value eid = EntityIdOf(target);
        for (const char* type : {"Immortal", "Invulnerable"})
            if (red::CallV(hasGm, gm, {red::A(eid), red::N(E("gameGodModeType", type))}).Get<bool>()) return false;
    }
    return true;
}

void HkDamage(void* ctx, void* frame, void* result, void* rtype) {
    hooks::Scope scope;
    bool dmg = gDamage.load(), kill = gKill.load();
    if (!dmg && !kill) {
        damageHook.original(ctx, frame, result, rtype);
        return;
    }
    native::Snapshot snap = native::Save(frame);
    std::vector<red::Value> args;
    bool ok = native::Read(damageHook.func, frame, args) && args.size() == 3;
    native::Load(frame, snap);
    if (ok) {
        int64_t stage = args[0].Get<uint8_t>();
        int64_t type = args[2].Get<uint8_t>();
        void* hit = args[1].Object();
        void* attack = hit ? *(void**)red::Field(hit, "attackData") : nullptr;
        void* target = nullptr;
        if (hit) {
            void* t = red::Field(hit, "target");
            target = t ? *(void**)t : nullptr;
        }
        void* inst = nullptr;
        if (attack) {
            void* fn = red::MethodOf(attack, "GetInstigator", 0);
            red::Value v = fn ? red::CallV(fn, attack, {}) : red::Value();
            inst = v.Object();
        }
        bool mine = PlayerObject(inst) && target && !PlayerObject(target);
        int64_t process = E("gameDamagePipelineStage", "Process"), pre = E("gameDamagePipelineStage", "PreProcess");
        int64_t damageType = E("DMGPipelineType", "Damage"), projected = E("DMGPipelineType", "ProjectedDamage");
        if (mine && dmg && stage == process && (type == damageType || type == projected)) {
            void* c = red::Field(hit, "attackComputed");
            if (c && *(void**)c) Multiply(*(void**)c, std::clamp(gDamageK.load(), 1.0f, 10.0f));
        }
        if (mine && kill && stage == pre && type == damageType && KillAllowed(target)) {
            void* add = red::MethodOf(attack, "AddFlag", 2);
            uint64_t reason = CN("Fathom");
            if (add) red::Call(add, attack, {red::N(E("hitFlag", "Kill")), red::A(reason)});
        }
    }
    damageHook.original(ctx, frame, result, rtype);
}

void Hooks() {
    bool items = On("unlimited_items");
    bool dmg = Value("damage_multiplier") > 1.001f;
    bool kill = On("one_hit_kill");
    gPlayer = st.player;
    gItems = items;
    gDamage = dmg;
    gDamageK = Value("damage_multiplier");
    gKill = kill;
    if (items && !removeHook.created) native::Prepare(removeHook, M("gameTransactionSystem", "RemoveItem", 3), (void*)&HkRemoveItem);
    if ((dmg || kill) && !damageHook.created)
        native::Prepare(damageHook, M("gameDamageSystem", "ProcessSyncStageCallbacks", 3), (void*)&HkDamage);
    native::Enable(removeHook, items);
    native::Enable(damageHook, dmg || kill);
}

}

void* RightWeapon() { return hands[0].ranged ? hands[0].obj : nullptr; }

void WeaponsInit() {
    for (const char* id : {"unlimited_ammo", "no_reload", "unlimited_items", "fire_rate", "damage_multiplier", "one_hit_kill", "no_recoil", "no_spread"})
        Ready(id, true);
}

void WeaponsTick() {
    if (!st.inGame || !st.player) return;
    if (st.newPlayer)
        for (Hand& h : hands) {
            h.fire.list.clear();
            h.recoil.list.clear();
            h.spread.list.clear();
            h.hash = 0;
            h.obj = nullptr;
            h.ranged = false;
        }
    Hooks();
    bool ammo = On("unlimited_ammo");
    AmmoFlag(ammo);
    float k = Value("fire_rate");
    for (int i = 0; i < 2; ++i) {
        Hand& h = hands[i];
        void* w = Held(i);
        uint64_t hash = w ? EntityHash(w) : 0;
        if (hash != h.hash) {
            h.fire.Clear();
            h.recoil.Clear();
            h.spread.Clear();
            h.hash = hash;
            h.obj = w;
            h.sentCount = 0;
        }
        h.obj = w;
        h.ranged = w && IsRanged(w);
        if (!h.ranged) continue;
        bool fire = k > 1.001f;
        if (fire && !h.fire.Empty() && std::fabs(h.fireK - k) > 0.001f) h.fire.Clear();
        ApplySet(w, h.fire, fire, kFireStats, std::size(kFireStats), 1.0f / std::max(k, 1.0f));
        h.fireK = k;
        ApplySet(w, h.recoil, On("no_recoil"), kRecoilStats, std::size(kRecoilStats), 0.0f);
        ApplySet(w, h.spread, On("no_spread"), kSpreadStats, std::size(kSpreadStats), 0.0f);
        if (On("no_reload") && st.alive) NoReload(h, w);
        if (ammo && st.alive) TopUpAmmo(w);
    }
    if (On("unlimited_items") && st.alive) Charges();
}

void WeaponsOff() {
    gItems = false;
    gDamage = false;
    gKill = false;
    native::Enable(removeHook, false);
    native::Enable(damageHook, false);
    for (Hand& h : hands) {
        h.fire.Clear();
        h.recoil.Clear();
        h.spread.Clear();
        h.hash = 0;
        h.obj = nullptr;
        h.ranged = false;
    }
    if (st.player) AmmoFlag(false);
    held[0].Reset();
    held[1].Reset();
}

}
