package fathom.mc;

import java.lang.reflect.Constructor;
import java.lang.reflect.Field;
import java.lang.reflect.InvocationTargetException;
import java.lang.reflect.Method;
import java.lang.reflect.Modifier;
import java.util.ArrayDeque;
import java.util.ArrayList;
import java.util.Deque;
import java.util.HashSet;
import java.util.List;
import java.util.Map;
import java.util.Set;
import java.util.concurrent.ConcurrentHashMap;

final class R {
    private static final ClassLoader LOADER = R.class.getClassLoader();
    private static final Map<String, Object> CLASSES = new ConcurrentHashMap<>();
    private static final Map<String, Method> METHODS = new ConcurrentHashMap<>();
    private static final Map<String, Field> FIELDS = new ConcurrentHashMap<>();
    private static final Map<String, Constructor<?>> MAKERS = new ConcurrentHashMap<>();
    private static final Object MISSING = new Object();

    private R() {
    }

    static Class<?> cls(String name) {
        Object c = CLASSES.get(name);
        if (c == null) {
            try {
                c = Class.forName(name, false, LOADER);
            } catch (Throwable t) {
                c = MISSING;
            }
            CLASSES.put(name, c);
        }
        return c == MISSING ? null : (Class<?>) c;
    }

    static Class<?> need(String name) throws ClassNotFoundException {
        Class<?> c = cls(name);
        if (c == null) throw new ClassNotFoundException(name);
        return c;
    }

    static Field field(Class<?> c, String name) throws NoSuchFieldException {
        String key = c.getName() + '.' + name;
        Field f = FIELDS.get(key);
        if (f != null) return f;
        for (Class<?> k = c; k != null; k = k.getSuperclass()) {
            try {
                f = k.getDeclaredField(name);
                f.setAccessible(true);
                FIELDS.put(key, f);
                return f;
            } catch (NoSuchFieldException ignored) {
            } catch (RuntimeException e) {
                break;
            }
        }
        throw new NoSuchFieldException(key);
    }

    static Object get(Object o, String name) throws ReflectiveOperationException {
        return field(o.getClass(), name).get(o);
    }

    static Object opt(Object o, String name) {
        if (o == null) return null;
        try {
            return get(o, name);
        } catch (Throwable t) {
            return null;
        }
    }

    static void set(Object o, String name, Object v) throws ReflectiveOperationException {
        field(o.getClass(), name).set(o, v);
    }

    static Object sget(String cls, String name) throws ReflectiveOperationException {
        return field(need(cls), name).get(null);
    }

    static Method method(Class<?> c, String name, Class<?>... params) throws NoSuchMethodException {
        StringBuilder k = new StringBuilder(c.getName()).append('#').append(name);
        for (Class<?> p : params) k.append(',').append(p.getName());
        String key = k.toString();
        Method m = METHODS.get(key);
        if (m != null) return m;
        for (Class<?> t : types(c)) {
            try {
                Method d = t.getDeclaredMethod(name, params);
                if (usable(d)) {
                    METHODS.put(key, d);
                    return d;
                }
            } catch (NoSuchMethodException ignored) {
            }
        }
        throw new NoSuchMethodException(key);
    }

    static Method find(Class<?> c, String name, Object[] args) throws NoSuchMethodException {
        StringBuilder k = new StringBuilder(c.getName()).append('#').append(name).append('/').append(args.length);
        for (Object a : args) k.append(',').append(a == null ? "null" : a.getClass().getName());
        String key = k.toString();
        Method m = METHODS.get(key);
        if (m != null) return m;
        for (Class<?> t : types(c)) {
            for (Method d : t.getDeclaredMethods()) {
                if (!d.getName().equals(name) || d.getParameterCount() != args.length || d.isBridge()) continue;
                if (!fits(d.getParameterTypes(), args) || !usable(d)) continue;
                METHODS.put(key, d);
                return d;
            }
        }
        throw new NoSuchMethodException(key);
    }

    static Object call(Object o, String name, Object... args) throws ReflectiveOperationException {
        return unwrap(() -> find(o.getClass(), name, args).invoke(o, args));
    }

    static Object scall(String cls, String name, Object... args) throws ReflectiveOperationException {
        Class<?> c = need(cls);
        return unwrap(() -> find(c, name, args).invoke(null, args));
    }

    static Object make(String cls, Object... args) throws ReflectiveOperationException {
        Class<?> c = need(cls);
        return make(c, args);
    }

    static Object make(Class<?> c, Object... args) throws ReflectiveOperationException {
        StringBuilder k = new StringBuilder(c.getName()).append('/').append(args.length);
        for (Object a : args) k.append(',').append(a == null ? "null" : a.getClass().getName());
        String key = k.toString();
        Constructor<?> ctor = MAKERS.get(key);
        if (ctor == null) {
            for (Constructor<?> d : c.getDeclaredConstructors()) {
                if (d.getParameterCount() != args.length || !fits(d.getParameterTypes(), args)) continue;
                try {
                    d.setAccessible(true);
                } catch (RuntimeException e) {
                    continue;
                }
                ctor = d;
                break;
            }
            if (ctor == null) throw new NoSuchMethodException(key);
            MAKERS.put(key, ctor);
        }
        Constructor<?> use = ctor;
        return unwrap(() -> use.newInstance(args));
    }

    static Object enumValue(String cls, String name) throws ReflectiveOperationException {
        return field(need(cls), name).get(null);
    }

    static boolean is(Object o, String cls) {
        Class<?> c = cls(cls);
        return c != null && c.isInstance(o);
    }

    static int i(Object o) {
        return o instanceof Number ? ((Number) o).intValue() : 0;
    }

    static double d(Object o) {
        return o instanceof Number ? ((Number) o).doubleValue() : 0;
    }

    static boolean b(Object o) {
        return Boolean.TRUE.equals(o);
    }

    interface Call {
        Object run() throws ReflectiveOperationException;
    }

    static Object unwrap(Call c) throws ReflectiveOperationException {
        try {
            return c.run();
        } catch (InvocationTargetException e) {
            Throwable t = e.getCause();
            if (t instanceof RuntimeException) throw (RuntimeException) t;
            if (t instanceof Error) throw (Error) t;
            throw e;
        }
    }

    private static boolean usable(Method d) {
        if (Modifier.isPublic(d.getModifiers()) && Modifier.isPublic(d.getDeclaringClass().getModifiers())) return true;
        try {
            return d.trySetAccessible();
        } catch (RuntimeException e) {
            return false;
        }
    }

    private static List<Class<?>> types(Class<?> c) {
        List<Class<?>> out = new ArrayList<>();
        Set<Class<?>> seen = new HashSet<>();
        Deque<Class<?>> todo = new ArrayDeque<>();
        todo.add(c);
        while (!todo.isEmpty()) {
            Class<?> t = todo.poll();
            if (t == null || !seen.add(t)) continue;
            out.add(t);
            if (t.getSuperclass() != null) todo.add(t.getSuperclass());
            for (Class<?> i : t.getInterfaces()) todo.add(i);
        }
        return out;
    }

    private static boolean fits(Class<?>[] params, Object[] args) {
        for (int i = 0; i < params.length; i++) {
            Class<?> p = params[i];
            Object a = args[i];
            if (a == null) {
                if (p.isPrimitive()) return false;
                continue;
            }
            if (p.isPrimitive()) p = boxed(p);
            if (!p.isInstance(a)) return false;
        }
        return true;
    }

    private static Class<?> boxed(Class<?> p) {
        if (p == int.class) return Integer.class;
        if (p == boolean.class) return Boolean.class;
        if (p == double.class) return Double.class;
        if (p == float.class) return Float.class;
        if (p == long.class) return Long.class;
        if (p == short.class) return Short.class;
        if (p == byte.class) return Byte.class;
        if (p == char.class) return Character.class;
        return Void.class;
    }
}
