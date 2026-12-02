#include "core/schedule1_features.h"
#include "imgui.h"
#include "ui/icons.h"

namespace schedule1 {

using core::Feature;
using core::Kind;
using core::Model;
using core::Tab;

namespace {

const Tab Player = Tab::Survival;
const Tab Business = Tab::Crafting;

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
    m.features.reserve(11);
    m.tabs = {Player, Business, Tab::Settings};
    m.tabLabels = {{Player, "Player", ICON_HEART_PULSE},
                   {Business, "Business", ICON_WAREHOUSE}};

    Toggle(m, Player, "Player", "god_mode", "God mode", "You can't be hurt or knocked out");
    Slider(m, Player, "Player", "move_speed", "Move speed", "How fast you walk and run", 1.0f, 3.0f, 1.0f, 0.1f, "%.1fx");
    Toggle(m, Player, "Police", "police_ignore", "Police ignore you", "The police never chase or arrest you");
    Number(m, Business, "Money", "add_cash", "Add cash", "Adds that much cash to your pocket", "Cash", "Add");
    Toggle(m, Business, "Money", "unlimited_cash", "Unlimited cash", "Your cash never goes down");
    Toggle(m, Business, "Production", "instant_grow", "Instant growing", "Plants are ready to harvest right away");
    Toggle(m, Business, "Production", "instant_mix", "Instant mixing and cooking", "Mixing, cooking and packaging finish right away");

    m.gameName = "Schedule I";
    m.keyOpen = ImGuiKey_RightShift;
    m.keyUnload = ImGuiKey_End;
}

}
