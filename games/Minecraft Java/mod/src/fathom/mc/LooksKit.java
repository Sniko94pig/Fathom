package fathom.mc;

import java.lang.reflect.Constructor;
import java.lang.reflect.Field;
import java.lang.reflect.Method;
import java.util.ArrayList;
import java.util.Collections;
import java.util.List;

final class LooksKit {
    static Class<?> entity, living, avatar, player, mob, enemy, itemEntity, stand, local;
    static Method getX, getY, getZ, getBox, alive, removed, invisible, getId, uuid, name, display, eyeHeight;
    static Method yRot, xRot, viewY, viewX, motion, known, ground, spectator, setPos, setYRot, setXRot, vehicle, passenger, blockPos;
    static Method health, maxHealth, absorb, scale, attrValue, attr, hasEffect, removeEffect, mainHand, offHand, using, useItem, useTicks;
    static Method empty, item, entities, players, chunkSource, blockState, vx, vy, vz, getCamera, setCamera, connection, holderValue;
    static Field fPlayer, fLevel, fOptions, fRenderer, fGui, fGameMode, fParticles, fXo, fYo, fZo, fYRotO, fXRotO;
    static Field fMinX, fMinY, fMinZ, fMaxX, fMaxY, fMaxZ, fVx, fVy, fVz, fValue;
    static Constructor<?> vec3, blockPosNew, aabb;
    private static volatile boolean loaded;

    private LooksKit() {
    }

    static void load() throws ReflectiveOperationException {
        if (loaded) return;
        entity = R.need("net.minecraft.world.entity.Entity");
        living = R.need("net.minecraft.world.entity.LivingEntity");
        avatar = R.need("net.minecraft.world.entity.Avatar");
        player = R.need("net.minecraft.world.entity.player.Player");
        mob = R.need("net.minecraft.world.entity.Mob");
        enemy = R.need("net.minecraft.world.entity.monster.Enemy");
        itemEntity = R.need("net.minecraft.world.entity.item.ItemEntity");
        stand = R.need("net.minecraft.world.entity.decoration.ArmorStand");
        local = R.need("net.minecraft.client.player.LocalPlayer");
        Class<?> mc = R.need("net.minecraft.client.Minecraft");
        Class<?> box = R.need("net.minecraft.world.phys.AABB");
        Class<?> vec = R.need("net.minecraft.world.phys.Vec3");
        Class<?> pos = R.need("net.minecraft.core.BlockPos");
        Class<?> vec3i = R.need("net.minecraft.core.Vec3i");
        Class<?> holder = R.need("net.minecraft.core.Holder");
        Class<?> stack = R.need("net.minecraft.world.item.ItemStack");
        Class<?> level = R.need("net.minecraft.client.multiplayer.ClientLevel");
        Class<?> plain = R.need("net.minecraft.world.level.Level");
        Class<?> option = R.need("net.minecraft.client.OptionInstance");
        getX = R.method(entity, "getX");
        getY = R.method(entity, "getY");
        getZ = R.method(entity, "getZ");
        getBox = R.method(entity, "getBoundingBox");
        alive = R.method(entity, "isAlive");
        removed = R.method(entity, "isRemoved");
        invisible = R.method(entity, "isInvisible");
        getId = R.method(entity, "getId");
        uuid = R.method(entity, "getUUID");
        name = R.method(entity, "getName");
        display = R.method(entity, "getDisplayName");
        eyeHeight = R.method(entity, "getEyeHeight");
        yRot = R.method(entity, "getYRot");
        xRot = R.method(entity, "getXRot");
        viewY = R.method(entity, "getViewYRot", float.class);
        viewX = R.method(entity, "getViewXRot", float.class);
        motion = R.method(entity, "getDeltaMovement");
        known = R.method(entity, "getKnownMovement");
        ground = R.method(entity, "onGround");
        spectator = R.method(entity, "isSpectator");
        setPos = R.method(entity, "setPos", double.class, double.class, double.class);
        setYRot = R.method(entity, "setYRot", float.class);
        setXRot = R.method(entity, "setXRot", float.class);
        vehicle = R.method(entity, "getVehicle");
        passenger = R.method(entity, "isPassenger");
        blockPos = R.method(entity, "blockPosition");
        health = R.method(living, "getHealth");
        maxHealth = R.method(living, "getMaxHealth");
        absorb = R.method(living, "getAbsorptionAmount");
        scale = R.method(living, "getScale");
        attrValue = R.method(living, "getAttributeValue", holder);
        attr = R.method(living, "getAttribute", holder);
        hasEffect = R.method(living, "hasEffect", holder);
        removeEffect = R.method(living, "removeEffect", holder);
        mainHand = R.method(living, "getMainHandItem");
        offHand = R.method(living, "getOffhandItem");
        using = R.method(living, "isUsingItem");
        useItem = R.method(living, "getUseItem");
        useTicks = R.method(living, "getTicksUsingItem");
        empty = R.method(stack, "isEmpty");
        item = R.method(stack, "getItem");
        entities = R.method(level, "entitiesForRendering");
        players = R.method(level, "players");
        chunkSource = R.method(level, "getChunkSource");
        blockState = R.method(plain, "getBlockState", pos);
        vx = R.method(vec3i, "getX");
        vy = R.method(vec3i, "getY");
        vz = R.method(vec3i, "getZ");
        getCamera = R.method(mc, "getCameraEntity");
        setCamera = R.method(mc, "setCameraEntity", entity);
        connection = R.method(mc, "getConnection");
        holderValue = R.method(holder, "value");
        fPlayer = R.field(mc, "player");
        fLevel = R.field(mc, "level");
        fOptions = R.field(mc, "options");
        fRenderer = R.field(mc, "gameRenderer");
        fGui = R.field(mc, "gui");
        fGameMode = R.field(mc, "gameMode");
        fParticles = R.field(mc, "particleEngine");
        fXo = R.field(entity, "xo");
        fYo = R.field(entity, "yo");
        fZo = R.field(entity, "zo");
        fYRotO = R.field(entity, "yRotO");
        fXRotO = R.field(entity, "xRotO");
        fMinX = R.field(box, "minX");
        fMinY = R.field(box, "minY");
        fMinZ = R.field(box, "minZ");
        fMaxX = R.field(box, "maxX");
        fMaxY = R.field(box, "maxY");
        fMaxZ = R.field(box, "maxZ");
        fVx = R.field(vec, "x");
        fVy = R.field(vec, "y");
        fVz = R.field(vec, "z");
        fValue = R.field(option, "value");
        vec3 = vec.getConstructor(double.class, double.class, double.class);
        blockPosNew = pos.getConstructor(int.class, int.class, int.class);
        aabb = box.getConstructor(double.class, double.class, double.class, double.class, double.class, double.class);
        loaded = true;
    }

    static Object call(Method m, Object o, Object... a) throws ReflectiveOperationException {
        return R.unwrap(() -> m.invoke(o, a));
    }

    static Object make(Constructor<?> c, Object... a) throws ReflectiveOperationException {
        return R.unwrap(() -> c.newInstance(a));
    }

    static boolean is(Method m, Object o, Object... a) throws ReflectiveOperationException {
        return R.b(call(m, o, a));
    }

    static double num(Method m, Object o, Object... a) throws ReflectiveOperationException {
        return R.d(call(m, o, a));
    }

    static Object mc() {
        return Tools.mc;
    }

    static Object me() throws ReflectiveOperationException {
        Object m = Tools.mc;
        return m == null ? null : fPlayer.get(m);
    }

    static Object level() throws ReflectiveOperationException {
        Object m = Tools.mc;
        return m == null ? null : fLevel.get(m);
    }

    static Object options() throws ReflectiveOperationException {
        Object m = Tools.mc;
        return m == null ? null : fOptions.get(m);
    }

    static double x(Object e) throws ReflectiveOperationException {
        return num(getX, e);
    }

    static double y(Object e) throws ReflectiveOperationException {
        return num(getY, e);
    }

    static double z(Object e) throws ReflectiveOperationException {
        return num(getZ, e);
    }

    static double[] at(Object e, float pt) throws ReflectiveOperationException {
        double x = x(e), y = y(e), z = z(e);
        double ox = fXo.getDouble(e), oy = fYo.getDouble(e), oz = fZo.getDouble(e);
        return new double[] {ox + (x - ox) * pt, oy + (y - oy) * pt, oz + (z - oz) * pt};
    }

    static double[] box(Object e) throws ReflectiveOperationException {
        Object b = call(getBox, e);
        return new double[] {fMinX.getDouble(b), fMinY.getDouble(b), fMinZ.getDouble(b), fMaxX.getDouble(b), fMaxY.getDouble(b), fMaxZ.getDouble(b)};
    }

    static double[] smoothBox(Object e, float pt) throws ReflectiveOperationException {
        double[] b = box(e);
        double x = x(e), y = y(e), z = z(e);
        double dx = (fXo.getDouble(e) - x) * (1 - pt), dy = (fYo.getDouble(e) - y) * (1 - pt), dz = (fZo.getDouble(e) - z) * (1 - pt);
        b[0] += dx;
        b[3] += dx;
        b[1] += dy;
        b[4] += dy;
        b[2] += dz;
        b[5] += dz;
        return b;
    }

    static double[] vec(Object v) throws ReflectiveOperationException {
        return new double[] {fVx.getDouble(v), fVy.getDouble(v), fVz.getDouble(v)};
    }

    static Object vec(double x, double y, double z) throws ReflectiveOperationException {
        return make(vec3, x, y, z);
    }

    static Object pos(int x, int y, int z) throws ReflectiveOperationException {
        return make(blockPosNew, x, y, z);
    }

    static int[] ints(Object p) throws ReflectiveOperationException {
        return new int[] {R.i(call(vx, p)), R.i(call(vy, p)), R.i(call(vz, p))};
    }

    static Object state(Object lvl, Object p) throws ReflectiveOperationException {
        return call(blockState, lvl, p);
    }

    static boolean gone(Object e) throws ReflectiveOperationException {
        return !is(alive, e) || is(removed, e);
    }

    static double dist2(Object a, Object b) throws ReflectiveOperationException {
        double dx = x(a) - x(b), dy = y(a) - y(b), dz = z(a) - z(b);
        return dx * dx + dy * dy + dz * dz;
    }

    static List<Object> near(Object p, double range, Class<?> type, int most) throws ReflectiveOperationException {
        Object lvl = level();
        if (lvl == null || p == null) return Collections.emptyList();
        double px = x(p), py = y(p), pz = z(p), r2 = range * range;
        List<Object> found = new ArrayList<>();
        List<Double> dist = new ArrayList<>();
        for (Object e : (Iterable<?>) call(entities, lvl)) {
            if (e == p || (type != null && !type.isInstance(e))) continue;
            double dx = x(e) - px, dy = y(e) - py, dz = z(e) - pz;
            double d = dx * dx + dy * dy + dz * dz;
            if (d > r2) continue;
            int lo = 0, hi = dist.size();
            while (lo < hi) {
                int mid = (lo + hi) >>> 1;
                if (dist.get(mid) <= d) lo = mid + 1;
                else hi = mid;
            }
            if (lo >= most) continue;
            found.add(lo, e);
            dist.add(lo, d);
            if (found.size() > most) {
                found.remove(found.size() - 1);
                dist.remove(dist.size() - 1);
            }
        }
        return found;
    }

    static String text(Object component) {
        return component == null ? "" : Tools.text(component);
    }

    static String nameOf(Object e) {
        try {
            return text(call(name, e));
        } catch (Throwable t) {
            return "";
        }
    }

    static Object optValue(Object option) throws ReflectiveOperationException {
        return fValue.get(option);
    }

    static void optSet(Object option, Object v) throws ReflectiveOperationException {
        fValue.set(option, v);
    }

    static Object option(String getter) throws ReflectiveOperationException {
        Object o = options();
        return o == null ? null : R.call(o, getter);
    }

    static int fade(int rgb, int alpha) {
        return rgb << 8 | (alpha & 255);
    }

    static int mix(double f) {
        double t = Math.max(0, Math.min(1, f));
        int r = (int) (255 * Math.min(1, 2 * (1 - t)));
        int g = (int) (255 * Math.min(1, 2 * t));
        return Draw.rgba(r, g, 60, 255);
    }
}
