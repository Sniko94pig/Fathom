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
un::Fd itPrefabs("TheForest.Items.Item", "_ammoPrefabs");
un::Fd ipDefault("TheForest.Items.Item/ItemPrefabs", "_default");
un::Fd ipList("TheForest.Items.Item/ItemPrefabs", "_prefabs");
un::Fd ppPrefab("TheForest.Items.Item/PrefabPerBonus", "_prefab");
un::Fn dbValid("TheForest.Items.ItemDatabase", "IsItemidValid", 1);
un::Fn dbById("TheForest.Items.ItemDatabase", "ItemById", 1);
un::Fd wiDamage("weaponInfo", "weaponDamage");
un::Fd wiMain("weaponInfo", "mainTriggerScript");
un::Fd wiAnim("weaponInfo", "animSpeed");
un::Fd wiAnimTired("weaponInfo", "animTiredSpeed");
un::Fn wiGetDamage("weaponInfo", "get_WeaponDamage", 0);
un::Fd psBlock("PlayerStats", "blockDamagePercent");
un::Fd adDamage("ArrowDamage", "damage");
un::Fd cbAmmo("crossbowController", "_ammoId");
un::Fd cbBolt("crossbowController", "_boltProjectile");
un::Fd bcAmmo("TheForest.Items.World.BowController", "_ammoItemId");
un::Fd bcReArm("TheForest.Items.World.BowController", "_reArmDelay");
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
un::Fd aiMale("mutantAI", "male");
un::Fd aiFemale("mutantAI", "female");
un::Fn pheCreate("PlayerHitEnemy", "Create", {"Bolt.GlobalTargets"});
un::Fn pheTarget("PlayerHitEnemy", "set_Target", 1);
un::Fn pheHit("PlayerHitEnemy", "set_Hit", 1);
un::Fn pheDir("PlayerHitEnemy", "set_getAttackDirection", 1);
un::Fn pheType("PlayerHitEnemy", "set_getAttackerType", 1);
un::Fn pheCombo("PlayerHitEnemy", "set_getCombo", 1);
un::Fn evSend("Bolt.Event", "Send", 0);

const float kOneHit = 10000.0f;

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

std::unordered_map<int, int> keep;
double nextTop = 0;

tf::Scaled reloadS, chargeS, reArmS, blockS;

struct Swing {
    un::Hold fsm, notTired, tired;
    bool written = false;
    double nextLookup = 0, nextSend = 0;
} swing;

struct Melee {
    un::Hold main;
    bool held = false;
    float base = 0, written = 0;
} melee;

struct Arrow {
    un::Hold obj;
    int base = 0, written = 0;
};
std::vector<Arrow> arrows;
std::unordered_set<int> scannedAmmo;
un::Hold scannedBolt;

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

std::vector<int> AmmoIds() {
    std::vector<int> ids = gear.ammo;
    auto add = [&](int id) {
        if (id > 0 && std::find(ids.begin(), ids.end(), id) == ids.end()) ids.push_back(id);
    };
    Object* bow = gear.bow.get();
    if (un::Alive(bow)) add(bcAmmo.Get<int>(bow, 0));
    Object* cross = gear.crossbow.get();
    if (un::Alive(cross)) add(cbAmmo.Get<int>(cross, 0));
    return ids;
}

bool AddAmmo(Object* inv, int id, int amount) {
    if (!inv || !invAdd.ok() || amount <= 0) return false;
    uint8_t yes = 1, no = 0;
    if (invWoosh.ok()) invWoosh.Call(inv, {&yes});
    bool ok = false;
    Object* r = invAdd.Call(inv, {&id, &amount, &yes, &no, nullptr}, &ok);
    return ok && mono::Result<uint8_t>(r, 0) != 0;
}

void Ammo(const Ctx& c) {
    if (!c.on("unlimited_ammo") || c.w->dead) {
        keep.clear();
        return;
    }
    if (c.now < nextTop || !invAmount.ok()) return;
    nextTop = c.now + 0.1;
    Object* inv = c.w->inventory;
    for (int id : AmmoIds()) {
        uint8_t no = 0;
        int n = invAmount.Val<int>(inv, {&id, &no}, -1);
        if (n < 0) continue;
        auto it = keep.find(id);
        if (it == keep.end()) {
            keep[id] = std::max(n, 1);
            if (n < 1) AddAmmo(inv, id, 1);
            continue;
        }
        if (n > it->second) it->second = n;
        else if (n < it->second) AddAmmo(inv, id, it->second - n);
    }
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
    WriteSwing(fsm, wiAnim.Get<float>(h->weapon, 0.0f), wiAnimTired.Get<float>(h->weapon, 0.0f), now, true);
}

void FireRate(const Ctx& c, const Held& h) {
    float mult = std::clamp(c.value("fire_rate", 1.0f), 1.0f, 5.0f);
    bool on = mult > 1.001f && !c.w->dead;
    float inv = on ? 1.0f / mult : 1.0f;
    tf::Scale(on ? h.item : nullptr, itReload, inv, reloadS);
    tf::Scale(on ? h.item : nullptr, itCharge, inv, chargeS);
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

void ReleaseMelee() {
    if (!melee.held) return;
    Object* main = melee.main.get();
    if (un::Alive(main) && wiDamage.Get<float>(main) == melee.written) wiDamage.Set<float>(main, melee.base);
    melee.main.reset();
    melee.held = false;
}

void MeleeDamage(const Held& h, bool on, float mult, bool oneHit) {
    Object* main = h.weapon ? tf::FieldObj(h.weapon, wiMain) : nullptr;
    if (melee.held && (melee.main.get() != main || !on)) ReleaseMelee();
    if (!on || !main || !wiGetDamage.ok()) return;
    float base = wiGetDamage.Val<float>(h.weapon, {}, 0.0f);
    if (!(base > 0.0f) || !std::isfinite(base)) return;
    float want = oneHit ? kOneHit : std::min(base * mult, 100000.0f);
    if (wiDamage.Get<float>(main) != want) wiDamage.Set<float>(main, want);
    if (!melee.held) melee.main.set(main);
    melee.held = true;
    melee.base = base;
    melee.written = want;
}

void AddArrowComps(Object* root) {
    un::Class* c = Cls("ArrowDamage");
    if (!un::Alive(root) || !c) return;
    for (Object* comp : un::ComponentsInChildren(root, c, true)) {
        bool seen = false;
        for (const Arrow& a : arrows)
            if (a.obj.get() == comp) seen = true;
        if (seen || arrows.size() >= 64) continue;
        Arrow a;
        a.obj.set(comp);
        a.base = adDamage.Get<int>(comp, 0);
        a.written = a.base;
        arrows.push_back(std::move(a));
    }
}

void CollectArrows() {
    for (int id : AmmoIds()) {
        if (!scannedAmmo.insert(id).second) continue;
        if (!dbValid.ok() || !dbById.ok() || !dbValid.Bool(nullptr, {&id})) continue;
        Object* item = dbById.Call(nullptr, {&id});
        Object* prefabs = item ? itPrefabs.Ref(item) : nullptr;
        if (!prefabs) continue;
        AddArrowComps(ipDefault.Ref(prefabs));
        for (Object* pp : un::ArrayItems(ipList.Ref(prefabs)))
            if (pp) AddArrowComps(ppPrefab.Ref(pp));
    }
    Object* cross = gear.crossbow.get();
    if (un::Alive(cross)) {
        Object* bolt = cbBolt.Ref(cross);
        if (un::Alive(bolt) && scannedBolt.get() != bolt) {
            scannedBolt.set(bolt);
            AddArrowComps(bolt);
        }
    }
}

void ReleaseArrows() {
    for (Arrow& a : arrows) {
        Object* o = a.obj.get();
        if (un::Alive(o) && adDamage.Get<int>(o, 0) == a.written) adDamage.Set<int>(o, a.base);
    }
    arrows.clear();
    scannedAmmo.clear();
    scannedBolt.reset();
}

void RangedDamage(bool on, float mult, bool oneHit) {
    if (!on) {
        if (!arrows.empty()) ReleaseArrows();
        return;
    }
    CollectArrows();
    for (Arrow& a : arrows) {
        Object* o = a.obj.get();
        if (!un::Alive(o)) continue;
        int cur = adDamage.Get<int>(o, 0);
        if (cur != a.written) a.base = cur;
        double want = oneHit ? (double)kOneHit : std::min((double)a.base * mult, 100000.0);
        int w = std::max(a.base, (int)want);
        if (cur != w) adDamage.Set<int>(o, w);
        a.written = w;
    }
}

void Damage(const Ctx& c, const Held& h) {
    float mult = std::clamp(c.value("weapon_damage", 1.0f), 1.0f, 1000.0f);
    bool oneHit = c.on("one_hit_kill");
    bool on = (oneHit || mult > 1.001f) && !c.w->dead;
    MeleeDamage(h, on, mult, oneHit);
    RangedDamage(on, mult, oneHit);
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
    std::unordered_set<Object*> seen;
    auto scan = [&](un::Fd& list) {
        for (Object* go : un::ListItems(list.Ref(mc))) {
            if (!un::Alive(go) || !seen.insert(go).second || !un::ActiveInHierarchy(go)) continue;
            float d = un::Dist(un::Position(go), me);
            if (!(d <= range)) continue;
            if (!c.guest() && Dead(EnemyHealthOf(go))) continue;
            found.push_back({d, go});
        }
    };
    if (c.guest()) scan(mcNet);
    else
        for (un::Fd& list : mcLists) scan(list);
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
    int hit = (int)kOneHit, zero = 0;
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

void ReleaseAll(const Held* h, double now) {
    keep.clear();
    tf::Unscale(reloadS, itReload);
    tf::Unscale(chargeS, itCharge);
    tf::Unscale(reArmS, bcReArm);
    tf::Unscale(blockS, psBlock);
    ReleaseSwing(h, now);
    ReleaseMelee();
    ReleaseArrows();
    ReleaseInvis();
    targets.clear();
    gear = Gear();
}

}

bool Resolve() { return invSlots.ok() && wiDamage.ok(); }

bool Supported(const std::string& id) {
    static const char* const rows[] = {"unlimited_ammo", "no_reload",   "fire_rate",          "weapon_damage",      "one_hit_kill",
                                       "block_every_hit", "enemy_range", "kill_in_range",      "dismember_in_range", "knockdown_in_range",
                                       "invisibility"};
    for (const char* r : rows)
        if (id == r) return true;
    return false;
}

bool HostOnly(const std::string& id) { return id == "dismember_in_range" || id == "knockdown_in_range" || id == "invisibility"; }

bool SoloOnly(const std::string&) { return false; }

bool GameFlag(const std::string&) { return false; }

void Tick(const Ctx& c) {
    if (!c.ready()) {
        ReleaseAll(nullptr, c.now);
        return;
    }
    Held h = ReadHeld(*c.w);
    ReadGear(h);
    Ammo(c);
    NoReload(c);
    FireRate(c, h);
    Damage(c, h);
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
