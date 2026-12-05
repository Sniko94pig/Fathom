#include "ingame/groups.h"
#include "ingame/totf.h"
#include <algorithm>
#include <cmath>

namespace ttspam {

namespace {

using mono::Object;
using tt::Ctx;
using tt::World;
using un::Vec3;

const float kHit = 2400.0f;

un::Fd chin("TotF.BoxerController", "chinModifier");
bool ok = false;
float beat = 0.0f;
int turn = 0;

float Ease(float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

void Spam(const Ctx& c) {
    const World& w = *c.w;
    bool on = ok && c.on("hit_spam") && !c.stopping && w.ready && w.fight && !w.paused && w.enemy && !w.enemyDown;
    if (!on) {
        beat = 0.0f;
        return;
    }
    bool head = c.on("spam_head");
    Object* hb = tt::EnemyHurtbox(w.enemy, head ? 0 : 1);
    if (!hb) return;
    Vec3 aim = un::Position(hb);
    Vec3 to = un::Sub(w.headPos, aim);
    to.y = 0.0f;
    Vec3 dir = un::Norm(to);
    if (un::Len(dir) < 0.5f) dir = un::Forward(hb);
    Vec3 right = un::Norm(un::Cross(Vec3{0, 1, 0}, un::Mul(dir, -1.0f)));
    float rate = std::clamp(c.value("spam_speed", 6.0f), 1.0f, 20.0f);
    float damage = std::clamp(c.value("spam_damage", 1.0f), 0.1f, 10.0f);
    beat += c.dt * rate;
    int hits = 0;
    while (beat >= 1.0f && hits < 4) {
        beat -= 1.0f;
        bool useRight = turn == 1 && !c.handBusy;
        turn ^= 1;
        tt::Hit(w, head, kHit * damage, useRight);
        ++hits;
    }
    if (beat >= 1.0f) beat = 0.0f;
    float nearD = 0.17f * w.scale, farD = 0.42f * w.scale;
    for (int i = 0; i < 2; ++i) {
        float t = Ease(beat);
        float d = i == turn ? farD - (farD - nearD) * t : nearD + (farD - nearD) * t;
        Vec3 side = un::Mul(right, (i == 0 ? -0.07f : 0.07f) * w.scale);
        Vec3 target = un::Add(un::Add(aim, un::Mul(dir, d)), side);
        ttcore::Glove(i, target, 2, true);
    }
}

}

bool Resolve() {
    ok = tt::HitReady() && tt::GlovesReady();
    return ok;
}

bool Supported(const std::string& id) {
    if (id == "hit_spam" || id == "spam_damage" || id == "spam_speed" || id == "spam_head") return ok;
    if (id == "spam_block") return ok && chin.ok();
    return false;
}

void Tick(const Ctx& c) { Spam(c); }

void Release(const Ctx& c) {
    (void)c;
    beat = 0.0f;
    turn = 0;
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
