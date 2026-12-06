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

const char* const kIds[] = {"esp", "player_info", "gamemode", "sor", "reach_visual", "reach_opacity"};

const Color kRed{0.94f, 0.27f, 0.30f, 1.0f};
const Color kGreen{0.30f, 0.86f, 0.45f, 1.0f};
const Color kAccent{1.0f, 0.30f, 0.325f, 1.0f};
const Color kGlowRed{1.0f, 0.16f, 0.20f, 0.92f};
const Color kGlowGreen{0.18f, 1.0f, 0.38f, 0.92f};
const int kGlowSize = 128;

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

std::mutex pubLock;
Pub pub;
std::atomic<bool> colorsOn{false};
std::unordered_map<mono::Object*, RigVis> vis;
vrq::Quad sorQuad, modeQuad, rings[2];
un::Hold glowTex;
bool glowFailed = false;
Quat hudRot;
bool hudInit = false;

un::Fn setFlags("UnityEngine.Object", "set_hideFlags", 1);
un::Fn texCtor("UnityEngine.Texture2D", ".ctor", {"System.Int32", "System.Int32", "UnityEngine.TextureFormat", "System.Boolean"});
un::Fn texLoad("UnityEngine.Texture2D", "LoadRawTextureData", {"System.IntPtr", "System.Int32"});
un::Fn texApply("UnityEngine.Texture2D", "Apply", {"System.Boolean", "System.Boolean"});
un::Fn texWrap("UnityEngine.Texture", "set_wrapMode", 1);
un::Fn texFilter("UnityEngine.Texture", "set_filterMode", 1);

Color Bright(Color c, float a) {
    auto f = [](float v) { return std::clamp(v * 0.7f + 0.3f, 0.0f, 1.0f); };
    return {f(c.r), f(c.g), f(c.b), a};
}

ImU32 U32(const Color& c, float a = 1.0f) {
    return IM_COL32((int)(std::clamp(c.r, 0.0f, 1.0f) * 255), (int)(std::clamp(c.g, 0.0f, 1.0f) * 255), (int)(std::clamp(c.b, 0.0f, 1.0f) * 255),
                    (int)(std::clamp(c.a * a, 0.0f, 1.0f) * 255));
}

Vec3 Flat(Vec3 v) { return un::Norm(Vec3{v.x, 0.0f, v.z}); }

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
    for (const char* k : kIds)
        if (id == k) return true;
    return false;
}

void Tick(const Ctx& c) {
    if (!c.w) return;
    const World& w = *c.w;
    bool esp = c.on("esp"), info = c.on("player_info"), gm = c.on("gamemode"), sor = c.on("sor");
    colorsOn = gm;
    if (c.stopping || !w.ready) {
        DropAllVis();
        std::lock_guard<std::mutex> g(pubLock);
        pub = Pub{};
        return;
    }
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
            Glow(v, r, w, gm && r.dist <= 250.0f * s);
            if (next.box && r.dist <= 250.0f * s) {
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
