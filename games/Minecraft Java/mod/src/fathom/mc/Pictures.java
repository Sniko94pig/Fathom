package fathom.mc;

import java.io.InputStream;
import java.nio.file.Files;
import java.nio.file.Path;
import java.nio.file.StandardCopyOption;
import java.util.ArrayList;
import java.util.Collection;
import java.util.List;
import java.util.Optional;

final class Pictures {
    static volatile int gen;
    static volatile Path folder;
    private static volatile Icons icons;
    private static Thread worker;
    private static volatile List<String> todo;

    private Pictures() {
    }

    static String file(String id) {
        int c = id.indexOf(':');
        String ns = c < 0 ? "minecraft" : id.substring(0, c);
        String path = c < 0 ? id : id.substring(c + 1);
        return ns + "~" + path.replace('/', '+') + ".png";
    }

    static Icons icons() {
        Icons i = icons;
        if (i == null) {
            i = new Icons(Pictures::read);
            icons = i;
        }
        return i;
    }

    static byte[] read(String ns, String path) {
        try {
            Object m = Tools.mc;
            Object rm = R.call(m, "getResourceManager");
            Object id = R.scall("net.minecraft.resources.Identifier", "fromNamespaceAndPath", ns, path);
            Object res = R.call(rm, "getResource", id);
            if (!(res instanceof Optional) || !((Optional<?>) res).isPresent()) return null;
            Object r = ((Optional<?>) res).get();
            try (InputStream in = (InputStream) R.call(r, "open")) {
                return in.readAllBytes();
            }
        } catch (Throwable t) {
            return null;
        }
    }

    static synchronized void want(Collection<String> ids) {
        Path base = Tools.dir;
        if (base == null) return;
        Path f = base.resolve("pictures").resolve(Tools.version.replaceAll("[^A-Za-z0-9._-]", "_"));
        folder = f;
        todo = new ArrayList<>(ids);
        if (worker != null && worker.isAlive()) return;
        worker = new Thread(Pictures::work, "Fathom pictures");
        worker.setDaemon(true);
        worker.setPriority(Thread.MIN_PRIORITY);
        worker.start();
    }

    private static void work() {
        while (true) {
            List<String> ids;
            Path f;
            synchronized (Pictures.class) {
                ids = todo;
                todo = null;
                f = folder;
                if (ids == null) {
                    worker = null;
                    return;
                }
            }
            try {
                Files.createDirectories(f);
                int made = 0;
                for (String id : ids) {
                    Path p = f.resolve(file(id));
                    if (Files.exists(p)) continue;
                    int[] px = icons().item(id);
                    if (px == null) continue;
                    byte[] png = Png.encode(px, 64, 64);
                    Path tmp = f.resolve(file(id) + ".tmp");
                    Files.write(tmp, png);
                    Files.move(tmp, p, StandardCopyOption.REPLACE_EXISTING);
                    if (++made % 400 == 0) gen++;
                    Thread.sleep(1);
                }
                gen++;
            } catch (InterruptedException e) {
                return;
            } catch (Throwable t) {
                Tools.problem(t);
                gen++;
            }
        }
    }
}
