package fathom.mc;

import java.util.ArrayList;
import java.util.HashMap;
import java.util.Iterator;
import java.util.List;
import java.util.Map;

final class DigsWork {
    static final int FAIL = -1, WORK = 0, DONE = 1, WAIT = 2;
    static volatile boolean ours;
    static volatile float finish = 1f;
    static volatile boolean noDelay;
    static int usedTick = -1;

    private static Mod owner;
    private static boolean active;
    private static Object bPos, bDir, bItem, bPlayer;
    private static long bKey;
    private static float bProgress, bTicks;
    private static final Map<Integer, int[]> SHELLS = new HashMap<>();

    private DigsWork() {
    }

    static boolean mining(Mod m) {
        return active && owner == m;
    }

    static boolean anyActive() {
        return active;
    }

    static boolean taken(Mod m) {
        return active && owner != null && owner != m && owner.live;
    }

    static long target() {
        return bKey;
    }

    static int mine(Mod m, Object p, Object game, int x, int y, int z, Object dir) throws ReflectiveOperationException {
        if (game == null || p == null) return FAIL;
        if (active && bPlayer != p) {
            active = false;
            owner = null;
        }
        if (taken(m)) return WAIT;
        long k = DigsKit.key(x, y, z);
        if (active && (owner != m || bKey != k)) abort(owner);
        if (!active) {
            if (DigsKit.D_ACTIVE.b(game)) return WAIT;
            boolean creative = DigsKit.creative(p);
            int delay = DigsKit.D_DELAY.i(game);
            if (!creative && delay > 0) {
                if (noDelay) DigsKit.D_DELAY.set(game, 0);
                else {
                    DigsKit.D_DELAY.set(game, delay - 1);
                    return WAIT;
                }
            }
            Object pos = DigsKit.pos(x, y, z);
            boolean ok;
            DigsKit.SYNC_SLOT.call(game);
            ours = true;
            try {
                ok = DigsKit.START.is(game, pos, dir);
            } finally {
                ours = false;
            }
            if (!ok) return FAIL;
            DigsKit.swing(p);
            if (DigsKit.D_ACTIVE.b(game)) {
                Object at = DigsKit.D_POS.of(game);
                int[] a = at == null ? null : DigsKit.xyz(at);
                if (a != null && a[0] == x && a[1] == y && a[2] == z) {
                    owner = m;
                    active = true;
                    bPlayer = p;
                    bPos = pos;
                    bDir = dir;
                    bKey = k;
                    save(game);
                    return WORK;
                }
                DigsKit.D_ACTIVE.set(game, false);
            }
            return DONE;
        }
        restore(game);
        boolean going;
        ours = true;
        try {
            going = DigsKit.CONTINUE.is(game, bPos, bDir);
        } finally {
            ours = false;
        }
        if (going) DigsKit.swing(p);
        if (DigsKit.D_ACTIVE.b(game)) {
            Object at = DigsKit.D_POS.of(game);
            int[] a = at == null ? null : DigsKit.xyz(at);
            if (a != null && a[0] == x && a[1] == y && a[2] == z) {
                save(game);
                return WORK;
            }
            DigsKit.D_ACTIVE.set(game, false);
        }
        active = false;
        owner = null;
        return DONE;
    }

    private static void save(Object game) throws ReflectiveOperationException {
        bItem = DigsKit.D_ITEM.of(game);
        bProgress = DigsKit.D_PROGRESS.f(game);
        bTicks = DigsKit.D_TICKS.f(game);
        DigsKit.D_ACTIVE.set(game, false);
    }

    private static void restore(Object game) throws ReflectiveOperationException {
        float pr = bProgress, f = finish;
        if (f < 1f && pr >= f) pr = 1f;
        DigsKit.D_POS.set(game, bPos);
        DigsKit.D_ITEM.set(game, bItem);
        DigsKit.D_PROGRESS.set(game, pr);
        DigsKit.D_TICKS.set(game, bTicks);
        DigsKit.D_ACTIVE.set(game, true);
    }

    static float progress() {
        return active ? bProgress : 0f;
    }

    static void abort(Mod m) throws ReflectiveOperationException {
        if (!active || owner != m) return;
        active = false;
        owner = null;
        Object game = DigsKit.game(), p = DigsKit.player();
        if (game == null || p == null || p != bPlayer || DigsKit.D_ACTIVE.b(game)) return;
        restore(game);
        DigsKit.STOP.call(game);
    }

    static void drop(Mod m) {
        if (owner == m) {
            active = false;
            owner = null;
        }
    }

    static boolean instant(Object p, Object level, Object st, Object pos) throws ReflectiveOperationException {
        if (DigsKit.creative(p)) return true;
        return DigsKit.ST_PROGRESS.num(st, p, level, pos) >= 1.0;
    }

    static boolean breakable(Object p, Object level, Object st, Object pos, boolean creative) throws ReflectiveOperationException {
        if (DigsKit.air(st) || DigsKit.ST_LIQUID.is(st)) return false;
        if (DigsKit.ST_HARDNESS.num(st, level, pos) < 0) return false;
        return creative || DigsKit.ST_PROGRESS.num(st, p, level, pos) > 0;
    }

    static int[] shell(int r) {
        int[] o = SHELLS.get(r);
        if (o != null) return o;
        List<int[]> all = new ArrayList<>();
        double lim = (r + 0.5) * (r + 0.5);
        for (int dx = -r; dx <= r; dx++)
            for (int dy = -r; dy <= r; dy++)
                for (int dz = -r; dz <= r; dz++) {
                    double d = dx * dx + (dy - 1) * (dy - 1) + dz * dz;
                    if (dx * dx + dy * dy + dz * dz <= lim) all.add(new int[] {dx, dy, dz, (int) (d * 16)});
                }
        all.sort((a, b) -> Integer.compare(a[3], b[3]));
        o = new int[all.size()];
        for (int i = 0; i < o.length; i++) {
            int[] a = all.get(i);
            o[i] = (a[0] + 64) << 16 | (a[1] + 64) << 8 | (a[2] + 64);
        }
        SHELLS.put(r, o);
        return o;
    }

    static int ox(int packed) {
        return (packed >> 16 & 255) - 64;
    }

    static int oy(int packed) {
        return (packed >> 8 & 255) - 64;
    }

    static int oz(int packed) {
        return (packed & 255) - 64;
    }

    static final class Recent {
        private final Map<Long, Integer> at = new HashMap<>();
        private final int ticks;

        Recent(int ticks) {
            this.ticks = ticks;
        }

        boolean has(long k) {
            Integer t = at.get(k);
            return t != null && Mods.ticks - t < ticks;
        }

        void add(long k) {
            at.put(k, Mods.ticks);
            if (at.size() > 1024) {
                Iterator<Map.Entry<Long, Integer>> it = at.entrySet().iterator();
                while (it.hasNext())
                    if (Mods.ticks - it.next().getValue() >= ticks) it.remove();
            }
        }

        void clear() {
            at.clear();
        }
    }

    static boolean usedThisTick() {
        return usedTick == Mods.ticks;
    }

    static boolean useWanted() throws ReflectiveOperationException {
        Object k = DigsKit.key(DigsKit.KEY_USE);
        if (k == null) return false;
        if (DigsKit.KEY_COUNT.i(k) > 0) return true;
        return DigsKit.KEY_DOWN.is(k) && DigsKit.RIGHT_DELAY.i(Tools.mc) <= 1;
    }

    static void takeUse() throws ReflectiveOperationException {
        Object k = DigsKit.key(DigsKit.KEY_USE);
        int n = 0;
        while (k != null && n < 64 && DigsKit.KEY_CLICK.is(k)) n++;
        DigsKit.RIGHT_DELAY.set(Tools.mc, 4);
        usedTick = Mods.ticks;
    }

    static boolean use(Object p, Object game, int x, int y, int z, int face, double hx, double hy, double hz) throws ReflectiveOperationException {
        Object hit = DigsKit.HIT_NEW.make(DigsKit.vec(hx, hy, hz), DigsKit.dir(face), DigsKit.pos(x, y, z), false);
        Object r;
        ours = true;
        try {
            r = DigsKit.USE_ON.call(game, p, DigsKit.MAIN_HAND.get(), hit);
        } finally {
            ours = false;
        }
        boolean ok = r != null && DigsKit.CONSUMES.is(r);
        if (ok) DigsKit.swing(p);
        return ok;
    }

    static boolean useHit(Object p, Object game, Object hit) throws ReflectiveOperationException {
        Object r;
        ours = true;
        try {
            r = DigsKit.USE_ON.call(game, p, DigsKit.MAIN_HAND.get(), hit);
        } finally {
            ours = false;
        }
        boolean ok = r != null && DigsKit.CONSUMES.is(r);
        if (ok) DigsKit.swing(p);
        return ok;
    }

    static int support(Object level, int x, int y, int z, double[] eye, double reach) throws ReflectiveOperationException {
        int[] order = {0, 2, 3, 4, 5, 1};
        for (int i : order) {
            int[] s = DigsKit.STEP[i];
            int nx = x + s[0], ny = y + s[1], nz = z + s[2];
            Object ns = DigsKit.stateAt(level, nx, ny, nz);
            if (DigsKit.replaceable(ns) || DigsKit.usable(ns)) continue;
            double hx = x + 0.5 + s[0] * 0.5, hy = y + 0.5 + s[1] * 0.5, hz = z + 0.5 + s[2] * 0.5;
            double dx = hx - eye[0], dy = hy - eye[1], dz = hz - eye[2];
            if (dx * dx + dy * dy + dz * dz > reach * reach) continue;
            return i;
        }
        return -1;
    }

    static int place(Object p, Object game, Object level, int x, int y, int z, int slot, double[] eye, double reach, double[] me)
            throws ReflectiveOperationException {
        if (slot < 0) return FAIL;
        if (me != null && DigsKit.inside(me, x, y, z)) return FAIL;
        if (!DigsKit.replaceable(DigsKit.stateAt(level, x, y, z))) return DONE;
        int side = support(level, x, y, z, eye, reach);
        if (side < 0) return WAIT;
        int[] s = DigsKit.STEP[side];
        boolean ok = useSlot(p, game, slot, x + s[0], y + s[1], z + s[2], side ^ 1, x + 0.5 + s[0] * 0.5, y + 0.5 + s[1] * 0.5,
                z + 0.5 + s[2] * 0.5);
        return ok ? DONE : FAIL;
    }

    static boolean useSlot(Object p, Object game, int slot, int x, int y, int z, int face, double hx, double hy, double hz)
            throws ReflectiveOperationException {
        int was = DigsKit.selected(p);
        DigsKit.select(p, slot);
        try {
            return use(p, game, x, y, z, face, hx, hy, hz);
        } finally {
            DigsKit.select(p, was);
        }
    }
}
