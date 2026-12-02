#include "ui/menu.h"
#include "common/link.h"
#include "ui/icons.h"
#include <nlohmann/json.hpp>
#include <algorithm>
#include <cmath>

namespace ui {

using core::Feature;
using core::Kind;
using nlohmann::json;

struct Menu::LiveHost {
    flink::Host host;
    unsigned long long retry = 0;
    unsigned long long nextState = 0;
    bool dirty = true;
    std::string last;
    long long ack = 0;
    std::deque<std::string> events;
};

void Menu::LiveFree::operator()(LiveHost* p) const { delete p; }

Menu::~Menu() = default;

bool Menu::InGameAllowed() {
    if (embedded || m.inGameMenu || !live || !live->host.Ready()) return true;
    return flink::Now() >= live->host.AppBeat() + 3000;
}

void Menu::Echo(const std::string& text, const char* icon) {
    if (!live || !live->host.Ready()) return;
    json e = {{"t", text}, {"i", icon ? icon : ""}};
    live->events.push_back(e.dump(-1, ' ', false, json::error_handler_t::replace));
    while (live->events.size() > 32) live->events.pop_front();
}

std::string Menu::LiveState(long long ack) const {
    json fs = json::object();
    for (const Feature& f : m.features)
        fs[f.id] = json::array({f.on, std::isfinite(f.value) ? f.value : f.def, f.available, f.building, f.missing});
    json j = {{"v", 1},
              {"ack", ack},
              {"world", m.inWorld},
              {"session", (int)m.session},
              {"guest", m.guestCheats},
              {"legit", m.legit},
              {"tier", m.legitTier},
              {"f", fs}};
    return j.dump(-1, ' ', false, json::error_handler_t::replace);
}

void Menu::RemoteCommand(const std::string& line) {
    json j = json::parse(line, nullptr, false);
    if (!j.is_object()) return;
    auto text = [&](const char* key) {
        auto it = j.find(key);
        return it != j.end() && it->is_string() ? it->get<std::string>() : std::string();
    };
    auto seq = j.find("s");
    if (seq != j.end() && seq->is_number_integer()) live->ack = std::max(live->ack, seq->get<long long>());
    Feature* f = m.find(text("id"));
    if (!f) return;
    std::string op = text("op");
    auto v = j.find("v");
    echo = true;
    if (op == "on" && f->kind == Kind::Toggle && v != j.end() && v->is_boolean()) {
        bool on = v->get<bool>();
        if (on && f->building) Notify(f->label + " is still being built", ICON_HAMMER);
        else if (on && !f->available) Notify(f->label + " is not available", ICON_LOCK);
        else if (on && !m.cheatsAllowed()) Notify("Cheats are off: you are not the host", ICON_USERS);
        else if (on != f->on) Toggle(*f, on);
    } else if (op == "value" && f->kind == Kind::Slider && v != j.end() && v->is_number()) {
        float x = v->get<float>();
        if (std::isfinite(x)) core::SetValue(m, *f, x);
    } else if (op == "run" && (f->kind == Kind::Action || f->kind == Kind::Input) && f->page.empty()) {
        if (f->building) {
            Notify(f->label + " is still being built", ICON_HAMMER);
        } else if (!f->available) {
            Notify(f->label + " is not available", ICON_LOCK);
        } else if (!m.cheatsAllowed()) {
            Notify("Cheats are off: you are not the host", ICON_USERS);
        } else {
            auto in = j.find("in");
            if (in != j.end() && in->is_array())
                for (size_t i = 0; i < f->inputs.size() && i < in->size(); ++i)
                    if ((*in)[i].is_string()) {
                        std::string s = (*in)[i].get<std::string>();
                        if (s.size() > 256) {
                            size_t n = 256;
                            while (n > 0 && ((unsigned char)s[n] & 0xC0) == 0x80) --n;
                            s.resize(n);
                        }
                        f->inputs[i] = s;
                    }
            if (f->kind == Kind::Input) {
                f->result.clear();
                if (f->apply) f->apply(*f);
                Notify(f->result.empty() ? f->label + " sent" : f->result, f->result.empty() ? ICON_CHECK : ICON_INFO);
            } else if (f->confirm) {
                Feature* pf = f;
                WithBackup([this, pf] {
                    if (pf->apply) pf->apply(*pf);
                    Notify(pf->label + " done", ICON_CHECK);
                });
            } else {
                RunAction(*f);
            }
        }
    }
    echo = false;
}

void Menu::Live() {
    if (embedded || liveOff || closing) return;
    try {
        if (!live) {
            if (!flink::InsideDll()) {
                liveOff = true;
                return;
            }
            live.reset(new LiveHost());
        }
        LiveHost& L = *live;
        unsigned long long now = flink::Now();
        if (!L.host.Ready()) {
            if (now < L.retry) return;
            L.retry = now + 5000;
            if (!L.host.Start()) return;
            L.dirty = true;
        }
        std::string state;
        const std::string* publish = nullptr;
        if (L.dirty || now >= L.nextState) {
            state = LiveState(L.ack);
            L.nextState = now + 200;
            L.dirty = false;
            if (state != L.last) publish = &state;
        }
        std::string commands;
        if (!L.host.Swap(commands, publish, L.events)) {
            if (publish) L.dirty = true;
            return;
        }
        if (publish) L.last = std::move(state);
        size_t at = 0;
        while (at < commands.size()) {
            size_t nl = commands.find('\n', at);
            if (nl == std::string::npos) nl = commands.size();
            if (nl > at) RemoteCommand(commands.substr(at, nl - at));
            at = nl + 1;
            L.dirty = true;
        }
    } catch (...) {
        echo = false;
    }
}

}
