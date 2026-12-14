#include "core/theforest_features.h"
#include "imgui.h"
#include "ui/icons.h"

namespace theforest {

using core::Feature;
using core::Kind;
using core::Model;
using core::Tab;

namespace {

const Tab Player = Tab::Survival;
const Tab Combat = Tab::Biomods;
const Tab Building = Tab::Crafting;
const Tab World = Tab::World;
const Tab Spawner = Tab::Spawner;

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
            float def, const char* fmt = "%.1fx") {
    Feature& f = Add(m, tab, group, id, label, hint);
    f.kind = Kind::Slider;
    f.min = mn;
    f.max = mx;
    f.def = def;
    f.value = def;
    f.fmt = fmt;
}

void Action(Model& m, Tab tab, const char* group, const char* id, const char* label, const char* hint, const char* button) {
    Feature& f = Add(m, tab, group, id, label, hint);
    f.kind = Kind::Action;
    f.actionLabel = button;
}

}

void BuildFeatures(Model& m) {
    m.features.clear();
    m.features.reserve(64);
    m.tabs = {Player, Combat, Building, World, Spawner, Tab::Settings};
    m.plainTabs = {Combat, Spawner};
    m.tabLabels = {{Player, "Player", ICON_HEART_PULSE},
                   {Combat, "Combat", ICON_CROSSHAIR},
                   {Building, "Building", ICON_HAMMER},
                   {World, "World", ICON_GLOBE},
                   {Spawner, "Spawner & Map", ICON_PACKAGE}};

    Toggle(m, Player, "Vitals", "godmode", "Godmode", "Nothing can kill you");
    Toggle(m, Player, "Vitals", "unlimited_health", "Unlimited health", "Health refills as soon as it drops");
    Toggle(m, Player, "Vitals", "unlimited_stamina", "Unlimited stamina", "Stamina never runs out");
    Toggle(m, Player, "Vitals", "unlimited_energy", "Unlimited energy", "Energy stays full, so you never get tired");
    Toggle(m, Player, "Vitals", "no_hunger", "No hunger", "You never get hungry");
    Toggle(m, Player, "Vitals", "no_thirst", "No thirst", "You never get thirsty");
    Toggle(m, Player, "Vitals", "stable_body_temp", "Stable body temperature", "You stay warm, so the cold never hurts you");
    Toggle(m, Player, "Vitals", "unlimited_lung", "Unlimited lung capacity", "Hold your breath underwater forever");
    Action(m, Player, "Restore", "restore_health", "Restore health", "Health back to full once", "Apply");
    Action(m, Player, "Restore", "restore_hunger", "Restore hunger", "Fullness back to full once", "Apply");
    Action(m, Player, "Restore", "restore_hydration", "Restore hydration", "Hydration back to full once", "Apply");
    Action(m, Player, "Restore", "restore_rest", "Rest", "Energy back to full once, as if you slept", "Apply");
    Action(m, Player, "Restore", "restore_lung", "Restore lung capacity", "Breath back to full once", "Apply");
    Action(m, Player, "Restore", "restore_temperature", "Restore temperature", "Warms you back up once", "Apply");
    Toggle(m, Player, "Gear", "unbreakable_armor", "Unbreakable armor", "The armor you wear is repaired after every hit");
    Toggle(m, Player, "Gear", "unlimited_battery", "Unlimited battery", "Your flashlight battery never runs out");
    Toggle(m, Player, "Gear", "unlimited_chainsaw_fuel", "Unlimited chainsaw fuel", "The chainsaw never runs out of fuel");
    Toggle(m, Player, "Gear", "unlimited_hairspray", "Unlimited hairspray", "The hairspray never runs out");
    Toggle(m, Player, "Movement", "noclip", "No-clip", "Fly through walls, rocks and the ground. W A S D to move, Space up, Ctrl down, Shift faster");
    Toggle(m, Player, "Movement", "fly", "Fly", "Fly around the map, walls still stop you. W A S D to move, Space up, Ctrl down, Shift faster");
    Slider(m, Player, "Movement", "fly_speed", "Fly speed", "For fly and no-clip", 0.25f, 10.0f, 1.0f);
    Toggle(m, Player, "Movement", "no_fall_damage", "No fall damage", "Falling never hurts you");
    Toggle(m, Player, "Movement", "unlimited_jumps", "Unlimited jumps", "Jump again in mid-air, as often as you want");
    Slider(m, Player, "Movement", "walk_speed", "Walking speed", "", 1.0f, 10.0f, 1.0f);
    Slider(m, Player, "Movement", "run_speed", "Running speed", "", 1.0f, 10.0f, 1.0f);
    Slider(m, Player, "Movement", "swim_speed", "Swimming speed", "", 1.0f, 10.0f, 1.0f);
    Slider(m, Player, "Movement", "jump_height", "Jump height", "", 1.0f, 10.0f, 1.0f);

    Toggle(m, Combat, "Weapons", "unlimited_ammo", "Unlimited ammo", "Guns, bows and the crossbow never run out of ammo");
    Toggle(m, Combat, "Weapons", "no_reload", "No reload", "Keep shooting without waiting for the reload");
    Toggle(m, Combat, "Weapons", "no_recoil", "No weapon recoil", "The Forest has no weapon recoil, so there is nothing to turn off");
    Slider(m, Combat, "Weapons", "fire_rate", "Fire rate", "Faster swings, faster bow draw and shorter waits between shots", 1.0f, 5.0f, 1.0f);
    Slider(m, Combat, "Weapons", "weapon_damage", "Weapon damage", "Enemies near you take more damage from every hit. Buildings and players are not affected", 1.0f, 10.0f, 1.0f);
    Toggle(m, Combat, "Enemies", "one_hit_kill", "One hit kills", "Enemies near you die from one hit. Buildings and players are not affected");
    Toggle(m, Combat, "Enemies", "block_every_hit", "Block every hit", "Hold block and face the enemy: every hit is fully blocked");
    Slider(m, Combat, "Enemies", "enemy_range", "Range", "For the buttons below", 5.0f, 200.0f, 50.0f, "%.0f m");
    Action(m, Combat, "Enemies", "kill_in_range", "Kill enemies in range", "Kills every enemy within the range", "Apply");
    Action(m, Combat, "Enemies", "dismember_in_range", "Dismember enemies in range", "Blows enemies within the range apart", "Apply");
    Action(m, Combat, "Enemies", "knockdown_in_range", "Knock down enemies in range", "Knocks every enemy within the range to the ground", "Apply");
    Action(m, Combat, "Enemies", "fling_in_range", "Fling enemies in range", "No safe way to throw enemies was found in this game. Use Knock down instead", "Apply");
    Toggle(m, Combat, "Stealth", "invisibility", "Invisibility", "Enemies can't see you from far away. Close up they still notice you");

    Toggle(m, Building, "Building", "free_building", "Free building", "Build without logs, sticks, rocks or other materials");
    Action(m, Building, "Crafting", "free_crafting", "Free crafting", "Pick anything you can craft and get it without the items", "Open");
    Action(m, Building, "Blueprints", "fill_blueprints", "Fill blueprints",
           "Finishes the blueprints within 40 m of you. As a guest it uses your own items unless Free building is on", "Apply");
    Toggle(m, Building, "Trees", "one_hit_trees", "One hit trees", "Two swings fell any tree: the first starts the cut, the second drops it");

    Slider(m, World, "Time", "time_hour", "Hour", "Pick an hour, then press Set time", 0.0f, 23.0f, 12.0f, "%.0f:00");
    Action(m, World, "Time", "set_time", "Set time", "Jumps to the hour picked above", "Apply");
    Toggle(m, World, "Time", "freeze_time", "Freeze time", "The time of day stays where it is. Sleeping still works");
    Slider(m, World, "Time", "day_speed", "Day speed", "How fast the days go by", 0.25f, 20.0f, 1.0f);
    Action(m, World, "Weather", "start_rain", "Start rain", "Clouds come in, then it rains", "Apply");
    Action(m, World, "Weather", "stop_rain", "Stop rain", "The rain stops", "Apply");
    Toggle(m, World, "Weather", "no_rain", "No rain", "It never rains");
    Slider(m, World, "Game", "game_speed", "Game speed", "Everything in the game runs faster or slower", 0.25f, 4.0f, 1.0f);
    Action(m, World, "Game", "save_game", "Save game", "Opens the game's save slots wherever you are, even without a shelter", "Save");

    Action(m, Spawner, "Items", "add_items", "Add items", "Put items in your inventory", "Open");
    Action(m, Spawner, "Items", "spawner", "Spawn items", "Drop items in front of you", "Open");
    Action(m, Spawner, "Map", "map", "Map with teleport", "See the whole map and teleport anywhere", "Open");

    for (const char* id : {"add_items", "spawner", "map"})
        if (Feature* f = m.find(id)) f->page = id;
    if (Feature* f = m.find("free_crafting")) f->page = "list_recipes";
    for (const char* id : {"fly_speed", "enemy_range", "time_hour"})
        if (Feature* f = m.find(id)) f->counts = false;
    if (Feature* f = m.find("time_hour")) f->step = 1.0f;
    if (Feature* f = m.find("save_game")) f->confirm = true;

    for (const char* id : {"godmode", "unlimited_health", "unlimited_stamina", "unlimited_energy", "no_hunger", "no_thirst",
                           "stable_body_temp", "unlimited_lung", "restore_health", "restore_hunger", "restore_hydration", "restore_rest",
                           "restore_lung", "restore_temperature", "unbreakable_armor", "unlimited_battery", "unlimited_chainsaw_fuel",
                           "unlimited_hairspray", "noclip", "fly", "fly_speed", "no_fall_damage", "unlimited_jumps", "walk_speed",
                           "run_speed", "swim_speed", "jump_height", "time_hour", "set_time", "freeze_time", "day_speed",
                           "start_rain", "stop_rain", "no_rain", "game_speed", "save_game", "add_items", "spawner", "map",
                           "unlimited_ammo", "no_reload", "fire_rate", "weapon_damage", "one_hit_kill", "block_every_hit", "enemy_range",
                           "kill_in_range", "dismember_in_range", "knockdown_in_range", "invisibility", "free_building", "free_crafting",
                           "fill_blueprints", "one_hit_trees"})
        if (Feature* f = m.find(id)) f->building = false;

    m.warning = "Warning: can get you banned in public lobbies";
    m.gameName = "The Forest";
    m.keyOpen = ImGuiKey_RightShift;
    m.keyUnload = ImGuiKey_End;
}

}
