package fathom.mc;

import java.lang.reflect.Constructor;
import java.lang.reflect.Field;
import java.lang.reflect.Method;
import java.lang.reflect.RecordComponent;
import java.util.Optional;

final class FightsAlive {
    static Object TOTEM, SPLASH, HEALING, EQUIPPABLE, MODIFIERS, POTION, ARMOR, TOUGHNESS, BINDING, QUIT;
    static Object[] SOUPS;
    static Object[] ARMOR_SLOTS;
    static Method compute, slotOf, effects, effectOf, hasEnchant, respawn, levelData, hardcore, disconnect, schedule, keyDown;
    static Class<?> deathScreen;
    static Field keyUse, options;
    private static boolean loaded;

    private FightsAlive() {
    }

    static void add() {
        Mods.add(new AntiKnockback());
        Mods.add(new AutoArmor());
        Mods.add(new AutoTotem());
        Mods.add(new AutoPotion());
        Mods.add(new AutoSoup());
        Mods.add(new AutoRespawn());
        Mods.add(new AutoLeave());
    }

    static void load() throws ReflectiveOperationException {
        FightsKit.load();
        if (loaded) return;
        String items = "net.minecraft.world.item.Items";
        TOTEM = R.sget(items, "TOTEM_OF_UNDYING");
        SPLASH = R.sget(items, "SPLASH_POTION");
        SOUPS = new Object[] {R.sget(items, "MUSHROOM_STEW"), R.sget(items, "RABBIT_STEW"), R.sget(items, "BEETROOT_SOUP"), R.sget(items, "SUSPICIOUS_STEW")};
        HEALING = R.sget("net.minecraft.world.effect.MobEffects", "INSTANT_HEALTH");
        EQUIPPABLE = R.sget("net.minecraft.core.component.DataComponents", "EQUIPPABLE");
        MODIFIERS = R.sget("net.minecraft.core.component.DataComponents", "ATTRIBUTE_MODIFIERS");
        POTION = R.sget("net.minecraft.core.component.DataComponents", "POTION_CONTENTS");
        ARMOR = R.sget("net.minecraft.world.entity.ai.attributes.Attributes", "ARMOR");
        TOUGHNESS = R.sget("net.minecraft.world.entity.ai.attributes.Attributes", "ARMOR_TOUGHNESS");
        BINDING = R.sget("net.minecraft.world.item.enchantment.EnchantmentEffectComponents", "PREVENT_ARMOR_CHANGE");
        QUIT = R.sget("net.minecraft.client.multiplayer.ClientLevel", "DEFAULT_QUIT_MESSAGE");
        String slots = "net.minecraft.world.entity.EquipmentSlot";
        ARMOR_SLOTS = new Object[] {R.enumValue(slots, "HEAD"), R.enumValue(slots, "CHEST"), R.enumValue(slots, "LEGS"), R.enumValue(slots, "FEET")};
        Class<?> slot = R.need(slots);
        compute = R.method(R.need("net.minecraft.world.item.component.ItemAttributeModifiers"), "compute", R.need("net.minecraft.core.Holder"), double.class,
                slot);
        slotOf = R.method(R.need("net.minecraft.world.item.equipment.Equippable"), "slot");
        effects = R.method(R.need("net.minecraft.world.item.alchemy.PotionContents"), "getAllEffects");
        effectOf = R.method(R.need("net.minecraft.world.effect.MobEffectInstance"), "getEffect");
        hasEnchant = R.method(R.need("net.minecraft.world.item.enchantment.EnchantmentHelper"), "has", FightsKit.stack,
                R.need("net.minecraft.core.component.DataComponentType"));
        respawn = R.method(R.need("net.minecraft.client.player.LocalPlayer"), "respawn");
        Class<?> cl = R.need("net.minecraft.client.multiplayer.ClientLevel");
        levelData = R.method(cl, "getLevelData");
        hardcore = R.method(R.need("net.minecraft.client.multiplayer.ClientLevel$ClientLevelData"), "isHardcore");
        disconnect = R.method(R.need("net.minecraft.client.Minecraft"), "disconnectFromWorld", R.need("net.minecraft.network.chat.Component"));
        schedule = R.method(R.need("net.minecraft.util.thread.BlockableEventLoop"), "schedule", Runnable.class);
        keyUse = R.field(R.need("net.minecraft.client.Options"), "keyUse");
        options = R.field(R.need("net.minecraft.client.Minecraft"), "options");
        keyDown = R.method(R.need("net.minecraft.client.KeyMapping"), "setDown", boolean.class);
        deathScreen = R.need("net.minecraft.client.gui.screens.DeathScreen");
        loaded = true;
    }

    static float health(Object p) throws ReflectiveOperationException {
        return (float) FightsKit.num(FightsKit.health, p);
    }

    static boolean survival(Object p) throws ReflectiveOperationException {
        return !FightsKit.is(FightsKit.creative, p) && !FightsKit.is(FightsKit.spectator, p);
    }

    static double armorScore(Object st, Object slot) throws ReflectiveOperationException {
        if (FightsKit.none(st)) return 0;
        Object mods = FightsKit.call(FightsKit.comp, st, MODIFIERS);
        if (mods == null) return 0;
        double a = FightsKit.num(compute, mods, ARMOR, 0.0, slot), t = FightsKit.num(compute, mods, TOUGHNESS, 0.0, slot);
        return a * 10 + t;
    }

    static Object wornSlot(Object st) throws ReflectiveOperationException {
        if (FightsKit.none(st)) return null;
        Object eq = FightsKit.call(FightsKit.comp, st, EQUIPPABLE);
        return eq == null ? null : FightsKit.call(slotOf, eq);
    }

    static boolean healing(Object st) throws ReflectiveOperationException {
        if (FightsKit.itemOf(st) != SPLASH) return false;
        Object pc = FightsKit.call(FightsKit.comp, st, POTION);
        if (pc == null) return false;
        for (Object e : (Iterable<?>) FightsKit.call(effects, pc))
            if (HEALING.equals(FightsKit.call(effectOf, e))) return true;
        return false;
    }

    static boolean soup(Object st) throws ReflectiveOperationException {
        Object it = FightsKit.itemOf(st);
        for (Object s : SOUPS)
            if (it == s) return true;
        return false;
    }

    static void holdUse(boolean down) throws ReflectiveOperationException {
        Object opts = options.get(Tools.mc);
        if (opts != null) FightsKit.call(keyDown, keyUse.get(opts), down);
    }

    static final class AntiKnockback extends Mod {
        volatile int self = Integer.MIN_VALUE;
        volatile double vx, vy, vz;
        volatile double keep;
        private static Class<?> motionType, blastType;
        private static Method motionId, motionVec;
        private static Constructor<?> motionMake, blastMake;
        private static Method[] blastParts;
        private static int blastPush = -1;

        AntiKnockback() {
            super("antiknockback", "Anti knockback");
            packets = true;
            num("m_antikb_keep", v -> keep = Math.max(0, Math.min(100, v)) / 100.0);
        }

        @Override
        void on() throws Exception {
            load();
            if (motionType != null) return;
            Class<?> vec = R.need("net.minecraft.world.phys.Vec3");
            Class<?> m = R.need("net.minecraft.network.protocol.game.ClientboundSetEntityMotionPacket");
            motionId = R.method(m, "id");
            motionVec = R.method(m, "movement");
            motionMake = m.getConstructor(int.class, vec);
            Class<?> b = R.need("net.minecraft.network.protocol.game.ClientboundExplodePacket");
            RecordComponent[] parts = b.getRecordComponents();
            Method[] get = new Method[parts.length];
            Class<?>[] types = new Class<?>[parts.length];
            for (int i = 0; i < parts.length; i++) {
                get[i] = parts[i].getAccessor();
                types[i] = parts[i].getType();
                if (parts[i].getName().equals("playerKnockback")) blastPush = i;
            }
            if (blastPush < 0) throw new NoSuchFieldException("playerKnockback");
            blastParts = get;
            blastMake = b.getDeclaredConstructor(types);
            blastType = b;
            motionType = m;
        }

        @Override
        void tick() throws Exception {
            Object p = FightsKit.me();
            if (p == null) {
                self = Integer.MIN_VALUE;
                return;
            }
            self = R.i(FightsKit.call(FightsKit.getId, p));
            double[] v = FightsKit.vel(p);
            vx = v[0];
            vy = v[1];
            vz = v[2];
        }

        @Override
        Object in(Object packet) throws Exception {
            Class<?> mt = motionType, bt = blastType;
            if (mt == null || bt == null) return packet;
            double k = keep;
            if (mt.isInstance(packet)) {
                int id = R.i(FightsKit.call(motionId, packet));
                if (id != self) return packet;
                if (k <= 0) return null;
                Object mv = FightsKit.call(motionVec, packet);
                double mx = FightsKit.fVx.getDouble(mv), my = FightsKit.fVy.getDouble(mv), mz = FightsKit.fVz.getDouble(mv);
                double cx = vx, cy = vy, cz = vz;
                return FightsKit.make(motionMake, id, FightsKit.vec(cx + (mx - cx) * k, cy + (my - cy) * k, cz + (mz - cz) * k));
            }
            if (bt.isInstance(packet)) {
                Object[] args = new Object[blastParts.length];
                for (int i = 0; i < args.length; i++) args[i] = FightsKit.call(blastParts[i], packet);
                Optional<?> push = (Optional<?>) args[blastPush];
                if (push == null || !push.isPresent()) return packet;
                Object v = push.get();
                if (k <= 0) args[blastPush] = Optional.empty();
                else
                    args[blastPush] = Optional.of(FightsKit.vec(FightsKit.fVx.getDouble(v) * k, FightsKit.fVy.getDouble(v) * k, FightsKit.fVz.getDouble(v) * k));
                return FightsKit.make(blastMake, args);
            }
            return packet;
        }
    }

    static final class AutoArmor extends Mod {
        volatile int delay = 5;
        int last = -100;

        AutoArmor() {
            super("autoarmor", "Auto armor");
            num("m_autoarmor_delay", v -> delay = (int) Math.round(Math.max(2, Math.min(20, v))));
        }

        @Override
        void on() throws Exception {
            load();
        }

        @Override
        void tick() throws Exception {
            if (Mods.ticks - last < delay) return;
            Object p = FightsKit.me();
            if (p == null || !survival(p) || FightsKit.is(FightsKit.dying, p) || !FightsKit.menuFree(p)) return;
            last = Mods.ticks;
            for (int a = 0; a < 4; a++) {
                Object slot = ARMOR_SLOTS[a];
                Object cur = FightsKit.call(FightsKit.bySlot, p, slot);
                double have = armorScore(cur, slot);
                boolean emptyNow = FightsKit.none(cur);
                if (!emptyNow && (have <= 0 || FightsKit.is(hasEnchant, null, cur, BINDING))) continue;
                int best = -1;
                double top = have;
                for (int i = 0; i < 36; i++) {
                    Object st = FightsKit.slot(p, i);
                    if (wornSlot(st) != slot) continue;
                    double s = armorScore(st, slot);
                    if (s > top) {
                        top = s;
                        best = i;
                    }
                }
                if (best < 0) continue;
                int from = FightsKit.menuSlot(best);
                if (emptyNow) FightsKit.clickSlot(p, from, 0, FightsKit.QUICK);
                else {
                    FightsKit.clickSlot(p, from, 0, FightsKit.PICKUP);
                    FightsKit.clickSlot(p, 5 + a, 0, FightsKit.PICKUP);
                    FightsKit.clickSlot(p, from, 0, FightsKit.PICKUP);
                }
                last = Mods.ticks;
                return;
            }
        }
    }

    static final class AutoTotem extends Mod {
        int last = -100;
        volatile String shown;

        AutoTotem() {
            super("autototem", "Auto totem");
        }

        @Override
        void on() throws Exception {
            load();
            shown = null;
        }

        @Override
        void off() {
            shown = null;
        }

        @Override
        void tick() throws Exception {
            if (Mods.ticks - last < 3) return;
            Object p = FightsKit.me();
            if (p == null || !survival(p) || FightsKit.is(FightsKit.dying, p)) return;
            if (FightsKit.itemOf(FightsKit.call(FightsKit.offHand, p)) == TOTEM) {
                shown = null;
                return;
            }
            if (!FightsKit.menuFree(p)) return;
            int found = -1;
            for (int i = 9; i < 36 && found < 0; i++)
                if (FightsKit.itemOf(FightsKit.slot(p, i)) == TOTEM) found = i;
            for (int i = 0; i < 9 && found < 0; i++)
                if (FightsKit.itemOf(FightsKit.slot(p, i)) == TOTEM) found = i;
            if (found < 0) {
                shown = "No totem left";
                return;
            }
            shown = null;
            FightsKit.clickSlot(p, FightsKit.menuSlot(found), 40, FightsKit.SWAP);
            last = Mods.ticks;
        }

        @Override
        String text() {
            return shown;
        }
    }

    static final class AutoPotion extends Mod {
        volatile double below = 10;
        int last = -100;

        AutoPotion() {
            super("autopotion", "Auto potion");
            num("m_autopotion_health", v -> below = Math.max(1, Math.min(19, v)));
        }

        @Override
        void on() throws Exception {
            load();
        }

        @Override
        void tick() throws Exception {
            if (Mods.ticks - last < 15) return;
            Object p = FightsKit.me();
            if (p == null || !survival(p) || FightsKit.is(FightsKit.dying, p) || FightsKit.screenOpen() || FightsKit.is(FightsKit.using, p)) return;
            if (health(p) > below) return;
            int found = -1;
            for (int i = 0; i < 9 && found < 0; i++)
                if (healing(FightsKit.slot(p, i))) found = i;
            if (found < 0) return;
            int now = FightsKit.selected(p);
            float pitch = (float) FightsKit.num(FightsKit.xRot, p);
            last = Mods.ticks;
            FightsKit.select(p, found);
            FightsKit.call(FightsKit.setXRot, p, 90f);
            try {
                FightsKit.call(FightsKit.use, FightsKit.game(), p, FightsKit.MAIN);
                FightsKit.call(FightsKit.swing, p, FightsKit.MAIN);
            } finally {
                FightsKit.call(FightsKit.setXRot, p, pitch);
                FightsKit.select(p, now);
            }
        }
    }

    static final class AutoSoup extends Mod {
        volatile double below = 12;
        int last = -100, startedAt, slot = -1, back = -1;

        AutoSoup() {
            super("autosoup", "Auto soup");
            num("m_autosoup_health", v -> below = Math.max(1, Math.min(19, v)));
        }

        @Override
        void on() throws Exception {
            load();
            slot = -1;
        }

        @Override
        void off() throws Exception {
            finish(FightsKit.me());
        }

        private void finish(Object p) throws ReflectiveOperationException {
            if (slot < 0) return;
            holdUse(false);
            if (p != null && back >= 0) FightsKit.select(p, back);
            slot = -1;
            back = -1;
            last = Mods.ticks;
        }

        @Override
        void tick() throws Exception {
            Object p = FightsKit.me();
            if (p == null) {
                slot = -1;
                return;
            }
            if (slot >= 0) {
                boolean gone = !soup(FightsKit.slot(p, slot)) || FightsKit.selected(p) != slot;
                boolean stuck = Mods.ticks - startedAt > 2 && !FightsKit.is(FightsKit.using, p);
                if (gone || stuck || Mods.ticks - startedAt > 45 || FightsKit.is(FightsKit.dying, p)) finish(p);
                else holdUse(true);
                return;
            }
            if (Mods.ticks - last < 10 || !survival(p) || FightsKit.is(FightsKit.dying, p) || FightsKit.screenOpen()) return;
            if (health(p) > below || FightsKit.is(FightsKit.using, p)) return;
            int found = -1;
            for (int i = 0; i < 9 && found < 0; i++)
                if (soup(FightsKit.slot(p, i))) found = i;
            if (found < 0) return;
            back = FightsKit.selected(p);
            slot = found;
            startedAt = Mods.ticks;
            FightsKit.select(p, found);
            FightsKit.call(FightsKit.use, FightsKit.game(), p, FightsKit.MAIN);
            holdUse(true);
        }
    }

    static final class AutoRespawn extends Mod {
        int deadAt = -1;
        boolean sent;

        AutoRespawn() {
            super("autorespawn", "Auto respawn");
        }

        @Override
        void on() throws Exception {
            load();
            deadAt = -1;
            sent = false;
        }

        @Override
        void tick() throws Exception {
            Object p = FightsKit.me();
            if (p == null) return;
            boolean dead = FightsKit.is(FightsKit.dying, p);
            if (!dead) {
                if (sent && deathScreen.isInstance(FightsKit.openScreen())) FightsKit.closeScreen();
                deadAt = -1;
                sent = false;
                return;
            }
            if (deadAt < 0) deadAt = Mods.ticks;
            if (sent || Mods.ticks - deadAt < 10) return;
            Object level = FightsKit.level();
            if (level != null && FightsKit.is(hardcore, FightsKit.call(levelData, level))) return;
            FightsKit.call(respawn, p);
            sent = true;
        }
    }

    static final class AutoLeave extends Mod {
        volatile double below = 6;
        boolean leaving;

        AutoLeave() {
            super("autoleave", "Auto leave");
            num("m_autoleave_health", v -> below = Math.max(1, Math.min(19, v)));
        }

        @Override
        void on() throws Exception {
            load();
            leaving = false;
        }

        @Override
        void tick() throws Exception {
            Object p = FightsKit.me();
            if (p == null || leaving || !survival(p)) return;
            float h = health(p);
            if (h <= 0 || h > below) return;
            leaving = true;
            Object mc = Tools.mc;
            Runnable go = () -> {
                try {
                    FightsKit.call(disconnect, mc, QUIT);
                } catch (Throwable t) {
                    Tools.problem(t);
                }
            };
            FightsKit.call(schedule, mc, go);
            stop("Auto leave took you out at " + Math.round(h) + " health and turned itself off");
        }
    }
}
