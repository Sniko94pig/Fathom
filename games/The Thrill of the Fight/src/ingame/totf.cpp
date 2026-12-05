#include "ingame/totf.h"
#include "ingame/log.h"
#include <windows.h>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <vector>

namespace tt {

namespace {

using un::Fd;
using un::Fn;

Fd vrmInstance("VRManager", "<instance>k__BackingField");
Fd vrmHead("VRManager", "head");
Fd vrmLeft("VRManager", "leftController");
Fd vrmRight("VRManager", "rightController");
Fd vrmSteam("VRManager", "<usingSteamVR>k__BackingField");
Fd pcInstance("TotF.PlayerController", "instance");
Fd pcLeftTracker("TotF.PlayerController", "LeftHandTarget");
Fd pcRightTracker("TotF.PlayerController", "RightHandTarget");
Fd pcLeftFist("TotF.PlayerController", "<leftFist>k__BackingField");
Fd pcRightFist("TotF.PlayerController", "<rightFist>k__BackingField");
Fd pcGloveScale("TotF.PlayerController", "<gloveScale>k__BackingField");
Fd fistHandTarget("TotF.PlayerFist", "<handTarget>k__BackingField");
Fd fistCtrlTarget("TotF.PlayerFist", "<controllerTarget>k__BackingField");
Fd fistLocalFwd("TotF.PlayerFist", "localForwardDirection");
Fd hitboxRb("TotF.Hitbox", "rb");
Fd boutInstance("TotF.BoutController", "instance");
Fd boutBoxers("TotF.BoutController", "<boxers>k__BackingField");
Fd boutKo("TotF.BoutController", "boutOverByKO");
Fd enemyGettingUp("TotF.EnemyController", "isGettingUp");
Fd enemyKneeling("TotF.EnemyController", "isKneeling");
Fd boxerTimer("TotF.BoxerController", "<knockdownTimer>k__BackingField");
Fn enemyGetUp("TotF.EnemyController", "GetUp", 1);
Fd vrmIntegration("VRManager", "integration");
Fd ovrPaused("OculusVRIntegration", "paused");
Fn timeScaleGet("UnityEngine.Time", "get_timeScale", 0);
Fd boxerHurtboxes("TotF.BoxerController", "hurtboxes");
Fd boxerDown("TotF.BoxerController", "<isDown>k__BackingField");
Fd boxerStay("TotF.BoxerController", "<stayDown>k__BackingField");
Fd hurtType("TotF.Hurtbox", "type");
Fd trackerDevice("TotF.PlayerHandTracker", "device");
Fd steamTracked("SteamVRInputDevice", "trackedObject");
Fd trackedIndex("SteamVR_TrackedObject", "index");
Fd colImpulse("UnityEngine.Collision", "m_Impulse");
Fd colRelVel("UnityEngine.Collision", "m_RelativeVelocity");
Fd colRb("UnityEngine.Collision", "m_Rigidbody");
Fd colCount("UnityEngine.Collision", "m_ContactCount");
Fd colReused("UnityEngine.Collision", "m_ReusedContacts");
Fd cpPoint("UnityEngine.ContactPoint", "m_Point");
Fd cpNormal("UnityEngine.ContactPoint", "m_Normal");
Fn fightHappening("TotF.BoutController", "IsFightHappening", 0);
Fn hurtReceive("TotF.Hurtbox", "ReceiveHitboxCollision", 3);
Fn trackerVibrate("TotF.PlayerHandTracker", "Vibrate", 1);
Fn trLocalPos("UnityEngine.Transform", "get_localPosition", 0);
Fn trPoint("UnityEngine.Transform", "TransformPoint", {"UnityEngine.Vector3"});
Fn steamInput("SteamVR_Controller", "Input", 1);
Fn steamPress("SteamVR_Controller/Device", "GetPress", {"System.UInt64"});
Fn steamAxis("SteamVR_Controller/Device", "GetAxis", {"Valve.VR.EVRButtonId"});

struct Ovr {
    bool tried = false;
    mono::Method* button = nullptr;
    mono::Method* axis = nullptr;
    mono::Method* vib = nullptr;
    int y = 512, rIndex = 2, touch = 3, lTouch = 1, rTouch = 2;
} ovr;

struct Glove {
    un::Hold target;
    Vec3 base, written;
    bool held = false;
};

struct HurtCache {
    un::Hold enemy, head, body;
};

Glove gloves[2];
HurtCache hurt;
un::Hold fallbackEnemy;
Object* trackers[2] = {nullptr, nullptr};
ULONGLONG stopAt[2] = {0, 0};
int enemySearch = 0;
bool collisionChecked = false, collisionOk = false;

bool Same(Vec3 a, Vec3 b) { return std::fabs(a.x - b.x) < 1e-6f && std::fabs(a.y - b.y) < 1e-6f && std::fabs(a.z - b.z) < 1e-6f; }

void OvrInit() {
    if (ovr.tried) return;
    ovr.tried = true;
    mono::Class* c = un::Cls("OVRInput");
    if (!c) return;
    const char* seps[] = {"OVRInput/", "OVRInput.", "OVRInput+"};
    for (const char* s : seps) {
        std::string btn = std::string(s) + "RawButton", ax = std::string(s) + "RawAxis1D", ctl = std::string(s) + "Controller";
        if (!ovr.button) ovr.button = mono::FindMethod(c, "Get", std::vector<std::string>{btn, ctl});
        if (!ovr.axis) ovr.axis = mono::FindMethod(c, "Get", std::vector<std::string>{ax, ctl});
        if (!ovr.vib) ovr.vib = mono::FindMethod(c, "SetControllerVibration", std::vector<std::string>{"System.Single", "System.Single", ctl});
    }
    auto val = [&](const char* nested, const char* name, int fallback) {
        mono::Class* e = mono::Nested(c, nested);
        int v = e ? mono::EnumValue(e, name) : -1;
        return v > 0 ? v : fallback;
    };
    ovr.y = val("RawButton", "Y", 512);
    ovr.rIndex = val("RawAxis1D", "RIndexTrigger", 2);
    ovr.touch = val("Controller", "Touch", 3);
    ovr.lTouch = val("Controller", "LTouch", 1);
    ovr.rTouch = val("Controller", "RTouch", 2);
    if (!ovr.button || !ovr.axis) LOG("the Oculus controller buttons were not found");
    if (!ovr.vib) LOG("the Oculus controller buzz was not found, the game's own buzz is used");
}

bool SteamMode() { return vrmSteam.ok() && vrmSteam.StaticVal<uint8_t>(0) != 0; }

Object* SteamDevice(Object* tracker) {
    static mono::Class* steamDev = un::Cls("SteamVRInputDevice");
    Object* dev = tracker ? trackerDevice.Ref(tracker) : nullptr;
    if (!un::Alive(dev) || !un::IsA(dev, steamDev)) return nullptr;
    Object* tracked = steamTracked.Ref(dev);
    if (!un::Alive(tracked)) return nullptr;
    int index = trackedIndex.Get<int>(tracked, -1);
    if (index < 0) return nullptr;
    Object* d = steamInput.Call(nullptr, {&index});
    return d;
}

void ReadInputs(World& w) {
    w.steam = SteamMode();
    if (w.steam) {
        Object* l = SteamDevice(trackers[0]);
        Object* r = SteamDevice(trackers[1]);
        uint64_t menu = 2;
        int trigger = 33;
        if (l) w.lSecondary = steamPress.Bool(l, {&menu});
        if (r) w.rTrigger = steamAxis.Val<un::Vec2>(r, {&trigger}).x;
        return;
    }
    OvrInit();
    if (ovr.button) {
        void* args[2] = {&ovr.y, &ovr.touch};
        bool ok = false;
        Object* res = mono::Invoke(ovr.button, nullptr, args, &ok);
        w.lSecondary = ok && mono::Result<uint8_t>(res, 0) != 0;
    }
    if (ovr.axis) {
        void* args[2] = {&ovr.rIndex, &ovr.touch};
        bool ok = false;
        Object* res = mono::Invoke(ovr.axis, nullptr, args, &ok);
        float v = ok ? mono::Result<float>(res, 0.0f) : 0.0f;
        w.rTrigger = std::isfinite(v) ? std::clamp(v, 0.0f, 1.0f) : 0.0f;
    }
}

void ReadHand(Hand& h, int index, Object* player, Object* vrm, Fd& trackerFd, Fd& fistFd, Fd& ctrlFd) {
    h = Hand{};
    trackers[index] = nullptr;
    Object* tracker = player ? trackerFd.Ref(player) : nullptr;
    if (!un::Alive(tracker)) tracker = nullptr;
    trackers[index] = tracker;
    Object* tr = tracker ? un::TransformOf(tracker) : nullptr;
    if (!tr && vrm) {
        Object* c = ctrlFd.Ref(vrm);
        if (un::Alive(c)) tr = un::TransformOf(c);
    }
    if (!tr) return;
    h.tr = tr;
    h.pos = un::Position(tr);
    h.rot = un::Rotation(tr);
    h.valid = un::Finite(h.pos);
    Object* fist = player ? fistFd.Ref(player) : nullptr;
    if (!un::Alive(fist)) return;
    h.fist = fist;
    Object* t = fistHandTarget.Ref(fist);
    Object* c = fistCtrlTarget.Ref(fist);
    h.target = un::Alive(t) ? t : nullptr;
    h.ctrl = un::Alive(c) ? c : nullptr;
    if (!h.target || !fistLocalFwd.ok()) return;
    Vec3 local = un::Norm(fistLocalFwd.Get<Vec3>(fist));
    if (un::Len(local) < 0.5f) return;
    h.fwd = un::Norm(un::Rotate(un::Rotation(h.target), local));
    h.fwdValid = un::Len(h.fwd) > 0.5f;
}

Vec3 BaseLocal(int index, Object* target) {
    Vec3 cur = LocalPosition(target);
    Glove& g = gloves[index];
    if (!g.held || g.target.get() != target) return cur;
    if (!Same(cur, g.written)) g.base = cur;
    return g.base;
}

mono::Class* EnemyClass() {
    static mono::Class* c = un::Cls("TotF.EnemyController");
    return c;
}

bool GettingUp(Object* boxer) { return enemyGettingUp.ok() && enemyGettingUp.Get<uint8_t>(boxer, 0) != 0; }

Object* BoutEnemy(Object* bout) {
    mono::Class* ec = EnemyClass();
    if (!ec || !boutBoxers.ok()) return nullptr;
    for (Object* b : un::ArrayItems(boutBoxers.Ref(bout)))
        if (un::Alive(b) && un::IsA(b, ec)) return b;
    return nullptr;
}

bool GamePaused(Object* vrm) {
    float ts = timeScaleGet.Val<float>(nullptr, {}, 1.0f);
    if (!(ts > 1e-4f)) return true;
    if (!vrm || !vrmIntegration.ok() || !ovrPaused.ok()) return false;
    static mono::Class* oculus = un::Cls("OculusVRIntegration");
    Object* i = vrmIntegration.Ref(vrm);
    return un::Alive(i) && oculus && un::IsA(i, oculus) && ovrPaused.Get<uint8_t>(i, 0) != 0;
}

Object* FindEnemy(bool full) {
    Object* held = fallbackEnemy.get();
    if (un::Alive(held) && un::ActiveInHierarchy(held)) return held;
    fallbackEnemy.reset();
    if (!full || ++enemySearch < 4) return nullptr;
    enemySearch = 0;
    mono::Class* enemyClass = EnemyClass();
    if (!enemyClass) return nullptr;
    for (Object* e : un::FindAll(enemyClass)) {
        if (!un::ActiveInHierarchy(e)) continue;
        fallbackEnemy.set(e);
        return e;
    }
    return nullptr;
}

bool CollisionReady() {
    if (collisionChecked) return collisionOk;
    collisionChecked = true;
    mono::Class* cp = un::Cls("UnityEngine.ContactPoint");
    int header = (int)(2 * sizeof(void*));
    collisionOk = cp && un::Cls("UnityEngine.Collision") && cpPoint.ok() && cpNormal.ok() && colCount.ok() && colReused.ok() &&
                  colRelVel.ok() && colImpulse.ok() && colRb.ok() && cpPoint.off == header && cpNormal.off == header + 12 &&
                  mono::ClassSize(cp) >= 24;
    if (!collisionOk) LOG("the game's hit data is laid out differently than expected, the menu's own hits are switched off");
    return collisionOk;
}

Object* MakeCollision(Vec3 point, Vec3 normal, Vec3 rel, Object* rb) {
    if (!CollisionReady()) return nullptr;
    mono::Class* colClass = un::Cls("UnityEngine.Collision");
    mono::Class* cpClass = un::Cls("UnityEngine.ContactPoint");
    int size = mono::ClassSize(cpClass);
    int header = (int)(2 * sizeof(void*));
    Object* arr = mono::NewArray(cpClass, 1);
    char* p = arr ? (char*)mono::Data(arr, size) : nullptr;
    if (!p) return nullptr;
    std::memset(p, 0, (size_t)size);
    std::memcpy(p + (cpPoint.off - header), &point, sizeof(Vec3));
    std::memcpy(p + (cpNormal.off - header), &normal, sizeof(Vec3));
    Object* col = mono::New(colClass);
    if (!col) return nullptr;
    colCount.Set<int>(col, 1);
    colReused.SetRef(col, arr);
    colRelVel.Set<Vec3>(col, rel);
    colImpulse.Set<Vec3>(col, normal);
    if (un::Alive(rb)) colRb.SetRef(col, rb);
    return col;
}

void StopBuzz(int index) {
    stopAt[index] = 0;
    if (!ovr.vib) return;
    float f = 0.0f, a = 0.0f;
    int ctl = index == 0 ? ovr.lTouch : ovr.rTouch;
    void* args[3] = {&f, &a, &ctl};
    mono::Invoke(ovr.vib, nullptr, args);
}

}

Vec3 LocalPosition(Object* tr) {
    Object* t = un::TransformOf(tr);
    return t ? trLocalPos.Val<Vec3>(t) : Vec3{};
}

Vec3 TransformPoint(Object* tr, Vec3 local) {
    Object* t = un::TransformOf(tr);
    return t ? trPoint.Val<Vec3>(t, {&local}) : local;
}

bool Resolve(std::string& err) {
    (void)err;
    un::Cls("VRManager");
    un::Cls("TotF.PlayerController");
    un::Cls("TotF.PlayerFist");
    un::Cls("TotF.BoutController");
    return true;
}

void Read(World& out, bool full) {
    World w;
    trackers[0] = trackers[1] = nullptr;
    Object* vrm = vrmInstance.Static();
    if (!un::Alive(vrm)) vrm = nullptr;
    Object* player = pcInstance.Static();
    if (!un::Alive(player)) player = nullptr;
    w.vrm = vrm;
    w.player = player;

    Object* head = vrm ? vrmHead.Ref(vrm) : nullptr;
    if (!un::Alive(head)) {
        Object* cam = un::MainCamera();
        head = cam ? un::TransformOf(cam) : nullptr;
    }
    if (un::Alive(head)) {
        w.camera = head;
        w.headPos = un::Position(head);
        w.headRot = un::Rotation(head);
        w.headValid = un::Finite(w.headPos);
    }

    ReadHand(w.left, 0, player, vrm, pcLeftTracker, pcLeftFist, vrmLeft);
    ReadHand(w.right, 1, player, vrm, pcRightTracker, pcRightFist, vrmRight);

    float s = w.left.tr ? un::LossyScale(w.left.tr).x : 1.0f;
    w.scale = std::isfinite(s) && s > 0.05f && s < 20.0f ? s : 1.0f;

    if (w.right.fist && w.right.target && w.right.ctrl) {
        Vec3 center = GloveBase(w.right, 1);
        Vec3 fwd = w.right.fwdValid ? w.right.fwd : un::Rotate(un::Rotation(w.right.target), Vec3{0, 0, 1});
        float glove = pcGloveScale.Get<float>(player, 1.0f);
        if (!std::isfinite(glove) || glove < 0.5f || glove > 2.0f) glove = 1.0f;
        if (un::Finite(center)) {
            w.rightGlove = center;
            w.rightGloveValid = true;
            w.finger = un::Add(center, un::Mul(fwd, 0.05f * glove * w.scale));
            w.fingerValid = un::Finite(w.finger);
            w.aim = fwd;
            w.aimValid = w.fingerValid && un::Finite(fwd) && un::Len(fwd) > 0.5f;
        }
    } else if (w.right.valid) {
        w.rightGlove = w.right.pos;
        w.rightGloveValid = true;
        w.aim = un::Rotate(w.right.rot, Vec3{0, 0, 1});
        w.finger = un::Add(w.right.pos, un::Mul(w.aim, 0.08f * w.scale));
        w.fingerValid = un::Finite(w.finger);
        w.aimValid = w.fingerValid && un::Len(w.aim) > 0.5f;
    }

    ReadInputs(w);

    Object* bout = boutInstance.Static();
    if (un::Alive(bout)) {
        w.bout = bout;
        w.enemy = BoutEnemy(bout);
        w.fight = fightHappening.Bool(nullptr);
    }
    if (!w.enemy) w.enemy = FindEnemy(full);
    w.paused = GamePaused(vrm);
    if (w.enemy) w.enemyDown = IsDown(w.enemy);
    w.ready = w.headValid && w.left.valid && w.right.valid;
    out = w;
}

void Forget() {
    GloveRestore(0);
    GloveRestore(1);
    for (int i = 0; i < 2; ++i)
        if (stopAt[i]) StopBuzz(i);
    hurt.enemy.reset();
    hurt.head.reset();
    hurt.body.reset();
    fallbackEnemy.reset();
    trackers[0] = trackers[1] = nullptr;
}

void Vibrate(bool left, float amplitude, float duration) {
    OvrInit();
    int i = left ? 0 : 1;
    float a = std::clamp(amplitude, 0.0f, 1.0f);
    if (ovr.vib && !SteamMode()) {
        float f = 0.5f;
        int ctl = left ? ovr.lTouch : ovr.rTouch;
        void* args[3] = {&f, &a, &ctl};
        bool ok = false;
        mono::Invoke(ovr.vib, nullptr, args, &ok);
        if (ok) {
            stopAt[i] = GetTickCount64() + (ULONGLONG)(std::clamp(duration, 0.01f, 1.0f) * 1000.0f);
            return;
        }
    }
    Object* tracker = trackers[i];
    if (un::Alive(tracker)) trackerVibrate.Call(tracker, {&a});
}

void Haptics() {
    ULONGLONG now = GetTickCount64();
    for (int i = 0; i < 2; ++i)
        if (stopAt[i] && now >= stopAt[i]) StopBuzz(i);
}

bool HitReady() { return CollisionReady() && hurtReceive.ok() && boxerHurtboxes.ok() && hurtType.ok() && hitboxRb.ok(); }

bool GlovesReady() {
    return pcLeftFist.ok() && pcRightFist.ok() && fistHandTarget.ok() && fistCtrlTarget.ok() && trLocalPos.ok() && trPoint.ok();
}

Object* EnemyHurtbox(Object* enemy, int type) {
    if (!un::Alive(enemy)) return nullptr;
    if (hurt.enemy.get() != enemy) {
        hurt.enemy.reset();
        hurt.head.reset();
        hurt.body.reset();
        Object* arr = boxerHurtboxes.Ref(enemy);
        for (Object* hb : un::ArrayItems(arr)) {
            if (!un::Alive(hb)) continue;
            int t = hurtType.Get<int>(hb, -1);
            if (t == 0 && !hurt.head.held()) hurt.head.set(hb);
            if (t == 1 && !hurt.body.held()) hurt.body.set(hb);
        }
        if (hurt.head.held() || hurt.body.held()) hurt.enemy.set(enemy);
    }
    Object* r = type == 0 ? hurt.head.get() : hurt.body.get();
    if (!un::Alive(r)) r = type == 0 ? hurt.body.get() : hurt.head.get();
    return un::Alive(r) ? r : nullptr;
}

bool Hit(const World& w, bool head, float force, bool right) {
    Object* enemy = w.enemy;
    if (!un::Alive(enemy) || !std::isfinite(force) || force <= 0.0f) return false;
    Object* fist = right ? w.right.fist : w.left.fist;
    if (!un::Alive(fist)) fist = right ? w.left.fist : w.right.fist;
    if (!un::Alive(fist)) return false;
    Object* hb = EnemyHurtbox(enemy, head ? 0 : 1);
    if (!hb) return false;
    Vec3 c = un::Position(hb);
    Vec3 to = un::Sub(w.headPos, c);
    to.y = 0.0f;
    Vec3 dir = un::Norm(to);
    if (un::Len(dir) < 0.5f) dir = un::Forward(hb);
    Vec3 point = un::Add(c, un::Mul(dir, head ? 0.09f : 0.12f));
    Vec3 rel = un::Mul(dir, -6.0f);
    Object* col = MakeCollision(point, dir, rel, hitboxRb.Ref(fist));
    if (!col) return false;
    float f = force;
    bool ok = false;
    hurtReceive.CallV(hb, {&f, fist, col}, &ok);
    return ok;
}

bool IsDown(Object* boxer) { return un::Alive(boxer) && boxerDown.Get<uint8_t>(boxer, 0) != 0; }

void StayDown(Object* boxer, bool on) {
    if (!un::Alive(boxer) || !boxerStay.ok()) return;
    uint8_t want = on ? 1 : 0;
    if (boxerStay.Get<uint8_t>(boxer, 0) != want) boxerStay.Set<uint8_t>(boxer, want);
}

bool StayingDown(Object* boxer) { return un::Alive(boxer) && boxerStay.ok() && boxerStay.Get<uint8_t>(boxer, 0) != 0; }

bool Rising(Object* boxer) {
    mono::Class* ec = EnemyClass();
    if (!IsDown(boxer) || !ec || !un::IsA(boxer, ec)) return false;
    bool kneeling = enemyKneeling.ok() && enemyKneeling.Get<uint8_t>(boxer, 0) != 0;
    bool kneelDone = kneeling && boxerTimer.ok() && boxerTimer.Get<float>(boxer, 1.0f) <= 0.0f;
    return GettingUp(boxer) || kneelDone;
}

void LetUp(Object* boxer) {
    if (!un::Alive(boxer)) return;
    StayDown(boxer, false);
    if (!Rising(boxer)) return;
    bool gettingUp = GettingUp(boxer);
    bool fromKo = false, ok = false;
    if (enemyGetUp.ok()) enemyGetUp.Call(boxer, {&fromKo}, &ok);
    if (!ok && gettingUp) enemyGettingUp.Set<uint8_t>(boxer, 0);
    LOG("the opponent was let up after the menu held it down");
}

bool KoCalled(Object* bout) { return un::Alive(bout) && boutKo.ok() && boutKo.Get<uint8_t>(bout, 0) != 0; }

Vec3 GloveBase(const Hand& h, int index) {
    if (!h.target) return h.pos;
    Vec3 local = BaseLocal(index, h.target);
    return h.ctrl ? TransformPoint(h.ctrl, local) : un::Position(h.target);
}

void GloveSet(int index, Object* target, Object* ctrl, Vec3 worldOffset) {
    if (!un::Alive(target) || !un::Alive(ctrl) || !un::Finite(worldOffset)) return;
    Glove& g = gloves[index];
    if (g.held && g.target.get() != target) GloveRestore(index);
    Vec3 cur = LocalPosition(target);
    if (!g.held) {
        g.target.set(target);
        g.base = cur;
        g.written = cur;
        g.held = true;
    } else if (!Same(cur, g.written)) {
        g.base = cur;
    }
    float sc = un::LossyScale(ctrl).x;
    if (!std::isfinite(sc) || sc < 1e-3f) sc = 1.0f;
    Vec3 local = un::Mul(un::Rotate(un::Inverse(un::Rotation(ctrl)), worldOffset), 1.0f / sc);
    Vec3 want = un::Add(g.base, local);
    if (!un::Finite(want)) return;
    un::SetLocalPosition(target, want);
    g.written = LocalPosition(target);
}

void GloveRestore(int index) {
    Glove& g = gloves[index];
    if (!g.held) return;
    Object* t = g.target.get();
    if (un::Alive(t) && Same(LocalPosition(t), g.written)) un::SetLocalPosition(t, g.base);
    g.target.reset();
    g.held = false;
}

}
