package fathom.mc;

import java.util.concurrent.ThreadLocalRandom;

final class OthersFun {
    private OthersFun() {
    }

    abstract static class Look extends Mod {
        static int sentTick = -1;
        float yaw, pitch;

        Look(String id, String name) {
            super(id, name);
            packets = true;
        }

        abstract void pick(double seconds, float realYaw, float realPitch);

        static Object strip(Object packet) throws ReflectiveOperationException {
            if (!OthersKit.MOVE_CLASS.has(packet) || !OthersKit.P_HAS_ROT.b(packet)) return packet;
            if (!OthersKit.P_HAS_POS.b(packet)) return null;
            return OthersKit.PKT_POS.make(OthersKit.P_X.d(packet), OthersKit.P_Y.d(packet), OthersKit.P_Z.d(packet), OthersKit.P_GROUND.b(packet),
                    OthersKit.P_HCOLL.b(packet));
        }

        @Override
        Object out(Object packet) throws ReflectiveOperationException {
            return strip(packet);
        }

        static void face(Object p, float y, float x) throws ReflectiveOperationException {
            Object pkt = OthersKit.PKT_ROT.make(y, x, OthersKit.ON_GROUND.is(p), OthersKit.H_COLL.b(p));
            if (Net.wanted()) Net.sendPlain(pkt);
            else Net.send(pkt);
        }

        @Override
        void tick() throws ReflectiveOperationException {
            Object p = OthersKit.player();
            if (p == null) return;
            float ry = (float) OthersKit.YAW.num(p), rx = (float) OthersKit.PITCH.num(p);
            int now = OthersKit.ticks();
            if (sentTick == now) return;
            sentTick = now;
            pick(System.nanoTime() / 1e9, ry, rx);
            face(p, yaw, Math.max(-90f, Math.min(90f, pitch)));
        }

        @Override
        void off() throws ReflectiveOperationException {
            Object p = OthersKit.player();
            if (p != null && OthersKit.connection() != null) face(p, (float) OthersKit.YAW.num(p), (float) OthersKit.PITCH.num(p));
        }
    }

    static final class Derp extends Look {
        Derp() {
            super("derp", "Derp");
        }

        @Override
        void pick(double s, float ry, float rx) {
            ThreadLocalRandom r = ThreadLocalRandom.current();
            yaw = r.nextFloat() * 360f - 180f;
            pitch = r.nextFloat() * 180f - 90f;
        }
    }

    static final class HeadRoll extends Look {
        HeadRoll() {
            super("headroll", "Head roll");
        }

        @Override
        void pick(double s, float ry, float rx) {
            yaw = ry;
            pitch = (float) (Math.sin(s * Math.PI * 2 / 0.7) * 70.0);
        }
    }

    static final class Tired extends Look {
        Tired() {
            super("tired", "Tired");
        }

        @Override
        void pick(double s, float ry, float rx) {
            yaw = ry + (float) (Math.sin(s * Math.PI * 2 / 7.0) * 12.0);
            double nod = Math.sin(s * Math.PI * 2 / 3.5);
            pitch = (float) (62.0 + 22.0 * nod * nod * nod);
        }
    }

    static final class Lsd extends Mod {
        Object mine;
        double lastWave;

        Lsd() {
            super("lsd", "LSD");
        }

        @Override
        void on() {
            mine = null;
            lastWave = 0;
        }

        static double wave(double s, double scale) {
            return Math.sin(s * Math.PI * 2 / 3.0) * 0.08 * scale;
        }

        @Override
        void tick() throws ReflectiveOperationException {
            Object p = OthersKit.player();
            if (p == null) return;
            Object nausea = OthersKit.NAUSEA.get();
            Object have = OthersKit.GET_EFFECT.call(p, nausea);
            if (have == null) {
                mine = OthersKit.EFFECT_QUIET.make(nausea, -1, 0, false, false, false);
                OthersKit.FORCE_EFFECT.call(p, mine, null);
            }
            Object m = Tools.mc;
            Object cam = OthersKit.MAIN_CAMERA.call(OthersKit.GAME_RENDERER.of(m));
            if (cam == null) return;
            double scale = R.d(OthersKit.OPTION_GET.call(OthersKit.FOV_SCALE.call(OthersKit.options())));
            double w = wave(System.nanoTime() / 1e9, scale);
            float f = OthersKit.FOV_MOD.f(cam);
            float next = (float) Math.max(0.1, Math.min(1.5, f + w - 0.5 * lastWave));
            OthersKit.FOV_MOD.set(cam, next);
            lastWave = w;
        }

        @Override
        void off() throws ReflectiveOperationException {
            Object p = OthersKit.player();
            if (p != null && mine != null && OthersKit.GET_EFFECT.call(p, OthersKit.NAUSEA.get()) == mine)
                OthersKit.DROP_EFFECT.call(p, OthersKit.NAUSEA.get());
            mine = null;
        }
    }

    static final class Twerk extends Mod {
        volatile int every = 2;
        boolean down;
        int last;

        Twerk() {
            super("mileycyrus", "Twerk");
            steers = true;
            num("m_twerk_speed", v -> every = Math.max(1, (int) Math.round(10.0 / OthersKit.clamp(v, 1, 10))));
        }

        @Override
        void on() {
            down = false;
            last = OthersKit.ticks();
        }

        @Override
        void input(Object in) throws ReflectiveOperationException {
            int now = OthersKit.ticks();
            if (now - last >= every) {
                down = !down;
                last = now;
            }
            Object keys = OthersKit.KEYS.of(in);
            boolean[] k = OthersKit.readKeys(keys);
            k[5] = down;
            OthersKit.KEYS.set(in, OthersKit.makeKeys(k));
        }
    }

    static final class Rainbow extends Mod {
        Rainbow() {
            super("rainbowui", "Rainbow colors");
        }

        @Override
        void on() {
            Draw.rainbow = true;
        }

        @Override
        void off() {
            Draw.rainbow = false;
        }

        @Override
        void tick() {
            if (!Draw.rainbow) Draw.rainbow = true;
        }
    }

    static final class SkinDerp extends Mod {
        volatile int every = 10;
        Object[] parts;
        boolean[] saved;
        int last;

        SkinDerp() {
            super("skinderp", "Skin derp");
            num("m_skinderp_delay", v -> every = (int) Math.round(OthersKit.clamp(v, 10, 40)));
        }

        @Override
        void on() throws ReflectiveOperationException {
            Object o = OthersKit.options();
            parts = (Object[]) OthersKit.PARTS.call(null);
            saved = new boolean[parts.length];
            for (int i = 0; i < parts.length; i++) saved[i] = OthersKit.PART_ON.is(o, parts[i]);
            last = OthersKit.ticks();
        }

        @Override
        void tick() throws ReflectiveOperationException {
            int now = OthersKit.ticks();
            if (now - last < Math.max(10, every)) return;
            last = now;
            Object o = OthersKit.options();
            ThreadLocalRandom r = ThreadLocalRandom.current();
            for (Object part : parts) OthersKit.SET_PART.call(o, part, r.nextBoolean());
            OthersKit.BROADCAST.call(o);
        }

        @Override
        void off() throws ReflectiveOperationException {
            Object o = OthersKit.options();
            if (o == null || parts == null) return;
            for (int i = 0; i < parts.length; i++) OthersKit.SET_PART.call(o, parts[i], saved[i]);
            if (OthersKit.player() != null) OthersKit.BROADCAST.call(o);
            parts = null;
        }
    }
}
