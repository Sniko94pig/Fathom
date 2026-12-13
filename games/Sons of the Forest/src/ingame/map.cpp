#include "ingame/cheats.h"
#include "ingame/log.h"
#include "ingame/overlay.h"
#include "ingame/unity.h"
#include "ui/icons.h"
#include <windows.h>
#include <algorithm>
#include <cctype>
#include <chrono>
#include <climits>
#include <cmath>
#include <complex>
#include <cstdint>
#include <cstring>
#include <mutex>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#define STB_IMAGE_WRITE_STATIC
#define STB_IMAGE_WRITE_IMPLEMENTATION
#define STBI_WRITE_NO_STDIO
#include "stb_image_write.h"

namespace sotf {

namespace {

using il2::Class;
using il2::Method;
using il2::Object;
using un::Fld;
using un::Vec2;
using un::Vec3;

const char* kSons = "Sons";
const char* kItems = "Sons.Item";
const char* kPools = "PathologicalGames";
const char* kCoreAsm = "UnityEngine.CoreModule";
const char* kUiAsm = "UnityEngine.UI";
const float kWorld = 2048.0f;
const int kRelief = 256;

struct URect {
    float x = 0, y = 0, w = 0, h = 0;
};
static_assert(sizeof(URect) == 16, "Rect is 16 bytes");

struct Refs {
    Class* localPlayer = nullptr;
    Method *lpTransform = nullptr, *lpCamTr = nullptr, *lpStats = nullptr, *lpFpc = nullptr, *lpView = nullptr, *lpInCaves = nullptr,
           *lpEndgame = nullptr, *lpGolfCart = nullptr, *lpGliding = nullptr, *lpRaft = nullptr, *lpSpecial = nullptr,
           *lpCaveCheck = nullptr, *lpTeleport = nullptr;
    Class* stats = nullptr;
    Method *statsDead = nullptr, *statsDying = nullptr;
    Class* cutscenes = nullptr;
    Method* cutscenePlaying = nullptr;
    Class* knightV = nullptr;
    Method* knightActive = nullptr;
    Class* fpc = nullptr;
    Method *fpcClearFall = nullptr, *fpcSetGrounded = nullptr, *fpcGrounded = nullptr;
    Fld fpcPrevGrounded;
    Class* terrain = nullptr;
    Method *terrainHeight = nullptr, *terrainInside = nullptr;
    Class* golfCart = nullptr;
    Class *caveEntrance = nullptr, *areaMask = nullptr;
    Fld ceArea;
    Class *worldSim = nullptr, *zoneBase = nullptr, *village = nullptr;
    Fld wsInstance, wsZones, zbName;
    Method* villageCenter = nullptr;
    Class *gps = nullptr, *graphic = nullptr, *rawImage = nullptr, *image = nullptr, *sprite = nullptr, *rectTransform = nullptr;
    Fld gpsRoot, gpsSurface, gpsWorldSize;
    Method *gpsList = nullptr, *rtRect = nullptr, *rtCorners = nullptr, *trInverse = nullptr, *rawUv = nullptr, *imgSprite = nullptr,
           *spriteRect = nullptr;
    Class *renderTexture = nullptr, *graphics = nullptr, *texture2d = nullptr, *imageConversion = nullptr;
    Method *rtGet = nullptr, *rtRelease = nullptr, *rtActiveGet = nullptr, *rtActiveSet = nullptr, *blit = nullptr, *tex2dCtor = nullptr,
           *readPixels = nullptr, *encodePng = nullptr;
    Class *pickup = nullptr, *goldenArmour = nullptr, *printer = nullptr, *poolLink = nullptr, *spawnPool = nullptr;
    Fld puItem, puCollected, puDestroying, puPending, puForced, puUsed, puOwnedDestroy, puOwnedHide, prName;
    Class *vpManager = nullptr, *virtualPickup = nullptr, *vpData = nullptr;
    Fld vmInstances, vmQueue, vpItem, vpRuntime, vpSpot, vdPos, vdRuntime;
    Class *dbManager = nullptr, *database = nullptr, *itemData = nullptr, *uiData = nullptr, *heldBase = nullptr;
    Fld dbInstance, dbList, idId, idName, idUi, idHeld, uiTitle;
    Method* uiGetTitle = nullptr;
    Class *keyCard = nullptr, *katana = nullptr, *machete = nullptr, *modernAxe = nullptr, *putter = nullptr, *bow = nullptr;
    Class* inventory = nullptr;
    Method *lpInventory = nullptr, *invOwns = nullptr;
    Class *gpsLocator = nullptr, *poiTrigger = nullptr, *playerPoi = nullptr, *poiData = nullptr, *poiEntry = nullptr, *localized = nullptr;
    Fld glStyle, glActive, glPoi, glText, glActor, glModule, ptData, ppData, poiList, poiLink, poiName;
    Method *locEmpty = nullptr, *locGet = nullptr;
} R;

struct Values {
    int viewWorld = 2, viewInventory = 3, pinPlayer = 3;
} K;

struct Area {
    int value = 0;
    std::string name;
    bool bunker = false;
};

std::vector<Area> areaNames;

enum class Kind { Area, Village, Printer, Item, Poi, Signal };

struct Found {
    std::string name;
    const char* icon = nullptr;
    Kind kind = Kind::Item;
    Vec3 pos;
    float lift = 0;
    bool ground = false;
    int item = 0;
};

struct Want {
    std::string name;
    const char* icon = nullptr;
    bool unique = true;
};

std::unordered_map<int, Want> wants;
bool wantsReady = false;
std::unordered_map<std::string, std::string> poiNames;
bool poiReady = false;
std::vector<Found> memory;
bool canTeleport = false, canGps = false, canRelief = false;

core::Model* model = nullptr;
std::mutex* modelLock = nullptr;

struct Request {
    bool undo = false;
    bool useZ = false;
    float x = 0, y = 0, z = 0;
};

std::mutex qLock;
std::vector<Request> requests;

struct Place {
    core::Location loc;
    bool ground = false;
};

std::vector<Place> places;
std::vector<uint32_t> carts;
std::vector<core::Marker> pendMarkers;
double nextPlaces = 0, nextCarts = 0, nextMarkers = 0;
bool pubPlaces = false, pubMarkers = false, pubUndo = false, undoState = false;

struct Spot {
    bool valid = false;
    Vec3 pos;
} undo;

struct Arrival {
    bool active = false;
    bool ground = false;
    int fixes = 0;
    double start = 0;
    double groundedSince = 0;
} arrival;

enum class Pic { Wait, Gps, Relief, Done };
Pic pic = Pic::Wait;
double picStart = 0, picNext = 0;
int picTries = 0;
std::vector<float> reliefH;
std::vector<uint8_t> reliefIn;
int reliefRow = 0;
bool pubCalib = false;
float calU[2] = {0, 0}, calV[2] = {0, 0}, calX[2] = {0, 0}, calY[2] = {0, 0};

int insideState = 0;
Object* lastPlayer = nullptr;
int playerId = 0;

Method* StaticM(Class* c, const char* name, int args) {
    if (!c) return nullptr;
    Method* m = il2::FindStaticMethod(c, name, args);
    if (!m) un::Missing((std::string(il2::ClassName(c)) + "." + name).c_str());
    return m;
}

bool Flag(Method* m) { return m && un::CallBool(m, nullptr); }

Object* PlayerTr(const Ctx& c) {
    Object* t = R.lpTransform ? un::Call(R.lpTransform, nullptr) : nullptr;
    if (un::Alive(t)) return t;
    return un::TransformOf(c.player);
}

Object* Fpc() {
    Object* f = R.lpFpc ? un::Call(R.lpFpc, nullptr) : nullptr;
    return un::Alive(f) ? f : nullptr;
}

std::string Pretty(const std::string& raw) {
    std::string s;
    for (size_t i = 0; i < raw.size(); ++i) {
        char ch = raw[i] == '_' || raw[i] == '-' || raw[i] == '.' ? ' ' : raw[i];
        unsigned char prev = i > 0 ? (unsigned char)raw[i - 1] : 0;
        bool split = i > 0 && ((std::isupper((unsigned char)ch) && std::islower(prev)) ||
                               (std::isdigit((unsigned char)ch) && std::isalpha(prev)) ||
                               (std::isalpha((unsigned char)ch) && std::isdigit(prev)));
        if (split) s += ' ';
        s += ch;
    }
    std::string out;
    for (char ch : s) {
        if (ch == ' ' && (out.empty() || out.back() == ' ')) continue;
        out += ch;
    }
    while (!out.empty() && out.back() == ' ') out.pop_back();
    if (!out.empty()) out[0] = (char)std::toupper((unsigned char)out[0]);
    return out;
}

bool Contains(const std::string& s, const char* part) {
    std::string a = s, b = part;
    for (char& ch : a) ch = (char)std::tolower((unsigned char)ch);
    for (char& ch : b) ch = (char)std::tolower((unsigned char)ch);
    return a.find(b) != std::string::npos;
}

bool WriteBytes(const std::wstring& path, const void* data, size_t n) {
    std::wstring tmp = path + L".tmp";
    HANDLE h = CreateFileW(tmp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    DWORD written = 0;
    BOOL ok = WriteFile(h, data, (DWORD)n, &written, nullptr);
    CloseHandle(h);
    if (!ok || written != (DWORD)n || !MoveFileExW(tmp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING)) {
        DeleteFileW(tmp.c_str());
        return false;
    }
    return true;
}

void SetUndo(bool v) {
    undoState = v;
    pubUndo = true;
}

void Publish() {
    if (!model || !modelLock) return;
    if (!pubPlaces && !pubMarkers && !pubUndo && !pubCalib) return;
    std::unique_lock<std::mutex> g(*modelLock, std::try_to_lock);
    if (!g.owns_lock()) return;
    if (pubUndo) model->canUndoTeleport = undoState;
    if (pubPlaces) {
        std::vector<core::Location> list;
        list.reserve(places.size());
        for (const Place& p : places) list.push_back(p.loc);
        model->places.swap(list);
    }
    if (pubMarkers) model->markers.swap(pendMarkers);
    if (pubCalib) {
        model->calibPoints = 2;
        for (int i = 0; i < 2; ++i) {
            model->calibU[i] = calU[i];
            model->calibV[i] = calV[i];
            model->calibX[i] = calX[i];
            model->calibY[i] = calY[i];
        }
    }
    pendMarkers.clear();
    pubUndo = pubPlaces = pubMarkers = pubCalib = false;
}

bool TerrainAt(float x, float z, float& h) {
    if (!R.terrainHeight) return false;
    Vec3 p{x, 0.0f, z};
    bool ok = false;
    Object* r = un::Call(R.terrainHeight, nullptr, {&p}, &ok);
    if (!ok || !r) return false;
    h = il2::Result<float>(r, 0.0f);
    return std::isfinite(h) && std::fabs(h) < 100000.0f;
}

bool InsideRaw(float x, float y, float z) {
    Vec3 p{x, y, z};
    return un::CallBool(R.terrainInside, nullptr, {&p}, true);
}

bool Inside(const Ctx& c, float x, float y, float z) {
    if (!R.terrainInside || insideState < 0) return true;
    if (insideState == 0) {
        Object* tr = PlayerTr(c);
        if (!tr) return true;
        Vec3 p = un::Position(tr);
        float h = 0;
        if (!TerrainAt(p.x, p.z, h)) return true;
        insideState = InsideRaw(p.x, h, p.z) ? 1 : -1;
        if (insideState < 0) {
            LOG("map: island bounds check ignored");
            return true;
        }
    }
    return InsideRaw(x, y, z);
}

float SurfaceAt(float x, float z, float h) {
    un::RayHit hit;
    Vec3 origin{x, h + 61.0f, z}, down{0.0f, -1.0f, 0.0f};
    if (un::Raycast(origin, down, 62.0f, hit, ~(1 << 2), 1) && hit.normal.y > 0.6f && hit.point.y > h + 0.3f && hit.point.y < h + 60.0f)
        return hit.point.y;
    return h;
}

bool KnightVRiding() {
    if (!R.knightV || !R.knightActive || !R.lpSpecial) return false;
    Object* go = un::Call(R.lpSpecial, nullptr);
    if (!un::Alive(go)) return false;
    Object* a = un::CompInChildren(go, R.knightV, true);
    return a && un::CallBool(R.knightActive, a);
}

const char* Blocked(const Ctx& c) {
    if (!c.inWorld || !c.player) return "Load a save first";
    if (c.session == core::Session::Client && !c.cheats) return "The host has cheats switched off";
    Object* st = R.lpStats ? un::Call(R.lpStats, nullptr) : nullptr;
    if (un::Alive(st)) {
        if (R.statsDead && un::CallBool(R.statsDead, st)) return "Not while you are dead";
        if (R.statsDying && un::CallBool(R.statsDying, st)) return "Not while you are knocked down";
    }
    if (Flag(R.cutscenePlaying)) return "Wait until the cutscene ends";
    if (Flag(R.lpEndgame)) return "Not during the ending";
    if (Flag(R.lpGolfCart)) return "Get out of the golf cart first";
    if (Flag(R.lpGliding)) return "Land the hang glider first";
    if (R.lpRaft && un::Alive(un::Call(R.lpRaft, nullptr))) return "Get off the raft first";
    if (KnightVRiding()) return "Get off the Knight V first";
    if (R.lpView) {
        int v = un::CallInt(R.lpView, nullptr, {}, K.viewWorld);
        if (v == K.viewInventory) return "Close the inventory first";
        if (v != K.viewWorld) return "Wait until you can move again";
    }
    return nullptr;
}

void Protect() {
    Object* f = Fpc();
    if (!f || !un::Enabled(f)) return;
    if (R.fpcClearFall) un::Call(R.fpcClearFall, f);
    if (R.fpcSetGrounded) {
        bool no = false;
        un::Call(R.fpcSetGrounded, f, {&no});
    }
    if (R.fpcPrevGrounded) un::SetVal<bool>(f, R.fpcPrevGrounded, false);
}

void MoveTo(Vec3 p, bool ground, double now) {
    if (R.lpCaveCheck) {
        bool canExit = true;
        un::Call(R.lpCaveCheck, nullptr, {&p, &canExit});
    }
    un::Call(R.lpTeleport, nullptr, {&p});
    Protect();
    arrival = Arrival{};
    arrival.active = true;
    arrival.ground = ground;
    arrival.start = now;
}

const Place* PlaceAt(float x, float y) {
    for (const Place& p : places)
        if (std::fabs(p.loc.x - x) < 0.5f && std::fabs(p.loc.y - y) < 0.5f) return &p;
    return nullptr;
}

bool CartNear(Vec3 t) {
    for (uint32_t h : carts) {
        Object* o = il2::Pinned(h);
        if (!un::Alive(o)) continue;
        Vec3 p = un::Position(o);
        if (std::hypot(p.x - t.x, p.z - t.z) < 2.0f && std::fabs(p.y - t.y) < 3.0f) return true;
    }
    return false;
}

void DoTeleport(const Ctx& c, const Request& r, double now) {
    if (const char* why = Blocked(c)) {
        Note(why);
        return;
    }
    Object* tr = PlayerTr(c);
    if (!tr) {
        Note("Wait until you can move again");
        return;
    }
    Vec3 from = un::Position(tr);
    Vec3 target{r.x, r.z, -r.y};
    bool ground = !r.useZ;
    if (r.useZ) {
        if (const Place* p = PlaceAt(r.x, r.y)) ground = p->ground;
        if (CartNear(target)) {
            target.x += 3.0f;
            ground = true;
        }
    }
    if (!std::isfinite(target.x) || !std::isfinite(target.y) || !std::isfinite(target.z)) return;
    if (ground) {
        float h = 0;
        if (!TerrainAt(target.x, target.z, h)) {
            Note("Could not find the ground there");
            return;
        }
        if (!Inside(c, target.x, h, target.z)) {
            Note("That spot is outside the island");
            return;
        }
        target.y = SurfaceAt(target.x, target.z, h) + 1.0f;
    }
    undo.valid = true;
    undo.pos = from;
    SetUndo(true);
    MoveTo(target, ground, now);
    LOG("map: teleported to %.0f %.0f %.0f", target.x, target.y, target.z);
}

void DoUndo(const Ctx& c, double now) {
    if (!undo.valid) {
        SetUndo(false);
        Note("Nothing to undo");
        return;
    }
    if (const char* why = Blocked(c)) {
        Note(why);
        return;
    }
    Vec3 back = undo.pos;
    undo = Spot{};
    SetUndo(false);
    MoveTo(back, false, now);
}

void StepArrival(const Ctx& c, double now) {
    if (!arrival.active) return;
    double t = now - arrival.start;
    Object* f = Fpc();
    bool live = f && un::Enabled(f);
    bool grounded = live && R.fpcGrounded && un::CallBool(R.fpcGrounded, f);
    if (live && !grounded && R.fpcClearFall) un::Call(R.fpcClearFall, f);
    if (arrival.ground && arrival.fixes < 4 && t > 0.4 && t < 6.0 && !Flag(R.lpInCaves)) {
        Object* tr = PlayerTr(c);
        float h = 0;
        if (tr) {
            Vec3 p = un::Position(tr);
            if (TerrainAt(p.x, p.z, h) && p.y < h - 2.0f) {
                Vec3 q{p.x, SurfaceAt(p.x, p.z, h) + 1.0f, p.z};
                un::Call(R.lpTeleport, nullptr, {&q});
                Protect();
                ++arrival.fixes;
                LOG("map: lifted the player back above the ground");
            }
        }
    }
    if (grounded && t > 0.3) {
        if (arrival.groundedSince <= 0) arrival.groundedSince = now;
    } else {
        arrival.groundedSince = 0;
    }
    bool settled = arrival.groundedSince > 0 && now - arrival.groundedSince > 0.5;
    if ((settled && (!arrival.ground || t > 6.0)) || t > 12.0) arrival = Arrival{};
}

void DropCarts() {
    for (uint32_t h : carts) il2::Unpin(h);
    carts.clear();
}

void RefreshCarts() {
    DropCarts();
    if (!R.golfCart) return;
    for (Object* o : un::FindAll(R.golfCart, false))
        if (uint32_t h = il2::Weak(o)) carts.push_back(h);
}

const Area* AreaOf(int value) {
    for (const Area& a : areaNames)
        if (a.value == value) return &a;
    return nullptr;
}

bool Flag(Object* o, const Fld& f) { return o && f && un::Val<bool>(o, f, false); }

bool Live(Object* comp) {
    Object* go = un::GameObjectOf(comp);
    return go && un::E.goActiveInHierarchy && un::CallBool(un::E.goActiveInHierarchy, go);
}

bool Sane(Vec3 p) {
    if (!std::isfinite(p.x) || !std::isfinite(p.y) || !std::isfinite(p.z)) return false;
    if (std::fabs(p.x) < 0.01f && std::fabs(p.y) < 0.01f && std::fabs(p.z) < 0.01f) return false;
    return std::fabs(p.x) < 4000.0f && std::fabs(p.z) < 4000.0f && p.y > -1000.0f && p.y < 3000.0f;
}

std::string Trim(const std::string& s) {
    size_t a = 0, b = s.size();
    while (a < b && std::isspace((unsigned char)s[a])) ++a;
    while (b > a && std::isspace((unsigned char)s[b - 1])) --b;
    return s.substr(a, b - a);
}

std::string Squash(const std::string& s) {
    std::string out;
    for (char ch : s)
        if (std::isalnum((unsigned char)ch)) out += (char)std::tolower((unsigned char)ch);
    return out;
}

bool LooksLikeKey(const std::string& s) {
    if (s.empty() || s.rfind("No translation", 0) == 0) return true;
    bool lower = false, underscore = false, space = false;
    for (char ch : s) {
        if (std::islower((unsigned char)ch)) lower = true;
        if (ch == '_') underscore = true;
        if (ch == ' ') space = true;
    }
    return underscore && !lower && !space;
}

int Lit(Class* c, const char* name, int fallback) {
    if (!c) return fallback;
    long long v = il2::EnumValue(c, name, LLONG_MIN);
    return v == LLONG_MIN ? fallback : (int)v;
}

bool NearName(const std::vector<Found>& list, const std::string& name, Vec3 p, float r) {
    for (const Found& f : list)
        if (f.name == name && un::Dist(f.pos, p) < r) return true;
    return false;
}

bool NearKind(const std::vector<Found>& list, Kind k, Vec3 p, float r) {
    for (const Found& f : list)
        if (f.kind == k && un::Dist(f.pos, p) < r) return true;
    return false;
}

struct Owned {
    Object* inv = nullptr;
    std::unordered_map<int, bool> seen;

    bool Has(int id) {
        if (!inv || !R.invOwns || id <= 0) return false;
        auto it = seen.find(id);
        if (it != seen.end()) return it->second;
        bool v = un::CallBool(R.invOwns, inv, {&id}, false);
        seen[id] = v;
        return v;
    }
};

void AddWant(int id, const std::string& name, const char* icon, bool unique) {
    if (id <= 0 || name.empty() || wants.count(id)) return;
    wants[id] = Want{name, icon, unique};
}

Class* HeldClass(Object* d) {
    if (!R.idHeld || !R.heldBase) return nullptr;
    Object* held = un::Ref(d, R.idHeld);
    if (!un::Alive(held)) return nullptr;
    Object* hc = un::CompInChildren(held, R.heldBase, true);
    return hc ? il2::ClassOf(hc) : nullptr;
}

bool Is(Class* k, Class* c) { return k && c && il2::IsSubclass(k, c); }

std::string ItemTitle(Object* d) {
    Object* ui = R.idUi ? un::Ref(d, R.idUi) : nullptr;
    if (!ui) return {};
    std::string t;
    if (R.uiGetTitle) t = Trim(il2::Str(un::Call(R.uiGetTitle, ui)));
    if (LooksLikeKey(t) && R.uiTitle) t = Trim(il2::Str(un::Ref(ui, R.uiTitle)));
    return LooksLikeKey(t) ? std::string() : t;
}

std::string KeycardName(const std::string& raw, const std::string& title) {
    std::string key = Squash(raw + " " + title);
    if (key.find("maintenance") != std::string::npos) return "Maintenance keycard";
    if (key.find("vip") != std::string::npos) return "VIP keycard";
    if (key.find("guest") != std::string::npos) return "Guest keycard";
    std::string name = title.empty() ? Pretty(raw) : title;
    if (name.empty()) return "Keycard";
    return Contains(name, "key") ? name : name + " keycard";
}

bool EnsureWants() {
    if (wantsReady) return !wants.empty();
    if (!R.database || !R.dbInstance || !R.dbList || !R.idId) return false;
    Object* db = un::Static(R.dbInstance);
    if (!un::Alive(db)) return false;
    std::vector<Object*> items = il2::ListItems(un::Ref(db, R.dbList));
    if (items.empty()) return false;
    struct Known {
        const char* lit;
        int id;
        const char* name;
        const char* icon;
        bool unique;
    };
    static const Known kKnown[] = {
        {"ArtifactPieceA", 662, "Artifact piece A", ICON_SPARKLES, true},
        {"ArtifactPieceB", 667, "Artifact piece B", ICON_SPARKLES, true},
        {"ArtifactPieceC", 668, "Artifact piece C", ICON_SPARKLES, true},
        {"ArtifactPieceD", 669, "Artifact piece D", ICON_SPARKLES, true},
        {"ArtifactPieceE", 689, "Artifact piece E", ICON_SPARKLES, true},
        {"ArtifactPieceF", 708, "Artifact piece F", ICON_SPARKLES, true},
        {"ArtifactPieceG", 712, "Artifact piece G", ICON_SPARKLES, true},
        {"PistolItemId", 355, "Pistol", ICON_CROSSHAIR, true},
        {"RevolverItemId", 386, "Revolver", ICON_CROSSHAIR, true},
        {"ShotgunId", 358, "Shotgun", ICON_CROSSHAIR, true},
        {"RifleId", 361, "Rifle", ICON_CROSSHAIR, true},
        {"CrossbowId", 365, "Crossbow", ICON_CROSSHAIR, true},
        {"StunGunItemId", 353, "Stun gun", ICON_CROSSHAIR, true},
        {"ChainsawId", 394, "Chainsaw", ICON_CROSSHAIR, true},
        {"RopegunId", 522, "Rope gun", ICON_WRENCH, true},
        {"RebreatherId", 444, "Rebreather", ICON_WRENCH, true},
        {"ShovelId", 485, "Shovel", ICON_WRENCH, true},
        {"NightVisionGogglesId", 354, "Night vision goggles", ICON_WRENCH, true},
        {"FlashlightId", 471, "Flashlight", ICON_WRENCH, false},
        {"GoldenArmourId", 572, "Golden armor", ICON_SHIELD, true},
        {"GpsLocatorId", 529, "GPS locator", ICON_NAVIGATION, false},
    };
    for (const Known& k : kKnown) AddWant(Lit(R.database, k.lit, k.id), k.name, k.icon, k.unique);
    for (Object* d : items) {
        if (!un::Alive(d)) continue;
        int id = un::Val<int>(d, R.idId, 0);
        if (id <= 0 || wants.count(id)) continue;
        std::string raw = R.idName ? Trim(il2::Str(un::Ref(d, R.idName))) : std::string();
        std::string name = Squash(raw);
        Class* held = HeldClass(d);
        if (Is(held, R.keyCard) || name.find("keycard") != std::string::npos)
            AddWant(id, KeycardName(raw, ItemTitle(d)), ICON_LOCK, true);
        else if (Is(held, R.katana) || name == "katana")
            AddWant(id, "Katana", ICON_CROSSHAIR, true);
        else if (Is(held, R.machete) || name == "machete")
            AddWant(id, "Machete", ICON_CROSSHAIR, true);
        else if (Is(held, R.modernAxe) || name == "modernaxe")
            AddWant(id, "Modern axe", ICON_CROSSHAIR, true);
        else if (Is(held, R.putter) || name == "putter" || name == "golfputter")
            AddWant(id, "Putter", ICON_CROSSHAIR, true);
        else if (name == "compoundbow" || (Is(held, R.bow) && Squash(raw + " " + ItemTitle(d)).find("compound") != std::string::npos))
            AddWant(id, "Compound bow", ICON_CROSSHAIR, true);
    }
    wantsReady = true;
    LOG("map: %d item kinds are marked on the map", (int)wants.size());
    return !wants.empty();
}

bool UnderPool(Object* comp) {
    if (!R.spawnPool || !un::E.trParent) return false;
    Object* t = un::TransformOf(comp);
    for (int i = 0; i < 32 && un::Alive(t); ++i) {
        if (un::Comp(t, R.spawnPool)) return true;
        t = un::Call(un::E.trParent, t);
    }
    return false;
}

bool Pooled(Object* p) {
    if (UnderPool(p)) return true;
    return R.poolLink && !un::Active(p) && un::Comp(p, R.poolLink);
}

bool Gone(Object* p, int id, Owned& own) {
    if (Flag(p, R.puCollected) || Flag(p, R.puDestroying) || Flag(p, R.puPending) || Flag(p, R.puUsed)) return true;
    return (Flag(p, R.puOwnedDestroy) || Flag(p, R.puOwnedHide)) && own.Has(id);
}

Found ItemSpot(const Want& w, int id, Vec3 pos) {
    Found f;
    f.name = w.name;
    f.icon = w.icon;
    f.kind = Kind::Item;
    f.pos = pos;
    f.lift = 1.0f;
    f.item = id;
    return f;
}

void AddEntrances(std::vector<Found>& out) {
    if (!R.caveEntrance || !R.ceArea) return;
    std::vector<Found> ents;
    for (Object* e : un::FindAll(R.caveEntrance, true)) {
        const Area* a = AreaOf(un::Val<int>(e, R.ceArea, 0));
        if (!a) continue;
        Vec3 p = un::Position(e);
        if (!Sane(p)) continue;
        std::string name = a->name + " entrance";
        if (NearName(ents, name, p, 12.0f)) continue;
        Found f;
        f.name = name;
        f.icon = a->bunker ? ICON_WAREHOUSE : ICON_MOUNTAIN;
        f.kind = Kind::Area;
        f.pos = p;
        f.lift = 1.0f;
        ents.push_back(f);
    }
    out.insert(out.end(), ents.begin(), ents.end());
}

void AddVillages(std::vector<Found>& out) {
    if (!R.village || !R.wsInstance || !R.wsZones) return;
    Object* ws = un::Static(R.wsInstance);
    if (!un::Alive(ws)) return;
    for (Object* zn : il2::ListItems(un::Ref(ws, R.wsZones))) {
        if (!un::Alive(zn) || !il2::IsSubclass(il2::ClassOf(zn), R.village)) continue;
        Vec3 p = un::Position(zn);
        if (R.villageCenter) {
            bool ok = false;
            Object* r = un::Call(R.villageCenter, zn, {}, &ok);
            Vec3 cp = ok ? il2::Result<Vec3>(r, p) : p;
            if (std::isfinite(cp.x) && std::isfinite(cp.z) && (std::fabs(cp.x) > 0.01f || std::fabs(cp.z) > 0.01f)) p = cp;
        }
        if (!std::isfinite(p.x) || !std::isfinite(p.y) || !std::isfinite(p.z)) continue;
        std::string raw = R.zbName ? il2::Str(un::Ref(zn, R.zbName)) : std::string();
        if (raw.empty()) {
            raw = un::Name(zn);
            size_t at = raw.find("Cannibal");
            if (at != std::string::npos) raw.erase(at, 8);
        }
        std::string name = Pretty(raw);
        Found v;
        v.name = name.empty() ? "Cannibal village" : Contains(name, "village") ? name : "Village: " + name;
        v.icon = ICON_TENT;
        v.kind = Kind::Village;
        v.pos = p;
        v.ground = true;
        out.push_back(v);
    }
}

void AddPrinters(std::vector<Found>& out) {
    if (!R.printer) return;
    std::vector<Found> list;
    for (Object* o : un::FindAll(R.printer, true)) {
        Vec3 p = un::Position(o);
        if (!Sane(p)) continue;
        std::string where = R.prName ? Pretty(Trim(il2::Str(un::Ref(o, R.prName)))) : std::string();
        std::string name = where.empty() ? "3D printer" : "3D printer (" + where + ")";
        if (NearName(list, name, p, 5.0f)) continue;
        Found f;
        f.name = name;
        f.icon = ICON_LAYERS;
        f.kind = Kind::Printer;
        f.pos = p;
        f.lift = 1.2f;
        list.push_back(f);
    }
    out.insert(out.end(), list.begin(), list.end());
}

void AddPickups(std::vector<Found>& out, std::vector<Found>& gone, Owned& own, Vec3 me) {
    if (!R.pickup || !R.puItem) return;
    for (Object* p : un::FindAll(R.pickup, true)) {
        int id = un::Val<int>(p, R.puItem, 0);
        auto w = wants.find(id);
        if (w == wants.end() || Flag(p, R.puForced)) continue;
        Vec3 pos = un::Position(p);
        if (!Sane(pos) || un::Dist(pos, me) < 3.0f) continue;
        if (!Live(p) && Pooled(p)) continue;
        Found f = ItemSpot(w->second, id, pos);
        if (Gone(p, id, own)) {
            gone.push_back(f);
            continue;
        }
        if (!NearName(out, f.name, pos, 3.0f)) out.push_back(f);
    }
}

void AddArmour(std::vector<Found>& out, std::vector<Found>& gone, Owned& own, Vec3 me) {
    if (!R.goldenArmour || !R.pickup || !R.puItem) return;
    Want w{"Golden armor", ICON_SHIELD, true};
    for (Object* g : un::FindAll(R.goldenArmour, true)) {
        Object* p = un::Comp(g, R.pickup);
        if (!p) p = un::CompInChildren(g, R.pickup, true);
        if (!p) p = un::CompInParent(g, R.pickup);
        if (!p) continue;
        int id = un::Val<int>(p, R.puItem, 0);
        Vec3 pos = un::Position(p);
        if (!Sane(pos)) pos = un::Position(g);
        if (!Sane(pos) || un::Dist(pos, me) < 3.0f) continue;
        if (!Live(p) && Pooled(p)) continue;
        Found f = ItemSpot(w, id, pos);
        if (Gone(p, id, own)) {
            gone.push_back(f);
            continue;
        }
        if (!NearName(out, f.name, pos, 4.0f)) out.push_back(f);
    }
}

std::vector<Object*> QueueItems(Object* q) {
    std::vector<Object*> out;
    if (!q) return out;
    Class* c = il2::ClassOf(q);
    il2::Field* fa = il2::FindField(c, "_array");
    il2::Field* fh = il2::FindField(c, "_head");
    il2::Field* fs = il2::FindField(c, "_size");
    if (!fa || !fh || !fs) return out;
    Object* arr = il2::Get<Object*>(q, il2::Offset(fa));
    size_t len = il2::Length(arr);
    int head = il2::Get<int>(q, il2::Offset(fh)), size = il2::Get<int>(q, il2::Offset(fs));
    if (!len || head < 0 || size <= 0 || (size_t)size > len) return out;
    for (int i = 0; i < size; ++i) out.push_back(il2::At(arr, ((size_t)head + (size_t)i) % len));
    return out;
}

void AddVirtual(std::vector<Found>& out, Owned& own) {
    if (!R.vpManager) return;
    Object* mgr = un::FindOne(R.vpManager);
    if (!mgr) return;
    auto take = [&](int id, Vec3 pos, bool runtime) {
        auto w = wants.find(id);
        if (w == wants.end() || !Sane(pos)) return;
        if (!runtime && w->second.unique && own.Has(id)) return;
        Found f = ItemSpot(w->second, id, pos);
        if (!NearName(out, f.name, pos, 3.0f)) out.push_back(f);
    };
    if (R.vmInstances)
        for (const auto& [k, v] : il2::DictEntries(un::Ref(mgr, R.vmInstances))) {
            int key = k ? *(int*)k : 0;
            if (!wants.count(key)) continue;
            for (Object* vp : il2::ListItems(v)) {
                if (!un::Alive(vp) || !Live(vp)) continue;
                int id = R.vpItem ? un::Val<int>(vp, R.vpItem, key) : key;
                Vec3 pos = un::Position(vp);
                if (!Sane(pos) && R.vpSpot) pos = un::Val<Vec3>(vp, R.vpSpot, Vec3{});
                take(id > 0 ? id : key, pos, Flag(vp, R.vpRuntime));
            }
        }
    if (R.vmQueue && R.vdPos)
        for (const auto& [k, q] : il2::DictEntries(un::Ref(mgr, R.vmQueue))) {
            int key = k ? *(int*)k : 0;
            if (!wants.count(key)) continue;
            for (Object* d : QueueItems(q))
                if (d) take(key, un::Val<Vec3>(d, R.vdPos, Vec3{}), Flag(d, R.vdRuntime));
        }
}

void LoadPoiNames() {
    if (poiReady || !R.poiList || !R.poiLink) return;
    Object* data = nullptr;
    if (R.playerPoi && R.ppData)
        if (Object* pp = un::FindOne(R.playerPoi)) data = un::Ref(pp, R.ppData);
    if (!un::Alive(data) && R.poiTrigger && R.ptData)
        for (Object* t : un::FindAll(R.poiTrigger, true)) {
            data = un::Ref(t, R.ptData);
            if (un::Alive(data)) break;
        }
    if (!un::Alive(data)) return;
    poiReady = true;
    for (Object* e : il2::ListItems(un::Ref(data, R.poiList))) {
        if (!e) continue;
        std::string link = Trim(il2::Str(un::Ref(e, R.poiLink)));
        if (link.empty()) continue;
        std::string shown;
        Object* ls = R.poiName ? un::Ref(e, R.poiName) : nullptr;
        if (ls && R.locGet && !(R.locEmpty && un::CallBool(R.locEmpty, ls, {}, true))) shown = Trim(il2::Str(un::Call(R.locGet, ls)));
        if (LooksLikeKey(shown) || shown.size() > 60) shown.clear();
        poiNames[link] = shown;
    }
    LOG("map: %d point of interest names", (int)poiNames.size());
}

std::string PoiName(const std::string& link) {
    auto it = poiNames.find(link);
    if (it != poiNames.end() && !it->second.empty()) return it->second;
    std::string p = Pretty(link);
    return p.empty() ? "Point of interest" : p;
}

bool CartAt(Vec3 p, float r) {
    for (uint32_t h : carts) {
        Object* o = il2::Pinned(h);
        if (un::Alive(o) && un::Dist(un::Position(o), p) < r) return true;
    }
    return false;
}

void AddGps(std::vector<Found>& out, std::vector<Found>& gone, Vec3 me) {
    if (!R.gpsLocator) return;
    LoadPoiNames();
    std::vector<Found> pois, signals;
    for (Object* g : un::FindAll(R.gpsLocator, true)) {
        if ((R.glActor && un::Ref(g, R.glActor)) || (R.glModule && un::Ref(g, R.glModule))) continue;
        if (R.glStyle && un::Val<int>(g, R.glStyle, 0) == K.pinPlayer) continue;
        Vec3 p = un::Position(g);
        if (!Sane(p) || un::Dist(p, me) < 3.0f) continue;
        std::string link = R.glPoi ? Trim(il2::Str(un::Ref(g, R.glPoi))) : std::string();
        if (!link.empty()) {
            Found f;
            f.name = PoiName(link);
            f.icon = ICON_MAP_PIN;
            f.kind = Kind::Poi;
            f.pos = p;
            f.lift = 1.0f;
            if (NearKind(out, Kind::Area, p, 20.0f) || NearKind(out, Kind::Village, p, 40.0f) || NearName(pois, f.name, p, 10.0f)) continue;
            float h = 0;
            if (TerrainAt(p.x, p.z, h) && p.y > h - 3.0f) f.ground = true;
            pois.push_back(f);
            continue;
        }
        std::string text = R.glText ? Trim(il2::Str(un::Ref(g, R.glText))) : std::string();
        Found f;
        int letters = 0;
        for (char ch : text) letters += std::isalpha((unsigned char)ch) ? 1 : 0;
        f.name = letters >= 3 && !LooksLikeKey(text) && text.size() <= 40 ? text : "GPS signal";
        f.icon = ICON_NAVIGATION;
        f.kind = Kind::Signal;
        f.pos = p;
        f.lift = 1.0f;
        if (R.glActive && !Flag(g, R.glActive)) {
            gone.push_back(f);
            continue;
        }
        if (CartAt(p, 8.0f) || NearKind(out, Kind::Item, p, 6.0f) || NearName(signals, f.name, p, 3.0f)) continue;
        signals.push_back(f);
    }
    for (Found& s : signals)
        if (!NearKind(pois, Kind::Poi, s.pos, 6.0f)) out.push_back(s);
    out.insert(out.end(), pois.begin(), pois.end());
}

bool Kept(Kind k) { return k == Kind::Item || k == Kind::Signal; }

void Remember(std::vector<Found>& out, const std::vector<Found>& gone, Owned& own, Vec3 me, bool hasMe) {
    for (const Found& g : gone)
        memory.erase(std::remove_if(memory.begin(), memory.end(),
                                    [&](const Found& m) { return m.name == g.name && un::Dist(m.pos, g.pos) < 4.0f; }),
                     memory.end());
    std::vector<char> seen(memory.size(), 0);
    for (const Found& f : out) {
        if (!Kept(f.kind)) continue;
        bool hit = false;
        for (size_t i = 0; i < memory.size() && !hit; ++i)
            if (!seen[i] && memory[i].name == f.name && un::Dist(memory[i].pos, f.pos) < 4.0f) {
                memory[i].pos = f.pos;
                seen[i] = 1;
                hit = true;
            }
        if (!hit && memory.size() < 1000) {
            memory.push_back(f);
            seen.push_back(1);
        }
    }
    std::vector<Found> kept;
    for (size_t i = 0; i < memory.size(); ++i) {
        const Found& m = memory[i];
        if (seen[i]) {
            kept.push_back(m);
            continue;
        }
        if (hasMe && std::hypot(m.pos.x - me.x, m.pos.z - me.z) < 40.0f && std::fabs(m.pos.y - me.y) < 25.0f) continue;
        auto w = wants.find(m.item);
        if (m.item > 0 && w != wants.end() && w->second.unique && own.Has(m.item)) continue;
        kept.push_back(m);
        out.push_back(m);
    }
    memory.swap(kept);
}

void BuildPlaces(const Ctx& c) {
    Vec3 me{1e6f, 1e6f, 1e6f};
    bool hasMe = false;
    if (Object* tr = PlayerTr(c)) {
        Vec3 p = un::Position(tr);
        if (std::isfinite(p.x) && std::isfinite(p.y) && std::isfinite(p.z)) {
            me = p;
            hasMe = true;
        }
    }
    Owned own;
    if (R.lpInventory && R.invOwns) {
        Object* inv = un::Call(R.lpInventory, nullptr);
        if (un::Alive(inv)) own.inv = inv;
    }
    std::vector<Found> found, gone;
    AddEntrances(found);
    AddVillages(found);
    AddPrinters(found);
    if (EnsureWants()) {
        AddPickups(found, gone, own, me);
        AddArmour(found, gone, own, me);
        AddVirtual(found, own);
    }
    AddGps(found, gone, me);
    Remember(found, gone, own, me, hasMe);
    std::stable_sort(found.begin(), found.end(), [](const Found& a, const Found& b) {
        if (a.name != b.name) return a.name < b.name;
        if (a.pos.x != b.pos.x) return a.pos.x < b.pos.x;
        return a.pos.z < b.pos.z;
    });
    std::vector<Place> out;
    for (size_t i = 0; i < found.size() && out.size() < 800;) {
        size_t j = i;
        while (j < found.size() && found[j].name == found[i].name) ++j;
        for (size_t k = i; k < j && out.size() < 800; ++k) {
            const Found& f = found[k];
            Place p;
            p.loc.name = k == i ? f.name : f.name + " " + std::to_string(k - i + 1);
            p.loc.x = f.pos.x;
            p.loc.y = -f.pos.z;
            p.loc.z = f.pos.y + f.lift;
            p.loc.icon = f.icon;
            p.ground = f.ground;
            out.push_back(p);
        }
        i = j;
    }
    bool same = out.size() == places.size();
    for (size_t i = 0; same && i < out.size(); ++i)
        same = out[i].loc.name == places[i].loc.name && out[i].loc.x == places[i].loc.x && out[i].loc.y == places[i].loc.y &&
               out[i].loc.z == places[i].loc.z && out[i].loc.icon == places[i].loc.icon && out[i].ground == places[i].ground;
    if (same) return;
    places = std::move(out);
    pubPlaces = true;
    LOG("map places: %d (%d remembered)", (int)places.size(), (int)memory.size());
}

void BuildMarkers(const Ctx& c) {
    std::vector<core::Marker> mk;
    if (Object* tr = PlayerTr(c)) {
        Vec3 p = un::Position(tr);
        Object* cam = R.lpCamTr ? un::Call(R.lpCamTr, nullptr) : nullptr;
        if (!un::Alive(cam)) cam = tr;
        Vec3 f = un::Forward(cam);
        float yaw = std::fabs(f.x) + std::fabs(f.z) > 1e-4f ? std::atan2(-f.z, f.x) : 0.0f;
        mk.push_back({core::MarkerType::Player, "You", p.x, -p.z, p.y, yaw});
    }
    for (uint32_t h : carts) {
        Object* o = il2::Pinned(h);
        if (!un::Alive(o)) continue;
        Vec3 p = un::Position(o);
        mk.push_back({core::MarkerType::Vehicle, "Golf cart", p.x, -p.z, p.y, 0});
    }
    for (const Place& pl : places) mk.push_back({core::MarkerType::Place, pl.loc.name, pl.loc.x, pl.loc.y, pl.loc.z, 0, pl.loc.icon});
    pendMarkers = std::move(mk);
    pubMarkers = true;
}

bool SameNative(Object* a, Object* b) {
    if (!un::Alive(a) || !un::Alive(b)) return false;
    return il2::Get<void*>(a, un::E.cachedPtr.off) == il2::Get<void*>(b, un::E.cachedPtr.off);
}

int TexSize(Object* tex, const char* getter) {
    Method* m = il2::FindMethod(il2::ClassOf(tex), getter, 0);
    return m ? un::CallInt(m, tex, {}, 0) : 0;
}

std::vector<uint8_t> GrabPng(Object* tex, float u0, float v0, float uw, float vh, int pw, int ph) {
    std::vector<uint8_t> out;
    Object* rt = un::Call(R.rtGet, nullptr, {&pw, &ph});
    if (!un::Alive(rt)) return out;
    Object* prev = un::Call(R.rtActiveGet, nullptr);
    Vec2 scale{uw, vh}, offset{u0, v0};
    bool blitted = false;
    un::Call(R.blit, nullptr, {tex, rt, &scale, &offset}, &blitted);
    un::Call(R.rtActiveSet, nullptr, {rt});
    bool active = SameNative(un::Call(R.rtActiveGet, nullptr), rt);
    Object* t2 = nullptr;
    bool made = false;
    if (blitted && active) {
        t2 = il2::New(R.texture2d);
        if (t2) un::Call(R.tex2dCtor, t2, {&pw, &ph}, &made);
    }
    if (made) {
        float rect[4] = {0.0f, 0.0f, (float)pw, (float)ph};
        int zero = 0;
        bool read = false;
        un::Call(R.readPixels, t2, {rect, &zero, &zero}, &read);
        Object* png = read ? un::Call(R.encodePng, nullptr, {t2}) : nullptr;
        size_t n = il2::Length(png);
        if (n >= 1000) {
            const uint8_t* d = (const uint8_t*)il2::Data(png);
            out.assign(d, d + n);
        }
    }
    un::Call(R.rtActiveSet, nullptr, {un::Alive(prev) ? prev : nullptr});
    un::Call(R.rtRelease, nullptr, {rt});
    if (made) un::Destroy(t2);
    return out;
}

bool MapCorners(Object* root, Object* surf, Vec2 ws, float out[4][2]) {
    Object* arr = il2::NewArray(un::E.vector3, 4);
    if (!arr || il2::Length(arr) < 4) return false;
    bool ok = false;
    un::Call(R.rtCorners, surf, {arr}, &ok);
    if (!ok) return false;
    Vec3 wc[4];
    std::memcpy(wc, il2::Data(arr), sizeof(wc));
    bool rok = false;
    Object* boxed = un::Call(R.rtRect, root, {}, &rok);
    if (!rok) return false;
    URect rr = il2::Result<URect>(boxed, URect{});
    if (!(rr.w > 1.0f) || !(rr.h > 1.0f)) return false;
    float cx = rr.x + rr.w * 0.5f, cy = rr.y + rr.h * 0.5f;
    for (int k = 0; k < 4; ++k) {
        bool tok = false;
        Object* r = un::Call(R.trInverse, root, {&wc[k]}, &tok);
        if (!tok) return false;
        Vec3 l = il2::Result<Vec3>(r, Vec3{});
        float wx = (l.x - cx) / (rr.w * 0.5f) * ws.x;
        float wz = (l.y - cy) / (rr.h * 0.5f) * ws.y;
        if (!std::isfinite(wx) || !std::isfinite(wz)) return false;
        out[k][0] = wx;
        out[k][1] = -wz;
    }
    return true;
}

struct GpsPick {
    Object* root = nullptr;
    Object* surf = nullptr;
    Object* tex = nullptr;
    Vec2 ws;
    float u0 = 0, v0 = 0, uw = 1, vh = 1;
    int tw = 0, th = 0;
    double area = 0;
};

bool ReadGps(Object* t, GpsPick& g) {
    Object* root = un::Ref(t, R.gpsRoot);
    Object* surf = un::Ref(t, R.gpsSurface);
    if (!un::Alive(root) || !un::Alive(surf)) return false;
    Vec2 ws = un::Val<Vec2>(t, R.gpsWorldSize, Vec2{});
    if (!(ws.x > 100.0f) || !(ws.y > 100.0f) || ws.x > 20000.0f || ws.y > 20000.0f) return false;
    Object* gr = un::Comp(surf, R.graphic);
    if (!gr) return false;
    Class* gc = il2::ClassOf(gr);
    Method* mt = il2::FindMethod(gc, "get_mainTexture", 0);
    Object* tex = mt ? un::Call(mt, gr) : nullptr;
    if (!un::Alive(tex)) return false;
    int tw = TexSize(tex, "get_width"), th = TexSize(tex, "get_height");
    if (tw < 64 || th < 64) return false;
    float u0 = 0, v0 = 0, uw = 1, vh = 1;
    if (R.rawImage && R.rawUv && il2::IsSubclass(gc, R.rawImage)) {
        bool ok = false;
        Object* r = un::Call(R.rawUv, gr, {}, &ok);
        URect uv = ok ? il2::Result<URect>(r, URect{0, 0, 1, 1}) : URect{0, 0, 1, 1};
        u0 = uv.x;
        v0 = uv.y;
        uw = uv.w;
        vh = uv.h;
    } else if (R.image && R.imgSprite && R.spriteRect && il2::IsSubclass(gc, R.image)) {
        Object* sp = un::Call(R.imgSprite, gr);
        if (un::Alive(sp)) {
            bool ok = false;
            Object* r = un::Call(R.spriteRect, sp, {}, &ok);
            URect sr = ok ? il2::Result<URect>(r, URect{}) : URect{};
            if (sr.w > 16.0f && sr.h > 16.0f) {
                u0 = sr.x / tw;
                v0 = sr.y / th;
                uw = sr.w / tw;
                vh = sr.h / th;
            }
        }
    }
    if (!(uw > 0.01f) || !(vh > 0.01f) || uw > 4.0f || vh > 4.0f || !std::isfinite(u0) || !std::isfinite(v0)) return false;
    g.root = root;
    g.surf = surf;
    g.tex = tex;
    g.ws = ws;
    g.u0 = u0;
    g.v0 = v0;
    g.uw = uw;
    g.vh = vh;
    g.tw = tw;
    g.th = th;
    g.area = (double)tw * uw * (double)th * vh;
    return true;
}

void SetCalib(float u1, float v1, float x0, float y0, float x1, float y1) {
    calU[0] = 0;
    calV[0] = 0;
    calU[1] = u1;
    calV[1] = v1;
    calX[0] = x0;
    calY[0] = y0;
    calX[1] = x1;
    calY[1] = y1;
    pubCalib = true;
}

bool ExportGps() {
    std::vector<Object*> list;
    if (R.gpsList)
        for (Object* o : il2::ListItems(un::Call(R.gpsList, nullptr)))
            if (un::Alive(o)) list.push_back(o);
    for (Object* o : un::FindAll(R.gps, true)) list.push_back(o);
    GpsPick best;
    for (Object* t : list) {
        GpsPick g;
        if (ReadGps(t, g) && g.area > best.area) best = g;
    }
    if (!best.tex) return false;
    float m[4][2];
    if (!MapCorners(best.root, best.surf, best.ws, m)) return false;
    using cf = std::complex<float>;
    cf tl(m[1][0], m[1][1]), tr(m[2][0], m[2][1]), br(m[3][0], m[3][1]), bl(m[0][0], m[0][1]);
    float wl = std::abs(tr - tl), hl = std::abs(bl - tl);
    if (!(wl > 200.0f) || !(hl > 200.0f) || wl > 80000.0f || hl > 80000.0f) {
        LOG("map: GPS picture has an unexpected size");
        return false;
    }
    int pw = (int)std::lround(std::clamp(best.tw * best.uw, 512.0f, 2048.0f));
    int ph = (int)std::lround(pw * hl / wl);
    if (ph > 2048) {
        pw = (int)std::lround(pw * 2048.0f / ph);
        ph = 2048;
    }
    if (pw < 64 || ph < 64) return false;
    cf z1(0.0f, 0.0f), z3((float)pw, (float)ph);
    cf a = (br - tl) / (z3 - z1);
    cf b = tl - a * z1;
    float err = std::max(std::abs(a * cf((float)pw, 0.0f) + b - tr), std::abs(a * cf(0.0f, (float)ph) + b - bl));
    if (err > 0.03f * std::abs(br - tl)) {
        LOG("map: GPS picture does not line up, using the relief picture");
        picTries = 99;
        return false;
    }
    std::vector<uint8_t> png = GrabPng(best.tex, best.u0, best.v0, best.uw, best.vh, pw, ph);
    if (png.empty()) return false;
    if (!WriteBytes(Folder() + L"\\map.png", png.data(), png.size())) {
        LOG("map: could not save map.png");
        return false;
    }
    SetCalib((float)pw, (float)ph, tl.real(), tl.imag(), br.real(), br.imag());
    overlay::ReloadMap();
    LOG("map picture saved from the GPS (%dx%d, world %.0f x %.0f)", pw, ph, best.ws.x, best.ws.y);
    return true;
}

void PngSink(void* ctx, void* data, int size) {
    std::vector<uint8_t>* out = (std::vector<uint8_t>*)ctx;
    const uint8_t* d = (const uint8_t*)data;
    out->insert(out->end(), d, d + size);
}

void Ramp(float t, float& r, float& g, float& b) {
    static const float stops[][4] = {{0.00f, 92, 120, 78},  {0.20f, 104, 132, 82},  {0.45f, 128, 138, 92},
                                     {0.65f, 142, 126, 100}, {0.82f, 160, 156, 150}, {1.00f, 232, 232, 236}};
    t = std::clamp(t, 0.0f, 1.0f);
    for (int i = 1; i < 6; ++i) {
        if (t > stops[i][0] && i < 5) continue;
        float k = (t - stops[i - 1][0]) / std::max(1e-4f, stops[i][0] - stops[i - 1][0]);
        k = std::clamp(k, 0.0f, 1.0f);
        r = stops[i - 1][1] + (stops[i][1] - stops[i - 1][1]) * k;
        g = stops[i - 1][2] + (stops[i][2] - stops[i - 1][2]) * k;
        b = stops[i - 1][3] + (stops[i][3] - stops[i - 1][3]) * k;
        return;
    }
}

bool FinishRelief() {
    const int n = kRelief;
    float lo = 1e30f, hi = -1e30f;
    for (int k = 0; k < n * n; ++k)
        if (reliefIn[k] && std::isfinite(reliefH[k])) {
            lo = std::min(lo, reliefH[k]);
            hi = std::max(hi, reliefH[k]);
        }
    if (!(hi > lo + 1.0f)) return false;
    float cell = 2.0f * kWorld / n;
    float lx = -1.0f, ly = 1.6f, lz = 1.0f;
    float ll = std::sqrt(lx * lx + ly * ly + lz * lz);
    lx /= ll;
    ly /= ll;
    lz /= ll;
    auto at = [&](int i, int j) {
        i = std::clamp(i, 0, n - 1);
        j = std::clamp(j, 0, n - 1);
        float h = reliefH[j * n + i];
        return std::isfinite(h) ? h : lo;
    };
    std::vector<uint8_t> px((size_t)n * n * 4, 255);
    for (int j = 0; j < n; ++j)
        for (int i = 0; i < n; ++i) {
            size_t k = (size_t)j * n + i;
            uint8_t* p = &px[k * 4];
            if (!reliefIn[k] || !std::isfinite(reliefH[k])) {
                p[0] = 26;
                p[1] = 52;
                p[2] = 82;
                continue;
            }
            float t = (reliefH[k] - lo) / (hi - lo);
            float r = 0, g = 0, b = 0;
            if (t < 0.015f) {
                r = 46;
                g = 92;
                b = 128;
            } else {
                Ramp(t, r, g, b);
                float dx = (at(i + 1, j) - at(i - 1, j)) / (2.0f * cell);
                float dz = (at(i, j - 1) - at(i, j + 1)) / (2.0f * cell);
                float nx = -dx, ny = 1.0f, nz = -dz;
                float nl = std::sqrt(nx * nx + ny * ny + nz * nz);
                float shade = (nx * lx + ny * ly + nz * lz) / nl / ly;
                shade = std::clamp(shade, 0.45f, 1.25f);
                r *= shade;
                g *= shade;
                b *= shade;
            }
            p[0] = (uint8_t)std::clamp(r, 0.0f, 255.0f);
            p[1] = (uint8_t)std::clamp(g, 0.0f, 255.0f);
            p[2] = (uint8_t)std::clamp(b, 0.0f, 255.0f);
        }
    std::vector<uint8_t> png;
    if (!stbi_write_png_to_func(&PngSink, &png, n, n, 4, px.data(), n * 4) || png.empty()) return false;
    if (!WriteBytes(Folder() + L"\\map.png", png.data(), png.size())) return false;
    SetCalib((float)n, (float)n, -kWorld, -kWorld, kWorld, kWorld);
    overlay::ReloadMap();
    LOG("map picture drawn from the terrain (%dx%d)", n, n);
    return true;
}

void ClearRelief() {
    reliefH.clear();
    reliefIn.clear();
    reliefRow = 0;
}

void StepRelief(const Ctx& c) {
    const int n = kRelief;
    if (reliefH.empty()) {
        reliefH.assign((size_t)n * n, NAN);
        reliefIn.assign((size_t)n * n, 0);
        reliefRow = 0;
    }
    auto t0 = std::chrono::steady_clock::now();
    float cell = 2.0f * kWorld / n;
    while (reliefRow < n) {
        float z = kWorld - (reliefRow + 0.5f) * cell;
        for (int i = 0; i < n; ++i) {
            float x = -kWorld + (i + 0.5f) * cell;
            size_t k = (size_t)reliefRow * n + i;
            float h = 0;
            if (TerrainAt(x, z, h)) {
                reliefH[k] = h;
                reliefIn[k] = Inside(c, x, h, z) ? 1 : 0;
            }
        }
        ++reliefRow;
        if (std::chrono::steady_clock::now() - t0 > std::chrono::milliseconds(3)) break;
    }
    if (reliefRow < n) return;
    if (!FinishRelief()) LOG("map: no picture could be made, the map shows a plain grid");
    ClearRelief();
    pic = Pic::Done;
}

void StepPicture(const Ctx& c, double now) {
    if (pic == Pic::Done) return;
    if (Folder().empty() || (!canGps && !canRelief)) {
        pic = Pic::Done;
        return;
    }
    if (pic == Pic::Wait) {
        if (picStart <= 0) picStart = now;
        if (now - picStart < 5.0) return;
        pic = canGps ? Pic::Gps : Pic::Relief;
        picTries = 0;
        picNext = 0;
    }
    if (pic == Pic::Gps) {
        if (now < picNext) return;
        picNext = now + 2.0;
        if (ExportGps()) {
            pic = Pic::Done;
            return;
        }
        if (++picTries >= 6) {
            pic = canRelief ? Pic::Relief : Pic::Done;
            ClearRelief();
            if (pic == Pic::Done) LOG("map: the GPS picture could not be saved");
        }
        return;
    }
    if (pic == Pic::Relief) StepRelief(c);
}

void Look(Class*& c, const char* assembly, const char* ns, const char* name) { c = un::C(assembly, ns, name); }

void ResolvePlayer() {
    Look(R.localPlayer, kSons, "TheForest.Utils", "LocalPlayer");
    if (R.localPlayer) {
        R.lpTransform = StaticM(R.localPlayer, "get_Transform", 0);
        R.lpCamTr = StaticM(R.localPlayer, "get_MainCamTr", 0);
        R.lpStats = StaticM(R.localPlayer, "get_Stats", 0);
        R.lpFpc = StaticM(R.localPlayer, "get_FpCharacter", 0);
        R.lpView = StaticM(R.localPlayer, "get_CurrentView", 0);
        R.lpInCaves = StaticM(R.localPlayer, "get_IsInCaves", 0);
        R.lpEndgame = StaticM(R.localPlayer, "get_IsInEndgame", 0);
        R.lpGolfCart = StaticM(R.localPlayer, "get_IsInGolfCart", 0);
        R.lpGliding = StaticM(R.localPlayer, "get_IsGliding", 0);
        R.lpRaft = StaticM(R.localPlayer, "get_AttachedRaft", 0);
        R.lpSpecial = StaticM(R.localPlayer, "get_SpecialActions", 0);
        R.lpCaveCheck = un::M(R.localPlayer, "CheckCaveForcedEnter", std::vector<std::string>{"UnityEngine.Vector3", "System.Boolean"});
        R.lpTeleport = un::M(R.localPlayer, "TeleportTo", std::vector<std::string>{"UnityEngine.Vector3"});
        if (R.lpCaveCheck && il2::IsInstance(R.lpCaveCheck)) R.lpCaveCheck = nullptr;
        if (R.lpTeleport && il2::IsInstance(R.lpTeleport)) R.lpTeleport = nullptr;
    }
    if (Class* inv = un::C(kSons, "TheForest.Items.Inventory", "PlayerInventory")) {
        if (Class* views = il2::Nested(inv, "PlayerViews")) {
            K.viewWorld = (int)il2::EnumValue(views, "World", K.viewWorld);
            K.viewInventory = (int)il2::EnumValue(views, "Inventory", K.viewInventory);
        } else {
            un::Missing("PlayerInventory.PlayerViews");
        }
    }
    Look(R.stats, kSons, "", "PlayerStats");
    if (R.stats) {
        R.statsDead = un::M(R.stats, "IsDead", 0);
        R.statsDying = un::M(R.stats, "IsDying", 0);
    }
    Look(R.cutscenes, kSons, "Sons.Cutscenes", "CutsceneManager");
    R.cutscenePlaying = StaticM(R.cutscenes, "IsCutscenePlaying", 0);
    Look(R.knightV, kSons, "Sons.Gameplay", "PlayerKnightVAction");
    R.knightActive = un::M(R.knightV, "IsActive", 0);
    Look(R.fpc, kSons, "", "FirstPersonCharacter");
    if (R.fpc) {
        R.fpcClearFall = un::M(R.fpc, "ClearFallDamageFlag", 0);
        R.fpcSetGrounded = un::M(R.fpc, "set_Grounded", std::vector<std::string>{"System.Boolean"});
        R.fpcGrounded = un::M(R.fpc, "get_Grounded", 0);
        R.fpcPrevGrounded = un::F(R.fpc, "_prevGrounded");
    }
    Look(R.terrain, "Endnight", "Endnight.Environment", "TerrainUtilities");
    R.terrainHeight = un::M(R.terrain, "GetTerrainHeight", std::vector<std::string>{"UnityEngine.Vector3"});
    R.terrainInside = un::M(R.terrain, "IsInsideBounds", std::vector<std::string>{"UnityEngine.Vector3"});
}

void ResolvePlaces() {
    Look(R.golfCart, kSons, "Sons.Gameplay", "GolfCartController");
    Look(R.caveEntrance, "Sons.Areas", "Sons.Areas", "CaveEntrance");
    Look(R.areaMask, "Sons.Areas", "Sons.Areas", "AreaMask");
    if (R.caveEntrance) R.ceArea = un::F(R.caveEntrance, "_areaId");
    areaNames.clear();
    if (R.areaMask)
        for (const char* n : {"CaveA", "CaveB", "CaveC", "CaveD", "CaveF", "CaveG", "CaveH", "BunkerA", "BunkerB", "BunkerC", "BunkerD",
                              "BunkerE", "BunkerF", "BunkerG"}) {
            long long v = il2::EnumValue(R.areaMask, n, LLONG_MIN);
            if (v != LLONG_MIN && v != 0) areaNames.push_back({(int)v, Pretty(n), std::strncmp(n, "Bunker", 6) == 0});
        }
    Look(R.worldSim, "Sons.Ai.Vail", "Sons.Ai.Vail", "VailWorldSimulation");
    if (R.worldSim) {
        R.wsInstance = un::F(R.worldSim, "_instance");
        R.wsZones = un::F(R.worldSim, "_vailZoneBases");
    }
    Look(R.zoneBase, "Sons.Ai.Vail", "Sons.Ai.Vail", "VailZoneBase");
    if (R.zoneBase) R.zbName = un::F(R.zoneBase, "_displayName");
    Look(R.village, kSons, "Sons.Characters", "CannibalVillage");
    R.villageCenter = un::M(R.village, "GetCenterPosition", 0);
}

void ResolveItems() {
    Look(R.pickup, kSons, "Sons.Gameplay", "PickUp");
    if (R.pickup) {
        R.puItem = un::F(R.pickup, "_itemId");
        R.puCollected = un::F(R.pickup, "_isCollected");
        R.puDestroying = un::F(R.pickup, "_isBeingDestroyed");
        R.puPending = un::F(R.pickup, "_pendingDestroyThroughBolt");
        R.puForced = un::F(R.pickup, "_forceDisabled");
        R.puUsed = un::F(R.pickup, "<Used>k__BackingField");
        R.puOwnedDestroy = un::F(R.pickup, "_destroyIfAlreadyOwned");
        R.puOwnedHide = un::F(R.pickup, "_hideIfAlreadyOwned");
    }
    Look(R.goldenArmour, kSons, "Sons.Gameplay", "GoldenArmourPickup");
    Look(R.printer, kSons, "", "Resin3dPrinter");
    if (R.printer) R.prName = un::F(R.printer, "_printerName");
    Look(R.poolLink, kPools, "PathologicalGames", "PoolLink");
    Look(R.spawnPool, kPools, "PathologicalGames", "SpawnPool");
    Look(R.vpManager, kSons, "Sons.Gameplay", "VirtualPickupManager");
    if (R.vpManager) {
        R.vmInstances = un::F(R.vpManager, "_virtualPickupInstances");
        R.vmQueue = un::F(R.vpManager, "_virtualPickupRepoolCallbacks");
    }
    Look(R.virtualPickup, kSons, "Sons.Gameplay", "VirtualPickup");
    if (R.virtualPickup) {
        R.vpItem = un::F(R.virtualPickup, "_itemIdCached");
        R.vpRuntime = un::F(R.virtualPickup, "_runtimeCreated");
        R.vpSpot = un::F(R.virtualPickup, "_transformPosition");
    }
    Look(R.vpData, kSons, "Sons.Gameplay", "VirtualPickupData");
    if (R.vpData) {
        R.vdPos = un::F(R.vpData, "Position");
        R.vdRuntime = un::F(R.vpData, "RuntimeCreated");
    }
    Look(R.dbManager, kItems, "Sons.Items.Core", "ItemDatabaseManager");
    if (R.dbManager) R.dbInstance = un::F(R.dbManager, "_instance");
    if (R.dbInstance && !R.dbInstance.isStatic) R.dbInstance = Fld{};
    Look(R.database, kItems, "Sons.Items.Core", "ItemDatabase");
    if (R.database) R.dbList = un::F(R.database, "_itemDataList");
    Look(R.itemData, kItems, "Sons.Items.Core", "ItemData");
    if (R.itemData) {
        R.idId = un::F(R.itemData, "_id");
        R.idName = un::F(R.itemData, "_name");
        R.idUi = un::F(R.itemData, "_uiData");
        R.idHeld = un::F(R.itemData, "_heldPrefab");
    }
    Look(R.uiData, kItems, "", "ItemUiData");
    if (R.uiData) {
        R.uiTitle = un::F(R.uiData, "_title");
        R.uiGetTitle = un::M(R.uiData, "GetTitleLocalized", 0);
    }
    Look(R.heldBase, kSons, "Sons.Weapon", "HeldControllerBase");
    Look(R.keyCard, kSons, "Sons.Weapon", "KeyCardItemController");
    Look(R.katana, kSons, "Sons.Weapon", "KatanaHeldController");
    Look(R.machete, kSons, "Sons.Weapon", "MacheteWeaponController");
    Look(R.modernAxe, kSons, "Sons.Weapon", "ModernAxeWeaponController");
    Look(R.putter, kSons, "Sons.Weapon", "GolfPutterController");
    Look(R.bow, kSons, "Sons.Weapon", "BowWeaponController");
    R.lpInventory = StaticM(R.localPlayer, "get_Inventory", 0);
    Look(R.inventory, kSons, "TheForest.Items.Inventory", "PlayerInventory");
    R.invOwns = un::M(R.inventory, "Owns", std::vector<std::string>{"System.Int32"});
    Look(R.gpsLocator, kSons, "Sons.Gameplay.GPS", "GPSLocator");
    if (R.gpsLocator) {
        R.glStyle = un::F(R.gpsLocator, "_uiStyle");
        R.glActive = un::F(R.gpsLocator, "_isActive");
        R.glPoi = un::F(R.gpsLocator, "_pointOfInterestName");
        R.glText = un::F(R.gpsLocator, "Text");
        R.glActor = un::F(R.gpsLocator, "_worldActorLocators");
        R.glModule = un::F(R.gpsLocator, "_gpsLocatorItemInstanceModule");
        if (Class* style = il2::Nested(R.gpsLocator, "Style")) K.pinPlayer = (int)il2::EnumValue(style, "PlayerPin", K.pinPlayer);
    }
    Look(R.poiTrigger, kSons, "Sons.Gameplay", "PointOfInterestRevealTrigger");
    if (R.poiTrigger) R.ptData = un::F(R.poiTrigger, "_pointsOfInterest");
    Look(R.playerPoi, kSons, "Sons.PlayerActions", "PlayerPointsOfInterest");
    if (R.playerPoi) R.ppData = un::F(R.playerPoi, "_pointsOfInterest");
    Look(R.poiData, kSons, "Sons.Gameplay", "PointsOfInterestData");
    if (R.poiData) {
        R.poiList = un::F(R.poiData, "_pointsOfInterest");
        R.poiEntry = il2::Nested(R.poiData, "PointOfInterestData");
        if (!R.poiEntry) un::Missing("PointsOfInterestData.PointOfInterestData");
    }
    if (R.poiEntry) {
        R.poiLink = un::F(R.poiEntry, "LinkName");
        R.poiName = un::F(R.poiEntry, "DisplayName");
    }
    Look(R.localized, "Unity.Localization", "UnityEngine.Localization", "LocalizedString");
    R.locEmpty = un::M(R.localized, "get_IsEmpty", 0);
    R.locGet = un::M(R.localized, "GetLocalizedString", 0);
}

void ResolvePicture() {
    Look(R.gps, kSons, "Sons.Gameplay.GPS", "GPSTrackerSystem");
    if (R.gps) {
        R.gpsRoot = un::F(R.gps, "_mapRoot");
        R.gpsSurface = un::F(R.gps, "_surfaceMap");
        R.gpsWorldSize = un::F(R.gps, "_worldSize");
        R.gpsList = StaticM(R.gps, "get_GpsTrackers", 0);
    }
    Look(R.graphic, kUiAsm, "UnityEngine.UI", "Graphic");
    Look(R.rawImage, kUiAsm, "UnityEngine.UI", "RawImage");
    Look(R.image, kUiAsm, "UnityEngine.UI", "Image");
    Look(R.sprite, kCoreAsm, "UnityEngine", "Sprite");
    Look(R.rectTransform, kCoreAsm, "UnityEngine", "RectTransform");
    R.rawUv = un::M(R.rawImage, "get_uvRect", 0);
    R.imgSprite = un::M(R.image, "get_overrideSprite", 0);
    R.spriteRect = un::M(R.sprite, "get_textureRect", 0);
    R.rtRect = un::M(R.rectTransform, "get_rect", 0);
    R.rtCorners = un::M(R.rectTransform, "GetWorldCorners", 1);
    R.trInverse = un::M(un::E.transform, "InverseTransformPoint", std::vector<std::string>{"UnityEngine.Vector3"});
    Look(R.renderTexture, kCoreAsm, "UnityEngine", "RenderTexture");
    Look(R.graphics, kCoreAsm, "UnityEngine", "Graphics");
    Look(R.texture2d, kCoreAsm, "UnityEngine", "Texture2D");
    Look(R.imageConversion, "UnityEngine.ImageConversionModule", "UnityEngine", "ImageConversion");
    R.rtGet = un::M(R.renderTexture, "GetTemporary", std::vector<std::string>{"System.Int32", "System.Int32"});
    R.rtRelease = un::M(R.renderTexture, "ReleaseTemporary", 1);
    R.rtActiveGet = StaticM(R.renderTexture, "get_active", 0);
    R.rtActiveSet = StaticM(R.renderTexture, "set_active", 1);
    R.blit = un::M(R.graphics, "Blit",
                   std::vector<std::string>{"UnityEngine.Texture", "UnityEngine.RenderTexture", "UnityEngine.Vector2", "UnityEngine.Vector2"});
    R.tex2dCtor = un::M(R.texture2d, ".ctor", std::vector<std::string>{"System.Int32", "System.Int32"});
    R.readPixels = un::M(R.texture2d, "ReadPixels", std::vector<std::string>{"UnityEngine.Rect", "System.Int32", "System.Int32"});
    R.encodePng = un::M(R.imageConversion, "EncodeToPNG", std::vector<std::string>{"UnityEngine.Texture2D"});
}

bool Resolve(std::string&) {
    ResolvePlayer();
    ResolvePlaces();
    ResolveItems();
    ResolvePicture();
    canTeleport = R.localPlayer && R.lpTransform && R.lpTeleport && R.terrainHeight && un::E.cachedPtr;
    canGps = R.gps && R.gpsRoot && R.gpsSurface && R.gpsWorldSize && R.graphic && R.rtRect && R.rtCorners && R.trInverse && un::E.vector3 &&
             R.rtGet && R.rtRelease && R.rtActiveGet && R.rtActiveSet && R.blit && R.texture2d && R.tex2dCtor && R.readPixels &&
             R.encodePng && un::E.cachedPtr;
    canRelief = R.terrainHeight != nullptr;
    if (!canTeleport) LOG("map: teleport parts were not found");
    return true;
}

bool Supported(const std::string& id) { return id == "map" && canTeleport; }

void PlayerChanged(const Ctx& c) {
    if (c.player == lastPlayer) return;
    lastPlayer = c.player;
    int id = un::InstanceId(c.player);
    if (id == playerId) return;
    if (playerId != 0) {
        arrival = Arrival{};
        undo = Spot{};
        SetUndo(false);
        memory.clear();
        nextPlaces = 0;
    }
    playerId = id;
}

void Tick(const Ctx& c) {
    if (!model || !canTeleport) return;
    std::vector<Request> todo;
    {
        std::lock_guard<std::mutex> g(qLock);
        todo.swap(requests);
    }
    if (!c.inWorld || !c.player || !c.cheats) {
        if (!todo.empty()) Note(!c.cheats ? "The host has cheats switched off" : "Load a save first");
        if (!c.inWorld) memory.clear();
        Publish();
        return;
    }
    PlayerChanged(c);
    double now = c.now;
    for (const Request& r : todo) {
        if (r.undo) DoUndo(c, now);
        else DoTeleport(c, r, now);
    }
    StepArrival(c, now);
    bool visible = c.s.menuOpen && c.s.mapVisible;
    if (visible) {
        if (now >= nextCarts) {
            nextCarts = now + 3.0;
            RefreshCarts();
        }
        if (now >= nextPlaces) {
            nextPlaces = now + 30.0;
            BuildPlaces(c);
        }
        if (now >= nextMarkers && !pubMarkers) {
            nextMarkers = now + 0.25;
            BuildMarkers(c);
        }
    }
    StepPicture(c, now);
    Publish();
}

bool Action(const std::string&, const Ctx&) { return false; }

void Release(const Ctx&) {
    {
        std::lock_guard<std::mutex> g(qLock);
        requests.clear();
    }
    arrival = Arrival{};
    undo = Spot{};
    DropCarts();
    places.clear();
    memory.clear();
    wants.clear();
    wantsReady = false;
    poiNames.clear();
    poiReady = false;
    nextPlaces = nextCarts = nextMarkers = 0;
    lastPlayer = nullptr;
    playerId = 0;
    insideState = 0;
    if (pic != Pic::Done) {
        pic = Pic::Wait;
        picStart = 0;
        picNext = 0;
        picTries = 0;
        ClearRelief();
    }
    undoState = false;
    pubUndo = true;
    pubPlaces = true;
    pendMarkers.clear();
    pubMarkers = true;
    Publish();
}

void Wire(core::Model& m, std::mutex& lock) {
    model = &m;
    modelLock = &lock;
    if (!canTeleport) return;
    m.teleport = [](float x, float y, float z, bool useZ) {
        Request r;
        r.x = x;
        r.y = y;
        r.z = z;
        r.useZ = useZ;
        std::lock_guard<std::mutex> g(qLock);
        if (requests.size() < 8) requests.push_back(r);
    };
    m.undoTeleport = [] {
        Request r;
        r.undo = true;
        std::lock_guard<std::mutex> g(qLock);
        if (requests.size() < 8) requests.push_back(r);
    };
}

}

const Group& MapGroup() {
    static Group g{"Map", &Resolve, &Supported, &Tick, &Action, &Release, &Wire, nullptr};
    return g;
}

}
