#include "core/mc_features.h"
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstring>

namespace mc {

using nlohmann::json;

namespace {

std::string Str(const json& o, const char* key) {
    auto it = o.find(key);
    return it != o.end() && it->is_string() ? it->get<std::string>() : std::string();
}

bool Bool(const json& o, const char* key, bool def) {
    auto it = o.find(key);
    return it != o.end() && it->is_boolean() ? it->get<bool>() : def;
}

long long Int(const json& o, const char* key, long long def) {
    auto it = o.find(key);
    return it != o.end() && it->is_number() ? it->get<long long>() : def;
}

std::string Goal(const std::string& goal) {
    auto num = [&](const char* key, std::string& out) {
        size_t at = goal.find(key);
        if (at == std::string::npos) return false;
        size_t s = at + std::strlen(key), e = s;
        while (e < goal.size() && (std::isdigit((unsigned char)goal[e]) || goal[e] == '-')) ++e;
        out = goal.substr(s, e - s);
        return e > s;
    };
    std::string x, y, z;
    bool hx = num("x=", x), hy = num("y=", y), hz = num("z=", z);
    if (hx && hz) return hy ? x + " " + y + " " + z : x + " " + z;
    if (hy) return "height " + y;
    return goal;
}

void ParseOwn(const json& o, Own& out) {
    out.present = true;
    out.ready = Bool(o, "ready", false);
    out.why = Str(o, "why");
    out.where = (int)std::clamp<long long>(Int(o, "where", 0), 0, 4);
    out.gm = Str(o, "gm");
    out.noteSeq = Int(o, "noteSeq", 0);
    out.items = Int(o, "items", 0);
    out.pics = Int(o, "pics", 0);
    out.builds = Int(o, "builds", 0);
    out.picDir = Str(o, "picDir");
    out.progress = Str(o, "progress");
    auto notes = o.find("notes");
    if (notes != o.end() && notes->is_array())
        for (const auto& n : *notes)
            if (n.is_string()) out.notes.push_back(n.get<std::string>());
    auto on = o.find("on");
    if (on != o.end() && on->is_object())
        for (const auto& e : on->items())
            if (e.value().is_boolean()) out.on[e.key()] = e.value().get<bool>();
    auto val = o.find("val");
    if (val != o.end() && val->is_object())
        for (const auto& e : val->items())
            if (e.value().is_number()) out.values[e.key()] = e.value().get<double>();
    auto text = o.find("text");
    if (text != o.end() && text->is_object())
        for (const auto& e : text->items())
            if (e.value().is_string()) out.texts[e.key()] = e.value().get<std::string>();
    auto hud = o.find("hud");
    if (hud != o.end() && hud->is_object()) {
        Hud& h = out.hud;
        h.on = true;
        h.name = Str(*hud, "name");
        h.hint = Str(*hud, "hint");
        h.done = Int(*hud, "done", 0);
        h.total = Int(*hud, "total", 0);
        h.layer = (int)Int(*hud, "layer", 0);
        h.wrong = (int)Int(*hud, "wrong", 0);
        h.turned = (int)Int(*hud, "turned", 0);
        h.extra = (int)Int(*hud, "extra", 0);
        h.kinds = (int)Int(*hud, "kinds", 0);
        auto needs = hud->find("needs");
        if (needs != hud->end() && needs->is_array())
            for (const auto& n : *needs) {
                if (!n.is_object()) continue;
                Need x;
                x.item = Str(n, "id");
                x.name = Str(n, "name");
                x.have = Int(n, "have", 0);
                x.need = Int(n, "need", 0);
                h.needs.push_back(std::move(x));
            }
    }
}

const char* kShapes[][2] = {{"Ball", "A round ball"},
                            {"Cube", "A square block"},
                            {"Cylinder", "A round pillar as tall as it is wide"},
                            {"Flat circle", "One block thick, good for floors and paths"}};
const char* kModes[][2] = {{"Paint", "Puts the block everywhere in the shape"},
                           {"Fill air", "Only fills empty space, never replaces blocks"},
                           {"Replace", "Only changes the kind of block you start on"},
                           {"Cover", "Lays the block on top of the ground, like snow"},
                           {"Flatten", "Clears above and fills below, so the ground gets flat"},
                           {"Erase", "Removes the blocks"}};

void ApplyOwn(core::Model& m, bool linked, const Live& st, const std::function<bool(const std::string&)>& hold) {
    const Own& o = st.own;
    bool creative = o.gm == "creative";
    for (core::Feature& f : m.features) {
        if (!IsOwn(f.id)) continue;
        const char* why = nullptr;
        if (!linked) why = "Start Minecraft from Fathom to use this";
        else if (!o.present) why = "Update Fathom to use this";
        else if (!o.ready) why = o.why.empty() ? "Not ready yet" : o.why.c_str();
        else if (o.where == NoWorld) why = "Join a world first";
        else if (OwnWorldOnly(f.id) && o.where != OwnWorld) why = "Only works in your own world";
        else if ((f.id == "add_items" || f.id == "spawn_items") && o.where != OwnWorld && !creative) why = "Only works in your own world";
        f.available = why == nullptr;
        if (why) f.missing = why;
        if (!linked || !o.present) {
            if (f.kind == core::Kind::Toggle && f.counts) f.on = false;
            continue;
        }
        if (hold(f.id)) continue;
        auto b = o.on.find(f.id);
        if (b != o.on.end() && f.kind == core::Kind::Toggle && f.counts) f.on = b->second;
        auto t = o.texts.find(f.id);
        if (t != o.texts.end()) {
            if (f.kind == core::Kind::Action && (f.id == "schematic_lock" || f.id == "find_color")) f.actionLabel = t->second;
            else f.hint = t->second;
        }
    }
    auto shape = o.values.find("brush_shape");
    if (shape != o.values.end())
        if (core::Feature* f = m.find("brush_shape")) {
            int i = std::clamp((int)shape->second, 0, 3);
            f->actionLabel = kShapes[i][0];
            f->hint = std::string(kShapes[i][1]) + ". Press for the next shape";
        }
    auto mode = o.values.find("brush_mode");
    if (mode != o.values.end())
        if (core::Feature* f = m.find("brush_mode")) {
            int i = std::clamp((int)mode->second, 0, 5);
            f->actionLabel = kModes[i][0];
            f->hint = std::string(kModes[i][1]) + ". Press for the next one";
        }
    m.warning = linked && o.present && (o.where == Server || o.where == Realm) ? "Warning: can get you banned on servers" : "";
}

}

bool ParseLive(const std::string& text, Live& out) {
    out = Live();
    json j = json::parse(text, nullptr, false);
    if (!j.is_object()) return false;
    out.session = Str(j, "session");
    out.ack = Int(j, "ack", 0);
    out.mc = Str(j, "mc");
    out.client = Str(j, "client");
    out.night = Bool(j, "night", false);
    out.nightOn = Bool(j, "nightOn", true);
    out.world = Bool(j, "world", false);
    out.baritone = Bool(j, "baritone", false);
    out.pathing = Bool(j, "pathing", false);
    out.menu = Bool(j, "menu", false);
    out.unselected = Bool(j, "unselected", false);
    out.held = (int)std::clamp<long long>(Int(j, "held", 0), 0, 10000);
    out.task = Str(j, "task");
    out.goal = Str(j, "goal");
    out.eta = Int(j, "eta", -1);
    auto hacks = j.find("hacks");
    if (hacks != j.end() && hacks->is_object())
        for (const auto& e : hacks->items())
            if (e.value().is_boolean()) out.hacks[e.key()] = e.value().get<bool>();
    auto settings = j.find("settings");
    if (settings != j.end() && settings->is_object())
        for (const auto& e : settings->items()) {
            if (e.value().is_boolean()) out.flags[e.key()] = e.value().get<bool>();
            else if (e.value().is_number()) out.numbers[e.key()] = e.value().get<double>();
        }
    auto pos = j.find("pos");
    if (pos != j.end() && pos->is_array() && pos->size() == 3 && (*pos)[0].is_number() && (*pos)[1].is_number() && (*pos)[2].is_number()) {
        out.hasPos = true;
        for (int i = 0; i < 3; ++i) out.pos[i] = (*pos)[i].get<int>();
    }
    auto own = j.find("own");
    if (own != j.end() && own->is_object()) ParseOwn(*own, out.own);
    return true;
}

json Command(core::Feature& f) {
    if (IsOwn(f.id)) {
        json c = {{"op", "f"}, {"id", f.id}};
        if (f.kind == core::Kind::Toggle) c["on"] = f.on;
        if (f.kind == core::Kind::Slider) c["value"] = f.value;
        if (f.kind == core::Kind::Input) c["inputs"] = f.inputs;
        return c;
    }
    if (IsHack(f)) return {{"op", "hack"}, {"name", f.id}, {"on", f.on}};
    if (const char* name = BaritoneSetting(f)) {
        if (f.kind == core::Kind::Slider) return json();
        return {{"op", "bset"}, {"name", name}, {"value", f.on ? "true" : "false"}};
    }
    std::string error;
    std::string cmd = BaritoneCommand(f, error);
    if (cmd.empty()) {
        f.result = error;
        return json();
    }
    f.result = "Sent to Baritone: " + cmd;
    return {{"op", "baritone"}, {"text", cmd}};
}

json SliderCommand(const core::Feature& f) {
    if (IsOwn(f.id)) return {{"op", "f"}, {"id", f.id}, {"value", f.value}};
    const char* name = BaritoneSetting(f);
    if (!name) return json();
    char buf[32];
    std::snprintf(buf, sizeof(buf), f.step >= 1.0f ? "%.0f" : "%.2f", f.value);
    return {{"op", "bset"}, {"name", name}, {"value", buf}};
}

void ApplyLive(core::Model& m, bool linked, const Live& st, const std::function<bool(const std::string&)>& hold, const std::string& gotoHint) {
    const char* offline = "Start Minecraft from Fathom to use this";
    if (!linked) {
        m.unselected = false;
        m.heldCount = 0;
    } else if (!hold("alloff")) {
        m.unselected = st.unselected;
        m.heldCount = st.held;
    }
    for (core::Feature& f : m.features) {
        if (IsOwn(f.id)) continue;
        if (IsHack(f)) {
            auto it = st.hacks.find(f.id);
            bool exists = linked && it != st.hacks.end();
            f.available = exists && st.world && st.nightOn;
            f.missing = !linked ? offline
                      : !st.night ? "The cheats are missing here, play the Fathom install"
                      : !exists ? "Not in this Minecraft version"
                      : !st.nightOn ? "The cheats are switched off in the game"
                                    : "Join a world first";
            if (!linked) f.on = false;
            else if (exists && !hold(f.id)) f.on = it->second;
        } else if (const char* name = BaritoneSetting(f)) {
            f.available = linked && st.baritone;
            f.missing = !linked ? offline : "Baritone is not in this Minecraft install";
            if (linked && !hold(f.id)) {
                if (f.kind == core::Kind::Toggle) {
                    auto b = st.flags.find(name);
                    if (b != st.flags.end()) f.on = b->second;
                } else {
                    auto v = st.numbers.find(name);
                    if (v != st.numbers.end()) f.value = (float)v->second;
                }
            }
        } else {
            f.available = linked && st.baritone && st.world;
            f.missing = !linked ? offline : !st.baritone ? "Baritone is not in this Minecraft install" : "Join a world first";
        }
    }
    if (core::Feature* f = m.find("b_stop")) f->hint = TaskText(linked, st);
    if (core::Feature* f = m.find("b_goto"))
        f->hint = linked && st.hasPos ? "You are at " + std::to_string(st.pos[0]) + " " + std::to_string(st.pos[1]) + " " + std::to_string(st.pos[2])
                                      : gotoHint;
    ApplyOwn(m, linked, st, hold);
    m.inWorld = linked && st.world;
}

json SyncCommand(const core::Model& m) {
    json values = json::object();
    for (const core::Feature& f : m.features) {
        if (!OwnSynced(f)) continue;
        if (f.kind == core::Kind::Slider) values[f.id] = f.value;
        else values[f.id] = f.on;
    }
    return {{"op", "f"}, {"id", "sync"}, {"values", values}};
}

std::string TaskText(bool linked, const Live& st) {
    if (!linked) return "Start Minecraft from Fathom to use Baritone";
    if (!st.baritone) return "Baritone is not in this Minecraft install";
    std::string task = st.task;
    if (task.empty() || task == "INACTIVE")
        task = st.pathing && !st.goal.empty() ? "Walking to " + Goal(st.goal) : "Baritone is idle";
    else if (task.rfind("Custom Goal", 0) == 0)
        task = "Walking to " + Goal(st.goal.empty() ? task : st.goal);
    if (st.eta > 0 && task != "Baritone is idle") task += ", about " + std::to_string((st.eta + 19) / 20) + " s left";
    return task;
}

}
