#include "ingame/groups.h"
#include "ingame/gt.h"
#include "ingame/hud.h"
#include "ingame/hud_draw.h"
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

const char* const kIds[] = {"esp", "player_info", "gamemode", "sor", "xray", "tracers", "skeleton", "reach_visual", "reach_opacity"};

const Color kRed{0.94f, 0.27f, 0.30f, 1.0f};
const Color kGreen{0.30f, 0.86f, 0.45f, 1.0f};
const Color kAccent{1.0f, 0.30f, 0.325f, 1.0f};
const Color kTeamRed{1.0f, 0.16f, 0.20f, 1.0f};
const Color kTeamGreen{0.18f, 1.0f, 0.38f, 1.0f};
const int kCopyQueue = 3990;
const int kLineQueue = 4000;
const int kMapLayers = 0x0C000201;
const int kIgnoreTriggers = 1;
const double kLookEvery = 0.1;
const double kStayShown = 0.3;
const float kRange = 250.0f;
const float kThin = 0.0045f;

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

struct Line {
    un::Hold go, lr, pts;
    int count = 0;
    float w0 = -1.0f, w1 = -1.0f;
    Color col{-1, -1, -1, -1};
};

struct RigVis {
    vrq::Quad box, card;
    Line tracer, arms, spine;
    un::Hold ik;
    int slot = -1;
    bool seen = false;
};

struct Copy {
    un::Hold source, go, smr, mesh, mat;
    Color tint{-1, -1, -1, -1};
    bool seen = false;
    bool solid = false;
    bool shown = true;
    double lookAt = 0.0;
    double hiddenAt = -1e9;
};

struct Hit {
    Vec3 point, normal;
    uint32_t face = 0;
    float distance = 0.0f;
    float uv[2] = {0, 0};
    int collider = 0;
};
static_assert(sizeof(Hit) == 44, "RaycastHit layout");

struct Box {
    Vec3 center, extents;
};

std::mutex pubLock;
Pub pub;
std::atomic<bool> colorsOn{false};
std::unordered_map<mono::Object*, RigVis> vis;
std::unordered_map<mono::Object*, Copy> copies;
vrq::Quad sorQuad, modeQuad, rings[2];
un::Hold lineMat;
Quat hudRot;
bool hudInit = false;
un::Hold seeShader;
un::Hold colorShader;
float colorTried = -10.0f;
bool seeColored = false;
bool noShaderLogged = false;
bool noShaderTold = false;
float shaderTried = -10.0f;
float copyCheck = 0.0f;

un::Fn setFlags("UnityEngine.Object", "set_hideFlags", 1);

un::Fd rigMainSkin("VRRig", "mainSkin");
un::Fd rigBody("VRRig", "bodyRenderer");
un::Fn activeBody("GorillaBodyRenderer", "get_ActiveBody", 0);
un::Fn rendEnabled("UnityEngine.Renderer", "get_enabled", 0);
un::Fn rendSetEnabled("UnityEngine.Renderer", "set_enabled", 1);
un::Fd walkLayers("GorillaLocomotion.GTPlayer", "locomotionEnabledLayers");
un::Fn raycast("UnityEngine.Physics", "Raycast",
               {"UnityEngine.Vector3", "UnityEngine.Vector3", "UnityEngine.RaycastHit&", "System.Single", "System.Int32", "UnityEngine.QueryTriggerInteraction"});
un::Fn rendShadows("UnityEngine.Renderer", "set_shadowCastingMode", 1);
un::Fn rendReceive("UnityEngine.Renderer", "set_receiveShadows", 1);
un::Fn rendOcclusion("UnityEngine.Renderer", "set_allowOcclusionWhenDynamic", 1);
un::Fn rendMaterial("UnityEngine.Renderer", "set_sharedMaterial", 1);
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
un::Fn shaderFind("UnityEngine.Shader", "Find", {"System.String"});
un::Fn matCtor("UnityEngine.Material", ".ctor", {"UnityEngine.Shader"});
un::Fn matColor("UnityEngine.Material", "SetColor", {"System.String", "UnityEngine.Color"});
un::Fn matFloat("UnityEngine.Material", "SetFloat", {"System.String", "System.Single"});
un::Fn matQueue("UnityEngine.Material", "set_renderQueue", 1);
un::Fn arraySet("System.Array", "SetValue", {"System.Object", "System.Int32"});

un::Fn lineCount("UnityEngine.LineRenderer", "set_positionCount", 1);
un::Fn linePositions("UnityEngine.LineRenderer", "SetPositions", {"UnityEngine.Vector3[]"});
un::Fn lineStartWidth("UnityEngine.LineRenderer", "set_startWidth", 1);
un::Fn lineEndWidth("UnityEngine.LineRenderer", "set_endWidth", 1);
un::Fn lineStartColor("UnityEngine.LineRenderer", "set_startColor", 1);
un::Fn lineEndColor("UnityEngine.LineRenderer", "set_endColor", 1);
un::Fn lineWorld("UnityEngine.LineRenderer", "set_useWorldSpace", 1);
un::Fn lineCaps("UnityEngine.LineRenderer", "set_numCapVertices", 1);
un::Fn lineCorners("UnityEngine.LineRenderer", "set_numCornerVertices", 1);

un::Fd ikHead("GorillaIK", "headBone");
un::Fd ikBody("GorillaIK", "bodyBone");
un::Fd ikLeftUpper("GorillaIK", "leftUpperArm");
un::Fd ikLeftLower("GorillaIK", "leftLowerArm");
un::Fd ikLeftHand("GorillaIK", "leftHand");
un::Fd ikRightUpper("GorillaIK", "rightUpperArm");
un::Fd ikRightLower("GorillaIK", "rightLowerArm");
un::Fd ikRightHand("GorillaIK", "rightHand");
un::Fn trPose("UnityEngine.Transform", "GetPositionAndRotation", {"UnityEngine.Vector3&", "UnityEngine.Quaternion&"});

bool Same(const Color& a, const Color& b) {
    return std::fabs(a.r - b.r) < 0.004f && std::fabs(a.g - b.g) < 0.004f && std::fabs(a.b - b.b) < 0.004f && std::fabs(a.a - b.a) < 0.004f;
}

Color Bright(Color c, float a) {
    auto f = [](float v) { return std::clamp(v * 0.7f + 0.3f, 0.0f, 1.0f); };
    return {f(c.r), f(c.g), f(c.b), a};
}

Color TeamColor(const World& w, const Rig& r, float a) {
    Color c = w.tagGame && r.tagged ? kTeamRed : kTeamGreen;
    c.a = a;
    return c;
}

Color CopyColor(const World& w, const Rig& r, bool chams) { return chams ? TeamColor(w, r, 0.95f) : Bright(r.color, 1.0f); }

ImU32 U32(const Color& c, float a = 1.0f) {
    return IM_COL32((int)(std::clamp(c.r, 0.0f, 1.0f) * 255), (int)(std::clamp(c.g, 0.0f, 1.0f) * 255), (int)(std::clamp(c.b, 0.0f, 1.0f) * 255),
                    (int)(std::clamp(c.a * a, 0.0f, 1.0f) * 255));
}

Vec3 Flat(Vec3 v) { return un::Norm(Vec3{v.x, 0.0f, v.z}); }

mono::Object* FindShader(const char* name) {
    bool ok = false;
    mono::Object* s = shaderFind.Call(nullptr, {un::Str(name)}, &ok);
    return ok && un::Alive(s) ? s : nullptr;
}

mono::Object* SeeShader() {
    mono::Object* s = seeShader.get();
    if (un::Alive(s)) return s;
    seeShader.reset();
    float now = un::Realtime();
    if (now >= shaderTried && now - shaderTried < 2.0f) return nullptr;
    shaderTried = now;
    s = FindShader("GUI/Text Shader");
    seeColored = !s;
    if (!s) s = FindShader("Hidden/Internal-Colored");
    if (!s) {
        if (!noShaderLogged) LOG("no shader that draws through walls was found");
        noShaderLogged = true;
        return nullptr;
    }
    seeShader.set(s);
    return s;
}

mono::Object* SeeThrough(int queue) {
    mono::Class* mc = un::Cls("UnityEngine.Material");
    mono::Object* shader = mc ? SeeShader() : nullptr;
    if (!shader) return nullptr;
    bool colored = seeColored;
    if (colored && !matFloat.ok()) return nullptr;
    mono::Object* m = mono::New(mc);
    bool ok = false;
    if (m) matCtor.Call(m, {shader}, &ok);
    if (!ok || !un::Alive(m)) {
        un::Destroy(m);
        return nullptr;
    }
    int flags = 52;
    setFlags.Call(m, {&flags});
    if (colored) {
        float always = 8.0f, off = 0.0f;
        bool zt = false, zw = false, cu = false;
        matFloat.Call(m, {un::Str("_ZTest"), &always}, &zt);
        matFloat.Call(m, {un::Str("_ZWrite"), &off}, &zw);
        matFloat.Call(m, {un::Str("_Cull"), &off}, &cu);
        if (!zt || !zw || !cu) {
            un::Destroy(m);
            return nullptr;
        }
    }
    matQueue.Call(m, {&queue});
    return m;
}

void DropLine(Line& l) {
    un::Destroy(l.go.get());
    l.go.reset();
    l.lr.reset();
    l.pts.reset();
    l.count = 0;
    l.w0 = l.w1 = -1.0f;
    l.col = {-1, -1, -1, -1};
}

void DropLineMaterial() {
    un::Destroy(lineMat.get());
    lineMat.reset();
}

void ForgetShader() {
    seeShader.reset();
    shaderTried = -10.0f;
    colorShader.reset();
    colorTried = -10.0f;
}

mono::Object* ColorShader() {
    mono::Object* s = colorShader.get();
    if (un::Alive(s)) return s;
    colorShader.reset();
    float now = un::Realtime();
    if (now >= colorTried && now - colorTried < 2.0f) return nullptr;
    colorTried = now;
    s = FindShader("Hidden/Internal-Colored");
    if (s) colorShader.set(s);
    return s;
}

mono::Object* BehindOnly(int queue) {
    mono::Class* mc = un::Cls("UnityEngine.Material");
    mono::Object* shader = mc && matFloat.ok() ? ColorShader() : nullptr;
    if (!shader) return nullptr;
    mono::Object* m = mono::New(mc);
    bool ok = false;
    if (m) matCtor.Call(m, {shader}, &ok);
    if (!ok || !un::Alive(m)) {
        un::Destroy(m);
        return nullptr;
    }
    int flags = 52;
    setFlags.Call(m, {&flags});
    const char* names[] = {"_ZTest", "_ZWrite", "_Cull", "_ZBias"};
    float values[] = {5.0f, 0.0f, 2.0f, -1.0f};
    for (int i = 0; i < 4; ++i) {
        bool set = false;
        matFloat.Call(m, {un::Str(names[i]), &values[i]}, &set);
        if (!set) {
            un::Destroy(m);
            return nullptr;
        }
    }
    matQueue.Call(m, {&queue});
    return m;
}

bool Blocked(Vec3 from, Vec3 to, int mask, float scale) {
    Vec3 d = un::Sub(to, from);
    float len = un::Len(d);
    float cut = 0.2f * std::max(scale, 0.1f);
    if (!(len > cut + 0.05f)) return false;
    Vec3 dir = un::Mul(d, 1.0f / len);
    len -= cut;
    Hit h;
    int q = kIgnoreTriggers;
    bool ok = false;
    mono::Object* r = raycast.Call(nullptr, {&from, &dir, &h, &len, &mask, &q}, &ok);
    return !ok || mono::Result<uint8_t>(r) != 0;
}

bool Hidden(const World& w, const Rig& r) {
    int mask = w.player && walkLayers.ok() ? walkLayers.Get<int>(w.player, 0) : 0;
    if (!mask) mask = kMapLayers;
    return Blocked(w.headPos, r.head, mask, r.scale) && Blocked(w.headPos, r.body, mask, r.scale);
}

mono::Object* LineMaterial() {
    mono::Object* m = lineMat.get();
    if (un::Alive(m)) return m;
    lineMat.reset();
    m = SeeThrough(kLineQueue);
    if (m) lineMat.set(m);
    return m;
}

bool MakeLine(Line& l, const char* name) {
    if (un::Alive(l.go.get()) && un::Alive(l.lr.get())) return true;
    DropLine(l);
    mono::Class* lc = un::Cls("UnityEngine.LineRenderer");
    mono::Object* mat = LineMaterial();
    int layer = hud::CurrentLayer();
    if (!lc || !mat || layer < 0) return false;
    mono::Object* go = un::NewGameObject(name);
    if (!go) return false;
    int flags = 52;
    setFlags.Call(go, {&flags});
    l.go.set(go);
    un::SetLayer(go, layer);
    mono::Object* lr = un::AddComponent(go, lc);
    if (!lr) {
        DropLine(l);
        return false;
    }
    l.lr.set(lr);
    rendMaterial.Call(lr, {mat});
    int off = 0, caps = 3, corners = 2;
    uint8_t no = 0, yes = 1;
    rendShadows.Call(lr, {&off});
    rendReceive.Call(lr, {&no});
    rendOcclusion.Call(lr, {&no});
    lineWorld.Call(lr, {&yes});
    lineCaps.Call(lr, {&caps});
    lineCorners.Call(lr, {&corners});
    return true;
}

void SetLine(Line& l, const char* name, const Vec3* pts, int n, Color col, float w0, float w1) {
    if (!MakeLine(l, name)) return;
    mono::Object* lr = l.lr.get();
    mono::Object* arr = l.pts.get();
    if (n != l.count || !arr) {
        mono::Class* vc = un::Cls("UnityEngine.Vector3");
        arr = vc ? mono::NewArray(vc, (size_t)n) : nullptr;
        if (!arr) return;
        l.pts.set(arr);
        lineCount.Call(lr, {&n});
        l.count = n;
    }
    Vec3* data = (Vec3*)mono::Data(arr, (int)sizeof(Vec3));
    if (!data) return;
    for (int i = 0; i < n; ++i) data[i] = pts[i];
    linePositions.Call(lr, {arr});
    if (!Same(col, l.col)) {
        lineStartColor.Call(lr, {&col});
        lineEndColor.Call(lr, {&col});
        l.col = col;
    }
    if (std::fabs(w0 - l.w0) > 0.03f * l.w0) {
        lineStartWidth.Call(lr, {&w0});
        l.w0 = w0;
    }
    if (std::fabs(w1 - l.w1) > 0.03f * l.w1) {
        lineEndWidth.Call(lr, {&w1});
        l.w1 = w1;
    }
}

bool LinesOk() {
    return un::Cls("UnityEngine.LineRenderer") && un::Cls("UnityEngine.Vector3") && lineCount.ok() && linePositions.ok() && lineStartWidth.ok() &&
           lineEndWidth.ok() && lineStartColor.ok() && lineEndColor.ok() && lineWorld.ok() && rendMaterial.ok() && matCtor.ok() && shaderFind.ok() &&
           matQueue.ok();
}

void DropVis(RigVis& v) {
    v.box.Destroy();
    v.card.Destroy();
    DropLine(v.tracer);
    DropLine(v.arms);
    DropLine(v.spine);
    v.ik.reset();
    v.slot = -1;
}

Line gunLine;

void GunTick(const World& w) {
    gttag::Beam b = gttag::GunBeam();
    if (!b.show || hud::CurrentLayer() < 0 || !LinesOk() || !un::Finite(b.from) || !un::Finite(b.to)) {
        if (gunLine.go.held()) DropLine(gunLine);
        return;
    }
    Vec3 pts[2] = {b.from, b.to};
    Color col = b.locked ? Color{0.35f, 1.0f, 0.45f, 0.95f} : Color{1.0f, 1.0f, 1.0f, 0.55f};
    SetLine(gunLine, "Fathom Gun", pts, 2, col, 0.012f * w.scale, 0.006f * w.scale);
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

void DropCopy(Copy& x) {
    un::Destroy(x.go.get());
    un::Destroy(x.mat.get());
    x.source.reset();
    x.go.reset();
    x.smr.reset();
    x.mesh.reset();
    x.mat.reset();
    x.tint = {-1, -1, -1, -1};
    x.shown = true;
    x.lookAt = 0.0;
    x.hiddenAt = -1e9;
}

void DropCopies() {
    for (auto& [k, x] : copies) DropCopy(x);
    copies.clear();
}

mono::Object* CopyTint(Copy& x, Color tint) {
    mono::Object* m = x.mat.get();
    if (!un::Alive(m)) {
        x.mat.reset();
        m = x.solid ? BehindOnly(kCopyQueue) : nullptr;
        if (!m) m = SeeThrough(kCopyQueue);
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

bool CopySync(Copy& x, mono::Object* src, bool force) {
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

bool CopyBuild(Copy& x, mono::Object* src) {
    mono::Class* sc = un::Cls("UnityEngine.SkinnedMeshRenderer");
    if (!sc || !un::Alive(smrMesh.Call(src))) return false;
    mono::Object* go = un::NewGameObject("Fathom Copy");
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
    return CopySync(x, src, true);
}

void CopyShow(const Ctx& c, const World& w, const Rig& r, Copy& x) {
    bool want = true;
    if (x.solid) {
        if (c.now >= x.lookAt) {
            x.lookAt = c.now + kLookEvery;
            if (Hidden(w, r)) x.hiddenAt = c.now;
        }
        want = c.now - x.hiddenAt < kStayShown;
    }
    if (want == x.shown) return;
    uint8_t v = want ? 1 : 0;
    bool ok = false;
    rendSetEnabled.Call(x.smr.get(), {&v}, &ok);
    if (ok) x.shown = want;
}

void CopyApply(const Ctx& c, const World& w, const Rig& r, Color tint, bool check, bool solid) {
    Copy& x = copies[r.rig];
    x.seen = true;
    mono::Object* src = Body(r);
    bool built = x.go.held() && un::Alive(x.go.get()) && un::Alive(x.smr.get());
    if (!src || (built && (x.source.get() != src || x.solid != solid))) {
        if (x.go.held() || x.mat.held()) DropCopy(x);
        return;
    }
    if (!built) {
        if (!check) return;
        if (x.go.held() || x.mat.held()) DropCopy(x);
        x.solid = solid;
        if (!CopyTint(x, tint) || !CopyBuild(x, src)) {
            DropCopy(x);
            return;
        }
        CopyShow(c, w, r, x);
        return;
    }
    CopyTint(x, tint);
    CopyShow(c, w, r, x);
    if (!check) return;
    int layer = hud::CurrentLayer();
    mono::Object* go = x.go.get();
    if (layer >= 0 && un::Layer(go) != layer) un::SetLayer(go, layer);
    CopySync(x, src, false);
}

void CopiesTick(const Ctx& c, const World& w, bool on, bool chams) {
    if (!on) {
        if (!copies.empty()) DropCopies();
        return;
    }
    copyCheck -= c.dt;
    bool check = copyCheck <= 0.0f;
    if (check) copyCheck = 0.5f;
    for (auto& [k, x] : copies) x.seen = false;
    for (const Rig& r : w.rigs) {
        if (r.local) continue;
        CopyApply(c, w, r, CopyColor(w, r, chams), check, !chams);
    }
    for (auto it = copies.begin(); it != copies.end();) {
        if (it->second.seen) {
            ++it;
            continue;
        }
        DropCopy(it->second);
        it = copies.erase(it);
    }
}

bool CopiesOk() {
    return getShared.ok() && setShared.ok() && matCtor.ok() && shaderFind.ok() && matColor.ok() && matQueue.ok() && arraySet.ok() && rigMainSkin.ok() &&
           smrSetMesh.ok() && smrSetBones.ok() && smrSetRoot.ok() && smrMesh.ok() && smrBones.ok() && rendEnabled.ok() && rendSetEnabled.ok();
}

void Face(vrq::Quad& q, Vec3 pos, const World& w) {
    Vec3 fwd = un::Sub(pos, w.headPos);
    if (un::Len(fwd) < 1e-3f) fwd = {0, 0, 1};
    q.SetPose(pos, un::LookRotation(fwd, {0, 1, 0}));
}

void Tracer(RigVis& v, const Rig& r, const World& w, bool want) {
    if (!want) {
        DropLine(v.tracer);
        return;
    }
    float s = w.scale;
    Vec3 pts[2] = {un::Add(w.headPos, un::Rotate(w.headRot, Vec3{0.0f, -0.30f * s, 0.55f * s})), un::Sub(r.head, Vec3{0.0f, 0.30f * r.scale, 0.0f})};
    float w0 = kThin * un::Dist(w.headPos, pts[0]);
    float w1 = std::max(w0, kThin * un::Dist(w.headPos, pts[1]));
    SetLine(v.tracer, "Fathom Tracer", pts, 2, TeamColor(w, r, 0.85f), w0, w1);
}

mono::Object* Ik(RigVis& v, const Rig& r) {
    mono::Object* ik = v.ik.get();
    if (un::Alive(ik)) return ik;
    v.ik.reset();
    ik = un::GetComponent(r.rig, un::Cls("GorillaIK"));
    if (ik) v.ik.set(ik);
    return ik;
}

bool Bone(un::Fd& f, mono::Object* ik, Vec3& out) {
    mono::Object* t = f.Ref(ik);
    if (!un::Alive(t)) return false;
    Quat rot;
    bool ok = false;
    trPose.Call(t, {&out, &rot}, &ok);
    return ok && un::Finite(out);
}

void Skeleton(RigVis& v, const Rig& r, const World& w, bool want) {
    mono::Object* ik = want ? Ik(v, r) : nullptr;
    Vec3 head, body, lu, ll, lh, ru, rl, rh;
    bool ok = ik && Bone(ikHead, ik, head) && Bone(ikBody, ik, body) && Bone(ikLeftUpper, ik, lu) && Bone(ikLeftLower, ik, ll) &&
              Bone(ikLeftHand, ik, lh) && Bone(ikRightUpper, ik, ru) && Bone(ikRightLower, ik, rl) && Bone(ikRightHand, ik, rh);
    if (!ok) {
        DropLine(v.arms);
        DropLine(v.spine);
        if (!want) v.ik.reset();
        return;
    }
    float rs = r.scale;
    float width = std::max(kThin * r.dist, 0.006f * rs);
    Color col = TeamColor(w, r, 0.95f);
    Vec3 arms[6] = {lh, ll, lu, ru, rl, rh};
    Vec3 spine[3] = {un::Add(head, Vec3{0.0f, 0.18f * rs, 0.0f}), head, body};
    SetLine(v.arms, "Fathom Skeleton", arms, 6, col, width, width);
    SetLine(v.spine, "Fathom Skeleton", spine, 3, col, width, width);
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
    if (id == "xray") return CopiesOk();
    if (id == "tracers") return LinesOk();
    if (id == "skeleton")
        return LinesOk() && un::Cls("GorillaIK") && trPose.ok() && ikHead.ok() && ikBody.ok() && ikLeftUpper.ok() && ikLeftLower.ok() &&
               ikLeftHand.ok() && ikRightUpper.ok() && ikRightLower.ok() && ikRightHand.ok();
    for (const char* k : kIds)
        if (id == k) return true;
    return false;
}

void Tick(const Ctx& c) {
    if (!c.w) return;
    const World& w = *c.w;
    bool esp = c.on("esp"), info = c.on("player_info"), gm = c.on("gamemode"), sor = c.on("sor"), xray = c.on("xray");
    bool tracers = c.on("tracers"), bones = c.on("skeleton");
    colorsOn = gm;
    if (c.stopping || !w.ready) {
        DropAllVis();
        DropLine(gunLine);
        DropCopies();
        DropLineMaterial();
        ForgetShader();
        std::lock_guard<std::mutex> g(pubLock);
        pub = Pub{};
        return;
    }
    CopiesTick(c, w, (xray || gm) && !c.on("no_render") && CopiesOk(), gm);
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
            Tracer(v, r, w, tracers && inRange);
            Skeleton(v, r, w, bones && inRange);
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
    GunTick(w);
    if (!tracers && !bones && !gunLine.go.held() && lineMat.held()) DropLineMaterial();
    if (noShaderLogged && !noShaderTold) {
        noShaderTold = true;
        c.Note("Tracers, Skeleton ESP, X-ray and the chams can't show: the game's see-through shader is missing");
    }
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
    DropLine(gunLine);
    DropCopies();
    DropLineMaterial();
    ForgetShader();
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
