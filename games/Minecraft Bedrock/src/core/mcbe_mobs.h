#pragma once

namespace mcbe::mobs {

enum Group { Players, Hostile, Animals, Villagers, Water, Bosses, Items, Other, GroupCount };

struct Pick {
    const char* ids;
    const char* name;
    Group group;
};

inline const char* GroupName(Group g) {
    switch (g) {
    case Players: return "Players";
    case Hostile: return "Hostile mobs";
    case Animals: return "Animals";
    case Villagers: return "Villagers";
    case Water: return "Water mobs";
    case Bosses: return "Bosses";
    case Items: return "Items";
    default: return "Other";
    }
}

inline const Pick kPicks[] = {
    {"player", "Players", Players},
    {"zombie", "Zombie", Hostile},
    {"husk", "Husk", Hostile},
    {"zombie_villager_v2|zombie_villager", "Zombie villager", Hostile},
    {"skeleton", "Skeleton", Hostile},
    {"stray", "Stray", Hostile},
    {"bogged", "Bogged", Hostile},
    {"wither_skeleton", "Wither skeleton", Hostile},
    {"creeper", "Creeper", Hostile},
    {"spider", "Spider", Hostile},
    {"cave_spider", "Cave spider", Hostile},
    {"enderman", "Enderman", Hostile},
    {"endermite", "Endermite", Hostile},
    {"silverfish", "Silverfish", Hostile},
    {"slime", "Slime", Hostile},
    {"magma_cube", "Magma cube", Hostile},
    {"blaze", "Blaze", Hostile},
    {"ghast", "Ghast", Hostile},
    {"witch", "Witch", Hostile},
    {"pillager", "Pillager", Hostile},
    {"vindicator", "Vindicator", Hostile},
    {"evocation_illager", "Evoker", Hostile},
    {"vex", "Vex", Hostile},
    {"ravager", "Ravager", Hostile},
    {"phantom", "Phantom", Hostile},
    {"shulker", "Shulker", Hostile},
    {"piglin", "Piglin", Hostile},
    {"piglin_brute", "Piglin brute", Hostile},
    {"hoglin", "Hoglin", Hostile},
    {"zoglin", "Zoglin", Hostile},
    {"zombie_pigman", "Zombified piglin", Hostile},
    {"breeze", "Breeze", Hostile},
    {"creaking", "Creaking", Hostile},
    {"ender_dragon", "Ender Dragon", Bosses},
    {"wither", "Wither", Bosses},
    {"warden", "Warden", Bosses},
    {"elder_guardian", "Elder guardian", Bosses},
    {"villager_v2|villager", "Villager", Villagers},
    {"wandering_trader", "Wandering trader", Villagers},
    {"iron_golem", "Iron golem", Villagers},
    {"cod", "Cod", Water},
    {"salmon", "Salmon", Water},
    {"pufferfish", "Pufferfish", Water},
    {"tropicalfish", "Tropical fish", Water},
    {"squid", "Squid", Water},
    {"glow_squid", "Glow squid", Water},
    {"dolphin", "Dolphin", Water},
    {"guardian", "Guardian", Water},
    {"drowned", "Drowned", Water},
    {"axolotl", "Axolotl", Water},
    {"tadpole", "Tadpole", Water},
    {"turtle", "Turtle", Water},
    {"allay", "Allay", Animals},
    {"armadillo", "Armadillo", Animals},
    {"bat", "Bat", Animals},
    {"bee", "Bee", Animals},
    {"camel", "Camel", Animals},
    {"cat", "Cat", Animals},
    {"chicken", "Chicken", Animals},
    {"cow", "Cow", Animals},
    {"donkey", "Donkey", Animals},
    {"fox", "Fox", Animals},
    {"frog", "Frog", Animals},
    {"goat", "Goat", Animals},
    {"horse", "Horse", Animals},
    {"llama|trader_llama", "Llama", Animals},
    {"mooshroom", "Mooshroom", Animals},
    {"mule", "Mule", Animals},
    {"ocelot", "Ocelot", Animals},
    {"panda", "Panda", Animals},
    {"parrot", "Parrot", Animals},
    {"pig", "Pig", Animals},
    {"polar_bear", "Polar bear", Animals},
    {"rabbit", "Rabbit", Animals},
    {"sheep", "Sheep", Animals},
    {"skeleton_horse", "Skeleton horse", Animals},
    {"zombie_horse", "Zombie horse", Animals},
    {"sniffer", "Sniffer", Animals},
    {"strider", "Strider", Animals},
    {"wolf", "Wolf", Animals},
    {"snow_golem", "Snow golem", Animals},
    {"happy_ghast", "Happy ghast", Animals},
    {"copper_golem", "Copper golem", Animals},
    {"item", "Dropped items", Items},
    {"", "Other mobs", Other},
};

inline const char* const kNotMobs[] = {
    "xp_orb", "arrow", "boat", "chest_boat", "minecart", "chest_minecart", "hopper_minecart", "tnt_minecart",
    "command_block_minecart", "falling_block", "tnt", "ender_pearl", "snowball", "egg", "fireball", "small_fireball",
    "dragon_fireball", "wither_skull", "wither_skull_dangerous", "shulker_bullet", "llama_spit", "fishing_hook",
    "lightning_bolt", "area_effect_cloud", "painting", "leash_knot", "armor_stand", "ender_crystal", "eye_of_ender_signal",
    "fireworks_rocket", "splash_potion", "lingering_potion", "xp_bottle", "thrown_trident", "wind_charge_projectile",
    "breeze_wind_charge_projectile", "evocation_fang", "agent", "npc", "tripod_camera", "balloon", "ice_bomb",
    "elder_guardian_ghost", "chalkboard", "moving_block", "shield", "fishing_bobber", "item_frame", "glow_frame",
    "trident", "spectral_arrow", "egg_projectile", "ominous_item_spawner"};

}
