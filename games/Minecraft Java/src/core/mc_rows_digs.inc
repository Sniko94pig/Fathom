void DigRows(Model& m) {
    Toggle(m, Blocks, "Mining", "nuker", "Nuker", "Automatically breaks blocks around you");
    Toggle(m, Blocks, "Mining", "nukerlegit", "Nuker legit", "Slower Nuker that's much harder for anti-cheat plugins to detect");
    Toggle(m, Blocks, "Mining", "speednuker", "Speed nuker", "Faster version of Nuker that cannot bypass NoCheat+");
    Toggle(m, Blocks, "Mining", "kaboom", "Kaboom", "Breaks blocks around you like an explosion");
    Toggle(m, Blocks, "Mining", "fastbreak", "Fast break", "Break blocks faster");
    Toggle(m, Blocks, "Mining", "automine", "Auto mine", "Automatically mines any block that you look at");
    Toggle(m, Blocks, "Mining", "veinminer", "Vein miner", "Automatically mines ore veins for you");
    Toggle(m, Blocks, "Mining", "tunneller", "Tunneller", "Automatically digs a tunnel");
    Toggle(m, Blocks, "Mining", "excavator", "Excavator", "Automatically breaks all blocks in the selected area");
    Toggle(m, Blocks, "Mining", "autotool", "Auto tool", "Automatically equips the fastest applicable tool in your hotbar when you try to break a block");
    Toggle(m, Blocks, "Building", "autobuild", "Auto build", "Builds things automatically");
    Toggle(m, Blocks, "Building", "instabuild", "Insta build", "Similar to AutoBuild, but tries to build the entire template in one tick");
    Toggle(m, Blocks, "Building", "templatetool", "Template tool", "Create custom templates for AutoBuild by scanning existing buildings");
    Toggle(m, Blocks, "Building", "scaffoldwalk", "Scaffold walk", "Automatically places blocks below your feet");
    Toggle(m, Blocks, "Building", "airplace", "Air place", "Place blocks in mid-air");
    Toggle(m, Blocks, "Building", "fastplace", "Fast place", "Place blocks 5 times faster");
    Toggle(m, Blocks, "Building", "liquids", "Liquids", "Place blocks in liquids");
    Toggle(m, Blocks, "Building", "buildrandom", "Build random", "Randomly places blocks around you");
    Toggle(m, Blocks, "Building", "instantbunker", "Instant bunker", "Builds a small bunker around you");
    Toggle(m, Blocks, "Building", "handnoclip", "Hand no-clip", "Reach specific blocks through walls");
    Toggle(m, Blocks, "Building", "autosign", "Auto sign", "Instantly writes whatever text you want on every sign you place or edit");
    Toggle(m, Blocks, "Building", "anticactus", "Anti cactus", "Protects you from cactus damage");
    Toggle(m, Blocks, "Farming", "autofarm", "Auto farm", "Harvests and replants crops automatically");
    Toggle(m, Blocks, "Farming", "bonemealaura", "Bonemeal aura", "Automatically uses bone meal on specific types of plants");
    Toggle(m, Blocks, "Farming", "tillaura", "Till aura", "Turns dirt and grass around you into farmland");
    Toggle(m, Blocks, "Farming", "treebot", "Tree bot", "An experimental bot that automatically walks around and chops down trees");
}
