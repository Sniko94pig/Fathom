void OtherRows(Model& m) {
    Toggle(m, Items, "Inventory", "autodrop", "Auto drop", "Automatically drops unwanted items");
    Toggle(m, Items, "Inventory", "autoeat", "Auto eat", "Automatically eats food when necessary");
    Toggle(m, Items, "Inventory", "autosteal", "Auto steal", "Automatically steals everything from all chests and shulker boxes that you open");
    Toggle(m, Items, "Inventory", "autoswitch", "Auto switch", "Switches the item in your hand all the time");
    Toggle(m, Items, "Inventory", "restock", "Restock", "Automatically restocks your hand with the selected items from your inventory");
    Toggle(m, Items, "Creative mode", "itemgenerator", "Item generator", "Generates random items and drops them on the ground");
    Toggle(m, Items, "Creative mode", "killpotion", "Kill potion", "Generates a potion that can kill almost anything, including players in Creative mode");
    Toggle(m, Items, "Creative mode", "trollpotion", "Troll potion", "Generates a potion with many annoying effects on it");
    Toggle(m, Items, "Creative mode", "opitems", "OP items", "Make OP tools, weapons and armor with any enchantment level");

    Toggle(m, Other, "Chat", "antispam", "Anti spam", "Blocks chat spam by adding a counter to repeated messages");
    Toggle(m, Other, "Chat", "autocomplete", "Chat auto-complete", "Auto-completes your chat messages using large language models");
    Toggle(m, Other, "Chat", "chattranslator", "Chat translator", "Translates chat messages using Google Translate");
    Toggle(m, Other, "Chat", "fancychat", "Fancy chat", "Replaces ASCII characters in sent chat messages with fancier unicode characters");
    Toggle(m, Other, "Chat", "infinichat", "Infinite chat", "Removes the 256 character limit from the chat");
    Toggle(m, Other, "Chat", "masstpa", "Mass TPA", "Sends a TPA request to all players");
    Toggle(m, Other, "Fun", "derp", "Derp", "Randomly moves your head around");
    Toggle(m, Other, "Fun", "headroll", "Head roll", "Makes you nod all the time");
    Toggle(m, Other, "Fun", "lsd", "LSD", "Causes hallucinations");
    Toggle(m, Other, "Fun", "mileycyrus", "Twerk", "Makes you twerk");
    Toggle(m, Other, "Fun", "rainbowui", "Rainbow UI", "Makes everything colorful");
    Toggle(m, Other, "Fun", "skinderp", "Skin derp", "Randomly toggles parts of your skin");
    Toggle(m, Other, "Fun", "tired", "Tired", "Makes you look tired to other players");
    Toggle(m, Other, "Helpers", "autofish", "Auto fish", "Automatically catches fish using your best fishing rod");
    Toggle(m, Other, "Helpers", "autolibrarian", "Auto librarian", "Automatically trains a villager to become a librarian that sells a specific enchanted book");
    Toggle(m, Other, "Helpers", "feedaura", "Feed aura", "Automatically feeds animals around you");
    Toggle(m, Other, "Helpers", "antiafk", "Anti AFK", "Walks around randomly to hide you from AFK detectors");
    Toggle(m, Other, "Helpers", "potionsaver", "Potion saver", "Freezes all potion effects while you are standing still");
    Toggle(m, Other, "Server", "autoreconnect", "Auto reconnect", "Automatically reconnects when you get kicked from the server");
    Toggle(m, Other, "Server", "portalgui", "Portal GUI", "Open GUIs in portals");
    Toggle(m, Other, "Server", "reach", "Reach", "Reach further");
    Toggle(m, Other, "Server", "throw", "Throw", "Uses an item multiple times");
    Toggle(m, Other, "Server", "timer", "Timer", "Changes the speed of almost everything");
    Toggle(m, Other, "Safety", "panic", "Panic", "Instantly turns off all enabled hacks");
}
