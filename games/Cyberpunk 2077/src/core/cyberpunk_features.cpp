#include "core/cyberpunk_features.h"
#include "imgui.h"
#include "ui/icons.h"

namespace cyberpunk {

using core::Feature;
using core::Kind;
using core::Model;
using core::Tab;

namespace {

const Tab Player = Tab::Survival;
const Tab Weapons = Tab::Crafting;
const Tab Progression = Tab::BaseHub;
const Tab World = Tab::World;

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

Feature& Slider(Model& m, Tab tab, const char* group, const char* id, const char* label, const char* hint, float mn, float mx,
                float def, float step, const char* fmt, bool counts = true) {
    Feature& f = Add(m, tab, group, id, label, hint);
    f.kind = Kind::Slider;
    f.min = mn;
    f.max = mx;
    f.def = def;
    f.value = def;
    f.step = step;
    f.fmt = fmt;
    f.counts = counts;
    return f;
}

Feature& Page(Model& m, Tab tab, const char* group, const char* id, const char* label, const char* hint, const char* page) {
    Feature& f = Add(m, tab, group, id, label, hint);
    f.kind = Kind::Action;
    f.actionLabel = "Open";
    f.page = page;
    return f;
}

Feature& Number(Model& m, Tab tab, const char* group, const char* id, const char* label, const char* hint, const char* placeholder) {
    Feature& f = Add(m, tab, group, id, label, hint);
    f.kind = Kind::Input;
    f.inputs = {""};
    f.inputHints = {placeholder};
    f.actionLabel = "Add";
    f.digits = true;
    return f;
}

}

void BuildFeatures(Model& m) {
    m.features.clear();
    m.features.reserve(64);
    m.tabs = {Player, Weapons, Progression, World, Tab::Settings};
    m.plainTabs = {Progression};
    m.tabLabels = {{Player, "Player", ICON_HEART_PULSE},
                   {Weapons, "Weapons", ICON_CROSSHAIR},
                   {Progression, "Progression", ICON_SPARKLES},
                   {World, "World", ICON_GLOBE}};

    Toggle(m, Player, "Health", "unlimited_health", "Unlimited health", "You still get hit, but your health fills back up to full right away");
    Toggle(m, Player, "Health", "unlimited_stamina", "Unlimited stamina", "Sprint, dodge, slide and swing melee weapons forever");
    Toggle(m, Player, "Health", "unlimited_ram", "Unlimited RAM", "Your RAM never goes down when you use quickhacks");
    Slider(m, Player, "Movement", "walk_speed", "Walk speed", "How fast you walk, run and sprint", 1.0f, 5.0f, 1.0f, 0.25f, "%.2fx");
    Slider(m, Player, "Movement", "jump_height", "Jump height", "How high you jump", 1.0f, 5.0f, 1.0f, 0.25f, "%.2fx");
    Toggle(m, Player, "Movement", "infinite_double_jump", "Unlimited double jump",
           "Jump again and again in the air, as many times as you want, even without the Reinforced Tendons cyberware");
    Toggle(m, Player, "Movement", "fly", "Fly",
           "Fly with WASD, Space goes up and Ctrl goes down. You still bump into walls. Turn it off to land where you are");
    Slider(m, Player, "Movement", "fly_speed", "Fly speed", "How fast Fly moves you", 1.0f, 10.0f, 3.0f, 0.5f, "%.1fx", false);
    Toggle(m, Player, "Movement", "noclip", "Noclip",
           "Walk through walls, doors and objects with WASD. You stay on the ground: it isn't flying, and Space doesn't take you up");
    Toggle(m, Player, "Stealth", "stealth", "Stealth mode",
           "Enemies, police and cameras can't see you, like a ghost. Turn it off to be seen again");

    Toggle(m, Weapons, "Ammo", "unlimited_ammo", "Unlimited ammo", "Your ammo never runs out");
    Toggle(m, Weapons, "Ammo", "no_reload", "No reload", "You never have to reload, but shots still use ammo");
    Toggle(m, Weapons, "Ammo", "unlimited_items", "Unlimited items",
           "Grenades, health items and other consumables never run out when you use them");
    Slider(m, Weapons, "Handling", "fire_rate", "Fire rate", "How fast your guns shoot", 1.0f, 10.0f, 1.0f, 0.5f, "%.1fx");
    Slider(m, Weapons, "Handling", "damage_multiplier", "Damage multiplier", "How much damage your weapons do", 1.0f, 10.0f, 1.0f, 0.5f, "%.1fx");
    Toggle(m, Weapons, "Handling", "one_hit_kill", "One hit kill", "Every enemy you hit dies in one hit");
    Toggle(m, Weapons, "Handling", "no_recoil", "No recoil", "Your aim doesn't kick up when you shoot");
    Toggle(m, Weapons, "Handling", "no_spread", "No spread", "Every bullet goes exactly where you aim");
    Toggle(m, Weapons, "Silent aim", "silent_aim", "Silent aim",
           "Every shot you fire hits the head of the enemy closest to your crosshair inside the circle, even when your aim is off");
    Toggle(m, Weapons, "Silent aim", "aim_hide_circle", "Hide circle", "Hides the circle on screen. Silent aim keeps working").counts = false;
    Toggle(m, Weapons, "Silent aim", "aim_walls", "Hit through walls", "Silent aim also hits enemies behind walls");
    Slider(m, Weapons, "Silent aim", "aim_range", "Range", "Silent aim only hits enemies this close to you", 10.0f, 200.0f, 50.0f, 5.0f,
           "%.0f m", false);

    Number(m, Progression, "Money", "add_money", "Add money", "Type an amount of eurodollars, then press Add. Your saves are backed up first",
           "Eurodollars");
    Toggle(m, Progression, "Money", "unlimited_components", "Unlimited quickhack components",
           "Your quickhack crafting components never go down when you craft");
    Slider(m, Progression, "Levels", "xp_multiplier", "XP multiplier", "You get more XP for everything, Street Cred and skills too", 1.0f,
           10.0f, 1.0f, 0.5f, "%.1fx");
    Number(m, Progression, "Levels", "add_level", "Add player level", "Adds levels up to the highest level. Your saves are backed up first",
           "Levels");
    Number(m, Progression, "Levels", "add_street_cred", "Add Street Cred level",
           "Adds Street Cred levels up to the highest. Your saves are backed up first", "Levels");
    Number(m, Progression, "Points", "add_attribute_points", "Add attribute points",
           "Adds attribute points you can spend in the Character menu. Your saves are backed up first", "Points");
    Number(m, Progression, "Points", "add_perk_points", "Add perk points",
           "Adds perk points you can spend in the Character menu. Your saves are backed up first", "Points");
    Number(m, Progression, "Points", "add_relic_points", "Add Relic points",
           "Relic points belong to Phantom Liberty. Without it the game has no Relic tree to spend them on", "Points");
    Number(m, Progression, "Skills", "add_headhunter", "Add Headhunter skill level", "Adds Headhunter levels up to the highest", "Levels");
    Number(m, Progression, "Skills", "add_netrunner", "Add Netrunner skill level", "Adds Netrunner levels up to the highest", "Levels");
    Number(m, Progression, "Skills", "add_shinobi", "Add Shinobi skill level", "Adds Shinobi levels up to the highest", "Levels");
    Number(m, Progression, "Skills", "add_solo", "Add Solo skill level", "Adds Solo levels up to the highest", "Levels");
    Number(m, Progression, "Skills", "add_engineer", "Add Engineer skill level", "Adds Engineer levels up to the highest", "Levels");
    Toggle(m, Progression, "Cyberware", "ignore_cyberware_capacity", "Ignore cyberware capacity",
           "Install cyberware at a ripperdoc even when your capacity is full. Your saves are backed up first");

    Slider(m, World, "Time", "game_speed", "Game speed", "Slows down or speeds up the whole game", 0.1f, 2.0f, 1.0f, 0.05f, "%.2fx");
    Page(m, World, "Map", "map", "Map",
         "A map of Night City and the Badlands drawn from your game. Click any spot to teleport there, or pick a place from the list",
         "map");

    m.gameName = "Cyberpunk 2077";
    m.keyOpen = ImGuiKey_RightShift;
    m.keyUnload = ImGuiKey_End;
}

}
