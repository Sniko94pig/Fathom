#include "core/cookieclicker_features.h"
#include "imgui.h"
#include "ui/icons.h"

namespace cookieclicker {

using core::Feature;
using core::Kind;
using core::Model;
using core::Tab;

namespace {

const Tab Cookies = Tab::Survival;
const Tab Extras = Tab::Crafting;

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
    m.tabs = {Cookies, Extras, Tab::Settings};
    m.tabLabels = {{Cookies, "Cookies", ICON_CIRCLE},
                   {Extras, "Extras", ICON_SPARKLES}};

    Number(m, Cookies, "Cookies", "add_cookies", "Add cookies", "Adds that many cookies to your bank", "Cookies", "Add");
    Toggle(m, Cookies, "Cookies", "unlimited_cookies", "Unlimited cookies", "Your cookies never go down when you buy something");
    Toggle(m, Cookies, "Clicking", "auto_click", "Auto click", "Clicks the big cookie for you, very fast");
    Slider(m, Cookies, "Clicking", "click_power", "Click power", "Each click on the big cookie counts this many times", 1.0f, 100.0f, 1.0f, 1.0f, "%.0fx");
    Toggle(m, Extras, "Extras", "golden_cookies", "Golden cookies all the time", "A new golden cookie shows up as soon as one is gone");
    Toggle(m, Extras, "Extras", "free_shopping", "Free shopping", "Buildings and upgrades cost nothing");
    Slider(m, Extras, "Speed", "game_speed", "Game speed", "Speeds up the whole game: cookies per second, golden cookies and timers", 1.0f, 10.0f, 1.0f, 0.5f, "%.1fx");

    m.gameName = "Cookie Clicker";
    m.keyOpen = ImGuiKey_RightShift;
    m.keyUnload = ImGuiKey_End;
}

}
