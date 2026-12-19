package fathom.mc;

import java.util.List;

final class MovesAuto {
    static final MovesKit.K CONTAINER = new MovesKit.K("net.minecraft.client.gui.screens.inventory.AbstractContainerScreen");
    static final MovesKit.K EDIT_BOX = new MovesKit.K("net.minecraft.client.gui.components.EditBox");
    static final MovesKit.K RECIPE_BOOK = new MovesKit.K("net.minecraft.client.gui.screens.recipebook.RecipeBookComponent");
    static final MovesKit.M CHILDREN = new MovesKit.M("net.minecraft.client.gui.screens.Screen", "children");
    static final MovesKit.M FOCUSED = new MovesKit.M("net.minecraft.client.gui.components.events.AbstractContainerEventHandler", "getFocused");
    static final MovesKit.M TYPING = new MovesKit.M("net.minecraft.client.gui.components.EditBox", "canConsumeInput");
    static final MovesKit.F BOOK_SEARCH = new MovesKit.F("net.minecraft.client.gui.screens.recipebook.RecipeBookComponent", "searchBox");
    static final MovesKit.M WINDOW = new MovesKit.M(MovesKit.MC, "getWindow");
    static final MovesKit.M KEY_DOWN = new MovesKit.M("com.mojang.blaze3d.platform.InputConstants", "isKeyDown", "com.mojang.blaze3d.platform.Window", "int");
    static final MovesKit.F MAPPING_KEY = new MovesKit.F("net.minecraft.client.KeyMapping", "key");
    static final MovesKit.M KEY_TYPE = new MovesKit.M("com.mojang.blaze3d.platform.InputConstants$Key", "getType");
    static final MovesKit.M KEY_VALUE = new MovesKit.M("com.mojang.blaze3d.platform.InputConstants$Key", "getValue");
    static final MovesKit.S KEYSYM = new MovesKit.S("com.mojang.blaze3d.platform.InputConstants$Type", "KEYSYM");
    static final String OPT = "net.minecraft.client.Options";
    static final MovesKit.F[] MAPPINGS = {new MovesKit.F(OPT, "keyUp"), new MovesKit.F(OPT, "keyDown"), new MovesKit.F(OPT, "keyLeft"),
        new MovesKit.F(OPT, "keyRight"), new MovesKit.F(OPT, "keyJump"), new MovesKit.F(OPT, "keySprint")};

    private MovesAuto() {
    }

    static boolean typing(Object screen) throws ReflectiveOperationException {
        Object f = FOCUSED.call(screen);
        if (EDIT_BOX.has(f) && TYPING.is(f)) return true;
        Object kids = CHILDREN.call(screen);
        if (!(kids instanceof List)) return false;
        for (Object c : (List<?>) kids) {
            if (EDIT_BOX.has(c) && TYPING.is(c)) return true;
            if (RECIPE_BOOK.has(c)) {
                Object box = BOOK_SEARCH.of(c);
                if (EDIT_BOX.has(box) && TYPING.is(box)) return true;
            }
        }
        return false;
    }

    static boolean held(Object window, Object options, MovesKit.F mapping) throws ReflectiveOperationException {
        Object km = mapping.of(options);
        Object key = km == null ? null : MAPPING_KEY.of(km);
        if (key == null || KEY_TYPE.call(key) != KEYSYM.get()) return false;
        int code = (int) KEY_VALUE.num(key);
        return code >= 0 && KEY_DOWN.is(null, window, code);
    }

    static final class AutoWalk extends Mod {
        AutoWalk() {
            super("autowalk", "Auto walk");
            steers = true;
        }

        @Override
        void input(Object in) throws ReflectiveOperationException {
            Object p = MovesKit.player();
            if (!MovesKit.mine(p, in)) return;
            boolean[] k = MovesKit.keys(in);
            if (k[0] || k[1]) return;
            k[0] = true;
            MovesKit.keys(in, k);
        }
    }

    static final class Sneak extends Mod {
        Sneak() {
            super("sneak", "Sneak");
            steers = true;
        }

        @Override
        void input(Object in) throws ReflectiveOperationException {
            Object p = MovesKit.player();
            if (!MovesKit.mine(p, in) || MovesKit.flying(p) || MovesKit.riding(p)) return;
            boolean[] k = MovesKit.keys(in);
            if (k[5]) return;
            k[5] = true;
            MovesKit.keys(in, k);
        }
    }

    static final class InvWalk extends Mod {
        InvWalk() {
            super("invwalk", "Inventory walk");
            steers = true;
        }

        @Override
        void input(Object in) throws ReflectiveOperationException {
            Object mc = Tools.mc;
            Object p = MovesKit.player();
            if (mc == null || !MovesKit.mine(p, in)) return;
            Object gui = MovesKit.GUI.of(mc);
            Object screen = gui == null ? null : MovesKit.SCREEN.call(gui);
            if (!CONTAINER.has(screen) || typing(screen)) return;
            Object window = WINDOW.call(mc);
            Object options = MovesKit.OPTIONS.of(mc);
            if (window == null || options == null) return;
            boolean[] k = MovesKit.keys(in);
            k[0] = held(window, options, MAPPINGS[0]);
            k[1] = held(window, options, MAPPINGS[1]);
            k[2] = held(window, options, MAPPINGS[2]);
            k[3] = held(window, options, MAPPINGS[3]);
            k[4] = held(window, options, MAPPINGS[4]);
            k[6] = held(window, options, MAPPINGS[5]);
            MovesKit.keys(in, k);
        }
    }

    static final class Follow extends Mod {
        volatile double keep = 3;
        volatile String name = "";
        private Object target;
        private int look;
        private volatile String status;

        Follow() {
            super("follow", "Follow");
            steers = true;
            num("m_follow_distance", v -> keep = v);
            words("m_follow_name", s -> {
                name = s.trim();
                look = 0;
            });
        }

        @Override
        void on() {
            target = null;
            look = 0;
            status = null;
        }

        @Override
        void off() {
            target = null;
            status = null;
        }

        private Object find(Object p, Object level) throws ReflectiveOperationException {
            Object list = MovesKit.PLAYERS.call(level);
            if (!(list instanceof List)) return null;
            String want = name;
            double px = MovesKit.x(p), py = MovesKit.y(p), pz = MovesKit.z(p);
            Object best = null;
            double bestD = 64 * 64;
            for (Object o : (List<?>) list) {
                if (o == p || !MovesKit.ALIVE.is(o) || MovesKit.SPECTATOR.is(o)) continue;
                if (!want.isEmpty() && !want.equalsIgnoreCase(String.valueOf(MovesKit.SCORE_NAME.call(o)))) continue;
                double dx = MovesKit.x(o) - px, dy = MovesKit.y(o) - py, dz = MovesKit.z(o) - pz;
                double d = dx * dx + dy * dy + dz * dz;
                if (!want.isEmpty()) return o;
                if (d < bestD) {
                    bestD = d;
                    best = o;
                }
            }
            return best;
        }

        @Override
        void input(Object in) throws ReflectiveOperationException {
            Object p = MovesKit.player();
            Object level = MovesKit.level();
            if (!MovesKit.mine(p, in) || level == null || MovesKit.riding(p)) return;
            Object t = target;
            if (t != null && (MovesKit.REMOVED.is(t) || !MovesKit.ALIVE.is(t))) t = null;
            if (t == null || --look <= 0) {
                t = find(p, level);
                look = 20;
            }
            target = t;
            if (t == null) {
                status = name.isEmpty() ? "No player close by" : "Can't see " + name;
                return;
            }
            String who = String.valueOf(MovesKit.SCORE_NAME.call(t));
            double dx = MovesKit.x(t) - MovesKit.x(p), dz = MovesKit.z(t) - MovesKit.z(p);
            double flat = Math.sqrt(dx * dx + dz * dz);
            status = "Following " + who + " (" + Math.round(flat) + " blocks)";
            float yaw = MovesKit.yaw(p);
            float want = (float) Math.toDegrees(Math.atan2(dz, dx)) - 90f;
            float turn = Math.max(-30f, Math.min(30f, MovesKit.wrap(want - yaw)));
            if (flat > 0.5) MovesKit.SET_YAW.call(p, yaw + turn);
            double stay = MovesKit.clamp(keep, 1, 10);
            boolean go = flat > stay;
            boolean[] k = MovesKit.keys(in);
            k[0] = go;
            k[1] = false;
            k[2] = false;
            k[3] = false;
            k[6] = go && flat > stay + 6;
            if (go && ((MovesKit.ground(p) && MovesKit.bumping(p)) || MovesKit.water(p))) k[4] = true;
            MovesKit.keys(in, k);
        }

        @Override
        String text() {
            return live ? status : null;
        }
    }
}
