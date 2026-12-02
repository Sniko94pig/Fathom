#include "core/theforest_features.h"
#include "imgui.h"
#include "ui/icons.h"

namespace theforest {

using core::Feature;
using core::Kind;
using core::Model;
using core::Tab;

namespace {

const Tab Player = Tab::Survival;
const Tab World = Tab::World;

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
    m.features.reserve(12);
    m.tabs = {Player, World, Tab::Settings};
    m.tabLabels = {{Player, "Player", ICON_HEART_PULSE},
                   {World, "World", ICON_TENT}};

    Toggle(m, Player, "Survival", "god_mode", "God mode", "Cannibals, mutants and falls can't kill you");
    Toggle(m, Player, "Survival", "unlimited_stamina", "Unlimited stamina", "Run, swim and swing as long as you want");
    Toggle(m, Player, "Survival", "no_hunger", "No hunger and thirst", "You never get hungry or thirsty");
    Slider(m, Player, "Moving", "move_speed", "Move speed", "How fast you walk and run", 1.0f, 3.0f, 1.0f, 0.1f, "%.1fx");
    Toggle(m, Player, "Moving", "fly", "Fly and noclip", "Fly around and go through walls");
    Toggle(m, World, "Building", "unlimited_items", "Unlimited items", "Logs, sticks, rocks and other items never run out");
    Toggle(m, World, "Building", "instant_build", "Instant build", "Everything you place is built right away");
    Toggle(m, World, "Enemies", "enemies_ignore", "Enemies ignore you", "Cannibals and mutants don't attack you");

    m.gameName = "The Forest";
    m.keyOpen = ImGuiKey_RightShift;
    m.keyUnload = ImGuiKey_End;
}

}
