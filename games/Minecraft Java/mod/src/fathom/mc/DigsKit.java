package fathom.mc;

import java.lang.reflect.Constructor;
import java.lang.reflect.Field;
import java.lang.reflect.InvocationTargetException;
import java.lang.reflect.Method;
import java.util.ArrayList;
import java.util.HashMap;
import java.util.List;
import java.util.Map;

final class DigsKit {
    interface H {
        Object resolve() throws ReflectiveOperationException;

        String label();
    }

    static final List<H> ALL = new ArrayList<>();

    static final String MC = "net.minecraft.client.Minecraft";
    static final String LP = "net.minecraft.client.player.LocalPlayer";
    static final String PLR = "net.minecraft.world.entity.player.Player";
    static final String ENT = "net.minecraft.world.entity.Entity";
    static final String LIV = "net.minecraft.world.entity.LivingEntity";
    static final String GM = "net.minecraft.client.multiplayer.MultiPlayerGameMode";
    static final String LVL = "net.minecraft.world.level.Level";
    static final String BG = "net.minecraft.world.level.BlockGetter";
    static final String ST = "net.minecraft.world.level.block.state.BlockBehaviour$BlockStateBase";
    static final String BS = "net.minecraft.world.level.block.state.BlockState";
    static final String BLK = "net.minecraft.world.level.block.Block";
    static final String POS = "net.minecraft.core.BlockPos";
    static final String V3I = "net.minecraft.core.Vec3i";
    static final String DIR = "net.minecraft.core.Direction";
    static final String VEC = "net.minecraft.world.phys.Vec3";
    static final String BOX = "net.minecraft.world.phys.AABB";
    static final String HIT = "net.minecraft.world.phys.BlockHitResult";
    static final String HR = "net.minecraft.world.phys.HitResult";
    static final String INV = "net.minecraft.world.entity.player.Inventory";
    static final String STACK = "net.minecraft.world.item.ItemStack";
    static final String HAND = "net.minecraft.world.InteractionHand";
    static final String KEY = "net.minecraft.client.KeyMapping";
    static final String OPT = "net.minecraft.client.Options";
    static final String TAG = "net.minecraft.tags.TagKey";
    static final String TYPED = "net.minecraft.core.TypedInstance";
    static final String CLIP = "net.minecraft.world.level.ClipContext";
    static final String FLS = "net.minecraft.world.level.material.FluidState";
    static final String ABL = "net.minecraft.world.entity.player.Abilities";
    static final String CIN = "net.minecraft.client.player.ClientInput";
    static final String INP = "net.minecraft.world.entity.player.Input";

    static final F PLAYER = new F(MC, "player");
    static final F LEVEL = new F(MC, "level");
    static final F GAME = new F(MC, "gameMode");
    static final F OPTIONS = new F(MC, "options");
    static final F GUI = new F(MC, "gui");
    static final F HIT_RESULT = new F(MC, "hitResult");
    static final F RIGHT_DELAY = new F(MC, "rightClickDelay");
    static final F FONT = new F(MC, "font");
    static final M SERVER = new M(MC, "getSingleplayerServer");
    static final M SCREEN = new M("net.minecraft.client.gui.Gui", "screen");
    static final F KEY_ATTACK = new F(OPT, "keyAttack");
    static final F KEY_USE = new F(OPT, "keyUse");
    static final M KEY_DOWN = new M(KEY, "isDown");
    static final M KEY_CLICK = new M(KEY, "consumeClick");
    static final F KEY_COUNT = new F(KEY, "clickCount");

    static final M START = new M(GM, "startDestroyBlock", POS, DIR);
    static final M CONTINUE = new M(GM, "continueDestroyBlock", POS, DIR);
    static final M STOP = new M(GM, "stopDestroyBlock");
    static final M USE_ON = new M(GM, "useItemOn", LP, HAND, HIT);
    static final M SYNC_SLOT = new M(GM, "ensureHasSentCarriedItem");
    static final F D_POS = new F(GM, "destroyBlockPos");
    static final F D_ITEM = new F(GM, "destroyingItem");
    static final F D_PROGRESS = new F(GM, "destroyProgress");
    static final F D_TICKS = new F(GM, "destroyTicks");
    static final F D_DELAY = new F(GM, "destroyDelay");
    static final F D_ACTIVE = new F(GM, "isDestroying");
    static final M CONSUMES = new M("net.minecraft.world.InteractionResult", "consumesAction");
    static final S PASS = new S("net.minecraft.world.InteractionResult", "PASS");

    static final M GX = new M(ENT, "getX");
    static final M GY = new M(ENT, "getY");
    static final M GZ = new M(ENT, "getZ");
    static final M EYE_Y = new M(ENT, "getEyeY");
    static final M YAW = new M(ENT, "getYRot");
    static final M PITCH = new M(ENT, "getXRot");
    static final M SET_YAW = new M(ENT, "setYRot", "float");
    static final M SET_PITCH = new M(ENT, "setXRot", "float");
    static final M VIEW = new M(ENT, "getViewVector", "float");
    static final M GET_BOX = new M(ENT, "getBoundingBox");
    static final M ON_GROUND = new M(ENT, "onGround");
    static final M DELTA = new M(ENT, "getDeltaMovement");
    static final M SET_DELTA = new M(ENT, "setDeltaMovement", "double", "double", "double");
    static final M IN_WATER = new M(ENT, "isInWater");
    static final M IN_LAVA = new M(ENT, "isInLava");
    static final M RIDING = new M(ENT, "isPassenger");
    static final M SHIFT = new M(ENT, "isShiftKeyDown");
    static final F H_COLL = new F(ENT, "horizontalCollision");
    static final M SWING = new M(LIV, "swing", HAND);
    static final M USING = new M(LIV, "isUsingItem");
    static final M GLIDING = new M(LIV, "isFallFlying");
    static final M MAIN_ITEM = new M(LIV, "getMainHandItem");
    static final M INVENTORY = new M(PLR, "getInventory");
    static final M ABILITIES = new M(PLR, "getAbilities");
    static final M REACH = new M(PLR, "blockInteractionRange");
    static final M MAY_BUILD = new M(PLR, "mayBuild");
    static final F AB_INSTABUILD = new F(ABL, "instabuild");
    static final F AB_FLYING = new F(ABL, "flying");
    static final M SELECTED = new M(INV, "getSelectedSlot");
    static final M SELECT = new M(INV, "setSelectedSlot", "int");
    static final M INV_ITEM = new M(INV, "getItem", "int");
    static final M SET_SLOT_ITEM = new M(INV, "setItem", "int", STACK);

    static final M STACK_EMPTY = new M(STACK, "isEmpty");
    static final M STACK_ITEM = new M(STACK, "getItem");
    static final M STACK_SPEED = new M(STACK, "getDestroySpeed", BS);
    static final M STACK_CORRECT = new M(STACK, "isCorrectToolForDrops", BS);
    static final M STACK_DAMAGEABLE = new M(STACK, "isDamageableItem");
    static final M STACK_DAMAGE = new M(STACK, "getDamageValue");
    static final M STACK_MAX_DAMAGE = new M(STACK, "getMaxDamage");
    static final M STACK_COUNT = new M(STACK, "getCount");
    static final M TYPED_IS = new M(TYPED, "is", TAG);
    static final K BLOCK_ITEM = new K("net.minecraft.world.item.BlockItem");
    static final M ITEM_BLOCK = new M("net.minecraft.world.item.BlockItem", "getBlock");

    static final M STATE = new M(LVL, "getBlockState", POS);
    static final M FLUID = new M(LVL, "getFluidState", POS);
    static final M CLIP_RAY = new M(BG, "clip", CLIP);
    static final M DIMENSION = new M(LVL, "dimension");
    static final M SET_BLOCK = new M(LVL, "setBlock", POS, BS, "int");
    static final M ST_BLOCK = new M(ST, "getBlock");
    static final M ST_AIR = new M(ST, "isAir");
    static final M ST_LIQUID = new M(ST, "liquid");
    static final M ST_HARDNESS = new M(ST, "getDestroySpeed", BG, POS);
    static final M ST_PROGRESS = new M(ST, "getDestroyProgress", PLR, BG, POS);
    static final M ST_REPLACEABLE = new M(ST, "canBeReplaced");
    static final M ST_FLUID = new M(ST, "getFluidState");
    static final M ST_ENTITY = new M(ST, "hasBlockEntity");
    static final M ST_FULL = new M(ST, "isCollisionShapeFullBlock", BG, POS);
    static final M ST_CORRECT = new M(ST, "requiresCorrectToolForDrops");
    static final M ST_BLOCKS_MOTION = new M(ST, "blocksMotion");
    static final M FLUID_EMPTY = new M(FLS, "isEmpty");
    static final M DEFAULT_STATE = new M(BLK, "defaultBlockState");
    static final M AS_ITEM = new M(BLK, "asItem");
    static final M BLOCK_NAME = new M(BLK, "getName");
    static final M TEXT = new M("net.minecraft.network.chat.Component", "getString");
    static final K FALLING = new K("net.minecraft.world.level.block.FallingBlock");
    static final S EMPTY_GETTER = new S("net.minecraft.world.level.EmptyBlockGetter", "INSTANCE");
    static final S POS_ZERO = new S(POS, "ZERO");

    static final C POS_NEW = new C(POS, "int", "int", "int");
    static final M PX = new M(V3I, "getX");
    static final M PY = new M(V3I, "getY");
    static final M PZ = new M(V3I, "getZ");
    static final C VEC_NEW = new C(VEC, "double", "double", "double");
    static final F VX = new F(VEC, "x");
    static final F VY = new F(VEC, "y");
    static final F VZ = new F(VEC, "z");
    static final F MIN_X = new F(BOX, "minX");
    static final F MIN_Y = new F(BOX, "minY");
    static final F MIN_Z = new F(BOX, "minZ");
    static final F MAX_X = new F(BOX, "maxX");
    static final F MAX_Y = new F(BOX, "maxY");
    static final F MAX_Z = new F(BOX, "maxZ");
    static final C HIT_NEW = new C(HIT, VEC, DIR, POS, "boolean");
    static final M HIT_POS = new M(HIT, "getBlockPos");
    static final M HIT_DIR = new M(HIT, "getDirection");
    static final M HIT_TYPE = new M(HR, "getType");
    static final K BLOCK_HIT = new K(HIT);
    static final S TYPE_BLOCK = new S("net.minecraft.world.phys.HitResult$Type", "BLOCK");
    static final S TYPE_MISS = new S("net.minecraft.world.phys.HitResult$Type", "MISS");
    static final C CLIP_NEW = new C(CLIP, VEC, VEC, CLIP + "$Block", CLIP + "$Fluid", ENT);
    static final S CLIP_OUTLINE = new S(CLIP + "$Block", "OUTLINE");
    static final S FLUID_NONE = new S(CLIP + "$Fluid", "NONE");
    static final S FLUID_ANY = new S(CLIP + "$Fluid", "ANY");

    static final S MAIN_HAND = new S(HAND, "MAIN_HAND");
    static final S[] DIRS = {new S(DIR, "DOWN"), new S(DIR, "UP"), new S(DIR, "NORTH"), new S(DIR, "SOUTH"), new S(DIR, "WEST"), new S(DIR, "EAST")};
    static final int[][] STEP = {{0, -1, 0}, {0, 1, 0}, {0, 0, -1}, {0, 0, 1}, {-1, 0, 0}, {1, 0, 0}};
    static final S BLOCK_REGISTRY = new S("net.minecraft.core.registries.BuiltInRegistries", "BLOCK");
    static final S ITEM_REGISTRY = new S("net.minecraft.core.registries.BuiltInRegistries", "ITEM");
    static final M REGISTRY_KEY = new M("net.minecraft.core.Registry", "getKey", "java.lang.Object");
    static final S LOGS = new S("net.minecraft.tags.BlockTags", "LOGS");
    static final S LEAVES = new S("net.minecraft.tags.BlockTags", "LEAVES");
    static final S DIRT_TAG = new S("net.minecraft.tags.BlockTags", "DIRT");

    static final F KEYS = new F(CIN, "keyPresses");
    static final F MOVE = new F(CIN, "moveVector");
    static final F INPUT = new F(LP, "input");
    static final C INPUT_NEW = new C(INP, "boolean", "boolean", "boolean", "boolean", "boolean", "boolean", "boolean");
    static final M[] KEY_OF = {new M(INP, "forward"), new M(INP, "backward"), new M(INP, "left"), new M(INP, "right"), new M(INP, "jump"),
        new M(INP, "shift"), new M(INP, "sprint")};
    static final C VEC2_NEW = new C("net.minecraft.world.phys.Vec2", "float", "float");
    static final F V2X = new F("net.minecraft.world.phys.Vec2", "x");
    static final F V2Y = new F("net.minecraft.world.phys.Vec2", "y");

    private static final Map<Object, String> IDS = new HashMap<>();
    private static final Map<Object, Boolean> BUILDS = new HashMap<>();
    private static final Map<Object, Boolean> PUSHY = new HashMap<>();
    private static final String[] USABLE = {"door", "gate", "button", "lever", "crafting_table", "anvil", "stonecutter", "grindstone", "loom",
        "cartography", "smithing", "fletching", "note_block", "repeater", "cake", "composter", "cauldron", "respawn_anchor", "bed", "bell", "chest",
        "barrel", "furnace", "smoker", "shulker", "hopper", "dispenser", "dropper", "lectern", "jukebox", "beacon", "brewing", "enchanting", "sign",
        "flower_pot", "candle", "redstone_wire", "daylight", "comparator", "crafter", "vault", "decorated_pot", "chiseled_bookshelf", "copper_golem"};
    private static int swung = -1;

    private DigsKit() {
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

        int i(Object target, Object... args) throws ReflectiveOperationException {
            return R.i(call(target, args));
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

    static Object game() throws ReflectiveOperationException {
        Object mc = Tools.mc;
        return mc == null ? null : GAME.of(mc);
    }

    static Object screenNow() throws ReflectiveOperationException {
        Object gui = GUI.of(Tools.mc);
        return gui == null ? null : SCREEN.call(gui);
    }

    static boolean screen() throws ReflectiveOperationException {
        return screenNow() != null;
    }

    static Object key(F which) throws ReflectiveOperationException {
        Object o = OPTIONS.of(Tools.mc);
        return o == null ? null : which.of(o);
    }

    static boolean held(F which) throws ReflectiveOperationException {
        Object k = key(which);
        return k != null && KEY_DOWN.is(k);
    }

    static boolean attackHeld() throws ReflectiveOperationException {
        return held(KEY_ATTACK);
    }

    static boolean useHeld() throws ReflectiveOperationException {
        return held(KEY_USE);
    }

    static boolean busy(Object p) throws ReflectiveOperationException {
        return screen() || USING.is(p);
    }

    static boolean creative(Object p) throws ReflectiveOperationException {
        return AB_INSTABUILD.b(ABILITIES.call(p));
    }

    static boolean flying(Object p) throws ReflectiveOperationException {
        return AB_FLYING.b(ABILITIES.call(p));
    }

    static boolean mayBuild(Object p) throws ReflectiveOperationException {
        return MAY_BUILD.is(p);
    }

    static double reach(Object p) throws ReflectiveOperationException {
        return REACH.num(p);
    }

    static double[] eye(Object p) throws ReflectiveOperationException {
        return new double[] {GX.num(p), EYE_Y.num(p), GZ.num(p)};
    }

    static double[] box(Object e) throws ReflectiveOperationException {
        Object b = GET_BOX.call(e);
        return new double[] {MIN_X.d(b), MIN_Y.d(b), MIN_Z.d(b), MAX_X.d(b), MAX_Y.d(b), MAX_Z.d(b)};
    }

    static double[] vel(Object e) throws ReflectiveOperationException {
        Object v = DELTA.call(e);
        return new double[] {VX.d(v), VY.d(v), VZ.d(v)};
    }

    static double[] look(Object p) throws ReflectiveOperationException {
        Object v = VIEW.call(p, 1.0f);
        return new double[] {VX.d(v), VY.d(v), VZ.d(v)};
    }

    static Object pos(int x, int y, int z) throws ReflectiveOperationException {
        return POS_NEW.make(x, y, z);
    }

    static int[] xyz(Object pos) throws ReflectiveOperationException {
        return new int[] {PX.i(pos), PY.i(pos), PZ.i(pos)};
    }

    static Object vec(double x, double y, double z) throws ReflectiveOperationException {
        return VEC_NEW.make(x, y, z);
    }

    static Object state(Object level, Object pos) throws ReflectiveOperationException {
        return STATE.call(level, pos);
    }

    static Object stateAt(Object level, int x, int y, int z) throws ReflectiveOperationException {
        return STATE.call(level, pos(x, y, z));
    }

    static boolean air(Object st) throws ReflectiveOperationException {
        return st == null || ST_AIR.is(st);
    }

    static boolean replaceable(Object st) throws ReflectiveOperationException {
        return st == null || ST_REPLACEABLE.is(st);
    }

    static boolean blocksMove(Object st) throws ReflectiveOperationException {
        return st != null && ST_BLOCKS_MOTION.is(st);
    }

    static boolean wet(Object st) throws ReflectiveOperationException {
        return st != null && !FLUID_EMPTY.is(ST_FLUID.call(st));
    }

    static Object block(Object st) throws ReflectiveOperationException {
        return ST_BLOCK.call(st);
    }

    static String name(Object st) throws ReflectiveOperationException {
        if (st == null) return "";
        Object n = BLOCK_NAME.call(block(st));
        return n == null ? "" : String.valueOf(TEXT.call(n));
    }

    static boolean tagged(Object stateOrStack, S tag) throws ReflectiveOperationException {
        return stateOrStack != null && TYPED_IS.is(stateOrStack, tag.get());
    }

    static Object dir(int i) throws ReflectiveOperationException {
        return DIRS[i].get();
    }

    static int face(double ex, double ey, double ez, int x, int y, int z) {
        double dx = ex - (x + 0.5), dy = ey - (y + 0.5), dz = ez - (z + 0.5);
        double ax = Math.abs(dx), ay = Math.abs(dy), az = Math.abs(dz);
        if (ay >= ax && ay >= az) return dy > 0 ? 1 : 0;
        if (ax >= az) return dx > 0 ? 5 : 4;
        return dz > 0 ? 3 : 2;
    }

    static int faceOf(double dx, double dy, double dz) {
        double ax = Math.abs(dx), ay = Math.abs(dy), az = Math.abs(dz);
        if (ay >= ax && ay >= az) return dy > 0 ? 1 : 0;
        if (ax >= az) return dx > 0 ? 5 : 4;
        return dz > 0 ? 3 : 2;
    }

    static int horizontal(float yaw) {
        int q = Math.floorMod(Math.round(yaw / 90f), 4);
        switch (q) {
            case 0:
                return 3;
            case 1:
                return 4;
            case 2:
                return 2;
            default:
                return 5;
        }
    }

    static double toCell(double ex, double ey, double ez, int x, int y, int z) {
        double dx = ex < x ? x - ex : ex > x + 1 ? ex - x - 1 : 0;
        double dy = ey < y ? y - ey : ey > y + 1 ? ey - y - 1 : 0;
        double dz = ez < z ? z - ez : ez > z + 1 ? ez - z - 1 : 0;
        return Math.sqrt(dx * dx + dy * dy + dz * dz);
    }

    static boolean under(double[] box, int x, int y, int z) {
        int feet = (int) Math.floor(box[1] - 0.001);
        return y <= feet && x + 1 > box[0] && x < box[3] && z + 1 > box[2] && z < box[5];
    }

    static boolean inside(double[] box, int x, int y, int z) {
        return x + 1 > box[0] && x < box[3] && y + 1 > box[1] && y < box[4] && z + 1 > box[2] && z < box[5];
    }

    static long key(int x, int y, int z) {
        return ((long) (x & 0x3FFFFFF) << 38) | ((long) (z & 0x3FFFFFF) << 12) | (y & 0xFFF);
    }

    static int keyX(long k) {
        return (int) (k >> 38);
    }

    static int keyY(long k) {
        return (int) (k << 52 >> 52);
    }

    static int keyZ(long k) {
        return (int) (k << 26 >> 38);
    }

    static void swing(Object p) throws ReflectiveOperationException {
        int now = Mods.ticks;
        if (swung == now) return;
        swung = now;
        SWING.call(p, MAIN_HAND.get());
    }

    static String id(Object blockOrItem) throws ReflectiveOperationException {
        if (blockOrItem == null) return "";
        String s = IDS.get(blockOrItem);
        if (s == null) {
            boolean item = R.is(blockOrItem, "net.minecraft.world.item.Item");
            s = String.valueOf(REGISTRY_KEY.call((item ? ITEM_REGISTRY : BLOCK_REGISTRY).get(), blockOrItem));
            IDS.put(blockOrItem, s);
        }
        return s;
    }

    static String path(String id) {
        int c = id.indexOf(':');
        return c < 0 ? id : id.substring(c + 1);
    }

    static boolean usable(Object st) throws ReflectiveOperationException {
        Object b = block(st);
        Boolean u = PUSHY.get(b);
        if (u == null) {
            boolean v = ST_ENTITY.is(st);
            String p = path(id(b));
            for (int i = 0; !v && i < USABLE.length; i++) v = p.contains(USABLE[i]);
            u = v;
            PUSHY.put(b, u);
        }
        return u;
    }

    static Object inv(Object p) throws ReflectiveOperationException {
        return INVENTORY.call(p);
    }

    static int selected(Object p) throws ReflectiveOperationException {
        return SELECTED.i(inv(p));
    }

    static void select(Object p, int s) throws ReflectiveOperationException {
        if (s < 0 || s > 8) return;
        Object inv = inv(p);
        if (SELECTED.i(inv) != s) SELECT.call(inv, s);
    }

    static void sync() throws ReflectiveOperationException {
        Object g = game();
        if (g != null) SYNC_SLOT.call(g);
    }

    static Object stack(Object p, int i) throws ReflectiveOperationException {
        return INV_ITEM.call(inv(p), i);
    }

    static boolean none(Object stack) throws ReflectiveOperationException {
        return stack == null || STACK_EMPTY.is(stack);
    }

    static Object item(Object stack) throws ReflectiveOperationException {
        return stack == null ? null : STACK_ITEM.call(stack);
    }

    static Object blockOf(Object stack) throws ReflectiveOperationException {
        Object it = item(stack);
        return BLOCK_ITEM.has(it) ? ITEM_BLOCK.call(it) : null;
    }

    static boolean buildable(Object stack) throws ReflectiveOperationException {
        if (none(stack)) return false;
        Object it = item(stack);
        Boolean ok = BUILDS.get(it);
        if (ok == null) {
            boolean v = false;
            if (BLOCK_ITEM.has(it)) {
                Object b = ITEM_BLOCK.call(it);
                Object st = DEFAULT_STATE.call(b);
                v = !FALLING.has(b) && !ST_ENTITY.is(st) && ST_FULL.is(st, EMPTY_GETTER.get(), POS_ZERO.get());
            }
            ok = v;
            BUILDS.put(it, ok);
        }
        return ok;
    }

    static int buildSlot(Object p) throws ReflectiveOperationException {
        int cur = selected(p);
        if (buildable(stack(p, cur))) return cur;
        for (int i = 0; i < 9; i++)
            if (buildable(stack(p, i))) return i;
        return -1;
    }

    static int findSlot(Object p, Object item) throws ReflectiveOperationException {
        int cur = selected(p);
        if (item(stack(p, cur)) == item) return cur;
        for (int i = 0; i < 9; i++)
            if (item(stack(p, i)) == item) return i;
        return -1;
    }

    static Object hitResult() throws ReflectiveOperationException {
        Object h = HIT_RESULT.of(Tools.mc);
        return h != null && BLOCK_HIT.has(h) && HIT_TYPE.call(h) == TYPE_BLOCK.get() ? h : null;
    }

    static boolean missing() throws ReflectiveOperationException {
        Object h = HIT_RESULT.of(Tools.mc);
        return h == null || HIT_TYPE.call(h) == TYPE_MISS.get();
    }

    static Object ray(Object level, Object p, double[] from, double[] to, boolean fluids) throws ReflectiveOperationException {
        Object ctx = CLIP_NEW.make(vec(from[0], from[1], from[2]), vec(to[0], to[1], to[2]), CLIP_OUTLINE.get(), (fluids ? FLUID_ANY : FLUID_NONE).get(), p);
        Object h = CLIP_RAY.call(level, ctx);
        return h != null && HIT_TYPE.call(h) == TYPE_BLOCK.get() ? h : null;
    }

    static boolean sees(Object level, Object p, double[] eye, int x, int y, int z) throws ReflectiveOperationException {
        Object h = ray(level, p, eye, new double[] {x + 0.5, y + 0.5, z + 0.5}, false);
        if (h == null) return false;
        int[] at = xyz(HIT_POS.call(h));
        return at[0] == x && at[1] == y && at[2] == z;
    }

    static void turn(Object p, double tx, double ty, double tz, float most) throws ReflectiveOperationException {
        double[] e = eye(p);
        double dx = tx - e[0], dy = ty - e[1], dz = tz - e[2];
        float wantYaw = (float) (Math.toDegrees(Math.atan2(dz, dx)) - 90.0);
        float wantPitch = (float) -Math.toDegrees(Math.atan2(dy, Math.sqrt(dx * dx + dz * dz)));
        float yaw = (float) YAW.num(p), pitch = (float) PITCH.num(p);
        float a = wrap(wantYaw - yaw), b = wantPitch - pitch;
        float len = (float) Math.sqrt(a * a + b * b);
        if (len > most && len > 0) {
            a *= most / len;
            b *= most / len;
        }
        SET_YAW.call(p, yaw + a);
        SET_PITCH.call(p, Math.max(-90f, Math.min(90f, pitch + b)));
    }

    static float wrap(float deg) {
        float d = deg % 360f;
        if (d >= 180f) d -= 360f;
        if (d < -180f) d += 360f;
        return d;
    }

    static boolean[] keys(Object in) throws ReflectiveOperationException {
        boolean[] k = new boolean[7];
        Object r = KEYS.of(in);
        if (r == null) return k;
        for (int i = 0; i < 7; i++) k[i] = KEY_OF[i].is(r);
        return k;
    }

    static float[] local(float yaw, double wx, double wz) {
        double r = Math.toRadians(yaw);
        double fx = -Math.sin(r), fz = Math.cos(r), lx = Math.cos(r), lz = Math.sin(r);
        return new float[] {(float) (wx * lx + wz * lz), (float) (wx * fx + wz * fz)};
    }

    static double[] world(float yaw, float left, float fwd) {
        double r = Math.toRadians(yaw);
        double fx = -Math.sin(r), fz = Math.cos(r), lx = Math.cos(r), lz = Math.sin(r);
        return new double[] {lx * left + fx * fwd, lz * left + fz * fwd};
    }

    static void move(Object in, float left, float fwd, boolean jump) throws ReflectiveOperationException {
        boolean[] k = keys(in);
        MOVE.set(in, VEC2_NEW.make(left, fwd));
        k[0] = fwd > 0.3f;
        k[1] = fwd < -0.3f;
        k[2] = left > 0.3f;
        k[3] = left < -0.3f;
        k[4] = k[4] || jump;
        KEYS.set(in, INPUT_NEW.make(k[0], k[1], k[2], k[3], k[4], k[5], k[6]));
    }

    static void walk(Object in, float yaw, double wx, double wz, boolean jump) throws ReflectiveOperationException {
        double len = Math.sqrt(wx * wx + wz * wz);
        if (len < 1e-4) return;
        float[] m = local(yaw, wx / len, wz / len);
        move(in, m[0], m[1], jump);
    }

    static void note(Mod m, String text) {
        if (text != null && !text.isEmpty()) Tools.note(m.name + ": " + text);
    }
}
