package fathom.mc;

import java.io.File;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.Path;
import java.nio.file.StandardCopyOption;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.BitSet;
import java.util.Comparator;
import java.util.HashMap;
import java.util.LinkedHashMap;
import java.util.List;
import java.util.Locale;
import java.util.Map;
import java.util.concurrent.ConcurrentHashMap;
import java.util.stream.Stream;
import java.util.zip.CRC32;

final class Builds {
    static final class Entry {
        String id, name, format, desc;
        Path file;
        long size, time;
        int w, h, d, solid;
    }

    static final class Plan {
        Entry entry;
        Schem schem;
        Object[] base;
        Object[] states;
        Object[] items;
        boolean[] second;
        int[] colors;
        int rot;
        boolean mirror;
        int W, H, D;
        int unknown;
        Object dim;
        int ox, oy, oz;
        boolean locked, placed;
    }

    static volatile int gen;
    static volatile boolean easy, auto, hudOn = true, check = true, step;
    static volatile float speed = 6, layerShow = 0, opacity = 50;

    private static volatile List<Entry> list = new ArrayList<>();
    private static final Map<String, Entry> CACHE = new ConcurrentHashMap<>();
    private static volatile Plan plan;
    private static volatile Plan loaded;
    private static volatile String loadNote;
    private static Thread loader;
    private static volatile boolean rescan;

    private static int[] lastOrigin;
    private static boolean ghostSent;
    private static long lastHash;
    private static long scanIndex;
    private static int scanDone, scanWrong, scanTurned, scanExtra, scanMissing, scanLayer;
    private static Map<Object, long[]> scanNeeds = new HashMap<>();
    private static volatile String hudJson = "";
    private static int tickCount;
    private static double budget;
    private static long lastPlace, lastHotbarNote;
    private static final Map<Object, String> NAMES = new HashMap<>();
    private static final Map<String, Integer> COLORS = new ConcurrentHashMap<>();

    private Builds() {
    }

    static Path folder() {
        try {
            Object m = Tools.mc;
            File g = (File) R.get(m, "gameDirectory");
            return g.toPath().resolve("schematics");
        } catch (Throwable t) {
            Path d = Tools.dir;
            return d == null ? Path.of("schematics") : d.resolveSibling("schematics");
        }
    }

    static void start() {
        reload(false);
    }

    static boolean locked() {
        Plan p = plan;
        return p != null && p.locked;
    }

    static boolean drawing() {
        return plan != null && ghostSent;
    }

    static float alpha() {
        return Math.max(0.1f, Math.min(1f, opacity / 100f));
    }

    static String json() {
        StringBuilder b = new StringBuilder("{\"builds\":[");
        boolean first = true;
        for (Entry e : list) {
            if (!first) b.append(',');
            first = false;
            b.append("{\"id\":").append(Json.quote("schem_" + e.id)).append(",\"name\":").append(Json.quote(e.name));
            b.append(",\"cat\":\"My builds\",\"desc\":").append(Json.quote(e.desc)).append('}');
        }
        return b.append("]}").toString();
    }

    static void reload(boolean tell) {
        synchronized (Builds.class) {
            rescan = true;
            if (loader != null && loader.isAlive()) return;
            loader = new Thread(() -> scan(tell), "Fathom builds");
            loader.setDaemon(true);
            loader.setPriority(Thread.MIN_PRIORITY);
            loader.start();
        }
    }

    private static void scan(boolean tell) {
        while (true) {
            synchronized (Builds.class) {
                if (!rescan) {
                    loader = null;
                    return;
                }
                rescan = false;
            }
            Path root = folder();
            List<Entry> out = new ArrayList<>();
            int bad = 0;
            try {
                Files.createDirectories(root);
                List<Path> files = new ArrayList<>();
                try (Stream<Path> s = Files.walk(root, 4)) {
                    s.filter(Files::isRegularFile).filter(p -> SchemRead.known(p.getFileName().toString())).limit(2000).forEach(files::add);
                }
                files.sort(Comparator.comparing(p -> p.getFileName().toString().toLowerCase(Locale.ROOT)));
                for (Path f : files) {
                    try {
                        Entry e = entry(root, f);
                        if (e != null) out.add(e);
                    } catch (Throwable t) {
                        bad++;
                    }
                }
            } catch (Throwable t) {
                Tools.problem(t);
            }
            list = out;
            gen++;
            if (tell)
                Tools.note(out.isEmpty() ? "No builds found in My builds folder"
                                         : "Loaded " + out.size() + (out.size() == 1 ? " build" : " builds") + (bad > 0 ? ", " + bad + " could not be read" : ""));
        }
    }

    private static Entry entry(Path root, Path f) throws Exception {
        String key = f.toAbsolutePath().toString();
        long size = Files.size(f), time = Files.getLastModifiedTime(f).toMillis();
        Entry old = CACHE.get(key);
        if (old != null && old.size == size && old.time == time) return old;
        Schem s = SchemRead.read(f);
        Entry e = new Entry();
        CRC32 crc = new CRC32();
        crc.update(root.relativize(f).toString().toLowerCase(Locale.ROOT).getBytes(StandardCharsets.UTF_8));
        e.id = Long.toHexString(crc.getValue());
        e.file = f;
        e.size = size;
        e.time = time;
        e.name = s.name == null || s.name.isEmpty() ? f.getFileName().toString() : s.name;
        e.format = s.format == null ? "" : s.format;
        e.w = s.w;
        e.h = s.h;
        e.d = s.d;
        e.solid = s.solid;
        String file = f.getFileName().toString();
        e.desc = (e.format.isEmpty() ? file : e.format + " file " + file) + ", " + String.format(Locale.ROOT, "%,d", s.solid) + " blocks"
                + (s.author != null && !s.author.isEmpty() ? ", made by " + s.author : "") + "\n\nSize: " + s.w + " x " + s.d + " blocks, " + s.h + " high";
        picture(e, s);
        CACHE.put(key, e);
        return e;
    }

    private static void picture(Entry e, Schem s) {
        try {
            Path dir = Pictures.folder;
            if (dir == null) {
                Path base = Tools.dir;
                if (base == null) return;
                dir = base.resolve("pictures").resolve(Tools.version.replaceAll("[^A-Za-z0-9._-]", "_"));
            }
            Files.createDirectories(dir);
            Path p = dir.resolve("schem_" + e.id + ".png");
            int[] colors = new int[s.palette.size()];
            Icons icons = Pictures.icons();
            for (int i = 0; i < colors.length; i++) colors[i] = color(icons, s.palette.get(i));
            int[] px = Icons.voxels(s.w, s.h, s.d, s.cells, colors, 64);
            if (px == null) return;
            byte[] png = Png.encode(px, 64, 64);
            Path tmp = dir.resolve("schem_" + e.id + ".png.tmp");
            Files.write(tmp, png);
            Files.move(tmp, p, StandardCopyOption.REPLACE_EXISTING);
            Pictures.gen++;
        } catch (Throwable t) {
            Tools.problem(t);
        }
    }

    private static int color(Icons icons, String state) {
        if (state == null || state.isEmpty() || state.equals("minecraft:air")) return 0;
        int b = state.indexOf('[');
        String id = b < 0 ? state : state.substring(0, b);
        if (id.startsWith("#legacy")) return 0xFF8A8A8A;
        Integer c = COLORS.get(id);
        if (c == null) {
            int v;
            try {
                v = icons.blockColor(id);
            } catch (Throwable t) {
                v = 0;
            }
            if ((v >>> 24) == 0) v = 0xFF8A8A8A;
            c = v;
            COLORS.put(id, c);
        }
        return c;
    }

    static void command(String id, Object v, Map<?, ?> c) throws ReflectiveOperationException {
        boolean on = Boolean.TRUE.equals(v);
        float num = (float) R.d(v);
        switch (id) {
            case "schematic_folder": {
                Path f = folder();
                try {
                    Files.createDirectories(f);
                } catch (Exception ignored) {
                }
                Object os = R.scall("net.minecraft.util.Util", "getPlatform");
                R.call(os, "openPath", f);
                Tools.note("Put your build files in this folder, then press Load my builds");
                break;
            }
            case "schematic_reload":
                reload(true);
                break;
            case "schematic_show": {
                String item = String.valueOf(c.get("item"));
                String key = item.startsWith("schem_") ? item.substring(6) : item;
                for (Entry e : list)
                    if (e.id.equals(key)) {
                        load(e, 0, false, null, false);
                        return;
                    }
                Tools.note("That build was not found, press Load my builds");
                break;
            }
            case "schematic_lock": {
                Plan p = plan;
                if (p == null) {
                    Tools.note("Pick a build first");
                    break;
                }
                p.locked = !p.locked;
                if (p.locked) {
                    p.placed = true;
                    p.dim = Edit.dim();
                    save(p);
                    Tools.note("Put down. Build it with your own blocks, or use Easy place or Auto build");
                } else Tools.note("The ghost follows where you look again");
                changed();
                break;
            }
            case "schematic_rotate":
                turn(true);
                break;
            case "schematic_mirror":
                turn(false);
                break;
            case "schematic_back":
                back();
                break;
            case "schematic_clear":
                plan = null;
                clearGhost();
                Tools.note("The ghost is hidden. Put it back brings it back");
                break;
            case "schematic_up":
                move(0, 1, 0);
                break;
            case "schematic_down":
                move(0, -1, 0);
                break;
            case "schematic_away":
            case "schematic_closer":
            case "schematic_left":
            case "schematic_right":
                moveFacing(id);
                break;
            case "schematic_easy":
                easy = on;
                break;
            case "schematic_auto":
                auto = on;
                if (on && plan != null && !plan.locked) Tools.note("Put the ghost down first, then Auto build starts");
                break;
            case "schematic_speed":
                speed = Math.max(1f, Math.min(20f, num));
                break;
            case "schematic_paste":
                paste();
                break;
            case "schematic_hud":
                hudOn = on;
                break;
            case "schematic_check":
                check = on;
                changed();
                break;
            case "schematic_step":
                step = on;
                changed();
                break;
            case "schematic_layer":
                layerShow = Math.max(0f, Math.min(128f, num));
                changed();
                break;
            case "schematic_opacity":
                opacity = Math.max(10f, Math.min(100f, num));
                break;
            case "schem_corner1":
                Edit.corner(3);
                break;
            case "schem_corner2":
                Edit.corner(4);
                break;
            case "schematic_save": {
                List<?> in = Tools.list(c.get("inputs"));
                String name = in.isEmpty() || in.get(0) == null ? "" : String.valueOf(in.get(0)).trim();
                if (name.isEmpty()) {
                    Tools.note("Type a name first");
                    break;
                }
                Edit.saveBox(name);
                break;
            }
            default:
                break;
        }
    }

    private static void changed() {
        scanIndex = 0;
        lastMin = NONE;
        ghostSent = false;
        lastOrigin = null;
    }

    private static void clearGhost() {
        ghostSent = false;
        lastOrigin = null;
        hudJson = "";
        try {
            Overlay.ghost(0, 0, 0, new int[0]);
        } catch (UnsatisfiedLinkError ignored) {
        }
    }

    private static void load(Entry e, int rot, boolean mirror, int[] at, boolean lock) {
        Thread t = new Thread(() -> {
            try {
                Schem s = SchemRead.read(e.file);
                Plan p = new Plan();
                p.entry = e;
                p.schem = s;
                p.rot = rot;
                p.mirror = mirror;
                resolve(p);
                if (at != null) {
                    p.ox = at[0];
                    p.oy = at[1];
                    p.oz = at[2];
                    p.locked = lock;
                    p.placed = lock;
                }
                loaded = p;
            } catch (Throwable x) {
                loadNote = "Could not read " + e.name + ": " + (x.getMessage() == null ? "the file is broken" : x.getMessage());
            }
        }, "Fathom build load");
        t.setDaemon(true);
        t.start();
    }

    private static void resolve(Plan p) throws ReflectiveOperationException {
        Schem s = p.schem;
        int n = s.palette.size();
        p.base = new Object[n];
        int current = currentVersion();
        int unknown = 0;
        for (int i = 0; i < n; i++) {
            String name = s.palette.get(i);
            if (name == null || name.isEmpty()) continue;
            Object st = state(name, s.dataVersion, current);
            if (st == null) unknown++;
            else if ("Bedrock structure".equals(s.format)) st = keep(st);
            p.base[i] = st;
        }
        p.unknown = unknown;
        orient(p);
        p.colors = colorsOf(p);
    }

    private static Object keep(Object st) {
        try {
            Object def = R.call(R.call(st, "getBlock"), "getStateDefinition");
            Object prop = R.call(def, "getProperty", "persistent");
            if (prop != null && R.is(prop, "net.minecraft.world.level.block.state.properties.BooleanProperty")) return R.call(st, "setValue", prop, Boolean.TRUE);
        } catch (Throwable ignored) {
        }
        return st;
    }

    private static int currentVersion() {
        try {
            Object v = R.scall("net.minecraft.SharedConstants", "getCurrentVersion");
            return R.i(R.call(R.call(v, "dataVersion"), "version"));
        } catch (Throwable t) {
            return 0;
        }
    }

    static Object state(String name, int dataVersion, int current) {
        try {
            Object blocks = R.sget("net.minecraft.core.registries.BuiltInRegistries", "BLOCK");
            if (name.equals("minecraft:air")) return Tools.air();
            Object tag;
            int from = dataVersion;
            if (name.startsWith("#legacy:")) {
                String[] p = name.split(":");
                int id = Integer.parseInt(p[1]), meta = Integer.parseInt(p[2]);
                Object dyn = R.scall("net.minecraft.util.datafix.fixes.BlockStateData", "getTag", (id << 4) | meta);
                tag = dyn == null ? null : R.call(dyn, "getValue");
                from = 1343;
            } else {
                tag = R.make("net.minecraft.nbt.CompoundTag");
                int b = name.indexOf('[');
                R.call(tag, "putString", "Name", b < 0 ? name : name.substring(0, b));
                if (b >= 0) {
                    Object props = R.make("net.minecraft.nbt.CompoundTag");
                    String inside = name.substring(b + 1, name.endsWith("]") ? name.length() - 1 : name.length());
                    for (String part : inside.split(",")) {
                        int q = part.indexOf('=');
                        if (q > 0) R.call(props, "putString", part.substring(0, q), part.substring(q + 1));
                    }
                    R.call(tag, "put", "Properties", props);
                }
            }
            if (tag == null || !R.is(tag, "net.minecraft.nbt.CompoundTag")) return null;
            if (from > 0 && current > 0 && from < current) {
                Object ops = R.sget("net.minecraft.nbt.NbtOps", "INSTANCE");
                Object dyn = R.make("com.mojang.serialization.Dynamic", ops, tag);
                Object fixer = R.scall("net.minecraft.util.datafix.DataFixers", "getDataFixer");
                Object ref = R.sget("net.minecraft.util.datafix.fixes.References", "BLOCK_STATE");
                Object out = R.call(fixer, "update", ref, dyn, from, current);
                Object v = out == null ? null : R.call(out, "getValue");
                if (v != null && R.is(v, "net.minecraft.nbt.CompoundTag")) tag = v;
            }
            Object nameTag = R.call(tag, "getStringOr", "Name", "");
            Object rid = R.scall("net.minecraft.resources.Identifier", "tryParse", String.valueOf(nameTag));
            if (rid == null || !R.b(R.call(blocks, "containsKey", rid))) return null;
            return R.scall("net.minecraft.nbt.NbtUtils", "readBlockState", blocks, tag);
        } catch (Throwable t) {
            return null;
        }
    }

    private static void orient(Plan p) throws ReflectiveOperationException {
        Schem s = p.schem;
        boolean side = (p.rot & 1) == 1;
        p.W = side ? s.d : s.w;
        p.D = side ? s.w : s.d;
        p.H = s.h;
        Object mirror = R.sget("net.minecraft.world.level.block.Mirror", "FRONT_BACK");
        String[] rots = {"NONE", "CLOCKWISE_90", "CLOCKWISE_180", "COUNTERCLOCKWISE_90"};
        Object rot = R.sget("net.minecraft.world.level.block.Rotation", rots[p.rot & 3]);
        p.states = new Object[p.base.length];
        p.items = new Object[p.base.length];
        p.second = new boolean[p.base.length];
        for (int i = 0; i < p.base.length; i++) {
            Object st = p.base[i];
            if (st == null) continue;
            if (p.mirror) st = R.call(st, "mirror", mirror);
            st = R.call(st, "rotate", rot);
            p.states[i] = st;
            String text = String.valueOf(st);
            p.second[i] = text.contains("half=upper") || text.contains("part=head") && R.is(R.call(st, "getBlock"), "net.minecraft.world.level.block.BedBlock");
            if (!Edit.air(st)) {
                Object item = R.call(R.call(st, "getBlock"), "asItem");
                if (item != null && !Items.key(item).equals("minecraft:air")) p.items[i] = item;
            }
        }
    }

    private static int[] place(Plan p, int x, int z) {
        Schem s = p.schem;
        int mx = p.mirror ? s.w - 1 - x : x;
        switch (p.rot & 3) {
            case 1:
                return new int[] {s.d - 1 - z, mx};
            case 2:
                return new int[] {s.w - 1 - mx, s.d - 1 - z};
            case 3:
                return new int[] {z, s.w - 1 - mx};
            default:
                return new int[] {mx, z};
        }
    }

    private static void turn(boolean rotate) throws ReflectiveOperationException {
        Plan p = plan;
        if (p == null) {
            Tools.note("Pick a build first");
            return;
        }
        int cx = p.ox + p.W / 2, cz = p.oz + p.D / 2;
        if (rotate) p.rot = (p.rot + 1) & 3;
        else p.mirror = !p.mirror;
        orient(p);
        p.ox = cx - p.W / 2;
        p.oz = cz - p.D / 2;
        if (p.locked) save(p);
        changed();
    }

    private static void move(int dx, int dy, int dz) throws ReflectiveOperationException {
        Plan p = plan;
        if (p == null) {
            Tools.note("Pick a build first");
            return;
        }
        if (!p.locked) {
            p.locked = true;
            p.placed = true;
            p.dim = Edit.dim();
        }
        p.ox += dx;
        p.oy += dy;
        p.oz += dz;
        save(p);
        changed();
    }

    private static void moveFacing(String id) throws ReflectiveOperationException {
        Object player = R.get(Tools.mc, "player");
        if (player == null) return;
        Object dir = R.call(player, "getDirection");
        int fx = R.i(R.call(dir, "getStepX")), fz = R.i(R.call(dir, "getStepZ"));
        int rx = -fz, rz = fx;
        switch (id) {
            case "schematic_away":
                move(fx, 0, fz);
                break;
            case "schematic_closer":
                move(-fx, 0, -fz);
                break;
            case "schematic_left":
                move(-rx, 0, -rz);
                break;
            default:
                move(rx, 0, rz);
                break;
        }
    }

    private static Path ghostFile() {
        Path d = Tools.dir;
        return d == null ? null : d.resolve("ghost.json");
    }

    private static void save(Plan p) {
        Path f = ghostFile();
        if (f == null || p.entry == null) return;
        String dim = String.valueOf(p.dim);
        String text = "{\"file\":" + Json.quote(p.entry.file.toAbsolutePath().toString()) + ",\"rot\":" + p.rot + ",\"mirror\":" + p.mirror + ",\"x\":" + p.ox
                + ",\"y\":" + p.oy + ",\"z\":" + p.oz + ",\"dim\":" + Json.quote(dim) + "}";
        try {
            Path tmp = f.resolveSibling("ghost.json.tmp");
            Files.write(tmp, text.getBytes(StandardCharsets.UTF_8));
            Files.move(tmp, f, StandardCopyOption.REPLACE_EXISTING);
        } catch (Exception e) {
            Tools.problem(e);
        }
    }

    private static void back() {
        Path f = ghostFile();
        try {
            if (f == null || !Files.exists(f)) {
                Tools.note("No ghost was put down yet");
                return;
            }
            Object root = Json.parse(new String(Files.readAllBytes(f), StandardCharsets.UTF_8));
            if (!(root instanceof Map)) return;
            Map<?, ?> m = (Map<?, ?>) root;
            Path file = Path.of(String.valueOf(m.get("file")));
            if (!Files.exists(file)) {
                Tools.note("The build file is gone from My builds folder");
                return;
            }
            Entry e = null;
            for (Entry x : list)
                if (x.file.toAbsolutePath().equals(file.toAbsolutePath())) e = x;
            if (e == null) {
                e = new Entry();
                e.id = "back";
                e.file = file;
                e.name = file.getFileName().toString();
                e.desc = "";
            }
            String dim = String.valueOf(m.get("dim"));
            backDim = dim;
            if (!dim.equals(String.valueOf(Edit.dim()))) Tools.note("The ghost is in another dimension. It shows when you go there");
            load(e, R.i(m.get("rot")) & 3, Boolean.TRUE.equals(m.get("mirror")), new int[] {R.i(m.get("x")), R.i(m.get("y")), R.i(m.get("z"))}, true);
        } catch (Throwable t) {
            Tools.problem(t);
            Tools.note("Could not bring the ghost back");
        }
    }

    private static volatile String backDim;

    private static final long MAX_PASTE = 2_097_152L;

    private static void paste() throws ReflectiveOperationException {
        if (Tools.where != Tools.OWN) {
            Tools.note("Only works in your own world");
            return;
        }
        Plan p = plan;
        if (p == null || !p.locked) {
            Tools.note(p == null ? "Pick a build first" : "Put the ghost down first");
            return;
        }
        if (p.dim == null || p.dim != Edit.dim()) {
            Tools.note("The ghost is in another dimension");
            return;
        }
        if ((long) p.W * p.H * p.D > MAX_PASTE) {
            Tools.note("This build is too big to paste instantly: at most 2,097,152 blocks. Use Auto build or Easy place");
            return;
        }
        Schem s = p.schem;
        Edit.Copy c = new Edit.Copy();
        c.w = p.W;
        c.h = p.H;
        c.d = p.D;
        c.states = new Object[p.W * p.H * p.D];
        for (int y = 0; y < s.h; y++)
            for (int z = 0; z < s.d; z++)
                for (int x = 0; x < s.w; x++) {
                    int v = s.cells[(y * s.d + z) * s.w + x];
                    if (v <= 0 || v >= p.states.length || p.states[v] == null) continue;
                    int[] q = place(p, x, z);
                    c.states[(y * p.D + q[1]) * p.W + q[0]] = p.states[v];
                }
        Edit.pasteBuild(p.dim, new int[] {p.ox, p.oy, p.oz}, c);
        Tools.note("Building " + p.entry.name + ". WorldEdit Undo takes it back");
    }

    static void saved(Edit.Copy c, String name) {
        try {
            String clean = name.replaceAll("[\\\\/:*?\"<>|]", "").trim();
            if (clean.isEmpty()) clean = "build";
            Schem s = new Schem();
            s.name = clean;
            s.w = c.w;
            s.h = c.h;
            s.d = c.d;
            s.dataVersion = currentVersion();
            s.cells = new short[c.w * c.h * c.d];
            s.palette.add("minecraft:air");
            Map<Object, Integer> idx = new LinkedHashMap<>();
            for (int i = 0; i < c.states.length; i++) {
                Object st = c.states[i];
                if (st == null) continue;
                Integer k = idx.get(st);
                if (k == null) {
                    String text = Edit.air(st) ? "minecraft:air" : String.valueOf(R.scall("net.minecraft.commands.arguments.blocks.BlockStateParser", "serialize", st));
                    k = text.equals("minecraft:air") ? 0 : s.palette.size();
                    if (k != 0) s.palette.add(text);
                    idx.put(st, k);
                }
                int x = i % c.w, z = (i / c.w) % c.d, y = i / (c.w * c.d);
                s.cells[(y * s.d + z) * s.w + x] = (short) (int) k;
            }
            Path dir = folder();
            Files.createDirectories(dir);
            Path out = dir.resolve(clean + ".schem");
            for (int n = 2; Files.exists(out); n++) out = dir.resolve(clean + " " + n + ".schem");
            SchemWrite.writeSponge(out, s);
            Tools.note("Saved " + out.getFileName() + " under My builds");
            reload(false);
        } catch (Throwable t) {
            Tools.problem(t);
            Tools.note("Could not save the build");
        }
    }

    static void clientStart(Object m) throws ReflectiveOperationException {
        Plan p = plan;
        if (p == null || !p.locked || !easy || Tools.where == Tools.NONE) return;
        if (Tools.screen(m) || R.get(m, "player") == null) return;
        if (Edit.brushOn && Tools.where == Tools.OWN) return;
        Object options = R.get(m, "options");
        Object use = R.get(options, "keyUse");
        Object pickKey = R.get(options, "keyPickItem");
        boolean using = R.b(R.call(use, "isDown"));
        boolean picking = R.b(R.call(pickKey, "isDown"));
        if (!using && !picking) return;
        int[] t = target(m, p);
        if (t == null) return;
        int v = t[3];
        Object item = p.items[v];
        if (picking) {
            while (R.b(R.call(pickKey, "consumeClick"))) {
            }
            if (item != null && !hotbar(item, true)) Tools.note("Put " + name(item) + " in your hotbar first");
            return;
        }
        while (R.b(R.call(use, "consumeClick"))) {
        }
        R.set(m, "rightClickDelay", 4);
        long now = System.currentTimeMillis();
        if (now - lastPlace < (Tools.where == Tools.OWN ? 100 : 200)) return;
        lastPlace = now;
        put(m, p, t[0], t[1], t[2], v);
    }

    private static int[] target(Object m, Plan p) throws ReflectiveOperationException {
        Object player = R.get(m, "player");
        Object level = R.get(m, "level");
        if (player == null || level == null || p.dim != Edit.dim()) return null;
        double reach = R.d(R.call(player, "blockInteractionRange"));
        Object eye = R.call(player, "getEyePosition", 1.0f);
        Object look = R.call(player, "getViewVector", 1.0f);
        double ex = R.d(R.get(eye, "x")), ey = R.d(R.get(eye, "y")), ez = R.d(R.get(eye, "z"));
        double lx = R.d(R.get(look, "x")), ly = R.d(R.get(look, "y")), lz = R.d(R.get(look, "z"));
        Edit.Fast.init();
        int lastX = Integer.MIN_VALUE, lastY = 0, lastZ = 0;
        for (double d = 0; d <= reach; d += 0.05) {
            int x = (int) Math.floor(ex + lx * d), y = (int) Math.floor(ey + ly * d), z = (int) Math.floor(ez + lz * d);
            if (x == lastX && y == lastY && z == lastZ) continue;
            lastX = x;
            lastY = y;
            lastZ = z;
            Object st = Edit.stateAt(level, Edit.pack(x, y, z));
            int v = cellAt(p, x, y, z);
            boolean free = Edit.air(st) || R.b(R.call(st, "canBeReplaced"));
            if (v > 0 && free && p.states[v] != null && !Edit.air(p.states[v]) && !occupied(player, x, y, z) && (Tools.where == Tools.OWN || !p.second[v]))
                return new int[] {x, y, z, v};
            if (!free) return null;
        }
        return null;
    }

    private static int cellAt(Plan p, int wx, int wy, int wz) {
        int X = wx - p.ox, y = wy - p.oy, Z = wz - p.oz;
        if (X < 0 || y < 0 || Z < 0 || X >= p.W || y >= p.H || Z >= p.D) return 0;
        Schem s = p.schem;
        int mx, z;
        switch (p.rot & 3) {
            case 1:
                mx = Z;
                z = s.d - 1 - X;
                break;
            case 2:
                mx = s.w - 1 - X;
                z = s.d - 1 - Z;
                break;
            case 3:
                mx = s.w - 1 - Z;
                z = X;
                break;
            default:
                mx = X;
                z = Z;
                break;
        }
        int x = p.mirror ? s.w - 1 - mx : mx;
        if (x < 0 || z < 0 || x >= s.w || z >= s.d) return 0;
        return s.cells[(y * s.d + z) * s.w + x];
    }

    private static boolean hotbar(Object item, boolean select) throws ReflectiveOperationException {
        Object player = R.get(Tools.mc, "player");
        Object inv = R.call(player, "getInventory");
        for (int i = 0; i < 9; i++) {
            Object st = R.call(inv, "getItem", i);
            if (R.call(st, "getItem") == item && !R.b(R.call(st, "isEmpty"))) {
                if (select) R.call(inv, "setSelectedSlot", i);
                return true;
            }
        }
        return false;
    }

    private static String name(Object item) {
        String n = NAMES.get(item);
        if (n == null) {
            try {
                n = Tools.text(R.call(R.call(item, "getDefaultInstance"), "getHoverName"));
            } catch (Throwable t) {
                n = "the block";
            }
            NAMES.put(item, n);
        }
        return n;
    }

    private static boolean put(Object m, Plan p, int x, int y, int z, int v) throws ReflectiveOperationException {
        Object state = p.states[v];
        Object item = p.items[v];
        Object player = R.get(m, "player");
        if (Tools.where == Tools.OWN) {
            Object server = Tools.server();
            if (server == null) return false;
            Object who = R.call(player, "getUUID");
            Object dim = p.dim;
            Runnable job = () -> {
                try {
                    Object sp = R.call(R.call(server, "getPlayerList"), "getPlayer", who);
                    if (sp == null) return;
                    Object level = R.call(server, "getLevel", dim);
                    if (level == null) return;
                    Edit.Fast.init();
                    long pos = Edit.pack(x, y, z);
                    Object cur = Edit.stateAt(level, pos);
                    if (!(Edit.air(cur) || R.b(R.call(cur, "canBeReplaced")))) return;
                    boolean free = R.b(R.call(sp, "hasInfiniteMaterials"));
                    if (!free) {
                        if (item == null) return;
                        Object inv = R.call(sp, "getInventory");
                        int size = R.i(R.call(inv, "getContainerSize"));
                        int slot = -1;
                        for (int i = 0; i < size && slot < 0; i++) {
                            Object st = R.call(inv, "getItem", i);
                            if (R.call(st, "getItem") == item && !R.b(R.call(st, "isEmpty"))) slot = i;
                        }
                        if (slot < 0) return;
                        R.call(R.call(inv, "getItem", slot), "shrink", 1);
                        R.call(inv, "setChanged");
                    }
                    R.call(level, "setBlock", Edit.pos(pos), state, 3);
                } catch (Throwable t) {
                    Tools.problem(t);
                }
            };
            R.call(server, "execute", job);
            R.call(player, "swing", R.enumValue("net.minecraft.world.InteractionHand", "MAIN_HAND"));
            return true;
        }
        if (item == null) return false;
        if (!hotbar(item, true)) {
            long now = System.currentTimeMillis();
            if (now - lastHotbarNote > 8000) {
                lastHotbarNote = now;
                Tools.note("Put " + name(item) + " in your hotbar");
            }
            return false;
        }
        Object level = R.get(m, "level");
        int[][] dirs = {{0, -1, 0}, {0, 1, 0}, {0, 0, -1}, {0, 0, 1}, {-1, 0, 0}, {1, 0, 0}};
        for (int[] d : dirs) {
            int nx = x + d[0], ny = y + d[1], nz = z + d[2];
            Object ns = Edit.stateAt(level, Edit.pack(nx, ny, nz));
            if (Edit.air(ns) || R.b(R.call(ns, "canBeReplaced")) || uses(ns)) continue;
            Object face = R.scall("net.minecraft.core.Direction", "getApproximateNearest", (double) -d[0], (double) -d[1], (double) -d[2]);
            Object hit = R.make("net.minecraft.world.phys.Vec3", nx + 0.5 - d[0] * 0.5, ny + 0.5 - d[1] * 0.5, nz + 0.5 - d[2] * 0.5);
            Object bhr = R.make("net.minecraft.world.phys.BlockHitResult", hit, face, Edit.pos(Edit.pack(nx, ny, nz)), Boolean.FALSE);
            Object hand = R.enumValue("net.minecraft.world.InteractionHand", "MAIN_HAND");
            Object gm = R.get(m, "gameMode");
            Object res = R.call(gm, "useItemOn", player, hand, bhr);
            if (String.valueOf(res).contains("Success") || String.valueOf(res).contains("SUCCESS")) R.call(player, "swing", hand);
            return true;
        }
        return false;
    }

    static void clientTick(Object m, Object player, int where) throws ReflectiveOperationException {
        Plan fresh = loaded;
        if (fresh != null) {
            loaded = null;
            if (fresh.locked) fresh.dim = backDim != null && backDim.equals(String.valueOf(Edit.dim())) ? Edit.dim() : null;
            plan = fresh;
            changed();
            String msg = "Showing " + fresh.entry.name + (fresh.locked ? "" : ". Look where you want it, then press Put it here");
            if (fresh.unknown > 0) msg += ". " + fresh.unknown + (fresh.unknown == 1 ? " kind of block is" : " kinds of blocks are") + " not in this Minecraft version";
            Tools.note(msg);
        }
        String ln = loadNote;
        if (ln != null) {
            loadNote = null;
            Tools.note(ln);
        }
        Plan p = plan;
        if (p == null || player == null) {
            if (ghostSent) clearGhost();
            hudJson = "";
            return;
        }
        if (p.locked && p.dim == null && backDim != null && backDim.equals(String.valueOf(Edit.dim()))) {
            p.dim = Edit.dim();
            changed();
        }
        tickCount++;
        if (!p.locked) {
            int[] at = Edit.lookAt(160, true);
            if (at != null) {
                p.ox = at[0] - p.W / 2;
                p.oy = at[1];
                p.oz = at[2] - p.D / 2;
                p.dim = Edit.dim();
            }
            int[] o = {p.ox, p.oy, p.oz};
            if (!ghostSent) {
                sendAll(p);
                ghostSent = true;
                lastOrigin = o;
            } else if (lastOrigin == null || lastOrigin[0] != o[0] || lastOrigin[1] != o[1] || lastOrigin[2] != o[2]) {
                lastOrigin = o;
                try {
                    Overlay.ghost(o[0], o[1], o[2], null);
                } catch (UnsatisfiedLinkError ignored) {
                }
            }
            hudJson = "";
            return;
        }
        if (p.dim != Edit.dim()) {
            if (ghostSent) clearGhost();
            return;
        }
        scan(p, R.get(m, "level"), player);
        if (auto) autoBuild(m, p, player, where);
    }

    private static void sendAll(Plan p) {
        Schem s = p.schem;
        int n = s.w * s.h * s.d;
        begin(p);
        for (int i = 0; i < n && bufN < CAP; i++) {
            int v = s.cells[i];
            if (v <= 0 || v >= p.states.length || p.states[v] == null) continue;
            int x = i % s.w, z = (i / s.w) % s.d, y = i / (s.w * s.d);
            int[] q = place(p, x, z);
            add((y * p.D + q[1]) * p.W + q[0], p.colors[v]);
        }
        send(p);
    }

    private static int[] colorsOf(Plan p) {
        int[] colors = new int[p.states.length];
        Icons icons = Pictures.icons();
        for (int i = 0; i < colors.length; i++) {
            if (p.states[i] == null) continue;
            try {
                if (Edit.air(p.states[i])) continue;
                Object id = R.call(R.sget("net.minecraft.core.registries.BuiltInRegistries", "BLOCK"), "getKey", R.call(p.states[i], "getBlock"));
                int argb = color(icons, String.valueOf(id));
                colors[i] = ((argb >> 16) & 255) << 24 | ((argb >> 8) & 255) << 16 | (argb & 255) << 8 | 255;
            } catch (Throwable t) {
                colors[i] = 0x8A8A8AFF;
            }
        }
        return colors;
    }

    private static final int CAP = 300_000;
    private static long[] buf = new long[4096];
    private static int bufN;
    private static BitSet bufBits = new BitSet();

    private static void begin(Plan p) {
        bufN = 0;
        bufBits = new BitSet(p.W * p.H * p.D);
    }

    private static void add(int idx, int rgba) {
        if (bufN >= CAP || rgba == 0) return;
        if (bufN == buf.length) buf = Arrays.copyOf(buf, Math.min(CAP, buf.length * 2));
        buf[bufN++] = ((long) idx << 32) | (rgba & 0xFFFFFFFFL);
        bufBits.set(idx);
    }

    private static void send(Plan p) {
        int W = p.W, H = p.H, D = p.D;
        Arrays.sort(buf, 0, bufN);
        int[] out = new int[bufN * 5];
        int k = 0;
        BitSet draw = bufBits;
        for (int j = 0; j < bufN; j++) {
            int i = (int) (buf[j] >>> 32);
            int x = i % W, z = (i / W) % D, y = i / (W * D);
            int mask = 0;
            if (y == 0 || !draw.get(i - W * D)) mask |= 1;
            if (y == H - 1 || !draw.get(i + W * D)) mask |= 2;
            if (z == 0 || !draw.get(i - W)) mask |= 4;
            if (z == D - 1 || !draw.get(i + W)) mask |= 8;
            if (x == 0 || !draw.get(i - 1)) mask |= 16;
            if (x == W - 1 || !draw.get(i + 1)) mask |= 32;
            if (mask == 0) continue;
            out[k++] = x;
            out[k++] = y;
            out[k++] = z;
            out[k++] = (int) buf[j];
            out[k++] = mask;
        }
        int[] cells = k == out.length ? out : Arrays.copyOf(out, k);
        long hash = Arrays.hashCode(cells) * 31L + ((long) p.ox * 73856093L ^ (long) p.oy * 19349663L ^ (long) p.oz * 83492791L);
        if (ghostSent && hash == lastHash) return;
        lastHash = hash;
        try {
            Overlay.ghost(p.ox, p.oy, p.oz, cells);
        } catch (UnsatisfiedLinkError ignored) {
        }
        ghostSent = true;
    }

    private static final byte MISSING = 1, WRONG = 2, TURNED = 3, EXTRA = 4, DONE = 5;
    private static final int NONE = Integer.MAX_VALUE;
    private static int passMin = NONE, lastMin = NONE, passShow = -1;

    private static void scan(Plan p, Object level, Object player) throws ReflectiveOperationException {
        Schem s = p.schem;
        int n = s.w * s.h * s.d;
        if (scanIndex == 0) {
            if (tickCount % 10 != 0 && ghostSent) return;
            scanDone = scanWrong = scanTurned = scanExtra = scanMissing = 0;
            scanNeeds = new HashMap<>();
            passMin = NONE;
            int layerOnly = Math.round(layerShow) - 1;
            passShow = layerOnly >= 0 ? layerOnly : step && lastMin != NONE ? lastMin : -1;
            begin(p);
        }
        Edit.Fast.init();
        long until = System.nanoTime() + 1_500_000L;
        int k = 0;
        while (scanIndex < n) {
            int i = (int) scanIndex++;
            int v = s.cells[i];
            if (v <= 0 || v >= p.states.length || p.states[v] == null) continue;
            int x = i % s.w, z = (i / s.w) % s.d, y = i / (s.w * s.d);
            int[] q = place(p, x, z);
            Object bp = Edit.pos(Edit.pack(p.ox + q[0], p.oy + y, p.oz + q[1]));
            if (!R.b(R.unwrap(() -> Edit.Fast.loaded.invoke(level, bp)))) continue;
            Object cur = R.unwrap(() -> Edit.Fast.getState.invoke(level, bp));
            Object want = p.states[v];
            boolean free = Edit.air(cur) || R.b(R.unwrap(() -> Edit.Fast.replaceable.invoke(cur)));
            byte kind;
            if (Edit.air(want)) kind = free ? DONE : EXTRA;
            else if (cur == want) kind = DONE;
            else if (R.unwrap(() -> Edit.Fast.getBlock.invoke(cur)) == R.unwrap(() -> Edit.Fast.getBlock.invoke(want))) kind = TURNED;
            else kind = free ? MISSING : WRONG;
            Object item = p.items[v];
            switch (kind) {
                case DONE:
                    if (!Edit.air(want)) scanDone++;
                    break;
                case MISSING:
                    scanMissing++;
                    if (item != null) scanNeeds.computeIfAbsent(item, a -> new long[1])[0]++;
                    break;
                case WRONG:
                    scanWrong++;
                    if (item != null) scanNeeds.computeIfAbsent(item, a -> new long[1])[0]++;
                    break;
                case TURNED:
                    scanTurned++;
                    break;
                default:
                    scanExtra++;
                    break;
            }
            if (kind != DONE && kind != EXTRA && y < passMin) passMin = y;
            if ((passShow < 0 || y == passShow) && kind != DONE) {
                int c = kind == MISSING ? p.colors[v] : !check ? 0 : kind == WRONG ? 0xFF3A3AFF : kind == TURNED ? 0xFFA020FF : 0xFF60D8FF;
                add((y * p.D + q[1]) * p.W + q[0], c);
            }
            if ((++k & 511) == 0 && System.nanoTime() > until) return;
        }
        scanIndex = 0;
        lastMin = passMin;
        scanLayer = passShow >= 0 ? passShow + 1 : 0;
        send(p);
        hud(p, player);
    }

    private static void hud(Plan p, Object player) throws ReflectiveOperationException {
        Map<Object, long[]> have = new HashMap<>();
        Object inv = R.call(player, "getInventory");
        int size = R.i(R.call(inv, "getContainerSize"));
        for (int i = 0; i < size; i++) {
            Object st = R.call(inv, "getItem", i);
            if (R.b(R.call(st, "isEmpty"))) continue;
            Object item = R.call(st, "getItem");
            if (scanNeeds.containsKey(item)) have.computeIfAbsent(item, a -> new long[1])[0] += R.i(R.call(st, "getCount"));
        }
        List<Map.Entry<Object, long[]>> needs = new ArrayList<>(scanNeeds.entrySet());
        needs.sort((a, b) -> Long.compare(b.getValue()[0], a.getValue()[0]));
        long total = (long) p.schem.solid;
        StringBuilder b = new StringBuilder(",\"hud\":{\"name\":").append(Json.quote(p.entry.name));
        b.append(",\"done\":").append(scanDone).append(",\"total\":").append(Math.max(total, scanDone));
        b.append(",\"layer\":").append(scanLayer).append(",\"wrong\":").append(check ? scanWrong : 0).append(",\"turned\":").append(check ? scanTurned : 0);
        b.append(",\"extra\":").append(check ? scanExtra : 0).append(",\"kinds\":").append(needs.size());
        if (scanMissing + scanWrong + scanTurned == 0 && scanExtra == 0) b.append(",\"hint\":\"Done! Every block is in place\"");
        else if (p.unknown > 0) b.append(",\"hint\":").append(Json.quote(p.unknown + (p.unknown == 1 ? " kind of block is" : " kinds of blocks are") + " not in this Minecraft version"));
        b.append(",\"needs\":[");
        for (int i = 0; i < needs.size() && i < 10; i++) {
            Object item = needs.get(i).getKey();
            long[] h = have.get(item);
            if (i > 0) b.append(',');
            b.append("{\"id\":").append(Json.quote(Items.key(item))).append(",\"name\":").append(Json.quote(name(item)));
            b.append(",\"have\":").append(h == null ? 0 : h[0]).append(",\"need\":").append(needs.get(i).getValue()[0]).append('}');
        }
        b.append("]}");
        hudJson = b.toString();
    }

    static void hud(StringBuilder b) {
        Plan p = plan;
        if (p == null || !p.locked || !hudOn) return;
        b.append(hudJson);
    }

    private static void autoBuild(Object m, Plan p, Object player, int where) throws ReflectiveOperationException {
        if (Tools.screen(m)) return;
        float rate = where == Tools.OWN ? speed : Math.min(6f, speed);
        budget = Math.min(budget + rate / 20.0, 2.0);
        if (budget < 1.0) return;
        Object level = R.get(m, "level");
        double reach = R.d(R.call(player, "blockInteractionRange"));
        Object eye = R.call(player, "getEyePosition", 1.0f);
        double ex = R.d(R.get(eye, "x")), ey = R.d(R.get(eye, "y")), ez = R.d(R.get(eye, "z"));
        int r = (int) Math.ceil(reach);
        int bx = (int) Math.floor(ex), by = (int) Math.floor(ey), bz = (int) Math.floor(ez);
        int[] best = null;
        double bestD = Double.MAX_VALUE;
        Edit.Fast.init();
        int layerOnly = Math.round(layerShow) - 1;
        for (int dy = -r; dy <= r; dy++)
            for (int dz = -r; dz <= r; dz++)
                for (int dx = -r; dx <= r; dx++) {
                    int x = bx + dx, y = by + dy, z = bz + dz;
                    int v = cellAt(p, x, y, z);
                    if (v <= 0 || v >= p.states.length || p.states[v] == null || Edit.air(p.states[v])) continue;
                    if (layerOnly >= 0 && y - p.oy != layerOnly) continue;
                    if (step && lastMin != NONE && y - p.oy > lastMin) continue;
                    double d2 = (x + 0.5 - ex) * (x + 0.5 - ex) + (y + 0.5 - ey) * (y + 0.5 - ey) + (z + 0.5 - ez) * (z + 0.5 - ez);
                    if (d2 > reach * reach || d2 >= bestD) continue;
                    Object cur = Edit.stateAt(level, Edit.pack(x, y, z));
                    if (!(Edit.air(cur) || R.b(R.call(cur, "canBeReplaced")))) continue;
                    if (occupied(player, x, y, z)) continue;
                    if (where != Tools.OWN && (p.second[v] || p.items[v] == null || !hotbar(p.items[v], false))) continue;
                    if (where != Tools.OWN && !supported(level, x, y, z)) continue;
                    best = new int[] {x, y, z, v};
                    bestD = d2;
                }
        if (best == null) return;
        if (put(m, p, best[0], best[1], best[2], best[3])) budget -= 1.0;
    }

    private static boolean supported(Object level, int x, int y, int z) throws ReflectiveOperationException {
        int[][] dirs = {{0, -1, 0}, {0, 1, 0}, {0, 0, -1}, {0, 0, 1}, {-1, 0, 0}, {1, 0, 0}};
        for (int[] d : dirs) {
            Object ns = Edit.stateAt(level, Edit.pack(x + d[0], y + d[1], z + d[2]));
            if (!Edit.air(ns) && !R.b(R.call(ns, "canBeReplaced")) && !uses(ns)) return true;
        }
        return false;
    }

    private static final java.util.Set<String> USE = java.util.Set.of("DoorBlock", "TrapDoorBlock", "FenceGateBlock", "ButtonBlock", "LeverBlock", "BedBlock",
            "DiodeBlock", "NoteBlock", "BellBlock", "CakeBlock", "CandleCakeBlock", "CraftingTableBlock", "AnvilBlock", "GrindstoneBlock", "StonecutterBlock",
            "LoomBlock", "CartographyTableBlock", "SmithingTableBlock", "RespawnAnchorBlock", "ComposterBlock", "AbstractCauldronBlock", "FlowerPotBlock",
            "RedStoneWireBlock", "DragonEggBlock", "BaseEntityBlock");
    private static final Map<Class<?>, Boolean> USES = new ConcurrentHashMap<>();

    private static boolean uses(Object state) throws ReflectiveOperationException {
        if (R.b(R.call(state, "hasBlockEntity"))) return true;
        Object block = R.call(state, "getBlock");
        return USES.computeIfAbsent(block.getClass(), k -> {
            for (Class<?> c = k; c != null && c != Object.class; c = c.getSuperclass())
                if (USE.contains(c.getSimpleName())) return true;
            return false;
        });
    }

    private static boolean occupied(Object player, int x, int y, int z) throws ReflectiveOperationException {
        Object box = R.call(player, "getBoundingBox");
        double minX = R.d(R.get(box, "minX")), minY = R.d(R.get(box, "minY")), minZ = R.d(R.get(box, "minZ"));
        double maxX = R.d(R.get(box, "maxX")), maxY = R.d(R.get(box, "maxY")), maxZ = R.d(R.get(box, "maxZ"));
        return maxX > x && minX < x + 1 && maxY > y && minY < y + 1 && maxZ > z && minZ < z + 1;
    }
}
