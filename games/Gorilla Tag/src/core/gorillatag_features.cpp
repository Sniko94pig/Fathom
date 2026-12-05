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
const Tab Tagging = Tab::Crafting;
const Tab Esp = Tab::World;
const Tab Visual = Tab::Biomods;
const Tab Players = Tab::BaseHub;

const char* const Warning = "Warning: can get you banned in public lobbies";

Feature& Add(Model& m, Tab tab, const char* id, const char* label, const char* hint) {
    Feature f;
    f.tab = tab;
    f.group = Warning;
    f.id = id;
    f.label = label;
    f.hint = hint;
    f.building = true;
    m.features.push_back(std::move(f));
    return m.features.back();
}

void Toggle(Model& m, Tab tab, const char* id, const char* label, const char* hint) {
    Add(m, tab, id, label, hint);
}

void Slider(Model& m, Tab tab, const char* id, const char* label, const char* hint, float mn, float mx, float def, float step,
            const char* fmt) {
    Feature& f = Add(m, tab, id, label, hint);
    f.kind = Kind::Slider;
    f.min = mn;
    f.max = mx;
    f.def = def;
    f.value = def;
    f.step = step;
    f.fmt = fmt;
}

void Action(Model& m, Tab tab, const char* id, const char* label, const char* hint, const char* button) {
    Feature& f = Add(m, tab, id, label, hint);
    f.kind = Kind::Action;
    f.actionLabel = button;
}

}

void BuildFeatures(Model& m) {
    m.features.clear();
    m.features.reserve(26);
    m.tabs = {Movement, Tagging, Esp, Visual, Players, Tab::Settings};
    m.plainTabs = {Visual, Players};
    m.tabLabels = {{Movement, "Movement", ICON_ZAP},
                   {Tagging, "Tag", ICON_CROSSHAIR},
                   {Esp, "ESP", ICON_EYE},
                   {Visual, "Visual", ICON_SPARKLES},
                   {Players, "Players", ICON_USERS}};

    Toggle(m, Movement, "fly", "Fly", "Fly around the map in any room");
    Toggle(m, Movement, "jetpack", "Jetpack", "Hold the trigger to blast up like a jetpack");
    Toggle(m, Movement, "platforms", "Platforms", "Hold grip to stand on a platform in the air");
    Toggle(m, Movement, "wall_climb", "Wall climb", "Holds onto walls like a pro, looks legit");
    Toggle(m, Movement, "auto_branch", "Auto branch", "Goes branch to branch through the trees");
    Toggle(m, Movement, "no_slip", "No slip", "Ice and slippery walls stop being slippery");
    Toggle(m, Movement, "long_arms", "Long arms", "Your arms reach further in any room");
    Slider(m, Movement, "player_speed", "Player speed", "How fast you can move", 1.0f, 3.0f, 1.0f, 0.1f, "%.1fx");
    Toggle(m, Movement, "legit_speed", "Legit speed boost", "A small boost, like the speed taggers get");
    Slider(m, Movement, "jump_power", "Jump power", "How far your arms push you in any room", 1.0f, 3.0f, 1.0f, 0.1f, "%.1fx");

    Toggle(m, Tagging, "tag_aura", "Tag aura", "Tags players near you by itself");
    Slider(m, Tagging, "reach", "Reach", "Tag players from further away", 1.0f, 3.0f, 1.0f, 0.1f, "%.1fx");
    Toggle(m, Tagging, "flick_tag", "Flick tag", "Flick your hand at a player to tag them");

    Toggle(m, Esp, "esp", "ESP", "See every player through walls");
    Toggle(m, Esp, "player_info", "Player info", "Name, user ID, muted and more over each gorilla");
    Toggle(m, Esp, "gamemode", "Gamemode", "Shows the gamemode, tagged red, others green");
    Toggle(m, Esp, "sor", "SOR", "Safe or not, and meters to the nearest tagger");
    Toggle(m, Esp, "xray", "X-ray vision", "Makes walls see-through");

    Toggle(m, Visual, "rainbow_sky", "Rainbow sky", "The sky cycles through rainbow colors");
    Toggle(m, Visual, "translucent", "Translucent", "Your gorilla turns see-through, only for you");
    Toggle(m, Visual, "no_render", "Disable 3D rendering", "Stops drawing the world to save power");

    Action(m, Players, "player_list", "Player list", "Every player's name, user ID and if tagged", "Open");
    Toggle(m, Players, "invisibility", "Invisibility", "Other players can't see you");
    Action(m, Players, "sound_board", "Sound board", "Import an audio file and play it in voice chat", "Play");
    Action(m, Players, "leave_server", "Leave server", "Leaves the room, also from the Fathom app", "Leave");

    m.gameName = "Gorilla Tag";
    m.keyOpen = ImGuiKey_RightShift;
    m.keyUnload = ImGuiKey_End;
}

}
