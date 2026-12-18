#include "ingame/groups.h"
#include <algorithm>
#include <cmath>
#include <deque>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace tfmore {

namespace {

using tf::Ctx;
using tf::Object;
using un::Quat;
using un::Vec3;

const char* const kInv = "TheForest.Items.Inventory.PlayerInventory";
const char* const kLP = "TheForest.Utils.LocalPlayer";
const char* const kKat = "KeepAboveTerrain";
const char* const kLic = "TheForest.Items.World.LightableItemController";
const char* const kSuit = "CustomActiveValueGreebleSuitcase";
const char* const kCrane = "TheForest.Buildings.World.CraneTrigger";

un::Fd psSanity("PlayerStats", "Sanity");
un::Fd sanCur("PlayerStats/SanityData", "CurrentSanity");
un::Fd psStrength("PlayerStats", "PhysicalStrength");
un::Fd strCur("PlayerStats/PhysicalStrengthData", "CurrentStrength");
un::Fd strMax("PlayerStats/PhysicalStrengthData", "MaxStrength");
un::Fd wCur("PlayerStats/PhysicalStrengthData", "CurrentWeight");
un::Fd wBase("PlayerStats/PhysicalStrengthData", "BaseWeight");
un::Fd psDead("PlayerStats", "Dead");
un::Fn psHit("PlayerStats", "Hit", 3);
un::Fn psHealed("PlayerStats", "HealedMp", 0);
un::Fn psSleep("PlayerStats", "GoToSleep", 0);
un::Fn psSave("PlayerStats", "JustSave", 0);

un::Fd chGodMode("Cheats", "GodMode");
un::Fd chNoSurvival("Cheats", "NoSurvival");
un::Fd chConsole("Cheats", "DebugConsole");
un::Fd dcInstance("TheForest.DebugConsole", "Instance");

un::Fn invView(kInv, "get_CurrentView", 0);
un::Fn invAdd(kInv, "AddItem", {"System.Int32", "System.Int32", "System.Boolean", "System.Boolean", "TheForest.Items.Inventory.ItemProperties"});
un::Fn invWoosh(kInv, "set_SkipNextAddItemWoosh", 1);
un::Fn invAmountNF(kInv, "AmountOfNF", 2);
un::Fn invOwns(kInv, "Owns", 2);
un::Fn invGetFilter(kInv, "get_ItemFilter", 0);
un::Fn invSetFilter(kInv, "set_ItemFilter", 1);
un::Fn invLogs(kInv, "get_Logs", 0);
un::Fn invDefaultLight(kInv, "get_DefaultLight", 0);
un::Fn invSetLastLight(kInv, "set_LastLight", 1);
un::Fn invTurnOnLast(kInv, "TurnOnLastLight", 0);
un::Fd invPossessed(kInv, "_possessedItems");
un::Fd iiId("TheForest.Items.Inventory.InventoryItem", "_itemId");
un::Fn filterCtor("TheForest.Items.Inventory.InventoryItemFilter_Unlimited", ".ctor", 0);
un::Fd lcHack("TheForest.Items.Special.LogControler", "_infiniteLogHack");
un::Fd lcItemId("TheForest.Items.Special.LogControler", "_logItemId");
un::Fd lcBusy("TheForest.Items.Special.LighterControler", "IsBusy");
un::Fn lcReallyActive("TheForest.Items.Special.LighterControler", "get_IsReallyActive", 0);

un::Fd licLit(kLic, "isLit");
un::Fd licActive(kLic, "isActive");
un::Fn licLighting(kLic, "get_isLighting", 0);
un::Fn licSetLighting(kLic, "set_isLighting", 1);
un::Fn mbCancelInvoke("UnityEngine.MonoBehaviour", "CancelInvoke", {"System.String"});
un::Fn mbInvoke("UnityEngine.MonoBehaviour", "Invoke", {"System.String", "System.Single"});
un::Fn mbStart("UnityEngine.MonoBehaviour", "StartCoroutine", {"System.Collections.IEnumerator"});
un::Fn goSend("UnityEngine.GameObject", "SendMessage", {"System.String"});

un::Fd lpGameObject(kLP, "GameObject");
un::Fd lpSpecialItems(kLP, "SpecialItems");
un::Fd lpCreate(kLP, "Create");
un::Fd lpIeo(kLP, "ImageEffectOptimizer");
un::Fd lpCamFollow(kLP, "CamFollowHead");
un::Fd lpCamRot(kLP, "CamRotator");
un::Fd lpMainRot(kLP, "MainRotator");
un::Fd lpFp(kLP, "FpCharacter");
un::Fd lpMainCamTr(kLP, "MainCamTr");
un::Fd lpSavedData(kLP, "SavedData");
un::Fn lpInCaves(kLP, "get_IsInCaves", 0);
un::Fd sdLowSanity("TheForest.Utils.LocalPlayer/SavedDataFields", "ReachedLowSanityThreshold");
un::Fn bdSetValue("TheForest.Player.Data.BoolData", "SetValue", 1);

un::Fn inAxis("TheForest.Utils.Input", "GetAxis", {"System.String"});
un::Fn inButton("TheForest.Utils.Input", "GetButton", {"System.String"});
std::unordered_map<std::string, un::Hold> inputNames;

Object* InputName(const char* name) {
    un::Hold& h = inputNames[name];
    if (!h.get()) h.set(mono::NewString(name));
    return h.get();
}
un::Fn trLocalPos("UnityEngine.Transform", "get_localPosition", 0);
un::Fn trLocalRot("UnityEngine.Transform", "get_localRotation", 0);
un::Fn resFindAll("UnityEngine.Resources", "FindObjectsOfTypeAll", {"System.Type"});
un::Fn goScene("UnityEngine.GameObject", "get_scene", 0);

un::Fd crMode("TheForest.Buildings.Creation.Create", "CreateMode");
un::Fn crPlacer("TheForest.Buildings.Creation.Create", "get_BuildingPlacer", 0);
un::Fd katIgnore(kKat, "<IgnoreLookAtCollision>k__BackingField");
un::Fd katMaxHeight(kKat, "maxBuildingHeight");
un::Fd katMaxAir(kKat, "maxAirBorneHeight");
un::Fd katClearInternal(kKat, "_clearInternal");
un::Fd katClearDynamic(kKat, "_clearDynamicBuilding");
un::Fd katClearSmall(kKat, "_clearSmallStructures");
un::Fn katSetClear(kKat, "set_ClearOfCollision", 1);
un::Fd gaMaxSize("TheForest.Buildings.Creation.GardenArchitect", "_maxSize");

un::Fd scTracker("TheForest.Utils.Scene", "SceneTracker");
un::Fd scGreeble("TheForest.Utils.Scene", "GreebleZonesManager");
un::Fd stMaxLogs("sceneTracker", "maxSpawnedLogs");
un::Fd ieoBlur("ImageEffectOptimizer", "waterBlur");
un::Fd ieoCeto("ImageEffectOptimizer", "waterBlurCeto");
un::Fd exRadius("Explode", "radius");
un::Fd f2Max("Fire2", "FuelMax");
un::Fn f2Lit("Fire2", "get_Lit", 0);
un::Fn f2GetFuel("Fire2", "get_Fuel", 0);
un::Fn f2SetFuel("Fire2", "set_Fuel", 1);
un::Fn f2Light("Fire2", "Action_LightFire", 0);
un::Fd fLit("Fire", "Lit");
un::Fd fFuel("Fire", "Fuel");
un::Fd clDay("Clock", "Day");
un::Fn gsGameType("TheForest.Utils.GameSetup", "SetGameType", 1);
un::Fn gsDifficulty("TheForest.Utils.GameSetup", "SetDifficulty", 1);

un::Fn bhHp("TheForest.Buildings.World.BuildingHealth", "get_Hp", 0);
un::Fn bhHitReal("TheForest.Buildings.World.BuildingHealth", "LocalizedHitReal", 1);
un::Fd chunkHp("TheForest.Buildings.World.BuildingHealthChunk", "_hp");
un::Fn chunkHitReal("TheForest.Buildings.World.BuildingHealthChunk", "LocalizedHitReal", 1);
un::Fd brTarget("TheForest.Buildings.World.BuildingRepair", "_target");
un::Fn repAdd("TheForest.Buildings.Interfaces.IRepairableStructure", "AddRepairMaterial", 1);
un::Fn repLogs("TheForest.Buildings.Interfaces.IRepairableStructure", "CalcMissingRepairLogs", 0);
un::Fn repMats("TheForest.Buildings.Interfaces.IRepairableStructure", "CalcMissingRepairMaterial", 0);
un::Fn csCancel("TheForest.Buildings.Creation.Craft_Structure", "CancelBlueprint", 0);
un::Fn ctTryMove(kCrane, "TryMove", 1);
un::Fn ctTryMoveMp(kCrane, "TryMoveMp", 2);
un::Fd ctPlatform(kCrane, "_platformTr");
un::Fd lhLogs("LogHolder", "Logs");
un::Fd lhRender("LogHolder", "LogRender");
un::Fn lhRefresh("LogHolder", "RefreshMassAndDrag", 0);
un::Fd ihItems("ItemHolder", "Items");
un::Fd ihRender("ItemHolder", "ItemsRender");
un::Fn wsAdd("TheForest.Buildings.World.WaterSource", "AddWater", 1);
un::Fn tsAdd("TheForest.Buildings.World.TreesapSource", "AddTreesap", 1);

un::Fn thExplosion("TreeHealth", "Explosion", 1);
un::Fn stumpHit("ExplodeTreeStump", "LocalizedHit", 1);
un::Fn bushCut("BushDamage", "CutDown", 0);
un::Fn bush2Cut("CutBush2", "CutDown", 0);
un::Fn saplingCut("CutSappling", "CutDown", 0);
un::Fn crateHit("BreakCrate", "Hit", 1);
un::Fn suitOpen("SuitCase", "Open", 0);
un::Fd suitInterior("SuitCase", "Interior");
un::Fn trapRestore("ResetTraps", "RestoreSafe", 0);
un::Fd csInit(kSuit, "_initializing");
un::Fd csLid(kSuit, "_lid");
un::Fd csLidRot(kSuit, "LidDefaultRotation");
un::Fd csInterior(kSuit, "_interior");
un::Fd csTrigger(kSuit, "_trigger");
un::Fd csPickup(kSuit, "_pickup");
un::Fn csRoutine(kSuit, "OnEnableRoutine", 0);
un::Fn csUpdate(kSuit, "UpdateGreebleData", 0);
un::Fn gzRefresh("GreebleZone", "Refresh", 0);
un::Fn gzmRefresh("GreebleZonesManager", "RefreshGreebleZones", 0);

un::Fn ebEntity("Bolt.EntityBehaviour", "get_entity", 0);
un::Fn evSend("Bolt.Event", "Send", 0);
un::Fn flCreate("FireLightEvent", "Create", {"Bolt.GlobalTargets"});
un::Fn flTarget("FireLightEvent", "set_Target", 1);
un::Fn rtCreate("ResetTrap", "Create", {"Bolt.GlobalTargets"});
un::Fn rtTarget("ResetTrap", "set_TargetTrap", 1);
un::Fn hoCreate("ItemHolderAddItem", "Create", {"Bolt.GlobalTargets"});
un::Fn hoTarget("ItemHolderAddItem", "set_Target", 1);

const int kW = 119, kA = 97, kS = 115, kD = 100, kSpace = 32, kLeftShift = 304, kLeftCtrl = 306;
const int kMaxLogs = 1000;
const size_t kMaxJobs = 600;

struct HitData {
    Vec3 pos;
    float damage = 0.0f;
    float distort = 1.0f;
};

struct IntKeep {
    un::Hold obj;
    int base = 0, written = 0;
    bool held = false;
};

struct Off {
    un::Hold obj;
    bool held = false;
    bool base = false;
};

struct Keep {
    int keep = 0;
    double since = 0, retry = 0;
    int fails = 0;
};

struct Watch {
    un::Hold obj;
    bool chunk = false;
    float last = 0.0f;
};

struct Best {
    un::Hold obj;
    float fuel = 0.0f;
};

enum class Kind {
    Tree, Stump, Bush, BushLocal, SaplingLocal, Crate, Suitcase, Fire, Trap, RepairLog, RepairMat, Cancel,
    HolderEvent, LogLocal, ItemLocal, Water, Sap, SuitReset, Greeble
};

struct Job {
    Kind kind = Kind::Tree;
    un::Hold obj;
};

struct FreeCam {
    bool on = false;
    un::Hold cam;
    Vec3 localPos;
    Quat localRot;
    Off beh[4];
    Vec3 pos;
    float yaw = 0.0f, pitch = 0.0f;
} fc;

struct Crane {
    un::Hold trig;
    bool active = false;
    double until = 0, nextSend = 0, checkAt = 0;
    float sign = 1.0f;
    float lastGap = 0.0f;
    bool grabbed = false;
} crane;

tf::Scaled strS, weightS, heightS, airS;
tf::Flag ignoreFlag, logFlag, survivalFlag, consoleFlag;
IntKeep logsKeep;
Off blurOff, cetoOff;

un::Hold filterObj, filterInv;
bool filterSet = false;
bool logGiven = false;

std::unordered_map<int, Keep> keeps;
un::Hold keepInv;
double nextKeep = 0;

std::vector<tf::Scaled> gardenS;
double nextGarden = 0;

std::unordered_map<Object*, Watch> watched;
double nextWatchScan = 0, nextWatchCheck = 0, lastAttack = -100.0;

std::unordered_map<Object*, Best> fireBest;
double nextFire = 0;

std::vector<tf::Scaled> exS;
std::unordered_set<Object*> exSeen;
double nextExScan = 0, nextExApply = 0;

double nextLighter = 0;

un::Hold consoleGo;

std::deque<Job> jobs;
double nextJob = 0;

double saveAt = 0;

un::Class* Cls(const char* name) {
    static std::unordered_map<std::string, un::Class*> cache;
    auto it = cache.find(name);
    if (it != cache.end()) return it->second;
    un::Class* c = un::Cls(name);
    cache[name] = c;
    return c;
}

Object* Live(Object* o) { return un::Alive(o) ? o : nullptr; }

Object* StaticObj(un::Fd& f) { return Live(f.Static()); }

int View(Object* inv) {
    if (!inv || !invView.ok()) return 2;
    return invView.Val<int>(inv, {}, 2);
}

bool Solo(const Ctx& c) { return !c.guest() && !c.host(); }

float Radius(const Ctx& c) { return std::clamp(c.value("area_radius", 25.0f), 2.0f, 150.0f); }

bool AddItem(Object* inv, int id, int amount) {
    if (!inv || !invAdd.ok() || amount <= 0) return false;
    uint8_t yes = 1, no = 0;
    if (invWoosh.ok()) invWoosh.Call(inv, {&yes});
    bool ok = false;
    Object* r = invAdd.Call(inv, {&id, &amount, &yes, &no, nullptr}, &ok);
    bool added = ok && mono::Result<uint8_t>(r, 0) != 0;
    if (invWoosh.ok()) invWoosh.Call(inv, {&no});
    return added;
}

Object* EntityOf(Object* beh) {
    if (!beh || !ebEntity.ok()) return nullptr;
    return Live(ebEntity.Call(beh));
}

bool SendEvent(un::Fn& create, un::Fn& setter, Object* entity) {
    if (!entity || !create.ok() || !setter.ok() || !evSend.ok()) return false;
    uint8_t onlyServer = 6;
    Object* ev = create.Call(nullptr, {&onlyServer});
    if (!ev) return false;
    setter.Call(ev, {entity});
    evSend.Call(ev);
    return true;
}

void Send(Object* go, const char* message) {
    if (go && goSend.ok()) goSend.Call(go, {mono::NewString(message)});
}

void KeepOff(Object* o, bool on, Off& s) {
    if (s.held && (!on || s.obj.get() != o)) {
        Object* old = s.obj.get();
        if (s.base && un::Alive(old) && !un::Enabled(old)) un::SetEnabled(old, true);
        s.obj.reset();
        s.held = false;
    }
    if (!on || !un::Alive(o)) return;
    bool cur = un::Enabled(o);
    if (!s.held) {
        s.held = true;
        s.obj.set(o);
        s.base = cur;
    } else if (cur) {
        s.base = true;
    }
    if (cur) un::SetEnabled(o, false);
}

void Sanity(const Ctx& c, bool on) {
    if (!on) return;
    Object* s = tf::FieldObj(c.w->stats, psSanity);
    if (s && sanCur.ok() && sanCur.Get<float>(s, 100.0f) < 100.0f) sanCur.Set<float>(s, 100.0f);
}

void Strength(const Ctx& c, bool on) {
    Object* s = on ? tf::FieldObj(c.w->stats, psStrength) : nullptr;
    float mx = s ? strMax.Get<float>(s, 0.0f) : 0.0f;
    float base = s ? wBase.Get<float>(s, 0.0f) : 0.0f;
    bool good = s && mx > 0.0f && std::isfinite(mx) && base > 0.0f && std::isfinite(base);
    tf::Force(good ? s : nullptr, strCur, mx, on && good, strS);
    tf::Force(good ? s : nullptr, wCur, base, on && good, weightS);
}

void DropFilter() {
    Object* inv = filterInv.get();
    Object* mine = filterObj.get();
    if (filterSet && un::Alive(inv) && mine && invGetFilter.ok() && invSetFilter.ok() && invGetFilter.Call(inv) == mine)
        invSetFilter.Call(inv, {nullptr});
    filterInv.reset();
    filterSet = false;
}

void ItemHack(const Ctx& c, bool on) {
    Object* inv = on ? c.w->inventory : nullptr;
    if (filterSet && filterInv.get() != inv) DropFilter();
    if (!inv || !invGetFilter.ok() || !invSetFilter.ok()) return;
    if (!filterObj.held()) {
        un::Class* fcls = Cls("TheForest.Items.Inventory.InventoryItemFilter_Unlimited");
        Object* f = fcls ? mono::New(fcls) : nullptr;
        if (!f || !filterCtor.ok()) return;
        bool ok = false;
        filterCtor.Call(f, {}, &ok);
        if (!ok) return;
        filterObj.set(f);
    }
    Object* mine = filterObj.get();
    Object* cur = invGetFilter.Call(inv);
    if (cur == mine) {
        filterSet = true;
        if (!filterInv.held()) filterInv.set(inv);
        return;
    }
    if (cur) return;
    invSetFilter.Call(inv, {mine});
    filterInv.set(inv);
    filterSet = true;
}

void LogHack(const Ctx& c, bool on) {
    Object* logs = on && c.w->inventory && invLogs.ok() ? Live(invLogs.Call(c.w->inventory)) : nullptr;
    tf::SetFlag(logs, lcHack, true, on && logs, logFlag);
    if (!on) {
        logGiven = false;
        return;
    }
    if (!logs || logGiven || c.w->dead || View(c.w->inventory) != 2) return;
    logGiven = true;
    int id = lcItemId.Get<int>(logs, 0);
    uint8_t no = 0;
    if (id > 0 && invOwns.ok() && !invOwns.Bool(c.w->inventory, {&id, &no})) AddItem(c.w->inventory, id, 1);
}

void NoConsume(const Ctx& c, bool on) {
    Object* inv = on && !c.w->dead ? c.w->inventory : nullptr;
    if (!inv) {
        keeps.clear();
        keepInv.reset();
        return;
    }
    if (keepInv.get() != inv) {
        keeps.clear();
        keepInv.set(inv);
    }
    if (c.now < nextKeep || !invAmountNF.ok()) return;
    nextKeep = c.now + 0.25;
    bool world = View(inv) == 2;
    std::vector<int> ids;
    std::unordered_set<int> seen;
    for (Object* it : un::ListItems(tf::FieldObj(inv, invPossessed))) {
        if (ids.size() >= 400) break;
        int id = it ? iiId.Get<int>(it, 0) : 0;
        if (id > 0 && seen.insert(id).second) ids.push_back(id);
    }
    for (const auto& kv : keeps)
        if (ids.size() < 800 && seen.insert(kv.first).second) ids.push_back(kv.first);
    uint8_t no = 0;
    for (int id : ids) {
        int have = invAmountNF.Val<int>(inv, {&id, &no}, -1);
        if (have < 0) continue;
        auto it = keeps.find(id);
        if (it == keeps.end()) {
            if (keeps.size() < 400) keeps[id].keep = have;
            continue;
        }
        Keep& k = it->second;
        if (have >= k.keep) {
            k.keep = have;
            k.since = 0;
            continue;
        }
        if (!world) {
            k.since = 0;
            continue;
        }
        if (k.since == 0) {
            k.since = c.now;
            continue;
        }
        if (c.now - k.since < 1.5 || c.now < k.retry) continue;
        if (AddItem(inv, id, k.keep - have)) {
            k.since = 0;
            k.fails = 0;
        } else {
            k.retry = c.now + 2.0;
            if (++k.fails >= 3) {
                k.keep = have;
                k.fails = 0;
                k.since = 0;
            }
        }
    }
}

void Placer(const Ctx& c, bool anywhere, bool height) {
    Object* create = anywhere || height ? StaticObj(lpCreate) : nullptr;
    Object* placer = create && crPlacer.ok() ? Live(crPlacer.Call(create)) : nullptr;
    bool mode = create && crMode.Get<uint8_t>(create, 0) != 0;
    tf::SetFlag(placer, katIgnore, true, anywhere && placer, ignoreFlag);
    if (anywhere && placer && mode) {
        katClearInternal.Set<uint8_t>(placer, 1);
        katClearDynamic.Set<uint8_t>(placer, 1);
        katClearSmall.Set<uint8_t>(placer, 1);
        uint8_t yes = 1;
        if (katSetClear.ok()) katSetClear.Call(placer, {&yes});
    }
    tf::Force(placer, katMaxHeight, 5000.0f, height && placer, heightS);
    tf::Force(placer, katMaxAir, 5000.0f, height && placer, airS);
    (void)c;
}

void Garden(const Ctx& c, bool on) {
    if (!on) {
        for (auto& s : gardenS) tf::Unscale(s, gaMaxSize);
        gardenS.clear();
        return;
    }
    if (c.now < nextGarden) return;
    nextGarden = c.now + 0.5;
    for (auto& s : gardenS) {
        Object* o = s.obj.get();
        if (un::Alive(o)) tf::Force(o, gaMaxSize, 200.0f, true, s);
    }
    gardenS.erase(std::remove_if(gardenS.begin(), gardenS.end(), [](tf::Scaled& s) { return !un::Alive(s.obj.get()); }),
                  gardenS.end());
    Object* create = StaticObj(lpCreate);
    if (!create || crMode.Get<uint8_t>(create, 0) == 0) return;
    un::Class* t = Cls("TheForest.Buildings.Creation.GardenArchitect");
    if (!t) return;
    for (Object* g : un::FindAll(t)) {
        if (gardenS.size() >= 16) break;
        if (!un::Alive(g)) continue;
        bool known = false;
        for (auto& s : gardenS)
            if (s.obj.get() == g) known = true;
        if (known) continue;
        gardenS.emplace_back();
        tf::Force(g, gaMaxSize, 200.0f, true, gardenS.back());
    }
}

void InstantDestroy(const Ctx& c, bool on) {
    if (!on || c.guest() || c.w->dead) {
        watched.clear();
        return;
    }
    if (!c.menuOpen && !c.typing && inButton.ok() && inButton.Bool(nullptr, {InputName("Fire1")})) lastAttack = c.now;
    if (c.now >= nextWatchScan) {
        nextWatchScan = c.now + 1.5;
        for (auto it = watched.begin(); it != watched.end();) {
            Object* o = it->second.obj.get();
            if (!un::Alive(o) || un::Dist(un::Position(o), c.w->pos) > 30.0f) it = watched.erase(it);
            else ++it;
        }
        const char* names[2] = {"TheForest.Buildings.World.BuildingHealth", "TheForest.Buildings.World.BuildingHealthChunk"};
        for (int k = 0; k < 2; ++k) {
            un::Class* t = Cls(names[k]);
            if (!t) continue;
            for (Object* o : un::FindAll(t)) {
                if (watched.size() >= 160) break;
                if (!un::Alive(o) || watched.count(o)) continue;
                if (un::Dist(un::Position(o), c.w->pos) > 25.0f) continue;
                Watch w;
                w.obj.set(o);
                w.chunk = k == 1;
                w.last = w.chunk ? chunkHp.Get<float>(o, 0.0f) : bhHp.Val<float>(o, {}, 0.0f);
                watched.emplace(o, std::move(w));
            }
        }
    }
    if (c.now < nextWatchCheck) return;
    nextWatchCheck = c.now + 0.05;
    bool attacking = c.now - lastAttack < 0.6;
    for (auto it = watched.begin(); it != watched.end();) {
        Watch& w = it->second;
        Object* o = w.obj.get();
        if (!un::Alive(o)) {
            it = watched.erase(it);
            continue;
        }
        float hp = w.chunk ? chunkHp.Get<float>(o, w.last) : bhHp.Val<float>(o, {}, w.last);
        bool hit = std::isfinite(hp) && hp < w.last - 0.001f && hp > 0.0f;
        w.last = hp;
        Vec3 at = un::Position(o);
        Vec3 to = un::Sub(at, c.w->camPos);
        float dist = un::Len(to);
        bool facing = dist < 8.0f && (dist < 1.5f || un::Dot(un::Mul(to, 1.0f / dist), c.w->camForward) > 0.5f);
        if (hit && attacking && facing) {
            HitData hd;
            hd.pos = at;
            hd.damage = 100000.0f;
            hd.distort = 1.0f;
            un::Fn& f = w.chunk ? chunkHitReal : bhHitReal;
            if (f.ok()) f.Call(o, {&hd});
            it = watched.erase(it);
            continue;
        }
        ++it;
    }
}

void SpawnedLogs(const Ctx& c, bool on) {
    Object* st = on && !c.guest() ? StaticObj(scTracker) : nullptr;
    if (logsKeep.held && (!st || logsKeep.obj.get() != st)) {
        Object* o = logsKeep.obj.get();
        if (un::Alive(o) && stMaxLogs.Get<int>(o, 0) == logsKeep.written) stMaxLogs.Set<int>(o, logsKeep.base);
        logsKeep.obj.reset();
        logsKeep.held = false;
    }
    if (!st || !stMaxLogs.ok()) return;
    int cur = stMaxLogs.Get<int>(st, 0);
    if (!logsKeep.held) {
        logsKeep.held = true;
        logsKeep.obj.set(st);
        logsKeep.base = cur;
    } else if (cur != logsKeep.written) {
        logsKeep.base = cur;
    }
    if (cur < kMaxLogs) stMaxLogs.Set<int>(st, kMaxLogs);
    logsKeep.written = stMaxLogs.Get<int>(st, 0);
}

void Blur(const Ctx& c, bool on) {
    Object* ieo = on ? StaticObj(lpIeo) : nullptr;
    KeepOff(ieo ? tf::FieldObj(ieo, ieoBlur) : nullptr, on && ieo, blurOff);
    KeepOff(ieo ? tf::FieldObj(ieo, ieoCeto) : nullptr, on && ieo, cetoOff);
    (void)c;
}

void InfiniteFire(const Ctx& c, bool on) {
    if (!on || c.guest()) {
        fireBest.clear();
        return;
    }
    if (c.now < nextFire) return;
    nextFire = c.now + 1.0;
    if (un::Class* t = Cls("Fire2")) {
        int n = 0;
        for (Object* f : un::FindAll(t)) {
            if (++n > 200) break;
            if (!un::Alive(f) || !f2Lit.ok() || !f2Lit.Bool(f)) continue;
            float mx = f2Max.Get<float>(f, 0.0f);
            if (!(mx > 0.0f) || !std::isfinite(mx) || !f2GetFuel.ok() || !f2SetFuel.ok()) continue;
            float cur = f2GetFuel.Val<float>(f, {}, mx);
            if (cur < mx * 0.98f) f2SetFuel.Call(f, {&mx});
        }
    }
    if (un::Class* t = Cls("Fire")) {
        int n = 0;
        for (Object* f : un::FindAll(t)) {
            if (++n > 200) break;
            if (!un::Alive(f) || !fLit.ok() || !fFuel.ok() || !fLit.Get<uint8_t>(f, 0)) continue;
            float cur = fFuel.Get<float>(f, 0.0f);
            auto it = fireBest.find(f);
            if (it == fireBest.end()) {
                if (fireBest.size() >= 128) continue;
                Best b;
                b.obj.set(f);
                b.fuel = cur;
                fireBest.emplace(f, std::move(b));
                continue;
            }
            if (cur < it->second.fuel && std::isfinite(it->second.fuel)) fFuel.Set<float>(f, it->second.fuel);
            else it->second.fuel = cur;
        }
    }
    for (auto it = fireBest.begin(); it != fireBest.end();) {
        if (!un::Alive(it->second.obj.get())) it = fireBest.erase(it);
        else ++it;
    }
}

void AutoLighter(const Ctx& c, bool on) {
    if (!on || c.w->dead || c.now < nextLighter) return;
    nextLighter = c.now + 0.3;
    Object* inv = c.w->inventory;
    if (!inv || View(inv) != 2) return;
    if (lcBusy.ok() && lcBusy.StaticVal<uint8_t>(0)) return;
    un::Class* t = Cls(kLic);
    if (!t || !licLighting.ok() || !licSetLighting.ok()) return;
    int n = 0;
    for (Object* l : un::FindAll(t)) {
        if (++n > 16) break;
        if (!un::Alive(l) || !un::ActiveInHierarchy(l)) continue;
        if (!licActive.Get<uint8_t>(l, 0) || licLit.Get<uint8_t>(l, 1) || licLighting.Bool(l)) continue;
        Object* light = invDefaultLight.ok() ? Live(invDefaultLight.Call(inv)) : nullptr;
        if (light && lcReallyActive.ok() && !lcReallyActive.Bool(light)) {
            if (invSetLastLight.ok()) invSetLastLight.Call(inv, {light});
            if (invTurnOnLast.ok()) invTurnOnLast.Call(inv);
        }
        if (mbCancelInvoke.ok()) mbCancelInvoke.Call(l, {mono::NewString("ResetIsLighting")});
        float delay = 4.0f;
        if (mbInvoke.ok()) mbInvoke.Call(l, {mono::NewString("ResetIsLighting"), &delay});
        uint8_t yes = 1;
        licSetLighting.Call(l, {&yes});
        Send(StaticObj(lpSpecialItems), "LightHeldFire");
        break;
    }
}

bool IsAsset(Object* o) {
    Object* go = un::GameObjectOf(o);
    if (!go) return false;
    if (!goScene.ok()) return !un::ActiveInHierarchy(go);
    return goScene.Val<int>(go, {}, 1) == 0;
}

void Explosions(const Ctx& c, float mult, bool ready) {
    bool on = ready && !c.guest() && mult > 1.001f && std::isfinite(mult);
    if (!on) {
        for (auto& s : exS) tf::Unscale(s, exRadius);
        exS.clear();
        exSeen.clear();
        return;
    }
    if (c.now >= nextExScan && resFindAll.ok()) {
        nextExScan = c.now + 15.0;
        un::Class* t = Cls("Explode");
        Object* type = t ? un::TypeOf(t) : nullptr;
        Object* arr = type ? resFindAll.Call(nullptr, {type}) : nullptr;
        if (arr) {
            for (Object* o : un::ArrayItems(arr)) {
                if (exS.size() >= 256) break;
                if (!un::Alive(o) || exSeen.count(o) || !IsAsset(o)) continue;
                exSeen.insert(o);
                exS.emplace_back();
                tf::Scale(o, exRadius, mult, exS.back());
            }
        }
    }
    if (c.now < nextExApply) return;
    nextExApply = c.now + 0.25;
    for (auto& s : exS) {
        Object* o = s.obj.get();
        if (un::Alive(o)) tf::Scale(o, exRadius, mult, s);
    }
    for (auto it = exS.begin(); it != exS.end();) {
        Object* o = it->obj.get();
        if (!un::Alive(o)) {
            exSeen.erase(o);
            it->obj.reset();
            it = exS.erase(it);
        } else {
            ++it;
        }
    }
}

void FreeCamOff() {
    if (!fc.on) return;
    for (Off& b : fc.beh) {
        Object* o = b.obj.get();
        if (b.base && un::Alive(o) && !un::Enabled(o)) un::SetEnabled(o, true);
        b.obj.reset();
        b.held = false;
    }
    Object* cam = fc.cam.get();
    if (un::Alive(cam)) {
        un::SetLocalPosition(cam, fc.localPos);
        un::SetLocalRotation(cam, fc.localRot);
    }
    fc.cam.reset();
    fc.on = false;
}

float Axis(const char* name) {
    if (!inAxis.ok()) return 0.0f;
    Object* key = InputName(name);
    if (!key) return 0.0f;
    float v = inAxis.Val<float>(nullptr, {key}, 0.0f);
    return std::isfinite(v) ? std::clamp(v, -50.0f, 50.0f) : 0.0f;
}

void FreeCamTick(const Ctx& c, bool want) {
    Object* cam = want ? StaticObj(lpMainCamTr) : nullptr;
    if (!cam || !trLocalPos.ok() || !trLocalRot.ok()) {
        FreeCamOff();
        return;
    }
    if (fc.on && fc.cam.get() != cam) FreeCamOff();
    if (!fc.on) {
        fc.cam.set(cam);
        fc.localPos = trLocalPos.Val<Vec3>(cam, {}, Vec3{});
        fc.localRot = trLocalRot.Val<Quat>(cam, {}, Quat{});
        un::Fd* fds[4] = {&lpCamFollow, &lpCamRot, &lpMainRot, &lpFp};
        for (int i = 0; i < 4; ++i) {
            Object* o = StaticObj(*fds[i]);
            fc.beh[i].obj.set(o);
            fc.beh[i].held = o != nullptr;
            fc.beh[i].base = o && un::Enabled(o);
        }
        fc.pos = un::Position(cam);
        Vec3 f = un::Norm(un::Forward(cam));
        fc.yaw = std::atan2(f.x, f.z) * 57.2957795f;
        fc.pitch = -std::asin(std::clamp(f.y, -1.0f, 1.0f)) * 57.2957795f;
        fc.on = true;
    }
    for (Off& b : fc.beh) {
        Object* o = b.obj.get();
        if (un::Alive(o) && un::Enabled(o)) {
            b.base = true;
            un::SetEnabled(o, false);
        }
    }
    bool input = !c.menuOpen && !c.typing && View(c.w->inventory) == 2;
    if (input) {
        fc.yaw += Axis("Mouse X") * 3.0f;
        fc.pitch = std::clamp(fc.pitch - Axis("Mouse Y") * 3.0f, -89.0f, 89.0f);
        if (!std::isfinite(fc.yaw) || std::fabs(fc.yaw) > 1e6f) fc.yaw = 0.0f;
    }
    float yr = fc.yaw * 0.0174532925f, pr = fc.pitch * 0.0174532925f;
    Vec3 fwd{std::cos(pr) * std::sin(yr), -std::sin(pr), std::cos(pr) * std::cos(yr)};
    Vec3 right{std::cos(yr), 0.0f, -std::sin(yr)};
    Vec3 d{};
    if (input) {
        if (tf::KeyHeld(kW)) d = un::Add(d, fwd);
        if (tf::KeyHeld(kS)) d = un::Sub(d, fwd);
        if (tf::KeyHeld(kD)) d = un::Add(d, right);
        if (tf::KeyHeld(kA)) d = un::Sub(d, right);
        if (tf::KeyHeld(kSpace)) d.y += 1.0f;
        if (tf::KeyHeld(kLeftCtrl)) d.y -= 1.0f;
    }
    float speed = 10.0f * (input && tf::KeyHeld(kLeftShift) ? 4.0f : 1.0f);
    float dt = std::clamp(c.dt, 0.0f, 0.1f);
    if (un::Len(d) > 1e-4f) {
        Vec3 next = un::Add(fc.pos, un::Mul(un::Norm(d), speed * dt));
        if (un::Finite(next)) fc.pos = next;
    }
    un::SetPosition(cam, fc.pos);
    un::SetRotation(cam, un::LookRotation(fwd, Vec3{0.0f, 1.0f, 0.0f}));
}

void DropConsole() {
    Object* go = consoleGo.get();
    if (un::Alive(go)) un::Destroy(go);
    consoleGo.reset();
}

void Console(const Ctx& c, bool on) {
    bool want = on && Solo(c) && c.gameCheats();
    tf::SetFlag(nullptr, chConsole, true, want, consoleFlag);
    if (!want) {
        DropConsole();
        return;
    }
    if (consoleGo.held() && un::Alive(consoleGo.get())) return;
    consoleGo.reset();
    if (Live(dcInstance.Static())) return;
    un::Class* t = Cls("TheForest.DebugConsole");
    if (!t) return;
    Object* go = un::NewGameObject("DebugConsole");
    if (!un::Alive(go)) return;
    consoleGo.set(go);
    if (!un::AddComponent(go, t)) DropConsole();
}

void Flags(const Ctx& c, bool ready) {
    bool surv = ready && c.on("no_survival") && c.gameCheats();
    tf::SetFlag(nullptr, chNoSurvival, true, surv, survivalFlag);
}

void Push(Kind k, Object* o) {
    if (jobs.size() >= kMaxJobs || !o) return;
    Job j;
    j.kind = k;
    j.obj.set(o);
    jobs.push_back(std::move(j));
}

template <class F>
int Collect(const Ctx& c, const char* cls, float r, size_t cap, F&& use) {
    un::Class* t = Cls(cls);
    if (!t) return -1;
    int n = 0;
    for (Object* o : un::FindAll(t)) {
        if ((size_t)n >= cap || jobs.size() >= kMaxJobs) break;
        if (!un::Alive(o)) continue;
        if (un::Dist(un::Position(o), c.w->pos) > r) continue;
        if (use(o)) ++n;
    }
    return n;
}

int CountOf(Object* arr) { return arr ? (int)mono::Length(arr) : 0; }

void FillLocalLog(Object* lh) {
    Object* arr = tf::FieldObj(lh, lhRender);
    int max = CountOf(arr);
    int have = lhLogs.Get<int>(lh, 0);
    int guard = 0;
    while (have < max && guard++ < 64) {
        ++have;
        lhLogs.Set<int>(lh, have);
        Object* g = mono::At(arr, (size_t)(have - 1));
        if (un::Alive(g)) un::SetActive(g, true);
    }
    if (lhRefresh.ok()) lhRefresh.Call(lh);
}

void FillLocalItem(Object* ih) {
    Object* arr = tf::FieldObj(ih, ihRender);
    int max = CountOf(arr);
    int have = ihItems.Get<int>(ih, 0);
    int guard = 0;
    while (have < max && guard++ < 64) {
        ++have;
        ihItems.Set<int>(ih, have);
        Object* g = mono::At(arr, (size_t)(have - 1));
        if (un::Alive(g)) un::SetActive(g, true);
    }
}

void ResetSuitcase(Object* s, bool guest) {
    csInit.Set<uint8_t>(s, 0);
    Object* lid = tf::FieldObj(s, csLid);
    if (lid && csLidRot.ok()) un::SetLocalRotation(lid, csLidRot.Get<Quat>(s, Quat{}));
    if (Object* g = tf::FieldObj(s, csInterior)) un::SetActive(g, false);
    if (Object* g = tf::FieldObj(s, csTrigger)) un::SetActive(g, true);
    if (Object* g = tf::FieldObj(s, csPickup)) un::SetActive(g, true);
    if (csUpdate.ok()) csUpdate.Call(s);
    if (guest) return;
    Object* routine = csRoutine.ok() ? csRoutine.Call(s) : nullptr;
    if (routine && mbStart.ok() && un::ActiveInHierarchy(s)) mbStart.Call(s, {routine});
}

bool Run(const Ctx& c, Kind k, Object* o) {
    switch (k) {
    case Kind::Tree: {
        float d = 1.0f;
        if (thExplosion.ok()) thExplosion.Call(o, {&d});
        return true;
    }
    case Kind::Stump: {
        HitData hd;
        hd.pos = un::Position(o);
        hd.damage = 1000.0f;
        if (stumpHit.ok()) stumpHit.Call(o, {&hd});
        return true;
    }
    case Kind::Bush:
        if (bushCut.ok()) bushCut.Call(o);
        return true;
    case Kind::BushLocal:
        if (bush2Cut.ok()) bush2Cut.Call(o);
        return false;
    case Kind::SaplingLocal:
        if (saplingCut.ok()) saplingCut.Call(o);
        return false;
    case Kind::Crate: {
        int dmg = 10000;
        if (crateHit.ok()) crateHit.Call(o, {&dmg});
        return true;
    }
    case Kind::Suitcase:
        if (suitOpen.ok()) suitOpen.Call(o);
        return true;
    case Kind::Fire:
        if (f2Lit.ok() && f2Lit.Bool(o)) return false;
        if (c.guest()) return SendEvent(flCreate, flTarget, EntityOf(o));
        if (f2Light.ok()) f2Light.Call(o);
        return true;
    case Kind::Trap:
        if (c.guest()) return SendEvent(rtCreate, rtTarget, EntityOf(o));
        if (trapRestore.ok()) trapRestore.Call(o);
        return true;
    case Kind::RepairLog:
    case Kind::RepairMat: {
        Object* target = tf::FieldObj(o, brTarget);
        uint8_t isLog = k == Kind::RepairLog ? 1 : 0;
        if (target && repAdd.ok()) repAdd.CallV(target, {&isLog});
        return true;
    }
    case Kind::Cancel:
        if (csCancel.ok()) csCancel.Call(o);
        return true;
    case Kind::HolderEvent:
        return SendEvent(hoCreate, hoTarget, EntityOf(o));
    case Kind::LogLocal:
        FillLocalLog(o);
        return false;
    case Kind::ItemLocal:
        FillLocalItem(o);
        return false;
    case Kind::Water: {
        float amount = 1000.0f;
        if (wsAdd.ok()) wsAdd.Call(o, {&amount});
        return false;
    }
    case Kind::Sap: {
        float amount = 1000.0f;
        if (tsAdd.ok()) tsAdd.Call(o, {&amount});
        return false;
    }
    case Kind::SuitReset:
        ResetSuitcase(o, c.guest());
        return false;
    case Kind::Greeble:
        if (gzRefresh.ok()) gzRefresh.Call(o);
        return false;
    }
    return false;
}

void Work(const Ctx& c, bool ready) {
    if (jobs.empty()) return;
    if (!ready) {
        jobs.clear();
        return;
    }
    if (c.now < nextJob) return;
    bool net = !Solo(c);
    int budget = 6;
    while (budget-- > 0 && !jobs.empty()) {
        Job j = std::move(jobs.front());
        jobs.pop_front();
        Object* o = j.obj.get();
        if (!un::Alive(o)) continue;
        bool sent = Run(c, j.kind, o);
        if (sent && net) {
            nextJob = c.now + 0.1;
            break;
        }
    }
}

void StopCrane() {
    Object* t = crane.trig.get();
    if (crane.grabbed && un::Alive(t) && ctTryMoveMp.ok()) {
        float zero = 0.0f;
        uint8_t yes = 1;
        ctTryMoveMp.Call(t, {&zero, &yes});
    }
    crane.grabbed = false;
    crane.trig.reset();
    crane.active = false;
}

void CraneTick(const Ctx& c, bool ready) {
    if (!crane.active) return;
    Object* t = crane.trig.get();
    Object* plat = un::Alive(t) ? tf::FieldObj(t, ctPlatform) : nullptr;
    if (!ready || c.w->dead || !plat || c.now > crane.until) {
        if (ready && c.now > crane.until) c.Note("The crane stopped");
        StopCrane();
        return;
    }
    float gap = c.w->pos.y - un::Position(plat).y;
    if (std::fabs(gap) < 0.6f) {
        c.Note("The crane is here");
        StopCrane();
        return;
    }
    if (c.now >= crane.checkAt) {
        if (crane.checkAt > 0 && std::fabs(gap) > crane.lastGap + 0.2f) crane.sign = -crane.sign;
        if (crane.checkAt > 0 && std::fabs(std::fabs(gap) - crane.lastGap) < 0.05f) {
            c.Note("The crane can't move any further");
            StopCrane();
            return;
        }
        crane.lastGap = std::fabs(gap);
        crane.checkAt = c.now + (c.guest() ? 2.0 : 1.0);
    }
    int dir = (gap > 0.0f ? 1 : -1) * (crane.sign > 0.0f ? 1 : -1);
    if (c.guest()) {
        if (c.now < crane.nextSend || !ctTryMoveMp.ok()) return;
        crane.nextSend = c.now + 0.1;
        float fd = (float)dir;
        uint8_t no = 0;
        ctTryMoveMp.Call(t, {&fd, &no});
        crane.grabbed = true;
    } else if (ctTryMove.ok()) {
        ctTryMove.Call(t, {&dir});
    }
}

void CallCrane(const Ctx& c) {
    un::Class* t = Cls(kCrane);
    if (!t) {
        c.Note("Not available in this game version");
        return;
    }
    Object* best = nullptr;
    float bestD = Radius(c) + 20.0f;
    for (Object* o : un::FindAll(t)) {
        if (!un::Alive(o)) continue;
        Object* plat = tf::FieldObj(o, ctPlatform);
        if (!plat) continue;
        float d = un::Dist(un::Position(plat), c.w->pos);
        Vec3 a = un::Position(plat), p = c.w->pos;
        float flat = std::sqrt((a.x - p.x) * (a.x - p.x) + (a.z - p.z) * (a.z - p.z));
        if (flat < bestD && d < 300.0f) {
            bestD = flat;
            best = o;
        }
    }
    if (!best) {
        c.Note("No crane near you");
        return;
    }
    StopCrane();
    crane.trig.set(best);
    crane.active = true;
    crane.until = c.now + 30.0;
    crane.nextSend = 0;
    crane.checkAt = 0;
    crane.sign = 1.0f;
    crane.lastGap = 0.0f;
    c.Note("Calling the crane");
}

void Queued(const Ctx& c, int n, const char* one, const char* many) {
    if (n < 0) c.Note("Not available in this game version");
    else if (n == 0) c.Note(std::string("No ") + many + " near you");
    else c.Note(std::to_string(n) + " " + (n == 1 ? one : many));
}

void Area(const std::string& id, const Ctx& c) {
    float r = Radius(c);
    bool solo = Solo(c);
    if (id == "area_cut_trees") {
        int n = Collect(c, "TreeHealth", r, 80, [](Object* o) {
            Push(Kind::Tree, o);
            return true;
        });
        Queued(c, n, "tree", "trees");
    } else if (id == "area_cut_stumps") {
        int n = Collect(c, "ExplodeTreeStump", r, 80, [](Object* o) {
            Push(Kind::Stump, o);
            return true;
        });
        Queued(c, n, "stump", "stumps");
    } else if (id == "area_cut_bushes") {
        int n = Collect(c, "BushDamage", r, 150, [](Object* o) {
            Push(Kind::Bush, o);
            return true;
        });
        if (solo && n >= 0) {
            n += std::max(0, Collect(c, "CutBush2", r, 150, [](Object* o) {
                Push(Kind::BushLocal, o);
                return true;
            }));
            n += std::max(0, Collect(c, "CutSappling", r, 150, [](Object* o) {
                Push(Kind::SaplingLocal, o);
                return true;
            }));
        }
        Queued(c, n, "bush", "bushes");
    } else if (id == "area_break_crates") {
        int n = Collect(c, "BreakCrate", r, 80, [](Object* o) {
            Push(Kind::Crate, o);
            return true;
        });
        Queued(c, n, "crate", "crates");
    } else if (id == "area_open_suitcases") {
        int n = Collect(c, "SuitCase", r, 80, [](Object* o) {
            Object* in = tf::FieldObj(o, suitInterior);
            if (in && un::ActiveInHierarchy(in)) return false;
            Push(Kind::Suitcase, o);
            return true;
        });
        Queued(c, n, "closed suitcase", "closed suitcases");
    } else if (id == "area_light_fires") {
        int n = Collect(c, "Fire2", r, 60, [](Object* o) {
            if (f2Lit.ok() && f2Lit.Bool(o)) return false;
            Push(Kind::Fire, o);
            return true;
        });
        Queued(c, n, "unlit fire", "unlit fires");
    } else if (id == "area_reset_traps") {
        int n = Collect(c, "ResetTraps", r, 60, [](Object* o) {
            Push(Kind::Trap, o);
            return true;
        });
        Queued(c, n, "sprung trap", "sprung traps");
    }
}

void Repair(const Ctx& c) {
    float r = Radius(c);
    int buildings = Collect(c, "TheForest.Buildings.World.BuildingRepair", r, 60, [](Object* o) {
        Object* target = tf::FieldObj(o, brTarget);
        if (!target || !repLogs.ok() || !repMats.ok()) return false;
        int logs = std::clamp(repLogs.ValV<int>(target, {}, 0), 0, 40);
        int mats = std::clamp(repMats.ValV<int>(target, {}, 0), 0, 40);
        if (logs + mats <= 0) return false;
        for (int i = 0; i < logs; ++i) Push(Kind::RepairLog, o);
        for (int i = 0; i < mats; ++i) Push(Kind::RepairMat, o);
        return true;
    });
    Queued(c, buildings, "damaged building", "damaged buildings");
}

void FillHolders(const Ctx& c) {
    float r = Radius(c);
    bool solo = Solo(c);
    int n = Collect(c, "LogHolder", r, 60, [solo](Object* o) {
        int missing = CountOf(tf::FieldObj(o, lhRender)) - lhLogs.Get<int>(o, 0);
        if (missing <= 0) return false;
        if (solo) Push(Kind::LogLocal, o);
        else
            for (int i = 0; i < std::min(missing, 40); ++i) Push(Kind::HolderEvent, o);
        return true;
    });
    if (n < 0) n = 0;
    n += std::max(0, Collect(c, "ItemHolder", r, 60, [solo](Object* o) {
        int missing = CountOf(tf::FieldObj(o, ihRender)) - ihItems.Get<int>(o, 0);
        if (missing <= 0) return false;
        if (solo) Push(Kind::ItemLocal, o);
        else
            for (int i = 0; i < std::min(missing, 40); ++i) Push(Kind::HolderEvent, o);
        return true;
    }));
    if (!c.guest()) {
        n += std::max(0, Collect(c, "TheForest.Buildings.World.WaterSource", r, 40, [](Object* o) {
            Push(Kind::Water, o);
            return true;
        }));
        n += std::max(0, Collect(c, "TheForest.Buildings.World.TreesapSource", r, 40, [](Object* o) {
            Push(Kind::Sap, o);
            return true;
        }));
    }
    Queued(c, n, "holder", "holders to fill");
}

void ResetSuitcases(const Ctx& c) {
    int n = Collect(c, kSuit, 100000.0f, 400, [](Object* o) {
        Object* in = tf::FieldObj(o, csInterior);
        Object* tr = tf::FieldObj(o, csTrigger);
        Object* pk = tf::FieldObj(o, csPickup);
        bool opened = (in && un::ActiveInHierarchy(in)) || (tr && !un::ActiveInHierarchy(tr)) || (pk && !un::ActiveInHierarchy(pk));
        if (!opened) return false;
        Push(Kind::SuitReset, o);
        return true;
    });
    Queued(c, n, "opened suitcase", "opened suitcases");
}

void RespawnGreeble(const Ctx& c) {
    Object* mgr = StaticObj(scGreeble);
    un::Class* t = Cls("GreebleZone");
    if (!mgr || !t || !gzmRefresh.ok() || !gzRefresh.ok()) {
        c.Note("Not available right now");
        return;
    }
    bool ok = false;
    gzmRefresh.Call(mgr, {}, &ok);
    if (!ok) {
        c.Note("The game refused to respawn props");
        return;
    }
    int n = Collect(c, "GreebleZone", 400.0f, 500, [](Object* o) {
        Push(Kind::Greeble, o);
        return true;
    });
    c.Note(n > 0 ? "Props near you are coming back" : "Props come back as you walk around");
}

void KillMe(const Ctx& c) {
    Object* st = c.w->stats;
    if (!st || !psHit.ok()) return;
    if (psDead.Get<uint8_t>(st, 0)) {
        c.Note("You are already down");
        return;
    }
    if (chGodMode.ok() && chGodMode.StaticVal<uint8_t>(0)) {
        c.Note("Turn off Godmode first");
        return;
    }
    int dmg = 1000, type = 0;
    uint8_t yes = 1;
    psHit.Call(st, {&dmg, &yes, &type});
}

void ReviveMe(const Ctx& c) {
    Object* st = c.w->stats;
    if (!st || !psHealed.ok()) return;
    if (Solo(c)) {
        c.Note("Only works when you are knocked down in multiplayer");
        return;
    }
    if (!psDead.Get<uint8_t>(st, 0)) {
        c.Note("You are not down");
        return;
    }
    psHealed.Call(st);
    c.Note("Back on your feet");
}

void GoSleep(const Ctx& c, bool andSave) {
    Object* st = c.w->stats;
    if (!st || !psSleep.ok() || c.w->dead) return;
    if (View(c.w->inventory) != 2) {
        c.Note("Close the inventory first");
        return;
    }
    if (!psSleep.Bool(st)) {
        c.Note("You can't sleep now, enemies may be close");
        return;
    }
    if (andSave) saveAt = c.now + 6.0;
}

void SaveTick(const Ctx& c, bool ready) {
    if (saveAt <= 0) return;
    if (!ready || c.w->dead) {
        saveAt = 0;
        return;
    }
    if (c.now < saveAt) return;
    saveAt = 0;
    if (c.w->stats && psSave.ok()) psSave.Call(c.w->stats);
}

void Cave(const Ctx& c, bool in) {
    Object* go = StaticObj(lpGameObject);
    if (!go || !lpInCaves.ok()) return;
    bool now = lpInCaves.Bool(nullptr);
    if (now == in) {
        c.Note(in ? "You are already in cave mode" : "You are already out of cave mode");
        return;
    }
    Send(go, in ? "InACave" : "NotInACave");
}

void SetDay(const Ctx& c) {
    if (!clDay.ok() || !clDay.isStatic) return;
    if (!tf::SavesBackedUp("set_day")) return;
    int day = (int)std::lround(std::clamp(tf::InputNumber("set_day", 1.0f), 1.0f, 500.0f));
    mono::StaticSet(clDay.owner, clDay.f, &day);
    c.Note("Day set to " + std::to_string(day));
}

void SetGame(const Ctx& c, un::Fn& f, int v, const char* note) {
    if (!f.ok()) return;
    bool ok = false;
    f.Call(nullptr, {&v}, &ok);
    if (ok) c.Note(note);
}

void Effigies(const Ctx& c) {
    Object* sd = StaticObj(lpSavedData);
    Object* flag = sd ? tf::FieldObj(sd, sdLowSanity) : nullptr;
    if (!flag || !bdSetValue.ok()) return;
    uint8_t yes = 1;
    bdSetValue.Call(flag, {&yes});
    c.Note("Effigies page unlocked in your book");
}

const std::unordered_set<std::string>& Ids() {
    static const std::unordered_set<std::string> ids = {
        "sanity", "max_strength", "kill_me", "revive_me", "instant_building_destroy", "build_anywhere", "infinite_building_height",
        "infinite_garden_size", "log_hack", "item_hack", "no_item_consume", "repair_near", "cancel_blueprints", "call_crane",
        "fill_holders", "infinite_spawned_logs", "no_underwater_blur", "infinite_fire", "auto_lighter", "explosion_radius", "free_cam",
        "sleep", "sleep_save", "area_radius", "area_cut_trees", "area_cut_stumps", "area_cut_bushes", "area_break_crates",
        "area_open_suitcases", "area_light_fires", "area_reset_traps", "reset_suitcases", "respawn_greeble", "go_in_cave",
        "go_out_cave", "set_day", "dev_console", "no_survival", "game_standard", "game_creative",
        "difficulty_peaceful", "difficulty_normal", "difficulty_hard", "enable_effigies"};
    return ids;
}

}

bool Resolve() { return true; }

bool Supported(const std::string& id) { return Ids().count(id) != 0; }

bool HostOnly(const std::string& id) {
    static const std::unordered_set<std::string> ids = {
        "instant_building_destroy", "infinite_spawned_logs", "infinite_fire", "explosion_radius", "sleep", "sleep_save",
        "set_day", "game_standard", "game_creative", "difficulty_peaceful", "difficulty_normal",
        "difficulty_hard", "respawn_greeble"};
    return ids.count(id) != 0;
}

bool SoloOnly(const std::string& id) { return id == "dev_console"; }

bool GameFlag(const std::string& id) { return id == "dev_console" || id == "no_survival"; }

void Tick(const tf::Ctx& c) {
    bool ready = c.ready();
    bool live = ready && !c.w->dead;
    Sanity(c, live && c.on("sanity"));
    Strength(c, ready && c.on("max_strength"));
    ItemHack(c, ready && c.on("item_hack"));
    LogHack(c, ready && c.on("log_hack"));
    NoConsume(c, ready && c.on("no_item_consume"));
    Placer(c, ready && c.on("build_anywhere"), ready && c.on("infinite_building_height"));
    Garden(c, ready && c.on("infinite_garden_size"));
    InstantDestroy(c, ready && c.on("instant_building_destroy"));
    SpawnedLogs(c, ready && c.on("infinite_spawned_logs"));
    Blur(c, ready && c.on("no_underwater_blur"));
    InfiniteFire(c, ready && c.on("infinite_fire"));
    AutoLighter(c, live && c.on("auto_lighter"));
    Explosions(c, ready ? c.value("explosion_radius", 1.0f) : 1.0f, ready);
    FreeCamTick(c, live && c.on("free_cam"));
    Console(c, ready && c.on("dev_console"));
    Flags(c, ready);
    Work(c, ready);
    CraneTick(c, ready);
    SaveTick(c, ready);
}

void Release(const tf::Ctx& c) {
    FreeCamOff();
    tf::Unscale(strS, strCur);
    tf::Unscale(weightS, wCur);
    DropFilter();
    tf::Unflag(logFlag, lcHack);
    logGiven = false;
    keeps.clear();
    keepInv.reset();
    tf::Unflag(ignoreFlag, katIgnore);
    tf::Unscale(heightS, katMaxHeight);
    tf::Unscale(airS, katMaxAir);
    for (auto& s : gardenS) tf::Unscale(s, gaMaxSize);
    gardenS.clear();
    watched.clear();
    if (logsKeep.held) {
        Object* o = logsKeep.obj.get();
        if (un::Alive(o) && stMaxLogs.Get<int>(o, 0) == logsKeep.written) stMaxLogs.Set<int>(o, logsKeep.base);
        logsKeep.obj.reset();
        logsKeep.held = false;
    }
    KeepOff(nullptr, false, blurOff);
    KeepOff(nullptr, false, cetoOff);
    fireBest.clear();
    for (auto& s : exS) tf::Unscale(s, exRadius);
    exS.clear();
    exSeen.clear();
    DropConsole();
    tf::Unflag(consoleFlag, chConsole);
    tf::Unflag(survivalFlag, chNoSurvival);
    jobs.clear();
    StopCrane();
    saveAt = 0;
    (void)c;
}

void Action(const std::string& id, const tf::Ctx& c) {
    if (!c.ready()) return;
    if (id == "kill_me") KillMe(c);
    else if (id == "revive_me") ReviveMe(c);
    else if (id == "repair_near") Repair(c);
    else if (id == "cancel_blueprints") {
        int n = Collect(c, "TheForest.Buildings.Creation.Craft_Structure", Radius(c), 80, [](Object* o) {
            Push(Kind::Cancel, o);
            return true;
        });
        Queued(c, n, "blueprint", "blueprints");
    } else if (id == "call_crane") CallCrane(c);
    else if (id == "fill_holders") FillHolders(c);
    else if (id.rfind("area_", 0) == 0) Area(id, c);
    else if (id == "reset_suitcases") ResetSuitcases(c);
    else if (id == "respawn_greeble") {
        if (!c.guest()) RespawnGreeble(c);
    } else if (id == "sleep" || id == "sleep_save") {
        if (!c.guest()) GoSleep(c, id == "sleep_save");
    } else if (id == "go_in_cave") Cave(c, true);
    else if (id == "go_out_cave") Cave(c, false);
    else if (id == "set_day") {
        if (!c.guest()) SetDay(c);
    } else if (id == "game_standard") {
        if (!c.guest()) SetGame(c, gsGameType, 0, "Game mode set to Standard");
    } else if (id == "game_creative") {
        if (!c.guest()) SetGame(c, gsGameType, 2, "Game mode set to Creative");
    } else if (id == "difficulty_peaceful") {
        if (!c.guest()) SetGame(c, gsDifficulty, 0, "Difficulty set to Peaceful");
    } else if (id == "difficulty_normal") {
        if (!c.guest()) SetGame(c, gsDifficulty, 1, "Difficulty set to Normal");
    } else if (id == "difficulty_hard") {
        if (!c.guest()) SetGame(c, gsDifficulty, 2, "Difficulty set to Hard");
    } else if (id == "enable_effigies") Effigies(c);
}

void Wire(core::Model& m, std::mutex& lock) {
    (void)m;
    (void)lock;
}

void Publish(core::Model& m, const tf::World& w) {
    (void)m;
    (void)w;
}

}
