#include "ingame/cheats.h"
#include "ingame/espview.h"
#include "ingame/log.h"
#include "ingame/patch.h"
#include "ingame/unity.h"
#include "imgui.h"
#include "ui/ui.h"
#include <algorithm>
#include <atomic>
#include <cfloat>
#include <climits>
#include <cmath>
#include <cstdio>
#include <mutex>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace sotf {

namespace {

using il2::Class;
using il2::Field;
using il2::Method;
using il2::Object;
using un::Fld;
using un::Vec3;

const char* kVail = "Sons.Ai.Vail";
const char* kCore = "UnityEngine.CoreModule";
const char* kHdrp = "Unity.RenderPipelines.HighDefinition.Runtime";
const char* kHdNs = "UnityEngine.Rendering.HighDefinition";
const double kScanEvery = 0.3;
const double kPartsEvery = 2.0;
const double kNameEvery = 3.0;
const double kHeadEvery = 2.0;
const double kChamsRetry = 5.0;
const size_t kMaxTargets = 120;
const size_t kMaxPainted = 64;
const size_t kMaxParts = 24;
const size_t kMaxBodies = 16;
const float kBodyReach = 8.0f;
const float kBodyMax = 12.0f;
const float kBodyShare = 0.6f;
const float kMinRange = 10.0f;
const float kMaxRange = 500.0f;
const float kDefaultRange = 150.0f;
const int kTypes = 128;

enum Kind { K_ENEMY, K_ANIMAL, K_PLAYER, K_MATE, K_COUNT };

struct Mat4 {
    float m[16];
};

struct Bounds {
    Vec3 center, extents;
};

struct Rgba {
    float r, g, b, a;
};

const Rgba kTint[K_COUNT] = {{1.0f, 0.1f, 0.1f, 1.0f}, {0.15f, 1.0f, 0.25f, 1.0f}, {0.2f, 0.45f, 1.0f, 1.0f}, {1.0f, 0.85f, 0.1f, 1.0f}};

struct Refs {
    Class *manager = nullptr, *actor = nullptr, *types = nullptr, *typeIds = nullptr, *classIds = nullptr, *localPlayer = nullptr;
    Class *boltEntity = nullptr, *boltCore = nullptr, *playerState = nullptr, *tracker = nullptr, *mpUtil = nullptr,
          *remoteSetup = nullptr;
    Class *renderer = nullptr, *skinned = nullptr, *shader = nullptr, *material = nullptr, *layerMask = nullptr, *pass = nullptr, *volume = nullptr,
          *drawPass = nullptr;
    Fld mgrInstance, mgrActive, acId, acDead, acCtrl, acCapRadius, acCapHeight, acCapCenter, acScale, acStats, lpMainCam;
    Fld trInstance, trEntities, mpEntities, rsName, rsAnimator, beEntity, enSerializer;
    Fld cpvInjection, cpEnabled, dpQueue, dpLayer, dpMode, dpMaterial, dpPassName, dpDepth, dpCompare, dpDepthWrite, dpStencil,
        dpShaderPass;
    Method *actorClass = nullptr, *isFriendly = nullptr, *health = nullptr, *maxHealth = nullptr, *colBounds = nullptr;
    Method *beAttached = nullptr, *beControl = nullptr, *stateName = nullptr, *animBone = nullptr;
    Method *camView = nullptr, *camProj = nullptr, *camMask = nullptr, *rendBounds = nullptr, *rendEnabled = nullptr;
    Method *goCtor = nullptr, *goGetLayer = nullptr, *goSetLayer = nullptr, *layerName = nullptr, *shaderFind = nullptr,
           *matCtor = nullptr, *matColor = nullptr, *addPass = nullptr;
    int timmy = 8, robby = 9, virginia = 10, playerRobby = 100, cannibal = 1, creepy = 2, animal = 3, headBone = 10;
    int injection = 2, queueAll = 10, modeMaterial = 1, always = 8, forward = 0;
    std::string names[kTypes];
    std::string keys[kTypes];
} R;

struct Support {
    bool esp = false, actors = false, players = false, health = false, chams = false, bodies = false;
} A;

struct TypeInfo {
    bool known = false;
    int kind = -1;
};
TypeInfo typeInfo[kTypes];

struct ListShape {
    Class* cls = nullptr;
    int items = -1, size = -1;
};
ListShape shapes[4];

struct Entry {
    uint32_t h = 0;
    Object* raw = nullptr;
    int kind = K_ENEMY;
    int type = 0;
    bool player = false;
    bool keep = false;
    bool useBody = false;
    std::string name;
    float health = -1.0f;
    float dist = 0;
    uint32_t head = 0;
    double headAt = 0, nameAt = 0, partsAt = 0, bodiesAt = 0, measureAt = 0;
    Vec3 bodyOff{}, bodyExt{};
    std::vector<uint32_t> parts;
    std::vector<uint32_t> bodies;
};
std::unordered_map<Object*, Entry> tracked;

struct Painted {
    uint32_t h = 0;
    int orig = 0;
    int written = 0;
    bool keep = false;
};
std::unordered_map<Object*, Painted> painted;

struct Chams {
    patch::Hold go;
    patch::Hold mats[K_COUNT];
    patch::Hold passes[K_COUNT];
    int layers[K_COUNT] = {-1, -1, -1, -1};
    bool ready = false;
    bool told = false;
    double retry = 0;
} ch;

struct Dot {
    Vec3 c, e;
    float health = -1.0f;
    float dist = 0;
    int kind = K_ENEMY;
    std::string name;
};

struct View {
    float view[16] = {};
    float proj[16] = {};
    bool valid = false;
    bool box = false, name = false, dist = false, health = false, lines = false;
    std::vector<Dot> dots;
};

std::mutex viewLock;
View shown, staged;
std::atomic<bool> visible{false};
double nextScan = 0;

bool Finite(Vec3 v) { return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z); }

bool VecOf(Method* m, Object* compOrGo, Vec3& out) {
    Object* t = m ? un::TransformOf(compOrGo) : nullptr;
    if (!t) return false;
    bool ok = false;
    Object* r = un::Call(m, t, {}, &ok);
    if (!ok || !r) return false;
    out = il2::Result<Vec3>(r, Vec3{});
    return Finite(out);
}

bool Pos(Object* o, Vec3& out) { return VecOf(un::E.trGetPosition, o, out); }

bool ListRead(Object* list, Object**& items, int& count) {
    items = nullptr;
    count = 0;
    Class* c = list ? il2::ClassOf(list) : nullptr;
    if (!c) return false;
    ListShape* s = nullptr;
    for (ListShape& e : shapes)
        if (e.cls == c) {
            s = &e;
            break;
        }
    if (!s) {
        Field* fi = il2::FindField(c, "_items");
        Field* fs = il2::FindField(c, "_size");
        if (!fi || !fs) return false;
        for (ListShape& e : shapes)
            if (!e.cls) {
                s = &e;
                break;
            }
        if (!s) s = &shapes[0];
        s->cls = c;
        s->items = il2::Offset(fi);
        s->size = il2::Offset(fs);
    }
    Object* arr = il2::Get<Object*>(list, s->items);
    int n = il2::Get<int>(list, s->size);
    if (!arr) return false;
    size_t len = il2::Length(arr);
    if (n < 0) n = 0;
    if ((size_t)n > len) n = (int)len;
    items = (Object**)il2::Data(arr);
    count = n;
    return true;
}

int Enum(Class* c, const char* name, int expected) {
    if (!c) return expected;
    long long v = il2::EnumValue(c, name, LLONG_MIN);
    if (v == LLONG_MIN) {
        un::Missing((std::string(il2::ClassName(c)) + "." + name).c_str());
        return expected;
    }
    if (v != expected) LOG("%s.%s is %lld (expected %d)", il2::ClassName(c), name, v, expected);
    return (int)v;
}

std::string Plain(const std::string& raw) {
    std::string base = raw.substr(0, raw.find('_'));
    std::string out;
    for (size_t i = 0; i < base.size(); ++i) {
        char c = base[i];
        if (c >= '0' && c <= '9') continue;
        if (i > 0 && c >= 'A' && c <= 'Z' && !out.empty() && out.back() != ' ') out += ' ';
        out += c;
    }
    return out;
}

void Tell(const char* text) {
    if (ch.told) return;
    ch.told = true;
    Note(text);
    LOG("%s", text);
}

int KindOfType(int id) {
    if (id <= 0 || id >= kTypes) return -1;
    if (id == R.robby || id == R.virginia) return K_MATE;
    if (id == R.timmy || id == R.playerRobby) return -1;
    TypeInfo& t = typeInfo[id];
    if (!t.known) {
        int v = id;
        bool ok = false;
        Object* r = un::Call(R.actorClass, nullptr, {&v}, &ok);
        if (!ok || !r) return -1;
        int cls = il2::Result<int>(r, 0);
        bool friendly = R.isFriendly && un::CallBool(R.isFriendly, nullptr, {&v}, false);
        if (cls == R.animal) t.kind = K_ANIMAL;
        else if ((cls == R.cannibal || cls == R.creepy) && !friendly) t.kind = K_ENEMY;
        else t.kind = -1;
        t.known = true;
    }
    return t.kind;
}

void AddEntities(Object* list, std::vector<Object*>& out) {
    Object** items = nullptr;
    int count = 0;
    if (!list || !ListRead(list, items, count) || !items) return;
    for (int i = 0; i < count; ++i)
        if (items[i] && std::find(out.begin(), out.end(), items[i]) == out.end()) out.push_back(items[i]);
}

void Remotes(std::vector<Object*>& out) {
    std::vector<Object*> ents;
    Object* tracker = un::Static(R.trInstance);
    if (un::Alive(tracker)) AddEntities(un::Ref(tracker, R.trEntities), ents);
    if (R.mpEntities) AddEntities(un::Static(R.mpEntities), ents);
    for (Object* e : ents) {
        if (!un::Alive(e) || (R.boltEntity && !il2::IsSubclass(il2::ClassOf(e), R.boltEntity))) continue;
        if (!un::CallBool(R.beAttached, e, {}, false)) continue;
        if (un::CallBool(R.beControl, e, {}, true)) continue;
        out.push_back(e);
    }
}

std::string PlayerName(Object* ent) {
    if (R.remoteSetup && R.rsName) {
        Object* s = un::CompInChildren(ent, R.remoteSetup, false);
        std::string n = s ? il2::Str(un::Ref(s, R.rsName)) : std::string();
        if (!n.empty()) return n;
    }
    Object* inner = R.beEntity ? un::Ref(ent, R.beEntity) : nullptr;
    Object* state = inner && R.enSerializer ? un::Ref(inner, R.enSerializer) : nullptr;
    if (state && R.stateName && R.playerState && il2::IsSubclass(il2::ClassOf(state), R.playerState)) {
        bool ok = false;
        Object* s = un::Call(R.stateName, state, {}, &ok);
        std::string n = ok ? il2::Str(s) : std::string();
        if (!n.empty()) return n;
    }
    return "Player";
}

Object* HeadOf(Object* ent) {
    if (!R.animBone) return nullptr;
    Object* anim = nullptr;
    Object* setup = R.remoteSetup ? un::CompInChildren(ent, R.remoteSetup, false) : nullptr;
    if (setup) anim = un::Ref(setup, R.rsAnimator);
    if (!un::Alive(anim) && un::E.animator) anim = un::CompInChildren(ent, un::E.animator, false);
    if (!un::Alive(anim)) return nullptr;
    int bone = R.headBone;
    Object* t = un::Call(R.animBone, anim, {&bone});
    return un::Alive(t) ? t : nullptr;
}

float HealthOf(Object* a) {
    if (!A.health || !un::Ref(a, R.acStats)) return -1.0f;
    float cur = un::CallFloat(R.health, a, {}, -1.0f);
    float max = un::CallFloat(R.maxHealth, a, {}, -1.0f);
    if (!std::isfinite(cur) || !std::isfinite(max) || !(max > 0.0f)) return -1.0f;
    return std::clamp(cur / max, 0.0f, 1.0f);
}

void UnpinParts(Entry& e) {
    for (uint32_t h : e.parts) il2::Unpin(h);
    e.parts.clear();
    e.partsAt = 0;
}

void UnpinBodies(Entry& e) {
    for (uint32_t h : e.bodies) il2::Unpin(h);
    e.bodies.clear();
    e.bodiesAt = 0;
}

void Forget(Entry& e) {
    if (e.h) il2::Unpin(e.h);
    if (e.head) il2::Unpin(e.head);
    UnpinParts(e);
    UnpinBodies(e);
    e.h = 0;
    e.head = 0;
    e.useBody = false;
}

void ForgetAll() {
    for (auto& [key, e] : tracked) Forget(e);
    tracked.clear();
}

bool IsChamsLayer(int layer) {
    for (int l : ch.layers)
        if (l >= 0 && l == layer) return true;
    return false;
}

void Unpaint(Painted& p) {
    Object* go = il2::Pinned(p.h);
    if (go && un::Alive(go) && p.written != p.orig && un::CallInt(R.goGetLayer, go, {}, -1) == p.written) {
        int v = p.orig;
        un::Call(R.goSetLayer, go, {&v});
    }
    if (p.h) il2::Unpin(p.h);
    p.h = 0;
}

void RestoreAll() {
    for (auto& [key, p] : painted) Unpaint(p);
    painted.clear();
}

void PaintOne(Object* go, int layer) {
    auto it = painted.find(go);
    if (it != painted.end() && il2::Pinned(it->second.h) != go) {
        if (it->second.h) il2::Unpin(it->second.h);
        painted.erase(it);
        it = painted.end();
    }
    int cur = un::CallInt(R.goGetLayer, go, {}, -1);
    if (cur < 0 || cur > 31) return;
    if (it == painted.end()) {
        if (IsChamsLayer(cur)) return;
        Painted p;
        p.h = il2::Pin(go);
        p.orig = cur;
        p.written = cur;
        it = painted.emplace(go, p).first;
    } else if (cur != it->second.written) {
        it->second.orig = cur;
    }
    Painted& p = it->second;
    p.keep = true;
    if (cur != layer) {
        int v = layer;
        un::Call(R.goSetLayer, go, {&v});
    }
    p.written = layer;
}

void DestroyVolume() {
    Object* go = ch.go.get();
    if (go && un::Alive(go)) un::Destroy(go);
    ch.go.reset();
    for (int k = 0; k < K_COUNT; ++k) {
        Object* m = ch.mats[k].get();
        if (m && un::Alive(m)) un::Destroy(m);
        ch.mats[k].reset();
        ch.passes[k].reset();
    }
    ch.ready = false;
}

void StopChams() {
    RestoreAll();
    DestroyVolume();
    for (int& l : ch.layers) l = -1;
    for (auto& [key, e] : tracked) UnpinParts(e);
}

bool PickLayers(Object* cam) {
    unsigned mask = (unsigned)un::CallInt(R.camMask, cam, {}, -1);
    std::vector<int> free;
    for (int i = 30; i >= 8 && free.size() < (size_t)K_COUNT; --i) {
        if (!(mask & (1u << i))) continue;
        int v = i;
        bool ok = false;
        Object* n = un::Call(R.layerName, nullptr, {&v}, &ok);
        if (!ok || !il2::Str(n).empty()) continue;
        free.push_back(i);
    }
    if (free.empty()) return false;
    for (int k = 0; k < K_COUNT; ++k) ch.layers[k] = free[std::min((size_t)k, free.size() - 1)];
    return true;
}

bool BuildVolume() {
    bool ok = false;
    Object* shader = un::Call(R.shaderFind, nullptr, {il2::NewString("HDRP/Unlit")}, &ok);
    if (!ok || !un::Alive(shader)) return false;
    Object* go = il2::New(un::E.gameObject);
    ok = false;
    if (go) un::Call(R.goCtor, go, {il2::NewString("Fathom ESP")}, &ok);
    if (!ok || !un::Alive(go)) return false;
    ch.go.set(go);
    Object* volType = il2::TypeObject(R.volume);
    Object* vol = volType ? un::Call(un::E.goAddComponent, go, {volType}) : nullptr;
    if (!un::Alive(vol)) return false;
    un::SetVal<int>(vol, R.cpvInjection, R.injection);
    Object* passType = il2::TypeObject(R.drawPass);
    Object* passName = il2::NewString("ForwardOnly");
    if (!passType || !passName) return false;
    int made = 0;
    for (int k = 0; k < K_COUNT; ++k) {
        bool first = true;
        for (int j = 0; j < k; ++j)
            if (ch.layers[j] == ch.layers[k]) first = false;
        if (!first || ch.layers[k] < 0) continue;
        Object* mat = il2::New(R.material);
        bool made1 = false;
        if (mat) un::Call(R.matCtor, mat, {shader}, &made1);
        if (!made1 || !un::Alive(mat)) continue;
        ch.mats[k].set(mat);
        Rgba col = kTint[k];
        un::Call(R.matColor, mat, {il2::NewString("_UnlitColor"), &col});
        Object* pass = un::Call(R.addPass, vol, {passType});
        if (!pass || !il2::IsSubclass(il2::ClassOf(pass), R.drawPass)) continue;
        ch.passes[k].set(pass);
        un::SetVal<bool>(pass, R.cpEnabled, true);
        un::SetVal<int>(pass, R.dpQueue, R.queueAll);
        un::SetVal<int>(pass, R.dpLayer, (int)(1u << ch.layers[k]));
        un::SetVal<int>(pass, R.dpMode, R.modeMaterial);
        un::SetRefField(pass, R.dpMaterial, mat);
        un::SetRefField(pass, R.dpPassName, passName);
        un::SetVal<bool>(pass, R.dpDepth, true);
        un::SetVal<int>(pass, R.dpCompare, R.always);
        un::SetVal<bool>(pass, R.dpDepthWrite, false);
        un::SetVal<bool>(pass, R.dpStencil, false);
        un::SetVal<int>(pass, R.dpShaderPass, R.forward);
        ++made;
    }
    return made > 0;
}

bool EnsureVolume(Object* cam, double now) {
    Object* go = ch.go.get();
    if (ch.ready && go && un::Alive(go)) return true;
    if (ch.ready || ch.go.held()) DestroyVolume();
    if (now < ch.retry) return false;
    ch.retry = now + kChamsRetry;
    if (!PickLayers(cam)) {
        Tell("Chams found no free render layer in this game");
        return false;
    }
    if (!BuildVolume()) {
        DestroyVolume();
        Tell("Chams could not be set up in this game");
        return false;
    }
    ch.ready = true;
    return true;
}

void RefreshParts(Entry& e, Object* o, double now) {
    UnpinParts(e);
    e.partsAt = now + kPartsEvery;
    for (Object* r : un::CompsInChildren(o, R.skinned, true)) {
        if (e.parts.size() >= kMaxParts) break;
        Object* go = un::GameObjectOf(r);
        if (!go || un::Comp(go, un::E.collider)) continue;
        e.parts.push_back(il2::Weak(go));
    }
}

void Paint(bool want, Object* cam, float range, const bool* kinds, double now) {
    if (!want || !A.chams) {
        if (ch.go.held() || ch.ready || !painted.empty()) StopChams();
        return;
    }
    if (!EnsureVolume(cam, now)) {
        RestoreAll();
        return;
    }
    for (auto& [key, p] : painted) p.keep = false;
    std::vector<Entry*> list;
    for (auto& [key, e] : tracked)
        if (kinds[e.kind] && e.dist <= range && ch.layers[e.kind] >= 0) list.push_back(&e);
    std::sort(list.begin(), list.end(), [](const Entry* x, const Entry* y) { return x->dist < y->dist; });
    if (list.size() > kMaxPainted) list.resize(kMaxPainted);
    for (Entry* e : list) {
        Object* o = il2::Pinned(e->h);
        if (!o || o != e->raw || !un::Alive(o)) continue;
        if (!e->player && un::Val<bool>(o, R.acDead)) continue;
        if (now >= e->partsAt) RefreshParts(*e, o, now);
        int layer = ch.layers[e->kind];
        for (uint32_t ph : e->parts) {
            Object* go = il2::Pinned(ph);
            if (go && un::Alive(go)) PaintOne(go, layer);
        }
    }
    for (auto it = painted.begin(); it != painted.end();) {
        if (it->second.keep) {
            ++it;
            continue;
        }
        Unpaint(it->second);
        it = painted.erase(it);
    }
}

bool CollisionBox(Object* o, Bounds& b) {
    Object* ctl = R.colBounds ? un::Ref(o, R.acCtrl) : nullptr;
    if (ctl && un::Alive(ctl)) {
        bool ok = false;
        Object* r = un::Call(R.colBounds, ctl, {}, &ok);
        Bounds x = ok ? il2::Result<Bounds>(r, Bounds{}) : Bounds{};
        if (ok && Finite(x.center) && Finite(x.extents) && x.extents.y > 0.05f && x.extents.y < 10.0f && x.extents.x >= 0.0f &&
            x.extents.x < 10.0f && x.extents.z >= 0.0f && x.extents.z < 10.0f) {
            b = x;
            return true;
        }
    }
    Vec3 root;
    if (!Pos(o, root)) return false;
    float h = un::Val<float>(o, R.acCapHeight);
    float rad = un::Val<float>(o, R.acCapRadius);
    Vec3 cc = un::Val<Vec3>(o, R.acCapCenter);
    float s = un::Val<float>(o, R.acScale, 1.0f);
    if (!(s > 0.05f && s < 20.0f)) s = 1.0f;
    if (h > 0.05f && h < 20.0f && Finite(cc) && std::fabs(cc.y) < 20.0f) {
        float r = rad > 0.05f && rad < 10.0f ? rad : 0.35f;
        b.center = un::Add(root, Vec3{0, cc.y * s, 0});
        b.extents = Vec3{r * s, h * s * 0.5f, r * s};
        return Finite(b.center);
    }
    b.center = un::Add(root, Vec3{0, 0.9f, 0});
    b.extents = Vec3{0.35f, 0.9f, 0.35f};
    return true;
}

void RefreshBodies(Entry& e, Object* o, double now) {
    UnpinBodies(e);
    e.bodiesAt = now + kPartsEvery;
    for (Object* r : un::CompsInChildren(o, R.skinned, false)) {
        if (e.bodies.size() >= kMaxBodies) break;
        if (r) e.bodies.push_back(il2::Weak(r));
    }
}

bool BodyBounds(Entry& e, Object* o, Vec3 root, double now, Bounds& out) {
    if (now >= e.bodiesAt) RefreshBodies(e, o, now);
    Vec3 lo{FLT_MAX, FLT_MAX, FLT_MAX}, hi{-FLT_MAX, -FLT_MAX, -FLT_MAX};
    int n = 0;
    for (uint32_t h : e.bodies) {
        Object* r = il2::Pinned(h);
        if (!r || !un::Alive(r)) continue;
        if (R.rendEnabled && !un::CallBool(R.rendEnabled, r, {}, false)) continue;
        bool ok = false;
        Object* res = un::Call(R.rendBounds, r, {}, &ok);
        if (!ok || !res) continue;
        Bounds x = il2::Result<Bounds>(res, Bounds{});
        if (!Finite(x.center) || !Finite(x.extents)) continue;
        if (!(x.extents.x >= 0.0f && x.extents.y >= 0.0f && x.extents.z >= 0.0f)) continue;
        if (x.extents.x > kBodyMax || x.extents.y > kBodyMax || x.extents.z > kBodyMax) continue;
        if (!(un::Dist(x.center, root) < kBodyReach)) continue;
        lo = Vec3{std::min(lo.x, x.center.x - x.extents.x), std::min(lo.y, x.center.y - x.extents.y), std::min(lo.z, x.center.z - x.extents.z)};
        hi = Vec3{std::max(hi.x, x.center.x + x.extents.x), std::max(hi.y, x.center.y + x.extents.y), std::max(hi.z, x.center.z + x.extents.z)};
        ++n;
    }
    if (!n) return false;
    out.center = un::Mul(un::Add(lo, hi), 0.5f);
    out.extents = un::Mul(un::Sub(hi, lo), 0.5f);
    float big = std::max(out.extents.x, std::max(out.extents.y, out.extents.z));
    return Finite(out.center) && Finite(out.extents) && big > 0.02f && big < kBodyMax;
}

float Volume(const Bounds& b) { return std::max(b.extents.x, 0.01f) * std::max(b.extents.y, 0.01f) * std::max(b.extents.z, 0.01f); }

void MeasureBody(Entry& e, Object* o, double now) {
    if (!A.bodies) {
        e.useBody = false;
        return;
    }
    if (now < e.measureAt) return;
    e.measureAt = now + 1.5;
    Vec3 root;
    Bounds col, body;
    if (!Pos(o, root) || !CollisionBox(o, col) || !BodyBounds(e, o, root, now, body)) return;
    if (!(Volume(body) < Volume(col) * kBodyShare)) {
        e.useBody = false;
        return;
    }
    e.useBody = true;
    e.bodyOff = un::Sub(body.center, root);
    e.bodyExt = body.extents;
}

struct Cand {
    Object* o = nullptr;
    int kind = K_ENEMY;
    int type = 0;
    bool player = false;
    float dist = 0;
};

bool TypeShown(const bool* types, int type) { return type <= 0 || type >= kTypes || types[type]; }

void Scan(Vec3 eye, float range, const bool* kinds, const bool* types, bool health, double now) {
    std::vector<Cand> cands;
    float reach = range + 10.0f;
    if (A.actors && (kinds[K_ENEMY] || kinds[K_ANIMAL] || kinds[K_MATE])) {
        Object* mgr = un::Static(R.mgrInstance);
        Object** items = nullptr;
        int count = 0;
        if (un::Alive(mgr) && ListRead(un::Ref(mgr, R.mgrActive), items, count) && items) {
            std::vector<Object*> actors(items, items + count);
            for (Object* a : actors) {
                if (!a || !un::Alive(a) || un::Val<bool>(a, R.acDead)) continue;
                int type = un::Val<int>(a, R.acId, -1);
                int kind = KindOfType(type);
                if (kind < 0 || !kinds[kind] || !TypeShown(types, type)) continue;
                Vec3 p;
                if (!Pos(a, p)) continue;
                float d = un::Dist(p, eye);
                if (!(d <= reach)) continue;
                Cand k;
                k.o = a;
                k.kind = kind;
                k.type = type;
                k.dist = d;
                cands.push_back(k);
            }
        }
    }
    if (A.players && kinds[K_PLAYER]) {
        std::vector<Object*> ents;
        Remotes(ents);
        for (Object* e : ents) {
            Vec3 p;
            if (!Pos(e, p)) continue;
            float d = un::Dist(p, eye);
            if (!(d <= reach)) continue;
            Cand k;
            k.o = e;
            k.kind = K_PLAYER;
            k.player = true;
            k.dist = d;
            cands.push_back(k);
        }
    }
    std::sort(cands.begin(), cands.end(), [](const Cand& x, const Cand& y) { return x.dist < y.dist; });
    if (cands.size() > kMaxTargets) cands.resize(kMaxTargets);
    for (auto& [key, e] : tracked) e.keep = false;
    for (const Cand& k : cands) {
        auto it = tracked.find(k.o);
        if (it != tracked.end() && (il2::Pinned(it->second.h) != k.o || it->second.player != k.player)) {
            Forget(it->second);
            tracked.erase(it);
            it = tracked.end();
        }
        if (it == tracked.end()) {
            Entry e;
            e.h = il2::Weak(k.o);
            e.raw = k.o;
            e.player = k.player;
            if (!k.player && k.type > 0 && k.type < kTypes) e.name = R.names[k.type];
            it = tracked.emplace(k.o, std::move(e)).first;
        }
        Entry& e = it->second;
        e.keep = true;
        e.kind = k.kind;
        e.type = k.type;
        e.dist = k.dist;
        if (e.player) {
            if (now >= e.nameAt) {
                e.name = PlayerName(k.o);
                e.nameAt = now + kNameEvery;
            }
            Object* h = e.head ? il2::Pinned(e.head) : nullptr;
            if ((!h || !un::Alive(h)) && now >= e.headAt) {
                if (e.head) il2::Unpin(e.head);
                e.head = 0;
                e.headAt = now + kHeadEvery;
                if (Object* t = HeadOf(k.o)) e.head = il2::Weak(t);
            }
            e.health = -1.0f;
        } else {
            e.health = health ? HealthOf(k.o) : -1.0f;
            MeasureBody(e, k.o, now);
        }
    }
    for (auto it = tracked.begin(); it != tracked.end();) {
        if (it->second.keep) {
            ++it;
            continue;
        }
        Forget(it->second);
        it = tracked.erase(it);
    }
}

bool ActorBox(const Entry& e, Object* o, Bounds& b) {
    if (e.useBody) {
        Vec3 root;
        if (Pos(o, root)) {
            b.center = un::Add(root, e.bodyOff);
            b.extents = e.bodyExt;
            return true;
        }
    }
    return CollisionBox(o, b);
}

bool PlayerBox(const Entry& e, Object* o, Bounds& b) {
    Vec3 root, hp;
    if (!Pos(o, root)) return false;
    float top = root.y + 1.85f;
    Object* h = e.head ? il2::Pinned(e.head) : nullptr;
    if (h && un::Alive(h) && Pos(h, hp) && un::Dist(hp, root) < 3.0f) top = hp.y + 0.22f;
    float half = std::max(0.4f, (top - root.y) * 0.5f);
    b.center = Vec3{root.x, root.y + half, root.z};
    b.extents = Vec3{0.32f, half, 0.32f};
    return true;
}

bool MatrixOk(const Mat4& m) {
    for (float v : m.m)
        if (!std::isfinite(v)) return false;
    return true;
}

bool CameraView(Object*& cam, Mat4& view, Mat4& proj, Vec3& eye) {
    cam = un::MainCamera();
    if (!cam) {
        Object* c = un::Static(R.lpMainCam);
        cam = un::Alive(c) ? c : nullptr;
    }
    if (!cam) return false;
    bool ok = false;
    Object* r = un::Call(R.camView, cam, {}, &ok);
    if (!ok || !r) return false;
    view = il2::Result<Mat4>(r, Mat4{});
    ok = false;
    r = un::Call(R.camProj, cam, {}, &ok);
    if (!ok || !r) return false;
    proj = il2::Result<Mat4>(r, Mat4{});
    if (!MatrixOk(view) || !MatrixOk(proj)) return false;
    const float* v = view.m;
    float t0 = v[12], t1 = v[13], t2 = v[14];
    eye.x = -(v[0] * t0 + v[1] * t1 + v[2] * t2);
    eye.y = -(v[4] * t0 + v[5] * t1 + v[6] * t2);
    eye.z = -(v[8] * t0 + v[9] * t1 + v[10] * t2);
    return Finite(eye);
}

void Hide() {
    visible = false;
    std::unique_lock<std::mutex> g(viewLock, std::try_to_lock);
    if (!g.owns_lock()) return;
    shown.valid = false;
    shown.dots.clear();
}

void Publish() {
    std::unique_lock<std::mutex> g(viewLock, std::try_to_lock);
    if (!g.owns_lock()) return;
    std::swap(shown, staged);
    visible = shown.valid;
}

void Build(const Mat4& view, const Mat4& proj, Vec3 eye, float range, const bool* kinds, const bool* types, const Snap& s) {
    std::copy(view.m, view.m + 16, staged.view);
    std::copy(proj.m, proj.m + 16, staged.proj);
    staged.valid = true;
    staged.box = s.On("esp_box");
    staged.name = s.On("esp_name");
    staged.dist = s.On("esp_distance");
    staged.health = s.On("esp_health");
    staged.lines = s.On("esp_lines");
    staged.dots.clear();
    for (auto& [key, e] : tracked) {
        if (!kinds[e.kind] || (!e.player && !TypeShown(types, e.type))) continue;
        Object* o = il2::Pinned(e.h);
        if (!o || o != e.raw || !un::Alive(o)) continue;
        if (!e.player && un::Val<bool>(o, R.acDead)) continue;
        Bounds b;
        if (!(e.player ? PlayerBox(e, o, b) : ActorBox(e, o, b))) continue;
        float d = un::Dist(b.center, eye);
        if (!(d <= range)) continue;
        Dot dot;
        dot.c = b.center;
        dot.e = b.extents;
        dot.health = e.health;
        dot.dist = d;
        dot.kind = e.kind;
        dot.name = e.name;
        staged.dots.push_back(std::move(dot));
    }
}

void Shutdown() {
    Hide();
    StopChams();
    ForgetAll();
    nextScan = 0;
}

bool Resolve(std::string& err) {
    R.manager = un::C(kVail, "Sons.Ai.Vail", "VailActorManager");
    R.actor = un::C(kVail, "Sons.Ai.Vail", "VailActor");
    R.types = un::C(kVail, "Sons.Ai.Vail", "VailTypes");
    R.typeIds = un::C(kVail, "Sons.Ai.Vail", "VailActorTypeId");
    R.classIds = un::C(kVail, "Sons.Ai.Vail", "VailActorClassId");
    if (R.manager) {
        R.mgrInstance = un::F(R.manager, "_instance");
        R.mgrActive = un::F(R.manager, "_activeActors");
    }
    if (R.actor) {
        R.acId = un::F(R.actor, "_id");
        R.acDead = un::F(R.actor, "_isDead");
        R.acCtrl = un::F(R.actor, "_characterController");
        R.acCapRadius = un::F(R.actor, "_capsuleRadius");
        R.acCapHeight = un::F(R.actor, "_capsuleHeight");
        R.acCapCenter = un::F(R.actor, "_capsuleCenter");
        R.acScale = un::F(R.actor, "_actorScaleMult");
        R.acStats = un::F(R.actor, "_statsManager");
        R.health = un::M(R.actor, "GetHealth", 0);
        R.maxHealth = un::M(R.actor, "GetMaxHealth", 0);
    }
    if (R.types) {
        R.actorClass = il2::FindStaticMethod(R.types, "GetActorClass", 1);
        R.isFriendly = il2::FindStaticMethod(R.types, "IsPlayerFriendly", 1);
        if (!R.actorClass) un::Missing("VailTypes.GetActorClass");
    }
    R.cannibal = Enum(R.classIds, "Cannibal", 1);
    R.creepy = Enum(R.classIds, "Creepy", 2);
    R.animal = Enum(R.classIds, "Animal", 3);
    R.timmy = Enum(R.typeIds, "Timmy", 8);
    R.robby = Enum(R.typeIds, "Robby", 9);
    R.virginia = Enum(R.typeIds, "Virginia", 10);
    R.playerRobby = Enum(R.typeIds, "PlayerRobby", 100);
    for (int i = 0; i < kTypes; ++i) {
        R.names[i] = R.typeIds ? Plain(il2::EnumName(R.typeIds, i)) : std::string();
        R.keys[i] = "espt_" + std::to_string(i);
    }
    if (R.robby > 0 && R.robby < kTypes) R.names[R.robby] = "Kelvin";
    if (R.virginia > 0 && R.virginia < kTypes) R.names[R.virginia] = "Virginia";
    R.colBounds = un::E.collider ? un::M(un::E.collider, "get_bounds", 0) : nullptr;

    R.localPlayer = un::C("Sons", "TheForest.Utils", "LocalPlayer");
    if (R.localPlayer) R.lpMainCam = un::F(R.localPlayer, "<MainCam>k__BackingField");
    if (un::E.camera) {
        R.camView = il2::Getter(un::E.camera, "worldToCameraMatrix");
        R.camProj = il2::Getter(un::E.camera, "projectionMatrix");
        R.camMask = il2::Getter(un::E.camera, "cullingMask");
        if (!R.camView || !R.camProj) un::Missing("Camera matrices");
    }

    R.boltEntity = un::C("bolt", "", "BoltEntity");
    if (R.boltEntity) {
        R.beAttached = il2::Getter(R.boltEntity, "isAttached");
        R.beControl = il2::Getter(R.boltEntity, "hasControl");
        R.beEntity = un::F(R.boltEntity, "_entity");
    }
    R.boltCore = un::C("bolt", "Bolt", "Entity");
    if (R.boltCore) R.enSerializer = un::F(R.boltCore, "Serializer");
    R.playerState = il2::FindClass("bolt.user", "", "PlayerState");
    if (R.playerState) R.stateName = il2::FindMethod(R.playerState, "get_name", 0);
    R.tracker = un::C("Sons", "", "PlayerTracker");
    if (R.tracker) {
        R.trInstance = un::F(R.tracker, "_instance");
        R.trEntities = un::F(R.tracker, "AllPlayerEntities");
    }
    R.mpUtil = un::C("Sons.Multiplayer", "Sons.Multiplayer", "MultiplayerUtilities");
    if (R.mpUtil) R.mpEntities = un::F(R.mpUtil, "_playerEntities");
    R.remoteSetup = un::C("Sons", "Sons.Multiplayer.Client", "CoopPlayerRemoteSetup");
    if (R.remoteSetup) {
        R.rsName = un::F(R.remoteSetup, "_cachedPlayerName");
        R.rsAnimator = un::F(R.remoteSetup, "_playerAnimator");
    }
    if (un::E.animator) R.animBone = un::M(un::E.animator, "GetBoneTransform", 1);
    R.headBone = Enum(un::C("UnityEngine.AnimationModule", "UnityEngine", "HumanBodyBones"), "Head", 10);

    R.renderer = un::C(kCore, "UnityEngine", "Renderer");
    if (R.renderer) {
        R.rendBounds = il2::Getter(R.renderer, "bounds");
        R.rendEnabled = il2::Getter(R.renderer, "enabled");
    }
    R.skinned = un::C(kCore, "UnityEngine", "SkinnedMeshRenderer");
    R.shader = un::C(kCore, "UnityEngine", "Shader");
    R.material = un::C(kCore, "UnityEngine", "Material");
    R.layerMask = un::C(kCore, "UnityEngine", "LayerMask");
    if (R.shader) R.shaderFind = il2::FindStaticMethod(R.shader, "Find", 1);
    if (R.material) {
        R.matCtor = un::M(R.material, ".ctor", std::vector<std::string>{"UnityEngine.Shader"});
        R.matColor = un::M(R.material, "SetColor", std::vector<std::string>{"System.String", "UnityEngine.Color"});
    }
    if (R.layerMask) R.layerName = il2::FindStaticMethod(R.layerMask, "LayerToName", 1);
    if (un::E.gameObject) {
        R.goCtor = un::M(un::E.gameObject, ".ctor", std::vector<std::string>{"System.String"});
        R.goGetLayer = il2::Getter(un::E.gameObject, "layer");
        R.goSetLayer = il2::Setter(un::E.gameObject, "layer");
    }
    R.pass = un::C(kHdrp, kHdNs, "CustomPass");
    R.volume = un::C(kHdrp, kHdNs, "CustomPassVolume");
    R.drawPass = un::C(kHdrp, kHdNs, "DrawRenderersCustomPass");
    if (R.volume) {
        R.cpvInjection = un::F(R.volume, "injectionPoint");
        R.addPass = un::M(R.volume, "AddPassOfType", std::vector<std::string>{"System.Type"});
    }
    if (R.pass) R.cpEnabled = un::F(R.pass, "enabled");
    if (R.drawPass) {
        R.dpQueue = un::F(R.drawPass, "renderQueueType");
        R.dpLayer = un::F(R.drawPass, "layerMask");
        R.dpMode = un::F(R.drawPass, "overrideMode");
        R.dpMaterial = un::F(R.drawPass, "overrideMaterial");
        R.dpPassName = un::F(R.drawPass, "overrideMaterialPassName");
        R.dpDepth = un::F(R.drawPass, "overrideDepthState");
        R.dpCompare = un::F(R.drawPass, "depthCompareFunction");
        R.dpDepthWrite = un::F(R.drawPass, "depthWrite");
        R.dpStencil = un::F(R.drawPass, "overrideStencil");
        R.dpShaderPass = un::F(R.drawPass, "shaderPass");
    }
    R.injection = Enum(un::C(kHdrp, kHdNs, "CustomPassInjectionPoint"), "BeforePostProcess", 2);
    R.queueAll = Enum(R.pass ? il2::Nested(R.pass, "RenderQueueType") : nullptr, "All", 10);
    R.modeMaterial = Enum(R.drawPass ? il2::Nested(R.drawPass, "OverrideMaterialMode") : nullptr, "Material", 1);
    R.forward = Enum(R.drawPass ? il2::Nested(R.drawPass, "ShaderPass") : nullptr, "Forward", 0);
    R.always = Enum(un::C(kCore, "UnityEngine.Rendering", "CompareFunction"), "Always", 8);

    A.actors = R.mgrInstance && R.mgrInstance.isStatic && R.mgrActive && !R.mgrActive.isStatic && R.acId && R.acDead && R.actorClass;
    A.players = R.beAttached && R.beControl && ((R.trInstance && R.trEntities) || R.mpEntities);
    A.esp = (A.actors || A.players) && R.camView && R.camProj && un::E.trGetPosition;
    A.health = A.esp && A.actors && R.health && R.maxHealth && R.acStats && !R.acStats.isStatic;
    A.bodies = A.esp && A.actors && R.skinned && R.rendBounds && un::E.compGetComponentsInChildren;
    bool passFields = R.cpvInjection && R.cpEnabled && R.dpQueue && R.dpLayer && R.dpMode && R.dpMaterial && R.dpPassName && R.dpDepth &&
                      R.dpCompare && R.dpDepthWrite && R.dpStencil && R.dpShaderPass;
    A.chams = A.esp && R.skinned && R.shaderFind && R.matCtor && R.matColor && R.layerName && R.goCtor && R.goGetLayer && R.goSetLayer &&
              R.camMask && R.volume && R.drawPass && R.addPass && passFields && un::E.gameObject && un::E.goAddComponent &&
              un::E.destroy && un::E.collider && un::E.compGetComponentsInChildren;
    LOG("esp: actors %d, players %d, health %d, chams %d, bodies %d", A.actors, A.players, A.health, A.chams, A.bodies);
    if (!A.esp) {
        err = "the game's camera or characters were not found";
        return false;
    }
    return true;
}

bool Supported(const std::string& id) {
    if (id == "esp" || id == "esp_range" || id == "esp_box" || id == "esp_name" || id == "esp_distance" || id == "esp_lines")
        return A.esp;
    if (id == "esp_enemies" || id == "esp_animals" || id == "esp_companions") return A.esp && A.actors;
    if (id == "esp_list" || id.rfind("espt_", 0) == 0) return A.esp && A.actors;
    if (id == "esp_players") return A.esp && A.players;
    if (id == "esp_health") return A.health;
    if (id == "esp_chams") return A.chams;
    return false;
}

void Tick(const Ctx& c) {
    bool on = c.inWorld && !c.stopping && A.esp && c.s.On("esp");
    if (!on) {
        if (visible.load() || !tracked.empty() || !painted.empty() || ch.go.held() || ch.ready) Shutdown();
        return;
    }
    float range = std::clamp(c.s.Value("esp_range", kDefaultRange), kMinRange, kMaxRange);
    bool kinds[K_COUNT] = {A.actors && c.s.On("esp_enemies"), A.actors && c.s.On("esp_animals"), A.players && c.s.On("esp_players"),
                           A.actors && c.s.On("esp_companions")};
    bool types[kTypes];
    for (int i = 0; i < kTypes; ++i) {
        auto it = c.s.on.find(R.keys[i]);
        types[i] = it == c.s.on.end() || it->second;
    }
    bool chams = A.chams && c.s.On("esp_chams");
    Object* cam = nullptr;
    Mat4 view{}, proj{};
    Vec3 eye;
    if (!CameraView(cam, view, proj, eye)) {
        Hide();
        return;
    }
    if (c.now >= nextScan) {
        nextScan = c.now + kScanEvery;
        Scan(eye, range, kinds, types, A.health && c.s.On("esp_health"), c.now);
        Paint(chams, cam, range, kinds, c.now);
    } else if (!chams && (ch.go.held() || ch.ready || !painted.empty())) {
        StopChams();
    }
    Build(view, proj, eye, range, kinds, types, c.s);
    Publish();
}

bool Action(const std::string&, const Ctx&) { return false; }

void Release(const Ctx&) { Shutdown(); }

struct Projector {
    const View& v;
    ImVec2 size;
    static float M(const float* m, int r, int c) { return m[c * 4 + r]; }
    bool operator()(Vec3 w, ImVec2& out) const {
        const float* a = v.view;
        const float* p = v.proj;
        float vx = M(a, 0, 0) * w.x + M(a, 0, 1) * w.y + M(a, 0, 2) * w.z + M(a, 0, 3);
        float vy = M(a, 1, 0) * w.x + M(a, 1, 1) * w.y + M(a, 1, 2) * w.z + M(a, 1, 3);
        float vz = M(a, 2, 0) * w.x + M(a, 2, 1) * w.y + M(a, 2, 2) * w.z + M(a, 2, 3);
        float vw = M(a, 3, 0) * w.x + M(a, 3, 1) * w.y + M(a, 3, 2) * w.z + M(a, 3, 3);
        float cx = M(p, 0, 0) * vx + M(p, 0, 1) * vy + M(p, 0, 2) * vz + M(p, 0, 3) * vw;
        float cy = M(p, 1, 0) * vx + M(p, 1, 1) * vy + M(p, 1, 2) * vz + M(p, 1, 3) * vw;
        float cw = M(p, 3, 0) * vx + M(p, 3, 1) * vy + M(p, 3, 2) * vz + M(p, 3, 3) * vw;
        if (!(cw > 0.05f)) return false;
        float sx = (cx / cw * 0.5f + 0.5f) * size.x;
        float sy = (0.5f - cy / cw * 0.5f) * size.y;
        if (!std::isfinite(sx) || !std::isfinite(sy)) return false;
        out = ImVec2(sx, sy);
        return true;
    }
};

ImU32 KindColor(int kind, float a) {
    int alpha = (int)(255.0f * std::clamp(a, 0.0f, 1.0f));
    switch (kind) {
    case K_ANIMAL: return IM_COL32(70, 225, 95, alpha);
    case K_PLAYER: return IM_COL32(80, 150, 255, alpha);
    case K_MATE: return IM_COL32(255, 215, 50, alpha);
    default: return IM_COL32(255, 60, 60, alpha);
    }
}

void Label(ImDrawList* dl, ImFont* font, float size, ImVec2 center, bool above, const char* text) {
    if (!text || !*text) return;
    ImVec2 ts = font->CalcTextSizeA(size, FLT_MAX, 0.0f, text);
    ImVec2 p(center.x - ts.x * 0.5f, above ? center.y - ts.y : center.y);
    dl->AddText(font, size, ImVec2(p.x + 1.0f, p.y + 1.0f), IM_COL32(0, 0, 0, 210), text);
    dl->AddText(font, size, p, IM_COL32(255, 255, 255, 240), text);
}

void DrawView(float scale) {
    if (!visible.load()) return;
    std::lock_guard<std::mutex> g(viewLock);
    const View& v = shown;
    if (!v.valid || v.dots.empty()) return;
    ImVec2 size = ImGui::GetIO().DisplaySize;
    if (!(size.x > 1.0f) || !(size.y > 1.0f)) return;
    Projector proj{v, size};
    ImDrawList* dl = ImGui::GetBackgroundDrawList();
    ImFont* font = ui::T().medium ? ui::T().medium : ImGui::GetFont();
    if (!dl || !font) return;
    float s = std::clamp(scale, 0.5f, 3.0f);
    float fontSize = 13.0f * s;
    for (const Dot& d : v.dots) {
        ImVec2 c;
        if (!proj(d.c, c)) continue;
        float x0 = FLT_MAX, y0 = FLT_MAX, x1 = -FLT_MAX, y1 = -FLT_MAX;
        bool full = true;
        for (int k = 0; k < 8 && full; ++k) {
            Vec3 w{d.c.x + ((k & 1) ? d.e.x : -d.e.x), d.c.y + ((k & 2) ? d.e.y : -d.e.y), d.c.z + ((k & 4) ? d.e.z : -d.e.z)};
            ImVec2 q;
            if (!proj(w, q)) {
                full = false;
                break;
            }
            x0 = std::min(x0, q.x);
            y0 = std::min(y0, q.y);
            x1 = std::max(x1, q.x);
            y1 = std::max(y1, q.y);
        }
        if (full && (x1 - x0 > size.x * 2.0f || y1 - y0 > size.y * 2.0f)) full = false;
        if (!full) {
            x0 = c.x - 3.0f * s;
            x1 = c.x + 3.0f * s;
            y0 = c.y - 3.0f * s;
            y1 = c.y + 3.0f * s;
        }
        if (x1 < 0.0f || y1 < 0.0f || x0 > size.x || y0 > size.y) continue;
        ImU32 col = KindColor(d.kind, 1.0f);
        float thick = 1.5f * s;
        if (v.lines) {
            dl->AddLine(ImVec2(size.x * 0.5f, size.y), ImVec2((x0 + x1) * 0.5f, y1), IM_COL32(0, 0, 0, 120), thick + 1.0f);
            dl->AddLine(ImVec2(size.x * 0.5f, size.y), ImVec2((x0 + x1) * 0.5f, y1), KindColor(d.kind, 0.8f), thick);
        }
        if (v.box && full) {
            dl->AddRect(ImVec2(x0 - 1.0f, y0 - 1.0f), ImVec2(x1 + 1.0f, y1 + 1.0f), IM_COL32(0, 0, 0, 150), 0.0f, thick + 1.0f);
            dl->AddRect(ImVec2(x0, y0), ImVec2(x1, y1), col, 0.0f, thick);
        } else if (!full) {
            dl->AddCircleFilled(c, 3.0f * s, col, 12);
        }
        if (v.health && d.health >= 0.0f) {
            float h = full ? y1 - y0 : 24.0f * s;
            float top = full ? y0 : c.y - h * 0.5f;
            float bx1 = (full ? x0 : c.x - 6.0f * s) - 3.0f * s;
            float bx0 = bx1 - 3.0f * s;
            float f = std::clamp(d.health, 0.0f, 1.0f);
            dl->AddRectFilled(ImVec2(bx0 - 1.0f, top - 1.0f), ImVec2(bx1 + 1.0f, top + h + 1.0f), IM_COL32(0, 0, 0, 170));
            ImU32 hc = IM_COL32((int)(255.0f * (1.0f - f)), (int)(40.0f + 190.0f * f), 60, 235);
            dl->AddRectFilled(ImVec2(bx0, top + h * (1.0f - f)), ImVec2(bx1, top + h), hc);
        }
        if (v.name && !d.name.empty()) Label(dl, font, fontSize, ImVec2((x0 + x1) * 0.5f, y0 - 2.0f * s), true, d.name.c_str());
        if (v.dist) {
            char buf[32];
            std::snprintf(buf, sizeof(buf), "%.0f m", d.dist);
            Label(dl, font, fontSize * 0.9f, ImVec2((x0 + x1) * 0.5f, y1 + 2.0f * s), false, buf);
        }
    }
}

void ClearView() {
    visible = false;
    std::lock_guard<std::mutex> g(viewLock);
    shown = View{};
}

}

const Group& EspGroup() {
    static Group g{"ESP", &Resolve, &Supported, &Tick, &Action, &Release, nullptr};
    return g;
}

}

namespace espview {

void Draw(float scale) { sotf::DrawView(scale); }

void Clear() { sotf::ClearView(); }

}
