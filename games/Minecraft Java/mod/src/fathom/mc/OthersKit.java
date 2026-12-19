package fathom.mc;

import java.lang.reflect.Constructor;
import java.lang.reflect.Field;
import java.lang.reflect.InvocationTargetException;
import java.lang.reflect.Method;
import java.util.ArrayList;
import java.util.List;

final class OthersKit {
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
    static final String INV = "net.minecraft.world.entity.player.Inventory";
    static final String STACK = "net.minecraft.world.item.ItemStack";
    static final String ITEM = "net.minecraft.world.item.Item";
    static final String HAND = "net.minecraft.world.InteractionHand";
    static final String MENU = "net.minecraft.world.inventory.AbstractContainerMenu";
    static final String SLOT = "net.minecraft.world.inventory.Slot";
    static final String CIN = "net.minecraft.world.inventory.ContainerInput";
    static final String GUI_C = "net.minecraft.client.gui.Gui";
    static final String SCR = "net.minecraft.client.gui.screens.Screen";
    static final String OPT = "net.minecraft.client.Options";
    static final String KEYMAP = "net.minecraft.client.KeyMapping";
    static final String HOLDER = "net.minecraft.core.Holder";
    static final String COMP = "net.minecraft.network.chat.Component";
    static final String MCOMP = "net.minecraft.network.chat.MutableComponent";
    static final String TYPE = "net.minecraft.core.component.DataComponentType";
    static final String COMPS = "net.minecraft.core.component.DataComponents";
    static final String ITEMS = "net.minecraft.world.item.Items";
    static final String EFFECTS = "net.minecraft.world.effect.MobEffects";
    static final String EFFECT = "net.minecraft.world.effect.MobEffectInstance";
    static final String ENCH = "net.minecraft.world.item.enchantment.Enchantment";
    static final String IENCH = "net.minecraft.world.item.enchantment.ItemEnchantments";
    static final String VEC = "net.minecraft.world.phys.Vec3";
    static final String POS = "net.minecraft.core.BlockPos";
    static final String DIR = "net.minecraft.core.Direction";
    static final String BOX = "net.minecraft.world.phys.AABB";
    static final String LVL = "net.minecraft.world.level.Level";
    static final String CPL = "net.minecraft.client.multiplayer.ClientPacketListener";
    static final String ATTR = "net.minecraft.world.entity.ai.attributes.AttributeInstance";
    static final String MOVE_PKT = "net.minecraft.network.protocol.game.ServerboundMovePlayerPacket";
    static final String INP = "net.minecraft.world.entity.player.Input";
    static final String CINP = "net.minecraft.client.player.ClientInput";
    static final String MSG = "net.minecraft.client.multiplayer.chat.GuiMessage";
    static final String SRV = "net.minecraft.server.MinecraftServer";

    static final F PLAYER = new F(MC, "player");
    static final F LEVEL = new F(MC, "level");
    static final F GAME = new F(MC, "gameMode");
    static final F OPTIONS = new F(MC, "options");
    static final F GUI = new F(MC, "gui");
    static final F GAME_RENDERER = new F(MC, "gameRenderer");
    static final F DELTA_TRACKER = new F(MC, "deltaTracker");
    static final M CONNECTION = new M(MC, "getConnection");
    static final M CURRENT_SERVER = new M(MC, "getCurrentServer");
    static final M SERVER = new M(MC, "getSingleplayerServer");
    static final M SCREEN = new M(GUI_C, "screen");
    static final M SET_SCREEN = new M(GUI_C, "setScreen", SCR);
    static final F HUD = new F(GUI_C, "hud");
    static final M CHAT = new M("net.minecraft.client.gui.Hud", "getChat");

    static final M GET_ID = new M(ENT, "getId");
    static final M UUID = new M(ENT, "getUUID");
    static final M GX = new M(ENT, "getX");
    static final M GY = new M(ENT, "getY");
    static final M GZ = new M(ENT, "getZ");
    static final M EYE_Y = new M(ENT, "getEyeY");
    static final M YAW = new M(ENT, "getYRot");
    static final M PITCH = new M(ENT, "getXRot");
    static final M ON_GROUND = new M(ENT, "onGround");
    static final F H_COLL = new F(ENT, "horizontalCollision");
    static final M ALIVE = new M(ENT, "isAlive");
    static final M REMOVED = new M(ENT, "isRemoved");
    static final M DIST = new M(ENT, "distanceTo", ENT);
    static final M IN_WATER = new M(ENT, "isInWater");
    static final M SPECTATOR = new M(ENT, "isSpectator");
    static final F PORTAL = new F(ENT, "portalProcess");
    static final M INSIDE_PORTAL = new M("net.minecraft.world.entity.PortalProcessor", "isInsidePortalThisTick");
    static final M SET_INSIDE_PORTAL = new M("net.minecraft.world.entity.PortalProcessor", "setAsInsidePortalThisTick", "boolean");

    static final M MAIN_ITEM = new M(LIV, "getMainHandItem");
    static final M USING = new M(LIV, "isUsingItem");
    static final M SWING = new M(LIV, "swing", HAND);
    static final M BABY = new M(LIV, "isBaby");
    static final M DYING = new M(LIV, "isDeadOrDying");
    static final M GET_EFFECT = new M(LIV, "getEffect", HOLDER);
    static final M FORCE_EFFECT = new M(LIV, "forceAddEffect", EFFECT, ENT);
    static final M DROP_EFFECT = new M(LIV, "removeEffectNoUpdate", HOLDER);
    static final M ATTRIBUTE = new M(LIV, "getAttribute", HOLDER);
    static final M ATTR_BASE = new M(ATTR, "getBaseValue");
    static final M ATTR_SET_BASE = new M(ATTR, "setBaseValue", "double");
    static final S BLOCK_RANGE = new S("net.minecraft.world.entity.ai.attributes.Attributes", "BLOCK_INTERACTION_RANGE");
    static final S ENTITY_RANGE = new S("net.minecraft.world.entity.ai.attributes.Attributes", "ENTITY_INTERACTION_RANGE");

    static final F FISHING = new F(PLR, "fishing");
    static final F BITING = new F("net.minecraft.world.entity.projectile.FishingHook", "biting");
    static final M HOOKED_IN = new M("net.minecraft.world.entity.projectile.FishingHook", "getHookedIn");
    static final M INVENTORY = new M(PLR, "getInventory");
    static final F CONTAINER_MENU = new F(PLR, "containerMenu");
    static final F INVENTORY_MENU = new F(PLR, "inventoryMenu");
    static final M FOOD_DATA = new M(PLR, "getFoodData");
    static final M CAN_EAT = new M(PLR, "canEat", "boolean");
    static final M COOLDOWNS = new M(PLR, "getCooldowns");
    static final M CREATIVE = new M(PLR, "isCreative");
    static final M ENTITY_REACH = new M(PLR, "entityInteractionRange");
    static final M FOOD_LEVEL = new M("net.minecraft.world.food.FoodData", "getFoodLevel");
    static final M ON_COOLDOWN = new M("net.minecraft.world.item.ItemCooldowns", "isOnCooldown", STACK);
    static final M CLOSE_CONTAINER = new M(LP, "closeContainer");

    static final M SELECTED = new M(INV, "getSelectedSlot");
    static final M SELECT = new M(INV, "setSelectedSlot", "int");
    static final M INV_GET = new M(INV, "getItem", "int");
    static final M INV_SET = new M(INV, "setItem", "int", STACK);
    static final M INV_ADD = new M(INV, "add", STACK);

    static final M ST_EMPTY = new M(STACK, "isEmpty");
    static final M ST_ITEM = new M(STACK, "getItem");
    static final M ST_COUNT = new M(STACK, "getCount");
    static final M ST_MAX = new M(STACK, "getMaxStackSize");
    static final M ST_COPY_N = new M(STACK, "copyWithCount", "int");
    static final M ST_SAME = new M(STACK, "isSameItemSameComponents", STACK, STACK);
    static final M ST_SAME_ITEM = new M(STACK, "isSameItem", STACK, STACK);
    static final M ST_GET = new M(STACK, "get", TYPE);
    static final M ST_SET = new M(STACK, "set", TYPE, "java.lang.Object");
    static final M ST_USE_TIME = new M(STACK, "getUseDuration", LIV);
    static final M ST_DAMAGE = new M(STACK, "getDamageValue");
    static final M ST_MAX_DAMAGE = new M(STACK, "getMaxDamage");
    static final C STACK_NEW = new C(STACK, "net.minecraft.world.level.ItemLike");
    static final K BLOCK_ITEM = new K("net.minecraft.world.item.BlockItem");

    static final S FOOD = new S(COMPS, "FOOD");
    static final S ENCHANTMENTS = new S(COMPS, "ENCHANTMENTS");
    static final S STORED_ENCHANTMENTS = new S(COMPS, "STORED_ENCHANTMENTS");
    static final S POTION_CONTENTS = new S(COMPS, "POTION_CONTENTS");
    static final S CUSTOM_NAME = new S(COMPS, "CUSTOM_NAME");
    static final M NUTRITION = new M("net.minecraft.world.food.FoodProperties", "nutrition");
    static final M SATURATION = new M("net.minecraft.world.food.FoodProperties", "saturation");

    static final M GM_USE = new M(GM, "useItem", PLR, HAND);
    static final M GM_USE_ON = new M(GM, "useItemOn", LP, HAND, "net.minecraft.world.phys.BlockHitResult");
    static final M GM_CLICK = new M(GM, "handleContainerInput", "int", "int", "int", CIN, PLR);
    static final M GM_CREATIVE = new M(GM, "handleCreativeModeItemAdd", STACK, "int");
    static final M GM_INTERACT = new M(GM, "interact", PLR, ENT, "net.minecraft.world.phys.EntityHitResult", HAND);
    static final M GM_START = new M(GM, "startDestroyBlock", POS, DIR);
    static final M GM_CONTINUE = new M(GM, "continueDestroyBlock", POS, DIR);
    static final M GM_STOP = new M(GM, "stopDestroyBlock");
    static final F D_POS = new F(GM, "destroyBlockPos");
    static final F D_ITEM = new F(GM, "destroyingItem");
    static final F D_PROGRESS = new F(GM, "destroyProgress");
    static final F D_TICKS = new F(GM, "destroyTicks");
    static final F D_ACTIVE = new F(GM, "isDestroying");
    static final S MAIN = new S(HAND, "MAIN_HAND");
    static final S PICKUP = new S(CIN, "PICKUP");
    static final S QUICK = new S(CIN, "QUICK_MOVE");
    static final S THROW = new S(CIN, "THROW");
    static final S SWAP = new S(CIN, "SWAP");

    static final F MENU_ID = new F(MENU, "containerId");
    static final F MENU_SLOTS = new F(MENU, "slots");
    static final M CARRIED = new M(MENU, "getCarried");
    static final M BROADCAST_CHANGES = new M(MENU, "broadcastChanges");
    static final F SLOT_CONTAINER = new F(SLOT, "container");
    static final M SLOT_HAS = new M(SLOT, "hasItem");
    static final K CHEST_MENU = new K("net.minecraft.world.inventory.ChestMenu");
    static final K SHULKER_MENU = new K("net.minecraft.world.inventory.ShulkerBoxMenu");
    static final K CONTAINER_SCREEN = new K("net.minecraft.client.gui.screens.inventory.AbstractContainerScreen");
    static final K MERCHANT_MENU = new K("net.minecraft.world.inventory.MerchantMenu");
    static final K MERCHANT_SCREEN = new K("net.minecraft.client.gui.screens.inventory.MerchantScreen");
    static final M OFFERS = new M("net.minecraft.world.inventory.MerchantMenu", "getOffers");
    static final M TRADER_XP = new M("net.minecraft.world.inventory.MerchantMenu", "getTraderXp");
    static final M OFFER_RESULT = new M("net.minecraft.world.item.trading.MerchantOffer", "getResult");
    static final M OFFER_COST = new M("net.minecraft.world.item.trading.MerchantOffer", "getCostA");

    static final K CHAT_SCREEN = new K("net.minecraft.client.gui.screens.ChatScreen");
    static final F CHAT_INPUT = new F("net.minecraft.client.gui.screens.ChatScreen", "input");
    static final M BOX_VALUE = new M("net.minecraft.client.gui.components.EditBox", "getValue");
    static final M BOX_SET_MAX = new M("net.minecraft.client.gui.components.EditBox", "setMaxLength", "int");
    static final F BOX_MAX = new F("net.minecraft.client.gui.components.EditBox", "maxLength");
    static final M NORMALIZE = new M("org.apache.commons.lang3.StringUtils", "normalizeSpace", "java.lang.String");
    static final F ALL_MESSAGES = new F("net.minecraft.client.gui.components.ChatComponent", "allMessages");
    static final M REFRESH_CHAT = new M("net.minecraft.client.gui.components.ChatComponent", "refreshTrimmedMessages");
    static final C MSG_NEW = new C(MSG, "int", COMP, "net.minecraft.network.chat.MessageSignature", "net.minecraft.client.multiplayer.chat.GuiMessageSource",
            "net.minecraft.client.multiplayer.chat.GuiMessageTag");
    static final M MSG_TIME = new M(MSG, "addedTime");
    static final M MSG_CONTENT = new M(MSG, "content");
    static final M MSG_SIGNATURE = new M(MSG, "signature");
    static final M MSG_SOURCE = new M(MSG, "source");
    static final M MSG_TAG = new M(MSG, "tag");
    static final M TEXT = new M(COMP, "getString");
    static final M TEXT_COPY = new M(COMP, "copy");
    static final M LITERAL = new M(COMP, "literal", "java.lang.String");
    static final M APPEND = new M(MCOMP, "append", COMP);
    static final M STYLE = new M(MCOMP, "withStyle", "net.minecraft.ChatFormatting");
    static final S GRAY = new S("net.minecraft.ChatFormatting", "GRAY");
    static final M SEND_CHAT = new M(CPL, "sendChat", "java.lang.String");
    static final M SEND_COMMAND = new M(CPL, "sendCommand", "java.lang.String");
    static final M ONLINE = new M(CPL, "getOnlinePlayers");
    static final M PROFILE = new M("net.minecraft.client.multiplayer.PlayerInfo", "getProfile");
    static final M PROFILE_NAME = new M("com.mojang.authlib.GameProfile", "name");
    static final M PROFILE_ID = new M("com.mojang.authlib.GameProfile", "id");

    static final M SET_PART = new M(OPT, "setModelPart", "net.minecraft.world.entity.player.PlayerModelPart", "boolean");
    static final M PART_ON = new M(OPT, "isModelPartEnabled", "net.minecraft.world.entity.player.PlayerModelPart");
    static final M BROADCAST = new M(OPT, "broadcastOptions");
    static final M PARTS = new M("net.minecraft.world.entity.player.PlayerModelPart", "values");
    static final F KEY_USE = new F(OPT, "keyUse");
    static final M KEY_SET_DOWN = new M(KEYMAP, "setDown", "boolean");

    static final F KEYS = new F(CINP, "keyPresses");
    static final F MOVE = new F(CINP, "moveVector");
    static final C INPUT_NEW = new C(INP, "boolean", "boolean", "boolean", "boolean", "boolean", "boolean", "boolean");
    static final M[] KEY_OF = {new M(INP, "forward"), new M(INP, "backward"), new M(INP, "left"), new M(INP, "right"), new M(INP, "jump"),
        new M(INP, "shift"), new M(INP, "sprint")};
    static final C VEC2_NEW = new C("net.minecraft.world.phys.Vec2", "float", "float");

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
    static final C PKT_POS_ROT = new C(MOVE_PKT + "$PosRot", "double", "double", "double", "float", "float", "boolean", "boolean");
    static final C PKT_ROT = new C(MOVE_PKT + "$Rot", "float", "float", "boolean", "boolean");
    static final K USE_PKT = new K("net.minecraft.network.protocol.game.ServerboundUseItemPacket");
    static final M USE_PKT_HAND = new M("net.minecraft.network.protocol.game.ServerboundUseItemPacket", "getHand");

    static final M MAIN_CAMERA = new M("net.minecraft.client.renderer.GameRenderer", "mainCamera");
    static final F FOV_MOD = new F("net.minecraft.client.Camera", "fovModifier");
    static final F MSPT = new F("net.minecraft.client.DeltaTracker$Timer", "targetMsptProvider");
    static final K FLOAT_OP = new K("it.unimi.dsi.fastutil.floats.FloatUnaryOperator");

    static final M EXECUTE = new M("net.minecraft.util.thread.BlockableEventLoop", "execute", "java.lang.Runnable");
    static final M PLAYER_LIST = new M(SRV, "getPlayerList");
    static final M SERVER_REGISTRIES = new M(SRV, "registryAccess");
    static final M LIST_PLAYER = new M("net.minecraft.server.players.PlayerList", "getPlayer", "java.util.UUID");
    static final M SP_LEVEL = new M("net.minecraft.server.level.ServerPlayer", "level");
    static final M ADD_ENTITY = new M("net.minecraft.server.level.ServerLevel", "addFreshEntity", ENT);
    static final M FEATURES = new M("net.minecraft.server.level.ServerLevel", "enabledFeatures");
    static final M ITEM_ENABLED = new M("net.minecraft.world.flag.FeatureElement", "isEnabled", "net.minecraft.world.flag.FeatureFlagSet");
    static final C ITEM_ENTITY = new C("net.minecraft.world.entity.item.ItemEntity", LVL, "double", "double", "double", STACK);
    static final M PICKUP_DELAY = new M("net.minecraft.world.entity.item.ItemEntity", "setDefaultPickUpDelay");
    static final K ITEM_ENTITY_CLASS = new K("net.minecraft.world.entity.item.ItemEntity");
    static final M NEAR = new M("net.minecraft.world.level.EntityGetter", "getEntities", ENT, BOX);
    static final C BOX_NEW = new C(BOX, "double", "double", "double", "double", "double", "double");
    static final S ITEM_REG = new S("net.minecraft.core.registries.BuiltInRegistries", "ITEM");
    static final M REG_STREAM = new M("net.minecraft.core.Registry", "stream");
    static final M HOVER_NAME = new M(STACK, "getHoverName");
    static final M REG_KEY = new M("net.minecraft.core.Registry", "getKey", "java.lang.Object");
    static final M REG_VALUE = new M("net.minecraft.core.Registry", "getValue", "net.minecraft.resources.Identifier");
    static final M REG_HAS = new M("net.minecraft.core.Registry", "containsKey", "net.minecraft.resources.Identifier");
    static final M ID_PARSE = new M("net.minecraft.resources.Identifier", "tryParse", "java.lang.String");
    static final M ID_PATH = new M("net.minecraft.resources.Identifier", "getPath");
    static final S AIR = new S(ITEMS, "AIR");

    static final M REGISTRIES = new M(LVL, "registryAccess");
    static final M LOOKUP = new M("net.minecraft.core.HolderLookup$Provider", "lookupOrThrow", "net.minecraft.resources.ResourceKey");
    static final M LIST_ELEMENTS = new M("net.minecraft.core.HolderLookup", "listElements");
    static final S ENCH_REGISTRY = new S("net.minecraft.core.registries.Registries", "ENCHANTMENT");
    static final M HOLDER_NAME = new M(HOLDER, "getRegisteredName");
    static final M HOLDER_VALUE = new M(HOLDER, "value");
    static final M HOLDER_IS_KEY = new M(HOLDER, "is", "net.minecraft.resources.ResourceKey");
    static final M CAN_ENCHANT = new M(ENCH, "canEnchant", STACK);
    static final M COMPATIBLE = new M(ENCH, "areCompatible", HOLDER, HOLDER);
    static final C MUTABLE_NEW = new C(IENCH + "$Mutable", IENCH);
    static final S ENCH_EMPTY = new S(IENCH, "EMPTY");
    static final M MUTABLE_SET = new M(IENCH + "$Mutable", "set", HOLDER, "int");
    static final M MUTABLE_DONE = new M(IENCH + "$Mutable", "toImmutable");
    static final M ENCH_KEYS = new M(IENCH, "keySet");
    static final M ENCH_LEVEL = new M(IENCH, "getLevel", HOLDER);

    static final C POTION_NEW = new C("net.minecraft.world.item.alchemy.PotionContents", "java.util.Optional", "java.util.Optional", "java.util.List",
            "java.util.Optional");
    static final M POTION_EFFECTS = new M("net.minecraft.world.item.alchemy.PotionContents", "customEffects");
    static final C EFFECT_NEW = new C(EFFECT, HOLDER, "int", "int");
    static final C EFFECT_QUIET = new C(EFFECT, HOLDER, "int", "int", "boolean", "boolean", "boolean");
    static final M EFFECT_TYPE = new M(EFFECT, "getEffect");
    static final M EFFECT_LEVEL = new M(EFFECT, "getAmplifier");
    static final S NAUSEA = new S(EFFECTS, "NAUSEA");

    static final K ANIMAL = new K("net.minecraft.world.entity.animal.Animal");
    static final M IS_FOOD = new M("net.minecraft.world.entity.animal.Animal", "isFood", STACK);
    static final K TAMABLE = new K("net.minecraft.world.entity.TamableAnimal");
    static final M IS_TAME = new M("net.minecraft.world.entity.TamableAnimal", "isTame");
    static final K HORSE = new K("net.minecraft.world.entity.animal.equine.AbstractHorse");
    static final M IS_TAMED = new M("net.minecraft.world.entity.animal.equine.AbstractHorse", "isTamed");
    static final C ENTITY_HIT = new C("net.minecraft.world.phys.EntityHitResult", ENT, VEC);
    static final C VEC_NEW = new C(VEC, "double", "double", "double");

    static final K VILLAGER = new K("net.minecraft.world.entity.npc.villager.Villager");
    static final M VILLAGER_DATA = new M("net.minecraft.world.entity.npc.villager.Villager", "getVillagerData");
    static final M PROFESSION = new M("net.minecraft.world.entity.npc.villager.VillagerData", "profession");
    static final S LIBRARIAN = new S("net.minecraft.world.entity.npc.villager.VillagerProfession", "LIBRARIAN");
    static final S JOBLESS = new S("net.minecraft.world.entity.npc.villager.VillagerProfession", "NONE");
    static final M STATE = new M(LVL, "getBlockState", POS);
    static final M ST_BLOCK = new M("net.minecraft.world.level.block.state.BlockBehaviour$BlockStateBase", "getBlock");
    static final M ST_AIR = new M("net.minecraft.world.level.block.state.BlockBehaviour$BlockStateBase", "isAir");
    static final M ST_REPLACE = new M("net.minecraft.world.level.block.state.BlockBehaviour$BlockStateBase", "canBeReplaced");
    static final S LECTERN = new S("net.minecraft.world.level.block.Blocks", "LECTERN");
    static final S LECTERN_ITEM = new S(ITEMS, "LECTERN");
    static final S ENCHANTED_BOOK = new S(ITEMS, "ENCHANTED_BOOK");
    static final S ROD = new S(ITEMS, "FISHING_ROD");
    static final C POS_NEW = new C(POS, "int", "int", "int");
    static final C BLOCK_HIT = new C("net.minecraft.world.phys.BlockHitResult", VEC, DIR, POS, "boolean");
    static final S UP = new S(DIR, "UP");

    static final K DISCONNECTED = new K("net.minecraft.client.gui.screens.DisconnectedScreen");
    static final F DISCONNECTED_PARENT = new F("net.minecraft.client.gui.screens.DisconnectedScreen", "parent");
    static final M CONNECT = new M("net.minecraft.client.gui.screens.ConnectScreen", "startConnecting", SCR, MC,
            "net.minecraft.client.multiplayer.resolver.ServerAddress", "net.minecraft.client.multiplayer.ServerData", "boolean",
            "net.minecraft.client.multiplayer.TransferState");
    static final M PARSE_ADDRESS = new M("net.minecraft.client.multiplayer.resolver.ServerAddress", "parseString", "java.lang.String");
    static final F SERVER_IP = new F("net.minecraft.client.multiplayer.ServerData", "ip");
    static final M SERVER_REALM = new M("net.minecraft.client.multiplayer.ServerData", "isRealm");

    static final M BLOCK_POS = new M(ENT, "blockPosition");
    static final M POS_X = new M("net.minecraft.core.Vec3i", "getX");
    static final M POS_Y = new M("net.minecraft.core.Vec3i", "getY");
    static final M POS_Z = new M("net.minecraft.core.Vec3i", "getZ");
    static final M BB_HEIGHT = new M(ENT, "getBbHeight");
    static final M GAME_PROFILE = new M(PLR, "getGameProfile");
    static final F CLICK_COUNT = new F(KEYMAP, "clickCount");
    static final M FOV_SCALE = new M(OPT, "fovEffectScale");
    static final M OPTION_GET = new M("net.minecraft.client.OptionInstance", "get");
    static final C PKT_POS = new C(MOVE_PKT + "$Pos", "double", "double", "double", "boolean", "boolean");
    static final M ADD_MOD = new M(ATTR, "addOrUpdateTransientModifier", "net.minecraft.world.entity.ai.attributes.AttributeModifier");
    static final M REMOVE_MOD = new M(ATTR, "removeModifier", "net.minecraft.resources.Identifier");
    static final M GET_MOD = new M(ATTR, "getModifier", "net.minecraft.resources.Identifier");
    static final C MOD_NEW = new C("net.minecraft.world.entity.ai.attributes.AttributeModifier", "net.minecraft.resources.Identifier", "double",
            "net.minecraft.world.entity.ai.attributes.AttributeModifier$Operation");
    static final M MOD_AMOUNT = new M("net.minecraft.world.entity.ai.attributes.AttributeModifier", "amount");
    static final S ADD_VALUE = new S("net.minecraft.world.entity.ai.attributes.AttributeModifier$Operation", "ADD_VALUE");
    static final M ID_OF = new M("net.minecraft.resources.Identifier", "fromNamespaceAndPath", "java.lang.String", "java.lang.String");
    static final M PLAYER_MODE = new M(GM, "getPlayerMode");

    private OthersKit() {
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

    static double clamp(double v, double lo, double hi) {
        return Math.max(lo, Math.min(hi, v));
    }

    static int ticks() {
        return Mods.ticks;
    }

    static Object player() throws ReflectiveOperationException {
        Object m = Tools.mc;
        return m == null ? null : PLAYER.of(m);
    }

    static Object level() throws ReflectiveOperationException {
        Object m = Tools.mc;
        return m == null ? null : LEVEL.of(m);
    }

    static Object game() throws ReflectiveOperationException {
        Object m = Tools.mc;
        return m == null ? null : GAME.of(m);
    }

    static Object options() throws ReflectiveOperationException {
        Object m = Tools.mc;
        return m == null ? null : OPTIONS.of(m);
    }

    static Object screen() throws ReflectiveOperationException {
        Object m = Tools.mc;
        if (m == null) return null;
        Object g = GUI.of(m);
        return g == null ? null : SCREEN.call(g);
    }

    static Object connection() throws ReflectiveOperationException {
        Object m = Tools.mc;
        return m == null ? null : CONNECTION.call(m);
    }

    static Object chat() throws ReflectiveOperationException {
        Object m = Tools.mc;
        if (m == null) return null;
        Object g = GUI.of(m);
        Object h = g == null ? null : HUD.of(g);
        return h == null ? null : CHAT.call(h);
    }

    static Object inv(Object p) throws ReflectiveOperationException {
        return INVENTORY.call(p);
    }

    static Object stack(Object p, int i) throws ReflectiveOperationException {
        return INV_GET.call(inv(p), i);
    }

    static int selected(Object p) throws ReflectiveOperationException {
        return R.i(SELECTED.call(inv(p)));
    }

    static void select(Object p, int s) throws ReflectiveOperationException {
        if (s >= 0 && s < 9) SELECT.call(inv(p), s);
    }

    static boolean none(Object st) throws ReflectiveOperationException {
        return st == null || ST_EMPTY.is(st);
    }

    static Object itemOf(Object st) throws ReflectiveOperationException {
        return st == null ? null : ST_ITEM.call(st);
    }

    static int count(Object st) throws ReflectiveOperationException {
        return R.i(ST_COUNT.call(st));
    }

    static int menuSlot(int invIndex) {
        return invIndex < 9 ? 36 + invIndex : invIndex;
    }

    static boolean menuFree(Object p) throws ReflectiveOperationException {
        Object own = INVENTORY_MENU.of(p);
        return CONTAINER_MENU.of(p) == own && none(CARRIED.call(own));
    }

    static void click(Object p, Object menu, int slot, int button, S kind) throws ReflectiveOperationException {
        GM_CLICK.call(game(), MENU_ID.i(menu), slot, button, kind.get(), p);
    }

    static void use(Object p) throws ReflectiveOperationException {
        GM_USE.call(game(), p, MAIN.get());
        SWING.call(p, MAIN.get());
    }

    static void holdUse(boolean down) throws ReflectiveOperationException {
        Object o = options();
        if (o != null) KEY_SET_DOWN.call(KEY_USE.of(o), down);
    }

    static boolean survival(Object p) throws ReflectiveOperationException {
        return !CREATIVE.is(p) && !SPECTATOR.is(p);
    }

    static boolean dead(Object e) throws ReflectiveOperationException {
        return !ALIVE.is(e) || REMOVED.is(e);
    }

    static String itemName(Object item) throws ReflectiveOperationException {
        return String.valueOf(ID_PATH.call(REG_KEY.call(ITEM_REG.get(), item)));
    }

    static Object itemByName(String name) throws ReflectiveOperationException {
        String n = name == null ? "" : name.trim().toLowerCase(java.util.Locale.ROOT);
        if (n.isEmpty()) return null;
        Object id = ID_PARSE.call(null, n.indexOf(':') < 0 ? "minecraft:" + n : n);
        if (id == null) return null;
        Object reg = ITEM_REG.get();
        if (!REG_HAS.is(reg, id)) return null;
        Object it = REG_VALUE.call(reg, id);
        return it == AIR.get() ? null : it;
    }

    static String key(Object holder) throws ReflectiveOperationException {
        String n = String.valueOf(HOLDER_NAME.call(holder));
        int c = n.indexOf(':');
        return c < 0 ? n : n.substring(c + 1);
    }

    static List<Object> near(Object p, double r) throws ReflectiveOperationException {
        Object l = level();
        List<Object> out = new ArrayList<>();
        if (l == null) return out;
        double x = GX.num(p), y = GY.num(p), z = GZ.num(p);
        Object box = BOX_NEW.make(x - r, y - r, z - r, x + r, y + r, z + r);
        for (Object e : (List<?>) NEAR.call(l, p, box)) out.add(e);
        return out;
    }

    static Object makeKeys(boolean[] k) throws ReflectiveOperationException {
        return INPUT_NEW.make(k[0], k[1], k[2], k[3], k[4], k[5], k[6]);
    }

    static boolean[] readKeys(Object input) throws ReflectiveOperationException {
        boolean[] out = new boolean[7];
        if (input == null) return out;
        for (int i = 0; i < 7; i++) out[i] = KEY_OF[i].is(input);
        return out;
    }
}
