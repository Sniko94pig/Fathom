package fathom.mc;

import java.io.ByteArrayOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.nio.charset.StandardCharsets;
import java.util.AbstractList;
import java.util.ArrayList;
import java.util.Collections;
import java.util.HashMap;
import java.util.LinkedHashMap;
import java.util.List;
import java.util.Map;
import java.util.Set;
import java.util.zip.GZIPInputStream;
import java.util.zip.InflaterInputStream;
import java.util.zip.ZipException;

final class Nbt {
    static final int END = 0, BYTE = 1, SHORT = 2, INT = 3, LONG = 4, FLOAT = 5, DOUBLE = 6, BYTE_ARRAY = 7, STRING = 8, LIST = 9,
            COMPOUND = 10, INT_ARRAY = 11, LONG_ARRAY = 12;
    static final int MAX_DEPTH = 512;
    static final int MAX_TAGS = 6_000_000;
    static final int MAX_UNPACKED = 256 << 20;
    private static final int[] MIN_SIZE = {0, 1, 2, 4, 8, 4, 8, 4, 2, 5, 1, 4, 4};

    static final class Ints extends AbstractList<Object> {
        final int[] a;

        Ints(int[] a) {
            this.a = a;
        }

        @Override
        public Object get(int i) {
            return a[i];
        }

        @Override
        public int size() {
            return a.length;
        }
    }

    private final byte[] b;
    private final int end;
    private final boolean le;
    private final Set<String> skip;
    private final Map<String, String> words = new HashMap<>();
    private int p;
    private int tags;

    private Nbt(byte[] data, int from, int to, boolean little, Set<String> skip) {
        b = data;
        p = from;
        end = to;
        le = little;
        this.skip = skip == null ? Collections.emptySet() : skip;
    }

    static boolean gzip(byte[] d) {
        return d.length >= 2 && (d[0] & 0xff) == 0x1f && (d[1] & 0xff) == 0x8b;
    }

    static boolean zlib(byte[] d) {
        if (d.length < 2) return false;
        int a = d[0] & 0xff, c = d[1] & 0xff;
        return (a & 0x0f) == 8 && (a >> 4) <= 7 && ((a << 8) | c) % 31 == 0;
    }

    static byte[] unpack(byte[] d) throws IOException {
        try {
            if (gzip(d)) return inflate(new GZIPInputStream(new java.io.ByteArrayInputStream(d), 65536));
            if (zlib(d)) return inflate(new InflaterInputStream(new java.io.ByteArrayInputStream(d)));
        } catch (ZipException | java.io.EOFException e) {
            throw new IOException("The file is broken");
        }
        return d;
    }

    private static byte[] inflate(InputStream in) throws IOException {
        try (InputStream s = in) {
            ByteArrayOutputStream o = new ByteArrayOutputStream(65536);
            byte[] buf = new byte[65536];
            long total = 0;
            while (true) {
                int n = s.read(buf);
                if (n < 0) break;
                total += n;
                if (total > MAX_UNPACKED) throw new IOException("The file is too big to read");
                o.write(buf, 0, n);
            }
            return o.toByteArray();
        } catch (ZipException | java.io.EOFException e) {
            throw new IOException("The file is broken");
        }
    }

    static Map<String, Object> read(byte[] data, boolean little, Set<String> skip) throws IOException {
        return new Nbt(data, 0, data.length, little, skip).root(true);
    }

    static Map<String, Object> read(byte[] data, int from, int to, boolean little, boolean named, Set<String> skip, int[] used) throws IOException {
        if (from < 0 || to > data.length || from > to) throw new IOException("The file is broken");
        Nbt r = new Nbt(data, from, to, little, skip);
        Map<String, Object> m = r.root(named);
        if (used != null && used.length > 0) used[0] = r.p - from;
        return m;
    }

    private Map<String, Object> root(boolean named) throws IOException {
        int t = u8();
        if (t != COMPOUND) throw new IOException("This is not a schematic file");
        if (named) str();
        Map<String, Object> m = compound(0, true);
        if (m == null) throw broken();
        return m;
    }

    private static IOException broken() {
        return new IOException("The file is broken");
    }

    private void need(long n) throws IOException {
        if (n < 0 || n > end - p) throw broken();
    }

    private int u8() throws IOException {
        need(1);
        return b[p++] & 0xff;
    }

    private short i16() throws IOException {
        need(2);
        int a = b[p] & 0xff, c = b[p + 1] & 0xff;
        p += 2;
        return (short) (le ? (c << 8) | a : (a << 8) | c);
    }

    private int i32() throws IOException {
        need(4);
        int v;
        if (le) v = (b[p] & 0xff) | (b[p + 1] & 0xff) << 8 | (b[p + 2] & 0xff) << 16 | (b[p + 3] & 0xff) << 24;
        else v = (b[p] & 0xff) << 24 | (b[p + 1] & 0xff) << 16 | (b[p + 2] & 0xff) << 8 | (b[p + 3] & 0xff);
        p += 4;
        return v;
    }

    private long i64() throws IOException {
        need(8);
        long v = 0;
        if (le) {
            for (int k = 7; k >= 0; k--) v = (v << 8) | (b[p + k] & 0xff);
        } else {
            for (int k = 0; k < 8; k++) v = (v << 8) | (b[p + k] & 0xff);
        }
        p += 8;
        return v;
    }

    private void count() throws IOException {
        if (++tags > MAX_TAGS) throw new IOException("The file has too much in it to read");
    }

    private String str() throws IOException {
        int n = i16() & 0xffff;
        need(n);
        String s = text(p, n);
        p += n;
        if (n <= 64) {
            String w = words.get(s);
            if (w != null) return w;
            if (words.size() < 65536) words.put(s, s);
        }
        return s;
    }

    private String text(int at, int n) {
        boolean ascii = true;
        for (int k = at; k < at + n && ascii; k++) ascii = b[k] > 0;
        if (ascii) return new String(b, at, n, StandardCharsets.ISO_8859_1);
        if (le) return new String(b, at, n, StandardCharsets.UTF_8);
        char[] out = new char[n];
        int o = 0, i = at, e = at + n;
        while (i < e) {
            int c = b[i] & 0xff;
            if (c < 0x80) {
                out[o++] = (char) c;
                i++;
            } else if ((c & 0xe0) == 0xc0 && i + 1 < e) {
                out[o++] = (char) (((c & 0x1f) << 6) | (b[i + 1] & 0x3f));
                i += 2;
            } else if ((c & 0xf0) == 0xe0 && i + 2 < e) {
                out[o++] = (char) (((c & 0x0f) << 12) | ((b[i + 1] & 0x3f) << 6) | (b[i + 2] & 0x3f));
                i += 3;
            } else {
                return new String(b, at, n, StandardCharsets.UTF_8);
            }
        }
        return new String(out, 0, o);
    }

    private Map<String, Object> compound(int depth, boolean keep) throws IOException {
        if (depth > MAX_DEPTH) throw new IOException("The file is nested too deep");
        LinkedHashMap<String, Object> m = keep ? new LinkedHashMap<>() : null;
        while (true) {
            int t = u8();
            if (t == END) break;
            if (t > LONG_ARRAY) throw broken();
            count();
            String name = str();
            boolean k = keep && !skip.contains(name);
            Object v = payload(t, depth + 1, k);
            if (k) m.put(name, v);
        }
        return m;
    }

    private Object payload(int t, int depth, boolean keep) throws IOException {
        if (depth > MAX_DEPTH) throw new IOException("The file is nested too deep");
        switch (t) {
            case BYTE: {
                byte v = (byte) u8();
                return keep ? Byte.valueOf(v) : null;
            }
            case SHORT: {
                short v = i16();
                return keep ? Short.valueOf(v) : null;
            }
            case INT: {
                int v = i32();
                return keep ? Integer.valueOf(v) : null;
            }
            case LONG: {
                long v = i64();
                return keep ? Long.valueOf(v) : null;
            }
            case FLOAT: {
                int v = i32();
                return keep ? Float.valueOf(Float.intBitsToFloat(v)) : null;
            }
            case DOUBLE: {
                long v = i64();
                return keep ? Double.valueOf(Double.longBitsToDouble(v)) : null;
            }
            case BYTE_ARRAY: {
                int n = i32();
                need(n);
                byte[] a = null;
                if (keep) a = java.util.Arrays.copyOfRange(b, p, p + n);
                p += n;
                return a;
            }
            case STRING: {
                String s = str();
                return keep ? s : null;
            }
            case LIST:
                return list(depth, keep);
            case COMPOUND:
                return compound(depth, keep);
            case INT_ARRAY: {
                int n = i32();
                if (n < 0) throw broken();
                need(4L * n);
                if (!keep) {
                    p += 4 * n;
                    return null;
                }
                int[] a = new int[n];
                for (int k = 0; k < n; k++) a[k] = i32();
                return a;
            }
            case LONG_ARRAY: {
                int n = i32();
                if (n < 0) throw broken();
                need(8L * n);
                if (!keep) {
                    p += 8 * n;
                    return null;
                }
                long[] a = new long[n];
                for (int k = 0; k < n; k++) a[k] = i64();
                return a;
            }
            default:
                throw broken();
        }
    }

    private Object list(int depth, boolean keep) throws IOException {
        int et = u8();
        int n = i32();
        if (n < 0 || et > LONG_ARRAY) throw broken();
        if (et == END) return keep ? new ArrayList<Object>() : null;
        need((long) n * MIN_SIZE[et]);
        if (et == INT) {
            if (!keep) {
                p += 4 * n;
                return null;
            }
            int[] a = new int[n];
            for (int k = 0; k < n; k++) a[k] = i32();
            return new Ints(a);
        }
        ArrayList<Object> out = keep ? new ArrayList<>(Math.min(n, 4096)) : null;
        for (int k = 0; k < n; k++) {
            count();
            Object v = payload(et, depth + 1, keep);
            if (keep) out.add(v);
        }
        return out;
    }

    static Map<?, ?> map(Object o) {
        return o instanceof Map<?, ?> m ? m : null;
    }

    static Map<?, ?> map(Map<?, ?> m, String k) {
        return m == null ? null : map(m.get(k));
    }

    static List<?> list(Map<?, ?> m, String k) {
        if (m == null) return null;
        Object o = m.get(k);
        return o instanceof List<?> l ? l : null;
    }

    static boolean has(Map<?, ?> m, String k) {
        return m != null && m.get(k) != null;
    }

    static int num(Map<?, ?> m, String k, int def) {
        if (m == null) return def;
        Object o = m.get(k);
        return o instanceof Number n ? n.intValue() : def;
    }

    static String str(Map<?, ?> m, String k) {
        if (m == null) return "";
        Object o = m.get(k);
        return o instanceof String s ? s : "";
    }

    static byte[] bytes(Map<?, ?> m, String k) {
        if (m == null) return null;
        Object o = m.get(k);
        return o instanceof byte[] a ? a : null;
    }

    static long[] longs(Map<?, ?> m, String k) {
        if (m == null) return null;
        Object o = m.get(k);
        if (o instanceof long[] a) return a;
        if (o instanceof List<?> l && l.size() <= 64 << 20) {
            long[] a = new long[l.size()];
            for (int i = 0; i < a.length; i++) {
                if (!(l.get(i) instanceof Number n)) return null;
                a[i] = n.longValue();
            }
            return a;
        }
        return null;
    }

    static int[] ints(Object o) {
        if (o instanceof int[] a) return a;
        if (o instanceof Ints l) return l.a;
        if (o instanceof byte[] a) {
            int[] r = new int[a.length];
            for (int i = 0; i < a.length; i++) r[i] = a[i];
            return r;
        }
        if (o instanceof List<?> l && l.size() <= 64 << 20) {
            int[] a = new int[l.size()];
            for (int i = 0; i < a.length; i++) {
                if (!(l.get(i) instanceof Number n)) return null;
                a[i] = n.intValue();
            }
            return a;
        }
        return null;
    }

    static int[] ints(Map<?, ?> m, String k) {
        return m == null ? null : ints(m.get(k));
    }

    static byte[] write(Map<?, ?> root, String name, boolean little) throws IOException {
        Out o = new Out(little);
        o.u8(COMPOUND);
        o.str(name == null ? "" : name);
        o.compound(root, 0);
        return o.toByteArray();
    }

    static void writeGzip(OutputStream out, Map<?, ?> root, String name) throws IOException {
        byte[] raw = write(root, name, false);
        java.util.zip.GZIPOutputStream z = new java.util.zip.GZIPOutputStream(out, 65536);
        z.write(raw);
        z.finish();
        z.flush();
    }

    static int typeOf(Object v) throws IOException {
        if (v instanceof Byte || v instanceof Boolean) return BYTE;
        if (v instanceof Short) return SHORT;
        if (v instanceof Integer) return INT;
        if (v instanceof Long) return LONG;
        if (v instanceof Float) return FLOAT;
        if (v instanceof Double) return DOUBLE;
        if (v instanceof byte[]) return BYTE_ARRAY;
        if (v instanceof String) return STRING;
        if (v instanceof List<?>) return LIST;
        if (v instanceof Map<?, ?>) return COMPOUND;
        if (v instanceof int[]) return INT_ARRAY;
        if (v instanceof long[]) return LONG_ARRAY;
        throw new IOException("Cannot save this value");
    }

    private static final class Out extends ByteArrayOutputStream {
        private final boolean le;

        Out(boolean little) {
            super(65536);
            le = little;
        }

        void u8(int v) {
            write(v & 0xff);
        }

        void i16(int v) {
            if (le) {
                u8(v);
                u8(v >> 8);
            } else {
                u8(v >> 8);
                u8(v);
            }
        }

        void i32(int v) {
            if (le) {
                for (int k = 0; k < 4; k++) u8(v >> (8 * k));
            } else {
                for (int k = 3; k >= 0; k--) u8(v >> (8 * k));
            }
        }

        void i64(long v) {
            if (le) {
                for (int k = 0; k < 8; k++) u8((int) (v >> (8 * k)));
            } else {
                for (int k = 7; k >= 0; k--) u8((int) (v >> (8 * k)));
            }
        }

        void str(String s) throws IOException {
            byte[] a;
            if (le) {
                a = s.getBytes(StandardCharsets.UTF_8);
            } else {
                ByteArrayOutputStream t = new ByteArrayOutputStream(s.length() + 8);
                for (int i = 0; i < s.length(); i++) {
                    char c = s.charAt(i);
                    if (c >= 1 && c < 0x80) {
                        t.write(c);
                    } else if (c < 0x800) {
                        t.write(0xc0 | (c >> 6));
                        t.write(0x80 | (c & 0x3f));
                    } else {
                        t.write(0xe0 | (c >> 12));
                        t.write(0x80 | ((c >> 6) & 0x3f));
                        t.write(0x80 | (c & 0x3f));
                    }
                }
                a = t.toByteArray();
            }
            if (a.length > 65535) throw new IOException("A name in the build is too long to save");
            i16(a.length);
            write(a, 0, a.length);
        }

        void compound(Map<?, ?> m, int depth) throws IOException {
            if (depth > MAX_DEPTH) throw new IOException("The build is nested too deep to save");
            for (Map.Entry<?, ?> e : m.entrySet()) {
                if (e.getValue() == null) continue;
                int t = typeOf(e.getValue());
                u8(t);
                str(String.valueOf(e.getKey()));
                value(t, e.getValue(), depth + 1);
            }
            u8(END);
        }

        void value(int t, Object v, int depth) throws IOException {
            switch (t) {
                case BYTE:
                    u8(v instanceof Boolean f ? (f ? 1 : 0) : ((Byte) v).byteValue());
                    break;
                case SHORT:
                    i16((Short) v);
                    break;
                case INT:
                    i32((Integer) v);
                    break;
                case LONG:
                    i64((Long) v);
                    break;
                case FLOAT:
                    i32(Float.floatToIntBits((Float) v));
                    break;
                case DOUBLE:
                    i64(Double.doubleToLongBits((Double) v));
                    break;
                case BYTE_ARRAY: {
                    byte[] a = (byte[]) v;
                    i32(a.length);
                    write(a, 0, a.length);
                    break;
                }
                case STRING:
                    str((String) v);
                    break;
                case LIST: {
                    List<?> l = (List<?>) v;
                    int et = l.isEmpty() ? END : typeOf(l.get(0));
                    u8(et);
                    i32(l.size());
                    if (l instanceof Ints is) {
                        for (int x : is.a) i32(x);
                        break;
                    }
                    for (Object x : l) {
                        if (x == null || typeOf(x) != et) throw new IOException("A list in the build mixes kinds of values");
                        value(et, x, depth + 1);
                    }
                    break;
                }
                case COMPOUND:
                    compound((Map<?, ?>) v, depth);
                    break;
                case INT_ARRAY: {
                    int[] a = (int[]) v;
                    i32(a.length);
                    for (int x : a) i32(x);
                    break;
                }
                case LONG_ARRAY: {
                    long[] a = (long[]) v;
                    i32(a.length);
                    for (long x : a) i64(x);
                    break;
                }
                default:
                    throw new IOException("Cannot save this value");
            }
        }
    }
}
