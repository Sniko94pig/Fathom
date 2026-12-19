package fathom.mc;

import java.lang.reflect.Method;
import java.lang.reflect.Proxy;
import java.util.ArrayList;
import java.util.Collection;
import java.util.HashMap;
import java.util.List;
import java.util.Map;
import java.util.Optional;
import java.util.UUID;

final class LooksName {
    static final String SELF = "You", OTHER = "Player";
    static volatile boolean everyone;
    private static volatile String[] names = new String[0];
    private static volatile String own = "";
    private static volatile Object[] lowCache = {null, new char[0]};
    private static volatile boolean active;
    private static boolean hooked;
    private static Method literal, emptyText, append, withStyle, visit, onlinePlayers, profile, profileName, profileId, tabName, setTabName;
    private static Method chat, addPlayer, signature;
    private static Object styleEmpty;
    private static Class<?> consumer;
    private static final Map<UUID, Object[]> tab = new HashMap<>();

    private LooksName() {
    }

    static void add() {
        Mods.add(new Mod("nameprotect", "Name protect") {
            {
                opt("m_nameprotect_all", v -> everyone = v);
            }

            @Override
            void on() throws Exception {
                load();
                hook();
                refresh();
                active = true;
            }

            @Override
            void tick() throws Exception {
                if (Mods.ticks % 20 == 0) refresh();
            }

            @Override
            void off() throws Exception {
                active = false;
                restoreTab();
                names = new String[0];
            }

            @Override
            String text() {
                return live ? "Your name shows as \"" + SELF + "\" in chat, the player list and Fathom name tags" : null;
            }
        });
    }

    static void load() throws ReflectiveOperationException {
        LooksKit.load();
        if (signature != null) return;
        Class<?> comp = R.need("net.minecraft.network.chat.Component");
        Class<?> mut = R.need("net.minecraft.network.chat.MutableComponent");
        Class<?> style = R.need("net.minecraft.network.chat.Style");
        consumer = R.need("net.minecraft.network.chat.FormattedText$StyledContentConsumer");
        literal = R.method(comp, "literal", String.class);
        emptyText = R.method(comp, "empty");
        append = R.method(mut, "append", comp);
        withStyle = R.method(mut, "withStyle", style);
        visit = R.method(R.need("net.minecraft.network.chat.FormattedText"), "visit", consumer, style);
        styleEmpty = R.sget("net.minecraft.network.chat.Style", "EMPTY");
        Class<?> info = R.need("net.minecraft.client.multiplayer.PlayerInfo");
        onlinePlayers = R.method(R.need("net.minecraft.client.multiplayer.ClientPacketListener"), "getOnlinePlayers");
        profile = R.method(info, "getProfile");
        Class<?> gp = R.need("com.mojang.authlib.GameProfile");
        profileName = R.method(gp, "name");
        profileId = R.method(gp, "id");
        tabName = R.method(info, "getTabListDisplayName");
        setTabName = R.method(info, "setTabListDisplayName", comp);
        chat = R.method(R.need("net.minecraft.client.gui.Hud"), "getChat");
        addPlayer = R.method(R.need("net.minecraft.client.gui.components.ChatComponent"), "addPlayerMessage", comp,
            R.need("net.minecraft.network.chat.MessageSignature"), R.need("net.minecraft.client.multiplayer.chat.GuiMessageTag"));
        signature = R.method(R.need("net.minecraft.network.chat.PlayerChatMessage"), "signature");
    }

    private static synchronized void hook() {
        if (hooked) return;
        hooked = true;
        String events = "net.fabricmc.fabric.api.client.message.v1.ClientReceiveMessageEvents";
        Hooks.listen(events, "MODIFY_GAME", null, a -> a.length > 0 ? safeFix(a[0]) : null);
        Hooks.listen(events, "MODIFY_TITLE", null, a -> a.length > 0 ? safeFix(a[0]) : null);
        Hooks.listen(events, "MODIFY_SUBTITLE", null, a -> a.length > 0 ? safeFix(a[0]) : null);
        Hooks.listen(events, "ALLOW_CHAT", Boolean.TRUE, a -> {
            if (!active || a.length < 2 || a[0] == null) return Boolean.TRUE;
            Object fixed = safeFix(a[0]);
            if (fixed == a[0]) return Boolean.TRUE;
            Object sig = a[1] == null ? null : LooksKit.call(signature, a[1]);
            Object hud = R.get(LooksKit.fGui.get(Tools.mc), "hud");
            LooksKit.call(addPlayer, LooksKit.call(chat, hud), fixed, sig, null);
            return Boolean.FALSE;
        });
    }

    private static Object safeFix(Object c) {
        if (!active || c == null) return c;
        try {
            return fix(c);
        } catch (Throwable t) {
            Tools.problem(t);
            return c;
        }
    }

    static boolean word(char c) {
        return Character.isLetterOrDigit(c) || c == '_';
    }

    private static char[] firsts(String[] list) {
        Object[] c = lowCache;
        if (c[0] == list) return (char[]) c[1];
        char[] f = new char[list.length];
        for (int k = 0; k < list.length; k++) f[k] = list[k].isEmpty() ? 0 : Character.toLowerCase(list[k].charAt(0));
        lowCache = new Object[] {list, f};
        return f;
    }

    static String replace(String s, String[] list, String self) {
        if (s == null || s.isEmpty() || list.length == 0) return s;
        char[] first = firsts(list);
        int len = s.length();
        StringBuilder out = null;
        int i = 0, last = 0;
        while (i < len) {
            if (i > 0 && word(s.charAt(i - 1))) {
                i++;
                continue;
            }
            char c = Character.toLowerCase(s.charAt(i));
            int hit = -1;
            for (int k = 0; k < list.length; k++) {
                String n = list[k];
                int end = i + n.length();
                if (first[k] != c || n.isEmpty() || end > len || !s.regionMatches(true, i, n, 0, n.length())) continue;
                if (end < len && word(s.charAt(end))) continue;
                hit = k;
                break;
            }
            if (hit < 0) {
                i++;
                continue;
            }
            if (out == null) out = new StringBuilder(len);
            out.append(s, last, i).append(list[hit].equalsIgnoreCase(self) ? SELF : OTHER);
            i += list[hit].length();
            last = i;
        }
        if (out == null) return s;
        return out.append(s, last, len).toString();
    }

    static String shown(String s) {
        if (!active) return s;
        return replace(s, names, own);
    }

    static Object fix(Object c) throws ReflectiveOperationException {
        String[] list = names;
        if (list.length == 0) return c;
        String plain = Tools.text(c);
        if (replace(plain, list, own).equals(plain)) return c;
        List<Object[]> parts = new ArrayList<>();
        Object visitor = Proxy.newProxyInstance(consumer.getClassLoader(), new Class<?>[] {consumer}, (px, m, a) -> {
            if (m.getDeclaringClass() == Object.class) {
                String n = m.getName();
                if (n.equals("equals")) return a != null && a.length == 1 && a[0] == px;
                if (n.equals("hashCode")) return System.identityHashCode(px);
                return "Fathom names";
            }
            if (a != null && a.length == 2) parts.add(new Object[] {a[0], String.valueOf(a[1])});
            return Optional.empty();
        });
        LooksKit.call(visit, c, visitor, styleEmpty);
        Object out = LooksKit.call(emptyText, null);
        for (Object[] p : parts) {
            Object piece = LooksKit.call(literal, null, replace((String) p[1], list, own));
            LooksKit.call(append, out, LooksKit.call(withStyle, piece, p[0]));
        }
        return out;
    }

    private static void refresh() throws ReflectiveOperationException {
        Object p = LooksKit.me();
        if (p == null) return;
        own = LooksKit.nameOf(p);
        List<String> list = new ArrayList<>();
        if (!own.isEmpty()) list.add(own);
        Object conn = LooksKit.call(LooksKit.connection, Tools.mc);
        Collection<?> infos = conn == null ? java.util.Collections.emptyList() : (Collection<?>) LooksKit.call(onlinePlayers, conn);
        if (everyone)
            for (Object info : infos) {
                String n = String.valueOf(LooksKit.call(profileName, LooksKit.call(profile, info)));
                if (!n.isEmpty() && !n.equalsIgnoreCase(own) && n.length() >= 3) list.add(n);
            }
        list.sort((a, b) -> Integer.compare(b.length(), a.length()));
        names = list.toArray(new String[0]);
        for (Object info : infos) {
            Object prof = LooksKit.call(profile, info);
            String n = String.valueOf(LooksKit.call(profileName, prof));
            UUID id = (UUID) LooksKit.call(profileId, prof);
            Object[] rec = tab.get(id);
            boolean mine = n.equalsIgnoreCase(own);
            if (!mine && !everyone) {
                if (rec != null && LooksKit.call(tabName, info) == rec[1]) LooksKit.call(setTabName, info, rec[0]);
                tab.remove(id);
                continue;
            }
            Object cur = LooksKit.call(tabName, info);
            if (rec != null && cur == rec[1]) continue;
            Object base = cur != null ? cur : LooksKit.call(literal, null, n);
            Object ours = fix(base);
            if (ours == base) ours = LooksKit.call(literal, null, mine ? SELF : OTHER);
            LooksKit.call(setTabName, info, ours);
            tab.put(id, new Object[] {cur, ours, info});
        }
    }

    private static void restoreTab() throws ReflectiveOperationException {
        for (Object[] rec : tab.values()) {
            Object info = rec[2];
            if (LooksKit.call(tabName, info) == rec[1]) LooksKit.call(setTabName, info, rec[0]);
        }
        tab.clear();
    }
}
