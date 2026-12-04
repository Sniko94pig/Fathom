#include "game/util.h"
#include "game/internal.h"
#include "ingame/log.h"
#include <map>
#include <mutex>
#include <type_traits>
#include <unordered_map>

namespace cp {

namespace {

std::map<std::string, red::Value>& tickSystems = *new std::map<std::string, red::Value>;
std::map<std::string, red::Value>& tickScriptSystems = *new std::map<std::string, red::Value>;
std::unordered_map<std::string, void*> methods;
std::unordered_map<std::string, void*> globals;
std::unordered_map<std::string, int64_t> enums;
std::unordered_map<std::string, uint64_t> names;
std::mutex cacheLock;

template <typename Map, typename Make>
auto Cached(Map& map, const std::string& key, Make make) -> typename Map::mapped_type {
    {
        std::lock_guard<std::mutex> g(cacheLock);
        auto it = map.find(key);
        if (it != map.end()) return it->second;
    }
    auto v = make();
    if constexpr (std::is_pointer_v<typename Map::mapped_type>) {
        if (!v && !red::GlobalsReady()) return v;
    }
    std::lock_guard<std::mutex> g(cacheLock);
    map[key] = v;
    return v;
}

std::string Join(std::initializer_list<std::string_view> params) {
    std::string out;
    for (std::string_view p : params) {
        out += p;
        out += ',';
    }
    return out;
}

}

void* M(const char* cls, const char* name, int params) {
    return Cached(methods, std::string(cls) + "|" + name + "|" + std::to_string(params), [&] {
        void* f = red::Method(cls, name, params);
        if (!f) LOG("game function %s.%s (%d) not found, %s", cls, name, params, red::Candidates(name).c_str());
        return f;
    });
}

void* G(const char* name, int params) {
    return Cached(globals, std::string(name) + "|" + std::to_string(params), [&] {
        void* f = red::Global(name, params);
        if (!f) LOG("game function %s (%d) not found", name, params);
        return f;
    });
}

void* MO(const char* cls, const char* name, std::initializer_list<std::string_view> params, const char* ret) {
    std::string sig = Join(params);
    return Cached(methods, std::string(cls) + "|" + name + "(" + sig + ")" + ret, [&] {
        void* f = red::Overload(cls, name, params, ret);
        if (!f) LOG("game function %s.%s(%s) not found, %s", cls, name, sig.c_str(), red::Candidates(name).c_str());
        return f;
    });
}

void* GO(const char* name, std::initializer_list<std::string_view> params, const char* ret) {
    std::string sig = Join(params);
    return Cached(globals, std::string(name) + "(" + sig + ")" + ret, [&] {
        void* f = red::GlobalOverload(name, params, ret);
        if (!f) LOG("game function %s(%s) not found", name, sig.c_str());
        return f;
    });
}

int64_t E(const char* enumName, const char* value) {
    return Cached(enums, std::string(enumName) + "." + value, [&] { return red::EnumOr(enumName, value, -1); });
}

uint64_t CN(const char* s) {
    return Cached(names, std::string(s), [&] { return red::AddName(s); });
}

void* GameSystem(const char* getter) {
    auto it = tickSystems.find(getter);
    if (it != tickSystems.end()) return it->second.Object();
    void* fn = M("ScriptGameInstance", getter, 1);
    red::Value v;
    if (fn && st.game.instance) red::Call(fn, nullptr, {red::A(st.game)}, &v);
    void* obj = v.Object();
    tickSystems[getter] = std::move(v);
    return obj;
}

void* ScriptSystem(const char* name) {
    auto it = tickScriptSystems.find(name);
    if (it != tickScriptSystems.end()) return it->second.Object();
    void* container = GameSystem("GetScriptableSystemsContainer");
    void* fn = M("gameScriptableSystemsContainer", "Get", 1);
    red::Value v;
    uint64_t n = CN(name);
    if (container && fn) red::Call(fn, container, {red::A(n)}, &v);
    void* obj = v.Object();
    tickScriptSystems[name] = std::move(v);
    return obj;
}

void TickCacheClear() {
    tickSystems.clear();
    tickScriptSystems.clear();
}

red::Value EntityIdOf(void* entity) {
    if (!entity) return red::Value();
    return red::CallV(M("entEntity", "GetEntityID", 0), entity, {});
}

red::Value StatsIdOf(void* entity) {
    red::Value eid = EntityIdOf(entity);
    if (!eid.valid()) return red::Value();
    void* cast = GO("Cast", {"EntityID"}, "StatsObjectID");
    if (cast) {
        red::Value v = red::CallV(cast, nullptr, {red::A(eid)});
        if (v.valid() && v.size() >= 9) return v;
    }
    red::Value v(red::Type("gameStatsObjectID"));
    if (!v.valid() || v.size() < 9) return red::Value();
    uint64_t hash = eid.Get<uint64_t>();
    std::memcpy(v.data(), &hash, 8);
    ((uint8_t*)v.data())[8] = 0;
    return v;
}

bool ModSet::Add(void* entity, const char* stat, int type, float value) {
    void* create = M("RPGManager", "CreateStatModifier", 3);
    void* add = M("gameStatsSystem", "AddModifier", 2);
    void* stats = GameSystem("GetStatsSystem");
    int64_t statType = E("gamedataStatType", stat);
    if (!create || !add || !stats || statType < 0 || !entity) return false;
    red::Value mod = red::CallV(create, nullptr, {red::N(statType), red::N(type), red::F(value)});
    if (!mod.Object()) return false;
    red::Value id = StatsIdOf(entity);
    if (!id.valid()) return false;
    red::Value ok;
    if (!red::Call(add, stats, {red::A(id), red::A(mod)}, &ok) || !ok.Get<bool>()) {
        static int failed = 0;
        if (failed++ < 20) LOG("stat modifier %s could not be added", stat);
        return false;
    }
    owner = entity;
    list.push_back({std::move(id), std::move(mod)});
    return true;
}

void ModSet::Clear() {
    if (list.empty()) return;
    void* rem = M("gameStatsSystem", "RemoveModifier", 2);
    void* stats = GameSystem("GetStatsSystem");
    for (Entry& e : list)
        if (rem && stats) red::Call(rem, stats, {red::A(e.id), red::A(e.mod)});
    list.clear();
    owner = nullptr;
}

bool QueueEvent(void* entity, const red::Value& evt) {
    void* fn = M("entEntity", "QueueEvent", 1);
    if (!fn || !entity || !evt.Object()) return false;
    return red::Call(fn, entity, {red::A(evt)});
}

bool PsmBool(void* player, const char* name, bool value) {
    red::Value evt = red::New("PSMPostponedParameterBool");
    void* o = evt.Object();
    if (!o) return false;
    red::SetNum(o, "id", (int64_t)CN(name));
    red::SetNum(o, "aspect", E("gamestateMachineParameterAspect", "Permanent"));
    red::SetNum(o, "value", value ? 1 : 0);
    return QueueEvent(player, evt);
}

bool PsmInt(void* player, const char* name, int32_t value) {
    red::Value evt = red::New("PSMPostponedParameterInt");
    void* o = evt.Object();
    if (!o) return false;
    red::SetNum(o, "id", (int64_t)CN(name));
    red::SetNum(o, "aspect", E("gamestateMachineParameterAspect", "Permanent"));
    red::SetNum(o, "value", value);
    return QueueEvent(player, evt);
}

float StatValue(void* entity, const char* stat) {
    void* fn = M("gameStatsSystem", "GetStatValue", 2);
    void* stats = GameSystem("GetStatsSystem");
    int64_t t = E("gamedataStatType", stat);
    red::Value id = StatsIdOf(entity);
    if (!fn || !stats || t < 0 || !id.valid()) return 0;
    red::Value v;
    if (!red::Call(fn, stats, {red::A(id), red::N(t)}, &v)) return 0;
    return v.Get<float>();
}

float PoolValue(void* entity, const char* pool, bool percent) {
    void* fn = M("gameStatPoolsSystem", "GetStatPoolValue", 3);
    void* sys = GameSystem("GetStatPoolsSystem");
    int64_t t = E("gamedataStatPoolType", pool);
    red::Value id = StatsIdOf(entity);
    if (!fn || !sys || t < 0 || !id.valid()) return 0;
    red::Value v;
    if (!red::Call(fn, sys, {red::A(id), red::N(t), red::N(percent ? 1 : 0)}, &v)) return 0;
    return v.Get<float>();
}

float PoolMax(void* entity, const char* pool) {
    void* fn = M("gameStatPoolsSystem", "GetStatPoolMaxPointValue", 2);
    void* sys = GameSystem("GetStatPoolsSystem");
    int64_t t = E("gamedataStatPoolType", pool);
    red::Value id = StatsIdOf(entity);
    if (!fn || !sys || t < 0 || !id.valid()) return 0;
    red::Value v;
    if (!red::Call(fn, sys, {red::A(id), red::N(t)}, &v)) return 0;
    return v.Get<float>();
}

bool PoolToMax(void* entity, const char* pool) {
    void* fn = M("gameStatPoolsSystem", "RequestSettingStatPoolMaxValue", 3);
    void* sys = GameSystem("GetStatPoolsSystem");
    int64_t t = E("gamedataStatPoolType", pool);
    red::Value id = StatsIdOf(entity);
    if (!fn || !sys || t < 0 || !id.valid()) return false;
    red::Value who = red::Wrap(entity, red::ParamType(fn, 2));
    return red::Call(fn, sys, {red::A(id), red::N(t), who.valid() ? red::A(who) : red::Null()});
}

void* StructField(const char* structType, void* data, const char* field) {
    void* cls = red::Class(structType);
    void* prop = cls ? red::Prop(cls, field) : nullptr;
    if (!prop || !data) return nullptr;
    return (uint8_t*)data + *(uint32_t*)((uint8_t*)prop + 0x20);
}

namespace {

red::Value& filter = *new red::Value;
red::Value& spaceFilter = *new red::Value;
void* filterGame = nullptr;

bool MakeFilter(red::Value& out, std::initializer_list<const char*> groups) {
    out = red::Value(red::Type("QueryFilter"));
    void* add = M("QueryFilter", "AddGroup", 2);
    if (!out.valid() || !add) return false;
    for (const char* g : groups) {
        uint64_t n = CN(g);
        red::Call(add, nullptr, {red::A(out), red::A(n)});
    }
    return true;
}

bool Filter() {
    if (filter.valid() && spaceFilter.valid() && filterGame == st.game.instance) return true;
    filterGame = st.game.instance;
    bool a = MakeFilter(filter, {"Static", "Dynamic", "Terrain", "Collider", "Destructible", "Vehicle"});
    bool b = MakeFilter(spaceFilter, {"Static", "Terrain", "Destructible", "Vehicle"});
    static bool told = false;
    if (!(a && b) && !told) {
        told = true;
        LOG("ground and wall checks could not start: the game's query filter was not found");
    }
    return a && b;
}

}

bool Ray(const V3& from, const V3& to, V3& hit, V3* normal) {
    void* sqs = GameSystem("GetSpatialQueriesSystem");
    void* fn = M("gameSpatialQueriesSystem", "SyncRaycastByQueryFilter", 6);
    if (!sqs || !fn || !Filter()) return false;
    red::Vec4 a{from.x, from.y, from.z, 1}, b{to.x, to.y, to.z, 1};
    red::Value res(red::ParamType(fn, 3));
    red::Value ok;
    if (!res.valid() || !red::Call(fn, sqs, {red::A(a), red::A(b), red::A(filter), red::A(res), red::N(0), red::N(0)}, &ok)) return false;
    if (!ok.Get<bool>()) return false;
    float* p = (float*)StructField("TraceResult", res.data(), "position");
    if (!p) return false;
    hit = {p[0], p[1], p[2]};
    if (normal) {
        float* n = (float*)StructField("TraceResult", res.data(), "normal");
        if (n) *normal = {n[0], n[1], n[2]};
    }
    return true;
}

bool Blocked(const V3& center, const V3& half) {
    void* sqs = GameSystem("GetSpatialQueriesSystem");
    void* fn = M("gameSpatialQueriesSystem", "OverlapByQueryFilter", 5);
    if (!sqs || !fn || !Filter()) return false;
    red::Vec4 dim{half.x, half.y, half.z, 0}, pos{center.x, center.y, center.z, 1};
    red::Vec4 rot{0, 0, 0, 1};
    red::Value res(red::ParamType(fn, 4));
    red::Value ok;
    if (!res.valid() || !red::Call(fn, sqs, {red::A(dim), red::A(pos), red::A(rot), red::A(spaceFilter), red::A(res)}, &ok)) return false;
    return ok.Get<bool>();
}

bool Camera(V3& pos, V3& fwd, V3& right, float& fovDeg) {
    void* cam = GameSystem("GetCameraSystem");
    if (!cam) return false;
    red::Value f = red::CallV(M("gameCameraSystem", "GetActiveCameraForward", 0), cam, {});
    red::Value r = red::CallV(M("gameCameraSystem", "GetActiveCameraRight", 0), cam, {});
    if (!f.valid() || !r.valid()) return false;
    red::Vec4 fv = f.Get<red::Vec4>(), rv = r.Get<red::Vec4>();
    fwd = {fv.x, fv.y, fv.z};
    right = {rv.x, rv.y, rv.z};
    void* tf = M("gameCameraSystem", "GetActiveCameraWorldTransform", 1);
    red::Value t(tf ? red::ParamType(tf, 0) : nullptr);
    red::Value ok;
    pos = st.pos;
    pos.z += 1.7f;
    if (tf && t.valid() && red::Call(tf, cam, {red::A(t)}, &ok) && ok.Get<bool>()) {
        float* p = (float*)StructField("Transform", t.data(), "position");
        if (p) pos = {p[0], p[1], p[2]};
    }
    red::Value fov = red::CallV(M("gameCameraSystem", "GetActiveCameraFOV", 0), cam, {});
    fovDeg = fov.valid() ? fov.Get<float>() : 51.0f;
    if (fovDeg < 5 || fovDeg > 170) fovDeg = 51.0f;
    return true;
}

Flags ReadFlags(void* player) {
    Flags f;
    if (!player) return f;
    red::Value defs = red::CallV(G("GetAllBlackboardDefs", 0), nullptr, {});
    void* d = defs.Object();
    void* bbSys = GameSystem("GetBlackboardSystem");
    if (!d || !bbSys) return f;
    void* getBool = M("gameIBlackboard", "GetBool", 1);
    void* getInt = M("gameIBlackboard", "GetInt", 1);
    void* ui = red::Field(d, "UI_System");
    if (ui && *(void**)ui && getBool) {
        red::Value bb = red::CallV(M("gameBlackboardSystem", "Get", 1), bbSys, {red::R(ui, 16)});
        void* id = red::Field(*(void**)ui, "IsInMenu");
        if (bb.Object() && id) {
            red::Value r = red::CallV(getBool, bb.Object(), {red::R(id, red::SizeOf(red::ParamType(getBool, 0)))});
            f.menu = r.Get<bool>();
        }
    }
    void* psm = red::Field(d, "PlayerStateMachine");
    if (psm && *(void**)psm && getInt) {
        red::Value eid = EntityIdOf(player);
        red::Value bb = red::CallV(M("gameBlackboardSystem", "GetLocalInstanced", 2), bbSys, {red::A(eid), red::R(psm, 16)});
        void* def = *(void**)psm;
        auto readInt = [&](const char* field) -> int {
            void* id = red::Field(def, field);
            if (!bb.Object() || !id) return 0;
            red::Value r = red::CallV(getInt, bb.Object(), {red::R(id, red::SizeOf(red::ParamType(getInt, 0)))});
            return r.Get<int32_t>();
        };
        f.highLevel = readInt("HighLevel");
        f.vehicle = readInt("Vehicle") != 0;
        int vitals = readInt("Vitals");
        f.dead = vitals == 1 || vitals == 2;
        f.workspot = readInt("IsInWorkspot") != 0;
        f.scene = f.highLevel >= 2 && f.highLevel <= 5;
        f.swimming = f.highLevel == 6;
        f.valid = bb.Object() != nullptr;
    }
    void* photo = GameSystem("GetPhotoModeSystem");
    void* photoFn = M("gamePhotoModeSystem", "IsPhotoModeActive", 0);
    if (photo && photoFn) f.photo = red::CallV(photoFn, photo, {}).Get<bool>();
    return f;
}

}
