#include "ingame/groups.h"
#include "ui/icons.h"
#include <algorithm>
#include <atomic>
#include <cctype>
#include <climits>
#include <cmath>
#include <deque>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace tfnpc {

namespace {

using tf::Ctx;
using tf::Object;
using un::Quat;
using un::Vec3;

const char* const kPlayerPage = "list_players";
const char* const kHostSpawn = "Only the host can spawn this";
const char* const kStatueNote = "Warning: as a guest this is only a statue. It can't move, attack or be hurt, and every player sees it until you remove it";

un::Fd scMutants("TheForest.Utils.Scene", "MutantControler");
un::Fd scTracker("TheForest.Utils.Scene", "SceneTracker");
un::Fd scWeather("TheForest.Utils.Scene", "WeatherSystem");
un::Fd scAtmos("TheForest.Utils.Scene", "Atmosphere");
un::Fd scClock("TheForest.Utils.Scene", "Clock");
un::Fd scRunner("TheForest.Utils.Scene", "ActiveMB");
un::Fd stPlayers("sceneTracker", "allPlayers");

un::Fn lpInCaves("TheForest.Utils.LocalPlayer", "get_IsInCaves", 0);
un::Fn lpEndgame("TheForest.Utils.LocalPlayer", "get_IsInEndgame", 0);
un::Fn lpOverlook("TheForest.Utils.LocalPlayer", "get_IsInOverlookArea", 0);

un::Fn boltRunning("BoltNetwork", "get_isRunning", 0);
un::Fn boltServer("BoltNetwork", "get_isServer", 0);
un::Fn ebEntity("Bolt.EntityBehaviour", "get_entity", 0);
un::Fn beOwner("BoltEntity", "get_isOwner", 0);
un::Fn beAttached("BoltEntity", "get_isAttached", 0);
un::Fn beFreeze("BoltEntity", "Freeze", 1);
un::Fd beInner("BoltEntity", "_entity");
un::Fd entSerializer("Bolt.Entity", "Serializer");
un::Fn evSend("Bolt.Event", "Send", 0);

un::Fn goFind("UnityEngine.GameObject", "Find", {"System.String"});
un::Fn goActiveSelf("UnityEngine.GameObject", "get_activeSelf", 0);
un::Fn goSend("UnityEngine.GameObject", "SendMessage", {"System.String"});
un::Fn goSendOpt("UnityEngine.GameObject", "SendMessage", {"System.String", "UnityEngine.SendMessageOptions"});
un::Fn goSendValue("UnityEngine.GameObject", "SendMessage", {"System.String", "System.Object", "UnityEngine.SendMessageOptions"});
un::Fn trParent("UnityEngine.Transform", "get_parent", 0);
un::Fn trRoot("UnityEngine.Transform", "get_root", 0);
un::Fn trChildCount("UnityEngine.Transform", "get_childCount", 0);
un::Fn trChild("UnityEngine.Transform", "GetChild", 1);
un::Fn objFindAll("UnityEngine.Object", "FindObjectsOfType", {"System.Type"});
un::Fn objInstantiate("UnityEngine.Object", "Instantiate", {"UnityEngine.Object", "UnityEngine.Vector3", "UnityEngine.Quaternion"});
un::Fn resLoad("UnityEngine.Resources", "Load", {"System.String", "System.Type"});
un::Fn rbSetVel("UnityEngine.Rigidbody", "set_velocity", 1);
un::Fn terActive("UnityEngine.Terrain", "get_activeTerrain", 0);
un::Fn terHeight("UnityEngine.Terrain", "SampleHeight", 1);
un::Fn terPos("UnityEngine.Terrain", "GetPosition", 0);
un::Fn lightSetIntensity("UnityEngine.Light", "set_intensity", 1);
un::Fn lightSetRange("UnityEngine.Light", "set_range", 1);
un::Fn lightGetColor("UnityEngine.Light", "get_color", 0);
un::Fn lightSetColor("UnityEngine.Light", "set_color", 1);

un::Fd wsState("TheForest.World.WeatherSystem", "State");
un::Fd wsDice("TheForest.World.WeatherSystem", "RainDice");
un::Fd wsDiceStop("TheForest.World.WeatherSystem", "RainDiceStop");
un::Fd wsStopRolls("TheForest.World.WeatherSystem", "RainStopRolls");
un::Fd wsMinDuration("TheForest.World.WeatherSystem", "MinRainDuration");
un::Fd wsOvercast("TheForest.World.WeatherSystem", "CloudOvercastTargetValue");
un::Fd wsSaturation("TheForest.World.WeatherSystem", "CloudAlphaSaturationTargetValue");
un::Fd wsSkyColor("TheForest.World.WeatherSystem", "CloudSkyColorMultiplyerTargetValue");
un::Fd wsCoverage("TheForest.World.WeatherSystem", "VCloudCoverageTargetValue");
un::Fd wsOpacity("TheForest.World.WeatherSystem", "CloudOpacityScaleTargetValue");
un::Fn wsForceRain("TheForest.World.WeatherSystem", "ForceRain", 1);
un::Fn wsTryRain("TheForest.World.WeatherSystem", "TryRain", 0);
un::Fn wsTurnOn("TheForest.World.WeatherSystem", "TurnOn", 1);
un::Fn wsAllOff("TheForest.World.WeatherSystem", "AllOff", 0);

un::Fd atNightAmbient("TheForestAtmosphere", "NightAmbientIntensity");
un::Fd atNightSun("TheForestAtmosphere", "NightSunIntensity");
un::Fd atVisibility("TheForestAtmosphere", "Visibility");
un::Fd atOverride("TheForestAtmosphere", "overrideVisibility");

un::Fd blMain("TheForest.Items.World.BatteryBasedLight", "_mainLight");
un::Fd blFill("TheForest.Items.World.BatteryBasedLight", "_fillLight");
un::Fd blHigh("TheForest.Items.World.BatteryBasedLight", "_highBatteryIntensity");

un::Fd mcLists[] = {{"mutantController", "activeCannibals"},     {"mutantController", "activeInstantSpawnedCannibals"},
                    {"mutantController", "activeBabies"},        {"mutantController", "activeCaveCannibals"},
                    {"mutantController", "activeWorldCannibals"}, {"mutantController", "activeSkinnyCannibals"}};
un::Fd mcNet("mutantController", "activeNetCannibals");
un::Fn mcRemoveAll("mutantController", "removeAllEnemies", 0);
un::Fn mcSetupFamilies("mutantController", "startSetupFamilies", 0);
un::Fn mbStartCoroutine("UnityEngine.MonoBehaviour", "StartCoroutine", {"System.Collections.IEnumerator"});
un::Fd chNoEnemies("Cheats", "NoEnemiesInternal");
un::Fn chGetNoEnemies("Cheats", "get_NoEnemies", 0);
un::Fd ehHealth("EnemyHealth", "Health");
un::Fd ehDead("EnemyHealth", "deadBlock");
un::Fn pheCreate("PlayerHitEnemy", "Create", {"Bolt.GlobalTargets"});
un::Fn pheTarget("PlayerHitEnemy", "set_Target", 1);
un::Fn pheHit("PlayerHitEnemy", "set_Hit", 1);
un::Fn pheDir("PlayerHitEnemy", "set_getAttackDirection", 1);
un::Fn pheType("PlayerHitEnemy", "set_getAttackerType", 1);
un::Fn pheCombo("PlayerHitEnemy", "set_getCombo", 1);

un::Fd smAmounts[] = {{"spawnMutants", "amount_male"},       {"spawnMutants", "amount_female"},      {"spawnMutants", "amount_male_skinny"},
                      {"spawnMutants", "amount_female_skinny"}, {"spawnMutants", "amount_pale"},     {"spawnMutants", "amount_skinny_pale"},
                      {"spawnMutants", "amount_fireman"},    {"spawnMutants", "amount_armsy"},       {"spawnMutants", "amount_vags"},
                      {"spawnMutants", "amount_baby"},       {"spawnMutants", "amount_fat"},         {"spawnMutants", "amount_girl"}};
enum Amount { kMale, kFemale, kMaleSkinny, kFemaleSkinny, kPale, kSkinnyPale, kFireman, kArmsy, kVags, kBaby, kFat, kGirl };
un::Fd smLeader("spawnMutants", "leader");
un::Fd smPale("spawnMutants", "pale");
un::Fd smPainted("spawnMutants", "paintedTribe");
un::Fd smSkinned("spawnMutants", "skinnedTribe");
un::Fd smDynamite("spawnMutants", "useDynamiteMan");
un::Fd smOld("spawnMutants", "oldMutant");
un::Fd smBossBaby("spawnMutants", "bossBabySpawn");
un::Fd smDays("spawnMutants", "daysTillSpawn");
un::Fn smDoSpawn("spawnMutants", "doSpawn", 0);
un::Fn mbCancelInvoke("UnityEngine.MonoBehaviour", "CancelInvoke", {"System.String"});
un::Fn gsPeaceful("TheForest.Utils.GameSetup", "get_IsPeacefulMode", 0);
un::Fn sbCreate("SpawnBunny", "Create", {"Bolt.GlobalTargets"});
un::Fn sbPos("SpawnBunny", "set_Pos", 1);
un::Fn sbRot("SpawnBunny", "set_Rot", 1);
un::Fn boltMake("BoltNetwork", "Instantiate", {"UnityEngine.GameObject", "UnityEngine.Vector3", "UnityEngine.Quaternion"});
un::Fn boltKill("BoltNetwork", "Destroy", {"UnityEngine.GameObject"});
un::Fn pdFind("Bolt.PrefabDatabase", "Find", {"Bolt.PrefabId"});
un::Fd beClientOk("BoltEntity", "_allowInstantiateOnClient");
un::Fd mmsMaterials("CoopMutantMaterialSync", "Materials");
un::Fn msSetMaterial("IMutantState", "set_MainMaterialIndex", 1);
un::Fn physRay("UnityEngine.Physics", "Raycast",
               {"UnityEngine.Vector3", "UnityEngine.Vector3", "UnityEngine.RaycastHit&", "System.Single", "System.Int32",
                "UnityEngine.QueryTriggerInteraction"});

un::Fd anHealth("animalHealth", "Health");
un::Fd pmPools("PathologicalGames.PoolManager", "Pools");
un::Fn poolsHas("PathologicalGames.SpawnPoolsDict", "ContainsKey", {"System.String"});
un::Fn poolsGet("PathologicalGames.SpawnPoolsDict", "get_Item", {"System.String"});
un::Fd spPrefabs("PathologicalGames.SpawnPool", "prefabs");
un::Fn prefabsHas("PathologicalGames.PrefabsDict", "ContainsKey", {"System.String"});
un::Fn spSpawn("PathologicalGames.SpawnPool", "Spawn", {"System.String", "UnityEngine.Vector3", "UnityEngine.Quaternion"});
un::Fn spIsSpawned("PathologicalGames.SpawnPool", "IsSpawned", {"UnityEngine.Transform"});
un::Fn ascAttach("AnimalSpawnController", "AttachAnimalToNetwork", 2);
un::Fn adUpdate("AnimalDespawner", "UpdateSpawnState", 1);
un::Fd dcaDisabled("disableCoopAnimalsController", "animalsDisabled");
un::Fn bcDespawnAll("lb_BirdController", "despawnAll", 0);

un::Fd pnState("TheForest.UI.Multiplayer.PlayerName", "_playerState");
un::Fn psName("PlayerState", "get_name", 0);
un::Fn psView("PlayerState", "get_CurrentView", 0);
un::Fd rdHeal("TheForest.Networking.RespawnDeadTrigger", "_healItemId");
un::Fn phCreate("PlayerHealed", "Create", {"Bolt.GlobalTargets"});
un::Fn phItem("PlayerHealed", "set_HealingItemId", 1);
un::Fn phTarget("PlayerHealed", "set_HealTarget", 1);

un::Fd gaSpots("Garden", "GrowSpots");
un::Fd gaSeeds("Garden", "_seeds");
un::Fd gaCurrent("Garden", "_currentSeedType");
un::Fn gaPlant("Garden", "PlantSeed", 0);
un::Fd sdItem("Garden/SeedTypes", "_itemId");
un::Fn dbById("TheForest.Items.ItemDatabase", "ItemById", 1);
un::Fd itName("TheForest.Items.Item", "_name");
un::Fd dpPlanted("TheForest.Buildings.World.GardenDirtPile", "_plantedTime");
un::Fd dpDuration("TheForest.Buildings.World.GardenDirtPile", "_growthDuration");
un::Fn dpGrowth("TheForest.Buildings.World.GardenDirtPile", "Growth", 0);
un::Fn dpsSetPlanted("GardenDirtPileState", "set_PlantedTime", 1);
un::Fd ckElapsed("Clock", "ElapsedGameTime");

un::Fd tidLod("CoopTreeId", "lod");
un::Fn tidDestroyed("CoopTreeId", "OnDestroyCallback", 0);
un::Fn tidRegrow("CoopTreeId", "RegrowTree", 0);
un::Fd lbDontSpawn("LOD_Base", "DontSpawn");
un::Fn lbDespawn("LOD_Base", "DespawnCurrent", 0);
un::Fn lbRefresh("LOD_Base", "RefreshLODs", 0);
un::Fn ltView("LOD_Trees", "get_CurrentView", 0);
un::Fn ltSetView("LOD_Trees", "set_CurrentView", 1);
un::Fn ltStump("LOD_Trees", "SpawnStumpLod", 0);
un::Fn gridCut("TheForest.Utils.TreeLodGrid", "RegisterCutDownTree", 1);
un::Fn gridRegrow("TheForest.Utils.TreeLodGrid", "RegisterTreeRegrowth", 1);
un::Fn gridSweep("CoopTreeGrid", "SweepGrid", 0);

un::Fn grassCut("NeoGrassCutter", "Cut", {"UnityEngine.Vector3", "System.Single", "System.Boolean"});

struct MutantKind {
    const char* id;
    const char* name;
    const char* category;
    const char* desc;
    int amount;
    bool pale, painted, skinned, dynamite;
    int family;
};

const MutantKind kKinds[] = {
    {"male", "Cannibal man", "Cannibals", "", kMale, false, false, false, false, 0},
    {"female", "Cannibal woman", "Cannibals", "", kFemale, false, false, false, false, 0},
    {"skinny_male", "Skinny cannibal man", "Cannibals", "", kMaleSkinny, false, false, false, false, 0},
    {"skinny_female", "Skinny cannibal woman", "Cannibals", "", kFemaleSkinny, false, false, false, false, 0},
    {"painted_male", "Painted cannibal man", "Cannibals", "", kMale, false, true, false, false, 0},
    {"painted_female", "Painted cannibal woman", "Cannibals", "", kFemale, false, true, false, false, 0},
    {"fireman", "Fireman", "Cannibals", "Throws fire bombs", kFireman, false, false, false, false, 0},
    {"dynamite", "Dynamite man", "Cannibals", "Throws dynamite", kFireman, false, false, false, true, 0},
    {"pale", "Pale mutant", "Mutants", "", kPale, true, false, false, false, 0},
    {"pale_skinny", "Skinny pale mutant", "Mutants", "", kSkinnyPale, true, false, false, false, 0},
    {"skinned", "Skinned mutant", "Mutants", "", kPale, true, false, true, false, 0},
    {"armsy", "Armsy", "Mutants", "", kArmsy, false, false, false, false, 0},
    {"vags", "Virginia", "Mutants", "", kVags, false, false, false, false, 0},
    {"baby", "Mutant baby", "Mutants", "", kBaby, false, false, false, false, 0},
    {"fat", "Cowman", "Mutants", "", kFat, false, false, false, false, 0},
    {"family_regular", "Cannibal family", "Families", "A leader with 4 men and a woman", -1, false, false, false, false, 1},
    {"family_painted", "Painted family", "Families", "A painted leader with 4 men and a woman", -1, false, false, false, false, 2},
    {"family_skinned", "Skinned family", "Families", "A leader with 2 pale and 3 skinny pale mutants", -1, false, false, false, false, 3},
    {"family_skinny", "Skinny family", "Families", "A leader with 3 skinny men and 2 skinny women", -1, false, false, false, false, 4},
};

struct AnimalKind {
    const char* id;
    const char* name;
};

const AnimalKind kAnimals[] = {{"rabbit", "Rabbit"},     {"lizard", "Lizard"},     {"deer", "Deer"},
                               {"turtle", "Sea turtle"}, {"tortoise", "Tortoise"}, {"raccoon", "Raccoon"},
                               {"squirrel", "Squirrel"}, {"boar", "Boar"},         {"crocodile", "Crocodile"}};

enum class Page { Enemies, Animals, Players };

struct PageReq {
    Page page = Page::Enemies;
    std::string id;
    int amount = 1;
};

std::mutex qLock;
std::deque<PageReq> pageReqs;

enum class Do { Kill, Knock, AnimalDie, AnimalHit, Plant };

struct Job {
    Do what = Do::Kill;
    un::Hold obj;
    int arg = 0;
};

std::deque<Job> jobs;
double nextJob = 0;

struct SpawnReq {
    bool enemy = true;
    int kind = 0;
    int amount = 1;
    int slot = 0;
};

std::deque<SpawnReq> spawns;
double nextSpawn = 0;
std::deque<double> enemyTimes, animalTimes;

struct StatueReq {
    int net = 0;
    const char* look = nullptr;
    int slot = 0;
};

struct RayHit {
    Vec3 point, normal;
    int face = 0;
    float distance = 0;
    float uv[2] = {0, 0};
    void* collider = nullptr;
    char pad[16] = {};
};

const int kStatueMax = 12;
const int kStatuePerMinute = 24;
std::deque<StatueReq> statueQueue;
std::vector<un::Hold> statues;
std::deque<double> statueTimes;
bool statueLooksLogged = false;

struct Started {
    un::Hold sm;
    double at = 0;
};

std::deque<Started> started;
std::atomic<bool> live{false};

bool UnderCap(std::deque<double>& times, double now, int add, int cap) {
    while (!times.empty() && now - times.front() > 60.0) times.pop_front();
    if ((int)times.size() + add > cap) return false;
    for (int i = 0; i < add; ++i) times.push_back(now);
    return true;
}

struct IntHold {
    un::Hold obj;
    int base = 0, written = 0;
    bool held = false;
};

IntHold freezeDice, freezeStop, freezeRolls;

tf::Scaled nightAmbS, nightSunS, fogS;
tf::Flag fogFlag;

struct Torch {
    un::Hold obj;
    tf::Scaled high;
    bool colored = false;
    un::Color written, mainBase, fillBase;
};

std::vector<Torch> torches;
double nextTorchScan = 0;

struct Lamp {
    un::Hold go, light;
    float written = -1.0f;
} lamp;
double lampRetry = 0;

tf::Flag noEnemiesFlag;
bool enemiesRemoved = false;

struct Switched {
    un::Hold obj;
    bool off = false;
    double next = 0;
};

Switched noAnimals, noBirds;

struct PlayerRow {
    int id = 0;
    std::string name;
    bool operator==(const PlayerRow& o) const { return id == o.id && name == o.name; }
};

std::vector<PlayerRow> players;
std::unordered_map<int, std::string> nameCache;
bool playersDirty = false;
double nextPlayers = 0;
double nextRevive = 0;

struct Trees {
    un::Hold arr, grid;
    bool active = false, cut = true, mp = false, scanning = true;
    float pct = 10.0f;
    size_t n = 0, scanAt = 0, at = 0;
    std::vector<int> cand, todo;
    int done = 0;
};

Trees trees;

Object* StaticObj(un::Fd& f) {
    Object* o = f.ok() ? f.Static() : nullptr;
    return un::Alive(o) ? o : nullptr;
}

bool Flag(un::Fn& fn) { return fn.ok() && fn.Bool(nullptr); }

bool Running() { return Flag(boltRunning); }

bool Server() { return Flag(boltServer); }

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

Object* FindGo(const char* name) {
    if (!goFind.ok()) return nullptr;
    Object* s = mono::NewString(name);
    Object* go = s ? goFind.Call(nullptr, {s}) : nullptr;
    return un::Alive(go) ? go : nullptr;
}

void Send(Object* go, const char* message) {
    Object* s = mono::NewString(message);
    if (un::Alive(go) && s && goSend.ok()) goSend.Call(go, {s});
}

void SendQuiet(Object* go, const char* message) {
    Object* s = mono::NewString(message);
    int dontRequire = 1;
    if (un::Alive(go) && s && goSendOpt.ok()) goSendOpt.Call(go, {s, &dontRequire});
}

void SendInt(Object* go, const char* message, int value) {
    static un::Class* i32 = un::Cls("System.Int32");
    Object* s = mono::NewString(message);
    Object* box = i32 ? mono::Box(i32, &value) : nullptr;
    int dontRequire = 1;
    if (un::Alive(go) && s && box && goSendValue.ok()) goSendValue.Call(go, {s, box, &dontRequire});
}

Vec3 FlatForward(const Ctx& c) {
    Vec3 f = c.w->camForward;
    f.y = 0.0f;
    f = un::Norm(f);
    if (un::Len(f) < 0.5f) f = Vec3{0, 0, 1};
    return f;
}

std::vector<Object*> ArrayObjects(Object* arr, size_t cap) {
    std::vector<Object*> out;
    size_t n = arr ? mono::Length(arr) : 0;
    for (size_t i = 0; i < n && i < cap; ++i) {
        Object* o = mono::At(arr, i);
        if (un::Alive(o)) out.push_back(o);
    }
    return out;
}

void HoldInt(Object* o, un::Fd& f, int want, IntHold& h);

void UnholdInt(IntHold& h, un::Fd& f) {
    if (!h.held) return;
    Object* o = h.obj.get();
    if (un::Alive(o) && f.ok() && f.Get<int>(o, 0) == h.written) f.Set<int>(o, h.base);
    h.obj.reset();
    h.held = false;
}

void HoldInt(Object* o, un::Fd& f, int want, IntHold& h) {
    if (!o || !f.ok()) return;
    if (h.held && h.obj.get() != o) UnholdInt(h, f);
    int cur = f.Get<int>(o, 0);
    if (!h.held) {
        h.held = true;
        h.obj.set(o);
        h.base = cur;
    } else if (cur != h.written) {
        h.base = cur;
    }
    if (cur != want) f.Set<int>(o, want);
    h.written = want;
}

float Ground(Vec3 p, bool& ok) {
    ok = false;
    Object* t = terActive.ok() ? terActive.Call(nullptr) : nullptr;
    if (!un::Alive(t) || !terHeight.ok()) return p.y;
    bool good = false;
    Object* r = terHeight.Call(t, {&p}, &good);
    if (!good) return p.y;
    float h = mono::Result<float>(r, p.y);
    Vec3 tp = terPos.ok() ? terPos.Val<Vec3>(t, {}, Vec3{}) : Vec3{};
    ok = std::isfinite(h);
    return h + tp.y;
}

void MoveTo(const Ctx& c, Vec3 target, bool toCave) {
    bool inCave = Flag(lpInCaves);
    if (inCave && !toCave) Send(c.w->player, "NotInACave");
    else if (!inCave && toCave) Send(c.w->player, "InACave");
    if (c.w->rb && rbSetVel.ok()) {
        Vec3 zero{};
        rbSetVel.Call(c.w->rb, {&zero});
    }
    un::SetPosition(c.w->transform, target);
}

bool SameColor(const un::Color& a, const un::Color& b) {
    return std::fabs(a.r - b.r) < 0.01f && std::fabs(a.g - b.g) < 0.01f && std::fabs(a.b - b.b) < 0.01f;
}

void NightLight(const Ctx& c, Object* atmos) {
    float mult = std::clamp(c.value("night_light", 1.0f), 1.0f, 5.0f);
    tf::Scale(atmos, atNightAmbient, mult, nightAmbS);
    tf::Scale(atmos, atNightSun, mult, nightSunS);
}

void NoFog(const Ctx& c, Object* atmos) {
    bool on = c.on("no_fog") && atmos && !Flag(lpOverlook);
    tf::Force(on ? atmos : nullptr, atVisibility, 4000.0f, on, fogS);
    tf::SetFlag(on ? atmos : nullptr, atOverride, true, on, fogFlag);
}

void ReleaseFog() {
    tf::Unscale(fogS, atVisibility);
    tf::Unflag(fogFlag, atOverride);
}

void DropLamp() {
    Object* go = lamp.go.get();
    if (un::Alive(go)) un::Destroy(go);
    lamp.go.reset();
    lamp.light.reset();
    lamp.written = -1.0f;
}

void CaveLight(const Ctx& c) {
    float k = std::clamp(c.value("cave_light", 0.0f), 0.0f, 3.0f);
    if (k < 0.05f) {
        DropLamp();
        return;
    }
    Object* go = lamp.go.get();
    Object* li = lamp.light.get();
    if (!un::Alive(go) || !un::Alive(li)) {
        DropLamp();
        un::Class* lightCls = Cls("UnityEngine.Light");
        if (!lightCls || !lightSetIntensity.ok() || c.now < lampRetry) return;
        lampRetry = c.now + 2.0;
        go = un::NewGameObject("CaveLight");
        if (!go) return;
        li = un::AddComponent(go, lightCls);
        if (!un::Alive(li)) {
            un::Destroy(go);
            return;
        }
        lamp.go.set(go);
        lamp.light.set(li);
        float range = 100.0f;
        if (lightSetRange.ok()) lightSetRange.Call(li, {&range});
    }
    if (k != lamp.written) {
        lightSetIntensity.Call(li, {&k});
        lamp.written = k;
    }
    un::SetPosition(go, un::Add(c.w->camPos, Vec3{0, 1.0f, 0}));
}

void PaintLight(Object* light, const un::Color& col, bool fresh, const un::Color& written, un::Color& base) {
    if (!un::Alive(light) || !lightGetColor.ok() || !lightSetColor.ok()) return;
    un::Color cur = lightGetColor.Val<un::Color>(light, {}, col);
    if (fresh || !SameColor(cur, written)) base = cur;
    if (!SameColor(cur, col)) {
        un::Color v = col;
        lightSetColor.Call(light, {&v});
    }
}

void UnpaintLight(Object* light, const un::Color& written, const un::Color& base) {
    if (!un::Alive(light) || !lightGetColor.ok() || !lightSetColor.ok()) return;
    bool good = false;
    Object* r = lightGetColor.Call(light, {}, &good);
    if (!good || !SameColor(mono::Result<un::Color>(r, base), written)) return;
    un::Color v = base;
    lightSetColor.Call(light, {&v});
}

void UncolorTorch(Torch& t) {
    if (!t.colored) return;
    t.colored = false;
    Object* o = t.obj.get();
    if (!un::Alive(o)) return;
    UnpaintLight(tf::FieldObj(o, blMain), t.written, t.mainBase);
    UnpaintLight(tf::FieldObj(o, blFill), t.written, t.fillBase);
}

void ReleaseTorch(Torch& t) {
    tf::Unscale(t.high, blHigh);
    UncolorTorch(t);
    t.obj.reset();
}

void ReleaseTorches() {
    for (Torch& t : torches) ReleaseTorch(t);
    torches.clear();
}

void Flashlight(const Ctx& c) {
    float bright = std::clamp(c.value("torch_brightness", 1.0f), 1.0f, 5.0f);
    float hue = std::clamp(c.value("torch_color", 0.0f), 0.0f, 360.0f);
    if (bright < 1.001f && hue < 0.5f) {
        if (!torches.empty()) ReleaseTorches();
        return;
    }
    if (c.now >= nextTorchScan) {
        nextTorchScan = c.now + 1.0;
        un::Class* cls = Cls("TheForest.Items.World.BatteryBasedLight");
        std::vector<Object*> found;
        if (cls) found = un::ComponentsInChildren(c.w->player, cls, true);
        for (auto it = torches.begin(); it != torches.end();) {
            Object* o = it->obj.get();
            if (!un::Alive(o) || std::find(found.begin(), found.end(), o) == found.end()) {
                ReleaseTorch(*it);
                it = torches.erase(it);
            } else {
                ++it;
            }
        }
        for (Object* o : found) {
            if (torches.size() >= 4) break;
            bool known = false;
            for (const Torch& t : torches)
                if (t.obj.get() == o) known = true;
            if (known || !un::Alive(o)) continue;
            Torch t;
            t.obj.set(o);
            torches.push_back(std::move(t));
        }
    }
    un::Color want = un::Hsv(hue / 360.0f, 0.65f, 1.0f);
    for (Torch& t : torches) {
        Object* o = t.obj.get();
        if (!un::Alive(o)) continue;
        tf::Scale(o, blHigh, bright, t.high);
        if (hue >= 0.5f) {
            PaintLight(tf::FieldObj(o, blMain), want, !t.colored, t.written, t.mainBase);
            PaintLight(tf::FieldObj(o, blFill), want, !t.colored, t.written, t.fillBase);
            t.colored = true;
            t.written = want;
        } else {
            UncolorTorch(t);
        }
    }
}

void ReleaseWeather() {
    UnholdInt(freezeDice, wsDice);
    UnholdInt(freezeStop, wsDiceStop);
    UnholdInt(freezeRolls, wsStopRolls);
}

void FreezeWeather(const Ctx& c) {
    Object* ws = c.on("freeze_weather") && !c.guest() ? StaticObj(scWeather) : nullptr;
    if (!ws || !wsState.ok()) {
        ReleaseWeather();
        return;
    }
    int st = wsState.Get<int>(ws, 0);
    if (st == 3) {
        UnholdInt(freezeDice, wsDice);
        HoldInt(ws, wsDiceStop, 1, freezeStop);
        HoldInt(ws, wsStopRolls, 0, freezeRolls);
    } else if (st == 0 || st == 2) {
        UnholdInt(freezeStop, wsDiceStop);
        UnholdInt(freezeRolls, wsStopRolls);
        HoldInt(ws, wsDice, 0, freezeDice);
    } else {
        ReleaseWeather();
    }
}

void StopRain(Object* ws) {
    wsDiceStop.Set<int>(ws, 2);
    wsStopRolls.Set<int>(ws, wsMinDuration.Get<int>(ws, 1));
    if (wsTryRain.ok()) wsTryRain.Call(ws);
}

void ClearTargets(Object* ws) {
    wsOvercast.Set<float>(ws, 0.1f);
    wsSaturation.Set<float>(ws, 2.2f);
    wsSkyColor.Set<float>(ws, 0.0f);
    wsCoverage.Set<float>(ws, -0.2f);
    wsOpacity.Set<float>(ws, 0.9f);
}

void Rain(const Ctx& c, int type) {
    Object* ws = StaticObj(scWeather);
    if (!ws || !wsState.ok()) {
        c.Note("The weather is not ready yet");
        return;
    }
    int dice = type == 1 ? 2 : type == 2 ? 3 : 4;
    int st = wsState.Get<int>(ws, 0);
    if (st == 3) {
        if (!wsAllOff.ok() || !wsTurnOn.ok()) return;
        wsAllOff.Call(ws);
        wsTurnOn.Call(ws, {&type});
        wsDice.Set<int>(ws, dice);
        c.Note(type == 1 ? "The rain turns light" : "The rain turns heavy");
        return;
    }
    if (st == 1) {
        wsDice.Set<int>(ws, dice);
        wsDiceStop.Set<int>(ws, 1);
        c.Note("Clouds are coming, rain starts soon");
        return;
    }
    if (!wsForceRain.ok()) return;
    wsForceRain.Call(ws, {&dice});
    c.Note("Clouds are coming, rain starts soon");
}

void ClearSky(const Ctx& c) {
    Object* ws = StaticObj(scWeather);
    if (!ws || !wsState.ok()) {
        c.Note("The weather is not ready yet");
        return;
    }
    int st = wsState.Get<int>(ws, 0);
    if (st == 3) {
        StopRain(ws);
        c.Note("The rain stops and the sky clears");
        return;
    }
    if (st == 1) {
        wsState.Set<int>(ws, 2);
        wsDiceStop.Set<int>(ws, 1);
        wsStopRolls.Set<int>(ws, 0);
    }
    ClearTargets(ws);
    c.Note("The sky clears");
}

void Cloudy(const Ctx& c) {
    Object* ws = StaticObj(scWeather);
    if (!ws || !wsState.ok()) {
        c.Note("The weather is not ready yet");
        return;
    }
    int st = wsState.Get<int>(ws, 0);
    if (st == 3) {
        c.Note("It is raining. Press Clear sky first");
        return;
    }
    if (st == 1) {
        c.Note("Clouds are already coming");
        return;
    }
    int dice = 6;
    if (wsForceRain.ok()) wsForceRain.Call(ws, {&dice});
    c.Note("Clouds are coming");
}

std::vector<Object*> EnemyObjects(Object* mc, bool guest) {
    std::vector<Object*> out;
    std::unordered_set<Object*> seen;
    auto scan = [&](un::Fd& list) {
        for (Object* go : un::ListItems(list.Ref(mc))) {
            if (out.size() >= 256) return;
            if (un::Alive(go) && seen.insert(go).second && un::ActiveInHierarchy(go)) out.push_back(go);
        }
    };
    if (guest) scan(mcNet);
    else
        for (un::Fd& list : mcLists) scan(list);
    return out;
}

bool Dead(Object* eh) { return !eh || ehHealth.Get<int>(eh, 1) < 1 || ehDead.Get<uint8_t>(eh, 0) != 0; }

void GuestKill(Object* go) {
    un::Class* beCls = Cls("BoltEntity");
    Object* be = beCls ? un::GetComponent(go, beCls) : nullptr;
    if (!un::Alive(be) || !pheCreate.ok() || !pheTarget.ok() || !pheHit.ok() || !evSend.ok()) return;
    int onlyServer = 6;
    Object* ev = pheCreate.Call(nullptr, {&onlyServer});
    if (!ev) return;
    int hit = 10000, zero = 0;
    pheTarget.Call(ev, {be});
    pheHit.Call(ev, {&hit});
    if (pheDir.ok()) pheDir.Call(ev, {&zero});
    if (pheType.ok()) pheType.Call(ev, {&zero});
    if (pheCombo.ok()) pheCombo.Call(ev, {&zero});
    evSend.Call(ev);
}

void PushJob(Do what, Object* o, int arg = 0) {
    if (!o || jobs.size() >= 128) return;
    Job j;
    j.what = what;
    j.obj.set(o);
    j.arg = arg;
    jobs.push_back(std::move(j));
}

void KillAllEnemies(const Ctx& c) {
    Object* mc = StaticObj(scMutants);
    std::vector<Object*> found = mc ? EnemyObjects(mc, c.guest()) : std::vector<Object*>{};
    int queued = 0;
    for (Object* go : found) {
        if (queued >= 64) break;
        PushJob(Do::Kill, go);
        ++queued;
    }
    if (queued == 0) c.Note("No enemies found");
    else c.Note(std::to_string(queued) + (queued == 1 ? " enemy" : " enemies") + " found");
}

Object* ClosestEnemy(const Ctx& c) {
    Object* mc = StaticObj(scMutants);
    if (!mc) return nullptr;
    std::vector<std::pair<float, Object*>> found;
    for (Object* go : EnemyObjects(mc, c.guest())) {
        float d = un::Dist(un::Position(go), c.w->pos);
        if (std::isfinite(d)) found.push_back({d, go});
    }
    std::sort(found.begin(), found.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
    int checked = 0;
    for (const auto& f : found) {
        if (checked++ >= 8) break;
        if (c.guest() || !Dead(First(f.second, "EnemyHealth"))) return f.second;
    }
    return nullptr;
}

void KillEndBoss(const Ctx& c) {
    Object* boss = FindGo("girl_base");
    Object* tr = un::TransformOf(boss);
    Object* parent = tr && trParent.ok() ? trParent.Call(tr) : nullptr;
    Object* go = un::GameObjectOf(parent);
    if (!go) {
        c.Note("The final boss is not here");
        return;
    }
    SendQuiet(go, "killThisEnemy");
    c.Note("The final boss was killed");
}

void StopNoEnemies(bool inWorld) {
    tf::Unflag(noEnemiesFlag, chNoEnemies);
    if (enemiesRemoved && inWorld && !Flag(chGetNoEnemies)) {
        Object* mc = StaticObj(scMutants);
        if (mc && mcSetupFamilies.ok()) mcSetupFamilies.Call(mc);
    }
    enemiesRemoved = false;
}

void NoEnemies(const Ctx& c) {
    bool on = c.on("no_enemies") && !c.guest() && c.gameCheats();
    if (!on) {
        StopNoEnemies(true);
        return;
    }
    tf::SetFlag(nullptr, chNoEnemies, true, true, noEnemiesFlag);
    if (enemiesRemoved) return;
    Object* mc = StaticObj(scMutants);
    Object* runner = StaticObj(scRunner);
    if (!mc || !runner || !mcRemoveAll.ok() || !mbStartCoroutine.ok()) return;
    Object* routine = mcRemoveAll.Call(mc);
    if (routine) mbStartCoroutine.Call(runner, {routine});
    enemiesRemoved = true;
}

Object* LoadPrefab(const char* name) {
    un::Class* goCls = Cls("UnityEngine.GameObject");
    if (!goCls || !resLoad.ok()) return nullptr;
    Object* path = mono::NewString(name);
    Object* type = un::TypeOf(goCls);
    Object* prefab = path && type ? resLoad.Call(nullptr, {path, type}) : nullptr;
    return un::Alive(prefab) ? prefab : nullptr;
}

Object* NewSpawner(Vec3 p, bool single) {
    un::Class* smCls = Cls("spawnMutants");
    if (!smCls || !objInstantiate.ok()) return nullptr;
    Object* prefab = single ? LoadPrefab("instantMutantSpawnerDC") : nullptr;
    if (!prefab) prefab = LoadPrefab("instantMutantSpawner");
    if (!prefab) return nullptr;
    Quat q{};
    Object* go = objInstantiate.Call(nullptr, {prefab, &p, &q});
    if (!un::Alive(go)) return nullptr;
    Object* sm = un::GetComponent(go, smCls);
    if (!sm) {
        un::Destroy(go);
        return nullptr;
    }
    for (un::Fd& f : smAmounts) f.Set<int>(sm, 0);
    for (un::Fd* f : {&smLeader, &smPale, &smPainted, &smSkinned, &smDynamite, &smOld, &smBossBaby}) f->Set<uint8_t>(sm, 0);
    return sm;
}

void SpawnNow(const Ctx& c, Object* sm) {
    if (Flag(lpInCaves) || !smDoSpawn.ok() || !mbStartCoroutine.ok() || !smDays.ok()) return;
    bool ok = false;
    Object* routine = smDoSpawn.Call(sm, {}, &ok);
    if (!ok || !routine) return;
    ok = false;
    mbStartCoroutine.Call(sm, {routine}, &ok);
    if (!ok) return;
    smDays.Set<int>(sm, INT_MAX);
    if (started.size() >= 64) started.pop_front();
    Started s;
    s.sm.set(sm);
    s.at = c.now + 1.5;
    started.push_back(std::move(s));
}

void StopChecks(bool all, double now) {
    Object* name = nullptr;
    while (!started.empty() && (all || now >= started.front().at)) {
        Object* sm = started.front().sm.get();
        if (un::Alive(sm) && mbCancelInvoke.ok()) {
            if (!name) name = mono::NewString("checkSpawn");
            if (name) mbCancelInvoke.Call(sm, {name});
        }
        started.pop_front();
    }
}

bool SpawnEnemy(const Ctx& c, const MutantKind& k, int amount, int slot) {
    Vec3 fwd = FlatForward(c);
    Vec3 side{fwd.z, 0, -fwd.x};
    Vec3 p = un::Add(un::Add(c.w->pos, un::Mul(fwd, 10.0f)), un::Mul(side, (float)slot * 6.0f));
    p.y += 1.0f;
    Object* sm = NewSpawner(p, k.family == 0);
    if (!sm) return false;
    if (k.family == 0) {
        if (k.amount >= 0 && k.amount < (int)(sizeof(smAmounts) / sizeof(smAmounts[0]))) smAmounts[k.amount].Set<int>(sm, std::clamp(amount, 1, 5));
        if (k.pale) smPale.Set<uint8_t>(sm, 1);
        if (k.painted) smPainted.Set<uint8_t>(sm, 1);
        if (k.skinned) smSkinned.Set<uint8_t>(sm, 1);
        if (k.dynamite) smDynamite.Set<uint8_t>(sm, 1);
        SpawnNow(c, sm);
        return true;
    }
    smLeader.Set<uint8_t>(sm, 1);
    if (k.family == 1 || k.family == 2) {
        smAmounts[kFemale].Set<int>(sm, 1);
        smAmounts[kMale].Set<int>(sm, 4);
        if (k.family == 2) smPainted.Set<uint8_t>(sm, 1);
    } else if (k.family == 3) {
        smAmounts[kPale].Set<int>(sm, 2);
        smAmounts[kSkinnyPale].Set<int>(sm, 3);
        smPale.Set<uint8_t>(sm, 1);
        smSkinned.Set<uint8_t>(sm, 1);
    } else {
        smAmounts[kFemaleSkinny].Set<int>(sm, 2);
        smAmounts[kMaleSkinny].Set<int>(sm, 3);
    }
    SpawnNow(c, sm);
    return true;
}

Object* CreaturePool() {
    Object* pools = pmPools.ok() ? pmPools.Static() : nullptr;
    if (!pools || !poolsHas.ok() || !poolsGet.ok()) return nullptr;
    Object* key = mono::NewString("creatures");
    if (!key || !poolsHas.Bool(pools, {key})) return nullptr;
    Object* pool = poolsGet.Call(pools, {key});
    return un::Alive(pool) ? pool : nullptr;
}

Vec3 AnimalSpot(const Ctx& c, int slot) {
    Vec3 fwd = FlatForward(c);
    Vec3 side{fwd.z, 0, -fwd.x};
    return un::Add(un::Add(c.w->pos, un::Mul(fwd, 3.0f)), un::Mul(side, (float)(slot % 5 - 2) * 0.8f));
}

bool GuestBunny(const Ctx& c, int slot) {
    if (!sbCreate.ok() || !sbPos.ok() || !evSend.ok()) return false;
    uint8_t onlyServer = 6;
    Object* ev = sbCreate.Call(nullptr, {&onlyServer});
    if (!ev) return false;
    Vec3 p = AnimalSpot(c, slot);
    Quat q{};
    sbPos.Call(ev, {&p});
    if (sbRot.ok()) sbRot.Call(ev, {&q});
    bool ok = false;
    evSend.Call(ev, {}, &ok);
    return ok;
}

bool GuestCan(const std::string& id) { return id == "rabbit"; }

const char* const kStatueNets[] = {"mutant_male_net", "mutant_female_net", "male_creepy_net", "female_creepy_net", "mutant_baby_net",
                                   "mutant_creepy_fat_net"};
un::Fd statueIds[] = {{"BoltPrefabs", "mutant_male_net"},   {"BoltPrefabs", "mutant_female_net"}, {"BoltPrefabs", "male_creepy_net"},
                      {"BoltPrefabs", "female_creepy_net"}, {"BoltPrefabs", "mutant_baby_net"},   {"BoltPrefabs", "mutant_creepy_fat_net"}};
enum { kNetMale, kNetFemale, kNetArmsy, kNetVags, kNetBaby, kNetFat };

int PruneStatues() {
    statues.erase(std::remove_if(statues.begin(), statues.end(), [](const un::Hold& h) { return !un::Alive(h.get()); }), statues.end());
    return (int)statues.size();
}

void AddStatues(int net, const char* look, int count, int& slot) {
    for (int i = 0; i < count && statueQueue.size() < (size_t)kStatueMax; ++i) statueQueue.push_back({net, look, slot++});
}

void QueueStatues(const Ctx& c, const std::string& id, int amount) {
    int index = -1;
    for (int i = 0; i < (int)(sizeof(kKinds) / sizeof(kKinds[0])); ++i)
        if (id == kKinds[i].id) index = i;
    if (index < 0) return;
    const MutantKind& k = kKinds[index];
    int n = std::clamp(amount, 1, 5);
    int slot = 0;
    std::string kid = k.id;
    if (k.family == 1 || k.family == 2) {
        const char* look = k.family == 2 ? "paint" : nullptr;
        AddStatues(kNetMale, look, 5, slot);
        AddStatues(kNetFemale, look, 1, slot);
    } else if (k.family == 3) {
        AddStatues(kNetMale, "pale", 6, slot);
    } else if (k.family == 4) {
        AddStatues(kNetMale, "skinny", 4, slot);
        AddStatues(kNetFemale, "skinny", 2, slot);
    } else if (kid == "armsy") AddStatues(kNetArmsy, nullptr, n, slot);
    else if (kid == "vags") AddStatues(kNetVags, nullptr, n, slot);
    else if (kid == "baby") AddStatues(kNetBaby, nullptr, n, slot);
    else if (kid == "fat") AddStatues(kNetFat, nullptr, n, slot);
    else {
        bool female = kid.find("female") != std::string::npos;
        const char* look = nullptr;
        if (k.painted) look = "paint";
        else if (kid == "dynamite") look = "dynamite";
        else if (kid == "fireman") look = "fire";
        else if (kid.find("skinny") != std::string::npos) look = "skinny";
        else if (k.pale) look = "pale";
        AddStatues(female ? kNetFemale : kNetMale, look, n, slot);
    }
    if (Flag(lpInCaves)) c.Note("Statues show up where you stand, also in caves");
}

Vec3 StatueSpot(const Ctx& c, int slot, Quat& rot) {
    Vec3 fwd = FlatForward(c);
    Vec3 side{fwd.z, 0, -fwd.x};
    Vec3 p = un::Add(un::Add(c.w->pos, un::Mul(fwd, 4.0f)), un::Mul(side, (float)(slot % 6 - 2.5f) * 1.4f));
    p = un::Add(p, un::Mul(fwd, (float)(slot / 6) * 1.6f));
    Vec3 from{p.x, p.y + 3.0f, p.z};
    Vec3 down{0, -1, 0};
    RayHit hit;
    float dist = 12.0f;
    int mask = ~(1 << 2);
    int ignoreTriggers = 1;
    if (physRay.ok() && physRay.Bool(nullptr, {&from, &down, &hit, &dist, &mask, &ignoreTriggers}) && un::Finite(hit.point))
        p = hit.point;
    rot = un::LookRotation(un::Mul(fwd, -1.0f), {0, 1, 0});
    return p;
}

void StatueLook(Object* be, const char* look) {
    un::Class* syncCls = Cls("CoopMutantMaterialSync");
    Object* go = un::GameObjectOf(be);
    if (!syncCls || !go || !mmsMaterials.ok() || !msSetMaterial.ok()) return;
    std::vector<Object*> syncs = un::ComponentsInChildren(go, syncCls, true);
    if (syncs.empty()) return;
    Object* mats = mmsMaterials.Ref(syncs[0]);
    size_t n = mats ? mono::Length(mats) : 0;
    if (!statueLooksLogged && n > 0) {
        statueLooksLogged = true;
        std::string names;
        for (size_t i = 0; i < n && i < 24; ++i) names += (i ? ", " : "") + un::Name(mono::At(mats, i));
        LOG("statue looks: %s", names.c_str());
    }
    if (!look) return;
    int pick = -1;
    for (size_t i = 0; i < n && pick < 0; ++i) {
        std::string name = un::Name(mono::At(mats, i));
        std::transform(name.begin(), name.end(), name.begin(), [](unsigned char ch) { return (char)std::tolower(ch); });
        if (name.find(look) != std::string::npos) pick = (int)i;
    }
    Object* inner = beInner.Ref(be);
    Object* state = inner ? entSerializer.Ref(inner) : nullptr;
    if (pick >= 0 && state) msSetMaterial.CallV(state, {&pick});
}

bool MakeStatue(const Ctx& c, const StatueReq& r) {
    if (r.net < 0 || r.net >= (int)(sizeof(statueIds) / sizeof(statueIds[0])) || !boltMake.ok() || !pdFind.ok()) return false;
    un::Fd& idField = statueIds[r.net];
    if (!idField.ok()) return false;
    int id = idField.StaticVal<int>(-1);
    if (id < 0) return false;
    bool ok = false;
    Object* prefab = pdFind.Call(nullptr, {&id}, &ok);
    un::Class* beCls = Cls("BoltEntity");
    Object* be = ok && un::Alive(prefab) && beCls ? un::GetComponent(prefab, beCls) : nullptr;
    if (!be || !beClientOk.ok()) return false;
    if (!beClientOk.Get<uint8_t>(be, 0)) {
        LOG("statue %s: the game doesn't let guests make it", kStatueNets[r.net]);
        return false;
    }
    Quat rot{};
    Vec3 pos = StatueSpot(c, r.slot, rot);
    bool made = false;
    Object* entity = boltMake.Call(nullptr, {prefab, &pos, &rot}, &made);
    if (!made || !un::Alive(entity)) return false;
    un::Hold h;
    h.set(un::GameObjectOf(entity));
    statues.push_back(std::move(h));
    StatueLook(entity, r.look);
    return true;
}

void StatueWork(const Ctx& c) {
    if (statueQueue.empty() || c.now < nextSpawn) return;
    if (!c.guest()) {
        statueQueue.clear();
        return;
    }
    if (PruneStatues() >= kStatueMax) {
        statueQueue.clear();
        c.Note("You have " + std::to_string(kStatueMax) + " statues already. Remove some first");
        return;
    }
    if (!UnderCap(statueTimes, c.now, 1, kStatuePerMinute)) {
        statueQueue.clear();
        c.Note("That is a lot of statues at once. Wait a minute, then try again");
        return;
    }
    StatueReq r = statueQueue.front();
    statueQueue.pop_front();
    nextSpawn = c.now + 0.15;
    if (!MakeStatue(c, r)) {
        statueQueue.clear();
        c.Note("That one can't be spawned as a guest");
    }
}

void RemoveStatues(const Ctx* c) {
    int removed = 0;
    for (un::Hold& h : statues) {
        Object* go = h.get();
        if (!un::Alive(go) || !boltKill.ok()) continue;
        bool ok = false;
        boltKill.Call(nullptr, {go}, &ok);
        if (ok) ++removed;
    }
    statues.clear();
    statueQueue.clear();
    if (!c) return;
    if (removed == 0) c->Note(c->guest() ? "You have no statues to remove" : "Only guests make statues. As host, use Kill all enemies");
    else c->Note(std::to_string(removed) + (removed == 1 ? " statue removed" : " statues removed"));
}

bool SpawnAnimal(const Ctx& c, const AnimalKind& a, int slot) {
    Object* pool = CreaturePool();
    if (!pool || !spSpawn.ok() || !prefabsHas.ok()) return false;
    std::string prefab = std::string(a.id) + "Go";
    Object* name = mono::NewString(prefab.c_str());
    Object* prefabs = spPrefabs.Ref(pool);
    if (!name || !prefabs || !prefabsHas.Bool(prefabs, {name})) {
        c.Note(std::string(a.name) + " can't be spawned in this version of the game");
        return false;
    }
    Vec3 p = AnimalSpot(c, slot);
    Quat q{};
    Object* tr = spSpawn.Call(pool, {name, &p, &q});
    if (!un::Alive(tr)) return false;
    if (Server() && ascAttach.ok()) {
        Object* go = un::GameObjectOf(tr);
        un::Class* serverCls = Cls("CoopAnimalServer");
        if (go && serverCls && un::GetComponent(go, serverCls)) ascAttach.Call(nullptr, {nullptr, go});
    }
    return true;
}

void QueueEnemy(const Ctx& c, const std::string& id, int amount) {
    int index = -1;
    for (int i = 0; i < (int)(sizeof(kKinds) / sizeof(kKinds[0])); ++i)
        if (id == kKinds[i].id) index = i;
    if (index < 0) return;
    if (Flag(chGetNoEnemies)) {
        c.Note("Enemies are switched off in this game, so nothing can spawn");
        return;
    }
    if (Flag(gsPeaceful)) {
        c.Note("Enemies can't spawn in peaceful mode");
        return;
    }
    if (Flag(lpInCaves)) c.Note("Enemies show up when you leave the cave");
    const MutantKind& k = kKinds[index];
    if (k.family == 0) {
        if (spawns.size() < 12) spawns.push_back({true, index, std::clamp(amount, 1, 5), 0});
    } else {
        int n = std::clamp(amount, 1, 3);
        for (int i = 0; i < n && spawns.size() < 12; ++i) spawns.push_back({true, index, 1, i});
    }
}

void QueueAnimal(const std::string& id, int amount) {
    int index = -1;
    for (int i = 0; i < (int)(sizeof(kAnimals) / sizeof(kAnimals[0])); ++i)
        if (id == kAnimals[i].id) index = i;
    if (index < 0) return;
    int n = std::clamp(amount, 1, 10);
    for (int i = 0; i < n && spawns.size() < 30; ++i) spawns.push_back({false, index, 1, i});
}

void SpawnWork(const Ctx& c) {
    if (spawns.empty() || c.now < nextSpawn) return;
    SpawnReq r = spawns.front();
    spawns.pop_front();
    bool guest = c.guest();
    bool animalOk = !r.enemy && r.kind >= 0 && r.kind < (int)(sizeof(kAnimals) / sizeof(kAnimals[0]));
    if (guest && !(animalOk && GuestCan(kAnimals[r.kind].id))) return;
    bool isEnemy = r.enemy;
    bool family = isEnemy && r.kind >= 0 && r.kind < (int)(sizeof(kKinds) / sizeof(kKinds[0])) && kKinds[r.kind].family != 0;
    int weight = isEnemy ? (family ? 5 : std::max(1, r.amount)) : 1;
    if (!UnderCap(isEnemy ? enemyTimes : animalTimes, c.now, weight, isEnemy ? 40 : guest ? 20 : 60)) {
        spawns.erase(std::remove_if(spawns.begin(), spawns.end(), [isEnemy](const SpawnReq& s) { return s.enemy == isEnemy; }), spawns.end());
        c.Note("That is a lot of spawns at once. Wait a minute, then try again");
        return;
    }
    if (r.enemy) {
        nextSpawn = c.now + 0.1;
        if (r.kind >= 0 && r.kind < (int)(sizeof(kKinds) / sizeof(kKinds[0])) && !SpawnEnemy(c, kKinds[r.kind], r.amount, r.slot))
            c.Note("Enemies could not be spawned here");
    } else if (guest) {
        nextSpawn = c.now + 0.1;
        if (!GuestBunny(c, r.slot)) {
            spawns.erase(std::remove_if(spawns.begin(), spawns.end(), [](const SpawnReq& s) { return !s.enemy; }), spawns.end());
            c.Note("Rabbits could not be spawned here");
        }
    } else {
        nextSpawn = c.now + 0.05;
        if (animalOk && !SpawnAnimal(c, kAnimals[r.kind], r.slot)) {
            spawns.erase(std::remove_if(spawns.begin(), spawns.end(), [](const SpawnReq& s) { return !s.enemy; }), spawns.end());
        }
    }
}

std::vector<Object*> LiveAnimals() {
    std::vector<Object*> out;
    un::Class* cls = Cls("animalHealth");
    if (!cls) return out;
    for (Object* ah : un::FindAll(cls)) {
        if (out.size() >= 256) break;
        if (un::Alive(ah) && anHealth.Get<int>(ah, 0) > 0 && un::ActiveInHierarchy(ah)) out.push_back(ah);
    }
    return out;
}

void KillAllAnimals(const Ctx& c) {
    int queued = 0;
    for (Object* ah : LiveAnimals()) {
        if (queued >= 64) break;
        PushJob(Do::AnimalDie, ah);
        ++queued;
    }
    if (queued == 0) c.Note("No animals found");
    else c.Note(std::to_string(queued) + (queued == 1 ? " animal" : " animals") + " found");
}

void KillClosestAnimal(const Ctx& c) {
    Object* best = nullptr;
    float bestD = 1e9f;
    for (Object* ah : LiveAnimals()) {
        float d = un::Dist(un::Position(ah), c.w->pos);
        if (std::isfinite(d) && d < bestD) {
            bestD = d;
            best = ah;
        }
    }
    if (!best) {
        c.Note("No animals found");
        return;
    }
    PushJob(Do::AnimalHit, best);
}

bool AnimalsParked() {
    un::Class* cls = Cls("disableCoopAnimalsController");
    if (!cls || !dcaDisabled.ok()) return false;
    for (Object* d : un::FindAll(cls))
        if (dcaDisabled.Get<uint8_t>(d, 0) != 0) return true;
    return false;
}

void ReleaseSwitched(Switched& s, bool birds) {
    Object* o = s.obj.get();
    if (s.off && un::Alive(o)) {
        if (birds) {
            if (!un::Enabled(o)) un::SetEnabled(o, true);
        } else if (goActiveSelf.ok() && !goActiveSelf.Bool(o) && !AnimalsParked()) {
            un::SetActive(o, true);
        }
    }
    s.off = false;
    s.obj.reset();
    s.next = 0;
}

void NoAnimals(const Ctx& c) {
    if (!c.on("no_animals") || c.guest()) {
        ReleaseSwitched(noAnimals, false);
        return;
    }
    if (c.now < noAnimals.next) return;
    noAnimals.next = c.now + 1.0;
    Object* sp = noAnimals.obj.get();
    if (noAnimals.obj.held() && !un::Alive(sp)) {
        noAnimals.obj.reset();
        noAnimals.off = false;
        sp = nullptr;
    }
    if (!sp) {
        sp = FindGo("CoopAnimalSpawner");
        if (sp) noAnimals.obj.set(sp);
    }
    if (sp && goActiveSelf.ok() && goActiveSelf.Bool(sp)) {
        un::SetActive(sp, false);
        noAnimals.off = true;
    }
    Object* pool = CreaturePool();
    un::Class* adCls = Cls("AnimalDespawner");
    un::Class* serverCls = Cls("CoopAnimalServer");
    if (!pool || !adCls || !serverCls || !adUpdate.ok() || !spIsSpawned.ok()) return;
    int done = 0;
    for (Object* ad : un::FindAll(adCls)) {
        if (done >= 24) break;
        Object* tr = un::TransformOf(ad);
        if (!tr || !un::GetComponent(ad, serverCls) || !spIsSpawned.Bool(pool, {tr})) continue;
        uint8_t testPlayer = 0;
        adUpdate.Call(ad, {&testPlayer});
        ++done;
    }
}

void NoBirds(const Ctx& c) {
    if (!c.on("no_birds") || c.guest()) {
        ReleaseSwitched(noBirds, true);
        return;
    }
    if (c.now < noBirds.next) return;
    noBirds.next = c.now + 1.0;
    Object* bc = noBirds.obj.get();
    if (noBirds.obj.held() && !un::Alive(bc)) {
        noBirds.obj.reset();
        noBirds.off = false;
        bc = nullptr;
    }
    if (!bc) {
        un::Class* cls = Cls("lb_BirdController");
        Object* go = FindGo("_livingBirdsController");
        bc = go && cls ? un::GetComponent(go, cls) : nullptr;
        if (bc) noBirds.obj.set(bc);
    }
    if (bc && un::Enabled(bc)) {
        if (bcDespawnAll.ok()) bcDespawnAll.Call(bc);
        un::SetEnabled(bc, false);
        noBirds.off = true;
    }
}

Object* RootOf(Object* o) {
    Object* tr = un::TransformOf(o);
    Object* root = tr && trRoot.ok() ? trRoot.Call(tr) : nullptr;
    return un::Alive(root) ? root : tr;
}

std::string PlayerName(Object* go, size_t index) {
    int id = un::InstanceId(go);
    auto it = nameCache.find(id);
    if (it != nameCache.end()) return it->second;
    std::string name;
    un::Class* stateCls = Cls("PlayerState");
    un::Class* beCls = Cls("BoltEntity");
    Object* be = beCls ? un::GetComponent(go, beCls) : nullptr;
    Object* ent = be ? beInner.Ref(be) : nullptr;
    Object* st = ent ? entSerializer.Ref(ent) : nullptr;
    if (!st || !un::IsA(st, stateCls)) {
        Object* pn = First(go, "TheForest.UI.Multiplayer.PlayerName");
        st = pn ? pnState.Ref(pn) : nullptr;
    }
    if (st && un::IsA(st, stateCls) && psName.ok()) name = mono::Str(psName.Call(st));
    if (name.empty()) return "Player " + std::to_string(index);
    if (nameCache.size() > 32) nameCache.clear();
    nameCache[id] = name;
    return name;
}

std::vector<Object*> OtherPlayers(const Ctx& c) {
    std::vector<Object*> out;
    Object* tracker = StaticObj(scTracker);
    if (!tracker) return out;
    Object* myRoot = RootOf(c.w->player);
    for (Object* go : un::ListItems(stPlayers.Ref(tracker))) {
        if (out.size() >= 16) break;
        if (!un::Alive(go) || go == c.w->player || !un::ActiveInHierarchy(go)) continue;
        if (myRoot && RootOf(go) == myRoot) continue;
        out.push_back(go);
    }
    return out;
}

void ReadPlayers(const Ctx& c) {
    if (c.now < nextPlayers) return;
    nextPlayers = c.now + 1.0;
    std::vector<PlayerRow> out;
    for (Object* go : OtherPlayers(c)) {
        PlayerRow r;
        r.id = un::InstanceId(go);
        r.name = PlayerName(go, out.size() + 1);
        out.push_back(std::move(r));
    }
    if (out != players) {
        players = std::move(out);
        playersDirty = true;
    }
}

void GoToPlayer(const Ctx& c, const std::string& id) {
    if (c.w->dead) return;
    if (Flag(lpEndgame)) {
        c.Note("Teleport is not possible right now");
        return;
    }
    std::string key = id.size() > 2 ? id.substr(2) : std::string();
    Object* target = nullptr;
    for (Object* go : OtherPlayers(c))
        if (!key.empty() && std::to_string(un::InstanceId(go)) == key) target = go;
    if (!target) {
        c.Note("That player is not here anymore");
        return;
    }
    Vec3 p = un::Position(target);
    if (!un::Finite(p)) return;
    Vec3 away = un::Sub(c.w->pos, p);
    away.y = 0.0f;
    away = un::Norm(away);
    if (un::Len(away) < 0.5f) away = Vec3{1, 0, 0};
    Vec3 spot = un::Add(p, un::Add(un::Mul(away, 1.0f), Vec3{0, 0.5f, 0}));
    bool ok = false;
    float ground = Ground(p, ok);
    bool toCave = ok ? p.y < ground - 4.0f : Flag(lpInCaves);
    MoveTo(c, spot, toCave);
}

bool Downed(Object* be) {
    Object* ent = beInner.Ref(be);
    Object* st = ent ? entSerializer.Ref(ent) : nullptr;
    return st && un::IsA(st, Cls("PlayerState")) && psView.Val<int>(st, {}, -1) == 7;
}

void Revive(const Ctx& c) {
    if (c.now < nextRevive) return;
    nextRevive = c.now + 2.0;
    un::Class* cls = Cls("TheForest.Networking.RespawnDeadTrigger");
    if (!Running() || !cls || !phCreate.ok() || !phItem.ok() || !phTarget.ok() || !evSend.ok() || !ebEntity.ok() || !psView.ok()) {
        c.Note("Nobody is knocked out");
        return;
    }
    int sent = 0;
    for (Object* t : un::FindAll(cls)) {
        if (sent >= 8) break;
        if (!un::Alive(t) || !un::ActiveInHierarchy(t)) continue;
        Object* be = ebEntity.CallV(t);
        if (!un::Alive(be) || (beOwner.ok() && beOwner.Bool(be)) || !Downed(be)) continue;
        int others = 4;
        Object* ev = phCreate.Call(nullptr, {&others});
        if (!ev) continue;
        int item = rdHeal.Get<int>(t, 0);
        phItem.Call(ev, {&item});
        phTarget.Call(ev, {be});
        evSend.Call(ev);
        ++sent;
    }
    if (sent == 0) c.Note("Nobody is knocked out");
    else c.Note(sent == 1 ? "Revived 1 player" : "Revived " + std::to_string(sent) + " players");
}

int SeedIndex(Object* garden, int kind) {
    static const char* const keys[] = {"aloe", "cone", "blue"};
    Object* seeds = gaSeeds.Ref(garden);
    size_t n = seeds ? mono::Length(seeds) : 0;
    for (size_t i = 0; i < n && i < 16; ++i) {
        Object* s = mono::At(seeds, i);
        if (!s || !dbById.ok()) continue;
        int itemId = sdItem.Get<int>(s, 0);
        Object* item = dbById.Call(nullptr, {&itemId});
        if (!item) continue;
        std::string name = mono::Str(itName.Ref(item));
        std::transform(name.begin(), name.end(), name.begin(), [](unsigned char ch) { return (char)std::tolower(ch); });
        if (name.find(keys[kind]) != std::string::npos) return (int)i;
    }
    return kind < (int)n ? kind : -1;
}

void PlantGardens(const Ctx& c, int kind) {
    un::Class* cls = Cls("Garden");
    if (!cls || !gaPlant.ok() || !trChildCount.ok()) return;
    int gardens = 0, seeds = 0;
    for (Object* g : un::FindAll(cls)) {
        if (gardens >= 64 || jobs.size() >= 120) break;
        if (!un::Alive(g) || !un::ActiveInHierarchy(g)) continue;
        int idx = SeedIndex(g, kind);
        if (idx < 0) continue;
        int free = 0;
        for (Object* spot : ArrayObjects(gaSpots.Ref(g), 16))
            if (trChildCount.Val<int>(spot, {}, 1) == 0) ++free;
        if (free == 0) continue;
        ++gardens;
        for (int i = 0; i < free; ++i) {
            PushJob(Do::Plant, g, idx);
            ++seeds;
        }
    }
    if (seeds == 0) c.Note("No empty garden spots found");
    else c.Note("Planting " + std::to_string(seeds) + (seeds == 1 ? " seed" : " seeds"));
}

void PlantOne(Object* garden, int idx) {
    if (!gaCurrent.ok()) return;
    int old = gaCurrent.Get<int>(garden, 0);
    gaCurrent.Set<int>(garden, idx);
    gaPlant.Call(garden);
    if (un::Alive(garden) && gaCurrent.Get<int>(garden, idx) == idx) gaCurrent.Set<int>(garden, old);
}

void SyncPlanted(Object* pile, float t) {
    if (!Running() || !ebEntity.ok() || !dpsSetPlanted.ok()) return;
    Object* be = ebEntity.CallV(pile);
    if (!un::Alive(be) || !beAttached.ok() || !beOwner.ok() || !beAttached.Bool(be) || !beOwner.Bool(be)) return;
    Object* ent = beInner.Ref(be);
    Object* st = ent ? entSerializer.Ref(ent) : nullptr;
    if (!st || !un::IsA(st, Cls("GardenDirtPileState"))) return;
    dpsSetPlanted.Call(st, {&t});
}

void GrowGarden(const Ctx& c) {
    un::Class* cls = Cls("TheForest.Buildings.World.GardenDirtPile");
    Object* clock = StaticObj(scClock);
    if (!cls || !clock || !dpGrowth.ok() || !dpPlanted.ok()) return;
    float now = ckElapsed.Get<float>(clock, 0.0f);
    int grown = 0;
    for (Object* p : un::FindAll(cls)) {
        if (grown >= 256) break;
        if (!un::Alive(p)) continue;
        float dur = dpDuration.Get<float>(p, 0.0f);
        if (!(dur > 0.0f) || !std::isfinite(dur)) continue;
        float want = now - dur * 3.05f;
        if (dpPlanted.Get<float>(p, want) > want) {
            dpPlanted.Set<float>(p, want);
            SyncPlanted(p, want);
        }
        dpGrowth.Call(p);
        ++grown;
    }
    if (grown == 0) c.Note("No garden plants found");
    else c.Note("Grew " + std::to_string(grown) + (grown == 1 ? " plant" : " plants"));
}

void ClearChildren(Object* tree) {
    Object* tr = un::TransformOf(tree);
    if (!tr || !trChildCount.ok() || !trChild.ok()) return;
    int n = std::min(trChildCount.Val<int>(tr, {}, 0), 64);
    std::vector<Object*> kids;
    for (int i = 0; i < n; ++i) {
        Object* k = trChild.Call(tr, {&i});
        if (un::Alive(k)) kids.push_back(k);
    }
    un::Class* ltCls = Cls("LOD_Trees");
    for (Object* k : kids) {
        Object* lt = ltCls ? un::GetComponent(k, ltCls) : nullptr;
        if (lt) {
            if (lbDespawn.ok()) lbDespawn.CallV(lt);
            if (ltSetView.ok()) ltSetView.Call(lt, {nullptr});
        }
        Object* go = un::GameObjectOf(k);
        if (go) un::Destroy(go);
    }
}

bool CutTree(Object* t, Object* grid, bool mp) {
    Object* lod = tf::FieldObj(t, tidLod);
    if (!lod || !un::Enabled(lod)) return false;
    if (mp) {
        if (tidDestroyed.ok()) tidDestroyed.Call(t);
        lbDontSpawn.Set<uint8_t>(lod, 1);
        Object* be = ebEntity.ok() ? ebEntity.CallV(t) : nullptr;
        if (un::Alive(be) && beFreeze.ok()) {
            uint8_t pause = 0;
            beFreeze.Call(be, {&pause});
        }
    }
    ClearChildren(t);
    if (lbDespawn.ok()) lbDespawn.CallV(lod);
    un::SetEnabled(lod, false);
    if (ltSetView.ok()) ltSetView.Call(lod, {nullptr});
    if (ltStump.ok()) ltStump.Call(lod);
    if (grid && gridCut.ok()) {
        Vec3 p = un::Position(t);
        gridCut.Call(grid, {&p});
    }
    return true;
}

bool RegrowTree(Object* t, Object* grid, bool mp) {
    Object* lod = tf::FieldObj(t, tidLod);
    if (!lod || un::Enabled(lod)) return false;
    if (mp) {
        if (tidRegrow.ok()) tidRegrow.Call(t);
        lbDontSpawn.Set<uint8_t>(lod, 0);
    }
    un::SetEnabled(lod, true);
    if (lbRefresh.ok()) lbRefresh.CallV(lod);
    if (grid && gridRegrow.ok()) {
        Vec3 p = un::Position(t);
        gridRegrow.Call(grid, {&p});
    }
    ClearChildren(t);
    return true;
}

void QueueTrees(const Ctx& c, bool cut) {
    if (trees.active) {
        c.Note("Still busy with the trees");
        return;
    }
    un::Class* cls = Cls("CoopTreeId");
    if (!cls || !objFindAll.ok() || !tidLod.ok()) return;
    Object* arr = objFindAll.Call(nullptr, {un::TypeOf(cls)});
    size_t n = arr ? mono::Length(arr) : 0;
    if (n == 0) {
        c.Note("No trees found");
        return;
    }
    trees = Trees();
    trees.arr.set(arr);
    un::Class* gridCls = Cls("TheForest.Utils.TreeLodGrid");
    if (gridCls) {
        std::vector<Object*> grids = un::FindAll(gridCls);
        if (!grids.empty()) trees.grid.set(grids[0]);
    }
    trees.active = true;
    trees.cut = cut;
    trees.mp = Running();
    trees.scanning = true;
    trees.pct = std::clamp(c.value("tree_percent", 10.0f), 1.0f, 100.0f);
    trees.n = std::min<size_t>(n, 100000);
    c.Note(cut ? "Cutting down trees..." : "Regrowing trees...");
}

void FinishTrees(const Ctx& c, bool inWorld) {
    if (!trees.active) return;
    if (inWorld && trees.done > 0 && trees.mp && Running() && gridSweep.ok()) gridSweep.Call(nullptr);
    if (inWorld) {
        if (trees.done == 0) c.Note(trees.cut ? "No standing trees to cut" : "No cut trees to regrow");
        else c.Note((trees.cut ? "Cut down " : "Regrew ") + std::to_string(trees.done) + (trees.done == 1 ? " tree" : " trees"));
    }
    trees = Trees();
}

void TreeWork(const Ctx& c) {
    if (!trees.active) return;
    Object* arr = trees.arr.get();
    if (!arr || c.guest()) {
        FinishTrees(c, true);
        return;
    }
    size_t len = std::min(mono::Length(arr), trees.n);
    if (trees.scanning) {
        size_t end = std::min(trees.scanAt + 1500, len);
        for (size_t i = trees.scanAt; i < end; ++i) {
            Object* t = mono::At(arr, i);
            if (!un::Alive(t)) continue;
            Object* lod = tf::FieldObj(t, tidLod);
            if (!lod) continue;
            bool standing = un::Enabled(lod);
            if (trees.cut ? standing : (!standing && !(ltView.ok() && un::Alive(ltView.Call(lod))))) trees.cand.push_back((int)i);
        }
        trees.scanAt = end;
        if (trees.scanAt < len) return;
        trees.scanning = false;
        size_t want = (size_t)std::lround(len * trees.pct / 100.0f);
        size_t count = std::min(want, trees.cand.size());
        if (count > 0) {
            float stride = std::max((float)trees.cand.size() / (float)count, 1.0f);
            for (float f = 0.0f; f < (float)trees.cand.size() && trees.todo.size() < count; f += stride)
                trees.todo.push_back(trees.cand[std::min((size_t)f, trees.cand.size() - 1)]);
        }
        trees.cand.clear();
        trees.cand.shrink_to_fit();
        return;
    }
    Object* grid = trees.grid.get();
    if (!un::Alive(grid)) grid = nullptr;
    int steps = 0;
    while (trees.at < trees.todo.size() && steps < 40) {
        int i = trees.todo[trees.at++];
        ++steps;
        if (i < 0 || (size_t)i >= len) continue;
        Object* t = mono::At(arr, (size_t)i);
        if (!un::Alive(t)) continue;
        if (trees.cut ? CutTree(t, grid, trees.mp) : RegrowTree(t, grid, trees.mp)) ++trees.done;
    }
    if (trees.at >= trees.todo.size()) FinishTrees(c, true);
}

void CutGrass(const Ctx& c) {
    if (!grassCut.ok()) return;
    Vec3 p = c.w->pos;
    float radius = std::clamp(c.value("grass_radius", 8.0f), 2.0f, 20.0f);
    uint8_t allow = 1;
    grassCut.Call(nullptr, {&p, &radius, &allow});
    c.Note("Grass cut around you");
}

void Work(const Ctx& c) {
    if (jobs.empty() || c.now < nextJob) return;
    Job j = std::move(jobs.front());
    jobs.pop_front();
    double gap = 0.06;
    Object* o = j.obj.get();
    if (un::Alive(o)) {
        switch (j.what) {
        case Do::Kill:
            if (!un::ActiveInHierarchy(o)) break;
            if (c.guest()) {
                GuestKill(o);
                gap = 0.1;
            } else if (!Dead(First(o, "EnemyHealth"))) {
                SendQuiet(o, "killThisEnemy");
            }
            break;
        case Do::Knock:
            if (!c.guest() && un::ActiveInHierarchy(o) && !Dead(First(o, "EnemyHealth"))) SendQuiet(o, "knockDownThisEnemy");
            break;
        case Do::AnimalDie:
            if (!c.guest() && anHealth.Get<int>(o, 0) > 0) SendQuiet(un::GameObjectOf(o), "Die");
            gap = 0.05;
            break;
        case Do::AnimalHit:
            if (!c.guest() && anHealth.Get<int>(o, 0) > 0) SendInt(un::GameObjectOf(o), "HitReal", 1000);
            break;
        case Do::Plant:
            PlantOne(o, j.arg);
            gap = c.guest() ? 0.3 : 0.12;
            break;
        }
    }
    nextJob = c.now + gap;
}

void TakeRequests(const Ctx& c) {
    std::deque<PageReq> todo;
    {
        std::lock_guard<std::mutex> g(qLock);
        todo.swap(pageReqs);
    }
    for (const PageReq& r : todo) {
        if (r.page == Page::Players) {
            GoToPlayer(c, r.id);
        } else if (c.guest() && r.page == Page::Enemies) {
            QueueStatues(c, r.id, r.amount);
        } else if (c.guest() && !GuestCan(r.id)) {
            c.Note(tf::kHostOnly);
        } else if (r.page == Page::Enemies) {
            QueueEnemy(c, r.id, r.amount);
        } else {
            QueueAnimal(r.id, r.amount);
        }
    }
}

void Push(Page page, const core::Item& it, int amount) {
    std::lock_guard<std::mutex> g(qLock);
    if (pageReqs.size() < 16) pageReqs.push_back({page, it.id, amount});
}

bool IsAnimal(const std::string& id) {
    for (const AnimalKind& a : kAnimals)
        if (id == a.id) return true;
    return false;
}

std::string CreatureDesc(const char* desc, bool guestToo, bool statue) {
    std::string d = desc ? desc : "";
    std::string tail = guestToo ? "Works as a guest too" : statue ? kStatueNote : kHostSpawn;
    return d.empty() ? tail : d + ". " + tail;
}

void ReleaseAll(const Ctx& c, bool inWorld) {
    tf::Unscale(nightAmbS, atNightAmbient);
    tf::Unscale(nightSunS, atNightSun);
    ReleaseFog();
    ReleaseTorches();
    DropLamp();
    ReleaseWeather();
    StopNoEnemies(inWorld);
    ReleaseSwitched(noAnimals, false);
    ReleaseSwitched(noBirds, true);
    FinishTrees(c, inWorld);
    jobs.clear();
    spawns.clear();
    statueQueue.clear();
    if (inWorld) StopChecks(true, 0.0);
    started.clear();
    live.store(false);
    {
        std::lock_guard<std::mutex> g(qLock);
        pageReqs.clear();
    }
    if (!inWorld && !players.empty()) {
        players.clear();
        playersDirty = true;
    }
    nameCache.clear();
}

}

bool Resolve() { return scTracker.ok(); }

bool Supported(const std::string& id) {
    static const char* const rows[] = {"rain_light",       "rain_heavy",       "clear_weather",      "cloudy_weather",        "freeze_weather",
                                       "night_light",      "cave_light",       "torch_brightness",   "torch_color",           "no_fog",
                                       "kill_all_animals", "kill_closest_animal", "no_animals",      "no_birds",              "creature_spawner", "remove_statues",
                                       "kill_all_enemies", "kill_closest_enemy", "knockdown_closest_enemy", "kill_end_boss",  "no_enemies",
                                       "player_list",      "revive_players",     "plant_aloe",            "plant_coneflower",
                                       "plant_blueberry",  "grow_garden",      "tree_percent",       "cut_trees",             "regrow_trees",
                                       "grass_radius",     "cut_grass"};
    for (const char* r : rows)
        if (id == r) return true;
    return false;
}

bool HostOnly(const std::string& id) {
    static const char* const rows[] = {"rain_light",       "rain_heavy",          "clear_weather", "cloudy_weather", "freeze_weather",
                                       "kill_all_animals", "kill_closest_animal", "no_animals",    "no_birds",
                                       "knockdown_closest_enemy", "kill_end_boss", "no_enemies",   "grow_garden",
                                       "tree_percent",     "cut_trees",           "regrow_trees"};
    for (const char* r : rows)
        if (id == r) return true;
    return false;
}

bool SoloOnly(const std::string&) { return false; }

bool GameFlag(const std::string& id) { return id == "no_enemies"; }

void Tick(const Ctx& c) {
    if (!c.ready()) {
        ReleaseAll(c, false);
        return;
    }
    live.store(true);
    Object* atmos = StaticObj(scAtmos);
    NightLight(c, atmos);
    NoFog(c, atmos);
    CaveLight(c);
    Flashlight(c);
    FreezeWeather(c);
    NoEnemies(c);
    NoAnimals(c);
    NoBirds(c);
    ReadPlayers(c);
    TakeRequests(c);
    Work(c);
    SpawnWork(c);
    StatueWork(c);
    StopChecks(false, c.now);
    TreeWork(c);
}

void Release(const Ctx& c) {
    bool inWorld = c.w && c.w->ready && !c.w->loading;
    if (inWorld && c.guest()) RemoveStatues(nullptr);
    else statues.clear();
    ReleaseAll(c, inWorld);
}

void Action(const std::string& id, const Ctx& c) {
    if (id == "rain_light") Rain(c, 1);
    else if (id == "rain_heavy") Rain(c, 3);
    else if (id == "clear_weather") ClearSky(c);
    else if (id == "cloudy_weather") Cloudy(c);
    else if (id == "kill_all_animals") KillAllAnimals(c);
    else if (id == "kill_closest_animal") KillClosestAnimal(c);
    else if (id == "kill_all_enemies") KillAllEnemies(c);
    else if (id == "kill_closest_enemy" || id == "knockdown_closest_enemy") {
        Object* go = ClosestEnemy(c);
        if (!go) c.Note("No enemies found");
        else PushJob(id == "kill_closest_enemy" ? Do::Kill : Do::Knock, go);
    } else if (id == "kill_end_boss") KillEndBoss(c);
    else if (id == "revive_players") Revive(c);
    else if (id == "plant_aloe") PlantGardens(c, 0);
    else if (id == "plant_coneflower") PlantGardens(c, 1);
    else if (id == "plant_blueberry") PlantGardens(c, 2);
    else if (id == "grow_garden") GrowGarden(c);
    else if (id == "cut_trees") QueueTrees(c, true);
    else if (id == "regrow_trees") QueueTrees(c, false);
    else if (id == "cut_grass") CutGrass(c);
    else if (id == "remove_statues") RemoveStatues(&c);
}

void Wire(core::Model& m, std::mutex& lock) {
    (void)lock;
    m.lists.erase(std::remove_if(m.lists.begin(), m.lists.end(), [](const core::ListPage& l) { return l.page == kPlayerPage; }),
                  m.lists.end());

    m.peopleIcon = ICON_SKULL;
    m.creatureCategories = {"Cannibals", "Mutants", "Families", "Animals"};
    m.creatureItems.clear();
    for (const MutantKind& k : kKinds) {
        core::Item it;
        it.id = k.id;
        it.name = k.name;
        it.category = k.category;
        it.desc = CreatureDesc(k.desc, false, true);
        m.creatureItems.push_back(std::move(it));
    }
    for (const AnimalKind& a : kAnimals) {
        core::Item it;
        it.id = a.id;
        it.name = a.name;
        it.category = "Animals";
        it.desc = CreatureDesc("", GuestCan(a.id), false);
        m.creatureItems.push_back(std::move(it));
    }
    m.spawnCreature = [](const core::Item& it, int amount) {
        if (!live.load()) {
            tf::Note("Load a save to spawn creatures");
            return;
        }
        Push(IsAnimal(it.id) ? Page::Animals : Page::Enemies, it, amount);
    };

    core::ListPage people;
    people.page = kPlayerPage;
    people.action = "Go";
    people.icon = ICON_USERS;
    people.rowIcon = ICON_NAVIGATION;
    people.empty = "No other players are in this game";
    people.maxAmount = 1;
    people.categories = {"Players"};
    people.run = [](const core::Item& it, int amount) { Push(Page::Players, it, amount); };
    m.lists.push_back(std::move(people));
}

void Publish(core::Model& m, const tf::World& w) {
    (void)w;
    if (!playersDirty) return;
    playersDirty = false;
    std::vector<core::Item> items;
    for (const PlayerRow& p : players) {
        core::Item it;
        it.id = "pl" + std::to_string(p.id);
        it.name = p.name;
        it.category = "Players";
        items.push_back(std::move(it));
    }
    for (core::ListPage& lp : m.lists)
        if (lp.page == kPlayerPage) lp.items = items;
}

}
