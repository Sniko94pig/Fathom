package fathom.mc;

import java.util.ArrayList;
import java.util.HashSet;
import java.util.Iterator;
import java.util.List;
import java.util.Set;

final class DigsFarm {
    static final String BLOCKS = "net.minecraft.world.level.block.Blocks";
    static final String CROP = "net.minecraft.world.level.block.CropBlock";
    static final String MEAL = "net.minecraft.world.level.block.BonemealableBlock";
    static final DigsKit.K CROP_K = new DigsKit.K(CROP);
    static final DigsKit.K STEM_K = new DigsKit.K("net.minecraft.world.level.block.StemBlock");
    static final DigsKit.K SAPLING_K = new DigsKit.K("net.minecraft.world.level.block.SaplingBlock");
    static final DigsKit.K MEAL_K = new DigsKit.K(MEAL);
    static final DigsKit.M GROWN = new DigsKit.M(CROP, "isMaxAge", DigsKit.BS);
    static final DigsKit.M MEAL_OK = new DigsKit.M(MEAL, "isValidBonemealTarget", "net.minecraft.world.level.LevelReader", DigsKit.POS, DigsKit.BS);
    static final DigsKit.M VALUE = new DigsKit.M("net.minecraft.world.level.block.state.StateHolder", "getValue",
            "net.minecraft.world.level.block.state.properties.Property");
    static final DigsKit.S WART_AGE = new DigsKit.S("net.minecraft.world.level.block.NetherWartBlock", "AGE");
    static final DigsKit.S COCOA_AGE = new DigsKit.S("net.minecraft.world.level.block.CocoaBlock", "AGE");
    static final DigsKit.S BERRY_AGE = new DigsKit.S("net.minecraft.world.level.block.SweetBerryBushBlock", "AGE");
    static final DigsKit.S WART = new DigsKit.S(BLOCKS, "NETHER_WART");
    static final DigsKit.S COCOA = new DigsKit.S(BLOCKS, "COCOA");
    static final DigsKit.S BERRIES = new DigsKit.S(BLOCKS, "SWEET_BERRY_BUSH");
    static final DigsKit.S CANE = new DigsKit.S(BLOCKS, "SUGAR_CANE");
    static final DigsKit.S FARMLAND = new DigsKit.S(BLOCKS, "FARMLAND");
    static final DigsKit.S SOUL_SAND = new DigsKit.S(BLOCKS, "SOUL_SAND");
    static final DigsKit.S GRASS = new DigsKit.S(BLOCKS, "GRASS_BLOCK");
    static final DigsKit.S DIRT = new DigsKit.S(BLOCKS, "DIRT");
    static final DigsKit.S PATH = new DigsKit.S(BLOCKS, "DIRT_PATH");
    static final DigsKit.S LAVA = new DigsKit.S(BLOCKS, "LAVA");
    static final DigsKit.S BONE_MEAL = new DigsKit.S("net.minecraft.world.item.Items", "BONE_MEAL");
    static final DigsKit.S HOES = new DigsKit.S("net.minecraft.tags.ItemTags", "HOES");
    static final int NOTHING = 0, BREAK = 1, PICK = 2;

    private DigsFarm() {
    }

    static void add() {
        Mods.add(new AutoFarm());
        Mods.add(new BoneMealAura());
        Mods.add(new TillAura());
        Mods.add(new TreeBot());
    }

    static int age(Object st, DigsKit.S prop) throws ReflectiveOperationException {
        return R.i(VALUE.call(st, prop.get()));
    }

    static int ripe(Object level, Object st, int x, int y, int z) throws ReflectiveOperationException {
        if (DigsKit.air(st)) return NOTHING;
        Object b = DigsKit.block(st);
        if (CROP_K.has(b)) return GROWN.is(b, st) ? BREAK : NOTHING;
        if (b == WART.get()) return age(st, WART_AGE) >= 3 ? BREAK : NOTHING;
        if (b == COCOA.get()) return age(st, COCOA_AGE) >= 2 ? BREAK : NOTHING;
        if (b == BERRIES.get()) return age(st, BERRY_AGE) >= 3 ? PICK : NOTHING;
        if (b == CANE.get()) {
            Object c = CANE.get();
            return DigsKit.block(DigsKit.stateAt(level, x, y - 1, z)) == c && DigsKit.block(DigsKit.stateAt(level, x, y - 2, z)) != c ? BREAK : NOTHING;
        }
        return NOTHING;
    }

    static boolean replants(Object block) throws ReflectiveOperationException {
        return CROP_K.has(block) || block == WART.get();
    }

    static int hoeSlot(Object p) throws ReflectiveOperationException {
        int cur = DigsKit.selected(p);
        if (DigsKit.tagged(DigsKit.stack(p, cur), HOES)) return cur;
        for (int i = 0; i < 9; i++)
            if (DigsKit.tagged(DigsKit.stack(p, i), HOES)) return i;
        return -1;
    }

    abstract static class Farmer extends Mod {
        final DigsWork.Recent tried = new DigsWork.Recent(20);
        int cursor;
        long found;
        volatile String shown;

        Farmer(String id, String name) {
            super(id, name);
        }

        @Override
        String text() {
            return shown;
        }

        @Override
        void on() throws Exception {
            tried.clear();
            cursor = 0;
            shown = null;
        }

        boolean ready(Object p) throws ReflectiveOperationException {
            return p != null && !DigsKit.busy(p) && !DigsKit.attackHeld() && DigsKit.mayBuild(p);
        }

        int next(Object p, int budget, Check c) throws ReflectiveOperationException {
            double reach = DigsKit.reach(p);
            int[] sh = DigsWork.shell(Math.max(1, (int) Math.ceil(reach)));
            double[] eye = DigsKit.eye(p), box = DigsKit.box(p);
            int bx = DigsMine.floor(DigsKit.GX.num(p)), by = DigsMine.floor(DigsKit.GY.num(p) + 0.001), bz = DigsMine.floor(DigsKit.GZ.num(p));
            Object level = DigsKit.level();
            int len = sh.length;
            if (cursor >= len) cursor = 0;
            for (int b = 0; b < Math.min(budget, len); b++) {
                int o = sh[cursor];
                cursor = cursor + 1 >= len ? 0 : cursor + 1;
                int x = bx + DigsWork.ox(o), y = by + DigsWork.oy(o), z = bz + DigsWork.oz(o);
                if (DigsKit.toCell(eye[0], eye[1], eye[2], x, y, z) > reach || DigsKit.under(box, x, y, z)) continue;
                long k = DigsKit.key(x, y, z);
                if (tried.has(k)) continue;
                int r = c.test(level, DigsKit.stateAt(level, x, y, z), x, y, z);
                if (r != NOTHING) {
                    tried.add(k);
                    found = k;
                    return r;
                }
            }
            return NOTHING;
        }

        boolean useOn(Object p, int slot, int x, int y, int z) throws ReflectiveOperationException {
            double[] e = DigsKit.eye(p);
            int face = DigsKit.face(e[0], e[1], e[2], x, y, z);
            int[] s = DigsKit.STEP[face];
            return DigsWork.useSlot(p, DigsKit.game(), slot, x, y, z, face, x + 0.5 + s[0] * 0.5, y + 0.5 + s[1] * 0.5, z + 0.5 + s[2] * 0.5);
        }
    }

    interface Check {
        int test(Object level, Object st, int x, int y, int z) throws ReflectiveOperationException;
    }

    static final class Spot {
        final long key;
        final int at;
        final Object seed;

        Spot(long key, int at, Object seed) {
            this.key = key;
            this.at = at;
            this.seed = seed;
        }
    }

    static final class AutoFarm extends Farmer {
        volatile int speed = 2;
        volatile boolean replant = true;
        final List<Spot> plant = new ArrayList<>();

        AutoFarm() {
            super("autofarm", "Auto farm");
            num("m_autofarm_speed", v -> speed = DigsBuild.clamp(v, 1, 4));
            opt("m_autofarm_replant", v -> replant = v);
        }

        @Override
        void on() throws Exception {
            super.on();
            plant.clear();
        }

        @Override
        void off() throws Exception {
            DigsWork.abort(this);
            plant.clear();
        }

        @Override
        void tick() throws Exception {
            Object p = DigsKit.player();
            if (p != null && DigsKit.attackHeld()) DigsWork.drop(this);
            if (!ready(p)) return;
            Object game = DigsKit.game(), level = DigsKit.level();
            if (DigsWork.mining(this)) {
                long k = DigsWork.target();
                int x = DigsKit.keyX(k), y = DigsKit.keyY(k), z = DigsKit.keyZ(k);
                double[] e = DigsKit.eye(p);
                if (DigsFarm.ripe(level, DigsKit.stateAt(level, x, y, z), x, y, z) == BREAK && DigsKit.toCell(e[0], e[1], e[2], x, y, z) <= DigsKit.reach(p))
                    DigsWork.mine(this, p, game, x, y, z, DigsKit.dir(DigsKit.face(e[0], e[1], e[2], x, y, z)));
                else DigsWork.abort(this);
                return;
            }
            int done = 0;
            if (replant) done = replant(p, level);
            else plant.clear();
            for (int i = done; i < speed; i++) {
                int what = next(p, 400, DigsFarm::ripe);
                if (what == NOTHING) break;
                int x = DigsKit.keyX(found), y = DigsKit.keyY(found), z = DigsKit.keyZ(found);
                if (what == PICK) {
                    useOn(p, DigsKit.selected(p), x, y, z);
                    continue;
                }
                Object block = DigsKit.block(DigsKit.stateAt(level, x, y, z));
                double[] e = DigsKit.eye(p);
                int r = DigsWork.mine(this, p, game, x, y, z, DigsKit.dir(DigsKit.face(e[0], e[1], e[2], x, y, z)));
                if (r == DigsWork.WORK || r == DigsWork.WAIT) break;
                if (r == DigsWork.DONE && replant && replants(block) && plant.size() < 64) plant.add(new Spot(found, Mods.ticks, DigsKit.AS_ITEM.call(block)));
            }
        }

        private int replant(Object p, Object level) throws ReflectiveOperationException {
            int done = 0;
            double reach = DigsKit.reach(p);
            double[] e = DigsKit.eye(p);
            for (Iterator<Spot> it = plant.iterator(); it.hasNext() && done < speed;) {
                Spot w = it.next();
                int x = DigsKit.keyX(w.key), y = DigsKit.keyY(w.key), z = DigsKit.keyZ(w.key);
                if (Mods.ticks - w.at > 200 || !DigsKit.air(DigsKit.stateAt(level, x, y, z))) {
                    it.remove();
                    continue;
                }
                Object ground = DigsKit.block(DigsKit.stateAt(level, x, y - 1, z));
                if (ground != FARMLAND.get() && ground != SOUL_SAND.get()) {
                    it.remove();
                    continue;
                }
                if (DigsKit.toCell(e[0], e[1], e[2], x, y - 1, z) > reach) continue;
                it.remove();
                int slot = DigsKit.findSlot(p, w.seed);
                if (slot < 0) {
                    shown = "No seeds in your hotbar to replant";
                    continue;
                }
                shown = null;
                DigsWork.useSlot(p, DigsKit.game(), slot, x, y - 1, z, 1, x + 0.5, y, z + 0.5);
                done++;
            }
            return done;
        }
    }

    static final class BoneMealAura extends Farmer {
        volatile boolean crops = true, saplings = true, other;
        volatile double speed = 4;
        double credit;

        BoneMealAura() {
            super("bonemealaura", "Bone meal aura");
            opt("m_bonemeal_crops", v -> crops = v);
            opt("m_bonemeal_saplings", v -> saplings = v);
            opt("m_bonemeal_other", v -> other = v);
            num("m_bonemeal_speed", v -> speed = Math.max(1, Math.min(10, v)));
        }

        int kind(Object level, Object st, int x, int y, int z) throws ReflectiveOperationException {
            if (DigsKit.air(st)) return NOTHING;
            Object b = DigsKit.block(st);
            if (!MEAL_K.has(b)) return NOTHING;
            boolean crop = CROP_K.has(b) || STEM_K.has(b) || b == COCOA.get() || b == BERRIES.get();
            String id = DigsKit.path(DigsKit.id(b));
            boolean sap = SAPLING_K.has(b) || id.endsWith("azalea") || id.endsWith("_fungus");
            if (crop ? !crops : sap ? !saplings : !other) return NOTHING;
            return MEAL_OK.is(b, level, DigsKit.pos(x, y, z), st) ? BREAK : NOTHING;
        }

        @Override
        void tick() throws Exception {
            Object p = DigsKit.player();
            if (!ready(p)) return;
            credit = Math.min(1.0, credit + speed / 20.0);
            if (credit < 1.0) return;
            int slot = DigsKit.findSlot(p, BONE_MEAL.get());
            shown = slot < 0 ? "No bone meal in your hotbar" : null;
            if (slot < 0) return;
            if (next(p, 300, this::kind) == NOTHING) return;
            useOn(p, slot, DigsKit.keyX(found), DigsKit.keyY(found), DigsKit.keyZ(found));
            credit -= 1.0;
        }
    }

    static final class TillAura extends Farmer {
        volatile int speed = 2;

        TillAura() {
            super("tillaura", "Till aura");
            num("m_tillaura_speed", v -> speed = DigsBuild.clamp(v, 1, 4));
        }

        static int tillable(Object level, Object st, int x, int y, int z) throws ReflectiveOperationException {
            if (DigsKit.air(st)) return NOTHING;
            Object b = DigsKit.block(st);
            if (b != GRASS.get() && b != DIRT.get() && b != PATH.get()) return NOTHING;
            return DigsKit.air(DigsKit.stateAt(level, x, y + 1, z)) ? BREAK : NOTHING;
        }

        @Override
        void tick() throws Exception {
            Object p = DigsKit.player();
            if (!ready(p)) return;
            int slot = hoeSlot(p);
            shown = slot < 0 ? "No hoe in your hotbar" : null;
            if (slot < 0) return;
            for (int i = 0; i < speed; i++) {
                if (next(p, 300, TillAura::tillable) == NOTHING) return;
                int x = DigsKit.keyX(found), y = DigsKit.keyY(found), z = DigsKit.keyZ(found);
                DigsWork.useSlot(p, DigsKit.game(), slot, x, y, z, 1, x + 0.5, y + 1, z + 0.5);
            }
        }
    }

    static final class TreeBot extends Mod {
        static final long NONE = Long.MIN_VALUE;
        volatile int range = 16;
        final Set<Long> skip = new HashSet<>();
        long tree = NONE, best = NONE;
        double bestDist;
        int scanAt, lastGood, fails, ox, oy, oz;
        double near;
        volatile boolean walking;
        volatile double goX, goZ;
        volatile String shown;
        Object who;

        TreeBot() {
            super("treebot", "Tree bot");
            steers = true;
            num("m_treebot_range", v -> range = DigsBuild.clamp(v, 8, 32));
        }

        @Override
        String text() {
            return shown;
        }

        @Override
        void on() throws Exception {
            skip.clear();
            tree = NONE;
            best = NONE;
            scanAt = 0;
            fails = 0;
            walking = false;
            shown = "Looking for trees";
            who = DigsKit.player();
        }

        @Override
        void off() throws Exception {
            DigsWork.abort(this);
            walking = false;
            shown = null;
            who = null;
        }

        private void drop(boolean failed) throws ReflectiveOperationException {
            if (tree != NONE) skip.add(tree);
            tree = NONE;
            walking = false;
            DigsWork.abort(this);
            if (failed && ++fails >= 3) stop(name + " stopped: it got stuck three times");
        }

        @Override
        void tick() throws Exception {
            Object p = DigsKit.player();
            walking = false;
            if (p == null) return;
            if (p != who) {
                stop(name + " stopped: you died or changed worlds");
                return;
            }
            if (DigsKit.attackHeld()) {
                DigsWork.drop(this);
                return;
            }
            if (DigsKit.busy(p)) return;
            if (DigsKit.IN_LAVA.is(p)) {
                stop(name + " stopped: you are in lava");
                return;
            }
            if (!DigsKit.mayBuild(p)) {
                shown = "You cannot break blocks here";
                return;
            }
            Object level = DigsKit.level();
            if (tree == NONE) {
                find(p, level);
                return;
            }
            int tx = DigsKit.keyX(tree), ty = DigsKit.keyY(tree), tz = DigsKit.keyZ(tree);
            int low = Integer.MIN_VALUE;
            for (int y = ty; y <= ty + 16; y++)
                if (DigsKit.tagged(DigsKit.stateAt(level, tx, y, tz), DigsKit.LOGS)) {
                    low = y;
                    break;
                }
            if (low == Integer.MIN_VALUE) {
                fails = 0;
                drop(false);
                shown = "Looking for the next tree";
                return;
            }
            double[] eye = DigsKit.eye(p), box = DigsKit.box(p);
            double reach = DigsKit.reach(p);
            double px = DigsKit.GX.num(p), pz = DigsKit.GZ.num(p);
            double dx = tx + 0.5 - px, dz = tz + 0.5 - pz, flat = Math.sqrt(dx * dx + dz * dz);
            if (DigsKit.toCell(eye[0], eye[1], eye[2], tx, low, tz) <= reach && !DigsKit.under(box, tx, low, tz)) {
                shown = "Chopping";
                int r = DigsWork.mine(this, p, DigsKit.game(), tx, low, tz, DigsKit.dir(DigsKit.face(eye[0], eye[1], eye[2], tx, low, tz)));
                if (r != DigsWork.WAIT) lastGood = Mods.ticks;
                return;
            }
            if (DigsWork.mining(this)) DigsWork.abort(this);
            boolean inside = DigsMine.floor(px) == tx && DigsMine.floor(pz) == tz;
            if (inside) {
                fails = 0;
                drop(false);
                shown = "Too tall, moving on";
                return;
            }
            boolean trunkOpen = low >= ty + 2 && DigsKit.air(DigsKit.stateAt(level, tx, ty, tz)) && DigsKit.air(DigsKit.stateAt(level, tx, ty + 1, tz));
            if (flat < 1.6 && !trunkOpen) {
                drop(true);
                return;
            }
            if (!safeAhead(p, level, dx, dz)) {
                drop(true);
                shown = "Path not safe, trying another tree";
                return;
            }
            if (flat < near - 0.3) {
                near = flat;
                lastGood = Mods.ticks;
            }
            if (Mods.ticks - lastGood > 160) {
                drop(true);
                return;
            }
            goX = tx + 0.5;
            goZ = tz + 0.5;
            walking = true;
            shown = "Walking to a tree";
        }

        private boolean safeAhead(Object p, Object level, double dx, double dz) throws ReflectiveOperationException {
            double len = Math.sqrt(dx * dx + dz * dz);
            if (len < 1e-4) return true;
            double ax = DigsKit.GX.num(p) + dx / len * 0.8, az = DigsKit.GZ.num(p) + dz / len * 0.8;
            int x = DigsMine.floor(ax), z = DigsMine.floor(az), y = DigsMine.floor(DigsKit.GY.num(p) + 0.001);
            Object lava = LAVA.get();
            for (int dy = -3; dy <= 1; dy++)
                if (DigsKit.block(DigsKit.stateAt(level, x, y + dy, z)) == lava) return false;
            for (int dy = 1; dy <= 3; dy++)
                if (!DigsKit.replaceable(DigsKit.stateAt(level, x, y - dy, z))) return true;
            return false;
        }

        private void find(Object p, Object level) throws ReflectiveOperationException {
            int r = range, side = 2 * r + 1, total = side * side * 9;
            int bx = DigsMine.floor(DigsKit.GX.num(p)), by = DigsMine.floor(DigsKit.GY.num(p) + 0.001), bz = DigsMine.floor(DigsKit.GZ.num(p));
            if (scanAt == 0) {
                best = NONE;
                bestDist = Double.MAX_VALUE;
                ox = bx;
                oy = by;
                oz = bz;
            }
            for (int b = 0; b < 1500 && scanAt < total; b++, scanAt++) {
                int i = scanAt;
                int x = ox - r + i % side, z = oz - r + (i / side) % side, y = oy - 4 + i / (side * side);
                if (!DigsKit.tagged(DigsKit.stateAt(level, x, y, z), DigsKit.LOGS)) continue;
                if (!DigsKit.tagged(DigsKit.stateAt(level, x, y - 1, z), DigsKit.DIRT_TAG)) continue;
                long k = DigsKit.key(x, y, z);
                if (skip.contains(k)) continue;
                double d = (x + 0.5 - DigsKit.GX.num(p)) * (x + 0.5 - DigsKit.GX.num(p)) + (z + 0.5 - DigsKit.GZ.num(p)) * (z + 0.5 - DigsKit.GZ.num(p));
                if (d >= bestDist || !leafy(level, x, y, z)) continue;
                bestDist = d;
                best = k;
            }
            if (scanAt < total) return;
            scanAt = 0;
            if (best == NONE) {
                shown = "No trees within " + r + " blocks";
                return;
            }
            tree = best;
            near = Double.MAX_VALUE;
            lastGood = Mods.ticks;
            shown = "Walking to a tree";
        }

        private static boolean leafy(Object level, int x, int y, int z) throws ReflectiveOperationException {
            int top = y;
            while (top < y + 24 && DigsKit.tagged(DigsKit.stateAt(level, x, top + 1, z), DigsKit.LOGS)) top++;
            for (int dy = -1; dy <= 2; dy++)
                for (int dx = -1; dx <= 1; dx++)
                    for (int dz = -1; dz <= 1; dz++)
                        if (DigsKit.tagged(DigsKit.stateAt(level, x + dx, top + dy, z + dz), DigsKit.LEAVES)) return true;
            return false;
        }

        @Override
        void input(Object in) throws Exception {
            if (!walking) return;
            Object p = DigsKit.player();
            if (p == null || DigsKit.INPUT.of(p) != in) return;
            boolean jump = DigsKit.H_COLL.b(p) && DigsKit.ON_GROUND.is(p);
            DigsKit.walk(in, (float) DigsKit.YAW.num(p), goX - DigsKit.GX.num(p), goZ - DigsKit.GZ.num(p), jump);
        }
    }
}
