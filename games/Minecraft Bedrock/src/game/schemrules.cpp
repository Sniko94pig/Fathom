#include "game/schemrules.h"
#include <cstdlib>

namespace schemrules {

namespace {

bool Has(const std::string& s, const char* w) { return s.find(w) != std::string::npos; }

bool Ends(const std::string& s, const std::string& w) { return s.size() >= w.size() && s.compare(s.size() - w.size(), w.size(), w) == 0; }

struct Pair {
    const char *from, *to;
};

const Pair kItems[] = {{"redstone_wire", "redstone"},
                       {"powered_repeater", "repeater"},
                       {"unpowered_repeater", "repeater"},
                       {"powered_comparator", "comparator"},
                       {"unpowered_comparator", "comparator"},
                       {"lit_furnace", "furnace"},
                       {"lit_smoker", "smoker"},
                       {"lit_blast_furnace", "blast_furnace"},
                       {"lit_redstone_lamp", "redstone_lamp"},
                       {"lit_redstone_ore", "redstone_ore"},
                       {"lit_deepslate_redstone_ore", "deepslate_redstone_ore"},
                       {"unlit_redstone_torch", "redstone_torch"},
                       {"daylight_detector_inverted", "daylight_detector"},
                       {"trip_wire", "string"},
                       {"wheat", "wheat_seeds"},
                       {"carrots", "carrot"},
                       {"potatoes", "potato"},
                       {"beetroot", "beetroot_seeds"},
                       {"melon_stem", "melon_seeds"},
                       {"pumpkin_stem", "pumpkin_seeds"},
                       {"sweet_berry_bush", "sweet_berries"},
                       {"cave_vines", "glow_berries"},
                       {"cave_vines_body_with_berries", "glow_berries"},
                       {"cave_vines_head_with_berries", "glow_berries"},
                       {"cocoa", "cocoa_beans"},
                       {"reeds", "sugar_cane"},
                       {"bamboo_sapling", "bamboo"},
                       {"torchflower_crop", "torchflower_seeds"},
                       {"pitcher_crop", "pitcher_pod"},
                       {"farmland", "dirt"},
                       {"grass_path", "dirt"},
                       {"water", "water_bucket"},
                       {"flowing_water", "water_bucket"},
                       {"lava", "lava_bucket"},
                       {"flowing_lava", "lava_bucket"},
                       {"powder_snow", "powder_snow_bucket"},
                       {"standing_sign", "oak_sign"},
                       {"wall_sign", "oak_sign"},
                       {"darkoak_standing_sign", "dark_oak_sign"},
                       {"darkoak_wall_sign", "dark_oak_sign"},
                       {"standing_banner", "banner"},
                       {"wall_banner", "banner"}};

const Pair kSame[] = {{"flowing_water", "water"},
                      {"flowing_lava", "lava"},
                      {"lit_furnace", "furnace"},
                      {"lit_smoker", "smoker"},
                      {"lit_blast_furnace", "blast_furnace"},
                      {"lit_redstone_lamp", "redstone_lamp"},
                      {"lit_redstone_ore", "redstone_ore"},
                      {"lit_deepslate_redstone_ore", "deepslate_redstone_ore"},
                      {"unlit_redstone_torch", "redstone_torch"},
                      {"unpowered_repeater", "powered_repeater"},
                      {"unpowered_comparator", "powered_comparator"},
                      {"daylight_detector_inverted", "daylight_detector"},
                      {"grass", "grass_block"},
                      {"concretepowder", "concrete_powder"}};

std::string Base(const std::string& id) {
    for (const Pair& p : kSame)
        if (id == p.from) return p.to;
    return id;
}

int Card(int n, int rot) {
    n &= 3;
    if (rot & 4) n = (4 - n) & 3;
    return (n + (rot & 3)) & 3;
}

}

std::string Short(const std::string& id) { return id.rfind("minecraft:", 0) == 0 ? id.substr(10) : id; }

std::vector<State> Parse(const std::string& s) {
    std::vector<State> out;
    size_t i = 0;
    while ((i = s.find('"', i)) != std::string::npos) {
        size_t e = s.find('"', i + 1);
        if (e == std::string::npos) break;
        State st;
        st.key = s.substr(i + 1, e - i - 1);
        i = s.find('=', e);
        if (i == std::string::npos) break;
        ++i;
        if (i < s.size() && s[i] == '"') {
            e = s.find('"', i + 1);
            if (e == std::string::npos) break;
            st.value = s.substr(i + 1, e - i - 1);
            i = e + 1;
        } else {
            e = s.find_first_of(",]", i);
            if (e == std::string::npos) e = s.size();
            st.value = s.substr(i, e - i);
            if (st.value == "true") st.value = "1";
            else if (st.value == "false") st.value = "0";
            i = e;
        }
        out.push_back(std::move(st));
    }
    return out;
}

std::string Get(const std::vector<State>& st, const char* key) {
    for (const State& s : st)
        if (s.key == key) return s.value;
    return {};
}

Need NeedFor(const std::string& full, const std::vector<State>& st) {
    Need n;
    std::string id = Short(full);
    static const char* const kNone[] = {"air",         "structure_void", "portal",         "end_portal",     "end_gateway",  "fire",
                                        "soul_fire",   "bubble_column",  "moving_block",   "piston_arm_collision", "sticky_piston_arm_collision",
                                        "light_block", "barrier",        "invisible_bedrock", "frosted_ice",  "bedrock"};
    for (const char* k : kNone)
        if (id == k) {
            n.skip = true;
            return n;
        }
    bool upper = Get(st, "upper_block_bit") == "1";
    if ((upper && !Has(id, "trapdoor")) || (id == "bed" && Get(st, "head_piece_bit") == "1")) {
        n.skip = true;
        return n;
    }
    auto num = [&](const char* key) { return std::atoi(Get(st, key).c_str()); };
    for (const Pair& p : kItems)
        if (id == p.from) {
            n.items = {p.to};
            return n;
        }
    if (id == "grass_block" || id == "mycelium" || id == "podzol") {
        n.items = {id, "dirt"};
        return n;
    }
    if (Ends(id, "_double_slab")) {
        n.items = {id.substr(0, id.size() - 12) + "_slab"};
        n.count = 2;
        return n;
    }
    if (Ends(id, "_wall_sign")) {
        n.items = {id.substr(0, id.size() - 10) + "_sign"};
        return n;
    }
    if (Ends(id, "_standing_sign")) {
        n.items = {id.substr(0, id.size() - 14) + "_sign"};
        return n;
    }
    n.items = {id};
    if (Has(id, "candle") && !Has(id, "cake")) n.count = 1 + num("candles");
    else if (id == "sea_pickle") n.count = 1 + num("cluster_count");
    else if (id == "snow_layer") n.count = 1 + num("height");
    if (n.count < 1 || n.count > 8) n.count = 1;
    return n;
}

bool SameBlock(const std::string& want, const std::string& have) {
    std::string a = Base(Short(want)), b = Base(Short(have));
    if (a == b) return true;
    return (a == "grass_block" || a == "mycelium" || a == "podzol") && (b == "dirt" || b == "grass_block");
}

bool SameFacing(const std::vector<State>& want, const std::vector<State>& have) {
    static const char* const kKeys[] = {"weirdo_direction",        "upside_down_bit",       "minecraft:cardinal_direction", "minecraft:facing_direction",
                                        "facing_direction",        "pillar_axis",           "direction",                    "minecraft:vertical_half",
                                        "torch_facing_direction",  "minecraft:block_face",  "hanging",                      "ground_sign_direction",
                                        "lever_direction",         "attachment"};
    for (const char* k : kKeys) {
        std::string a = Get(want, k);
        if (a.empty()) continue;
        std::string b = Get(have, k);
        if (!b.empty() && a != b) return false;
    }
    return true;
}

bool Soft(const std::string& full) {
    std::string id = Short(full);
    static const char* const kSoft[] = {"short_grass", "tallgrass", "tall_grass", "fern",      "large_fern",     "deadbush",   "snow_layer", "seagrass",
                                        "leaf_litter", "vine",      "fire",       "soul_fire", "short_dry_grass", "tall_dry_grass", "bush",   "double_plant"};
    for (const char* k : kSoft)
        if (id == k) return true;
    return false;
}

bool Opens(const std::string& full) {
    std::string id = Short(full);
    if (id == "iron_door" || id == "iron_trapdoor") return false;
    for (const char* k : {"chest", "barrel", "furnace", "smoker", "crafting_table", "cartography_table", "smithing_table", "enchanting_table", "loom",
                          "stonecutter", "grindstone", "anvil", "shulker_box", "door", "fence_gate", "button", "lever", "repeater", "comparator", "bed",
                          "hopper", "dropper", "dispenser", "brewing_stand", "beacon", "noteblock", "jukebox", "crafter", "lectern", "sign", "cake",
                          "flower_pot", "composter", "cauldron", "campfire", "respawn_anchor", "daylight_detector"})
        if (Has(id, k) && id != "bedrock") return true;
    return false;
}

bool Falls(const std::string& full) {
    std::string id = Short(full);
    return id == "sand" || id == "red_sand" || id == "gravel" || id == "dragon_egg" || Has(id, "anvil") || Has(id, "concrete_powder") || Has(id, "suspicious");
}

bool Late(const std::string& full, const std::string& states) {
    std::string id = Short(full);
    if (Has(id, "lantern") && !Has(id, "jack") && !Has(id, "sea_lantern")) return true;
    for (const char* k : {"door", "ladder", "frame", "torch", "button", "lever", "sign", "banner", "vine", "rail", "carpet", "sapling", "flower", "pressure_plate",
                          "redstone_wire", "repeater", "comparator", "tripwire", "trip_wire", "wheat", "carrots", "potatoes", "beetroot", "stem", "reeds",
                          "berry_bush", "waterlily", "nether_wart", "cactus", "poppy", "dandelion", "allium", "tulip", "daisy", "orchid", "azure", "lilac",
                          "peony", "rose", "candle", "snow_layer", "bell", "bed"})
        if (Has(id, k) && id != "bedrock" && id != "flowering_azalea") return true;
    return states.find("\"hanging\"=true") != std::string::npos;
}

std::string Turn(const std::string& states, int rot) {
    static const char* const kCard[4] = {"\"south\"", "\"west\"", "\"north\"", "\"east\""};
    static const int kWeird[4] = {2, 1, 3, 0};
    static const int kFacing[4] = {3, 4, 2, 5};
    static const int kTrap[4] = {2, 1, 3, 0};
    static const int kRail[10] = {1, 0, 5, 4, 2, 3, 7, 8, 9, 6};
    static const int kRailMirror[10] = {0, 1, 3, 2, 4, 5, 7, 6, 9, 8};
    std::string st = states;
    size_t at = st.find('{');
    while (at != std::string::npos) {
        size_t end = st.find('}', at);
        if (end == std::string::npos || end < at + 3) break;
        char kind = st[at + 1];
        int raw = std::atoi(st.substr(at + 2, end - at - 2).c_str());
        int n = Card(raw, rot);
        std::string v;
        switch (kind) {
        case 'd': v = std::to_string(n); break;
        case 'w': v = std::to_string(kWeird[n]); break;
        case 'f': v = std::to_string(kFacing[n]); break;
        case 't': v = std::to_string(kTrap[n]); break;
        case 'c':
        case 'g': v = kCard[n]; break;
        case 'a': v = (n & 1) ? "\"z\"" : "\"x\""; break;
        case 's': {
            int s = raw & 15;
            if (rot & 4) s = (16 - s) & 15;
            v = std::to_string((s + 4 * (rot & 3)) & 15);
            break;
        }
        case 'r': {
            int r = raw < 0 || raw > 9 ? 0 : raw;
            if (rot & 4) r = kRailMirror[r];
            for (int i = 0; i < (rot & 3); ++i) r = kRail[r];
            v = std::to_string(r);
            break;
        }
        default: break;
        }
        if (v.empty()) {
            at = st.find('{', at + 1);
            continue;
        }
        st.replace(at, end - at + 1, v);
        at = st.find('{', at + v.size());
    }
    if (rot & 4) {
        size_t h = st.find("\"door_hinge_bit\"=");
        if (h != std::string::npos) {
            h += 17;
            if (st.compare(h, 4, "true") == 0) st.replace(h, 4, "false");
            else if (st.compare(h, 5, "false") == 0) st.replace(h, 5, "true");
        }
    }
    return st;
}

}
