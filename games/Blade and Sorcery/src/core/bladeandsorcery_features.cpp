#include "core/bladeandsorcery_features.h"
#include "imgui.h"
#include "ui/icons.h"

namespace bladeandsorcery {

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
    m.features.reserve(11);
    m.tabs = {Player, World, Tab::Settings};
    m.tabLabels = {{Player, "Player", ICON_HEART_PULSE},
                   {World, "World", ICON_SKULL}};

    Toggle(m, Player, "Player", "god_mode", "God mode", "Enemies, falls and fire can't kill you");
    Toggle(m, Player, "Magic", "unlimited_mana", "Unlimited mana", "Spells never run out of mana");
    Toggle(m, Player, "Magic", "unlimited_focus", "Unlimited focus", "Slow motion never runs out");
    Slider(m, Player, "Moving", "jump_power", "Jump power", "How high you jump", 1.0f, 3.0f, 1.0f, 0.1f, "%.1fx");
    Toggle(m, World, "Enemies", "enemies_passive", "Enemies don't attack", "Enemies stand around and never fight you");
    Action(m, World, "Enemies", "kill_all", "Kill all enemies", "Kills every enemy near you", "Apply");
    Slider(m, World, "Time", "game_speed", "Game speed", "Slows the whole world down or speeds it up", 0.1f, 2.0f, 1.0f, 0.05f, "%.2fx");

    m.gameName = "Blade and Sorcery";
    m.keyOpen = ImGuiKey_RightShift;
    m.keyUnload = ImGuiKey_End;
}

}
