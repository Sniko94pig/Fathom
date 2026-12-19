package fathom.mc;

public final class LooksHook {
    static volatile boolean noclip, dry, noWater, noFire;
    static volatile Object lava, snow, none;
    static volatile boolean zoomBroken, effectsBroken;

    private LooksHook() {
    }

    static void again() {
        zoomBroken = false;
        effectsBroken = false;
    }

    public static float zoom(Object camera, float a, float b, float c) {
        if (!noclip || zoomBroken || b != 0f || c != 0f || a > 0f) return a;
        try {
            return -LooksCam.wanted(camera);
        } catch (Throwable t) {
            zoomBroken = true;
            Tools.problem(t);
            return a;
        }
    }

    public static Object fluid(Object camera, Object type) {
        if (!dry || type == null) return type;
        return type == lava || type == snow ? none : type;
    }

    public static void effects(Object self, boolean a, boolean b, float pt, Object collector, boolean e) {
        try {
            if (effectsBroken || !noWater && !noFire) LooksCam.vanillaEffects(self, a, b, pt, collector, e);
            else LooksCam.effects(self, a, b, pt, collector, e);
        } catch (Throwable t) {
            if (effectsBroken) return;
            effectsBroken = true;
            Tools.problem(t);
        }
    }
}
