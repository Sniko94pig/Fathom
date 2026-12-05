#include "ingame/groups.h"
#include "ingame/gt.h"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstring>

namespace gtmove {

namespace {

using gt::Ctx;
using gt::World;
using un::Quat;
using un::Vec3;

struct Hit {
    Vec3 point, normal;
    uint32_t face = 0;
    float distance = 0.0f;
    float uv[2] = {0, 0};
    int collider = 0;
};
static_assert(sizeof(Hit) == 44, "RaycastHit layout");

struct Bounds {
    Vec3 center, extents;
};

struct Ray {
    Vec3 origin, dir;
};

struct Motion {
    Vec3 v;
    bool set = false;
    void Put(Vec3 nv) {
        if (!un::Finite(nv)) return;
        v = nv;
        set = true;
    }
};

struct Touches {
    bool on[2] = {false, false};
    Hit hit[2];
    bool Any() const { return on[0] || on[1]; }
};

const char* const kIds[] = {"fly", "jetpack", "platforms", "wall_climb", "auto_branch", "no_slip", "long_arms", "player_speed", "legit_speed", "jump_power"};
const int kHeader = (int)(2 * sizeof(void*));

un::Fd jumpMult("GorillaLocomotion.GTPlayer", "_jumpMultiplier");
un::Fd jumpLimit("GorillaLocomotion.GTPlayer", "maxJumpSpeed");
un::Fd slideFactor("GorillaLocomotion.GTPlayer", "defaultSlideFactor");
un::Fd iceLimit("GorillaLocomotion.GTPlayer", "iceThreshold");
un::Fd frozenFlag("GorillaLocomotion.GTPlayer", "<IsFrozen>k__BackingField");
un::Fd unstick("GorillaLocomotion.GTPlayer", "unStickDistance");
un::Fd walkLayers("GorillaLocomotion.GTPlayer", "locomotionEnabledLayers");
un::Fd matDatas("GorillaLocomotion.GTPlayer", "materialDatasSO");
un::Fd soDatas("GorillaTag.MaterialDatasSO", "datas");
un::Fd matOverride("GorillaLocomotion.GTPlayer/MaterialData", "overrideSlidePercent");
un::Fd matSlide("GorillaLocomotion.GTPlayer/MaterialData", "slidePercent");
un::Fd surfaceSlide("GorillaSurfaceOverride", "slidePercentageOverride");
un::Fn touching("GorillaLocomotion.GTPlayer", "IsHandTouching", 1);
un::Fn touchHit("GorillaLocomotion.GTPlayer", "GetTouchHitInfo", 1);
un::Fn getHandOffset("GorillaLocomotion.GTPlayer", "GetHandOffset", 1);
un::Fn getHandRot("GorillaLocomotion.GTPlayer", "GetHandRotOffset", 1);
un::Fn setHandOffsets("GorillaLocomotion.GTPlayer", "SetHandOffsets", 3);
un::Fn armGet("GorillaLocomotion.GTPlayer", "get_MaxArmLengthAllowed", 0);
un::Fn armSet("GorillaLocomotion.GTPlayer", "set_MaxArmLengthAllowed", 1);
un::Fn controller("GorillaLocomotion.GTPlayer", "GetControllerTransform", 1);
un::Fn gravityGet("GorillaLocomotion.GTPlayerTransform", "get_IgnoreGravityForce", 0);
un::Fn gravitySet("GorillaLocomotion.GTPlayerTransform", "set_IgnoreGravityForce", 1);
un::Fn setVelocity("UnityEngine.Rigidbody", "set_linearVelocity", 1);
un::Fn modeActive("GorillaGameModes.GameMode", "get_ActiveGameMode", 0);
un::Fd fastLimit("GorillaGameManager", "fastJumpLimit");
un::Fd fastMult("GorillaGameManager", "fastJumpMultiplier");
un::Fn primitive("UnityEngine.GameObject", "CreatePrimitive", 1);
un::Fn overlap("UnityEngine.Physics", "OverlapSphere", {"UnityEngine.Vector3", "System.Single", "System.Int32", "UnityEngine.QueryTriggerInteraction"});
un::Fn raycast("UnityEngine.Physics", "Raycast",
               {"UnityEngine.Vector3", "UnityEngine.Vector3", "UnityEngine.RaycastHit&", "System.Single", "System.Int32", "UnityEngine.QueryTriggerInteraction"});
un::Fn colliderBounds("UnityEngine.Collider", "get_bounds", 0);
un::Fn closestPoint("UnityEngine.Collider", "ClosestPoint", 1);
un::Fn colliderRay("UnityEngine.Collider", "Raycast", {"UnityEngine.Ray", "UnityEngine.RaycastHit&", "System.Single"});
un::Fn meshConvex("UnityEngine.MeshCollider", "get_convex", 0);
un::Fn hitCollider("UnityEngine.RaycastHit", "get_collider", 0);
un::Fn blockCtor("UnityEngine.MaterialPropertyBlock", ".ctor", 0);
un::Fn blockColor("UnityEngine.MaterialPropertyBlock", "SetColor", {"System.String", "UnityEngine.Color"});
un::Fn rendererBlock("UnityEngine.Renderer", "SetPropertyBlock", {"UnityEngine.MaterialPropertyBlock"});
un::Fn rendererShadows("UnityEngine.Renderer", "set_shadowCastingMode", 1);
un::Fn setFlags("UnityEngine.Object", "set_hideFlags", 1);

struct FlyState {
    bool active = false;
    bool gravityWas = false;
} fly;

float jetRamp = 0.0f;

struct Platform {
    un::Hold go;
    bool held = false;
};
Platform platforms[2];

struct ClimbHand {
    bool wall = false;
    bool boosted = true;
    float since = 0.0f;
    Vec3 normal;
};
ClimbHand climb[2];
gt::Scaled unstickState;

struct BranchState {
    bool have = false;
    int target = 0;
    int previous = 0;
    Vec3 point;
    float scanIn = 0.0f;
    float hold = 0.0f;
    float lost = 0.0f;
    bool armed = false;
    float armedFor = 0.0f;
    bool waitRelease = false;
} branch;

struct ColliderKinds {
    bool tried = false;
    mono::Class* box = nullptr;
    mono::Class* sphere = nullptr;
    mono::Class* capsule = nullptr;
    mono::Class* mesh = nullptr;
} kinds;

struct DataEdit {
    int index = 0;
    float was = 0.0f, wrote = 0.0f;
};

struct SurfaceEdit {
    un::Hold obj;
    float was = 0.0f, wrote = 0.0f;
};

struct SlipState {
    un::Hold list;
    std::vector<DataEdit> data;
    std::vector<SurfaceEdit> surfaces;
    int lastCollider[2] = {0, 0};
    float rescan = 0.0f;
    int elemSize = -1;
} slip;

gt::Scaled iceState, multState, limitState;

struct Arms {
    bool on = false;
    float k = 1.0f;
    float baseMax = 1.0f;
    float writtenMax = -1.0f;
    Vec3 base[2];
    Quat baseRot[2];
    Vec3 written[2];
} arms;

float Clamp01(float v) { return std::clamp(v, 0.0f, 1.0f); }
float Ease(float dt, float speed) { return 1.0f - std::exp(-speed * std::max(dt, 0.0f)); }

Vec3 Flat(Vec3 v) { return un::Norm(Vec3{v.x, 0.0f, v.z}); }

Vec3 ClampLen(Vec3 v, float most) {
    float l = un::Len(v);
    return l > most && l > 1e-5f ? un::Mul(v, most / l) : v;
}

void SetVel(const World& w, Vec3 v) {
    if (!w.rb || !un::Finite(v)) return;
    setVelocity.Call(w.rb, {&v});
}

bool Touching(const World& w, bool left) {
    uint8_t l = left ? 1 : 0;
    return w.player && touching.Bool(w.player, {&l});
}

Hit TouchInfo(const World& w, bool left) {
    uint8_t l = left ? 1 : 0;
    Hit h;
    if (!w.player || !touchHit.ok()) return h;
    bool ok = false;
    mono::Object* r = touchHit.Call(w.player, {&l}, &ok);
    return ok ? mono::Result<Hit>(r, h) : h;
}

Touches ReadTouches(const World& w) {
    Touches t;
    for (int i = 0; i < 2; ++i) {
        t.on[i] = Touching(w, i == 0);
        if (t.on[i]) t.hit[i] = TouchInfo(w, i == 0);
    }
    return t;
}

int WalkMask(const World& w) {
    int m = w.player ? walkLayers.Get<int>(w.player, 0) : 0;
    return m ? m : 0x0C000201;
}

void Gravity(bool ignore) {
    uint8_t v = ignore ? 1 : 0;
    gravitySet.Call(nullptr, {&v});
}

void FlyTick(const Ctx& c, const World& w, Motion& m) {
    bool want = !c.stopping && c.on("fly") && w.ready && w.rb && w.rSecondary;
    if (want) {
        if (!fly.active) {
            fly.gravityWas = gravityGet.Bool(nullptr);
            fly.active = true;
        }
        Gravity(true);
        Vec3 target = un::Mul(w.right.aim, 8.5f * w.scale);
        m.Put(un::Lerp(m.v, target, Ease(c.dt, 9.0f)));
    } else if (fly.active) {
        fly.active = false;
        Gravity(fly.gravityWas);
    }
}

void JetTick(const Ctx& c, const World& w, Motion& m) {
    float trig = 0.0f;
    if (!c.stopping && c.on("jetpack") && w.ready && w.rb && !fly.active) {
        trig = w.lTrigger;
        if (!c.handBusy) trig = std::max(trig, w.rTrigger);
    }
    bool firing = trig > 0.2f;
    jetRamp = firing ? std::min(1.0f, jetRamp + c.dt / 0.35f) : 0.0f;
    if (!firing) return;
    float s = w.scale;
    float power = jetRamp * jetRamp * (3.0f - 2.0f * jetRamp) * Clamp01((trig - 0.2f) / 0.6f);
    Vec3 fwd = Flat(un::Rotate(w.headRot, {0, 0, 1}));
    Vec3 accel = un::Add(Vec3{0.0f, 17.0f, 0.0f}, un::Mul(fwd, 7.0f));
    Vec3 v = un::Add(m.v, un::Mul(accel, power * c.dt * s));
    v = ClampLen(v, std::max(13.0f * s, un::Len(m.v)));
    if (v.y > 9.0f * s && v.y > m.v.y) v.y = std::max(m.v.y, 9.0f * s);
    m.Put(v);
}

void Paint(mono::Object* go) {
    mono::Class* rc = un::Cls("UnityEngine.Renderer");
    mono::Class* bc = un::Cls("UnityEngine.MaterialPropertyBlock");
    mono::Object* r = rc ? un::GetComponent(go, rc) : nullptr;
    if (!r || !bc) return;
    int off = 0;
    rendererShadows.Call(r, {&off});
    mono::Object* block = mono::New(bc);
    bool ok = false;
    if (block) blockCtor.Call(block, {}, &ok);
    if (!ok) return;
    un::Color col{0.86f, 0.16f, 0.22f, 1.0f};
    blockColor.Call(block, {un::Str("_BaseColor"), &col});
    blockColor.Call(block, {un::Str("_Color"), &col});
    rendererBlock.Call(r, {block});
}

void DropPlatform(Platform& p) {
    un::Destroy(p.go.get());
    p.go.reset();
    p.held = false;
}

void PlatformTick(const Ctx& c, const World& w) {
    bool on = !c.stopping && c.on("platforms") && w.ready;
    for (int i = 0; i < 2; ++i) {
        Platform& p = platforms[i];
        const gt::Hand& h = i == 0 ? w.left : w.right;
        float grip = i == 0 ? w.lGrip : w.rGrip;
        bool want = on && h.valid && (p.held ? grip > 0.4f : grip > 0.6f);
        if (want && !p.held) {
            int cube = 3;
            mono::Object* go = primitive.Call(nullptr, {&cube});
            if (!un::Alive(go)) continue;
            int flags = 52;
            setFlags.Call(go, {&flags});
            int mask = WalkMask(w);
            int layer = 0;
            if (!(mask & 1))
                for (int l = 0; l < 32; ++l)
                    if (mask & (1 << l)) {
                        layer = l;
                        break;
                    }
            un::SetLayer(go, layer);
            float s = w.scale;
            un::SetLocalScale(go, {0.28f * s, 0.025f * s, 0.28f * s});
            Vec3 pos = un::Sub(h.pos, Vec3{0.0f, 0.0625f * s, 0.0f});
            Vec3 fwd = Flat(un::Rotate(w.headRot, {0, 0, 1}));
            if (un::Len(fwd) < 0.5f) fwd = {0, 0, 1};
            un::SetPosition(go, pos);
            un::SetRotation(go, un::LookRotation(fwd, {0, 1, 0}));
            Paint(go);
            p.go.set(go);
            p.held = true;
        } else if (!want && p.held) {
            DropPlatform(p);
        } else if (p.held && !un::Alive(p.go.get())) {
            p.go.reset();
            p.held = false;
        }
    }
}

void ClimbTick(const Ctx& c, const World& w, const Touches& t, Motion& m) {
    bool on = !c.stopping && c.on("wall_climb") && w.ready && w.rb && !fly.active;
    gt::Scale(on ? w.player : nullptr, unstick, 1.35f, unstickState);
    if (!on) {
        for (ClimbHand& h : climb) h = ClimbHand{};
        return;
    }
    float s = w.scale;
    Vec3 v = m.v;
    bool fire = false, away = false;
    for (int i = 0; i < 2; ++i) {
        ClimbHand& ch = climb[i];
        Vec3 n = t.hit[i].normal;
        if (t.on[i] && std::fabs(n.y) < 0.65f && un::Len(n) > 0.5f) {
            ch.wall = true;
            ch.boosted = false;
            ch.since = 0.0f;
            ch.normal = n;
            continue;
        }
        if (!ch.wall) continue;
        ch.since += c.dt;
        if (!ch.boosted && !t.Any() && ch.since < 0.25f) {
            fire = true;
            if (v.y > 0.0f || un::Dot(v, ch.normal) > 0.0f) away = true;
            ch.boosted = true;
        }
        if (ch.since > 0.3f) ch.wall = false;
    }
    float speed = un::Len(v);
    if (fire && away && speed > 1.0f * s) m.Put(ClampLen(un::Mul(v, 1.2f), std::max(speed, 9.0f * s)));
}

bool Lower(std::string s, const char* what) {
    for (char& ch : s) ch = (char)std::tolower((unsigned char)ch);
    return s.find(what) != std::string::npos;
}

bool BranchLike(mono::Object* col, const Bounds& b) {
    float e[3] = {b.extents.x, b.extents.y, b.extents.z};
    std::sort(e, e + 3);
    if (e[2] > 9.0f || e[2] < 0.35f) return false;
    std::string name = un::Name(col);
    if (Lower(name, "branch") || Lower(name, "limb")) return true;
    if (Lower(name, "floor") || Lower(name, "ground") || Lower(name, "wall") || Lower(name, "trunk")) return false;
    return e[0] < 0.45f && e[1] < 0.9f && e[2] > 0.8f;
}

void Kinds() {
    if (kinds.tried) return;
    kinds.tried = true;
    kinds.box = un::Cls("UnityEngine.BoxCollider");
    kinds.sphere = un::Cls("UnityEngine.SphereCollider");
    kinds.capsule = un::Cls("UnityEngine.CapsuleCollider");
    kinds.mesh = un::Cls("UnityEngine.MeshCollider");
}

bool ClosestWorks(mono::Object* col) {
    Kinds();
    if ((kinds.box && un::IsA(col, kinds.box)) || (kinds.sphere && un::IsA(col, kinds.sphere)) || (kinds.capsule && un::IsA(col, kinds.capsule)))
        return true;
    return kinds.mesh && un::IsA(col, kinds.mesh) && meshConvex.Bool(col);
}

Vec3 InBox(Vec3 p, const Bounds& b) {
    return {std::clamp(p.x, b.center.x - b.extents.x, b.center.x + b.extents.x), std::clamp(p.y, b.center.y - b.extents.y, b.center.y + b.extents.y),
            std::clamp(p.z, b.center.z - b.extents.z, b.center.z + b.extents.z)};
}

bool SurfacePoint(const World& w, mono::Object* col, const Bounds& b, Vec3 probe, Vec3& out) {
    if (closestPoint.ok() && ClosestWorks(col)) {
        out = closestPoint.Val<Vec3>(col, {&probe});
        return un::Finite(out);
    }
    if (!colliderRay.ok()) return false;
    Vec3 aims[2] = {InBox(probe, b), b.center};
    for (Vec3 aim : aims) {
        Vec3 d = un::Sub(aim, w.headPos);
        float len = un::Len(d);
        if (len < 1e-3f) continue;
        Ray r{w.headPos, un::Mul(d, 1.0f / len)};
        Hit h;
        float range = len + 2.0f * un::Len(b.extents);
        bool ok = false;
        mono::Object* res = colliderRay.Call(col, {&r, &h, &range}, &ok);
        if (ok && mono::Result<uint8_t>(res) != 0 && un::Finite(h.point)) {
            out = h.point;
            return true;
        }
    }
    return false;
}

float Ground(const World& w, Vec3 from, int ignore) {
    Vec3 down{0, -1, 0};
    int mask = WalkMask(w);
    int trig = 1;
    float top = from.y;
    for (int k = 0; k < 3; ++k) {
        Hit h;
        float range = 30.0f;
        bool ok = false;
        mono::Object* r = raycast.Call(nullptr, {&from, &down, &h, &range, &mask, &trig}, &ok);
        if (!ok || mono::Result<uint8_t>(r) == 0) return 1e9f;
        if (h.collider != ignore) return top - h.point.y;
        from = un::Sub(h.point, Vec3{0.0f, 0.02f, 0.0f});
    }
    return 1e9f;
}

void Scan(const World& w) {
    branch.have = false;
    Vec3 dir = Flat(w.velocity);
    if (un::Len(dir) < 0.5f || un::Len(w.velocity) < 1.0f * w.scale) dir = Flat(un::Rotate(w.headRot, {0, 0, 1}));
    if (un::Len(dir) < 0.5f) return;
    float s = w.scale;
    Vec3 center = un::Add(w.headPos, un::Mul(dir, 3.0f * s));
    float radius = 4.0f * s;
    int mask = WalkMask(w);
    int ignore = 1;
    bool ok = false;
    mono::Object* arr = overlap.Call(nullptr, {&center, &radius, &mask, &ignore}, &ok);
    if (!ok || !arr) return;
    std::vector<mono::Object*> cols = un::ArrayItems(arr);
    Vec3 probe = un::Add(w.headPos, un::Mul(dir, 2.5f * s));
    float best = -1e9f;
    int checked = 0;
    for (mono::Object* col : cols) {
        if (!un::Alive(col) || ++checked > 64) continue;
        Bounds b = colliderBounds.Val<Bounds>(col);
        if (!BranchLike(col, b)) continue;
        int id = un::InstanceId(col);
        if (id == branch.previous) continue;
        Vec3 p;
        if (!SurfacePoint(w, col, b, probe, p)) continue;
        Vec3 d = un::Sub(p, w.headPos);
        float dist = un::Len(d);
        if (dist < 1.2f * s || dist > 6.0f * s) continue;
        if (p.y < w.headPos.y - 2.5f * s || p.y > w.headPos.y + 2.0f * s) continue;
        float ahead = un::Dot(Flat(d), dir);
        if (ahead < 0.2f) continue;
        if (Ground(w, un::Sub(p, Vec3{0.0f, 0.05f * s, 0.0f}), id) < 1.5f * s) continue;
        float score = ahead * 2.0f - std::fabs(dist - 3.0f * s) * 0.5f - std::fabs(p.y - w.headPos.y) * 0.4f;
        if (score > best) {
            best = score;
            branch.have = true;
            branch.target = id;
            branch.point = p;
        }
    }
}

Vec3 Launch(const World& w, Vec3 to) {
    float s = w.scale;
    Vec3 d = un::Sub(to, w.headPos);
    float horiz = std::sqrt(d.x * d.x + d.z * d.z);
    float t = std::clamp(horiz / (5.5f * s), 0.35f, 1.0f);
    float g = 9.81f * s;
    Vec3 v{d.x / t, d.y / t + 0.5f * g * t, d.z / t};
    return ClampLen(v, 9.0f * s);
}

Vec3 AimPoint(const World& w) {
    float s = w.scale;
    Vec3 toMe = Flat(un::Sub(w.headPos, branch.point));
    return un::Add(un::Add(branch.point, Vec3{0.0f, 0.3f * s, 0.0f}), un::Mul(toMe, 0.3f * s));
}

void BranchTick(const Ctx& c, const World& w, const Touches& t, Motion& m) {
    bool on = !c.stopping && c.on("auto_branch") && w.ready && w.rb && !fly.active;
    if (!on) {
        branch = BranchState{};
        return;
    }
    bool any = t.Any();
    if (branch.armed) {
        branch.armedFor += c.dt;
        if (!any) {
            branch.armed = false;
            if (branch.have) m.Put(Launch(w, AimPoint(w)));
        } else if (branch.armedFor > 0.6f) {
            branch.armed = false;
            branch.waitRelease = true;
        }
        return;
    }
    if (branch.waitRelease) {
        if (any) return;
        branch.waitRelease = false;
    }
    bool onTarget = branch.have && ((t.on[0] && t.hit[0].collider == branch.target) || (t.on[1] && t.hit[1].collider == branch.target));
    if (onTarget) {
        branch.hold += c.dt;
        if (branch.hold < 0.12f) return;
        branch.previous = branch.target;
        branch.hold = 0.0f;
        branch.lost = 0.0f;
        Scan(w);
        branch.scanIn = 0.3f;
        if (branch.have) {
            branch.armed = true;
            branch.armedFor = 0.0f;
        }
        return;
    }
    branch.hold = 0.0f;
    branch.scanIn -= c.dt;
    if (branch.scanIn <= 0.0f) {
        branch.scanIn = 0.3f;
        int keep = branch.target;
        Vec3 keepPoint = branch.point;
        bool had = branch.have;
        Scan(w);
        if (!branch.have && had) {
            branch.lost += 0.3f;
            if (branch.lost < 0.9f) {
                branch.have = true;
                branch.target = keep;
                branch.point = keepPoint;
            }
        } else {
            branch.lost = 0.0f;
        }
    }
    if (!branch.have || any) return;
    m.Put(un::Lerp(m.v, Launch(w, AimPoint(w)), Ease(c.dt, 2.5f)));
}

mono::Object* MaterialList(mono::Object* player) {
    if (!player || !matDatas.ok() || !soDatas.ok()) return nullptr;
    mono::Object* so = matDatas.Ref(player);
    if (!un::Alive(so)) return nullptr;
    return soDatas.Ref(so);
}

char* ListData(mono::Object* list, int elemSize, int& count) {
    count = 0;
    if (!list || elemSize <= 0) return nullptr;
    mono::Class* c = mono::ClassOf(list);
    mono::Field* items = mono::FindField(c, "_items");
    mono::Field* size = mono::FindField(c, "_size");
    if (!items || !size) return nullptr;
    mono::Object* arr = mono::Get<mono::Object*>(list, mono::Offset(items));
    int n = mono::Get<int>(list, mono::Offset(size));
    size_t len = mono::Length(arr);
    if (!arr || n <= 0) return nullptr;
    count = (int)std::min<size_t>((size_t)n, len);
    return (char*)mono::Data(arr, elemSize);
}

bool DataReady() {
    if (slip.elemSize < 0) {
        slip.elemSize = 0;
        if (matOverride.ok() && matSlide.ok() && matOverride.size == 1 && matSlide.size == 4) {
            mono::Class* mc = un::Cls("GorillaLocomotion.GTPlayer/MaterialData");
            int n = mc ? mono::ClassSize(mc) : 0;
            int need = std::max(matOverride.off - kHeader + 1, matSlide.off - kHeader + 4);
            if (n >= need && matOverride.off >= kHeader && matSlide.off >= kHeader) slip.elemSize = n;
        }
    }
    return slip.elemSize > 0;
}

void RestoreData() {
    mono::Object* list = slip.list.get();
    int count = 0;
    char* base = DataReady() ? ListData(list, slip.elemSize, count) : nullptr;
    if (base) {
        for (const DataEdit& e : slip.data) {
            if (e.index >= count) continue;
            float* v = (float*)(base + (size_t)e.index * slip.elemSize + (matSlide.off - kHeader));
            if (*v == e.wrote) *v = e.was;
        }
    }
    slip.data.clear();
    slip.list.reset();
}

void RestoreSurfaces() {
    for (SurfaceEdit& e : slip.surfaces) {
        mono::Object* o = e.obj.get();
        if (un::Alive(o) && surfaceSlide.Get<float>(o, e.wrote) == e.wrote) surfaceSlide.Set<float>(o, e.was);
    }
    slip.surfaces.clear();
    slip.lastCollider[0] = slip.lastCollider[1] = 0;
}

void LowerData(mono::Object* player, float target) {
    mono::Object* list = MaterialList(player);
    if (list != slip.list.get()) {
        RestoreData();
        if (list) slip.list.set(list);
    }
    int count = 0;
    char* base = list && DataReady() ? ListData(list, slip.elemSize, count) : nullptr;
    if (!base) return;
    for (int i = 0; i < count; ++i) {
        char* e = base + (size_t)i * slip.elemSize;
        if (*(uint8_t*)(e + (matOverride.off - kHeader)) == 0) continue;
        float* v = (float*)(e + (matSlide.off - kHeader));
        if (!std::isfinite(*v) || *v <= target) continue;
        DataEdit* edit = nullptr;
        for (DataEdit& d : slip.data)
            if (d.index == i) {
                edit = &d;
                break;
            }
        if (!edit) {
            slip.data.push_back({i, *v, target});
            edit = &slip.data.back();
        } else if (*v != edit->wrote) {
            edit->was = *v;
        }
        edit->wrote = target;
        *v = target;
    }
}

void LowerSurface(const Touches& t, float target) {
    static mono::Class* overrideClass = un::Cls("GorillaSurfaceOverride");
    if (!overrideClass || !surfaceSlide.ok() || !hitCollider.ok()) return;
    for (int i = 0; i < 2; ++i) {
        if (!t.on[i] || t.hit[i].collider == 0 || t.hit[i].collider == slip.lastCollider[i]) continue;
        slip.lastCollider[i] = t.hit[i].collider;
        Hit h = t.hit[i];
        mono::Object* col = hitCollider.Call(&h);
        mono::Object* so = un::Alive(col) ? un::GetComponent(col, overrideClass) : nullptr;
        if (!so) continue;
        float cur = surfaceSlide.Get<float>(so, -1.0f);
        if (!std::isfinite(cur) || cur <= target) continue;
        bool known = false;
        for (SurfaceEdit& e : slip.surfaces)
            if (e.obj.get() == so) known = true;
        if (known || slip.surfaces.size() >= 256) continue;
        SurfaceEdit e;
        e.obj.set(so);
        e.was = cur;
        e.wrote = target;
        surfaceSlide.Set<float>(so, target);
        slip.surfaces.push_back(std::move(e));
    }
}

void NoSlipTick(const Ctx& c, const World& w, const Touches& t) {
    bool frozen = w.player && frozenFlag.Get<uint8_t>(w.player) != 0;
    bool on = !c.stopping && c.on("no_slip") && w.ready && !frozen;
    gt::Force(w.player, iceLimit, 2.0f, on, iceState);
    if (!on) {
        if (slip.list.held() || !slip.data.empty()) RestoreData();
        if (!slip.surfaces.empty()) RestoreSurfaces();
        slip.rescan = 0.0f;
        return;
    }
    float target = slideFactor.Get<float>(w.player, 0.03f);
    if (!std::isfinite(target) || target < 0.0f || target > 0.2f) target = 0.03f;
    slip.rescan -= c.dt;
    if (slip.rescan <= 0.0f) {
        slip.rescan = 2.0f;
        LowerData(w.player, target);
    }
    LowerSurface(t, target);
}

bool Near(Vec3 a, Vec3 b) { return un::Dist(a, b) < 1e-4f; }

void ArmsRestore(const World& w) {
    if (!arms.on) return;
    mono::Object* p = w.player;
    if (un::Alive(p)) {
        for (int i = 0; i < 2; ++i) {
            uint8_t left = i == 0 ? 1 : 0;
            setHandOffsets.Call(p, {&left, &arms.base[i], &arms.baseRot[i]});
        }
        float cur = armGet.Val<float>(p, {}, arms.baseMax);
        if (std::fabs(cur - arms.writtenMax) < 1e-4f) armSet.Call(p, {&arms.baseMax});
    }
    arms.on = false;
    arms.k = 1.0f;
}

void ArmsTick(const Ctx& c, const World& w) {
    bool want = !c.stopping && c.on("long_arms") && w.ready;
    mono::Object* p = w.player;
    if (c.stopping || !un::Alive(p)) {
        ArmsRestore(w);
        return;
    }
    float target = want ? 1.35f : 1.0f;
    arms.k += (target - arms.k) * Ease(c.dt, 6.0f);
    if (!arms.on && !want) {
        arms.k = 1.0f;
        return;
    }
    if (!arms.on) {
        for (int i = 0; i < 2; ++i) {
            uint8_t left = i == 0 ? 1 : 0;
            arms.base[i] = getHandOffset.Val<Vec3>(p, {&left});
            arms.baseRot[i] = getHandRot.Val<Quat>(p, {&left}, Quat{});
            arms.written[i] = arms.base[i];
        }
        arms.baseMax = armGet.Val<float>(p, {}, 1.0f);
        arms.writtenMax = std::max(arms.baseMax, 1.6f);
        armSet.Call(p, {&arms.writtenMax});
        arms.on = true;
        arms.k = 1.0f;
    }
    float s = w.scale;
    for (int i = 0; i < 2; ++i) {
        uint8_t left = i == 0 ? 1 : 0;
        Vec3 cur = getHandOffset.Val<Vec3>(p, {&left});
        if (!Near(cur, arms.written[i])) {
            arms.base[i] = cur;
            arms.baseRot[i] = getHandRot.Val<Quat>(p, {&left}, Quat{});
        }
        mono::Object* ctl = controller.Call(p, {&left});
        if (!un::Alive(ctl)) continue;
        Vec3 cpos = un::Position(ctl);
        Quat crot = un::Rotation(ctl);
        Vec3 hand = un::Add(cpos, un::Mul(un::Rotate(crot, arms.base[i]), s));
        Vec3 ext = un::Mul(un::Sub(hand, w.headPos), arms.k - 1.0f);
        Vec3 off = un::Add(arms.base[i], un::Mul(un::Rotate(un::Inverse(crot), ext), 1.0f / s));
        if (!un::Finite(off)) continue;
        setHandOffsets.Call(p, {&left, &off, &arms.baseRot[i]});
        arms.written[i] = off;
    }
    if (!want && std::fabs(arms.k - 1.0f) < 0.01f) ArmsRestore(w);
}

void Boost(mono::Object* p, un::Fd& f, float mult, bool legit, float fast, gt::Scaled& s) {
    if (!p || !f.ok() || !(fast > 0.01f)) {
        gt::Scale(nullptr, f, 1.0f, s);
        return;
    }
    float cur = f.Get<float>(p);
    bool ours = s.obj.held() && s.obj.get() == p && cur == s.written;
    float base = ours ? s.base : cur;
    if (!(base > 0.01f) || !std::isfinite(base)) {
        gt::Scale(p, f, 1.0f, s);
        return;
    }
    float m = mult;
    if (legit && fast > base) m *= fast / base;
    m = std::min(m, std::max(1.0f, 1.9f * fast / base));
    gt::Scale(p, f, m, s);
}

void SpeedTick(const Ctx& c, const World& w) {
    bool live = !c.stopping && w.ready;
    float speed = live ? std::clamp(c.value("player_speed", 1.0f), 1.0f, 3.0f) : 1.0f;
    float push = live ? std::clamp(c.value("jump_power", 1.0f), 1.0f, 3.0f) : 1.0f;
    bool legit = live && c.on("legit_speed");
    float fm = 0.0f, fl = 0.0f;
    bool want = live && (speed > 1.0f + 1e-4f || push > 1.0f + 1e-4f || legit);
    mono::Object* game = want ? modeActive.Call(nullptr) : nullptr;
    if (un::Alive(game)) {
        float a = fastMult.Get<float>(game, 0.0f), b = fastLimit.Get<float>(game, 0.0f);
        if (a > 0.5f && a < 10.0f) fm = a;
        if (b > 1.0f && b < 60.0f) fl = b;
    }
    mono::Object* p = want ? w.player : nullptr;
    Boost(p, jumpMult, push * speed, legit, fm, multState);
    Boost(p, jumpLimit, speed, legit, fl, limitState);
}

bool Has(const std::string& id) {
    for (const char* k : kIds)
        if (id == k) return true;
    return false;
}

}

bool Resolve() { return touching.ok() && setVelocity.ok(); }

bool Supported(const std::string& id) {
    if (!Has(id)) return false;
    if (id == "fly") return gravitySet.ok() && gravityGet.ok() && setVelocity.ok();
    if (id == "jetpack") return setVelocity.ok();
    if (id == "platforms") return primitive.ok();
    if (id == "wall_climb") return touchHit.ok() && touching.ok();
    if (id == "auto_branch")
        return overlap.ok() && colliderBounds.ok() && touchHit.ok() && raycast.ok() && (colliderRay.ok() || (closestPoint.ok() && meshConvex.ok()));
    if (id == "no_slip") return iceLimit.ok() && slideFactor.ok() && touchHit.ok();
    if (id == "long_arms") return setHandOffsets.ok() && getHandOffset.ok() && getHandRot.ok() && controller.ok() && armSet.ok() && armGet.ok();
    if (id == "player_speed") return jumpLimit.ok() && jumpMult.ok() && modeActive.ok() && fastLimit.ok() && fastMult.ok();
    if (id == "jump_power") return jumpMult.ok() && modeActive.ok() && fastMult.ok();
    if (id == "legit_speed") return jumpLimit.ok() && jumpMult.ok() && modeActive.ok() && fastLimit.ok() && fastMult.ok();
    return false;
}

void Tick(const Ctx& c) {
    if (!c.w) return;
    const World& w = *c.w;
    if (!w.ready) return;
    bool needTouch = !c.stopping && (c.on("wall_climb") || c.on("auto_branch") || c.on("no_slip"));
    Touches t = needTouch ? ReadTouches(w) : Touches{};
    Motion m{w.velocity};
    FlyTick(c, w, m);
    JetTick(c, w, m);
    PlatformTick(c, w);
    ClimbTick(c, w, t, m);
    BranchTick(c, w, t, m);
    if (m.set) SetVel(w, m.v);
    NoSlipTick(c, w, t);
    ArmsTick(c, w);
    SpeedTick(c, w);
}

void Release(const Ctx& c) {
    World none;
    const World& w = c.w ? *c.w : none;
    if (fly.active) {
        fly.active = false;
        Gravity(fly.gravityWas);
    }
    jetRamp = 0.0f;
    for (Platform& p : platforms) DropPlatform(p);
    gt::Unscale(unstickState, unstick);
    for (ClimbHand& h : climb) h = ClimbHand{};
    branch = BranchState{};
    gt::Force(nullptr, iceLimit, 2.0f, false, iceState);
    RestoreData();
    RestoreSurfaces();
    ArmsRestore(w);
    gt::Unscale(multState, jumpMult);
    gt::Unscale(limitState, jumpLimit);
}

void Action(const std::string&, const std::vector<std::string>&, const Ctx&) {}

std::string Result(const std::string&, const std::vector<std::string>&) { return {}; }

}
