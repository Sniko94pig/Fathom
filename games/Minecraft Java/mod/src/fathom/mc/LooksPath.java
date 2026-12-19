package fathom.mc;

import java.lang.reflect.Constructor;
import java.lang.reflect.Method;

final class LooksPath {
    static final int NONE = 0, ARROW = 1, THROWN = 2, ROD = 3;
    private static Class<?> bow, crossbow, trident, snowball, egg, pearl, potion, bottle, rod;
    private static Method power, charged, clip, hitType, hitLoc, collideOf;
    private static Constructor<?> context;
    private static Object collider, noFluid, anyFluid, miss;
    private static float lastYaw = Float.NaN, lastPitch, lastPower;
    private static double lastX, lastY, lastZ;
    private static int lastKind = -1;
    private static long lastSim = System.nanoTime() - 1_000_000_000L;
    private static double[] path = new double[0];
    private static int points;
    private static boolean landed;

    static final class Shot {
        final int kind;
        final double speed, gravity, drag, roll;
        final boolean carry;

        Shot(int kind, double speed, double gravity, double drag, double roll, boolean carry) {
            this.kind = kind;
            this.speed = speed;
            this.gravity = gravity;
            this.drag = drag;
            this.roll = roll;
            this.carry = carry;
        }
    }

    private LooksPath() {
    }

    static void add() {
        Mods.add(new Mod("trajectories", "Trajectories") {
            {
                draws = true;
            }

            @Override
            void on() throws Exception {
                load();
                lastKind = -1;
                path = new double[0];
                points = 0;
            }

            @Override
            void frame(Draw d) throws Exception {
                draw(d);
            }
        });
    }

    static void load() throws ReflectiveOperationException {
        LooksKit.load();
        if (miss != null) return;
        String it = "net.minecraft.world.item.";
        bow = R.need(it + "BowItem");
        crossbow = R.need(it + "CrossbowItem");
        trident = R.need(it + "TridentItem");
        snowball = R.need(it + "SnowballItem");
        egg = R.need(it + "EggItem");
        pearl = R.need(it + "EnderpearlItem");
        potion = R.need(it + "ThrowablePotionItem");
        bottle = R.need(it + "ExperienceBottleItem");
        rod = R.need(it + "FishingRodItem");
        power = R.method(bow, "getPowerForTime", int.class);
        charged = R.method(crossbow, "isCharged", R.need(it + "ItemStack"));
        Class<?> ctx = R.need("net.minecraft.world.level.ClipContext");
        Class<?> block = R.need("net.minecraft.world.level.ClipContext$Block");
        Class<?> fluid = R.need("net.minecraft.world.level.ClipContext$Fluid");
        Class<?> collide = R.need("net.minecraft.world.phys.shapes.CollisionContext");
        context = ctx.getConstructor(R.need("net.minecraft.world.phys.Vec3"), R.need("net.minecraft.world.phys.Vec3"), block, fluid, collide);
        collideOf = R.method(collide, "of", LooksKit.entity);
        clip = R.method(R.need("net.minecraft.world.level.BlockGetter"), "clip", ctx);
        Class<?> hit = R.need("net.minecraft.world.phys.HitResult");
        hitType = R.method(hit, "getType");
        hitLoc = R.method(hit, "getLocation");
        collider = R.enumValue("net.minecraft.world.level.ClipContext$Block", "COLLIDER");
        noFluid = R.enumValue("net.minecraft.world.level.ClipContext$Fluid", "NONE");
        anyFluid = R.enumValue("net.minecraft.world.level.ClipContext$Fluid", "ANY");
        miss = R.enumValue("net.minecraft.world.phys.HitResult$Type", "MISS");
    }

    static Shot shotFor(Object p) throws ReflectiveOperationException {
        Shot s = shotFor(p, LooksKit.call(LooksKit.mainHand, p));
        return s != null ? s : shotFor(p, LooksKit.call(LooksKit.offHand, p));
    }

    private static Shot shotFor(Object p, Object stack) throws ReflectiveOperationException {
        if (stack == null || LooksKit.is(LooksKit.empty, stack)) return null;
        Object item = LooksKit.call(LooksKit.item, stack);
        if (bow.isInstance(item)) {
            float f = 1f;
            if (LooksKit.is(LooksKit.using, p)) {
                Object use = LooksKit.call(LooksKit.useItem, p);
                if (use != null && bow.isInstance(LooksKit.call(LooksKit.item, use)))
                    f = (float) LooksKit.num(power, null, R.i(LooksKit.call(LooksKit.useTicks, p)));
            }
            if (f < 0.1f) f = 0.1f;
            return new Shot(ARROW, 3.0 * f, 0.05, 0.99, 0, true);
        }
        if (crossbow.isInstance(item)) return LooksKit.is(charged, null, stack) ? new Shot(ARROW, 3.15, 0.05, 0.99, 0, false) : null;
        if (trident.isInstance(item)) return new Shot(ARROW, 2.5, 0.05, 0.99, 0, true);
        if (snowball.isInstance(item) || egg.isInstance(item) || pearl.isInstance(item)) return new Shot(THROWN, 1.5, 0.03, 0.99, 0, true);
        if (potion.isInstance(item)) return new Shot(THROWN, 0.5, 0.05, 0.99, -20, true);
        if (bottle.isInstance(item)) return new Shot(THROWN, 0.7, 0.07, 0.99, -20, true);
        if (rod.isInstance(item)) return new Shot(ROD, 0, 0.03, 0.92, 0, false);
        return null;
    }

    static double[] aim(float yaw, float pitch, double roll, double speed) {
        double r = Math.PI / 180.0;
        double x = -Math.sin(yaw * r) * Math.cos(pitch * r);
        double y = -Math.sin((pitch + roll) * r);
        double z = Math.cos(yaw * r) * Math.cos(pitch * r);
        double len = Math.sqrt(x * x + y * y + z * z);
        return new double[] {x / len * speed, y / len * speed, z / len * speed};
    }

    static double[] rodStart(float yaw, float pitch) {
        double r = Math.PI / 180.0;
        double h = Math.cos(-yaw * r - Math.PI), i = Math.sin(-yaw * r - Math.PI);
        double j = -Math.cos(-pitch * r), k = Math.sin(-pitch * r);
        double vx = -i, vy = Math.max(-5, Math.min(5, -(k / j))), vz = -h;
        double len = Math.sqrt(vx * vx + vy * vy + vz * vz);
        double m = 0.6 / len + 0.5;
        return new double[] {vx * m, vy * m, vz * m, -i * 0.3, -h * 0.3};
    }

    static void step(Shot s, double[] p, double[] v) {
        if (s.kind == THROWN) {
            v[1] -= s.gravity;
            v[0] *= s.drag;
            v[1] *= s.drag;
            v[2] *= s.drag;
            p[0] += v[0];
            p[1] += v[1];
            p[2] += v[2];
        } else if (s.kind == ROD) {
            v[1] -= s.gravity;
            p[0] += v[0];
            p[1] += v[1];
            p[2] += v[2];
            v[0] *= s.drag;
            v[1] *= s.drag;
            v[2] *= s.drag;
        } else {
            p[0] += v[0];
            p[1] += v[1];
            p[2] += v[2];
            v[0] *= s.drag;
            v[1] *= s.drag;
            v[2] *= s.drag;
            v[1] -= s.gravity;
        }
    }

    private static void draw(Draw d) throws ReflectiveOperationException {
        Object p = LooksKit.me(), lvl = LooksKit.level();
        if (p == null || lvl == null) return;
        Shot s = shotFor(p);
        if (s == null) return;
        float yaw = (float) LooksKit.num(LooksKit.viewY, p, d.pt), pitch = (float) LooksKit.num(LooksKit.viewX, p, d.pt);
        double[] at = LooksKit.at(p, d.pt);
        float pw = (float) s.speed;
        boolean same = s.kind == lastKind && Math.abs(yaw - lastYaw) < 0.02f && Math.abs(pitch - lastPitch) < 0.02f && pw == lastPower
            && Math.abs(at[0] - lastX) < 0.002 && Math.abs(at[1] - lastY) < 0.002 && Math.abs(at[2] - lastZ) < 0.002;
        long now = System.nanoTime();
        if (!same && now - lastSim >= 25_000_000L || now - lastSim >= 250_000_000L) {
            lastSim = now;
            lastKind = s.kind;
            lastYaw = yaw;
            lastPitch = pitch;
            lastPower = pw;
            lastX = at[0];
            lastY = at[1];
            lastZ = at[2];
            simulate(p, lvl, s, yaw, pitch, at);
        }
        double[] pts = path;
        int n = points;
        for (int i = 0; i + 1 < n; i++)
            d.line(pts[i * 3], pts[i * 3 + 1], pts[i * 3 + 2], pts[i * 3 + 3], pts[i * 3 + 4], pts[i * 3 + 5], 0xFFFFFFE0, 0);
        if (n > 0 && landed) {
            double x = pts[(n - 1) * 3], y = pts[(n - 1) * 3 + 1], z = pts[(n - 1) * 3 + 2];
            d.box(x - 0.15, y - 0.15, z - 0.15, x + 0.15, y + 0.15, z + 0.15, 0x3CFF5AFF, Draw.FACES | Draw.EDGES | Draw.THROUGH);
        }
    }

    private static void simulate(Object p, Object lvl, Shot s, float yaw, float pitch, double[] at) throws ReflectiveOperationException {
        double eye = at[1] + LooksKit.num(LooksKit.eyeHeight, p);
        double[] pos, vel;
        if (s.kind == ROD) {
            double[] r = rodStart(yaw, pitch);
            pos = new double[] {at[0] + r[3], eye, at[2] + r[4]};
            vel = new double[] {r[0], r[1], r[2]};
        } else {
            pos = new double[] {at[0], eye - 0.1, at[2]};
            vel = aim(yaw, pitch, s.roll, s.speed);
            if (s.carry) {
                double[] m = LooksKit.vec(LooksKit.call(LooksKit.known, p));
                vel[0] += m[0];
                vel[2] += m[2];
                if (!LooksKit.is(LooksKit.ground, p)) vel[1] += m[1];
            }
        }
        int most = 160;
        double[] out = new double[(most + 1) * 3];
        out[0] = pos[0];
        out[1] = pos[1];
        out[2] = pos[2];
        int n = 1;
        boolean hit = false;
        Object fluid = s.kind == ROD ? anyFluid : noFluid;
        Object shape = LooksKit.call(collideOf, null, p);
        for (int i = 0; i < most; i++) {
            double fx = pos[0], fy = pos[1], fz = pos[2];
            step(s, pos, vel);
            Object c = LooksKit.make(context, LooksKit.vec(fx, fy, fz), LooksKit.vec(pos[0], pos[1], pos[2]), collider, fluid, shape);
            Object r = LooksKit.call(clip, lvl, c);
            if (r != null && LooksKit.call(hitType, r) != miss) {
                double[] l = LooksKit.vec(LooksKit.call(hitLoc, r));
                pos[0] = l[0];
                pos[1] = l[1];
                pos[2] = l[2];
                hit = true;
            }
            out[n * 3] = pos[0];
            out[n * 3 + 1] = pos[1];
            out[n * 3 + 2] = pos[2];
            n++;
            if (hit || pos[1] < -128) break;
        }
        path = out;
        points = n;
        landed = hit;
    }
}
