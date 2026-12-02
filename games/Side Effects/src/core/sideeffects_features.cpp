#include "core/sideeffects_features.h"
#include "imgui.h"
#include "ui/icons.h"

namespace sideeffects {

using core::Feature;
using core::Kind;
using core::Model;
using core::Tab;

namespace {

const Tab Pills = Tab::Survival;
const Tab Items = Tab::Crafting;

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

void Action(Model& m, Tab tab, const char* group, const char* id, const char* label, const char* hint, const char* button) {
    Feature& f = Add(m, tab, group, id, label, hint);
    f.kind = Kind::Action;
    f.actionLabel = button;
}

}

void BuildFeatures(Model& m) {
    m.features.clear();
    m.features.reserve(8);
    m.tabs = {Pills, Items, Tab::Settings};
    m.tabLabels = {{Pills, "Pills", ICON_DNA},
                   {Items, "Items", ICON_PACKAGE}};

    Toggle(m, Pills, "Pills", "see_poison", "See the poison", "Shows which pills are poisoned");
    Toggle(m, Pills, "Pills", "god_mode", "God mode", "Poison can't kill you");
    Toggle(m, Items, "Items", "unlimited_items", "Unlimited items", "Using an item doesn't use it up");
    Action(m, Items, "Items", "give_items", "Get every item", "Gives you one of every item", "Give");

    m.gameName = "Side Effects";
    m.keyOpen = ImGuiKey_RightShift;
    m.keyUnload = ImGuiKey_End;
}

}
