#include "ingame/game.h"
#include "ingame/assets.h"
#include "ingame/esp.h"
#include "ingame/fusion.h"
#include "ingame/log.h"
#include "ingame/overlay.h"
#include "imgui.h"
#include "MinHook.h"
#include <windows.h>
#include <mmsystem.h>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdlib>
#include <deque>
#include <string>
#include <vector>

namespace fnaf1game {

namespace {

using core::Feature;

enum Oi {
    OiActive2 = 43,
    OiActive3 = 44,
    OiViewing = 49,
    OiFollow = 55,
    OiLeftDoor = 59,
    OiRightDoor = 60,
    OiButtonLeft = 62,
    OiLightLeft = 63,
    OiButtonRight = 66,
    OiLightRight = 67,
    OiFlipPanel = 68,
    OiFlipIt = 69,
    OiFlipDown = 73,
    OiCam1B = 76,
    OiCam4A = 85,
    OiCam4B = 86,
    OiPowerLeft = 104,
    OiUsage = 108,
    OiBonnie = 111,
    OiReadyLeft = 114,
    OiReadyRight = 115,
    OiGotLeft = 116,
    OiGotRight = 117,
    OiCrv = 119,
    OiChica = 120,
    OiTime = 123,
    OiPowerDown = 125,
    OiFox = 128,
    OiFreddy = 139,
    OiFreddyIn = 140,
    OiGolden = 146,
    OiLights = 147,
    OiActive28 = 148,
};

enum Tog { TPower, TDoors, TGod, TEsp, TCount };
const char* kToggleIds[TCount] = {"unlimited_power", "force_doors", "god_mode", "esp"};

enum class Who { None, Freddy, Bonnie, Chica, Foxy, Golden };

struct Value {
    int32_t type;
    int32_t pad;
    union {
        int32_t i;
        double d;
    };
};

struct RoomInfo {
    int oi;
    const char* name;
    int level;
};

const RoomInfo kRooms[] = {
    {75, "Show Stage, CAM 1A", 0},
    {76, "Dining Area, CAM 1B", 0},
    {95, "Pirate Cove, CAM 1C", 0},
    {77, "West Hall, CAM 2A", 0},
    {81, "West Hall Corner, CAM 2B", 1},
    {82, "Supply Closet, CAM 3", 1},
    {85, "East Hall, CAM 4A", 0},
    {86, "East Hall Corner, CAM 4B", 1},
    {89, "Backstage, CAM 5", 0},
    {91, "Kitchen, CAM 6", 0},
    {94, "Restrooms, CAM 7", 0},
    {OiReadyLeft, "At the left door", 2},
    {OiReadyRight, "At the right door", 2},
    {OiGotLeft, "In the office", 2},
    {OiGotRight, "In the office", 2},
    {OiFreddyIn, "In the office", 2},
};

const int kHidden[] = {OiLeftDoor, OiRightDoor, OiGolden, OiLights, OiActive28};
const int kHiddenCount = (int)(sizeof(kHidden) / sizeof(kHidden[0]));

struct Room {
    uint8_t* leftDoor = nullptr;
    uint8_t* rightDoor = nullptr;
    uint8_t* buttonLeft = nullptr;
    uint8_t* buttonRight = nullptr;
    uint8_t* lightLeft = nullptr;
    uint8_t* lightRight = nullptr;
    uint8_t* follow = nullptr;
    uint8_t* power = nullptr;
    uint8_t* time = nullptr;
    uint8_t* viewing = nullptr;
    uint8_t* crv = nullptr;
    uint8_t* active2 = nullptr;
    uint8_t* active3 = nullptr;
    uint8_t* bonnie = nullptr;
    uint8_t* chica = nullptr;
    uint8_t* freddy = nullptr;
    uint8_t* fox = nullptr;
    uint8_t* golden = nullptr;
    uint8_t* powerDown = nullptr;
    uint8_t* flipIt = nullptr;
    int view = 0;
    bool out = false;
};

struct DoorSave {
    bool leftOpen = true, rightOpen = true;
    int lightLeft = 0, lightRight = 0;
    int knocks = 0;
};

struct Scare {
    Who who = Who::None;
    bool playing = false;
    ULONGLONG started = 0;
    int savedForced = 0;
    bool shown[kHiddenCount] = {};
};

using LoopFn = int(__cdecl*)();
using CounterFn = void(__fastcall*)(uint8_t*, Value*);
using ActFn = void(__cdecl*)(uint8_t*);

core::Model* model = nullptr;
std::mutex* modelLock = nullptr;
Feature* tog[TCount] = {};
std::vector<Feature*> actionFeatures;

std::mutex qLock;
std::deque<std::string> queued;
std::vector<std::string> notes;

std::atomic<int> stop{0};
std::atomic<int> ticking{0};
std::atomic<bool> hooked{false};
std::atomic<bool> unhooked{false};
std::atomic<bool> menuOpen{false};
std::atomic<bool> tabletUp{false};
std::atomic<bool> wrongGame{false};
std::atomic<ULONGLONG> goldenUntil{0};

bool on[TCount] = {};
bool wasOffice = false;
int availState = -1;
bool doorsHeld = false;
bool knockPending = false;
DoorSave doorSave;
Scare scare;
bool espShown = false;
bool powerOutNoted = false;
ULONGLONG noteAt[6] = {};

std::vector<uint8_t> screamWav, goldenWav;
assets::Picture face;
uint64_t faceTex = 0;
bool faceTried = false;

LoopFn origLoop = nullptr;
CounterFn origCounter = nullptr;
ActFn origNextFrame = nullptr;
ActFn origJump = nullptr;
ActFn origForceAnim = nullptr;
ActFn origPlaySample = nullptr;
std::vector<void*> created;

void Note(const std::string& text) {
    std::lock_guard<std::mutex> g(qLock);
    if (notes.size() < 32) notes.push_back(text);
}

void NoteEvery(int slot, const std::string& text) {
    ULONGLONG now = GetTickCount64();
    if (noteAt[slot] && now - noteAt[slot] < 8000) return;
    noteAt[slot] = now;
    Note(text);
}

void Push(const std::string& id) {
    std::lock_guard<std::mutex> g(qLock);
    if (queued.size() < 16) queued.push_back(id);
}

bool Active() { return hooked.load() && stop.load() == 0; }

bool InOffice() { return fusion::IndexOf(OiPowerLeft) >= 0 && fusion::IndexOf(OiTime) >= 0 && fusion::IndexOf(OiLeftDoor) >= 0; }

bool Near(uint8_t* a, uint8_t* b) {
    if (!a || !b) return false;
    return std::abs(fusion::X(a) - fusion::X(b)) <= 2 && std::abs(fusion::Y(a) - fusion::Y(b)) <= 2;
}

bool OnMarker(uint8_t* obj, int marker) { return Near(obj, fusion::First(marker)); }

void SetAnim(uint8_t* obj, int anim) {
    if (obj) fusion::Force(obj, anim + 1);
}

void SetAltIf(uint8_t* obj, int i, int v) {
    if (obj && fusion::Alt(obj, i) != v) fusion::SetAlt(obj, i, v);
}

bool OurAnim() { return scare.playing && scare.who != Who::Golden; }

bool ScareAnim(int a) { return a == 35 || a == 44 || a == 52 || a == 65; }

bool LitAnim(int a) { return a == 0 || a == 18 || a == 19 || a == 34 || a == 43; }

int AnimFor(Who w) {
    switch (w) {
    case Who::Freddy: return 65;
    case Who::Bonnie: return 35;
    case Who::Chica: return 44;
    case Who::Foxy: return 52;
    default: return 0;
    }
}

const char* NameOf(Who w) {
    switch (w) {
    case Who::Freddy: return "Freddy";
    case Who::Bonnie: return "Bonnie";
    case Who::Chica: return "Chica";
    case Who::Foxy: return "Foxy";
    case Who::Golden: return "Golden Freddy";
    default: return "";
    }
}

Who WhoOf(const std::string& id) {
    if (id == "scare_freddy") return Who::Freddy;
    if (id == "scare_bonnie") return Who::Bonnie;
    if (id == "scare_chica") return Who::Chica;
    if (id == "scare_foxy") return Who::Foxy;
    if (id == "scare_golden") return Who::Golden;
    return Who::None;
}

bool Gather(Room& r) {
    r.leftDoor = fusion::First(OiLeftDoor);
    r.rightDoor = fusion::First(OiRightDoor);
    r.buttonLeft = fusion::First(OiButtonLeft);
    r.buttonRight = fusion::First(OiButtonRight);
    r.lightLeft = fusion::First(OiLightLeft);
    r.lightRight = fusion::First(OiLightRight);
    r.follow = fusion::First(OiFollow);
    r.power = fusion::First(OiPowerLeft);
    r.time = fusion::First(OiTime);
    r.viewing = fusion::First(OiViewing);
    r.crv = fusion::First(OiCrv);
    r.active2 = fusion::First(OiActive2);
    r.active3 = fusion::First(OiActive3);
    r.bonnie = fusion::First(OiBonnie);
    r.chica = fusion::First(OiChica);
    r.freddy = fusion::First(OiFreddy);
    r.fox = fusion::First(OiFox);
    r.golden = fusion::First(OiGolden);
    r.powerDown = fusion::First(OiPowerDown);
    r.flipIt = fusion::First(OiFlipIt);
    uint8_t* need[] = {r.leftDoor, r.rightDoor, r.buttonLeft, r.buttonRight, r.lightLeft, r.lightRight, r.follow,
                       r.power,    r.time,      r.viewing,    r.crv,         r.active2,   r.active3,    r.bonnie,
                       r.chica,    r.freddy,    r.fox,        r.powerDown,   r.flipIt};
    for (uint8_t* p : need)
        if (!p) return false;
    r.view = fusion::Counter(r.viewing);
    r.out = fusion::Counter(r.powerDown) != 0;
    return true;
}

void TakeSnap(bool office, bool out) {
    if (!modelLock) return;
    std::unique_lock<std::mutex> g(*modelLock, std::try_to_lock);
    if (!g.owns_lock()) return;
    for (int i = 0; i < TCount; ++i) {
        Feature* f = tog[i];
        on[i] = f && f->available && !f->building && f->on;
    }
    int state = office ? (out ? 2 : 1) : 0;
    if (state == availState) return;
    availState = state;
    for (Feature* f : actionFeatures) {
        if (state == 0) {
            f->available = false;
            f->missing = "Only works during a night";
        } else if (state == 2 && f->id == "add_power") {
            f->available = false;
            f->missing = "The power is out for the rest of this night";
        } else if (state == 2 && f->id != "skip_night" && f->id != "scare_golden") {
            f->available = false;
            f->missing = "Can't play while the power is out";
        } else {
            f->available = true;
        }
    }
}

void ShowDoors(Room& r) {
    if (!fusion::Visible(r.leftDoor)) fusion::SetVisible(r.leftDoor, true);
    if (!fusion::Visible(r.rightDoor)) fusion::SetVisible(r.rightDoor, true);
}

void FixFlip(Room& r) {
    if (fusion::Counter(r.flipIt) != 1) return;
    if (fusion::IndexOf(OiFlipPanel) < 0 || fusion::IndexOf(OiFlipDown) < 0) return;
    if (fusion::First(OiFlipPanel) || fusion::First(OiFlipDown)) return;
    fusion::SetCounter(r.flipIt, 0);
}

bool DoorOpen(uint8_t* door) {
    int a = fusion::Alt(door, 0);
    return a == 0 || a == 4;
}

void HoldDoor(uint8_t* door, bool snap) {
    int a = fusion::Alt(door, 0);
    if (a == 2 || (a == 1 && !snap)) return;
    if (a == 0 && !snap) {
        fusion::SetAlt(door, 0, 1);
        SetAnim(door, 12);
    } else {
        fusion::SetAlt(door, 0, 2);
        SetAnim(door, 13);
    }
}

void ReleaseDoor(uint8_t* door, uint8_t* button, bool open) {
    if (!open) {
        SetAltIf(button, 0, 1);
        return;
    }
    int a = fusion::Alt(door, 0);
    if (a == 1 || a == 2) {
        fusion::SetAlt(door, 0, 4);
        SetAnim(door, 14);
    }
    SetAltIf(button, 0, 0);
}

int DoorCost(uint8_t* door) {
    int a = fusion::Alt(door, 0);
    return a == 2 || a == 4 ? 1 : 0;
}

void RestoreDoors(Room& r) {
    int lightLeft = r.out ? 0 : doorSave.lightLeft;
    int lightRight = r.out ? 0 : doorSave.lightRight;
    ReleaseDoor(r.leftDoor, r.buttonLeft, doorSave.leftOpen || r.out);
    ReleaseDoor(r.rightDoor, r.buttonRight, doorSave.rightOpen || r.out);
    SetAltIf(r.lightLeft, 0, lightLeft);
    SetAltIf(r.lightRight, 0, lightRight);
    SetAltIf(r.follow, 1, DoorCost(r.leftDoor));
    SetAltIf(r.follow, 2, DoorCost(r.rightDoor));
    SetAltIf(r.follow, 3, lightLeft);
    SetAltIf(r.follow, 4, lightRight);
}

void Doors(Room& r) {
    bool want = on[TDoors];
    if (want && !doorsHeld) {
        doorSave.leftOpen = DoorOpen(r.leftDoor);
        doorSave.rightOpen = DoorOpen(r.rightDoor);
        doorSave.lightLeft = fusion::Alt(r.lightLeft, 0) != 0 ? 1 : 0;
        doorSave.lightRight = fusion::Alt(r.lightRight, 0) != 0 ? 1 : 0;
        doorSave.knocks = fusion::Alt(r.chica, 15);
        doorsHeld = true;
    }
    if (!want) {
        if (doorsHeld) RestoreDoors(r);
        doorsHeld = false;
        return;
    }
    HoldDoor(r.leftDoor, r.view != 0);
    HoldDoor(r.rightDoor, r.view != 0);
    SetAltIf(r.buttonLeft, 0, 1);
    SetAltIf(r.buttonRight, 0, 1);
    SetAltIf(r.lightLeft, 0, 1);
    SetAltIf(r.lightRight, 0, 1);
    for (int i = 1; i <= 4; ++i) SetAltIf(r.follow, i, 0);
    SetAltIf(r.chica, 15, doorSave.knocks);
}

bool SendTo(uint8_t* obj, int marker, int dx) {
    uint8_t* m = fusion::First(marker);
    if (!m) return false;
    return fusion::Move(obj, fusion::X(m) + dx, fusion::Y(m));
}

void God(Room& r) {
    if (!on[TGod]) return;
    bool cleaned = false;
    if (OnMarker(r.bonnie, OiGotLeft) && SendTo(r.bonnie, OiCam1B, 0)) {
        cleaned = true;
        NoteEvery(0, "God mode sent Bonnie out of the office");
    }
    if (OnMarker(r.chica, OiGotRight) && SendTo(r.chica, OiCam4A, 1)) {
        cleaned = true;
        NoteEvery(1, "God mode sent Chica out of the office");
    }
    if (OnMarker(r.freddy, OiFreddyIn) && SendTo(r.freddy, OiCam4A, 0)) {
        SetAltIf(r.freddy, 12, 0);
        SetAltIf(r.freddy, 13, 0);
        cleaned = true;
        NoteEvery(2, "God mode sent Freddy out of the office");
    }
    if (fusion::Alt(r.freddy, 6) != 0) {
        fusion::SetAlt(r.freddy, 6, 0);
        cleaned = true;
    }
    if (fusion::Counter(r.fox) == 5 && fusion::Alt(r.leftDoor, 0) != 2) {
        fusion::SetCounter(r.fox, 0);
        cleaned = true;
        NoteEvery(3, "God mode sent Foxy back to Pirate Cove");
    }
    if (fusion::Alt(r.chica, 14) != 0) {
        fusion::SetAlt(r.chica, 14, 0);
        cleaned = true;
    }
    int crv = fusion::Counter(r.crv);
    if (crv == 2 || crv == 4) {
        fusion::SetCounter(r.crv, 0);
        cleaned = true;
    }
    if (fusion::Alt(r.active2, 2) > 0 || fusion::Alt(r.active2, 3) > 0) {
        fusion::SetAlt(r.active2, 2, 0);
        fusion::SetAlt(r.active2, 3, 0);
        cleaned = true;
    }
    if (r.golden && fusion::Alt(r.golden, 1) >= 200) {
        if (fusion::Visible(r.golden)) fusion::SetVisible(r.golden, false);
        fusion::SetAlt(r.golden, 0, 0);
        fusion::SetAlt(r.golden, 1, 0);
        NoteEvery(4, "God mode made Golden Freddy go away");
    }
    if (!OurAnim() && ScareAnim(fusion::Anim(r.active3))) {
        SetAnim(r.active3, 0);
        cleaned = true;
    }
    if (r.out) {
        SetAltIf(r.active2, 6, 0);
        SetAltIf(r.active2, 5, 2);
        SetAltIf(r.active2, 8, 0);
        if (!powerOutNoted) {
            powerOutNoted = true;
            Note("The power ran out. God mode keeps you safe in the dark until 6 AM");
        }
    }
    if (cleaned && r.view == 0) ShowDoors(r);
    FixFlip(r);
}

void EndScare(Room* r) {
    if (scare.who == Who::Golden) {
        PlaySoundW(nullptr, nullptr, 0);
        goldenUntil = 0;
    } else if (scare.playing && r) {
        PlaySoundW(nullptr, nullptr, 0);
        fusion::Force(r->active3, scare.savedForced);
        if (r->view == 0) {
            for (int i = 0; i < kHiddenCount; ++i) {
                uint8_t* o = fusion::First(kHidden[i]);
                if (o && scare.shown[i] && !fusion::Visible(o)) fusion::SetVisible(o, true);
            }
        }
        FixFlip(*r);
    }
    scare = Scare{};
}

void AbortScare() {
    PlaySoundW(nullptr, nullptr, 0);
    scare = Scare{};
}

bool Danger(Room& r) {
    int crv = fusion::Counter(r.crv);
    return fusion::Counter(r.fox) >= 4 || crv == 2 || crv == 4 || fusion::Alt(r.active2, 2) > 0 || fusion::Alt(r.active2, 3) > 0 ||
           OnMarker(r.freddy, OiFreddyIn) || fusion::Alt(r.freddy, 6) != 0 || fusion::Alt(r.chica, 14) != 0 ||
           ScareAnim(fusion::Anim(r.active3));
}

void StartScare(Room& r) {
    ULONGLONG now = GetTickCount64();
    if (scare.who == Who::Golden) {
        if (!goldenWav.empty()) PlaySoundW((LPCWSTR)goldenWav.data(), nullptr, SND_MEMORY | SND_ASYNC | SND_NODEFAULT);
        goldenUntil = now + 1600;
    } else {
        scare.savedForced = fusion::Forced(r.active3);
        for (int i = 0; i < kHiddenCount; ++i) {
            uint8_t* o = fusion::First(kHidden[i]);
            scare.shown[i] = o && fusion::Visible(o);
        }
        SetAnim(r.active3, AnimFor(scare.who));
        if (!screamWav.empty()) PlaySoundW((LPCWSTR)screamWav.data(), nullptr, SND_MEMORY | SND_ASYNC | SND_NODEFAULT);
    }
    scare.playing = true;
    scare.started = now;
}

void ScareStep(Room& r) {
    if (scare.who == Who::None) return;
    bool golden = scare.who == Who::Golden;
    if (!scare.playing) {
        if (!golden && r.out) {
            Note(std::string(NameOf(scare.who)) + "'s jumpscare was cancelled because the power ran out");
            scare = Scare{};
            return;
        }
        if (menuOpen.load()) return;
        if (!golden && (r.view != 0 || fusion::Counter(r.flipIt) != 0 || Danger(r))) return;
        StartScare(r);
        return;
    }
    if (!golden) {
        if (r.view != 0 || r.out) {
            EndScare(&r);
            return;
        }
        int want = AnimFor(scare.who);
        if (fusion::Anim(r.active3) != want) SetAnim(r.active3, want);
        FixFlip(r);
    }
    ULONGLONG length = golden ? 1600 : 2000;
    if (GetTickCount64() - scare.started >= length) EndScare(&r);
}

void AddPower(Room& r, int pct) {
    if (r.out) {
        Note("The power is out for the rest of this night, so it can't be added");
        return;
    }
    int cur = fusion::Counter(r.power);
    if (cur >= 999) {
        Note("Power is already full");
        return;
    }
    int next = std::min(999, cur + std::clamp(pct, 0, 100) * 10);
    fusion::SetCounter(r.power, next);
}

void RunQueue(Room* r) {
    std::deque<std::string> q;
    {
        std::lock_guard<std::mutex> g(qLock);
        q.swap(queued);
    }
    for (const std::string& id : q) {
        if (!r) {
            Note("Start a night first");
            continue;
        }
        if (id.rfind("add_power:", 0) == 0) {
            AddPower(*r, atoi(id.c_str() + 10));
        } else if (id == "skip_night") {
            fusion::SetCounter(r->time, 6);
            LOG("skip night");
        } else {
            Who w = WhoOf(id);
            if (w == Who::None) continue;
            if (scare.playing) {
                Note("Wait for the jumpscare that is playing to finish");
                continue;
            }
            if (w != Who::Golden && r->out) {
                Note("Jumpscares can't play while the power is out");
                continue;
            }
            scare = Scare{};
            scare.who = w;
        }
    }
}

void EnterOffice() {
    doorsHeld = false;
    knockPending = false;
    scare = Scare{};
    goldenUntil = 0;
    powerOutNoted = false;
    LOG("night started");
}

void LeaveOffice() {
    if (scare.who != Who::None) PlaySoundW(nullptr, nullptr, 0);
    doorsHeld = false;
    knockPending = false;
    scare = Scare{};
    goldenUntil = 0;
    if (espShown) esp::Clear();
    espShown = false;
}

void DisableOwnHooks() {
    for (void* t : created) MH_QueueDisableHook(t);
    unhooked = MH_ApplyQueued() == MH_OK;
}

void Pause(const char* where) {
    int expected = 0;
    if (stop.compare_exchange_strong(expected, 1)) {
        LOG("error %s a game tick, cheats switched off", where);
        Note("Fathom hit a problem and switched its cheats off. Unload and inject again to retry");
    }
}

void Cleanup() {
    if (wasOffice && InOffice()) {
        Room r;
        if (Gather(r)) {
            if (doorsHeld) RestoreDoors(r);
            if (scare.who != Who::None) EndScare(&r);
        }
    }
    PlaySoundW(nullptr, nullptr, 0);
    doorsHeld = false;
    knockPending = false;
    scare = Scare{};
    goldenUntil = 0;
    esp::Clear();
    espShown = false;
    wasOffice = false;
}

void Pre() {
    int s = stop.load();
    if (s >= 2) return;
    if (s == 1) {
        try {
            Cleanup();
        } catch (...) {
            LOG("error while switching the cheats off");
        }
        DisableOwnHooks();
        stop = 2;
        LOG("cheats switched off");
        return;
    }
    knockPending = false;
    bool office = InOffice();
    Room r;
    bool ok = office && Gather(r);
    TakeSnap(office, ok && r.out);
    if (!office) {
        if (wasOffice) LeaveOffice();
        wasOffice = false;
        tabletUp = false;
        RunQueue(nullptr);
        return;
    }
    if (!ok) return;
    if (!wasOffice) EnterOffice();
    wasOffice = true;
    tabletUp = r.view > 0;
    RunQueue(&r);
    Doors(r);
    God(r);
    ScareStep(r);
}

std::string FoxyPlace(int progress, int& level, std::string& warn) {
    switch (progress) {
    case 0: return "Pirate Cove, CAM 1C, behind the curtain";
    case 1: return "Pirate Cove, CAM 1C, peeking out";
    case 2:
        level = 1;
        return "Pirate Cove, CAM 1C, stepping out";
    case 3:
        level = 1;
        return "Out of Pirate Cove";
    case 4:
        level = 2;
        warn = "Foxy is running to the left door";
        return "Running down the West Hall";
    default:
        level = 2;
        warn = "Foxy is at the left door";
        return "At the left door";
    }
}

void AddRow(esp::Panel& p, std::vector<std::string>& warns, const char* name, uint8_t* obj, bool freddy = false) {
    const RoomInfo* best = nullptr;
    long long bestD = 0;
    for (const RoomInfo& ri : kRooms) {
        uint8_t* m = fusion::First(ri.oi);
        if (!m) continue;
        long long dx = fusion::X(obj) - fusion::X(m), dy = fusion::Y(obj) - fusion::Y(m);
        long long d = dx * dx + dy * dy;
        if (!best || d < bestD) {
            best = &ri;
            bestD = d;
        }
    }
    esp::Row row;
    row.name = name;
    if (!best || bestD > 48 * 48) {
        row.place = "Moving";
    } else {
        row.place = best->name;
        row.level = best->level;
        if (freddy && best->oi == OiCam4B) {
            row.place = "East Hall Corner, CAM 4B, outside your right door";
            row.level = 2;
            warns.push_back("Freddy is outside the right door");
        } else if (best->level >= 2) {
            std::string where = best->oi == OiReadyLeft ? "at the left door" : best->oi == OiReadyRight ? "at the right door" : "in the office";
            warns.push_back(std::string(name) + " is " + where);
        }
    }
    p.rows.push_back(std::move(row));
}

void Post() {
    if (!wasOffice || stop.load() != 0) return;
    if (!on[TEsp]) {
        if (espShown) esp::Clear();
        espShown = false;
        return;
    }
    if (!InOffice()) return;
    Room r;
    if (!Gather(r)) return;
    esp::Panel p;
    p.on = true;
    std::vector<std::string> warns;
    AddRow(p, warns, "Freddy", r.freddy, true);
    AddRow(p, warns, "Bonnie", r.bonnie);
    AddRow(p, warns, "Chica", r.chica);
    esp::Row fox;
    fox.name = "Foxy";
    std::string foxWarn;
    fox.place = FoxyPlace(fusion::Counter(r.fox), fox.level, foxWarn);
    if (!foxWarn.empty()) warns.push_back(foxWarn);
    p.rows.push_back(std::move(fox));
    if (r.golden) {
        int state = fusion::Alt(r.golden, 0);
        bool seen = fusion::Visible(r.golden);
        if (seen || state > 0) {
            esp::Row g;
            g.name = "Golden Freddy";
            if (seen) {
                g.place = "In the office";
                g.level = 2;
                warns.push_back("Golden Freddy is in the office");
            } else if (state >= 2) {
                g.place = "In the office when the tablet goes down";
                g.level = 1;
            } else {
                g.place = "Poster on CAM 2B";
                g.level = 1;
            }
            p.rows.push_back(std::move(g));
        }
    }
    for (size_t i = 0; i < warns.size(); ++i) {
        if (i) p.warning += "  \xC2\xB7  ";
        p.warning += warns[i];
    }
    esp::Publish(std::move(p));
    espShown = true;
}

struct Ticking {
    Ticking() { ticking.fetch_add(1); }
    ~Ticking() { ticking.fetch_sub(1); }
    Ticking(const Ticking&) = delete;
    Ticking& operator=(const Ticking&) = delete;
};

int __cdecl HookLoop() {
    Ticking tick;
    int before = fusion::Loops();
    try {
        Pre();
    } catch (...) {
        Pause("before");
    }
    int r = origLoop();
    if (r == 0 && stop.load() == 0 && fusion::Loops() != before) {
        try {
            Post();
        } catch (...) {
            Pause("after");
        }
    }
    return r;
}

int CounterRule(uint8_t* obj, Value* v, int& value) {
    if (!Active() || !obj || !v) return 0;
    int oi = fusion::OiOf(obj);
    if (oi != OiPowerLeft && oi != OiUsage && oi != OiFox) return 0;
    if (!InOffice()) return 0;
    double next = v->type == 2 ? v->d : (double)v->i;
    bool held = on[TDoors] && doorsHeld;
    if (oi == OiPowerLeft) {
        if (next >= (double)fusion::Counter(obj)) return 0;
        if (on[TPower]) return 1;
        if (held && knockPending) {
            knockPending = false;
            return 1;
        }
        return 0;
    }
    if (oi == OiUsage) {
        if (!held) return 0;
        uint8_t* follow = fusion::First(OiFollow);
        value = 1 + (follow ? fusion::Alt(follow, 0) : 0);
        return 2;
    }
    if (held && fusion::Counter(obj) == 5 && next < 5) knockPending = true;
    if (on[TGod]) {
        uint8_t* door = fusion::First(OiLeftDoor);
        if (next >= 5 && door && fusion::Alt(door, 0) != 2) {
            NoteEvery(3, "God mode sent Foxy back to Pirate Cove");
            value = 0;
            return 2;
        }
    }
    return 0;
}

void __fastcall HookCounter(uint8_t* obj, Value* v) {
    int rule = 0, value = 0;
    try {
        rule = CounterRule(obj, v, value);
    } catch (...) {
        rule = 0;
    }
    if (rule == 1) return;
    if (rule == 2) {
        Value own{};
        own.type = 0;
        own.i = value;
        origCounter(obj, &own);
        return;
    }
    origCounter(obj, v);
}

bool GodHere() { return on[TGod] && InOffice(); }

bool OurAnimShowing() {
    if (!OurAnim() || !InOffice()) return false;
    uint8_t* a3 = fusion::First(OiActive3);
    return a3 && fusion::Anim(a3) == AnimFor(scare.who);
}

bool NextFrameRule() { return Active() && GodHere(); }

void __cdecl HookNextFrame(uint8_t* act) {
    bool block = false;
    try {
        block = NextFrameRule();
    } catch (...) {
        block = false;
    }
    if (!block) origNextFrame(act);
}

bool JumpRule(uint8_t* act) {
    if (!Active() || !act || *(uint16_t*)(act + 0x10) != 0x1A) return false;
    int handle = *(int16_t*)(act + 0x12);
    if (handle != 1 && handle != 2 && handle != 14) return false;
    if (GodHere()) return true;
    return handle == 1 && OurAnimShowing();
}

void __cdecl HookJump(uint8_t* act) {
    bool block = false;
    try {
        block = JumpRule(act);
    } catch (...) {
        block = false;
    }
    if (!block) origJump(act);
}

int SideAnim() {
    uint8_t* follow = fusion::First(OiFollow);
    if (follow && fusion::X(follow) < 800) return OnMarker(fusion::First(OiBonnie), OiReadyLeft) ? 34 : 18;
    return OnMarker(fusion::First(OiChica), OiReadyRight) ? 43 : 19;
}

int AnimRule(uint8_t* act) {
    if (!Active() || !act || *(uint16_t*)(act + 0x10) != 10) return -1;
    int index = *(int16_t*)(act + 8);
    if (index < 0 || fusion::OiAt(index) != OiActive3 || !InOffice()) return -1;
    int anim = *(int16_t*)(act + 0x12);
    if (on[TGod] && ScareAnim(anim)) return -2;
    uint8_t* viewing = fusion::First(OiViewing);
    bool tabletDown = viewing && fusion::Counter(viewing) == 0;
    if (OurAnim()) {
        if (tabletDown && !ScareAnim(anim)) return -2;
        AbortScare();
        return -1;
    }
    if (!on[TDoors] || !doorsHeld || !LitAnim(anim) || !tabletDown) return -1;
    uint8_t* out = fusion::First(OiPowerDown);
    if (!out || fusion::Counter(out) != 0) return -1;
    int want = SideAnim();
    return want != anim ? want : -1;
}

void __cdecl HookForceAnim(uint8_t* act) {
    int rule = -1;
    try {
        rule = AnimRule(act);
    } catch (...) {
        rule = -1;
    }
    if (rule == -2) return;
    if (rule >= 0) {
        int16_t saved = *(int16_t*)(act + 0x12);
        *(int16_t*)(act + 0x12) = (int16_t)rule;
        origForceAnim(act);
        *(int16_t*)(act + 0x12) = saved;
        return;
    }
    origForceAnim(act);
}

bool SampleRule(uint8_t* act) {
    if (!Active() || !act || *(int16_t*)(act + 0x12) != 15) return false;
    return GodHere() || OurAnimShowing();
}

void __cdecl HookPlaySample(uint8_t* act) {
    bool block = false;
    try {
        block = SampleRule(act);
    } catch (...) {
        block = false;
    }
    if (!block) origPlaySample(act);
}

bool Hook(fusion::Fn fn, void* detour, void** original) {
    void* target = fusion::Address(fn);
    if (!target) return false;
    if (MH_CreateHook(target, detour, original) != MH_OK) return false;
    created.push_back(target);
    return true;
}

void RemoveHooks() {
    for (void* t : created) MH_RemoveHook(t);
    created.clear();
}

void LoadAssets() {
    wchar_t path[MAX_PATH] = {};
    GetModuleFileNameW(nullptr, path, MAX_PATH);
    std::wstring exe(path);
    std::string err;
    if (!assets::Sound(exe, assets::Id::Scream, screamWav, err)) LOG("scream sound not loaded: %s", err.c_str());
    if (!assets::Sound(exe, assets::Id::GoldenScream, goldenWav, err)) LOG("Golden Freddy sound not loaded: %s", err.c_str());
    if (!assets::Face(exe, face, err)) LOG("Golden Freddy picture not loaded: %s", err.c_str());
}

void AddPowerPressed(Feature& f) {
    std::string s = f.inputs.empty() ? std::string() : f.inputs[0];
    int n = 0;
    bool digits = false;
    for (char c : s) {
        if (c == ' ') continue;
        if (c < '0' || c > '9') {
            f.result = "Use whole numbers only";
            return;
        }
        digits = true;
        n = std::min(n * 10 + (c - '0'), 1000);
    }
    if (!digits) {
        f.result = "Type how many percent to add first";
        return;
    }
    if (n <= 0) {
        f.result = "Type a number above 0";
        return;
    }
    n = std::min(n, 100);
    Push("add_power:" + std::to_string(n));
    f.result = "Adding " + std::to_string(n) + "% power";
}

void ScarePressed(Feature& f, const std::string& id) {
    Push(id);
    Who w = WhoOf(id);
    bool menu = menuOpen.load();
    bool tablet = w != Who::Golden && tabletUp.load();
    f.result = std::string(NameOf(w)) + "'s jumpscare plays " + (menu ? "when you close the menu" : tablet ? "when you put the tablet down" : "as soon as the game allows it");
    if (menu && tablet) f.result += " and put the tablet down";
}

void DrawFace() {
    if (!faceTried) {
        faceTried = true;
        if (!face.rgba.empty()) faceTex = overlay::MakeTexture(face.rgba.data(), face.w, face.h);
    }
    ImVec2 size = ImGui::GetIO().DisplaySize;
    ImDrawList* dl = ImGui::GetForegroundDrawList();
    dl->AddRectFilled(ImVec2(0, 0), size, IM_COL32(0, 0, 0, 255));
    if (!faceTex) return;
    float t = (float)ImGui::GetTime();
    float shake = std::max(size.x, size.y) * 0.006f;
    float dx = std::sin(t * 61.0f) * shake, dy = std::cos(t * 47.0f) * shake;
    float grow = 1.04f;
    float w = size.x * grow, h = size.y * grow;
    ImVec2 a((size.x - w) * 0.5f + dx, (size.y - h) * 0.5f + dy);
    dl->AddImage((ImTextureID)faceTex, a, ImVec2(a.x + w, a.y + h));
}

}

bool Prepare(std::string& err) {
    bool wrong = false;
    bool ok = fusion::Check(err, wrong);
    wrongGame = wrong;
    return ok;
}

bool WrongGame() { return wrongGame.load(); }

void Wire(core::Model& m, std::mutex& lock) {
    model = &m;
    modelLock = &lock;
    for (int i = 0; i < TCount; ++i) tog[i] = m.find(kToggleIds[i]);
    actionFeatures.clear();
    for (Feature& f : m.features) {
        f.available = true;
        if (f.kind == core::Kind::Toggle) {
            f.apply = [](Feature&) {};
            continue;
        }
        actionFeatures.push_back(&f);
        std::string id = f.id;
        if (id == "add_power") f.apply = [](Feature& ff) { AddPowerPressed(ff); };
        else if (id == "skip_night") f.apply = [](Feature&) { Push("skip_night"); };
        else f.apply = [id](Feature& ff) { ScarePressed(ff, id); };
    }
}

bool Start(std::string& err) {
    LoadAssets();
    void* counterTarget = fusion::Address(fusion::CounterSet);
    bool ok = Hook(fusion::Loop, (void*)&HookLoop, (void**)&origLoop) &&
              Hook(fusion::CounterSet, (void*)&HookCounter, (void**)&origCounter) &&
              Hook(fusion::NextFrame, (void*)&HookNextFrame, (void**)&origNextFrame) &&
              Hook(fusion::Jump, (void*)&HookJump, (void**)&origJump) &&
              Hook(fusion::ForceAnim, (void*)&HookForceAnim, (void**)&origForceAnim) &&
              Hook(fusion::PlaySample, (void*)&HookPlaySample, (void**)&origPlaySample);
    if (!ok) {
        RemoveHooks();
        err = "could not hook the game";
        return false;
    }
    fusion::UseOriginal(fusion::CounterSet, (void*)origCounter);
    for (void* t : created) MH_QueueEnableHook(t);
    if (MH_ApplyQueued() != MH_OK) {
        RemoveHooks();
        fusion::UseOriginal(fusion::CounterSet, counterTarget);
        err = "could not switch on the game hooks";
        return false;
    }
    hooked = true;
    LOG("hooked the game loop");
    return true;
}

void RequestStop() {
    int expected = 0;
    stop.compare_exchange_strong(expected, hooked.load() ? 1 : 2);
}

bool Stopped() { return stop.load() >= 2 && ticking.load() == 0; }

bool SafeToUnload() { return !hooked.load() || unhooked.load(); }

void Shutdown() {
    PlaySoundW(nullptr, nullptr, 0);
    goldenUntil = 0;
    esp::Clear();
}

std::vector<std::string> TakeNotes() {
    std::lock_guard<std::mutex> g(qLock);
    std::vector<std::string> out;
    out.swap(notes);
    return out;
}

void SetMenu(bool open, bool focused) {
    (void)focused;
    menuOpen = open;
}

void DeviceLost() {
    faceTex = 0;
    faceTried = false;
}

void Draw(float scale) {
    if (stop.load() >= 2) return;
    esp::Draw(scale);
    ULONGLONG until = goldenUntil.load();
    if (until && GetTickCount64() < until) DrawFace();
}

}
