#include "ingame/groups.h"
#include "ui/icons.h"
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstring>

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

const char* const kRows[] = {"time_hour", "set_time",  "freeze_time", "day_speed", "game_speed",
                             "start_rain", "stop_rain", "no_rain",     "save_game", "map"};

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

void DoTeleport(const Ctx& c, const Teleport& t) {
    if (Flag(lpEndgame)) {
        c.Note("Teleport is not possible right now");
        return;
    }
    Vec3 here = c.w->pos;
    bool hereCave = Flag(lpInCaves);
    if (t.undo) {
        if (!undoSpot.valid) return;
        Spot back = undoSpot;
        undoSpot.valid = false;
        undoDirty = true;
        MoveTo(c, back.pos, back.cave);
        return;
    }
    Vec3 target{t.x, t.useZ ? t.z : here.y, -t.y};
    if (!un::Finite(target) || std::fabs(target.x) > 2500.0f || std::fabs(target.z) > 2500.0f) return;
    bool ok = false;
    float ground = Ground(target, ok);
    bool toCave = t.useZ && !ok && hereCave;
    float caveDepth = hereCave ? 3.0f : 6.0f;
    if (!t.useZ) target.y = ok ? ground + 1.2f : std::max(here.y, 60.0f) + 2.0f;
    else if (ok && ground - target.y > caveDepth) {
        toCave = true;
        target.y += 1.0f;
    } else if (ok && target.y < ground + 0.3f) target.y = ground + 1.2f;
    else target.y += 1.0f;
    undoSpot = {true, here, hereCave};
    undoDirty = true;
    MoveTo(c, target, toCave);
}

void AddPlace(std::vector<core::Location>& out, const std::string& name, Vec3 p, const char* icon) {
    if (!un::Finite(p) || (p.x == 0 && p.y == 0 && p.z == 0)) return;
    out.push_back({name, p.x, -p.z, p.y, icon});
}

bool ReadPlaces() {
    Object* tracker = StaticObj(scTracker);
    if (!tracker) return false;
    std::vector<core::Location> out;
    Object* sink = StaticObj(scSinkhole);
    if (sink) AddPlace(out, "Sinkhole", un::Position(sink), PIC_MOUNTAIN);
    Object* yacht = StaticObj(scYacht);
    if (yacht) AddPlace(out, "Yacht", un::Position(yacht), PIC_SHIP);
    Object* plane = StaticObj(scPlane);
    Object* planeGo = tf::FieldObj(tracker, stPlaneGo);
    if (planeGo) AddPlace(out, "Plane crash", un::Position(planeGo), PIC_PLANE);
    else if (plane) AddPlace(out, "Plane crash", pcPos.Get<Vec3>(plane, Vec3{}), PIC_PLANE);
    std::vector<std::pair<Vec3, bool>> caves;
    for (Object* ce : un::ListItems(stCaves.Ref(tracker))) {
        if (!un::Alive(ce)) continue;
        caves.push_back({un::Position(ce), ceClimb.Get<uint8_t>(ce, 0) != 0});
    }
    std::sort(caves.begin(), caves.end(), [](const auto& a, const auto& b) { return a.first.x < b.first.x; });
    int n = 0, k = 0;
    for (const auto& [p, climb] : caves) {
        std::string name = climb ? "Climbing entrance " + std::to_string(++k) : "Cave entrance " + std::to_string(++n);
        AddPlace(out, name, p, climb ? PIC_FLAG : PIC_CAVE);
    }
    places = std::move(out);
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
    for (const core::Location& l : places) {
        auto is = [&](const char* pic) { return l.icon && std::strcmp(l.icon, pic) == 0; };
        core::MarkerType type = is(PIC_CAVE) ? core::MarkerType::Base : is(PIC_FLAG) ? core::MarkerType::Beacon : core::MarkerType::Place;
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
    if (!c.ready()) {
        if (!places.empty()) {
            places.clear();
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
        return;
    }
    NoRain(c);
    std::vector<Teleport> todo;
    {
        std::lock_guard<std::mutex> g(qLock);
        todo.swap(teleports);
    }
    if (!c.w->dead)
        for (const Teleport& t : todo) DoTeleport(c, t);
    if (places.empty() && placeTries < 20 && c.now >= nextPlaces) {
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
    (void)c;
    ReleaseDay();
    ReleaseEngine();
}

void Action(const std::string& id, const Ctx& c) {
    if (id == "set_time") SetTime(c);
    else if (id == "save_game") Save(c);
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
    m.mapWords.chips = {"Players", "Caves", "Climbing", "Landmarks"};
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
}

void Publish(core::Model& m, const tf::World& w) {
    (void)w;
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
}

}
