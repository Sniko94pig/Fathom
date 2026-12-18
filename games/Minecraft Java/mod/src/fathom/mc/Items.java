package fathom.mc;

import java.util.ArrayList;
import java.util.Collection;
import java.util.LinkedHashMap;
import java.util.List;
import java.util.Map;
import java.util.concurrent.ConcurrentHashMap;

final class Items {
    static final class Entry {
        final String id, name, cat;
        final boolean block;

        Entry(String id, String name, String cat, boolean block) {
            this.id = id;
            this.name = name;
            this.cat = cat;
            this.block = block;
        }
    }

    static volatile int gen;
    static volatile List<Entry> list = new ArrayList<>();
    static volatile List<String> cats = new ArrayList<>();
    private static final Map<String, Object> TEMPLATE = new ConcurrentHashMap<>();
    private static Object builtFor;

    private Items() {
    }

    static void tick(Object level) throws ReflectiveOperationException {
        if (level == null || level == builtFor) return;
        builtFor = level;
        rebuild(level);
    }

    static String key(Object item) throws ReflectiveOperationException {
        Object reg = R.sget("net.minecraft.core.registries.BuiltInRegistries", "ITEM");
        return String.valueOf(R.call(reg, "getKey", item));
    }

    private static void rebuild(Object level) throws ReflectiveOperationException {
        Object features = R.call(level, "enabledFeatures");
        Object access = R.call(level, "registryAccess");
        try {
            R.scall("net.minecraft.world.item.CreativeModeTabs", "tryRebuildTabContents", features, Boolean.FALSE, access);
        } catch (RuntimeException e) {
            Tools.problem(e);
        }
        Map<String, Entry> out = new LinkedHashMap<>();
        List<String> names = new ArrayList<>();
        Class<?> blockItem = R.cls("net.minecraft.world.item.BlockItem");
        for (Object tab : Tools.list(R.scall("net.minecraft.world.item.CreativeModeTabs", "allTabs"))) {
            if (!String.valueOf(R.call(tab, "getType")).equals("CATEGORY")) continue;
            String cat = Tools.text(R.call(tab, "getDisplayName"));
            Object shown = R.call(tab, "getDisplayItems");
            if (!(shown instanceof Collection)) continue;
            boolean any = false;
            for (Object stack : (Collection<?>) shown) {
                Object item = R.call(stack, "getItem");
                String id = key(item);
                if (out.containsKey(id)) continue;
                Object one = R.call(stack, "copyWithCount", 1);
                out.put(id, new Entry(id, Tools.text(R.call(one, "getHoverName")), cat, blockItem != null && blockItem.isInstance(item)));
                TEMPLATE.put(id, one);
                any = true;
            }
            if (any && !names.contains(cat)) names.add(cat);
        }
        Object reg = R.sget("net.minecraft.core.registries.BuiltInRegistries", "ITEM");
        boolean other = false;
        for (Object item : (Iterable<?>) reg) {
            String id = key(item);
            if (out.containsKey(id) || id.equals("minecraft:air")) continue;
            if (!R.b(R.call(item, "isEnabled", features))) continue;
            Object one = R.call(item, "getDefaultInstance");
            if (one == null || R.b(R.call(one, "isEmpty"))) continue;
            out.put(id, new Entry(id, Tools.text(R.call(one, "getHoverName")), "Other", blockItem != null && blockItem.isInstance(item)));
            TEMPLATE.put(id, one);
            other = true;
        }
        if (other) names.add("Other");
        list = new ArrayList<>(out.values());
        cats = names;
        gen++;
        Pictures.want(out.keySet());
    }

    static String json() {
        StringBuilder b = new StringBuilder(list.size() * 64 + 64);
        b.append("{\"gen\":").append(gen).append(",\"cats\":[");
        boolean first = true;
        for (String c : cats) {
            if (!first) b.append(',');
            first = false;
            b.append(Json.quote(c));
        }
        b.append("],\"items\":[");
        first = true;
        for (Entry e : list) {
            if (!first) b.append(',');
            first = false;
            b.append("{\"id\":").append(Json.quote(e.id)).append(",\"name\":").append(Json.quote(e.name)).append(",\"cat\":").append(Json.quote(e.cat));
            if (e.block) b.append(",\"block\":true");
            b.append('}');
        }
        b.append("]}");
        return b.toString();
    }

    static Object template(String id) throws ReflectiveOperationException {
        Object t = TEMPLATE.get(id);
        if (t != null) return t;
        Object rid = R.scall("net.minecraft.resources.Identifier", "tryParse", id);
        if (rid == null) return null;
        Object reg = R.sget("net.minecraft.core.registries.BuiltInRegistries", "ITEM");
        Object item = R.call(reg, "getValue", rid);
        if (item == null || key(item).equals("minecraft:air")) return null;
        return R.call(item, "getDefaultInstance");
    }

    static Object toTag(Object stack) throws ReflectiveOperationException {
        Object level = R.get(Tools.mc, "level");
        if (level == null) return null;
        Object ops = R.call(R.call(level, "registryAccess"), "createSerializationContext", R.sget("net.minecraft.nbt.NbtOps", "INSTANCE"));
        Object codec = R.sget("net.minecraft.world.item.ItemStack", "CODEC");
        Object r = R.call(R.call(codec, "encodeStart", ops, stack), "result");
        return ((java.util.Optional<?>) r).orElse(null);
    }

    static Object fromTag(Object tag, Object server) throws ReflectiveOperationException {
        if (tag == null) return null;
        Object ops = R.call(R.call(server, "registryAccess"), "createSerializationContext", R.sget("net.minecraft.nbt.NbtOps", "INSTANCE"));
        Object codec = R.sget("net.minecraft.world.item.ItemStack", "CODEC");
        Object r = R.call(R.call(codec, "parse", ops, tag), "result");
        return ((java.util.Optional<?>) r).orElse(null);
    }

    private static int count(Object inv, Object item) throws ReflectiveOperationException {
        int size = R.i(R.call(inv, "getContainerSize")), c = 0;
        for (int i = 0; i < size; i++) {
            Object st = R.call(inv, "getItem", i);
            if (R.call(st, "getItem") == item) c += R.i(R.call(st, "getCount"));
        }
        return c;
    }

    static void add(String id, int amount) throws ReflectiveOperationException {
        Object t = template(id);
        if (t == null) {
            Tools.note("No item called " + id);
            return;
        }
        int n = Math.max(1, Math.min(6400, amount));
        String name = Tools.text(R.call(t, "getHoverName"));
        if (Tools.where == Tools.OWN) {
            Object server = Tools.server();
            Object id2 = R.call(R.get(Tools.mc, "player"), "getUUID");
            if (server == null) return;
            Object tag = toTag(R.call(t, "copyWithCount", 1));
            if (tag == null) {
                Tools.note("Could not add " + name);
                return;
            }
            Runnable job = () -> {
                try {
                    Object sp = R.call(R.call(server, "getPlayerList"), "getPlayer", id2);
                    if (sp == null) return;
                    Object base = fromTag(tag, server);
                    if (base == null) {
                        Tools.note("Could not add " + name);
                        return;
                    }
                    Object inv = R.call(sp, "getInventory");
                    Object item = R.call(base, "getItem");
                    int before = count(inv, item);
                    int max = Math.max(1, R.i(R.call(base, "getMaxStackSize")));
                    int left = n;
                    while (left > 0) {
                        int c = Math.min(max, left);
                        Object stack = R.call(base, "copyWithCount", c);
                        if (!R.b(R.call(inv, "add", stack))) break;
                        left -= c;
                    }
                    int added = Math.max(0, count(inv, item) - before);
                    R.call(R.get(sp, "containerMenu"), "broadcastChanges");
                    if (added == 0) Tools.note("Your inventory is full");
                    else if (added < n) Tools.note("Your inventory is full: added " + added + " x " + name);
                    else Tools.note("Added " + n + " x " + name);
                } catch (Throwable e) {
                    Tools.problem(e);
                }
            };
            R.call(server, "execute", job);
            return;
        }
        if (!Tools.gameMode.equals("creative")) {
            Tools.note("On servers this only works in Creative");
            return;
        }
        Object player = R.get(Tools.mc, "player");
        Object gm = R.get(Tools.mc, "gameMode");
        if (player == null || gm == null) return;
        Object inv = R.call(player, "getInventory");
        int max = Math.max(1, R.i(R.call(t, "getMaxStackSize")));
        int left = n, sent = 0;
        int selected = R.i(R.call(inv, "getSelectedSlot"));
        List<Integer> order = new ArrayList<>();
        order.add(selected);
        for (int i = 0; i < 36; i++)
            if (i != selected) order.add(i);
        for (int slot : order) {
            if (left <= 0 || sent >= 36) break;
            Object cur = R.call(inv, "getItem", slot);
            if (!R.b(R.call(cur, "isEmpty"))) continue;
            int c = Math.min(max, left);
            Object stack = R.call(t, "copyWithCount", c);
            R.call(inv, "setItem", slot, stack);
            R.call(gm, "handleCreativeModeItemAdd", stack, slot < 9 ? 36 + slot : slot);
            left -= c;
            sent++;
        }
        if (left == n) Tools.note("Your inventory is full");
        else if (left > 0) Tools.note("Your inventory is full: added " + (n - left) + " x " + name);
        else Tools.note("Added " + n + " x " + name);
    }

    static void spawn(String id, int amount) throws ReflectiveOperationException {
        boolean creative = Tools.gameMode.equals("creative");
        if (Tools.where != Tools.OWN && !creative) {
            Tools.note("Only works in your own world");
            return;
        }
        Object t = template(id);
        if (t == null) {
            Tools.note("No item called " + id);
            return;
        }
        int n = Math.max(1, Math.min(64, amount));
        String name = Tools.text(R.call(t, "getHoverName"));
        if (Tools.where != Tools.OWN) {
            Object gm = R.get(Tools.mc, "gameMode");
            if (gm == null) return;
            int c = Math.min(n, Math.max(1, R.i(R.call(t, "getMaxStackSize"))));
            R.call(gm, "handleCreativeModeItemDrop", R.call(t, "copyWithCount", c));
            Tools.note("Dropped " + c + " x " + name + (c < n ? ". On servers it drops one stack at a time" : ""));
            return;
        }
        Object server = Tools.server();
        Object who = R.call(R.get(Tools.mc, "player"), "getUUID");
        if (server == null) return;
        Object tag = toTag(R.call(t, "copyWithCount", 1));
        if (tag == null) {
            Tools.note("Could not drop " + name);
            return;
        }
        Runnable job = () -> {
            try {
                Object sp = R.call(R.call(server, "getPlayerList"), "getPlayer", who);
                if (sp == null) return;
                Object base = fromTag(tag, server);
                if (base == null) {
                    Tools.note("Could not drop " + name);
                    return;
                }
                int max = Math.max(1, R.i(R.call(base, "getMaxStackSize")));
                int left = n;
                while (left > 0) {
                    int c = Math.min(max, left);
                    R.call(sp, "drop", R.call(base, "copyWithCount", c), Boolean.FALSE, Boolean.FALSE);
                    left -= c;
                }
                Tools.note("Dropped " + n + " x " + name);
            } catch (Throwable e) {
                Tools.problem(e);
            }
        };
        R.call(server, "execute", job);
    }

    static void left() {
        builtFor = null;
    }
}
