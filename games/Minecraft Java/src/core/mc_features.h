#pragma once
#include "core/model.h"
#include <nlohmann/json.hpp>
#include <functional>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace mc {

struct Need {
    std::string item, name;
    long long have = 0, need = 0;
};

struct Hud {
    bool on = false;
    std::string name, hint;
    long long done = 0, total = 0;
    int layer = 0, wrong = 0, turned = 0, extra = 0, kinds = 0;
    std::vector<Need> needs;
};

struct Own {
    bool present = false;
    bool ready = false;
    std::string why;
    int where = 0;
    std::string gm;
    std::unordered_map<std::string, bool> on;
    std::unordered_map<std::string, double> values;
    std::unordered_map<std::string, std::string> texts;
    std::unordered_map<std::string, std::string> block;
    std::unordered_set<std::string> mods;
    bool hasMods = false;
    long long noteSeq = 0;
    std::vector<std::string> notes;
    long long items = 0, pics = 0, builds = 0;
    std::string picDir, progress;
    Hud hud;
};

struct Live {
    bool world = false;
    bool baritone = false;
    bool pathing = false;
    bool hasPos = false;
    bool menu = false;
    bool unselected = false;
    int held = 0;
    long long ack = 0;
    long long eta = -1;
    int pos[3] = {0, 0, 0};
    std::string session, mc, task, goal;
    std::unordered_map<std::string, bool> flags;
    std::unordered_map<std::string, double> numbers;
    Own own;
};

enum Where { NoWorld = 0, OwnWorld = 1, Lan = 2, Server = 3, Realm = 4 };

void BuildFeatures(core::Model& m);
bool IsOwn(const std::string& id);
bool IsModule(const std::string& id);
bool IsModSetting(const std::string& id);
bool OwnWorldOnly(const std::string& id);
bool OwnSynced(const core::Feature& f);
const char* BaritoneSetting(const core::Feature& f);
std::string BaritoneCommand(const core::Feature& f, std::string& error);

bool ParseLive(const std::string& text, Live& out);
nlohmann::json Command(core::Feature& f);
nlohmann::json SliderCommand(const core::Feature& f);
void ApplyLive(core::Model& m, bool linked, const Live& st, const std::function<bool(const std::string&)>& hold, const std::string& gotoHint);
std::string TaskText(bool linked, const Live& st);
nlohmann::json SyncCommand(const core::Model& m, const std::vector<std::string>& restored);

}
