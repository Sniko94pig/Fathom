package fathom.mc;

import java.util.ArrayList;
import java.util.Collections;
import java.util.Iterator;
import java.util.List;
import java.util.Optional;
import java.util.concurrent.ThreadLocalRandom;
import java.util.stream.Stream;

final class OthersMake {
    static final String[] KINDS = {"Sword", "Axe", "Pickaxe", "Shovel", "Hoe", "Spear", "Mace", "Trident", "Bow", "Crossbow", "Fishing rod", "Shears",
        "Shield", "Elytra", "Helmet", "Chestplate", "Leggings", "Boots"};
    static final OthersKit.S[] KIND_ITEMS = {new OthersKit.S(OthersKit.ITEMS, "NETHERITE_SWORD"), new OthersKit.S(OthersKit.ITEMS, "NETHERITE_AXE"),
        new OthersKit.S(OthersKit.ITEMS, "NETHERITE_PICKAXE"), new OthersKit.S(OthersKit.ITEMS, "NETHERITE_SHOVEL"),
        new OthersKit.S(OthersKit.ITEMS, "NETHERITE_HOE"), new OthersKit.S(OthersKit.ITEMS, "NETHERITE_SPEAR"), new OthersKit.S(OthersKit.ITEMS, "MACE"),
        new OthersKit.S(OthersKit.ITEMS, "TRIDENT"), new OthersKit.S(OthersKit.ITEMS, "BOW"), new OthersKit.S(OthersKit.ITEMS, "CROSSBOW"),
        new OthersKit.S(OthersKit.ITEMS, "FISHING_ROD"), new OthersKit.S(OthersKit.ITEMS, "SHEARS"), new OthersKit.S(OthersKit.ITEMS, "SHIELD"),
        new OthersKit.S(OthersKit.ITEMS, "ELYTRA"), new OthersKit.S(OthersKit.ITEMS, "NETHERITE_HELMET"),
        new OthersKit.S(OthersKit.ITEMS, "NETHERITE_CHESTPLATE"), new OthersKit.S(OthersKit.ITEMS, "NETHERITE_LEGGINGS"),
        new OthersKit.S(OthersKit.ITEMS, "NETHERITE_BOOTS")};
    static final String[] PREFER = {"protection", "sharpness", "density", "fortune", "mending", "loyalty", "channeling", "multishot", "depth_strider"};
    static final OthersKit.S SPLASH = new OthersKit.S(OthersKit.ITEMS, "SPLASH_POTION");
    static final OthersKit.S HARM = new OthersKit.S(OthersKit.EFFECTS, "INSTANT_DAMAGE");
    static final String[] TROLL = {"NAUSEA", "SLOWNESS", "MINING_FATIGUE", "BLINDNESS", "HUNGER", "WEAKNESS", "POISON", "GLOWING", "UNLUCK", "DARKNESS"};
    static final int[] TROLL_LEVEL = {0, 2, 2, 0, 2, 1, 0, 0, 0, 0};
    static final OthersKit.S[] TROLL_EFFECTS = new OthersKit.S[TROLL.length];
    static final int KILL_LEVEL = 28;
    static final int TROLL_TIME = 3600;

    static {
        for (int i = 0; i < TROLL.length; i++) TROLL_EFFECTS[i] = new OthersKit.S(OthersKit.EFFECTS, TROLL[i]);
    }

    private OthersMake() {
    }

    static Object named(Object stack, String name) throws ReflectiveOperationException {
        Object text = OthersKit.LITERAL.call(null, name);
        OthersKit.ST_SET.call(stack, OthersKit.CUSTOM_NAME.get(), text);
        return stack;
    }

    static Object killPotion() throws ReflectiveOperationException {
        Object stack = OthersKit.STACK_NEW.make(SPLASH.get());
        Object effect = OthersKit.EFFECT_NEW.make(HARM.get(), 1, KILL_LEVEL);
        Object contents = OthersKit.POTION_NEW.make(Optional.empty(), Optional.of(0x3F0000), Collections.singletonList(effect), Optional.empty());
        OthersKit.ST_SET.call(stack, OthersKit.POTION_CONTENTS.get(), contents);
        return named(stack, "Kill potion");
    }

    static Object trollPotion() throws ReflectiveOperationException {
        Object stack = OthersKit.STACK_NEW.make(SPLASH.get());
        List<Object> effects = new ArrayList<>();
        for (int i = 0; i < TROLL.length; i++) effects.add(OthersKit.EFFECT_NEW.make(TROLL_EFFECTS[i].get(), TROLL_TIME, TROLL_LEVEL[i]));
        Object contents = OthersKit.POTION_NEW.make(Optional.empty(), Optional.of(0x7FFF00), effects, Optional.empty());
        OthersKit.ST_SET.call(stack, OthersKit.POTION_CONTENTS.get(), contents);
        return named(stack, "Troll potion");
    }

    static int rank(String key) {
        for (int i = 0; i < PREFER.length; i++)
            if (PREFER[i].equals(key)) return i;
        return PREFER.length;
    }

    interface Fits {
        boolean together(Object a, Object b) throws ReflectiveOperationException;
    }

    static List<Object> pick(List<Object> fits) throws ReflectiveOperationException {
        return pick(fits, (x, y) -> OthersKit.COMPATIBLE.is(null, x, y));
    }

    static List<Object> pick(List<Object> fits, Fits rule) throws ReflectiveOperationException {
        List<Object> sorted = new ArrayList<>(fits);
        List<String> keys = new ArrayList<>();
        for (Object h : sorted) keys.add(OthersKit.key(h));
        Integer[] order = new Integer[sorted.size()];
        for (int i = 0; i < order.length; i++) order[i] = i;
        java.util.Arrays.sort(order, (a, b) -> {
            int r = Integer.compare(rank(keys.get(a)), rank(keys.get(b)));
            return r != 0 ? r : keys.get(a).compareTo(keys.get(b));
        });
        List<Object> out = new ArrayList<>();
        for (Integer i : order) {
            Object h = sorted.get(i);
            boolean ok = true;
            for (Object o : out)
                if (!rule.together(h, o)) {
                    ok = false;
                    break;
                }
            if (ok) out.add(h);
        }
        return out;
    }

    static List<Object> enchantments(Object registries) throws ReflectiveOperationException {
        Object lookup = OthersKit.LOOKUP.call(registries, OthersKit.ENCH_REGISTRY.get());
        List<Object> all = new ArrayList<>();
        try (Stream<?> s = (Stream<?>) OthersKit.LIST_ELEMENTS.call(lookup)) {
            s.forEach(all::add);
        }
        return all;
    }

    static Object opItem(Object registries, int kind, int level) throws ReflectiveOperationException {
        int k = Math.max(0, Math.min(KINDS.length - 1, kind));
        Object stack = OthersKit.STACK_NEW.make(KIND_ITEMS[k].get());
        List<Object> fits = new ArrayList<>();
        for (Object h : enchantments(registries)) {
            if (OthersKit.key(h).endsWith("curse")) continue;
            if (OthersKit.CAN_ENCHANT.is(OthersKit.HOLDER_VALUE.call(h), stack)) fits.add(h);
        }
        Object m = OthersKit.MUTABLE_NEW.make(OthersKit.ENCH_EMPTY.get());
        int lv = Math.max(1, Math.min(255, level));
        for (Object h : pick(fits)) OthersKit.MUTABLE_SET.call(m, h, lv);
        OthersKit.ST_SET.call(stack, OthersKit.ENCHANTMENTS.get(), OthersKit.MUTABLE_DONE.call(m));
        return stack;
    }

    static String nameOf(Object stack) throws ReflectiveOperationException {
        Object n = OthersKit.ST_GET.call(stack, OthersKit.CUSTOM_NAME.get());
        if (n != null) return Tools.text(n);
        return Tools.text(OthersKit.HOVER_NAME.call(stack));
    }

    static void give(Object stack) throws ReflectiveOperationException {
        String name = nameOf(stack);
        Object p = OthersKit.player();
        if (p == null) return;
        if (Tools.where == Tools.OWN) {
            Object server = Tools.server();
            if (server == null) return;
            Object id = OthersKit.UUID.call(p);
            Object tag = Items.toTag(stack);
            if (tag == null) {
                Tools.note("Could not make " + name);
                return;
            }
            Runnable job = () -> {
                try {
                    Object sp = OthersKit.LIST_PLAYER.call(OthersKit.PLAYER_LIST.call(server), id);
                    if (sp == null) return;
                    Object made = Items.fromTag(tag, server);
                    if (made == null) {
                        Tools.note("Could not make " + name);
                        return;
                    }
                    boolean added = OthersKit.INV_ADD.is(OthersKit.inv(sp), made);
                    OthersKit.BROADCAST_CHANGES.call(OthersKit.CONTAINER_MENU.of(sp));
                    Tools.note(added ? "Added " + name : "Your inventory is full");
                } catch (Throwable t) {
                    Tools.problem(t);
                }
            };
            OthersKit.EXECUTE.call(server, job);
            return;
        }
        if (!Tools.gameMode.equals("creative")) {
            Tools.note("On servers this only works in Creative");
            return;
        }
        int sel = OthersKit.selected(p);
        int slot = -1;
        if (OthersKit.none(OthersKit.stack(p, sel))) slot = sel;
        for (int i = 0; i < 36 && slot < 0; i++)
            if (OthersKit.none(OthersKit.stack(p, i))) slot = i;
        if (slot < 0) {
            Tools.note("Your inventory is full");
            return;
        }
        OthersKit.INV_SET.call(OthersKit.inv(p), slot, stack);
        OthersKit.GM_CREATIVE.call(OthersKit.game(), stack, OthersKit.menuSlot(slot));
        Tools.note("Added " + name);
    }

    abstract static class Once extends Mod {
        Once(String id, String name) {
            super(id, name);
            need = CREATIVE;
        }

        abstract Object make() throws ReflectiveOperationException;

        @Override
        void on() throws ReflectiveOperationException {
            give(make());
        }

        @Override
        void tick() {
            want = false;
        }
    }

    static final class KillPotion extends Once {
        KillPotion() {
            super("killpotion", "Kill potion");
        }

        @Override
        Object make() throws ReflectiveOperationException {
            return killPotion();
        }
    }

    static final class TrollPotion extends Once {
        TrollPotion() {
            super("trollpotion", "Troll potion");
        }

        @Override
        Object make() throws ReflectiveOperationException {
            return trollPotion();
        }
    }

    static final class OpItems extends Once {
        volatile int kind;
        volatile int level = 10;

        OpItems() {
            super("opitems", "OP items");
            num("m_opitems_kind", v -> kind = (int) Math.round(OthersKit.clamp(v, 1, KINDS.length)) - 1);
            num("m_opitems_level", v -> level = (int) Math.round(OthersKit.clamp(v, 1, 255)));
        }

        @Override
        Object make() throws ReflectiveOperationException {
            Object l = OthersKit.level();
            if (l == null) throw new IllegalStateException("No world");
            return opItem(OthersKit.REGISTRIES.call(l), kind, level);
        }

        @Override
        String text() {
            return "Makes: " + KINDS[Math.max(0, Math.min(KINDS.length - 1, kind))] + ", level " + level;
        }
    }

    static final class ItemGenerator extends Mod {
        static volatile List<Object> pool;
        volatile double rate = 4;
        volatile int made;
        double due;
        int lastCount;

        ItemGenerator() {
            super("itemgenerator", "Item generator");
            need = OWN_WORLD;
            num("m_itemgen_rate", v -> rate = OthersKit.clamp(v, 1, 10));
        }

        @Override
        void on() {
            due = 0;
            made = 0;
            lastCount = 0;
            pool = null;
        }

        static List<Object> pool(Object level) throws ReflectiveOperationException {
            List<Object> p = pool;
            if (p != null) return p;
            Object features = OthersKit.FEATURES.call(level);
            Object air = OthersKit.AIR.get();
            List<Object> out = new ArrayList<>();
            try (Stream<?> s = (Stream<?>) OthersKit.REG_STREAM.call(OthersKit.ITEM_REG.get())) {
                Iterator<?> i = s.iterator();
                while (i.hasNext()) {
                    Object it = i.next();
                    if (it != air && OthersKit.ITEM_ENABLED.is(it, features)) out.add(it);
                }
            }
            pool = out;
            return out;
        }

        static void spawn(Object server, Object id, int n) {
            Runnable job = () -> {
                try {
                    Object sp = OthersKit.LIST_PLAYER.call(OthersKit.PLAYER_LIST.call(server), id);
                    if (sp == null) return;
                    Object level = OthersKit.SP_LEVEL.call(sp);
                    List<Object> items = pool(level);
                    if (items.isEmpty()) return;
                    ThreadLocalRandom r = ThreadLocalRandom.current();
                    double x = OthersKit.GX.num(sp), y = OthersKit.GY.num(sp), z = OthersKit.GZ.num(sp);
                    for (int i = 0; i < n; i++) {
                        Object st = OthersKit.STACK_NEW.make(items.get(r.nextInt(items.size())));
                        Object e = OthersKit.ITEM_ENTITY.make(level, x + r.nextDouble(-3, 3), y + 1.5, z + r.nextDouble(-3, 3), st);
                        OthersKit.PICKUP_DELAY.call(e);
                        OthersKit.ADD_ENTITY.call(level, e);
                    }
                } catch (Throwable t) {
                    Tools.problem(t);
                }
            };
            try {
                OthersKit.EXECUTE.call(server, job);
            } catch (ReflectiveOperationException e) {
                Tools.problem(e);
            }
        }

        @Override
        void tick() throws ReflectiveOperationException {
            Object p = OthersKit.player();
            Object server = Tools.server();
            if (p == null || server == null) return;
            int now = OthersKit.ticks();
            if (now % 10 == 0) {
                int c = 0;
                for (Object e : OthersKit.near(p, 16))
                    if (OthersKit.ITEM_ENTITY_CLASS.has(e)) c++;
                lastCount = c;
                if (c > 200) {
                    stop("Item generator stopped: more than 200 items lie around you");
                    return;
                }
            }
            due += rate / 20.0;
            int n = (int) due;
            if (n <= 0) return;
            due -= n;
            made += n;
            spawn(server, OthersKit.UUID.call(p), n);
        }

        @Override
        String text() {
            return live ? "Made " + made + " items, " + lastCount + " lie around you" : null;
        }
    }
}
