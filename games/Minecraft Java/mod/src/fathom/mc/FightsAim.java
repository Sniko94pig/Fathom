package fathom.mc;

import java.lang.reflect.Method;

final class FightsAim {
    static Object BOW, CROSSBOW;
    static Method useStack, power, charged;
    private static boolean loaded;

    private FightsAim() {
    }

    static void add() {
        Mods.add(new AimAssist());
        Mods.add(new BowAimbot());
    }

    static void load() throws ReflectiveOperationException {
        FightsKit.load();
        if (loaded) return;
        BOW = R.sget("net.minecraft.world.item.Items", "BOW");
        CROSSBOW = R.sget("net.minecraft.world.item.Items", "CROSSBOW");
        useStack = R.method(FightsKit.living, "getUseItem");
        power = R.method(R.need("net.minecraft.world.item.BowItem"), "getPowerForTime", int.class);
        charged = R.method(R.need("net.minecraft.world.item.CrossbowItem"), "isCharged", FightsKit.stack);
        loaded = true;
    }

    static double heightAt(double dist, double speed, double angle) {
        double vx = speed * Math.cos(angle), vy = speed * Math.sin(angle), x = 0, y = 0;
        for (int i = 0; i < 400; i++) {
            double nx = x + vx, ny = y + vy;
            if (nx >= dist) return y + (ny - y) * ((dist - x) / (nx - x));
            x = nx;
            y = ny;
            vx *= 0.99;
            vy = vy * 0.99 - 0.05;
            if (vx < 1e-3) break;
        }
        return -1e9;
    }

    static int ticksTo(double dist, double speed, double angle) {
        double vx = speed * Math.cos(angle), x = 0;
        for (int i = 0; i < 400; i++) {
            x += vx;
            if (x >= dist) return i + 1;
            vx *= 0.99;
            if (vx < 1e-3) break;
        }
        return 400;
    }

    static double angleFor(double dist, double height, double speed) {
        double lo = -1.2, hi = Math.PI / 4;
        if (heightAt(dist, speed, hi) < height) return hi;
        for (int i = 0; i < 32; i++) {
            double mid = (lo + hi) * 0.5;
            if (heightAt(dist, speed, mid) < height) lo = mid;
            else hi = mid;
        }
        return (lo + hi) * 0.5;
    }

    static final class AimAssist extends Mod {
        volatile double fov = 60, speed = 4, range = 5;
        volatile String shown;
        Object last;

        AimAssist() {
            super("aimassist", "Aim assist");
            num("m_aimassist_fov", v -> fov = Math.max(10, Math.min(180, v)));
            num("m_aimassist_speed", v -> speed = Math.max(1, Math.min(20, v)));
            num("m_aimassist_range", v -> range = Math.max(2, Math.min(8, v)));
        }

        @Override
        void on() throws Exception {
            load();
            shown = null;
            last = null;
        }

        @Override
        void off() {
            shown = null;
            last = null;
        }

        @Override
        void tick() throws Exception {
            Object p = FightsKit.me();
            if (p == null || FightsKit.screenOpen()) return;
            Object t = Fights.inView(p, range, (float) fov, true);
            if (t != last) {
                last = t;
                shown = t == null ? null : "Target: " + FightsKit.label(t);
            }
            if (t != null) FightsKit.face(p, FightsKit.lookAt(p, t), (float) speed);
        }

        @Override
        String text() {
            return shown;
        }
    }

    static final class BowAimbot extends Mod {
        volatile double range = 40;
        volatile String shown;

        BowAimbot() {
            super("bowaimbot", "Bow aimbot");
            num("m_bowaim_range", v -> range = Math.max(5, Math.min(80, v)));
        }

        @Override
        void on() throws Exception {
            load();
            shown = null;
        }

        @Override
        void off() {
            shown = null;
        }

        @Override
        void tick() throws Exception {
            Object p = FightsKit.me();
            if (p == null || FightsKit.screenOpen()) return;
            double speed = speedNow(p);
            if (speed <= 0) {
                shown = null;
                return;
            }
            Object t = Fights.inView(p, range, 120f, true);
            if (t == null) {
                shown = null;
                return;
            }
            shown = "Target: " + FightsKit.label(t);
            double sx = FightsKit.x(p), sy = FightsKit.eyeY(p) - 0.1, sz = FightsKit.z(p);
            double[] b = FightsKit.box(t);
            double[] mv = FightsKit.step(t);
            double tx = (b[0] + b[3]) * 0.5, ty = b[1] + (b[4] - b[1]) * 0.6, tz = (b[2] + b[5]) * 0.5;
            double ax = tx, az = tz, ay = ty;
            double angle = 0;
            for (int pass = 0; pass < 3; pass++) {
                double dx = ax - sx, dz = az - sz;
                double flat = Math.sqrt(dx * dx + dz * dz);
                angle = angleFor(flat, ay - sy, speed);
                int ticks = Math.min(60, ticksTo(flat, speed, angle));
                ax = tx + mv[0] * ticks;
                az = tz + mv[2] * ticks;
                ay = ty + (Math.abs(mv[1]) < 0.2 ? 0 : mv[1] * Math.min(ticks, 10));
            }
            float yaw = FightsKit.look(sx, sy, sz, ax, ay, az)[0];
            float pitch = (float) -Math.toDegrees(angle);
            FightsKit.face(p, new float[] {yaw, pitch}, 40f);
        }

        private double speedNow(Object p) throws ReflectiveOperationException {
            if (FightsKit.is(FightsKit.using, p)) {
                Object it = FightsKit.itemOf(FightsKit.call(useStack, p));
                if (it == BOW) {
                    int ticks = R.i(FightsKit.call(FightsKit.usingTicks, p));
                    double pw = FightsKit.num(power, null, ticks);
                    return pw < 0.1 ? 0 : pw * 3.0;
                }
                if (it == CROSSBOW) return 3.15;
            }
            for (Object st : new Object[] {FightsKit.call(FightsKit.mainHand, p), FightsKit.call(FightsKit.offHand, p)})
                if (FightsKit.itemOf(st) == CROSSBOW && FightsKit.is(charged, null, st)) return 3.15;
            return 0;
        }

        @Override
        String text() {
            return shown;
        }
    }
}
