#include "vr/quad.h"
#include "ingame/log.h"
#include <algorithm>
#include <cmath>

namespace vrq {

namespace {

using un::Fn;

Fn canvasMode("UnityEngine.Canvas", "set_renderMode", 1);
Fn canvasOrder("UnityEngine.Canvas", "set_sortingOrder", 1);
Fn rectSize("UnityEngine.RectTransform", "set_sizeDelta", 1);
Fn rawTexture("UnityEngine.UI.RawImage", "set_texture", 1);
Fn rawUv("UnityEngine.UI.RawImage", "set_uvRect", 1);
Fn graphicColor("UnityEngine.UI.Graphic", "set_color", 1);
Fn graphicMaterial("UnityEngine.UI.Graphic", "set_material", 1);
Fn graphicRaycast("UnityEngine.UI.Graphic", "set_raycastTarget", 1);
Fn graphicDefault("UnityEngine.UI.Graphic", "get_defaultGraphicMaterial", 0);
Fn matCtor("UnityEngine.Material", ".ctor", {"UnityEngine.Material"});
Fn matFloat("UnityEngine.Material", "SetFloat", {"System.String", "System.Single"});
Fn matQueue("UnityEngine.Material", "set_renderQueue", 1);
Fn texExternal("UnityEngine.Texture2D", "CreateExternalTexture", 6);
Fn texFilter("UnityEngine.Texture", "set_filterMode", 1);
Fn texAniso("UnityEngine.Texture", "set_anisoLevel", 1);
Fn texWrap("UnityEngine.Texture", "set_wrapMode", 1);
Fn setFlags("UnityEngine.Object", "set_hideFlags", 1);

const int kDontSave = 52;

un::Hold onTop;

void Keep(Object* o) {
    int f = kDontSave;
    if (o) setFlags.Call(o, {&f});
}

bool Same(float a, float b) { return std::fabs(a - b) < 1e-5f; }

}

bool Resolve() {
    return un::Cls("UnityEngine.Canvas") && un::Cls("UnityEngine.RectTransform") && un::Cls("UnityEngine.UI.RawImage") &&
           canvasMode.ok() && rectSize.ok() && rawTexture.ok() && rawUv.ok() && graphicColor.ok() && texExternal.ok();
}

Object* ExternalTexture(int w, int h, void* srv) {
    if (!srv || w <= 0 || h <= 0) return nullptr;
    int format = 4;
    bool mips = true, lin = false;
    void* ptr = srv;
    Object* t = texExternal.Call(nullptr, {&w, &h, &format, &mips, &lin, &ptr});
    if (!un::Alive(t)) return nullptr;
    Keep(t);
    int filter = 2, aniso = 8, wrap = 1;
    texFilter.Call(t, {&filter});
    texAniso.Call(t, {&aniso});
    texWrap.Call(t, {&wrap});
    return t;
}

Object* OnTopMaterial() {
    Object* m = onTop.get();
    if (un::Alive(m)) return m;
    onTop.reset();
    Object* base = graphicDefault.Call(nullptr);
    mono::Class* mc = un::Cls("UnityEngine.Material");
    if (!un::Alive(base) || !mc || !matCtor.ok()) return nullptr;
    m = mono::New(mc);
    bool good = false;
    if (m) matCtor.Call(m, {base}, &good);
    if (!good || !un::Alive(m)) return nullptr;
    Keep(m);
    float always = 8.0f;
    matFloat.Call(m, {un::Str("unity_GUIZTestMode"), &always});
    int queue = 4000;
    matQueue.Call(m, {&queue});
    onTop.set(m);
    return m;
}

void DropShared() {
    un::Destroy(onTop.get());
    onTop.reset();
}

bool Quad::Create(const char* name, int layer, Object* texture, bool top, int order) {
    Destroy();
    Object* g = un::NewGameObject(name);
    if (!g) return false;
    go.set(g);
    Keep(g);
    un::SetLayer(g, layer);
    Object* cv = un::AddComponent(g, un::Cls("UnityEngine.Canvas"));
    Object* rt = un::GetComponent(g, un::Cls("UnityEngine.RectTransform"));
    Object* img = cv ? un::AddComponent(g, un::Cls("UnityEngine.UI.RawImage")) : nullptr;
    if (!cv || !rt || !img) {
        LOG("could not build a world panel (%s)", name);
        Destroy();
        return false;
    }
    canvas.set(cv);
    rect.set(rt);
    image.set(img);
    int mode = 2;
    canvasMode.Call(cv, {&mode});
    canvasOrder.Call(cv, {&order});
    bool no = false;
    graphicRaycast.CallV(img, {&no});
    if (top) {
        Object* m = OnTopMaterial();
        if (m) graphicMaterial.CallV(img, {m});
    }
    SetTexture(texture);
    SetUv({0, 1, 1, -1});
    SetColor({1, 1, 1, 1});
    parentScale = 1.0f;
    un::SetLocalScale(g, {0.001f, 0.001f, 0.001f});
    SetSize(0.1f, 0.1f);
    return true;
}

bool Quad::Alive() const { return un::Alive(go.get()) && un::Alive(image.get()); }

void Quad::SetTexture(Object* texture) {
    Object* img = image.get();
    if (img) rawTexture.Call(img, {texture});
}

void Quad::SetUv(Rect r) {
    if (Same(r.x, uv.x) && Same(r.y, uv.y) && Same(r.w, uv.w) && Same(r.h, uv.h)) return;
    Object* img = image.get();
    if (!img) return;
    uv = r;
    rawUv.Call(img, {&r});
}

void Quad::SetUvPixels(float x0, float y0, float x1, float y1, float texW, float texH) {
    if (texW <= 0 || texH <= 0) return;
    SetUv({x0 / texW, y1 / texH, (x1 - x0) / texW, (y0 - y1) / texH});
}

void Quad::SetColor(Color c) {
    if (Same(c.r, color.r) && Same(c.g, color.g) && Same(c.b, color.b) && Same(c.a, color.a)) return;
    Object* img = image.get();
    if (!img) return;
    color = c;
    graphicColor.CallV(img, {&c});
}

void Quad::SetSize(float wMeters, float hMeters) {
    if (Same(wMeters, w) && Same(hMeters, h)) return;
    Object* rt = rect.get();
    if (!rt) return;
    w = wMeters;
    h = hMeters;
    un::Vec2 s{wMeters * 1000.0f, hMeters * 1000.0f};
    rectSize.Call(rt, {&s});
}

void Quad::SetPose(Vec3 p, Quat q) {
    Object* g = go.get();
    if (!g) return;
    un::SetPosition(g, p);
    un::SetRotation(g, q);
}

void Quad::SetParent(Object* parent) {
    Object* g = go.get();
    if (!g) return;
    un::SetParent(g, parent, false);
    parentScale = -1.0f;
    Rescale(parent);
}

void Quad::Rescale(Object* parent) {
    float s = 1.0f;
    if (parent) {
        Vec3 l = un::LossyScale(parent);
        s = l.x;
    }
    ScaleTo(s);
}

void Quad::ScaleTo(float parentLossy) {
    Object* g = go.get();
    if (!g) return;
    float s = std::fabs(parentLossy);
    if (!(s > 1e-4f) || !std::isfinite(s)) s = 1.0f;
    if (std::fabs(s - parentScale) <= 1e-4f * std::max(1.0f, s)) return;
    parentScale = s;
    float k = 0.001f / s;
    un::SetLocalScale(g, {k, k, k});
}

void Quad::SetLocalPose(Vec3 p, Quat q) {
    Object* g = go.get();
    if (!g) return;
    un::SetLocalPosition(g, un::Mul(p, 1.0f / parentScale));
    un::SetLocalRotation(g, q);
}

void Quad::Show(bool on) {
    if (on == shown) return;
    Object* g = go.get();
    if (!g) return;
    shown = on;
    un::SetActive(g, on);
}

void Quad::Destroy() {
    un::Destroy(go.get());
    go.reset();
    canvas.reset();
    image.reset();
    rect.reset();
    shown = true;
    w = h = -1;
    uv = {-9, -9, 0, 0};
    color = {-1, -1, -1, -1};
    parentScale = 1.0f;
}

}
