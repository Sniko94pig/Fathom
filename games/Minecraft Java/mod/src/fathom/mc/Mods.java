package fathom.mc;

import java.util.ArrayList;
import java.util.LinkedHashMap;
import java.util.List;
import java.util.Map;
import java.util.function.Consumer;

final class Mods {
    private static final Map<String, Mod> ALL = new LinkedHashMap<>();
    private static final Map<String, Consumer<Object>> SETS = new LinkedHashMap<>();
    private static final Map<String, Mod> OWNER = new LinkedHashMap<>();
    private static volatile Mod[] live = new Mod[0];
    private static final List<String> held = new ArrayList<>();
    static volatile boolean ready;
    static volatile int ticks;

    private Mods() {
    }

    static void add(Mod m) {
        ALL.put(m.id, m);
    }

    static void setting(Mod m, String key, Consumer<Object> set) {
        SETS.put(key, set);
        OWNER.put(key, m);
    }

    static Mod get(String id) {
        return ALL.get(id);
    }

    static void start() {
        Packs.add();
        ready = true;
    }

    static boolean has(String id) {
        return ALL.containsKey(id) || SETS.containsKey(id);
    }

    static boolean set(String id, Object v, Map<?, ?> c) {
        Mod m = ALL.get(id);
        if (m != null) {
            boolean on = Boolean.TRUE.equals(v);
            if (on && Tools.where != Tools.NONE) {
                String why = blocked(m);
                if (why != null) {
                    Tools.note(why);
                    return true;
                }
            }
            m.want = on;
            if (on) m.fails = 0;
            return true;
        }
        Consumer<Object> s = SETS.get(id);
        if (s == null) return false;
        Object value = v;
        if (c != null && c.get("inputs") instanceof List) {
            List<?> in = (List<?>) c.get("inputs");
            value = in.isEmpty() || in.get(0) == null ? "" : String.valueOf(in.get(0)).trim();
        }
        try {
            s.accept(value);
        } catch (Throwable t) {
            Tools.problem(t);
        }
        return true;
    }

    static String blocked(Mod m) {
        int w = Tools.where;
        if (w == Tools.NONE) return null;
        if (m.need == Mod.OWN_WORLD && w != Tools.OWN) return "Only works in your own world";
        if (m.need == Mod.CREATIVE && w != Tools.OWN && !"creative".equals(Tools.gameMode)) return "Only works in your own world or in Creative";
        return null;
    }

    static void startTick() {
        if (!ready) return;
        for (Mod m : live) {
            if (!m.live) continue;
            try {
                m.start();
            } catch (Throwable t) {
                fail(m, t);
            }
        }
    }

    static void endTick(Object player) {
        if (!ready) return;
        ticks++;
        boolean world = player != null && Tools.where != Tools.NONE;
        boolean changed = false;
        for (Mod m : ALL.values()) {
            boolean run = m.want && world && blocked(m) == null;
            if (run && !m.live) {
                try {
                    m.on();
                    m.live = true;
                    changed = true;
                } catch (Throwable t) {
                    Tools.problem(t);
                    m.want = false;
                    Tools.note(m.name + " could not start, see the menu log");
                }
            } else if (!run && m.live) {
                m.live = false;
                changed = true;
                try {
                    m.off();
                } catch (Throwable t) {
                    Tools.problem(t);
                }
            }
        }
        if (changed) {
            List<Mod> now = new ArrayList<>();
            for (Mod m : ALL.values())
                if (m.live) now.add(m);
            live = now.toArray(new Mod[0]);
        }
        for (Mod m : live) {
            if (!m.live) continue;
            try {
                m.tick();
            } catch (Throwable t) {
                fail(m, t);
            }
        }
        if (Net.wanted()) Net.keep();
    }

    static boolean steering() {
        for (Mod m : live)
            if (m.live && m.steers) return true;
        return false;
    }

    static void input(Object input) {
        for (Mod m : live) {
            if (!m.live || !m.steers) continue;
            try {
                m.input(input);
            } catch (Throwable t) {
                fail(m, t);
            }
        }
    }

    static boolean drawing() {
        for (Mod m : live)
            if (m.live && m.draws) return true;
        return false;
    }

    static void frame(Draw d) {
        for (Mod m : live) {
            if (!m.live || !m.draws) continue;
            try {
                m.frame(d);
            } catch (Throwable t) {
                fail(m, t);
            }
        }
    }

    static boolean packets() {
        for (Mod m : live)
            if (m.live && m.packets) return true;
        return false;
    }

    static Object in(Object packet) {
        Object p = packet;
        for (Mod m : live) {
            if (!m.live || !m.packets) continue;
            try {
                p = m.in(p);
            } catch (Throwable t) {
                fail(m, t);
            }
            if (p == null) return null;
        }
        return p;
    }

    static Object out(Object packet) {
        Object p = packet;
        for (Mod m : live) {
            if (!m.live || !m.packets) continue;
            try {
                p = m.out(p);
            } catch (Throwable t) {
                fail(m, t);
            }
            if (p == null) return null;
        }
        return p;
    }

    static boolean attack(int clicks) {
        boolean cancel = false;
        for (Mod m : live) {
            if (!m.live) continue;
            try {
                cancel |= m.attack(clicks);
            } catch (Throwable t) {
                fail(m, t);
            }
        }
        return cancel;
    }

    private static void fail(Mod m, Throwable t) {
        Tools.problem(t);
        long now = System.currentTimeMillis();
        m.fails = now - m.lastFail < 5000 ? m.fails + 1 : 1;
        m.lastFail = now;
        if (m.fails >= 3 && m.want) {
            m.want = false;
            Tools.note(m.name + " stopped because of a problem, see the menu log");
        }
    }

    static void panic() {
        for (Mod m : ALL.values()) m.want = false;
    }

    static synchronized void allOff() {
        for (Mod m : ALL.values())
            if (m.want && !m.hidden) {
                if (!held.contains(m.id)) held.add(m.id);
                m.want = false;
            }
    }

    static synchronized void allOn() {
        List<String> h = new ArrayList<>(held);
        held.clear();
        for (String id : h) {
            Mod m = ALL.get(id);
            if (m == null) continue;
            if (blocked(m) == null) m.want = true;
            else held.add(id);
        }
    }

    static synchronized void clearAll() {
        for (Mod m : ALL.values())
            if (!m.hidden) m.want = false;
        held.clear();
    }

    static synchronized void hold(List<String> ids) {
        held.clear();
        held.addAll(ids);
    }

    static synchronized List<String> heldIds() {
        return new ArrayList<>(held);
    }

    static synchronized int heldCount() {
        return held.size();
    }

    static void state(StringBuilder on, StringBuilder block, StringBuilder text, StringBuilder ids) {
        for (Mod m : ALL.values()) {
            if (m.hidden) continue;
            on.append(',').append(Json.quote(m.id)).append(':').append(m.want);
            if (ids.length() > 0) ids.append(',');
            ids.append(Json.quote(m.id));
            String why = blocked(m);
            if (why != null) {
                if (block.length() > 0) block.append(',');
                block.append(Json.quote(m.id)).append(':').append(Json.quote(why));
            }
            String t = null;
            try {
                t = m.text();
            } catch (Throwable e) {
                Tools.problem(e);
            }
            if (t != null) text.append(',').append(Json.quote(m.id)).append(':').append(Json.quote(t));
        }
    }
}
