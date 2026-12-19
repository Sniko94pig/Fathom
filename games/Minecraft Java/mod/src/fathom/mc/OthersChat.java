package fathom.mc;

import java.util.ArrayDeque;
import java.util.ArrayList;
import java.util.Deque;
import java.util.List;
import java.util.Locale;

final class OthersChat {
    static final int LIMIT = 256;
    static final int LONG = 1024;
    static final int GAP = 40;
    static final String EVENTS = "net.fabricmc.fabric.api.client.message.v1.ClientSendMessageEvents";
    private static boolean hooked;
    static final long PART_MS = 2000;
    static final long TPA_MS = 3000;
    private static long lastSend;
    private static boolean anySent;
    static volatile FancyChat fancy;
    static volatile InfiniChat infini;

    private OthersChat() {
    }

    static boolean canSend(long gapMs) {
        return !anySent || System.nanoTime() - lastSend >= gapMs * 1_000_000L;
    }

    static void sent() {
        lastSend = System.nanoTime();
        anySent = true;
    }

    static String fancy(String s) {
        StringBuilder b = new StringBuilder(s.length());
        for (int i = 0; i < s.length(); i++) {
            char c = s.charAt(i);
            if (c >= 'a' && c <= 'z') b.append((char) (0xFF41 + c - 'a'));
            else if (c >= 'A' && c <= 'Z') b.append((char) (0xFF21 + c - 'A'));
            else if (c >= '0' && c <= '9') b.append((char) (0xFF10 + c - '0'));
            else b.append(c);
        }
        return b.toString();
    }

    static List<String> split(String text, int max) {
        List<String> out = new ArrayList<>();
        String rest = text.trim();
        while (rest.length() > max) {
            int cut = rest.lastIndexOf(' ', max);
            if (cut < max / 2) cut = max;
            if (Character.isHighSurrogate(rest.charAt(cut - 1))) cut--;
            out.add(rest.substring(0, cut).trim());
            rest = rest.substring(cut).trim();
        }
        if (!rest.isEmpty()) out.add(rest);
        return out;
    }

    static String normalize(String s) throws ReflectiveOperationException {
        return String.valueOf(OthersKit.NORMALIZE.call(null, s.trim()));
    }

    static void hook() {
        if (hooked) return;
        hooked = true;
        Hooks.listen(EVENTS, "MODIFY_CHAT", null, a -> {
            String msg = a.length > 0 && a[0] != null ? String.valueOf(a[0]) : "";
            try {
                FancyChat f = fancy;
                if (f != null && f.live) return fancy(msg);
            } catch (Throwable t) {
                Tools.problem(t);
            }
            return msg;
        });
        Hooks.listen(EVENTS, "ALLOW_CHAT", Boolean.TRUE, a -> {
            try {
                InfiniChat c = infini;
                if (c != null && c.live && a.length > 0 && a[0] != null) return c.allow(String.valueOf(a[0]));
            } catch (Throwable t) {
                Tools.problem(t);
            }
            return Boolean.TRUE;
        });
    }

    static final class FancyChat extends Mod {
        FancyChat() {
            super("fancychat", "Fancy chat");
            fancy = this;
        }

        @Override
        void on() {
            hook();
        }
    }

    static final class InfiniChat extends Mod {
        final Deque<String> parts = new ArrayDeque<>();
        volatile int total, sentParts;
        boolean sending;
        int next;

        InfiniChat() {
            super("infinichat", "Infinite chat");
            infini = this;
        }

        @Override
        void on() {
            hook();
            parts.clear();
            total = 0;
        }

        @Override
        void off() throws ReflectiveOperationException {
            if (!parts.isEmpty()) Tools.note("Long message stopped: " + parts.size() + " parts were not sent");
            parts.clear();
            total = 0;
            Object box = box();
            if (box != null && OthersKit.BOX_MAX.i(box) > LIMIT) OthersKit.BOX_SET_MAX.call(box, LIMIT);
        }

        static Object box() throws ReflectiveOperationException {
            Object s = OthersKit.screen();
            return OthersKit.CHAT_SCREEN.has(s) ? OthersKit.CHAT_INPUT.of(s) : null;
        }

        Boolean allow(String msg) throws ReflectiveOperationException {
            if (sending) return Boolean.TRUE;
            Object box = box();
            if (box == null) return Boolean.TRUE;
            String full = normalize(String.valueOf(OthersKit.BOX_VALUE.call(box)));
            if (full.length() <= LIMIT || full.startsWith("/") || !full.startsWith(msg)) return Boolean.TRUE;
            if (!parts.isEmpty()) {
                Tools.note("Wait until your last long message is sent");
                return Boolean.FALSE;
            }
            parts.addAll(split(full, LIMIT));
            total = parts.size();
            sentParts = 0;
            next = OthersKit.ticks();
            return Boolean.FALSE;
        }

        @Override
        void tick() throws ReflectiveOperationException {
            Object box = box();
            if (box != null && OthersKit.BOX_MAX.i(box) < LONG) OthersKit.BOX_SET_MAX.call(box, LONG);
            if (parts.isEmpty() || OthersKit.ticks() < next || !canSend(PART_MS)) return;
            Object c = OthersKit.connection();
            if (c == null) {
                parts.clear();
                return;
            }
            String part = parts.pollFirst();
            sending = true;
            try {
                OthersKit.SEND_CHAT.call(c, part);
            } finally {
                sending = false;
            }
            sent();
            sentParts++;
            next = OthersKit.ticks() + GAP;
        }

        @Override
        String text() {
            int t = total;
            return live && t > 0 && sentParts < t ? "Sending part " + (sentParts + 1) + " of " + t : null;
        }
    }

    static final class AntiSpam extends Mod {
        Object top;
        Object lastEntry;
        String lastText;
        int count;
        volatile int merged;

        AntiSpam() {
            super("antispam", "Anti spam");
        }

        @Override
        void on() {
            top = null;
            lastEntry = null;
            lastText = null;
            count = 0;
        }

        static int find(List<?> list, Object o) {
            int n = Math.min(list.size(), 120);
            for (int i = 0; i < n; i++)
                if (list.get(i) == o) return i;
            return -1;
        }

        static Object counted(Object msg, int count) throws ReflectiveOperationException {
            Object tail = OthersKit.STYLE.call(OthersKit.LITERAL.call(null, " [x" + count + "]"), OthersKit.GRAY.get());
            Object content = OthersKit.APPEND.call(OthersKit.TEXT_COPY.call(OthersKit.MSG_CONTENT.call(msg)), tail);
            return OthersKit.MSG_NEW.make(OthersKit.MSG_TIME.call(msg), content, OthersKit.MSG_SIGNATURE.call(msg), OthersKit.MSG_SOURCE.call(msg),
                    OthersKit.MSG_TAG.call(msg));
        }

        static String plain(Object msg) throws ReflectiveOperationException {
            return String.valueOf(OthersKit.TEXT.call(OthersKit.MSG_CONTENT.call(msg)));
        }

        static void put(List<?> list, int i, Object v) throws ReflectiveOperationException {
            List.class.getMethod("set", int.class, Object.class).invoke(list, i, v);
        }

        boolean merge(List<?> list) throws ReflectiveOperationException {
            if (list.isEmpty()) {
                on();
                return false;
            }
            int at = top == null ? -1 : find(list, top);
            if (at < 0) {
                top = list.get(0);
                lastEntry = top;
                lastText = plain(top);
                count = 1;
                return false;
            }
            boolean changed = false;
            for (int i = at - 1; i >= 0; i--) {
                Object msg = list.get(i);
                String text = plain(msg);
                int old = lastEntry == null ? -1 : find(list, lastEntry);
                if (text.equals(lastText) && old > i) {
                    count++;
                    list.remove(old);
                    Object fresh = counted(msg, count);
                    put(list, i, fresh);
                    lastEntry = fresh;
                    merged++;
                    changed = true;
                } else {
                    lastText = text;
                    lastEntry = msg;
                    count = 1;
                }
            }
            top = list.get(0);
            return changed;
        }

        @Override
        void tick() throws ReflectiveOperationException {
            Object chat = OthersKit.chat();
            if (chat == null) return;
            Object list = OthersKit.ALL_MESSAGES.of(chat);
            if (!(list instanceof List)) return;
            if (merge((List<?>) list)) OthersKit.REFRESH_CHAT.call(chat);
        }

        @Override
        String text() {
            return live && merged > 0 ? "Merged " + merged + " repeated messages" : null;
        }
    }

    static final class MassTpa extends Mod {
        volatile String word = "tpa";
        final Deque<String> names = new ArrayDeque<>();
        volatile int sent, total;
        int next;

        MassTpa() {
            super("masstpa", "Mass TPA");
            words("m_masstpa_command", s -> word = s);
        }

        static String command(String w) {
            String c = w == null ? "" : w.trim().toLowerCase(Locale.ROOT);
            while (c.startsWith("/")) c = c.substring(1);
            return c.matches("[a-z0-9_:.-]{1,32}") ? c : "tpa";
        }

        @Override
        void on() throws ReflectiveOperationException {
            names.clear();
            sent = 0;
            total = 0;
            Object c = OthersKit.connection();
            Object p = OthersKit.player();
            if (c == null || p == null) return;
            Object me = OthersKit.PROFILE_ID.call(OthersKit.GAME_PROFILE.call(p));
            for (Object info : (Iterable<?>) OthersKit.ONLINE.call(c)) {
                Object profile = OthersKit.PROFILE.call(info);
                if (profile == null || me.equals(OthersKit.PROFILE_ID.call(profile))) continue;
                String n = String.valueOf(OthersKit.PROFILE_NAME.call(profile));
                if (n.matches("[A-Za-z0-9_]{1,16}")) names.add(n);
            }
            total = names.size();
            next = OthersKit.ticks();
        }

        @Override
        void off() {
            if (!names.isEmpty()) Tools.note("Mass TPA stopped, " + names.size() + " players left");
            names.clear();
        }

        @Override
        void tick() throws ReflectiveOperationException {
            if (total == 0) {
                stop("Nobody else is online");
                return;
            }
            if (names.isEmpty()) {
                stop("Sent /" + command(word) + " to " + sent + (sent == 1 ? " player" : " players"));
                return;
            }
            if (OthersKit.ticks() < next || !canSend(TPA_MS)) return;
            Object c = OthersKit.connection();
            if (c == null) return;
            OthersKit.SEND_COMMAND.call(c, command(word) + " " + names.pollFirst());
            OthersChat.sent();
            sent++;
            next = OthersKit.ticks() + 60;
        }

        @Override
        String text() {
            return live && total > 0 ? "Sent " + sent + " of " + total : null;
        }
    }
}
