package fathom.mc;

import java.io.ByteArrayOutputStream;
import java.io.DataOutputStream;
import java.io.IOException;
import java.lang.invoke.MethodHandles;
import java.lang.reflect.Field;
import java.lang.reflect.ParameterizedType;
import java.lang.reflect.Proxy;
import java.lang.reflect.Type;

public final class Hooks {
    interface Listener {
        Object on(Object[] args) throws Throwable;
    }

    private static volatile Class<?> inputClass;
    private static volatile boolean inputTried;

    private Hooks() {
    }

    public static void input(Object input) {
        try {
            if (NoClip.on()) NoClip.input(input);
            else Mods.input(input);
        } catch (Throwable t) {
            Tools.problem(t);
        }
    }

    static void keepInput(Object mc, Object player, boolean want) throws ReflectiveOperationException {
        if (player == null) return;
        Class<?> ours = inputClass();
        if (ours == null) return;
        Object input = R.get(player, "input");
        Class<?> plain = R.need("net.minecraft.client.player.KeyboardInput");
        if (want) {
            if (input == null || input.getClass() == plain) R.set(player, "input", R.make(ours, R.get(mc, "options")));
        } else if (input != null && input.getClass() == ours) {
            R.set(player, "input", R.make(plain, R.get(mc, "options")));
        }
    }

    static boolean listen(String holder, String name, Object fallback, Listener l) {
        try {
            Class<?> hc = R.need(holder);
            Field f = hc.getField(name);
            Object event = f.get(null);
            Type t = f.getGenericType();
            if (!(t instanceof ParameterizedType)) return false;
            Type arg = ((ParameterizedType) t).getActualTypeArguments()[0];
            if (!(arg instanceof Class)) return false;
            Class<?> iface = (Class<?>) arg;
            Object proxy = Proxy.newProxyInstance(iface.getClassLoader(), new Class<?>[] {iface}, (p, m, a) -> {
                String n = m.getName();
                if (m.getDeclaringClass() == Object.class) {
                    if (n.equals("equals")) return a != null && a.length == 1 && a[0] == p;
                    if (n.equals("hashCode")) return System.identityHashCode(p);
                    return "Fathom listener";
                }
                try {
                    Object r = l.on(a == null ? new Object[0] : a);
                    return r == null ? fallback : r;
                } catch (Throwable e) {
                    Tools.problem(e);
                    return fallback;
                }
            });
            R.need("net.fabricmc.fabric.api.event.Event").getMethod("register", Object.class).invoke(event, proxy);
            return true;
        } catch (Throwable e) {
            Tools.problem(e);
            return false;
        }
    }

    static Class<?> inputClass() {
        if (inputTried) return inputClass;
        inputTried = true;
        try {
            Class<?> base = R.need("net.minecraft.client.player.KeyboardInput");
            MethodHandles.Lookup lookup = MethodHandles.privateLookupIn(base, MethodHandles.lookup());
            inputClass = lookup.defineClass(inputBytes());
        } catch (Throwable t) {
            Tools.problem(t);
        }
        return inputClass;
    }

    private static byte[] inputBytes() throws IOException {
        ByteArrayOutputStream bytes = new ByteArrayOutputStream();
        DataOutputStream o = new DataOutputStream(bytes);
        o.writeInt(0xCAFEBABE);
        o.writeShort(0);
        o.writeShort(61);
        String[] utf = {"net/minecraft/client/player/FathomInput", "net/minecraft/client/player/KeyboardInput", "<init>",
            "(Lnet/minecraft/client/Options;)V", "tick", "()V", "fathom/mc/Hooks", "input", "(Ljava/lang/Object;)V", "Code"};
        o.writeShort(20);
        utf(o, utf[0]);
        cls(o, 1);
        utf(o, utf[1]);
        cls(o, 3);
        utf(o, utf[2]);
        utf(o, utf[3]);
        pair(o, 12, 5, 6);
        pair(o, 10, 4, 7);
        utf(o, utf[4]);
        utf(o, utf[5]);
        pair(o, 12, 9, 10);
        pair(o, 10, 4, 11);
        utf(o, utf[6]);
        cls(o, 13);
        utf(o, utf[7]);
        utf(o, utf[8]);
        pair(o, 12, 15, 16);
        pair(o, 10, 14, 17);
        utf(o, utf[9]);
        o.writeShort(0x21);
        o.writeShort(2);
        o.writeShort(4);
        o.writeShort(0);
        o.writeShort(0);
        o.writeShort(2);
        method(o, 5, 6, 2, 2, new byte[] {0x2A, 0x2B, (byte) 0xB7, 0, 8, (byte) 0xB1});
        method(o, 9, 10, 1, 1, new byte[] {0x2A, (byte) 0xB7, 0, 12, 0x2A, (byte) 0xB8, 0, 18, (byte) 0xB1});
        o.writeShort(0);
        o.flush();
        return bytes.toByteArray();
    }

    private static void utf(DataOutputStream o, String s) throws IOException {
        o.writeByte(1);
        o.writeUTF(s);
    }

    private static void cls(DataOutputStream o, int name) throws IOException {
        o.writeByte(7);
        o.writeShort(name);
    }

    private static void pair(DataOutputStream o, int tag, int a, int b) throws IOException {
        o.writeByte(tag);
        o.writeShort(a);
        o.writeShort(b);
    }

    private static void method(DataOutputStream o, int name, int desc, int stack, int locals, byte[] code) throws IOException {
        o.writeShort(1);
        o.writeShort(name);
        o.writeShort(desc);
        o.writeShort(1);
        o.writeShort(19);
        o.writeInt(12 + code.length);
        o.writeShort(stack);
        o.writeShort(locals);
        o.writeInt(code.length);
        o.write(code);
        o.writeShort(0);
        o.writeShort(0);
    }
}
