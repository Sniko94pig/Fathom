package fathom.mc;

import java.util.List;
import java.util.Map;

final class IconModels {
    static final double[] IDENT = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
    static final double[] SIDE_LIGHT = lights(true);
    static final double[] FRONT_LIGHT = lights(false);
    static final String[] DIRS = {"down", "up", "north", "south", "west", "east"};
    static final int[][] FACE = {
        {0, 0, 1, 0, 0, 0, 1, 0, 0, 1, 0, 1},
        {0, 1, 0, 0, 1, 1, 1, 1, 1, 1, 1, 0},
        {1, 1, 0, 1, 0, 0, 0, 0, 0, 0, 1, 0},
        {0, 1, 1, 0, 0, 1, 1, 0, 1, 1, 1, 1},
        {0, 1, 0, 0, 0, 0, 0, 0, 1, 0, 1, 1},
        {1, 1, 1, 1, 0, 1, 1, 0, 0, 1, 1, 0}
    };
    static final String[] DYES = {
        "white", "orange", "magenta", "light_blue", "yellow", "lime", "pink", "gray",
        "light_gray", "cyan", "purple", "blue", "brown", "green", "red", "black"
    };
    static final int[] DYE_RGB = {
        0xF9FFFE, 0xF9801D, 0xC74EBD, 0x3AB3DA, 0xFED83D, 0x80C71F, 0xF38BAA, 0x474F52,
        0x9D9D97, 0x169C9C, 0x8932B8, 0x3C44AA, 0x835432, 0x5E7C16, 0xB02E26, 0x1D1D21
    };

    private IconModels() {
    }

    static double[] defaultUv(int d, double[] f, double[] t) {
        switch (d) {
            case 0: return new double[]{f[0], 16 - t[2], t[0], 16 - f[2]};
            case 1: return new double[]{f[0], f[2], t[0], t[2]};
            case 2: return new double[]{16 - t[0], 16 - t[1], 16 - f[0], 16 - f[1]};
            case 3: return new double[]{f[0], 16 - t[1], t[0], 16 - f[1]};
            case 4: return new double[]{f[2], 16 - t[1], t[2], 16 - f[1]};
            default: return new double[]{16 - t[2], 16 - t[1], 16 - f[2], 16 - f[1]};
        }
    }

    static double[] elementRotation(Map<String, Object> r) {
        if (r == null) return null;
        double[] o = vec(r.get("origin"), 3, new double[]{8, 8, 8});
        double ox = o[0] / 16, oy = o[1] / 16, oz = o[2] / 16;
        double[] rm;
        double sx = 1, sy = 1, sz = 1;
        String axis = str(r.get("axis"));
        if (axis != null) {
            double rad = Math.toRadians(num(r.get("angle"), 0));
            if (rad == 0) return null;
            double f = 1;
            if (Boolean.TRUE.equals(r.get("rescale"))) {
                double c = Math.cos(Math.abs(rad));
                if (c > 0.05) f = 1 / c;
            }
            if (axis.equals("x")) {
                rm = rotX(rad);
                sy = f;
                sz = f;
            } else if (axis.equals("y")) {
                rm = rotY(rad);
                sx = f;
                sz = f;
            } else if (axis.equals("z")) {
                rm = rotZ(rad);
                sx = f;
                sy = f;
            } else {
                return null;
            }
        } else {
            double ax = Math.toRadians(num(r.get("x"), 0));
            double ay = Math.toRadians(num(r.get("y"), 0));
            double az = Math.toRadians(num(r.get("z"), 0));
            if (ax == 0 && ay == 0 && az == 0) return null;
            rm = mul(mul(rotX(ax), rotY(ay)), rotZ(az));
        }
        double[] m = mul(mul(trans(ox, oy, oz), scale(sx, sy, sz)), mul(rm, trans(-ox, -oy, -oz)));
        return m;
    }

    static float lightOf(double[] nm, double nx, double ny, double nz, double[] l) {
        double x = nm[0] * nx + nm[1] * ny + nm[2] * nz;
        double y = nm[3] * nx + nm[4] * ny + nm[5] * nz;
        double z = nm[6] * nx + nm[7] * ny + nm[8] * nz;
        double len = Math.sqrt(x * x + y * y + z * z);
        if (len < 1e-12) return 1f;
        x /= len;
        y /= len;
        z /= len;
        double a = Math.max(0, x * l[0] + y * l[1] + z * l[2]);
        double b = Math.max(0, x * l[3] + y * l[4] + z * l[5]);
        return (float) Math.min(1, (a + b) * 0.6 + 0.4);
    }

    static double[] lights(boolean side) {
        double[] d0 = unit(0.2, 1.0, -0.7);
        double[] d1 = unit(-0.2, 1.0, 0.7);
        double[] base = mul(rotY(-Math.PI / 8), rotX(Math.PI * 3 / 4));
        double[] out = new double[6];
        if (side) {
            double[] m = mul(mul(rotY(1.0821041), rotX(3.2375858)), base);
            double[] a = apply(m, d0), b = apply(m, d1);
            System.arraycopy(a, 0, out, 0, 3);
            System.arraycopy(b, 0, out, 3, 3);
        } else {
            double[] a = apply(base, d0), b = apply(base, d1);
            out[0] = a[0];
            out[1] = -a[1];
            out[2] = a[2];
            out[3] = b[0];
            out[4] = -b[1];
            out[5] = b[2];
        }
        return out;
    }

    static double[] unit(double x, double y, double z) {
        double l = Math.sqrt(x * x + y * y + z * z);
        return new double[]{x / l, y / l, z / l};
    }

    static int dyeColor(String name) {
        String n = bare(name);
        for (int i = 0; i < DYES.length; i++) if (DYES[i].equals(n)) return DYE_RGB[i];
        return DYE_RGB[0];
    }

    static int clamp255(int v) {
        return v < 0 ? 0 : Math.min(255, v);
    }

    static String norm(String id) {
        int c = id.indexOf(':');
        if (c < 0) return "minecraft:" + id;
        if (c == 0) return "minecraft" + id;
        return id;
    }

    static String ns(String key) {
        return key.substring(0, key.indexOf(':'));
    }

    static String path(String key) {
        return key.substring(key.indexOf(':') + 1);
    }

    static String bare(String s) {
        if (s == null) return null;
        int c = s.indexOf(':');
        return c >= 0 ? s.substring(c + 1) : s;
    }

    @SuppressWarnings("unchecked")
    static Map<String, Object> obj(Object o) {
        return o instanceof Map ? (Map<String, Object>) o : null;
    }

    @SuppressWarnings("unchecked")
    static List<Object> list(Object o) {
        return o instanceof List ? (List<Object>) o : null;
    }

    static String str(Object o) {
        return o instanceof String ? (String) o : null;
    }

    static double num(Object o, double def) {
        if (!(o instanceof Number)) return def;
        double d = ((Number) o).doubleValue();
        return Double.isFinite(d) ? d : def;
    }

    static double[] vec(Object o, int n, double[] def) {
        List<Object> l = list(o);
        if (l == null || l.size() != n) return def;
        double[] out = new double[n];
        for (int i = 0; i < n; i++) {
            if (!(l.get(i) instanceof Number)) return def;
            out[i] = num(l.get(i), 0);
        }
        return out;
    }

    static double[] transformation(Object o) {
        if (o == null) return null;
        List<Object> l = list(o);
        if (l != null) {
            double[] m = vec(l, 16, null);
            return m;
        }
        Map<String, Object> t = obj(o);
        if (t == null) return null;
        double[] tr = vec(t.get("translation"), 3, new double[3]);
        double[] sc = vec(t.get("scale"), 3, new double[]{1, 1, 1});
        return mul(mul(mul(trans(tr[0], tr[1], tr[2]), quatOf(t.get("left_rotation"))), scale(sc[0], sc[1], sc[2])),
            quatOf(t.get("right_rotation")));
    }

    static double[] quatOf(Object o) {
        double[] q = vec(o, 4, null);
        if (q != null) {
            double l = Math.sqrt(q[0] * q[0] + q[1] * q[1] + q[2] * q[2] + q[3] * q[3]);
            if (l < 1e-9) return IDENT;
            return quat(q[0] / l, q[1] / l, q[2] / l, q[3] / l);
        }
        Map<String, Object> aa = obj(o);
        if (aa == null) return IDENT;
        double[] axis = vec(aa.get("axis"), 3, null);
        double angle = num(aa.get("angle"), 0);
        if (axis == null) return IDENT;
        double l = Math.sqrt(axis[0] * axis[0] + axis[1] * axis[1] + axis[2] * axis[2]);
        if (l < 1e-9) return IDENT;
        double s = Math.sin(angle / 2) / l;
        return quat(axis[0] * s, axis[1] * s, axis[2] * s, Math.cos(angle / 2));
    }

    static double[] quat(double x, double y, double z, double w) {
        return new double[]{
            1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w), 0,
            2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w), 0,
            2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y), 0,
            0, 0, 0, 1
        };
    }

    static double[] mul(double[] a, double[] b) {
        double[] r = new double[16];
        for (int i = 0; i < 4; i++) {
            for (int j = 0; j < 4; j++) {
                r[i * 4 + j] = a[i * 4] * b[j] + a[i * 4 + 1] * b[4 + j] + a[i * 4 + 2] * b[8 + j] + a[i * 4 + 3] * b[12 + j];
            }
        }
        return r;
    }

    static double[] apply(double[] m, double[] p) {
        return new double[]{
            m[0] * p[0] + m[1] * p[1] + m[2] * p[2] + m[3],
            m[4] * p[0] + m[5] * p[1] + m[6] * p[2] + m[7],
            m[8] * p[0] + m[9] * p[1] + m[10] * p[2] + m[11]
        };
    }

    static double[] trans(double x, double y, double z) {
        return new double[]{1, 0, 0, x, 0, 1, 0, y, 0, 0, 1, z, 0, 0, 0, 1};
    }

    static double[] scale(double x, double y, double z) {
        return new double[]{x, 0, 0, 0, 0, y, 0, 0, 0, 0, z, 0, 0, 0, 0, 1};
    }

    static double[] rotX(double r) {
        double c = Math.cos(r), s = Math.sin(r);
        return new double[]{1, 0, 0, 0, 0, c, -s, 0, 0, s, c, 0, 0, 0, 0, 1};
    }

    static double[] rotY(double r) {
        double c = Math.cos(r), s = Math.sin(r);
        return new double[]{c, 0, s, 0, 0, 1, 0, 0, -s, 0, c, 0, 0, 0, 0, 1};
    }

    static double[] rotZ(double r) {
        double c = Math.cos(r), s = Math.sin(r);
        return new double[]{c, -s, 0, 0, s, c, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
    }

    static double[] normalMatrix(double[] m) {
        double a = m[0], b = m[1], c = m[2], d = m[4], e = m[5], f = m[6], g = m[8], h = m[9], i = m[10];
        double c00 = e * i - f * h, c01 = -(d * i - f * g), c02 = d * h - e * g;
        double c10 = -(b * i - c * h), c11 = a * i - c * g, c12 = -(a * h - b * g);
        double c20 = b * f - c * e, c21 = -(a * f - c * d), c22 = a * e - b * d;
        double det = a * c00 + b * c01 + c * c02;
        if (Math.abs(det) < 1e-15) return new double[]{a, b, c, d, e, f, g, h, i};
        return new double[]{c00 / det, c01 / det, c02 / det, c10 / det, c11 / det, c12 / det, c20 / det, c21 / det, c22 / det};
    }

    static boolean open(short[] cells, int[] alpha, int c, int n) {
        if (n < 0) return true;
        int nc = cells[n] & 0xFFFF;
        if (nc >= alpha.length || alpha[nc] == 0) return true;
        return alpha[nc] < 255 && nc != c;
    }

    static int[] voxelPicture(int w, int h, int d, short[] cells, int[] colors, int size) {
        if (w <= 0 || h <= 0 || d <= 0 || cells == null || colors == null || size <= 0 || size > 4096) return null;
        if ((long) w * h * d > cells.length) return null;
        int pc = colors.length;
        int[] alpha = new int[pc];
        int[][] shade = new int[3][pc];
        double[] f = {1.0, 0.8, 0.6};
        for (int i = 0; i < pc; i++) {
            int c = colors[i], a = c >>> 24;
            alpha[i] = a;
            for (int k = 0; k < 3; k++) {
                int r = (int) Math.round(((c >> 16) & 255) * f[k] * a / 255.0);
                int g = (int) Math.round(((c >> 8) & 255) * f[k] * a / 255.0);
                int b = (int) Math.round((c & 255) * f[k] * a / 255.0);
                shade[k][i] = a << 24 | r << 16 | g << 8 | b;
            }
        }
        int minX = w, minY = h, minZ = d, maxX = -1, maxY = -1, maxZ = -1;
        int idx = 0;
        for (int y = 0; y < h; y++) {
            for (int z = 0; z < d; z++) {
                for (int x = 0; x < w; x++, idx++) {
                    int c = cells[idx] & 0xFFFF;
                    if (c >= pc || alpha[c] == 0) continue;
                    if (x < minX) minX = x;
                    if (x > maxX) maxX = x;
                    if (y < minY) minY = y;
                    if (y > maxY) maxY = y;
                    if (z < minZ) minZ = z;
                    if (z > maxZ) maxZ = z;
                }
            }
        }
        int[] out = new int[size * size];
        if (maxX < 0) return out;
        int ss = size <= 1024 ? 2 : 1;
        int res = size * ss;
        double c30 = Math.cos(Math.PI / 6);
        double sxMin = (minX - (maxZ + 1)) * c30, sxMax = ((maxX + 1) - minZ) * c30;
        double syMin = (minX + minZ) * 0.5 - (maxY + 1), syMax = ((maxX + 1) + (maxZ + 1)) * 0.5 - minY;
        double avail = Math.max(1, res - 2.0 * ss);
        double s = Math.min(avail / (sxMax - sxMin), avail / (syMax - syMin));
        double ox = res / 2.0 - s * (sxMin + sxMax) / 2, oy = res / 2.0 - s * (syMin + syMax) / 2;
        double ex = s * c30, ey = s * 0.5;
        Face top = new Face(ex, ey, -ex, ey);
        Face south = new Face(ex, ey, 0, -s);
        Face east = new Face(-ex, ey, 0, -s);
        int[] buf = new int[res * res];
        int layer = w * d;
        for (int y = minY; y <= maxY; y++) {
            for (int z = minZ; z <= maxZ; z++) {
                int row = (y * d + z) * w;
                for (int x = minX; x <= maxX; x++) {
                    int i = row + x;
                    int c = cells[i] & 0xFFFF;
                    if (c >= pc || alpha[c] == 0) continue;
                    double px = ox + (x - z) * ex, py = oy + ((x + z) * 0.5 - y) * s;
                    int a = alpha[c];
                    if (open(cells, alpha, c, y + 1 < h ? i + layer : -1)) top.draw(buf, res, px, py - s, shade[0][c], a);
                    if (open(cells, alpha, c, z + 1 < d ? i + w : -1)) south.draw(buf, res, px - ex, py + ey, shade[1][c], a);
                    if (open(cells, alpha, c, x + 1 < w ? i + 1 : -1)) east.draw(buf, res, px + ex, py + ey, shade[2][c], a);
                }
            }
        }
        int n = ss * ss;
        for (int y = 0; y < size; y++) {
            for (int x = 0; x < size; x++) {
                int sa = 0, sr = 0, sg = 0, sb = 0;
                for (int j = 0; j < ss; j++) {
                    for (int k = 0; k < ss; k++) {
                        int c = buf[(y * ss + j) * res + x * ss + k];
                        sa += c >>> 24;
                        sr += (c >> 16) & 255;
                        sg += (c >> 8) & 255;
                        sb += c & 255;
                    }
                }
                if (sa == 0) continue;
                int a = (sa + n / 2) / n;
                if (a == 0) continue;
                out[y * size + x] = a << 24 | clamp255(sr * 255 / sa) << 16 | clamp255(sg * 255 / sa) << 8 | clamp255(sb * 255 / sa);
            }
        }
        return out;
    }

    static String modelOf(Object v) {
        Map<String, Object> m = obj(v);
        if (m != null) return str(m.get("model"));
        List<Object> l = list(v);
        if (l != null) {
            for (Object o : l) {
                Map<String, Object> e = obj(o);
                if (e != null && str(e.get("model")) != null) return str(e.get("model"));
            }
        }
        return null;
    }

    static boolean whenHas(Object when, String value) {
        if (when instanceof String) return value.equals(bare((String) when));
        List<Object> l = list(when);
        if (l == null) return false;
        for (Object o : l) if (o instanceof String && value.equals(bare((String) o))) return true;
        return false;
    }

    static Map<String, Object> pickSelect(Map<String, Object> node) {
        List<Object> cases = list(node.get("cases"));
        if (cases != null && "display_context".equals(bare(str(node.get("property"))))) {
            for (Object o : cases) {
                Map<String, Object> c = obj(o);
                if (c != null && whenHas(c.get("when"), "gui")) return obj(c.get("model"));
            }
        }
        Map<String, Object> fallback = obj(node.get("fallback"));
        if (fallback != null) return fallback;
        if (cases != null) {
            for (Object o : cases) {
                Map<String, Object> c = obj(o);
                if (c != null && obj(c.get("model")) != null) return obj(c.get("model"));
            }
        }
        return null;
    }

    private static final class Face {
        static final double TIE = 1e-9;
        final double e1x, e1y, e2x, e2y, i00, i01, i10, i11;
        final boolean aLow, aHigh, bLow, bHigh;

        Face(double e1x, double e1y, double e2x, double e2y) {
            this.e1x = e1x;
            this.e1y = e1y;
            this.e2x = e2x;
            this.e2y = e2y;
            double det = e1x * e2y - e1y * e2x;
            i00 = e2y / det;
            i01 = -e2x / det;
            i10 = -e1y / det;
            i11 = e1x / det;
            aLow = topLeft(i00, i01);
            aHigh = topLeft(-i00, -i01);
            bLow = topLeft(i10, i11);
            bHigh = topLeft(-i10, -i11);
        }

        private static boolean topLeft(double gx, double gy) {
            double g = Math.abs(gx) + Math.abs(gy);
            return gx > g * 1e-9 || (Math.abs(gx) <= g * 1e-9 && gy > 0);
        }

        private static boolean in(double p, boolean low, boolean high) {
            if (p < -TIE || p > 1 + TIE) return false;
            if (p <= TIE) return low;
            if (p >= 1 - TIE) return high;
            return true;
        }

        void draw(int[] buf, int res, double ox, double oy, int color, int alpha) {
            double minX = ox + Math.min(0, e1x) + Math.min(0, e2x), maxX = ox + Math.max(0, e1x) + Math.max(0, e2x);
            double minY = oy + Math.min(0, e1y) + Math.min(0, e2y), maxY = oy + Math.max(0, e1y) + Math.max(0, e2y);
            int xs = Math.max(0, (int) Math.floor(minX - 0.5)), xe = Math.min(res - 1, (int) Math.ceil(maxX));
            int ys = Math.max(0, (int) Math.floor(minY - 0.5)), ye = Math.min(res - 1, (int) Math.ceil(maxY));
            for (int y = ys; y <= ye; y++) {
                double dy = y + 0.5 - oy;
                for (int x = xs; x <= xe; x++) {
                    double dx = x + 0.5 - ox;
                    if (!in(dx * i00 + dy * i01, aLow, aHigh)) continue;
                    if (!in(dx * i10 + dy * i11, bLow, bHigh)) continue;
                    int i = y * res + x;
                    if (alpha >= 255) {
                        buf[i] = color;
                    } else {
                        int dst = buf[i], keep = 255 - alpha;
                        int da = ((dst >>> 24) * keep + 127) / 255 + (color >>> 24);
                        int dr = (((dst >> 16) & 255) * keep + 127) / 255 + ((color >> 16) & 255);
                        int dg = (((dst >> 8) & 255) * keep + 127) / 255 + ((color >> 8) & 255);
                        int db = ((dst & 255) * keep + 127) / 255 + (color & 255);
                        buf[i] = Math.min(255, da) << 24 | Math.min(255, dr) << 16 | Math.min(255, dg) << 8 | Math.min(255, db);
                    }
                }
            }
        }
    }
}
