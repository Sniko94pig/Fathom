#include "ingame/groups.h"
#include "ingame/gt.h"
#include "ingame/hud.h"
#include "ui/icons.h"
#include "ui/ui.h"
#include "vr/icons.h"
#include "vr/quad.h"
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <mutex>
#include <unordered_map>

namespace gtesp {

namespace {

using gt::Ctx;
using gt::Rig;
using gt::World;
using un::Color;
using un::Quat;
using un::Vec3;

const char* const kIds[] = {"esp", "player_info", "gamemode", "sor", "xray"};

const Color kRed{0.94f, 0.27f, 0.30f, 1.0f};
const Color kGreen{0.30f, 0.86f, 0.45f, 1.0f};
const Color kWhite{0.96f, 0.96f, 0.98f, 1.0f};

enum Sor { SorSafe, SorNotSafe, SorIt, SorNoTaggers, SorNoRoom };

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
    int sorState = SorNoRoom;
    float sorMeters = 0.0f;
    bool mode = false;
    std::string modeText;
    int players = 0;
    bool inRoom = false;
    bool meTagged = false;
};

struct RigVis {
    vrq::Quad box, card;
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
vrq::Quad sorQuad, modeQuad;
Quat hudRot;
bool hudInit = false;
float xrayCheck = 0.0f;

un::Fd rigMainSkin("VRRig", "mainSkin");
un::Fd rigBody("VRRig", "bodyRenderer");
un::Fn activeBody("GorillaBodyRenderer", "get_ActiveBody", 0);
un::Fn rendEnabled("UnityEngine.Renderer", "get_enabled", 0);
un::Fn rendShadows("UnityEngine.Renderer", "set_shadowCastingMode", 1);
un::Fn rendReceive("UnityEngine.Renderer", "set_receiveShadows", 1);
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
un::Fn setFlags("UnityEngine.Object", "set_hideFlags", 1);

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

void DropVis(RigVis& v) {
    v.box.Destroy();
    v.card.Destroy();
    v.slot = -1;
}

void DropAllVis() {
    for (auto& [k, v] : vis) DropVis(v);
    vis.clear();
    sorQuad.Destroy();
    modeQuad.Destroy();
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
        mono::Object* base = vrq::OnTopMaterial();
        mono::Class* mc = un::Cls("UnityEngine.Material");
        if (!base || !mc) return nullptr;
        m = mono::New(mc);
        bool ok = false;
        if (m) matCtor.Call(m, {base}, &ok);
        if (!ok || !un::Alive(m)) return nullptr;
        int flags = 52;
        setFlags.Call(m, {&flags});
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

mono::Object* XraySource(const Rig& r) {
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
    x.source.set(src);
    return XraySync(x, src, true);
}

void XrayApply(const Rig& r, Color tint, bool check) {
    Xray& x = xrays[r.rig];
    x.seen = true;
    mono::Object* src = XraySource(r);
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

void Face(vrq::Quad& q, Vec3 pos, const World& w) {
    Vec3 fwd = un::Sub(pos, w.headPos);
    if (un::Len(fwd) < 1e-3f) fwd = {0, 0, 1};
    q.SetPose(pos, un::LookRotation(fwd, {0, 1, 0}));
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
        p.sorState = SorNoRoom;
        return;
    }
    if (!w.tagGame) {
        p.sorState = SorNoTaggers;
        return;
    }
    if (w.meTagged) {
        p.sorState = SorIt;
        return;
    }
    const Rig* nearest = nullptr;
    for (const Rig& r : w.rigs)
        if (!r.local && r.tagged && (!nearest || r.dist < nearest->dist)) nearest = &r;
    if (!nearest) {
        p.sorState = SorNoTaggers;
        return;
    }
    float s = w.scale;
    Vec3 fwd = Flat(un::Rotate(w.headRot, {0, 0, 1}));
    Vec3 to = Flat(un::Sub(nearest->head, w.headPos));
    bool behind = un::Dot(fwd, to) < -0.17f;
    float d = nearest->dist;
    p.sorMeters = d;
    p.sorState = (d < 4.0f * s || (behind && d < 8.0f * s)) ? SorNotSafe : SorSafe;
}

void Chip(ImDrawList* dl, ImVec2& pos, const char* icon, const char* text, ImU32 fg, ImU32 bg) {
    const ui::Theme& t = ui::T();
    float size = 19.0f, h = 34.0f, pad = 11.0f;
    ImVec2 ts = ui::Measure(t.medium, size, text);
    float iw = icon ? 24.0f : 0.0f;
    float wdt = ts.x + pad * 2 + iw;
    dl->AddRectFilled(pos, ImVec2(pos.x + wdt, pos.y + h), bg, h * 0.5f);
    float x = pos.x + pad;
    if (icon) {
        ui::Icon(dl, ImVec2(x + 9.0f, pos.y + h * 0.5f), 17.0f, fg, icon);
        x += iw;
    }
    ui::Text(dl, t.medium, size, ImVec2(x, pos.y + (h - ts.y) * 0.5f), fg, text);
    pos.x += wdt + 8.0f;
}

void DrawBox(ImDrawList* dl) {
    const hud::Tile& t = hud::kBox;
    ImVec2 a((float)t.x0 + 12, (float)t.y0 + 12), b((float)t.x1 - 12, (float)t.y1 - 12);
    dl->AddRectFilled(a, b, IM_COL32(255, 255, 255, 18), 26.0f);
    dl->AddRect(a, b, IM_COL32(255, 255, 255, 235), 26.0f, 9.0f);
    float c = 46.0f;
    ImU32 strong = IM_COL32(255, 255, 255, 255);
    dl->AddLine(ImVec2(a.x + 6, a.y + c), ImVec2(a.x + 6, a.y + 18), strong, 5.0f);
    dl->AddLine(ImVec2(b.x - 6, b.y - c), ImVec2(b.x - 6, b.y - 18), strong, 5.0f);
}

void DrawSor(ImDrawList* dl, const Pub& p) {
    const ui::Theme& t = ui::T();
    const hud::Tile& tile = hud::kSor;
    Color col = kGreen;
    char big[64], small[64];
    small[0] = 0;
    switch (p.sorState) {
        case SorSafe:
            snprintf(big, sizeof big, "Safe");
            snprintf(small, sizeof small, "%.1f m", p.sorMeters);
            break;
        case SorNotSafe:
            col = kRed;
            snprintf(big, sizeof big, "Not safe");
            snprintf(small, sizeof small, "%.1f m", p.sorMeters);
            break;
        case SorIt:
            col = {0.98f, 0.62f, 0.25f, 1.0f};
            snprintf(big, sizeof big, "You are it");
            break;
        case SorNoTaggers:
            snprintf(big, sizeof big, "Safe");
            snprintf(small, sizeof small, "no taggers");
            break;
        default:
            col = kWhite;
            snprintf(big, sizeof big, "Not in a room");
            break;
    }
    float bigSize = 54.0f, smallSize = 40.0f;
    ImVec2 bs = ui::Measure(t.semibold, bigSize, big);
    ImVec2 ss = small[0] ? ui::Measure(t.medium, smallSize, small) : ImVec2(0, 0);
    float dot = 34.0f, gap = small[0] ? 22.0f : 0.0f;
    float inner = dot + 18.0f + bs.x + gap + ss.x;
    float wdt = inner + 64.0f, h = 104.0f;
    float cx = (tile.x0 + tile.x1) * 0.5f, cy = (tile.y0 + tile.y1) * 0.5f;
    ImVec2 a(cx - wdt * 0.5f, cy - h * 0.5f), b(cx + wdt * 0.5f, cy + h * 0.5f);
    dl->AddRectFilled(a, b, ui::Bg(0.88f), h * 0.5f);
    dl->AddRect(a, b, U32(col, 0.75f), h * 0.5f, 3.0f);
    float x = a.x + 32.0f;
    dl->AddCircleFilled(ImVec2(x + dot * 0.5f, cy), dot * 0.5f, U32(col));
    dl->AddCircle(ImVec2(x + dot * 0.5f, cy), dot * 0.5f + 7.0f, U32(col, 0.35f), 0, 3.0f);
    x += dot + 18.0f;
    ui::Text(dl, t.semibold, bigSize, ImVec2(x, cy - bs.y * 0.5f), U32(col), big);
    x += bs.x + gap;
    if (small[0]) ui::Text(dl, t.medium, smallSize, ImVec2(x, cy - ss.y * 0.5f), ui::White(0.85f), small);
}

void DrawMode(ImDrawList* dl, const Pub& p) {
    const ui::Theme& t = ui::T();
    const hud::Tile& tile = hud::kMode;
    std::string sub;
    if (p.inRoom) sub = std::to_string(p.players) + (p.players == 1 ? " player" : " players");
    float bigSize = 46.0f, smallSize = 34.0f;
    ImVec2 bs = ui::Measure(t.semibold, bigSize, p.modeText.c_str());
    ImVec2 ss = sub.empty() ? ImVec2(0, 0) : ui::Measure(t.medium, smallSize, sub.c_str());
    float icon = 40.0f, gap = sub.empty() ? 0.0f : 24.0f;
    float wdt = icon + 18.0f + bs.x + gap + ss.x + 64.0f, h = 92.0f;
    float cx = (tile.x0 + tile.x1) * 0.5f, cy = (tile.y0 + tile.y1) * 0.5f;
    ImVec2 a(cx - wdt * 0.5f, cy - h * 0.5f), b(cx + wdt * 0.5f, cy + h * 0.5f);
    dl->AddRectFilled(a, b, ui::Bg(0.84f), h * 0.5f);
    dl->AddRect(a, b, ui::Accent(0.55f), h * 0.5f, 2.5f);
    float x = a.x + 32.0f;
    ui::Icon(dl, ImVec2(x + icon * 0.5f, cy), 34.0f, ui::Accent(), ICON_GAMEPAD_2);
    x += icon + 18.0f;
    ui::Text(dl, t.semibold, bigSize, ImVec2(x, cy - bs.y * 0.5f), ui::White(), p.modeText.c_str());
    x += bs.x + gap;
    if (!sub.empty()) ui::Text(dl, t.medium, smallSize, ImVec2(x, cy - ss.y * 0.5f), ui::White(0.62f), sub.c_str());
}

void DrawCard(ImDrawList* dl, const hud::Tile& tile, const Card& c, bool gm, bool tagGame) {
    const ui::Theme& t = ui::T();
    ImVec2 a((float)tile.x0 + 6, (float)tile.y0 + 6), b((float)tile.x1 - 6, (float)tile.y1 - 6);
    Color accent = gm ? (tagGame && c.tagged ? kRed : kGreen) : Bright(c.color, 1.0f);
    dl->AddRectFilled(a, b, ui::Bg(0.93f), 24.0f);
    dl->AddRect(a, b, IM_COL32(255, 255, 255, 30), 24.0f, 2.0f);
    dl->AddRectFilled(ImVec2(a.x, a.y + 26), ImVec2(a.x + 8, b.y - 26), U32(accent), 4.0f);
    float x = a.x + 28.0f, y = a.y + 18.0f, right = b.x - 20.0f;
    dl->AddCircleFilled(ImVec2(x + 11, y + 21), 11.0f, U32(Bright(c.color, 1.0f)));
    std::string dist = std::to_string((int)std::lround(c.dist)) + " m";
    ImVec2 ds = ui::Measure(t.medium, 24.0f, dist.c_str());
    ui::Text(dl, t.medium, 24.0f, ImVec2(right - ds.x, y + 8), ui::White(0.6f), dist.c_str());
    ui::TextFit(dl, t.semibold, 34.0f, ImVec2(x + 32, y), right - ds.x - 16 - (x + 32), ui::White(), c.name.empty() ? "Gorilla" : c.name.c_str());
    y += 50.0f;
    std::string id = c.user.empty() ? std::string("No user ID") : "ID " + c.user;
    ui::TextFit(dl, t.mono ? t.mono : t.regular, 20.0f, ImVec2(x, y), right - x, ui::White(0.55f), id.c_str());
    y += 40.0f;
    ImVec2 chip(x, y);
    if (tagGame) {
        if (c.tagged) Chip(dl, chip, VRI_TAG, "Tagged", gm ? U32(kRed) : ui::White(), gm ? U32(kRed, 0.18f) : ui::White(0.10f));
        else Chip(dl, chip, nullptr, "Not tagged", gm ? U32(kGreen) : ui::White(0.85f), gm ? U32(kGreen, 0.16f) : ui::White(0.08f));
    }
    if (c.talking) Chip(dl, chip, VRI_MIC, "Talking", U32(kGreen), U32(kGreen, 0.14f));
    if (c.muted) Chip(dl, chip, VRI_MIC_OFF, "Muted", ui::White(0.85f), ui::White(0.08f));
    if (chip.x > b.x - 120.0f) {
        chip.x = x;
        chip.y += 42.0f;
    }
    if (c.master && chip.y < b.y - 36.0f) Chip(dl, chip, VRI_CROWN, "Master", ui::Accent(), ui::Accent(0.15f));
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
            if (next.box && r.dist <= 250.0f * s) {
                if (Ensure(v.box, "Fathom Box", hud::kBox, 20)) {
                    Vec3 center = un::Sub(r.head, Vec3{0.0f, 0.32f * rs, 0.0f});
                    v.box.SetSize(0.72f * rs, 0.98f * rs);
                    v.box.SetColor(Tint(w, r, gm, {0.96f, 0.96f, 0.98f, 0.92f}));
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
                    float grow = std::clamp(r.dist / (3.0f * s), 1.0f, 4.0f);
                    float wdt = 0.26f * s * grow;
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
    if (drawn && (next.sor || next.mode)) hud::Follow(hudRot, hudInit, w, c.dt, 3.0f);
    if (next.sor) HeadQuad(sorQuad, "Fathom SOR", hud::kSor, {0.0f, 0.165f, 1.15f}, 0.30f, w);
    else if (sorQuad.Alive()) sorQuad.Destroy();
    if (next.mode) HeadQuad(modeQuad, "Fathom Gamemode", hud::kMode, {0.0f, 0.232f, 1.15f}, 0.27f, w);
    else if (modeQuad.Alive()) modeQuad.Destroy();
    if (!next.sor && !next.mode) hudInit = false;
    std::lock_guard<std::mutex> g(pubLock);
    pub = std::move(next);
}

void Release(const Ctx&) {
    DropAllVis();
    XrayClear();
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
    bool any = p.box || p.sor || p.mode;
    for (const Card& c : p.cards) any = any || c.used;
    if (!any) return;
    float keep = ui::T().scale;
    ui::T().scale = 1.0f;
    ImDrawList* dl = ImGui::GetBackgroundDrawList();
    if (p.box) DrawBox(dl);
    if (p.sor) DrawSor(dl, p);
    if (p.mode) DrawMode(dl, p);
    for (int i = 0; i < hud::kCards; ++i)
        if (p.cards[i].used) DrawCard(dl, hud::CardTile(i), p.cards[i], p.gm, p.tagGame);
    ui::T().scale = keep;
}

}
