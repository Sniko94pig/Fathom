#include "ingame/groups.h"
#include "ingame/gt.h"
#include "ingame/hud.h"
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace gtvis {

namespace {

using gt::Ctx;
using gt::World;
using un::Color;

const char* const kIds[] = {"rainbow_sky", "translucent", "no_render"};
const char* const kSkyTex[] = {"_GlobalDayNightSkyTex1", "_GlobalDayNightSkyTex2", "_GlobalDayNightSky2Tex1",
                               "_GlobalDayNightSky2Tex2", "_GlobalDayNightSky3Tex1", "_GlobalDayNightSky3Tex2"};
const int kSkyW = 32;
const int kSkyH = 16;

un::Fn getGlobalTex("UnityEngine.Shader", "GetGlobalTexture", {"System.String"});
un::Fn setGlobalTex("UnityEngine.Shader", "SetGlobalTexture", {"System.String", "UnityEngine.Texture"});
un::Fn texCtor("UnityEngine.Texture2D", ".ctor", {"System.Int32", "System.Int32"});
un::Fn texPixels("UnityEngine.Texture2D", "SetPixels32", {"UnityEngine.Color32[]"});
un::Fn texApply("UnityEngine.Texture2D", "Apply", 0);
un::Fn getShared("UnityEngine.Renderer", "get_sharedMaterials", 0);
un::Fn setShared("UnityEngine.Renderer", "set_sharedMaterials", 1);
un::Fn matSet("UnityEngine.Material", "SetColor", {"System.String", "UnityEngine.Color"});
un::Fn matFloat("UnityEngine.Material", "SetFloat", {"System.String", "System.Single"});
un::Fn matQueue("UnityEngine.Material", "set_renderQueue", 1);
un::Fn matCtor("UnityEngine.Material", ".ctor", {"UnityEngine.Material"});
un::Fn graphicDefault("UnityEngine.UI.Graphic", "get_defaultGraphicMaterial", 0);
un::Fn arraySet("System.Array", "SetValue", {"System.Object", "System.Int32"});
un::Fn setFlags("UnityEngine.Object", "set_hideFlags", 1);
un::Fd rigMainSkin("VRRig", "mainSkin");
un::Fd rigFace("VRRig", "faceSkin");
un::Fd rigBody("VRRig", "bodyRenderer");
un::Fn activeBody("GorillaBodyRenderer", "get_ActiveBody", 0);
un::Fn camCull("UnityEngine.Camera", "get_cullingMask", 0);
un::Fn camSetCull("UnityEngine.Camera", "set_cullingMask", 1);
un::Fn camFlags("UnityEngine.Camera", "get_clearFlags", 0);
un::Fn camSetFlags("UnityEngine.Camera", "set_clearFlags", 1);
un::Fn camBg("UnityEngine.Camera", "get_backgroundColor", 0);
un::Fn camSetBg("UnityEngine.Camera", "set_backgroundColor", 1);

struct SkySlot {
    un::Hold name, was;
    bool saved = false;
};

struct Sky {
    SkySlot slots[6];
    un::Hold tex, pixels;
    float hue = 0.0f;
    float paintIn = 0.0f;
    bool active = false;
} sky;

struct Ghost {
    un::Hold renderer;
    std::vector<un::Hold> slots;
};

struct Translucent {
    std::vector<Ghost> parts;
    un::Hold mat;
    float checkIn = 0.0f;
    bool active = false;
} ghost;

struct NoRender {
    un::Hold cam;
    bool active = false;
    int mask = 0;
    int flags = 1;
    Color bg;
} dark;

mono::Object* SkyTexture() {
    mono::Object* t = sky.tex.get();
    if (un::Alive(t) && sky.pixels.get()) return t;
    sky.tex.reset();
    sky.pixels.reset();
    mono::Class* tc = un::Cls("UnityEngine.Texture2D");
    mono::Class* pc = un::Cls("UnityEngine.Color32");
    if (!tc || !pc) return nullptr;
    t = mono::New(tc);
    bool ok = false;
    int w = kSkyW, h = kSkyH;
    if (t) texCtor.Call(t, {&w, &h}, &ok);
    if (!ok || !un::Alive(t)) return nullptr;
    int flags = 52;
    setFlags.Call(t, {&flags});
    mono::Object* arr = mono::NewArray(pc, (size_t)(kSkyW * kSkyH));
    if (!arr || !mono::Data(arr, 4)) {
        un::Destroy(t);
        return nullptr;
    }
    sky.tex.set(t);
    sky.pixels.set(arr);
    sky.paintIn = 0.0f;
    return t;
}

void SkyPaint(mono::Object* tex) {
    mono::Object* arr = sky.pixels.get();
    uint8_t* px = arr ? (uint8_t*)mono::Data(arr, 4) : nullptr;
    if (!px) return;
    for (int y = 0; y < kSkyH; ++y)
        for (int x = 0; x < kSkyW; ++x) {
            float h = std::fmod(sky.hue + (float)x / kSkyW + 0.35f * (float)y / kSkyH, 1.0f);
            Color c = un::Hsv(h, 0.62f, 1.0f);
            uint8_t* p = px + (size_t)(y * kSkyW + x) * 4;
            p[0] = (uint8_t)std::lround(std::clamp(c.r, 0.0f, 1.0f) * 255.0f);
            p[1] = (uint8_t)std::lround(std::clamp(c.g, 0.0f, 1.0f) * 255.0f);
            p[2] = (uint8_t)std::lround(std::clamp(c.b, 0.0f, 1.0f) * 255.0f);
            p[3] = 255;
        }
    bool ok = false;
    texPixels.Call(tex, {arr}, &ok);
    if (ok) texApply.Call(tex);
}

mono::Object* SkyName(int i) {
    SkySlot& s = sky.slots[i];
    mono::Object* n = s.name.get();
    if (!n) {
        n = un::Str(kSkyTex[i]);
        if (n) s.name.set(n);
    }
    return n;
}

void SkyOff() {
    mono::Object* tex = sky.tex.get();
    for (int i = 0; i < 6; ++i) {
        SkySlot& s = sky.slots[i];
        if (!s.saved) continue;
        mono::Object* name = SkyName(i);
        if (name) {
            mono::Object* cur = getGlobalTex.Call(nullptr, {name});
            mono::Object* was = s.was.get();
            if (!un::Alive(was)) was = nullptr;
            if (cur == tex || !un::Alive(cur)) setGlobalTex.Call(nullptr, {name, was});
        }
        s.was.reset();
        s.saved = false;
    }
    sky.active = false;
}

void SkyTick(const Ctx& c, const World& w, bool on) {
    if (!on || !w.ready) {
        if (sky.active) SkyOff();
        return;
    }
    mono::Object* tex = SkyTexture();
    if (!tex) return;
    sky.active = true;
    sky.hue = std::fmod(sky.hue + c.dt / 20.0f, 1.0f);
    sky.paintIn -= c.dt;
    if (sky.paintIn <= 0.0f) {
        sky.paintIn = 0.1f;
        SkyPaint(tex);
    }
    for (int i = 0; i < 6; ++i) {
        mono::Object* name = SkyName(i);
        if (!name) continue;
        bool ok = false;
        mono::Object* cur = getGlobalTex.Call(nullptr, {name}, &ok);
        if (!ok || cur == tex) continue;
        SkySlot& s = sky.slots[i];
        if (un::Alive(cur)) s.was.set(cur);
        else s.was.reset();
        s.saved = true;
        setGlobalTex.Call(nullptr, {name, tex});
    }
}

void SkyDrop() {
    if (sky.active) SkyOff();
    un::Destroy(sky.tex.get());
    sky.tex.reset();
    sky.pixels.reset();
    for (SkySlot& s : sky.slots) s.name.reset();
}

mono::Object* GhostMaterial(const World& w) {
    mono::Object* m = ghost.mat.get();
    if (!un::Alive(m)) {
        ghost.mat.reset();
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
        ghost.mat.set(m);
    }
    Color pc{0.55f, 0.42f, 0.32f, 1.0f};
    for (const gt::Rig& r : w.rigs)
        if (r.local) pc = r.color;
    Color col{std::clamp(pc.r * 0.7f + 0.3f, 0.0f, 1.0f), std::clamp(pc.g * 0.7f + 0.3f, 0.0f, 1.0f), std::clamp(pc.b * 0.7f + 0.3f, 0.0f, 1.0f), 0.33f};
    matSet.Call(m, {un::Str("_Color"), &col});
    return m;
}

mono::Object* MaterialArray(const std::vector<mono::Object*>& items) {
    mono::Class* mc = un::Cls("UnityEngine.Material");
    mono::Object* arr = mc ? mono::NewArray(mc, items.size()) : nullptr;
    if (!arr) return nullptr;
    for (size_t i = 0; i < items.size(); ++i) {
        int idx = (int)i;
        bool ok = false;
        arraySet.Call(arr, {items[i], &idx}, &ok);
        if (!ok) return nullptr;
    }
    return arr;
}

mono::Object* Filled(mono::Object* m, size_t n) { return MaterialArray(std::vector<mono::Object*>(n, m)); }

bool AllOurs(mono::Object* arr, mono::Object* m) {
    std::vector<mono::Object*> items = un::ArrayItems(arr);
    if (items.empty()) return false;
    for (mono::Object* o : items)
        if (o != m) return false;
    return true;
}

void GhostRestore() {
    mono::Object* m = ghost.mat.get();
    for (Ghost& g : ghost.parts) {
        mono::Object* r = g.renderer.get();
        if (!un::Alive(r) || !m) continue;
        std::vector<mono::Object*> items = un::ArrayItems(getShared.Call(r));
        bool changed = false;
        for (size_t i = 0; i < items.size(); ++i) {
            if (items[i] != m) continue;
            items[i] = i < g.slots.size() ? g.slots[i].get() : nullptr;
            changed = true;
        }
        if (!changed) continue;
        mono::Object* arr = MaterialArray(items);
        if (arr) setShared.Call(r, {arr});
    }
    ghost.parts.clear();
    un::Destroy(m);
    ghost.mat.reset();
    ghost.active = false;
}

std::vector<mono::Object*> GhostTargets(const World& w) {
    std::vector<mono::Object*> out;
    if (!w.rig) return out;
    auto add = [&](mono::Object* r) {
        if (un::Alive(r) && std::find(out.begin(), out.end(), r) == out.end()) out.push_back(r);
    };
    add(rigMainSkin.Ref(w.rig));
    add(rigFace.Ref(w.rig));
    mono::Object* body = rigBody.Ref(w.rig);
    if (un::Alive(body)) add(activeBody.Call(body));
    return out;
}

void GhostTick(const Ctx& c, const World& w, bool on) {
    if (!on || !w.ready || !w.rig) {
        if (ghost.active) GhostRestore();
        return;
    }
    ghost.checkIn -= c.dt;
    if (ghost.active && ghost.checkIn > 0.0f) return;
    ghost.checkIn = 0.5f;
    mono::Object* m = GhostMaterial(w);
    if (!m) return;
    ghost.active = true;
    std::vector<mono::Object*> targets = GhostTargets(w);
    for (mono::Object* r : targets) {
        mono::Object* cur = getShared.Call(r);
        if (!cur || AllOurs(cur, m)) continue;
        std::vector<mono::Object*> items = un::ArrayItems(cur);
        if (items.empty()) continue;
        mono::Object* arr = Filled(m, items.size());
        if (!arr) continue;
        Ghost* g = nullptr;
        for (Ghost& p : ghost.parts)
            if (p.renderer.get() == r) g = &p;
        if (!g) {
            ghost.parts.emplace_back();
            g = &ghost.parts.back();
            g->renderer.set(r);
        }
        if (g->slots.size() != items.size()) {
            g->slots.clear();
            g->slots.resize(items.size());
        }
        for (size_t i = 0; i < items.size(); ++i)
            if (items[i] != m) g->slots[i].set(items[i]);
        setShared.Call(r, {arr});
    }
}

void DarkRestore() {
    mono::Object* cam = dark.cam.get();
    if (dark.active && un::Alive(cam)) {
        camSetCull.Call(cam, {&dark.mask});
        camSetFlags.Call(cam, {&dark.flags});
        camSetBg.Call(cam, {&dark.bg});
    }
    dark.cam.reset();
    dark.active = false;
}

void DarkTick(const World& w, bool on) {
    mono::Object* cam = on && w.ready ? hud::Camera(w) : nullptr;
    if (!cam) {
        if (dark.active) DarkRestore();
        return;
    }
    int layer = hud::CurrentLayer();
    if (layer < 0) {
        if (dark.active) DarkRestore();
        return;
    }
    if (dark.active && dark.cam.get() != cam) DarkRestore();
    int want = 1 << layer;
    if (!dark.active) {
        dark.mask = camCull.Val<int>(cam, {}, -1);
        dark.flags = camFlags.Val<int>(cam, {}, 1);
        dark.bg = camBg.Val<Color>(cam);
        dark.cam.set(cam);
        dark.active = true;
    }
    if (camCull.Val<int>(cam, {}, want) != want) camSetCull.Call(cam, {&want});
    int solid = 2;
    if (camFlags.Val<int>(cam, {}, solid) != solid) camSetFlags.Call(cam, {&solid});
    Color black{0, 0, 0, 1};
    camSetBg.Call(cam, {&black});
}

}

bool Resolve() { return true; }

bool Supported(const std::string& id) {
    if (id == "rainbow_sky") return getGlobalTex.ok() && setGlobalTex.ok() && texCtor.ok() && texPixels.ok() && texApply.ok();
    if (id == "translucent") return getShared.ok() && setShared.ok() && graphicDefault.ok() && arraySet.ok() && rigMainSkin.ok();
    if (id == "no_render") return camSetCull.ok() && camSetFlags.ok();
    return false;
}

void Tick(const Ctx& c) {
    if (!c.w) return;
    const World& w = *c.w;
    bool live = !c.stopping;
    SkyTick(c, w, live && c.on("rainbow_sky"));
    GhostTick(c, w, live && c.on("translucent"));
    DarkTick(w, live && c.on("no_render"));
}

void Release(const Ctx&) {
    SkyDrop();
    if (ghost.active || ghost.mat.held()) GhostRestore();
    DarkRestore();
}

void Action(const std::string&, const std::vector<std::string>&, const Ctx&) {}

std::string Result(const std::string&, const std::vector<std::string>&) { return {}; }

}
