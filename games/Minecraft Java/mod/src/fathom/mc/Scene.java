package fathom.mc;

import java.lang.reflect.Method;

final class Scene {
    private static boolean broken;
    private static Boolean reversed;
    private static Method bobHurt, bobView;
    private static final float[] MVP = new float[16];
    private static final Draw DRAW = new Draw();
    private static Method partial, forward;

    private Scene() {
    }

    static void endMain(Object ctx) {
        if (broken || !Overlay.ready()) return;
        try {
            int[] boxes = boxes();
            boolean mods = Mods.drawing();
            if (boxes.length == 0 && !Builds.drawing() && !Finder.drawing() && !mods) return;
            Object gr = R.call(ctx, "gameRenderer");
            Object state = R.call(ctx, "levelState");
            Object cam = R.get(state, "cameraRenderState");
            if (cam == null || !R.b(R.get(cam, "initialized"))) return;
            Object target = R.call(gr, "mainRenderTarget");
            Object color = R.call(target, "getColorTexture");
            Object depth = R.call(target, "getDepthTexture");
            Class<?> glTex = R.cls("com.mojang.blaze3d.opengl.GlTexture");
            if (glTex == null || !glTex.isInstance(color) || !glTex.isInstance(depth)) return;
            int colorId = R.i(R.call(color, "glId")), depthId = R.i(R.call(depth, "glId"));
            int w = R.i(R.get(target, "width")), h = R.i(R.get(target, "height"));
            Object proj = R.make("org.joml.Matrix4f", R.get(cam, "projectionMatrix"));
            Object ps = R.make("com.mojang.blaze3d.vertex.PoseStack");
            if (bobHurt == null) {
                Class<?> grc = gr.getClass();
                Class<?> cs = R.need("net.minecraft.client.renderer.state.level.CameraRenderState");
                Class<?> pc = R.need("com.mojang.blaze3d.vertex.PoseStack");
                bobHurt = R.method(grc, "bobHurt", cs, pc);
                bobView = R.method(grc, "bobView", cs, pc);
            }
            R.unwrap(() -> bobHurt.invoke(gr, cam, ps));
            Object options = R.get(R.call(gr, "gameRenderState"), "optionsRenderState");
            if (R.b(R.get(options, "bobView"))) R.unwrap(() -> bobView.invoke(gr, cam, ps));
            R.call(proj, "mul", R.call(R.call(ps, "last"), "pose"));
            R.call(proj, "mul", R.get(cam, "viewRotationMatrix"));
            R.call(proj, "get", (Object) MVP);
            Object pos = R.get(cam, "pos");
            double cx = R.d(R.get(pos, "x")), cy = R.d(R.get(pos, "y")), cz = R.d(R.get(pos, "z"));
            Draw d = DRAW;
            d.reset(0, cx, cy, cz, 0, 0, 1, 0);
            if (mods) {
                Object mc = Tools.mc;
                Object camera = R.call(gr, "mainCamera");
                if (partial == null) {
                    partial = R.method(R.need("net.minecraft.client.DeltaTracker"), "getGameTimeDeltaPartialTick", boolean.class);
                    forward = R.method(R.need("net.minecraft.client.Camera"), "forwardVector");
                }
                Object tracker = R.call(mc, "getDeltaTracker");
                float pt = ((Number) R.unwrap(() -> partial.invoke(tracker, true))).floatValue();
                Object f = R.unwrap(() -> forward.invoke(camera));
                d.reset(pt, cx, cy, cz, R.d(R.call(f, "x")), R.d(R.call(f, "y")), R.d(R.call(f, "z")), (float) R.d(R.call(camera, "yRot")));
                Mods.frame(d);
            }
            Overlay.world(MVP, cx, cy, cz, colorId, depthId, w, h, reversed(), boxes, Builds.alpha(), d.geo(), d.meta(), d.n, d.labelArray());
        } catch (UnsatisfiedLinkError e) {
            broken = true;
        } catch (Throwable t) {
            broken = true;
            Tools.problem(t);
        }
    }

    private static boolean reversed() throws ReflectiveOperationException {
        if (reversed == null) {
            Object def = R.sget("com.mojang.blaze3d.pipeline.DepthStencilState", "DEFAULT");
            String op = String.valueOf(R.call(def, "depthTest"));
            reversed = op.startsWith("GREATER");
        }
        return reversed;
    }

    private static int[] boxes() throws ReflectiveOperationException {
        if (Tools.where == Tools.NONE) return new int[0];
        Object here = Edit.dim();
        int[] out = new int[21];
        int n = 0;
        if (Edit.showBox && Tools.where == Tools.OWN) n = add(out, n, Edit.c1, Edit.dim1, Edit.c2, Edit.dim2, here, 0xFFD24AFF);
        n = add(out, n, Edit.s1, Edit.sdim1, Edit.s2, Edit.sdim2, here, 0x4AA8FFFF);
        int[] r = new int[n * 7];
        System.arraycopy(out, 0, r, 0, r.length);
        return r;
    }

    private static int add(int[] out, int n, int[] a, Object da, int[] b, Object db, Object here, int rgba) {
        if (a != null && da == here && b != null && db == here) {
            put(out, n, Math.min(a[0], b[0]), Math.min(a[1], b[1]), Math.min(a[2], b[2]), Math.max(a[0], b[0]), Math.max(a[1], b[1]), Math.max(a[2], b[2]), rgba);
            return n + 1;
        }
        if (a != null && da == here) {
            put(out, n, a[0], a[1], a[2], a[0], a[1], a[2], rgba);
            n++;
        }
        if (b != null && db == here) {
            put(out, n, b[0], b[1], b[2], b[0], b[1], b[2], rgba);
            n++;
        }
        return n;
    }

    private static void put(int[] out, int n, int x0, int y0, int z0, int x1, int y1, int z1, int rgba) {
        int i = n * 7;
        out[i] = x0;
        out[i + 1] = y0;
        out[i + 2] = z0;
        out[i + 3] = x1;
        out[i + 4] = y1;
        out[i + 5] = z1;
        out[i + 6] = rgba;
    }
}
