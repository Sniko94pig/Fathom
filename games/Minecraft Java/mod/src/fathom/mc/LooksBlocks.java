package fathom.mc;

import java.lang.reflect.Method;
import java.util.ArrayList;
import java.util.IdentityHashMap;
import java.util.List;
import java.util.Map;

final class LooksBlocks {
    static volatile double chestRange = 64, barrierRange = 24, spawnRange = 12;
    private static Class<?> chestType, trappedType, enderType, barrelType, shulkerType, hookType;
    private static Method blockEntities, bePos, isValidSpawn, fluidOf, emptySpawn, brightness, openNow, openFlag, hookOwner;
    private static Object zombie, skyLayer, blockLayer, mutable;
    private static Method mutableSet;
    private static java.lang.reflect.Field fFishing;
    private static double[] chests = new double[0];
    private static long[] barriers = new long[0];
    private static final LooksScan barrierScan = new LooksScan(800_000L, 20);
    private static final IdentityHashMap<Object, Boolean> floorOk = new IdentityHashMap<>(), airOk = new IdentityHashMap<>();
    private static long[] spawnShown = new long[0];
    private static final List<Long> spawnNext = new ArrayList<>();
    private static int spawnCursor = -1, spawnX, spawnY, spawnZ, spawnR, spawnRest;
    private static Object spawnLevel;
    private static Object hook;
    private static int hookX, hookY, hookZ;
    private static boolean open, hookSeen;
    static final int CHEST = 0xFFA53D, TRAPPED = 0xFF5A3D, ENDER = 0xB44DFF, BARREL = 0xC08A4A, SHULKER = 0xFF6FD0;

    private LooksBlocks() {
    }

    static void add() {
        Mods.add(new Mod("chestesp", "Chest ESP") {
            {
                draws = true;
                num("m_chestesp_range", v -> chestRange = Math.max(8, Math.min(128, v)));
            }

            @Override
            void on() throws Exception {
                load();
                chests = new double[0];
            }

            @Override
            void tick() throws Exception {
                if (Mods.ticks % 20 == 0 || chests.length == 0 && Mods.ticks % 5 == 0) findChests();
            }

            @Override
            void frame(Draw d) throws Exception {
                double[] c = chests;
                for (int i = 0; i + 4 < c.length; i += 5) {
                    int type = (int) c[i + 3];
                    double in = type == ENDER || type == CHEST || type == TRAPPED ? 0.0625 : 0;
                    double top = type == BARREL || type == SHULKER ? 1 : 0.875;
                    int col = LooksKit.fade(type, 255);
                    d.box(c[i] + in, c[i + 1], c[i + 2] + in, c[i] + 1 - in, c[i + 1] + top, c[i + 2] + 1 - in, col,
                        Draw.EDGES | Draw.THROUGH | (LooksEsp.faces ? Draw.FACES : 0));
                    if (LooksEsp.tracers) d.tracer(c[i] + 0.5, c[i + 1] + 0.5, c[i + 2] + 0.5, col);
                }
            }

            @Override
            String text() {
                return live ? chests.length / 5 + " found" : null;
            }
        });
        Mods.add(new Mod("barrieresp", "Barrier ESP") {
            {
                draws = true;
                num("m_barrieresp_range", v -> barrierRange = Math.max(4, Math.min(48, v)));
            }

            @Override
            void on() throws Exception {
                load();
                IdentityHashMap<Object, Integer> w = new IdentityHashMap<>();
                Object barrier = R.sget("net.minecraft.world.level.block.Blocks", "BARRIER");
                for (Object s : (Iterable<?>) R.call(R.call(barrier, "getStateDefinition"), "getPossibleStates")) w.put(s, 0);
                barrierScan.use(w, new int[] {1}, 1024);
                barriers = new long[0];
            }

            @Override
            void off() {
                barrierScan.reset();
                barriers = new long[0];
            }

            @Override
            void tick() throws Exception {
                Object p = LooksKit.me();
                if (p == null) return;
                int r = (int) barrierRange;
                int bx = (int) Math.floor(LooksKit.x(p)), by = (int) Math.floor(LooksKit.y(p)), bz = (int) Math.floor(LooksKit.z(p));
                barrierScan.tick(LooksKit.level(), bx, by, bz, (r >> 4) + 1, by - r, by + r);
                if (Mods.ticks % 10 == 0 || barrierScan.changed && Mods.ticks % 4 == 0) {
                    barrierScan.changed = false;
                    barriers = barrierScan.pick(bx, by, bz, r, 500);
                }
            }

            @Override
            void frame(Draw d) {
                long[] b = barriers;
                for (int i = 0; i < b.length; i += 2) {
                    long p = b[i];
                    int x = LooksScan.px(p), y = LooksScan.py(p), z = LooksScan.pz(p);
                    d.box(x, y, z, x + 1, y + 1, z + 1, 0xFF3030FF, Draw.EDGES | Draw.FACES | Draw.THROUGH);
                }
            }

            @Override
            String text() {
                return live ? barriers.length / 2 + " found" : null;
            }
        });
        Mods.add(new Mod("mobspawnesp", "Mob spawn ESP") {
            {
                draws = true;
                num("m_mobspawn_range", v -> spawnRange = Math.max(4, Math.min(24, v)));
            }

            @Override
            void on() throws Exception {
                load();
                spawnCursor = -1;
                spawnShown = new long[0];
                spawnNext.clear();
                floorOk.clear();
                airOk.clear();
            }

            @Override
            void off() {
                spawnShown = new long[0];
                spawnNext.clear();
            }

            @Override
            void tick() throws Exception {
                spawnTick();
            }

            @Override
            void frame(Draw d) {
                long[] s = spawnShown;
                for (int i = 0; i + 1 < s.length; i += 2) {
                    long p = s[i];
                    int x = LooksScan.px(p), y = LooksScan.py(p), z = LooksScan.pz(p);
                    int col = s[i + 1] != 0 ? 0xFFD23CFF : 0xFF3C3CFF;
                    d.box(x, y + 0.01, z, x + 1, y + 0.06, z + 1, col, Draw.FACES | Draw.EDGES);
                }
            }

            @Override
            String text() {
                return live ? "Red: mobs can spawn now. Yellow: only at night" : null;
            }
        });
        Mods.add(new Mod("openwateresp", "Open water ESP") {
            {
                draws = true;
            }

            @Override
            void on() throws Exception {
                load();
                hook = null;
            }

            @Override
            void off() {
                hook = null;
            }

            @Override
            void tick() throws Exception {
                if (Mods.ticks % 4 != 0) return;
                Object p = LooksKit.me();
                Object h = p == null ? null : fFishing.get(p);
                if (h == null || !hookType.isInstance(h) || LooksKit.gone(h) || LooksKit.call(hookOwner, h) != p) {
                    hook = null;
                    return;
                }
                Object pos = LooksKit.call(LooksKit.blockPos, h);
                int[] at = LooksKit.ints(pos);
                hookX = at[0];
                hookY = at[1];
                hookZ = at[2];
                open = LooksKit.is(openFlag, h) && LooksKit.is(openNow, h, pos);
                hook = h;
                hookSeen = true;
            }

            @Override
            void frame(Draw d) {
                if (hook == null) return;
                int col = open ? 0x3CFF5AFF : 0xFF3C3CFF;
                d.box(hookX - 2, hookY - 1, hookZ - 2, hookX + 3, hookY + 3, hookZ + 3, col, Draw.EDGES | Draw.FACES);
            }

            @Override
            String text() {
                if (!live) return null;
                if (hook == null) return hookSeen ? "Cast your fishing rod" : "Cast your fishing rod into water";
                return open ? "Open water: treasure can be caught" : "Not open water: only fish and junk";
            }
        });
    }

    static void load() throws ReflectiveOperationException {
        LooksKit.load();
        LooksScan.load();
        if (hookOwner != null) return;
        String be = "net.minecraft.world.level.block.entity.";
        chestType = R.need(be + "ChestBlockEntity");
        trappedType = R.need(be + "TrappedChestBlockEntity");
        enderType = R.need(be + "EnderChestBlockEntity");
        barrelType = R.need(be + "BarrelBlockEntity");
        shulkerType = R.need(be + "ShulkerBoxBlockEntity");
        blockEntities = R.method(R.need("net.minecraft.world.level.chunk.LevelChunk"), "getBlockEntities");
        bePos = R.method(R.need(be + "BlockEntity"), "getBlockPos");
        Class<?> st = R.need("net.minecraft.world.level.block.state.BlockBehaviour$BlockStateBase");
        Class<?> getter = R.need("net.minecraft.world.level.BlockGetter");
        Class<?> pos = R.need("net.minecraft.core.BlockPos");
        Class<?> type = R.need("net.minecraft.world.entity.EntityType");
        Class<?> layer = R.need("net.minecraft.world.level.LightLayer");
        isValidSpawn = R.method(st, "isValidSpawn", getter, pos, type);
        fluidOf = R.method(st, "getFluidState");
        emptySpawn = R.method(R.need("net.minecraft.world.level.NaturalSpawner"), "isValidEmptySpawnBlock", getter, pos,
            R.need("net.minecraft.world.level.block.state.BlockState"), R.need("net.minecraft.world.level.material.FluidState"), type);
        brightness = R.method(R.need("net.minecraft.world.level.BlockAndLightGetter"), "getBrightness", layer, pos);
        zombie = R.sget("net.minecraft.world.entity.EntityTypes", "ZOMBIE");
        skyLayer = R.enumValue("net.minecraft.world.level.LightLayer", "SKY");
        blockLayer = R.enumValue("net.minecraft.world.level.LightLayer", "BLOCK");
        Class<?> mut = R.need("net.minecraft.core.BlockPos$MutableBlockPos");
        mutable = mut.getConstructor().newInstance();
        mutableSet = R.method(mut, "set", int.class, int.class, int.class);
        hookType = R.need("net.minecraft.world.entity.projectile.FishingHook");
        openNow = R.method(hookType, "calculateOpenWater", pos);
        openFlag = R.method(hookType, "isOpenWaterFishing");
        fFishing = R.field(LooksKit.player, "fishing");
        hookOwner = R.method(hookType, "getPlayerOwner");
    }

    private static void findChests() throws ReflectiveOperationException {
        Object p = LooksKit.me(), lvl = LooksKit.level();
        if (p == null || lvl == null) {
            chests = new double[0];
            return;
        }
        double px = LooksKit.x(p), py = LooksKit.y(p), pz = LooksKit.z(p);
        double r = chestRange, r2 = r * r;
        int cr = (int) Math.ceil(r / 16.0);
        int cx = (int) Math.floor(px) >> 4, cz = (int) Math.floor(pz) >> 4;
        List<double[]> found = new ArrayList<>();
        for (int dx = -cr; dx <= cr; dx++)
            for (int dz = -cr; dz <= cr; dz++) {
                Object chunk = LooksScan.chunk(lvl, cx + dx, cz + dz);
                if (chunk == null) continue;
                Map<?, ?> map = (Map<?, ?>) LooksKit.call(blockEntities, chunk);
                for (Object b : map.values()) {
                    int type = typeOf(b);
                    if (type < 0) continue;
                    int[] at = LooksKit.ints(LooksKit.call(bePos, b));
                    double ex = at[0] + 0.5 - px, ey = at[1] + 0.5 - py, ez = at[2] + 0.5 - pz;
                    double d = ex * ex + ey * ey + ez * ez;
                    if (d > r2) continue;
                    found.add(new double[] {d, at[0], at[1], at[2], type});
                }
            }
        found.sort((a, b) -> Double.compare(a[0], b[0]));
        int n = Math.min(300, found.size());
        double[] out = new double[n * 5];
        for (int i = 0; i < n; i++) {
            double[] f = found.get(i);
            out[i * 5] = f[1];
            out[i * 5 + 1] = f[2];
            out[i * 5 + 2] = f[3];
            out[i * 5 + 3] = f[4];
            out[i * 5 + 4] = f[0];
        }
        chests = out;
    }

    static int typeOf(Object b) {
        if (trappedType.isInstance(b)) return TRAPPED;
        if (chestType.isInstance(b)) return CHEST;
        if (enderType.isInstance(b)) return ENDER;
        if (barrelType.isInstance(b)) return BARREL;
        if (shulkerType.isInstance(b)) return SHULKER;
        return -1;
    }

    private static Object at(Object lvl, int x, int y, int z) throws ReflectiveOperationException {
        LooksKit.call(mutableSet, mutable, x, y, z);
        return LooksKit.state(lvl, mutable);
    }

    private static boolean air(Object lvl, Object s) throws ReflectiveOperationException {
        Boolean b = airOk.get(s);
        if (b == null) {
            b = LooksKit.is(emptySpawn, null, lvl, mutable, s, LooksKit.call(fluidOf, s), zombie);
            airOk.put(s, b);
        }
        return b;
    }

    private static boolean floor(Object lvl, Object s) throws ReflectiveOperationException {
        Boolean b = floorOk.get(s);
        if (b == null) {
            b = LooksKit.is(isValidSpawn, s, lvl, mutable, zombie);
            floorOk.put(s, b);
        }
        return b;
    }

    private static void spawnTick() throws ReflectiveOperationException {
        Object p = LooksKit.me(), lvl = LooksKit.level();
        if (p == null || lvl == null) return;
        if (lvl != spawnLevel) {
            spawnLevel = lvl;
            floorOk.clear();
            airOk.clear();
            spawnCursor = -1;
            spawnShown = new long[0];
        }
        if (spawnCursor < 0) {
            if (spawnRest-- > 0) return;
            spawnX = (int) Math.floor(LooksKit.x(p));
            spawnY = (int) Math.floor(LooksKit.y(p));
            spawnZ = (int) Math.floor(LooksKit.z(p));
            spawnR = (int) spawnRange;
            spawnCursor = 0;
            spawnNext.clear();
        }
        int r = spawnR, w = r * 2 + 1, total = w * w;
        long until = System.nanoTime() + 700_000L;
        while (spawnCursor < total && System.nanoTime() < until) {
            int c = spawnCursor++;
            int x = spawnX - r + c % w, z = spawnZ - r + c / w;
            int ddx = x - spawnX, ddz = z - spawnZ;
            if (ddx * ddx + ddz * ddz > r * r) continue;
            Object above = at(lvl, x, spawnY + r + 1, z);
            Object here = at(lvl, x, spawnY + r, z);
            boolean aboveOk = air(lvl, above), hereOk;
            for (int y = spawnY + r; y >= spawnY - r; y--) {
                LooksKit.call(mutableSet, mutable, x, y, z);
                hereOk = air(lvl, here);
                Object below = at(lvl, x, y - 1, z);
                if (aboveOk && hereOk && floor(lvl, below)) {
                    LooksKit.call(mutableSet, mutable, x, y, z);
                    int light = R.i(LooksKit.call(brightness, lvl, blockLayer, mutable));
                    if (light == 0) {
                        int sky = R.i(LooksKit.call(brightness, lvl, skyLayer, mutable));
                        if (spawnNext.size() < 3000) {
                            spawnNext.add(LooksScan.pack(x, y, z));
                            spawnNext.add(sky > 7 ? 1L : 0L);
                        }
                    }
                }
                aboveOk = hereOk;
                here = below;
            }
        }
        if (spawnCursor >= total) {
            long[] out = new long[spawnNext.size()];
            for (int i = 0; i < out.length; i++) out[i] = spawnNext.get(i);
            spawnShown = out;
            spawnCursor = -1;
            spawnRest = 10;
        }
    }
}
