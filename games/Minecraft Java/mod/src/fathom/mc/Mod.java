package fathom.mc;

import java.util.function.Consumer;

abstract class Mod {
    static final int ANYWHERE = 0, OWN_WORLD = 1, CREATIVE = 2;

    final String id;
    final String name;
    int need = ANYWHERE;
    boolean packets;
    boolean steers;
    boolean draws;
    boolean hidden;
    volatile boolean want;
    volatile boolean live;
    int fails;
    long lastFail;

    Mod(String id, String name) {
        this.id = id;
        this.name = name;
    }

    void on() throws Exception {
    }

    void off() throws Exception {
    }

    void start() throws Exception {
    }

    void tick() throws Exception {
    }

    void input(Object input) throws Exception {
    }

    void frame(Draw d) throws Exception {
    }

    Object in(Object packet) throws Exception {
        return packet;
    }

    Object out(Object packet) throws Exception {
        return packet;
    }

    boolean attack(int clicks) throws Exception {
        return false;
    }

    String text() {
        return null;
    }

    final void num(String key, Consumer<Double> set) {
        Mods.setting(this, key, v -> set.accept(R.d(v)));
    }

    final void opt(String key, Consumer<Boolean> set) {
        Mods.setting(this, key, v -> set.accept(R.b(v)));
    }

    final void act(String key, Runnable run) {
        Mods.setting(this, key, v -> run.run());
    }

    final void words(String key, Consumer<String> set) {
        Mods.setting(this, key, v -> set.accept(v == null ? "" : String.valueOf(v)));
    }

    final void stop(String why) {
        want = false;
        if (why != null && !why.isEmpty()) Tools.note(why);
    }
}
