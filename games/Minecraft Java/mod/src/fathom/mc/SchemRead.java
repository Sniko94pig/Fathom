package fathom.mc;

import java.io.IOException;
import java.nio.file.Files;
import java.nio.file.Path;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.HashMap;
import java.util.LinkedHashMap;
import java.util.List;
import java.util.Locale;
import java.util.Map;
import java.util.Set;

final class SchemRead {
    static final long MAX_CELLS = 8_388_608L;
    static final long MAX_FILE = 128L << 20;
    static final int MAX_PALETTE = 32767;
    static final int AXIOM_MAGIC = 0x0AE5BB36;
    private static final Set<String> SKIP = Set.of("TileEntities", "Entities", "BlockEntities", "PendingBlockTicks", "PendingFluidTicks",
            "PendingTicks", "entities", "block_position_data", "nbt", "Biomes", "BiomeData", "BiomePalette", "PreviewImageData", "Thumbnail");
    private static final String[] EXT = {"litematic", "schem", "schematic", "nbt", "mcstructure", "bp"};

    private SchemRead() {
    }

    static boolean known(String fileName) {
        if (fileName == null) return false;
        String e = ext(fileName);
        for (String k : EXT)
            if (k.equals(e)) return true;
        return false;
    }

    static Schem read(Path file) throws IOException {
        if (!Files.isRegularFile(file)) throw new IOException("The file could not be found");
        long size = Files.size(file);
        if (size <= 0) throw new IOException("The file is empty");
        if (size > MAX_FILE) throw new IOException("The file is too big to read");
        byte[] raw = Files.readAllBytes(file);
        String fn = file.getFileName() == null ? "" : file.getFileName().toString();
        String ext = ext(fn);
        Schem s;
        if (raw.length >= 4 && be32(raw, 0) == AXIOM_MAGIC) {
            s = axiom(raw);
        } else {
            boolean packed = Nbt.gzip(raw) || Nbt.zlib(raw);
            byte[] data = Nbt.unpack(raw);
            Map<String, Object> root = either(data, !packed && ext.equals("mcstructure"));
            s = decode(root);
        }
        s.file = file.toAbsolutePath().toString();
        if (s.name.isEmpty() || s.name.equalsIgnoreCase("unnamed")) s.name = base(fn);
        finish(s);
        return s;
    }

    private static Map<String, Object> either(byte[] data, boolean littleFirst) throws IOException {
        if (data.length < 3 || data[0] != Nbt.COMPOUND) throw new IOException("This is not a schematic file");
        try {
            return Nbt.read(data, littleFirst, SKIP);
        } catch (IOException first) {
            try {
                return Nbt.read(data, !littleFirst, SKIP);
            } catch (IOException second) {
                throw first;
            }
        }
    }

    private static Schem decode(Map<String, Object> root) throws IOException {
        Map<?, ?> r = root;
        if (Nbt.map(r, "Regions") != null) return litematic(r);
        Map<?, ?> inner = Nbt.map(r, "Schematic");
        if (inner != null && !Nbt.has(r, "Width")) r = inner;
        if (Nbt.has(r, "Width") && Nbt.has(r, "Height") && Nbt.has(r, "Length")) {
            if (Nbt.bytes(r, "Blocks") != null) return mcedit(r);
            return sponge(r);
        }
        if (Nbt.map(r, "structure") != null && Nbt.has(r, "size")) return bedrock(r);
        if (Nbt.has(r, "size") && Nbt.list(r, "blocks") != null) return structure(r);
        throw new IOException("This kind of schematic file is not supported");
    }

    private static final class Pal {
        final Schem s;
        final HashMap<String, Integer> idx = new HashMap<>();

        Pal(Schem schem) {
            s = schem;
            s.palette.add("");
            idx.put("", 0);
        }

        int of(String state) throws IOException {
            Integer i = idx.get(state);
            if (i != null) return i;
            if (s.palette.size() >= MAX_PALETTE) throw new IOException("The build has too many kinds of blocks");
            int n = s.palette.size();
            s.palette.add(state);
            idx.put(state, n);
            return n;
        }
    }

    private static IOException broken() {
        return new IOException("The file is broken");
    }

    private static IOException tooBig() {
        return new IOException("The build is too big: at most 8,388,608 blocks");
    }

    private static void size(Schem s, long w, long h, long d) throws IOException {
        if (w <= 0 || h <= 0 || d <= 0) throw new IOException("The build is empty");
        if (w > MAX_CELLS || h > MAX_CELLS || d > MAX_CELLS || w * h > MAX_CELLS || w * h * d > MAX_CELLS) throw tooBig();
        s.w = (int) w;
        s.h = (int) h;
        s.d = (int) d;
        s.cells = new short[(int) (w * h * d)];
    }

    private static void finish(Schem s) {
        int n = s.palette.size();
        boolean[] solid = new boolean[n];
        for (int i = 0; i < n; i++) {
            String p = s.palette.get(i);
            solid[i] = !p.isEmpty() && !p.equals("minecraft:air");
        }
        int c = 0;
        for (short v : s.cells)
            if (v > 0 && v < n && solid[v]) c++;
        s.solid = c;
    }

    private static Schem litematic(Map<?, ?> r) throws IOException {
        Schem s = new Schem();
        s.format = "Litematic";
        s.dataVersion = Math.max(0, Nbt.num(r, "MinecraftDataVersion", 0));
        Map<?, ?> meta = Nbt.map(r, "Metadata");
        s.name = clean(Nbt.str(meta, "Name"));
        s.author = clean(Nbt.str(meta, "Author"));
        Map<?, ?> regions = Nbt.map(r, "Regions");
        List<Map<?, ?>> regs = new ArrayList<>();
        List<long[]> boxes = new ArrayList<>();
        long minX = Long.MAX_VALUE, minY = Long.MAX_VALUE, minZ = Long.MAX_VALUE;
        long maxX = Long.MIN_VALUE, maxY = Long.MIN_VALUE, maxZ = Long.MIN_VALUE;
        for (Object v : regions.values()) {
            Map<?, ?> reg = Nbt.map(v);
            if (reg == null) continue;
            Map<?, ?> pos = Nbt.map(reg, "Position"), sz = Nbt.map(reg, "Size");
            if (pos == null || sz == null) throw broken();
            long px = Nbt.num(pos, "x", 0), py = Nbt.num(pos, "y", 0), pz = Nbt.num(pos, "z", 0);
            long sx = Nbt.num(sz, "x", 0), sy = Nbt.num(sz, "y", 0), sz2 = Nbt.num(sz, "z", 0);
            if (sx == 0 || sy == 0 || sz2 == 0) continue;
            long ax = Math.abs(sx), ay = Math.abs(sy), az = Math.abs(sz2);
            if (ax > MAX_CELLS || ay > MAX_CELLS || az > MAX_CELLS || ax * ay > MAX_CELLS || ax * ay * az > MAX_CELLS) throw tooBig();
            long x0 = sx > 0 ? px : px + sx + 1, y0 = sy > 0 ? py : py + sy + 1, z0 = sz2 > 0 ? pz : pz + sz2 + 1;
            minX = Math.min(minX, x0);
            minY = Math.min(minY, y0);
            minZ = Math.min(minZ, z0);
            maxX = Math.max(maxX, x0 + ax - 1);
            maxY = Math.max(maxY, y0 + ay - 1);
            maxZ = Math.max(maxZ, z0 + az - 1);
            regs.add(reg);
            boxes.add(new long[] {x0, y0, z0, ax, ay, az});
        }
        if (regs.isEmpty()) throw new IOException("The file has no blocks in it");
        size(s, maxX - minX + 1, maxY - minY + 1, maxZ - minZ + 1);
        Pal pal = new Pal(s);
        int w = s.w, d = s.d;
        for (int k = 0; k < regs.size(); k++) {
            Map<?, ?> reg = regs.get(k);
            long[] bx = boxes.get(k);
            List<?> plist = Nbt.list(reg, "BlockStatePalette");
            if (plist == null || plist.isEmpty()) continue;
            int[] map = new int[plist.size()];
            for (int i = 0; i < map.length; i++) map[i] = pal.of(state(Nbt.map(plist.get(i))));
            int bits = Math.max(2, 32 - Integer.numberOfLeadingZeros(plist.size() - 1));
            int ax = (int) bx[3], ay = (int) bx[4], az = (int) bx[5];
            long vol = (long) ax * ay * az;
            long[] data = Nbt.longs(reg, "BlockStates");
            if (data == null || (long) data.length * 64 < vol * bits) throw broken();
            long mask = (1L << bits) - 1;
            int ox = (int) (bx[0] - minX), oy = (int) (bx[1] - minY), oz = (int) (bx[2] - minZ);
            long i = 0;
            for (int y = 0; y < ay; y++) {
                for (int z = 0; z < az; z++) {
                    int row = ((oy + y) * d + (oz + z)) * w + ox;
                    for (int x = 0; x < ax; x++, i++) {
                        long start = i * bits;
                        int si = (int) (start >>> 6), ei = (int) ((start + bits - 1) >>> 6), off = (int) (start & 63);
                        long v = si == ei ? (data[si] >>> off) & mask : ((data[si] >>> off) | (data[ei] << (64 - off))) & mask;
                        int g = v < map.length ? map[(int) v] : 0;
                        if (g != 0) s.cells[row + x] = (short) g;
                    }
                }
            }
        }
        return s;
    }

    private static Schem sponge(Map<?, ?> r) throws IOException {
        Schem s = new Schem();
        s.format = "Sponge schematic";
        s.dataVersion = Math.max(0, Nbt.num(r, "DataVersion", 0));
        Map<?, ?> meta = Nbt.map(r, "Metadata");
        s.name = clean(Nbt.str(meta, "Name"));
        s.author = clean(Nbt.str(meta, "Author"));
        Map<?, ?> blocks = Nbt.map(r, "Blocks");
        Map<?, ?> palette;
        byte[] data;
        if (blocks != null) {
            palette = Nbt.map(blocks, "Palette");
            data = Nbt.bytes(blocks, "Data");
        } else {
            palette = Nbt.map(r, "Palette");
            data = Nbt.bytes(r, "BlockData");
        }
        if (palette == null || data == null) throw new IOException("The file has no blocks in it");
        size(s, Nbt.num(r, "Width", 0) & 0xffff, Nbt.num(r, "Height", 0) & 0xffff, Nbt.num(r, "Length", 0) & 0xffff);
        if (palette.size() > MAX_PALETTE) throw new IOException("The build has too many kinds of blocks");
        int max = -1;
        for (Object v : palette.values()) {
            if (!(v instanceof Number n) || n.intValue() < 0 || n.intValue() >= (1 << 20)) throw broken();
            max = Math.max(max, n.intValue());
        }
        int[] map = new int[max + 1];
        Pal pal = new Pal(s);
        for (Map.Entry<?, ?> e : palette.entrySet()) map[((Number) e.getValue()).intValue()] = pal.of(parse(String.valueOf(e.getKey())));
        int at = 0, n = s.cells.length;
        for (int i = 0; i < n; i++) {
            int v = 0, shift = 0;
            while (true) {
                if (at >= data.length) throw broken();
                int b = data[at++];
                v |= (b & 0x7f) << shift;
                if ((b & 0x80) == 0) break;
                shift += 7;
                if (shift > 28) throw broken();
            }
            s.cells[i] = v >= 0 && v < map.length ? (short) map[v] : 0;
        }
        return s;
    }

    private static Schem mcedit(Map<?, ?> r) throws IOException {
        Schem s = new Schem();
        s.format = "MCEdit schematic";
        size(s, Nbt.num(r, "Width", 0) & 0xffff, Nbt.num(r, "Height", 0) & 0xffff, Nbt.num(r, "Length", 0) & 0xffff);
        byte[] ids = Nbt.bytes(r, "Blocks");
        byte[] meta = Nbt.bytes(r, "Data");
        byte[] addNib = Nbt.bytes(r, "AddBlocks");
        byte[] addFull = Nbt.bytes(r, "Add");
        int n = s.cells.length;
        if (ids.length < n) throw broken();
        Map<?, ?> mapping = Nbt.map(r, "SchematicaMapping");
        int[] remap = null;
        if (mapping != null) {
            remap = new int[4096];
            Arrays.fill(remap, -1);
            for (Map.Entry<?, ?> e : mapping.entrySet()) {
                if (!(e.getValue() instanceof Number num)) continue;
                int from = num.intValue();
                if (from >= 0 && from < 4096) remap[from] = LegacyIds.id(String.valueOf(e.getKey()));
            }
        }
        boolean highFirst = mapping != null;
        int[] cache = new int[4096 * 16];
        Arrays.fill(cache, -1);
        Pal pal = new Pal(s);
        for (int i = 0; i < n; i++) {
            int id = ids[i] & 0xff;
            if (addNib != null && (i >> 1) < addNib.length) {
                int a = addNib[i >> 1] & 0xff;
                int nib = ((i & 1) == 0) == highFirst ? a >> 4 : a & 15;
                id |= nib << 8;
            } else if (addFull != null && i < addFull.length) {
                id |= (addFull[i] & 0xff) << 8;
            }
            if (id >= 4096) continue;
            if (remap != null) {
                id = remap[id];
                if (id < 0) continue;
            }
            int m = meta != null && i < meta.length ? meta[i] & 15 : 0;
            int key = id << 4 | m;
            int g = cache[key];
            if (g < 0) {
                g = id == 0 ? pal.of("minecraft:air") : id == 217 ? 0 : pal.of("#legacy:" + id + ":" + m);
                cache[key] = g;
            }
            s.cells[i] = (short) g;
        }
        return s;
    }

    private static Schem structure(Map<?, ?> r) throws IOException {
        Schem s = new Schem();
        s.format = "Structure file";
        s.dataVersion = Math.max(0, Nbt.num(r, "DataVersion", 0));
        s.author = clean(Nbt.str(r, "author"));
        int[] sz = Nbt.ints(r, "size");
        if (sz == null || sz.length != 3) throw broken();
        List<?> palette = Nbt.list(r, "palette");
        if (palette == null) {
            List<?> all = Nbt.list(r, "palettes");
            if (all != null && !all.isEmpty() && all.get(0) instanceof List<?> first) palette = first;
        }
        List<?> blocks = Nbt.list(r, "blocks");
        if (palette == null || blocks == null) throw new IOException("The file has no blocks in it");
        size(s, sz[0], sz[1], sz[2]);
        if (palette.size() > MAX_PALETTE * 4) throw new IOException("The build has too many kinds of blocks");
        Pal pal = new Pal(s);
        int[] map = new int[palette.size()];
        for (int i = 0; i < map.length; i++) map[i] = pal.of(state(Nbt.map(palette.get(i))));
        for (Object o : blocks) {
            Map<?, ?> b = Nbt.map(o);
            if (b == null) continue;
            int[] pos = Nbt.ints(b, "pos");
            int st = Nbt.num(b, "state", -1);
            if (pos == null || pos.length != 3 || st < 0 || st >= map.length) continue;
            int x = pos[0], y = pos[1], z = pos[2];
            if (x < 0 || y < 0 || z < 0 || x >= s.w || y >= s.h || z >= s.d) continue;
            s.cells[(y * s.d + z) * s.w + x] = (short) map[st];
        }
        return s;
    }

    private static Schem bedrock(Map<?, ?> r) throws IOException {
        Schem s = new Schem();
        s.format = "Bedrock structure";
        int[] sz = Nbt.ints(r, "size");
        if (sz == null || sz.length != 3) throw broken();
        Map<?, ?> st = Nbt.map(r, "structure");
        List<?> layers = Nbt.list(st, "block_indices");
        List<?> bp = Nbt.list(Nbt.map(Nbt.map(st, "palette"), "default"), "block_palette");
        if (layers == null || layers.isEmpty() || bp == null) throw new IOException("The file has no blocks in it");
        size(s, sz[0], sz[1], sz[2]);
        int w = s.w, h = s.h, d = s.d, total = s.cells.length;
        int[] l0 = Nbt.ints(layers.get(0));
        int[] l1 = layers.size() > 1 ? Nbt.ints(layers.get(1)) : null;
        if (l0 == null || l0.length != total) throw broken();
        if (l1 != null && l1.length != total) l1 = null;
        int n = bp.size();
        if (n > MAX_PALETTE * 4) throw new IOException("The build has too many kinds of blocks");
        String[] conv = new String[n];
        boolean[] water = new boolean[n];
        for (int i = 0; i < n; i++) {
            Map<?, ?> e = Nbt.map(bp.get(i));
            String nm = Nbt.str(e, "name");
            LinkedHashMap<String, Object> states = new LinkedHashMap<>();
            Map<?, ?> sm = Nbt.map(e, "states");
            if (sm != null)
                for (Map.Entry<?, ?> x : sm.entrySet()) states.put(String.valueOf(x.getKey()), x.getValue());
            String j;
            try {
                j = BedrockNames.toJava(nm, states);
            } catch (RuntimeException ex) {
                j = "";
            }
            conv[i] = parse(j);
            String low = nm.toLowerCase(Locale.ROOT);
            water[i] = low.equals("minecraft:water") || low.equals("minecraft:flowing_water") || low.equals("water") || low.equals("flowing_water");
        }
        Pal pal = new Pal(s);
        int[] dry = new int[n], wet = new int[n];
        Arrays.fill(dry, -1);
        Arrays.fill(wet, -1);
        int wetNothing = -1;
        int i = 0;
        for (int x = 0; x < w; x++) {
            for (int y = 0; y < h; y++) {
                for (int z = 0; z < d; z++, i++) {
                    int v = l0[i];
                    boolean wl = false;
                    if (l1 != null) {
                        int u = l1[i];
                        wl = u >= 0 && u < n && water[u];
                    }
                    int g;
                    if (v < 0 || v >= n) {
                        if (wl) {
                            if (wetNothing < 0) wetNothing = pal.of("minecraft:water");
                            g = wetNothing;
                        } else {
                            g = 0;
                        }
                    } else if (wl) {
                        if (wet[v] < 0) wet[v] = pal.of(waterlog(conv[v]));
                        g = wet[v];
                    } else {
                        if (dry[v] < 0) dry[v] = pal.of(conv[v]);
                        g = dry[v];
                    }
                    s.cells[(y * d + z) * w + x] = (short) g;
                }
            }
        }
        return s;
    }

    private static String waterlog(String state) {
        if (state.isEmpty() || state.equals("minecraft:air")) return "minecraft:water";
        if (state.contains("waterlogged=")) return state;
        int b = state.indexOf('[');
        if (b < 0) return state + "[waterlogged=true]";
        return state.substring(0, state.length() - 1) + ",waterlogged=true]";
    }

    private static final class Section {
        long x, y, z;
        short one;
        short[] cells;
    }

    private static Schem axiom(byte[] raw) throws IOException {
        Schem s = new Schem();
        s.format = "Axiom blueprint";
        int at = 4;
        if (raw.length < at + 4) throw broken();
        int hl = be32(raw, at);
        at += 4;
        if (hl < 0 || hl > raw.length - at) throw new IOException("This Axiom blueprint could not be read");
        Map<String, Object> header = null;
        try {
            header = Nbt.read(raw, at, at + hl, false, true, null, null);
        } catch (IOException e) {
            try {
                header = Nbt.read(raw, at, at + hl, false, false, null, null);
            } catch (IOException e2) {
                header = null;
            }
        }
        if (header != null) {
            s.name = clean(Nbt.str(header, "Name"));
            s.author = clean(Nbt.str(header, "Author"));
        }
        at += hl;
        if (raw.length < at + 4) throw new IOException("This Axiom blueprint could not be read");
        int tl = be32(raw, at);
        at += 4;
        if (tl < 0 || tl > raw.length - at) throw new IOException("This Axiom blueprint could not be read");
        at += tl;
        if (raw.length < at + 4) throw new IOException("This Axiom blueprint could not be read");
        int bl = be32(raw, at);
        at += 4;
        int stop = bl > 0 && bl <= raw.length - at ? at + bl : raw.length;
        byte[] packed = Arrays.copyOfRange(raw, at, stop);
        Map<String, Object> root;
        try {
            root = Nbt.read(Nbt.unpack(packed), false, SKIP);
        } catch (IOException e) {
            throw new IOException("This Axiom blueprint could not be read");
        }
        s.dataVersion = Math.max(0, Nbt.num(root, "DataVersion", 0));
        List<?> regions = Nbt.list(root, "BlockRegion");
        if (regions == null) throw new IOException("This Axiom blueprint could not be read");
        if (regions.size() > 8192) throw tooBig();
        Pal pal = new Pal(s);
        HashMap<String, Integer> cache = new HashMap<>();
        List<Section> secs = new ArrayList<>();
        long minX = Long.MAX_VALUE, minY = Long.MAX_VALUE, minZ = Long.MAX_VALUE;
        long maxX = Long.MIN_VALUE, maxY = Long.MIN_VALUE, maxZ = Long.MIN_VALUE;
        for (Object o : regions) {
            Map<?, ?> reg = Nbt.map(o);
            if (reg == null) throw new IOException("This Axiom blueprint could not be read");
            if (!(reg.get("X") instanceof Number nx) || !(reg.get("Y") instanceof Number ny) || !(reg.get("Z") instanceof Number nz))
                throw new IOException("This Axiom blueprint could not be read");
            Map<?, ?> bs = Nbt.map(reg, "BlockStates");
            List<?> plist = Nbt.list(bs, "palette");
            if (plist == null || plist.isEmpty() || plist.size() > 4096) throw new IOException("This Axiom blueprint could not be read");
            int[] map = new int[plist.size()];
            for (int i = 0; i < map.length; i++) {
                String st = state(Nbt.map(plist.get(i)));
                Integer c = cache.get(st);
                if (c == null) {
                    c = pal.of(st);
                    cache.put(st, c);
                }
                map[i] = c;
            }
            Section sec = new Section();
            sec.x = nx.longValue();
            sec.y = ny.longValue();
            sec.z = nz.longValue();
            if (Math.abs(sec.x) > (1 << 26) || Math.abs(sec.y) > (1 << 26) || Math.abs(sec.z) > (1 << 26)) throw tooBig();
            long[] data = Nbt.longs(bs, "data");
            if (map.length == 1 || data == null) {
                if (map.length != 1) throw new IOException("This Axiom blueprint could not be read");
                sec.one = (short) map[0];
                if (sec.one == 0) continue;
            } else {
                int bits = sectionBits(map.length, data.length);
                if (bits < 0) throw new IOException("This Axiom blueprint could not be read");
                int per = 64 / bits;
                long mask = (1L << bits) - 1;
                short[] c = new short[4096];
                boolean any = false;
                for (int i = 0; i < 4096; i++) {
                    long v = (data[i / per] >>> ((i % per) * bits)) & mask;
                    int g = v < map.length ? map[(int) v] : 0;
                    c[i] = (short) g;
                    if (g != 0) any = true;
                }
                if (!any) continue;
                sec.cells = c;
            }
            int lx = 15, ly = 15, lz = 15, hx = 0, hy = 0, hz = 0;
            if (sec.cells != null) {
                lx = 16;
                for (int i = 0; i < 4096; i++) {
                    if (sec.cells[i] == 0) continue;
                    int x = i & 15, z = (i >> 4) & 15, y = i >> 8;
                    lx = Math.min(lx, x);
                    ly = Math.min(ly, y);
                    lz = Math.min(lz, z);
                    hx = Math.max(hx, x);
                    hy = Math.max(hy, y);
                    hz = Math.max(hz, z);
                }
            } else {
                lx = 0;
                ly = 0;
                lz = 0;
                hx = 15;
                hy = 15;
                hz = 15;
            }
            minX = Math.min(minX, sec.x * 16 + lx);
            minY = Math.min(minY, sec.y * 16 + ly);
            minZ = Math.min(minZ, sec.z * 16 + lz);
            maxX = Math.max(maxX, sec.x * 16 + hx);
            maxY = Math.max(maxY, sec.y * 16 + hy);
            maxZ = Math.max(maxZ, sec.z * 16 + hz);
            secs.add(sec);
        }
        if (secs.isEmpty()) throw new IOException("The file has no blocks in it");
        size(s, maxX - minX + 1, maxY - minY + 1, maxZ - minZ + 1);
        int w = s.w, h = s.h, d = s.d;
        for (Section sec : secs) {
            long bx = sec.x * 16 - minX, by = sec.y * 16 - minY, bz = sec.z * 16 - minZ;
            for (int i = 0; i < 4096; i++) {
                int g = sec.cells == null ? sec.one : sec.cells[i];
                if (g == 0) continue;
                long x = bx + (i & 15), z = bz + ((i >> 4) & 15), y = by + (i >> 8);
                if (x < 0 || y < 0 || z < 0 || x >= w || y >= h || z >= d) continue;
                s.cells[(int) ((y * d + z) * w + x)] = (short) g;
            }
        }
        return s;
    }

    private static int sectionBits(int paletteSize, int longs) {
        int want = Math.max(4, 32 - Integer.numberOfLeadingZeros(paletteSize - 1));
        for (int b = want; b <= 32; b++) {
            int per = 64 / b;
            if ((4096 + per - 1) / per == longs) return b;
        }
        return -1;
    }

    static String state(Map<?, ?> entry) {
        if (entry == null) return "";
        String name = Nbt.str(entry, "Name");
        Map<?, ?> props = Nbt.map(entry, "Properties");
        List<String[]> kv = new ArrayList<>();
        if (props != null)
            for (Map.Entry<?, ?> e : props.entrySet()) {
                Object v = e.getValue();
                String sv = v instanceof String str ? str : v instanceof Number num ? String.valueOf(num) : null;
                if (sv != null) kv.add(new String[] {String.valueOf(e.getKey()), sv});
            }
        return norm(name, kv);
    }

    static String parse(String full) {
        if (full == null) return "";
        String t = full.trim();
        if (t.isEmpty()) return "";
        if (t.startsWith("#legacy:")) return legacy(t);
        int b = t.indexOf('[');
        String name = b < 0 ? t : t.substring(0, b);
        List<String[]> kv = new ArrayList<>();
        if (b >= 0) {
            int e = t.lastIndexOf(']');
            String inside = e > b ? t.substring(b + 1, e) : t.substring(b + 1);
            for (String part : inside.split(",")) {
                int q = part.indexOf('=');
                if (q <= 0) continue;
                kv.add(new String[] {part.substring(0, q).trim(), part.substring(q + 1).trim()});
            }
        }
        return norm(name, kv);
    }

    private static String legacy(String t) {
        String[] p = t.split(":");
        if (p.length != 3) return "";
        try {
            int id = Integer.parseInt(p[1]), m = Integer.parseInt(p[2]);
            if (id < 0 || id > 4095 || m < 0 || m > 15) return "";
            if (id == 0) return "minecraft:air";
            return "#legacy:" + id + ":" + m;
        } catch (NumberFormatException e) {
            return "";
        }
    }

    static String norm(String rawName, List<String[]> props) {
        String name = rawName == null ? "" : rawName.trim().toLowerCase(Locale.ROOT);
        if (name.isEmpty()) return "";
        if (name.indexOf(':') < 0) name = "minecraft:" + name;
        int c = name.indexOf(':');
        if (c <= 0 || c == name.length() - 1 || name.indexOf(':', c + 1) >= 0) return "";
        if (!ok(name.substring(0, c), false) || !ok(name.substring(c + 1), true)) return "";
        if (name.equals("minecraft:air") || name.equals("minecraft:cave_air") || name.equals("minecraft:void_air")) return "minecraft:air";
        if (name.equals("minecraft:structure_void")) return "";
        StringBuilder sb = new StringBuilder(name);
        int n = 0;
        for (String[] kv : props) {
            String k = kv[0].trim().toLowerCase(Locale.ROOT), v = kv[1].trim().toLowerCase(Locale.ROOT);
            if (!prop(k) || !prop(v)) continue;
            sb.append(n++ == 0 ? '[' : ',').append(k).append('=').append(v);
        }
        if (n > 0) sb.append(']');
        return sb.toString();
    }

    private static boolean ok(String s, boolean path) {
        if (s.isEmpty() || s.length() > 128) return false;
        for (int i = 0; i < s.length(); i++) {
            char ch = s.charAt(i);
            boolean good = (ch >= 'a' && ch <= 'z') || (ch >= '0' && ch <= '9') || ch == '_' || ch == '.' || ch == '-' || (path && ch == '/');
            if (!good) return false;
        }
        return true;
    }

    private static boolean prop(String s) {
        if (s.isEmpty() || s.length() > 64) return false;
        for (int i = 0; i < s.length(); i++) {
            char ch = s.charAt(i);
            if (!((ch >= 'a' && ch <= 'z') || (ch >= '0' && ch <= '9') || ch == '_')) return false;
        }
        return true;
    }

    private static String clean(String s) {
        if (s == null) return "";
        StringBuilder b = new StringBuilder();
        for (int i = 0; i < s.length() && b.length() < 128; i++) {
            char ch = s.charAt(i);
            if (ch >= 32 && ch != 127) b.append(ch);
        }
        return b.toString().trim();
    }

    private static int be32(byte[] a, int at) {
        return (a[at] & 0xff) << 24 | (a[at + 1] & 0xff) << 16 | (a[at + 2] & 0xff) << 8 | (a[at + 3] & 0xff);
    }

    static String ext(String fn) {
        int dot = fn.lastIndexOf('.');
        return dot < 0 ? "" : fn.substring(dot + 1).toLowerCase(Locale.ROOT);
    }

    static String base(String fn) {
        int dot = fn.lastIndexOf('.');
        return clean(dot <= 0 ? fn : fn.substring(0, dot));
    }
}
