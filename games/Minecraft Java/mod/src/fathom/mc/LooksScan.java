package fathom.mc;

import java.lang.invoke.MethodHandle;
import java.lang.invoke.MethodHandles;
import java.lang.invoke.MethodType;
import java.lang.reflect.Method;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.HashMap;
import java.util.IdentityHashMap;
import java.util.Iterator;
import java.util.List;
import java.util.Map;
import java.util.function.Predicate;

final class LooksScan {
    static final class Hit {
        final long[] pos;
        final byte[] code;
        final int score, count;
        final long ySum;

        Hit(long[] pos, byte[] code, int score, int count, long ySum) {
            this.pos = pos;
            this.code = code;
            this.score = score;
            this.count = count;
            this.ySum = ySum;
        }
    }

    private static Method getChunk, getSections, maybeHas, minSection;
    private static Object full;
    private static MethodHandle get;

    private final long budget;
    private final int rest;
    final Map<Long, Hit> hits = new HashMap<>();
    private IdentityHashMap<Object, Integer> codes = new IdentityHashMap<>();
    private int[] weights = new int[0];
    private Predicate<Object> test = s -> false;
    private int cap;
    private int radius = -1;
    private int[][] order = new int[0][];
    private int next, centerX, centerZ, yLow, yHigh;
    private long passTick = Long.MIN_VALUE / 2, ticks;
    private boolean passing;
    private Object level;
    private long[] scratchPos = new long[64];
    private byte[] scratchCode = new byte[64];
    private Object[] work;
    private int workX, workZ, workSec, workMin, workN, workScore, workCount;
    private long workYSum;
    private long[] heapKey = new long[0], heapPos = new long[0];
    boolean changed;
    int passes;

    LooksScan(long budget, int rest) {
        this.budget = budget;
        this.rest = rest;
    }

    static void load() throws ReflectiveOperationException {
        if (get != null) return;
        Class<?> cache = R.need("net.minecraft.client.multiplayer.ClientChunkCache");
        Class<?> status = R.need("net.minecraft.world.level.chunk.status.ChunkStatus");
        Class<?> chunk = R.need("net.minecraft.world.level.chunk.ChunkAccess");
        Class<?> sec = R.need("net.minecraft.world.level.chunk.LevelChunkSection");
        getChunk = R.method(cache, "getChunk", int.class, int.class, status, boolean.class);
        full = R.sget("net.minecraft.world.level.chunk.status.ChunkStatus", "FULL");
        getSections = R.method(chunk, "getSections");
        maybeHas = R.method(sec, "maybeHas", Predicate.class);
        minSection = R.method(R.need("net.minecraft.world.level.LevelHeightAccessor"), "getMinSectionY");
        Method m = sec.getMethod("getBlockState", int.class, int.class, int.class);
        get = MethodHandles.lookup().unreflect(m).asType(MethodType.methodType(Object.class, Object.class, int.class, int.class, int.class));
    }

    static Object chunk(Object lvl, int x, int z) throws ReflectiveOperationException {
        Object cache = LooksKit.call(LooksKit.chunkSource, lvl);
        return R.unwrap(() -> getChunk.invoke(cache, x, z, full, Boolean.FALSE));
    }

    void use(IdentityHashMap<Object, Integer> want, int[] weight, int perChunk) {
        codes = want;
        weights = weight;
        cap = perChunk;
        IdentityHashMap<Object, Integer> w = want;
        test = s -> w.containsKey(s);
        clear();
    }

    void clear() {
        hits.clear();
        passing = false;
        work = null;
        passTick = Long.MIN_VALUE / 2;
        changed = true;
    }

    void reset() {
        clear();
        level = null;
    }

    static long pack(int x, int y, int z) {
        return ((long) x << 38) | (((long) z & 0x3FFFFFFL) << 12) | (y & 0xFFFL);
    }

    static int px(long p) {
        return (int) (p >> 38);
    }

    static int py(long p) {
        return (int) (p << 52 >> 52);
    }

    static int pz(long p) {
        return (int) (p << 26 >> 38);
    }

    static long key(int x, int z) {
        return ((long) x << 32) ^ (z & 0xFFFFFFFFL);
    }

    private void order(int r) {
        List<int[]> list = new ArrayList<>();
        for (int x = -r; x <= r; x++)
            for (int z = -r; z <= r; z++) list.add(new int[] {x, z});
        list.sort((a, b) -> Integer.compare(a[0] * a[0] + a[1] * a[1], b[0] * b[0] + b[1] * b[1]));
        order = list.toArray(new int[0][]);
        radius = r;
    }

    void tick(Object lvl, int bx, int by, int bz, int r, int low, int high) throws ReflectiveOperationException {
        ticks++;
        if (lvl == null || get == null) return;
        if (lvl != level) {
            clear();
            level = lvl;
        }
        if (radius != r) {
            order(r);
            passing = false;
            work = null;
        }
        int cx = bx >> 4, cz = bz >> 4;
        if (!passing && (cx != centerX || cz != centerZ || ticks - passTick >= rest)) {
            centerX = cx;
            centerZ = cz;
            yLow = low;
            yHigh = high;
            next = 0;
            work = null;
            passing = true;
            passTick = ticks;
        }
        if (!passing) return;
        Object cache = LooksKit.call(LooksKit.chunkSource, lvl);
        int minSec = R.i(R.unwrap(() -> minSection.invoke(lvl)));
        long until = System.nanoTime() + budget;
        while (System.nanoTime() < until) {
            if (work == null) {
                if (next >= order.length) break;
                int[] o = order[next++];
                begin(cache, centerX + o[0], centerZ + o[1], minSec);
            } else if (step(until)) {
                finish();
            }
        }
        if (work == null && next >= order.length) {
            passing = false;
            passes++;
            prune();
        }
    }

    private void prune() {
        int r = radius + 1;
        Iterator<Map.Entry<Long, Hit>> it = hits.entrySet().iterator();
        while (it.hasNext()) {
            long k = it.next().getKey();
            int x = (int) (k >> 32), z = (int) k;
            if (Math.abs(x - centerX) > r || Math.abs(z - centerZ) > r) {
                it.remove();
                changed = true;
            }
        }
    }

    private void begin(Object cache, int x, int z, int minSec) throws ReflectiveOperationException {
        Object chunk = R.unwrap(() -> getChunk.invoke(cache, x, z, full, Boolean.FALSE));
        if (chunk == null) {
            if (hits.remove(key(x, z)) != null) changed = true;
            return;
        }
        start((Object[]) R.unwrap(() -> getSections.invoke(chunk)), x, z, minSec);
    }

    private void start(Object[] secs, int x, int z, int minSec) {
        work = secs;
        workX = x;
        workZ = z;
        workMin = minSec;
        workSec = 0;
        workN = 0;
        workScore = 0;
        workCount = 0;
        workYSum = 0;
    }

    private boolean step(long until) throws ReflectiveOperationException {
        Object[] secs = work;
        while (workSec < secs.length) {
            section(secs[workSec], (workMin + workSec) << 4);
            workSec++;
            if (System.nanoTime() >= until) break;
        }
        return workSec >= secs.length;
    }

    private void section(Object sec, int base) throws ReflectiveOperationException {
        if (sec == null || base + 15 < yLow || base > yHigh) return;
        Predicate<Object> p = test;
        if (!R.b(R.unwrap(() -> maybeHas.invoke(sec, p)))) return;
        IdentityHashMap<Object, Integer> w = codes;
        int[] wt = weights;
        MethodHandle h = get;
        int n = workN, score = workScore, count = workCount, max = cap;
        long ySum = workYSum;
        int bx = workX << 4, bz = workZ << 4;
        int from = Math.max(0, yLow - base), to = Math.min(15, yHigh - base);
        for (int ly = from; ly <= to; ly++)
            for (int lz = 0; lz < 16; lz++)
                for (int lx = 0; lx < 16; lx++) {
                    Object st;
                    try {
                        st = (Object) h.invokeExact(sec, lx, ly, lz);
                    } catch (Throwable t) {
                        throw new ReflectiveOperationException(t);
                    }
                    Integer c = w.get(st);
                    if (c == null) continue;
                    int code = c;
                    count++;
                    score += code < wt.length ? wt[code] : 1;
                    ySum += base + ly;
                    if (n < max) {
                        if (n >= scratchPos.length) {
                            scratchPos = Arrays.copyOf(scratchPos, n * 2);
                            scratchCode = Arrays.copyOf(scratchCode, n * 2);
                        }
                        scratchPos[n] = pack(bx + lx, base + ly, bz + lz);
                        scratchCode[n] = (byte) code;
                        n++;
                    }
                }
        workN = n;
        workScore = score;
        workCount = count;
        workYSum = ySum;
    }

    private void finish() {
        long k = key(workX, workZ);
        int n = workN, count = workCount, score = workScore;
        work = null;
        Hit old = hits.get(k);
        if (count == 0) {
            if (old != null) {
                hits.remove(k);
                changed = true;
            }
            return;
        }
        if (old != null && old.count == count && old.score == score && old.pos.length == n && Arrays.equals(old.pos, 0, n, scratchPos, 0, n)) return;
        hits.put(k, new Hit(Arrays.copyOf(scratchPos, n), Arrays.copyOf(scratchCode, n), score, count, workYSum));
        changed = true;
    }

    long[] pick(int bx, int by, int bz, double maxDist, int most) {
        if (most <= 0) return new long[0];
        if (heapKey.length < most) {
            heapKey = new long[most];
            heapPos = new long[most];
        }
        long[] hk = heapKey, hp = heapPos;
        int n = 0;
        double m2 = maxDist * maxDist;
        for (Hit h : hits.values()) {
            long[] pos = h.pos;
            byte[] code = h.code;
            for (int i = 0; i < pos.length; i++) {
                long p = pos[i];
                double dx = px(p) + 0.5 - bx, dy = py(p) + 0.5 - by, dz = pz(p) + 0.5 - bz;
                double d = dx * dx + dy * dy + dz * dz;
                if (d > m2) continue;
                long k = ((long) (code[i] & 0x7F) << 40) | Math.min((long) d, 0xFFFFFFFFFFL);
                if (n < most) {
                    hk[n] = k;
                    hp[n] = p;
                    up(hk, hp, n);
                    n++;
                } else if (k < hk[0]) {
                    hk[0] = k;
                    hp[0] = p;
                    down(hk, hp, 0, n);
                }
            }
        }
        for (int end = n - 1; end > 0; end--) {
            swap(hk, hp, 0, end);
            down(hk, hp, 0, end);
        }
        long[] out = new long[n * 2];
        for (int i = 0; i < n; i++) {
            out[i * 2] = hp[i];
            out[i * 2 + 1] = hk[i] >>> 40;
        }
        return out;
    }

    private static void up(long[] hk, long[] hp, int i) {
        while (i > 0) {
            int parent = (i - 1) >> 1;
            if (hk[parent] >= hk[i]) return;
            swap(hk, hp, parent, i);
            i = parent;
        }
    }

    private static void down(long[] hk, long[] hp, int i, int size) {
        while (true) {
            int c = i * 2 + 1;
            if (c >= size) return;
            if (c + 1 < size && hk[c + 1] > hk[c]) c++;
            if (hk[c] <= hk[i]) return;
            swap(hk, hp, i, c);
            i = c;
        }
    }

    private static void swap(long[] hk, long[] hp, int a, int b) {
        long t = hk[a];
        hk[a] = hk[b];
        hk[b] = t;
        t = hp[a];
        hp[a] = hp[b];
        hp[b] = t;
    }
}
