package fathom.mc;

import java.util.UUID;

final class NoClip {
    static volatile boolean want;
    static volatile float speed = 1f;

    private static volatile boolean active;
    private static volatile UUID who;
    private static volatile int landing;
    private static volatile boolean lift;
    private static volatile int grounded;
    private static boolean cullSaved;
    private static boolean cullBefore = true;

    private NoClip() {
    }

    static boolean on() {
        return active;
    }

    static void clientTick(Object mc, Object player, boolean own) throws ReflectiveOperationException {
        boolean run = want && own && player != null;
        if (run && !active) start(mc, player);
        else if (!run && active) stop(mc, player);
        if (!own && want) want = false;
        if (!active) return;
        Object input = R.get(player, "input");
        Class<?> ours = Hooks.inputClass();
        if (ours == null) {
            want = false;
            stop(mc, player);
            Tools.note("NoClip could not start in this Minecraft version");
            return;
        }
        if (input == null || input.getClass() != ours) {
            if (input == null || input.getClass() == R.cls("net.minecraft.client.player.KeyboardInput"))
                R.set(player, "input", R.make(ours, R.get(mc, "options")));
        }
        if (!cullSaved) {
            cullBefore = R.b(R.get(mc, "smartCull"));
            cullSaved = true;
        }
        R.set(mc, "smartCull", false);
    }

    private static void start(Object mc, Object player) throws ReflectiveOperationException {
        who = (UUID) R.call(player, "getUUID");
        landing = 0;
        lift = false;
        active = true;
    }

    private static void stop(Object mc, Object player) throws ReflectiveOperationException {
        if (player != null) {
            landing = 600;
            grounded = 0;
            lift = true;
            active = false;
            Object input = R.get(player, "input");
            Class<?> ours = Hooks.inputClass();
            if (ours != null && input != null && input.getClass() == ours)
                R.set(player, "input", R.make("net.minecraft.client.player.KeyboardInput", R.get(mc, "options")));
            R.set(player, "noPhysics", false);
        } else {
            active = false;
            who = null;
        }
        if (cullSaved) {
            R.set(mc, "smartCull", cullBefore);
            cullSaved = false;
        }
    }

    static void input(Object input) throws ReflectiveOperationException {
        if (!active) return;
        Object mc = Tools.mc;
        if (mc == null) return;
        Object p = R.get(mc, "player");
        if (p == null || R.get(p, "input") != input) return;
        Object keys = R.get(input, "keyPresses");
        double fwd = (R.b(R.call(keys, "forward")) ? 1 : 0) - (R.b(R.call(keys, "backward")) ? 1 : 0);
        double side = (R.b(R.call(keys, "right")) ? 1 : 0) - (R.b(R.call(keys, "left")) ? 1 : 0);
        double up = (R.b(R.call(keys, "jump")) ? 1 : 0) - (R.b(R.call(keys, "shift")) ? 1 : 0);
        boolean fast = R.b(R.call(keys, "sprint"));
        double yaw = Math.toRadians(R.d(R.call(p, "getYRot")));
        double sin = Math.sin(yaw), cos = Math.cos(yaw);
        double x = -sin * fwd - cos * side;
        double z = cos * fwd - sin * side;
        double flat = Math.sqrt(x * x + z * z);
        if (flat > 1) {
            x /= flat;
            z /= flat;
        }
        double v = 0.5 * Math.max(0.5, Math.min(10, speed)) * (fast ? 2 : 1);
        R.set(p, "noPhysics", true);
        R.call(p, "setOnGround", false);
        R.call(p, "resetFallDistance");
        R.call(p, "setDeltaMovement", x * v, up * v, z * v);
        R.set(input, "keyPresses", R.sget("net.minecraft.world.entity.player.Input", "EMPTY"));
        R.set(input, "moveVector", R.sget("net.minecraft.world.phys.Vec2", "ZERO"));
    }

    static void serverTick(Object server) throws ReflectiveOperationException {
        UUID id = who;
        if (id == null) return;
        Object sp = R.call(R.call(server, "getPlayerList"), "getPlayer", id);
        if (sp == null) return;
        if (active) {
            R.set(sp, "noPhysics", true);
            R.call(sp, "resetFallDistance");
            return;
        }
        if (lift) {
            lift = false;
            unstick(sp);
        }
        if (landing <= 0) {
            who = null;
            return;
        }
        landing--;
        R.call(sp, "resetFallDistance");
        boolean ground = R.b(R.call(sp, "onGround")) || R.b(R.call(sp, "isInWater"));
        grounded = ground ? grounded + 1 : 0;
        if (grounded >= 3) landing = 0;
    }

    private static void unstick(Object sp) throws ReflectiveOperationException {
        Object level = R.call(sp, "level");
        Object box = R.call(sp, "getBoundingBox");
        if (R.b(R.call(level, "noCollision", sp, box))) return;
        for (int d = 1; d <= 64; d++) {
            for (int s : new int[] {d, -d}) {
                Object moved = R.call(box, "move", 0.0, (double) s, 0.0);
                if (!R.b(R.call(level, "noCollision", sp, moved))) continue;
                Object pos = R.call(sp, "position");
                R.call(sp, "teleportTo", R.d(R.get(pos, "x")), R.d(R.get(pos, "y")) + s, R.d(R.get(pos, "z")));
                return;
            }
        }
    }

    static boolean allowDamage(Object entity, Object source) throws ReflectiveOperationException {
        UUID id = who;
        if (id == null || entity == null || source == null) return true;
        if (!R.is(entity, "net.minecraft.server.level.ServerPlayer") || !id.equals(R.call(entity, "getUUID"))) return true;
        String kind = String.valueOf(R.call(source, "getMsgId"));
        if (active && (kind.equals("inWall") || kind.equals("fall") || kind.equals("flyIntoWall"))) return false;
        return !(landing > 0 && kind.equals("fall"));
    }

    static void left() {
        active = false;
        who = null;
        landing = 0;
        lift = false;
        cullSaved = false;
    }
}
