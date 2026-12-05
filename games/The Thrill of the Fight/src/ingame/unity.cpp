#include "ingame/unity.h"
#include "ingame/log.h"
#include <algorithm>
#include <cstring>
#include <mutex>
#include <unordered_map>
#include <unordered_set>

namespace un {

namespace {

std::unordered_map<std::string, mono::Image*> images;
std::unordered_map<std::string, Class*> classes;
std::vector<std::string> missing;
std::unordered_set<std::string> told;

const char* kSearch[] = {"Assembly-CSharp",           "Assembly-CSharp-firstpass",       "UnityEngine.CoreModule",
                         "UnityEngine.PhysicsModule", "UnityEngine.UI",                  "UnityEngine.UIModule",
                         "UnityEngine.AudioModule",   "UnityEngine.AnimationModule",     "UnityEngine.VRModule",
                         "UnityEngine.XRModule",      "UnityEngine.InputLegacyModule",   "UnityEngine.TextRenderingModule",
                         "UnityEngine.UnityAnalyticsModule", "Oculus.VR",                "mscorlib"};

mono::Image* Img(const char* assembly) {
    if (!assembly || !*assembly) return nullptr;
    if (_stricmp(assembly, "mscorlib") == 0) return mono::Corlib();
    auto it = images.find(assembly);
    if (it != images.end()) return it->second;
    mono::Image* img = mono::FindImage(assembly);
    if (img) images[assembly] = img;
    return img;
}

Class* Find(mono::Image* img, const char* fullName) {
    std::string s(fullName);
    size_t slash = s.find('/');
    std::string outer = slash == std::string::npos ? s : s.substr(0, slash);
    size_t dot = outer.rfind('.');
    std::string ns = dot == std::string::npos ? std::string() : outer.substr(0, dot);
    std::string name = dot == std::string::npos ? outer : outer.substr(dot + 1);
    Class* c = mono::FindClass(img, ns.c_str(), name.c_str());
    if (!c || slash == std::string::npos) return c;
    std::string inner = s.substr(slash + 1);
    return mono::Nested(c, inner.c_str());
}

void Tell(const std::string& what) {
    if (told.insert(what).second) missing.push_back(what);
}

Fn findByType("UnityEngine.Object", "FindObjectsByType", {"System.Type", "UnityEngine.FindObjectsSortMode"});
Fn findOfType("UnityEngine.Object", "FindObjectsOfType", {"System.Type"});
Fn goCtor("UnityEngine.GameObject", ".ctor", {"System.String"});
Fn goAdd("UnityEngine.GameObject", "AddComponent", {"System.Type"});
Fn goGet("UnityEngine.GameObject", "GetComponent", {"System.Type"});
Fn goTransform("UnityEngine.GameObject", "get_transform", 0);
Fn goSetActive("UnityEngine.GameObject", "SetActive", 1);
Fn goActive("UnityEngine.GameObject", "get_activeInHierarchy", 0);
Fn goLayer("UnityEngine.GameObject", "get_layer", 0);
Fn goSetLayer("UnityEngine.GameObject", "set_layer", 1);
Fn compGet("UnityEngine.Component", "GetComponent", {"System.Type"});
Fn compKids("UnityEngine.Component", "GetComponentsInChildren", {"System.Type", "System.Boolean"});
Fn compTransform("UnityEngine.Component", "get_transform", 0);
Fn compGo("UnityEngine.Component", "get_gameObject", 0);
Fn destroy("UnityEngine.Object", "Destroy", {"UnityEngine.Object"});
Fn getName("UnityEngine.Object", "get_name", 0);
Fn getId("UnityEngine.Object", "GetInstanceID", 0);
Fn trSetParent("UnityEngine.Transform", "SetParent", {"UnityEngine.Transform", "System.Boolean"});
Fn trPos("UnityEngine.Transform", "get_position", 0);
Fn trSetPos("UnityEngine.Transform", "set_position", 1);
Fn trRot("UnityEngine.Transform", "get_rotation", 0);
Fn trSetRot("UnityEngine.Transform", "set_rotation", 1);
Fn trSetLocalPos("UnityEngine.Transform", "set_localPosition", 1);
Fn trSetLocalRot("UnityEngine.Transform", "set_localRotation", 1);
Fn trSetLocalScale("UnityEngine.Transform", "set_localScale", 1);
Fn trLossy("UnityEngine.Transform", "get_lossyScale", 0);
Fn trForward("UnityEngine.Transform", "get_forward", 0);
Fn trUp("UnityEngine.Transform", "get_up", 0);
Fn trRight("UnityEngine.Transform", "get_right", 0);
Fn behEnabled("UnityEngine.Behaviour", "get_enabled", 0);
Fn behSetEnabled("UnityEngine.Behaviour", "set_enabled", 1);
Fn timeDelta("UnityEngine.Time", "get_deltaTime", 0);
Fn timeFrame("UnityEngine.Time", "get_frameCount", 0);
Fn timeReal("UnityEngine.Time", "get_realtimeSinceStartup", 0);
Fn camMain("UnityEngine.Camera", "get_main", 0);
Fn layerName("UnityEngine.LayerMask", "LayerToName", 1);
Fd cachedPtr("UnityEngine.Object", "m_CachedPtr");

}

Class* Cls(const char* fullName) {
    if (!fullName || !*fullName) return nullptr;
    auto it = classes.find(fullName);
    if (it != classes.end()) return it->second;
    for (const char* a : kSearch) {
        mono::Image* img = Img(a);
        Class* c = img ? Find(img, fullName) : nullptr;
        if (c) {
            classes[fullName] = c;
            return c;
        }
    }
    classes[fullName] = nullptr;
    Tell(std::string("class ") + fullName);
    return nullptr;
}

Class* Cls(const char* assembly, const char* fullName) {
    if (!fullName || !*fullName) return nullptr;
    mono::Image* img = Img(assembly);
    Class* c = img ? Find(img, fullName) : nullptr;
    if (!c) Tell(std::string("class ") + fullName + " in " + (assembly ? assembly : "?"));
    return c;
}

void Missing(const std::string& what) { Tell(what); }

std::vector<std::string> TakeMissing() {
    std::vector<std::string> out;
    out.swap(missing);
    return out;
}

void Reset() {
    images.clear();
    classes.clear();
    missing.clear();
    told.clear();
}

Method* Fn::get() {
    if (tried) return m;
    tried = true;
    Class* c = Cls(cls);
    if (!c) return nullptr;
    m = argc >= 0 ? mono::FindMethod(c, name, argc) : mono::FindMethod(c, name, sig);
    if (!m) {
        std::string s;
        if (argc >= 0) s = std::to_string(argc);
        for (const std::string& p : sig) s += (s.empty() ? "" : ", ") + p;
        Tell(std::string(cls) + "." + name + "(" + s + ")");
    }
    return m;
}

Object* Fn::Call(void* self, std::initializer_list<void*> args, bool* okOut) {
    if (okOut) *okOut = false;
    Method* mm = get();
    if (!mm) return nullptr;
    void* buf[16];
    size_t n = 0;
    for (void* a : args)
        if (n < 16) buf[n++] = a;
    return mono::Invoke(mm, self, n ? buf : nullptr, okOut);
}

Object* Fn::CallV(Object* self, std::initializer_list<void*> args, bool* okOut) {
    if (okOut) *okOut = false;
    Method* mm = get();
    if (!mm || !self) return nullptr;
    Method* v = mono::Virtual(self, mm);
    void* buf[16];
    size_t n = 0;
    for (void* a : args)
        if (n < 16) buf[n++] = a;
    return mono::Invoke(v, self, n ? buf : nullptr, okOut);
}

bool Fn::Bool(void* self, std::initializer_list<void*> args, bool fallback) {
    bool good = false;
    Object* r = Call(self, args, &good);
    return good ? mono::Result<uint8_t>(r, (uint8_t)(fallback ? 1 : 0)) != 0 : fallback;
}

bool Fd::ok() {
    if (tried) return f != nullptr && (off >= 0 || isStatic);
    tried = true;
    Class* c = Cls(cls);
    if (!c) return false;
    f = mono::FindField(c, name);
    if (!f) {
        Tell(std::string(cls) + "." + name);
        return false;
    }
    off = mono::Offset(f);
    size = mono::ValueSize(f);
    isStatic = mono::IsStatic(f);
    owner = mono::FieldOwner(f);
    if (!owner) owner = c;
    return off >= 0 || isStatic;
}

bool Fd::Fits(size_t bytes) {
    if (size <= 0 || (size_t)size == bytes) return true;
    static std::unordered_set<Field*> warned;
    if (warned.insert(f).second) LOG("%s.%s has %d bytes but was used as %d bytes, access refused", cls, name, size, (int)bytes);
    return false;
}

Object* Fd::Ref(Object* o) {
    if (!o || !ok() || isStatic || !Fits(sizeof(Object*))) return nullptr;
    return mono::Get<Object*>(o, off);
}

void Fd::SetRef(Object* o, Object* v) {
    if (o && ok() && !isStatic && Fits(sizeof(Object*))) mono::SetRef(o, f, v);
}

Object* Fd::Static() {
    Object* o = nullptr;
    if (ok() && isStatic && Fits(sizeof(o))) mono::StaticGet(owner, f, &o);
    return o;
}

bool Resolve(std::string& err) {
    if (!Img("UnityEngine.CoreModule") || !Img("Assembly-CSharp") || !mono::Corlib()) {
        err = "the game's scripts are not loaded yet";
        return false;
    }
    if (!cachedPtr.ok()) {
        err = "the game's code is different from what Fathom expects (Object.m_CachedPtr)";
        return false;
    }
    return true;
}

bool Alive(Object* o) {
    if (!o || !cachedPtr.ok()) return false;
    static Class* object = Cls("UnityEngine.Object");
    if (!object || !mono::IsSubclass(mono::ClassOf(o), object)) return true;
    return mono::Get<void*>(o, cachedPtr.off) != nullptr;
}

bool IsA(Object* o, Class* type) { return o && type && mono::IsSubclass(mono::ClassOf(o), type); }

Object* TypeOf(Class* c) { return c ? mono::TypeObject(c) : nullptr; }

Object* Str(const char* utf8) { return mono::NewString(utf8); }

Object* NewGameObject(const char* name) {
    static Class* goClass = Cls("UnityEngine.GameObject");
    if (!goClass || !goCtor.ok()) return nullptr;
    Object* go = mono::New(goClass);
    if (!go) return nullptr;
    bool good = false;
    goCtor.Call(go, {Str(name)}, &good);
    return good && Alive(go) ? go : nullptr;
}

Object* AddComponent(Object* go, Class* type) {
    go = GameObjectOf(go);
    Object* t = TypeOf(type);
    if (!go || !t) return nullptr;
    Object* c = goAdd.Call(go, {t});
    return Alive(c) ? c : nullptr;
}

Object* GetComponent(Object* compOrGo, Class* type) {
    if (!Alive(compOrGo) || !type) return nullptr;
    Object* t = TypeOf(type);
    if (!t) return nullptr;
    static Class* goClass = Cls("UnityEngine.GameObject");
    Object* r = IsA(compOrGo, goClass) ? goGet.Call(compOrGo, {t}) : compGet.Call(compOrGo, {t});
    return Alive(r) ? r : nullptr;
}

std::vector<Object*> ComponentsInChildren(Object* compOrGo, Class* type, bool inactive) {
    std::vector<Object*> out;
    Object* base = TransformOf(compOrGo);
    Object* t = TypeOf(type);
    if (!base || !t) return out;
    Object* arr = compKids.Call(base, {t, &inactive});
    size_t n = mono::Length(arr);
    out.reserve(n);
    for (size_t i = 0; i < n; ++i) {
        Object* o = mono::At(arr, i);
        if (Alive(o)) out.push_back(o);
    }
    return out;
}

void Destroy(Object* o) {
    if (Alive(o)) destroy.Call(nullptr, {o});
}

Object* TransformOf(Object* compOrGo) {
    if (!Alive(compOrGo)) return nullptr;
    static Class* trClass = Cls("UnityEngine.Transform");
    static Class* goClass = Cls("UnityEngine.GameObject");
    if (IsA(compOrGo, trClass)) return compOrGo;
    Object* t = IsA(compOrGo, goClass) ? goTransform.Call(compOrGo) : compTransform.Call(compOrGo);
    return Alive(t) ? t : nullptr;
}

Object* GameObjectOf(Object* compOrGo) {
    if (!Alive(compOrGo)) return nullptr;
    static Class* goClass = Cls("UnityEngine.GameObject");
    if (IsA(compOrGo, goClass)) return compOrGo;
    Object* go = compGo.Call(compOrGo);
    return Alive(go) ? go : nullptr;
}

void SetParent(Object* child, Object* parent, bool keepWorld) {
    Object* c = TransformOf(child);
    Object* p = parent ? TransformOf(parent) : nullptr;
    if (c) trSetParent.Call(c, {p, &keepWorld});
}

Vec3 Position(Object* compOrGo) {
    Object* t = TransformOf(compOrGo);
    return t ? trPos.Val<Vec3>(t) : Vec3{};
}

void SetPosition(Object* compOrGo, Vec3 p) {
    Object* t = TransformOf(compOrGo);
    if (t && Finite(p)) trSetPos.Call(t, {&p});
}

Quat Rotation(Object* compOrGo) {
    Object* t = TransformOf(compOrGo);
    return t ? trRot.Val<Quat>(t, {}, Quat{}) : Quat{};
}

void SetRotation(Object* compOrGo, Quat q) {
    Object* t = TransformOf(compOrGo);
    if (t) trSetRot.Call(t, {&q});
}

void SetLocalPosition(Object* compOrGo, Vec3 p) {
    Object* t = TransformOf(compOrGo);
    if (t && Finite(p)) trSetLocalPos.Call(t, {&p});
}

void SetLocalRotation(Object* compOrGo, Quat q) {
    Object* t = TransformOf(compOrGo);
    if (t) trSetLocalRot.Call(t, {&q});
}

void SetLocalScale(Object* compOrGo, Vec3 s) {
    Object* t = TransformOf(compOrGo);
    if (t && Finite(s)) trSetLocalScale.Call(t, {&s});
}

Vec3 LossyScale(Object* compOrGo) {
    Object* t = TransformOf(compOrGo);
    return t ? trLossy.Val<Vec3>(t, {}, Vec3{1, 1, 1}) : Vec3{1, 1, 1};
}

Vec3 Forward(Object* compOrGo) {
    Object* t = TransformOf(compOrGo);
    return t ? trForward.Val<Vec3>(t) : Vec3{0, 0, 1};
}

Vec3 Up(Object* compOrGo) {
    Object* t = TransformOf(compOrGo);
    return t ? trUp.Val<Vec3>(t) : Vec3{0, 1, 0};
}

Vec3 Right(Object* compOrGo) {
    Object* t = TransformOf(compOrGo);
    return t ? trRight.Val<Vec3>(t) : Vec3{1, 0, 0};
}

void SetActive(Object* compOrGo, bool on) {
    Object* go = GameObjectOf(compOrGo);
    if (go) goSetActive.Call(go, {&on});
}

bool ActiveInHierarchy(Object* compOrGo) {
    Object* go = GameObjectOf(compOrGo);
    return go && goActive.Bool(go);
}

int Layer(Object* compOrGo) {
    Object* go = GameObjectOf(compOrGo);
    return go ? goLayer.Val<int>(go, {}, -1) : -1;
}

void SetLayer(Object* compOrGo, int layer) {
    Object* go = GameObjectOf(compOrGo);
    if (go && layer >= 0 && layer < 32) goSetLayer.Call(go, {&layer});
}

bool Enabled(Object* behaviour) { return Alive(behaviour) && behEnabled.Bool(behaviour); }

void SetEnabled(Object* behaviour, bool on) {
    if (Alive(behaviour)) behSetEnabled.Call(behaviour, {&on});
}

std::string Name(Object* o) { return Alive(o) ? mono::Str(getName.Call(o)) : std::string(); }

int InstanceId(Object* o) { return Alive(o) ? getId.Val<int>(o) : 0; }

std::vector<Object*> FindAll(Class* type) {
    std::vector<Object*> out;
    Object* t = TypeOf(type);
    if (!t) return out;
    Object* arr = nullptr;
    if (findOfType.ok()) {
        arr = findOfType.Call(nullptr, {t});
    } else if (findByType.ok()) {
        int none = 0;
        arr = findByType.Call(nullptr, {t, &none});
    }
    size_t n = mono::Length(arr);
    out.reserve(n);
    for (size_t i = 0; i < n; ++i) {
        Object* o = mono::At(arr, i);
        if (Alive(o)) out.push_back(o);
    }
    return out;
}

std::vector<Object*> ListItems(Object* list) {
    std::vector<Object*> out;
    if (!list) return out;
    Class* c = mono::ClassOf(list);
    Field* items = mono::FindField(c, "_items");
    Field* size = mono::FindField(c, "_size");
    if (!items || !size) return out;
    Object* arr = mono::Get<Object*>(list, mono::Offset(items));
    int n = mono::Get<int>(list, mono::Offset(size));
    size_t len = mono::Length(arr);
    for (int i = 0; i < n && (size_t)i < len; ++i) out.push_back(mono::At(arr, (size_t)i));
    return out;
}

std::vector<Object*> ArrayItems(Object* array) {
    std::vector<Object*> out;
    size_t n = mono::Length(array);
    out.reserve(n);
    for (size_t i = 0; i < n; ++i) out.push_back(mono::At(array, i));
    return out;
}

float DeltaTime() { return timeDelta.Val<float>(nullptr); }

int FrameCount() { return timeFrame.Val<int>(nullptr, {}, -1); }

float Realtime() { return timeReal.Val<float>(nullptr); }

Object* MainCamera() {
    Object* cam = camMain.Call(nullptr);
    return Alive(cam) ? cam : nullptr;
}

std::string LayerName(int layer) { return mono::Str(layerName.Call(nullptr, {&layer})); }

Quat LookRotation(Vec3 forward, Vec3 up) {
    Vec3 f = Norm(forward);
    if (Len(f) < 0.5f) return Quat{};
    Vec3 r = Norm(Cross(up, f));
    if (Len(r) < 0.5f) r = Norm(Cross(Vec3{0, 0, 1}, f));
    if (Len(r) < 0.5f) r = Vec3{1, 0, 0};
    Vec3 u = Cross(f, r);
    float m00 = r.x, m01 = u.x, m02 = f.x;
    float m10 = r.y, m11 = u.y, m12 = f.y;
    float m20 = r.z, m21 = u.z, m22 = f.z;
    float trace = m00 + m11 + m22;
    Quat q;
    if (trace > 0.0f) {
        float s = std::sqrt(trace + 1.0f) * 2.0f;
        q.w = 0.25f * s;
        q.x = (m21 - m12) / s;
        q.y = (m02 - m20) / s;
        q.z = (m10 - m01) / s;
    } else if (m00 > m11 && m00 > m22) {
        float s = std::sqrt(1.0f + m00 - m11 - m22) * 2.0f;
        q.w = (m21 - m12) / s;
        q.x = 0.25f * s;
        q.y = (m01 + m10) / s;
        q.z = (m02 + m20) / s;
    } else if (m11 > m22) {
        float s = std::sqrt(1.0f + m11 - m00 - m22) * 2.0f;
        q.w = (m02 - m20) / s;
        q.x = (m01 + m10) / s;
        q.y = 0.25f * s;
        q.z = (m12 + m21) / s;
    } else {
        float s = std::sqrt(1.0f + m22 - m00 - m11) * 2.0f;
        q.w = (m10 - m01) / s;
        q.x = (m02 + m20) / s;
        q.y = (m12 + m21) / s;
        q.z = 0.25f * s;
    }
    return q;
}

Quat QMul(Quat a, Quat b) {
    return {a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y, a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x,
            a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w, a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z};
}

Vec3 Rotate(Quat q, Vec3 v) {
    Vec3 u{q.x, q.y, q.z};
    Vec3 t = Mul(Cross(u, v), 2.0f);
    return Add(Add(v, Mul(t, q.w)), Cross(u, t));
}

Quat Inverse(Quat q) {
    float n = q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w;
    if (n < 1e-9f) return Quat{};
    return {-q.x / n, -q.y / n, -q.z / n, q.w / n};
}

Quat Slerp(Quat a, Quat b, float t) {
    float d = a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w;
    if (d < 0.0f) {
        b = {-b.x, -b.y, -b.z, -b.w};
        d = -d;
    }
    Quat r;
    if (d > 0.9995f) {
        r = {a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t, a.w + (b.w - a.w) * t};
    } else {
        float th = std::acos(std::clamp(d, -1.0f, 1.0f));
        float s = std::sin(th);
        float wa = std::sin((1.0f - t) * th) / s, wb = std::sin(t * th) / s;
        r = {a.x * wa + b.x * wb, a.y * wa + b.y * wb, a.z * wa + b.z * wb, a.w * wa + b.w * wb};
    }
    float n = std::sqrt(r.x * r.x + r.y * r.y + r.z * r.z + r.w * r.w);
    if (n < 1e-6f) return Quat{};
    return {r.x / n, r.y / n, r.z / n, r.w / n};
}

Color Hsv(float h, float s, float v, float a) {
    h = h - std::floor(h);
    float i = std::floor(h * 6.0f);
    float f = h * 6.0f - i;
    float p = v * (1 - s), q = v * (1 - f * s), t = v * (1 - (1 - f) * s);
    switch ((int)i % 6) {
    case 0: return {v, t, p, a};
    case 1: return {q, v, p, a};
    case 2: return {p, v, t, a};
    case 3: return {p, q, v, a};
    case 4: return {t, p, v, a};
    default: return {v, p, q, a};
    }
}

}
