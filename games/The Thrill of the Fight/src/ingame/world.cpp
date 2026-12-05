#include "ingame/groups.h"
#include "ingame/totf.h"
#include <algorithm>
#include <cmath>
#include <vector>

namespace ttworld {

namespace {

using mono::Object;
using tt::Ctx;
using tt::World;
using un::Fd;
using un::Fn;
using un::Vec3;

struct Speed {
    bool active = false;
    bool waiting = false;
    float baseScale = 1.0f;
    float baseFixed = 0.0f;
};

struct Height {
    un::Hold pac;
    bool active = false;
    float base = 1.0f;
    float wrote = 1.0f;
};

struct Source {
    un::Hold src;
    bool was = false;
    bool known = false;
};

Fn timeScale("UnityEngine.Time", "get_timeScale", 0);
Fn setTimeScale("UnityEngine.Time", "set_timeScale", 1);
Fn fixedStep("UnityEngine.Time", "get_fixedDeltaTime", 0);
Fn setFixedStep("UnityEngine.Time", "set_fixedDeltaTime", 1);
Fd vrmInstance("VRManager", "<instance>k__BackingField");
Fd vrmIntegration("VRManager", "integration");
Fd ovrPaused("OculusVRIntegration", "paused");
Fd ovrTimeScale("OculusVRIntegration", "timeScale");
Fd steamRender("SteamVR_Render", "_instance");
Fd steamPauses("SteamVR_Render", "pauseGameWhenDashboardIsVisible");
Fd steamTimeScale("SteamVR_Render", "timeScale");
Fd pacInstance("TotF.PlayAreaController", "instance");
Fd pacScale("TotF.PlayAreaController", "playAreaScale");
Fn trLocalScale("UnityEngine.Transform", "get_localScale", 0);
Fd crowdInstance("TotF.CrowdController", "instance");
Fd crowdSources[] = {
    {"TotF.CrowdController", "wallaSource"},
    {"TotF.CrowdController", "watchSource"},
    {"TotF.CrowdController", "cheerSource"},
    {"TotF.CrowdController", "reactionSource"},
};
Fd groupSources[] = {
    {"TotF.CrowdGroupController", "oldSource"},
    {"TotF.CrowdGroupController", "newSource"},
};
Fn muted("UnityEngine.AudioSource", "get_mute", 0);
Fn setMuted("UnityEngine.AudioSource", "set_mute", 1);

bool speedOk = false, heightOk = false, muteOk = false;
Speed speed;
Height height;
un::Hold crowdOwner;
Source sources[4];
std::vector<Source> groups;
bool groupsOk = false;
int groupScan = 0;

Object* Integration() {
    static mono::Class* oculus = un::Cls("OculusVRIntegration");
    Object* vrm = vrmInstance.Static();
    if (!un::Alive(vrm) || !vrmIntegration.ok()) return nullptr;
    Object* i = vrmIntegration.Ref(vrm);
    return un::Alive(i) && oculus && un::IsA(i, oculus) ? i : nullptr;
}

bool Paused(Object* integ) { return integ && ovrPaused.ok() && ovrPaused.Get<uint8_t>(integ, 0) != 0; }

Object* SteamPause() {
    Object* r = steamRender.Static();
    if (!un::Alive(r) || !steamTimeScale.ok() || !steamPauses.ok()) return nullptr;
    return steamPauses.Get<uint8_t>(r, 0) != 0 ? r : nullptr;
}

bool SpeedBack() {
    if (!speed.active) return true;
    Object* integ = Integration();
    bool ovr = Paused(integ) && ovrTimeScale.ok();
    bool still = !(timeScale.Val<float>(nullptr, {}, 1.0f) > 1e-4f);
    Object* steam = !ovr && still ? SteamPause() : nullptr;
    if (!ovr && still && !steam) {
        if (!speed.waiting) LOG("the game is paused, game speed goes back to normal once it runs again");
        speed.waiting = true;
        return false;
    }
    speed.active = false;
    speed.waiting = false;
    if (ovr) {
        ovrTimeScale.Set<float>(integ, speed.baseScale);
    } else if (steam) {
        steamTimeScale.Set<float>(steam, speed.baseScale);
    } else {
        float s = speed.baseScale;
        setTimeScale.Call(nullptr, {&s});
    }
    if (speed.baseFixed > 0.0f) {
        float f = speed.baseFixed;
        setFixedStep.Call(nullptr, {&f});
    }
    LOG("game speed back to normal");
    return true;
}

void GameSpeed(const Ctx& c) {
    float want = std::clamp(c.value("game_speed", 1.0f), 0.1f, 2.0f);
    bool on = speedOk && !c.stopping && std::fabs(want - 1.0f) > 1e-3f;
    if (!on) {
        SpeedBack();
        return;
    }
    speed.waiting = false;
    if (Paused(Integration())) return;
    float curScale = timeScale.Val<float>(nullptr, {}, 1.0f);
    if (!(curScale > 1e-4f)) return;
    float curFixed = fixedStep.Val<float>(nullptr, {}, 0.0f);
    if (!speed.active) {
        if (!(curFixed > 0.0f)) return;
        speed.active = true;
        speed.baseScale = curScale;
        speed.baseFixed = curFixed;
        LOG("game speed changed");
    }
    float wantScale = speed.baseScale * want;
    float wantFixed = speed.baseFixed * std::min(want, 1.0f);
    if (curScale != wantScale) setTimeScale.Call(nullptr, {&wantScale});
    if (curFixed != wantFixed) setFixedStep.Call(nullptr, {&wantFixed});
}

void SetRigScale(Object* pac, float s) {
    Vec3 cur = trLocalScale.Val<Vec3>(un::TransformOf(pac), {}, Vec3{1, 1, 1});
    if (cur.x != s || cur.y != s || cur.z != s) un::SetLocalScale(pac, Vec3{s, s, s});
}

void HeightBack() {
    if (!height.active) return;
    Object* pac = height.pac.get();
    if (un::Alive(pac) && pacScale.Get<float>(pac) == height.wrote) {
        pacScale.Set<float>(pac, height.base);
        SetRigScale(pac, height.base);
    }
    height.pac.reset();
    height.active = false;
}

void PlayerHeight(const Ctx& c) {
    float h = std::clamp(c.value("height", 1.0f), 0.5f, 2.0f);
    Object* pac = pacInstance.Static();
    if (!un::Alive(pac)) pac = nullptr;
    bool on = heightOk && !c.stopping && std::fabs(h - 1.0f) > 1e-3f && pac;
    if (height.active && (!on || height.pac.get() != pac)) HeightBack();
    if (!on) return;
    float cur = pacScale.Get<float>(pac, 1.0f);
    if (!height.active) {
        if (!std::isfinite(cur) || cur <= 0.0f) return;
        height.pac.set(pac);
        height.base = cur;
        height.active = true;
    } else if (cur != height.wrote && std::isfinite(cur) && cur > 0.0f) {
        height.base = cur;
    }
    float want = height.base * h;
    if (cur != want) pacScale.Set<float>(pac, want);
    height.wrote = pacScale.Get<float>(pac, want);
    SetRigScale(pac, height.wrote);
}

void Unmute(Source& s) {
    Object* o = s.src.get();
    if (un::Alive(o) && s.known && !s.was && muted.Bool(o)) {
        bool off = false;
        setMuted.Call(o, {&off});
    }
    s.src.reset();
    s.known = false;
}

void Silence(Object* o) {
    if (un::Alive(o) && !muted.Bool(o)) {
        bool yes = true;
        setMuted.Call(o, {&yes});
    }
}

void MuteBack() {
    for (Source& s : sources) Unmute(s);
    crowdOwner.reset();
}

void GroupsBack() {
    for (Source& s : groups) Unmute(s);
    groups.clear();
    groupScan = 0;
}

void MuteGroups() {
    static mono::Class* groupClass = un::Cls("TotF.CrowdGroupController");
    if (groupClass && --groupScan <= 0) {
        groupScan = 90;
        groups.erase(std::remove_if(groups.begin(), groups.end(), [](const Source& s) { return !un::Alive(s.src.get()); }), groups.end());
        for (Object* g : un::FindAll(groupClass))
            for (Fd& f : groupSources) {
                Object* o = f.Ref(g);
                if (!un::Alive(o)) continue;
                bool seen = false;
                for (Source& s : groups) seen = seen || s.src.get() == o;
                if (seen || groups.size() >= 32) continue;
                Source s;
                s.src.set(o);
                s.was = muted.Bool(o);
                s.known = true;
                groups.push_back(std::move(s));
            }
    }
    for (Source& s : groups) Silence(s.src.get());
}

void MuteCrowd(const Ctx& c) {
    bool want = (muteOk || groupsOk) && !c.stopping && c.on("mute_crowd");
    if (!want) GroupsBack();
    if (want && groupsOk) MuteGroups();
    Object* crowd = crowdInstance.Static();
    if (!un::Alive(crowd)) crowd = nullptr;
    bool on = muteOk && want && crowd;
    if (crowdOwner.held() && (!on || crowdOwner.get() != crowd)) MuteBack();
    if (!on) return;
    if (!crowdOwner.held()) crowdOwner.set(crowd);
    for (int i = 0; i < 4; ++i) {
        Source& s = sources[i];
        if (!s.known) {
            Object* o = crowdSources[i].Ref(crowd);
            if (!un::Alive(o)) continue;
            s.src.set(o);
            s.was = muted.Bool(o);
            s.known = true;
        }
        Silence(s.src.get());
    }
}

}

bool Resolve() {
    speedOk = timeScale.ok() && setTimeScale.ok() && fixedStep.ok() && setFixedStep.ok();
    heightOk = pacInstance.ok() && pacScale.ok() && trLocalScale.ok();
    muteOk = crowdInstance.ok() && muted.ok() && setMuted.ok();
    for (Fd& f : crowdSources) muteOk = f.ok() && muteOk;
    groupsOk = muted.ok() && setMuted.ok();
    for (Fd& f : groupSources) groupsOk = f.ok() && groupsOk;
    return speedOk || heightOk || muteOk || groupsOk;
}

bool Supported(const std::string& id) {
    if (id == "game_speed") return speedOk;
    if (id == "height") return heightOk;
    if (id == "mute_crowd") return muteOk || groupsOk;
    return false;
}

void Tick(const Ctx& c) {
    GameSpeed(c);
    PlayerHeight(c);
    MuteCrowd(c);
}

void Release(const Ctx& c) {
    (void)c;
    SpeedBack();
    HeightBack();
    MuteBack();
    GroupsBack();
}

bool Settle() { return SpeedBack(); }

void Action(const std::string& id, const std::vector<std::string>& in, const Ctx& c) {
    (void)id;
    (void)in;
    (void)c;
}

std::string Result(const std::string& id, const std::vector<std::string>& in) {
    (void)id;
    (void)in;
    return {};
}

}
