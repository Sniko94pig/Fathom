package fathom.mc;

import java.nio.file.Path;
import java.util.ArrayDeque;
import java.util.Deque;
import java.util.List;
import java.util.Map;

final class Tools {
    static final int NONE = 0, OWN = 1, LAN = 2, SERVER = 3, REALM = 4;

    static volatile Object mc;
    static volatile Path dir;
    static volatile int where;
    private static int lastWhere;
    static volatile String why = "Start a world first";
    static volatile boolean ready;
    static volatile String gameMode = "";
    static volatile String version = "";
    private static Link link;
    private static Object lastServer;
    private static boolean[] held;
    private static final Deque<String> NOTES = new ArrayDeque<>();
    private static long noteSeq;
    private static boolean started;

    private Tools() {
    }

    static void start(Link l, Object minecraft, Path folder, String game) {
        if (started) return;
        started = true;
        link = l;
        mc = minecraft;
        dir = folder;
        version = game == null ? "" : game;
        if (!newEnough(version)) {
            why = "Needs Minecraft 26.1 or newer";
            return;
        }
        String ticks = "net.fabricmc.fabric.api.client.event.lifecycle.v1.ClientTickEvents";
        String server = "net.fabricmc.fabric.api.event.lifecycle.v1.ServerTickEvents";
        boolean ok = Hooks.listen(ticks, "START_CLIENT_TICK", null, a -> {
            startTick();
            return null;
        });
        ok &= Hooks.listen(ticks, "END_CLIENT_TICK", null, a -> {
            endTick();
            return null;
        });
        ok &= Hooks.listen(server, "END_SERVER_TICK", null, a -> {
            serverTick(a[0]);
            return null;
        });
        ok &= Hooks.listen("net.fabricmc.fabric.api.entity.event.v1.ServerLivingEntityEvents", "ALLOW_DAMAGE", Boolean.TRUE,
                a -> NoClip.allowDamage(a[0], a[1]));
        if (!ok) {
            why = "Needs Fabric API, play the Fathom install";
            return;
        }
        Hooks.listen("net.fabricmc.fabric.api.client.rendering.v1.level.LevelRenderEvents", "END_MAIN", null, a -> {
            Scene.endMain(a[0]);
            return null;
        });
        Hooks.listen("net.fabricmc.fabric.api.event.client.player.ClientPreAttackCallback", "EVENT", Boolean.FALSE, a -> Mods.attack(R.i(a[2])));
        Builds.start();
        Mods.start();
        ready = true;
    }

    private static boolean newEnough(String v) {
        if (v == null) return false;
        int dot = v.indexOf('.');
        String major = dot < 0 ? v : v.substring(0, dot);
        try {
            return Integer.parseInt(major.trim()) >= 26;
        } catch (NumberFormatException e) {
            return false;
        }
    }

    private static void safe(R.Call c) {
        try {
            c.run();
        } catch (Throwable t) {
            problem(t);
        }
    }

    static boolean screen(Object m) throws ReflectiveOperationException {
        Object gui = R.get(m, "gui");
        return gui != null && R.call(gui, "screen") != null;
    }

    private static void startTick() {
        Object m = mc;
        safe(() -> {
            Edit.brushTick(m);
            return null;
        });
        safe(() -> {
            Builds.clientStart(m);
            return null;
        });
        Mods.startTick();
    }

    private static void endTick() throws ReflectiveOperationException {
        Object m = mc;
        Object player = R.get(m, "player");
        int w = place(m, player);
        where = w;
        if (player == null) {
            gameMode = "";
        } else {
            Object gm = R.get(m, "gameMode");
            Object type = gm == null ? null : R.call(gm, "getPlayerMode");
            gameMode = type == null ? "" : type.toString().toLowerCase(java.util.Locale.ROOT);
        }
        if (w == NONE && lastWhere != NONE) {
            NoClip.left();
            Items.left();
            Edit.left();
            Finder.left();
            Net.left();
        }
        lastWhere = w;
        safe(() -> {
            NoClip.clientTick(m, player, w == OWN);
            return null;
        });
        Mods.endTick(player);
        safe(() -> {
            Hooks.keepInput(m, player, NoClip.on() || Mods.steering());
            return null;
        });
        Object srv = R.call(m, "getSingleplayerServer");
        if (srv != lastServer) {
            lastServer = srv;
            Edit.clear();
            Edit.c1 = Edit.c2 = null;
            Edit.dim1 = Edit.dim2 = null;
            Edit.brushOn = false;
        }
        if (w != OWN) Edit.brushOn = false;
        Object level = R.get(m, "level");
        safe(() -> {
            Items.tick(level);
            return null;
        });
        safe(() -> {
            Edit.clientTick(level);
            return null;
        });
        safe(() -> {
            Builds.clientTick(m, player, w);
            return null;
        });
        safe(() -> {
            Finder.clientTick(m, player);
            return null;
        });
    }

    private static void serverTick(Object server) {
        safe(() -> {
            NoClip.serverTick(server);
            return null;
        });
        safe(() -> {
            Edit.serverTick(server);
            return null;
        });
    }

    static int place(Object m, Object player) throws ReflectiveOperationException {
        if (player == null || R.get(m, "level") == null) return NONE;
        if (R.call(m, "getSingleplayerServer") != null) return OWN;
        Object sd = R.call(m, "getCurrentServer");
        if (sd != null) {
            String type = String.valueOf(R.call(sd, "type"));
            if (type.equals("LAN")) return LAN;
            if (type.equals("REALM")) return REALM;
        }
        return SERVER;
    }

    static Object server() throws ReflectiveOperationException {
        Object m = mc;
        return m == null ? null : R.call(m, "getSingleplayerServer");
    }

    static void command(Map<?, ?> c) {
        if (!ready) {
            note(why);
            return;
        }
        String id = String.valueOf(c.get("id"));
        try {
            if (id.equals("sync")) {
                Object v = c.get("values");
                if (v instanceof Map)
                    for (Map.Entry<?, ?> e : ((Map<?, ?>) v).entrySet()) set(String.valueOf(e.getKey()), e.getValue(), c);
                return;
            }
            set(id, c.containsKey("on") ? c.get("on") : c.get("value"), c);
        } catch (Throwable t) {
            problem(t);
            note("That did not work, see the menu log");
        }
    }

    private static boolean own() {
        if (where == OWN) return true;
        note("Only works in your own world");
        return false;
    }

    private static String input(Map<?, ?> c, int i) {
        List<?> in = list(c.get("inputs"));
        return i < in.size() && in.get(i) != null ? String.valueOf(in.get(i)).trim() : "";
    }

    private static void set(String id, Object v, Map<?, ?> c) throws ReflectiveOperationException {
        boolean on = Boolean.TRUE.equals(v);
        float num = (float) R.d(v);
        String item = c.get("item") == null ? "" : String.valueOf(c.get("item"));
        int amount = Math.max(1, R.i(c.get("amount")));
        switch (id) {
            case "noclip_fly":
                if (on && where != OWN) {
                    note("Only works in your own world");
                    NoClip.want = false;
                } else NoClip.want = on;
                break;
            case "noclip_speed":
                NoClip.speed = Math.max(0.5f, Math.min(10f, num));
                break;
            case "item_add":
                Items.add(item, amount);
                break;
            case "item_spawn":
                Items.spawn(item, amount);
                break;
            case "we_show":
                Edit.showBox = on;
                break;
            case "we_corner1":
                if (own()) Edit.corner(1);
                break;
            case "we_corner2":
                if (own()) Edit.corner(2);
                break;
            case "we_fill_held":
                Edit.fill(0, Edit.held(), "Fill");
                break;
            case "we_clear":
                Edit.fill(0, air(), "Clear");
                break;
            case "we_walls":
                Edit.fill(1, Edit.held(), "Walls");
                break;
            case "we_hollow":
                Edit.fill(2, Edit.held(), "Hollow box");
                break;
            case "we_fill": {
                String t = input(c, 0);
                if (t.isEmpty()) {
                    note("Type a block name first, like stone");
                    break;
                }
                Object s = Edit.parseState(t);
                if (s == null) note("No block called " + t);
                else Edit.fill(0, s, "Fill");
                break;
            }
            case "we_pick_fill": {
                Object s = item.equals("minecraft:air") ? air() : Edit.parseState(item);
                if (s == null) note("No block called " + item);
                else Edit.fill(0, s, "Fill");
                break;
            }
            case "we_replace":
                Edit.replace(input(c, 0), input(c, 1));
                break;
            case "we_copy":
                Edit.copy();
                break;
            case "we_paste":
                Edit.paste();
                break;
            case "we_undo":
                Edit.undo(false, false);
                break;
            case "brush":
                if (on && where != OWN) {
                    note("Only works in your own world");
                    Edit.brushOn = false;
                } else Edit.brushOn = on;
                break;
            case "brush_shape":
                Edit.shape = (Edit.shape + 1) % 4;
                break;
            case "brush_mode":
                Edit.mode = (Edit.mode + 1) % 6;
                break;
            case "brush_size":
                Edit.size = Math.max(1f, Math.min(15f, num));
                break;
            case "brush_rate":
                Edit.rate = Math.max(2f, Math.min(20f, num));
                break;
            case "brush_undo":
                Edit.undo(true, false);
                break;
            case "brush_undo_all":
                Edit.undo(true, true);
                break;
            case "brush_use_held":
                Edit.useHeld = on;
                break;
            case "brush_pick_set":
                Edit.brushPick(item);
                break;
            case "brush_block": {
                String t = input(c, 0);
                if (t.isEmpty()) note("Type a block name first, like stone");
                else Edit.brushPick(t);
                break;
            }
            case "find_search":
                Finder.setOn(Finder.SEARCH, on);
                break;
            case "find_caves":
                Finder.setOn(Finder.CAVES, on);
                break;
            case "find_portals":
                Finder.setOn(Finder.PORTALS, on);
                break;
            case "find_pick_set":
                Finder.pick(item);
                break;
            case "find_block": {
                String t = input(c, 0);
                if (t.isEmpty()) note("Type a block name first, like diamond_ore");
                else Finder.pick(t);
                break;
            }
            case "find_color":
                Finder.nextColor();
                break;
            case "find_range":
                Finder.range(num);
                break;
            case "find_limit":
                Finder.limit(num);
                break;
            default:
                if (!Mods.set(id, v, c)) Builds.command(id, v, c);
                break;
        }
    }

    static Object air() throws ReflectiveOperationException {
        return R.call(R.sget("net.minecraft.world.level.block.Blocks", "AIR"), "defaultBlockState");
    }

    static void allOff(boolean off) {
        if (off) {
            held = new boolean[] {NoClip.want, Edit.brushOn, Builds.easy, Builds.auto};
            Finder.allOff();
            Mods.allOff();
            NoClip.want = false;
            Edit.brushOn = false;
            Builds.easy = false;
            Builds.auto = false;
        } else {
            Finder.allOn();
            Mods.allOn();
            if (held == null) return;
            boolean[] h = held;
            held = null;
            NoClip.want = h[0] && where == OWN;
            Edit.brushOn = h[1] && where == OWN;
            Builds.easy = h[2];
            Builds.auto = h[3];
        }
    }

    static void panic() {
        Mods.panic();
        NoClip.want = false;
        Edit.brushOn = false;
        Builds.easy = false;
        Builds.auto = false;
        Finder.clearAll();
    }

    static void clearAll() {
        allOff(true);
        held = null;
        Finder.clearAll();
    }

    static void state(StringBuilder b) {
        b.append(",\"own\":{\"ready\":").append(ready);
        b.append(",\"why\":").append(Json.quote(why));
        b.append(",\"where\":").append(where);
        b.append(",\"gm\":").append(Json.quote(gameMode));
        b.append(",\"on\":{\"noclip_fly\":").append(NoClip.want).append(",\"brush\":").append(Edit.brushOn);
        b.append(",\"schematic_easy\":").append(Builds.easy).append(",\"schematic_auto\":").append(Builds.auto);
        b.append(",\"find_search\":").append(Finder.on[Finder.SEARCH]).append(",\"find_caves\":").append(Finder.on[Finder.CAVES]);
        b.append(",\"find_portals\":").append(Finder.on[Finder.PORTALS]);
        StringBuilder modOn = new StringBuilder(), block = new StringBuilder(), modText = new StringBuilder(), ids = new StringBuilder();
        Mods.state(modOn, block, modText, ids);
        b.append(modOn).append('}');
        b.append(",\"block\":{").append(block).append('}');
        b.append(",\"mods\":[").append(ids).append(']');
        b.append(",\"val\":{\"brush_shape\":").append(Edit.shape).append(",\"brush_mode\":").append(Edit.mode).append('}');
        String pick = Edit.useHeld ? "Now: the block in your hand" : Edit.brushState == null ? "Nothing picked yet" : "Now: " + Edit.brushName;
        b.append(",\"text\":{\"brush_pick\":").append(Json.quote(pick));
        b.append(",\"schematic_lock\":").append(Json.quote(Builds.locked() ? "Pick it up" : "Put it here"));
        b.append(",\"find_pick\":").append(Json.quote(Finder.pickText())).append(",\"find_color\":").append(Json.quote(Finder.colorName()));
        b.append(modText).append('}');
        b.append(",\"items\":").append(Items.gen).append(",\"pics\":").append(Pictures.gen).append(",\"builds\":").append(Builds.gen);
        Path pics = Pictures.folder;
        if (pics != null) b.append(",\"picDir\":").append(Json.quote(pics.toAbsolutePath().toString()));
        b.append(",\"progress\":").append(Json.quote(Edit.progress));
        Builds.hud(b);
        synchronized (NOTES) {
            b.append(",\"noteSeq\":").append(noteSeq).append(",\"notes\":[");
            boolean first = true;
            for (String n : NOTES) {
                if (!first) b.append(',');
                first = false;
                b.append(Json.quote(n));
            }
            b.append(']');
        }
        b.append('}');
    }

    static void note(String text) {
        synchronized (NOTES) {
            NOTES.addLast(text);
            while (NOTES.size() > 6) NOTES.removeFirst();
            noteSeq++;
        }
    }

    static void problem(Throwable t) {
        Link l = link;
        if (l != null) l.problem(t);
    }

    static String text(Object component) {
        if (component == null) return "";
        try {
            return String.valueOf(R.call(component, "getString"));
        } catch (Throwable t) {
            return String.valueOf(component);
        }
    }

    static List<?> list(Object o) {
        return o instanceof List ? (List<?>) o : java.util.Collections.emptyList();
    }
}
