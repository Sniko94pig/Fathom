#include "core/doom_features.h"
#include "imgui.h"
#include "ui/icons.h"

namespace doom {

using core::Feature;
using core::Kind;
using core::Model;
using core::Tab;

namespace {

const Tab Player = Tab::Survival;
const Tab Weapons = Tab::Crafting;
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
    m.features.reserve(13);
    m.tabs = {Player, Weapons, Level, Tab::Settings};
    m.tabLabels = {{Player, "Player", ICON_HEART_PULSE},
                   {Weapons, "Weapons", ICON_CROSSHAIR},
                   {Level, "Level", ICON_MAP}};

    Toggle(m, Player, "Player", "god_mode", "God mode", "Monsters, lava and falling can't hurt you");
    Toggle(m, Player, "Player", "noclip", "Noclip", "Walk through walls and doors");
    Slider(m, Player, "Player", "move_speed", "Move speed", "How fast you walk and run", 1.0f, 3.0f, 1.0f, 0.1f, "%.1fx");
    Toggle(m, Weapons, "Weapons", "unlimited_ammo", "Unlimited ammo", "Your ammo never goes down");
    Toggle(m, Weapons, "Weapons", "rapid_fire", "Rapid fire", "Every weapon shoots as fast as it can");
    Action(m, Weapons, "Weapons", "give_all", "All weapons and keys", "Gives you every weapon, full ammo and all keys", "Give");
    Toggle(m, Level, "Monsters", "freeze_monsters", "Freeze monsters", "Monsters stop where they are");
    Action(m, Level, "Monsters", "kill_all", "Kill all monsters", "Kills every monster on this level", "Apply");
    Action(m, Level, "Level", "skip_level", "Skip level", "Ends this level right away and goes to the next one", "Apply");

    m.gameName = "DOOM + DOOM II";
    m.keyOpen = ImGuiKey_RightShift;
    m.keyUnload = ImGuiKey_End;
}

}
