# Fathom

Fathom is a mod menu and game loader with a clean, minimal look, in the style of game trainer apps. The Fathom app shows your games with their Steam artwork. Pick a game, start it and press Inject. The cheat pages for a game only appear once you pick that game.

Fathom finds games installed with Steam, Epic Games, the Xbox app, GOG, the EA app, Ubisoft Connect, Battle.net, Amazon Games, the Rockstar Games Launcher and the Meta Horizon app. **Start game** opens a game through the launcher it was installed with.

Game artwork is loaded from your own Steam library cache, or downloaded from Steam when it isn't there. The Fortnite icon on the Maps tab comes from the App Store. It is kept in the `art` folder next to Fathom and is not part of this repository.

## Games

Every game has its own folder in [games](games).

| Game | Status |
|---|---|
| [Subnautica 2](<games/Subnautica 2>), [Subnautica](<games/Subnautica>), [Sons of the Forest](<games/Sons of the Forest>), [Minecraft: Java Edition](<games/Minecraft Java>), [ULTRAKILL](<games/ULTRAKILL>), [Geometry Dash](<games/Geometry Dash>), [Borderlands 3](<games/Borderlands 3>), [Cyberpunk 2077](<games/Cyberpunk 2077>), [Five Nights at Freddy's](<games/Five Nights at Freddys>), [Cookie Clicker](<games/Cookie Clicker>) | Ready |
| [Grand Theft Auto V](<games/Grand Theft Auto V>) | Ready, Story Mode only |
| [Gorilla Tag](<games/Gorilla Tag>) | Ready, VR, online: can get you banned in public lobbies |
| [The Thrill of the Fight](<games/The Thrill of the Fight>) | Ready, VR |
| [Schedule I](<games/Schedule I>) | Ready, alone, as host or as a guest |
| [The Forest](<games/The Forest>) | First test, alone, as host or as a guest. Not tested in the game yet |
| [Minecraft: Bedrock Edition](<games/Minecraft Bedrock>) | Ready, alone and on servers. Servers and Realms: can get you banned |
| [DOOM + DOOM II](<games/DOOM + DOOM II>), [Escape the Backrooms](<games/Escape the Backrooms>), [Side Effects](<games/Side Effects>), [Terraria](<games/Terraria>), [Waterpark Simulator](<games/Waterpark Simulator>), [Blade and Sorcery](<games/Blade and Sorcery>) | Being built: the app lists their modules, none work yet |
| [Borderlands](<games/Borderlands>), [Borderlands 2](<games/Borderlands 2>), [Borderlands 4](<games/Borderlands 4>) | Coming soon |
| [Fallout 4](<games/Fallout 4>), [Fallout: New Vegas](<games/Fallout New Vegas>) | Coming soon |
| [Outlast](<games/Outlast>) | Coming soon |
| [Satisfactory](<games/Satisfactory>) | Coming soon |
| [Subnautica: Below Zero](<games/Subnautica Below Zero>) | Coming soon |
| [The Last of Us Part I](<games/The Last of Us Part I>), [The Last of Us Part II](<games/The Last of Us Part II>) | Coming soon |
| [Dune: Awakening](<games/Dune Awakening>), [Icarus](<games/Icarus>), [Raft](<games/Raft>) | Coming soon |
| [Dying Light](<games/Dying Light>) | Coming soon |
| [Hello Neighbor](<games/Hello Neighbor>), [Poppy Playtime](<games/Poppy Playtime>) | Coming soon |
| [Lethal Company](<games/Lethal Company>), [R.E.P.O.](<games/REPO>) | Coming soon |
| [Stardew Valley](<games/Stardew Valley>) | Coming soon |
| [Hogwarts Legacy](<games/Hogwarts Legacy>), [The Witcher 3: Wild Hunt](<games/The Witcher 3>), [Skyrim Special Edition](<games/Skyrim Special Edition>) | Coming soon |
| [Hollow Knight](<games/Hollow Knight>) | Coming soon |
| [Red Dead Redemption](<games/Red Dead Redemption>), [Red Dead Redemption 2](<games/Red Dead Redemption 2>) | Coming soon |
| [Fallout 3](<games/Fallout 3>), [No Man's Sky](<games/No Mans Sky>) | Coming soon |
| [Green Hell](<games/Green Hell>), [RV There Yet?](<games/RV There Yet>) | Coming soon |
| [Little Nightmares II](<games/Little Nightmares II>) | Coming soon |
| [Titanfall 2](<games/Titanfall 2>) | Coming soon |

The Subnautica 2 menu has survival cheats, no-clip and fly, a free camera, creature and item ESP, an item spawner, a photo map of the seabed with teleport, base tools, and a Legit Run mode that unlocks things the normal way, step by step. In co-op as a guest, ESP, item ESP, the free camera, fog and performance mode work; the rest only works for the host and says so on its row.

The Five Nights at Freddy's menu has unlimited power, add power, doors and lights that stay shut and on, god mode, skip night, a jumpscare player for every animatronic and an animatronic ESP that works with the camera up or down. It works on the current Steam version; after a game update the menu waits for a Fathom update.

The Geometry Dash menu has game speed, noclip, unlimited jumps, hitboxes, complete level, a macro recorder and player, an icon unlocker that only changes what you see, and a troll page with RGB colors. Runs with cheats on never count: they don't save progress or give stars, orbs or diamonds. It works on Geometry Dash 2.2091; on other versions every module waits for a Fathom update.

The Borderlands 3 menu has god mode, unlimited shield and ammo, money, eridium, keys, levels and skill points, gun handling and damage, silent aim, aim assist, enemy and loot ESP, skill cooldowns, speed, fly, noclip and a free camera, a giver for guns and gear, a map with teleport, every planet and DLC map with its areas, bosses, people, chests and collectibles, drop filters, and vehicle cheats. Borderlands 3 has online co-op. The modules work alone, as the host and as a guest wherever the host's game allows it; rows the host's game decides say Only works as host. They never touch other players or anything sent to SHiFT.

The Grand Theft Auto V menu is for Story Mode only. It needs BattlEye turned off (Rockstar Games Launcher, Settings, untick BattlEye) and Script Hook V, which you download yourself from its own site. Fathom finds it in your Downloads folder, checks that it is the official file and asks before it installs it. It has god mode, unlimited health, stamina and money, wanted stars, invisible to police, give money, fly and noclip, an item giver, unlimited ammo, no reload, fire rate, no recoil, no spread, silent aim, a car spawner, vehicle god mode and repair, steal nearest car, a map with teleport, game speed, stop time, a free camera, FOV and a troll page. If BattlEye is on, the menu doesn't start, and if the game goes online, every cheat switches off and the menu unloads.

The Cyberpunk 2077 menu has unlimited health, stamina and RAM, walk speed, jump height, unlimited double jump, stealth, fly and noclip, unlimited ammo and items, no reload, fire rate, damage, one hit kill, no recoil, no spread, silent aim, money, XP, levels, Street Cred, attribute, perk and skill points, unlimited quickhack components, no cyberware limit, game speed, and a sharp map of Night City drawn from the game itself, with places, search and teleport. It is single-player only, and the saves are backed up before anything that changes them. It works on game version 2.5; on other versions the menu waits for a Fathom update.

The Gorilla Tag menu is a small panel on your left hand in VR: press Y on the left controller, or Right Shift while the game window is in front, to open it and press its buttons with your right index finger. End unloads it, and every module can get its own key. The Fathom app on your PC can change everything too while the game runs. It has a panic button, fly, jetpack, fly step sounds, noclip, platforms that can turn sideways, wall climb with climb strength and pull to wall, Ghost Hz for the low Hz climbing feel, tree climb, no slip, long arms, player speed, a legit speed boost, jump power, a Hz changer for the headset, tag aura, reach with a reach ring, flick tag, a tag gun, a teleport tag gun, tag all, a cosmetic giver for cosmetics and held items that only you see, ESP, tracers, skeleton ESP, X-ray vision, player info, gamemode chams that show every gorilla red or green through walls, safe or not with the distance to the nearest tagger, rainbow sky, translucent, disable 3D rendering, a player list with mute and report, a sound board for voice chat, join room by code, auto join into a new public room after you leave, a name changer and leave server. The modules you had on come back on the next time you inject. It works with the Steam and the Meta Horizon app versions. Gorilla Tag is online only, so other players can see what you do and report you, and modules can get your account banned in public lobbies. The menu never touches the game's own cheat checks or other players' accounts.

The Thrill of the Fight menu is a tall board above your left hand in VR: press Y on the left controller to open it, then tap its buttons with your right glove or point at them and pull the right trigger. Presses on the board never count as punches. The Fathom app on your PC can change everything too while the game runs, and the board's Settings tab or the app's Unload button takes the menu out. It has instant knockout, a knock out button, a damage multiplier, always hit weak points, hit aura with its range, arm extender, block every hit, freeze opponent, hit spam with its damage, speed, head or body aim and blocking, game speed, height and mute crowd. It is made for the Meta Horizon app version. The Steam version should work too, but it has not been tried yet. The game is single player, and the menu keeps the game's fight result uploads off while it is loaded.

The Schedule I menu has god mode, unlimited health and stamina, invisibility, drug effects, sure pickpocketing, speed, jump, fly and noclip, infinite ammo, no recoil and silent aim, cash and everything for free, instant growing and cooking, 24/7 workers, instant base setup with workers and supplies, a build editor with a free camera and saved builds, teleport to customer from a list with their faces, always satisfy customers, add XP, casino cheats (always win blackjack and Ride the Bus, always hit the slot jackpot), clear wanted level, game speed and freeze time, car speed, car fly and teleport with your car, a full map with teleport, every item with pictures, also packaged products in every quality, clear inventory, spawn police and Benzies, and ESP. In online co-op it works alone, as host and as a guest; the few modules the host's game decides say Only works as host on their row. It works on Schedule I 0.4.7; after a game update the menu may need a Fathom update.

The Forest menu has godmode, unlimited health, stamina and energy, no hunger and thirst, fly, no-clip and speed, unlimited ammo, weapon damage, one hit kills, free building and crafting, fill blueprints, cutting and regrowing trees, gardens, time, weather, light and fog, sleep anywhere, animals and enemies, clothing, teleport to player, a map with teleport, and adding, spawning and removing items with pictures. It works alone, as host and as a guest; what only the host can decide says so on its row. Start the normal 64-bit game, not the 32-bit or VR one. Some dedicated servers have VAC turned on: don't use the menu there, it can get you banned.

The Cookie Clicker menu has add cookies, unlimited cookies, auto click up to 100 clicks per second, click power, golden cookies all the time, spawn a golden cookie, free shopping, add any building for free and game speed up to 10x. Press Right Shift in the game to open it. Everything switches off cleanly, and your save and its Steam Cloud copy are backed up every time the menu starts. Adding cookies earns the game's own "Cheated cookies taste awful" achievement, and cheats can unlock Steam achievements. It works on the Steam version of Cookie Clicker 2.053; after a game update the menu may need a Fathom update.

The Minecraft: Bedrock Edition menu has Fullbright, Zoom, NoHurtCam, ChunkBorders, ESP with a mob picker and health bars, Tracers, Nametags that show what each player holds, AutoSprint, XRay with an ore picker and see-through blocks, StorageESP, Fly, Glide, Speed, Walk and Sprint speed, AirJump, HighJump, Step, Jesus, InventoryMove, NoClip, Phase, Game speed, NoFall, Freecam, NoFog, NoParticles with a particle picker, Performance mode, Killaura, TriggerBot, AimAssist, AutoClicker, Criticals, Reach, Hitbox, Velocity, Scaffold, FastPlace, AutoTool, FastBreak, InstaBreak, Nuker, AirPlace, InfiniteReach, Brush with shapes and modes, WorldEdit, Gamemode, Add items and Spawn items with a picture for every item, ItemDuper, Spawn mobs with a face for every mob, Schematics with 48 builds and your own .mcstructure files that you can build in Survival and on servers with your own blocks (Easy place, Auto build, a list of missing blocks, mistakes in colour, layer by layer, save your own build), ChestStealer, AutoArmor, Chat spammer, Blink, Go to with Go back and Teleport click. While the menu is open it draws its own mouse pointer and the camera stays still. Start Minecraft from the Xbox app, press **Inject** on its page in Fathom, then press Right Shift in the game. It works in your own worlds, in friends' worlds, on Realms and on servers, and shows a warning on servers and Realms, because their own anti-cheat can ban you. Modules that only work in your own world say so on their row. More modules come in the next updates. It works on Minecraft for Windows 1.26.70; after a game update the menu may need a Fathom update.

Minecraft: Java Edition needs Fabric. Press **Start game** on its page and Fathom makes a **Fathom** install in the Minecraft Launcher, with the newest Fabric API and the Fathom mod, `fathom_mc.jar`, which has all the cheats and Baritone inside. In the game, **Right Shift** opens the Fathom menu while you play. The menu needs OpenGL, so leave Graphics API on Default or Prefer OpenGL. Every module in it is Fathom's own code, in the Combat, Movement, Render, Blocks, Items and Other tabs, and each one has its own settings page. Among them are NoClip with a speed slider, Search, Cave finder and Portal ESP that see through walls without slowing the game down, Add items and Spawn items with a picture for every item, WorldEdit with a brush, and Schematics for your own .litematic, .schem, .schematic, .nbt, .mcstructure and Axiom .bp files from the schematics folder in .minecraft, with a ghost to build after, Easy place, Auto build and Paste instantly. They need Minecraft 26.1 or newer. It works in your own worlds, in LAN worlds and on servers, and shows a warning on servers, because their own anti-cheat can ban you. Modules that only work in your own world say so on their row.

The **Maps** tab in Fathom has the maps of Subnautica, Subnautica 2 and Sons of the Forest. Pick a game to open its map, then filter and search the places on it: lifepods, wrecks, Degasi bases and alien sites in Subnautica, signals, black boxes, supply crates and quartz chips in Subnautica 2, and caves, bunkers and villages in Sons of the Forest. Scroll to zoom, drag to move and click a place to see where it is. All three maps come with Fathom, so they show even before you play. The Subnautica and Sons of the Forest maps are drawn from the games' own world data. The Subnautica 2 map shows every area with its name, from the Shallows to the Tar Delta and the Collection Zone, and stays sharp when you zoom in. The Forest map marks every cave and the Sinkhole. The Fortnite map shows the island with its 14 named places and is only a picture to look at: Fathom has no mods for Fortnite and never touches the game. For that map: portions of the materials used are trademarks and/or copyrighted works of Epic Games, Inc. All rights reserved by Epic. This material is not official and is not endorsed by Epic. The search bar on top finds a map by its game or by a place on it. Schedule I's places show after you start the game with Fathom once. The Schedule I map is the game's own phone map, with your properties, properties for sale and buildings on it, and shows up after the Fathom menu has run in the game once.

## Showcase

### The in-game menu

![Subnautica 2 menu](<games/Subnautica 2/shots/1-survival.png>)

| Subnautica | Sons of the Forest |
|---|---|
| ![Subnautica menu](shots/menu-subnautica.png) | ![Sons of the Forest menu](shots/menu-sons-of-the-forest.png) |
| **ULTRAKILL** | **Geometry Dash** |
| ![ULTRAKILL menu](shots/menu-ultrakill.png) | ![Geometry Dash menu](shots/menu-geometry-dash.png) |
| **Minecraft: Java Edition** | **Borderlands 3** |
| ![Minecraft menu](shots/menu-minecraft.png) | ![Borderlands 3 menu](shots/menu-borderlands-3.png) |

### The Fathom app

| Maps | A map |
|---|---|
| ![Maps tab](shots/app-maps.png) | ![Subnautica map](shots/app-map.png) |
| **Help** | **Settings** |
| ![Help tab](shots/app-help.png) | ![Settings](shots/app-settings.png) |

## Install

1. Download `FathomSetup.exe` from the [latest release](https://github.com/Sniko94pig/Fathom/releases/latest).
2. Run it and press **Install**. Fathom goes into `C:\Users\<you>\Fathom` and you get a **Fathom** shortcut on your desktop.
3. Open Fathom from the shortcut, pick your game, start it and press **Inject**. Fathom downloads the menu of a game the first time you open that game, so you only have the menus you use.
4. Turn cheats on in the game's pages in Fathom, like in a trainer app, or press **Right Shift** in the game to open the menu there. The item giver, spawners, loadout, the map with teleport and Subnautica 2's Base Hub and Legit Run work from Fathom too. Every teleport from a map asks "Are you sure?" first. **End** unloads it.

Windows may say the installer is from an unknown publisher, because it isn't signed. Click **More info**, then **Run anyway**.

To update, press **Update** when Fathom says a new version is out, or go to **Settings > Updates**. Fathom closes, updates and opens again by itself. It only downloads what changed in the files you have. The files an update replaced are kept in `old-builds` for the last 2 updates. You can also run the installer again, and a copy of `FathomSetup.exe` stays in the Fathom folder.

Fathom's own Settings page can start Fathom with Windows, inject the menu automatically, turn the menu in the game off so cheats are only used from Fathom, change the app size and accent color, and filter the games library. The in-game keys are set inside the game menu. **Unselect all** at the top of a game's Settings is a switch: on turns every module of that game off and remembers what was on, off turns those modules back on. **Unselect all completely** below it has an **Apply** button that turns every module off and forgets what was on, so nothing comes back. Both are in Fathom, in the game and on the VR menus.

## Uninstall

Open **Windows Settings > Apps**, find **Fathom** and choose **Uninstall**, or run **Uninstall Fathom** in the Fathom folder. Your save backups stay in the Fathom folder.

## Good to know

- Cheats only work in single player or when you are the host.
- Before anything permanent, like unlocking everything, the menu backs up your saves to `C:\Users\<you>\Fathom\save-backups`.
- Turn the unlock-all switches off before you save if you want to keep your normal progress.
- This is a fan project. It is not made or supported by Unknown Worlds or Krafton.

## Build from source

Needs Visual Studio 2022 with C++ and CMake 3.24 or newer. The libraries are downloaded during the first build.

```
cmake -S . -B build
cmake --build build --config Release --target fathom fathom_launcher fathom_setup
```

This builds `fathom.dll` (the menu), `Fathom.exe` (the launcher) and `FathomSetup.exe` (the installer).

## Thanks

[Dear ImGui](https://github.com/ocornut/imgui), [MinHook](https://github.com/TsudaKageyu/minhook), [kiero](https://github.com/Rebzzel/kiero), [nlohmann/json](https://github.com/nlohmann/json), [stb](https://github.com/nothings/stb), the [Inter](https://rsms.me/inter/) font and [Lucide](https://lucide.dev) icons.
