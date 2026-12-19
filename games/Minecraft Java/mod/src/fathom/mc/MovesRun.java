package fathom.mc;

final class MovesRun {
    private MovesRun() {
    }

    static final class Speed extends Mod {
        volatile double amount = 1.5;

        Speed() {
            super("speedhack", "Speed");
            steers = true;
            num("m_speed_amount", v -> amount = v);
        }

        @Override
        void input(Object in) throws ReflectiveOperationException {
            Object p = MovesKit.player();
            if (!MovesKit.mine(p, in) || !MovesKit.ground(p) || MovesKit.busy(p)) return;
            if (MovesKit.water(p) || MovesKit.lava(p) || MovesKit.climbing(p)) return;
            if (MovesKit.keys(in)[5]) return;
            double[] a = MovesKit.accel(p, in);
            double len = Math.sqrt(a[0] * a[0] + a[1] * a[1]);
            if (len < 1e-6 || a[2] >= 0.999) return;
            double steady = len / (1 - a[2]);
            double scale = (steady * MovesKit.clamp(amount, 1, 3) - len) / len;
            double[] v = MovesKit.vel(p);
            MovesKit.vel(p, a[0] * scale, v[1], a[1] * scale);
        }
    }

    static final class AutoSprint extends Mod {
        AutoSprint() {
            super("autosprint", "Auto sprint");
            steers = true;
        }

        @Override
        void input(Object in) throws ReflectiveOperationException {
            Object p = MovesKit.player();
            if (!MovesKit.mine(p, in)) return;
            boolean[] k = MovesKit.keys(in);
            if (!k[0] || k[1] || k[5] || k[6]) return;
            k[6] = true;
            MovesKit.keys(in, k);
        }
    }

    static final class BunnyHop extends Mod {
        BunnyHop() {
            super("bunnyhop", "Bunny hop");
            steers = true;
        }

        @Override
        void input(Object in) throws ReflectiveOperationException {
            Object p = MovesKit.player();
            if (!MovesKit.mine(p, in) || !MovesKit.ground(p) || MovesKit.busy(p)) return;
            if (MovesKit.water(p) || MovesKit.lava(p)) return;
            boolean[] k = MovesKit.keys(in);
            if (k[4] || k[5] || !(k[0] || k[1] || k[2] || k[3])) return;
            k[4] = true;
            MovesKit.keys(in, k);
        }
    }

    static final class HighJump extends Mod {
        volatile double height = 3;
        private volatile double power = -1;
        private final MovesKit.Base base = new MovesKit.Base();

        HighJump() {
            super("highjump", "High jump");
            num("m_highjump_height", v -> {
                height = v;
                power = -1;
            });
        }

        @Override
        void tick() throws ReflectiveOperationException {
            Object p = MovesKit.player();
            if (p == null) return;
            double want = power;
            if (want < 0) {
                want = MovesKit.jumpPower(MovesKit.clamp(height, 1.5, 8));
                power = want;
            }
            base.keep(p, MovesKit.JUMP_STRENGTH, want);
        }

        @Override
        void off() throws ReflectiveOperationException {
            base.restore(MovesKit.JUMP_STRENGTH);
        }
    }

    static final class Step extends Mod {
        volatile double height = 1;
        private final MovesKit.Base base = new MovesKit.Base();

        Step() {
            super("step", "Step");
            num("m_step_height", v -> height = v);
        }

        @Override
        void tick() throws ReflectiveOperationException {
            Object p = MovesKit.player();
            if (p != null) base.keep(p, MovesKit.STEP_HEIGHT, MovesKit.clamp(height, 0.6, 2.5));
        }

        @Override
        void off() throws ReflectiveOperationException {
            base.restore(MovesKit.STEP_HEIGHT);
        }
    }

    static final class Spider extends Mod {
        volatile double speed = 4;

        Spider() {
            super("spider", "Spider");
            num("m_spider_speed", v -> speed = v);
        }

        @Override
        void tick() throws ReflectiveOperationException {
            Object p = MovesKit.player();
            if (p == null || MovesKit.busy(p) || !MovesKit.bumping(p)) return;
            if (MovesKit.keys(MovesKit.input(p))[5]) return;
            double up = MovesKit.clamp(speed, 1, 12) / 20.0;
            double[] v = MovesKit.vel(p);
            if (v[1] < up) MovesKit.vel(p, v[0], up, v[2]);
        }
    }

    static final class FastLadder extends Mod {
        volatile double speed = 7;

        FastLadder() {
            super("fastladder", "Fast ladder");
            num("m_fastladder_speed", v -> speed = v);
        }

        @Override
        void tick() throws ReflectiveOperationException {
            Object p = MovesKit.player();
            if (p == null || MovesKit.busy(p) || !MovesKit.climbing(p)) return;
            boolean[] k = MovesKit.keys(MovesKit.input(p));
            if (k[5] || !(k[4] || MovesKit.bumping(p))) return;
            double up = MovesKit.clamp(speed, 3, 14) / 20.0;
            double[] v = MovesKit.vel(p);
            if (v[1] > 0 && v[1] < up) MovesKit.vel(p, v[0], up, v[2]);
        }
    }

    static final class Parkour extends Mod {
        Parkour() {
            super("parkour", "Parkour");
            steers = true;
        }

        @Override
        void input(Object in) throws ReflectiveOperationException {
            Object p = MovesKit.player();
            if (!MovesKit.mine(p, in) || !MovesKit.ground(p) || MovesKit.busy(p)) return;
            if (MovesKit.water(p) || MovesKit.lava(p) || MovesKit.climbing(p)) return;
            boolean[] k = MovesKit.keys(in);
            if (k[4] || k[5] || !(k[0] || k[1] || k[2] || k[3])) return;
            Object level = MovesKit.level();
            if (level == null) return;
            Object box = MovesKit.BOX.call(p);
            double y = MovesKit.MIN_Y.d(box);
            Object below = MovesKit.BOX_NEW.make(MovesKit.MIN_X.d(box) + 0.001, y - 0.6, MovesKit.MIN_Z.d(box) + 0.001, MovesKit.MAX_X.d(box) - 0.001, y,
                    MovesKit.MAX_Z.d(box) - 0.001);
            if (!MovesKit.NO_COLLISION.is(level, p, below)) return;
            k[4] = true;
            MovesKit.keys(in, k);
        }
    }
}
