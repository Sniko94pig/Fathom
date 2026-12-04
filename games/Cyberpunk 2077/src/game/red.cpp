#include "game/red.h"
#include "ingame/log.h"
#include <windows.h>
#include <algorithm>
#include <cstdio>
#include <malloc.h>
#include <mutex>
#include <unordered_map>
#include <unordered_set>

namespace red {

namespace {

constexpr uint32_t kRttiGet = 0x4A610F64;
constexpr uint32_t kEngine = 0x97F209D6;
constexpr uint32_t kExecScripted = 0xE1F920D6;
constexpr uint32_t kExecNative = 0xE1321AEB;
constexpr uint32_t kStackVtbl = 0x349A0EE1;
constexpr uint32_t kCreate = 0x5A800F1D;
constexpr uint32_t kHandleCtor = 0xBA0C115D;
constexpr uint32_t kNameAdd = 0xA00C9B;
constexpr uint32_t kNameGet = 0x68DF07DC;
constexpr uint32_t kStrCtor = 0xC81F0AAB;
constexpr uint32_t kGetProp = 0x8F031512;
constexpr uint32_t kInitProps = 2257327441u;
constexpr uint32_t kDefaults = 2547979664u;
constexpr uint32_t kRunningTick = 3592689218u;
constexpr uint32_t kInputUpdate = 261693736u;

using RttiGetFn = void* (*)();
using ExecScriptedFn = bool (*)(void*, void*, void*);
using ExecNativeFn = bool (*)(void*, void*);
using CreateFn = void* (*)(void*, uint32_t, bool);
using HandleCtorFn = void* (*)(void*, void*);
using NameAddFn = uint64_t* (*)(uint64_t*, const char*);
using NameGetFn = const char* (*)(const uint64_t*);
using StrCtorFn = void* (*)(void*, const char*);
using GetPropFn = void* (*)(void*, uint64_t);
using InitPropsFn = void (*)(void*, void*);

struct StackType {
    void* type;
    void* value;
};

struct Stack {
    void* vtbl;
    int64_t unk08;
    void* unk10;
    void* context18;
    void* context20;
    void* unk28;
    StackType* args;
    uint32_t argsCount;
    StackType* result;
    uint8_t pad48[0x10];
};
static_assert(sizeof(Stack) == 0x58, "stack size");

struct DynArr {
    void** entries;
    uint32_t capacity;
    uint32_t size;
};

struct MapNode {
    uint32_t next;
    uint32_t hashed;
    uint64_t key;
    void* value;
};

struct HashMapRaw {
    uint32_t* index;
    uint32_t size;
    uint32_t capacity;
    uint8_t* nodes;
    uint32_t nodeCapacity;
    uint32_t stride;
    uint32_t nextIdx;
    uint32_t nodeSize;
    uintptr_t allocator;
};

std::unordered_map<uint32_t, void*> addrs;
bool ready = false;
uintptr_t base = 0;
RttiGetFn rttiGet = nullptr;
ExecScriptedFn execScripted = nullptr;
ExecNativeFn execNative = nullptr;
void* stackVtbl = nullptr;
CreateFn createFn = nullptr;
HandleCtorFn handleCtor = nullptr;
NameAddFn nameAdd = nullptr;
NameGetFn nameGet = nullptr;
StrCtorFn strCtor = nullptr;
GetPropFn getProp = nullptr;
InitPropsFn initProps = nullptr;
InitPropsFn assignDefaults = nullptr;
void** enginePtr = nullptr;
void* iscriptable = nullptr;
thread_local void* callerContext = nullptr;
void* stringType = nullptr;
void* genericHandle = nullptr;
std::mutex cacheLock;
std::unordered_map<std::string, void*> typeCache;
std::unordered_map<std::string, void*> classCache;
std::unordered_map<std::string, std::vector<void*>> globals;
std::unordered_set<void*> globalSet;
bool globalsBuilt = false;
ULONGLONG globalsTried = 0;
std::unordered_map<std::string, void*> enumCache;

template <typename R, typename... A>
R Virt(void* obj, int index, A... a) {
    auto fn = (R(*)(void*, A...))((*(void***)obj)[index]);
    return fn(obj, a...);
}

uint32_t Crc32(const void* data, size_t n) {
    static uint32_t table[256];
    static bool built = false;
    if (!built) {
        for (uint32_t i = 0; i < 256; ++i) {
            uint32_t c = i;
            for (int k = 0; k < 8; ++k) c = (c & 1) ? 0xEDB88320u ^ (c >> 1) : c >> 1;
            table[i] = c;
        }
        built = true;
    }
    uint32_t c = 0xFFFFFFFFu;
    const uint8_t* p = (const uint8_t*)data;
    for (size_t i = 0; i < n; ++i) c = table[(c ^ p[i]) & 0xFF] ^ (c >> 8);
    return c ^ 0xFFFFFFFFu;
}

std::wstring ExeFolder() {
    wchar_t path[MAX_PATH * 2] = {};
    GetModuleFileNameW(nullptr, path, MAX_PATH * 2);
    std::wstring p(path);
    return p.substr(0, p.find_last_of(L"\\/"));
}

struct Section {
    uint32_t start;
    uint32_t size;
};

std::vector<Section> Sections(uintptr_t module, uint32_t& stamp) {
    std::vector<Section> out;
    auto dos = (IMAGE_DOS_HEADER*)module;
    auto nt = (IMAGE_NT_HEADERS64*)(module + dos->e_lfanew);
    stamp = nt->FileHeader.TimeDateStamp;
    auto sec = IMAGE_FIRST_SECTION(nt);
    for (int i = 0; i < nt->FileHeader.NumberOfSections; ++i) out.push_back({sec[i].VirtualAddress, sec[i].Misc.VirtualSize});
    return out;
}

bool ParseNumber(const char* s, const char* end, uint64_t& out, int radix) {
    uint64_t v = 0;
    bool any = false;
    for (; s < end; ++s) {
        int d;
        char c = *s;
        if (c >= '0' && c <= '9') d = c - '0';
        else if (radix == 16 && c >= 'a' && c <= 'f') d = c - 'a' + 10;
        else if (radix == 16 && c >= 'A' && c <= 'F') d = c - 'A' + 10;
        else break;
        v = v * radix + d;
        any = true;
    }
    out = v;
    return any;
}

const char* Find(const char* hay, const char* end, const char* needle) {
    size_t n = std::strlen(needle);
    if ((size_t)(end - hay) < n) return nullptr;
    const char* last = end - n;
    for (const char* p = hay; p <= last;) {
        const void* hit = std::memchr(p, needle[0], (size_t)(last - p) + 1);
        if (!hit) return nullptr;
        p = (const char*)hit;
        if (std::memcmp(p, needle, n) == 0) return p;
        ++p;
    }
    return nullptr;
}

bool StampMatches(const char* b, const char* end, uint32_t stamp, std::string& why) {
    const char* key = "\"Linker map timestamp\": \"";
    const char* ts = Find(b, end, key);
    uint64_t v = 0;
    if (!ts || !ParseNumber(ts + std::strlen(key), end, v, 16)) {
        why = "the game's address file cyberpunk2077_addresses.json has no build stamp";
        return false;
    }
    if ((uint32_t)v != stamp) {
        char text[160];
        std::snprintf(text, sizeof(text),
                      "the game's address file cyberpunk2077_addresses.json is for build %08x but the game exe is build %08x", (uint32_t)v,
                      stamp);
        why = text;
        return false;
    }
    return true;
}

bool LoadAddresses(const std::vector<uint32_t>& wanted, std::string& why) {
    std::wstring path = ExeFolder() + L"\\cyberpunk2077_addresses.json";
    HANDLE f = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING,
                           FILE_FLAG_SEQUENTIAL_SCAN, nullptr);
    if (f == INVALID_HANDLE_VALUE) {
        why = "the game's address file cyberpunk2077_addresses.json was not found";
        return false;
    }
    uint32_t stamp = 0;
    std::vector<Section> sections = Sections(base, stamp);
    std::unordered_map<uint32_t, bool> want;
    for (uint32_t h : wanted) want[h] = true;
    const size_t chunk = 4 << 20, keep = 4096;
    std::vector<char> buf(chunk + keep);
    size_t have = 0;
    bool first = true;
    bool eof = false;
    size_t found = 0;
    while (!eof) {
        DWORD got = 0;
        if (!ReadFile(f, buf.data() + have, (DWORD)chunk, &got, nullptr)) break;
        if (got == 0) eof = true;
        size_t total = have + got;
        const char* b = buf.data();
        const char* end = b + total;
        if (first) {
            first = false;
            if (!StampMatches(b, end, stamp, why)) {
                CloseHandle(f);
                return false;
            }
            LOG("address file matches the game exe (%08x)", stamp);
        }
        const char* limit = eof ? end : end - keep;
        const char* p = b;
        while (p < limit) {
            const char* h = Find(p, end, "{\"hash\": \"");
            if (!h || h >= limit) break;
            const char* close = (const char*)std::memchr(h, '}', (size_t)(end - h));
            if (!close) break;
            uint64_t hash = 0;
            ParseNumber(h + 10, close, hash, 10);
            if (want.count((uint32_t)hash)) {
                const char* o = Find(h, close, "\"offset\": \"");
                if (o) {
                    o += 11;
                    uint64_t seg = 0, off = 0;
                    ParseNumber(o, close, seg, 16);
                    const char* colon = (const char*)std::memchr(o, ':', (size_t)(close - o));
                    if (colon) ParseNumber(colon + 1, close, off, 16);
                    if (seg >= 1 && seg <= sections.size() && off < sections[(size_t)seg - 1].size) {
                        if (!addrs.count((uint32_t)hash)) ++found;
                        addrs[(uint32_t)hash] = (void*)(base + sections[(size_t)seg - 1].start + off);
                    } else {
                        LOG("address file: %u points outside the game exe (%llx:%llx), skipped", (uint32_t)hash, (unsigned long long)seg,
                            (unsigned long long)off);
                    }
                }
            }
            p = close + 1;
        }
        size_t consumed = (size_t)(p - b);
        if (consumed > total) consumed = total;
        size_t rest = total - consumed;
        if (rest > keep && !eof) {
            consumed = total - keep;
            rest = keep;
        }
        std::memmove(buf.data(), b + consumed, rest);
        have = rest;
        if (found >= want.size()) break;
    }
    CloseHandle(f);
    LOG("address file: %zu of %zu functions found", found, want.size());
    return true;
}

void* A(uint32_t h) {
    auto it = addrs.find(h);
    return it == addrs.end() ? nullptr : it->second;
}

void* Rtti() { return rttiGet ? rttiGet() : nullptr; }

bool ExecGuarded(void* func, Stack* st, bool native, bool& ok) {
    __try {
        ok = native ? execNative(func, st) : execScripted(func, st, nullptr);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = false;
        return false;
    }
}

bool ConstructGuarded(void* type, void* p) {
    __try {
        Virt<void>(type, 7, p);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

bool DestructGuarded(void* type, void* p) {
    __try {
        Virt<void>(type, 8, p);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

bool AssignGuarded(void* type, void* dst, const void* src) {
    __try {
        Virt<void>(type, 10, dst, src);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}


const char* NameGetGuarded(uint64_t name) {
    __try {
        return nameGet(&name);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return nullptr;
    }
}

void* GetPropGuarded(void* c, uint64_t n) {
    __try {
        return getProp(c, n);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return nullptr;
    }
}

void* CreateGuarded(void* c, uint32_t size) {
    __try {
        return createFn(c, size, true);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return nullptr;
    }
}

bool HandleCtorGuarded(void* h, void* inst) {
    __try {
        handleCtor(h, inst);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

bool StrCtorGuarded(void* s, const char* text) {
    __try {
        strCtor(s, text);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

bool InitPropsGuarded(void* cls, void* obj) {
    __try {
        initProps(cls, obj);
        if (assignDefaults) assignDefaults(cls, obj);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

void* SystemGuarded(void* gi, void* c) {
    __try {
        return Virt<void*>(gi, 1, c);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return nullptr;
    }
}

void* NativeTypeGuarded(void* object) {
    __try {
        return Virt<void*>(object, 0);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return nullptr;
    }
}

uint32_t AlignGuarded(void* type) {
    __try {
        return Virt<uint32_t>(type, 3);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 8;
    }
}

uint64_t ReadName(void* p) { return p ? *(uint64_t*)p : 0; }

uint64_t TypeNameHash(void* type) {
    if (!type) return 0;
    uint64_t out = 0;
    __try {
        Virt<uint64_t*>(type, 1, &out);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        out = 0;
    }
    return out;
}

void BuildGlobals() {
    if (globalsBuilt) return;
    ULONGLONG now = GetTickCount64();
    if (globalsTried && now - globalsTried < 1000) return;
    globalsTried = now;
    void* rtti = Rtti();
    if (!rtti) return;
    auto* map = (HashMapRaw*)((uint8_t*)rtti + 0xA0);
    if (!map->index || !map->nodes || map->stride < sizeof(MapNode)) return;
    globalSet.clear();
    globals.clear();
    for (uint32_t b = 0; b < map->capacity; ++b) {
        uint32_t idx = map->index[b];
        int guard = 0;
        while (idx != 0xFFFFFFFFu && idx < map->nodeCapacity && guard++ < 4096) {
            auto* node = (MapNode*)(map->nodes + (size_t)idx * map->stride);
            void* fn = node->value;
            if (fn) {
                globalSet.insert(fn);
                std::string shortName = NameText(*(uint64_t*)((uint8_t*)fn + 0x10));
                std::string fullName = NameText(*(uint64_t*)((uint8_t*)fn + 0x08));
                size_t semi = fullName.find(';');
                std::string prefix = semi == std::string::npos ? fullName : fullName.substr(0, semi);
                if (!shortName.empty() && shortName[0] != '#') globals[shortName].push_back(fn);
                if (!prefix.empty() && prefix != shortName && prefix[0] != '#') globals[prefix].push_back(fn);
            }
            idx = node->next;
        }
    }
    if (globals.empty()) return;
    globalsBuilt = true;
    LOG("global script functions indexed: %zu names", globals.size());
}

uint64_t ScriptNameGuarded(void* rtti, uint64_t native) {
    uint64_t out = 0;
    __try {
        Virt<uint64_t*>(rtti, 35, &out, native);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        out = 0;
    }
    return out;
}

uint64_t ScriptNameOf(uint64_t native) {
    void* rtti = Rtti();
    if (!rtti || !native) return native;
    uint64_t s = ScriptNameGuarded(rtti, native);
    return s ? s : native;
}

void* Owner(void* fn) { return *(void**)((uint8_t*)fn + 0xF0); }

bool InGlobals(void* fn) {
    std::lock_guard<std::mutex> g(cacheLock);
    BuildGlobals();
    return globalSet.count(fn) != 0;
}

template <typename Match>
void* ScriptStatic(void* cls, std::string_view name, Match match) {
    if (!cls) return nullptr;
    std::vector<void*> chain;
    for (void* c = cls; c && chain.size() < 64; c = *(void**)((uint8_t*)c + 0x10)) chain.push_back(c);
    std::vector<void*> loose, named;
    {
        std::lock_guard<std::mutex> g(cacheLock);
        BuildGlobals();
        auto it = globals.find(std::string(name));
        if (it != globals.end()) loose = it->second;
        for (void* c : chain) {
            uint64_t native = *(uint64_t*)((uint8_t*)c + 0x18);
            uint64_t script = ScriptNameOf(native);
            std::vector<uint64_t> owners{native};
            if (script && script != native) owners.push_back(script);
            for (uint64_t cn : owners) {
                std::string owner = NameText(cn);
                if (owner.empty() || owner[0] == '#') continue;
                for (const char* sep : {"::", "."}) {
                    auto q = globals.find(owner + sep + std::string(name));
                    if (q != globals.end()) named.insert(named.end(), q->second.begin(), q->second.end());
                }
            }
        }
    }
    for (void* c : chain) {
        for (void* fn : loose)
            if (Owner(fn) == c && match(fn)) return fn;
        for (void* fn : named)
            if (Owner(fn) == c && match(fn)) return fn;
    }
    for (void* fn : named)
        if (match(fn)) return fn;
    return nullptr;
}

void* Lookup(std::unordered_map<std::string, void*>& cache, std::string_view name, void* (*fn)(std::string_view)) {
    std::string key(name);
    {
        std::lock_guard<std::mutex> g(cacheLock);
        auto it = cache.find(key);
        if (it != cache.end()) return it->second;
    }
    void* v = fn(name);
    std::lock_guard<std::mutex> g(cacheLock);
    cache[key] = v;
    return v;
}

void* TypeRaw(std::string_view name) {
    void* rtti = Rtti();
    if (!rtti) return nullptr;
    uint64_t n = Name(name);
    void* t = Virt<void*>(rtti, 0, n);
    if (!t) t = Virt<void*>(rtti, 33, n);
    if (!t) t = Virt<void*>(rtti, 34, n);
    return t;
}

void* ClassRaw(std::string_view name) {
    void* rtti = Rtti();
    if (!rtti) return nullptr;
    uint64_t n = Name(name);
    void* c = Virt<void*>(rtti, 33, n);
    if (!c) c = Virt<void*>(rtti, 2, n);
    return c;
}

void* EnumRaw(std::string_view name) {
    void* rtti = Rtti();
    if (!rtti) return nullptr;
    uint64_t n = Name(name);
    void* e = Virt<void*>(rtti, 34, n);
    if (!e) e = Virt<void*>(rtti, 3, n);
    return e;
}

bool FuncMatches(void* fn, uint64_t shortName, int params) {
    if (!fn) return false;
    if (*(uint64_t*)((uint8_t*)fn + 0x10) != shortName) return false;
    return params < 0 || ParamCount(fn) == params;
}

}

uint64_t Name(std::string_view s) {
    uint64_t h = 0xCBF29CE484222325ull;
    for (char c : s) {
        h ^= (uint8_t)c;
        h *= 0x100000001B3ull;
    }
    if (s.empty() || s == "None") return 0;
    return h;
}

uint64_t AddName(const char* s) {
    uint64_t out = 0;
    if (nameAdd && s) nameAdd(&out, s);
    if (!out) out = Name(s ? s : "");
    return out;
}

std::string NameText(uint64_t name) {
    if (!name) return "None";
    if (nameGet) {
        const char* s = NameGetGuarded(name);
        if (s && *s) return s;
    }
    char buf[32];
    std::snprintf(buf, sizeof(buf), "#%016llx", (unsigned long long)name);
    return buf;
}

uint64_t Tweak(std::string_view s) {
    uint64_t crc = Crc32(s.data(), s.size());
    return crc | ((uint64_t)(s.size() & 0xFF) << 32);
}

bool BuildMatches(std::string& why) {
    uint32_t stamp = 0;
    Sections((uintptr_t)GetModuleHandleW(nullptr), stamp);
    std::wstring path = ExeFolder() + L"\\cyberpunk2077_addresses.json";
    HANDLE f = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr);
    if (f == INVALID_HANDLE_VALUE) {
        why = "the game's address file cyberpunk2077_addresses.json was not found";
        return false;
    }
    char head[4096];
    DWORD got = 0;
    BOOL ok = ReadFile(f, head, sizeof(head), &got, nullptr);
    CloseHandle(f);
    if (!ok) got = 0;
    return StampMatches(head, head + got, stamp, why);
}

bool Start(std::string& why) {
    if (ready) return true;
    base = (uintptr_t)GetModuleHandleW(nullptr);
    std::vector<uint32_t> wanted = {kRttiGet,  kEngine,    kExecScripted, kExecNative, kStackVtbl,   kCreate,     kHandleCtor, kNameAdd,
                                    kNameGet,  kStrCtor,   kGetProp,      kInitProps,  kDefaults,    kRunningTick, kInputUpdate,
                                    0x36800DE4u, 0x5A7D28A9u, 0x39532858u};
    if (!LoadAddresses(wanted, why)) return false;
    rttiGet = (RttiGetFn)A(kRttiGet);
    enginePtr = (void**)A(kEngine);
    execScripted = (ExecScriptedFn)A(kExecScripted);
    execNative = (ExecNativeFn)A(kExecNative);
    stackVtbl = A(kStackVtbl);
    createFn = (CreateFn)A(kCreate);
    handleCtor = (HandleCtorFn)A(kHandleCtor);
    nameAdd = (NameAddFn)A(kNameAdd);
    nameGet = (NameGetFn)A(kNameGet);
    strCtor = (StrCtorFn)A(kStrCtor);
    getProp = (GetPropFn)A(kGetProp);
    initProps = (InitPropsFn)A(kInitProps);
    assignDefaults = (InitPropsFn)A(kDefaults);
    const char* missing = !rttiGet ? "script system" : !execScripted || !execNative ? "script call" : !stackVtbl ? "call stack"
                        : !enginePtr ? "game engine" : !createFn || !handleCtor ? "object creation" : !getProp ? "fields"
                        : !A(kRunningTick) ? "game update" : nullptr;
    if (missing) {
        why = std::string("the game's ") + missing + " function was not found in the address file";
        return false;
    }
    void* rtti = Rtti();
    if (!rtti) {
        why = "the game's script system is not ready";
        return false;
    }
    iscriptable = Class("IScriptable");
    stringType = Type("String");
    genericHandle = Type("handle:IScriptable");
    void* gi = Type("ScriptGameInstance");
    if (!iscriptable || !stringType) {
        why = "the game's script types were not found";
        return false;
    }
    if (gi && SizeOf(gi) != sizeof(GameRef)) LOG("ScriptGameInstance is %u bytes, expected %zu", SizeOf(gi), sizeof(GameRef));
    ready = true;
    LOG("script system ready at %p, engine pointer at %p", rtti, (void*)enginePtr);
    return true;
}

bool Ready() { return ready; }

uintptr_t Base() { return base; }

void* Address(uint32_t hash) { return A(hash); }

void* TickTarget() { return A(kRunningTick); }

void* InputTarget() { return A(kInputUpdate); }

void* EngineD0() {
    if (!enginePtr || !*enginePtr) return nullptr;
    void* d0 = nullptr;
    if (!Readable((uint8_t*)*enginePtr + 0xF0, 8)) return nullptr;
    d0 = *(void**)((uint8_t*)*enginePtr + 0xF0);
    return d0;
}

void* Type(std::string_view name) { return Lookup(typeCache, name, &TypeRaw); }

void* Class(std::string_view name) { return Lookup(classCache, name, &ClassRaw); }

void* ClassOf(void* object) {
    if (!object) return nullptr;
    void* t = *(void**)((uint8_t*)object + 0x30);
    if (t) return t;
    return NativeTypeGuarded(object);
}

std::string ClassName(void* cls) { return cls ? NameText(*(uint64_t*)((uint8_t*)cls + 0x18)) : std::string("null"); }

bool Is(void* object, void* cls) {
    if (!object || !cls) return false;
    void* c = ClassOf(object);
    for (int i = 0; c && i < 64; ++i) {
        if (c == cls) return true;
        c = *(void**)((uint8_t*)c + 0x10);
    }
    return false;
}

bool Is(void* object, std::string_view cls) { return Is(object, Class(cls)); }

void* Method(void* cls, std::string_view name, int params) {
    if (!cls) return nullptr;
    uint64_t n = Name(name);
    bool full = name.find(';') != std::string_view::npos;
    for (void* c = cls; c; c = *(void**)((uint8_t*)c + 0x10)) {
        for (int list : {0x58, 0x48}) {
            auto* arr = (DynArr*)((uint8_t*)c + list);
            for (uint32_t i = 0; i < arr->size; ++i) {
                void* fn = arr->entries[i];
                if (!fn) continue;
                if (full) {
                    if (*(uint64_t*)((uint8_t*)fn + 0x08) == n) return fn;
                } else if (FuncMatches(fn, n, params)) {
                    return fn;
                }
            }
        }
    }
    if (full) return nullptr;
    for (void* c = cls; c; c = *(void**)((uint8_t*)c + 0x10)) {
        for (int list : {0x58, 0x48}) {
            auto* arr = (DynArr*)((uint8_t*)c + list);
            for (uint32_t i = 0; i < arr->size; ++i) {
                void* fn = arr->entries[i];
                if (!fn || (params >= 0 && ParamCount(fn) != params)) continue;
                std::string fname = NameText(*(uint64_t*)((uint8_t*)fn + 0x08));
                size_t semi = fname.find(';');
                if (semi != std::string::npos && std::string_view(fname).substr(0, semi) == name) return fn;
            }
        }
    }
    return ScriptStatic(cls, name, [params](void* fn) { return params < 0 || ParamCount(fn) == params; });
}

void* Method(std::string_view cls, std::string_view name, int params) { return Method(Class(cls), name, params); }

void* MethodOf(void* object, std::string_view name, int params) {
    void* cls = ClassOf(object);
    if (!cls) return nullptr;
    static std::mutex lock;
    static std::unordered_map<uint64_t, void*> cache;
    uint64_t key = (uint64_t)(uintptr_t)cls * 31 + Name(name) * 7 + (uint64_t)(params + 1);
    {
        std::lock_guard<std::mutex> g(lock);
        auto it = cache.find(key);
        if (it != cache.end()) return it->second;
    }
    void* f = Method(cls, name, params);
    std::lock_guard<std::mutex> g(lock);
    cache[key] = f;
    return f;
}

void* Global(std::string_view name, int params) {
    if (name.find(';') != std::string_view::npos) {
        void* rtti = Rtti();
        return rtti ? Virt<void*>(rtti, 6, Name(name)) : nullptr;
    }
    {
        std::lock_guard<std::mutex> g(cacheLock);
        BuildGlobals();
        auto it = globals.find(std::string(name));
        if (it != globals.end())
            for (void* fn : it->second)
                if (params < 0 || ParamCount(fn) == params) return fn;
    }
    void* rtti = Rtti();
    return rtti ? Virt<void*>(rtti, 6, Name(name)) : nullptr;
}

std::string Candidates(std::string_view name) {
    std::vector<void*> list;
    {
        std::lock_guard<std::mutex> g(cacheLock);
        BuildGlobals();
        auto it = globals.find(std::string(name));
        if (it != globals.end()) list = it->second;
    }
    std::string out;
    size_t shown = 0;
    for (void* fn : list) {
        if (shown++ == 4) {
            out += ", and " + std::to_string(list.size() - 4) + " more";
            break;
        }
        if (!out.empty()) out += ", ";
        out += FuncName(fn) + " with " + std::to_string(ParamCount(fn)) + (IsStatic(fn) ? " static" : "") + (IsNative(fn) ? " native" : "");
        void* owner = Owner(fn);
        if (owner && Readable((uint8_t*)owner + 0x18, 8)) out += " of " + NameText(*(uint64_t*)((uint8_t*)owner + 0x18));
    }
    return out.empty() ? std::string("nothing with that name in the global list") : "global list has " + out;
}

namespace {

bool TypeIs(void* t, std::string_view want) {
    if (!t) return false;
    void* w = Class(want);
    if (!w) w = Type(want);
    void* in = Inner(t);
    if (w && (t == w || in == w)) return true;
    uint64_t wn = Name(want);
    for (void* x : {t, in}) {
        if (!x) continue;
        uint64_t n = TypeNameHash(x);
        if (n && (n == wn || ScriptNameOf(n) == wn)) return true;
    }
    return false;
}

bool Signature(void* fn, std::initializer_list<std::string_view> params, std::string_view ret) {
    if (ParamCount(fn) != (int)params.size()) return false;
    int i = 0;
    for (std::string_view p : params)
        if (!TypeIs(ParamType(fn, i++), p)) return false;
    if (!ret.empty() && !TypeIs(ReturnType(fn), ret)) return false;
    return true;
}

bool NameIs(void* fn, uint64_t shortName, std::string_view name) {
    if (*(uint64_t*)((uint8_t*)fn + 0x10) == shortName) return true;
    std::string full = NameText(*(uint64_t*)((uint8_t*)fn + 0x08));
    size_t semi = full.find(';');
    return semi != std::string::npos && std::string_view(full).substr(0, semi) == name;
}

}

void* Overload(void* cls, std::string_view name, std::initializer_list<std::string_view> params, std::string_view ret) {
    if (!cls) return nullptr;
    uint64_t n = Name(name);
    for (void* c = cls; c; c = *(void**)((uint8_t*)c + 0x10)) {
        for (int list : {0x58, 0x48}) {
            auto* arr = (DynArr*)((uint8_t*)c + list);
            for (uint32_t i = 0; i < arr->size; ++i) {
                void* fn = arr->entries[i];
                if (fn && NameIs(fn, n, name) && Signature(fn, params, ret)) return fn;
            }
        }
    }
    return ScriptStatic(cls, name, [&](void* fn) { return Signature(fn, params, ret); });
}

void* Overload(std::string_view cls, std::string_view name, std::initializer_list<std::string_view> params, std::string_view ret) {
    return Overload(Class(cls), name, params, ret);
}

void* GlobalOverload(std::string_view name, std::initializer_list<std::string_view> params, std::string_view ret) {
    std::vector<void*> list;
    {
        std::lock_guard<std::mutex> g(cacheLock);
        BuildGlobals();
        auto it = globals.find(std::string(name));
        if (it != globals.end()) list = it->second;
    }
    for (void* fn : list)
        if (Signature(fn, params, ret)) return fn;
    return nullptr;
}

void* Prop(void* cls, std::string_view name) {
    if (!cls || !getProp) return nullptr;
    uint64_t n = Name(name);
    for (void* c = cls; c; c = *(void**)((uint8_t*)c + 0x10)) {
        void* p = GetPropGuarded(c, n);
        if (p) return p;
    }
    return nullptr;
}

int ParamCount(void* func) { return func ? (int)*(uint32_t*)((uint8_t*)func + 0x34) : 0; }

void* ParamType(void* func, int index) {
    if (!func || index < 0 || index >= ParamCount(func)) return nullptr;
    void** entries = *(void***)((uint8_t*)func + 0x28);
    void* prop = entries[index];
    return prop ? *(void**)prop : nullptr;
}

bool ParamOut(void* func, int index) {
    if (!func || index < 0 || index >= ParamCount(func)) return false;
    void** entries = *(void***)((uint8_t*)func + 0x28);
    void* prop = entries[index];
    uint64_t flags = prop ? *(uint64_t*)((uint8_t*)prop + 0x28) : 0;
    return (flags >> 9) & 1;
}

void* ReturnType(void* func) {
    if (!func) return nullptr;
    void* prop = *(void**)((uint8_t*)func + 0x18);
    return prop ? *(void**)prop : nullptr;
}

bool IsStatic(void* func) { return func && ((*(uint32_t*)((uint8_t*)func + 0xA8)) & 2); }

bool IsNative(void* func) { return func && ((*(uint32_t*)((uint8_t*)func + 0xA8)) & 1); }

std::string FuncName(void* func) { return func ? NameText(*(uint64_t*)((uint8_t*)func + 0x08)) : std::string("null"); }

uint32_t SizeOf(void* type) { return type ? Virt<uint32_t>(type, 2) : 0; }

Kind KindOf(void* type) { return type ? (Kind)Virt<uint8_t>(type, 4) : Kind::Name; }

std::string TypeName(void* type) { return NameText(TypeNameHash(type)); }

void* Inner(void* type) {
    if (!type) return nullptr;
    Kind k = KindOf(type);
    if (k == Kind::Handle || k == Kind::WeakHandle || k == Kind::Array || k == Kind::StaticArray || k == Kind::NativeArray ||
        k == Kind::Pointer || k == Kind::ScriptRef)
        return *(void**)((uint8_t*)type + 0x10);
    return nullptr;
}

bool EnumValue(std::string_view enumName, std::string_view value, int64_t& out) {
    void* e = Lookup(enumCache, enumName, &EnumRaw);
    if (!e) return false;
    uint64_t want = Name(value);
    auto* names = (DynArr*)((uint8_t*)e + 0x28);
    auto* values = (DynArr*)((uint8_t*)e + 0x38);
    for (uint32_t i = 0; i < names->size && i < values->size; ++i) {
        if (((uint64_t*)names->entries)[i] == want) {
            out = ((int64_t*)values->entries)[i];
            return true;
        }
    }
    auto* aliasNames = (DynArr*)((uint8_t*)e + 0x48);
    auto* aliasValues = (DynArr*)((uint8_t*)e + 0x58);
    for (uint32_t i = 0; i < aliasNames->size && i < aliasValues->size; ++i) {
        if (((uint64_t*)aliasNames->entries)[i] == want) {
            out = ((int64_t*)aliasValues->entries)[i];
            return true;
        }
    }
    return false;
}

int64_t EnumOr(std::string_view enumName, std::string_view value, int64_t fallback) {
    int64_t v = 0;
    if (EnumValue(enumName, value, v)) return v;
    LOG("enum value %.*s.%.*s not found", (int)enumName.size(), enumName.data(), (int)value.size(), value.data());
    return fallback;
}

std::string EnumName(std::string_view enumName, int64_t value) {
    void* e = Lookup(enumCache, enumName, &EnumRaw);
    if (!e) return std::to_string(value);
    auto* names = (DynArr*)((uint8_t*)e + 0x28);
    auto* values = (DynArr*)((uint8_t*)e + 0x38);
    for (uint32_t i = 0; i < names->size && i < values->size; ++i)
        if (((int64_t*)values->entries)[i] == value) return NameText(((uint64_t*)names->entries)[i]);
    return std::to_string(value);
}

Value::Value(void* type) : t(type) {
    if (!t) return;
    uint32_t sz = SizeOf(t);
    uint32_t al = std::max<uint32_t>(8, AlignGuarded(t));
    if (sz <= sizeof(small) && al <= 16) {
        p = small;
        heap = false;
    } else {
        p = _aligned_malloc(std::max<uint32_t>(sz, 1), al);
        heap = true;
    }
    if (!p) {
        t = nullptr;
        return;
    }
    std::memset(p, 0, std::max<uint32_t>(sz, 1));
    if (!ConstructGuarded(t, p)) LOG("could not construct a value of type %s", TypeName(t).c_str());
}

Value::Value(Value&& o) noexcept {
    t = o.t;
    heap = o.heap;
    if (o.heap) {
        p = o.p;
    } else if (o.p) {
        std::memcpy(small, o.small, sizeof(small));
        p = small;
    }
    o.t = nullptr;
    o.p = nullptr;
    o.heap = false;
}

Value& Value::operator=(Value&& o) noexcept {
    if (this == &o) return *this;
    Reset();
    t = o.t;
    heap = o.heap;
    if (o.heap) {
        p = o.p;
    } else if (o.p) {
        std::memcpy(small, o.small, sizeof(small));
        p = small;
    }
    o.t = nullptr;
    o.p = nullptr;
    o.heap = false;
    return *this;
}

Value::~Value() { Reset(); }

void Value::Reset() {
    if (t && p) DestructGuarded(t, p);
    if (heap && p) _aligned_free(p);
    t = nullptr;
    p = nullptr;
    heap = false;
}

uint32_t Value::size() const { return t ? SizeOf(t) : 0; }

void* Value::Object() const {
    if (!t || !p) return nullptr;
    Kind k = KindOf(t);
    if (k == Kind::Handle || k == Kind::WeakHandle || k == Kind::Pointer) return *(void**)p;
    return nullptr;
}

bool Value::Alive() const {
    if (!t || !p) return false;
    Kind k = KindOf(t);
    if (k != Kind::Handle && k != Kind::WeakHandle) return false;
    void* inst = ((void**)p)[0];
    void* rc = ((void**)p)[1];
    if (!inst || !rc) return false;
    return *(volatile uint32_t*)rc > 0;
}

Value Value::Copy() const {
    Value v(t);
    if (v.p && p) AssignGuarded(t, v.p, p);
    return v;
}

bool CallRaw(void* func, void* self, const std::vector<Arg>& args, Value* out) {
    if (!ready || !func) return false;
    if (!self && IsNative(func) && !IsStatic(func)) {
        static int skipped = 0;
        if (skipped++ < 20) LOG("call %s needs an object and was skipped", FuncName(func).c_str());
        return false;
    }
    if (!self && !IsNative(func)) {
        bool member = !IsStatic(func) && !InGlobals(func);
        if (member || !callerContext) {
            static int skipped = 0;
            if (skipped++ < 20) LOG("call %s needs %s and was skipped", FuncName(func).c_str(), member ? "an object" : "the game's context");
            return false;
        }
        self = callerContext;
    }
    int n = ParamCount(func);
    if ((int)args.size() != n) {
        LOG("call %s: %zu arguments given, %d expected", FuncName(func).c_str(), args.size(), n);
        return false;
    }
    if (n > 16) return false;
    StackType st[16]{};
    alignas(16) uint8_t temps[16][16]{};
    for (int i = 0; i < n; ++i) {
        void* type = ParamType(func, i);
        uint32_t sz = SizeOf(type);
        const Arg& a = args[(size_t)i];
        st[i].type = type;
        if (a.mode == 1) {
            if (sz > 8) {
                LOG("call %s: argument %d is %u bytes, not a number", FuncName(func).c_str(), i, sz);
                return false;
            }
            std::memcpy(temps[i], &a.num, sz);
            st[i].value = temps[i];
        } else if (a.mode == 2) {
            if (sz == 4) {
                float f = (float)a.real;
                std::memcpy(temps[i], &f, 4);
            } else if (sz == 8) {
                std::memcpy(temps[i], &a.real, 8);
            } else {
                LOG("call %s: argument %d is %u bytes, not a decimal", FuncName(func).c_str(), i, sz);
                return false;
            }
            st[i].value = temps[i];
        } else if (a.mode == 3) {
            if (sz > 16) return false;
            st[i].value = temps[i];
        } else {
            if (!a.ptr || a.size != sz) {
                LOG("call %s: argument %d is %u bytes, expected %u (%s)", FuncName(func).c_str(), i, a.size, sz, TypeName(type).c_str());
                return false;
            }
            st[i].value = const_cast<void*>(a.ptr);
        }
    }
    void* rt = ReturnType(func);
    Value scratch;
    StackType res{};
    if (rt) {
        if (out) {
            *out = Value(rt);
            res.type = rt;
            res.value = out->data();
        } else {
            scratch = Value(rt);
            res.type = rt;
            res.value = scratch.data();
        }
        if (!res.value) return false;
    } else if (out) {
        out->Reset();
    }
    Stack stack{};
    stack.vtbl = stackVtbl;
    stack.context18 = self;
    stack.context20 = self;
    stack.unk28 = iscriptable;
    stack.args = n ? st : nullptr;
    stack.argsCount = (uint32_t)n;
    stack.result = rt ? &res : nullptr;
    bool ok = false;
    if (!ExecGuarded(func, &stack, IsNative(func), ok)) {
        static int reported = 0;
        if (reported++ < 20) LOG("call %s crashed inside the game and was stopped", FuncName(func).c_str());
        return false;
    }
    return ok;
}

bool Call(void* func, void* self, std::initializer_list<Arg> args, Value* out) {
    return CallRaw(func, self, std::vector<Arg>(args), out);
}

ContextScope::ContextScope(void* object) : prev(callerContext) {
    if (object) callerContext = object;
}

ContextScope::~ContextScope() { callerContext = prev; }

Value CallV(void* func, void* self, std::initializer_list<Arg> args) {
    Value v;
    if (!CallRaw(func, self, std::vector<Arg>(args), &v)) v.Reset();
    return v;
}

Value New(std::string_view cls) {
    void* c = Class(cls);
    if (!c || !createFn || !handleCtor) return Value();
    void* inst = CreateGuarded(c, SizeOf(c));
    if (!inst) return Value();
    std::string hn = "handle:" + ClassName(c);
    void* ht = Type(hn);
    if (!ht) ht = genericHandle;
    if (!ht) return Value();
    Value v(ht);
    if (!v.data()) return Value();
    if (!HandleCtorGuarded(v.data(), inst)) LOG("could not wrap a new %s", ClassName(c).c_str());
    return v;
}

Value Wrap(void* object, void* handleType) {
    if (!object) return Value();
    void* ht = handleType ? handleType : genericHandle;
    if (!ht) return Value();
    void* weak = (uint8_t*)object + 0x08;
    if (!Readable(weak, 16)) return Value();
    void* inst = ((void**)weak)[0];
    void* rc = ((void**)weak)[1];
    if (!inst || !rc || *(volatile uint32_t*)rc == 0) return Value();
    Value v(ht);
    if (!v.data()) return Value();
    if (KindOf(ht) == Kind::WeakHandle) InterlockedIncrement((volatile LONG*)((uint8_t*)rc + 4));
    else InterlockedIncrement((volatile LONG*)rc);
    ((void**)v.data())[0] = inst;
    ((void**)v.data())[1] = rc;
    return v;
}

Value Weak(void* object) {
    static void* type = nullptr;
    if (!type)
        for (const char* n : {"whandle:gameObject", "whandle:entEntity", "whandle:IScriptable"})
            if ((type = Type(n)) != nullptr && KindOf(type) == Kind::WeakHandle) break;
            else type = nullptr;
    return type ? Wrap(object, type) : Value();
}

Value MakeString(const char* text) {
    Value v(stringType);
    if (!v.data() || !strCtor) return v;
    if (!StrCtorGuarded(v.data(), text ? text : "")) LOG("could not build a game string");
    return v;
}

std::string StringText(const void* cstring) {
    if (!cstring) return {};
    uint32_t len = *(const uint32_t*)((const uint8_t*)cstring + 0x14);
    bool inl = len < 0x40000000u;
    uint32_t n = len & 0x3FFFFFFFu;
    const char* s = inl ? (const char*)cstring : *(const char* const*)cstring;
    if (!s || n > 1 << 20) return {};
    return std::string(s, n);
}

void* FieldPtr(void* object, void* prop) {
    if (!object || !prop) return nullptr;
    uint64_t flags = *(uint64_t*)((uint8_t*)prop + 0x28);
    uint32_t off = *(uint32_t*)((uint8_t*)prop + 0x20);
    uint8_t* holder = (uint8_t*)object;
    if ((flags >> 21) & 1) {
        void* vh = *(void**)((uint8_t*)object + 0x38);
        if (!vh && initProps) {
            if (!InitPropsGuarded(ClassOf(object), object)) return nullptr;
            vh = *(void**)((uint8_t*)object + 0x38);
        }
        if (!vh) return nullptr;
        holder = (uint8_t*)vh;
    }
    return holder + off;
}

void* Field(void* object, std::string_view name) {
    if (!object) return nullptr;
    return FieldPtr(object, Prop(ClassOf(object), name));
}

void* FieldType(void* object, std::string_view name) {
    void* p = object ? Prop(ClassOf(object), name) : nullptr;
    return p ? *(void**)p : nullptr;
}

bool SetNum(void* object, std::string_view name, int64_t v) {
    void* prop = object ? Prop(ClassOf(object), name) : nullptr;
    if (!prop) return false;
    void* t = *(void**)prop;
    uint32_t sz = SizeOf(t);
    void* p = FieldPtr(object, prop);
    if (!p || sz == 0 || sz > 8) return false;
    std::memcpy(p, &v, sz);
    return true;
}

bool SetReal(void* object, std::string_view name, double v) {
    void* prop = object ? Prop(ClassOf(object), name) : nullptr;
    if (!prop) return false;
    uint32_t sz = SizeOf(*(void**)prop);
    void* p = FieldPtr(object, prop);
    if (!p) return false;
    if (sz == 4) {
        float f = (float)v;
        std::memcpy(p, &f, 4);
        return true;
    }
    if (sz == 8) {
        std::memcpy(p, &v, 8);
        return true;
    }
    return false;
}

bool GetNum(void* object, std::string_view name, int64_t& v) {
    void* prop = object ? Prop(ClassOf(object), name) : nullptr;
    if (!prop) return false;
    uint32_t sz = SizeOf(*(void**)prop);
    void* p = FieldPtr(object, prop);
    if (!p || sz == 0 || sz > 8) return false;
    v = 0;
    std::memcpy(&v, p, sz);
    if (sz < 8 && KindOf(*(void**)prop) == Kind::Fundamental && TypeName(*(void**)prop).rfind("Int", 0) == 0) {
        uint64_t sign = 1ull << (sz * 8 - 1);
        if ((uint64_t)v & sign) v |= (int64_t)~((sign << 1) - 1);
    }
    return true;
}

bool GetReal(void* object, std::string_view name, double& v) {
    void* prop = object ? Prop(ClassOf(object), name) : nullptr;
    if (!prop) return false;
    uint32_t sz = SizeOf(*(void**)prop);
    void* p = FieldPtr(object, prop);
    if (!p) return false;
    if (sz == 4) {
        float f;
        std::memcpy(&f, p, 4);
        v = f;
        return true;
    }
    if (sz == 8) {
        std::memcpy(&v, p, 8);
        return true;
    }
    return false;
}

void* GameInstance() {
    if (!enginePtr) return nullptr;
    void* engine = *enginePtr;
    if (!engine || !Readable((uint8_t*)engine + 0x348, 8)) return nullptr;
    void* fw = *(void**)((uint8_t*)engine + 0x348);
    if (!fw || !Readable((uint8_t*)fw + 0x10, 8)) return nullptr;
    return *(void**)((uint8_t*)fw + 0x10);
}

GameRef Game() {
    GameRef g;
    g.instance = GameInstance();
    return g;
}

void* System(std::string_view cls) {
    void* gi = GameInstance();
    void* c = Class(cls);
    if (!gi || !c) return nullptr;
    return SystemGuarded(gi, c);
}

bool Readable(const void* p, size_t n) {
    if (!p) return false;
    MEMORY_BASIC_INFORMATION mbi{};
    if (!VirtualQuery(p, &mbi, sizeof(mbi))) return false;
    if (mbi.State != MEM_COMMIT) return false;
    if (mbi.Protect & (PAGE_NOACCESS | PAGE_GUARD)) return false;
    uintptr_t end = (uintptr_t)mbi.BaseAddress + mbi.RegionSize;
    return (uintptr_t)p + n <= end;
}

bool Safe(void (*fn)(void*), void* ctx) {
    __try {
        fn(ctx);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

bool GlobalsReady() {
    std::lock_guard<std::mutex> g(cacheLock);
    BuildGlobals();
    return globalsBuilt;
}

}
