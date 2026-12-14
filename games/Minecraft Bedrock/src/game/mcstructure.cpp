#include "game/mcstructure.h"
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <memory>

namespace mcstructure {

namespace {

enum : uint8_t { End = 0, Byte = 1, Short = 2, Int = 3, Long = 4, Float = 5, Double = 6, ByteArray = 7, String = 8, List = 9, Compound = 10, IntArray = 11, LongArray = 12 };

struct Tag {
    uint8_t type = End;
    std::string name;
    int64_t num = 0;
    std::string text;
    uint8_t listType = End;
    std::vector<Tag> kids;
    std::vector<int32_t> ints;

    const Tag* Find(const char* n) const {
        for (const Tag& k : kids)
            if (k.name == n) return &k;
        return nullptr;
    }
};

constexpr size_t kMaxTags = 500000;

struct Reader {
    const uint8_t* p;
    size_t n, at = 0;
    size_t tags = 0;
    bool bad = false;

    bool Count() {
        if (++tags > kMaxTags) bad = true;
        return !bad;
    }
    bool Need(size_t k) {
        if (bad || at + k > n) {
            bad = true;
            return false;
        }
        return true;
    }
    uint8_t U8() { return Need(1) ? p[at++] : 0; }
    int16_t I16() {
        if (!Need(2)) return 0;
        int16_t v;
        std::memcpy(&v, p + at, 2);
        at += 2;
        return v;
    }
    int32_t I32() {
        if (!Need(4)) return 0;
        int32_t v;
        std::memcpy(&v, p + at, 4);
        at += 4;
        return v;
    }
    int64_t I64() {
        if (!Need(8)) return 0;
        int64_t v;
        std::memcpy(&v, p + at, 8);
        at += 8;
        return v;
    }
    std::string Str() {
        uint16_t len = (uint16_t)I16();
        if (!Need(len)) return {};
        std::string s((const char*)p + at, len);
        at += len;
        return s;
    }
    void Skip(size_t k) {
        if (Need(k)) at += k;
    }

    void Payload(Tag& t, int depth, bool keep) {
        if (depth > 64) {
            bad = true;
            return;
        }
        switch (t.type) {
        case Byte: t.num = (int8_t)U8(); break;
        case Short: t.num = I16(); break;
        case Int: t.num = I32(); break;
        case Long: t.num = I64(); break;
        case Float: Skip(4); break;
        case Double: Skip(8); break;
        case ByteArray: {
            int32_t len = I32();
            if (len < 0) bad = true;
            else Skip((size_t)len);
            break;
        }
        case String: t.text = Str(); break;
        case IntArray: {
            int32_t len = I32();
            if (len < 0 || !Need((size_t)len * 4)) {
                bad = true;
                break;
            }
            if (keep) {
                t.ints.resize((size_t)len);
                std::memcpy(t.ints.data(), p + at, (size_t)len * 4);
            }
            at += (size_t)len * 4;
            break;
        }
        case LongArray: {
            int32_t len = I32();
            if (len < 0) bad = true;
            else Skip((size_t)len * 8);
            break;
        }
        case List: {
            t.listType = U8();
            int32_t len = I32();
            if (len < 0 || len > 50000000) {
                bad = true;
                break;
            }
            if (t.listType == Int) {
                if (!Need((size_t)len * 4)) break;
                if (keep) {
                    t.ints.resize((size_t)len);
                    std::memcpy(t.ints.data(), p + at, (size_t)len * 4);
                }
                at += (size_t)len * 4;
                break;
            }
            if (len > 1000000 || (size_t)len > n - at) {
                bad = true;
                break;
            }
            if (keep) t.kids.reserve((std::min)((size_t)len, (size_t)1024));
            for (int32_t i = 0; i < len && !bad; ++i) {
                if (keep && !Count()) break;
                Tag k;
                k.type = t.listType;
                Payload(k, depth + 1, keep);
                if (keep) t.kids.push_back(std::move(k));
            }
            break;
        }
        case Compound:
            while (!bad) {
                uint8_t ty = U8();
                if (ty == End || bad) break;
                if (ty > LongArray) {
                    bad = true;
                    break;
                }
                if (keep && !Count()) break;
                Tag k;
                k.type = ty;
                k.name = Str();
                bool kk = keep && k.name != "entities" && k.name != "block_position_data";
                Payload(k, depth + 1, kk);
                if (kk) t.kids.push_back(std::move(k));
            }
            break;
        default: bad = true; break;
        }
    }
};

int Logical(const std::string& v) {
    static const char* const kNames[4] = {"south", "west", "north", "east"};
    for (int i = 0; i < 4; ++i)
        if (v == kNames[i]) return i;
    return -1;
}

std::string StateText(const Tag& st) {
    std::string out;
    for (const Tag& k : st.kids) {
        std::string v;
        if (k.type == Byte) {
            v = k.num ? "true" : "false";
        } else if (k.type == Int || k.type == Short || k.type == Long) {
            int64_t n = k.num;
            if (k.name == "weirdo_direction" && n >= 0 && n <= 3) {
                static const int kTo[4] = {3, 1, 0, 2};
                v = "{w" + std::to_string(kTo[n]) + "}";
            } else if (k.name == "direction" && n >= 0 && n <= 3) {
                v = "{d" + std::to_string(n) + "}";
            } else if (k.name == "facing_direction" && n >= 2 && n <= 5) {
                static const int kTo[6] = {0, 0, 2, 0, 1, 3};
                v = "{f" + std::to_string(kTo[n]) + "}";
            } else {
                v = std::to_string(n);
            }
        } else if (k.type == String) {
            int lg = Logical(k.text);
            if (k.name == "minecraft:cardinal_direction" && lg >= 0) v = "{c" + std::to_string(lg) + "}";
            else if (k.name == "minecraft:facing_direction" && lg >= 0) v = "{g" + std::to_string(lg) + "}";
            else if (k.name == "pillar_axis" && (k.text == "x" || k.text == "z")) v = k.text == "x" ? "{a0}" : "{a1}";
            else {
                bool ok = true;
                for (char c : k.text) ok = ok && c != '"' && c != '\\' && (unsigned char)c >= 32;
                if (!ok) continue;
                v = "\"" + k.text + "\"";
            }
        } else {
            continue;
        }
        bool nameOk = !k.name.empty();
        for (char c : k.name) nameOk = nameOk && c != '"' && c != '\\' && (unsigned char)c >= 32;
        if (!nameOk) continue;
        if (!out.empty()) out += ",";
        out += "\"" + k.name + "\"=" + v;
    }
    return out.empty() ? std::string() : "[" + out + "]";
}

}

bool Load(const std::wstring& path, Structure& out, std::string& why) {
    out = Structure();
    std::ifstream f(path, std::ios::binary);
    if (!f) {
        why = "could not open the file";
        return false;
    }
    f.seekg(0, std::ios::end);
    std::streamoff len = f.tellg();
    if (len <= 0 || len > 64ll * 1024 * 1024) {
        why = "the file is empty or too big";
        return false;
    }
    f.seekg(0);
    std::vector<uint8_t> data((size_t)len);
    if (!f.read((char*)data.data(), len)) {
        why = "could not read the file";
        return false;
    }
    Reader r{data.data(), data.size()};
    Tag root;
    root.type = r.U8();
    if (root.type != Compound) {
        why = "this is not a .mcstructure file";
        return false;
    }
    root.name = r.Str();
    r.Payload(root, 0, true);
    if (r.bad) {
        why = "the file is broken";
        return false;
    }
    const Tag* size = root.Find("size");
    const Tag* st = root.Find("structure");
    if (!size || size->ints.size() != 3 || !st) {
        why = "the file has no build in it";
        return false;
    }
    int w = size->ints[0], h = size->ints[1], d = size->ints[2];
    if (w <= 0 || h <= 0 || d <= 0 || w > 64 || d > 64 || h > 384) {
        why = "the build is too big: at most 64 x 64 blocks and 384 high";
        return false;
    }
    const Tag* idx = st->Find("block_indices");
    const Tag* pal = st->Find("palette");
    const Tag* def = pal ? pal->Find("default") : nullptr;
    const Tag* bp = def ? def->Find("block_palette") : nullptr;
    if (!idx || idx->kids.empty() || !bp) {
        why = "the file has no blocks in it";
        return false;
    }
    const std::vector<int32_t>& cells = idx->kids[0].ints;
    size_t total = (size_t)w * h * d;
    if (cells.size() != total) {
        why = "the file is broken";
        return false;
    }
    for (const Tag& b : bp->kids) {
        Block blk;
        if (const Tag* n = b.Find("name")) blk.name = n->text;
        bool nameOk = !blk.name.empty() && blk.name.size() < 96;
        for (char c : blk.name) nameOk = nameOk && ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_' || c == ':' || c == '.');
        if (!nameOk) blk.name = "minecraft:air";
        if (const Tag* s = b.Find("states")) blk.states = StateText(*s);
        blk.air = blk.name == "minecraft:air";
        out.palette.push_back(std::move(blk));
    }
    out.w = w;
    out.h = h;
    out.d = d;
    out.cells = cells;
    for (int32_t& c : out.cells)
        if (c < -1 || c >= (int32_t)out.palette.size()) c = -1;
    return true;
}

}
