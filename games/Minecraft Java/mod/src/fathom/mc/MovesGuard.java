package fathom.mc;

import java.util.List;

final class MovesGuard {
    private MovesGuard() {
    }

    static final class NoFall extends Mod {
        private volatile boolean falling;

        NoFall() {
            super("nofall", "No fall");
            packets = true;
        }

        @Override
        void tick() throws ReflectiveOperationException {
            Object p = MovesKit.player();
            if (p == null || MovesKit.ground(p) || MovesKit.gliding(p) || MovesKit.water(p)) {
                falling = false;
                return;
            }
            double vy = MovesKit.vel(p)[1];
            falling = MovesKit.flying(p) ? vy < -0.05 : vy < 0 && MovesKit.fall(p) > 1.5;
        }

        @Override
        void off() {
            falling = false;
        }

        @Override
        Object out(Object packet) throws ReflectiveOperationException {
            if (!falling || !MovesKit.isMove(packet) || MovesKit.grounded(packet)) return packet;
            return MovesKit.landed(packet, true);
        }
    }

    static final class NoSlowdown extends Mod {
        volatile boolean items = true;
        volatile boolean blocks = true;

        NoSlowdown() {
            super("noslowdown", "No slowdown");
            steers = true;
            opt("m_noslowdown_items", v -> items = v);
            opt("m_noslowdown_blocks", v -> blocks = v);
        }

        @Override
        void input(Object in) throws ReflectiveOperationException {
            if (!items) return;
            Object p = MovesKit.player();
            if (!MovesKit.mine(p, in) || !MovesKit.USING.is(p) || MovesKit.riding(p)) return;
            float m = (float) MovesKit.ITEM_SPEED.num(p);
            if (m <= 0.05f || m >= 1f) return;
            float[] v = MovesKit.move(in);
            if (v[0] == 0f && v[1] == 0f) return;
            MovesKit.move(in, v[0] / m, v[1] / m);
        }

        @Override
        void tick() throws ReflectiveOperationException {
            if (!blocks) return;
            Object p = MovesKit.player();
            if (p == null || MovesKit.busy(p) || MovesKit.water(p)) return;
            double f = MovesKit.BLOCK_SPEED.num(p);
            if (f <= 0.05 || f >= 1) return;
            double[] v = MovesKit.vel(p);
            MovesKit.vel(p, v[0] / f, v[1], v[2] / f);
        }
    }

    static final class NoWeb extends Mod {
        NoWeb() {
            super("noweb", "No web");
        }

        @Override
        void tick() throws ReflectiveOperationException {
            Object p = MovesKit.player();
            if (p == null) return;
            Object s = MovesKit.STUCK.of(p);
            if (s == null) return;
            double x = MovesKit.VX.d(s), y = MovesKit.VY.d(s), z = MovesKit.VZ.d(s);
            if (x * x + y * y + z * z > 1e-7 && y < 0.3) MovesKit.STUCK.set(p, MovesKit.VEC3_ZERO.get());
        }
    }

    static final class SnowShoe extends Mod {
        SnowShoe() {
            super("snowshoe", "Snow shoe");
        }

        @Override
        void tick() throws ReflectiveOperationException {
            Object p = MovesKit.player();
            Object level = MovesKit.level();
            if (p == null || level == null || MovesKit.busy(p)) return;
            if (MovesKit.keys(MovesKit.input(p))[5]) return;
            double[] v = MovesKit.vel(p);
            if (MovesKit.IN_POWDER.b(p)) {
                Object s = MovesKit.STUCK.of(p);
                if (s != null && MovesKit.VY.d(s) > 1.2) MovesKit.STUCK.set(p, MovesKit.VEC3_ZERO.get());
                if (v[1] < 0.25) MovesKit.vel(p, v[0], 0.25, v[2]);
                return;
            }
            if (MovesKit.fall(p) > 2.5) return;
            double x = MovesKit.x(p), y = MovesKit.y(p), z = MovesKit.z(p);
            int bx = (int) Math.floor(x), bz = (int) Math.floor(z);
            int from = (int) Math.floor(y - 0.05), to = (int) Math.floor(y + Math.min(v[1], 0) - 0.05);
            Object snow = MovesKit.POWDER_SNOW.get();
            double top = Double.NaN;
            for (int by = from; by >= to && by >= from - 4; by--) {
                if (MovesKit.block(level, bx, by, bz) == snow) {
                    top = by + 1.0;
                    break;
                }
            }
            if (Double.isNaN(top) || y < top - 0.05 || y + v[1] >= top) return;
            MovesKit.vel(p, v[0], top - y, v[2]);
            MovesKit.ground(p, true);
        }
    }

    static final class SafeWalk extends Mod {
        SafeWalk() {
            super("safewalk", "Safe walk");
            steers = true;
        }

        @Override
        void input(Object in) throws ReflectiveOperationException {
            Object p = MovesKit.player();
            if (!MovesKit.mine(p, in) || !MovesKit.ground(p) || MovesKit.busy(p)) return;
            if (MovesKit.water(p) || MovesKit.lava(p) || MovesKit.climbing(p)) return;
            boolean[] k = MovesKit.keys(in);
            if (k[4] || k[5]) return;
            double[] v = MovesKit.vel(p);
            if (v[1] > 0) return;
            double[] a = MovesKit.accel(p, in);
            double mx = v[0] + a[0], mz = v[2] + a[1];
            if (Math.abs(mx) < 1e-7 && Math.abs(mz) < 1e-7) return;
            double step = MovesKit.MAX_STEP.num(p);
            double[] r = MovesKit.edge(p, mx, mz, step);
            if (r[0] == mx && r[1] == mz) return;
            MovesKit.vel(p, r[0] - a[0], v[1], r[1] - a[1]);
        }
    }

    static final class AntiEntityPush extends Mod {
        AntiEntityPush() {
            super("antientitypush", "Anti entity push");
            steers = true;
        }

        @Override
        void input(Object in) throws ReflectiveOperationException {
            Object p = MovesKit.player();
            Object level = MovesKit.level();
            if (!MovesKit.mine(p, in) || level == null || MovesKit.riding(p) || MovesKit.IS_VEHICLE.is(p)) return;
            if (MovesKit.NO_PHYSICS.b(p) || !MovesKit.PUSHABLE.is(p)) return;
            Object near = MovesKit.NEAR.call(level, p, MovesKit.BOX.call(p));
            if (!(near instanceof List) || ((List<?>) near).isEmpty()) return;
            double px = MovesKit.x(p), pz = MovesKit.z(p), sx = 0, sz = 0;
            for (Object e : (List<?>) near) {
                if (!MovesKit.LIVING_CLASS.has(e) || !MovesKit.ALIVE.is(e) || MovesKit.NO_PHYSICS.b(e)) continue;
                if (MovesKit.SAME_VEHICLE.is(p, e)) continue;
                if (!MovesKit.TEST.is(MovesKit.PUSHABLE_BY.call(null, e), p)) continue;
                double dx = px - MovesKit.x(e), dz = pz - MovesKit.z(e);
                double most = Math.max(Math.abs(dx), Math.abs(dz));
                if (most < 0.009999999776482582) continue;
                double root = Math.sqrt(most);
                double scale = Math.min(1.0, 1.0 / root) / root * 0.05000000074505806;
                sx += dx * scale;
                sz += dz * scale;
            }
            if (sx == 0 && sz == 0) return;
            double[] v = MovesKit.vel(p);
            MovesKit.vel(p, v[0] - sx, v[1], v[2] - sz);
        }
    }

    static final class AntiHunger extends Mod {
        private volatile boolean calm;
        private volatile double lastY = Double.NaN;
        private boolean wasCalm;

        AntiHunger() {
            super("antihunger", "Anti hunger");
            packets = true;
        }

        @Override
        void on() {
            calm = false;
            wasCalm = false;
            lastY = Double.NaN;
        }

        @Override
        void tick() throws ReflectiveOperationException {
            Object p = MovesKit.player();
            Object mode = Tools.mc == null ? null : MovesKit.GAME_MODE.of(Tools.mc);
            boolean now = p != null && MovesKit.ground(p) && !MovesKit.busy(p) && !MovesKit.water(p) && !MovesKit.lava(p)
                    && !MovesKit.climbing(p) && !MovesKit.keys(MovesKit.input(p))[4] && (mode == null || !MovesKit.GAME_MODE_DESTROYING.is(mode));
            calm = now;
            if (wasCalm && !now && p != null && MovesKit.ground(p)) Net.sendPlain(MovesKit.PKT_STATUS.make(true, MovesKit.bumping(p)));
            wasCalm = now;
        }

        @Override
        void off() throws ReflectiveOperationException {
            calm = false;
            Object p = MovesKit.player();
            if (wasCalm && p != null && MovesKit.ground(p)) Net.sendPlain(MovesKit.PKT_STATUS.make(true, MovesKit.bumping(p)));
            wasCalm = false;
        }

        @Override
        Object out(Object packet) throws ReflectiveOperationException {
            if (!MovesKit.isMove(packet)) return packet;
            boolean hasPos = MovesKit.P_HAS_POS.b(packet);
            double last = lastY;
            boolean level = true;
            if (hasPos) {
                double y = MovesKit.P_Y.d(packet);
                level = !Double.isNaN(last) && Math.abs(y - last) < 1e-9;
                lastY = y;
            }
            if (!calm || !level || !MovesKit.grounded(packet)) return packet;
            return MovesKit.landed(packet, false);
        }
    }
}
