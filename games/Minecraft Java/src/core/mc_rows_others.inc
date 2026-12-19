void OtherRows(Model& m) {
    Toggle(m, Items, "Inventory", "autodrop", "Auto drop", "Drops the items you list in Inventory settings whenever they land in your inventory");
    Toggle(m, Items, "Inventory", "autoeat", "Auto eat",
           "Eats the best food in your hotbar when you get hungry. Skips food that makes you sick, chorus fruit and golden apples");
    Toggle(m, Items, "Inventory", "autosteal", "Auto steal",
           "When you open a chest, barrel or shulker box, moves everything in it into your inventory. Server menus like shops are left "
           "alone");
    Toggle(m, Items, "Inventory", "autoswitch", "Auto switch", "Keeps switching to the next hotbar slot");
    Toggle(m, Items, "Inventory", "restock", "Restock", "Refills the stack in your hand from your inventory when it runs low or runs out");
    ModPage(m, Items, "Inventory", "m_inventory", "Inventory settings", "What Auto drop drops, when you eat and how fast the helpers work");
    Toggle(m, Items, "Creative mode", "itemgenerator", "Item generator",
           "Drops random items on the ground around you. Stops when more than 200 items lie around. Only in your own world");
    Toggle(m, Items, "Creative mode", "killpotion", "Kill potion",
           "Gives you a splash potion of harming so strong it kills almost anything it hits. Undead mobs like zombies are healed instead. Needs "
           "Creative or your own world");
    Toggle(m, Items, "Creative mode", "trollpotion", "Troll potion",
           "Gives you a splash potion with many annoying effects like blindness, nausea and slowness. Needs Creative or your own world");
    Toggle(m, Items, "Creative mode", "opitems", "OP items",
           "Gives you a tool, weapon or armor piece with every enchantment that fits it, at the level you pick. Needs Creative or your own "
           "world");
    ModPage(m, Items, "Creative mode", "m_creative", "Creative mode settings", "How fast items appear and which OP item you get");

    Toggle(m, Other, "Chat", "antispam", "Anti spam", "Shows a repeated chat message only once and adds a counter like [x3]");
    Toggle(m, Other, "Chat", "fancychat", "Fancy chat",
           "Writes the letters and numbers of your chat messages in a wide fancy font. Commands stay normal");
    Toggle(m, Other, "Chat", "infinichat", "Infinite chat",
           "Lets you type up to 1024 characters. Long messages are sent in parts of 256, one part every 2 seconds");
    Toggle(m, Other, "Chat", "masstpa", "Mass TPA",
           "Sends a teleport request to every other player online, one every 3 seconds, then turns itself off. Needs a server with /tpa");
    ModPage(m, Other, "Chat", "m_chat", "Chat settings", "The command Mass TPA sends");
    Toggle(m, Other, "Fun", "derp", "Derp",
           "Other players see your head spin around at random. Your own view stays the same. Blocks you place may face odd ways");
    Toggle(m, Other, "Fun", "headroll", "Head roll",
           "Other players see you nod all the time. Your own view stays the same. Blocks you place may face odd ways");
    Toggle(m, Other, "Fun", "lsd", "LSD", "Makes your screen wobble and your view slowly zoom in and out. Only you see it");
    Toggle(m, Other, "Fun", "mileycyrus", "Twerk", "Makes you sneak on and off very quickly");
    Toggle(m, Other, "Fun", "rainbowui", "Rainbow colors", "Makes the colors Fathom draws in the game cycle through the rainbow");
    Toggle(m, Other, "Fun", "skinderp", "Skin derp", "Turns the parts of your skin like hat, jacket and sleeves on and off at random");
    Toggle(m, Other, "Fun", "tired", "Tired",
           "Other players see your head hang down and slowly nod, as if you are falling asleep. Blocks you place may face odd ways");
    ModPage(m, Other, "Fun", "m_fun", "Fun settings", "How fast Twerk and Skin derp change");
    Toggle(m, Other, "Helpers", "autofish", "Auto fish",
           "Casts your best fishing rod from the hotbar, reels in when a fish bites and casts again");
    Toggle(m, Other, "Helpers", "autolibrarian", "Auto librarian",
           "Stand next to a villager and its lectern. Breaks and places the lectern until the villager sells the book you pick, then "
           "stops with the trades open. Only works on villagers that never traded");
    Toggle(m, Other, "Helpers", "feedaura", "Feed aura",
           "Feeds grown animals around you with the food in your hand, one every few ticks. Each animal is fed once every 30 seconds");
    Toggle(m, Other, "Helpers", "antiafk", "Anti AFK", "Moves a little now and then so you are not kicked for being away");
    Toggle(m, Other, "Helpers", "potionsaver", "Potion saver", "Freezes all potion effects while you are standing still");
    ModPage(m, Other, "Helpers", "m_helpers", "Helper settings", "The book Auto librarian looks for and how often Anti AFK moves");
    Toggle(m, Other, "Server", "autoreconnect", "Auto reconnect",
           "When a server disconnects you, joins it again after a short wait. Gives up after 5 tries in a row");
    Toggle(m, Other, "Server", "portalgui", "Portal GUI", "Keeps menus like your inventory or chests open while you stand in a nether portal");
    Toggle(m, Other, "Server", "reach", "Reach", "Lets you reach blocks and creatures from further away. Servers may limit how far it works");
    Toggle(m, Other, "Server", "throw", "Throw",
           "Each click with snowballs, eggs, splash potions and similar items throws several at once. Pick how many in Server settings");
    Toggle(m, Other, "Server", "timer", "Timer", "Makes your game run faster or slower. Servers may pull you back if you move too fast");
    ModPage(m, Other, "Server", "m_server", "Server settings", "Reconnect wait, reach, throws per click and game speed");
    Toggle(m, Other, "Safety", "panic", "Panic", "Turns every module off at once");

    ModInput(m, "set_m_inventory|Auto drop", "m_autodrop_items", "Items to drop",
             "Item names with spaces between, like rotten_flesh poisonous_potato", {"rotten_flesh poisonous_potato"}, "Set");
    ModSlider(m, "set_m_inventory|Auto eat", "m_autoeat_hunger", "Eat at", "Starts eating when your hunger bar drops to this many points. Full is 20",
              1.0f, 19.0f, 16.0f, 1.0f, "%.0f points");
    ModSlider(m, "set_m_inventory|Auto steal", "m_autosteal_delay", "Wait between stacks", "Ticks between each stack you take. 20 ticks are 1 second",
              1.0f, 10.0f, 2.0f, 1.0f, "%.0f ticks");
    ModSlider(m, "set_m_inventory|Auto switch", "m_autoswitch_delay", "Wait between switches", "Ticks between each switch. 20 ticks are 1 second",
              1.0f, 20.0f, 5.0f, 1.0f, "%.0f ticks");
    ModSlider(m, "set_m_inventory|Restock", "m_restock_at", "Refill at", "Refills your hand when the stack has this many items or fewer", 1.0f,
              32.0f, 8.0f, 1.0f, "%.0f items");

    ModSlider(m, "set_m_creative|Item generator", "m_itemgen_rate", "Items per second", "How many random items appear each second", 1.0f, 10.0f,
              4.0f, 1.0f, "%.0f");
    ModSlider(m, "set_m_creative|OP items", "m_opitems_kind", "Item",
              "1 sword, 2 axe, 3 pickaxe, 4 shovel, 5 hoe, 6 spear, 7 mace, 8 trident, 9 bow, 10 crossbow, 11 fishing rod, 12 shears, 13 "
              "shield, 14 elytra, 15 helmet, 16 chestplate, 17 leggings, 18 boots",
              1.0f, 18.0f, 1.0f, 1.0f, "%.0f");
    ModSlider(m, "set_m_creative|OP items", "m_opitems_level", "Enchantment level", "The level of every enchantment on the item", 1.0f, 255.0f,
              10.0f, 1.0f, "%.0f");

    ModInput(m, "set_m_chat|Mass TPA", "m_masstpa_command", "Command", "The command sent with each player name. Leave it empty for tpa",
             {"tpa"}, "Set");

    ModSlider(m, "set_m_fun|Twerk", "m_twerk_speed", "Speed", "How many times a second you go down and up", 1.0f, 10.0f, 5.0f, 1.0f, "%.0f");
    ModSlider(m, "set_m_fun|Skin derp", "m_skinderp_delay", "Wait between changes", "Ticks between each change. 20 ticks are 1 second", 10.0f,
              40.0f, 10.0f, 1.0f, "%.0f ticks");

    ModInput(m, "set_m_helpers|Auto librarian", "m_autolibrarian_book", "Book to find",
             "An enchantment name, with a level if you want, like mending or sharpness 5. Leave it empty for mending", {"mending"}, "Set");
    ModSlider(m, "set_m_helpers|Anti AFK", "m_antiafk_delay", "Move after", "Seconds of standing still before you move a little", 5.0f, 120.0f,
              30.0f, 5.0f, "%.0f s");

    ModSlider(m, "set_m_server|Auto reconnect", "m_autoreconnect_delay", "Wait", "Seconds to wait before joining again", 5.0f, 60.0f, 10.0f, 1.0f,
              "%.0f s");
    ModSlider(m, "set_m_server|Reach", "m_reach_extra", "Extra reach", "How much further you reach than normal", 0.5f, 3.0f, 1.0f, 0.1f,
              "%.1f blocks");
    ModSlider(m, "set_m_server|Throw", "m_throw_count", "Throws per click", "How many items each click throws", 2.0f, 8.0f, 3.0f, 1.0f, "%.0f");
    ModSlider(m, "set_m_server|Timer", "m_timer_speed", "Game speed", "1 is normal speed. Higher is faster", 0.5f, 3.0f, 1.2f, 0.1f, "%.1fx");
}
