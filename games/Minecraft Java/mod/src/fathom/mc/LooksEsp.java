package fathom.mc;

import java.lang.reflect.Field;
import java.lang.reflect.Method;
import java.util.ArrayList;
import java.util.List;
import java.util.Locale;

final class LooksEsp {
    static final int PLAYER = 0x3FA9FF, HOSTILE = 0xFF4D4D, PASSIVE = 0x4DDB6A, ITEM = 0xFFD24D, GHOST = 0xF2F2F2, PROP = 0xE65CFF;
    static final int MOST = 80;
    static volatile double range = 64;
    static volatile boolean tracers, faces = true;
    static volatile double radarRange = 48;
    static volatile boolean radarPlayers = true, radarMobs = true, radarItems;
    static volatile double tagScale = 1.5;

    static final List<Object> players = new ArrayList<>(), mobs = new ArrayList<>(), items = new ArrayList<>();
    static final List<Object> ghosts = new ArrayList<>(), props = new ArrayList<>(), tnt = new ArrayList<>();
    private static int seenTick = -1, tagTick = -1;
    private static final List<String> tagNames = new ArrayList<>(), tagHealth = new ArrayList<>();
    private static final int[] tagColor = new int[MOST];
    private static Class<?> tntType, fallingType, displayType;
    private static Method fuse, displayState, air;
    private static Field fDestroyPos, fDestroyProgress;
    private static Method destroying;
    private static Mod playerEsp, mobEsp, itemEsp, trueSight, propEsp, radar, healthTags, nameTags, tntTimer;

    private LooksEsp() {
    }

    static void add() {
        playerEsp = new Mod("playeresp", "Player ESP") {
            {
                draws = true;
                shared(this);
            }

            @Override
            void on() throws Exception {
                load();
            }

            @Override
            void tick() throws Exception {
                collect();
            }

            @Override
            void frame(Draw d) throws Exception {
                boxes(d, players, PLAYER, false);
            }
        };
        mobEsp = new Mod("mobesp", "Mob ESP") {
            {
                draws = true;
            }

            @Override
            void on() throws Exception {
                load();
            }

            @Override
            void tick() throws Exception {
                collect();
            }

            @Override
            void frame(Draw d) throws Exception {
                boxes(d, mobs, -1, false);
            }
        };
        itemEsp = new Mod("itemesp", "Item ESP") {
            {
                draws = true;
            }

            @Override
            void on() throws Exception {
                load();
            }

            @Override
            void tick() throws Exception {
                collect();
            }

            @Override
            void frame(Draw d) throws Exception {
                boxes(d, items, ITEM, false);
            }
        };
        trueSight = new Mod("truesight", "True sight") {
            {
                draws = true;
            }

            @Override
            void on() throws Exception {
                load();
            }

            @Override
            void tick() throws Exception {
                collect();
            }

            @Override
            void frame(Draw d) throws Exception {
                boxes(d, ghosts, GHOST, false);
            }

            @Override
            String text() {
                return live ? ghosts.size() + " invisible nearby" : null;
            }
        };
        propEsp = new Mod("prophuntesp", "Prophunt ESP") {
            {
                draws = true;
            }

            @Override
            void on() throws Exception {
                load();
            }

            @Override
            void tick() throws Exception {
                collect();
            }

            @Override
            void frame(Draw d) throws Exception {
                boxes(d, props, PROP, true);
            }

            @Override
            String text() {
                return live ? props.size() + " fake blocks nearby" : null;
            }
        };
        radar = new Mod("radar", "Radar") {
            {
                draws = true;
                num("m_radar_range", v -> radarRange = Math.max(8, Math.min(128, v)));
                opt("m_radar_players", v -> radarPlayers = v);
                opt("m_radar_mobs", v -> radarMobs = v);
                opt("m_radar_items", v -> radarItems = v);
            }

            @Override
            void on() throws Exception {
                load();
            }

            @Override
            void tick() throws Exception {
                collect();
            }

            @Override
            void frame(Draw d) throws Exception {
                drawRadar(d);
            }
        };
        healthTags = new Mod("healthtags", "Health tags") {
            {
                draws = true;
            }

            @Override
            void on() throws Exception {
                load();
            }

            @Override
            void tick() throws Exception {
                tags();
            }

            @Override
            void frame(Draw d) throws Exception {
                drawHealth(d);
            }
        };
        nameTags = new Mod("nametags", "Name tags") {
            {
                draws = true;
                num("m_nametags_scale", v -> tagScale = Math.max(0.5, Math.min(3, v)));
            }

            @Override
            void on() throws Exception {
                load();
            }

            @Override
            void tick() throws Exception {
                tags();
            }

            @Override
            void frame(Draw d) throws Exception {
                drawNames(d);
            }
        };
        tntTimer = new Mod("tnttimer", "TNT timer") {
            {
                draws = true;
            }

            @Override
            void on() throws Exception {
                load();
            }

            @Override
            void tick() throws Exception {
                collect();
            }

            @Override
            void frame(Draw d) throws Exception {
                drawTnt(d);
            }
        };
        Mod mining = new Mod("overlay", "Mining overlay") {
            {
                draws = true;
            }

            @Override
            void on() throws Exception {
                load();
            }

            @Override
            void frame(Draw d) throws Exception {
                drawMining(d);
            }
        };
        Mods.add(playerEsp);
        Mods.add(mobEsp);
        Mods.add(itemEsp);
        Mods.add(trueSight);
        Mods.add(propEsp);
        Mods.add(radar);
        Mods.add(healthTags);
        Mods.add(nameTags);
        Mods.add(tntTimer);
        Mods.add(mining);
    }

    private static void shared(Mod m) {
        m.num("m_esp_range", v -> range = Math.max(8, Math.min(256, v)));
        m.opt("m_esp_tracers", v -> tracers = v);
        m.opt("m_esp_faces", v -> faces = v);
    }

    static void load() throws ReflectiveOperationException {
        LooksKit.load();
        if (fuse != null) return;
        tntType = R.need("net.minecraft.world.entity.item.PrimedTnt");
        fallingType = R.need("net.minecraft.world.entity.item.FallingBlockEntity");
        displayType = R.need("net.minecraft.world.entity.Display$BlockDisplay");
        displayState = R.method(displayType, "getBlockState");
        air = R.method(R.need("net.minecraft.world.level.block.state.BlockBehaviour$BlockStateBase"), "isAir");
        Class<?> game = R.need("net.minecraft.client.multiplayer.MultiPlayerGameMode");
        fDestroyPos = R.field(game, "destroyBlockPos");
        fDestroyProgress = R.field(game, "destroyProgress");
        destroying = R.method(game, "isDestroying");
        fuse = R.method(tntType, "getFuse");
    }

    private static boolean on(Mod m) {
        return m != null && m.live;
    }

    static void collect() throws ReflectiveOperationException {
        if (seenTick == Mods.ticks) return;
        seenTick = Mods.ticks;
        players.clear();
        mobs.clear();
        items.clear();
        ghosts.clear();
        props.clear();
        tnt.clear();
        Object p = LooksKit.me(), lvl = LooksKit.level();
        if (p == null || lvl == null) return;
        double r = range;
        if (on(radar)) r = Math.max(r, radarRange);
        double r2 = r * r, t2 = 64.0 * 64.0;
        double px = LooksKit.x(p), py = LooksKit.y(p), pz = LooksKit.z(p);
        List<double[]> keys = new ArrayList<>();
        List<Object> all = new ArrayList<>();
        for (Object e : (Iterable<?>) LooksKit.call(LooksKit.entities, lvl)) {
            if (e == p) continue;
            double dx = LooksKit.x(e) - px, dy = LooksKit.y(e) - py, dz = LooksKit.z(e) - pz;
            double d = dx * dx + dy * dy + dz * dz;
            if (d > Math.max(r2, t2)) continue;
            keys.add(new double[] {d, all.size()});
            all.add(e);
        }
        keys.sort((a, b) -> Double.compare(a[0], b[0]));
        double e2 = range * range;
        for (double[] k : keys) {
            Object e = all.get((int) k[1]);
            double d = k[0];
            if (tntType.isInstance(e)) {
                if (d <= t2 && tnt.size() < MOST) tnt.add(e);
                continue;
            }
            if (d > r2) continue;
            if (LooksKit.avatar.isInstance(e)) {
                if (players.size() < MOST) players.add(e);
            } else if (LooksKit.living.isInstance(e) && !LooksKit.stand.isInstance(e)) {
                if (mobs.size() < MOST) mobs.add(e);
            } else if (LooksKit.itemEntity.isInstance(e)) {
                if (items.size() < MOST) items.add(e);
            } else if (d <= e2 && (fallingType.isInstance(e) || displayType.isInstance(e))) {
                if (props.size() < MOST && still(e)) props.add(e);
            }
            if (d <= e2 && LooksKit.living.isInstance(e) && !LooksKit.stand.isInstance(e) && ghosts.size() < MOST && LooksKit.is(LooksKit.invisible, e))
                ghosts.add(e);
        }
    }

    private static boolean still(Object e) throws ReflectiveOperationException {
        if (LooksKit.x(e) != LooksKit.fXo.getDouble(e) || LooksKit.y(e) != LooksKit.fYo.getDouble(e) || LooksKit.z(e) != LooksKit.fZo.getDouble(e)) return false;
        if (displayType.isInstance(e)) {
            Object s = LooksKit.call(displayState, e);
            return s != null && !LooksKit.is(air, s);
        }
        return true;
    }

    static int colorOf(Object e) {
        if (LooksKit.avatar.isInstance(e)) return PLAYER;
        if (LooksKit.itemEntity.isInstance(e)) return ITEM;
        return LooksKit.enemy.isInstance(e) ? HOSTILE : PASSIVE;
    }

    private static void boxes(Draw d, List<Object> list, int rgb, boolean blocks) throws ReflectiveOperationException {
        double r2 = range * range;
        Object p = LooksKit.me();
        if (p == null) return;
        int flags = Draw.EDGES | Draw.THROUGH | (faces ? Draw.FACES : 0);
        for (Object e : list) {
            if (LooksKit.dist2(p, e) > r2) continue;
            int c = LooksKit.fade(rgb < 0 ? colorOf(e) : rgb, 255);
            double[] b;
            if (blocks && displayType.isInstance(e)) {
                double x = LooksKit.x(e), y = LooksKit.y(e), z = LooksKit.z(e);
                b = new double[] {x, y, z, x + 1, y + 1, z + 1};
            } else {
                b = LooksKit.smoothBox(e, d.pt);
            }
            d.box(b[0] - 0.05, b[1] - 0.05, b[2] - 0.05, b[3] + 0.05, b[4] + 0.05, b[5] + 0.05, c, flags);
            if (tracers) d.tracer((b[0] + b[3]) * 0.5, (b[1] + b[4]) * 0.5, (b[2] + b[5]) * 0.5, c);
        }
    }

    private static void drawRadar(Draw d) throws ReflectiveOperationException {
        Object p = LooksKit.me();
        if (p == null) return;
        double rr = radarRange;
        d.dot(0, 0, rr, 0xFFFFFFFF, 0);
        double[] me = LooksKit.at(p, d.pt);
        int left = 150;
        if (radarPlayers) left = dots(d, players, me, rr, left);
        if (radarMobs) left = dots(d, mobs, me, rr, left);
        if (radarItems) dots(d, items, me, rr, left);
    }

    private static int dots(Draw d, List<Object> list, double[] me, double rr, int left) throws ReflectiveOperationException {
        for (Object e : list) {
            if (left <= 0) break;
            double[] at = LooksKit.at(e, d.pt);
            double dx = at[0] - me[0], dz = at[2] - me[2];
            if (dx * dx + dz * dz > rr * rr) continue;
            int kind = LooksKit.avatar.isInstance(e) ? 1 : LooksKit.itemEntity.isInstance(e) ? 4 : LooksKit.enemy.isInstance(e) ? 2 : 3;
            d.dot(dx, dz, rr, LooksKit.fade(colorOf(e), 255), kind);
            left--;
        }
        return left;
    }

    private static void tags() throws ReflectiveOperationException {
        collect();
        if (tagTick == Mods.ticks) return;
        tagTick = Mods.ticks;
        tagNames.clear();
        tagHealth.clear();
        boolean names = on(nameTags), hearts = on(healthTags);
        for (int i = 0; i < players.size(); i++) {
            Object e = players.get(i);
            tagNames.add(names ? LooksScreen.shown(LooksKit.text(LooksKit.call(LooksKit.display, e))) : "");
            if (!hearts) {
                tagHealth.add("");
                continue;
            }
            float hp = (float) LooksKit.num(LooksKit.health, e), max = (float) LooksKit.num(LooksKit.maxHealth, e);
            float extra = (float) LooksKit.num(LooksKit.absorb, e);
            tagHealth.add(health(hp, max, extra));
            tagColor[i] = LooksKit.mix(max <= 0 ? 0 : hp / max);
        }
    }

    private static void drawHealth(Draw d) throws ReflectiveOperationException {
        double r2 = range * range;
        Object p = LooksKit.me();
        if (p == null) return;
        double lift = on(nameTags) ? 0.55 + 0.25 * tagScale : 0.5;
        int n = Math.min(players.size(), tagHealth.size());
        for (int i = 0; i < n; i++) {
            Object e = players.get(i);
            String t = tagHealth.get(i);
            if (t.isEmpty() || LooksKit.dist2(p, e) > r2) continue;
            double[] b = LooksKit.smoothBox(e, d.pt);
            d.label((b[0] + b[3]) * 0.5, b[4] + lift, (b[2] + b[5]) * 0.5, t, tagColor[i], 1.0f);
        }
    }

    static String health(float hp, float max, float extra) {
        String t = num(hp) + " / " + num(max);
        if (extra > 0) t += " +" + num(extra);
        return t;
    }

    static String num(float v) {
        float r = Math.round(v * 2f) / 2f;
        return r == Math.floor(r) ? String.valueOf((int) r) : String.format(Locale.ROOT, "%.1f", r);
    }

    private static void drawNames(Draw d) throws ReflectiveOperationException {
        Object p = LooksKit.me();
        if (p == null) return;
        float s = (float) tagScale;
        int count = Math.min(players.size(), tagNames.size());
        for (int i = 0; i < count; i++) {
            String n = tagNames.get(i);
            if (n.isEmpty()) continue;
            double[] b = LooksKit.smoothBox(players.get(i), d.pt);
            d.label((b[0] + b[3]) * 0.5, b[4] + 0.3 + 0.1 * s, (b[2] + b[5]) * 0.5, n, 0xFFFFFFFF, s);
        }
    }

    private static void drawTnt(Draw d) throws ReflectiveOperationException {
        for (Object e : tnt) {
            double[] at = LooksKit.at(e, d.pt);
            int f = R.i(LooksKit.call(fuse, e));
            int tenths = (int) Math.round(Math.max(0, (f - d.pt) / 2.0));
            d.label(at[0], at[1] + 1.3, at[2], tenths / 10 + "." + tenths % 10 + " s", LooksKit.mix(f / 80.0), 1.2f);
        }
    }

    private static void drawMining(Draw d) throws ReflectiveOperationException {
        Object mc = Tools.mc;
        Object game = mc == null ? null : LooksKit.fGameMode.get(mc);
        if (game == null || !LooksKit.is(destroying, game)) return;
        Object pos = fDestroyPos.get(game);
        if (pos == null) return;
        float prog = Math.max(0f, Math.min(1f, fDestroyProgress.getFloat(game)));
        int[] b = LooksKit.ints(pos);
        double h = 0.04 + 0.46 * prog;
        double cx = b[0] + 0.5, cy = b[1] + 0.5, cz = b[2] + 0.5;
        d.box(cx - h, cy - h, cz - h, cx + h, cy + h, cz + h, LooksKit.mix(prog), Draw.FACES | Draw.EDGES);
    }
}
