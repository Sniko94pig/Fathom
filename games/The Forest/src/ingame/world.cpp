#include "ingame/groups.h"
#include "ingame/overlay.h"
#include "ui/icons.h"
#include <windows.h>
#include <algorithm>
#include <atomic>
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
#define STB_IMAGE_WRITE_STATIC
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"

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
                             "start_rain", "stop_rain", "no_rain",     "save_game", "map",       "teleport_home"};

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

un::Fn resFindAll("UnityEngine.Resources", "FindObjectsOfTypeAll", {"System.Type"});
un::Fd mdWorldMap("TheForest.Items.World.CaveMapDrawer", "_worldMap");
un::Fd mdMesh("TheForest.Items.World.CaveMapDrawer", "_targetMeshFilter");
un::Fd mdPin("TheForest.Items.World.CaveMapDrawer", "_playerPositionPin");
un::Fd mdXmin("TheForest.Items.World.CaveMapDrawer", "_mapXmin");
un::Fd mdXmax("TheForest.Items.World.CaveMapDrawer", "_mapXmax");
un::Fd mdZmax("TheForest.Items.World.CaveMapDrawer", "_mapZmax");
un::Fn matTex("UnityEngine.Material", "get_mainTexture", 0);
un::Fn matScale("UnityEngine.Material", "get_mainTextureScale", 0);
un::Fn matOffset("UnityEngine.Material", "get_mainTextureOffset", 0);
un::Fn texW("UnityEngine.Texture", "get_width", 0);
un::Fn texH("UnityEngine.Texture", "get_height", 0);
un::Fn mfMesh("UnityEngine.MeshFilter", "get_sharedMesh", 0);
un::Fn meshVerts("UnityEngine.Mesh", "get_vertices", 0);
un::Fn meshUv("UnityEngine.Mesh", "get_uv", 0);
un::Fn compTr("UnityEngine.Component", "get_transform", 0);
un::Fn trParent("UnityEngine.Transform", "get_parent", 0);
un::Fn trPoint("UnityEngine.Transform", "TransformPoint", {"UnityEngine.Vector3"});
un::Fn trInvPoint("UnityEngine.Transform", "InverseTransformPoint", {"UnityEngine.Vector3"});
un::Fn rtGet("UnityEngine.RenderTexture", "GetTemporary", {"System.Int32", "System.Int32"});
un::Fn rtRelease("UnityEngine.RenderTexture", "ReleaseTemporary", 1);
un::Fn rtActive("UnityEngine.RenderTexture", "get_active", 0);
un::Fn rtSetActive("UnityEngine.RenderTexture", "set_active", 1);
un::Fn gfxBlit("UnityEngine.Graphics", "Blit", {"UnityEngine.Texture", "UnityEngine.RenderTexture"});
un::Fn texRead("UnityEngine.Texture2D", "ReadPixels", {"UnityEngine.Rect", "System.Int32", "System.Int32", "System.Boolean"});
un::Fn texPixels("UnityEngine.Texture2D", "GetPixels32", 0);

const float kWest = -1305.252f, kEast = 1443.252f, kSouth = -1708.0f, kNorth = 1470.557f;
const int kPicW = 2048;
const char* const kPicVersion = "2";

struct Vec2 {
    float x = 0, y = 0;
};

struct URect {
    float x, y, w, h;
};

struct PicJob {
    std::vector<uint8_t> src;
    int sw = 0, sh = 0;
    float tl[2], dx[2], dy[2];
    int pw = 0, ph = 0;
    float cal[4] = {0, 0, 0, 0};
    std::wstring folder;
    std::atomic<int> state{0};
};

std::shared_ptr<PicJob> picJob;
int picTries = 0, picW = 0, picH = 0;
float picCal[4] = {0, 0, 0, 0};
double nextPic = 0;
bool picDone = false, picCalib = false, picChecked = false;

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
    Vec3 target{t.x, t.useZ ? t.z : here.y, -t.y};
    if (!un::Finite(target)) return false;
    if (!t.useZ && (target.x < kWest - 100.0f || target.x > kEast + 100.0f || target.z < kSouth - 100.0f || target.z > kNorth + 100.0f)) {
        c.Note("That spot is off the island");
        return false;
    }
    if (std::fabs(target.x) > 2500.0f || std::fabs(target.z) > 2500.0f) return false;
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
    return true;
}

bool FileThere(const std::wstring& path) { return GetFileAttributesW(path.c_str()) != INVALID_FILE_ATTRIBUTES; }

bool ReadVersion(const std::wstring& folder, int& w, int& h, float cal[4]) {
    std::ifstream in(folder + L"\\map.ver");
    std::string v;
    if (!(in >> v >> w >> h >> cal[0] >> cal[1] >> cal[2] >> cal[3])) return false;
    for (int i = 0; i < 4; ++i)
        if (!std::isfinite(cal[i])) return false;
    return v == kPicVersion && w > 64 && h > 64 && std::fabs(cal[2] - cal[0]) > 16.0f && std::fabs(cal[3] - cal[1]) > 16.0f &&
           FileThere(folder + L"\\map.png");
}

void PngSink(void* ctx, void* data, int size) { ((std::string*)ctx)->append((const char*)data, (size_t)size); }

void Sample(const PicJob& j, float u, float v, uint8_t* out) {
    u -= std::floor(u);
    v -= std::floor(v);
    float fx = u * j.sw - 0.5f, fy = v * j.sh - 0.5f;
    int x0 = (int)std::floor(fx), y0 = (int)std::floor(fy);
    float ax = fx - x0, ay = fy - y0;
    auto at = [&](int x, int y) {
        x = (x % j.sw + j.sw) % j.sw;
        y = (y % j.sh + j.sh) % j.sh;
        return &j.src[((size_t)y * j.sw + x) * 4];
    };
    const uint8_t *p00 = at(x0, y0), *p10 = at(x0 + 1, y0), *p01 = at(x0, y0 + 1), *p11 = at(x0 + 1, y0 + 1);
    float c[4];
    for (int k = 0; k < 4; ++k)
        c[k] = (p00[k] * (1 - ax) + p10[k] * ax) * (1 - ay) + (p01[k] * (1 - ax) + p11[k] * ax) * ay;
    float a = c[3] / 255.0f;
    const float paper[3] = {214.0f, 199.0f, 166.0f};
    for (int k = 0; k < 3; ++k) out[k] = (uint8_t)std::clamp(c[k] * a + paper[k] * (1 - a) + 0.5f, 0.0f, 255.0f);
    out[3] = 255;
}

void RunPicJob(std::shared_ptr<PicJob> j) {
    std::vector<uint8_t> px((size_t)j->pw * j->ph * 4);
    double sum = 0, sum2 = 0;
    for (int y = 0; y < j->ph; ++y) {
        float fy = (y + 0.5f) / j->ph;
        for (int x = 0; x < j->pw; ++x) {
            float fx = (x + 0.5f) / j->pw;
            float u = j->tl[0] + j->dx[0] * fx + j->dy[0] * fy;
            float v = j->tl[1] + j->dx[1] * fx + j->dy[1] * fy;
            uint8_t* o = &px[((size_t)y * j->pw + x) * 4];
            Sample(*j, u, v, o);
            double g = (o[0] + o[1] + o[2]) / 3.0;
            sum += g;
            sum2 += g * g;
        }
    }
    double n = (double)j->pw * j->ph;
    double var = sum2 / n - (sum / n) * (sum / n);
    if (var < 20.0) {
        j->state = 3;
        return;
    }
    std::string png;
    if (!stbi_write_png_to_func(&PngSink, &png, j->pw, j->ph, 4, px.data(), j->pw * 4) || png.size() < 1000) {
        j->state = 3;
        return;
    }
    std::wstring path = j->folder + L"\\map.png";
    std::wstring tmp = path + L".part";
    {
        std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
        out.write(png.data(), (std::streamsize)png.size());
        if (!out) {
            j->state = 3;
            return;
        }
    }
    if (!MoveFileExW(tmp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING)) {
        DeleteFileW(tmp.c_str());
        j->state = 3;
        return;
    }
    {
        std::ofstream ver(j->folder + L"\\map.ver", std::ios::trunc);
        ver << kPicVersion << " " << j->pw << " " << j->ph << " " << j->cal[0] << " " << j->cal[1] << " " << j->cal[2] << " " << j->cal[3];
    }
    j->state = 2;
}

struct PicStart {
    std::shared_ptr<PicJob> job;
    HMODULE mod = nullptr;
};

DWORD WINAPI PicThread(void* arg) {
    HMODULE mod = ((PicStart*)arg)->mod;
    {
        std::unique_ptr<PicStart> s((PicStart*)arg);
        try {
            RunPicJob(s->job);
        } catch (...) {
            s->job->state = 3;
        }
    }
    if (mod) FreeLibraryAndExitThread(mod, 0);
    return 0;
}

bool LaunchPicJob(const std::shared_ptr<PicJob>& job) {
    PicStart* s = new PicStart{job, nullptr};
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS, (LPCWSTR)&PicThread, &s->mod);
    HANDLE t = CreateThread(nullptr, 0, &PicThread, s, 0, nullptr);
    if (!t) {
        if (s->mod) FreeLibrary(s->mod);
        delete s;
        return false;
    }
    CloseHandle(t);
    return true;
}

bool FitUv(const std::vector<Vec3>& verts, const std::vector<Vec2>& uvs, int ax, int bx, float cu[3], float cv[3]) {
    double m[3][3] = {}, ru[3] = {}, rv[3] = {};
    auto comp = [](const Vec3& p, int i) { return i == 0 ? p.x : i == 1 ? p.y : p.z; };
    size_t n = std::min(verts.size(), uvs.size());
    for (size_t i = 0; i < n; ++i) {
        double r[3] = {comp(verts[i], ax), comp(verts[i], bx), 1.0};
        for (int a = 0; a < 3; ++a) {
            for (int b = 0; b < 3; ++b) m[a][b] += r[a] * r[b];
            ru[a] += r[a] * uvs[i].x;
            rv[a] += r[a] * uvs[i].y;
        }
    }
    double det = m[0][0] * (m[1][1] * m[2][2] - m[1][2] * m[2][1]) - m[0][1] * (m[1][0] * m[2][2] - m[1][2] * m[2][0]) +
                 m[0][2] * (m[1][0] * m[2][1] - m[1][1] * m[2][0]);
    if (std::fabs(det) < 1e-9) return false;
    auto solve = [&](const double rhs[3], float out[3]) {
        for (int k = 0; k < 3; ++k) {
            double t[3][3];
            std::memcpy(t, m, sizeof(t));
            for (int a = 0; a < 3; ++a) t[a][k] = rhs[a];
            double d = t[0][0] * (t[1][1] * t[2][2] - t[1][2] * t[2][1]) - t[0][1] * (t[1][0] * t[2][2] - t[1][2] * t[2][0]) +
                       t[0][2] * (t[1][0] * t[2][1] - t[1][1] * t[2][0]);
            out[k] = (float)(d / det);
        }
    };
    solve(ru, cu);
    solve(rv, cv);
    double err = 0;
    for (size_t i = 0; i < n; ++i) {
        float a = comp(verts[i], ax), b = comp(verts[i], bx);
        err = std::max(err, (double)std::fabs(cu[0] * a + cu[1] * b + cu[2] - uvs[i].x));
        err = std::max(err, (double)std::fabs(cv[0] * a + cv[1] * b + cv[2] - uvs[i].y));
    }
    return err < 0.02 && std::isfinite(cu[0]) && std::isfinite(cv[0]);
}

template <class T>
std::vector<T> ReadArray(Object* arr) {
    std::vector<T> out;
    size_t n = mono::Length(arr);
    if (!arr || n == 0 || n > 200000) return out;
    const T* d = (const T*)mono::Data(arr, (int)sizeof(T));
    if (d) out.assign(d, d + n);
    return out;
}

bool StartPicture() {
    const std::wstring& folder = tf::Folder();
    if (folder.empty()) return false;
    un::Class* dc = un::Cls("TheForest.Items.World.CaveMapDrawer");
    Object* type = dc ? un::TypeOf(dc) : nullptr;
    Object* arr = type && resFindAll.ok() ? resFindAll.Call(nullptr, {type}) : nullptr;
    Object* drawer = nullptr;
    for (Object* o : un::ArrayItems(arr))
        if (un::Alive(o) && un::Alive(mdWorldMap.Ref(o)) && un::Alive(mdMesh.Ref(o)) && un::Alive(mdPin.Ref(o))) {
            drawer = o;
            break;
        }
    if (!drawer) return false;
    Object* mat = mdWorldMap.Ref(drawer);
    Object* tex = matTex.Call(mat);
    if (!un::Alive(tex)) return false;
    Vec2 tScale = matScale.Val<Vec2>(mat, {}, Vec2{1, 1});
    Vec2 tOffset = matOffset.Val<Vec2>(mat, {}, Vec2{0, 0});
    Object* mf = mdMesh.Ref(drawer);
    Object* mesh = mfMesh.Call(mf);
    Object* mfTr = compTr.Call(mf);
    Object* pinTr = mdPin.Ref(drawer);
    Object* pinParent = un::Alive(pinTr) ? trParent.Call(pinTr) : nullptr;
    if (!un::Alive(mesh) || !un::Alive(mfTr) || !un::Alive(pinParent)) return false;
    std::vector<Vec3> verts = ReadArray<Vec3>(meshVerts.Call(mesh));
    std::vector<Vec2> uvs = ReadArray<Vec2>(meshUv.Call(mesh));
    if (verts.size() < 3 || uvs.size() != verts.size()) return false;
    Vec3 lo = verts[0], hi = verts[0];
    for (const Vec3& v : verts) {
        lo = {std::min(lo.x, v.x), std::min(lo.y, v.y), std::min(lo.z, v.z)};
        hi = {std::max(hi.x, v.x), std::max(hi.y, v.y), std::max(hi.z, v.z)};
    }
    float ext[3] = {hi.x - lo.x, hi.y - lo.y, hi.z - lo.z};
    int flat = ext[0] <= ext[1] && ext[0] <= ext[2] ? 0 : ext[1] <= ext[2] ? 1 : 2;
    int ax = flat == 0 ? 1 : 0, bx = flat == 2 ? 1 : 2;
    float cu[3], cv[3];
    if (!FitUv(verts, uvs, ax, bx, cu, cv)) {
        LOG("map picture: the paper map has an unexpected shape");
        return false;
    }
    float xa = mdXmin.Get<float>(drawer, 0), xb = mdXmax.Get<float>(drawer, 0), zb = mdZmax.Get<float>(drawer, 0);
    if (!(std::fabs(xa - xb) > 500.0f)) {
        xa = kEast;
        xb = kWest;
    }
    if (!(zb > 500.0f)) zb = kNorth;
    const float za = kSouth;
    auto uvAt = [&](float x, float z, float out[2]) {
        float tx = std::fabs(x - xa) / std::fabs(xa - xb), tz = std::fabs(z - za) / std::fabs(za - zb);
        Vec3 local{0.5f - tx, -0.5f + tz, 0.0f};
        Vec3 world = trPoint.Val<Vec3>(pinParent, {&local}, Vec3{});
        Vec3 ml = trInvPoint.Val<Vec3>(mfTr, {&world}, Vec3{});
        auto comp = [&](int i) { return i == 0 ? ml.x : i == 1 ? ml.y : ml.z; };
        float a = comp(ax), b = comp(bx);
        float u = cu[0] * a + cu[1] * b + cu[2], v = cv[0] * a + cv[1] * b + cv[2];
        out[0] = u * tScale.x + tOffset.x;
        out[1] = v * tScale.y + tOffset.y;
    };
    float tl[2], tr[2], bl[2];
    uvAt(kWest, kNorth, tl);
    uvAt(kEast, kNorth, tr);
    uvAt(kWest, kSouth, bl);
    for (float f : {tl[0], tl[1], tr[0], tr[1], bl[0], bl[1]})
        if (!std::isfinite(f) || std::fabs(f) > 8.0f) return false;
    if (std::hypot(tr[0] - tl[0], tr[1] - tl[1]) < 0.05f || std::hypot(bl[0] - tl[0], bl[1] - tl[1]) < 0.05f) return false;
    float uvLo[2] = {1e9f, 1e9f}, uvHi[2] = {-1e9f, -1e9f};
    for (const Vec2& q : uvs) {
        uvLo[0] = std::min(uvLo[0], q.x);
        uvLo[1] = std::min(uvLo[1], q.y);
        uvHi[0] = std::max(uvHi[0], q.x);
        uvHi[1] = std::max(uvHi[1], q.y);
    }
    float br[2] = {tr[0] + bl[0] - tl[0], tr[1] + bl[1] - tl[1]};
    LOG("map picture: world corners on the paper map %.3f,%.3f %.3f,%.3f %.3f,%.3f, mesh uv %.3f..%.3f x %.3f..%.3f, tiling %.3f,%.3f offset %.3f,%.3f",
        tl[0], tl[1], tr[0], tr[1], bl[0], bl[1], uvLo[0], uvHi[0], uvLo[1], uvHi[1], tScale.x, tScale.y, tOffset.x, tOffset.y);
    bool straight = std::fabs(tr[1] - tl[1]) < 0.01f * std::fabs(tr[0] - tl[0]) + 1e-4f &&
                    std::fabs(bl[0] - tl[0]) < 0.01f * std::fabs(bl[1] - tl[1]) + 1e-4f;
    bool inside = true;
    for (float f : {tl[0], tl[1], br[0], br[1]})
        if (f < -0.02f || f > 1.02f) inside = false;
    bool upright = br[0] - tl[0] > 0.05f && tl[1] - br[1] > 0.05f;
    bool whole = straight && inside && upright;
    int tw = texW.ValV<int>(tex, {}, 0), th = texH.ValV<int>(tex, {}, 0);
    if (tw < 64 || th < 64) return false;
    float k = std::min(1.0f, 2048.0f / (float)std::max(tw, th));
    int rw = std::max(64, (int)(tw * k)), rh = std::max(64, (int)(th * k));
    Object* rt = rtGet.Call(nullptr, {&rw, &rh});
    if (!un::Alive(rt)) return false;
    Object* prev = rtActive.Call(nullptr);
    bool blitted = false;
    gfxBlit.Call(nullptr, {tex, rt}, &blitted);
    rtSetActive.Call(nullptr, {rt});
    un::Class* t2c = un::Cls("UnityEngine.Texture2D");
    mono::Method* ctor = t2c ? mono::FindMethod(t2c, ".ctor", std::vector<std::string>{"System.Int32", "System.Int32"}) : nullptr;
    Object* t2 = t2c && ctor ? mono::New(t2c) : nullptr;
    bool made = false;
    if (t2) {
        void* args[2] = {&rw, &rh};
        mono::Invoke(ctor, t2, args, &made);
    }
    std::vector<uint8_t> src;
    if (blitted && made) {
        URect r{0, 0, (float)rw, (float)rh};
        int zero = 0;
        uint8_t mips = 0;
        bool read = false;
        texRead.Call(t2, {&r, &zero, &zero, &mips}, &read);
        Object* pix = read ? texPixels.Call(t2) : nullptr;
        size_t n = mono::Length(pix);
        if (n == (size_t)rw * rh) {
            const uint8_t* d = (const uint8_t*)mono::Data(pix, 4);
            if (d) src.assign(d, d + n * 4);
        }
    }
    rtSetActive.Call(nullptr, {un::Alive(prev) ? prev : nullptr});
    rtRelease.Call(nullptr, {rt});
    if (t2) un::Destroy(t2);
    if (src.empty()) return false;
    auto job = std::make_shared<PicJob>();
    job->src = std::move(src);
    job->sw = rw;
    job->sh = rh;
    for (int i = 0; i < 2; ++i) {
        job->tl[i] = tl[i];
        job->dx[i] = tr[i] - tl[i];
        job->dy[i] = bl[i] - tl[i];
    }
    job->pw = kPicW;
    job->ph = (int)std::lround(kPicW * (kNorth - kSouth) / (kEast - kWest));
    job->cal[0] = 0;
    job->cal[1] = 0;
    job->cal[2] = (float)job->pw;
    job->cal[3] = (float)job->ph;
    int wholeH = whole ? (int)std::lround(rw * (br[0] - tl[0]) / (tl[1] - br[1]) * (kNorth - kSouth) / (kEast - kWest)) : 0;
    if (wholeH < 256 || wholeH > 4096) whole = false;
    if (whole) {
        job->tl[0] = 0;
        job->tl[1] = 1;
        job->dx[0] = 1;
        job->dx[1] = 0;
        job->dy[0] = 0;
        job->dy[1] = -1;
        job->pw = rw;
        job->ph = wholeH;
        rh = wholeH;
        job->cal[0] = tl[0] * rw;
        job->cal[1] = (1.0f - tl[1]) * rh;
        job->cal[2] = br[0] * rw;
        job->cal[3] = (1.0f - br[1]) * rh;
    }
    LOG("map picture: %s", whole ? "the whole paper map, pins placed like the game's own pin" : "only the world part of the paper map");
    job->folder = folder;
    job->state = 1;
    if (!LaunchPicJob(job)) return false;
    picJob = job;
    return true;
}

void SetPicture(int w, int h, const float cal[4]) {
    picW = w;
    picH = h;
    for (int i = 0; i < 4; ++i) picCal[i] = cal[i];
    picCalib = true;
}

void StepPicture(const Ctx& c) {
    if (picDone) return;
    if (!picChecked) {
        picChecked = true;
        int w = 0, h = 0;
        float cal[4] = {0, 0, 0, 0};
        if (!tf::Folder().empty() && ReadVersion(tf::Folder(), w, h, cal)) {
            SetPicture(w, h, cal);
            picDone = true;
            return;
        }
    }
    if (picJob) {
        int st = picJob->state.load();
        if (st == 1) return;
        if (st == 2) {
            SetPicture(picJob->pw, picJob->ph, picJob->cal);
            overlay::ReloadMap();
            LOG("map picture saved from the game's map (%dx%d)", picJob->pw, picJob->ph);
            picDone = true;
        } else {
            LOG("map picture could not be made");
            nextPic = c.now + 10.0;
        }
        picJob.reset();
        return;
    }
    if (!c.ready() || c.w->dead || c.now < nextPic) return;
    if (picTries >= 6) {
        picDone = true;
        LOG("map picture: the game's map was not found");
        return;
    }
    ++picTries;
    nextPic = c.now + 5.0;
    StartPicture();
}

std::string HomeName(Object* trigger) {
    Object* tr = compTr.Call(trigger);
    std::string best;
    for (int i = 0; i < 8 && un::Alive(tr); ++i) {
        std::string n = un::Name(tr);
        if (n.find("(Clone)") != std::string::npos || n.find("Built") != std::string::npos) best = n;
        tr = trParent.Call(tr);
    }
    if (best.empty()) best = "Shelter";
    std::string low;
    for (char ch : best) low += (char)std::tolower((unsigned char)ch);
    auto has = [&](const char* w) { return low.find(w) != std::string::npos; };
    if (has("chatel")) return "Tree house platform";
    if (has("treehouse") || has("tree_house")) return "Tree house";
    if (has("cabinmed") || has("cabin_med") || has("medcabin")) return "Small log cabin";
    if (has("cabin")) return "Log cabin";
    if (has("houseboat")) return "Houseboat";
    if (has("leaf")) return "Leaf shelter";
    if (has("temp")) return "Temporary shelter";
    if (has("yacht")) return "Yacht";
    if (has("bed")) return "Bed";
    if (has("shelter")) return "Shelter";
    return "Home";
}

void ReadHomes() {
    un::Class* sc = un::Cls("ShelterTrigger");
    std::vector<Home> found;
    if (sc)
        for (Object* t : un::FindAll(sc)) {
            if (found.size() >= 200) break;
            Vec3 p = un::Position(t);
            if (!un::Finite(p)) continue;
            found.push_back({HomeName(t), p});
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
        if (picJob)
            for (int i = 0; i < 800 && picJob->state.load() == 1; ++i) Sleep(10);
        return;
    }
    DaySpeed(c);
    EngineSpeedTick(c);
    StepPicture(c);
    if (!c.ready()) {
        if (!homes.empty()) {
            homes.clear();
            homesDirty = true;
        }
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
    ReleaseDay();
    ReleaseEngine();
    if (c.stopping && picJob)
        for (int i = 0; i < 800 && picJob->state.load() == 1; ++i) Sleep(10);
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
    core::ListPage hp;
    hp.page = kHomePage;
    hp.action = "Go";
    hp.icon = ICON_HOUSE;
    hp.rowIcon = ICON_HOUSE;
    hp.empty = "No homes yet. Build a shelter, cabin or tree house you can sleep in";
    hp.maxAmount = 1;
    hp.categories = {"Homes"};
    hp.run = [](const core::Item& it, int) {
        int i = it.id.size() > 1 ? std::atoi(it.id.c_str() + 1) : -1;
        std::lock_guard<std::mutex> g(qLock);
        if (homeQueue.size() < 4) homeQueue.push_back(i);
    };
    m.lists.push_back(std::move(hp));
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
    if (picCalib) {
        picCalib = false;
        m.calibPoints = 2;
        m.calibU[0] = picCal[0];
        m.calibV[0] = picCal[1];
        m.calibU[1] = picCal[2];
        m.calibV[1] = picCal[3];
        m.calibX[0] = kWest;
        m.calibY[0] = -kNorth;
        m.calibX[1] = kEast;
        m.calibY[1] = -kSouth;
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
