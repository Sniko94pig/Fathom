#include "ingame/groups.h"
#include "ingame/totf.h"
#include <cmath>

namespace ttdef {

namespace {

using mono::Object;
using tt::Ctx;
using tt::Scaled;
using tt::World;
using un::Fd;
using un::Fn;

Fd chin("TotF.BoxerController", "chinModifier");
Fd dizzy("TotF.BoxerController", "<dizzyLevel>k__BackingField");
Fd bodyAnim("TotF.EnemyController", "<bodyAnimation>k__BackingField");
Fn undizzy("TotF.PlayerController", "Undizzy", 0);
Fn animSpeed("UnityEngine.Animator", "get_speed", 0);
Fn animSetSpeed("UnityEngine.Animator", "set_speed", 1);

bool blockOk = false, freezeOk = false;
Scaled shield;
tt::Settle shieldSettle;
un::Hold frozen, frozenAnim;
bool frozenWasEnabled = true;
float frozenSpeed = 1.0f;

void Block(const Ctx& c) {
    const World& w = *c.w;
    bool on = blockOk && !c.stopping && (c.on("block_all") || (c.on("hit_spam") && c.on("spam_block")));
    Object* p = on ? w.player : nullptr;
    if (!shieldSettle.Ready(p, c.frame, 20)) p = nullptr;
    tt::Scale(p, chin, 1e6f, shield);
    if (p && dizzy.ok() && dizzy.Get<float>(p) > 0.001f && undizzy.ok()) undizzy.Call(p);
}

void Unfreeze() {
    Object* e = frozen.get();
    Object* a = frozenAnim.get();
    if (un::Alive(e) && frozenWasEnabled && !un::Enabled(e)) un::SetEnabled(e, true);
    if (un::Alive(a) && animSpeed.Val<float>(a, {}, -1.0f) == 0.0f) {
        float s = frozenSpeed;
        animSetSpeed.Call(a, {&s});
    }
    frozen.reset();
    frozenAnim.reset();
}

void Freeze(const Ctx& c) {
    const World& w = *c.w;
    Object* e = freezeOk && !c.stopping && c.on("freeze_opponent") && !w.enemyDown ? w.enemy : nullptr;
    if (frozen.held() && frozen.get() != e) Unfreeze();
    if (!e) return;
    if (!frozen.held()) {
        frozen.set(e);
        frozenWasEnabled = un::Enabled(e);
        Object* a = bodyAnim.Ref(e);
        frozenAnim.set(un::Alive(a) ? a : nullptr);
        frozenSpeed = un::Alive(a) ? animSpeed.Val<float>(a, {}, 1.0f) : 1.0f;
        if (!std::isfinite(frozenSpeed) || frozenSpeed <= 0.0f) frozenSpeed = 1.0f;
    }
    if (un::Enabled(e)) un::SetEnabled(e, false);
    Object* a = frozenAnim.get();
    if (un::Alive(a) && animSpeed.Val<float>(a, {}, 0.0f) != 0.0f) {
        float zero = 0.0f;
        animSetSpeed.Call(a, {&zero});
    }
}

}

bool Resolve() {
    blockOk = chin.ok();
    freezeOk = bodyAnim.ok() && animSpeed.ok() && animSetSpeed.ok();
    return blockOk || freezeOk;
}

bool Supported(const std::string& id) {
    if (id == "block_all") return blockOk;
    if (id == "freeze_opponent") return freezeOk;
    return false;
}

void Tick(const Ctx& c) {
    Block(c);
    Freeze(c);
}

void Release(const Ctx& c) {
    (void)c;
    tt::Scale(nullptr, chin, 1.0f, shield);
    Unfreeze();
}

void Action(const std::string& id, const std::vector<std::string>& in, const Ctx& c) {
    (void)id;
    (void)in;
    (void)c;
}

std::string Result(const std::string& id, const std::vector<std::string>& in) {
    (void)id;
    (void)in;
    return {};
}

}
