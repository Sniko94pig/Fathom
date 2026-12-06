#include "ingame/groups.h"
#include "ingame/gt.h"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <deque>
#include <string>
#include <unordered_map>
#include <vector>

namespace gtmove {

namespace {

using gt::Ctx;
using gt::World;
using un::Quat;
using un::Vec3;

struct Hit {
    Vec3 point, normal;
    uint32_t face = 0;
    float distance = 0.0f;
    float uv[2] = {0, 0};
    int collider = 0;
};
static_assert(sizeof(Hit) == 44, "RaycastHit layout");

struct Bounds {
    Vec3 center, extents;
};

struct Ray {
    Vec3 origin, dir;
};

struct Motion {
    Vec3 v;
    bool set = false;
    void Put(Vec3 nv) {
        if (!un::Finite(nv)) return;
        v = nv;
        set = true;
    }
};

struct Touches {
    bool on[2] = {false, false};
    bool real[2] = {false, false};
    bool tree[2] = {false, false};
    bool branchy[2] = {false, false};
    Hit hit[2];
    int mat[2] = {-1, -1};
    mono::Object* over[2] = {nullptr, nullptr};
    std::string material[2];
    bool Any() const { return on[0] || on[1]; }
};

const char* const kIds[] = {"fly",        "jetpack",     "fly_steps", "noclip",   "platforms", "sticky_platforms", "wall_climb",
                            "tree_climb", "auto_branch", "no_slip",   "long_arms", "player_speed", "legit_speed",  "jump_power"};
const int kQueryIgnoreTriggers = 1;
const double kNoclipHold = 4.0;
const int kStepSounds[] = {0, 7, 8, 9, 14, 31, 32, 94, 99, 189, 197, 198};
const int kRpcOthers = 1;
const int kModeAmbush = 4;
const int kHeader = (int)(2 * sizeof(void*));

un::Fd jumpMult("GorillaLocomotion.GTPlayer", "_jumpMultiplier");
un::Fd jumpLimit("GorillaLocomotion.GTPlayer", "maxJumpSpeed");
un::Fd slideFactor("GorillaLocomotion.GTPlayer", "defaultSlideFactor");
un::Fd iceLimit("GorillaLocomotion.GTPlayer", "iceThreshold");
un::Fd frozenFlag("GorillaLocomotion.GTPlayer", "<IsFrozen>k__BackingField");
un::Fd walkLayers("GorillaLocomotion.GTPlayer", "locomotionEnabledLayers");
un::Fd matDatas("GorillaLocomotion.GTPlayer", "materialDatasSO");
un::Fd soDatas("GorillaTag.MaterialDatasSO", "datas");
un::Fd matOverride("GorillaLocomotion.GTPlayer/MaterialData", "overrideSlidePercent");
un::Fd matSlide("GorillaLocomotion.GTPlayer/MaterialData", "slidePercent");
un::Fd matNameField("GorillaLocomotion.GTPlayer/MaterialData", "matName");
un::Fd surfaceSlide("GorillaSurfaceOverride", "slidePercentageOverride");
un::Fd surfaceIndex("GorillaSurfaceOverride", "overrideIndex");
un::Fn touching("GorillaLocomotion.GTPlayer", "IsHandTouching", 1);
un::Fn tapData("GorillaLocomotion.GTPlayer", "GetHandTapData", 9);
un::Fn getHandOffset("GorillaLocomotion.GTPlayer", "GetHandOffset", 1);
un::Fn getHandRot("GorillaLocomotion.GTPlayer", "GetHandRotOffset", 1);
un::Fn setHandOffsets("GorillaLocomotion.GTPlayer", "SetHandOffsets", 3);
un::Fn armGet("GorillaLocomotion.GTPlayer", "get_MaxArmLengthAllowed", 0);
un::Fn armSet("GorillaLocomotion.GTPlayer", "set_MaxArmLengthAllowed", 1);
un::Fn controller("GorillaLocomotion.GTPlayer", "GetControllerTransform", 1);
un::Fn gravityGet("GorillaLocomotion.GTPlayerTransform", "get_IgnoreGravityForce", 0);
un::Fn gravitySet("GorillaLocomotion.GTPlayerTransform", "set_IgnoreGravityForce", 1);
un::Fn setVelocity("UnityEngine.Rigidbody", "set_linearVelocity", 1);
un::Fn modeActive("GorillaGameModes.GameMode", "get_ActiveGameMode", 0);
un::Fd fastLimit("GorillaGameManager", "fastJumpLimit");
un::Fd fastMult("GorillaGameManager", "fastJumpMultiplier");
un::Fn primitive("UnityEngine.GameObject", "CreatePrimitive", 1);
un::Fn overlap("UnityEngine.Physics", "OverlapSphere", {"UnityEngine.Vector3", "System.Single", "System.Int32", "UnityEngine.QueryTriggerInteraction"});
un::Fn raycast("UnityEngine.Physics", "Raycast",
               {"UnityEngine.Vector3", "UnityEngine.Vector3", "UnityEngine.RaycastHit&", "System.Single", "System.Int32", "UnityEngine.QueryTriggerInteraction"});
un::Fn colliderBounds("UnityEngine.Collider", "get_bounds", 0);
un::Fn closestPoint("UnityEngine.Collider", "ClosestPoint", 1);
un::Fn colliderRay("UnityEngine.Collider", "Raycast", {"UnityEngine.Ray", "UnityEngine.RaycastHit&", "System.Single"});
un::Fn meshConvex("UnityEngine.MeshCollider", "get_convex", 0);
un::Fn hitCollider("UnityEngine.RaycastHit", "get_collider", 0);
un::Fn parentOf("UnityEngine.Transform", "get_parent", 0);
un::Fn sharedMats("UnityEngine.Renderer", "get_sharedMaterials", 0);
un::Fn setSharedMat("UnityEngine.Renderer", "set_sharedMaterial", 1);
un::Fn rendererShadows("UnityEngine.Renderer", "set_shadowCastingMode", 1);
un::Fn graphicDefault("UnityEngine.UI.Graphic", "get_defaultGraphicMaterial", 0);
un::Fn matCtor("UnityEngine.Material", ".ctor", {"UnityEngine.Material"});
un::Fn matColor("UnityEngine.Material", "SetColor", {"System.String", "UnityEngine.Color"});
un::Fn matFloat("UnityEngine.Material", "SetFloat", {"System.String", "System.Single"});
un::Fn matQueue("UnityEngine.Material", "set_renderQueue", 1);
un::Fn setFlags("UnityEngine.Object", "set_hideFlags", 1);
un::Fn addHold("GorillaLocomotion.GTPlayer", "AddHandHold", 6);
un::Fn removeHold("GorillaLocomotion.GTPlayer", "RemoveHandHold", 2);
un::Fd activeHold("GorillaLocomotion.GTPlayer", "activeHandHold");
un::Fd secondHold("GorillaLocomotion.GTPlayer", "secondaryHandHold");
un::Fd holdGrabber("GorillaLocomotion.GTPlayer/HandHoldState", "grabber");
un::Fd holdObject("GorillaLocomotion.GTPlayer/HandHoldState", "objectHeld");
un::Fd interactor("EquipmentInteractor", "instance");
un::Fd leftClimber("EquipmentInteractor", "leftClimber");
un::Fd rightClimber("EquipmentInteractor", "rightClimber");
un::Fd climberGrabber("GorillaLocomotion.Climbing.GorillaHandClimber", "grabber");
un::Fd climberBusy("GorillaLocomotion.Climbing.GorillaHandClimber", "isClimbing");
un::Fd grabberHolding("GorillaGrabber", "currentGrabbable");
un::Fd leftItem("EquipmentInteractor", "leftHandHeldEquipment");
un::Fd rightItem("EquipmentInteractor", "rightHandHeldEquipment");
un::Fd headCol("GorillaLocomotion.GTPlayer", "headCollider");
un::Fd bodyCol("GorillaLocomotion.GTPlayer", "bodyCollider");
un::Fn ignorePair("UnityEngine.Physics", "IgnoreCollision", {"UnityEngine.Collider", "UnityEngine.Collider", "System.Boolean"});
un::Fn fixedStep("UnityEngine.Time", "get_fixedDeltaTime", 0);
un::Fn myRigView("GorillaTagger", "get_myVRRig", 0);
un::Fn photonView("NetworkView", "get_GetView", 0);
un::Fn sendRpc("Photon.Pun.PhotonView", "RPC", {"System.String", "Photon.Pun.RpcTarget", "System.Object[]"});
un::Fn packDir("Utils", "PackVector3ToLong", {"UnityEngine.Vector3"});
un::Fn arraySet("System.Array", "SetValue", {"System.Object", "System.Int32"});
un::Fn tapLocal("VRRig", "PlayHandTapLocal", {"System.Int32", "System.Boolean", "System.Single"});
un::Fn tapVolume("GorillaTagger", "get_DefaultHandTapVolume", 0);
un::Fd lastTapSound("GorillaTagger", "audioClipIndex");
un::Fd speedToVolume("VRRig", "handSpeedToVolumeModifier");
un::Fd overlayFlag("GorillaLocomotion.GTPlayer", "inOverlay");
un::Fd minCast("GorillaLocomotion.GTPlayer", "minimumRaycastDistance");
un::Fn resetHands("GorillaLocomotion.GTPlayer", "ResetHands", 0);
un::Fn excludeGet("UnityEngine.Collider", "get_excludeLayers", 0);
un::Fn excludeSet("UnityEngine.Collider", "set_excludeLayers", 1);
un::Fn sphereRadius("UnityEngine.SphereCollider", "get_radius", 0);
un::Fn sphereCenter("UnityEngine.SphereCollider", "get_center", 0);
un::Fn capRadius("UnityEngine.CapsuleCollider", "get_radius", 0);
un::Fn capHeight("UnityEngine.CapsuleCollider", "get_height", 0);
un::Fn toWorld("UnityEngine.Transform", "TransformPoint", {"UnityEngine.Vector3"});
un::Fn checkSphere("UnityEngine.Physics", "CheckSphere", {"UnityEngine.Vector3", "System.Single", "System.Int32", "UnityEngine.QueryTriggerInteraction"});
un::Fn playerDown("GorillaLocomotion.GTPlayerTransform", "get_Down", 0);
un::Fn netInRoom("NetworkSystem", "get_InRoom", 0);

struct FlyState {
    bool active = false;
    bool gravityWas = false;
} fly;

float jetRamp = 0.0f;

struct StepState {
    double next = -1.0;
    double lastAny = -1000.0;
    double lastHand[2] = {-1000.0, -1000.0};
    int hand = 0;
    std::deque<double> sent;
    uint32_t seed = 0x9E3779B9u;
} steps;

struct NoclipState {
    bool active = false;
    int mask = 0, headWas = 0, bodyWas = 0;
    un::Hold player, head, body;
    bool holding = false;
    bool gravityWas = false;
    bool settling = false;
    bool told = false;
    int settleFrame = -1;
    double settleAt = 0.0;
    double stuckSince = -1.0;
} noclip;

enum class Spot { Clear, Inside, Under };

struct Platform {
    un::Hold go;
    bool held = false;
    bool apart = false;
    bool placed = false;
    int collider = 0;
    Vec3 spot;
};
Platform platforms[2];
un::Hold platformMat;

struct Stick {
    bool down = false;
    bool waiting = false;
    bool held = false;
    bool used = false;
    bool free = false;
    bool relOk = false;
    float probe = 0.0f;
    float rise = 0.0f;
    float dy = 0.0f;
    uint64_t order = 0;
    Vec3 rel, letGo;
    un::Hold anchor, spot, grabber, player;
};
Stick sticks[2];
uint64_t stickOrder = 0;

struct Pick {
    bool have = false;
    int id = 0;
    Vec3 point;
};

struct BranchState {
    Pick target;
    float scanIn = 0.0f;
    float hold = 0.0f;
    float armedFor = 0.0f;
    bool armed = false;
    bool waitRelease = false;
    bool flying = false;
    float air = 0.0f;
    float lost = 0.0f;
    bool contact = false;
    Vec3 lastPoint;
    int lastId = 0;
    int grab = 0;
    bool grabTree = false;
    bool grabBranchy = false;
    std::string grabMat;
    bool logged = false;
    double nextLog = 0.0;
} branch;

struct ColliderKinds {
    bool tried = false;
    mono::Class* box = nullptr;
    mono::Class* sphere = nullptr;
    mono::Class* capsule = nullptr;
    mono::Class* mesh = nullptr;
} kinds;

struct DataEdit {
    int index = 0;
    float was = 0.0f, wrote = 0.0f;
};

struct SurfaceEdit {
    un::Hold obj;
    float was = 0.0f, wrote = 0.0f;
};

struct SlipState {
    un::Hold list;
    std::vector<DataEdit> data;
    std::vector<SurfaceEdit> surfaces;
    int lastCollider[2] = {0, 0};
    float rescan = 0.0f;
    int elemSize = -1;
} slip;

gt::Scaled iceState, multState, limitState;

struct Arms {
    bool on = false;
    float k = 1.0f;
    float baseMax = 1.0f;
    float writtenMax = -1.0f;
    Vec3 base[2];
    Quat baseRot[2];
    Vec3 written[2];
} arms;

struct Surface {
    bool tree = false;
    bool treeMats = false;
    bool branchName = false;
    bool trunkName = false;
    bool blocked = false;
    bool concave = false;
    int mats = 0;
    int layer = -1;
    Vec3 extents;
    std::string name, type;
};

struct SurfaceCache {
    std::unordered_map<int, Surface> byId;
    un::Hold list;
    std::vector<std::string> names;
    bool namesRead = false;
} surf;

const std::string kNone;

float Clamp01(float v) { return std::clamp(v, 0.0f, 1.0f); }
float Ease(float dt, float speed) { return 1.0f - std::exp(-speed * std::max(dt, 0.0f)); }

Vec3 Flat(Vec3 v) { return un::Norm(Vec3{v.x, 0.0f, v.z}); }

Vec3 ClampLen(Vec3 v, float most) {
    float l = un::Len(v);
    return l > most && l > 1e-5f ? un::Mul(v, most / l) : v;
}

void SetVel(const World& w, Vec3 v) {
    if (!w.rb || !un::Finite(v)) return;
    setVelocity.Call(w.rb, {&v});
}

std::string Lowered(std::string s) {
    for (char& ch : s) ch = (char)std::tolower((unsigned char)ch);
    return s;
}

bool Contains(const std::string& s, const char* what) { return s.find(what) != std::string::npos; }

bool Touching(const World& w, bool left) {
    uint8_t l = left ? 1 : 0;
    return w.player && touching.Bool(w.player, {&l});
}

Touches ReadTouches(const World& w) {
    Touches t;
    if (!w.player) return t;
    for (int i = 0; i < 2; ++i) {
        if (tapData.ok()) {
            uint8_t left = i == 0 ? 1 : 0;
            int stilt = -1;
            uint8_t touch = 0, slide = 0;
            int mat = -1;
            mono::Object* over = nullptr;
            Hit h;
            Vec3 pos;
            mono::Object* tracker = nullptr;
            bool ok = false;
            tapData.Call(w.player, {&left, &stilt, &touch, &slide, &mat, &over, &h, &pos, &tracker}, &ok);
            if (ok) {
                t.on[i] = touch != 0;
                if (t.on[i]) {
                    t.hit[i] = h;
                    t.real[i] = h.collider != 0 && un::Finite(h.point) && un::Finite(h.normal);
                    t.mat[i] = mat;
                    t.over[i] = over;
                }
                continue;
            }
        }
        t.on[i] = Touching(w, i == 0);
    }
    return t;
}

int WalkMask(const World& w) {
    int m = w.player ? walkLayers.Get<int>(w.player, 0) : 0;
    return m ? m : 0x0C000201;
}

void Gravity(bool ignore) {
    uint8_t v = ignore ? 1 : 0;
    gravitySet.Call(nullptr, {&v});
}

void FlyTick(const Ctx& c, const World& w, Motion& m, bool combo) {
    bool want = !c.stopping && c.on("fly") && w.ready && w.rb && w.rSecondary && !combo;
    if (want) {
        if (!fly.active) {
            fly.gravityWas = gravityGet.Bool(nullptr);
            fly.active = true;
        }
        Gravity(true);
        Vec3 target = un::Mul(w.right.aim, 8.5f * w.scale);
        m.Put(un::Lerp(m.v, target, Ease(c.dt, 9.0f)));
    } else if (fly.active) {
        fly.active = false;
        Gravity(fly.gravityWas);
    }
}

void JetTick(const Ctx& c, const World& w, Motion& m, bool combo) {
    float trig = 0.0f;
    if (!c.stopping && c.on("jetpack") && w.ready && w.rb && !fly.active && !combo && !sticks[0].held && !sticks[1].held) {
        float right = c.handBusy ? 0.0f : w.rTrigger;
        bool flicking = c.on("flick_tag") && c.on("flick_trigger");
        trig = flicking ? std::min(w.lTrigger, right) : std::max(w.lTrigger, right);
    }
    bool firing = trig > 0.2f;
    jetRamp = firing ? std::min(1.0f, jetRamp + c.dt / 0.35f) : 0.0f;
    if (!firing) return;
    float s = w.scale;
    float power = jetRamp * jetRamp * (3.0f - 2.0f * jetRamp) * Clamp01((trig - 0.2f) / 0.6f);
    Vec3 fwd = Flat(un::Rotate(w.headRot, {0, 0, 1}));
    Vec3 accel = un::Add(Vec3{0.0f, 17.0f, 0.0f}, un::Mul(fwd, 7.0f));
    Vec3 v = un::Add(m.v, un::Mul(accel, power * c.dt * s));
    v = ClampLen(v, std::max(13.0f * s, un::Len(m.v)));
    if (v.y > 9.0f * s && v.y > m.v.y) v.y = std::max(m.v.y, 9.0f * s);
    m.Put(v);
}

float StepRandom(float lo, float hi) {
    uint32_t& x = steps.seed;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    return lo + (hi - lo) * (float)(x & 0xFFFFFF) / 16777216.0f;
}

int StepSound(const World& w) {
    int i = lastTapSound.ok() ? lastTapSound.Get<int>(w.tagger, 0) : 0;
    for (int k : kStepSounds)
        if (k == i) return i;
    return 0;
}

mono::Object* Boxed(const char* cls, void* v) {
    mono::Class* k = un::Cls(cls);
    return k ? mono::Box(k, v) : nullptr;
}

bool SendStep(const World& w, int sound, bool left, float speed, Vec3 dir) {
    mono::Object* nv = myRigView.Call(w.tagger);
    mono::Object* view = un::Alive(nv) ? photonView.Call(nv) : nullptr;
    if (!un::Alive(view)) return false;
    bool ok = false;
    mono::Object* packedBox = packDir.Call(nullptr, {&dir}, &ok);
    if (!ok || !packedBox) return false;
    int64_t packed = mono::Result<int64_t>(packedBox, 0);
    mono::Class* objCls = un::Cls("System.Object");
    mono::Object* args = objCls ? mono::NewArray(objCls, 6) : nullptr;
    if (!args) return false;
    uint8_t down = 1, isLeft = left ? 1 : 0;
    int stilt = -1;
    mono::Object* stiltBox = Boxed("GorillaLocomotion.StiltID", &stilt);
    if (!stiltBox) stiltBox = Boxed("System.Int32", &stilt);
    mono::Object* items[6] = {Boxed("System.Int32", &sound), Boxed("System.Boolean", &down),  Boxed("System.Boolean", &isLeft),
                              stiltBox,                      Boxed("System.Single", &speed), Boxed("System.Int64", &packed)};
    for (int i = 0; i < 6; ++i) {
        bool set = false;
        if (items[i]) arraySet.Call(args, {items[i], &i}, &set);
        if (!set) return false;
    }
    int target = kRpcOthers;
    sendRpc.Call(view, {un::Str("OnHandTapRPC"), &target, args}, &ok);
    return ok;
}

void PlayStep(const World& w, int sound, bool left) {
    if (!w.rig || !tapLocal.ok()) return;
    float vol = 0.05f;
    if (tapVolume.ok() && speedToVolume.ok()) {
        float v = tapVolume.Val<float>(w.tagger, {}, 0.1f) * speedToVolume.Get<float>(w.rig, 0.5f);
        if (std::isfinite(v)) vol = v;
    }
    vol = std::clamp(vol, 0.0f, 0.2f);
    uint8_t isLeft = left ? 1 : 0;
    tapLocal.Call(w.rig, {&sound, &isLeft, &vol});
}

bool StepsAllowed(const Ctx& c, const World& w) {
    if (c.stopping || !c.on("fly_steps") || !w.ready || !w.inRoom || !w.tagger || !w.player) return false;
    if (!fly.active && jetRamp <= 0.0f) return false;
    if (frozenFlag.ok() && frozenFlag.Get<uint8_t>(w.player) != 0) return false;
    if (overlayFlag.ok() && overlayFlag.Get<uint8_t>(w.player) != 0) return false;
    if (w.modeType == kModeAmbush && w.meTagged) return false;
    return !Touching(w, true) && !Touching(w, false);
}

void StepTick(const Ctx& c, const World& w) {
    double now = c.now;
    if (!StepsAllowed(c, w)) {
        steps.next = -1.0;
        return;
    }
    Vec3 v = w.velocity;
    float speed = un::Len(v);
    if (!un::Finite(v) || speed < 1.0f * w.scale || v.y < -0.8f * speed) {
        steps.next = -1.0;
        return;
    }
    if (steps.next < 0.0 || now < steps.lastAny) {
        steps.seed ^= (uint32_t)(now * 1000.0) | 1u;
        steps.next = now + StepRandom(0.15f, 0.3f);
        return;
    }
    if (now < steps.next) return;
    while (!steps.sent.empty() && now - steps.sent.front() > 1.0) steps.sent.pop_front();
    if (steps.sent.size() >= 4 || now - steps.lastAny < 0.25) return;
    int hand = steps.hand;
    if (now - steps.lastHand[hand] < 0.5) hand = 1 - hand;
    if (now - steps.lastHand[hand] < 0.5) return;
    bool climbing = v.y > 0.6f * speed;
    Vec3 dir{0.0f, -1.0f, 0.0f};
    if (climbing) {
        Vec3 fwd = Flat(un::Rotate(w.headRot, {0, 0, 1}));
        dir = un::Len(fwd) > 0.5f ? fwd : Vec3{0.0f, 0.0f, 1.0f};
    }
    int sound = StepSound(w);
    float lowest = tapVolume.ok() ? tapVolume.Val<float>(w.tagger, {}, 0.1f) : 0.1f;
    if (!std::isfinite(lowest)) lowest = 0.1f;
    float tapSpeed = std::clamp(StepRandom(0.6f, 1.4f), std::clamp(lowest, 0.1f, 1.0f), 2.0f);
    if (!w.net || netInRoom.ValV<uint8_t>(w.net) == 0) {
        steps.next = -1.0;
        return;
    }
    if (!SendStep(w, sound, hand == 0, tapSpeed, dir)) {
        steps.next = now + 1.0;
        return;
    }
    PlayStep(w, sound, hand == 0);
    steps.sent.push_back(now);
    steps.lastAny = now;
    steps.lastHand[hand] = now;
    steps.hand = 1 - hand;
    float gap = climbing ? StepRandom(0.45f, 0.7f) : StepRandom(0.3f, 0.45f);
    steps.next = now + gap * StepRandom(0.85f, 1.15f);
}

int ExcludeOf(mono::Object* col) { return un::Alive(col) ? excludeGet.Val<int>(col, {}, 0) : 0; }

void SetExclude(mono::Object* col, int mask) {
    if (un::Alive(col)) excludeSet.Call(col, {&mask});
}

float Biggest(Vec3 s) { return std::max({std::fabs(s.x), std::fabs(s.y), std::fabs(s.z)}); }

Vec3 WorldPoint(mono::Object* comp, Vec3 local) {
    mono::Object* tr = un::TransformOf(comp);
    Vec3 fallback = un::Position(comp);
    return tr ? toWorld.Val<Vec3>(tr, {&local}, fallback) : fallback;
}

bool Overlaps(Vec3 at, float radius, int mask) {
    int q = kQueryIgnoreTriggers;
    return checkSphere.Bool(nullptr, {&at, &radius, &mask, &q}, true);
}

Vec3 DownDir() {
    Vec3 d = playerDown.ok() ? playerDown.Val<Vec3>(nullptr, {}, Vec3{0.0f, -1.0f, 0.0f}) : Vec3{0.0f, -1.0f, 0.0f};
    float l = un::Len(d);
    return un::Finite(d) && l > 0.5f ? un::Mul(d, 1.0f / l) : Vec3{0.0f, -1.0f, 0.0f};
}

bool RayHits(Vec3 from, Vec3 dir, float range, int mask) {
    Hit h;
    int q = kQueryIgnoreTriggers;
    bool ok = false;
    mono::Object* r = raycast.Call(nullptr, {&from, &dir, &h, &range, &mask, &q}, &ok);
    return ok && mono::Result<uint8_t>(r) != 0;
}

bool UnderMap(const World& w, Vec3 at, Vec3 down, int mask) {
    float depth = 300.0f * w.scale;
    if (RayHits(at, down, depth, mask)) return false;
    return RayHits(un::Sub(at, un::Mul(down, depth)), down, depth, mask);
}

Spot NoclipSpot(const World& w) {
    mono::Object* head = noclip.head.get();
    mono::Object* body = noclip.body.get();
    int mask = noclip.mask;
    Vec3 down = DownDir();
    Vec3 eye = w.headPos;
    bool inside = false;
    if (un::Alive(head)) {
        Vec3 c = sphereCenter.ok() ? sphereCenter.Val<Vec3>(head) : Vec3{};
        float r = sphereRadius.Val<float>(head, {}, 0.14f) * Biggest(un::LossyScale(head)) * 1.05f;
        eye = WorldPoint(head, c);
        inside = Overlaps(eye, r, mask);
    }
    if (!inside && un::Alive(body)) {
        float s = Biggest(un::LossyScale(body));
        float r = capRadius.Val<float>(body, {}, 0.2f) * s * 0.75f;
        float half = capHeight.Val<float>(body, {}, 1.0f) * s * 0.5f;
        Vec3 top = un::Sub(un::Position(body), un::Mul(down, half));
        inside = Overlaps(top, r, mask);
    }
    float reach = minCast.ok() ? minCast.Get<float>(w.player, 0.03f) : 0.03f;
    float r = (std::clamp(reach, 0.0f, 0.2f) + 0.03f) * w.scale;
    for (int i = 0; i < 2 && !inside; ++i) {
        uint8_t left = i == 0 ? 1 : 0;
        mono::Object* tr = controller.Call(w.player, {&left});
        inside = un::Alive(tr) && Overlaps(un::Position(tr), r, mask);
    }
    if (!un::Finite(eye)) return Spot::Inside;
    if (UnderMap(w, eye, down, mask)) return Spot::Under;
    return inside ? Spot::Inside : Spot::Clear;
}

bool NoclipEnter(const World& w) {
    mono::Object* head = headCol.Ref(w.player);
    mono::Object* body = bodyCol.Ref(w.player);
    int mask = walkLayers.Get<int>(w.player, 0);
    if (!un::Alive(head) || !un::Alive(body) || !mask) return false;
    noclip.mask = mask;
    noclip.headWas = ExcludeOf(head);
    noclip.bodyWas = ExcludeOf(body);
    noclip.player.set(w.player);
    noclip.head.set(head);
    noclip.body.set(body);
    noclip.active = true;
    noclip.holding = false;
    noclip.settling = false;
    noclip.told = false;
    noclip.stuckSince = -1.0;
    walkLayers.Set<int>(w.player, 0);
    SetExclude(head, noclip.headWas | mask);
    SetExclude(body, noclip.bodyWas | mask);
    return true;
}

void NoclipRestore() {
    mono::Object* player = noclip.player.get();
    bool alive = un::Alive(player);
    if (alive && walkLayers.Get<int>(player, -1) == 0) walkLayers.Set<int>(player, noclip.mask);
    SetExclude(noclip.head.get(), noclip.headWas);
    SetExclude(noclip.body.get(), noclip.bodyWas);
    if (alive && !noclip.settling) resetHands.Call(player);
    if (noclip.holding) Gravity(noclip.gravityWas);
    noclip.player.reset();
    noclip.head.reset();
    noclip.body.reset();
    noclip.active = false;
    noclip.holding = false;
    noclip.settling = false;
    noclip.told = false;
    noclip.settleFrame = -1;
    noclip.stuckSince = -1.0;
}

void NoclipSettle(int frame, double now) {
    mono::Object* player = noclip.player.get();
    if (un::Alive(player)) {
        if (walkLayers.Get<int>(player, -1) == 0) walkLayers.Set<int>(player, noclip.mask);
        resetHands.Call(player);
    }
    noclip.settling = true;
    noclip.settleFrame = frame;
    noclip.settleAt = now;
}

void NoclipUnsettle() {
    mono::Object* player = noclip.player.get();
    if (un::Alive(player) && walkLayers.Get<int>(player, -1) == noclip.mask) walkLayers.Set<int>(player, 0);
    noclip.settling = false;
    noclip.settleFrame = -1;
}

void HoldStill(Motion& m) {
    Gravity(true);
    m.Put(Vec3{});
}

void NoclipTick(const Ctx& c, const World& w, Motion& m) {
    bool moving = fly.active || jetRamp > 0.0f;
    bool want = !c.stopping && c.on("noclip") && w.player && fly.active;
    if (noclip.active && w.player && noclip.player.get() != w.player) NoclipRestore();
    if (!noclip.active) {
        if (want) NoclipEnter(w);
        return;
    }
    if (noclip.holding && moving) {
        if (fly.active)
            fly.gravityWas = noclip.gravityWas;
        else
            Gravity(noclip.gravityWas);
        noclip.holding = false;
    }
    if (noclip.settling) {
        if (want) {
            NoclipUnsettle();
        } else if (c.stopping || c.frame != noclip.settleFrame || c.now - noclip.settleAt > 0.1 || c.now < noclip.settleAt) {
            NoclipRestore();
            return;
        } else {
            if (noclip.holding) HoldStill(m);
            return;
        }
    }
    if (want) {
        noclip.stuckSince = -1.0;
        noclip.told = false;
        return;
    }
    if (c.stopping) {
        NoclipRestore();
        return;
    }
    Spot at = NoclipSpot(w);
    if (at == Spot::Clear) {
        NoclipSettle(c.frame, c.now);
        if (noclip.holding) HoldStill(m);
        return;
    }
    bool both = c.on("fly") && c.on("noclip");
    if (both || at == Spot::Under) {
        noclip.stuckSince = -1.0;
        if (!both && !noclip.told) {
            noclip.told = true;
            c.Note(c.on("fly") ? "You're under the map: hold B to fly up" : "You're under the map: turn Fly on and hold B to fly up");
        }
    } else {
        if (noclip.stuckSince < 0.0 || c.now < noclip.stuckSince) noclip.stuckSince = c.now;
        if (c.now - noclip.stuckSince > kNoclipHold) {
            NoclipRestore();
            return;
        }
    }
    if (moving) return;
    if (!noclip.holding) {
        noclip.gravityWas = gravityGet.Bool(nullptr);
        noclip.holding = true;
    }
    HoldStill(m);
}

mono::Object* PlatformMaterial() {
    mono::Object* m = platformMat.get();
    if (un::Alive(m)) return m;
    platformMat.reset();
    mono::Object* base = graphicDefault.Call(nullptr);
    mono::Class* mc = un::Cls("UnityEngine.Material");
    if (!un::Alive(base) || !mc) return nullptr;
    m = mono::New(mc);
    bool ok = false;
    if (m) matCtor.Call(m, {base}, &ok);
    if (!ok || !un::Alive(m)) return nullptr;
    int flags = 52;
    setFlags.Call(m, {&flags});
    float test = 4.0f;
    matFloat.Call(m, {un::Str("unity_GUIZTestMode"), &test});
    int queue = 3000;
    matQueue.Call(m, {&queue});
    un::Color col{0.86f, 0.16f, 0.22f, 0.95f};
    matColor.Call(m, {un::Str("_Color"), &col});
    platformMat.set(m);
    return m;
}

void Paint(mono::Object* go) {
    mono::Class* rc = un::Cls("UnityEngine.Renderer");
    mono::Object* r = rc ? un::GetComponent(go, rc) : nullptr;
    if (!r) return;
    int off = 0;
    rendererShadows.Call(r, {&off});
    mono::Object* mat = PlatformMaterial();
    if (mat) setSharedMat.Call(r, {mat});
}

mono::Object* Climber(int i) {
    mono::Object* ei = interactor.Static();
    if (!un::Alive(ei)) return nullptr;
    mono::Object* c = (i == 0 ? leftClimber : rightClimber).Ref(ei);
    return un::Alive(c) ? c : nullptr;
}

mono::Object* GrabberOf(int i) {
    mono::Object* c = Climber(i);
    mono::Object* g = c ? climberGrabber.Ref(c) : nullptr;
    return un::Alive(g) ? g : nullptr;
}

bool GameClimbing() {
    if (!climberBusy.ok()) return false;
    for (int k = 0; k < 2; ++k) {
        mono::Object* c = Climber(k);
        if (c && climberBusy.Get<uint8_t>(c) != 0) return true;
    }
    return false;
}

bool HeldItem(int i) {
    un::Fd& f = i == 0 ? leftItem : rightItem;
    if (!f.ok()) return false;
    mono::Object* ei = interactor.Static();
    mono::Object* item = un::Alive(ei) ? f.Ref(ei) : nullptr;
    return item && un::Alive(item);
}

bool GameGrip(int i) {
    if (GameClimbing() || HeldItem(i)) return true;
    mono::Object* g = GrabberOf(i);
    return g && grabberHolding.ok() && grabberHolding.Ref(g);
}

void DropPlatform(Platform& p) {
    un::Destroy(p.go.get());
    p.go.reset();
    p.held = false;
    p.apart = false;
    p.placed = false;
    p.collider = 0;
}

void KeepApart(const World& w, Platform& p) {
    if (p.apart || !ignorePair.ok() || !w.player) return;
    mono::Class* cc = un::Cls("UnityEngine.Collider");
    mono::Object* go = p.go.get();
    mono::Object* mine = cc && un::Alive(go) ? un::GetComponent(go, cc) : nullptr;
    if (!mine) return;
    uint8_t yes = 1;
    for (un::Fd* f : {&headCol, &bodyCol}) {
        mono::Object* other = f->ok() ? f->Ref(w.player) : nullptr;
        if (un::Alive(other)) ignorePair.Call(nullptr, {mine, other, &yes});
    }
    p.apart = true;
}

Vec3 BelowHand(const World& w, Vec3 at) { return un::Sub(at, Vec3{0.0f, 0.0625f * w.scale, 0.0f}); }

bool Mine(int id) {
    if (id == 0) return false;
    for (const Platform& p : platforms)
        if (p.held && p.collider == id) return true;
    return false;
}

int PlatformLayer(const World& w) {
    int mask = WalkMask(w);
    if (mask & 1) return 0;
    for (int l = 0; l < 32; ++l)
        if (mask & (1 << l)) return l;
    return 0;
}

mono::Object* Slab(const World& w, Vec3 pos) {
    int cube = 3;
    mono::Object* go = primitive.Call(nullptr, {&cube});
    if (!un::Alive(go)) return nullptr;
    int flags = 52;
    setFlags.Call(go, {&flags});
    un::SetLayer(go, PlatformLayer(w));
    float s = w.scale;
    un::SetLocalScale(go, {0.28f * s, 0.025f * s, 0.28f * s});
    Vec3 fwd = Flat(un::Rotate(w.headRot, {0, 0, 1}));
    if (un::Len(fwd) < 0.5f) fwd = {0, 0, 1};
    un::SetPosition(go, pos);
    un::SetRotation(go, un::LookRotation(fwd, {0, 1, 0}));
    Paint(go);
    return go;
}

void PlatformTick(const Ctx& c, const World& w) {
    bool stickyOn = c.on("sticky_platforms");
    bool on = !c.stopping && (c.on("platforms") || stickyOn) && w.ready;
    for (int i = 0; i < 2; ++i) {
        Platform& p = platforms[i];
        const gt::Hand& h = i == 0 ? w.left : w.right;
        float grip = i == 0 ? w.lGrip : w.rGrip;
        bool want = on && h.valid && !sticks[i].held && !sticks[i].used && (p.held ? (grip > 0.4f && !HeldItem(i)) : (grip > 0.6f && !GameGrip(i)));
        if (want && !p.held) {
            Vec3 at = BelowHand(w, h.pos);
            mono::Object* go = Slab(w, at);
            if (!go) continue;
            mono::Class* cc = un::Cls("UnityEngine.Collider");
            mono::Object* col = cc ? un::GetComponent(go, cc) : nullptr;
            p.collider = col ? un::InstanceId(col) : 0;
            p.go.set(go);
            p.held = true;
            p.apart = false;
            p.spot = at;
            p.placed = un::Finite(at);
        } else if (!want && p.held) {
            DropPlatform(p);
        } else if (p.held && !un::Alive(p.go.get())) {
            p.go.reset();
            p.held = false;
            p.apart = false;
            p.placed = false;
            p.collider = 0;
        }
        if (!p.held || !stickyOn) continue;
        mono::Object* go = p.go.get();
        Vec3 at = BelowHand(w, h.pos);
        if (!un::Alive(go) || !un::Finite(at)) continue;
        KeepApart(w, p);
        if (!p.placed) {
            p.spot = at;
            p.placed = true;
        }
        p.spot = {at.x, std::max(p.spot.y, at.y), at.z};
        un::SetPosition(go, p.spot);
    }
}

void Kinds() {
    if (kinds.tried) return;
    kinds.tried = true;
    kinds.box = un::Cls("UnityEngine.BoxCollider");
    kinds.sphere = un::Cls("UnityEngine.SphereCollider");
    kinds.capsule = un::Cls("UnityEngine.CapsuleCollider");
    kinds.mesh = un::Cls("UnityEngine.MeshCollider");
}

bool ClosestWorks(mono::Object* col) {
    Kinds();
    if ((kinds.box && un::IsA(col, kinds.box)) || (kinds.sphere && un::IsA(col, kinds.sphere)) || (kinds.capsule && un::IsA(col, kinds.capsule)))
        return true;
    return kinds.mesh && un::IsA(col, kinds.mesh) && meshConvex.Bool(col);
}

mono::Object* MaterialList(mono::Object* player) {
    if (!player || !matDatas.ok() || !soDatas.ok()) return nullptr;
    mono::Object* so = matDatas.Ref(player);
    if (!un::Alive(so)) return nullptr;
    return soDatas.Ref(so);
}

char* ListData(mono::Object* list, int elemSize, int& count) {
    count = 0;
    if (!list || elemSize <= 0) return nullptr;
    mono::Class* c = mono::ClassOf(list);
    mono::Field* items = mono::FindField(c, "_items");
    mono::Field* size = mono::FindField(c, "_size");
    if (!items || !size) return nullptr;
    mono::Object* arr = mono::Get<mono::Object*>(list, mono::Offset(items));
    int n = mono::Get<int>(list, mono::Offset(size));
    size_t len = mono::Length(arr);
    if (!arr || n <= 0) return nullptr;
    count = (int)std::min<size_t>((size_t)n, len);
    return (char*)mono::Data(arr, elemSize);
}

bool DataReady() {
    if (slip.elemSize < 0) {
        slip.elemSize = 0;
        if (matOverride.ok() && matSlide.ok() && matOverride.size == 1 && matSlide.size == 4) {
            mono::Class* mc = un::Cls("GorillaLocomotion.GTPlayer/MaterialData");
            int n = mc ? mono::ClassSize(mc) : 0;
            int need = std::max(matOverride.off - kHeader + 1, matSlide.off - kHeader + 4);
            if (n >= need && matOverride.off >= kHeader && matSlide.off >= kHeader) slip.elemSize = n;
        }
    }
    return slip.elemSize > 0;
}

bool TreeWord(const std::string& s) {
    static const char* const no[] = {"treehouse", "treeroom", "techtree", "tech tree", "treetub", "treetopper", "street", "platform",
                                     "page",      "button",   "screen",   "station",   "probe",   "light"};
    for (const char* n : no)
        if (Contains(s, n)) return false;
    static const char* const yes[] = {"bark", "branch", "trunk", "trnk", "tree"};
    for (const char* y : yes)
        if (Contains(s, y)) return true;
    return false;
}

bool TreeMaterial(const std::string& s) {
    if (s.empty()) return false;
    if (TreeWord(s)) return true;
    return s.rfind("log", 0) == 0 && s.rfind("logo", 0) != 0;
}

float Largest(const Surface& sf) { return std::max(sf.extents.x, std::max(sf.extents.y, sf.extents.z)); }

bool BranchShape(const Surface& sf) {
    float e[3] = {sf.extents.x, sf.extents.y, sf.extents.z};
    std::sort(e, e + 3);
    if (e[2] > 9.0f || e[2] < 0.35f) return false;
    if (sf.branchName) return true;
    if (sf.blocked || sf.trunkName) return false;
    return e[0] < 0.45f && e[1] < 0.9f && e[2] > 0.8f;
}

bool Targetable(const Surface& sf) { return sf.tree || (sf.treeMats && sf.mats == 1 && !sf.blocked) || BranchShape(sf); }

const Surface* SurfaceOf(mono::Object* col, int id, int& budget) {
    if (id == 0) return nullptr;
    auto it = surf.byId.find(id);
    if (it != surf.byId.end()) return &it->second;
    if (budget <= 0 || !un::Alive(col)) return nullptr;
    --budget;
    Surface sf;
    sf.name = un::Name(col);
    std::string own = Lowered(sf.name);
    sf.branchName = Contains(own, "branch");
    sf.trunkName = Contains(own, "trunk") || Contains(own, "trnk");
    sf.blocked = Contains(own, "floor") || Contains(own, "ground") || Contains(own, "wall") || Contains(own, "terrain") || Contains(own, "roof") ||
                 Contains(own, "ceiling");
    sf.extents = colliderBounds.Val<Bounds>(col).extents;
    bool tree = TreeWord(own);
    bool above = false;
    mono::Object* tr = un::TransformOf(col);
    for (int k = 0; k < 3 && un::Alive(tr); ++k) {
        tr = parentOf.Call(tr);
        if (!un::Alive(tr)) break;
        std::string up = Lowered(un::Name(tr));
        if (TreeWord(up)) above = true;
        if (Contains(up, "branch")) sf.branchName = true;
    }
    sf.tree = (tree || (above && Largest(sf) <= 9.0f)) && !sf.blocked;
    mono::Class* rc = un::Cls("UnityEngine.Renderer");
    mono::Object* r = rc && sharedMats.ok() ? un::GetComponent(col, rc) : nullptr;
    mono::Object* arr = r ? sharedMats.Call(r) : nullptr;
    if (arr) {
        std::vector<mono::Object*> mats = un::ArrayItems(arr);
        sf.mats = (int)mats.size();
        for (size_t i = 0; i < mats.size() && i < 8; ++i)
            if (un::Alive(mats[i]) && TreeMaterial(Lowered(un::Name(mats[i])))) sf.treeMats = true;
    }
    Kinds();
    mono::Class* cls = mono::ClassOf(col);
    const char* cn = cls ? mono::ClassName(cls) : nullptr;
    sf.type = cn ? cn : "Collider";
    if (kinds.mesh && un::IsA(col, kinds.mesh)) {
        sf.concave = !meshConvex.Bool(col);
        sf.type += sf.concave ? " concave" : " convex";
    }
    sf.layer = un::Layer(col);
    return &surf.byId.emplace(id, std::move(sf)).first->second;
}

const std::string& MatName(const World& w, int idx) {
    if (idx < 0 || !w.player || !matNameField.ok() || !DataReady()) return kNone;
    mono::Object* list = MaterialList(w.player);
    if (!list) return kNone;
    if (list != surf.list.get()) {
        surf.list.set(list);
        surf.names.clear();
        surf.namesRead = false;
    }
    if (!surf.namesRead) {
        surf.namesRead = true;
        int count = 0;
        char* base = ListData(list, slip.elemSize, count);
        int off = matNameField.off - kHeader;
        if (base && matNameField.size == (int)sizeof(void*) && off >= 0 && off + (int)sizeof(void*) <= slip.elemSize) {
            count = std::min(count, 4096);
            surf.names.reserve((size_t)count);
            for (int i = 0; i < count; ++i) {
                mono::Object* s = *(mono::Object**)(base + (size_t)i * slip.elemSize + off);
                surf.names.push_back(s ? Lowered(mono::Str(s)) : std::string());
            }
        }
    }
    return idx < (int)surf.names.size() ? surf.names[(size_t)idx] : kNone;
}

void ClassifyTouches(const World& w, Touches& t) {
    int budget = 4;
    for (int i = 0; i < 2; ++i) {
        if (!t.on[i] || !t.real[i]) continue;
        int id = t.hit[i].collider;
        auto it = surf.byId.find(id);
        const Surface* sf = it != surf.byId.end() ? &it->second : nullptr;
        if (!sf && hitCollider.ok()) {
            Hit h = t.hit[i];
            sf = SurfaceOf(hitCollider.Call(&h), id, budget);
        }
        if (!sf) continue;
        mono::Object* over = t.over[i] && un::Alive(t.over[i]) ? t.over[i] : nullptr;
        bool trusted = over != nullptr || (sf->concave && sf->mats > 1);
        int idx = over ? surfaceIndex.Get<int>(over, -1) : t.mat[i];
        t.material[i] = trusted ? MatName(w, idx) : kNone;
        t.tree[i] = TreeMaterial(t.material[i]) || sf->tree || (!trusted && sf->treeMats && !sf->blocked);
        t.branchy[i] = t.tree[i] || BranchShape(*sf);
    }
}

bool Holding() { return sticks[0].held || sticks[1].held; }

bool CanStick() {
    return addHold.ok() && removeHold.ok() && interactor.ok() && leftClimber.ok() && rightClimber.ok() && climberGrabber.ok();
}

struct Slot {
    mono::Object* grabber = nullptr;
    mono::Object* held = nullptr;
};

bool ReadSlot(un::Fd& f, mono::Object* player, Slot& out) {
    out = Slot{};
    if (!player || !f.ok() || f.isStatic || !holdGrabber.ok() || !holdObject.ok()) return false;
    int n = (int)sizeof(mono::Object*);
    int g = holdGrabber.off - kHeader, h = holdObject.off - kHeader;
    if (g < 0 || h < 0 || g + n > f.size || h + n > f.size) return false;
    out.grabber = mono::Get<mono::Object*>(player, f.off + g);
    out.held = mono::Get<mono::Object*>(player, f.off + h);
    return true;
}

bool ReadSlots(mono::Object* player, Slot& a, Slot& b) { return ReadSlot(activeHold, player, a) && ReadSlot(secondHold, player, b); }

bool OtherOnHand(const Slot& x, mono::Object* grabber, mono::Object* spot) {
    return x.held != spot && x.grabber == grabber && un::Alive(x.held);
}

bool SafeToRemove(mono::Object* player, mono::Object* grabber, mono::Object* spot) {
    Slot a, b;
    if (!spot || !ReadSlots(player, a, b)) return true;
    if (a.held == spot) return true;
    return !OtherOnHand(a, grabber, spot) && !OtherOnHand(b, grabber, spot);
}

bool TrunkShape(const Surface& sf) {
    float wide = std::max(sf.extents.x, sf.extents.z), tall = sf.extents.y;
    return !sf.blocked && tall >= 1.0f && tall <= 30.0f && wide <= 1.5f && tall >= 1.5f * wide;
}

bool TreeSurface(const Surface& sf) {
    return sf.tree || (sf.treeMats && sf.mats == 1 && !sf.blocked) || TrunkShape(sf) || (!sf.blocked && BranchShape(sf));
}

bool OwnTouch(const Touches& t, int i) {
    if (!t.on[i]) return false;
    return t.real[i] ? Mine(t.hit[i].collider) : platforms[i].held;
}

bool Reachable(const World& w, const Touches& t, int i, bool wallOn, bool treeOn, Vec3 at, bool scan, int& budget) {
    if (t.on[i] && !OwnTouch(t, i)) {
        if (wallOn || (treeOn && (t.tree[i] || t.branchy[i]))) return true;
        auto it = treeOn && t.real[i] ? surf.byId.find(t.hit[i].collider) : surf.byId.end();
        if (it != surf.byId.end() && TreeSurface(it->second)) return true;
    }
    if (!scan || !overlap.ok()) return false;
    float r = 0.15f * w.scale;
    int mask = WalkMask(w);
    int ignore = 1;
    bool ok = false;
    mono::Object* arr = overlap.Call(nullptr, {&at, &r, &mask, &ignore}, &ok);
    if (!ok || !arr) return false;
    int checked = 0;
    for (mono::Object* col : un::ArrayItems(arr)) {
        if (++checked > 24) break;
        if (!un::Alive(col)) continue;
        int id = un::InstanceId(col);
        if (Mine(id)) continue;
        if (wallOn) return true;
        const Surface* sf = SurfaceOf(col, id, budget);
        if (sf && TreeSurface(*sf)) return true;
    }
    return false;
}

bool StartStick(const World& w, int i) {
    Stick& s = sticks[i];
    mono::Object* grabber = GrabberOf(i);
    if (!grabber || !w.player) return false;
    Vec3 at = un::Position(grabber);
    if (!un::Finite(at)) return false;
    mono::Object* go = un::NewGameObject("Fathom Hold");
    if (!go) return false;
    int flags = 52;
    setFlags.Call(go, {&flags});
    un::SetPosition(go, at);
    mono::Object* tr = un::TransformOf(go);
    Vec3 local{};
    uint8_t left = i == 0 ? 1 : 0;
    uint8_t turn = 0;
    Vec3 caught{};
    bool ok = false;
    if (tr) addHold.Call(w.player, {tr, &local, grabber, &left, &turn, &caught}, &ok);
    if (!ok) {
        un::Destroy(go);
        return false;
    }
    s.anchor.set(go);
    s.spot.set(tr);
    s.grabber.set(grabber);
    s.player.set(w.player);
    s.held = true;
    s.order = ++stickOrder;
    gt::Vibrate(i == 0, 0.15f, 0.03f);
    return true;
}

void EndStick(int i) {
    Stick& s = sticks[i];
    if (s.held) {
        mono::Object* p = s.player.get();
        mono::Object* g = s.grabber.get();
        if (un::Alive(p) && SafeToRemove(p, g, s.spot.get())) {
            uint8_t left = i == 0 ? 1 : 0;
            removeHold.Call(p, {g, &left});
        }
    }
    un::Destroy(s.anchor.get());
    s.anchor.reset();
    s.spot.reset();
    s.grabber.reset();
    s.player.reset();
    s.held = false;
    s.order = 0;
}

float FixedStep() {
    float f = fixedStep.ok() ? fixedStep.Val<float>(nullptr, {}, 1.0f / 90.0f) : 1.0f / 90.0f;
    return std::isfinite(f) ? std::clamp(f, 1.0f / 144.0f, 1.0f / 45.0f) : 1.0f / 90.0f;
}

void KeepStick(const World& w, int i) {
    Stick& s = sticks[i];
    mono::Object* go = s.anchor.get();
    mono::Object* g = s.grabber.get();
    if (!un::Alive(go) || !un::Alive(g) || s.player.get() != w.player || HeldItem(i)) {
        EndStick(i);
        return;
    }
    Vec3 hand = un::Position(g);
    Vec3 at = un::Position(go);
    if (!un::Finite(hand) || !un::Finite(at) || un::Dist(at, w.headPos) > 3.0f * w.scale) {
        EndStick(i);
        return;
    }
    mono::Object* spot = s.spot.get();
    Slot a, b;
    bool known = spot && ReadSlots(w.player, a, b);
    if (known && a.held != spot && b.held != spot) {
        EndStick(i);
        return;
    }
    const Stick& other = sticks[1 - i];
    bool active = known ? a.held == spot : (!other.held || s.order > other.order);
    Vec3 want = at;
    if (!active) {
        want = hand;
    } else {
        if (std::fabs(s.dy) < 0.25f * w.scale) want.y -= 0.5f * s.dy;
        Vec3 gap = un::Sub(want, hand);
        float most = 8.5f * w.scale * FixedStep();
        float len = un::Len(gap);
        if (len > most) want = un::Add(hand, un::Mul(gap, most / len));
    }
    if (un::Dist(want, at) > 1e-5f) un::SetPosition(go, want);
}

void Track(const World& w, int i, float dt) {
    Stick& s = sticks[i];
    s.dy = 0.0f;
    Vec3 rel{};
    bool ok = false;
    if (w.player && w.rb && controller.ok()) {
        uint8_t left = i == 0 ? 1 : 0;
        mono::Object* ctl = controller.Call(w.player, {&left});
        if (un::Alive(ctl)) {
            rel = un::Sub(un::Position(ctl), un::Position(w.rb));
            ok = un::Finite(rel);
        }
    }
    if (ok && s.relOk && un::Dist(rel, s.rel) < 0.25f * w.scale) {
        s.dy = rel.y - s.rel.y;
        if (dt > 1e-4f) s.rise += (s.dy / dt - s.rise) * (1.0f - std::exp(-dt / 0.08f));
    } else {
        s.rise = 0.0f;
        if (ok && s.relOk) s.letGo = un::Add(s.letGo, un::Sub(rel, s.rel));
    }
    s.rel = rel;
    s.relOk = ok;
}

void Free(int i) {
    Stick& s = sticks[i];
    s.free = true;
    s.waiting = false;
    s.letGo = s.rel;
}

void StickTick(const Ctx& c, const World& w, const Touches& t) {
    bool wallOn = c.on("wall_climb"), treeOn = c.on("tree_climb");
    bool frozen = w.player && frozenFlag.Get<uint8_t>(w.player) != 0;
    bool live = !c.stopping && w.ready && w.player && !fly.active && !frozen && (wallOn || treeOn) && CanStick() && !GameClimbing();
    int budget = 4;
    for (int i = 0; i < 2; ++i) Track(w, i, c.dt);
    for (int i = 0; i < 2; ++i) {
        Stick& s = sticks[i];
        float grip = i == 0 ? w.lGrip : w.rGrip;
        bool was = s.down;
        s.down = was ? grip > 0.4f : grip > 0.6f;
        bool press = s.down && !was;
        if (!live || !s.down) {
            if (s.held) EndStick(i);
            s.waiting = false;
            s.free = false;
            s.used = false;
            continue;
        }
        if (s.held) {
            KeepStick(w, i);
            if (!s.held) Free(i);
            continue;
        }
        if (press) {
            s.waiting = true;
            s.free = false;
            s.probe = 0.0f;
        } else if (s.free && s.relOk && un::Dist(s.rel, s.letGo) >= 0.1f * w.scale) {
            s.free = false;
            s.waiting = true;
            s.probe = 0.0f;
        }
        if (!s.waiting || GameGrip(i) || HeldItem(i)) continue;
        if (s.used && s.rise > 0.5f * w.scale) continue;
        mono::Object* grabber = GrabberOf(i);
        if (!grabber) continue;
        s.probe -= c.dt;
        bool scan = press || s.probe <= 0.0f;
        if (scan) s.probe = 0.05f;
        if (!Reachable(w, t, i, wallOn, treeOn, un::Position(grabber), scan, budget) || !StartStick(w, i)) continue;
        s.waiting = false;
        s.used = true;
        if (sticks[1 - i].held) {
            EndStick(1 - i);
            Free(1 - i);
        }
    }
}

Vec3 InBox(Vec3 p, const Bounds& b) {
    return {std::clamp(p.x, b.center.x - b.extents.x, b.center.x + b.extents.x), std::clamp(p.y, b.center.y - b.extents.y, b.center.y + b.extents.y),
            std::clamp(p.z, b.center.z - b.extents.z, b.center.z + b.extents.z)};
}

bool SurfacePoint(const World& w, mono::Object* col, const Bounds& b, Vec3 probe, Vec3& out) {
    if (closestPoint.ok() && ClosestWorks(col)) {
        out = closestPoint.Val<Vec3>(col, {&probe});
        return un::Finite(out);
    }
    if (!colliderRay.ok()) return false;
    Vec3 axis{};
    if (b.extents.x >= b.extents.y && b.extents.x >= b.extents.z)
        axis.x = b.extents.x;
    else if (b.extents.y >= b.extents.z)
        axis.y = b.extents.y;
    else
        axis.z = b.extents.z;
    Vec3 aims[5] = {InBox(probe, b), b.center, un::Add(b.center, un::Mul(axis, 0.5f)), un::Sub(b.center, un::Mul(axis, 0.5f)),
                    InBox(un::Sub(probe, Vec3{0.0f, 0.5f * w.scale, 0.0f}), b)};
    bool found = false;
    float best = 1e9f;
    for (Vec3 aim : aims) {
        Vec3 d = un::Sub(aim, w.headPos);
        float len = un::Len(d);
        if (len < 1e-3f) continue;
        Ray r{w.headPos, un::Mul(d, 1.0f / len)};
        Hit h;
        float range = len + 2.0f * un::Len(b.extents);
        bool ok = false;
        mono::Object* res = colliderRay.Call(col, {&r, &h, &range}, &ok);
        if (!ok || mono::Result<uint8_t>(res) == 0 || !un::Finite(h.point)) continue;
        float gap = un::Dist(h.point, probe);
        if (gap < best) {
            best = gap;
            out = h.point;
            found = true;
        }
    }
    return found;
}

float Ground(const World& w, Vec3 from, int ignore) {
    Vec3 down{0, -1, 0};
    int mask = WalkMask(w);
    int trig = 1;
    float top = from.y;
    for (int k = 0; k < 3; ++k) {
        Hit h;
        float range = 30.0f;
        bool ok = false;
        mono::Object* r = raycast.Call(nullptr, {&from, &down, &h, &range, &mask, &trig}, &ok);
        if (!ok || mono::Result<uint8_t>(r) == 0) return 1e9f;
        if (h.collider != ignore) return top - h.point.y;
        from = un::Sub(h.point, Vec3{0.0f, 0.02f, 0.0f});
    }
    return 1e9f;
}

struct Avoid {
    Vec3 p[4];
    int ids[4] = {0, 0, 0, 0};
    int n = 0;
    void Add(Vec3 at, int id) {
        if (n >= 4) return;
        p[n] = at;
        ids[n] = id;
        ++n;
    }
    bool Close(Vec3 q, float r) const {
        for (int i = 0; i < n; ++i)
            if (un::Dist(q, p[i]) < r) return true;
        return false;
    }
    bool Holds(int id) const {
        for (int i = 0; i < n; ++i)
            if (id != 0 && ids[i] == id) return true;
        return false;
    }
};

struct Seen {
    int id = 0;
    std::string name, type;
    Vec3 extents;
    int layer = -1;
    float score = 0.0f, dist = 0.0f;
    const char* why = nullptr;
};

struct Diag {
    int colliders = 0, rays = 0, hits = 0, pending = 0, hidden = 0;
    std::vector<Seen> picks, rejects;
};

bool PlayerLayer(int layer) {
    switch (layer) {
    case 7:
    case 8:
    case 10:
    case 13:
    case 14:
    case 16:
    case 21:
    case 24:
    case 25:
        return true;
    default:
        return false;
    }
}

void Record(Diag* dg, int id, const Surface& sf, float score, float dist, const char* why) {
    if (!dg) return;
    if (PlayerLayer(sf.layer)) {
        ++dg->hidden;
        return;
    }
    if (dg->picks.size() + dg->rejects.size() > 400) return;
    Seen e;
    e.id = id;
    e.name = sf.name;
    e.type = sf.type;
    e.extents = sf.extents;
    e.layer = sf.layer;
    e.score = score;
    e.dist = dist;
    e.why = why;
    (why ? dg->rejects : dg->picks).push_back(std::move(e));
}

const char* Judge(const World& w, Vec3 p, Vec3 dir, const Avoid& av, float& score, float& dist) {
    float s = w.scale;
    Vec3 d = un::Sub(p, w.headPos);
    dist = un::Len(d);
    score = 0.0f;
    if (!un::Finite(p)) return "bad point";
    if (dist < 1.2f * s) return "too close";
    if (dist > 6.5f * s) return "too far";
    if (p.y < w.headPos.y - 2.5f * s) return "too low";
    if (p.y > w.headPos.y + 2.0f * s) return "too high";
    float ahead = un::Dot(Flat(d), dir);
    if (ahead < 0.2f) return "behind";
    if (av.Close(p, 1.3f * s)) return "just left";
    score = ahead * 2.0f - std::fabs(dist - 3.0f * s) * 0.5f - std::fabs(p.y - w.headPos.y) * 0.4f;
    return nullptr;
}

float Bonus(const Surface& sf) {
    float b = 0.0f;
    if (sf.tree || sf.treeMats) b += 0.8f;
    if (sf.branchName) b += 0.5f;
    if (sf.trunkName) b -= 1.0f;
    if (!sf.tree && !sf.treeMats && !sf.branchName) b -= 0.5f;
    return b;
}

void Scan(const World& w, Vec3 dir, const Avoid& av, Diag* dg) {
    branch.target = Pick{};
    dir = Flat(dir);
    if (un::Len(dir) < 0.5f) return;
    float s = w.scale;
    int mask = WalkMask(w);
    int budget = dg ? 64 : 24;
    float best = -1e9f;
    Pick pick;
    auto consider = [&](int id, Vec3 p, float bonus, const Surface& sf) {
        float score = 0.0f, dist = 0.0f;
        const char* why = Judge(w, p, dir, av, score, dist);
        if (!why) {
            score += bonus;
            if ((dg || score > best) && Ground(w, un::Sub(p, Vec3{0.0f, 0.05f * s, 0.0f}), id) < 1.5f * s) why = "near ground";
        }
        Record(dg, id, sf, score, dist, why);
        if (why || score <= best) return;
        best = score;
        pick.have = true;
        pick.id = id;
        pick.point = p;
    };
    Vec3 center = un::Add(w.headPos, un::Mul(dir, 3.0f * s));
    float radius = 4.0f * s;
    int ignore = 1;
    bool ok = false;
    mono::Object* arr = overlap.Call(nullptr, {&center, &radius, &mask, &ignore}, &ok);
    std::vector<mono::Object*> cols;
    if (ok && arr) cols = un::ArrayItems(arr);
    if (dg) dg->colliders = (int)cols.size();
    Vec3 probe = un::Add(w.headPos, un::Mul(dir, 2.5f * s));
    int checked = 0;
    for (mono::Object* col : cols) {
        if (checked >= 64) break;
        if (!un::Alive(col)) continue;
        ++checked;
        int id = un::InstanceId(col);
        if (Mine(id)) continue;
        const Surface* sf = SurfaceOf(col, id, budget);
        if (!sf) {
            if (dg) ++dg->pending;
            continue;
        }
        bool target = Targetable(*sf);
        float big = Largest(*sf);
        if (!target || big > 9.0f || (av.Holds(id) && big < 4.0f * s)) {
            if (dg) {
                Bounds b = colliderBounds.Val<Bounds>(col);
                const char* why = !target ? "not a branch" : big > 9.0f ? "large, rays only" : "holding it";
                Record(dg, id, *sf, 0.0f, un::Dist(w.headPos, b.center), why);
            }
            continue;
        }
        Bounds b = colliderBounds.Val<Bounds>(col);
        Vec3 p;
        if (!SurfacePoint(w, col, b, probe, p)) {
            Record(dg, id, *sf, 0.0f, un::Dist(w.headPos, b.center), "no surface point");
            continue;
        }
        consider(id, p, Bonus(*sf), *sf);
    }
    static const float kYaw[] = {-0.6f, -0.3f, 0.0f, 0.3f, 0.6f};
    static const float kPitch[] = {-0.5f, -0.2f, 0.1f, 0.4f};
    float heading = std::atan2(dir.x, dir.z);
    Vec3 from = w.headPos;
    float range = 6.5f * s;
    int trig = 1;
    for (float pitch : kPitch)
        for (float yaw : kYaw) {
            float a = heading + yaw;
            Vec3 d{std::sin(a) * std::cos(pitch), std::sin(pitch), std::cos(a) * std::cos(pitch)};
            Hit h;
            bool rok = false;
            mono::Object* r = raycast.Call(nullptr, {&from, &d, &h, &range, &mask, &trig}, &rok);
            if (dg) ++dg->rays;
            if (!rok || mono::Result<uint8_t>(r) == 0) continue;
            if (dg) ++dg->hits;
            int id = h.collider;
            if (id == 0 || Mine(id)) continue;
            auto it = surf.byId.find(id);
            const Surface* sf = it != surf.byId.end() ? &it->second : nullptr;
            if (!sf && hitCollider.ok()) {
                Hit hc = h;
                sf = SurfaceOf(hitCollider.Call(&hc), id, budget);
            }
            if (!sf) {
                if (dg) ++dg->pending;
                continue;
            }
            if (!Targetable(*sf)) {
                Record(dg, id, *sf, 0.0f, h.distance, "not a branch");
                continue;
            }
            if (h.normal.y < -0.5f) {
                Record(dg, id, *sf, 0.0f, h.distance, "underside");
                continue;
            }
            if (av.Holds(id) && Largest(*sf) < 4.0f * s) {
                Record(dg, id, *sf, 0.0f, h.distance, "holding it");
                continue;
            }
            consider(id, h.point, Bonus(*sf) + std::clamp(h.normal.y, -0.5f, 1.0f) * 0.6f, *sf);
        }
    branch.target = pick;
}

std::string Clean(const std::string& raw, size_t most) {
    std::string out;
    for (char ch : raw) {
        if (out.size() >= most) break;
        unsigned char u = (unsigned char)ch;
        out += (u >= 0x20 && u < 0x7f && ch != '|' && ch != ';') ? ch : '_';
    }
    return out;
}

std::string LogName(const World& w, const std::string& raw) {
    std::string low = Lowered(raw);
    bool hide = Contains(low, "player") || Contains(low, "vrrig");
    for (const gt::Rig& r : w.rigs) {
        if (hide) break;
        std::string n = Lowered(r.name), u = Lowered(r.userId);
        if (n.size() >= 3 && Contains(low, n.c_str())) hide = true;
        if (u.size() >= 6 && Contains(low, u.c_str())) hide = true;
    }
    if (hide) return "(hidden)";
    std::string out = Clean(raw, 40);
    return out.empty() ? "(unnamed)" : out;
}

std::string Describe(const World& w, const Seen& e) {
    std::string name = LogName(w, e.name);
    std::string type = Clean(e.type, 32);
    std::string layer = e.layer >= 0 && e.layer < 32 ? Clean(un::LayerName(e.layer), 24) : std::string("?");
    char buf[256];
    if (e.why)
        std::snprintf(buf, sizeof(buf), "%s [%s, ext %.1f %.1f %.1f, layer %d %s, %s]", name.c_str(), type.c_str(), e.extents.x, e.extents.y,
                      e.extents.z, e.layer, layer.c_str(), e.why);
    else
        std::snprintf(buf, sizeof(buf), "%s [%s, ext %.1f %.1f %.1f, layer %d %s, score %.2f]", name.c_str(), type.c_str(), e.extents.x,
                      e.extents.y, e.extents.z, e.layer, layer.c_str(), e.score);
    return buf;
}

std::string Top(const World& w, std::vector<Seen>& list, bool picks) {
    if (picks)
        std::sort(list.begin(), list.end(), [](const Seen& a, const Seen& b) { return a.score > b.score; });
    else
        std::sort(list.begin(), list.end(), [](const Seen& a, const Seen& b) { return a.dist < b.dist; });
    std::string out;
    std::vector<int> used;
    for (const Seen& e : list) {
        if (used.size() >= 5) break;
        if (std::find(used.begin(), used.end(), e.id) != used.end()) continue;
        used.push_back(e.id);
        if (!out.empty()) out += " | ";
        out += Describe(w, e);
    }
    return out.empty() ? std::string("none") : out;
}

void Report(const World& w, Diag& dg, bool first) {
    char head[256];
    std::snprintf(head, sizeof(head), "auto branch: %s, %d colliders near, %d of %d rays hit, %d not read yet, %s", first ? "started scanning" : "scan",
                  dg.colliders, dg.hits, dg.rays, dg.pending, branch.target.have ? "target found" : "no target");
    std::string line = head;
    auto it = branch.grab ? surf.byId.find(branch.grab) : surf.byId.end();
    if (it != surf.byId.end() && !PlayerLayer(it->second.layer)) {
        line += "; last grab: " + LogName(w, it->second.name) + " [" + Clean(it->second.type, 32) + (branch.grabTree ? ", tree" : ", not tree") +
                (branch.grabBranchy ? ", branch-like" : "") + (branch.grabMat.empty() ? std::string() : ", material " + Clean(branch.grabMat, 24)) + "]";
    }
    line += "; candidates: " + Top(w, dg.picks, true);
    line += "; rejected: " + Top(w, dg.rejects, false);
    if (dg.hidden > 0) line += "; " + std::to_string(dg.hidden) + " player objects skipped";
    LOG("%s", line.c_str());
}

void RunScan(const Ctx& c, const World& w, Vec3 dir, const Avoid& av) {
    bool due = c.now >= branch.nextLog;
    Diag dg;
    Scan(w, dir, av, due ? &dg : nullptr);
    if (!due) return;
    Report(w, dg, !branch.logged);
    branch.logged = true;
    branch.nextLog = c.now + 10.0;
}

Vec3 Launch(const World& w, Vec3 to) {
    float s = w.scale;
    Vec3 d = un::Sub(to, w.headPos);
    float horiz = std::sqrt(d.x * d.x + d.z * d.z);
    float t = std::clamp(horiz / (5.5f * s), 0.35f, 1.0f);
    float g = 9.81f * s;
    Vec3 v{d.x / t, d.y / t + 0.5f * g * t, d.z / t};
    return ClampLen(v, 9.0f * s);
}

Vec3 AimPoint(const World& w) {
    float s = w.scale;
    Vec3 toMe = Flat(un::Sub(w.headPos, branch.target.point));
    return un::Add(un::Add(branch.target.point, Vec3{0.0f, 0.3f * s, 0.0f}), un::Mul(toMe, 0.3f * s));
}

void BranchTick(const Ctx& c, const World& w, const Touches& t, Motion& m) {
    bool on = !c.stopping && c.on("auto_branch") && w.ready && w.rb && !fly.active && !Holding();
    if (!on) {
        branch = BranchState{};
        return;
    }
    float s = w.scale;
    Avoid av;
    if (t.Any()) {
        branch.air = 0.0f;
        branch.flying = false;
        bool grip = false;
        for (int i = 0; i < 2; ++i) {
            if (!t.on[i] || !t.real[i]) continue;
            int id = t.hit[i].collider;
            av.Add(t.hit[i].point, id);
            branch.contact = true;
            branch.lastPoint = t.hit[i].point;
            branch.lastId = id;
            branch.grab = id;
            branch.grabTree = t.tree[i];
            branch.grabBranchy = t.branchy[i];
            branch.grabMat = t.material[i];
            if (t.branchy[i] || (branch.target.have && id == branch.target.id)) grip = true;
        }
        if (!grip || branch.waitRelease) {
            branch.hold = 0.0f;
            branch.armed = false;
            branch.armedFor = 0.0f;
            return;
        }
        bool first = branch.hold < 0.1f;
        branch.hold += c.dt;
        if (branch.hold < 0.1f) return;
        if (first) branch.scanIn = 0.0f;
        branch.scanIn -= c.dt;
        if (branch.scanIn <= 0.0f) {
            branch.scanIn = 0.3f;
            RunScan(c, w, un::Rotate(w.headRot, {0, 0, 1}), av);
        }
        branch.armed = branch.target.have;
        if (branch.armed) {
            branch.armedFor += c.dt;
            if (branch.armedFor > 1.5f) {
                branch.armed = false;
                branch.waitRelease = true;
                branch.target = Pick{};
            }
        }
        return;
    }
    branch.air += c.dt;
    if (branch.waitRelease) {
        branch.waitRelease = false;
        branch.armed = false;
        branch.target = Pick{};
    }
    branch.hold = 0.0f;
    branch.armedFor = 0.0f;
    if (branch.armed) {
        branch.armed = false;
        if (branch.target.have) {
            m.Put(Launch(w, AimPoint(w)));
            branch.flying = true;
            branch.scanIn = 0.3f;
            branch.lost = 0.0f;
        }
        return;
    }
    if (branch.air > 1.6f) {
        branch.target = Pick{};
        branch.flying = false;
        return;
    }
    if (branch.contact) av.Add(branch.lastPoint, branch.lastId);
    bool arriving = branch.target.have && un::Dist(AimPoint(w), w.headPos) < 2.0f * s;
    branch.scanIn -= c.dt;
    if (branch.scanIn <= 0.0f && !arriving) {
        branch.scanIn = 0.3f;
        Pick keep = branch.target;
        Vec3 dir = Flat(m.v);
        float flat = std::sqrt(m.v.x * m.v.x + m.v.z * m.v.z);
        if (un::Len(dir) < 0.5f || flat < 1.0f * s) dir = un::Rotate(w.headRot, {0, 0, 1});
        RunScan(c, w, dir, av);
        if (!branch.target.have && keep.have) {
            branch.lost += 0.3f;
            if (branch.lost < 0.9f) branch.target = keep;
        } else {
            branch.lost = 0.0f;
        }
    }
    if (!branch.target.have) return;
    Vec3 aim = AimPoint(w);
    Vec3 to = un::Sub(aim, w.headPos);
    if (un::Len(to) < 0.6f * s) return;
    float flat = std::sqrt(m.v.x * m.v.x + m.v.z * m.v.z);
    float ahead = un::Dot(Flat(m.v), Flat(to));
    if (branch.flying ? ahead < 0.0f : (flat < 1.5f * s || ahead < 0.3f)) return;
    m.Put(un::Lerp(m.v, Launch(w, aim), Ease(c.dt, branch.flying ? 3.0f : 2.0f)));
}

void RestoreData() {
    mono::Object* list = slip.list.get();
    int count = 0;
    char* base = DataReady() ? ListData(list, slip.elemSize, count) : nullptr;
    if (base) {
        for (const DataEdit& e : slip.data) {
            if (e.index >= count) continue;
            float* v = (float*)(base + (size_t)e.index * slip.elemSize + (matSlide.off - kHeader));
            if (*v == e.wrote) *v = e.was;
        }
    }
    slip.data.clear();
    slip.list.reset();
}

void RestoreSurfaces() {
    for (SurfaceEdit& e : slip.surfaces) {
        mono::Object* o = e.obj.get();
        if (un::Alive(o) && surfaceSlide.Get<float>(o, e.wrote) == e.wrote) surfaceSlide.Set<float>(o, e.was);
    }
    slip.surfaces.clear();
    slip.lastCollider[0] = slip.lastCollider[1] = 0;
}

void LowerData(mono::Object* player, float target) {
    mono::Object* list = MaterialList(player);
    if (list != slip.list.get()) {
        RestoreData();
        if (list) slip.list.set(list);
    }
    int count = 0;
    char* base = list && DataReady() ? ListData(list, slip.elemSize, count) : nullptr;
    if (!base) return;
    for (int i = 0; i < count; ++i) {
        char* e = base + (size_t)i * slip.elemSize;
        if (*(uint8_t*)(e + (matOverride.off - kHeader)) == 0) continue;
        float* v = (float*)(e + (matSlide.off - kHeader));
        if (!std::isfinite(*v) || *v <= target) continue;
        DataEdit* edit = nullptr;
        for (DataEdit& d : slip.data)
            if (d.index == i) {
                edit = &d;
                break;
            }
        if (!edit) {
            slip.data.push_back({i, *v, target});
            edit = &slip.data.back();
        } else if (*v != edit->wrote) {
            edit->was = *v;
        }
        edit->wrote = target;
        *v = target;
    }
}

void LowerSurface(const Touches& t, float target) {
    static mono::Class* overrideClass = un::Cls("GorillaSurfaceOverride");
    if (!overrideClass || !surfaceSlide.ok() || !hitCollider.ok()) return;
    for (int i = 0; i < 2; ++i) {
        if (!t.on[i] || t.hit[i].collider == 0 || t.hit[i].collider == slip.lastCollider[i]) continue;
        slip.lastCollider[i] = t.hit[i].collider;
        Hit h = t.hit[i];
        mono::Object* col = hitCollider.Call(&h);
        mono::Object* so = un::Alive(col) ? un::GetComponent(col, overrideClass) : nullptr;
        if (!so) continue;
        float cur = surfaceSlide.Get<float>(so, -1.0f);
        if (!std::isfinite(cur) || cur <= target) continue;
        bool known = false;
        for (SurfaceEdit& e : slip.surfaces)
            if (e.obj.get() == so) known = true;
        if (known || slip.surfaces.size() >= 256) continue;
        SurfaceEdit e;
        e.obj.set(so);
        e.was = cur;
        e.wrote = target;
        surfaceSlide.Set<float>(so, target);
        slip.surfaces.push_back(std::move(e));
    }
}

void NoSlipTick(const Ctx& c, const World& w, const Touches& t) {
    bool frozen = w.player && frozenFlag.Get<uint8_t>(w.player) != 0;
    bool on = !c.stopping && c.on("no_slip") && w.ready && !frozen;
    gt::Force(w.player, iceLimit, 2.0f, on, iceState);
    if (!on) {
        if (slip.list.held() || !slip.data.empty()) RestoreData();
        if (!slip.surfaces.empty()) RestoreSurfaces();
        slip.rescan = 0.0f;
        return;
    }
    float target = slideFactor.Get<float>(w.player, 0.03f);
    if (!std::isfinite(target) || target < 0.0f || target > 0.2f) target = 0.03f;
    slip.rescan -= c.dt;
    if (slip.rescan <= 0.0f) {
        slip.rescan = 2.0f;
        LowerData(w.player, target);
    }
    LowerSurface(t, target);
}

bool Near(Vec3 a, Vec3 b) { return un::Dist(a, b) < 1e-4f; }

void ArmsRestore(const World& w) {
    if (!arms.on) return;
    mono::Object* p = w.player;
    if (un::Alive(p)) {
        for (int i = 0; i < 2; ++i) {
            uint8_t left = i == 0 ? 1 : 0;
            setHandOffsets.Call(p, {&left, &arms.base[i], &arms.baseRot[i]});
        }
        float cur = armGet.Val<float>(p, {}, arms.baseMax);
        if (std::fabs(cur - arms.writtenMax) < 1e-4f) armSet.Call(p, {&arms.baseMax});
    }
    arms.on = false;
    arms.k = 1.0f;
}

void ArmsTick(const Ctx& c, const World& w) {
    bool want = !c.stopping && c.on("long_arms") && w.ready;
    mono::Object* p = w.player;
    if (c.stopping || !un::Alive(p)) {
        ArmsRestore(w);
        return;
    }
    float target = want ? 1.35f : 1.0f;
    arms.k += (target - arms.k) * Ease(c.dt, 6.0f);
    if (!arms.on && !want) {
        arms.k = 1.0f;
        return;
    }
    if (!arms.on) {
        for (int i = 0; i < 2; ++i) {
            uint8_t left = i == 0 ? 1 : 0;
            arms.base[i] = getHandOffset.Val<Vec3>(p, {&left});
            arms.baseRot[i] = getHandRot.Val<Quat>(p, {&left}, Quat{});
            arms.written[i] = arms.base[i];
        }
        arms.baseMax = armGet.Val<float>(p, {}, 1.0f);
        arms.writtenMax = std::max(arms.baseMax, 1.6f);
        armSet.Call(p, {&arms.writtenMax});
        arms.on = true;
        arms.k = 1.0f;
    }
    float s = w.scale;
    for (int i = 0; i < 2; ++i) {
        uint8_t left = i == 0 ? 1 : 0;
        Vec3 cur = getHandOffset.Val<Vec3>(p, {&left});
        if (!Near(cur, arms.written[i])) {
            arms.base[i] = cur;
            arms.baseRot[i] = getHandRot.Val<Quat>(p, {&left}, Quat{});
        }
        mono::Object* ctl = controller.Call(p, {&left});
        if (!un::Alive(ctl)) continue;
        Vec3 cpos = un::Position(ctl);
        Quat crot = un::Rotation(ctl);
        Vec3 hand = un::Add(cpos, un::Mul(un::Rotate(crot, arms.base[i]), s));
        Vec3 ext = un::Mul(un::Sub(hand, w.headPos), arms.k - 1.0f);
        Vec3 off = un::Add(arms.base[i], un::Mul(un::Rotate(un::Inverse(crot), ext), 1.0f / s));
        if (!un::Finite(off)) continue;
        setHandOffsets.Call(p, {&left, &off, &arms.baseRot[i]});
        arms.written[i] = off;
    }
    if (!want && std::fabs(arms.k - 1.0f) < 0.01f) ArmsRestore(w);
}

void Boost(mono::Object* p, un::Fd& f, float mult, bool legit, float fast, gt::Scaled& s) {
    if (!p || !f.ok() || !(fast > 0.01f)) {
        gt::Scale(nullptr, f, 1.0f, s);
        return;
    }
    float cur = f.Get<float>(p);
    bool ours = s.obj.held() && s.obj.get() == p && cur == s.written;
    float base = ours ? s.base : cur;
    if (!(base > 0.01f) || !std::isfinite(base)) {
        gt::Scale(p, f, 1.0f, s);
        return;
    }
    float m = mult;
    if (legit && fast > base) m *= fast / base;
    m = std::min(m, std::max(1.0f, 1.9f * fast / base));
    gt::Scale(p, f, m, s);
}

void SpeedTick(const Ctx& c, const World& w) {
    bool live = !c.stopping && w.ready;
    float speed = live ? std::clamp(c.value("player_speed", 1.0f), 1.0f, 3.0f) : 1.0f;
    float push = live ? std::clamp(c.value("jump_power", 1.0f), 1.0f, 3.0f) : 1.0f;
    bool legit = live && c.on("legit_speed");
    float fm = 0.0f, fl = 0.0f;
    bool want = live && (speed > 1.0f + 1e-4f || push > 1.0f + 1e-4f || legit);
    mono::Object* game = want ? modeActive.Call(nullptr) : nullptr;
    if (un::Alive(game)) {
        float a = fastMult.Get<float>(game, 0.0f), b = fastLimit.Get<float>(game, 0.0f);
        if (a > 0.5f && a < 10.0f) fm = a;
        if (b > 1.0f && b < 60.0f) fl = b;
    }
    mono::Object* p = want ? w.player : nullptr;
    Boost(p, jumpMult, push * speed, legit, fm, multState);
    Boost(p, jumpLimit, speed, legit, fl, limitState);
}

bool Has(const std::string& id) {
    for (const char* k : kIds)
        if (id == k) return true;
    return false;
}

}

bool Resolve() { return touching.ok() && setVelocity.ok(); }

bool Supported(const std::string& id) {
    if (!Has(id)) return false;
    if (id == "fly") return gravitySet.ok() && gravityGet.ok() && setVelocity.ok();
    if (id == "jetpack") return setVelocity.ok();
    if (id == "fly_steps")
        return myRigView.ok() && photonView.ok() && sendRpc.ok() && packDir.ok() && arraySet.ok() && lastTapSound.ok() && netInRoom.ok();
    if (id == "noclip")
        return gravitySet.ok() && gravityGet.ok() && setVelocity.ok() && walkLayers.ok() && headCol.ok() && bodyCol.ok() && excludeGet.ok() &&
               excludeSet.ok() && resetHands.ok() && controller.ok() && sphereRadius.ok() && capRadius.ok() && capHeight.ok() && toWorld.ok() &&
               checkSphere.ok() && raycast.ok();
    if (id == "platforms") return primitive.ok();
    if (id == "sticky_platforms") return primitive.ok();
    if (id == "wall_climb") return CanStick() && tapData.ok() && overlap.ok();
    if (id == "tree_climb") return CanStick() && tapData.ok() && overlap.ok() && hitCollider.ok() && colliderBounds.ok();
    if (id == "auto_branch")
        return overlap.ok() && colliderBounds.ok() && tapData.ok() && raycast.ok() && hitCollider.ok() && setVelocity.ok() &&
               (colliderRay.ok() || (closestPoint.ok() && meshConvex.ok()));
    if (id == "no_slip") return iceLimit.ok() && slideFactor.ok() && tapData.ok();
    if (id == "long_arms") return setHandOffsets.ok() && getHandOffset.ok() && getHandRot.ok() && controller.ok() && armSet.ok() && armGet.ok();
    if (id == "player_speed") return jumpLimit.ok() && jumpMult.ok() && modeActive.ok() && fastLimit.ok() && fastMult.ok();
    if (id == "jump_power") return jumpMult.ok() && modeActive.ok() && fastMult.ok();
    if (id == "legit_speed") return jumpLimit.ok() && jumpMult.ok() && modeActive.ok() && fastLimit.ok() && fastMult.ok();
    return false;
}

void Tick(const Ctx& c) {
    if (!c.w) return;
    const World& w = *c.w;
    if (!w.ready) return;
    if (surf.byId.size() > 2048) surf.byId.clear();
    bool trees = !c.stopping && (c.on("tree_climb") || c.on("auto_branch"));
    bool needTouch = trees || (!c.stopping && (c.on("wall_climb") || c.on("no_slip")));
    Touches t = needTouch ? ReadTouches(w) : Touches{};
    if (trees) ClassifyTouches(w, t);
    bool combo = c.on("leave_hold") && gt::AllButtons(w);
    Motion m{w.velocity};
    FlyTick(c, w, m, combo);
    StickTick(c, w, t);
    JetTick(c, w, m, combo);
    StepTick(c, w);
    PlatformTick(c, w);
    BranchTick(c, w, t, m);
    NoclipTick(c, w, m);
    if (m.set) SetVel(w, m.v);
    NoSlipTick(c, w, t);
    ArmsTick(c, w);
    SpeedTick(c, w);
}

void Release(const Ctx& c) {
    World none;
    const World& w = c.w ? *c.w : none;
    if (fly.active) {
        fly.active = false;
        Gravity(fly.gravityWas);
    }
    jetRamp = 0.0f;
    steps.next = -1.0;
    if (noclip.active) NoclipRestore();
    for (int i = 0; i < 2; ++i) {
        EndStick(i);
        sticks[i] = Stick{};
    }
    for (Platform& p : platforms) DropPlatform(p);
    un::Destroy(platformMat.get());
    platformMat.reset();
    branch = BranchState{};
    surf.byId.clear();
    surf.names.clear();
    surf.namesRead = false;
    surf.list.reset();
    gt::Force(nullptr, iceLimit, 2.0f, false, iceState);
    RestoreData();
    RestoreSurfaces();
    ArmsRestore(w);
    gt::Unscale(multState, jumpMult);
    gt::Unscale(limitState, jumpLimit);
}

void Action(const std::string&, const std::vector<std::string>&, const Ctx&) {}

std::string Result(const std::string&, const std::vector<std::string>&) { return {}; }

}
