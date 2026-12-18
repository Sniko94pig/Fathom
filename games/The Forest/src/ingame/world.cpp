#include "ingame/groups.h"
#include "ingame/overlay.h"
#include "ui/icons.h"
#include <windows.h>
#include <algorithm>
#include <atomic>
#include <complex>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <memory>
#include <string>
#include <vector>

namespace tfworld {

namespace {

using tf::Ctx;
using tf::Object;
using un::Vec3;

un::Fd scAtmos("TheForest.Utils.Scene", "Atmosphere");
un::Fd scWeather("TheForest.Utils.Scene", "WeatherSystem");
un::Fd scTracker("TheForest.Utils.Scene", "SceneTracker");
un::Fd scSinkhole("TheForest.Utils.Scene", "SinkHoleCenter");
un::Fd scYacht("TheForest.Utils.Scene", "Yacht");
un::Fd scPlane("TheForest.Utils.Scene", "PlaneCrash");
un::Fd atTime("TheForestAtmosphere", "TimeOfDay");
un::Fd atForce("TheForestAtmosphere", "ForceSunRotationUpdate");
un::Fd atSleeping("TheForestAtmosphere", "Sleeping");
un::Fd atScale("TheForestAtmosphere", "GameTimeScale");
un::Fd wsState("TheForest.World.WeatherSystem", "State");
un::Fd wsDice("TheForest.World.WeatherSystem", "RainDice");
un::Fd wsDiceStop("TheForest.World.WeatherSystem", "RainDiceStop");
un::Fd wsStopRolls("TheForest.World.WeatherSystem", "RainStopRolls");
un::Fd wsMinDuration("TheForest.World.WeatherSystem", "MinRainDuration");
un::Fn wsForceRain("TheForest.World.WeatherSystem", "ForceRain", 1);
un::Fn wsTryRain("TheForest.World.WeatherSystem", "TryRain", 0);
un::Fd stCaves("sceneTracker", "caveEntrances");
un::Fd stPlaneGo("sceneTracker", "planeCrash");
un::Fd stPlayers("sceneTracker", "allPlayers");
un::Fd ceClimb("caveEntranceManager", "climbEntrance");
un::Fd pcPos("PlaneCrashController", "planePosition");
un::Fn psJustSave("PlayerStats", "JustSave", 0);
un::Fn psSaveNow("PlayerStats", "OnSaveSlotSelected", 0);
un::Fn gsInit("TheForest.Utils.GameSetup", "get_Init", 0);
un::Fn gsSlot("TheForest.Utils.GameSetup", "get_Slot", 0);
un::Fn lpInCaves("TheForest.Utils.LocalPlayer", "get_IsInCaves", 0);
un::Fn lpOverlook("TheForest.Utils.LocalPlayer", "get_IsInOverlookArea", 0);
un::Fn lpEndgame("TheForest.Utils.LocalPlayer", "get_IsInEndgame", 0);
un::Fn invView("TheForest.Items.Inventory.PlayerInventory", "get_CurrentView", 0);
un::Fn terActive("UnityEngine.Terrain", "get_activeTerrain", 0);
un::Fn terHeight("UnityEngine.Terrain", "SampleHeight", 1);
un::Fn terPos("UnityEngine.Terrain", "GetPosition", 0);
un::Fn timeScale("UnityEngine.Time", "get_timeScale", 0);
un::Fn setTimeScale("UnityEngine.Time", "set_timeScale", 1);
un::Fn rbSetVel("UnityEngine.Rigidbody", "set_velocity", 1);
un::Fn goSend("UnityEngine.GameObject", "SendMessage", {"System.String"});
un::Fn compTr("UnityEngine.Component", "get_transform", 0);
un::Fn trParent("UnityEngine.Transform", "get_parent", 0);

const char* const kRows[] = {"time_hour", "set_time",  "freeze_time", "day_speed", "game_speed",
                             "start_rain", "stop_rain", "no_rain",     "save_game", "map",       "teleport_home", "instant_save"};

struct StaticF {
    bool held = false;
    float base = 1.0f, written = 1.0f;
};

StaticF dayScale;

struct EngineSpeed {
    bool held = false;
    float written = 1.0f;
} engine;

struct Teleport {
    float x = 0, y = 0, z = 0;
    bool useZ = false;
    bool undo = false;
};

struct Spot {
    bool valid = false;
    Vec3 pos;
    bool cave = false;
} undoSpot;

std::mutex qLock;
std::vector<Teleport> teleports;
std::vector<core::Location> places;
std::vector<core::Marker> markers;
bool placesDirty = false, markersDirty = false, undoDirty = false;
std::atomic<bool> mapVisible{false};
double nextPlaces = 0, nextMarkers = 0, nextRainCheck = 0;
int placeTries = 0;

const float kNoHeight = -100000.0f;
const double kPicW = 2048.0, kPicH = 2172.0;
const std::complex<double> kSinkPx{949.5, 1360.1}, kYachtPx{860.1, 1990.1};

struct AppPlace {
    int kind;
    const char* name;
    const char* desc;
    float u, v;
};

const AppPlace kAppPlaces[] = {
    {0, "Artifact Cave", "", 0.6285f, 0.2444f},
    {0, "Chasm Cave", "", 0.4000f, 0.4562f},
    {0, "Ledge Cave", "", 0.5247f, 0.5554f},
    {0, "Wet Cave", "", 0.6823f, 0.6277f},
    {0, "Kanji Cave", "", 0.1539f, 0.6419f},
    {0, "Lawyer Cave", "", 0.2853f, 0.6523f},
    {0, "Dead Cave", "", 0.5414f, 0.7394f},
    {0, "Submerged Cave", "", 0.3640f, 0.7706f},
    {0, "Hanging Cave", "", 0.6181f, 0.8662f},
    {0, "Coaster Cave", "", 0.8309f, 0.8677f},
    {0, "Baby Cave", "", 0.5057f, 0.9074f},
    {0, "Shipwreck Cave", "", 0.2219f, 0.9432f},
    {1, "Sinkhole", "", 0.4580f, 0.6205f},
    {0, "Dead Cave entrance", "Climbing entrance, needs a rope", 0.6139f, 0.7465f},
    {0, "Dead Cave entrance", "Walk-in entrance", 0.4828f, 0.7580f},
    {0, "Hanging Cave entrance", "Climbing entrance, needs a rope", 0.6698f, 0.8588f},
    {0, "Hanging Cave entrance", "Climbing entrance, needs a rope", 0.5418f, 0.7294f},
    {0, "Hanging Cave entrance", "Walk-in entrance", 0.5471f, 0.8368f},
    {0, "Wet Cave entrance", "Underwater entrance", 0.6756f, 0.6506f},
    {0, "Wet Cave entrance", "Walk-in entrance", 0.7141f, 0.6129f},
    {0, "Baby Cave entrance", "Climbing entrance, needs a rope", 0.5092f, 0.8823f},
    {0, "Submerged Cave entrance", "Underwater entrance", 0.3389f, 0.7029f},
    {0, "Submerged Cave entrance", "Climbing entrance, needs a rope", 0.3151f, 0.8000f},
    {0, "Submerged Cave entrance", "Walk-in entrance", 0.3585f, 0.8196f},
    {0, "Lawyer Cave entrance", "Climbing entrance, needs a rope", 0.3328f, 0.6660f},
    {0, "Lawyer Cave entrance", "Walk-in entrance", 0.3161f, 0.6391f},
    {0, "Lawyer Cave entrance", "Walk-in entrance", 0.2429f, 0.6721f},
    {0, "Chasm Cave entrance", "Walk-in entrance", 0.3839f, 0.4726f},
    {0, "Ledge Cave entrance", "Climbing entrance, needs a rope", 0.6282f, 0.5790f},
    {0, "Ledge Cave entrance", "Climbing entrance, needs a rope", 0.4092f, 0.5750f},
    {0, "Waterfall Cave entrance", "Climbing entrance, needs a rope", 0.3833f, 0.5972f},
    {2, "Cannibal village", "Cannibals live here", 0.6966f, 0.6592f},
    {2, "Cannibal village", "Cannibals live here", 0.6785f, 0.8756f},
    {2, "Cannibal village", "Cannibals live here, down in a hollow about 62 m deep", 0.5467f, 0.7861f},
    {2, "Cannibal village", "Cannibals live here", 0.5077f, 0.8506f},
    {2, "Cannibal village", "Cannibals live here", 0.4695f, 0.4670f},
    {2, "Cannibal village", "Cannibals live here", 0.3767f, 0.6091f},
    {2, "Cannibal village", "Cannibals live here", 0.2893f, 0.4211f},
    {2, "Cannibal camp", "A small cannibal camp", 0.6864f, 0.6599f},
    {2, "Cannibal camp", "A small cannibal camp", 0.5239f, 0.7606f},
    {2, "Cannibal camp", "A small cannibal camp", 0.4933f, 0.8479f},
    {2, "Cannibal camp", "A small cannibal camp", 0.3602f, 0.6176f},
    {2, "Cannibal beach house", "Cannibal huts by the beach", 0.2090f, 0.4827f},
    {2, "Cannibal beach house", "Cannibal huts by the beach", 0.1743f, 0.4400f},
    {2, "Cannibal beach house", "Cannibal huts by the beach", 0.1548f, 0.3955f},
    {2, "Cannibal beach house", "Cannibal huts by the beach", 0.1422f, 0.3819f},
    {1, "Yacht", "The boat from the story", 0.3931f, 0.9012f},
    {1, "Cargo ship", "A wrecked ship by the coast", 0.2007f, 0.6812f},
    {1, "Endgame door", "Opens with the keycard", 0.4917f, 0.9029f},
    {3, "Modern axe", "In Hanging Cave", 0.5677f, 0.8356f},
    {3, "Katana", "In Dead Cave", 0.5936f, 0.8115f},
    {3, "Chainsaw", "In Wet Cave", 0.6449f, 0.6279f},
    {3, "Modern bow", "In Sinkhole Cave", 0.3303f, 0.5007f},
    {3, "Machete", "In Hell Cave", 0.4834f, 0.6224f},
    {3, "Flare gun", "Above ground, up on the snowy mountain", 0.5921f, 0.3037f},
    {3, "Flintlock part 1 of 8", "In a cache you blow open", 0.6909f, 0.9345f},
    {3, "Flintlock part 2 of 8", "In a cache you blow open", 0.3239f, 0.9469f},
    {3, "Flintlock part 3 of 8", "In a cache you blow open", 0.5135f, 0.8437f},
    {3, "Flintlock part 4 of 8", "In a cache you blow open", 0.3035f, 0.7114f},
    {3, "Flintlock part 5 of 8", "In a cache you blow open", 0.2269f, 0.4998f},
    {3, "Flintlock part 6 of 8", "In a cache you blow open", 0.1230f, 0.7602f},
    {3, "Flintlock part 7 of 8", "In a cache you blow open", 0.3581f, 0.3632f},
    {3, "Flintlock part 8 of 8", "In a cache you blow open", 0.1644f, 0.3496f},
    {4, "Rebreather", "In Submerged Cave", 0.2714f, 0.7694f},
    {4, "Climbing axe", "In Ledge Cave", 0.5703f, 0.5802f},
    {4, "Keycard", "In Lawyer Cave", 0.1968f, 0.7496f},
    {4, "Artifact key", "At the yacht", 0.3959f, 0.9003f},
    {5, "Rope", "Above ground", 0.7216f, 0.9063f},
    {5, "Rope", "Above ground", 0.6989f, 0.9697f},
    {5, "Rope", "Above ground", 0.6896f, 0.8749f},
    {5, "Rope", "Above ground", 0.6862f, 0.8809f},
    {5, "Rope", "Above ground", 0.6751f, 0.8669f},
    {5, "Rope", "In Hanging Cave", 0.5697f, 0.8374f},
    {5, "Rope", "Above ground", 0.5355f, 0.7644f},
    {5, "Rope", "Above ground", 0.5144f, 0.8524f},
    {5, "Rope", "Above ground", 0.4664f, 0.8521f},
    {5, "Rope", "Above ground", 0.4649f, 0.8551f},
    {5, "Rope", "In Chasm Cave", 0.4577f, 0.4571f},
    {5, "Rope", "In Chasm Cave", 0.4497f, 0.4564f},
    {5, "Rope", "Above ground", 0.4469f, 0.4659f},
    {5, "Rope", "Above ground", 0.3920f, 0.9009f},
    {5, "Rope", "Above ground", 0.3887f, 0.9013f},
    {5, "Rope", "Above ground", 0.3782f, 0.6156f},
    {5, "Rope", "Above ground", 0.2298f, 0.7279f},
    {5, "Rope", "Above ground", 0.1718f, 0.4451f},
    {5, "Rope", "Above ground", 0.1681f, 0.4371f},
    {5, "Rope", "Above ground", 0.1497f, 0.3977f},
    {5, "Rope", "Above ground", 0.1392f, 0.3851f},
};

struct Fit {
    bool ok = false;
    std::complex<double> a, b;
    std::complex<double> w0, w1;
} fit;

bool fitDirty = false, oldPicGone = false;
bool calWritten = false, refit = false;
float calSeen[8] = {};
double nextSave = 0;
std::vector<core::MarkerType> placeTypes;

struct Home {
    std::string name;
    Vec3 pos;
};

const char* const kHomePage = "list_homes";
std::vector<Home> homes, shownHomes;
bool homesDirty = false;
std::atomic<bool> homesWanted{false};
double nextHomes = 0;
std::vector<int> homeQueue;

bool Flag(un::Fn& fn, bool fallback = false) { return fn.ok() ? fn.Bool(nullptr, {}, fallback) : fallback; }

Object* StaticObj(un::Fd& f) {
    Object* o = f.Static();
    return un::Alive(o) ? o : nullptr;
}

void PutStatic(un::Fd& f, float v) {
    if (f.ok() && f.isStatic) mono::StaticSet(f.owner, f.f, &v);
}

void ReleaseDay() {
    if (!dayScale.held) return;
    if (atScale.ok() && atScale.StaticVal<float>(1.0f) == dayScale.written) PutStatic(atScale, dayScale.base);
    dayScale.held = false;
}

void DaySpeed(const Ctx& c) {
    Object* atmos = c.ready() ? StaticObj(scAtmos) : nullptr;
    bool host = !c.guest();
    bool freeze = host && atmos && c.on("freeze_time");
    float speed = c.value("day_speed", 1.0f);
    bool fast = host && atmos && std::fabs(speed - 1.0f) > 1e-3f;
    if (!atScale.ok() || !atScale.isStatic || (!freeze && !fast)) {
        ReleaseDay();
        return;
    }
    float cur = atScale.StaticVal<float>(1.0f);
    if (!dayScale.held) {
        dayScale.held = true;
        dayScale.base = cur;
    } else if (cur != dayScale.written) {
        dayScale.base = cur;
    }
    bool sleeping = atSleeping.Get<uint8_t>(atmos, 0) != 0;
    float want = dayScale.base * (fast ? speed : 1.0f);
    if (freeze && !sleeping) want = 0.0f;
    if (!std::isfinite(want)) return;
    if (cur != want) PutStatic(atScale, want);
    dayScale.written = want;
}

void ReleaseEngine() {
    if (!engine.held) return;
    float cur = timeScale.ok() ? timeScale.Val<float>(nullptr, {}, 1.0f) : 1.0f;
    if (cur == engine.written && setTimeScale.ok()) {
        float one = 1.0f;
        setTimeScale.Call(nullptr, {&one});
    }
    engine.held = false;
}

void EngineSpeedTick(const Ctx& c) {
    float want = c.value("game_speed", 1.0f);
    bool on = c.ready() && c.w->session == core::Session::Solo && std::fabs(want - 1.0f) > 1e-3f;
    if (!on || !timeScale.ok() || !setTimeScale.ok()) {
        ReleaseEngine();
        return;
    }
    float cur = timeScale.Val<float>(nullptr, {}, 1.0f);
    if (cur > 0.0f && cur != want) setTimeScale.Call(nullptr, {&want});
    engine.held = true;
    engine.written = want;
}

void StopRain(Object* ws) {
    if (wsState.Get<int>(ws, 0) != 3) return;
    wsDiceStop.Set<int>(ws, 2);
    wsStopRolls.Set<int>(ws, wsMinDuration.Get<int>(ws, 1));
    if (wsTryRain.ok()) wsTryRain.Call(ws);
}

void NoRain(const Ctx& c) {
    if (c.guest() || !c.on("no_rain") || c.now < nextRainCheck) return;
    nextRainCheck = c.now + 1.0;
    Object* ws = StaticObj(scWeather);
    if (!ws) return;
    int state = wsState.Get<int>(ws, 0);
    if (state == 3) StopRain(ws);
    else if (state == 1) {
        int dice = wsDice.Get<int>(ws, 0);
        if (dice >= 2 && dice <= 4) wsDice.Set<int>(ws, 6);
    }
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

void SendPlayer(const Ctx& c, const char* message) {
    Object* go = c.w->player;
    Object* s = mono::NewString(message);
    if (go && s && goSend.ok()) goSend.Call(go, {s});
}

void MoveTo(const Ctx& c, Vec3 target, bool toCave) {
    bool inCave = Flag(lpInCaves);
    if (inCave && !toCave) SendPlayer(c, "NotInACave");
    else if (!inCave && toCave) SendPlayer(c, "InACave");
    if (c.w->rb && rbSetVel.ok()) {
        Vec3 zero{};
        rbSetVel.Call(c.w->rb, {&zero});
    }
    un::SetPosition(c.w->transform, target);
}

bool DoTeleport(const Ctx& c, const Teleport& t) {
    if (Flag(lpEndgame)) {
        c.Note("Teleport is not possible right now");
        return false;
    }
    Vec3 here = c.w->pos;
    bool hereCave = Flag(lpInCaves);
    if (t.undo) {
        if (!undoSpot.valid) return false;
        Spot back = undoSpot;
        undoSpot.valid = false;
        undoDirty = true;
        MoveTo(c, back.pos, back.cave);
        return true;
    }
    bool useZ = t.useZ && t.z > kNoHeight * 0.5f;
    Vec3 target{t.x, useZ ? t.z : here.y, -t.y};
    if (!un::Finite(target)) return false;
    if (!t.useZ && fit.ok) {
        std::complex<double> px = fit.a * std::complex<double>(target.x, -target.z) + fit.b;
        if (px.real() < -20.0 || px.real() > kPicW + 20.0 || px.imag() < -20.0 || px.imag() > kPicH + 20.0) {
            c.Note("That spot is off the map");
            return false;
        }
    }
    if (std::fabs(target.x) > 4000.0f || std::fabs(target.z) > 4000.0f) return false;
    bool ok = false;
    float ground = Ground(target, ok);
    bool toCave = useZ && !ok && hereCave;
    float caveDepth = hereCave ? 3.0f : 6.0f;
    if (!useZ) target.y = ok ? ground + 1.2f : std::max(here.y, 60.0f) + 2.0f;
    else if (ok && ground - target.y > caveDepth) {
        toCave = true;
        target.y += 1.0f;
    } else if (ok && target.y < ground + 0.3f) target.y = ground + 1.2f;
    else target.y += 1.0f;
    undoSpot = {true, here, hereCave};
    undoDirty = true;
    MoveTo(c, target, toCave);
    return true;
}

bool HomeName(Object* trigger, std::string& out) {
    Object* tr = compTr.Call(trigger);
    std::string built;
    for (int i = 0; i < 10 && un::Alive(tr); ++i) {
        std::string n = un::Name(tr);
        if (n.find("Built") != std::string::npos && n.find("Destroyed") == std::string::npos) {
            built = n;
            break;
        }
        tr = trParent.Call(tr);
    }
    if (built.empty()) return false;
    std::string low;
    for (char ch : built) low += (char)std::tolower((unsigned char)ch);
    auto has = [&](const char* w) { return low.find(w) != std::string::npos; };
    if (has("chalet")) out = "Tree house chalet";
    else if (has("treehouse") || has("tree_house")) out = "Tree house";
    else if (has("cabin_small") || has("cabinsmall")) out = "Small log cabin";
    else if (has("cabin")) out = "Log cabin";
    else if (has("houseboat")) out = "Houseboat";
    else if (has("leaf")) out = "Leaf shelter";
    else if (has("bed")) out = "Bed";
    else if (has("shelter")) out = "Shelter";
    else out = "Home";
    return true;
}

void ReadHomes() {
    un::Class* sc = un::Cls("ShelterTrigger");
    std::vector<Home> found;
    if (sc)
        for (Object* t : un::FindAll(sc)) {
            if (found.size() >= 200) break;
            Vec3 p = un::Position(t);
            std::string name;
            if (!un::Finite(p) || !HomeName(t, name)) continue;
            found.push_back({name, p});
        }
    std::sort(found.begin(), found.end(), [](const Home& a, const Home& b) {
        if (a.name != b.name) return a.name < b.name;
        if (a.pos.x != b.pos.x) return a.pos.x < b.pos.x;
        return a.pos.z < b.pos.z;
    });
    homes = std::move(found);
    homesDirty = true;
}

void GoHome(const Ctx& c, int index) {
    if (index < 0 || index >= (int)shownHomes.size()) {
        c.Note("That home is gone");
        return;
    }
    Vec3 p = shownHomes[index].pos;
    if (DoTeleport(c, Teleport{p.x, -p.z, p.y + 0.3f, true, false})) c.Note("Teleported home");
}

bool MakeFit(Vec3 sink, Vec3 yacht) {
    std::complex<double> ws(sink.x, -sink.z), wy(yacht.x, -yacht.z);
    if (std::abs(ws - wy) < 200.0) return false;
    std::complex<double> a = (kSinkPx - kYachtPx) / (ws - wy);
    double scale = std::abs(a);
    if (!std::isfinite(scale) || scale < 0.15 || scale > 1.5) {
        LOG("map fit refused: %.3f pixels a meter", scale);
        return false;
    }
    fit.ok = true;
    fit.a = a;
    fit.b = kSinkPx - a * ws;
    fit.w0 = ws;
    fit.w1 = wy;
    fitDirty = true;
    LOG("map fit: sinkhole %.1f,%.1f yacht %.1f,%.1f, %.4f pixels a meter, turned %.1f degrees", sink.x, sink.z, yacht.x, yacht.z, scale,
        std::arg(a) * 57.29578);
    return true;
}

std::complex<double> FromPicture(float u, float v) { return (std::complex<double>(u * kPicW, v * kPicH) - fit.b) / fit.a; }

const char* KindIcon(int kind) {
    static const char* const icons[] = {PIC_CAVE, PIC_FLAG, PIC_EFFIGY, PIC_BLADE, PIC_KEYCARD, PIC_TOOLBOX};
    return kind >= 0 && kind < 6 ? icons[kind] : PIC_FLAG;
}

core::MarkerType KindType(int kind) {
    if (kind == 0) return core::MarkerType::Base;
    if (kind >= 3) return core::MarkerType::Beacon;
    return core::MarkerType::Place;
}

std::string PlaceName(const AppPlace& a) {
    std::string n = a.name;
    if (n.size() < 8 || n.compare(n.size() - 8, 8, "entrance") != 0) return n;
    std::string d = a.desc;
    if (d.rfind("Climbing", 0) == 0) return n + " (climb)";
    if (d.rfind("Underwater", 0) == 0) return n + " (underwater)";
    if (d.rfind("Walk-in", 0) == 0) return n + " (walk in)";
    return n;
}

struct LivePlace {
    Vec3 p;
    bool climb = false;
};

bool Usable(Vec3 p) { return un::Finite(p) && !(p.x == 0 && p.y == 0 && p.z == 0); }

bool ReadPlaces() {
    Object* tracker = StaticObj(scTracker);
    if (!tracker) return false;
    Object* sinkObj = StaticObj(scSinkhole);
    Object* yachtObj = StaticObj(scYacht);
    Vec3 sink = sinkObj ? un::Position(sinkObj) : Vec3{};
    Vec3 yacht = yachtObj ? un::Position(yachtObj) : Vec3{};
    bool hasSink = sinkObj && Usable(sink), hasYacht = yachtObj && Usable(yacht);
    Vec3 plane{};
    Object* planeObj = StaticObj(scPlane);
    Object* planeGo = tf::FieldObj(tracker, stPlaneGo);
    if (planeGo) plane = un::Position(planeGo);
    else if (planeObj) plane = pcPos.Get<Vec3>(planeObj, Vec3{});
    std::vector<LivePlace> caves;
    for (Object* ce : un::ListItems(stCaves.Ref(tracker))) {
        if (!un::Alive(ce)) continue;
        Vec3 p = un::Position(ce);
        if (Usable(p)) caves.push_back({p, ceClimb.Get<uint8_t>(ce, 0) != 0});
    }
    if (!fit.ok && hasSink && hasYacht) MakeFit(sink, yacht);
    std::vector<core::Location> out;
    std::vector<core::MarkerType> types;
    auto add = [&](const std::string& name, Vec3 p, const char* icon, core::MarkerType type) {
        out.push_back({name, p.x, -p.z, p.y, icon});
        types.push_back(type);
    };
    if (!fit.ok) {
        if (hasSink) add("Sinkhole", sink, PIC_MOUNTAIN, core::MarkerType::Place);
        if (hasYacht) add("Yacht", yacht, PIC_SHIP, core::MarkerType::Place);
        if (Usable(plane)) add("Plane crash", plane, PIC_PLANE, core::MarkerType::Place);
        int n = 0, k = 0;
        for (const LivePlace& lp : caves)
            add(lp.climb ? "Climbing entrance " + std::to_string(++k) : "Cave entrance " + std::to_string(++n), lp.p, PIC_CAVE,
                core::MarkerType::Base);
    } else {
        std::vector<int> entrances;
        for (const AppPlace& a : kAppPlaces) {
            std::complex<double> w = FromPicture(a.u, a.v);
            Vec3 p{(float)w.real(), kNoHeight, (float)-w.imag()};
            std::string name = a.name;
            const char* icon = KindIcon(a.kind);
            if (name == "Sinkhole" && hasSink) {
                p = sink;
                icon = PIC_MOUNTAIN;
            } else if (name == "Yacht" && hasYacht) {
                p = yacht;
                icon = PIC_SHIP;
            }
            if (a.kind == 0 && name.find("entrance") != std::string::npos) entrances.push_back((int)out.size());
            add(PlaceName(a), p, icon, KindType(a.kind));
        }
        struct Pair {
            float d;
            int live, app;
        };
        std::vector<Pair> pairs;
        for (int i = 0; i < (int)caves.size(); ++i)
            for (int j : entrances) {
                float dx = caves[i].p.x - out[j].x, dz = -caves[i].p.z - out[j].y;
                float d = std::sqrt(dx * dx + dz * dz);
                if (d < 60.0f) pairs.push_back({d, i, j});
            }
        std::sort(pairs.begin(), pairs.end(), [](const Pair& x, const Pair& y) { return x.d < y.d; });
        std::vector<char> liveUsed(caves.size(), 0), appUsed(out.size(), 0);
        int matched = 0;
        for (const Pair& pr : pairs) {
            if (liveUsed[pr.live] || appUsed[pr.app]) continue;
            liveUsed[pr.live] = appUsed[pr.app] = 1;
            Vec3 q = caves[pr.live].p;
            out[pr.app].x = q.x;
            out[pr.app].y = -q.z;
            out[pr.app].z = q.y;
            ++matched;
        }
        int n = 0, k = 0;
        for (int i = 0; i < (int)caves.size(); ++i)
            if (!liveUsed[i])
                add(caves[i].climb ? "Climbing entrance " + std::to_string(++k) : "Cave entrance " + std::to_string(++n), caves[i].p, PIC_CAVE,
                    core::MarkerType::Base);
        if (Usable(plane)) add("Plane crash", plane, PIC_PLANE, core::MarkerType::Place);
        if (Usable(plane)) {
            std::complex<double> px = fit.a * std::complex<double>(plane.x, -plane.z) + fit.b;
            LOG("map places: plane crash at %.1f,%.1f lands on picture pixel %.0f,%.0f", plane.x, plane.z, px.real(), px.imag());
        }
        LOG("map places: %d cave entrances in the game, %d matched to the Fathom map", (int)caves.size(), matched);
    }
    places = std::move(out);
    placeTypes = std::move(types);
    placesDirty = true;
    LOG("map places: %d", (int)places.size());
    return true;
}

void ReadMarkers(const Ctx& c) {
    std::vector<core::Marker> mk;
    Vec3 p = c.w->pos;
    Vec3 f = c.w->camForward;
    mk.push_back({core::MarkerType::Player, "You", p.x, -p.z, p.y, std::atan2(-f.z, f.x), nullptr});
    Object* tracker = StaticObj(scTracker);
    if (tracker) {
        for (Object* go : un::ListItems(stPlayers.Ref(tracker))) {
            if (!un::Alive(go) || go == c.w->player) continue;
            Vec3 q = un::Position(go);
            if (!un::Finite(q) || un::Dist(q, p) < 0.5f) continue;
            mk.push_back({core::MarkerType::Vehicle, "Other player", q.x, -q.z, q.y, 0, PIC_PERSON});
        }
    }
    for (size_t i = 0; i < places.size(); ++i) {
        const core::Location& l = places[i];
        core::MarkerType type = i < placeTypes.size() ? placeTypes[i] : core::MarkerType::Place;
        mk.push_back({type, l.name, l.x, l.y, l.z, 0, l.icon});
    }
    markers = std::move(mk);
    markersDirty = true;
}

void Save(const Ctx& c) {
    Object* inv = c.w->inventory;
    int view = inv && invView.ok() ? invView.Val<int>(inv, {}, 2) : 2;
    if (c.w->dead || view != 2 || Flag(lpOverlook)) {
        c.Note("You can't save right now. Close the inventory and try again");
        return;
    }
    if (!psJustSave.ok()) return;
    psJustSave.Call(c.w->stats);
    c.Note("Pick a save slot in the game. Close this menu first");
}

void InstantSave(const Ctx& c) {
    Object* inv = c.w->inventory;
    int view = inv && invView.ok() ? invView.Val<int>(inv, {}, 2) : 2;
    if (c.w->dead || view != 2 || Flag(lpOverlook) || Flag(lpEndgame)) {
        c.Note("You can't save right now. Close the inventory and try again");
        return;
    }
    if (c.now < nextSave) {
        c.Note("Saving, wait a moment");
        return;
    }
    bool guest = c.guest();
    if (!c.w->stats || !(guest ? psJustSave.ok() : psSaveNow.ok())) {
        c.Note("Saving is not possible right now");
        return;
    }
    if (!guest) {
        int init = gsInit.ok() ? gsInit.Val<int>(nullptr, {}, 0) : 0;
        int slot = gsSlot.ok() ? gsSlot.Val<int>(nullptr, {}, 0) : 0;
        if (init != 1 || slot < 1 || slot > 5) {
            Save(c);
            c.Note("This game has no save slot yet. Pick one in the game once, then Instant save uses it");
            return;
        }
    }
    if (!tf::SavesBackedUp("instant_save")) return;
    nextSave = c.now + 3.0;
    if (guest) {
        psJustSave.Call(c.w->stats);
        c.Note("Your character is saved");
    } else {
        psSaveNow.Call(c.w->stats);
        c.Note("Game saved over your save slot");
    }
}

void SetTime(const Ctx& c) {
    Object* atmos = StaticObj(scAtmos);
    if (!atmos || !atTime.ok()) {
        c.Note("The time can't be set right now");
        return;
    }
    float hour = std::clamp(c.value("time_hour", 12.0f), 0.0f, 24.0f);
    float t = std::fmod(hour * 15.0f + 180.0f, 360.0f);
    atTime.Set<float>(atmos, t);
    atForce.Set<uint8_t>(atmos, 1);
}

}

bool Resolve() { return scAtmos.ok() && atTime.ok(); }

bool Supported(const std::string& id) {
    for (const char* r : kRows)
        if (id == r) return true;
    return false;
}

bool HostOnly(const std::string& id) {
    return id == "set_time" || id == "freeze_time" || id == "day_speed" || id == "start_rain" || id == "stop_rain" || id == "no_rain" ||
           id == "save_game" || id == "time_hour";
}

bool SoloOnly(const std::string& id) { return id == "game_speed"; }

bool GameFlag(const std::string&) { return false; }

void Tick(const Ctx& c) {
    if (c.stopping) {
        ReleaseDay();
        ReleaseEngine();
        return;
    }
    DaySpeed(c);
    EngineSpeedTick(c);
    if (!oldPicGone && !tf::Folder().empty()) {
        oldPicGone = true;
        const std::wstring& f = tf::Folder();
        if (GetFileAttributesW((f + L"\\map.ver").c_str()) != INVALID_FILE_ATTRIBUTES) {
            DeleteFileW((f + L"\\map.png").c_str());
            DeleteFileW((f + L"\\map.png.part").c_str());
            DeleteFileW((f + L"\\map.ver").c_str());
        }
    }
    if (!c.ready()) {
        if (!homes.empty()) {
            homes.clear();
            homesDirty = true;
        }
        if (!places.empty()) {
            places.clear();
            placeTypes.clear();
            placesDirty = true;
        }
        if (!markers.empty()) {
            markers.clear();
            markersDirty = true;
        }
        if (undoSpot.valid) {
            undoSpot.valid = false;
            undoDirty = true;
        }
        placeTries = 0;
        std::lock_guard<std::mutex> g(qLock);
        teleports.clear();
        homeQueue.clear();
        return;
    }
    NoRain(c);
    std::vector<Teleport> todo;
    std::vector<int> goHomes;
    {
        std::lock_guard<std::mutex> g(qLock);
        todo.swap(teleports);
        goHomes.swap(homeQueue);
    }
    if (!c.w->dead)
        for (const Teleport& t : todo) DoTeleport(c, t);
    if ((c.menuOpen || !goHomes.empty()) && c.now >= nextHomes) {
        nextHomes = c.now + 3.0;
        ReadHomes();
    }
    if (!c.w->dead)
        for (int i : goHomes) GoHome(c, i);
    if (refit) {
        refit = false;
        ReadPlaces();
    }
    if ((places.empty() || !fit.ok) && placeTries < 20 && c.now >= nextPlaces) {
        nextPlaces = c.now + 3.0;
        ++placeTries;
        ReadPlaces();
    }
    if (mapVisible.load() && c.now >= nextMarkers) {
        nextMarkers = c.now + 0.3;
        ReadMarkers(c);
    }
}

void Release(const Ctx& c) {
    ReleaseDay();
    ReleaseEngine();
}

void Action(const std::string& id, const Ctx& c) {
    if (id == "set_time") SetTime(c);
    else if (id == "save_game") Save(c);
    else if (id == "instant_save") InstantSave(c);
    else if (id == "start_rain" || id == "stop_rain") {
        Object* ws = StaticObj(scWeather);
        if (!ws) return;
        if (id == "stop_rain") {
            if (wsState.Get<int>(ws, 0) == 3) StopRain(ws);
            else c.Note("It is not raining");
            return;
        }
        if (wsState.Get<int>(ws, 0) != 0) {
            c.Note("Rain is already on its way");
            return;
        }
        int dice = 3;
        if (wsForceRain.ok()) wsForceRain.Call(ws, {&dice});
        c.Note("Clouds are coming, rain starts soon");
    }
}

void Wire(core::Model& m, std::mutex& lock) {
    (void)lock;
    m.mapDrawn = true;
    m.mapWords.chips = {"Players", "Caves", "Items", "Landmarks"};
    m.mapWords.empty = "Load a save to see the map";
    m.mapWords.search = "Search places";
    m.teleport = [](float x, float y, float z, bool useZ) {
        std::lock_guard<std::mutex> g(qLock);
        if (teleports.size() < 8) teleports.push_back({x, y, z, useZ, false});
    };
    m.undoTeleport = [] {
        std::lock_guard<std::mutex> g(qLock);
        if (teleports.size() < 8) teleports.push_back({0, 0, 0, false, true});
    };
    core::ListPage hp;
    hp.page = kHomePage;
    hp.action = "Go";
    hp.icon = ICON_HOUSE;
    hp.rowIcon = ICON_HOUSE;
    hp.empty = "No homes yet. Build a shelter, cabin, tree house or bed you can sleep in";
    hp.maxAmount = 1;
    hp.categories = {"Homes"};
    hp.run = [](const core::Item& it, int) {
        int i = it.id.size() > 1 ? std::atoi(it.id.c_str() + 1) : -1;
        std::lock_guard<std::mutex> g(qLock);
        if (homeQueue.size() < 4) homeQueue.push_back(i);
    };
    m.lists.push_back(std::move(hp));
}

void ReadCal(const core::Model& m, float* out) {
    out[0] = m.calibU[0];
    out[1] = m.calibV[0];
    out[2] = m.calibU[1];
    out[3] = m.calibV[1];
    out[4] = m.calibX[0];
    out[5] = m.calibY[0];
    out[6] = m.calibX[1];
    out[7] = m.calibY[1];
}

void Publish(core::Model& m, const tf::World& w) {
    mapVisible = m.mapVisible;
    if (placesDirty) {
        m.places = places;
        placesDirty = false;
    }
    if (markersDirty) {
        m.markers = markers;
        markersDirty = false;
    }
    if (undoDirty) {
        m.canUndoTeleport = undoSpot.valid;
        undoDirty = false;
    }
    if (fitDirty) {
        fitDirty = false;
        m.calibPoints = 2;
        m.calibU[0] = (float)kSinkPx.real();
        m.calibV[0] = (float)kSinkPx.imag();
        m.calibU[1] = (float)kYachtPx.real();
        m.calibV[1] = (float)kYachtPx.imag();
        m.calibX[0] = (float)fit.w0.real();
        m.calibY[0] = (float)fit.w0.imag();
        m.calibX[1] = (float)fit.w1.real();
        m.calibY[1] = (float)fit.w1.imag();
        calWritten = true;
        ReadCal(m, calSeen);
    } else if (calWritten && fit.ok && m.calibPoints >= 2) {
        float now[8];
        ReadCal(m, now);
        if (!std::equal(now, now + 8, calSeen)) {
            std::copy(now, now + 8, calSeen);
            std::complex<double> u0(now[0], now[1]), u1(now[2], now[3]), w0(now[4], now[5]), w1(now[6], now[7]);
            if (std::abs(w0 - w1) > 1.0 && std::abs(u0 - u1) > 1.0) {
                std::complex<double> a = (u0 - u1) / (w0 - w1);
                double scale = std::abs(a);
                if (std::isfinite(scale) && scale > 0.05 && scale < 5.0) {
                    fit.a = a;
                    fit.b = u0 - a * w0;
                    fit.w0 = w0;
                    fit.w1 = w1;
                    refit = true;
                    LOG("map lined up by hand: %.4f pixels a meter, turned %.1f degrees", scale, std::arg(a) * 57.29578);
                }
            }
        }
    }
    if (homesDirty) {
        homesDirty = false;
        shownHomes = homes;
        std::vector<core::Item> items;
        for (size_t i = 0; i < homes.size(); ++i) {
            core::Item it;
            it.id = "h" + std::to_string(i);
            it.name = homes[i].name;
            it.category = "Homes";
            float d = un::Len(un::Sub(homes[i].pos, w.pos));
            char buf[64];
            std::snprintf(buf, sizeof(buf), "%d m away", (int)std::lround(d));
            it.desc = buf;
            items.push_back(std::move(it));
        }
        for (core::ListPage& lp : m.lists)
            if (lp.page == kHomePage) lp.items = std::move(items);
    }
}

}
