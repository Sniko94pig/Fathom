#include "core/fnaf1_features.h"
#include "imgui.h"
#include "ui/icons.h"

namespace fnaf1 {

using core::Feature;
using core::Kind;
using core::Model;
using core::Tab;

namespace {

const Tab Office = Tab::Survival;
const Tab Animatronics = Tab::World;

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

Feature& Toggle(Model& m, Tab tab, const char* group, const char* id, const char* label, const char* hint) {
    return Add(m, tab, group, id, label, hint);
}

Feature& Action(Model& m, Tab tab, const char* group, const char* id, const char* label, const char* hint, const char* button,
                bool confirm = false) {
    Feature& f = Add(m, tab, group, id, label, hint);
    f.kind = Kind::Action;
    f.actionLabel = button;
    f.confirm = confirm;
    return f;
}

Feature& Number(Model& m, Tab tab, const char* group, const char* id, const char* label, const char* hint, const char* placeholder,
                const char* button) {
    Feature& f = Add(m, tab, group, id, label, hint);
    f.kind = Kind::Input;
    f.inputs = {""};
    f.inputHints = {placeholder};
    f.actionLabel = button;
    f.digits = true;
    return f;
}

}

void BuildFeatures(Model& m) {
    m.features.clear();
    m.features.reserve(16);
    m.tabs = {Office, Animatronics, Tab::Settings};
    m.plainTabs = {};
    m.tabLabels = {{Office, "Office", ICON_ZAP}, {Animatronics, "Animatronics", ICON_SKULL}};

    Toggle(m, Office, "Power", "unlimited_power", "Unlimited power",
           "Your power never goes down. Turn it off and it drains normally again from where it is");
    Number(m, Office, "Power", "add_power", "Add power", "Type how many percent to add, then press Add. It never goes above 100%",
           "Percent", "Add");
    Toggle(m, Office, "Doors and lights", "force_doors", "Force doors and lights",
           "Both doors stay shut and both hall lights stay on, using no power. Nothing can break them or switch them off, even with "
           "an animatronic at the door. Turn it off and everything goes back to how it was");
    Toggle(m, Office, "Safety", "god_mode", "God mode",
           "No animatronic can kill you, and running out of power can't end the night");
    Action(m, Office, "Night", "skip_night", "Skip night",
           "Ends the night as if 6 AM was reached, and the game moves on to the next night like normal. Your saves are backed up first",
           "Apply", true);

    Toggle(m, Animatronics, "ESP", "esp", "ESP",
           "Shows where Freddy, Bonnie, Chica, Foxy and Golden Freddy are, with the room or camera name, also with the tablet down. "
           "Warns you when one is at a door or in the office");
    Action(m, Animatronics, "Jumpscares", "scare_freddy", "Freddy", "Plays Freddy's jumpscare. The night keeps going", "Play");
    Action(m, Animatronics, "Jumpscares", "scare_bonnie", "Bonnie", "Plays Bonnie's jumpscare. The night keeps going", "Play");
    Action(m, Animatronics, "Jumpscares", "scare_chica", "Chica", "Plays Chica's jumpscare. The night keeps going", "Play");
    Action(m, Animatronics, "Jumpscares", "scare_foxy", "Foxy", "Plays Foxy's jumpscare. The night keeps going", "Play");
    Action(m, Animatronics, "Jumpscares", "scare_golden", "Golden Freddy",
           "Shows Golden Freddy's face with his scream. The night keeps going and the game doesn't close", "Play");

    m.gameName = "Five Nights at Freddy's";
    m.keyOpen = ImGuiKey_RightShift;
    m.keyUnload = ImGuiKey_End;
}

}
