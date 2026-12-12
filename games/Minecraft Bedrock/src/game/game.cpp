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
    tAdvance,
    tEmitter,
    tJumpTick,
    tInputTick,
    tFeed,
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
    {"timer", 0x3012bf0, "56534883ec380f297424200f28f14889cef30f1041280f57c90f2ec10f83bf00"},
    {"particles", 0x3868f30, "5541574156415541545657534881ec68010000488dac248000000048c785e000"},
    {"movement tick", 0xc334dc0, "564883ec40488b05b40459074831e0488944243880b9a800000000750b4889ce"},
    {"input tick", 0x7b42da0, "5541574156415541545657534881ec88020000488dac24800000000f29b5f001"},
    {"mouse", 0xf256c0, "4157415641554154565755534883ec484489cf4489c389d54889ce448bb424c8"},
};

constexpr uint32_t Fnv(const char* t) {
    uint32_t h = 2166136261u;
    while (*t) {
        h ^= (uint8_t)*t++;
        h *= 16777619u;
    }
    return h;
}

constexpr uint32_t kStateVector = 0x1b5d5238;
constexpr uint32_t kAttributes = Fnv("AttributesComponent");
constexpr uint32_t kOnGround = Fnv("OnGroundFlagComponent");
constexpr uint32_t kFall = Fnv("FallDistanceComponent");
constexpr uint32_t kStep = Fnv("MaxAutoStepComponent");
constexpr uint32_t kInWater = Fnv("WasInWaterFlagComponent");
constexpr uint32_t kInLava = Fnv("WasInLavaFlagComponent");
constexpr uint32_t kWaterTravel = Fnv("WaterTravelFlagComponent");
constexpr uint32_t kLavaTravel = Fnv("LavaTravelFlagComponent");
constexpr uint32_t kScreen = Fnv("ContainerScreenContextComponent");
constexpr uint32_t kMoveInput = Fnv("MoveInputComponent");
constexpr uint32_t kUid = Fnv("ActorUniqueIDComponent");
constexpr uint32_t kFlags = Fnv("ActorDataFlagComponent");
constexpr uint32_t kCamera = Fnv("MinecraftCamera::CameraComponent");
constexpr uint32_t kMoveSpeed = Fnv("MovementSpeedComponent");
constexpr uint32_t kAbilities = Fnv("AbilitiesComponent");
static_assert(kMoveSpeed == 0x1268662eu && kAbilities == 0x68b75d48u);
constexpr uint32_t kClientInstanceVtable = 0x105b31b0;
constexpr uintptr_t kServerTimerReturn = 0x2084fc6;
static_assert(kInWater == 0x78e89f39u && kInLava == 0x832a2768u && kUid == 0x18f957afu && kMoveInput == 0x18b1887u);
static_assert(kFlags == 0xc67426f3u && kScreen == 0x744a4d6au && kCamera == 0x4f6047c7u);
constexpr uint32_t kRotation = Fnv("ActorRotationComponent");
constexpr uint32_t kHealthAttr = 0x13a0d650;
constexpr uint32_t kSpeedAttr = 0x13a0d5a0;
static_assert(Fnv("StateVectorComponent") == kStateVector);
static_assert(kAttributes == 0xfd3b0613u);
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
std::atomic<bool> healthOn{false};
std::atomic<bool> flyOn{false}, glideOn{false}, airJumpOn{false}, highJumpOn{false}, stepOn{false}, jesusOn{false}, invMoveOn{false};
std::atomic<float> flySpeed{1.0f}, speedMul{1.0f}, walkMul{1.0f}, sprintMul{1.0f}, jumpMul{2.0f}, stepHeight{1.0f};
std::atomic<bool> noFallOn{false}, noFogOn{false}, timerOn{false}, npOn{false}, freecamOn{false}, noclipOn{false};
std::atomic<uint32_t> npMask{0};
std::atomic<bool> pubJump{false}, pubSneak{false};
std::atomic<uint32_t> airJumps{0};
std::atomic<uint64_t> pauseUntil{0};
std::atomic<float> timerSpeed{1.0f}, freecamSpeed{1.0f};
std::atomic<bool> ownWorld{false};
std::atomic<uintptr_t> clientReg{0};
std::atomic<uint32_t> clientEnt{0};
std::atomic<uint64_t> clientUid{0};
std::atomic<int> heldSides{0};
std::atomic<bool> xrayOn{false}, storageOn{false}, cartsOn{false};
std::atomic<float> xrayRange{32.0f}, storageRange{64.0f};
int keyFwd = 'W', keyBack = 'S', keyLeft = 'A', keyRight = 'D', keyJump = VK_SPACE, keySneak = VK_SHIFT, keySprint = VK_CONTROL;
float lastView[16] = {};
bool lastViewOk = false;
uint32_t healthId = 0, speedId = 0;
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
    float hp = 0, hpMax = 0;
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
    std::vector<Ent> carts;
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
    std::memcpy(lastView, v, sizeof(lastView));
    lastViewOk = true;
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

uint32_t AttrId(uint32_t rva) {
    uint32_t id = 0;
    if (!Get(base + rva + 4, id) || id == 0 || id > 4096) return 0;
    return id;
}

uintptr_t AttrInstance(uintptr_t attrSt, uint32_t e, uint32_t id) {
    if (!attrSt || !id) return 0;
    uintptr_t map = ecs::Of(attrSt, e, 80);
    if (!map) return 0;
    uintptr_t k0 = 0, k1 = 0, v0 = 0;
    if (!Get(map, k0) || !Get(map + 8, k1) || !Get(map + 0x18, v0) || !k0 || !v0 || k1 < k0) return 0;
    size_t n = (k1 - k0) / 4;
    if (n == 0 || n > 128) return 0;
    uint32_t keys[128];
    if (!mem::Read(k0, keys, n * 4)) return 0;
    for (size_t i = 0; i < n; ++i)
        if (keys[i] == id) return v0 + i * 0x88;
    return 0;
}

bool Health(uintptr_t attrSt, uint32_t e, float& cur, float& max) {
    uintptr_t inst = AttrInstance(attrSt, e, healthId);
    float v[2];
    if (!inst || !mem::Read(inst + 0x78, v, sizeof(v)) || !Finite(v, 2)) return false;
    if (v[0] <= 0 || v[0] > 100000 || v[1] < 0 || v[1] > v[0] * 1.01f + 1) return false;
    max = v[0];
    cur = v[1];
    return true;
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
    work.carts.clear();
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
    bool carts = cartsOn.load();
    if (sv && work.hasPos && (wantEnts.load() || carts)) {
        uintptr_t adiSt = ecs::Storage(reg, kIdentifier);
        uintptr_t boxSt = ecs::Storage(reg, kAabb);
        uintptr_t ownSt = ecs::Storage(reg, kOwner);
        uintptr_t attrSt = healthOn.load() ? ecs::Storage(reg, kAttributes) : 0;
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
                    if (carts && (full == "minecraft:chest_minecart" || full == "minecraft:hopper_minecart") && work.carts.size() < 512) {
                        Ent c;
                        c.x = pos[0];
                        c.y = pos[1];
                        c.z = pos[2];
                        if (uintptr_t bx = ecs::Of(boxSt, e, 32))
                            c.box = mem::Read(bx, c.b, sizeof(c.b)) && Finite(c.b, 6) && c.b[3] >= c.b[0] && c.b[4] >= c.b[1] && c.b[5] >= c.b[2] &&
                                    c.b[3] - c.b[0] < 4 && c.b[4] - c.b[1] < 4;
                        work.carts.push_back(c);
                        continue;
                    }
                    if (!wantEnts.load()) continue;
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
                    if (attrSt) Health(attrSt, e, ent.hp, ent.hpMax);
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

bool Has(uintptr_t reg, uint32_t hash, uint32_t e) { return ecs::Index(ecs::Storage(reg, hash), e) >= 0; }

bool CursorShowing() {
    CURSORINFO ci{sizeof(ci)};
    return GetCursorInfo(&ci) && (ci.flags & CURSOR_SHOWING);
}

bool KeyOk(int vk);

void HoldFloat(uintptr_t p, bool want, float factor, float minimum, bool& held, float& natural, float& written) {
    float cur = 0;
    if (!p || !Get(p, cur) || !std::isfinite(cur)) {
        if (!p) held = false;
        return;
    }
    if (want) {
        if (!held || std::fabs(cur - written) > 1e-6f) natural = cur;
        float w = std::max(natural * factor, minimum);
        if (!std::isfinite(w)) return;
        if (cur != w) mem::Write(p, &w, sizeof(w));
        written = w;
        held = true;
    } else if (held) {
        if (std::fabs(cur - written) <= 1e-6f) mem::Write(p, &natural, sizeof(natural));
        held = false;
    }
}

constexpr uint32_t kNoEnt = 0xffffffffu;
constexpr int kAbilityIdx[5] = {9, 10, 13, 17, 19};

struct Side {
    uintptr_t reg = 0;
    uint32_t ent = kNoEnt;
    bool speedHeld = false, stepHeld = false, abHeld = false;
    float speedNatural = 0, speedWritten = 0, stepNatural = 0, stepWritten = 0;
    uint8_t abSaved[5][12] = {};
    bool jumpWas = false, wasGround = true, logged = false;
    float lastVy = 0;
    uint32_t seenAirJumps = 0;
};
Side sides[2];
std::mutex sideLock[2];

void ResetSide(int si, uintptr_t reg) {
    sides[si] = Side();
    sides[si].reg = reg;
    sides[si].seenAirJumps = airJumps.load();
    heldSides.fetch_and(~(1 << si));
}

bool AnyMove() {
    return flyOn.load() || noclipOn.load() || glideOn.load() || airJumpOn.load() || highJumpOn.load() || stepOn.load() || jesusOn.load() ||
           noFallOn.load() || std::fabs(speedMul.load() * walkMul.load() - 1.0f) > 0.001f ||
           std::fabs(speedMul.load() * sprintMul.load() - 1.0f) > 0.001f || heldSides.load() != 0;
}

struct Miss {
    uintptr_t reg = 0;
    uint64_t until = 0;
};
Miss misses[4];
int missNext = 0;

uint32_t FindServerPlayer(uintptr_t reg) {
    Side& sd = sides[1];
    uint64_t uid = clientUid.load();
    if (!uid) return kNoEnt;
    uintptr_t st = ecs::Storage(reg, kUid);
    if (reg == sd.reg && sd.ent != kNoEnt) {
        uint64_t v = 0;
        uintptr_t p = ecs::Of(st, sd.ent, 8);
        if (p && Get(p, v) && v == uid) return sd.ent;
        sd.ent = kNoEnt;
    }
    uint64_t now = Now();
    for (const Miss& m : misses)
        if (m.reg == reg && now < m.until) return kNoEnt;
    uintptr_t pk0 = 0, pk1 = 0;
    uint32_t found = kNoEnt;
    if (st && Get(st + 0x20, pk0) && Get(st + 0x28, pk1) && pk1 > pk0) {
        size_t n = std::min<size_t>((pk1 - pk0) / 4, 16384);
        for (size_t i = 0; i < n; ++i) {
            uint32_t e = 0;
            uint64_t v = 0;
            if (!Get(pk0 + i * 4, e)) break;
            if ((e & 0xfffc0000u) == 0xfffc0000u) continue;
            uintptr_t p = ecs::Elem(st, (int64_t)i, 8);
            if (p && Get(p, v) && v == uid) {
                found = e;
                break;
            }
        }
    }
    if (found == kNoEnt) {
        misses[missNext] = {reg, now + 2000};
        missNext = (missNext + 1) % 4;
        return kNoEnt;
    }
    if (reg != sd.reg) ResetSide(1, reg);
    sd.ent = found;
    LOG("movement: your player on the world's own server found (%x)", found);
    return found;
}

uintptr_t AbilitiesOf(const Side& sd) {
    if (!sd.reg || sd.ent == kNoEnt) return 0;
    return ecs::Of(ecs::Storage(sd.reg, kAbilities), sd.ent, 0x5b8);
}

void PutAbility(uintptr_t ab, int i, uint8_t type, float f, bool b, const uint8_t* saved) {
    uint8_t e[12];
    std::memcpy(e, saved, 12);
    e[0] = type;
    if (type == 3) std::memcpy(e + 4, &f, 4);
    else e[4] = b ? 1 : 0;
    mem::Write(ab + 0x2e8 + (uintptr_t)kAbilityIdx[i] * 12, e, sizeof(e));
}

void GiveBackAbilities(Side& sd) {
    if (!sd.abHeld) return;
    if (uintptr_t ab = AbilitiesOf(sd))
        for (int i = 0; i < 5; ++i) mem::Write(ab + 0x2e8 + (uintptr_t)kAbilityIdx[i] * 12, sd.abSaved[i], 12);
    sd.abHeld = false;
}

bool Abilities(Side& sd, bool fly, bool noclip) {
    uintptr_t ab = AbilitiesOf(sd);
    bool want = fly || noclip;
    if (!ab) {
        sd.abHeld = false;
        return false;
    }
    if (!want) {
        GiveBackAbilities(sd);
        return true;
    }
    if (!sd.abHeld) {
        for (int i = 0; i < 5; ++i)
            if (!mem::Read(ab + 0x2e8 + (uintptr_t)kAbilityIdx[i] * 12, sd.abSaved[i], 12)) return false;
        for (int i = 0; i < 5; ++i)
            if (sd.abSaved[i][0] < 1 || sd.abSaved[i][0] > 3) return false;
        sd.abHeld = true;
    }
    float fs = std::clamp(flySpeed.load(), 0.1f, 20.0f);
    PutAbility(ab, 0, 2, 0, true, sd.abSaved[0]);
    PutAbility(ab, 1, 2, 0, true, sd.abSaved[1]);
    PutAbility(ab, 2, 3, 0.05f * fs, false, sd.abSaved[2]);
    if (noclip) PutAbility(ab, 3, 2, 0, true, sd.abSaved[3]);
    else mem::Write(ab + 0x2e8 + (uintptr_t)kAbilityIdx[3] * 12, sd.abSaved[3], 12);
    PutAbility(ab, 4, 3, fs, false, sd.abSaved[4]);
    return true;
}

void TickMove(uintptr_t reg) {
    uintptr_t creg = clientReg.load();
    if (!creg) return;
    int si;
    uint32_t e;
    bool off = Now() < pauseUntil.load();
    std::unique_lock<std::mutex> lk;
    if (reg == creg) {
        si = 0;
        e = clientEnt.load();
        lk = std::unique_lock<std::mutex>(sideLock[0]);
        if (sides[0].reg != reg || sides[0].ent != e) ResetSide(0, reg);
    } else {
        si = 1;
        lk = std::unique_lock<std::mutex>(sideLock[1]);
        if (!ownWorld.load()) {
            if (reg != sides[1].reg || sides[1].ent == kNoEnt || !(heldSides.load() & 2)) return;
            off = true;
            e = sides[1].ent;
        } else {
            e = FindServerPlayer(reg);
            if (e == kNoEnt) return;
        }
    }
    Side& sd = sides[si];
    sd.ent = e;
    uintptr_t sv = ecs::Of(ecs::Storage(reg, kStateVector), e, 36);
    float vel[3];
    if (!sv || !mem::Read(sv + 0x18, vel, sizeof(vel)) || !Finite(vel, 3)) return;
    uint8_t mi[0x64] = {};
    uintptr_t mip = ecs::Of(ecs::Storage(reg, kMoveInput), e, 0x64);
    bool haveInput = mip && mem::Read(mip, mi, sizeof(mi));
    uint32_t bits = 0;
    uint16_t state = 0;
    if (haveInput) {
        std::memcpy(&bits, mi, 4);
        std::memcpy(&state, mi + 0x60, 2);
    }
    bool jump = (bits & 0x20) || (state & 0x30);
    bool sneak = (bits & 0x1) || (bits & 0x40000);
    if (si == 0) {
        pubJump = jump;
        pubSneak = sneak;
    } else {
        jump = jump || pubJump.load();
        sneak = sneak || pubSneak.load();
    }
    bool ground = Has(reg, kOnGround, e);
    bool water = Has(reg, kInWater, e) || Has(reg, kWaterTravel, e);
    bool lava = Has(reg, kInLava, e) || Has(reg, kLavaTravel, e);
    uint8_t flags = 0;
    uintptr_t fp = ecs::Of(ecs::Storage(reg, kFlags), e, 24);
    bool sprint = fp && Get(fp, flags) && (flags & 8);

    float k = off ? 1.0f : speedMul.load() * (sprint ? sprintMul.load() : walkMul.load());
    HoldFloat(ecs::Of(ecs::Storage(reg, kMoveSpeed), e, 4), std::fabs(k - 1.0f) > 0.001f, k, 0.0f, sd.speedHeld, sd.speedNatural, sd.speedWritten);
    HoldFloat(ecs::Of(ecs::Storage(reg, kStep), e, 4), stepOn.load() && !off, 0.0f, stepHeight.load() + 0.0625f, sd.stepHeld, sd.stepNatural,
              sd.stepWritten);
    bool fly = flyOn.load() && !off, noclip = noclipOn.load() && !off;
    bool abOk = Abilities(sd, fly, noclip);
    if (sd.speedHeld || sd.stepHeld || sd.abHeld) heldSides.fetch_or(1 << si);
    else heldSides.fetch_and(~(1 << si));
    if (off) return;

    if (ownWorld.load() && (noFallOn.load() || fly || noclip)) {
        if (uintptr_t fd = ecs::Of(ecs::Storage(reg, kFall), e, 8)) {
            float zero = 0;
            mem::Write(fd, &zero, sizeof(zero));
        }
    }

    if (!sd.logged) {
        sd.logged = true;
        LOG("movement: %s tick seen, input %d, ground %d, sprint %d, abilities %d", si ? "server" : "your", (int)haveInput, (int)ground, (int)sprint,
            (int)(AbilitiesOf(sd) != 0));
    }

    float nv[3] = {vel[0], vel[1], vel[2]};
    bool changed = false;
    bool jumpEdge = jump && !sd.jumpWas;
    if ((fly || noclip) && !abOk && si == 0) {
        float sp = 0.4f * flySpeed.load();
        float mx = 0, mz = 0, rot[4] = {};
        std::memcpy(&mx, mi + 0x24, 4);
        std::memcpy(&mz, mi + 0x28, 4);
        if (!std::isfinite(mx) || !std::isfinite(mz)) mx = mz = 0;
        uintptr_t rp = ecs::Of(ecs::Storage(reg, kRotation), e, 16);
        float yaw = rp && mem::Read(rp, rot, sizeof(rot)) && Finite(rot, 2) ? rot[1] * 3.14159265f / 180.0f : 0.0f;
        float sn = std::sin(yaw), cs = std::cos(yaw);
        float len = std::sqrt(mx * mx + mz * mz);
        if (len > 1.0f) {
            mx /= len;
            mz /= len;
        }
        nv[0] = (mx * cs - mz * sn) * sp;
        nv[2] = (mz * cs + mx * sn) * sp;
        nv[1] = (jump ? sp : 0.0f) - (sneak ? sp : 0.0f);
        changed = true;
    } else if (!fly && !noclip) {
        if (jesusOn.load() && (water || lava) && !sneak && nv[1] < 0.1f) {
            nv[1] = 0.1f;
            changed = true;
        }
        if (glideOn.load() && !ground && !water && !lava && nv[1] < -0.08f) {
            nv[1] = -0.08f;
            changed = true;
        }
        if (airJumpOn.load()) {
            if (si == 0) {
                if (jumpEdge && !ground && !water && !lava) {
                    nv[1] = 0.42f;
                    changed = true;
                    airJumps.fetch_add(1);
                }
            } else {
                uint32_t n = airJumps.load();
                if (n != sd.seenAirJumps) {
                    sd.seenAirJumps = n;
                    if (!ground && !water && !lava) {
                        nv[1] = 0.42f;
                        changed = true;
                    }
                }
            }
        }
        if (highJumpOn.load() && sd.wasGround && !ground && nv[1] > 0.2f && nv[1] < 0.75f && sd.lastVy <= 0.01f) {
            float v0 = nv[1] / 0.98f + 0.08f;
            float scaled = v0 * std::sqrt(std::max(1.0f, jumpMul.load()));
            nv[1] = (scaled - 0.08f) * 0.98f;
            changed = true;
        }
    }
    sd.jumpWas = jump;
    sd.wasGround = ground;
    sd.lastVy = nv[1];
    if (changed && Finite(nv, 3)) mem::Write(sv + 0x18, nv, sizeof(nv));
}

void GiveBackSide(int si, bool alive) {
    std::lock_guard<std::mutex> l(sideLock[si]);
    Side& sd = sides[si];
    if (alive && sd.reg && sd.ent != kNoEnt) {
        GiveBackAbilities(sd);
        bool no = false;
        HoldFloat(ecs::Of(ecs::Storage(sd.reg, kStep), sd.ent, 4), no, 0.0f, 0.0f, sd.stepHeld, sd.stepNatural, sd.stepWritten);
        HoldFloat(ecs::Of(ecs::Storage(sd.reg, kMoveSpeed), sd.ent, 4), no, 1.0f, 0.0f, sd.speedHeld, sd.speedNatural, sd.speedWritten);
    }
    sd.abHeld = sd.stepHeld = sd.speedHeld = false;
    heldSides.fetch_and(~(1 << si));
}

void GiveBackAll(bool leaving) {
    pauseUntil = Now() + 3000;
    uint64_t now = Now();
    bool rendering = now - prepAt.load() < 1000;
    bool clientAlive = (leaving || rendering) && sides[0].reg == clientReg.load();
    bool serverRunning = now - serverAt.load() < 300;
    bool serverAlive = (leaving || rendering) && ownWorld.load();
    GiveBackSide(0, clientAlive);
    if (serverAlive && serverRunning && leaving) return;
    GiveBackSide(1, serverAlive);
}

bool screenSeen = false;

void InputTick(uintptr_t reg) {
    if (reg != clientReg.load()) return;
    uint32_t e = clientEnt.load();
    uintptr_t mip = ecs::Of(ecs::Storage(reg, kMoveInput), e, 0x64);
    if (!mip) return;
    if (freecamOn.load()) {
        uint8_t mi[0x64];
        if (!mem::Read(mip, mi, sizeof(mi))) return;
        uint32_t bits;
        std::memcpy(&bits, mi, 4);
        bits &= ~0x40021u;
        std::memcpy(mi, &bits, 4);
        std::memset(mi + 0x04, 0, 8);
        std::memset(mi + 0x24, 0, 8);
        uint16_t st;
        std::memcpy(&st, mi + 0x60, 2);
        st &= ~0x30;
        std::memcpy(mi + 0x60, &st, 2);
        mem::Write(mip, mi, sizeof(mi));
        return;
    }
    if (!invMoveOn.load()) return;
    HWND fg = GetForegroundWindow();
    DWORD pid = 0;
    if (!fg || !GetWindowThreadProcessId(fg, &pid) || pid != GetCurrentProcessId()) return;
    if (menuOpen.load() && menuFocused.load()) return;
    if (!CursorShowing() || !Has(reg, kScreen, e)) return;
    if (!screenSeen) {
        screenSeen = true;
        LOG("inventory move: container screen seen");
    }
    auto down = [](int vk) { return KeyOk(vk) && (GetAsyncKeyState(vk) & 0x8000) != 0; };
    float f = (down(keyFwd) ? 1.0f : 0.0f) - (down(keyBack) ? 1.0f : 0.0f);
    float s = (down(keyLeft) ? 1.0f : 0.0f) - (down(keyRight) ? 1.0f : 0.0f);
    float l = std::sqrt(f * f + s * s);
    if (l > 1.0f) {
        f /= l;
        s /= l;
    }
    if (down(keySneak)) {
        f *= 0.3f;
        s *= 0.3f;
    }
    float v[2] = {s, f};
    mem::Write(mip + 0x24, v, sizeof(v));
    if (down(keyJump)) {
        uint32_t bits = 0;
        if (Get(mip, bits)) {
            bits |= 0x20;
            mem::Write(mip, &bits, sizeof(bits));
        }
    }
}

using SysTickFn = void(__fastcall*)(void*, void*);
SysTickFn oJumpTick = nullptr, oInputTick = nullptr;

void __fastcall hkJumpTick(void* sys, void* ctx) {
    HookGuard g;
    if (active.load() && ctx && AnyMove()) {
        uintptr_t owner = Val<uintptr_t>((uintptr_t)ctx);
        if (owner) TickMove(owner + 0x30);
    }
    oJumpTick(sys, ctx);
}

void __fastcall hkInputTick(void* sys, void* ctx) {
    HookGuard g;
    oInputTick(sys, ctx);
    if (active.load() && ctx && (invMoveOn.load() || freecamOn.load())) {
        uintptr_t owner = Val<uintptr_t>((uintptr_t)ctx);
        if (owner) InputTick(owner + 0x30);
    }
}

namespace blocks {

constexpr int kOres = 12;
constexpr int kStore = 32;
constexpr int kTrapped = kStore + 9;

struct Hit {
    int x, y, z;
    int kind;
};

using GetBlockFn = uintptr_t(__fastcall*)(uintptr_t, const int*);
using GetChunkFn = uintptr_t(__fastcall*)(uintptr_t, const int*);
using StorageFn = uintptr_t(__fastcall*)(uintptr_t, uint64_t);

bool InImage(uintptr_t f) { return f > base && f < base + imageSize; }

uintptr_t CallBlock(uintptr_t fn, uintptr_t bs, const int* pos) {
    __try {
        return ((GetBlockFn)fn)(bs, pos);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
}

uintptr_t CallChunk(uintptr_t fn, uintptr_t bs, const int* pos) {
    __try {
        return ((GetChunkFn)fn)(bs, pos);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
}

uintptr_t CallStorage(uintptr_t fn, uintptr_t st, uint64_t index) {
    __try {
        return ((StorageFn)fn)(st, index);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
}

std::string Name(uintptr_t block) {
    uintptr_t legacy = Val<uintptr_t>(block + 0x68);
    if (!legacy) return {};
    uint8_t kind = 0xff;
    if (!Get(legacy + 0x110, kind)) return {};
    if (kind == 0) return mem::Str(legacy + 0xf0, 96);
    if (kind != 1) return {};
    uintptr_t p = Val<uintptr_t>(legacy + 0xf0);
    char buf[97] = {};
    if (!p || !mem::Read(p, buf, 96)) {
        for (int i = 0; i < 96 && p; ++i)
            if (!Get(p + i, buf[i]) || !buf[i]) break;
    }
    return std::string(buf, strnlen(buf, 96));
}

int Classify(const std::string& full) {
    if (full.rfind("minecraft:", 0) != 0) return full.size() > 4 && full.compare(full.size() - 4, 4, "_ore") == 0 ? 11 : -1;
    std::string n = full.substr(10);
    auto ore = [&](const char* a) { return n == a || n == std::string("deepslate_") + a; };
    if (ore("coal_ore")) return 0;
    if (ore("copper_ore")) return 1;
    if (ore("iron_ore")) return 2;
    if (ore("gold_ore")) return 3;
    if (ore("redstone_ore") || n == "lit_redstone_ore" || n == "lit_deepslate_redstone_ore") return 4;
    if (ore("lapis_ore")) return 5;
    if (ore("diamond_ore")) return 6;
    if (ore("emerald_ore")) return 7;
    if (n == "quartz_ore") return 8;
    if (n == "nether_gold_ore") return 9;
    if (n == "ancient_debris") return 10;
    if (n.size() > 4 && n.compare(n.size() - 4, 4, "_ore") == 0) return 11;
    if (n == "trapped_chest") return kTrapped;
    if (n == "ender_chest") return kStore + 1;
    if (n == "chest" || n.find("copper_chest") != std::string::npos) return kStore;
    if (n == "barrel") return kStore + 2;
    if (n.find("shulker_box") != std::string::npos) return kStore + 3;
    if (n == "furnace" || n == "lit_furnace" || n == "smoker" || n == "lit_smoker" || n == "blast_furnace" || n == "lit_blast_furnace") return kStore + 4;
    if (n == "hopper" || n == "dropper" || n == "dispenser") return kStore + 5;
    if (n == "brewing_stand") return kStore + 6;
    if (n == "mob_spawner" || n == "trial_spawner") return kStore + 8;
    return -1;
}

struct Chunk {
    std::vector<Hit> hits;
    bool ores = false;
};

uintptr_t lastBs = 0;
std::unordered_map<uintptr_t, int8_t> kindOf;
std::unordered_map<int64_t, Chunk> chunks;
std::vector<std::pair<int, int>> order;
size_t cursor = 0;
int centerX = INT32_MIN, centerZ = INT32_MIN;
bool dirty = false, logged = false, loggedFail = false;
std::mutex lock;
std::vector<Hit> shown;

int64_t Key(int cx, int cz) { return ((int64_t)cx << 32) ^ (uint32_t)cz; }

int KindOf(uintptr_t block) {
    if (!block) return -1;
    auto it = kindOf.find(block);
    if (it != kindOf.end()) return it->second;
    if (kindOf.size() > 50000) kindOf.clear();
    int k = Classify(Name(block));
    kindOf[block] = (int8_t)k;
    return k;
}

void Reset() {
    chunks.clear();
    kindOf.clear();
    cursor = 0;
    centerX = centerZ = INT32_MIN;
    dirty = true;
}

void Publish() {
    std::vector<Hit> all;
    for (auto& [k, c] : chunks) all.insert(all.end(), c.hits.begin(), c.hits.end());
    std::lock_guard<std::mutex> g(lock);
    shown.swap(all);
}

void Clear() {
    if (chunks.empty() && !dirty) return;
    chunks.clear();
    dirty = false;
    std::lock_guard<std::mutex> g(lock);
    shown.clear();
}

void ScanOres(uintptr_t chunk, int cx, int cz, int minY, int y0, int y1, std::vector<Hit>& out) {
    uintptr_t s0 = 0, s1 = 0;
    if (!Get(chunk + 0x228, s0) || !Get(chunk + 0x230, s1) || s1 <= s0) return;
    size_t subs = (s1 - s0) / 0x68;
    if (subs > 64) return;
    int first = std::max(0, (y0 - minY) >> 4), last = std::min((int)subs - 1, (y1 - minY) >> 4);
    uintptr_t lastBlock = 0;
    int lastKind = -1;
    for (int si = first; si <= last; ++si) {
        uintptr_t st = Val<uintptr_t>(s0 + (size_t)si * 0x68 + 0x30);
        if (!st) continue;
        uintptr_t vt = Val<uintptr_t>(st);
        uintptr_t fn = vt ? Val<uintptr_t>(vt + 0x18) : 0;
        if (!InImage(fn)) continue;
        int baseY = minY + si * 16;
        for (int idx = 0; idx < 4096; ++idx) {
            int y = baseY + (idx & 15);
            if (y < y0 || y > y1) continue;
            uintptr_t b = CallStorage(fn, st, (uint64_t)idx);
            int k;
            if (b == lastBlock) k = lastKind;
            else {
                k = KindOf(b);
                lastBlock = b;
                lastKind = k;
            }
            if (k < 0 || k >= kOres) continue;
            if (out.size() >= 4096) return;
            out.push_back({cx * 16 + ((idx >> 8) & 15), y, cz * 16 + ((idx >> 4) & 15), k});
        }
    }
}

void ScanStorage(uintptr_t chunk, uintptr_t bs, uintptr_t getBlock, int cx, int cz, int minY, std::vector<Hit>& out) {
    uintptr_t head = 0;
    uint64_t count = 0;
    if (!Get(chunk + 0x14c8, head) || !Get(chunk + 0x14d0, count) || !head || count > 65536) return;
    uintptr_t n = Val<uintptr_t>(head);
    for (int guard = 0; n && n != head && guard < 4096; ++guard) {
        uint8_t xz[2] = {};
        int16_t ry = 0;
        if (!mem::Read(n + 0x10, xz, 2) || !Get(n + 0x12, ry)) break;
        int pos[3] = {cx * 16 + (xz[0] & 15), minY + ry, cz * 16 + (xz[1] & 15)};
        int k = KindOf(CallBlock(getBlock, bs, pos));
        if (k >= kStore && out.size() < 4096) out.push_back({pos[0], pos[1], pos[2], k});
        n = Val<uintptr_t>(n);
    }
}

void Scan(uintptr_t actor, float px, float py, float pz) {
    bool ores = xrayOn.load(), store = storageOn.load();
    if (!ores && !store) {
        Clear();
        return;
    }
    uintptr_t dim = Val<uintptr_t>(actor + 0x1f0), ctrl = Val<uintptr_t>(actor + 0x1f8);
    if (!dim || !ctrl || Val<int32_t>(ctrl + 8) <= 0) return;
    uintptr_t dvt = Val<uintptr_t>(dim);
    uintptr_t bsFn = dvt ? Val<uintptr_t>(dvt + 0x68) : 0;
    if (!InImage(bsFn)) return;
    uintptr_t bs = CallChunk(bsFn, dim, nullptr);
    uintptr_t vt = bs ? Val<uintptr_t>(bs) : 0;
    uintptr_t getBlock = vt ? Val<uintptr_t>(vt + 0x10) : 0, getChunk = vt ? Val<uintptr_t>(vt + 0x150) : 0;
    if (!InImage(getBlock) || !InImage(getChunk)) {
        if (!loggedFail) {
            loggedFail = true;
            LOG("blocks: world blocks could not be read (%p)", (void*)(vt ? vt - base : 0));
        }
        return;
    }
    if (bs != lastBs) {
        lastBs = bs;
        Reset();
    }
    int16_t hy[2] = {};
    if (!mem::Read(bs + 0x38, hy, sizeof(hy))) return;
    int maxY = hy[0], minY = hy[1];
    if (maxY <= minY || maxY - minY > 4096) return;
    float xr = xrayRange.load(), sr = storageRange.load();
    int rx = ores ? (int)std::ceil(xr / 16.0f) : -1, rs = store ? (int)std::ceil(sr / 16.0f) : -1;
    int r = std::max(rx, rs);
    int cx = (int)std::floor(px / 16.0f), cz = (int)std::floor(pz / 16.0f);
    if ((int)order.size() != (2 * r + 1) * (2 * r + 1)) {
        order.clear();
        for (int dx = -r; dx <= r; ++dx)
            for (int dz = -r; dz <= r; ++dz) order.push_back({dx, dz});
        std::sort(order.begin(), order.end(), [](auto a, auto b) { return a.first * a.first + a.second * a.second < b.first * b.first + b.second * b.second; });
        cursor = 0;
    }
    if (cx != centerX || cz != centerZ) {
        centerX = cx;
        centerZ = cz;
        for (auto it = chunks.begin(); it != chunks.end();) {
            int kx = (int)(it->first >> 32), kz = (int)(int32_t)(it->first & 0xffffffff);
            if (std::abs(kx - cx) > r + 1 || std::abs(kz - cz) > r + 1) {
                it = chunks.erase(it);
                dirty = true;
            } else
                ++it;
        }
    }
    int y0 = std::max(minY, (int)std::floor(py - xr)), y1 = std::min(maxY - 1, (int)std::floor(py + xr));
    int budget = 32;
    for (int step = 0; step < (int)order.size() && budget > 0; ++step) {
        auto [dx, dz] = order[cursor];
        cursor = (cursor + 1) % order.size();
        int ax = cx + dx, az = cz + dz;
        bool wantOres = ores && std::max(std::abs(dx), std::abs(dz)) <= rx;
        bool wantStore = store && std::max(std::abs(dx), std::abs(dz)) <= rs;
        if (!wantOres && !wantStore) continue;
        int cpos[2] = {ax, az};
        uintptr_t chunk = CallChunk(getChunk, bs, cpos);
        Chunk c;
        if (chunk) {
            if (wantOres) ScanOres(chunk, ax, az, minY, y0, y1, c.hits);
            if (wantStore) ScanStorage(chunk, bs, getBlock, ax, az, minY, c.hits);
        }
        c.ores = wantOres;
        chunks[Key(ax, az)] = std::move(c);
        dirty = true;
        budget -= wantOres ? 32 : 1;
    }
    if (!logged) {
        logged = true;
        LOG("blocks: reading world blocks, height %d to %d, %zu kinds seen", minY, maxY, kindOf.size());
    }
    if (dirty) {
        dirty = false;
        Publish();
    }
}

}

uintptr_t timerCi = 0;
float timerWritten = 0;
std::atomic<float> serverTimerWritten{0};

void ClientTimer(void* screen, void* lr) {
    uintptr_t ci = Val<uintptr_t>((uintptr_t)screen + 0x198);
    if (!ci || Val<uintptr_t>(ci) != base + kClientInstanceVtable || Val<uintptr_t>(ci + 0x1f0) != (uintptr_t)lr) return;
    if (ci != timerCi) {
        timerCi = ci;
        timerWritten = 0;
    }
    float cur = 0;
    if (!Get(ci + 0xf00, cur)) return;
    bool on = timerOn.load() && ownWorld.load() && Now() >= pauseUntil.load();
    float want = on ? 20.0f * std::clamp(timerSpeed.load(), 0.1f, 10.0f) : 20.0f;
    if (cur == want || !(cur == 20.0f || (timerWritten != 0 && cur == timerWritten))) return;
    mem::Write(ci + 0xf00, &want, sizeof(want));
    timerWritten = on ? want : 0;
}

void TimerOff() {
    if (!timerCi || !timerWritten) return;
    float cur = 0, twenty = 20.0f;
    if (Get(timerCi + 0xf00, cur) && cur == timerWritten) mem::Write(timerCi + 0xf00, &twenty, sizeof(twenty));
    timerWritten = 0;
}

using AdvanceFn = void(__fastcall*)(void*, float, bool);
AdvanceFn oAdvance = nullptr;

void __fastcall hkAdvance(void* t, float step, bool b) {
    HookGuard g;
    if (t && (uintptr_t)_ReturnAddress() == base + kServerTimerReturn) {
        float cur = 0;
        if (Get((uintptr_t)t, cur)) {
            bool on = active.load() && timerOn.load() && ownWorld.load() && Now() >= pauseUntil.load();
            float want = on ? 20.0f * std::clamp(timerSpeed.load(), 0.1f, 10.0f) : 20.0f;
            float was = serverTimerWritten.load();
            if (cur != want && (cur == 20.0f || (was != 0 && cur == was))) {
                mem::Write((uintptr_t)t, &want, sizeof(want));
                serverTimerWritten = on ? want : 0.0f;
            }
        }
    }
    oAdvance(t, step, b);
}

namespace freecam {

uint32_t camEnt = kNoEnt;
uintptr_t camReg = 0;
float lastCam[3] = {};
bool lastOk = false;
bool on = false;
float pos[3] = {};
uint64_t lastTick = 0;
bool missLogged = false;

uintptr_t Find(uintptr_t reg) {
    uintptr_t st = ecs::Storage(reg, kCamera);
    if (!st) return 0;
    if (reg != camReg) {
        camReg = reg;
        camEnt = kNoEnt;
    }
    if (camEnt != kNoEnt)
        if (uintptr_t cc = ecs::Of(st, camEnt, 0x128)) return cc;
    camEnt = kNoEnt;
    if (!lastOk) return 0;
    uintptr_t pk0 = 0, pk1 = 0;
    if (!Get(st + 0x20, pk0) || !Get(st + 0x28, pk1) || pk1 <= pk0) return 0;
    size_t n = std::min<size_t>((pk1 - pk0) / 4, 256);
    for (size_t i = 0; i < n; ++i) {
        uint32_t e = 0;
        if (!Get(pk0 + i * 4, e) || (e & 0xfffc0000u) == 0xfffc0000u) continue;
        uintptr_t cc = ecs::Elem(st, (int64_t)i, 0x128);
        float p[3];
        if (!cc || !mem::Read(cc + 0x48, p, sizeof(p))) continue;
        if (std::fabs(p[0] - lastCam[0]) < 0.001f && std::fabs(p[1] - lastCam[1]) < 0.001f && std::fabs(p[2] - lastCam[2]) < 0.001f) {
            camEnt = e;
            LOG("freecam: camera found (%x of %zu)", e, n);
            return cc;
        }
    }
    if (!missLogged) {
        missLogged = true;
        LOG("freecam: camera not found among %zu", n);
    }
    return 0;
}

void Steer(uintptr_t actor, float dt) {
    uintptr_t reg = Val<uintptr_t>(actor + 0x10);
    uint32_t e = Val<uint32_t>(actor + 0x18);
    float rot[4] = {};
    uintptr_t rp = ecs::Of(ecs::Storage(reg, kRotation), e, 16);
    if (!rp || !mem::Read(rp, rot, sizeof(rot)) || !Finite(rot, 2)) return;
    HWND fg = GetForegroundWindow();
    DWORD pid = 0;
    if (!fg || !GetWindowThreadProcessId(fg, &pid) || pid != GetCurrentProcessId()) return;
    if (menuOpen.load() && menuFocused.load()) return;
    if (CursorShowing()) return;
    auto down = [](int vk) { return KeyOk(vk) && (GetAsyncKeyState(vk) & 0x8000) != 0; };
    float f = (down(keyFwd) ? 1.0f : 0.0f) - (down(keyBack) ? 1.0f : 0.0f);
    float s = (down(keyLeft) ? 1.0f : 0.0f) - (down(keyRight) ? 1.0f : 0.0f);
    float u = (down(keyJump) ? 1.0f : 0.0f) - (down(keySneak) ? 1.0f : 0.0f);
    float pitch = rot[0] * 3.14159265f / 180.0f, yaw = rot[1] * 3.14159265f / 180.0f;
    float fw[3] = {-std::sin(yaw) * std::cos(pitch), -std::sin(pitch), std::cos(yaw) * std::cos(pitch)};
    float lf[3] = {std::cos(yaw), 0.0f, std::sin(yaw)};
    float sp = 10.0f * std::clamp(freecamSpeed.load(), 0.1f, 20.0f) * (down(keySprint) ? 2.0f : 1.0f) * dt;
    for (int i = 0; i < 3; ++i) pos[i] += (fw[i] * f + lf[i] * s) * sp;
    pos[1] += u * sp;
}

}

void __fastcall hkPrep(void* screen, void* ctx, void* lr, void* actor) {
    HookGuard g;
    bool on = active.load();
    if (on && actor && hurtOn.load()) ClearHurt((uintptr_t)actor);
    uintptr_t cc = 0;
    float saved[3];
    bool swapped = false;
    if (on && actor && lr) {
        uintptr_t reg = Val<uintptr_t>((uintptr_t)actor + 0x10);
        uint32_t pe = Val<uint32_t>((uintptr_t)actor + 0x18);
        clientReg = reg;
        clientEnt = pe;
        uint64_t uid = 0;
        if (uintptr_t up = ecs::Of(ecs::Storage(reg, kUid), pe, 8)) Get(up, uid);
        clientUid = uid;
        ClientTimer(screen, lr);
        uint64_t now = Now();
        float dt = freecam::lastTick ? std::clamp((float)(now - freecam::lastTick) / 1000.0f, 0.0f, 0.1f) : 0.0f;
        freecam::lastTick = now;
        if (freecamOn.load()) {
            cc = freecam::Find(reg);
            if (cc && mem::Read(cc + 0x48, saved, sizeof(saved)) && Finite(saved, 3)) {
                if (!freecam::on) {
                    std::memcpy(freecam::pos, saved, sizeof(saved));
                    freecam::on = true;
                }
                freecam::Steer((uintptr_t)actor, dt);
                if (Finite(freecam::pos, 3)) swapped = mem::Write(cc + 0x48, freecam::pos, sizeof(freecam::pos));
            }
        } else {
            freecam::on = false;
        }
    }
    oPrep(screen, ctx, lr, actor);
    if (swapped) mem::Write(cc + 0x48, saved, sizeof(saved));
    if (!on || !actor || !lr) return;
    prepAt = Now();
    if (uintptr_t lrp = Val<uintptr_t>((uintptr_t)lr + kLevelRendererPlayer); lrp && Val<uintptr_t>(lrp) == base + kLrpVtable) {
        if (!swapped) freecam::lastOk = mem::Read(lrp + 0x654, freecam::lastCam, sizeof(freecam::lastCam)) && Finite(freecam::lastCam, 3);
        if (noFogOn.load()) {
            float fog[2] = {100000.0f, 200000.0f};
            mem::Write(lrp + 0x43c, fog, sizeof(fog));
        }
    }
    Collect((uintptr_t)lr, (uintptr_t)actor);
    {
        float p[3];
        bool hp;
        {
            std::lock_guard<std::mutex> l(snapLock);
            p[0] = snap.px;
            p[1] = snap.py;
            p[2] = snap.pz;
            hp = snap.hasPos;
        }
        if (hp) blocks::Scan((uintptr_t)actor, p[0], p[1], p[2]);
    }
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
    if (active.load() && (zoomNow.load() > 1.05f || freecamOn.load())) return true;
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
    GiveBackAll(true);
    TimerOff();
    LOG("leaving the world");
    return oLeave(a, b, c, d, e, f, g, h, i, j, k, l);
}

bool Gameplay();

float rawRestX = 0, rawRestY = 0;
float feedRestX = 0, feedRestY = 0;
bool feedLogged = false;

using FeedFn = void(__fastcall*)(void*, char, char, short, short, short, short, int, bool);
FeedFn oFeed = nullptr;

void __fastcall hkFeed(void* self, char button, char data, short x, short y, short dx, short dy, int id, bool still) {
    HookGuard g;
    if (active.load()) {
        if (!feedLogged && button == 0 && (dx || dy)) {
            feedLogged = true;
            LOG("mouse: game input seen");
        }
        if (menuOpen.load() && menuFocused.load() && !overlay::Failed()) {
            if (button == 0) {
                if (dx || dy) overlay::AddMouse((float)dx, (float)dy);
                return;
            }
            if (button != 4 && data == 0) oFeed(self, button, 0, x, y, 0, 0, id, still);
            return;
        }
        if (button == 4 && zoomOn.load() && zoomWheel.load() && Gameplay()) return;
        float z = zoomNow.load();
        if (button == 0 && z > 1.01f && (dx || dy)) {
            float fx = dx / z + feedRestX, fy = dy / z + feedRestY;
            short ix = (short)std::trunc(fx), iy = (short)std::trunc(fy);
            feedRestX = fx - ix;
            feedRestY = fy - iy;
            dx = ix;
            dy = iy;
        }
    }
    oFeed(self, button, data, x, y, dx, dy, id, still);
}

namespace particles {

struct Kind {
    const char* label;
    const char* words;
};

const Kind kKinds[] = {
    {"Explosions", "explosion|explode|huge_explo"},
    {"Potion effects", "spell|potion|mobspell|effect"},
    {"Smoke", "smoke|campfire"},
    {"Fire and flames", "flame|fire|candle|lava_particle|soul"},
    {"Drips", "drip|falling_|dripstone"},
    {"Rain, bubbles and splashes", "rain|splash|bubble|water|wake"},
    {"Block bits and dust", "destroy|break|terrain|block|dust|crumble"},
    {"Hits", "crit|damage|sweep|attack"},
    {"Magic", "enchant|portal|end_rod|totem|witch|conduit|sculk|sonic|shriek|dragon|vibration|trial|ominous|vault"},
    {"Hearts, notes and villagers", "heart|villager|happy|angry|note"},
    {"Snow, ash and leaves", "snow|ash|spore|leaf|leaves|cherry|pollen|firefly|egg|blossom"},
    {"Everything else", ""},
};
constexpr int kCount = (int)(sizeof(kKinds) / sizeof(kKinds[0]));

std::mutex lock;
std::unordered_map<uint64_t, int> cache;
std::atomic<int> logged{0};

bool NameOf(uintptr_t inf, char* out, size_t cap) {
    uint8_t k = 0;
    if (!Get(inf + 0x38, k)) return false;
    uintptr_t str = 0;
    size_t len = 0;
    if (k == 1) {
        if (!Get(inf + 0x18, str) || !str) return false;
        len = cap - 1;
    } else if (k == 0) {
        uint64_t size = 0, capacity = 0;
        if (!Get(inf + 0x28, size) || !Get(inf + 0x30, capacity) || size == 0 || size > 512) return false;
        str = capacity >= 16 ? Val<uintptr_t>(inf + 0x18) : inf + 0x18;
        if (!str) return false;
        len = std::min<size_t>((size_t)size, cap - 1);
    } else {
        return false;
    }
    size_t n = 0;
    for (; n < len; ++n) {
        char c = 0;
        if (!Get(str + n, c) || !c) break;
        out[n] = c;
    }
    out[n] = 0;
    return n > 0;
}

int Classify(const char* name) {
    std::string s(name);
    size_t colon = s.find(':');
    if (colon != std::string::npos) s = s.substr(colon + 1);
    for (int i = 0; i < kCount; ++i) {
        std::string w = kKinds[i].words;
        if (w.empty()) return i;
        size_t a = 0;
        while (a <= w.size()) {
            size_t b = w.find('|', a);
            if (b == std::string::npos) b = w.size();
            if (b > a && s.find(w.substr(a, b - a)) != std::string::npos) return i;
            a = b + 1;
        }
    }
    return kCount - 1;
}

int KindOf(uintptr_t inf) {
    uint64_t h = 0;
    if (!Get(inf + 0x10, h)) return -1;
    {
        std::lock_guard<std::mutex> l(lock);
        auto it = cache.find(h);
        if (it != cache.end()) return it->second;
    }
    char name[160];
    int kind = NameOf(inf, name, sizeof(name)) ? Classify(name) : -1;
    if (kind >= 0 && logged.fetch_add(1) < 40) LOG("particles: %s -> %s", name, kKinds[kind].label);
    std::lock_guard<std::mutex> l(lock);
    if (cache.size() < 4096) cache[h] = kind;
    return kind;
}

using CreateFn = uint64_t*(__fastcall*)(void*, uint64_t*, void**, void*, void*);
CreateFn oCreate = nullptr;

uint64_t* __fastcall hkCreate(void* eng, uint64_t* out, void** info, void* at, void* vars) {
    HookGuard g;
    if (active.load() && npOn.load() && info) {
        uintptr_t inf = Val<uintptr_t>((uintptr_t)info);
        int kind = inf ? KindOf(inf) : -1;
        if (kind >= 0 && (npMask.load() & (1u << kind))) {
            static void* none[2] = {nullptr, nullptr};
            return oCreate(eng, out, none, at, vars);
        }
    }
    return oCreate(eng, out, info, at, vars);
}

}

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
    int k0[5] = {'S', 'A', 'D', VK_SPACE, VK_SHIFT}, k1[5] = {'S', 'A', 'D', VK_SPACE, VK_SHIFT};
    const char* const names[5] = {"back", "left", "right", "jump", "sneak"};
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
            else
                for (int i = 0; i < 5; ++i) {
                    if (k == std::string("keyboard_type_0_key.") + names[i]) k0[i] = v;
                    else if (k == std::string("keyboard_type_1_key.") + names[i]) k1[i] = v;
                }
        }
    }
    sprintKey = full ? sprint1 : sprint0;
    forwardKey = full ? fwd1 : fwd0;
    const int* k = full ? k1 : k0;
    keyFwd = forwardKey;
    keySprint = sprintKey;
    keyBack = k[0];
    keyLeft = k[1];
    keyRight = k[2];
    keyJump = k[3];
    keySneak = k[4];
    LOG("keys: sprint %d, forward %d, back %d, left %d, right %d, jump %d, sneak %d", sprintKey, forwardKey, keyBack, keyLeft, keyRight, keyJump,
        keySneak);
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
core::Feature* fEspHealth = nullptr;
core::Feature* fFly = nullptr;
core::Feature* fFlySpeed = nullptr;
core::Feature* fGlide = nullptr;
core::Feature* fSpeed = nullptr;
core::Feature* fSpeedAmount = nullptr;
core::Feature* fWalk = nullptr;
core::Feature* fSprintSpeed = nullptr;
core::Feature* fAirJump = nullptr;
core::Feature* fHighJump = nullptr;
core::Feature* fJumpHeight = nullptr;
core::Feature* fStep = nullptr;
core::Feature* fStepHeight = nullptr;
core::Feature* fJesus = nullptr;
core::Feature* fInvMove = nullptr;
core::Feature* fXray = nullptr;
core::Feature* fXrayRange = nullptr;
core::Feature* fStorage = nullptr;
core::Feature* fStorageRange = nullptr;
core::Feature* fNoclip = nullptr;
core::Feature* fNoFall = nullptr;
core::Feature* fNoFog = nullptr;
core::Feature* fTimer = nullptr;
core::Feature* fTimerSpeed = nullptr;
core::Feature* fParticles = nullptr;
core::Feature* fFreecam = nullptr;
core::Feature* fFreecamSpeed = nullptr;
std::vector<core::Feature*> partPick;
std::vector<core::Feature*> orePick, storePick;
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

std::vector<std::pair<std::string, float>> rememberedValues;

void Remember(core::Model& m) {
    for (core::Feature& f : m.features) {
        if (f.kind == core::Kind::Slider && f.counts && f.value != f.def) {
            if (std::none_of(rememberedValues.begin(), rememberedValues.end(), [&](const auto& r) { return r.first == f.id; }))
                rememberedValues.push_back({f.id, f.value});
            core::SetValue(m, f, f.def);
            continue;
        }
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
    for (const auto& [id, v] : rememberedValues)
        if (core::Feature* f = m.find(id)) {
            if (f->value != v) ++n;
            core::SetValue(m, *f, v);
        }
    rememberedValues.clear();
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
    healthOn = (On(fEsp) && fEspHealth && fEspHealth->on) || On(fNametags);
    flyOn = On(fFly);
    flySpeed = Value(fFlySpeed, 1.0f);
    glideOn = On(fGlide);
    speedMul = On(fSpeed) ? Value(fSpeedAmount, 1.5f) : 1.0f;
    walkMul = Value(fWalk, 1.0f);
    sprintMul = Value(fSprintSpeed, 1.0f);
    airJumpOn = On(fAirJump);
    highJumpOn = On(fHighJump);
    jumpMul = Value(fJumpHeight, 2.0f);
    stepOn = On(fStep);
    stepHeight = Value(fStepHeight, 1.0f);
    jesusOn = On(fJesus);
    invMoveOn = On(fInvMove);
    xrayOn = On(fXray);
    xrayRange = Value(fXrayRange, 32.0f);
    storageOn = On(fStorage);
    storageRange = Value(fStorageRange, 64.0f);
    cartsOn = On(fStorage) && storePick.size() > 7 && storePick[7] && storePick[7]->on;
    noclipOn = On(fNoclip);
    noFallOn = On(fNoFall);
    noFogOn = On(fNoFog);
    timerOn = On(fTimer);
    timerSpeed = Value(fTimerSpeed, 1.5f);
    freecamOn = On(fFreecam);
    freecamSpeed = Value(fFreecamSpeed, 1.0f);
    npOn = On(fParticles);
    uint32_t mask = 0;
    for (size_t i = 0; i < partPick.size() && i < 32; ++i)
        if (partPick[i] && partPick[i]->on) mask |= 1u << i;
    npMask = mask;
    ownWorld = world == World::Own;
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

ImU32 BlockColor(int kind, int alpha) {
    static const int ore[blocks::kOres][3] = {{60, 60, 60},    {225, 130, 80}, {225, 195, 165}, {255, 215, 40},  {255, 40, 40},   {50, 90, 230},
                                              {80, 235, 235}, {40, 225, 90},  {245, 240, 230}, {255, 185, 40},  {150, 95, 70},   {235, 80, 235}};
    static const int box[10][3] = {{255, 150, 40}, {170, 70, 255}, {150, 100, 55}, {255, 120, 200}, {150, 150, 150},
                                   {90, 90, 95},   {245, 225, 60}, {255, 190, 120}, {60, 220, 235}, {235, 50, 50}};
    const int* c = kind < blocks::kOres ? ore[std::clamp(kind, 0, blocks::kOres - 1)] : box[std::clamp(kind - blocks::kStore, 0, 9)];
    return IM_COL32(c[0], c[1], c[2], alpha);
}

void Cube(ImDrawList* dl, const View& v, const float lo[3], const float hi[3], ImU32 col, float thick) {
    static const int e[12][2] = {{0, 1}, {1, 3}, {3, 2}, {2, 0}, {4, 5}, {5, 7}, {7, 6}, {6, 4}, {0, 4}, {1, 5}, {2, 6}, {3, 7}};
    float p[8][3];
    for (int i = 0; i < 8; ++i) {
        p[i][0] = (i & 1) ? hi[0] : lo[0];
        p[i][1] = (i & 4) ? hi[1] : lo[1];
        p[i][2] = (i & 2) ? hi[2] : lo[2];
    }
    for (const auto& ed : e) {
        ImVec2 a, b;
        if (Segment(v, p[ed[0]], p[ed[1]], a, b)) dl->AddLine(a, b, col, thick);
    }
}

void DrawBlocks(ImDrawList* dl, const View& v, const Snap& s, bool ores, bool store) {
    std::vector<blocks::Hit> hits;
    {
        std::lock_guard<std::mutex> g(blocks::lock);
        hits = blocks::shown;
    }
    float xr = Value(fXrayRange, 32.0f), sr = Value(fStorageRange, 64.0f);
    int drawn = 0;
    for (const blocks::Hit& h : hits) {
        float cx = h.x + 0.5f - s.px, cy = h.y + 0.5f - s.py, cz = h.z + 0.5f - s.pz;
        float d2 = cx * cx + cy * cy + cz * cz;
        bool ore = h.kind < blocks::kOres;
        if (ore) {
            if (!ores || d2 > xr * xr || h.kind >= (int)orePick.size() || !orePick[h.kind] || !orePick[h.kind]->on) continue;
        } else {
            int k = h.kind == blocks::kTrapped ? 0 : h.kind - blocks::kStore;
            if (!store || d2 > sr * sr || k < 0 || k >= (int)storePick.size() || !storePick[k] || !storePick[k]->on) continue;
        }
        if (++drawn > 3000) break;
        float lo[3] = {(float)h.x, (float)h.y, (float)h.z}, hi[3] = {h.x + 1.0f, h.y + 1.0f, h.z + 1.0f};
        if (!ore) {
            lo[0] += 0.0625f;
            lo[2] += 0.0625f;
            hi[0] -= 0.0625f;
            hi[2] -= 0.0625f;
        }
        Cube(dl, v, lo, hi, BlockColor(h.kind, ore ? 220 : 240), ore ? 1.4f : 1.8f);
    }
    if (store && storePick.size() > 7 && storePick[7] && storePick[7]->on)
        for (const Ent& c : s.carts) {
            float dx = c.x - s.px, dy = c.y - s.py, dz = c.z - s.pz;
            if (dx * dx + dy * dy + dz * dz > sr * sr) continue;
            float lo[3] = {c.x - 0.49f, c.y, c.z - 0.49f}, hi[3] = {c.x + 0.49f, c.y + 0.7f, c.z + 0.49f};
            if (c.box) {
                lo[0] = c.b[0], lo[1] = c.b[1], lo[2] = c.b[2];
                hi[0] = c.b[3], hi[1] = c.b[4], hi[2] = c.b[5];
            }
            Cube(dl, v, lo, hi, BlockColor(blocks::kStore + 7, 240), 1.8f);
        }
}

void DrawWorld(core::Model& m) {
    bool esp = On(fEsp), tracers = On(fTracers), tags = On(fNametags), chunks = On(fChunks), ores = On(fXray), store = On(fStorage);
    if (!esp && !tracers && !tags && !chunks && !ores && !store) return;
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
        if (store) s.carts = snap.carts;
    }
    ImGuiIO& io = ImGui::GetIO();
    View v;
    std::memcpy(v.m, s.vp, sizeof(v.m));
    v.w = io.DisplaySize.x;
    v.h = io.DisplaySize.y;
    ImDrawList* dl = ImGui::GetBackgroundDrawList();
    if (chunks) DrawChunks(dl, v, s);
    if (ores || store) DrawBlocks(dl, v, s, ores, store);
    if (!esp && !tracers && !tags) return;
    float range = Value(fEspRange, 128.0f);
    bool dist = fEspDistance && fEspDistance->on;
    bool bars = esp && fEspHealth && fEspHealth->on && fEspHealth->available;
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
            if (bars && e.hpMax > 0) {
                float t = std::clamp(e.hp / e.hpMax, 0.0f, 1.0f);
                float x = lo.x - 6.0f;
                dl->AddRectFilled(ImVec2(x - 2.0f, lo.y - 1.0f), ImVec2(x + 2.0f, hi.y + 1.0f), IM_COL32(0, 0, 0, 170));
                ImU32 hc = IM_COL32((int)(255 * (1.0f - t)), (int)(80 + 175 * t), 60, 255);
                dl->AddRectFilled(ImVec2(x - 1.0f, hi.y - (hi.y - lo.y) * t), ImVec2(x + 1.0f, hi.y), hc);
            }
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
            if (e.hpMax > 0) {
                std::snprintf(buf, sizeof(buf), "  %.0f/%.0f", std::ceil(e.hp), e.hpMax);
                text += buf;
            }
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
    healthId = AttrId(kHealthAttr);
    speedId = AttrId(kSpeedAttr);
    LOG("values: health %u, speed %u", healthId, speedId);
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
    Hook(tJumpTick, (void*)&hkJumpTick, (void**)&oJumpTick);
    Hook(tInputTick, (void*)&hkInputTick, (void**)&oInputTick);
    Hook(tFeed, (void*)&hkFeed, (void**)&oFeed);
    Hook(tAdvance, (void*)&hkAdvance, (void**)&oAdvance);
    Hook(tEmitter, (void*)&particles::hkCreate, (void**)&particles::oCreate);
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
    fEspHealth = get("esp_health");
    fFly = get("fly");
    fFlySpeed = get("fly_speed");
    fGlide = get("glide");
    fSpeed = get("speed");
    fSpeedAmount = get("speed_amount");
    fWalk = get("walk_speed");
    fSprintSpeed = get("sprint_speed");
    fAirJump = get("airjump");
    fHighJump = get("highjump");
    fJumpHeight = get("jump_height");
    fStep = get("step");
    fStepHeight = get("step_height");
    fJesus = get("jesus");
    fInvMove = get("inventory_move");
    fXray = get("xray");
    fXrayRange = get("xray_range");
    fStorage = get("storage_esp");
    fStorageRange = get("storage_range");
    fNoclip = get("noclip");
    fNoFall = get("nofall");
    fNoFog = get("nofog");
    fTimer = get("timer");
    fTimerSpeed = get("timer_speed");
    fParticles = get("noparticles");
    fFreecam = get("freecam");
    fFreecamSpeed = get("freecam_speed");
    partPick.clear();
    for (const char* id : {"np_explosions", "np_potions", "np_smoke", "np_fire", "np_drips", "np_rain", "np_blocks", "np_hits", "np_magic", "np_mood",
                           "np_nature", "np_other"})
        partPick.push_back(get(id));
    orePick.clear();
    for (const char* id : {"xray_coal", "xray_copper", "xray_iron", "xray_gold", "xray_redstone", "xray_lapis", "xray_diamond", "xray_emerald", "xray_quartz",
                           "xray_nether_gold", "xray_debris", "xray_other"})
        orePick.push_back(get(id));
    storePick.clear();
    for (const char* id : {"storage_chests", "storage_ender", "storage_barrels", "storage_shulkers", "storage_furnaces", "storage_hoppers", "storage_brewing",
                           "storage_minecarts", "storage_spawners"})
        storePick.push_back(get(id));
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
    ready(fEspHealth, prep && healthId, "The game's health value was not found in this version");
    bool tick = targets[tJumpTick].hooked;
    const char* noTick = "The game's movement code changed, so this can't work in this version yet";
    for (core::Feature* f : {fFly, fFlySpeed, fGlide, fAirJump, fHighJump, fJumpHeight, fStep, fStepHeight, fJesus, fNoclip, fNoFall}) ready(f, prep && tick, noTick);
    for (core::Feature* f : {fSpeed, fSpeedAmount, fWalk, fSprintSpeed}) ready(f, prep && tick, noTick);
    ready(fInvMove, prep && targets[tInputTick].hooked, noTick);
    ready(fTimer, prep, changed);
    ready(fTimerSpeed, prep, changed);
    ready(fNoFog, prep, changed);
    ready(fFreecam, prep && targets[tInputTick].hooked, changed);
    ready(fFreecamSpeed, prep && targets[tInputTick].hooked, changed);
    bool np = targets[tEmitter].hooked;
    ready(fParticles, np, changed);
    ready(get("noparticles_pick"), np, changed);
    for (core::Feature* f : partPick) ready(f, np, changed);
    for (core::Feature* f : {fXray, fXrayRange, get("xray_pick"), fStorage, fStorageRange, get("storage_pick")}) ready(f, prep, changed);
    for (core::Feature* f : orePick) ready(f, prep, changed);
    for (core::Feature* f : storePick) ready(f, prep, changed);
    for (const char* id : {"we_tools", "schematics", "goto"}) ready(get(id), true, changed);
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
    healthOn = false;
    flyOn = glideOn = airJumpOn = highJumpOn = jesusOn = invMoveOn = stepOn = false;
    noclipOn = noFallOn = noFogOn = npOn = freecamOn = false;
    xrayOn = storageOn = cartsOn = false;
    speedMul = walkMul = sprintMul = 1.0f;
    zoomNow = 1.0f;
    timerOn = false;
    for (int i = 0; i < 50 && (heldSides.load() || serverTimerWritten.load() != 0) && Now() - prepAt.load() < 500; ++i) Sleep(10);
    for (int i = 0; i < 20 && timerWritten != 0 && Now() - prepAt.load() < 500; ++i) Sleep(10);
    active = false;
    for (int i = 0; i < 300 && inHook.load() > 0; ++i) Sleep(10);
    GiveBackAll(false);
    TimerOff();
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
