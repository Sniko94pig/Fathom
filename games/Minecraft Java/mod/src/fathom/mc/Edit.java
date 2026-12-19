package fathom.mc;

import java.lang.reflect.Constructor;
import java.lang.reflect.Method;
import java.util.ArrayDeque;
import java.util.Arrays;
import java.util.Collections;
import java.util.Deque;
import java.util.Locale;
import java.util.Set;
import java.util.concurrent.ConcurrentLinkedQueue;

final class Edit {
    static final int MAX_BOX = 1_000_000;
    static final int FLAGS = 258;

    static volatile int[] c1, c2, s1, s2;
    static volatile Object dim1, dim2, sdim1, sdim2;
    static volatile boolean showBox = true;

    static volatile boolean brushOn, useHeld;
    static volatile int shape, mode;
    static volatile float size = 3, rate = 8;
    static volatile Object brushState;
    static volatile String brushName = "";

    static volatile String progress = "";
    static volatile int boxGen;

    private static final ConcurrentLinkedQueue<Job> JOBS = new ConcurrentLinkedQueue<>();
    private static final Deque<Change> UNDO = new ArrayDeque<>();
    private static final Deque<Change> STROKES = new ArrayDeque<>();
    private static volatile Copy clip;
    private static Job current;
    private static int strokeId;
    private static long lastStamp;
    private static boolean holding;
    private static int[] lastHit;
    private static Object strokeKind;
    private static boolean warned;

    private Edit() {
    }

    interface Job {
        boolean step(Object level, long until) throws ReflectiveOperationException;

        default Object dim() {
            return null;
        }

        default void failed() {
        }

        default String name() {
            return "";
        }
    }

    static final class Change {
        final Object dim;
        final int stroke;
        long[] pos = new long[256];
        Object[] state = new Object[256];
        Object[] tag = new Object[256];
        int n;

        Change(Object dim, int stroke) {
            this.dim = dim;
            this.stroke = stroke;
        }

        void add(long p, Object s, Object t) {
            if (n == pos.length) {
                int m = n * 2;
                pos = Arrays.copyOf(pos, m);
                state = Arrays.copyOf(state, m);
                tag = Arrays.copyOf(tag, m);
            }
            pos[n] = p;
            state[n] = s;
            tag[n] = t;
            n++;
        }
    }

    static final class Copy {
        int w, h, d;
        Object[] states;
        Object[] tags;
    }

    static final class Fast {
        static Method getState, getEntity, loaded, place, neighbours, posOf, save, access, isAir, getBlock, dimension, replaceable;
        static Constructor<?> input;
        static Object air;
        static volatile boolean ok;

        static synchronized void init() throws ReflectiveOperationException {
            if (ok) return;
            Class<?> level = R.need("net.minecraft.world.level.Level");
            Class<?> server = R.need("net.minecraft.server.level.ServerLevel");
            Class<?> pos = R.need("net.minecraft.core.BlockPos");
            Class<?> state = R.need("net.minecraft.world.level.block.state.BlockState");
            Class<?> in = R.need("net.minecraft.commands.arguments.blocks.BlockInput");
            Class<?> be = R.need("net.minecraft.world.level.block.entity.BlockEntity");
            Class<?> base = R.need("net.minecraft.world.level.block.state.BlockBehaviour$BlockStateBase");
            getState = R.method(level, "getBlockState", pos);
            getEntity = R.method(level, "getBlockEntity", pos);
            loaded = R.method(level, "isLoaded", pos);
            place = R.method(in, "place", server, pos, int.class);
            neighbours = R.method(server, "updateNeighboursOnBlockSet", pos, state);
            posOf = R.method(pos, "of", long.class);
            save = R.method(be, "saveWithFullMetadata", R.need("net.minecraft.core.HolderLookup$Provider"));
            access = R.method(level, "registryAccess");
            isAir = R.method(base, "isAir");
            getBlock = R.method(base, "getBlock");
            replaceable = R.method(base, "canBeReplaced");
            dimension = R.method(level, "dimension");
            input = in.getConstructor(state, Set.class, R.need("net.minecraft.nbt.CompoundTag"));
            air = R.call(R.sget("net.minecraft.world.level.block.Blocks", "AIR"), "defaultBlockState");
            ok = true;
        }
    }

    static long pack(int x, int y, int z) {
        return ((long) (x & 0x3FFFFFF) << 38) | ((long) (z & 0x3FFFFFF) << 12) | (y & 0xFFF);
    }

    static Object pos(long p) throws ReflectiveOperationException {
        if (!Fast.ok) Fast.init();
        return R.unwrap(() -> Fast.posOf.invoke(null, p));
    }

    static Object stateAt(Object level, long p) throws ReflectiveOperationException {
        if (!Fast.ok) Fast.init();
        Object bp = pos(p);
        return R.unwrap(() -> Fast.getState.invoke(level, bp));
    }

    static boolean air(Object state) throws ReflectiveOperationException {
        if (!Fast.ok) Fast.init();
        return R.b(R.unwrap(() -> Fast.isAir.invoke(state)));
    }

    static final class Writer {
        final Object level;
        final Change undo;
        final Object access;
        long[] changed = new long[512];
        Object[] old = new Object[512];
        int n;
        int skipped;

        Writer(Object level, Change undo) throws ReflectiveOperationException {
            this.level = level;
            this.undo = undo;
            this.access = R.unwrap(() -> Fast.access.invoke(level));
        }

        boolean put(long p, Object state, Object tag) throws ReflectiveOperationException {
            Object bp = pos(p);
            if (!R.b(R.unwrap(() -> Fast.loaded.invoke(level, bp)))) {
                skipped++;
                return false;
            }
            Object prev = R.unwrap(() -> Fast.getState.invoke(level, bp));
            if (prev == state && tag == null) return false;
            Object be = R.unwrap(() -> Fast.getEntity.invoke(level, bp));
            if (undo != null) undo.add(p, prev, be == null ? null : R.unwrap(() -> Fast.save.invoke(be, access)));
            Object in = R.unwrap(() -> Fast.input.newInstance(state, Collections.emptySet(), tag));
            R.unwrap(() -> Fast.place.invoke(in, level, bp, FLAGS));
            if (n == changed.length) {
                changed = Arrays.copyOf(changed, n * 2);
                old = Arrays.copyOf(old, n * 2);
            }
            changed[n] = p;
            old[n] = prev;
            n++;
            return true;
        }

        void flush() throws ReflectiveOperationException {
            for (int i = 0; i < n; i++) {
                Object bp = pos(changed[i]);
                Object o = old[i];
                R.unwrap(() -> Fast.neighbours.invoke(level, bp, o));
            }
            n = 0;
            Arrays.fill(old, null);
        }
    }

    static void serverTick(Object server) throws ReflectiveOperationException {
        if (current == null) current = JOBS.poll();
        if (current == null) return;
        Fast.init();
        long until = System.nanoTime() + 30_000_000L;
        while (current != null) {
            Object dim = current.dim();
            Object level = dim == null ? R.call(server, "overworld") : R.call(server, "getLevel", dim);
            boolean done;
            try {
                done = level == null || current.step(level, until);
            } catch (Throwable t) {
                Tools.problem(t);
                try {
                    current.failed();
                } catch (Throwable ignored) {
                }
                Tools.note("That did not finish, see the menu log");
                progress = "";
                done = true;
            }
            if (!done) return;
            current = JOBS.poll();
            if (System.nanoTime() > until) return;
        }
        progress = "";
    }

    static void clear() {
        JOBS.clear();
        current = null;
        UNDO.clear();
        STROKES.clear();
        clip = null;
        progress = "";
    }

    private static void push(Change c) {
        if (c == null || c.n == 0) return;
        UNDO.addLast(c);
        long total = 0;
        for (Change x : UNDO) total += x.n;
        while (UNDO.size() > 20 || (total > 8_000_000L && UNDO.size() > 1)) total -= UNDO.removeFirst().n;
    }

    private static void pushStroke(Change c) {
        if (c == null || c.n == 0) return;
        Change last = STROKES.peekLast();
        if (last != null && last.stroke == c.stroke && last.dim == c.dim) {
            for (int i = 0; i < c.n; i++) last.add(c.pos[i], c.state[i], c.tag[i]);
        } else STROKES.addLast(c);
        long total = 0;
        for (Change x : STROKES) total += x.n;
        while (STROKES.size() > 300 || (total > 4_000_000L && STROKES.size() > 1)) total -= STROKES.removeFirst().n;
    }

    static Object look(double reach) throws ReflectiveOperationException {
        Object m = Tools.mc;
        Object p = R.get(m, "player");
        if (p == null) return null;
        Object hit = R.get(m, "hitResult");
        if (hit == null || !String.valueOf(R.call(hit, "getType")).equals("BLOCK")) hit = R.call(p, "pick", reach, 1.0f, false);
        if (hit == null || !String.valueOf(R.call(hit, "getType")).equals("BLOCK")) return null;
        return hit;
    }

    static int[] lookAt(double reach, boolean front) throws ReflectiveOperationException {
        Object hit = look(reach);
        if (hit == null) return null;
        Object bp = R.call(hit, "getBlockPos");
        int x = R.i(R.call(bp, "getX")), y = R.i(R.call(bp, "getY")), z = R.i(R.call(bp, "getZ"));
        if (front) {
            Object dir = R.call(hit, "getDirection");
            x += R.i(R.call(dir, "getStepX"));
            y += R.i(R.call(dir, "getStepY"));
            z += R.i(R.call(dir, "getStepZ"));
        }
        return new int[] {x, y, z};
    }

    static Object dim() throws ReflectiveOperationException {
        Object level = R.get(Tools.mc, "level");
        return level == null ? null : R.call(level, "dimension");
    }

    static Object held() throws ReflectiveOperationException {
        Object p = R.get(Tools.mc, "player");
        if (p == null) return null;
        Object stack = R.call(p, "getMainHandItem");
        if (stack == null || R.b(R.call(stack, "isEmpty"))) return null;
        Object item = R.call(stack, "getItem");
        if (!R.is(item, "net.minecraft.world.item.BlockItem")) return null;
        return R.call(R.call(item, "getBlock"), "defaultBlockState");
    }

    static String name(Object state) {
        try {
            if (state == null) return "";
            return Tools.text(R.call(R.call(state, "getBlock"), "getName"));
        } catch (Throwable t) {
            return "";
        }
    }

    static Object parse(String text) throws ReflectiveOperationException {
        String t = text == null ? "" : text.trim().toLowerCase(Locale.ROOT);
        if (t.isEmpty()) return null;
        int br = t.indexOf('[');
        String head = (br < 0 ? t : t.substring(0, br)).trim().replace(' ', '_');
        String tail = br < 0 ? "" : t.substring(br).replace(" ", "");
        Object blocks = R.sget("net.minecraft.core.registries.BuiltInRegistries", "BLOCK");
        try {
            return R.scall("net.minecraft.commands.arguments.blocks.BlockStateParser", "parseForBlock", blocks, head + tail, Boolean.FALSE);
        } catch (RuntimeException e) {
            if (!e.getClass().getName().contains("CommandSyntaxException")) throw e;
        } catch (ReflectiveOperationException e) {
            if (!String.valueOf(e.getCause()).contains("CommandSyntaxException") && !e.getClass().getName().contains("Invocation")) throw e;
        }
        return null;
    }

    static Object parseState(String text) throws ReflectiveOperationException {
        Object r;
        try {
            r = parse(text);
        } catch (Throwable e) {
            r = null;
        }
        if (r != null) return R.call(r, "blockState");
        String t = text == null ? "" : text.trim().toLowerCase(Locale.ROOT).replace(' ', '_');
        if (t.isEmpty()) return null;
        Object id = R.scall("net.minecraft.resources.Identifier", "tryParse", t);
        if (id == null) return null;
        Object items = R.sget("net.minecraft.core.registries.BuiltInRegistries", "ITEM");
        Object item = R.call(items, "getValue", id);
        if (item != null && R.is(item, "net.minecraft.world.item.BlockItem")) return R.call(R.call(item, "getBlock"), "defaultBlockState");
        return null;
    }

    private static boolean own() {
        if (Tools.where == Tools.OWN) return true;
        Tools.note("Only works in your own world");
        return false;
    }

    private static int[][] box(boolean schem) throws ReflectiveOperationException {
        int[] a = schem ? s1 : c1, b = schem ? s2 : c2;
        Object da = schem ? sdim1 : dim1, db = schem ? sdim2 : dim2;
        if (a == null || b == null) {
            Tools.note("Set Corner 1 and Corner 2 first");
            return null;
        }
        Object here = dim();
        if (da != db || da != here) {
            Tools.note("Your corners are in another dimension");
            return null;
        }
        int[] lo = {Math.min(a[0], b[0]), Math.min(a[1], b[1]), Math.min(a[2], b[2])};
        int[] hi = {Math.max(a[0], b[0]), Math.max(a[1], b[1]), Math.max(a[2], b[2])};
        long n = (long) (hi[0] - lo[0] + 1) * (hi[1] - lo[1] + 1) * (hi[2] - lo[2] + 1);
        if (n > MAX_BOX) {
            Tools.note("The box is too big: at most 1,000,000 blocks");
            return null;
        }
        return new int[][] {lo, hi};
    }

    static void corner(int which) throws ReflectiveOperationException {
        int[] at = lookAt(160, false);
        if (at == null) {
            Tools.note("Look at a block first");
            return;
        }
        Object d = dim();
        if (which == 1) {
            c1 = at;
            dim1 = d;
        } else if (which == 2) {
            c2 = at;
            dim2 = d;
        } else if (which == 3) {
            s1 = at;
            sdim1 = d;
        } else {
            s2 = at;
            sdim2 = d;
        }
        boxGen++;
        Tools.note("Corner " + (which == 1 || which == 3 ? 1 : 2) + " set at " + at[0] + " " + at[1] + " " + at[2]);
    }

    static final class Fill implements Job {
        final Object dim;
        final int[] lo, hi;
        final Object state;
        final int kind;
        final Object match;
        final boolean keepProps;
        final String label;
        final Change undo;
        long i;
        final long total;

        Fill(Object dim, int[] lo, int[] hi, Object state, int kind, Object match, boolean keepProps, String label) {
            this.dim = dim;
            this.lo = lo;
            this.hi = hi;
            this.state = state;
            this.kind = kind;
            this.match = match;
            this.keepProps = keepProps;
            this.label = label;
            this.undo = new Change(dim, 0);
            this.total = (long) (hi[0] - lo[0] + 1) * (hi[1] - lo[1] + 1) * (hi[2] - lo[2] + 1);
        }

        @Override
        public Object dim() {
            return dim;
        }

        @Override
        public void failed() {
            if (undo.n > 0) push(undo);
        }

        @Override
        public boolean step(Object level, long until) throws ReflectiveOperationException {
            Writer w = new Writer(level, undo);
            int sx = hi[0] - lo[0] + 1, sz = hi[2] - lo[2] + 1;
            int k = 0;
            while (i < total) {
                if ((++k & 255) == 0 && System.nanoTime() > until) break;
                int x = (int) (i % sx), z = (int) ((i / sx) % sz), y = (int) (i / ((long) sx * sz));
                i++;
                int ax = lo[0] + x, ay = lo[1] + y, az = lo[2] + z;
                boolean edgeX = ax == lo[0] || ax == hi[0], edgeZ = az == lo[2] || az == hi[2], edgeY = ay == lo[1] || ay == hi[1];
                Object put = state;
                if (kind == 1 && !(edgeX || edgeZ)) continue;
                if (kind == 2 && !(edgeX || edgeZ || edgeY)) put = Fast.air;
                long p = pack(ax, ay, az);
                if (kind == 3) {
                    Object bp = pos(p);
                    if (!R.b(R.unwrap(() -> Fast.loaded.invoke(level, bp)))) {
                        w.skipped++;
                        continue;
                    }
                    Object cur = R.unwrap(() -> Fast.getState.invoke(level, bp));
                    if (!matches(cur, match)) continue;
                    if (keepProps) put = R.call(R.call(state, "getBlock"), "withPropertiesOf", cur);
                }
                w.put(p, put, null);
            }
            w.flush();
            if (i < total) {
                progress = label + " " + (int) (i * 100 / total) + "%";
                return false;
            }
            push(undo);
            Tools.note(label + " done: " + undo.n + " blocks changed" + (w.skipped > 0 ? ", " + w.skipped + " were too far away" : ""));
            return true;
        }
    }

    static boolean matches(Object cur, Object match) throws ReflectiveOperationException {
        Object want = R.call(match, "blockState");
        if (R.call(cur, "getBlock") != R.call(want, "getBlock")) return false;
        Object props = R.call(match, "properties");
        if (props instanceof java.util.Map)
            for (java.util.Map.Entry<?, ?> e : ((java.util.Map<?, ?>) props).entrySet())
                if (!java.util.Objects.equals(R.call(cur, "getValue", e.getKey()), e.getValue())) return false;
        return true;
    }

    static void fill(int kind, Object state, String label) throws ReflectiveOperationException {
        if (!own()) return;
        int[][] b = box(false);
        if (b == null) return;
        if (state == null) {
            Tools.note("Hold a block first");
            return;
        }
        JOBS.add(new Fill(dim(), b[0], b[1], state, kind, null, false, label));
        Tools.note(label + " started");
    }

    static void replace(String from, String to) throws ReflectiveOperationException {
        if (!own()) return;
        int[][] b = box(false);
        if (b == null) return;
        Object match = parse(from);
        if (match == null) {
            Tools.note(from == null || from.trim().isEmpty() ? "Type the block to replace first" : "No block called " + from.trim());
            return;
        }
        Object with;
        if (to == null || to.trim().isEmpty()) {
            with = held();
            if (with == null) {
                Tools.note("Type the new block, or hold one");
                return;
            }
        } else {
            with = parseState(to);
            if (with == null) {
                Tools.note("No block called " + to.trim());
                return;
            }
        }
        JOBS.add(new Fill(dim(), b[0], b[1], with, 3, match, to == null || !to.contains("["), "Replace"));
        Tools.note("Replace started");
    }

    static final class CopyJob implements Job {
        final Object dim;
        final int[] lo, hi;
        final Copy out = new Copy();
        final boolean save;
        final String saveName;
        long i, far;
        final long total;

        CopyJob(Object dim, int[] lo, int[] hi, boolean save, String saveName) {
            this.dim = dim;
            this.lo = lo;
            this.hi = hi;
            this.save = save;
            this.saveName = saveName;
            out.w = hi[0] - lo[0] + 1;
            out.h = hi[1] - lo[1] + 1;
            out.d = hi[2] - lo[2] + 1;
            total = (long) out.w * out.h * out.d;
            out.states = new Object[(int) total];
            out.tags = new Object[(int) total];
        }

        @Override
        public Object dim() {
            return dim;
        }

        @Override
        public boolean step(Object level, long until) throws ReflectiveOperationException {
            Object access = R.unwrap(() -> Fast.access.invoke(level));
            int k = 0;
            while (i < total) {
                if ((++k & 1023) == 0 && System.nanoTime() > until) break;
                int idx = (int) i;
                int x = idx % out.w, z = (idx / out.w) % out.d, y = idx / (out.w * out.d);
                i++;
                Object bp = pos(pack(lo[0] + x, lo[1] + y, lo[2] + z));
                if (!R.b(R.unwrap(() -> Fast.loaded.invoke(level, bp)))) {
                    far++;
                    continue;
                }
                out.states[idx] = R.unwrap(() -> Fast.getState.invoke(level, bp));
                Object be = R.unwrap(() -> Fast.getEntity.invoke(level, bp));
                if (be != null) out.tags[idx] = R.unwrap(() -> Fast.save.invoke(be, access));
            }
            if (i < total) {
                progress = "Copy " + (int) (i * 100 / total) + "%";
                return false;
            }
            if (save) Builds.saved(out, saveName);
            else {
                clip = out;
                Tools.note("Copied " + (total - far) + " blocks" + (far > 0 ? " (" + far + " were too far away and left out)" : "") + ". Look where it should go and press Paste");
            }
            return true;
        }
    }

    static void copy() throws ReflectiveOperationException {
        if (!own()) return;
        int[][] b = box(false);
        if (b == null) return;
        JOBS.add(new CopyJob(dim(), b[0], b[1], false, null));
    }

    static void saveBox(String name) throws ReflectiveOperationException {
        int[][] b = box(true);
        if (b == null) return;
        if (Tools.where == Tools.OWN) {
            JOBS.add(new CopyJob(dim(), b[0], b[1], true, name));
            return;
        }
        if (reading != null) {
            Tools.note("Still saving the last build, wait a moment");
            return;
        }
        Copy out = new Copy();
        int[] lo = b[0], hi = b[1];
        out.w = hi[0] - lo[0] + 1;
        out.h = hi[1] - lo[1] + 1;
        out.d = hi[2] - lo[2] + 1;
        int total = out.w * out.h * out.d;
        out.states = new Object[total];
        out.tags = new Object[total];
        readLo = lo;
        readName = name;
        readDim = dim();
        readAt = 0;
        readFar = 0;
        reading = out;
    }

    private static volatile Copy reading;
    private static int[] readLo;
    private static String readName;
    private static Object readDim;
    private static int readAt, readFar;

    static void clientTick(Object level) throws ReflectiveOperationException {
        Copy out = reading;
        if (out == null) return;
        if (level == null || dim() != readDim) {
            reading = null;
            Tools.note("Saving stopped because you left the world");
            return;
        }
        Fast.init();
        long until = System.nanoTime() + 4_000_000L;
        int total = out.states.length, k = 0;
        int[] lo = readLo;
        while (readAt < total) {
            if ((++k & 255) == 0 && System.nanoTime() > until) break;
            int idx = readAt++;
            int x = idx % out.w, z = (idx / out.w) % out.d, y = idx / (out.w * out.d);
            Object bp = pos(pack(lo[0] + x, lo[1] + y, lo[2] + z));
            if (!R.b(R.unwrap(() -> Fast.loaded.invoke(level, bp)))) {
                readFar++;
                continue;
            }
            out.states[idx] = R.unwrap(() -> Fast.getState.invoke(level, bp));
        }
        if (readAt < total) {
            progress = "Saving " + (int) ((long) readAt * 100 / total) + "%";
            return;
        }
        reading = null;
        progress = "";
        if (readFar > 0) Tools.note(readFar + " blocks were too far away to see and were left out");
        Builds.saved(out, readName);
    }

    static final class Paste implements Job {
        final Object dim;
        final int[] at;
        final Copy c;
        final Change undo;
        long i;
        final long total;
        final String label;

        Paste(Object dim, int[] at, Copy c, String label) {
            this.dim = dim;
            this.at = at;
            this.c = c;
            this.label = label;
            undo = new Change(dim, 0);
            total = (long) c.w * c.h * c.d;
        }

        @Override
        public Object dim() {
            return dim;
        }

        @Override
        public void failed() {
            if (undo.n > 0) push(undo);
        }

        @Override
        public boolean step(Object level, long until) throws ReflectiveOperationException {
            Writer w = new Writer(level, undo);
            int k = 0;
            while (i < total) {
                int idx = (int) i;
                i++;
                Object s = c.states[idx];
                if (s == null) continue;
                int x = idx % c.w, z = (idx / c.w) % c.d, y = idx / (c.w * c.d);
                w.put(pack(at[0] + x, at[1] + y, at[2] + z), s, c.tags == null ? null : c.tags[idx]);
                if ((++k & 255) == 0 && System.nanoTime() > until) break;
            }
            w.flush();
            if (i < total) {
                progress = label + " " + (int) (i * 100 / total) + "%";
                return false;
            }
            push(undo);
            Tools.note(label + " done: " + undo.n + " blocks changed" + (w.skipped > 0 ? ", " + w.skipped + " were too far away" : ""));
            return true;
        }
    }

    static void paste() throws ReflectiveOperationException {
        if (!own()) return;
        Copy c = clip;
        if (c == null) {
            Tools.note("Copy something first");
            return;
        }
        int[] at = lookAt(160, true);
        if (at == null) {
            Tools.note("Look at a block first");
            return;
        }
        JOBS.add(new Paste(dim(), at, c, "Paste"));
        Tools.note("Pasting");
    }

    static void pasteBuild(Object dim, int[] at, Copy c) {
        JOBS.add(new Paste(dim, at, c, "Paste instantly"));
    }

    static void undo(boolean brush, boolean all) {
        if (!own()) return;
        JOBS.add(new Restore(brush, all));
    }

    static final class Restore implements Job {
        final boolean brush, all;
        Change c;
        int i;
        int skipped;
        boolean started;

        Restore(boolean brush, boolean all) {
            this.brush = brush;
            this.all = all;
        }

        @Override
        public Object dim() {
            Deque<Change> q = brush ? STROKES : UNDO;
            Change x = c != null ? c : q.peekLast();
            return x == null ? null : x.dim;
        }

        @Override
        public boolean step(Object level, long until) throws ReflectiveOperationException {
            Deque<Change> q = brush ? STROKES : UNDO;
            if (!started) {
                started = true;
                if (q.isEmpty()) {
                    Tools.note(brush ? "Nothing to take back from the brush" : "Nothing to undo");
                    return true;
                }
            }
            while (true) {
                if (c == null) {
                    c = q.peekLast();
                    if (c == null) break;
                    i = c.n - 1;
                }
                if (R.call(level, "dimension") != c.dim) return false;
                Writer w = new Writer(level, null);
                int k = 0;
                while (i >= 0) {
                    int at = i--;
                    w.put(c.pos[at], c.state[at], c.tag[at]);
                    if ((++k & 255) == 0 && System.nanoTime() > until) break;
                }
                w.flush();
                skipped += w.skipped;
                if (i >= 0) {
                    progress = "Undo";
                    return false;
                }
                q.removeLastOccurrence(c);
                c = null;
                if (!all || q.isEmpty()) break;
                if (System.nanoTime() > until) return false;
            }
            Tools.note((brush ? (all ? "Took back everything you painted" : "Took back your last stroke") : "Undone")
                    + (skipped > 0 ? ", some blocks were too far away" : ""));
            return true;
        }
    }

    static void brushTick(Object m) throws ReflectiveOperationException {
        boolean own = Tools.where == Tools.OWN;
        Object options = R.get(m, "options");
        Object use = R.get(options, "keyUse");
        boolean screen = Tools.screen(m);
        boolean down = R.b(R.call(use, "isDown"));
        if (!brushOn || !own || screen || R.get(m, "player") == null) {
            holding = false;
            return;
        }
        if (!down) {
            holding = false;
            return;
        }
        while (R.b(R.call(use, "consumeClick"))) {
        }
        R.set(m, "rightClickDelay", 4);
        long now = System.currentTimeMillis();
        boolean fresh = !holding;
        if (fresh) {
            holding = true;
            strokeId++;
            lastHit = null;
            warned = false;
        }
        if (now - lastStamp < (long) (1000f / Math.max(1f, Math.min(20f, rate)))) return;
        int[] hit = lookAt(160, false);
        if (hit == null) return;
        if (!fresh && lastHit != null && Arrays.equals(hit, lastHit)) return;
        if (fresh) {
            Object level = R.get(m, "level");
            Fast.init();
            strokeKind = R.call(stateAt(level, pack(hit[0], hit[1], hit[2])), "getBlock");
        }
        Object block = mode == 5 ? null : useHeld ? held() : brushState;
        if (block == null && mode != 4 && mode != 5) {
            if (!warned) {
                warned = true;
                Tools.note(useHeld ? "Hold a block first, or pick one for the brush" : "Pick a block for the brush first");
            }
            return;
        }
        lastStamp = now;
        lastHit = hit;
        JOBS.add(new Stamp(dim(), hit, block, mode, shape, Math.max(0, Math.min(7, Math.round(size) / 2)), strokeId, strokeKind));
    }

    static int span(int r, int a) {
        int w2 = r * r - a * a;
        return w2 < 0 ? -1 : (int) Math.floor(Math.sqrt(w2) + 0.25);
    }

    static final class Stamp implements Job {
        final Object dim;
        final int[] c;
        final Object block;
        final int mode, shape, r, stroke;
        final Object kind;

        Stamp(Object dim, int[] c, Object block, int mode, int shape, int r, int stroke, Object kind) {
            this.dim = dim;
            this.c = c;
            this.block = block;
            this.mode = mode;
            this.shape = shape;
            this.r = r;
            this.stroke = stroke;
            this.kind = kind;
        }

        @Override
        public Object dim() {
            return dim;
        }

        @Override
        public boolean step(Object level, long until) throws ReflectiveOperationException {
            Change undo = new Change(dim, stroke);
            Writer w = new Writer(level, undo);
            Object put = mode == 5 ? Fast.air : block;
            if (mode == 3) {
                for (int dz = -r; dz <= r; dz++)
                    for (int dx = -r; dx <= r; dx++) {
                        if (shape != 1 && span(r, dz) < Math.abs(dx)) continue;
                        for (int dy = r; dy >= -r; dy--) {
                            int x = c[0] + dx, y = c[1] + dy, z = c[2] + dz;
                            Object here = stateAt(level, pack(x, y, z));
                            if (!solid(here)) continue;
                            Object above = stateAt(level, pack(x, y + 1, z));
                            if (air(above)) w.put(pack(x, y + 1, z), put, null);
                            if (!solid(above)) break;
                        }
                    }
            } else if (mode == 4) {
                for (int dz = -r; dz <= r; dz++) {
                    int wd = shape == 1 ? r : span(r, dz);
                    if (wd < 0) continue;
                    for (int dx = -wd; dx <= wd; dx++) {
                        for (int dy = 1; dy <= r; dy++) w.put(pack(c[0] + dx, c[1] + dy, c[2] + dz), Fast.air, null);
                        if (block != null)
                            for (int dy = -r; dy <= 0; dy++) w.put(pack(c[0] + dx, c[1] + dy, c[2] + dz), block, null);
                    }
                }
            } else {
                for (int dy = -r; dy <= r; dy++)
                    for (int dz = -r; dz <= r; dz++)
                        for (int dx = -r; dx <= r; dx++) {
                            if (!inside(dx, dy, dz)) continue;
                            long p = pack(c[0] + dx, c[1] + dy, c[2] + dz);
                            if (mode == 1 && !air(stateAt(level, p))) continue;
                            if (mode == 2) {
                                if (kind == null || R.call(stateAt(level, p), "getBlock") != kind) continue;
                            }
                            w.put(p, put, null);
                        }
            }
            w.flush();
            pushStroke(undo);
            return true;
        }

        boolean inside(int dx, int dy, int dz) {
            switch (shape) {
                case 1:
                    return true;
                case 2:
                    return span(r, dz) >= Math.abs(dx);
                case 3:
                    return dy == 0 && span(r, dz) >= Math.abs(dx);
                default:
                    return dx * dx + dy * dy + dz * dz <= r * r + r;
            }
        }
    }

    static boolean solid(Object state) throws ReflectiveOperationException {
        return !air(state) && !R.b(R.call(state, "canBeReplaced")) && !R.b(R.call(state, "liquid"));
    }

    static void brushPick(String id) throws ReflectiveOperationException {
        Object s = parseState(id);
        if (s == null && "minecraft:air".equals(id)) s = R.call(R.sget("net.minecraft.world.level.block.Blocks", "AIR"), "defaultBlockState");
        if (s == null) {
            Tools.note("No block called " + id);
            return;
        }
        brushState = s;
        brushName = air(s) ? "Air" : name(s);
        useHeld = false;
        Tools.note("The brush paints with " + brushName + ". Turn on Brush on and hold your place button");
    }

    static void left() {
        holding = false;
        reading = null;
    }
}
