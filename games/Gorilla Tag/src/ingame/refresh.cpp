#include "ingame/groups.h"
#include "ingame/gt.h"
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
const double kSettle = 0.4;
const double kFirstLook = 0.5;
const double kGiveUp = 6.0;
const double kUnreadable = 3.0;
const size_t kMaxRates = 32;

un::Fn listRates("OVRPlugin", "get_systemDisplayFrequenciesAvailable", 0);
un::Fn getRate("OVRPlugin", "get_systemDisplayFrequency", 0);
un::Fn setRate("OVRPlugin", "set_systemDisplayFrequency", {"System.Single"});
un::Fd xrActive("GorillaTagger", "xrSubsystemIsActive");

struct State {
    std::vector<float> rates;
    bool listed = false;
    bool toldNone = false;
    float original = 0.0f;
    float asked = 0.0f;
    double askedAt = 0.0;
    bool checked = true;
    float pick = -1.0f;
    double pickAt = 0.0;
    float shown = 0.0f;
    double unreadSince = -1.0;
} hz;

std::string Say(const char* fmt, float v) {
    char buf[96];
    std::snprintf(buf, sizeof(buf), fmt, v);
    return buf;
}

bool Methods() { return listRates.ok() && getRate.ok() && setRate.ok() && xrActive.ok(); }

bool Ready(const World& w) { return Methods() && un::Alive(w.tagger) && xrActive.Get<bool>(w.tagger); }

float Current() {
    float v = getRate.Val<float>(nullptr, {}, 0.0f);
    return std::isfinite(v) && v > 0.0f ? v : 0.0f;
}

void Request(float v) { setRate.Call(nullptr, {&v}); }

void LoadRates() {
    hz.listed = true;
    hz.rates.clear();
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
}

float Nearest(float v) {
    float best = hz.rates.front();
    for (float r : hz.rates)
        if (std::fabs(r - v) <= std::fabs(best - v)) best = r;
    return best;
}

float Snap(float p, float from, int& edge) {
    const std::vector<float>& r = hz.rates;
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
    return Nearest(p);
}

void Clear() {
    hz.original = 0.0f;
    hz.asked = 0.0f;
    hz.askedAt = 0.0;
    hz.checked = true;
    hz.pick = -1.0f;
    hz.pickAt = 0.0;
    hz.shown = 0.0f;
    hz.unreadSince = -1.0;
    hz.toldNone = false;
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
    if (hz.original <= 0.0f) return true;
    if (!Ready(w)) return false;
    float back = hz.original;
    float cur = Current();
    Request(back);
    if (c && cur > 0.0f && std::fabs(cur - back) > kSame) c->Note(Say("Hz changer off, back to %.0f Hz", back));
    hz.original = 0.0f;
    return true;
}

void Settle(const Ctx& c, float p) {
    float cur = ReadRate(c);
    if (cur <= 0.0f) return;
    float from = hz.shown > 0.0f ? hz.shown : Nearest(cur);
    int edge = 0;
    float target = Snap(p, from, edge);
    if (std::fabs(target - p) > 1e-3f) {
        gt::SetSlider("hz_rate", target);
        hz.pick = target;
        if (edge > 0) c.Note(Say("%.0f Hz is the most your headset has", target));
        if (edge < 0) c.Note(Say("%.0f Hz is the least your headset has", target));
    }
    hz.shown = target;
}

void Apply(const Ctx& c) {
    float target = hz.shown;
    if (std::fabs(target - hz.asked) > kSame) {
        float cur = ReadRate(c);
        if (cur <= 0.0f) return;
        hz.asked = target;
        if (std::fabs(cur - target) < kSame) {
            hz.checked = true;
            c.Note(Say("Your headset already runs at %.0f Hz", target));
            return;
        }
        if (hz.original <= 0.0f) hz.original = Nearest(cur);
        Request(target);
        hz.askedAt = c.now;
        hz.checked = false;
        return;
    }
    if (hz.checked) return;
    double since = c.now - hz.askedAt;
    if (since < kFirstLook) return;
    float cur = Current();
    if (cur > 0.0f && std::fabs(cur - target) < kSame) {
        hz.checked = true;
        c.Note(Say("Your headset runs at %.0f Hz now", target));
        return;
    }
    if (since < kGiveUp) return;
    hz.checked = true;
    if (cur > 0.0f) c.Note(Say("Your headset stayed at %.0f Hz", cur));
    else TellNone(c);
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
    if (!Ready(w)) return;
    if (!hz.listed) LoadRates();
    if (hz.rates.empty()) {
        TellNone(c);
        return;
    }
    float p = c.value("hz_rate", kFallback);
    if (hz.pick < 0.0f || std::fabs(p - hz.pick) > 1e-3f) {
        hz.pick = p;
        hz.pickAt = c.now;
        return;
    }
    if (c.now - hz.pickAt < kSettle) return;
    if (hz.shown <= 0.0f || std::fabs(p - hz.shown) > 1e-3f) Settle(c, p);
    if (hz.shown > 0.0f) Apply(c);
}

void Release(const Ctx& c) {
    if (c.w) Restore(nullptr, *c.w);
    Clear();
}

void Action(const std::string&, const std::vector<std::string>&, const Ctx&) {}

std::string Result(const std::string&, const std::vector<std::string>&) { return {}; }

}
