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
const Tab Visuals = Tab::World;
const Tab Players = Tab::BaseHub;

const char* const Warning = "Warning: can get you banned in public lobbies";

Feature& Add(Model& m, Tab tab, const char* id, const char* label, const char* hint) {
    Feature f;
    f.tab = tab;
    f.group = Warning;
    f.id = id;
    f.label = label;
    f.hint = hint;
    m.features.push_back(std::move(f));
    return m.features.back();
}

Feature& Toggle(Model& m, Tab tab, const char* id, const char* label, const char* hint) { return Add(m, tab, id, label, hint); }

Feature& Slider(Model& m, Tab tab, const char* id, const char* label, const char* hint, float mn, float mx, float def, float step,
                const char* fmt) {
    Feature& f = Add(m, tab, id, label, hint);
    f.kind = Kind::Slider;
    f.min = mn;
    f.max = mx;
    f.def = def;
    f.value = def;
    f.step = step;
    f.fmt = fmt;
    return f;
}

Feature& Action(Model& m, Tab tab, const char* id, const char* label, const char* hint, const char* button) {
    Feature& f = Add(m, tab, id, label, hint);
    f.kind = Kind::Action;
    f.actionLabel = button;
    return f;
}

Feature& Input(Model& m, Tab tab, const char* id, const char* label, const char* hint, const char* placeholder, const char* button) {
    Feature& f = Add(m, tab, id, label, hint);
    f.kind = Kind::Input;
    f.inputs = {""};
    f.inputHints = {placeholder};
    f.actionLabel = button;
    return f;
}

Feature& Personal(Feature& f) {
    f.counts = false;
    return f;
}

Feature& Option(Model& m, const char* id, const char* label, const char* hint) {
    Feature& f = Add(m, Tab::Settings, id, label, hint);
    f.group = "VR menu";
    f.counts = false;
    f.on = true;
    return f;
}

Feature& OptionSlider(Model& m, const char* id, const char* label, const char* hint, float mn, float mx, float def, float step, const char* fmt) {
    Feature& f = Slider(m, Tab::Settings, id, label, hint, mn, mx, def, step, fmt);
    f.group = "VR menu";
    f.counts = false;
    return f;
}

}

const std::vector<std::pair<std::string, std::string>>& MenuSections() {
    static const std::vector<std::pair<std::string, std::string>> v = {
        {"fly", "Fly"},
        {"jetpack", "Fly"},
        {"fly_steps", "Fly"},
        {"platforms", "Platforms"},
        {"wall_climb", "Climbing"},
        {"tree_climb", "Climbing"},
        {"no_slip", "Climbing"},
        {"hz_changer", "Headset"},
        {"player_speed", "Speed"},
        {"legit_speed", "Speed"},
        {"jump_power", "Speed"},
        {"long_arms", "Speed"},
        {"tag_aura", "Close range"},
        {"reach", "Close range"},
        {"reach_visual", "Close range"},
        {"flick_tag", "Close range"},
        {"tag_gun", "Long range"},
        {"tp_tag_gun", "Long range"},
        {"tag_all", "Long range"},
        {"cosmetics", "Cosmetics"},
        {"esp", "See players"},
        {"tracers", "See players"},
        {"skeleton", "See players"},
        {"xray", "See players"},
        {"gamemode", "See players"},
        {"player_info", "See players"},
        {"sor", "See players"},
        {"rainbow_sky", "Your view"},
        {"translucent", "Your view"},
        {"no_render", "Your view"},
    };
    return v;
}

const std::vector<std::pair<std::string, std::string>>& MenuParents() {
    static const std::vector<std::pair<std::string, std::string>> v = {
        {"noclip", "fly"},
        {"sticky_platforms", "platforms"},
        {"sideways_platforms", "platforms"},
        {"climb_strength", "wall_climb"},
        {"pull_to_wall", "wall_climb"},
        {"ghost_hz", "wall_climb"},
        {"ghost_hz_rate", "wall_climb"},
        {"hz_rate", "hz_changer"},
        {"tag_aura_range", "tag_aura"},
        {"reach_opacity", "reach_visual"},
        {"flick_left", "flick_tag"},
        {"flick_right", "flick_tag"},
        {"flick_trigger", "flick_tag"},
        {"flick_speed", "flick_tag"},
        {"flick_range", "flick_tag"},
        {"flick_aim", "flick_tag"},
    };
    return v;
}

void BuildFeatures(Model& m) {
    m.features.clear();
    m.features.reserve(96);
    m.keepMods = false;
    m.tabs = {Movement, Tagging, Visuals, Players, Tab::Settings};
    m.plainTabs = {Players};
    m.tabLabels = {{Movement, "Movement", ICON_ZAP}, {Tagging, "Tag", ICON_CROSSHAIR}, {Visuals, "Visuals", ICON_EYE}, {Players, "Players", ICON_USERS}};

    Toggle(m, Movement, "fly", "Fly", "Hold B to fly where your right hand points");
    Toggle(m, Movement, "noclip", "Noclip", "Fly goes through walls and floors");
    Toggle(m, Movement, "jetpack", "Jetpack", "Hold a trigger to blast up and forward");
    Toggle(m, Movement, "fly_steps", "Fly step sounds", "Others hear you walk while you fly or use Jetpack");
    Toggle(m, Movement, "platforms", "Platforms", "Hold grip for a red platform under that hand");
    Toggle(m, Movement, "sticky_platforms", "Sticky platforms", "Hold grip, push down on it to climb higher");
    Toggle(m, Movement, "sideways_platforms", "Sideways platforms", "Platforms turn with your palm, so they can be walls");
    Toggle(m, Movement, "wall_climb", "Wall climb", "Hold grip, hands grab walls by themselves");
    Personal(Slider(m, Movement, "climb_strength", "Climb strength", "How hard wall climb pulls you along", 0.5f, 2.0f, 1.0f, 0.1f, "%.1fx"));
    Toggle(m, Movement, "pull_to_wall", "Pull to wall", "Grip near a wall pulls you onto it");
    Toggle(m, Movement, "ghost_hz", "Ghost Hz", "Climb and jump like on low Hz, screen stays smooth");
    Personal(Slider(m, Movement, "ghost_hz_rate", "Ghost Hz feel", "Lower climbs easier, like real low Hz", 24.0f, 72.0f, 30.0f, 1.0f, "%.0f Hz"));
    Toggle(m, Movement, "tree_climb", "Tree climb", "Hold grip, hands grab trees by themselves");
    Toggle(m, Movement, "no_slip", "No slip", "Ice and slippery walls feel like ground");
    Toggle(m, Movement, "hz_changer", "Hz changer", "Runs the game at the Hz you pick, as low as 24");
    Personal(Slider(m, Movement, "hz_rate", "Hz", "Any rate from 24 up to your headset's top rate", 24.0f, 144.0f, 120.0f, 1.0f, "%.0f Hz"));
    Slider(m, Movement, "player_speed", "Player speed", "How fast you can go", 1.0f, 3.0f, 1.0f, 0.1f, "%.1fx");
    Toggle(m, Movement, "legit_speed", "Legit speed boost", "About the speed taggers get");
    Slider(m, Movement, "jump_power", "Jump power", "How far your arms push you", 1.0f, 3.0f, 1.0f, 0.1f, "%.1fx");
    Toggle(m, Movement, "long_arms", "Long arms", "Your arms reach further");

    Toggle(m, Tagging, "tag_aura", "Tag aura", "Tags players close to you by itself");
    Slider(m, Tagging, "tag_aura_range", "Tag aura range", "How close a player has to be, 3 m is the most", 0.5f, 3.0f, 1.2f, 0.1f, "%.1f m");
    Slider(m, Tagging, "reach", "Reach", "How far your hands tag, 25 cm is normal", 25.0f, 75.0f, 25.0f, 5.0f, "%.0f cm");
    Toggle(m, Tagging, "reach_visual", "Reach visualizer", "A ring around each hand shows your reach");
    Slider(m, Tagging, "reach_opacity", "Visualizer opacity", "How strong the reach ring shows", 10.0f, 100.0f, 40.0f, 10.0f, "%.0f%%");
    Toggle(m, Tagging, "flick_tag", "Flick tag", "Flick your hand at a player to tag them");
    Personal(Toggle(m, Tagging, "flick_left", "Flick with left hand", "Swing your left hand to flick tag")).on = true;
    Personal(Toggle(m, Tagging, "flick_right", "Flick with right hand", "Swing your right hand to flick tag")).on = true;
    Toggle(m, Tagging, "flick_trigger", "Hold trigger to flick", "Flicks need that trigger held, Jetpack then needs both");
    Personal(Slider(m, Tagging, "flick_speed", "Flick speed", "How fast you swing your hand, lower is easier", 1.5f, 6.0f, 3.0f, 0.5f, "%.1f m/s"));
    Personal(Slider(m, Tagging, "flick_range", "Flick range", "How far away they can be, 3 m is the most", 0.5f, 3.0f, 2.0f, 0.1f, "%.1f m"));
    Personal(Slider(m, Tagging, "flick_aim", "Flick aim help", "How far off your swing can aim, wider is easier", 10.0f, 45.0f, 25.0f, 5.0f,
                    "%.0f\xC2\xB0"));
    Toggle(m, Tagging, "tag_gun", "Tag gun", "Hold right grip to aim, trigger tags them and brings you back");
    Toggle(m, Tagging, "tp_tag_gun", "Teleport tag gun", "Hold right grip to aim, trigger teleports and tags");
    Toggle(m, Tagging, "tag_all", "Tag all", "Teleports next to each player and tags them");

    Input(m, Visuals, "cosmetics", "Cosmetic giver", "Wear any cosmetic or held item, only you see them", "Cosmetic name", "Wear");
    Toggle(m, Visuals, "cosmetics_show", "Show given cosmetics", "The cosmetics you picked, only you see them");
    Action(m, Visuals, "cosmetics_clear", "Take off cosmetics", "Takes off every cosmetic you were given", "Take off");
    Toggle(m, Visuals, "esp", "ESP", "A box around every player, through walls");
    Toggle(m, Visuals, "tracers", "Tracers", "A line to every gorilla through walls, tagged red");
    Toggle(m, Visuals, "skeleton", "Skeleton ESP", "Each gorilla's body and arms, through walls");
    Toggle(m, Visuals, "xray", "X-ray vision", "See every gorilla through walls and the map");
    Toggle(m, Visuals, "gamemode", "Gamemode", "The gamemode, and red or green chams through walls");
    Toggle(m, Visuals, "player_info", "Player info", "Name, user ID and more over each gorilla");
    Toggle(m, Visuals, "sor", "SOR", "Safe or not, meters to the nearest tagger");
    Toggle(m, Visuals, "rainbow_sky", "Rainbow sky", "Rainbow colors in the sky, only for you");
    Toggle(m, Visuals, "translucent", "Translucent", "Your gorilla is see-through, only for you");
    Toggle(m, Visuals, "no_render", "Disable 3D rendering", "Stops drawing the world, menu still shows");

    Action(m, Players, "panic", "Panic", "Turns everything off and leaves the room", "Panic").confirm = true;
    Action(m, Players, "player_list", "Player list", "Everyone in the room, with mute and report", "Open");
    Input(m, Players, "sound_board", "Sound board", "Play sounds in voice chat", "Sound number or name", "Play");
    Action(m, Players, "sound_import", "Import sounds", "Pick mp3, wav or ogg files on your PC", "Import");
    Action(m, Players, "sound_stop", "Stop sound", "Stops the sound that is playing", "Stop");
    Slider(m, Players, "sound_volume", "Sound volume", "How loud sounds play in voice chat", 0.0f, 100.0f, 80.0f, 5.0f, "%.0f%%");
    Personal(Toggle(m, Players, "sound_hear", "Hear sounds yourself", "Plays each sound in your headset too")).on = true;
    Personal(Slider(m, Players, "sound_hear_volume", "Your volume", "How loud sounds are for you, not voice chat", 0.0f, 100.0f, 80.0f, 5.0f, "%.0f%%"));
    Input(m, Players, "join_room", "Join room", "Joins a room by its code, like the room computer", "Room code", "Join");
    Toggle(m, Players, "auto_join", "Auto join", "Joins a new public room right after you leave");
    Action(m, Players, "leave_server", "Leave server", "Leaves the room right away", "Leave");
    Input(m, Players, "name_changer", "Name changer", "Changes your name, like the room computer", "New name", "Set");

    Option(m, "vr_sounds", "Press sound", "A click when you press a button");
    Option(m, "vr_haptics", "Press buzz", "A small buzz when you press a button");
    Option(m, "vr_ray", "Hand pointer", "Point, then pull the right trigger");
    Option(m, "leave_hold", "Hold to leave", "Hold every button to leave the room");
    OptionSlider(m, "leave_time", "Hold time", "How long to hold every button", 0.5f, 1.0f, 0.5f, 0.25f, "%.2f s");

    m.gameName = "Gorilla Tag";
    m.keyOpen = ImGuiKey_RightShift;
    m.keyUnload = ImGuiKey_End;
}

}
