package fathom.mc;

import java.lang.reflect.Constructor;
import java.lang.reflect.Field;
import java.lang.reflect.InvocationTargetException;
import java.lang.reflect.Method;
import java.util.ArrayList;
import java.util.List;

final class MovesKit {
    interface H {
        Object resolve() throws ReflectiveOperationException;

        String label();
    }

    static final List<H> ALL = new ArrayList<>();

    static final String ENT = "net.minecraft.world.entity.Entity";
    static final String LIV = "net.minecraft.world.entity.LivingEntity";
    static final String PLR = "net.minecraft.world.entity.player.Player";
    static final String LP = "net.minecraft.client.player.LocalPlayer";
    static final String MC = "net.minecraft.client.Minecraft";
    static final String VEC3 = "net.minecraft.world.phys.Vec3";
    static final String VEC2 = "net.minecraft.world.phys.Vec2";
    static final String INP = "net.minecraft.world.entity.player.Input";
    static final String CIN = "net.minecraft.client.player.ClientInput";
    static final String BOXC = "net.minecraft.world.phys.AABB";
    static final String POSC = "net.minecraft.core.BlockPos";
    static final String LVL = "net.minecraft.world.level.Level";
    static final String ABL = "net.minecraft.world.entity.player.Abilities";
    static final String FLS = "net.minecraft.world.level.material.FluidState";
    static final String HOLDER = "net.minecraft.core.Holder";
    static final String ATTR = "net.minecraft.world.entity.ai.attributes.AttributeInstance";
    static final String MOVE_PKT = "net.minecraft.network.protocol.game.ServerboundMovePlayerPacket";

    static final F PLAYER = new F(MC, "player");
    static final F LEVEL = new F(MC, "level");
    static final F OPTIONS = new F(MC, "options");
    static final F GUI = new F(MC, "gui");
    static final M SCREEN = new M("net.minecraft.client.gui.Gui", "screen");
    static final M CONNECTION = new M(MC, "getConnection");
    static final M GAME_MODE_DESTROYING = new M("net.minecraft.client.multiplayer.MultiPlayerGameMode", "isDestroying");
    static final F GAME_MODE = new F(MC, "gameMode");

    static final F INPUT = new F(LP, "input");
    static final F KEYS = new F(CIN, "keyPresses");
    static final F MOVE = new F(CIN, "moveVector");
    static final C INPUT_NEW = new C(INP, "boolean", "boolean", "boolean", "boolean", "boolean", "boolean", "boolean");
    static final S INPUT_EMPTY = new S(INP, "EMPTY");
    static final M[] KEY = {new M(INP, "forward"), new M(INP, "backward"), new M(INP, "left"), new M(INP, "right"), new M(INP, "jump"),
        new M(INP, "shift"), new M(INP, "sprint")};
    static final C VEC2_NEW = new C(VEC2, "float", "float");
    static final F V2X = new F(VEC2, "x");
    static final F V2Y = new F(VEC2, "y");
    static final S VEC2_ZERO = new S(VEC2, "ZERO");

    static final M DELTA = new M(ENT, "getDeltaMovement");
    static final M SET_DELTA = new M(ENT, "setDeltaMovement", "double", "double", "double");
    static final F VX = new F(VEC3, "x");
    static final F VY = new F(VEC3, "y");
    static final F VZ = new F(VEC3, "z");
    static final C VEC3_NEW = new C(VEC3, "double", "double", "double");
    static final S VEC3_ZERO = new S(VEC3, "ZERO");
    static final M ON_GROUND = new M(ENT, "onGround");
    static final M SET_ON_GROUND = new M(ENT, "setOnGround", "boolean");
    static final F H_COLL = new F(ENT, "horizontalCollision");
    static final F FALL = new F(ENT, "fallDistance");
    static final F NO_PHYSICS = new F(ENT, "noPhysics");
    static final F STUCK = new F(ENT, "stuckSpeedMultiplier");
    static final F IN_POWDER = new F(ENT, "isInPowderSnow");
    static final M IN_WATER = new M(ENT, "isInWater");
    static final M IN_LAVA = new M(ENT, "isInLava");
    static final M SPRINTING = new M(ENT, "isSprinting");
    static final M PASSENGER = new M(ENT, "isPassenger");
    static final M IS_VEHICLE = new M(ENT, "isVehicle");
    static final M VEHICLE = new M(ENT, "getVehicle");
    static final M CONTROLLER = new M(ENT, "getControllingPassenger");
    static final M SAME_VEHICLE = new M(ENT, "isPassengerOfSameVehicle", ENT);
    static final M YAW = new M(ENT, "getYRot");
    static final M SET_YAW = new M(ENT, "setYRot", "float");
    static final M PITCH = new M(ENT, "getXRot");
    static final M GX = new M(ENT, "getX");
    static final M GY = new M(ENT, "getY");
    static final M GZ = new M(ENT, "getZ");
    static final M BOX = new M(ENT, "getBoundingBox");
    static final M GRAVITY = new M(ENT, "getGravity");
    static final M ALIVE = new M(ENT, "isAlive");
    static final M REMOVED = new M(ENT, "isRemoved");
    static final M SPECTATOR = new M(ENT, "isSpectator");
    static final M SCORE_NAME = new M(ENT, "getScoreboardName");
    static final M PUSHABLE = new M(ENT, "isPushable");
    static final M PUSHED_BY_FLUID = new M(ENT, "isPushedByFluid");
    static final M MAX_STEP = new M(ENT, "maxUpStep");
    static final M BELOW = new M(ENT, "getBlockPosBelowThatAffectsMyMovement");
    static final M BLOCK_SPEED = new M(ENT, "getBlockSpeedFactor");
    static final M INPUT_VECTOR = new M(ENT, "getInputVector", VEC3, "float", "float");
    static final F FLUID_INTERACTION = new F(ENT, "fluidInteraction");
    static final F TRACKERS = new F("net.minecraft.world.entity.EntityFluidInteraction", "trackerByFluid");
    static final F TRACK_SUM = new F("net.minecraft.world.entity.EntityFluidInteraction$Tracker", "accumulatedCurrent");
    static final F TRACK_COUNT = new F("net.minecraft.world.entity.EntityFluidInteraction$Tracker", "currentCount");
    static final S WATER_TAG = new S("net.minecraft.tags.FluidTags", "WATER");

    static final M FALL_FLYING = new M(LIV, "isFallFlying");
    static final M CLIMBABLE = new M(LIV, "onClimbable");
    static final M SPEED = new M(LIV, "getSpeed");
    static final M USING = new M(LIV, "isUsingItem");
    static final M HAS_EFFECT = new M(LIV, "hasEffect", HOLDER);
    static final M DROP_EFFECT = new M(LIV, "removeEffectNoUpdate", HOLDER);
    static final M ATTRIBUTE = new M(LIV, "getAttribute", HOLDER);
    static final M ATTR_VALUE = new M(LIV, "getAttributeValue", HOLDER);
    static final M FRICTION_SPEED = new M(LIV, "getFrictionInfluencedSpeed", "float");
    static final M FRICTION_FIX = new M(LIV, "computeModifiedFriction", "float", "float");
    static final M BASE = new M(ATTR, "getBaseValue");
    static final M SET_BASE = new M(ATTR, "setBaseValue", "double");
    static final S LEVITATION = new S("net.minecraft.world.effect.MobEffects", "LEVITATION");
    static final S STEP_HEIGHT = new S("net.minecraft.world.entity.ai.attributes.Attributes", "STEP_HEIGHT");
    static final S JUMP_STRENGTH = new S("net.minecraft.world.entity.ai.attributes.Attributes", "JUMP_STRENGTH");
    static final S FRICTION_MOD = new S("net.minecraft.world.entity.ai.attributes.Attributes", "FRICTION_MODIFIER");
    static final S AIR_DRAG_MOD = new S("net.minecraft.world.entity.ai.attributes.Attributes", "AIR_DRAG_MODIFIER");

    static final M ABILITIES = new M(PLR, "getAbilities");
    static final M TRY_GLIDE = new M(PLR, "tryToStartFallFlying");
    static final M CAN_FALL = new M(PLR, "canFallAtLeast", "double", "double", "double");
    static final M UPDATE_ABILITIES = new M(LP, "onUpdateAbilities");
    static final M MODIFY_INPUT = new M(LP, "modifyInput", VEC2);
    static final M ITEM_SPEED = new M(LP, "itemUseSpeedMultiplier");
    static final F AB_FLYING = new F(ABL, "flying");
    static final F AB_MAYFLY = new F(ABL, "mayfly");
    static final M AB_SPEED = new M(ABL, "getFlyingSpeed");
    static final M AB_SET_SPEED = new M(ABL, "setFlyingSpeed", "float");

    static final M BLOCK_STATE = new M(LVL, "getBlockState", POSC);
    static final M FLUID_STATE = new M(LVL, "getFluidState", POSC);
    static final M NO_COLLISION = new M("net.minecraft.world.level.CollisionGetter", "noCollision", ENT, BOXC);
    static final M NEAR = new M("net.minecraft.world.level.EntityGetter", "getEntities", ENT, BOXC);
    static final M PLAYERS = new M("net.minecraft.client.multiplayer.ClientLevel", "players");
    static final C POS_NEW = new C(POSC, "int", "int", "int");
    static final M STATE_BLOCK = new M("net.minecraft.world.level.block.state.BlockBehaviour$BlockStateBase", "getBlock");
    static final M FRICTION = new M("net.minecraft.world.level.block.Block", "getFriction");
    static final M FLUID_TYPE = new M(FLS, "getType");
    static final M FLUID_HEIGHT = new M(FLS, "getHeight", "net.minecraft.world.level.BlockGetter", POSC);
    static final S WATER = new S("net.minecraft.world.level.material.Fluids", "WATER");
    static final S FLOWING_WATER = new S("net.minecraft.world.level.material.Fluids", "FLOWING_WATER");
    static final S POWDER_SNOW = new S("net.minecraft.world.level.block.Blocks", "POWDER_SNOW");

    static final C BOX_NEW = new C(BOXC, "double", "double", "double", "double", "double", "double");
    static final F MIN_X = new F(BOXC, "minX");
    static final F MIN_Y = new F(BOXC, "minY");
    static final F MIN_Z = new F(BOXC, "minZ");
    static final F MAX_X = new F(BOXC, "maxX");
    static final F MAX_Z = new F(BOXC, "maxZ");

    static final K MOVE_CLASS = new K(MOVE_PKT);
    static final F P_X = new F(MOVE_PKT, "x");
    static final F P_Y = new F(MOVE_PKT, "y");
    static final F P_Z = new F(MOVE_PKT, "z");
    static final F P_YAW = new F(MOVE_PKT, "yRot");
    static final F P_PITCH = new F(MOVE_PKT, "xRot");
    static final F P_GROUND = new F(MOVE_PKT, "onGround");
    static final F P_HCOLL = new F(MOVE_PKT, "horizontalCollision");
    static final F P_HAS_POS = new F(MOVE_PKT, "hasPos");
    static final F P_HAS_ROT = new F(MOVE_PKT, "hasRot");
    static final C PKT_POS = new C(MOVE_PKT + "$Pos", "double", "double", "double", "boolean", "boolean");
    static final C PKT_POS_ROT = new C(MOVE_PKT + "$PosRot", "double", "double", "double", "float", "float", "boolean", "boolean");
    static final C PKT_ROT = new C(MOVE_PKT + "$Rot", "float", "float", "boolean", "boolean");
    static final C PKT_STATUS = new C(MOVE_PKT + "$StatusOnly", "boolean", "boolean");
    static final K TELEPORT_CLASS = new K("net.minecraft.network.protocol.game.ClientboundPlayerPositionPacket");
    static final K ABILITIES_CLASS = new K("net.minecraft.network.protocol.game.ClientboundPlayerAbilitiesPacket");
    static final M PKT_CAN_FLY = new M("net.minecraft.network.protocol.game.ClientboundPlayerAbilitiesPacket", "canFly");
    static final M PKT_FLY_SPEED = new M("net.minecraft.network.protocol.game.ClientboundPlayerAbilitiesPacket", "getFlyingSpeed");
    static final C COMMAND_PKT = new C("net.minecraft.network.protocol.game.ServerboundPlayerCommandPacket", ENT,
            "net.minecraft.network.protocol.game.ServerboundPlayerCommandPacket$Action");
    static final S START_GLIDE = new S("net.minecraft.network.protocol.game.ServerboundPlayerCommandPacket$Action", "START_FALL_FLYING");

    static final K LIVING_CLASS = new K(LIV);
    static final K BOAT_CLASS = new K("net.minecraft.world.entity.vehicle.boat.AbstractBoat");
    static final M PUSHABLE_BY = new M("net.minecraft.world.entity.EntitySelector", "pushableBy", ENT);
    static final M TEST = new M("java.util.function.Predicate", "test", "java.lang.Object");

    private MovesKit() {
    }

    static final class M implements H {
        private final String owner;
        private final String name;
        private final String[] params;
        private volatile Method m;

        M(String owner, String name, String... params) {
            this.owner = owner;
            this.name = name;
            this.params = params;
            ALL.add(this);
        }

        Method get() throws ReflectiveOperationException {
            Method x = m;
            if (x == null) {
                Class<?>[] t = new Class<?>[params.length];
                for (int i = 0; i < t.length; i++) t[i] = type(params[i]);
                x = R.method(R.need(owner), name, t);
                m = x;
            }
            return x;
        }

        Object call(Object target, Object... args) throws ReflectiveOperationException {
            Method x = get();
            try {
                return x.invoke(target, args);
            } catch (InvocationTargetException e) {
                throw unwrap(e);
            }
        }

        boolean is(Object target, Object... args) throws ReflectiveOperationException {
            return R.b(call(target, args));
        }

        double num(Object target, Object... args) throws ReflectiveOperationException {
            return R.d(call(target, args));
        }

        @Override
        public Object resolve() throws ReflectiveOperationException {
            return get();
        }

        @Override
        public String label() {
            return owner + "#" + name;
        }
    }

    static final class F implements H {
        private final String owner;
        private final String name;
        private volatile Field f;

        F(String owner, String name) {
            this.owner = owner;
            this.name = name;
            ALL.add(this);
        }

        Field get() throws ReflectiveOperationException {
            Field x = f;
            if (x == null) {
                x = R.field(R.need(owner), name);
                f = x;
            }
            return x;
        }

        Object of(Object o) throws ReflectiveOperationException {
            return get().get(o);
        }

        double d(Object o) throws ReflectiveOperationException {
            return get().getDouble(o);
        }

        float f(Object o) throws ReflectiveOperationException {
            return get().getFloat(o);
        }

        int i(Object o) throws ReflectiveOperationException {
            return get().getInt(o);
        }

        boolean b(Object o) throws ReflectiveOperationException {
            return get().getBoolean(o);
        }

        void set(Object o, Object v) throws ReflectiveOperationException {
            get().set(o, v);
        }

        @Override
        public Object resolve() throws ReflectiveOperationException {
            return get();
        }

        @Override
        public String label() {
            return owner + "." + name;
        }
    }

    static final class C implements H {
        private final String owner;
        private final String[] params;
        private volatile Constructor<?> c;

        C(String owner, String... params) {
            this.owner = owner;
            this.params = params;
            ALL.add(this);
        }

        Constructor<?> get() throws ReflectiveOperationException {
            Constructor<?> x = c;
            if (x == null) {
                Class<?>[] t = new Class<?>[params.length];
                for (int i = 0; i < t.length; i++) t[i] = type(params[i]);
                x = R.need(owner).getDeclaredConstructor(t);
                x.setAccessible(true);
                c = x;
            }
            return x;
        }

        Object make(Object... args) throws ReflectiveOperationException {
            Constructor<?> x = get();
            try {
                return x.newInstance(args);
            } catch (InvocationTargetException e) {
                throw unwrap(e);
            }
        }

        @Override
        public Object resolve() throws ReflectiveOperationException {
            return get();
        }

        @Override
        public String label() {
            return owner + "(" + String.join(",", params) + ")";
        }
    }

    static final class S implements H {
        private final String owner;
        private final String name;
        private volatile Object v;

        S(String owner, String name) {
            this.owner = owner;
            this.name = name;
            ALL.add(this);
        }

        Object get() throws ReflectiveOperationException {
            Object x = v;
            if (x == null) {
                x = R.sget(owner, name);
                if (x == null) throw new NoSuchFieldException(owner + "." + name + " is empty");
                v = x;
            }
            return x;
        }

        @Override
        public Object resolve() throws ReflectiveOperationException {
            return get();
        }

        @Override
        public String label() {
            return owner + "." + name;
        }
    }

    static final class K implements H {
        private final String owner;
        private volatile Class<?> k;

        K(String owner) {
            this.owner = owner;
            ALL.add(this);
        }

        Class<?> get() throws ReflectiveOperationException {
            Class<?> x = k;
            if (x == null) {
                x = R.need(owner);
                k = x;
            }
            return x;
        }

        boolean has(Object o) throws ReflectiveOperationException {
            return o != null && get().isInstance(o);
        }

        @Override
        public Object resolve() throws ReflectiveOperationException {
            return get();
        }

        @Override
        public String label() {
            return owner;
        }
    }

    static ReflectiveOperationException unwrap(InvocationTargetException e) {
        Throwable t = e.getCause();
        if (t instanceof RuntimeException) throw (RuntimeException) t;
        if (t instanceof Error) throw (Error) t;
        return e;
    }

    static Class<?> type(String n) throws ClassNotFoundException {
        switch (n) {
            case "double":
                return double.class;
            case "float":
                return float.class;
            case "int":
                return int.class;
            case "boolean":
                return boolean.class;
            case "long":
                return long.class;
            default:
                return R.need(n);
        }
    }

    static Object player() throws ReflectiveOperationException {
        Object mc = Tools.mc;
        return mc == null ? null : PLAYER.of(mc);
    }

    static Object level() throws ReflectiveOperationException {
        Object mc = Tools.mc;
        return mc == null ? null : LEVEL.of(mc);
    }

    static Object connection() throws ReflectiveOperationException {
        Object mc = Tools.mc;
        return mc == null ? null : CONNECTION.call(mc);
    }

    static Object input(Object p) throws ReflectiveOperationException {
        return INPUT.of(p);
    }

    static boolean mine(Object p, Object in) throws ReflectiveOperationException {
        return p != null && in != null && INPUT.of(p) == in;
    }

    static boolean[] keys(Object in) throws ReflectiveOperationException {
        boolean[] k = new boolean[7];
        if (in == null) return k;
        Object r = KEYS.of(in);
        if (r == null) return k;
        for (int i = 0; i < 7; i++) k[i] = KEY[i].is(r);
        return k;
    }

    static void keys(Object in, boolean[] now) throws ReflectiveOperationException {
        boolean[] was = keys(in);
        KEYS.set(in, INPUT_NEW.make(now[0], now[1], now[2], now[3], now[4], now[5], now[6]));
        if (was[0] != now[0] || was[1] != now[1] || was[2] != now[2] || was[3] != now[3]) MOVE.set(in, walk(now));
    }

    static Object walk(boolean[] k) throws ReflectiveOperationException {
        float x = (k[2] ? 1f : 0f) - (k[3] ? 1f : 0f);
        float y = (k[0] ? 1f : 0f) - (k[1] ? 1f : 0f);
        if (x != 0f && y != 0f) {
            float n = (float) Math.sqrt(2.0);
            x /= n;
            y /= n;
        }
        return VEC2_NEW.make(x, y);
    }

    static void still(Object in) throws ReflectiveOperationException {
        KEYS.set(in, INPUT_EMPTY.get());
        MOVE.set(in, VEC2_ZERO.get());
    }

    static float[] move(Object in) throws ReflectiveOperationException {
        Object v = MOVE.of(in);
        return v == null ? new float[2] : new float[] {V2X.f(v), V2Y.f(v)};
    }

    static void move(Object in, float x, float y) throws ReflectiveOperationException {
        MOVE.set(in, VEC2_NEW.make(x, y));
    }

    static double[] vel(Object e) throws ReflectiveOperationException {
        Object v = DELTA.call(e);
        return new double[] {VX.d(v), VY.d(v), VZ.d(v)};
    }

    static void vel(Object e, double x, double y, double z) throws ReflectiveOperationException {
        SET_DELTA.call(e, x, y, z);
    }

    static boolean ground(Object e) throws ReflectiveOperationException {
        return ON_GROUND.is(e);
    }

    static void ground(Object e, boolean on) throws ReflectiveOperationException {
        SET_ON_GROUND.call(e, on);
    }

    static boolean water(Object e) throws ReflectiveOperationException {
        return IN_WATER.is(e);
    }

    static boolean lava(Object e) throws ReflectiveOperationException {
        return IN_LAVA.is(e);
    }

    static boolean riding(Object e) throws ReflectiveOperationException {
        return PASSENGER.is(e);
    }

    static boolean gliding(Object e) throws ReflectiveOperationException {
        return FALL_FLYING.is(e);
    }

    static boolean climbing(Object e) throws ReflectiveOperationException {
        return CLIMBABLE.is(e);
    }

    static boolean bumping(Object e) throws ReflectiveOperationException {
        return H_COLL.b(e);
    }

    static double fall(Object e) throws ReflectiveOperationException {
        return FALL.d(e);
    }

    static Object abilities(Object p) throws ReflectiveOperationException {
        return ABILITIES.call(p);
    }

    static boolean flying(Object p) throws ReflectiveOperationException {
        return AB_FLYING.b(abilities(p));
    }

    static boolean busy(Object p) throws ReflectiveOperationException {
        return riding(p) || flying(p) || gliding(p);
    }

    static float yaw(Object e) throws ReflectiveOperationException {
        return (float) YAW.num(e);
    }

    static float pitch(Object e) throws ReflectiveOperationException {
        return (float) PITCH.num(e);
    }

    static double x(Object e) throws ReflectiveOperationException {
        return GX.num(e);
    }

    static double y(Object e) throws ReflectiveOperationException {
        return GY.num(e);
    }

    static double z(Object e) throws ReflectiveOperationException {
        return GZ.num(e);
    }

    static Object pos(int x, int y, int z) throws ReflectiveOperationException {
        return POS_NEW.make(x, y, z);
    }

    static Object block(Object level, int x, int y, int z) throws ReflectiveOperationException {
        return STATE_BLOCK.call(BLOCK_STATE.call(level, pos(x, y, z)));
    }

    static double waterTop(Object level, int x, int y, int z) throws ReflectiveOperationException {
        Object pos = pos(x, y, z);
        Object fluid = FLUID_STATE.call(level, pos);
        if (fluid == null) return Double.NaN;
        Object type = FLUID_TYPE.call(fluid);
        if (type != WATER.get() && type != FLOWING_WATER.get()) return Double.NaN;
        return y + FLUID_HEIGHT.num(fluid, level, pos);
    }

    static double attr(Object p, S which) throws ReflectiveOperationException {
        return ATTR_VALUE.num(p, which.get());
    }

    static double clamp(double v, double lo, double hi) {
        return v < lo ? lo : v > hi ? hi : v;
    }

    static float wrap(float deg) {
        float d = deg % 360f;
        if (d >= 180f) d -= 360f;
        if (d < -180f) d += 360f;
        return d;
    }

    static double[] accel(Object p, Object in) throws ReflectiveOperationException {
        Object v = MOVE.of(in);
        if (v == null) return new double[3];
        Object m = MODIFY_INPUT.call(p, v);
        float mx = V2X.f(m), my = V2Y.f(m);
        if (mx == 0f && my == 0f) return new double[3];
        Object level = level();
        float block = level == null ? 0.6f : (float) FRICTION.num(STATE_BLOCK.call(BLOCK_STATE.call(level, BELOW.call(p))));
        float f = (float) FRICTION_FIX.num(null, block, (float) attr(p, FRICTION_MOD));
        float drag = (float) FRICTION_FIX.num(null, 0.91f, (float) attr(p, AIR_DRAG_MOD));
        float speed = (float) FRICTION_SPEED.num(p, f);
        Object a = INPUT_VECTOR.call(null, VEC3_NEW.make((double) mx, 0.0, (double) my), speed, yaw(p));
        return new double[] {VX.d(a), VZ.d(a), f * drag};
    }

    static boolean isMove(Object packet) throws ReflectiveOperationException {
        return MOVE_CLASS.has(packet);
    }

    static boolean grounded(Object packet) throws ReflectiveOperationException {
        return P_GROUND.b(packet);
    }

    static Object landed(Object packet, boolean onGround) throws ReflectiveOperationException {
        boolean pos = P_HAS_POS.b(packet), rot = P_HAS_ROT.b(packet), hc = P_HCOLL.b(packet);
        if (pos && rot)
            return PKT_POS_ROT.make(P_X.d(packet), P_Y.d(packet), P_Z.d(packet), P_YAW.f(packet), P_PITCH.f(packet), onGround, hc);
        if (pos) return PKT_POS.make(P_X.d(packet), P_Y.d(packet), P_Z.d(packet), onGround, hc);
        if (rot) return PKT_ROT.make(P_YAW.f(packet), P_PITCH.f(packet), onGround, hc);
        return PKT_STATUS.make(onGround, hc);
    }

    static double jumpPower(double height) {
        double lo = 0.05, hi = 6.0;
        for (int i = 0; i < 60; i++) {
            double mid = (lo + hi) / 2;
            if (rise(mid) < height) lo = mid;
            else hi = mid;
        }
        return hi;
    }

    static double rise(double v) {
        double y = 0, top = 0;
        for (int i = 0; i < 1000 && v > 0; i++) {
            y += v;
            if (y > top) top = y;
            v = (v - 0.08) * 0.98;
        }
        return top;
    }

    static double[] edge(Object p, double mx, double mz, double step) throws ReflectiveOperationException {
        double dx = mx, dz = mz;
        double sx = Math.signum(dx) * 0.05, sz = Math.signum(dz) * 0.05;
        while (dx != 0 && CAN_FALL.is(p, dx, 0.0, step)) {
            if (Math.abs(dx) <= 0.05) {
                dx = 0;
                break;
            }
            dx -= sx;
        }
        while (dz != 0 && CAN_FALL.is(p, 0.0, dz, step)) {
            if (Math.abs(dz) <= 0.05) {
                dz = 0;
                break;
            }
            dz -= sz;
        }
        while (dx != 0 && dz != 0 && CAN_FALL.is(p, dx, dz, step)) {
            dx = Math.abs(dx) <= 0.05 ? 0 : dx - sx;
            dz = Math.abs(dz) <= 0.05 ? 0 : dz - sz;
        }
        return new double[] {dx, dz};
    }

    static final class Base {
        private double orig = Double.NaN;
        private double set = Double.NaN;

        void keep(Object p, S which, double want) throws ReflectiveOperationException {
            Object inst = ATTRIBUTE.call(p, which.get());
            if (inst == null) return;
            double now = BASE.num(inst);
            if (Double.isNaN(orig) || Math.abs(now - set) > 1e-6) orig = now;
            if (Math.abs(now - want) > 1e-6) SET_BASE.call(inst, want);
            set = want;
        }

        void restore(S which) throws ReflectiveOperationException {
            double o = orig, s = set;
            orig = Double.NaN;
            set = Double.NaN;
            Object p = player();
            if (p == null || Double.isNaN(o)) return;
            Object inst = ATTRIBUTE.call(p, which.get());
            if (inst != null && Math.abs(BASE.num(inst) - s) <= 1e-6) SET_BASE.call(inst, o);
        }
    }
}
