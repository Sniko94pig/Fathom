package fathom.mc;

import java.util.Map;

final class MovesWater {
    private MovesWater() {
    }

    static final class Jesus extends Mod {
        Jesus() {
            super("jesus", "Walk on water");
        }

        @Override
        void tick() throws ReflectiveOperationException {
            Object p = MovesKit.player();
            Object level = MovesKit.level();
            if (p == null || level == null || MovesKit.busy(p)) return;
            if (MovesKit.keys(MovesKit.input(p))[5]) return;
            double[] v = MovesKit.vel(p);
            if (MovesKit.water(p)) {
                if (v[1] < 0.11) MovesKit.vel(p, v[0], 0.11, v[2]);
                return;
            }
            if (MovesKit.fall(p) > 3) return;
            double x = MovesKit.x(p), y = MovesKit.y(p), z = MovesKit.z(p);
            int bx = (int) Math.floor(x), bz = (int) Math.floor(z);
            int from = (int) Math.floor(y - 0.05), to = (int) Math.floor(y + Math.min(v[1], 0) - 0.05);
            double top = Double.NaN;
            for (int by = from; by >= to && by >= from - 4; by--) {
                top = MovesKit.waterTop(level, bx, by, bz);
                if (!Double.isNaN(top)) break;
            }
            if (Double.isNaN(top) || y < top - 0.05) return;
            double want = top + 0.01;
            if (y + v[1] >= want) return;
            MovesKit.vel(p, v[0], want - y, v[2]);
            MovesKit.ground(p, true);
        }
    }

    static final class Dolphin extends Mod {
        Dolphin() {
            super("dolphin", "Dolphin");
        }

        @Override
        void tick() throws ReflectiveOperationException {
            Object p = MovesKit.player();
            if (p == null || !MovesKit.water(p) || MovesKit.busy(p)) return;
            if (MovesKit.keys(MovesKit.input(p))[5]) return;
            double[] v = MovesKit.vel(p);
            MovesKit.vel(p, v[0], v[1] + 0.04, v[2]);
        }
    }

    static final class Fish extends Mod {
        Fish() {
            super("fish", "Swim like a fish");
        }

        @Override
        void tick() throws ReflectiveOperationException {
            Object p = MovesKit.player();
            if (p == null || !MovesKit.water(p) || MovesKit.busy(p) || MovesKit.SPRINTING.is(p)) return;
            boolean[] k = MovesKit.keys(MovesKit.input(p));
            if (k[4] || k[5]) return;
            double[] v = MovesKit.vel(p);
            MovesKit.vel(p, v[0], v[1] + 0.005, v[2]);
        }
    }

    static final class AutoSwim extends Mod {
        AutoSwim() {
            super("autoswim", "Auto swim");
            steers = true;
        }

        @Override
        void input(Object in) throws ReflectiveOperationException {
            Object p = MovesKit.player();
            if (!MovesKit.mine(p, in) || !MovesKit.water(p) || MovesKit.riding(p)) return;
            boolean[] k = MovesKit.keys(in);
            if (!k[0] || k[1] || k[5] || k[6]) return;
            k[6] = true;
            MovesKit.keys(in, k);
        }
    }

    static final class AntiWaterPush extends Mod {
        AntiWaterPush() {
            super("antiwaterpush", "Anti water push");
            steers = true;
        }

        @Override
        void input(Object in) throws ReflectiveOperationException {
            Object p = MovesKit.player();
            if (!MovesKit.mine(p, in) || !MovesKit.water(p) || !MovesKit.PUSHED_BY_FLUID.is(p)) return;
            Object fluids = MovesKit.FLUID_INTERACTION.of(p);
            Object map = fluids == null ? null : MovesKit.TRACKERS.of(fluids);
            if (!(map instanceof Map)) return;
            Object track = ((Map<?, ?>) map).get(MovesKit.WATER_TAG.get());
            if (track == null) return;
            int n = MovesKit.TRACK_COUNT.i(track);
            Object sum = MovesKit.TRACK_SUM.of(track);
            if (n == 0 || sum == null) return;
            double ax = MovesKit.VX.d(sum), ay = MovesKit.VY.d(sum), az = MovesKit.VZ.d(sum);
            if (ax * ax + ay * ay + az * az < 9.999999747378752E-6) return;
            double each = 1.0 / n;
            double px = ax * each * 0.014, py = ay * each * 0.014, pz = az * each * 0.014;
            double len = Math.sqrt(px * px + py * py + pz * pz);
            double[] v = MovesKit.vel(p);
            if (len > 0 && len < 0.0045000000000000005) {
                double s = 0.0045000000000000005 / len;
                double bx = px * s, by = py * s, bz = pz * s;
                if (Math.abs(v[0] - bx) < 0.003 && Math.abs(v[2] - bz) < 0.003) {
                    px = bx;
                    py = by;
                    pz = bz;
                }
            }
            MovesKit.vel(p, v[0] - px, v[1] - py, v[2] - pz);
        }
    }
}
