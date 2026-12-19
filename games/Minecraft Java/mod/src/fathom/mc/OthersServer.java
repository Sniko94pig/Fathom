package fathom.mc;

import java.lang.reflect.InvocationHandler;
import java.lang.reflect.Method;
import java.lang.reflect.Proxy;

final class OthersServer {
    private OthersServer() {
    }

    static final class AutoReconnect extends Mod {
        static final int TRIES = 5;
        private static boolean hooked;
        static volatile AutoReconnect self;
        volatile double delay = 10;
        volatile boolean broken;
        Object last;
        Object seen;
        int countdown = -1, tries, inWorld;

        AutoReconnect() {
            super("autoreconnect", "Auto reconnect");
            num("m_autoreconnect_delay", v -> delay = OthersKit.clamp(v, 5, 60));
            self = this;
        }

        static void hook() {
            if (hooked) return;
            hooked = true;
            Hooks.listen("net.fabricmc.fabric.api.client.event.lifecycle.v1.ClientTickEvents", "END_CLIENT_TICK", null, a -> {
                AutoReconnect r = self;
                if (r == null || r.broken) return null;
                try {
                    r.clientTick();
                } catch (Throwable t) {
                    r.broken = true;
                    r.want = false;
                    Tools.problem(t);
                    Tools.note("Auto reconnect stopped because of a problem, see the menu log");
                }
                return null;
            });
        }

        void clientTick() throws ReflectiveOperationException {
            Object m = Tools.mc;
            if (m == null) return;
            int w = Tools.where;
            if (w == Tools.SERVER || w == Tools.LAN) {
                Object sd = OthersKit.CURRENT_SERVER.call(m);
                if (sd != null && !OthersKit.SERVER_REALM.is(sd)) last = sd;
                if (++inWorld > 1200) tries = 0;
                countdown = -1;
                seen = null;
                return;
            }
            if (w != Tools.NONE) {
                last = null;
                countdown = -1;
                return;
            }
            inWorld = 0;
            Object screen = OthersKit.screen();
            if (!want || last == null || !OthersKit.DISCONNECTED.has(screen)) {
                countdown = -1;
                if (!OthersKit.DISCONNECTED.has(screen)) seen = null;
                return;
            }
            if (screen != seen) {
                seen = screen;
                if (tries >= TRIES) {
                    Tools.note("Auto reconnect gave up after " + TRIES + " tries");
                    want = false;
                    tries = 0;
                    return;
                }
                countdown = (int) Math.round(delay * 20);
            }
            if (countdown < 0) return;
            if (--countdown > 0) return;
            countdown = -1;
            tries++;
            String ip = String.valueOf(OthersKit.SERVER_IP.of(last));
            Object parent = OthersKit.DISCONNECTED_PARENT.of(screen);
            OthersKit.CONNECT.call(null, parent, m, OthersKit.PARSE_ADDRESS.call(null, ip), last, false, null);
        }

        @Override
        void on() {
            hook();
            if (broken) stop("Auto reconnect does not work in this game, see the menu log");
        }

        @Override
        String text() {
            int c = countdown;
            if (want && c > 0) return "Reconnecting in " + (c + 19) / 20 + " s, try " + (tries + 1) + " of " + TRIES;
            return null;
        }
    }

    static final class PortalGui extends Mod {
        PortalGui() {
            super("portalgui", "Portal GUI");
        }

        @Override
        void tick() throws ReflectiveOperationException {
            Object p = OthersKit.player();
            if (p == null || OthersKit.screen() == null) return;
            Object portal = OthersKit.PORTAL.of(p);
            if (portal != null && OthersKit.INSIDE_PORTAL.is(portal)) OthersKit.SET_INSIDE_PORTAL.call(portal, false);
        }
    }

    static final class Reach extends Mod {
        volatile double extra = 1;
        Object id;
        int lastServer;

        Reach() {
            super("reach", "Reach");
            num("m_reach_extra", v -> extra = OthersKit.clamp(v, 0.5, 3));
        }

        Object id() throws ReflectiveOperationException {
            if (id == null) id = OthersKit.ID_OF.call(null, "fathom", "reach");
            return id;
        }

        static void set(Object inst, Object key, double amount) throws ReflectiveOperationException {
            if (inst == null) return;
            Object cur = OthersKit.GET_MOD.call(inst, key);
            if (amount <= 0) {
                if (cur != null) OthersKit.REMOVE_MOD.call(inst, key);
            } else if (cur == null || OthersKit.MOD_AMOUNT.num(cur) != amount)
                OthersKit.ADD_MOD.call(inst, OthersKit.MOD_NEW.make(key, amount, OthersKit.ADD_VALUE.get()));
        }

        void apply(Object entity, double amount) throws ReflectiveOperationException {
            Object key = id();
            set(OthersKit.ATTRIBUTE.call(entity, OthersKit.BLOCK_RANGE.get()), key, amount);
            set(OthersKit.ATTRIBUTE.call(entity, OthersKit.ENTITY_RANGE.get()), key, amount);
        }

        void own(double amount) throws ReflectiveOperationException {
            Object server = Tools.server();
            Object p = OthersKit.player();
            if (server == null || p == null) return;
            Object uuid = OthersKit.UUID.call(p);
            Runnable job = () -> {
                try {
                    Object sp = OthersKit.LIST_PLAYER.call(OthersKit.PLAYER_LIST.call(server), uuid);
                    if (sp != null) apply(sp, amount);
                } catch (Throwable t) {
                    Tools.problem(t);
                }
            };
            OthersKit.EXECUTE.call(server, job);
        }

        @Override
        void on() {
            lastServer = -1000;
        }

        @Override
        void tick() throws ReflectiveOperationException {
            Object p = OthersKit.player();
            if (p == null) return;
            double e = extra;
            apply(p, e);
            int now = OthersKit.ticks();
            if (Tools.where == Tools.OWN && now - lastServer >= 40) {
                lastServer = now;
                own(e);
            }
        }

        @Override
        void off() throws ReflectiveOperationException {
            Object p = OthersKit.player();
            if (p != null) apply(p, 0);
            if (Tools.where == Tools.OWN) own(0);
        }

        @Override
        String text() {
            return live ? "Reach +" + String.format(java.util.Locale.ROOT, "%.1f", extra) + " blocks" : null;
        }
    }

    static final class Throw extends Mod {
        static final OthersKit.K PROJECTILE = new OthersKit.K("net.minecraft.world.item.ProjectileItem");
        volatile int times = 3;
        boolean pending;

        Throw() {
            super("throw", "Throw");
            num("m_throw_count", v -> times = (int) Math.round(OthersKit.clamp(v, 2, 8)));
        }

        @Override
        void on() {
            pending = false;
        }

        @Override
        void start() throws ReflectiveOperationException {
            Object o = OthersKit.options();
            if (o == null) return;
            if (OthersKit.CLICK_COUNT.i(OthersKit.KEY_USE.of(o)) > 0 && OthersKit.screen() == null) pending = true;
        }

        @Override
        void tick() throws ReflectiveOperationException {
            if (!pending) return;
            pending = false;
            Object p = OthersKit.player();
            if (p == null || OthersKit.USING.is(p)) return;
            Object held = OthersKit.MAIN_ITEM.call(p);
            if (OthersKit.none(held) || R.i(OthersKit.ST_USE_TIME.call(held, p)) > 0) return;
            if (!PROJECTILE.has(OthersKit.itemOf(held))) return;
            Object cd = OthersKit.COOLDOWNS.call(p);
            Object gm = OthersKit.game();
            for (int i = 1; i < times; i++) {
                held = OthersKit.MAIN_ITEM.call(p);
                if (OthersKit.none(held) || OthersKit.ON_COOLDOWN.is(cd, held)) break;
                OthersKit.GM_USE.call(gm, p, OthersKit.MAIN.get());
            }
            OthersKit.SWING.call(p, OthersKit.MAIN.get());
        }
    }

    static final class Timer extends Mod {
        static final class Speed implements InvocationHandler {
            final Object base;
            volatile double speed = 1;

            Speed(Object base) {
                this.base = base;
            }

            @Override
            public Object invoke(Object proxy, Method m, Object[] a) throws Throwable {
                String n = m.getName();
                if (m.getDeclaringClass() == Object.class) {
                    if (n.equals("equals")) return a != null && a.length == 1 && a[0] == proxy;
                    if (n.equals("hashCode")) return System.identityHashCode(proxy);
                    return "Fathom timer";
                }
                Object r;
                try {
                    r = m.invoke(base, a);
                } catch (java.lang.reflect.InvocationTargetException e) {
                    throw e.getCause() != null ? e.getCause() : e;
                }
                if (n.equals("apply") && m.getParameterCount() == 1 && m.getParameterTypes()[0] == float.class && r instanceof Float)
                    return (float) ((Float) r / speed);
                return r;
            }
        }

        volatile double speed = 1.2;
        Speed active;

        Timer() {
            super("timer", "Timer");
            num("m_timer_speed", v -> speed = OthersKit.clamp(v, 0.5, 3));
        }

        static Object tracker() throws ReflectiveOperationException {
            Object m = Tools.mc;
            return m == null ? null : OthersKit.DELTA_TRACKER.of(m);
        }

        static Speed ours(Object provider) {
            if (provider == null || !Proxy.isProxyClass(provider.getClass())) return null;
            InvocationHandler h = Proxy.getInvocationHandler(provider);
            return h instanceof Speed ? (Speed) h : null;
        }

        static Object wrap(Speed s) throws ReflectiveOperationException {
            Class<?> iface = OthersKit.FLOAT_OP.get();
            return Proxy.newProxyInstance(iface.getClassLoader(), new Class<?>[] {iface}, s);
        }

        @Override
        void on() throws ReflectiveOperationException {
            Object t = tracker();
            if (t == null) throw new IllegalStateException("No game timer");
            Object cur = OthersKit.MSPT.of(t);
            Speed s = ours(cur);
            if (s == null) {
                s = new Speed(cur);
                OthersKit.MSPT.set(t, wrap(s));
            }
            active = s;
            s.speed = speed;
        }

        @Override
        void tick() {
            Speed s = active;
            if (s != null) s.speed = speed;
        }

        @Override
        void off() throws ReflectiveOperationException {
            Speed s = active;
            active = null;
            if (s == null) return;
            s.speed = 1;
            Object t = tracker();
            if (t != null && OthersKit.MSPT.of(t) != null && ours(OthersKit.MSPT.of(t)) == s) OthersKit.MSPT.set(t, s.base);
        }

        @Override
        String text() {
            return live ? "Game runs at " + String.format(java.util.Locale.ROOT, "%.1f", speed) + "x speed" : null;
        }
    }

    static final class Panic extends Mod {
        Panic() {
            super("panic", "Panic");
        }

        @Override
        void on() {
            Tools.panic();
        }

        @Override
        void tick() {
            want = false;
        }
    }
}
