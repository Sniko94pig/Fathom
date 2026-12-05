#include "ingame/groups.h"
#include "ingame/gt.h"
#include "ingame/hud.h"
#include <algorithm>
#include <cmath>
#include <unordered_map>

namespace gtvis {

namespace {

using gt::Ctx;
using gt::World;
using un::Color;

const char* const kIds[] = {"rainbow_sky", "translucent", "no_render"};
const char* const kSkyProps[] = {"_Tint", "_Color", "_BaseColor", "_Sky1_Col", "_Sky2_Col", "_HorizonColor", "_CloudsColor", "_SkyColor"};

un::Fd skyFront("SkyboxController", "skyFront");
un::Fd skyBack("SkyboxController", "skyBack");
un::Fn sharedMaterial("UnityEngine.Renderer", "get_sharedMaterial", 0);
un::Fn getShared("UnityEngine.Renderer", "get_sharedMaterials", 0);
un::Fn setShared("UnityEngine.Renderer", "set_sharedMaterials", 1);
un::Fn blockCtor("UnityEngine.MaterialPropertyBlock", ".ctor", 0);
un::Fn blockClear("UnityEngine.MaterialPropertyBlock", "Clear", 0);
un::Fn blockColor("UnityEngine.MaterialPropertyBlock", "SetColor", {"System.String", "UnityEngine.Color"});
un::Fn rendererBlock("UnityEngine.Renderer", "SetPropertyBlock", {"UnityEngine.MaterialPropertyBlock"});
un::Fn skybox("UnityEngine.RenderSettings", "get_skybox", 0);
un::Fn matHas("UnityEngine.Material", "HasProperty", {"System.String"});
un::Fn matGet("UnityEngine.Material", "GetColor", {"System.String"});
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

struct PropColor {
    un::Hold name;
    Color color;
};

struct Sky {
    std::vector<un::Hold> renderers;
    std::vector<un::Hold> touched;
    std::unordered_map<mono::Object*, std::vector<PropColor>> props;
    un::Hold block;
    un::Hold box;
    un::Hold tintName;
    Color boxWas;
    bool boxTouched = false;
    float hue = 0.0f;
    float scanIn = 0.0f;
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

std::vector<PropColor> PropsOf(mono::Object* mat) {
    std::vector<PropColor> out;
    if (!un::Alive(mat)) return out;
    for (const char* p : kSkyProps) {
        mono::Object* name = un::Str(p);
        if (!name || !matHas.Bool(mat, {name})) continue;
        PropColor pc;
        pc.name.set(name);
        pc.color = matGet.Val<Color>(mat, {name});
        out.push_back(std::move(pc));
    }
    return out;
}

mono::Object* TintName() {
    mono::Object* n = sky.tintName.get();
    if (!n) {
        n = un::Str("_Tint");
        sky.tintName.set(n);
    }
    return n;
}

bool Holds(const std::vector<un::Hold>& list, mono::Object* o) {
    for (const un::Hold& h : list)
        if (h.get() == o) return true;
    return false;
}

Color Blend(const Color& orig, const Color& rb) {
    float lum = std::max(0.25f, (orig.r + orig.g + orig.b) / 3.0f);
    return {orig.r * 0.3f + rb.r * lum * 0.9f, orig.g * 0.3f + rb.g * lum * 0.9f, orig.b * 0.3f + rb.b * lum * 0.9f, orig.a};
}

mono::Object* Block(un::Hold& h) {
    mono::Object* b = h.get();
    if (b) return b;
    mono::Class* bc = un::Cls("UnityEngine.MaterialPropertyBlock");
    b = bc ? mono::New(bc) : nullptr;
    bool ok = false;
    if (b) blockCtor.Call(b, {}, &ok);
    if (!ok) return nullptr;
    h.set(b);
    return b;
}

void SkyScan() {
    sky.renderers.clear();
    mono::Class* sc = un::Cls("SkyboxController");
    if (!sc) return;
    for (mono::Object* ctl : un::FindAll(sc)) {
        for (un::Fd* f : {&skyFront, &skyBack}) {
            mono::Object* r = f->Ref(ctl);
            if (!un::Alive(r)) continue;
            un::Hold h;
            h.set(r);
            sky.renderers.push_back(std::move(h));
        }
    }
}

void SkyOff() {
    mono::Object* b = sky.block.get();
    if (b) {
        blockClear.Call(b);
        for (un::Hold& h : sky.touched)
            if (un::Alive(h.get())) rendererBlock.Call(h.get(), {b});
    }
    mono::Object* box = sky.box.get();
    if (sky.boxTouched && un::Alive(box)) matSet.Call(box, {TintName(), &sky.boxWas});
    sky.renderers.clear();
    sky.touched.clear();
    sky.props.clear();
    sky.box.reset();
    sky.boxTouched = false;
    sky.active = false;
    sky.scanIn = 0.0f;
}

void SkyTick(const Ctx& c, const World& w, bool on) {
    if (!on || !w.ready) {
        if (sky.active) SkyOff();
        return;
    }
    sky.active = true;
    sky.scanIn -= c.dt;
    if (sky.scanIn <= 0.0f) {
        sky.scanIn = 4.0f;
        SkyScan();
        if (sky.props.size() > 64) sky.props.clear();
    }
    sky.hue = std::fmod(sky.hue + c.dt / 24.0f, 1.0f);
    Color rb = un::Hsv(sky.hue, 0.6f, 1.0f);
    mono::Object* b = Block(sky.block);
    if (b) {
        for (un::Hold& h : sky.renderers) {
            mono::Object* r = h.get();
            if (!un::Alive(r)) continue;
            mono::Object* mat = sharedMaterial.Call(r);
            if (!un::Alive(mat)) continue;
            auto it = sky.props.find(mat);
            if (it == sky.props.end()) it = sky.props.emplace(mat, PropsOf(mat)).first;
            blockClear.Call(b);
            for (const PropColor& p : it->second) {
                Color col = Blend(p.color, rb);
                blockColor.Call(b, {p.name.get(), &col});
            }
            rendererBlock.Call(r, {b});
            if (!Holds(sky.touched, r) && sky.touched.size() < 64) {
                un::Hold h;
                h.set(r);
                sky.touched.push_back(std::move(h));
            }
        }
    }
    mono::Object* box = skybox.Call(nullptr);
    if (un::Alive(box) && box != sky.box.get()) {
        mono::Object* old = sky.box.get();
        if (sky.boxTouched && un::Alive(old)) matSet.Call(old, {TintName(), &sky.boxWas});
        sky.box.set(box);
        sky.boxTouched = matHas.Bool(box, {TintName()});
        if (sky.boxTouched) sky.boxWas = matGet.Val<Color>(box, {TintName()});
    }
    if (sky.boxTouched && un::Alive(sky.box.get())) {
        float lum = std::max(0.3f, (sky.boxWas.r + sky.boxWas.g + sky.boxWas.b) / 3.0f);
        Color col{rb.r * lum, rb.g * lum, rb.b * lum, sky.boxWas.a};
        matSet.Call(sky.box.get(), {TintName(), &col});
    }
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
    if (id == "rainbow_sky") return blockCtor.ok() && rendererBlock.ok() && matHas.ok();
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
    if (sky.active) SkyOff();
    if (ghost.active || ghost.mat.held()) GhostRestore();
    DarkRestore();
    sky.block.reset();
    sky.tintName.reset();
}

void Action(const std::string&, const std::vector<std::string>&, const Ctx&) {}

std::string Result(const std::string&, const std::vector<std::string>&) { return {}; }

}
