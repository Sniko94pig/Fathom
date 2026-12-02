#include "core/waterpark_features.h"
#include "imgui.h"
#include "ui/icons.h"

namespace waterpark {

using core::Feature;
using core::Kind;
using core::Model;
using core::Tab;

namespace {

const Tab Park = Tab::Survival;
const Tab Player = Tab::Crafting;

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

void Number(Model& m, Tab tab, const char* group, const char* id, const char* label, const char* hint, const char* box,
            const char* button) {
    Feature& f = Add(m, tab, group, id, label, hint);
    f.kind = Kind::Input;
    f.inputs = {""};
    f.inputHints = {box};
    f.digits = true;
    f.actionLabel = button;
}

}

void BuildFeatures(Model& m) {
    m.features.clear();
    m.features.reserve(12);
    m.tabs = {Park, Player, Tab::Settings};
    m.tabLabels = {{Park, "Park", ICON_WAVES},
                   {Player, "Player", ICON_HEART_PULSE}};

    Number(m, Park, "Money", "add_money", "Add money", "Adds that much money to your park", "Money", "Add");
    Toggle(m, Park, "Money", "unlimited_money", "Unlimited money", "Your money never goes down");
    Toggle(m, Park, "Money", "free_building", "Free building", "Slides, pools and decorations cost nothing");
    Toggle(m, Park, "Guests", "happy_guests", "Happy guests", "Every guest is always happy and never leaves angry");
    Toggle(m, Park, "Guests", "five_stars", "Five-star park", "Your park rating stays at five stars");
    Toggle(m, Player, "Player", "fly", "Fly", "Fly around your park");
    Slider(m, Player, "Player", "move_speed", "Move speed", "How fast you walk and run", 1.0f, 3.0f, 1.0f, 0.1f, "%.1fx");
    Slider(m, Player, "Time", "game_speed", "Game speed", "Speeds up the whole park: guests, money and time of day", 1.0f, 5.0f, 1.0f, 0.5f, "%.1fx");

    m.gameName = "Waterpark Simulator";
    m.keyOpen = ImGuiKey_RightShift;
    m.keyUnload = ImGuiKey_End;
}

}
