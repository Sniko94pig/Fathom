#include "core/gtav_features.h"
#include "imgui.h"
#include "ui/icons.h"

namespace gtav {

using core::Feature;
using core::Kind;
using core::Model;
using core::Tab;

namespace {

const Tab Player = Tab::Survival;
const Tab Weapons = Tab::Crafting;
const Tab Vehicles = Tab::BaseHub;
const Tab World = Tab::World;
const Tab Missions = Tab::Legit;
const Tab Troll = Tab::Biomods;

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

Feature& Option(Model& m, Tab tab, const char* group, const char* id, const char* label, const char* hint) {
    Feature& f = Add(m, tab, group, id, label, hint);
    f.counts = false;
    f.on = true;
    return f;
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

Feature& Action(Model& m, Tab tab, const char* group, const char* id, const char* label, const char* hint, const char* button,
                bool confirm = false) {
    Feature& f = Add(m, tab, group, id, label, hint);
    f.kind = Kind::Action;
    f.actionLabel = button;
    f.confirm = confirm;
    return f;
}

Feature& Page(Model& m, Tab tab, const char* group, const char* id, const char* label, const char* hint, const char* page) {
    Feature& f = Action(m, tab, group, id, label, hint, "Open");
    f.page = page;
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
    m.features.reserve(96);
    m.tabs = {Player, Weapons, Vehicles, World, Missions, Troll, Tab::Settings};
    m.plainTabs = {Vehicles, Troll};
    m.tabLabels = {{Player, "Player", ICON_HEART_PULSE},
                   {Weapons, "Weapons", ICON_CROSSHAIR},
                   {Vehicles, "Vehicles", ICON_GAUGE},
                   {World, "World", ICON_GLOBE},
                   {Missions, "Missions", ICON_STAR},
                   {Troll, "Troll", ICON_SKULL}};
    m.categories = {"Pistols", "SMGs", "Shotguns", "Assault rifles", "Machine guns", "Sniper rifles", "Heavy weapons", "Throwables",
                    "Melee", "Ammo", "Armor and items", "Snacks"};

    Toggle(m, Player, "Health", "god_mode", "God mode", "Nothing can hurt or kill you: bullets, explosions, falling, fire or drowning");
    Toggle(m, Player, "Health", "unlimited_health", "Unlimited health", "You still get hit, but your health fills back up right away");
    Toggle(m, Player, "Health", "unlimited_stamina", "Unlimited stamina", "Sprint, swim and cycle forever");
    Action(m, Player, "Health", "heal", "Heal", "Full health and full armor right away", "Apply");
    Slider(m, Player, "Police", "wanted_level", "Stars", "Pick how many wanted stars you want, then press Apply. 0 clears them", 0.0f, 5.0f, 1.0f,
           1.0f, "%.0f", false);
    Action(m, Player, "Police", "give_stars", "Give stars", "Sets your wanted level to the Stars slider right away", "Apply");
    Toggle(m, Player, "Police", "police_blind", "Invisible to police", "The police can't see or chase you, even with stars");
    Number(m, Player, "Money", "give_money", "Give money", "Type an amount, then press Add. Your saves are backed up first", "Amount", "Add");
    Toggle(m, Player, "Money", "unlimited_money", "Unlimited money", "Your Story Mode money never goes down when you buy things");
    Toggle(m, Player, "Movement", "fly", "Fly",
           "On foot: you float standing up and can still aim and shoot. Space takes off and goes up, Ctrl goes down, WASD steers and Shift is "
           "faster. Hold Ctrl down to the ground to land, or turn Fly off in the air to fall and land without getting hurt. For cars use "
           "Vehicle fly in Vehicles");
    Slider(m, Player, "Movement", "fly_speed", "Fly speed", "How fast Fly moves you", 1.0f, 10.0f, 3.0f, 0.5f, "%.1fx", false);
    Toggle(m, Player, "Movement", "noclip", "Noclip",
           "On foot: fly through walls and the ground with WASD, Space and Ctrl. Turn it off in the air to fall and land without getting hurt. "
           "For cars use Vehicle noclip in Vehicles");
    Slider(m, Player, "Movement", "noclip_speed", "Noclip speed", "How fast Noclip moves you", 1.0f, 10.0f, 3.0f, 0.5f, "%.1fx", false);
    Slider(m, Player, "Movement", "walk_speed", "Walk speed", "How fast you walk, run and sprint", 1.0f, 10.0f, 1.0f, 0.5f, "%.1fx");
    Slider(m, Player, "Movement", "jump_height", "Jump height", "How high you jump. Landing from a high jump doesn't hurt you", 1.0f, 10.0f,
           1.0f, 0.5f, "%.1fx");

    Page(m, Weapons, "Items", "item_giver", "Item giver", "Pick guns, ammo, armor, parachutes, snacks and more from a list", "add_items");
    Action(m, Weapons, "Ammo", "restore_ammo", "Restore ammo", "Refills the ammo of every weapon you have", "Apply");
    Toggle(m, Weapons, "Ammo", "unlimited_ammo", "Unlimited ammo", "Your ammo never runs out");
    Toggle(m, Weapons, "Ammo", "no_reload", "No reload", "You never have to reload, but shots still use ammo");
    Slider(m, Weapons, "Handling", "fire_rate", "Fire rate",
           "How fast every gun shoots. Above 1x, guns that shoot once per click, like pistols, pump shotguns and snipers, keep shooting "
           "while you hold the trigger",
           1.0f, 10.0f, 1.0f, 0.5f, "%.1fx");
    Toggle(m, Weapons, "Handling", "no_recoil", "No recoil", "Your aim doesn't kick up when you shoot");
    Toggle(m, Weapons, "Handling", "no_spread", "No spread", "Every bullet goes exactly where you aim");
    Toggle(m, Weapons, "Aim", "silent_aim", "Silent aim",
           "Every shot hits the head of the person closest to your crosshair, even when your aim is off, also through cars they sit in or "
           "hide behind. Only people you can see, unless Shoot through walls is on");
    Toggle(m, Weapons, "Aim", "aim_walls", "Shoot through walls", "Silent aim also hits people behind walls, as far away as Through walls range");
    Slider(m, Weapons, "Aim", "aim_wall_range", "Through walls range", "How far away Silent aim reaches people behind walls", 10.0f, 500.0f,
           100.0f, 10.0f, "%.0f m", false);
    Action(m, Weapons, "Aim", "aim_spare", "Spare someone",
           "Put your crosshair on someone and press Spare: Silent aim never shoots them. Press it on them again to undo. People in your group "
           "are always spared",
           "Spare");
    Action(m, Weapons, "Aim", "aim_spare_clear", "Clear spared people", "Silent aim can shoot everyone you spared again", "Clear");
    Toggle(m, Weapons, "ESP", "esp", "ESP",
           "Boxes stuck to people and vehicles near you, even through walls. Red is fighting you, blue is police, green is spared or in your "
           "group, white is everyone else, yellow is animals and purple is vehicles");
    Slider(m, Weapons, "ESP", "esp_range", "ESP range", "How far away ESP shows people and vehicles", 10.0f, 300.0f, 100.0f, 10.0f, "%.0f m",
           false);
    Option(m, Weapons, "ESP", "esp_people", "Show people", "Everyone who is not police and not fighting you, including people in your group");
    Option(m, Weapons, "ESP", "esp_enemies", "Show enemies", "People who are fighting you or hate you");
    Option(m, Weapons, "ESP", "esp_police", "Show police", "Cops, sheriffs, SWAT and the army");
    Option(m, Weapons, "ESP", "esp_animals", "Show animals", "Dogs, deer, birds and other animals");
    Option(m, Weapons, "ESP", "esp_vehicles", "Show vehicles", "Cars, bikes, boats and aircraft with their name. Police vehicles are blue");
    Option(m, Weapons, "ESP", "esp_health", "Health bars", "A bar next to each box that shows how much health is left");
    Option(m, Weapons, "ESP", "esp_distance", "Distance", "How far away each one is, under the box");

    Page(m, Vehicles, "Spawn", "spawn_cars", "Spawn cars", "Pick a vehicle from a list and it appears in front of you, with you in the driver's seat", "spawner");
    Toggle(m, Vehicles, "Vehicle", "vehicle_god_mode", "God mode vehicle", "The vehicle you are in can't be damaged");
    Action(m, Vehicles, "Vehicle", "car_repair", "Instant car repair", "Fixes and cleans the vehicle you are in right away", "Apply");
    Action(m, Vehicles, "Vehicle", "steal_car", "Steal nearest car", "Throws the driver of the nearest car out and puts you in the driver's seat", "Apply");
    Slider(m, Vehicles, "Driving", "veh_speed", "Vehicle speed", "How fast the vehicle you drive speeds up and how fast it can go", 1.0f, 10.0f,
           1.0f, 0.5f, "%.1fx");
    Toggle(m, Vehicles, "Driving", "wall_drive", "Drive on walls",
           "Your car sticks to whatever its wheels touch. Drive straight at a wall to drive up it, keep going onto ceilings and drive upside "
           "down. Leave the ground for a moment and normal gravity comes back");
    Toggle(m, Vehicles, "Flying", "veh_fly", "Vehicle fly",
           "The vehicle you drive flies. Space takes off and goes up, Ctrl goes down, WASD steers where the camera looks and Shift is faster. "
           "Touch the ground without pressing anything to drive normally again. Turn it off in the air to fall and land without getting hurt");
    Slider(m, Vehicles, "Flying", "veh_fly_speed", "Vehicle fly speed", "How fast Vehicle fly moves", 1.0f, 10.0f, 3.0f, 0.5f, "%.1fx", false);
    Toggle(m, Vehicles, "Flying", "veh_noclip", "Vehicle noclip",
           "The vehicle you drive flies through walls and the ground with WASD, Space and Ctrl. Turn it off in the air to fall and land without "
           "getting hurt");
    Slider(m, Vehicles, "Flying", "veh_noclip_speed", "Vehicle noclip speed", "How fast Vehicle noclip moves", 1.0f, 10.0f, 3.0f, 0.5f, "%.1fx",
           false);

    Page(m, World, "Map", "map", "Map",
         "Click any spot or icon on the map to teleport there, with your vehicle if you are in one. Click one of your cars to get in it. Type "
         "in Search places to find a place by name",
         "map");
    Action(m, World, "Map", "waypoint_tp", "Teleport to waypoint",
           "Put a waypoint on the game's map, then press Apply to go there, with your vehicle if you are in one", "Apply");
    Slider(m, World, "Time", "game_speed", "Game speed", "Slows down the whole game. GTA V itself stops at 1x, so it can't run faster", 0.1f,
           1.0f, 1.0f, 0.05f, "%.2fx");
    Toggle(m, World, "Time", "stop_time", "Stop time", "The clock stops, so it stays the same time of day");
    Toggle(m, World, "Camera", "freecam", "Freecam", "The camera flies free with WASD, Space and Ctrl while your character stays put");
    Slider(m, World, "Camera", "freecam_speed", "Freecam speed", "How fast the free camera moves", 1.0f, 10.0f, 3.0f, 0.5f, "%.1fx", false);
    Slider(m, World, "Camera", "fov", "FOV", "How wide the camera sees in third person and Freecam. 50 is the game's normal view", 30.0f, 120.0f, 50.0f, 1.0f, "%.0f");
    Toggle(m, World, "Strip club", "club_touch", "Touch without getting kicked out",
           "In a Vanilla Unicorn private dance the bouncer always looks away, so you can touch as much as you like");
    Toggle(m, World, "Strip club", "club_like", "Instant liking",
           "In a private dance, touch for about 2 seconds and her like meter jumps to full. Your saves are backed up first");

    Toggle(m, Troll, "Cars", "fling_cars", "Fling cars aura", "Every car near you is flung into the air");
    Toggle(m, Troll, "Cars", "invisible_car", "Invisible car", "The vehicle you are in turns invisible");
    Toggle(m, Troll, "People", "angry_mob", "Angry pedestrian mob", "People near you grab weapons and fight each other and you. Turning it off calms them down");
    Toggle(m, Troll, "Touch", "ragdoll_touch", "Ragdoll touch", "Any person or car that touches you or your vehicle goes full ragdoll");

    core::ProgressWords& w = m.progressWords;
    w.title = "ON YOUR MAP NOW";
    w.sub = "missions and activities you can start";
    w.noSave = "Load your save to see them";
    w.offline = "Start the game and press Inject to see the missions here";
    w.tabs = {"Story", "Strangers", "Heists", "Activities"};
    w.empty = {"No story missions on your map right now", "No Strangers and Freaks on your map right now", "No heists on your map right now",
               "No activities on your map right now"};
    w.actions = {"Teleport", "Teleport", "Teleport", "Teleport"};
    w.doing = {"Teleporting to ", "Teleporting to ", "Teleporting to ", "Teleporting to "};
    w.icons = {ICON_STAR, ICON_CIRCLE_HELP, ICON_LANDMARK, ICON_MAP_PIN};
    w.away = {true, true, true, true};
    w.showDone = {false, false, false, false};
    w.counts = true;

    m.gameName = "Grand Theft Auto V";
    m.keyOpen = ImGuiKey_RightShift;
    m.keyUnload = ImGuiKey_End;
}

}
