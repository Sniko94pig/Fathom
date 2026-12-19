package fathom.mc;

import java.lang.reflect.Method;
import java.util.List;

final class FightsBot {
    static Method players, scoreName;
    private static boolean loaded;

    private FightsBot() {
    }

    static void add() {
        Mods.add(new FightBot());
        Mods.add(new Protect());
    }

    static void load() throws ReflectiveOperationException {
        FightsKit.load();
        if (loaded) return;
        players = R.method(R.need("net.minecraft.client.multiplayer.ClientLevel"), "players");
        scoreName = R.method(FightsKit.entity, "getScoreboardName");
        loaded = true;
    }

    static double apart(Object a, Object b) throws ReflectiveOperationException {
        double dx = FightsKit.x(a) - FightsKit.x(b), dy = FightsKit.y(a) - FightsKit.y(b), dz = FightsKit.z(a) - FightsKit.z(b);
        return Math.sqrt(dx * dx + dy * dy + dz * dz);
    }

    abstract static class Walker extends Mod {
        volatile boolean walk;
        volatile String shown;

        Walker(String id, String name) {
            super(id, name);
            steers = true;
        }

        @Override
        void on() throws Exception {
            load();
            walk = false;
            shown = null;
        }

        @Override
        void off() {
            walk = false;
            shown = null;
        }

        @Override
        void input(Object in) throws Exception {
            if (!walk) return;
            Object p = FightsKit.me();
            if (p == null) return;
            boolean wet = FightsKit.is(FightsKit.water, p) || FightsKit.is(FightsKit.lava, p);
            boolean bump = FightsKit.fCollide.getBoolean(p) && FightsKit.is(FightsKit.ground, p);
            FightsKit.steer(in, true, wet || bump, true);
        }

        void fight(Object p, Object e) throws ReflectiveOperationException {
            double reach = Fights.reachOf(p);
            FightsKit.face(p, FightsKit.lookAt(p, e), 30f);
            double d = FightsKit.reachTo(p, e);
            walk = d > reach - 0.4;
            if (d <= reach && Fights.charged(p) && !FightsKit.is(FightsKit.using, p)) Fights.hit(p, e);
        }

        @Override
        String text() {
            return shown;
        }
    }

    static final class FightBot extends Walker {
        volatile double range = 16;
        Object target;
        int searchAt = -100;

        FightBot() {
            super("fightbot", "Fight bot");
            num("m_fightbot_range", v -> range = Math.max(4, Math.min(32, v)));
        }

        @Override
        void on() throws Exception {
            super.on();
            target = null;
        }

        @Override
        void tick() throws Exception {
            Object p = FightsKit.me();
            if (p == null || FightsKit.screenOpen()) {
                walk = false;
                return;
            }
            boolean keep = target != null && Fights.target(p, target) && FightsKit.reachTo(p, target) <= range * 1.25;
            if (!keep || Mods.ticks - searchAt >= 10) {
                Object found = Fights.closest(p, range);
                if (found != null || !keep) target = found;
                searchAt = Mods.ticks;
            }
            if (target == null) {
                walk = false;
                shown = "Looking for a target";
                return;
            }
            shown = "Fighting " + FightsKit.label(target);
            fight(p, target);
        }
    }

    static final class Protect extends Walker {
        volatile String who = "";
        volatile double follow = 3;
        Object friend, threat;
        int searchAt = -100;

        Protect() {
            super("protect", "Protect");
            words("m_protect_name", s -> who = s.trim());
            num("m_protect_dist", v -> follow = Math.max(2, Math.min(8, v)));
        }

        @Override
        void on() throws Exception {
            super.on();
            friend = null;
            threat = null;
        }

        @Override
        void tick() throws Exception {
            Object p = FightsKit.me();
            if (p == null || FightsKit.screenOpen()) {
                walk = false;
                return;
            }
            if (Mods.ticks - searchAt >= 10 || friend == null || !FightsKit.is(FightsKit.alive, friend)) {
                friend = findFriend(p);
                searchAt = Mods.ticks;
                if (friend != null) threat = findThreat(p, friend);
            } else if (Mods.ticks % 5 == 0 || threat != null && !stillThreat(p, threat, friend)) {
                threat = findThreat(p, friend);
            }
            if (friend == null) {
                walk = false;
                threat = null;
                shown = who.isEmpty() ? "No player nearby to protect" : "Can't see " + who;
                return;
            }
            if (threat != null) {
                shown = "Fighting " + FightsKit.label(threat);
                fight(p, threat);
                return;
            }
            shown = "Following " + FightsKit.label(friend);
            float[] want = FightsKit.lookAt(p, friend);
            FightsKit.face(p, new float[] {want[0], FightsKit.wrap((float) FightsKit.num(FightsKit.xRot, p))}, 20f);
            walk = apart(p, friend) > follow;
        }

        private Object findFriend(Object p) throws ReflectiveOperationException {
            Object best = null;
            double bd = 48;
            String name = who;
            for (Object o : (List<?>) FightsKit.call(players, FightsKit.level())) {
                if (o == p || FightsKit.is(FightsKit.spectator, o) || !FightsKit.is(FightsKit.alive, o)) continue;
                if (!name.isEmpty()) {
                    if (name.equalsIgnoreCase(String.valueOf(FightsKit.call(scoreName, o)))) return o;
                    continue;
                }
                double d = apart(p, o);
                if (d < bd) {
                    bd = d;
                    best = o;
                }
            }
            return best;
        }

        private boolean stillThreat(Object p, Object t, Object f) throws ReflectiveOperationException {
            return Fights.target(p, t, false, true, false) && apart(t, f) <= 9;
        }

        private Object findThreat(Object p, Object f) throws ReflectiveOperationException {
            Object best = null;
            double bd = 7;
            for (Object e : FightsKit.around(FightsKit.x(f), FightsKit.y(f), FightsKit.z(f), 7)) {
                if (e == f || !Fights.target(p, e, false, true, false)) continue;
                double d = apart(e, f);
                if (d < bd) {
                    bd = d;
                    best = e;
                }
            }
            return best;
        }
    }
}
