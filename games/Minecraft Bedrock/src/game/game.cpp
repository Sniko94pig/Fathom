#include "game/game.h"
#include "core/mcbe_features.h"
#include "game/mem.h"
#include "core/mcbe_mobs.h"
#include "core/mcbe_schematics.h"
#include "core/mcbe_items.h"
#include "game/mcstructure.h"
#include "game/schemrules.h"
#include "imgui.h"
#include "ingame/log.h"
#include "ingame/overlay.h"
#include "MinHook.h"
#include "ui/icons.h"
#include "ui/menu.h"
#include <memory>
#include <climits>
#include <map>
#include <shellapi.h>
#include <shlobj.h>
#include <algorithm>
#include <cctype>
#include <cfloat>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <deque>
#include <filesystem>
#include <intrin.h>
#include <fstream>
#include <mutex>
#include <sstream>
#include <unordered_map>
#include <unordered_set>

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
    tPickRadius,
    tSetMotion,
    tKnockback,
    tReachCap,
    tFetch,
    tMoveRel,
    tAutoStep,
    tLocateOut,
    tCmdOrigin,
    tCmdContext,
    tCmdExec,
    tItemCopy,
    tStartBuild,
    tStopBuild,
    tSelectSlot,
    tDestroySpeed,
    tStackMake,
    tBlockEntity,
    tActorBlocks,
    tArmorSlot,
    tArmorBox,
    tPaipSend,
    tChatMake,
    tChatBox,
    tChatModel,
    tTextRecv,
    tStartGame,
    tClouds,
    tViewDist,
    tViewApply,
    tClassify,
    tOccluder,
    tChunkReset,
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
    {"hitbox", 0x539d140, "488b4a108b4218488b51484c8b41504929d049c1e80341ffc84181e0c7679269"},
    {"motion", 0x1bcacc0, "488b81480200008b4a08894820488b0a48894818c3"},
    {"knockback", 0x3780ab0, "55415741565657534881ece8010000488dac2480000000440f29955001000044"},
    {"reach", 0xe62c74, "e81768d8009084c0750af30f103d9ea3290feb08f30f103df0d94a0f"},
    {"collision", 0x3fce540, "554883ec60488d6c246048c745f8feffffff4c8b5538488b02483b4208740448"},
    {"walk", 0x7720380, "41565657534881ec88000000440f29542470440f294c2460440f294424500f29"},
    {"step", 0x957ac40, "5541574156415541545657534881ec18010000488dac2480000000440f298580"},
    {"command result", 0x2708e40, "5541574156415541545657534883ec58488d6c245048c745"},
    {"command origin", 0x2748e10, "4157415641545657534883ec284489cb4d89c64889d74889"},
    {"command context", 0x2747210, "5541574156415541545657534883ec38488d6c243048c745"},
    {"command run", 0x26e1d20, "5541574156415541545657534881ecd8010000488dac2480"},
    {"item copy", 0x324cf00, "5556574881ec80000000488dac248000000048c745f8feff"},
    {"place block", 0x3a77140, "4883ec28c7414000000000488b01488b4030c644242000ff"},
    {"stop placing", 0x3a782c0, "564883ec204889ce807941017518488b8ec0000000488d56"},
    {"hotbar slot", 0x355a5f0, "554157415641545657534881ec80020000488dac24800000"},
    {"break speed", 0x337f8d0, "564883ec504889ce488d410848894424284889542430488b"},
    {"item by name", 0x324a5a0, "555657534881ec08010000488dac248000000048c7858000"},
    {"block entity", 0x3fc46b0, "41565657534883ec284889d64889cf488b01488b80480100"},
    {"actor blocks", 0x1ba9f80, "56574883ec28488b91f80100008b4208448d4001f0440fb1"},
    {"armor slot", 0x3222af0, "56574883ec38488b0583276a104831e04889442430488b41"},
    {"armor box", 0x33a7c60, "4883ec28488b51088b4110488b4a484c8b42504929c849c1"},
    {"move send", 0x35b2f60, "5541574156415541545657534881ec88010000488dac2480"},
    {"chat make", 0x607e100, "5541574156415541545657534881ec08010000488dac2480"},
    {"chat box", 0x15ea060,
     "5541574156415541545657534881ec28030000488dac248000000048c785a0020000feffffff488995880200004889ce488b41484885c00f"},
    {"chat box owner", 0x15e0bd0, "555657534881ecd8000000488dac248000000048c74550feffffff4889ce488b4210488945c00f10"},
    {"chat receive", 0x79d12f0, "5541574156415541545657534881ec78010000488dac2480"},
    {"start game", 0x3ee5290, "5541574156415541545657534881ec080f0000488dac2480"},
    {"clouds", 0x2a68f70, "4883ec38488b0505c3e5104831e04889442430488b01488b4008488d54242841b88a010000ff"},
    {"view distance", 0x3818160, "564883ec304889ce488b0511d10a104831e0488944242848"},
    {"set view distance", 0x7968190, "56574883ec284889ce488b8160ffffff4881c660ffffff48"},
    {"chunk blocks", 0x7aec340, "5541574156415541545657534881ece8010000488dac2480000000440f29bd50010000440f29b540010000440f29ad30010000440f29a520010000440f299d10010000440f299500010000440f298df0000000440f2985e00000000f29bdd00000000f29b5c000000048c785b8000000feffffff4d89ce4c8985a80000004889d348894d08488b85f0010000488945f0"},
    {"chunk faces", 0x7af18e0, "4157415641554154565755534883ec784c894424284889d74889cb488b057e39"},
    {"chunk redraw", 0x5cc4d90, "41565657534883ec284889ce4883c118e8eb010000488dbea00000004889f9e8"},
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
std::atomic<bool> wantHeld{false};
std::atomic<bool> fightWant{false};
std::atomic<uint64_t> lowHopAt{0};
std::atomic<bool> healthOn{false};
std::atomic<bool> flyOn{false}, glideOn{false}, airJumpOn{false}, highJumpOn{false}, stepOn{false}, jesusOn{false}, invMoveOn{false};
std::atomic<float> flySpeed{1.0f}, speedMul{1.0f}, walkMul{1.0f}, sprintMul{1.0f}, jumpMul{2.0f}, stepHeight{1.0f};
std::atomic<bool> noFallOn{false}, noFogOn{false}, timerOn{false}, npOn{false}, freecamOn{false}, noclipOn{false};
std::atomic<uint32_t> npMask{0};
std::atomic<bool> perfOn{false};
std::atomic<float> perfChunks{10.0f};
std::atomic<int> viewLimit{0};
std::atomic<bool> pubJump{false}, pubSneak{false};
std::atomic<uint32_t> airJumps{0};
std::atomic<uint64_t> pauseUntil{0};
std::atomic<float> timerSpeed{1.0f}, freecamSpeed{1.0f};
std::atomic<bool> ownWorld{false};
std::atomic<uintptr_t> clientReg{0};
std::atomic<uint32_t> clientEnt{0};
std::atomic<uint64_t> clientUid{0};
std::atomic<uintptr_t> clientCi{0};
std::atomic<int> heldSides{0};
std::atomic<bool> xrayOn{false}, storageOn{false}, cartsOn{false};
std::atomic<float> xrayRange{32.0f}, storageRange{64.0f};
int keyFwd = 'W', keyBack = 'S', keyLeft = 'A', keyRight = 'D', keyJump = VK_SPACE, keySneak = VK_SHIFT, keySprint = VK_CONTROL;
std::atomic<int> keyUse{VK_RBUTTON}, keyAttack{VK_LBUTTON}, btnUse{2}, btnAttack{1};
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
    uint32_t id = 0;
    bool hurt = false;
    char color = 0;
    std::string name;
    std::string held;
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
BoolFn oClouds = nullptr;
using IntFn = int(__fastcall*)(void*);
IntFn oViewDist = nullptr;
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

std::string NameTagRaw(uintptr_t actor) {
    if (!targets[tNameTag].ok || !actor) return {};
    if (!Val<uintptr_t>(actor + 0x150)) return {};
    const void* s = CallNameTag(actor);
    if (!s) return {};
    return mem::Str((uintptr_t)s, 256);
}

char TeamColor(const std::string& n) {
    size_t p = n.find("\xc2\xa7");
    return p != std::string::npos && p + 2 < n.size() ? n[p + 2] : 0;
}

constexpr uintptr_t kPlayerCarried = 0x33905e0;
constexpr uintptr_t kInventoryGet = 0x3c34410;

std::string ItemFullName(uintptr_t item) {
    uintptr_t hs = item + 0x128;
    uint8_t idx = Val<uint8_t>(hs + 0x28, 0xff);
    uintptr_t p = 0;
    size_t n = 0;
    if (idx == 0) {
        n = Val<size_t>(hs + 0x18);
        p = Val<size_t>(hs + 0x20) >= 16 ? Val<uintptr_t>(hs + 8) : hs + 8;
    } else if (idx == 1) {
        p = Val<uintptr_t>(hs + 8);
        n = Val<size_t>(hs + 0x10);
    }
    if (!p || n == 0 || n > 128) return {};
    char buf[129];
    if (!mem::Read(p, buf, n)) return {};
    uint64_t h = 0xcbf29ce484222325ull;
    for (size_t i = 0; i < n; ++i) h = (h ^ (uint8_t)buf[i]) * 0x100000001b3ull;
    if (h != Val<uint64_t>(hs)) return {};
    return std::string(buf, n);
}

std::string HeldOf(uintptr_t actor) {
    uintptr_t vt = Val<uintptr_t>(actor);
    if (!vt || Val<uintptr_t>(vt + 77 * 8) != base + kPlayerCarried) return {};
    uintptr_t inv = Val<uintptr_t>(actor + 0x5f8);
    if (!inv || Val<uint8_t>(inv + 0xb0, 1)) return {};
    int32_t slot = Val<int32_t>(inv + 0x10, -1);
    uintptr_t cont = Val<uintptr_t>(inv + 0xb8);
    if (slot < 0 || slot > 8 || !cont) return {};
    uintptr_t cvt = Val<uintptr_t>(cont);
    if (!cvt || Val<uintptr_t>(cvt + 7 * 8) != base + kInventoryGet) return {};
    uintptr_t b = Val<uintptr_t>(cont + 0x198), e = Val<uintptr_t>(cont + 0x1a0);
    if (!b || e <= b || (uint64_t)slot >= (e - b) / 0x98) return {};
    uintptr_t st = b + (uintptr_t)slot * 0x98;
    if (!Val<uint8_t>(st + 0x22)) return {};
    uintptr_t w = Val<uintptr_t>(st + 8), item = w ? Val<uintptr_t>(w) : 0;
    if (!item) return {};
    std::string n = ItemFullName(item);
    return n == "minecraft:air" ? std::string() : n;
}

std::string NameTag(uintptr_t actor) {
    std::string out = NameTagRaw(actor);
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
    float alpha = 1.0f;
    if (uintptr_t ci = clientCi.load()) {
        float a = 1.0f;
        if (Get(ci + 0xf08, a) && std::isfinite(a)) alpha = std::clamp(a, 0.0f, 1.0f);
    }
    if (sv && work.hasPos && (wantEnts.load() || carts || fightWant.load())) {
        uintptr_t adiSt = ecs::Storage(reg, kIdentifier);
        uintptr_t boxSt = ecs::Storage(reg, kAabb);
        uintptr_t ownSt = ecs::Storage(reg, kOwner);
        uintptr_t attrSt = healthOn.load() ? ecs::Storage(reg, kAttributes) : 0;
        uintptr_t hurtSt = ecs::Storage(reg, kHurtTime);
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
                    float pp[6];
                    if (!pe || !mem::Read(pe, pp, sizeof(pp)) || !Finite(pp, 6)) continue;
                    float lag[3] = {(pp[3] - pp[0]) * (1.0f - alpha), (pp[4] - pp[1]) * (1.0f - alpha), (pp[5] - pp[2]) * (1.0f - alpha)};
                    if (std::fabs(lag[0]) > 8 || std::fabs(lag[1]) > 8 || std::fabs(lag[2]) > 8) lag[0] = lag[1] = lag[2] = 0;
                    float pos[3] = {pp[0] + lag[0], pp[1] + lag[1], pp[2] + lag[2]};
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
                        if (c.box)
                            for (int a = 0; a < 6; ++a) c.b[a] += lag[a % 3];
                        work.carts.push_back(c);
                        continue;
                    }
                    if (!wantEnts.load() && !fightWant.load()) continue;
                    int pick = PickFor(full);
                    if (pick < 0) continue;
                    Ent ent;
                    ent.x = pos[0];
                    ent.y = pos[1];
                    ent.z = pos[2];
                    ent.pick = pick;
                    ent.id = e;
                    if (uintptr_t ht = ecs::Of(hurtSt, e, 4)) {
                        int32_t hv = 0;
                        ent.hurt = Get(ht, hv) && hv > 0;
                    }
                    if (uintptr_t bx = ecs::Of(boxSt, e, 32)) {
                        if (mem::Read(bx, ent.b, sizeof(ent.b)) && Finite(ent.b, 6) && ent.b[3] >= ent.b[0] && ent.b[4] >= ent.b[1] &&
                            ent.b[5] >= ent.b[2] && ent.b[3] - ent.b[0] < 40 && ent.b[4] - ent.b[1] < 40) {
                            ent.box = true;
                            for (int a = 0; a < 6; ++a) ent.b[a] += lag[a % 3];
                        }
                    }
                    if (attrSt) Health(attrSt, e, ent.hp, ent.hpMax);
                    if (uintptr_t own = ecs::Of(ownSt, e, 8)) {
                        uintptr_t a = Val<uintptr_t>(own);
                        if (a) {
                            std::string raw = NameTagRaw(a);
                            ent.color = TeamColor(raw);
                            ent.name = NameTag(a);
                            if (wantHeld.load() && mobs::kPicks[pick].group == mobs::Players) ent.held = HeldOf(a);
                        }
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
std::atomic<uint32_t> sideRegId[2] = {0, 0}, sideEnt[2] = {kNoEnt, kNoEnt};
std::atomic<uintptr_t> sideReg[2] = {0, 0}, sideSv[2] = {0, 0};
std::atomic<float> sideK[2] = {1.0f, 1.0f};
std::atomic<bool> sideLive[2] = {false, false};
std::atomic<bool> phaseOn{false};
int corrected = 0, ticks = 0;
bool inputLogged = false, inputMatchLogged = false;
constexpr uint32_t kCorrected = Fnv("MovementWasCorrectedComponent");
static_assert(kCorrected == 0x8a0c2797u);
constexpr uintptr_t kCollisionCtxVtable = 0x105c64a0;
constexpr uintptr_t kShapeAlloc = 0x138e3bf8;
constexpr uintptr_t kShapeFree = 0x100bae10;
constexpr size_t kShapeSize = 0x30;
constexpr size_t kShapeBox = 8;

void ResetSide(int si, uintptr_t reg) {
    sides[si] = Side();
    sides[si].reg = reg;
    sides[si].seenAirJumps = airJumps.load();
    heldSides.fetch_and(~(1 << si));
}

bool AnyMove() {
    return flyOn.load() || noclipOn.load() || glideOn.load() || airJumpOn.load() || highJumpOn.load() || stepOn.load() || jesusOn.load() ||
           noFallOn.load() || freecamOn.load() || phaseOn.load() || std::fabs(speedMul.load() * walkMul.load() - 1.0f) > 0.001f ||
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
    sideReg[si] = reg;
    sideRegId[si] = Val<uint32_t>(reg + 0x130, 0);
    sideEnt[si] = e;
    sideSv[si] = sv;
    sideK[si] = std::clamp(k, 0.1f, 10.0f);
    sideLive[si] = !off;
    if (si == 0) {
        ++ticks;
        if (Has(reg, kCorrected, e)) ++corrected;
        if (ticks >= 400) {
            if (corrected) LOG("movement: the server moved you back on %d of %d ticks", corrected, ticks);
            ticks = corrected = 0;
        }
    }
    if (sd.speedHeld) {
        bool no = false;
        HoldFloat(ecs::Of(ecs::Storage(reg, kMoveSpeed), e, 4), no, 1.0f, 0.0f, sd.speedHeld, sd.speedNatural, sd.speedWritten);
    }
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
        if (jesusOn.load() && !targets[tFetch].hooked && (water || lava) && !sneak && nv[1] < 0.1f) {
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
        bool lowHop = ownWorld.load() && Now() - lowHopAt.load() < 500 && sd.wasGround && !ground && nv[1] > 0.2f && nv[1] < 0.75f && sd.lastVy <= 0.01f;
        if (lowHop) {
            nv[1] = 0.2f;
            changed = true;
        } else if (highJumpOn.load() && sd.wasGround && !ground && nv[1] > 0.2f && nv[1] < 0.75f && sd.lastVy <= 0.01f) {
            float v0 = nv[1] / 0.98f + 0.08f;
            float scaled = v0 * std::sqrt(std::max(1.0f, jumpMul.load()));
            nv[1] = (scaled - 0.08f) * 0.98f;
            changed = true;
        }
    }
    if (freecamOn.load() && !fly && !noclip) {
        nv[0] = nv[2] = 0;
        if (nv[1] > 0) nv[1] = 0;
        changed = true;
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
    sideLive[si] = false;
    sideSv[si] = 0;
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

bool screenSeen = false, typingSeen = false;
bool cursorWas = false, screenOk = false;
uint64_t chatKeyAt = 0, typedAt = 0;

bool Down(int vk) { return KeyOk(vk) && (GetAsyncKeyState(vk) & 0x8000) != 0; }

void InputTick(uintptr_t reg) {
    if (!inputLogged) {
        inputLogged = true;
        LOG("input tick: seen");
    }
    if (reg != clientReg.load()) return;
    if (!inputMatchLogged) {
        inputMatchLogged = true;
        LOG("input tick: your player matched");
    }
    uint32_t e = clientEnt.load();
    uintptr_t mip = ecs::Of(ecs::Storage(reg, kMoveInput), e, 0x64);
    if (!mip) return;
    if (freecamOn.load()) {
        uint8_t mi[0x64];
        if (!mem::Read(mip, mi, sizeof(mi))) return;
        uint32_t bits;
        std::memcpy(&bits, mi, 4);
        bits &= 0xffe0001eu;
        std::memcpy(mi, &bits, 4);
        std::memset(mi + 0x04, 0, 8);
        std::memset(mi + 0x0c, 0, 3);
        std::memset(mi + 0x24, 0, 16);
        uint16_t st;
        std::memcpy(&st, mi + 0x60, 2);
        st &= ~0x30;
        std::memcpy(mi + 0x60, &st, 2);
        mem::Write(mip, mi, sizeof(mi));
        return;
    }
    if (!invMoveOn.load()) {
        cursorWas = false;
        return;
    }
    uint64_t now = Now();
    for (int vk : {(int)'T', (int)VK_OEM_2, (int)VK_RETURN, (int)VK_ESCAPE, (int)VK_DIVIDE})
        if (Down(vk)) chatKeyAt = now;
    HWND fg = GetForegroundWindow();
    DWORD pid = 0;
    bool mine = fg && GetWindowThreadProcessId(fg, &pid) && pid == GetCurrentProcessId();
    bool cursor = mine && CursorShowing() && !(menuOpen.load() && menuFocused.load());
    if (cursor && !cursorWas) {
        screenOk = now - chatKeyAt > 400;
        typedAt = 0;
    }
    cursorWas = cursor;
    if (!cursor || !screenOk) return;
    auto moveKey = [](int vk) { return vk == keyFwd || vk == keyBack || vk == keyLeft || vk == keyRight || vk == keyJump || vk == keySneak; };
    for (int vk = 'A'; vk <= 'Z'; ++vk)
        if (!moveKey(vk) && vk != 'E' && vk != 'Q' && Down(vk)) typedAt = now;
    if (Down(VK_BACK) || Down(VK_DELETE)) typedAt = now;
    if (typedAt && now - typedAt < 1500) {
        if (!typingSeen) {
            typingSeen = true;
            LOG("inventory move: paused while you type");
        }
        return;
    }
    if (!screenSeen) {
        screenSeen = true;
        LOG("inventory move: walking with a screen open");
    }
    float f = (Down(keyFwd) ? 1.0f : 0.0f) - (Down(keyBack) ? 1.0f : 0.0f);
    float sd = (Down(keyLeft) ? 1.0f : 0.0f) - (Down(keyRight) ? 1.0f : 0.0f);
    float l = std::sqrt(f * f + sd * sd);
    if (l > 1.0f) {
        f /= l;
        sd /= l;
    }
    if (Down(keySneak)) {
        f *= 0.3f;
        sd *= 0.3f;
    }
    float v[2] = {sd, f};
    mem::Write(mip + 0x24, v, sizeof(v));
    if (Down(keyJump)) {
        uint32_t bits = 0;
        if (Get(mip, bits)) {
            bits |= 0x20;
            mem::Write(mip, &bits, sizeof(bits));
        }
    }
}

using SysTickFn = void(__fastcall*)(void*, void*);
SysTickFn oJumpTick = nullptr, oInputTick = nullptr;

std::atomic<uintptr_t> serverReg{0};

void __fastcall hkJumpTick(void* sys, void* ctx) {
    HookGuard g;
    if (active.load() && ctx) {
        uintptr_t owner = Val<uintptr_t>((uintptr_t)ctx);
        if (owner && owner + 0x30 != clientReg.load()) serverReg = owner + 0x30;
    }
    if (active.load() && ctx && AnyMove()) {
        uintptr_t owner = Val<uintptr_t>((uintptr_t)ctx);
        if (owner) TickMove(owner + 0x30);
    } else {
        sideLive[0] = sideLive[1] = false;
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

int SideOf(uintptr_t ctx) {
    if (!ctx || Val<uintptr_t>(ctx) != base + kCollisionCtxVtable) return -1;
    uint32_t e = Val<uint32_t>(ctx + 8, kNoEnt), rid = Val<uint32_t>(ctx + 0xc, 0);
    for (int i = 0; i < 2; ++i)
        if (sideLive[i].load() && sideEnt[i].load() == e && sideRegId[i].load() == rid && (i == 0 || ownWorld.load())) return i;
    return -1;
}

using FetchFn = void(__fastcall*)(void*, uintptr_t*, const float*, bool, void*, void*);
FetchFn oFetch = nullptr;

bool ShapesOk(const uintptr_t* vec) {
    if (!vec[0]) return !vec[1] && !vec[2];
    return vec[1] >= vec[0] && vec[2] >= vec[1] && (vec[1] - vec[0]) % kShapeSize == 0 && (vec[2] - vec[0]) % kShapeSize == 0 &&
           vec[2] - vec[0] <= kShapeSize * 65536;
}

uintptr_t ShapeAlloc(size_t bytes) {
    uintptr_t a = Val<uintptr_t>(base + kShapeAlloc);
    uintptr_t vt = a ? Val<uintptr_t>(a) : 0;
    uintptr_t fn = vt ? Val<uintptr_t>(vt + 8) : 0;
    if (!fn || fn < base || fn >= base + imageSize) return 0;
    if (bytes < 0x1000) return (uintptr_t)((void*(__fastcall*)(uintptr_t, size_t))fn)(a, bytes);
    uintptr_t raw = (uintptr_t)((void*(__fastcall*)(uintptr_t, size_t))fn)(a, bytes + 0x27);
    if (!raw) return 0;
    uintptr_t p = (raw + 0x27) & ~(uintptr_t)0x1f;
    *(uintptr_t*)(p - 8) = raw;
    return p;
}

void ShapeFree(uintptr_t p, size_t bytes) {
    if (!p) return;
    if (bytes >= 0x1000) {
        bytes += 0x27;
        p = *(uintptr_t*)(p - 8);
    }
    ((void(__fastcall*)(void*, size_t))(base + kShapeFree))((void*)p, bytes);
}

bool PushShape(uintptr_t* vec, const float* box) {
    alignas(8) uint8_t e[kShapeSize] = {};
    std::memcpy(e + kShapeBox, box, 24);
    __try {
        if (!ShapesOk(vec)) return false;
        if (vec[1] && vec[1] + kShapeSize <= vec[2]) {
            std::memcpy((void*)vec[1], e, kShapeSize);
            vec[1] += kShapeSize;
            return true;
        }
        size_t n = vec[0] ? (vec[1] - vec[0]) / kShapeSize : 0, cap = vec[0] ? (vec[2] - vec[0]) / kShapeSize : 0;
        size_t want = std::max<size_t>(std::max<size_t>(cap + cap / 2, n + 1), 8);
        uintptr_t p = ShapeAlloc(want * kShapeSize);
        if (!p) return false;
        if (n) std::memcpy((void*)p, (void*)vec[0], n * kShapeSize);
        std::memcpy((void*)(p + n * kShapeSize), e, kShapeSize);
        uintptr_t old = vec[0];
        vec[0] = p;
        vec[1] = p + (n + 1) * kShapeSize;
        vec[2] = p + want * kShapeSize;
        ShapeFree(old, cap * kShapeSize);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

uintptr_t LiquidAt(uintptr_t bs, int x, int y, int z) {
    uintptr_t fn = Val<uintptr_t>(Val<uintptr_t>(bs) + 5 * 8);
    if (!fn || fn < base || fn >= base + imageSize) return 0;
    int pos[3] = {x, y, z};
    __try {
        return ((uintptr_t(__fastcall*)(uintptr_t, const int*))fn)(bs, pos);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
}

std::string BlockName(uintptr_t block);

bool IsLiquid(uintptr_t block) {
    if (!block) return false;
    thread_local std::unordered_map<uintptr_t, bool> cache;
    auto it = cache.find(block);
    if (it != cache.end()) return it->second;
    if (cache.size() > 20000) cache.clear();
    std::string n = BlockName(block);
    bool liq = n == "minecraft:water" || n == "minecraft:flowing_water" || n == "minecraft:lava" || n == "minecraft:flowing_lava";
    cache[block] = liq;
    return liq;
}

void Floor(uintptr_t bs, uintptr_t* out, const float* box, int si) {
    uintptr_t reg = sideReg[si].load();
    uint32_t e = sideEnt[si].load();
    float me[6];
    uintptr_t bx = ecs::Of(ecs::Storage(reg, kAabb), e, 32);
    if (!bx || !mem::Read(bx, me, sizeof(me)) || !Finite(me, 6)) return;
    if (!Finite(box, 6)) return;
    int x0 = (int)std::floor(box[0]), x1 = (int)std::floor(box[3]), y0 = (int)std::floor(box[1]), y1 = (int)std::floor(box[4]);
    int z0 = (int)std::floor(box[2]), z1 = (int)std::floor(box[5]);
    if (x1 - x0 > 4 || y1 - y0 > 4 || z1 - z0 > 4) return;
    int added = 0;
    for (int x = x0; x <= x1; ++x)
        for (int z = z0; z <= z1; ++z)
            for (int y = y0; y <= y1; ++y) {
                if (me[1] < (float)(y + 1) - 0.01f) continue;
                if (!IsLiquid(LiquidAt(bs, x, y, z)) || IsLiquid(LiquidAt(bs, x, y + 1, z))) continue;
                float c[6] = {(float)x, (float)y, (float)z, (float)x + 1, (float)y + 1, (float)z + 1};
                if (!PushShape(out, c) || ++added >= 32) return;
            }
}

void KeepLow(uintptr_t* out, int si) {
    float me[6];
    uintptr_t bx = ecs::Of(ecs::Storage(sideReg[si].load(), kAabb), sideEnt[si].load(), 32);
    if (!bx || !mem::Read(bx, me, sizeof(me)) || !Finite(me, 6)) return;
    __try {
        if (!ShapesOk(out) || !out[0]) return;
        uintptr_t w = out[0];
        for (uintptr_t r = out[0]; r + kShapeSize <= out[1]; r += kShapeSize) {
            const float* c = (const float*)(r + kShapeBox);
            if (c[4] > me[1] + 0.6f) continue;
            if (w != r) std::memmove((void*)w, (void*)r, kShapeSize);
            w += kShapeSize;
        }
        out[1] = w;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }
}

void __fastcall hkFetch(void* bs, uintptr_t* out, const float* box, bool loaded, void* ctx, void* scratch) {
    HookGuard g;
    int si = -1;
    if (active.load() && (noclipOn.load() || jesusOn.load() || phaseOn.load()) && Now() >= pauseUntil.load()) si = SideOf((uintptr_t)ctx);
    if (si >= 0 && noclipOn.load() && out) {
        out[1] = out[0];
        return;
    }
    oFetch(bs, out, box, loaded, ctx, scratch);
    if (si < 0 || !out) return;
    if (phaseOn.load()) KeepLow(out, si);
    if (jesusOn.load() && !flyOn.load() && !pubSneak.load() && box) Floor((uintptr_t)bs, out, box, si);
}

using MoveRelFn = uint64_t(__fastcall*)(void*, void*, void*, uintptr_t, uintptr_t, void*, uint64_t, uint64_t);
MoveRelFn oMoveRel = nullptr;

uint64_t __fastcall hkMoveRel(void* q, void* box, void* rot, uintptr_t mt, uintptr_t sv, void* bs, uint64_t a7, uint64_t a8) {
    HookGuard g;
    float k = 1.0f;
    if (active.load() && mt && sv)
        for (int i = 0; i < 2; ++i)
            if (sideLive[i].load() && sideSv[i].load() == sv && (i == 0 || ownWorld.load())) k = sideK[i].load();
    float before = 0;
    bool scaled = std::fabs(k - 1.0f) > 0.001f && Get(mt + 0xc, before) && std::isfinite(before);
    if (scaled) {
        float v = before * k;
        mem::Write(mt + 0xc, &v, sizeof(v));
    }
    uint64_t r = oMoveRel(q, box, rot, mt, sv, bs, a7, a8);
    if (scaled) mem::Write(mt + 0xc, &before, sizeof(before));
    return r;
}

using StepFn = uint64_t(__fastcall*)(void*, const float*, uintptr_t, void*, uint64_t, uint64_t);
StepFn oAutoStep = nullptr;

uint64_t __fastcall hkAutoStep(void* e, const float* maxStep, uintptr_t mr, void* box, uint64_t a5, uint64_t a6) {
    HookGuard g;
    float top = 0, step = 0;
    bool raised = active.load() && stepOn.load() && maxStep && mr && Get((uintptr_t)maxStep, step) && step > 1.1f && step < 12.0f &&
                  Get(mr + 0x10, top) && std::isfinite(top);
    if (raised) {
        float t = top + step;
        mem::Write(mr + 0x10, &t, sizeof(t));
    }
    uint64_t r = oAutoStep(e, maxStep, mr, box, a5, a6);
    if (raised) mem::Write(mr + 0x10, &top, sizeof(top));
    return r;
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
    int budget = perfOn.load() ? 8 : 32;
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

std::string BlockName(uintptr_t block) { return blocks::Name(block); }

uintptr_t timerCi = 0;
float timerWritten = 0;
std::atomic<float> serverTimerWritten{0};

void ClientTimer(void* screen, void* lr) {
    uintptr_t ci = Val<uintptr_t>((uintptr_t)screen + 0x198);
    if (!ci || Val<uintptr_t>(ci) != base + kClientInstanceVtable || Val<uintptr_t>(ci + 0x1f0) != (uintptr_t)lr) {
        clientCi = 0;
        return;
    }
    clientCi = ci;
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

uintptr_t camReg = 0;
float lastCam[3] = {};
bool lastOk = false;
bool on = false;
float pos[3] = {};
uint64_t lastTick = 0;
bool missLogged = false;

std::vector<uint32_t> ents;

void Find(uintptr_t reg, std::vector<uintptr_t>& out) {
    out.clear();
    uintptr_t st = ecs::Storage(reg, kCamera);
    if (!st) return;
    if (reg != camReg) {
        camReg = reg;
        ents.clear();
    }
    for (uint32_t e : ents)
        if (uintptr_t cc = ecs::Of(st, e, 0x128)) out.push_back(cc);
    if (!out.empty() || !lastOk) return;
    ents.clear();
    uintptr_t pk0 = 0, pk1 = 0;
    if (!Get(st + 0x20, pk0) || !Get(st + 0x28, pk1) || pk1 <= pk0) return;
    size_t n = std::min<size_t>((pk1 - pk0) / 4, 256);
    for (size_t i = 0; i < n; ++i) {
        uint32_t e = 0;
        if (!Get(pk0 + i * 4, e) || (e & 0xfffc0000u) == 0xfffc0000u) continue;
        uintptr_t cc = ecs::Elem(st, (int64_t)i, 0x128);
        float p[3];
        if (!cc || !mem::Read(cc + 0x48, p, sizeof(p))) continue;
        if (std::fabs(p[0] - lastCam[0]) < 0.001f && std::fabs(p[1] - lastCam[1]) < 0.001f && std::fabs(p[2] - lastCam[2]) < 0.001f) {
            ents.push_back(e);
            out.push_back(cc);
        }
    }
    if (!out.empty()) LOG("freecam: %zu of %zu cameras are at your view", out.size(), n);
    else if (!missLogged) {
        missLogged = true;
        LOG("freecam: camera not found among %zu", n);
    }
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

bool Hook(T t, void* fn, void** orig);

namespace seethru {

constexpr int kSlots = 8192;
constexpr uint32_t kTlsIndex = 0x13910ee8;
std::atomic<uintptr_t> keys[kSlots];
std::atomic<int16_t> kinds[kSlots];
std::atomic<bool> want{false}, on{false}, rebuild{false}, hooked{false}, tried{false}, seen{false};
std::atomic<uint32_t> wantMask{0}, mask{0};
std::atomic<uintptr_t> air{0};

int KindOf(uintptr_t block) {
    std::string n = blocks::Name(block);
    if (n.empty() || n == "minecraft:air" || n == "minecraft:lava" || n == "minecraft:flowing_lava") return -2;
    return blocks::Classify(n);
}

int Kind(uintptr_t block, uintptr_t legacy) {
    uint64_t h = ((uint64_t)legacy * 0x9E3779B97F4A7C15ull) >> 51;
    for (int i = 0; i < 64; ++i) {
        size_t s = (size_t)(h + i) & (kSlots - 1);
        uintptr_t k = keys[s].load(std::memory_order_acquire);
        if (k == legacy) {
            int16_t v = kinds[s].load(std::memory_order_acquire);
            return v ? v - 1000 : KindOf(block);
        }
        if (k) continue;
        int v = KindOf(block);
        uintptr_t expect = 0;
        if (keys[s].compare_exchange_strong(expect, legacy, std::memory_order_acq_rel)) {
            kinds[s].store((int16_t)(v + 1000), std::memory_order_release);
            return v;
        }
        if (expect == legacy) return v;
    }
    return KindOf(block);
}

bool Hide(uintptr_t block) {
    uintptr_t legacy = Val<uintptr_t>(block + 0x68);
    if (!legacy) return false;
    int k = Kind(block, legacy);
    if (k == -1) return true;
    if (k >= 0 && k < blocks::kOres) return !((mask.load(std::memory_order_relaxed) >> k) & 1);
    return false;
}

void HideSlot(uint16_t idx) {
    if (idx >= 8000) return;
    __try {
        uint32_t ti = *(uint32_t*)(base + kTlsIndex);
        char** arr = (char**)__readgsqword(0x58);
        char* t = arr ? arr[ti] : nullptr;
        if (!t) return;
        if (uint16_t* br = *(uint16_t**)(t + 0x2ca0)) br[idx] = 0x0f0f;
        uintptr_t a = air.load(std::memory_order_relaxed);
        uintptr_t* bp = *(uintptr_t**)(t + 0x2cc0);
        if (bp && a) bp[idx] = a;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }
}

void Seen() {
    if (!seen.exchange(true)) LOG("xray: see-through is hiding blocks");
}

using ClassifyFn = void*(__fastcall*)(void*, void*, uint8_t*, void*, void*, uint64_t, uint64_t, void*, void*, void*, uint64_t);
ClassifyFn oClassify = nullptr;

void* __fastcall hkClassify(void* out, void* block, uint8_t* pos, void* caches, void* wv, uint64_t a6, uint64_t a7, void* a8, void* a9, void* a10,
                            uint64_t a11) {
    HookGuard g;
    if (on.load(std::memory_order_relaxed) && out && block && pos && Hide((uintptr_t)block)) {
        HideSlot(*(uint16_t*)(pos + 0x10));
        *((uint8_t*)out + 0x20) = 0;
        if (!seen.load(std::memory_order_relaxed)) Seen();
        return out;
    }
    return oClassify(out, block, pos, caches, wv, a6, a7, a8, a9, a10, a11);
}

using OccFn = bool(__fastcall*)(void*, uint8_t*, void*);
OccFn oOcc = nullptr;

bool __fastcall hkOcc(void* block, uint8_t* pos, void* wv) {
    HookGuard g;
    if (on.load(std::memory_order_relaxed) && block && pos && Hide((uintptr_t)block)) {
        HideSlot(*(uint16_t*)(pos + 0x10));
        return false;
    }
    return oOcc(block, pos, wv);
}

using ResetFn = void(__fastcall*)(uintptr_t);

bool CallReset(void* fn, uintptr_t builder) {
    __try {
        ((ResetFn)fn)(builder);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

void Rebuild(uintptr_t lr) {
    uintptr_t lrp = Val<uintptr_t>(lr + kLevelRendererPlayer);
    if (!lrp || Val<uintptr_t>(lrp) != base + kLrpVtable) return;
    rebuild = false;
    if (!targets[tChunkReset].ok || !CallReset(targets[tChunkReset].addr, lr + 0x6e8)) {
        LOG("xray: chunks could not be redrawn");
        return;
    }
    int n = 0;
    std::string types;
    uintptr_t p = Val<uintptr_t>(lr + 0x818), e = Val<uintptr_t>(lr + 0x820);
    for (; p && p < e && n < 16; p += 0x10) {
        uintptr_t cam = Val<uintptr_t>(p);
        uint8_t st = 0;
        if (!cam || !Get(cam + 0x9b8, st) || !st) continue;
        types += " " + std::to_string((int)st);
        uint8_t zero = 0;
        if (mem::Write(cam + 0x9b8, &zero, 1)) ++n;
    }
    LOG("xray: chunks redrawn (%d views:%s)", n, types.c_str());
}

void Tick() {
    bool w = want.load() && air.load() != 0;
    if (w && !hooked.load() && !tried.exchange(true)) {
        bool a = Hook(tClassify, (void*)&hkClassify, (void**)&oClassify);
        bool b = Hook(tOccluder, (void*)&hkOcc, (void**)&oOcc);
        hooked = a && b && targets[tChunkReset].ok;
        LOG("xray: see-through %s", hooked.load() ? "ready" : "not available (game code changed)");
    }
    w = w && hooked.load();
    uint32_t m = wantMask.load();
    if (w != on.load() || (w && m != mask.load())) {
        mask = m;
        on = w;
        rebuild = true;
        LOG("xray: see-through %s", w ? "on" : "off");
    }
}

}

namespace combat {
void Frame(uintptr_t actor);
}
namespace tools {
void Frame(uintptr_t actor);
}

constexpr uintptr_t kViewWatchVtable = 0x105b3e50;

bool ApplyView(uintptr_t ci) {
    __try {
        ((void(__fastcall*)(uintptr_t))targets[tViewApply].addr)(ci + 0xa0);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

void ViewTick() {
    static uint64_t at = 0;
    static int asked = 0;
    int want = perfOn.load() ? std::clamp((int)std::lround(perfChunks.load()), 4, 32) : 0;
    if (want == viewLimit.load()) {
        asked = want;
        return;
    }
    uint64_t now = Now();
    if (want != asked) {
        asked = want;
        at = now;
    }
    if (want && now - at < 400) return;
    if (!targets[tViewDist].hooked || !targets[tViewApply].ok) return;
    uintptr_t ci = clientCi.load();
    if (!ci || Val<uintptr_t>(ci + 0xa0) != base + kViewWatchVtable) return;
    viewLimit = want;
    bool ok = ApplyView(ci);
    LOG("performance: render distance %d chunks (%d)", want, (int)ok);
}

void __fastcall hkPrep(void* screen, void* ctx, void* lr, void* actor) {
    HookGuard g;
    bool on = active.load();
    if (on && actor && hurtOn.load()) ClearHurt((uintptr_t)actor);
    static std::vector<uintptr_t> cams;
    float saved[8][3];
    size_t swapped = 0;
    if (on && actor && lr) {
        uintptr_t reg = Val<uintptr_t>((uintptr_t)actor + 0x10);
        uint32_t pe = Val<uint32_t>((uintptr_t)actor + 0x18);
        clientReg = reg;
        clientEnt = pe;
        uint64_t uid = 0;
        if (uintptr_t up = ecs::Of(ecs::Storage(reg, kUid), pe, 8)) Get(up, uid);
        clientUid = uid;
        ClientTimer(screen, lr);
        ViewTick();
        uint64_t now = Now();
        float dt = freecam::lastTick ? std::clamp((float)(now - freecam::lastTick) / 1000.0f, 0.0f, 0.1f) : 0.0f;
        freecam::lastTick = now;
        if (freecamOn.load()) {
            freecam::Find(reg, cams);
            if (cams.size() > 8) cams.resize(8);
            if (!cams.empty() && mem::Read(cams[0] + 0x48, saved[0], sizeof(saved[0])) && Finite(saved[0], 3)) {
                if (!freecam::on) {
                    std::memcpy(freecam::pos, saved[0], sizeof(saved[0]));
                    freecam::on = true;
                }
                freecam::Steer((uintptr_t)actor, dt);
                if (Finite(freecam::pos, 3))
                    for (; swapped < cams.size(); ++swapped) {
                        if (!mem::Read(cams[swapped] + 0x48, saved[swapped], sizeof(saved[swapped]))) break;
                        if (!mem::Write(cams[swapped] + 0x48, freecam::pos, sizeof(freecam::pos))) break;
                    }
            }
        } else {
            freecam::on = false;
            freecam::ents.clear();
        }
    }
    if (lr && seethru::rebuild.load()) seethru::Rebuild((uintptr_t)lr);
    oPrep(screen, ctx, lr, actor);
    for (size_t i = 0; i < swapped; ++i) mem::Write(cams[i] + 0x48, saved[i], sizeof(saved[i]));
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
    combat::Frame((uintptr_t)actor);
    tools::Frame((uintptr_t)actor);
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

bool __fastcall hkClouds(void* opts) {
    HookGuard g;
    bool v = oClouds(opts);
    return active.load() && perfOn.load() ? false : v;
}

int __fastcall hkViewDist(void* opts) {
    HookGuard g;
    int v = oViewDist(opts);
    int limit = viewLimit.load();
    return limit > 0 && v > limit * 16 ? limit * 16 : v;
}

namespace cmd {
void Tick(uintptr_t level);
}

void __fastcall hkSubTick(void* level) {
    HookGuard g;
    serverAt = Now();
    oSubTick(level);
    if (active.load() && level) cmd::Tick((uintptr_t)level);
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

void WorldLeft();

void* __fastcall hkLeave(void* a, void* b, void* c, void* d, void* e, void* f, void* g, void* h, void* i, void* j, void* k, void* l) {
    HookGuard hg;
    leaveAt = Now();
    WorldLeft();
    GiveBackAll(true);
    TimerOff();
    LOG("leaving the world");
    return oLeave(a, b, c, d, e, f, g, h, i, j, k, l);
}

bool Gameplay();

void MapButton(int v, std::atomic<int>& vk, std::atomic<int>& btn) {
    int b = v < 0 ? v + 100 : 0;
    if (b != 1 && b != 2 && b != 3 && b != 5 && b != 6) b = 0;
    btn = b;
    vk = b ? (b == 3 ? VK_MBUTTON : b) : (v > 0 && v < 256 ? v : 0);
}

bool KeyHeld(int vk) {
    if (vk <= 0 || vk > 255 || !(GetAsyncKeyState(vk) & 0x8000)) return false;
    HWND fg = GetForegroundWindow();
    DWORD pid = 0;
    return fg && GetWindowThreadProcessId(fg, &pid) && pid == GetCurrentProcessId();
}

float rawRestX = 0, rawRestY = 0;
float feedRestX = 0, feedRestY = 0;
bool feedLogged = false;

using FeedFn = void(__fastcall*)(void*, char, char, short, short, short, short, int, bool);
FeedFn oFeed = nullptr;

namespace combat {
bool OnButton(char button, char data);
void Track(char button, char data);
}
namespace tools {
bool OnButton(char button, char data);
void Weapon();
}

void __fastcall hkFeed(void* self, char button, char data, short x, short y, short dx, short dy, int id, bool still) {
    HookGuard g;
    if (active.load()) {
        combat::Track(button, data);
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
        if (button && button == btnAttack.load()) {
            if (data && Gameplay()) tools::Weapon();
            if (combat::OnButton(button, data)) return;
        }
        if (button >= 1 && button <= 6 && button != 4 && tools::OnButton(button, data)) return;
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

LPARAM KeyParam(int vk, bool down);
bool KeyOk(int vk);

namespace combat {

constexpr uint32_t kHeadRot = Fnv("ActorHeadRotationComponent");
static_assert(kHeadRot == 0xbabe7211u);
constexpr uintptr_t kMouseDevice = 0x139ac070;
constexpr uintptr_t kLevelGetter = 0x7967010;

std::atomic<bool> auraOn{false}, triggerOn{false}, aimOn{false}, clickerOn{false}, critOn{false}, skipTeam{true}, hitboxWant{false};
std::atomic<bool> tPlayers{true}, tMonsters{true}, tAnimals{false};
std::atomic<float> auraRange{4.0f}, auraCps{10.0f}, aimStrength{3.0f}, clickerCps{12.0f}, trigCps{12.0f};
std::atomic<bool> critLow{false};
uint64_t lastAim = 0;
uint64_t clickCount = 0;
bool clickLogged = false, clickHeldLogged = false;

int queued = -1;
uint64_t lastClick = 0;
std::atomic<DWORD> feedThread{0};
std::atomic<bool> busy{false};
bool threadLogged = false;
std::vector<Ent> nearby;
std::unordered_set<uint32_t> bigger;
bool realHeld = false;
int critState = 0;
uint64_t critAt = 0;
bool jumpDown = false;
bool critHeldAfter = false;
uintptr_t localActor = 0;
DWORD frameThread = 0;

void Press(bool down) {
    if (down) tools::Weapon();
    int btn = btnAttack.load(), vk = keyAttack.load();
    if (!btn) {
        if (KeyOk(vk)) overlay::CallGame(down ? WM_KEYDOWN : WM_KEYUP, (WPARAM)vk, KeyParam(vk, down));
        return;
    }
    uintptr_t d = base + kMouseDevice;
    short x = Val<short>(d + 4), y = Val<short>(d + 6);
    oFeed((void*)d, (char)btn, down ? 1 : 0, x, y, 0, 0, 0, false);
}

uintptr_t HitOf() {
    uintptr_t ci = clientCi.load();
    if (!ci) return 0;
    uintptr_t vt = Val<uintptr_t>(ci);
    if (!vt || Val<uintptr_t>(vt + 143 * 8) != base + kLevelGetter) return 0;
    uintptr_t lv = ((uintptr_t(__fastcall*)(uintptr_t))(base + kLevelGetter))(ci);
    return lv ? Val<uintptr_t>(lv + 0x1e8) : 0;
}

int LookType() {
    uintptr_t hr = HitOf();
    return hr ? Val<int32_t>(hr + 0x18, 3) : 3;
}

uint32_t Looking() {
    uintptr_t hr = HitOf();
    if (!hr || Val<int32_t>(hr + 0x18, -1) != 1) return kNoEnt;
    return Val<uint32_t>(hr + 0x48, kNoEnt);
}

bool IsTarget(const Ent& e, char mine) {
    if (e.pick < 0) return false;
    switch (mobs::kPicks[e.pick].group) {
    case mobs::Players:
        if (!tPlayers.load()) return false;
        if (skipTeam.load() && mine && e.color == mine) return false;
        return true;
    case mobs::Hostile:
    case mobs::Bosses: return tMonsters.load();
    case mobs::Animals:
    case mobs::Villagers:
    case mobs::Water: return tAnimals.load();
    default: return false;
    }
}

struct Me {
    uintptr_t reg = 0;
    uint32_t id = 0;
    float eye[3] = {};
    bool ground = false;
    float vy = 0;
    bool ok = false;
};

Me Read(uintptr_t actor) {
    Me m;
    m.reg = Val<uintptr_t>(actor + 0x10);
    m.id = Val<uint32_t>(actor + 0x18);
    float b[6];
    uintptr_t bx = ecs::Of(ecs::Storage(m.reg, kAabb), m.id, 32);
    if (!bx || !mem::Read(bx, b, sizeof(b)) || !Finite(b, 6)) return m;
    m.eye[0] = (b[0] + b[3]) * 0.5f;
    m.eye[1] = b[1] + 1.62f;
    m.eye[2] = (b[2] + b[5]) * 0.5f;
    m.ground = Has(m.reg, kOnGround, m.id);
    float v[3];
    uintptr_t sv = ecs::Of(ecs::Storage(m.reg, kStateVector), m.id, 36);
    if (sv && mem::Read(sv + 0x18, v, sizeof(v)) && Finite(v, 3)) m.vy = v[1];
    m.ok = true;
    return m;
}

void Aim(const Me& m, const Ent& e, float out[2]) {
    float cx = e.box ? (e.b[0] + e.b[3]) * 0.5f : e.x, cz = e.box ? (e.b[2] + e.b[5]) * 0.5f : e.z;
    float lo = e.box ? e.b[1] : e.y, hi = e.box ? e.b[4] : e.y + 1.8f;
    float cy = std::clamp(m.eye[1], lo + 0.2f, std::max(lo + 0.2f, hi - 0.2f));
    float dx = cx - m.eye[0], dy = cy - m.eye[1], dz = cz - m.eye[2];
    out[1] = std::atan2(-dx, dz) * 57.29578f;
    out[0] = -std::atan2(dy, std::sqrt(dx * dx + dz * dz)) * 57.29578f;
}

float Dist(const Me& m, const Ent& e) {
    float cx = e.box ? std::clamp(m.eye[0], e.b[0], e.b[3]) : e.x, cy = e.box ? std::clamp(m.eye[1], e.b[1], e.b[4]) : e.y,
          cz = e.box ? std::clamp(m.eye[2], e.b[2], e.b[5]) : e.z;
    float dx = cx - m.eye[0], dy = cy - m.eye[1], dz = cz - m.eye[2];
    return std::sqrt(dx * dx + dy * dy + dz * dz);
}

float Wrap(float a) {
    a = std::fmod(a + 180.0f, 360.0f);
    if (a < 0) a += 360.0f;
    return a - 180.0f;
}

bool Turn(const Me& m, const float want[2], float step, float frac) {
    uintptr_t rp = ecs::Of(ecs::Storage(m.reg, kRotation), m.id, 16);
    float rot[2];
    if (!rp || !mem::Read(rp, rot, sizeof(rot)) || !Finite(rot, 2)) return false;
    float dyaw = Wrap(want[1] - rot[1]), dp = want[0] - rot[0];
    dyaw = std::clamp(dyaw * frac, -step, step);
    dp = std::clamp(dp * frac, -step, step);
    rot[1] += dyaw;
    rot[0] = std::clamp(rot[0] + dp, -89.5f, 89.5f);
    mem::Write(rp, rot, sizeof(rot));
    if (uintptr_t hp = ecs::Of(ecs::Storage(m.reg, kHeadRot), m.id, 8)) {
        float h[2] = {rot[1], rot[1]};
        mem::Write(hp, h, sizeof(h));
    }
    return true;
}

float Off(const Me& m, const Ent& e) {
    uintptr_t rp = ecs::Of(ecs::Storage(m.reg, kRotation), m.id, 16);
    float rot[2], want[2];
    if (!rp || !mem::Read(rp, rot, sizeof(rot))) return 999.0f;
    Aim(m, e, want);
    return std::fabs(Wrap(want[1] - rot[1])) + std::fabs(want[0] - rot[0]);
}

void JumpKey(bool down) {
    if (!KeyOk(keyJump) || down == jumpDown) return;
    jumpDown = down;
    if (!down && (GetAsyncKeyState(keyJump) & 0x8000)) return;
    overlay::CallGame(down ? WM_KEYDOWN : WM_KEYUP, (WPARAM)keyJump, KeyParam(keyJump, down));
}

void CritHop() {
    if (critLow.load()) lowHopAt = Now();
    JumpKey(true);
}

bool LeftHeld() { return realHeld || KeyHeld(keyAttack.load()); }

void Hit(const Me& m, bool held) {
    lastClick = Now();
    if (critOn.load() && m.ground && critState == 0) {
        critState = 1;
        critAt = Now();
        critHeldAfter = held;
        CritHop();
        return;
    }
    if (critState) return;
    Press(true);
    queued = held ? 2 : 0;
}

bool rightDown = false;

bool PlaceHeld() { return btnUse.load() ? rightDown : KeyHeld(keyUse.load()); }

uint32_t fightId = kNoEnt;
uint64_t fightAt = 0;

void Track(char button, char data) {
    feedThread = GetCurrentThreadId();
    if (button == btnAttack.load() && !data) realHeld = false;
    if (button == btnUse.load()) rightDown = data != 0;
}

bool OnButton(char button, char data) {
    if (button != btnAttack.load()) return false;
    if (menuOpen.load() && menuFocused.load()) return false;
    if (data) {
        realHeld = true;
        if (uint32_t e = Looking(); e != kNoEnt) {
            fightId = e;
            fightAt = Now();
        }
        if (!critOn.load() || !Gameplay() || !localActor) return false;
        Me m = Read(localActor);
        if (!m.ok || !m.ground || Looking() == kNoEnt || critState) return false;
        critState = 1;
        critAt = Now();
        critHeldAfter = false;
        CritHop();
        return true;
    }
    realHeld = false;
    return critState != 0;
}

void Reset() {
    if (queued == 0 || queued == 2 || critState) Press(false);
    if (jumpDown) JumpKey(false);
    queued = -1;
    critState = 0;
}

void Frame(uintptr_t actor) {
    localActor = actor;
    frameThread = GetCurrentThreadId();
    uint64_t now = Now();
    if (feedThread.load() != GetCurrentThreadId()) {
        if (feedThread.load() && !threadLogged) {
            threadLogged = true;
            LOG("combat: clicks come from another thread here, so clicking modules wait");
        }
        return;
    }
    nearby.clear();
    if (fightWant.load()) {
        std::lock_guard<std::mutex> l(snapLock);
        for (const Ent& e : snap.ents) {
            float dx = e.x - snap.px, dy = e.y - snap.py, dz = e.z - snap.pz;
            if (dx * dx + dy * dy + dz * dz < 12.0f * 12.0f && nearby.size() < 256) nearby.push_back(e);
        }
    }
    bigger.clear();
    if (hitboxWant.load())
        for (const Ent& e : nearby)
            if (e.pick >= 0 && mobs::kPicks[e.pick].group != mobs::Items && mobs::kPicks[e.pick].group != mobs::Other) bigger.insert(e.id);
    if (queued == 1 && !realHeld) queued = -1;
    if (queued == 0) {
        Press(false);
        queued = -1;
    } else if (queued == 2) {
        queued = -1;
    } else if (queued == 1) {
        Press(true);
        queued = -1;
    }
    bool live = Gameplay();
    Me m = Read(actor);
    bool anyOn = auraOn.load() || triggerOn.load() || aimOn.load() || clickerOn.load() || critOn.load();
    busy = queued != -1 || critState != 0 || jumpDown;
    if (critState && !anyOn) {
        JumpKey(false);
        critState = 0;
        return;
    }
    if (critState) {
        if (jumpDown && now - critAt > 90) JumpKey(false);
        bool falling = m.ok && !m.ground && m.vy < -0.05f;
        if (falling || now - critAt > 700 || !live) {
            JumpKey(false);
            critState = 0;
            if (live) {
                Press(true);
                queued = critHeldAfter || realHeld ? 2 : 0;
            }
        }
        return;
    }
    if (!live || !m.ok) return;
    if (clickerOn.load() && !clickHeldLogged && LeftHeld()) {
        clickHeldLogged = true;
        LOG("autoclicker: button held, looking at %d, game saw the press %d", LookType(), realHeld ? 1 : 0);
    }
    if (clickerOn.load() && LeftHeld() && LookType() != 0 && now - lastClick >= (uint64_t)(1000.0f / std::max(1.0f, clickerCps.load()))) {
        lastClick = now;
        Press(false);
        Press(true);
        queued = 0;
        ++clickCount;
        if (!clickLogged) {
            clickLogged = true;
            LOG("autoclicker: clicking");
        }
        return;
    }
    bool aura = auraOn.load(), trig = triggerOn.load(), aim = aimOn.load();
    float aimDt = lastAim ? std::clamp((float)(now - lastAim) / 1000.0f, 0.0f, 0.1f) : 0.016f;
    lastAim = now;
    if (!aura && !trig && !aim) return;
    char mine = skipTeam.load() ? TeamColor(NameTagRaw(actor)) : 0;
    const Ent* best = nullptr;
    float bestD = 1e9f;
    float range = aura ? auraRange.load() : 11.0f;
    bool fighting = !aura && fightId != kNoEnt && now - fightAt < 12000;
    for (const Ent& e : nearby) {
        bool mineNow = fighting && e.id == fightId && e.pick >= 0;
        if (!mineNow && !IsTarget(e, mine)) continue;
        float d = Dist(m, e);
        if (d > range) continue;
        float off = aura ? 0.0f : Off(m, e);
        if (!aura && off > 90.0f) continue;
        float score = aura ? d + (e.hurt ? 2.0f : 0.0f) : off + d * 3.0f - (mineNow ? 40.0f : 0.0f);
        if (score < bestD) {
            bestD = score;
            best = &e;
        }
    }
    uint32_t looking = Looking();
    if (aura && best) {
        float want[2];
        Aim(m, *best, want);
        Turn(m, want, 45.0f, 1.0f);
        if (looking == best->id && !best->hurt && now - lastClick >= (uint64_t)(1000.0f / std::max(1.0f, auraCps.load()))) Hit(m, realHeld);
        return;
    }
    if (aim && best) {
        float want[2];
        Aim(m, *best, want);
        float st = std::clamp(aimStrength.load(), 1.0f, 10.0f);
        static bool aimLogged = false;
        if (!aimLogged) {
            aimLogged = true;
            LOG("aimassist: turning to a target %.1f blocks away", bestD);
        }
        if (st >= 9.95f) Turn(m, want, 180.0f, 1.0f);
        else Turn(m, want, 2.0f + st * 140.0f * aimDt, 1.0f - std::exp(-aimDt * st * 3.0f));
    }
    if (trig && looking != kNoEnt && now - lastClick >= (uint64_t)(1000.0f / std::max(1.0f, trigCps.load())))
        for (const Ent& e : nearby)
            if (e.id == looking) {
                if (IsTarget(e, mine)) Hit(m, realHeld);
                break;
            }
}

}

namespace reach {

uintptr_t page = 0;
uint8_t saved[2][4] = {};
bool patched = false;
constexpr uintptr_t kAt[2] = {0xe62c7e, 0xe62c88};

uintptr_t NearPage() {
    for (uintptr_t a = (base > 0x40000000 ? base - 0x40000000 : 0x10000) & ~0xffffull; a < base; a += 0x10000)
        if (void* p = VirtualAlloc((void*)a, 0x1000, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE)) return (uintptr_t)p;
    return 0;
}

bool Patch() {
    if (patched) return true;
    float vals[2] = {3.0f, 7.0f};
    int32_t old[2] = {}, disp[2] = {};
    if (!page) page = NearPage();
    if (!page) return false;
    for (int i = 0; i < 2; ++i) {
        uintptr_t ins = base + kAt[i];
        if (!Get(ins + 4, old[i])) return false;
        float orig = 0;
        if (!Get(ins + 8 + (intptr_t)old[i], orig) || orig != vals[i]) return false;
        int64_t d = (int64_t)(page + i * 4) - (int64_t)(ins + 8);
        if (d > INT32_MAX || d < INT32_MIN) return false;
        disp[i] = (int32_t)d;
    }
    std::memcpy((void*)page, vals, sizeof(vals));
    for (int i = 0; i < 2; ++i) {
        uintptr_t ins = base + kAt[i];
        DWORD prot = 0;
        if (!VirtualProtect((void*)(ins + 4), 4, PAGE_EXECUTE_READWRITE, &prot)) {
            if (i == 1) {
                DWORD p0 = 0;
                if (VirtualProtect((void*)(base + kAt[0] + 4), 4, PAGE_EXECUTE_READWRITE, &p0)) {
                    std::memcpy((void*)(base + kAt[0] + 4), &old[0], 4);
                    VirtualProtect((void*)(base + kAt[0] + 4), 4, p0, &p0);
                }
            }
            return false;
        }
        std::memcpy((void*)(ins + 4), &disp[i], 4);
        VirtualProtect((void*)(ins + 4), 4, prot, &prot);
        FlushInstructionCache(GetCurrentProcess(), (void*)ins, 8);
        std::memcpy(saved[i], &old[i], 4);
    }
    patched = true;
    return true;
}

void Set(bool on, float dist) {
    if (!patched) return;
    float vals[2] = {on ? std::clamp(dist, 3.0f, 6.0f) : 3.0f, on ? std::max(7.0f, dist) : 7.0f};
    std::memcpy((void*)page, vals, sizeof(vals));
}

void Unpatch() {
    if (!patched) return;
    for (int i = 0; i < 2; ++i) {
        uintptr_t ins = base + kAt[i];
        DWORD prot = 0;
        if (!VirtualProtect((void*)(ins + 4), 4, PAGE_EXECUTE_READWRITE, &prot)) continue;
        std::memcpy((void*)(ins + 4), saved[i], 4);
        VirtualProtect((void*)(ins + 4), 4, prot, &prot);
        FlushInstructionCache(GetCurrentProcess(), (void*)ins, 8);
    }
    patched = false;
}

}

std::atomic<bool> hitboxOn{false}, velocityOn{false};
std::atomic<float> hitboxSize{1.5f}, velocityLeft{0.0f};

using PickFn = float(__fastcall*)(void*, void*);
PickFn oPickRadius = nullptr;

float __fastcall hkPickRadius(void* self, void* actor) {
    HookGuard g;
    float r = oPickRadius(self, actor);
    if (active.load() && hitboxOn.load() && actor && (uintptr_t)actor != combat::localActor && GetCurrentThreadId() == combat::feedThread.load() &&
        combat::bigger.count(Val<uint32_t>((uintptr_t)actor + 0x18, kNoEnt)))
        r += std::clamp(hitboxSize.load() - 1.0f, 0.0f, 2.0f) * 0.3f;
    return r;
}

using MotionFn = void(__fastcall*)(void*, const float*);
MotionFn oSetMotion = nullptr;

constexpr uintptr_t kMotionPacketReturn = 0x79cbc52;

void __fastcall hkSetMotion(void* self, const float* v) {
    HookGuard g;
    if (active.load() && velocityOn.load() && ownWorld.load() && self && v && (uintptr_t)self == combat::localActor &&
        (uintptr_t)_ReturnAddress() == base + kMotionPacketReturn) {
        float k = std::clamp(velocityLeft.load(), 0.0f, 1.0f);
        float w[3] = {v[0] * k, v[1] * k, v[2] * k};
        oSetMotion(self, w);
        return;
    }
    oSetMotion(self, v);
}

using KnockFn = void(__fastcall*)(void*, void*, float, float, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t);
KnockFn oKnockback = nullptr;

void __fastcall hkKnockback(void* self, void* src, float xd, float zd, uint64_t a5, uint64_t a6, uint64_t a7, uint64_t a8, uint64_t a9) {
    HookGuard g;
    uintptr_t sv = 0;
    float before[3];
    bool scale = false;
    if (active.load() && velocityOn.load() && ownWorld.load() && self) {
        uintptr_t reg = sideReg[1].load();
        uint32_t ent = sideEnt[1].load();
        if (reg && ent != kNoEnt && Val<uintptr_t>((uintptr_t)self + 0x10) == reg && Val<uint32_t>((uintptr_t)self + 0x18, kNoEnt) == ent) {
            sv = ecs::Of(ecs::Storage(reg, kStateVector), ent, 36);
            scale = sv && mem::Read(sv + 0x18, before, sizeof(before)) && Finite(before, 3);
        }
    }
    oKnockback(self, src, xd, zd, a5, a6, a7, a8, a9);
    if (!scale) return;
    float after[3];
    if (!mem::Read(sv + 0x18, after, sizeof(after)) || !Finite(after, 3)) return;
    float k = std::clamp(velocityLeft.load(), 0.0f, 1.0f);
    for (int i = 0; i < 3; ++i) after[i] = before[i] + (after[i] - before[i]) * k;
    mem::Write(sv + 0x18, after, sizeof(after));
}

namespace cmd {

constexpr uintptr_t kAllocGlobal = 0x138e3bf8;
constexpr uintptr_t kDelete = 0x100bae10;
constexpr uintptr_t kItemStackVtable = 0x10277350;
constexpr uintptr_t kServerPlayerVtable = 0x10381900;

struct MsStr {
    union {
        char buf[16];
        const char* ptr;
    };
    uint64_t size;
    uint64_t cap;
};

enum Kind { Plain, Locate, UndoSave, CopySave, Dupe, Spawn, SchemPut, ModeTest };

struct Job {
    std::string text;
    uint64_t at = 0;
    int kind = Plain;
    int tag = 0;
    std::string label;
};

std::mutex lock;
std::deque<Job> jobs;
std::atomic<bool> capturing{false};
int capPos[3] = {};
bool capGot = false;
bool loggedRun = false, loggedFail = false;
std::atomic<bool> undoOk{false}, copyOk{false};

size_t Pending() {
    std::lock_guard<std::mutex> l(lock);
    return jobs.size();
}

void Push(const std::string& text, uint64_t delay = 0, int kind = Plain, int tag = 0, const std::string& label = {}) {
    std::lock_guard<std::mutex> l(lock);
    if (jobs.size() > 40000) return;
    Job j;
    j.text = text;
    j.at = Now() + delay;
    j.kind = kind;
    j.tag = tag;
    j.label = label;
    jobs.push_back(std::move(j));
}

void Clear() {
    std::lock_guard<std::mutex> l(lock);
    jobs.clear();
}

bool Ready() {
    for (T t : {tCmdOrigin, tCmdContext, tCmdExec})
        if (!targets[t].ok) return false;
    return true;
}

int RunRaw(uintptr_t level, const char* text, size_t len, bool suppress) {
    __try {
        uintptr_t holder = Val<uintptr_t>(level + 0x7a0);
        uintptr_t cmds = holder ? Val<uintptr_t>(holder) : 0;
        uintptr_t alloc = Val<uintptr_t>(base + kAllocGlobal);
        uintptr_t avt = alloc ? Val<uintptr_t>(alloc) : 0;
        uintptr_t af = avt ? Val<uintptr_t>(avt + 8) : 0;
        if (!cmds || !af) return -2;
        void* origin = ((void*(__fastcall*)(uintptr_t, size_t))af)(alloc, 0x48);
        if (!origin) return -3;
        MsStr empty{};
        empty.size = 0;
        empty.cap = 15;
        ((void*(__fastcall*)(void*, const MsStr*, uintptr_t, int, int))(base + 0x2748e10))(origin, &empty, level, 4, 0);
        void* owned = origin;
        MsStr c{};
        if (len < 16) {
            std::memcpy(c.buf, text, len);
            c.buf[len] = 0;
            c.cap = 15;
        } else {
            c.ptr = text;
            c.cap = len;
        }
        c.size = len;
        alignas(16) uint8_t ctx[0x40] = {};
        ((void*(__fastcall*)(void*, const MsStr*, void**, int))(base + 0x2747210))(ctx, &c, &owned, 0x39);
        uint32_t r = 0;
        ((void*(__fastcall*)(uintptr_t, uint32_t*, void*, bool))(base + 0x26e1d20))(cmds, &r, ctx, suppress);
        void* o = *(void**)(ctx + 0x20);
        if (o) ((void*(__fastcall*)(void*, int))Val<uintptr_t>(Val<uintptr_t>((uintptr_t)o)))(o, 1);
        uint64_t cap = *(uint64_t*)(ctx + 0x18);
        if (cap >= 16) {
            uintptr_t p = *(uintptr_t*)ctx;
            size_t n = (size_t)cap + 1;
            if (n >= 0x1000) {
                n += 0x27;
                p = *(uintptr_t*)(p - 8);
            }
            ((void(__fastcall*)(void*, size_t))(base + kDelete))((void*)p, n);
        }
        return (r & 0xff) ? 1 : 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return -1;
    }
}

int Run(uintptr_t level, const std::string& text, bool suppress) {
    int r = RunRaw(level, text.c_str(), text.size(), suppress);
    if (!loggedRun) {
        loggedRun = true;
        LOG("commands: first command ran (%d)", r);
    }
    if (r < 0 && !loggedFail) {
        loggedFail = true;
        LOG("commands: a command could not run (%d): %s", r, text.c_str());
    }
    return r;
}

using SetPosFn = void(__fastcall*)(void*, const char*, const int*);
SetPosFn oSetPos = nullptr;

void __fastcall hkSetPos(void* out, const char* key, const int* pos) {
    HookGuard g;
    if (capturing.load() && key && pos && std::strcmp(key, "destination") == 0) {
        int v[3];
        if (mem::Read((uintptr_t)pos, v, sizeof(v))) {
            std::memcpy(capPos, v, sizeof(v));
            capGot = true;
        }
    }
    oSetPos(out, key, pos);
}

int DupeRaw(uintptr_t player) {
    __try {
        uintptr_t vt = Val<uintptr_t>(player);
        uintptr_t held = ((uintptr_t(__fastcall*)(uintptr_t))Val<uintptr_t>(vt + 77 * 8))(player);
        if (!held || Val<uint8_t>(held + 0x22) == 0 || !Val<uintptr_t>(held + 8)) return 0;
        alignas(16) uint8_t st[0xa0] = {};
        ((void*(__fastcall*)(void*, uintptr_t))(base + 0x324cf00))(st, held);
        *(uintptr_t*)st = base + kItemStackVtable;
        *(int32_t*)(st + 0x80) = 0;
        st[0x90] = 0;
        bool added = ((bool(__fastcall*)(uintptr_t, void*))Val<uintptr_t>(vt + 114 * 8))(player, st);
        if (!added) ((void*(__fastcall*)(uintptr_t, void*, bool))Val<uintptr_t>(vt + 115 * 8))(player, st, false);
        ((void(__fastcall*)(uintptr_t, bool))Val<uintptr_t>(vt + 165 * 8))(player, false);
        ((void*(__fastcall*)(void*, int))Val<uintptr_t>(*(uintptr_t*)st))(st, 0);
        return 1;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return -1;
    }
}

uintptr_t ServerPlayerActor() {
    uintptr_t reg = serverReg.load();
    if (!reg) return 0;
    std::lock_guard<std::mutex> l(sideLock[1]);
    uint32_t e = FindServerPlayer(reg);
    if (e == kNoEnt) return 0;
    uintptr_t own = ecs::Of(ecs::Storage(reg, kOwner), e, 8);
    uintptr_t a = own ? Val<uintptr_t>(own) : 0;
    return a && Val<uintptr_t>(a) == base + kServerPlayerVtable ? a : 0;
}

constexpr uintptr_t kEmptyStack = 0x139e6600;
constexpr uintptr_t kChestManagerVtable = 0x105d03b0;
constexpr uintptr_t kOwnChanged = 0x6527160;
constexpr uintptr_t kSetArmor = 0x2070040, kAddItem = 0x337f8a0, kDropItem = 0x338fe40, kSendInventory = 0x206c850;

std::atomic<bool> stealOn{false}, armorOn{false};
uintptr_t stealMgr = 0;
uint64_t stealSeen = 0, armorAt = 0;
bool stealDone = false;

uintptr_t SlotFn(uintptr_t obj, int i) { return Val<uintptr_t>(Val<uintptr_t>(obj) + (uintptr_t)i * 8); }

bool SlotIs(uintptr_t obj, int i, uintptr_t rva) { return SlotFn(obj, i) == base + rva; }

uintptr_t ItemOf(uintptr_t st) {
    uintptr_t w = Val<uintptr_t>(st + 8);
    return w ? Val<uintptr_t>(w) : 0;
}

bool EmptyStack(uintptr_t st) { return !st || !Val<uint8_t>(st + 0x22) || !ItemOf(st); }

void CopyStack(uint8_t* st, uintptr_t src) {
    ((void*(__fastcall*)(void*, uintptr_t))(base + 0x324cf00))(st, src);
    *(uintptr_t*)st = base + kItemStackVtable;
    *(int32_t*)(st + 0x80) = 0;
    st[0x90] = 0;
}

void FreeStack(uint8_t* st) { ((void(__fastcall*)(void*, int))Val<uintptr_t>(*(uintptr_t*)st))(st, 0); }

bool PlayerOk(uintptr_t player) {
    return SlotIs(player, 71, kSetArmor) && SlotIs(player, 114, kAddItem) && SlotIs(player, 115, kDropItem) && SlotIs(player, 165, kSendInventory);
}

int StealRaw(uintptr_t player, uintptr_t mgr, int& left) {
    left = 0;
    __try {
        if (Val<uintptr_t>(mgr) != base + kChestManagerVtable || Val<int64_t>(mgr + 0x198) != -1) return -2;
        uint8_t type = Val<uint8_t>(mgr + 0x1a0);
        if (type != 2 && type != 25 && type != 42) return -2;
        if (Val<uint8_t>(player + 0x5a4)) return -3;
        int pos[3] = {Val<int>(mgr + 0x188), Val<int>(mgr + 0x18c), Val<int>(mgr + 0x190)};
        uintptr_t bs = ((uintptr_t(__fastcall*)(uintptr_t))(base + 0x1ba9f80))(player);
        uintptr_t ba = bs ? ((uintptr_t(__fastcall*)(uintptr_t, const int*))(base + 0x3fc46b0))(bs, pos) : 0;
        if (!ba || Val<uint8_t>(ba + 0x14) != type) return -3;
        uintptr_t own = ((uintptr_t(__fastcall*)(uintptr_t))SlotFn(ba, 25))(ba);
        uintptr_t c = own ? ((uintptr_t(__fastcall*)(uintptr_t))SlotFn(own, 3))(own) : 0;
        if (!c) return -3;
        int n = ((int(__fastcall*)(uintptr_t))SlotFn(c, 20))(c);
        if (n <= 0 || n > 54) return -3;
        auto getItem = (uintptr_t(__fastcall*)(uintptr_t, int))SlotFn(c, 7);
        auto setItem = (void(__fastcall*)(uintptr_t, int, uintptr_t))SlotFn(c, 12);
        auto add = (bool(__fastcall*)(uintptr_t, void*))SlotFn(player, 114);
        int moved = 0;
        for (int i = 0; i < n; ++i) {
            uintptr_t it = getItem(c, i);
            if (EmptyStack(it)) continue;
            uint8_t before = Val<uint8_t>(it + 0x22);
            alignas(16) uint8_t st[0xa0] = {};
            CopyStack(st, it);
            add(player, st);
            uint8_t rest = ItemOf((uintptr_t)st) ? st[0x22] : 0;
            if (rest == 0) setItem(c, i, base + kEmptyStack);
            else if (rest < before) setItem(c, i, (uintptr_t)st);
            if (rest < before) ++moved;
            if (rest) ++left;
            FreeStack(st);
        }
        if (moved && SlotIs(own, 22, kOwnChanged)) ((void(__fastcall*)(uintptr_t))SlotFn(own, 22))(own);
        if (moved) ((void(__fastcall*)(uintptr_t, bool))SlotFn(player, 165))(player, false);
        return moved;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return -1;
    }
}

int ArmorScore(uintptr_t st) {
    uintptr_t item = EmptyStack(st) ? 0 : ItemOf(st);
    if (!item || !((bool(__fastcall*)(uintptr_t))SlotFn(item, 10))(item)) return -1;
    int def = ((int(__fastcall*)(uintptr_t))SlotFn(item, 57))(item), tough = ((int(__fastcall*)(uintptr_t))SlotFn(item, 58))(item);
    return std::clamp(def, 0, 100) * 16 + std::clamp(tough, 0, 15);
}

int ArmorRaw(uintptr_t player) {
    __try {
        uintptr_t pinv = Val<uintptr_t>(player + 0x5f8);
        uintptr_t inv = pinv ? Val<uintptr_t>(pinv + 0xb8) : 0;
        uintptr_t arm = ((uintptr_t(__fastcall*)(uintptr_t))(base + 0x33a7c60))(player + 8);
        if (!inv || !arm || Val<uint8_t>(arm + 8) != 0x12) return -2;
        auto slotOf = (int(__fastcall*)(uintptr_t))(base + 0x3222af0);
        auto invGet = (uintptr_t(__fastcall*)(uintptr_t, int))SlotFn(inv, 7);
        auto invSet = (void(__fastcall*)(uintptr_t, int, uintptr_t))SlotFn(inv, 12);
        auto armGet = (uintptr_t(__fastcall*)(uintptr_t, int))SlotFn(arm, 7);
        int n = ((int(__fastcall*)(uintptr_t))SlotFn(inv, 20))(inv);
        if (n <= 0 || n > 64) return -2;
        int done = 0;
        for (int s = 0; s < 4; ++s) {
            uintptr_t cur = armGet(arm, s);
            int have = ArmorScore(cur);
            if (!EmptyStack(cur) && have <= 0) continue;
            int best = -1, bestScore = have < 16 ? 15 : have;
            for (int i = 0; i < n; ++i) {
                uintptr_t it = invGet(inv, i);
                int sc = ArmorScore(it);
                if (sc > bestScore && slotOf(it) == s) {
                    best = i;
                    bestScore = sc;
                }
            }
            if (best < 0) continue;
            alignas(16) uint8_t nw[0xa0] = {}, old[0xa0] = {};
            bool wasEmpty = EmptyStack(cur);
            CopyStack(nw, invGet(inv, best));
            CopyStack(old, cur);
            ((void(__fastcall*)(uintptr_t, int, void*))SlotFn(player, 71))(player, s, nw);
            invSet(inv, best, wasEmpty ? base + kEmptyStack : (uintptr_t)old);
            FreeStack(nw);
            FreeStack(old);
            ++done;
        }
        if (done) ((void(__fastcall*)(uintptr_t, bool))SlotFn(player, 165))(player, false);
        return done;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return -1;
    }
}

int SpawnRaw(uintptr_t player, const char* name, size_t len, int count) {
    __try {
        struct NameView {
            const char* p;
            size_t n;
        } sv = {name, len};
        auto make = (void*(__fastcall*)(void*, void*, int, int, void*))(base + 0x324a5a0);
        auto drop = (void*(__fastcall*)(uintptr_t, void*, bool))SlotFn(player, 115);
        int done = 0, maxStack = 64;
        for (int guard = 0; count > 0 && guard < 128; ++guard) {
            alignas(16) uint8_t st[0xa0] = {};
            int n = count < maxStack ? count : maxStack;
            make(st, &sv, n, 0, nullptr);
            *(uintptr_t*)st = base + kItemStackVtable;
            *(int32_t*)(st + 0x80) = 0;
            st[0x90] = 0;
            uintptr_t item = ItemOf((uintptr_t)st);
            if (!item) {
                FreeStack(st);
                return done ? done : -2;
            }
            int m = Val<uint8_t>(item + 0xa8);
            m = m < 1 ? 1 : (m > 64 ? 64 : m);
            if (n > m) {
                st[0x22] = (uint8_t)m;
                n = m;
                maxStack = m;
            }
            drop(player, st, false);
            FreeStack(st);
            count -= n;
            done += n;
        }
        return done;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return -1;
    }
}

void InventoryTick() {
    bool steal = stealOn.load(), armor = armorOn.load();
    if (!steal) stealMgr = 0;
    if ((!steal && !armor) || !targets[tItemCopy].ok) return;
    uintptr_t player = ServerPlayerActor();
    if (!player || !PlayerOk(player)) return;
    uint64_t now = Now();
    if (steal && targets[tBlockEntity].ok && targets[tActorBlocks].ok) {
        uintptr_t mgr = Val<uintptr_t>(player + 0x5e0);
        if (mgr != stealMgr) {
            stealMgr = mgr;
            stealSeen = now;
            stealDone = false;
        } else if (mgr && !stealDone && now - stealSeen >= 150) {
            stealDone = true;
            int left = 0;
            int r = StealRaw(player, mgr, left);
            if (r > 0 && left) Note("Took " + std::to_string(r) + " stacks. Your inventory is full, the rest stays in the chest");
            else if (r > 0) Note("Took " + std::to_string(r) + (r == 1 ? " stack" : " stacks"));
            else if (r == 0 && left) Note("Your inventory is full");
            else if (r < 0) LOG("chest stealer: %d", r);
        }
    }
    if (armor && targets[tArmorSlot].ok && targets[tArmorBox].ok && now - armorAt >= 1000) {
        armorAt = now;
        int r = ArmorRaw(player);
        if (r > 0) Note(r == 1 ? "Put on better armor" : "Put on " + std::to_string(r) + " better armor pieces");
        else if (r < 0) LOG("auto armor: %d", r);
    }
}

void Finish(const Job& j, uintptr_t level);

void Tick(uintptr_t level) {
    if (!ownWorld.load()) return;
    InventoryTick();
    if (!Ready()) return;
    uint64_t now = Now();
    for (int n = 0; n < 48; ++n) {
        Job j;
        {
            std::lock_guard<std::mutex> l(lock);
            if (jobs.empty() || jobs.front().at > now) return;
            j = std::move(jobs.front());
            jobs.pop_front();
        }
        Finish(j, level);
    }
}

}

namespace tools {

constexpr uintptr_t kGameModeVt[2] = {0x10447940, 0x104479e0};
constexpr uintptr_t kCarried = 0x33905e0;

std::atomic<bool> fastPlaceOn{false}, fastBreakOn{false}, instaOn{false}, nukerOn{false}, infReachOn{false}, autoToolOn{false}, scaffoldOn{false},
    airPlaceOn{false}, brushOn{false}, tpClickOn{false}, boxOn{false}, phaseOn{false}, reachShow{true};
std::atomic<float> fastBreakSpeed{1.5f}, nukerRange{3.0f}, brushSize{3.0f};
std::atomic<int> wantCorner{0};
std::atomic<bool> wantBrush{false}, wantTp{false}, wantFarBreak{false}, wantFarPlace{false}, wantPaste{false};
std::atomic<bool> swallowRight{false}, swallowMiddle{false}, brushUseHeld{true};
std::atomic<int> lookKind{3}, brushKey{0};
std::atomic<bool> holdingBlock{false};
std::string heldBlock;
std::mutex heldLock;
std::string heldShared;
std::atomic<int> brushShape{0}, brushMode{0};
std::atomic<float> brushRate{8.0f};
std::atomic<bool> brushHold{false};
std::mutex brushLock;
std::string brushBlock;
struct Stroke {
    int dim = -1;
    std::vector<std::pair<int, std::array<int, 3>>> stamps;
};
std::vector<Stroke> strokes;
int brushNext = 0;
constexpr int kStamps = 1200;
uint64_t brushAt = 0;
bool stroking = false, brushWarned = false;
std::string strokeKind;
int strokeLast[3] = {};
std::mutex boxLock;
int corner[2][3] = {};
bool hasCorner[2] = {false, false};
int lastBox[6] = {};
std::mutex airLock;
int airCell[3] = {};
std::atomic<bool> airHas{false}, airHold{false};
uint64_t airAt = 0, fastAt = 0, fastFrom = 0, heldSeen = 0;
int copySize[3] = {};
std::mutex nameLock;
std::string myName;
uint64_t nameAt = 0, nukeAt = 0, scaffoldAt = 0;
uint64_t brokeKey = ~0ull, toolKey = ~0ull;
uintptr_t bs = 0, getBlock = 0;
std::unordered_map<uintptr_t, int8_t> solidOf;
bool loggedScaffold = false, loggedTool = false;
float pos[3] = {};
bool posOk = false;
std::atomic<int> curDim{-1};
std::mutex landLock;
struct Land {
    bool on = false;
    int x = 0, z = 0, dim = 0;
    uint64_t from = 0, until = 0;
    std::string fallback;
    int cx = 0, cy = 0, cz = 0, tries = 0;
    uint64_t seen = 0, sent = 0, looked = 0;
    bool arrived = false;
};
Land land;
struct Back {
    bool has = false;
    float x = 0, y = 0, z = 0;
    int dim = 0;
};
Back back;
float feet[3] = {};
bool feetOk = false;
std::mutex reachLock;
int reachHit[3] = {};
bool reachHas = false;

std::string Me() {
    std::lock_guard<std::mutex> l(nameLock);
    if (myName.empty() || myName.find('"') != std::string::npos) return {};
    return "@a[name=\"" + myName + "\"]";
}

std::string At(const std::string& c) {
    std::string me = Me();
    return me.empty() ? std::string() : "execute as " + me + " at @s run " + c;
}

bool Queue(const std::string& c, uint64_t delay = 0, int kind = cmd::Plain, int tag = 0, const std::string& label = {}) {
    std::string full = At(c);
    if (full.empty()) return false;
    cmd::Push(full, delay, kind, tag, label);
    return true;
}

std::string BlockId(std::string t) {
    std::string out;
    for (char ch : t) {
        char c = (char)std::tolower((unsigned char)ch);
        if (c == ' ') c = '_';
        if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_' || c == ':' || c == '.') out += c;
    }
    if (out.empty() || out.size() > 64) return {};
    static const char* const kNames[][2] = {{"bricks", "brick_block"}, {"terracotta", "hardened_clay"}, {"nether_bricks", "nether_brick"},
                                            {"red_nether_bricks", "red_nether_brick"}, {"snow_block", "snow"}, {"end_stone_bricks", "end_bricks"},
                                            {"jack_o_lantern", "lit_pumpkin"}, {"melon", "melon_block"}, {"cobweb", "web"}, {"note_block", "noteblock"},
                                            {"magma_block", "magma"}, {"slime_block", "slime"}, {"spawner", "mob_spawner"}, {"grass", "grass_block"}};
    for (const auto& n : kNames)
        if (out == n[0]) {
            out = n[1];
            break;
        }
    if (out.find(':') == std::string::npos) out = "minecraft:" + out;
    return out;
}

std::string P(int x, int y, int z) { return std::to_string(x) + " " + std::to_string(y) + " " + std::to_string(z); }

uintptr_t BlockAt(int x, int y, int z) {
    if (!bs || !getBlock) return 0;
    int p[3] = {x, y, z};
    return blocks::CallBlock(getBlock, bs, p);
}

int SolidKind(uintptr_t b) {
    if (!b) return -1;
    auto it = solidOf.find(b);
    if (it != solidOf.end()) return it->second;
    if (solidOf.size() > 20000) solidOf.clear();
    std::string n = BlockName(b);
    int k = 1;
    if (n.empty()) k = -1;
    else if (n == "minecraft:air" || n == "minecraft:water" || n == "minecraft:flowing_water" || n == "minecraft:lava" || n == "minecraft:flowing_lava" ||
             n == "minecraft:light_block" || n == "minecraft:structure_void" || n.find("light_block") != std::string::npos)
        k = 0;
    solidOf[b] = (int8_t)k;
    return k;
}

bool Solid(int x, int y, int z) { return SolidKind(BlockAt(x, y, z)) == 1; }

std::unordered_map<uintptr_t, int8_t> badOf;

int Bad(uintptr_t b) {
    if (!b) return -1;
    auto it = badOf.find(b);
    if (it != badOf.end()) return it->second;
    if (badOf.size() > 20000) badOf.clear();
    std::string n = BlockName(b);
    int k = 0;
    if (n.empty()) k = -1;
    else
        for (const char* w : {"water", "lava", "fire", "magma", "cactus", "powder_snow", "sweet_berry", "campfire", "wither_rose", "pointed_dripstone",
                              "leaves", "bedrock"})
            if (n.find(w) != std::string::npos) k = 1;
    badOf[b] = (int8_t)k;
    return k;
}

std::unordered_map<uintptr_t, int8_t> openOf;

bool Open(uintptr_t b) {
    int k = SolidKind(b);
    if (k <= 0) return k == 0;
    auto it = openOf.find(b);
    if (it != openOf.end()) return it->second != 0;
    if (openOf.size() > 20000) openOf.clear();
    std::string n = BlockName(b);
    bool full = false, open = false;
    for (const char* w : {"grass_block", "grass_path", "mushroom_block", "_stem", "chorus", "potted", "flower_pot", "seagrass", "kelp", "mangrove_roots"})
        if (n.find(w) != std::string::npos) full = true;
    for (const char* w : {"grass", "flower", "fern", "dandelion", "poppy", "tulip", "orchid", "allium", "bluet", "daisy", "lily_of", "torch", "snow_layer",
                          "carpet", "sapling", "bush", "_roots", "sprouts", "fungus", "mushroom", "vine", "lichen", "rail", "button", "lever",
                          "pressure_plate", "petals", "leaf_litter", "redstone_wire", "lilac", "peony", "rose", "sign", "tripwire", "trip_wire"})
        if (n.find(w) != std::string::npos) open = true;
    open = open && !full;
    openOf[b] = open ? 1 : 0;
    return open;
}

bool Stand(int x, int y, int z) {
    uintptr_t ft = BlockAt(x, y, z), hd = BlockAt(x, y + 1, z);
    return ft && hd && Open(ft) && Open(hd) && Bad(ft) == 0 && Bad(hd) == 0;
}

bool Roomy(int x, int y, int z) {
    if (!Open(BlockAt(x, y + 2, z))) return false;
    int n = 0;
    for (int dx = -1; dx <= 1; ++dx)
        for (int dz = -1; dz <= 1; ++dz)
            if ((dx || dz) && Stand(x + dx, y, z + dz)) ++n;
    return n >= 4;
}

int DimOf() {
    int16_t hy[2] = {};
    if (!bs || !mem::Read(bs + 0x38, hy, sizeof(hy)) || hy[0] <= hy[1]) return -1;
    if (hy[1] < 0) return 0;
    return hy[0] <= 128 ? 1 : 2;
}

const char* DimName(int d) { return d == 1 ? "nether" : d == 2 ? "the_end" : "overworld"; }

constexpr int kNotThere = -1000, kNoSpot = -999;

int Spot(int x, int z, int dim, int pass) {
    int16_t hy[2] = {};
    if (!mem::Read(bs + 0x38, hy, sizeof(hy))) return kNotThere;
    int top = dim == 1 ? 118 : hy[0] - 3, bottom = hy[1] + 1;
    uintptr_t hd = BlockAt(x, top + 1, z), ft = BlockAt(x, top, z);
    if (SolidKind(hd) < 0 || SolidKind(ft) < 0) return kNotThere;
    for (int y = top; y > bottom; --y) {
        uintptr_t fl = BlockAt(x, y - 1, z);
        int kf = SolidKind(fl), bf = Bad(fl);
        if (kf < 0 || bf < 0) return kNotThere;
        if (kf != 0 || bf != 0) {
            bool room = Open(ft) && Open(hd) && Bad(ft) == 0 && Bad(hd) == 0;
            if (kf == 1 && bf == 0 && !Open(fl)) {
                if (room && (pass > 0 || Roomy(x, y, z))) return y;
                if (dim != 1) return kNoSpot;
            } else if (kf == 0) {
                if (room && pass == 2 && BlockName(fl).find("water") != std::string::npos) return y;
                if (dim != 1) return kNoSpot;
            }
        }
        hd = ft;
        ft = fl;
    }
    return kNoSpot;
}

void LandTick() {
    Land l;
    {
        std::lock_guard<std::mutex> g(landLock);
        if (!land.on) return;
        l = land;
    }
    uint64_t now = Now();
    if (now < l.from || now - l.looked < 250) return;
    l.looked = now;
    auto done = [&] {
        std::lock_guard<std::mutex> g(landLock);
        if (land.from == l.from) land.on = false;
    };
    auto keep = [&] {
        std::lock_guard<std::mutex> g(landLock);
        if (land.on && land.from == l.from) land = l;
    };
    if (l.sent) {
        uint64_t since = now - l.sent;
        if (since > 5000) return done();
        if (since < 400 || !bs || DimOf() != l.dim || !feetOk) return keep();
        bool there = std::fabs(feet[0] - (l.cx + 0.5f)) < 0.45f && std::fabs(feet[2] - (l.cz + 0.5f)) < 0.45f && std::fabs(feet[1] - l.cy) < 2.5f;
        if (!there) {
            if (l.arrived) return done();
            return keep();
        }
        l.arrived = true;
        if (!Stand(l.cx, (int)std::floor(feet[1] + 0.55f), l.cz) && l.tries < 5) {
            LOG("go to: the spot was not free after all, looking for another one");
            ++l.tries;
            l.sent = l.seen = 0;
            l.arrived = false;
            l.until = now + 15000;
        }
        return keep();
    }
    if (now > l.until) {
        done();
        if (!l.fallback.empty()) Queue(l.fallback);
        return;
    }
    if (!bs || DimOf() != l.dim || !posOk || std::fabs(pos[0] - (l.x + 0.5f)) > 24.0f || std::fabs(pos[2] - (l.z + 0.5f)) > 24.0f) return keep();
    for (int pass = 0; pass < 3; ++pass)
        for (int r = 0; r <= 32; r += r < 12 ? 2 : 4) {
            int step = r <= 12 ? 2 : 4;
            for (int dx = -r; dx <= r; dx += step)
                for (int dz = -r; dz <= r; dz += step) {
                    if (std::max(std::abs(dx), std::abs(dz)) != r) continue;
                    int x = l.x + dx, z = l.z + dz, y = Spot(x, z, l.dim, pass);
                    if (y == kNoSpot || (y == kNotThere && r > 12)) continue;
                    if (y == kNotThere) {
                        l.seen = 0;
                        return keep();
                    }
                    if (!l.seen || l.cx != x || l.cy != y || l.cz != z) {
                        l.cx = x;
                        l.cy = y;
                        l.cz = z;
                        l.seen = now;
                        return keep();
                    }
                    if (now - l.seen < 500) return keep();
                    l.sent = now;
                    l.arrived = false;
                    keep();
                    Queue("tp @s " + std::to_string(x) + ".5 " + std::to_string(y) + " " + std::to_string(z) + ".5");
                    return;
                }
        }
    l.seen = 0;
    keep();
}

void LandAt(int x, int z, int dim, const std::string& fallback) {
    std::lock_guard<std::mutex> g(landLock);
    land = Land();
    land.on = true;
    land.x = x;
    land.z = z;
    land.dim = dim;
    land.from = Now() + 600;
    land.until = Now() + 15000;
    land.fallback = fallback;
}

bool SaveBack() {
    int d = curDim.load();
    std::lock_guard<std::mutex> g(landLock);
    if (!feetOk || d < 0) return false;
    back.has = true;
    back.x = feet[0];
    back.y = feet[1];
    back.z = feet[2];
    back.dim = d;
    return true;
}

bool FeetXZ(int& x, int& z) {
    std::lock_guard<std::mutex> g(landLock);
    if (!feetOk) return false;
    x = (int)std::floor(feet[0]);
    z = (int)std::floor(feet[2]);
    return true;
}

bool Eye(uintptr_t actor, float eye[3], float dir[3]) {
    uintptr_t reg = Val<uintptr_t>(actor + 0x10);
    uint32_t id = Val<uint32_t>(actor + 0x18);
    float b[6], rot[2];
    uintptr_t bx = ecs::Of(ecs::Storage(reg, kAabb), id, 32);
    uintptr_t rp = ecs::Of(ecs::Storage(reg, kRotation), id, 16);
    if (!bx || !rp || !mem::Read(bx, b, sizeof(b)) || !mem::Read(rp, rot, sizeof(rot)) || !Finite(b, 6) || !Finite(rot, 2)) return false;
    eye[0] = (b[0] + b[3]) * 0.5f;
    eye[1] = b[1] + 1.62f;
    eye[2] = (b[2] + b[5]) * 0.5f;
    float yaw = rot[1] * 0.0174533f, pitch = rot[0] * 0.0174533f;
    dir[0] = -std::sin(yaw) * std::cos(pitch);
    dir[1] = -std::sin(pitch);
    dir[2] = std::cos(yaw) * std::cos(pitch);
    return true;
}

bool Ray(uintptr_t actor, float maxDist, int hit[3], int& face) {
    float o[3], d[3];
    if (!Eye(actor, o, d)) return false;
    int c[3], step[3];
    float tMax[3], tDelta[3];
    for (int a = 0; a < 3; ++a) {
        c[a] = (int)std::floor(o[a]);
        step[a] = d[a] > 0 ? 1 : (d[a] < 0 ? -1 : 0);
        float next = step[a] > 0 ? (float)c[a] + 1 - o[a] : o[a] - (float)c[a];
        tDelta[a] = step[a] ? std::fabs(1.0f / d[a]) : 1e30f;
        tMax[a] = step[a] ? next * tDelta[a] : 1e30f;
    }
    face = -1;
    for (int i = 0; i < 1024; ++i) {
        int a = tMax[0] < tMax[1] ? (tMax[0] < tMax[2] ? 0 : 2) : (tMax[1] < tMax[2] ? 1 : 2);
        if (tMax[a] > maxDist) return false;
        c[a] += step[a];
        tMax[a] += tDelta[a];
        static const int faces[3][2] = {{5, 4}, {1, 0}, {3, 2}};
        face = faces[a][step[a] > 0 ? 1 : 0];
        int k = SolidKind(BlockAt(c[0], c[1], c[2]));
        if (k < 0) return false;
        if (k == 1) {
            std::memcpy(hit, c, sizeof(c));
            return true;
        }
    }
    return false;
}

void Side(int face, int out[3]) {
    static const int n[6][3] = {{0, -1, 0}, {0, 1, 0}, {0, 0, -1}, {0, 0, 1}, {-1, 0, 0}, {1, 0, 0}};
    for (int a = 0; a < 3; ++a) out[a] += n[face][a];
}

void Box(int lo[3], int hi[3]) {
    std::lock_guard<std::mutex> l(boxLock);
    for (int a = 0; a < 3; ++a) {
        lo[a] = std::min(corner[0][a], corner[1][a]);
        hi[a] = std::max(corner[0][a], corner[1][a]);
    }
}

bool SaveUndo(const int lo[3], const int hi[3]) {
    int64_t sx = hi[0] - lo[0] + 1, sy = hi[1] - lo[1] + 1, sz = hi[2] - lo[2] + 1;
    cmd::undoOk = false;
    if (sx > 64 || sz > 64 || sy > 384) return false;
    {
        std::lock_guard<std::mutex> l(boxLock);
        std::memcpy(lastBox, lo, sizeof(int) * 3);
        std::memcpy(lastBox + 3, hi, sizeof(int) * 3);
    }
    return Queue("structure save fathom_undo " + P(lo[0], lo[1], lo[2]) + " " + P(hi[0], hi[1], hi[2]) + " false memory true", 0, cmd::UndoSave);
}

int FillBox(const int lo[3], const int hi[3], const std::string& tail) {
    int64_t sx = hi[0] - lo[0] + 1, sz = hi[2] - lo[2] + 1;
    int64_t layer = std::max<int64_t>(1, sx * sz);
    int rows = (int)std::max<int64_t>(1, 32768 / layer);
    int n = 0;
    if (layer > 32768) {
        int stepX = (int)std::max<int64_t>(1, 32768 / sz);
        for (int y = lo[1]; y <= hi[1]; ++y)
            for (int x = lo[0]; x <= hi[0]; x += stepX, ++n)
                Queue("fill " + P(x, y, lo[2]) + " " + P(std::min(hi[0], x + stepX - 1), y, hi[2]) + " " + tail);
        return n;
    }
    for (int y = lo[1]; y <= hi[1]; y += rows, ++n) Queue("fill " + P(lo[0], y, lo[2]) + " " + P(hi[0], std::min(hi[1], y + rows - 1), hi[2]) + " " + tail);
    return n;
}

std::string HeldNow() {
    std::lock_guard<std::mutex> l(heldLock);
    return heldShared;
}

std::string BrushBlockNow() {
    if (brushUseHeld.load()) return heldBlock;
    std::lock_guard<std::mutex> l(brushLock);
    return brushBlock;
}

int Span(int r, int a) {
    int w2 = r * r - a * a;
    return w2 < 0 ? -1 : (int)std::floor(std::sqrt((float)w2) + 0.25f);
}

bool Stamp(const int c[3]) {
    int mode = brushMode.load(), shape = brushShape.load();
    int r = std::clamp((int)std::lround(brushSize.load()) / 2, 0, 7);
    std::string b = mode == 5 ? std::string("minecraft:air") : BrushBlockNow();
    if (b.empty() && mode != 4) {
        if (!brushWarned) {
            brushWarned = true;
            Note(brushUseHeld.load() ? "Hold a block first, or pick one for the brush" : "Pick a block for the brush first");
        }
        return false;
    }
    if (cmd::Pending() > 600) return false;
    int lo[3] = {c[0] - r, c[1] - r, c[2] - r}, hi[3] = {c[0] + r, c[1] + r, c[2] + r};
    if (mode == 3) hi[1] += 1;
    {
        std::lock_guard<std::mutex> l(brushLock);
        size_t all = 0;
        for (const Stroke& k : strokes) all += k.stamps.size();
        while (all >= (size_t)kStamps && !strokes.empty()) {
            std::vector<std::pair<int, std::array<int, 3>>>& old = strokes.front().stamps;
            if (old.empty()) {
                strokes.erase(strokes.begin());
                continue;
            }
            old.erase(old.begin());
            --all;
        }
        if (strokes.empty()) strokes.push_back({curDim.load(), {}});
        int n = brushNext++ % kStamps;
        strokes.back().stamps.push_back({n, {lo[0], lo[1], lo[2]}});
        Queue("structure save fathom_b" + std::to_string(n) + " " + P(lo[0], lo[1], lo[2]) + " " + P(hi[0], hi[1], hi[2]) + " false memory true");
    }
    std::string tail = b;
    if (mode == 1) tail += " keep";
    else if (mode == 2) {
        if (strokeKind.empty() || strokeKind == "minecraft:air") return true;
        tail += " replace " + strokeKind;
    }
    auto row = [&](int x0, int x1, int y0, int y1, int z) {
        Queue("fill " + P(c[0] + x0, c[1] + y0, c[2] + z) + " " + P(c[0] + x1, c[1] + y1, c[2] + z) + " " + tail);
    };
    if (mode == 3) {
        for (int dz = -r; dz <= r; ++dz)
            for (int dx = -r; dx <= r; ++dx) {
                if (shape != 1 && Span(r, dz) < std::abs(dx)) continue;
                for (int dy = r; dy >= -r; --dy) {
                    int x = c[0] + dx, y = c[1] + dy, z = c[2] + dz;
                    if (Solid(x, y, z) && SolidKind(BlockAt(x, y + 1, z)) == 0) {
                        Queue("setblock " + P(x, y + 1, z) + " " + b + " keep");
                        break;
                    }
                }
            }
        return true;
    }
    if (mode == 4) {
        for (int dz = -r; dz <= r; ++dz) {
            int w = shape == 1 ? r : Span(r, dz);
            if (w < 0) continue;
            if (r > 0) Queue("fill " + P(c[0] - w, c[1] + 1, c[2] + dz) + " " + P(c[0] + w, c[1] + r, c[2] + dz) + " air");
            if (!b.empty()) Queue("fill " + P(c[0] - w, c[1] - r, c[2] + dz) + " " + P(c[0] + w, c[1], c[2] + dz) + " " + b);
        }
        return true;
    }
    switch (shape) {
    case 1: Queue("fill " + P(lo[0], lo[1], lo[2]) + " " + P(hi[0], hi[1], hi[2]) + " " + tail); break;
    case 2:
        for (int dz = -r; dz <= r; ++dz) {
            int w = Span(r, dz);
            if (w >= 0) row(-w, w, -r, r, dz);
        }
        break;
    case 3:
        for (int dz = -r; dz <= r; ++dz) {
            int w = Span(r, dz);
            if (w >= 0) row(-w, w, 0, 0, dz);
        }
        break;
    default:
        for (int dy = -r; dy <= r; ++dy)
            for (int dz = -r; dz <= r; ++dz) {
                int w2 = r * r - dy * dy - dz * dz;
                if (w2 < 0) continue;
                int w = (int)std::floor(std::sqrt((float)w2) + 0.25f);
                row(-w, w, dy, dy, dz);
            }
        break;
    }
    return true;
}

void BrushTick(uintptr_t actor, bool live) {
    if (brushHold.load() && !KeyHeld(brushKey.load())) brushHold = false;
    if (!brushOn.load() || !brushHold.load() || !live) {
        stroking = false;
        return;
    }
    uint64_t now = Now();
    if (now - brushAt < (uint64_t)(1000.0f / std::clamp(brushRate.load(), 1.0f, 20.0f))) return;
    int hit[3], face = -1;
    if (!Ray(actor, 160.0f, hit, face)) return;
    if (!stroking) {
        stroking = true;
        brushWarned = false;
        {
            std::lock_guard<std::mutex> l(brushLock);
            while (!strokes.empty() && strokes.back().stamps.empty()) strokes.pop_back();
            strokes.push_back({curDim.load(), {}});
        }
        strokeKind = BlockName(BlockAt(hit[0], hit[1], hit[2]));
        strokeLast[0] = hit[0] + 1000;
    } else if (hit[0] == strokeLast[0] && hit[1] == strokeLast[1] && hit[2] == strokeLast[2]) {
        return;
    }
    brushAt = now;
    if (Stamp(hit)) std::memcpy(strokeLast, hit, sizeof(hit));
}

bool CallBuild(uintptr_t fn, uintptr_t gm, const int* p, int face) {
    __try {
        ((void*(__fastcall*)(uintptr_t, const int*, uint8_t, uint8_t))fn)(gm, p, (uint8_t)face, 0);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

bool CallStop(uintptr_t fn, uintptr_t gm) {
    __try {
        ((void*(__fastcall*)(uintptr_t))fn)(gm);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

float CallSpeed(uintptr_t player, uintptr_t block) {
    __try {
        return ((float(__fastcall*)(uintptr_t, uintptr_t))(base + 0x337f8d0))(player, block);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return -1.0f;
    }
}

bool CallSelect(uintptr_t inv, int slot) {
    __try {
        ((bool(__fastcall*)(uintptr_t, int, bool))(base + 0x355a5f0))(inv, slot, false);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

uintptr_t Carried(uintptr_t actor) {
    __try {
        uintptr_t vt = Val<uintptr_t>(actor);
        if (!vt || Val<uintptr_t>(vt + 77 * 8) != base + kCarried) return 0;
        return ((uintptr_t(__fastcall*)(uintptr_t))(base + kCarried))(actor);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
}

void AutoTool(uintptr_t actor, const int p[3]) {
    if (!targets[tDestroySpeed].ok || !targets[tSelectSlot].ok) return;
    uintptr_t inv = Val<uintptr_t>(actor + 0x5f8);
    int32_t cur = -1;
    if (!inv || !Get(inv + 0x10, cur) || cur < 0 || cur > 8) return;
    uintptr_t block = BlockAt(p[0], p[1], p[2]);
    if (SolidKind(block) != 1) return;
    float best = CallSpeed(actor, block);
    int bi = cur;
    for (int32_t sl = 0; sl < 9; ++sl) {
        if (sl == cur) continue;
        mem::Write(inv + 0x10, &sl, sizeof(sl));
        float v = CallSpeed(actor, block);
        if (v > best * 1.05f + 1e-6f) {
            best = v;
            bi = sl;
        }
    }
    mem::Write(inv + 0x10, &cur, sizeof(cur));
    if (bi != cur) {
        bool ok = CallSelect(inv, bi);
        if (!loggedTool) {
            loggedTool = true;
            LOG("autotool: switched to slot %d (%d)", bi + 1, (int)ok);
        }
    }
}

int WeaponScore(const std::string& n) {
    static const char* const kTier[] = {"wooden", "golden", "stone", "copper", "iron", "diamond", "netherite"};
    auto ends = [&](const char* w) {
        size_t k = std::strlen(w);
        return n.size() >= k && n.compare(n.size() - k, k, w) == 0;
    };
    int tier = 0;
    for (int i = 0; i < (int)std::size(kTier); ++i)
        if (n.find(kTier[i]) != std::string::npos) tier = i + 1;
    if (ends("_sword")) return 100 + tier;
    if (ends("trident")) return 60;
    if (ends("mace")) return 55;
    if (ends("_axe")) return 40 + tier;
    if (ends("_spear")) return 20 + tier;
    return 0;
}

void Arm(uintptr_t actor) {
    if (!targets[tSelectSlot].ok) return;
    uintptr_t sup = Val<uintptr_t>(actor + 0x5f8), cont = sup ? Val<uintptr_t>(sup + 0xb8) : 0;
    uintptr_t from = cont ? Val<uintptr_t>(cont + 0x198) : 0, to = cont ? Val<uintptr_t>(cont + 0x1a0) : 0;
    int32_t cur = -1;
    if (!from || to - from != 36 * 0x98 || !Get(sup + 0x10, cur) || cur < 0 || cur > 8) return;
    auto score = [&](int i) {
        uintptr_t st = from + (uintptr_t)i * 0x98, box = Val<uintptr_t>(st + 8), item = box ? Val<uintptr_t>(box) : 0;
        return Val<uint8_t>(st + 0x22) && item ? WeaponScore(ItemFullName(item)) : 0;
    };
    int bi = cur, best = score(cur);
    for (int i = 0; i < 9; ++i)
        if (int v = i == cur ? 0 : score(i); v > best) {
            best = v;
            bi = i;
        }
    if (bi == cur) return;
    bool ok = CallSelect(sup, bi);
    static bool logged = false;
    if (!logged) {
        logged = true;
        LOG("autotool: weapon in slot %d (%d)", bi + 1, (int)ok);
    }
}

void PickNow(uintptr_t actor, bool press) {
    static uint64_t armAt = 0;
    static uintptr_t toolBlock = 0;
    int look = combat::LookType();
    if (look == 1) {
        toolKey = ~0ull;
        uint64_t now = Now();
        if (!press && now - armAt < 150) return;
        armAt = now;
        Arm(actor);
        return;
    }
    if (look != 0 || !bs) {
        toolKey = ~0ull;
        return;
    }
    uintptr_t hr = combat::HitOf();
    int p[3];
    if (!hr || !mem::Read(hr + 0x20, p, sizeof(p))) return;
    uintptr_t b = BlockAt(p[0], p[1], p[2]);
    uint64_t key = ((uint64_t)(uint32_t)p[0] << 40) ^ ((uint64_t)(uint32_t)p[1] << 20) ^ (uint64_t)(uint32_t)p[2];
    if (!press && key == toolKey && b == toolBlock) return;
    toolKey = key;
    toolBlock = b;
    AutoTool(actor, p);
}

void Weapon() {
    if (!autoToolOn.load() || !combat::localActor || combat::frameThread != GetCurrentThreadId() || !Gameplay()) return;
    PickNow(combat::localActor, true);
}

void ToolTick(uintptr_t actor, bool live) {
    if (!autoToolOn.load() || !live || !combat::LeftHeld()) {
        toolKey = ~0ull;
        return;
    }
    PickNow(actor, false);
}

void Breaking(uintptr_t gm) {
    int p[3];
    float prog = 0;
    if (!mem::Read(gm + 0x10, p, sizeof(p)) || !Get(gm + 0x24, prog) || !std::isfinite(prog)) return;
    if (prog <= 0.0f || prog > 1.5f) {
        brokeKey = ~0ull;
        return;
    }
    uint64_t key = ((uint64_t)(uint32_t)p[0] << 40) ^ ((uint64_t)(uint32_t)p[1] << 20) ^ (uint64_t)(uint32_t)p[2];
    if (ownWorld.load() && (instaOn.load() || fastBreakOn.load()) && key != brokeKey) {
        float need = instaOn.load() ? 0.0f : 1.0f / std::max(1.0f, fastBreakSpeed.load());
        if (prog >= need && Queue("setblock " + P(p[0], p[1], p[2]) + " air destroy")) brokeKey = key;
    }
}

bool Put(uintptr_t gm, const int p[3], int face) {
    uintptr_t vt = Val<uintptr_t>(gm);
    uintptr_t start = Val<uintptr_t>(vt + 5 * 8), stop = Val<uintptr_t>(vt + 8 * 8);
    if (!targets[tStartBuild].ok || !targets[tStopBuild].ok || start != base + 0x3a77140 || stop != base + 0x3a782c0) return false;
    return CallBuild(start, gm, p, face) && CallStop(stop, gm);
}

int Support(int x, int y, int z) {
    for (int f : {1, 5, 4, 3, 2}) {
        int n[3] = {x, y, z};
        Side(f ^ 1, n);
        if (Solid(n[0], n[1], n[2])) return f;
    }
    return -1;
}

bool Bridge(uintptr_t gm, int x, int y, int z) {
    struct Step {
        int x, z, deep;
    };
    static const int kSide[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
    Step q[64] = {{x, z, 0}};
    int n = 1;
    for (int i = 0; i < n; ++i) {
        Step s = q[i];
        int f = Support(s.x, y, s.z);
        if (f >= 0) {
            int c[3] = {s.x, y, s.z};
            Side(f ^ 1, c);
            bool ok = Put(gm, c, f);
            if (!loggedScaffold) {
                loggedScaffold = true;
                LOG("scaffold: placed a block under you (%d)", (int)ok);
            }
            return ok && Solid(s.x, y, s.z);
        }
        if (s.deep >= 4) continue;
        for (const auto& o : kSide) {
            int nx = s.x + o[0], nz = s.z + o[1];
            bool seen = false;
            for (int k = 0; k < n && !seen; ++k) seen = q[k].x == nx && q[k].z == nz;
            if (!seen && n < 64 && SolidKind(BlockAt(nx, y, nz)) == 0) q[n++] = {nx, nz, s.deep + 1};
        }
    }
    return false;
}

void Refill(uintptr_t actor, uint64_t now) {
    if (holdingBlock.load()) {
        heldSeen = now;
        return;
    }
    if (now - heldSeen > 1500 || !targets[tSelectSlot].ok) return;
    uintptr_t sup = Val<uintptr_t>(actor + 0x5f8), cont = sup ? Val<uintptr_t>(sup + 0xb8) : 0;
    uintptr_t from = cont ? Val<uintptr_t>(cont + 0x198) : 0, to = cont ? Val<uintptr_t>(cont + 0x1a0) : 0;
    int32_t cur = -1;
    if (!from || to - from != 36 * 0x98 || !Get(sup + 0x10, cur) || cur < 0 || cur > 8 || Val<uint8_t>(from + (uintptr_t)cur * 0x98 + 0x22)) return;
    for (int i = 0; i < 9; ++i) {
        uintptr_t st = from + (uintptr_t)i * 0x98, b = Val<uintptr_t>(st + 0x18);
        if (!Val<uint8_t>(st + 0x22) || SolidKind(b) != 1) continue;
        CallSelect(sup, i);
        heldSeen = 0;
        return;
    }
}

void Scaffold(uintptr_t actor, uintptr_t gm) {
    static float last[3] = {}, vel[2] = {};
    static uint64_t lastAt = 0, seenAt = 0;
    static int keep = 0;
    uint64_t now = Now();
    combat::Me me = combat::Read(actor);
    if (!me.ok) return;
    float at[3] = {me.eye[0], me.eye[1] - 1.62f, me.eye[2]};
    int under = (int)std::floor(at[1] + 0.01f) - 1;
    bool fresh = now - seenAt > 400;
    seenAt = now;
    if (fresh || std::fabs(at[0] - last[0]) > 4.0f || std::fabs(at[2] - last[2]) > 4.0f) {
        std::memcpy(last, at, sizeof(last));
        vel[0] = vel[1] = 0;
        lastAt = now;
        keep = under;
    }
    if (now - lastAt >= 30) {
        float dt = (now - lastAt) / 1000.0f;
        vel[0] = (at[0] - last[0]) / dt;
        vel[1] = (at[2] - last[2]) / dt;
        std::memcpy(last, at, sizeof(last));
        lastAt = now;
    }
    if (me.ground) keep = under;
    Refill(actor, now);
    if (now < scaffoldAt || !holdingBlock.load()) return;
    float speed = std::sqrt(vel[0] * vel[0] + vel[1] * vel[1]);
    int y = speed > 1.0f ? std::min(under, keep) : under;
    if (y < under - 3) y = under;
    float ahead = std::min(speed * 0.22f, 1.6f);
    int put = 0;
    for (int i = 0; i <= 4 && put < 3; ++i) {
        float t = speed > 0.5f ? ahead * i / 4.0f / speed : 0.0f;
        int x = (int)std::floor(at[0] + vel[0] * t), z = (int)std::floor(at[2] + vel[1] * t);
        for (int go = 0; go < 4 && put < 3 && SolidKind(BlockAt(x, y, z)) == 0; ++go) {
            if (!Bridge(gm, x, y, z)) {
                scaffoldAt = now + 60;
                return;
            }
            ++put;
        }
        if (speed <= 0.5f) break;
    }
    if (put) scaffoldAt = now + 35;
}

void FastPlace(uintptr_t gm, uint64_t now) {
    if (!combat::PlaceHeld() || swallowRight.load() || !holdingBlock.load()) {
        fastFrom = 0;
        return;
    }
    if (!fastFrom) fastFrom = now;
    if (now - fastFrom < 120 || now - fastAt < 50 || combat::LookType() != 0) return;
    uintptr_t hr = combat::HitOf();
    int p[3];
    uint8_t face = 0xff;
    if (!hr || !Get(hr + 0x1c, face) || face > 5 || !mem::Read(hr + 0x20, p, sizeof(p))) return;
    uintptr_t b = BlockAt(p[0], p[1], p[2]);
    if (SolidKind(b) != 1 || schemrules::Opens(BlockName(b))) return;
    fastAt = now;
    bool ok = Put(gm, p, face);
    static bool logged = false;
    if (!logged) {
        logged = true;
        LOG("fastplace: placed a block (%d)", (int)ok);
    }
}

void AirPlace(uintptr_t actor, uintptr_t gm, bool live, uint64_t now) {
    static uint64_t heldFrom = 0;
    if (airHold.load() && !KeyHeld(keyUse.load())) airHold = false;
    if (!combat::PlaceHeld() || brushOn.load() || swallowRight.load()) heldFrom = 0;
    else if (!heldFrom) heldFrom = now;
    float o[3], d[3];
    bool has = false;
    int c[3] = {};
    int lt = combat::LookType();
    if (airPlaceOn.load() && live && bs && holdingBlock.load() && lt != 0 && lt != 1 && Eye(actor, o, d))
        for (float t = 3.5f; t >= 2.0f && !has; t -= 0.5f) {
            for (int a = 0; a < 3; ++a) c[a] = (int)std::floor(o[a] + d[a] * t);
            bool body = std::fabs(c[0] + 0.5f - o[0]) < 0.8f && std::fabs(c[2] + 0.5f - o[2]) < 0.8f && c[1] + 1.0f > o[1] - 1.61f && c[1] < o[1] + 0.18f;
            has = !body && SolidKind(BlockAt(c[0], c[1], c[2])) == 0;
        }
    {
        std::lock_guard<std::mutex> l(airLock);
        std::memcpy(airCell, c, sizeof(c));
    }
    airHas = has;
    bool hold = airHold.load() || (heldFrom && now - heldFrom > 250);
    if (!has || !hold || !gm || now - airAt < (fastPlaceOn.load() ? 60u : 200u)) return;
    airAt = now;
    bool ok = Put(gm, c, 1) && Solid(c[0], c[1], c[2]);
    if (!ok) Queue("setblock " + P(c[0], c[1], c[2]) + " " + heldBlock + " keep");
    static bool logged = false;
    if (!logged) {
        logged = true;
        LOG("airplace: placed at %d %d %d (%d)", c[0], c[1], c[2], (int)ok);
    }
}

void Nuke(uint64_t now) {
    if (!nukerOn.load() || !bs || !feetOk || now - nukeAt < 100 || cmd::Pending() > 60) return;
    nukeAt = now;
    int r = std::clamp((int)std::round(nukerRange.load()), 1, 6);
    int c[3] = {(int)std::floor(feet[0]), (int)std::floor(feet[1]), (int)std::floor(feet[2])};
    int lo[3] = {INT_MAX, INT_MAX, INT_MAX}, hi[3] = {INT_MIN, INT_MIN, INT_MIN};
    for (int y = c[1]; y <= c[1] + r; ++y)
        for (int z = c[2] - r; z <= c[2] + r; ++z)
            for (int x = c[0] - r; x <= c[0] + r; ++x) {
                if (!Solid(x, y, z)) continue;
                const int at[3] = {x, y, z};
                for (int a = 0; a < 3; ++a) {
                    lo[a] = std::min(lo[a], at[a]);
                    hi[a] = std::max(hi[a], at[a]);
                }
            }
    if (lo[0] > hi[0]) return;
    Queue("fill " + P(lo[0], lo[1], lo[2]) + " " + P(hi[0], hi[1], hi[2]) + " air");
}

struct SchemCell {
    int x, y, z, block;
};

std::mutex schemLock;
int schemPick = -1, schemRot = 0;
int schemLo[3] = {};
bool schemHas = false, schemLocked = false;
int schemDim = -1;
struct RBlock {
    std::string id, states;
    uint8_t r = 150, g = 150, b = 150;
    bool air = false, see = false;
};

struct RBuild {
    std::string id, name, hint, category;
    int w = 0, h = 0, d = 0;
    bool imported = false;
    std::vector<RBlock> blocks;
    std::vector<SchemCell> cells;
};

using BuildList = std::shared_ptr<const std::vector<RBuild>>;
std::mutex buildsLock;
BuildList buildsNow = std::make_shared<const std::vector<RBuild>>();
std::wstring schemDir;
int importedCount = 0;
std::vector<std::string> importSkipped;

BuildList Builds() {
    std::lock_guard<std::mutex> l(buildsLock);
    return buildsNow;
}

std::string U8(const std::wstring& w) {
    if (w.empty()) return {};
    int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), nullptr, 0, nullptr, nullptr);
    std::string out((size_t)std::max(n, 0), '\0');
    if (n > 0) WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), out.data(), n, nullptr, nullptr);
    return out;
}

void Tint(RBlock& rb) {
    namespace sc = mcbe::schematics;
    std::string id = rb.id.rfind("minecraft:", 0) == 0 ? rb.id.substr(10) : rb.id;
    rb.air = id == "air" || id == "structure_void";
    rb.see = id.find("glass") != std::string::npos || id.find("water") != std::string::npos || id.find("ice") != std::string::npos;
    for (const sc::Block& k : sc::kBlocks)
        if (id == k.id) {
            rb.r = k.r, rb.g = k.g, rb.b = k.b;
            return;
        }
    static const struct {
        const char* key;
        uint8_t r, g, b;
    } kTints[] = {
        {"deepslate", 75, 75, 80},     {"blackstone", 45, 40, 45},   {"basalt", 80, 80, 85},        {"end_stone", 220, 220, 160},
        {"stone_brick", 122, 122, 122}, {"nether_brick", 60, 30, 35}, {"mud_brick", 140, 105, 80},  {"quartz", 235, 230, 225},
        {"prismarine", 90, 160, 145},  {"purpur", 170, 125, 170},    {"brick", 150, 80, 65},        {"red_sand", 190, 100, 40},
        {"sandstone", 215, 200, 150},  {"sand", 220, 210, 160},      {"gravel", 130, 125, 120},     {"cobble", 128, 128, 128},
        {"andesite", 135, 135, 135},   {"diorite", 200, 200, 200},   {"granite", 150, 105, 85},     {"tuff", 110, 110, 100},
        {"calcite", 220, 220, 215},    {"netherrack", 110, 50, 50},  {"obsidian", 30, 20, 45},      {"glass", 190, 225, 240},
        {"leaves", 60, 120, 45},       {"crimson", 130, 40, 60},     {"warped", 40, 120, 115},      {"mangrove", 120, 50, 45},
        {"cherry", 225, 175, 170},     {"bamboo", 190, 175, 80},     {"redstone", 170, 20, 10},     {"gold", 245, 210, 60},
        {"iron", 220, 220, 225},       {"diamond", 100, 225, 220},   {"emerald", 40, 190, 90},      {"lapis", 35, 70, 150},
        {"copper", 190, 110, 80},      {"amethyst", 140, 100, 190},  {"glowstone", 240, 210, 130},  {"lantern", 255, 200, 90},
        {"torch", 255, 190, 60},       {"light_gray", 160, 160, 155}, {"light_blue", 60, 170, 215}, {"white", 235, 235, 235},
        {"gray", 75, 80, 85},          {"black", 25, 25, 30},        {"brown", 115, 75, 45},        {"red", 160, 40, 35},
        {"orange", 225, 110, 20},      {"yellow", 240, 190, 40},     {"lime", 110, 185, 30},        {"green", 85, 110, 30},
        {"cyan", 25, 140, 145},        {"blue", 50, 55, 155},        {"purple", 120, 40, 165},      {"magenta", 175, 60, 165},
        {"pink", 225, 130, 160},       {"terracotta", 150, 90, 65},  {"dark_oak", 70, 48, 28},      {"spruce", 110, 80, 50},
        {"birch", 210, 195, 140},      {"jungle", 160, 115, 80},     {"acacia", 170, 95, 50},       {"oak", 175, 140, 90},
        {"log", 105, 80, 50},          {"wood", 105, 80, 50},        {"planks", 175, 140, 90},      {"chest", 170, 115, 45},
        {"barrel", 140, 100, 55},      {"fence", 170, 135, 85},      {"grass", 95, 150, 60},        {"moss", 90, 130, 45},
        {"podzol", 100, 70, 40},       {"dirt", 125, 90, 60},        {"mud", 60, 55, 55},           {"clay", 160, 165, 175},
        {"snow", 245, 250, 250},       {"ice", 150, 185, 240},       {"water", 50, 110, 230},       {"lava", 230, 90, 20},
        {"furnace", 110, 110, 110},    {"stone", 125, 125, 125},
    };
    for (const auto& t : kTints)
        if (id.find(t.key) != std::string::npos) {
            rb.r = t.r, rb.g = t.g, rb.b = t.b;
            return;
        }
}

void ImportFolder(std::vector<RBuild>& list) {
    importedCount = 0;
    importSkipped.clear();
    if (schemDir.empty()) return;
    std::error_code ec;
    fs::create_directories(schemDir, ec);
    std::vector<fs::path> files;
    for (fs::directory_iterator it(schemDir, ec), end; !ec && it != end; it.increment(ec)) {
        std::error_code e2;
        if (!it->is_regular_file(e2)) continue;
        std::wstring ext = it->path().extension().wstring();
        for (wchar_t& c : ext) c = (wchar_t)towlower(c);
        if (ext == L".mcstructure") files.push_back(it->path());
    }
    std::sort(files.begin(), files.end());
    if (files.size() > 200) files.resize(200);
    std::unordered_set<std::string> used;
    size_t total = 0;
    for (const fs::path& p : files) {
        std::string name = U8(p.stem().wstring());
        try {
            mcstructure::Structure st;
            std::string why;
            if (!mcstructure::Load(p.wstring(), st, why)) {
                importSkipped.push_back(name + ": " + why);
                LOG("schematic %s skipped: %s", name.c_str(), why.c_str());
                continue;
            }
            if (total + st.cells.size() > 6000000) {
                importSkipped.push_back(name + ": too many blocks in all your builds together");
                LOG("schematic %s skipped: too many blocks together", name.c_str());
                continue;
            }
            RBuild rb;
            std::string slug;
            for (char c : name) slug += std::isalnum((unsigned char)c) ? (char)std::tolower((unsigned char)c) : '_';
            if (slug.size() > 40) slug.resize(40);
            slug = "my_" + slug;
            std::string base = slug;
            for (int n = 2; used.count(slug); ++n) slug = base + "_" + std::to_string(n);
            used.insert(slug);
            rb.id = slug;
            rb.name = name.empty() ? std::string("My build") : name;
            rb.category = "My builds";
            rb.imported = true;
            rb.w = st.w;
            rb.h = st.h;
            rb.d = st.d;
            for (const mcstructure::Block& pb : st.palette) {
                RBlock kb;
                kb.id = pb.name;
                kb.states = pb.states;
                Tint(kb);
                rb.blocks.push_back(std::move(kb));
            }
            size_t solid = 0;
            for (int y = 0; y < st.h; ++y)
                for (int z = 0; z < st.d; ++z)
                    for (int x = 0; x < st.w; ++x) {
                        int32_t k = st.cells[((size_t)x * st.h + y) * st.d + z];
                        if (k < 0 || rb.blocks[(size_t)k].id == "minecraft:structure_void") continue;
                        rb.cells.push_back({x, y, z, k});
                        if (!rb.blocks[(size_t)k].air) ++solid;
                    }
            total += rb.cells.size();
            rb.hint = "Your own build from the schematics folder, " + std::to_string(solid) + " blocks";
            LOG("schematic %s loaded: %d x %d x %d, %zu blocks", name.c_str(), st.w, st.h, st.d, solid);
            list.push_back(std::move(rb));
            ++importedCount;
        } catch (...) {
            importSkipped.push_back(name + ": the file is broken");
            LOG("schematic %s skipped: the file is broken", name.c_str());
        }
    }
}

void ParseSchematics() {
    namespace sc = mcbe::schematics;
    auto list = std::make_shared<std::vector<RBuild>>();
    for (const sc::Build& b : sc::kBuilds) {
        RBuild rb;
        rb.id = b.id;
        rb.name = b.name;
        rb.hint = b.hint;
        rb.category = b.category;
        rb.w = b.w;
        rb.h = b.h;
        rb.d = b.d;
        std::vector<int> local(std::size(sc::kBlocks), -1);
        int x = 0, y = 0, z = 0;
        for (const char* p = b.layers; *p; ++p) {
            if (*p == '|') {
                ++y;
                z = x = 0;
                continue;
            }
            if (*p == ' ') {
                ++z;
                x = 0;
                continue;
            }
            if (*p != '.')
                for (int k = 0; k < (int)std::size(sc::kBlocks); ++k)
                    if (sc::kBlocks[k].key == *p) {
                        if (local[k] < 0) {
                            RBlock kb;
                            kb.id = sc::kBlocks[k].id;
                            kb.states = sc::kBlocks[k].states ? sc::kBlocks[k].states : "";
                            Tint(kb);
                            kb.r = sc::kBlocks[k].r, kb.g = sc::kBlocks[k].g, kb.b = sc::kBlocks[k].b;
                            local[k] = (int)rb.blocks.size();
                            rb.blocks.push_back(std::move(kb));
                        }
                        rb.cells.push_back({x, y, z, local[k]});
                        break;
                    }
            ++x;
        }
        list->push_back(std::move(rb));
    }
    ImportFolder(*list);
    {
        std::lock_guard<std::mutex> l(buildsLock);
        buildsNow = list;
    }
    std::lock_guard<std::mutex> l(schemLock);
    schemPick = -1;
    schemHas = schemLocked = false;
}

void SchemSize(const RBuild& b, int rot, int& w, int& d) {
    w = (rot & 1) ? b.d : b.w;
    d = (rot & 1) ? b.w : b.d;
}

void SchemWorld(const RBuild& b, int rot, const int lo[3], const SchemCell& c, int out[3]) {
    int mx = (rot & 4) ? b.w - 1 - c.x : c.x;
    int rx = mx, rz = c.z;
    switch (rot & 3) {
        case 1: rx = b.d - 1 - c.z, rz = mx; break;
        case 2: rx = b.w - 1 - mx, rz = b.d - 1 - c.z; break;
        case 3: rx = c.z, rz = b.w - 1 - mx; break;
        default: break;
    }
    out[0] = lo[0] + rx;
    out[1] = lo[1] + c.y;
    out[2] = lo[2] + rz;
}

std::vector<std::string> SchemLines(const RBuild& b, int rot, const int lo[3]) {
    std::vector<std::string> out;
    std::vector<std::string> names(b.blocks.size());
    for (size_t k = 0; k < b.blocks.size(); ++k) {
        names[k] = b.blocks[k].id;
        if (!b.blocks[k].states.empty()) names[k] += " " + schemrules::Turn(b.blocks[k].states, rot);
    }
    std::vector<char> late(b.blocks.size(), 0);
    for (size_t k = 0; k < b.blocks.size(); ++k) late[k] = schemrules::Late(b.blocks[k].id, b.blocks[k].states);
    std::vector<std::vector<int>> layers((size_t)std::max(b.h, 1));
    std::vector<int> after;
    for (int i = 0; i < (int)b.cells.size(); ++i) {
        const SchemCell& c = b.cells[(size_t)i];
        if (c.y < 0 || c.y >= b.h || c.block < 0 || c.block >= (int)b.blocks.size()) continue;
        if (late[(size_t)c.block])
            after.push_back(i);
        else
            layers[(size_t)c.y].push_back(i);
    }
    std::vector<int> grid((size_t)b.w * b.d);
    for (int y = 0; y < b.h; ++y) {
        std::fill(grid.begin(), grid.end(), -1);
        for (int i : layers[(size_t)y]) {
            const SchemCell& c = b.cells[(size_t)i];
            if (c.x >= 0 && c.x < b.w && c.z >= 0 && c.z < b.d) grid[(size_t)c.z * b.w + c.x] = c.block;
        }
        for (int z = 0; z < b.d; ++z)
            for (int x = 0; x < b.w; ++x) {
                int k = grid[(size_t)z * b.w + x];
                if (k < 0) continue;
                int x1 = x, z1 = z;
                while (x1 + 1 < b.w && grid[(size_t)z * b.w + x1 + 1] == k) ++x1;
                for (bool same = true; same && z1 + 1 < b.d;) {
                    for (int xx = x; xx <= x1 && same; ++xx) same = grid[(size_t)(z1 + 1) * b.w + xx] == k;
                    if (same) ++z1;
                }
                for (int zz = z; zz <= z1; ++zz)
                    for (int xx = x; xx <= x1; ++xx) grid[(size_t)zz * b.w + xx] = -1;
                int pa[3], pc[3];
                SchemWorld(b, rot, lo, SchemCell{x, y, z, k}, pa);
                SchemWorld(b, rot, lo, SchemCell{x1, y, z1, k}, pc);
                out.push_back(x == x1 && z == z1 ? "setblock " + P(pa[0], pa[1], pa[2]) + " " + names[(size_t)k]
                                                 : "fill " + P(pa[0], pa[1], pa[2]) + " " + P(pc[0], pc[1], pc[2]) + " " + names[(size_t)k]);
            }
    }
    std::stable_sort(after.begin(), after.end(), [&](int l, int r) {
        const SchemCell &a = b.cells[(size_t)l], &c = b.cells[(size_t)r];
        if (a.z != c.z) return a.z < c.z;
        if (a.x != c.x) return a.x < c.x;
        return a.y < c.y;
    });
    for (int i : after) {
        const SchemCell& c = b.cells[(size_t)i];
        int pa[3];
        SchemWorld(b, rot, lo, c, pa);
        out.push_back("setblock " + P(pa[0], pa[1], pa[2]) + " " + names[(size_t)c.block]);
    }
    return out;
}

void SchemTrack(uintptr_t actor) {
    int pick, rot;
    {
        std::lock_guard<std::mutex> l(schemLock);
        pick = schemPick;
        rot = schemRot;
    }
    if (pick < 0) return;
    BuildList list = Builds();
    if (pick >= (int)list->size()) return;
    int hit[3], face = -1;
    if (!Ray(actor, 64.0f, hit, face)) return;
    int w, d;
    SchemSize((*list)[(size_t)pick], rot, w, d);
    std::lock_guard<std::mutex> l(schemLock);
    if (schemPick != pick || schemRot != rot || schemLocked) return;
    schemLo[0] = hit[0] - w / 2;
    schemLo[1] = hit[1] + 1;
    schemLo[2] = hit[2] - d / 2;
    schemDim = curDim.load();
    schemHas = true;
}

#include "game/schemwork.inl"

void MarkCorner(uintptr_t actor) {
    int hit[3], face = -1;
    if (int c = wantCorner.exchange(0)) {
        if (Ray(actor, 256.0f, hit, face)) {
            {
                std::lock_guard<std::mutex> l(boxLock);
                std::memcpy(corner[c - 1], hit, sizeof(hit));
                hasCorner[c - 1] = true;
            }
            Note("Corner " + std::to_string(c) + " set to " + P(hit[0], hit[1], hit[2]));
        } else {
            Note("Look at a block first");
        }
    }
}

void Requests(uintptr_t actor) {
    int hit[3], face = -1;
    if (wantTp.exchange(false)) {
        if (Ray(actor, 256.0f, hit, face)) {
            int at[3] = {hit[0], hit[1] + 1, hit[2]};
            bool ok = false;
            for (int up = 0; up < 3 && !ok; ++up)
                if (Stand(hit[0], hit[1] + 1 + up, hit[2])) {
                    at[1] = hit[1] + 1 + up;
                    ok = true;
                }
            if (!ok && face >= 0) {
                int n[3] = {hit[0], hit[1], hit[2]};
                Side(face, n);
                for (int down : {0, 1}) {
                    if (ok || !Stand(n[0], n[1] - down, n[2])) continue;
                    at[0] = n[0];
                    at[1] = n[1] - down;
                    at[2] = n[2];
                    ok = true;
                }
            }
            if (ok) {
                char t[96];
                std::snprintf(t, sizeof(t), "tp @s %.1f %d %.1f", at[0] + 0.5, at[1], at[2] + 0.5);
                Queue(t);
            } else {
                Note("There is no room to stand there");
            }
        } else {
            Note("No block in sight to teleport to");
        }
    }
    if (wantFarBreak.exchange(false) && Ray(actor, 160.0f, hit, face)) Queue("setblock " + P(hit[0], hit[1], hit[2]) + " air destroy");
    if (wantFarPlace.exchange(false) && !heldBlock.empty() && Ray(actor, 160.0f, hit, face) && face >= 0) {
        Side(face, hit);
        Queue("setblock " + P(hit[0], hit[1], hit[2]) + " " + heldBlock + " keep");
    }
    if (wantPaste.exchange(false) && posOk) {
        int at[3] = {(int)std::floor(pos[0]), (int)std::floor(pos[1]), (int)std::floor(pos[2])};
        if (Ray(actor, 160.0f, hit, face)) {
            at[0] = hit[0];
            at[1] = hit[1] + 1;
            at[2] = hit[2];
        }
        int size[3];
        {
            std::lock_guard<std::mutex> l(boxLock);
            std::memcpy(size, copySize, sizeof(size));
        }
        int hi[3] = {at[0] + size[0] - 1, at[1] + size[1] - 1, at[2] + size[2] - 1};
        SaveUndo(at, hi);
        Queue("structure load fathom_copy " + P(at[0], at[1], at[2]));
        Note("Pasted at " + P(at[0], at[1], at[2]));
    }
}

void Frame(uintptr_t actor) {
    uint64_t now = Now();
    if (now - nameAt > 2000) {
        nameAt = now;
        std::string n = NameTag(actor);
        std::lock_guard<std::mutex> l(nameLock);
        myName = n;
    }
    {
        std::lock_guard<std::mutex> l(snapLock);
        posOk = snap.hasPos;
        pos[0] = snap.px;
        pos[1] = snap.py;
        pos[2] = snap.pz;
    }
    bs = getBlock = 0;
    uintptr_t dim = Val<uintptr_t>(actor + 0x1f0), ctrl = Val<uintptr_t>(actor + 0x1f8);
    if (dim && ctrl && Val<int32_t>(ctrl + 8) > 0) {
        uintptr_t dvt = Val<uintptr_t>(dim);
        uintptr_t bsFn = dvt ? Val<uintptr_t>(dvt + 0x68) : 0;
        if (blocks::InImage(bsFn)) {
            bs = blocks::CallChunk(bsFn, dim, nullptr);
            uintptr_t vt = bs ? Val<uintptr_t>(bs) : 0;
            getBlock = vt ? Val<uintptr_t>(vt + 0x10) : 0;
            if (!blocks::InImage(getBlock)) bs = getBlock = 0;
        }
    }
    static uintptr_t seenBs = 0;
    if (bs != seenBs) {
        seenBs = bs;
        solidOf.clear();
        badOf.clear();
        openOf.clear();
        factsOf.clear();
        judged.clear();
        int16_t hy[2] = {};
        if (bs && mem::Read(bs + 0x38, hy, sizeof(hy))) {
            uintptr_t a = BlockAt(0, hy[0] + 16, 0);
            if (a && BlockName(a) == "minecraft:air") seethru::air = a;
        }
    }
    seethru::Tick();
    curDim = bs ? DimOf() : -1;
    {
        float b[6];
        uintptr_t bx = ecs::Of(ecs::Storage(Val<uintptr_t>(actor + 0x10), kAabb), Val<uint32_t>(actor + 0x18), 32);
        bool ok = bx && mem::Read(bx, b, sizeof(b)) && Finite(b, 6);
        std::lock_guard<std::mutex> g(landLock);
        feetOk = ok;
        if (ok) {
            feet[0] = (b[0] + b[3]) * 0.5f;
            feet[1] = b[1] + 0.05f;
            feet[2] = (b[2] + b[5]) * 0.5f;
        }
    }
    static uintptr_t heldPtr = 0;
    static std::string heldName;
    heldBlock.clear();
    if (uintptr_t st = Carried(actor)) {
        uintptr_t b = Val<uintptr_t>(st + 0x18);
        if (b && Val<uint8_t>(st + 0x22) > 0) {
            if (b != heldPtr) {
                heldPtr = b;
                heldName = BlockName(b);
            }
            if (!heldName.empty() && heldName != "minecraft:air") heldBlock = heldName;
        }
    }
    holdingBlock = !heldBlock.empty();
    {
        std::lock_guard<std::mutex> l(heldLock);
        if (heldShared != heldBlock) heldShared = heldBlock;
    }
    bool live = Gameplay();
    lookKind = combat::LookType();
    uintptr_t gm = Val<uintptr_t>(actor + 0xae0);
    uintptr_t gvt = gm ? Val<uintptr_t>(gm) : 0;
    bool gmOk = gvt && (gvt == base + kGameModeVt[0] || gvt == base + kGameModeVt[1]);
    if (gmOk && live && bs && fastPlaceOn.load()) FastPlace(gm, now);
    ToolTick(actor, live);
    if (gmOk && live) Breaking(gm);
    if (gmOk && live && scaffoldOn.load() && bs) Scaffold(actor, gm);
    if (bs) {
        MarkCorner(actor);
        SchemTick(actor, gmOk ? gm : 0, live);
    } else {
        easyHas = false;
        easyHold = false;
    }
    if (!ownWorld.load()) {
        wantBrush = wantTp = wantFarBreak = wantFarPlace = wantPaste = false;
        airHas = airHold = false;
        creative = -1;
        brushHold = false;
        stroking = false;
        return;
    }
    if (bs) Requests(actor);
    if (bs) LandTick();
    if (bs) BrushTick(actor, live);
    else stroking = false;
    {
        int hit[3], face = -1;
        bool has = false;
        if (infReachOn.load() && reachShow.load() && live && bs && combat::LookType() == 3 && Ray(actor, 160.0f, hit, face)) {
            has = true;
        }
        std::lock_guard<std::mutex> g(reachLock);
        reachHas = has;
        if (has) std::memcpy(reachHit, hit, sizeof(hit));
    }
    AirPlace(actor, gmOk ? gm : 0, live, now);
    if (live) Nuke(now);
}

int UseMode() {
    if (!Gameplay()) return 0;
    if (schemEasy.load() && easyHas.load()) return 1;
    if (!ownWorld.load()) return 0;
    if (brushOn.load()) return 2;
    if (airPlaceOn.load() && airHas.load()) return 3;
    if (holdingBlock.load() && infReachOn.load() && lookKind.load() == 3) return 4;
    return 0;
}

bool UseDown() {
    switch (UseMode()) {
    case 1: easyHold = true; break;
    case 2:
        brushKey = keyUse.load();
        brushHold = true;
        break;
    case 3:
        airAt = 0;
        airHold = true;
        break;
    case 4: wantFarPlace = true; break;
    default: return false;
    }
    swallowRight = true;
    return true;
}

bool UseUp() {
    brushHold = easyHold = airHold = false;
    return swallowRight.exchange(false);
}

bool OnButton(char button, char data) {
    if (menuOpen.load() && menuFocused.load()) return false;
    bool use = button == btnUse.load(), alt = !use && button == 2 && btnAttack.load() != 2;
    static bool altDown = false;
    if (use && !data && UseUp()) return true;
    if (alt && !data && altDown) {
        altDown = false;
        brushHold = false;
        return true;
    }
    if (button == 3 && !data && swallowMiddle.exchange(false)) return true;
    if (!data || !Gameplay()) return false;
    if (use && UseDown()) return true;
    if (button == 3 && schemEasy.load() && easyHas.load()) {
        wantPickBlock = true;
        swallowMiddle = true;
        return true;
    }
    if (!ownWorld.load()) return false;
    if (button == 3 && tpClickOn.load()) {
        wantTp = true;
        swallowMiddle = true;
        return true;
    }
    if (alt && brushOn.load()) {
        altDown = true;
        brushKey = VK_RBUTTON;
        brushHold = true;
        return true;
    }
    if (button == btnAttack.load() && infReachOn.load() && lookKind.load() == 3) wantFarBreak = true;
    return false;
}

}

namespace cmd {

struct Place {
    const char* id;
    const char* name;
    bool nether;
};

const Place kPlaces[] = {{"village", "village", false},           {"mansion", "woodland mansion", false},
                         {"stronghold", "stronghold", false},     {"monument", "ocean monument", false},
                         {"ancient_city", "ancient city", false}, {"trial_chambers", "trial chambers", false},
                         {"fortress", "Nether fortress", true},   {"bastion_remnant", "bastion", true},
                         {"end_city", "End city", false}};

void Arrive(int x, int z, bool nether) {
    std::string xz = std::to_string(x) + " " + std::to_string(z);
    tools::Queue("effect @s resistance 30 255 true");
    tools::Queue("tp @s " + std::to_string(x) + " " + std::to_string(nether ? 129 : 260) + " " + std::to_string(z));
    int d = tools::curDim.load();
    tools::LandAt(x, z, d >= 0 ? d : (nether ? 1 : 0), "spreadplayers " + xz + " 0 1 @s" + std::string(nether ? " 110" : ""));
}

void Finish(const Job& j, uintptr_t level) {
    switch (j.kind) {
    case Locate: {
        capGot = false;
        capturing = true;
        int r = Run(level, j.text, false);
        if (!capGot && r != 1) {
            std::string alt = j.text;
            size_t at = alt.rfind(' ');
            if (at != std::string::npos) {
                alt.insert(at + 1, "minecraft:");
                r = Run(level, alt, false);
            }
        }
        capturing = false;
        const Place& pl = kPlaces[std::clamp(j.tag, 0, (int)std::size(kPlaces) - 1)];
        if (capGot) {
            Note("Going to the nearest " + std::string(pl.name) + " at " + std::to_string(capPos[0]) + ", " + std::to_string(capPos[2]));
            Arrive(capPos[0], capPos[2], pl.nether);
        } else {
            Note(std::string("No ") + pl.name + " found near you" + (pl.nether ? ". Go to the Nether first" : ""));
        }
        return;
    }
    case UndoSave:
        undoOk = Run(level, j.text, true) == 1;
        return;
    case CopySave: {
        bool ok = Run(level, j.text, true) == 1;
        copyOk = ok;
        Note(ok ? "Copied" : "Copy failed: the box can be at most 64 x 384 x 64 blocks");
        return;
    }
    case Dupe: {
        uintptr_t player = ServerPlayerActor();
        int r = player ? DupeRaw(player) : -2;
        LOG("item duper: %d", r);
        Note(r == 1 ? "Copied the stack you hold" : (r == 0 ? "Hold an item first" : "ItemDuper could not find your player"));
        return;
    }
    case Spawn: {
        uintptr_t player = ServerPlayerActor();
        int r = player && PlayerOk(player) ? SpawnRaw(player, j.text.data(), j.text.size(), std::clamp(j.tag, 1, 640)) : -3;
        if (r > 0) return;
        LOG("spawn items: %d", r);
        Note(r == -2 ? j.label + " is not an item in this version" : "Could not drop " + j.label);
        return;
    }
    case ModeTest:
        tools::creative = Run(level, j.text, true) == 1 ? 1 : 0;
        return;
    case SchemPut: {
        std::string me = tools::Me();
        if (me.empty()) return;
        std::string count = std::to_string(j.tag);
        bool took = j.tag > 0 && !j.label.empty();
        if (took && Run(level, "clear " + me + " " + j.label + " -1 " + count, true) != 1) return;
        bool ok = false;
        size_t n = 0;
        for (size_t a = 0; a < j.text.size(); ++n) {
            size_t e = j.text.find('\n', a);
            if (e == std::string::npos) e = j.text.size();
            bool done = Run(level, j.text.substr(a, e - a), true) == 1;
            if (!n) ok = done;
            a = e + 1;
        }
        if (took && !ok) Run(level, "give " + me + " " + j.label + " " + count, true);
        else if (took && j.label.size() > 7 && j.label.compare(j.label.size() - 7, 7, "_bucket") == 0) Run(level, "give " + me + " minecraft:bucket 1", true);
        return;
    }
    default: {
        int r = Run(level, j.text, true);
        if (r != 1 && !j.label.empty()) Note(j.label);
        return;
    }
    }
}

}

namespace net {
void Left();
}

void KeptCheckClear();
extern std::atomic<uint64_t> keptCheckAt;

void WorldLeft() {
    net::Left();
    if (keptCheckAt.load()) KeptCheckClear();
    serverReg = 0;
    cmd::Clear();
    cmd::undoOk = cmd::copyOk = false;
    {
        std::lock_guard<std::mutex> l(tools::schemLock);
        if (tools::schemLocked) tools::schemPick = -1;
        tools::schemHas = tools::schemLocked = false;
    }
    tools::schemMark = false;
    tools::airHas = false;
    tools::creative = -1;
    {
        std::lock_guard<std::mutex> l(tools::brushLock);
        tools::strokes.clear();
    }
    {
        std::lock_guard<std::mutex> l(tools::landLock);
        tools::land.on = false;
    }
    std::lock_guard<std::mutex> l(tools::boxLock);
    tools::hasCorner[0] = tools::hasCorner[1] = false;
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

namespace net {

constexpr uintptr_t kPaipVtable = 0x10429f80, kPaipFree = 0x35c21a0, kPaipSent = 0x35b3a4f;
constexpr uintptr_t kCiUser = 0x79673d0, kCiPlatform = 0x7965700, kCiSender = 0x79720d0;
constexpr size_t kPaipSize = 0xe8;
constexpr uint64_t kBlinkMax = 3000;
constexpr size_t kBlinkCap = 60;
constexpr size_t kSpamMax = 256;

using SendFn = void(__fastcall*)(uintptr_t, uintptr_t);
using PaipFn = void(__fastcall*)(uintptr_t);
using HandleFn = void(__fastcall*)(uintptr_t, uintptr_t, uintptr_t);

std::atomic<bool> blinkOn{false}, spamOn{false}, managedChat{false}, stopping{false};
std::atomic<bool> blinkBlocked{false}, spamBlocked{false};
std::atomic<float> spamDelay{5.0f};
std::mutex textLock, heldLock;
std::string spamText;
std::vector<std::pair<uint8_t*, uint64_t>> held;
uintptr_t heldLp = 0, heldSender = 0;
void** sendSlot = nullptr;
SendFn oSend = nullptr;
PaipFn oPaip = nullptr;
HandleFn oText = nullptr, oStart = nullptr;
thread_local bool inPaip = false;
uint64_t spamAt = 0;
bool slotFailed = false;
const std::string kNoText;

std::string SpamProblem(const std::string& t) {
    if (t.find_first_not_of(" \t") == std::string::npos) return "Type a message first";
    if (t.size() > kSpamMax) return "The message is too long: at most 256 letters";
    if (t[t.find_first_not_of(" \t")] == '/') return "Chat spammer sends chat, not commands";
    for (char c : t)
        if ((unsigned char)c < 32) return "The message can't have line breaks";
    return {};
}

std::vector<std::pair<uint8_t*, uint64_t>> TakeHeld() {
    std::vector<std::pair<uint8_t*, uint64_t>> out;
    std::lock_guard<std::mutex> l(heldLock);
    out.swap(held);
    return out;
}

void FreeHeld(uint8_t* b) {
    __try {
        ((void(__fastcall*)(void*, int))Val<uintptr_t>(Val<uintptr_t>((uintptr_t)b)))(b, 0);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }
    _aligned_free(b);
}

bool SendNow(uintptr_t sender, uintptr_t pkt) {
    __try {
        oSend(sender, pkt);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

void Drop() {
    for (auto& h : TakeHeld()) FreeHeld(h.first);
}

void Flush(uintptr_t sender) {
    for (auto& h : TakeHeld()) {
        if (sender && oSend) SendNow(sender, (uintptr_t)h.first);
        FreeHeld(h.first);
    }
}

void __fastcall hkSend(uintptr_t sender, uintptr_t pkt) {
    HookGuard hg;
    if (inPaip && (uintptr_t)_ReturnAddress() == base + kPaipSent && Val<uintptr_t>(pkt) == base + kPaipVtable) {
        if (uint8_t* b = (uint8_t*)_aligned_malloc(kPaipSize, 16)) {
            std::memcpy(b, (void*)pkt, kPaipSize);
            std::memset((void*)(pkt + 0xb0), 0, 0x28);
            std::lock_guard<std::mutex> l(heldLock);
            held.push_back({b, Now()});
            return;
        }
    }
    oSend(sender, pkt);
}

bool InstallSend(uintptr_t sender) {
    uintptr_t vt = Val<uintptr_t>(sender);
    if (sendSlot) return vt + 0x10 == (uintptr_t)sendSlot;
    if (slotFailed) return false;
    uintptr_t fn = vt ? Val<uintptr_t>(vt + 0x10) : 0;
    bool ok = vt >= base && vt < base + imageSize && fn >= base && fn < base + imageSize && Val<uintptr_t>(base + kPaipVtable) == base + kPaipFree;
    if (!ok || !SwapSlot((void**)(vt + 0x10), (void*)&hkSend, (void**)&oSend)) {
        slotFailed = true;
        LOG("blink: packet sender not usable");
        return false;
    }
    sendSlot = (void**)(vt + 0x10);
    return true;
}

int spamWhy = -1;
int spamSent = 0;

void StopSpam(const char* why) {
    spamBlocked = true;
    if (spamOn.exchange(false)) {
        LOG("chat spammer: %s (sent %d)", why, spamSent);
        Note(why);
    }
}

void SpamWait(int why, const char* text) {
    if (spamWhy == why) return;
    spamWhy = why;
    LOG("chat spammer: waiting, %s", text);
}

void StopBlink(const char* why) {
    blinkBlocked = true;
    if (blinkOn.exchange(false)) Note(why);
}

void FreeGameString(uint8_t* s) {
    uint64_t cap = *(uint64_t*)(s + 0x18);
    if (cap >= 16) ShapeFree(*(uintptr_t*)s, (size_t)cap + 1);
}

int ChatRaw(uintptr_t ci, uintptr_t lp, const std::string& text) {
    alignas(16) uint8_t pkt[0x100] = {};
    alignas(8) uint8_t plat[32] = {};
    alignas(8) uint8_t filtered[0x28] = {};
    __try {
        uintptr_t ref = ((uintptr_t(__fastcall*)(uintptr_t))cmd::SlotFn(ci, 153))(ci);
        uintptr_t user = ref ? Val<uintptr_t>(ref) : 0;
        const void* xuid = &kNoText;
        if (user && !((bool(__fastcall*)(uintptr_t))cmd::SlotFn(user, 3))(user)) {
            const void* x = ((const void*(__fastcall*)(uintptr_t, int))cmd::SlotFn(user, 21))(user, 1);
            if (x) xuid = x;
        }
        ((void*(__fastcall*)(uintptr_t, void*))cmd::SlotFn(ci, 119))(ci, plat);
        ((void*(__fastcall*)(void*, const void*, const void*, void*, const void*, const void*))(base + 0x607e100))(
            pkt, (const void*)(lp + 0xc00), &text, filtered, xuid, plat);
        FreeGameString(plat);
        uintptr_t sender = ((uintptr_t(__fastcall*)(uintptr_t))cmd::SlotFn(ci, 264))(ci);
        if (sender) ((SendFn)cmd::SlotFn(sender, 2))(sender, (uintptr_t)pkt);
        ((void(__fastcall*)(void*, int))Val<uintptr_t>(*(uintptr_t*)pkt))(pkt, 0);
        return sender ? 1 : -2;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return -1;
    }
}

constexpr uintptr_t kModelVtable = 0x10311cf0;
constexpr size_t kModelSize = 0x1b0;
using ModelFn = uintptr_t(__fastcall*)(uintptr_t, uintptr_t);
ModelFn oModel = nullptr;
std::mutex modelLock;
alignas(16) uint8_t model[kModelSize] = {};
alignas(16) uint8_t modelUse[kModelSize] = {};
bool modelHas = false;
std::atomic<uintptr_t> startMcc{0};

template <class T>
T& Part(uint8_t* m, size_t at) {
    return *(T*)(m + at);
}

void ModelTake(uintptr_t m) {
    __try {
        if (*(uintptr_t*)m != base + kModelVtable || !*(uintptr_t*)(m + 0x58)) return;
        bool same = modelHas;
        for (size_t at : {(size_t)0x48, (size_t)0x50, (size_t)0x58, (size_t)0x198, (size_t)0x1a0, (size_t)0x1a8})
            same = same && *(uintptr_t*)(m + at) == Part<uintptr_t>(model, at);
        if (same) return;
        for (size_t at : {(size_t)0x50, (size_t)0x1a0})
            if (uintptr_t rc = *(uintptr_t*)(m + at)) _InterlockedIncrement((volatile long*)(rc + 8));
        std::memcpy(model, (const void*)m, kModelSize);
        modelHas = true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        modelHas = false;
    }
}

uintptr_t __fastcall hkModel(uintptr_t m, uintptr_t args) {
    HookGuard hg;
    uintptr_t r = oModel(m, args);
    if (active.load()) {
        std::lock_guard<std::mutex> l(modelLock);
        bool had = modelHas;
        ModelTake(m);
        if (modelHas && !had) LOG("chat: the chat box was found");
    }
    return r;
}

bool ModelReady(uintptr_t ci) {
    std::lock_guard<std::mutex> l(modelLock);
    if (!modelHas || !targets[tChatBox].ok || Part<uintptr_t>(model, 0x58) != ci) return false;
    uintptr_t alive = Part<uintptr_t>(model, 0x48), alive2 = Part<uintptr_t>(model, 0x198), mcc = Part<uintptr_t>(model, 0x1a8);
    if (!alive || !Val<uint8_t>(alive)) return false;
    if (managedChat.load() && mcc != startMcc.load()) return false;
    if (mcc && (!alive2 || !Val<uint8_t>(alive2))) return false;
    std::memcpy(modelUse, model, kModelSize);
    return true;
}

int BoxRaw(const std::string* text) {
    __try {
        ((void(__fastcall*)(uintptr_t, const std::string*))targets[tChatBox].addr)((uintptr_t)modelUse, text);
        return 1;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return -1;
    }
}

void SpamTick(uintptr_t lp, uint64_t now) {
    if (!spamOn.load() || spamBlocked.load() || stopping.load()) {
        spamAt = 0;
        spamWhy = -1;
        spamSent = 0;
        return;
    }
    if (spamWhy < 0) {
        spamWhy = 0;
        LOG("chat spammer: on, every %.0f s", std::max(3.0f, spamDelay.load()));
    }
    std::string text;
    {
        std::lock_guard<std::mutex> l(textLock);
        text = spamText;
    }
    std::string bad = SpamProblem(text);
    if (!bad.empty()) return StopSpam(("Chat spammer stopped: " + bad).c_str());
    uint64_t wait = (uint64_t)(std::max(3.0f, spamDelay.load()) * 1000.0f);
    if (spamAt && now - spamAt < wait) return;
    uintptr_t ci = clientCi.load();
    if (!ci) return SpamWait(1, "the game screen was not found yet");
    uintptr_t line = Val<uintptr_t>(ci + 0x200);
    if (!line || line != Val<uintptr_t>(lp + 0x838)) return SpamWait(2, "the connection was not found yet");
    if (mem::Str(lp + 0xc00).empty()) return SpamWait(3, "your name was not found yet");
    bool box = ModelReady(ci);
    if (!box && managedChat.load()) {
        if (!targets[tChatBox].ok || !targets[tChatModel].hooked) return StopSpam("Chat spammer can't send in this version");
        if (spamWhy != 4) Note("Open the chat once and close it again, then Chat spammer starts");
        return SpamWait(4, "the chat has to be opened once");
    }
    if (!box && (!targets[tChatMake].ok || !cmd::SlotIs(ci, 153, kCiUser) || !cmd::SlotIs(ci, 119, kCiPlatform) || !cmd::SlotIs(ci, 264, kCiSender)))
        return StopSpam("Chat spammer can't send in this version");
    spamAt = now;
    int r = box ? BoxRaw(&text) : ChatRaw(ci, lp, text);
    if (r != 1) {
        LOG("chat spammer: send failed %d", r);
        StopSpam("Chat spammer could not send");
        return;
    }
    if (spamSent++ == 0 || spamSent % 20 == 0) LOG("chat spammer: sent %d", spamSent);
    spamWhy = 0;
}

std::string Plain(const std::string& s) {
    std::string out;
    for (size_t i = 0; i < s.size(); ++i) {
        unsigned char c = (unsigned char)s[i];
        if (c == 0xc2 && i + 2 < s.size() && (unsigned char)s[i + 1] == 0xa7) {
            i += 2;
            continue;
        }
        out += (char)std::tolower(c);
    }
    return out;
}

bool Warns(std::string s, const std::string& mine, const std::string& name) {
    for (const std::string* cut : {&mine, &name})
        if (cut->size() >= 4)
            for (size_t at = s.find(*cut); at != std::string::npos; at = s.find(*cut, at)) s.erase(at, cut->size());
    static const char* kWords[] = {"mute", "spam", "slow down", "too fast", "too quick", "wait", "cooldown", "cool down", "flood", "repeat",
                                   "warn", "kick", "chat is disabled", "chat is off", "can't chat", "cannot chat", "not allowed to chat"};
    for (const char* w : kWords)
        if (s.find(w) != std::string::npos) return true;
    return false;
}

void CheckText(uintptr_t p) {
    uint8_t idx = Val<uint8_t>(p + 0xe8, 0xff), type = Val<uint8_t>(p + 0xa0);
    if (idx > 2) return;
    if (idx == 1 && type == 1 && !mem::Str(p + 0xa8, 512).empty()) return;
    std::vector<std::string> parts{mem::Str(p + (idx == 1 ? 0xc8 : 0xa8), 4096)};
    if (idx == 2) {
        uintptr_t b = Val<uintptr_t>(p + 0xc8), e = Val<uintptr_t>(p + 0xd0);
        for (int i = 0; b && b < e && i < 16; b += 0x20, ++i) parts.push_back(mem::Str(b, 1024));
    }
    std::string mine, name;
    {
        std::lock_guard<std::mutex> l(textLock);
        mine = Plain(spamText);
    }
    {
        std::lock_guard<std::mutex> l(tools::nameLock);
        name = Plain(tools::myName);
    }
    for (const std::string& part : parts)
        if (!part.empty() && Warns(Plain(part), mine, name)) {
            LOG("chat spammer: stopped by a server message");
            return StopSpam("Chat spammer stopped: the server warned you");
        }
}

void __fastcall hkText(uintptr_t h, uintptr_t id, uintptr_t p) {
    HookGuard hg;
    if (active.load() && spamOn.load()) CheckText(p);
    oText(h, id, p);
}

void __fastcall hkStart(uintptr_t h, uintptr_t id, uintptr_t p) {
    HookGuard hg;
    oStart(h, id, p);
    uintptr_t mcc = Val<uintptr_t>(h + 0x2b8);
    bool on = mcc && Val<uint8_t>(mcc + 0x200) == 1;
    startMcc = on ? mcc : 0;
    managedChat = on;
    if (on) LOG("this world uses signed chat");
}

void __fastcall hkPaip(uintptr_t lp) {
    HookGuard hg;
    if (!active.load()) return oPaip(lp);
    uintptr_t sender = Val<uintptr_t>(lp + 0x838);
    uint64_t now = Now();
    if (lp != heldLp || sender != heldSender) {
        Drop();
        heldLp = lp;
        heldSender = sender;
    }
    bool want = blinkOn.load() && !blinkBlocked.load() && !stopping.load() && sender;
    size_t n = 0;
    uint64_t first = 0;
    {
        std::lock_guard<std::mutex> l(heldLock);
        n = held.size();
        if (n) first = held.front().second;
    }
    if (want && n && (now - first >= kBlinkMax || n >= kBlinkCap)) {
        want = false;
        StopBlink("Blink let go after 3 seconds: others see you where you are now");
    }
    if (!want && n) Flush(sender);
    if (want && !InstallSend(sender)) {
        want = false;
        StopBlink("Blink can't work in this version");
    }
    SpamTick(lp, now);
    inPaip = want;
    oPaip(lp);
    inPaip = false;
}

void Left() {
    managedChat = false;
    startMcc = 0;
    spamAt = 0;
    if (spamOn.load()) StopSpam("Chat spammer stopped: you left the world");
    if (blinkOn.load()) StopBlink("Blink is off: you left the world");
    Drop();
}

void Stop() {
    stopping = true;
    spamOn = blinkOn = false;
    for (int i = 0; i < 30; ++i) {
        {
            std::lock_guard<std::mutex> l(heldLock);
            if (held.empty()) break;
        }
        Sleep(10);
    }
    if (sendSlot && *sendSlot == (void*)&hkSend) SwapSlot(sendSlot, (void*)oSend, nullptr);
    sendSlot = nullptr;
}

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

void ReadKeys(bool again = false) {
    static fs::file_time_type seen{};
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
    if (again && (best.empty() || bestTime == seen)) return;
    seen = bestTime;
    int use0 = -98, use1 = -98, hit0 = -99, hit1 = -99;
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
            else if (k == "keyboard_type_0_key.use") use0 = v;
            else if (k == "keyboard_type_1_key.use") use1 = v;
            else if (k == "keyboard_type_0_key.attack") hit0 = v;
            else if (k == "keyboard_type_1_key.attack") hit1 = v;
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
    MapButton(full ? use1 : use0, keyUse, btnUse);
    MapButton(full ? hit1 : hit0, keyAttack, btnAttack);
    LOG("keys: sprint %d, forward %d, back %d, left %d, right %d, jump %d, sneak %d, place %d (button %d), attack %d (button %d)", sprintKey, forwardKey,
        keyBack, keyLeft, keyRight, keyJump, keySneak, keyUse.load(), btnUse.load(), keyAttack.load(), btnAttack.load());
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
core::Feature* fXrayOpacity = nullptr;
core::Feature* fXraySee = nullptr;
core::Feature *fReachShow = nullptr, *fPerf = nullptr, *fPerfChunks = nullptr, *fBrushRate = nullptr, *fBrushHeld = nullptr;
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
core::Feature *fAura = nullptr, *fAuraRange = nullptr, *fAuraSpeed = nullptr, *fTrigger = nullptr, *fAim = nullptr, *fAimStrength = nullptr;
core::Feature *fClicker = nullptr, *fClickerSpeed = nullptr, *fTPlayers = nullptr, *fTMonsters = nullptr, *fTAnimals = nullptr, *fTSkip = nullptr;
core::Feature *fSchemEasy = nullptr, *fSchemAuto = nullptr, *fSchemSpeed = nullptr, *fSchemCheck = nullptr, *fSchemHud = nullptr, *fSchemStep = nullptr;
core::Feature *fScaffold = nullptr, *fAirPlace = nullptr, *fFastPlace = nullptr, *fFastBreak = nullptr, *fFastBreakSpeed = nullptr,
              *fInsta = nullptr, *fNuker = nullptr, *fNukerRange = nullptr, *fInfReach = nullptr, *fAutoTool = nullptr, *fPhase = nullptr,
              *fWorldEdit = nullptr, *fBrush = nullptr, *fBrushSize = nullptr, *fTpClick = nullptr;
core::Feature *fSchemOpacity = nullptr, *fSchemLayer = nullptr;
core::Feature *fSteal = nullptr, *fArmor = nullptr;
core::Feature *fBlink = nullptr, *fSpam = nullptr, *fSpamMsg = nullptr, *fSpamDelay = nullptr;
core::Feature *fReach = nullptr, *fReachDist = nullptr, *fHitbox = nullptr, *fHitboxSize = nullptr, *fCrit = nullptr, *fVelocity = nullptr,
              *fVelocityKb = nullptr, *fCritLow = nullptr, *fTrigSpeed = nullptr, *fHitboxShow = nullptr;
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

std::vector<std::string> fromFileIds;
std::wstring keptCheck;
std::atomic<uint64_t> keptCheckAt{0};
std::atomic<bool> unloading{false};
std::mutex keptLock;
std::vector<std::string> keptIds;

void KeptCheckWrite(const std::vector<std::string>& ids) {
    if (keptCheck.empty() || ids.empty()) return;
    std::lock_guard<std::mutex> l(keptLock);
    for (const std::string& id : ids)
        if (std::find(keptIds.begin(), keptIds.end(), id) == keptIds.end()) keptIds.push_back(id);
    std::ofstream o(fs::path(keptCheck), std::ios::binary | std::ios::trunc);
    for (const std::string& id : keptIds) o << id << "\n";
    keptCheckAt = Now();
}

void KeptCheckClear() {
    std::lock_guard<std::mutex> l(keptLock);
    keptCheckAt = 0;
    keptIds.clear();
    if (!keptCheck.empty()) DeleteFileW(keptCheck.c_str());
}

std::vector<std::string> KeptCheckTake() {
    std::vector<std::string> ids;
    if (keptCheck.empty()) return ids;
    std::ifstream in(fs::path(keptCheck), std::ios::binary);
    if (!in) return ids;
    for (std::string line; std::getline(in, line);) {
        while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) line.pop_back();
        if (!line.empty()) ids.push_back(line);
    }
    in.close();
    DeleteFileW(keptCheck.c_str());
    return ids;
}

void Restore(core::Model& m) {
    int n = 0;
    std::vector<std::string> waiting, back;
    for (const std::string& id : remembered)
        if (core::Feature* f = m.find(id)) {
            bool was = f->on;
            core::SetFeature(m, *f, true);
            if (!was && f->on) {
                ++n;
                back.push_back(id);
            } else if (!f->on && !f->building) waiting.push_back(id);
        }
    remembered.swap(waiting);
    std::vector<std::pair<std::string, float>> waitingValues;
    for (const auto& [id, v] : rememberedValues)
        if (core::Feature* f = m.find(id)) {
            if (f->building) continue;
            if (!f->available || !m.cheatsAllowed()) {
                waitingValues.push_back({id, v});
                continue;
            }
            if (f->value != v) {
                ++n;
                back.push_back(id);
            }
            core::SetValue(m, *f, v);
        }
    rememberedValues.swap(waitingValues);
    if (!n) return;
    std::vector<std::string> mark;
    for (const std::string& id : back) {
        auto at = std::find(fromFileIds.begin(), fromFileIds.end(), id);
        if (at == fromFileIds.end()) continue;
        mark.push_back(id);
        fromFileIds.erase(at);
    }
    KeptCheckWrite(mark);
    Note(std::to_string(n) + (n == 1 ? " module" : " modules") + (mark.empty() ? "" : " from last time") + (n == 1 ? " is back on" : " are back on"));
}

void KeepLoad(core::Model& m) {
    std::vector<std::string> crashed = KeptCheckTake();
    core::Model saved = m;
    if (!core::RestoreMods(saved)) return;
    int n = 0, skipped = 0;
    std::string skippedNames;
    for (size_t i = 0; i < m.features.size() && i < saved.features.size(); ++i) {
        core::Feature& f = m.features[i];
        const core::Feature& s = saved.features[i];
        if (f.id != s.id || f.building) continue;
        if (f.counts && std::find(crashed.begin(), crashed.end(), f.id) != crashed.end() &&
            ((f.kind == core::Kind::Toggle && s.on && !f.on) || (f.kind == core::Kind::Slider && std::fabs(s.value - f.value) > 0.0001f))) {
            ++skipped;
            if (!skippedNames.empty()) skippedNames += ", ";
            skippedNames += f.label;
            continue;
        }
        if (f.kind == core::Kind::Toggle && f.counts && s.on && !f.on) {
            if (std::find(remembered.begin(), remembered.end(), f.id) == remembered.end()) remembered.push_back(f.id);
            fromFileIds.push_back(f.id);
            ++n;
        } else if (f.kind == core::Kind::Slider && std::fabs(s.value - f.value) > 0.0001f) {
            if (f.counts) {
                rememberedValues.push_back({f.id, s.value});
                fromFileIds.push_back(f.id);
                ++n;
            } else {
                f.value = s.value;
                if (f.apply) f.apply(f);
            }
        }
    }
    LOG("settings: %d modules from last time come back on in a world where they can run", n);
    if (skipped) {
        LOG("settings: the game closed right after these came back on last time, so they stay off: %s", skippedNames.c_str());
        Note("The game closed right after your saved modules came back on last time, so these stay off: " + skippedNames);
    }
}

bool wasUnselected = false;
unsigned seenClears = 0;

void KeepUnselected(core::Model& m) {
    auto into = [](std::vector<std::pair<std::string, float>>& list, const std::string& id, float v) {
        if (std::none_of(list.begin(), list.end(), [&](const auto& r) { return r.first == id; })) list.push_back({id, v});
    };
    if (m.clears != seenClears) {
        seenClears = m.clears;
        remembered.clear();
        rememberedValues.clear();
        fromFileIds.clear();
    }
    if (m.unselected && !wasUnselected) {
        for (const std::string& id : remembered) into(m.held, id, 0.0f);
        for (const auto& [id, v] : rememberedValues) into(m.held, id, v);
        remembered.clear();
        rememberedValues.clear();
        fromFileIds.clear();
    }
    wasUnselected = m.unselected;
    if (m.unselected || m.held.empty()) return;
    for (const auto& [id, v] : m.held) {
        const core::Feature* f = m.find(id);
        if (!f) continue;
        if (f->kind == core::Kind::Slider) into(rememberedValues, id, v);
        else if (std::find(remembered.begin(), remembered.end(), id) == remembered.end()) remembered.push_back(id);
    }
    m.held.clear();
}

bool KeepAny() { return !remembered.empty() || !rememberedValues.empty(); }

void KeepView(core::Model& m) {
    for (const std::string& id : remembered)
        if (core::Feature* f = m.find(id))
            if (f->kind == core::Kind::Toggle) f->on = true;
    for (const auto& [id, v] : rememberedValues)
        if (core::Feature* f = m.find(id)) f->value = v;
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
    if (unloading.load()) return;
    uint64_t now = Now();
    static uint64_t keysAt = now;
    if (now - keysAt > 5000) {
        keysAt = now;
        ReadKeys(true);
    }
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

void BrushLabel(core::Model& m) {
    core::Feature* f = m.find("brush_pick");
    if (!f) return;
    std::string b;
    {
        std::lock_guard<std::mutex> l(tools::brushLock);
        b = tools::brushBlock;
    }
    size_t at = b.find(':');
    if (at != std::string::npos) b = b.substr(at + 1);
    std::replace(b.begin(), b.end(), '_', ' ');
    if (tools::brushUseHeld.load()) f->hint = "Now: the block in your hand";
    else f->hint = b.empty() ? std::string("Nothing picked yet") : "Now: " + b;
}

void BrushPick(core::Model& m, const std::string& id) {
    {
        std::lock_guard<std::mutex> l(tools::brushLock);
        tools::brushBlock = id;
    }
    if (core::Feature* f = m.find("brush_use_held"); f && f->on) core::SetFeature(m, *f, false);
    tools::brushUseHeld = false;
    BrushLabel(m);
}

void Sync(core::Model& m) {
    fbOn = On(fFullbright);
    fbGamma = 1.0f + Value(fBright, 100.0f) * 0.11f;
    zoomOn = On(fZoom);
    zoomTarget = Value(fZoomAmount, 4.0f);
    zoomWheel = !fZoomWheel || fZoomWheel->on;
    hurtOn = On(fHurt);
    sprintOn = On(fSprint);
    wantEnts = On(fEsp) || On(fTracers) || On(fNametags);
    wantHeld = On(fNametags);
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
    seethru::want = On(fXray) && On(fXraySee);
    {
        uint32_t om = 0;
        for (size_t k = 0; k < orePick.size() && k < 32; ++k)
            if (orePick[k] && orePick[k]->on) om |= 1u << k;
        seethru::wantMask = om;
    }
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
    perfOn = On(fPerf);
    perfChunks = Value(fPerfChunks, 10.0f);
    npOn = On(fParticles) || perfOn.load();
    uint32_t mask = 0;
    for (size_t i = 0; i < partPick.size() && i < 32; ++i)
        if (partPick[i] && partPick[i]->on) mask |= 1u << i;
    npMask = perfOn.load() ? 0xffffffffu : mask;
    ownWorld = world == World::Own;
    combat::auraOn = On(fAura);
    combat::auraRange = Value(fAuraRange, 4.0f);
    combat::auraCps = Value(fAuraSpeed, 10.0f);
    combat::triggerOn = On(fTrigger);
    combat::aimOn = On(fAim);
    combat::aimStrength = Value(fAimStrength, 3.0f);
    combat::clickerOn = On(fClicker);
    combat::clickerCps = Value(fClickerSpeed, 12.0f);
    combat::critOn = On(fCrit);
    combat::critLow = fCritLow && fCritLow->on;
    combat::trigCps = Value(fTrigSpeed, 12.0f);
    combat::tPlayers = !fTPlayers || fTPlayers->on;
    combat::tMonsters = !fTMonsters || fTMonsters->on;
    combat::tAnimals = fTAnimals && fTAnimals->on;
    combat::skipTeam = !fTSkip || fTSkip->on;
    hitboxOn = On(fHitbox);
    hitboxSize = Value(fHitboxSize, 1.5f);
    combat::hitboxWant = hitboxOn.load();
    velocityOn = On(fVelocity);
    velocityLeft = Value(fVelocityKb, 0.0f) / 100.0f;
    {
        bool ro = On(fReach);
        float rd = ro ? Value(fReachDist, 4.0f) : 3.0f;
        if (combat::auraOn.load()) {
            ro = true;
            rd = std::max(rd, combat::auraRange.load());
        }
        reach::Set(ro, rd);
    }
    fightWant = combat::auraOn.load() || combat::triggerOn.load() || combat::aimOn.load() || hitboxOn.load();
    tools::scaffoldOn = On(fScaffold);
    tools::brushRate = Value(fBrushRate, 8.0f);
    tools::brushUseHeld = !fBrushHeld || fBrushHeld->on;
    static int heldWas = -1;
    if (int held = tools::brushUseHeld.load() ? 1 : 0; held != heldWas) {
        heldWas = held;
        BrushLabel(m);
    }
    tools::airPlaceOn = On(fAirPlace);
    tools::fastPlaceOn = On(fFastPlace);
    tools::fastBreakOn = On(fFastBreak);
    tools::fastBreakSpeed = Value(fFastBreakSpeed, 1.5f);
    tools::instaOn = On(fInsta);
    tools::nukerOn = On(fNuker);
    tools::nukerRange = Value(fNukerRange, 3.0f);
    tools::infReachOn = On(fInfReach);
    tools::reachShow = !fReachShow || fReachShow->on;
    tools::autoToolOn = On(fAutoTool);
    phaseOn = On(fPhase);
    tools::boxOn = On(fWorldEdit);
    tools::schemEasy = On(fSchemEasy);
    tools::schemAuto = On(fSchemAuto);
    tools::schemRate = Value(fSchemSpeed, 6.0f);
    tools::schemCheck = On(fSchemCheck);
    tools::schemHudOn = On(fSchemHud);
    tools::schemStep = On(fSchemStep);
    tools::schemLayer = (int)std::lround(Value(fSchemLayer, 0.0f));
    cmd::stealOn = On(fSteal);
    cmd::armorOn = On(fArmor);
    if (net::spamBlocked.load() && fSpam && fSpam->on) core::SetFeature(m, *fSpam, false);
    if (net::blinkBlocked.load() && fBlink && fBlink->on) core::SetFeature(m, *fBlink, false);
    if (!On(fSpam)) net::spamBlocked = false;
    if (!On(fBlink)) net::blinkBlocked = false;
    net::spamOn = On(fSpam) && !net::spamBlocked.load();
    net::blinkOn = On(fBlink) && !net::blinkBlocked.load();
    net::spamDelay = Value(fSpamDelay, 5.0f);
    if (fSpamMsg && !fSpamMsg->inputs.empty()) {
        std::lock_guard<std::mutex> l(net::textLock);
        if (net::spamText != fSpamMsg->inputs[0]) net::spamText = fSpamMsg->inputs[0];
    }
    tools::brushOn = On(fBrush);
    tools::brushSize = Value(fBrushSize, 3.0f);
    tools::tpClickOn = On(fTpClick);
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

std::string ItemLabel(const std::string& full) {
    std::string id = full.rfind("minecraft:", 0) == 0 ? full.substr(10) : full;
    for (const auto& it : mcbe::items::kItems)
        if (id == it.id) return it.name;
    std::string out;
    for (char c : id) out += c == '_' ? ' ' : c;
    if (!out.empty()) out[0] = (char)std::toupper((unsigned char)out[0]);
    return out;
}

void HeldLabel(ImDrawList* dl, const core::Model& m, ImVec2 center, const std::string& full) {
    std::string text = ItemLabel(full);
    if (text.empty()) return;
    ImFont* font = ImGui::GetFont();
    float size = 14.0f, pic = 18.0f;
    auto ic = m.iconTexture ? m.icons.find(full.find(':') == std::string::npos ? "minecraft:" + full : full) : m.icons.end();
    bool hasPic = ic != m.icons.end();
    ImVec2 ts = font->CalcTextSizeA(size, FLT_MAX, 0.0f, text.c_str());
    float w = ts.x + (hasPic ? pic + 4.0f : 0.0f), h = std::max(ts.y, hasPic ? pic : 0.0f);
    ImVec2 p(std::floor(center.x - w * 0.5f), std::floor(center.y - h));
    dl->AddRectFilled(ImVec2(p.x - 4, p.y - 2), ImVec2(p.x + w + 4, p.y + h + 1), IM_COL32(0, 0, 0, 140), 3.0f);
    float tx = p.x;
    if (hasPic) {
        const auto& u = ic->second;
        dl->AddImage((ImTextureID)m.iconTexture, ImVec2(p.x, p.y + (h - pic) * 0.5f), ImVec2(p.x + pic, p.y + (h + pic) * 0.5f), ImVec2(u[0], u[1]),
                     ImVec2(u[2], u[3]));
        tx += pic + 4.0f;
    }
    dl->AddText(font, size, ImVec2(tx, p.y + (h - ts.y) * 0.5f), IM_COL32(235, 235, 235, 240), text.c_str());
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

uint64_t BlockKey(int x, int y, int z, int kind) {
    return ((uint64_t)(uint32_t)(x & 0x3ffffff) << 38) ^ ((uint64_t)(uint32_t)((y + 2048) & 0xfff) << 26) ^ (uint64_t)(uint32_t)(z & 0x3ffffff) ^
           ((uint64_t)(uint32_t)kind << 58);
}

void Shape(ImDrawList* dl, const View& v, const std::vector<blocks::Hit>& list, const std::unordered_set<uint64_t>& set) {
    static const int faces[6][4] = {{0, 2, 6, 4}, {1, 3, 7, 5}, {0, 1, 3, 2}, {4, 5, 7, 6}, {0, 1, 5, 4}, {2, 3, 7, 6}};
    static const int normals[6][3] = {{-1, 0, 0}, {1, 0, 0}, {0, -1, 0}, {0, 1, 0}, {0, 0, -1}, {0, 0, 1}};
    auto has = [&](int x, int y, int z, int k) { return set.count(BlockKey(x, y, z, k)) != 0; };
    std::vector<std::pair<ImVec2, ImVec2>> lines;
    std::vector<ImU32> cols;
    for (const blocks::Hit& h : list) {
        int k = h.kind;
        ImU32 edge = BlockColor(k, 255), fill = BlockColor(k, k < blocks::kOres ? 55 : 45);
        float c[8][3];
        for (int i = 0; i < 8; ++i) {
            c[i][0] = (float)h.x + ((i & 1) ? 1.0f : 0.0f);
            c[i][1] = (float)h.y + ((i & 4) ? 1.0f : 0.0f);
            c[i][2] = (float)h.z + ((i & 2) ? 1.0f : 0.0f);
        }
        for (int f = 0; f < 6; ++f) {
            const int* n = normals[f];
            if (has(h.x + n[0], h.y + n[1], h.z + n[2], k)) continue;
            ImVec2 q[4];
            bool all = true;
            for (int j = 0; j < 4 && all; ++j) all = W2S(v, c[faces[f][j]][0], c[faces[f][j]][1], c[faces[f][j]][2], q[j]);
            if (all) dl->AddQuadFilled(q[0], q[1], q[2], q[3], fill);
            float center[3] = {0, 0, 0};
            for (int j = 0; j < 4; ++j)
                for (int a = 0; a < 3; ++a) center[a] += c[faces[f][j]][a] * 0.25f;
            for (int j = 0; j < 4; ++j) {
                const float* a = c[faces[f][j]];
                const float* b = c[faces[f][(j + 1) & 3]];
                int t[3];
                for (int ax = 0; ax < 3; ++ax) {
                    float d = (a[ax] + b[ax]) * 0.5f - center[ax];
                    t[ax] = d > 0.25f ? 1 : (d < -0.25f ? -1 : 0);
                }
                int qx = h.x + t[0], qy = h.y + t[1], qz = h.z + t[2];
                if (has(qx, qy, qz, k) && !has(qx + n[0], qy + n[1], qz + n[2], k)) continue;
                ImVec2 pa, pb;
                if (Segment(v, a, b, pa, pb)) {
                    lines.push_back({pa, pb});
                    cols.push_back(edge);
                }
            }
        }
    }
    for (const auto& l : lines) dl->AddLine(l.first, l.second, IM_COL32(0, 0, 0, 150), 3.6f);
    for (size_t i = 0; i < lines.size(); ++i) dl->AddLine(lines[i].first, lines[i].second, cols[i], 1.8f);
}

void DrawBlocks(ImDrawList* dl, const View& v, const Snap& s, bool ores, bool store) {
    std::vector<blocks::Hit> hits;
    {
        std::lock_guard<std::mutex> g(blocks::lock);
        hits = blocks::shown;
    }
    float xr = Value(fXrayRange, 32.0f), sr = Value(fStorageRange, 64.0f);
    std::vector<blocks::Hit> list;
    std::unordered_set<uint64_t> set;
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
        if (list.size() >= 2500) break;
        list.push_back(h);
        set.insert(BlockKey(h.x, h.y, h.z, h.kind));
    }
    Shape(dl, v, list, set);
    if (store && storePick.size() > 7 && storePick[7] && storePick[7]->on)
        for (const Ent& c : s.carts) {
            float dx = c.x - s.px, dy = c.y - s.py, dz = c.z - s.pz;
            if (dx * dx + dy * dy + dz * dz > sr * sr) continue;
            float lo[3] = {c.x - 0.49f, c.y, c.z - 0.49f}, hi[3] = {c.x + 0.49f, c.y + 0.7f, c.z + 0.49f};
            if (c.box) {
                lo[0] = c.b[0], lo[1] = c.b[1], lo[2] = c.b[2];
                hi[0] = c.b[3], hi[1] = c.b[4], hi[2] = c.b[5];
            }
            Cube(dl, v, lo, hi, IM_COL32(0, 0, 0, 150), 3.6f);
            Cube(dl, v, lo, hi, BlockColor(blocks::kStore + 7, 255), 1.8f);
        }
}

void DrawGhost(ImDrawList* dl, const View& v, const Snap& s, const tools::Plan& p, const int lo[3], bool locked) {
    static const int faces[6][4] = {{0, 2, 6, 4}, {1, 3, 7, 5}, {0, 1, 3, 2}, {4, 5, 7, 6}, {0, 1, 5, 4}, {2, 3, 7, 6}};
    static const int normals[6][3] = {{-1, 0, 0}, {1, 0, 0}, {0, -1, 0}, {0, 1, 0}, {0, 0, -1}, {0, 0, 1}};
    float op = std::clamp(Value(fSchemOpacity, 50.0f) / 100.0f, 0.05f, 1.0f);
    bool check = tools::schemCheck.load();
    int one = tools::schemLayer.load();
    bool step = locked && tools::schemStep.load(), big = p.solid > 12000;
    if (big || locked) {
        float a[3] = {(float)lo[0], (float)lo[1], (float)lo[2]}, z[3] = {(float)(lo[0] + p.w), (float)(lo[1] + p.h), (float)(lo[2] + p.d)};
        Cube(dl, v, a, z, IM_COL32(0, 0, 0, (int)(op * 110)), 3.0f);
        Cube(dl, v, a, z, IM_COL32(120, 220, 255, (int)(op * 200)), 1.4f);
    }
    int r = big || p.cells > 400000 ? 18 : 96;
    int c[3] = {(int)std::floor(s.px) - lo[0], (int)std::floor(s.py) - lo[1], (int)std::floor(s.pz) - lo[2]};
    const int size[3] = {p.w, p.h, p.d};
    int from[3], to[3];
    for (int a = 0; a < 3; ++a) {
        from[a] = std::max(0, c[a] - r);
        to[a] = std::min(size[a] - 1, c[a] + r);
    }
    auto shown = [&](int x, int y, int z) -> int {
        if (!p.In(x, y, z)) return 0;
        if (step ? y > tools::stepLayer.load() : (one > 0 && y != one - 1)) return 0;
        size_t i = p.Idx(x, y, z);
        int32_t k = p.grid[i];
        if (k < 0) return 0;
        bool air = p.kinds[(size_t)k].air;
        if (!locked) return air ? 0 : 1;
        switch (p.stat[i].load(std::memory_order_relaxed)) {
        case tools::csDone: return 0;
        case tools::csWrong: return check ? 2 : 0;
        case tools::csTurned: return check ? 3 : 0;
        case tools::csExtra: return check ? 4 : 0;
        default: return air ? 0 : 1;
        }
    };
    struct Cell {
        int p[3];
        int kind, look;
        float away;
    };
    std::vector<Cell> cells;
    for (int y = from[1]; y <= to[1]; ++y)
        for (int z = from[2]; z <= to[2]; ++z)
            for (int x = from[0]; x <= to[0]; ++x) {
                int look = shown(x, y, z);
                if (!look) continue;
                float dx = lo[0] + x + 0.5f - s.px, dy = lo[1] + y + 0.5f - s.py, dz = lo[2] + z + 0.5f - s.pz;
                cells.push_back({{x, y, z}, p.grid[p.Idx(x, y, z)], look, dx * dx + dy * dy + dz * dz});
            }
    std::sort(cells.begin(), cells.end(), [](const Cell& a, const Cell& b) { return a.away > b.away; });
    for (const Cell& q : cells) {
        const tools::PKind& bk = p.kinds[(size_t)q.kind];
        ImU32 fill = IM_COL32(bk.r, bk.g, bk.b, (int)(op * 110)), edge = IM_COL32(bk.r, bk.g, bk.b, (int)(op * 235));
        if (q.look == 2) fill = IM_COL32(255, 50, 50, 80), edge = IM_COL32(255, 70, 70, 255);
        if (q.look == 3) fill = IM_COL32(255, 160, 40, 80), edge = IM_COL32(255, 170, 50, 255);
        if (q.look == 4) fill = IM_COL32(255, 90, 220, 70), edge = IM_COL32(255, 110, 225, 255);
        float g = q.look > 1 ? 0.01f : 0.0f;
        float w[8][3];
        for (int i = 0; i < 8; ++i) {
            w[i][0] = (float)(lo[0] + q.p[0]) + ((i & 1) ? 1.0f + g : -g);
            w[i][1] = (float)(lo[1] + q.p[1]) + ((i & 4) ? 1.0f + g : -g);
            w[i][2] = (float)(lo[2] + q.p[2]) + ((i & 2) ? 1.0f + g : -g);
        }
        for (int f = 0; f < 6; ++f) {
            const int* n = normals[f];
            if (shown(q.p[0] + n[0], q.p[1] + n[1], q.p[2] + n[2]) == q.look) continue;
            ImVec2 pt[4];
            bool all = true;
            for (int j = 0; j < 4 && all; ++j) all = W2S(v, w[faces[f][j]][0], w[faces[f][j]][1], w[faces[f][j]][2], pt[j]);
            if (!all) continue;
            dl->AddQuadFilled(pt[0], pt[1], pt[2], pt[3], fill);
            dl->AddQuad(pt[0], pt[1], pt[2], pt[3], edge, 1.2f);
        }
    }
    if (locked && tools::schemEasy.load() && tools::easyHas.load()) {
        float a[3], z[3];
        for (int i = 0; i < 3; ++i) {
            a[i] = (float)tools::easyCell[i].load() - 0.005f;
            z[i] = a[i] + 1.01f;
        }
        Cube(dl, v, a, z, IM_COL32(0, 0, 0, 170), 3.8f);
        Cube(dl, v, a, z, IM_COL32(255, 255, 255, 250), 2.0f);
    }
}

void DrawSchemHud(ImDrawList* dl, const core::Model& m) {
    if (!tools::schemHudOn.load()) return;
    tools::SchemHud h;
    {
        std::lock_guard<std::mutex> l(tools::hudLock);
        if (!tools::hudNow.on) return;
        h = tools::hudNow;
    }
    ImFont* font = ImGui::GetFont();
    float k = std::clamp(ImGui::GetIO().DisplaySize.y / 1080.0f, 0.8f, 2.0f);
    float fs = 15.0f * k, row = 22.0f * k, pad = 10.0f * k, w = 270.0f * k;
    size_t rows = std::min<size_t>(h.needs.size(), 10);
    std::vector<std::pair<std::string, ImU32>> notes;
    if (h.wrong) notes.push_back({std::to_string(h.wrong) + " wrong", IM_COL32(255, 90, 90, 255)});
    if (h.turned) notes.push_back({std::to_string(h.turned) + " facing the wrong way", IM_COL32(255, 175, 60, 255)});
    if (h.extra) notes.push_back({std::to_string(h.extra) + " in the way", IM_COL32(255, 120, 225, 255)});
    if (h.needs.size() > rows) notes.insert(notes.begin(), {"and " + std::to_string(h.needs.size() - rows) + " more kinds", IM_COL32(200, 200, 200, 220)});
    if (!h.hint.empty()) notes.push_back({h.hint, IM_COL32(255, 235, 130, 255)});
    float tall = 0;
    std::vector<float> high;
    for (const auto& n : notes) {
        float t = font->CalcTextSizeA(fs * 0.93f, FLT_MAX, w - pad * 2, n.first.c_str()).y + 4.0f * k;
        high.push_back(t);
        tall += t;
    }
    float all = pad * 2 + row * 2 + 12.0f * k + rows * row + tall;
    ImVec2 p(18.0f * k, std::floor(ImGui::GetIO().DisplaySize.y * 0.24f));
    dl->AddRectFilled(p, ImVec2(p.x + w, p.y + all), IM_COL32(12, 14, 18, 175), 4.0f * k);
    float x = p.x + pad, y = p.y + pad;
    dl->PushClipRect(p, ImVec2(p.x + w, p.y + all), true);
    dl->AddText(font, fs * 1.07f, ImVec2(x, y), IM_COL32(255, 255, 255, 250), h.name.c_str());
    y += row;
    int pct = h.total ? (int)(h.done * 100 / h.total) : 0;
    std::string line = std::to_string(h.done) + " / " + std::to_string(h.total) + " blocks, " + std::to_string(pct) + "%";
    if (h.layer > 0) line += ", layer " + std::to_string(h.layer);
    dl->AddText(font, fs * 0.93f, ImVec2(x, y), IM_COL32(205, 210, 215, 240), line.c_str());
    y += row;
    dl->AddRectFilled(ImVec2(x, y), ImVec2(p.x + w - pad, y + 5.0f * k), IM_COL32(255, 255, 255, 40));
    dl->AddRectFilled(ImVec2(x, y), ImVec2(x + (w - pad * 2) * (h.total ? (float)h.done / h.total : 0.0f), y + 5.0f * k), IM_COL32(95, 215, 125, 255));
    y += 12.0f * k;
    for (size_t i = 0; i < rows; ++i) {
        const tools::SchemNeed& n = h.needs[i];
        float pic = 18.0f * k;
        auto ic = m.iconTexture ? m.icons.find(n.item) : m.icons.end();
        if (ic != m.icons.end())
            dl->AddImage((ImTextureID)m.iconTexture, ImVec2(x, y), ImVec2(x + pic, y + pic), ImVec2(ic->second[0], ic->second[1]), ImVec2(ic->second[2], ic->second[3]));
        bool enough = n.have >= n.need;
        std::string amount = std::to_string(n.have) + " / " + std::to_string(n.need);
        float aw = font->CalcTextSizeA(fs * 0.93f, FLT_MAX, 0.0f, amount.c_str()).x;
        dl->PushClipRect(ImVec2(x, y), ImVec2(p.x + w - pad * 1.6f - aw, y + row), true);
        dl->AddText(font, fs * 0.93f, ImVec2(x + pic + 6.0f * k, y + 1.0f * k), IM_COL32(235, 235, 235, 240), ItemLabel(n.item).c_str());
        dl->PopClipRect();
        dl->AddText(font, fs * 0.93f, ImVec2(p.x + w - pad - aw, y + 1.0f * k), enough ? IM_COL32(120, 225, 145, 255) : IM_COL32(255, 160, 120, 255), amount.c_str());
        y += row;
    }
    for (size_t i = 0; i < notes.size(); ++i) {
        dl->AddText(font, fs * 0.93f, ImVec2(x, y), notes[i].second, notes[i].first.c_str(), nullptr, w - pad * 2);
        y += high[i];
    }
    dl->PopClipRect();
}

void DrawWorld(core::Model& m) {
    bool esp = On(fEsp), tracers = On(fTracers), tags = On(fNametags), chunks = On(fChunks), ores = On(fXray), store = On(fStorage);
    bool editBox = On(fWorldEdit);
    int ghostLo[3] = {};
    bool ghostLocked = false;
    std::shared_ptr<tools::Plan> plan;
    {
        std::lock_guard<std::mutex> l(tools::schemLock);
        if (tools::schemHas && tools::planNow && tools::planNow->pick == tools::schemPick && tools::planNow->rot == tools::schemRot &&
            tools::schemDim == tools::curDim.load()) {
            plan = tools::planNow;
            ghostLocked = tools::schemLocked;
            std::memcpy(ghostLo, tools::schemLo, sizeof(ghostLo));
        }
    }
    bool ghost = plan != nullptr;
    bool airShow = tools::airPlaceOn.load() && tools::airHas.load();
    if (tools::schemMark.load()) editBox = true;
    bool hitShow = hitboxOn.load() && fHitboxShow && fHitboxShow->on;
    int reachAt[3] = {};
    bool reachMark = false;
    {
        std::lock_guard<std::mutex> l(tools::reachLock);
        reachMark = tools::reachHas;
        std::memcpy(reachAt, tools::reachHit, sizeof(reachAt));
    }
    if (!esp && !tracers && !tags && !chunks && !ores && !store && !editBox && !ghost && !hitShow && !reachMark && !airShow) return;
    if (world == World::None) return;
    Snap s;
    {
        std::lock_guard<std::mutex> g(snapLock);
        if (!snap.vpOk || !snap.hasPos || Now() - snap.at > 500) return;
        s.px = snap.px;
        s.py = snap.py;
        s.pz = snap.pz;
        std::memcpy(s.vp, snap.vp, sizeof(s.vp));
        if (esp || tracers || tags || hitShow) s.ents = snap.ents;
        if (store) s.carts = snap.carts;
    }
    ImGuiIO& io = ImGui::GetIO();
    View v;
    std::memcpy(v.m, s.vp, sizeof(v.m));
    v.w = io.DisplaySize.x;
    v.h = io.DisplaySize.y;
    ImDrawList* dl = ImGui::GetBackgroundDrawList();
    if (ores && fXrayOpacity && fXrayOpacity->available) {
        float dark = std::clamp(Value(fXrayOpacity, 0.0f) / 100.0f, 0.0f, 0.9f);
        if (dark > 0.01f) dl->AddRectFilled(ImVec2(0, 0), ImVec2(v.w, v.h), IM_COL32(0, 0, 0, (int)(dark * 235.0f)));
    }
    if (chunks) DrawChunks(dl, v, s);
    if (ores || store) DrawBlocks(dl, v, s, ores, store);
    if (ghost) DrawGhost(dl, v, s, *plan, ghostLo, ghostLocked);
    if (ghost && ghostLocked) DrawSchemHud(dl, m);
    if (editBox) {
        int c[2][3];
        bool have[2];
        {
            std::lock_guard<std::mutex> l(tools::boxLock);
            std::memcpy(c, tools::corner, sizeof(c));
            have[0] = tools::hasCorner[0];
            have[1] = tools::hasCorner[1];
        }
        for (int i = 0; i < 2; ++i)
            if (have[i]) {
                float lo[3] = {(float)c[i][0], (float)c[i][1], (float)c[i][2]}, hi[3] = {lo[0] + 1, lo[1] + 1, lo[2] + 1};
                Cube(dl, v, lo, hi, IM_COL32(0, 0, 0, 150), 3.6f);
                Cube(dl, v, lo, hi, i ? IM_COL32(80, 160, 255, 255) : IM_COL32(255, 120, 60, 255), 1.8f);
            }
        if (have[0] && have[1]) {
            float lo[3], hi[3];
            for (int a = 0; a < 3; ++a) {
                lo[a] = (float)std::min(c[0][a], c[1][a]);
                hi[a] = (float)std::max(c[0][a], c[1][a]) + 1;
            }
            Cube(dl, v, lo, hi, IM_COL32(0, 0, 0, 150), 3.6f);
            Cube(dl, v, lo, hi, IM_COL32(255, 230, 80, 255), 2.0f);
        }
    }
    if (reachMark) {
        float lo[3] = {(float)reachAt[0] - 0.005f, (float)reachAt[1] - 0.005f, (float)reachAt[2] - 0.005f};
        float hi[3] = {lo[0] + 1.01f, lo[1] + 1.01f, lo[2] + 1.01f};
        Cube(dl, v, lo, hi, IM_COL32(0, 0, 0, 160), 3.6f);
        Cube(dl, v, lo, hi, IM_COL32(255, 255, 255, 240), 1.8f);
    }
    if (airShow) {
        int c[3];
        {
            std::lock_guard<std::mutex> l(tools::airLock);
            std::memcpy(c, tools::airCell, sizeof(c));
        }
        float lo[3] = {(float)c[0] + 0.005f, (float)c[1] + 0.005f, (float)c[2] + 0.005f};
        float hi[3] = {lo[0] + 0.99f, lo[1] + 0.99f, lo[2] + 0.99f};
        Cube(dl, v, lo, hi, IM_COL32(0, 0, 0, 160), 3.6f);
        Cube(dl, v, lo, hi, IM_COL32(90, 220, 255, 240), 1.8f);
    }
    if (hitShow) {
        float extra = std::clamp(hitboxSize.load() - 1.0f, 0.0f, 2.0f) * 0.3f;
        for (const Ent& e : s.ents) {
            if (e.pick < 0 || !e.box) continue;
            int g = mobs::kPicks[e.pick].group;
            if (g == mobs::Items || g == mobs::Other) continue;
            float dx = e.x - s.px, dy = e.y - s.py, dz = e.z - s.pz;
            if (dx * dx + dy * dy + dz * dz > 24.0f * 24.0f) continue;
            float lo[3] = {e.b[0] - extra, e.b[1] - extra, e.b[2] - extra}, hi[3] = {e.b[3] + extra, e.b[4] + extra, e.b[5] + extra};
            Cube(dl, v, lo, hi, IM_COL32(0, 0, 0, 140), 3.0f);
            Cube(dl, v, lo, hi, IM_COL32(255, 70, 70, 230), 1.5f);
        }
    }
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
            if (W2S(v, e.x, top, e.z, at)) {
                Label(dl, at, text, IM_COL32(255, 255, 255, 245), 17.0f, true);
                if (!e.held.empty()) HeldLabel(dl, m, ImVec2(at.x, at.y + 24.0f), e.held);
            }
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

constexpr const char* kMobPage = "mob_spawner";
constexpr const char* kItemPage = "item_spawner";
constexpr const char* kSchemPage = "list_schematics";
constexpr const char* kBrushPage = "list_brush";
constexpr const char* kFillPage = "list_worldedit";

bool Spawnable(const mobs::Pick& p) { return p.group != mobs::Players && p.group != mobs::Items && p.group != mobs::Other && *p.ids; }

std::string MobId(const mobs::Pick& p) {
    std::string id = p.ids;
    return id.substr(0, id.find('|'));
}

std::vector<mobicons::ItemPic> ItemPics() {
    std::vector<mobicons::ItemPic> out;
    for (const auto& it : mcbe::items::kItems) out.push_back({it.id, it.icon ? it.icon : ""});
    return out;
}

std::vector<mobicons::BuildPic> BuildPics() {
    std::vector<mobicons::BuildPic> out;
    tools::BuildList list = tools::Builds();
    for (const tools::RBuild& b : *list) {
        mobicons::BuildPic p;
        p.id = b.id;
        p.w = b.w;
        p.h = b.h;
        p.d = b.d;
        for (const tools::SchemCell& c : b.cells) {
            const tools::RBlock& k = b.blocks[(size_t)c.block];
            if (k.air) continue;
            p.at.push_back({c.x, c.y, c.z});
            p.rgba.push_back({k.r, k.g, k.b, (uint8_t)(k.see ? (k.id.find("water") != std::string::npos ? 170 : 140) : 255)});
        }
        if (p.at.size() > 150000) continue;
        out.push_back(std::move(p));
    }
    return out;
}

std::vector<std::string> MobIds() {
    std::vector<std::string> out;
    for (const mobs::Pick& p : mobs::kPicks)
        if (Spawnable(p)) out.push_back(MobId(p));
    return out;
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
    Hook(tClouds, (void*)&hkClouds, (void**)&oClouds);
    Hook(tViewDist, (void*)&hkViewDist, (void**)&oViewDist);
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
    Hook(tPickRadius, (void*)&hkPickRadius, (void**)&oPickRadius);
    Hook(tSetMotion, (void*)&hkSetMotion, (void**)&oSetMotion);
    Hook(tKnockback, (void*)&hkKnockback, (void**)&oKnockback);
    Hook(tFetch, (void*)&hkFetch, (void**)&oFetch);
    Hook(tMoveRel, (void*)&hkMoveRel, (void**)&oMoveRel);
    Hook(tAutoStep, (void*)&hkAutoStep, (void**)&oAutoStep);
    Hook(tLocateOut, (void*)&cmd::hkSetPos, (void**)&cmd::oSetPos);
    Hook(tPaipSend, (void*)&net::hkPaip, (void**)&net::oPaip);
    Hook(tTextRecv, (void*)&net::hkText, (void**)&net::oText);
    Hook(tStartGame, (void*)&net::hkStart, (void**)&net::oStart);
    Hook(tChatModel, (void*)&net::hkModel, (void**)&net::oModel);
    if (targets[tReachCap].ok && !reach::Patch()) LOG("reach: could not change the hit distance");
    bool raw = HookIat();
    LOG("mouse hook %s", raw ? "installed" : "not found");
    if (!targets[tPrep].hooked) {
        why = "the game's world drawing code was not found";
        return false;
    }
    active = true;
    return true;
}

void NeedName(core::Feature& f) { f.result = "Your player name was not found yet, try again in a few seconds"; }

void Action(core::Model& m, const char* id, std::function<void(core::Feature&)> fn) {
    if (core::Feature* f = m.find(id)) f->apply = std::move(fn);
}

bool Corners(core::Feature& f, int lo[3], int hi[3]) {
    {
        std::lock_guard<std::mutex> l(tools::boxLock);
        if (!tools::hasCorner[0] || !tools::hasCorner[1]) {
            f.result = "Set Corner 1 and Corner 2 first";
            return false;
        }
    }
    tools::Box(lo, hi);
    int64_t n = (int64_t)(hi[0] - lo[0] + 1) * (hi[1] - lo[1] + 1) * (hi[2] - lo[2] + 1);
    if (n > 1000000) {
        f.result = "The box is too big: at most 1,000,000 blocks";
        return false;
    }
    return true;
}

void LockLabel(core::Model& m, bool on) {
    if (core::Feature* f = m.find("schematic_lock")) f->actionLabel = on ? "Pick it up" : "Put it here";
}

void SchemList(core::Model& m) {
    m.lists.erase(std::remove_if(m.lists.begin(), m.lists.end(), [](const core::ListPage& l) { return l.page == kSchemPage; }), m.lists.end());
    core::ListPage sp;
    sp.page = kSchemPage;
    sp.action = "Show the ghost";
    sp.icon = ICON_EYE;
    sp.rowIcon = ICON_HOUSE;
    sp.maxAmount = 1;
    sp.empty = "No builds found";
    tools::BuildList list = tools::Builds();
    for (const tools::RBuild& b : *list) {
        core::Item x;
        x.id = "schem_" + b.id;
        x.name = b.name;
        x.category = b.category;
        x.desc = b.hint + "\n\nSize: " + std::to_string(b.w) + " x " + std::to_string(b.d) + " blocks, " + std::to_string(b.h) + " high";
        if (std::find(sp.categories.begin(), sp.categories.end(), x.category) == sp.categories.end()) sp.categories.push_back(x.category);
        sp.items.push_back(std::move(x));
    }
    core::Model* mp = &m;
    sp.run = [mp](const core::Item& it, int) {
        tools::BuildList list = tools::Builds();
        for (int i = 0; i < (int)list->size(); ++i) {
            if (it.id != "schem_" + (*list)[(size_t)i].id) continue;
            {
                std::lock_guard<std::mutex> l(tools::schemLock);
                tools::schemHas = tools::schemLocked = false;
                tools::schemPick = i;
            }
            LockLabel(*mp, false);
            Note("Showing " + it.name + ". Look where you want it, then press Put it here");
            return;
        }
    };
    m.lists.push_back(std::move(sp));
}

void ReloadBuilds(core::Model& m) {
    std::string id;
    int rot = 0, lo[3] = {}, dim = -1;
    bool locked = false;
    {
        tools::BuildList list = tools::Builds();
        std::lock_guard<std::mutex> l(tools::schemLock);
        if (tools::schemPick >= 0 && tools::schemPick < (int)list->size()) id = (*list)[(size_t)tools::schemPick].id;
        rot = tools::schemRot;
        dim = tools::schemDim;
        locked = tools::schemLocked;
        std::memcpy(lo, tools::schemLo, sizeof(lo));
    }
    tools::ParseSchematics();
    SchemList(m);
    if (id.empty()) return;
    tools::BuildList list = tools::Builds();
    for (int i = 0; i < (int)list->size(); ++i) {
        if ((*list)[(size_t)i].id != id) continue;
        std::lock_guard<std::mutex> l(tools::schemLock);
        tools::schemPick = i;
        tools::schemRot = rot;
        tools::schemDim = dim;
        tools::schemLocked = tools::schemHas = locked;
        std::memcpy(tools::schemLo, lo, sizeof(lo));
        return;
    }
}

void WireWorld(core::Model& m) {
    const char* modes[][2] = {{"gamemode_survival", "survival"}, {"gamemode_creative", "creative"}, {"gamemode_adventure", "adventure"},
                              {"gamemode_spectator", "spectator"}};
    for (const auto& md : modes) {
        std::string mode = md[1];
        Action(m, md[0], [mode](core::Feature& f) {
            std::string me = tools::Me();
            if (me.empty()) return NeedName(f);
            cmd::Push("gamemode " + mode + " " + me, 0, cmd::Plain, 0, "Gamemode could not be changed");
        });
    }
    Action(m, "we_corner1", [](core::Feature&) { tools::wantCorner = 1; });
    Action(m, "chat_message", [](core::Feature& f) {
        std::string bad = net::SpamProblem(f.inputs.empty() ? std::string() : f.inputs[0]);
        f.result = bad.empty() ? "Saved. Turn on Chat spammer to send it" : bad;
    });
    Action(m, "we_corner2", [](core::Feature&) { tools::wantCorner = 2; });
    Action(m, "we_fill", [](core::Feature& f) {
        std::string b = tools::BlockId(f.inputs.empty() ? std::string() : f.inputs[0]);
        if (b.empty()) {
            f.result = "Type a block name, like stone";
            return;
        }
        int lo[3], hi[3];
        if (!Corners(f, lo, hi)) return;
        if (tools::Me().empty()) return NeedName(f);
        tools::SaveUndo(lo, hi);
        tools::FillBox(lo, hi, b);
        f.result = "Filling the box with " + b.substr(10);
    });
    Action(m, "we_replace", [](core::Feature& f) {
        std::string from = tools::BlockId(f.inputs.size() > 0 ? f.inputs[0] : std::string());
        std::string to = tools::BlockId(f.inputs.size() > 1 ? f.inputs[1] : std::string());
        if (to.empty() && (f.inputs.size() < 2 || f.inputs[1].find_first_not_of(' ') == std::string::npos)) to = tools::HeldNow();
        if (from.empty() || to.empty()) {
            f.result = "Type the block to swap, like dirt, and what it becomes, or hold that block";
            return;
        }
        int lo[3], hi[3];
        if (!Corners(f, lo, hi)) return;
        if (tools::Me().empty()) return NeedName(f);
        tools::SaveUndo(lo, hi);
        tools::FillBox(lo, hi, to + " replace " + from);
        f.result = "Replacing " + from.substr(10) + " with " + to.substr(10);
    });
    auto heldFill = [](core::Feature& f, int how) {
        std::string b = how == 3 ? std::string("minecraft:air") : tools::HeldNow();
        if (b.empty()) {
            f.result = "Hold a block in your hand first";
            return;
        }
        int lo[3], hi[3];
        if (!Corners(f, lo, hi)) return;
        if (tools::Me().empty()) return NeedName(f);
        tools::SaveUndo(lo, hi);
        std::string name = b.substr(b.find(':') + 1);
        if (how == 0 || how == 3) {
            tools::FillBox(lo, hi, b);
            f.result = how == 3 ? "Clearing the box. Undo takes it back" : "Filling the box with " + name + ". Undo takes it back";
            return;
        }
        auto part = [&](int x0, int y0, int z0, int x1, int y1, int z1, const std::string& t) {
            int a[3] = {x0, y0, z0}, c[3] = {x1, y1, z1};
            tools::FillBox(a, c, t);
        };
        if (how == 2 && hi[0] - lo[0] > 1 && hi[1] - lo[1] > 1 && hi[2] - lo[2] > 1) part(lo[0] + 1, lo[1] + 1, lo[2] + 1, hi[0] - 1, hi[1] - 1, hi[2] - 1, "air");
        part(lo[0], lo[1], lo[2], hi[0], hi[1], lo[2], b);
        part(lo[0], lo[1], hi[2], hi[0], hi[1], hi[2], b);
        part(lo[0], lo[1], lo[2], lo[0], hi[1], hi[2], b);
        part(hi[0], lo[1], lo[2], hi[0], hi[1], hi[2], b);
        if (how == 2) {
            part(lo[0], lo[1], lo[2], hi[0], lo[1], hi[2], b);
            part(lo[0], hi[1], lo[2], hi[0], hi[1], hi[2], b);
        }
        f.result = std::string(how == 2 ? "Building a hollow box" : "Building the walls") + " with " + name + ". Undo takes it back";
    };
    Action(m, "we_fill_held", [heldFill](core::Feature& f) { heldFill(f, 0); });
    Action(m, "we_walls", [heldFill](core::Feature& f) { heldFill(f, 1); });
    Action(m, "we_hollow", [heldFill](core::Feature& f) { heldFill(f, 2); });
    Action(m, "we_clear", [heldFill](core::Feature& f) { heldFill(f, 3); });
    Action(m, "we_copy", [](core::Feature& f) {
        int lo[3], hi[3];
        if (!Corners(f, lo, hi)) return;
        {
            std::lock_guard<std::mutex> l(tools::boxLock);
            for (int a = 0; a < 3; ++a) tools::copySize[a] = hi[a] - lo[a] + 1;
        }
        if (!tools::Queue("structure save fathom_copy " + tools::P(lo[0], lo[1], lo[2]) + " " + tools::P(hi[0], hi[1], hi[2]) + " false memory true", 0,
                          cmd::CopySave))
            return NeedName(f);
        f.result = "Copying";
    });
    Action(m, "we_paste", [](core::Feature& f) {
        if (!cmd::copyOk.load()) {
            f.result = "Copy something first";
            return;
        }
        tools::wantPaste = true;
        f.result = "Pasting on the block you look at";
    });
    Action(m, "we_undo", [](core::Feature& f) {
        if (!cmd::undoOk.load()) {
            f.result = "Nothing to undo";
            return;
        }
        cmd::undoOk = false;
        int at[3];
        {
            std::lock_guard<std::mutex> l(tools::boxLock);
            std::memcpy(at, tools::lastBox, sizeof(at));
        }
        if (!tools::Queue("structure load fathom_undo " + tools::P(at[0], at[1], at[2]))) return NeedName(f);
        f.result = "Took back the last change";
    });
    core::Model* mp = &m;
    static const char* const kShapes[][2] = {{"Ball", "A round ball"},
                                             {"Cube", "A square block"},
                                             {"Cylinder", "A round pillar as tall as it is wide"},
                                             {"Flat circle", "One block thick, good for floors and paths"}};
    static const char* const kModes[][2] = {{"Paint", "Puts the block everywhere in the shape"},
                                            {"Fill air", "Only fills empty space, never replaces blocks"},
                                            {"Replace", "Only changes the kind of block you start on"},
                                            {"Cover", "Lays the block on top of the ground, like snow"},
                                            {"Flatten", "Clears above and fills below, so the ground gets flat"},
                                            {"Erase", "Removes the blocks"}};
    auto show = [mp] {
        int sh = tools::brushShape.load(), mo = tools::brushMode.load();
        if (core::Feature* x = mp->find("brush_shape")) {
            x->actionLabel = kShapes[sh][0];
            x->hint = std::string(kShapes[sh][1]) + ". Press for the next shape";
        }
        if (core::Feature* x = mp->find("brush_mode")) {
            x->actionLabel = kModes[mo][0];
            x->hint = std::string(kModes[mo][1]) + ". Press for the next one";
        }
    };
    show();
    Action(m, "brush_shape", [show](core::Feature&) {
        tools::brushShape = (tools::brushShape.load() + 1) % 4;
        show();
    });
    Action(m, "brush_mode", [show](core::Feature&) {
        tools::brushMode = (tools::brushMode.load() + 1) % 6;
        show();
    });
    Action(m, "brush_block", [mp](core::Feature& f) {
        std::string b = tools::BlockId(f.inputs.empty() ? std::string() : f.inputs[0]);
        if (b.empty()) {
            f.result = "Type a block name first, like stone";
            return;
        }
        BrushPick(*mp, b);
        f.result = "The brush paints with " + b.substr(b.find(':') + 1);
    });
    for (bool all : {false, true})
        Action(m, all ? "brush_undo_all" : "brush_undo", [all](core::Feature& f) {
            if (tools::Me().empty()) return NeedName(f);
            std::vector<std::pair<int, std::array<int, 3>>> back;
            int dim = tools::curDim.load(), n = 0, other = 0;
            {
                std::lock_guard<std::mutex> l(tools::brushLock);
                for (size_t i = tools::strokes.size(); i-- > 0;) {
                    tools::Stroke& k = tools::strokes[i];
                    if (k.stamps.empty()) continue;
                    if (k.dim != dim) {
                        ++other;
                        continue;
                    }
                    back.insert(back.end(), k.stamps.rbegin(), k.stamps.rend());
                    tools::strokes.erase(tools::strokes.begin() + (ptrdiff_t)i);
                    ++n;
                    if (!all) break;
                }
            }
            if (!n) {
                f.result = other ? "You painted that in another dimension, go there first" : "Nothing to undo";
                return;
            }
            for (const auto& k : back)
                tools::Queue("structure load fathom_b" + std::to_string(k.first) + " " + tools::P(k.second[0], k.second[1], k.second[2]));
            f.result = all ? "Took back " + std::to_string(n) + (n == 1 ? " brush stroke" : " brush strokes") : std::string("Took back your last brush stroke");
        });
    tools::ParseSchematics();
    Action(m, "schematic_folder", [](core::Feature& f) {
        std::error_code ec;
        if (tools::schemDir.empty()) {
            f.result = "The folder was not found";
            return;
        }
        fs::create_directories(tools::schemDir, ec);
        ShellExecuteW(nullptr, L"open", tools::schemDir.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
        f.result = "Put your .mcstructure files in this folder, then press Load";
    });
    core::Model* mp2 = &m;
    Action(m, "schematic_reload", [mp2](core::Feature& f) {
        ReloadBuilds(*mp2);
        if (tools::importedCount == 0 && tools::importSkipped.empty()) {
            f.result = "No .mcstructure files in the folder yet";
            return;
        }
        f.result = "Loaded " + std::to_string(tools::importedCount) + (tools::importedCount == 1 ? " build" : " builds") +
                   ". Find them under My builds in Schematics";
        if (!tools::importSkipped.empty())
            f.result += ". Skipped " + std::to_string(tools::importSkipped.size()) + ": " + tools::importSkipped[0];
    });
    for (int how : {1, 4})
        Action(m, how == 1 ? "schematic_rotate" : "schematic_mirror", [how](core::Feature& f) {
            {
                std::lock_guard<std::mutex> l(tools::schemLock);
                if (tools::schemPick < 0) {
                    f.result = "Pick a build first";
                    return;
                }
                int r = tools::schemRot;
                tools::schemRot = how == 1 ? (r & 4) | ((r + 1) & 3) : (r ^ 4);
                if (!tools::schemLocked) tools::schemHas = false;
                f.result = how == 1 ? "Turned a quarter turn" : "Mirrored";
            }
            tools::SavePlace();
        });
    Action(m, "schematic_lock", [](core::Feature& f) {
        {
            std::lock_guard<std::mutex> l(tools::schemLock);
            if (tools::schemPick < 0) {
                f.result = "Pick a build first";
                return;
            }
            if (tools::schemLocked) {
                tools::schemLocked = false;
                f.result = "Picked up. The ghost follows where you look again";
                return;
            }
            if (!tools::schemHas) {
                f.result = "Look at a block first, the ghost shows where it goes";
                return;
            }
            tools::schemLocked = true;
            f.result = "The ghost stays here now. Turn on Easy place or Auto build to build it";
        }
        tools::SavePlace();
    });
    Action(m, "schematic_back", [](core::Feature& f) {
        std::string name;
        f.result = tools::LoadPlace(name) ? name + " is back where you put it last time" : "Put a build down first, then this brings it back next time";
    });
    static const char* const kMoves[] = {"schematic_up", "schematic_down", "schematic_away", "schematic_closer", "schematic_left", "schematic_right"};
    for (int i = 0; i < 6; ++i)
        Action(m, kMoves[i], [i](core::Feature& f) {
            static const int kStep[4][2] = {{0, 1}, {-1, 0}, {0, -1}, {1, 0}};
            int look = tools::lookNow.load();
            {
                std::lock_guard<std::mutex> l(tools::schemLock);
                if (tools::schemPick < 0 || !tools::schemLocked) {
                    f.result = "Press Put it here first, then move it";
                    return;
                }
                if (i < 2) tools::schemLo[1] += i ? -1 : 1;
                else {
                    int d = i == 2 ? look : i == 3 ? (look + 2) & 3 : i == 4 ? (look + 3) & 3 : (look + 1) & 3;
                    tools::schemLo[0] += kStep[d][0];
                    tools::schemLo[2] += kStep[d][1];
                }
            }
            f.result = "Moved one block";
            tools::SavePlace();
        });
    Action(m, "schematic_clear", [](core::Feature& f) {
        std::lock_guard<std::mutex> l(tools::schemLock);
        if (tools::schemPick < 0) {
            f.result = "No ghost is showing";
            return;
        }
        tools::schemPick = -1;
        tools::schemHas = tools::schemLocked = false;
        f.result = "Ghost hidden. Put it back brings it back";
    });
    for (int i = 1; i <= 2; ++i)
        Action(m, i == 1 ? "schem_corner1" : "schem_corner2", [i](core::Feature&) {
            tools::schemMark = true;
            tools::wantCorner = i;
        });
    Action(m, "schematic_save", [](core::Feature& f) {
        {
            std::lock_guard<std::mutex> l(tools::boxLock);
            if (!tools::hasCorner[0] || !tools::hasCorner[1]) {
                f.result = "Set Corner 1 and Corner 2 first";
                return;
            }
        }
        std::lock_guard<std::mutex> l(tools::saveLock);
        tools::saveName = f.inputs.empty() || f.inputs[0].empty() ? std::string("My build") : f.inputs[0];
        f.result = "Saving the box";
    });
    Action(m, "schematic_paste", [](core::Feature& f) {
        if (!ownWorld.load()) {
            f.result = "Only works in your own world";
            return;
        }
        int pick, rot, lo[3];
        bool has;
        {
            std::lock_guard<std::mutex> l(tools::schemLock);
            pick = tools::schemPick;
            rot = tools::schemRot;
            has = tools::schemHas;
            std::memcpy(lo, tools::schemLo, sizeof(lo));
        }
        tools::BuildList list = tools::Builds();
        if (pick < 0 || pick >= (int)list->size()) {
            f.result = "Pick a build first";
            return;
        }
        if (!has) {
            f.result = "Look at a block first, the ghost shows where it goes";
            return;
        }
        if (tools::Me().empty()) return NeedName(f);
        const tools::RBuild& b = (*list)[(size_t)pick];
        int w, d;
        tools::SchemSize(b, rot, w, d);
        int hi[3] = {lo[0] + w - 1, lo[1] + b.h - 1, lo[2] + d - 1};
        std::vector<std::string> lines = tools::SchemLines(b, rot, lo);
        if (lines.size() > 30000) {
            f.result = "This build is too big to place";
            return;
        }
        if (cmd::Pending() + lines.size() > 38000) {
            f.result = "Still building the last one, try again in a moment";
            return;
        }
        tools::SaveUndo(lo, hi);
        std::string fail = "Could not build " + b.name;
        for (size_t i = 0; i < lines.size(); ++i) tools::Queue(lines[i], 0, cmd::Plain, 0, i ? std::string() : fail);
        int secs = (int)(lines.size() / 900);
        f.result = "Building " + b.name + (secs >= 2 ? ", about " + std::to_string(secs + 1) + " seconds" : std::string()) +
                   ". WorldEdit Undo takes it back";
    });
    auto dimGo = [](core::Feature& f, int dim) {
        int x = 0, z = 0;
        if (!tools::FeetXZ(x, z)) {
            f.result = "Your position was not found yet, try again in a moment";
            return;
        }
        if (!tools::Queue("effect @s resistance 30 255 true")) return NeedName(f);
        tools::SaveBack();
        if (dim == 2) {
            x = 60;
            z = 0;
            tools::Queue("execute in the_end run tp @s 60 90 0");
        } else {
            tools::Queue(std::string("execute in ") + tools::DimName(dim) + " run tp @s ~ " + (dim == 1 ? "129" : "260") + " ~");
        }
        tools::LandAt(x, z, dim, "spreadplayers " + std::to_string(x) + " " + std::to_string(z) + " 0 3 @s" + (dim == 1 ? " 110" : ""));
        f.result = std::string("Going to ") + (dim == 1 ? "the Nether" : dim == 2 ? "the End" : "the Overworld") + ". Go back takes you back";
    };
    Action(m, "goto_overworld", [dimGo](core::Feature& f) { dimGo(f, 0); });
    Action(m, "goto_nether", [dimGo](core::Feature& f) { dimGo(f, 1); });
    Action(m, "goto_end", [dimGo](core::Feature& f) { dimGo(f, 2); });
    Action(m, "goto_back", [](core::Feature& f) {
        tools::Back b;
        {
            std::lock_guard<std::mutex> g(tools::landLock);
            b = tools::back;
            tools::land.on = false;
        }
        if (!b.has) {
            f.result = "Use Go to first, then this takes you back to where you were";
            return;
        }
        if (!tools::Queue("effect @s resistance 15 255 true")) return NeedName(f);
        tools::SaveBack();
        char t[160];
        std::snprintf(t, sizeof(t), "execute in %s run tp @s %.2f %.2f %.2f", tools::DimName(b.dim), b.x, b.y, b.z);
        tools::Queue(t);
        f.result = "Going back. Press again to return";
    });
    const char* places[] = {"goto_village", "goto_mansion", "goto_stronghold", "goto_monument", "goto_ancient_city", "goto_trial_chambers", "goto_fortress",
                            "goto_bastion", "goto_end_city"};
    for (int i = 0; i < (int)std::size(places); ++i)
        Action(m, places[i], [i](core::Feature& f) {
            if (!tools::Queue(std::string("locate structure ") + cmd::kPlaces[i].id, 0, cmd::Locate, i)) return NeedName(f);
            tools::SaveBack();
            f.result = std::string("Looking for the nearest ") + cmd::kPlaces[i].name;
        });
    Action(m, "item_duper", [](core::Feature& f) {
        cmd::Push("", 0, cmd::Dupe);
        f.result = "Copying the stack you hold";
    });
    m.duplicateHeld = [] {
        if (!ownWorld.load()) return Note("Only works in your own world");
        cmd::Push("", 0, cmd::Dupe);
    };
    m.items.clear();
    for (const auto& it : mcbe::items::kItems) {
        core::Item x;
        x.id = std::string("minecraft:") + it.id;
        x.name = it.name;
        x.category = it.category;
        m.items.push_back(std::move(x));
    }
    m.categories.assign(std::begin(mcbe::items::kCategories), std::end(mcbe::items::kCategories));
    m.spawn = [](const core::Item& it, int n) {
        if (!ownWorld.load()) return Note("Only works in your own world");
        std::string me = tools::Me();
        if (me.empty() || it.id.empty()) return Note("Your player name was not found yet, try again in a few seconds");
        cmd::Push("give " + me + " " + it.id + " " + std::to_string(std::clamp(n, 1, 6400)), 0, cmd::Plain, 0, "Could not add " + it.name);
    };
    m.lists.erase(std::remove_if(m.lists.begin(), m.lists.end(), [](const core::ListPage& l) { return l.page == kMobPage; }), m.lists.end());
    core::ListPage lp;
    lp.page = kMobPage;
    lp.action = "Spawn";
    lp.icon = ICON_PACKAGE;
    lp.rowIcon = ICON_SKULL;
    lp.maxAmount = 50;
    lp.guarded = true;
    lp.empty = "No mobs found";
    for (const mobs::Pick& p : mobs::kPicks) {
        if (!Spawnable(p)) continue;
        core::Item x;
        x.id = "summon " + MobId(p);
        x.name = p.name;
        x.category = mobs::GroupName(p.group);
        if (std::find(lp.categories.begin(), lp.categories.end(), x.category) == lp.categories.end()) lp.categories.push_back(x.category);
        lp.items.push_back(std::move(x));
    }
    lp.run = [](const core::Item& it, int n) {
        if (!ownWorld.load()) return Note("Only works in your own world");
        if (it.id.size() <= 7 || it.id.rfind("summon ", 0) != 0) return;
        int count = std::clamp(n, 1, 50);
        std::string id = it.id;
        if (id.size() > 3 && id.compare(id.size() - 3, 3, "_v2") == 0) id.resize(id.size() - 3);
        for (int i = 0; i < count; ++i) {
            int ring = i / 8, slot = i % 8;
            float side = count == 1 ? 0.0f : (float)(slot - 3.5f) * 0.6f;
            char at[64];
            std::snprintf(at, sizeof(at), " ^%.1f ^ ^%.1f", side, 3.0f + ring * 1.2f);
            tools::Queue(id + at, 0, cmd::Plain, 0, i ? std::string() : "Could not spawn " + it.name);
        }
        Note("Spawned " + std::to_string(count) + " x " + it.name);
    };
    m.lists.push_back(std::move(lp));
    m.lists.erase(std::remove_if(m.lists.begin(), m.lists.end(), [](const core::ListPage& l) { return l.page == kItemPage; }), m.lists.end());
    core::ListPage ip;
    ip.page = kItemPage;
    ip.action = "Drop in front of me";
    ip.icon = ICON_PACKAGE;
    ip.maxAmount = 64;
    ip.guarded = true;
    ip.empty = "No items found";
    ip.categories.assign(std::begin(mcbe::items::kCategories), std::end(mcbe::items::kCategories));
    for (const auto& it : mcbe::items::kItems) {
        core::Item x;
        x.id = std::string("minecraft:") + it.id;
        x.name = it.name;
        x.category = it.category;
        ip.items.push_back(std::move(x));
    }
    ip.run = [](const core::Item& it, int n) {
        if (!ownWorld.load()) return Note("Only works in your own world");
        cmd::Push(it.id, 0, cmd::Spawn, std::clamp(n, 1, 64), it.name);
        Note("Dropping " + std::to_string(std::clamp(n, 1, 64)) + " x " + it.name);
    };
    m.lists.push_back(std::move(ip));
    auto blockList = [&m](const char* page, const char* action, const char* airDesc, std::function<void(const core::Item&, int)> run) {
        m.lists.erase(std::remove_if(m.lists.begin(), m.lists.end(), [page](const core::ListPage& l) { return l.page == page; }), m.lists.end());
        core::ListPage bp;
        bp.page = page;
        bp.action = action;
        bp.icon = ICON_CHECK;
        bp.rowIcon = ICON_BOX;
        bp.maxAmount = 1;
        bp.empty = "No blocks found";
        core::Item air;
        air.id = "minecraft:air";
        air.name = "Air";
        air.category = "Special";
        air.desc = airDesc;
        bp.items.push_back(air);
        bp.categories.push_back("Special");
        bp.categories.push_back("Blocks");
        for (const auto& it : mcbe::items::kItems) {
            if (std::string(it.category) != "Blocks") continue;
            core::Item x;
            x.id = std::string("minecraft:") + it.id;
            x.name = it.name;
            x.category = it.category;
            bp.items.push_back(std::move(x));
        }
        bp.run = std::move(run);
        m.lists.push_back(std::move(bp));
    };
    blockList(kBrushPage, "Brush with this", "Paints nothing: the brush removes blocks", [mp](const core::Item& it, int) {
        BrushPick(*mp, it.id);
        Note("The brush paints with " + it.name + ". Turn on BrushTool and hold your place button");
    });
    blockList(kFillPage, "Fill the box", "Clears the box", [](const core::Item& it, int) {
        if (!ownWorld.load()) return Note("Only works in your own world");
        int lo[3], hi[3];
        {
            std::lock_guard<std::mutex> l(tools::boxLock);
            if (!tools::hasCorner[0] || !tools::hasCorner[1]) return Note("Set Corner 1 and Corner 2 first");
        }
        tools::Box(lo, hi);
        if ((int64_t)(hi[0] - lo[0] + 1) * (hi[1] - lo[1] + 1) * (hi[2] - lo[2] + 1) > 1000000) return Note("The box is too big: at most 1,000,000 blocks");
        if (tools::Me().empty()) return Note("Your name was not found yet, try again in a moment");
        tools::SaveUndo(lo, hi);
        tools::FillBox(lo, hi, it.id);
        Note("Filling the box with " + it.name + ". Undo takes it back");
    });
    SchemList(m);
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
    fXrayOpacity = get("xray_dim");
    fXraySee = get("xray_see");
    fReachShow = get("infinite_reach_show");
    fPerf = get("performance");
    fPerfChunks = get("performance_chunks");
    fBrushRate = get("brush_rate");
    fBrushHeld = get("brush_use_held");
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
    fAura = get("killaura");
    fAuraRange = get("killaura_range");
    fAuraSpeed = get("killaura_speed");
    fTrigger = get("triggerbot");
    fAim = get("aimassist");
    fAimStrength = get("aimassist_strength");
    fClicker = get("autoclicker");
    fClickerSpeed = get("autoclicker_cps");
    fTPlayers = get("target_players");
    fTMonsters = get("target_monsters");
    fTAnimals = get("target_animals");
    fTSkip = get("target_skip_team");
    fReach = get("reach");
    fReachDist = get("reach_distance");
    fHitbox = get("hitbox");
    fHitboxSize = get("hitbox_size");
    fCrit = get("criticals");
    fCritLow = get("criticals_low");
    fTrigSpeed = get("triggerbot_speed");
    fHitboxShow = get("hitbox_show");
    fVelocity = get("velocity");
    fVelocityKb = get("velocity_knockback");
    fScaffold = get("scaffold");
    fAirPlace = get("airplace");
    fFastPlace = get("fastplace");
    fFastBreak = get("fastbreak");
    fFastBreakSpeed = get("fastbreak_speed");
    fInsta = get("instabreak");
    fNuker = get("nuker");
    fNukerRange = get("nuker_range");
    fInfReach = get("infinite_reach");
    fAutoTool = get("autotool");
    fPhase = get("phase");
    fWorldEdit = get("worldedit");
    fSchemOpacity = get("schematic_opacity");
    fSchemEasy = get("schematic_easy");
    fSchemAuto = get("schematic_auto");
    fSchemSpeed = get("schematic_speed");
    fSchemCheck = get("schematic_check");
    fSchemHud = get("schematic_hud");
    fSchemStep = get("schematic_step");
    fSteal = get("cheststealer");
    fBlink = get("blink");
    fSpam = get("chat_spammer");
    fSpamMsg = get("chat_message");
    fSpamDelay = get("chat_delay");
    fArmor = get("autoarmor");
    fSchemLayer = get("schematic_layer");
    fBrush = get("brush");
    fBrushSize = get("brush_size");
    fTpClick = get("teleport_click");
    WireWorld(m);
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
    for (core::Feature* f : {fSpeed, fSpeedAmount, fWalk, fSprintSpeed}) ready(f, prep && tick && targets[tMoveRel].hooked, noTick);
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
    for (core::Feature* f : {fXray, fXrayRange, fXrayOpacity, fXraySee, get("xray_pick"), fStorage, fStorageRange, get("storage_pick")}) ready(f, prep, changed);
    for (core::Feature* f : orePick) ready(f, prep, changed);
    for (core::Feature* f : storePick) ready(f, prep, changed);
    for (const char* id : {"we_tools", "schematics", "goto", "brush_tools"}) ready(get(id), true, changed);
    for (const char* id : {"schematic_pick", "schematic_opacity", "schematic_layer", "schematic_rotate", "schematic_mirror", "schematic_clear", "schematic_lock",
                           "schematic_back", "schematic_up", "schematic_down", "schematic_away", "schematic_closer", "schematic_left", "schematic_right",
                           "schematic_check", "schematic_hud", "schematic_step", "schem_corner1", "schem_corner2", "schematic_save"})
        ready(get(id), prep, changed);
    for (const char* id : {"schematic_easy", "schematic_auto", "schematic_speed"})
        ready(get(id), prep && targets[tFeed].hooked && targets[tStartBuild].ok && targets[tStopBuild].ok && targets[tSelectSlot].ok, changed);
    bool clicks = prep && targets[tFeed].hooked;
    for (core::Feature* f : {fAura, fAuraRange, fAuraSpeed, fTrigger, fAim, fAimStrength, fClicker, fClickerSpeed, fTPlayers, fTMonsters, fTAnimals, fTSkip})
        ready(f, clicks, changed);
    ready(fCrit, clicks && KeyOk(keyJump), "Your jump key is a mouse button, so Criticals can't hop for you");
    ready(fCritLow, clicks && KeyOk(keyJump) && tick, "Your jump key is a mouse button, so Criticals can't hop for you");
    ready(fTrigSpeed, clicks, changed);
    ready(fHitboxShow, prep && targets[tPickRadius].hooked, changed);
    ready(fPerf, prep, changed);
    ready(fPerfChunks, prep && targets[tViewDist].hooked && targets[tViewApply].ok, changed);
    ready(fReach, prep && reach::patched, changed);
    ready(fReachDist, prep && reach::patched, changed);
    ready(fHitbox, prep && targets[tPickRadius].hooked, changed);
    ready(fHitboxSize, prep && targets[tPickRadius].hooked, changed);
    ready(fVelocity, prep && targets[tKnockback].hooked, changed);
    ready(fVelocityKb, prep && targets[tKnockback].hooked, changed);
    ready(fFastPlace, prep && targets[tFeed].hooked && targets[tStartBuild].ok && targets[tStopBuild].ok, changed);
    ready(fScaffold, prep && targets[tStartBuild].ok && targets[tStopBuild].ok, changed);
    ready(fAutoTool, prep && targets[tDestroySpeed].ok && targets[tSelectSlot].ok, changed);
    ready(fPhase, prep && tick && targets[tFetch].hooked, noTick);
    bool runner = prep && cmd::Ready() && targets[tSubTick].hooked;
    const char* noRunner = "The game's command code changed, so this can't work in this version yet";
    for (core::Feature* f : {fAirPlace, fFastBreak, fFastBreakSpeed, fInsta, fNuker, fNukerRange, fInfReach, fWorldEdit, fBrush, fBrushSize, fTpClick, fBrushRate})
        ready(f, runner, noRunner);
    for (const char* id : {"we_fill_held", "we_walls", "we_hollow", "we_clear", "we_pick", "brush_pick", "brush_undo", "brush_undo_all", "brush_block", "brush_use_held", "brush_shape", "brush_mode"})
        ready(get(id), runner, noRunner);
    for (const char* id : {"we_corner1", "we_corner2", "we_fill", "we_replace", "we_copy", "we_paste", "we_undo", "gamemode_survival", "gamemode_creative",
                           "gamemode_adventure", "gamemode_spectator", "add_items", "spawn_mobs", "goto_overworld", "goto_nether", "goto_end"})
        ready(get(id), runner, noRunner);
    for (const char* id : {"goto_village", "goto_mansion", "goto_stronghold", "goto_monument", "goto_ancient_city", "goto_trial_chambers", "goto_fortress",
                           "goto_bastion", "goto_end_city"})
        ready(get(id), runner && targets[tLocateOut].hooked, noRunner);
    ready(get("item_duper"), runner && targets[tItemCopy].ok, noRunner);
    ready(get("schematic_paste"), runner, noRunner);
    ready(get("goto_back"), runner, noRunner);
    ready(get("schematic_folder"), true, nullptr);
    ready(get("schematic_reload"), true, nullptr);
    ready(fReachShow, runner, noRunner);
    bool stacks = runner && targets[tItemCopy].ok;
    ready(fSteal, stacks && targets[tBlockEntity].ok && targets[tActorBlocks].ok, noRunner);
    ready(fArmor, stacks && targets[tArmorSlot].ok && targets[tArmorBox].ok, noRunner);
    ready(get("spawn_items"), stacks && targets[tStackMake].ok, noRunner);
    ready(fBlink, targets[tPaipSend].hooked && Val<uintptr_t>(base + net::kPaipVtable) == base + net::kPaipFree, changed);
    bool chat = targets[tPaipSend].hooked && targets[tTextRecv].hooked && (targets[tChatMake].ok || (targets[tChatBox].ok && targets[tChatModel].hooked));
    ready(fSpam, chat, changed);
    ready(fSpamMsg, chat, changed);
    ready(fSpamDelay, chat, changed);
}

void Frame(core::Model& m, ui::Menu& menu) {
    if (keptCheckAt && Now() - keptCheckAt > 60000) KeptCheckClear();
    KeepUnselected(m);
    UpdateWorld(m, menu);
    Sync(m);
    if (tools::schemReload.exchange(false)) ReloadBuilds(m);
    {
        std::lock_guard<std::mutex> l(tools::schemLock);
        LockLabel(m, tools::schemLocked);
    }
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
        if (!btnUse.load() && (int)w == keyUse.load()) {
            if (l & (1 << 30)) {
                if (tools::swallowRight.load()) return true;
            } else if (tools::UseDown()) {
                return true;
            }
        }
        if (!btnAttack.load() && (int)w == keyAttack.load() && !(l & (1 << 30)) && tools::infReachOn.load() && ownWorld.load() &&
            tools::lookKind.load() == 3 && Gameplay())
            tools::wantFarBreak = true;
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
        if (!btnUse.load() && (int)w == keyUse.load() && tools::UseUp()) return true;
        if ((int)w == forwardKey) {
            forwardDown = false;
            SprintUp();
        }
        break;
    case WM_KILLFOCUS:
    case WM_ACTIVATEAPP:
        forwardDown = false;
        SprintUp();
        tools::UseUp();
        combat::rightDown = false;
        break;
    }
    return false;
}

void SetFolder(const std::wstring& folder) { tools::schemDir = folder.empty() ? std::wstring() : folder + L"\\schematics"; }

void LoadKept(core::Model& m, const std::wstring& folder) {
    keptCheck = folder.empty() ? std::wstring() : folder + L"\\kept_check.txt";
    KeepLoad(m);
    wasUnselected = m.unselected;
    seenClears = m.clears;
}

bool HasKept() { return KeepAny(); }

void KeptView(core::Model& m) { KeepView(m); }

std::vector<std::string> TakeNotes() {
    std::lock_guard<std::mutex> g(noteLock);
    std::vector<std::string> out;
    out.swap(notes);
    return out;
}

void BeginUnload() { unloading = true; }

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
    combat::auraOn = combat::triggerOn = combat::aimOn = combat::clickerOn = combat::critOn = false;
    hitboxOn = velocityOn = false;
    combat::hitboxWant = false;
    fightWant = false;
    tools::scaffoldOn = tools::airPlaceOn = tools::fastPlaceOn = tools::fastBreakOn = tools::instaOn = tools::nukerOn = tools::infReachOn = false;
    tools::autoToolOn = tools::boxOn = tools::brushOn = tools::tpClickOn = false;
    tools::schemEasy = tools::schemAuto = false;
    cmd::stealOn = cmd::armorOn = false;
    net::Stop();
    phaseOn = false;
    if (keptCheckAt) KeptCheckClear();
    cmd::Clear();
    reach::Set(false, 3.0f);
    for (int i = 0; i < 50 && (heldSides.load() || serverTimerWritten.load() != 0 || combat::busy.load()) && Now() - prepAt.load() < 500; ++i) Sleep(10);
    for (int i = 0; i < 20 && timerWritten != 0 && Now() - prepAt.load() < 500; ++i) Sleep(10);
    perfOn = false;
    for (int i = 0; i < 50 && viewLimit.load() != 0 && Now() - prepAt.load() < 500; ++i) Sleep(10);
    seethru::want = false;
    if (seethru::on.exchange(false)) {
        seethru::rebuild = true;
        for (int i = 0; i < 50 && seethru::rebuild.load() && Now() - prepAt.load() < 500; ++i) Sleep(10);
    }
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
    reach::Unpatch();
    Sleep(50);
    for (int i = 0; i < 300 && inHook.load() > 0; ++i) Sleep(10);
    net::Drop();
    if (keptCheckAt.load()) KeptCheckClear();
    return inHook.load() == 0;
}

}

