#include "ingame/groups.h"
#include <algorithm>
#include <cmath>
#include <cstring>

namespace tfplayer {

namespace {

using tf::Ctx;
using tf::Object;
using un::Vec3;

un::Fd chGodMode("Cheats", "GodMode");
un::Fn invView("TheForest.Items.Inventory.PlayerInventory", "get_CurrentView", 0);

un::Fd psHealth("PlayerStats", "Health");
un::Fd psHealthTarget("PlayerStats", "HealthTarget");
un::Fd psStamina("PlayerStats", "Stamina");
un::Fd psEnergy("PlayerStats", "Energy");
un::Fd psFullness("PlayerStats", "Fullness");
un::Fd psThirst("PlayerStats", "Thirst");
un::Fd psBodyTemp("PlayerStats", "BodyTemp");
un::Fd psBattery("PlayerStats", "BatteryCharge");
un::Fd psFuel("PlayerStats", "Fuel");
un::Fd psSpray("PlayerStats", "hairSprayFuel");
un::Fd psAir("PlayerStats", "AirBreathing");
un::Fd psArmorTypes("PlayerStats", "CurrentArmorTypes");
un::Fd psArmorHp("PlayerStats", "CurrentArmorHP");
un::Fd psArmorSets("PlayerStats", "ArmorSets");
un::Fn psFrost("PlayerStats", "get_FrostScript", 0);
un::Fd frostCoverage("Frost", "coverage");

un::Fd fuelMax("PlayerStats/FuelData", "MaxFuelCapacity");
un::Fd fuelCur("PlayerStats/FuelData", "CurrentFuel");
un::Fd sprayMax("PlayerStats/hairsprayFuelData", "MaxFuelCapacity");
un::Fd sprayCur("PlayerStats/hairsprayFuelData", "_currentFuel");
un::Fd airLung("PlayerStats/AirBreathingData", "CurrentLungAir");
un::Fd airTimer("PlayerStats/AirBreathingData", "CurrentLungAirTimer");
un::Fd airRebreather("PlayerStats/AirBreathingData", "CurrentRebreatherAir");
un::Fd airRebreatherMax("PlayerStats/AirBreathingData", "MaxRebreatherAirCapacity");
un::Fn airMax("PlayerStats/AirBreathingData", "get_MaxLungAirCapacityFinal", 0);
un::Fn watchReset("System.Diagnostics.Stopwatch", "Reset", 0);
un::Fd setType("PlayerStats/ArmorSet", "Type");
un::Fd setHp("PlayerStats/ArmorSet", "HP");

un::Fd fpWalk("FirstPersonCharacter", "walkSpeed");
un::Fd fpRun("FirstPersonCharacter", "runSpeed");
un::Fd fpStrafe("FirstPersonCharacter", "strafeSpeed");
un::Fd fpCrouch("FirstPersonCharacter", "crouchSpeed");
un::Fd fpSwim("FirstPersonCharacter", "swimmingSpeed");
un::Fd fpJump("FirstPersonCharacter", "jumpHeight");
un::Fd fpMaxVel("FirstPersonCharacter", "storeMaxVelocity");
un::Fd fpFallDamage("FirstPersonCharacter", "allowFallDamage");
un::Fd fpLocked("FirstPersonCharacter", "Locked");
un::Fd fpMoveLocked("FirstPersonCharacter", "MovementLocked");
un::Fn fpGrounded("FirstPersonCharacter", "get_Grounded", 0);
un::Fn fpJumpSpeed("FirstPersonCharacter", "CalculateJumpVerticalSpeed", 0);

un::Fn rbVel("UnityEngine.Rigidbody", "get_velocity", 0);
un::Fn rbSetVel("UnityEngine.Rigidbody", "set_velocity", 1);
un::Fn rbKinematic("UnityEngine.Rigidbody", "get_isKinematic", 0);
un::Fn rbSetKinematic("UnityEngine.Rigidbody", "set_isKinematic", 1);
un::Fn rbSweep("UnityEngine.Rigidbody", "SweepTest",
               {"UnityEngine.Vector3", "UnityEngine.RaycastHit&", "System.Single", "UnityEngine.QueryTriggerInteraction"});
un::Fd fpCapsule("FirstPersonCharacter", "capsule");
un::Fd fpLayers("FirstPersonCharacter", "CollisionLayers");
un::Fn colBounds("UnityEngine.Collider", "get_bounds", 0);
un::Fn physRay("UnityEngine.Physics", "Raycast",
               {"UnityEngine.Vector3", "UnityEngine.Vector3", "UnityEngine.RaycastHit&", "System.Single", "System.Int32",
                "UnityEngine.QueryTriggerInteraction"});

const int kW = 119, kA = 97, kS = 115, kD = 100, kSpace = 32, kLeftShift = 304, kLeftCtrl = 306;
const float kFlyBase = 8.0f;

const char* const kRows[] = {"godmode",
                             "unlimited_health",
                             "unlimited_stamina",
                             "unlimited_energy",
                             "no_hunger",
                             "no_thirst",
                             "stable_body_temp",
                             "unlimited_lung",
                             "restore_health",
                             "restore_hunger",
                             "restore_hydration",
                             "restore_rest",
                             "restore_lung",
                             "restore_temperature",
                             "unbreakable_armor",
                             "unlimited_battery",
                             "unlimited_chainsaw_fuel",
                             "unlimited_hairspray",
                             "noclip",
                             "fly",
                             "fly_speed",
                             "no_fall_damage",
                             "unlimited_jumps",
                             "walk_speed",
                             "run_speed",
                             "swim_speed",
                             "jump_height"};

tf::Flag godFlag;
tf::Flag fallFlag;
tf::Scaled walkS, strafeS, crouchS, runS, swimS, jumpS, maxVelS;

struct Kinematic {
    un::Hold rb;
    bool held = false;
    bool base = false;
} kin;

bool flying = false;
bool spaceWas = false;
double fallGuardUntil = 0;

bool Bool(un::Fn& fn, Object* self, bool fallback = false) { return fn.ok() ? fn.Bool(self, {}, fallback) : fallback; }

void Raise(Object* o, un::Fd& f, float want) {
    if (!o || !f.ok()) return;
    float cur = f.Get<float>(o, want);
    if (!(cur >= want)) f.Set<float>(o, want);
}

void Lower(Object* o, un::Fd& f, float want) {
    if (!o || !f.ok()) return;
    float cur = f.Get<float>(o, want);
    if (!(cur <= want)) f.Set<float>(o, want);
}

void FullHealth(Object* st) {
    Raise(st, psHealth, 100.0f);
    Raise(st, psHealthTarget, 100.0f);
}

void FullLung(Object* st, bool rebreather) {
    Object* air = tf::FieldObj(st, psAir);
    if (!air) return;
    float mx = airMax.ok() ? airMax.Val<float>(air, {}, 0.0f) : 0.0f;
    if (mx > 0.0f && std::isfinite(mx)) Raise(air, airLung, mx);
    Object* watch = airTimer.Ref(air);
    if (watch && watchReset.ok()) watchReset.Call(watch);
    if (rebreather) {
        float rmx = airRebreatherMax.Get<float>(air, 0.0f);
        if (rmx > 0.0f) Raise(air, airRebreather, rmx);
    }
}

void Warm(Object* st, bool frost) {
    Raise(st, psBodyTemp, 37.0f);
    if (!frost || !psFrost.ok()) return;
    Object* fr = psFrost.Call(st);
    if (un::Alive(fr) && frostCoverage.ok() && frostCoverage.Get<float>(fr, 0.0f) > 0.0f) frostCoverage.Set<float>(fr, 0.0f);
}

int ArmorSetIndex(int type) {
    switch (type) {
    case 1: return 0;
    case 2: return 1;
    case 4: return 2;
    case 8: return 3;
    case 16: return 4;
    case 9: return 5;
    default: return -1;
    }
}

void KeepArmor(Object* st) {
    Object* types = psArmorTypes.Ref(st);
    Object* hp = psArmorHp.Ref(st);
    Object* sets = psArmorSets.Ref(st);
    if (!types || !hp || !sets) return;
    size_t n = std::min(mono::Length(types), mono::Length(hp));
    size_t ns = mono::Length(sets);
    int* t = (int*)mono::Data(types, 4);
    int* h = (int*)mono::Data(hp, 4);
    if (!t || !h) return;
    for (size_t i = 0; i < n && i < 64; ++i) {
        int idx = ArmorSetIndex(t[i]);
        if (idx < 0 || (size_t)idx >= ns) continue;
        Object* set = mono::At(sets, (size_t)idx);
        if (!set) continue;
        int mx = setHp.Get<int>(set, 0);
        if (mx > 0 && mx < 100000 && h[i] < mx) h[i] = mx;
    }
}

void KeepFuel(Object* st) {
    Object* f = tf::FieldObj(st, psFuel);
    if (!f) return;
    float mx = fuelMax.Get<float>(f, 0.0f);
    if (mx > 0.0f && std::isfinite(mx)) Raise(f, fuelCur, mx);
}

void KeepSpray(Object* st) {
    Object* f = tf::FieldObj(st, psSpray);
    if (!f) return;
    float mx = sprayMax.Get<float>(f, 0.0f);
    if (mx > 0.0f && std::isfinite(mx)) Raise(f, sprayCur, mx);
}

void Vitals(const Ctx& c) {
    Object* st = c.ready() ? c.w->stats : nullptr;
    bool alive = st && !c.w->dead;
    tf::SetFlag(nullptr, chGodMode, true, alive && c.on("godmode") && c.gameCheats(), godFlag);
    if (!alive) return;
    if (c.on("unlimited_health")) FullHealth(st);
    if (c.on("unlimited_energy")) Raise(st, psEnergy, 100.0f);
    if (c.on("unlimited_stamina")) {
        float cap = psEnergy.Get<float>(st, 100.0f);
        if (cap > 0.0f && std::isfinite(cap)) Raise(st, psStamina, cap);
    }
    if (c.on("no_hunger")) Raise(st, psFullness, 1.0f);
    if (c.on("no_thirst")) Lower(st, psThirst, 0.0f);
    if (c.on("stable_body_temp")) Warm(st, false);
    if (c.on("unlimited_lung")) FullLung(st, true);
    if (c.on("unbreakable_armor")) KeepArmor(st);
    if (c.on("unlimited_battery")) Raise(st, psBattery, 100.0f);
    if (c.on("unlimited_chainsaw_fuel")) KeepFuel(st);
    if (c.on("unlimited_hairspray")) KeepSpray(st);
}

void Speeds(const Ctx& c) {
    Object* fp = c.ready() ? c.w->fp : nullptr;
    float walk = c.value("walk_speed", 1.0f), run = c.value("run_speed", 1.0f), swim = c.value("swim_speed", 1.0f);
    float jump = c.value("jump_height", 1.0f);
    tf::Scale(fp, fpWalk, walk, walkS);
    tf::Scale(fp, fpStrafe, walk, strafeS);
    tf::Scale(fp, fpCrouch, walk, crouchS);
    tf::Scale(fp, fpRun, run, runS);
    tf::Scale(fp, fpSwim, swim, swimS);
    tf::Scale(fp, fpJump, jump, jumpS);
    tf::Scale(fp, fpMaxVel, std::max({walk, run, swim, 1.0f}), maxVelS);
}

Vec3 Velocity(Object* rb) { return rbVel.ok() ? rbVel.Val<Vec3>(rb, {}, Vec3{}) : Vec3{}; }

void SetVelocity(Object* rb, Vec3 v) {
    if (rb && rbSetVel.ok() && un::Finite(v)) rbSetVel.Call(rb, {&v});
}

void SetKinematic(Object* rb, bool on) {
    uint8_t v = on ? 1 : 0;
    rbSetKinematic.Call(rb, {&v});
}

void HoldKinematic(Object* rb) {
    if (!rb || !rbKinematic.ok() || !rbSetKinematic.ok()) return;
    if (kin.held && kin.rb.get() != rb) {
        kin.rb.reset();
        kin.held = false;
    }
    if (!kin.held) {
        kin.held = true;
        kin.rb.set(rb);
        kin.base = Bool(rbKinematic, rb);
    }
    if (!Bool(rbKinematic, rb)) SetKinematic(rb, true);
}

void DropKinematic(bool gameLocked) {
    if (!kin.held) return;
    Object* rb = kin.rb.get();
    if (!gameLocked && un::Alive(rb) && !kin.base && Bool(rbKinematic, rb)) {
        SetKinematic(rb, false);
        SetVelocity(rb, Vec3{});
    }
    kin.rb.reset();
    kin.held = false;
}

Vec3 MoveInput(const Ctx& c) {
    if (c.menuOpen || c.typing) return {};
    const tf::World& w = *c.w;
    if (w.inventory && invView.ok() && invView.Val<int>(w.inventory, {}, 2) != 2) return {};
    Vec3 fwd = un::Norm(w.camForward), right = un::Norm(w.camRight);
    Vec3 d{};
    if (tf::KeyHeld(kW)) d = un::Add(d, fwd);
    if (tf::KeyHeld(kS)) d = un::Sub(d, fwd);
    if (tf::KeyHeld(kD)) d = un::Add(d, right);
    if (tf::KeyHeld(kA)) d = un::Sub(d, right);
    if (tf::KeyHeld(kSpace)) d.y += 1.0f;
    if (tf::KeyHeld(kLeftCtrl)) d.y -= 1.0f;
    d = un::Norm(d);
    float speed = kFlyBase * std::clamp(c.value("fly_speed", 1.0f), 0.05f, 20.0f);
    if (tf::KeyHeld(kLeftShift)) speed *= 3.0f;
    return un::Mul(d, speed * c.dt);
}

struct Hit {
    Vec3 point, normal;
    int face = 0;
    float distance = 0;
    float uv[2] = {0, 0};
    void* collider = nullptr;
    char pad[16] = {};
};

bool Sweep(Object* rb, Vec3 dir, float dist, Hit& hit) {
    if (!rbSweep.ok() || dist <= 0.0f) return false;
    int ignoreTriggers = 1;
    std::memset(&hit, 0, sizeof(hit));
    return rbSweep.Bool(rb, {&dir, &hit, &dist, &ignoreTriggers});
}

Vec3 Slide(Object* rb, Vec3 delta) {
    const float skin = 0.05f;
    Vec3 out{};
    Vec3 left = delta;
    for (int i = 0; i < 3; ++i) {
        float len = un::Len(left);
        if (len < 1e-4f) break;
        Vec3 dir = un::Mul(left, 1.0f / len);
        Hit h;
        if (!Sweep(rb, dir, len + skin, h)) {
            out = un::Add(out, left);
            break;
        }
        float go = std::max(0.0f, h.distance - skin);
        out = un::Add(out, un::Mul(dir, go));
        Vec3 rest = un::Mul(dir, len - go);
        Vec3 n = un::Norm(h.normal);
        rest = un::Sub(rest, un::Mul(n, un::Dot(rest, n)));
        left = rest;
    }
    return out;
}

struct Box {
    Vec3 center, extents;
};

Vec3 KeepAboveGround(Object* fp, Vec3 move) {
    if (!physRay.ok() || !colBounds.ok()) return move;
    Object* cap = fpCapsule.Ref(fp);
    if (!un::Alive(cap)) return move;
    Box b = colBounds.Val<Box>(cap, {}, Box{});
    if (!un::Finite(b.center) || !(b.extents.y > 0.1f) || b.extents.y > 5.0f) return move;
    int mask = fpLayers.Get<int>(fp, 0);
    if (mask == 0) mask = ~(1 << 2);
    float top = b.center.y + b.extents.y - 0.15f;
    Vec3 from{b.center.x + move.x, top + std::max(0.0f, move.y), b.center.z + move.z};
    Vec3 down{0, -1, 0};
    float feet = b.center.y - b.extents.y;
    float dist = (from.y - feet) + std::max(0.0f, -move.y) + 0.3f;
    Hit hit;
    std::memset(&hit, 0, sizeof(hit));
    int ignoreTriggers = 1;
    if (!physRay.Bool(nullptr, {&from, &down, &hit, &dist, &mask, &ignoreTriggers}) || !un::Finite(hit.point)) return move;
    float minY = hit.point.y + 0.03f - feet;
    if (move.y < minY && minY < 3.0f) move.y = minY;
    return move;
}

void Movement(const Ctx& c) {
    Object* fp = c.ready() ? c.w->fp : nullptr;
    Object* rb = c.ready() ? c.w->rb : nullptr;
    bool alive = fp && rb && !c.w->dead;
    bool noclip = alive && c.on("noclip");
    bool fly = alive && !noclip && c.on("fly");
    bool gameLocked = fp && (c.w->dead || fpLocked.Get<uint8_t>(fp, 0) != 0 || fpMoveLocked.Get<uint8_t>(fp, 0) != 0);
    bool locked = alive && gameLocked;
    if (noclip || fly) {
        if (!locked) {
            HoldKinematic(rb);
            flying = true;
            Vec3 delta = MoveInput(c);
            if (un::Len(delta) > 1e-5f) {
                Vec3 move = noclip ? delta : KeepAboveGround(fp, Slide(rb, delta));
                if (un::Finite(move)) un::SetPosition(c.w->transform, un::Add(un::Position(c.w->transform), move));
            }
        }
        fallGuardUntil = c.now + 4.0;
    } else if (flying) {
        flying = false;
        DropKinematic(gameLocked);
        fallGuardUntil = c.now + 60.0;
    }
    bool grounded = alive && Bool(fpGrounded, fp, true);
    if (alive && !flying && grounded && fallGuardUntil > c.now + 0.5) fallGuardUntil = c.now + 0.5;
    bool guard = alive && (c.on("no_fall_damage") || c.now < fallGuardUntil);
    if (fallFlag.held) fallFlag.base = false;
    tf::SetFlag(fp, fpFallDamage, false, guard, fallFlag);

    bool space = !c.menuOpen && !c.typing && alive && tf::KeyHeld(kSpace);
    if (alive && !flying && !locked && c.on("unlimited_jumps") && space && !spaceWas && !grounded && fpJumpSpeed.ok()) {
        float vy = fpJumpSpeed.Val<float>(fp, {}, 0.0f);
        if (vy > 0.0f && vy < 200.0f) {
            Vec3 v = Velocity(rb);
            v.y = vy;
            SetVelocity(rb, v);
        }
    }
    spaceWas = space;
}

void ReleaseAll(const Ctx* c) {
    tf::Unflag(godFlag, chGodMode);
    if (fallFlag.held) fallFlag.base = false;
    tf::Unflag(fallFlag, fpFallDamage);
    tf::Unscale(walkS, fpWalk);
    tf::Unscale(strafeS, fpStrafe);
    tf::Unscale(crouchS, fpCrouch);
    tf::Unscale(runS, fpRun);
    tf::Unscale(swimS, fpSwim);
    tf::Unscale(jumpS, fpJump);
    tf::Unscale(maxVelS, fpMaxVel);
    Object* fp = c && c->w && c->w->ready ? c->w->fp : nullptr;
    bool gameLocked = fp && (c->w->dead || fpLocked.Get<uint8_t>(fp, 0) != 0 || fpMoveLocked.Get<uint8_t>(fp, 0) != 0);
    DropKinematic(gameLocked);
    flying = false;
    spaceWas = false;
    fallGuardUntil = 0;
}

}

bool Resolve() { return psHealth.ok() && psStamina.ok() && fpWalk.ok(); }

bool Supported(const std::string& id) {
    for (const char* r : kRows)
        if (id == r) return true;
    return false;
}

bool HostOnly(const std::string&) { return false; }

bool SoloOnly(const std::string&) { return false; }

bool GameFlag(const std::string& id) { return id == "godmode"; }

void Tick(const Ctx& c) {
    if (c.stopping) {
        ReleaseAll(&c);
        return;
    }
    Vitals(c);
    Speeds(c);
    Movement(c);
}

void Release(const Ctx& c) { ReleaseAll(&c); }

void Action(const std::string& id, const Ctx& c) {
    Object* st = c.ready() ? c.w->stats : nullptr;
    if (!st || c.w->dead) {
        c.Note("Not while you are dead or loading");
        return;
    }
    if (id == "restore_health") FullHealth(st);
    else if (id == "restore_hunger") Raise(st, psFullness, 1.0f);
    else if (id == "restore_hydration") Lower(st, psThirst, 0.0f);
    else if (id == "restore_rest") {
        Raise(st, psEnergy, 100.0f);
        float cap = psEnergy.Get<float>(st, 100.0f);
        if (cap > 0.0f) Raise(st, psStamina, cap);
    } else if (id == "restore_lung") FullLung(st, false);
    else if (id == "restore_temperature") Warm(st, true);
}

}
