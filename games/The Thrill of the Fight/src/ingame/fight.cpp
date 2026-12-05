#include "ingame/groups.h"
#include "ingame/totf.h"
#include <algorithm>
#include <cmath>
#include <vector>

namespace ttfight {

namespace {

using mono::Object;
using tt::Ctx;
using tt::Scaled;
using tt::World;
using un::Fd;
using un::Vec3;

const float kHit = 2400.0f;
const float kLenient = 181.0f;
const float kExtent = 2.5f;
const char* const kRising = "Your opponent is getting up, try again in a moment";

struct Zone {
    un::Hold zone;
    float modifier = 0.0f;
    float leniency = 0.0f;
    Vec3 extents;
    float want = 0.0f;
};

Fd outCold("TotF.BoxerController", "outColdThreshold");
Fd chin("TotF.BoxerController", "chinModifier");
Fd zonesFd("TotF.BoxerController", "hitZones");
Fd zoneModifier("TotF.HitZone", "modifier");
Fd zoneLeniency("TotF.HitZone", "leniency");
Fd zoneFor("TotF.HitZone", "forHurtboxType");
Fd zoneExtents("TotF.HitZone", "checkBoxExtents");

bool koOk = false, chinOk = false, zonesOk = false, hitsOk = false, reachOk = false;
Scaled koState, chinState;
tt::Settle chinSettle;
un::Hold koStay, actionStay;
std::vector<Zone> zones;
un::Hold zoneOwner;
float auraTimer = 0.0f;
bool auraRight = false;

bool BigExtents(Vec3 e) { return e.x == kExtent && e.y == kExtent && e.z == kExtent; }

void LetUp(un::Hold& h, const World& w) {
    Object* e = h.get();
    if (un::Alive(e) && !tt::KoCalled(w.bout)) tt::LetUp(e);
    h.reset();
}

bool HoldDown(Object* e, const World& w) {
    bool staying = tt::StayingDown(e);
    if (!staying && tt::Rising(e)) return false;
    if (staying && koStay.get() != e) return true;
    if (actionStay.get() != e) LetUp(actionStay, w);
    tt::StayDown(e, true);
    actionStay.set(e);
    return true;
}

void InstantKo(const Ctx& c) {
    const World& w = *c.w;
    bool on = koOk && c.on("instant_ko") && !c.stopping;
    Object* e = on ? w.enemy : nullptr;
    tt::Force(e, outCold, 0.0f, e != nullptr, koState);
    Object* a = actionStay.get();
    if (actionStay.held() && (!un::Alive(a) || !tt::IsDown(a))) LetUp(actionStay, w);
    if (koStay.held()) {
        Object* k = koStay.get();
        if (!un::Alive(k) || !tt::IsDown(k)) LetUp(koStay, w);
        else if (k != e && k == actionStay.get()) koStay.reset();
        else if (k != e) LetUp(koStay, w);
    }
    if (e && w.enemyDown && !koStay.held() && !tt::StayingDown(e) && !tt::Rising(e)) {
        tt::StayDown(e, true);
        koStay.set(e);
    }
}

void Damage(const Ctx& c) {
    const World& w = *c.w;
    float mult = std::clamp(c.value("damage_mult", 1.0f), 1.0f, 10.0f);
    Object* e = chinOk && !c.stopping ? w.enemy : nullptr;
    if (!chinSettle.Ready(e, c.frame)) e = nullptr;
    tt::Scale(e, chin, 1.0f / mult, chinState);
}

void ZonesOff() {
    for (Zone& z : zones) {
        Object* o = z.zone.get();
        if (!un::Alive(o)) continue;
        if (zoneModifier.Get<float>(o) == z.want) zoneModifier.Set<float>(o, z.modifier);
        if (zoneLeniency.Get<float>(o) == kLenient) zoneLeniency.Set<float>(o, z.leniency);
        if (BigExtents(zoneExtents.Get<Vec3>(o))) zoneExtents.Set<Vec3>(o, z.extents);
    }
    zones.clear();
    zoneOwner.reset();
}

void ZonesOn(Object* e) {
    if (zoneOwner.get() != e) {
        ZonesOff();
        std::vector<Object*> items = un::ArrayItems(zonesFd.Ref(e));
        float best[3] = {-1e9f, -1e9f, -1e9f};
        for (Object* z : items) {
            if (!un::Alive(z)) continue;
            int t = zoneFor.Get<int>(z, -1);
            if (t >= 0 && t < 3) best[t] = std::max(best[t], zoneModifier.Get<float>(z));
        }
        for (Object* z : items) {
            if (!un::Alive(z)) continue;
            int t = zoneFor.Get<int>(z, -1);
            Zone rec;
            rec.zone.set(z);
            rec.modifier = zoneModifier.Get<float>(z);
            rec.leniency = zoneLeniency.Get<float>(z);
            rec.extents = zoneExtents.Get<Vec3>(z);
            rec.want = t >= 0 && t < 3 ? std::max(best[t], rec.modifier) : rec.modifier;
            zones.push_back(std::move(rec));
        }
        zoneOwner.set(e);
    }
    for (Zone& z : zones) {
        Object* o = z.zone.get();
        if (!un::Alive(o)) continue;
        if (zoneModifier.Get<float>(o) != z.want) zoneModifier.Set<float>(o, z.want);
        if (zoneLeniency.Get<float>(o) != kLenient) zoneLeniency.Set<float>(o, kLenient);
        if (!BigExtents(zoneExtents.Get<Vec3>(o))) zoneExtents.Set<Vec3>(o, Vec3{kExtent, kExtent, kExtent});
    }
}

void WeakPoints(const Ctx& c) {
    const World& w = *c.w;
    bool on = zonesOk && c.on("weak_points") && !c.stopping && w.enemy;
    if (!on) {
        if (zoneOwner.held() || !zones.empty()) ZonesOff();
        return;
    }
    ZonesOn(w.enemy);
}

void Aura(const Ctx& c) {
    const World& w = *c.w;
    bool on = hitsOk && c.on("hit_aura") && !c.stopping && w.fight && !w.paused && w.enemy && !w.enemyDown && w.headValid;
    if (!on) {
        auraTimer = 0.0f;
        return;
    }
    Object* hb = tt::EnemyHurtbox(w.enemy, 0);
    if (!hb) return;
    float range = std::clamp(c.value("hit_aura_range", 0.8f), 0.3f, 2.0f);
    if (un::Dist(un::Position(hb), w.headPos) > range) {
        auraTimer = 0.3f;
        return;
    }
    auraTimer += c.dt;
    if (auraTimer < 0.33f) return;
    auraTimer = 0.0f;
    auraRight = !auraRight;
    tt::Hit(w, true, kHit, auraRight && !c.handBusy);
}

void Reach(const Ctx& c) {
    const World& w = *c.w;
    float mult = std::clamp(c.value("arm_extender", 1.0f), 1.0f, 3.0f);
    bool on = reachOk && !c.stopping && mult > 1.001f && w.ready;
    if (!on) return;
    Vec3 fwd = un::Rotate(w.headRot, Vec3{0, 0, 1});
    fwd.y = 0.0f;
    fwd = un::Norm(fwd);
    if (un::Len(fwd) < 0.5f) fwd = Vec3{0, 0, 1};
    un::Quat yaw = un::LookRotation(fwd, Vec3{0, 1, 0});
    for (int i = 0; i < 2; ++i) {
        const tt::Hand& h = i == 0 ? w.left : w.right;
        if (!h.fist || !h.target || !h.ctrl) continue;
        Vec3 base = tt::GloveBase(h, i);
        Vec3 side{i == 0 ? -0.18f : 0.18f, -0.22f, -0.04f};
        Vec3 shoulder = un::Add(w.headPos, un::Rotate(yaw, un::Mul(side, w.scale)));
        Vec3 arm = un::Sub(base, shoulder);
        float reach = std::clamp(un::Len(arm), 0.12f * w.scale, 0.85f * w.scale);
        Vec3 dir = h.fwdValid ? h.fwd : un::Norm(arm);
        if (un::Len(dir) < 0.5f) continue;
        Vec3 target = un::Add(base, un::Mul(dir, reach * (mult - 1.0f)));
        ttcore::Glove(i, target, 1, false);
    }
}

}

bool Resolve() {
    hitsOk = tt::HitReady();
    koOk = outCold.ok();
    chinOk = chin.ok();
    zonesOk = zonesFd.ok() && zoneModifier.ok() && zoneLeniency.ok() && zoneFor.ok() && zoneExtents.ok();
    reachOk = tt::GlovesReady();
    return koOk || chinOk || zonesOk || hitsOk || reachOk;
}

bool Supported(const std::string& id) {
    if (id == "instant_ko") return koOk;
    if (id == "knockout") return koOk && hitsOk;
    if (id == "damage_mult") return chinOk;
    if (id == "weak_points") return zonesOk;
    if (id == "hit_aura" || id == "hit_aura_range") return hitsOk;
    if (id == "arm_extender") return reachOk;
    return false;
}

void Tick(const Ctx& c) {
    InstantKo(c);
    Damage(c);
    WeakPoints(c);
    Aura(c);
    Reach(c);
}

void Release(const Ctx& c) {
    const World& w = *c.w;
    tt::Force(nullptr, outCold, 0.0f, false, koState);
    tt::Scale(nullptr, chin, 1.0f, chinState);
    chinSettle.Reset();
    if (actionStay.get() == koStay.get()) actionStay.reset();
    LetUp(koStay, w);
    LetUp(actionStay, w);
    ZonesOff();
    auraTimer = 0.0f;
}

void Action(const std::string& id, const std::vector<std::string>& in, const Ctx& c) {
    (void)in;
    if (id != "knockout") return;
    const World& w = *c.w;
    Object* e = w.enemy;
    if (!e) {
        c.Note("There is no opponent to knock out right now");
        return;
    }
    if (w.enemyDown) {
        c.Note(HoldDown(e, w) ? "Your opponent stays down" : kRising);
        return;
    }
    if (!w.fight || w.paused) {
        c.Note("Wait until the round is running");
        return;
    }
    float saved = outCold.Get<float>(e);
    outCold.Set<float>(e, 0.0f);
    bool landed = tt::Hit(w, true, kHit, !c.handBusy);
    if (outCold.Get<float>(e) == 0.0f) outCold.Set<float>(e, saved);
    if (tt::IsDown(e)) c.Note(HoldDown(e, w) ? "Your opponent is knocked out" : kRising);
    else c.Note(landed ? "Your opponent could not be knocked out right now" : "The knock out did not land, try again");
}

std::string Result(const std::string& id, const std::vector<std::string>& in) {
    (void)in;
    if (id == "knockout") return "Knocking out...";
    return {};
}

}
