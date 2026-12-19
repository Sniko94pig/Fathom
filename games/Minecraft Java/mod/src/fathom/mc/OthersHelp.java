package fathom.mc;

import java.util.HashMap;
import java.util.Iterator;
import java.util.Locale;
import java.util.Map;

final class OthersHelp {
    private OthersHelp() {
    }

    static int enchantSum(Object stack) throws ReflectiveOperationException {
        Object e = OthersKit.ST_GET.call(stack, OthersKit.ENCHANTMENTS.get());
        if (e == null) return 0;
        int sum = 0;
        for (Object h : (Iterable<?>) OthersKit.ENCH_KEYS.call(e)) sum += R.i(OthersKit.ENCH_LEVEL.call(e, h));
        return sum;
    }

    static int bestRod(Object p) throws ReflectiveOperationException {
        Object rod = OthersKit.ROD.get();
        int best = -1;
        double top = -1;
        int sel = OthersKit.selected(p);
        for (int i = 0; i < 9; i++) {
            Object st = OthersKit.stack(p, i);
            if (OthersKit.none(st) || OthersKit.itemOf(st) != rod) continue;
            int max = R.i(OthersKit.ST_MAX_DAMAGE.call(st));
            int left = max - R.i(OthersKit.ST_DAMAGE.call(st));
            if (max > 0 && left <= 2) continue;
            double score = enchantSum(st) * 1000.0 + left + (i == sel ? 0.5 : 0);
            if (score > top) {
                top = score;
                best = i;
            }
        }
        return best;
    }

    static final class AutoFish extends Mod {
        int castAt = -1000, reelAt = -1000, dryTicks;
        volatile int caught;
        volatile String shown;

        AutoFish() {
            super("autofish", "Auto fish");
        }

        @Override
        void on() {
            castAt = -1000;
            reelAt = -1000;
            caught = 0;
            shown = null;
        }

        private void use(Object p, int now) throws ReflectiveOperationException {
            OthersKit.use(p);
            castAt = now;
        }

        @Override
        void tick() throws ReflectiveOperationException {
            Object p = OthersKit.player();
            if (p == null) return;
            int now = OthersKit.ticks();
            Object hook = OthersKit.FISHING.of(p);
            if (hook == null) {
                if (OthersKit.screen() != null || now - reelAt < 15 || now - castAt < 15) return;
                int rod = bestRod(p);
                if (rod < 0) {
                    shown = "Put a fishing rod in your hotbar";
                    return;
                }
                shown = caught > 0 ? "Reeled in " + caught + " times" : "Fishing";
                OthersKit.select(p, rod);
                use(p, now);
                dryTicks = 0;
                return;
            }
            if (now - castAt < 10 || now - reelAt < 10) return;
            if (OthersKit.itemOf(OthersKit.MAIN_ITEM.call(p)) != OthersKit.ROD.get()) return;
            boolean bite = OthersKit.BITING.b(hook);
            boolean hooked = OthersKit.HOOKED_IN.call(hook) != null;
            dryTicks = OthersKit.IN_WATER.is(hook) ? 0 : dryTicks + 1;
            if (bite || hooked || dryTicks > 100 || now - castAt > 1200) {
                if (bite) caught++;
                OthersKit.use(p);
                reelAt = now;
            }
        }

        @Override
        String text() {
            return live ? shown : null;
        }
    }

    static final class FeedAura extends Mod {
        final Map<Integer, Integer> fed = new HashMap<>();
        volatile int count;
        int last;

        FeedAura() {
            super("feedaura", "Feed aura");
        }

        @Override
        void on() {
            fed.clear();
            count = 0;
        }

        static boolean wants(Object e, Object food) throws ReflectiveOperationException {
            if (!OthersKit.ANIMAL.has(e) || OthersKit.dead(e) || OthersKit.BABY.is(e)) return false;
            if (OthersKit.TAMABLE.has(e) && !OthersKit.IS_TAME.is(e)) return false;
            if (OthersKit.HORSE.has(e) && !OthersKit.IS_TAMED.is(e)) return false;
            return OthersKit.IS_FOOD.is(e, food);
        }

        @Override
        void tick() throws ReflectiveOperationException {
            int now = OthersKit.ticks();
            if (now - last < 4) return;
            Object p = OthersKit.player();
            if (p == null || OthersKit.screen() != null) return;
            Object food = OthersKit.MAIN_ITEM.call(p);
            if (OthersKit.none(food)) return;
            Iterator<Map.Entry<Integer, Integer>> it = fed.entrySet().iterator();
            while (it.hasNext())
                if (now - it.next().getValue() > 600) it.remove();
            double reach = Math.min(4.5, OthersKit.ENTITY_REACH.num(p));
            Object best = null;
            double near = reach;
            for (Object e : OthersKit.near(p, reach + 1)) {
                if (fed.containsKey(R.i(OthersKit.GET_ID.call(e))) || !wants(e, food)) continue;
                double d = OthersKit.DIST.num(p, e);
                if (d <= near) {
                    near = d;
                    best = e;
                }
            }
            if (best == null) return;
            last = now;
            double h = OthersKit.BB_HEIGHT.num(best);
            Object at = OthersKit.VEC_NEW.make(OthersKit.GX.num(best), OthersKit.GY.num(best) + h / 2, OthersKit.GZ.num(best));
            OthersKit.GM_INTERACT.call(OthersKit.game(), p, best, OthersKit.ENTITY_HIT.make(best, at), OthersKit.MAIN.get());
            OthersKit.SWING.call(p, OthersKit.MAIN.get());
            fed.put(R.i(OthersKit.GET_ID.call(best)), now);
            count++;
        }

        @Override
        String text() {
            return live && count > 0 ? "Fed " + count + (count == 1 ? " animal" : " animals") : null;
        }
    }

    static final class AntiAfk extends Mod {
        volatile double delay = 30;
        int idleSince, step = -1;

        AntiAfk() {
            super("antiafk", "Anti AFK");
            steers = true;
            num("m_antiafk_delay", v -> delay = OthersKit.clamp(v, 5, 120));
        }

        @Override
        void on() {
            idleSince = OthersKit.ticks();
            step = -1;
        }

        static boolean[] plan(int step) {
            boolean[] k = new boolean[7];
            if (step < 3) k[0] = true;
            else if (step == 3) k[4] = true;
            else if (step < 7) k[1] = true;
            return k;
        }

        @Override
        void input(Object in) throws ReflectiveOperationException {
            int now = OthersKit.ticks();
            boolean[] k = OthersKit.readKeys(OthersKit.KEYS.of(in));
            boolean busy = k[0] || k[1] || k[2] || k[3] || k[4];
            if (step < 0) {
                if (busy) idleSince = now;
                if (now - idleSince >= delay * 20) step = 0;
                return;
            }
            if (step >= 8) {
                step = -1;
                idleSince = now;
                return;
            }
            boolean[] want = plan(step++);
            OthersKit.KEYS.set(in, OthersKit.makeKeys(want));
            float y = (want[0] ? 1f : 0f) - (want[1] ? 1f : 0f);
            OthersKit.MOVE.set(in, OthersKit.VEC2_NEW.make(0f, y));
        }

        @Override
        String text() {
            return live ? "Moves after " + Math.round(delay) + " s of standing still" : null;
        }
    }

    static String[] wanted(String text) {
        String t = text == null ? "" : text.trim().toLowerCase(Locale.ROOT);
        if (t.startsWith("minecraft:")) t = t.substring(10);
        String[] w = t.split("\\s+");
        int level = 0;
        int end = w.length;
        if (end > 1) {
            int n = roman(w[end - 1]);
            if (n > 0) {
                level = n;
                end--;
            }
        }
        StringBuilder b = new StringBuilder();
        for (int i = 0; i < end; i++) {
            if (w[i].isEmpty()) continue;
            if (b.length() > 0) b.append('_');
            b.append(w[i]);
        }
        return new String[] {b.toString(), String.valueOf(level)};
    }

    static int roman(String s) {
        if (s.matches("\\d{1,3}")) return Integer.parseInt(s);
        switch (s) {
            case "i":
                return 1;
            case "ii":
                return 2;
            case "iii":
                return 3;
            case "iv":
                return 4;
            case "v":
                return 5;
            default:
                return 0;
        }
    }

    static String bookMatch(Object offers, String name, int level) throws ReflectiveOperationException {
        Object book = OthersKit.ENCHANTED_BOOK.get();
        for (Object offer : (Iterable<?>) offers) {
            Object result = OthersKit.OFFER_RESULT.call(offer);
            if (OthersKit.none(result) || OthersKit.itemOf(result) != book) continue;
            Object stored = OthersKit.ST_GET.call(result, OthersKit.STORED_ENCHANTMENTS.get());
            if (stored == null) continue;
            for (Object h : (Iterable<?>) OthersKit.ENCH_KEYS.call(stored)) {
                int lv = R.i(OthersKit.ENCH_LEVEL.call(stored, h));
                if (OthersKit.key(h).equals(name) && lv >= level) {
                    Object cost = OthersKit.OFFER_COST.call(offer);
                    return name.replace('_', ' ') + " " + lv + " for " + OthersKit.count(cost) + " emeralds";
                }
            }
        }
        return null;
    }

    static final class AutoLibrarian extends Mod {
        static final int FIND = 0, TALK = 1, OFFERS = 2, BREAK = 3, PICKUP = 4, JOBLESS = 5, PLACE = 6, JOB = 7;
        volatile String book = "mending";
        volatile int tries;
        int state, since, wait, placeTries;
        Object villager;
        Object[] held;
        int[] lectern;
        boolean breaking;

        AutoLibrarian() {
            super("autolibrarian", "Auto librarian");
            words("m_autolibrarian_book", s -> book = s.trim().isEmpty() ? "mending" : s);
        }

        @Override
        void on() {
            state = FIND;
            villager = null;
            lectern = null;
            tries = 0;
            wait = 0;
            breaking = false;
            held = null;
        }

        @Override
        void off() throws ReflectiveOperationException {
            Object g = OthersKit.game();
            if (breaking && g != null && held != null) {
                restore(g);
                OthersKit.GM_STOP.call(g);
            }
            breaking = false;
            held = null;
            villager = null;
        }

        private void save(Object g) throws ReflectiveOperationException {
            if (!OthersKit.D_ACTIVE.b(g)) {
                held = null;
                return;
            }
            held = new Object[] {OthersKit.D_ITEM.of(g), OthersKit.D_PROGRESS.f(g), OthersKit.D_TICKS.f(g)};
            OthersKit.D_ACTIVE.set(g, false);
        }

        private void restore(Object g) throws ReflectiveOperationException {
            if (held == null) return;
            OthersKit.D_POS.set(g, pos(0));
            OthersKit.D_ITEM.set(g, held[0]);
            OthersKit.D_PROGRESS.set(g, held[1]);
            OthersKit.D_TICKS.set(g, held[2]);
            OthersKit.D_ACTIVE.set(g, true);
        }

        private void go(int s, int pause) {
            state = s;
            since = OthersKit.ticks();
            wait = pause;
        }

        private boolean job(Object key) throws ReflectiveOperationException {
            Object data = OthersKit.VILLAGER_DATA.call(villager);
            return OthersKit.HOLDER_IS_KEY.is(OthersKit.PROFESSION.call(data), key);
        }

        private Object pos(int dy) throws ReflectiveOperationException {
            return OthersKit.POS_NEW.make(lectern[0], lectern[1] + dy, lectern[2]);
        }

        private Object block(int dy) throws ReflectiveOperationException {
            return OthersKit.STATE.call(OthersKit.level(), pos(dy));
        }

        private boolean isLectern() throws ReflectiveOperationException {
            return OthersKit.ST_BLOCK.call(block(0)) == OthersKit.LECTERN.get();
        }

        private int[] findLectern(Object level, Object v) throws ReflectiveOperationException {
            Object bp = OthersKit.BLOCK_POS.call(v);
            int x = R.i(OthersKit.POS_X.call(bp)), y = R.i(OthersKit.POS_Y.call(bp)), z = R.i(OthersKit.POS_Z.call(bp));
            Object want = OthersKit.LECTERN.get();
            int[] best = null;
            int bestD = Integer.MAX_VALUE;
            for (int dx = -3; dx <= 3; dx++)
                for (int dy = -2; dy <= 2; dy++)
                    for (int dz = -3; dz <= 3; dz++) {
                        Object st = OthersKit.STATE.call(level, OthersKit.POS_NEW.make(x + dx, y + dy, z + dz));
                        if (OthersKit.ST_BLOCK.call(st) != want) continue;
                        int d = dx * dx + dy * dy + dz * dz;
                        if (d < bestD) {
                            bestD = d;
                            best = new int[] {x + dx, y + dy, z + dz};
                        }
                    }
            return best;
        }

        private double reach(Object p) throws ReflectiveOperationException {
            double dx = lectern[0] + 0.5 - OthersKit.GX.num(p), dy = lectern[1] + 0.5 - OthersKit.EYE_Y.num(p), dz = lectern[2] + 0.5 - OthersKit.GZ.num(p);
            return Math.sqrt(dx * dx + dy * dy + dz * dz);
        }

        private int lecternSlot(Object p) throws ReflectiveOperationException {
            Object item = OthersKit.LECTERN_ITEM.get();
            for (int i = 0; i < 36; i++) {
                Object st = OthersKit.stack(p, i);
                if (!OthersKit.none(st) && OthersKit.itemOf(st) == item) return i;
            }
            return -1;
        }

        private void close(Object p) throws ReflectiveOperationException {
            if (OthersKit.MERCHANT_MENU.has(OthersKit.CONTAINER_MENU.of(p))) OthersKit.CLOSE_CONTAINER.call(p);
        }

        @Override
        void tick() throws ReflectiveOperationException {
            Object p = OthersKit.player();
            Object level = OthersKit.level();
            if (p == null || level == null) return;
            int now = OthersKit.ticks();
            if (wait > 0) {
                wait--;
                return;
            }
            String[] w = wanted(book);
            if (w[0].isEmpty()) {
                stop("Auto librarian: type the book you want in Helpers settings");
                return;
            }
            if (state != FIND) {
                if (villager == null || OthersKit.dead(villager)) {
                    stop("Auto librarian stopped: the villager is gone");
                    return;
                }
                if (OthersKit.DIST.num(p, villager) > 6) {
                    stop("Auto librarian stopped: you moved away from the villager");
                    return;
                }
            }
            Object screen = OthersKit.screen();
            if (state != OFFERS && screen != null) return;
            switch (state) {
                case FIND: {
                    Object v = null;
                    double near = 5;
                    for (Object e : OthersKit.near(p, 5)) {
                        if (!OthersKit.VILLAGER.has(e) || OthersKit.dead(e) || OthersKit.BABY.is(e)) continue;
                        double d = OthersKit.DIST.num(p, e);
                        if (d <= near) {
                            near = d;
                            v = e;
                        }
                    }
                    if (v == null) {
                        stop("Auto librarian: stand next to a villager first");
                        return;
                    }
                    villager = v;
                    lectern = findLectern(level, v);
                    if (job(OthersKit.LIBRARIAN.get())) {
                        if (lectern == null) {
                            stop("Auto librarian: no lectern next to the villager");
                            return;
                        }
                        go(TALK, 0);
                    } else if (job(OthersKit.JOBLESS.get())) {
                        if (lectern == null) {
                            stop("Auto librarian: place a lectern next to the villager first");
                            return;
                        }
                        go(JOB, 0);
                    } else stop("Auto librarian: that villager already has another job");
                    return;
                }
                case TALK: {
                    double h = OthersKit.BB_HEIGHT.num(villager);
                    Object at = OthersKit.VEC_NEW.make(OthersKit.GX.num(villager), OthersKit.GY.num(villager) + h / 2, OthersKit.GZ.num(villager));
                    OthersKit.GM_INTERACT.call(OthersKit.game(), p, villager, OthersKit.ENTITY_HIT.make(villager, at), OthersKit.MAIN.get());
                    OthersKit.SWING.call(p, OthersKit.MAIN.get());
                    tries++;
                    go(OFFERS, 0);
                    return;
                }
                case OFFERS: {
                    Object menu = OthersKit.CONTAINER_MENU.of(p);
                    if (!OthersKit.MERCHANT_MENU.has(menu)) {
                        if (now - since > 60) stop("Auto librarian stopped: the villager did not show its trades");
                        return;
                    }
                    Object offers = OthersKit.OFFERS.call(menu);
                    if (((java.util.List<?>) offers).isEmpty()) {
                        if (now - since > 60) {
                            close(p);
                            stop("Auto librarian stopped: the villager has no trades");
                        }
                        return;
                    }
                    if (R.i(OthersKit.TRADER_XP.call(menu)) > 0) {
                        close(p);
                        stop("Auto librarian stopped: this villager has traded before, so its trades stay the same");
                        return;
                    }
                    String hit = bookMatch(offers, w[0], Integer.parseInt(w[1]));
                    if (hit != null) {
                        stop("Auto librarian found " + hit + " after " + tries + (tries == 1 ? " try" : " tries"));
                        return;
                    }
                    close(p);
                    go(BREAK, 20);
                    return;
                }
                case BREAK: {
                    if (!isLectern()) {
                        breaking = false;
                        held = null;
                        go(PICKUP, 10);
                        return;
                    }
                    if (reach(p) > 4.4) {
                        stop("Auto librarian stopped: move closer to the lectern");
                        return;
                    }
                    if (now - since > 200) {
                        stop("Auto librarian stopped: could not break the lectern");
                        return;
                    }
                    Object up = OthersKit.UP.get();
                    Object g = OthersKit.game();
                    if (!breaking || held == null) {
                        OthersKit.GM_START.call(g, pos(0), up);
                        breaking = true;
                    } else {
                        restore(g);
                        OthersKit.GM_CONTINUE.call(g, pos(0), up);
                    }
                    save(g);
                    OthersKit.SWING.call(p, OthersKit.MAIN.get());
                    return;
                }
                case PICKUP: {
                    int slot = lecternSlot(p);
                    if (slot < 0) {
                        if (now - since > 100) stop("Auto librarian stopped: you have no lectern to place");
                        return;
                    }
                    if (slot >= 9) {
                        if (!OthersKit.menuFree(p)) return;
                        OthersKit.click(p, OthersKit.INVENTORY_MENU.of(p), slot, OthersKit.selected(p), OthersKit.SWAP);
                        wait = 5;
                        return;
                    }
                    go(JOBLESS, 0);
                    return;
                }
                case JOBLESS: {
                    if (job(OthersKit.JOBLESS.get())) {
                        placeTries = 0;
                        go(PLACE, 10);
                    } else if (now - since > 600) stop("Auto librarian stopped: the villager kept its job");
                    return;
                }
                case PLACE: {
                    if (isLectern()) {
                        go(JOB, 0);
                        return;
                    }
                    if (!OthersKit.ST_AIR.is(block(0)) && !OthersKit.ST_REPLACE.is(block(0))) {
                        stop("Auto librarian stopped: something is in the lectern spot");
                        return;
                    }
                    if (placeTries >= 5) {
                        stop("Auto librarian stopped: could not place the lectern");
                        return;
                    }
                    int slot = lecternSlot(p);
                    if (slot < 0 || slot >= 9) {
                        go(PICKUP, 0);
                        return;
                    }
                    OthersKit.select(p, slot);
                    Object hit = OthersKit.BLOCK_HIT.make(OthersKit.VEC_NEW.make(lectern[0] + 0.5, lectern[1], lectern[2] + 0.5), OthersKit.UP.get(), pos(-1),
                            false);
                    OthersKit.GM_USE_ON.call(OthersKit.game(), p, OthersKit.MAIN.get(), hit);
                    OthersKit.SWING.call(p, OthersKit.MAIN.get());
                    placeTries++;
                    wait = 20;
                    return;
                }
                case JOB: {
                    if (job(OthersKit.LIBRARIAN.get())) go(TALK, 20);
                    else if (now - since > 600) stop("Auto librarian stopped: the villager did not take the lectern");
                    return;
                }
                default:
                    state = FIND;
            }
        }

        @Override
        String text() {
            String[] w = wanted(book);
            String b = String.join(" ", w[0].split("_")) + (w[1].equals("0") ? "" : " " + w[1]);
            return live ? "Looking for " + b + (tries > 0 ? ", try " + tries : "") : "Looks for: " + b;
        }
    }
}
