package fathom.mc;

import java.lang.reflect.Method;
import java.util.ArrayList;
import java.util.HashMap;
import java.util.HashSet;
import java.util.IdentityHashMap;
import java.util.Iterator;
import java.util.List;
import java.util.Locale;
import java.util.Map;
import java.util.Set;
import java.util.UUID;
import java.util.concurrent.ConcurrentLinkedQueue;
import java.util.concurrent.atomic.AtomicInteger;
import java.util.function.BiConsumer;

final class LooksFind {
    static final String[][] ORES = {
        {"DIAMOND_ORE", "DEEPSLATE_DIAMOND_ORE"}, {"ANCIENT_DEBRIS"}, {"EMERALD_ORE", "DEEPSLATE_EMERALD_ORE"},
        {"GOLD_ORE", "DEEPSLATE_GOLD_ORE", "NETHER_GOLD_ORE"}, {"IRON_ORE", "DEEPSLATE_IRON_ORE"}, {"COPPER_ORE", "DEEPSLATE_COPPER_ORE"},
        {"REDSTONE_ORE", "DEEPSLATE_REDSTONE_ORE"}, {"LAPIS_ORE", "DEEPSLATE_LAPIS_ORE"}, {"COAL_ORE", "DEEPSLATE_COAL_ORE"}, {"NETHER_QUARTZ_ORE"}};
    static final int[] ORE_GROUP = {0, 0, 0, 1, 2, 2, 3, 3, 3, 3};
    static final int[] ORE_COLOR = {0x4AE6FF, 0xB5653A, 0x3CE65A, 0xFFD700, 0xE0B48C, 0xE87B3C, 0xFF2A2A, 0x2D5BFF, 0x6A6A6A, 0xF2EEE6};
    static final String[] STRONG = {"enchanting_table", "anvil", "chipped_anvil", "damaged_anvil", "beacon", "ender_chest", "hopper", "piston",
        "sticky_piston", "observer", "repeater", "comparator", "dropper", "respawn_anchor", "lodestone", "crafter", "note_block", "jukebox",
        "daylight_detector", "redstone_lamp", "target", "shulker_box"};
    static final String[] WEAK = {"crafting_table", "furnace", "blast_furnace", "smoker", "chest", "trapped_chest", "barrel", "loom",
        "cartography_table", "smithing_table", "grindstone", "stonecutter", "fletching_table", "brewing_stand", "glass_pane", "torch",
        "wall_torch", "ladder", "scaffolding", "lectern"};
    static final String[] WEAK_END = {"_bed", "_sign", "_carpet", "_glazed_terracotta", "_stained_glass", "_stained_glass_pane", "_wool",
        "_banner", "_concrete"};

    static volatile double xrayRange = 4;
    static final boolean[] groups = {true, true, true, false};
    static volatile double baseCount = 40, newHeight = 64, logoffMinutes = 10;

    private static final LooksScan xrayScan = new LooksScan(900_000L, 40);
    private static final LooksScan baseScan = new LooksScan(800_000L, 200);
    private static volatile boolean xrayDirty = true;
    private static long[] ores = new long[0];
    private static double[] bases = new double[0];

    private static Class<?> chunkPacket, blockPacket, sectionPacket, removePacket, eyeType;
    private static Method chunkX, chunkZ, blockPos, blockState, runUpdates, profileIds, fluidOf, fluidEmpty, fluidSource, renderDistance;
    private static final ConcurrentLinkedQueue<Object> inbox = new ConcurrentLinkedQueue<>();
    private static final AtomicInteger inboxSize = new AtomicInteger();
    private static final Map<Long, Integer> loadedAt = new HashMap<>();
    private static final Set<Long> fresh = new HashSet<>();
    private static long[] freshShown = new long[0];
    private static Object freshLevel;

    private static final ConcurrentLinkedQueue<UUID> leftQueue = new ConcurrentLinkedQueue<>();
    private static final AtomicInteger leftSize = new AtomicInteger();
    private static final Map<UUID, Object[]> seen = new HashMap<>();
    private static final Map<UUID, Object[]> spots = new HashMap<>();
    private static Object spotLevel;

    private static final Map<Integer, double[]> eyes = new HashMap<>();
    private static final List<double[]> throwsSeen = new ArrayList<>();
    private static double[] stronghold;
    private static Object eyeLevel;

    private LooksFind() {
    }

    static void add() {
        Mods.add(new Mod("xray", "X-ray") {
            {
                draws = true;
                num("m_xray_range", v -> xrayRange = Math.max(1, Math.min(8, v)));
                opt("m_xray_rare", v -> group(0, v));
                opt("m_xray_gold", v -> group(1, v));
                opt("m_xray_metal", v -> group(2, v));
                opt("m_xray_common", v -> group(3, v));
            }

            @Override
            void on() throws Exception {
                load();
                xrayDirty = true;
                ores = new long[0];
            }

            @Override
            void off() {
                xrayScan.reset();
                ores = new long[0];
            }

            @Override
            void tick() throws Exception {
                if (xrayDirty) {
                    xrayDirty = false;
                    xrayScan.use(oreCodes(), new int[] {1}, 256);
                    ores = new long[0];
                }
                Object p = LooksKit.me();
                if (p == null) return;
                int bx = (int) Math.floor(LooksKit.x(p)), by = (int) Math.floor(LooksKit.y(p)), bz = (int) Math.floor(LooksKit.z(p));
                int r = (int) xrayRange;
                xrayScan.tick(LooksKit.level(), bx, by, bz, r, -4096, 4096);
                if (Mods.ticks % 20 == 0 || xrayScan.changed && Mods.ticks % 4 == 0) {
                    xrayScan.changed = false;
                    ores = xrayScan.pick(bx, by, bz, 4096, 500);
                }
            }

            @Override
            void frame(Draw d) {
                long[] o = ores;
                for (int i = 0; i + 1 < o.length; i += 2) {
                    long p = o[i];
                    int x = LooksScan.px(p), y = LooksScan.py(p), z = LooksScan.pz(p);
                    int c = (int) o[i + 1];
                    d.box(x, y, z, x + 1, y + 1, z + 1, LooksKit.fade(ORE_COLOR[c], 255), Draw.EDGES | Draw.FACES | Draw.THROUGH);
                }
            }

            @Override
            String text() {
                return live ? ores.length / 2 + " ores shown" : null;
            }
        });
        Mods.add(new Mod("basefinder", "Base finder") {
            {
                draws = true;
                num("m_basefinder_count", v -> baseCount = Math.max(5, Math.min(300, v)));
            }

            @Override
            void on() throws Exception {
                load();
                baseScan.use(baseCodes(), new int[] {1, 3}, 0);
                bases = new double[0];
            }

            @Override
            void off() {
                baseScan.reset();
                bases = new double[0];
            }

            @Override
            void tick() throws Exception {
                Object p = LooksKit.me();
                if (p == null) return;
                int bx = (int) Math.floor(LooksKit.x(p)), by = (int) Math.floor(LooksKit.y(p)), bz = (int) Math.floor(LooksKit.z(p));
                int r = Math.max(2, Math.min(16, R.i(LooksKit.call(renderDistance, LooksKit.options()))));
                baseScan.tick(LooksKit.level(), bx, by, bz, r, -4096, 4096);
                if (Mods.ticks % 40 == 0 || baseScan.changed && Mods.ticks % 10 == 0) {
                    baseScan.changed = false;
                    bases = bases(bx, bz);
                }
            }

            @Override
            void frame(Draw d) {
                double[] b = bases;
                for (int i = 0; i + 3 < b.length; i += 4) {
                    double x = b[i] * 16, z = b[i + 1] * 16, y = b[i + 2];
                    d.box(x, y, z, x + 16, y + 1, z + 16, 0xFF9A3CFF, Draw.EDGES | Draw.FACES | Draw.THROUGH);
                    d.label(x + 8, y + 3, z + 8, "Possible base (" + (int) b[i + 3] + ")", 0xFFB45AFF, 1.2f);
                }
            }

            @Override
            String text() {
                return live ? bases.length / 4 + " chunks look built" : null;
            }
        });
        Mods.add(new Mod("newchunks", "New chunks") {
            {
                draws = true;
                packets = true;
                num("m_newchunks_height", v -> newHeight = Math.max(-64, Math.min(320, v)));
            }

            @Override
            void on() throws Exception {
                load();
                clearChunks();
            }

            @Override
            void off() {
                clearChunks();
            }

            @Override
            Object in(Object packet) {
                if (packet != null && inboxSize.get() < 8192
                    && (chunkPacket.isInstance(packet) || blockPacket.isInstance(packet) || sectionPacket.isInstance(packet))) {
                    inbox.add(packet);
                    inboxSize.incrementAndGet();
                }
                return packet;
            }

            @Override
            void tick() throws Exception {
                chunkTick();
            }

            @Override
            void frame(Draw d) {
                long[] f = freshShown;
                double y = newHeight;
                for (long k : f) {
                    int x = (int) (k >> 32) << 4, z = (int) k << 4;
                    d.box(x, y, z, x + 16, y + 0.05, z + 16, 0xFF4A4AFF, Draw.FACES | Draw.EDGES);
                }
            }

            @Override
            String text() {
                return live ? fresh.size() + " new chunks seen" : null;
            }
        });
        Mods.add(new Mod("logoffspot", "Logoff spot") {
            {
                draws = true;
                packets = true;
                num("m_logoffspot_time", v -> logoffMinutes = Math.max(1, Math.min(60, v)));
            }

            @Override
            void on() throws Exception {
                load();
                seen.clear();
                spots.clear();
                leftQueue.clear();
                leftSize.set(0);
            }

            @Override
            void off() {
                seen.clear();
                spots.clear();
            }

            @Override
            Object in(Object packet) throws Exception {
                if (packet != null && removePacket.isInstance(packet)) {
                    for (Object id : (List<?>) LooksKit.call(profileIds, packet))
                        if (id instanceof UUID && leftSize.get() < 512) {
                            leftQueue.add((UUID) id);
                            leftSize.incrementAndGet();
                        }
                }
                return packet;
            }

            @Override
            void tick() throws Exception {
                spotTick();
            }

            @Override
            void frame(Draw d) {
                long now = System.currentTimeMillis();
                for (Object[] s : spots.values()) {
                    double[] b = (double[]) s[1];
                    d.box(b[0], b[1], b[2], b[3], b[4], b[5], 0xFFA03CFF, Draw.EDGES | Draw.FACES | Draw.THROUGH);
                    long mins = (now - (Long) s[2]) / 60000L;
                    String when = mins < 1 ? "just now" : mins + " min ago";
                    d.label((b[0] + b[3]) * 0.5, b[4] + 0.5, (b[2] + b[5]) * 0.5, s[0] + " left " + when, 0xFFC878FF, 1.2f);
                }
            }

            @Override
            String text() {
                return live ? spots.size() + " spots marked" : null;
            }
        });
        Mods.add(new Mod("strongholdfinder", "Stronghold finder") {
            {
                draws = true;
                act("m_stronghold_reset", LooksFind::forget);
            }

            @Override
            void on() throws Exception {
                load();
            }

            @Override
            void tick() throws Exception {
                eyeTick();
            }

            @Override
            void frame(Draw d) throws Exception {
                drawStronghold(d);
            }

            @Override
            String text() {
                if (!live) return null;
                double[] s = stronghold;
                if (s != null) return "Stronghold near X " + Math.round(s[0]) + ", Z " + Math.round(s[1]);
                int n;
                synchronized (throwsSeen) {
                    n = throwsSeen.size();
                }
                return n == 0 ? "Throw an eye of ender" : "Walk to the side at least 50 blocks, then throw another eye";
            }
        });
    }

    static void group(int g, boolean v) {
        if (groups[g] != v) {
            groups[g] = v;
            xrayDirty = true;
        }
    }

    static void load() throws ReflectiveOperationException {
        LooksKit.load();
        LooksScan.load();
        if (eyeType != null) return;
        String g = "net.minecraft.network.protocol.game.";
        chunkPacket = R.need(g + "ClientboundLevelChunkWithLightPacket");
        blockPacket = R.need(g + "ClientboundBlockUpdatePacket");
        sectionPacket = R.need(g + "ClientboundSectionBlocksUpdatePacket");
        removePacket = R.need(g + "ClientboundPlayerInfoRemovePacket");
        chunkX = R.method(chunkPacket, "getX");
        chunkZ = R.method(chunkPacket, "getZ");
        blockPos = R.method(blockPacket, "getPos");
        blockState = R.method(blockPacket, "getBlockState");
        runUpdates = R.method(sectionPacket, "runUpdates", BiConsumer.class);
        profileIds = R.method(removePacket, "profileIds");
        fluidOf = R.method(R.need("net.minecraft.world.level.block.state.BlockBehaviour$BlockStateBase"), "getFluidState");
        Class<?> fs = R.need("net.minecraft.world.level.material.FluidState");
        fluidEmpty = R.method(fs, "isEmpty");
        fluidSource = R.method(fs, "isSource");
        renderDistance = R.method(R.need("net.minecraft.client.Options"), "getEffectiveRenderDistance");
        eyeType = R.need("net.minecraft.world.entity.projectile.EyeOfEnder");
    }

    static IdentityHashMap<Object, Integer> oreCodes() throws ReflectiveOperationException {
        IdentityHashMap<Object, Integer> w = new IdentityHashMap<>();
        for (int c = 0; c < ORES.length; c++) {
            if (!groups[ORE_GROUP[c]]) continue;
            for (String n : ORES[c]) addStates(w, R.sget("net.minecraft.world.level.block.Blocks", n), c);
        }
        return w;
    }

    static int baseKind(String path) {
        for (String s : STRONG)
            if (path.equals(s) || path.endsWith("_" + s)) return 1;
        for (String s : WEAK)
            if (path.equals(s)) return 0;
        for (String s : WEAK_END)
            if (path.endsWith(s)) return 0;
        return -1;
    }

    static IdentityHashMap<Object, Integer> baseCodes() throws ReflectiveOperationException {
        IdentityHashMap<Object, Integer> w = new IdentityHashMap<>();
        Object reg = R.sget("net.minecraft.core.registries.BuiltInRegistries", "BLOCK");
        for (Object b : (Iterable<?>) reg) {
            Object id = R.call(reg, "getKey", b);
            if (id == null) continue;
            int k = baseKind(String.valueOf(R.call(id, "getPath")));
            if (k >= 0) addStates(w, b, k);
        }
        return w;
    }

    private static void addStates(IdentityHashMap<Object, Integer> w, Object block, int code) throws ReflectiveOperationException {
        if (block == null) return;
        for (Object s : (Iterable<?>) R.call(R.call(block, "getStateDefinition"), "getPossibleStates")) w.putIfAbsent(s, code);
    }

    private static double[] bases(int bx, int bz) {
        List<double[]> list = new ArrayList<>();
        double need = baseCount;
        for (Map.Entry<Long, LooksScan.Hit> e : baseScan.hits.entrySet()) {
            LooksScan.Hit h = e.getValue();
            if (h.score < need) continue;
            long k = e.getKey();
            int cx = (int) (k >> 32), cz = (int) k;
            double dx = cx * 16 + 8 - bx, dz = cz * 16 + 8 - bz;
            list.add(new double[] {dx * dx + dz * dz, cx, cz, Math.floor((double) h.ySum / h.count), h.score});
        }
        list.sort((a, b) -> Double.compare(a[0], b[0]));
        int n = Math.min(64, list.size());
        double[] out = new double[n * 4];
        for (int i = 0; i < n; i++) {
            double[] v = list.get(i);
            out[i * 4] = v[1];
            out[i * 4 + 1] = v[2];
            out[i * 4 + 2] = v[3];
            out[i * 4 + 3] = v[4];
        }
        return out;
    }

    private static void clearChunks() {
        inbox.clear();
        inboxSize.set(0);
        loadedAt.clear();
        fresh.clear();
        freshShown = new long[0];
        freshLevel = null;
    }

    private static void flowing(int x, int z, Object state) throws ReflectiveOperationException {
        Object f = LooksKit.call(fluidOf, state);
        if (LooksKit.is(fluidEmpty, f) || LooksKit.is(fluidSource, f)) return;
        long k = LooksScan.key(x >> 4, z >> 4);
        Integer t = loadedAt.get(k);
        if (t != null && Mods.ticks - t <= 60) fresh.add(k);
    }

    private static void chunkTick() throws ReflectiveOperationException {
        Object lvl = LooksKit.level(), p = LooksKit.me();
        if (lvl != freshLevel) {
            loadedAt.clear();
            fresh.clear();
            freshLevel = lvl;
        }
        int done = 0;
        Object packet;
        while (done < 4096 && (packet = inbox.poll()) != null) {
            inboxSize.decrementAndGet();
            done++;
            if (chunkPacket.isInstance(packet)) {
                loadedAt.put(LooksScan.key(R.i(LooksKit.call(chunkX, packet)), R.i(LooksKit.call(chunkZ, packet))), Mods.ticks);
            } else if (blockPacket.isInstance(packet)) {
                int[] at = LooksKit.ints(LooksKit.call(blockPos, packet));
                flowing(at[0], at[2], LooksKit.call(blockState, packet));
            } else {
                List<Object[]> ups = new ArrayList<>();
                BiConsumer<Object, Object> each = (pos, st) -> {
                    try {
                        int[] at = LooksKit.ints(pos);
                        ups.add(new Object[] {at[0], at[2], st});
                    } catch (ReflectiveOperationException e) {
                        Tools.problem(e);
                    }
                };
                LooksKit.call(runUpdates, packet, each);
                for (Object[] u : ups) flowing((Integer) u[0], (Integer) u[1], u[2]);
            }
        }
        if (Mods.ticks % 100 == 0) loadedAt.values().removeIf(t -> Mods.ticks - t > 200);
        if (p == null || Mods.ticks % 10 != 0) return;
        int pcx = (int) Math.floor(LooksKit.x(p)) >> 4, pcz = (int) Math.floor(LooksKit.z(p)) >> 4;
        List<Long> show = new ArrayList<>();
        Iterator<Long> it = fresh.iterator();
        while (it.hasNext()) {
            long k = it.next();
            int dx = (int) (k >> 32) - pcx, dz = (int) k - pcz;
            if (Math.abs(dx) > 64 || Math.abs(dz) > 64) {
                it.remove();
                continue;
            }
            if (Math.abs(dx) <= 32 && Math.abs(dz) <= 32 && show.size() < 1500) show.add(k);
        }
        long[] out = new long[show.size()];
        for (int i = 0; i < out.length; i++) out[i] = show.get(i);
        freshShown = out;
    }

    private static void spotTick() throws ReflectiveOperationException {
        Object lvl = LooksKit.level(), p = LooksKit.me();
        if (lvl == null || p == null) return;
        if (lvl != spotLevel) {
            spotLevel = lvl;
            seen.clear();
            spots.clear();
        }
        long now = System.currentTimeMillis();
        int t = Mods.ticks;
        for (Object e : (List<?>) LooksKit.call(LooksKit.players, lvl)) {
            if (e == p) continue;
            UUID id = (UUID) LooksKit.call(LooksKit.uuid, e);
            seen.put(id, new Object[] {LooksKit.nameOf(e), LooksKit.box(e), t});
            spots.remove(id);
        }
        UUID gone;
        while ((gone = leftQueue.poll()) != null) {
            leftSize.decrementAndGet();
            Object[] s = seen.get(gone);
            if (s != null && t - (Integer) s[2] <= 40 && (spots.size() < 64 || spots.containsKey(gone))) spots.put(gone, new Object[] {s[0], s[1], now});
        }
        seen.values().removeIf(s -> t - (Integer) s[2] > 40);
        long keep = (long) (logoffMinutes * 60000L);
        spots.values().removeIf(s -> now - (Long) s[2] > keep);
    }

    static void forget() {
        synchronized (throwsSeen) {
            throwsSeen.clear();
        }
        eyes.clear();
        stronghold = null;
    }

    private static void eyeTick() throws ReflectiveOperationException {
        Object lvl = LooksKit.level(), p = LooksKit.me();
        if (lvl == null || p == null) return;
        if (lvl != eyeLevel) {
            eyeLevel = lvl;
            forget();
        }
        int t = Mods.ticks;
        for (Object e : (Iterable<?>) LooksKit.call(LooksKit.entities, lvl)) {
            if (!eyeType.isInstance(e)) continue;
            int id = R.i(LooksKit.call(LooksKit.getId, e));
            double x = LooksKit.x(e), z = LooksKit.z(e);
            double[] s = eyes.get(id);
            if (s == null) {
                eyes.put(id, new double[] {x, z, t, 0});
                continue;
            }
            s[2] = t;
            if (s[3] != 0) continue;
            double dx = x - s[0], dz = z - s[1];
            double len = Math.sqrt(dx * dx + dz * dz);
            if (len < 3) continue;
            s[3] = 1;
            synchronized (throwsSeen) {
                throwsSeen.add(new double[] {s[0], s[1], dx / len, dz / len});
                if (throwsSeen.size() > 8) throwsSeen.remove(0);
            }
            stronghold = solve();
        }
        eyes.values().removeIf(s -> t - s[2] > 200);
    }

    static double[] solve() {
        synchronized (throwsSeen) {
            int n = throwsSeen.size();
            if (n < 2) return null;
            double[] b = throwsSeen.get(n - 1);
            for (int i = n - 2; i >= 0; i--) {
                double[] r = cross(throwsSeen.get(i), b);
                if (r != null) return r;
            }
            return null;
        }
    }

    static double[] cross(double[] a, double[] b) {
        double det = a[2] * b[3] - a[3] * b[2];
        if (Math.abs(det) < Math.sin(Math.toRadians(1.5))) return null;
        double qx = b[0] - a[0], qz = b[1] - a[1];
        double t = (qx * b[3] - qz * b[2]) / det;
        double s = (qx * a[3] - qz * a[2]) / det;
        if (t <= 0 || s <= 0) return null;
        return new double[] {a[0] + a[2] * t, a[1] + a[3] * t};
    }

    private static void drawStronghold(Draw d) throws ReflectiveOperationException {
        Object p = LooksKit.me();
        if (p == null) return;
        double[] at = LooksKit.at(p, d.pt);
        double y = at[1] + 1.6;
        List<double[]> list;
        synchronized (throwsSeen) {
            list = new ArrayList<>(throwsSeen);
        }
        for (int i = Math.max(0, list.size() - 2); i < list.size(); i++) {
            double[] r = list.get(i);
            d.line(r[0], y, r[1], r[0] + r[2] * 2000, y, r[1] + r[3] * 2000, 0xB45AFFC0, Draw.THROUGH);
        }
        double[] s = stronghold;
        if (s == null) return;
        d.box(s[0] - 0.5, y - 40, s[1] - 0.5, s[0] + 0.5, y + 80, s[1] + 0.5, 0xB45AFFFF, Draw.EDGES | Draw.FACES | Draw.THROUGH);
        double dx = s[0] - at[0], dz = s[1] - at[2];
        String t = String.format(Locale.ROOT, "Stronghold %d blocks", Math.round(Math.sqrt(dx * dx + dz * dz)));
        double far = Math.sqrt(dx * dx + dz * dz);
        double k = far > 64 ? 64 / far : 1;
        d.label(at[0] + dx * k, y + 1, at[2] + dz * k, t, 0xD296FFFF, 1.3f);
    }
}
