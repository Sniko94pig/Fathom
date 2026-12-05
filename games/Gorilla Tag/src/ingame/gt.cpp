#include "ingame/gt.h"
#include "ingame/log.h"
#include <algorithm>
#include <cmath>
#include <unordered_map>
#include <unordered_set>

namespace gt {

namespace {

struct XrDevice {
    uint64_t id = 0;
    uint8_t init = 0;
    uint8_t pad[7] = {};
};

struct Cached {
    Object* owner = nullptr;
    std::string name, userId;
    int actor = -1;
    bool tagged = false, muted = false, talking = false, master = false;
    float scale = 1.0f;
    un::Color color;
    bool fresh = false;
};

struct AimState {
    Vec3 local{0, 0, 1};
    bool have = false;
};

un::Fn taggerInstance("GorillaTagger", "get_Instance", 0);
un::Fd taggerOffline("GorillaTagger", "offlineVRRig");
un::Fd taggerLeft("GorillaTagger", "leftHandTransform");
un::Fd taggerRight("GorillaTagger", "rightHandTransform");
un::Fd taggerLeftTip("GorillaTagger", "leftHandTriggerCollider");
un::Fd taggerRightTip("GorillaTagger", "rightHandTriggerCollider");
un::Fd taggerHead("GorillaTagger", "headCollider");
un::Fd taggerBody("GorillaTagger", "bodyCollider");
un::Fd taggerCamera("GorillaTagger", "mainCamera");
un::Fn taggerVibrate("GorillaTagger", "StartVibration", {"System.Boolean", "System.Single", "System.Single"});

un::Fn playerInstance("GorillaLocomotion.GTPlayer", "get_Instance", 0);
un::Fn playerScale("GorillaLocomotion.GTPlayer", "get_scale", 0);
un::Fn playerBody("GorillaLocomotion.GTPlayer", "get_playerRigidBody", 0);
un::Fn bodyVelocity("UnityEngine.Rigidbody", "get_linearVelocity", 0);

un::Fd pollerInstance("ControllerInputPoller", "instance");
un::Fd leftIndex("ControllerInputPoller", "leftControllerIndexFloat");
un::Fd rightIndex("ControllerInputPoller", "rightControllerIndexFloat");
un::Fd leftGrip("ControllerInputPoller", "leftControllerGripFloat");
un::Fd rightGrip("ControllerInputPoller", "rightControllerGripFloat");
un::Fd leftPrimary("ControllerInputPoller", "leftControllerPrimaryButton");
un::Fd leftSecondary("ControllerInputPoller", "leftControllerSecondaryButton");
un::Fd rightPrimary("ControllerInputPoller", "rightControllerPrimaryButton");
un::Fd rightSecondary("ControllerInputPoller", "rightControllerSecondaryButton");
un::Fd leftDevice("ControllerInputPoller", "leftControllerDevice");
un::Fn featureBool("UnityEngine.XR.InputDevices", "TryGetFeatureValue_bool", {"System.UInt64", "System.String", "System.Boolean&"});

un::Fd netInstance("NetworkSystem", "Instance");
un::Fn netInRoom("NetworkSystem", "get_InRoom", 0);
un::Fn netIsMaster("NetworkSystem", "get_IsMasterClient", 0);
un::Fn netPlayers("NetworkSystem", "get_RoomPlayerCount", 0);
un::Fn netLocal("NetworkSystem", "get_LocalPlayer", 0);

un::Fd activeContainers("VRRigCache", "m_activeRigContainers");
un::Fd containerRig("RigContainer", "vrrig");
un::Fn containerMuted("RigContainer", "get_IsMuted", 0);
un::Fd containerVoice("RigContainer", "voiceView");
un::Fn voiceSpeaking("Photon.Voice.PUN.PhotonVoiceView", "get_IsSpeaking", 0);

un::Fd rigCreator("VRRig", "creator");
un::Fd rigHead("VRRig", "head");
un::Fd mapTarget("VRMap", "rigTarget");
un::Fd rigColor("VRRig", "playerColor");
un::Fd rigVisibleName("VRRig", "playerNameVisible");
un::Fn rigScale("VRRig", "get_scaleFactor", 0);
un::Fn rigLoudness("VRRig", "get_SpeakingLoudness", 0);
un::Fd rigLoudMin("VRRig", "replacementVoiceLoudnessThreshold");

un::Fn playerNick("NetPlayer", "get_NickName", 0);
un::Fn playerUser("NetPlayer", "get_UserId", 0);
un::Fn playerActor("NetPlayer", "get_ActorNumber", 0);
un::Fn playerMaster("NetPlayer", "get_IsMasterClient", 0);

un::Fn modeActive("GorillaGameModes.GameMode", "get_ActiveGameMode", 0);
un::Fn modeIsTagged("GorillaGameModes.GameMode", "LocalIsTagged", 1);
un::Fn managerType("GorillaGameManager", "GameType", 0);
un::Fd tagIsTag("GorillaTagManager", "isCurrentlyTag");

std::unordered_map<Object*, Cached> cache;
un::Hold clickName;
AimState aimLeft, aimRight;
mono::Class* tagManagerClass = nullptr;
bool classesTried = false;

void Classes() {
    if (classesTried) return;
    classesTried = true;
    tagManagerClass = un::Cls("GorillaTagManager");
}

bool Finite(float v) { return std::isfinite(v); }

void ReadHand(Hand& h, Object* tr) {
    h.tr = un::Alive(tr) ? tr : nullptr;
    h.valid = h.tr != nullptr;
    if (!h.valid) return;
    h.pos = un::Position(h.tr);
    h.rot = un::Rotation(h.tr);
    if (!un::Finite(h.pos)) h.valid = false;
}

void Aim(Hand& h, Object* tip, float trigger, float scale, AimState& a) {
    if (!h.valid) return;
    if (un::Alive(tip) && trigger < 0.15f) {
        Vec3 d = un::Sub(un::Position(tip), h.pos);
        if (un::Finite(d) && un::Len(d) > 0.02f * scale) {
            Vec3 local = un::Norm(un::Rotate(un::Inverse(h.rot), d));
            a.local = a.have ? un::Norm(un::Lerp(a.local, local, 0.2f)) : local;
            a.have = true;
        }
    }
    h.aim = un::Norm(un::Rotate(h.rot, a.local));
    if (un::Len(h.aim) < 0.5f) h.aim = un::Forward(h.tr);
}

Object* ClickName() {
    Object* s = clickName.get();
    if (!s) {
        s = un::Str("Primary2DAxisClick");
        clickName.set(s);
    }
    return s;
}

void ReadInputs(World& w) {
    Object* p = w.poller;
    if (!p) {
        w.lTrigger = w.rTrigger = w.lGrip = w.rGrip = 0.0f;
        w.lPrimary = w.lSecondary = w.rPrimary = w.rSecondary = w.lStick = false;
        return;
    }
    auto clamp01 = [](float v) { return Finite(v) ? std::clamp(v, 0.0f, 1.0f) : 0.0f; };
    w.lTrigger = clamp01(leftIndex.Get<float>(p));
    w.rTrigger = clamp01(rightIndex.Get<float>(p));
    w.lGrip = clamp01(leftGrip.Get<float>(p));
    w.rGrip = clamp01(rightGrip.Get<float>(p));
    w.lPrimary = leftPrimary.Get<uint8_t>(p) != 0;
    w.lSecondary = leftSecondary.Get<uint8_t>(p) != 0;
    w.rPrimary = rightPrimary.Get<uint8_t>(p) != 0;
    w.rSecondary = rightSecondary.Get<uint8_t>(p) != 0;
    w.lStick = false;
    XrDevice d = leftDevice.Get<XrDevice>(p);
    if (!d.init || !featureBool.ok()) return;
    uint64_t id = d.id;
    uint8_t value = 0;
    Object* name = ClickName();
    if (!name) return;
    bool ok = false;
    Object* r = featureBool.Call(nullptr, {&id, name, &value}, &ok);
    w.lStick = ok && mono::Result<uint8_t>(r) != 0 && value != 0;
}

std::string ModeName(int type, bool tag) {
    switch (type) {
        case 0: return "Casual";
        case 1: return tag ? "Tag" : "Infection";
        case 2: return "Hunt";
        case 3: return "Paintbrawl";
        case 4: return "Ambush";
        case 5: return "Freeze tag";
        case 6: return "Ghost";
        case 7: return "Custom";
        case 8: return "Guardian";
        case 9: return "Prop hunt";
        case 10: return tag ? "Tag" : "Competitive infection";
        case 11: return "Super infection";
        case 12: return "Super casual";
        default: return "No gamemode";
    }
}

bool TagGame(int type) { return type == 1 || type == 4 || type == 5 || type == 10 || type == 11; }

bool Tagged(Object* owner) {
    if (!owner || !modeIsTagged.ok()) return false;
    return modeIsTagged.Bool(nullptr, {owner});
}

void ReadRoom(World& w) {
    Classes();
    Object* net = netInstance.Static();
    w.net = net;
    w.inRoom = net && netInRoom.ValV<uint8_t>(net) != 0;
    w.master = w.inRoom && netIsMaster.ValV<uint8_t>(net) != 0;
    w.playerCount = w.inRoom ? std::max(0, netPlayers.ValV<int>(net)) : 0;
    w.localPlayer = net ? netLocal.Call(net) : nullptr;
    Object* game = modeActive.Call(nullptr);
    w.game = un::Alive(game) ? game : nullptr;
    w.modeType = w.game ? managerType.ValV<int>(w.game, {}, -1) : -1;
    bool tag = w.game && tagManagerClass && un::IsA(w.game, tagManagerClass) && tagIsTag.Get<uint8_t>(w.game) != 0;
    w.mode = w.inRoom ? ModeName(w.modeType, tag) : "Not in a room";
    w.tagGame = w.inRoom && w.game && TagGame(w.modeType);
    w.meTagged = w.inRoom && w.game && w.localPlayer && Tagged(w.localPlayer);
}

std::string Clean(std::string s) {
    for (char& ch : s)
        if ((unsigned char)ch < 32) ch = ' ';
    if (s.size() > 40) s.resize(40);
    return s;
}

void Refresh(Cached& c, Object* rig, Object* container, Object* owner, const World& w) {
    c.owner = owner;
    c.fresh = true;
    std::string visible = mono::Str(rigVisibleName.Ref(rig));
    c.name = owner ? mono::Str(playerNick.CallV(owner)) : std::string();
    if (!visible.empty()) c.name = visible;
    c.name = Clean(c.name);
    c.userId = owner ? Clean(mono::Str(playerUser.CallV(owner))) : std::string();
    c.actor = owner ? playerActor.ValV<int>(owner, {}, -1) : -1;
    c.master = owner && playerMaster.ValV<uint8_t>(owner) != 0;
    c.tagged = w.inRoom && w.game && Tagged(owner);
    c.muted = container && containerMuted.Bool(container);
    Object* voice = container ? containerVoice.Ref(container) : nullptr;
    bool speaking = un::Alive(voice) && voiceSpeaking.Bool(voice);
    float loud = rigLoudness.Val<float>(rig, {}, 0.0f);
    float least = std::max(0.02f, rigLoudMin.Get<float>(rig, 0.02f));
    c.talking = speaking || (Finite(loud) && loud > least);
    float s = rigScale.Val<float>(rig, {}, 1.0f);
    c.scale = Finite(s) && s > 0.01f && s < 100.0f ? s : 1.0f;
    c.color = rigColor.Get<un::Color>(rig);
}

void ReadRigs(World& w, bool full) {
    w.rigs.clear();
    if (full)
        for (auto& [k, c] : cache) c.fresh = false;
    Object* list = activeContainers.Static();
    for (Object* rc : un::ListItems(list)) {
        Object* rig = rc ? containerRig.Ref(rc) : nullptr;
        if (!un::Alive(rig)) continue;
        Rig r;
        r.rig = rig;
        r.container = rc;
        r.owner = rigCreator.Ref(rig);
        r.local = rig == w.rig;
        if (!r.local && !r.owner) continue;
        r.body = un::Position(rig);
        Object* map = rigHead.Ref(rig);
        Object* target = map ? mapTarget.Ref(map) : nullptr;
        if (un::Alive(target)) {
            r.head = un::Position(target);
            r.headRot = un::Rotation(target);
        } else {
            r.head = r.body;
            r.headRot = un::Rotation(rig);
        }
        if (!un::Finite(r.head) || !un::Finite(r.body)) continue;
        r.dist = w.headValid ? un::Dist(w.headPos, r.head) : 0.0f;
        Cached& c = cache[rig];
        if (full || c.owner != r.owner || c.actor < 0) Refresh(c, rig, rc, r.owner, w);
        c.fresh = true;
        r.name = c.name;
        r.userId = c.userId;
        r.actor = c.actor;
        r.tagged = c.tagged;
        r.muted = c.muted;
        r.talking = c.talking;
        r.master = c.master;
        r.scale = c.scale;
        r.color = c.color;
        w.rigs.push_back(std::move(r));
        if (w.rigs.size() >= 20) break;
    }
    if (full)
        for (auto it = cache.begin(); it != cache.end();) it = it->second.fresh ? std::next(it) : cache.erase(it);
}

}

bool Resolve(std::string& err) {
    if (!taggerInstance.ok() || !playerInstance.ok() || !pollerInstance.ok() || !taggerLeft.ok() || !taggerRight.ok() ||
        !taggerCamera.ok()) {
        err = "the game's player was not found";
        return false;
    }
    return true;
}

void Read(World& w, bool full) {
    Object* tagger = taggerInstance.Call(nullptr);
    Object* player = playerInstance.Call(nullptr);
    if (!un::Alive(tagger) || !un::Alive(player)) {
        w = World{};
        cache.clear();
        return;
    }
    w.tagger = tagger;
    w.player = player;
    Object* rig = taggerOffline.Ref(tagger);
    w.rig = un::Alive(rig) ? rig : nullptr;
    w.poller = pollerInstance.Static();
    Object* cam = taggerCamera.Ref(tagger);
    w.camera = un::Alive(cam) ? cam : nullptr;
    w.head = taggerHead.Ref(tagger);
    w.body = taggerBody.Ref(tagger);
    w.headValid = w.camera != nullptr;
    if (w.headValid) {
        w.headPos = un::Position(w.camera);
        w.headRot = un::Rotation(w.camera);
        w.headValid = un::Finite(w.headPos);
    }
    float s = playerScale.Val<float>(player, {}, 1.0f);
    w.scale = Finite(s) && s > 0.01f && s < 100.0f ? s : 1.0f;
    ReadHand(w.left, taggerLeft.Ref(tagger));
    ReadHand(w.right, taggerRight.Ref(tagger));
    Object* tip = taggerRightTip.Ref(tagger);
    w.fingerValid = un::Alive(tip);
    if (w.fingerValid) {
        w.finger = un::Position(tip);
        w.fingerValid = un::Finite(w.finger);
    }
    ReadInputs(w);
    Aim(w.left, taggerLeftTip.Ref(tagger), w.lTrigger, w.scale, aimLeft);
    Aim(w.right, tip, w.rTrigger, w.scale, aimRight);
    Object* rb = playerBody.Call(player);
    w.rb = un::Alive(rb) ? rb : nullptr;
    w.velocity = w.rb ? bodyVelocity.Val<Vec3>(w.rb) : Vec3{};
    if (!un::Finite(w.velocity)) w.velocity = {};
    if (full || !w.ready) ReadRoom(w);
    ReadRigs(w, full);
    w.ready = w.headValid && w.left.valid && w.right.valid;
}

void Forget() {
    clickName.reset();
    cache.clear();
    aimLeft = {};
    aimRight = {};
}

void Vibrate(bool left, float amplitude, float duration) {
    Object* t = taggerInstance.Call(nullptr);
    if (!un::Alive(t)) return;
    uint8_t l = left ? 1 : 0;
    taggerVibrate.Call(t, {&l, &amplitude, &duration});
}

bool IsTagger(const World& w, const Rig& r) { return w.tagGame && r.tagged; }

}
