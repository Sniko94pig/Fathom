#include "ingame/cheats.h"
#include "ingame/log.h"
#include <atomic>
#include <cstdint>
#include <string>

namespace schedule1 {

namespace {

using il2::Class;
using il2::Method;
using il2::Object;

const int32_t kSeven = 5;
const int kBlackjack = 1;
const int kWin = 2;

struct Refs {
    Class *slots = nullptr, *bus = nullptr, *blackjack = nullptr, *conn = nullptr;
    Method *spin = nullptr, *isLocal = nullptr, *answer = nullptr, *setAnswer = nullptr, *busIn = nullptr, *payout = nullptr,
           *tableIn = nullptr;
} R;

struct Avail {
    bool slots = false, bus = false, blackjack = false;
} A;

std::atomic<bool> slotsOn{false}, busOn{false}, blackjackOn{false};

using SpinFn = void (*)(Object*, Object*, Object*, int, const void*);
using AnswerFn = void (*)(Object*, float, const void*);
using PayoutFn = void (*)(Object*, int, float, const void*);

SpinFn oSpin = nullptr;
AnswerFn oAnswer = nullptr;
PayoutFn oPayout = nullptr;

void HookSpin(Object* self, Object* spinner, Object* symbols, int bet, const void* mi) {
    InHook h;
    if (slotsOn.load() && symbols && spinner && un::CallBool(R.isLocal, spinner)) {
        size_t n = il2::Length(symbols);
        int32_t* reels = static_cast<int32_t*>(il2::Data(symbols));
        if (reels)
            for (size_t i = 0; i < n && i < 32; ++i) reels[i] = kSeven;
    }
    oSpin(self, spinner, symbols, bet, mi);
}

void HookAnswer(Object* self, float answer, const void* mi) {
    InHook h;
    if (busOn.load() && self && un::CallBool(R.busIn, self)) {
        float pick = answer;
        un::Call(R.setAnswer, self, {&pick});
    }
    oAnswer(self, answer, mi);
}

void HookPayout(Object* self, int payout, float delay, const void* mi) {
    InHook h;
    if (blackjackOn.load() && delay > 0.0f && payout != kBlackjack && payout != kWin && self && un::CallBool(R.tableIn, self))
        payout = kWin;
    oPayout(self, payout, delay, mi);
}

bool Supported(const std::string& id) {
    if (id == "casino_slots") return A.slots;
    if (id == "casino_bus") return A.bus;
    if (id == "casino_blackjack") return A.blackjack;
    return false;
}

bool Resolve(std::string& err) {
    const char* a = "Assembly-CSharp";
    R.slots = un::C(a, "ScheduleOne.Casino", "SlotMachine");
    R.bus = un::C(a, "ScheduleOne.Casino", "RTBGameController");
    R.blackjack = un::C(a, "ScheduleOne.Casino", "BlackjackGameController");
    R.conn = un::C("FishNet.Runtime", "FishNet.Connection", "NetworkConnection");
    R.spin = un::M(R.slots, "RpcLogic___StartSpin_2659526290", 3);
    R.isLocal = un::M(R.conn, "get_IsLocalClient", 0);
    R.answer = un::M(R.bus, "RpcLogic___NotifyAnswer_431000436", 1);
    R.setAnswer = un::M(R.bus, "SetLocalPlayerAnswer", 1);
    R.busIn = un::M(R.bus, "get_IsLocalPlayerInCurrentRound", 0);
    R.payout = un::M(R.blackjack, "RemoveLocalPlayerFromGame", 2);
    R.tableIn = un::M(R.blackjack, "get_IsLocalPlayerInCurrentRound", 0);
    A.slots = R.spin && R.isLocal;
    A.bus = R.answer && R.setAnswer && R.busIn;
    A.blackjack = R.payout && R.tableIn;
    if (!A.slots) LOG("casino: slot machines were not found");
    if (!A.bus) LOG("casino: Ride the Bus was not found");
    if (!A.blackjack) LOG("casino: blackjack was not found");
    if (!A.slots && !A.bus && !A.blackjack) {
        err = "the casino games were not found";
        return false;
    }
    return true;
}

bool Start(std::string& err) {
    std::string why;
    if (A.slots && !Hook(R.spin, (void*)&HookSpin, (void**)&oSpin, "slot machine spins", &why)) {
        A.slots = false;
        Broken("casino_slots", why);
    }
    if (A.bus && !Hook(R.answer, (void*)&HookAnswer, (void**)&oAnswer, "Ride the Bus answers", &why)) {
        A.bus = false;
        Broken("casino_bus", why);
    }
    if (A.blackjack && !Hook(R.payout, (void*)&HookPayout, (void**)&oPayout, "blackjack payouts", &why)) {
        A.blackjack = false;
        Broken("casino_blackjack", why);
    }
    if (!A.slots && !A.bus && !A.blackjack) {
        err = "nothing could be attached";
        return false;
    }
    return true;
}

void Tick(const Ctx& c) {
    bool live = c.inWorld && c.player && c.cheats && !c.stopping;
    slotsOn = live && A.slots && c.s.On("casino_slots");
    busOn = live && A.bus && c.s.On("casino_bus");
    blackjackOn = live && A.blackjack && c.s.On("casino_blackjack");
}

void Release(const Ctx&) {
    slotsOn = false;
    busOn = false;
    blackjackOn = false;
}

}

const Group& CasinoGroup() {
    static Group g{"Casino", &Resolve, &Supported, &Tick, nullptr, &Release, nullptr, &Start};
    return g;
}

}
