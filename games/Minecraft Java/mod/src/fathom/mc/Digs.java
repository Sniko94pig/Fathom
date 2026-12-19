package fathom.mc;

final class Digs {
    static volatile boolean lastHit;
    static volatile Object onlyBlock;
    static volatile Object hitBlock;
    static volatile String onlyName = "";

    private Digs() {
    }

    static void add() {
        DigsMine.add();
        DigsBuild.add();
        DigsFarm.add();
    }

    static void only(String text) {
        String t = text == null ? "" : text.trim();
        onlyName = t;
        if (t.isEmpty()) {
            onlyBlock = null;
            return;
        }
        try {
            Object st = Edit.parseState(t);
            if (st == null) {
                onlyBlock = null;
                Tools.note("Nuker: unknown block \"" + t + "\", breaking every block");
                return;
            }
            onlyBlock = DigsKit.block(st);
            Tools.note("Nuker: only breaks " + Edit.name(st));
        } catch (ReflectiveOperationException | RuntimeException e) {
            onlyBlock = null;
            Tools.problem(e);
        }
    }

    static void remember() throws ReflectiveOperationException {
        Object h = DigsKit.hitResult();
        Object level = DigsKit.level();
        if (h == null || level == null) return;
        Object st = DigsKit.state(level, DigsKit.HIT_POS.call(h));
        if (!DigsKit.air(st)) hitBlock = DigsKit.block(st);
    }

    static boolean wanted(Object block) {
        if (lastHit) {
            Object h = hitBlock;
            return h != null && h == block;
        }
        Object o = onlyBlock;
        return o == null || o == block;
    }

    static String filterText() {
        if (lastHit && hitBlock == null) return "Hit a block to pick what to break";
        return null;
    }
}
