void MoveRows(Model& m) {
    OwnToggle(m, Movement, "Flying", "noclip_fly", "NoClip",
              "Fly through walls and the ground in any direction. Space goes up, Shift goes down. You land safely when you turn it off");
    OwnSlider(m, Movement, "Flying", "noclip_speed", "NoClip speed", "How fast you fly. Sprinting doubles it", 0.5f, 10.0f, 1.0f, 0.5f, "%.1fx");
    Toggle(m, Movement, "Flying", "flight", "Flight",
           "Fly freely. Space goes up, Shift goes down and sprinting doubles your speed. Turn on No fall too so landing does not hurt. Some "
           "servers kick players who fly");
    Toggle(m, Movement, "Flying", "creativeflight", "Creative flight",
           "Fly like in Creative. Double tap Space to start or stop flying. Turn on No fall too so landing does not hurt. Some servers kick "
           "players who fly");
    Toggle(m, Movement, "Flying", "jetpack", "Jetpack", "Hold Space to fly up like with a jetpack. Some servers kick players who fly");
    Toggle(m, Movement, "Flying", "glide", "Glide", "You sink slowly instead of falling fast");
    Toggle(m, Movement, "Flying", "boatfly", "Boat fly",
           "Fly with a boat, horse or any ride you steer. W flies where you look, Space goes up and the sprint key goes down. Some servers "
           "kick players who fly");
    Toggle(m, Movement, "Flying", "extraelytra", "Extra elytra",
           "Your Elytra opens by itself when you fall. Hold W to fly where you look at a steady speed, Space to climb, Shift to go down and S "
           "to slow down");
    Toggle(m, Movement, "Flying", "nolevitation", "No levitation", "Shulker hits and other levitation no longer lift you up");
    ModPage(m, Movement, "Flying", "m_flying", "Flying settings", "Speeds for Flight, Creative flight, Jetpack, Glide, Boat fly and Extra elytra");
    Toggle(m, Movement, "Speed", "speedhack", "Speed", "Walk and run faster on the ground. Pick how much faster in the settings");
    Toggle(m, Movement, "Speed", "autosprint", "Auto sprint", "Sprints for you whenever you walk forward");
    Toggle(m, Movement, "Speed", "bunnyhop", "Bunny hop", "Jumps for you whenever you move on the ground");
    Toggle(m, Movement, "Speed", "highjump", "High jump", "Jump higher. Big jumps can hurt when you land unless No fall is on");
    Toggle(m, Movement, "Speed", "step", "Step", "Walk straight up full blocks without jumping");
    Toggle(m, Movement, "Speed", "spider", "Spider", "Climb up walls by walking into them. Hold Shift to stop climbing");
    Toggle(m, Movement, "Speed", "fastladder", "Fast ladder", "Climb up ladders, vines and scaffolding faster");
    Toggle(m, Movement, "Speed", "parkour", "Parkour", "Jumps for you when you walk off the edge of a block");
    Toggle(m, Movement, "Speed", "blink", "Blink",
           "Holds back your movement while it is on and sends it all when you turn it off. Turns off by itself after 10 seconds");
    ModPage(m, Movement, "Speed", "m_speed", "Speed settings", "How much faster Speed is, how high you jump and step, and climbing speeds");
    Toggle(m, Movement, "Water", "jesus", "Walk on water", "Walk on top of water. Hold Shift to go into the water");
    Toggle(m, Movement, "Water", "dolphin", "Dolphin", "Pushes you up while you are in water, so you float to the top");
    Toggle(m, Movement, "Water", "fish", "Swim like a fish", "You no longer sink under water, so you stay at the same depth");
    Toggle(m, Movement, "Water", "autoswim", "Auto swim", "Swims fast for you when you move forward under water");
    Toggle(m, Movement, "Water", "antiwaterpush", "Anti water push", "Flowing water no longer pushes you around");
    Toggle(m, Movement, "Protection", "nofall", "No fall", "You take no fall damage");
    Toggle(m, Movement, "Protection", "noslowdown", "No slowdown",
           "Keep your full speed while you eat, drink, block or draw a bow, and on soul sand and honey");
    Toggle(m, Movement, "Protection", "noweb", "No web", "Cobwebs no longer slow you down");
    Toggle(m, Movement, "Protection", "snowshoe", "Snow shoe", "Walk on top of powder snow without sinking in or freezing. Hold Shift to go in");
    Toggle(m, Movement, "Protection", "safewalk", "Safe walk", "Stops you at the edge of a block so you don't fall off, without sneaking");
    Toggle(m, Movement, "Protection", "antientitypush", "Anti entity push", "Players and mobs can no longer push you");
    Toggle(m, Movement, "Protection", "antihunger", "Anti hunger", "You get hungry slower while you walk and sprint");
    ModPage(m, Movement, "Protection", "m_protection", "Protection settings", "What No slowdown works on");
    Toggle(m, Movement, "Auto", "autowalk", "Auto walk", "Walks forward for you. Hold S to walk back for a moment");
    Toggle(m, Movement, "Auto", "sneak", "Sneak", "Keeps you sneaking");
    Toggle(m, Movement, "Auto", "invwalk", "Inventory walk",
           "Walk, jump and sprint while your inventory or a chest is open. Not while you type in a search or name box");
    Toggle(m, Movement, "Auto", "follow", "Follow", "Walks after the closest player, or the one you name in the settings");
    ModPage(m, Movement, "Auto", "m_auto", "Auto settings", "Who Follow walks after and how close it stays");

    const char* flight = "set_m_flying|Flight";
    ModSlider(m, flight, "m_flight_speed", "Speed", "How fast you fly. Sprinting doubles it", 0.5f, 5.0f, 1.0f, 0.5f, "%.1fx");
    ModSlider(m, "set_m_flying|Creative flight", "m_creativeflight_speed", "Speed", "How much faster than normal Creative flying", 1.0f, 5.0f, 1.0f,
              0.5f, "%.1fx");
    ModSlider(m, "set_m_flying|Jetpack", "m_jetpack_speed", "Lift speed", "How fast you rise while you hold Space", 2.0f, 20.0f, 8.0f, 1.0f,
              "%.0f blocks/s");
    ModSlider(m, "set_m_flying|Glide", "m_glide_speed", "Sink speed", "How fast you sink while gliding", 1.0f, 10.0f, 2.0f, 0.5f, "%.1f blocks/s");
    const char* boat = "set_m_flying|Boat fly";
    ModSlider(m, boat, "m_boatfly_speed", "Speed", "How fast your ride flies forward", 4.0f, 60.0f, 10.0f, 1.0f, "%.0f blocks/s");
    ModSlider(m, boat, "m_boatfly_climb", "Climb speed", "How fast your ride goes up and down", 1.0f, 20.0f, 6.0f, 1.0f, "%.0f blocks/s");
    const char* elytra = "set_m_flying|Extra elytra";
    ModSlider(m, elytra, "m_extraelytra_speed", "Speed", "How fast you fly while you hold W", 10.0f, 60.0f, 30.0f, 1.0f, "%.0f blocks/s");
    ModOption(m, elytra, "m_extraelytra_open", "Open by itself", "Opens your Elytra when you start falling", true);

    ModSlider(m, "set_m_speed|Speed", "m_speed_amount", "How much faster", "Compared to your normal speed", 1.1f, 3.0f, 1.5f, 0.1f, "%.1fx");
    ModSlider(m, "set_m_speed|High jump", "m_highjump_height", "Jump height", "How high each jump goes", 1.5f, 8.0f, 3.0f, 0.5f, "%.1f blocks");
    ModSlider(m, "set_m_speed|Step", "m_step_height", "Step height", "The highest step you walk up", 1.0f, 2.5f, 1.0f, 0.5f, "%.1f blocks");
    ModSlider(m, "set_m_speed|Spider", "m_spider_speed", "Climb speed", "How fast you climb walls", 1.0f, 12.0f, 4.0f, 1.0f, "%.0f blocks/s");
    ModSlider(m, "set_m_speed|Fast ladder", "m_fastladder_speed", "Climb speed", "How fast you climb ladders", 3.0f, 14.0f, 7.0f, 1.0f,
              "%.0f blocks/s");

    const char* slow = "set_m_protection|No slowdown";
    ModOption(m, slow, "m_noslowdown_items", "Items", "Keep your speed while you eat, drink, block or draw a bow", true);
    ModOption(m, slow, "m_noslowdown_blocks", "Blocks", "Keep your speed on soul sand and honey", true);

    const char* follow = "set_m_auto|Follow";
    ModInput(m, follow, "m_follow_name", "Who to follow", "A player name. Leave it empty to follow the closest player", {"Player name"}, "Set");
    ModSlider(m, follow, "m_follow_distance", "Distance", "How close it stays to the player", 1.0f, 10.0f, 3.0f, 1.0f, "%.0f blocks");
}
