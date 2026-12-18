package fathom.mc;

import java.io.ByteArrayOutputStream;
import java.util.zip.CRC32;
import java.util.zip.DataFormatException;
import java.util.zip.Deflater;
import java.util.zip.Inflater;

final class Png {
    private static final int MAX_SIDE = 4096;
    private static final byte[] SIGNATURE = {(byte) 0x89, 'P', 'N', 'G', 13, 10, 26, 10};
    private static final int[][] ADAM7 = {
        {0, 0, 8, 8}, {4, 0, 8, 8}, {0, 4, 4, 8}, {2, 0, 4, 4}, {0, 2, 2, 4}, {1, 0, 2, 2}, {0, 1, 1, 2}
    };

    private Png() {
    }

    static int[] decode(byte[] data, int[] size) {
        if (data == null) return null;
        try {
            return read(data, size);
        } catch (RuntimeException | DataFormatException e) {
            return null;
        }
    }

    private static int u32(byte[] b, int p) {
        return (b[p] & 255) << 24 | (b[p + 1] & 255) << 16 | (b[p + 2] & 255) << 8 | (b[p + 3] & 255);
    }

    private static int[] read(byte[] data, int[] size) throws DataFormatException {
        if (data.length < 8) return null;
        for (int k = 0; k < 8; k++) if (data[k] != SIGNATURE[k]) return null;
        int pos = 8;
        int w = 0, h = 0, depth = 0, type = -1, interlace = 0;
        int[] palette = null;
        byte[] trns = null;
        ByteArrayOutputStream idat = new ByteArrayOutputStream();
        boolean header = false;
        while (pos + 8 <= data.length) {
            int len = u32(data, pos);
            if (len < 0 || pos + 12L + len > data.length) break;
            int t = pos + 4;
            int body = pos + 8;
            String name = new String(data, t, 4, java.nio.charset.StandardCharsets.ISO_8859_1);
            if (name.equals("IHDR")) {
                if (len < 13) return null;
                w = u32(data, body);
                h = u32(data, body + 4);
                depth = data[body + 8] & 255;
                type = data[body + 9] & 255;
                if (data[body + 10] != 0 || data[body + 11] != 0) return null;
                interlace = data[body + 12] & 255;
                header = true;
            } else if (name.equals("PLTE")) {
                int n = Math.min(256, len / 3);
                palette = new int[256];
                for (int k = 0; k < n; k++) {
                    int o = body + k * 3;
                    palette[k] = 0xFF000000 | (data[o] & 255) << 16 | (data[o + 1] & 255) << 8 | (data[o + 2] & 255);
                }
            } else if (name.equals("tRNS")) {
                trns = new byte[len];
                System.arraycopy(data, body, trns, 0, len);
            } else if (name.equals("IDAT")) {
                idat.write(data, body, len);
            } else if (name.equals("IEND")) {
                break;
            }
            pos = body + len + 4;
        }
        if (!header || w <= 0 || h <= 0 || w > MAX_SIDE || h > MAX_SIDE || interlace > 1) return null;
        int channels;
        switch (type) {
            case 0: channels = 1; break;
            case 2: channels = 3; break;
            case 3: channels = 1; break;
            case 4: channels = 2; break;
            case 6: channels = 4; break;
            default: return null;
        }
        boolean okDepth;
        if (type == 0) okDepth = depth == 1 || depth == 2 || depth == 4 || depth == 8 || depth == 16;
        else if (type == 3) okDepth = depth == 1 || depth == 2 || depth == 4 || depth == 8;
        else okDepth = depth == 8 || depth == 16;
        if (!okDepth) return null;
        if (type == 3) {
            if (palette == null) return null;
            if (trns != null) {
                for (int k = 0; k < Math.min(256, trns.length); k++) {
                    palette[k] = (palette[k] & 0xFFFFFF) | (trns[k] & 255) << 24;
                }
            }
        }
        int bits = channels * depth;
        long total = 0;
        if (interlace == 0) {
            total = (long) h * (1 + ((long) w * bits + 7) / 8);
        } else {
            for (int[] p : ADAM7) {
                int pw = (w - p[0] + p[2] - 1) / p[2];
                int ph = (h - p[1] + p[3] - 1) / p[3];
                if (pw > 0 && ph > 0) total += (long) ph * (1 + ((long) pw * bits + 7) / 8);
            }
        }
        if (total > Integer.MAX_VALUE - 16) return null;
        byte[] raw = new byte[(int) total];
        Inflater inf = new Inflater();
        try {
            inf.setInput(idat.toByteArray());
            int got = 0;
            while (got < raw.length) {
                int n = inf.inflate(raw, got, raw.length - got);
                if (n <= 0) break;
                got += n;
            }
            if (got < raw.length) return null;
        } finally {
            inf.end();
        }
        int[] out = new int[w * h];
        int bpp = Math.max(1, bits / 8);
        if (interlace == 0) {
            unfilter(raw, 0, w, h, bits, bpp);
            fill(raw, 0, w, h, bits, depth, type, palette, trns, out, w, 0, 0, 1, 1);
        } else {
            int off = 0;
            for (int[] p : ADAM7) {
                int pw = (w - p[0] + p[2] - 1) / p[2];
                int ph = (h - p[1] + p[3] - 1) / p[3];
                if (pw <= 0 || ph <= 0) continue;
                unfilter(raw, off, pw, ph, bits, bpp);
                fill(raw, off, pw, ph, bits, depth, type, palette, trns, out, w, p[0], p[1], p[2], p[3]);
                off += ph * (1 + (pw * bits + 7) / 8);
            }
        }
        if (size != null && size.length >= 2) {
            size[0] = w;
            size[1] = h;
        }
        return out;
    }

    private static void unfilter(byte[] raw, int off, int w, int h, int bits, int bpp) {
        int stride = (w * bits + 7) / 8;
        for (int y = 0; y < h; y++) {
            int row = off + y * (stride + 1);
            int f = raw[row] & 255;
            int cur = row + 1;
            int prev = y > 0 ? row - stride : -1;
            for (int i = 0; i < stride; i++) {
                int a = i >= bpp ? raw[cur + i - bpp] & 255 : 0;
                int b = prev >= 0 ? raw[prev + i] & 255 : 0;
                int c = i >= bpp && prev >= 0 ? raw[prev + i - bpp] & 255 : 0;
                int x = raw[cur + i] & 255;
                switch (f) {
                    case 1: x += a; break;
                    case 2: x += b; break;
                    case 3: x += (a + b) >> 1; break;
                    case 4: {
                        int p = a + b - c;
                        int pa = Math.abs(p - a), pb = Math.abs(p - b), pc = Math.abs(p - c);
                        x += pa <= pb && pa <= pc ? a : pb <= pc ? b : c;
                        break;
                    }
                    default: break;
                }
                raw[cur + i] = (byte) x;
            }
        }
    }

    private static int sample(byte[] raw, int rowStart, int index, int depth) {
        if (depth == 8) return raw[rowStart + index] & 255;
        if (depth == 16) return (raw[rowStart + index * 2] & 255) << 8 | (raw[rowStart + index * 2 + 1] & 255);
        int bit = index * depth;
        int b = raw[rowStart + (bit >> 3)] & 255;
        int shift = 8 - depth - (bit & 7);
        return (b >> shift) & ((1 << depth) - 1);
    }

    private static int to8(int v, int depth) {
        if (depth == 8) return v;
        if (depth == 16) return v >> 8;
        return v * 255 / ((1 << depth) - 1);
    }

    private static void fill(byte[] raw, int off, int w, int h, int bits, int depth, int type, int[] palette, byte[] trns,
                             int[] out, int outW, int x0, int y0, int dx, int dy) {
        int stride = (w * bits + 7) / 8;
        int tg = -1, tr = -1, tgr = -1, tb = -1;
        if (trns != null) {
            if (type == 0 && trns.length >= 2) tg = (trns[0] & 255) << 8 | (trns[1] & 255);
            if (type == 2 && trns.length >= 6) {
                tr = (trns[0] & 255) << 8 | (trns[1] & 255);
                tgr = (trns[2] & 255) << 8 | (trns[3] & 255);
                tb = (trns[4] & 255) << 8 | (trns[5] & 255);
            }
        }
        for (int y = 0; y < h; y++) {
            int rs = off + y * (stride + 1) + 1;
            int oy = (y0 + y * dy) * outW;
            for (int x = 0; x < w; x++) {
                int argb;
                switch (type) {
                    case 0: {
                        int g = sample(raw, rs, x, depth);
                        int v = to8(g, depth);
                        int a = g == tg ? 0 : 255;
                        argb = a << 24 | v << 16 | v << 8 | v;
                        break;
                    }
                    case 2: {
                        int r = sample(raw, rs, x * 3, depth), g = sample(raw, rs, x * 3 + 1, depth), b = sample(raw, rs, x * 3 + 2, depth);
                        int a = r == tr && g == tgr && b == tb ? 0 : 255;
                        argb = a << 24 | to8(r, depth) << 16 | to8(g, depth) << 8 | to8(b, depth);
                        break;
                    }
                    case 3: {
                        int i = sample(raw, rs, x, depth);
                        argb = palette[i & 255];
                        break;
                    }
                    case 4: {
                        int v = to8(sample(raw, rs, x * 2, depth), depth);
                        int a = to8(sample(raw, rs, x * 2 + 1, depth), depth);
                        argb = a << 24 | v << 16 | v << 8 | v;
                        break;
                    }
                    default: {
                        int r = to8(sample(raw, rs, x * 4, depth), depth), g = to8(sample(raw, rs, x * 4 + 1, depth), depth);
                        int b = to8(sample(raw, rs, x * 4 + 2, depth), depth), a = to8(sample(raw, rs, x * 4 + 3, depth), depth);
                        argb = a << 24 | r << 16 | g << 8 | b;
                        break;
                    }
                }
                out[oy + x0 + x * dx] = argb;
            }
        }
    }

    static byte[] encode(int[] argb, int w, int h) {
        if (argb == null || w <= 0 || h <= 0 || w > MAX_SIDE || h > MAX_SIDE || argb.length < w * h) return null;
        int stride = w * 4 + 1;
        byte[] raw = new byte[stride * h];
        for (int y = 0; y < h; y++) {
            int r = y * stride;
            raw[r] = 0;
            for (int x = 0; x < w; x++) {
                int c = argb[y * w + x];
                int o = r + 1 + x * 4;
                raw[o] = (byte) (c >> 16);
                raw[o + 1] = (byte) (c >> 8);
                raw[o + 2] = (byte) c;
                raw[o + 3] = (byte) (c >>> 24);
            }
        }
        Deflater def = new Deflater(Deflater.BEST_COMPRESSION);
        ByteArrayOutputStream z = new ByteArrayOutputStream(raw.length / 4 + 64);
        try {
            def.setInput(raw);
            def.finish();
            byte[] buf = new byte[8192];
            while (!def.finished()) {
                int n = def.deflate(buf);
                if (n <= 0 && def.needsInput()) break;
                z.write(buf, 0, n);
            }
        } finally {
            def.end();
        }
        ByteArrayOutputStream out = new ByteArrayOutputStream(z.size() + 64);
        out.write(SIGNATURE, 0, 8);
        byte[] ihdr = new byte[13];
        put32(ihdr, 0, w);
        put32(ihdr, 4, h);
        ihdr[8] = 8;
        ihdr[9] = 6;
        chunk(out, "IHDR", ihdr);
        chunk(out, "IDAT", z.toByteArray());
        chunk(out, "IEND", new byte[0]);
        return out.toByteArray();
    }

    private static void put32(byte[] b, int p, int v) {
        b[p] = (byte) (v >>> 24);
        b[p + 1] = (byte) (v >>> 16);
        b[p + 2] = (byte) (v >>> 8);
        b[p + 3] = (byte) v;
    }

    private static void chunk(ByteArrayOutputStream out, String type, byte[] body) {
        byte[] head = new byte[8];
        put32(head, 0, body.length);
        for (int k = 0; k < 4; k++) head[4 + k] = (byte) type.charAt(k);
        CRC32 crc = new CRC32();
        crc.update(head, 4, 4);
        crc.update(body, 0, body.length);
        byte[] tail = new byte[4];
        put32(tail, 0, (int) crc.getValue());
        out.write(head, 0, 8);
        out.write(body, 0, body.length);
        out.write(tail, 0, 4);
    }
}
