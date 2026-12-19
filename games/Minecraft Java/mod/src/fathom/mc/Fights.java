package fathom.mc;

import java.util.ArrayList;
import java.util.List;

final class Fights {
    static volatile boolean players = true, mobs = true, animals = false, team = true;
    static volatile double reach = 3.0;

    private Fights() {
    }

    static void add() {
        FightsAura.add();
        FightsBlast.add();
        FightsAim.add();
        FightsGear.add();
        FightsBot.add();
        FightsAlive.add();
    }

    static void shared(Mod m) {
        m.opt("m_targets_players", v -> players = v);
        m.opt("m_targets_mobs", v -> mobs = v);
        m.opt("m_targets_animals", v -> animals = v);
        m.opt("m_targets_team", v -> team = v);
        m.num("m_targets_reach", v -> reach = Math.max(1.0, Math.min(6.0, v)));
    }

    static boolean target(Object p, Object e) throws ReflectiveOperationException {
        return target(p, e, players, mobs, animals);
    }

    static boolean target(Object p, Object e, boolean pl, boolean mo, boolean an) throws ReflectiveOperationException {
        if (e == null || e == p || !FightsKit.living.isInstance(e) || FightsKit.stand.isInstance(e)) return false;
        if (!FightsKit.is(FightsKit.alive, e) || FightsKit.is(FightsKit.removed, e) || FightsKit.is(FightsKit.dying, e)) return false;
        if (e == FightsKit.call(FightsKit.vehicle, p)) return false;
        if (FightsKit.player.isInstance(e)) {
            if (!pl || FightsKit.is(FightsKit.spectator, e) || FightsKit.is(FightsKit.creative, e)) return false;
            return !(team && FightsKit.is(FightsKit.allied, p, e));
        }
        if (FightsKit.enemy.isInstance(e)) return mo;
        return an;
    }

    static double reachOf(Object p) throws ReflectiveOperationException {
        return Math.min(reach, FightsKit.num(FightsKit.entityReach, p));
    }

    static boolean free(Object p) throws ReflectiveOperationException {
        return !FightsKit.screenOpen() && !FightsKit.is(FightsKit.using, p) && !FightsKit.is(FightsKit.dying, p);
    }

    static boolean charged(Object p) throws ReflectiveOperationException {
        return FightsKit.num(FightsKit.strength, p, 0.5f) >= 1.0;
    }

    static Object closest(Object p, double range) throws ReflectiveOperationException {
        Object best = null;
        double bd = range;
        for (Object e : FightsKit.near(p, range + 3)) {
            if (!target(p, e)) continue;
            double d = FightsKit.reachTo(p, e);
            if (d <= bd) {
                bd = d;
                best = e;
            }
        }
        return best;
    }

    static List<Object> inReach(Object p, double range, int most) throws ReflectiveOperationException {
        List<Object> found = new ArrayList<>();
        List<Double> dist = new ArrayList<>();
        for (Object e : FightsKit.near(p, range + 3)) {
            if (!target(p, e)) continue;
            double d = FightsKit.reachTo(p, e);
            if (d > range) continue;
            int at = 0;
            while (at < dist.size() && dist.get(at) <= d) at++;
            found.add(at, e);
            dist.add(at, d);
        }
        while (found.size() > most) found.remove(found.size() - 1);
        return found;
    }

    static Object inView(Object p, double range, float fov, boolean seen) throws ReflectiveOperationException {
        Object best = null;
        float bestOff = fov * 0.5f;
        for (Object e : FightsKit.near(p, range + 3)) {
            if (!target(p, e) || FightsKit.reachTo(p, e) > range) continue;
            float o = FightsKit.off(p, FightsKit.lookAt(p, e));
            if (o > bestOff) continue;
            if (seen && !FightsKit.is(FightsKit.sight, p, e)) continue;
            bestOff = o;
            best = e;
        }
        return best;
    }

    static boolean usable(Object p, Object e, double range) throws ReflectiveOperationException {
        return target(p, e) && FightsKit.reachTo(p, e) <= range;
    }

    static void hit(Object p, Object e) throws ReflectiveOperationException {
        FightsGear.beforeHit(p);
        FightsKit.hitNow(p, e);
    }
}
