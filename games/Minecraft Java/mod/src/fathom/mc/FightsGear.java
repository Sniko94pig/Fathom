package fathom.mc;

import java.lang.reflect.Field;
import java.lang.reflect.Method;
import java.util.Collections;
import java.util.List;
import java.util.Set;
import java.util.UUID;
import java.util.WeakHashMap;

final class FightsGear {
    static AttributeSwap swap;
    static AutoSword sword;
    static Object MACE, BOW, CROSSBOW, MODIFIERS, ATTACK_DAMAGE, MAINHAND;
    static Method compute, execute, playerList, getPlayer, levelOf, ofClass, inflate, owner, setBase, resetFall, msgId;
    static Field baseDamage, tickCount;
    static Class<?> serverPlayer;
    private static boolean loaded;

    private FightsGear() {
    }

    static void add() {
        swap = new AttributeSwap();
        sword = new AutoSword();
        Mods.add(new Criticals());
        Mods.add(new ArrowDmg());
        Mods.add(new MaceDmg());
        Mods.add(swap);
        Mods.add(sword);
    }

    static void load() throws ReflectiveOperationException {
        FightsKit.load();
        if (loaded) return;
        MACE = R.sget("net.minecraft.world.item.Items", "MACE");
        BOW = R.sget("net.minecraft.world.item.Items", "BOW");
        CROSSBOW = R.sget("net.minecraft.world.item.Items", "CROSSBOW");
        MODIFIERS = R.sget("net.minecraft.core.component.DataComponents", "ATTRIBUTE_MODIFIERS");
        ATTACK_DAMAGE = R.sget("net.minecraft.world.entity.ai.attributes.Attributes", "ATTACK_DAMAGE");
        MAINHAND = R.enumValue("net.minecraft.world.entity.EquipmentSlot", "MAINHAND");
        compute = R.method(R.need("net.minecraft.world.item.component.ItemAttributeModifiers"), "compute", R.need("net.minecraft.core.Holder"),
                double.class, R.need("net.minecraft.world.entity.EquipmentSlot"));
        execute = R.method(R.need("net.minecraft.util.thread.BlockableEventLoop"), "execute", Runnable.class);
        playerList = R.method(R.need("net.minecraft.server.MinecraftServer"), "getPlayerList");
        getPlayer = R.method(R.need("net.minecraft.server.players.PlayerList"), "getPlayer", UUID.class);
        levelOf = R.method(FightsKit.entity, "level");
        ofClass = R.method(R.need("net.minecraft.world.level.Level"), "getEntitiesOfClass", Class.class, R.need("net.minecraft.world.phys.AABB"));
        inflate = R.method(R.need("net.minecraft.world.phys.AABB"), "inflate", double.class);
        owner = R.method(R.need("net.minecraft.world.entity.projectile.Projectile"), "getOwner");
        setBase = R.method(FightsKit.arrow, "setBaseDamage", double.class);
        resetFall = R.method(FightsKit.entity, "resetFallDistance");
        msgId = R.method(R.need("net.minecraft.world.damagesource.DamageSource"), "getMsgId");
        baseDamage = R.field(FightsKit.arrow, "baseDamage");
        tickCount = R.field(FightsKit.entity, "tickCount");
        serverPlayer = R.need("net.minecraft.server.level.ServerPlayer");
        loaded = true;
    }

    static void beforeHit(Object p) throws ReflectiveOperationException {
        if (swap != null && swap.live) swap.swapFor(p);
        else if (sword != null && sword.live) sword.pick(p);
    }

    static Object aimed(Object p) throws ReflectiveOperationException {
        Object e = FightsKit.fPick.get(Tools.mc);
        if (!Fights.target(p, e, true, true, true)) return null;
        return FightsKit.reachTo(p, e) <= FightsKit.num(FightsKit.entityReach, p) ? e : null;
    }

    static double damageOf(Object st) throws ReflectiveOperationException {
        if (FightsKit.none(st)) return 1.0;
        Object mods = FightsKit.call(FightsKit.comp, st, MODIFIERS);
        return mods == null ? 1.0 : FightsKit.num(compute, mods, ATTACK_DAMAGE, 1.0, MAINHAND);
    }

    static void onServer(Runnable r) throws ReflectiveOperationException {
        Object s = Tools.server();
        if (s != null) FightsKit.call(execute, s, r);
    }

    static Object serverSelf(UUID id) throws ReflectiveOperationException {
        Object s = Tools.server();
        return s == null ? null : FightsKit.call(getPlayer, FightsKit.call(playerList, s), id);
    }

    static final class AttributeSwap extends Mod {
        volatile int slot = 0;
        int orig = -1;

        AttributeSwap() {
            super("attributeswap", "Attribute swap");
            num("m_attrswap_slot", v -> slot = (int) Math.max(0, Math.min(8, Math.round(v) - 1)));
        }

        @Override
        void on() throws Exception {
            load();
            orig = -1;
        }

        @Override
        void off() throws Exception {
            restore();
        }

        void swapFor(Object p) throws ReflectiveOperationException {
            int now = FightsKit.selected(p);
            if (now == slot) return;
            if (orig < 0) orig = now;
            FightsKit.select(p, slot);
        }

        private void restore() throws ReflectiveOperationException {
            if (orig < 0) return;
            Object p = FightsKit.me();
            if (p != null) FightsKit.select(p, orig);
            orig = -1;
        }

        @Override
        boolean attack(int clicks) throws Exception {
            if (clicks <= 0) return false;
            Object p = FightsKit.me();
            if (p != null && Fights.free(p) && aimed(p) != null) swapFor(p);
            return false;
        }

        @Override
        void tick() throws Exception {
            restore();
        }
    }

    static final class AutoSword extends Mod {
        volatile boolean back;
        int orig = -1;
        int pickedAt;

        AutoSword() {
            super("autosword", "Auto sword");
            opt("m_autosword_back", v -> back = v);
        }

        @Override
        void on() throws Exception {
            load();
            orig = -1;
        }

        @Override
        void off() throws Exception {
            if (orig < 0) return;
            Object p = FightsKit.me();
            if (p != null) FightsKit.select(p, orig);
            orig = -1;
        }

        void pick(Object p) throws ReflectiveOperationException {
            int now = FightsKit.selected(p);
            int best = now;
            double top = damageOf(FightsKit.slot(p, now));
            for (int i = 0; i < 9; i++) {
                double d = damageOf(FightsKit.slot(p, i));
                if (d > top + 0.01) {
                    top = d;
                    best = i;
                }
            }
            if (best == now) return;
            if (back && orig < 0) orig = now;
            FightsKit.select(p, best);
            pickedAt = Mods.ticks;
        }

        @Override
        boolean attack(int clicks) throws Exception {
            if (clicks <= 0 || swap.live) return false;
            Object p = FightsKit.me();
            if (p != null && Fights.free(p) && aimed(p) != null) pick(p);
            return false;
        }

        @Override
        void tick() throws Exception {
            if (orig < 0 || Mods.ticks - pickedAt < 1) return;
            Object p = FightsKit.me();
            if (p != null) FightsKit.select(p, orig);
            orig = -1;
        }
    }

    static final class Criticals extends Mod {
        volatile boolean jumpNow;
        Object pending;
        int waited;

        Criticals() {
            super("criticals", "Criticals");
            steers = true;
        }

        @Override
        void on() throws Exception {
            load();
            pending = null;
            jumpNow = false;
        }

        @Override
        void off() {
            pending = null;
            jumpNow = false;
        }

        @Override
        boolean attack(int clicks) throws Exception {
            if (clicks <= 0 || FightsAura.click != null && FightsAura.click.live) return false;
            if (pending != null) return true;
            Object p = FightsKit.me();
            if (p == null || !Fights.free(p)) return false;
            Object e = aimed(p);
            if (e == null || !FightsKit.is(FightsKit.ground, p)) return false;
            if (FightsKit.is(FightsKit.water, p) || FightsKit.is(FightsKit.lava, p) || FightsKit.is(FightsKit.climb, p)) return false;
            if (FightsKit.is(FightsKit.riding, p) || FightsKit.is(FightsKit.sprinting, p)) return false;
            if (FightsKit.num(FightsKit.strength, p, 0.5f) < 0.9) return false;
            pending = e;
            waited = 0;
            jumpNow = true;
            return true;
        }

        @Override
        void input(Object in) throws Exception {
            if (!jumpNow) return;
            jumpNow = false;
            FightsKit.steer(in, false, true, false);
        }

        @Override
        void tick() throws Exception {
            if (pending == null) return;
            Object p = FightsKit.me();
            if (p == null) {
                pending = null;
                return;
            }
            waited++;
            boolean ground = FightsKit.is(FightsKit.ground, p);
            boolean falling = !ground && FightsKit.vel(p)[1] < 0 && FightsKit.fFall.getDouble(p) > 0;
            if (!falling && waited <= 12 && !(ground && waited > 3)) return;
            Object e = pending;
            pending = null;
            if (Fights.target(p, e, true, true, true) && FightsKit.reachTo(p, e) <= FightsKit.num(FightsKit.entityReach, p)) Fights.hit(p, e);
        }
    }

    static final class ArrowDmg extends Mod {
        volatile double mult = 2.0;
        final Set<Object> done = Collections.synchronizedSet(Collections.newSetFromMap(new WeakHashMap<>()));

        ArrowDmg() {
            super("arrowdmg", "Arrow damage");
            need = OWN_WORLD;
            num("m_arrowdmg_mult", v -> mult = Math.max(1.0, Math.min(5.0, v)));
        }

        @Override
        void on() throws Exception {
            load();
        }

        @Override
        void tick() throws Exception {
            Object p = FightsKit.me();
            if (p == null) return;
            Object a = FightsKit.itemOf(FightsKit.call(FightsKit.mainHand, p)), b = FightsKit.itemOf(FightsKit.call(FightsKit.offHand, p));
            if (a != BOW && a != CROSSBOW && b != BOW && b != CROSSBOW) return;
            UUID id = (UUID) FightsKit.call(FightsKit.uuid, p);
            double m = mult;
            onServer(() -> {
                try {
                    boost(id, m);
                } catch (Throwable t) {
                    Tools.problem(t);
                }
            });
        }

        private void boost(UUID id, double m) throws ReflectiveOperationException {
            Object sp = serverSelf(id);
            if (sp == null) return;
            Object area = FightsKit.call(inflate, FightsKit.call(FightsKit.getBox, sp), 6.0);
            List<?> found = (List<?>) FightsKit.call(ofClass, FightsKit.call(levelOf, sp), FightsKit.arrow, area);
            for (Object a : found) {
                if (tickCount.getInt(a) > 3 || FightsKit.call(owner, a) != sp || !done.add(a)) continue;
                FightsKit.call(setBase, a, baseDamage.getDouble(a) * m);
            }
        }
    }

    static final class MaceDmg extends Mod {
        static volatile long guardUntil;
        static volatile UUID guardWho;
        private static boolean hooked;
        volatile double height = 6;
        int boostAt = -1;

        MaceDmg() {
            super("macedmg", "Mace damage");
            need = OWN_WORLD;
            num("m_macedmg_height", v -> height = Math.max(2, Math.min(20, v)));
        }

        @Override
        void on() throws Exception {
            load();
            boostAt = -1;
            if (!hooked) {
                hooked = true;
                Hooks.listen("net.fabricmc.fabric.api.entity.event.v1.ServerLivingEntityEvents", "ALLOW_DAMAGE", Boolean.TRUE, a -> allow(a[0], a[1]));
            }
        }

        static Boolean allow(Object entity, Object source) throws ReflectiveOperationException {
            UUID who = guardWho;
            if (who == null || System.currentTimeMillis() > guardUntil || source == null) return Boolean.TRUE;
            if (!serverPlayer.isInstance(entity) || !who.equals(FightsKit.call(FightsKit.uuid, entity))) return Boolean.TRUE;
            return "fall".equals(FightsKit.call(msgId, source)) ? Boolean.FALSE : Boolean.TRUE;
        }

        @Override
        boolean attack(int clicks) throws Exception {
            if (clicks <= 0) return false;
            Object p = FightsKit.me();
            if (p == null || !Fights.free(p) || FightsKit.is(FightsKit.gliding, p)) return false;
            if (FightsKit.itemOf(FightsKit.call(FightsKit.mainHand, p)) != MACE || aimed(p) == null) return false;
            UUID id = (UUID) FightsKit.call(FightsKit.uuid, p);
            double h = height;
            guardWho = id;
            guardUntil = System.currentTimeMillis() + 3000;
            boostAt = Mods.ticks;
            onServer(() -> {
                try {
                    Object sp = serverSelf(id);
                    if (sp != null) FightsKit.fFall.setDouble(sp, Math.max(FightsKit.fFall.getDouble(sp), h));
                } catch (Throwable t) {
                    Tools.problem(t);
                }
            });
            return false;
        }

        @Override
        void tick() throws Exception {
            if (boostAt < 0 || Mods.ticks - boostAt < 2) return;
            boostAt = -1;
            Object p = FightsKit.me();
            if (p == null) return;
            UUID id = (UUID) FightsKit.call(FightsKit.uuid, p);
            onServer(() -> {
                try {
                    Object sp = serverSelf(id);
                    if (sp != null) FightsKit.call(resetFall, sp);
                } catch (Throwable t) {
                    Tools.problem(t);
                }
            });
        }
    }
}
