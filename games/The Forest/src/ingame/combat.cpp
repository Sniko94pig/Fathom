#include "ingame/groups.h"
#include <algorithm>
#include <cmath>
#include <deque>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace tfcombat {

namespace {

using tf::Ctx;
using tf::Object;
using un::Vec3;

un::Fd invSlots("TheForest.Items.Inventory.PlayerInventory", "_equipmentSlots");
un::Fn invAmount("TheForest.Items.Inventory.PlayerInventory", "AmountOf", 2);
un::Fn invAdd("TheForest.Items.Inventory.PlayerInventory", "AddItem",
              {"System.Int32", "System.Int32", "System.Boolean", "System.Boolean", "TheForest.Items.Inventory.ItemProperties"});
un::Fn invWoosh("TheForest.Items.Inventory.PlayerInventory", "set_SkipNextAddItemWoosh", 1);
un::Fn invReloading("TheForest.Items.Inventory.PlayerInventory", "get_IsReloading", 0);
un::Fn invCancel("TheForest.Items.Inventory.PlayerInventory", "CancelReloadDelay", 0);
un::Fd ivHeld("TheForest.Items.Inventory.InventoryItemView", "_held");
un::Fd ivWeapon("TheForest.Items.Inventory.InventoryItemView", "_heldWeaponInfo");
un::Fn ivItem("TheForest.Items.Inventory.InventoryItemView", "get_ItemCache", 0);
un::Fd itId("TheForest.Items.Item", "_id");
un::Fd itAmmo("TheForest.Items.Item", "_ammoItemId");
un::Fd itReload("TheForest.Items.Item", "_reloadDuration");
un::Fd itCharge("TheForest.Items.Item", "_projectileMaxChargeDuration");
un::Fd wiAnim("weaponInfo", "animSpeed");
un::Fd wiAnimTired("weaponInfo", "animTiredSpeed");
un::Fd psBlock("PlayerStats", "blockDamagePercent");
un::Fd cbAmmo("crossbowController", "_ammoId");
un::Fd bcAmmo("TheForest.Items.World.BowController", "_ammoItemId");
un::Fd bcReArm("TheForest.Items.World.BowController", "_reArmDelay");
un::Fd bcBowSpeed("TheForest.Items.World.BowController", "_bowSpeed");
un::Fd lpScript("TheForest.Utils.LocalPlayer", "ScriptSetup");
un::Fd pssStamina("playerScriptSetup", "pmStamina");
un::Fn fsmVars("PlayMakerFSM", "get_FsmVariables", 0);
un::Fn fsmSend("PlayMakerFSM", "SendEvent", 1);
un::Fn varsFind("HutongGames.PlayMaker.FsmVariables", "FindFsmFloat", 1);
un::Fn ffGet("HutongGames.PlayMaker.FsmFloat", "get_Value", 0);
un::Fn ffSet("HutongGames.PlayMaker.FsmFloat", "set_Value", 1);
un::Fd scMutants("TheForest.Utils.Scene", "MutantControler");
un::Fd mcLists[] = {{"mutantController", "activeCannibals"},      {"mutantController", "activeInstantSpawnedCannibals"},
                    {"mutantController", "activeBabies"},         {"mutantController", "activeWorms"},
                    {"mutantController", "activeCaveCannibals"},  {"mutantController", "activeWorldCannibals"},
                    {"mutantController", "activeSkinnyCannibals"}};
un::Fd mcNet("mutantController", "activeNetCannibals");
un::Fn goSend("UnityEngine.GameObject", "SendMessage", {"System.String"});
un::Fn ehExplosion("EnemyHealth", "Explosion", 1);
un::Fd ehHealth("EnemyHealth", "Health");
un::Fd ehDead("EnemyHealth", "deadBlock");
un::Fd ehExplodeBlock("EnemyHealth", "explodeBlock");
un::Fd ehAi("EnemyHealth", "ai");
un::Fd ehHitBlock("EnemyHealth", "hitBlock");
un::Fd aiCreepy("mutantAI", "creepy");
un::Fd aiCreepyMale("mutantAI", "creepy_male");
un::Fd aiCreepyFat("mutantAI", "creepy_fat");
un::Fd aiCreepyBaby("mutantAI", "creepy_baby");
un::Fd aiCreepyBoss("mutantAI", "creepy_boss");
un::Fd netCreepy[] = {{"mutantAI_net", "creepy"},     {"mutantAI_net", "creepy_male"}, {"mutantAI_net", "creepy_fat"},
                      {"mutantAI_net", "creepy_baby"}, {"mutantAI_net", "creepy_boss"}};
un::Fd scTracker("TheForest.Utils.Scene", "SceneTracker");
un::Fd stPlayers("sceneTracker", "allPlayers");
un::Fn trRootOf("UnityEngine.Transform", "get_root", 0);
un::Fn ehHitReal("EnemyHealth", "HitReal", 1);
un::Fd lpAnim("TheForest.Utils.LocalPlayer", "AnimControl");
un::Fd lpAnimator("TheForest.Utils.LocalPlayer", "Animator");
un::Fn animState("UnityEngine.Animator", "GetCurrentAnimatorStateInfo", {"System.Int32"});
un::Fn animInTransition("UnityEngine.Animator", "IsInTransition", {"System.Int32"});
un::Fn animPlay("UnityEngine.Animator", "Play", {"System.Int32", "System.Int32", "System.Single"});
un::Fn animNext("UnityEngine.Animator", "GetNextAnimatorStateInfo", {"System.Int32"});
un::Fn animGetSpeed("UnityEngine.Animator", "get_speed", 0);
un::Fn animSetSpeed("UnityEngine.Animator", "set_speed", {"System.Single"});
un::Fn animHash("UnityEngine.Animator", "StringToHash", {"System.String"});
un::Fd pacTiredCheck("playerAnimatorControl", "tiredCheck");
un::Fd pacTempTired("playerAnimatorControl", "tempTired");
un::Fd aiMale("mutantAI", "male");
un::Fd aiFemale("mutantAI", "female");
un::Fn pheCreate("PlayerHitEnemy", "Create", {"Bolt.GlobalTargets"});
un::Fn pheTarget("PlayerHitEnemy", "set_Target", 1);
un::Fn pheHit("PlayerHitEnemy", "set_Hit", 1);
un::Fn pheDir("PlayerHitEnemy", "set_getAttackDirection", 1);
un::Fn pheType("PlayerHitEnemy", "set_getAttackerType", 1);
un::Fn pheCombo("PlayerHitEnemy", "set_getCombo", 1);
un::Fn evSend("Bolt.Event", "Send", 0);
un::Fd itStyle("TheForest.Items.Item", "_rangedStyle");
un::Fd invChargeStart("TheForest.Items.Inventory.PlayerInventory", "_weaponChargeStartTime");
un::Fd invReloadEnd("TheForest.Items.Inventory.PlayerInventory", "_reloadingEndTime");
un::Fd cbLoaded("crossbowController", "weaponLoaded");
un::Fn invBonusAmount("TheForest.Items.Inventory.PlayerInventory", "AmountOfItemWithBonus", 2);
un::Fd ipBonus("TheForest.Items.Inventory.ItemProperties", "_activeBonus");
un::Fn ipCtor("TheForest.Items.Inventory.ItemProperties", ".ctor", 0);
un::Fd adLive("ArrowDamage", "Live");
un::Fd adSpear("ArrowDamage", "spearType");
un::Fd adFlint("ArrowDamage", "flintLockAmmoType");
un::Fd adBody("ArrowDamage", "PhysicBody");
un::Fd adAt("ArrowDamage", "at");
un::Fd atEntity("arrowTrajectory", "_boltEntity");
un::Fn beAttached("BoltEntity", "get_isAttached", 0);
un::Fn beOwner("BoltEntity", "get_isOwner", 0);
un::Fn rbGetVel("UnityEngine.Rigidbody", "get_velocity", 0);
un::Fn rbSetVel("UnityEngine.Rigidbody", "set_velocity", 1);
un::Fn rbKinematic("UnityEngine.Rigidbody", "get_isKinematic", 0);
un::Fn colBounds("UnityEngine.Collider", "get_bounds", 0);
un::Fn compTag("UnityEngine.Component", "CompareTag", {"System.String"});
un::Fd anHealth("animalHealth", "Health");

const int kOneHit = 10000;
const float kFoeRange = 60.0f;
const int kCharged = 8;
const float kInstantCharge = 0.01f;
const int kBonus[] = {-1, 10, 21, 26, 29};
const int kBonusN = 5;
const int kMaxLoss = 3;
const float kAimRange = 100.0f;
const float kAimCos = 0.9063f;
const size_t kMaxShots = 8;

struct Bounds {
    Vec3 c, e;
};

struct Held {
    Object* view = nullptr;
    Object* item = nullptr;
    Object* weapon = nullptr;
    Object* go = nullptr;
};

struct Gear {
    int key = 0;
    un::Hold bow, crossbow;
    std::vector<int> ammo;
} gear;

enum class Feed { Other, Arrow, Bolt };

struct Stock {
    int keep = 0;
    int counts[kBonusN] = {};
    bool split = false;
    bool noSplit = false;
    double waitUntil = 0;
};

std::unordered_map<int, Stock> stocks;
std::unordered_set<int> floored;
double nextTop = 0;

struct Fire {
    bool primed = false;
    Object* inv = nullptr;
    Object* cross = nullptr;
    float reload = 0.0f, charge = 0.0f;
    bool loaded = false;
    int credits = 0;
    double until = 0;
} fire;

struct Shot {
    un::Hold ad, rb, target, health, col;
    bool animal = false;
    bool player = false;
    float lift = 1.1f;
    float speed = 0.0f;
    double until = 0;
};

std::vector<Shot> shots;

struct Aim {
    float lastCharge = 0.0f;
    int countId = 0;
    int lastCount = -1;
    int scans = 0;
    double scanUntil = 0, nextScan = 0;
} aim;

struct Herd {
    std::vector<un::Hold> list;
    double at = -100.0;
} herd;

tf::Scaled reloadS, chargeS, reArmS, blockS, bowSpeedS;

struct Swing {
    un::Hold fsm, notTired, tired;
    bool written = false;
    double nextLookup = 0, nextSend = 0;
} swing;

struct Foe {
    un::Hold eh, go;
    bool creepy = false;
    bool finish = false;
    int lastHealth = 0;
    bool seen = false;
};
std::unordered_map<Object*, Foe> foes;
double nextFoeScan = 0;

struct Invis {
    un::Hold go;
    bool held = false;
    int base = 18;
} invis;

enum class Job { Kill, Dismember, Knock };
struct Target {
    un::Hold go;
    Job job = Job::Kill;
};
std::deque<Target> targets;
double nextHit = 0;

un::Class* Cls(const char* name) {
    static std::unordered_map<std::string, un::Class*> cache;
    auto it = cache.find(name);
    if (it != cache.end()) return it->second;
    un::Class* c = un::Cls(name);
    cache[name] = c;
    return c;
}

Object* First(Object* go, const char* cls) {
    un::Class* c = Cls(cls);
    if (!go || !c) return nullptr;
    std::vector<Object*> all = un::ComponentsInChildren(go, c, true);
    return all.empty() ? nullptr : all[0];
}

Held ReadHeld(const tf::World& w) {
    Held h;
    Object* slots = w.inventory ? invSlots.Ref(w.inventory) : nullptr;
    if (!slots || mono::Length(slots) == 0) return h;
    Object* v = mono::At(slots, 0);
    if (!un::Alive(v)) return h;
    h.view = v;
    h.item = ivItem.ok() ? ivItem.Call(v) : nullptr;
    Object* wi = ivWeapon.Ref(v);
    if (un::Alive(wi)) h.weapon = wi;
    Object* go = ivHeld.Ref(v);
    if (un::Alive(go)) h.go = go;
    return h;
}

void ReadGear(const Held& h) {
    int itemId = h.item ? itId.Get<int>(h.item, 0) : 0;
    int key = (h.go ? un::InstanceId(h.go) : 0) * 31 + itemId;
    if (key == gear.key) return;
    gear.key = key;
    gear.ammo.clear();
    gear.bow.reset();
    gear.crossbow.reset();
    if (h.item) {
        int a = itAmmo.Get<int>(h.item, 0);
        if (a > 0) gear.ammo.push_back(a);
    }
    if (h.go) {
        Object* bow = First(h.go, "TheForest.Items.World.BowController");
        if (bow) gear.bow.set(bow);
        Object* cross = First(h.go, "crossbowController");
        if (cross) gear.crossbow.set(cross);
    }
}

std::vector<std::pair<int, Feed>> Feeds() {
    std::vector<std::pair<int, Feed>> out;
    auto add = [&](int id, Feed f) {
        if (id <= 0) return;
        for (auto& p : out)
            if (p.first == id) {
                if (f != Feed::Other) p.second = f;
                return;
            }
        out.push_back({id, f});
    };
    Object* bow = gear.bow.get();
    Object* cross = gear.crossbow.get();
    bool hasBow = un::Alive(bow), hasCross = un::Alive(cross);
    if (hasBow) add(bcAmmo.Get<int>(bow, 0), Feed::Arrow);
    if (hasCross) add(cbAmmo.Get<int>(cross, 0), Feed::Bolt);
    for (int id : gear.ammo) add(id, hasBow ? Feed::Arrow : hasCross ? Feed::Bolt : Feed::Other);
    return out;
}

Object* Props(int bonus) {
    un::Class* cls = Cls("TheForest.Items.Inventory.ItemProperties");
    if (!cls || !ipBonus.ok()) return nullptr;
    Object* p = mono::New(cls);
    if (!p) return nullptr;
    if (ipCtor.ok()) ipCtor.Call(p);
    ipBonus.Set<int>(p, bonus);
    return p;
}

bool AddAmmo(Object* inv, int id, int amount, int bonus = -1) {
    if (!inv || !invAdd.ok() || amount <= 0) return false;
    Object* props = nullptr;
    if (bonus >= 0) {
        props = Props(bonus);
        if (!props) return false;
    }
    uint8_t yes = 1, no = 0;
    if (invWoosh.ok()) invWoosh.Call(inv, {&yes});
    bool ok = false;
    Object* r = invAdd.Call(inv, {&id, &amount, &yes, &no, props}, &ok);
    bool added = ok && mono::Result<uint8_t>(r, 0) != 0;
    if (!added && invWoosh.ok()) invWoosh.Call(inv, {&no});
    return added;
}

bool ReadSplit(Object* inv, int id, int n, Stock& s, int* out) {
    if (s.noSplit || !invBonusAmount.ok()) return false;
    int sum = 0;
    for (int i = 0; i < kBonusN; ++i) {
        int b = kBonus[i];
        bool ok = false;
        Object* r = invBonusAmount.Call(inv, {&id, &b}, &ok);
        if (!ok) {
            s.noSplit = true;
            return false;
        }
        out[i] = mono::Result<int>(r, 0);
        sum += out[i];
    }
    return sum == n;
}

bool Refill(Object* inv, int id, int lost, const Stock& s, const int* counts, bool split) {
    bool good = true;
    if (s.split && split) {
        int give[kBonusN] = {};
        for (int i = 0; i < kBonusN; ++i) {
            int dec = s.counts[i] - counts[i];
            if (dec > 0) give[i] = dec;
        }
        for (int i = 0; i < kBonusN && lost > 0; ++i) {
            int amt = std::min(give[i], lost);
            if (amt <= 0) continue;
            good = AddAmmo(inv, id, amt, kBonus[i]) && good;
            lost -= amt;
        }
    }
    if (lost > 0) good = AddAmmo(inv, id, lost) && good;
    return good;
}

void TopUp(const Ctx& c, Object* inv, int id, Feed feed, int floor) {
    uint8_t no = 0;
    int n = invAmount.Val<int>(inv, {&id, &no}, -1);
    if (n < 0) return;
    auto it = stocks.find(id);
    bool fresh = it == stocks.end();
    if (fresh && stocks.size() >= 16) return;
    Stock& s = fresh ? stocks[id] : it->second;
    int counts[kBonusN] = {};
    bool split = feed == Feed::Arrow && ReadSplit(inv, id, n, s, counts);
    auto snap = [&]() {
        s.split = split;
        for (int i = 0; i < kBonusN; ++i) s.counts[i] = counts[i];
    };
    if (fresh) {
        bool first = !floored.count(id) && floored.size() < 64;
        if (first) floored.insert(id);
        s.keep = first ? std::max(n, floor) : n;
        snap();
        if (n < s.keep) {
            int bonus = -1;
            if (split)
                for (int i = 1; i < kBonusN; ++i)
                    if (counts[i] > 0) bonus = kBonus[i];
            if (!AddAmmo(inv, id, s.keep - n, bonus)) {
                s.keep = n;
                floored.erase(id);
            }
        }
        return;
    }
    if (n >= s.keep) {
        s.keep = n;
        snap();
        return;
    }
    int lost = s.keep - n;
    int paid = feed == Feed::Other ? lost : std::min(lost, fire.credits);
    if (lost > kMaxLoss || paid <= 0) {
        s.keep = n;
        snap();
        return;
    }
    if (c.now < s.waitUntil) return;
    if (!Refill(inv, id, paid, s, counts, split)) {
        s.waitUntil = c.now + 2.0;
        return;
    }
    if (feed != Feed::Other) fire.credits -= paid;
    s.keep = n + paid;
}

void WatchShots(const Ctx& c, Object* inv) {
    if (fire.inv != inv) fire = Fire();
    fire.inv = inv;
    float reload = invReloadEnd.Get<float>(inv, 0.0f);
    float charge = invChargeStart.Get<float>(inv, 0.0f);
    Object* cross = gear.crossbow.get();
    if (!un::Alive(cross)) cross = nullptr;
    bool loaded = cross && cbLoaded.Get<uint8_t>(cross, 0) != 0;
    bool shot = false;
    if (fire.primed) {
        if (reload > 0.0f && reload != fire.reload) shot = true;
        if (fire.charge > 0.0f && charge == 0.0f) shot = true;
        if (cross && cross == fire.cross && fire.loaded && !loaded) shot = true;
    }
    fire.primed = true;
    fire.reload = reload;
    fire.charge = charge;
    fire.cross = cross;
    fire.loaded = loaded;
    if (shot) {
        fire.credits = std::min(fire.credits + 1, kMaxLoss);
        fire.until = c.now + 1.5;
    } else if (fire.credits > 0 && c.now > fire.until) {
        fire.credits = 0;
    }
}

void Ammo(const Ctx& c) {
    bool all = c.on("unlimited_ammo");
    bool arrows = c.on("infinite_arrows");
    if ((!all && !arrows) || c.w->dead) {
        stocks.clear();
        floored.clear();
        fire = Fire();
        return;
    }
    Object* inv = c.w->inventory;
    if (!inv) return;
    WatchShots(c, inv);
    if (c.now < nextTop || !invAmount.ok()) return;
    nextTop = c.now + 0.05;
    std::vector<std::pair<int, Feed>> feeds = Feeds();
    for (auto it = stocks.begin(); it != stocks.end();) {
        bool used = false;
        for (const auto& f : feeds)
            if (f.first == it->first && (all || f.second != Feed::Other)) used = true;
        if (used) ++it;
        else it = stocks.erase(it);
    }
    for (const auto& [id, feed] : feeds) {
        if (!all && feed == Feed::Other) continue;
        int floor = arrows && feed != Feed::Other ? 2 : 1;
        TopUp(c, inv, id, feed, floor);
    }
}

struct StateInfo {
    int name = 0, path = 0, full = 0;
    float time = 0, length = 0, speed = 0, mult = 0;
    int tag = 0, loop = 0;
};

struct GunHashes {
    bool done = false;
    int flintReload = 0, flareReload = 0, drawBow = 0;
    std::vector<int> cycle;
} gunHashes;

struct GunSpeed {
    un::Hold anim;
    bool set = false;
    float base = 1.0f, last = 1.0f;
} gunSpeed;

int HashOf(const char* name) {
    Object* str = mono::NewString(name);
    return str ? animHash.Val<int>(nullptr, {str}, 0) : 0;
}

void LoadGunHashes() {
    if (gunHashes.done || !animHash.ok()) return;
    gunHashes.done = true;
    gunHashes.flintReload = HashOf("reloadFlintLock");
    gunHashes.flareReload = HashOf("flaregunReload");
    gunHashes.drawBow = HashOf("drawBow");
    for (const char* n : {"shootFlintLock", "aimIdleShoot", "reloadFlintLock", "shootFlareGun", "flareGunAimShoot", "flaregunReload"}) {
        int v = HashOf(n);
        if (v != 0) gunHashes.cycle.push_back(v);
    }
}

bool IsGun(const Held& h) { return h.item && itAmmo.Get<int>(h.item, 0) > 0 && (itStyle.Get<int>(h.item, 0) & kCharged) == 0; }

bool InGunCycle(Object* anim) {
    int layer = 1;
    auto in = [](int name) { return name != 0 && std::find(gunHashes.cycle.begin(), gunHashes.cycle.end(), name) != gunHashes.cycle.end(); };
    if (in(animState.Val<StateInfo>(anim, {&layer}, StateInfo{}).name)) return true;
    return animNext.ok() && animInTransition.ok() && animInTransition.Bool(anim, {&layer}) &&
           in(animNext.Val<StateInfo>(anim, {&layer}, StateInfo{}).name);
}

void ReleaseGunSpeed() {
    if (!gunSpeed.set) return;
    gunSpeed.set = false;
    Object* anim = gunSpeed.anim.get();
    gunSpeed.anim.reset();
    if (!un::Alive(anim) || !animGetSpeed.ok() || !animSetSpeed.ok()) return;
    float cur = animGetSpeed.Val<float>(anim, {}, gunSpeed.last);
    if (std::fabs(cur - gunSpeed.last) > 1e-3f) return;
    float base = gunSpeed.base;
    animSetSpeed.Call(anim, {&base});
}

void GunSpeedUp(const Ctx& c, const Held& h) {
    float mult = std::clamp(c.value("fire_rate", 1.0f), 1.0f, 5.0f);
    Object* anim = lpAnimator.Static();
    bool want = mult > 1.001f && !c.w->dead && IsGun(h) && un::Alive(anim) && animState.ok() && animGetSpeed.ok() && animSetSpeed.ok();
    if (want) {
        LoadGunHashes();
        want = InGunCycle(anim);
    }
    if (!want || (gunSpeed.set && gunSpeed.anim.get() != anim)) {
        ReleaseGunSpeed();
        if (!want) return;
    }
    float cur = animGetSpeed.Val<float>(anim, {}, 1.0f);
    if (!std::isfinite(cur) || cur <= 0.0f) return;
    if (!gunSpeed.set) {
        gunSpeed.set = true;
        gunSpeed.anim.set(anim);
        gunSpeed.base = cur;
    } else if (std::fabs(cur - gunSpeed.last) > 1e-3f) {
        gunSpeed.base = cur;
    }
    float target = std::clamp(gunSpeed.base * mult, 0.05f, 20.0f);
    gunSpeed.last = target;
    if (std::fabs(cur - target) > 1e-3f) animSetSpeed.Call(anim, {&target});
}

void InstantDraw(const Ctx& c, const Held& h) {
    bool on = c.on("instant_bow_charge") && !c.w->dead && h.item && (itStyle.Get<int>(h.item, 0) & kCharged) != 0;
    Object* bow = gear.bow.get();
    tf::Scale(on && un::Alive(bow) ? bow : nullptr, bcBowSpeed, 8.0f, bowSpeedS);
    if (!on || !animState.ok() || !animPlay.ok() || !animHash.ok()) return;
    LoadGunHashes();
    Object* anim = lpAnimator.Static();
    if (!un::Alive(anim) || gunHashes.drawBow == 0) return;
    int layer = 1;
    StateInfo st = animState.Val<StateInfo>(anim, {&layer}, StateInfo{});
    bool drawing = st.name == gunHashes.drawBow && st.time >= 0.0f && st.time < 0.97f;
    if (!drawing && animNext.ok() && animInTransition.ok() && animInTransition.Bool(anim, {&layer})) {
        StateInfo nx = animNext.Val<StateInfo>(anim, {&layer}, StateInfo{});
        if (nx.name == gunHashes.drawBow) {
            st = nx;
            drawing = true;
        }
    }
    if (!drawing) return;
    float target = 0.98f;
    int hash = st.full != 0 ? st.full : st.name;
    animPlay.Call(anim, {&hash, &layer, &target});
}

void GunReload(const Ctx& c, const Held& h) {
    if (!c.on("no_reload") || c.w->dead || !animState.ok() || !animPlay.ok() || !animHash.ok() || !IsGun(h)) return;
    LoadGunHashes();
    Object* anim = lpAnimator.Static();
    if (!un::Alive(anim)) return;
    int layer = 1;
    if (animInTransition.ok() && animInTransition.Bool(anim, {&layer})) return;
    StateInfo st = animState.Val<StateInfo>(anim, {&layer}, StateInfo{});
    if (st.name == 0 || (st.name != gunHashes.flintReload && st.name != gunHashes.flareReload)) return;
    if (!(st.time >= 0.0f) || st.time >= 0.95f) return;
    float target = 0.96f;
    int hash = st.full != 0 ? st.full : st.name;
    animPlay.Call(anim, {&hash, &layer, &target});
}

void NoReload(const Ctx& c) {
    if (!c.on("no_reload") || c.w->dead) return;
    Object* inv = c.w->inventory;
    if (inv && invReloading.ok() && invCancel.ok() && invReloading.Bool(inv)) invCancel.Call(inv);
}

Object* PmStamina() {
    Object* script = lpScript.Static();
    return un::Alive(script) ? tf::FieldObj(script, pssStamina) : nullptr;
}

bool SwingFloats(Object* fsm, double now) {
    if (swing.fsm.get() == fsm && swing.notTired.held() && swing.tired.held()) return true;
    if (now < swing.nextLookup) return false;
    swing.nextLookup = now + 2.0;
    swing.fsm.set(fsm);
    swing.notTired.reset();
    swing.tired.reset();
    if (!fsmVars.ok() || !varsFind.ok()) return false;
    Object* vars = fsmVars.Call(fsm);
    if (!vars) return false;
    Object* a = varsFind.Call(vars, {mono::NewString("notTiredSpeed")});
    Object* b = varsFind.Call(vars, {mono::NewString("tiredSpeed")});
    if (!a || !b) return false;
    swing.notTired.set(a);
    swing.tired.set(b);
    return true;
}

void WriteSwing(Object* fsm, float a, float b, double now, bool force) {
    Object* na = swing.notTired.get();
    Object* nb = swing.tired.get();
    if (!na || !nb || !ffSet.ok() || !ffGet.ok()) return;
    float cur = ffGet.Val<float>(na, {}, 0.0f);
    float curB = ffGet.Val<float>(nb, {}, 0.0f);
    if (std::fabs(cur - a) < 1e-3f && std::fabs(curB - b) < 1e-3f) return;
    if (!force && now < swing.nextSend) return;
    swing.nextSend = now + 0.5;
    ffSet.Call(na, {&a});
    ffSet.Call(nb, {&b});
    if (fsmSend.ok()) fsmSend.Call(fsm, {mono::NewString("toSetStats")});
}

void ReleaseSwing(const Held* h, double now) {
    if (!swing.written) return;
    swing.written = false;
    Object* fsm = swing.fsm.get();
    if (!un::Alive(fsm) || !h || !h->weapon) return;
    float a = wiAnim.Get<float>(h->weapon, 0.0f), b = wiAnimTired.Get<float>(h->weapon, 0.0f);
    if (!(a > 0.0f) || !(b > 0.0f)) return;
    WriteSwing(fsm, a, b, now, true);
    Object* anim = lpAnim.Static();
    if (un::Alive(anim) && pacTiredCheck.Get<uint8_t>(anim, 0)) pacTempTired.Set<float>(anim, a);
}

void FireRate(const Ctx& c, const Held& h) {
    float mult = std::clamp(c.value("fire_rate", 1.0f), 1.0f, 5.0f);
    bool on = mult > 1.001f && !c.w->dead;
    float inv = on ? 1.0f / mult : 1.0f;
    tf::Scale(on ? h.item : nullptr, itReload, inv, reloadS);
    bool instant = c.on("instant_bow_charge") && !c.w->dead && h.item && (itStyle.Get<int>(h.item, 0) & kCharged) != 0;
    if (instant) tf::Force(h.item, itCharge, kInstantCharge, true, chargeS);
    else tf::Scale(on ? h.item : nullptr, itCharge, inv, chargeS);
    Object* bow = gear.bow.get();
    tf::Scale(on && un::Alive(bow) ? bow : nullptr, bcReArm, inv, reArmS);
    Object* fsm = PmStamina();
    if (!on || !h.weapon || !fsm) {
        ReleaseSwing(&h, c.now);
        return;
    }
    if (!SwingFloats(fsm, c.now)) return;
    float a = wiAnim.Get<float>(h.weapon, 0.0f), b = wiAnimTired.Get<float>(h.weapon, 0.0f);
    if (a <= 0.0f || b <= 0.0f) return;
    WriteSwing(fsm, a * mult, b * mult, c.now, !swing.written);
    swing.written = true;
}

std::vector<Object*> EnemyObjects(Object* mc, bool guest) {
    std::vector<Object*> out;
    std::unordered_set<Object*> seen;
    auto scan = [&](un::Fd& list) {
        for (Object* go : un::ListItems(list.Ref(mc)))
            if (un::Alive(go) && seen.insert(go).second && un::ActiveInHierarchy(go)) out.push_back(go);
    };
    if (guest) scan(mcNet);
    else
        for (un::Fd& list : mcLists) scan(list);
    return out;
}

void ReleaseFoes() { foes.clear(); }

bool IsCreepy(Object* eh) {
    Object* ai = tf::FieldObj(eh, ehAi);
    if (!ai) return false;
    return aiCreepy.Get<uint8_t>(ai, 0) || aiCreepyMale.Get<uint8_t>(ai, 0) || aiCreepyFat.Get<uint8_t>(ai, 0) ||
           aiCreepyBaby.Get<uint8_t>(ai, 0) || aiCreepyBoss.Get<uint8_t>(ai, 0);
}

void ScanFoes(const Ctx& c) {
    Object* mc = scMutants.Static();
    for (auto& [key, f] : foes) f.seen = false;
    if (un::Alive(mc)) {
        for (Object* go : EnemyObjects(mc, false)) {
            if (un::Dist(un::Position(go), c.w->pos) > kFoeRange) continue;
            Object* eh = First(go, "EnemyHealth");
            if (!eh) continue;
            auto it = foes.find(eh);
            if (it == foes.end()) {
                if (foes.size() >= 128) continue;
                Foe f;
                f.eh.set(eh);
                f.go.set(go);
                f.creepy = IsCreepy(eh);
                f.lastHealth = ehHealth.Get<int>(eh, 0);
                it = foes.emplace(eh, std::move(f)).first;
            }
            it->second.seen = true;
        }
    }
    for (auto it = foes.begin(); it != foes.end();) {
        if (!it->second.seen) {
            it = foes.erase(it);
        } else {
            ++it;
        }
    }
}

void Damage(const Ctx& c) {
    float mult = std::clamp(c.value("weapon_damage", 1.0f), 1.0f, 10.0f);
    bool oneHit = c.on("one_hit_kill");
    bool on = (oneHit || mult > 1.001f) && !c.guest() && !c.w->dead;
    if (!on) {
        if (!foes.empty()) ReleaseFoes();
        return;
    }
    if (c.now >= nextFoeScan) {
        nextFoeScan = c.now + 0.5;
        ScanFoes(c);
    }
    for (auto it = foes.begin(); it != foes.end();) {
        Foe& f = it->second;
        Object* eh = f.eh.get();
        if (!un::Alive(eh)) {
            it = foes.erase(it);
            continue;
        }
        int health = ehHealth.Get<int>(eh, 0);
        bool dead = health < 1 || ehDead.Get<uint8_t>(eh, 0) != 0;
        if (dead) {
            f.finish = false;
        } else if (f.finish) {
            if (!ehHitBlock.Get<uint8_t>(eh, 0) && ehHitReal.ok()) {
                int hit = kOneHit;
                ehHitReal.Call(eh, {&hit});
                f.finish = false;
            }
        } else if (health < f.lastHealth) {
            int drop = f.lastHealth - health;
            int extra = oneHit ? kOneHit : (int)std::lround(drop * (mult - 1.0f));
            extra = std::clamp(extra, 0, kOneHit);
            if (extra > 0 && (oneHit || drop >= 2)) {
                if (f.creepy) {
                    if (ehHitReal.ok()) ehHitReal.Call(eh, {&extra});
                } else if (health - extra >= 1) {
                    ehHealth.Set<int>(eh, health - extra);
                } else {
                    ehHealth.Set<int>(eh, 1);
                    f.finish = true;
                }
            }
        }
        f.lastHealth = ehHealth.Get<int>(eh, 0);
        ++it;
    }
}

void Block(const Ctx& c) {
    bool on = c.on("block_every_hit") && !c.w->dead;
    tf::Force(on ? c.w->stats : nullptr, psBlock, 0.0f, on, blockS);
}

void ReleaseInvis() {
    if (!invis.held) return;
    Object* go = invis.go.get();
    if (un::Alive(go) && un::Layer(go) == 31) un::SetLayer(go, invis.base);
    invis.go.reset();
    invis.held = false;
}

void Invisibility(const Ctx& c) {
    Object* go = c.w->player;
    bool on = c.on("invisibility") && !c.guest() && un::Alive(go);
    if (invis.held && (!on || invis.go.get() != go)) ReleaseInvis();
    if (!on) return;
    int layer = un::Layer(go);
    if (!invis.held) {
        invis.held = true;
        invis.base = layer == 31 ? 18 : layer;
        invis.go.set(go);
    }
    if (layer != 31) un::SetLayer(go, 31);
}

Object* EnemyHealthOf(Object* go) { return First(go, "EnemyHealth"); }

bool Dead(Object* eh) { return !eh || ehHealth.Get<int>(eh, 1) < 1 || ehDead.Get<uint8_t>(eh, 0) != 0; }

void Queue(const Ctx& c, Job job) {
    Object* mc = scMutants.Static();
    if (!un::Alive(mc)) {
        c.Note("No enemies in range");
        return;
    }
    float range = std::clamp(c.value("enemy_range", 50.0f), 1.0f, 500.0f);
    Vec3 me = c.w->pos;
    std::vector<std::pair<float, Object*>> found;
    for (Object* go : EnemyObjects(mc, c.guest())) {
        float d = un::Dist(un::Position(go), me);
        if (!(d <= range)) continue;
        if (!c.guest() && Dead(EnemyHealthOf(go))) continue;
        found.push_back({d, go});
    }
    std::sort(found.begin(), found.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
    targets.clear();
    for (const auto& f : found) {
        if (targets.size() >= 64) break;
        Target t;
        t.go.set(f.second);
        t.job = job;
        targets.push_back(std::move(t));
    }
    if (targets.empty()) c.Note("No enemies in range");
    else c.Note(std::to_string(targets.size()) + (targets.size() == 1 ? " enemy" : " enemies") + " in range");
}

void Send(Object* go, const char* message) {
    if (goSend.ok()) goSend.Call(go, {mono::NewString(message)});
}

void GuestKill(Object* go) {
    un::Class* beCls = Cls("BoltEntity");
    Object* be = beCls ? un::GetComponent(go, beCls) : nullptr;
    if (!un::Alive(be) || !pheCreate.ok() || !pheTarget.ok() || !pheHit.ok() || !evSend.ok()) return;
    int targetsOnlyServer = 6;
    Object* ev = pheCreate.Call(nullptr, {&targetsOnlyServer});
    if (!ev) return;
    int hit = kOneHit, zero = 0;
    pheTarget.Call(ev, {be});
    pheHit.Call(ev, {&hit});
    if (pheDir.ok()) pheDir.Call(ev, {&zero});
    if (pheType.ok()) pheType.Call(ev, {&zero});
    if (pheCombo.ok()) pheCombo.Call(ev, {&zero});
    evSend.Call(ev);
}

void HostHit(Object* go, Job job) {
    Object* eh = EnemyHealthOf(go);
    if (Dead(eh)) return;
    if (job == Job::Kill) Send(go, "killThisEnemy");
    else if (job == Job::Knock) Send(go, "knockDownThisEnemy");
    else {
        Object* ai = tf::FieldObj(eh, ehAi);
        bool human = ai && (aiMale.Get<uint8_t>(ai, 0) || aiFemale.Get<uint8_t>(ai, 0));
        if (human && ehExplosion.ok() && !ehExplodeBlock.Get<uint8_t>(eh, 0)) {
            float dist = 0.0f;
            ehExplosion.Call(eh, {&dist});
        } else {
            Send(go, "killThisEnemy");
        }
    }
}

void Work(const Ctx& c) {
    if (targets.empty() || c.now < nextHit) return;
    nextHit = c.now + 0.06;
    Target t = std::move(targets.front());
    targets.pop_front();
    Object* go = t.go.get();
    if (!un::Alive(go) || !un::ActiveInHierarchy(go)) return;
    if (c.guest()) {
        if (t.job == Job::Kill) GuestKill(go);
    } else {
        HostHit(go, t.job);
    }
}

bool Shooter() { return un::Alive(gear.bow.get()) || un::Alive(gear.crossbow.get()); }

void ResetAim() {
    shots.clear();
    aim = Aim();
    herd.list.clear();
    herd.at = -100.0;
}

void Detect(const Ctx& c) {
    if (!c.on("bow_silent_aim") || c.w->dead) return;
    if (!c.w->inventory || !Shooter()) {
        aim = Aim();
        return;
    }
    Object* inv = c.w->inventory;
    float charge = invChargeStart.Get<float>(inv, 0.0f);
    bool fired = aim.lastCharge > 0.0f && charge == 0.0f;
    aim.lastCharge = charge;
    Object* bow = gear.bow.get();
    Object* cross = gear.crossbow.get();
    int id = un::Alive(bow) ? bcAmmo.Get<int>(bow, 0) : un::Alive(cross) ? cbAmmo.Get<int>(cross, 0) : 0;
    if (id > 0 && invAmount.ok()) {
        uint8_t no = 0;
        int n = invAmount.Val<int>(inv, {&id, &no}, -1);
        if (id == aim.countId && aim.lastCount >= 0 && n >= 0 && n < aim.lastCount) fired = true;
        aim.countId = id;
        aim.lastCount = n;
    }
    if (fired) {
        aim.scanUntil = c.now + 0.35;
        aim.nextScan = 0;
        aim.scans = 0;
    }
}

bool Remote(Object* ad, Object* rb) {
    Object* be = nullptr;
    Object* at = adAt.Ref(ad);
    if (un::Alive(at)) be = atEntity.Ref(at);
    if (!un::Alive(be)) {
        un::Class* k = Cls("BoltEntity");
        be = k ? un::GetComponent(rb, k) : nullptr;
    }
    if (!un::Alive(be)) return false;
    return beAttached.Bool(be) && !beOwner.Bool(be, {}, true);
}

bool ReadBounds(Object* col, Bounds& out) {
    bool ok = false;
    Object* r = colBounds.Call(col, {}, &ok);
    if (!ok || !r) return false;
    out = mono::Result<Bounds>(r, Bounds{});
    return un::Finite(out.c) && un::Finite(out.e);
}

Object* BodyCollider(Object* root, bool animal) {
    un::Class* cc = Cls("UnityEngine.Collider");
    if (!cc || !compTag.ok() || !colBounds.ok()) return nullptr;
    Object* tagA = mono::NewString(animal ? "animalCollide" : "enemyCollide");
    Object* tagB = mono::NewString(animal ? "animalRoot" : "enemyRoot");
    Object* best = nullptr;
    float bestSize = 0.0f;
    size_t n = 0;
    for (Object* col : un::ComponentsInChildren(root, cc, false)) {
        if (++n > 64) break;
        if (!un::Alive(col)) continue;
        if (!compTag.Bool(col, {tagA}) && !compTag.Bool(col, {tagB})) continue;
        Bounds b;
        if (!ReadBounds(col, b)) continue;
        if (!(std::max({b.e.x, b.e.y, b.e.z}) < 2.5f)) continue;
        float size = b.e.x * b.e.y * b.e.z;
        if (size > bestSize) {
            bestSize = size;
            best = col;
        }
    }
    return best;
}

void ReadHerd(const Ctx& c) {
    if (c.now - herd.at < 2.0) return;
    herd.at = c.now;
    herd.list.clear();
    for (const char* name : {"animalHealth", "CoopAnimal"}) {
        if (std::string(name) == "CoopAnimal" && !c.guest()) continue;
        un::Class* k = Cls(name);
        if (!k) continue;
        for (Object* o : un::FindAll(k)) {
            if (herd.list.size() >= 256) break;
            if (!un::Alive(o)) continue;
            un::Hold hold;
            hold.set(o);
            herd.list.push_back(std::move(hold));
        }
    }
}

bool AnimalDead(Object* o) {
    un::Class* k = Cls("animalHealth");
    return k && un::IsA(o, k) && anHealth.Get<int>(o, 1) < 1;
}

struct Pick {
    Object* go = nullptr;
    Object* health = nullptr;
    bool animal = false;
    bool player = false;
    float lift = 1.1f;
};

struct AimKinds {
    bool cannibals = true, mutants = true, animals = true, players = false;
};

AimKinds Kinds(const Ctx& c) {
    AimKinds k;
    k.cannibals = c.on("aim_cannibals");
    k.mutants = c.on("aim_mutants");
    k.animals = c.on("aim_animals");
    k.players = c.on("aim_players");
    if (!k.cannibals && !k.mutants && !k.animals && !k.players) k = AimKinds();
    return k;
}

bool NetMutant(Object* go) {
    Object* net = First(go, "mutantAI_net");
    if (!net) return false;
    for (un::Fd& f : netCreepy)
        if (f.Get<uint8_t>(net, 0)) return true;
    return false;
}

Object* RootOf(Object* o) {
    Object* tr = un::TransformOf(o);
    Object* root = tr && trRootOf.ok() ? trRootOf.Call(tr) : nullptr;
    return un::Alive(root) ? root : tr;
}

std::vector<Object*> OtherPlayers(const Ctx& c) {
    std::vector<Object*> out;
    Object* tracker = scTracker.Static();
    if (!un::Alive(tracker)) return out;
    Object* mine = RootOf(c.w->player);
    for (Object* go : un::ListItems(stPlayers.Ref(tracker))) {
        if (out.size() >= 16) break;
        if (!un::Alive(go) || go == c.w->player || !un::ActiveInHierarchy(go)) continue;
        if (mine && RootOf(go) == mine) continue;
        out.push_back(go);
    }
    return out;
}

Pick PickTarget(const Ctx& c) {
    Pick best;
    AimKinds kinds = Kinds(c);
    Vec3 eye = c.w->camPos;
    Vec3 fwd = un::Norm(c.w->camForward);
    auto cone = [&](Object* o, float lift) {
        Vec3 to = un::Sub(un::Add(un::Position(o), Vec3{0, lift, 0}), eye);
        float d = un::Len(to);
        if (!(d > 1.0f && d <= kAimRange)) return -2.0f;
        return un::Dot(un::Mul(to, 1.0f / d), fwd);
    };
    float bestCos = kAimCos;
    Object* mc = scMutants.Static();
    if ((kinds.cannibals || kinds.mutants) && un::Alive(mc)) {
        bool guest = c.guest();
        std::vector<std::pair<float, Object*>> found;
        for (Object* go : EnemyObjects(mc, guest)) {
            float cs = cone(go, 1.1f);
            if (cs > kAimCos) found.push_back({cs, go});
        }
        std::sort(found.begin(), found.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
        size_t tries = 0;
        for (const auto& f : found) {
            if (++tries > 8) break;
            Object* eh = nullptr;
            if (!guest) {
                eh = EnemyHealthOf(f.second);
                if (Dead(eh)) continue;
            }
            bool mutant = guest ? NetMutant(f.second) : (eh ? IsCreepy(eh) : true);
            if (mutant ? !kinds.mutants : !kinds.cannibals) continue;
            best.go = f.second;
            best.health = eh;
            bestCos = f.first;
            break;
        }
    }
    if (kinds.players)
        for (Object* go : OtherPlayers(c)) {
            float cs = cone(go, 1.0f);
            if (cs > bestCos) {
                bestCos = cs;
                best = Pick();
                best.go = go;
                best.player = true;
                best.lift = 1.0f;
            }
        }
    if (kinds.animals) {
        ReadHerd(c);
        Object* animal = nullptr;
        for (const un::Hold& h : herd.list) {
            Object* o = h.get();
            if (!un::Alive(o) || !un::ActiveInHierarchy(o) || AnimalDead(o)) continue;
            float cs = cone(o, 0.35f);
            if (cs > bestCos) {
                bestCos = cs;
                animal = o;
            }
        }
        if (animal) {
            best = Pick();
            best.go = animal;
            best.animal = true;
            best.lift = 0.35f;
            un::Class* k = Cls("animalHealth");
            if (k && un::IsA(animal, k)) best.health = animal;
        }
    }
    return best;
}

bool Tracked(Object* ad) {
    for (const Shot& s : shots)
        if (s.ad.get() == ad) return true;
    return false;
}

void Scan(const Ctx& c) {
    if (aim.scanUntil <= 0.0 || c.now > aim.scanUntil || c.now < aim.nextScan || aim.scans >= 8) return;
    aim.nextScan = c.now + 0.03;
    ++aim.scans;
    un::Class* k = Cls("ArrowDamage");
    if (!k || !adLive.ok() || !adBody.ok() || !rbSetVel.ok() || !rbGetVel.ok() || shots.size() >= kMaxShots) {
        aim.scanUntil = 0;
        return;
    }
    Vec3 eye = c.w->camPos;
    Vec3 fwd = un::Norm(c.w->camForward);
    size_t seen = 0;
    for (Object* ad : un::FindAll(k)) {
        if (!un::Alive(ad) || !adLive.Get<uint8_t>(ad, 0)) continue;
        if (adSpear.Get<uint8_t>(ad, 0) || adFlint.Get<uint8_t>(ad, 0) || Tracked(ad)) continue;
        if (++seen > 128) break;
        Object* rb = adBody.Ref(ad);
        if (!un::Alive(rb) || rbKinematic.Bool(rb, {}, true)) continue;
        Vec3 p = un::Position(rb);
        if (!(un::Dist(p, eye) < 8.0f)) continue;
        Vec3 v = rbGetVel.Val<Vec3>(rb);
        float speed = un::Len(v);
        if (!(speed > 5.0f) || un::Dot(un::Mul(v, 1.0f / speed), fwd) < 0.5f) continue;
        if (Remote(ad, rb)) continue;
        aim.scanUntil = 0;
        Pick t = PickTarget(c);
        if (!t.go) return;
        Shot s;
        s.ad.set(ad);
        s.rb.set(rb);
        s.target.set(t.go);
        if (t.health) s.health.set(t.health);
        Object* col = t.player ? nullptr : BodyCollider(un::GameObjectOf(t.go), t.animal);
        if (col) s.col.set(col);
        s.animal = t.animal;
        s.player = t.player;
        s.lift = t.lift;
        s.speed = std::max(speed, 30.0f);
        s.until = c.now + 5.0;
        shots.push_back(std::move(s));
        return;
    }
}

bool SteerOne(const Ctx& c, Shot& s) {
    if (c.now > s.until) return false;
    Object* ad = s.ad.get();
    Object* rb = s.rb.get();
    Object* go = s.target.get();
    if (!un::Alive(ad) || !un::Alive(rb) || !un::Alive(go) || !un::ActiveInHierarchy(go)) return false;
    if (!adLive.Get<uint8_t>(ad, 0) || rbKinematic.Bool(rb, {}, true)) return false;
    if (s.health.held()) {
        Object* h = s.health.get();
        if (!un::Alive(h)) return false;
        if (s.animal ? AnimalDead(h) : Dead(h)) return false;
    }
    Vec3 at = un::Add(un::Position(go), Vec3{0, s.lift, 0});
    Object* col = s.col.get();
    Bounds b;
    if (un::Alive(col) && ReadBounds(col, b) && un::Len(b.e) > 0.01f) at = b.c;
    Vec3 p = un::Position(rb);
    Vec3 to = un::Sub(at, p);
    float d = un::Len(to);
    if (!(d <= kAimRange * 1.5f)) return false;
    if (d < 0.05f) return true;
    float speed = std::max(un::Len(rbGetVel.Val<Vec3>(rb)), s.speed);
    Vec3 nv = un::Mul(to, speed / d);
    if (!un::Finite(nv)) return false;
    rbSetVel.Call(rb, {&nv});
    return true;
}

void SilentAim(const Ctx& c) {
    if (!c.on("bow_silent_aim") || c.w->dead) {
        ResetAim();
        return;
    }
    Scan(c);
    for (auto it = shots.begin(); it != shots.end();) {
        if (SteerOne(c, *it)) ++it;
        else it = shots.erase(it);
    }
}

void ReleaseAll(const Held* h, double now) {
    stocks.clear();
    floored.clear();
    fire = Fire();
    ResetAim();
    tf::Unscale(reloadS, itReload);
    tf::Unscale(chargeS, itCharge);
    tf::Unscale(reArmS, bcReArm);
    tf::Unscale(bowSpeedS, bcBowSpeed);
    tf::Unscale(blockS, psBlock);
    ReleaseSwing(h, now);
    ReleaseGunSpeed();
    ReleaseFoes();
    ReleaseInvis();
    targets.clear();
    gear = Gear();
}

}

bool Resolve() { return invSlots.ok() && ehHealth.ok(); }

bool Supported(const std::string& id) {
    static const char* const rows[] = {"unlimited_ammo",     "infinite_arrows",    "no_reload",       "fire_rate",
                                       "instant_bow_charge", "bow_silent_aim",     "aim_cannibals",   "aim_mutants",
                                       "aim_animals",        "aim_players",        "weapon_damage",   "one_hit_kill",
                                       "block_every_hit",    "enemy_range",        "kill_in_range",   "dismember_in_range",
                                       "knockdown_in_range", "invisibility"};
    for (const char* r : rows)
        if (id == r) return true;
    return false;
}

bool HostOnly(const std::string& id) {
    return id == "weapon_damage" || id == "one_hit_kill" || id == "dismember_in_range" || id == "knockdown_in_range" || id == "invisibility";
}

bool SoloOnly(const std::string&) { return false; }

bool GameFlag(const std::string&) { return false; }

void Tick(const Ctx& c) {
    if (!c.ready()) {
        ReleaseAll(nullptr, c.now);
        return;
    }
    Held h = ReadHeld(*c.w);
    ReadGear(h);
    Detect(c);
    Ammo(c);
    NoReload(c);
    FireRate(c, h);
    GunSpeedUp(c, h);
    GunReload(c, h);
    InstantDraw(c, h);
    SilentAim(c);
    Damage(c);
    Block(c);
    Invisibility(c);
    Work(c);
}

void Release(const Ctx& c) {
    if (c.w && c.w->ready) {
        Held h = ReadHeld(*c.w);
        ReleaseAll(&h, c.now);
    } else {
        ReleaseAll(nullptr, c.now);
    }
}

void Action(const std::string& id, const Ctx& c) {
    if (c.w->dead) return;
    if (id == "kill_in_range") Queue(c, Job::Kill);
    else if (id == "dismember_in_range") Queue(c, Job::Dismember);
    else if (id == "knockdown_in_range") Queue(c, Job::Knock);
}

}
