package fathom.mc;

import java.lang.reflect.Constructor;
import java.lang.reflect.Field;
import java.lang.reflect.Method;
import java.lang.reflect.Modifier;
import java.util.ArrayList;
import java.util.List;
import java.util.Locale;

final class LooksCam {
    static volatile double freeSpeed = 1.0, distance = 8;
    static volatile String watchName = "";
    private static Class<?> cameraType, effectsType, cameraOurs, effectsOurs;
    private static Field fMainCamera, fEffects, fSprites, fMinecraft, fKeys, fMove, fEye, fEyeOld;
    private static Field[] cameraFields, effectsFields;
    private static Object oldCamera, oldEffects;
    private static Constructor<?> markerNew;
    private static Object markerType, distanceAttr, emptyKeys, zeroMove;
    private static Method kFwd, kBack, kLeft, kRight, kJump, kShift, kSprint, getBase, setBase, camEntity, vanilla;
    private static Method blockSprite, viewBlocking, water, fire, activation, modelManager, modelSet, particleMat, spriteOf, eyeIn, onFire, spriteGet;
    private static Object waterTag, fireSprite;
    private static Constructor<?> pose;
    private static Method keyDown, keyClick;
    private static volatile Method ourVanilla;
    private static Object marker, markerLevel, watched;
    private static Double baseDistance;
    private static double wrote = Double.NaN;
    private static boolean watchMissing;
    private static Mod freecam, remote;
    static final LooksScreen.Hold tilt = new LooksScreen.Hold("damageTiltStrength", 0.0);
    static final LooksScreen.Hold wobble = new LooksScreen.Hold("screenEffectScale", 0.0);

    private LooksCam() {
    }

    static void add() {
        freecam = new Mod("freecam", "Freecam") {
            {
                steers = true;
                draws = true;
                num("m_freecam_speed", v -> freeSpeed = Math.max(0.1, Math.min(5, v)));
            }

            @Override
            void on() throws Exception {
                load();
                if (remote.live) remote.stop("Remote view turned off for Freecam");
                marker = null;
                spawnMarker();
            }

            @Override
            void off() throws Exception {
                Object p = LooksKit.me();
                if (p != null && marker != null && LooksKit.call(LooksKit.getCamera, Tools.mc) == marker) {
                    LooksKit.call(LooksKit.setCamera, Tools.mc, p);
                    eye((float) LooksKit.num(LooksKit.eyeHeight, p));
                }
                marker = null;
                markerLevel = null;
            }

            @Override
            void start() throws Exception {
                hands();
            }

            @Override
            void tick() throws Exception {
                if (!want) return;
                Object lvl = LooksKit.level();
                if (marker == null || lvl != markerLevel || LooksKit.call(LooksKit.getCamera, Tools.mc) != marker) spawnMarker();
                follow(1f);
            }

            @Override
            void input(Object in) throws Exception {
                fly(in);
            }

            @Override
            void frame(Draw d) throws Exception {
                follow(d.pt);
            }

            @Override
            boolean attack(int clicks) {
                return true;
            }

            @Override
            String text() {
                return live ? "Your character stays where it is. Move the camera with your walk keys, jump and sneak" : null;
            }
        };
        Mods.add(freecam);
        Mods.add(new Mod("cameradistance", "Camera distance") {
            {
                num("m_cameradistance_value", v -> distance = Math.max(1, Math.min(32, v)));
            }

            @Override
            void on() throws Exception {
                load();
                baseDistance = null;
                wrote = Double.NaN;
            }

            @Override
            void tick() throws Exception {
                Object inst = distanceInstance();
                if (inst == null) return;
                double cur = R.d(LooksKit.call(getBase, inst));
                if (cur != wrote) baseDistance = cur;
                double want = distance;
                if (cur != want) LooksKit.call(setBase, inst, want);
                wrote = want;
            }

            @Override
            void off() throws Exception {
                Object inst = distanceInstance();
                if (inst != null && baseDistance != null && R.d(LooksKit.call(getBase, inst)) == wrote) LooksKit.call(setBase, inst, baseDistance);
                baseDistance = null;
                wrote = Double.NaN;
            }

            @Override
            String text() {
                return live ? "Works in third person (F5)" : null;
            }
        });
        Mods.add(new Mod("cameranoclip", "Camera no-clip") {
            @Override
            void on() throws Exception {
                load();
                LooksHook.again();
                turn(() -> LooksHook.noclip = true, () -> LooksHook.noclip = false);
            }

            @Override
            void tick() throws Exception {
                if (LooksHook.zoomBroken) {
                    stop("Camera no-clip stopped because of a problem, see the menu log");
                    return;
                }
                if (Mods.ticks % 20 == 0) sync();
            }

            @Override
            void off() throws Exception {
                LooksHook.noclip = false;
                sync();
            }

            @Override
            String text() {
                return live ? "Works in third person (F5)" : null;
            }
        });
        remote = new Mod("remoteview", "Remote view") {
            {
                words("m_remoteview_name", s -> watchName = s.trim());
            }

            @Override
            void on() throws Exception {
                load();
                if (freecam.live) freecam.stop("Freecam turned off for Remote view");
                watched = null;
                watchMissing = false;
            }

            @Override
            void start() throws Exception {
                if (watched != null) hands();
            }

            @Override
            void tick() throws Exception {
                if (want) watchTick();
            }

            @Override
            void off() throws Exception {
                Object p = LooksKit.me();
                if (p != null && watched != null && LooksKit.call(LooksKit.getCamera, Tools.mc) == watched) LooksKit.call(LooksKit.setCamera, Tools.mc, p);
                watched = null;
            }

            @Override
            boolean attack(int clicks) {
                return watched != null;
            }

            @Override
            String text() {
                if (!live) return null;
                if (watched != null) return "Watching " + LooksKit.nameOf(watched);
                return watchMissing ? "No player to watch nearby" : null;
            }
        };
        Mods.add(remote);
        Mods.add(new Mod("nohurtcam", "No hurtcam") {
            @Override
            void on() throws Exception {
                LooksKit.load();
                tilt.apply();
            }

            @Override
            void tick() throws Exception {
                if (Mods.ticks % 20 == 0) tilt.apply();
            }

            @Override
            void off() throws Exception {
                tilt.restore();
            }
        });
        Mods.add(new Mod("antiwobble", "Anti wobble") {
            @Override
            void on() throws Exception {
                LooksKit.load();
                LooksHud.install();
                LooksHud.again();
                wobble.apply();
                LooksHud.noConfusion = true;
            }

            @Override
            void tick() throws Exception {
                if (LooksHud.broken()) {
                    stop("Anti wobble stopped because of a problem, see the menu log");
                    return;
                }
                if (Mods.ticks % 20 == 0) wobble.apply();
            }

            @Override
            void off() throws Exception {
                LooksHud.noConfusion = false;
                wobble.restore();
            }
        });
    }

    static void load() throws ReflectiveOperationException {
        LooksKit.load();
        if (vanilla != null) return;
        cameraType = R.need("net.minecraft.client.Camera");
        effectsType = R.need("net.minecraft.client.renderer.ScreenEffectRenderer");
        Class<?> gr = R.need("net.minecraft.client.renderer.GameRenderer");
        fMainCamera = R.field(gr, "mainCamera");
        fEffects = R.field(gr, "screenEffectRenderer");
        fSprites = R.field(effectsType, "sprites");
        fMinecraft = R.field(effectsType, "minecraft");
        cameraFields = fields(cameraType);
        effectsFields = fields(effectsType);
        camEntity = R.method(cameraType, "entity");
        fEye = R.field(cameraType, "eyeHeight");
        fEyeOld = R.field(cameraType, "eyeHeightOld");
        Class<?> attrInst = R.need("net.minecraft.world.entity.ai.attributes.AttributeInstance");
        getBase = R.method(attrInst, "getBaseValue");
        setBase = R.method(attrInst, "setBaseValue", double.class);
        distanceAttr = R.sget("net.minecraft.world.entity.ai.attributes.Attributes", "CAMERA_DISTANCE");
        markerType = R.sget("net.minecraft.world.entity.EntityTypes", "MARKER");
        markerNew = R.need("net.minecraft.world.entity.Marker").getConstructor(R.need("net.minecraft.world.entity.EntityType"),
            R.need("net.minecraft.world.level.Level"));
        Class<?> keys = R.need("net.minecraft.world.entity.player.Input");
        Class<?> cin = R.need("net.minecraft.client.player.ClientInput");
        fKeys = R.field(cin, "keyPresses");
        fMove = R.field(cin, "moveVector");
        emptyKeys = R.sget("net.minecraft.world.entity.player.Input", "EMPTY");
        zeroMove = R.sget("net.minecraft.world.phys.Vec2", "ZERO");
        kFwd = R.method(keys, "forward");
        kBack = R.method(keys, "backward");
        kLeft = R.method(keys, "left");
        kRight = R.method(keys, "right");
        kJump = R.method(keys, "jump");
        kShift = R.method(keys, "shift");
        kSprint = R.method(keys, "sprint");
        Class<?> km = R.need("net.minecraft.client.KeyMapping");
        keyDown = R.method(km, "setDown", boolean.class);
        keyClick = R.method(km, "consumeClick");
        Class<?> pc = R.need("com.mojang.blaze3d.vertex.PoseStack");
        Class<?> col = R.need("net.minecraft.client.renderer.SubmitNodeCollector");
        Class<?> sprite = R.need("net.minecraft.client.renderer.texture.TextureAtlasSprite");
        Class<?> mc = R.need("net.minecraft.client.Minecraft");
        pose = pc.getConstructor();
        viewBlocking = R.method(effectsType, "getViewBlockingState", LooksKit.player);
        blockSprite = R.method(effectsType, "submitBlockSprite", sprite, pc, col, int.class);
        water = R.method(effectsType, "submitWater", mc, pc, col);
        fire = R.method(effectsType, "submitFire", pc, col, sprite);
        activation = R.method(effectsType, "renderItemActivationAnimation", pc, float.class, col);
        modelManager = R.method(mc, "getModelManager");
        modelSet = R.method(R.need("net.minecraft.client.resources.model.ModelManager"), "getBlockStateModelSet");
        particleMat = R.method(R.need("net.minecraft.client.renderer.block.BlockStateModelSet"), "getParticleMaterial",
            R.need("net.minecraft.world.level.block.state.BlockState"));
        spriteOf = R.method(R.need("net.minecraft.client.resources.model.sprite.Material$Baked"), "sprite");
        Class<?> spriteId = R.need("net.minecraft.client.resources.model.sprite.SpriteId");
        spriteGet = R.method(R.need("net.minecraft.client.resources.model.sprite.SpriteGetter"), "get", spriteId);
        fireSprite = R.sget("net.minecraft.client.resources.model.ModelBakery", "FIRE_1");
        waterTag = R.sget("net.minecraft.tags.FluidTags", "WATER");
        eyeIn = R.method(LooksKit.local, "isEyeInFluid", R.need("net.minecraft.tags.TagKey"));
        onFire = R.method(LooksKit.entity, "isOnFire");
        LooksHook.lava = R.enumValue("net.minecraft.world.level.material.FogType", "LAVA");
        LooksHook.snow = R.enumValue("net.minecraft.world.level.material.FogType", "POWDER_SNOW");
        LooksHook.none = R.enumValue("net.minecraft.world.level.material.FogType", "NONE");
        vanilla = R.method(effectsType, "submit", boolean.class, boolean.class, float.class, col, boolean.class);
    }

    static void turn(Runnable set, Runnable undo) throws Exception {
        set.run();
        try {
            sync();
        } catch (Throwable t) {
            undo.run();
            try {
                sync();
            } catch (Throwable u) {
                Tools.problem(u);
            }
            throw t;
        }
    }

    private static Field[] fields(Class<?> c) {
        List<Field> out = new ArrayList<>();
        for (Field f : c.getDeclaredFields()) {
            if (Modifier.isStatic(f.getModifiers())) continue;
            f.setAccessible(true);
            out.add(f);
        }
        return out.toArray(new Field[0]);
    }

    private static void copy(Field[] fs, Object from, Object to) throws IllegalAccessException {
        for (Field f : fs) f.set(to, f.get(from));
    }

    static synchronized void sync() throws Exception {
        Object mc = Tools.mc;
        if (mc == null) return;
        Object gr = LooksKit.fRenderer.get(mc);
        if (gr == null) return;
        boolean wantCam = LooksHook.noclip || LooksHook.dry;
        Object cam = fMainCamera.get(gr);
        if (wantCam && cam != null && cam.getClass() == cameraType) {
            if (cameraOurs == null) cameraOurs = LooksClass.define(cameraType, LooksClass.cameraBytes());
            Object ours = cameraOurs.getConstructor().newInstance();
            copy(cameraFields, cam, ours);
            fMainCamera.set(gr, ours);
            oldCamera = cam;
        } else if (!wantCam && cam != null && cam.getClass() == cameraOurs && oldCamera != null) {
            copy(cameraFields, cam, oldCamera);
            fMainCamera.set(gr, oldCamera);
            oldCamera = null;
        }
        boolean wantFx = LooksHook.noWater || LooksHook.noFire;
        Object fx = fEffects.get(gr);
        if (wantFx && fx != null && fx.getClass() == effectsType) {
            if (effectsOurs == null) effectsOurs = LooksClass.define(effectsType, LooksClass.effectsBytes());
            Object ours = effectsOurs.getConstructor(R.need("net.minecraft.client.Minecraft"), R.need("net.minecraft.client.resources.model.sprite.SpriteGetter"))
                .newInstance(fMinecraft.get(fx), fSprites.get(fx));
            copy(effectsFields, fx, ours);
            fEffects.set(gr, ours);
            oldEffects = fx;
        } else if (!wantFx && fx != null && fx.getClass() == effectsOurs && oldEffects != null) {
            copy(effectsFields, fx, oldEffects);
            fEffects.set(gr, oldEffects);
            oldEffects = null;
        }
    }

    static float wanted(Object camera) throws ReflectiveOperationException {
        Object e = LooksKit.call(camEntity, camera);
        float f = 4f;
        if (LooksKit.living.isInstance(e))
            f = (float) (LooksKit.num(LooksKit.scale, e) * LooksKit.num(LooksKit.attrValue, e, distanceAttr));
        if (e != null && LooksKit.is(LooksKit.passenger, e)) {
            Object v = LooksKit.call(LooksKit.vehicle, e);
            if (LooksKit.living.isInstance(v))
                f = Math.max(f, (float) (LooksKit.num(LooksKit.scale, v) * LooksKit.num(LooksKit.attrValue, v, distanceAttr)));
        }
        return f;
    }

    static void vanillaEffects(Object self, boolean a, boolean b, float pt, Object col, boolean e) throws ReflectiveOperationException {
        Method m = ourVanilla;
        if (m == null || m.getDeclaringClass() != self.getClass())
            ourVanilla = m = R.method(self.getClass(), "vanilla", boolean.class, boolean.class, float.class, vanilla.getParameterTypes()[3], boolean.class);
        LooksKit.call(m, self, a, b, pt, col, e);
    }

    static void effects(Object self, boolean a, boolean b, float pt, Object col, boolean e) throws ReflectiveOperationException {
        Object ps = LooksKit.make(pose);
        Object mc = fMinecraft.get(self);
        Object p = LooksKit.fPlayer.get(mc);
        if (a && !b && p != null) {
            Object st = LooksKit.call(viewBlocking, null, p);
            if (st != null) {
                Object sprite = LooksKit.call(spriteOf, LooksKit.call(particleMat, LooksKit.call(modelSet, LooksKit.call(modelManager, mc)), st));
                LooksKit.call(blockSprite, null, sprite, ps, col, -15132391);
            }
            if (!LooksKit.is(LooksKit.spectator, p)) {
                if (!LooksHook.noWater && LooksKit.is(eyeIn, p, waterTag)) LooksKit.call(water, null, mc, ps, col);
                if (!LooksHook.noFire && LooksKit.is(onFire, p)) LooksKit.call(fire, null, ps, col, LooksKit.call(spriteGet, fSprites.get(self), fireSprite));
            }
        }
        if (!e) LooksKit.call(activation, self, ps, pt, col);
    }

    private static Object distanceInstance() throws ReflectiveOperationException {
        Object p = LooksKit.me();
        return p == null ? null : LooksKit.call(LooksKit.attr, p, distanceAttr);
    }

    private static void hands() throws ReflectiveOperationException {
        Object o = LooksKit.options();
        if (o == null) return;
        for (String k : new String[] {"keyAttack", "keyUse", "keyPickItem"}) {
            Object key = R.get(o, k);
            if (key == null) continue;
            LooksKit.call(keyDown, key, false);
            for (int i = 0; i < 20; i++)
                if (!LooksKit.is(keyClick, key)) break;
        }
    }

    private static void spawnMarker() throws ReflectiveOperationException {
        Object p = LooksKit.me(), lvl = LooksKit.level();
        if (p == null || lvl == null) return;
        Object m = LooksKit.make(markerNew, markerType, lvl);
        double x = LooksKit.x(p), y = LooksKit.y(p) + LooksKit.num(LooksKit.eyeHeight, p), z = LooksKit.z(p);
        if (marker != null && markerLevel == lvl) {
            x = LooksKit.x(marker);
            y = LooksKit.y(marker);
            z = LooksKit.z(marker);
        }
        LooksKit.call(LooksKit.setPos, m, x, y, z);
        LooksKit.fXo.setDouble(m, x);
        LooksKit.fYo.setDouble(m, y);
        LooksKit.fZo.setDouble(m, z);
        marker = m;
        markerLevel = lvl;
        follow(1f);
        LooksKit.call(LooksKit.setCamera, Tools.mc, m);
        eye(0f);
    }

    private static void eye(float h) throws ReflectiveOperationException {
        Object gr = LooksKit.fRenderer.get(Tools.mc);
        Object cam = gr == null ? null : fMainCamera.get(gr);
        if (cam == null) return;
        fEye.setFloat(cam, h);
        fEyeOld.setFloat(cam, h);
    }

    private static void follow(float pt) throws ReflectiveOperationException {
        Object p = LooksKit.me(), m = marker;
        if (p == null || m == null) return;
        float yaw = (float) LooksKit.num(LooksKit.viewY, p, pt), pitch = (float) LooksKit.num(LooksKit.viewX, p, pt);
        LooksKit.call(LooksKit.setYRot, m, yaw);
        LooksKit.call(LooksKit.setXRot, m, pitch);
        LooksKit.fYRotO.setFloat(m, yaw);
        LooksKit.fXRotO.setFloat(m, pitch);
    }

    static double[] flyStep(float yaw, boolean f, boolean b, boolean l, boolean r, boolean up, boolean down, double speed) {
        double fwd = (f ? 1 : 0) - (b ? 1 : 0), side = (l ? 1 : 0) - (r ? 1 : 0);
        double rad = Math.toRadians(yaw);
        double dx = -Math.sin(rad) * fwd + Math.cos(rad) * side, dz = Math.cos(rad) * fwd + Math.sin(rad) * side;
        double len = Math.sqrt(dx * dx + dz * dz);
        if (len > 0) {
            dx = dx / len * speed;
            dz = dz / len * speed;
        }
        double dy = ((up ? 1 : 0) - (down ? 1 : 0)) * speed;
        return new double[] {dx, dy, dz};
    }

    private static void fly(Object in) throws ReflectiveOperationException {
        Object k = fKeys.get(in);
        Object m = marker, p = LooksKit.me();
        if (k == null || m == null || p == null) return;
        double speed = freeSpeed * (LooksKit.is(kSprint, k) ? 2 : 1);
        double[] s = flyStep((float) LooksKit.num(LooksKit.yRot, p), LooksKit.is(kFwd, k), LooksKit.is(kBack, k), LooksKit.is(kLeft, k),
            LooksKit.is(kRight, k), LooksKit.is(kJump, k), LooksKit.is(kShift, k), speed);
        double x = LooksKit.x(m), y = LooksKit.y(m), z = LooksKit.z(m);
        LooksKit.fXo.setDouble(m, x);
        LooksKit.fYo.setDouble(m, y);
        LooksKit.fZo.setDouble(m, z);
        LooksKit.call(LooksKit.setPos, m, x + s[0], y + s[1], z + s[2]);
        fKeys.set(in, emptyKeys);
        fMove.set(in, zeroMove);
    }

    private static void watchTick() throws ReflectiveOperationException {
        Object p = LooksKit.me(), lvl = LooksKit.level();
        if (p == null || lvl == null) return;
        Object cam = LooksKit.call(LooksKit.getCamera, Tools.mc);
        boolean ok = watched != null && cam == watched && !LooksKit.gone(watched);
        if (ok && Mods.ticks % 20 != 0) return;
        Object best = null;
        double bd = Double.MAX_VALUE;
        String want = watchName.toLowerCase(Locale.ROOT);
        for (Object e : (List<?>) LooksKit.call(LooksKit.players, lvl)) {
            if (e == p || LooksKit.gone(e)) continue;
            if (!want.isEmpty() && !LooksKit.nameOf(e).toLowerCase(Locale.ROOT).equals(want)) continue;
            double d = LooksKit.dist2(p, e);
            if (d < bd) {
                bd = d;
                best = e;
            }
        }
        if (ok && want.isEmpty()) return;
        if (best == null) {
            watchMissing = true;
            if (watched != null && cam == watched) LooksKit.call(LooksKit.setCamera, Tools.mc, p);
            watched = null;
            return;
        }
        watchMissing = false;
        if (best != watched || cam != best) {
            watched = best;
            LooksKit.call(LooksKit.setCamera, Tools.mc, best);
        }
    }
}
