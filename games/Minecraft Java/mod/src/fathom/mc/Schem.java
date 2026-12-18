package fathom.mc;

import java.util.ArrayList;
import java.util.List;

final class Schem {
    String name = "";
    String format = "";
    String file = "";
    String author = "";
    int w, h, d;
    int dataVersion;
    final List<String> palette = new ArrayList<>();
    short[] cells;
    int solid;
}
