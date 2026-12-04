#include "core/thrillofthefight_features.h"
#include "imgui.h"
#include "ui/icons.h"

namespace thrillofthefight {

using core::Feature;
using core::Kind;
using core::Model;
using core::Tab;

namespace {

const Tab Fight = Tab::Survival;
const Tab Time = Tab::World;

Feature& Add(Model& m, Tab tab, const char* group, const char* id, const char* label, const char* hint) {
    Feature f;
    f.tab = tab;
    f.group = group;
    f.id = id;
    f.label = label;
    f.hint = hint;
    f.building = true;
    m.features.push_back(std::move(f));
    return m.features.back();
}

void Toggle(Model& m, Tab tab, const char* group, const char* id, const char* label, const char* hint) {
    Add(m, tab, group, id, label, hint);
}

void Slider(Model& m, Tab tab, const char* group, const char* id, const char* label, const char* hint, float mn, float mx,
            float def, float step, const char* fmt) {
    Feature& f = Add(m, tab, group, id, label, hint);
    f.kind = Kind::Slider;
    f.min = mn;
    f.max = mx;
    f.def = def;
    f.value = def;
    f.step = step;
    f.fmt = fmt;
}

}

void BuildFeatures(Model& m) {
    m.features.clear();
    m.features.reserve(9);
    m.tabs = {Fight, Time, Tab::Settings};
    m.tabLabels = {{Fight, "Fight", ICON_ZAP},
                   {Time, "Time", ICON_GAUGE}};

    Toggle(m, Fight, "You", "god_mode", "God mode", "Punches can't knock you down");
    Slider(m, Fight, "You", "punch_power", "Punch power", "How hard your punches land", 1.0f, 5.0f, 1.0f, 0.1f, "%.1fx");
    Toggle(m, Fight, "Opponent", "one_hit_ko", "One-hit knockout", "Every clean punch knocks the opponent down");
    Toggle(m, Fight, "Opponent", "freeze_opponent", "Freeze opponent", "The opponent stops moving and can't hit you");
    Slider(m, Time, "Time", "game_speed", "Game speed", "Slows the fight down so you can see every punch coming", 0.25f, 1.0f, 1.0f, 0.05f, "%.2fx");

    m.gameName = "The Thrill of the Fight";
    m.keyOpen = ImGuiKey_RightShift;
    m.keyUnload = ImGuiKey_End;
}

}
