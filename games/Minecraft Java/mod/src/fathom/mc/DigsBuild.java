package fathom.mc;

import java.util.ArrayList;
import java.util.Iterator;
import java.util.List;
import java.util.Random;

final class DigsBuild {
    static final String[] NAMES = {"Wall", "Pillar", "Bridge", "Platform", "Cube shell", "House shell", "Staircase"};
    static final String SIGN_SCREEN = "net.minecraft.client.gui.screens.inventory.AbstractSignEditScreen";
    static final DigsKit.M SERVER_LEVEL = new DigsKit.M("net.minecraft.server.MinecraftServer", "getLevel", "net.minecraft.resources.ResourceKey");
    static final DigsKit.M EXECUTE = new DigsKit.M("net.minecraft.util.thread.BlockableEventLoop", "execute", "java.lang.Runnable");
    static final DigsKit.K SIGN = new DigsKit.K(SIGN_SCREEN);
    static final DigsKit.F SIGN_BLOCK = new DigsKit.F(SIGN_SCREEN, "sign");
    static final DigsKit.F SIGN_LINE = new DigsKit.F(SIGN_SCREEN, "line");
    static final DigsKit.M SIGN_SET = new DigsKit.M(SIGN_SCREEN, "setMessage", "java.lang.String");
    static final DigsKit.M SIGN_DONE = new DigsKit.M(SIGN_SCREEN, "onDone");
    static final DigsKit.M SIGN_WIDTH = new DigsKit.M("net.minecraft.world.level.block.entity.SignBlockEntity", "getMaxTextLineWidth");
    static final DigsKit.M CUT = new DigsKit.M("net.minecraft.client.gui.Font", "plainSubstrByWidth", "java.lang.String", "int");
    static final DigsKit.S CHEST = new DigsKit.S("net.minecraft.world.level.block.Blocks", "CHEST");
    static final DigsKit.S CACTUS = new DigsKit.S("net.minecraft.world.level.block.Blocks", "CACTUS");

    private DigsBuild() {
    }

    static void add() {
        Mods.add(new AutoBuild());
        Mods.add(new InstaBuild());
        Mods.add(new TemplateTool());
        Mods.add(new ScaffoldWalk());
        Mods.add(new AirPlace());
        Mods.add(new FastPlace());
        Mods.add(new Liquids());
        Mods.add(new BuildRandom());
        Mods.add(new Bunker());
        Mods.add(new HandNoClip());
        Mods.add(new AutoSign());
        Mods.add(new AntiCactus());
    }

    static int clamp(double v, int lo, int hi) {
        return (int) Math.max(lo, Math.min(hi, Math.round(v)));
    }

    static List<int[]> shape(int t) {
        List<int[]> out = new ArrayList<>();
        switch (t) {
            case 0:
                for (int u = 0; u <= 2; u++)
                    for (int r = -2; r <= 2; r++) out.add(new int[] {r, u, 0});
                break;
            case 1:
                for (int u = 0; u <= 4; u++) out.add(new int[] {0, u, 0});
                break;
            case 2:
                for (int f = 0; f <= 7; f++)
                    for (int r = -1; r <= 1; r++) out.add(new int[] {r, 0, f});
                break;
            case 3:
                for (int f = 0; f <= 4; f++)
                    for (int r = -2; r <= 2; r++) out.add(new int[] {r, 0, f});
                break;
            case 4:
                for (int u = 0; u <= 4; u++)
                    for (int f = 0; f <= 4; f++)
                        for (int r = -2; r <= 2; r++)
                            if (u == 0 || u == 4 || f == 0 || f == 4 || r == -2 || r == 2) out.add(new int[] {r, u, f});
                break;
            case 5:
                for (int u = 0; u <= 4; u++)
                    for (int f = 0; f <= 4; f++)
                        for (int r = -2; r <= 2; r++) {
                            boolean ring = f == 0 || f == 4 || r == -2 || r == 2;
                            boolean door = r == 0 && f == 0 && (u == 1 || u == 2);
                            if ((u == 0 || u == 4 || ring) && !door) out.add(new int[] {r, u, f});
                        }
                break;
            default:
                for (int i = 0; i <= 5; i++) {
                    if (i > 0) out.add(new int[] {0, i - 1, i});
                    out.add(new int[] {0, i, i});
                }
                break;
        }
        out.sort((a, b) -> a[1] != b[1] ? Integer.compare(a[1], b[1]) : Integer.compare(Math.abs(a[0]) + a[2], Math.abs(b[0]) + b[2]));
        return out;
    }

    static List<Long> place(int t, int ox, int oy, int oz, int facing) {
        int fx = DigsKit.STEP[facing][0], fz = DigsKit.STEP[facing][2], rx = -fz, rz = fx;
        List<Long> out = new ArrayList<>();
        for (int[] c : shape(t)) out.add(DigsKit.key(ox + c[0] * rx + c[2] * fx, oy + c[1], oz + c[0] * rz + c[2] * fz));
        return out;
    }

    static Object clicked(Object p) throws ReflectiveOperationException {
        if (p == null || DigsKit.busy(p)) return null;
        Object k = DigsKit.key(DigsKit.KEY_USE);
        if (k == null || DigsKit.KEY_COUNT.i(k) <= 0) return null;
        if (!DigsKit.buildable(DigsKit.MAIN_ITEM.call(p))) return null;
        Object h = DigsKit.hitResult();
        if (h == null) return null;
        Object st = DigsKit.state(DigsKit.level(), DigsKit.HIT_POS.call(h));
        if (DigsKit.usable(st) && !DigsKit.SHIFT.is(p)) return null;
        return h;
    }

    static List<Long> planned(Object p, Object h, int template) throws ReflectiveOperationException {
        int[] a = DigsKit.xyz(DigsKit.HIT_POS.call(h));
        Object d = DigsKit.HIT_DIR.call(h);
        int face = -1;
        for (int i = 0; i < 6 && face < 0; i++)
            if (DigsKit.dir(i) == d) face = i;
        int[] s = DigsKit.STEP[Math.max(0, face)];
        int facing = DigsKit.horizontal((float) DigsKit.YAW.num(p));
        return place(template, a[0] + s[0], a[1] + s[1], a[2] + s[2], facing);
    }

    static Object heldState(Object p) throws ReflectiveOperationException {
        int slot = DigsKit.buildSlot(p);
        if (slot < 0) return null;
        return DigsKit.DEFAULT_STATE.call(DigsKit.blockOf(DigsKit.stack(p, slot)));
    }

    static boolean serverPlace(Object p, List<Long> cells, Object state) throws ReflectiveOperationException {
        if (Tools.where != Tools.OWN || state == null) return false;
        Object server = DigsKit.SERVER.call(Tools.mc);
        Object level = DigsKit.level();
        if (server == null || level == null) return false;
        Object dim = DigsKit.DIMENSION.call(level);
        double[] me = DigsKit.box(p);
        List<Long> todo = new ArrayList<>(cells);
        Runnable job = () -> {
            try {
                Object sl = SERVER_LEVEL.call(server, dim);
                if (sl == null) return;
                for (long k : todo) {
                    int x = DigsKit.keyX(k), y = DigsKit.keyY(k), z = DigsKit.keyZ(k);
                    if (DigsKit.inside(me, x, y, z)) continue;
                    Object pos = DigsKit.pos(x, y, z);
                    if (!DigsKit.replaceable(DigsKit.state(sl, pos))) continue;
                    DigsKit.SET_BLOCK.call(sl, pos, state, 3);
                }
            } catch (Throwable t) {
                Tools.problem(t);
            }
        };
        EXECUTE.call(server, job);
        return true;
    }

    abstract static class Builder extends Mod {
        final List<Long> todo = new ArrayList<>();
        int lastGood, fails;
        volatile int left;
        volatile String label;

        Builder(String id, String name) {
            super(id, name);
        }

        abstract int perTick();

        boolean running() {
            return !todo.isEmpty();
        }

        void begin(List<Long> cells, String what) {
            todo.clear();
            todo.addAll(cells);
            left = todo.size();
            label = what;
            lastGood = Mods.ticks;
            fails = 0;
        }

        void finished(String why) {
            todo.clear();
            left = 0;
            if (why != null) Tools.note(name + ": " + why);
        }

        @Override
        void off() throws Exception {
            todo.clear();
            left = 0;
        }

        void work(Object p) throws ReflectiveOperationException {
            if (todo.isEmpty() || p == null || DigsKit.busy(p)) return;
            if (!DigsKit.mayBuild(p)) {
                finished("you cannot build here");
                return;
            }
            Object level = DigsKit.level(), game = DigsKit.game();
            int slot = DigsKit.buildSlot(p);
            if (slot < 0) {
                finished("out of building blocks in your hotbar");
                return;
            }
            double reach = DigsKit.reach(p);
            double[] eye = DigsKit.eye(p), me = DigsKit.box(p);
            int placed = 0, checked = 0, most = perTick();
            for (Iterator<Long> it = todo.iterator(); it.hasNext() && placed < most && checked < 64;) {
                long k = it.next();
                checked++;
                int x = DigsKit.keyX(k), y = DigsKit.keyY(k), z = DigsKit.keyZ(k);
                if (!DigsKit.replaceable(DigsKit.stateAt(level, x, y, z))) {
                    it.remove();
                    continue;
                }
                if (DigsKit.inside(me, x, y, z)) continue;
                if (DigsKit.none(DigsKit.stack(p, slot))) {
                    slot = DigsKit.buildSlot(p);
                    if (slot < 0) break;
                }
                int r = DigsWork.place(p, game, level, x, y, z, slot, eye, reach, me);
                if (r == DigsWork.DONE) {
                    it.remove();
                    placed++;
                    lastGood = Mods.ticks;
                } else if (r == DigsWork.FAIL) {
                    it.remove();
                    if (++fails >= 8) {
                        finished("the game would not let you place here");
                        return;
                    }
                }
            }
            left = todo.size();
            if (todo.isEmpty()) finished(label + " done");
            else if (Mods.ticks - lastGood > 200) finished("could not reach the rest, walk closer and try again");
        }
    }

    static final class AutoBuild extends Builder {
        volatile int template = 1, speed = 2;

        AutoBuild() {
            super("autobuild", "Auto build");
            num("m_autobuild_template", v -> template = clamp(v, 1, NAMES.length));
            num("m_autobuild_speed", v -> speed = clamp(v, 1, 4));
        }

        @Override
        int perTick() {
            return speed;
        }

        @Override
        String text() {
            int l = left;
            return l > 0 ? label + ", " + l + " blocks left" : NAMES[Math.max(0, Math.min(NAMES.length - 1, template - 1))];
        }

        @Override
        void start() throws Exception {
            if (running()) return;
            Object p = DigsKit.player();
            Object h = clicked(p);
            if (h == null) return;
            int t = Math.max(0, Math.min(NAMES.length - 1, template - 1));
            begin(planned(p, h, t), NAMES[t]);
            DigsWork.takeUse();
        }

        @Override
        void tick() throws Exception {
            work(DigsKit.player());
        }
    }

    static final class InstaBuild extends Builder {
        volatile int template = 1;

        InstaBuild() {
            super("instabuild", "Insta build");
            num("m_instabuild_template", v -> template = clamp(v, 1, NAMES.length));
        }

        @Override
        int perTick() {
            return 5;
        }

        @Override
        String text() {
            int l = left;
            return l > 0 ? label + ", " + l + " blocks left" : NAMES[Math.max(0, Math.min(NAMES.length - 1, template - 1))];
        }

        @Override
        void start() throws Exception {
            if (running()) return;
            Object p = DigsKit.player();
            Object h = clicked(p);
            if (h == null) return;
            int t = Math.max(0, Math.min(NAMES.length - 1, template - 1));
            List<Long> cells = planned(p, h, t);
            DigsWork.takeUse();
            if (serverPlace(p, cells, DigsKit.DEFAULT_STATE.call(DigsKit.blockOf(DigsKit.MAIN_ITEM.call(p))))) return;
            begin(cells, NAMES[t]);
        }

        @Override
        void tick() throws Exception {
            work(DigsKit.player());
        }
    }

    static final class TemplateTool extends Mod {
        volatile String saveAs = "template";

        TemplateTool() {
            super("templatetool", "Template tool");
            words("m_templatetool_name", v -> saveAs = v.trim().isEmpty() ? "template" : v.trim());
        }

        @Override
        void on() throws Exception {
            int[] a = Edit.c1, b = Edit.c2;
            if (a == null || b == null) {
                stop(name + ": set Corner 1 and Corner 2 first, in WorldEdit or in the Excavator settings");
                return;
            }
            Object level = DigsKit.level();
            Object here = level == null ? null : DigsKit.DIMENSION.call(level);
            if (Edit.dim1 != here || Edit.dim2 != here) {
                stop(name + ": your corners are in another dimension");
                return;
            }
            if ((long) (Math.abs(a[0] - b[0]) + 1) * (Math.abs(a[1] - b[1]) + 1) * (Math.abs(a[2] - b[2]) + 1) > Edit.MAX_BOX) {
                stop(name + ": the box is too big, at most 1,000,000 blocks");
                return;
            }
            int[] o1 = Edit.s1, o2 = Edit.s2;
            Object d1 = Edit.sdim1, d2 = Edit.sdim2;
            try {
                Edit.s1 = a;
                Edit.s2 = b;
                Edit.sdim1 = Edit.dim1;
                Edit.sdim2 = Edit.dim2;
                Edit.saveBox(saveAs);
            } finally {
                Edit.s1 = o1;
                Edit.s2 = o2;
                Edit.sdim1 = d1;
                Edit.sdim2 = d2;
            }
            stop(name + ": saving the box as \"" + saveAs + "\" in Schematics");
        }
    }

    static final class ScaffoldWalk extends Mod {
        volatile String shown;
        Object who;
        int ground;

        ScaffoldWalk() {
            super("scaffoldwalk", "Scaffold walk");
        }

        @Override
        String text() {
            return shown;
        }

        @Override
        void on() {
            who = null;
        }

        @Override
        void tick() throws Exception {
            Object p = DigsKit.player();
            if (p == null) return;
            double[] me = DigsKit.box(p);
            int y = DigsMine.floor(me[1]) - 1;
            if (p != who || DigsKit.ON_GROUND.is(p)) {
                who = p;
                ground = DigsMine.floor(me[1] + 0.001) - 1;
            }
            if (y > ground) y = ground;
            if (DigsKit.busy(p) || DigsKit.flying(p) || DigsKit.RIDING.is(p) || DigsKit.SHIFT.is(p)) return;
            if (!DigsKit.mayBuild(p)) return;
            int slot = DigsKit.buildSlot(p);
            shown = slot < 0 ? "No building blocks in your hotbar" : null;
            if (slot < 0) return;
            Object level = DigsKit.level(), game = DigsKit.game();
            double[] v = DigsKit.vel(p), eye = DigsKit.eye(p);
            double reach = DigsKit.reach(p);
            double cx = DigsKit.GX.num(p), cz = DigsKit.GZ.num(p);
            int[][] spots = {{DigsMine.floor(cx), DigsMine.floor(cz)}, {DigsMine.floor(cx + v[0] * 2.5), DigsMine.floor(cz + v[2] * 2.5)}};
            int placed = 0;
            for (int i = 0; i < spots.length && placed < 2; i++) {
                if (i == 1 && spots[1][0] == spots[0][0] && spots[1][1] == spots[0][1]) continue;
                int x = spots[i][0], z = spots[i][1];
                if (!DigsKit.replaceable(DigsKit.stateAt(level, x, y, z))) continue;
                if (DigsWork.place(p, game, level, x, y, z, slot, eye, reach, me) == DigsWork.DONE) placed++;
                if (DigsKit.none(DigsKit.stack(p, slot))) slot = DigsKit.buildSlot(p);
                if (slot < 0) return;
            }
        }
    }

    static final class AirPlace extends Mod {
        volatile double dist = 3;

        AirPlace() {
            super("airplace", "Air place");
            num("m_airplace_dist", v -> dist = Math.max(1, Math.min(5, v)));
        }

        @Override
        void start() throws Exception {
            Object p = DigsKit.player();
            if (p == null || DigsKit.busy(p) || !DigsWork.useWanted() || !DigsKit.missing()) return;
            if (!DigsKit.buildable(DigsKit.MAIN_ITEM.call(p))) return;
            double[] e = DigsKit.eye(p), l = DigsKit.look(p);
            double d = Math.min(dist, DigsKit.reach(p) - 0.5);
            int x = DigsMine.floor(e[0] + l[0] * d), y = DigsMine.floor(e[1] + l[1] * d), z = DigsMine.floor(e[2] + l[2] * d);
            Object level = DigsKit.level();
            if (!DigsKit.replaceable(DigsKit.stateAt(level, x, y, z)) || DigsKit.inside(DigsKit.box(p), x, y, z)) return;
            int face = DigsKit.faceOf(-l[0], -l[1], -l[2]);
            int[] s = DigsKit.STEP[face];
            DigsWork.takeUse();
            DigsWork.use(p, DigsKit.game(), x, y, z, face, x + 0.5 + s[0] * 0.5, y + 0.5 + s[1] * 0.5, z + 0.5 + s[2] * 0.5);
        }
    }

    static final class FastPlace extends Mod {
        FastPlace() {
            super("fastplace", "Fast place");
        }

        @Override
        void start() throws Exception {
            Object mc = Tools.mc;
            if (mc == null || DigsWork.usedThisTick()) return;
            if (DigsKit.RIGHT_DELAY.i(mc) > 0) DigsKit.RIGHT_DELAY.set(mc, 0);
        }
    }

    static final class Liquids extends Mod {
        Liquids() {
            super("liquids", "Liquid place");
        }

        @Override
        void start() throws Exception {
            Object p = DigsKit.player();
            if (p == null || DigsKit.busy(p) || !DigsWork.useWanted()) return;
            if (!DigsKit.buildable(DigsKit.MAIN_ITEM.call(p))) return;
            Object level = DigsKit.level();
            double[] e = DigsKit.eye(p), l = DigsKit.look(p);
            double r = DigsKit.reach(p);
            Object h = DigsKit.ray(level, p, e, new double[] {e[0] + l[0] * r, e[1] + l[1] * r, e[2] + l[2] * r}, true);
            if (h == null || !DigsKit.ST_LIQUID.is(DigsKit.state(level, DigsKit.HIT_POS.call(h)))) return;
            DigsWork.takeUse();
            DigsWork.useHit(p, DigsKit.game(), h);
        }
    }

    static final class BuildRandom extends Mod {
        volatile double speed = 4;
        volatile int range = 4;
        final Random rng = new Random();
        double credit;
        volatile String shown;

        BuildRandom() {
            super("buildrandom", "Build random");
            num("m_buildrandom_speed", v -> speed = Math.max(1, Math.min(20, v)));
            num("m_buildrandom_range", v -> range = clamp(v, 1, 5));
        }

        @Override
        void on() {
            credit = 0;
        }

        @Override
        String text() {
            return shown;
        }

        @Override
        void tick() throws Exception {
            Object p = DigsKit.player();
            if (p == null || DigsKit.busy(p) || !DigsKit.mayBuild(p)) return;
            credit = Math.min(1.0, credit + speed / 20.0);
            if (credit < 1.0) return;
            int slot = DigsKit.buildSlot(p);
            shown = slot < 0 ? "No building blocks in your hotbar" : null;
            if (slot < 0) return;
            Object level = DigsKit.level(), game = DigsKit.game();
            double reach = DigsKit.reach(p);
            double[] eye = DigsKit.eye(p), me = DigsKit.box(p);
            int bx = DigsMine.floor(DigsKit.GX.num(p)), by = DigsMine.floor(DigsKit.GY.num(p) + 0.001), bz = DigsMine.floor(DigsKit.GZ.num(p));
            int r = range;
            for (int t = 0; t < 24; t++) {
                int x = bx + rng.nextInt(2 * r + 1) - r, y = by + rng.nextInt(2 * r + 1) - r, z = bz + rng.nextInt(2 * r + 1) - r;
                if (DigsKit.inside(me, x, y, z) || !DigsKit.replaceable(DigsKit.stateAt(level, x, y, z))) continue;
                int res = DigsWork.place(p, game, level, x, y, z, slot, eye, reach, me);
                if (res == DigsWork.DONE || res == DigsWork.FAIL) {
                    credit -= 1.0;
                    return;
                }
            }
        }
    }

    static List<Long> bunker(int bx, int by, int bz) {
        List<Long> out = new ArrayList<>();
        for (int dx = -1; dx <= 1; dx++)
            for (int dz = -1; dz <= 1; dz++) out.add(DigsKit.key(bx + dx, by - 1, bz + dz));
        for (int dy = 0; dy <= 1; dy++)
            for (int dx = -1; dx <= 1; dx++)
                for (int dz = -1; dz <= 1; dz++)
                    if (dx != 0 || dz != 0) out.add(DigsKit.key(bx + dx, by + dy, bz + dz));
        for (int dx = -1; dx <= 1; dx++)
            for (int dz = -1; dz <= 1; dz++) out.add(DigsKit.key(bx + dx, by + 2, bz + dz));
        return out;
    }

    static final class Bunker extends Builder {
        volatile int speed = 2;

        Bunker() {
            super("instantbunker", "Instant bunker");
            num("m_bunker_speed", v -> speed = clamp(v, 1, 4));
        }

        @Override
        int perTick() {
            return speed;
        }

        @Override
        String text() {
            int l = left;
            return l > 0 ? l + " blocks left" : null;
        }

        @Override
        void on() throws Exception {
            Object p = DigsKit.player();
            if (p == null) return;
            if (DigsKit.buildSlot(p) < 0) {
                stop(name + ": put building blocks in your hotbar first");
                return;
            }
            int bx = DigsMine.floor(DigsKit.GX.num(p)), by = DigsMine.floor(DigsKit.GY.num(p) + 0.001), bz = DigsMine.floor(DigsKit.GZ.num(p));
            List<Long> cells = bunker(bx, by, bz);
            if (serverPlace(p, cells, heldState(p))) {
                stop(name + ": built around you");
                return;
            }
            begin(cells, "Bunker");
        }

        @Override
        void finished(String why) {
            super.finished(why);
            want = false;
        }

        @Override
        void tick() throws Exception {
            if (want) work(DigsKit.player());
        }
    }

    static final class HandNoClip extends Mod {
        volatile Object target;
        volatile String targetName = "chest";

        HandNoClip() {
            super("handnoclip", "Hand noclip");
            words("m_handnoclip_block", this::pick);
        }

        private void pick(String text) {
            String t = text == null ? "" : text.trim();
            if (t.isEmpty()) {
                target = null;
                targetName = "chest";
                return;
            }
            try {
                Object st = Edit.parseState(t);
                if (st == null) {
                    Tools.note(name + ": unknown block \"" + t + "\", using chest");
                    target = null;
                    targetName = "chest";
                    return;
                }
                target = DigsKit.block(st);
                targetName = Edit.name(st);
            } catch (ReflectiveOperationException | RuntimeException e) {
                target = null;
                Tools.problem(e);
            }
        }

        @Override
        String text() {
            return targetName;
        }

        @Override
        void start() throws Exception {
            Object p = DigsKit.player();
            if (p == null || DigsKit.busy(p) || !DigsWork.useWanted()) return;
            Object kind = target != null ? target : CHEST.get();
            Object level = DigsKit.level();
            Object h = DigsKit.hitResult();
            if (h != null && DigsKit.block(DigsKit.state(level, DigsKit.HIT_POS.call(h))) == kind) return;
            double[] e = DigsKit.eye(p), l = DigsKit.look(p);
            double reach = DigsKit.reach(p);
            int lx = Integer.MIN_VALUE, ly = 0, lz = 0;
            for (double t = 0.2; t <= reach + 0.5; t += 0.1) {
                int x = DigsMine.floor(e[0] + l[0] * t), y = DigsMine.floor(e[1] + l[1] * t), z = DigsMine.floor(e[2] + l[2] * t);
                if (x == lx && y == ly && z == lz) continue;
                lx = x;
                ly = y;
                lz = z;
                if (DigsKit.toCell(e[0], e[1], e[2], x, y, z) > reach) break;
                if (DigsKit.block(DigsKit.stateAt(level, x, y, z)) != kind) continue;
                int face = DigsKit.face(e[0], e[1], e[2], x, y, z);
                int[] s = DigsKit.STEP[face];
                DigsWork.takeUse();
                DigsWork.use(p, DigsKit.game(), x, y, z, face, x + 0.5 + s[0] * 0.5, y + 0.5 + s[1] * 0.5, z + 0.5 + s[2] * 0.5);
                return;
            }
        }
    }

    static String[] lines(String text) {
        String[] out = {"", "", "", ""};
        if (text == null) return out;
        String[] parts = text.split("\\|", -1);
        for (int i = 0; i < 4 && i < parts.length; i++) out[i] = parts[i].trim();
        return out;
    }

    static final class AutoSign extends Mod {
        volatile String text = "";
        Object done;

        AutoSign() {
            super("autosign", "Auto sign");
            words("m_autosign_text", v -> text = v);
        }

        @Override
        String text() {
            return text.trim().isEmpty() ? "Type the text in Building settings" : null;
        }

        @Override
        void on() {
            done = null;
        }

        @Override
        void tick() throws Exception {
            Object scr = DigsKit.screenNow();
            if (scr == null) {
                done = null;
                return;
            }
            if (scr == done || !SIGN.has(scr)) return;
            done = scr;
            String t = text;
            if (t.trim().isEmpty()) return;
            String[] ls = lines(t);
            Object font = DigsKit.FONT.of(Tools.mc);
            int max = SIGN_WIDTH.i(SIGN_BLOCK.of(scr));
            for (int i = 0; i < 4; i++) {
                SIGN_LINE.set(scr, i);
                SIGN_SET.call(scr, String.valueOf(CUT.call(font, ls[i], max)));
            }
            SIGN_LINE.set(scr, 0);
            SIGN_DONE.call(scr);
        }
    }

    static final class AntiCactus extends Mod {
        AntiCactus() {
            super("anticactus", "Anti cactus");
            steers = true;
        }

        private static boolean near(Object level, double[] b, int axis, int sign) throws ReflectiveOperationException {
            Object cactus = CACTUS.get();
            int y0 = DigsMine.floor(b[1]), y1 = DigsMine.floor(b[4] - 0.01);
            if (axis == 0) {
                int x = DigsMine.floor(sign > 0 ? b[3] + 0.3 : b[0] - 0.3);
                for (int y = y0; y <= y1; y++)
                    for (int z = DigsMine.floor(b[2]); z <= DigsMine.floor(b[5] - 0.001); z++)
                        if (DigsKit.block(DigsKit.stateAt(level, x, y, z)) == cactus) return true;
            } else {
                int z = DigsMine.floor(sign > 0 ? b[5] + 0.3 : b[2] - 0.3);
                for (int y = y0; y <= y1; y++)
                    for (int x = DigsMine.floor(b[0]); x <= DigsMine.floor(b[3] - 0.001); x++)
                        if (DigsKit.block(DigsKit.stateAt(level, x, y, z)) == cactus) return true;
            }
            return false;
        }

        @Override
        void input(Object in) throws Exception {
            Object p = DigsKit.player();
            if (p == null || DigsKit.INPUT.of(p) != in) return;
            Object level = DigsKit.level();
            double[] b = DigsKit.box(p), v = DigsKit.vel(p);
            boolean px = near(level, b, 0, 1), nx = near(level, b, 0, -1), pz = near(level, b, 2, 1), nz = near(level, b, 2, -1);
            if (!px && !nx && !pz && !nz) return;
            Object mv = DigsKit.MOVE.of(in);
            float left = mv == null ? 0f : DigsKit.V2X.f(mv), fwd = mv == null ? 0f : DigsKit.V2Y.f(mv);
            float yaw = (float) DigsKit.YAW.num(p);
            boolean[] side = {px, nx, pz, nz};
            float[] m = keepAway(yaw, left, fwd, side);
            if (m[0] != left || m[1] != fwd) DigsKit.move(in, m[0], m[1], false);
            double vx = cut(v[0], px, nx), vz = cut(v[2], pz, nz);
            if (vx != v[0] || vz != v[2]) DigsKit.SET_DELTA.call(p, vx, v[1], vz);
        }

        static double cut(double v, boolean plus, boolean minus) {
            return plus && v > 0 || minus && v < 0 ? 0 : v;
        }

        static float[] keepAway(float yaw, float left, float fwd, boolean[] side) {
            double[] w = DigsKit.world(yaw, left, fwd);
            double wx = cut(w[0], side[0], side[1]), wz = cut(w[1], side[2], side[3]);
            if (wx == w[0] && wz == w[1]) return new float[] {left, fwd};
            return DigsKit.local(yaw, wx, wz);
        }
    }
}
