#include "core/mcbe_features.h"
#include "core/mcbe_mobs.h"
#include "core/mcbe_schematics.h"
#include "imgui.h"
#include "ui/icons.h"
#include <algorithm>
#include <iterator>
#include <utility>

namespace mcbe {

using core::Feature;
using core::Kind;
using core::Model;
using core::Tab;

namespace {

const Tab Combat = Tab::Survival;
const Tab Movement = Tab::Biomods;
const Tab Visuals = Tab::Crafting;
const Tab World = Tab::World;
const Tab Building = Tab::BaseHub;
const Tab Spawner = Tab::Spawner;
const Tab Hidden = Tab::Legit;

const char* const kOwnWorld[] = {
    "nuker", "nuker_range", "infinite_reach", "worldedit", "we_corner1",
    "we_corner2", "we_fill", "we_replace", "we_copy", "we_paste",
    "we_undo", "brush", "brush_size", "brush_rate", "brush_pick", "brush_undo", "brush_undo_all", "brush_shape", "brush_mode", "brush_block", "brush_use_held", "we_fill_held", "we_walls", "we_hollow", "we_clear",
    "we_pick", "schematic_paste", "gamemode_survival",
    "gamemode_creative", "gamemode_adventure", "gamemode_spectator", "add_items", "spawn_items",
    "item_duper", "spawn_mobs", "goto_overworld", "goto_nether", "goto_end",
    "goto_village", "goto_mansion", "goto_stronghold", "goto_monument", "goto_ancient_city",
    "goto_trial_chambers", "goto_fortress", "goto_bastion", "goto_end_city", "goto_back", "timer", "timer_speed", "nofall",
    "velocity", "velocity_knockback", "teleport_click", "airplace", "fastbreak", "fastbreak_speed", "instabreak", "worldedit", "cheststealer",
    "autoarmor"};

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

Feature& Slider(Model& m, Tab tab, const char* group, const char* id, const char* label, const char* hint, float mn, float mx, float def,
                float step, const char* fmt, bool counts = false) {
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
                bool counts = true) {
    Feature& f = Add(m, tab, group, id, label, hint);
    f.kind = Kind::Action;
    f.actionLabel = button;
    f.counts = counts;
    return f;
}

Feature& Input(Model& m, Tab tab, const char* group, const char* id, const char* label, const char* hint,
               std::initializer_list<const char*> boxes, const char* button, bool counts = false) {
    Feature& f = Add(m, tab, group, id, label, hint);
    f.kind = Kind::Input;
    for (const char* b : boxes) {
        f.inputs.push_back("");
        f.inputHints.push_back(b);
    }
    f.actionLabel = button;
    f.counts = counts;
    return f;
}

}

bool OwnWorldOnly(const std::string& id) {
    return std::any_of(std::begin(kOwnWorld), std::end(kOwnWorld), [&](const char* a) { return id == a; });
}

void BuildFeatures(Model& m) {
    m.features.clear();
    m.features.reserve(256);
    m.keepMods = false;
    m.tabs = {Combat, Movement, Visuals, World, Building, Spawner, Tab::Settings};
    m.plainTabs = {Building, Spawner};
    m.tabLabels = {{Combat, "Combat", ICON_CROSSHAIR},
                   {Movement, "Movement", ICON_ZAP},
                   {Visuals, "Visuals", ICON_EYE},
                   {World, "World", ICON_GLOBE},
                   {Building, "Building", ICON_HAMMER},
                   {Spawner, "Spawner", ICON_PACKAGE}};

    Toggle(m, Combat, "Aura", "killaura", "Killaura", "Turns you to the nearest target and hits it for you");
    Slider(m, Combat, "Aura", "killaura_range", "Killaura range", "", 3.0f, 6.0f, 4.0f, 0.1f, "%.1f blocks");
    Slider(m, Combat, "Aura", "killaura_speed", "Killaura hits per second", "", 1.0f, 20.0f, 10.0f, 1.0f, "%.0f");
    Toggle(m, Combat, "Aim", "triggerbot", "TriggerBot", "Hits as soon as your crosshair is on a target");
    Slider(m, Combat, "Aim", "triggerbot_speed", "TriggerBot hits per second", "", 1.0f, 20.0f, 12.0f, 1.0f, "%.0f");
    Toggle(m, Combat, "Aim", "aimassist", "AimAssist", "Turns your aim onto the target closest to your crosshair, and onto the mob you just hit");
    Slider(m, Combat, "Aim", "aimassist_strength", "AimAssist strength", "Higher turns faster. 10 locks right on", 1.0f, 10.0f, 5.0f, 1.0f, "%.0f");
    Toggle(m, Combat, "Aim", "autoclicker", "AutoClicker", "Clicks for you while you hold the attack button (not while mining)");
    Slider(m, Combat, "Aim", "autoclicker_cps", "Clicks per second", "", 5.0f, 20.0f, 12.0f, 1.0f, "%.0f");
    Option(m, Combat, "Targets", "target_players", "Target players", "Killaura, TriggerBot and AimAssist go for players");
    Option(m, Combat, "Targets", "target_monsters", "Target hostile mobs", "Zombies, skeletons, creepers, spiders and the like");
    Option(m, Combat, "Targets", "target_animals", "Target animals", "Cows, pigs, sheep, chickens and other friendly mobs").on = false;
    Option(m, Combat, "Targets", "target_skip_team", "Skip teammates", "Never goes for players on your team");
    Toggle(m, Combat, "Hits", "reach", "Reach", "Hit players and mobs from further away");
    Slider(m, Combat, "Hits", "reach_distance", "Reach distance", "", 3.0f, 6.0f, 4.0f, 0.1f, "%.1f blocks");
    Toggle(m, Combat, "Hits", "hitbox", "Hitbox", "Makes players and mobs bigger to hit, so you miss less");
    Slider(m, Combat, "Hits", "hitbox_size", "Hitbox size", "", 1.0f, 3.0f, 1.5f, 0.1f, "%.1fx");
    Option(m, Combat, "Hits", "hitbox_show", "Show hitboxes", "Draws the bigger hitbox around players and mobs while Hitbox is on");
    Toggle(m, Combat, "Hits", "criticals", "Criticals", "Hops for you when you hit, so the hit lands as a critical");
    Option(m, Combat, "Hits", "criticals_low", "Low hop", "A tiny hop you barely see instead of a full jump. In your own world; on servers it stays a full jump").on = false;
    Toggle(m, Combat, "Defense", "velocity", "Velocity", "You take less or no knockback when you get hit (your own world)");
    Slider(m, Combat, "Defense", "velocity_knockback", "Knockback left", "", 0.0f, 100.0f, 0.0f, 5.0f, "%.0f%%");
    Toggle(m, Combat, "Defense", "autoarmor", "AutoArmor", "Puts on the best armor from your inventory by itself");

    Toggle(m, Movement, "Flying", "fly", "Fly", "Fly freely, like in creative mode");
    Slider(m, Movement, "Flying", "fly_speed", "Fly speed", "", 0.5f, 10.0f, 1.0f, 0.1f, "%.1fx");
    Toggle(m, Movement, "Flying", "glide", "Glide", "Fall slowly, like with a parachute");
    Toggle(m, Movement, "Speed", "speed", "Speed", "Move much faster on the ground and in the air");
    Slider(m, Movement, "Speed", "speed_amount", "Speed amount", "", 1.0f, 5.0f, 1.5f, 0.1f, "%.1fx");
    Slider(m, Movement, "Speed", "walk_speed", "Walk speed", "How fast you walk", 1.0f, 10.0f, 1.0f, 0.1f, "%.1fx", true);
    Slider(m, Movement, "Speed", "sprint_speed", "Sprint speed", "How fast you sprint", 1.0f, 10.0f, 1.0f, 0.1f, "%.1fx", true);
    Toggle(m, Movement, "Speed", "autosprint", "AutoSprint", "Always sprint when you walk forward");
    Toggle(m, Movement, "Speed", "timer", "Game speed", "Speeds up the whole game: you, mobs, crops and the day");
    Slider(m, Movement, "Speed", "timer_speed", "Game speed amount", "", 0.5f, 5.0f, 1.5f, 0.1f, "%.1fx");
    Toggle(m, Movement, "Jumping", "airjump", "AirJump", "Jump again in mid-air, as often as you want");
    Toggle(m, Movement, "Jumping", "highjump", "HighJump", "Jump much higher");
    Slider(m, Movement, "Jumping", "jump_height", "Jump height", "", 1.0f, 10.0f, 2.0f, 0.5f, "%.1fx");
    Toggle(m, Movement, "Jumping", "step", "Step", "Walk straight up blocks without jumping");
    Slider(m, Movement, "Jumping", "step_height", "Step height", "How many blocks high you can step up", 1.0f, 5.0f, 1.0f, 1.0f, "%.0f");
    Toggle(m, Movement, "Through things", "jesus", "Jesus", "Walk on water and lava");
    Toggle(m, Movement, "Through things", "phase", "Phase", "Walk through walls while the floor still holds you");
    Toggle(m, Movement, "Through things", "noclip", "NoClip", "Walk and fly through every block");
    Toggle(m, Movement, "Through things", "blink", "Blink",
           "Others don't see you move while it's on. Turn it off and you show up where you are. Lets go by itself after 3 seconds")
        .keep = false;
    Toggle(m, Movement, "Through things", "nofall", "NoFall", "No fall damage");
    Toggle(m, Movement, "Through things", "inventory_move", "InventoryMove", "Walk around while your inventory or a chest is open");

    Toggle(m, Visuals, "ESP", "esp", "ESP", "Shows players and mobs through walls with a box around them");
    Slider(m, Visuals, "ESP", "esp_range", "ESP range", "", 16.0f, 256.0f, 128.0f, 8.0f, "%.0f blocks");
    Action(m, Visuals, "ESP", "esp_pick", "ESP list", "Pick exactly which players, mobs and items ESP shows", "Open", false).page = "pick_esp";
    Option(m, Visuals, "ESP", "esp_health", "Health bars", "A bar next to each box that shows how much health is left");
    Option(m, Visuals, "ESP", "esp_distance", "Distance", "How far away each one is, under the box");
    Toggle(m, Visuals, "Players", "tracers", "Tracers", "Draws a line from you to every player and mob ESP shows");
    Toggle(m, Visuals, "Players", "nametags", "Nametags", "Big name tags over players with their distance, health and what they hold, also through walls");
    Toggle(m, Visuals, "Storage ESP", "storage_esp", "StorageESP", "Shows chests and other storage through walls");
    Slider(m, Visuals, "Storage ESP", "storage_range", "Storage ESP range", "", 16.0f, 256.0f, 64.0f, 8.0f, "%.0f blocks");
    Action(m, Visuals, "Storage ESP", "storage_pick", "Storage list", "Pick which kinds of storage StorageESP shows", "Open", false).page = "pick_storage";
    Option(m, Hidden, "pick_storage", "storage_chests", "Chests", "Orange box, trapped chests red");
    Option(m, Hidden, "pick_storage", "storage_ender", "Ender chests", "Purple box");
    Option(m, Hidden, "pick_storage", "storage_barrels", "Barrels", "Brown box");
    Option(m, Hidden, "pick_storage", "storage_shulkers", "Shulker boxes", "Pink box, every color of shulker");
    Option(m, Hidden, "pick_storage", "storage_furnaces", "Furnaces", "Gray box, also smokers and blast furnaces");
    Option(m, Hidden, "pick_storage", "storage_hoppers", "Hoppers, droppers and dispensers", "Dark gray box");
    Option(m, Hidden, "pick_storage", "storage_brewing", "Brewing stands", "Yellow box");
    Option(m, Hidden, "pick_storage", "storage_minecarts", "Minecarts with a chest or hopper", "Light orange box");
    Option(m, Hidden, "pick_storage", "storage_spawners", "Mob spawners", "Cyan box");
    Toggle(m, Visuals, "World", "xray", "XRay", "See ores through stone and dirt");
    Option(m, Visuals, "World", "xray_see", "See through blocks", "Hides stone, dirt and the rest so only your ores show").on = false;
    Action(m, Visuals, "World", "xray_pick", "XRay ores", "Choose which ores XRay shows", "Open", false).page = "pick_xray";
    const char* const ores[][3] = {{"xray_coal", "Coal", "Overworld"},          {"xray_copper", "Copper", "Overworld"},
                                   {"xray_iron", "Iron", "Overworld"},          {"xray_gold", "Gold", "Overworld"},
                                   {"xray_redstone", "Redstone", "Overworld"},  {"xray_lapis", "Lapis lazuli", "Overworld"},
                                   {"xray_diamond", "Diamond", "Overworld"},    {"xray_emerald", "Emerald", "Overworld"},
                                   {"xray_quartz", "Nether quartz", "Nether"},  {"xray_nether_gold", "Nether gold", "Nether"},
                                   {"xray_debris", "Ancient debris", "Nether"}, {"xray_other", "Other ores", "Other"}};
    for (const auto& o : ores) Option(m, Hidden, "pick_xray", o[0], o[1], o[2]);
    Slider(m, Visuals, "World", "xray_dim", "Darken the world", "Makes everything but the ores darker so they stand out more. 0 is off", 0.0f, 90.0f, 0.0f, 5.0f, "%.0f%%");
    Slider(m, Visuals, "World", "xray_range", "XRay range", "", 8.0f, 64.0f, 32.0f, 4.0f, "%.0f blocks");
    Toggle(m, Visuals, "World", "fullbright", "Fullbright", "Everything is fully lit, also caves and the night");
    Slider(m, Visuals, "World", "fullbright_amount", "Brightness", "", 10.0f, 100.0f, 100.0f, 5.0f, "%.0f%%");
    Toggle(m, Visuals, "World", "noparticles", "NoParticles", "Removes the particles you pick, like smoke, explosions and rain splashes");
    Action(m, Visuals, "World", "noparticles_pick", "Particle list", "Pick which particles are removed", "Open", false).page = "pick_particles";
    const char* const parts[][3] = {{"np_explosions", "Explosions", "TNT, creepers and fireballs"},
                                    {"np_potions", "Potion effects", "Swirls from potions and effects"},
                                    {"np_smoke", "Smoke", "Also campfire smoke"},
                                    {"np_fire", "Fire and flames", "Torches, candles and soul fire"},
                                    {"np_drips", "Drips", "Water and lava dripping from blocks"},
                                    {"np_rain", "Rain, bubbles and splashes", "Rain drops, bubbles and water splashes"},
                                    {"np_blocks", "Block bits and dust", "When blocks break or crumble"},
                                    {"np_hits", "Hits", "Critical hits, damage and sweeps"},
                                    {"np_magic", "Magic", "Enchanting, portals, totems and sculk"},
                                    {"np_mood", "Hearts, notes and villagers", "Love hearts, note blocks and villager moods"},
                                    {"np_nature", "Snow, ash and leaves", "Falling leaves, spores, snow and ash"},
                                    {"np_other", "Everything else", "Particles that fit nowhere above"}};
    for (const auto& pp : parts) Option(m, Hidden, "pick_particles", pp[0], pp[1], pp[2]);
    Toggle(m, Visuals, "World", "nofog", "NoFog", "No fog, also in water, lava and the Nether");
    Toggle(m, Visuals, "World", "chunkborders", "ChunkBorders", "Shows the edges of the chunk you are in");
    Toggle(m, Visuals, "Camera", "freecam", "Freecam", "Fly the camera around while your character stays where it is");
    Slider(m, Visuals, "Camera", "freecam_speed", "Freecam speed", "", 0.5f, 10.0f, 1.0f, 0.1f, "%.1fx");
    Toggle(m, Visuals, "Camera", "zoom", "Zoom", "Zooms the view in, like a spyglass");
    Slider(m, Visuals, "Camera", "zoom_amount", "Zoom amount", "", 1.0f, 10.0f, 4.0f, 0.5f, "%.1fx");
    Option(m, Visuals, "Camera", "zoom_wheel", "Mouse wheel zooms", "While Zoom is on, the mouse wheel changes the zoom instead of your hotbar slot");
    Toggle(m, Visuals, "Camera", "nohurtcam", "NoHurtCam", "The screen doesn't shake when you get hurt");
    Toggle(m, Visuals, "Performance", "performance", "Performance mode", "More FPS: the game loads fewer chunks, and no particles or clouds");
    Slider(m, Visuals, "Performance", "performance_chunks", "Render distance", "How far you see while Performance mode is on. Lower gives more FPS", 4.0f, 32.0f, 10.0f, 1.0f, "%.0f chunks");

    Toggle(m, World, "Placing", "scaffold", "Scaffold", "Always puts blocks under you, also while you sprint, turn or jump. Jump on the spot to build up");
    Toggle(m, World, "Placing", "airplace", "AirPlace", "Hold your place button to place blocks in mid-air. The blue outline shows where the block goes");
    Toggle(m, World, "Placing", "fastplace", "FastPlace", "Hold your place button to place blocks very fast");
    Toggle(m, World, "Breaking", "fastbreak", "FastBreak", "Break blocks faster");
    Slider(m, World, "Breaking", "fastbreak_speed", "FastBreak speed", "", 1.0f, 5.0f, 1.5f, 0.1f, "%.1fx");
    Toggle(m, World, "Breaking", "instabreak", "InstaBreak", "Break any block with one hit");
    Toggle(m, World, "Breaking", "nuker", "Nuker", "Clears every block around you, but not the floor you stand on. The blocks drop nothing, so it doesn't lag");
    Slider(m, World, "Breaking", "nuker_range", "Nuker range", "How many blocks around you are broken", 1.0f, 6.0f, 3.0f, 1.0f, "%.0f");
    Toggle(m, World, "Breaking", "infinite_reach", "InfiniteReach", "Break and place blocks far away with your own break and place buttons");
    Option(m, World, "Breaking", "infinite_reach_show", "Show the far block", "Outlines the far block you look at");
    Toggle(m, World, "Breaking", "autotool", "AutoTool", "Picks the best tool in your hotbar for the block you break, and your best sword when you hit a mob or player");
    Toggle(m, World, "Inventory", "cheststealer", "ChestStealer", "Takes everything out of a chest as soon as you open it");
    Toggle(m, World, "Chat", "chat_spammer", "Chat spammer",
           "Sends your message in chat again and again. Stops by itself when the server warns or mutes you")
        .keep = false;
    Input(m, World, "Chat", "chat_message", "Message", "What Chat spammer sends", {"Message"}, "Set");
    Slider(m, World, "Chat", "chat_delay", "Time between messages", "", 3.0f, 60.0f, 5.0f, 1.0f, "%.0f s");

    Action(m, Building, "Building", "schematics", "Schematics",
           "Ready-made houses, farms and more as a see-through ghost. Put it down, then build it with your own blocks, also in Survival and on servers. The list on screen shows what is left",
           "Open").page = "set_schematics";
    Action(m, Building, "Building", "we_tools", "WorldEdit", "Mark a box with two corners, then fill, replace, clear, copy or paste everything in it", "Open").page =
        "set_worldedit";
    Action(m, Building, "Building", "brush_tools", "BrushTool", "Hold your place button or right click to paint blocks where you look. Pick the block, shape, mode and size inside", "Open").page =
        "set_brush";

    Action(m, Hidden, "set_worldedit|1. Mark the box", "we_corner1", "Corner 1", "Look at a block and press Set", "Set", false);
    Action(m, Hidden, "set_worldedit|1. Mark the box", "we_corner2", "Corner 2", "Look at the opposite corner and press Set", "Set", false);
    Option(m, Hidden, "set_worldedit|1. Mark the box", "worldedit", "Show the box", "Shows the box between your two corners");
    Action(m, Hidden, "set_worldedit|2. Change the box", "we_pick", "Fill from a list", "Fill the box with any block, air too", "Open", false).page = "list_worldedit";
    Action(m, Hidden, "set_worldedit|2. Change the box", "we_fill_held", "Fill", "Hold a block: the whole box becomes it", "Fill", false);
    Action(m, Hidden, "set_worldedit|2. Change the box", "we_clear", "Clear", "Removes every block in the box", "Clear", false);
    Action(m, Hidden, "set_worldedit|2. Change the box", "we_walls", "Walls", "Four side walls with the block you hold", "Build", false);
    Action(m, Hidden, "set_worldedit|2. Change the box", "we_hollow", "Hollow box", "Walls, floor and roof, empty inside", "Build", false);
    Input(m, Hidden, "set_worldedit|2. Change the box", "we_replace", "Replace", "Swaps blocks. Empty With uses the block you hold", {"Replace", "With"}, "Replace");
    Input(m, Hidden, "set_worldedit|2. Change the box", "we_fill", "Fill with a typed block", "Type a block name, like stone or glass", {"Block"}, "Fill");
    Action(m, Hidden, "set_worldedit|3. Copy and paste", "we_copy", "Copy", "Copies everything in the box", "Copy", false);
    Action(m, Hidden, "set_worldedit|3. Copy and paste", "we_paste", "Paste", "Pastes the copy on the block you look at", "Paste", false);
    Action(m, Hidden, "set_worldedit|3. Copy and paste", "we_undo", "Undo", "Takes back the last WorldEdit change", "Undo", false);

    Toggle(m, Hidden, "set_brush|Brush", "brush", "Brush on", "Hold your place button to paint where you look");
    Action(m, Hidden, "set_brush|Brush", "brush_shape", "Shape", "Press for the next shape", "Ball", false);
    Action(m, Hidden, "set_brush|Brush", "brush_mode", "Mode", "Press for the next one", "Paint", false);
    Slider(m, Hidden, "set_brush|Brush", "brush_size", "Brush size", "How many blocks wide the shape is", 1.0f, 15.0f, 3.0f, 1.0f, "%.0f");
    Slider(m, Hidden, "set_brush|Brush", "brush_rate", "Paint speed", "How many times a second the brush paints while you hold the button", 2.0f, 20.0f, 8.0f, 1.0f, "%.0f");
    Action(m, Hidden, "set_brush|Brush", "brush_undo", "Undo brush", "Takes back your last stroke, one by one", "Undo", false);
    Action(m, Hidden, "set_brush|Brush", "brush_undo_all", "Undo all", "Takes back everything you painted", "Undo all", false);
    Action(m, Hidden, "set_brush|Block", "brush_pick", "Pick a block", "Every block with its picture, air too", "Open", false).page = "list_brush";
    Option(m, Hidden, "set_brush|Block", "brush_use_held", "Use the block I hold", "Off paints with the block you picked");
    Input(m, Hidden, "set_brush|Block", "brush_block", "Type a block", "Like stone or air", {"Block"}, "Set");

    Action(m, Hidden, "set_schematics|1. Pick a build", "schematic_pick", "All builds", "Every build with a picture, its size and what it is", "Open", false).page =
        "list_schematics";
    Action(m, Hidden, "set_schematics|1. Pick a build", "schematic_folder", "My builds folder", "Put your own .mcstructure files here", "Open", false);
    Action(m, Hidden, "set_schematics|1. Pick a build", "schematic_reload", "Load my builds", "Press this after you add files. They show under My builds", "Load", false);
    Action(m, Hidden, "set_schematics|2. Put it down", "schematic_lock", "Place the ghost", "The ghost follows where you look until you put it down", "Put it here", false);
    Action(m, Hidden, "set_schematics|2. Put it down", "schematic_rotate", "Rotate", "Turns the build a quarter turn", "Turn", false);
    Action(m, Hidden, "set_schematics|2. Put it down", "schematic_mirror", "Mirror", "Flips the build, so left becomes right", "Flip", false);
    Action(m, Hidden, "set_schematics|2. Put it down", "schematic_back", "Put it back", "Brings back the last ghost you put down, in the same place, after you closed the game or left the world",
           "Bring back", false);
    Action(m, Hidden, "set_schematics|2. Put it down", "schematic_clear", "Hide the ghost", "Hides the see-through build", "Hide", false);
    Action(m, Hidden, "set_schematics|Move it one block", "schematic_up", "Up", "", "Move", false);
    Action(m, Hidden, "set_schematics|Move it one block", "schematic_down", "Down", "", "Move", false);
    Action(m, Hidden, "set_schematics|Move it one block", "schematic_away", "Away from me", "", "Move", false);
    Action(m, Hidden, "set_schematics|Move it one block", "schematic_closer", "Closer to me", "", "Move", false);
    Action(m, Hidden, "set_schematics|Move it one block", "schematic_left", "Left", "", "Move", false);
    Action(m, Hidden, "set_schematics|Move it one block", "schematic_right", "Right", "", "Move", false);
    Toggle(m, Hidden, "set_schematics|3. Build it", "schematic_easy", "Easy place",
           "Hold your place button on a ghost block and the right block goes there, out of your own items. Middle click picks that block in your hotbar");
    Toggle(m, Hidden, "set_schematics|3. Build it", "schematic_auto", "Auto build",
           "Walk near the ghost and it places the missing blocks around you, out of your own items. On servers the blocks have to be in your hotbar, and you turn yourself for stairs and chests");
    Slider(m, Hidden, "set_schematics|3. Build it", "schematic_speed", "Auto build speed", "Blocks a second. On servers it never goes above 6", 1.0f, 20.0f, 6.0f, 1.0f, "%.0f");
    Action(m, Hidden, "set_schematics|3. Build it", "schematic_paste", "Paste instantly", "Builds everything at once without using your items. WorldEdit Undo takes it back", "Build", false);
    Option(m, Hidden, "set_schematics|4. See what is left", "schematic_hud", "List on screen", "Shows how far you are and which blocks you still need");
    Option(m, Hidden, "set_schematics|4. See what is left", "schematic_check", "Show mistakes", "Red is the wrong block, orange faces the wrong way, pink is in the way");
    Option(m, Hidden, "set_schematics|4. See what is left", "schematic_step", "Layer by layer", "Only shows the layer you are working on. The next one comes when it is done").on = false;
    Slider(m, Hidden, "set_schematics|4. See what is left", "schematic_layer", "Show one layer", "0 shows every layer, 1 only the bottom one, and so on", 0.0f, 128.0f, 0.0f, 1.0f, "%.0f");
    Slider(m, Hidden, "set_schematics|4. See what is left", "schematic_opacity", "Ghost opacity", "How see-through the ghost is", 10.0f, 100.0f, 50.0f, 5.0f, "%.0f%%");
    Action(m, Hidden, "set_schematics|Save your own build", "schem_corner1", "Corner 1", "Look at a block and press Set", "Set", false);
    Action(m, Hidden, "set_schematics|Save your own build", "schem_corner2", "Corner 2", "Look at the opposite corner and press Set", "Set", false);
    Input(m, Hidden, "set_schematics|Save your own build", "schematic_save", "Save the box", "Saves everything between the two corners under My builds", {"Name"}, "Save");

    Action(m, Spawner, "Gamemode", "gamemode_survival", "Survival", "Switch gamemode without turning on cheats, so achievements stay on", "Apply");
    Action(m, Spawner, "Gamemode", "gamemode_creative", "Creative", "", "Apply", false);
    Action(m, Spawner, "Gamemode", "gamemode_adventure", "Adventure", "", "Apply", false);
    Action(m, Spawner, "Gamemode", "gamemode_spectator", "Spectator", "", "Apply", false);
    Action(m, Spawner, "Items", "add_items", "Add items", "Put any item in your inventory", "Open");
    Action(m, Spawner, "Items", "spawn_items", "Spawn items", "Drop any item in front of you", "Open");
    Action(m, Spawner, "Items", "item_duper", "ItemDuper", "Copies the stack you hold into a free slot in your inventory", "Apply");
    Action(m, Spawner, "Mobs", "spawn_mobs", "Spawn mobs", "Spawn any mob in front of you", "Open");
    Toggle(m, Spawner, "Teleport", "teleport_click", "Teleport click", "Press the middle mouse button to teleport onto the block you look at");
    Action(m, Spawner, "Go to", "goto", "Go to", "One click takes you to another dimension or the nearest village, stronghold and more", "Open", false).page = "set_goto";
    Action(m, Hidden, "set_goto|Go back", "goto_back", "Go back", "Takes you back to where you were before the last Go to. Press again to return", "Back", false);
    Action(m, Hidden, "set_goto|Dimensions", "goto_overworld", "Overworld", "Takes you there with one click, on safe ground", "Go");
    Action(m, Hidden, "set_goto|Dimensions", "goto_nether", "Nether", "", "Go", false);
    Action(m, Hidden, "set_goto|Dimensions", "goto_end", "The End", "", "Go", false);
    Action(m, Hidden, "set_goto|Nearest place", "goto_village", "Nearest village", "", "Go", false);
    Action(m, Hidden, "set_goto|Nearest place", "goto_mansion", "Nearest woodland mansion", "", "Go", false);
    Action(m, Hidden, "set_goto|Nearest place", "goto_stronghold", "Nearest stronghold", "", "Go", false);
    Action(m, Hidden, "set_goto|Nearest place", "goto_monument", "Nearest ocean monument", "", "Go", false);
    Action(m, Hidden, "set_goto|Nearest place", "goto_ancient_city", "Nearest ancient city", "", "Go", false);
    Action(m, Hidden, "set_goto|Nearest place", "goto_trial_chambers", "Nearest trial chambers", "", "Go", false);
    Action(m, Hidden, "set_goto|Nearest place", "goto_fortress", "Nearest Nether fortress", "", "Go", false);
    Action(m, Hidden, "set_goto|Nearest place", "goto_bastion", "Nearest bastion", "", "Go", false);
    Action(m, Hidden, "set_goto|Nearest place", "goto_end_city", "Nearest End city", "", "Go", false);

    m.pickTab = Hidden;
    for (Feature& f : m.features)
        if (f.tab == Hidden) f.available = true;
    for (const mobs::Pick& p : mobs::kPicks) {
        std::string first = p.ids;
        first = first.substr(0, first.find('|'));
        Feature f;
        f.tab = Tab::Legit;
        f.group = "pick_esp";
        f.id = "esp_m_" + (first.empty() ? std::string("other") : first);
        f.label = p.name;
        f.hint = mobs::GroupName(p.group);
        f.counts = false;
        f.on = p.group != mobs::Items;
        f.available = true;
        m.features.push_back(std::move(f));
    }

    const std::pair<const char*, const char*> pages[] = {{"add_items", "add_items"}, {"spawn_items", "item_spawner"}, {"spawn_mobs", "mob_spawner"}};
    for (const auto& [id, page] : pages)
        if (Feature* f = m.find(id)) f->page = page;

    m.gameName = "Minecraft: Bedrock Edition";
    m.keyOpen = ImGuiKey_RightShift;
    m.keyUnload = ImGuiKey_End;
}

}
