#include "game/hooks.h"
#include "game/internal.h"
#include "game/native.h"
#include "imgui.h"
#include "ingame/log.h"
#include "ingame/overlay.h"
#include <algorithm>
#include <atomic>
#include <cmath>
#include <mutex>

namespace cp {

namespace {

bool FeatureOn(core::Model& m, const char* id) {
    core::Feature* f = m.find(id);
    return f && f->on && f->available;
}

struct Ids {
    bool ready = false;
    std::vector<uint8_t> position, forward, range, attack, attackData;
};

struct Target {
    red::Value handle;
    V3 head;
    bool valid = false;
    bool walls = false;
};

Ids ids;
std::mutex lock;
Target& cur = *new Target;
std::atomic<bool> gOn{false};
std::atomic<void*> gPlayer{nullptr};
std::atomic<void*> gWeapon{nullptr};
std::atomic<int> redirected{0};
native::Hook instHook{"GetInstigator"};
double lastLog = 0;
void* lastTarget = nullptr;

std::vector<uint8_t> IdBytes(void* def, const char* field) {
    void* type = red::FieldType(def, field);
    void* p = red::Field(def, field);
    uint32_t n = red::SizeOf(type);
    if (!p || n == 0 || n > 64) return {};
    return std::vector<uint8_t>((uint8_t*)p, (uint8_t*)p + n);
}

bool LoadIds() {
    if (ids.ready) return true;
    red::Value defs = red::CallV(G("GetAllBlackboardDefs", 0), nullptr, {});
    void* d = defs.Object();
    void* field = d ? red::Field(d, "EffectSharedData") : nullptr;
    void* def = field ? *(void**)field : nullptr;
    if (!def) return false;
    ids.position = IdBytes(def, "position");
    ids.forward = IdBytes(def, "forward");
    ids.range = IdBytes(def, "range");
    ids.attack = IdBytes(def, "attack");
    ids.attackData = IdBytes(def, "attackData");
    ids.ready = !ids.position.empty() && !ids.forward.empty() && !ids.range.empty() && !ids.attack.empty() && !ids.attackData.empty();
    if (!ids.ready) LOG("silent aim: effect data ids missing");
    return ids.ready;
}

red::Arg IdArg(const std::vector<uint8_t>& b) { return red::R(b.data(), (uint32_t)b.size()); }

void* VariantObject(const red::Value& v) {
    if (!v.valid() || v.size() < 16) return nullptr;
    uintptr_t tp = *(uintptr_t*)v.data();
    void* type = (void*)(tp & ~(uintptr_t)1);
    if (!type) return nullptr;
    red::Kind k = red::KindOf(type);
    if (k != red::Kind::Handle && k != red::Kind::WeakHandle) return nullptr;
    void* data = (tp & 1) ? (uint8_t*)v.data() + 8 : *(void**)((uint8_t*)v.data() + 8);
    if (!data || !red::Readable(data, 8)) return nullptr;
    return *(void**)data;
}

bool HeadOf(void* target, V3& out) {
    void* fn = M("AIActionHelper", "GetTargetSlotPosition", 3);
    if (!fn || !target) return false;
    red::Value who = red::Wrap(target, red::ParamType(fn, 0));
    red::Vec4 pos;
    uint64_t slot = CN("Head");
    red::Value ok;
    if (!who.valid() || !red::Call(fn, nullptr, {red::A(who), red::A(slot), red::A(pos)}, &ok) || !ok.Get<bool>()) return false;
    if (pos.x == 0 && pos.y == 0 && pos.z == 0) return false;
    out = {pos.x, pos.y, pos.z};
    return true;
}

bool PlayerBullet(void* fnGetVariant, const red::Value& shared) {
    if (ids.attack.empty() || !fnGetVariant) return false;
    red::Value v(red::ParamType(fnGetVariant, 2));
    red::Value ok;
    if (!v.valid() || !red::Call(fnGetVariant, nullptr, {red::A(shared), IdArg(ids.attack), red::A(v)}, &ok) || !ok.Get<bool>()) return false;
    void* attack = VariantObject(v);
    if (!attack) return false;
    void* getRecord = red::MethodOf(attack, "GetRecord", 0);
    if (!getRecord) return false;
    red::Value rec = red::CallV(getRecord, attack, {});
    void* r = rec.Object();
    if (!r || !red::Is(r, "Attack_GameEffect_Record")) return false;
    void* tagFn = red::MethodOf(r, "EffectTag", 0);
    if (!tagFn) return false;
    return red::CallV(tagFn, r, {}).Get<uint64_t>() == CN("player_ray");
}

void Redirect(const red::Value& ctx) {
    void* getShared = M("EffectScriptContext", "GetSharedData", 1);
    void* getWeapon = M("EffectScriptContext", "GetWeapon", 1);
    void* getVariant = M("EffectData", "GetVariant", 3);
    void* getVector = M("EffectData", "GetVector", 3);
    void* setVector = M("EffectData", "SetVector", 3);
    void* getFloat = M("EffectData", "GetFloat", 3);
    void* setFloat = M("EffectData", "SetFloat", 3);
    if (!getShared || !getWeapon || !getVariant || !getVector || !setVector || !getFloat || !setFloat) return;
    red::Value weapon = red::CallV(getWeapon, nullptr, {red::A(ctx)});
    void* w = weapon.Object();
    if (!w || w != gWeapon.load()) return;
    red::Value shared = red::CallV(getShared, nullptr, {red::A(ctx)});
    if (!shared.valid()) return;
    red::Value done(red::ParamType(getVariant, 2));
    red::Value has;
    if (done.valid() && red::Call(getVariant, nullptr, {red::A(shared), IdArg(ids.attackData), red::A(done)}, &has) && has.Get<bool>() &&
        VariantObject(done))
        return;
    if (!PlayerBullet(getVariant, shared)) return;
    red::Value target;
    V3 head;
    bool walls;
    {
        std::lock_guard<std::mutex> g(lock);
        if (!cur.valid) return;
        target = cur.handle.Copy();
        head = cur.head;
        walls = cur.walls;
    }
    V3 fresh;
    if (target.Object() && HeadOf(target.Object(), fresh) && Dist(fresh, head) < 3.0f) head = fresh;
    red::Vec4 origin;
    red::Value got;
    if (!red::Call(getVector, nullptr, {red::A(shared), IdArg(ids.position), red::A(origin)}, &got) || !got.Get<bool>()) return;
    V3 from{origin.x, origin.y, origin.z};
    V3 dir = Norm(Sub(head, from));
    if (Len(dir) < 0.5f) return;
    float dist = Dist(head, from);
    if (walls && dist > 0.6f) {
        V3 start = Sub(head, Mul(dir, 0.4f));
        red::Vec4 p{start.x, start.y, start.z, 1.0f};
        red::Call(setVector, nullptr, {red::A(shared), IdArg(ids.position), red::A(p)});
        dist = 0.4f;
    }
    red::Vec4 f{dir.x, dir.y, dir.z, 0.0f};
    red::Call(setVector, nullptr, {red::A(shared), IdArg(ids.forward), red::A(f)});
    float range = 0;
    red::Value rok;
    red::Call(getFloat, nullptr, {red::A(shared), IdArg(ids.range), red::A(range)}, &rok);
    if (!rok.Get<bool>() || range < dist + 2.0f) red::Call(setFloat, nullptr, {red::A(shared), IdArg(ids.range), red::F(dist + 2.0f)});
    redirected.fetch_add(1);
}

void HkGetInstigator(void* ctx, void* frame, void* result, void* rtype) {
    hooks::Scope scope;
    red::ContextScope callers(ctx);
    if (!gOn.load() || !instHook.func) {
        instHook.original(ctx, frame, result, rtype);
        return;
    }
    native::Snapshot snap = native::Save(frame);
    std::vector<red::Value> args;
    bool ok = native::Read(instHook.func, frame, args) && args.size() == 1;
    native::Load(frame, snap);
    instHook.original(ctx, frame, result, rtype);
    if (!ok || !result) return;
    void* inst = *(void**)result;
    void* player = gPlayer.load();
    if (!inst || inst != player) return;
    Redirect(args[0]);
}

bool Sight(const V3& from, const V3& to) {
    void* sqs = GameSystem("GetSpatialQueriesSystem");
    void* fn = M("gameSpatialQueriesSystem", "SyncRaycastByQueryPreset", 6);
    V3 hit;
    if (sqs && fn) {
        red::Vec4 a{from.x, from.y, from.z, 1}, b{to.x, to.y, to.z, 1};
        red::Value res(red::ParamType(fn, 3));
        uint64_t preset = CN("Sight Blocker");
        red::Value blocked;
        if (res.valid() && red::Call(fn, sqs, {red::A(a), red::A(b), red::A(preset), red::A(res), red::N(0), red::N(0)}, &blocked)) {
            if (!blocked.Get<bool>()) return true;
            float* p = (float*)StructField("TraceResult", res.data(), "position");
            if (!p) return false;
            hit = {p[0], p[1], p[2]};
            return Dist(hit, to) < 0.6f;
        }
    }
    if (!Ray(from, to, hit)) return true;
    return Dist(hit, to) < 0.6f;
}

void SetEnum(void* query, const char* field, int64_t value) {
    void* cls = red::Class("TargetSearchQuery");
    void* prop = cls ? red::Prop(cls, field) : nullptr;
    void* p = StructField("TargetSearchQuery", query, field);
    uint32_t n = prop ? red::SizeOf(*(void**)prop) : 0;
    if (p && n >= 1 && n <= 8) std::memcpy(p, &value, n);
}

bool Alive(void* npc) {
    void* dead = red::MethodOf(npc, "IsDead", 0);
    if (dead && red::CallV(dead, npc, {}).Get<bool>()) return false;
    void* defeated = M("ScriptedPuppet", "IsDefeated", 1);
    if (defeated && red::Is(npc, "ScriptedPuppet")) {
        red::Value h = red::Wrap(npc, red::ParamType(defeated, 0));
        if (h.valid() && red::CallV(defeated, nullptr, {red::A(h)}).Get<bool>()) return false;
    }
    return true;
}

void Clear() {
    std::lock_guard<std::mutex> g(lock);
    cur.handle.Reset();
    cur.valid = false;
}

void Select() {
    V3 cam, fwd, right;
    float fov = 51;
    float sw = 0, sh = 0;
    overlay::ScreenSize(sw, sh);
    if (!Camera(cam, fwd, right, fov) || sh <= 0) {
        Clear();
        return;
    }
    fwd = Norm(fwd);
    float range = std::clamp(Value("aim_range"), 10.0f, 200.0f);
    bool walls = On("aim_walls");
    float tanLimit = (AimCircleRadius(sh) / (sh * 0.5f)) * std::tan(fov * 0.5f * 3.14159265f / 180.0f);
    void* ts = GameSystem("GetTargetingSystem");
    void* partsFn = M("gametargetingTargetingSystem", "GetTargetParts", 3);
    void* queryFn = G("TSQ_EnemyNPC", 0);
    void* compFn = M("TS_TargetPartInfo", "GetComponent", 1);
    if (!ts || !partsFn || !queryFn || !compFn) {
        Clear();
        return;
    }
    red::Value query = red::CallV(queryFn, nullptr, {});
    if (!query.valid()) {
        Clear();
        return;
    }
    void* q = query.data();
    SetEnum(q, "testedSet", red::EnumOr("TargetingSet", "Complete", 3));
    if (void* p = StructField("TargetSearchQuery", q, "maxDistance")) *(float*)p = range + 2.0f;
    if (void* p = StructField("TargetSearchQuery", q, "filterObjectByDistance")) *(bool*)p = true;
    if (void* p = StructField("TargetSearchQuery", q, "ignoreInstigator")) *(bool*)p = true;
    if (void* p = StructField("TargetSearchQuery", q, "includeSecondaryTargets")) *(bool*)p = false;
    red::Value who = red::Wrap(st.player, red::ParamType(partsFn, 0));
    red::Value parts(red::ParamType(partsFn, 2));
    if (!who.valid() || !parts.valid() || !red::Call(partsFn, ts, {red::A(who), red::A(query), red::A(parts)})) {
        Clear();
        return;
    }
    struct Arr {
        uint8_t* entries;
        uint32_t cap;
        uint32_t size;
    }* arr = (Arr*)parts.data();
    uint32_t es = red::SizeOf(red::Inner(red::ParamType(partsFn, 2)));
    std::vector<void*> seen;
    struct Cand {
        void* npc;
        V3 head;
        float score;
    };
    std::vector<Cand> cands;
    std::vector<red::Value> keep;
    for (uint32_t i = 0; arr->entries && es && i < arr->size && i < 512; ++i) {
        red::Value comp = red::CallV(compFn, nullptr, {red::R(arr->entries + (size_t)i * es, es)});
        void* c = comp.Object();
        if (!c) continue;
        void* entFn = red::MethodOf(c, "GetEntity", 0);
        red::Value ent = entFn ? red::CallV(entFn, c, {}) : red::Value();
        void* e = ent.Object();
        if (!e || e == st.player || std::find(seen.begin(), seen.end(), e) != seen.end()) continue;
        seen.push_back(e);
        if (!red::Is(e, "gameObject") || !Alive(e)) continue;
        V3 head;
        if (!HeadOf(e, head)) continue;
        V3 d = Sub(head, cam);
        float dist = Len(d);
        if (dist > range || dist < 0.5f) continue;
        float along = Dot(d, fwd);
        if (along <= 0.1f) continue;
        float side = std::sqrt(std::max(0.0f, dist * dist - along * along));
        float t = side / along;
        if (t > tanLimit) continue;
        cands.push_back({e, head, t});
        keep.push_back(std::move(ent));
    }
    std::sort(cands.begin(), cands.end(), [](const Cand& a, const Cand& b) { return a.score < b.score; });
    for (const Cand& c : cands) {
        if (!walls && !Sight(cam, c.head)) continue;
        red::Value h = red::Wrap(c.npc);
        std::lock_guard<std::mutex> g(lock);
        cur.handle = std::move(h);
        cur.head = c.head;
        cur.walls = walls;
        cur.valid = cur.handle.valid();
        if (c.npc != lastTarget) {
            lastTarget = c.npc;
            LOG("silent aim target %s at %.1f m", red::ClassName(red::ClassOf(c.npc)).c_str(), Dist(cam, c.head));
        }
        return;
    }
    lastTarget = nullptr;
    Clear();
}

}

float AimCircleRadius(float screenH) { return screenH * 0.11f; }

void AimInit() {
    Ready("silent_aim", true);
    Ready("aim_hide_circle", true);
    Ready("aim_walls", true);
    Ready("aim_range", true);
}

void AimTick() {
    bool on = On("silent_aim") && st.inGame && st.player && st.alive && !st.flags.vehicle && !st.flags.scene;
    gPlayer = st.player;
    void* w = on ? RightWeapon() : nullptr;
    gWeapon = w;
    if (on && !instHook.created) {
        if (!LoadIds() || !native::Prepare(instHook, M("EffectScriptContext", "GetInstigator", 1), (void*)&HkGetInstigator)) {
            TurnOff("silent_aim", "Silent aim could not start in this game version");
            return;
        }
    }
    if (on && !ids.ready && !LoadIds()) on = false;
    native::Enable(instHook, on);
    gOn = on && w;
    if (!on || !w) {
        Clear();
        return;
    }
    Select();
    if (st.time - lastLog > 10.0 && redirected.load() > 0) {
        lastLog = st.time;
        LOG("silent aim redirected %d shots", redirected.exchange(0));
    }
}

void AimOff() {
    gOn = false;
    native::Enable(instHook, false);
    Clear();
    lastTarget = nullptr;
}

void AimDraw() {
    core::Model* m = LockedModel();
    if (!m || !FeatureOn(*m, "silent_aim") || FeatureOn(*m, "aim_hide_circle")) return;
    float w = 0, h = 0;
    overlay::ScreenSize(w, h);
    if (w <= 0 || h <= 0) return;
    ImDrawList* dl = ImGui::GetBackgroundDrawList();
    ImVec2 c(w * 0.5f, h * 0.5f);
    float r = AimCircleRadius(h);
    dl->AddCircle(c, r + 1.0f, IM_COL32(0, 0, 0, 90), 96, 3.0f);
    dl->AddCircle(c, r, IM_COL32(255, 255, 255, 150), 96, 1.5f);
}

}
