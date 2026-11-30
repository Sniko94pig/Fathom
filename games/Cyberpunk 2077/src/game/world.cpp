#include "game/internal.h"
#include "ingame/log.h"
#include <algorithm>
#include <cmath>

namespace cp {

namespace {

const char* kReason = "FathomGameSpeed";
float applied = 1.0f;
bool active = false;
double lastAssert = 0;
void* appliedGame = nullptr;

bool SetSpeed(float s) {
    void* ts = GameSystem("GetTimeSystem");
    void* fn = M("gameTimeSystem", "SetTimeDilation", 6);
    if (!ts || !fn) return false;
    uint64_t reason = CN(kReason);
    return red::Call(fn, ts, {red::A(reason), red::F(s), red::F(0.0), red::N(0), red::N(0), red::Null()});
}

bool Unset() {
    void* ts = GameSystem("GetTimeSystem");
    void* fn = M("gameTimeSystem", "UnsetTimeDilation", 2);
    if (!ts || !fn) return false;
    uint64_t reason = CN(kReason);
    return red::Call(fn, ts, {red::A(reason), red::N(0)});
}

bool ActiveNow() {
    void* ts = GameSystem("GetTimeSystem");
    void* fn = M("gameTimeSystem", "IsTimeDilationActive", 1);
    if (!ts || !fn) return true;
    uint64_t reason = CN(kReason);
    return red::CallV(fn, ts, {red::A(reason)}).Get<bool>();
}

}

void WorldInit() { Ready("game_speed", true); }

void WorldTick() {
    if (!st.game.instance) return;
    float s = std::clamp(Value("game_speed"), 0.1f, 2.0f);
    bool want = std::fabs(s - 1.0f) > 0.01f;
    if (appliedGame != st.game.instance) {
        appliedGame = st.game.instance;
        active = false;
    }
    if (!want) {
        if (active) {
            Unset();
            active = false;
            applied = 1.0f;
            LOG("game speed back to 1x");
        }
        return;
    }
    if (!active || std::fabs(applied - s) > 0.001f) {
        if (SetSpeed(s)) {
            active = true;
            applied = s;
            lastAssert = st.time;
            LOG("game speed %.2fx", s);
        }
        return;
    }
    if (st.time - lastAssert > 2.0) {
        lastAssert = st.time;
        if (!ActiveNow()) SetSpeed(s);
    }
}

void WorldOff() {
    if (active) Unset();
    active = false;
    applied = 1.0f;
}

}
