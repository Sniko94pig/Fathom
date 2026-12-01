#include "game/internal.h"
#include "ingame/log.h"
#include <chrono>
#include <future>
#include <string>
#include <vector>

namespace bl3 {

namespace {

const float kReach = 2000000.0f;
const double kHold = 30.0;
const double kRefreshGap = 2.0;

const char* kGlobalFields[] = {"PlayerUnfogRadius", "VehicleUnfogRadius", "DefaultUnfogHeight", "DefaultVehicleUnfogHeight"};
const char* kZoneFields[] = {"CustomUnfogHeight", "CustomVehicleUnfogHeight"};

struct Raised {
    ue::FWeak obj;
    int offset = -1;
    float original = 0.0f;
};

enum class Step { Idle, Backup, Reveal };

Step step = Step::Idle;
std::future<std::string> backup;
std::vector<Raised> raised;
ue::FWeak zone;
ue::FWeak boosted;
bool cancelled = false;
double holdUntil = 0, refreshAt = 0;

bool Same(const ue::FWeak& a, const ue::FWeak& b) { return a.index == b.index && a.serial == b.serial; }

void* FogComponent() {
    void* c = st.pc ? ue::Ptr(st.pc, "FoDComponent") : nullptr;
    return ue::Alive(c) ? c : nullptr;
}

void* MapGlobals() {
    void* gg = GameplayGlobals();
    void* g = gg ? ue::Ptr(gg, "ZoneMapGlobals") : nullptr;
    return ue::Alive(g) ? g : nullptr;
}

void* FogZone(void* comp) {
    ue::Prop p = ue::FindProp(ue::ClassOf(comp), "CurrentLevelZoneMap");
    if (!p) return nullptr;
    ue::FWeak w{ue::At<int32_t>(comp, p.offset), ue::At<int32_t>(comp, p.offset + 4), nullptr};
    void* z = w.serial ? ue::WeakGet(w) : nullptr;
    return ue::Alive(z) ? z : nullptr;
}

void Raise(void* obj, const char* field) {
    ue::Prop p = ue::FindProp(ue::ClassOf(obj), field);
    if (!p || ue::PropType(p) != "FloatProperty") return;
    ue::FWeak w = ue::MakeWeak(obj);
    bool known = false;
    for (const Raised& r : raised)
        if (Same(r.obj, w) && r.offset == p.offset) known = true;
    if (!known) raised.push_back({w, p.offset, ue::Read<float>(obj, p)});
    ue::Write<float>(obj, p, kReach);
}

void Refresh(void* comp) {
    bool riding = st.vehicle != nullptr || st.seated;
    ue::Call c(comp, riding ? "OnPlayerEnteringVehicle" : "OnPlayerExitedVehicle");
    c.Set<void*>("PawnAttachSlotComponent", nullptr);
    c.Run();
}

void Release() {
    if (raised.empty()) return;
    for (const Raised& r : raised) {
        void* o = ue::WeakGet(r.obj);
        if (o) ue::Put<float>(o, r.offset, r.original);
    }
    raised.clear();
    void* comp = ue::WeakGet(boosted);
    if (comp && ue::Alive(comp)) Refresh(comp);
    boosted = {};
    LOG("explore map: reveal range back to normal");
}

void Finish(const char* note) {
    Release();
    zone = {};
    step = Step::Idle;
    if (note) Note(note);
}

void Reveal(void* comp, void* globals, void* z) {
    for (const char* f : kGlobalFields) Raise(globals, f);
    for (const char* f : kZoneFields) Raise(z, f);
    Refresh(comp);
    boosted = ue::MakeWeak(comp);
    zone = ue::MakeWeak(z);
    holdUntil = st.time + kHold;
    refreshAt = st.time + kRefreshGap;
    step = Step::Reveal;
    LOG("explore map: revealing %s", ue::Name(z).c_str());
    Note("Exploring the whole map of this area, it turns blue in a few seconds");
}

}

void ExploreInit() {
    bool ok = Has("OakPlayerController", "FoDComponent") && Has("FogOfDiscoveryComponent", "CurrentLevelZoneMap") &&
              HasFunc("FogOfDiscoveryComponent", "OnPlayerEnteringVehicle") && HasFunc("FogOfDiscoveryComponent", "OnPlayerExitedVehicle") &&
              Has("GameplayGlobals", "ZoneMapGlobals");
    for (const char* f : kGlobalFields) ok = ok && Has("ZoneMapGlobalsData", f);
    for (const char* f : kZoneFields) ok = ok && Has("ZoneMapData", f);
    Ready("explore_map", ok);
    WithModel([](core::Model& m) {
        core::Feature* f = m.find("explore_map");
        if (!f || !f->apply) return;
        auto inner = f->apply;
        f->apply = [inner](core::Feature& x) {
            inner(x);
            x.result = "Explore whole map: starting";
        };
    });
}

bool ExploreBusy() {
    return step == Step::Backup && backup.valid() && backup.wait_for(std::chrono::seconds(0)) != std::future_status::ready;
}

void ExploreTick() {
    bool press = Pressed("explore_map");
    if (step == Step::Idle) {
        if (!press) return;
        if (!st.alone) {
            Note("Explore whole map only works when you play alone");
            return;
        }
        cancelled = false;
        backup = std::async(std::launch::async, [] { return BackupNow(); });
        step = Step::Backup;
        Note("Backing up your saves first...");
        return;
    }
    if (press) Note(step == Step::Backup ? "Still backing up your saves" : "Already exploring this area");
    if (step == Step::Backup) {
        if (backup.wait_for(std::chrono::seconds(0)) != std::future_status::ready) return;
        std::string path = backup.get();
        step = Step::Idle;
        if (cancelled) {
            cancelled = false;
            return;
        }
        if (path.empty()) {
            Note("Save backup failed, the map was not changed");
            return;
        }
        LOG("explore map: saves backed up to save-backups\\%s", path.substr(path.find_last_of("\\/") + 1).c_str());
        if (!st.alone) {
            Note("Explore whole map only works when you play alone");
            return;
        }
        void* comp = FogComponent();
        void* globals = MapGlobals();
        void* z = comp ? FogZone(comp) : nullptr;
        if (!comp || !globals || !z) {
            Note("The map of this area is not ready yet, try again in a moment");
            return;
        }
        Reveal(comp, globals, z);
        return;
    }
    if (!st.alone) {
        Finish("Explore whole map stopped: another player is in your game");
        return;
    }
    void* comp = FogComponent();
    void* z = comp ? FogZone(comp) : nullptr;
    if (!comp || !z || !Same(ue::MakeWeak(z), zone)) {
        LOG("explore map: you left the area, stopped");
        Finish("Explore whole map stopped: you left the area");
        return;
    }
    if (st.time >= holdUntil) {
        Finish("This area's map is now explored");
        return;
    }
    if (st.time >= refreshAt) {
        refreshAt = st.time + kRefreshGap;
        Refresh(comp);
    }
}

void ExploreOff() {
    Release();
    zone = {};
    if (step == Step::Backup) cancelled = true;
    else step = Step::Idle;
}

}
