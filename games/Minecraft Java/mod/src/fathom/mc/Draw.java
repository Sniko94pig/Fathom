package fathom.mc;

import java.lang.reflect.Field;
import java.lang.reflect.Method;
import java.util.ArrayList;
import java.util.List;

final class Draw {
    static final int FACES = 1, EDGES = 2, THROUGH = 4;
    static final int BOX = 0, LINE = 1, LABEL = 2, DOT = 3;
    private static final int MAX = 20000;
    static volatile boolean rainbow;
    private int tint = -1;

    float pt;
    double cx, cy, cz;
    double fx, fy, fz;
    float yaw;
    float[] geo = new float[6 * 256];
    int[] meta = new int[3 * 256];
    int n;
    final List<String> labels = new ArrayList<>();

    private static Field xo, yo, zo;
    private static Method getX, getY, getZ, getBox;

    void reset(float partial, double x, double y, double z, double lx, double ly, double lz, float camYaw) {
        pt = partial;
        cx = x;
        cy = y;
        cz = z;
        fx = lx;
        fy = ly;
        fz = lz;
        yaw = camYaw;
        tint = rainbow ? (int) ((System.nanoTime() / 15_000_000L) % 360L) : -1;
        n = 0;
        labels.clear();
    }

    boolean empty() {
        return n == 0;
    }

    private int slot() {
        if (n >= MAX) return -1;
        if ((n + 1) * 6 > geo.length) {
            float[] g = new float[geo.length * 2];
            System.arraycopy(geo, 0, g, 0, geo.length);
            geo = g;
            int[] m = new int[meta.length * 2];
            System.arraycopy(meta, 0, m, 0, meta.length);
            meta = m;
        }
        return n++;
    }

    private void put(int type, double a, double b, double c, double d, double e, double f, int rgba, int flags) {
        int i = slot();
        if (i < 0) return;
        geo[i * 6] = (float) a;
        geo[i * 6 + 1] = (float) b;
        geo[i * 6 + 2] = (float) c;
        geo[i * 6 + 3] = (float) d;
        geo[i * 6 + 4] = (float) e;
        geo[i * 6 + 5] = (float) f;
        meta[i * 3] = type;
        meta[i * 3 + 1] = tint < 0 || type == LABEL ? rgba : hue((tint + i * 11) % 360) | (rgba & 0xFF);
        meta[i * 3 + 2] = flags;
    }

    void box(double x0, double y0, double z0, double x1, double y1, double z1, int rgba, int flags) {
        put(BOX, x0 - cx, y0 - cy, z0 - cz, x1 - cx, y1 - cy, z1 - cz, rgba, flags);
    }

    void line(double x0, double y0, double z0, double x1, double y1, double z1, int rgba, int flags) {
        put(LINE, x0 - cx, y0 - cy, z0 - cz, x1 - cx, y1 - cy, z1 - cz, rgba, flags);
    }

    void tracer(double x, double y, double z, int rgba) {
        put(LINE, fx * 0.5, fy * 0.5, fz * 0.5, x - cx, y - cy, z - cz, rgba, THROUGH);
    }

    void label(double x, double y, double z, String text, int rgba, float scale) {
        if (text == null || text.isEmpty()) return;
        int i = n;
        put(LABEL, x - cx, y - cy, z - cz, scale, 0, 0, rgba, labels.size());
        if (n > i) labels.add(text);
    }

    void dot(double dx, double dz, double range, int rgba, int kind) {
        double r = Math.toRadians(yaw);
        double s = Math.sin(r), c = Math.cos(r);
        double sx = -(dx * c + dz * s) / range;
        double sy = (dx * -s + dz * c) / range;
        put(DOT, sx, sy, 0, 0, 0, 0, rgba, kind);
    }

    static double x(Object e, float pt) throws ReflectiveOperationException {
        prep(e);
        double o = xo.getDouble(e);
        return o + (R.d(R.unwrap(() -> getX.invoke(e))) - o) * pt;
    }

    static double y(Object e, float pt) throws ReflectiveOperationException {
        prep(e);
        double o = yo.getDouble(e);
        return o + (R.d(R.unwrap(() -> getY.invoke(e))) - o) * pt;
    }

    static double z(Object e, float pt) throws ReflectiveOperationException {
        prep(e);
        double o = zo.getDouble(e);
        return o + (R.d(R.unwrap(() -> getZ.invoke(e))) - o) * pt;
    }

    void entityBox(Object e, int rgba, int flags, double grow) throws ReflectiveOperationException {
        prep(e);
        Object bb = R.unwrap(() -> getBox.invoke(e));
        double ex = R.d(R.unwrap(() -> getX.invoke(e))), ey = R.d(R.unwrap(() -> getY.invoke(e))), ez = R.d(R.unwrap(() -> getZ.invoke(e)));
        double dx = x(e, pt) - ex, dy = y(e, pt) - ey, dz = z(e, pt) - ez;
        double x0 = R.d(R.get(bb, "minX")), y0 = R.d(R.get(bb, "minY")), z0 = R.d(R.get(bb, "minZ"));
        double x1 = R.d(R.get(bb, "maxX")), y1 = R.d(R.get(bb, "maxY")), z1 = R.d(R.get(bb, "maxZ"));
        box(x0 + dx - grow, y0 + dy - grow, z0 + dz - grow, x1 + dx + grow, y1 + dy + grow, z1 + dz + grow, rgba, flags);
    }

    private static void prep(Object e) throws ReflectiveOperationException {
        if (getBox != null) return;
        Class<?> c = R.need("net.minecraft.world.entity.Entity");
        xo = R.field(c, "xo");
        yo = R.field(c, "yo");
        zo = R.field(c, "zo");
        getX = R.method(c, "getX");
        getY = R.method(c, "getY");
        getZ = R.method(c, "getZ");
        getBox = R.method(c, "getBoundingBox");
    }

    float[] geo() {
        return geo;
    }

    int[] meta() {
        return meta;
    }

    String[] labelArray() {
        return labels.toArray(new String[0]);
    }

    static int hue(int deg) {
        float h = deg / 60f;
        int k = (int) h;
        float f = h - k;
        int q = (int) (255 * (1 - f)), t = (int) (255 * f);
        int r, g, b;
        switch (k % 6) {
            case 0: r = 255; g = t; b = 0; break;
            case 1: r = q; g = 255; b = 0; break;
            case 2: r = 0; g = 255; b = t; break;
            case 3: r = 0; g = q; b = 255; break;
            case 4: r = t; g = 0; b = 255; break;
            default: r = 255; g = 0; b = q; break;
        }
        return r << 24 | g << 16 | b << 8;
    }

    static int rgba(int r, int g, int b, int a) {
        return (r & 255) << 24 | (g & 255) << 16 | (b & 255) << 8 | (a & 255);
    }
}
