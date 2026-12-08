#include "ingame/cheats.h"
#include "ingame/log.h"
#include "ingame/patch.h"
#include <algorithm>
#include <atomic>
#include <cmath>
#include <string>
#include <unordered_map>
#include <vector>

namespace schedule1 {

namespace {

using il2::Class;
using il2::Method;
using il2::Object;
using un::Fld;

const double kRound = 0.5;
const int kMinutes = 720;
const float kPackSpeed = 20.0f;

struct Refs {
    Class *pot = nullptr, *colony = nullptr, *mixer = nullptr, *chem = nullptr, *oven = nullptr, *ovenOp = nullptr, *cauldron = nullptr,
          *rack = nullptr, *packStation = nullptr, *packager = nullptr, *employee = nullptr, *time = nullptr;
    Fld potPlant, mixOp, chemOp, ovenCurrent, rackOps, stationSpeed, packagerSpeed, paid;
    Method *potProgress = nullptr, *potSet = nullptr, *colonyGrown = nullptr, *colonySet = nullptr, *mixDone = nullptr, *ovenDone = nullptr,
           *cauldronCooking = nullptr, *canWork = nullptr, *endOfDay = nullptr;
} R;

struct Avail {
    bool grow = false, mix = false, workers = false;
} A;

std::atomic<bool> allDay{false};
int endOverride = 0;
patch::ForcedMany<float> stationSpeeds, packagerSpeeds;
std::unordered_map<Class*, Method*> timePass;
double lastGrow = -10.0, lastMix = -10.0;
int grown = 0, finished = 0;

using CanWorkFn = bool (*)(Object*, const void*);
using EndFn = bool (*)(Object*, const void*);
CanWorkFn oCanWork = nullptr;
EndFn oEndOfDay = nullptr;

bool Inst(const Fld& f) { return f && !f.isStatic; }

struct WorkCheck {
    Object* self;
    bool unpaid;
    WorkCheck(Object* s, bool u) : self(s), unpaid(u) {
        if (unpaid) un::SetVal<bool>(self, R.paid, true);
        ++endOverride;
    }
    ~WorkCheck() {
        --endOverride;
        if (unpaid) un::SetVal<bool>(self, R.paid, false);
    }
};

bool HookEndOfDay(Object* self, const void* mi) {
    InHook h;
    if (allDay.load() && endOverride > 0) return false;
    return oEndOfDay(self, mi);
}

bool HookCanWork(Object* self, const void* mi) {
    InHook h;
    if (!allDay.load() || !self || !Inst(R.paid)) return oCanWork(self, mi);
    WorkCheck check(self, !un::Val<bool>(self, R.paid, true));
    return oCanWork(self, mi);
}

Method* TimePassOf(Object* o, Class* base) {
    Class* k = il2::ClassOf(o);
    if (!k) return nullptr;
    auto it = timePass.find(k);
    if (it != timePass.end()) return it->second;
    Method* m = il2::FindMethod(k, "OnTimePass", 1);
    if (!m && base) m = il2::FindMethod(base, "OnTimePass", 1);
    timePass[k] = m;
    return m;
}

bool Pass(Object* station, Class* base) {
    Method* m = TimePassOf(station, base);
    if (!m) return false;
    int mins = kMinutes;
    bool ok = false;
    un::Call(m, station, {&mins}, &ok);
    return ok;
}

void Grow() {
    if (R.pot && R.potSet && R.potProgress && Inst(R.potPlant))
        for (Object* pot : un::FindAll(R.pot)) {
            if (!un::Alive(pot) || !un::Ref(pot, R.potPlant)) continue;
            float p = un::CallFloat(R.potProgress, pot, {}, 1.0f);
            if (!std::isfinite(p) || p >= 0.999f) continue;
            float full = 1.0f;
            bool ok = false;
            un::Call(R.potSet, pot, {&full}, &ok);
            if (ok) ++grown;
        }
    if (R.colony && R.colonyGrown && R.colonySet)
        for (Object* c : un::FindAll(R.colony)) {
            if (!un::Alive(c) || un::CallBool(R.colonyGrown, c, {}, true)) continue;
            bool ok = false;
            un::Call(R.colonySet, c, {}, &ok);
            if (ok) ++grown;
        }
}

void Mix() {
    if (R.mixer && Inst(R.mixOp))
        for (Object* s : un::FindAll(R.mixer)) {
            if (!un::Alive(s) || !un::Ref(s, R.mixOp)) continue;
            if (R.mixDone && un::CallBool(R.mixDone, s, {}, false)) continue;
            if (Pass(s, R.mixer)) ++finished;
        }
    if (R.chem && Inst(R.chemOp))
        for (Object* s : un::FindAll(R.chem))
            if (un::Alive(s) && un::Ref(s, R.chemOp) && Pass(s, R.chem)) ++finished;
    if (R.oven && Inst(R.ovenCurrent))
        for (Object* s : un::FindAll(R.oven)) {
            Object* op = un::Alive(s) ? un::Ref(s, R.ovenCurrent) : nullptr;
            if (!op || (R.ovenDone && un::CallBool(R.ovenDone, op, {}, true))) continue;
            if (Pass(s, R.oven)) ++finished;
        }
    if (R.cauldron && R.cauldronCooking)
        for (Object* s : un::FindAll(R.cauldron))
            if (un::Alive(s) && un::CallBool(R.cauldronCooking, s) && Pass(s, R.cauldron)) ++finished;
    if (R.rack && Inst(R.rackOps))
        for (Object* s : un::FindAll(R.rack)) {
            Object* ops = un::Alive(s) ? un::Ref(s, R.rackOps) : nullptr;
            if (ops && il2::ListCount(ops) > 0 && Pass(s, R.rack)) ++finished;
        }
    if (R.packStation && Inst(R.stationSpeed))
        for (Object* s : un::FindAll(R.packStation))
            if (un::Alive(s)) patch::ForceOne<float>(s, R.stationSpeed, kPackSpeed, stationSpeeds);
    if (R.packager && Inst(R.packagerSpeed))
        for (Object* p : un::FindAll(R.packager))
            if (un::Alive(p)) patch::ForceOne<float>(p, R.packagerSpeed, kPackSpeed, packagerSpeeds);
}

void ReleaseSpeeds() {
    patch::ReleaseAll(stationSpeeds, R.stationSpeed);
    patch::ReleaseAll(packagerSpeeds, R.packagerSpeed);
}

bool Supported(const std::string& id) {
    if (id == "instant_grow") return A.grow;
    if (id == "instant_mix") return A.mix;
    if (id == "workers_247") return A.workers;
    return false;
}

bool Resolve(std::string& err) {
    R.pot = un::C("Assembly-CSharp", "ScheduleOne.ObjectScripts", "Pot");
    R.colony = un::C("Assembly-CSharp", "ScheduleOne.Growing", "ShroomColony");
    R.mixer = un::C("Assembly-CSharp", "ScheduleOne.ObjectScripts", "MixingStation");
    R.chem = un::C("Assembly-CSharp", "ScheduleOne.ObjectScripts", "ChemistryStation");
    R.oven = un::C("Assembly-CSharp", "ScheduleOne.ObjectScripts", "LabOven");
    R.ovenOp = un::C("Assembly-CSharp", "ScheduleOne.ObjectScripts", "OvenCookOperation");
    R.cauldron = un::C("Assembly-CSharp", "ScheduleOne.ObjectScripts", "Cauldron");
    R.rack = un::C("Assembly-CSharp", "ScheduleOne.ObjectScripts", "DryingRack");
    R.packStation = un::C("Assembly-CSharp", "ScheduleOne.ObjectScripts", "PackagingStation");
    R.packager = un::C("Assembly-CSharp", "ScheduleOne.Employees", "Packager");
    R.employee = un::C("Assembly-CSharp", "ScheduleOne.Employees", "Employee");
    R.time = un::C("Assembly-CSharp", "ScheduleOne.GameTime", "TimeManager");

    R.potPlant = un::F(R.pot, "<Plant>k__BackingField");
    R.mixOp = un::F(R.mixer, "<CurrentMixOperation>k__BackingField");
    R.chemOp = un::F(R.chem, "<CurrentCookOperation>k__BackingField");
    R.ovenCurrent = un::F(R.oven, "<CurrentOperation>k__BackingField");
    R.rackOps = un::F(R.rack, "<DryingOperations>k__BackingField");
    R.stationSpeed = un::F(R.packStation, "PackagerEmployeeSpeedMultiplier");
    R.packagerSpeed = un::F(R.packager, "PackagingSpeedMultiplier");
    R.paid = un::F(R.employee, "<PaidForToday>k__BackingField");

    R.potProgress = un::M(R.pot, "GetGrowthProgressNormalized", 0);
    R.potSet = un::M(R.pot, "SetGrowthProgress_Server", 1);
    R.colonyGrown = un::M(R.colony, "get_IsFullyGrown", 0);
    R.colonySet = un::M(R.colony, "SetFullyGrown", 0);
    R.mixDone = un::M(R.mixer, "IsCurrentMixingOperationComplete", 0);
    R.ovenDone = un::M(R.ovenOp, "IsComplete", 0);
    R.cauldronCooking = un::M(R.cauldron, "get_isCooking", 0);
    R.canWork = un::M(R.employee, "CanWork", 0);
    R.endOfDay = un::M(R.time, "get_IsEndOfDay", 0);

    A.grow = (R.potSet && R.potProgress && Inst(R.potPlant)) || (R.colonyGrown && R.colonySet);
    A.mix = (R.mixer && Inst(R.mixOp)) || (R.chem && Inst(R.chemOp)) || (R.oven && Inst(R.ovenCurrent)) || R.cauldronCooking ||
            (R.rack && Inst(R.rackOps));
    A.workers = R.canWork && R.endOfDay && Inst(R.paid);
    if (!A.grow && !A.mix && !A.workers) {
        err = "growing, stations and workers were not found";
        return false;
    }
    return true;
}

bool Start(std::string& err) {
    if (!A.workers) return true;
    std::string why;
    if (!Hook(R.endOfDay, (void*)&HookEndOfDay, (void**)&oEndOfDay, "end of day check", &why) ||
        !Hook(R.canWork, (void*)&HookCanWork, (void**)&oCanWork, "worker schedule", &why)) {
        A.workers = false;
        allDay = false;
        Broken("workers_247", why);
        err = "workers could not be attached";
        return oEndOfDay != nullptr;
    }
    return true;
}

void Tick(const Ctx& c) {
    bool live = c.inWorld && c.player && c.cheats && !c.stopping && c.session != core::Session::Client;
    allDay = live && A.workers && oCanWork && oEndOfDay && c.s.On("workers_247");
    if (live && A.grow && c.s.On("instant_grow") && c.now - lastGrow >= kRound) {
        lastGrow = c.now;
        int before = grown;
        Grow();
        if (grown > before) LOG("grew %d", grown - before);
    }
    bool mix = live && A.mix && c.s.On("instant_mix");
    if (!mix) {
        if (!stationSpeeds.items.empty() || !packagerSpeeds.items.empty()) ReleaseSpeeds();
    } else if (c.now - lastMix >= kRound) {
        lastMix = c.now;
        Mix();
    }
}

void Release(const Ctx&) {
    allDay = false;
    ReleaseSpeeds();
    lastGrow = lastMix = -10.0;
}

}

const Group& ProductionGroup() {
    static Group g{"Production", &Resolve, &Supported, &Tick, nullptr, &Release, nullptr, &Start};
    return g;
}

}
