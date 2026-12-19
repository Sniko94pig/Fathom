void FightRows(Model& m) {
    Toggle(m, Combat, "Auras", "killaura", "Kill aura", "Automatically attacks entities around you");
    Toggle(m, Combat, "Auras", "killauralegit", "Kill aura legit", "Slower Killaura that is harder to detect");
    Toggle(m, Combat, "Auras", "multiaura", "Multi aura", "Faster Killaura that attacks multiple entities at once");
    Toggle(m, Combat, "Auras", "clickaura", "Click aura", "Automatically attacks the closest valid entity whenever you click");
    Toggle(m, Combat, "Auras", "tpaura", "TP aura", "Teleports around enemies and hits them");
    Toggle(m, Combat, "Auras", "triggerbot", "Trigger bot", "Automatically attacks the entity you're looking at");
    Toggle(m, Combat, "Auras", "crystalaura", "Crystal aura", "Automatically places (optional) and detonates end crystals to kill entities around you");
    Toggle(m, Combat, "Auras", "anchoraura", "Anchor aura", "Automatically places (optional), charges, and detonates respawn anchors to kill entities around you");
    Toggle(m, Combat, "Aim", "aimassist", "Aim assist", "Helps you aim at nearby entities");
    Toggle(m, Combat, "Aim", "bowaimbot", "Bow aimbot", "Automatically aims your bow or crossbow");
    Toggle(m, Combat, "Damage", "criticals", "Criticals", "Changes all your hits to critical hits");
    Toggle(m, Combat, "Damage", "arrowdmg", "Arrow damage", "Massively increases arrow damage, but also consumes a lot of hunger and reduces accuracy");
    Toggle(m, Combat, "Damage", "macedmg", "Mace damage", "Increases your damage when attacking with a mace");
    Toggle(m, Combat, "Damage", "attributeswap", "Attribute swap", "Swaps main-hand item attributes with the target slot");
    Toggle(m, Combat, "Damage", "autosword", "Auto sword", "Automatically uses the best weapon in your hotbar to attack entities");
    Toggle(m, Combat, "Bots", "fightbot", "Fight bot", "A bot that automatically walks around and kills everything");
    Toggle(m, Combat, "Bots", "protect", "Protect", "A bot that follows the closest entity and protects it from other entities");
    Toggle(m, Combat, "Stay alive", "antiknockback", "Anti knockback", "Prevents you from taking knockback from players and mobs");
    Toggle(m, Combat, "Stay alive", "autoarmor", "Auto armor", "Manages your armor automatically");
    Toggle(m, Combat, "Stay alive", "autototem", "Auto totem", "Automatically moves totems of undying to your off-hand");
    Toggle(m, Combat, "Stay alive", "autopotion", "Auto potion", "Automatically throws splash potions of instant health when your health is low");
    Toggle(m, Combat, "Stay alive", "autosoup", "Auto soup", "Automatically eats soup when your health is low");
    Toggle(m, Combat, "Stay alive", "autorespawn", "Auto respawn", "Automatically respawns you whenever you die");
    Toggle(m, Combat, "Stay alive", "autoleave", "Auto leave", "Automatically leaves the server when your health is low");
}
