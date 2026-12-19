package fathom.mc;

import java.util.ArrayList;
import java.util.HashSet;
import java.util.List;
import java.util.Set;

final class OthersItems {
    static final OthersKit.S[] BAD_FOOD = {new OthersKit.S(OthersKit.ITEMS, "ROTTEN_FLESH"), new OthersKit.S(OthersKit.ITEMS, "SPIDER_EYE"),
        new OthersKit.S(OthersKit.ITEMS, "POISONOUS_POTATO"), new OthersKit.S(OthersKit.ITEMS, "PUFFERFISH"),
        new OthersKit.S(OthersKit.ITEMS, "CHORUS_FRUIT"), new OthersKit.S(OthersKit.ITEMS, "SUSPICIOUS_STEW"),
        new OthersKit.S(OthersKit.ITEMS, "GOLDEN_APPLE"), new OthersKit.S(OthersKit.ITEMS, "ENCHANTED_GOLDEN_APPLE")};

    private OthersItems() {
    }

    static List<Object> parse(String text, List<String> unknown) throws ReflectiveOperationException {
        List<Object> out = new ArrayList<>();
        if (text == null) return out;
        for (String w : text.trim().split("[\\s,;]+")) {
            if (w.isEmpty()) continue;
            Object it = OthersKit.itemByName(w);
            if (it == null) unknown.add(w);
            else if (!out.contains(it)) out.add(it);
        }
        return out;
    }

    static double foodScore(Object st) throws ReflectiveOperationException {
        if (OthersKit.none(st)) return -1;
        Object food = OthersKit.ST_GET.call(st, OthersKit.FOOD.get());
        if (food == null) return -1;
        Object it = OthersKit.itemOf(st);
        for (OthersKit.S s : BAD_FOOD)
            if (it == s.get()) return -1;
        return OthersKit.NUTRITION.num(food) + OthersKit.SATURATION.num(food);
    }

    static int bestFood(Object p) throws ReflectiveOperationException {
        int best = -1;
        double top = 0;
        for (int i = 0; i < 9; i++) {
            double s = foodScore(OthersKit.stack(p, i));
            if (s > top) {
                top = s;
                best = i;
            }
        }
        return best;
    }

    static boolean same(Object a, Object b) throws ReflectiveOperationException {
        if (R.i(OthersKit.ST_MAX.call(b)) <= 1) return OthersKit.ST_SAME_ITEM.is(null, a, b);
        return OthersKit.ST_SAME.is(null, a, b);
    }

    static final class AutoDrop extends Mod {
        volatile String list = "";
        volatile String shown;
        private String parsed;
        private final Set<Object> drop = new HashSet<>();

        AutoDrop() {
            super("autodrop", "Auto drop");
            words("m_autodrop_items", s -> list = s);
        }

        @Override
        void on() {
            parsed = null;
        }

        @Override
        void off() {
            shown = null;
        }

        private void read(String l) throws ReflectiveOperationException {
            List<String> unknown = new ArrayList<>();
            drop.clear();
            drop.addAll(parse(l, unknown));
            if (!unknown.isEmpty()) {
                shown = "Unknown item: " + String.join(", ", unknown);
                Tools.note("Auto drop: no item called " + String.join(", ", unknown));
            } else if (drop.isEmpty()) shown = "Type the items to drop in Inventory settings";
            else shown = "Drops " + drop.size() + (drop.size() == 1 ? " kind of item" : " kinds of items");
        }

        @Override
        void tick() throws ReflectiveOperationException {
            String l = list;
            if (!l.equals(parsed)) {
                parsed = l;
                read(l);
            }
            if (drop.isEmpty()) return;
            Object p = OthersKit.player();
            if (p == null || !OthersKit.menuFree(p)) return;
            Object menu = OthersKit.INVENTORY_MENU.of(p);
            int done = 0;
            for (int i = 0; i < 36 && done < 2; i++) {
                int s = i < 27 ? i + 9 : i - 27;
                Object st = OthersKit.stack(p, s);
                if (OthersKit.none(st) || !drop.contains(OthersKit.itemOf(st))) continue;
                OthersKit.click(p, menu, OthersKit.menuSlot(s), 1, OthersKit.THROW);
                done++;
            }
        }

        @Override
        String text() {
            return shown;
        }
    }

    static final class AutoEat extends Mod {
        volatile double hunger = 16;
        int slot = -1, back = -1, startedAt, last = -100;

        AutoEat() {
            super("autoeat", "Auto eat");
            num("m_autoeat_hunger", v -> hunger = OthersKit.clamp(v, 1, 19));
        }

        @Override
        void on() {
            slot = -1;
        }

        @Override
        void off() throws ReflectiveOperationException {
            finish(OthersKit.player());
        }

        private void finish(Object p) throws ReflectiveOperationException {
            if (slot < 0) return;
            OthersKit.holdUse(false);
            if (p != null && back >= 0) OthersKit.select(p, back);
            slot = -1;
            back = -1;
            last = OthersKit.ticks();
        }

        @Override
        void tick() throws ReflectiveOperationException {
            Object p = OthersKit.player();
            int now = OthersKit.ticks();
            if (p == null) {
                slot = -1;
                return;
            }
            if (slot >= 0) {
                boolean gone = foodScore(OthersKit.stack(p, slot)) < 0 || OthersKit.selected(p) != slot;
                boolean stuck = now - startedAt > 3 && !OthersKit.USING.is(p);
                if (gone || stuck || now - startedAt > 80 || OthersKit.DYING.is(p)) finish(p);
                else OthersKit.holdUse(true);
                return;
            }
            if (now - last < 10 || !OthersKit.survival(p) || OthersKit.DYING.is(p) || OthersKit.screen() != null || OthersKit.USING.is(p)) return;
            int food = R.i(OthersKit.FOOD_LEVEL.call(OthersKit.FOOD_DATA.call(p)));
            if (food > hunger || !OthersKit.CAN_EAT.is(p, false)) return;
            int best = bestFood(p);
            if (best < 0) return;
            back = OthersKit.selected(p);
            slot = best;
            startedAt = now;
            OthersKit.select(p, best);
            OthersKit.GM_USE.call(OthersKit.game(), p, OthersKit.MAIN.get());
            OthersKit.holdUse(true);
        }
    }

    static final class AutoSteal extends Mod {
        static final OthersKit.F HIT = new OthersKit.F(OthersKit.MC, "hitResult");
        static final OthersKit.M HIT_TYPE = new OthersKit.M("net.minecraft.world.phys.HitResult", "getType");
        static final OthersKit.S HIT_BLOCK = new OthersKit.S("net.minecraft.world.phys.HitResult$Type", "BLOCK");
        static final OthersKit.K BLOCK_HIT = new OthersKit.K("net.minecraft.world.phys.BlockHitResult");
        static final OthersKit.K ENTITY_HIT = new OthersKit.K("net.minecraft.world.phys.EntityHitResult");
        static final OthersKit.M HIT_POS = new OthersKit.M("net.minecraft.world.phys.BlockHitResult", "getBlockPos");
        static final OthersKit.M HIT_ENTITY = new OthersKit.M("net.minecraft.world.phys.EntityHitResult", "getEntity");
        static final OthersKit.M BLOCK_ENTITY = new OthersKit.M(OthersKit.LVL, "getBlockEntity", OthersKit.POS);
        static final OthersKit.K CONTAINER = new OthersKit.K("net.minecraft.world.Container");
        static final OthersKit.K ENDER = new OthersKit.K("net.minecraft.world.level.block.entity.EnderChestBlockEntity");
        volatile int delay = 2;
        volatile int moved;
        int menuId = -1, next, wait;
        boolean real;

        AutoSteal() {
            super("autosteal", "Auto steal");
            num("m_autosteal_delay", v -> delay = (int) Math.round(OthersKit.clamp(v, 1, 10)));
        }

        @Override
        void on() {
            menuId = -1;
            moved = 0;
            real = false;
        }

        static boolean clickedContainer() throws ReflectiveOperationException {
            Object m = Tools.mc;
            Object hit = m == null ? null : HIT.of(m);
            if (ENTITY_HIT.has(hit)) return CONTAINER.has(HIT_ENTITY.call(hit));
            if (!BLOCK_HIT.has(hit) || HIT_TYPE.call(hit) != HIT_BLOCK.get()) return false;
            Object l = OthersKit.level();
            Object be = l == null ? null : BLOCK_ENTITY.call(l, HIT_POS.call(hit));
            return CONTAINER.has(be) || ENDER.has(be);
        }

        @Override
        void tick() throws ReflectiveOperationException {
            Object p = OthersKit.player();
            if (p == null) return;
            Object menu = OthersKit.CONTAINER_MENU.of(p);
            boolean box = OthersKit.CHEST_MENU.has(menu) || OthersKit.SHULKER_MENU.has(menu);
            if (!box || !OthersKit.CONTAINER_SCREEN.has(OthersKit.screen())) {
                menuId = -1;
                return;
            }
            int id = OthersKit.MENU_ID.i(menu);
            if (id != menuId) {
                menuId = id;
                next = 0;
                wait = Math.max(2, delay);
                moved = 0;
                real = clickedContainer();
                return;
            }
            if (!real || --wait > 0) return;
            wait = delay;
            if (!OthersKit.none(OthersKit.CARRIED.call(menu))) return;
            List<?> slots = (List<?>) OthersKit.MENU_SLOTS.of(menu);
            Object own = OthersKit.inv(p);
            while (next < slots.size()) {
                Object s = slots.get(next);
                if (OthersKit.SLOT_CONTAINER.of(s) == own) {
                    next = slots.size();
                    break;
                }
                int at = next++;
                if (!OthersKit.SLOT_HAS.is(s)) continue;
                OthersKit.click(p, menu, at, 0, OthersKit.QUICK);
                moved++;
                return;
            }
        }

        @Override
        String text() {
            return live && moved > 0 ? "Moved " + moved + (moved == 1 ? " stack" : " stacks") : null;
        }
    }

    static final class AutoSwitch extends Mod {
        volatile int delay = 5;
        int last;

        AutoSwitch() {
            super("autoswitch", "Auto switch");
            num("m_autoswitch_delay", v -> delay = (int) Math.round(OthersKit.clamp(v, 1, 20)));
        }

        @Override
        void tick() throws ReflectiveOperationException {
            int now = OthersKit.ticks();
            if (now - last < delay) return;
            Object p = OthersKit.player();
            if (p == null || OthersKit.USING.is(p)) return;
            last = now;
            OthersKit.select(p, (OthersKit.selected(p) + 1) % 9);
        }
    }

    static final class Restock extends Mod {
        volatile int at = 8;
        Object like;
        int likeSlot = -1, last = -100;

        Restock() {
            super("restock", "Restock");
            num("m_restock_at", v -> at = (int) Math.round(OthersKit.clamp(v, 1, 32)));
        }

        @Override
        void on() {
            like = null;
            likeSlot = -1;
        }

        private int find(Object p, Object want) throws ReflectiveOperationException {
            for (int i = 9; i < 36; i++) {
                Object st = OthersKit.stack(p, i);
                if (!OthersKit.none(st) && same(st, want)) return i;
            }
            return -1;
        }

        private void fill(Object p, int from, int to) throws ReflectiveOperationException {
            Object menu = OthersKit.INVENTORY_MENU.of(p);
            OthersKit.click(p, menu, OthersKit.menuSlot(from), 0, OthersKit.PICKUP);
            OthersKit.click(p, menu, OthersKit.menuSlot(to), 0, OthersKit.PICKUP);
            if (!OthersKit.none(OthersKit.CARRIED.call(menu))) OthersKit.click(p, menu, OthersKit.menuSlot(from), 0, OthersKit.PICKUP);
            last = OthersKit.ticks();
        }

        @Override
        void tick() throws ReflectiveOperationException {
            Object p = OthersKit.player();
            if (p == null) return;
            int sel = OthersKit.selected(p);
            Object hand = OthersKit.stack(p, sel);
            boolean empty = OthersKit.none(hand);
            if (!empty && (sel != likeSlot || like == null || !OthersKit.ST_SAME.is(null, like, hand))) {
                like = OthersKit.ST_COPY_N.call(hand, 1);
                likeSlot = sel;
            }
            if (OthersKit.ticks() - last < 5 || !OthersKit.menuFree(p)) return;
            if (!empty) {
                int c = OthersKit.count(hand), max = R.i(OthersKit.ST_MAX.call(hand));
                if (max <= 1 || c > at || c >= max) return;
                int from = find(p, hand);
                if (from >= 0) fill(p, from, sel);
                return;
            }
            if (like == null || likeSlot != sel) return;
            int from = find(p, like);
            if (from < 0) {
                like = null;
                return;
            }
            fill(p, from, sel);
        }
    }
}
