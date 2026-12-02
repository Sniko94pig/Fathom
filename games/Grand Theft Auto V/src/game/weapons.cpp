#include "game/internal.h"
#include "game/mem.h"
#include "game/shv.h"
#include "ingame/log.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <unordered_map>
#include <vector>

namespace gtav {

namespace {

struct Layout {
    bool tried = false;
    bool found = false;
    int pedOff = -1;
    int infoOff = -1;
    int nameOff = -1;
    int clipOff = -1;
    int tbsOff = -1;
    int dmgOff = -1;
    bool shaped = false;
    double nextTry = 0;
    int attempts = 0;
    bool rateBroken = false;
} lay;

struct Original {
    uint32_t weapon = 0;
    float tbs = 0;
    float spread = 0;
    float batchSpread = 0;
    bool tbsSet = false;
    bool spreadSet = false;
    bool batchSet = false;
};

std::unordered_map<uintptr_t, Original> touched;
uintptr_t activeInfo = 0;

struct Seen {
    uint32_t weapon = 0;
    int clip = -1;
    int total = -1;
} seen;

double lastShot = -10.0;

struct Hold {
    uint32_t weapon = 0;
    bool held = false;
    double last = 0;
    double lastReal = 0;
    int real = 0;
} hold;

std::unordered_map<uint32_t, int> fireMode;
std::unordered_map<uint32_t, float> baseGap;
uint32_t noise = 0x9E3779B9u;

float Random() {
    noise ^= noise << 13;
    noise ^= noise >> 17;
    noise ^= noise << 5;
    return (float)(noise & 0xFFFFFF) / (float)0xFFFFFF * 2.0f - 1.0f;
}

uint32_t Selected() { return st.ped ? (uint32_t)n::GET_SELECTED_PED_WEAPON(st.ped) : 0; }

uintptr_t Deref(uintptr_t p) {
    uintptr_t v = 0;
    return mem::Read(p, v) && mem::HeapLike(v) ? v : 0;
}

bool Search(uintptr_t ped, uint32_t w, int clip, float tbs, float dmg) {
    static const int kNameOffs[] = {0x10, 0x8, 0xC, 0x14, 0x18};
    std::vector<uint8_t> block(0x480);
    for (int po = 0x10; po < 0x2400; po += 8) {
        uintptr_t mgr = Deref(ped + po);
        if (!mgr) continue;
        for (int io = 0x8; io < 0x80; io += 8) {
            uintptr_t info = Deref(mgr + io);
            if (!info) continue;
            for (int no : kNameOffs) {
                uint32_t h = 0;
                if (!mem::Read(info + no, h) || h != w) continue;
                if (!mem::Copy(block.data(), (const void*)info, block.size())) continue;
                int c = -1, t = -1, d = -1;
                std::vector<int> cs, ts, ds;
                for (int k = 0x20; k + 4 <= 0x300; k += 4) {
                    int32_t iv;
                    std::memcpy(&iv, block.data() + k, 4);
                    if (iv == clip) cs.push_back(k);
                }
                for (int k = 0x40; k + 4 <= (int)block.size(); k += 4) {
                    float fv;
                    std::memcpy(&fv, block.data() + k, 4);
                    if (fv == tbs) ts.push_back(k);
                    if (k < 0x300 && dmg > 0 && fv == dmg) ds.push_back(k);
                }
                bool shaped = false;
                for (int ck : cs)
                    for (int tk : ts)
                        if (tk - ck == 0xCC) {
                            c = ck;
                            t = tk;
                            for (int dk : ds)
                                if (dk - ck == 0x40) {
                                    d = dk;
                                    shaped = true;
                                }
                        }
                if (c < 0 && cs.size() == 1) c = cs[0];
                if (t < 0 && ts.size() == 1) t = ts[0];
                if (t < 0) continue;
                lay.pedOff = po;
                lay.infoOff = io;
                lay.nameOff = no;
                lay.clipOff = c;
                lay.tbsOff = t;
                lay.dmgOff = d;
                lay.shaped = shaped;
                LOG("weapon data found: ped+0x%X -> +0x%X, name +0x%X, clip +0x%X, time between shots +0x%X, damage +0x%X, known shape %d", po,
                    io, no, c, t, d, shaped ? 1 : 0);
                return true;
            }
        }
    }
    return false;
}

uintptr_t InfoFor(uint32_t w) {
    if (!st.ped || !w || !IsGun(w)) return 0;
    uintptr_t ped = (uintptr_t)shv::Address(st.ped);
    if (!ped) return 0;
    int clip = n::GET_WEAPON_CLIP_SIZE(w);
    float tbs = n::GET_WEAPON_TIME_BETWEEN_SHOTS(w);
    float dmg = n::GET_WEAPON_DAMAGE(w, 0);
    if (clip <= 0 || !(tbs > 0.0f)) return 0;
    if (!lay.found) {
        if (st.time < lay.nextTry) return 0;
        lay.tried = true;
        ++lay.attempts;
        lay.nextTry = st.time + 5.0;
        lay.found = Search(ped, w, clip, tbs, dmg);
        if (!lay.found) {
            if (lay.attempts <= 3) LOG("weapon data not found yet (attempt %d)", lay.attempts);
            return 0;
        }
    }
    uintptr_t info = Deref(Deref(ped + lay.pedOff) + lay.infoOff);
    if (!info) return 0;
    uint32_t h = 0;
    if (!mem::Read(info + lay.nameOff, h) || h != w) return 0;
    float t = 0;
    if (!mem::Read(info + lay.tbsOff, t) || std::fabs(t - tbs) > 1e-6f) return 0;
    return info;
}

void RestoreInfo(uintptr_t info) {
    auto it = touched.find(info);
    if (it == touched.end()) return;
    uint32_t h = 0;
    if (mem::Read(info + lay.nameOff, h) && h == it->second.weapon) {
        if (it->second.tbsSet) mem::Write(info + lay.tbsOff, it->second.tbs);
        if (it->second.spreadSet) mem::Write(info + lay.clipOff + 4, it->second.spread);
        if (it->second.batchSet) mem::Write(info + lay.tbsOff - 0x18, it->second.batchSpread);
    }
    touched.erase(it);
}

void RestoreAll() {
    std::vector<uintptr_t> keys;
    for (auto& [k, v] : touched) keys.push_back(k);
    for (uintptr_t k : keys) RestoreInfo(k);
    activeInfo = 0;
}

void TuneTick(uint32_t w) {
    float rate = std::clamp(Value("fire_rate"), 1.0f, 10.0f);
    bool fast = rate > 1.001f;
    bool tight = On("no_spread");
    if (!fast && !tight) {
        if (!touched.empty()) RestoreAll();
        return;
    }
    uintptr_t info = st.alive ? InfoFor(w) : 0;
    if (activeInfo && activeInfo != info) RestoreInfo(activeInfo);
    activeInfo = info;
    if (!info) return;
    Original& o = touched[info];
    o.weapon = w;
    if (fast && !lay.rateBroken) {
        if (!o.tbsSet) {
            float orig = 0;
            if (mem::Read(info + lay.tbsOff, orig) && orig > 0.0f) {
                o.tbs = orig;
                o.tbsSet = true;
            }
        }
        if (o.tbsSet) {
            float want = o.tbs / rate;
            mem::Write(info + lay.tbsOff, want);
            if (std::fabs(n::GET_WEAPON_TIME_BETWEEN_SHOTS(w) - want) > 1e-5f) {
                mem::Write(info + lay.tbsOff, o.tbs);
                o.tbsSet = false;
                lay.rateBroken = true;
                LOG("fire rate: the game did not use the changed value, fire rate is off");
                Note("Fire rate could not change this game's weapons");
            }
        }
    } else if (o.tbsSet) {
        mem::Write(info + lay.tbsOff, o.tbs);
        o.tbsSet = false;
    }
    bool canSpread = false;
    if (lay.shaped && lay.clipOff >= 0) {
        int32_t c = 0;
        canSpread = mem::Read(info + lay.clipOff, c) && c == n::GET_WEAPON_CLIP_SIZE(w);
    }
    if (tight && canSpread) {
        if (!o.spreadSet) {
            float s = 0;
            if (mem::Read(info + lay.clipOff + 4, s) && s >= 0.0f && s <= 30.0f) {
                o.spread = s;
                o.spreadSet = true;
            }
        }
        if (o.spreadSet) mem::Write(info + lay.clipOff + 4, 0.0f);
        if (!o.batchSet) {
            int count = 0;
            float bs = 0;
            if (mem::Read(info + lay.tbsOff - 0x1C, count) && count >= 1 && count <= 32 && mem::Read(info + lay.tbsOff - 0x18, bs) &&
                bs >= 0.0f && bs <= 2.0f) {
                o.batchSpread = bs;
                o.batchSet = true;
            }
        }
        if (o.batchSet) mem::Write(info + lay.tbsOff - 0x18, 0.0f);
    } else {
        if (o.spreadSet) {
            mem::Write(info + lay.clipOff + 4, o.spread);
            o.spreadSet = false;
        }
        if (o.batchSet) {
            mem::Write(info + lay.tbsOff - 0x18, o.batchSpread);
            o.batchSet = false;
        }
    }
}

bool TriggerDown() {
    if (st.menuOpen && st.menuFocused) return false;
    if (st.cutscene || st.switching || n::IS_PAUSE_MENU_ACTIVE() || !n::IS_PLAYER_CONTROL_ON(st.player)) return false;
    if (!n::GET_CURRENT_PED_WEAPON_ENTITY_INDEX(st.ped, 0)) return false;
    if (st.vehicle) {
        if (!n::IS_PLAYER_FREE_AIMING(st.player)) return false;
        return n::IS_CONTROL_PRESSED(0, 69) || n::IS_CONTROL_PRESSED(0, 92);
    }
    return n::IS_CONTROL_PRESSED(0, 24) != 0;
}

float BaseGap(uint32_t w) {
    auto it = baseGap.find(w);
    if (it != baseGap.end()) return it->second;
    float t = 0;
    for (auto& [info, o] : touched)
        if (o.weapon == w && o.tbsSet) t = o.tbs;
    if (!(t > 0.0f)) t = n::GET_WEAPON_TIME_BETWEEN_SHOTS(w);
    if (!(t > 0.0f) || t > 5.0f) t = 0.25f;
    baseGap[w] = t;
    return t;
}

bool Scaled(uint32_t w) {
    if (!lay.found || lay.rateBroken || !activeInfo) return false;
    auto it = touched.find(activeInfo);
    return it != touched.end() && it->second.weapon == w && it->second.tbsSet;
}

void Batch(uint32_t w, int& pellets, float& spread) {
    static const uint32_t shotgun = Joaat("GROUP_SHOTGUN");
    bool scatter = n::GET_WEAPONTYPE_GROUP(w) == shotgun;
    pellets = scatter ? 8 : 1;
    spread = scatter ? 0.06f : 0.0f;
    if (!lay.found || !lay.shaped) return;
    uintptr_t info = InfoFor(w);
    int32_t count = 0;
    float bs = 0;
    if (info && mem::Read(info + lay.tbsOff - 0x1C, count) && count >= 1 && count <= 16) pellets = count;
    if (info && mem::Read(info + lay.tbsOff - 0x18, bs) && bs >= 0.0f && bs <= 0.5f) spread = bs * 0.5f;
}

V3 Muzzle() {
    int gun = n::GET_CURRENT_PED_WEAPON_ENTITY_INDEX(st.ped, 0);
    if (gun && n::DOES_ENTITY_EXIST(gun)) {
        int bone = n::GET_ENTITY_BONE_INDEX_BY_NAME(gun, "gun_muzzle");
        if (bone >= 0) return n::GET_WORLD_POSITION_OF_ENTITY_BONE(gun, bone);
        return n::GET_ENTITY_COORDS(gun, false);
    }
    return n::GET_PED_BONE_COORDS(st.ped, 57005, 0, 0, 0);
}

V3 AimPoint() {
    V3 cam = n::GET_FINAL_RENDERED_CAM_COORD();
    V3 dir = RotToDir(n::GET_FINAL_RENDERED_CAM_ROT(2));
    float skip = st.vehicle ? Dist(cam, st.pos) + 2.0f : 0.5f;
    V3 a = Add(cam, Mul(dir, skip)), b = Add(cam, Mul(dir, 1000.0f));
    int handle = n::START_EXPENSIVE_SYNCHRONOUS_SHAPE_TEST_LOS_PROBE(a.x, a.y, a.z, b.x, b.y, b.z, 1 | 2 | 4 | 8 | 16, st.vehicle ? st.vehicle : st.ped, 7);
    int hit = 0, entity = 0;
    shv::NVec3 end{}, normal{};
    if (n::GET_SHAPE_TEST_RESULT(handle, &hit, &end, &normal, &entity) == 2 && hit) return {end.x, end.y, end.z};
    return b;
}

void ExtraShot(uint32_t w) {
    V3 target = AimPoint();
    V3 from = Muzzle();
    V3 d = Norm(Sub(target, from));
    if (Len(d) < 0.5f) return;
    float len = std::max(Dist(from, target) + 1.0f, 5.0f);
    V3 side = Norm(V3{d.y, -d.x, 0.0f});
    if (Len(side) < 0.5f) side = {1, 0, 0};
    V3 up{side.y * d.z - side.z * d.y, side.z * d.x - side.x * d.z, side.x * d.y - side.y * d.x};
    int pellets = 1;
    float spread = 0;
    Batch(w, pellets, spread);
    int damage = std::max(1, (int)std::lround(n::GET_WEAPON_DAMAGE(w, 0)));
    int ignore = st.vehicle ? st.vehicle : st.ped;
    for (int i = 0; i < pellets; ++i) {
        V3 dir = d;
        if (pellets > 1 || spread > 0.0f) dir = Norm(Add(dir, Add(Mul(side, Random() * spread), Mul(up, Random() * spread))));
        V3 to = Add(from, Mul(dir, len));
        n::SHOOT_SINGLE_BULLET_BETWEEN_COORDS_IGNORE_ENTITY(from.x, from.y, from.z, to.x, to.y, to.z, damage, 1, w, st.ped, 1, 0, -1.0f, ignore, 0);
    }
    SilentShots(w, 1);
}

void RapidTick(uint32_t w, int& clip, int& total, int shots) {
    float rate = std::clamp(Value("fire_rate"), 1.0f, 10.0f);
    bool down = rate > 1.001f && st.alive && w && IsGun(w) && TriggerDown() && !n::IS_PED_RELOADING(st.ped);
    if (!down || hold.weapon != w) {
        hold = Hold{};
        hold.weapon = w;
        if (!down) return;
    }
    if (!hold.held) {
        hold.held = true;
        hold.last = st.time;
    }
    if (shots > 0) {
        hold.real += shots;
        hold.last = st.time;
        hold.lastReal = st.time;
    }
    float base = BaseGap(w);
    int& mode = fireMode[w];
    if (hold.real >= 2 && mode != 1) {
        mode = 1;
        LOG("fire rate: weapon %u keeps shooting by itself while the trigger is held", w);
    } else if (mode == 0 && hold.real == 1 && clip > 0 && st.time - hold.lastReal > std::max((double)base * 2.5, 0.4)) {
        mode = 2;
        LOG("fire rate: weapon %u shoots once per click, holding the trigger now keeps it shooting", w);
    }
    if (clip <= 0 || !(mode == 2 || (mode == 1 && !Scaled(w)))) return;
    double gap = std::max((double)std::max(base, 0.12f) / rate, 0.03);
    double since = st.time - hold.last;
    if (since < gap) return;
    int count = std::min(3, (int)(since / gap));
    for (int i = 0; i < count && clip > 0; ++i) {
        ExtraShot(w);
        --clip;
    }
    n::SET_AMMO_IN_CLIP(st.ped, w, clip);
    total = n::GET_AMMO_IN_PED_WEAPON(st.ped, w);
    hold.last = st.time;
    static int told = 0;
    if (told < 3) {
        ++told;
        LOG("fire rate: %d extra shots from weapon %u, %d left in the magazine", count, w, clip);
    }
}

void RecoilTick(uint32_t w, int shots) {
    if (!On("no_recoil") || !st.alive || !IsGun(w)) return;
    if (shots > 0 || n::IS_PED_SHOOTING(st.ped)) lastShot = st.time;
    if (st.time - lastShot > 0.4) return;
    if (n::IS_GAMEPLAY_CAM_SHAKING()) {
        n::SET_GAMEPLAY_CAM_SHAKE_AMPLITUDE(0.0f);
        n::STOP_GAMEPLAY_CAM_SHAKING(1);
    }
}

int CountShots(uint32_t w, int clip, int total, int& byAmmo) {
    int shots = 0;
    if (seen.weapon == w) {
        if (seen.total >= 0 && total >= 0 && total < seen.total) shots = seen.total - total;
        else if (seen.clip >= 0 && clip >= 0 && clip < seen.clip) shots = seen.clip - clip;
    }
    byAmmo = std::min(shots, 6);
    if (shots == 0 && n::IS_PED_SHOOTING(st.ped)) shots = 1;
    return std::min(shots, 6);
}

void AmmoTick(uint32_t w, int& clip, int& total) {
    static const uint32_t unarmed = Joaat("WEAPON_UNARMED");
    if (!st.alive || !w || w == unarmed) return;
    if (On("unlimited_ammo")) {
        int max = 0;
        if (n::GET_MAX_AMMO(st.ped, w, &max) && max > 0 && total != max) {
            n::SET_PED_AMMO(st.ped, w, max, 0);
            total = n::GET_AMMO_IN_PED_WEAPON(st.ped, w);
        }
    }
    if (On("no_reload") && IsGun(w) && !n::IS_PED_RELOADING(st.ped)) {
        int maxClip = n::GET_MAX_AMMO_IN_CLIP(st.ped, w, 1);
        if (maxClip > 0 && clip >= 0 && clip < maxClip && total > clip) {
            int want = std::min(maxClip, total);
            int before = total;
            if (n::SET_AMMO_IN_CLIP(st.ped, w, want)) {
                clip = want;
                int after = n::GET_AMMO_IN_PED_WEAPON(st.ped, w);
                if (after > before) {
                    n::SET_PED_AMMO(st.ped, w, before, 0);
                    after = n::GET_AMMO_IN_PED_WEAPON(st.ped, w);
                    static bool told = false;
                    if (!told) {
                        told = true;
                        LOG("no reload: refilling the magazine added rounds, the total is put back each time");
                    }
                }
                total = after;
            }
        }
    }
}

void RestoreAmmo() {
    if (!st.ped || !st.alive) {
        Note("Restore ammo works when your character is alive");
        return;
    }
    int count = 0;
    for (uint32_t w : KnownWeapons()) {
        if (!n::HAS_PED_GOT_WEAPON(st.ped, w, 0)) continue;
        int max = 0;
        if (n::GET_MAX_AMMO(st.ped, w, &max) && max > 0) n::SET_PED_AMMO(st.ped, w, max, 0);
        int maxClip = n::GET_MAX_AMMO_IN_CLIP(st.ped, w, 1);
        if (maxClip > 0) n::SET_AMMO_IN_CLIP(st.ped, w, maxClip);
        ++count;
    }
    Note(count ? "Ammo refilled for " + std::to_string(count) + " weapons" : "You have no weapons to refill");
}

}

void WeaponsInit() {
    Ready("restore_ammo", true);
    Ready("unlimited_ammo", true);
    Ready("no_reload", true);
    Ready("fire_rate", true);
    Ready("no_recoil", true);
    Ready("no_spread", true);
}

void WeaponsTick() {
    static const uint32_t unarmed = Joaat("WEAPON_UNARMED");
    uint32_t w = st.alive ? Selected() : 0;
    int clip = -1, total = -1, shots = 0, fired = 0;
    if (w && w != unarmed) total = n::GET_AMMO_IN_PED_WEAPON(st.ped, w);
    if (w && IsGun(w)) {
        if (!n::GET_AMMO_IN_CLIP(st.ped, w, &clip)) clip = -1;
        shots = CountShots(w, clip, total, fired);
        if (shots > 0) SilentShots(w, shots);
    }
    RapidTick(w, clip, total, fired);
    AmmoTick(w, clip, total);
    TuneTick(w);
    RecoilTick(w, shots);
    seen.weapon = w;
    seen.clip = clip;
    seen.total = total;
    if (Pressed("restore_ammo")) RestoreAmmo();
    static bool told = false;
    if (!told && lay.attempts >= 3 && !lay.found && (On("no_spread") || Value("fire_rate") > 1.001f)) {
        told = true;
        Note("Fire rate and No spread could not find the weapon data in this game version");
    }
    static bool toldSpread = false;
    if (!toldSpread && lay.found && !lay.shaped && On("no_spread")) {
        toldSpread = true;
        Note("No spread is not available in this game version");
        LOG("no spread: weapon data layout not confirmed");
    }
}

void WeaponsOff() {
    RestoreAll();
    seen = Seen{};
    hold = Hold{};
}

}
