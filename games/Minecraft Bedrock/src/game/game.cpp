#include "game/game.h"
#include "core/mcbe_features.h"
#include "game/mem.h"
#include "core/mcbe_mobs.h"
#include "imgui.h"
#include "ingame/log.h"
#include "ingame/overlay.h"
#include "MinHook.h"
#include "ui/icons.h"
#include "ui/menu.h"
#include <shlobj.h>
#include <algorithm>
#include <cfloat>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <sstream>
#include <unordered_map>

namespace fs = std::filesystem;
namespace mobs = mcbe::mobs;

namespace game {

namespace {

using mem::Get;
using mem::Val;

struct Target {
    const char* name;
    uint32_t rva;
    const char* check;
    void* addr = nullptr;
    bool ok = false;
    bool hooked = false;
};

enum T {
    tPrep,
    tFov,
    tGamma,
    tHideHand,
    tSubTick,
    tRealms,
    tAddress,
    tGame,
    tFriend,
    tNetwork,
    tLeave,
    tNameTag,
    tCount
};

Target targets[tCount] = {
    {"level prep", 0xe61200, "5541574156415541545657534881ec28060000488dac2480000000440f298d90"},
    {"field of view", 0x5c941c0, "5657534883ec60440f294424500f297c24400f297424304489c30f28f14889ce"},
    {"brightness", 0x2a68870, "4883ec38488b0505cae5104831e04889442430488b01488b4008488d54242841b832000000ff"},
    {"hide hand", 0x2a677b0, "4883ec38488b05c5dae5104831e04889442430488b01488b4008488d54242841b8a6010000ff"},
    {"own world tick", 0x205f280, "55415741565657534881ecf8000000488dac248000000048c74570feffffff48"},
    {"realm join", 0x23e1570, "5541574156415541545657534881ec58050000488dac24800000000f29b5c004"},
    {"address join", 0x1216b60, "554157415641554154565753b848100000e88ae5ea0e4829c4488dac24800000"},
    {"game join", 0x12141d0, "5541574156415541545657534881ecb80d0000488dac24800000000f29bd200d"},
    {"friend join", 0xae4d10, "554157415641545657534881ecc0050000488dac24800000000f29b530050000"},
    {"server list join", 0xa9d020, "5541574156415541545657534881eca80b0000488dac24800000000f29b5100b"},
    {"leave world", 0x7949730, "5541565657534881ec00010000488dac248000000048c74578feffffff4489c3"},
    {"name tag", 0x1bd37b0, "564883ec20488b81500100004885c0744a8b5008488b0829ca81e2f8ff070048"},
};

constexpr uint32_t kStateVector = 0x1b5d5238;
constexpr uint32_t kOwner = 0x85b93800;
constexpr uint32_t kAabb = 0xbac1b3cf;
constexpr uint32_t kIdentifier = 0xdeb6534f;
constexpr uint32_t kHurtTime = 0xd7a3585c;
constexpr uint32_t kLevelRendererPlayer = 0x488;
constexpr uint32_t kLrpVtable = 0x104f3320;
constexpr uint32_t kWorldStack = 0x740;
constexpr uint32_t kViewStack = 0x780;
constexpr uint32_t kProjStack = 0x7c0;

uintptr_t base = 0;
size_t imageSize = 0;

std::atomic<bool> active{false};
std::atomic<int> inHook{0};

struct HookGuard {
    HookGuard() { ++inHook; }
    ~HookGuard() { --inHook; }
};

uint64_t Now() { return GetTickCount64(); }

std::atomic<bool> fbOn{false};
std::atomic<float> fbGamma{12.0f};
std::atomic<bool> zoomOn{false};
std::atomic<float> zoomTarget{4.0f};
std::atomic<float> zoomNow{1.0f};
std::atomic<bool> zoomWheel{true};
std::atomic<float> wheelAcc{0.0f};
std::atomic<bool> hurtOn{false};
std::atomic<bool> sprintOn{false};
std::atomic<bool> wantEnts{false};
std::atomic<bool> menuOpen{false};
std::atomic<bool> menuFocused{false};

std::atomic<uint64_t> prepAt{0};
std::atomic<uint64_t> serverAt{0};
std::atomic<uint64_t> leaveAt{0};
std::atomic<uint64_t> realmAt{0};
std::atomic<uint64_t> friendAt{0};
std::atomic<uint64_t> joinAt{0};

std::mutex noteLock;
std::vector<std::string> notes;

void Note(const std::string& s) {
    std::lock_guard<std::mutex> g(noteLock);
    if (notes.size() < 16) notes.push_back(s);
}

int Hex(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    return -1;
}

bool Matches(uintptr_t addr, const char* hex) {
    size_t n = std::strlen(hex) / 2;
    std::vector<uint8_t> buf(n);
    if (!mem::Read(addr, buf.data(), n)) return false;
    for (size_t i = 0; i < n; ++i)
        if (buf[i] != (uint8_t)(Hex(hex[i * 2]) * 16 + Hex(hex[i * 2 + 1]))) return false;
    return true;
}

bool Check(T t) {
    Target& g = targets[t];
    if (!base || g.rva >= imageSize) return false;
    g.addr = (void*)(base + g.rva);
    g.ok = Matches(base + g.rva, g.check);
    return g.ok;
}

namespace ecs {

uintptr_t Storage(uintptr_t reg, uint32_t hash) {
    uintptr_t b0 = 0, b1 = 0, n0 = 0, n1 = 0;
    if (!Get(reg + 0x48, b0) || !Get(reg + 0x50, b1) || !Get(reg + 0x68, n0) || !Get(reg + 0x70, n1)) return 0;
    if (b1 <= b0 || n1 <= n0) return 0;
    uint64_t count = (b1 - b0) / 8;
    if (count > (1u << 20) || (count & (count - 1))) return 0;
    uint64_t idx = 0;
    if (!Get(b0 + (hash & (count - 1)) * 8, idx)) return 0;
    for (int guard = 0; idx != ~0ull && guard < 4096; ++guard) {
        uintptr_t node = n0 + (uintptr_t)idx * 32;
        if (node >= n1) return 0;
        uint32_t key = 0;
        if (!Get(node + 8, key)) return 0;
        if (key == hash) return Val<uintptr_t>(node + 0x10);
        if (!Get(node, idx)) return 0;
    }
    return 0;
}

int64_t Index(uintptr_t st, uint32_t e) {
    if (!st) return -1;
    uint32_t idx = e & 0x3ffff;
    uintptr_t s0 = 0, s1 = 0;
    if (!Get(st + 0x08, s0) || !Get(st + 0x10, s1) || s1 < s0) return -1;
    size_t page = idx >> 11;
    if (page >= (s1 - s0) / 8) return -1;
    uintptr_t pg = Val<uintptr_t>(s0 + page * 8);
    if (!pg) return -1;
    uint32_t sp = 0;
    if (!Get(pg + (idx & 0x7ff) * 4, sp)) return -1;
    if ((sp ^ (e & 0xfffc0000u)) > 0x3fffe) return -1;
    return sp & 0x3ffff;
}

uintptr_t Elem(uintptr_t st, int64_t pos, size_t size) {
    if (!st || pos < 0) return 0;
    uintptr_t p0 = 0, p1 = 0;
    if (!Get(st + 0x50, p0) || !Get(st + 0x58, p1) || p1 < p0) return 0;
    size_t page = (size_t)pos >> 7;
    if (page >= (p1 - p0) / 8) return 0;
    uintptr_t pg = Val<uintptr_t>(p0 + page * 8);
    if (!pg) return 0;
    return pg + ((size_t)pos & 0x7f) * size;
}

uintptr_t Of(uintptr_t st, uint32_t e, size_t size) { return Elem(st, Index(st, e), size); }

}

struct Ent {
    float x = 0, y = 0, z = 0;
    float b[6] = {};
    bool box = false;
    int pick = -1;
    std::string name;
};

struct Snap {
    uintptr_t player = 0;
    uintptr_t reg = 0;
    uint32_t pid = 0;
    float px = 0, py = 0, pz = 0;
    bool hasPos = false;
    float vp[16] = {};
    bool vpOk = false;
    std::vector<Ent> ents;
    uint64_t at = 0;
};

std::mutex snapLock;
Snap snap;
Snap work;

std::unordered_map<std::string, int> pickOf;
int otherPick = -1;
std::vector<std::string> notMobs;

bool loggedWorld = false, loggedMatrix = false, loggedBadMatrix = false, loggedEnts = false, loggedNames = false;
uint64_t lastDiag = 0;
float lastFov = 0;

using PrepFn = void(__fastcall*)(void*, void*, void*, void*);
using FovFn = float(__fastcall*)(void*, float, bool);
using GammaFn = float(__fastcall*)(void*);
using BoolFn = bool(__fastcall*)(void*);
using TickFn = void(__fastcall*)(void*);
using AnyFn = void*(__fastcall*)(void*, void*, void*, void*, void*, void*, void*, void*, void*, void*, void*, void*);
using NameFn = const void*(__fastcall*)(void*);
using RawFn = UINT(WINAPI*)(HRAWINPUT, UINT, LPVOID, PUINT, UINT);

PrepFn oPrep = nullptr;
FovFn oFov = nullptr;
GammaFn oGamma = nullptr;
BoolFn oHideHand = nullptr;
TickFn oSubTick = nullptr;
AnyFn oRealms = nullptr, oAddress = nullptr, oGame = nullptr, oFriend = nullptr, oNetwork = nullptr, oLeave = nullptr;
RawFn oRaw = nullptr;
void** rawSlot = nullptr;

const void* CallNameTag(uintptr_t actor) {
    __try {
        return ((NameFn)targets[tNameTag].addr)((void*)actor);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return nullptr;
    }
}

std::string NameTag(uintptr_t actor) {
    if (!targets[tNameTag].ok || !actor) return {};
    if (!Val<uintptr_t>(actor + 0x150)) return {};
    const void* s = CallNameTag(actor);
    if (!s) return {};
    std::string out = mem::Str((uintptr_t)s, 256);
    std::string clean;
    for (size_t i = 0; i < out.size(); ++i) {
        unsigned char c = (unsigned char)out[i];
        if (c == 0xc2 && i + 1 < out.size() && (unsigned char)out[i + 1] == 0xa7) {
            i += 2;
            continue;
        }
        if (c == '\n' || c == '\r') {
            clean += ' ';
            continue;
        }
        clean += (char)c;
    }
    return clean;
}

bool StackTop(uintptr_t stack, float out[16]) {
    uintptr_t map = 0;
    uint64_t mapSize = 0, off = 0, size = 0;
    if (!Get(stack + 0x08, map) || !Get(stack + 0x10, mapSize) || !Get(stack + 0x18, off) || !Get(stack + 0x20, size)) return false;
    if (!map || !mapSize || !size || size > 256 || (mapSize & (mapSize - 1))) return false;
    uint64_t idx = off + size - 1;
    uintptr_t p = Val<uintptr_t>(map + (uintptr_t)(idx & (mapSize - 1)) * 8);
    if (!p) return false;
    return mem::Read(p, out, 64);
}

void Mul(const float a[16], const float b[16], float out[16]) {
    float r[16];
    for (int c = 0; c < 4; ++c)
        for (int row = 0; row < 4; ++row) {
            float s = 0;
            for (int k = 0; k < 4; ++k) s += a[k * 4 + row] * b[c * 4 + k];
            r[c * 4 + row] = s;
        }
    std::memcpy(out, r, sizeof(r));
}

bool Finite(const float* m, int n) {
    for (int i = 0; i < n; ++i)
        if (!std::isfinite(m[i])) return false;
    return true;
}

bool LooksLikeProjection(const float p[16]) {
    if (!Finite(p, 16)) return false;
    return p[0] > 0.01f && p[5] > 0.01f && std::fabs(std::fabs(p[11]) - 1.0f) < 0.02f && std::fabs(p[15]) < 0.02f &&
           std::fabs(p[1]) < 0.01f && std::fabs(p[4]) < 0.01f;
}

bool Matrices(uintptr_t lr, float vp[16]) {
    uintptr_t lrp = Val<uintptr_t>(lr + kLevelRendererPlayer);
    if (!lrp || Val<uintptr_t>(lrp) != base + kLrpVtable) {
        if (!loggedBadMatrix) {
            loggedBadMatrix = true;
            LOG("camera: level renderer player not found (%p, table %p)", (void*)lrp, (void*)(lrp ? Val<uintptr_t>(lrp) - base : 0));
        }
        return false;
    }
    float w[16], v[16], p[16];
    if (!StackTop(lrp + kWorldStack, w) || !StackTop(lrp + kViewStack, v) || !StackTop(lrp + kProjStack, p)) {
        if (!loggedBadMatrix) {
            loggedBadMatrix = true;
            LOG("camera: matrix stacks could not be read");
        }
        return false;
    }
    if (!LooksLikeProjection(p) || !Finite(w, 16) || !Finite(v, 16)) {
        if (!loggedBadMatrix) {
            loggedBadMatrix = true;
            LOG("camera: projection looks wrong: %.3f %.3f %.3f %.3f | %.3f %.3f %.3f %.3f | %.3f %.3f %.3f %.3f | %.3f %.3f %.3f %.3f", p[0], p[1],
                p[2], p[3], p[4], p[5], p[6], p[7], p[8], p[9], p[10], p[11], p[12], p[13], p[14], p[15]);
        }
        return false;
    }
    float pv[16];
    Mul(p, v, pv);
    Mul(pv, w, vp);
    if (!loggedMatrix) {
        loggedMatrix = true;
        LOG("camera: matrices found, projection %.3f %.3f %.3f, world move %.1f %.1f %.1f", p[0], p[5], p[11], w[12], w[13], w[14]);
    }
    return true;
}

std::string Identifier(uintptr_t adi) {
    std::string ns = mem::Str(adi, 64);
    std::string id = mem::Str(adi + 0x20, 64);
    if (!id.empty() && id.find(':') == std::string::npos) return (ns.empty() ? std::string("minecraft") : ns) + ":" + id;
    for (uintptr_t off = 0x40; off <= 0x80; off += 0x20) {
        std::string s = mem::Str(adi + off, 96);
        if (s.find(':') != std::string::npos && s.find('<') == std::string::npos) return s;
    }
    return {};
}

int PickFor(const std::string& full) {
    size_t c = full.find(':');
    std::string ns = c == std::string::npos ? std::string("minecraft") : full.substr(0, c);
    std::string id = c == std::string::npos ? full : full.substr(c + 1);
    if (ns == "minecraft") {
        auto it = pickOf.find(id);
        if (it != pickOf.end()) return it->second;
        if (std::find(notMobs.begin(), notMobs.end(), id) != notMobs.end()) return -1;
    }
    return otherPick;
}

void Collect(uintptr_t lr, uintptr_t actor) {
    uintptr_t reg = Val<uintptr_t>(actor + 0x10);
    uint32_t pid = Val<uint32_t>(actor + 0x18);
    work.player = actor;
    work.reg = reg;
    work.pid = pid;
    work.hasPos = false;
    work.ents.clear();
    work.at = Now();
    work.vpOk = Matrices(lr, work.vp);
    uintptr_t sv = reg ? ecs::Storage(reg, kStateVector) : 0;
    if (!loggedWorld) {
        loggedWorld = true;
        LOG("world: player %p, registry %p, id %x, positions table %p", (void*)actor, (void*)reg, pid, (void*)sv);
    }
    if (sv) {
        if (uintptr_t me = ecs::Of(sv, pid, 36)) {
            float pos[3];
            if (mem::Read(me, pos, sizeof(pos)) && Finite(pos, 3)) {
                work.px = pos[0];
                work.py = pos[1];
                work.pz = pos[2];
                work.hasPos = true;
            }
        }
    }
    if (sv && work.hasPos && wantEnts.load()) {
        uintptr_t adiSt = ecs::Storage(reg, kIdentifier);
        uintptr_t boxSt = ecs::Storage(reg, kAabb);
        uintptr_t ownSt = ecs::Storage(reg, kOwner);
        uintptr_t pk0 = 0, pk1 = 0;
        if (adiSt && Get(sv + 0x20, pk0) && Get(sv + 0x28, pk1) && pk1 > pk0) {
            size_t n = std::min<size_t>((pk1 - pk0) / 4, 8192);
            std::vector<uint32_t> packed(n);
            if (mem::Read(pk0, packed.data(), n * 4)) {
                int named = 0;
                for (size_t i = 0; i < n && work.ents.size() < 2048; ++i) {
                    uint32_t e = packed[i];
                    if ((e & 0x3ffff) == 0x3ffff || e == pid) continue;
                    uintptr_t pe = ecs::Elem(sv, (int64_t)i, 36);
                    float pos[3];
                    if (!pe || !mem::Read(pe, pos, sizeof(pos)) || !Finite(pos, 3)) continue;
                    float dx = pos[0] - work.px, dy = pos[1] - work.py, dz = pos[2] - work.pz;
                    if (dx * dx + dy * dy + dz * dz > 260.0f * 260.0f) continue;
                    uintptr_t adi = ecs::Of(adiSt, e, 184);
                    if (!adi) continue;
                    std::string full = Identifier(adi);
                    if (full.empty()) continue;
                    int pick = PickFor(full);
                    if (pick < 0) continue;
                    Ent ent;
                    ent.x = pos[0];
                    ent.y = pos[1];
                    ent.z = pos[2];
                    ent.pick = pick;
                    if (uintptr_t bx = ecs::Of(boxSt, e, 32)) {
                        if (mem::Read(bx, ent.b, sizeof(ent.b)) && Finite(ent.b, 6) && ent.b[3] >= ent.b[0] && ent.b[4] >= ent.b[1] &&
                            ent.b[5] >= ent.b[2] && ent.b[3] - ent.b[0] < 40 && ent.b[4] - ent.b[1] < 40)
                            ent.box = true;
                    }
                    if (uintptr_t own = ecs::Of(ownSt, e, 8)) {
                        uintptr_t a = Val<uintptr_t>(own);
                        if (a) ent.name = NameTag(a);
                        if (!ent.name.empty()) ++named;
                    }
                    if (!loggedEnts && work.ents.size() < 6)
                        LOG("entity: %s at %.1f %.1f %.1f box %d name '%s'", full.c_str(), pos[0], pos[1], pos[2], (int)ent.box, ent.name.c_str());
                    work.ents.push_back(std::move(ent));
                }
                if (!loggedEnts && !work.ents.empty()) {
                    loggedEnts = true;
                    LOG("entities: %zu near you, %d with a name", work.ents.size(), named);
                }
            }
        }
    }
    std::lock_guard<std::mutex> g(snapLock);
    std::swap(snap, work);
}

void ClearHurt(uintptr_t actor) {
    uintptr_t reg = Val<uintptr_t>(actor + 0x10);
    uint32_t pid = Val<uint32_t>(actor + 0x18);
    if (!reg) return;
    uintptr_t st = ecs::Storage(reg, kHurtTime);
    uintptr_t h = ecs::Of(st, pid, 4);
    int32_t v = 0;
    if (h && Get(h, v) && v != 0) {
        int32_t zero = 0;
        mem::Write(h, &zero, sizeof(zero));
    }
}

void __fastcall hkPrep(void* screen, void* ctx, void* lr, void* actor) {
    HookGuard g;
    bool on = active.load();
    if (on && actor && hurtOn.load()) ClearHurt((uintptr_t)actor);
    oPrep(screen, ctx, lr, actor);
    if (!on || !actor || !lr) return;
    prepAt = Now();
    Collect((uintptr_t)lr, (uintptr_t)actor);
    uint64_t now = Now();
    if (now - lastDiag > 60000) {
        lastDiag = now;
        std::lock_guard<std::mutex> l(snapLock);
        LOG("status: %zu entities near you, camera %s, view angle %.1f, zoom %.2f", snap.ents.size(), snap.vpOk ? "ok" : "not found",
            lastFov, zoomNow.load());
    }
}

LARGE_INTEGER qpf{}, lastZoomTick{};

float __fastcall hkFov(void* lrp, float partial, bool effects) {
    HookGuard g;
    float fov = oFov(lrp, partial, effects);
    if (!active.load()) return fov;
    LARGE_INTEGER t;
    QueryPerformanceCounter(&t);
    float dt = lastZoomTick.QuadPart ? (float)(t.QuadPart - lastZoomTick.QuadPart) / (float)qpf.QuadPart : 0.0f;
    lastZoomTick = t;
    dt = std::clamp(dt, 0.0f, 0.1f);
    float target = zoomOn.load() ? std::max(1.0f, zoomTarget.load()) : 1.0f;
    float cur = zoomNow.load();
    cur += (target - cur) * std::min(1.0f, dt * 12.0f);
    if (std::fabs(cur - target) < 0.005f) cur = target;
    zoomNow = cur;
    lastFov = fov;
    if (cur <= 1.001f) return fov;
    return std::max(1.0f, fov / cur);
}

float __fastcall hkGamma(void* opts) {
    HookGuard g;
    float v = oGamma(opts);
    if (active.load() && fbOn.load()) return fbGamma.load();
    return v;
}

bool __fastcall hkHideHand(void* opts) {
    HookGuard g;
    bool v = oHideHand(opts);
    if (active.load() && zoomNow.load() > 1.05f) return true;
    return v;
}

void __fastcall hkSubTick(void* level) {
    HookGuard g;
    serverAt = Now();
    oSubTick(level);
}

void Intent(std::atomic<uint64_t>& at, const char* what, long long extra) {
    at = Now();
    LOG("joining: %s (%lld)", what, extra);
}

void* __fastcall hkRealms(void* a, void* b, void* c, void* d, void* e, void* f, void* g, void* h, void* i, void* j, void* k, void* l) {
    HookGuard hg;
    Intent(realmAt, "realm", 0);
    return oRealms(a, b, c, d, e, f, g, h, i, j, k, l);
}

void* __fastcall hkAddress(void* a, void* b, void* c, void* d, void* e, void* f, void* g, void* h, void* i, void* j, void* k, void* l) {
    HookGuard hg;
    Intent(joinAt, "address", b ? (long long)Val<int32_t>((uintptr_t)b + 0x18, -1) : -1);
    return oAddress(a, b, c, d, e, f, g, h, i, j, k, l);
}

void* __fastcall hkGame(void* a, void* b, void* c, void* d, void* e, void* f, void* g, void* h, void* i, void* j, void* k, void* l) {
    HookGuard hg;
    Intent(joinAt, "game", 0);
    return oGame(a, b, c, d, e, f, g, h, i, j, k, l);
}

void* __fastcall hkFriend(void* a, void* b, void* c, void* d, void* e, void* f, void* g, void* h, void* i, void* j, void* k, void* l) {
    HookGuard hg;
    Intent(friendAt, "friend", 0);
    return oFriend(a, b, c, d, e, f, g, h, i, j, k, l);
}

void* __fastcall hkNetwork(void* a, void* b, void* c, void* d, void* e, void* f, void* g, void* h, void* i, void* j, void* k, void* l) {
    HookGuard hg;
    Intent(joinAt, "server list", (long long)((uintptr_t)c & 0xffffffff));
    return oNetwork(a, b, c, d, e, f, g, h, i, j, k, l);
}

void* __fastcall hkLeave(void* a, void* b, void* c, void* d, void* e, void* f, void* g, void* h, void* i, void* j, void* k, void* l) {
    HookGuard hg;
    leaveAt = Now();
    LOG("leaving the world");
    return oLeave(a, b, c, d, e, f, g, h, i, j, k, l);
}

float rawRestX = 0, rawRestY = 0;

UINT WINAPI hkRaw(HRAWINPUT h, UINT cmd, LPVOID data, PUINT size, UINT header) {
    HookGuard g;
    UINT r = oRaw(h, cmd, data, size, header);
    if (!active.load() || r == (UINT)-1 || !data || cmd != RID_INPUT || r < sizeof(RAWINPUTHEADER) + sizeof(RAWMOUSE)) return r;
    float z = zoomNow.load();
    if (z <= 1.01f) return r;
    RAWINPUT* ri = (RAWINPUT*)data;
    if (ri->header.dwType != RIM_TYPEMOUSE || (ri->data.mouse.usFlags & MOUSE_MOVE_ABSOLUTE)) return r;
    float fx = ri->data.mouse.lLastX / z + rawRestX;
    float fy = ri->data.mouse.lLastY / z + rawRestY;
    LONG ix = (LONG)std::trunc(fx), iy = (LONG)std::trunc(fy);
    rawRestX = fx - ix;
    rawRestY = fy - iy;
    ri->data.mouse.lLastX = ix;
    ri->data.mouse.lLastY = iy;
    return r;
}

void** FindImport(const char* name) {
    auto* dos = (IMAGE_DOS_HEADER*)base;
    auto* nt = (IMAGE_NT_HEADERS64*)(base + dos->e_lfanew);
    const IMAGE_DATA_DIRECTORY& dir = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
    if (!dir.VirtualAddress) return nullptr;
    for (auto* imp = (IMAGE_IMPORT_DESCRIPTOR*)(base + dir.VirtualAddress); imp->Name; ++imp) {
        auto* thunk = (IMAGE_THUNK_DATA64*)(base + imp->FirstThunk);
        auto* names = (IMAGE_THUNK_DATA64*)(base + (imp->OriginalFirstThunk ? imp->OriginalFirstThunk : imp->FirstThunk));
        for (; names->u1.AddressOfData; ++names, ++thunk) {
            if (IMAGE_SNAP_BY_ORDINAL64(names->u1.Ordinal)) continue;
            auto* ibn = (IMAGE_IMPORT_BY_NAME*)(base + names->u1.AddressOfData);
            if (std::strcmp((const char*)ibn->Name, name) == 0) return (void**)&thunk->u1.Function;
        }
    }
    return nullptr;
}

bool SwapSlot(void** slot, void* value, void** old) {
    DWORD prot = 0;
    if (!VirtualProtect(slot, sizeof(void*), PAGE_READWRITE, &prot)) return false;
    if (old) *old = *slot;
    *slot = value;
    DWORD tmp = 0;
    VirtualProtect(slot, sizeof(void*), prot, &tmp);
    return true;
}

bool HookIat() {
    void** slot = nullptr;
    __try {
        slot = FindImport("GetRawInputData");
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        slot = nullptr;
    }
    if (!slot) return false;
    void* old = nullptr;
    oRaw = (RawFn)*slot;
    if (!oRaw || !SwapSlot(slot, (void*)&hkRaw, &old)) return false;
    rawSlot = slot;
    return true;
}

bool UnhookIat() {
    if (!rawSlot || !oRaw) return true;
    if (*rawSlot != (void*)&hkRaw) {
        LOG("another program changed the mouse input after the menu, the menu file stays loaded");
        rawSlot = nullptr;
        return false;
    }
    bool ok = SwapSlot(rawSlot, (void*)oRaw, nullptr);
    rawSlot = nullptr;
    return ok;
}

bool Hook(T t, void* fn, void** orig) {
    Target& g = targets[t];
    if (!g.ok) {
        LOG("not hooked: %s (code changed)", g.name);
        return false;
    }
    if (MH_CreateHook(g.addr, fn, orig) != MH_OK) {
        LOG("not hooked: %s (could not patch)", g.name);
        return false;
    }
    if (MH_EnableHook(g.addr) != MH_OK) {
        LOG("not hooked: %s (could not switch on)", g.name);
        return false;
    }
    g.hooked = true;
    return true;
}

int sprintKey = VK_SHIFT;
int forwardKey = 'W';
bool sprintHeld = false;
std::atomic<bool> sprintUsed{false};
uint64_t sprintPulse = 0;
bool forwardDown = false;

void ReadKeys() {
    PWSTR p = nullptr;
    fs::path roaming;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_RoamingAppData, 0, nullptr, &p)) && p) roaming = p;
    if (p) CoTaskMemFree(p);
    fs::path best;
    fs::file_time_type bestTime{};
    std::error_code ec;
    fs::path users = roaming / L"Minecraft Bedrock" / L"Users";
    for (fs::directory_iterator it(users, ec), end; !ec && it != end; it.increment(ec)) {
        fs::path f = it->path() / L"games" / L"com.mojang" / L"minecraftpe" / L"options.txt";
        std::error_code e2;
        auto t = fs::last_write_time(f, e2);
        if (e2) continue;
        if (best.empty() || t > bestTime) {
            best = f;
            bestTime = t;
        }
    }
    int sprint0 = 17, sprint1 = 17, fwd0 = 'W', fwd1 = 'W';
    bool full = false;
    if (!best.empty()) {
        std::ifstream in(best);
        std::string line;
        while (std::getline(in, line)) {
            size_t c = line.find(':');
            if (c == std::string::npos) continue;
            std::string k = line.substr(0, c);
            int v = std::atoi(line.c_str() + c + 1);
            if (k == "ctrl_fullkeyboardgameplay") full = v != 0;
            else if (k == "keyboard_type_0_key.sprint") sprint0 = v;
            else if (k == "keyboard_type_1_key.sprint") sprint1 = v;
            else if (k == "keyboard_type_0_key.forward") fwd0 = v;
            else if (k == "keyboard_type_1_key.forward") fwd1 = v;
        }
    }
    sprintKey = full ? sprint1 : sprint0;
    forwardKey = full ? fwd1 : fwd0;
    LOG("keys: sprint %d, forward %d", sprintKey, forwardKey);
}

bool KeyOk(int vk) { return vk > 0 && vk < 256; }

LPARAM KeyParam(int vk, bool down) {
    UINT scan = MapVirtualKeyW((UINT)vk, MAPVK_VK_TO_VSC);
    LPARAM l = 1 | ((LPARAM)scan << 16);
    if (!down) l |= (LPARAM)(1u << 30) | (LPARAM)(1u << 31);
    return l;
}

void SprintUp() {
    if (!sprintHeld) return;
    sprintHeld = false;
    overlay::CallGame(WM_KEYUP, (WPARAM)sprintKey, KeyParam(sprintKey, false));
}

bool Gameplay() {
    uint64_t p = prepAt.load();
    if (!p || Now() - p > 500) return false;
    if (menuOpen.load() && menuFocused.load()) return false;
    CURSORINFO ci{sizeof(ci)};
    if (GetCursorInfo(&ci) && (ci.flags & CURSOR_SHOWING)) return false;
    return true;
}

enum class World { None, Pending, Own, Friend, Realm, Server, Unknown };
World world = World::None;
uint64_t sessionAt = 0;
uint64_t awayAt = 0;
uintptr_t sessPlayer = 0, sessReg = 0;
std::vector<std::string> remembered;

core::Feature* fFullbright = nullptr;
core::Feature* fBright = nullptr;
core::Feature* fZoom = nullptr;
core::Feature* fZoomAmount = nullptr;
core::Feature* fZoomWheel = nullptr;
core::Feature* fHurt = nullptr;
core::Feature* fChunks = nullptr;
core::Feature* fEsp = nullptr;
core::Feature* fEspRange = nullptr;
core::Feature* fEspDistance = nullptr;
core::Feature* fTracers = nullptr;
core::Feature* fNametags = nullptr;
core::Feature* fSprint = nullptr;
std::vector<core::Feature*> pickFeat;
bool waitAway = false;

const char* WorldName(World w) {
    switch (w) {
    case World::None: return "Not in a world";
    case World::Pending: return "Checking the world";
    case World::Own: return "Your own world";
    case World::Friend: return "Friend's world";
    case World::Realm: return "Realm";
    case World::Server: return "Server";
    default: return "Online world";
    }
}

void Remember(core::Model& m) {
    for (core::Feature& f : m.features) {
        if (f.kind != core::Kind::Toggle || !f.counts || !f.on) continue;
        if (std::find(remembered.begin(), remembered.end(), f.id) == remembered.end()) remembered.push_back(f.id);
        f.on = false;
        if (f.apply) f.apply(f);
    }
}

void Restore(core::Model& m) {
    int n = 0;
    for (const std::string& id : remembered)
        if (core::Feature* f = m.find(id)) {
            bool was = f->on;
            core::SetFeature(m, *f, true);
            if (!was && f->on) ++n;
        }
    remembered.clear();
    if (n) Note(std::to_string(n) + (n == 1 ? " module is back on" : " modules are back on"));
}

void Locks(core::Model& m) {
    bool own = world == World::Own;
    for (core::Feature& f : m.features) {
        if (!mcbe::OwnWorldOnly(f.id) || f.building) continue;
        f.available = own;
        f.missing = "Only works in your own world";
        if (!own && f.on) {
            f.on = false;
            if (f.apply) f.apply(f);
        }
    }
}

void Decide(core::Model& m, World w) {
    World before = world;
    world = w;
    realmAt = 0;
    friendAt = 0;
    joinAt = 0;
    LOG("world type: %s", WorldName(w));
    Locks(m);
    if (w == World::Own || w == World::Friend) {
        Restore(m);
    } else if (before == World::Pending) {
        Remember(m);
    }
}

void UpdateWorld(core::Model& m, ui::Menu& menu) {
    uint64_t now = Now();
    uint64_t p = prepAt.load();
    bool live = p && now - p < 1500;
    uintptr_t player = 0, reg = 0;
    {
        std::lock_guard<std::mutex> g(snapLock);
        if (now - snap.at < 1500) {
            player = snap.player;
            reg = snap.reg;
        }
    }
    if (world != World::None) {
        bool left = leaveAt.load() > sessionAt;
        bool other = live && player && (player != sessPlayer || reg != sessReg);
        if (!live) {
            if (!awayAt) awayAt = now;
        } else {
            awayAt = 0;
        }
        bool gone = awayAt && now - awayAt > 20000;
        if (left || other || gone) {
            LOG("left the world");
            waitAway = left && !other;
            Remember(m);
            world = World::None;
            awayAt = 0;
            loggedWorld = loggedMatrix = loggedBadMatrix = loggedEnts = false;
        }
    }
    if (!live) waitAway = false;
    if (world == World::None && live && player && (!waitAway || player != sessPlayer || reg != sessReg)) {
        waitAway = false;
        world = World::Pending;
        sessionAt = now;
        sessPlayer = player;
        sessReg = reg;
        awayAt = 0;
        LOG("joined a world");
    }
    if (world == World::Pending) {
        if (serverAt.load() > sessionAt && now - serverAt.load() < 5000) Decide(m, World::Own);
        else if (now - sessionAt > 4000) {
            uint64_t win = sessionAt > 180000 ? sessionAt - 180000 : 0;
            if (realmAt.load() > win) Decide(m, World::Realm);
            else if (friendAt.load() > win) Decide(m, World::Friend);
            else if (joinAt.load() > win) Decide(m, World::Server);
            else Decide(m, World::Unknown);
        }
    } else if (world != World::None && world != World::Own && serverAt.load() > sessionAt && now - serverAt.load() < 5000) {
        Decide(m, World::Own);
    }

    Locks(m);
    m.inWorld = world != World::None;
    m.session = core::Session::Solo;
    m.guestCheats = true;
    switch (world) {
    case World::Server: m.warning = "Playing on a Server can get you banned"; break;
    case World::Realm: m.warning = "Playing on a Realm can get you banned"; break;
    case World::Unknown: m.warning = "Playing on a Server or Realm can get you banned"; break;
    default: m.warning.clear(); break;
    }
    menu.status = WorldName(world);
    menu.statusGood = world == World::Own || world == World::Friend;
}

bool On(const core::Feature* f) { return f && f->on && f->available && !f->building; }
float Value(const core::Feature* f, float fallback) { return f ? f->value : fallback; }

void Sync(core::Model& m) {
    fbOn = On(fFullbright);
    fbGamma = 1.0f + Value(fBright, 100.0f) * 0.11f;
    zoomOn = On(fZoom);
    zoomTarget = Value(fZoomAmount, 4.0f);
    zoomWheel = !fZoomWheel || fZoomWheel->on;
    hurtOn = On(fHurt);
    sprintOn = On(fSprint);
    wantEnts = On(fEsp) || On(fTracers) || On(fNametags);
    float wheel = wheelAcc.exchange(0.0f);
    if (wheel != 0.0f && fZoomAmount && zoomOn.load()) {
        float v = std::clamp(fZoomAmount->value + wheel * fZoomAmount->step, fZoomAmount->min, fZoomAmount->max);
        core::SetValue(m, *fZoomAmount, v);
    }
}

struct View {
    float m[16];
    float w, h;
};

void Clip(const View& v, float x, float y, float z, float out[4]) {
    for (int r = 0; r < 4; ++r) out[r] = v.m[r] * x + v.m[4 + r] * y + v.m[8 + r] * z + v.m[12 + r];
}

ImVec2 ToScreen(const View& v, const float c[4]) {
    return ImVec2((c[0] / c[3] * 0.5f + 0.5f) * v.w, (1.0f - (c[1] / c[3] * 0.5f + 0.5f)) * v.h);
}

bool W2S(const View& v, float x, float y, float z, ImVec2& out) {
    float c[4];
    Clip(v, x, y, z, c);
    if (c[3] < 0.05f) return false;
    out = ToScreen(v, c);
    return std::isfinite(out.x) && std::isfinite(out.y);
}

bool Segment(const View& v, const float a[3], const float b[3], ImVec2& pa, ImVec2& pb) {
    float ca[4], cb[4];
    Clip(v, a[0], a[1], a[2], ca);
    Clip(v, b[0], b[1], b[2], cb);
    const float nearW = 0.05f;
    if (ca[3] < nearW && cb[3] < nearW) return false;
    if (ca[3] < nearW || cb[3] < nearW) {
        float t = (nearW - ca[3]) / (cb[3] - ca[3]);
        float m[4];
        for (int i = 0; i < 4; ++i) m[i] = ca[i] + (cb[i] - ca[i]) * t;
        if (ca[3] < nearW) std::memcpy(ca, m, sizeof(m));
        else std::memcpy(cb, m, sizeof(m));
    }
    pa = ToScreen(v, ca);
    pb = ToScreen(v, cb);
    return std::isfinite(pa.x) && std::isfinite(pa.y) && std::isfinite(pb.x) && std::isfinite(pb.y);
}

ImU32 GroupColor(int g, float a = 1.0f) {
    static const int c[][3] = {{235, 64, 64}, {255, 150, 40}, {90, 210, 100}, {240, 220, 70}, {70, 160, 255}, {175, 100, 255}, {240, 240, 240}, {200, 200, 210}};
    int i = std::clamp(g, 0, (int)mobs::GroupCount - 1);
    return IM_COL32(c[i][0], c[i][1], c[i][2], (int)(255 * a));
}

void Label(ImDrawList* dl, ImVec2 center, const std::string& text, ImU32 col, float size, bool back) {
    ImFont* font = ImGui::GetFont();
    ImVec2 ts = font->CalcTextSizeA(size, FLT_MAX, 0.0f, text.c_str());
    ImVec2 p(std::floor(center.x - ts.x * 0.5f), std::floor(center.y - ts.y));
    if (back) dl->AddRectFilled(ImVec2(p.x - 4, p.y - 2), ImVec2(p.x + ts.x + 4, p.y + ts.y + 1), IM_COL32(0, 0, 0, 140), 3.0f);
    else dl->AddText(font, size, ImVec2(p.x + 1, p.y + 1), IM_COL32(0, 0, 0, 200), text.c_str());
    dl->AddText(font, size, p, col, text.c_str());
}

void DrawChunks(ImDrawList* dl, const View& v, const Snap& s) {
    int cx = (int)std::floor(s.px / 16.0f), cz = (int)std::floor(s.pz / 16.0f);
    float yl = -64.0f, yh = 320.0f;
    auto line = [&](float x0, float y0, float z0, float x1, float y1, float z1, ImU32 col, float th) {
        float a[3] = {x0, y0, z0}, b[3] = {x1, y1, z1};
        ImVec2 pa, pb;
        if (Segment(v, a, b, pa, pb)) dl->AddLine(pa, pb, col, th);
    };
    for (int dx = -2; dx <= 3; ++dx)
        for (int dz = -2; dz <= 3; ++dz) {
            bool mine = (dx == 0 || dx == 1) && (dz == 0 || dz == 1);
            float x = (float)((cx + dx) * 16), z = (float)((cz + dz) * 16);
            line(x, yl, z, x, yh, z, mine ? IM_COL32(70, 140, 255, 230) : IM_COL32(230, 60, 60, 170), mine ? 2.0f : 1.2f);
        }
    float x0 = (float)(cx * 16), z0 = (float)(cz * 16), x1 = x0 + 16, z1 = z0 + 16;
    ImU32 wall = IM_COL32(240, 220, 70, 150);
    for (int i = 2; i < 16; i += 2) {
        float o = (float)i;
        line(x0 + o, yl, z0, x0 + o, yh, z0, wall, 1.0f);
        line(x0 + o, yl, z1, x0 + o, yh, z1, wall, 1.0f);
        line(x0, yl, z0 + o, x0, yh, z0 + o, wall, 1.0f);
        line(x1, yl, z0 + o, x1, yh, z0 + o, wall, 1.0f);
    }
    int ybase = (int)std::floor(s.py);
    ybase -= ybase & 1;
    for (int y = ybase - 16; y <= ybase + 16; y += 2) {
        float fy = (float)y;
        line(x0, fy, z0, x1, fy, z0, wall, 1.0f);
        line(x1, fy, z0, x1, fy, z1, wall, 1.0f);
        line(x1, fy, z1, x0, fy, z1, wall, 1.0f);
        line(x0, fy, z1, x0, fy, z0, wall, 1.0f);
    }
}

bool Rect(const View& v, const Ent& e, ImVec2& lo, ImVec2& hi) {
    float b[6];
    if (e.box) std::memcpy(b, e.b, sizeof(b));
    else {
        b[0] = e.x - 0.3f;
        b[1] = e.y - 0.1f;
        b[2] = e.z - 0.3f;
        b[3] = e.x + 0.3f;
        b[4] = e.y + 0.5f;
        b[5] = e.z + 0.3f;
    }
    lo = ImVec2(FLT_MAX, FLT_MAX);
    hi = ImVec2(-FLT_MAX, -FLT_MAX);
    for (int i = 0; i < 8; ++i) {
        ImVec2 p;
        if (!W2S(v, b[(i & 1) ? 3 : 0], b[(i & 2) ? 4 : 1], b[(i & 4) ? 5 : 2], p)) return false;
        lo.x = std::min(lo.x, p.x);
        lo.y = std::min(lo.y, p.y);
        hi.x = std::max(hi.x, p.x);
        hi.y = std::max(hi.y, p.y);
    }
    return hi.x - lo.x < v.w * 2 && hi.y - lo.y < v.h * 2;
}

void DrawWorld(core::Model& m) {
    bool esp = On(fEsp), tracers = On(fTracers), tags = On(fNametags), chunks = On(fChunks);
    if (!esp && !tracers && !tags && !chunks) return;
    if (world == World::None) return;
    Snap s;
    {
        std::lock_guard<std::mutex> g(snapLock);
        if (!snap.vpOk || !snap.hasPos || Now() - snap.at > 500) return;
        s.px = snap.px;
        s.py = snap.py;
        s.pz = snap.pz;
        std::memcpy(s.vp, snap.vp, sizeof(s.vp));
        if (esp || tracers || tags) s.ents = snap.ents;
    }
    ImGuiIO& io = ImGui::GetIO();
    View v;
    std::memcpy(v.m, s.vp, sizeof(v.m));
    v.w = io.DisplaySize.x;
    v.h = io.DisplaySize.y;
    ImDrawList* dl = ImGui::GetBackgroundDrawList();
    if (chunks) DrawChunks(dl, v, s);
    if (!esp && !tracers && !tags) return;
    float range = Value(fEspRange, 128.0f);
    bool dist = fEspDistance && fEspDistance->on;
    for (const Ent& e : s.ents) {
        if (e.pick < 0 || e.pick >= (int)pickFeat.size()) continue;
        core::Feature* pf = pickFeat[e.pick];
        if (!pf || !pf->on) continue;
        float dx = e.x - s.px, dy = e.y - s.py, dz = e.z - s.pz;
        float d = std::sqrt(dx * dx + dy * dy + dz * dz);
        if (d > range) continue;
        int group = mobs::kPicks[e.pick].group;
        bool player = group == mobs::Players;
        ImU32 col = GroupColor(group);
        ImVec2 lo, hi;
        bool onScreen = Rect(v, e, lo, hi);
        if (tracers) {
            float bottom = e.box ? e.b[1] : e.y;
            ImVec2 to;
            if (W2S(v, e.x, bottom, e.z, to)) dl->AddLine(ImVec2(v.w * 0.5f, v.h), to, GroupColor(group, 0.75f), 1.3f);
        }
        if (!onScreen) continue;
        if (esp) {
            dl->AddRect(ImVec2(lo.x - 1, lo.y - 1), ImVec2(hi.x + 1, hi.y + 1), IM_COL32(0, 0, 0, 170), 0.0f, 3.0f);
            dl->AddRect(lo, hi, col, 0.0f, 1.6f);
            if (!e.name.empty() && !(player && tags)) Label(dl, ImVec2((lo.x + hi.x) * 0.5f, lo.y - 3), e.name, IM_COL32(255, 255, 255, 235), 14.0f, false);
            if (dist) {
                char buf[32];
                std::snprintf(buf, sizeof(buf), "%.0fm", d);
                ImFont* font = ImGui::GetFont();
                ImVec2 ts = font->CalcTextSizeA(13.0f, FLT_MAX, 0.0f, buf);
                Label(dl, ImVec2((lo.x + hi.x) * 0.5f, hi.y + 3 + ts.y), buf, IM_COL32(230, 230, 230, 220), 13.0f, false);
            }
        }
        if (tags && player) {
            std::string text = e.name.empty() ? std::string("Player") : e.name;
            char buf[32];
            std::snprintf(buf, sizeof(buf), "  %.0fm", d);
            text += buf;
            float top = e.box ? e.b[4] + 0.35f : e.y + 0.6f;
            ImVec2 at;
            if (W2S(v, e.x, top, e.z, at)) Label(dl, at, text, IM_COL32(255, 255, 255, 245), 17.0f, true);
        }
    }
}

std::string FileVersion() {
    wchar_t path[MAX_PATH * 2] = {};
    GetModuleFileNameW(nullptr, path, MAX_PATH * 2);
    DWORD h = 0;
    DWORD n = GetFileVersionInfoSizeW(path, &h);
    if (!n) return {};
    std::vector<uint8_t> buf(n);
    if (!GetFileVersionInfoW(path, 0, n, buf.data())) return {};
    VS_FIXEDFILEINFO* fi = nullptr;
    UINT len = 0;
    if (!VerQueryValueW(buf.data(), L"\\", (void**)&fi, &len) || !fi) return {};
    char out[64];
    std::snprintf(out, sizeof(out), "%u.%u.%u.%u", HIWORD(fi->dwFileVersionMS), LOWORD(fi->dwFileVersionMS), HIWORD(fi->dwFileVersionLS),
                  LOWORD(fi->dwFileVersionLS));
    return out;
}

void FindImage() {
    HMODULE exe = GetModuleHandleW(nullptr);
    base = (uintptr_t)exe;
    auto* dos = (IMAGE_DOS_HEADER*)base;
    auto* nt = (IMAGE_NT_HEADERS64*)(base + dos->e_lfanew);
    imageSize = nt->OptionalHeader.SizeOfImage;
}

}

bool RightGame(std::string& why) {
    wchar_t path[MAX_PATH * 2] = {};
    GetModuleFileNameW(nullptr, path, MAX_PATH * 2);
    std::wstring p(path);
    std::wstring name = p.substr(p.find_last_of(L"\\/") + 1);
    for (wchar_t& c : name) c = (wchar_t)towlower(c);
    if (name != L"minecraft.windows.exe") {
        why = "this is not Minecraft for Windows";
        return false;
    }
    FindImage();
    return true;
}

bool KnownBuild(std::string& why) {
    bool a = Check(tPrep), b = Check(tFov);
    if (!a && !b) {
        why = "this Minecraft version (" + FileVersion() + ") is not supported yet";
        return false;
    }
    return true;
}

std::string GameVersion() {
    std::string v = FileVersion();
    return v.empty() ? std::string("unknown") : v;
}

bool Attach(std::string& why) {
    if (!base) FindImage();
    QueryPerformanceFrequency(&qpf);
    int found = 0;
    for (int i = 0; i < tCount; ++i)
        if (Check((T)i)) ++found;
    LOG("game code checks: %d of %d match", found, (int)tCount);
    for (const mobs::Pick& p : mobs::kPicks) {
        int idx = (int)(&p - mobs::kPicks);
        if (!*p.ids) {
            otherPick = idx;
            continue;
        }
        std::string ids = p.ids;
        size_t s = 0;
        while (s <= ids.size()) {
            size_t e = ids.find('|', s);
            if (e == std::string::npos) e = ids.size();
            pickOf[ids.substr(s, e - s)] = idx;
            s = e + 1;
        }
    }
    for (const char* n : mobs::kNotMobs) notMobs.push_back(n);
    ReadKeys();
    Hook(tPrep, (void*)&hkPrep, (void**)&oPrep);
    Hook(tFov, (void*)&hkFov, (void**)&oFov);
    Hook(tGamma, (void*)&hkGamma, (void**)&oGamma);
    Hook(tHideHand, (void*)&hkHideHand, (void**)&oHideHand);
    Hook(tSubTick, (void*)&hkSubTick, (void**)&oSubTick);
    Hook(tRealms, (void*)&hkRealms, (void**)&oRealms);
    Hook(tAddress, (void*)&hkAddress, (void**)&oAddress);
    Hook(tGame, (void*)&hkGame, (void**)&oGame);
    Hook(tFriend, (void*)&hkFriend, (void**)&oFriend);
    Hook(tNetwork, (void*)&hkNetwork, (void**)&oNetwork);
    Hook(tLeave, (void*)&hkLeave, (void**)&oLeave);
    bool raw = HookIat();
    LOG("mouse hook %s", raw ? "installed" : "not found");
    if (!targets[tPrep].hooked) {
        why = "the game's world drawing code was not found";
        return false;
    }
    active = true;
    return true;
}

void Wire(core::Model& m) {
    m.pickTab = core::Tab::Legit;
    auto get = [&](const char* id) { return m.find(id); };
    fFullbright = get("fullbright");
    fBright = get("fullbright_amount");
    fZoom = get("zoom");
    fZoomAmount = get("zoom_amount");
    fZoomWheel = get("zoom_wheel");
    fHurt = get("nohurtcam");
    fChunks = get("chunkborders");
    fEsp = get("esp");
    fEspRange = get("esp_range");
    fEspDistance = get("esp_distance");
    fTracers = get("tracers");
    fNametags = get("nametags");
    fSprint = get("autosprint");
    pickFeat.clear();
    for (const mobs::Pick& p : mobs::kPicks) {
        std::string id = std::string("esp_m_") + (*p.ids ? std::string(p.ids).substr(0, std::string(p.ids).find('|')) : std::string("other"));
        pickFeat.push_back(m.find(id));
    }
    auto ready = [&](core::Feature* f, bool ok, const char* why) {
        if (!f) return;
        f->building = false;
        f->available = ok;
        if (!ok) f->missing = why;
    };
    const char* changed = "This part of the game changed, so it can't work in this version yet";
    bool gamma = targets[tGamma].hooked, fov = targets[tFov].hooked, prep = targets[tPrep].hooked;
    ready(fFullbright, gamma, changed);
    ready(fBright, gamma, changed);
    ready(fZoom, fov, changed);
    ready(fZoomAmount, fov, changed);
    ready(fZoomWheel, fov, changed);
    ready(fHurt, prep, changed);
    ready(fChunks, prep, changed);
    ready(fEsp, prep, changed);
    ready(fEspRange, prep, changed);
    ready(fEspDistance, prep, changed);
    ready(get("esp_pick"), prep, changed);
    ready(fTracers, prep, changed);
    ready(fNametags, prep, changed);
    ready(fSprint, KeyOk(sprintKey) && KeyOk(forwardKey), "Your sprint or walk key is a mouse button, so AutoSprint can't press it");
    for (core::Feature* f : pickFeat) ready(f, prep, changed);
}

void Frame(core::Model& m, ui::Menu& menu) {
    UpdateWorld(m, menu);
    Sync(m);
    DrawWorld(m);
}

void SetMenuState(bool open, bool focused) {
    menuOpen = open;
    menuFocused = focused;
}

bool Filter(UINT msg, WPARAM w, LPARAM l) {
    if (!active.load()) return false;
    uint64_t now = Now();
    if (sprintHeld && now - sprintPulse > 150) SprintUp();
    switch (msg) {
    case WM_MOUSEWHEEL:
        if (zoomOn.load() && zoomWheel.load() && Gameplay()) {
            wheelAcc = wheelAcc.load() + (float)GET_WHEEL_DELTA_WPARAM(w) / WHEEL_DELTA;
            return true;
        }
        break;
    case WM_KEYDOWN:
        if ((int)w == forwardKey) {
            bool first = !forwardDown || !(l & (1 << 30));
            forwardDown = true;
            if (sprintOn.load() && KeyOk(sprintKey) && !sprintHeld && (first || now - sprintPulse > 900) && Gameplay()) {
                sprintHeld = true;
                sprintUsed = true;
                sprintPulse = now;
                overlay::CallGame(WM_KEYDOWN, (WPARAM)sprintKey, KeyParam(sprintKey, true));
            }
        }
        break;
    case WM_KEYUP:
        if ((int)w == forwardKey) {
            forwardDown = false;
            SprintUp();
        }
        break;
    case WM_KILLFOCUS:
    case WM_ACTIVATEAPP:
        forwardDown = false;
        SprintUp();
        break;
    }
    return false;
}

std::vector<std::string> TakeNotes() {
    std::lock_guard<std::mutex> g(noteLock);
    std::vector<std::string> out;
    out.swap(notes);
    return out;
}

bool Shutdown() {
    fbOn = false;
    zoomOn = false;
    hurtOn = false;
    sprintOn = false;
    zoomNow = 1.0f;
    active = false;
    bool ok = UnhookIat();
    for (int i = 0; i < 300 && inHook.load() > 0; ++i) Sleep(10);
    return ok;
}

bool Detach() {
    if (sprintUsed.load() && KeyOk(sprintKey)) overlay::PostGame(WM_KEYUP, (WPARAM)sprintKey, KeyParam(sprintKey, false));
    for (int i = 0; i < tCount; ++i)
        if (targets[i].hooked) {
            MH_DisableHook(targets[i].addr);
            targets[i].hooked = false;
        }
    for (int i = 0; i < 300 && inHook.load() > 0; ++i) Sleep(10);
    Sleep(50);
    for (int i = 0; i < 300 && inHook.load() > 0; ++i) Sleep(10);
    return inHook.load() == 0;
}

}
