#include "ingame/game.h"
#include "ingame/cheats.h"
#include "ingame/groups.h"
#include "ingame/hud.h"
#include "ingame/totf.h"
#include "ingame/log.h"
#include "ingame/unity.h"
#include "ui/icons.h"
#include "ui/menu.h"
#include "vr/gfx.h"
#include "vr/icons.h"
#include "vr/panel.h"
#include "vr/panel_ui.h"
#include "vr/quad.h"
#include "vr/sound.h"
#include "imgui.h"
#include "ui/ui.h"
#include <windows.h>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <unordered_map>

namespace tt {

struct Snap {
    std::unordered_map<std::string, bool> on;
    std::unordered_map<std::string, float> value;
};

namespace {

using core::Feature;
using core::Kind;

struct Group {
    const char* name;
    const char* label;
    bool (*resolve)();
    bool (*supported)(const std::string&);
    void (*tick)(const Ctx&);
    void (*release)(const Ctx&);
    void (*action)(const std::string&, const std::vector<std::string>&, const Ctx&);
    std::string (*result)(const std::string&, const std::vector<std::string>&);
};

const Group kGroups[] = {
    {"fight", "fight", ttfight::Resolve, ttfight::Supported, ttfight::Tick, ttfight::Release, ttfight::Action, ttfight::Result},
    {"defense", "defense", ttdef::Resolve, ttdef::Supported, ttdef::Tick, ttdef::Release, ttdef::Action, ttdef::Result},
    {"hit spam", "hit spam", ttspam::Resolve, ttspam::Supported, ttspam::Tick, ttspam::Release, ttspam::Action, ttspam::Result},
    {"world", "world", ttworld::Resolve, ttworld::Supported, ttworld::Tick, ttworld::Release, ttworld::Action, ttworld::Result},
    {"core", "core", ttcore::Resolve, ttcore::Supported, ttcore::Tick, ttcore::Release, ttcore::Action, ttcore::Result},
};

const char* const kPrefs[] = {"vr_sounds", "vr_haptics", "vr_ray"};
const int kMaxFaults = 25;
const float kBoardLift = 0.11f;

struct Slot {
    const Group* g = nullptr;
    bool ok = false;
    bool dropped = false;
    int faults = 0;
};

struct Job {
    std::string id;
    std::vector<std::string> inputs;
};

enum class Vr { Off, Waiting, Ready, Failed };

core::Model* model = nullptr;
std::mutex* modelLock = nullptr;
ui::Menu* menu = nullptr;
std::vector<Slot> slots;
std::vector<std::string> featureIds;
std::unordered_map<std::string, float> sliderDefaults;
std::vector<std::pair<std::string, std::string>> pendingOff;
Snap snap;
World world;

std::mutex qLock;
std::vector<Job> queued;
std::vector<std::string> notes;
std::string settingsNote;

std::atomic<int> stop{0};
std::atomic<int> ticking{0};
std::atomic<bool> subscribed{false};
std::atomic<bool> unloadWanted{false};
std::atomic<bool> pauseWait{false};
std::atomic<bool> allowOpen{true};
std::atomic<bool> steamButton{false};
bool hintSteam = false;
std::wstring folder;
uintptr_t delegateHandle = 0;
bool unsubscribed = false;
bool inside = false;
int stopAttempts = 0;
int drain = 0;
int lastFrame = -1;
int faults = 0;
const char* faultWhere = "the game update";
bool greeted = false;
bool wasReady = false, wasFight = false;
int fullRead = 0;
float lastRealtime = -1.0f;

Vr vr = Vr::Off;
int vrTries = 0;

int failDrain = -1;
int panelId = -1, hudId = -1;
un::Hold probe, panelTex, hudTex;
bool vrEvents = false;
std::atomic<bool> appAlone{false};
ImGuiContext* appCtx = nullptr;
ULONGLONG appLast = 0;
bool appFailed = false;
unsigned int appCode = 0;

un::Fn addWillRender("UnityEngine.Canvas", "add_willRenderCanvases", 1);
un::Fn removeWillRender("UnityEngine.Canvas", "remove_willRenderCanvases", 1);
un::Fn delegateForPointer("System.Runtime.InteropServices.Marshal", "GetDelegateForFunctionPointer", {"System.IntPtr", "System.Type"});
un::Fn issueEvent("UnityEngine.GL", "IssuePluginEvent", {"System.IntPtr", "System.Int32"});
un::Fn deviceType("UnityEngine.SystemInfo", "get_graphicsDeviceType", 0);
un::Fn colorSpace("UnityEngine.QualitySettings", "get_activeColorSpace", 0);
un::Fn texCtor("UnityEngine.Texture2D", ".ctor", {"System.Int32", "System.Int32"});
un::Fn texApply("UnityEngine.Texture2D", "Apply", 0);
un::Fn texNative("UnityEngine.Texture", "GetNativeTexturePtr", 0);
un::Fn setFlags("UnityEngine.Object", "set_hideFlags", 1);

std::atomic<bool> broken{false};
unsigned int faultCode = 0;
void* faultAddress = nullptr;
const char* stage = "";

int Filter(EXCEPTION_POINTERS* info) {
    faultCode = info && info->ExceptionRecord ? info->ExceptionRecord->ExceptionCode : 0;
    faultAddress = info && info->ExceptionRecord ? info->ExceptionRecord->ExceptionAddress : nullptr;
    return EXCEPTION_EXECUTE_HANDLER;
}

std::string FaultPlace() {
    HMODULE mod = nullptr;
    if (!faultAddress || !GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCWSTR)faultAddress, &mod) || !mod)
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

bool GuardSupported(const Group* g, const std::string* id) {
    __try {
        return g->supported(*id);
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

bool GuardAction(const Group* g, const Job* j, const Ctx* c) {
    __try {
        g->action(j->id, j->inputs, *c);
        return true;
    } __except (Filter(GetExceptionInformation())) {
        Faulted();
        return false;
    }
}

bool Owns(const Slot& sl, const std::string& id) {
    if (!sl.ok) return false;
    faultWhere = sl.g->name;
    bool yes = GuardSupported(sl.g, &id);
    faultWhere = "the game update";
    return yes;
}

const Slot* Owner(const std::string& id) {
    for (const Slot& sl : slots)
        if (Owns(sl, id)) return &sl;
    return nullptr;
}

bool IsPref(const std::string& id) {
    for (const char* p : kPrefs)
        if (id == p) return true;
    return false;
}

void ApplyOff() {
    for (const auto& [id, why] : pendingOff) {
        Feature* f = model->find(id);
        if (!f) continue;
        if (f->kind == Kind::Toggle) core::SetFeature(*model, *f, false);
        if (f->kind == Kind::Slider) core::SetValue(*model, *f, f->def);
        f->available = false;
        f->missing = why;
    }
    pendingOff.clear();
}

void TakeSnap() {
    if (!modelLock || !model) return;
    std::unique_lock<std::mutex> g(*modelLock, std::try_to_lock);
    if (!g.owns_lock()) return;
    if (!pendingOff.empty()) ApplyOff();
    model->inWorld = world.ready;
    for (const Feature& f : model->features) {
        bool live = f.available && !f.building;
        if (f.kind == Kind::Toggle) snap.on[f.id] = live && f.on;
        else if (f.kind == Kind::Slider) snap.value[f.id] = live ? f.value : f.def;
    }
}

Snap OffSnap() {
    Snap s;
    for (const auto& [id, on] : snap.on) s.on[id] = IsPref(id) ? on : false;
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
    c.handBusy = vrpanel::HandBusy();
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
        if (GuardRelease(sl.g, &c)) continue;
        ++sl.faults;
        LOG("%s could not switch everything off", sl.g->name);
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
    for (const std::string& id : featureIds) {
        if (broken) return;
        faultWhere = sl.g->name;
        bool mine = GuardSupported(sl.g, &id);
        if (mine) pendingOff.push_back({id, "Switched off after an error in the game"});
    }
    faultWhere = "the game update";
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

std::vector<Job> TakeQueued() {
    std::lock_guard<std::mutex> g(qLock);
    std::vector<Job> out;
    out.swap(queued);
    return out;
}

void RunActions(const std::vector<Job>& todo, const Ctx& c) {
    for (const Job& j : todo) {
        bool any = false;
        for (Slot& sl : slots) {
            if (broken) return;
            if (!Owns(sl, j.id)) continue;
            any = true;
            faultWhere = sl.g->name;
            if (!GuardAction(sl.g, &j, &c)) {
                ++sl.faults;
                LOG("%s: %s failed", sl.g->name, j.id.c_str());
            }
            faultWhere = "the game update";
        }
        if (!any) Note("That is not available right now");
    }
}

void DropFaulty(const Ctx& c) {
    for (Slot& sl : slots)
        if (!broken && sl.ok && sl.faults >= kMaxFaults) Drop(sl, c);
}

void Transitions(const Ctx& c) {
    if (wasReady && !world.ready) {
        LOG("the player is gone (loading or leaving)");
        ReleaseGroups(c);
    }
    if (world.fight != wasFight) LOG(world.fight ? "a round started" : "the round stopped");
    if (!wasReady && world.ready) LOG("player found");
    wasReady = world.ready;
    wasFight = world.fight;
}

bool SnapOn(const char* id, bool fallback) {
    auto it = snap.on.find(id);
    return it != snap.on.end() ? it->second : fallback;
}

std::string OpenButton(bool steam) { return steam ? "the left menu button" : "Y on the left controller"; }

std::vector<std::pair<std::string, std::string>> Controls(bool steam) {
    return {
        {steam ? "Left menu button" : "Left Y button", "Open or close this board"},
        {"Right glove", "Tap a button on the board"},
        {"Right trigger", "Press while pointing at the board"},
        {"Menu presses", "Never count as punches"},
    };
}

std::string HideHint(bool steam) { return "Press " + OpenButton(steam) + " to hide"; }

void ButtonTexts() {
    steamButton = world.steam;
    if (world.steam == hintSteam || !modelLock) return;
    std::unique_lock<std::mutex> g(*modelLock, std::try_to_lock);
    if (!g.owns_lock()) return;
    vrui::SetControls(Controls(world.steam), HideHint(world.steam));
    hintSteam = world.steam;
}

void MenuFrame(bool greet) {
    if (!modelLock || !model || !menu) return;
    std::lock_guard<std::mutex> g(*modelLock);
    if (greet && !greeted) {
        greeted = true;
        menu->Notify("Fathom loaded. Press " + OpenButton(steamButton.load()) + " to open the menu", ICON_CROSSHAIR);
    }
    std::vector<std::string> told;
    std::string note;
    {
        std::lock_guard<std::mutex> q(qLock);
        told.swap(notes);
        note.swap(settingsNote);
    }
    for (const std::string& n : told) menu->Notify(n, ICON_INFO);
    if (!note.empty()) menu->Notify(note, ICON_TRIANGLE_ALERT);
    menu->open = false;
    menu->uiScale = 1.6f;
    menu->Frame();
    allowOpen = menu->InGameAllowed();
    if (model->requestUnload) {
        model->requestUnload = false;
        unloadWanted = true;
    }
}

void HudBuild(int w, int h) {
    (void)w;
    (void)h;
    MenuFrame(true);
}

void VrRelease();

void VrFail(const std::string& why, bool d3d = false) {
    vr = Vr::Failed;
    LOG("the VR menu is not available: %s", why.c_str());
    Note(d3d ? "The VR menu needs the game to run with Direct3D 11, use the Fathom app" : "The VR menu could not start, use the Fathom app");
    VrRelease();
    if (!vrgfx::Stopped()) {
        vrEvents = true;
        failDrain = 0;
    } else {
        appAlone = true;
    }
}

void VrSetup() {
    if (vr == Vr::Failed || vr == Vr::Ready) return;
    if (vr == Vr::Off) {
        int type = deviceType.Val<int>(nullptr, {}, -1);
        if (type != 2) {
            LOG("the game draws with graphics API %d, not Direct3D 11", type);
            VrFail("the game does not run with Direct3D 11", true);
            return;
        }
        vr = Vr::Waiting;
    }
    stage = "starting the VR menu (camera)";
    if (!world.ready || !hud::Camera(world)) return;
    if (++vrTries > 600) {
        VrFail("the game's textures never became ready");
        return;
    }
    if (!vrgfx::Stopped() && panelId >= 0) {
        stage = "starting the VR menu (panel)";
        Object* pt = vrq::ExternalTexture(vrpanel::Config{}.texW, vrpanel::Config{}.texH, vrgfx::Srv(panelId));
        Object* ht = vrq::ExternalTexture(2048, 2048, vrgfx::Srv(hudId));
        if (!pt || !ht) {
            un::Destroy(pt);
            un::Destroy(ht);
            VrFail("the menu textures could not be shown");
            return;
        }
        panelTex.set(pt);
        hudTex.set(ht);
        int layer = hud::Layer(world);
        vrpanel::Config pc;
        pc.layer = layer;
        pc.target = panelId;
        pc.lift = kBoardLift;
        if (!vrpanel::Create(pc, pt)) {
            VrFail("the menu panel could not be built");
            return;
        }
        vrsound::Create();
        hud::SetTexture(ht, 2048, 2048);
        vr = Vr::Ready;
        LOG("VR menu ready");
        return;
    }
    if (!probe.held()) {
        stage = "starting the VR menu (test texture)";
        mono::Class* tc = un::Cls("UnityEngine.Texture2D");
        Object* t = tc ? mono::New(tc) : nullptr;
        bool ok = false;
        int two = 2;
        if (t) texCtor.Call(t, {&two, &two}, &ok);
        if (!ok || !un::Alive(t)) {
            VrFail("no test texture");
            return;
        }
        int flags = 52;
        setFlags.Call(t, {&flags});
        texApply.Call(t);
        probe.set(t);
        return;
    }
    stage = "starting the VR menu (game texture)";
    void* native = texNative.Val<void*>(probe.get(), {}, nullptr);
    if (!native) return;
    std::string err;
    bool linear = colorSpace.Val<int>(nullptr, {}, 0) == 1;
    static bool told = false;
    if (!told) {
        told = true;
        LOG("vr setup: game texture %p", native);
    }
    stage = "starting the VR menu (graphics device)";
    if (!vrgfx::Setup(native, linear, err)) {
        VrFail(err);
        return;
    }
    un::Destroy(probe.get());
    probe.reset();
    hudId = vrgfx::Add(2048, 2048, [](int w, int h) { HudBuild(w, h); });
    panelId = vrgfx::Add(vrpanel::Config{}.texW, vrpanel::Config{}.texH, [](int w, int h) { vrui::Draw(w, h); });
    if (panelId < 0 || hudId < 0) {
        VrFail("the menu textures could not be made");
        return;
    }
    vrEvents = true;
}

void VrTick(const Ctx& c) {
    if (vr != Vr::Ready) return;
    if (vrgfx::Failed()) {
        VrFail("the menu drawing stopped after an error");
        return;
    }
    if (!hud::Alive()) hud::SetTexture(hudTex.get(), 2048, 2048);
    vrpanel::Input in;
    const World& w = world;
    in.anchor = w.left.tr;
    in.anchorPose = {w.left.pos, w.left.rot, w.left.valid};
    in.anchorScale = w.left.tr ? un::LossyScale(w.left.tr).x : 1.0f;
    in.right = {w.right.pos, w.right.rot, w.right.valid};
    in.head = {w.headPos, w.headRot, w.headValid};
    in.finger = w.finger;
    in.fingerValid = w.fingerValid;
    in.trigger = w.rTrigger;
    in.toggle = w.lSecondary;
    in.allowOpen = allowOpen.load();
    in.ray = SnapOn("vr_ray", true);
    in.scale = w.scale;
    in.dt = c.dt;
    vrpanel::Feedback fb = vrpanel::Update(in);
    Haptics();
    bool sounds = SnapOn("vr_sounds", true), haptics = SnapOn("vr_haptics", true);
    if (fb.opened || fb.closed) {
        if (sounds) vrsound::Play(fb.opened ? vrsound::Cue::Open : vrsound::Cue::Close, 0.45f);
        if (haptics) Vibrate(true, 0.25f, 0.04f);
    }
    if (fb.refused) Note("The in-game menu is off. Use the Fathom app");
    int pressed = vrui::TakePresses();
    if (pressed > 0) {
        if (sounds) vrsound::Play(vrsound::Cue::Press, 0.5f);
        if (haptics) Vibrate(false, 0.35f, 0.03f);
    }
    hud::Toasts(w, c.dt);
}

void IssueEvent() {
    if (!vrEvents) return;
    if (failDrain >= 0) {
        if (vrgfx::Stopped()) {
            vrEvents = false;
            failDrain = -1;
            appAlone = true;
            return;
        }
        if (++failDrain == 3) vrgfx::Stop();
    }
    void* cb = vrgfx::Callback();
    int id = vrgfx::EventId();
    vrgfx::Queue(1);
    bool ok = false;
    issueEvent.Call(nullptr, {&cb, &id}, &ok);
    if (!ok) vrgfx::Queue(-1);
}

void VrRelease() {
    vrpanel::Destroy();
    vrsound::Destroy();
    hud::Destroy();
    vrq::DropShared();
    un::Destroy(panelTex.get());
    un::Destroy(hudTex.get());
    un::Destroy(probe.get());
    panelTex.reset();
    hudTex.reset();
    probe.reset();
}

void Tick(int frame) {
    (void)frame;
    stage = "settings";
    TakeSnap();
    bool full = ++fullRead >= 15;
    if (full) fullRead = 0;
    stage = full || !wasReady ? "reading the game (full)" : "reading the game";
    Read(world, full || !wasReady);
    ButtonTexts();
    std::vector<Job> todo = TakeQueued();
    stage = "frame timing";
    Ctx c = MakeCtx(snap, false);
    stage = "starting the VR menu";
    VrSetup();
    stage = "player changes";
    Transitions(c);
    if (broken) return;
    stage = "VR menu";
    VrTick(c);
    c.handBusy = vrpanel::HandBusy() || (world.rightGloveValid && vrpanel::Near(world.rightGlove, 0.14f * world.scale));
    if (broken) return;
    stage = "modules";
    TickGroups(c);
    if (broken) return;
    stage = "actions";
    RunActions(todo, c);
    if (broken) return;
    DropFaulty(c);
    if (broken) return;
    for (const std::string& m : un::TakeMissing()) LOG("not found in the game: %s", m.c_str());
    stage = "VR drawing event";
    IssueEvent();
    stage = "";
}

template <class F>
void Step(F&& fn) {
    if (broken) return;
    try {
        fn();
    } catch (...) {
        if (faults++ < 20) LOG("error while switching the modules off");
        CheckBroken();
    }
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

void StopFrame() {
    Snap off = OffSnap();
    Step([&] { Read(world, true); });
    Ctx c;
    Step([&] { c = MakeCtx(off, true); });
    Step([&] { ReleaseGroups(c); });
    Step([&] { VrRelease(); });
    Step([&] { tt::Forget(); });
}

void TickFrame() {
    int fc = un::FrameCount();
    if (fc >= 0 && fc == lastFrame) return;
    lastFrame = fc;
    Tick(fc);
}

void SafeTick() {
    __try {
        TickFrame();
    } __except (Filter(GetExceptionInformation())) {
        Faulted();
    }
}

void SafeStop() {
    __try {
        StopFrame();
    } __except (Filter(GetExceptionInformation())) {
        Faulted();
    }
}

void SafeIssue() {
    __try {
        IssueEvent();
    } __except (Filter(GetExceptionInformation())) {
        Faulted();
    }
}

bool SafeSettle() {
    __try {
        return ttworld::Settle();
    } __except (Filter(GetExceptionInformation())) {
        Faulted();
        return true;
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

size_t cleanStep = 0;
const size_t kVrParts = 8;

bool Cleaned() { return cleanStep >= slots.size() + kVrParts; }

Ctx CleanCtx(const Snap& s) {
    Ctx c;
    c.snap = &s;
    c.w = &world;
    c.stopping = true;
    c.now = GetTickCount64() / 1000.0;
    c.frame = lastFrame;
    return c;
}

void CleanVr(size_t part) {
    switch (part) {
    case 0: vrpanel::Destroy(); break;
    case 1: vrsound::Destroy(); break;
    case 2: hud::Destroy(); break;
    case 3: vrq::DropShared(); break;
    case 4:
        un::Destroy(panelTex.get());
        panelTex.reset();
        break;
    case 5:
        un::Destroy(hudTex.get());
        hudTex.reset();
        break;
    case 6:
        un::Destroy(probe.get());
        probe.reset();
        break;
    default:
        tt::Forget();
        LOG("modules switched off after the error, the menu now leaves the game alone");
        break;
    }
}

void CleanStep() {
    size_t step = cleanStep++;
    if (step >= slots.size()) {
        CleanVr(step - slots.size());
        return;
    }
    Slot& sl = slots[step];
    if (!sl.ok && !sl.dropped) return;
    Snap off = OffSnap();
    Ctx c = CleanCtx(off);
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

void ShowBroken() {
    static bool shown = false;
    if (shown || !modelLock || !model) return;
    std::unique_lock<std::mutex> g(*modelLock, std::try_to_lock);
    if (!g.owns_lock()) return;
    shown = true;
    for (Feature& f : model->features) {
        if (IsPref(f.id)) continue;
        f.available = false;
        f.missing = "Stopped after an error. Restart the game to use it again";
    }
}

void Detach() {
    unsubscribed = SafeUnsubscribe();
    if (unsubscribed) {
        stop = 2;
        LOG("modules switched off and detached from the game");
    } else if (++stopAttempts >= 5) {
        stop = 3;
        LOG("could not detach from the game");
    }
}

void __stdcall OnRender() {
    int st = stop.load();
    if (st == 2 || st == 3 || inside) return;
    if (broken.load()) {
        if (!Cleaned()) {
            inside = true;
            ticking.fetch_add(1);
            SafeClean();
            ticking.fetch_sub(1);
            inside = false;
        } else if (st != 0) {
            stop = 3;
        }
        ShowBroken();
        appAlone = true;
        return;
    }
    inside = true;
    ticking.fetch_add(1);
    if (st == 1) {
        SafeStop();
        drain = 0;
        stop = 4;
    } else if (st == 4) {
        ++drain;
        bool settled = SafeSettle();
        pauseWait = !settled;
        if (!vrEvents || vrgfx::Stopped()) {
            if (settled && !broken) Detach();
        } else {
            if (drain == 3) vrgfx::Stop();
            SafeIssue();
            if (drain > 600 && !broken) {
                LOG("the game stopped drawing, VR drawing could not be switched off cleanly");
                Detach();
            }
        }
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

float Ctx::value(const std::string& id, float fallback) const {
    if (!snap) return fallback;
    auto it = snap->value.find(id);
    return it != snap->value.end() ? it->second : fallback;
}

void Ctx::Note(const std::string& text) const { tt::Note(text); }

void Note(const std::string& text) {
    std::lock_guard<std::mutex> g(qLock);
    if (notes.size() < 32) notes.push_back(text);
}

const std::wstring& Folder() { return folder; }

}

namespace ttgame {

using namespace tt;

bool Prepare(std::string& err) {
    if (!un::Resolve(err)) return false;
    if (!tt::Resolve(err)) return false;
    for (const std::string& m : un::TakeMissing()) LOG("not found in the game: %s", m.c_str());
    if (!slots.empty()) return true;
    if (!addWillRender.ok() || !removeWillRender.ok() || !delegateForPointer.ok() || !issueEvent.ok()) {
        err = "the game's frame callbacks were not found";
        return false;
    }
    ResolveGroups();
    return true;
}

void Wire(core::Model& m, std::mutex& lock, ui::Menu* mn) {
    model = &m;
    modelLock = &lock;
    menu = mn;
    featureIds.clear();
    sliderDefaults.clear();
    snap = Snap{};
    auto none = [](Feature&) {};
    for (Feature& f : m.features) {
        featureIds.push_back(f.id);
        if (f.kind == Kind::Toggle) snap.on[f.id] = IsPref(f.id) ? f.on : false;
        if (f.kind == Kind::Slider) {
            sliderDefaults[f.id] = f.def;
            snap.value[f.id] = f.def;
        }
        if (IsPref(f.id)) {
            f.available = true;
            f.apply = none;
            continue;
        }
        const Slot* sl = Owner(f.id);
        f.available = sl != nullptr;
        if (!f.available) {
            f.missing = "Not found in this version of the game";
            continue;
        }
        if (f.kind == Kind::Action || f.kind == Kind::Input) {
            std::string id = f.id;
            const Group* g = sl->g;
            f.apply = [id, g](Feature& ff) {
                {
                    std::lock_guard<std::mutex> q(qLock);
                    if (queued.size() < 16) queued.push_back({id, ff.inputs});
                }
                ff.result = g->result ? g->result(id, ff.inputs) : std::string();
            };
        } else {
            f.apply = none;
        }
    }
    vrui::Hooks h;
    h.status = [](bool& good) { return hud::Status(good); };
    h.prefs = {kPrefs[0], kPrefs[1], kPrefs[2]};
    h.controls = Controls(hintSteam);
    h.hideHint = HideHint(hintSteam);
    vrui::Setup(&m, &lock, mn, std::move(h));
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

bool SafeToUnload() { return stop.load() == 2 && (!vrEvents || vrgfx::Stopped()); }

bool UnloadWanted() { return unloadWanted.load(); }

bool PausedUnload() { return pauseWait.load(); }

void SetFolder(const std::wstring& dir) { folder = dir; }

void SetSettingsNote(const std::string& note) {
    std::lock_guard<std::mutex> g(qLock);
    settingsNote = note;
}

void Note(const std::string& text) { tt::Note(text); }

void AppFrame() {
    if (!appCtx) {
        appCtx = ImGui::CreateContext();
        ImGui::SetCurrentContext(appCtx);
        ImGuiIO& io = ImGui::GetIO();
        io.IniFilename = nullptr;
        io.LogFilename = nullptr;
        io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures;
        io.DisplaySize = ImVec2(1280.0f, 832.0f);
        ui::LoadFonts();
        appLast = GetTickCount64();
        LOG("the Fathom app link keeps running without the VR menu");
    }
    ImGui::SetCurrentContext(appCtx);
    ULONGLONG now = GetTickCount64();
    ImGui::GetIO().DeltaTime = std::clamp((float)(now - appLast) / 1000.0f, 0.001f, 0.25f);
    appLast = now;
    ImGui::NewFrame();
    MenuFrame(false);
    ImGui::EndFrame();
}

bool SafeAppFrame() {
    __try {
        vrgfx::RunAlone(AppFrame);
        return true;
    } __except (appCode = GetExceptionCode(), EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

void DestroyApp() {
    ImGui::DestroyContext(appCtx);
    appCtx = nullptr;
}

void PumpApp(bool alone) {
    if (appFailed || (!alone && !appAlone.load()) || !menu) return;
    vrgfx::Retire();
    if (SafeAppFrame()) return;
    appFailed = true;
    LOG("the Fathom app link stopped after an error (code %08X)", appCode);
}

void DropApp() {
    if (!appCtx || appFailed) return;
    vrgfx::RunAlone(DestroyApp);
}

}
