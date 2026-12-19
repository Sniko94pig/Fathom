import java.io.ByteArrayInputStream;
import java.io.ByteArrayOutputStream;
import java.io.DataInputStream;
import java.io.DataOutputStream;
import java.io.IOException;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.Paths;
import java.util.ArrayList;
import java.util.HashSet;
import java.util.List;
import java.util.Locale;
import java.util.Set;
import java.util.regex.Matcher;
import java.util.regex.Pattern;
import java.util.zip.ZipEntry;
import java.util.zip.ZipInputStream;
import java.util.zip.ZipOutputStream;

public final class Rebrand {
    private static final String KEEP = "Night Client encryption";
    private static final String HOLD = "\u0001keep\u0001";
    private static final String SITE = "https://github.com/Sniko94pig/Fathom";
    private static final String REPO = "github.com/Sniko94pig/Fathom";
    private static final long TIME = 1704067200000L;
    private static final Pattern DROP = Pattern.compile("META-INF/jars/Night-(Client|Addons)-[^/]*\\.jar|LICENSE-Night-Client\\.txt|assets/nightclient_universal/.*",
            Pattern.CASE_INSENSITIVE);
    private static final Pattern BARITONE = Pattern.compile("META-INF/jars/Baritone-MC[^/]*\\.jar", Pattern.CASE_INSENSITIVE);
    private static int changed;
    private static int dropped;
    private static String host;

    public static void main(String[] args) throws IOException {
        byte[] data = Files.readAllBytes(Paths.get(args[0]));
        host = homepage(data);
        List<String> kept = new ArrayList<>();
        byte[] out = outer(data, kept);
        Files.write(Paths.get(args[1]), out);
        System.out.println("kept " + kept.size() + " Baritone jars, left out " + dropped + " entries, rebranded " + changed + " entries");
    }

    private static String homepage(byte[] data) throws IOException {
        try (ZipInputStream in = new ZipInputStream(new ByteArrayInputStream(data))) {
            ZipEntry e;
            while ((e = in.getNextEntry()) != null) {
                if (!e.getName().equals("fabric.mod.json")) continue;
                Matcher m = Pattern.compile("\"homepage\"\\s*:\\s*\"(?:https?://)?([^\"/]+)").matcher(new String(in.readAllBytes(), StandardCharsets.UTF_8));
                if (!m.find()) return null;
                String h = m.group(1).toLowerCase(Locale.ROOT);
                return h.contains("github.com") || h.indexOf('.') < 0 ? null : h;
            }
        }
        return null;
    }

    private static String text(String s) {
        boolean site = host != null && s.toLowerCase(Locale.ROOT).contains(host);
        if (!site && s.indexOf("Night Client") < 0) return s;
        String r = s.replace(KEEP, HOLD);
        if (site) r = mixed(r.replace("https://" + host, SITE).replace("http://" + host, SITE)).replace(host, REPO);
        r = r.replace("Night Client", "Fathom");
        return r.replace(HOLD, KEEP);
    }

    private static String mixed(String s) {
        StringBuilder b = new StringBuilder(s.length());
        int i = 0;
        for (int j = 0; j + host.length() <= s.length(); j++) {
            if (!s.regionMatches(true, j, host, 0, host.length())) continue;
            b.append(s, i, j).append(s.startsWith(host, j) ? host : "Fathom");
            i = j + host.length();
            j = i - 1;
        }
        return b.append(s, i, s.length()).toString();
    }

    private static byte[] outer(byte[] data, List<String> kept) throws IOException {
        ByteArrayOutputStream bo = new ByteArrayOutputStream(data.length);
        try (ZipInputStream in = new ZipInputStream(new ByteArrayInputStream(data)); ZipOutputStream out = new ZipOutputStream(bo)) {
            Set<String> seen = new HashSet<>();
            ZipEntry e;
            while ((e = in.getNextEntry()) != null) {
                String name = e.getName();
                if (!seen.add(name)) continue;
                if (name.equals("fabric.mod.json") || DROP.matcher(name).matches()) {
                    if (!name.equals("fabric.mod.json")) dropped++;
                    continue;
                }
                byte[] b = in.readAllBytes();
                if (BARITONE.matcher(name).matches()) kept.add(name);
                if (!e.isDirectory()) b = file(name, b);
                put(out, name, b);
            }
            put(out, "fabric.mod.json", manifest(kept).getBytes(StandardCharsets.UTF_8));
        }
        return bo.toByteArray();
    }

    private static String manifest(List<String> jars) {
        StringBuilder b = new StringBuilder();
        b.append("{\n  \"schemaVersion\": 1,\n  \"id\": \"fathom_baritone\",\n  \"version\": \"1.0.0\",\n");
        b.append("  \"name\": \"Baritone (all versions)\",\n");
        b.append("  \"description\": \"Baritone for every Minecraft version from 1.20 to 26.3. Fabric picks the build that matches your game.\",\n");
        b.append("  \"authors\": [\"leijurv\", \"Brady\"],\n");
        b.append("  \"contact\": {\"sources\": \"https://github.com/cabaletta/baritone\"},\n");
        b.append("  \"license\": \"LGPL-3.0-or-later\",\n  \"environment\": \"client\",\n  \"jars\": [");
        for (int i = 0; i < jars.size(); i++) {
            b.append(i == 0 ? "\n" : ",\n").append("    {\"file\": \"").append(jars.get(i)).append("\"}");
        }
        b.append(jars.isEmpty() ? "]\n}\n" : "\n  ]\n}\n");
        return b.toString();
    }

    private static void put(ZipOutputStream out, String name, byte[] b) throws IOException {
        ZipEntry o = new ZipEntry(name);
        o.setTime(TIME);
        out.putNextEntry(o);
        out.write(b);
        out.closeEntry();
    }

    private static byte[] jar(byte[] data) throws IOException {
        ByteArrayOutputStream bo = new ByteArrayOutputStream(data.length);
        try (ZipInputStream in = new ZipInputStream(new ByteArrayInputStream(data)); ZipOutputStream out = new ZipOutputStream(bo)) {
            Set<String> seen = new HashSet<>();
            ZipEntry e;
            while ((e = in.getNextEntry()) != null) {
                String name = e.getName();
                if (!seen.add(name)) continue;
                byte[] b = in.readAllBytes();
                if (!e.isDirectory()) b = file(name, b);
                ZipEntry o = new ZipEntry(name);
                o.setTime(TIME);
                out.putNextEntry(o);
                out.write(b);
                out.closeEntry();
            }
        }
        return bo.toByteArray();
    }

    private static byte[] file(String name, byte[] b) throws IOException {
        String lower = name.toLowerCase(Locale.ROOT);
        if (lower.endsWith(".jar")) return jar(b);
        if (lower.endsWith(".class")) return classFile(b);
        if (lower.endsWith(".json") || lower.endsWith(".txt") || lower.endsWith(".properties") || lower.endsWith(".mcmeta")
                || lower.endsWith(".lang") || lower.endsWith(".md")) {
            String s = new String(b, StandardCharsets.UTF_8);
            String r = text(s);
            if (r.equals(s)) return b;
            changed++;
            return r.getBytes(StandardCharsets.UTF_8);
        }
        return b;
    }

    private static byte[] classFile(byte[] b) throws IOException {
        DataInputStream in = new DataInputStream(new ByteArrayInputStream(b));
        ByteArrayOutputStream bo = new ByteArrayOutputStream(b.length + 64);
        DataOutputStream out = new DataOutputStream(bo);
        int magic = in.readInt();
        if (magic != 0xCAFEBABE) return b;
        out.writeInt(magic);
        out.writeShort(in.readUnsignedShort());
        out.writeShort(in.readUnsignedShort());
        int count = in.readUnsignedShort();
        out.writeShort(count);
        boolean touched = false;
        for (int i = 1; i < count; i++) {
            int tag = in.readUnsignedByte();
            out.writeByte(tag);
            switch (tag) {
                case 1: {
                    String s = in.readUTF();
                    String r = text(s);
                    if (!r.equals(s)) touched = true;
                    out.writeUTF(r);
                    break;
                }
                case 3:
                case 4:
                case 9:
                case 10:
                case 11:
                case 12:
                case 17:
                case 18:
                    out.writeInt(in.readInt());
                    break;
                case 5:
                case 6:
                    out.writeLong(in.readLong());
                    i++;
                    break;
                case 7:
                case 8:
                case 16:
                case 19:
                case 20:
                    out.writeShort(in.readUnsignedShort());
                    break;
                case 15:
                    out.writeByte(in.readUnsignedByte());
                    out.writeShort(in.readUnsignedShort());
                    break;
                default:
                    return b;
            }
        }
        if (!touched) return b;
        out.write(in.readAllBytes());
        out.flush();
        changed++;
        return bo.toByteArray();
    }
}
