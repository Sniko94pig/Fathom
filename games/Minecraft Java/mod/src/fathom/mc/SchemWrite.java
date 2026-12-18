package fathom.mc;

import java.io.BufferedOutputStream;
import java.io.ByteArrayOutputStream;
import java.io.IOException;
import java.io.OutputStream;
import java.nio.file.AtomicMoveNotSupportedException;
import java.nio.file.Files;
import java.nio.file.Path;
import java.nio.file.StandardCopyOption;
import java.util.HashMap;
import java.util.LinkedHashMap;

final class SchemWrite {
    private SchemWrite() {
    }

    static void writeSponge(Path file, Schem s) throws IOException {
        if (s == null || s.cells == null || s.palette.isEmpty()) throw new IOException("There is no build to save");
        if (s.w <= 0 || s.h <= 0 || s.d <= 0 || (long) s.w * s.h * s.d != s.cells.length) throw new IOException("The build is broken");
        if (s.w > 65535 || s.h > 65535 || s.d > 65535) throw new IOException("The build is too big to save");
        int n = s.palette.size();
        int[] remap = new int[n];
        HashMap<String, Integer> seen = new HashMap<>();
        LinkedHashMap<String, Object> pal = new LinkedHashMap<>();
        for (int i = 0; i < n; i++) {
            String key = key(s.palette.get(i));
            Integer at = seen.get(key);
            if (at == null) {
                at = seen.size();
                seen.put(key, at);
                pal.put(key, at);
            }
            remap[i] = at;
        }
        int nothing = remap[0];
        ByteArrayOutputStream data = new ByteArrayOutputStream(s.cells.length + 16);
        for (short c : s.cells) {
            int v = c > 0 && c < n ? remap[c] : nothing;
            while ((v & ~0x7f) != 0) {
                data.write((v & 0x7f) | 0x80);
                v >>>= 7;
            }
            data.write(v);
        }
        LinkedHashMap<String, Object> blocks = new LinkedHashMap<>();
        blocks.put("Palette", pal);
        blocks.put("Data", data.toByteArray());
        LinkedHashMap<String, Object> meta = new LinkedHashMap<>();
        meta.put("Name", s.name == null ? "" : s.name);
        meta.put("Author", s.author == null ? "" : s.author);
        meta.put("Date", System.currentTimeMillis());
        LinkedHashMap<String, Object> sc = new LinkedHashMap<>();
        sc.put("Version", 3);
        sc.put("DataVersion", s.dataVersion);
        sc.put("Metadata", meta);
        sc.put("Width", (short) s.w);
        sc.put("Height", (short) s.h);
        sc.put("Length", (short) s.d);
        sc.put("Offset", new int[3]);
        sc.put("Blocks", blocks);
        LinkedHashMap<String, Object> root = new LinkedHashMap<>();
        root.put("Schematic", sc);
        Path dir = file.toAbsolutePath().getParent();
        if (dir != null) Files.createDirectories(dir);
        Path tmp = file.resolveSibling(file.getFileName() + ".tmp");
        try (OutputStream out = new BufferedOutputStream(Files.newOutputStream(tmp), 65536)) {
            Nbt.writeGzip(out, root, "");
        } catch (IOException e) {
            Files.deleteIfExists(tmp);
            throw e;
        }
        try {
            Files.move(tmp, file, StandardCopyOption.REPLACE_EXISTING, StandardCopyOption.ATOMIC_MOVE);
        } catch (AtomicMoveNotSupportedException e) {
            Files.move(tmp, file, StandardCopyOption.REPLACE_EXISTING);
        }
    }

    private static String key(String state) throws IOException {
        if (state == null || state.isEmpty()) return "minecraft:structure_void";
        String p = SchemRead.parse(state);
        if (p.startsWith("#legacy:")) throw new IOException("The build still has old block numbers in it");
        return p.isEmpty() ? "minecraft:structure_void" : p;
    }
}
