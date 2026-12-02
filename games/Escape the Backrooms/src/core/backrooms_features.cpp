#include "core/backrooms_features.h"
#include "imgui.h"
#include "ui/icons.h"

namespace backrooms {

using core::Feature;
using core::Kind;
using core::Model;
using core::Tab;

namespace {

const Tab Player = Tab::Survival;
const Tab Level = Tab::World;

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

void Action(Model& m, Tab tab, const char* group, const char* id, const char* label, const char* hint, const char* button) {
    Feature& f = Add(m, tab, group, id, label, hint);
    f.kind = Kind::Action;
    f.actionLabel = button;
}

}

void BuildFeatures(Model& m) {
    m.features.clear();
    m.features.reserve(12);
    m.tabs = {Player, Level, Tab::Settings};
    m.tabLabels = {{Player, "Player", ICON_HEART_PULSE},
                   {Level, "Level", ICON_EYE}};

    Toggle(m, Player, "Player", "god_mode", "God mode", "Entities and falls can't kill you");
    Toggle(m, Player, "Player", "unlimited_stamina", "Unlimited stamina", "Run as long as you want");
    Slider(m, Player, "Player", "move_speed", "Move speed", "How fast you walk and run", 1.0f, 3.0f, 1.0f, 0.1f, "%.1fx");
    Toggle(m, Player, "Player", "fly", "Fly and noclip", "Fly around and go through walls");
    Toggle(m, Level, "Seeing", "full_bright", "Full bright", "Lights up dark levels so you can see everything");
    Toggle(m, Level, "Seeing", "entity_esp", "Entity ESP", "Shows every entity through walls, with how far away it is");
    Toggle(m, Level, "Entities", "freeze_entities", "Freeze entities", "Entities stop where they are");
    Action(m, Level, "Exit", "teleport_exit", "Teleport to exit", "Takes you to the exit of the level you are in", "Go");

    m.gameName = "Escape the Backrooms";
    m.keyOpen = ImGuiKey_RightShift;
    m.keyUnload = ImGuiKey_End;
}

}
