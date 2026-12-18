#include "ingame/game.h"
#include "ingame/cheats.h"
#include "ingame/groups.h"
#include "ingame/log.h"
#include "ingame/unity.h"
#include <windows.h>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <chrono>
#include <cstdio>
#include <functional>
#include <future>
#include <unordered_map>

namespace tf {

struct Snap {
    std::unordered_map<std::string, bool> on;
    std::unordered_map<std::string, float> value;
};

const char* const kHostOnly = "Only works as host";
const char* const kHostCheatsOff = "The host has cheats turned off";
const char* const kSoloOnly = "Only works when you play alone";

namespace {

using core::Feature;
using core::Kind;
using core::Session;

struct Group {
    const char* name;
    const char* label;
    bool (*resolve)();
    bool (*supported)(const std::string&);
    bool (*hostOnly)(const std::string&);
    bool (*soloOnly)(const std::string&);
    bool (*gameFlag)(const std::string&);
    void (*tick)(const Ctx&);
    void (*release)(const Ctx&);
    void (*action)(const std::string&, const Ctx&);
};

#define TF_SLOT(ns, n, l) {n, l, ns::Resolve, ns::Supported, ns::HostOnly, ns::SoloOnly, ns::GameFlag, ns::Tick, ns::Release, ns::Action}

const Group kGroups[] = {
    TF_SLOT(tfplayer, "player", "player"),
    TF_SLOT(tfcombat, "combat", "combat"),
    TF_SLOT(tfbuild, "building", "building"),
    TF_SLOT(tfworld, "world", "world"),
    TF_SLOT(tfitems, "items", "item"),
    TF_SLOT(tfmore, "extras", "extra"),
    TF_SLOT(tfnpc, "creatures", "creature"),
    TF_SLOT(tficons, "pictures", "picture"),
};

const int kMaxFaults = 25;
const char* const kNotFound = "Not found in this version of the game";
const char* const kAfterError = "Switched off after an error in the game";

struct Slot {
    const Group* g = nullptr;
    bool ok = false;
    bool dropped = false;
    int faults = 0;
};

struct Row {
    int slot = -1;
    bool hostOnly = false;
    bool soloOnly = false;
    bool flag = false;
};

struct Job {
    std::string id;
};

core::Model* model = nullptr;
std::mutex* modelLock = nullptr;
std::vector<Slot> slots;
std::unordered_map<std::string, Row> rows;
std::unordered_map<std::string, std::string> broke;
std::unordered_map<std::string, float> sliderDefaults;
Snap snap;
World world;

std::mutex qLock;
std::vector<Job> queued;
std::vector<std::string> notes;
std::vector<std::string> offs;
std::unordered_map<std::string, float> inputNumbers;
std::function<std::string()> backupFn;
std::future<std::string> backupJob;
std::vector<std::string> afterBackup;
bool backupDone = false, backupStale = false;

std::atomic<int> stop{0};
std::atomic<int> ticking{0};
std::atomic<bool> subscribed{false};
std::atomic<bool> menuOpen{false}, menuFocused{false};
std::atomic<bool> broken{false};
std::wstring folder;
uintptr_t delegateHandle = 0;
bool inside = false;
int stopAttempts = 0;
int lastFrame = -1;
int faults = 0;
const char* faultWhere = "the game update";
const char* stage = "";
bool wasReady = false;
Session lastSession = Session::Solo;
bool sessionTold = false;
bool lastAllowed = true;
float lastRealtime = -1.0f;
size_t cleanStep = 0;
unsigned int faultCode = 0;
void* faultAddress = nullptr;

bool inputTaken = false, mouseWasLocked = false, chatWas = false;

un::Fn addWillRender("UnityEngine.Canvas", "add_willRenderCanvases", 1);
un::Fn removeWillRender("UnityEngine.Canvas", "remove_willRenderCanvases", 1);
un::Fn delegateForPointer("System.Runtime.InteropServices.Marshal", "GetDelegateForFunctionPointer", {"System.IntPtr", "System.Type"});

un::Fd lpGo("TheForest.Utils.LocalPlayer", "GameObject");
un::Fd lpTr("TheForest.Utils.LocalPlayer", "Transform");
un::Fd lpStats("TheForest.Utils.LocalPlayer", "Stats");
un::Fd lpFp("TheForest.Utils.LocalPlayer", "FpCharacter");
un::Fd lpRb("TheForest.Utils.LocalPlayer", "Rigidbody");
un::Fd lpInv("TheForest.Utils.LocalPlayer", "Inventory");
un::Fd lpCamTr("TheForest.Utils.LocalPlayer", "MainCamTr");
un::Fn lpInCaves("TheForest.Utils.LocalPlayer", "get_IsInCaves", 0);
un::Fd psDead("PlayerStats", "Dead");

un::Fn boltRunning("BoltNetwork", "get_isRunning", 0);
un::Fn boltServer("BoltNetwork", "get_isServer", 0);
un::Fn boltClient("BoltNetwork", "get_isClient", 0);
un::Fn cheatsAllowedFn("Cheats", "get_Allowed", 0);

un::Fn inSetState("TheForest.Utils.Input", "SetState", 2);
un::Fn inGetState("TheForest.Utils.Input", "GetState", 1);
un::Fn inLocked("TheForest.Utils.Input", "get_IsMouseLocked", 0);
un::Fn inLock("TheForest.Utils.Input", "LockMouse", 0);
un::Fn inUnlock("TheForest.Utils.Input", "UnLockMouse", 0);
un::Fn chatOpen("TheForest.UI.Multiplayer.ChatBox", "get_IsChatOpen", 0);
un::Fn cursorSetLock("UnityEngine.Cursor", "set_lockState", 1);
un::Fn cursorSetVisible("UnityEngine.Cursor", "set_visible", 1);
un::Fn keyHeld("UnityEngine.Input", "GetKey", {"UnityEngine.KeyCode"});
un::Fn keyDown("UnityEngine.Input", "GetKeyDown", {"UnityEngine.KeyCode"});

const int kChatState = 4;

int Filter(EXCEPTION_POINTERS* info) {
    faultCode = info && info->ExceptionRecord ? info->ExceptionRecord->ExceptionCode : 0;
    faultAddress = info && info->ExceptionRecord ? info->ExceptionRecord->ExceptionAddress : nullptr;
    return EXCEPTION_EXECUTE_HANDLER;
}

std::string FaultPlace() {
    HMODULE mod = nullptr;
    if (!faultAddress ||
        !GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCWSTR)faultAddress, &mod) ||
        !mod)
        return "game script code";
    wchar_t path[MAX_PATH] = {};
    GetModuleFileNameW(mod, path, MAX_PATH);
    const wchar_t* name = wcsrchr(path, L'\\');
    name = name ? name + 1 : path;
    char out[MAX_PATH + 32] = {};
    snprintf(out, sizeof(out), "%ls+%llX", name, (unsigned long long)((uintptr_t)faultAddress - (uintptr_t)mod));
    return out;
}

void CheckBroken() {
    if (mono::GameFaulted() && !broken.exchange(true))
        LOG("the error came from inside the game's own code, the menu switches its modules off and then leaves the game alone until it is restarted");
}

void Faulted() {
    if (faults++ < 20) LOG("crash avoided in %s%s%s at %s (code %08X)", faultWhere, *stage ? ", step " : "", stage, FaultPlace().c_str(), faultCode);
    CheckBroken();
}

bool GuardResolve(const Group* g, bool* ok) {
    __try {
        *ok = g->resolve();
        return true;
    } __except (Filter(GetExceptionInformation())) {
        Faulted();
        *ok = false;
        return false;
    }
}

bool GuardBool(bool (*fn)(const std::string&), const std::string* id) {
    __try {
        return fn(*id);
    } __except (Filter(GetExceptionInformation())) {
        Faulted();
        return false;
    }
}

bool GuardTick(const Group* g, const Ctx* c) {
    __try {
        g->tick(*c);
        return true;
    } __except (Filter(GetExceptionInformation())) {
        Faulted();
        return false;
    }
}

bool GuardRelease(const Group* g, const Ctx* c) {
    __try {
        g->release(*c);
        return true;
    } __except (Filter(GetExceptionInformation())) {
        Faulted();
        return false;
    }
}

bool GuardAction(const Group* g, const std::string* id, const Ctx* c) {
    __try {
        g->action(*id, *c);
        return true;
    } __except (Filter(GetExceptionInformation())) {
        Faulted();
        return false;
    }
}

const char* SessionName(Session s) { return s == Session::Client ? "guest" : s == Session::Host ? "host" : "alone"; }

void ApplyRows() {
    bool guest = world.session == Session::Client;
    for (Feature& f : model->features) {
        auto it = rows.find(f.id);
        if (it == rows.end()) continue;
        const Row& r = it->second;
        bool avail = true;
        const char* why = nullptr;
        auto b = broke.find(f.id);
        if (b != broke.end()) {
            avail = false;
            if (f.missing != b->second) f.missing = b->second;
        } else if (r.slot < 0) {
            avail = false;
            why = kNotFound;
        } else if (guest && r.hostOnly) {
            avail = false;
            why = kHostOnly;
        } else if (r.soloOnly && world.session != Session::Solo) {
            avail = false;
            why = kSoloOnly;
        } else if (guest && r.flag && !world.cheatsAllowed) {
            avail = false;
            why = kHostCheatsOff;
        }
        if (f.available != avail) f.available = avail;
        if (why && f.missing != why) f.missing = why;
    }
}

void TakeSnap() {
    if (!modelLock || !model) return;
    std::unique_lock<std::mutex> g(*modelLock, std::try_to_lock);
    if (!g.owns_lock()) return;
    model->inWorld = world.ready;
    model->session = world.session;
    model->guestCheats = true;
    ApplyRows();
    std::vector<std::string> off;
    {
        std::lock_guard<std::mutex> q(qLock);
        off.swap(offs);
    }
    for (const std::string& id : off)
        if (Feature* f = model->find(id)) core::SetFeature(*model, *f, false);
    for (const Feature& f : model->features) {
        bool live = f.available && !f.building;
        if (f.kind == Kind::Toggle) snap.on[f.id] = live && f.on;
        else if (f.kind == Kind::Slider) snap.value[f.id] = live ? f.value : f.def;
    }
    tfitems::Publish(*model, world);
    tfworld::Publish(*model, world);
    tfmore::Publish(*model, world);
    tfnpc::Publish(*model, world);
}

Snap OffSnap() {
    Snap s;
    for (const auto& [id, on] : snap.on) s.on[id] = false;
    for (const auto& [id, v] : snap.value) {
        auto it = sliderDefaults.find(id);
        s.value[id] = it != sliderDefaults.end() ? it->second : v;
    }
    return s;
}

Ctx MakeCtx(const Snap& s, bool stopping) {
    Ctx c;
    c.snap = &s;
    c.w = &world;
    c.stopping = stopping;
    c.menuOpen = menuOpen.load() && menuFocused.load();
    c.typing = !stopping && world.ready && chatOpen.ok() && chatOpen.Bool(nullptr);
    float now = un::Realtime();
    float dt = lastRealtime >= 0.0f ? now - lastRealtime : 0.0f;
    if (!(dt >= 0.0f) || dt > 0.25f) dt = un::DeltaTime();
    lastRealtime = now;
    c.dt = stopping ? 0.0f : std::clamp(dt, 0.0f, 0.1f);
    c.now = GetTickCount64() / 1000.0;
    c.frame = un::FrameCount();
    return c;
}

void ReleaseGroups(const Ctx& c) {
    for (Slot& sl : slots) {
        if (broken) return;
        if (!sl.ok && !(c.stopping && sl.dropped)) continue;
        faultWhere = sl.g->name;
        if (!GuardRelease(sl.g, &c)) {
            ++sl.faults;
            LOG("%s could not switch everything off", sl.g->name);
        }
    }
    faultWhere = "the game update";
}

void Drop(Slot& sl, const Ctx& c) {
    sl.ok = false;
    sl.dropped = true;
    LOG("%s modules stopped after %d errors", sl.g->name, sl.faults);
    faultWhere = sl.g->name;
    Snap off = OffSnap();
    Ctx last = c;
    last.snap = &off;
    if (!GuardRelease(sl.g, &last)) LOG("%s could not switch everything off", sl.g->name);
    faultWhere = "the game update";
    int index = (int)(&sl - slots.data());
    for (auto& [id, r] : rows)
        if (r.slot == index) broke[id] = kAfterError;
    Note(std::string("Some ") + sl.g->label + " modules were switched off after an error");
}

void TickGroups(const Ctx& c) {
    for (Slot& sl : slots) {
        if (broken) return;
        if (!sl.ok) continue;
        faultWhere = sl.g->name;
        if (!GuardTick(sl.g, &c)) ++sl.faults;
    }
    faultWhere = "the game update";
}

bool StartBackup(const std::string& id) {
    if (backupDone || !backupFn) return true;
    if (afterBackup.size() < 8 && std::find(afterBackup.begin(), afterBackup.end(), id) == afterBackup.end()) afterBackup.push_back(id);
    if (!backupJob.valid()) {
        backupStale = false;
        backupJob = std::async(std::launch::async, backupFn);
        Note("Backing up your saves first");
    }
    return false;
}

void PumpBackup() {
    if (!backupJob.valid() || backupJob.wait_for(std::chrono::seconds(0)) != std::future_status::ready) return;
    std::string path = backupJob.get();
    std::vector<std::string> after;
    after.swap(afterBackup);
    if (backupStale) return;
    if (path.empty()) {
        Note("Backup failed, nothing was changed");
        return;
    }
    backupDone = true;
    std::lock_guard<std::mutex> q(qLock);
    for (const std::string& id : after)
        if (queued.size() < 16) queued.push_back({id});
}

std::vector<Job> TakeQueued() {
    std::lock_guard<std::mutex> g(qLock);
    std::vector<Job> out;
    out.swap(queued);
    return out;
}

void RunActions(const std::vector<Job>& todo, const Ctx& c) {
    for (const Job& j : todo) {
        if (broken) return;
        auto it = rows.find(j.id);
        if (it == rows.end() || it->second.slot < 0 || broke.count(j.id)) {
            Note("That is not available right now");
            continue;
        }
        const Row& r = it->second;
        if (c.guest() && r.hostOnly) {
            Note(kHostOnly);
            continue;
        }
        if (r.soloOnly && world.session != Session::Solo) {
            Note(kSoloOnly);
            continue;
        }
        if (c.guest() && r.flag && !world.cheatsAllowed) {
            Note(kHostCheatsOff);
            continue;
        }
        Slot& sl = slots[(size_t)r.slot];
        if (!sl.ok) continue;
        faultWhere = sl.g->name;
        if (!GuardAction(sl.g, &j.id, &c)) {
            ++sl.faults;
            LOG("%s: %s failed", sl.g->name, j.id.c_str());
        }
        faultWhere = "the game update";
    }
}

void DropFaulty(const Ctx& c) {
    for (Slot& sl : slots)
        if (!broken && sl.ok && sl.faults >= kMaxFaults) Drop(sl, c);
}

bool Flag(un::Fn& fn, bool fallback = false) { return fn.ok() ? fn.Bool(nullptr, {}, fallback) : fallback; }

void Read(World& w) {
    Session s = Session::Solo;
    if (Flag(boltRunning)) {
        if (Flag(boltServer)) s = Session::Host;
        else if (Flag(boltClient)) s = Session::Client;
    }
    w.session = s;
    w.cheatsAllowed = Flag(cheatsAllowedFn, true);
    Object* go = lpGo.Static();
    Object* tr = lpTr.Static();
    Object* stats = lpStats.Static();
    Object* fp = lpFp.Static();
    w.ready = un::Alive(go) && un::Alive(tr) && un::Alive(stats) && un::Alive(fp);
    if (!w.ready) {
        w.player = w.transform = w.stats = w.fp = w.rb = w.inventory = w.camera = nullptr;
        w.dead = false;
        w.inCave = false;
        return;
    }
    w.player = go;
    w.transform = tr;
    w.stats = stats;
    w.fp = fp;
    Object* rb = lpRb.Static();
    w.rb = un::Alive(rb) ? rb : nullptr;
    Object* inv = lpInv.Static();
    w.inventory = un::Alive(inv) ? inv : nullptr;
    Object* cam = lpCamTr.Static();
    w.camera = un::Alive(cam) ? cam : nullptr;
    w.pos = un::Position(tr);
    if (w.camera) {
        w.camPos = un::Position(w.camera);
        w.camForward = un::Forward(w.camera);
        w.camRight = un::Right(w.camera);
    } else {
        w.camPos = w.pos;
        w.camForward = un::Forward(tr);
        w.camRight = un::Right(tr);
    }
    w.dead = psDead.Get<uint8_t>(stats) != 0;
    w.inCave = Flag(lpInCaves);
}

void SetChat(bool on) {
    int st = kChatState;
    uint8_t v = on ? 1 : 0;
    inSetState.Call(nullptr, {&st, &v});
}

void MenuInput(bool stopping) {
    bool want = !stopping && world.ready && menuOpen.load() && menuFocused.load();
    if (want) {
        if (!inputTaken) {
            inputTaken = true;
            mouseWasLocked = Flag(inLocked);
            int st = kChatState;
            chatWas = inGetState.ok() && inGetState.Bool(nullptr, {&st});
            if (!chatWas && inSetState.ok()) SetChat(true);
        }
        int st = kChatState;
        if (!chatWas && inGetState.ok() && inSetState.ok() && !inGetState.Bool(nullptr, {&st})) SetChat(true);
        if (Flag(inLocked) && inUnlock.ok()) inUnlock.Call(nullptr);
        int none = 0;
        uint8_t yes = 1;
        cursorSetLock.Call(nullptr, {&none});
        cursorSetVisible.Call(nullptr, {&yes});
    } else if (inputTaken) {
        inputTaken = false;
        if (!chatWas && inSetState.ok() && !Flag(chatOpen)) SetChat(false);
        if (mouseWasLocked && !Flag(inLocked) && inLock.ok()) inLock.Call(nullptr);
    }
}

void Transitions(const Ctx& c) {
    if (wasReady && !world.ready) {
        LOG("the player is gone (loading or leaving)");
        ReleaseGroups(c);
        backupDone = false;
        afterBackup.clear();
        if (backupJob.valid()) backupStale = true;
    }
    if (!wasReady && world.ready) LOG("player found, session: %s, game cheats %s", SessionName(world.session), world.cheatsAllowed ? "allowed" : "off");
    if (world.ready && (!sessionTold || world.session != lastSession)) {
        if (sessionTold) LOG("session: %s", SessionName(world.session));
        if (world.session == Session::Client) Note("You joined someone else's game. Rows marked \"Only works as host\" are off");
        sessionTold = true;
        lastSession = world.session;
    }
    if (world.ready && world.session == Session::Client && lastAllowed != world.cheatsAllowed) {
        if (!world.cheatsAllowed) Note("The host has cheats turned off, so the game's own cheat rows are off");
        LOG("host cheats %s", world.cheatsAllowed ? "allowed" : "off");
    }
    lastAllowed = world.cheatsAllowed;
    wasReady = world.ready;
}

void Tick() {
    stage = "reading the game";
    Read(world);
    stage = "settings";
    TakeSnap();
    PumpBackup();
    std::vector<Job> todo = TakeQueued();
    stage = "frame timing";
    Ctx c = MakeCtx(snap, false);
    stage = "menu input";
    MenuInput(false);
    stage = "player changes";
    Transitions(c);
    if (broken) return;
    stage = "modules";
    TickGroups(c);
    if (broken) return;
    stage = "actions";
    if (!todo.empty() && !world.ready) {
        Note("Load a save first");
        todo.clear();
    }
    RunActions(todo, c);
    if (broken) return;
    DropFaulty(c);
    if (broken) return;
    for (const std::string& m : un::TakeMissing()) LOG("not found in the game: %s", m.c_str());
    stage = "";
}

bool Unsubscribe() {
    if (!delegateHandle) return true;
    Object* del = mono::Pinned(delegateHandle);
    bool ok = !del;
    if (del) removeWillRender.Call(nullptr, {del}, &ok);
    if (ok) {
        mono::Unpin(delegateHandle);
        delegateHandle = 0;
        subscribed = false;
    }
    return ok;
}

void ReadPart() {
    try {
        Read(world);
    } catch (...) {
        if (faults++ < 20) LOG("error while switching the modules off");
    }
}

void MenuPart() {
    try {
        MenuInput(true);
    } catch (...) {
        if (faults++ < 20) LOG("error while switching the modules off");
    }
}

void CtxPart(const Snap* off, Ctx* c) {
    try {
        *c = MakeCtx(*off, true);
    } catch (...) {
        if (faults++ < 20) LOG("error while switching the modules off");
    }
}

bool SafeReadPart() {
    __try {
        ReadPart();
        return true;
    } __except (Filter(GetExceptionInformation())) {
        Faulted();
        return false;
    }
}

bool SafeMenuPart() {
    __try {
        MenuPart();
        return true;
    } __except (Filter(GetExceptionInformation())) {
        Faulted();
        return false;
    }
}

bool SafeCtxPart(const Snap* off, Ctx* c) {
    __try {
        CtxPart(off, c);
        return true;
    } __except (Filter(GetExceptionInformation())) {
        Faulted();
        return false;
    }
}

bool StopFrame() {
    bool ok = SafeReadPart();
    Snap off = OffSnap();
    Ctx c;
    c.snap = &off;
    c.w = &world;
    c.stopping = true;
    c.now = GetTickCount64() / 1000.0;
    c.frame = lastFrame;
    if (!SafeCtxPart(&off, &c)) ok = false;
    if (!SafeMenuPart()) ok = false;
    for (Slot& sl : slots) {
        if (!sl.ok && !sl.dropped) continue;
        faultWhere = sl.g->name;
        if (!GuardRelease(sl.g, &c)) {
            ok = false;
            LOG("%s could not switch everything off", sl.g->name);
        }
    }
    faultWhere = "the game update";
    return ok;
}

void TickFrame() {
    int fc = un::FrameCount();
    if (fc >= 0 && fc == lastFrame) return;
    lastFrame = fc;
    Tick();
}

void SafeTick() {
    __try {
        TickFrame();
    } __except (Filter(GetExceptionInformation())) {
        Faulted();
    }
}

bool SafeUnsubscribe() {
    __try {
        return Unsubscribe();
    } __except (Filter(GetExceptionInformation())) {
        Faulted();
        return false;
    }
}

void CleanStep() {
    size_t step = cleanStep++;
    if (step == 0) {
        MenuInput(true);
        return;
    }
    if (step - 1 >= slots.size()) return;
    Slot& sl = slots[step - 1];
    if (!sl.ok && !sl.dropped) return;
    Snap off = OffSnap();
    Ctx c;
    c.snap = &off;
    c.w = &world;
    c.stopping = true;
    c.now = GetTickCount64() / 1000.0;
    c.frame = lastFrame;
    faultWhere = sl.g->name;
    if (!GuardRelease(sl.g, &c)) LOG("%s could not switch everything off", sl.g->name);
    faultWhere = "the game update";
}

void SafeClean() {
    __try {
        CleanStep();
    } __except (Filter(GetExceptionInformation())) {
        Faulted();
    }
}

bool Cleaned() { return cleanStep > slots.size(); }

void ShowBroken() {
    static bool shown = false;
    if (shown || !modelLock || !model) return;
    std::unique_lock<std::mutex> g(*modelLock, std::try_to_lock);
    if (!g.owns_lock()) return;
    shown = true;
    for (Feature& f : model->features) {
        f.available = false;
        f.missing = "Stopped after an error. Restart the game to use it again";
    }
}

void Detach(bool clean) {
    if (SafeUnsubscribe()) {
        stop = clean ? 2 : 3;
        LOG(clean ? "modules switched off and detached from the game" : "detached from the game, but not everything could be switched off");
    } else if (++stopAttempts >= 5) {
        stop = 3;
        LOG("could not detach from the game");
    }
}

void __stdcall OnRender() {
    int st = stop.load();
    if (st == 2 || st == 3 || inside) return;
    inside = true;
    ticking.fetch_add(1);
    if (broken.load()) {
        if (!Cleaned()) SafeClean();
        else if (st != 0) stop = 3;
        ShowBroken();
    } else if (st == 1) {
        bool clean = StopFrame();
        Detach(clean && !broken.load());
    } else {
        SafeTick();
    }
    inside = false;
    ticking.fetch_sub(1);
}

void ResolveGroups() {
    for (const Group& g : kGroups) {
        Slot sl;
        sl.g = &g;
        un::TakeMissing();
        bool ok = false;
        faultWhere = g.name;
        GuardResolve(&g, &ok);
        faultWhere = "the game update";
        for (const std::string& m : un::TakeMissing()) LOG("%s: not found in the game: %s", g.name, m.c_str());
        if (!ok) LOG("%s modules are not available", g.name);
        sl.ok = ok;
        slots.push_back(sl);
    }
}

}

bool Ctx::on(const std::string& id) const {
    if (!snap) return false;
    auto it = snap->on.find(id);
    return it != snap->on.end() && it->second;
}

bool SavesBackedUp(const std::string& id) { return StartBackup(id); }

float InputNumber(const std::string& id, float fallback) {
    std::lock_guard<std::mutex> q(qLock);
    auto it = inputNumbers.find(id);
    return it != inputNumbers.end() ? it->second : fallback;
}

float Ctx::value(const std::string& id, float fallback) const {
    if (!snap) return fallback;
    auto it = snap->value.find(id);
    return it != snap->value.end() ? it->second : fallback;
}

void Ctx::Note(const std::string& text) const { tf::Note(text); }

void Note(const std::string& text) {
    std::lock_guard<std::mutex> g(qLock);
    if (notes.size() < 32) notes.push_back(text);
}

void TurnOff(const std::string& id) {
    std::lock_guard<std::mutex> g(qLock);
    if (offs.size() < 32) offs.push_back(id);
}

const std::wstring& Folder() { return folder; }

bool MenuOpen() { return menuOpen.load() && menuFocused.load(); }

Object* FieldObj(Object* o, un::Fd& f) {
    Object* r = f.Ref(o);
    return r && un::Alive(r) ? r : nullptr;
}

float GetF(Object* o, un::Fd& f, float fallback) { return o ? f.Get<float>(o, fallback) : fallback; }

void PutF(Object* o, un::Fd& f, float v) {
    if (o && std::isfinite(v)) f.Set<float>(o, v);
}

bool KeyHeld(int unityKey) { return keyHeld.ok() && keyHeld.Bool(nullptr, {&unityKey}); }

bool KeyDown(int unityKey) { return keyDown.ok() && keyDown.Bool(nullptr, {&unityKey}); }

}

namespace tfgame {

using namespace tf;

bool Prepare(std::string& err) {
    if (!un::Resolve(err)) return false;
    if (!lpStats.ok() || !lpTr.ok()) {
        err = "the game's player code was not found";
        return false;
    }
    if (!addWillRender.ok() || !removeWillRender.ok() || !delegateForPointer.ok()) {
        err = "the game's frame callbacks were not found";
        return false;
    }
    for (const std::string& m : un::TakeMissing()) LOG("not found in the game: %s", m.c_str());
    if (!slots.empty()) return true;
    ResolveGroups();
    return true;
}

void Wire(core::Model& m, std::mutex& lock) {
    model = &m;
    modelLock = &lock;
    backupFn = m.backupSaves;
    rows.clear();
    sliderDefaults.clear();
    snap = Snap{};
    auto none = [](Feature&) {};
    for (Feature& f : m.features) {
        if (f.kind == Kind::Toggle) snap.on[f.id] = false;
        if (f.kind == Kind::Slider) {
            sliderDefaults[f.id] = f.def;
            snap.value[f.id] = f.def;
        }
        Row r;
        for (size_t i = 0; i < slots.size(); ++i) {
            const Slot& sl = slots[i];
            if (!sl.ok) continue;
            if (GuardBool(sl.g->supported, &f.id)) {
                r.slot = (int)i;
                r.hostOnly = GuardBool(sl.g->hostOnly, &f.id);
                r.soloOnly = GuardBool(sl.g->soloOnly, &f.id);
                r.flag = GuardBool(sl.g->gameFlag, &f.id);
                break;
            }
        }
        rows[f.id] = r;
        f.available = r.slot >= 0;
        if (!f.available) {
            f.missing = kNotFound;
            if (!f.building) LOG("no module for %s", f.id.c_str());
            continue;
        }
        if (f.kind == Kind::Action && f.page.empty()) {
            std::string id = f.id;
            core::Model* mp = &m;
            f.apply = [id, mp](Feature& ff) {
                if (!mp->inWorld) {
                    ff.result = "Load a save first";
                    return;
                }
                std::lock_guard<std::mutex> q(qLock);
                if (queued.size() < 16) queued.push_back({id});
            };
        } else if (f.kind == Kind::Input) {
            std::string id = f.id;
            core::Model* mp = &m;
            f.apply = [id, mp](Feature& ff) {
                if (!mp->inWorld) {
                    ff.result = "Load a save first";
                    return;
                }
                std::string text = ff.inputs.empty() ? std::string() : ff.inputs[0];
                char* end = nullptr;
                long n = text.empty() ? 0 : std::strtol(text.c_str(), &end, 10);
                if (text.empty() || !end || *end != 0 || n < (long)ff.min || n > (long)ff.max) {
                    ff.result = "Type a number from " + std::to_string((long)ff.min) + " to " + std::to_string((long)ff.max);
                    return;
                }
                std::lock_guard<std::mutex> q(qLock);
                inputNumbers[id] = (float)n;
                if (queued.size() < 16) queued.push_back({id});
            };
        } else {
            f.apply = none;
        }
    }
    tfitems::Wire(m, lock);
    tfworld::Wire(m, lock);
    tfmore::Wire(m, lock);
    tfnpc::Wire(m, lock);
}

bool Start(std::string& err) {
    mono::Class* type = mono::ParamClass(addWillRender.get(), 0);
    Object* typeObj = type ? mono::TypeObject(type) : nullptr;
    void* fn = (void*)&OnRender;
    bool ok = false;
    Object* del = typeObj ? delegateForPointer.Call(nullptr, {&fn, typeObj}, &ok) : nullptr;
    if (!ok || !del) {
        err = "could not create the game callback";
        return false;
    }
    delegateHandle = mono::Pin(del);
    addWillRender.Call(nullptr, {del}, &ok);
    if (!ok) {
        mono::Unpin(delegateHandle);
        delegateHandle = 0;
        err = "could not attach to the game's frame";
        return false;
    }
    subscribed = true;
    LOG("attached to the game's frame");
    return true;
}

void RequestStop() {
    int expected = 0;
    stop.compare_exchange_strong(expected, subscribed ? 1 : 2);
}

bool Stopped() { return (stop.load() == 2 || stop.load() == 3) && ticking.load() == 0; }

bool SafeToUnload() { return stop.load() == 2; }

std::vector<std::string> TakeNotes() {
    std::lock_guard<std::mutex> g(qLock);
    std::vector<std::string> out;
    out.swap(notes);
    return out;
}

void SetMenu(bool open, bool focused) {
    menuOpen = open;
    menuFocused = focused;
}

void SetFolder(const std::wstring& dir) { folder = dir; }

void Note(const std::string& text) { tf::Note(text); }

}
