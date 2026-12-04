#include "game/hooks.h"
#include "game/internal.h"
#include "game/native.h"
#include "ingame/log.h"
#include <algorithm>
#include <array>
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
                             "SpreadAdsFastSpeedMinAdd", "SpreadAdsFastSpeedMaxAdd", "SpreadAnimation",     "SmartGunSpreadMultiplier",
                             "SpreadEvenDistributionJitterSize"};
const char* kChargePools[] = {"HealingItemsCharges", "GrenadesCharges", "ProjectileLauncherCharges", "OpticalCamoCharges"};
const char* kPermanentFood[] = {"Items.PermanentHealthFood", "Items.PermanentStaminaRegenFood", "Items.PermanentMemoryRegenFood"};

struct Hand {
    uint64_t hash = 0;
    void* obj = nullptr;
    ModSet fire, recoil, spread;
    double retry[3]{};
    bool warned[3]{};
    bool ranged = false;
    float fireK = 1.0f;
    uint64_t sentTick = 0;
};

std::array<Hand, 2>& hands = *new std::array<Hand, 2>();
std::array<red::Value, 2>& held = *new std::array<red::Value, 2>();
bool ammoFlagOurs = false;
double hotkeyAt = 0;
bool removeFailed = false, damageFailed = false;
bool ammoBacked = false, itemsBacked = false;

std::atomic<void*> gPlayer{nullptr};
std::atomic<void*> gConsumeCaller{nullptr};
std::atomic<bool> gItems{false}, gDamage{false}, gKill{false};
std::atomic<float> gDamageK{1.0f};
std::atomic<int64_t> gEdible{-1}, gBooster{-1};
uint64_t permanentFood[3]{};

native::Hook removeHook{"RemoveItem"};
native::Hook damageHook{"ProcessSyncStageCallbacks"};

bool SameTweak(uint64_t a, uint64_t b) { return (a & 0xFFFFFFFFFFull) == (b & 0xFFFFFFFFFFull); }

bool Backed(const char* id, const char* label, bool& done) {
    if (done) return true;
    if (BackupOnce()) {
        done = true;
        return true;
    }
    TurnOff(id, std::string("Your saves could not be backed up, so ") + label + " stayed off");
    return false;
}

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

bool ApplySet(void* w, ModSet& set, bool want, const char* const* stats, size_t n, float value, double& retry, bool& warned) {
    if (!want) {
        bool had = !set.Empty();
        set.Clear();
        retry = 0;
        return had;
    }
    if (!set.Empty() || st.time < retry) return false;
    size_t added = 0;
    for (size_t i = 0; i < n; ++i)
        if (set.Add(w, stats[i], kMul, value)) ++added;
    if (added == 0) retry = st.time + 2.0;
    if (added < n && !warned) {
        warned = true;
        LOG("weapon: %zu of %zu stat changes applied (%s)", added, n, stats[0]);
    }
    return added > 0;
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
    if (h.sentTick && st.tick - h.sentTick < 2) return;
    void* pending = M("gameweaponObject", "HasPendingReload", 0);
    if (pending && red::CallV(pending, w, {}).Get<bool>()) return;
    uint32_t mag = StaticU32("GetMagazineAmmoCount", w);
    uint32_t cap = StaticU32("GetMagazineCapacity", w);
    void* totalFn = M("gameweaponObject", "GetTotalAmmoCount", 0);
    int32_t total = totalFn ? red::CallV(totalFn, w, {}).Get<int32_t>() : 0;
    if (cap == 0 || mag >= cap || total <= (int32_t)mag) return;
    uint32_t want = std::min<uint32_t>(cap, (uint32_t)total);
    red::Value ammo = AmmoType(w);
    red::Value evt = red::New("SetAmmoCountEvent");
    void* o = evt.Object();
    void* slot = o ? red::Field(o, "ammoTypeID") : nullptr;
    if (!slot || !ammo.valid()) return;
    std::memcpy(slot, ammo.data(), ammo.size());
    red::SetNum(o, "count", want);
    if (QueueEvent(w, evt)) h.sentTick = st.tick;
}

bool GameInfiniteAmmo() {
    void* fx = M("gameStatusEffectSystem", "ObjectHasStatusEffectWithTag", 2);
    if (!fx) return false;
    red::Value who = red::Wrap(st.player, red::ParamType(fx, 0));
    uint64_t tag = CN("InfiniteAmmo");
    return who.valid() && red::CallV(fx, nullptr, {red::A(who), red::A(tag)}).Get<bool>();
}

void AmmoFlag(bool on) {
    void* inv = GameSystem("GetInventoryManager");
    int64_t flag = E("gameEEquipmentManagerState", "InfiniteAmmo");
    if (!inv || flag < 0) return;
    void* has = M("gameInventoryManager", "HasEquipmentStateFlag", 1);
    bool set = has && red::CallV(has, inv, {red::N(flag)}).Get<bool>();
    if (on) {
        if (!set) {
            void* add = M("gameInventoryManager", "AddEquipmentStateFlag", 1);
            if (add && red::Call(add, inv, {red::N(flag)}) && !ammoFlagOurs) LOG("unlimited ammo flag set");
        }
        ammoFlagOurs = true;
        return;
    }
    if (!set || (!ammoFlagOurs && !st.newPlayer)) {
        ammoFlagOurs = false;
        return;
    }
    if (!GameInfiniteAmmo()) {
        void* rem = M("gameInventoryManager", "RemoveEquipmentStateFlag", 1);
        if (rem && red::Call(rem, inv, {red::N(flag)})) LOG("unlimited ammo flag cleared");
    }
    ammoFlagOurs = false;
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
    bool requested = false;
    for (const char* pool : kChargePools) {
        if (PoolMax(st.player, pool) <= 0.0f) continue;
        if (PoolValue(st.player, pool, true) < 99.9f && PoolToMax(st.player, pool)) requested = true;
    }
    if (requested && st.time - hotkeyAt > 1.0) {
        hotkeyAt = st.time;
        void* fn = M("ConsumablesChargesHelper", "HotkeyRefresh", 1);
        if (fn) red::Call(fn, nullptr, {red::A(st.game)});
    }
}

bool PlayerObject(void* o) { return o && o == gPlayer.load(); }

void HkRemoveItem(void* ctx, void* frame, void* result, void* rtype) {
    hooks::Scope scope;
    red::ContextScope callers(ctx);
    void* caller = frame ? *(void**)((uint8_t*)frame + 0x08) : nullptr;
    if (!gItems.load() || !caller || caller != gConsumeCaller.load()) {
        removeHook.original(ctx, frame, result, rtype);
        return;
    }
    native::Snapshot snap = native::Save(frame);
    std::vector<red::Value> args;
    bool skip = false;
    if (native::Read(removeHook.func, frame, args) && args.size() == 3 && PlayerObject(args[0].Object())) {
        uint64_t id = args[1].Get<uint64_t>();
        bool permanent = false;
        for (uint64_t p : permanentFood)
            if (p && SameTweak(id, p)) permanent = true;
        void* typeFn = M("RPGManager", "GetItemType", 1);
        if (!permanent && typeFn) {
            int64_t t = red::CallV(typeFn, nullptr, {red::A(args[1])}).Get<uint8_t>();
            skip = (t == gEdible.load() || t == gBooster.load()) && t >= 0;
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
    void* hostile = G("IsHostileTowardsPlayer", 1);
    if (!hostile) return false;
    red::Value h = red::Wrap(target, red::ParamType(hostile, 0));
    if (!h.valid() || !red::CallV(hostile, nullptr, {red::A(h)}).Get<bool>()) return false;
    void* companion = M("ScriptedPuppet", "IsPlayerCompanion", 1);
    if (companion) {
        red::Value c = red::Wrap(target, red::ParamType(companion, 0));
        if (c.valid() && red::CallV(companion, nullptr, {red::A(c)}).Get<bool>()) return false;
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
    red::ContextScope callers(ctx);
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
        void* ad = hit ? red::Field(hit, "attackData") : nullptr;
        void* attack = ad ? *(void**)ad : nullptr;
        void* tg = hit ? red::Field(hit, "target") : nullptr;
        void* target = tg ? *(void**)tg : nullptr;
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
    float dk = Value("damage_multiplier");
    bool dmg = dk > 1.001f && !damageFailed;
    bool kill = On("one_hit_kill") && !damageFailed;
    gPlayer = st.player;
    if (items && !removeHook.created && !removeFailed) {
        gConsumeCaller = M("ConsumeAction", "RemoveConsumableItem", 1);
        gEdible = E("gamedataItemType", "Con_Edible");
        gBooster = E("gamedataItemType", "Con_LongLasting");
        for (int i = 0; i < 3; ++i) permanentFood[i] = red::Tweak(kPermanentFood[i]);
        if (!gConsumeCaller.load() || !native::Prepare(removeHook, M("gameTransactionSystem", "RemoveItem", 3), (void*)&HkRemoveItem)) {
            removeFailed = true;
            LOG("unlimited items: food and drinks are still used up in this version, charges still refill");
        }
    }
    if ((dmg || kill) && !damageHook.created && !damageFailed) {
        if (!native::Prepare(damageHook, M("gameDamageSystem", "ProcessSyncStageCallbacks", 3), (void*)&HkDamage)) {
            damageFailed = true;
            TurnOff("one_hit_kill", "One hit kill could not start in this version of the game");
            Ready("one_hit_kill", false, "Could not start in this version of the game");
            Ready("damage_multiplier", false, "Could not start in this version of the game");
            dmg = false;
            kill = false;
        }
    }
    gItems = items && removeHook.created;
    gDamage = dmg;
    gDamageK = dk;
    gKill = kill;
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
            h.fire.Clear();
            h.recoil.Clear();
            h.spread.Clear();
            h.hash = 0;
            h.obj = nullptr;
            h.ranged = false;
        }
    if (On("unlimited_items")) Backed("unlimited_items", "Unlimited items", itemsBacked);
    bool ammo = On("unlimited_ammo");
    if (ammo && !Backed("unlimited_ammo", "Unlimited ammo", ammoBacked)) ammo = false;
    Hooks();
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
            h.sentTick = 0;
            for (int j = 0; j < 3; ++j) {
                h.retry[j] = 0;
                h.warned[j] = false;
            }
        }
        h.obj = w;
        h.ranged = w && IsRanged(w);
        if (!h.ranged) continue;
        bool fire = k > 1.001f;
        if (fire && !h.fire.Empty() && std::fabs(h.fireK - k) > 0.001f) h.fire.Clear();
        if (ApplySet(w, h.fire, fire, kFireStats, std::size(kFireStats), 1.0f / std::max(k, 1.0f), h.retry[0], h.warned[0]))
            QueueEvent(w, red::New("UpdateWeaponStatsEvent"));
        h.fireK = k;
        ApplySet(w, h.recoil, On("no_recoil"), kRecoilStats, std::size(kRecoilStats), 0.0f, h.retry[1], h.warned[1]);
        ApplySet(w, h.spread, On("no_spread"), kSpreadStats, std::size(kSpreadStats), 0.0f, h.retry[2], h.warned[2]);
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
