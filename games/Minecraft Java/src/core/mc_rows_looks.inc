void LookRows(Model& m) {
    Toggle(m, Render, "ESP", "playeresp", "Player ESP", "Shows boxes around players and mannequins near you, also through walls");
    Toggle(m, Render, "ESP", "mobesp", "Mob ESP", "Shows boxes around mobs near you, also through walls. Monsters are red, other mobs green");
    Toggle(m, Render, "ESP", "itemesp", "Item ESP", "Shows boxes around dropped items near you, also through walls");
    Toggle(m, Render, "ESP", "chestesp", "Chest ESP",
           "Shows chests, trapped chests, ender chests, barrels and shulker boxes near you, also through walls");
    OwnToggle(m, Render, "ESP", "find_portals", "Portal ESP", "Highlights nearby portals, also through walls");
    Toggle(m, Render, "ESP", "barrieresp", "Barrier ESP", "Shows the invisible barrier blocks near you");
    Toggle(m, Render, "ESP", "mobspawnesp", "Mob spawn ESP",
           "Marks the dark spots near you where monsters can spawn. Red means they can spawn now, yellow only at night");
    Toggle(m, Render, "ESP", "openwateresp", "Open water ESP",
           "Shows the area around your fishing bobber. Green means open water, so you can also catch treasure");
    Toggle(m, Render, "ESP", "prophuntesp", "Prophunt ESP", "Shows fake blocks that are really entities standing still, like in Prop hunt games");
    Toggle(m, Render, "ESP", "truesight", "True sight", "Shows boxes around invisible players and mobs");
    Toggle(m, Render, "ESP", "radar", "Radar", "Shows a small map with dots for the players, mobs and items around you");
    Toggle(m, Render, "ESP", "healthtags", "Health tags", "Shows the health of each player above their head");
    Toggle(m, Render, "ESP", "nametags", "Name tags", "Shows a big name label above each player that you can read from far away");
    Toggle(m, Render, "ESP", "trajectories", "Trajectories",
           "Shows where your arrow, trident, snowball, egg, ender pearl, potion or fishing hook will fly and land");
    ModPage(m, Render, "ESP", "m_esp", "ESP settings", "Range, lines, filled boxes, radar and name tag size");
    Toggle(m, Render, "Find", "xray", "X-ray", "Shows the ores near you through the ground. Pick which ores in Find settings");
    OwnToggle(m, Render, "Find", "find_search", "Search", "Highlights the block you pick, also through walls");
    OwnAction(m, Render, "Find", "find_settings", "Search settings", "Pick the block to find, how far to look and how many to show", "Open")
        .page = "set_find";
    OwnToggle(m, Render, "Find", "find_caves", "Cave finder", "Highlights the air inside caves, so you can see caves through the ground");
    Toggle(m, Render, "Find", "basefinder", "Base finder",
           "Marks chunks with lots of man-made blocks, like furnaces, beds and redstone. Villages can show up too");
    Toggle(m, Render, "Find", "newchunks", "New chunks",
           "Marks chunks that were made for the first time just now, found from flowing water and lava. Shown as flat red squares");
    Toggle(m, Render, "Find", "logoffspot", "Logoff spot", "Marks the spot where a player near you left the game");
    Toggle(m, Render, "Find", "strongholdfinder", "Stronghold finder",
           "Throw an eye of ender, walk to the side and throw another. Shows where the stronghold is");
    ModPage(m, Render, "Find", "m_find", "Find settings", "Which ores X-ray shows, base size, new chunk height and more");
    Toggle(m, Render, "Camera", "freecam", "Freecam",
           "Fly the camera around while your character stays in place. You can't hit or use items while it is on");
    Toggle(m, Render, "Camera", "cameradistance", "Camera distance", "Sets how far the camera is from you in third person (F5)");
    Toggle(m, Render, "Camera", "cameranoclip", "Camera no-clip", "In third person (F5) the camera goes through walls instead of moving closer");
    Toggle(m, Render, "Camera", "remoteview", "Remote view",
           "See through the eyes of another player near you. Pick a name in Camera settings, or leave it empty for the closest one");
    Toggle(m, Render, "Camera", "nohurtcam", "No hurtcam", "Stops the screen from tilting when you get hurt");
    Toggle(m, Render, "Camera", "antiwobble", "Anti wobble", "Stops the screen from wobbling from nausea and nether portals");
    ModPage(m, Render, "Camera", "m_camera", "Camera settings", "Freecam speed, camera distance and who Remote view watches");
    Toggle(m, Render, "Screen", "fullbright", "Fullbright", "Makes everything bright, so you can see in the dark");
    Toggle(m, Render, "Screen", "antiblind", "Anti blind", "Removes blindness and darkness from you");
    Toggle(m, Render, "Screen", "nofog", "No fog", "Removes all fog, also in water and lava");
    Toggle(m, Render, "Screen", "noweather", "No weather",
           "Clears rain and thunder on your screen. You can also pick a fixed time of day. Only you see this");
    Toggle(m, Render, "Screen", "nooverlay", "No overlay", "Removes the water and powder snow overlays, and the thick fog in lava and powder snow");
    Toggle(m, Render, "Screen", "nofireoverlay", "No fire overlay", "Removes the flames on your screen when you are on fire");
    Toggle(m, Render, "Screen", "nopumpkin", "No pumpkin", "Removes the pumpkin overlay when you wear a carved pumpkin");
    Toggle(m, Render, "Screen", "noshieldoverlay", "No shield overlay", "Lowers your shield so it covers less of your screen");
    Toggle(m, Render, "Screen", "novignette", "No vignette", "Removes the dark edges of the screen");
    Toggle(m, Render, "Screen", "nobackground", "No inventory background", "Removes the dark tint behind your inventory, chests and other storage");
    Toggle(m, Render, "Screen", "particleremover", "Particle remover", "Removes all particles for a cleaner view and more FPS");
    Toggle(m, Render, "Screen", "tnttimer", "TNT timer", "Shows how many seconds are left above lit TNT");
    Toggle(m, Render, "Screen", "overlay", "Mining overlay",
           "Shows a growing box inside the block you are breaking, so you can see how far along you are");
    Toggle(m, Render, "Screen", "nameprotect", "Name protect",
           "Shows your name as \"You\" in chat, the player list and Fathom name tags. Can hide other names too");
    ModPage(m, Render, "Screen", "m_screen", "Screen settings", "Fixed time of day, shield height and Name protect");

    const char* esp = "set_m_esp|Player, mob and item ESP";
    ModSlider(m, esp, "m_esp_range", "Range", "How far away players, mobs and items are shown", 8.0f, 256.0f, 64.0f, 8.0f, "%.0f blocks");
    ModOption(m, esp, "m_esp_tracers", "Lines", "Draws a line from your view to each one. Also for Chest ESP", false);
    ModOption(m, esp, "m_esp_faces", "Filled boxes", "Fills the boxes with see-through color. When off, only the edges are drawn. Also for Chest ESP",
              true);
    ModSlider(m, "set_m_esp|Chest ESP", "m_chestesp_range", "Range", "How far away chests are shown", 8.0f, 128.0f, 64.0f, 8.0f, "%.0f blocks");
    ModSlider(m, "set_m_esp|Barrier ESP", "m_barrieresp_range", "Range", "How far around you barriers are shown", 4.0f, 48.0f, 24.0f, 1.0f,
              "%.0f blocks");
    ModSlider(m, "set_m_esp|Mob spawn ESP", "m_mobspawn_range", "Range", "How far around you spawn spots are marked", 4.0f, 24.0f, 12.0f, 1.0f,
              "%.0f blocks");
    const char* radar = "set_m_esp|Radar";
    ModSlider(m, radar, "m_radar_range", "Range", "How far the radar reaches", 8.0f, 128.0f, 48.0f, 4.0f, "%.0f blocks");
    ModOption(m, radar, "m_radar_players", "Players", "Shows players as blue dots", true);
    ModOption(m, radar, "m_radar_mobs", "Mobs", "Shows monsters as red dots and other mobs as green dots", true);
    ModOption(m, radar, "m_radar_items", "Items", "Shows dropped items as yellow dots", false);
    ModSlider(m, "set_m_esp|Name tags", "m_nametags_scale", "Size", "How big the name labels are", 0.5f, 3.0f, 1.5f, 0.1f, "%.1fx");

    const char* xray = "set_m_find|X-ray";
    ModSlider(m, xray, "m_xray_range", "Range", "How many chunks around you are searched", 1.0f, 8.0f, 4.0f, 1.0f, "%.0f chunks");
    ModOption(m, xray, "m_xray_rare", "Diamond, ancient debris and emerald", "Shows the rarest ores", true);
    ModOption(m, xray, "m_xray_gold", "Gold", "Shows gold ore and nether gold ore", true);
    ModOption(m, xray, "m_xray_metal", "Iron and copper", "Shows iron ore and copper ore", true);
    ModOption(m, xray, "m_xray_common", "Coal, redstone, lapis and quartz", "Shows the common ores. There can be a lot of them", false);
    ModSlider(m, "set_m_find|Base finder", "m_basefinder_count", "Blocks needed",
              "How many man-made blocks a chunk needs before it is marked. Redstone and other rare blocks count 3 times", 5.0f, 300.0f, 40.0f, 5.0f,
              "%.0f");
    ModSlider(m, "set_m_find|New chunks", "m_newchunks_height", "Height", "The height where the red squares are drawn", -64.0f, 320.0f, 64.0f, 1.0f,
              "Y %.0f");
    ModSlider(m, "set_m_find|Logoff spot", "m_logoffspot_time", "Keep for", "How long a spot stays marked", 1.0f, 60.0f, 10.0f, 1.0f, "%.0f min");
    ModAction(m, "set_m_find|Stronghold finder", "m_stronghold_reset", "Forget throws", "Clears your eye of ender throws so you can start over",
              "Clear");

    ModSlider(m, "set_m_camera|Freecam", "m_freecam_speed", "Speed", "How fast the camera flies. Hold sprint to go twice as fast", 0.1f, 5.0f, 1.0f, 0.1f,
              "%.1f blocks per tick");
    ModSlider(m, "set_m_camera|Camera distance", "m_cameradistance_value", "Distance", "How far the camera is from you", 1.0f, 32.0f, 8.0f, 1.0f,
              "%.0f blocks");
    ModInput(m, "set_m_camera|Remote view", "m_remoteview_name", "Who to watch", "A player name. Leave it empty to watch the closest player",
             {"Player name"}, "Set");

    const char* weather = "set_m_screen|No weather";
    ModOption(m, weather, "m_noweather_fixtime", "Fixed time of day", "Keeps the sky at the time you pick below. Only you see this", false);
    ModSlider(m, weather, "m_noweather_hour", "Time of day", "12 is noon, 0 is midnight", 0.0f, 24.0f, 12.0f, 1.0f, "%.0f:00");
    ModSlider(m, "set_m_screen|No shield overlay", "m_noshield_low", "Lower by", "How far your shield is moved down", 10.0f, 90.0f, 50.0f, 5.0f,
              "%.0f%%");
    ModOption(m, "set_m_screen|Name protect", "m_nameprotect_all", "Hide all names", "Also shows the names of other players as \"Player\"", false);
}
