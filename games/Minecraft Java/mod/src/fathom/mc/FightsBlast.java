package fathom.mc;

import java.lang.reflect.Method;
import java.util.HashMap;
import java.util.Iterator;
import java.util.List;
import java.util.Map;

final class FightsBlast {
    static Object CRYSTAL_ITEM, ANCHOR_ITEM, GLOWSTONE, OBSIDIAN, BEDROCK, ANCHOR_BLOCK, CHARGE, NETHER;
    static Method getValue, dimension, shifting;
    private static boolean loaded;

    private FightsBlast() {
    }

    static void add() {
        Mods.add(new CrystalAura());
        Mods.add(new AnchorAura());
    }

    static void load() throws ReflectiveOperationException {
        FightsKit.load();
        if (loaded) return;
        CRYSTAL_ITEM = R.sget("net.minecraft.world.item.Items", "END_CRYSTAL");
        ANCHOR_ITEM = R.sget("net.minecraft.world.item.Items", "RESPAWN_ANCHOR");
        GLOWSTONE = R.sget("net.minecraft.world.item.Items", "GLOWSTONE");
        OBSIDIAN = R.sget("net.minecraft.world.level.block.Blocks", "OBSIDIAN");
        BEDROCK = R.sget("net.minecraft.world.level.block.Blocks", "BEDROCK");
        ANCHOR_BLOCK = R.sget("net.minecraft.world.level.block.Blocks", "RESPAWN_ANCHOR");
        CHARGE = R.sget("net.minecraft.world.level.block.RespawnAnchorBlock", "CHARGE");
        NETHER = R.sget("net.minecraft.world.level.Level", "NETHER");
        getValue = R.method(R.need("net.minecraft.world.level.block.state.StateHolder"), "getValue",
                R.need("net.minecraft.world.level.block.state.properties.Property"));
        dimension = R.method(R.need("net.minecraft.world.level.Level"), "dimension");
        shifting = R.method(FightsKit.entity, "isShiftKeyDown");
        loaded = true;
    }

    static long key(int x, int y, int z) {
        return ((long) x & 0x3FFFFFFL) << 38 | ((long) z & 0x3FFFFFFL) << 12 | (y & 0xFFFL);
    }

    static double dist(double ax, double ay, double az, double bx, double by, double bz) {
        double dx = ax - bx, dy = ay - by, dz = az - bz;
        return Math.sqrt(dx * dx + dy * dy + dz * dz);
    }

    static double[][] spots(List<Object> targets) throws ReflectiveOperationException {
        double[][] s = new double[targets.size()][];
        for (int i = 0; i < s.length; i++) {
            double[] b = FightsKit.box(targets.get(i));
            s[i] = new double[] {(b[0] + b[3]) * 0.5, b[1], (b[2] + b[5]) * 0.5};
        }
        return s;
    }

    static double nearestTarget(double[][] spots, double x, double y, double z) {
        double best = Double.MAX_VALUE;
        for (double[] s : spots) best = Math.min(best, dist(x, y, z, s[0], s[1], s[2]));
        return best;
    }

    static boolean clearOfEntities(double x0, double y0, double z0, double x1, double y1, double z1) throws ReflectiveOperationException {
        Object b = FightsKit.make(FightsKit.aabb, x0, y0, z0, x1, y1, z1);
        List<?> found = (List<?>) FightsKit.call(FightsKit.entities, FightsKit.level(), null, b);
        return found.isEmpty();
    }

    static void use(Object p, Object hand, int bx, int by, int bz, double hx, double hy, double hz) throws ReflectiveOperationException {
        Object hit = FightsKit.make(FightsKit.blockHit, FightsKit.vec(hx, hy, hz), FightsKit.UP, FightsKit.pos(bx, by, bz), false);
        FightsKit.call(FightsKit.useOn, FightsKit.game(), p, hand, hit);
        FightsKit.call(FightsKit.swing, p, hand);
    }

    static void prune(Map<Long, Integer> m, int keep) {
        if (m.size() < 128) return;
        Iterator<Map.Entry<Long, Integer>> it = m.entrySet().iterator();
        while (it.hasNext())
            if (Mods.ticks - it.next().getValue() > keep) it.remove();
    }

    abstract static class Blast extends Mod {
        volatile boolean place = true;
        volatile double safe = 3.0;
        volatile int speed = 1;
        volatile String shown;

        Blast(String id, String name) {
            super(id, name);
        }

        @Override
        void on() throws Exception {
            load();
            shown = null;
        }

        @Override
        void off() {
            shown = null;
        }

        @Override
        String text() {
            return shown;
        }

        List<Object> targets(Object p) throws ReflectiveOperationException {
            List<Object> t = Fights.inReach(p, 10.0, 2);
            shown = t.isEmpty() ? null : "Target: " + FightsKit.label(t.get(0));
            return t;
        }

        boolean ok(Object p) throws ReflectiveOperationException {
            return Fights.free(p) && !FightsKit.is(shifting, p);
        }
    }

    static final class CrystalAura extends Blast {
        final Map<Integer, Integer> hitAt = new HashMap<>();
        int placedAt = -100;

        CrystalAura() {
            super("crystalaura", "Crystal aura");
            speed = 2;
            opt("m_crystal_place", v -> place = v);
            num("m_crystal_safe", v -> safe = Math.max(1.0, Math.min(5.0, v)));
            num("m_crystal_speed", v -> speed = (int) Math.round(Math.max(1, Math.min(4, v))));
        }

        @Override
        void on() throws Exception {
            super.on();
            hitAt.clear();
        }

        @Override
        void tick() throws Exception {
            Object p = FightsKit.me();
            if (p == null || !ok(p)) return;
            List<Object> targets = targets(p);
            if (targets.isEmpty()) return;
            double[][] spots = spots(targets);
            int budget = speed;
            double px = FightsKit.x(p), py = FightsKit.y(p), pz = FightsKit.z(p);
            double reach = FightsKit.num(FightsKit.entityReach, p);
            for (Object e : FightsKit.near(p, reach + 3)) {
                if (budget <= 0) break;
                if (!FightsKit.crystal.isInstance(e) || !FightsKit.is(FightsKit.alive, e)) continue;
                int id = R.i(FightsKit.call(FightsKit.getId, e));
                Integer at = hitAt.get(id);
                if (at != null && Mods.ticks - at < 6) continue;
                if (FightsKit.reachTo(p, e) > reach) continue;
                double cx = FightsKit.x(e), cy = FightsKit.y(e), cz = FightsKit.z(e);
                double self = dist(cx, cy, cz, px, py, pz);
                if (self < safe) continue;
                double toTarget = nearestTarget(spots, cx, cy, cz);
                if (toTarget > 6.0 || toTarget >= self) continue;
                FightsKit.hitNow(p, e);
                hitAt.put(id, Mods.ticks);
                budget--;
            }
            if (hitAt.size() > 64) hitAt.entrySet().removeIf(x -> Mods.ticks - x.getValue() > 40);
            if (place && budget > 0 && Mods.ticks - placedAt >= 2) placeOne(p, spots, px, py, pz, reach);
        }

        private void placeOne(Object p, double[][] spots, double px, double py, double pz, double reach) throws ReflectiveOperationException {
            Object hand;
            int s = -1;
            if (FightsKit.itemOf(FightsKit.call(FightsKit.offHand, p)) == CRYSTAL_ITEM) hand = FightsKit.OFF;
            else if (FightsKit.itemOf(FightsKit.call(FightsKit.mainHand, p)) == CRYSTAL_ITEM) hand = FightsKit.MAIN;
            else {
                s = FightsKit.findHotbar(p, CRYSTAL_ITEM);
                if (s < 0) {
                    shown = "No end crystals in your hotbar";
                    return;
                }
                hand = FightsKit.MAIN;
            }
            double ex = px, ey = FightsKit.eyeY(p), ez = pz;
            double blockReach = FightsKit.num(FightsKit.blockReach, p);
            int bestX = 0, bestY = 0, bestZ = 0;
            double best = Double.MAX_VALUE;
            for (double[] t : spots) {
                int tx = (int) Math.floor(t[0]), ty = (int) Math.floor(t[1]), tz = (int) Math.floor(t[2]);
                for (int dy = -2; dy <= -1; dy++)
                    for (int dx = -2; dx <= 2; dx++)
                        for (int dz = -2; dz <= 2; dz++) {
                            int bx = tx + dx, by = ty + dy, bz = tz + dz;
                            double cx = bx + 0.5, cy = by + 1.0, cz = bz + 0.5;
                            double self = dist(cx, cy, cz, px, py, pz);
                            if (self < safe) continue;
                            double toTarget = nearestTarget(spots, cx, cy, cz);
                            if (toTarget > 3.5 || toTarget >= self || toTarget >= best) continue;
                            if (dist(ex, ey, ez, cx, cy, cz) > blockReach) continue;
                            if (FightsKit.toBox(ex, ey, ez, new double[] {cx - 1, cy, cz - 1, cx + 1, cy + 2, cz + 1}) > reach) continue;
                            Object base = FightsKit.blockAt(bx, by, bz);
                            if (base != OBSIDIAN && base != BEDROCK) continue;
                            if (!FightsKit.airAt(bx, by + 1, bz)) continue;
                            if (!clearOfEntities(bx, by + 1, bz, bx + 1, by + 3, bz + 1)) continue;
                            best = toTarget;
                            bestX = bx;
                            bestY = by;
                            bestZ = bz;
                        }
            }
            if (best == Double.MAX_VALUE) return;
            int back = FightsKit.selected(p);
            if (s >= 0) FightsKit.select(p, s);
            placedAt = Mods.ticks;
            try {
                use(p, hand, bestX, bestY, bestZ, bestX + 0.5, bestY + 1.0, bestZ + 0.5);
            } finally {
                if (s >= 0) FightsKit.select(p, back);
            }
        }
    }

    static final class AnchorAura extends Blast {
        final Map<Long, Integer> usedAt = new HashMap<>();

        AnchorAura() {
            super("anchoraura", "Anchor aura");
            opt("m_anchor_place", v -> place = v);
            num("m_anchor_safe", v -> safe = Math.max(1.0, Math.min(5.0, v)));
            num("m_anchor_speed", v -> speed = (int) Math.round(Math.max(1, Math.min(3, v))));
        }

        @Override
        void on() throws Exception {
            super.on();
            usedAt.clear();
        }

        @Override
        void tick() throws Exception {
            Object p = FightsKit.me();
            if (p == null || !ok(p)) return;
            if (NETHER.equals(FightsKit.call(dimension, FightsKit.level()))) {
                shown = "Respawn anchors only blow up outside the Nether";
                return;
            }
            if (Mods.ticks % 2 != 0) return;
            List<Object> targets = targets(p);
            if (targets.isEmpty()) return;
            double[][] spots = spots(targets);
            prune(usedAt, 40);
            int budget = speed;
            double px = FightsKit.x(p), py = FightsKit.y(p), pz = FightsKit.z(p);
            double ex = px, ey = FightsKit.eyeY(p), ez = pz;
            double reach = FightsKit.num(FightsKit.blockReach, p);
            boolean found = false;
            for (double[] t : spots) {
                int tx = (int) Math.floor(t[0]), ty = (int) Math.floor(t[1]), tz = (int) Math.floor(t[2]);
                for (int dy = -1; dy <= 2 && budget > 0; dy++)
                    for (int dx = -2; dx <= 2 && budget > 0; dx++)
                        for (int dz = -2; dz <= 2 && budget > 0; dz++) {
                            int ax = tx + dx, ay = ty + dy, az = tz + dz;
                            double cx = ax + 0.5, cy = ay + 0.5, cz = az + 0.5;
                            double self = dist(cx, cy, cz, px, py, pz);
                            if (self < safe || dist(ex, ey, ez, cx, cy, cz) > reach) continue;
                            double toTarget = nearestTarget(spots, cx, cy, cz);
                            if (toTarget > 5.0 || toTarget >= self) continue;
                            Object st = FightsKit.call(FightsKit.state, FightsKit.level(), FightsKit.pos(ax, ay, az));
                            if (FightsKit.call(FightsKit.block, st) != ANCHOR_BLOCK) continue;
                            found = true;
                            long k = key(ax, ay, az);
                            Integer at = usedAt.get(k);
                            if (at != null && Mods.ticks - at < 4) continue;
                            int charge = R.i(FightsKit.call(getValue, st, CHARGE));
                            if (act(p, charge == 0, ax, ay, az)) {
                                usedAt.put(k, Mods.ticks);
                                budget--;
                            }
                        }
            }
            if (!found && place && budget > 0) placeOne(p, spots, px, py, pz, ex, ey, ez, reach);
        }

        private boolean act(Object p, boolean charge, int ax, int ay, int az) throws ReflectiveOperationException {
            int now = FightsKit.selected(p);
            int use = -1;
            if (charge) {
                use = FightsKit.findHotbar(p, GLOWSTONE);
                if (use < 0) {
                    shown = "No glowstone in your hotbar";
                    return false;
                }
            } else {
                if (FightsKit.itemOf(FightsKit.slot(p, now)) != GLOWSTONE) use = now;
                for (int i = 0; i < 9 && use < 0; i++)
                    if (FightsKit.itemOf(FightsKit.slot(p, i)) != GLOWSTONE) use = i;
                if (use < 0) return false;
            }
            FightsKit.select(p, use);
            try {
                use(p, FightsKit.MAIN, ax, ay, az, ax + 0.5, ay + 1.0, az + 0.5);
            } finally {
                FightsKit.select(p, now);
            }
            return true;
        }

        private void placeOne(Object p, double[][] spots, double px, double py, double pz, double ex, double ey, double ez, double reach)
                throws ReflectiveOperationException {
            int s = FightsKit.findHotbar(p, ANCHOR_ITEM);
            if (s < 0) {
                shown = "No respawn anchors in your hotbar";
                return;
            }
            int bestX = 0, bestY = 0, bestZ = 0;
            double best = Double.MAX_VALUE;
            for (double[] t : spots) {
                int tx = (int) Math.floor(t[0]), ty = (int) Math.floor(t[1]), tz = (int) Math.floor(t[2]);
                for (int dy = 0; dy <= 1; dy++)
                    for (int dx = -2; dx <= 2; dx++)
                        for (int dz = -2; dz <= 2; dz++) {
                            int ax = tx + dx, ay = ty + dy, az = tz + dz;
                            double cx = ax + 0.5, cy = ay + 0.5, cz = az + 0.5;
                            double self = dist(cx, cy, cz, px, py, pz);
                            if (self < safe || dist(ex, ey, ez, cx, ay, cz) > reach) continue;
                            double toTarget = nearestTarget(spots, cx, cy, cz);
                            if (toTarget > 3.5 || toTarget >= self || toTarget >= best) continue;
                            if (!FightsKit.airAt(ax, ay, az) || FightsKit.airAt(ax, ay - 1, az)) continue;
                            if (!clearOfEntities(ax, ay, az, ax + 1, ay + 1, az + 1)) continue;
                            best = toTarget;
                            bestX = ax;
                            bestY = ay;
                            bestZ = az;
                        }
            }
            if (best == Double.MAX_VALUE) return;
            int now = FightsKit.selected(p);
            FightsKit.select(p, s);
            usedAt.put(key(bestX, bestY, bestZ), Mods.ticks);
            try {
                use(p, FightsKit.MAIN, bestX, bestY - 1, bestZ, bestX + 0.5, bestY, bestZ + 0.5);
            } finally {
                FightsKit.select(p, now);
            }
        }
    }
}
