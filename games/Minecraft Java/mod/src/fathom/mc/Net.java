package fathom.mc;

import java.lang.reflect.InvocationTargetException;
import java.lang.reflect.Method;
import java.lang.reflect.Proxy;
import java.util.Collections;
import java.util.IdentityHashMap;
import java.util.Map;
import java.util.Set;
import java.util.concurrent.ConcurrentHashMap;

final class Net {
    private static final String NAME = "fathom_tap";
    private static final Set<Object> PASS = Collections.synchronizedSet(Collections.newSetFromMap(new IdentityHashMap<>()));
    private static final Map<String, Method> CTX = new ConcurrentHashMap<>();
    private static volatile Object tapped;
    private static volatile boolean broken;
    private static Method trySuccess;

    private Net() {
    }

    static boolean wanted() {
        return !broken && Mods.packets();
    }

    static void keep() {
        try {
            Object listener = R.call(Tools.mc, "getConnection");
            if (listener == null) return;
            Object connection = R.call(listener, "getConnection");
            Object ch = connection == null ? null : R.get(connection, "channel");
            if (ch == null || ch == tapped) return;
            Object pipe = R.call(ch, "pipeline");
            if (R.call(pipe, "get", NAME) != null) {
                tapped = ch;
                return;
            }
            if (R.call(pipe, "get", "packet_handler") == null) return;
            R.call(pipe, "addBefore", "packet_handler", NAME, handler());
            tapped = ch;
        } catch (Throwable t) {
            broken = true;
            Tools.problem(t);
            Tools.note("Some modules could not reach the game's network, see the menu log");
        }
    }

    static void send(Object packet) throws ReflectiveOperationException {
        Object listener = R.call(Tools.mc, "getConnection");
        if (listener != null && packet != null) R.call(listener, "send", packet);
    }

    static void sendPlain(Object packet) throws ReflectiveOperationException {
        if (packet == null) return;
        PASS.add(packet);
        try {
            send(packet);
        } catch (ReflectiveOperationException | RuntimeException e) {
            PASS.remove(packet);
            throw e;
        }
    }

    static boolean is(Object packet, String cls) {
        return packet != null && R.is(packet, cls);
    }

    private static Object handler() throws ClassNotFoundException {
        Class<?> in = R.need("io.netty.channel.ChannelInboundHandler");
        Class<?> out = R.need("io.netty.channel.ChannelOutboundHandler");
        Class<?> ctx = R.need("io.netty.channel.ChannelHandlerContext");
        Class<?> promise = R.need("io.netty.channel.ChannelPromise");
        return Proxy.newProxyInstance(in.getClassLoader(), new Class<?>[] {in, out}, (p, m, a) -> {
            String n = m.getName();
            if (m.getDeclaringClass() == Object.class) {
                if (n.equals("equals")) return a != null && a.length == 1 && a[0] == p;
                if (n.equals("hashCode")) return System.identityHashCode(p);
                return "Fathom tap";
            }
            switch (n) {
                case "channelRead": {
                    Object msg = a[1], r = msg;
                    try {
                        r = Mods.in(msg);
                    } catch (Throwable t) {
                        Tools.problem(t);
                        r = msg;
                    }
                    if (r != null) call(ctx, a[0], "fireChannelRead", new Class<?>[] {Object.class}, r);
                    return null;
                }
                case "write": {
                    Object msg = a[1], r = msg;
                    if (!PASS.remove(msg)) {
                        try {
                            r = Mods.out(msg);
                        } catch (Throwable t) {
                            Tools.problem(t);
                            r = msg;
                        }
                    }
                    if (r == null) {
                        if (trySuccess == null) trySuccess = promise.getMethod("trySuccess");
                        invoke(trySuccess, a[2]);
                    } else call(ctx, a[0], "write", new Class<?>[] {Object.class, promise}, r, a[2]);
                    return null;
                }
                case "channelRegistered":
                case "channelUnregistered":
                case "channelActive":
                case "channelInactive":
                case "channelReadComplete":
                case "channelWritabilityChanged":
                    call(ctx, a[0], "fire" + Character.toUpperCase(n.charAt(0)) + n.substring(1), new Class<?>[0]);
                    return null;
                case "userEventTriggered":
                    call(ctx, a[0], "fireUserEventTriggered", new Class<?>[] {Object.class}, a[1]);
                    return null;
                case "exceptionCaught":
                    call(ctx, a[0], "fireExceptionCaught", new Class<?>[] {Throwable.class}, a[1]);
                    return null;
                case "bind":
                    call(ctx, a[0], "bind", new Class<?>[] {R.need("java.net.SocketAddress"), promise}, a[1], a[2]);
                    return null;
                case "connect":
                    call(ctx, a[0], "connect", new Class<?>[] {R.need("java.net.SocketAddress"), R.need("java.net.SocketAddress"), promise}, a[1], a[2],
                            a[3]);
                    return null;
                case "disconnect":
                case "close":
                case "deregister":
                    call(ctx, a[0], n, new Class<?>[] {promise}, a[1]);
                    return null;
                case "read":
                case "flush":
                    call(ctx, a[0], n, new Class<?>[0]);
                    return null;
                default:
                    return null;
            }
        });
    }

    private static void call(Class<?> type, Object target, String name, Class<?>[] params, Object... args) throws Throwable {
        StringBuilder k = new StringBuilder(name);
        for (Class<?> c : params) k.append(',').append(c.getName());
        String key = k.toString();
        Method m = CTX.get(key);
        if (m == null) {
            m = type.getMethod(name, params);
            CTX.put(key, m);
        }
        invoke(m, target, args);
    }

    private static void invoke(Method m, Object target, Object... args) throws Throwable {
        try {
            m.invoke(target, args);
        } catch (InvocationTargetException e) {
            throw e.getCause() != null ? e.getCause() : e;
        }
    }

    static void left() {
        tapped = null;
        PASS.clear();
    }
}
