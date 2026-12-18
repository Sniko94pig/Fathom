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

void Number(Model& m, Tab tab, const char* group, const char* id, const char* label, const char* hint, const char* placeholder,
            const char* button, float mn, float mx) {
    Feature& f = Add(m, tab, group, id, label, hint);
    f.kind = Kind::Input;
    f.inputs = {""};
    f.inputHints = {placeholder};
    f.actionLabel = button;
    f.digits = true;
    f.min = mn;
    f.max = mx;
}

}

void BuildFeatures(Model& m) {
    m.features.clear();
    m.features.reserve(192);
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
    Toggle(m, Player, "Mind & body", "sanity", "Keep sanity full", "Your sanity stays at 100");
    Toggle(m, Player, "Mind & body", "max_strength", "Max strength", "Strength at its highest and weight back to normal. Higher strength also makes melee hits stronger");
    Action(m, Player, "Life", "kill_me", "Kill me", "Takes all your health. Turn off Godmode and Unlimited health first", "Apply");
    Action(m, Player, "Life", "revive_me", "Revive me", "Gets you back up when you are knocked down in multiplayer", "Apply");
    Action(m, Player, "Look", "clothing", "Clothing", "Pick clothes to wear. Other players see them too", "Open");
    Action(m, Player, "Co-op", "player_list", "Teleport to player", "Pick another player in this game to go to them", "Open");
    Action(m, Player, "Co-op", "revive_players", "Revive players", "Revives every knocked out player in this game", "Apply");

    Toggle(m, Combat, "Weapons", "unlimited_ammo", "Unlimited ammo", "Guns, bows and the crossbow never run out of ammo. Special arrows keep their type");
    Toggle(m, Combat, "Weapons", "infinite_arrows", "Infinite arrows", "Every arrow type and crossbow bolts never run out. Bone, poison, fire and modern arrows keep their type");
    Toggle(m, Combat, "Weapons", "instant_bow_charge", "Instant bow charge", "The bow is fully drawn as soon as you start drawing");
    Toggle(m, Combat, "Weapons", "no_reload", "No reload", "Keep shooting without waiting for the reload. Also skips the flintlock pistol and flare gun reload");
    Slider(m, Combat, "Weapons", "fire_rate", "Fire rate", "Faster swings and bow draw. The flintlock pistol and flare gun shoot and reload faster, so you can fire again sooner", 1.0f, 5.0f, 1.0f);
    Slider(m, Combat, "Weapons", "weapon_damage", "Weapon damage", "Enemies near you take more damage from every hit. Buildings and players are not affected", 1.0f, 10.0f, 1.0f);
    Toggle(m, Combat, "Enemies", "one_hit_kill", "One hit kills", "Enemies near you die from one hit. Buildings and players are not affected");
    Toggle(m, Combat, "Enemies", "block_every_hit", "Block every hit", "Hold block and face the enemy: every hit is fully blocked");
    Slider(m, Combat, "Enemies", "enemy_range", "Range", "For the buttons below", 5.0f, 200.0f, 50.0f, "%.0f m");
    Action(m, Combat, "Enemies", "kill_in_range", "Kill enemies in range", "Kills every enemy within the range", "Apply");
    Action(m, Combat, "Enemies", "dismember_in_range", "Dismember enemies in range", "Blows enemies within the range apart", "Apply");
    Action(m, Combat, "Enemies", "knockdown_in_range", "Knock down enemies in range", "Knocks every enemy within the range to the ground", "Apply");
    Action(m, Combat, "Enemies", "fling_in_range", "Fling enemies in range", "No safe way to throw enemies was found in this game. Use Knock down instead", "Apply");
    Toggle(m, Combat, "Aim", "bow_silent_aim", "Bow silent aim", "Arrows and bolts you shoot fly to the target closest to your crosshair. Pick who it hits with the switches below. With none picked it hits cannibals, mutants and animals");
    Toggle(m, Combat, "Aim", "aim_cannibals", "Silent aim: cannibals", "Bow silent aim hits cannibals");
    Toggle(m, Combat, "Aim", "aim_mutants", "Silent aim: mutants", "Bow silent aim hits mutants, babies and worms");
    Toggle(m, Combat, "Aim", "aim_animals", "Silent aim: animals", "Bow silent aim hits animals like deer, rabbits and lizards");
    Toggle(m, Combat, "Aim", "aim_players", "Silent aim: players", "Bow silent aim also hits other players. Arrows hurt them like normal arrows do");
    Toggle(m, Combat, "Aim", "crosshair", "Crosshair", "Shows a crosshair in the middle of the screen");
    Slider(m, Combat, "Aim", "crosshair_size", "Crosshair size", "", 2.0f, 30.0f, 8.0f, "%.0f px");
    Slider(m, Combat, "Aim", "crosshair_opacity", "Crosshair opacity", "", 10.0f, 100.0f, 80.0f, "%.0f%%");
    Toggle(m, Combat, "Stealth", "invisibility", "Invisibility", "Enemies can't see you from far away. Close up they still notice you");
    Toggle(m, Combat, "Explosives", "auto_lighter", "Auto lighter", "Dynamite and molotovs light themselves when you hold them");
    Slider(m, Combat, "Explosives", "explosion_radius", "Explosion radius", "Bigger blast area for every explosion, enemy bombs too", 1.0f, 10.0f, 1.0f);
    Action(m, Combat, "Enemies", "kill_all_enemies", "Kill all enemies", "Kills every enemy that is loaded right now", "Apply");
    Action(m, Combat, "Enemies", "kill_closest_enemy", "Kill closest enemy", "Kills the enemy closest to you", "Apply");
    Action(m, Combat, "Enemies", "knockdown_closest_enemy", "Knock down closest enemy", "Knocks the enemy closest to you to the ground", "Apply");
    Action(m, Combat, "Enemies", "kill_end_boss", "Kill final boss", "Kills the final boss when you are in its area", "Apply");
    Toggle(m, Combat, "Enemies", "no_enemies", "No enemies", "Removes the enemies and no new ones come. Turning it off brings them back. Saving while it is on resets the cannibal families to how they started");

    Toggle(m, Building, "Building", "free_building", "Free building", "Build without logs, sticks, rocks or other materials");
    Action(m, Building, "Crafting", "free_crafting", "Free crafting", "Pick anything you can craft and get it without the items", "Open");
    Action(m, Building, "Blueprints", "fill_blueprints", "Fill blueprints",
           "Finishes the blueprints within 40 m of you. As a guest it uses your own items unless Free building is on", "Apply");
    Toggle(m, Building, "Trees", "one_hit_trees", "One hit trees", "Two swings fell any tree: the first starts the cut, the second drops it");
    Toggle(m, Building, "Placing", "build_anywhere", "Build anywhere", "Place buildings even where they touch trees, rocks or other buildings. Some spots can still turn red");
    Toggle(m, Building, "Placing", "infinite_building_height", "Infinite building height", "Place buildings much higher than normal");
    Toggle(m, Building, "Placing", "infinite_garden_size", "Infinite garden size", "Drag garden ghosts much bigger than normal");
    Toggle(m, Building, "Items", "item_hack", "Item hack", "The game treats you as owning plenty of every item, so nothing runs out. Item counts show as very high");
    Toggle(m, Building, "Items", "log_hack", "Log hack", "Logs you carry are not used up when you put them down. You get one log if you have none");
    Toggle(m, Building, "Items", "no_item_consume", "No item consume", "Items you eat, use, craft with or throw come back a moment later. Items you drop or store come back too");
    Toggle(m, Building, "Buildings", "instant_building_destroy", "Instant building destroy", "The building part right in front of you collapses when you hit it with a weapon");
    Action(m, Building, "Buildings", "repair_near", "Repair buildings near you", "Fully repairs damaged buildings within the Area range on the World tab", "Apply");
    Action(m, Building, "Buildings", "cancel_blueprints", "Cancel blueprints near you", "Removes blueprints within the Area range. What was already added drops back out", "Apply");
    Action(m, Building, "Buildings", "fill_holders", "Fill holders near you", "Fills log and item holders within the Area range. As host or alone it also fills water and sap collectors", "Apply");
    Action(m, Building, "Buildings", "call_crane", "Call crane", "Moves the nearest crane platform up or down to you", "Apply");
    Toggle(m, Building, "Trees", "infinite_spawned_logs", "Infinite spawned logs", "Cut logs on the ground stop disappearing when there are many (up to 1000)");
    Action(m, Building, "Garden", "plant_aloe", "Plant aloe", "Plants aloe in every empty garden spot. No seeds needed", "Apply");
    Action(m, Building, "Garden", "plant_coneflower", "Plant coneflower", "Plants coneflower in every empty garden spot. No seeds needed", "Apply");
    Action(m, Building, "Garden", "plant_blueberry", "Plant blueberry", "Plants blueberry in every empty garden spot. No seeds needed", "Apply");
    Action(m, Building, "Garden", "grow_garden", "Grow garden", "Every plant in your gardens is fully grown at once", "Apply");
    Slider(m, Building, "Trees", "tree_percent", "Share of trees", "For the two buttons below: how many of all the trees in the world", 1.0f, 100.0f, 10.0f, "%.0f%%");
    Action(m, Building, "Trees", "cut_trees", "Cut down trees", "Cuts down that share of all trees across the map, spread out evenly. Stumps stay", "Apply");
    Action(m, Building, "Trees", "regrow_trees", "Regrow trees", "Regrows cut trees across the map, up to that share of all trees", "Apply");

    Slider(m, World, "Time", "time_hour", "Hour", "Pick an hour, then press Set time", 0.0f, 23.0f, 12.0f, "%.0f:00");
    Action(m, World, "Time", "set_time", "Set time", "Jumps to the hour picked above", "Apply");
    Toggle(m, World, "Time", "freeze_time", "Freeze time", "The time of day stays where it is. Sleeping still works");
    Slider(m, World, "Time", "day_speed", "Day speed", "How fast the days go by", 0.25f, 20.0f, 1.0f);
    Action(m, World, "Weather", "start_rain", "Start rain", "Clouds come in, then it rains", "Apply");
    Action(m, World, "Weather", "stop_rain", "Stop rain", "The rain stops", "Apply");
    Toggle(m, World, "Weather", "no_rain", "No rain", "It never rains");
    Slider(m, World, "Game", "game_speed", "Game speed", "Everything in the game runs faster or slower", 0.25f, 4.0f, 1.0f);
    Action(m, World, "Game", "save_game", "Save game", "Opens the game's save slots wherever you are, even without a shelter", "Save");
    Action(m, World, "Game", "instant_save", "Instant save", "Saves right away over the save slot you loaded or last saved to, without the slot screen. A new game that was never saved asks for a slot once. As a guest it saves your character. Your saves are backed up first", "Save");
    Toggle(m, World, "Camera", "free_cam", "Free cam", "Fly the camera away from your body. W A S D to move, Space up, Ctrl down, Shift faster. Your body stays put");
    Toggle(m, World, "Camera", "no_underwater_blur", "No underwater blur", "Clear view underwater");
    Toggle(m, World, "Fire", "infinite_fire", "Infinite fire", "Lit fires never burn out");
    Action(m, World, "Sleep", "sleep", "Sleep", "Sleep anywhere, no shelter needed. Does not work with enemies close by", "Apply");
    Action(m, World, "Sleep", "sleep_save", "Sleep and save", "Sleeps, then opens the game's save slots", "Apply");
    Slider(m, World, "Area", "area_radius", "Range", "For the buttons below and the Repair, Cancel blueprints and Fill holders buttons", 5.0f, 100.0f, 25.0f, "%.0f m");
    Action(m, World, "Area", "area_cut_trees", "Cut trees", "Fells the trees within the range", "Apply");
    Action(m, World, "Area", "area_cut_stumps", "Remove stumps", "Blows up tree stumps within the range", "Apply");
    Action(m, World, "Area", "area_cut_bushes", "Cut bushes", "Cuts bushes within the range. Small plants too when you play alone", "Apply");
    Action(m, World, "Area", "area_break_crates", "Break crates", "Breaks the crates within the range", "Apply");
    Action(m, World, "Area", "area_open_suitcases", "Open suitcases", "Opens the closed suitcases within the range", "Apply");
    Action(m, World, "Area", "area_light_fires", "Light fires", "Lights the unlit fires within the range", "Apply");
    Action(m, World, "Area", "area_reset_traps", "Reset traps", "Resets sprung traps within the range for free", "Apply");
    Action(m, World, "Props", "reset_suitcases", "Reset suitcases", "Closes opened suitcases so you can loot them again", "Apply");
    Action(m, World, "Props", "respawn_greeble", "Respawn props", "Brings back crates, suitcases and other small props across the map", "Apply");
    Action(m, World, "Caves", "go_in_cave", "Cave mode on", "Cave lighting and sound, as if you walked into a cave", "Apply");
    Action(m, World, "Caves", "go_out_cave", "Cave mode off", "Outside lighting and sound again", "Apply");
    Number(m, World, "Time", "set_day", "Set day", "Type a day from 1 to 500, then press Set. Changes the day number of this game. Your saves are backed up first", "Day", "Set",
           1.0f, 500.0f);
    Toggle(m, World, "Game", "dev_console", "Developer console", "Turns on the game's own developer console. Single player only");
    Toggle(m, World, "Game", "no_survival", "No survival needs", "Hunger, thirst and the other survival needs are switched off");
    Action(m, World, "Game", "game_standard", "Standard mode", "Switches this game to Standard mode", "Apply");
    Action(m, World, "Game", "game_creative", "Creative mode", "Switches this game to Creative mode", "Apply");
    Action(m, World, "Game", "difficulty_peaceful", "Peaceful difficulty", "Switches this game to Peaceful", "Apply");
    Action(m, World, "Game", "difficulty_normal", "Normal difficulty", "Switches this game to Normal", "Apply");
    Action(m, World, "Game", "difficulty_hard", "Hard difficulty", "Switches this game to Hard", "Apply");
    Action(m, World, "Game", "enable_effigies", "Unlock effigies", "Adds the effigies page to your book without low sanity", "Apply");
    Action(m, World, "Weather", "rain_light", "Light rain", "Starts light rain, or turns the rain that is falling light", "Apply");
    Action(m, World, "Weather", "rain_heavy", "Heavy rain", "Starts heavy rain, or turns the rain that is falling heavy", "Apply");
    Action(m, World, "Weather", "cloudy_weather", "Cloudy sky", "Clouds come in without rain", "Apply");
    Action(m, World, "Weather", "clear_weather", "Clear sky", "Stops the rain and clears the clouds", "Apply");
    Toggle(m, World, "Weather", "freeze_weather", "Freeze weather", "Rain keeps falling and a dry sky stays dry. Clouds that are already coming in can still bring rain");
    Slider(m, World, "Light", "night_light", "Night brightness", "Brighter nights. Only you see it", 1.0f, 5.0f, 1.0f);
    Slider(m, World, "Light", "cave_light", "Cave light", "A light that follows you, for caves and dark nights. 0 is off. Only you see it", 0.0f, 3.0f, 0.0f, "%.1f");
    Slider(m, World, "Light", "torch_brightness", "Flashlight brightness", "Your flashlight shines brighter while the battery is above half", 1.0f, 5.0f, 1.0f);
    Slider(m, World, "Light", "torch_color", "Flashlight color", "0 is the normal color. Other values pick a color", 0.0f, 360.0f, 0.0f, "%.0f");
    Toggle(m, World, "Light", "no_fog", "No fog", "Clear view far into the distance. Only you see it");
    Action(m, World, "Animals", "kill_all_animals", "Kill all animals", "Kills every animal that is loaded around you", "Apply");
    Action(m, World, "Animals", "kill_closest_animal", "Kill closest animal", "Kills the animal closest to you", "Apply");
    Toggle(m, World, "Animals", "no_animals", "No animals", "Animals stop spawning and the ones around you go away. They come back when you turn it off");
    Toggle(m, World, "Animals", "no_birds", "No birds", "Birds go away and stop spawning. They come back when you turn it off");
    Slider(m, World, "Grass", "grass_radius", "Grass range", "For Cut grass", 2.0f, 20.0f, 8.0f, "%.0f m");
    Action(m, World, "Grass", "cut_grass", "Cut grass", "Cuts the grass around you. Only you see it and it grows back when the game is loaded again", "Apply");

    Action(m, Spawner, "Items", "add_items", "Add items", "Put items in your inventory", "Open");
    Action(m, Spawner, "Items", "spawner", "Spawn items", "Drop items in front of you", "Open");
    Action(m, Spawner, "Items", "add_all_items", "Add all items", "Every item in the game goes in your inventory. Story items stay out", "Apply");
    Action(m, Spawner, "Map", "map", "Map with teleport", "See the whole map and teleport anywhere", "Open");
    Action(m, Spawner, "Map", "teleport_home", "Teleport to home", "Pick one of your shelters, cabins or tree houses to go there", "Open");
    Action(m, Spawner, "Items", "remove_items", "Remove items", "Pick an item in your inventory and how many to take away", "Open");
    Action(m, Spawner, "Items", "clear_inventory", "Clear inventory", "Removes every item you carry. Story items stay", "Apply");
    Action(m, Spawner, "Creatures", "creature_spawner", "Spawn enemies and animals", "Pick a cannibal, mutant, family or animal to spawn in front of you. Warning: as a guest, enemies are only props. They can't move or fight, every player sees them, and they could break the other players' game. Rabbits come alive for guests too", "Open");
    Action(m, Spawner, "Creatures", "remove_statues", "Remove enemy props", "As a guest, removes the enemy props you spawned", "Remove");

    for (const char* id : {"add_items", "spawner", "creature_spawner", "map"})
        if (Feature* f = m.find(id)) f->page = id;
    if (Feature* f = m.find("free_crafting")) f->page = "list_recipes";
    if (Feature* f = m.find("player_list")) f->page = "list_players";
    if (Feature* f = m.find("remove_items")) f->page = "list_remove";
    if (Feature* f = m.find("clothing")) f->page = "list_clothing";
    if (Feature* f = m.find("clear_inventory")) f->confirm = true;
    if (Feature* f = m.find("add_all_items")) f->confirm = true;
    if (Feature* f = m.find("teleport_home")) f->page = "list_homes";
    for (const char* id : {"crosshair_size", "crosshair_opacity"})
        if (Feature* f = m.find(id)) {
            f->counts = false;
            f->step = 1.0f;
        }
    for (const char* id : {"remove_items", "clear_inventory", "crosshair", "crosshair_size", "crosshair_opacity", "clothing"})
        if (Feature* f = m.find(id)) f->building = false;
    for (const char* id : {"plant_aloe", "plant_coneflower", "plant_blueberry", "grow_garden", "cut_trees", "regrow_trees", "kill_end_boss"})
        if (Feature* f = m.find(id)) f->confirm = true;
    for (const char* id : {"tree_percent", "grass_radius"})
        if (Feature* f = m.find(id)) f->counts = false;
    for (const char* id : {"tree_percent", "grass_radius", "torch_color"})
        if (Feature* f = m.find(id)) f->step = 1.0f;
    for (const char* id : {"fly_speed", "enemy_range", "time_hour"})
        if (Feature* f = m.find(id)) f->counts = false;
    if (Feature* f = m.find("time_hour")) f->step = 1.0f;
    if (Feature* f = m.find("save_game")) f->confirm = true;
    if (Feature* f = m.find("area_radius")) f->counts = false;
    for (const char* id : {"game_standard", "game_creative", "difficulty_peaceful", "difficulty_normal", "difficulty_hard",
                           "enable_effigies", "sleep_save", "respawn_greeble", "reset_suitcases"})
        if (Feature* f = m.find(id)) f->confirm = true;

    for (const char* id : {"godmode", "unlimited_health", "unlimited_stamina", "unlimited_energy", "no_hunger", "no_thirst",
                           "stable_body_temp", "unlimited_lung", "restore_health", "restore_hunger", "restore_hydration", "restore_rest",
                           "restore_lung", "restore_temperature", "unbreakable_armor", "unlimited_battery", "unlimited_chainsaw_fuel",
                           "unlimited_hairspray", "noclip", "fly", "fly_speed", "no_fall_damage", "unlimited_jumps", "walk_speed",
                           "run_speed", "swim_speed", "jump_height", "time_hour", "set_time", "freeze_time", "day_speed",
                           "start_rain", "stop_rain", "no_rain", "game_speed", "save_game", "instant_save", "add_items", "spawner", "map",
                           "unlimited_ammo", "no_reload", "fire_rate", "weapon_damage", "one_hit_kill", "block_every_hit", "enemy_range",
                           "kill_in_range", "dismember_in_range", "knockdown_in_range", "invisibility", "free_building", "free_crafting",
                           "fill_blueprints", "one_hit_trees"})
        if (Feature* f = m.find(id)) f->building = false;
    for (const char* id : {"sanity", "max_strength", "kill_me", "revive_me", "auto_lighter", "explosion_radius",
                           "build_anywhere", "infinite_building_height", "infinite_garden_size", "item_hack", "log_hack",
                           "no_item_consume", "instant_building_destroy", "repair_near", "cancel_blueprints", "fill_holders",
                           "call_crane", "infinite_spawned_logs", "free_cam", "no_underwater_blur", "infinite_fire", "sleep",
                           "sleep_save", "area_radius", "area_cut_trees", "area_cut_stumps", "area_cut_bushes",
                           "area_break_crates", "area_open_suitcases", "area_light_fires", "area_reset_traps", "reset_suitcases",
                           "respawn_greeble", "go_in_cave", "go_out_cave", "set_day", "dev_console",
                           "no_survival", "game_standard", "game_creative", "difficulty_peaceful", "difficulty_normal",
                           "difficulty_hard", "enable_effigies"})
        if (Feature* f = m.find(id)) f->building = false;
    for (const char* id : {"rain_light", "rain_heavy", "cloudy_weather", "clear_weather", "freeze_weather", "night_light", "cave_light",
                           "torch_brightness", "torch_color", "no_fog", "kill_all_animals", "kill_closest_animal", "no_animals", "no_birds",
                           "grass_radius", "cut_grass", "kill_all_enemies", "kill_closest_enemy", "knockdown_closest_enemy", "kill_end_boss",
                           "no_enemies", "creature_spawner", "player_list", "revive_players", "plant_aloe", "plant_coneflower",
                           "plant_blueberry", "grow_garden", "tree_percent", "cut_trees", "regrow_trees", "add_all_items", "teleport_home",
                           "infinite_arrows", "instant_bow_charge", "bow_silent_aim", "aim_cannibals", "aim_mutants", "aim_animals",
                           "aim_players"})
        if (Feature* f = m.find(id)) f->building = false;

    m.gameName = "The Forest";
    m.keyOpen = ImGuiKey_RightShift;
    m.keyUnload = ImGuiKey_End;
}

}
