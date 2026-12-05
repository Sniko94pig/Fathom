#include "ingame/hud.h"
#include "ingame/log.h"
#include "vr/quad.h"
#include <cmath>
#include <mutex>

namespace hud {

namespace {

un::Fn camCull("UnityEngine.Camera", "get_cullingMask", 0);
un::Fn camSetCull("UnityEngine.Camera", "set_cullingMask", 1);
un::Fd taggerThird("GorillaTagger", "thirdPersonCamera");

int layer = -1;
un::Hold maskCamera;
bool addedBit = false;
un::Hold texture;
int texW = 0, texH = 0;
vrq::Quad toast;
un::Quat toastRot;
bool toastInit = false;
std::mutex statusLock;
std::string status = "Starting";
bool statusGood = false;

void UpdateStatus(const gt::World& w) {
    std::string s;
    bool good = false;
    if (!w.ready) s = "Loading";
    else if (!w.inRoom) s = "Not in a room";
    else {
        good = true;
        s = w.mode + " \xC2\xB7 " + std::to_string(w.playerCount) + (w.playerCount == 1 ? " player" : " players");
    }
    std::lock_guard<std::mutex> g(statusLock);
    status = s;
    statusGood = good;
}

}

mono::Object* Camera(const gt::World& w) {
    mono::Class* cc = un::Cls("UnityEngine.Camera");
    if (!w.camera || !cc) return nullptr;
    mono::Object* cam = un::GetComponent(w.camera, cc);
    return un::Alive(cam) ? cam : nullptr;
}

int DesktopMask(const gt::World& w) {
    mono::Class* cc = un::Cls("UnityEngine.Camera");
    mono::Object* go = w.tagger ? taggerThird.Ref(w.tagger) : nullptr;
    if (!cc || !un::Alive(go)) return 0;
    int mask = 0;
    for (mono::Object* cam : un::ComponentsInChildren(go, cc, true)) mask |= camCull.Val<int>(cam, {}, 0);
    return mask;
}

bool DesktopKnown(const gt::World& w) {
    mono::Object* go = w.tagger ? taggerThird.Ref(w.tagger) : nullptr;
    return un::Alive(go);
}

int Layer(const gt::World& w) {
    if (layer >= 0) return layer;
    mono::Object* cam = Camera(w);
    int mask = cam ? camCull.Val<int>(cam, {}, -1) : -1;
    int desktop = DesktopMask(w);
    const int picks[] = {19, 17, 5, 1, 0};
    for (int l : picks)
        if ((mask & (1 << l)) && !(desktop & (1 << l))) {
            layer = l;
            break;
        }
    for (int l : picks) {
        if (layer >= 0) break;
        if (mask & (1 << l)) layer = l;
    }
    if (layer < 0) {
        layer = 5;
        if (cam) {
            int m = mask | (1 << layer);
            camSetCull.Call(cam, {&m});
            maskCamera.set(cam);
            addedBit = true;
        }
    }
    LOG("menu drawn on layer %d%s", layer, (desktop & (1 << layer)) ? ", the desktop view shows it too" : "");
    return layer;
}

int CurrentLayer() { return layer; }

void SetTexture(mono::Object* tex, int w, int h) {
    texture.set(tex);
    texW = w;
    texH = h;
    if (toast.Alive()) toast.SetTexture(tex);
}

mono::Object* Texture() { return texture.get(); }

bool Alive() { return texture.get() != nullptr; }

void Follow(un::Quat& rot, bool& init, const gt::World& w, float dt, float speed) {
    if (!init) {
        rot = w.headRot;
        init = true;
        return;
    }
    float k = 1.0f - std::exp(-speed * std::max(dt, 0.0f));
    rot = un::Slerp(rot, w.headRot, k);
}

void Toasts(const gt::World& w, float dt) {
    UpdateStatus(w);
    if (!w.headValid || !texture.get() || layer < 0) {
        toast.Show(false);
        return;
    }
    if (!toast.Alive()) {
        if (!toast.Create("Fathom Notes", layer, texture.get(), true, 40)) return;
        toast.SetUvPixels((float)kToast.x0, (float)kToast.y0, (float)kToast.x1, (float)kToast.y1, (float)kTex, (float)kTex);
        toastInit = false;
    }
    float s = w.scale;
    float width = 0.42f * s;
    toast.SetSize(width, width * kToast.h() / (float)kToast.w());
    Follow(toastRot, toastInit, w, dt, 3.5f);
    un::Vec3 offset = un::Mul(un::Vec3{0.10f, -0.20f, 0.95f}, s);
    un::Vec3 pos = un::Add(w.headPos, un::Rotate(toastRot, offset));
    un::Quat face = un::LookRotation(un::Sub(pos, w.headPos), un::Rotate(toastRot, {0, 1, 0}));
    toast.SetPose(pos, face);
    toast.Show(true);
}

void Destroy() {
    toast.Destroy();
    toastInit = false;
    if (addedBit) {
        mono::Object* cam = maskCamera.get();
        if (un::Alive(cam) && layer >= 0) {
            int m = camCull.Val<int>(cam, {}, 0) & ~(1 << layer);
            camSetCull.Call(cam, {&m});
        }
    }
    addedBit = false;
    maskCamera.reset();
    texture.reset();
    layer = -1;
}

std::string Status(bool& good) {
    std::lock_guard<std::mutex> g(statusLock);
    good = statusGood;
    return status;
}

void RoomChanged() {}

}
