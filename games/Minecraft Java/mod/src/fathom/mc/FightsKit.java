package fathom.mc;

import java.lang.reflect.Constructor;
import java.lang.reflect.Field;
import java.lang.reflect.Method;
import java.util.List;

final class FightsKit {
    static Class<?> entity, living, player, enemy, stand, crystal, arrow, stack;
    static Method getX, getY, getZ, getId, alive, removed, getBox, eye, ground, water, lava, riding, vehicle, spectator;
    static Method yRot, xRot, setYRot, setXRot, setPos, uuid, name, allied, sprinting;
    static Method health, dying, mainHand, offHand, bySlot, using, usingTicks, absorb, climb, sight, swing, gliding;
    static Method strength, entityReach, blockReach, creative, inventory, getSelected, setSelected, invItem;
    static Method empty, item, comp;
    static Method attack, useOn, use, click, release;
    static Method entities, state, noCollision, block, air, carried, screen, setScreen;
    static Field fPlayer, fLevel, fGameMode, fHit, fPick, fGui, fXo, fYo, fZo, fFall, fCollide, fMenu, fInvMenu, fMenuId;
    static Field fMinX, fMinY, fMinZ, fMaxX, fMaxY, fMaxZ, fVx, fVy, fVz, fKeys, fMove;
    static Constructor<?> vec3, aabb, blockPos, blockHit, input, vec2;
    static Method kFwd, kBack, kLeft, kRight, kJump, kShift, kSprint, motion;
    static Object MAIN, OFF, UP, PICKUP, QUICK, SWAP;
    private static volatile boolean loaded;

    private FightsKit() {
    }

    static void load() throws ReflectiveOperationException {
        if (loaded) return;
        entity = R.need("net.minecraft.world.entity.Entity");
        living = R.need("net.minecraft.world.entity.LivingEntity");
        player = R.need("net.minecraft.world.entity.player.Player");
        enemy = R.need("net.minecraft.world.entity.monster.Enemy");
        stand = R.need("net.minecraft.world.entity.decoration.ArmorStand");
        crystal = R.need("net.minecraft.world.entity.boss.enderdragon.EndCrystal");
        arrow = R.need("net.minecraft.world.entity.projectile.arrow.AbstractArrow");
        stack = R.need("net.minecraft.world.item.ItemStack");
        Class<?> hand = R.need("net.minecraft.world.InteractionHand");
        Class<?> slot = R.need("net.minecraft.world.entity.EquipmentSlot");
        Class<?> box = R.need("net.minecraft.world.phys.AABB");
        Class<?> vec = R.need("net.minecraft.world.phys.Vec3");
        Class<?> pos = R.need("net.minecraft.core.BlockPos");
        Class<?> dir = R.need("net.minecraft.core.Direction");
        Class<?> hitType = R.need("net.minecraft.world.phys.BlockHitResult");
        Class<?> kind = R.need("net.minecraft.world.inventory.ContainerInput");
        Class<?> inv = R.need("net.minecraft.world.entity.player.Inventory");
        Class<?> menu = R.need("net.minecraft.world.inventory.AbstractContainerMenu");
        Class<?> game = R.need("net.minecraft.client.multiplayer.MultiPlayerGameMode");
        Class<?> local = R.need("net.minecraft.client.player.LocalPlayer");
        Class<?> level = R.need("net.minecraft.world.level.Level");
        Class<?> st = R.need("net.minecraft.world.level.block.state.BlockBehaviour$BlockStateBase");
        Class<?> keys = R.need("net.minecraft.world.entity.player.Input");
        Class<?> cin = R.need("net.minecraft.client.player.ClientInput");
        Class<?> mc = R.need("net.minecraft.client.Minecraft");
        Class<?> gui = R.need("net.minecraft.client.gui.Gui");
        Class<?> scr = R.need("net.minecraft.client.gui.screens.Screen");
        Class<?> comps = R.need("net.minecraft.core.component.DataComponentType");
        getX = R.method(entity, "getX");
        getY = R.method(entity, "getY");
        getZ = R.method(entity, "getZ");
        getId = R.method(entity, "getId");
        alive = R.method(entity, "isAlive");
        removed = R.method(entity, "isRemoved");
        getBox = R.method(entity, "getBoundingBox");
        eye = R.method(entity, "getEyeHeight");
        ground = R.method(entity, "onGround");
        water = R.method(entity, "isInWater");
        lava = R.method(entity, "isInLava");
        riding = R.method(entity, "isPassenger");
        vehicle = R.method(entity, "getVehicle");
        spectator = R.method(entity, "isSpectator");
        yRot = R.method(entity, "getYRot");
        xRot = R.method(entity, "getXRot");
        setYRot = R.method(entity, "setYRot", float.class);
        setXRot = R.method(entity, "setXRot", float.class);
        setPos = R.method(entity, "setPos", double.class, double.class, double.class);
        uuid = R.method(entity, "getUUID");
        name = R.method(entity, "getName");
        allied = R.method(entity, "isAlliedTo", entity);
        sprinting = R.method(entity, "isSprinting");
        motion = R.method(entity, "getDeltaMovement");
        health = R.method(living, "getHealth");
        dying = R.method(living, "isDeadOrDying");
        mainHand = R.method(living, "getMainHandItem");
        offHand = R.method(living, "getOffhandItem");
        bySlot = R.method(living, "getItemBySlot", slot);
        using = R.method(living, "isUsingItem");
        usingTicks = R.method(living, "getTicksUsingItem");
        absorb = R.method(living, "getAbsorptionAmount");
        climb = R.method(living, "onClimbable");
        sight = R.method(living, "hasLineOfSight", entity);
        swing = R.method(living, "swing", hand);
        gliding = R.method(living, "isFallFlying");
        strength = R.method(player, "getAttackStrengthScale", float.class);
        entityReach = R.method(player, "entityInteractionRange");
        blockReach = R.method(player, "blockInteractionRange");
        creative = R.method(player, "isCreative");
        inventory = R.method(player, "getInventory");
        getSelected = R.method(inv, "getSelectedSlot");
        setSelected = R.method(inv, "setSelectedSlot", int.class);
        invItem = R.method(inv, "getItem", int.class);
        empty = R.method(stack, "isEmpty");
        item = R.method(stack, "getItem");
        comp = R.method(stack, "get", comps);
        attack = R.method(game, "attack", player, entity);
        useOn = R.method(game, "useItemOn", local, hand, hitType);
        use = R.method(game, "useItem", player, hand);
        click = R.method(game, "handleContainerInput", int.class, int.class, int.class, kind, player);
        release = R.method(game, "releaseUsingItem", player);
        entities = R.method(level, "getEntities", entity, box);
        state = R.method(level, "getBlockState", pos);
        noCollision = R.method(level, "noCollision", entity, box);
        block = R.method(st, "getBlock");
        air = R.method(st, "isAir");
        carried = R.method(menu, "getCarried");
        screen = R.method(gui, "screen");
        setScreen = R.method(gui, "setScreen", scr);
        fPlayer = R.field(mc, "player");
        fLevel = R.field(mc, "level");
        fGameMode = R.field(mc, "gameMode");
        fHit = R.field(mc, "hitResult");
        fPick = R.field(mc, "crosshairPickEntity");
        fGui = R.field(mc, "gui");
        fXo = R.field(entity, "xo");
        fYo = R.field(entity, "yo");
        fZo = R.field(entity, "zo");
        fFall = R.field(entity, "fallDistance");
        fCollide = R.field(entity, "horizontalCollision");
        fMenu = R.field(player, "containerMenu");
        fInvMenu = R.field(player, "inventoryMenu");
        fMenuId = R.field(menu, "containerId");
        fMinX = R.field(box, "minX");
        fMinY = R.field(box, "minY");
        fMinZ = R.field(box, "minZ");
        fMaxX = R.field(box, "maxX");
        fMaxY = R.field(box, "maxY");
        fMaxZ = R.field(box, "maxZ");
        fVx = R.field(vec, "x");
        fVy = R.field(vec, "y");
        fVz = R.field(vec, "z");
        fKeys = R.field(cin, "keyPresses");
        fMove = R.field(cin, "moveVector");
        vec3 = vec.getConstructor(double.class, double.class, double.class);
        aabb = box.getConstructor(double.class, double.class, double.class, double.class, double.class, double.class);
        blockPos = pos.getConstructor(int.class, int.class, int.class);
        blockHit = hitType.getConstructor(vec, dir, pos, boolean.class);
        input = keys.getConstructor(boolean.class, boolean.class, boolean.class, boolean.class, boolean.class, boolean.class, boolean.class);
        vec2 = R.need("net.minecraft.world.phys.Vec2").getConstructor(float.class, float.class);
        kFwd = R.method(keys, "forward");
        kBack = R.method(keys, "backward");
        kLeft = R.method(keys, "left");
        kRight = R.method(keys, "right");
        kJump = R.method(keys, "jump");
        kShift = R.method(keys, "shift");
        kSprint = R.method(keys, "sprint");
        MAIN = R.enumValue("net.minecraft.world.InteractionHand", "MAIN_HAND");
        OFF = R.enumValue("net.minecraft.world.InteractionHand", "OFF_HAND");
        UP = R.enumValue("net.minecraft.core.Direction", "UP");
        PICKUP = R.enumValue("net.minecraft.world.inventory.ContainerInput", "PICKUP");
        QUICK = R.enumValue("net.minecraft.world.inventory.ContainerInput", "QUICK_MOVE");
        SWAP = R.enumValue("net.minecraft.world.inventory.ContainerInput", "SWAP");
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

    static Object me() throws ReflectiveOperationException {
        Object m = Tools.mc;
        return m == null ? null : fPlayer.get(m);
    }

    static Object level() throws ReflectiveOperationException {
        return fLevel.get(Tools.mc);
    }

    static Object game() throws ReflectiveOperationException {
        return fGameMode.get(Tools.mc);
    }

    static boolean screenOpen() throws ReflectiveOperationException {
        Object g = fGui.get(Tools.mc);
        return g != null && call(screen, g) != null;
    }

    static Object openScreen() throws ReflectiveOperationException {
        Object g = fGui.get(Tools.mc);
        return g == null ? null : call(screen, g);
    }

    static void closeScreen() throws ReflectiveOperationException {
        Object g = fGui.get(Tools.mc);
        if (g != null) call(setScreen, g, (Object) null);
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

    static double eyeY(Object e) throws ReflectiveOperationException {
        return y(e) + num(eye, e);
    }

    static double[] box(Object e) throws ReflectiveOperationException {
        Object b = call(getBox, e);
        return new double[] {fMinX.getDouble(b), fMinY.getDouble(b), fMinZ.getDouble(b), fMaxX.getDouble(b), fMaxY.getDouble(b), fMaxZ.getDouble(b)};
    }

    static double[] vel(Object e) throws ReflectiveOperationException {
        Object v = call(motion, e);
        return new double[] {fVx.getDouble(v), fVy.getDouble(v), fVz.getDouble(v)};
    }

    static double[] step(Object e) throws ReflectiveOperationException {
        return new double[] {x(e) - fXo.getDouble(e), y(e) - fYo.getDouble(e), z(e) - fZo.getDouble(e)};
    }

    static double reachTo(Object p, Object e) throws ReflectiveOperationException {
        return toBox(x(p), eyeY(p), z(p), box(e));
    }

    static double toBox(double x, double y, double z, double[] b) {
        double dx = x - Math.max(b[0], Math.min(x, b[3]));
        double dy = y - Math.max(b[1], Math.min(y, b[4]));
        double dz = z - Math.max(b[2], Math.min(z, b[5]));
        return Math.sqrt(dx * dx + dy * dy + dz * dz);
    }

    static float[] look(double fx, double fy, double fz, double tx, double ty, double tz) {
        double dx = tx - fx, dy = ty - fy, dz = tz - fz;
        double flat = Math.sqrt(dx * dx + dz * dz);
        float yaw = (float) (Math.toDegrees(Math.atan2(dz, dx)) - 90.0);
        float pitch = (float) -Math.toDegrees(Math.atan2(dy, flat));
        return new float[] {yaw, pitch};
    }

    static float[] lookAt(Object p, Object e) throws ReflectiveOperationException {
        double[] b = box(e);
        double ty = Math.max(b[1], Math.min(eyeY(p), b[4]));
        ty = Math.max(b[1] + (b[4] - b[1]) * 0.25, Math.min(ty, b[4] - (b[4] - b[1]) * 0.15));
        return look(x(p), eyeY(p), z(p), (b[0] + b[3]) * 0.5, ty, (b[2] + b[5]) * 0.5);
    }

    static float wrap(float deg) {
        float d = deg % 360f;
        if (d >= 180f) d -= 360f;
        if (d < -180f) d += 360f;
        return d;
    }

    static float off(Object p, float[] want) throws ReflectiveOperationException {
        float dy = wrap(want[0] - (float) num(yRot, p));
        float dp = want[1] - (float) num(xRot, p);
        return (float) Math.sqrt(dy * dy + dp * dp);
    }

    static void face(Object p, float[] want, float most) throws ReflectiveOperationException {
        float yaw = (float) num(yRot, p), pitch = (float) num(xRot, p);
        float dy = wrap(want[0] - yaw), dp = want[1] - pitch;
        float len = (float) Math.sqrt(dy * dy + dp * dp);
        if (len > most && len > 0) {
            dy *= most / len;
            dp *= most / len;
        }
        call(setYRot, p, yaw + dy);
        call(setXRot, p, Math.max(-90f, Math.min(90f, pitch + dp)));
    }

    static List<?> near(Object p, double r) throws ReflectiveOperationException {
        double px = x(p), py = y(p), pz = z(p);
        Object b = make(aabb, px - r, py - r, pz - r, px + r, py + r, pz + r);
        Object l = level();
        return l == null ? java.util.Collections.emptyList() : (List<?>) call(entities, l, p, b);
    }

    static List<?> around(double x, double y, double z, double r) throws ReflectiveOperationException {
        Object b = make(aabb, x - r, y - r, z - r, x + r, y + r, z + r);
        return (List<?>) call(entities, level(), null, b);
    }

    static Object pos(int x, int y, int z) throws ReflectiveOperationException {
        return make(blockPos, x, y, z);
    }

    static Object blockAt(int x, int y, int z) throws ReflectiveOperationException {
        return call(block, call(state, level(), pos(x, y, z)));
    }

    static boolean airAt(int x, int y, int z) throws ReflectiveOperationException {
        return is(air, call(state, level(), pos(x, y, z)));
    }

    static Object inv(Object p) throws ReflectiveOperationException {
        return call(inventory, p);
    }

    static int selected(Object p) throws ReflectiveOperationException {
        return R.i(call(getSelected, inv(p)));
    }

    static void select(Object p, int s) throws ReflectiveOperationException {
        if (s >= 0 && s < 9) call(setSelected, inv(p), s);
    }

    static Object slot(Object p, int i) throws ReflectiveOperationException {
        return call(invItem, inv(p), i);
    }

    static boolean none(Object st) throws ReflectiveOperationException {
        return st == null || is(empty, st);
    }

    static Object itemOf(Object st) throws ReflectiveOperationException {
        return st == null ? null : call(item, st);
    }

    static int findHotbar(Object p, Object it) throws ReflectiveOperationException {
        for (int i = 0; i < 9; i++)
            if (itemOf(slot(p, i)) == it) return i;
        return -1;
    }

    static int menuSlot(int invIndex) {
        return invIndex < 9 ? 36 + invIndex : invIndex;
    }

    static boolean menuFree(Object p) throws ReflectiveOperationException {
        Object open = fMenu.get(p), own = fInvMenu.get(p);
        return open == own && none(call(carried, own));
    }

    static void clickSlot(Object p, int menuSlot, int button, Object kind) throws ReflectiveOperationException {
        int id = fMenuId.getInt(fInvMenu.get(p));
        call(click, game(), id, menuSlot, button, kind, p);
    }

    static void hitNow(Object p, Object e) throws ReflectiveOperationException {
        call(attack, game(), p, e);
        call(swing, p, MAIN);
    }

    static Object vec(double x, double y, double z) throws ReflectiveOperationException {
        return make(vec3, x, y, z);
    }

    static void steer(Object in, boolean fwd, boolean jump, boolean sprint) throws ReflectiveOperationException {
        Object k = fKeys.get(in);
        if (k == null) return;
        boolean f = fwd || is(kFwd, k), b = !fwd && is(kBack, k), l = is(kLeft, k), r = is(kRight, k);
        boolean j = jump || is(kJump, k), s = is(kShift, k), sp = sprint || is(kSprint, k);
        fKeys.set(in, make(input, f, b, l, r, j, s, sp));
        if (fwd) {
            float side = (l ? 1f : 0f) - (r ? 1f : 0f);
            float len = (float) Math.sqrt(side * side + 1f);
            fMove.set(in, make(vec2, side / len, 1f / len));
        }
    }

    static String label(Object e) {
        try {
            return Tools.text(call(name, e));
        } catch (Throwable t) {
            return "";
        }
    }
}
