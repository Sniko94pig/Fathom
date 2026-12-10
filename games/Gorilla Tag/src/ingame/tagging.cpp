#include "ingame/groups.h"
#include "ingame/gt.h"
#include <algorithm>
#include <climits>
#include <cmath>
#include <deque>
#include <string>
#include <unordered_map>

namespace gttag {

namespace {

using gt::Ctx;
using gt::Rig;
using gt::World;
using un::Vec3;

const char* const kIds[] = {"tag_aura",    "tag_aura_range", "reach",     "flick_tag",     "flick_left", "flick_right", "flick_speed",
                            "flick_range", "flick_aim",      "flick_trigger", "tp_tag_gun", "tag_gun",    "tag_all"};
const double kSettle = 0.7;
const double kChase = 5.0;
const double kConfirm = 2.0;
const double kHome = 2.0;
const double kSkip = 10.0;
const double kLand = 0.08;
const double kRetry = 0.1;
const double kSwing = 0.2;
const double kGrace = 0.25;
const int kHops = 12;
const int kLandFrames = 2;
const int kSettleFrames = 24;
const int kIgnoreTriggers = 1;
const size_t kTrailMax = 2000;
const float kFarthest = 3.0f;
const float kMasterRange = 6.0f;
const float kSafeShare = 0.5f;
const float kRunner = 1.5f;
const float kLeadTime = 0.15f;
const float kCoolDown = 5.0f;

un::Fn tryToTag("GorillaTagger", "TryToTag",
                {"VRRig", "UnityEngine.Vector3", "System.Boolean", "System.Boolean", "System.Single", "NetPlayer&", "NetPlayer&"});
un::Fd maxDistance("GorillaTagger", "maxTagDistance");
un::Fn localTag("GorillaGameManager", "LocalTag", {"NetPlayer", "NetPlayer", "System.Boolean", "System.Boolean"});
un::Fn reportTag("GorillaGameModes.GameMode", "ReportTag", {"NetPlayer"});
un::Fn modeActive("GorillaGameModes.GameMode", "get_ActiveGameMode", 0);
un::Fn managerType("GorillaGameManager", "GameType", 0);
un::Fd coolDown("GorillaTagManager", "tagCoolDown");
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
un::Fd stiltData("GorillaTagger", "stiltTagData");
un::Fd stiltNow("GorillaTagger/StiltTagData", "hasCurrentPosition");
un::Fd stiltLast("GorillaTagger/StiltTagData", "hasLastPosition");
un::Fd stiltTag("GorillaTagger/StiltTagData", "canTag");
un::Fd stiltStun("GorillaTagger/StiltTagData", "canStun");
const int kHeader = (int)(2 * sizeof(void*));
int stiltSize = -1;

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
    bool back = false;
    int actor = -1;
    int hops = 0;
    int frame = -1;
    double at = 0.0;
    double started = 0.0;
    double retryAt = 0.0;
    std::string name;
};

struct Trip {
    bool pending = false;
    Vec3 home;
    double blockedAt = -1.0;
};

struct Wait {
    int actor = -1;
    double at = -1.0;
    std::string name;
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

struct Spot {
    Vec3 pos;
    double at = 0.0;
    int frame = -1;
};

struct Pace {
    Vec3 pos;
    Vec3 vel;
    double at = -1.0;
};

struct Swing {
    Vec3 dir;
    Vec3 from;
    float speed = 0.0f;
    double at = -1.0;
};

std::vector<Recent> recent;
std::deque<double> sent;
Hunt hunt;
Trip trip;
Wait wait;
Gun gun;
std::unordered_map<int, double> skipUntil;
double nextAll = 0.0;
double calmAt = 0.0;
Vec3 lastHead;
bool haveHead = false;
Track tracks[2];
un::Quat frameRot;
Vec3 lastEye;
bool haveEye = false;
Swing swings[2];
double triggerAt[2] = {-1.0, -1.0};
std::deque<Spot> trail;
double trailSince = -1.0;
int trailFrame = -1;
std::unordered_map<int, Pace> paces;
double pauseUntil = 0.0;
int wasIt = -1;
mono::Class* tagManager = nullptr;
bool tagManagerLooked = false;

int FramesSince(int then, int now) { return then < 0 || now < 0 || now < then ? INT_MAX : now - then; }

void ResetTracks() {
    for (Track& t : tracks) {
        t.have = false;
        t.vel = {};
    }
    for (Swing& s : swings) s = Swing{};
    triggerAt[0] = triggerAt[1] = -1.0;
    haveEye = false;
}

void ForgetTrail() {
    trail.clear();
    trailSince = -1.0;
    trailFrame = -1;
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
    return std::min(v, kFarthest);
}

float Reach(const World& w) { return kFarthest * std::sqrt(w.scale) * 0.97f; }

bool Paused(double now) { return now < pauseUntil; }

bool Tag(const World& w, const Rig& r, Vec3 hitPos, bool leftHand, double now) {
    if (!w.tagger || !r.owner || r.local || Paused(now)) return false;
    if (MostDistance(w.tagger) <= 0.0f || !CanSend(r.actor, now)) return false;
    float most = kFarthest;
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
            swings[i] = Swing{};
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

void TrackSwings(const Ctx& c, const World& w) {
    const gt::Hand* hands[2] = {&w.left, &w.right};
    const float triggers[2] = {w.lTrigger, w.rTrigger};
    for (int i = 0; i < 2; ++i) {
        if (triggers[i] >= 0.5f) triggerAt[i] = c.now;
        Swing& s = swings[i];
        if (s.at >= 0.0 && c.now - s.at > kSwing) s = Swing{};
        const Track& t = tracks[i];
        if (!t.have || !hands[i]->valid) continue;
        Vec3 v = un::Rotate(frameRot, t.vel);
        float speed = un::Len(v);
        if (!un::Finite(v) || speed < 0.05f || speed > 20.0f * w.scale || speed < s.speed) continue;
        s.dir = un::Mul(v, 1.0f / speed);
        s.from = hands[i]->pos;
        s.speed = speed;
        s.at = c.now;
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

float SegDist(Vec3 p1, Vec3 q1, Vec3 p2, Vec3 q2) {
    Vec3 d1 = un::Sub(q1, p1), d2 = un::Sub(q2, p2), r = un::Sub(p1, p2);
    float a = un::Dot(d1, d1), e = un::Dot(d2, d2), f = un::Dot(d2, r);
    float s = 0.0f, t = 0.0f;
    const float eps = 1e-8f;
    if (a > eps && e > eps) {
        float b = un::Dot(d1, d2), c = un::Dot(d1, r), denom = a * e - b * b;
        s = denom > eps ? std::clamp((b * f - c * e) / denom, 0.0f, 1.0f) : 0.0f;
        t = (b * s + f) / e;
        if (t < 0.0f) {
            t = 0.0f;
            s = std::clamp(-c / a, 0.0f, 1.0f);
        } else if (t > 1.0f) {
            t = 1.0f;
            s = std::clamp((b - c) / a, 0.0f, 1.0f);
        }
    } else if (a > eps) {
        s = std::clamp(-un::Dot(d1, r) / a, 0.0f, 1.0f);
    } else if (e > eps) {
        t = std::clamp(f / e, 0.0f, 1.0f);
    }
    return un::Dist(un::Add(p1, un::Mul(d1, s)), un::Add(p2, un::Mul(d2, t)));
}

bool StiltLayout() {
    if (stiltSize < 0) {
        stiltSize = 0;
        un::Fd* fields[] = {&stiltNow, &stiltLast, &stiltTag, &stiltStun};
        bool good = stiltData.ok() && !stiltData.isStatic;
        int need = 0;
        for (un::Fd* f : fields) {
            if (!f->ok() || f->isStatic || f->size != 1 || f->off < kHeader)
                good = false;
            else
                need = std::max(need, f->off - kHeader + 1);
        }
        mono::Class* sc = good ? un::Cls("GorillaTagger/StiltTagData") : nullptr;
        int n = sc && mono::IsValueType(sc) ? mono::ClassSize(sc) : 0;
        if (good && n >= need) stiltSize = n;
    }
    return stiltSize > 0;
}

bool StiltsOut(const World& w) {
    if (!StiltLayout()) return true;
    mono::Object* arr = w.tagger ? stiltData.Ref(w.tagger) : nullptr;
    if (!arr) return false;
    const char* base = (const char*)mono::Data(arr, stiltSize);
    if (!base) return false;
    size_t n = mono::Length(arr);
    for (size_t i = 0; i < n; ++i) {
        const char* e = base + i * (size_t)stiltSize;
        bool out = e[stiltNow.off - kHeader] || e[stiltLast.off - kHeader];
        if (out && (e[stiltTag.off - kHeader] || e[stiltStun.off - kHeader])) return true;
    }
    return false;
}

bool SafeJump(const World& w, Vec3 spot, int target) {
    const gt::Hand* hands[2] = {&w.left, &w.right};
    if (!w.headValid || !un::Finite(w.headPos) || !un::Finite(spot) || !hands[0]->valid || !hands[1]->valid || StiltsOut(w)) return false;
    Vec3 move = un::Sub(spot, w.headPos);
    Vec3 from[9], to[9];
    Vec3 ends[3] = {spot, un::Add(hands[0]->pos, move), un::Add(hands[1]->pos, move)};
    int n = 0;
    from[n] = w.headPos;
    to[n++] = spot;
    for (int i = 0; i < 2; ++i) {
        const Vec3& start = hands[i]->pos;
        const Vec3& end = ends[i + 1];
        from[n] = start;
        to[n++] = end;
        from[n] = spot;
        to[n++] = end;
        from[n] = spot;
        to[n++] = start;
        from[n] = w.headPos;
        to[n++] = end;
    }
    float reach = std::max(MostDistance(w.tagger), 2.2f) * std::sqrt(w.scale);
    for (const Rig& r : w.rigs) {
        if (r.local || !r.owner || r.tagged) continue;
        float s = std::max(r.scale, 0.1f);
        if (std::min(un::Dist(spot, r.head), un::Dist(spot, r.body)) > reach + 0.6f * s) continue;
        Vec3 top = r.head;
        top.y += 0.15f * s;
        Vec3 bottom = r.body.y < r.head.y ? r.body : r.head;
        bottom.y = std::min(bottom.y - 0.45f * s, r.head.y - 0.8f * s);
        float zone = 0.3f * s + 0.15f * w.scale;
        for (int i = 0; i < n; ++i)
            if (SegDist(from[i], to[i], top, bottom) < zone) return false;
        if (r.actor >= 0 && r.actor == target) continue;
        float keep = 0.3f * s + 1.0f * w.scale;
        for (const Vec3& p : ends)
            if (SegDist(p, p, top, bottom) < keep) return false;
    }
    return true;
}

Vec3 Turn(Vec3 v, float a) {
    float c = std::cos(a), s = std::sin(a);
    return Vec3{v.x * c + v.z * s, 0.0f, v.z * c - v.x * s};
}

Vec3 MyRoot(const World& w) {
    for (const Rig& r : w.rigs)
        if (r.local) return r.body;
    return w.headPos;
}

void Remember(const Ctx& c, const World& w) {
    Vec3 me = MyRoot(w);
    if (!w.inRoom || !w.headValid || !un::Finite(me) || trail.size() >= kTrailMax) {
        ForgetTrail();
        if (!w.inRoom || !w.headValid || !un::Finite(me)) return;
    }
    if (trailSince < 0.0) {
        trailSince = c.now;
        trailFrame = c.frame;
    }
    trail.push_back({me, c.now, c.frame});
    while (trail.size() > 1 && c.now - trail.front().at > kSettle && FramesSince(trail.front().frame, c.frame) > kSettleFrames) trail.pop_front();
}

float SafeRange(const World& w) {
    float s = w.scale;
    return kSafeShare * kMasterRange * std::min(s, std::sqrt(s));
}

bool Settled(const Ctx& c, const World& w, const Rig& r) {
    if (trail.empty() || trailSince < 0.0 || c.now - trailSince <= kSettle || FramesSince(trailFrame, c.frame) <= kSettleFrames) return false;
    float range = SafeRange(w);
    for (const Spot& s : trail)
        if (!(un::Dist(s.pos, r.body) <= range)) return false;
    return true;
}

void WatchPaces(const Ctx& c, const World& w) {
    for (const Rig& r : w.rigs) {
        if (r.local || !r.owner || r.actor < 0 || !un::Finite(r.body)) continue;
        Pace& p = paces[r.actor];
        double gap = c.now - p.at;
        if (p.at < 0.0 || gap < 0.0 || gap > 0.5) {
            p = Pace{r.body, {}, c.now};
            continue;
        }
        if (gap < 0.05) continue;
        Vec3 v = un::Mul(un::Sub(r.body, p.pos), (float)(1.0 / gap));
        bool sane = un::Finite(v) && un::Len(v) <= 20.0f * std::max(r.scale, 0.1f);
        p.vel = sane ? un::Lerp(p.vel, v, 0.6f) : Vec3{};
        p.pos = r.body;
        p.at = c.now;
    }
    for (auto it = paces.begin(); it != paces.end();) it = c.now - it->second.at > 2.0 ? paces.erase(it) : std::next(it);
}

Vec3 Lead(const Rig& r) {
    auto it = paces.find(r.actor);
    if (it == paces.end()) return {};
    Vec3 v = it->second.vel;
    v.y = 0.0f;
    return un::Finite(v) && un::Len(v) >= kRunner * std::max(r.scale, 0.1f) ? v : Vec3{};
}

float CoolDown(const World& w) {
    if (!tagManagerLooked) {
        tagManagerLooked = true;
        tagManager = un::Cls("GorillaTagManager");
    }
    float v = kCoolDown;
    if (w.game && tagManager && coolDown.ok() && !coolDown.isStatic && un::IsA(w.game, tagManager)) v = coolDown.Get<float>(w.game, kCoolDown);
    return std::isfinite(v) ? std::clamp(v, 0.0f, 10.0f) : kCoolDown;
}

void WatchTurn(const Ctx& c, const World& w) {
    if (!TagMode(w)) {
        wasIt = -1;
        pauseUntil = 0.0;
        return;
    }
    int it = w.meTagged ? 1 : 0;
    if (wasIt == 0 && it == 1) {
        bool others = false;
        for (const Rig& r : w.rigs)
            if (!r.local && r.owner && r.tagged) others = true;
        if (!others) pauseUntil = c.now + CoolDown(w) + 0.1;
    }
    wasIt = it;
}

bool Landing(const World& w, const Rig& r, Vec3 lead, Vec3& out) {
    float most = Reach(w);
    if (!(most > 0.0f) || !w.headValid) return false;
    float speed = un::Len(lead);
    Vec3 toMe = un::Sub(w.headPos, r.head);
    toMe.y = 0.0f;
    if (speed > 0.0f) {
        toMe = un::Mul(lead, 1.0f / speed);
    } else if (!un::Finite(toMe) || un::Len(toMe) < 0.05f * w.scale) {
        toMe = un::Rotate(r.headRot, Vec3{0.0f, 0.0f, 1.0f});
        toMe.y = 0.0f;
    }
    toMe = un::Norm(toMe);
    if (!un::Finite(toMe) || un::Len(toMe) < 0.5f) toMe = {0.0f, 0.0f, 1.0f};
    float off = std::min(1.3f * std::max(w.scale, r.scale), 0.65f * most);
    if (speed > 0.0f) off = std::min(0.85f * most, off + speed * kLeadTime);
    float room = 0.22f * w.scale;
    int mask = WalkMask(w);
    const float turns[] = {0.0f, 0.6f, -0.6f, 1.2f, -1.2f, 1.9f, -1.9f, 3.14159265f};
    for (int i = 0; i < 9; ++i) {
        Vec3 d = i < 8 ? Turn(toMe, turns[i]) : Vec3{0.0f, 1.0f, 0.0f};
        Vec3 spot = un::Add(r.head, un::Mul(d, off));
        if (!SafeJump(w, spot, r.actor) || Blocked(r.head, spot, mask) || !Roomy(spot, room, mask)) continue;
        out = spot;
        return true;
    }
    return false;
}

void WatchHead(const World& w, double now) {
    bool seen = w.headValid && un::Finite(w.headPos);
    if (seen && (!haveHead || un::Dist(w.headPos, lastHead) > 2.0f * w.scale)) calmAt = std::max(calmAt, now + kSettle);
    lastHead = w.headPos;
    haveHead = seen;
}

bool Jump(const World& w, Vec3 spot, double now) {
    calmAt = std::max(calmAt, now + kSettle);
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

bool StartHunt(const Ctx& c, const World& w, const Rig& r, bool all, bool back, const char* name) {
    Vec3 home = w.headPos;
    Vec3 spot;
    if ((back && !un::Finite(home)) || !Landing(w, r, Lead(r), spot) || !Jump(w, spot, c.now)) return false;
    hunt = Hunt{};
    hunt.active = true;
    hunt.all = all;
    hunt.back = back;
    hunt.actor = r.actor;
    hunt.hops = 1;
    hunt.at = c.now;
    hunt.started = c.now;
    hunt.frame = c.frame;
    hunt.name = name;
    if (back) {
        trip = Trip{};
        trip.pending = true;
        trip.home = home;
    }
    return true;
}

void EndHunt(const Ctx& c, bool failed) {
    if (failed && hunt.all && hunt.actor >= 0) skipUntil[hunt.actor] = c.now + kSkip;
    if (failed && !hunt.all && !hunt.name.empty()) c.Note(hunt.name + ": they got away");
    hunt = Hunt{};
}

bool Landed(const Ctx& c) {
    double since = c.now - hunt.at;
    if (c.frame < 0 || hunt.frame < 0) return since >= 0.15;
    return since >= kLand && FramesSince(hunt.frame, c.frame) >= kLandFrames;
}

void HuntTick(const Ctx& c, const World& w, bool allowed) {
    if (!hunt.active) return;
    const Rig* r = FindRig(w, hunt.actor);
    if (!allowed || !w.meTagged || !r || r->tagged) {
        EndHunt(c, false);
        return;
    }
    if (c.now - hunt.started > kChase) {
        EndHunt(c, true);
        return;
    }
    if (!Landed(c)) {
        Hover(w);
        return;
    }
    Vec3 hit = HitPoint(w, *r);
    if (un::Dist(w.headPos, hit) > Reach(w)) {
        if (hunt.hops >= kHops) {
            EndHunt(c, true);
            return;
        }
        if (c.now >= hunt.retryAt) {
            Vec3 spot;
            if (Landing(w, *r, Lead(*r), spot) && Jump(w, spot, c.now)) {
                ++hunt.hops;
                hunt.at = c.now;
                hunt.frame = c.frame;
                return;
            }
            hunt.retryAt = c.now + kRetry;
        }
        Hover(w);
        return;
    }
    if (Settled(c, w, *r) && Tag(w, *r, hit, false, c.now)) {
        wait = Wait{};
        wait.actor = hunt.actor;
        wait.at = c.now;
        if (!hunt.all) wait.name = hunt.name;
        EndHunt(c, false);
        return;
    }
    Hover(w);
}

void WaitTick(const Ctx& c, const World& w) {
    if (wait.at < 0.0) return;
    const Rig* r = w.inRoom ? FindRig(w, wait.actor) : nullptr;
    bool done = !r || r->tagged || !w.meTagged;
    if (!done && c.now >= wait.at && c.now - wait.at < kConfirm) return;
    if (!done && !wait.name.empty()) c.Note(wait.name + ": the game didn't count that tag");
    wait = Wait{};
}

bool Waiting() { return wait.at >= 0.0; }

void TripTick(const Ctx& c, const World& w) {
    if (!trip.pending || hunt.active || Waiting()) return;
    bool stilts = w.inRoom && StiltsOut(w);
    if (stilts || (w.inRoom && w.meTagged && !SafeJump(w, trip.home, -1))) {
        if (trip.blockedAt < 0.0) trip.blockedAt = c.now;
        if (c.now - trip.blockedAt < kHome) {
            Hover(w);
            return;
        }
        trip = Trip{};
        c.Note(stilts ? "Tag gun: you're holding stilts that tag, so you stay here" : "Tag gun: someone is right where you were, so you stay here");
        return;
    }
    Vec3 home = trip.home;
    trip = Trip{};
    if (!Jump(w, home, c.now)) c.Note("Tag gun could not bring you back");
}

void GunTick(const Ctx& c, const World& w, bool on, bool back) {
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
    if (hunt.active || trip.pending || Waiting()) return;
    const char* name = back ? "Tag gun" : "Teleport tag gun";
    if (!TagMode(w) || !w.meTagged) {
        c.Note(std::string(name) + ": you have to be it to tag");
        return;
    }
    if (Paused(c.now)) {
        int left = std::max(1, (int)std::ceil(pauseUntil - c.now));
        c.Note(std::string(name) + ": tags count again in " + std::to_string(left) + (left == 1 ? " second" : " seconds"));
        return;
    }
    if (StiltsOut(w)) {
        c.Note(std::string(name) + ": not while you hold stilts that tag");
        return;
    }
    if (!StartHunt(c, w, *pick, false, back, name)) c.Note(std::string(name) + ": no safe spot next to that player");
}

void AllTick(const Ctx& c, const World& w, bool on) {
    for (auto it = skipUntil.begin(); it != skipUntil.end();) it = it->second <= c.now ? skipUntil.erase(it) : std::next(it);
    if (!on || hunt.active || trip.pending || Waiting() || !TagMode(w) || !w.meTagged || Paused(c.now) || c.now < nextAll || StiltsOut(w)) return;
    const Rig* pick = nullptr;
    for (const Rig& r : w.rigs) {
        if (!Taggable(r) || skipUntil.count(r.actor)) continue;
        if (!pick || r.dist < pick->dist) pick = &r;
    }
    if (!pick) return;
    nextAll = c.now + 0.3;
    if (!StartHunt(c, w, *pick, true, false, "Tag all")) skipUntil[pick->actor] = c.now + kSkip;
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
    f.range = std::clamp(c.value("flick_range", 2.0f), 0.5f, kFarthest) * s;
    f.cone = std::cos(std::clamp(c.value("flick_aim", 25.0f), 10.0f, 45.0f) * 3.14159265f / 180.0f);
    return f;
}

bool Flicked(const Ctx& c, const World& w, const Flick& f, int i, Vec3 hit, float fromHead) {
    if (!f.hand[i] || fromHead > f.range) return false;
    if (i == 1 && c.handBusy) return false;
    const Swing& s = swings[i];
    if (s.at < 0.0 || s.speed < f.speed) return false;
    if (f.trigger && !(triggerAt[i] >= 0.0 && c.now - triggerAt[i] <= kGrace)) return false;
    Vec3 to = un::Sub(hit, s.from);
    float d = un::Len(to);
    if (d > (kFarthest + 0.5f) * w.scale || d < 1e-3f) return false;
    return un::Dot(s.dir, un::Mul(to, 1.0f / d)) > f.cone;
}

}

bool Resolve() { return tryToTag.ok() && localTag.ok() && reportTag.ok() && modeActive.ok() && managerType.ok() && netLocal.ok() && maxDistance.ok(); }

bool Supported(const std::string& id) {
    if (id == "tp_tag_gun" || id == "tag_gun" || id == "tag_all")
        return Resolve() && teleportTo.ok() && walkLayers.ok() && raycast.ok() && checkSphere.ok() && setVelocity.ok() && StiltLayout();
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
        trip = Trip{};
        wait = Wait{};
        gun = Gun{};
        haveHead = false;
        ForgetTrail();
        paces.clear();
        wasIt = -1;
        return;
    }
    WatchHead(w, c.now);
    WatchTurn(c, w);
    Remember(c, w);
    bool farOn = c.on("tag_gun"), gunOn = farOn || c.on("tp_tag_gun"), allOn = c.on("tag_all");
    if (gunOn || allOn)
        WatchPaces(c, w);
    else
        paces.clear();
    WaitTick(c, w);
    GunTick(c, w, gunOn, farOn);
    HuntTick(c, w, TagMode(w) && (hunt.all ? allOn : gunOn));
    TripTick(c, w);
    bool waiting = !hunt.active && Waiting();
    if (waiting) Hover(w);
    AllTick(c, w, allOn && !waiting);
    bool aura = c.on("tag_aura"), flick = c.on("flick_tag");
    if (flick) {
        TrackHands(c, w);
        TrackSwings(c, w);
    } else {
        ResetTracks();
    }
    float reach = std::clamp(c.value("reach", 25.0f) / 25.0f, 1.0f, 3.0f);
    bool reaching = reach > 1.05f;
    if ((!aura && !flick && !reaching) || !TagMode(w) || hunt.active || trip.pending || waiting || c.now < calmAt || Paused(c.now)) return;
    float s = w.scale;
    float most = Reach(w);
    float range = std::clamp(c.value("tag_aura_range", 1.2f), 0.5f, kFarthest) * s;
    Flick fl = FlickSettings(c, s);
    const gt::Hand* hands[2] = {&w.left, &w.right};
    for (const Rig& r : w.rigs) {
        if (r.local || !r.owner) continue;
        Vec3 hit = HitPoint(w, r);
        float fromHead = un::Dist(w.headPos, hit);
        if (fromHead > most) continue;
        bool go = false, left = false;
        int flicked = -1;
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
                flicked = i;
            }
        }
        if (go && Tag(w, r, hit, left, c.now) && flicked >= 0) swings[flicked] = Swing{};
    }
}

void Release(const Ctx&) {
    ResetTracks();
    recent.clear();
    hunt = Hunt{};
    trip = Trip{};
    wait = Wait{};
    gun = Gun{};
    skipUntil.clear();
    nextAll = 0.0;
    calmAt = 0.0;
    haveHead = false;
    ForgetTrail();
    paces.clear();
    pauseUntil = 0.0;
    wasIt = -1;
}

void Action(const std::string&, const std::vector<std::string>&, const Ctx&) {}

std::string Result(const std::string&, const std::vector<std::string>&) { return {}; }

}
