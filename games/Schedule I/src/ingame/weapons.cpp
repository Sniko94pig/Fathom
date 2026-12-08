#include "ingame/cheats.h"
#include "ingame/log.h"
#include <atomic>
#include <cmath>
#include <string>

namespace schedule1 {

namespace {

using il2::Class;
using il2::Method;
using il2::Object;
using un::Fld;
using un::Vec3;

const float kAimCone = 0.70710678f;
const float kDefaultRange = 100.0f;

struct Refs {
    Class *gun = nullptr, *shotgun = nullptr, *inventory = nullptr, *intItem = nullptr;
    Fld gItem, gMag, gRange, gReloading, invEquip, iValue;
    Method *fire = nullptr, *bullets = nullptr, *shotBullets = nullptr, *spread = nullptr, *jolt = nullptr, *change = nullptr,
           *setValue = nullptr;
} R;

struct Avail {
    bool ammo = false, recoil = false, aim = false;
} A;

std::atomic<bool> ammoOn{false}, recoilOn{false}, aimOn{false};
std::atomic<bool> aimPolice{false}, aimBenzies{false}, aimDealers{false}, aimCustomers{false}, aimOthers{false};
int firing = 0;

using VoidFn = void (*)(Object*, const void*);
using SpreadFn = Vec3* (*)(Vec3*, const Vec3*, float, const void*);
using ArrFn = Object* (*)(Object*, const void*);
using IntFn = void (*)(Object*, int, const void*);

VoidFn oFire = nullptr, oJolt = nullptr;
SpreadFn oSpread = nullptr;
ArrFn oBullets = nullptr, oShotBullets = nullptr;
IntFn oChange = nullptr;

struct FireScope {
    FireScope() { ++firing; }
    ~FireScope() { --firing; }
};

bool Inst(const Fld& f) { return f && !f.isStatic; }

bool Is(Class* k, Class* parent) { return k && parent && (k == parent || il2::IsSubclass(k, parent)); }

bool Wanted(NpcKind k) {
    switch (k) {
    case NpcKind::Police: return aimPolice.load();
    case NpcKind::Benzies: return aimBenzies.load();
    case NpcKind::Dealer: return aimDealers.load();
    case NpcKind::Customer: return aimCustomers.load();
    default: return aimOthers.load();
    }
}

bool Clear(Vec3 eye, Vec3 at) {
    Vec3 d = un::Sub(at, eye);
    float len = un::Len(d);
    if (len < 0.8f) return true;
    un::RayHit h;
    return !un::Raycast(eye, un::Mul(d, 1.0f / len), len - 0.6f, h, ~(1 << 2), 1);
}

bool PickTarget(Object* gun, Vec3 eye, Vec3 fwd, Vec3& aimAt) {
    float range = un::Val<float>(gun, R.gRange, kDefaultRange);
    if (!std::isfinite(range) || range <= 1.0f) range = kDefaultRange;
    float best = kAimCone;
    bool found = false;
    for (Object* npc : Npcs()) {
        if (!npc || !Wanted(KindOf(npc))) continue;
        Vec3 p = un::Position(npc);
        Vec3 rough = un::Sub(p, eye);
        float rd = un::Len(rough);
        if (!std::isfinite(rd) || rd > range + 3.0f) continue;
        if (!NpcUp(npc)) continue;
        Vec3 chest;
        if (!NpcChest(npc, chest)) continue;
        Vec3 d = un::Sub(chest, eye);
        float dist = un::Len(d);
        if (dist < 0.5f || dist > range) continue;
        float c = un::Dot(un::Mul(d, 1.0f / dist), fwd);
        if (c <= best || !Clear(eye, chest)) continue;
        best = c;
        aimAt = chest;
        found = true;
    }
    return found;
}

void Steer(Object* gun, Object* arr) {
    if (!arr) return;
    Object* cam = PlayerCameraObj();
    if (!cam) return;
    Vec3 eye = un::Position(cam), fwd = un::Forward(cam);
    Vec3 at;
    if (!PickTarget(gun, eye, fwd, at)) return;
    Vec3 to = un::Norm(un::Sub(at, eye));
    size_t n = il2::Length(arr);
    Vec3* v = (Vec3*)il2::Data(arr);
    if (!v || n == 0 || n > 64) return;
    for (size_t i = 0; i < n; ++i) {
        Vec3 nd = un::Norm(un::Add(to, un::Sub(v[i], fwd)));
        if (un::Len(nd) > 0.5f) v[i] = nd;
    }
}

void HookFire(Object* self, const void* mi) {
    InHook h;
    FireScope scope;
    oFire(self, mi);
}

void HookJolt(Object* self, const void* mi) {
    InHook h;
    if (firing > 0 && recoilOn.load()) return;
    oJolt(self, mi);
}

Vec3* HookSpread(Vec3* ret, const Vec3* dir, float maxAngle, const void* mi) {
    InHook h;
    if (recoilOn.load()) maxAngle = 0.0f;
    return oSpread(ret, dir, maxAngle, mi);
}

void HookChange(Object* self, int change, const void* mi) {
    InHook h;
    if (change < 0 && firing > 0 && ammoOn.load()) return;
    oChange(self, change, mi);
}

Object* HookBullets(Object* self, const void* mi) {
    InHook h;
    Object* r = oBullets(self, mi);
    if (aimOn.load()) Steer(self, r);
    return r;
}

Object* HookShotBullets(Object* self, const void* mi) {
    InHook h;
    Object* r = oShotBullets(self, mi);
    if (aimOn.load()) Steer(self, r);
    return r;
}

Object* EquippedGun() {
    Object* inv = Singleton(R.inventory);
    Object* eq = inv ? un::Ref(inv, R.invEquip) : nullptr;
    if (!eq || !un::Alive(eq) || !Is(il2::ClassOf(eq), R.gun)) return nullptr;
    return eq;
}

void Refill() {
    Object* gun = EquippedGun();
    if (!gun || un::Val<bool>(gun, R.gReloading, false)) return;
    Object* item = un::Ref(gun, R.gItem);
    if (!item) return;
    int mag = un::Val<int>(gun, R.gMag, 0);
    if (mag <= 0 || mag > 1000) return;
    if (un::Val<int>(item, R.iValue, mag) >= mag) return;
    un::Call(R.setValue, item, {&mag});
}

bool Supported(const std::string& id) {
    if (id == "infinite_ammo") return A.ammo;
    if (id == "no_recoil") return A.recoil;
    if (id == "silent_aim" || id == "aim_police" || id == "aim_benzies" || id == "aim_dealers" || id == "aim_customers" ||
        id == "aim_others")
        return A.aim;
    return false;
}

bool Resolve(std::string& err) {
    R.gun = un::C("Assembly-CSharp", "ScheduleOne.Equipping", "Equippable_RangedWeapon");
    R.shotgun = un::C("Assembly-CSharp", "ScheduleOne.Equipping", "Equippable_PumpShotgun");
    R.inventory = un::C("Assembly-CSharp", "ScheduleOne.PlayerScripts", "PlayerInventory");
    R.intItem = un::C("Assembly-CSharp", "ScheduleOne.ItemFramework", "IntegerItemInstance");
    Class* camera = un::C("Assembly-CSharp", "ScheduleOne.PlayerScripts", "PlayerCamera");

    R.gItem = un::F(R.gun, "weaponItem");
    R.gMag = un::F(R.gun, "MagazineSize");
    R.gRange = un::F(R.gun, "Range");
    R.gReloading = un::F(R.gun, "<IsReloading>k__BackingField");
    R.invEquip = un::F(R.inventory, "<Equippable>k__BackingField");
    R.iValue = un::F(R.intItem, "Value");

    R.fire = un::M(R.gun, "Fire", 0);
    R.bullets = un::M(R.gun, "GetBulletDirections", 0);
    R.shotBullets = R.shotgun ? il2::FindMethod(R.shotgun, "GetBulletDirections", 0) : nullptr;
    if (R.shotBullets && il2::MethodPointer(R.shotBullets) == il2::MethodPointer(R.bullets)) R.shotBullets = nullptr;
    R.spread = un::M(R.gun, "SpreadDirection", 2);
    R.jolt = un::M(camera, "JoltCamera", 0);
    R.change = un::M(R.intItem, "ChangeValue", 1);
    R.setValue = un::M(R.intItem, "SetValue", 1);

    A.ammo = R.gun && Inst(R.gItem) && Inst(R.gMag) && Inst(R.invEquip) && Inst(R.iValue) && R.setValue;
    A.recoil = R.gun && (R.spread || (R.fire && R.jolt));
    A.aim = R.gun && R.bullets && NpcsReady() && un::E.raycast;

    bool any = A.ammo || A.recoil || A.aim;
    if (!A.ammo) LOG("Guns: infinite ammo is not available");
    if (!A.recoil) LOG("Guns: no recoil is not available");
    if (!A.aim) LOG("Guns: silent aim is not available");
    if (!any) err = "the game's guns were not found";
    return any;
}

bool Start(std::string& err) {
    std::string why;
    bool fired = R.fire && Hook(R.fire, (void*)&HookFire, (void**)&oFire, "gun fire");
    if (A.ammo && fired && R.change) Hook(R.change, (void*)&HookChange, (void**)&oChange, "gun ammo");
    if (A.recoil) {
        bool ok = false;
        std::string w1, w2;
        if (R.spread && Hook(R.spread, (void*)&HookSpread, (void**)&oSpread, "gun spread", &w1)) ok = true;
        if (fired && R.jolt && Hook(R.jolt, (void*)&HookJolt, (void**)&oJolt, "gun kick", &w2)) ok = true;
        if (!ok) {
            A.recoil = false;
            Broken("no_recoil", !w1.empty() ? w1 : w2);
        }
    }
    if (A.aim) {
        if (Hook(R.bullets, (void*)&HookBullets, (void**)&oBullets, "gun aim", &why)) {
            if (R.shotBullets) Hook(R.shotBullets, (void*)&HookShotBullets, (void**)&oShotBullets, "shotgun aim");
        } else {
            A.aim = false;
            for (const char* id : {"silent_aim", "aim_police", "aim_benzies", "aim_dealers", "aim_customers", "aim_others"}) Broken(id, why);
        }
    }
    if (!A.ammo && !A.recoil && !A.aim) err = "nothing could be attached";
    return A.ammo || A.recoil || A.aim;
}

void Tick(const Ctx& c) {
    bool live = c.inWorld && !c.stopping && c.player && c.cheats;
    ammoOn = live && A.ammo && c.s.On("infinite_ammo");
    recoilOn = live && A.recoil && c.s.On("no_recoil");
    aimOn = live && A.aim && c.s.On("silent_aim");
    aimPolice = c.s.On("aim_police");
    aimBenzies = c.s.On("aim_benzies");
    aimDealers = c.s.On("aim_dealers");
    aimCustomers = c.s.On("aim_customers");
    aimOthers = c.s.On("aim_others");
    if (ammoOn.load()) Refill();
}

void Release(const Ctx&) {
    ammoOn = false;
    recoilOn = false;
    aimOn = false;
}

}

const Group& WeaponGroup() {
    static Group g{"Guns", &Resolve, &Supported, &Tick, nullptr, &Release, nullptr, &Start};
    return g;
}

}
