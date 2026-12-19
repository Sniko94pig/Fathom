package fathom.mc;

import java.io.ByteArrayOutputStream;
import java.io.DataOutputStream;
import java.io.IOException;
import java.lang.invoke.MethodHandles;
import java.util.HashMap;
import java.util.Map;

final class LooksClass {
    static final String HOOK = "fathom/mc/LooksHook";
    static final String CAMERA = "net/minecraft/client/Camera";
    static final String CAMERA_OURS = "net/minecraft/client/FathomCamera";
    static final String EFFECTS = "net/minecraft/client/renderer/ScreenEffectRenderer";
    static final String EFFECTS_OURS = "net/minecraft/client/renderer/FathomScreenEffects";
    static final String FOG_TYPE = "net/minecraft/world/level/material/FogType";
    static final String SUBMIT = "(ZZFLnet/minecraft/client/renderer/SubmitNodeCollector;Z)V";

    private final ByteArrayOutputStream poolBytes = new ByteArrayOutputStream();
    private final DataOutputStream pool = new DataOutputStream(poolBytes);
    private final ByteArrayOutputStream methodBytes = new ByteArrayOutputStream();
    private final DataOutputStream methods = new DataOutputStream(methodBytes);
    private final Map<String, Integer> seen = new HashMap<>();
    private int next = 1, count, code, self, parent;

    private LooksClass(String name, String sup) throws IOException {
        code = utf("Code");
        self = cls(name);
        parent = cls(sup);
    }

    private int utf(String s) throws IOException {
        Integer i = seen.get("U" + s);
        if (i != null) return i;
        pool.writeByte(1);
        pool.writeUTF(s);
        seen.put("U" + s, next);
        return next++;
    }

    private int cls(String n) throws IOException {
        Integer i = seen.get("C" + n);
        if (i != null) return i;
        int u = utf(n);
        pool.writeByte(7);
        pool.writeShort(u);
        seen.put("C" + n, next);
        return next++;
    }

    private int nat(String n, String d) throws IOException {
        Integer i = seen.get("N" + n + ' ' + d);
        if (i != null) return i;
        int a = utf(n), b = utf(d);
        pool.writeByte(12);
        pool.writeShort(a);
        pool.writeShort(b);
        seen.put("N" + n + ' ' + d, next);
        return next++;
    }

    private int ref(String owner, String n, String d) throws IOException {
        Integer i = seen.get("M" + owner + '.' + n + d);
        if (i != null) return i;
        int c = cls(owner), t = nat(n, d);
        pool.writeByte(10);
        pool.writeShort(c);
        pool.writeShort(t);
        seen.put("M" + owner + '.' + n + d, next);
        return next++;
    }

    private void method(int access, String n, String d, int stack, int locals, byte[] body) throws IOException {
        int ni = utf(n), di = utf(d);
        methods.writeShort(access);
        methods.writeShort(ni);
        methods.writeShort(di);
        methods.writeShort(1);
        methods.writeShort(code);
        methods.writeInt(12 + body.length);
        methods.writeShort(stack);
        methods.writeShort(locals);
        methods.writeInt(body.length);
        methods.write(body);
        methods.writeShort(0);
        methods.writeShort(0);
        count++;
    }

    private byte[] bytes() throws IOException {
        ByteArrayOutputStream all = new ByteArrayOutputStream();
        DataOutputStream o = new DataOutputStream(all);
        o.writeInt(0xCAFEBABE);
        o.writeShort(0);
        o.writeShort(61);
        o.writeShort(next);
        pool.flush();
        o.write(poolBytes.toByteArray());
        o.writeShort(0x21);
        o.writeShort(self);
        o.writeShort(parent);
        o.writeShort(0);
        o.writeShort(0);
        o.writeShort(count);
        methods.flush();
        o.write(methodBytes.toByteArray());
        o.writeShort(0);
        o.flush();
        return all.toByteArray();
    }

    private static final class Code {
        private final ByteArrayOutputStream b = new ByteArrayOutputStream();

        Code op(int... ops) {
            for (int v : ops) b.write(v & 0xFF);
            return this;
        }

        Code ref(int op, int index) {
            b.write(op);
            b.write(index >> 8 & 0xFF);
            b.write(index & 0xFF);
            return this;
        }

        byte[] done() {
            return b.toByteArray();
        }
    }

    static byte[] cameraBytes() throws IOException {
        LooksClass c = new LooksClass(CAMERA_OURS, CAMERA);
        String fog = "()L" + FOG_TYPE + ";";
        c.method(0x0001, "<init>", "()V", 1, 1, new Code().op(0x2A).ref(0xB7, c.ref(CAMERA, "<init>", "()V")).op(0xB1).done());
        c.method(0x0004, "move", "(FFF)V", 5, 4, new Code().op(0x2A, 0x2A, 0x23, 0x24, 0x25)
            .ref(0xB8, c.ref(HOOK, "zoom", "(Ljava/lang/Object;FFF)F")).op(0x24, 0x25)
            .ref(0xB7, c.ref(CAMERA, "move", "(FFF)V")).op(0xB1).done());
        c.method(0x0001, "getFluidInCamera", fog, 2, 1, new Code().op(0x2A, 0x2A).ref(0xB7, c.ref(CAMERA, "getFluidInCamera", fog))
            .ref(0xB8, c.ref(HOOK, "fluid", "(Ljava/lang/Object;Ljava/lang/Object;)Ljava/lang/Object;"))
            .ref(0xC0, c.cls(FOG_TYPE)).op(0xB0).done());
        return c.bytes();
    }

    static byte[] effectsBytes() throws IOException {
        LooksClass c = new LooksClass(EFFECTS_OURS, EFFECTS);
        String init = "(Lnet/minecraft/client/Minecraft;Lnet/minecraft/client/resources/model/sprite/SpriteGetter;)V";
        c.method(0x0001, "<init>", init, 3, 3, new Code().op(0x2A, 0x2B, 0x2C).ref(0xB7, c.ref(EFFECTS, "<init>", init)).op(0xB1).done());
        c.method(0x0001, "submit", SUBMIT, 6, 6, new Code().op(0x2A, 0x1B, 0x1C, 0x25, 0x19, 4, 0x15, 5)
            .ref(0xB8, c.ref(HOOK, "effects", "(Ljava/lang/Object;ZZFLjava/lang/Object;Z)V")).op(0xB1).done());
        c.method(0x0001, "vanilla", SUBMIT, 6, 6, new Code().op(0x2A, 0x1B, 0x1C, 0x25, 0x19, 4, 0x15, 5)
            .ref(0xB7, c.ref(EFFECTS, "submit", SUBMIT)).op(0xB1).done());
        return c.bytes();
    }

    static Class<?> define(Class<?> host, byte[] bytes) throws ReflectiveOperationException {
        MethodHandles.Lookup lookup = MethodHandles.privateLookupIn(host, MethodHandles.lookup());
        return lookup.defineClass(bytes);
    }
}
