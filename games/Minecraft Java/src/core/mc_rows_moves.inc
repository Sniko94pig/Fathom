void MoveRows(Model& m) {
    OwnToggle(m, Movement, "Flying", "noclip_fly", "NoClip",
              "Fly through walls and the ground in any direction. Space goes up, Shift goes down. You land safely when you turn it off");
    OwnSlider(m, Movement, "Flying", "noclip_speed", "NoClip speed", "How fast you fly. Sprinting doubles it", 0.5f, 10.0f, 1.0f, 0.5f, "%.1fx");
    Toggle(m, Movement, "Flying", "flight", "Flight", "Fly freely, turn on No fall to avoid fall damage");
    Toggle(m, Movement, "Flying", "creativeflight", "Creative flight", "Fly like in Creative Mode");
    Toggle(m, Movement, "Flying", "jetpack", "Jetpack", "Fly as if you had a jetpack");
    Toggle(m, Movement, "Flying", "glide", "Glide", "Makes you glide down slowly when falling");
    Toggle(m, Movement, "Flying", "boatfly", "Boat fly", "Fly with boats and other vehicles");
    Toggle(m, Movement, "Flying", "extraelytra", "Extra elytra", "Makes the Elytra easier to use");
    Toggle(m, Movement, "Flying", "nolevitation", "No levitation", "Disables the levitation effect when you get hit by a Shulker");
    Toggle(m, Movement, "Speed", "speedhack", "Speed", "Run ~2.5x faster than you would by sprinting and jumping");
    Toggle(m, Movement, "Speed", "autosprint", "Auto sprint", "Makes you sprint automatically");
    Toggle(m, Movement, "Speed", "bunnyhop", "Bunny hop", "Makes you jump automatically");
    Toggle(m, Movement, "Speed", "highjump", "High jump", "Jump higher");
    Toggle(m, Movement, "Speed", "step", "Step", "Step up full blocks");
    Toggle(m, Movement, "Speed", "spider", "Spider", "Climb up walls like a spider");
    Toggle(m, Movement, "Speed", "fastladder", "Fast ladder", "Climb up ladders faster");
    Toggle(m, Movement, "Speed", "parkour", "Parkour", "Makes you jump automatically when reaching the edge of a block");
    Toggle(m, Movement, "Speed", "blink", "Blink", "Suspends all motion updates while enabled");
    Toggle(m, Movement, "Water", "jesus", "Walk on water", "Walk on top of water like it is solid");
    Toggle(m, Movement, "Water", "dolphin", "Dolphin", "Makes you bob up in water automatically");
    Toggle(m, Movement, "Water", "fish", "Swim like a fish", "Disables underwater gravity so you can swim like a fish");
    Toggle(m, Movement, "Water", "autoswim", "Auto swim", "Triggers the swimming animation automatically");
    Toggle(m, Movement, "Water", "antiwaterpush", "Anti water push", "Prevents you from getting pushed by water");
    Toggle(m, Movement, "Protection", "nofall", "No fall", "Protects you from fall damage");
    Toggle(m, Movement, "Protection", "noslowdown", "No slowdown", "Cancels slowness effects caused by honey, soul sand and using items");
    Toggle(m, Movement, "Protection", "noweb", "No web", "Prevents you from getting slowed down by cobwebs");
    Toggle(m, Movement, "Protection", "snowshoe", "Snow shoe", "Walk on powder snow without freezing");
    Toggle(m, Movement, "Protection", "safewalk", "Safe walk", "Prevents you from falling off edges");
    Toggle(m, Movement, "Protection", "antientitypush", "Anti entity push", "Prevents you from getting pushed by players and mobs");
    Toggle(m, Movement, "Protection", "antihunger", "Anti hunger", "Slows down your hunger when you are walking");
    Toggle(m, Movement, "Auto", "autowalk", "Auto walk", "Makes you walk automatically");
    Toggle(m, Movement, "Auto", "sneak", "Sneak", "Makes you sneak automatically");
    Toggle(m, Movement, "Auto", "invwalk", "Inventory walk", "Move around while the inventory is open");
    Toggle(m, Movement, "Auto", "follow", "Follow", "A bot that follows the closest entity");
}
