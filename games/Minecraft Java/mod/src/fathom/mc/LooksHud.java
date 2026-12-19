package fathom.mc;

import java.lang.reflect.Field;
import java.lang.reflect.Method;
import java.lang.reflect.Proxy;
import java.util.Collections;
import java.util.List;
import java.util.Optional;
import java.util.Set;
import java.util.WeakHashMap;
import java.util.function.Function;
import java.util.function.UnaryOperator;

final class LooksHud {
    static final int SHADE_TOP = -1072689136, SHADE_BOTTOM = -804253680;
    static volatile boolean noConfusion, noSnow, noPumpkin, noVignette, noBackground;
    private static boolean installed, failed, screensHooked;
    private static volatile boolean broken;
    private static Method render, vignette, spyglass, texture, portal, confusion, cameraType, firstPerson, scoping, bySlot, compGet, slotOf;
    private static Method overlayOf, withPath, ticksFrozen, percentFrozen, blend, deltaTicks, partial, vignetteOpt, effectScale, afterBackground;
    private static Method col1, col2, register, replace;
    private static Class<?> elem;
    private static Field fHud, fScope, fPortal, fPortalOld, fGuiState, fStrata, fElements, fUp;
    private static Object snowId, equippable, nausea;
    private static Object[] slots;
    private static Class<?> rect, after;
    private static final UnaryOperator<String> PATH = s -> "textures/" + s + ".png";
    private static final Set<Object> hooked = Collections.newSetFromMap(new WeakHashMap<>());

    private LooksHud() {
    }

    static void again() {
        broken = false;
    }

    static boolean broken() {
        return broken;
    }

    static boolean any() {
        return noConfusion || noSnow || noPumpkin || noVignette;
    }

    static synchronized void names() throws ReflectiveOperationException {
        LooksKit.load();
        if (render != null) return;
        Class<?> hud = R.need("net.minecraft.client.gui.Hud");
        Class<?> g = R.need("net.minecraft.client.gui.GuiGraphicsExtractor");
        Class<?> id = R.need("net.minecraft.resources.Identifier");
        Class<?> tracker = R.need("net.minecraft.client.DeltaTracker");
        Class<?> slot = R.need("net.minecraft.world.entity.EquipmentSlot");
        vignette = R.method(hud, "extractVignette", g, LooksKit.entity);
        spyglass = R.method(hud, "extractSpyglassOverlay", g, float.class);
        texture = R.method(hud, "extractTextureOverlay", g, id, float.class);
        portal = R.method(hud, "extractPortalOverlay", g, float.class);
        confusion = R.method(hud, "extractConfusionOverlay", g, float.class);
        fScope = R.field(hud, "scopeScale");
        snowId = R.field(hud, "POWDER_SNOW_OUTLINE_LOCATION").get(null);
        fHud = R.field(R.need("net.minecraft.client.gui.Gui"), "hud");
        Class<?> opts = R.need("net.minecraft.client.Options");
        cameraType = R.method(opts, "getCameraType");
        vignetteOpt = R.method(opts, "vignette");
        effectScale = R.method(opts, "screenEffectScale");
        firstPerson = R.method(R.need("net.minecraft.client.CameraType"), "isFirstPerson");
        scoping = R.method(LooksKit.player, "isScoping");
        bySlot = R.method(LooksKit.living, "getItemBySlot", slot);
        compGet = R.method(R.need("net.minecraft.world.item.ItemStack"), "get", R.need("net.minecraft.core.component.DataComponentType"));
        Class<?> eq = R.need("net.minecraft.world.item.equipment.Equippable");
        slotOf = R.method(eq, "slot");
        overlayOf = R.method(eq, "cameraOverlay");
        withPath = R.method(id, "withPath", UnaryOperator.class);
        ticksFrozen = R.method(LooksKit.entity, "getTicksFrozen");
        percentFrozen = R.method(LooksKit.entity, "getPercentFrozen");
        blend = R.method(LooksKit.living, "getEffectBlendFactor", R.need("net.minecraft.core.Holder"), float.class);
        deltaTicks = R.method(tracker, "getGameTimeDeltaTicks");
        partial = R.method(tracker, "getGameTimeDeltaPartialTick", boolean.class);
        fPortal = R.field(LooksKit.local, "portalEffectIntensity");
        fPortalOld = R.field(LooksKit.local, "oPortalEffectIntensity");
        equippable = R.sget("net.minecraft.core.component.DataComponents", "EQUIPPABLE");
        nausea = R.sget("net.minecraft.world.effect.MobEffects", "NAUSEA");
        slots = (Object[]) R.scall("net.minecraft.world.entity.EquipmentSlot", "values");
        Class<?> state = R.need("net.minecraft.client.renderer.state.gui.GuiRenderState");
        Class<?> node = R.need("net.minecraft.client.renderer.state.gui.GuiRenderState$Node");
        rect = R.need("net.minecraft.client.renderer.state.gui.ColoredRectangleRenderState");
        col1 = R.method(rect, "col1");
        col2 = R.method(rect, "col2");
        fGuiState = R.field(g, "guiRenderState");
        fStrata = R.field(state, "strata");
        fElements = R.field(node, "elementStates");
        fUp = R.field(node, "up");
        Class<?> events = R.need("net.fabricmc.fabric.api.client.screen.v1.ScreenEvents");
        afterBackground = events.getMethod("afterBackground", R.need("net.minecraft.client.gui.screens.Screen"));
        after = R.need("net.fabricmc.fabric.api.client.screen.v1.ScreenEvents$AfterBackground");
        register = R.need("net.fabricmc.fabric.api.event.Event").getMethod("register", Object.class);
        replace = R.need("net.fabricmc.fabric.api.client.rendering.v1.hud.HudElementRegistry").getMethod("replaceElement", id, Function.class);
        elem = R.need("net.fabricmc.fabric.api.client.rendering.v1.hud.HudElement");
        render = elem.getMethod("extractRenderState", g, tracker);
    }

    static synchronized void install() throws ReflectiveOperationException {
        if (installed) return;
        if (failed) throw new ReflectiveOperationException("The screen overlay hook could not be added");
        names();
        Object target = R.sget("net.fabricmc.fabric.api.client.rendering.v1.hud.VanillaHudElements", "MISC_OVERLAYS");
        Function<Object, Object> wrap = orig -> Proxy.newProxyInstance(elem.getClassLoader(), new Class<?>[] {elem}, (px, m, a) -> {
            if (m.getDeclaringClass() == Object.class) {
                String n = m.getName();
                if (n.equals("equals")) return a != null && a.length == 1 && a[0] == px;
                if (n.equals("hashCode")) return System.identityHashCode(px);
                return "Fathom overlays";
            }
            if (!broken) {
                try {
                    draw(orig, a[0], a[1]);
                    return null;
                } catch (Throwable t) {
                    broken = true;
                    Tools.problem(t);
                }
            }
            LooksKit.call(render, orig, a[0], a[1]);
            return null;
        });
        try {
            replace.invoke(null, target, wrap);
            installed = true;
        } catch (ReflectiveOperationException | RuntimeException e) {
            failed = true;
            throw e;
        }
    }

    static void draw(Object orig, Object g, Object tracker) throws ReflectiveOperationException {
        if (!any()) {
            LooksKit.call(render, orig, g, tracker);
            return;
        }
        Object mc = Tools.mc;
        Object hud = fHud.get(LooksKit.fGui.get(mc));
        Object p = LooksKit.fPlayer.get(mc);
        Object o = LooksKit.fOptions.get(mc);
        if (p == null || o == null || hud == null) {
            LooksKit.call(render, orig, g, tracker);
            return;
        }
        if (!noVignette && R.b(LooksKit.optValue(LooksKit.call(vignetteOpt, o)))) LooksKit.call(vignette, hud, g, LooksKit.call(LooksKit.getCamera, mc));
        float dt = (float) LooksKit.num(deltaTicks, tracker);
        float sc = fScope.getFloat(hud);
        fScope.setFloat(hud, sc + 0.5f * dt * (1.125f - sc));
        if (LooksKit.is(firstPerson, LooksKit.call(cameraType, o))) {
            if (LooksKit.is(scoping, p)) {
                LooksKit.call(spyglass, hud, g, fScope.getFloat(hud));
            } else {
                fScope.setFloat(hud, 0.5f);
                if (!noPumpkin) {
                    for (Object s : slots) {
                        Object stack = LooksKit.call(bySlot, p, s);
                        Object e = stack == null ? null : LooksKit.call(compGet, stack, equippable);
                        if (e == null || LooksKit.call(slotOf, e) != s) continue;
                        Optional<?> ov = (Optional<?>) LooksKit.call(overlayOf, e);
                        if (ov.isPresent()) LooksKit.call(texture, hud, g, LooksKit.call(withPath, ov.get(), PATH), 1f);
                    }
                }
            }
        }
        if (!noSnow && R.i(LooksKit.call(ticksFrozen, p)) > 0) LooksKit.call(texture, hud, g, snowId, (float) LooksKit.num(percentFrozen, p));
        float pt = (float) LooksKit.num(partial, tracker, false);
        float po = fPortalOld.getFloat(p), pn = fPortal.getFloat(p);
        float por = po + pt * (pn - po);
        float naus = (float) LooksKit.num(blend, p, nausea, pt);
        if (por > 0) {
            LooksKit.call(portal, hud, g, por);
        } else if (naus > 0 && !noConfusion) {
            float scale = (float) R.d(LooksKit.optValue(LooksKit.call(effectScale, o)));
            if (scale < 1) LooksKit.call(confusion, hud, g, naus * (1 - scale));
        }
    }

    static synchronized void screens() throws ReflectiveOperationException {
        if (screensHooked) return;
        names();
        screensHooked = Hooks.listen("net.fabricmc.fabric.api.client.screen.v1.ScreenEvents", "AFTER_INIT", null, a -> {
            if (a.length > 1 && a[1] != null) watch(a[1]);
            return null;
        });
        if (!screensHooked) throw new ReflectiveOperationException("The screen hook could not be added");
    }

    private static void watch(Object screen) throws ReflectiveOperationException {
        Object event = LooksKit.call(afterBackground, null, screen);
        if (event == null) return;
        synchronized (hooked) {
            if (!hooked.add(event)) return;
        }
        Object listener = Proxy.newProxyInstance(after.getClassLoader(), new Class<?>[] {after}, (px, m, a) -> {
            if (m.getDeclaringClass() == Object.class) {
                String n = m.getName();
                if (n.equals("equals")) return a != null && a.length == 1 && a[0] == px;
                if (n.equals("hashCode")) return System.identityHashCode(px);
                return "Fathom background";
            }
            if (noBackground && a != null && a.length > 1) {
                try {
                    strip(a[1]);
                } catch (Throwable t) {
                    Tools.problem(t);
                }
            }
            return null;
        });
        register.invoke(event, listener);
    }

    static int strip(Object g) throws ReflectiveOperationException {
        Object st = fGuiState.get(g);
        if (st == null) return 0;
        int n = 0;
        for (Object node : (List<?>) fStrata.get(st))
            for (Object at = node; at != null; at = fUp.get(at)) {
                List<?> list = (List<?>) fElements.get(at);
                if (list == null) continue;
                for (int i = list.size() - 1; i >= 0; i--) {
                    Object e = list.get(i);
                    if (rect.isInstance(e) && R.i(LooksKit.call(col1, e)) == SHADE_TOP && R.i(LooksKit.call(col2, e)) == SHADE_BOTTOM) {
                        list.remove(i);
                        n++;
                    }
                }
            }
        return n;
    }
}
