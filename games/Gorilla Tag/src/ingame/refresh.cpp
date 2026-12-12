#include "ingame/groups.h"
#include "ingame/gt.h"
#include <windows.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

namespace gthz {

namespace {

using gt::Ctx;
using gt::World;

const float kSame = 0.5f;
const float kOneStep = 1.5f;
const float kLowest = 20.0f;
const float kHighest = 500.0f;
const float kFallback = 120.0f;
const float kLeast = 24.0f;
const int kMostSplit = 6;
const double kSettle = 0.4;
const double kFirstLook = 0.5;
const double kGiveUp = 6.0;
const double kUnreadable = 3.0;
const double kTimerSlack = 0.0012;
const double kSlowWait = 3.0;
const float kSlowShare = 0.85f;
const size_t kMaxRates = 32;

un::Fn listRates("OVRPlugin", "get_systemDisplayFrequenciesAvailable", 0);
un::Fn getRate("OVRPlugin", "get_systemDisplayFrequency", 0);
un::Fn setRate("OVRPlugin", "set_systemDisplayFrequency", {"System.Single"});
un::Fd xrActive("GorillaTagger", "xrSubsystemIsActive");
un::Fd forcePerf("GorillaTagger", "_forcePerfRefreshRate");
un::Fd perfRate("GorillaTagger", "_perfRefreshRate");
un::Fd forceCheck("GorillaTagger", "_forceFramerateCheck");
un::Fd drawnRate("GorillaTagger", "SmoothedFramerate");

struct State {
    std::vector<float> rates;
    std::vector<float> choices;
    bool listed = false;
    bool toldNone = false;
    float original = 0.0f;
    float asked = 0.0f;
    float askedGame = 0.0f;
    double askedAt = 0.0;
    bool checked = true;
    float pick = -1.0f;
    double pickAt = 0.0;
    float shown = 0.0f;
    float headset = 0.0f;
    double unreadSince = -1.0;
    double lowSince = -1.0;
    double slowSince = -1.0;
    bool toldSlow = false;
} hz;

struct Lowered {
    bool on = false;
    float game = 0.0f;
    bool savedForce = false;
    float savedRate = 0.0f;
    un::Hold tagger;
} low;

struct Pacer {
    double due = 0.0;
    double period = 0.0;
    HANDLE timer = nullptr;
    bool triedTimer = false;
} pace;

std::string Say(const char* fmt, float v) {
    char buf[96];
    std::snprintf(buf, sizeof(buf), fmt, v);
    return buf;
}

std::string Say(const char* fmt, float a, float b) {
    char buf[128];
    std::snprintf(buf, sizeof(buf), fmt, a, b);
    return buf;
}

bool Methods() { return listRates.ok() && getRate.ok() && setRate.ok() && xrActive.ok(); }

bool GameFields() { return forcePerf.ok() && perfRate.ok() && forceCheck.ok(); }

bool Ready(const World& w) { return Methods() && un::Alive(w.tagger) && xrActive.Get<bool>(w.tagger); }

float Current() {
    float v = getRate.Val<float>(nullptr, {}, 0.0f);
    return std::isfinite(v) && v > 0.0f ? v : 0.0f;
}

void Request(float v) { setRate.Call(nullptr, {&v}); }

bool Divides(float rate, float n) {
    if (n < 1.0f) return false;
    float k = rate / n;
    return k >= 0.98f && std::fabs(k - std::round(k)) < 0.02f;
}

void AddChoice(float v) {
    for (float c : hz.choices)
        if (std::fabs(c - v) < kSame) return;
    hz.choices.push_back(v);
}

void LoadRates() {
    hz.listed = true;
    hz.rates.clear();
    hz.choices.clear();
    bool ok = false;
    mono::Object* arr = listRates.Call(nullptr, {}, &ok);
    if (!ok || !arr) return;
    size_t n = std::min(mono::Length(arr), kMaxRates);
    const float* p = n ? (const float*)mono::Data(arr, 4) : nullptr;
    if (!p) return;
    for (size_t i = 0; i < n; ++i) {
        float v = p[i];
        if (!std::isfinite(v) || v < kLowest || v > kHighest) continue;
        bool seen = false;
        for (float r : hz.rates)
            if (std::fabs(r - v) < kSame) seen = true;
        if (!seen) hz.rates.push_back(v);
    }
    std::sort(hz.rates.begin(), hz.rates.end());
    if (hz.rates.empty()) return;
    for (float r : hz.rates) AddChoice(r);
    if (GameFields())
        for (float v = kLeast; v < hz.rates.front() - kSame; v += 1.0f) AddChoice(v);
    std::sort(hz.choices.begin(), hz.choices.end());
    std::string list;
    for (float r : hz.rates) list += (list.empty() ? "" : ", ") + Say("%.0f", r);
    LOG("hz changer: headset rates %s, lowest pick %.0f Hz", list.c_str(), hz.choices.front());
}

float NearestRate(float v) {
    float best = hz.rates.front();
    for (float r : hz.rates)
        if (std::fabs(r - v) <= std::fabs(best - v)) best = r;
    return best;
}

float NearestChoice(float v) {
    float best = hz.choices.front();
    for (float r : hz.choices)
        if (std::fabs(r - v) <= std::fabs(best - v)) best = r;
    return best;
}

float HeadsetFor(float n, float prefer) {
    for (float r : hz.rates)
        if (std::fabs(r - n) < kSame) return r;
    if (prefer > 0.0f && Divides(prefer, n)) return prefer;
    for (float r : hz.rates)
        if (Divides(r, n)) return r;
    return prefer > 0.0f ? NearestRate(prefer) : hz.rates.front();
}

float Snap(float p, float from, int& edge) {
    const std::vector<float>& r = hz.choices;
    edge = p > r.back() + kSame ? 1 : p < r.front() - kSame ? -1 : 0;
    for (float x : r)
        if (std::fabs(x - p) < kSame) return x;
    if (std::fabs(p - from) <= kOneStep) {
        if (p > from) {
            for (float x : r)
                if (x > p) return x;
            return r.back();
        }
        for (auto it = r.rbegin(); it != r.rend(); ++it)
            if (*it < p) return *it;
        return r.front();
    }
    return NearestChoice(p);
}

double Seconds() {
    static LARGE_INTEGER freq = [] {
        LARGE_INTEGER f;
        QueryPerformanceFrequency(&f);
        return f;
    }();
    LARGE_INTEGER t;
    QueryPerformanceCounter(&t);
    return (double)t.QuadPart / (double)freq.QuadPart;
}

void WaitUntil(double due) {
    if (!pace.triedTimer) {
        pace.triedTimer = true;
        pace.timer = CreateWaitableTimerExW(nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS);
    }
    for (;;) {
        double left = due - Seconds();
        if (left <= 0.0) return;
        if (pace.timer && left > kTimerSlack * 2.0) {
            LARGE_INTEGER t;
            t.QuadPart = -(LONGLONG)((left - kTimerSlack) * 1e7);
            if (SetWaitableTimerEx(pace.timer, &t, 0, nullptr, nullptr, nullptr, 0)) {
                WaitForSingleObject(pace.timer, 100);
                continue;
            }
        }
        if (left > 0.004) SwitchToThread();
        else YieldProcessor();
    }
}

void StopPacing() {
    pace.due = 0.0;
    pace.period = 0.0;
}

void Pace(float game) {
    double period = 1.0 / (double)game;
    double now = Seconds();
    if (pace.due <= 0.0 || std::fabs(pace.period - period) > 1e-6) {
        pace.period = period;
        pace.due = now + period;
        return;
    }
    if (now < pace.due) {
        WaitUntil(std::min(pace.due, now + period));
        pace.due += period;
    } else if (now - pace.due < period * 0.5) {
        pace.due += period;
    } else {
        pace.due = now + period;
    }
}

bool Raise() {
    StopPacing();
    if (!low.on) return false;
    mono::Object* t = low.tagger.get();
    if (un::Alive(t)) {
        perfRate.Set<float>(t, low.savedRate);
        forcePerf.Set<bool>(t, low.savedForce);
        forceCheck.Set<bool>(t, true);
    }
    low.on = false;
    low.game = 0.0f;
    low.tagger.reset();
    return true;
}

void Lower(const World& w, float game) {
    mono::Object* t = w.tagger;
    if (!GameFields() || !un::Alive(t)) return;
    if (low.on && low.tagger.get() != t) Raise();
    if (!low.on) {
        low.savedForce = forcePerf.Get<bool>(t, false);
        low.savedRate = perfRate.Get<float>(t, 0.0f);
        low.tagger.set(t);
        low.on = true;
    }
    if (low.game == game && forcePerf.Get<bool>(t, false) && std::fabs(perfRate.Get<float>(t, 0.0f) - game) < 0.01f) return;
    perfRate.Set<float>(t, game);
    forcePerf.Set<bool>(t, true);
    forceCheck.Set<bool>(t, true);
    low.game = game;
}

void Clear() {
    hz.original = 0.0f;
    hz.asked = 0.0f;
    hz.askedGame = 0.0f;
    hz.askedAt = 0.0;
    hz.checked = true;
    hz.pick = -1.0f;
    hz.pickAt = 0.0;
    hz.shown = 0.0f;
    hz.headset = 0.0f;
    hz.unreadSince = -1.0;
    hz.toldNone = false;
    hz.lowSince = -1.0;
    hz.slowSince = -1.0;
    hz.toldSlow = false;
}

void TellNone(const Ctx& c) {
    if (hz.toldNone) return;
    hz.toldNone = true;
    c.Note("Your headset does not let games change its Hz");
}

float ReadRate(const Ctx& c) {
    float cur = Current();
    if (cur > 0.0f) {
        hz.unreadSince = -1.0;
        return cur;
    }
    if (hz.unreadSince < 0.0) hz.unreadSince = c.now;
    else if (c.now - hz.unreadSince >= kUnreadable) TellNone(c);
    return 0.0f;
}

bool Restore(const Ctx* c, const World& w) {
    bool wasLow = Raise();
    if (wasLow) LOG("hz changer: game back to the headset's rate");
    if (hz.original <= 0.0f) {
        if (c && wasLow) {
            float cur = Current();
            if (cur > 0.0f) c->Note(Say("Hz changer off, back to %.0f Hz", cur));
        }
        return true;
    }
    if (!Ready(w)) return false;
    float back = hz.original;
    float cur = Current();
    Request(back);
    LOG("hz changer: headset back to %.0f Hz", back);
    if (c && (wasLow || (cur > 0.0f && std::fabs(cur - back) > kSame))) c->Note(Say("Hz changer off, back to %.0f Hz", back));
    hz.original = 0.0f;
    return true;
}

void Settle(const Ctx& c, float p) {
    float cur = ReadRate(c);
    if (cur <= 0.0f) return;
    float from = hz.shown > 0.0f ? hz.shown : NearestChoice(cur);
    int edge = 0;
    float target = Snap(p, from, edge);
    if (std::fabs(target - p) > 1e-3f) {
        gt::SetSlider("hz_rate", target);
        hz.pick = target;
        if (edge > 0) c.Note(Say("%.0f Hz is the most your headset has", target));
        if (edge < 0) c.Note(Say("%.0f Hz is the lowest the Hz changer goes", target));
    }
    hz.shown = target;
    hz.headset = HeadsetFor(target, hz.original > 0.0f ? hz.original : NearestRate(cur));
}

void Done(const Ctx& c, bool already) {
    if (hz.shown < hz.headset - kSame) c.Note(Say("The game runs at %.0f Hz now, your headset at %.0f Hz", hz.shown, hz.headset));
    else c.Note(Say(already ? "Your headset already runs at %.0f Hz" : "Your headset runs at %.0f Hz now", hz.headset));
}

void Apply(const Ctx& c, const World& w) {
    float target = hz.headset;
    if (std::fabs(target - hz.asked) > kSame || std::fabs(hz.shown - hz.askedGame) > kSame) {
        float cur = ReadRate(c);
        if (cur <= 0.0f) return;
        hz.asked = target;
        hz.askedGame = hz.shown;
        if (hz.shown < target - kSame) Lower(w, hz.shown);
        else Raise();
        hz.lowSince = low.on ? c.now : -1.0;
        hz.slowSince = -1.0;
        hz.toldSlow = false;
        LOG("hz changer: picked %.0f Hz, headset %.0f Hz (now %.0f Hz)", hz.shown, target, cur);
        if (std::fabs(cur - target) < kSame) {
            hz.checked = true;
            Done(c, true);
            return;
        }
        if (hz.original <= 0.0f) hz.original = NearestRate(cur);
        Request(target);
        hz.askedAt = c.now;
        hz.checked = false;
        return;
    }
    if (low.on) Lower(w, hz.shown);
    if (hz.checked) return;
    double since = c.now - hz.askedAt;
    if (since < kFirstLook) return;
    float cur = Current();
    if (cur > 0.0f && std::fabs(cur - target) < kSame) {
        hz.checked = true;
        LOG("hz changer: headset runs at %.0f Hz", cur);
        Done(c, false);
        return;
    }
    if (since < kGiveUp) return;
    hz.checked = true;
    if (cur <= 0.0f) {
        TellNone(c);
        return;
    }
    LOG("hz changer: headset stayed at %.0f Hz", cur);
    if (hz.shown < cur - kSame && GameFields()) {
        hz.headset = NearestRate(cur);
        hz.asked = hz.headset;
        Lower(w, hz.shown);
        hz.lowSince = c.now;
        c.Note(Say("Your headset stayed at %.0f Hz, the game runs at %.0f Hz on it", cur, hz.shown));
        return;
    }
    c.Note(Say("Your headset stayed at %.0f Hz", cur));
}

void CheckFrames(const Ctx& c, const World& w) {
    if (!low.on || hz.toldSlow || hz.lowSince < 0.0 || c.now - hz.lowSince < kSlowWait || !drawnRate.ok()) return;
    int drawn = drawnRate.Get<int>(w.tagger, 0);
    if (drawn <= 0 || (float)drawn >= low.game * kSlowShare) {
        hz.slowSince = -1.0;
        return;
    }
    if (hz.slowSince < 0.0) hz.slowSince = c.now;
    if (c.now - hz.slowSince < kSlowWait) return;
    hz.toldSlow = true;
    LOG("hz changer: the game draws about %d frames a second at %.0f Hz", drawn, low.game);
    c.Note(Say("The game only gets about %.0f frames a second, not %.0f", (float)drawn, low.game));
}

}

bool Resolve() { return true; }

bool Supported(const std::string& id) { return (id == "hz_changer" || id == "hz_rate") && Methods(); }

void Tick(const Ctx& c) {
    if (!c.w) return;
    const World& w = *c.w;
    if (c.stopping || !c.on("hz_changer")) {
        if (Restore(&c, w)) Clear();
        return;
    }
    if (!Ready(w)) {
        StopPacing();
        return;
    }
    if (!hz.listed) LoadRates();
    if (hz.choices.empty()) {
        TellNone(c);
        return;
    }
    float p = c.value("hz_rate", kFallback);
    if (hz.pick < 0.0f || std::fabs(p - hz.pick) > 1e-3f) {
        hz.pick = p;
        hz.pickAt = c.now;
    } else if (c.now - hz.pickAt >= kSettle) {
        if (hz.shown <= 0.0f || std::fabs(p - hz.shown) > 1e-3f) Settle(c, p);
        if (hz.shown > 0.0f) Apply(c, w);
    }
    CheckFrames(c, w);
    if (low.on && low.game > 0.0f) Pace(low.game);
    else StopPacing();
}

void Release(const Ctx& c) {
    if (c.w) Restore(nullptr, *c.w);
    else Raise();
    Clear();
    if (pace.timer) CloseHandle(pace.timer);
    pace.timer = nullptr;
    pace.triedTimer = false;
}

void Action(const std::string&, const std::vector<std::string>&, const Ctx&) {}

std::string Result(const std::string&, const std::vector<std::string>&) { return {}; }

}
