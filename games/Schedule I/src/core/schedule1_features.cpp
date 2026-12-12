#include "core/schedule1_features.h"
#include "imgui.h"
#include "ui/icons.h"

namespace schedule1 {

using core::Feature;
using core::Kind;
using core::Model;
using core::Tab;

namespace {

const Tab Player = Tab::Survival;
const Tab Combat = Tab::Biomods;
const Tab Business = Tab::Crafting;
const Tab World = Tab::World;
const Tab Spawn = Tab::Spawner;
const Tab Esp = Tab::BaseHub;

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

Feature& Option(Model& m, Tab tab, const char* group, const char* id, const char* label, const char* hint, bool on) {
    Feature& f = Add(m, tab, group, id, label, hint);
    f.on = on;
    f.counts = false;
    return f;
}

Feature& Slider(Model& m, Tab tab, const char* group, const char* id, const char* label, const char* hint, float mn, float mx,
                float def, float step, const char* fmt) {
    Feature& f = Add(m, tab, group, id, label, hint);
    f.kind = Kind::Slider;
    f.min = mn;
    f.max = mx;
    f.def = def;
    f.value = def;
    f.step = step;
    f.fmt = fmt;
    return f;
}

Feature& Action(Model& m, Tab tab, const char* group, const char* id, const char* label, const char* hint, const char* button) {
    Feature& f = Add(m, tab, group, id, label, hint);
    f.kind = Kind::Action;
    f.actionLabel = button;
    return f;
}

Feature& Page(Model& m, Tab tab, const char* group, const char* id, const char* label, const char* hint, const char* page) {
    Feature& f = Action(m, tab, group, id, label, hint, "Open");
    f.page = page;
    return f;
}

Feature& Number(Model& m, Tab tab, const char* group, const char* id, const char* label, const char* hint, const char* box,
                const char* button) {
    Feature& f = Add(m, tab, group, id, label, hint);
    f.kind = Kind::Input;
    f.inputs = {""};
    f.inputHints = {box};
    f.digits = true;
    f.actionLabel = button;
    return f;
}

}

void BuildFeatures(Model& m) {
    m.features.clear();
    m.features.reserve(128);
    m.tabs = {Player, Combat, Business, World, Spawn, Esp, Tab::Settings};
    m.plainTabs = {Combat, Spawn, Esp};
    m.tabLabels = {{Player, "Player", ICON_HEART_PULSE}, {Combat, "Combat", ICON_CROSSHAIR}, {Business, "Business", ICON_WAREHOUSE},
                   {World, "World", ICON_GLOBE},         {Spawn, "Spawn", ICON_PACKAGE},     {Esp, "ESP", ICON_EYE}};

    Toggle(m, Player, "Health", "god_mode", "God mode", "You can't be hurt, knocked out, tased or killed");
    Toggle(m, Player, "Health", "unlimited_health", "Unlimited health", "Your health stays full and you can't die");
    Slider(m, Player, "Health", "health_level", "Keep health at", "How much health Unlimited health keeps you at", 10.0f, 100.0f, 100.0f,
           1.0f, "%.0f");
    Toggle(m, Player, "Health", "unlimited_stamina", "Unlimited stamina", "Your stamina never runs out");
    Slider(m, Player, "Health", "stamina_level", "Keep stamina at", "How much stamina Unlimited stamina keeps you at", 10.0f, 100.0f,
           100.0f, 1.0f, "%.0f%%");
    Action(m, Player, "Drugs", "clear_drugs", "Clear drug effects", "Removes every drug effect on you right away", "Clear");
    Toggle(m, Player, "Drugs", "endless_drugs", "Endless drug effects", "Drug effects on you never wear off until you turn this off");
    Toggle(m, Player, "Stealth", "invisible", "Invisibility", "Police and people can't see you, so they don't chase, report or react");
    Toggle(m, Player, "Stealth", "police_ignore", "Police ignore you", "The police never chase, search or arrest you");
    Action(m, Player, "Stealth", "clear_wanted", "Clear wanted level", "Stops a police chase and clears your crimes right away", "Clear");
    Toggle(m, Player, "Stealth", "pickpocket", "Always successful pickpocketing", "Every pickpocket attempt works");
    Action(m, Player, "Inventory", "clear_inventory", "Clear inventory",
           "Removes every item in your hotbar, also the one in your hand. Asks first, your cash stays", "Clear");
    Slider(m, Player, "Movement", "move_speed", "Move speed", "How fast you walk and run", 1.0f, 5.0f, 1.0f, 0.1f, "%.1fx");
    Slider(m, Player, "Movement", "jump_height", "Jump height", "How high you jump", 1.0f, 5.0f, 1.0f, 0.1f, "%.1fx");
    Toggle(m, Player, "Movement", "fly", "Fly", "Fly where you look with WASD, Space goes up, Ctrl goes down, Shift is faster");
    Toggle(m, Player, "Movement", "noclip", "Noclip", "Fly through walls and the ground, same keys as Fly");

    Toggle(m, Combat, "Guns", "infinite_ammo", "Infinite ammo", "Your gun never runs out of bullets");
    Toggle(m, Combat, "Guns", "no_recoil", "No recoil", "Your gun doesn't kick, and every shot goes where you aim");
    Toggle(m, Combat, "Silent aim", "silent_aim", "Silent aim",
           "Your shots hit the closest chosen target in front of you, within the gun's range and never through walls");
    Option(m, Combat, "Silent aim", "aim_police", "Police", "Silent aim hits police officers", true);
    Option(m, Combat, "Silent aim", "aim_benzies", "Benzies", "Silent aim hits Benzies gang members", true);
    Option(m, Combat, "Silent aim", "aim_dealers", "Dealers", "Silent aim hits dealers", false);
    Option(m, Combat, "Silent aim", "aim_customers", "Customers", "Silent aim hits customers", false);
    Option(m, Combat, "Silent aim", "aim_others", "Other people", "Silent aim hits everyone else", false);

    Number(m, Business, "Money", "add_cash", "Add cash", "Adds that much cash to your pocket", "Cash", "Add");
    Toggle(m, Business, "Money", "unlimited_cash", "Unlimited cash", "Your cash and bank money never go down when you pay");
    Toggle(m, Business, "Money", "free_stuff", "Everything for free", "Shops, deliveries, properties, cars and hiring cost nothing");
    Number(m, Business, "Rank", "add_xp", "Add XP", "Adds that much XP to your rank. In co-op everyone shares the rank", "XP", "Add");
    Toggle(m, Business, "Customers", "satisfy_customers", "Always satisfy customers",
           "Customers love every deal, and always say yes to your offers and to trying a sample");
    Toggle(m, Business, "Customers", "sure_deals", "Samples and counteroffers always work",
           "Every sample unlocks the customer and every counteroffer is accepted");
    Toggle(m, Business, "Production", "instant_grow", "Instant growing", "Plants and mushrooms are ready to harvest right away");
    Toggle(m, Business, "Production", "instant_mix", "Instant mixing and cooking",
           "Mixing, cooking, drying and worker packaging finish right away");
    Toggle(m, Business, "Production", "workers_247", "24/7 workers", "Your workers work day and night, never sleep and work even unpaid");
    Page(m, Business, "Base", "base_builds", "Base builds",
         "Every ready-made build and your own saved builds in one list. Pick one to build it in the property you stand in", "list_builds");
    Action(m, Business, "Base", "base_fill", "Fill everything",
           "Refills soil, water, seeds, station ingredients, packaging and wages in the property you stand in", "Fill");
    Action(m, Business, "Base", "base_undo", "Undo last build", "Removes what the last build placed and fires the workers it hired", "Undo");
    Toggle(m, Business, "Base", "base_alerts", "Refill alerts",
           "Tells you when a property with workers runs out of soil, ingredients, packaging or wage cash");
    Option(m, Business, "Build options", "base_hire", "Hire workers",
           "Builds hire workers up to the property's limit and give them their jobs", true);
    Option(m, Business, "Build options", "base_supplies", "Fill supplies",
           "Builds come with soil, water, seeds, ingredients, packaging and a week of wages", true);
    Option(m, Business, "Build options", "base_unlocked", "Only unlocked items",
           "Builds only use items your rank has unlocked. Turn off to use the best items", true);
    Action(m, Business, "Build editor", "build_editor", "Build editor",
           "Fly around with a free camera, place items yourself from a list, then build them all at once", "Open");
    Action(m, Business, "Build editor", "saved_builds", "Manage saved builds", "Rename or delete your own builds and saved areas", "Open");
    Action(m, Business, "Build editor", "save_area", "Save an area",
           "Saves the items, workers and routes around you, in a range you pick, as a build", "Open");

    Slider(m, World, "Time", "game_speed", "Game speed", "Makes the whole game faster or slower. Only when you play alone", 0.25f, 5.0f,
           1.0f, 0.05f, "%.2fx");
    Toggle(m, World, "Time", "freeze_time", "Freeze time", "The clock stops. You and everyone else still move");
    Slider(m, World, "Cars", "car_speed", "Car speed", "How fast your car drives", 1.0f, 5.0f, 1.0f, 0.1f, "%.1fx");
    Toggle(m, World, "Cars", "car_fly", "Car fly", "Your car flies: W and S move, A and D turn, Space goes up, Ctrl goes down, Shift is faster");
    Toggle(m, World, "Cars", "car_noflip", "Car can't flip", "Your car stays upright and turns back over if it rolls");
    Toggle(m, World, "Cars", "teleport_car", "Teleport with car",
           "When you teleport in a car, the car comes along and is put down where it fits");
    Page(m, World, "Cars", "bring_car", "Bring or spawn a car", "Pick one of your cars to bring it to you, or spawn a new one",
         "spawner");
    Page(m, World, "Map", "map", "Map", "See the whole map and teleport anywhere", "map");
    Page(m, World, "Map", "tp_customer", "Teleport to customer",
         "Every customer with their face, deals first. Pick one to go to them or to their deal spot", "list_customers");
    Action(m, World, "Map", "tp_deal", "Teleport to your next deal", "Takes you to the customer of your next deal", "Go");
    Toggle(m, World, "Casino", "casino_blackjack", "Always win blackjack", "Every blackjack round you play pays out as a win");
    Toggle(m, World, "Casino", "casino_bus", "Always win Ride the Bus", "Every answer you give in Ride the Bus is right");
    Toggle(m, World, "Casino", "casino_slots", "Always hit the jackpot", "Every slot machine spin lands on three sevens");

    Page(m, Spawn, "Items", "add_items", "Add items", "Every item in the game with pictures, also every product in a baggie, jar or brick",
         "add_items");
    Feature& quality = Slider(m, Spawn, "Items", "product_quality", "Product quality (1 Trash to 5 Heavenly)",
                              "Quality of the products you add: 1 Trash, 2 Poor, 3 Standard, 4 Premium, 5 Heavenly", 1.0f, 5.0f, 3.0f, 1.0f,
                              "%.0f");
    quality.counts = false;
    Page(m, Spawn, "Cars", "vehicle_spawner", "Cars", "Spawn a new car or bring one of yours to you", "spawner");
    Page(m, Spawn, "People", "people_spawner", "People",
         "Spawn police or Benzies next to you, or bring customers, dealers and anyone else to you", "creature_spawner");
    Action(m, Spawn, "Clean up", "remove_spawned", "Remove spawned", "Removes the police, Benzies and cars this menu spawned", "Remove");

    Toggle(m, Esp, "ESP", "esp", "ESP", "Shows people and cars through walls");
    Option(m, Esp, "ESP", "esp_box", "Boxes", "Draws a box around each one", true);
    Option(m, Esp, "ESP", "esp_name", "Names", "Shows the name", true);
    Option(m, Esp, "ESP", "esp_distance", "Distance", "Shows how far away it is", true);
    Option(m, Esp, "ESP", "esp_health", "Health bars", "Shows a health bar", true);
    Feature& range = Slider(m, Esp, "ESP", "esp_range", "Range", "How far ESP looks", 25.0f, 500.0f, 150.0f, 5.0f, "%.0f m");
    range.counts = false;
    Option(m, Esp, "Show", "esp_customers", "Customers", "People you can sell to", true);
    Option(m, Esp, "Show", "esp_active", "Waiting customers", "Customers waiting for a deal, in a brighter color", true);
    Option(m, Esp, "Show", "esp_police", "Police", "Police officers", true);
    Option(m, Esp, "Show", "esp_dealers", "Dealers", "Your dealers and other dealers", true);
    Option(m, Esp, "Show", "esp_benzies", "Benzies", "Benzies gang members", true);
    Option(m, Esp, "Show", "esp_workers", "Workers", "Your botanists, chemists, packagers and cleaners", false);
    Option(m, Esp, "Show", "esp_suppliers", "Suppliers", "People who sell you seeds and supplies", true);
    Option(m, Esp, "Show", "esp_others", "Other people", "Everyone else", false);
    Option(m, Esp, "Show", "esp_vehicles", "Cars", "Cars, yours in a different color", false);

    Option(m, Tab::Settings, "Safety", "ask_first", "Ask \"Are you sure?\"",
           "Asks before every teleport, base build, Fill everything, Undo last build, Remove spawned and building from the editor", true);
    Toggle(m, Tab::Settings, "Limits", "no_limits", "Remove spawn limits",
           "Lets you spawn more than 10 at once, 30 cars or 30 people. Too many can lag or crash the game");
    m.settingsCard = "Schedule I";

    m.mapDrawn = true;
    m.mapWords.chips = {"Cars", "Your places", "For sale", "Buildings"};
    m.mapWords.search = "Search places";

    m.gameName = "Schedule I";
    m.duplicateButton = false;
    m.itemNote = false;
    m.peopleIcon = ICON_USERS;
    m.itemIds = false;
    m.keyOpen = ImGuiKey_RightShift;
    m.keyUnload = ImGuiKey_End;
}

}
