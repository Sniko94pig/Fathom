package fathom.mc;

final class G {
    private G() {
    }

    static Object mc() {
        return Tools.mc;
    }

    static Object player() throws ReflectiveOperationException {
        return R.get(Tools.mc, "player");
    }

    static Object level() throws ReflectiveOperationException {
        return R.get(Tools.mc, "level");
    }

    static Object gameMode() throws ReflectiveOperationException {
        return R.get(Tools.mc, "gameMode");
    }

    static Object options() throws ReflectiveOperationException {
        return R.get(Tools.mc, "options");
    }

    static boolean screen() throws ReflectiveOperationException {
        return Tools.screen(Tools.mc);
    }

    static boolean down(String key) throws ReflectiveOperationException {
        return R.b(R.call(R.get(options(), key), "isDown"));
    }

    static boolean creative() {
        return "creative".equals(Tools.gameMode);
    }

    static boolean own() {
        return Tools.where == Tools.OWN;
    }

    static double x(Object e) throws ReflectiveOperationException {
        return R.d(R.call(e, "getX"));
    }

    static double y(Object e) throws ReflectiveOperationException {
        return R.d(R.call(e, "getY"));
    }

    static double z(Object e) throws ReflectiveOperationException {
        return R.d(R.call(e, "getZ"));
    }

    static double eyeY(Object e) throws ReflectiveOperationException {
        return y(e) + R.d(R.call(e, "getEyeHeight"));
    }

    static Object vec(double x, double y, double z) throws ReflectiveOperationException {
        return R.make("net.minecraft.world.phys.Vec3", x, y, z);
    }

    static double[] xyz(Object vec) throws ReflectiveOperationException {
        return new double[] {R.d(R.get(vec, "x")), R.d(R.get(vec, "y")), R.d(R.get(vec, "z"))};
    }

    static double[] vel(Object e) throws ReflectiveOperationException {
        return xyz(R.call(e, "getDeltaMovement"));
    }

    static void vel(Object e, double x, double y, double z) throws ReflectiveOperationException {
        R.call(e, "setDeltaMovement", x, y, z);
    }

    static boolean ground(Object e) throws ReflectiveOperationException {
        return R.b(R.call(e, "onGround"));
    }

    static float yaw(Object e) throws ReflectiveOperationException {
        return (float) R.d(R.call(e, "getYRot"));
    }

    static float pitch(Object e) throws ReflectiveOperationException {
        return (float) R.d(R.call(e, "getXRot"));
    }

    static void turn(Object e, float yaw, float pitch) throws ReflectiveOperationException {
        R.call(e, "setYRot", yaw);
        R.call(e, "setXRot", Math.max(-90f, Math.min(90f, pitch)));
    }

    static float[] angles(Object from, double x, double y, double z) throws ReflectiveOperationException {
        double dx = x - x(from), dy = y - eyeY(from), dz = z - z(from);
        double flat = Math.sqrt(dx * dx + dz * dz);
        float yaw = (float) (Math.toDegrees(Math.atan2(dz, dx)) - 90.0);
        float pitch = (float) -Math.toDegrees(Math.atan2(dy, flat));
        return new float[] {yaw, pitch};
    }

    static float wrap(float deg) {
        float d = deg % 360f;
        if (d >= 180f) d -= 360f;
        if (d < -180f) d += 360f;
        return d;
    }

    static Iterable<?> entities() throws ReflectiveOperationException {
        Object l = level();
        return l == null ? java.util.Collections.emptyList() : (Iterable<?>) R.call(l, "entitiesForRendering");
    }

    static boolean living(Object e) {
        return R.is(e, "net.minecraft.world.entity.LivingEntity");
    }

    static boolean playerLike(Object e) {
        return R.is(e, "net.minecraft.world.entity.player.Player");
    }

    static boolean alive(Object e) throws ReflectiveOperationException {
        return R.b(R.call(e, "isAlive")) && !R.b(R.call(e, "isRemoved"));
    }

    static float health(Object e) throws ReflectiveOperationException {
        return (float) R.d(R.call(e, "getHealth"));
    }

    static float maxHealth(Object e) throws ReflectiveOperationException {
        return (float) R.d(R.call(e, "getMaxHealth"));
    }

    static double dist(Object a, Object b) throws ReflectiveOperationException {
        return R.d(R.call(a, "distanceTo", b));
    }

    static Object hand(boolean main) throws ReflectiveOperationException {
        return R.enumValue("net.minecraft.world.InteractionHand", main ? "MAIN_HAND" : "OFF_HAND");
    }

    static void swing() throws ReflectiveOperationException {
        R.call(player(), "swing", hand(true));
    }

    static void attack(Object target) throws ReflectiveOperationException {
        Object p = player();
        R.call(gameMode(), "attack", p, target);
        R.call(p, "swing", hand(true));
    }

    static Object pos(int x, int y, int z) throws ReflectiveOperationException {
        return R.make("net.minecraft.core.BlockPos", x, y, z);
    }

    static Object block(int x, int y, int z) throws ReflectiveOperationException {
        return R.call(level(), "getBlockState", pos(x, y, z));
    }

    static String id(Object blockOrItem) throws ReflectiveOperationException {
        boolean item = R.is(blockOrItem, "net.minecraft.world.item.Item");
        Object reg = R.sget("net.minecraft.core.registries.BuiltInRegistries", item ? "ITEM" : "BLOCK");
        return String.valueOf(R.call(reg, "getKey", blockOrItem));
    }

    static Object inventory() throws ReflectiveOperationException {
        return R.call(player(), "getInventory");
    }

    static int slot() throws ReflectiveOperationException {
        return R.i(R.call(inventory(), "getSelectedSlot"));
    }

    static void slot(int s) throws ReflectiveOperationException {
        if (s >= 0 && s < 9) R.call(inventory(), "setSelectedSlot", s);
    }

    static Object stack(int s) throws ReflectiveOperationException {
        return R.call(inventory(), "getItem", s);
    }

    static boolean empty(Object stack) throws ReflectiveOperationException {
        return stack == null || R.b(R.call(stack, "isEmpty"));
    }

    static Object item(Object stack) throws ReflectiveOperationException {
        return R.call(stack, "getItem");
    }

    static void say(String text) {
        Tools.note(text);
    }
}
