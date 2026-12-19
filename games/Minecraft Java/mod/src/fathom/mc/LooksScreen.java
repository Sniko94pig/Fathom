package fathom.mc;

import java.lang.reflect.Field;
import java.lang.reflect.InvocationTargetException;
import java.lang.reflect.Method;
import java.lang.reflect.Proxy;
import java.util.IdentityHashMap;
import java.util.Map;

final class LooksScreen {
    static volatile boolean fixTime;
    static volatile double hour = 12, shieldLow = 0.5;
    static final Hold gamma = new Hold("gamma", 16.0);
    static final Hold particles = new Hold("particles", null);
    private static Field fFog, fRain, fRainO, fThunder, fThunderO, fClocks, fTotal, fPartial, fHands, fMainH, fMainHO, fOffH, fOffHO;
    private static Method clockManager, clear;
    private static Object blind, dark;
    private static Class<?> shield;
    private static Boolean fogBefore;
    private static float realRain, realThunder;
    private static Object weatherLevel;
    private static final Map<Object, long[]> realTicks = new IdentityHashMap<>();

    static final class Hold {
        private static Field fCodec;
        private static Class<?> codec;
        final String getter;
        volatile Object want;
        private volatile Object saved;
        private Object option, real, guard;
        private boolean held;

        Hold(String getter, Object want) {
            this.getter = getter;
            this.want = want;
        }

        synchronized void apply() throws ReflectiveOperationException {
            Object o = LooksKit.option(getter);
            Object w = want;
            if (o == null || w == null) return;
            Object cur = LooksKit.optValue(o);
            if (!held || o != option) {
                if (held) unguard();
                held = false;
                option = null;
                saved = cur;
                guard(o);
                option = o;
                held = true;
            } else if (!w.equals(cur)) {
                saved = cur;
            }
            if (!w.equals(cur)) LooksKit.optSet(o, w);
        }

        synchronized void restore() throws ReflectiveOperationException {
            if (!held) return;
            held = false;
            Object o = option;
            Object w = want;
            if (o != null && w != null && w.equals(LooksKit.optValue(o))) LooksKit.optSet(o, saved);
            unguard();
            option = null;
        }

        Object written(Object v) {
            Object w = want, s = saved;
            return v != null && s != null && v.equals(w) ? s : v;
        }

        private void guard(Object o) throws ReflectiveOperationException {
            if (fCodec == null) {
                fCodec = R.field(R.need("net.minecraft.client.OptionInstance"), "codec");
                codec = R.need("com.mojang.serialization.Codec");
            }
            Object r = fCodec.get(o);
            if (r == null || Proxy.isProxyClass(r.getClass())) return;
            real = r;
            guard = Proxy.newProxyInstance(codec.getClassLoader(), new Class<?>[] {codec}, (px, m, a) -> {
                Object[] args = a;
                String n = m.getName();
                if (a != null && n.equals("encode") && a.length == 3) {
                    args = a.clone();
                    args[0] = written(a[0]);
                } else if (a != null && n.equals("encodeStart") && a.length == 2) {
                    args = a.clone();
                    args[1] = written(a[1]);
                }
                try {
                    return m.invoke(r, args);
                } catch (InvocationTargetException e) {
                    throw e.getCause();
                }
            });
            fCodec.set(o, guard);
        }

        private void unguard() throws ReflectiveOperationException {
            if (option != null && guard != null && fCodec.get(option) == guard) fCodec.set(option, real);
            guard = null;
            real = null;
        }
    }

    private LooksScreen() {
    }

    static void add() {
        Mods.add(new Mod("fullbright", "Fullbright") {
            @Override
            void on() throws Exception {
                LooksKit.load();
                gamma.apply();
            }

            @Override
            void tick() throws Exception {
                if (Mods.ticks % 20 == 0) gamma.apply();
            }

            @Override
            void off() throws Exception {
                gamma.restore();
            }
        });
        Mods.add(new Mod("antiblind", "Anti blind") {
            @Override
            void on() throws Exception {
                load();
            }

            @Override
            void tick() throws Exception {
                Object p = LooksKit.me();
                if (p == null) return;
                for (Object h : new Object[] {blind, dark})
                    if (LooksKit.is(LooksKit.hasEffect, p, h)) LooksKit.call(LooksKit.removeEffect, p, h);
            }
        });
        Mods.add(new Mod("nofog", "No fog") {
            @Override
            void on() throws Exception {
                load();
                fogBefore = fFog.getBoolean(null);
                fFog.setBoolean(null, false);
            }

            @Override
            void tick() throws Exception {
                if (fFog.getBoolean(null)) fFog.setBoolean(null, false);
            }

            @Override
            void off() throws Exception {
                if (fogBefore != null && !fFog.getBoolean(null)) fFog.setBoolean(null, fogBefore);
                fogBefore = null;
            }
        });
        Mods.add(new Mod("noweather", "No weather") {
            {
                opt("m_noweather_fixtime", v -> fixTime = v);
                num("m_noweather_hour", v -> hour = Math.max(0, Math.min(24, v)));
            }

            @Override
            void on() throws Exception {
                load();
                weatherLevel = null;
                realTicks.clear();
            }

            @Override
            void tick() throws Exception {
                weatherTick();
            }

            @Override
            void off() throws Exception {
                Object lvl = LooksKit.level();
                if (lvl != null && lvl == weatherLevel) {
                    fRain.setFloat(lvl, realRain);
                    fRainO.setFloat(lvl, realRain);
                    fThunder.setFloat(lvl, realThunder);
                    fThunderO.setFloat(lvl, realThunder);
                    releaseTime();
                }
                realTicks.clear();
                weatherLevel = null;
            }
        });
        Mods.add(new Mod("nooverlay", "No overlay") {
            @Override
            void on() throws Exception {
                LooksCam.load();
                LooksHud.install();
                LooksHud.again();
                LooksHook.again();
                LooksCam.turn(() -> {
                    LooksHook.dry = true;
                    LooksHook.noWater = true;
                    LooksHud.noSnow = true;
                }, () -> {
                    LooksHook.dry = false;
                    LooksHook.noWater = false;
                    LooksHud.noSnow = false;
                });
            }

            @Override
            void tick() throws Exception {
                if (LooksHook.effectsBroken || LooksHud.broken()) {
                    stop("No overlay stopped because of a problem, see the menu log");
                    return;
                }
                if (Mods.ticks % 20 == 0) LooksCam.sync();
            }

            @Override
            void off() throws Exception {
                LooksHook.dry = false;
                LooksHook.noWater = false;
                LooksHud.noSnow = false;
                LooksCam.sync();
            }
        });
        Mods.add(new Mod("nofireoverlay", "No fire overlay") {
            @Override
            void on() throws Exception {
                LooksCam.load();
                LooksHook.again();
                LooksCam.turn(() -> LooksHook.noFire = true, () -> LooksHook.noFire = false);
            }

            @Override
            void tick() throws Exception {
                if (LooksHook.effectsBroken) {
                    stop("No fire overlay stopped because of a problem, see the menu log");
                    return;
                }
                if (Mods.ticks % 20 == 0) LooksCam.sync();
            }

            @Override
            void off() throws Exception {
                LooksHook.noFire = false;
                LooksCam.sync();
            }
        });
        Mods.add(new Mod("nopumpkin", "No pumpkin") {
            @Override
            void on() throws Exception {
                LooksHud.install();
                LooksHud.again();
                LooksHud.noPumpkin = true;
            }

            @Override
            void tick() {
                if (LooksHud.broken()) stop("No pumpkin stopped because of a problem, see the menu log");
            }

            @Override
            void off() {
                LooksHud.noPumpkin = false;
            }
        });
        Mods.add(new Mod("novignette", "No vignette") {
            @Override
            void on() throws Exception {
                LooksHud.install();
                LooksHud.again();
                LooksHud.noVignette = true;
            }

            @Override
            void tick() {
                if (LooksHud.broken()) stop("No vignette stopped because of a problem, see the menu log");
            }

            @Override
            void off() {
                LooksHud.noVignette = false;
            }
        });
        Mods.add(new Mod("nobackground", "No inventory background") {
            @Override
            void on() throws Exception {
                LooksHud.screens();
                LooksHud.noBackground = true;
            }

            @Override
            void off() {
                LooksHud.noBackground = false;
            }
        });
        Mods.add(new Mod("noshieldoverlay", "No shield overlay") {
            {
                draws = true;
                num("m_noshield_low", v -> shieldLow = Math.max(0.1, Math.min(0.9, v / 100.0)));
            }

            @Override
            void on() throws Exception {
                load();
            }

            @Override
            void frame(Draw d) throws Exception {
                lowerShield();
            }
        });
        Mods.add(new Mod("particleremover", "Particle remover") {
            @Override
            void on() throws Exception {
                load();
                particles.want = R.enumValue("net.minecraft.server.level.ParticleStatus", "MINIMAL");
                particles.apply();
            }

            @Override
            void tick() throws Exception {
                if (Mods.ticks % 20 == 0) particles.apply();
                Object e = LooksKit.fParticles.get(Tools.mc);
                if (e != null) LooksKit.call(clear, e);
            }

            @Override
            void off() throws Exception {
                particles.restore();
            }
        });
    }

    static void load() throws ReflectiveOperationException {
        LooksKit.load();
        if (clear != null) return;
        fFog = R.field(R.need("net.minecraft.client.renderer.fog.FogRenderer"), "fogEnabled");
        Class<?> level = R.need("net.minecraft.world.level.Level");
        fRain = R.field(level, "rainLevel");
        fRainO = R.field(level, "oRainLevel");
        fThunder = R.field(level, "thunderLevel");
        fThunderO = R.field(level, "oThunderLevel");
        clockManager = R.method(R.need("net.minecraft.client.multiplayer.ClientLevel"), "clockManager");
        fClocks = R.field(R.need("net.minecraft.client.ClientClockManager"), "clocks");
        Class<?> inst = R.need("net.minecraft.client.ClientClockManager$ClockInstance");
        fTotal = R.field(inst, "totalTicks");
        fPartial = R.field(inst, "partialTick");
        Class<?> hands = R.need("net.minecraft.client.renderer.ItemInHandRenderer");
        fHands = R.field(R.need("net.minecraft.client.renderer.GameRenderer"), "itemInHandRenderer");
        fMainH = R.field(hands, "mainHandHeight");
        fMainHO = R.field(hands, "oMainHandHeight");
        fOffH = R.field(hands, "offHandHeight");
        fOffHO = R.field(hands, "oOffHandHeight");
        shield = R.need("net.minecraft.world.item.ShieldItem");
        blind = R.sget("net.minecraft.world.effect.MobEffects", "BLINDNESS");
        dark = R.sget("net.minecraft.world.effect.MobEffects", "DARKNESS");
        clear = R.method(R.need("net.minecraft.client.particle.ParticleEngine"), "clearParticles");
    }

    static long fixedTicks(double h) {
        long t = Math.round((h - 6) * 1000);
        return Math.floorMod(t, 24000L);
    }

    private static void weatherTick() throws ReflectiveOperationException {
        Object lvl = LooksKit.level();
        if (lvl == null) return;
        if (lvl != weatherLevel) {
            weatherLevel = lvl;
            realRain = fRain.getFloat(lvl);
            realThunder = fThunder.getFloat(lvl);
            realTicks.clear();
        }
        float r = fRain.getFloat(lvl), t = fThunder.getFloat(lvl);
        if (r != 0f) realRain = r;
        if (t != 0f) realThunder = t;
        fRain.setFloat(lvl, 0f);
        fRainO.setFloat(lvl, 0f);
        fThunder.setFloat(lvl, 0f);
        fThunderO.setFloat(lvl, 0f);
        if (fixTime) holdTime(lvl);
        else if (!realTicks.isEmpty()) releaseTime();
    }

    static long[] track(long[] r, long cur) {
        if (r == null) return new long[] {cur, Long.MIN_VALUE};
        if (cur != r[1]) {
            long d = cur - r[1];
            if (r[1] != Long.MIN_VALUE && Math.abs(d) <= 4) r[0] += d;
            else r[0] = cur;
        }
        return r;
    }

    private static void holdTime(Object lvl) throws ReflectiveOperationException {
        Object cm = LooksKit.call(clockManager, lvl);
        if (cm == null) return;
        long fixed = fixedTicks(hour);
        for (Object inst : ((Map<?, ?>) fClocks.get(cm)).values()) {
            long cur = fTotal.getLong(inst);
            long[] r = track(realTicks.get(inst), cur);
            long want = Math.floorDiv(r[0], 24000L) * 24000L + fixed;
            fTotal.setLong(inst, want);
            fPartial.setFloat(inst, 0f);
            r[1] = want;
            realTicks.put(inst, r);
        }
    }

    private static void releaseTime() throws ReflectiveOperationException {
        for (Map.Entry<Object, long[]> e : realTicks.entrySet()) {
            long[] r = e.getValue();
            if (fTotal.getLong(e.getKey()) == r[1]) fTotal.setLong(e.getKey(), r[0]);
        }
        realTicks.clear();
    }

    private static void lowerShield() throws ReflectiveOperationException {
        Object p = LooksKit.me();
        if (p == null) return;
        Object hands = fHands.get(LooksKit.fRenderer.get(Tools.mc));
        if (hands == null) return;
        float h = (float) (1 - shieldLow);
        if (holds(LooksKit.call(LooksKit.mainHand, p))) {
            fMainH.setFloat(hands, Math.min(fMainH.getFloat(hands), h));
            fMainHO.setFloat(hands, Math.min(fMainHO.getFloat(hands), h));
        }
        if (holds(LooksKit.call(LooksKit.offHand, p))) {
            fOffH.setFloat(hands, Math.min(fOffH.getFloat(hands), h));
            fOffHO.setFloat(hands, Math.min(fOffHO.getFloat(hands), h));
        }
    }

    private static boolean holds(Object stack) throws ReflectiveOperationException {
        return stack != null && !LooksKit.is(LooksKit.empty, stack) && shield.isInstance(LooksKit.call(LooksKit.item, stack));
    }

    static String shown(String s) {
        return LooksName.shown(s);
    }
}
