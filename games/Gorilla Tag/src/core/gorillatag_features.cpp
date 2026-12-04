#include "core/gorillatag_features.h"
#include "imgui.h"
#include "ui/icons.h"

namespace gorillatag {

using core::Feature;
using core::Kind;
using core::Model;
using core::Tab;

namespace {

const Tab Movement = Tab::Survival;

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
    m.features.reserve(8);
    m.tabs = {Movement, Tab::Settings};
    m.tabLabels = {{Movement, "Movement", ICON_ZAP}};

    Toggle(m, Movement, "Private rooms only", "fly", "Fly", "Fly around the map. Only works in a private room");
    Slider(m, Movement, "Private rooms only", "jump_power", "Jump power", "How far your arms push you. Only works in a private room", 1.0f, 3.0f, 1.0f, 0.1f, "%.1fx");
    Toggle(m, Movement, "Private rooms only", "long_arms", "Long arms", "Your arms reach further. Only works in a private room");
    Toggle(m, Movement, "Private rooms only", "noclip", "Noclip", "Go through walls and trees. Only works in a private room");

    m.gameName = "Gorilla Tag";
    m.keyOpen = ImGuiKey_RightShift;
    m.keyUnload = ImGuiKey_End;
}

}
