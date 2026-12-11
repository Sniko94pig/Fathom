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
    m.features.reserve(16);
    m.tabs = {Cookies, Extras, Tab::Settings};
    m.tabLabels = {{Cookies, "Cookies", ICON_COOKIE},
                   {Extras, "Extras", ICON_SPARKLES}};

    Number(m, Cookies, "Cookies", "add_cookies", "Add cookies", "Adds that many cookies to your bank", "Cookies", "Apply");
    Toggle(m, Cookies, "Cookies", "unlimited_cookies", "Unlimited cookies", "Your cookies never go down when you buy something");
    Toggle(m, Cookies, "Clicking", "auto_click", "Auto click", "Clicks the big cookie for you");
    Slider(m, Cookies, "Clicking", "auto_click_rate", "Clicks per second", "How many times Auto click clicks each second. The game counts at most 50", 1.0f, 100.0f, 10.0f, 1.0f, "%.0f");
    Slider(m, Cookies, "Clicking", "click_power", "Click power", "Each click on the big cookie counts this many times", 1.0f, 100.0f, 1.0f, 1.0f, "%.0fx");
    Toggle(m, Extras, "Extras", "golden_cookies", "Golden cookies all the time", "A new golden cookie shows up as soon as one is gone");
    Action(m, Extras, "Extras", "spawn_golden_cookie", "Spawn golden cookie", "Makes one golden cookie show up right now", "Apply");
    Toggle(m, Extras, "Extras", "free_shopping", "Free shopping", "Buildings and upgrades cost nothing");
    Feature& building = Add(m, Extras, "Buildings", "add_building", "Add buildings", "Pick a building from the list and add as many as you want, for free");
    building.kind = Kind::Action;
    building.page = "add_items";
    building.actionLabel = "Open";
    Number(m, Extras, "Buildings", "buy_all", "Buy all", "Buys every building you have unlocked this many times, with your own cookies", "Times", "Buy");
    Slider(m, Extras, "Speed", "game_speed", "Game speed", "Speeds up the whole game: cookies per second, golden cookies and timers", 1.0f, 10.0f, 1.0f, 0.5f, "%.1fx");

    if (Feature* f = m.find("auto_click_rate")) f->counts = false;

    m.categories.clear();
    m.itemNote = false;
    m.itemIds = false;
    m.duplicateButton = false;
    m.gameName = "Cookie Clicker";
    m.keyOpen = ImGuiKey_RightShift;
    m.keyUnload = ImGuiKey_End;
}

}
