#pragma once
#include <cstdint>

namespace mcbe::schematics {

struct Block {
    char key;
    const char* id;
    uint8_t r, g, b;
};

struct Build {
    const char* id;
    const char* name;
    const char* hint;
    int w, h, d;
    const char* layers;
};

inline constexpr Block kBlocks[] = {
    {'c', "cobblestone", 128, 128, 128},   {'p', "oak_planks", 184, 148, 95}, {'l', "oak_log", 110, 85, 50},
    {'g', "glass_pane", 170, 220, 240},    {'s', "oak_slab", 200, 165, 110},  {'k', "crafting_table", 150, 100, 60},
    {'T', "torch", 255, 190, 60},          {'f', "farmland", 110, 75, 45},    {'w', "water", 50, 110, 230},
    {'W', "wheat", 140, 200, 70},          {'F', "oak_fence", 170, 135, 85},  {'o', "obsidian", 70, 40, 100},
    {'S', "scaffolding", 220, 190, 90},    {'i', "iron_block", 220, 220, 225}, {'B', "beacon", 110, 235, 235},
    {'a', "air", 0, 0, 0},
};

inline constexpr Build kBuilds[] = {
    {"house", "Small house", "Wood walls, windows and a crafting table", 7, 6, 7,
     "ccccccc ccccccc ccccccc ccccccc ccccccc ccccccc ccccccc|"
     "lpppppl pkaaaTp paaaaap paaaaap paaaaap paaaaap lppappl|"
     "lpgggpl paaaaap gaaaaag gaaaaag gaaaaag paaaaap lgpapgl|"
     "lpppppl paaaaap paaaaap paaaaap paaaaap paaaaap lpppppl|"
     "lpppppl ppppppp ppppppp ppppppp ppppppp ppppppp lpppppl|"
     "....... .sssss. .sssss. .sssss. .sssss. .sssss. ......."},
    {"farm", "Wheat farm", "Wheat around a water block, fenced in", 9, 2, 9,
     "lllllllll lfffffffl lfffffffl lfffffffl lfffwfffl lfffffffl lfffffffl lfffffffl lllllllll|"
     "FFFFFFFFF FWWWWWWWF FWWWWWWWF FWWWWWWWF FWWWaWWWF FWWWWWWWF FWWWWWWWF FWWWWWWWF FFFFaFFFF"},
    {"portal", "Nether portal", "An obsidian frame. Light it with flint and steel", 4, 5, 1, "oooo|oaao|oaao|oaao|oooo"},
    {"tower", "Watchtower", "Stone tower with scaffolding to climb", 5, 10, 5,
     "ccccc ccccc ccccc ccccc ccccc|"
     "ccccc caaac caSac caaac ccacc|"
     "ccccc caaac caSac caaac ccacc|"
     "ccccc caaac gaSag caaac ccccc|"
     "ccccc caaac caSac caaac ccccc|"
     "ccgcc caaac caSac caaac ccgcc|"
     "ccccc caaac caSac caaac ccccc|"
     "ppppp ppppp ppSpp ppppp ppppp|"
     "FFFFF FaaaF FaaaF FaaaF FFFFF|"
     "T...T ..... ..... ..... T...T"},
    {"bridge", "Bridge", "15 blocks long with fences on the sides", 3, 2, 15,
     "ppp ppp ppp ppp ppp ppp ppp ppp ppp ppp ppp ppp ppp ppp ppp|"
     "FaF FaF FaF FaF FaF FaF FaF FaF FaF FaF FaF FaF FaF FaF FaF"},
    {"pen", "Animal pen", "A fence ring with an opening on one side", 9, 1, 9,
     "FFFFFFFFF F.......F F.......F F.......F F.......F F.......F F.......F F.......F FFFFaFFFF"},
    {"beacon", "Beacon", "A full iron pyramid with a beacon on top", 9, 5, 9,
     "iiiiiiiii iiiiiiiii iiiiiiiii iiiiiiiii iiiiiiiii iiiiiiiii iiiiiiiii iiiiiiiii iiiiiiiii|"
     "......... .iiiiiii. .iiiiiii. .iiiiiii. .iiiiiii. .iiiiiii. .iiiiiii. .iiiiiii. .........|"
     "......... ......... ..iiiii.. ..iiiii.. ..iiiii.. ..iiiii.. ..iiiii.. ......... .........|"
     "......... ......... ......... ...iii... ...iii... ...iii... ......... ......... .........|"
     "......... ......... ......... ......... ....B.... ......... ......... ......... ........."},
};

}
