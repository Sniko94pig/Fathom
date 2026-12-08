#include "ingame/groups.h"
#include "ingame/gt.h"
#include <algorithm>
#include <cmath>
#include <deque>
#include <unordered_map>

namespace gttag {

namespace {

using gt::Ctx;
using gt::Rig;
using gt::World;
using un::Vec3;

const char* const kIds[] = {"tag_aura",   "tag_aura_range", "reach",      "flick_tag", "flick_left", "flick_right",
                            "flick_speed", "flick_range",    "flick_aim", "flick_trigger", "tp_tag_gun", "tag_all"};
const double kSettle = 0.7;
const double kTagFor = 2.5;
const double kSkip = 10.0;
const int kHops = 3;
const int kIgnoreTriggers = 1;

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
un::Fn teleportTo("GorillaLocomotion.GTPlayer", "TeleportTo", {"UnityEngine.Vector3", "UnityEngine.Quaternion", "System.Boolean", "System.Boolean"});
un::Fd walkLayers("GorillaLocomotion.GTPlayer", "locomotionEnabledLayers");
un::Fn raycast("UnityEngine.Physics", "Raycast",
               {"UnityEngine.Vector3", "UnityEngine.Vector3", "UnityEngine.RaycastHit&", "System.Single", "System.Int32", "UnityEngine.QueryTriggerInteraction"});
un::Fn checkSphere("UnityEngine.Physics", "CheckSphere", {"UnityEngine.Vector3", "System.Single", "System.Int32", "UnityEngine.QueryTriggerInteraction"});
un::Fn setVelocity("UnityEngine.Rigidbody", "set_linearVelocity", 1);

struct Hit {
    Vec3 point, normal;
    uint32_t face = 0;
    float distance = 0.0f;
    float uv[2] = {0, 0};
    int collider = 0;
};
static_assert(sizeof(Hit) == 44, "RaycastHit layout");

struct Hunt {
    bool active = false;
    bool all = false;
    int actor = -1;
    int hops = 0;
    double at = 0.0;
};

struct Gun {
    bool armed = true;
    Beam beam;
};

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
Hunt hunt;
Gun gun;
std::unordered_map<int, double> skipUntil;
double nextAll = 0.0;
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

int WalkMask(const World& w) {
    int m = w.player ? walkLayers.Get<int>(w.player, 0) : 0;
    return m ? m : 0x0C000201;
}

bool Blocked(Vec3 from, Vec3 to, int mask) {
    Vec3 d = un::Sub(to, from);
    float len = un::Len(d);
    if (len < 1e-3f) return false;
    Vec3 dir = un::Mul(d, 1.0f / len);
    Hit h;
    int q = kIgnoreTriggers;
    bool ok = false;
    mono::Object* r = raycast.Call(nullptr, {&from, &dir, &h, &len, &mask, &q}, &ok);
    return !ok || mono::Result<uint8_t>(r) != 0;
}

bool Roomy(Vec3 at, float radius, int mask) {
    int q = kIgnoreTriggers;
    return !checkSphere.Bool(nullptr, {&at, &radius, &mask, &q}, true);
}

const Rig* FindRig(const World& w, int actor) {
    for (const Rig& r : w.rigs)
        if (!r.local && r.owner && r.actor == actor) return &r;
    return nullptr;
}

bool Taggable(const Rig& r) { return !r.local && r.owner && r.actor >= 0 && !r.tagged; }

Vec3 HitPoint(const World& w, const Rig& r) { return un::Dist(w.headPos, r.head) <= un::Dist(w.headPos, r.body) ? r.head : r.body; }

bool Behind(const World& w, const Rig& r, Vec3& out) {
    Vec3 fwd = un::Rotate(r.headRot, Vec3{0.0f, 0.0f, 1.0f});
    fwd.y = 0.0f;
    if (!un::Finite(fwd) || un::Len(fwd) < 0.2f) {
        fwd = un::Sub(r.head, w.headPos);
        fwd.y = 0.0f;
    }
    fwd = un::Norm(fwd);
    if (un::Len(fwd) < 0.5f) fwd = {0.0f, 0.0f, 1.0f};
    Vec3 side = un::Norm(un::Cross(Vec3{0.0f, 1.0f, 0.0f}, fwd));
    Vec3 back = un::Mul(fwd, -1.0f);
    const Vec3 dirs[] = {back,
                         un::Norm(un::Add(back, side)),
                         un::Norm(un::Sub(back, side)),
                         side,
                         un::Mul(side, -1.0f),
                         Vec3{0.0f, 1.0f, 0.0f},
                         fwd};
    float off = 0.75f * std::max(w.scale, r.scale);
    float room = 0.22f * w.scale;
    int mask = WalkMask(w);
    for (const Vec3& d : dirs) {
        Vec3 spot = un::Add(r.head, un::Mul(d, off));
        if (!un::Finite(spot) || Blocked(r.head, spot, mask) || !Roomy(spot, room, mask)) continue;
        out = spot;
        return true;
    }
    return false;
}

bool Jump(const World& w, Vec3 spot) {
    if (!w.player || !teleportTo.ok()) return false;
    un::Quat keep = un::Rotation(w.player);
    uint8_t keepVelocity = 0, center = 1;
    bool ok = false;
    teleportTo.Call(w.player, {&spot, &keep, &keepVelocity, &center}, &ok);
    return ok;
}

void Hover(const World& w) {
    if (!w.rb) return;
    Vec3 still{};
    setVelocity.Call(w.rb, {&still});
}

bool StartHunt(const World& w, const Rig& r, bool all, double now) {
    Vec3 spot;
    if (!Behind(w, r, spot) || !Jump(w, spot)) return false;
    hunt = Hunt{};
    hunt.active = true;
    hunt.all = all;
    hunt.actor = r.actor;
    hunt.hops = 1;
    hunt.at = now;
    return true;
}

void EndHunt(bool failed, double now) {
    if (failed && hunt.all && hunt.actor >= 0) skipUntil[hunt.actor] = now + kSkip;
    hunt = Hunt{};
}

void HuntTick(const Ctx& c, const World& w, bool allowed) {
    if (!hunt.active) return;
    const Rig* r = FindRig(w, hunt.actor);
    if (!allowed || !w.meTagged || !r || r->tagged) {
        EndHunt(false, c.now);
        return;
    }
    double since = c.now - hunt.at;
    if (since < 0.15) {
        Hover(w);
        return;
    }
    float most = MostDistance(w.tagger) * std::sqrt(w.scale) * 0.97f;
    Vec3 hit = HitPoint(w, *r);
    if (most <= 0.0f || un::Dist(w.headPos, hit) > most) {
        Vec3 spot;
        if (hunt.hops >= kHops || !Behind(w, *r, spot) || !Jump(w, spot)) {
            EndHunt(true, c.now);
            return;
        }
        ++hunt.hops;
        hunt.at = c.now;
        return;
    }
    if (since >= kSettle && Tag(w, *r, hit, false, c.now)) {
        EndHunt(false, c.now);
        return;
    }
    if (since > kSettle + kTagFor) {
        EndHunt(true, c.now);
        return;
    }
    Hover(w);
}

void GunTick(const Ctx& c, const World& w, bool on) {
    gun.beam = Beam{};
    const gt::Hand& h = w.right;
    if (w.rTrigger < 0.3f) gun.armed = true;
    if (!on || !h.valid || w.rGrip < 0.6f || c.handBusy || !un::Finite(h.aim)) return;
    const Rig* pick = nullptr;
    float best = 1e9f;
    for (const Rig& r : w.rigs) {
        if (!Taggable(r)) continue;
        Vec3 to = un::Sub(r.head, h.pos);
        float along = un::Dot(to, h.aim);
        if (along < 0.3f * w.scale) continue;
        float off = un::Len(un::Sub(to, un::Mul(h.aim, along)));
        float angle = std::atan2(off, along);
        if (off > 0.6f * std::max(w.scale, r.scale) && angle > 0.07f) continue;
        if (angle < best) {
            best = angle;
            pick = &r;
        }
    }
    gun.beam.show = true;
    gun.beam.from = h.pos;
    gun.beam.locked = pick != nullptr;
    gun.beam.to = pick ? pick->head : un::Add(h.pos, un::Mul(h.aim, 40.0f * w.scale));
    if (!pick || !gun.armed || w.rTrigger < 0.6f) return;
    gun.armed = false;
    if (hunt.active) return;
    if (!TagMode(w) || !w.meTagged) {
        c.Note("Teleport tag gun: you have to be it to tag");
        return;
    }
    if (!StartHunt(w, *pick, false, c.now)) c.Note("Teleport tag gun: no room next to that player");
}

void AllTick(const Ctx& c, const World& w, bool on) {
    for (auto it = skipUntil.begin(); it != skipUntil.end();) it = it->second <= c.now ? skipUntil.erase(it) : std::next(it);
    if (!on || hunt.active || !TagMode(w) || !w.meTagged || c.now < nextAll) return;
    const Rig* pick = nullptr;
    for (const Rig& r : w.rigs) {
        if (!Taggable(r) || skipUntil.count(r.actor)) continue;
        if (!pick || r.dist < pick->dist) pick = &r;
    }
    if (!pick) return;
    nextAll = c.now + 0.3;
    if (!StartHunt(w, *pick, true, c.now)) skipUntil[pick->actor] = c.now + kSkip;
}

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
    if (id == "tp_tag_gun" || id == "tag_all")
        return Resolve() && teleportTo.ok() && walkLayers.ok() && raycast.ok() && checkSphere.ok() && setVelocity.ok();
    for (const char* k : kIds)
        if (id == k) return Resolve() && (id.rfind("flick", 0) != 0 || (turnParent.ok() && controllerOf.ok()));
    return false;
}

Beam GunBeam() { return gun.beam; }

void Tick(const Ctx& c) {
    if (!c.w) return;
    const World& w = *c.w;
    if (!w.ready || c.stopping) {
        ResetTracks();
        hunt = Hunt{};
        gun = Gun{};
        return;
    }
    bool gunOn = c.on("tp_tag_gun"), allOn = c.on("tag_all");
    GunTick(c, w, gunOn);
    HuntTick(c, w, TagMode(w) && (hunt.all ? allOn : gunOn));
    AllTick(c, w, allOn);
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
    hunt = Hunt{};
    gun = Gun{};
    skipUntil.clear();
    nextAll = 0.0;
}

void Action(const std::string&, const std::vector<std::string>&, const Ctx&) {}

std::string Result(const std::string&, const std::vector<std::string>&) { return {}; }

}
