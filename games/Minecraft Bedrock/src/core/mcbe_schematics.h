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
    {'a', "air", 0, 0, 0},                    {'c', "cobblestone", 128, 128, 128},      {'M', "mossy_cobblestone", 105, 125, 95},
    {'b', "stone_bricks", 122, 122, 122},     {'m', "smooth_stone", 165, 165, 165},     {'p', "oak_planks", 184, 148, 95},
    {'P', "spruce_planks", 115, 85, 50},      {'l', "oak_log", 110, 85, 50},            {'L', "spruce_log", 65, 48, 30},
    {'Q', "dark_oak_log", 55, 40, 25},        {'W', "white_concrete", 225, 228, 230},   {'G', "glass", 200, 230, 245},
    {'g', "glass_pane", 170, 220, 240},       {'T', "iron_bars", 150, 150, 155},        {'B', "brick_block", 150, 75, 60},
    {'s', "sandstone", 215, 200, 145},        {'S', "cut_sandstone", 228, 214, 160},    {'z', "sand", 220, 210, 160},
    {'Z', "snow", 245, 250, 250},             {'J', "packed_ice", 140, 175, 230},       {'e', "grass_block", 95, 160, 60},
    {'t', "dirt", 125, 90, 60},               {'_', "grass_path", 150, 125, 70},        {'f', "farmland", 110, 75, 45},
    {'%', "soul_sand", 85, 65, 50},           {'w', "water", 50, 110, 230},             {'~', "lava", 230, 90, 20},
    {'o', "obsidian", 40, 20, 60},            {'i', "iron_block", 220, 220, 225},       {'*', "beacon", 110, 235, 235},
    {'H', "hay_block", 200, 170, 40},         {'K', "bookshelf", 125, 85, 60},          {'O', "sea_lantern", 190, 225, 215},
    {'E', "enchanting_table", 150, 40, 60},
    {'q', "oak_leaves", 60, 125, 40, "[\"persistent_bit\"=true]"},
    {'Y', "cherry_leaves", 240, 170, 205, "[\"persistent_bit\"=true]"},
    {'-', "oak_slab", 200, 165, 110},         {',', "spruce_slab", 130, 98, 60},        {'n', "stone_brick_slab", 140, 140, 140},
    {'V', "spruce_stairs", 100, 74, 44, "[\"weirdo_direction\"={w0},\"upside_down_bit\"=false]"},
    {'A', "spruce_stairs", 100, 74, 44, "[\"weirdo_direction\"={w2},\"upside_down_bit\"=false]"},
    {'>', "spruce_stairs", 100, 74, 44, "[\"weirdo_direction\"={w3},\"upside_down_bit\"=false]"},
    {'<', "spruce_stairs", 100, 74, 44, "[\"weirdo_direction\"={w1},\"upside_down_bit\"=false]"},
    {')', "stone_brick_stairs", 130, 130, 130, "[\"weirdo_direction\"={w0},\"upside_down_bit\"=false]"},
    {'(', "stone_brick_stairs", 130, 130, 130, "[\"weirdo_direction\"={w2},\"upside_down_bit\"=false]"},
    {'F', "oak_fence", 170, 135, 85},
    {']', "fence_gate", 170, 135, 85, "[\"minecraft:cardinal_direction\"={c0},\"in_wall_bit\"=false,\"open_bit\"=false]"},
    {'u', "warped_fence_gate", 40, 140, 130, "[\"open_bit\"=true]"},
    {'8', "spruce_door", 95, 70, 40, "[\"minecraft:cardinal_direction\"={c0},\"door_hinge_bit\"=false,\"open_bit\"=false,\"upper_block_bit\"=false]"},
    {'9', "spruce_door", 95, 70, 40, "[\"minecraft:cardinal_direction\"={c0},\"door_hinge_bit\"=false,\"open_bit\"=false,\"upper_block_bit\"=true]"},
    {'N', "lantern", 255, 200, 90},
    {'^', "lantern", 255, 200, 90, "[\"hanging\"=true]"},
    {'&', "campfire", 240, 120, 40},
    {'d', "bed", 180, 40, 40, "[\"direction\"={d3},\"head_piece_bit\"=false]"},
    {'D', "bed", 235, 235, 235, "[\"direction\"={d3},\"head_piece_bit\"=true]"},
    {'k', "crafting_table", 150, 100, 60},
    {'U', "furnace", 100, 100, 100, "[\"minecraft:cardinal_direction\"={c0}]"},
    {'C', "chest", 170, 115, 45, "[\"minecraft:cardinal_direction\"={c0}]"},
    {'r', "barrel", 140, 100, 55, "[\"facing_direction\"=1]"},
    {'h', "hopper", 75, 75, 80},
    {':', "hopper", 75, 75, 80, "[\"facing_direction\"={f0}]"},
    {'1', "fletching_table", 200, 180, 130},  {'2', "composter", 120, 90, 50},          {'3', "cartography_table", 110, 90, 70},
    {'4', "smithing_table", 60, 60, 70},      {'5', "brewing_stand", 180, 170, 90},
    {'6', "cauldron", 70, 70, 75, "[\"cauldron_liquid\"=\"water\",\"fill_level\"=6]"},
    {'7', "frame", 150, 110, 70, "[\"facing_direction\"={f0}]"},
    {'=', "ladder", 160, 125, 70, "[\"facing_direction\"={f0}]"},
    {'@', "beehive", 200, 160, 80, "[\"direction\"={d0}]"},
    {'R', "reeds", 120, 200, 90},             {'x', "pumpkin_stem", 170, 170, 60},      {'y', "melon_stem", 110, 170, 60},
    {'X', "wheat", 140, 200, 70},             {'v', "carrots", 240, 140, 40},           {'#', "sweet_berry_bush", 60, 110, 60},
    {'0', "oak_sapling", 80, 150, 50},        {'!', "bamboo_sapling", 120, 170, 60},    {'$', "waterlily", 40, 120, 40},
    {'+', "nether_wart", 150, 30, 40},        {'[', "cactus", 60, 140, 60},             {';', "poppy", 220, 40, 40},
    {'`', "dandelion", 250, 220, 40},         {'I', "allium", 180, 110, 220},           {'j', "red_carpet", 175, 45, 45},
};

inline constexpr Build kBuilds[] = {
    {"house", "Small house", "A cozy wood house with a door, a bed, a furnace, a chest and lanterns", "Houses", 9, 8, 9,
     "......... .ccccccc. .cpppppc. .cpppppc. .cpppppc. .cpppppc. .cpppppc. .ccccccc. ....c....|"
     "......... .lpppppl. .pkUCdDp. .paaaaap. .pajjjap. .pajjjap. .praaarp. .lppappl. ....8....|"
     "......... .lpgggpl. .pNaaaap. .gaaaaag. .gaaaaag. .gaaaaag. .paaaaap. .lgpapgl. ....9^...|"
     "VVVVVVVVV .lpppppl. .paaaaap. .paaaaap. .paaaaap. .paaaaap. .paaaaap. .lpppppl. AAAAAAAAA|"
     "......... VVVVVVVVV .paaaaap. .paaaaap. .gaaaaag. .paaaaap. .paaaaap. AAAAAAAAA .........|"
     "......... ......... VVVVVVVVV .paaaaap. .paa^aap. .paaaaap. AAAAAAAAA ......... .........|"
     "......... ......... ......... VVVVVVVVV PPPPPPPPP AAAAAAAAA ......... ......... .........|"
     "......... ......... ......... ......... ,,,,,,,,, ......... ......... ......... ........."},
    {"cottage", "Cottage", "A stone and wood cottage with a fireplace, a chimney and a flower garden", "Houses", 11, 10, 11,
     "........... .ccccccccc. .cPPPPPPPc. .cPPPPPPPc. .cPPPPPPPc. .cPPPPPPPc. .cPPPPPPPc. .ccccccccc. .....c..... "
     ".eee._.eee. .eee._.eee.|"
     "........... .LMccccMML. .cakUrCdDM. .cBjjaaaac. .B&jjaaaaM. .MBjj<F>ac. .caaaaaarc. .LcccaMMcL. .....8..... "
     ".`I;...`I;. .I;`...I;`.|"
     "........... .LppgggppL. .gaNaaaaap. .pBaaaaaag. .BBaaaaaag. .pBaaa-aag. .gaaaaaaNp. .LggpapggL. .....9^.... "
     "........... ...........|"
     "VVVVVVVVVVV .LpppppppL. .paaaaaaap. .paaaaaaap. .BBaaaaaap. .paaaaaaap. .paaaaaaap. .LpppppppL. AAAAAAAAAAA "
     "........... ...........|"
     "........... VVVVVVVVVVV .paaaaaaap. .paaaaaaap. .Baaaaaaag. .paaaaaaap. .paaaaaaap. AAAAAAAAAAA ........... "
     "........... ...........|"
     "........... ........... VVVVVVVVVVV .paaaaaaap. .Baaa^aaap. .paaaaaaap. AAAAAAAAAAA ........... ........... "
     "........... ...........|"
     "........... ........... ........... VVVVVVVVVVV PBPPPPPPPPP AAAAAAAAAAA ........... ........... ........... "
     "........... ...........|"
     "........... ........... ........... ........... ,B,,,,,,,,, ........... ........... ........... ........... "
     "........... ...........|"
     "........... ........... ........... ........... .B......... ........... ........... ........... ........... "
     "........... ...........|"
     "........... ........... ........... ........... .&......... ........... ........... ........... ........... "
     "........... ..........."},
    {"log_cabin", "Log cabin", "A spruce log cabin with a porch, a fireplace and a smoking chimney", "Houses", 11, 10, 11,
     "........... .ccccccccc. .cPPPPPPPc. .cPPPPPPPc. ccPPPPPPPc. .cPPPPPPPc. .cPPPPPPPc. .ccccccccc. .PPPPPPPPP. "
     ".PPPPPPPPP. .....A.....|"
     "........... .lLLLLLLLl. .LaakUCdDL. .LcjjaaaaL. cc&jjaaaaL. .Lcjj<F>aL. .LaaaaaarL. .lLLLaLLLl. .F...8...F. "
     ".LFFF.FFFL. ...........|"
     "........... .lLgLgLgLl. .gaaaaaaaL. .Lcaaaaaag. cccaaaaaaL. .Lcaaa-aag. .gaaaaaaNL. .lLgLaLgLl. ...^.9.^... "
     ".L.......L. ...........|"
     "VVVVVVVVVVV .lLLLLLLLl. .LaaaaaaaL. .LaaaaaaaL. ccaaaaaaaL. .LaaaaaaaL. .LaaaaaaaL. .lLLLLLLLl. ,,,,,,,,,,, "
     ",,,,,,,,,,, ...........|"
     "........... VVVVVVVVVVV .PaaaaaaaP. .PaaaaaaaP. cPaaaaaaag. .PaaaaaaaP. .PaaaaaaaP. AAAAAAAAAAA ........... "
     "........... ...........|"
     "........... ........... VVVVVVVVVVV .PaaaaaaaP. cPaaa^aaaP. .PaaaaaaaP. AAAAAAAAAAA ........... ........... "
     "........... ...........|"
     "........... ........... ........... VVVVVVVVVVV cPPPPPPPPPP AAAAAAAAAAA ........... ........... ........... "
     "........... ...........|"
     "........... ........... ........... ........... c,,,,,,,,,, ........... ........... ........... ........... "
     "........... ...........|"
     "........... ........... ........... ........... c.......... ........... ........... ........... ........... "
     "........... ...........|"
     "........... ........... ........... ........... &.......... ........... ........... ........... ........... "
     "........... ..........."},
    {"starter_base", "Starter base", "A small house with a bed, furnaces and chests, next to a fenced crop field", "Houses", 15, 8, 9,
     "............... .ccccccclllllll .cpppppclfffffl .cpppppclfffffl .cpppppclffwffl .cpppppclfffffl .cpppppclfffffl "
     ".ccccccclllllll ....c..........|"
     "............... .lccccclFFFFFFF .ckUUCCcFXXXXXF .caaaaacFvvvvvF .caaaaacFXX$XXF .cdDaaacFvvvvvF .caaaarcFXXXXXF "
     ".lccacclFFF]FFF ....8..........|"
     "............... .lpgpgpl......N .pNaaaap....... .paaaaap....... .gaaaaag....... .paaaaap....... .paaaaNp....... "
     ".lgpapglN.....N ....9..........|"
     "VVVVVVVVV...... .lpppppl....... .paaaaap....... .paaaaap....... .paaaaap....... .paaaaap....... .paaaaap....... "
     ".lpppppl....... AAAAAAAAA......|"
     "............... VVVVVVVVV...... .paaaaap....... .paaaaap....... .paaaaap....... .paaaaap....... .paaaaap....... "
     "AAAAAAAAA...... ...............|"
     "............... ............... VVVVVVVVV...... .paaaaap....... .paa^aap....... .paaaaap....... AAAAAAAAA...... "
     "............... ...............|"
     "............... ............... ............... VVVVVVVVV...... PPPPPPPPP...... AAAAAAAAA...... ............... "
     "............... ...............|"
     "............... ............... ............... ............... ,,,,,,,,,...... ............... ............... "
     "............... ..............."},
    {"stone_house", "Stone house", "Stone and wood walls with a door, two beds, a chest and a crafting table", "Houses", 13, 9, 11,
     "............. .bbbbbbbbbbb. .bpppppppppb. .bpppppppppb. .bpppppppppb. .bpppppppppb. .bpppppppppb. .bpppppppppb. "
     ".bpppppppppb. .bbbbbbbbbbb. ......b......|"
     "............. .LbbbbLbbbbL. .bkrCaaaadDb. .baaaaaaadDb. .baaajjjaaab. .baaajjjaaab. .baaajjjaaab. .bKaaaaaaaab. "
     ".bKaaaaaaaNb. .LbbbLaLbbbL. ......8......|"
     "............. .LbggbLbggbL. .bNaaaaaaaab. .baaaaaaaaab. .gaaaaaaaaag. .gaaaaaaaaag. .gaaaaaaaaag. .bKaaaaaaaab. "
     ".bKaaaaaaaab. .LbggLaLggbL. ......9......|"
     "............. .LbggbLbggbL. .baaaaaaaaab. .baaaaaaaaab. .gaaaaaaaaag. .gaaaaaaaaag. .gaaaaaaaaag. .baaaaaaaaab. "
     ".bNaaaaaaaab. .LbggLbLggbL. .............|"
     "............. .LPPPPLPPPPL. .PaaaaaaaaaP. .PaaaaaaaaaP. .PaaaaaaaaaP. .PaaaaaaaaaP. .PaaaaaaaaaP. .PaaaaaaaaaP. "
     ".PaaaaaaaaaP. .LPPPPPPPPPL. .............|"
     ",,,,,,,,,,,,, PPPPPPPPPPPPP .PaaaaaaaaaP. .PaaaaaaaaaP. .PaaaaaaaaaP. .PaaaaaaaaaP. .PaaaaaaaaaP. .PaaaaaaaaaP. "
     ".PaaaaaaaaaP. PPPPPPPPPPPPP ,,,,,,,,,,,,,|"
     "............. ............. ,,,,,,,,,,,,, PPPPPPPPPPPPP .PaaaaaaaaaP. .gaaaaaaaaag. .PaaaaaaaaaP. PPPPPPPPPPPPP "
     ",,,,,,,,,,,,, ............. .............|"
     "............. ............. ............. ............. ,,,,,,,,,,,,, PPPPPPPPPPPPP ,,,,,,,,,,,,, ............. "
     "............. ............. .............|"
     "............. ............. ............. ............. ............. ,,,,,,,,,,,,, ............. ............. "
     "............. ............. ............."},
    {"two_floor_house", "Two-floor house", "Two floors joined by a ladder, with a bed upstairs", "Houses", 11, 12, 11,
     "........... .ccccccccc. .cpppppppc. .cpppppppc. .cpppppppc. .cpppppppc. .cpppppppc. .cpppppppc. .cpppppppc. "
     ".ccccccccc. .....c.....|"
     "........... .QpppppppQ. .pkrCaaa=p. .paaaaaaap. .paaaaaaap. .paajjjaap. .pKajjjaap. .pKajjjaap. .pKaaaaaap. "
     ".QppQaQppQ. .....8.....|"
     "........... .QpggpggpQ. .paNaaaa=p. .paaaaaaap. .gaaaaaaag. .gaaaaaaag. .gKaaaaaag. .pKaaaaaap. .pKaaaaaap. "
     ".QggQaQggQ. .....9.....|"
     "........... .QpppppppQ. .paaaaaa=p. .paaaaaaap. .paaaaaaap. .paaaaaaap. .paaaaaaap. .paaaaaaap. .pNaaaaaap. "
     ".QppQpQppQ. ...........|"
     "........... .QQQQQQQQQ. .Qpppppp=Q. .QpppppppQ. .QpppppppQ. .QpppppppQ. .QpppppppQ. .QpppppppQ. .QpppppppQ. "
     ".QQQQQQQQQ. ...........|"
     "........... .QpppppppQ. .pKKaaaaap. .paaaaaaap. .pCajjjaap. .paajjjaap. .paajjjaap. .paaaaaaap. .praaaadDp. "
     ".QpppppppQ. ...........|"
     "........... .QpgpgpgpQ. .pNaaaaaap. .gaaaaaaag. .paaaaaaap. .gaaaaaaag. .paaaaaaap. .gaaaaaaag. .pNaaaaaap. "
     ".QpgpgpgpQ. ...........|"
     "........... .QpppppppQ. .paaaaaaap. .paaaaaaap. .paaaaaaap. .paaaaaaap. .paaaaaaap. .paaaaaaap. .paaaaaaap. "
     ".QpppppppQ. ...........|"
     ",,,,,,,,,,, ,PPPPPPPPP, ,PaaaaaaaP, ,PaaaaaaaP, ,PaaaaaaaP, ,PaaaaaaaP, ,PaaaaaaaP, ,PaaaaaaaP, ,PaaaaaaaP, "
     ",PPPPPPPPP, ,,,,,,,,,,,|"
     "........... ........... ..,,,,,,,.. ..,PPPPP,.. ..,PaaaP,.. ..,PaaaP,.. ..,PaaaP,.. ..,PPPPP,.. ..,,,,,,,.. "
     "........... ...........|"
     "........... ........... ........... ........... ....,,,.... ....,P,.... ....,,,.... ........... ........... "
     "........... ...........|"
     "........... ........... ........... ........... ........... .....,..... ........... ........... ........... "
     "........... ..........."},
    {"modern_house", "Modern house", "A white two-floor house with big glass walls, stairs inside and a small pool", "Houses", 13, 9, 15,
     "............. ............. .mmmmmmmmmm.. .mmmmmmmmmm.. .mmmmmmmmmm.. .mmmmmmmmmm.. .mmmmmmmmmm.. .mmmmmmmmmm.. "
     ".mmmmmmmmmm.. .mmmmmmmmmm.. eeeeemmmmmmm. eeeeemmmmmmm. eeeeemmmmmmm. eeeeemmmmmmm. eeeeemmmmmmm.|"
     "............. ............. .WWWWWWWWWW.. .Wa>aaakUCW.. .WaaaaaaaaG.. .W<ajjjaaaG.. .W<ajjjaaaG.. .W<ajjjaaaG.. "
     ".WaaaaaaaaW.. .WGGGaGGGGW.. .....8....... `...I.GGGGGG. ..l...GwwwwG. ;.....GwwwwG. .I..`.GGGGGG.|"
     "............. ............. .WWGGGGGGWW.. .Waa>aaaaaW.. .GaaaaaaaaG.. .GaaaaaaaaG.. .GaaaaaaaaG.. .GaaaaaaaaG.. "
     ".WaaaaaaaaW.. .WGGGaGGGGW.. .....9....... ............. ..l.......... ............. .............|"
     "............. ............. .WWWWWWWWWW.. .Waaa>aaaaW.. .WaaaaaaaaG.. .WaaaaaaaaG.. .WaaaaaaaaG.. .WaaaaaaaaG.. "
     ".WaaaaaaaaW.. .WGGGGGGGGW.. ............. .qqq......... .qqq......... .qqq......... .............|"
     "............. WWWWWWWWWWWWW WWWWWWWWWWWWW WWWWaa>WOWWWW WWWWWWWWWWWWW WWWWWWWWWWWWW WWWOWWWWOWWWW WWWWWWWWWWWWW "
     "WWWWWWWWWWWW. WWWWWWWWWWWW. WWWWWWWWWWWW. ..q.......... .qqq......... ..q.......... .............|"
     "............. ..PPPPPPPPPPP ..PaggaaadDCG ..PgaaaaaaaaG ..PaggaaaaaaG ..PaaaaaaaaaG ..PKKaaaNaaaG ..PGGGGGGGGGP "
     "............. ............. ............. ............. ............. ............. .............|"
     "............. ..PGGGGGGGGGP ..GaaaaaaaaaG ..GaaaaaaaaaG ..GaaaaaaaaaG ..GaaaaaaaaaG ..GKKaaaaaaaG ..PGGGGGGGGGP "
     "............. ............. ............. ............. ............. ............. .............|"
     "............. ..PPPPPPPPPPP ..PaaaaaaaaaG ..PaaaaaaaaaG ..PaaaaaaaaaG ..PaaaaaaaaaG ..PaaaaaaaaaG ..PGGGGGGGGGP "
     "............. ............. ............. ............. ............. ............. .............|"
     ".WWWWWWWWWWWW .WWWWWWWWWWWW .WWWWWWWWWWWW .WWWWWWWWWWWW .WWWWWOWWWOWW .WWWWWWWWWWWW .WWWWWWWWWWWW .WWWWWWWWWWWW "
     ".WWWWWWWWWWWW ............. ............. ............. ............. ............. ............."},
    {"medieval_house", "Medieval house", "A stone ground floor with a timber upper floor, beds upstairs and a ladder", "Houses", 11, 13, 11,
     "........... ........... .ccccccccc. .cPPPPPPPc. .cPPPPPPPc. .cPPPPPPPc. .cPPPPPPPc. .cPPPPPPPc. .ccccccccc. "
     ".....c..... ...........|"
     "........... ........... .bcMccMccb. .cUkCraa=c. .caaaaaaaM. .caa<F>aac. .caaaaaaac. .cKaaaaaaM. .bMccaMccb. "
     ".....8..... ...........|"
     "........... ........... .bccgggcMb. .caaaaaa=c. .caaaaaaac. .gaaa-aaag. .caaaaaaac. .cKaaaaaaM. .bggcacggb. "
     ".....9..... ...........|"
     "........... ........... .bcccccMcb. .caaaaaa=c. .caaaaaaac. .caaaaaaaM. .ca^aaa^aM. .caaaaaaac. .bcMcccMcb. "
     "........... ...........|"
     "........... .PPPPPPPPP. .PPPPPPPPP. .PPPPPPP=P. .PPPPPPPPP. .PPPPPPPPP. .PPPPPPPPP. .PPPPPPPPP. .PPPPPPPPP. "
     ".PPPPPPPPP. ...........|"
     "........... .QWWWQWWWQ. .WdDCaaaaW. .WdDaaaaaW. .WaaaaaaaW. .QaajjjaaQ. .WaajjjaaW. .WaajjjaaW. .WNaaaaaNW. "
     ".QWWWQWWWQ. ...........|"
     "........... .QWgWQWgWQ. .WaaaaaaaW. .gaaaaaaag. .WaaaaaaaW. .QaaaaaaaQ. .WaaaaaaaW. .gaaaaaaag. .WaaaaaaaW. "
     ".QWgWQWgWQ. ...........|"
     "VVVVVVVVVVV .QWWWQWWWQ. .WaaaaaaaW. .WaaaaaaaW. .WaaaaaaaW. .QaaaaaaaQ. .WaaaaaaaW. .WaaaaaaaW. .WaaaaaaaW. "
     ".QWWWQWWWQ. AAAAAAAAAAA|"
     "........... VVVVVVVVVVV .WaaaaaaaW. .WaaaaaaaW. .WaaaaaaaW. .QaaaaaaaQ. .WaaaaaaaW. .WaaaaaaaW. .WaaaaaaaW. "
     "AAAAAAAAAAA ...........|"
     "........... ........... VVVVVVVVVVV .WaaaaaaaW. .WaaaaaaaW. .QaaaaaaaQ. .WaaaaaaaW. .WaaaaaaaW. AAAAAAAAAAA "
     "........... ...........|"
     "........... ........... ........... VVVVVVVVVVV .WaaaaaaaW. .QaaaaaaaQ. .WaaaaaaaW. AAAAAAAAAAA ........... "
     "........... ...........|"
     "........... ........... ........... ........... VVVVVVVVVVV PPPPPPPPPPP AAAAAAAAAAA ........... ........... "
     "........... ...........|"
     "........... ........... ........... ........... ........... ,,,,,,,,,,, ........... ........... ........... "
     "........... ..........."},
    {"desert_house", "Desert house", "A sandstone house with a flat roof terrace you reach by ladder", "Houses", 11, 8, 11,
     "........... .sssssssss. .sSSSSSSSs. .sSSSSSSSs. .sSSSSSSSs. .sSSSSSSSs. .sSSSSSSSs. .sssssssss. .....s..... "
     "z.........z ...........|"
     "........... .SsssssssS. .sdDCkUa=s. .saaaaaaas. .sajjjjaas. .sajjjjaas. .sraaaaars. .SsssasssS. .....8..... "
     "[.........[ ...........|"
     "........... .SsgsgsgsS. .saaaaaa=s. .saaaaaaas. .gaaaaaaag. .saaaaaaas. .sNaaaaaas. .SsgsasgsS. .....9^.... "
     "[.......... ...........|"
     "........... .SsssssssS. .saaaaaa=s. .saaaaaaas. .saaaaaaas. .saaaaaaas. .saaaaaaas. .SsssssssS. ....SSS.... "
     "........... ...........|"
     "........... .SSSSSSSSS. .Sssssss=S. .SsssssssS. .SsssssssS. .SsssssssS. .SsssssssS. .SSSSSSSSS. ........... "
     "........... ...........|"
     "........... .s.s.s.s.s. ........... .s.F..F..s. ........... .s.F..F..s. ........... .s.s.s.s.s. ........... "
     "........... ...........|"
     "........... .N.......N. ........... ...F..F.... ........... ...F..F.... ........... .N.......N. ........... "
     "........... ...........|"
     "........... ........... ........... ...,,,,.... ...,,,,.... ...,,,,.... ........... ........... ........... "
     "........... ..........."},
    {"snow_house", "Snow house", "A round snow house with a tunnel door, a bed and a warm lantern", "Houses", 11, 6, 13,
     "........... ...ZZZZZ... ..ZZZZZZZ.. .ZZZZZZZZZ. .ZZZZZZZZZ. .ZZZZZZZZZ. .ZZZZZZZZZ. .ZZZZZZZZZ. ..ZZZZZZZ.. "
     "...ZZZZZ... ....ZZZ.... ....ZZZ.... .....Z.....|"
     "........... ...JJJJJ... ..JJdDUJJ.. .JJCaaakJJ. .JaajjjaaJ. .JaajjjaaJ. .JaajjjaaJ. .JJraaarJJ. ..JJaaaJJ.. "
     "...JJaJJ... ....ZaZ.... ....ZaZ.... .....8.....|"
     "........... ...ZZZZZ... ..ZZaaaZZ.. .ZZaaaaNZZ. .ZaaaaaaaZ. .gaaaaaaag. .ZaaaaaaaZ. .ZZaaaaaZZ. ..ZZaaaZZ.. "
     "...ZZaZZ... ....ZaZ.... ....ZaZ.... .....9.....|"
     "........... ....ZZZ.... ...ZZaZZ... ..ZZaaaZZ.. .ZZaaaaaZZ. .ZaaaaaaaZ. .ZZaaaaaZZ. ..ZZaaaZZ.. ...ZZaZZ... "
     "....ZZZ.... ....ZZZ.... ....ZZZ.... ...........|"
     "........... ........... ....ZZZ.... ...ZZaZZ... ..ZZaaaZZ.. ..Zaa^aaZ.. ..ZZaaaZZ.. ...ZZaZZ... ....ZZZ.... "
     "........... ........... ........... ...........|"
     "........... ........... ........... ....ZZZ.... ...ZZZZZ... ...ZZZZZ... ...ZZZZZ... ....ZZZ.... ........... "
     "........... ........... ........... ..........."},
    {"treehouse", "Treehouse", "A hut in a big oak tree, climb the ladder on the trunk to get in", "Houses", 13, 17, 13,
     "............. ............. ..F.......F.. ............. ......l...... ....lll...... .....lll..... .....=l...... "
     "............. ............. ..F.......F.. ............. .............|"
     "............. ............. ..F.......F.. ............. ............. .....ll...... .....ll...... .....=....... "
     "............. ............. ..F.......F.. ............. .............|"
     "............. ............. ..F.......F.. ............. ............. .....ll...... .....ll...... .....=....... "
     "............. ............. ..F.......F.. ............. .............|"
     "............. ............. ..F.......F.. ............. ............. .....ll...... .....ll...... .....=....... "
     "............. ............. ..F.......F.. ............. .............|"
     "............. ............. ..F.......F.. ............. ............. .....ll...... .....ll...... .....=....... "
     "............. ............. ..F.......F.. ............. .............|"
     "............. ............. ..F.......F.. ............. ............. .....ll...... .....ll...... .....=....... "
     "............. ............. ..F.......F.. ............. .............|"
     "............. ............. ..F.......F.. ............. ............. .....ll...... ..^..ll...^.. .....=....... "
     "............. ............. ..F.......F.. ............. .............|"
     "............. .PPPPPPPPPPP. .PPPPPPPPPPP. .PPPPPPPPPPP. .PPPPPPPPPPP. .PPPPllPPPPP. .PPPPllPPPPP. .PPPP=PPPPPP. "
     ".PPPPPPPPPPP. .PPPPPPPPPPP. .PPPPPPPPPPP. .PPPPPPPPPPP. .............|"
     "............. .FFFFFFFFFFF. .F.........F. .F.lpppppl.F. .F.pCaadDp.F. .F.pallaap.F. .F.pallaap.F. .F.paaaaap.F. "
     ".F.pkaaaNp.F. .F.lppappl.F. .F.........F. .FFFFFFFFFFF. .............|"
     "............. .N.........N. ............. ...lpgpgpl... ...paaaaap... ...gallaag... ...pallaap... ...gaaaaag... "
     "...pNaaaap... ...lppappl... ............. .N.........N. .............|"
     "............. ............. ............. ...lpppppl... ...paaaaap... ...pallaap... ...pallaap... ...paaaaap... "
     "...paaaaap... ...lpppppl... ............. ............. .............|"
     "............. ....qqqq..... ...q.qqqqqq.. ..qpppppppq.. .qqpppppppqq. .qqppllppp.q. .qqppllpppqq. ..qpppppppqq. "
     ".qqpppppppqq. ..qpppppppq.. ..qqqqqqqqq.. ....qqqqq.... .............|"
     ".....qqq..... ...qqqqqqq... ..qqqqqqq.q.. .qqqqqq.qqq.. ...qlqql.qqq. qqqqqllqqq.qq qqqqqllqqqqqq qqqqqqqqlqqqq "
     ".qqqqqqqqqqq. .qqqqqqqqqqq. ..qqqqqqqqq.. ...qqqqqqq... .....qqq.....|"
     ".....qqq..... ....qqq.q.... ..qqqq.qqqq.. .qqlq.qqlqqq. .qqqq.qqqqqq. qqqqqllqqqq.q qqqqqllqqqqqq qqqqqqqqqqqqq "
     ".qqqqqqqqlq.. .qq.qqqqqqqq. ..qqqqqqq.q.. ...qqqqqqq... .....qqq.....|"
     "............. ....qqqqq.... ..qqqqqqqqq.. ..qqqqqqqqq.. .qqqqqqqqqqq. .qqq.qqqqqqq. .qqqq.qqqqqq. .qqqqqqqqqq.. "
     ".qqqqqqqqqqq. ..qqqqqqqqq.. ..qqqqqqqqq.. ....qqqqq.... .............|"
     "............. ............. ....qqqqq.... ...q.qqqqq... ..qqqqqqqqq.. ..qqqqqqqqq.. ..qqqqqqqq... ..qqqqqq.qq.. "
     "..qqqq.qqqq.. ...qqqqqqq... ....qqq.q.... ............. .............|"
     "............. ............. ............. ......q...... .....q.qq.... ....qqqqq.... ....qqqqq.... ....qqqqq.... "
     "....qqqq..... ......q...... ............. ............. ............."},
    {"tower", "Watchtower", "Stone tower with a ladder inside and a roofed lookout on top", "Houses", 7, 16, 7,
     "....... .ccccc. .cbbbc. .cbbbc. .cbbbc. .ccccc. ...c...|"
     "....... .bcccb. .c=aac. .caaac. .caaNc. .bcacb. ...8...|"
     "....... .bcccb. .c=aaM. .caaac. .caaac. .bcacb. ...9...|"
     "....... .bccMb. .c=aac. .caaac. .caaaM. .bcccb. .......|"
     "....... .bcMgb. .c=aac. .gaaag. .MaaaM. .bMccb. .......|"
     "....... .bcccb. .c=aac. .caaaM. .caaac. .bMcMb. .......|"
     "....... .bccMb. .c=aac. .Maaac. .caaac. .bcccb. .......|"
     "....... .bMcgb. .c=aac. .gaaag. .caaac. .bcgcb. .......|"
     "....... .bMMMb. .c=aac. .caaac. .Maaac. .bMMcb. .......|"
     "PPPPPPP PPPPPPP PP=PPPP PPPPPPP PPPPPPP PPPPPPP PPPPPPP|"
     "LFFFFFL FaaaaaF FaaaaaF FaaaaaF FaaaaaF FaaaaaF LFFFFFL|"
     "LaaaaaL aaaaaaa aaaaaaa aaaaaaa aaaaaaa aaaaaaa LaaaaaL|"
     "VVVVVVV >aaaaa< >aaaaa< >aaaaa< >aaaaa< >aaaaa< AAAAAAA|"
     "....... .VVVVV. .>aaa<. .>a^a<. .>aaa<. .AAAAA. .......|"
     "....... ....... ..VVV.. ..>P<.. ..AAA.. ....... .......|"
     "....... ....... ....... ...,... ....... ....... ......."},
    {"small_castle", "Small castle", "Four towers with ladders, walls you can walk on and a gate", "Houses", 19, 12, 19,
     "bbbbb.........bbbbb bbbbbbbbMccbbbbbbbb bbbbbbbcbbMcbbbbbbb bbbbb...._....bbbbb bbbbb...._....bbbbb "
     ".bb...b.._..b...bb. .bb......_......bb. .bb......_......bb. .bbH....._.....kMb. .bbH..b.._..b..Ccc. "
     ".cb......_.....rbb. .cb......_......cc. .bb......_......bb. .bc......_......bb. bbbbb...._....bbbbb "
     "bbbbb...._....bbbbb bbbbbbbM___cbbbbbbb bbbbbbbb___Mbbbbbbb bbbbb.........bbbbb|"
     "bbbbb.........bbbMb b=aabbbbbbbbbbb=aab baaabbMbbbbbbbbaaab baaNa.........aaaNb Mbbbb.........bbMMb "
     ".bb...F.....F...bb. .bb.............bb. .bb.............bb. .MbH............bb. .cb...F.....F...bb. "
     ".bb.............bM. .bb.............bb. .bb.............bb. .bb.............bb. bbbbb.........bMbbb "
     "M=aaa.........a=aab MaaabbbbaaabbMbaaac baaNbbMbaaabbbbaaNb bbbbb.........bMcbb|"
     "bbbcc.........bbbbb b=aacbbcbbbbbbb=aab baaabMMbMbbbbbbaaab baaaa.........aaaab bbbbb.........bbcbb "
     ".bc...N.....N...bb. .bb.............bb. .bb.............bb. .bb.............bb. .bb...N.....N...bb. "
     ".bb.............bb. .bb.............bb. .bb.............bc. .bb.............Mb. bbbMM.........bbbbb "
     "b=aaa.........a=aab MaaabccbaaabMbbaaaM baaabbMbaaaMbbbaaab bbbbb.........bcbbb|"
     "bbTbb.........bbTbb b=aabbbbbMbbbbb=aab TaaaTbbbbcbbbbTaaaT baaab.........baaaM bbTbb.........MbTbb "
     ".bb.............bb. .bb.............Mb. .bb.............bb. .bb.............bM. .bb.............bb. "
     ".bb.............bb. .bb.............bb. .bb.............bb. .cb.............bc. bbTbb.........bbTbb "
     "b=aab.........b=aab TaaaTMbbaaacMbTaaaT caaaMbbMTTTbbbMaaab MbTMb.........bbTMb|"
     "bMMbb.........bcbbM b=aabbMbbbbbcbb=aab baaabbbMbbbbbbcaaab baaac.........baaab bMbbb.........bbbbM "
     ".bM.............bb. .bb.............bb. .bb.............bb. .bb.............bb. .cb.............Mb. "
     ".bb.............bb. .bb.............bb. .bb.............bb. .bb.............MM. bbcbb.........bbbbb "
     "c=aab.........b=aab baaabbbMbbbbbMMaaab baaabbbbbbbbMbbaaab bbbbc.........bbbMb|"
     "bbbbc.........bbbbb M=PPcMbbbbbMbbb=PPb cPPPMcbbbbbbbbbPPPb bPPPb.........bPPPb bbbbb.........bbMbM "
     ".MM.............bb. .Mb.............bb. .cb.............bb. .bb.............bc. .bb.............bb. "
     ".bb.............bM. .bb.............bb. .Mb.............bM. .bM.............cc. bbbMb.........bbMMb "
     "c=PPb.........M=PPb MPPPMbcbbbbbbbbPPPb bPPPbbbbbccbbbbPPPb bbbMM.........bbbbb|"
     "bcbbb.........Mbbcb b=aaMbbbbbMMbMb=aab baaaaaaaaaaaaaaaaac Maaac.........baaab Mbabb.........Mbabb "
     ".ba.............ab. .ba.............ab. .Ma.............ab. .ba.............ab. .ba.............ab. "
     ".ba.............ab. .ba.............ab. .ba.............ab. .ba.............ab. bbabb.........bbabb "
     "b=aab.........b=aab baaaaaaaaaaaaaaaaab baaabbbMbMbbbbMaaab bbbbb.........bbcbc|"
     "bbTbb.........bbTbb b=aabbacaMababb=aab TaaaaaaaaaaaaaaaaaT baaab.........baaab bbabM.........bbabc "
     ".ba.............ab. .aa.............aa. .ba.............ac. .aa.............aa. .ba.............ab. "
     ".aa.............aa. .ba.............ac. .aa.............aa. .Ma.............ab. bbaMb.........bbabb "
     "b=aab.........b=aab TaaaaaaaaaaaaaaaaaT caaabbababababbaaab MbTbc.........bbTbM|"
     "bMcbb.........bbbbb b=aaM.........b=aab Maaab.........baaab caaab.........baaab bMbbb.........Mbbbb "
     "................... ................... ................... ................... ................... "
     "................... ................... ................... ................... bbbMb.........bMcbb "
     "b=aab.........b=aaM baaab.........baaaM Maaab.........baaab bbbcb.........bbbbb|"
     "bbbbb.........bbbbb b=aab.........b=aab baaab.........baaaM caaab.........Maaab bbbMb.........bcbbb "
     "................... ................... ................... ................... ................... "
     "................... ................... ................... ................... cbbbb.........bbcbb "
     "b=aaM.........b=aab baaab.........baaab baaab.........baaab bbbbb.........bbbbb|"
     "bbbbb.........bbbbb b=bbb.........b=bbb bbbbb.........bbbbb bbbbb.........bbbbb bbbbb.........bbbbb "
     "................... ................... ................... ................... ................... "
     "................... ................... ................... ................... bbbbb.........bbbbb "
     "b=bbb.........b=bbb bbbbb.........bbbbb bbbbb.........bbbbb bbbbb.........bbbbb|"
     "M.b.b.........b.b.b ................... b...b.........b...b ................... b.b.c.........b.b.b "
     "................... ................... ................... ................... ................... "
     "................... ................... ................... ................... b.b.b.........b.b.b "
     "................... b...b.........b...M ................... b.b.b.........b.b.b"},
    {"farm", "Wheat farm", "Wheat around a water block, fenced in with a gate and lamps", "Farms", 11, 3, 11,
     "lllllllllll lfffffffffl lfffffffffl lfffffffffl lfffffffffl lffffwffffl lfffffffffl lfffffffffl lfffffffffl "
     "lfffffffffl lllllllllll|"
     "FFFFFFFFFFF FXXXXXXXXXF FXXXXXXXXXF FXXXXXXXXXF FXXXXXXXXXF FXXXX$XXXXF FXXXXXXXXXF FXXXXXXXXXF FXXXXXXXXXF "
     "FXXXXXXXXXF FFFFF]FFFFF|"
     "N....N....N ........... ........... ........... ........... N.........N ........... ........... ........... "
     "........... N.........N"},
    {"pen", "Animal pen", "A fenced field with a gate, hay and a small shelter; lead animals in with food", "Farms", 11, 3, 11,
     "FFFFFFFFFFF FHH6F.....F F.........F FF..F.....F F.........F F.........F F.........F F.........F F.........F "
     "F.........F FFFFF]FFFFF|"
     "F.........F .H..F...... ........... .F..F...... ........... ........... ........... ........... ........... "
     "........... F.........F|"
     "N.........N .,,,,...... .,,,,...... .,,,,...... ........... ........... ........... ........... ........... "
     "........... N.........N"},
    {"barn", "Barn", "A big barn with six stalls with gates; lead animals in with wheat and shut them in", "Farms", 15, 11, 13,
     "............... .ccccccccccccc. .cPPPPPPPPPPPc. .cPPPPPPPPPPPc. .cPPPPPPPPPPPc. .cPPPPPPPPPPPc. .cPPPPPPPPPPPc. "
     ".cPPPPPPPPPPPc. .cPPPPPPPPPPPc. .cPPPPPPPPPPPc. .cPPPPPPPPPPPc. .ccccccccccccc. ...............|"
     "............... .QPPPQPPPQPPPQ. .PHa6FHa6FHa6P. .PaaaFaaaFaaaP. .PF]FFF]FFF]FP. .aaaaaaaaaaaHP. .aaaaaaaaaaaHQ. "
     ".aaaaaaaaaaaCP. .PF]FFF]FFF]FP. .PaaaFaaaFaaaP. .P6aHF6aHF6aHP. .QPPPQPPPQPPPQ. ...............|"
     "............... .QPPPQPPPQPPPQ. .PaaaaaaaaaaaP. .PaaaaaaaaaaaP. .PNaaNaaaNaaNP. .aaaaaaaaaaaaP. .aaaaaaaaaaaHQ. "
     ".aaaaaaaaaaaaP. .PNaaNaaaNaaNP. .PaaaaaaaaaaaP. .PaaaaaaaaaaaP. .QPPPQPPPQPPPQ. ...............|"
     "............... .QPgPQPgPQPgPQ. .PaaaaaaaaaaaP. .PaaaaaaaaaaaP. .PaaaaaaaaaaaP. .aaaaaaaaaaaag. .aaaaaaaaaaaaQ. "
     ".aaaaaaaaaaaag. .PaaaaaaaaaaaP. .PaaaaaaaaaaaP. .PaaaaaaaaaaaP. .QPgPQPgPQPgPQ. ...............|"
     "VVVVVVVVVVVVVVV .QPPPQPPPQPPPQ. .PaaaaaaaaaaaP. .PaaaaaaaaaaaP. .PaaaaaaaaaaaP. .PaaaaaaaaaaaP. .QaaaaaaaaaaaQ. "
     ".PaaaaaaaaaaaP. .PaaaaaaaaaaaP. .PaaaaaaaaaaaP. .PaaaaaaaaaaaP. .QPPPQPPPQPPPQ. AAAAAAAAAAAAAAA|"
     "............... VVVVVVVVVVVVVVV .PaaaaaaaaaaaP. .PaaaaaaaaaaaP. .PaaaaaaaaaaaP. .PaaaaaaaaaaaP. .PaaaaaaaaaaaP. "
     ".PaaaaaaaaaaaP. .PaaaaaaaaaaaP. .PaaaaaaaaaaaP. .PaaaaaaaaaaaP. AAAAAAAAAAAAAAA ...............|"
     "............... ............... VVVVVVVVVVVVVVV .PaaaaaaaaaaaP. .PaaaaaaaaaaaP. .PaaaaaaaaaaaP. .PaaaaaaaaaaaP. "
     ".PaaaaaaaaaaaP. .PaaaaaaaaaaaP. .PaaaaaaaaaaaP. AAAAAAAAAAAAAAA ............... ...............|"
     "............... ............... ............... VVVVVVVVVVVVVVV .PaaaaaaaaaaaP. .PaaaaaaaaaaaP. .gaaaaaaaaaaag. "
     ".PaaaaaaaaaaaP. .PaaaaaaaaaaaP. AAAAAAAAAAAAAAA ............... ............... ...............|"
     "............... ............... ............... ............... VVVVVVVVVVVVVVV .PaaaaaaaaaaaP. .Paaaaa^aaaaaP. "
     ".PaaaaaaaaaaaP. AAAAAAAAAAAAAAA ............... ............... ............... ...............|"
     "............... ............... ............... ............... ............... VVVVVVVVVVVVVVV PPPPPPPPPPPPPPP "
     "AAAAAAAAAAAAAAA ............... ............... ............... ............... ...............|"
     "............... ............... ............... ............... ............... ............... ,,,,,,,,,,,,,,, "
     "............... ............... ............... ............... ............... ..............."},
    {"chicken_farm", "Chicken farm", "Throw eggs over the glass to get chickens; their eggs drop through the hoppers into the chests", "Farms", 4, 6, 14,
     "PPPP PPPP PPPP PPPP PPPP PPPP PPPP PPPP PPPP PPPP PPPP PPPP PPPP PPPP|"
     "lPPl P::P P::P P::P P::P P::P l::l P::P P::P P::P P::P l::l P::P .CC.|"
     "lGGl GaaG GaaG GaaG GaaG GaaG laal GaaG GaaG GaaG GaaG laal GGGG ....|"
     "lGGl GaaG GaaG GaaG GaaG GaaG laal GaaG GaaG GaaG GaaG laal .GG. ....|"
     "l..l .... .... .... .... .... l..l .... .... .... .... l..l .... ....|"
     "N..N .... .... .... .... .... N..N .... .... .... .... N..N .... ...."},
    {"tree_farm", "Tree farm", "Saplings on grass with lamps so they grow day and night; chop the trees and replant", "Farms", 13, 4, 13,
     "eeee_eee_eeee eeee_eee_eeee eeee_eee_eeee eeee_eee_eeee _____________ eeee_eee_eeee eeee_eee_eeee eeee_eee_eeee "
     "_____________ eeee_eee_eeee eeee_eee_eeee eeee_eee_eeee eeee_eee_eeee|"
     "............. ............. ..0...0...0.. ............. ....F...F.... ............. ..0...0...0.. ............. "
     "....F...F.... ............. ..0...0...0.. ............. ...........2C|"
     "............. ............. ............. ............. ....F...F.... ............. ............. ............. "
     "....F...F.... ............. ............. ............. .............|"
     "............. ............. ............. ............. ....N...N.... ............. ............. ............. "
     "....N...N.... ............. ............. ............. ............."},
    {"bee_farm", "Bee farm", "Bring bees with a flower and they move into the hives; the campfires keep them calm when you take honey", "Farms", 11, 3, 11,
     "eeeeeeeeeee eeeeeeeeeee eeeeeeeeeee eeeeeeeeeee eeeee_eeeee eeeee_eeeee eeeee_eeeee eeeee_eeeee eeeee_eeeee "
     "eeeee_eeeee eeeeeeeeeee|"
     "FFFFFFFFFFF FC........F F..&.&.&..F F.........F F.........F FI.;...I.;F F.`.I.;.`.F F`.I...`.IF F.;.`.I.;.F "
     "F;.`...;.`F FFFFF]FFFFF|"
     "N.........N ........... ...@.@.@... ........... ........... ........... ........... ........... ........... "
     "........... N.........N"},
    {"berry_farm", "Sweet berry farm", "Rows of sweet berry bushes with paths; pick them when the berries turn red", "Farms", 11, 3, 11,
     "lllllllllll leeee_eeeel l_________l leeee_eeeel l_________l leeee_eeeel l_________l leeee_eeeel l_________l "
     "leeee_eeeel lllllllllll|"
     "FFFFFFFFFFF F####.####F F.........F F####.####F F.........F F####.####F F.........F F####.####F F.........F "
     "F####.####F FFFFF]FFFFF|"
     "N.........N ........... ........... ........... ........... N.........N ........... ........... ........... "
     "........... N.........N"},
    {"bamboo_farm", "Bamboo farm", "Bamboo shoots on grass; cut the stalks above the bottom block and they grow back", "Farms", 9, 3, 9,
     "lllllllll leeeeeeel l_______l leeeeeeel l_______l leeeeeeel l_______l leeeeeeel lllllllll|"
     "FFFFFFFFF F!!!!!!!F F.......F F!!!!!!!F F.......F F!!!!!!!F F.......F F!!!!!!!F FFFF]FFFF|"
     "N.......N ......... ......... ......... ......... ......... ......... ......... N.......N"},
    {"kelp_farm", "Kelp farm", "Plant kelp on the sand under the water, break it just above the bottom and grab what floats up", "Farms", 7, 10, 5,
     "ccccccc czzzzzc czzzzzc ccccccc .......|"
     "GGGGGGG GwwwwwG GwwwwwG GGGcGGG ...=...|"
     "GGGGGGG GwwwwwG GwwwwwG GGGcGGG ...=...|"
     "GGGGGGG GwwwwwG GwwwwwG GGGcGGG ...=...|"
     "GGGGGGG GwwwwwG GwwwwwG GGGcGGG ...=...|"
     "GGGGGGG GwwwwwG GwwwwwG GGGcGGG ...=...|"
     "GGGGGGG GwwwwwG GwwwwwG GGGcGGG ...=...|"
     "GGGGGGG GwwwwwG GwwwwwG GGGcGGG ...=...|"
     "PPPPPPP PwwwwwP PwwwwwP PPPPPPP ...=...|"
     "N.....N ....... ....... N.....N ......."},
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
    {"iron_farm", "Iron farm", "Spawn 10 villagers in the room below through the side gap and wall it up, then iron collects in the chest at the end of the tunnel", "Farms", 21, 7, 21,
     "nnnnnnnnnnnnnnnnnnnnn nbbbbbbbbbbbbbbbbbbbn nbbbbbbbbbbbbbbbbbbbn nbbbbbbbbbbbbbbbbbbbn nbbbObbbbbObbbbbObbbn "
     "nbbbbbbbbbbbbbbbbbbbn nbbbbbbbbbbbbbbbbbbbn nbbbbbbbbbbbbbbbbbbbn nbbbbbbbbbbbbbbbbbbbn nbbbbbbbbbbbbbbbbbbbn "
     "nbbbObbbbbbbbbbbObbbn nbbbbbbbbbbbbbbbbbbbn nbbbbbbbbbbbbbbbbbbbn nbbbbbbbbbbbbbbbbbbbn nbbbbbbbbbObbbbbbbbbn "
     "nbbbbbbbbbbbbbbbbbbbn nbbbObbbbbbbbbbbObbbn nbbbbbbbbbbbbbbbbbbbn nbbbbbbbbbbbbbbbbbbbn nbbbbbbbbbbbbbbbbbbbn "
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
     "..aaaaaaau~uaaaaaaa.. ..aaaaaaaauaaaaaaaa.. ..aaaaaaaaaaaaaaaaa.. ..aaaaaaaaaaaaaaaaa.. ..aaaaaaaaaaaaaaaaa.. "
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
    {"portal", "Nether portal", "An obsidian frame on a stone platform; light it with flint and steel", "Useful", 8, 7, 3,
     ")))))))) MboooobM ((((((((|"
     "........ .Moaaob. ........|"
     "........ .boaaob. ........|"
     "........ .boaaob. ........|"
     "........ .booooM. ........|"
     "........ .bnnnnb. ........|"
     "........ .N....N. ........"},
    {"portal_room", "Portal room", "A stone room around a nether portal with doorways on three sides; light the frame with flint and steel", "Useful", 11, 8, 11,
     "bbbbbbbbbbb bbboooobbbb bbmmmmmmmbb bbmmmmmmmbb bbmmmmmmmbb bbmmmmmmmbb bbmmmmmmmbb bbmmmmmmmbb bbmmmmmmmbb "
     "bbbbbbbbbbb bbbbbbbbbbb|"
     "bbbbbbbbbbb baFoaaoFaab baaaaaaaaab baaaaaaaaab aaaaaaaaaaa aaaaaaaaaaa aaaaaaaaaaa baaaaaaaaab braaaaaaaUb "
     "bCaaaaaaakM bbbbaaabbMb|"
     "bbbbbbbbbbb baNoaaoNaab baaaaaaaaab baaaaaaaaaM aaaaaaaaaaa aaaaaaaaaaa aaaaaaaaaaa baaaaaaaaab baaaaaaaaab "
     "baaaaaaaaab bbbbaaaMbbb|"
     "bbbbbbbMbbb baaoaaoaaab baaaaaaaaab baaaaaaaaab aaaaaaaaaaa aaaaaaaaaaa aaaaaaaaaaa baaaaaaaaaM baaaaaaaaab "
     "baaaaaaaaab Mbbbaaabbbb|"
     "bMMbbbbbMMb baaooooaaab baaaaaaaaab baaaaaaaaab baaaaaaaaab baaaaaaaaab baaaaaaaaab baaaaaaaaab baaaaaaaaab "
     "baaaaaaaaab bbbbbbbbbbb|"
     "bbbbbMbbbbb Maaaaaaaaab baaaaaaaaab baaaaaaaaab baaaaaaaaab baaaaaaaaab baaaaaaaaab MaaaaaaaaaM Maaaaaaaaab "
     "baaaaaaaaab Mbbbbbbbbbb|"
     "bbbbbbbbbbb bbbbbbbbbbb bbObbbbbObb bbbbbbbbbbb bbbbbbbbbbb bbbbbObbbbb bbbbbbbbbbb bbbbbbbbbbb bbObbbbbObb "
     "bbbbbbbbbbb bbbbbbbbbbb|"
     "b.b.b.b.b.b ........... b.........b ........... b.........b ........... b.........b ........... b.........b "
     "........... b.b.b.b.b.b"},
    {"bridge", "Bridge", "An arched wooden bridge with stone supports and lamps", "Useful", 5, 5, 17,
     "bPPPb bPPPb b...b ..... ..... b...b ..... ..... b...b ..... ..... b...b ..... ..... b...b bPPPb bPPPb|"
     "L...L F...F bVVVb bPPPb bPPPb b...b ..... ..... b...b ..... ..... b...b bPPPb bPPPb bAAAb F...F L...L|"
     "L...L ..... F...F F...F F...F bVVVb bPPPb bPPPb bPPPb bPPPb bPPPb bAAAb F...F F...F F...F ..... L...L|"
     "N...N ..... ..... ..... ..... F...F F...F F...F F...F F...F F...F F...F ..... ..... ..... ..... N...N|"
     "..... ..... ..... ..... ..... ..... ..... ..... N...N ..... ..... ..... ..... ..... ..... ..... ....."},
    {"beacon", "Beacon", "A full iron pyramid with a beacon on top and lamps around it", "Useful", 11, 5, 11,
     "bbbbbObbbbb biiiiiiiiib biiiiiiiiib biiiiiiiiib biiiiiiiiib OiiiiiiiiiO biiiiiiiiib biiiiiiiiib biiiiiiiiib "
     "biiiiiiiiib bbbbbObbbbb|"
     "b.........b ........... ..iiiiiii.. ..iiiiiii.. ..iiiiiii.. ..iiiiiii.. ..iiiiiii.. ..iiiiiii.. ..iiiiiii.. "
     "........... b.........b|"
     "N.........N ........... ........... ...iiiii... ...iiiii... ...iiiii... ...iiiii... ...iiiii... ........... "
     "........... N.........N|"
     "........... ........... ........... ........... ....iii.... ....iii.... ....iii.... ........... ........... "
     "........... ...........|"
     "........... ........... ........... ........... ........... .....*..... ........... ........... ........... "
     "........... ..........."},
    {"enchanting", "Enchanting room", "An enchanting table with 15 bookshelves around it for level 30 enchants", "Useful", 9, 9, 9,
     "bbbbbbbbb bPPPPPPPb bPPPPPPPb bPPPPPPPb bPPPPPPPb bPPPPPPPb bPPPPPPPb bPPPPPPPb bbbbbbbbb|"
     "LbbbbbbbL baaaaaaab baKKKKKab baKaaaKab baKaEaKab baKaaaKab baKKaKKab baaaaaaab LbbLaLbbL|"
     "LbbbgbbbL baaaaaaab baNaaaNab baaaaaaab gaaaaaaag baaaaaaab baNaaaNab baaaaaaab LbbLaLbbL|"
     "LbbbgbbbL baaaaaaab baaaaaaab baaaaaaab gaaaaaaag baaaaaaab baaaaaaab baaaaaaab LbbLbLbbL|"
     "LbbbbbbbL baaaaaaab baaaaaaab baaaaaaab baaaaaaab baaaaaaab baaaaaaab baaaaaaab LbbbbbbbL|"
     ",,,,,,,,, ,PPPPPPP, ,PPPPPPP, ,PPPPPPP, ,PPPOPPP, ,PPPPPPP, ,PPPPPPP, ,PPPPPPP, ,,,,,,,,,|"
     "......... .,,,,,,,. .,PPPPP,. .,PPPPP,. .,PPPPP,. .,PPPPP,. .,PPPPP,. .,,,,,,,. .........|"
     "......... ......... ..,,,,,.. ..,PPP,.. ..,PPP,.. ..,PPP,.. ..,,,,,.. ......... .........|"
     "......... ......... ......... ...,,,... ...,P,... ...,,,... ......... ......... ........."},
    {"storage", "Storage room", "A wall of chests, barrels on the sides and a crafting table", "Useful", 11, 8, 9,
     "ccccccccccc cPPPPPPPPPc cPPPPPPPPPc cPPPPPPPPPc cPPPPPPPPPc cPPPPPPPPPc cPPPPPPPPPc cPPPPPPPPPc ccccccccccc|"
     "LcccccccccL cCCCCCCCCCc craaaaaaarc craaaaaaarc craaakaaarc craaaaaaarc craaaaaaarc caaaaaaaaac LcccLaLcccL|"
     "LPPPPPPPPPL PCCCCCCCCCP PraaaaaaarP PraaaaaaarP PraaaNaaarP PraaaaaaarP PraaaaaaarP PaaaaaaaaaP LPggLaLggPL|"
     "LPPPPPPPPPL PaaaaaaaaaP PaaaaaaaaaP PaaaaaaaaaP PNaaaaaaaNP PaaaaaaaaaP PaaaaaaaaaP PaaaaaaaaaP LPggLPLggPL|"
     "LPPPPPPPPPL PaaaaaaaaaP PaaaaaaaaaP PaaaaaaaaaP PaaaaaaaaaP PaaaaaaaaaP PaaaaaaaaaP PaaaaaaaaaP LPPPPPPPPPL|"
     "----------- ppppppppppp PaaaaaaaaaP PaaaaaaaaaP PaaaaaaaaaP PaaaaaaaaaP PaaaaaaaaaP ppppppppppp -----------|"
     "........... ........... ----------- ppppppppppp PaaaaaaaaaP ppppppppppp ----------- ........... ...........|"
     "........... ........... ........... ........... ----------- ........... ........... ........... ..........."},
    {"smelting_room", "Smelting room", "Put things to smelt in the top chests and fuel in the back chests; the four furnaces fill the chests in the floor", "Useful", 11, 11, 9,
     "........... .bcbbbcbcb. .bPPPPPPPb. .bPCCCCPPb. .bPPPPPPPb. .bPPPPPPPb. .bPPPPPPPb. .bcbbcbcbb. .....b.....|"
     "........... .ccbbbbccb. .bbbbbbbkb. .bahhhhaab. .baaaaaaac. .baaaaaaab. .braaaaaCb. .bbbbaccbc. .....8.....|"
     "........... .bbbbbbbcb. .bb::::bNb. .baUUUUaab. .gaaaaaaag. .gaaaaaaag. .bNaaaaaab. .bbccabbbc. .....9.....|"
     "........... .bbbcbbbbc. .bbCCCCbac. .bahhhhaab. .baaaaaaab. .baaaaaaac. .baaaaaaac. .bbbbcbcbb. ...........|"
     "........... .bbcbbccbb. .bbbbbbbab. .caCCCCaab. .caaaaaaab. .baaaaaaab. .baaaaaaac. .bcbbbcbcb. ...........|"
     "........... .bbcbcbbbb. .bbaaaabab. .baaaaaaab. .baaaaaaab. .caaaaaaab. .caaaaaaab. .bbbbbbcbb. ...........|"
     "VVVVVVVVVVV .bbbcbbbbb. .baaaaaaac. .caaaaaaab. .baaaaaaab. .baaaaaaac. .baaaaaaab. .cbbbcbbbb. AAAAAAAAAAA|"
     "........... VVVVVVVVVVV .baaaaaaab. .baaaaaaab. .baaaaaaab. .baaaaaaab. .baaaaaaab. AAAAAAAAAAA ...........|"
     "........... ........... VVVVVVVVVVV .baaaaaaab. .ba^aaa^ab. .baaaaaaab. AAAAAAAAAAA ........... ...........|"
     "........... ........... ........... VVVVVVVVVVV PPPPPPPPPPP AAAAAAAAAAA ........... ........... ...........|"
     "........... ........... ........... ........... ,,,,,,,,,,, ........... ........... ........... ..........."},
    {"potion_room", "Potion room", "Brewing stands, a water cauldron, bookshelves and nether wart growing on soul sand", "Useful", 11, 11, 11,
     "........... .bMbbbMbMb. .bPPPPPPPb. .bPPPPPPPb. .b%PPPPPPb. .b%PPPPPPb. .b%PPPPPPb. .b%PPPPPPb. .bPPPPPPPb. "
     ".bbMbbbbbb. .....b.....|"
     "........... .MbbbbbMMb. .bCPP6PPCb. .baaaaaaab. .b+aaaaaKM. .b+aaaaaKb. .b+akaraKb. .b+aaaaaKM. .Maaaaaaab. "
     ".bbMbaMbbb. .....8.....|"
     "........... .bbbbbbbMb. .baa5a5aag. .baaaaaaab. .baaaaaaKb. .gaaaaaaKb. .baaaaaaKb. .baaaaaaKM. .baaaaaaab. "
     ".bbgbaMgMb. .....9.....|"
     "........... .bbbMbbbbM. .baaaaaaaM. .baaaaaaab. .baaaaaaKb. .baaaaaaKb. .baaaaaaKb. .baaaaaaKb. .baaaaaaaM. "
     ".bbbbbbbbb. ...........|"
     "........... .bbMbbMMbb. .baaaaaaab. .Maaaaaaab. .Maaaaaaab. .baaaaaaab. .baaaaaaaM. .baaaaaaab. .baaaaaaab. "
     ".bbMbbbbbM. ...........|"
     "VVVVVVVVVVV .bbbbMbbbb. .baaaaaaab. .baaaaaaab. .baaaaaaab. .Maaaaaaab. .Maaaaaaab. .baaaaaaab. .baaaaaaab. "
     ".bbbMbMbbb. AAAAAAAAAAA|"
     "........... VVVVVVVVVVV .baaaaaaab. .baaaaaaab. .baaaaaaab. .baaaaaaab. .baaaaaaab. .baaaaaaab. .baaaaaaab. "
     "AAAAAAAAAAA ...........|"
     "........... ........... VVVVVVVVVVV .baaaaaaab. .baaaaaaab. .baaaaaaab. .baaaaaaab. .baaaaaaab. AAAAAAAAAAA "
     "........... ...........|"
     "........... ........... ........... VVVVVVVVVVV .ba^aaa^ab. .baaa^aaab. .baaaaaaab. AAAAAAAAAAA ........... "
     "........... ...........|"
     "........... ........... ........... ........... VVVVVVVVVVV PPPPPPPPPPP AAAAAAAAAAA ........... ........... "
     "........... ...........|"
     "........... ........... ........... ........... ........... ,,,,,,,,,,, ........... ........... ........... "
     "........... ..........."},
    {"map_room", "Map room", "Cartography tables and a wall of item frames to hang your maps", "Useful", 11, 11, 11,
     "........... .LPPPPPPPL. .PpppppppP. .PpppppppP. .PpppppppP. .PpppppppP. .PpppppppP. .PpppppppP. .PpppppppP. "
     ".LPPPPPPPL. .....P.....|"
     "........... .LPPPPPPPL. .PraaaaarP. .PaaaaaaaP. .PaaaaaaaP. .Paa3k3aaP. .PaajjjaaP. .PKajjjaCP. .PKajjjaCP. "
     ".LPPPaPPPL. .....8.....|"
     "........... .LPPPPPPPL. .Pa77777aP. .PaaaaaaaP. .PaaaaaaaP. .gaaaaaaag. .PaaaaaaaP. .PKaaaaaaP. .PKaaaaaaP. "
     ".LPgPaPgPL. .....9.....|"
     "........... .LPPPPPPPL. .Pa77777aP. .PaaaaaaaP. .PaaaaaaaP. .PaaaaaaaP. .PaaaaaaaP. .PaaaaaaaP. .PaaaaaaaP. "
     ".LPPPPPPPL. ...........|"
     "........... .LPPPPPPPL. .PaaaaaaaP. .PaaaaaaaP. .PaaaaaaaP. .PaaaaaaaP. .PaaaaaaaP. .PaaaaaaaP. .PaaaaaaaP. "
     ".LPPPPPPPL. ...........|"
     "VVVVVVVVVVV .PPPPPPPPP. .PaaaaaaaP. .PaaaaaaaP. .PaaaaaaaP. .PaaaaaaaP. .PaaaaaaaP. .PaaaaaaaP. .PaaaaaaaP. "
     ".PPPPPPPPP. AAAAAAAAAAA|"
     "........... VVVVVVVVVVV .PaaaaaaaP. .PaaaaaaaP. .PaaaaaaaP. .PaaaaaaaP. .PaaaaaaaP. .PaaaaaaaP. .PaaaaaaaP. "
     "AAAAAAAAAAA ...........|"
     "........... ........... VVVVVVVVVVV .PaaaaaaaP. .PaaaaaaaP. .PaaaaaaaP. .PaaaaaaaP. .PaaaaaaaP. AAAAAAAAAAA "
     "........... ...........|"
     "........... ........... ........... VVVVVVVVVVV .Pa^aaa^aP. .Paaa^aaaP. .PaaaaaaaP. AAAAAAAAAAA ........... "
     "........... ...........|"
     "........... ........... ........... ........... VVVVVVVVVVV PPPPPPPPPPP AAAAAAAAAAA ........... ........... "
     "........... ...........|"
     "........... ........... ........... ........... ........... ,,,,,,,,,,, ........... ........... ........... "
     "........... ..........."},
    {"well", "Well", "A stone well full of water under a little roof", "Useful", 5, 7, 5,
     "ccccc ccccc ccccc ccccc ccccc|"
     "cccMc cwwwc cwwwc cwwwc MccMc|"
     "FcMcF caaac caaac caaaM FccMF|"
     "F...F .aaa. .aFa. .aaa. F...F|"
     "VVVVV ..... ..F.. ..... AAAAA|"
     "..... VVVVV PPPPP AAAAA .....|"
     "..... ..... ,,,,, ..... ....."},
    {"fountain", "Fountain", "A stone fountain with water falling from the middle into a basin", "Useful", 9, 5, 9,
     "bnnnnnnnb nbbbbbbbn nbbbbbbbn nbbbbbbbn nbbbbbbbn nbbbbbbbn nbbbbbbbn nbbbbbbbn bnnnnnnnb|"
     "F.......F .bbbbbbb. .bwwwwwb. .bwwwwwb. .bwwbwwb. .bwwwwwb. .bwwwwwb. .bbbbbbb. F.......F|"
     "N.......N ......... ..aaaaa.. ..aaaaa.. ..aabaa.. ..aaaaa.. ..aaaaa.. ......... N.......N|"
     "......... ......... ..aaaaa.. ..aanaa.. ..anbna.. ..aanaa.. ..aaaaa.. ......... .........|"
     "......... ......... ..aaaaa.. ..aaaaa.. ..aawaa.. ..aaaaa.. ..aaaaa.. ......... ........."},
    {"market_stall", "Market stall", "A little shop stall with a counter, crates, item frames and a striped roof", "Useful", 7, 5, 5,
     "PPPPPPP PPPPPPP PPPPPPP PPPPPPP PPPPPPP|"
     "LPPPPPL .C.k.r. ....... .rPPPr. L.....L|"
     "LPPPPPL ..7.7r. ....... ..H.j.. L.....L|"
     "LPPPPPL .aaaaa. .^aaa^. ....... WBWBWBW|"
     "WBWBWBW WBWBWBW WBWBWBW WBWBWBW ......."},
    {"dock", "Dock", "A wooden pier with lamps and fenced boat spots; look at the shore so it reaches over the water", "Useful", 9, 4, 16,
     "...PPP... ...PPP... ...PPP... ...PPP... ...PPP... ...PPP... ...PPP... ...PPP... ...PPP... ...PPP... ...PPP... "
     "PPPPPPPPP PPPPPPPPP PPPPPPPPP F...F...F F...F...F|"
     "...L.L... ...F.F... ...F.F... .....F... ...F.F... ...F.F... ...F.F... ...F.F... ...F..... ...F.F... ...F.F... "
     "LFF...FFL .rr...kC. F.......F ......... .........|"
     "...N.N... ......... ......... ......... ......... ...N.N... ......... ......... ......... ......... ...N.N... "
     "N.......N .r....... N.......N ......... .........|"
     "......... ......... ......... ......... ......... ......... ......... ......... ......... ......... ......... "
     "......... ......... ......... ......... ........."},
    {"lighthouse", "Lighthouse", "A striped tower with a ladder up to a glowing lamp room and a balcony", "Useful", 9, 24, 9,
     "cbbbcbbbc bbcbbbcbc bbcbcbbbb cbbbbbbcc bbbbccbbc bbbbbbbcb bbbbbbcbc bbcbbcbcb bbbbbbbbc|"
     "N.......N ......... ..WWWWW.. ..Wa=aW.. ..WaaaW.. ..WaaaW.. ..WWaWW.. ....8.... N.......N|"
     "......... ......... ..WWWWW.. ..Wa=aW.. ..WaaaW.. ..WaaaW.. ..WWaWW.. ....9.... .........|"
     "......... ......... ..WWWWW.. ..Wa=aW.. ..WaaaW.. ..WaaaW.. ..WWWWW.. ......... .........|"
     "......... ......... ..BBBBB.. ..Ba=aB.. ..BaaaB.. ..BaaaB.. ..BBBBB.. ......... .........|"
     "......... ......... ..BBBBB.. ..Ba=aB.. ..gaaag.. ..BaaaB.. ..BBBBB.. ......... .........|"
     "......... ......... ..BBBBB.. ..Ba=aB.. ..BaaaB.. ..BaaaB.. ..BBBBB.. ......... .........|"
     "......... ......... ..WWWWW.. ..Wa=aW.. ..WaaaW.. ..WaaaW.. ..WWWWW.. ......... .........|"
     "......... ......... ..WWWWW.. ..Wa=aW.. ..WaaaW.. ..WaaaW.. ..WWgWW.. ......... .........|"
     "......... ......... ..WWWWW.. ..Wa=aW.. ..WaaaW.. ..WaaaW.. ..WWWWW.. ......... .........|"
     "......... ......... ..BBBBB.. ..Ba=aB.. ..BaaaB.. ..BaaaB.. ..BBBBB.. ......... .........|"
     "......... ......... ..BBBBB.. ..Ba=aB.. ..gaaag.. ..BaaaB.. ..BBBBB.. ......... .........|"
     "......... ......... ..BBBBB.. ..Ba=aB.. ..BaaaB.. ..BaaaB.. ..BBBBB.. ......... .........|"
     "......... ......... ..WWWWW.. ..Wa=aW.. ..WaaaW.. ..WaaaW.. ..WWWWW.. ......... .........|"
     "......... ......... ..WWWWW.. ..Wa=aW.. ..WaaaW.. ..WaaaW.. ..WWgWW.. ......... .........|"
     "......... ......... ..WWWWW.. ..Wa=aW.. ..WaaaW.. ..WaaaW.. ..WWWWW.. ......... .........|"
     "......... .bbbbbbb. .bbbbbbb. .bbb=bbb. .bbbbbbb. .bbbbbbb. .bbbbbbb. .bbbbbbb. .........|"
     "......... .FFFFFFF. .FBGGGBF. .FGaaaGF. .FGaOaGF. .FGaaaGF. .FBGaGBF. .FFFFFFF. .........|"
     "......... ......... ..BGGGB.. ..GaaaG.. ..GaOaG.. ..GaaaG.. ..BGaGB.. ......... .........|"
     "......... ......... ..BGGGB.. ..GaaaG.. ..GaaaG.. ..GaaaG.. ..BGGGB.. ......... .........|"
     "......... .VVVVVVV. .>aaaaa<. .>aaaaa<. .>aaaaa<. .>aaaaa<. .>aaaaa<. .AAAAAAA. .........|"
     "......... ......... ..VVVVV.. ..>aaa<.. ..>aaa<.. ..>aaa<.. ..AAAAA.. ......... .........|"
     "......... ......... ......... ...VVV... ...>B<... ...AAA... ......... ......... .........|"
     "......... ......... ......... ......... ....N.... ......... ......... ......... ........."},
    {"windmill", "Windmill", "A windmill with big sails, a ladder inside and a roof", "Useful", 13, 15, 8,
     "............. ....ccccc.... ....cpppc.... ....cpppc.... ....cpppc.... ....ccccc.... .....c....... .............|"
     "............. ....cccMM.... ....c=arc.... ....caaCM.... ....cHHkc.... ....caccc.... .....8....... .............|"
     "............. ....ccccM.... ....c=aaM.... ....Maaac.... ....cNaac.... ....caccc.... .....9....... .............|"
     "............. ....Mcccc.... ....c=aac.... ....caaac.... ....caaac.... ....cccMc.... ............. .....WF......|"
     "............. ....lpppl.... ....p=aap.... ....paaap.... ....paaap.... ....lpppl.... ............. .....WF......|"
     "............. ....lpgpl.... ....p=aap.... ....gaaag.... ....paaap.... ....lpppl.... ............. .....WF......|"
     "............. ....lpppl.... ....p=aap.... ....paaap.... ....paaap.... ....lpppl.... ............. .....WF......|"
     "............. ....lpppl.... ....p=ppp.... ....ppppp.... ....ppppp.... ....lpppl.... ............. ......F.WWWW.|"
     "............. ....lpppl.... ....paaap.... ....paaap.... ....paaNp.... ....lpppl.... ......Q...... .FFFFFQFFFFF.|"
     "............. ....lpppl.... ....paaap.... ....gaaag.... ....paaap.... ....lpppl.... ............. .WWWW.F......|"
     "............. ....lpppl.... ....paaap.... ....paaap.... ....paaap.... ....lpppl.... ............. ......FW.....|"
     "...VVVVVVV... ...>aaaaa<... ...>aaaaa<... ...>aaaaa<... ...>aaaaa<... ...>aaaaa<... ...AAAAAAA... ......FW.....|"
     "............. ....VVVVV.... ....>aaa<.... ....>aaa<.... ....>aaa<.... ....AAAAA.... ............. ......FW.....|"
     "............. ............. .....VVV..... .....>P<..... .....AAA..... ............. ............. ......FW.....|"
     "............. ............. ............. ......,...... ............. ............. ............. ............."},
    {"statue", "Knight statue", "A stone knight leaning on a big iron sword, on a pedestal", "Decoration", 7, 13, 6,
     "bbbbbbb bbbbbbb bbbbbbb bbbbbbb bbbbbbb bbbbbbb|"
     "N.....N .mmmmm. .mbbbm. .mbbbm. .mmmmm. N.....N|"
     "....... ....... ..c.c.. ....... ...i... .......|"
     "....... ....... ..c.c.. ....... ...i... .......|"
     "....... ....... ..c.c.. ....... ...i... .......|"
     "....... ..mmm.. ..mmm.. ..ccc.. ...i... .......|"
     "....... ..mmm.. .mmmmm. .mmmmm. ..iii.. .......|"
     "....... ..mmm.. .mmmmm. ..mmm.. ...Q... .......|"
     "....... ..mmm.. .mmmmm. ..mmm.. ....... .......|"
     "....... ..bbb.. ..bbb.. ..bbb.. ....... .......|"
     "....... ..bbb.. ..bbb.. ..ccc.. ....... .......|"
     "....... ...B... ...B... ....... ....... .......|"
     "....... ....... ...B... ....... ....... ......."},
    {"big_tree", "Big oak tree", "A large oak with a thick trunk and wide branches; the leaves never fall off", "Decoration", 13, 16, 13,
     "............. ............. ............. ............. ......l...... ....llll..... ....llll..... .....l....... "
     "............. ............. ............. ............. .............|"
     "............. ............. ............. ............. ............. .....ll...... .....ll...... ............. "
     "............. ............. ............. ............. .............|"
     "............. ............. ............. ............. ............. .....ll...... .....ll...... ............. "
     "............. ............. ............. ............. .............|"
     "............. ............. ............. ............. ............. .....ll...... .....ll...... ............. "
     "............. ............. ............. ............. .............|"
     "............. ............. ............. ............. ............. .....ll...... .....ll...... ............. "
     "............. ............. ............. ............. .............|"
     "............. ............. ............. ............. ............. .....ll...... .....ll...... ............. "
     "............. ............. ............. ............. .............|"
     "............. ............. ............. ............. ............. .....ll...... .....ll...... ............. "
     "............. ............. ............. ............. .............|"
     "............. ............. ............. ............. ....l..l..... .....ll...... .....ll...... ....l..l..... "
     "............. ............. ............. ............. .............|"
     "............. ............. ............. ...l....l.... ............. .....ll...... .....ll...... ............. "
     "...l....l.... ............. ............. ............. .............|"
     "............. ..qq.....qq.. .qlqq...qlqq. .qqqq.....q.. ..qq.qqq.qq.. ....qllqq.... ....qllqq.... ....qqqqq.... "
     "..qq.qqq.qq.. .qlqq...ql.q. .qqqq...qqqq. ...q.....qq.. .............|"
     "..qq.....q... .qqqq...qqqq. qq.qqq.qqq.qq qqqqqqqq.qqqq .qqqqqqq.qqq. ..qqqll.qqq.. ...qqllqqq... ..qqqqqqqqq.. "
     ".qqqqqqqqq.q. q.qqqqqqqqqqq qqqqqq.qqqqqq .qq.q...qqqq. ..qq.....qq..|"
     "..qq.....qq.. ..qqq...qqqq. qqqqqqqqqqqqq qqqqqqqqqqqqq .qqqqqqqqqqq. ..qqqllqq.... ...qqllq.qq.. ..qqqqqqqqq.. "
     ".qqqqqqqqqqq. qqqqqqqqqqqqq qqqqqqqqqqqqq .qqqq....qqq. ..qq.....qq..|"
     "............. ..qq.....qq.. .qqqqq.qqqqq. .qqqqqqqqqqq. ..qqqqqqqqq.. ..qqqqqqqqq.. ..qqqqqqqqq.. ..qqq.qqqqq.. "
     "..qqqqqqqqq.. .q.q.qqqqqqq. .qqqqqqqqqqq. ..qq.....qq.. .............|"
     "............. ............. .....qqq..... ...qqqq.qq... ...qqqqqqq... ..qqqqqqqqq.. ..qqqqqqqqq.. ..q.qqqqqqq.. "
     "...qqq.qqq... ...qq.qqqq... .....q.q..... ............. .............|"
     "............. ............. ............. ....qqqqq.... ...qqq.qqq... ...q.qqqqq... ...qqqqqqq... ...qqqqqqq... "
     "...qqqqqqq... .....qqqq.... ............. ............. .............|"
     "............. ............. ............. ............. ......qq..... ....qqqqq.... ....qqqqq.... ....qqqqq.... "
     ".....qqq..... ............. ............. ............. ............."},
    {"cherry_tree", "Cherry tree", "A pink cherry blossom tree; the leaves never fall off", "Decoration", 11, 12, 11,
     "........... ........... ........... ........... ........... .....Q..... ........... ........... ........... "
     "........... ...........|"
     "........... ........... ........... ........... ........... .....Q..... ........... ........... ........... "
     "........... ...........|"
     "........... ........... ........... ........... ........... .....Q..... ........... ........... ........... "
     "........... ...........|"
     "........... ........... ........... ........... ........... .....Q..... ........... ........... ........... "
     "........... ...........|"
     "........... ........... ........... ........... ........... .....QQ.... ........... ........... ........... "
     "........... ...........|"
     "........... ........... ........... ........... ........... .....QQ.... ........... ........... ........... "
     "........... ...........|"
     "........... ......Y.... ........... ........Y.. .Y......... .....Q.Q... ....Q....Y. ..Y........ ........... "
     "....Y...... ...........|"
     "........... ....YYY.... ...YY.YY... ..YYYYYYY.. .YYYYQYYYY. .YYYYYYYYY. .YYQYYYYYY. ..YYYYYYY.. ...YYY.Y... "
     "....YYY.... ...........|"
     "....YY..... ..YYY.YYY.. .YYY.YYYYY. .YYYYYYYYY. YYYYYYYYYY. YYYYYYYYYYY YYYYYYYYYYY .YYYYYYYYY. .YYY.YYYY.. "
     "..YYYYYYY.. ....YY.....|"
     "....Y.Y.... ..YYYY.YY.. .YYYYYYYYY. .YYY.YYYYY. YYYYYYYYYYY YYYYYYYYYYY YYYYYYYYY.Y .YYYYYYYYY. .YYYYYYYYY. "
     "..YYYYYYY.. ....YYY....|"
     "........... ....YYY.... ..YYYYYYY.. ..YYYYYYY.. .YYYYYYYYY. .YYYYYYYYY. .YYYYYYYYY. ..YYYYY.Y.. ..YYYYYYY.. "
     "....YYY.... ...........|"
     "........... ........... ........... .....Y..... ....YYY.... ...YYYYY... ....YYY.... .....Y..... ........... "
     "........... ..........."},
    {"garden", "Flower garden", "Flower beds, paths, a lily pond, benches and lamps inside a leaf hedge", "Decoration", 13, 4, 13,
     "eeeeee_eeeeee eeeeee_eeeeee eeeeee_eeeeee eeeeee_eeeeee eeee_____eeee eeee_www_eeee _____www_____ eeee_www_eeee "
     "eeee_____eeee eeeeee_eeeeee eeeeee_eeeeee eeeeee_eeeeee eeeeee_eeeeee|"
     "qqqqqq.qqqqqq qI;.I;.I;.I;q q.`I.`..`I.`q q`.;`..`.;`.q qI;.F...F.I;q q.`I.....AA`q ......$...... qIVV.$....I;q "
     "q.`IF...FI.`q q`.;`..`.;`.q qI;.I;.I;.I;q q.`I.`..`I.`q qqqqqq.qqqqqq|"
     "............. ............. ............. ............. ....F...F.... ............. ............. ............. "
     "....F...F.... ............. ............. ............. .............|"
     "............. ............. ............. ............. ....N...N.... ............. ............. ............. "
     "....N...N.... ............. ............. ............. ............."},
    {"gazebo", "Gazebo", "A wooden gazebo with a pointed roof, benches and a lantern", "Decoration", 9, 9, 9,
     "......... ..PPPPP.. .PPPPPPP. .PPPPPPP. .PPPPPPP. .PPPPPPP. .PPPPPPP. ..PPPPP.. ....A....|"
     "......... ..FFFFF.. .FaAAAaF. .FaaaaaF. .F<aaa>F. .FaaaaaF. .FaaaaaF. ..FaaaF.. .........|"
     "......... ..FaaaF.. .FaaaaaF. .aaaaaaa. .aaaaaaa. .aaaaaaa. .FaaaaaF. ..FaaaF.. .........|"
     "......... ..FaaaF.. .FaaaaaF. .aaaaaaa. .aaaaaaa. .aaaaaaa. .FaaaaaF. ..FaaaF.. .........|"
     "VVVVVVVVV >aaaaaaa< >aaaaaaa< >aaaaaaa< >aaaaaaa< >aaaaaaa< >aaaaaaa< >aaaaaaa< AAAAAAAAA|"
     "......... .VVVVVVV. .>aaaaa<. .>aaaaa<. .>aaaaa<. .>aaaaa<. .>aaaaa<. .AAAAAAA. .........|"
     "......... ......... ..VVVVV.. ..>aaa<.. ..>a^a<.. ..>aaa<.. ..AAAAA.. ......... .........|"
     "......... ......... ......... ...VVV... ...>P<... ...AAA... ......... ......... .........|"
     "......... ......... ......... ......... ....,.... ......... ......... ......... ........."},
    {"arch", "Stone arch", "A stone archway over a path with a lantern hanging inside", "Decoration", 9, 9, 3,
     "Mb_____bM bb_____bM bb_____bb|"
     "bbaaaaabb bbaaaaabb bbaaaaabb|"
     "bbaaaaaMb bbaaaaabb bbaaaaabM|"
     "bbaaaaaMb bbaaaaabb bbaaaaabb|"
     "bMaaaaabM bbaaaaaMb bbaaaaaMb|"
     "bbbaaabbb Mbba^abbb bbMaaabbb|"
     "bbbbmbbbb bbbbmbbbb bbbMmbbbb|"
     "bbbbbbbbb bbMbbbbbb bbbMbbbbb|"
     "qqbnbnbnb qnbnbnbnb bnbnbnbnq"},
    {"lamp_post", "Lamp post", "A post with four hanging lanterns to light up a path", "Decoration", 5, 6, 5,
     "..... ..n.. .nbn. ..n.. .....|"
     "..... ..... ..F.. ..... .....|"
     "..... ..... ..F.. ..... .....|"
     "..^.. ..... ^.F.^ ..... ..^..|"
     "..,.. ..,.. ,,Q,, ..,.. ..,..|"
     "..... ..... ..N.. ..... ....."},
};

}
