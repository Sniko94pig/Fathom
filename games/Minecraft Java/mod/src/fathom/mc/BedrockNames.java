package fathom.mc;

import java.util.LinkedHashMap;
import java.util.Locale;
import java.util.Map;
import java.util.Set;

final class BedrockNames {
    private static final String[] SIX = {"down", "up", "north", "south", "west", "east"};
    private static final Set<String> NONE = Set.of("structure_void", "frame", "glow_frame", "moving_block", "movingblock", "netherreactor",
            "info_update", "info_update2", "reserved6", "camera", "border_block", "allow", "deny", "client_request_placeholder_block", "unknown",
            "chemical_heat", "compound_creator", "element_constructor", "lab_table", "material_reducer", "chemistry_table", "underwater_torch",
            "underwater_tnt", "colored_torch_rg", "colored_torch_bp", "colored_torch_red", "colored_torch_green", "colored_torch_blue",
            "colored_torch_purple", "item.frame", "item.glow_frame");
    private static final Set<String> ALL_SIX = Set.of("dispenser", "dropper", "observer", "piston", "sticky_piston", "piston_head", "end_rod",
            "barrel", "command_block", "chain_command_block", "repeating_command_block", "hopper", "amethyst_cluster", "small_amethyst_bud",
            "medium_amethyst_bud", "large_amethyst_bud", "jigsaw");
    private static final Set<String> DROP = Set.of("deprecated", "update_bit", "stability_check", "covered_bit", "color_bit", "allow_underwater_bit",
            "infiniburn_bit", "suspended_bit", "coral_fan_direction", "big_dripleaf_head", "stripped_bit", "age_bit");

    private String id;
    private final Map<String, Object> in;
    private final LinkedHashMap<String, String> out = new LinkedHashMap<>();
    private boolean dbl;

    private BedrockNames(String id, Map<String, Object> states) {
        this.id = id;
        in = states;
    }

    static String toJava(String name, Map<String, Object> states) {
        if (name == null) return "";
        String full = name.trim().toLowerCase(Locale.ROOT);
        String ns = "minecraft", path = full;
        int c = full.indexOf(':');
        if (c >= 0) {
            ns = full.substring(0, c);
            path = full.substring(c + 1);
        }
        LinkedHashMap<String, Object> st = new LinkedHashMap<>();
        if (states != null)
            for (Map.Entry<String, Object> e : states.entrySet())
                if (e.getKey() != null && e.getValue() != null) st.put(e.getKey().toLowerCase(Locale.ROOT), e.getValue());
        if (path.isEmpty()) return "";
        BedrockNames b = new BedrockNames(path, st);
        if (!ns.equals("minecraft")) {
            b.rest();
            return ns + ":" + path + b.props();
        }
        if (!b.rename()) return "";
        if (b.id.equals("air")) return "minecraft:air";
        b.states();
        b.rest();
        return "minecraft:" + b.id + b.props();
    }

    private String props() {
        if (out.isEmpty()) return "";
        StringBuilder sb = new StringBuilder();
        for (Map.Entry<String, String> e : out.entrySet()) sb.append(sb.length() == 0 ? '[' : ',').append(e.getKey()).append('=').append(e.getValue());
        return sb.append(']').toString();
    }

    private boolean has(String k) {
        return in.containsKey(k);
    }

    private void take(String k) {
        in.remove(k);
    }

    private int num(String k, int def) {
        Object o = in.remove(k);
        if (o instanceof Number n) return n.intValue();
        if (o instanceof Boolean f) return f ? 1 : 0;
        if (o instanceof String s) {
            if (s.equals("true")) return 1;
            if (s.equals("false")) return 0;
            try {
                return Integer.parseInt(s.trim());
            } catch (NumberFormatException e) {
                return def;
            }
        }
        return def;
    }

    private boolean bit(String k) {
        return num(k, 0) != 0;
    }

    private String text(String k) {
        Object o = in.remove(k);
        return o == null ? "" : String.valueOf(o).trim().toLowerCase(Locale.ROOT);
    }

    private void put(String k, String v) {
        out.put(k, v);
    }

    private void put(String k, boolean v) {
        out.put(k, v ? "true" : "false");
    }

    private void put(String k, int v) {
        out.put(k, Integer.toString(v));
    }

    private static int clamp(int v, int lo, int hi) {
        return Math.max(lo, Math.min(hi, v));
    }

    private static String pick(int v, String... names) {
        return names[Math.floorMod(v, names.length)];
    }

    private static String flip(String f) {
        switch (f) {
            case "north": return "south";
            case "south": return "north";
            case "west": return "east";
            case "east": return "west";
            default: return f;
        }
    }

    private static String ccw(String f) {
        switch (f) {
            case "north": return "west";
            case "west": return "south";
            case "south": return "east";
            case "east": return "north";
            default: return f;
        }
    }

    private static boolean horizontal(String f) {
        return f.equals("north") || f.equals("south") || f.equals("west") || f.equals("east");
    }

    private static boolean direction(String f) {
        return horizontal(f) || f.equals("up") || f.equals("down");
    }

    private String color() {
        String c = text("color");
        if (c.isEmpty()) return "white";
        return c.equals("silver") ? "light_gray" : c;
    }

    private String wood(String key, String def) {
        String t = text(key);
        return t.isEmpty() ? def : t;
    }

    private static String coral(String c) {
        switch (c) {
            case "pink": return "brain";
            case "purple": return "bubble";
            case "red": return "fire";
            case "yellow": return "horn";
            default: return "tube";
        }
    }

    private static String slab1(String t) {
        switch (t) {
            case "sandstone": return "sandstone_slab";
            case "wood": return "petrified_oak_slab";
            case "cobblestone": return "cobblestone_slab";
            case "brick": return "brick_slab";
            case "stone_brick": return "stone_brick_slab";
            case "quartz": return "quartz_slab";
            case "nether_brick": return "nether_brick_slab";
            default: return "smooth_stone_slab";
        }
    }

    private static String slab2(String t) {
        switch (t) {
            case "purpur": return "purpur_slab";
            case "prismarine_rough": return "prismarine_slab";
            case "prismarine_dark": return "dark_prismarine_slab";
            case "prismarine_brick": return "prismarine_brick_slab";
            case "mossy_cobblestone": return "mossy_cobblestone_slab";
            case "smooth_sandstone": return "smooth_sandstone_slab";
            case "red_nether_brick": return "red_nether_brick_slab";
            default: return "red_sandstone_slab";
        }
    }

    private static String slab3(String t) {
        switch (t) {
            case "smooth_red_sandstone": return "smooth_red_sandstone_slab";
            case "polished_andesite": return "polished_andesite_slab";
            case "andesite": return "andesite_slab";
            case "diorite": return "diorite_slab";
            case "polished_diorite": return "polished_diorite_slab";
            case "granite": return "granite_slab";
            case "polished_granite": return "polished_granite_slab";
            default: return "end_stone_brick_slab";
        }
    }

    private static String slab4(String t) {
        switch (t) {
            case "smooth_quartz": return "smooth_quartz_slab";
            case "stone": return "stone_slab";
            case "cut_sandstone": return "cut_sandstone_slab";
            case "cut_red_sandstone": return "cut_red_sandstone_slab";
            default: return "mossy_stone_brick_slab";
        }
    }

    private static String stone(String t) {
        switch (t) {
            case "granite": return "granite";
            case "granite_smooth": return "polished_granite";
            case "diorite": return "diorite";
            case "diorite_smooth": return "polished_diorite";
            case "andesite": return "andesite";
            case "andesite_smooth": return "polished_andesite";
            default: return "stone";
        }
    }

    private static String sandstone(String pre, String t) {
        switch (t) {
            case "heiroglyphs": return "chiseled_" + pre + "sandstone";
            case "cut": return "cut_" + pre + "sandstone";
            case "smooth": return "smooth_" + pre + "sandstone";
            default: return pre + "sandstone";
        }
    }

    private boolean rename() {
        if (id.startsWith("element_") || NONE.contains(id)) return false;
        if (id.startsWith("hard_") && id.contains("glass")) id = id.substring(5);
        if (id.startsWith("darkoak_")) id = "dark_oak_" + id.substring(8);
        switch (id) {
            case "air", "cave_air", "void_air" -> id = "air";
            case "wool", "carpet", "concrete", "concrete_powder", "concretepowder", "stained_glass", "stained_glass_pane" -> {
                String base = id.equals("concretepowder") ? "concrete_powder" : id;
                id = color() + "_" + base;
            }
            case "stained_hardened_clay" -> id = color() + "_terracotta";
            case "shulker_box" -> id = has("color") ? color() + "_shulker_box" : "shulker_box";
            case "undyed_shulker_box" -> id = "shulker_box";
            case "silver_glazed_terracotta" -> id = "light_gray_glazed_terracotta";
            case "planks" -> id = wood("wood_type", "oak") + "_planks";
            case "fence" -> id = wood("wood_type", "oak") + "_fence";
            case "log" -> id = wood("old_log_type", "oak") + "_log";
            case "log2" -> id = wood("new_log_type", "acacia") + "_log";
            case "wood" -> {
                String t = wood("wood_type", "oak");
                id = (bit("stripped_bit") ? "stripped_" : "") + t + "_wood";
            }
            case "leaves" -> id = wood("old_leaf_type", "oak") + "_leaves";
            case "leaves2" -> id = wood("new_leaf_type", "acacia") + "_leaves";
            case "sapling" -> id = wood("sapling_type", "oak") + "_sapling";
            case "wooden_slab" -> id = wood("wood_type", "oak") + "_slab";
            case "double_wooden_slab" -> {
                id = wood("wood_type", "oak") + "_slab";
                dbl = true;
            }
            case "stone_slab", "stone_block_slab" -> id = slab1(text("stone_slab_type"));
            case "double_stone_slab", "double_stone_block_slab" -> {
                id = slab1(text("stone_slab_type"));
                dbl = true;
            }
            case "stone_slab2", "stone_block_slab2" -> id = slab2(text("stone_slab_type_2"));
            case "double_stone_slab2", "double_stone_block_slab2" -> {
                id = slab2(text("stone_slab_type_2"));
                dbl = true;
            }
            case "stone_slab3", "stone_block_slab3" -> id = slab3(text("stone_slab_type_3"));
            case "double_stone_slab3", "double_stone_block_slab3" -> {
                id = slab3(text("stone_slab_type_3"));
                dbl = true;
            }
            case "stone_slab4", "stone_block_slab4" -> id = slab4(text("stone_slab_type_4"));
            case "double_stone_slab4", "double_stone_block_slab4" -> {
                id = slab4(text("stone_slab_type_4"));
                dbl = true;
            }
            case "normal_stone_slab" -> id = "stone_slab";
            case "normal_stone_double_slab" -> {
                id = "stone_slab";
                dbl = true;
            }
            case "stone" -> id = stone(text("stone_type"));
            case "dirt" -> id = text("dirt_type").equals("coarse") ? "coarse_dirt" : "dirt";
            case "sand" -> id = text("sand_type").equals("red") ? "red_sand" : "sand";
            case "sandstone" -> id = sandstone("", text("sand_stone_type"));
            case "red_sandstone" -> id = sandstone("red_", text("sand_stone_type"));
            case "stonebrick" -> {
                String t = text("stone_brick_type");
                id = t.equals("mossy") ? "mossy_stone_bricks" : t.equals("cracked") ? "cracked_stone_bricks" : t.equals("chiseled") ? "chiseled_stone_bricks" : "stone_bricks";
            }
            case "quartz_block" -> {
                String t = text("chisel_type");
                id = t.equals("chiseled") ? "chiseled_quartz_block" : t.equals("lines") ? "quartz_pillar" : t.equals("smooth") ? "smooth_quartz" : "quartz_block";
            }
            case "purpur_block" -> id = text("chisel_type").equals("lines") ? "purpur_pillar" : "purpur_block";
            case "prismarine" -> {
                String t = text("prismarine_block_type");
                id = t.equals("dark") ? "dark_prismarine" : t.equals("bricks") ? "prismarine_bricks" : "prismarine";
            }
            case "cobblestone_wall" -> {
                String t = text("wall_block_type");
                id = (t.isEmpty() ? "cobblestone" : t.equals("end_brick") ? "end_stone_brick" : t) + "_wall";
            }
            case "red_flower" -> {
                switch (text("flower_type")) {
                    case "orchid" -> id = "blue_orchid";
                    case "allium" -> id = "allium";
                    case "houstonia" -> id = "azure_bluet";
                    case "tulip_red" -> id = "red_tulip";
                    case "tulip_orange" -> id = "orange_tulip";
                    case "tulip_white" -> id = "white_tulip";
                    case "tulip_pink" -> id = "pink_tulip";
                    case "oxeye" -> id = "oxeye_daisy";
                    case "cornflower" -> id = "cornflower";
                    case "lily_of_the_valley" -> id = "lily_of_the_valley";
                    default -> id = "poppy";
                }
            }
            case "yellow_flower" -> id = "dandelion";
            case "double_plant" -> {
                switch (text("double_plant_type")) {
                    case "syringa" -> id = "lilac";
                    case "grass" -> id = "tall_grass";
                    case "fern" -> id = "large_fern";
                    case "rose" -> id = "rose_bush";
                    case "paeonia" -> id = "peony";
                    default -> id = "sunflower";
                }
            }
            case "tallgrass" -> id = text("tall_grass_type").equals("fern") ? "fern" : "short_grass";
            case "monster_egg" -> {
                switch (text("monster_egg_stone_type")) {
                    case "cobblestone" -> id = "infested_cobblestone";
                    case "stone_brick" -> id = "infested_stone_bricks";
                    case "mossy_stone_brick" -> id = "infested_mossy_stone_bricks";
                    case "cracked_stone_brick" -> id = "infested_cracked_stone_bricks";
                    case "chiseled_stone_brick" -> id = "infested_chiseled_stone_bricks";
                    default -> id = "infested_stone";
                }
            }
            case "sponge" -> id = text("sponge_type").equals("wet") ? "wet_sponge" : "sponge";
            case "anvil" -> {
                String t = text("damage");
                id = t.equals("slightly_damaged") ? "chipped_anvil" : t.equals("very_damaged") ? "damaged_anvil" : "anvil";
            }
            case "coral_block" -> {
                String c = coral(text("coral_color"));
                id = (bit("dead_bit") ? "dead_" : "") + c + "_coral_block";
            }
            case "coral" -> {
                String c = coral(text("coral_color"));
                id = (bit("dead_bit") ? "dead_" : "") + c + "_coral";
            }
            case "coral_fan" -> id = coral(text("coral_color")) + "_coral_fan";
            case "coral_fan_dead" -> id = "dead_" + coral(text("coral_color")) + "_coral_fan";
            case "coral_fan_hang", "coral_fan_hang2", "coral_fan_hang3" -> {
                boolean t = bit("coral_hang_type_bit");
                String c = id.endsWith("2") ? (t ? "fire" : "bubble") : id.endsWith("3") ? "horn" : (t ? "brain" : "tube");
                id = (bit("dead_bit") ? "dead_" : "") + c + "_coral_wall_fan";
            }
            case "grass" -> id = "grass_block";
            case "web" -> id = "cobweb";
            case "deadbush" -> id = "dead_bush";
            case "reeds" -> id = "sugar_cane";
            case "waterlily" -> id = "lily_pad";
            case "snow_layer" -> id = "snow";
            case "snow" -> id = "snow_block";
            case "lit_pumpkin" -> id = "jack_o_lantern";
            case "melon_block" -> id = "melon";
            case "brick_block" -> id = "bricks";
            case "nether_brick" -> id = "nether_bricks";
            case "red_nether_brick" -> id = "red_nether_bricks";
            case "end_bricks" -> id = "end_stone_bricks";
            case "trapdoor" -> id = "oak_trapdoor";
            case "wooden_door" -> id = "oak_door";
            case "fence_gate" -> id = "oak_fence_gate";
            case "wooden_button" -> id = "oak_button";
            case "wooden_pressure_plate" -> id = "oak_pressure_plate";
            case "stone_stairs" -> id = "cobblestone_stairs";
            case "normal_stone_stairs" -> id = "stone_stairs";
            case "end_brick_stairs" -> id = "end_stone_brick_stairs";
            case "prismarine_bricks_stairs" -> id = "prismarine_brick_stairs";
            case "golden_rail" -> id = "powered_rail";
            case "mob_spawner" -> id = "spawner";
            case "noteblock" -> id = "note_block";
            case "slime" -> id = "slime_block";
            case "magma" -> id = "magma_block";
            case "sealantern" -> id = "sea_lantern";
            case "quartz_ore" -> id = "nether_quartz_ore";
            case "hardened_clay" -> id = "terracotta";
            case "invisible_bedrock" -> id = "barrier";
            case "flowing_water" -> id = "water";
            case "flowing_lava" -> id = "lava";
            case "portal" -> id = "nether_portal";
            case "grass_path" -> id = "dirt_path";
            case "waxed_copper" -> id = "waxed_copper_block";
            case "chain" -> id = "iron_chain";
            case "frog_spawn" -> id = "frogspawn";
            case "azalea_leaves_flowered" -> id = "flowering_azalea_leaves";
            case "stonecutter_block" -> id = "stonecutter";
            case "glowingobsidian" -> id = "obsidian";
            case "piston_arm_collision", "pistonarmcollision" -> id = "piston_head";
            case "sticky_piston_arm_collision", "stickypistonarmcollision" -> {
                id = "piston_head";
                put("type", "sticky");
            }
            case "lit_furnace", "lit_blast_furnace", "lit_smoker", "lit_redstone_lamp", "lit_redstone_ore", "lit_deepslate_redstone_ore" -> {
                id = id.substring(4);
                put("lit", true);
            }
            case "furnace", "blast_furnace", "smoker", "redstone_lamp", "redstone_ore", "deepslate_redstone_ore" -> put("lit", false);
            case "powered_repeater", "unpowered_repeater" -> {
                put("powered", id.startsWith("powered"));
                id = "repeater";
            }
            case "powered_comparator", "unpowered_comparator" -> {
                boolean p = id.startsWith("powered");
                id = "comparator";
                if (!has("output_lit_bit")) put("powered", p);
            }
            case "daylight_detector", "daylight_detector_inverted" -> {
                put("inverted", id.endsWith("inverted"));
                id = "daylight_detector";
            }
            case "trip_wire" -> id = "tripwire";
            case "standing_sign" -> id = "oak_sign";
            case "wall_sign" -> id = "oak_wall_sign";
            case "standing_banner" -> id = "white_banner";
            case "wall_banner" -> id = "white_wall_banner";
            case "bed" -> id = "red_bed";
            case "beetroot" -> id = "beetroots";
            case "skull" -> id = "skeleton_skull";
            case "light_block" -> {
                id = "light";
                put("level", clamp(num("block_light_level", 15), 0, 15));
            }
            case "cave_vines" -> put("berries", false);
            case "cave_vines_body_with_berries" -> {
                id = "cave_vines_plant";
                put("berries", true);
            }
            case "cave_vines_head_with_berries" -> {
                id = "cave_vines";
                put("berries", true);
            }
            case "small_dripleaf_block" -> id = "small_dripleaf";
            case "big_dripleaf" -> {
                if (has("big_dripleaf_head") && !bit("big_dripleaf_head")) {
                    id = "big_dripleaf_stem";
                    take("big_dripleaf_tilt");
                }
            }
            case "seagrass" -> {
                String t = text("sea_grass_type");
                if (t.equals("double_top") || t.equals("double_bot")) {
                    id = "tall_seagrass";
                    put("half", t.equals("double_top") ? "upper" : "lower");
                }
            }
            case "cauldron" -> {
                String l = text("cauldron_liquid");
                int f = num("fill_level", 0);
                if (f > 0) {
                    id = l.equals("lava") ? "lava_cauldron" : l.equals("powder_snow") ? "powder_snow_cauldron" : "water_cauldron";
                    if (!id.equals("lava_cauldron")) put("level", clamp((f + 1) / 2, 1, 3));
                }
            }
            case "lava_cauldron" -> {
                take("fill_level");
                take("cauldron_liquid");
            }
            case "brown_mushroom_block", "red_mushroom_block", "mushroom_stem" -> mushroom();
            case "unlit_redstone_torch" -> {
                id = "redstone_torch";
                put("lit", false);
            }
            case "redstone_torch" -> put("lit", true);
            case "pumpkin" -> {
                take("direction");
                take("minecraft:cardinal_direction");
            }
            default -> {
                if (id.endsWith("_standing_sign")) {
                    id = id.substring(0, id.length() - 14) + "_sign";
                } else if (id.endsWith("_double_slab")) {
                    id = id.substring(0, id.length() - 12) + "_slab";
                    dbl = true;
                } else if (id.startsWith("light_block_")) {
                    int lv;
                    try {
                        lv = Integer.parseInt(id.substring(12));
                    } catch (NumberFormatException e) {
                        lv = 15;
                    }
                    id = "light";
                    put("level", clamp(lv, 0, 15));
                }
            }
        }
        if (id.equals("torch") || id.equals("soul_torch") || id.equals("redstone_torch") || id.equals("copper_torch")) {
            String t = text("torch_facing_direction");
            if (horizontal(t)) {
                id = id.equals("torch") ? "wall_torch" : id.replace("_torch", "_wall_torch");
                put("facing", flip(t));
            }
        }
        if (id.endsWith("_hanging_sign")) hangingSign();
        return true;
    }

    private void mushroom() {
        int b = num("huge_mushroom_bits", id.equals("mushroom_stem") ? 15 : 14);
        boolean up, down, n, s, e, w;
        if (id.equals("mushroom_stem") || b == 10 || b == 15) {
            id = "mushroom_stem";
            boolean all = b == 15;
            up = all;
            down = all;
            n = s = e = w = true;
        } else if (b >= 1 && b <= 9) {
            up = true;
            down = false;
            n = b <= 3;
            s = b >= 7;
            w = b % 3 == 1;
            e = b % 3 == 0;
        } else {
            boolean all = b != 0;
            up = down = n = s = e = w = all;
        }
        put("down", down);
        put("east", e);
        put("north", n);
        put("south", s);
        put("up", up);
        put("west", w);
    }

    private void hangingSign() {
        boolean hanging = !has("hanging") || bit("hanging");
        if (!hanging) {
            id = id.replace("_hanging_sign", "_wall_hanging_sign");
            take("ground_sign_direction");
            take("attached_bit");
            int v = num("facing_direction", 2);
            put("facing", v >= 2 && v <= 5 ? SIX[v] : "north");
            return;
        }
        boolean att = bit("attached_bit");
        int rot;
        if (att && has("ground_sign_direction")) {
            rot = num("ground_sign_direction", 0) & 15;
            take("facing_direction");
        } else {
            take("ground_sign_direction");
            int v = num("facing_direction", 3);
            rot = v == 2 ? 8 : v == 4 ? 4 : v == 5 ? 12 : 0;
        }
        put("attached", att);
        put("rotation", rot);
    }

    private boolean skull() {
        return id.endsWith("_skull") || id.endsWith("_head") && !id.equals("piston_head");
    }

    private void facingDirection(int v) {
        String f = v >= 0 && v <= 5 ? SIX[v] : "north";
        if (id.endsWith("_button")) {
            put("face", v == 0 ? "ceiling" : v == 1 ? "floor" : "wall");
            put("facing", v <= 1 ? "north" : f);
            return;
        }
        if (skull()) {
            if (v >= 2 && v <= 5) {
                id = id.endsWith("_skull") ? id.substring(0, id.length() - 6) + "_wall_skull" : id.substring(0, id.length() - 5) + "_wall_head";
                put("facing", f);
            } else {
                put("rotation", 0);
            }
            return;
        }
        if (id.equals("melon_stem") || id.equals("pumpkin_stem")) {
            if (v >= 2 && v <= 5) {
                id = "attached_" + id;
                put("facing", f);
                out.remove("age");
            }
            return;
        }
        if (id.equals("piston") || id.equals("sticky_piston") || id.equals("piston_head") || id.equals("end_rod")) f = flip(f);
        if (id.equals("hopper") && v == 1) f = "down";
        boolean six = ALL_SIX.contains(id) || id.endsWith("shulker_box") || id.endsWith("lightning_rod");
        if (!six && !horizontal(f)) f = "north";
        put("facing", f);
    }

    private void growth(int g) {
        g = clamp(g, 0, 7);
        switch (id) {
            case "beetroots" -> put("age", g < 2 ? 0 : g < 4 ? 1 : g < 7 ? 2 : 3);
            case "sweet_berry_bush" -> put("age", Math.min(g, 3));
            case "torchflower_crop" -> put("age", Math.min(g, 1));
            case "pitcher_crop" -> put("age", Math.min(g, 4));
            case "pink_petals", "wildflowers" -> put("flower_amount", Math.min(g, 3) + 1);
            case "leaf_litter" -> put("segment_amount", Math.min(g, 3) + 1);
            default -> {
                if (!out.containsKey("age") && !id.startsWith("attached_")) put("age", g);
            }
        }
    }

    private void states() {
        if (dbl) {
            put("type", "double");
            take("top_slot_bit");
            take("minecraft:vertical_half");
        } else if (has("top_slot_bit") || has("minecraft:vertical_half")) {
            boolean top = has("top_slot_bit") ? bit("top_slot_bit") : text("minecraft:vertical_half").equals("top");
            take("minecraft:vertical_half");
            put("type", top ? "top" : "bottom");
        }
        if (has("weirdo_direction")) put("facing", pick(num("weirdo_direction", 0), "east", "west", "south", "north"));
        if (has("upside_down_bit")) put("half", bit("upside_down_bit") ? "top" : "bottom");
        if (has("direction")) {
            int v = num("direction", 0);
            if (id.endsWith("_door")) put("facing", pick(v, "east", "south", "west", "north"));
            else if (id.endsWith("_trapdoor")) put("facing", pick(v, "east", "west", "south", "north"));
            else put("facing", pick(v, "south", "west", "north", "east"));
        }
        if (has("minecraft:cardinal_direction")) {
            String f = text("minecraft:cardinal_direction");
            if (horizontal(f)) put("facing", id.endsWith("_door") ? ccw(f) : f);
        }
        if (has("minecraft:facing_direction")) {
            String f = text("minecraft:facing_direction");
            if (direction(f)) {
                int v = java.util.Arrays.asList(SIX).indexOf(f);
                facingDirection(v);
            }
        }
        if (has("minecraft:block_face")) {
            String f = text("minecraft:block_face");
            if (direction(f)) put("facing", f);
        }
        if (has("facing_direction")) facingDirection(num("facing_direction", 2));
        if (has("ground_sign_direction")) put("rotation", num("ground_sign_direction", 0) & 15);
        if (has("pillar_axis")) {
            String a = text("pillar_axis");
            put("axis", a.equals("x") || a.equals("z") ? a : "y");
        }
        if (has("portal_axis")) put("axis", text("portal_axis").equals("z") ? "z" : "x");
        if (has("open_bit")) put(id.equals("lever") ? "powered" : "open", bit("open_bit"));
        if (has("powered_bit")) put("powered", bit("powered_bit"));
        if (has("button_pressed_bit")) put("powered", bit("button_pressed_bit"));
        if (has("rail_data_bit")) put("powered", bit("rail_data_bit"));
        if (has("output_lit_bit")) put("powered", bit("output_lit_bit"));
        if (has("output_subtract_bit")) put("mode", bit("output_subtract_bit") ? "subtract" : "compare");
        if (has("in_wall_bit")) put("in_wall", bit("in_wall_bit"));
        if (has("upper_block_bit")) {
            boolean up = bit("upper_block_bit");
            if (id.equals("pale_moss_carpet")) put("bottom", !up);
            else put("half", up ? "upper" : "lower");
        }
        if (has("door_hinge_bit")) put("hinge", bit("door_hinge_bit") ? "right" : "left");
        if (has("head_piece_bit")) put("part", bit("head_piece_bit") ? "head" : "foot");
        if (has("occupied_bit")) put("occupied", bit("occupied_bit"));
        if (has("persistent_bit")) put("persistent", bit("persistent_bit"));
        if (has("attached_bit")) put("attached", bit("attached_bit"));
        if (has("disarmed_bit")) put("disarmed", bit("disarmed_bit"));
        if (has("triggered_bit")) put("triggered", bit("triggered_bit"));
        if (has("conditional_bit")) put("conditional", bit("conditional_bit"));
        if (has("end_portal_eye_bit")) put("eye", bit("end_portal_eye_bit"));
        if (has("explode_bit")) put("unstable", bit("explode_bit"));
        if (has("toggle_bit")) {
            boolean t = bit("toggle_bit");
            if (id.equals("hopper")) put("enabled", !t);
            else if (id.equals("bell")) put("powered", t);
        }
        if (has("age_bit")) {
            boolean a = bit("age_bit");
            if (id.endsWith("_sapling") || id.equals("bamboo")) put("stage", a ? 1 : 0);
        }
        if (has("brewing_stand_slot_a_bit")) put("has_bottle_0", bit("brewing_stand_slot_a_bit"));
        if (has("brewing_stand_slot_b_bit")) put("has_bottle_1", bit("brewing_stand_slot_b_bit"));
        if (has("brewing_stand_slot_c_bit")) put("has_bottle_2", bit("brewing_stand_slot_c_bit"));
        if (has("dead_bit")) {
            boolean dd = bit("dead_bit");
            if (id.equals("sea_pickle")) put("waterlogged", !dd);
        }
        if (has("hanging")) {
            boolean hg = bit("hanging");
            if (id.equals("pointed_dripstone")) put("vertical_direction", hg ? "down" : "up");
            else put("hanging", hg);
        }
        if (has("extinguished")) put("lit", !bit("extinguished"));
        if (has("candles")) put("candles", clamp(num("candles", 0) + 1, 1, 4));
        if (has("growth")) growth(num("growth", 0));
        for (String k : new String[] {"growing_plant_age", "twisting_vines_age", "weeping_vines_age", "kelp_age"})
            if (has(k)) put("age", clamp(num(k, 0), 0, 25));
        if (has("liquid_depth")) put("level", num("liquid_depth", 0) & 15);
        if (has("moisturized_amount")) put("moisture", clamp(num("moisturized_amount", 0), 0, 7));
        if (has("height")) {
            int hh = num("height", 0);
            if (id.equals("snow")) put("layers", clamp(hh + 1, 1, 8));
        }
        if (has("cluster_count")) put("pickles", clamp(num("cluster_count", 0) + 1, 1, 4));
        if (has("bite_counter")) put("bites", clamp(num("bite_counter", 0), 0, 6));
        if (has("composter_fill_level")) put("level", clamp(num("composter_fill_level", 0), 0, 8));
        if (has("respawn_anchor_charge")) put("charges", clamp(num("respawn_anchor_charge", 0), 0, 4));
        if (has("repeater_delay")) put("delay", clamp(num("repeater_delay", 0) + 1, 1, 4));
        if (has("redstone_signal")) {
            int sig = num("redstone_signal", 0) & 15;
            if (id.endsWith("_pressure_plate") && !id.contains("weighted")) put("powered", sig > 0);
            else put("power", sig);
        }
        if (has("rail_direction")) put("shape", pick(clamp(num("rail_direction", 0), 0, 9), "north_south", "east_west", "ascending_east",
                "ascending_west", "ascending_north", "ascending_south", "south_east", "south_west", "north_west", "north_east"));
        for (String dir : new String[] {"east", "north", "south", "west"}) {
            String k = "wall_connection_type_" + dir;
            if (has(k)) put(dir, side(text(k)));
            k = "pale_moss_carpet_side_" + dir;
            if (has(k)) put(dir, side(text(k)));
        }
        if (has("wall_post_bit")) put("up", bit("wall_post_bit"));
        if (has("vine_direction_bits")) {
            int v = num("vine_direction_bits", 0);
            put("east", (v & 8) != 0);
            put("north", (v & 4) != 0);
            put("south", (v & 1) != 0);
            put("up", false);
            put("west", (v & 2) != 0);
        }
        if (has("multi_face_direction_bits")) {
            int v = num("multi_face_direction_bits", 0);
            put("down", (v & 1) != 0);
            put("east", (v & 32) != 0);
            put("north", (v & 16) != 0);
            put("south", (v & 4) != 0);
            put("up", (v & 2) != 0);
            put("west", (v & 8) != 0);
        }
        if (has("coral_direction")) put("facing", pick(num("coral_direction", 0), "west", "east", "north", "south"));
        if (has("stability")) put("distance", clamp(num("stability", 0), 0, 7));
        if (has("drag_down")) put("drag", bit("drag_down"));
        if (has("big_dripleaf_tilt")) {
            String t = text("big_dripleaf_tilt");
            put("tilt", t.equals("partial_tilt") ? "partial" : t.equals("full_tilt") ? "full" : t.equals("unstable") ? "unstable" : "none");
        }
        if (has("dripstone_thickness")) {
            String t = text("dripstone_thickness");
            put("thickness", t.equals("merge") ? "tip_merge" : t.isEmpty() ? "tip" : t);
        }
        if (has("sculk_sensor_phase")) put("sculk_sensor_phase", pick(clamp(num("sculk_sensor_phase", 0), 0, 2), "inactive", "active", "cooldown"));
        if (has("active")) {
            boolean a = bit("active");
            if (id.equals("sculk_shrieker")) put("shrieking", a);
        }
        if (has("cracked_state")) {
            String t = text("cracked_state");
            put("hatch", t.equals("max_cracked") ? 2 : t.equals("cracked") ? 1 : 0);
        }
        if (has("turtle_egg_count")) {
            String t = text("turtle_egg_count");
            put("eggs", t.startsWith("four") ? 4 : t.startsWith("three") ? 3 : t.startsWith("two") ? 2 : 1);
        }
        if (has("propagule_stage")) put("age", clamp(num("propagule_stage", 0), 0, 4));
        if (has("bamboo_leaf_size")) {
            String t = text("bamboo_leaf_size");
            put("leaves", t.equals("small_leaves") ? "small" : t.equals("large_leaves") ? "large" : "none");
        }
        if (has("bamboo_stalk_thickness")) put("age", text("bamboo_stalk_thickness").equals("thick") ? 1 : 0);
        if (has("lever_direction")) {
            String t = text("lever_direction");
            switch (t) {
                case "down_east_west" -> {
                    put("face", "ceiling");
                    put("facing", "east");
                }
                case "down_north_south" -> {
                    put("face", "ceiling");
                    put("facing", "north");
                }
                case "up_east_west" -> {
                    put("face", "floor");
                    put("facing", "east");
                }
                case "up_north_south" -> {
                    put("face", "floor");
                    put("facing", "north");
                }
                default -> {
                    put("face", "wall");
                    put("facing", horizontal(t) ? t : "north");
                }
            }
        }
        if (has("attachment")) {
            String t = text("attachment");
            if (id.equals("bell")) {
                put("attachment", t.equals("hanging") ? "ceiling" : t.equals("side") ? "single_wall" : t.equals("multiple") ? "double_wall" : "floor");
            } else if (id.equals("grindstone")) {
                put("face", t.equals("hanging") ? "ceiling" : t.equals("standing") ? "floor" : "wall");
            }
        }
        if (has("brushed_progress")) put("dusted", clamp(num("brushed_progress", 0), 0, 3));
        if (has("books_stored")) {
            int v = num("books_stored", 0);
            for (int i = 0; i < 6; i++) put("slot_" + i + "_occupied", (v >> i & 1) != 0);
        }
        if (has("structure_block_type")) {
            String t = text("structure_block_type");
            put("mode", t.equals("save") || t.equals("load") || t.equals("corner") ? t : "data");
        }
        if (has("trial_spawner_state")) put("trial_spawner_state", pick(clamp(num("trial_spawner_state", 0), 0, 5), "inactive",
                "waiting_for_players", "active", "waiting_for_reward_ejection", "ejecting_reward", "cooldown"));
        if (has("rehydration_level")) put("hydration", clamp(num("rehydration_level", 0), 0, 3));
        if (has("block_light_level")) put("level", clamp(num("block_light_level", 15), 0, 15));
    }

    private static String side(String t) {
        return t.equals("short") ? "low" : t.equals("tall") ? "tall" : "none";
    }

    private void rest() {
        for (Map.Entry<String, Object> e : in.entrySet()) {
            String k = e.getKey();
            if (k.isEmpty() || k.length() > 64 || k.endsWith("_bit") || DROP.contains(k) || out.containsKey(k)) continue;
            boolean good = true;
            for (int i = 0; i < k.length() && good; i++) {
                char ch = k.charAt(i);
                good = (ch >= 'a' && ch <= 'z') || (ch >= '0' && ch <= '9') || ch == '_';
            }
            if (!good) continue;
            Object v = e.getValue();
            String sv;
            if (v instanceof Byte b) sv = b != 0 ? "true" : "false";
            else if (v instanceof Boolean f) sv = f ? "true" : "false";
            else if (v instanceof Number n) sv = Long.toString(n.longValue());
            else if (v instanceof String s) sv = s.trim().toLowerCase(Locale.ROOT);
            else continue;
            if (sv.isEmpty() || sv.length() > 64) continue;
            boolean ok = true;
            for (int i = 0; i < sv.length() && ok; i++) {
                char ch = sv.charAt(i);
                ok = (ch >= 'a' && ch <= 'z') || (ch >= '0' && ch <= '9') || ch == '_';
            }
            if (ok) out.put(k, sv);
        }
        in.clear();
    }
}
