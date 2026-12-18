package fathom.mc;

import java.nio.charset.StandardCharsets;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.HashMap;
import java.util.HashSet;
import java.util.List;
import java.util.Map;
import java.util.Set;

import static fathom.mc.IconModels.*;

final class Icons {
    interface Source {
        byte[] read(String namespace, String path);
    }

    private static final int OUT = 64;
    private static final int SS = 4;
    private static final int RES = OUT * SS;
    private static final int MAX_DEPTH = 32;
    private static final double EPS = 1e-5;
    private static final double[] BLOCK_GUI = {30, 225, 0, 0, 0, 0, 0.625, 0.625, 0.625};
    private static final String[] BLOCK_TEX = {"top", "up", "end", "all", "texture", "cross", "particle", "side"};
    private static final Set<String> GRASS_TINT = new HashSet<>(Arrays.asList(
        "grass_block", "short_grass", "tall_grass", "fern", "large_fern", "sugar_cane", "potted_fern", "bush"));
    private static final Set<String> FOLIAGE_TINT = new HashSet<>(Arrays.asList(
        "oak_leaves", "jungle_leaves", "acacia_leaves", "dark_oak_leaves", "mangrove_leaves", "vine"));
    private static final Set<String> NO_COLOR = new HashSet<>(Arrays.asList(
        "air", "cave_air", "void_air", "structure_void", "barrier", "light"));

    private static final class Tex {
        final int w;
        final int h;
        final int[] px;

        Tex(int w, int h, int[] px) {
            this.w = w;
            this.h = h;
            this.px = px;
        }
    }

    private static final class Model {
        final Map<String, String> tex = new HashMap<>();
        List<Object> elements;
        double[] gui;
        boolean generated;
        boolean front;
        boolean block;
    }

    private static final class Quad {
        final double[] x = new double[4];
        final double[] y = new double[4];
        final double[] z = new double[4];
        final double[] u = new double[4];
        final double[] v = new double[4];
        Tex tex;
        int tint;
        float light;
        boolean solid;
        int order;
        double mid;
    }

    private final Source src;
    private final Map<String, Object> jsonCache = new HashMap<>();
    private final Map<String, Tex> texCache = new HashMap<>();
    private final Map<String, Model> modelCache = new HashMap<>();
    private final Map<String, Integer> colorCache = new HashMap<>();
    private final List<Quad> quads = new ArrayList<>();
    private final float[] cr = new float[RES * RES];
    private final float[] cg = new float[RES * RES];
    private final float[] cb = new float[RES * RES];
    private final float[] ca = new float[RES * RES];
    private final float[] depth = new float[RES * RES];
    private final int[] owner = new int[RES * RES];

    Icons(Source src) {
        this.src = src;
    }

    synchronized int[] item(String itemId) {
        try {
            return renderItem(itemId);
        } catch (RuntimeException e) {
            quads.clear();
            return null;
        }
    }

    synchronized int blockColor(String blockId) {
        try {
            if (blockId == null || blockId.isEmpty()) return 0;
            String id = blockId;
            int cut = id.indexOf('[');
            if (cut >= 0) id = id.substring(0, cut);
            String key = norm(id.trim());
            Integer known = colorCache.get(key);
            if (known != null) return known;
            int c = NO_COLOR.contains(path(key)) ? 0 : computeBlockColor(ns(key), path(key));
            colorCache.put(key, c);
            return c;
        } catch (RuntimeException e) {
            return 0;
        }
    }

    private int[] renderItem(String itemId) {
        if (itemId == null || itemId.trim().isEmpty()) return null;
        String key = norm(itemId.trim());
        quads.clear();
        Object root = json(ns(key), "items/" + path(key) + ".json");
        Map<String, Object> def = obj(root);
        if (def != null) collect(obj(def.get("model")), IDENT, 0);
        else if (root == null) addModel(ns(key) + ":item/" + path(key), null, IDENT);
        if (quads.isEmpty()) return null;
        int[] img = rasterize();
        quads.clear();
        return img;
    }

    private void collect(Map<String, Object> node, double[] mt, int level) {
        if (node == null || level > MAX_DEPTH) return;
        double[] m = mt;
        double[] own = transformation(node.get("transformation"));
        if (own != null) m = mul(mt, own);
        String type = bare(str(node.get("type")));
        if (type == null) return;
        switch (type) {
            case "model":
                addModel(str(node.get("model")), list(node.get("tints")), m);
                break;
            case "composite": {
                List<Object> parts = list(node.get("models"));
                if (parts != null) for (Object o : parts) collect(obj(o), m, level + 1);
                break;
            }
            case "condition":
                collect(obj(node.get("on_false")), m, level + 1);
                break;
            case "select":
                collect(pickSelect(node), m, level + 1);
                break;
            case "range_dispatch": {
                Map<String, Object> pick = obj(node.get("fallback"));
                List<Object> entries = list(node.get("entries"));
                if (pick == null && entries != null) {
                    for (Object o : entries) {
                        Map<String, Object> e = obj(o);
                        if (e != null && obj(e.get("model")) != null) {
                            pick = obj(e.get("model"));
                            break;
                        }
                    }
                }
                collect(pick, m, level + 1);
                break;
            }
            case "special":
                special(node, m);
                break;
            default:
                break;
        }
    }

    private void addModel(String id, List<Object> tints, double[] mt) {
        Model m = model(id);
        if (m == null) return;
        double[] full = mul(mul(display(m), trans(-0.5, -0.5, -0.5)), mt);
        double[] nm = normalMatrix(full);
        double[] light = m.front ? FRONT_LIGHT : SIDE_LIGHT;
        if (m.elements != null) {
            for (Object o : m.elements) element(m, obj(o), tints, full, nm, light);
        } else if (m.generated) {
            for (int i = 0; i < 64; i++) {
                String ref = m.tex.get("layer" + i);
                if (ref == null) break;
                Tex t = tex(resolve(m, ref));
                if (t != null) flat(t, tint(tints, i), full, nm, light);
            }
        }
    }

    private void flat(Tex t, int tint, double[] full, double[] nm, double[] light) {
        double z = 8.5 / 16;
        double[][] pos = {{0, 1, z}, {0, 0, z}, {1, 0, z}, {1, 1, z}};
        addQuad(pos, new double[]{0, 0, 1, 1}, new double[]{0, 1, 1, 0}, t, tint, true, true, full, nm, light, false);
    }

    private void element(Model m, Map<String, Object> e, List<Object> tints, double[] full, double[] nm, double[] light) {
        if (e == null) return;
        double[] from = vec(e.get("from"), 3, null);
        double[] to = vec(e.get("to"), 3, null);
        Map<String, Object> faces = obj(e.get("faces"));
        if (from == null || to == null || faces == null) return;
        boolean shade = !Boolean.FALSE.equals(e.get("shade"));
        double[] rot = elementRotation(obj(e.get("rotation")));
        for (int d = 0; d < 6; d++) {
            Map<String, Object> f = obj(faces.get(DIRS[d]));
            if (f == null) continue;
            String ref = str(f.get("texture"));
            if (ref == null) continue;
            if (!ref.startsWith("#") && m.tex.containsKey(ref)) ref = "#" + ref;
            Tex t = tex(resolve(m, ref));
            if (t == null) continue;
            double[] uv = vec(f.get("uv"), 4, null);
            if (uv == null) uv = defaultUv(d, from, to);
            int turn = Math.floorMod((int) Math.round(num(f.get("rotation"), 0)) / 90, 4);
            int ti = f.get("tintindex") instanceof Number ? (int) num(f.get("tintindex"), -1) : -1;
            double[][] pos = new double[4][3];
            double[] us = new double[4];
            double[] vs = new double[4];
            int[] sel = FACE[d];
            for (int k = 0; k < 4; k++) {
                for (int a = 0; a < 3; a++) pos[k][a] = (sel[k * 3 + a] == 0 ? from[a] : to[a]) / 16;
                if (rot != null) pos[k] = apply(rot, pos[k]);
                int s = (k + turn) % 4;
                us[k] = (s == 0 || s == 1 ? uv[0] : uv[2]) / 16;
                vs[k] = (s == 0 || s == 3 ? uv[1] : uv[3]) / 16;
            }
            addQuad(pos, us, vs, t, tint(tints, ti), shade, true, full, nm, light, false);
        }
    }

    private void addQuad(double[][] pos, double[] us, double[] vs, Tex t, int tint, boolean shade, boolean snap,
                         double[] full, double[] nm, double[] light, boolean solid) {
        Quad q = new Quad();
        double mid = 0;
        for (int k = 0; k < 4; k++) {
            double[] p = apply(full, pos[k]);
            q.x[k] = (p[0] + 0.5) * RES;
            q.y[k] = (0.5 - p[1]) * RES;
            q.z[k] = p[2];
            q.u[k] = us[k];
            q.v[k] = vs[k];
            mid += p[2];
        }
        double area = (q.x[1] - q.x[0]) * (q.y[2] - q.y[0]) - (q.y[1] - q.y[0]) * (q.x[2] - q.x[0]);
        if (area >= -1e-9) return;
        double ax = pos[1][0] - pos[0][0], ay = pos[1][1] - pos[0][1], az = pos[1][2] - pos[0][2];
        double bx = pos[2][0] - pos[0][0], by = pos[2][1] - pos[0][1], bz = pos[2][2] - pos[0][2];
        double nx = ay * bz - az * by, ny = az * bx - ax * bz, nz = ax * by - ay * bx;
        if (snap) {
            double fx = Math.abs(nx), fy = Math.abs(ny), fz = Math.abs(nz);
            if (fx >= fy && fx >= fz) {
                nx = Math.signum(nx);
                ny = 0;
                nz = 0;
            } else if (fy >= fz) {
                ny = Math.signum(ny);
                nx = 0;
                nz = 0;
            } else {
                nz = Math.signum(nz);
                nx = 0;
                ny = 0;
            }
        }
        q.light = shade ? lightOf(nm, nx, ny, nz, light) : 1f;
        q.tex = t;
        q.tint = tint;
        q.solid = solid;
        q.mid = mid / 4;
        q.order = quads.size();
        quads.add(q);
    }

    private void special(Map<String, Object> node, double[] mt) {
        String base = str(node.get("base"));
        Model bm = model(base);
        if (bm != null && bm.elements != null) {
            addModel(base, null, mt);
            return;
        }
        Map<String, Object> sm = obj(node.get("model"));
        String kind = sm == null ? null : bare(str(sm.get("type")));
        double[] full = mul(mul(display(bm), trans(-0.5, -0.5, -0.5)), mt);
        double[] light = bm != null && bm.front ? FRONT_LIGHT : SIDE_LIGHT;
        int before = quads.size();
        boolean done = kind != null && entity(kind, sm, full, light);
        if (done && quads.size() > before) return;
        while (quads.size() > before) quads.remove(quads.size() - 1);
        if (bm == null) return;
        String p = bm.tex.get("particle");
        Tex t = p == null ? null : tex(resolve(bm, p));
        if (t == null) return;
        double[] f = trans(-0.5, -0.5, -0.5);
        flat(t, -1, f, normalMatrix(f), FRONT_LIGHT);
    }

    private boolean entity(String kind, Map<String, Object> sm, double[] full, double[] light) {
        switch (kind) {
            case "chest": {
                Tex t = texIn(str(sm.get("texture")), "entity/chest/");
                if (t == null) return false;
                box(t, 64, 64, full, 0, 19, 1, 0, 1, 14, 10, 14, 0, false, -1, true, light);
                double[] lid = mul(full, trans(0, 9 / 16.0, 1 / 16.0));
                box(t, 64, 64, lid, 0, 0, 1, 0, 0, 14, 5, 14, 0, false, -1, true, light);
                box(t, 64, 64, lid, 0, 0, 7, -2, 14, 2, 4, 1, 0, false, -1, true, light);
                return true;
            }
            case "shulker_box": {
                Tex t = texIn(str(sm.get("texture")), "entity/shulker/");
                if (t == null) return false;
                double[] p = mul(full, trans(0, 24 / 16.0, 0));
                box(t, 64, 64, p, 0, 0, -8, -16, -8, 16, 12, 16, 0, false, -1, false, light);
                box(t, 64, 64, p, 0, 28, -8, -8, -8, 16, 8, 16, 0, false, -1, false, light);
                return true;
            }
            case "player_head":
                return head("player", full, light);
            case "head":
                return head(str(sm.get("kind")), full, light);
            case "banner": {
                Tex t = tex("minecraft:entity/banner/banner_base");
                if (t == null) return false;
                int dye = 0xFF000000 | dyeColor(str(sm.get("color")));
                box(t, 64, 64, full, 44, 0, -1, -42, -1, 2, 42, 2, 0, false, -1, true, light);
                box(t, 64, 64, full, 0, 42, -10, -44, -1, 20, 2, 2, 0, false, -1, true, light);
                double[] flag = mul(full, trans(0, -44 / 16.0, 0));
                box(t, 64, 64, flag, 0, 0, -10, 0, -2, 20, 40, 1, 0, false, -1, true, light);
                Tex pattern = tex("minecraft:entity/banner/base");
                if (pattern != null) box(pattern, 64, 64, flag, 0, 0, -10, 0, -2, 20, 40, 1, 0, false, dye, false, light);
                return true;
            }
            case "shield": {
                Tex t = tex("minecraft:entity/shield/shield_base_nopattern");
                if (t == null) return false;
                box(t, 64, 64, full, 0, 0, -6, -11, -2, 12, 22, 1, 0, false, -1, true, light);
                box(t, 64, 64, full, 26, 0, -1, -3, -1, 2, 6, 6, 0, false, -1, true, light);
                return true;
            }
            case "conduit": {
                Tex t = tex("minecraft:entity/conduit/base");
                if (t == null) return false;
                box(t, 32, 16, full, 0, 0, -3, -3, -3, 6, 6, 6, 0, false, -1, true, light);
                return true;
            }
            case "decorated_pot": {
                Tex b = tex("minecraft:entity/decorated_pot/decorated_pot_base");
                Tex s = tex("minecraft:entity/decorated_pot/decorated_pot_side");
                if (b == null || s == null) return false;
                double[] neck = mul(mul(full, trans(0, 37 / 16.0, 1)), rotX(Math.PI));
                box(b, 32, 32, neck, 0, 0, 4, 17, 4, 8, 3, 8, -0.1, false, -1, false, light);
                box(b, 32, 32, neck, 0, 5, 5, 20, 5, 6, 1, 6, 0.2, false, -1, false, light);
                box(b, 32, 32, mul(full, trans(1 / 16.0, 1, 1 / 16.0)), -14, 13, 0, 0, 0, 14, 0, 14, 0, false, -1, false, light);
                box(b, 32, 32, mul(full, trans(1 / 16.0, 0, 1 / 16.0)), -14, 13, 0, 0, 0, 14, 0, 14, 0, false, -1, false, light);
                side(s, mul(mul(full, trans(15 / 16.0, 1, 1 / 16.0)), rotZ(Math.PI)), light);
                side(s, mul(mul(full, trans(1 / 16.0, 1, 1 / 16.0)), mul(rotZ(Math.PI), rotY(-Math.PI / 2))), light);
                side(s, mul(mul(full, trans(15 / 16.0, 1, 15 / 16.0)), mul(rotZ(Math.PI), rotY(Math.PI / 2))), light);
                side(s, mul(mul(full, trans(1 / 16.0, 1, 15 / 16.0)), rotX(Math.PI)), light);
                return true;
            }
            default:
                return false;
        }
    }

    private boolean head(String kind, double[] full, double[] light) {
        if (kind == null) return false;
        String path;
        int th = 32;
        boolean hat = false;
        switch (bare(kind)) {
            case "skeleton": path = "entity/skeleton/skeleton"; break;
            case "wither_skeleton": path = "entity/skeleton/wither_skeleton"; break;
            case "creeper": path = "entity/creeper/creeper"; break;
            case "zombie": path = "entity/zombie/zombie"; th = 64; hat = true; break;
            case "player": path = "entity/player/wide/steve"; th = 64; hat = true; break;
            case "piglin": path = "entity/piglin/piglin"; th = 64; break;
            case "dragon": return dragon(full, light);
            default: return false;
        }
        Tex t = tex("minecraft:" + path);
        if (t == null) return false;
        if (bare(kind).equals("piglin")) {
            box(t, 64, 64, full, 0, 0, -5, -8, -4, 10, 8, 8, 0, false, -1, false, light);
            box(t, 64, 64, full, 31, 1, -2, -4, -5, 4, 4, 1, 0, false, -1, false, light);
            box(t, 64, 64, full, 2, 4, 2, -2, -5, 1, 2, 1, 0, false, -1, false, light);
            box(t, 64, 64, full, 2, 0, -3, -2, -5, 1, 2, 1, 0, false, -1, false, light);
            double[] left = mul(mul(full, trans(4.5 / 16, -6 / 16.0, 0)), rotZ(-Math.PI / 6));
            box(t, 64, 64, left, 51, 6, 0, 0, -2, 1, 5, 4, 0, false, -1, false, light);
            double[] right = mul(mul(full, trans(-4.5 / 16, -6 / 16.0, 0)), rotZ(Math.PI / 6));
            box(t, 64, 64, right, 39, 6, -1, 0, -2, 1, 5, 4, 0, false, -1, false, light);
            return true;
        }
        box(t, 64, th, full, 0, 0, -4, -8, -4, 8, 8, 8, 0, false, -1, false, light);
        if (hat) box(t, 64, th, full, 32, 0, -4, -8, -4, 8, 8, 8, 0.25, false, -1, false, light);
        return true;
    }

    private void side(Tex s, double[] part, double[] light) {
        double[] m = mul(part, scale(1 / 16.0, 1 / 16.0, 1 / 16.0));
        double[][] pos = {{14, 0, 0}, {0, 0, 0}, {0, 16, 0}, {14, 16, 0}};
        polygon(pos, 1, 0, 15, 16, 16, 16, false, s, -1, false, m, normalMatrix(m), light);
    }

    private boolean dragon(double[] full, double[] light) {
        Tex t = tex("minecraft:entity/enderdragon/dragon");
        if (t == null) return false;
        double[] head = mul(mul(full, trans(0, -7.986666 * 0.75 / 16, 0)), scale(0.75, 0.75, 0.75));
        box(t, 256, 256, head, 176, 44, -6, -1, -24, 12, 5, 16, 0, false, -1, false, light);
        box(t, 256, 256, head, 112, 30, -8, -8, -10, 16, 16, 16, 0, false, -1, false, light);
        box(t, 256, 256, head, 0, 0, -5, -12, -4, 2, 4, 6, 0, true, -1, false, light);
        box(t, 256, 256, head, 112, 0, -5, -3, -22, 2, 2, 4, 0, true, -1, false, light);
        box(t, 256, 256, head, 0, 0, 3, -12, -4, 2, 4, 6, 0, false, -1, false, light);
        box(t, 256, 256, head, 112, 0, 3, -3, -22, 2, 2, 4, 0, false, -1, false, light);
        double[] jaw = mul(mul(head, trans(0, 4 / 16.0, -8 / 16.0)), rotX(0.2));
        box(t, 256, 256, jaw, 176, 65, -6, 0, -16, 12, 4, 16, 0, false, -1, false, light);
        return true;
    }

    private Tex texIn(String name, String folder) {
        if (name == null) return null;
        String key = norm(name);
        return tex(ns(key) + ":" + folder + path(key));
    }

    private void box(Tex t, double tw, double th, double[] part, double u, double v, double x, double y, double z,
                     double dx, double dy, double dz, double grow, boolean mirror, int tint, boolean solid, double[] light) {
        double[] m = mul(part, scale(1 / 16.0, 1 / 16.0, 1 / 16.0));
        double[] nm = normalMatrix(m);
        double x0 = x - grow, y0 = y - grow, z0 = z - grow;
        double x1 = x + dx + grow, y1 = y + dy + grow, z1 = z + dz + grow;
        if (mirror) {
            double s = x0;
            x0 = x1;
            x1 = s;
        }
        double[] t0 = {x0, y0, z0}, t1 = {x1, y0, z0}, t2 = {x1, y1, z0}, t3 = {x0, y1, z0};
        double[] l0 = {x0, y0, z1}, l1 = {x1, y0, z1}, l2 = {x1, y1, z1}, l3 = {x0, y1, z1};
        double u0 = u, u1 = u + dz, u2 = u + dz + dx, u22 = u + dz + dx + dx, u3 = u + dz + dx + dz, u4 = u + dz + dx + dz + dx;
        double v0 = v, v1 = v + dz, v2 = v + dz + dy;
        polygon(new double[][]{l1, l0, t0, t1}, u1, v0, u2, v1, tw, th, mirror, t, tint, solid, m, nm, light);
        polygon(new double[][]{t2, t3, l3, l2}, u2, v1, u22, v0, tw, th, mirror, t, tint, solid, m, nm, light);
        polygon(new double[][]{t0, l0, l3, t3}, u0, v1, u1, v2, tw, th, mirror, t, tint, solid, m, nm, light);
        polygon(new double[][]{t1, t0, t3, t2}, u1, v1, u2, v2, tw, th, mirror, t, tint, solid, m, nm, light);
        polygon(new double[][]{l1, t1, t2, l2}, u2, v1, u3, v2, tw, th, mirror, t, tint, solid, m, nm, light);
        polygon(new double[][]{l0, l1, l2, l3}, u3, v1, u4, v2, tw, th, mirror, t, tint, solid, m, nm, light);
    }

    private void polygon(double[][] vs, double ua, double va, double ub, double vb, double tw, double th, boolean mirror,
                         Tex t, int tint, boolean solid, double[] m, double[] nm, double[] light) {
        double[] us = {ub / tw, ua / tw, ua / tw, ub / tw};
        double[] vv = {va / th, va / th, vb / th, vb / th};
        double[][] pos = vs;
        if (mirror) {
            pos = new double[][]{vs[3], vs[2], vs[1], vs[0]};
            us = new double[]{us[3], us[2], us[1], us[0]};
            vv = new double[]{vv[3], vv[2], vv[1], vv[0]};
        }
        addQuad(pos, us, vv, t, tint, true, false, m, nm, light, solid);
    }

    private int[] rasterize() {
        Arrays.fill(depth, Float.NEGATIVE_INFINITY);
        Arrays.fill(owner, -1);
        Arrays.fill(cr, 0f);
        Arrays.fill(cg, 0f);
        Arrays.fill(cb, 0f);
        Arrays.fill(ca, 0f);
        List<Quad> late = new ArrayList<>();
        for (Quad q : quads) if (draw(q, false)) late.add(q);
        late.sort((a, b) -> Double.compare(a.mid, b.mid));
        for (Quad q : late) draw(q, true);
        int[] out = new int[OUT * OUT];
        boolean any = false;
        float n = SS * SS;
        for (int oy = 0; oy < OUT; oy++) {
            for (int ox = 0; ox < OUT; ox++) {
                float r = 0, g = 0, b = 0, a = 0;
                for (int sy = 0; sy < SS; sy++) {
                    int row = (oy * SS + sy) * RES + ox * SS;
                    for (int sx = 0; sx < SS; sx++) {
                        int i = row + sx;
                        r += cr[i];
                        g += cg[i];
                        b += cb[i];
                        a += ca[i];
                    }
                }
                int al = Math.round(a / n * 255f);
                if (al <= 0) continue;
                int ri = clamp255(Math.round(r / a * 255f));
                int gi = clamp255(Math.round(g / a * 255f));
                int bi = clamp255(Math.round(b / a * 255f));
                out[oy * OUT + ox] = Math.min(255, al) << 24 | ri << 16 | gi << 8 | bi;
                any = true;
            }
        }
        return any ? out : null;
    }

    private boolean draw(Quad q, boolean late) {
        double px1 = q.x[1], py1 = q.y[1];
        double ax = q.x[0] - px1, ay = q.y[0] - py1, bx = q.x[2] - px1, by = q.y[2] - py1;
        double det = ax * by - ay * bx;
        if (Math.abs(det) < 1e-9) return false;
        double inv = 1.0 / det;
        double minX = Math.min(Math.min(q.x[0], q.x[1]), Math.min(q.x[2], q.x[3]));
        double maxX = Math.max(Math.max(q.x[0], q.x[1]), Math.max(q.x[2], q.x[3]));
        double minY = Math.min(Math.min(q.y[0], q.y[1]), Math.min(q.y[2], q.y[3]));
        double maxY = Math.max(Math.max(q.y[0], q.y[1]), Math.max(q.y[2], q.y[3]));
        int xs = (int) Math.max(0, Math.floor(minX - 0.5)), xe = (int) Math.min(RES - 1, Math.ceil(maxX));
        int ys = (int) Math.max(0, Math.floor(minY - 0.5)), ye = (int) Math.min(RES - 1, Math.ceil(maxY));
        if (xs > xe || ys > ye) return false;
        Tex t = q.tex;
        int tw = t.w, th = t.h;
        int[] px = t.px;
        double u1 = q.u[1], ua = q.u[0] - u1, ub = q.u[2] - u1;
        double v1 = q.v[1], va = q.v[0] - v1, vb = q.v[2] - v1;
        double z1 = q.z[1], za = q.z[0] - z1, zb = q.z[2] - z1;
        float k = q.light / (255f * 255f);
        float fr = ((q.tint >> 16) & 255) * k, fg = ((q.tint >> 8) & 255) * k, fb = (q.tint & 255) * k;
        boolean found = false;
        int qi = q.order;
        for (int y = ys; y <= ye; y++) {
            double dy = y + 0.5 - py1;
            for (int x = xs; x <= xe; x++) {
                double dx = x + 0.5 - px1;
                double a = (dx * by - dy * bx) * inv;
                if (a < -1e-7 || a > 1 + 1e-7) continue;
                double b = (ax * dy - ay * dx) * inv;
                if (b < -1e-7 || b > 1 + 1e-7) continue;
                int tx = (int) Math.floor((u1 + a * ua + b * ub) * tw);
                int ty = (int) Math.floor((v1 + a * va + b * vb) * th);
                if (tx < 0) tx = 0;
                else if (tx >= tw) tx = tw - 1;
                if (ty < 0) ty = 0;
                else if (ty >= th) ty = th - 1;
                int c = px[ty * tw + tx];
                int al = q.solid ? 255 : c >>> 24;
                if (al < 26) continue;
                float z = (float) (z1 + a * za + b * zb);
                int i = y * RES + x;
                if (!late) {
                    if (al < 255) {
                        found = true;
                        continue;
                    }
                    if (z >= depth[i] - EPS) {
                        depth[i] = z;
                        owner[i] = qi;
                        cr[i] = ((c >> 16) & 255) * fr;
                        cg[i] = ((c >> 8) & 255) * fg;
                        cb[i] = (c & 255) * fb;
                        ca[i] = 1f;
                    }
                } else {
                    if (al == 255) continue;
                    if (z > depth[i] + EPS || (z >= depth[i] - EPS && qi >= owner[i])) {
                        float f = al / 255f, keep = 1f - f;
                        cr[i] = ((c >> 16) & 255) * fr * f + cr[i] * keep;
                        cg[i] = ((c >> 8) & 255) * fg * f + cg[i] * keep;
                        cb[i] = (c & 255) * fb * f + cb[i] * keep;
                        ca[i] = f + ca[i] * keep;
                        depth[i] = Math.max(depth[i], z);
                        owner[i] = qi;
                    }
                }
            }
        }
        return found;
    }

    private int tint(List<Object> tints, int index) {
        if (tints == null || index < 0 || index >= tints.size()) return -1;
        Map<String, Object> t = obj(tints.get(index));
        if (t == null) return -1;
        String type = bare(str(t.get("type")));
        if ("constant".equals(type)) return 0xFF000000 | (int) (long) num(t.get("value"), -1);
        if ("grass".equals(type)) {
            return 0xFF000000 | colormap("grass", num(t.get("temperature"), 0.5), num(t.get("downfall"), 1.0));
        }
        if (t.get("default") instanceof Number) return 0xFF000000 | (int) (long) num(t.get("default"), -1);
        return -1;
    }

    private int colormap(String name, double temperature, double downfall) {
        Tex map = tex("minecraft:colormap/" + name);
        double temp = Math.max(0, Math.min(1, temperature));
        double rain = Math.max(0, Math.min(1, downfall)) * temp;
        int x = (int) ((1 - temp) * 255);
        int y = (int) ((1 - rain) * 255);
        if (map == null) return 0xFFFFFF;
        if (x >= map.w || y >= map.h) return 0xFF00FF;
        return map.px[y * map.w + x] & 0xFFFFFF;
    }

    private int computeBlockColor(String ns, String path) {
        Map<String, Object> bs = obj(json(ns, "blockstates/" + path + ".json"));
        String modelId = null;
        if (bs != null) {
            Map<String, Object> variants = obj(bs.get("variants"));
            if (variants != null) {
                for (Object v : variants.values()) {
                    modelId = modelOf(v);
                    if (modelId != null) break;
                }
            }
            List<Object> parts = list(bs.get("multipart"));
            if (modelId == null && parts != null) {
                for (Object o : parts) {
                    Map<String, Object> p = obj(o);
                    if (p != null) modelId = modelOf(p.get("apply"));
                    if (modelId != null) break;
                }
            }
        }
        if (modelId == null) modelId = ns + ":block/" + path;
        Model m = model(modelId);
        if (m == null) return 0;
        Tex t = null;
        boolean plant = m.tex.containsKey("cross");
        for (String k : BLOCK_TEX) {
            String r = m.tex.get(k);
            if (r != null) t = tex(resolve(m, r));
            if (t != null) break;
        }
        if (t == null) {
            for (String r : m.tex.values()) {
                t = tex(resolve(m, r));
                if (t != null) break;
            }
        }
        if (t == null) return 0;
        long sr = 0, sg = 0, sb = 0, sa = 0;
        int count = 0, partial = 0;
        for (int c : t.px) {
            int a = c >>> 24;
            sa += a;
            if (a < 26) continue;
            if (a < 230) partial++;
            sr += (c >> 16) & 255;
            sg += (c >> 8) & 255;
            sb += c & 255;
            count++;
        }
        if (count == 0) return 0;
        int r = (int) (sr / count), g = (int) (sg / count), b = (int) (sb / count);
        double cover = count / (double) t.px.length;
        int alpha;
        if (partial * 4 > count) alpha = (int) Math.round(sa / (double) t.px.length);
        else if (plant || cover < 0.5) alpha = (int) Math.round(cover * 255);
        else alpha = 255;
        alpha = Math.max(1, Math.min(255, alpha));
        int tint = -1;
        if (GRASS_TINT.contains(path)) tint = colormap("grass", 0.8, 0.4);
        else if (FOLIAGE_TINT.contains(path)) tint = colormap("foliage", 0.8, 0.4);
        else if (path.equals("birch_leaves")) tint = 0x80A755;
        else if (path.equals("spruce_leaves")) tint = 0x619961;
        else if (path.equals("water") || path.equals("bubble_column")) tint = 0x3F76E4;
        else if (path.equals("lily_pad")) tint = 0x208030;
        else if (path.equals("redstone_wire")) tint = 0x4C0000;
        if (tint != -1) {
            r = r * ((tint >> 16) & 255) / 255;
            g = g * ((tint >> 8) & 255) / 255;
            b = b * (tint & 255) / 255;
        }
        return alpha << 24 | r << 16 | g << 8 | b;
    }

    private Model model(String id) {
        if (id == null || id.isEmpty()) return null;
        String key = norm(id);
        if (modelCache.containsKey(key)) return modelCache.get(key);
        Model m = loadModel(key);
        modelCache.put(key, m);
        return m;
    }

    private Model loadModel(String key) {
        List<Map<String, Object>> chain = new ArrayList<>();
        Set<String> seen = new HashSet<>();
        boolean generated = false;
        String cur = key;
        while (cur != null && chain.size() < MAX_DEPTH && seen.add(cur)) {
            String p = path(cur);
            if (p.equals("builtin/generated")) {
                generated = true;
                break;
            }
            Map<String, Object> j = obj(json(ns(cur), "models/" + p + ".json"));
            if (j == null) break;
            chain.add(j);
            String parent = str(j.get("parent"));
            cur = parent == null || parent.isEmpty() ? null : norm(parent);
        }
        if (chain.isEmpty()) return null;
        Model m = new Model();
        for (int i = chain.size() - 1; i >= 0; i--) {
            Map<String, Object> t = obj(chain.get(i).get("textures"));
            if (t == null) continue;
            for (Map.Entry<String, Object> e : t.entrySet()) {
                Object v = e.getValue();
                Map<String, Object> vm = obj(v);
                if (v instanceof String) m.tex.put(e.getKey(), (String) v);
                else if (vm != null && vm.get("sprite") instanceof String) m.tex.put(e.getKey(), (String) vm.get("sprite"));
            }
        }
        String light = null;
        for (Map<String, Object> j : chain) {
            List<Object> el = list(j.get("elements"));
            if (m.elements == null && el != null && !el.isEmpty()) m.elements = el;
            Map<String, Object> d = obj(j.get("display"));
            if (m.gui == null && d != null) m.gui = guiTransform(obj(d.get("gui")));
            if (light == null) light = str(j.get("gui_light"));
        }
        m.front = "front".equals(light);
        m.generated = generated && m.elements == null;
        m.block = path(key).startsWith("block/");
        return m;
    }

    private static double[] guiTransform(Map<String, Object> g) {
        if (g == null) return null;
        double[] r = vec(g.get("rotation"), 3, new double[3]);
        double[] t = vec(g.get("translation"), 3, new double[3]);
        double[] s = vec(g.get("scale"), 3, new double[]{1, 1, 1});
        double[] out = new double[9];
        for (int i = 0; i < 3; i++) {
            out[i] = r[i];
            out[3 + i] = Math.max(-5, Math.min(5, t[i] / 16));
            out[6 + i] = Math.max(-4, Math.min(4, s[i]));
        }
        return out;
    }

    private static double[] display(Model m) {
        double[] g = m == null ? null : m.gui;
        if (g == null) {
            if (m == null || !m.block || m.elements == null) return IDENT;
            g = BLOCK_GUI.clone();
            for (int i = 3; i < 6; i++) g[i] /= 16;
        }
        double[] r = mul(mul(rotX(Math.toRadians(g[0])), rotY(Math.toRadians(g[1]))), rotZ(Math.toRadians(g[2])));
        return mul(mul(trans(g[3], g[4], g[5]), r), scale(g[6], g[7], g[8]));
    }

    private static String resolve(Model m, String ref) {
        String r = ref;
        for (int i = 0; i < MAX_DEPTH && r != null; i++) {
            if (!r.startsWith("#")) return r;
            r = m.tex.get(r.substring(1));
        }
        return null;
    }

    private Tex tex(String id) {
        if (id == null || id.isEmpty() || id.startsWith("#")) return null;
        String key = norm(id);
        if (texCache.containsKey(key)) return texCache.get(key);
        Tex t = loadTex(ns(key), "textures/" + path(key) + ".png");
        texCache.put(key, t);
        return t;
    }

    private Tex loadTex(String ns, String file) {
        int[] size = new int[2];
        int[] px = Png.decode(read(ns, file), size);
        if (px == null) return null;
        int w = size[0], h = size[1];
        if (w == h) return new Tex(w, h, px);
        int fw = Math.min(w, h), fh = fw, index = 0;
        Map<String, Object> meta = obj(json(ns, file + ".mcmeta"));
        Map<String, Object> anim = meta == null ? null : obj(meta.get("animation"));
        if (anim == null && h < w) return new Tex(w, h, px);
        if (anim != null) {
            boolean hw = anim.get("width") instanceof Number, hh = anim.get("height") instanceof Number;
            if (hw || hh) {
                fw = hw ? (int) num(anim.get("width"), fw) : w;
                fh = hh ? (int) num(anim.get("height"), fh) : h;
            }
            List<Object> frames = list(anim.get("frames"));
            if (frames != null && !frames.isEmpty()) {
                Object f = frames.get(0);
                Map<String, Object> fm = obj(f);
                index = (int) num(fm != null ? fm.get("index") : f, 0);
            }
        }
        if (fw <= 0 || fh <= 0 || fw > w || fh > h) return new Tex(w, h, px);
        int cols = w / fw, rows = h / fh;
        if (index < 0 || index >= cols * rows) index = 0;
        int fx = (index % cols) * fw, fy = (index / cols) * fh;
        int[] out = new int[fw * fh];
        for (int y = 0; y < fh; y++) System.arraycopy(px, (fy + y) * w + fx, out, y * fw, fw);
        return new Tex(fw, fh, out);
    }

    private Object json(String ns, String path) {
        String key = ns + ":" + path;
        if (jsonCache.containsKey(key)) return jsonCache.get(key);
        Object v = null;
        byte[] b = read(ns, path);
        if (b != null) {
            String s = new String(b, StandardCharsets.UTF_8);
            if (s.startsWith("\uFEFF")) s = s.substring(1);
            try {
                v = Json.parse(s);
            } catch (RuntimeException | StackOverflowError e) {
                v = null;
            }
        }
        jsonCache.put(key, v);
        return v;
    }

    private byte[] read(String ns, String path) {
        if (src == null) return null;
        try {
            return src.read(ns, path);
        } catch (RuntimeException e) {
            return null;
        }
    }

    static int[] voxels(int w, int h, int d, short[] cells, int[] colors, int size) {
        try {
            return voxelPicture(w, h, d, cells, colors, size);
        } catch (RuntimeException e) {
            return null;
        }
    }

}
