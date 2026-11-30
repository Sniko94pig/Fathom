#include "game/tweak.h"
#include "game/red.h"
#include "ingame/log.h"
#include <windows.h>
#include <map>
#include <mutex>
#include <unordered_map>
#include <vector>

namespace tdb {

namespace {

constexpr uint32_t kTweakGet = 0x36800DE4;

using GetFn = void* (*)();

struct FlatArr {
    uint64_t* entries;
    uint32_t capacity;
    uint32_t size;
};

std::mutex lock;
std::map<uint64_t, uint64_t> originals;
std::unordered_map<void*, std::vector<uintptr_t>> byVtable;

void* Db() {
    auto f = (GetFn)red::Address(kTweakGet);
    if (!f) return nullptr;
    __try {
        return f();
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return nullptr;
    }
}

uintptr_t Buffer(void* db) { return *(uintptr_t*)((uint8_t*)db + 0x148); }
uintptr_t BufferEnd(void* db) { return *(uintptr_t*)((uint8_t*)db + 0x158); }

uint32_t Offset(uint64_t v) { return (uint32_t)(((v >> 40) & 0xFF) << 16 | ((v >> 48) & 0xFF) << 8 | ((v >> 56) & 0xFF)); }

uint64_t WithOffset(uint64_t v, uint32_t off) {
    v &= 0xFFFFFFFFFFull;
    v |= (uint64_t)((off >> 16) & 0xFF) << 40;
    v |= (uint64_t)((off >> 8) & 0xFF) << 48;
    v |= (uint64_t)(off & 0xFF) << 56;
    return v;
}

bool Less(uint64_t a, uint64_t b) {
    uint32_t ha = (uint32_t)a, hb = (uint32_t)b;
    if (ha != hb) return ha < hb;
    return ((a >> 32) & 0xFF) < ((b >> 32) & 0xFF);
}

uint64_t* Slot(void* db, uint64_t id) {
    auto* arr = (FlatArr*)((uint8_t*)db + 0x40);
    if (!arr->entries || arr->size == 0 || arr->size > 50000000u) return nullptr;
    uint32_t lo = 0, hi = arr->size;
    uint64_t key = id & 0xFFFFFFFFFFull;
    while (lo < hi) {
        uint32_t mid = lo + (hi - lo) / 2;
        if (Less(arr->entries[mid], key)) lo = mid + 1;
        else hi = mid;
    }
    if (lo < arr->size && (arr->entries[lo] & 0xFFFFFFFFFFull) == key) return &arr->entries[lo];
    return nullptr;
}

uint8_t* Value(void* db, uint64_t slot) {
    uint32_t off = Offset(slot);
    uintptr_t b = Buffer(db), e = BufferEnd(db);
    if (!b || b + off + 16 > e) return nullptr;
    return (uint8_t*)(b + off);
}

const std::vector<uintptr_t>& Candidates(void* db, void* vt) {
    auto it = byVtable.find(vt);
    if (it != byVtable.end()) return it->second;
    std::vector<uintptr_t>& out = byVtable[vt];
    uintptr_t b = Buffer(db), e = BufferEnd(db);
    for (uintptr_t p = b; p + 16 <= e; p += 8)
        if (*(void**)p == vt) out.push_back(p - b);
    return out;
}

template <typename T>
bool Read(uint64_t id, T& out) {
    std::lock_guard<std::mutex> g(lock);
    void* db = Db();
    if (!db) return false;
    uint64_t* s = Slot(db, id);
    if (!s) return false;
    uint8_t* v = Value(db, *s);
    if (!v) return false;
    std::memcpy(&out, v + 8, sizeof(T));
    return true;
}

template <typename T>
bool Set(uint64_t id, T want, T& got) {
    std::lock_guard<std::mutex> g(lock);
    void* db = Db();
    if (!db) return false;
    uint64_t* s = Slot(db, id);
    if (!s) return false;
    uint64_t orig = originals.count(id & 0xFFFFFFFFFFull) ? originals[id & 0xFFFFFFFFFFull] : *s;
    uint8_t* cur = Value(db, orig);
    if (!cur) return false;
    void* vt = *(void**)cur;
    T now;
    std::memcpy(&now, cur + 8, sizeof(T));
    uintptr_t b = Buffer(db);
    uintptr_t best = 0;
    bool found = false;
    T bestVal = now;
    for (uintptr_t off : Candidates(db, vt)) {
        T v;
        std::memcpy(&v, (const void*)(b + off + 8), sizeof(T));
        if (v != v) continue;
        if (v == want) {
            best = off;
            bestVal = v;
            found = true;
            break;
        }
        bool ok = want >= now ? (v >= want) : (v <= want);
        if (!ok) continue;
        bool better = !found || (want >= now ? v < bestVal : v > bestVal);
        if (better) {
            best = off;
            bestVal = v;
            found = true;
        }
    }
    if (!found || best >= (1u << 24)) return false;
    originals.emplace(id & 0xFFFFFFFFFFull, orig);
    InterlockedExchange64((volatile LONG64*)s, (LONG64)WithOffset(*s, (uint32_t)best));
    got = bestVal;
    return true;
}

}

uint64_t Id(std::string_view name) { return red::Tweak(name); }

bool Ready() { return Db() != nullptr; }

bool ReadFloat(uint64_t id, float& out) { return Read(id, out); }

bool ReadInt(uint64_t id, int32_t& out) { return Read(id, out); }

bool SetFloat(uint64_t id, float want, float& got) { return Set(id, want, got); }

bool SetInt(uint64_t id, int32_t want, int32_t& got) { return Set(id, want, got); }

bool Changed(uint64_t id) {
    std::lock_guard<std::mutex> g(lock);
    return originals.count(id & 0xFFFFFFFFFFull) != 0;
}

void Restore(uint64_t id) {
    std::lock_guard<std::mutex> g(lock);
    auto it = originals.find(id & 0xFFFFFFFFFFull);
    if (it == originals.end()) return;
    void* db = Db();
    if (db) {
        uint64_t* s = Slot(db, id);
        if (s) InterlockedExchange64((volatile LONG64*)s, (LONG64)it->second);
    }
    originals.erase(it);
}

void RestoreAll() {
    std::vector<uint64_t> ids;
    {
        std::lock_guard<std::mutex> g(lock);
        for (auto& kv : originals) ids.push_back(kv.first);
    }
    for (uint64_t id : ids) Restore(id);
}

}
