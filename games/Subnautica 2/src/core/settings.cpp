#include "core/model.h"
#include "imgui.h"
#include <nlohmann/json.hpp>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

namespace core {

using nlohmann::json;

static std::filesystem::path PathOf(const std::string& utf8) {
    int n = MultiByteToWideChar(CP_UTF8, 0, utf8.data(), (int)utf8.size(), nullptr, 0);
    std::wstring w(n > 0 ? n : 0, L' ');
    if (n > 0) MultiByteToWideChar(CP_UTF8, 0, utf8.data(), (int)utf8.size(), w.data(), n);
    return std::filesystem::path(w);
}

const char* KeyName(int key) {
    if (key < ImGuiKey_NamedKey_BEGIN || key >= ImGuiKey_NamedKey_END) return "None";
    return ImGui::GetKeyName((ImGuiKey)key);
}

static int KeyFromName(const std::string& name) {
    for (int k = ImGuiKey_NamedKey_BEGIN; k < ImGuiKey_NamedKey_END; ++k)
        if (name == ImGui::GetKeyName((ImGuiKey)k)) return k;
    return 0;
}

bool SaveItems(const std::vector<Item>& items, const std::string& path) {
    json arr = json::array();
    for (const Item& it : items) arr.push_back({{"id", it.id}, {"name", it.name}, {"category", it.category}, {"hidden", it.hidden}});
    std::ofstream out(PathOf(path), std::ios::binary | std::ios::trunc);
    if (!out) return false;
    out << arr.dump(1);
    return out.good();
}

bool LoadItems(std::vector<Item>& items, const std::string& path) {
    std::ifstream in(PathOf(path), std::ios::binary);
    if (!in) return false;
    json j = json::parse(in, nullptr, false);
    if (!j.is_array()) return false;
    std::vector<Item> list;
    try {
        for (const json& e : j)
            if (e.is_object())
                list.push_back({e.value("id", std::string()), e.value("name", std::string()), e.value("category", std::string()), e.value("hidden", false)});
    } catch (const json::exception&) {
        return false;
    }
    items = std::move(list);
    return true;
}

std::string SettingsText(const Model& m, bool live) {
    json j;
    j["version"] = 1;
    j["menu"] = {{"scale", m.menuScale},
                 {"opacity", m.menuOpacity},
                 {"blur", m.blur},
                 {"key_open", KeyName(m.keyOpen)},
                 {"key_unload", KeyName(m.keyUnload)},
                 {"in_game", m.inGameMenu}};
    json feats = json::object();
    for (const Feature& f : m.features) {
        json e;
        if (f.kind == Kind::Toggle && live) e["on"] = f.on;
        if (f.kind == Kind::Slider && live) e["value"] = f.value;
        if (live && !m.unselected)
            for (const auto& h : m.held) {
                if (h.first != f.id) continue;
                if (f.kind == Kind::Toggle) e["on"] = true;
                if (f.kind == Kind::Slider) e["value"] = h.second;
            }
        if (f.kind == Kind::Input && std::any_of(f.inputs.begin(), f.inputs.end(), [](const std::string& s) { return !s.empty(); }))
            e["inputs"] = f.inputs;
        if (f.key) e["key"] = KeyName(f.key);
        if (!e.empty()) feats[f.id] = e;
    }
    j["features"] = feats;
    if (live && m.unselected) {
        json held = json::array();
        for (const auto& h : m.held) held.push_back({{"id", h.first}, {"value", h.second}});
        j["unselected"] = held;
    }
    json locs = json::array();
    for (const Location& l : m.locations) locs.push_back({{"name", l.name}, {"x", l.x}, {"y", l.y}, {"z", l.z}});
    j["locations"] = locs;
    j["hub"] = {{"legs_to_seabed", m.legsToSeabed}};
    if (live) j["legit"] = {{"enabled", m.legit}};
    j["map"] = {{"show_picture", m.mapShowImage}, {"points", m.calibPoints}, {"u", {m.calibU[0], m.calibU[1]}}, {"v", {m.calibV[0], m.calibV[1]}}, {"x", {m.calibX[0], m.calibX[1]}}, {"y", {m.calibY[0], m.calibY[1]}}};
    if (!m.loadout.empty() || m.loadoutKey) {
        json items = json::array();
        for (const auto& e : m.loadout) items.push_back({{"id", e.first}, {"amount", e.second}});
        j["loadout"] = {{"key", KeyName(m.loadoutKey)}, {"items", items}};
    }
    return j.dump(2, ' ', false, json::error_handler_t::replace);
}

static std::string WithFileMods(const Model& m, const std::string& text) {
    std::ifstream in(PathOf(m.settingsPath), std::ios::binary);
    if (!in) return text;
    json old = json::parse(in, nullptr, false);
    json j = json::parse(text, nullptr, false);
    if (!old.is_object() || !j.is_object() || !old.contains("features") || !old["features"].is_object() || !j["features"].is_object()) return text;
    for (auto& [id, e] : old["features"].items()) {
        if (!e.is_object()) continue;
        const Feature* f = nullptr;
        for (const Feature& x : m.features)
            if (x.id == id) f = &x;
        bool fileWins = !f || (f->kind == Kind::Toggle && f->counts) || f->kind == Kind::Slider;
        if (!fileWins) continue;
        for (const char* k : {"on", "value"})
            if (e.contains(k)) j["features"][id][k] = e[k];
    }
    if (old.contains("unselected")) j["unselected"] = old["unselected"];
    else j.erase("unselected");
    return j.dump(2, ' ', false, json::error_handler_t::replace);
}

bool SaveSettings(const Model& m) {
    std::string text = SettingsText(m);
    if (m.keepFileMods) text = WithFileMods(m, text);
    std::string tmp = m.settingsPath + ".tmp";
    {
        std::ofstream out(PathOf(tmp), std::ios::binary | std::ios::trunc);
        if (!out) return false;
        out << text;
        if (!out.good()) return false;
    }
    return MoveFileExW(PathOf(tmp).c_str(), PathOf(m.settingsPath).c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
}

static void RestoreModsFrom(Model& m, const json& feats) {
    for (Feature& f : m.features) {
        if (!f.keep || f.building || f.id.rfind("unlock_", 0) == 0) continue;
        auto it = feats.find(f.id);
        if (it == feats.end() || !it->is_object()) continue;
        if (f.kind == Kind::Toggle && f.counts) {
            auto on = it->find("on");
            if (on != it->end() && on->is_boolean()) f.on = on->get<bool>();
        } else if (f.kind == Kind::Slider) {
            auto v = it->find("value");
            if (v == it->end() || !v->is_number()) continue;
            float x = v->get<float>();
            if (std::isfinite(x)) f.value = std::clamp(x, std::min(f.min, f.def), f.max);
        }
    }
}

static void RestoreHeld(Model& m, const json& j) {
    auto list = j.find("unselected");
    if (list == j.end() || !list->is_array()) return;
    m.unselected = true;
    m.held.clear();
    for (const json& e : *list) {
        if (!e.is_object()) continue;
        auto id = e.find("id"), v = e.find("value");
        if (id == e.end() || !id->is_string()) continue;
        const Feature* f = m.find(id->get<std::string>());
        if (!f || !f->keep || !f->counts || f->building || f->id.rfind("unlock_", 0) == 0) continue;
        float x = v != e.end() && v->is_number() ? v->get<float>() : f->def;
        if (std::isfinite(x)) m.held.push_back({f->id, x});
    }
}

static void ApplySettings(Model& m, const json& j) {
    if (j.contains("menu") && j["menu"].is_object()) {
        const json& u = j["menu"];
        m.menuScale = std::clamp(u.value("scale", m.menuScale), 0.8f, 1.4f);
        m.menuOpacity = std::clamp(u.value("opacity", m.menuOpacity), 0.5f, 1.0f);
        m.blur = u.value("blur", m.blur) && m.blurAvailable;
        m.inGameMenu = u.value("in_game", m.inGameMenu);
        int k = KeyFromName(u.value("key_open", std::string()));
        if (k) m.keyOpen = k;
        k = KeyFromName(u.value("key_unload", std::string()));
        if (k) m.keyUnload = k;
    }
    if (j.contains("map") && j["map"].is_object()) {
        const json& mp = j["map"];
        m.mapShowImage = mp.value("show_picture", true);
        m.calibPoints = std::clamp(mp.value("points", 0), 0, 2);
        auto pair = [&](const char* k, float* out) {
            if (mp.contains(k) && mp[k].is_array() && mp[k].size() == 2)
                for (int i = 0; i < 2; ++i) {
                    float v = mp[k][i].get<float>();
                    if (std::isfinite(v)) out[i] = v;
                }
        };
        pair("u", m.calibU);
        pair("v", m.calibV);
        pair("x", m.calibX);
        pair("y", m.calibY);
    }
    if (j.contains("hub") && j["hub"].is_object()) m.legsToSeabed = j["hub"].value("legs_to_seabed", m.legsToSeabed);
    if (j.contains("locations") && j["locations"].is_array()) {
        m.locations.clear();
        for (const json& l : j["locations"]) {
            if (!l.is_object()) continue;
            float x = l.value("x", 0.0f), y = l.value("y", 0.0f), z = l.value("z", 0.0f);
            if (!std::isfinite(x) || !std::isfinite(y) || !std::isfinite(z)) continue;
            m.locations.push_back({l.value("name", std::string("Location")), x, y, z});
        }
    }
    if (j.contains("loadout") && j["loadout"].is_object()) {
        const json& lo = j["loadout"];
        m.loadoutKey = KeyFromName(lo.value("key", std::string()));
        m.loadout.clear();
        if (lo.contains("items") && lo["items"].is_array())
            for (const json& e : lo["items"]) {
                if (!e.is_object()) continue;
                std::string id = e.value("id", std::string());
                int amount = std::clamp(e.value("amount", 1), 1, 999);
                if (!id.empty()) m.loadout.push_back({id, amount});
            }
    }
    if (j.contains("features") && j["features"].is_object()) {
        for (Feature& f : m.features) {
            auto it = j["features"].find(f.id);
            if (it == j["features"].end() || !it->is_object()) continue;
            f.key = KeyFromName(it->value("key", std::string()));
            if (f.kind == Kind::Toggle && !f.counts) f.on = it->value("on", f.on);
            auto in = it->find("inputs");
            if (f.kind == Kind::Input && in != it->end() && in->is_array())
                for (size_t i = 0; i < f.inputs.size() && i < in->size(); ++i)
                    if ((*in)[i].is_string()) f.inputs[i] = (*in)[i].get<std::string>();
        }
        if (m.keepMods && !m.modsRestored) RestoreModsFrom(m, j["features"]);
    }
    if (!m.modsRestored) RestoreHeld(m, j);
}

enum class SettingsFile { Missing, Loaded, Damaged };

static SettingsFile ReadSettingsFile(Model& m, std::string& text) {
    std::ifstream in(PathOf(m.settingsPath), std::ios::binary);
    if (!in) return SettingsFile::Missing;
    text.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
    json j = json::parse(text, nullptr, false);
    if (j.is_discarded() || !j.is_object()) return SettingsFile::Damaged;
    try {
        Model probe = m;
        ApplySettings(probe, j);
    } catch (const json::exception&) {
        return SettingsFile::Damaged;
    }
    ApplySettings(m, j);
    return SettingsFile::Loaded;
}

static SettingsFile ReadSettings(Model& m, std::string& text) {
    SettingsFile r = ReadSettingsFile(m, text);
    m.modsRestored = true;
    return r;
}

bool RestoreMods(Model& m) {
    std::ifstream in(PathOf(m.settingsPath), std::ios::binary);
    if (!in) return false;
    json j = json::parse(in, nullptr, false);
    if (!j.is_object() || !j.contains("features") || !j["features"].is_object()) return false;
    try {
        RestoreModsFrom(m, j["features"]);
    } catch (const json::exception&) {
        return false;
    }
    return true;
}

bool LoadSettings(Model& m) {
    std::string text;
    return ReadSettings(m, text) == SettingsFile::Loaded;
}

std::string LoadSettingsChecked(Model& m) {
    std::string text;
    if (ReadSettings(m, text) != SettingsFile::Damaged) return {};
    std::string broken = m.settingsPath;
    if (broken.size() >= 5 && broken.compare(broken.size() - 5, 5, ".json") == 0) broken.resize(broken.size() - 5);
    broken += ".broken.json";
    bool kept = false;
    {
        std::ofstream out(PathOf(broken), std::ios::binary | std::ios::trunc);
        if (out) {
            out << text;
            kept = out.good();
        }
    }
    if (kept) SaveSettings(m);
    auto name = [](const std::string& path) { return path.substr(path.find_last_of("\\/") + 1); };
    std::string note = "Your " + name(m.settingsPath) + " was damaged, so Fathom is using the default settings.";
    if (kept) note += " The old file was saved as " + name(broken) + ".";
    return note;
}

void ResetSettings(Model& m) {
    m.unselected = false;
    DisableAll(m);
    for (Feature& f : m.features) {
        f.key = 0;
        if (!f.counts) f.on = true;
    }
    m.menuScale = 1.0f;
    m.menuOpacity = 0.78f;
    m.blur = false;
    m.legit = false;
    m.keyOpen = ImGuiKey_RightShift;
    m.keyUnload = ImGuiKey_End;
}

}
