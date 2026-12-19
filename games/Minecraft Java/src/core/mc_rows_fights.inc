void FightRows(Model& m) {
    Toggle(m, Combat, "Auras", "killaura", "Kill aura", "Hits the closest target in reach each time your attack is fully charged");
    Toggle(m, Combat, "Auras", "killauralegit", "Kill aura slow",
           "Only hits targets near your crosshair. Your view turns smoothly to them and every hit waits for a full charge");
    Toggle(m, Combat, "Auras", "multiaura", "Multi aura",
           "Hits several targets in reach with each swing, up to 5. The first hit is full strength, the others are weaker");
    Toggle(m, Combat, "Auras", "clickaura", "Click aura", "When you click to attack, you hit the closest target in reach, even if you are not looking at it");
    Toggle(m, Combat, "Auras", "tpaura", "TP aura", "Hops around the closest target in small steps while hitting it. Only in your own world");
    Toggle(m, Combat, "Auras", "triggerbot", "Trigger bot", "Hits the target under your crosshair as soon as your attack is charged");
    Toggle(m, Combat, "Auras", "crystalaura", "Crystal aura",
           "Places end crystals on obsidian next to targets and blows them up. Needs crystals in your hand or hotbar. The blast can hurt "
           "you too");
    Toggle(m, Combat, "Auras", "anchoraura", "Anchor aura",
           "Places respawn anchors next to targets, charges them with glowstone and blows them up. Needs both in your hotbar. Not in the "
           "Nether. The blast can hurt you too");
    ModPage(m, Combat, "Auras", "m_auras", "Aura settings", "Who gets hit, your reach and the settings of each aura");
    Toggle(m, Combat, "Aim", "aimassist", "Aim assist", "Turns your view slowly toward the target closest to your crosshair");
    Toggle(m, Combat, "Aim", "bowaimbot", "Bow aimbot",
           "While you draw a bow or hold a loaded crossbow, aims at the target closest to your crosshair and makes up for the arrow drop");
    ModPage(m, Combat, "Aim", "m_aim", "Aim settings", "How wide, how fast and how far the aim helpers look");
    Toggle(m, Combat, "Damage", "criticals", "Criticals",
           "When you hit something while standing, you hop first and the hit lands on the way down as a critical hit. Not while sprinting");
    Toggle(m, Combat, "Damage", "arrowdmg", "Arrow damage", "Arrows you shoot from a bow or crossbow hit harder. Only in your own world");
    Toggle(m, Combat, "Damage", "macedmg", "Mace damage", "Mace hits count as if you fell from the height you pick. Only in your own world");
    Toggle(m, Combat, "Damage", "attributeswap", "Attribute swap",
           "For each hit you switch to the hotbar slot you pick and straight back, so the hit also uses that item's enchantments");
    Toggle(m, Combat, "Damage", "autosword", "Auto sword", "Switches to the strongest weapon in your hotbar when you hit something");
    ModPage(m, Combat, "Damage", "m_damage", "Damage settings", "Arrow and mace strength, swap slot and Auto sword");
    Toggle(m, Combat, "Bots", "fightbot", "Fight bot",
           "Walks to the closest target, jumps up steps and fights it. Uses the targets from Aura settings");
    Toggle(m, Combat, "Bots", "protect", "Protect", "Follows a player and fights monsters that come close to them");
    ModPage(m, Combat, "Bots", "m_bots", "Bot settings", "How far Fight bot looks and who Protect follows");
    Toggle(m, Combat, "Stay alive", "antiknockback", "Anti knockback",
           "You get pushed less when you are hit or caught in an explosion. Pick how much push you keep");
    Toggle(m, Combat, "Stay alive", "autoarmor", "Auto armor", "Puts on the best armor from your inventory, one piece at a time");
    Toggle(m, Combat, "Stay alive", "autototem", "Auto totem", "Keeps a totem of undying in your off-hand while you have one left");
    Toggle(m, Combat, "Stay alive", "autopotion", "Auto potion",
           "Throws a splash potion of healing at your feet when your health is low. The potions must be in your hotbar");
    Toggle(m, Combat, "Stay alive", "autosoup", "Auto soup", "Eats soup or stew from your hotbar when your health is low");
    Toggle(m, Combat, "Stay alive", "autorespawn", "Auto respawn", "Respawns you right after you die. Not in Hardcore");
    Toggle(m, Combat, "Stay alive", "autoleave", "Auto leave", "Leaves the world or server when your health is low, then turns itself off");
    ModPage(m, Combat, "Stay alive", "m_alive", "Stay alive settings", "Push you keep and the health levels that start each helper");

    const char* targets = "set_m_auras|Targets";
    ModOption(m, targets, "m_targets_players", "Players", "Hit other players", true);
    ModOption(m, targets, "m_targets_mobs", "Monsters", "Hit hostile mobs", true);
    ModOption(m, targets, "m_targets_animals", "Animals and others", "Hit animals, villagers and other creatures", false);
    ModOption(m, targets, "m_targets_team", "Skip teammates", "Leave players on your team alone", true);
    ModSlider(m, targets, "m_targets_reach", "Reach", "How far the auras and bots hit. Never more than your normal reach", 1.0f, 6.0f, 3.0f, 0.1f,
              "%.1f blocks");
    ModOption(m, "set_m_auras|Kill aura", "m_killaura_full", "Wait for full charge",
              "When off, you hit every 2 ticks, which does less damage per hit", true);
    const char* slow = "set_m_auras|Kill aura slow";
    ModSlider(m, slow, "m_slowaura_fov", "View angle", "How far from your crosshair a target can be", 20.0f, 180.0f, 60.0f, 5.0f, "%.0f degrees");
    ModSlider(m, slow, "m_slowaura_turn", "Turn speed", "How fast your view turns, in degrees per tick", 2.0f, 30.0f, 10.0f, 1.0f, "%.0f");
    ModSlider(m, "set_m_auras|Multi aura", "m_multiaura_count", "Targets per swing", "How many targets each swing hits", 2.0f, 5.0f, 3.0f, 1.0f,
              "%.0f");
    ModSlider(m, "set_m_auras|TP aura", "m_tpaura_hop", "Hop size", "How far each hop goes. You hop once every 4 ticks", 0.2f, 1.0f, 0.5f, 0.1f,
              "%.1f blocks");
    ModOption(m, "set_m_auras|Trigger bot", "m_triggerbot_full", "Wait for full charge",
              "When off, you hit every 2 ticks, which does less damage per hit", true);
    const char* crystal = "set_m_auras|Crystal aura";
    ModOption(m, crystal, "m_crystal_place", "Place crystals", "When off, it only blows up crystals that are already there", true);
    ModSlider(m, crystal, "m_crystal_safe", "Safe distance", "Crystals closer to you than this are never placed or blown up", 1.0f, 5.0f, 3.0f,
              0.5f, "%.1f blocks");
    ModSlider(m, crystal, "m_crystal_speed", "Actions per tick", "How many crystals it may place or blow up each tick", 1.0f, 4.0f, 2.0f, 1.0f,
              "%.0f");
    const char* anchor = "set_m_auras|Anchor aura";
    ModOption(m, anchor, "m_anchor_place", "Place anchors", "When off, it only uses anchors that are already there", true);
    ModSlider(m, anchor, "m_anchor_safe", "Safe distance", "Anchors closer to you than this are never placed or blown up", 1.0f, 5.0f, 3.0f, 0.5f,
              "%.1f blocks");
    ModSlider(m, anchor, "m_anchor_speed", "Actions per tick", "How many anchors it may place, charge or blow up every other tick", 1.0f, 3.0f,
              1.0f, 1.0f, "%.0f");

    const char* assist = "set_m_aim|Aim assist";
    ModSlider(m, assist, "m_aimassist_fov", "View angle", "How far from your crosshair a target can be", 10.0f, 180.0f, 60.0f, 5.0f,
              "%.0f degrees");
    ModSlider(m, assist, "m_aimassist_speed", "Turn speed", "How fast your view turns, in degrees per tick", 1.0f, 20.0f, 4.0f, 1.0f, "%.0f");
    ModSlider(m, assist, "m_aimassist_range", "Range", "How far away targets can be", 2.0f, 8.0f, 5.0f, 0.5f, "%.1f blocks");
    ModSlider(m, "set_m_aim|Bow aimbot", "m_bowaim_range", "Range", "How far away targets can be", 5.0f, 80.0f, 40.0f, 1.0f, "%.0f blocks");

    ModSlider(m, "set_m_damage|Arrow damage", "m_arrowdmg_mult", "Damage", "How much harder your arrows hit", 1.0f, 5.0f, 2.0f, 0.5f, "%.1fx");
    ModSlider(m, "set_m_damage|Mace damage", "m_macedmg_height", "Fall height", "Each mace hit counts as a fall from this height", 2.0f, 20.0f,
              6.0f, 1.0f, "%.0f blocks");
    ModSlider(m, "set_m_damage|Attribute swap", "m_attrswap_slot", "Hotbar slot", "The slot you switch to for each hit", 1.0f, 9.0f, 1.0f, 1.0f,
              "%.0f");
    ModOption(m, "set_m_damage|Auto sword", "m_autosword_back", "Switch back after the hit",
              "When off, you keep holding the weapon it picked", false);

    ModSlider(m, "set_m_bots|Fight bot", "m_fightbot_range", "Search range", "How far away Fight bot looks for targets", 4.0f, 32.0f, 16.0f, 1.0f,
              "%.0f blocks");
    const char* protect = "set_m_bots|Protect";
    ModInput(m, protect, "m_protect_name", "Who to protect", "A player name. Leave it empty to protect the closest player", {"Player name"}, "Set");
    ModSlider(m, protect, "m_protect_dist", "Follow distance", "How close you stay to them", 2.0f, 8.0f, 3.0f, 0.5f, "%.1f blocks");

    ModSlider(m, "set_m_alive|Anti knockback", "m_antikb_keep", "Push you keep", "0 means no push at all, 100 is the normal push", 0.0f, 100.0f,
              0.0f, 5.0f, "%.0f%%");
    ModSlider(m, "set_m_alive|Auto armor", "m_autoarmor_delay", "Wait between changes", "In ticks, 20 ticks is one second", 2.0f, 20.0f, 5.0f,
              1.0f, "%.0f");
    ModSlider(m, "set_m_alive|Auto potion", "m_autopotion_health", "Throw at health", "20 is full health, each heart is 2", 1.0f, 19.0f, 10.0f,
              1.0f, "%.0f");
    ModSlider(m, "set_m_alive|Auto soup", "m_autosoup_health", "Eat at health", "20 is full health, each heart is 2", 1.0f, 19.0f, 12.0f, 1.0f,
              "%.0f");
    ModSlider(m, "set_m_alive|Auto leave", "m_autoleave_health", "Leave at health", "20 is full health, each heart is 2", 1.0f, 19.0f, 6.0f, 1.0f,
              "%.0f");
}
