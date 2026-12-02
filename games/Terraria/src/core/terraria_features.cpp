#include "core/terraria_features.h"
#include "imgui.h"
#include "ui/icons.h"

namespace terraria {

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

void Action(Model& m, Tab tab, const char* group, const char* id, const char* label, const char* hint, const char* button) {
    Feature& f = Add(m, tab, group, id, label, hint);
    f.kind = Kind::Action;
    f.actionLabel = button;
}

}

void BuildFeatures(Model& m) {
    m.features.clear();
    m.features.reserve(13);
    m.tabs = {Player, World, Tab::Settings};
    m.tabLabels = {{Player, "Player", ICON_HEART_PULSE},
                   {World, "World", ICON_GLOBE}};

    Toggle(m, Player, "Player", "god_mode", "God mode", "Nothing can hurt you");
    Toggle(m, Player, "Player", "unlimited_mana", "Unlimited mana", "Magic weapons never run out of mana");
    Toggle(m, Player, "Player", "infinite_flight", "Infinite flight", "Wings and rocket boots never run out");
    Slider(m, Player, "Player", "move_speed", "Move speed", "How fast you walk and run", 1.0f, 3.0f, 1.0f, 0.1f, "%.1fx");
    Toggle(m, Player, "Player", "noclip", "Noclip", "Fly through blocks");
    Toggle(m, Player, "Items", "unlimited_ammo", "Unlimited ammo", "Arrows, bullets and thrown weapons never run out");
    Toggle(m, World, "World", "full_bright", "Full bright", "Lights up caves and the underground");
    Action(m, World, "World", "reveal_map", "Reveal map", "Uncovers the whole world map", "Apply");
    Action(m, World, "Time", "make_day", "Make it day", "Turns the time to morning", "Apply");

    m.gameName = "Terraria";
    m.keyOpen = ImGuiKey_RightShift;
    m.keyUnload = ImGuiKey_End;
}

}
