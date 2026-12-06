#include "ingame/groups.h"
#include "ingame/gt.h"
#include "ingame/hud.h"
#include "ingame/hud_draw.h"
#include "ingame/log.h"
#include "ui/ui.h"
#include "vr/quad.h"
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <mutex>
#include <unordered_map>
#include <vector>

namespace gtesp {

namespace {

using gt::Ctx;
using gt::Rig;
using gt::World;
using un::Color;
using un::Quat;
using un::Vec3;

const char* const kIds[] = {"esp", "player_info", "gamemode", "sor", "xray", "reach_visual", "reach_opacity"};

const Color kRed{0.94f, 0.27f, 0.30f, 1.0f};
const Color kGreen{0.30f, 0.86f, 0.45f, 1.0f};
const Color kAccent{1.0f, 0.30f, 0.325f, 1.0f};
const Color kGlowRed{1.0f, 0.16f, 0.20f, 0.92f};
const Color kGlowGreen{0.18f, 1.0f, 0.38f, 0.92f};
const int kGlowSize = 128;
const float kRange = 250.0f;

struct Card {
    bool used = false;
    std::string name, user;
    bool tagged = false, muted = false, talking = false, master = false;
    Color color;
    float dist = 0.0f;
};

struct Pub {
    bool box = false;
    Card cards[hud::kCards];
    bool gm = false;
    bool tagGame = false;
    bool sor = false;
    int sorState = huddraw::SorNoRoom;
    float sorMeters = 0.0f;
    bool mode = false;
    std::string modeText;
    int players = 0;
    bool inRoom = false;
    bool meTagged = false;
    bool ring = false;
};

struct RigVis {
    vrq::Quad box, card, glow;
    int slot = -1;
    bool seen = false;
};

struct Xray {
    un::Hold source, go, smr, mesh, mat;
    Color tint{-1, -1, -1, -1};
    bool seen = false;
};

struct Box {
    Vec3 center, extents;
};

std::mutex pubLock;
Pub pub;
std::atomic<bool> colorsOn{false};
std::unordered_map<mono::Object*, RigVis> vis;
std::unordered_map<mono::Object*, Xray> xrays;
vrq::Quad sorQuad, modeQuad, rings[2];
un::Hold glowTex;
bool glowFailed = false;
Quat hudRot;
bool hudInit = false;
float xrayCheck = 0.0f;

un::Fn setFlags("UnityEngine.Object", "set_hideFlags", 1);
un::Fn texCtor("UnityEngine.Texture2D", ".ctor", {"System.Int32", "System.Int32", "UnityEngine.TextureFormat", "System.Boolean"});
un::Fn texLoad("UnityEngine.Texture2D", "LoadRawTextureData", {"System.IntPtr", "System.Int32"});
un::Fn texApply("UnityEngine.Texture2D", "Apply", {"System.Boolean", "System.Boolean"});
un::Fn texWrap("UnityEngine.Texture", "set_wrapMode", 1);
un::Fn texFilter("UnityEngine.Texture", "set_filterMode", 1);

un::Fd rigMainSkin("VRRig", "mainSkin");
un::Fd rigBody("VRRig", "bodyRenderer");
un::Fn activeBody("GorillaBodyRenderer", "get_ActiveBody", 0);
un::Fn rendEnabled("UnityEngine.Renderer", "get_enabled", 0);
un::Fn rendShadows("UnityEngine.Renderer", "set_shadowCastingMode", 1);
un::Fn rendReceive("UnityEngine.Renderer", "set_receiveShadows", 1);
un::Fn rendOcclusion("UnityEngine.Renderer", "set_allowOcclusionWhenDynamic", 1);
un::Fn getShared("UnityEngine.Renderer", "get_sharedMaterials", 0);
un::Fn setShared("UnityEngine.Renderer", "set_sharedMaterials", 1);
un::Fn smrMesh("UnityEngine.SkinnedMeshRenderer", "get_sharedMesh", 0);
un::Fn smrSetMesh("UnityEngine.SkinnedMeshRenderer", "set_sharedMesh", 1);
un::Fn smrBones("UnityEngine.SkinnedMeshRenderer", "get_bones", 0);
un::Fn smrSetBones("UnityEngine.SkinnedMeshRenderer", "set_bones", 1);
un::Fn smrRoot("UnityEngine.SkinnedMeshRenderer", "get_rootBone", 0);
un::Fn smrSetRoot("UnityEngine.SkinnedMeshRenderer", "set_rootBone", 1);
un::Fn smrBounds("UnityEngine.SkinnedMeshRenderer", "get_localBounds", 0);
un::Fn smrSetBounds("UnityEngine.SkinnedMeshRenderer", "set_localBounds", 1);
un::Fn meshSubs("UnityEngine.Mesh", "get_subMeshCount", 0);
un::Fn matCtor("UnityEngine.Material", ".ctor", {"UnityEngine.Material"});
un::Fn matColor("UnityEngine.Material", "SetColor", {"System.String", "UnityEngine.Color"});
un::Fn arraySet("System.Array", "SetValue", {"System.Object", "System.Int32"});

bool Same(const Color& a, const Color& b) {
    return std::fabs(a.r - b.r) < 0.004f && std::fabs(a.g - b.g) < 0.004f && std::fabs(a.b - b.b) < 0.004f && std::fabs(a.a - b.a) < 0.004f;
}

Color Bright(Color c, float a) {
    auto f = [](float v) { return std::clamp(v * 0.7f + 0.3f, 0.0f, 1.0f); };
    return {f(c.r), f(c.g), f(c.b), a};
}

Color Tint(const World& w, const Rig& r, bool gm, Color plain) {
    if (gm) return w.tagGame && r.tagged ? kRed : kGreen;
    return plain;
}

ImU32 U32(const Color& c, float a = 1.0f) {
    return IM_COL32((int)(std::clamp(c.r, 0.0f, 1.0f) * 255), (int)(std::clamp(c.g, 0.0f, 1.0f) * 255), (int)(std::clamp(c.b, 0.0f, 1.0f) * 255),
                    (int)(std::clamp(c.a * a, 0.0f, 1.0f) * 255));
}

Vec3 Flat(Vec3 v) { return un::Norm(Vec3{v.x, 0.0f, v.z}); }

mono::Object* CopyMaterial(mono::Object* base) {
    mono::Class* mc = un::Cls("UnityEngine.Material");
    if (!base || !mc) return nullptr;
    mono::Object* m = mono::New(mc);
    bool ok = false;
    if (m) matCtor.Call(m, {base}, &ok);
    if (!ok || !un::Alive(m)) return nullptr;
    int flags = 52;
    setFlags.Call(m, {&flags});
    return m;
}

void DropVis(RigVis& v) {
    v.box.Destroy();
    v.card.Destroy();
    v.glow.Destroy();
    v.slot = -1;
}

void DropAllVis() {
    for (auto& [k, v] : vis) DropVis(v);
    vis.clear();
    sorQuad.Destroy();
    modeQuad.Destroy();
    rings[0].Destroy();
    rings[1].Destroy();
    hudInit = false;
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

void XrayRemove(Xray& x) {
    un::Destroy(x.go.get());
    un::Destroy(x.mat.get());
    x.source.reset();
    x.go.reset();
    x.smr.reset();
    x.mesh.reset();
    x.mat.reset();
    x.tint = {-1, -1, -1, -1};
}

void XrayClear() {
    for (auto& [k, x] : xrays) XrayRemove(x);
    xrays.clear();
}

mono::Object* XrayMaterial(Xray& x, Color tint) {
    mono::Object* m = x.mat.get();
    if (!un::Alive(m)) {
        x.mat.reset();
        m = CopyMaterial(vrq::OnTopMaterial());
        if (!m) return nullptr;
        x.mat.set(m);
        x.tint = {-1, -1, -1, -1};
    }
    if (!Same(x.tint, tint)) {
        matColor.Call(m, {un::Str("_Color"), &tint});
        x.tint = tint;
    }
    return m;
}

bool AllOurs(mono::Object* arr, mono::Object* m) {
    std::vector<mono::Object*> items = un::ArrayItems(arr);
    if (items.empty()) return false;
    for (mono::Object* o : items)
        if (o != m) return false;
    return true;
}

mono::Object* Body(const Rig& r) {
    mono::Object* body = rigBody.Ref(r.rig);
    mono::Object* src = nullptr;
    if (un::Alive(body)) {
        bool ok = false;
        src = activeBody.Call(body, {}, &ok);
        if (!ok) return nullptr;
    } else {
        src = rigMainSkin.Ref(r.rig);
    }
    if (!un::Alive(src) || !rendEnabled.Bool(src) || !un::ActiveInHierarchy(src)) return nullptr;
    return src;
}

bool XraySync(Xray& x, mono::Object* src, bool force) {
    mono::Object* smr = x.smr.get();
    mono::Object* m = x.mat.get();
    mono::Object* mesh = smrMesh.Call(src);
    if (!un::Alive(smr) || !m || !un::Alive(mesh)) return false;
    if (force || mesh != x.mesh.get()) {
        smrSetMesh.Call(smr, {mesh});
        smrSetBones.Call(smr, {smrBones.Call(src)});
        smrSetRoot.Call(smr, {smrRoot.Call(src)});
        Box b = smrBounds.Val<Box>(src);
        smrSetBounds.Call(smr, {&b});
        x.mesh.set(mesh);
        force = true;
    }
    if (force || !AllOurs(getShared.Call(smr), m)) {
        int n = std::clamp(meshSubs.Val<int>(mesh, {}, 1), 1, 16);
        mono::Object* arr = MaterialArray(std::vector<mono::Object*>((size_t)n, m));
        if (arr) setShared.Call(smr, {arr});
    }
    return true;
}

bool XrayBuild(Xray& x, mono::Object* src) {
    mono::Class* sc = un::Cls("UnityEngine.SkinnedMeshRenderer");
    if (!sc || !un::Alive(smrMesh.Call(src))) return false;
    mono::Object* go = un::NewGameObject("Fathom Xray");
    if (!go) return false;
    int flags = 52;
    setFlags.Call(go, {&flags});
    x.go.set(go);
    un::SetParent(go, src, false);
    un::SetLocalPosition(go, {});
    un::SetLocalRotation(go, {});
    un::SetLocalScale(go, {1, 1, 1});
    int layer = hud::CurrentLayer();
    un::SetLayer(go, layer >= 0 ? layer : un::Layer(src));
    mono::Object* smr = un::AddComponent(go, sc);
    if (!smr) return false;
    x.smr.set(smr);
    int off = 0;
    rendShadows.Call(smr, {&off});
    uint8_t no = 0;
    rendReceive.Call(smr, {&no});
    rendOcclusion.Call(smr, {&no});
    x.source.set(src);
    return XraySync(x, src, true);
}

void XrayApply(const Rig& r, Color tint, bool check) {
    Xray& x = xrays[r.rig];
    x.seen = true;
    mono::Object* src = Body(r);
    bool built = x.go.held() && un::Alive(x.go.get()) && un::Alive(x.smr.get());
    if (!src || (built && x.source.get() != src)) {
        if (x.go.held() || x.mat.held()) XrayRemove(x);
        return;
    }
    if (!built) {
        if (!check) return;
        if (x.go.held() || x.mat.held()) XrayRemove(x);
        if (!XrayMaterial(x, tint) || !XrayBuild(x, src)) XrayRemove(x);
        return;
    }
    XrayMaterial(x, tint);
    if (!check) return;
    int layer = hud::CurrentLayer();
    mono::Object* go = x.go.get();
    if (layer >= 0 && un::Layer(go) != layer) un::SetLayer(go, layer);
    XraySync(x, src, false);
}

void XrayTick(const Ctx& c, const World& w, bool on, bool gm) {
    if (!on) {
        if (!xrays.empty()) XrayClear();
        return;
    }
    xrayCheck -= c.dt;
    bool check = xrayCheck <= 0.0f;
    if (check) xrayCheck = 0.5f;
    for (auto& [k, x] : xrays) x.seen = false;
    for (const Rig& r : w.rigs) {
        if (r.local) continue;
        Color col = Tint(w, r, gm, Bright(r.color, 0.42f));
        col.a = 0.42f;
        XrayApply(r, col, check);
    }
    for (auto it = xrays.begin(); it != xrays.end();) {
        if (it->second.seen) {
            ++it;
            continue;
        }
        XrayRemove(it->second);
        it = xrays.erase(it);
    }
}

void DropGlowTexture() {
    un::Destroy(glowTex.get());
    glowTex.reset();
    glowFailed = false;
}

mono::Object* MakeGlowTexture() {
    mono::Class* tc = un::Cls("UnityEngine.Texture2D");
    if (!tc || !texCtor.ok() || !texLoad.ok() || !texApply.ok()) return nullptr;
    mono::Object* t = mono::New(tc);
    int w = kGlowSize, h = kGlowSize, format = 4;
    uint8_t mips = 0;
    bool ok = false;
    if (t) texCtor.Call(t, {&w, &h, &format, &mips}, &ok);
    if (!ok || !un::Alive(t)) return nullptr;
    int flags = 52;
    setFlags.Call(t, {&flags});
    std::vector<uint8_t> px((size_t)w * h * 4);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            float nx = (x + 0.5f) / (w * 0.5f) - 1.0f, ny = (y + 0.5f) / (h * 0.5f) - 1.0f;
            float q = std::max(0.0f, 1.0f - (nx * nx + ny * ny));
            uint8_t* p = &px[((size_t)y * w + x) * 4];
            p[0] = p[1] = p[2] = 255;
            p[3] = (uint8_t)std::lround(std::clamp(q * q * q, 0.0f, 1.0f) * 255.0f);
        }
    void* data = px.data();
    int size = (int)px.size();
    texLoad.Call(t, {&data, &size}, &ok);
    if (ok) {
        int clamp = 1, bilinear = 1;
        texWrap.Call(t, {&clamp});
        texFilter.Call(t, {&bilinear});
        uint8_t update = 0, unreadable = 1;
        texApply.Call(t, {&update, &unreadable}, &ok);
    }
    if (!ok) {
        un::Destroy(t);
        return nullptr;
    }
    return t;
}

mono::Object* GlowTexture() {
    mono::Object* t = glowTex.get();
    if (un::Alive(t)) return t;
    glowTex.reset();
    if (glowFailed) return nullptr;
    t = MakeGlowTexture();
    if (!t) {
        glowFailed = true;
        LOG("the gamemode glow could not be made");
        return nullptr;
    }
    glowTex.set(t);
    return t;
}

void Face(vrq::Quad& q, Vec3 pos, const World& w) {
    Vec3 fwd = un::Sub(pos, w.headPos);
    if (un::Len(fwd) < 1e-3f) fwd = {0, 0, 1};
    q.SetPose(pos, un::LookRotation(fwd, {0, 1, 0}));
}

void Glow(RigVis& v, const Rig& r, const World& w, bool want) {
    if (!want) {
        if (v.glow.Alive()) v.glow.Destroy();
        return;
    }
    if (!v.glow.Alive()) {
        mono::Object* tex = GlowTexture();
        int layer = hud::CurrentLayer();
        if (!tex || layer < 0 || !v.glow.Create("Fathom Glow", layer, tex, false, 10)) return;
        v.glow.SetUv({0, 0, 1, 1});
    }
    float rs = r.scale, s = w.scale;
    Vec3 center = un::Sub(r.head, Vec3{0.0f, 0.30f * rs, 0.0f});
    Vec3 away = un::Sub(center, w.headPos);
    float d = un::Len(away);
    Vec3 dir = d > 1e-3f ? un::Mul(away, 1.0f / d) : Vec3{0, 0, 1};
    Color col = w.tagGame && r.tagged ? kGlowRed : kGlowGreen;
    col.a *= std::clamp((d - 0.4f * s) / (1.6f * s), 0.35f, 1.0f);
    v.glow.SetSize(1.7f * rs, 2.0f * rs);
    v.glow.SetColor(col);
    Face(v.glow, un::Add(center, un::Mul(dir, 0.22f * rs)), w);
    v.glow.Show(true);
}

bool Ensure(vrq::Quad& q, const char* name, const hud::Tile& t, int order) {
    if (q.Alive()) return true;
    mono::Object* tex = hud::Texture();
    int layer = hud::CurrentLayer();
    if (!tex || layer < 0) return false;
    if (!q.Create(name, layer, tex, true, order)) return false;
    q.SetUvPixels((float)t.x0, (float)t.y0, (float)t.x1, (float)t.y1, (float)hud::kTex, (float)hud::kTex);
    return true;
}

void HeadQuad(vrq::Quad& q, const char* name, const hud::Tile& t, Vec3 offset, float width, const World& w) {
    if (!Ensure(q, name, t, 35)) return;
    float s = w.scale;
    q.SetSize(width * s, width * s * t.h() / (float)t.w());
    Vec3 pos = un::Add(w.headPos, un::Rotate(hudRot, un::Mul(offset, s)));
    q.SetPose(pos, un::LookRotation(un::Sub(pos, w.headPos), un::Rotate(hudRot, {0, 1, 0})));
    q.Show(true);
}

void Rings(const Ctx& c, const World& w, bool drawn, Pub& next) {
    bool on = drawn && c.on("reach_visual");
    next.ring = on;
    if (!on) {
        for (vrq::Quad& q : rings)
            if (q.Alive()) q.Destroy();
        return;
    }
    float s = w.scale;
    float radius = 0.25f * s * std::clamp(c.value("reach", 25.0f) / 25.0f, 1.0f, 3.0f);
    float alpha = std::clamp(c.value("reach_opacity", 40.0f) / 100.0f, 0.05f, 1.0f);
    float size = radius * (float)hud::kRing.w() / hud::kRingR;
    const gt::Hand* hands[2] = {&w.left, &w.right};
    for (int i = 0; i < 2; ++i) {
        vrq::Quad& q = rings[i];
        if (!hands[i]->valid) {
            if (q.Alive()) q.Show(false);
            continue;
        }
        if (!Ensure(q, "Fathom Reach", hud::kRing, 30)) continue;
        q.SetSize(size, size);
        q.SetColor({kAccent.r, kAccent.g, kAccent.b, alpha});
        Face(q, hands[i]->pos, w);
        q.Show(true);
    }
}

void AssignSlots(const World& w, bool info, std::vector<const Rig*>& order) {
    order.clear();
    if (!info) return;
    for (const Rig& r : w.rigs)
        if (!r.local && r.dist <= 25.0f * w.scale) order.push_back(&r);
    std::sort(order.begin(), order.end(), [](const Rig* a, const Rig* b) { return a->dist < b->dist; });
    if (order.size() > (size_t)hud::kCards) order.resize(hud::kCards);
    bool used[hud::kCards] = {};
    for (const Rig* r : order) {
        RigVis& v = vis[r->rig];
        if (v.slot >= 0 && v.slot < hud::kCards && !used[v.slot]) used[v.slot] = true;
        else v.slot = -1;
    }
    for (const Rig* r : order) {
        RigVis& v = vis[r->rig];
        if (v.slot >= 0) continue;
        for (int i = 0; i < hud::kCards; ++i)
            if (!used[i]) {
                used[i] = true;
                v.slot = i;
                break;
            }
    }
}

void SorState(const World& w, Pub& p) {
    if (!w.inRoom) {
        p.sorState = huddraw::SorNoRoom;
        return;
    }
    if (!w.tagGame) {
        p.sorState = huddraw::SorNoTaggers;
        return;
    }
    if (w.meTagged) {
        p.sorState = huddraw::SorIt;
        return;
    }
    const Rig* nearest = nullptr;
    for (const Rig& r : w.rigs)
        if (!r.local && r.tagged && (!nearest || r.dist < nearest->dist)) nearest = &r;
    if (!nearest) {
        p.sorState = huddraw::SorNoTaggers;
        return;
    }
    float s = w.scale;
    Vec3 fwd = Flat(un::Rotate(w.headRot, {0, 0, 1}));
    Vec3 to = Flat(un::Sub(nearest->head, w.headPos));
    bool behind = un::Dot(fwd, to) < -0.17f;
    float d = nearest->dist;
    p.sorMeters = d;
    p.sorState = (d < 4.0f * s || (behind && d < 8.0f * s)) ? huddraw::SorNotSafe : huddraw::SorSafe;
}

}

bool GamemodeColors() { return colorsOn.load(); }

bool Resolve() { return vrq::Resolve(); }

bool Supported(const std::string& id) {
    if (id == "xray")
        return getShared.ok() && setShared.ok() && matCtor.ok() && arraySet.ok() && rigMainSkin.ok() && smrSetMesh.ok() && smrSetBones.ok() &&
               smrSetRoot.ok() && smrMesh.ok() && smrBones.ok() && rendEnabled.ok();
    for (const char* k : kIds)
        if (id == k) return true;
    return false;
}

void Tick(const Ctx& c) {
    if (!c.w) return;
    const World& w = *c.w;
    bool esp = c.on("esp"), info = c.on("player_info"), gm = c.on("gamemode"), sor = c.on("sor"), xray = c.on("xray");
    colorsOn = gm;
    if (c.stopping || !w.ready) {
        DropAllVis();
        XrayClear();
        DropGlowTexture();
        std::lock_guard<std::mutex> g(pubLock);
        pub = Pub{};
        return;
    }
    XrayTick(c, w, xray, gm);
    bool drawn = hud::Texture() && hud::CurrentLayer() >= 0 && w.headValid;
    Pub next;
    next.box = esp && drawn;
    next.gm = gm;
    next.tagGame = w.tagGame;
    next.sor = sor && drawn;
    next.mode = gm && drawn;
    next.modeText = w.mode.empty() ? std::string("No gamemode") : w.mode;
    next.players = w.playerCount;
    next.inRoom = w.inRoom;
    next.meTagged = w.meTagged;
    SorState(w, next);
    for (auto& [k, v] : vis) v.seen = false;
    std::vector<const Rig*> order;
    AssignSlots(w, info && drawn, order);
    float s = w.scale;
    if (drawn) {
        for (const Rig& r : w.rigs) {
            if (r.local) continue;
            RigVis& v = vis[r.rig];
            v.seen = true;
            float rs = r.scale;
            bool inRange = r.dist <= kRange * s;
            Glow(v, r, w, gm && inRange);
            if (next.box && inRange) {
                if (Ensure(v.box, "Fathom Box", hud::kBox, 20)) {
                    Vec3 center = un::Sub(r.head, Vec3{0.0f, 0.32f * rs, 0.0f});
                    v.box.SetSize(0.72f * rs, 0.98f * rs);
                    v.box.SetColor({0.96f, 0.96f, 0.98f, 0.92f});
                    Face(v.box, center, w);
                    v.box.Show(true);
                }
            } else if (v.box.Alive()) {
                v.box.Destroy();
            }
            bool carded = v.slot >= 0 && std::find(order.begin(), order.end(), &r) != order.end();
            if (carded) {
                Card& cd = next.cards[v.slot];
                cd.used = true;
                cd.name = r.name;
                cd.user = r.userId;
                cd.tagged = r.tagged;
                cd.muted = r.muted;
                cd.talking = r.talking;
                cd.master = r.master;
                cd.color = r.color;
                cd.dist = r.dist;
                if (Ensure(v.card, "Fathom Card", hud::CardTile(v.slot), 25)) {
                    hud::Tile tile = hud::CardTile(v.slot);
                    v.card.SetUvPixels((float)tile.x0, (float)tile.y0, (float)tile.x1, (float)tile.y1, (float)hud::kTex, (float)hud::kTex);
                    float wdt = std::clamp(0.16f * r.dist, 0.30f * s, 2.4f * s);
                    float hgt = wdt * hud::kCardH / (float)hud::kCardW;
                    v.card.SetSize(wdt, hgt);
                    Vec3 pos = un::Add(r.head, Vec3{0.0f, 0.30f * rs + hgt * 0.5f, 0.0f});
                    Face(v.card, pos, w);
                    v.card.Show(true);
                }
            } else {
                if (v.card.Alive()) v.card.Destroy();
                v.slot = -1;
            }
        }
    }
    for (auto it = vis.begin(); it != vis.end();) {
        if (it->second.seen) {
            ++it;
            continue;
        }
        DropVis(it->second);
        it = vis.erase(it);
    }
    if (!gm && glowTex.held()) DropGlowTexture();
    if (drawn && (next.sor || next.mode)) hud::Follow(hudRot, hudInit, w, c.dt, 3.0f);
    if (next.sor) HeadQuad(sorQuad, "Fathom SOR", hud::kSor, {0.0f, 0.118f, 0.8f}, 0.23f, w);
    else if (sorQuad.Alive()) sorQuad.Destroy();
    if (next.mode) HeadQuad(modeQuad, "Fathom Gamemode", hud::kMode, {0.0f, 0.172f, 0.8f}, 0.21f, w);
    else if (modeQuad.Alive()) modeQuad.Destroy();
    Rings(c, w, drawn, next);
    if (!next.sor && !next.mode) hudInit = false;
    std::lock_guard<std::mutex> g(pubLock);
    pub = std::move(next);
}

void Release(const Ctx&) {
    DropAllVis();
    XrayClear();
    DropGlowTexture();
    colorsOn = false;
    std::lock_guard<std::mutex> g(pubLock);
    pub = Pub{};
}

void Action(const std::string&, const std::vector<std::string>&, const Ctx&) {}

std::string Result(const std::string&, const std::vector<std::string>&) { return {}; }

void DrawHud(int w, int h) {
    (void)w;
    (void)h;
    Pub p;
    {
        std::lock_guard<std::mutex> g(pubLock);
        p = pub;
    }
    bool any = p.box || p.sor || p.mode || p.ring;
    for (const Card& c : p.cards) any = any || c.used;
    if (!any) return;
    float keep = ui::T().scale;
    ui::T().scale = 1.0f;
    ImDrawList* dl = ImGui::GetBackgroundDrawList();
    if (p.box) huddraw::Box(dl);
    if (p.sor) huddraw::SorSign(dl, p.sorState, p.sorMeters);
    if (p.mode) huddraw::ModeSign(dl, p.modeText, p.players, p.inRoom);
    if (p.ring) huddraw::Ring(dl);
    for (int i = 0; i < hud::kCards; ++i) {
        const Card& c = p.cards[i];
        if (!c.used) continue;
        huddraw::CardInfo info;
        info.name = c.name;
        info.user = c.user;
        info.tagged = c.tagged;
        info.muted = c.muted;
        info.talking = c.talking;
        info.master = c.master;
        info.tagGame = p.tagGame;
        info.dist = c.dist;
        info.accent = U32(p.gm ? (p.tagGame && c.tagged ? kRed : kGreen) : Bright(c.color, 1.0f));
        huddraw::Card(dl, i, info);
    }
    ui::T().scale = keep;
}

}
