package fathom.mc;

final class FightsAura {
    private FightsAura() {
    }

    static ClickAura click;

    static void add() {
        click = new ClickAura();
        Mods.add(new KillAura());
        Mods.add(new SlowAura());
        Mods.add(new MultiAura());
        Mods.add(click);
        Mods.add(new TpAura());
        Mods.add(new TriggerBot());
    }

    abstract static class Aura extends Mod {
        volatile String shown;
        Object last;
        int lastHit = -100;

        Aura(String id, String name) {
            super(id, name);
        }

        @Override
        void on() throws Exception {
            FightsKit.load();
            shown = null;
            last = null;
        }

        @Override
        void off() {
            shown = null;
            last = null;
        }

        void mark(Object e) {
            if (e == last) return;
            last = e;
            shown = e == null ? null : "Target: " + FightsKit.label(e);
        }

        boolean ready(Object p, boolean full) throws ReflectiveOperationException {
            return full ? Fights.charged(p) : Mods.ticks - lastHit >= 2;
        }

        void strike(Object p, Object e) throws ReflectiveOperationException {
            Fights.hit(p, e);
            lastHit = Mods.ticks;
        }

        @Override
        String text() {
            return shown;
        }
    }

    static final class KillAura extends Aura {
        volatile boolean full = true;

        KillAura() {
            super("killaura", "Kill aura");
            Fights.shared(this);
            opt("m_killaura_full", v -> full = v);
        }

        @Override
        void tick() throws Exception {
            Object p = FightsKit.me();
            if (p == null || !Fights.free(p)) return;
            Object t = Fights.closest(p, Fights.reachOf(p));
            mark(t);
            if (t != null && ready(p, full)) strike(p, t);
        }
    }

    static final class SlowAura extends Aura {
        volatile double fov = 60, turn = 10;

        SlowAura() {
            super("killauralegit", "Kill aura slow");
            num("m_slowaura_fov", v -> fov = v);
            num("m_slowaura_turn", v -> turn = v);
        }

        @Override
        void tick() throws Exception {
            Object p = FightsKit.me();
            if (p == null || !Fights.free(p)) return;
            Object t = Fights.inView(p, Fights.reachOf(p), (float) fov, true);
            mark(t);
            if (t == null) return;
            float[] want = FightsKit.lookAt(p, t);
            FightsKit.face(p, want, (float) turn);
            if (FightsKit.off(p, want) <= 12f && Fights.charged(p)) strike(p, t);
        }
    }

    static final class MultiAura extends Aura {
        volatile int count = 3;

        MultiAura() {
            super("multiaura", "Multi aura");
            num("m_multiaura_count", v -> count = (int) Math.round(Math.max(2, Math.min(5, v))));
        }

        @Override
        void tick() throws Exception {
            Object p = FightsKit.me();
            if (p == null || !Fights.free(p)) return;
            java.util.List<Object> all = Fights.inReach(p, Fights.reachOf(p), count);
            mark(all.isEmpty() ? null : all.get(0));
            if (all.isEmpty() || !Fights.charged(p)) return;
            for (Object e : all) Fights.hit(p, e);
            lastHit = Mods.ticks;
        }
    }

    static final class ClickAura extends Aura {
        ClickAura() {
            super("clickaura", "Click aura");
        }

        @Override
        boolean attack(int clicks) throws Exception {
            if (clicks <= 0) return false;
            Object p = FightsKit.me();
            if (p == null || !Fights.free(p)) return false;
            Object t = Fights.closest(p, Fights.reachOf(p));
            mark(t);
            if (t == null) return false;
            strike(p, t);
            return true;
        }
    }

    static final class TpAura extends Aura {
        volatile double hop = 0.5;
        double turnAt;

        TpAura() {
            super("tpaura", "TP aura");
            need = OWN_WORLD;
            num("m_tpaura_hop", v -> hop = Math.max(0.2, Math.min(1.0, v)));
        }

        @Override
        void tick() throws Exception {
            Object p = FightsKit.me();
            if (p == null || !Fights.free(p)) return;
            Object t = Fights.closest(p, 6.0);
            mark(t);
            if (t == null) return;
            if (Mods.ticks % 4 == 0) move(p, t);
            if (Fights.usable(p, t, Fights.reachOf(p)) && Fights.charged(p)) strike(p, t);
        }

        private void move(Object p, Object t) throws ReflectiveOperationException {
            turnAt += 0.9;
            double tx = FightsKit.x(t) + Math.cos(turnAt) * 2.2, tz = FightsKit.z(t) + Math.sin(turnAt) * 2.2;
            double px = FightsKit.x(p), py = FightsKit.y(p), pz = FightsKit.z(p);
            double dx = tx - px, dz = tz - pz, len = Math.sqrt(dx * dx + dz * dz);
            if (len < 0.05) return;
            double s = Math.min(hop, len) / len;
            dx *= s;
            dz *= s;
            Object b = FightsKit.call(FightsKit.getBox, p);
            Object moved = FightsKit.make(FightsKit.aabb, FightsKit.fMinX.getDouble(b) + dx, FightsKit.fMinY.getDouble(b), FightsKit.fMinZ.getDouble(b) + dz,
                    FightsKit.fMaxX.getDouble(b) + dx, FightsKit.fMaxY.getDouble(b), FightsKit.fMaxZ.getDouble(b) + dz);
            if (!FightsKit.is(FightsKit.noCollision, FightsKit.level(), p, moved)) return;
            FightsKit.call(FightsKit.setPos, p, px + dx, py, pz + dz);
        }
    }

    static final class TriggerBot extends Aura {
        volatile boolean full = true;

        TriggerBot() {
            super("triggerbot", "Trigger bot");
            opt("m_triggerbot_full", v -> full = v);
        }

        @Override
        void tick() throws Exception {
            Object p = FightsKit.me();
            if (p == null || !Fights.free(p)) return;
            Object e = FightsKit.fPick.get(Tools.mc);
            if (!Fights.usable(p, e, Fights.reachOf(p))) {
                mark(null);
                return;
            }
            mark(e);
            if (ready(p, full)) strike(p, e);
        }
    }
}
