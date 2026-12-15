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

void Modern(Block& b) {
    static const struct {
        const char *id, *key, *tail;
    } kOld[] = {{"wool", "color", "_wool"},
                {"carpet", "color", "_carpet"},
                {"concrete", "color", "_concrete"},
                {"concretePowder", "color", "_concrete_powder"},
                {"concrete_powder", "color", "_concrete_powder"},
                {"stained_glass", "color", "_stained_glass"},
                {"stained_glass_pane", "color", "_stained_glass_pane"},
                {"stained_hardened_clay", "color", "_terracotta"},
                {"shulker_box", "color", "_shulker_box"},
                {"planks", "wood_type", "_planks"},
                {"fence", "wood_type", "_fence"},
                {"log", "old_log_type", "_log"},
                {"log2", "new_log_type", "_log"},
                {"leaves", "old_leaf_type", "_leaves"},
                {"leaves2", "new_leaf_type", "_leaves"},
                {"sapling", "sapling_type", "_sapling"}};
    for (const auto& o : kOld) {
        if (b.name != std::string("minecraft:") + o.id) continue;
        std::string k = std::string("\"") + o.key + "\"=\"";
        size_t at = b.states.find(k);
        if (at == std::string::npos) return;
        size_t v = at + k.size(), e = b.states.find('"', v);
        if (e == std::string::npos) return;
        std::string kind = b.states.substr(v, e - v);
        if (kind == "silver") kind = "light_gray";
        b.name = "minecraft:" + kind + o.tail;
        size_t to = e + 1;
        if (to < b.states.size() && b.states[to] == ',') ++to;
        else if (at > 1 && b.states[at - 1] == ',') --at;
        b.states.erase(at, to - at);
        if (b.states == "[]") b.states.clear();
        return;
    }
}

std::string StateText(const Tag& st, const std::string& id) {
    std::string out;
    bool trap = id.find("trapdoor") != std::string::npos;
    for (const Tag& k : st.kids) {
        std::string v;
        if (k.type == Byte) {
            v = k.num ? "true" : "false";
        } else if (k.type == Int || k.type == Short || k.type == Long) {
            int64_t n = k.num;
            if (k.name == "weirdo_direction" && n >= 0 && n <= 3) {
                static const int kTo[4] = {3, 1, 0, 2};
                v = "{w" + std::to_string(kTo[n]) + "}";
            } else if (k.name == "direction" && trap && n >= 0 && n <= 3) {
                static const int kTo[4] = {3, 1, 0, 2};
                v = "{t" + std::to_string(kTo[n]) + "}";
            } else if (k.name == "direction" && n >= 0 && n <= 3) {
                v = "{d" + std::to_string(n) + "}";
            } else if (k.name == "rail_direction" && n >= 0 && n <= 9) {
                v = "{r" + std::to_string(n) + "}";
            } else if (k.name == "ground_sign_direction" && n >= 0 && n <= 15) {
                v = "{s" + std::to_string(n) + "}";
            } else if (k.name == "facing_direction" && n >= 2 && n <= 5) {
                static const int kTo[6] = {0, 0, 2, 0, 1, 3};
                v = "{f" + std::to_string(kTo[n]) + "}";
            } else {
                v = std::to_string(n);
            }
        } else if (k.type == String) {
            int lg = Logical(k.text);
            if ((k.name == "minecraft:cardinal_direction" || k.name == "torch_facing_direction") && lg >= 0) v = "{c" + std::to_string(lg) + "}";
            else if ((k.name == "minecraft:facing_direction" || k.name == "minecraft:block_face") && lg >= 0) v = "{g" + std::to_string(lg) + "}";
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
        if (const Tag* s = b.Find("states")) blk.states = StateText(*s, blk.name);
        Modern(blk);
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

bool Save(const std::wstring& path, int w, int h, int d, const std::vector<SaveBlock>& palette, const std::vector<int32_t>& cells) {
    if (w <= 0 || h <= 0 || d <= 0 || cells.size() != (size_t)w * h * d) return false;
    std::string o;
    o.reserve(cells.size() * 8 + palette.size() * 96 + 512);
    auto raw = [&](const void* p, size_t n) { o.append((const char*)p, n); };
    auto i32 = [&](int32_t v) { raw(&v, 4); };
    auto str = [&](const std::string& t) {
        uint16_t n = (uint16_t)t.size();
        raw(&n, 2);
        o += t;
    };
    auto tag = [&](uint8_t type, const char* name) {
        o += (char)type;
        str(name);
    };
    auto list = [&](const char* name, uint8_t type, int32_t n) {
        tag(List, name);
        o += (char)type;
        i32(n);
    };
    tag(Compound, "");
    tag(Int, "format_version");
    i32(1);
    list("size", Int, 3);
    i32(w);
    i32(h);
    i32(d);
    tag(Compound, "structure");
    list("block_indices", List, 2);
    o += (char)Int;
    i32((int32_t)cells.size());
    raw(cells.data(), cells.size() * 4);
    o += (char)Int;
    i32((int32_t)cells.size());
    std::vector<int32_t> none(cells.size(), -1);
    raw(none.data(), none.size() * 4);
    list("entities", End, 0);
    tag(Compound, "palette");
    tag(Compound, "default");
    list("block_palette", Compound, (int32_t)palette.size());
    for (const SaveBlock& b : palette) {
        tag(String, "name");
        str(b.name);
        tag(Compound, "states");
        for (const SaveState& st : b.states) {
            if (st.type == 8) {
                tag(String, st.key.c_str());
                str(st.text);
            } else if (st.type == 3) {
                tag(Int, st.key.c_str());
                i32(st.num);
            } else {
                tag(Byte, st.key.c_str());
                o += (char)(st.num ? 1 : 0);
            }
        }
        o += (char)End;
        tag(Int, "version");
        i32(b.version);
        o += (char)End;
    }
    tag(Compound, "block_position_data");
    o += (char)End;
    o += (char)End;
    o += (char)End;
    o += (char)End;
    list("structure_world_origin", Int, 3);
    i32(0);
    i32(0);
    i32(0);
    o += (char)End;
    std::ofstream f(path, std::ios::binary | std::ios::trunc);
    return f && f.write(o.data(), (std::streamsize)o.size());
}

}
