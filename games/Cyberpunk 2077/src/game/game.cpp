#include "game/game.h"
#include "game/hooks.h"
#include "game/internal.h"
#include "ingame/log.h"
#include "ingame/overlay.h"
#include "game/tweak.h"
#include <windows.h>
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstring>
#include <unordered_map>

namespace cp {

State st;

namespace {

core::Model* model = nullptr;
std::mutex* modelLock = nullptr;
std::wstring folder;
std::function<std::string()> backupFn;
bool backedUp = false;

struct FeatureState {
    bool on = false;
    float value = 0.0f;
};

struct Submit {
    std::string id;
    std::string text;
};

std::unordered_map<std::string, FeatureState> snap;
std::mutex reqLock;
std::vector<std::string> pressedQueue, pressedNow;
std::vector<Submit> submitQueue, submitNow;
std::vector<std::function<void()>> postQueue, postNow;
std::mutex noteLock;
std::vector<std::string> notes;
std::mutex resultLock;
std::vector<std::pair<std::string, std::string>> results;
std::unordered_map<std::string, bool> implemented;

std::atomic<bool> stopping{false}, stopped{false}, ticking{false}, initDone{false}, attached{false};
std::atomic<bool> menuOpen{false}, menuFocused{false}, mapVisible{false};
std::atomic<bool> leave{false};
std::mutex leaveLock;
std::string leaveWhy;
std::vector<ULONGLONG> faults;
std::atomic<uint64_t> lastTick{0};

Fn fPlayerMain{"cpPlayerSystem", "GetLocalPlayerControlledGameObject", 0};
Fn fEntityId{"entEntity", "GetEntityID", 0};
Fn fWorldPos{"entEntity", "GetWorldPosition", 0};
Fn fWorldYaw{"entEntity", "GetWorldYaw", 0};
Fn fTeleport{"gameTeleportationFacility", "Teleport", 3};

void RequestLeave(const std::string& why) {
    {
        std::lock_guard<std::mutex> g(leaveLock);
        if (leaveWhy.empty()) leaveWhy = why;
    }
    leave = true;
}

red::Value& lastPlayer = *new red::Value;

void* PlayerFromGame() {
    if (!st.game.instance) return nullptr;
    void* ps = GameSystem("GetPlayerSystem");
    if (!ps) return nullptr;
    red::Value p;
    if (!red::Call(fPlayerMain.Get(), ps, {}, &p)) return nullptr;
    void* obj = p.Object();
    if (!obj || !p.Alive()) return nullptr;
    st.playerRef = std::move(p);
    return obj;
}

void Refresh() {
    st.game = red::Game();
    st.player = nullptr;
    st.playerRef.Reset();
    st.inGame = false;
    st.alive = false;
    st.newPlayer = false;
    st.flags = Flags{};
    void* obj = PlayerFromGame();
    if (!obj) {
        st.session = 0;
        lastPlayer.Reset();
        return;
    }
    st.player = obj;
    st.inGame = true;
    uint64_t hash = EntityHash(obj);
    void* rc = red::Readable((uint8_t*)obj + 0x10, 8) ? *(void**)((uint8_t*)obj + 0x10) : nullptr;
    uint64_t session = (uint64_t)(uintptr_t)st.game.instance ^ ((uint64_t)(uintptr_t)obj * 31) ^ ((uint64_t)(uintptr_t)rc * 131) ^ hash;
    if (session == 0) session = 1;
    if (session != st.session || !lastPlayer.Alive() || lastPlayer.Object() != obj) {
        st.session = session;
        st.playerHash = hash;
        st.newPlayer = true;
        lastPlayer = red::Weak(obj);
        LOG("player found: %s at %p (entity %016llx)", red::ClassName(red::ClassOf(obj)).c_str(), obj, (unsigned long long)hash);
    }
    st.flags = ReadFlags(obj);
    red::Value dead;
    bool isDead = false;
    if (red::Call(red::MethodOf(obj, "IsDead", 0), obj, {}, &dead)) isDead = dead.Get<bool>();
    st.alive = !isDead && !st.flags.dead;
    GetPos(obj, st.pos);
}

void Snapshot() {
    {
        std::lock_guard<std::mutex> g(*modelLock);
        for (const core::Feature& f : model->features) snap[f.id] = {f.on, f.value};
    }
    st.menuOpen = menuOpen;
    st.menuFocused = menuFocused;
    st.mapVisible = mapVisible;
    std::lock_guard<std::mutex> g(reqLock);
    pressedNow.swap(pressedQueue);
    pressedQueue.clear();
    submitNow.swap(submitQueue);
    submitQueue.clear();
    for (auto& fn : postQueue) postNow.push_back(std::move(fn));
    postQueue.clear();
}

template <typename F>
void SafeOff(const char* name, F fn) {
    try {
        fn();
    } catch (...) {
        LOG("error while switching off %s", name);
    }
}

void OffAll() {
    SafeOff("map", MapOff);
    SafeOff("world", WorldOff);
    SafeOff("aim", AimOff);
    SafeOff("weapons", WeaponsOff);
    SafeOff("movement", MovementOff);
    SafeOff("progression", ProgressionOff);
    SafeOff("player", PlayerOff);
    SafeOff("game data", [] { tdb::RestoreAll(); });
}

void InitModules() {
    PlayerInit();
    MovementInit();
    WeaponsInit();
    AimInit();
    ProgressionInit();
    WorldInit();
    MapInit(*model);
    std::lock_guard<std::mutex> g(*modelLock);
    for (core::Feature& f : model->features) {
        if (!f.counts) {
            f.available = true;
            continue;
        }
        if (!implemented.count(f.id) && f.missing == "Checking the game...") f.missing = "Not found in this version of the game";
    }
}

void CheckHelpers() {
    struct Helper {
        const char* cls;
        const char* name;
        int params;
    };
    const Helper list[] = {{"RPGManager", "CreateStatModifier", 3},      {"RPGManager", "GetItemType", 1},
                           {"gameweaponObject", "GetMagazineAmmoCount", 1}, {"gameweaponObject", "GetMagazineCapacity", 1},
                           {"ConsumablesChargesHelper", "HotkeyRefresh", 1}, {"ScriptedPuppet", "IsPlayerCompanion", 1},
                           {"ScriptedPuppet", "IsDefeated", 1},             {"AIActionHelper", "GetTargetSlotPosition", 3},
                           {"PlayerDevelopmentSystem", "GetData", 1}};
    int found = 0, total = 0;
    for (const Helper& h : list) {
        ++total;
        if (M(h.cls, h.name, h.params)) ++found;
    }
    for (const char* name : {"GetAmmoType", "IsDiscardable"}) {
        ++total;
        if (MO("gameweaponObject", name, {"WeaponObject"})) ++found;
    }
    LOG("game helpers: %d of %d found", found, total);
}

void TickBody() {
    double now = Now();
    st.dt = st.time > 0 ? (float)std::clamp(now - st.time, 0.0, 0.1) : 0.0f;
    st.time = now;
    ++st.tick;
    if (!initDone) {
        InitModules();
        initDone = true;
        LOG("modules ready");
        CheckHelpers();
    }
    Refresh();
    red::ContextScope callers(GameSystem("GetPlayerSystem"));
    Snapshot();
    if (stopping) {
        OffAll();
        st.playerRef.Reset();
        lastPlayer.Reset();
        TickCacheClear();
        stopped = true;
        return;
    }
    for (auto& fn : postNow)
        if (fn) fn();
    postNow.clear();
    PlayerTick();
    MovementTick();
    WeaponsTick();
    AimTick();
    ProgressionTick();
    WorldTick();
    MapTick();
    pressedNow.clear();
    submitNow.clear();
    st.playerRef.Reset();
    TickCacheClear();
}

void Fault() {
    ULONGLONG now = GetTickCount64();
    faults.push_back(now);
    faults.erase(std::remove_if(faults.begin(), faults.end(), [now](ULONGLONG t) { return now - t > 10000; }), faults.end());
    if (faults.size() < 3) return;
    LOG("repeated errors in the game update, switching everything off");
    try {
        red::ContextScope callers(GameSystem("GetPlayerSystem"));
        OffAll();
    } catch (...) {
        LOG("error while switching off");
    }
    lastPlayer.Reset();
    RequestLeave("Fathom switched everything off and unloads after repeated errors");
    stopped = true;
}

void Tick() {
    ticking = true;
    lastTick = GetTickCount64();
    if (stopped) return;
    if (stopping && !initDone) {
        stopped = true;
        return;
    }
    try {
        TickBody();
    } catch (const std::exception& e) {
        static int reported = 0;
        if (reported++ < 5) LOG("error in game update: %s", e.what());
        Fault();
    } catch (...) {
        static int reported = 0;
        if (reported++ < 5) LOG("unknown error in game update");
        Fault();
    }
}

std::string FileVersion(const wchar_t* path, bool product) {
    DWORD h = 0;
    DWORD n = GetFileVersionInfoSizeW(path, &h);
    if (!n) return {};
    std::vector<uint8_t> buf(n);
    if (!GetFileVersionInfoW(path, 0, n, buf.data())) return {};
    struct Lang {
        WORD lang, cp;
    }* langs = nullptr;
    UINT len = 0;
    if (!VerQueryValueW(buf.data(), L"\\VarFileInfo\\Translation", (void**)&langs, &len) || len < sizeof(Lang)) return {};
    wchar_t key[128];
    swprintf_s(key, L"\\StringFileInfo\\%04x%04x\\%s", langs[0].lang, langs[0].cp, product ? L"ProductVersion" : L"FileVersion");
    wchar_t* val = nullptr;
    if (!VerQueryValueW(buf.data(), key, (void**)&val, &len) || !val) return {};
    char out[256] = {};
    WideCharToMultiByte(CP_UTF8, 0, val, -1, out, (int)sizeof(out) - 1, nullptr, nullptr);
    return out;
}

std::wstring ExePath() {
    wchar_t path[MAX_PATH * 2] = {};
    GetModuleFileNameW(nullptr, path, MAX_PATH * 2);
    return path;
}

}

void* Fn::Get() {
    if (!tried) {
        ptr = red::Method(cls, name, params);
        tried = ptr || red::GlobalsReady();
        if (!ptr && tried) LOG("game function %s.%s (%d) not found, %s", cls, name, params, red::Candidates(name).c_str());
    }
    return ptr;
}

void* Glob::Get() {
    if (!tried) {
        ptr = red::Global(name, params);
        tried = ptr || red::GlobalsReady();
        if (!ptr && tried) LOG("game function %s (%d) not found", name, params);
    }
    return ptr;
}

bool On(const char* id) {
    auto it = snap.find(id);
    return it != snap.end() && it->second.on;
}

float Value(const char* id) {
    auto it = snap.find(id);
    return it != snap.end() ? it->second.value : 0.0f;
}

bool Pressed(const char* id) {
    auto it = std::find(pressedNow.begin(), pressedNow.end(), id);
    if (it == pressedNow.end()) return false;
    pressedNow.erase(it);
    return true;
}

bool Submitted(const char* id, std::string& text) {
    auto it = std::find_if(submitNow.begin(), submitNow.end(), [id](const Submit& s) { return s.id == id; });
    if (it == submitNow.end()) return false;
    text = it->text;
    submitNow.erase(it);
    return true;
}

void Ready(const char* id, bool ok, const char* missing) {
    std::lock_guard<std::mutex> g(*modelLock);
    implemented[id] = ok;
    core::Feature* f = model->find(id);
    if (!f) return;
    f->available = ok;
    if (!ok) f->missing = missing ? missing : "Not found in this version of the game";
    if (f->kind == core::Kind::Action && f->page.empty()) {
        f->apply = [](core::Feature& x) {
            std::lock_guard<std::mutex> q(reqLock);
            pressedQueue.push_back(x.id);
        };
    } else if (f->kind == core::Kind::Input) {
        f->apply = [](core::Feature& x) {
            std::lock_guard<std::mutex> q(reqLock);
            submitQueue.push_back({x.id, x.inputs.empty() ? std::string() : x.inputs[0]});
            x.result = "Working on it...";
        };
    }
    if (!ok) LOG("feature %s unavailable: %s", id, f->missing.c_str());
}

void Note(const std::string& text) {
    std::lock_guard<std::mutex> g(noteLock);
    notes.push_back(text);
}

void Result(const char* id, const std::string& text) {
    std::lock_guard<std::mutex> g(*modelLock);
    core::Feature* f = model->find(id);
    if (f) f->result = text;
}

void TurnOff(const char* id, const std::string& why) {
    {
        std::lock_guard<std::mutex> g(*modelLock);
        core::Feature* f = model->find(id);
        if (!f || !f->on) return;
        f->on = false;
    }
    snap[id].on = false;
    if (!why.empty()) Note(why);
}

void WithModel(const std::function<void(core::Model&)>& fn) {
    std::lock_guard<std::mutex> g(*modelLock);
    fn(*model);
}

core::Model* LockedModel() { return model; }

bool KeyDown(int vk) {
    if (menuOpen && menuFocused) return false;
    if (!overlay::GameActive()) return false;
    return (GetAsyncKeyState(vk) & 0x8000) != 0;
}

bool BackupOnce() {
    if (backedUp) return true;
    if (!backupFn) return false;
    std::string path = backupFn();
    if (path.empty()) return false;
    backedUp = true;
    Note("Your saves were backed up first");
    return true;
}

std::wstring Folder() { return folder; }

double Now() {
    using namespace std::chrono;
    return duration<double>(steady_clock::now().time_since_epoch()).count();
}

void Post(std::function<void()> fn) {
    std::lock_guard<std::mutex> g(reqLock);
    if (postQueue.size() < 256) postQueue.push_back(std::move(fn));
}

void* Sys(const char* cls) { return red::System(cls); }

bool PlayerIs(void* object) { return object && object == st.player; }

uint64_t EntityHash(void* entity) {
    if (!entity) return 0;
    red::Value id;
    if (!red::Call(fEntityId.Get(), entity, {}, &id)) return 0;
    return id.Get<uint64_t>();
}

bool GetPos(void* entity, V3& out) {
    if (!entity) return false;
    red::Value v;
    if (!red::Call(fWorldPos.Get(), entity, {}, &v)) return false;
    red::Vec4 p = v.Get<red::Vec4>();
    out = {p.x, p.y, p.z};
    return true;
}

bool GetYaw(void* entity, float& out) {
    if (!entity) return false;
    red::Value v;
    if (!red::Call(fWorldYaw.Get(), entity, {}, &v)) return false;
    out = v.Get<float>();
    return true;
}

bool Teleport(void* entity, const V3& pos, float yaw) {
    void* tf = GameSystem("GetTeleportationFacility");
    if (!tf || !entity) return false;
    red::Value ref = red::Wrap(entity, red::ParamType(fTeleport.Get(), 0));
    red::Vec4 p{pos.x, pos.y, pos.z, 1.0f};
    red::Euler r{0, 0, yaw};
    return ref.valid() && red::Call(fTeleport.Get(), tf, {red::A(ref), red::A(p), red::A(r)});
}

}

namespace game {

using namespace cp;

std::string GameVersion() {
    std::wstring exe = ExePath();
    std::string product = FileVersion(exe.c_str(), true), file = FileVersion(exe.c_str(), false);
    return "version " + (product.empty() ? std::string("unknown") : product) + " (exe " + (file.empty() ? "?" : file) + ")";
}

bool RightGame(std::string& why) {
    std::wstring exe = ExePath();
    std::wstring name = exe.substr(exe.find_last_of(L"\\/") + 1);
    std::transform(name.begin(), name.end(), name.begin(), ::towlower);
    if (name != L"cyberpunk2077.exe") {
        why = "this is not Cyberpunk2077.exe";
        return false;
    }
    return true;
}

bool KnownBuild(std::string& why) {
    std::wstring exe = ExePath();
    std::string product = FileVersion(exe.c_str(), true);
    if (product.rfind("2.5", 0) != 0) {
        why = "game version " + (product.empty() ? std::string("unknown") : product) + " has not been checked with this menu yet";
        return false;
    }
    std::wstring json = exe.substr(0, exe.find_last_of(L"\\/")) + L"\\cyberpunk2077_addresses.json";
    if (GetFileAttributesW(json.c_str()) == INVALID_FILE_ATTRIBUTES) {
        why = "the game's address file cyberpunk2077_addresses.json is missing";
        return false;
    }
    return red::BuildMatches(why);
}

void Wire(core::Model& m, std::mutex& lock) {
    model = &m;
    modelLock = &lock;
    for (core::Feature& f : m.features) {
        f.available = false;
        f.missing = "Checking the game...";
    }
}

void SetFolder(const std::wstring& f) { folder = f; }

void SetBackup(std::function<std::string()> fn) { backupFn = std::move(fn); }

bool Attach(void*, std::string& why) {
    ULONGLONG start = GetTickCount64();
    while (!red::Start(why)) {
        if (GetTickCount64() - start > 120000) return false;
        Sleep(500);
    }
    if (!hooks::InstallTick(red::TickTarget(), [] { Tick(); })) {
        why = "the game update could not be hooked";
        return false;
    }
    attached = true;
    return true;
}

bool Shutdown() {
    stopping = true;
    if (!attached) return true;
    ULONGLONG start = GetTickCount64();
    while (!stopped) {
        Sleep(20);
        ULONGLONG waited = GetTickCount64() - start;
        if (!ticking && waited > 3000) return true;
        if (waited > 60000) {
            LOG("the game did not run an update in 60 seconds");
            return false;
        }
    }
    return true;
}

bool Detach() {
    ULONGLONG start = GetTickCount64();
    while (MapBusy() && GetTickCount64() - start < 5000) Sleep(50);
    hooks::DisableAll();
    for (int i = 0; i < 300 && !hooks::Idle(); ++i) Sleep(10);
    Sleep(200);
    if (!hooks::Idle()) {
        LOG("a game hook is still running, the menu file stays loaded");
        return false;
    }
    if (MapBusy()) {
        LOG("the map is still being drawn, the menu file stays loaded");
        return false;
    }
    attached = false;
    return true;
}

bool Ticking() { return ticking.load(); }

bool WantsUnload(std::string& why) {
    if (!leave) return false;
    std::lock_guard<std::mutex> g(leaveLock);
    why = leaveWhy;
    return true;
}

std::vector<std::string> TakeNotes() {
    std::lock_guard<std::mutex> g(noteLock);
    std::vector<std::string> out;
    out.swap(notes);
    return out;
}

void SetMenuState(bool open, bool focused, bool map) {
    menuOpen = open;
    menuFocused = focused;
    mapVisible = map;
}

void DrawWorld() { AimDraw(); }

void AfterMenu() { MapAfterMenu(); }

void MapTextureReady(uint64_t tex) { MapTexture(tex); }

void MapDetailReady(uint64_t tex, uint64_t tag) { cp::MapDetailReady(tex, tag); }

}
