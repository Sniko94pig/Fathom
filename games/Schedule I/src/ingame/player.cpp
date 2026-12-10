#include "ingame/cheats.h"
#include "ingame/log.h"
#include "ingame/patch.h"
#include <windows.h>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <mutex>
#include <string>
#include <vector>

namespace schedule1 {

namespace {

using il2::Class;
using il2::Method;
using il2::Object;
using un::Fld;
using un::Vec3;

const float kFlySpeed = 8.0f;
const float kFlyBoost = 3.0f;
const float kPickTolerance = 2.0f;

struct Refs {
    Class *player = nullptr, *health = nullptr, *movement = nullptr, *visibility = nullptr, *crime = nullptr, *police = nullptr,
          *checkpoint = nullptr, *pickpocket = nullptr, *camera = nullptr, *input = nullptr;
    Fld pHealth, pCrime, pVisibility, pCode, pConsumed, pSince;
    Fld hAlive, hCurrent;
    Fld mController, mStamina, mMoveY, mCanMove, mInst;
    Fld sSpeed, sJump, sStaminaMax;
    Fld cPursuit, cArrest, cSearch, cPending, cEvaded;
    Fld ppTolerance;
    Fld camCamera;
    Method *setHealth = nullptr, *setStamina = nullptr, *clearProduct = nullptr, *setPursuit = nullptr, *clearCrimes = nullptr,
           *setArrest = nullptr, *setSearch = nullptr, *inVehicle = nullptr, *ccMove = nullptr, *isTyping = nullptr, *uiCount = nullptr,
           *onLadder = nullptr;
    Method *takeDamage = nullptr, *sendDie = nullptr, *die = nullptr, *taze = nullptr, *impact = nullptr, *ragdoll = nullptr,
           *visCalc = nullptr, *exposure = nullptr, *footServer = nullptr, *footClient = nullptr, *carServer = nullptr,
           *carClient = nullptr, *searchServer = nullptr, *searchClient = nullptr, *canInvestigate = nullptr, *notice = nullptr,
           *detected = nullptr, *move = nullptr;
} R;

struct Avail {
    bool player = false, god = false, health = false, stamina = false, drugs = false, endless = false, invisible = false, police = false,
         pickpocket = false, speed = false, jump = false, fly = false;
} A;

std::atomic<Object*> localPlayer{nullptr}, localHealth{nullptr}, localVis{nullptr}, localMove{nullptr};
std::atomic<bool> godOn{false}, healthOn{false}, ignoreOn{false}, invisibleOn{false}, flyOn{false}, noclipOn{false};
std::mutex codeLock;
std::string localCode;

struct StaticScale {
    float base = 1.0f, written = 1.0f;
    bool have = false;
};

StaticScale speedState, jumpState;
patch::Forced<float> pickState;
patch::Hold noclipController;
bool flying = false;
double lastPursuitClear = -10.0;

using TakeDamageFn = void (*)(Object*, float, bool, bool, const void*);
using VoidFn = void (*)(Object*, const void*);
using ImpactFn = void (*)(Object*, const Vec3*, const Vec3*, float, const void*);
using BoolArgFn = void (*)(Object*, bool, const void*);
using FloatFn = float (*)(Object*, const void*);
using ExposureFn = float (*)(Object*, const Vec3*, float, Object*, const void*);
using CodeBoolFn = void (*)(Object*, Object*, bool, const void*);
using CodeFn = void (*)(Object*, Object*, const void*);
using CarFn = void (*)(Object*, Object*, Object*, bool, const void*);
using PlayerCheckFn = bool (*)(Object*, Object*, const void*);
using PlayerFn = void (*)(Object*, Object*, const void*);

TakeDamageFn oTakeDamage = nullptr;
VoidFn oSendDie = nullptr, oDie = nullptr, oTaze = nullptr, oMove = nullptr;
ImpactFn oImpact = nullptr;
BoolArgFn oRagdoll = nullptr;
FloatFn oVisCalc = nullptr;
ExposureFn oExposure = nullptr;
CodeBoolFn oFootServer = nullptr;
CodeFn oFootClient = nullptr, oSearchServer = nullptr, oSearchClient = nullptr;
CarFn oCarServer = nullptr, oCarClient = nullptr;
PlayerCheckFn oCanInvestigate = nullptr, oNotice = nullptr;
PlayerFn oDetected = nullptr;

bool Inst(const Fld& f) { return f && !f.isStatic; }

bool Stat(const Fld& f) { return f && f.isStatic; }

bool IsLocalCode(Object* code) {
    if (!code) return false;
    std::string s = il2::Str(code);
    std::lock_guard<std::mutex> g(codeLock);
    return !localCode.empty() && s == localCode;
}

bool IsLocalPlayer(Object* p) { return p && p == localPlayer.load(); }

void HookTakeDamage(Object* self, float dmg, bool flinch, bool mist, const void* mi) {
    InHook h;
    if (self && self == localHealth.load()) {
        if (godOn.load()) return;
        if (healthOn.load() && std::isfinite(dmg) && dmg > 0.0f) {
            float cur = un::Val<float>(self, R.hCurrent, 100.0f);
            if (dmg >= cur - 1.0f) dmg = std::max(0.0f, cur - 1.0f);
        }
    }
    oTakeDamage(self, dmg, flinch, mist, mi);
}

bool KeepAlive(Object* self) { return self && self == localHealth.load() && (godOn.load() || healthOn.load()); }

void HookSendDie(Object* self, const void* mi) {
    InHook h;
    if (KeepAlive(self)) return;
    oSendDie(self, mi);
}

void HookDie(Object* self, const void* mi) {
    InHook h;
    if (KeepAlive(self)) return;
    oDie(self, mi);
}

void HookTaze(Object* self, const void* mi) {
    InHook h;
    if (IsLocalPlayer(self) && (godOn.load() || ignoreOn.load())) return;
    oTaze(self, mi);
}

void HookImpact(Object* self, const Vec3* point, const Vec3* dir, float force, const void* mi) {
    InHook h;
    if (IsLocalPlayer(self) && godOn.load()) return;
    oImpact(self, point, dir, force, mi);
}

void HookRagdoll(Object* self, bool on, const void* mi) {
    InHook h;
    if (on && IsLocalPlayer(self) && godOn.load()) return;
    oRagdoll(self, on, mi);
}

float HookVisCalc(Object* self, const void* mi) {
    InHook h;
    if (invisibleOn.load() && self && self == localVis.load()) return 0.0f;
    return oVisCalc(self, mi);
}

float HookExposure(Object* self, const Vec3* point, float range, Object* npc, const void* mi) {
    InHook h;
    if (invisibleOn.load() && self && self == localVis.load()) return 0.0f;
    return oExposure(self, point, range, npc, mi);
}

void HookFootServer(Object* self, Object* code, bool colleagues, const void* mi) {
    InHook h;
    if (ignoreOn.load() && IsLocalCode(code)) return;
    oFootServer(self, code, colleagues, mi);
}

void HookFootClient(Object* self, Object* code, const void* mi) {
    InHook h;
    if (ignoreOn.load() && IsLocalCode(code)) return;
    oFootClient(self, code, mi);
}

void HookCarServer(Object* self, Object* code, Object* car, bool sighted, const void* mi) {
    InHook h;
    if (ignoreOn.load() && IsLocalCode(code)) return;
    oCarServer(self, code, car, sighted, mi);
}

void HookCarClient(Object* self, Object* code, Object* car, bool sighted, const void* mi) {
    InHook h;
    if (ignoreOn.load() && IsLocalCode(code)) return;
    oCarClient(self, code, car, sighted, mi);
}

void HookSearchServer(Object* self, Object* code, const void* mi) {
    InHook h;
    if (ignoreOn.load() && IsLocalCode(code)) return;
    oSearchServer(self, code, mi);
}

void HookSearchClient(Object* self, Object* code, const void* mi) {
    InHook h;
    if (ignoreOn.load() && IsLocalCode(code)) return;
    oSearchClient(self, code, mi);
}

bool HookCanInvestigate(Object* self, Object* player, const void* mi) {
    InHook h;
    if (ignoreOn.load() && IsLocalPlayer(player)) return false;
    return oCanInvestigate(self, player, mi);
}

bool HookNotice(Object* self, Object* player, const void* mi) {
    InHook h;
    if (ignoreOn.load() && IsLocalPlayer(player)) return false;
    return oNotice(self, player, mi);
}

void HookDetected(Object* self, Object* player, const void* mi) {
    InHook h;
    if (ignoreOn.load() && IsLocalPlayer(player)) return;
    oDetected(self, player, mi);
}

bool InputBlocked(Object* movement) {
    if (R.isTyping && un::CallBool(R.isTyping, nullptr)) return true;
    Object* cam = PlayerCameraObj();
    if (cam && R.uiCount && un::CallInt(R.uiCount, cam) > 0) return true;
    return movement && R.mCanMove && !un::Val<bool>(movement, R.mCanMove, true);
}

float Axis(int plus, int minus) { return (KeyDown(plus) ? 1.0f : 0.0f) - (KeyDown(minus) ? 1.0f : 0.0f); }

Vec3 FlyDelta(Object* movement) {
    if (InputBlocked(movement)) return {};
    Object* cam = PlayerCameraObj();
    Object* camera = cam ? un::Ref(cam, R.camCamera) : nullptr;
    if (!un::Alive(camera)) camera = un::MainCamera();
    if (!camera) return {};
    Vec3 fwd = un::Forward(camera);
    Vec3 right = un::Flat(un::Right(camera));
    float f = Axis('W', 'S'), s = Axis('D', 'A'), u = Axis(VK_SPACE, VK_CONTROL);
    Vec3 dir = un::Add(un::Add(un::Mul(fwd, f), un::Mul(un::Norm(right), s)), Vec3{0, u, 0});
    if (un::Len(dir) < 1e-4f) return {};
    float speed = kFlySpeed * (KeyDown(VK_SHIFT) ? kFlyBoost : 1.0f);
    float dt = std::clamp(un::DeltaTime(), 0.0f, 0.1f);
    return un::Mul(un::Norm(dir), speed * dt);
}

void RestoreController() {
    Object* c = noclipController.get();
    if (c && un::Alive(c) && un::E.colSetEnabled && un::E.colGetEnabled && !un::CallBool(un::E.colGetEnabled, c)) {
        bool yes = true;
        un::Call(un::E.colSetEnabled, c, {&yes});
    }
    noclipController.reset();
}

bool FlyStep(Object* self) {
    bool noclip = noclipOn.load();
    if (!noclip && !flyOn.load()) return false;
    Object* player = localPlayer.load();
    if (!player || (R.inVehicle && un::CallBool(R.inVehicle, player))) {
        noclipController.reset();
        return false;
    }
    if (R.onLadder && un::CallBool(R.onLadder, self)) return false;
    Object* controller = un::Ref(self, R.mController);
    if (!un::Alive(controller)) return false;
    flying = true;
    un::SetVal<float>(self, R.mMoveY, 0.0f);
    Vec3 d = FlyDelta(self);
    if (noclip) {
        if (!noclipController.held() && un::E.colGetEnabled && un::CallBool(un::E.colGetEnabled, controller)) {
            bool no = false;
            un::Call(un::E.colSetEnabled, controller, {&no});
            noclipController.set(controller);
        }
        if (un::Len(d) > 0.0f) un::SetPosition(controller, un::Add(un::Position(controller), d));
    } else {
        if (noclipController.held()) RestoreController();
        if (un::Len(d) > 0.0f && R.ccMove) un::Call(R.ccMove, controller, {&d});
    }
    return true;
}

void HookMove(Object* self, const void* mi) {
    InHook h;
    if (self && self == localMove.load() && FlyStep(self)) return;
    oMove(self, mi);
}

void ApplyStatic(const Fld& f, float mult, StaticScale& s);

void ReleaseStatic(const Fld& f, StaticScale& s) {
    if (s.have && Stat(f) && std::fabs(un::StaticVal<float>(f, 0.0f) - s.written) < 1e-4f) un::SetStaticVal<float>(f, s.base);
    s.have = false;
}

void ApplyStatic(const Fld& f, float mult, StaticScale& s) {
    if (!Stat(f)) return;
    if (!std::isfinite(mult) || std::fabs(mult - 1.0f) < 1e-4f) {
        ReleaseStatic(f, s);
        return;
    }
    float cur = un::StaticVal<float>(f, 1.0f);
    if (!s.have) {
        s.base = cur;
        s.have = true;
    } else if (std::fabs(cur - s.written) > 1e-4f) {
        s.base = cur;
    }
    float want = s.base * mult;
    if (std::fabs(cur - want) > 1e-5f) un::SetStaticVal<float>(f, want);
    s.written = want;
}

void StopFlying(Object* movement) {
    if (!flying) return;
    flying = false;
    RestoreController();
    if (un::Alive(movement)) un::SetVal<float>(movement, R.mMoveY, 0.0f);
}

void ClearLocal() {
    localPlayer = nullptr;
    localHealth = nullptr;
    localVis = nullptr;
    localMove = nullptr;
    std::lock_guard<std::mutex> g(codeLock);
    localCode.clear();
}

void KeepHealth(Object* hp, float level) {
    if (!un::Alive(hp) || !R.setHealth) return;
    if (!un::Val<bool>(hp, R.hAlive, false)) return;
    float cur = un::Val<float>(hp, R.hCurrent, level);
    if (cur >= level - 0.01f) return;
    un::Call(R.setHealth, hp, {&level});
}

void KeepStamina(Object* mv, float pct) {
    if (!un::Alive(mv) || !R.setStamina) return;
    float top = un::StaticVal<float>(R.sStaminaMax, 100.0f);
    if (!(top > 0.0f) || !std::isfinite(top)) top = 100.0f;
    float want = top * std::clamp(pct, 1.0f, 100.0f) / 100.0f;
    if (un::Val<float>(mv, R.mStamina, want) >= want - 0.01f) return;
    bool notify = true;
    un::Call(R.setStamina, mv, {&want, &notify});
}

void KeepDrugs(Object* player) {
    Object* product = un::Ref(player, R.pConsumed);
    if (!product) return;
    if (un::Val<int>(player, R.pSince, 0) > 0) un::SetVal<int>(player, R.pSince, 0);
}

bool Wanted(Object* player) {
    Object* cd = un::Ref(player, R.pCrime);
    if (!un::Alive(cd)) return false;
    return un::Val<int>(cd, R.cPursuit, 0) != 0 || un::Val<float>(cd, R.cArrest, 0.0f) > 0.0f ||
           un::Val<float>(cd, R.cSearch, 0.0f) > 0.0f || un::Val<bool>(cd, R.cPending, false);
}

void ClearPursuit(Object* player, double now) {
    Object* cd = un::Ref(player, R.pCrime);
    if (!un::Alive(cd)) return;
    if (un::Val<bool>(cd, R.cPending, false)) un::SetVal<bool>(cd, R.cPending, false);
    if (R.setArrest && un::Val<float>(cd, R.cArrest, 0.0f) > 0.0f) {
        float zero = 0.0f;
        un::Call(R.setArrest, cd, {&zero});
    }
    if (R.setSearch && un::Val<float>(cd, R.cSearch, 0.0f) > 0.0f) {
        float zero = 0.0f;
        un::Call(R.setSearch, cd, {&zero});
    }
    if (un::Val<int>(cd, R.cPursuit, 0) == 0 || now - lastPursuitClear < 0.5) return;
    lastPursuitClear = now;
    int none = 0;
    if (R.setPursuit) un::Call(R.setPursuit, cd, {&none});
    if (R.clearCrimes) un::Call(R.clearCrimes, cd);
}

void Pickpocket(bool want) {
    Object* screen = want ? Singleton(R.pickpocket) : nullptr;
    patch::Force<float>(screen, R.ppTolerance, want && screen != nullptr, kPickTolerance, pickState);
}

bool Supported(const std::string& id) {
    if (id == "god_mode") return A.god;
    if (id == "unlimited_health" || id == "health_level") return A.health;
    if (id == "unlimited_stamina" || id == "stamina_level") return A.stamina;
    if (id == "clear_drugs") return A.drugs;
    if (id == "endless_drugs") return A.endless;
    if (id == "invisible") return A.invisible;
    if (id == "police_ignore" || id == "clear_wanted") return A.police;
    if (id == "pickpocket") return A.pickpocket;
    if (id == "move_speed") return A.speed;
    if (id == "jump_height") return A.jump;
    if (id == "fly" || id == "noclip") return A.fly;
    return false;
}

bool Resolve(std::string& err) {
    R.player = un::C("Assembly-CSharp", "ScheduleOne.PlayerScripts", "Player");
    R.health = un::C("Assembly-CSharp", "ScheduleOne.PlayerScripts.Health", "PlayerHealth");
    R.movement = un::C("Assembly-CSharp", "ScheduleOne.PlayerScripts", "PlayerMovement");
    R.visibility = un::C("Assembly-CSharp", "ScheduleOne.Vision", "EntityVisibility");
    R.crime = un::C("Assembly-CSharp", "ScheduleOne.PlayerScripts", "PlayerCrimeData");
    R.police = un::C("Assembly-CSharp", "ScheduleOne.Police", "PoliceOfficer");
    R.checkpoint = un::C("Assembly-CSharp", "ScheduleOne.Police", "RoadCheckpoint");
    R.pickpocket = un::C("Assembly-CSharp", "ScheduleOne.UI", "PickpocketScreen");
    R.camera = un::C("Assembly-CSharp", "ScheduleOne.PlayerScripts", "PlayerCamera");
    R.input = un::C("Assembly-CSharp", "ScheduleOne", "GameInput");

    R.pHealth = un::F(R.player, "Health");
    R.pCrime = un::F(R.player, "CrimeData");
    R.pVisibility = un::F(R.player, "Visibility");
    R.pCode = un::F(R.player, "<PlayerCode>k__BackingField");
    R.pConsumed = un::F(R.player, "<ConsumedProduct>k__BackingField");
    R.pSince = un::F(R.player, "<_timeSinceProductConsumed>k__BackingField");
    R.hAlive = un::F(R.health, "<IsAlive>k__BackingField");
    R.hCurrent = un::F(R.health, "<CurrentHealth>k__BackingField");
    R.mController = un::F(R.movement, "Controller");
    R.mStamina = un::F(R.movement, "<CurrentStaminaReserve>k__BackingField");
    R.mMoveY = un::F(R.movement, "movementY");
    R.mCanMove = un::F(R.movement, "_canMove");
    R.mInst = un::F(R.movement, "instance");
    R.sSpeed = un::F(R.movement, "StaticMoveSpeedMultiplier");
    R.sJump = un::F(R.movement, "JumpMultiplier");
    R.sStaminaMax = un::F(R.movement, "StaminaReserveMax");
    R.cPursuit = un::F(R.crime, "<CurrentPursuitLevel>k__BackingField");
    R.cArrest = un::F(R.crime, "<CurrentArrestProgress>k__BackingField");
    R.cSearch = un::F(R.crime, "<CurrentBodySearchProgress>k__BackingField");
    R.cPending = un::F(R.crime, "BodySearchPending");
    R.cEvaded = un::F(R.crime, "<EvadedArrest>k__BackingField");
    R.ppTolerance = un::F(R.pickpocket, "Tolerance");
    R.camCamera = un::F(R.camera, "Camera");

    R.setHealth = un::M(R.health, "SetHealth", 1);
    R.setStamina = un::M(R.movement, "SetStamina", 2);
    R.clearProduct = un::M(R.player, "ClearProduct", 0);
    R.setPursuit = un::M(R.crime, "SetPursuitLevel", 1);
    R.clearCrimes = un::M(R.crime, "ClearCrimes", 0);
    R.setArrest = un::M(R.crime, "SetArrestProgress", 1);
    R.setSearch = un::M(R.crime, "SetBodySearchProgress", 1);
    R.inVehicle = un::M(R.player, "get_IsInVehicle", 0);
    R.onLadder = un::M(R.movement, "get_IsOnLadder", 0);
    R.ccMove = un::E.characterController ? un::M(un::E.characterController, "Move", 1) : nullptr;
    R.isTyping = StaticMethod(R.input, "get_IsTyping", 0);
    R.uiCount = un::M(R.camera, "get_ActiveUIElementCount", 0);

    R.takeDamage = R.health ? il2::FindNumbered(R.health, "RpcLogic___TakeDamage_", 3) : nullptr;
    R.sendDie = un::M(R.health, "SendDie", 0);
    R.die = un::M(R.health, "Die", 0);
    R.taze = R.player ? il2::FindNumbered(R.player, "RpcLogic___Taze_", 0) : nullptr;
    R.impact = un::M(R.player, "ProcessImpactForce", 3);
    R.ragdoll = un::M(R.player, "SetRagdolled", 1);
    R.visCalc = un::M(R.visibility, "CalculateVisibility", 0);
    R.exposure = un::M(R.visibility, "CalculateExposureToPoint", 3);
    R.footServer = R.police ? il2::FindNumbered(R.police, "RpcLogic___BeginFootPursuit_Networked_", 2) : nullptr;
    R.footClient = R.police ? il2::FindNumbered(R.police, "RpcLogic___BeginFootPursuit_", 1) : nullptr;
    R.carServer = un::M(R.police, "BeginVehiclePursuit", 3);
    R.carClient = R.police ? il2::FindNumbered(R.police, "RpcLogic___BeginVehiclePursuit_", 3) : nullptr;
    R.searchServer = un::M(R.police, "BeginBodySearch", 1);
    R.searchClient = R.police ? il2::FindNumbered(R.police, "RpcLogic___BeginBodySearch_", 1) : nullptr;
    R.canInvestigate = un::M(R.police, "CanInvestigatePlayer", 1);
    R.notice = un::M(R.police, "ShouldNoticeGeneralCrime", 1);
    R.detected = R.checkpoint ? un::M(R.checkpoint, "PlayerDetected", 1) : nullptr;
    R.move = un::M(R.movement, "Move", 0);

    A.player = R.player && Inst(R.pHealth);
    A.health = A.player && R.setHealth && Inst(R.hAlive) && Inst(R.hCurrent);
    A.god = A.health && R.takeDamage;
    A.stamina = R.setStamina && Inst(R.mStamina) && Stat(R.mInst);
    A.drugs = A.player && R.clearProduct && Inst(R.pConsumed);
    A.endless = A.player && Inst(R.pConsumed) && Inst(R.pSince);
    A.invisible = A.player && Inst(R.pVisibility) && (R.exposure || R.visCalc);
    A.police = A.player && Inst(R.pCrime) && Inst(R.pCode) && Inst(R.cPursuit) && R.setPursuit;
    A.pickpocket = R.pickpocket && Inst(R.ppTolerance);
    A.speed = Stat(R.sSpeed);
    A.jump = Stat(R.sJump);
    A.fly = Stat(R.mInst) && R.move && Inst(R.mController) && Inst(R.mMoveY) && R.ccMove && un::E.colSetEnabled && un::E.colGetEnabled;

    const char* ids[] = {"god_mode", "unlimited_health", "unlimited_stamina", "clear_drugs", "endless_drugs", "invisible",
                         "police_ignore", "pickpocket", "move_speed", "jump_height", "fly"};
    bool any = false;
    for (const char* id : ids) {
        if (Supported(id)) any = true;
        else LOG("Player: %s is not available", id);
    }
    if (!any) err = "the player's parts were not found";
    return any;
}

bool Start(std::string& err) {
    std::string why;
    int hooked = 0;
    if (A.god) {
        if (Hook(R.takeDamage, (void*)&HookTakeDamage, (void**)&oTakeDamage, "player damage", &why)) {
            ++hooked;
        } else {
            A.god = false;
            Broken("god_mode", why);
        }
    }
    if (A.health) {
        if (R.sendDie && Hook(R.sendDie, (void*)&HookSendDie, (void**)&oSendDie, "player death")) ++hooked;
        if (R.die && Hook(R.die, (void*)&HookDie, (void**)&oDie, "player death logic")) ++hooked;
    }
    if (A.player) {
        if (R.taze && Hook(R.taze, (void*)&HookTaze, (void**)&oTaze, "player taze")) ++hooked;
        if (R.impact && Hook(R.impact, (void*)&HookImpact, (void**)&oImpact, "player knockback")) ++hooked;
        if (R.ragdoll && Hook(R.ragdoll, (void*)&HookRagdoll, (void**)&oRagdoll, "player ragdoll")) ++hooked;
    }
    if (A.invisible) {
        bool ok = false;
        std::string w1, w2;
        if (R.exposure && Hook(R.exposure, (void*)&HookExposure, (void**)&oExposure, "npc sight", &w1)) ok = true;
        if (R.visCalc && Hook(R.visCalc, (void*)&HookVisCalc, (void**)&oVisCalc, "player visibility", &w2)) ok = true;
        if (!ok) {
            A.invisible = false;
            Broken("invisible", !w1.empty() ? w1 : w2);
        } else {
            ++hooked;
        }
    }
    if (A.police) {
        if (R.footServer) Hook(R.footServer, (void*)&HookFootServer, (void**)&oFootServer, "police foot chase");
        if (R.footClient) Hook(R.footClient, (void*)&HookFootClient, (void**)&oFootClient, "police foot chase logic");
        if (R.carServer) Hook(R.carServer, (void*)&HookCarServer, (void**)&oCarServer, "police car chase");
        if (R.carClient) Hook(R.carClient, (void*)&HookCarClient, (void**)&oCarClient, "police car chase logic");
        if (R.searchServer) Hook(R.searchServer, (void*)&HookSearchServer, (void**)&oSearchServer, "police body search");
        if (R.searchClient) Hook(R.searchClient, (void*)&HookSearchClient, (void**)&oSearchClient, "police body search logic");
        if (R.canInvestigate) Hook(R.canInvestigate, (void*)&HookCanInvestigate, (void**)&oCanInvestigate, "police investigation");
        if (R.notice) Hook(R.notice, (void*)&HookNotice, (void**)&oNotice, "police noticing crimes");
        if (R.detected) Hook(R.detected, (void*)&HookDetected, (void**)&oDetected, "road checkpoint");
        ++hooked;
    }
    if (A.fly) {
        if (Hook(R.move, (void*)&HookMove, (void**)&oMove, "player movement", &why)) {
            ++hooked;
        } else {
            A.fly = false;
            Broken("fly", why);
            Broken("noclip", why);
        }
    }
    if (!hooked) err = "nothing could be attached";
    return hooked > 0;
}

void Tick(const Ctx& c) {
    Object* player = c.inWorld && !c.stopping ? c.player : nullptr;
    Object* hp = player ? un::Ref(player, R.pHealth) : nullptr;
    Object* mv = player ? un::Static(R.mInst) : nullptr;
    if (mv && !un::Alive(mv)) mv = nullptr;
    localPlayer = player;
    localHealth = un::Alive(hp) ? hp : nullptr;
    localVis = player ? un::Ref(player, R.pVisibility) : nullptr;
    localMove = mv;
    {
        Object* code = player ? un::Ref(player, R.pCode) : nullptr;
        std::string s = code ? il2::Str(code) : std::string();
        std::lock_guard<std::mutex> g(codeLock);
        localCode = s;
    }
    bool live = player != nullptr && c.cheats;
    godOn = live && A.god && c.s.On("god_mode");
    healthOn = live && A.health && c.s.On("unlimited_health");
    ignoreOn = live && A.police && c.s.On("police_ignore");
    invisibleOn = live && A.invisible && c.s.On("invisible");
    flyOn = live && A.fly && c.s.On("fly");
    noclipOn = live && A.fly && c.s.On("noclip");

    if (!flyOn.load() && !noclipOn.load()) StopFlying(mv);
    else if (!noclipOn.load() && noclipController.held()) RestoreController();

    ApplyStatic(R.sSpeed, live ? c.s.Value("move_speed", 1.0f) : 1.0f, speedState);
    ApplyStatic(R.sJump, live ? c.s.Value("jump_height", 1.0f) : 1.0f, jumpState);
    if (A.pickpocket) Pickpocket(live && c.s.On("pickpocket"));
    if (!live) return;

    if (godOn.load()) KeepHealth(localHealth.load(), 100.0f);
    else if (healthOn.load()) KeepHealth(localHealth.load(), std::clamp(c.s.Value("health_level", 100.0f), 1.0f, 100.0f));
    if (A.stamina && c.s.On("unlimited_stamina")) KeepStamina(mv, c.s.Value("stamina_level", 100.0f));
    if (A.endless && c.s.On("endless_drugs")) KeepDrugs(player);
    if (ignoreOn.load()) ClearPursuit(player, c.now);
}

bool Action(const std::string& id, const Ctx& c) {
    if (id == "clear_wanted") {
        if (!c.player) {
            Note("Your character is not ready yet");
            return true;
        }
        bool was = Wanted(c.player);
        lastPursuitClear = -1e9;
        ClearPursuit(c.player, c.now);
        Object* cd = un::Ref(c.player, R.pCrime);
        if (un::Alive(cd) && R.clearCrimes) un::Call(R.clearCrimes, cd);
        if (un::Alive(cd)) un::SetVal<bool>(cd, R.cEvaded, false);
        Note(was ? (Wanted(c.player) ? "The police are still after you, try again" : "Wanted level cleared") : "The police are not after you");
        return true;
    }
    if (id != "clear_drugs") return false;
    if (!c.player) {
        Note("Your character is not ready yet");
        return true;
    }
    if (!un::Ref(c.player, R.pConsumed)) {
        Note("There are no drug effects on you");
        return true;
    }
    bool ok = false;
    un::Call(R.clearProduct, c.player, {}, &ok);
    Note(ok ? "Drug effects cleared" : "That did not work this time");
    return true;
}

void Release(const Ctx& c) {
    godOn = false;
    healthOn = false;
    ignoreOn = false;
    invisibleOn = false;
    flyOn = false;
    noclipOn = false;
    Object* mv = un::Static(R.mInst);
    StopFlying(un::Alive(mv) ? mv : nullptr);
    RestoreController();
    ReleaseStatic(R.sSpeed, speedState);
    ReleaseStatic(R.sJump, jumpState);
    patch::Release(pickState, R.ppTolerance);
    ClearLocal();
}

}

const Group& PlayerGroup() {
    static Group g{"Player", &Resolve, &Supported, &Tick, &Action, &Release, nullptr, &Start};
    return g;
}

}
