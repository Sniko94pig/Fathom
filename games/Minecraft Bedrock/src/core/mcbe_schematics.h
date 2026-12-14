#pragma once
#include <cstdint>

namespace mcbe::schematics {

struct Block {
    char key;
    const char* id;
    uint8_t r, g, b;
    const char* states = nullptr;
};

struct Build {
    const char* id;
    const char* name;
    const char* hint;
    const char* category;
    int w, h, d;
    const char* layers;
};

inline constexpr Block kBlocks[] = {
    {'c', "cobblestone", 128, 128, 128},      {'p', "oak_planks", 184, 148, 95},        {'l', "oak_log", 110, 85, 50},
    {'g', "glass_pane", 170, 220, 240},       {'s', "oak_slab", 200, 165, 110},         {'k', "crafting_table", 150, 100, 60},
    {'T', "torch", 255, 190, 60},             {'f', "farmland", 110, 75, 45},           {'w', "water", 50, 110, 230},
    {'W', "wheat", 140, 200, 70},             {'F', "oak_fence", 170, 135, 85},         {'o', "obsidian", 70, 40, 100},
    {'S', "scaffolding", 220, 190, 90},       {'i', "iron_block", 220, 220, 225},       {'B', "beacon", 110, 235, 235},
    {'b', "stone_bricks", 122, 122, 122},     {'m', "smooth_stone", 165, 165, 165},     {'n', "stone_brick_slab", 140, 140, 140},
    {'P', "spruce_planks", 115, 85, 50},      {'L', "spruce_log", 65, 48, 30},          {'e', "spruce_slab", 130, 98, 60},
    {'Q', "dark_oak_log", 55, 40, 25},        {'X', "dark_oak_planks", 80, 55, 32},     {'V', "dark_oak_slab", 95, 66, 40},
    {'I', "birch_planks", 215, 200, 150},     {'h', "hopper", 75, 75, 80},              {'C', "chest", 170, 115, 45},
    {'r', "barrel", 140, 100, 55},            {'K', "bookshelf", 125, 85, 60},          {'E', "enchanting_table", 150, 40, 60},
    {'N', "lantern", 255, 200, 90},           {'Z', "glowstone", 240, 210, 130},        {'j', "red_carpet", 175, 45, 45},
    {'v', "lava", 230, 90, 20},
    {'u', "warped_fence_gate", 40, 140, 130, "[\"open_bit\"=true]"},
    {'d', "bed", 180, 40, 40, "[\"direction\"={d3},\"head_piece_bit\"=false]"},
    {'D', "bed", 235, 235, 235, "[\"direction\"={d3},\"head_piece_bit\"=true]"},
    {'1', "fletching_table", 200, 180, 130},  {'2', "composter", 120, 90, 50},          {'3', "cartography_table", 110, 90, 70},
    {'4', "smithing_table", 60, 60, 70},      {'R', "reeds", 120, 200, 90},             {'z', "sand", 220, 210, 160},
    {'t', "dirt", 125, 90, 60},               {'x', "pumpkin_stem", 170, 170, 60},      {'y', "melon_stem", 110, 170, 60},
    {'a', "air", 0, 0, 0},
};

inline constexpr Build kBuilds[] = {
    {"house", "Small house", "Wood walls, windows and a crafting table", "Houses", 7, 6, 7,
     "ccccccc ccccccc ccccccc ccccccc ccccccc ccccccc ccccccc|"
     "lpppppl pkaaaTp paaaaap paaaaap paaaaap paaaaap lppappl|"
     "lpgggpl paaaaap gaaaaag gaaaaag gaaaaag paaaaap lgpapgl|"
     "lpppppl paaaaap paaaaap paaaaap paaaaap paaaaap lpppppl|"
     "lpppppl ppppppp ppppppp ppppppp ppppppp ppppppp lpppppl|"
     "....... .sssss. .sssss. .sssss. .sssss. .sssss. ......."},
    {"farm", "Wheat farm", "Wheat around a water block, fenced in", "Farms", 9, 2, 9,
     "lllllllll lfffffffl lfffffffl lfffffffl lfffwfffl lfffffffl lfffffffl lfffffffl lllllllll|"
     "FFFFFFFFF FWWWWWWWF FWWWWWWWF FWWWWWWWF FWWWaWWWF FWWWWWWWF FWWWWWWWF FWWWWWWWF FFFFaFFFF"},
    {"portal", "Nether portal", "An obsidian frame. Light it with flint and steel", "Useful", 4, 5, 1, "oooo|oaao|oaao|oaao|oooo"},
    {"tower", "Watchtower", "Stone tower with scaffolding to climb", "Houses", 5, 10, 5,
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
    {"bridge", "Bridge", "15 blocks long with fences on the sides", "Useful", 3, 2, 15,
     "ppp ppp ppp ppp ppp ppp ppp ppp ppp ppp ppp ppp ppp ppp ppp|"
     "FaF FaF FaF FaF FaF FaF FaF FaF FaF FaF FaF FaF FaF FaF FaF"},
    {"pen", "Animal pen", "A fence ring with an opening on one side", "Farms", 9, 1, 9,
     "FFFFFFFFF F.......F F.......F F.......F F.......F F.......F F.......F F.......F FFFFaFFFF"},
    {"beacon", "Beacon", "A full iron pyramid with a beacon on top", "Useful", 9, 5, 9,
     "iiiiiiiii iiiiiiiii iiiiiiiii iiiiiiiii iiiiiiiii iiiiiiiii iiiiiiiii iiiiiiiii iiiiiiiii|"
     "......... .iiiiiii. .iiiiiii. .iiiiiii. .iiiiiii. .iiiiiii. .iiiiiii. .iiiiiii. .........|"
     "......... ......... ..iiiii.. ..iiiii.. ..iiiii.. ..iiiii.. ..iiiii.. ......... .........|"
     "......... ......... ......... ...iii... ...iii... ...iii... ......... ......... .........|"
     "......... ......... ......... ......... ....B.... ......... ......... ......... ........."},
    {"stone_house", "Stone house", "Stone and wood walls with two beds, a chest and a crafting table", "Houses", 13, 9, 11,
     "............. .bbbbbbbbbbb. .bpppppppppb. .bpppppppppb. .bpppppppppb. .bpppppppppb. .bpppppppppb. .bpppppppppb. "
     ".bpppppppppb. .bbbbbbbbbbb. ......n......|"
     "............. .LbbbbLbbbbL. .bkrCaaaadDb. .baaaaaaadDb. .baaajjjaaab. .baaajjjaaab. .baaajjjaaab. .bKaaaaaaaab. "
     ".bKaaaaaaaNb. .LbbbLaLbbbL. .............|"
     "............. .LbggbLbggbL. .bNaaaaaaaab. .baaaaaaaaab. .gaaaaaaaaag. .gaaaaaaaaag. .gaaaaaaaaag. .bKaaaaaaaab. "
     ".bKaaaaaaaab. .LbggLaLggbL. .............|"
     "............. .LbggbLbggbL. .baaaaaaaaab. .baaaaaaaaab. .gaaaaaaaaag. .gaaaaaaaaag. .gaaaaaaaaag. .baaaaaaaaab. "
     ".bNaaaaaaaab. .LbggLbLggbL. .............|"
     "............. .LPPPPLPPPPL. .PaaaaaaaaaP. .PaaaaaaaaaP. .PaaaaaaaaaP. .PaaaaaaaaaP. .PaaaaaaaaaP. .PaaaaaaaaaP. "
     ".PaaaaaaaaaP. .LPPPPPPPPPL. .............|"
     "eeeeeeeeeeeee PPPPPPPPPPPPP .PaaaaaaaaaP. .PaaaaaaaaaP. .PaaaaaaaaaP. .PaaaaaaaaaP. .PaaaaaaaaaP. .PaaaaaaaaaP. "
     ".PaaaaaaaaaP. PPPPPPPPPPPPP eeeeeeeeeeeee|"
     "............. ............. eeeeeeeeeeeee PPPPPPPPPPPPP .PaaaaaaaaaP. .gaaaaaaaaag. .PaaaaaaaaaP. PPPPPPPPPPPPP "
     "eeeeeeeeeeeee ............. .............|"
     "............. ............. ............. ............. eeeeeeeeeeeee PPPPPPPPPPPPP eeeeeeeeeeeee ............. "
     "............. ............. .............|"
     "............. ............. ............. ............. ............. eeeeeeeeeeeee ............. ............. "
     "............. ............. ............."},
    {"two_floor_house", "Two-floor house", "Two floors joined by scaffolding, with a bed upstairs", "Houses", 11, 12, 11,
     "........... .ccccccccc. .cpppppppc. .cpppppppc. .cpppppppc. .cpppppppc. .cpppppppc. .cpppppppc. .cpppppppc. "
     ".ccccccccc. ...........|"
     "........... .QIIIIIIIQ. .IkrCaaaSI. .IaaaaaaaI. .IaaaaaaaI. .IaajjjaaI. .IKajjjaaI. .IKajjjaaI. .IKaaaaaaI. "
     ".QIIQaQIIQ. ...........|"
     "........... .QIggIggIQ. .IaNaaaaSI. .IaaaaaaaI. .gaaaaaaag. .gaaaaaaag. .gKaaaaaag. .IKaaaaaaI. .IKaaaaaaI. "
     ".QggQaQggQ. ...........|"
     "........... .QIIIIIIIQ. .IaaaaaaSI. .IaaaaaaaI. .IaaaaaaaI. .IaaaaaaaI. .IaaaaaaaI. .IaaaaaaaI. .INaaaaaaI. "
     ".QIIQIQIIQ. ...........|"
     "........... .QQQQQQQQQ. .QppppppSQ. .QpppppppQ. .QpppppppQ. .QpppppppQ. .QpppppppQ. .QpppppppQ. .QpppppppQ. "
     ".QQQQQQQQQ. ...........|"
     "........... .QIIIIIIIQ. .IKKaaaaaI. .IaaaaaaaI. .ICajjjaaI. .IaajjjaaI. .IaajjjaaI. .IaaaaaaaI. .IraaaadDI. "
     ".QIIIIIIIQ. ...........|"
     "........... .QIgIgIgIQ. .INaaaaaaI. .gaaaaaaag. .IaaaaaaaI. .gaaaaaaag. .IaaaaaaaI. .gaaaaaaag. .INaaaaaaI. "
     ".QIgIgIgIQ. ...........|"
     "........... .QIIIIIIIQ. .IaaaaaaaI. .IaaaaaaaI. .IaaaaaaaI. .IaaaaaaaI. .IaaaaaaaI. .IaaaaaaaI. .IaaaaaaaI. "
     ".QIIIIIIIQ. ...........|"
     "VVVVVVVVVVV VXXXXXXXXXV VXaaaaaaaXV VXaaaaaaaXV VXaaaaaaaXV VXaaaaaaaXV VXaaaaaaaXV VXaaaaaaaXV VXaaaaaaaXV "
     "VXXXXXXXXXV VVVVVVVVVVV|"
     "........... ........... ..VVVVVVV.. ..VXXXXXV.. ..VXaaaXV.. ..VXaaaXV.. ..VXaaaXV.. ..VXXXXXV.. ..VVVVVVV.. "
     "........... ...........|"
     "........... ........... ........... ........... ....VVV.... ....VXV.... ....VVV.... ........... ........... "
     "........... ...........|"
     "........... ........... ........... ........... ........... .....V..... ........... ........... ........... "
     "........... ..........."},
    {"iron_farm", "Iron farm", "Spawn 10 villagers in the room below through the side gap and wall it up, then iron collects in the chest at the end of the tunnel", "Farms", 21, 7, 21,
     "nnnnnnnnnnnnnnnnnnnnn nbbbbbbbbbbbbbbbbbbbn nbbbbbbbbbbbbbbbbbbbn nbbbbbbbbbbbbbbbbbbbn nbbbZbbbbbZbbbbbZbbbn "
     "nbbbbbbbbbbbbbbbbbbbn nbbbbbbbbbbbbbbbbbbbn nbbbbbbbbbbbbbbbbbbbn nbbbbbbbbbbbbbbbbbbbn nbbbbbbbbbbbbbbbbbbbn "
     "nbbbZbbbbbbbbbbbZbbbn nbbbbbbbbbbbbbbbbbbbn nbbbbbbbbbbbbbbbbbbbn nbbbbbbbbbbbbbbbbbbbn nbbbbbbbbbZbbbbbbbbbn "
     "nbbbbbbbbbbbbbbbbbbbn nbbbZbbbbbbbbbbbZbbbn nbbbbbbbbbbbbbbbbbbbn nbbbbbbbbbbbbbbbbbbbn nbbbbbbbbbbbbbbbbbbbn "
     "nnnnnnnnnnnnnnnnnnnnn|"
     "..................... .bbbbbbbbbbbbbbbbbbb. .baaadDaaaaaaadDaaab. .bdDaaaaaaaaaaaaadDb. .baaaa1aaaaaaa1aaaab. "
     ".bdDaaaaaaaaaaaaadDb. .baaaaaaaaaaaaaaaaab. .bdDaa2aaaaaaa4aadDb. .baaaaaaaaaaaaaaaaab. .bdDaaaaabbbaaaaadDb. "
     ".aaaaa3aabCbaa3aaaab. .bdDaaaaababaaaaadDb. .baaaaaaababaaaaaaab. .bdDaa4aababaa2aadDb. .baaaaaaababaaaaaaab. "
     ".bdDaaaaababaaaaadDb. .baaaa1aababaa1aaaab. .bdDaaaaababaaaaadDb. .baaadDaababaadDaaab. .bbbbbbbbbabbbbbbbbb. "
     ".....................|"
     "..................... .bbbbbbbbbbbbbbbbbbb. .baaaaaaaaaaaaaaaaab. .baaaaaaaaaaaaaaaaab. .baaaaaaaaaaaaaaaaab. "
     ".baaaaaaaaaaaaaaaaab. .baaaaaaaaaaaaaaaaab. .baaaaaaaaaaaaaaaaab. .baaaaaaaaaaaaaaaaab. .baaaaaaabbbaaaaaaab. "
     ".aaaaaaaabhbaaaaaaab. .baaaaaaababaaaaaaab. .baaaaaaababaaaaaaab. .baaaaaaababaaaaaaab. .baaaaaaababaaaaaaab. "
     ".baaaaaaababaaaaaaab. .baaaaaaababaaaaaaab. .baaaaaaababaaaaaaab. .baaaaaaababaaaaaaab. .bbbbbbbbbabbbbbbbbb. "
     ".....................|"
     "..................... .mmmmmmmmmmmmmmmmmmm. .mmmmmmmmmmmmmmmmmmm. .mmmmmmmmmmmmmmmmmmm. .mmmmmmmmmmmmmmmmmmm. "
     ".mmmmmmmmmmmmmmmmmmm. .mmmmmmmmmmmmmmmmmmm. .mmmmmmmmmmmmmmmmmmm. .mmmmmmmmmmmmmmmmmmm. .mmmmmmmmmmmmmmmmmmm. "
     ".mmmmmmmmmhmmmmmmmmm. .mmmmmmmmmmmmmmmmmmm. .mmmmmmmmmmmmmmmmmmm. .mmmmmmmmmmmmmmmmmmm. .mmmmmmmmmmmmmmmmmmm. "
     ".mmmmmmmmmmmmmmmmmmm. .mmmmmmmmmmmmmmmmmmm. .mmmmmmmmmmmmmmmmmmm. .mmmmmmmmmmmmmmmmmmm. .mmmmmmmmmmmmmmmmmmm. "
     ".....................|"
     "..................... .bbbbbbbbbbbbbbbbbbb. .bwwwwwwwwwwwwwwwwwb. .bwaaaaaaaaaaaaaaawb. .bwaaaaaaaaaaaaaaawb. "
     ".bwaaaaaaaaaaaaaaawb. .bwaaaaaaaaaaaaaaawb. .bwaaaaaaaaaaaaaaawb. .bwaaaaaaaaaaaaaaawb. .bwaaaaaaaaaaaaaaawb. "
     ".bwaaaaaaaaaaaaaaawb. .bwaaaaaaaaaaaaaaawb. .bwaaaaaaaaaaaaaaawb. .bwaaaaaaaaaaaaaaawb. .bwaaaaaaaaaaaaaaawb. "
     ".bwaaaaaaaaaaaaaaawb. .bwaaaaaaaaaaaaaaawb. .bwaaaaaaaaaaaaaaawb. .bwwwwwwwwwwwwwwwwwb. .bbbbbbbbbbbbbbbbbbb. "
     ".....................|"
     "..................... .FFFFFFFFFFFFFFFFFFF. .FaaaaaaaaaaaaaaaaaF. .FaaaaaaaaaaaaaaaaaF. .FaaaaaaaaaaaaaaaaaF. "
     ".FaaaaaaaaaaaaaaaaaF. .FaaaaaaaaaaaaaaaaaF. .FaaaaaaaaaaaaaaaaaF. .FaaaaaaaaaaaaaaaaaF. .FaaaaaaaaaaaaaaaaaF. "
     ".FaaaaaaaauaaaaaaaaF. .FaaaaaaaaaaaaaaaaaF. .FaaaaaaaaaaaaaaaaaF. .FaaaaaaaaaaaaaaaaaF. .FaaaaaaaaaaaaaaaaaF. "
     ".FaaaaaaaaaaaaaaaaaF. .FaaaaaaaaaaaaaaaaaF. .FaaaaaaaaaaaaaaaaaF. .FaaaaaaaaaaaaaaaaaF. .FFFFFFFFFFFFFFFFFFF. "
     ".....................|"
     "..................... ..................... ..aaaaaaaaaaaaaaaaa.. ..aaaaaaaaaaaaaaaaa.. ..aaaaaaaaaaaaaaaaa.. "
     "..aaaaaaaaaaaaaaaaa.. ..aaaaaaaaaaaaaaaaa.. ..aaaaaaaaaaaaaaaaa.. ..aaaaaaaaaaaaaaaaa.. ..aaaaaaaauaaaaaaaa.. "
     "..aaaaaaauvuaaaaaaa.. ..aaaaaaaauaaaaaaaa.. ..aaaaaaaaaaaaaaaaa.. ..aaaaaaaaaaaaaaaaa.. ..aaaaaaaaaaaaaaaaa.. "
     "..aaaaaaaaaaaaaaaaa.. ..aaaaaaaaaaaaaaaaa.. ..aaaaaaaaaaaaaaaaa.. ..aaaaaaaaaaaaaaaaa.. ..................... "
     "....................."},
    {"mob_farm", "Mob farm", "Mobs spawn in the dark top room and land weak at the bottom, where you hit them through the slot", "Farms", 13, 28, 13,
     "b...........b ............. ............. ............. ............. ............. ............. ........bbbbb "
     "........bbaab ........bbCCb ........bbCCb ........bbaab b.......bbbbb|"
     "b...........b ............. ............. ............. ............. ............. ............. ........Naaaa "
     "........abaab ........abhhb ........abhhb ........abaab b.......Naaab|"
     "b...........b ............. ............. ............. ............. ............. ............. ........aaaaa "
     "........abnnb ........abaab ........abaab ........abnnb b.......aaaab|"
     "b...........b ............. ............. ............. ............. ............. ............. ............. "
     ".........bbbb .........baab .........baab .........bbbb b...........b|"
     "b...........b ............. ............. ............. ............. ............. ............. ............. "
     ".........bbbb .........baab .........baab .........bbbb b...........b|"
     "b...........b ............. ............. ............. ............. ............. ............. ............. "
     ".........bbbb .........baab .........baab .........bbbb b...........b|"
     "b...........b ............. ............. ............. ............. ............. ............. ............. "
     ".........bbbb .........baab .........baab .........bbbb b...........b|"
     "b...........b ............. ............. ............. ............. ............. ............. ............. "
     ".........bbbb .........baab .........baab .........bbbb b...........b|"
     "b...........b ............. ............. ............. ............. ............. ............. ............. "
     ".........bbbb .........baab .........baab .........bbbb b...........b|"
     "b...........b ............. ............. ............. ............. ............. ............. ............. "
     ".........bbbb .........baab .........baab .........bbbb b...........b|"
     "b...........b ............. ............. ............. ............. ............. ............. ............. "
     ".........bbbb .........baab .........baab .........bbbb b...........b|"
     "b...........b ............. ............. ............. ............. ............. ............. ............. "
     ".........bbbb .........baab .........baab .........bbbb b...........b|"
     "b...........b ............. ............. ............. ............. ............. ............. ............. "
     ".........bbbb .........baab .........baab .........bbbb b...........b|"
     "b...........b ............. ............. ............. ............. ............. ............. ............. "
     ".........bbbb .........baab .........baab .........bbbb b...........b|"
     "b...........b ............. ............. ............. ............. ............. ............. ............. "
     ".........bbbb .........baab .........baab .........bbbb b...........b|"
     "b...........b ............. ............. ............. ............. ............. ............. ............. "
     ".........bbbb .........baab .........baab .........bbbb b...........b|"
     "b...........b ............. ............. ............. ............. ............. ............. ............. "
     ".........bbbb .........baab .........baab .........bbbb b...........b|"
     "b...........b ............. ............. ............. ............. ............. ............. ............. "
     ".........bbbb .........baab .........baab .........bbbb b...........b|"
     "b...........b ............. ............. ............. ............. ............. ............. ............. "
     ".........bbbb .........baab .........baab .........bbbb b...........b|"
     "b...........b ............. ............. ............. ............. ............. ............. ............. "
     ".........bbbb .........baab .........baab .........bbbb b...........b|"
     "b...........b ............. ............. ............. ............. ............. ............. ............. "
     ".........bbbb .........baab .........baab .........bbbb b...........b|"
     "b...........b ............. ............. ............. ............. ............. ............. ............. "
     ".........bbbb .........baab .........baab .........bbbb b...........b|"
     "b...........b ..........bb. ..........bb. ..........bb. ..........bb. ..........bb. ..........bb. ..........bb. "
     ".........bbbb .........baab .........baab .........bbbb b...........b|"
     "bbbbbbbbbbbbb bbbbbbbbbbwwb bbbbbbbbbbaab bbbbbbbbbbaab bbbbbbbbbbaab bbbbbbbbbbaab bbbbbbbbbbaab bbbbbbbbbbaab "
     "bbbbbbbbbbaab bbbbbbbbbbaab bbbbbbbbbbaab bbbbbbbbbbbbb bbbbbbbbbbbbb|"
     "bbbbbbbbbbbbb bbbbbbbbbbaab bbwaaaaaaaaab bbwaaaaaaaaab bbbbbbbbbbaab bbbbbbbbbbaab bbbbbbbbbbaab bbwaaaaaaaaab "
     "bbwaaaaaaaaab bbbbbbbbbbaab bbbbbbbbbbaab bbbbbbbbbbbbb bbbbbbbbbbbbb|"
     "bbbbbbbbbbbbb baaaaaaaaaaab baaaaaaaaaaab baaaaaaaaaaab baaaaaaaaaaab baaaaaaaaaaab baaaaaaaaaaab baaaaaaaaaaab "
     "baaaaaaaaaaab baaaaaaaabaab baaaaaaaabaab baaaaaaaaabbb bbbbbbbbbbbbb|"
     "bbbbbbbbbbbbb baaaaaaaaaaab baaaaaaaaaaab baaaaaaaaaaab baaaaaaaaaaab baaaaaaaaaaab baaaaaaaaaaab baaaaaaaaaaab "
     "baaaaaaaaaaab baaaaaaaabaab baaaaaaaabaab baaaaaaaaabbb bbbbbbbbbbbbb|"
     "bbbbbbbbbbbbb bbbbbbbbbbbbb bbbbbbbbbbbbb bbbbbbbbbbbbb bbbbbbbbbbbbb bbbbbbbbbbbbb bbbbbbbbbbbbb bbbbbbbbbbbbb "
     "bbbbbbbbbbbbb bbbbbbbbbbbbb bbbbbbbbbbbbb bbbbbbbbbbbbb bbbbbbbbbbbbb"},
    {"cane_farm", "Sugar cane farm", "Sugar cane on sand between water rows", "Farms", 13, 3, 11,
     "bbbbbbbbbbbbb bbbbbbbbbbbbb bbbbbbbbbbbbb bbbbbbbbbbbbb bbbbbbbbbbbbb bbbbbbbbbbbbb bbbbbbbbbbbbb bbbbbbbbbbbbb "
     "bbbbbbbbbbbbb bbbbbbbbbbbbb bbbbbbbbbbbbb|"
     "lllllllllllll lzzzzzzzzzzzl lwwwwwwwwwwwl lzzzzzzzzzzzl lzzzzzzzzzzzl lwwwwwwwwwwwl lzzzzzzzzzzzl lzzzzzzzzzzzl "
     "lwwwwwwwwwwwl lzzzzzzzzzzzl lllllllllllll|"
     "N...........N .RRRRRRRRRRR. .aaaaaaaaaaa. .RRRRRRRRRRR. .RRRRRRRRRRR. .aaaaaaaaaaa. .RRRRRRRRRRR. .RRRRRRRRRRR. "
     ".aaaaaaaaaaa. .RRRRRRRRRRR. N...........N"},
    {"melon_farm", "Pumpkin and melon farm", "Pumpkin and melon stems on wet farmland, the fruit grows on the dirt rows", "Farms", 13, 4, 12,
     "bbbbbbbbbbbbb bbbbbbbbbbbbb bbbbbbbbbbbbb bbbbbbbbbbbbb bbbbbbbbbbbbb bbbbbbbbbbbbb bbbbbbbbbbbbb bbbbbbbbbbbbb "
     "bbbbbbbbbbbbb bbbbbbbbbbbbb bbbbbbbbbbbbb bbbbbbbbbbbbb|"
     "lllllllllllll ltttttttttttl lfffffffffffl lwwwwwwwwwwwl lfffffffffffl ltttttttttttl ltttttttttttl lfffffffffffl "
     "lwwwwwwwwwwwl lfffffffffffl ltttttttttttl lllllllllllll|"
     "FFFFFFFFFFFFF FaaaaaaaaaaaF FxxxxxxxxxxxF FaaaaaaaaaaaF FxxxxxxxxxxxF FaaaaaaaaaaaF FaaaaaaaaaaaF FyyyyyyyyyyyF "
     "FaaaaaaaaaaaF FyyyyyyyyyyyF FaaaaaaaaaaaF FFFFFFaFFFFFF|"
     "N...........N .aaaaaaaaaaa. .aaaaaaaaaaa. .aaaaaaaaaaa. .aaaaaaaaaaa. .aaaaaaaaaaa. .aaaaaaaaaaa. .aaaaaaaaaaa. "
     ".aaaaaaaaaaa. .aaaaaaaaaaa. .aaaaaaaaaaa. N...........N"},
    {"enchanting", "Enchanting room", "An enchanting table with 15 bookshelves around it for level 30 enchants", "Useful", 9, 9, 9,
     "bbbbbbbbb bPPPPPPPb bPPPPPPPb bPPPPPPPb bPPPPPPPb bPPPPPPPb bPPPPPPPb bPPPPPPPb bbbbbbbbb|"
     "LbbbbbbbL baaaaaaab baKKKKKab baKaaaKab baKaEaKab baKaaaKab baKKaKKab baaaaaaab LbbLaLbbL|"
     "LbbbgbbbL baaaaaaab baNaaaNab baaaaaaab gaaaaaaag baaaaaaab baNaaaNab baaaaaaab LbbLaLbbL|"
     "LbbbgbbbL baaaaaaab baaaaaaab baaaaaaab gaaaaaaag baaaaaaab baaaaaaab baaaaaaab LbbLbLbbL|"
     "LbbbbbbbL baaaaaaab baaaaaaab baaaaaaab baaaaaaab baaaaaaab baaaaaaab baaaaaaab LbbbbbbbL|"
     "eeeeeeeee ePPPPPPPe ePPPPPPPe ePPPPPPPe ePPPZPPPe ePPPPPPPe ePPPPPPPe ePPPPPPPe eeeeeeeee|"
     "......... .eeeeeee. .ePPPPPe. .ePPPPPe. .ePPPPPe. .ePPPPPe. .ePPPPPe. .eeeeeee. .........|"
     "......... ......... ..eeeee.. ..ePPPe.. ..ePPPe.. ..ePPPe.. ..eeeee.. ......... .........|"
     "......... ......... ......... ...eee... ...ePe... ...eee... ......... ......... ........."},
    {"storage", "Storage room", "A wall of chests, barrels on the sides and a crafting table", "Useful", 11, 8, 9,
     "ccccccccccc cPPPPPPPPPc cPPPPPPPPPc cPPPPPPPPPc cPPPPPPPPPc cPPPPPPPPPc cPPPPPPPPPc cPPPPPPPPPc ccccccccccc|"
     "LcccccccccL cCCCCCCCCCc craaaaaaarc craaaaaaarc craaakaaarc craaaaaaarc craaaaaaarc caaaaaaaaac LcccLaLcccL|"
     "LPPPPPPPPPL PCCCCCCCCCP PraaaaaaarP PraaaaaaarP PraaaNaaarP PraaaaaaarP PraaaaaaarP PaaaaaaaaaP LPggLaLggPL|"
     "LPPPPPPPPPL PaaaaaaaaaP PaaaaaaaaaP PaaaaaaaaaP PNaaaaaaaNP PaaaaaaaaaP PaaaaaaaaaP PaaaaaaaaaP LPggLPLggPL|"
     "LPPPPPPPPPL PaaaaaaaaaP PaaaaaaaaaP PaaaaaaaaaP PaaaaaaaaaP PaaaaaaaaaP PaaaaaaaaaP PaaaaaaaaaP LPPPPPPPPPL|"
     "VVVVVVVVVVV XXXXXXXXXXX PaaaaaaaaaP PaaaaaaaaaP PaaaaaaaaaP PaaaaaaaaaP PaaaaaaaaaP XXXXXXXXXXX VVVVVVVVVVV|"
     "........... ........... VVVVVVVVVVV XXXXXXXXXXX PaaaaaaaaaP XXXXXXXXXXX VVVVVVVVVVV ........... ...........|"
     "........... ........... ........... ........... VVVVVVVVVVV ........... ........... ........... ..........."},
};

}
