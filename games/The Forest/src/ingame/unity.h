#pragma once
#include "ingame/mono.h"
#include <cmath>
#include <cstdint>
#include <initializer_list>
#include <string>
#include <type_traits>
#include <vector>

namespace un {

using mono::Class;
using mono::Field;
using mono::Method;
using mono::Object;

struct Vec2 {
    float x = 0, y = 0;
};

struct Vec3 {
    float x = 0, y = 0, z = 0;
};

struct Quat {
    float x = 0, y = 0, z = 0, w = 1;
};

struct Color {
    float r = 1, g = 1, b = 1, a = 1;
};

struct Rect {
    float x = 0, y = 0, w = 1, h = 1;
};

Class* Cls(const char* fullName);
Class* Cls(const char* assembly, const char* fullName);
void Missing(const std::string& what);
std::vector<std::string> TakeMissing();
void Reset();

struct Fn {
    const char* cls;
    const char* name;
    int argc;
    std::vector<std::string> sig;
    Method* m = nullptr;
    bool tried = false;

    Fn(const char* c, const char* n, int a) : cls(c), name(n), argc(a) {}
    Fn(const char* c, const char* n, std::initializer_list<const char*> s) : cls(c), name(n), argc(-1) {
        for (const char* p : s) sig.emplace_back(p);
    }
    Method* get();
    bool ok() { return get() != nullptr; }
    Object* Call(void* self, std::initializer_list<void*> args = {}, bool* okOut = nullptr);
    template <class T>
    T Val(void* self, std::initializer_list<void*> args = {}, T fallback = T{}) {
        bool good = false;
        Object* r = Call(self, args, &good);
        return good ? mono::Result<T>(r, fallback) : fallback;
    }
    bool Bool(void* self, std::initializer_list<void*> args = {}, bool fallback = false);
    Object* CallV(Object* self, std::initializer_list<void*> args = {}, bool* okOut = nullptr);
    template <class T>
    T ValV(Object* self, std::initializer_list<void*> args = {}, T fallback = T{}) {
        bool good = false;
        Object* r = CallV(self, args, &good);
        return good ? mono::Result<T>(r, fallback) : fallback;
    }
};

struct Fd {
    const char* cls;
    const char* name;
    Class* owner = nullptr;
    Field* f = nullptr;
    int off = -1;
    int size = 0;
    bool isStatic = false;
    bool tried = false;

    Fd(const char* c, const char* n) : cls(c), name(n) {}
    bool ok();
    template <class T>
    T Get(Object* o, T fallback = T{}) {
        if (!o || !ok() || isStatic || !Fits(sizeof(T))) return fallback;
        return mono::Get<T>(o, off);
    }
    template <class T>
    void Set(Object* o, T v) {
        static_assert(!std::is_pointer_v<T>);
        if (o && ok() && !isStatic && Fits(sizeof(T))) mono::Put<T>(o, off, v);
    }
    Object* Ref(Object* o);
    void SetRef(Object* o, Object* v);
    Object* Static();
    template <class T>
    T StaticVal(T fallback = T{}) {
        T v = fallback;
        if (ok() && isStatic && Fits(sizeof(T))) mono::StaticGet(owner, f, &v);
        return v;
    }
    bool Fits(size_t bytes);
};

struct Hold {
    uintptr_t h = 0;
    Hold() = default;
    Hold(const Hold&) = delete;
    Hold& operator=(const Hold&) = delete;
    Hold(Hold&& o) noexcept : h(o.h) { o.h = 0; }
    Hold& operator=(Hold&& o) noexcept {
        if (this != &o) {
            reset();
            h = o.h;
            o.h = 0;
        }
        return *this;
    }
    ~Hold() { reset(); }
    Object* get() const { return h ? mono::Pinned(h) : nullptr; }
    void set(Object* o) {
        if (h) mono::Unpin(h);
        h = o ? mono::Pin(o) : 0;
    }
    void reset() { set(nullptr); }
    bool held() const { return h != 0; }
};

bool Resolve(std::string& err);
bool Alive(Object* o);
bool IsA(Object* o, Class* type);
Object* TypeOf(Class* c);
Object* Str(const char* utf8);

Object* NewGameObject(const char* name);
Object* AddComponent(Object* go, Class* type);
Object* GetComponent(Object* compOrGo, Class* type);
std::vector<Object*> ComponentsInChildren(Object* compOrGo, Class* type, bool inactive);
void Destroy(Object* o);
Object* TransformOf(Object* compOrGo);
Object* GameObjectOf(Object* compOrGo);
void SetParent(Object* child, Object* parent, bool keepWorld);
Vec3 Position(Object* compOrGo);
void SetPosition(Object* compOrGo, Vec3 p);
Quat Rotation(Object* compOrGo);
void SetRotation(Object* compOrGo, Quat q);
void SetLocalPosition(Object* compOrGo, Vec3 p);
void SetLocalRotation(Object* compOrGo, Quat q);
void SetLocalScale(Object* compOrGo, Vec3 s);
Vec3 LossyScale(Object* compOrGo);
Vec3 Forward(Object* compOrGo);
Vec3 Up(Object* compOrGo);
Vec3 Right(Object* compOrGo);
void SetActive(Object* compOrGo, bool on);
bool ActiveInHierarchy(Object* compOrGo);
int Layer(Object* compOrGo);
void SetLayer(Object* compOrGo, int layer);
bool Enabled(Object* behaviour);
void SetEnabled(Object* behaviour, bool on);
std::string Name(Object* o);
int InstanceId(Object* o);
std::vector<Object*> FindAll(Class* type);
std::vector<Object*> ListItems(Object* list);
std::vector<Object*> ArrayItems(Object* array);
float DeltaTime();
int FrameCount();
float Realtime();
Object* MainCamera();
std::string LayerName(int layer);

inline Vec3 Add(Vec3 a, Vec3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline Vec3 Sub(Vec3 a, Vec3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline Vec3 Mul(Vec3 a, float k) { return {a.x * k, a.y * k, a.z * k}; }
inline float Dot(Vec3 a, Vec3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline Vec3 Cross(Vec3 a, Vec3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
inline float Len(Vec3 a) { return std::sqrt(Dot(a, a)); }
inline float Dist(Vec3 a, Vec3 b) { return Len(Sub(a, b)); }
inline Vec3 Norm(Vec3 a) {
    float l = Len(a);
    return l > 1e-6f ? Mul(a, 1.0f / l) : Vec3{};
}
inline Vec3 Lerp(Vec3 a, Vec3 b, float t) { return Add(a, Mul(Sub(b, a), t)); }
inline bool Finite(Vec3 a) { return std::isfinite(a.x) && std::isfinite(a.y) && std::isfinite(a.z); }

Quat LookRotation(Vec3 forward, Vec3 up);
Quat QMul(Quat a, Quat b);
Vec3 Rotate(Quat q, Vec3 v);
Quat Inverse(Quat q);
Quat Slerp(Quat a, Quat b, float t);
Color Hsv(float h, float s, float v, float a = 1.0f);

}
