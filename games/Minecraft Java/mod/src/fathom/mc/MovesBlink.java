package fathom.mc;

import java.util.concurrent.ConcurrentLinkedQueue;
import java.util.concurrent.atomic.AtomicInteger;

final class MovesBlink {
    static final int MOST = 200;
    static final long LONGEST = 10_000;
    static final int BATCH = 15;

    static final ConcurrentLinkedQueue<Object> HELD = new ConcurrentLinkedQueue<>();
    static final AtomicInteger COUNT = new AtomicInteger();
    static volatile Object link;
    static volatile boolean moved;

    private MovesBlink() {
    }

    static boolean sameLink() throws ReflectiveOperationException {
        Object c = MovesKit.connection();
        return c != null && c == link && MovesKit.player() != null;
    }

    static int send(int most) throws ReflectiveOperationException {
        int n = 0;
        while (n < most) {
            Object p = HELD.poll();
            if (p == null) break;
            Net.sendPlain(p);
            n++;
        }
        return n;
    }

    static final class Blink extends Mod {
        private long since;
        Mod release;

        Blink() {
            super("blink", "Blink");
            packets = true;
        }

        @Override
        void on() throws ReflectiveOperationException {
            if (release != null) release.want = false;
            HELD.clear();
            COUNT.set(0);
            moved = false;
            since = System.currentTimeMillis();
            link = MovesKit.connection();
        }

        @Override
        Object in(Object packet) throws ReflectiveOperationException {
            if (MovesKit.TELEPORT_CLASS.has(packet)) moved = true;
            return packet;
        }

        @Override
        Object out(Object packet) throws ReflectiveOperationException {
            if (moved || !MovesKit.isMove(packet)) return packet;
            HELD.add(packet);
            COUNT.incrementAndGet();
            return null;
        }

        @Override
        void tick() {
            if (moved) {
                HELD.clear();
                stop("Blink stopped because the server moved you");
                return;
            }
            if (COUNT.get() >= MOST || System.currentTimeMillis() - since >= LONGEST)
                stop("Blink held back 10 seconds of moves and turned off, sending them now");
        }

        @Override
        void off() throws ReflectiveOperationException {
            if (moved || HELD.isEmpty() || !sameLink()) {
                HELD.clear();
                return;
            }
            if (release != null) release.want = true;
            else send(BATCH);
        }

        @Override
        String text() {
            return live ? "Holding back " + COUNT.get() + " moves" : null;
        }
    }

    static final class Release extends Mod {
        Release() {
            super("blink_release", "Blink sending");
            packets = true;
            hidden = true;
        }

        @Override
        Object in(Object packet) throws ReflectiveOperationException {
            if (MovesKit.TELEPORT_CLASS.has(packet)) moved = true;
            return packet;
        }

        @Override
        Object out(Object packet) throws ReflectiveOperationException {
            if (moved || HELD.isEmpty() || !MovesKit.isMove(packet)) return packet;
            HELD.add(packet);
            return null;
        }

        @Override
        void tick() throws ReflectiveOperationException {
            if (moved || !sameLink()) {
                HELD.clear();
                stop(null);
                return;
            }
            send(BATCH);
            if (HELD.isEmpty()) stop(null);
        }

        @Override
        void off() throws ReflectiveOperationException {
            if (!moved && HELD.size() <= BATCH && sameLink()) send(BATCH);
            HELD.clear();
        }
    }
}
