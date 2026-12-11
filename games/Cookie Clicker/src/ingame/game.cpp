#include "ingame/game.h"
#include "ingame/bridge.h"
#include "ingame/log.h"
#include <windows.h>
#include <nlohmann/json.hpp>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <mutex>

extern const unsigned char cookie_page_js[];
extern const unsigned int cookie_page_js_size;

namespace ccgame {

namespace {

using core::Feature;
using json = nlohmann::json;

constexpr int kMaxBuildings = 10000;
constexpr unsigned long long kKeepAlive = 1000;
constexpr unsigned long long kReplyWait = 10000;
constexpr unsigned long long kActWait = 20000;

struct Act {
    int id = 0;
    std::string label;
    json body;
    unsigned long long made = 0;
};

std::mutex ioLock;
std::string outbox;
bool outboxFull = false;
std::vector<bridge::Reply> inbox;
std::atomic<bool> installed{false};
std::atomic<bool> broken{false};
int installFails = 0;

std::vector<Act> acts;
int nextAct = 1;
bool queued = false;
bool inFlight = false;
unsigned long long sentAt = 0;
unsigned long long lastSent = 0;
bool needBoot = true;
bool pageSeen = false;
bool pageAsked = false;
bool ready = false;
bool ascending = false;
bool brokenShown = false;
bool stopWanted = false;
bool stopDone = false;
bool queuedStop = false;
bool flightStop = false;
int pageErrors = 0;
std::string lastState;
std::vector<std::vector<std::string>> names;
std::vector<std::string> notes;
std::vector<std::string> failsShown;

const std::string& PageSource() {
    static const std::string src((const char*)cookie_page_js, (size_t)cookie_page_js_size);
    return src;
}

const std::string& PageVersion() {
    static const std::string v = [] {
        uint32_t h = 2166136261u;
        for (unsigned char c : PageSource()) {
            h ^= c;
            h *= 16777619u;
        }
        return std::to_string(h & 0x7FFFFFFF);
    }();
    return v;
}

Feature* Find(core::Model& m, const char* id) {
    for (Feature& f : m.features)
        if (f.id == id) return &f;
    return nullptr;
}

bool On(core::Model& m, const char* id) {
    Feature* f = Find(m, id);
    return f && f->available && !f->building && f->on;
}

float Value(core::Model& m, const char* id, float def) {
    Feature* f = Find(m, id);
    if (!f || !f->available || f->building) return def;
    return f->value;
}

std::string Label(core::Model& m, const std::string& id) {
    for (Feature& f : m.features)
        if (f.id == id) return f.label;
    return id;
}

void Note(const std::string& s) {
    if (notes.size() < 32) notes.push_back(s);
}

std::wstring Wide(const std::string& s) {
    int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0);
    std::wstring w(n, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), w.data(), n);
    return w;
}

std::wstring Norm(const std::string& s) {
    std::wstring w = Wide(s), out;
    bool tag = false;
    for (wchar_t c : w) {
        if (c == L'<') tag = true;
        if (tag) {
            if (c == L'>') tag = false;
            continue;
        }
        if (IsCharAlphaNumericW(c)) out.push_back(c);
    }
    if (!out.empty()) CharLowerBuffW(out.data(), (DWORD)out.size());
    return out;
}

std::string Trim(const std::string& s) {
    size_t a = s.find_first_not_of(" \t\r\n");
    if (a == std::string::npos) return {};
    size_t b = s.find_last_not_of(" \t\r\n");
    return s.substr(a, b - a + 1);
}

std::string Plural(const std::string& name, long long n) {
    if (n == 1 || name.empty() || name == "You") return name;
    char last = name.back();
    char before = name.size() > 1 ? name[name.size() - 2] : 'a';
    if (last == 'y' && std::string("aeiou").find(before) == std::string::npos) return name.substr(0, name.size() - 1) + "ies";
    return name + "s";
}

std::string Count(double n) {
    if (n < 1e15) {
        char raw[40];
        sprintf_s(raw, "%.0f", std::floor(n));
        std::string digits = raw, out;
        int c = 0;
        for (int i = (int)digits.size() - 1; i >= 0; --i) {
            out.insert(out.begin(), digits[i]);
            if (++c % 3 == 0 && i > 0) out.insert(out.begin(), ',');
        }
        return out;
    }
    char b[40];
    sprintf_s(b, "%.3g", n);
    return b;
}

bool Digits(const std::string& s) {
    if (s.empty()) return false;
    for (char c : s)
        if (c < '0' || c > '9') return false;
    return true;
}

std::string Clean(const std::string& s) {
    std::string out;
    for (char c : s)
        if (c != ',' && c != '.' && c != ' ' && c != '\'' && c != '_') out.push_back(c);
    return out;
}

bool Blocked(Feature& row) {
    if (broken) {
        row.result = "Could not connect to the game";
        return true;
    }
    if (!pageSeen || !ready) {
        row.result = "Wait until the game has loaded";
        return true;
    }
    if (ascending) {
        row.result = "Not while ascending";
        return true;
    }
    return false;
}

void Queue(const std::string& id, json body) {
    Act a;
    a.id = nextAct++;
    a.label = id;
    a.body = std::move(body);
    a.made = GetTickCount64();
    if (acts.size() < 32) acts.push_back(std::move(a));
}

int MatchBuilding(const std::string& typed, std::string& err) {
    std::wstring n = Norm(typed);
    if (n.empty()) {
        err = "Type a building name, like Grandma or Farm";
        return -1;
    }
    for (size_t i = 0; i < names.size(); ++i)
        for (const std::string& s : names[i])
            if (!s.empty() && Norm(s) == n) return (int)i;
    std::vector<int> hits;
    if (n.size() >= 3) {
        for (size_t i = 0; i < names.size(); ++i)
            for (const std::string& s : names[i]) {
                std::wstring k = Norm(s);
                if (!k.empty() && k.compare(0, n.size(), n) == 0) {
                    hits.push_back((int)i);
                    break;
                }
            }
    }
    if (hits.size() == 1) return hits[0];
    if (hits.size() > 1) {
        err = "More than one building fits: ";
        for (size_t i = 0; i < hits.size() && i < 4; ++i) err += (i ? ", " : "") + names[hits[i]][0];
        return -1;
    }
    err = "No building called \"" + Trim(typed) + "\"";
    return -1;
}

void AddCookies(Feature& row) {
    std::string raw = Clean(Trim(row.inputs.empty() ? std::string() : row.inputs[0]));
    if (!Digits(raw)) {
        row.result = "Type how many cookies to add";
        return;
    }
    double n = std::strtod(raw.c_str(), nullptr);
    if (!(n > 0) || !std::isfinite(n) || n > 1e300) {
        row.result = n > 0 ? "That number is too big" : "Type how many cookies to add";
        return;
    }
    if (Blocked(row)) return;
    Queue(row.id, json::array({"cookies", n}));
    row.result = "Added " + Count(n) + " cookies";
}

void SpawnGolden(Feature& row) {
    if (Blocked(row)) return;
    Queue(row.id, json::array({"golden"}));
    row.result = "Golden cookie spawned";
}

void AddBuilding(Feature& row) {
    std::string typed = row.inputs.size() > 0 ? row.inputs[0] : std::string();
    std::string amount = Clean(Trim(row.inputs.size() > 1 ? row.inputs[1] : std::string()));
    long long n = 1;
    if (!amount.empty()) {
        if (!Digits(amount) || amount.size() > 12) {
            row.result = Digits(amount) ? "That number is too big" : "Type how many to add";
            return;
        }
        n = std::strtoll(amount.c_str(), nullptr, 10);
        if (n < 1) {
            row.result = "Type how many to add";
            return;
        }
    }
    if (Blocked(row)) return;
    std::string err;
    int idx = MatchBuilding(typed, err);
    if (idx < 0) {
        row.result = err;
        return;
    }
    bool capped = n > kMaxBuildings;
    if (capped) n = kMaxBuildings;
    const std::string& key = names[idx][0];
    Queue(row.id, json::array({"building", key, n}));
    row.result = "Added " + Count((double)n) + " " + Plural(key, n) + (capped ? " (10,000 at most each time)" : "");
}

json State(core::Model& m) {
    json p = json::object();
    p["u"] = On(m, "unlimited_cookies") ? 1 : 0;
    p["a"] = On(m, "auto_click") ? 1 : 0;
    p["r"] = Value(m, "auto_click_rate", 10.0f);
    p["p"] = Value(m, "click_power", 1.0f);
    p["g"] = On(m, "golden_cookies") ? 1 : 0;
    p["f"] = On(m, "free_shopping") ? 1 : 0;
    p["s"] = Value(m, "game_speed", 1.0f);
    return p;
}

std::string Code(core::Model& m) {
    const std::string& v = PageVersion();
    if (stopWanted) {
        return "(function () { var f = window.__fathomCookie; if (f && typeof f.stop === 'function') { try { f.stop(); } catch (e) {} } "
               "return '{\"stopped\":1}'; })()";
    }
    json p = State(m);
    lastState = p.dump();
    json list = json::array();
    for (const Act& a : acts) {
        json one = json::array({a.id});
        for (const auto& e : a.body) one.push_back(e);
        list.push_back(one);
    }
    p["act"] = list;
    if (names.empty()) p["names"] = 1;
    std::string payload = p.dump(-1, ' ', false, json::error_handler_t::replace);
    if (needBoot) return "(" + PageSource() + ")(" + v + ");window.__fathomCookie.sync(" + payload + ")";
    return "window.__fathomCookie && window.__fathomCookie.v === " + v + " ? window.__fathomCookie.sync(" + payload + ") : '{\"boot\":1}'";
}

void MarkBroken(core::Model& m, const std::string& why) {
    broken = true;
    for (Feature& f : m.features) {
        if (f.id.empty()) continue;
        f.available = false;
        f.missing = "Could not connect to the game";
        f.on = false;
    }
    if (!brokenShown) {
        brokenShown = true;
        LOG("the game's JavaScript engine could not be used: %s", why.c_str());
        Note("Fathom could not connect to the game. Close the game and try again");
    }
}

void HandlePage(core::Model& m, const std::string& text) {
    inFlight = false;
    json j = json::parse(text, nullptr, false);
    if (j.is_discarded() || !j.is_object()) {
        LOG("unreadable answer from the game page");
        return;
    }
    if (j.contains("stopped")) {
        if (stopWanted) stopDone = true;
        else needBoot = true;
        return;
    }
    if (j.contains("boot")) {
        needBoot = true;
        return;
    }
    if (j.contains("err")) {
        std::string e = j["err"].is_string() ? j["err"].get<std::string>() : j["err"].dump();
        if (pageErrors++ < 5) LOG("game page error: %s", e.c_str());
        if (e.find("Script failed to execute") != std::string::npos || needBoot) needBoot = true;
        return;
    }
    if (!j.contains("v")) return;
    needBoot = false;
    pageSeen = true;
    bool wasReady = ready;
    ready = j.value("ready", 0) != 0;
    ascending = j.value("asc", 0) != 0;
    if (ready && !wasReady) LOG("game page ready");
    if (!ready && wasReady) LOG("game page not ready");
    if (j.contains("names") && j["names"].is_array()) {
        std::vector<std::vector<std::string>> list;
        for (const auto& row : j["names"]) {
            if (!row.is_array() || row.empty() || !row[0].is_string()) continue;
            std::vector<std::string> one;
            for (const auto& s : row) one.push_back(s.is_string() ? s.get<std::string>() : std::string());
            list.push_back(std::move(one));
        }
        if (!list.empty()) {
            names = std::move(list);
            LOG("buildings found: %d", (int)names.size());
        }
    }
    if (j.contains("done") && j["done"].is_array()) {
        for (const auto& d : j["done"]) {
            if (!d.is_array() || d.size() < 2 || !d[0].is_number_integer()) continue;
            int id = d[0].get<int>();
            std::string msg = d[1].is_string() ? d[1].get<std::string>() : std::string();
            for (size_t i = 0; i < acts.size(); ++i) {
                if (acts[i].id != id) continue;
                if (!msg.empty()) {
                    Note(Label(m, acts[i].label) + ": " + msg);
                    LOG("%s: %s", acts[i].label.c_str(), msg.c_str());
                }
                acts.erase(acts.begin() + (long long)i);
                break;
            }
        }
    }
    if (j.contains("fail") && j["fail"].is_array()) {
        for (const auto& f : j["fail"]) {
            if (!f.is_array() || f.size() < 2 || !f[0].is_string()) continue;
            std::string id = f[0].get<std::string>();
            std::string msg = f[1].is_string() ? f[1].get<std::string>() : std::string();
            LOG("%s failed in the game: %s", id.c_str(), msg.c_str());
            bool shown = false;
            for (const std::string& s : failsShown) shown = shown || s == id;
            if (!shown) {
                failsShown.push_back(id);
                Note(Label(m, id) + " did not work in this game version");
            }
        }
    }
}

}

void Wire(core::Model& m) {
    for (Feature& f : m.features) {
        f.available = true;
        f.missing.clear();
        if (f.id == "add_cookies") f.apply = AddCookies;
        else if (f.id == "spawn_golden_cookie") f.apply = SpawnGolden;
        else if (f.id == "add_building") f.apply = AddBuilding;
        else f.apply = [](Feature&) {};
    }
}

void Step(core::Model& m, unsigned long long now) {
    std::vector<bridge::Reply> got;
    {
        std::lock_guard<std::mutex> g(ioLock);
        got.swap(inbox);
    }
    for (const bridge::Reply& r : got) {
        for (const std::string& s : r.replies) HandlePage(m, s);
        bool wasStop = false;
        if (r.hadCode) {
            queued = false;
            wasStop = queuedStop;
            queuedStop = false;
        }
        switch (r.status) {
        case bridge::Status::Sent:
            if (r.hadCode) {
                inFlight = true;
                flightStop = wasStop;
                sentAt = now;
                pageSeen = true;
            }
            break;
        case bridge::Status::Idle:
        case bridge::Status::Busy:
            break;
        case bridge::Status::NoPage:
            if (r.hadCode) inFlight = false;
            if (pageSeen || !pageAsked) LOG("waiting for the game page");
            pageAsked = true;
            pageSeen = false;
            ready = false;
            needBoot = true;
            if (stopWanted) stopDone = true;
            break;
        case bridge::Status::NoHelper:
        case bridge::Status::Failed:
            if (r.hadCode) inFlight = false;
            if (pageErrors++ < 5) LOG("could not reach the game page: %s", r.error.c_str());
            if (wasStop) stopDone = true;
            break;
        case bridge::Status::Broken:
            MarkBroken(m, r.error);
            break;
        }
    }
    if (broken) {
        if (!brokenShown) MarkBroken(m, "unknown");
        stopDone = true;
        return;
    }
    if (inFlight && now - sentAt > kReplyWait) {
        LOG("the game page did not answer in time");
        inFlight = false;
        if (flightStop) stopDone = true;
    }
    for (size_t i = 0; i < acts.size();) {
        if (now - acts[i].made > kActWait) {
            Note(Label(m, acts[i].label) + ": the game did not answer");
            acts.erase(acts.begin() + (long long)i);
        } else {
            ++i;
        }
    }
    if (stopDone || queued || inFlight) return;
    bool due = stopWanted || needBoot || !acts.empty() || now - lastSent >= kKeepAlive || State(m).dump() != lastState;
    if (!due) return;
    std::string code = Code(m);
    {
        std::lock_guard<std::mutex> g(ioLock);
        outbox = std::move(code);
        outboxFull = true;
    }
    queued = true;
    queuedStop = stopWanted;
    lastSent = now;
}

std::vector<std::string> TakeNotes() {
    std::vector<std::string> out;
    out.swap(notes);
    return out;
}

std::string Status(bool& good) {
    good = false;
    if (broken) return "Could not connect";
    if (!pageSeen) return "Waiting for the game";
    if (!ready) return "Game loading";
    if (ascending) return "Ascending";
    good = true;
    return "Game loaded";
}

void UiTick() {
    if (broken) return;
    std::string code;
    bool have = false;
    {
        std::lock_guard<std::mutex> g(ioLock);
        if (outboxFull) {
            code.swap(outbox);
            outboxFull = false;
            have = true;
        }
    }
    bridge::Reply r;
    if (!installed) {
        std::string err;
        bool brk = false;
        if (!bridge::Install(err, brk)) {
            if (++installFails >= 30) brk = true;
            r.status = brk ? bridge::Status::Broken : bridge::Status::NoHelper;
            r.error = err;
            r.hadCode = have;
            if (brk) broken = true;
            std::lock_guard<std::mutex> g(ioLock);
            inbox.push_back(std::move(r));
            return;
        }
        installed = true;
        installFails = 0;
    }
    r = bridge::Push(code);
    r.hadCode = have;
    if (r.status == bridge::Status::NoHelper) installed = false;
    if (r.status == bridge::Status::Broken) broken = true;
    std::lock_guard<std::mutex> g(ioLock);
    if (inbox.size() < 64) inbox.push_back(std::move(r));
}

void UiStop() {
    if (installed && !broken) bridge::Remove();
    installed = false;
}

void RequestStop() {
    if (stopWanted) return;
    stopWanted = true;
    stopDone = false;
    if (!pageSeen && pageAsked) stopDone = true;
}

bool Stopped() { return stopDone; }

}
