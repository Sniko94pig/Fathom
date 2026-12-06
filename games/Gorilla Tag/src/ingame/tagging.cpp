#include "ingame/groups.h"
#include "ingame/gt.h"
#include <algorithm>
#include <cmath>
#include <deque>

namespace gttag {

namespace {

using gt::Ctx;
using gt::Rig;
using gt::World;
using un::Vec3;

const char* const kIds[] = {"tag_aura", "tag_aura_range", "reach", "flick_tag", "flick_left", "flick_right", "flick_speed", "flick_range", "flick_aim", "flick_trigger"};

un::Fn tryToTag("GorillaTagger", "TryToTag",
                {"VRRig", "UnityEngine.Vector3", "System.Boolean", "System.Boolean", "System.Single", "NetPlayer&", "NetPlayer&"});
un::Fd maxDistance("GorillaTagger", "maxTagDistance");
un::Fn localTag("GorillaGameManager", "LocalTag", {"NetPlayer", "NetPlayer", "System.Boolean", "System.Boolean"});
un::Fn reportTag("GorillaGameModes.GameMode", "ReportTag", {"NetPlayer"});
un::Fn modeActive("GorillaGameModes.GameMode", "get_ActiveGameMode", 0);
un::Fn managerType("GorillaGameManager", "GameType", 0);
un::Fd netInstance("NetworkSystem", "Instance");
un::Fn netLocal("NetworkSystem", "get_LocalPlayer", 0);
un::Fd turnParent("GorillaLocomotion.GTPlayer", "turnParent");
un::Fn controllerOf("GorillaLocomotion.GTPlayer", "GetControllerTransform", 1);

struct Recent {
    int actor;
    double at;
};

struct Track {
    Vec3 last;
    Vec3 vel;
    bool have = false;
};

std::vector<Recent> recent;
std::deque<double> sent;
Track tracks[2];
un::Quat frameRot;
Vec3 lastEye;
bool haveEye = false;

void ResetTracks() {
    for (Track& t : tracks) {
        t.have = false;
        t.vel = {};
    }
    haveEye = false;
}

bool CanSend(int actor, double now) {
    while (!sent.empty() && now - sent.front() > 1.0) sent.pop_front();
    if (sent.size() >= 6) return false;
    recent.erase(std::remove_if(recent.begin(), recent.end(), [&](const Recent& r) { return now - r.at > 0.6; }), recent.end());
    for (const Recent& r : recent)
        if (r.actor == actor) return false;
    return true;
}

bool TagType(int type) { return type > 0 && type != 9 && type != 12; }

float MostDistance(mono::Object* tagger) {
    float v = tagger ? maxDistance.Get<float>(tagger, 0.0f) : 0.0f;
    if (!std::isfinite(v) || v <= 0.0f) return 0.0f;
    return std::min(v, 3.0f);
}

bool Tag(const World& w, const Rig& r, Vec3 hitPos, bool leftHand, double now) {
    if (!w.tagger || !r.owner || r.local) return false;
    float most = MostDistance(w.tagger);
    if (most <= 0.0f || !CanSend(r.actor, now)) return false;
    mono::Object* game = modeActive.Call(nullptr);
    if (!un::Alive(game) || !TagType(managerType.ValV<int>(game, {}, -1))) return false;
    mono::Object* net = netInstance.Static();
    mono::Object* me = net ? netLocal.Call(net) : nullptr;
    if (!me) return false;
    mono::Object* tagged = nullptr;
    mono::Object* touched = nullptr;
    uint8_t body = 0, stun = 0;
    bool ok = false;
    mono::Object* res = tryToTag.Call(w.tagger, {r.rig, &hitPos, &body, &stun, &most, &tagged, &touched}, &ok);
    if (!ok || mono::Result<uint8_t>(res) == 0 || !tagged) return false;
    uint8_t bodyHit = 0, left = leftHand ? 1 : 0;
    localTag.CallV(game, {tagged, me, &bodyHit, &left});
    reportTag.Call(nullptr, {tagged});
    sent.push_back(now);
    recent.push_back({r.actor, now});
    return true;
}

void TrackHands(const Ctx& c, const World& w) {
    mono::Object* base = w.player ? turnParent.Ref(w.player) : nullptr;
    bool framed = un::Alive(base);
    Vec3 origin = framed ? un::Position(base) : Vec3{};
    frameRot = framed ? un::Rotation(base) : un::Quat{};
    if (!framed || !un::Finite(origin)) {
        ResetTracks();
        return;
    }
    un::Quat back = un::Inverse(frameRot);
    Vec3 eye = w.headValid ? un::Rotate(back, un::Sub(w.headPos, origin)) : Vec3{};
    bool seen = w.headValid && un::Finite(eye);
    bool jumped = seen && haveEye && un::Len(un::Sub(eye, lastEye)) > 0.2f * w.scale;
    lastEye = eye;
    haveEye = seen;
    for (int i = 0; i < 2; ++i) {
        Track& t = tracks[i];
        uint8_t left = i == 0 ? 1 : 0;
        mono::Object* tr = controllerOf.Call(w.player, {&left});
        bool live = un::Alive(tr);
        Vec3 rel = live ? un::Rotate(back, un::Sub(un::Position(tr), origin)) : Vec3{};
        if (!live || jumped || !un::Finite(rel)) {
            t.have = false;
            t.vel = {};
            continue;
        }
        if (t.have && c.dt > 1e-4f && c.dt < 0.099f) {
            Vec3 v = un::Mul(un::Sub(rel, t.last), 1.0f / c.dt);
            t.vel = un::Finite(v) && un::Len(v) <= 20.0f * w.scale ? un::Lerp(t.vel, v, 0.5f) : Vec3{};
        } else {
            t.vel = {};
        }
        t.last = rel;
        t.have = true;
    }
}

bool TagMode(const World& w) { return w.inRoom && w.game && TagType(w.modeType); }

struct Flick {
    bool hand[2] = {true, true};
    bool trigger = false;
    float speed = 3.0f, range = 2.0f, cone = 0.906f;
};

Flick FlickSettings(const Ctx& c, float s) {
    Flick f;
    f.hand[0] = c.on("flick_left");
    f.hand[1] = c.on("flick_right");
    f.trigger = c.on("flick_trigger");
    f.speed = std::clamp(c.value("flick_speed", 3.0f), 1.5f, 6.0f) * s;
    f.range = std::clamp(c.value("flick_range", 2.0f), 0.5f, 2.0f) * s;
    f.cone = std::cos(std::clamp(c.value("flick_aim", 25.0f), 10.0f, 45.0f) * 3.14159265f / 180.0f);
    return f;
}

bool Flicked(const Ctx& c, const World& w, const Flick& f, int i, Vec3 hit, float fromHead) {
    const gt::Hand* hands[2] = {&w.left, &w.right};
    const float triggers[2] = {w.lTrigger, w.rTrigger};
    const Track& t = tracks[i];
    if (!f.hand[i] || !t.have || !hands[i]->valid || fromHead > f.range) return false;
    if (i == 1 && c.handBusy) return false;
    if (f.trigger && triggers[i] < 0.5f) return false;
    Vec3 swing = un::Rotate(frameRot, t.vel);
    float speed = un::Len(swing);
    if (!un::Finite(swing) || speed < f.speed || speed > 20.0f * w.scale) return false;
    Vec3 to = un::Sub(hit, hands[i]->pos);
    float d = un::Len(to);
    if (d > 3.0f * w.scale || d < 1e-3f) return false;
    return un::Dot(un::Mul(swing, 1.0f / speed), un::Mul(to, 1.0f / d)) > f.cone;
}

}

bool Resolve() { return tryToTag.ok() && localTag.ok() && reportTag.ok() && modeActive.ok() && managerType.ok() && netLocal.ok() && maxDistance.ok(); }

bool Supported(const std::string& id) {
    for (const char* k : kIds)
        if (id == k) return Resolve() && (id.rfind("flick", 0) != 0 || (turnParent.ok() && controllerOf.ok()));
    return false;
}

void Tick(const Ctx& c) {
    if (!c.w) return;
    const World& w = *c.w;
    if (!w.ready || c.stopping) {
        ResetTracks();
        return;
    }
    bool aura = c.on("tag_aura"), flick = c.on("flick_tag");
    if (flick)
        TrackHands(c, w);
    else
        ResetTracks();
    float reach = std::clamp(c.value("reach", 25.0f) / 25.0f, 1.0f, 3.0f);
    bool reaching = reach > 1.05f;
    if ((!aura && !flick && !reaching) || !TagMode(w)) return;
    float s = w.scale;
    float most = MostDistance(w.tagger) * std::sqrt(s) * 0.97f;
    if (most <= 0.0f) return;
    float range = std::clamp(c.value("tag_aura_range", 1.2f), 0.5f, 2.0f) * s;
    Flick fl = FlickSettings(c, s);
    const gt::Hand* hands[2] = {&w.left, &w.right};
    for (const Rig& r : w.rigs) {
        if (r.local || !r.owner) continue;
        Vec3 hit = un::Dist(w.headPos, r.head) <= un::Dist(w.headPos, r.body) ? r.head : r.body;
        float fromHead = un::Dist(w.headPos, hit);
        if (fromHead > most) continue;
        bool go = false, left = false;
        if (aura && fromHead <= range) go = true;
        for (int i = 0; i < 2 && !go && reaching; ++i) {
            if (!hands[i]->valid) continue;
            float d = std::min(un::Dist(hands[i]->pos, r.head), un::Dist(hands[i]->pos, r.body));
            if (d <= 0.25f * s * reach) {
                go = true;
                left = i == 0;
            }
        }
        for (int i = 0; i < 2 && !go && flick; ++i) {
            if (Flicked(c, w, fl, i, hit, fromHead)) {
                go = true;
                left = i == 0;
            }
        }
        if (go) Tag(w, r, hit, left, c.now);
    }
}

void Release(const Ctx&) {
    ResetTracks();
    recent.clear();
}

void Action(const std::string&, const std::vector<std::string>&, const Ctx&) {}

std::string Result(const std::string&, const std::vector<std::string>&) { return {}; }

}
