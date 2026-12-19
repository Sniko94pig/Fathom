package fathom.mc;

import java.util.ArrayDeque;
import java.util.ArrayList;
import java.util.HashSet;
import java.util.List;
import java.util.Set;

final class DigsMine {
    static final long NONE = Long.MIN_VALUE;
    static FastBreak fast;
    static AutoTool tool;
    static VeinMiner vein;
    private static boolean toolHooked, veinHooked;

    private DigsMine() {
    }

    static void add() {
        fast = new FastBreak();
        tool = new AutoTool();
        vein = new VeinMiner();
        Mods.add(new Nuker());
        Mods.add(new NukerSlow());
        Mods.add(new NukerFast());
        Mods.add(new Kaboom());
        Mods.add(fast);
        Mods.add(new AutoMine());
        Mods.add(vein);
        Mods.add(new Tunneller());
        Mods.add(new Excavator());
        Mods.add(tool);
    }

    static int floor(double v) {
        return (int) Math.floor(v);
    }

    abstract static class Base extends Mod {
        final DigsWork.Recent tried = new DigsWork.Recent(30);
        int cursor;
        long slow = NONE;
        double credit;
        volatile String shown;

        Base(String id, String name) {
            super(id, name);
        }

        @Override
        void on() throws Exception {
            tried.clear();
            cursor = 0;
            credit = 1;
            shown = null;
        }

        @Override
        void off() throws Exception {
            DigsWork.abort(this);
            shown = null;
        }

        @Override
        boolean attack(int clicks) throws Exception {
            if (clicks > 0) Digs.remember();
            return false;
        }

        @Override
        String text() {
            String f = filtered() ? Digs.filterText() : null;
            return f != null ? f : shown;
        }

        boolean filtered() {
            return true;
        }

        boolean paused(Object p) throws ReflectiveOperationException {
            if (p == null) return true;
            if (DigsKit.attackHeld()) {
                DigsWork.drop(this);
                return true;
            }
            if (!DigsKit.mayBuild(p)) {
                shown = "You cannot break blocks here";
                return true;
            }
            return DigsKit.busy(p);
        }

        boolean fits(Object p, Object level, int x, int y, int z, double[] eye, double reach, double[] box, boolean creative)
                throws ReflectiveOperationException {
            if (DigsKit.toCell(eye[0], eye[1], eye[2], x, y, z) > reach || DigsKit.under(box, x, y, z)) return false;
            Object pos = DigsKit.pos(x, y, z);
            Object st = DigsKit.state(level, pos);
            return DigsWork.breakable(p, level, st, pos, creative) && (!filtered() || Digs.wanted(DigsKit.block(st)));
        }

        int scan(Object p, Object level, int radius, int budget, long[] out, int max, boolean instantOnly) throws ReflectiveOperationException {
            double reach = DigsKit.reach(p);
            int r = Math.max(1, Math.min(radius, (int) Math.ceil(reach)));
            int[] sh = DigsWork.shell(r);
            double[] eye = DigsKit.eye(p), box = DigsKit.box(p);
            int bx = floor(DigsKit.GX.num(p)), by = floor(DigsKit.GY.num(p) + 0.001), bz = floor(DigsKit.GZ.num(p));
            boolean creative = DigsKit.creative(p);
            int len = sh.length, n = 0;
            slow = NONE;
            if (cursor >= len) cursor = 0;
            int steps = Math.min(budget, len);
            for (int b = 0; b < steps && n < max; b++) {
                int o = sh[cursor];
                cursor = cursor + 1 >= len ? 0 : cursor + 1;
                int x = bx + DigsWork.ox(o), y = by + DigsWork.oy(o), z = bz + DigsWork.oz(o);
                if (DigsKit.toCell(eye[0], eye[1], eye[2], x, y, z) > reach || DigsKit.under(box, x, y, z)) continue;
                long k = DigsKit.key(x, y, z);
                if (tried.has(k)) continue;
                Object pos = DigsKit.pos(x, y, z);
                Object st = DigsKit.state(level, pos);
                if (!DigsWork.breakable(p, level, st, pos, creative) || filtered() && !Digs.wanted(DigsKit.block(st))) continue;
                if (creative || DigsWork.instant(p, level, st, pos)) out[n++] = k;
                else if (!instantOnly && slow == NONE) {
                    slow = k;
                    if (max == 1) break;
                }
            }
            if (n > 0 || slow != NONE) cursor = 0;
            return n;
        }

        int hit(Object p, Object game, long k) throws ReflectiveOperationException {
            int x = DigsKit.keyX(k), y = DigsKit.keyY(k), z = DigsKit.keyZ(k);
            double[] e = DigsKit.eye(p);
            int r = DigsWork.mine(this, p, game, x, y, z, DigsKit.dir(DigsKit.face(e[0], e[1], e[2], x, y, z)));
            if (r == DigsWork.FAIL || r == DigsWork.DONE) tried.add(k);
            return r;
        }

        boolean keepGoing(Object p, Object game, Object level, int radius) throws ReflectiveOperationException {
            if (!DigsWork.mining(this)) return false;
            long k = DigsWork.target();
            int x = DigsKit.keyX(k), y = DigsKit.keyY(k), z = DigsKit.keyZ(k);
            double reach = DigsKit.reach(p);
            if (fits(p, level, x, y, z, DigsKit.eye(p), Math.min(reach, radius + 0.5), DigsKit.box(p), DigsKit.creative(p))) {
                hit(p, game, k);
                shown = "Breaking " + DigsKit.name(DigsKit.stateAt(level, x, y, z));
                return true;
            }
            DigsWork.abort(this);
            return false;
        }
    }

    static final class Nuker extends Base {
        volatile int radius = 4;
        volatile double speed = 10;

        Nuker() {
            super("nuker", "Nuker");
            num("m_nuker_radius", v -> radius = (int) Math.round(Math.max(1, Math.min(6, v))));
            num("m_nuker_speed", v -> speed = Math.max(1, Math.min(20, v)));
            opt("m_nuker_lasthit", v -> Digs.lastHit = v);
            words("m_nuker_block", Digs::only);
        }

        @Override
        void tick() throws Exception {
            Object p = DigsKit.player();
            if (paused(p)) return;
            Object game = DigsKit.game(), level = DigsKit.level();
            if (keepGoing(p, game, level, radius)) return;
            credit = Math.min(1.0, credit + speed / 20.0);
            if (credit < 1.0) return;
            long[] one = new long[1];
            int n = scan(p, level, radius, 320, one, 1, false);
            long k = n > 0 ? one[0] : slow;
            if (k == NONE) {
                shown = null;
                return;
            }
            int r = hit(p, game, k);
            if (r == DigsWork.DONE || r == DigsWork.WORK) credit -= 1.0;
        }
    }

    static final class NukerSlow extends Base {
        volatile int radius = 4;
        volatile double turn = 15;
        long aim = NONE;
        int since;

        NukerSlow() {
            super("nukerlegit", "Nuker slow");
            num("m_nukerslow_radius", v -> radius = (int) Math.round(Math.max(1, Math.min(6, v))));
            num("m_nukerslow_turn", v -> turn = Math.max(5, Math.min(45, v)));
        }

        @Override
        void on() throws Exception {
            super.on();
            aim = NONE;
        }

        @Override
        void tick() throws Exception {
            Object p = DigsKit.player();
            if (paused(p)) return;
            Object game = DigsKit.game(), level = DigsKit.level();
            double reach = DigsKit.reach(p);
            double[] eye = DigsKit.eye(p), box = DigsKit.box(p);
            boolean creative = DigsKit.creative(p);
            if (aim != NONE) {
                int x = DigsKit.keyX(aim), y = DigsKit.keyY(aim), z = DigsKit.keyZ(aim);
                if (!fits(p, level, x, y, z, eye, Math.min(reach, radius + 0.5), box, creative) || Mods.ticks - since > 200) {
                    if (Mods.ticks - since > 200) tried.add(aim);
                    DigsWork.abort(this);
                    aim = NONE;
                }
            }
            if (aim == NONE) {
                aim = pick(p, level, eye, box, reach, creative);
                since = Mods.ticks;
                if (aim == NONE) {
                    shown = null;
                    return;
                }
            }
            int x = DigsKit.keyX(aim), y = DigsKit.keyY(aim), z = DigsKit.keyZ(aim);
            DigsKit.turn(p, x + 0.5, y + 0.5, z + 0.5, (float) turn);
            shown = "Breaking " + DigsKit.name(DigsKit.stateAt(level, x, y, z));
            double[] e = DigsKit.eye(p), l = DigsKit.look(p);
            Object h = DigsKit.ray(level, p, e, new double[] {e[0] + l[0] * reach, e[1] + l[1] * reach, e[2] + l[2] * reach}, false);
            if (h == null) return;
            int[] at = DigsKit.xyz(DigsKit.HIT_POS.call(h));
            if (at[0] != x || at[1] != y || at[2] != z) return;
            int r = DigsWork.mine(this, p, game, x, y, z, DigsKit.HIT_DIR.call(h));
            if (r == DigsWork.DONE || r == DigsWork.FAIL) {
                tried.add(aim);
                aim = NONE;
            }
        }

        private long pick(Object p, Object level, double[] eye, double[] box, double reach, boolean creative) throws ReflectiveOperationException {
            int r = Math.max(1, Math.min(radius, (int) Math.ceil(reach)));
            int[] sh = DigsWork.shell(r);
            int bx = floor(DigsKit.GX.num(p)), by = floor(DigsKit.GY.num(p) + 0.001), bz = floor(DigsKit.GZ.num(p));
            int looks = 0;
            if (cursor >= sh.length) cursor = 0;
            for (int b = 0; b < 320 && cursor < sh.length && looks < 12; b++) {
                int o = sh[cursor++];
                int x = bx + DigsWork.ox(o), y = by + DigsWork.oy(o), z = bz + DigsWork.oz(o);
                long k = DigsKit.key(x, y, z);
                if (tried.has(k) || !fits(p, level, x, y, z, eye, Math.min(reach, radius + 0.5), box, creative)) continue;
                looks++;
                if (!DigsKit.sees(level, p, eye, x, y, z)) continue;
                cursor = 0;
                return k;
            }
            return NONE;
        }
    }

    static final class NukerFast extends Base {
        volatile int radius = 4, count = 3;

        NukerFast() {
            super("speednuker", "Nuker fast");
            num("m_nukerfast_radius", v -> radius = (int) Math.round(Math.max(1, Math.min(6, v))));
            num("m_nukerfast_count", v -> count = (int) Math.round(Math.max(1, Math.min(6, v))));
        }

        @Override
        void tick() throws Exception {
            Object p = DigsKit.player();
            if (paused(p)) return;
            Object game = DigsKit.game(), level = DigsKit.level();
            if (keepGoing(p, game, level, radius)) return;
            long[] keys = new long[6];
            int n = scan(p, level, radius, 480, keys, Math.min(6, count), false);
            if (n > 0) {
                for (int i = 0; i < n; i++)
                    if (hit(p, game, keys[i]) == DigsWork.WAIT) break;
                shown = "Breaking " + n + " at once";
                return;
            }
            if (slow == NONE) {
                shown = null;
                return;
            }
            hit(p, game, slow);
        }
    }

    static final class Kaboom extends Base {
        volatile int radius = 3;
        final List<Long> todo = new ArrayList<>();
        int at, broke;

        Kaboom() {
            super("kaboom", "Kaboom");
            num("m_kaboom_radius", v -> radius = (int) Math.round(Math.max(1, Math.min(5, v))));
        }

        @Override
        boolean filtered() {
            return false;
        }

        @Override
        void on() throws Exception {
            super.on();
            todo.clear();
            at = 0;
            broke = 0;
            Object p = DigsKit.player(), level = DigsKit.level();
            if (p == null || level == null) return;
            double reach = DigsKit.reach(p);
            double[] eye = DigsKit.eye(p), box = DigsKit.box(p);
            int bx = floor(DigsKit.GX.num(p)), by = floor(DigsKit.GY.num(p) + 0.001), bz = floor(DigsKit.GZ.num(p));
            boolean creative = DigsKit.creative(p);
            for (int o : DigsWork.shell(Math.max(1, Math.min(radius, (int) Math.ceil(reach))))) {
                int x = bx + DigsWork.ox(o), y = by + DigsWork.oy(o), z = bz + DigsWork.oz(o);
                if (!fits(p, level, x, y, z, eye, reach, box, creative)) continue;
                Object pos = DigsKit.pos(x, y, z);
                if (DigsWork.instant(p, level, DigsKit.state(level, pos), pos)) todo.add(DigsKit.key(x, y, z));
            }
            if (todo.isEmpty()) stop(name + ": nothing around you breaks in one hit");
        }

        @Override
        String text() {
            return todo.isEmpty() ? null : (todo.size() - at) + " blocks to go";
        }

        @Override
        void tick() throws Exception {
            Object p = DigsKit.player();
            if (paused(p) || !want) return;
            Object game = DigsKit.game(), level = DigsKit.level();
            int done = 0;
            while (at < todo.size() && done < 4) {
                long k = todo.get(at++);
                int x = DigsKit.keyX(k), y = DigsKit.keyY(k), z = DigsKit.keyZ(k);
                Object pos = DigsKit.pos(x, y, z);
                Object st = DigsKit.state(level, pos);
                if (DigsKit.air(st) || !DigsWork.instant(p, level, st, pos)) continue;
                double[] e = DigsKit.eye(p);
                if (DigsKit.toCell(e[0], e[1], e[2], x, y, z) > DigsKit.reach(p)) continue;
                int r = DigsWork.mine(this, p, game, x, y, z, DigsKit.dir(DigsKit.face(e[0], e[1], e[2], x, y, z)));
                if (r == DigsWork.WAIT) {
                    at--;
                    break;
                }
                if (r == DigsWork.DONE) broke++;
                done++;
            }
            if (at >= todo.size()) stop(name + " broke " + broke + " blocks");
        }
    }

    static final class FastBreak extends Mod {
        volatile boolean early;
        volatile double at = 85;

        FastBreak() {
            super("fastbreak", "Fast break");
            opt("m_fastbreak_early", v -> early = v);
            num("m_fastbreak_finish", v -> at = Math.max(70, Math.min(95, v)));
        }

        float finishAt() {
            return early ? (float) (at / 100.0) : 1f;
        }

        @Override
        void on() {
            DigsWork.noDelay = true;
            DigsWork.finish = finishAt();
        }

        @Override
        void off() {
            DigsWork.noDelay = false;
            DigsWork.finish = 1f;
        }

        @Override
        void start() throws Exception {
            Object game = DigsKit.game();
            if (game == null) return;
            float f = finishAt();
            DigsWork.noDelay = true;
            DigsWork.finish = f;
            if (DigsKit.D_DELAY.i(game) > 0) DigsKit.D_DELAY.set(game, 0);
            if (f < 1f && DigsKit.D_ACTIVE.b(game) && DigsKit.D_PROGRESS.f(game) >= f) DigsKit.D_PROGRESS.set(game, 1f);
        }
    }

    static final class AutoMine extends Mod {
        volatile String shown;

        AutoMine() {
            super("automine", "Auto mine");
        }

        @Override
        void off() throws Exception {
            DigsWork.abort(this);
            shown = null;
        }

        @Override
        String text() {
            return shown;
        }

        @Override
        void tick() throws Exception {
            Object p = DigsKit.player();
            if (p == null) return;
            if (DigsKit.attackHeld()) {
                DigsWork.drop(this);
                return;
            }
            if (DigsKit.busy(p)) return;
            Object h = DigsKit.hitResult();
            Object level = DigsKit.level();
            if (h == null || !DigsKit.mayBuild(p)) {
                DigsWork.abort(this);
                shown = null;
                return;
            }
            Object pos = DigsKit.HIT_POS.call(h);
            Object st = DigsKit.state(level, pos);
            if (!DigsWork.breakable(p, level, st, pos, DigsKit.creative(p))) {
                DigsWork.abort(this);
                return;
            }
            int[] a = DigsKit.xyz(pos);
            shown = "Breaking " + DigsKit.name(st);
            DigsWork.mine(this, p, DigsKit.game(), a[0], a[1], a[2], DigsKit.HIT_DIR.call(h));
        }
    }

    static String kind(Object st) throws ReflectiveOperationException {
        if (DigsKit.air(st)) return null;
        String id = DigsKit.path(DigsKit.id(DigsKit.block(st)));
        if (id.endsWith("_ore") || id.equals("ancient_debris")) return id.startsWith("deepslate_") ? id.substring(10) : id;
        return DigsKit.tagged(st, DigsKit.LOGS) ? id : null;
    }

    static final class VeinMiner extends Base {
        volatile int max = 24;
        final ArrayDeque<Long> frontier = new ArrayDeque<>();
        final ArrayDeque<Long> todo = new ArrayDeque<>();
        final Set<Long> seen = new HashSet<>();
        String kindNow;
        int found;
        long current = NONE;
        volatile boolean waiting;

        VeinMiner() {
            super("veinminer", "Vein miner");
            num("m_veinminer_max", v -> max = (int) Math.round(Math.max(2, Math.min(64, v))));
        }

        @Override
        void on() throws Exception {
            super.on();
            reset();
            if (!veinHooked) {
                veinHooked = true;
                Hooks.listen("net.fabricmc.fabric.api.event.client.player.ClientPlayerBlockBreakEvents", "AFTER", null, a -> {
                    VeinMiner v = vein;
                    if (v != null && v.live && !DigsWork.ours && a.length >= 4) v.seed(a[2], a[3]);
                    return null;
                });
            }
        }

        @Override
        void off() throws Exception {
            super.off();
            reset();
        }

        void reset() {
            frontier.clear();
            todo.clear();
            seen.clear();
            kindNow = null;
            found = 0;
            current = NONE;
        }

        @Override
        boolean attack(int clicks) {
            return false;
        }

        @Override
        boolean filtered() {
            return false;
        }

        @Override
        String text() {
            if (kindNow == null) return null;
            int left = todo.size() + (current != NONE ? 1 : 0);
            if (left == 0 && frontier.isEmpty()) return null;
            return waiting ? "Let go of attack to mine the other " + left : "Mining " + left + " more";
        }

        void seed(Object pos, Object st) throws ReflectiveOperationException {
            String k = kind(st);
            if (k == null) return;
            reset();
            kindNow = k;
            int[] a = DigsKit.xyz(pos);
            long key = DigsKit.key(a[0], a[1], a[2]);
            seen.add(key);
            frontier.add(key);
        }

        @Override
        void tick() throws Exception {
            if (kindNow == null) return;
            Object p = DigsKit.player();
            Object level = DigsKit.level();
            if (p == null || level == null) return;
            int budget = 160;
            while (!frontier.isEmpty() && budget > 0 && found < max) {
                long k = frontier.poll();
                int x = DigsKit.keyX(k), y = DigsKit.keyY(k), z = DigsKit.keyZ(k);
                for (int dx = -1; dx <= 1 && found < max; dx++)
                    for (int dy = -1; dy <= 1 && found < max; dy++)
                        for (int dz = -1; dz <= 1 && found < max; dz++) {
                            if (dx == 0 && dy == 0 && dz == 0) continue;
                            long n = DigsKit.key(x + dx, y + dy, z + dz);
                            if (!seen.add(n)) continue;
                            budget--;
                            if (!kindNow.equals(kind(DigsKit.stateAt(level, x + dx, y + dy, z + dz)))) continue;
                            found++;
                            todo.add(n);
                            frontier.add(n);
                        }
            }
            if (found >= max) frontier.clear();
            waiting = DigsKit.attackHeld();
            if (paused(p)) return;
            Object game = DigsKit.game();
            double reach = DigsKit.reach(p);
            double[] eye = DigsKit.eye(p), box = DigsKit.box(p);
            for (int tries = 0; tries < 8; tries++) {
                if (current == NONE) {
                    Long next = todo.poll();
                    if (next == null) break;
                    current = next;
                }
                int x = DigsKit.keyX(current), y = DigsKit.keyY(current), z = DigsKit.keyZ(current);
                Object st = DigsKit.stateAt(level, x, y, z);
                if (!kindNow.equals(kind(st)) || DigsKit.toCell(eye[0], eye[1], eye[2], x, y, z) > reach || DigsKit.under(box, x, y, z)) {
                    if (DigsWork.mining(this)) DigsWork.abort(this);
                    current = NONE;
                    continue;
                }
                int r = DigsWork.mine(this, p, game, x, y, z, DigsKit.dir(DigsKit.face(eye[0], eye[1], eye[2], x, y, z)));
                if (r == DigsWork.DONE || r == DigsWork.FAIL) current = NONE;
                break;
            }
            if (current == NONE && todo.isEmpty() && frontier.isEmpty()) kindNow = null;
        }
    }

    static final class Tunneller extends Base {
        volatile int width = 1, height = 2;
        volatile boolean walk = true;
        int ox, oy, oz, fx, fz, rx, rz;
        boolean going;
        int lastMove, lastSpot;
        Object who;

        @Override
        boolean filtered() {
            return false;
        }

        Tunneller() {
            super("tunneller", "Tunneller");
            steers = true;
            num("m_tunneller_width", v -> width = (int) Math.round(Math.max(1, Math.min(5, v))));
            num("m_tunneller_height", v -> height = (int) Math.round(Math.max(2, Math.min(5, v))));
            opt("m_tunneller_walk", v -> walk = v);
        }

        @Override
        boolean attack(int clicks) {
            return false;
        }

        @Override
        void on() throws Exception {
            super.on();
            Object p = DigsKit.player();
            going = false;
            who = p;
            if (p == null) return;
            ox = floor(DigsKit.GX.num(p));
            oy = floor(DigsKit.GY.num(p) + 0.001);
            oz = floor(DigsKit.GZ.num(p));
            int f = DigsKit.horizontal((float) DigsKit.YAW.num(p));
            fx = DigsKit.STEP[f][0];
            fz = DigsKit.STEP[f][2];
            rx = -fz;
            rz = fx;
            lastMove = Mods.ticks;
            lastSpot = 0;
        }

        @Override
        void off() throws Exception {
            super.off();
            going = false;
            who = null;
        }

        int along(Object p) throws ReflectiveOperationException {
            return floor((DigsKit.GX.num(p) - (ox + 0.5)) * fx + (DigsKit.GZ.num(p) - (oz + 0.5)) * fz + 0.5);
        }

        @Override
        void tick() throws Exception {
            Object p = DigsKit.player();
            going = false;
            if (p == null) return;
            if (p != who) {
                stop(name + " stopped: you died or changed worlds");
                return;
            }
            double side = (DigsKit.GX.num(p) - (ox + 0.5)) * rx + (DigsKit.GZ.num(p) - (oz + 0.5)) * rz;
            if (Math.abs(side) > width / 2.0 + 1.5 || Math.abs(DigsKit.GY.num(p) - oy) > 2.5) {
                stop(name + " stopped: you left the tunnel");
                return;
            }
            if (paused(p)) return;
            Object game = DigsKit.game(), level = DigsKit.level();
            int d0 = Math.max(0, along(p));
            if (d0 != lastSpot) {
                lastSpot = d0;
                lastMove = Mods.ticks;
            }
            double reach = DigsKit.reach(p);
            double[] eye = DigsKit.eye(p);
            int lo = -(width - 1) / 2, hi = width / 2;
            int[] cols = columns(lo, hi);
            for (int d = d0; d <= d0 + 5; d++) {
                for (int h = height - 1; h >= 0; h--)
                    for (int cc : cols) {
                        int x = ox + fx * d + rx * cc, y = oy + h, z = oz + fz * d + rz * cc;
                        Object pos = DigsKit.pos(x, y, z);
                        Object st = DigsKit.state(level, pos);
                        if (DigsKit.wet(st)) {
                            stop(name + " stopped: water or lava ahead");
                            return;
                        }
                        if (DigsKit.air(st) || DigsKit.replaceable(st) && !DigsWork.breakable(p, level, st, pos, true)) continue;
                        if (DigsKit.toCell(eye[0], eye[1], eye[2], x, y, z) > reach) {
                            moveOn(level, d0);
                            return;
                        }
                        if (DigsKit.ST_HARDNESS.num(st, level, pos) < 0) {
                            stop(name + " stopped: a block in the way cannot be broken");
                            return;
                        }
                        if (!DigsWork.mining(this) && liquidNear(level, x, y, z)) {
                            stop(name + " stopped: water or lava next to the tunnel");
                            return;
                        }
                        int r = DigsWork.mine(this, p, game, x, y, z, DigsKit.dir(DigsKit.face(eye[0], eye[1], eye[2], x, y, z)));
                        if (r != DigsWork.WAIT) lastMove = Mods.ticks;
                        shown = "Digging " + (d + 1) + " blocks ahead";
                        return;
                    }
                if (d == d0 + 1 && !floorCheck(level, d)) return;
            }
            moveOn(level, d0);
        }

        static int[] columns(int lo, int hi) {
            int[] out = new int[hi - lo + 1];
            int n = 0;
            for (int a = 0; n < out.length; a++) {
                if (a >= lo && a <= hi) out[n++] = a;
                if (a > 0 && -a >= lo && -a <= hi && n < out.length) out[n++] = -a;
            }
            return out;
        }

        private void moveOn(Object level, int d0) throws ReflectiveOperationException {
            if (!walk) {
                shown = "Walk forward to dig on";
                return;
            }
            boolean open = true;
            for (int h = 0; h < 2 && open; h++) open = !DigsKit.blocksMove(DigsKit.stateAt(level, ox + fx * (d0 + 1), oy + h, oz + fz * (d0 + 1)));
            if (open && !floorCheck(level, d0 + 1)) return;
            going = open;
            if (Mods.ticks - lastMove > 200) stop(name + " stopped: it could not move on");
        }

        private boolean floorCheck(Object level, int d) throws ReflectiveOperationException {
            int x = ox + fx * d, z = oz + fz * d;
            Object below = DigsKit.stateAt(level, x, oy - 1, z);
            if (DigsKit.wet(below)) {
                stop(name + " stopped: water or lava under the tunnel");
                return false;
            }
            if (DigsKit.replaceable(below) && DigsKit.replaceable(DigsKit.stateAt(level, x, oy - 2, z))) {
                stop(name + " stopped: there is a drop ahead");
                return false;
            }
            return true;
        }

        private boolean liquidNear(Object level, int x, int y, int z) throws ReflectiveOperationException {
            for (int[] s : DigsKit.STEP)
                if (DigsKit.wet(DigsKit.stateAt(level, x + s[0], y + s[1], z + s[2]))) return true;
            return false;
        }

        @Override
        void input(Object in) throws Exception {
            Object p = DigsKit.player();
            if (!going || p == null || DigsKit.INPUT.of(p) != in) return;
            double cx = ox + 0.5, cz = oz + 0.5;
            double side = (DigsKit.GX.num(p) - cx) * rx + (DigsKit.GZ.num(p) - cz) * rz;
            double pull = Math.max(-0.6, Math.min(0.6, -side * 2));
            DigsKit.walk(in, (float) DigsKit.YAW.num(p), fx + rx * pull, fz + rz * pull, false);
        }
    }

    static final class Excavator extends Base {
        volatile double speed = 10;
        int[] lo, hi;
        int count, scanAt, remaining = -1, regionAt;
        long regionKey = NONE;
        boolean far;

        @Override
        boolean filtered() {
            return false;
        }

        Excavator() {
            super("excavator", "Excavator");
            draws = true;
            num("m_excavator_speed", v -> speed = Math.max(1, Math.min(20, v)));
            act("m_excavator_corner1", () -> corner(1));
            act("m_excavator_corner2", () -> corner(2));
        }

        private static void corner(int which) {
            try {
                Edit.corner(which);
            } catch (ReflectiveOperationException e) {
                Tools.problem(e);
            }
        }

        @Override
        boolean attack(int clicks) {
            return false;
        }

        @Override
        String text() {
            if (lo == null) return null;
            if (remaining < 0) return "Counting blocks";
            return remaining + " blocks left" + (far ? ", walk closer" : "");
        }

        @Override
        void on() throws Exception {
            super.on();
            lo = hi = null;
            remaining = -1;
            count = 0;
            scanAt = 0;
            regionAt = 0;
            regionKey = NONE;
            int[] a = Edit.c1, b = Edit.c2;
            if (a == null || b == null) {
                stop(name + ": set Corner 1 and Corner 2 first, in the Excavator settings or in WorldEdit");
                return;
            }
            Object level = DigsKit.level();
            Object here = level == null ? null : DigsKit.DIMENSION.call(level);
            if (Edit.dim1 != here || Edit.dim2 != here) {
                stop(name + ": your corners are in another dimension");
                return;
            }
            int[] l = {Math.min(a[0], b[0]), Math.min(a[1], b[1]), Math.min(a[2], b[2])};
            int[] h = {Math.max(a[0], b[0]), Math.max(a[1], b[1]), Math.max(a[2], b[2])};
            if ((long) (h[0] - l[0] + 1) * (h[1] - l[1] + 1) * (h[2] - l[2] + 1) > 1_000_000L) {
                stop(name + ": the box is too big, at most 1,000,000 blocks");
                return;
            }
            lo = l;
            hi = h;
        }

        @Override
        void tick() throws Exception {
            if (lo == null) return;
            Object p = DigsKit.player();
            Object level = DigsKit.level();
            if (p == null || level == null) return;
            count(p, level);
            if (!want || paused(p)) return;
            Object game = DigsKit.game();
            double reach = DigsKit.reach(p);
            double[] eye = DigsKit.eye(p), box = DigsKit.box(p);
            boolean creative = DigsKit.creative(p);
            if (DigsWork.mining(this)) {
                long k = DigsWork.target();
                int x = DigsKit.keyX(k), y = DigsKit.keyY(k), z = DigsKit.keyZ(k);
                if (fits(p, level, x, y, z, eye, reach, box, creative)) {
                    hit(p, game, k);
                    return;
                }
                DigsWork.abort(this);
            }
            credit = Math.min(1.0, credit + speed / 20.0);
            if (credit < 1.0) return;
            long k = find(p, level, eye, box, reach, creative);
            far = k == NONE && remaining > 0;
            if (k == NONE) return;
            int r = hit(p, game, k);
            if (r == DigsWork.DONE || r == DigsWork.WORK) credit -= 1.0;
        }

        private long find(Object p, Object level, double[] eye, double[] box, double reach, boolean creative) throws ReflectiveOperationException {
            int r = (int) Math.ceil(reach);
            int x0 = Math.max(lo[0], floor(eye[0]) - r), x1 = Math.min(hi[0], floor(eye[0]) + r);
            int y0 = Math.max(lo[1], floor(eye[1]) - r), y1 = Math.min(hi[1], floor(eye[1]) + r);
            int z0 = Math.max(lo[2], floor(eye[2]) - r), z1 = Math.min(hi[2], floor(eye[2]) + r);
            if (x0 > x1 || y0 > y1 || z0 > z1) return NONE;
            long rk = DigsKit.key(x0, y0, z0) ^ DigsKit.key(x1, y1, z1) * 31;
            if (rk != regionKey) {
                regionKey = rk;
                regionAt = 0;
            }
            int w = x1 - x0 + 1, d = z1 - z0 + 1, total = w * d * (y1 - y0 + 1);
            for (int b = 0; b < 480 && regionAt < total; b++, regionAt++) {
                int i = regionAt;
                int y = y1 - i / (w * d), x = x0 + i % w, z = z0 + (i / w) % d;
                if (tried.has(DigsKit.key(x, y, z))) continue;
                if (fits(p, level, x, y, z, eye, reach, box, creative)) return DigsKit.key(x, y, z);
            }
            if (regionAt >= total) regionAt = 0;
            return NONE;
        }

        private void count(Object p, Object level) throws ReflectiveOperationException {
            int w = hi[0] - lo[0] + 1, d = hi[2] - lo[2] + 1;
            long total = (long) w * d * (hi[1] - lo[1] + 1);
            for (int b = 0; b < 2048; b++) {
                if (scanAt >= total) {
                    remaining = count;
                    count = 0;
                    scanAt = 0;
                    if (remaining == 0) stop(name + " cleared the box");
                    return;
                }
                int i = scanAt++;
                int y = lo[1] + i / (w * d), x = lo[0] + i % w, z = lo[2] + (i / w) % d;
                Object pos = DigsKit.pos(x, y, z);
                Object st = DigsKit.state(level, pos);
                if (DigsWork.breakable(p, level, st, pos, true)) count++;
            }
        }

        @Override
        void frame(Draw d) {
            int[] a = lo, b = hi;
            if (a == null || b == null || Tools.where == Tools.OWN) return;
            d.box(a[0], a[1], a[2], b[0] + 1, b[1] + 1, b[2] + 1, 0xFFD24AFF, Draw.EDGES);
        }
    }

    static final class AutoTool extends Mod {
        volatile boolean back = true;
        int orig = -1, chose = -1, lastUse;

        AutoTool() {
            super("autotool", "Auto tool");
            opt("m_autotool_back", v -> back = v);
        }

        @Override
        void on() throws Exception {
            orig = -1;
            chose = -1;
            if (!toolHooked) {
                toolHooked = true;
                Hooks.listen("net.fabricmc.fabric.api.event.player.AttackBlockCallback", "EVENT", DigsKit.PASS.get(), a -> {
                    AutoTool t = tool;
                    if (t != null && t.live && a.length >= 4) t.pick(a[0], a[3]);
                    return null;
                });
            }
        }

        @Override
        void off() throws Exception {
            Object p = DigsKit.player();
            if (p != null && orig >= 0 && back && DigsKit.selected(p) == chose) DigsKit.select(p, orig);
            orig = -1;
            chose = -1;
        }

        void pick(Object who, Object pos) throws ReflectiveOperationException {
            Object p = DigsKit.player();
            if (p == null || who != p || pos == null || DigsKit.creative(p)) return;
            Object level = DigsKit.level();
            Object st = DigsKit.state(level, pos);
            if (DigsKit.air(st)) return;
            lastUse = Mods.ticks;
            int cur = DigsKit.selected(p);
            int best = best(p, st, cur);
            if (best < 0 || best == cur) return;
            if (orig < 0 || DigsKit.selected(p) != chose) orig = cur;
            DigsKit.select(p, best);
            chose = best;
            DigsKit.sync();
        }

        static int best(Object p, Object st, int cur) throws ReflectiveOperationException {
            boolean needs = DigsKit.ST_CORRECT.is(st);
            int pick = -1;
            double top = score(DigsKit.stack(p, cur), st, needs);
            for (int i = 0; i < 9; i++) {
                Object s = DigsKit.stack(p, i);
                if (i == cur || DigsKit.none(s) || worn(s)) continue;
                double v = score(s, st, needs);
                if (v > top + 1e-6) {
                    top = v;
                    pick = i;
                }
            }
            return pick;
        }

        static double score(Object s, Object st, boolean needs) throws ReflectiveOperationException {
            if (DigsKit.none(s)) return 1.0;
            double v = DigsKit.STACK_SPEED.num(s, st);
            return needs && DigsKit.STACK_CORRECT.is(s, st) ? v + 0.5 : v;
        }

        static boolean worn(Object s) throws ReflectiveOperationException {
            return DigsKit.STACK_DAMAGEABLE.is(s) && DigsKit.STACK_MAX_DAMAGE.i(s) - DigsKit.STACK_DAMAGE.i(s) <= 1;
        }

        @Override
        void tick() throws Exception {
            if (orig < 0) return;
            Object p = DigsKit.player();
            if (p == null) return;
            if (DigsKit.selected(p) != chose) {
                orig = -1;
                return;
            }
            if (!back || DigsKit.attackHeld() || DigsWork.anyActive() || Mods.ticks - lastUse < 10) return;
            Object game = DigsKit.game();
            if (game != null && DigsKit.D_ACTIVE.b(game)) return;
            DigsKit.select(p, orig);
            orig = -1;
            chose = -1;
        }
    }
}
