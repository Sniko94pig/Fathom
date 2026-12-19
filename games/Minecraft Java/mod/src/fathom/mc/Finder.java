package fathom.mc;

import java.lang.invoke.MethodHandle;
import java.lang.invoke.MethodHandles;
import java.lang.invoke.MethodType;
import java.lang.reflect.Method;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.Path;
import java.nio.file.StandardCopyOption;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.HashMap;
import java.util.IdentityHashMap;
import java.util.Iterator;
import java.util.List;
import java.util.Map;
import java.util.function.Predicate;

final class Finder {
    static final int SEARCH = 0, CAVES = 1, PORTALS = 2;
    static final String[] COLOR_NAMES = {"Pink", "Gold", "Green", "Blue", "Red", "White"};
    private static final String[] KEYS = {"search", "caves", "portals"};
    private static final int[] COLORS = {0xFF4FD8FF, 0xFFC83CFF, 0x4CFF6AFF, 0x4AA8FFFF, 0xFF4A4AFF, 0xF2F2F2FF};
    private static final long BUDGET = 1_500_000L;
    private static final int REST = 10;
    private static final int BUCKETS = 4096;
    private static final int CHUNK_CAP = 2048;
    private static final int COVERED = 2;

    static final boolean[] on = new boolean[3];
    private static final boolean[] held = new boolean[3];
    static String blockId = "";
    static String blockName = "";
    static int color;
    static int range = 5;
    static int limit = 1000;
    static int found;

    private static boolean loaded;
    private static boolean broken;
    private static boolean wantsDirty = true;
    private static boolean colorDirty;
    private static IdentityHashMap<Object, Integer> want = new IdentityHashMap<>();
    private static int[] codeColor = new int[0];
    private static int[] codeFlags = new int[0];
    private static int[] codeLane = new int[0];
    private static int searchCode = -1;
    private static int lanes;
    private static Object airState;
    private static List<Predicate<Object>> tests = new ArrayList<>();

    private static Object level;
    private static final Map<Long, Hit> hits = new HashMap<>();
    private static int[][] order = new int[0][];
    private static int orderRange = -1;
    private static int centerX, centerZ, next;
    private static boolean passing;
    private static boolean hold;
    private static long passTick, lastCompose, ticks;
    private static boolean dirty;
    private static boolean shown;

    private static Method getChunk, getSections, maybeHas, minSection;
    private static Object full, motion;

    private static final long[] scratchPos = new long[CHUNK_CAP * 3];
    private static final byte[] scratchCode = new byte[CHUNK_CAP * 3];
    private static long[] candPos = new long[4096];
    private static byte[] candCode = new byte[4096];

    private Finder() {
    }

    private static final class Hit {
        final long[] pos;
        final byte[] code;
        final int search;

        Hit(long[] pos, byte[] code, int search) {
            this.pos = pos;
            this.code = code;
            this.search = search;
        }
    }

    private static final class H {
        static final MethodHandle STATE = handle();
        static final MethodHandle HEIGHT = height();

        private static MethodHandle handle() {
            try {
                Class<?> sec = R.need("net.minecraft.world.level.chunk.LevelChunkSection");
                Method m = sec.getMethod("getBlockState", int.class, int.class, int.class);
                return MethodHandles.lookup().unreflect(m).asType(MethodType.methodType(Object.class, Object.class, int.class, int.class, int.class));
            } catch (Throwable t) {
                return null;
            }
        }

        private static MethodHandle height() {
            try {
                Class<?> chunk = R.need("net.minecraft.world.level.chunk.ChunkAccess");
                Class<?> types = R.need("net.minecraft.world.level.levelgen.Heightmap$Types");
                Method m = chunk.getMethod("getHeight", types, int.class, int.class);
                return MethodHandles.lookup().unreflect(m).asType(MethodType.methodType(int.class, Object.class, Object.class, int.class, int.class));
            } catch (Throwable t) {
                return null;
            }
        }
    }

    static boolean drawing() {
        return shown;
    }

    static boolean any() {
        return on[SEARCH] || on[CAVES] || on[PORTALS];
    }

    static boolean ready() {
        load();
        return loaded;
    }

    static void setOn(int lane, boolean v) {
        load();
        if (lane == SEARCH && v && blockId.isEmpty()) {
            Tools.note("Pick a block under Search settings first");
            v = false;
        }
        held[lane] = false;
        if (on[lane] == v) return;
        on[lane] = v;
        wantsDirty = true;
        save();
    }

    static void pick(String id) throws ReflectiveOperationException {
        load();
        Object state = Edit.parseState(id);
        if (state == null || Edit.air(state)) {
            Tools.note(state == null ? "No block called " + id : "Air can not be searched, try Cave finder");
            return;
        }
        Object block = R.call(state, "getBlock");
        blockId = idOf(block);
        blockName = Edit.name(state);
        on[SEARCH] = true;
        held[SEARCH] = false;
        wantsDirty = true;
        save();
        Tools.note("Search shows " + blockName + " now");
    }

    static void nextColor() {
        load();
        color = (color + 1) % COLORS.length;
        colorDirty = true;
        save();
    }

    static void range(float v) {
        int r = Math.max(2, Math.min(12, Math.round(v)));
        if (r == range) return;
        range = r;
        wantsDirty = true;
    }

    static void limit(float v) {
        int n = Math.max(100, Math.min(10000, Math.round(v)));
        if (n == limit) return;
        limit = n;
        wantsDirty = true;
    }

    static void allOff() {
        load();
        boolean changed = false;
        for (int i = 0; i < 3; i++)
            if (on[i]) {
                held[i] = true;
                on[i] = false;
                changed = true;
            }
        if (!changed) return;
        wantsDirty = true;
        save();
    }

    static void clearAll() {
        load();
        boolean changed = false;
        for (int i = 0; i < 3; i++)
            if (on[i] || held[i]) {
                on[i] = false;
                held[i] = false;
                changed = true;
            }
        if (!changed) return;
        wantsDirty = true;
        save();
    }

    static void allOn() {
        load();
        boolean changed = false;
        for (int i = 0; i < 3; i++)
            if (held[i]) {
                held[i] = false;
                if (i != SEARCH || !blockId.isEmpty()) on[i] = true;
                changed = true;
            }
        if (!changed) return;
        wantsDirty = true;
        save();
    }

    static void adopt(int lane, Object hack) {
        load();
        try {
            if (lane == SEARCH && blockId.isEmpty()) {
                Object setting = R.opt(hack, "block");
                Object block = setting == null ? null : R.call(setting, "getBlock");
                if (block != null) {
                    blockId = idOf(block);
                    blockName = Tools.text(R.call(block, "getName"));
                }
            }
        } catch (Throwable t) {
            Tools.problem(t);
        }
        if (lane == SEARCH && blockId.isEmpty()) return;
        held[lane] = false;
        if (!on[lane]) {
            on[lane] = true;
            wantsDirty = true;
        }
        save();
    }

    static String pickText() {
        load();
        if (blockId.isEmpty()) return "Nothing picked yet";
        String n = blockName.isEmpty() ? blockId : blockName;
        return on[SEARCH] && shown ? "Now: " + n + ", " + found + " nearby" : "Now: " + n;
    }

    static String colorName() {
        return COLOR_NAMES[Math.floorMod(color, COLOR_NAMES.length)];
    }

    static void left() {
        reset();
    }

    static void clientTick(Object m, Object player) throws ReflectiveOperationException {
        ticks++;
        if (broken) {
            if (shown || level != null) reset();
            return;
        }
        load();
        Object lvl = player == null ? null : R.get(m, "level");
        if (!any() || lvl == null || H.STATE == null) {
            if (level != null || shown) reset();
            return;
        }
        if (lvl != level) {
            reset();
            level = lvl;
            wantsDirty = true;
        }
        if (wantsDirty) {
            wantsDirty = false;
            colorDirty = false;
            int before = lanes;
            build(lvl);
            hold = shown && (before & ~lanes) == 0;
            hits.clear();
            passing = false;
            passTick = ticks - REST;
            dirty = true;
        }
        if (colorDirty) {
            colorDirty = false;
            if (searchCode >= 0) {
                codeColor[searchCode] = COLORS[Math.floorMod(color, COLORS.length)];
                dirty = true;
            }
        }
        if (orderRange != range) order(range);
        int px = R.i(R.call(player, "getBlockX")), py = R.i(R.call(player, "getBlockY")), pz = R.i(R.call(player, "getBlockZ"));
        int cx = px >> 4, cz = pz >> 4;
        if (!passing && (cx != centerX || cz != centerZ || ticks - passTick >= REST)) {
            if (cx != centerX || cz != centerZ) dirty = true;
            centerX = cx;
            centerZ = cz;
            next = 0;
            passing = true;
            passTick = ticks;
        }
        if (passing) {
            Object cache = R.call(lvl, "getChunkSource");
            int minSec = R.i(minSection.invoke(lvl));
            int playerSec = (py >> 4) - minSec;
            long until = System.nanoTime() + BUDGET;
            while (next < order.length && System.nanoTime() < until) {
                int[] o = order[next++];
                scan(cache, centerX + o[0], centerZ + o[1], minSec, playerSec);
            }
            if (next >= order.length) {
                passing = false;
                hold = false;
                prune();
            }
        }
        if (dirty && !hold && (!passing || ticks - lastCompose >= REST)) {
            dirty = false;
            lastCompose = ticks;
            compose(px, py, pz);
        }
    }

    private static void reset() {
        hits.clear();
        level = null;
        passing = false;
        hold = false;
        dirty = false;
        found = 0;
        lanes = 0;
        if (shown) send(0, 0, 0, new int[0]);
        shown = false;
    }

    private static void build(Object lvl) throws ReflectiveOperationException {
        if (getChunk == null) {
            Class<?> cache = R.need("net.minecraft.client.multiplayer.ClientChunkCache");
            Class<?> status = R.need("net.minecraft.world.level.chunk.status.ChunkStatus");
            Class<?> chunk = R.need("net.minecraft.world.level.chunk.ChunkAccess");
            getChunk = R.method(cache, "getChunk", int.class, int.class, status, boolean.class);
            full = R.sget("net.minecraft.world.level.chunk.status.ChunkStatus", "FULL");
            getSections = R.method(chunk, "getSections");
            maybeHas = R.method(R.need("net.minecraft.world.level.chunk.LevelChunkSection"), "maybeHas", Predicate.class);
            minSection = R.method(R.need("net.minecraft.world.level.LevelHeightAccessor"), "getMinSectionY");
            motion = R.sget("net.minecraft.world.level.levelgen.Heightmap$Types", "MOTION_BLOCKING");
            airState = R.call(R.sget("net.minecraft.world.level.block.Blocks", "AIR"), "defaultBlockState");
        }
        IdentityHashMap<Object, Integer> w = new IdentityHashMap<>();
        List<int[]> codes = new ArrayList<>();
        searchCode = -1;
        if (on[SEARCH] && !blockId.isEmpty()) {
            Object block = blockById(blockId);
            if (block != null) searchCode = add(w, codes, block, COLORS[Math.floorMod(color, COLORS.length)], 1, SEARCH);
        }
        if (on[CAVES]) {
            add(w, codes, staticBlock("CAVE_AIR"), 0xFF6A3CFF, 0, CAVES);
            if (!ceiling(lvl)) {
                int c = codes.size();
                codes.add(new int[] {0xFF6A3CFF, COVERED, CAVES});
                w.putIfAbsent(airState, c);
            }
        }
        if (on[PORTALS]) {
            add(w, codes, staticBlock("NETHER_PORTAL"), 0xB04CFFFF, 1, PORTALS);
            add(w, codes, staticBlock("END_PORTAL"), 0x3CE6C8FF, 1, PORTALS);
            add(w, codes, staticBlock("END_PORTAL_FRAME"), 0xE6E05AFF, 1, PORTALS);
            add(w, codes, staticBlock("END_GATEWAY"), 0x5AD2FFFF, 1, PORTALS);
        }
        int n = codes.size();
        codeColor = new int[n];
        codeFlags = new int[n];
        codeLane = new int[n];
        int mask = 0;
        for (int i = 0; i < n; i++) {
            codeColor[i] = codes.get(i)[0];
            codeFlags[i] = codes.get(i)[1];
            codeLane[i] = codes.get(i)[2];
            mask |= 1 << codeLane[i];
        }
        lanes = mask;
        want = w;
        IdentityHashMap<Object, Integer> fixed = w;
        Object air = airState;
        int[] laneOf = codeLane.clone();
        List<Predicate<Object>> t = new ArrayList<>();
        for (int open = 0; open < 8; open++) {
            int o = open;
            t.add(s -> {
                if (s == air) return false;
                Integer c = fixed.get(s);
                return c != null && (o & (1 << laneOf[c])) != 0;
            });
            t.add(s -> {
                Integer c = fixed.get(s);
                return c != null && (o & (1 << laneOf[c])) != 0;
            });
        }
        tests = t;
    }

    private static boolean ceiling(Object lvl) {
        try {
            return R.b(R.call(R.call(lvl, "dimensionType"), "hasCeiling"));
        } catch (Throwable t) {
            return true;
        }
    }

    private static int add(IdentityHashMap<Object, Integer> w, List<int[]> codes, Object block, int rgba, int flags, int lane)
            throws ReflectiveOperationException {
        if (block == null) return -1;
        Object def = R.call(block, "getStateDefinition");
        Object states = R.call(def, "getPossibleStates");
        int code = codes.size();
        codes.add(new int[] {rgba, flags, lane});
        for (Object s : (Iterable<?>) states) w.putIfAbsent(s, code);
        return code;
    }

    private static Object staticBlock(String name) {
        try {
            return R.sget("net.minecraft.world.level.block.Blocks", name);
        } catch (Throwable t) {
            return null;
        }
    }

    private static void order(int r) {
        List<int[]> list = new ArrayList<>();
        for (int x = -r; x <= r; x++)
            for (int z = -r; z <= r; z++) list.add(new int[] {x, z});
        list.sort((a, b) -> Integer.compare(a[0] * a[0] + a[1] * a[1], b[0] * b[0] + b[1] * b[1]));
        order = list.toArray(new int[0][]);
        orderRange = r;
    }

    private static long key(int x, int z) {
        return ((long) x << 32) ^ (z & 0xFFFFFFFFL);
    }

    private static void scan(Object cache, int x, int z, int minSec, int playerSec) throws ReflectiveOperationException {
        long k = key(x, z);
        Object chunk = R.unwrap(() -> getChunk.invoke(cache, x, z, full, Boolean.FALSE));
        if (chunk == null) {
            if (hits.remove(k) != null) dirty = true;
            return;
        }
        Object[] secs = (Object[]) R.unwrap(() -> getSections.invoke(chunk));
        int cover = Integer.MIN_VALUE;
        if (airState != null && want.containsKey(airState)) {
            MethodHandle hm = H.HEIGHT;
            if (hm == null) throw new ReflectiveOperationException("no height map");
            int lo = Integer.MAX_VALUE;
            try {
                for (int lx = 0; lx < 16; lx++)
                    for (int lz = 0; lz < 16; lz++) lo = Math.min(lo, (int) hm.invokeExact(chunk, motion, lx, lz));
            } catch (Throwable t) {
                broken = true;
                throw new ReflectiveOperationException(t);
            }
            cover = lo;
        }
        int cap = Math.min(CHUNK_CAP, limit);
        int[] perLane = new int[3];
        int open = lanes;
        List<Predicate<Object>> preds = tests;
        int n = 0, search = 0;
        IdentityHashMap<Object, Integer> w = want;
        MethodHandle get = H.STATE;
        int bx = x << 4, bz = z << 4;
        int ps = Math.max(0, Math.min(secs.length - 1, playerSec));
        scan:
        for (int step = 0; step <= secs.length * 2; step++) {
            int s = ps + ((step + 1) / 2) * ((step & 1) == 1 ? 1 : -1);
            if (s < 0 || s >= secs.length) continue;
            Object sec = secs[s];
            if (sec == null) continue;
            int by = (minSec + s) << 4;
            Predicate<Object> p = preds.get(open * 2 + (by < cover ? 1 : 0));
            if (!R.b(R.unwrap(() -> maybeHas.invoke(sec, p)))) continue;
            for (int ly = 0; ly < 16; ly++)
                for (int lz = 0; lz < 16; lz++)
                    for (int lx = 0; lx < 16; lx++) {
                        Object st;
                        try {
                            st = (Object) get.invokeExact(sec, lx, ly, lz);
                        } catch (Throwable t) {
                            broken = true;
                            throw new ReflectiveOperationException(t);
                        }
                        Integer code = w.get(st);
                        if (code == null) continue;
                        int c = code;
                        if ((codeFlags[c] & COVERED) != 0 && by + ly >= cover) continue;
                        int lane = codeLane[c];
                        if (perLane[lane] >= cap) continue;
                        scratchPos[n] = Edit.pack(bx + lx, by + ly, bz + lz);
                        scratchCode[n] = (byte) c;
                        n++;
                        if (lane == SEARCH) search++;
                        if (++perLane[lane] == cap) {
                            open &= ~(1 << lane);
                            if (open == 0) break scan;
                        }
                    }
        }
        Hit old = hits.get(k);
        if (n == 0) {
            if (old != null) {
                hits.remove(k);
                dirty = true;
            }
            return;
        }
        if (old != null && old.pos.length == n && Arrays.equals(old.pos, 0, n, scratchPos, 0, n)
                && Arrays.equals(old.code, 0, n, scratchCode, 0, n)) return;
        hits.put(k, new Hit(Arrays.copyOf(scratchPos, n), Arrays.copyOf(scratchCode, n), search));
        dirty = true;
    }

    private static void prune() {
        int r = range;
        Iterator<Map.Entry<Long, Hit>> it = hits.entrySet().iterator();
        while (it.hasNext()) {
            long k = it.next().getKey();
            int x = (int) (k >> 32), z = (int) k;
            if (Math.abs(x - centerX) > r || Math.abs(z - centerZ) > r) {
                it.remove();
                dirty = true;
            }
        }
    }

    private static int bucket(long p, int px, int py, int pz) {
        int x = (int) (p >> 38), y = (int) (p << 52 >> 52), z = (int) (p << 26 >> 38);
        long dx = x - px, dy = y - py, dz = z - pz;
        long d = (dx * dx + dy * dy + dz * dz) >> 6;
        return (int) Math.min(d, BUCKETS - 1);
    }

    private static void compose(int px, int py, int pz) {
        int pcx = px >> 4, pcz = pz >> 4;
        int cn = 0, stop = -1, total = 0;
        for (Hit h : hits.values()) total += h.search;
        for (int[] o : order) {
            int ring = Math.max(Math.abs(o[0]), Math.abs(o[1]));
            if (stop >= 0 && ring > stop) continue;
            Hit h = hits.get(key(pcx + o[0], pcz + o[1]));
            if (h == null) continue;
            int len = h.pos.length;
            if (cn + len > candPos.length) {
                int size = Math.max(candPos.length * 2, cn + len);
                candPos = Arrays.copyOf(candPos, size);
                candCode = Arrays.copyOf(candCode, size);
            }
            System.arraycopy(h.pos, 0, candPos, cn, len);
            System.arraycopy(h.code, 0, candCode, cn, len);
            cn += len;
            if (stop < 0 && cn >= limit) stop = ring + 1;
        }
        int[] count = new int[BUCKETS];
        for (int i = 0; i < cn; i++) count[bucket(candPos[i], px, py, pz)]++;
        int max = Math.min(cn, limit);
        int cut = BUCKETS, room = 0, sum = 0;
        for (int b = 0; b < BUCKETS; b++) {
            if (sum + count[b] > max) {
                cut = b;
                room = max - sum;
                break;
            }
            sum += count[b];
        }
        int[] cells = new int[max * 5];
        int n = 0;
        for (int i = 0; i < cn && n < max; i++) {
            long p = candPos[i];
            int b = bucket(p, px, py, pz);
            if (b > cut) continue;
            if (b == cut) {
                if (room <= 0) continue;
                room--;
            }
            int c = candCode[i];
            int x = (int) (p >> 38), y = (int) (p << 52 >> 52), z = (int) (p << 26 >> 38);
            cells[n * 5] = x - px;
            cells[n * 5 + 1] = y - py;
            cells[n * 5 + 2] = z - pz;
            cells[n * 5 + 3] = codeColor[c];
            cells[n * 5 + 4] = codeFlags[c] & 1;
            n++;
        }
        if (candPos.length > 65536 && cn < 16384) {
            candPos = new long[4096];
            candCode = new byte[4096];
        }
        found = total;
        send(px, py, pz, n * 5 == cells.length ? cells : Arrays.copyOf(cells, n * 5));
        shown = n > 0;
    }

    private static void send(int ox, int oy, int oz, int[] cells) {
        if (!Overlay.ready()) return;
        try {
            Overlay.found(ox, oy, oz, cells);
        } catch (UnsatisfiedLinkError e) {
            broken = true;
        }
    }

    private static String idOf(Object block) throws ReflectiveOperationException {
        Object blocks = R.sget("net.minecraft.core.registries.BuiltInRegistries", "BLOCK");
        return String.valueOf(R.call(blocks, "getKey", block));
    }

    private static Object blockById(String id) {
        try {
            Object rid = R.scall("net.minecraft.resources.Identifier", "tryParse", id);
            if (rid == null) return null;
            Object blocks = R.sget("net.minecraft.core.registries.BuiltInRegistries", "BLOCK");
            Object b = R.call(blocks, "getValue", rid);
            Object air = R.sget("net.minecraft.world.level.block.Blocks", "AIR");
            return b == air ? null : b;
        } catch (Throwable t) {
            return null;
        }
    }

    private static Path file() {
        Path d = Tools.dir;
        return d == null ? null : d.resolve("finder.json");
    }

    private static void load() {
        if (loaded) return;
        Path f = file();
        if (f == null) return;
        loaded = true;
        if (!Files.isRegularFile(f)) return;
        try {
            Object j = Json.parse(new String(Files.readAllBytes(f), StandardCharsets.UTF_8));
            if (!(j instanceof Map)) return;
            Map<?, ?> m = (Map<?, ?>) j;
            for (int i = 0; i < 3; i++) {
                on[i] = Boolean.TRUE.equals(m.get(KEYS[i]));
                held[i] = Boolean.TRUE.equals(m.get("held_" + KEYS[i]));
            }
            Object b = m.get("block");
            blockId = b == null ? "" : String.valueOf(b);
            Object nm = m.get("name");
            blockName = nm == null ? "" : String.valueOf(nm);
            color = Math.floorMod(R.i(m.get("color")), COLORS.length);
            if (blockId.isEmpty()) on[SEARCH] = false;
        } catch (Throwable t) {
            Tools.problem(t);
        }
    }

    private static void save() {
        if (!loaded) return;
        Path f = file();
        if (f == null) return;
        StringBuilder s = new StringBuilder("{");
        for (int i = 0; i < 3; i++) s.append('"').append(KEYS[i]).append("\":").append(on[i]).append(",\"held_").append(KEYS[i]).append("\":").append(held[i]).append(',');
        s.append("\"block\":").append(Json.quote(blockId)).append(",\"name\":").append(Json.quote(blockName)).append(",\"color\":").append(color).append('}');
        try {
            Path tmp = f.resolveSibling("finder.json.tmp");
            Files.write(tmp, s.toString().getBytes(StandardCharsets.UTF_8));
            Files.move(tmp, f, StandardCopyOption.REPLACE_EXISTING);
        } catch (Throwable t) {
            Tools.problem(t);
        }
    }
}
