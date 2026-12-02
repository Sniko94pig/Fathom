#include "launcher/live.h"
#include "ui/icons.h"
#include "ui/menu.h"
#include <nlohmann/json.hpp>
#include <algorithm>
#include <cmath>
#include <set>
#include <vector>

namespace launcher::live {

using nlohmann::json;

namespace {

const uint64_t kGrace = 2500;
const uint64_t kStartWait = 120000;
const uint64_t kToggleHold = 6000;
const uint64_t kSliderHold = 4000;

const char* Intern(const std::string& icon) {
    static std::set<std::string> pool;
    if (icon.empty() || icon.size() > 8) return ICON_INFO;
    if (pool.size() > 64 && !pool.count(icon)) return ICON_INFO;
    return pool.insert(icon).first->c_str();
}

bool Flag(const json& j, const char* key, bool def) {
    auto it = j.find(key);
    return it != j.end() && it->is_boolean() ? it->get<bool>() : def;
}

long long Whole(const json& j, const char* key, long long def) {
    auto it = j.find(key);
    return it != j.end() && it->is_number_integer() ? it->get<long long>() : def;
}

}

Game::Game(core::Model& model, const wchar_t* name) : m(model), exe(name ? name : L"") {
    seq = (long long)flink::Now();
    for (core::Feature& f : m.features)
        f.apply = [this](core::Feature& x) {
            if (!linked) return;
            uint64_t now = flink::Now();
            if (x.kind == core::Kind::Slider) {
                sliders[x.id].first = now;
                return;
            }
            Queue(x, x.kind == core::Kind::Toggle ? "on" : "run", now);
        };
    Offline(0);
}

bool Game::Waiting() const { return linked && beat && flink::Now() > beat + 3000; }

void Game::Queue(core::Feature& f, const char* op, uint64_t now) {
    json c = {{"s", ++seq}, {"id", f.id}, {"op", op}};
    if (f.kind == core::Kind::Toggle) c["v"] = f.on;
    else if (f.kind == core::Kind::Slider) c["v"] = f.value;
    else c["in"] = f.inputs;
    outbox.push_back(c.dump(-1, ' ', false, json::error_handler_t::replace));
    while (outbox.size() > 200) outbox.pop_front();
    if (f.kind == core::Kind::Toggle || f.kind == core::Kind::Slider) pending[f.id] = {seq, now, f.on};
}

void Game::Drop() {
    pending.clear();
    sliders.clear();
    outbox.clear();
    state.clear();
    ack = 0;
    beat = 0;
    fresh = false;
}

void Game::Offline(int next) {
    mode = next;
    const char* why = next == 0   ? "Start the game and press Inject to use this here"
                      : next == 1 ? "Waiting for the menu in the game to start\xe2\x80\xa6"
                                  : "Restart the game to use this here, or use the menu in the game";
    for (core::Feature& f : m.features) {
        f.available = false;
        f.missing = why;
        if (f.counts && f.kind == core::Kind::Toggle) f.on = false;
        if (f.counts && f.kind == core::Kind::Slider) f.value = f.def;
    }
    m.inWorld = false;
    m.session = core::Session::Solo;
    m.guestCheats = false;
    m.legit = false;
    Drop();
}

void Game::Mirror(uint64_t now) {
    mirrored = now;
    json j = json::parse(state, nullptr, false);
    if (!j.is_object()) return;
    ack = std::max(ack, Whole(j, "ack", 0));
    if (fresh) {
        fresh = false;
        seq = std::max(seq, ack);
    }
    m.inWorld = Flag(j, "world", false);
    m.session = (core::Session)std::clamp((int)Whole(j, "session", 0), 0, 2);
    m.guestCheats = Flag(j, "guest", false);
    m.legit = Flag(j, "legit", false);
    m.legitTier = std::clamp((int)Whole(j, "tier", 0), 0, 3);
    auto fs = j.find("f");
    bool list = fs != j.end() && fs->is_object();
    for (core::Feature& f : m.features) {
        auto e = list ? fs->find(f.id) : j.end();
        if (!list || e == fs->end() || !e->is_array() || e->size() < 5) {
            f.available = false;
            f.missing = "Restart the game to use this here";
            continue;
        }
        const json& a = *e;
        f.building = a[3].is_boolean() && a[3].get<bool>();
        if (!f.page.empty()) {
            f.available = false;
            f.missing = m.inGameMenu ? "Open this in the menu in the game" : "Turn on Menu in the game in Settings to use this";
            continue;
        }
        f.available = a[2].is_boolean() && a[2].get<bool>();
        f.missing = a[4].is_string() ? a[4].get<std::string>() : std::string("Not available right now");
        bool on = a[0].is_boolean() && a[0].get<bool>();
        float v = a[1].is_number() ? a[1].get<float>() : f.value;
        if (sliders.count(f.id)) continue;
        auto p = pending.find(f.id);
        if (p != pending.end()) {
            bool waiting = p->second.seq > ack;
            if (f.kind == core::Kind::Toggle) waiting = waiting || on != p->second.on;
            uint64_t hold = f.kind == core::Kind::Toggle ? kToggleHold : kSliderHold;
            if (waiting && now < p->second.at + hold) continue;
            pending.erase(p);
        }
        if (f.kind == core::Kind::Toggle && a[0].is_boolean()) f.on = on;
        if (f.kind == core::Kind::Slider && std::isfinite(v)) f.value = v;
    }
}

void Game::Pump(bool injected, ui::Menu& own, ui::Menu& shown) {
    uint64_t now = flink::Now();
    if (injected) seen = now;
    bool running = injected || (seen && now < seen + kGrace);
    if (!running) {
        if (client.Connected()) client.Close();
        since = 0;
        seen = 0;
        linked = false;
        if (mode != 0) Offline(0);
        own.remote = false;
        return;
    }
    if (!since) since = now;
    if (!client.Connected() && injected && now >= retry) {
        retry = now + 1000;
        if (client.Connect(flink::FindProcess(exe.c_str()))) {
            Drop();
            fresh = true;
        }
    }
    if (client.Connected()) {
        for (auto it = sliders.begin(); it != sliders.end();) {
            core::Feature* f = m.find(it->first);
            if (!f) {
                it = sliders.erase(it);
                continue;
            }
            bool settled = now >= it->second.first + 60;
            if (settled || now >= it->second.second + 100) {
                Queue(*f, "value", now);
                it->second.second = now;
            }
            if (settled) it = sliders.erase(it);
            else ++it;
        }
        std::string text;
        bool got = false;
        std::vector<std::string> events;
        uint64_t b = 0;
        int r = client.Swap(outbox, text, got, events, b);
        if (r < 0) {
            client.Close();
            linked = false;
        } else if (r > 0) {
            beat = b;
            if (got) {
                state = std::move(text);
                if (!linked) {
                    linked = true;
                    mode = 3;
                }
                Mirror(now);
            }
            for (const std::string& line : events) {
                json e = json::parse(line, nullptr, false);
                if (!e.is_object()) continue;
                auto t = e.find("t");
                auto i = e.find("i");
                if (t == e.end() || !t->is_string() || t->get<std::string>().empty()) continue;
                shown.Notify(t->get<std::string>(), Intern(i != e.end() && i->is_string() ? i->get<std::string>() : std::string()));
            }
        }
    } else {
        linked = false;
    }
    if (linked && !state.empty() && now >= mirrored + 500) Mirror(now);
    if (!linked) {
        int want = now < since + kStartWait ? 1 : 2;
        if (mode != want) Offline(want);
    }
    own.remote = linked;
}

}
