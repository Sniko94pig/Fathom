#pragma once
#include <cstdint>
#include <cstring>
#include <initializer_list>
#include <string>
#include <string_view>
#include <vector>

namespace red {

struct Vec4 {
    float x = 0, y = 0, z = 0, w = 0;
};

struct Euler {
    float roll = 0, pitch = 0, yaw = 0;
};

struct GameRef {
    void* instance = nullptr;
    int8_t unk8 = 1;
    int64_t unk10 = 0;
};

enum class Kind : uint8_t {
    Name = 0,
    Fundamental = 1,
    Class = 2,
    Array = 3,
    Simple = 4,
    Enum = 5,
    StaticArray = 6,
    NativeArray = 7,
    Pointer = 8,
    Handle = 9,
    WeakHandle = 10,
    ResRef = 11,
    ResAsyncRef = 12,
    BitField = 13,
    Curve = 14,
    ScriptRef = 15,
    FixedArray = 16
};

uint64_t Name(std::string_view s);
uint64_t AddName(const char* s);
std::string NameText(uint64_t name);
uint64_t Tweak(std::string_view s);

bool BuildMatches(std::string& why);
bool Start(std::string& why);
bool Ready();
uintptr_t Base();
void* Address(uint32_t hash);
void* TickTarget();
void* InputTarget();
void* EngineD0();

void* Type(std::string_view name);
void* Class(std::string_view name);
void* ClassOf(void* object);
std::string ClassName(void* cls);
bool Is(void* object, void* cls);
bool Is(void* object, std::string_view cls);
void* Method(void* cls, std::string_view name, int params = -1);
void* Method(std::string_view cls, std::string_view name, int params = -1);
void* MethodOf(void* object, std::string_view name, int params = -1);
void* Global(std::string_view name, int params = -1);
bool GlobalsReady();
void* Overload(void* cls, std::string_view name, std::initializer_list<std::string_view> params, std::string_view ret = {});
void* Overload(std::string_view cls, std::string_view name, std::initializer_list<std::string_view> params, std::string_view ret = {});
void* GlobalOverload(std::string_view name, std::initializer_list<std::string_view> params, std::string_view ret = {});
std::string Candidates(std::string_view name);
void* Prop(void* cls, std::string_view name);
int ParamCount(void* func);
void* ParamType(void* func, int index);
bool ParamOut(void* func, int index);
void* ReturnType(void* func);
bool IsStatic(void* func);
bool IsNative(void* func);
std::string FuncName(void* func);
uint32_t SizeOf(void* type);
Kind KindOf(void* type);
std::string TypeName(void* type);
void* Inner(void* type);

bool EnumValue(std::string_view enumName, std::string_view value, int64_t& out);
int64_t EnumOr(std::string_view enumName, std::string_view value, int64_t fallback = -1);
std::string EnumName(std::string_view enumName, int64_t value);

class Value {
public:
    Value() = default;
    explicit Value(void* type);
    Value(Value&& o) noexcept;
    Value& operator=(Value&& o) noexcept;
    Value(const Value&) = delete;
    Value& operator=(const Value&) = delete;
    ~Value();

    void Reset();
    void* type() const { return t; }
    void* data() const { return p; }
    bool valid() const { return t && p; }
    uint32_t size() const;
    void* Object() const;
    bool Alive() const;
    Value Copy() const;
    template <typename T>
    T& As() const {
        return *reinterpret_cast<T*>(p);
    }
    template <typename T>
    T Get() const {
        T v{};
        if (p && size() >= sizeof(T)) std::memcpy(&v, p, sizeof(T));
        return v;
    }

private:
    void* t = nullptr;
    void* p = nullptr;
    bool heap = false;
    alignas(16) uint8_t small[64]{};
};

struct Arg {
    const void* ptr = nullptr;
    uint32_t size = 0;
    int64_t num = 0;
    double real = 0;
    int mode = 0;
};

template <typename T>
inline Arg A(const T& v) {
    Arg a;
    a.ptr = &v;
    a.size = (uint32_t)sizeof(T);
    return a;
}

inline Arg A(const Value& v) {
    Arg a;
    a.ptr = v.data();
    a.size = v.size();
    return a;
}

inline Arg N(int64_t v) {
    Arg a;
    a.mode = 1;
    a.num = v;
    return a;
}

inline Arg F(double v) {
    Arg a;
    a.mode = 2;
    a.real = v;
    return a;
}

inline Arg R(const void* p, uint32_t size) {
    Arg a;
    a.ptr = p;
    a.size = size;
    return a;
}

inline Arg Null() {
    Arg a;
    a.mode = 3;
    return a;
}

bool Call(void* func, void* self, std::initializer_list<Arg> args, Value* out = nullptr);
Value CallV(void* func, void* self, std::initializer_list<Arg> args);
bool CallRaw(void* func, void* self, const std::vector<Arg>& args, Value* out);

struct ContextScope {
    explicit ContextScope(void* object);
    ~ContextScope();
    ContextScope(const ContextScope&) = delete;
    ContextScope& operator=(const ContextScope&) = delete;
    void* prev;
};

Value New(std::string_view cls);
Value MakeString(const char* text);
std::string StringText(const void* cstring);
Value Wrap(void* object, void* handleType = nullptr);
Value Weak(void* object);

void* FieldPtr(void* object, void* prop);
void* FieldType(void* object, std::string_view name);
bool SetNum(void* object, std::string_view name, int64_t v);
bool SetReal(void* object, std::string_view name, double v);
bool GetNum(void* object, std::string_view name, int64_t& v);
bool GetReal(void* object, std::string_view name, double& v);
void* Field(void* object, std::string_view name);
template <typename T>
inline bool GetField(void* object, std::string_view name, T& out) {
    void* p = Field(object, name);
    if (!p) return false;
    std::memcpy(&out, p, sizeof(T));
    return true;
}

void* GameInstance();
GameRef Game();
void* System(std::string_view cls);

bool Readable(const void* p, size_t n);
bool Safe(void (*fn)(void*), void* ctx);

}
