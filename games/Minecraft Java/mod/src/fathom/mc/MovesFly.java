package fathom.mc;

final class MovesFly {
    private MovesFly() {
    }

    static final class Flight extends Mod {
        volatile double speed = 1;

        Flight() {
            super("flight", "Flight");
            steers = true;
            num("m_flight_speed", v -> speed = v);
        }

        @Override
        void input(Object in) throws ReflectiveOperationException {
            Object p = MovesKit.player();
            if (!MovesKit.mine(p, in) || MovesKit.riding(p)) return;
            boolean[] k = MovesKit.keys(in);
            double fwd = (k[0] ? 1 : 0) - (k[1] ? 1 : 0);
            double side = (k[2] ? 1 : 0) - (k[3] ? 1 : 0);
            double up = (k[4] ? 1 : 0) - (k[5] ? 1 : 0);
            double yaw = Math.toRadians(MovesKit.yaw(p));
            double sin = Math.sin(yaw), cos = Math.cos(yaw);
            double x = -sin * fwd + cos * side;
            double z = cos * fwd + sin * side;
            double flat = Math.sqrt(x * x + z * z);
            if (flat > 1) {
                x /= flat;
                z /= flat;
            }
            double v = 0.5 * MovesKit.clamp(speed, 0.5, 5) * (k[6] ? 2 : 1);
            MovesKit.vel(p, x * v, up * v, z * v);
            MovesKit.still(in);
        }

        @Override
        void off() throws ReflectiveOperationException {
            Object p = MovesKit.player();
            if (p != null && !MovesKit.riding(p)) MovesKit.vel(p, 0, 0, 0);
        }
    }

    static final class CreativeFlight extends Mod {
        volatile double speed = 1;
        private volatile int serverMay = -1;
        private volatile float serverSpeed = -1;
        private boolean firstMay;
        private float firstSpeed = 0.05f;

        CreativeFlight() {
            super("creativeflight", "Creative flight");
            packets = true;
            num("m_creativeflight_speed", v -> speed = v);
        }

        @Override
        void on() throws ReflectiveOperationException {
            Object ab = MovesKit.abilities(MovesKit.player());
            firstMay = MovesKit.AB_MAYFLY.b(ab);
            float s = (float) MovesKit.AB_SPEED.num(ab);
            firstSpeed = s > 0 ? s : 0.05f;
            serverMay = -1;
            serverSpeed = -1;
        }

        private float base() {
            float s = serverSpeed;
            return s > 0 ? s : firstSpeed;
        }

        @Override
        void tick() throws ReflectiveOperationException {
            Object p = MovesKit.player();
            if (p == null) return;
            Object ab = MovesKit.abilities(p);
            if (!MovesKit.AB_MAYFLY.b(ab)) MovesKit.AB_MAYFLY.set(ab, true);
            float want = (float) (base() * MovesKit.clamp(speed, 1, 5));
            if (Math.abs(MovesKit.AB_SPEED.num(ab) - want) > 1e-5) MovesKit.AB_SET_SPEED.call(ab, want);
        }

        @Override
        Object in(Object packet) throws ReflectiveOperationException {
            if (MovesKit.ABILITIES_CLASS.has(packet)) {
                serverMay = MovesKit.PKT_CAN_FLY.is(packet) ? 1 : 0;
                serverSpeed = (float) MovesKit.PKT_FLY_SPEED.num(packet);
            }
            return packet;
        }

        @Override
        void off() throws ReflectiveOperationException {
            Object p = MovesKit.player();
            if (p == null) return;
            Object ab = MovesKit.abilities(p);
            int sm = serverMay;
            boolean may = sm >= 0 ? sm == 1 : firstMay;
            if ("creative".equals(Tools.gameMode) || "spectator".equals(Tools.gameMode)) may = true;
            MovesKit.AB_MAYFLY.set(ab, may);
            MovesKit.AB_SET_SPEED.call(ab, base());
            if (!may && MovesKit.AB_FLYING.b(ab)) {
                MovesKit.AB_FLYING.set(ab, false);
                MovesKit.UPDATE_ABILITIES.call(p);
            }
        }
    }

    static final class Jetpack extends Mod {
        volatile double rise = 8;

        Jetpack() {
            super("jetpack", "Jetpack");
            num("m_jetpack_speed", v -> rise = v);
        }

        @Override
        void tick() throws ReflectiveOperationException {
            Object p = MovesKit.player();
            if (p == null || MovesKit.busy(p)) return;
            if (!MovesKit.keys(MovesKit.input(p))[4]) return;
            double up = MovesKit.clamp(rise, 2, 20) / 20.0;
            double[] v = MovesKit.vel(p);
            if (v[1] < up) MovesKit.vel(p, v[0], up, v[2]);
        }
    }

    static final class Glide extends Mod {
        volatile double fall = 2;

        Glide() {
            super("glide", "Glide");
            num("m_glide_speed", v -> fall = v);
        }

        @Override
        void tick() throws ReflectiveOperationException {
            Object p = MovesKit.player();
            if (p == null || MovesKit.busy(p) || MovesKit.ground(p)) return;
            if (MovesKit.water(p) || MovesKit.lava(p) || MovesKit.climbing(p)) return;
            double cap = MovesKit.clamp(fall, 1, 10) / 20.0;
            double[] v = MovesKit.vel(p);
            if (v[1] < -cap) MovesKit.vel(p, v[0], -cap, v[2]);
        }
    }

    static final class BoatFly extends Mod {
        volatile double speed = 10;
        volatile double climb = 6;

        BoatFly() {
            super("boatfly", "Boat fly");
            num("m_boatfly_speed", v -> speed = v);
            num("m_boatfly_climb", v -> climb = v);
        }

        @Override
        void tick() throws ReflectiveOperationException {
            Object p = MovesKit.player();
            if (p == null) return;
            Object ride = MovesKit.VEHICLE.call(p);
            if (ride == null || MovesKit.CONTROLLER.call(ride) != p) return;
            boolean[] k = MovesKit.keys(MovesKit.input(p));
            float yaw = MovesKit.yaw(p);
            MovesKit.SET_YAW.call(ride, yaw);
            boolean boat = MovesKit.BOAT_CLASS.has(ride);
            double lift = boat ? MovesKit.GRAVITY.num(ride) : 0;
            double keep = boat ? 0.9 : 1.0;
            double[] v = MovesKit.vel(ride);
            double vx = v[0], vz = v[2];
            int f = (k[0] ? 1 : 0) - (k[1] ? 1 : 0);
            if (f != 0) {
                double h = MovesKit.clamp(speed, 4, 60) / 20.0 * f / keep;
                double r = Math.toRadians(yaw);
                vx = -Math.sin(r) * h;
                vz = Math.cos(r) * h;
            }
            double c = MovesKit.clamp(climb, 1, 20) / 20.0;
            double vy;
            if (k[4]) vy = c + lift;
            else if (k[6]) vy = -c + lift;
            else if (!MovesKit.ground(ride) && !MovesKit.water(ride)) vy = lift;
            else vy = v[1];
            MovesKit.vel(ride, vx, vy, vz);
        }
    }

    static final class ExtraElytra extends Mod {
        volatile double speed = 30;
        volatile boolean open = true;
        private int wait;

        ExtraElytra() {
            super("extraelytra", "Extra elytra");
            num("m_extraelytra_speed", v -> speed = v);
            opt("m_extraelytra_open", v -> open = v);
        }

        @Override
        void on() {
            wait = 0;
        }

        @Override
        void tick() throws ReflectiveOperationException {
            Object p = MovesKit.player();
            if (p == null || MovesKit.riding(p) || MovesKit.flying(p)) return;
            if (wait > 0) wait--;
            if (!MovesKit.gliding(p)) {
                if (!open || wait > 0 || MovesKit.ground(p) || MovesKit.water(p) || MovesKit.lava(p) || MovesKit.climbing(p)) return;
                if (MovesKit.vel(p)[1] > -0.4 || MovesKit.fall(p) < 1.5) return;
                wait = 10;
                if (MovesKit.TRY_GLIDE.is(p)) Net.send(MovesKit.COMMAND_PKT.make(p, MovesKit.START_GLIDE.get()));
                return;
            }
            boolean[] k = MovesKit.keys(MovesKit.input(p));
            double s = MovesKit.clamp(speed, 10, 60) / 20.0;
            if (k[0]) {
                double yaw = Math.toRadians(MovesKit.yaw(p)), pitch = Math.toRadians(MovesKit.pitch(p));
                double flat = Math.cos(pitch);
                double vy = -Math.sin(pitch) * s;
                if (k[4]) vy = s * 0.5;
                else if (k[5]) vy = -s * 0.5;
                MovesKit.vel(p, -Math.sin(yaw) * flat * s, vy, Math.cos(yaw) * flat * s);
            } else if (k[1]) {
                double[] v = MovesKit.vel(p);
                MovesKit.vel(p, v[0] * 0.9, v[1] * 0.9, v[2] * 0.9);
            } else if (k[4] || k[5]) {
                double[] v = MovesKit.vel(p);
                MovesKit.vel(p, v[0], k[4] ? s * 0.5 : -s * 0.5, v[2]);
            }
        }
    }

    static final class NoLevitation extends Mod {
        NoLevitation() {
            super("nolevitation", "No levitation");
        }

        @Override
        void tick() throws ReflectiveOperationException {
            Object p = MovesKit.player();
            if (p == null) return;
            Object lev = MovesKit.LEVITATION.get();
            if (MovesKit.HAS_EFFECT.is(p, lev)) MovesKit.DROP_EFFECT.call(p, lev);
        }
    }
}
