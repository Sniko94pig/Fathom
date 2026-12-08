#include "ingame/game.h"
#include "ingame/cheats.h"
#include "ingame/log.h"
#include "ingame/unity.h"
#include "MinHook.h"
#include <nlohmann/json.hpp>
#include <windows.h>
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <future>
#include <unordered_set>

namespace schedule1 {

namespace {

using core::Feature;
using il2::Class;
using il2::Method;
using il2::Object;
using un::Fld;

const char* kGuest = "Only works as host";

const char* kHostRows[] = {"instant_grow", "instant_mix",   "workers_247", "game_speed", "freeze_time",
                           "invisible",    "people_spawner", "remove_spawned", "no_limits"};
const char* kHostJobs[] = {"spawn_people", "bring_person", "remove_spawned", "spawn_car"};

bool HostRow(const std::string& id) {
    for (const char* h : kHostRows)
        if (id == h) return true;
    return false;
}

bool HostJob(const std::string& id) {
    for (const char* h : kHostJobs)
        if (id == h) return true;
    return HostRow(id);
}

core::Model* model = nullptr;
std::mutex* modelLock = nullptr;

struct Slot {
    const Group* g = nullptr;
    bool ok = false;
    bool dropped = false;
    int faults = 0;
};
std::vector<Slot> slots;
std::vector<size_t> droppedPending;

struct Job {
    std::string id;
    std::function<void(const Ctx&)> fn;
};

std::mutex qLock;
std::vector<std::string> queued;
std::vector<Job> jobs;
std::vector<std::string> notes;
std::vector<std::pair<std::string, std::string>> brokenPending;

std::atomic<bool> menuOpen{false}, menuFocused{false};
std::atomic<int> stop{0};
std::atomic<int> ticking{0};
std::atomic<int> inHook{0};
std::atomic<ULONGLONG> lastTick{0};
std::atomic<void*> gameWnd{nullptr};
std::atomic<bool> limitsOff{false};
std::atomic<bool> inWorldFlag{false};
std::atomic<bool> aloneFlag{true};
std::atomic<bool> guestFlag{false};
std::wstring folder;
s1game::Asker asker;
std::unordered_set<std::string> dontAsk;
std::unordered_set<std::string> sessionOk;
std::vector<std::string> restoreCounts;
bool dontAskLoaded = false;
bool backedUp = false;
bool backupClosed = false;
std::future<std::string> backupJob;
std::unordered_set<std::string> heldIds;
std::vector<std::function<void()>> waiting;

struct AskSpec {
    const char* id;
    const char* key;
    const char* title;
    const char* body;
    const char* yes;
    bool every;
    const char* guest = nullptr;
};

const AskSpec kAsks[] = {
    {"unlimited_cash", "unlimited_cash", "Unlimited cash?",
     "Money you spend is not taken while this is on. What you buy stays in your save and can't be undone. Your saves are backed up first.",
     "OK, don't ask again", false,
     "Your own cash is not taken while this is on, also when you pay cash for workers, properties or cars. In a friend's game bank and "
     "card payments still cost money as normal. What you buy stays in your friend's save and can't be undone."},
    {"free_stuff", "free_stuff", "Everything for free?",
     "Shops, deliveries, properties, cars and hiring cost nothing while this is on. What you get stays in your save and can't be undone. "
     "Your saves are backed up first.",
     "OK, don't ask again", false,
     "In a friend's game only what you pay with your own cash is free, also workers, properties and cars you pay for in cash. Bank and "
     "card payments and deliveries cost what the game says. What you get stays in your friend's save and can't be undone."},
    {"instant_grow", "instant_grow", "Instant growing?",
     "Plants and mushrooms finish growing right away. This changes your save and can't be undone. Your saves are backed up first.",
     "OK, don't ask again", false},
    {"instant_mix", "instant_mix", "Instant mixing and cooking?",
     "Mixing, cooking, drying and worker packaging finish right away. This changes your save and can't be undone. Your saves are backed "
     "up first.",
     "OK, don't ask again", false},
    {"no_limits", "", "Remove spawn limits?",
     "You can spawn more than 10 at once and more than 30 cars or 30 people. Too many can make the game lag or crash.", "Remove limits",
     true},
};

std::unordered_map<std::string, float> sliderDefaults;
Snap lastSnap, prevSnap;
bool wasInWorld = false;
int faults = 0;
core::Session lastSession = core::Session::Solo;
bool sessionKnown = false;
bool guestApplied = false;
std::unordered_map<std::string, std::pair<bool, std::string>> savedAvail;
std::unordered_set<std::string> droppedIds;

struct WorldRefs {
    Class* player = nullptr;
    Fld local, list;
    Class* movement = nullptr;
    Fld movementInst;
    Class* camera = nullptr;
    Fld cameraInst;
    Method *setCanLook = nullptr, *getCanLook = nullptr, *uiCount = nullptr;
    Class* loadMgr = nullptr;
    Fld loadInst, loading;
    Method *isServer = nullptr, *isClient = nullptr;
    Class* lobby = nullptr;
    Method* lobbyPlayers = nullptr;
} W;

using TickFn = void (*)(const void*);
TickFn oTick = nullptr;
void* tickTarget = nullptr;
bool hooked = false;

std::mutex singleLock;
std::unordered_map<Class*, Fld> singleFields;

Snap OffSnap(const Snap& from) {
    Snap s;
    for (const auto& [id, on] : from.on) s.on[id] = false;
    for (const auto& [id, v] : from.value) {
        auto it = sliderDefaults.find(id);
        s.value[id] = it != sliderDefaults.end() ? it->second : v;
    }
    s.menuOpen = from.menuOpen;
    s.menuFocused = from.menuFocused;
    s.mapVisible = from.mapVisible;
    return s;
}

std::filesystem::path PrefsPath() { return std::filesystem::path(folder) / L"schedule1_prefs.json"; }

void LoadDontAsk() {
    if (dontAskLoaded) return;
    dontAskLoaded = true;
    try {
        std::ifstream in(PrefsPath());
        if (!in) return;
        nlohmann::json j = nlohmann::json::parse(in, nullptr, false);
        if (j.is_object() && j.contains("dontAsk") && j["dontAsk"].is_array())
            for (const auto& v : j["dontAsk"])
                if (v.is_string()) dontAsk.insert(v.get<std::string>());
    } catch (...) {
    }
}

void SaveDontAsk() {
    try {
        nlohmann::json j;
        j["dontAsk"] = nlohmann::json::array();
        for (const std::string& k : dontAsk) j["dontAsk"].push_back(k);
        std::ofstream out(PrefsPath(), std::ios::trunc);
        out << j.dump(2);
    } catch (...) {
    }
}

bool BackedUp() { return backedUp || !model || !model->backupSaves || !model->lastBackup.empty(); }

bool StartBackup() {
    if (backupJob.valid()) return true;
    if (backupClosed) return false;
    auto backup = model->backupSaves;
    try {
        backupJob = std::async(std::launch::async, [backup] { return backup(); });
    } catch (...) {
        Note("Backup failed, nothing was changed");
        return false;
    }
    Note("Backing up your saves first\xe2\x80\xa6");
    return true;
}

Asked AfterBackup(const std::function<void()>& fn) {
    if (BackedUp()) {
        fn();
        return Asked::Done;
    }
    if (!StartBackup()) return Asked::Failed;
    waiting.push_back(fn);
    return Asked::Later;
}

void PumpBackup() {
    if (!backupJob.valid() || backupJob.wait_for(std::chrono::seconds(0)) != std::future_status::ready) return;
    std::string path;
    try {
        path = backupJob.get();
    } catch (...) {
        path.clear();
    }
    std::unordered_set<std::string> ids;
    ids.swap(heldIds);
    std::vector<std::function<void()>> fns;
    fns.swap(waiting);
    if (path.empty()) {
        for (const std::string& id : ids)
            if (Feature* f = model->find(id)) core::SetFeature(*model, *f, false);
        Note("Backup failed, nothing was changed");
        return;
    }
    model->lastBackup = path;
    backedUp = true;
    for (const auto& fn : fns) fn();
}

const AskSpec* SpecFor(const std::string& id) {
    for (const AskSpec& a : kAsks)
        if (id == a.id) return &a;
    return nullptr;
}

bool Confirmed(const AskSpec& a) {
    LoadDontAsk();
    return a.every ? sessionOk.count(a.id) > 0 : dontAsk.count(a.key) > 0;
}

void PopAsk(const AskSpec& a) {
    if (!asker) return;
    std::string id = a.id;
    asker(a.title, GuestNow() && a.guest ? a.guest : a.body, a.yes, [id] {
        const AskSpec* s = SpecFor(id);
        if (!s || !model) return;
        if (s->every) {
            sessionOk.insert(id);
        } else {
            dontAsk.insert(s->key);
            SaveDontAsk();
        }
        Feature* f = model->find(id);
        if (!f) return;
        core::SetFeature(*model, *f, true);
        if (f->on) Note(f->label + " on");
    });
}

void ToggleAsk(Feature& f) {
    const AskSpec* a = SpecFor(f.id);
    if (!a) return;
    if (!f.on) {
        if (a->every) sessionOk.erase(a->id);
        heldIds.erase(f.id);
        return;
    }
    if (!asker || Confirmed(*a)) {
        if (a->every || BackedUp()) return;
        if (StartBackup()) heldIds.insert(f.id);
        else f.on = false;
        return;
    }
    f.on = false;
    f.counts = false;
    restoreCounts.push_back(f.id);
    PopAsk(*a);
}

void GateAsks() {
    for (const std::string& id : restoreCounts)
        if (Feature* f = model->find(id)) f->counts = true;
    restoreCounts.clear();
    for (Feature& f : model->features) {
        if (f.kind != core::Kind::Toggle || !f.on) continue;
        const AskSpec* a = SpecFor(f.id);
        if (!a || !asker || Confirmed(*a)) continue;
        f.on = false;
        if (!a->every) PopAsk(*a);
    }
}

void ApplyDropped() {
    for (size_t i : droppedPending) {
        if (i >= slots.size()) continue;
        const Group* g = slots[i].g;
        for (Feature& f : model->features)
            if (g->supported && g->supported(f.id)) {
                f.available = false;
                f.missing = "Switched off after an error in the game";
                droppedIds.insert(f.id);
            }
    }
    droppedPending.clear();
}

void ApplyBroken() {
    std::vector<std::pair<std::string, std::string>> list;
    {
        std::lock_guard<std::mutex> g(qLock);
        list.swap(brokenPending);
    }
    for (const auto& [id, why] : list) {
        Feature* f = model->find(id);
        if (!f) continue;
        f->available = false;
        f->missing = why;
        f->on = false;
        droppedIds.insert(id);
        if (guestApplied) savedAvail[id] = {false, why};
    }
}

void ApplyGuest(bool guest) {
    if (guest == guestApplied) return;
    guestApplied = guest;
    for (Feature& f : model->features) {
        if (!HostRow(f.id)) continue;
        if (guest) {
            savedAvail[f.id] = {f.available, f.missing};
            if (f.available) {
                f.available = false;
                f.missing = kGuest;
            }
        } else {
            auto it = savedAvail.find(f.id);
            if (it == savedAvail.end() || droppedIds.count(f.id)) continue;
            f.available = it->second.first;
            f.missing = it->second.second;
        }
    }
    if (!guest) savedAvail.clear();
}

Snap TakeSnap() {
    if (!modelLock || !model) return lastSnap;
    std::unique_lock<std::mutex> g(*modelLock, std::try_to_lock);
    if (!g.owns_lock()) return lastSnap;
    if (!droppedPending.empty()) ApplyDropped();
    ApplyBroken();
    GateAsks();
    PumpBackup();
    if (sessionKnown && model->session != lastSession) model->session = lastSession;
    model->guestCheats = sessionKnown && lastSession == core::Session::Client;
    ApplyGuest(model->guestCheats);
    model->inWorld = wasInWorld;
    Snap s;
    bool allowed = model->cheatsAllowed();
    for (const Feature& f : model->features) {
        bool live = f.available && !f.building && allowed;
        if (f.kind == core::Kind::Toggle) s.on[f.id] = live && f.on && !heldIds.count(f.id);
        else if (f.kind == core::Kind::Slider) s.value[f.id] = live ? f.value : f.def;
    }
    limitsOff = s.On("no_limits");
    s.menuOpen = menuOpen.load();
    s.menuFocused = menuFocused.load();
    s.mapVisible = model->mapVisible;
    lastSnap = s;
    return s;
}

core::Session DetectSession(bool& others) {
    others = false;
    bool server = W.isServer && un::CallBool(W.isServer, nullptr);
    bool client = W.isClient && un::CallBool(W.isClient, nullptr);
    if (client && !server) return core::Session::Client;
    Object* list = un::Static(W.list);
    others = list && il2::ListCount(list) > 1;
    return others ? core::Session::Host : core::Session::Solo;
}

bool LobbyOthers() {
    if (!W.lobby || !W.lobbyPlayers) return false;
    Object* lb = Singleton(W.lobby);
    return lb && un::CallInt(W.lobbyPlayers, lb) > 1;
}

void PublishSession(core::Session s) {
    if (sessionKnown && s == lastSession) return;
    bool wasClient = sessionKnown && lastSession == core::Session::Client;
    lastSession = s;
    sessionKnown = true;
    if (s == core::Session::Client) Note("You joined someone else's game. Rows marked \"Only works as host\" are off");
    else if (wasClient) Note("Everything is available again");
    LOG("session: %s", s == core::Session::Client ? "guest" : s == core::Session::Host ? "host" : "alone");
}

bool Loading() {
    Object* lm = un::Static(W.loadInst);
    return un::Alive(lm) && W.loading && un::Val<bool>(lm, W.loading, false);
}

Object* CameraObj() {
    Object* c = un::Static(W.cameraInst);
    return un::Alive(c) ? c : nullptr;
}

bool cursorFreed = false;
bool lookTaken = false;
int lockWas = 0;
bool visibleWas = false;

void MenuInput(bool stopping) {
    bool focus = !stopping && menuOpen.load() && menuFocused.load();
    if (focus) {
        if (!cursorFreed) {
            lockWas = un::CallInt(un::E.cursorGetLock, nullptr);
            visibleWas = un::CallBool(un::E.cursorGetVisible, nullptr);
            cursorFreed = true;
        }
        if (un::E.cursorSetLock && un::CallInt(un::E.cursorGetLock, nullptr) != 0) {
            int none = 0;
            un::Call(un::E.cursorSetLock, nullptr, {&none});
        }
        if (un::E.cursorSetVisible && !un::CallBool(un::E.cursorGetVisible, nullptr)) {
            bool yes = true;
            un::Call(un::E.cursorSetVisible, nullptr, {&yes});
        }
        Object* cam = CameraObj();
        if (cam && !lookTaken && W.getCanLook && W.setCanLook && un::CallBool(W.getCanLook, cam)) {
            bool no = false;
            un::Call(W.setCanLook, cam, {&no});
            lookTaken = true;
        }
        return;
    }
    bool took = lookTaken, freed = cursorFreed;
    lookTaken = false;
    cursorFreed = false;
    if (!took && !freed) return;
    Object* cam = CameraObj();
    int lock = lockWas;
    bool visible = visibleWas, look = took;
    int screens = cam && W.uiCount ? un::CallInt(W.uiCount, cam, {}, -1) : -1;
    if (!cam) {
        lock = 0;
        visible = true;
        look = false;
    } else if (screens >= 0) {
        lock = screens == 0 ? 1 : 0;
        visible = screens > 0;
        look = took && screens == 0;
    }
    if (look && W.setCanLook) {
        bool yes = true;
        un::Call(W.setCanLook, cam, {&yes});
    }
    if (freed) {
        if (un::E.cursorSetLock) un::Call(un::E.cursorSetLock, nullptr, {&lock});
        if (un::E.cursorSetVisible) un::Call(un::E.cursorSetVisible, nullptr, {&visible});
    }
}

int Filter(unsigned int code) {
    if (faults++ < 20) LOG("crash avoided in the game update (code %08X)", code);
    return EXCEPTION_EXECUTE_HANDLER;
}

bool GuardTick(const Group* g, const Ctx* c) {
    __try {
        g->tick(*c);
        return true;
    } __except (Filter(GetExceptionCode())) {
        return false;
    }
}

bool GuardRelease(const Group* g, const Ctx* c) {
    __try {
        g->release(*c);
        return true;
    } __except (Filter(GetExceptionCode())) {
        return false;
    }
}

bool GuardAction(const Group* g, const std::string* id, const Ctx* c) {
    __try {
        return g->action(*id, *c);
    } __except (Filter(GetExceptionCode())) {
        return false;
    }
}

bool GuardJob(const Job* j, const Ctx* c) {
    __try {
        j->fn(*c);
        return true;
    } __except (Filter(GetExceptionCode())) {
        return false;
    }
}

void ReleaseGroups(const Ctx& c) {
    for (Slot& sl : slots)
        if (sl.ok && sl.g->release && !GuardRelease(sl.g, &c)) LOG("%s could not switch everything off", sl.g->name);
}

void Drop(size_t i, const Ctx& c) {
    Slot& sl = slots[i];
    sl.ok = false;
    sl.dropped = true;
    LOG("%s stopped after repeated errors", sl.g->name);
    if (sl.g->release) GuardRelease(sl.g, &c);
    droppedPending.push_back(i);
    Note(std::string("Some ") + sl.g->name + " cheats were switched off after an error");
}

bool Blocked(const Ctx& c, const std::string& id, bool job) {
    if (!c.inWorld) {
        Note("Load a save first");
        return true;
    }
    if (c.session == core::Session::Client && (job ? HostJob(id) : HostRow(id))) {
        Note(kGuest);
        return true;
    }
    return false;
}

void GuestSnap(Snap& s) {
    for (auto& [id, on] : s.on)
        if (HostRow(id)) on = false;
    for (auto& [id, v] : s.value) {
        if (!HostRow(id)) continue;
        auto it = sliderDefaults.find(id);
        if (it != sliderDefaults.end()) v = it->second;
    }
}

void RunActions(const Ctx& c) {
    std::vector<std::string> todo;
    std::vector<Job> work;
    {
        std::lock_guard<std::mutex> g(qLock);
        todo.swap(queued);
        work.swap(jobs);
    }
    for (const std::string& id : todo) {
        if (Blocked(c, id, false)) continue;
        bool done = false;
        for (Slot& sl : slots) {
            if (!sl.ok || !sl.g->action || !sl.g->supported || !sl.g->supported(id)) continue;
            if (!GuardAction(sl.g, &id, &c)) LOG("action %s failed", id.c_str());
            done = true;
            break;
        }
        if (!done) Note("That is not available right now");
    }
    for (const Job& j : work) {
        if (Blocked(c, j.id, true)) continue;
        if (!GuardJob(&j, &c)) {
            LOG("%s failed", j.id.c_str());
            Note("That did not work this time");
        }
    }
}

void Tick() {
    lastTick = GetTickCount64();
    Snap s = TakeSnap();
    double now = GetTickCount64() / 1000.0;
    float dt = std::clamp(un::DeltaTime(), 0.0f, 0.1f);
    bool others = false;
    core::Session session = DetectSession(others);
    PublishSession(session);
    guestFlag = session == core::Session::Client;
    aloneFlag = session != core::Session::Client && !others && !LobbyOthers();
    bool cheats = true;
    if (session == core::Session::Client) GuestSnap(s);
    Object* player = LocalPlayer();
    bool inWorld = player != nullptr && !Loading();
    inWorldFlag = inWorld;
    MenuInput(false);
    Ctx c{s, prevSnap, inWorld ? player : nullptr, inWorld, false, session, now, dt, cheats, others};
    if (!inWorld && wasInWorld) ReleaseGroups(c);
    for (size_t i = 0; i < slots.size(); ++i) {
        Slot& sl = slots[i];
        if (!sl.ok || !sl.g->tick) continue;
        if (!GuardTick(sl.g, &c) && ++sl.faults >= 25) Drop(i, c);
    }
    RunActions(c);
    wasInWorld = inWorld;
    prevSnap = s;
}

void StopFrame() {
    lastTick = GetTickCount64();
    Snap off = OffSnap(lastSnap);
    Object* player = LocalPlayer();
    bool inWorld = player != nullptr && !Loading();
    Ctx c{off, prevSnap, inWorld ? player : nullptr, inWorld, true, lastSession, GetTickCount64() / 1000.0, 0.0f};
    MenuInput(true);
    ReleaseGroups(c);
    prevSnap = off;
    wasInWorld = false;
    inWorldFlag = false;
    guestFlag = false;
}

void SafeTick() {
    __try {
        Tick();
    } __except (Filter(GetExceptionCode())) {
    }
}

void SafeStop() {
    __try {
        StopFrame();
    } __except (Filter(GetExceptionCode())) {
    }
}

void HookTick(const void* mi) {
    InHook count;
    int st = stop.load();
    if (st < 2) {
        ticking.fetch_add(1);
        if (st == 1) {
            SafeStop();
            stop = 2;
            LOG("cheats switched off");
        } else {
            SafeTick();
        }
        ticking.fetch_sub(1);
    }
    oTick(mi);
}

bool Detoured(void* p) {
    __try {
        const unsigned char* b = (const unsigned char*)p;
        if (b[0] == 0xE9) return true;
        if (b[0] == 0xFF && b[1] == 0x25) return true;
        if (b[0] == 0x48 && b[1] == 0xB8 && b[10] == 0xFF && b[11] == 0xE0) return true;
        if (b[0] == 0x49 && b[1] == 0xBB) return true;
        return false;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return true;
    }
}

}

InHook::InHook() { inHook.fetch_add(1); }

InHook::~InHook() { inHook.fetch_sub(1); }

void Note(const std::string& text) {
    std::lock_guard<std::mutex> g(qLock);
    if (notes.size() < 32) notes.push_back(text);
}

bool Queue(const std::string& id, const std::function<void(const Ctx&)>& fn) {
    std::lock_guard<std::mutex> g(qLock);
    if (jobs.size() >= 64) return false;
    jobs.push_back({id, fn});
    return true;
}

void Broken(const std::string& id, const std::string& why) {
    std::lock_guard<std::mutex> g(qLock);
    brokenPending.push_back({id, why});
}

Asked AskOnce(const std::string& key, const std::string& title, const std::string& body, const std::function<void()>& then) {
    LoadDontAsk();
    if (dontAsk.count(key) || !asker) return AfterBackup(then);
    std::string k = key;
    std::function<void()> fn = then;
    asker(title, body, "OK, don't ask again", [k, fn] {
        dontAsk.insert(k);
        SaveDontAsk();
        AfterBackup(fn);
    });
    return Asked::Asking;
}

void Warn(const std::string& title, const std::string& body, const std::string& yes, const std::function<void()>& then) {
    if (!asker) {
        then();
        return;
    }
    asker(title, body, yes, then);
}

bool NoLimits() { return limitsOff.load(); }

int SpawnCap(int wanted, int alive, int perClick, int total) {
    if (wanted <= 0) return 0;
    if (NoLimits()) return wanted;
    return std::max(0, std::min({wanted, perClick, total - alive}));
}

bool InWorldNow() { return inWorldFlag.load(); }

bool AloneNow() { return aloneFlag.load(); }

bool GuestNow() { return guestFlag.load(); }

bool Hook(Method* m, void* detour, void** orig, const char* what, std::string* why) {
    void* target = il2::MethodPointer(m);
    if (!target) {
        LOG("%s was not found", what);
        if (why) *why = "Not found in this version of the game";
        return false;
    }
    if (Detoured(target)) {
        LOG("%s is already changed by another mod, left alone", what);
        if (why) *why = "Another mod already changes this part of the game";
        return false;
    }
    MH_STATUS st = MH_CreateHook(target, detour, orig);
    if (st == MH_OK) {
        st = MH_EnableHook(target);
        if (st != MH_OK) MH_RemoveHook(target);
    }
    if (st != MH_OK) {
        LOG("could not attach to %s: %s", what, MH_StatusToString(st));
        if (why) *why = "Could not attach to this part of the game";
        return false;
    }
    return true;
}

Method* StaticMethod(Class* c, const char* name, int args) {
    if (!c) return nullptr;
    Method* m = il2::FindStaticMethod(c, name, args);
    if (!m) un::Missing(name);
    return m;
}

Object* Singleton(Class* c) {
    if (!c) return nullptr;
    Fld f;
    {
        std::lock_guard<std::mutex> g(singleLock);
        auto it = singleFields.find(c);
        if (it == singleFields.end()) {
            f = un::F(c, {"instance", "Instance", "<Instance>k__BackingField", "_instance"});
            singleFields[c] = f;
        } else {
            f = it->second;
        }
    }
    Object* o = un::Static(f);
    return un::Alive(o) ? o : nullptr;
}

bool GameFocused() {
    HWND w = GetForegroundWindow();
    if (!w) return false;
    DWORD pid = 0;
    GetWindowThreadProcessId(w, &pid);
    return pid == GetCurrentProcessId();
}

bool KeyDown(int vk) { return GameFocused() && !menuFocused.load() && (GetAsyncKeyState(vk) & 0x8000) != 0; }

const std::wstring& Folder() { return folder; }

Object* LocalPlayer() {
    Object* p = un::Static(W.local);
    return un::Alive(p) ? p : nullptr;
}

Object* PlayerMovementOf(Object* player) {
    if (!player) return nullptr;
    Object* m = un::Static(W.movementInst);
    return un::Alive(m) ? m : nullptr;
}

Object* PlayerCameraObj() { return CameraObj(); }

}

namespace s1game {

using namespace schedule1;

bool Prepare(std::string& err) {
    if (!un::Resolve(err)) return false;
    W.player = il2::FindClass("Assembly-CSharp", "ScheduleOne.PlayerScripts", "Player");
    W.local = W.player ? un::F(W.player, "Local") : Fld{};
    W.list = W.player ? un::F(W.player, "PlayerList") : Fld{};
    if (!W.player || !W.local) {
        err = "the game's player was not found";
        return false;
    }
    W.movement = un::C("Assembly-CSharp", "ScheduleOne.PlayerScripts", "PlayerMovement");
    W.movementInst = W.movement ? un::F(W.movement, "instance") : Fld{};
    W.camera = un::C("Assembly-CSharp", "ScheduleOne.PlayerScripts", "PlayerCamera");
    if (W.camera) {
        W.cameraInst = un::F(W.camera, "instance");
        W.setCanLook = un::M(W.camera, "SetCanLook", 1);
        W.getCanLook = il2::Getter(W.camera, "CanLook");
        W.uiCount = un::M(W.camera, "get_ActiveUIElementCount", 0);
    }
    W.loadMgr = un::C("Assembly-CSharp", "ScheduleOne.Persistence", "LoadManager");
    if (W.loadMgr) {
        W.loadInst = un::F(W.loadMgr, "instance");
        W.loading = un::F(W.loadMgr, "<IsLoading>k__BackingField");
    }
    if (Class* finder = un::C("FishNet.Runtime", "FishNet", "InstanceFinder")) {
        W.isServer = il2::FindStaticMethod(finder, "get_IsServer", 0);
        W.isClient = il2::FindStaticMethod(finder, "get_IsClient", 0);
    }
    W.lobby = un::C("Assembly-CSharp", "ScheduleOne.Networking", "Lobby");
    W.lobbyPlayers = W.lobby ? un::M(W.lobby, "get_PlayerCount", 0) : nullptr;
    if (slots.empty()) {
        for (const Group* g : {&PlayerGroup(), &MoneyGroup(), &ProductionGroup(), &WorldGroup(), &VehicleGroup(), &WeaponGroup(),
                               &EspGroup(), &SpawnGroup(), &MapGroup(), &BaseGroup()}) {
            Slot sl;
            sl.g = g;
            std::string gerr;
            sl.ok = !g->resolve || g->resolve(gerr);
            if (!sl.ok) LOG("%s not available: %s", g->name, gerr.c_str());
            slots.push_back(sl);
        }
    }
    return true;
}

void Wire(core::Model& m, std::mutex& lock) {
    model = &m;
    modelLock = &lock;
    sliderDefaults.clear();
    for (Feature& f : m.features)
        if (f.kind == core::Kind::Slider) sliderDefaults[f.id] = f.def;
    auto none = [](Feature&) {};
    for (Feature& f : m.features) {
        const Group* owner = nullptr;
        for (Slot& sl : slots)
            if (sl.ok && sl.g->supported && sl.g->supported(f.id)) {
                owner = sl.g;
                break;
            }
        if (!f.page.empty()) {
            f.available = owner != nullptr;
            if (!owner) f.missing = "Not found in this version of the game";
            continue;
        }
        if (!owner) {
            f.available = false;
            f.missing = "Not found in this version of the game";
            continue;
        }
        f.available = true;
        if (f.kind == core::Kind::Action || f.kind == core::Kind::Input) {
            std::string id = f.id;
            f.apply = [id](Feature& row) {
                if (!inWorldFlag.load()) {
                    row.result = "Load a save first";
                    return;
                }
                std::lock_guard<std::mutex> g(qLock);
                if (queued.size() < 16) queued.push_back(id);
            };
        } else if (f.kind == core::Kind::Toggle && SpecFor(f.id)) {
            f.apply = [](Feature& row) { ToggleAsk(row); };
        } else {
            f.apply = none;
        }
    }
    for (Slot& sl : slots)
        if (sl.ok && sl.g->wire) sl.g->wire(m, lock);
}

bool Start(std::string& err) {
    Class* canvas = il2::FindClass("UnityEngine.UIModule", "UnityEngine", "Canvas");
    Method* m = canvas ? il2::FindStaticMethod(canvas, "SendWillRenderCanvases", 0) : nullptr;
    void* target = il2::MethodPointer(m);
    if (!target) {
        err = "could not find the game's frame function";
        return false;
    }
    if (MH_CreateHook(target, (void*)&HookTick, (void**)&oTick) != MH_OK || MH_EnableHook(target) != MH_OK) {
        err = "could not attach to the game's frame";
        return false;
    }
    tickTarget = target;
    hooked = true;
    LOG("attached to the game's frame");
    for (Slot& sl : slots) {
        if (!sl.ok || !sl.g->start) continue;
        std::string gerr;
        if (!sl.g->start(gerr)) LOG("%s could not attach some parts: %s", sl.g->name, gerr.c_str());
    }
    return true;
}

void RequestStop() {
    int expected = 0;
    stop.compare_exchange_strong(expected, hooked ? 1 : 2);
}

bool Stopped() { return stop.load() >= 2 && ticking.load() == 0; }

bool SafeToUnload() { return stop.load() == 2; }

void FinishBackup() {
    std::future<std::string> job;
    if (modelLock) {
        std::lock_guard<std::mutex> g(*modelLock);
        backupClosed = true;
        job = std::move(backupJob);
    }
    if (!job.valid()) return;
    LOG("waiting for the save backup to finish");
    job.wait();
}

bool Idle() { return inHook.load() == 0; }

std::vector<std::string> TakeNotes() {
    std::lock_guard<std::mutex> g(qLock);
    std::vector<std::string> out;
    out.swap(notes);
    return out;
}

void SetMenu(bool open, bool focused) {
    menuOpen = open;
    menuFocused = open && focused;
}

void SetGameWindow(void* hwnd) { gameWnd = hwnd; }

void SetFolder(const std::wstring& dir) { folder = dir; }

void SetAsker(Asker ask) { asker = std::move(ask); }

}
