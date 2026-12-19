void DigRows(Model& m) {
    Toggle(m, Blocks, "Mining", "nuker", "Nuker", "Breaks the blocks around you one after another. In Creative each block breaks at once");
    Toggle(m, Blocks, "Mining", "nukerlegit", "Nuker slow",
           "Breaks the blocks around you one at a time. Your view turns to each block and it breaks at normal speed");
    Toggle(m, Blocks, "Mining", "speednuker", "Nuker fast",
           "Breaks several blocks each tick in Creative, or blocks that break in one hit in Survival. Other blocks break like Nuker");
    Toggle(m, Blocks, "Mining", "kaboom", "Kaboom",
           "Breaks every block around you that breaks in one hit, like a small explosion, then turns itself off. In Creative that is "
           "every block");
    Toggle(m, Blocks, "Mining", "fastbreak", "Fast break", "Takes away the short wait between blocks. Can also finish each block a little early");
    Toggle(m, Blocks, "Mining", "automine", "Auto mine", "Mines the block you look at, as if you held the attack button");
    Toggle(m, Blocks, "Mining", "veinminer", "Vein miner",
           "When you break an ore or a log, the touching blocks of the same kind are mined too, one by one");
    Toggle(m, Blocks, "Mining", "tunneller", "Tunneller",
           "Digs a tunnel the way you face, block by block, and walks you along it. Stops at water, lava and drops");
    Toggle(m, Blocks, "Mining", "excavator", "Excavator",
           "Breaks every block in the box between Corner 1 and Corner 2, block by block. Set the corners in Mining settings or WorldEdit");
    Toggle(m, Blocks, "Mining", "autotool", "Auto tool", "Holds the fastest tool from your hotbar when you start breaking a block");
    ModPage(m, Blocks, "Mining", "m_mining", "Mining settings", "Range and speed of each helper, which blocks Nuker breaks and the Excavator corners");
    Toggle(m, Blocks, "Building", "autobuild", "Auto build",
           "Right-click a block while you hold building blocks to build the picked shape there, a few blocks each tick");
    Toggle(m, Blocks, "Building", "instabuild", "Insta build",
           "Like Auto build, but places 5 blocks each tick. In your own world the whole shape appears at once");
    Toggle(m, Blocks, "Building", "templatetool", "Template tool",
           "Saves the box between Corner 1 and Corner 2 as a build in Schematics, then turns itself off. A shortcut for Save your own "
           "build");
    Toggle(m, Blocks, "Building", "scaffoldwalk", "Scaffold walk",
           "Places a block under your feet when you walk over a gap, from the building blocks in your hotbar. Sneak to stop it");
    Toggle(m, Blocks, "Building", "airplace", "Air place",
           "Right-click with a block while you look at the sky to place it in mid-air, a set distance in front of you");
    Toggle(m, Blocks, "Building", "fastplace", "Fast place", "Takes away the wait between right-clicks, so you place blocks every tick");
    Toggle(m, Blocks, "Building", "liquids", "Liquid place", "Lets you place blocks on water and lava, which you normally cannot aim at");
    Toggle(m, Blocks, "Building", "buildrandom", "Build random", "Places blocks from your hotbar at random spots around you");
    Toggle(m, Blocks, "Building", "instantbunker", "Instant bunker",
           "Builds a small closed room around you from your building blocks, then turns itself off. In your own world it appears at once");
    Toggle(m, Blocks, "Building", "handnoclip", "Hand noclip",
           "Right-click to open the picked kind of block through walls, as long as it is within your reach. Chests unless you pick another");
    Toggle(m, Blocks, "Building", "autosign", "Auto sign", "Writes your text on each sign you place or edit, then closes the sign screen");
    Toggle(m, Blocks, "Building", "anticactus", "Anti cactus", "Stops you from walking into cactus");
    ModPage(m, Blocks, "Building", "m_building", "Building settings", "Shapes, speeds, distances, the block for Hand noclip and the sign text");
    Toggle(m, Blocks, "Farming", "autofarm", "Auto farm",
           "Harvests grown crops, nether wart, sugar cane, cocoa and sweet berries around you and plants the seeds again");
    Toggle(m, Blocks, "Farming", "bonemealaura", "Bone meal aura", "Uses bone meal from your hotbar on the plants around you");
    Toggle(m, Blocks, "Farming", "tillaura", "Till aura", "Turns dirt and grass around you into farmland. Needs a hoe in your hotbar");
    Toggle(m, Blocks, "Farming", "treebot", "Tree bot",
           "Walks to the closest tree, chops it from the bottom up and moves on to the next one. Stops when it gets stuck");
    ModPage(m, Blocks, "Farming", "m_farming", "Farming settings", "Speeds, which plants get bone meal and how far Tree bot looks");

    const char* nuker = "set_m_mining|Nuker";
    ModOption(m, nuker, "m_nuker_lasthit", "Only the kind you hit", "Breaks only blocks of the same kind as the last block you hit", false);
    ModInput(m, nuker, "m_nuker_block", "Only this block",
             "A block name, like stone or oak_log. Leave it empty to break every block. Nuker slow and Nuker fast use it too", {"Block name"},
             "Set");
    ModSlider(m, nuker, "m_nuker_radius", "Range", "How far around you it breaks blocks. Never more than your reach", 1.0f, 6.0f, 4.0f, 1.0f,
              "%.0f blocks");
    ModSlider(m, nuker, "m_nuker_speed", "Speed", "How many blocks it may start each second", 1.0f, 20.0f, 10.0f, 1.0f, "%.0f per second");
    const char* slow = "set_m_mining|Nuker slow";
    ModSlider(m, slow, "m_nukerslow_radius", "Range", "How far around you it breaks blocks. Never more than your reach", 1.0f, 6.0f, 4.0f, 1.0f,
              "%.0f blocks");
    ModSlider(m, slow, "m_nukerslow_turn", "Turn speed", "How fast your view turns, in degrees per tick", 5.0f, 45.0f, 15.0f, 1.0f, "%.0f");
    const char* fast = "set_m_mining|Nuker fast";
    ModSlider(m, fast, "m_nukerfast_radius", "Range", "How far around you it breaks blocks. Never more than your reach", 1.0f, 6.0f, 4.0f, 1.0f,
              "%.0f blocks");
    ModSlider(m, fast, "m_nukerfast_count", "Blocks per tick", "How many one-hit blocks it may break each tick", 1.0f, 6.0f, 3.0f, 1.0f, "%.0f");
    ModSlider(m, "set_m_mining|Kaboom", "m_kaboom_radius", "Range", "How far around you it breaks blocks. Never more than your reach", 1.0f,
              5.0f, 3.0f, 1.0f, "%.0f blocks");
    const char* fastbreak = "set_m_mining|Fast break";
    ModOption(m, fastbreak, "m_fastbreak_early", "Finish early", "Each block breaks a little before the crack is full", false);
    ModSlider(m, fastbreak, "m_fastbreak_finish", "Finish at", "Lower is faster. Below about 75% blocks can come back", 70.0f, 95.0f, 85.0f,
              5.0f, "%.0f%%");
    ModSlider(m, "set_m_mining|Vein miner", "m_veinminer_max", "Most blocks", "The most extra blocks it mines for each block you break", 2.0f,
              64.0f, 24.0f, 1.0f, "%.0f");
    const char* tunnel = "set_m_mining|Tunneller";
    ModSlider(m, tunnel, "m_tunneller_width", "Width", "How wide the tunnel is", 1.0f, 5.0f, 1.0f, 1.0f, "%.0f blocks");
    ModSlider(m, tunnel, "m_tunneller_height", "Height", "How tall the tunnel is", 2.0f, 5.0f, 2.0f, 1.0f, "%.0f blocks");
    ModOption(m, tunnel, "m_tunneller_walk", "Walk along", "Walks you forward as the tunnel grows. When off, you walk yourself", true);
    const char* excavator = "set_m_mining|Excavator";
    ModAction(m, excavator, "m_excavator_corner1", "Corner 1", "Look at a block and press Set. Works on servers too", "Set");
    ModAction(m, excavator, "m_excavator_corner2", "Corner 2", "Look at the opposite corner and press Set", "Set");
    ModSlider(m, excavator, "m_excavator_speed", "Speed", "How many blocks it may start each second", 1.0f, 20.0f, 10.0f, 1.0f, "%.0f per second");
    ModOption(m, "set_m_mining|Auto tool", "m_autotool_back", "Switch back", "Goes back to the item you held once you stop breaking", true);

    const char* autobuild = "set_m_building|Auto build";
    ModSlider(m, autobuild, "m_autobuild_template", "Shape",
              "1 wall, 2 pillar, 3 bridge, 4 platform, 5 cube shell, 6 house shell, 7 staircase. The row shows the name", 1.0f, 7.0f, 1.0f, 1.0f,
              "%.0f");
    ModSlider(m, autobuild, "m_autobuild_speed", "Blocks per tick", "How many blocks it places each tick", 1.0f, 4.0f, 2.0f, 1.0f, "%.0f");
    ModSlider(m, "set_m_building|Insta build", "m_instabuild_template", "Shape",
              "1 wall, 2 pillar, 3 bridge, 4 platform, 5 cube shell, 6 house shell, 7 staircase. The row shows the name", 1.0f, 7.0f, 1.0f, 1.0f,
              "%.0f");
    ModInput(m, "set_m_building|Template tool", "m_templatetool_name", "Save as", "The name of the build in Schematics", {"Build name"}, "Set");
    ModSlider(m, "set_m_building|Air place", "m_airplace_dist", "Distance", "How far in front of you the block goes. Never more than your reach",
              1.0f, 5.0f, 3.0f, 0.5f, "%.1f blocks");
    const char* random = "set_m_building|Build random";
    ModSlider(m, random, "m_buildrandom_speed", "Speed", "How many blocks it places each second", 1.0f, 20.0f, 4.0f, 1.0f, "%.0f per second");
    ModSlider(m, random, "m_buildrandom_range", "Range", "How far around you it places blocks", 1.0f, 5.0f, 4.0f, 1.0f, "%.0f blocks");
    ModSlider(m, "set_m_building|Instant bunker", "m_bunker_speed", "Blocks per tick", "How many blocks it places each tick on servers", 1.0f, 4.0f,
              2.0f, 1.0f, "%.0f");
    ModInput(m, "set_m_building|Hand noclip", "m_handnoclip_block", "Block kind",
             "A block name, like barrel or ender_chest. Leave it empty for chests", {"Block name"}, "Set");
    ModInput(m, "set_m_building|Auto sign", "m_autosign_text", "Sign text", "Up to 4 lines. Put a | between lines", {"Line 1|Line 2|Line 3"},
             "Set");

    const char* farm = "set_m_farming|Auto farm";
    ModSlider(m, farm, "m_autofarm_speed", "Crops per tick", "How many crops it harvests or plants each tick", 1.0f, 4.0f, 2.0f, 1.0f, "%.0f");
    ModOption(m, farm, "m_autofarm_replant", "Plant again", "Plants seeds from your hotbar where it harvested", true);
    const char* meal = "set_m_farming|Bone meal aura";
    ModOption(m, meal, "m_bonemeal_crops", "Crops", "Wheat, carrots, stems, berries and other crops", true);
    ModOption(m, meal, "m_bonemeal_saplings", "Saplings", "Saplings, azaleas and nether fungi", true);
    ModOption(m, meal, "m_bonemeal_other", "Everything else", "Grass, flowers, moss and other plants. This uses a lot of bone meal", false);
    ModSlider(m, meal, "m_bonemeal_speed", "Speed", "How many times it uses bone meal each second", 1.0f, 10.0f, 4.0f, 1.0f, "%.0f per second");
    ModSlider(m, "set_m_farming|Till aura", "m_tillaura_speed", "Blocks per tick", "How many blocks it tills each tick", 1.0f, 4.0f, 2.0f, 1.0f,
              "%.0f");
    ModSlider(m, "set_m_farming|Tree bot", "m_treebot_range", "Search range", "How far away it looks for trees", 8.0f, 32.0f, 16.0f, 1.0f,
              "%.0f blocks");
}
