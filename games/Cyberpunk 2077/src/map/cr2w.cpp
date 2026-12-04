#include "map/cr2w.h"
#include <cstring>

namespace cpmap {

namespace {

Classifier classifier;
const Node kNull;
const std::string kNoName;
constexpr int kMaxDepth = 64;

template <typename T>
bool Rd(const uint8_t* d, size_t size, size_t o, T& v) {
    if (o + sizeof(T) > size || o + sizeof(T) < o) return false;
    std::memcpy(&v, d + o, sizeof(T));
    return true;
}

bool Prim(const std::string& t, int& bytes, bool& isFloat, bool& isSigned) {
    struct P {
        const char* n;
        int b;
        bool f, s;
    };
    static const P list[] = {{"Bool", 1, false, false},      {"Int8", 1, false, true},       {"Uint8", 1, false, false},
                             {"Int16", 2, false, true},      {"Uint16", 2, false, false},    {"Int32", 4, false, true},
                             {"Uint32", 4, false, false},    {"Int64", 8, false, true},      {"Uint64", 8, false, false},
                             {"Float", 4, true, false},      {"Double", 8, true, false},     {"TweakDBID", 8, false, false},
                             {"CRUID", 8, false, false},     {"CDateTime", 8, false, false}, {"gamedataLocKeyWrapper", 8, false, false},
                             {"EditorObjectID", 8, false, false}};
    for (const P& p : list)
        if (t == p.n) {
            bytes = p.b;
            isFloat = p.f;
            isSigned = p.s;
            return true;
        }
    return false;
}

bool ReadPrim(const uint8_t* d, size_t size, size_t& o, int bytes, bool isFloat, bool isSigned, Node& out) {
    if (o + bytes > size) return false;
    if (isFloat) {
        out.t = Node::T::Float;
        if (bytes == 4) {
            float f;
            std::memcpy(&f, d + o, 4);
            out.f = f;
        } else {
            std::memcpy(&out.f, d + o, 8);
        }
        out.i = (int64_t)out.f;
    } else {
        out.t = Node::T::Int;
        uint64_t u = 0;
        std::memcpy(&u, d + o, bytes);
        if (isSigned && bytes < 8) {
            uint64_t sign = 1ull << (bytes * 8 - 1);
            if (u & sign) u |= ~((sign << 1) - 1);
        }
        out.i = (int64_t)u;
        out.f = isSigned ? (double)(int64_t)u : (double)u;
    }
    o += bytes;
    return true;
}

bool ReadVlq(const uint8_t* d, size_t size, size_t& o, int64_t& v) {
    if (o >= size) return false;
    uint8_t b = d[o++];
    bool neg = b & 0x80;
    int64_t val = b & 0x3F;
    bool cont = b & 0x40;
    int sh = 6;
    while (cont) {
        if (o >= size || sh > 56) return false;
        b = d[o++];
        val |= (int64_t)(b & 0x7F) << sh;
        cont = b & 0x80;
        sh += 7;
    }
    v = neg ? -val : val;
    return true;
}

bool ReadLpString(const uint8_t* d, size_t size, size_t& o, std::string& s) {
    int64_t n = 0;
    if (!ReadVlq(d, size, o, n)) return false;
    if (n < 0) {
        size_t len = (size_t)(-n);
        if (o + len > size) return false;
        s.assign((const char*)d + o, len);
        o += len;
        return true;
    }
    size_t len = (size_t)n * 2;
    if (o + len > size) return false;
    s.clear();
    for (size_t i = 0; i < (size_t)n; ++i) {
        uint16_t c = 0;
        std::memcpy(&c, d + o + i * 2, 2);
        if (c < 0x80) s.push_back((char)c);
        else if (c < 0x800) {
            s.push_back((char)(0xC0 | (c >> 6)));
            s.push_back((char)(0x80 | (c & 0x3F)));
        } else {
            s.push_back((char)(0xE0 | (c >> 12)));
            s.push_back((char)(0x80 | ((c >> 6) & 0x3F)));
            s.push_back((char)(0x80 | (c & 0x3F)));
        }
    }
    o += len;
    return true;
}

bool StartsWith(const std::string& s, const char* p) { return s.rfind(p, 0) == 0; }

size_t MinBytes(const std::string& t) {
    int bytes = 0;
    bool fl = false, sg = false;
    if (Prim(t, bytes, fl, sg)) return (size_t)bytes;
    if (t == "CGUID") return 16;
    if (t == "LocalizationString") return 9;
    if (t == "DataBuffer" || t == "SharedDataBuffer" || StartsWith(t, "array:") || StartsWith(t, "static:") || StartsWith(t, "handle:") ||
        StartsWith(t, "whandle:"))
        return 4;
    if (t == "CName" || t == "serializationDeferredDataBuffer" || StartsWith(t, "rRef:") || StartsWith(t, "raRef:")) return 2;
    return 1;
}

TypeKind Classify(const std::string& t) {
    static const char* structs[] = {"Vector2", "Vector3", "Vector4", "Quaternion", "WorldTransform", "WorldPosition", "FixedPoint",
                                    "Transform", "Box", "EulerAngles", "Color", "HDRColor"};
    for (const char* s : structs)
        if (t == s) return TypeKind::Struct;
    if (classifier) return classifier(t);
    return TypeKind::Unknown;
}

}

void SetClassifier(Classifier c) { classifier = std::move(c); }

const Node* Node::Get(const char* key) const {
    for (const auto& kv : map)
        if (kv.first == key) return &kv.second;
    return nullptr;
}

const Node& Node::operator[](const char* key) const {
    const Node* n = Get(key);
    return n ? *n : kNull;
}

double Node::Num(double def) const {
    if (t == T::Float) return f;
    if (t == T::Int) return (double)i;
    return def;
}

double Node::Num(const char* key, double def) const {
    const Node* n = Get(key);
    return n ? n->Num(def) : def;
}

int64_t Node::Int(const char* key, int64_t def) const {
    const Node* n = Get(key);
    if (!n) return def;
    if (n->t == T::Int || n->t == T::Handle || n->t == T::Buffer) return n->i;
    if (n->t == T::Float) return (int64_t)n->f;
    return def;
}

std::string Node::Str(const char* key) const {
    const Node* n = Get(key);
    return n ? n->s : std::string();
}

const std::string& CR2W::NameAt(size_t i) const { return i < names.size() ? names[i] : kNoName; }

std::string CR2W::CStr(size_t off) const {
    if (off >= strings.size()) return {};
    const char* s = strings.data() + off;
    size_t n = strnlen(s, strings.size() - off);
    return std::string(s, n);
}

bool CR2W::Parse(const uint8_t* d, size_t n) {
    data = d;
    size = n;
    if (n < 40 + 120 || std::memcmp(d, "CR2W", 4) != 0) return false;
    uint32_t tab[10][3];
    for (int i = 0; i < 10; ++i)
        for (int k = 0; k < 3; ++k)
            if (!Rd(d, n, 40 + (size_t)i * 12 + (size_t)k * 4, tab[i][k])) return false;
    if ((size_t)tab[0][0] + tab[0][1] > n) return false;
    strings.assign((const char*)d + tab[0][0], (const char*)d + tab[0][0] + tab[0][1]);
    names.clear();
    for (uint32_t i = 0; i < tab[1][1]; ++i) {
        uint32_t so = 0;
        if (!Rd(d, n, (size_t)tab[1][0] + (size_t)i * 8, so)) return false;
        names.push_back(CStr(so));
    }
    imports.clear();
    for (uint32_t i = 0; i < tab[2][1]; ++i) {
        uint32_t so = 0;
        if (!Rd(d, n, (size_t)tab[2][0] + (size_t)i * 8, so)) return false;
        imports.push_back(CStr(so));
    }
    chunks.clear();
    for (uint32_t i = 0; i < tab[4][1]; ++i) {
        size_t b = (size_t)tab[4][0] + (size_t)i * 24;
        uint16_t ci = 0;
        uint32_t sz = 0, off = 0;
        if (!Rd(d, n, b, ci) || !Rd(d, n, b + 8, sz) || !Rd(d, n, b + 12, off)) return false;
        ChunkInfo c;
        c.cls = ci < names.size() ? names[ci] : std::string();
        c.size = sz;
        c.offset = off;
        if ((size_t)off + sz > n) return false;
        chunks.push_back(std::move(c));
    }
    return true;
}

const Node& CR2W::Chunk(size_t i) {
    if (i >= chunks.size()) return kNull;
    ChunkInfo& c = chunks[i];
    if (!c.parsed) {
        c.parsed = true;
        size_t o = c.offset, end = (size_t)c.offset + c.size;
        c.node.t = Node::T::Map;
        if (o < end && data[o] == 0) {
            ++o;
            ReadProps(o, end, c.node, 0);
        }
        c.tail0 = o;
        c.tail1 = end;
    }
    return c.node;
}

std::pair<size_t, size_t> CR2W::ChunkTail(size_t i) {
    Chunk(i);
    if (i >= chunks.size()) return {0, 0};
    return {chunks[i].tail0, chunks[i].tail1};
}

bool CR2W::ReadProps(size_t& o, size_t end, Node& out, int depth) {
    out.t = Node::T::Map;
    int guard = 0;
    while (o + 2 <= end && guard++ < 4096) {
        uint16_t ni = 0;
        Rd(data, size, o, ni);
        if (ni == 0) {
            o += 2;
            return true;
        }
        uint16_t ti = 0;
        uint32_t sz = 0;
        if (!Rd(data, size, o + 2, ti) || !Rd(data, size, o + 4, sz)) return false;
        size_t vo = o + 8, ve = o + 4 + sz;
        if (ve > end || ve < vo || ni >= names.size() || ti >= names.size()) return false;
        Node v;
        size_t p = vo;
        if (!ReadValue(names[ti], p, ve, v, depth)) {
            v = Node();
            v.t = Node::T::Bytes;
            v.bytes.assign(data + vo, data + ve);
        }
        out.map.emplace_back(names[ni], std::move(v));
        o = ve;
    }
    return true;
}

bool CR2W::ReadValue(const std::string& t, size_t& o, size_t end, Node& out, int depth) {
    if (depth > kMaxDepth) return false;
    int bytes = 0;
    bool fl = false, sg = false;
    if (Prim(t, bytes, fl, sg)) return ReadPrim(data, size, o, bytes, fl, sg, out);
    if (t == "CName") {
        uint16_t i = 0;
        if (!Rd(data, size, o, i)) return false;
        o += 2;
        out.t = Node::T::Str;
        out.s = i < names.size() ? names[i] : std::string();
        return true;
    }
    if (t == "String" || t == "NodeRef") {
        out.t = Node::T::Str;
        return ReadLpString(data, size, o, out.s);
    }
    if (t == "CGUID") {
        if (o + 16 > size) return false;
        out.t = Node::T::Bytes;
        out.bytes.assign(data + o, data + o + 16);
        o += 16;
        return true;
    }
    if (t == "LocalizationString") {
        uint64_t k = 0;
        if (!Rd(data, size, o, k)) return false;
        o += 8;
        out.t = Node::T::Str;
        out.i = (int64_t)k;
        return ReadLpString(data, size, o, out.s);
    }
    if (t == "serializationDeferredDataBuffer") {
        uint16_t v = 0;
        if (!Rd(data, size, o, v)) return false;
        o += 2;
        out.t = Node::T::Buffer;
        out.i = (int64_t)v - 1;
        return true;
    }
    if (t == "DataBuffer" || t == "SharedDataBuffer") {
        uint32_t v = 0;
        if (!Rd(data, size, o, v)) return false;
        if (v & 0x80000000u) {
            o += 4;
            out.t = Node::T::Buffer;
            out.i = (int64_t)(v & 0xFFFF) - 1;
            return true;
        }
        if (o + 4 + (size_t)v > size) return false;
        out.t = Node::T::Bytes;
        out.bytes.assign(data + o + 4, data + o + 4 + v);
        o += 4 + (size_t)v;
        return true;
    }
    if (StartsWith(t, "array:") || StartsWith(t, "static:")) {
        std::string et = StartsWith(t, "array:") ? t.substr(6) : t.substr(t.find(',') + 1);
        uint32_t n = 0;
        if (!Rd(data, size, o, n)) return false;
        o += 4;
        if (n > 50000000u) return false;
        size_t left = o < end ? end - o : 0;
        if ((size_t)n * MinBytes(et) > left) return false;
        out.t = Node::T::List;
        out.list.reserve(n);
        for (uint32_t i = 0; i < n; ++i) {
            Node v;
            if (!ReadValue(et, o, end, v, depth + 1)) return false;
            out.list.push_back(std::move(v));
        }
        return true;
    }
    if (StartsWith(t, "[")) {
        size_t close = t.find(']');
        if (close == std::string::npos) return false;
        int n = std::atoi(t.c_str() + 1);
        if (n <= 0) return false;
        std::string et = t.substr(close + 1);
        out.t = Node::T::List;
        for (int i = 0; i < n; ++i) {
            Node v;
            if (!ReadValue(et, o, end, v, depth + 1)) return false;
            out.list.push_back(std::move(v));
        }
        return true;
    }
    if (StartsWith(t, "handle:") || StartsWith(t, "whandle:")) {
        int32_t v = 0;
        if (!Rd(data, size, o, v)) return false;
        o += 4;
        out.t = Node::T::Handle;
        out.i = (int64_t)v - 1;
        return true;
    }
    if (StartsWith(t, "rRef:") || StartsWith(t, "raRef:")) {
        uint16_t v = 0;
        if (!Rd(data, size, o, v)) return false;
        o += 2;
        out.t = Node::T::Ref;
        if (v > 0 && v <= imports.size()) out.s = imports[(size_t)v - 1];
        return true;
    }
    TypeKind k = Classify(t);
    if (k == TypeKind::Enum) {
        uint16_t i = 0;
        if (!Rd(data, size, o, i)) return false;
        o += 2;
        out.t = Node::T::Str;
        out.s = i < names.size() ? names[i] : std::string();
        return true;
    }
    if (k == TypeKind::BitField) {
        out.t = Node::T::List;
        for (int g = 0; g < 64; ++g) {
            uint16_t i = 0;
            if (!Rd(data, size, o, i)) return false;
            o += 2;
            if (i == 0) break;
            Node v;
            v.t = Node::T::Str;
            v.s = i < names.size() ? names[i] : std::string();
            out.list.push_back(std::move(v));
        }
        return true;
    }
    if (k == TypeKind::Struct || (o < size && data[o] == 0 && end - o >= 3)) {
        if (o >= size || data[o] != 0) return false;
        ++o;
        return ReadProps(o, end, out, depth + 1);
    }
    if (end > o && end - o == 2) {
        uint16_t i = 0;
        Rd(data, size, o, i);
        o += 2;
        out.t = Node::T::Str;
        out.s = i < names.size() ? names[i] : std::string();
        return true;
    }
    return false;
}

bool Package::Parse(const uint8_t* d, size_t n) {
    data = d;
    size = n;
    uint8_t ver = 0, x = 0;
    uint16_t nsec = 0;
    uint32_t ncru = 0;
    if (!Rd(d, n, 0, ver) || !Rd(d, n, 1, x) || !Rd(d, n, 2, nsec) || !Rd(d, n, 4, ncru)) return false;
    version = ver;
    size_t o = 8;
    uint32_t rpd = 0, rpdata = 0, npd = 0, npdata = 0, cd = 0, cdata = 0;
    if (nsec == 7) {
        if (!Rd(d, n, o, rpd) || !Rd(d, n, o + 4, rpdata)) return false;
        o += 8;
    }
    if (!Rd(d, n, o, npd) || !Rd(d, n, o + 4, npdata) || !Rd(d, n, o + 8, cd) || !Rd(d, n, o + 12, cdata)) return false;
    o += 16;
    o += 4;
    if (ncru > 1000000) return false;
    size_t B = o + (size_t)ncru * 8;
    if (B > n) return false;
    refs.clear();
    for (size_t p = B + rpd; p + 4 <= B + rpdata && p + 4 <= n; p += 4) {
        uint32_t v = 0;
        Rd(d, n, p, v);
        size_t off = v & 0x7FFFFF, ln = (v >> 23) & 0xFF;
        if (B + off + ln > n) return false;
        refs.emplace_back((const char*)d + B + off, ln);
    }
    names.clear();
    for (size_t p = B + npd; p + 4 <= B + npdata && p + 4 <= n; p += 4) {
        uint32_t v = 0;
        Rd(d, n, p, v);
        size_t off = v & 0xFFFFFF, ln = v >> 24;
        size_t len = ln > 0 ? ln - 1 : 0;
        if (B + off + len > n) return false;
        names.emplace_back((const char*)d + B + off, len);
    }
    chunks.clear();
    for (size_t p = B + cd; p + 8 <= B + cdata && p + 8 <= n; p += 8) {
        uint32_t t = 0, off = 0;
        Rd(d, n, p, t);
        Rd(d, n, p + 4, off);
        if (t >= names.size() || B + off >= n) return false;
        chunks.emplace_back(names[t], B + off);
    }
    cache.clear();
    cache.resize(chunks.size());
    return true;
}

const Node& Package::Chunk(size_t i) {
    if (i >= chunks.size()) return kNull;
    if (!cache[i]) {
        cache[i] = std::make_unique<Node>();
        size_t end = 0;
        if (!ReadObj(chunks[i].second, *cache[i], end, 0)) cache[i]->t = Node::T::Map;
    }
    return *cache[i];
}

bool Package::ReadObj(size_t o, Node& out, size_t& end, int depth) {
    out.t = Node::T::Map;
    if (depth > kMaxDepth) return false;
    uint16_t n = 0;
    if (!Rd(data, size, o, n)) return false;
    end = o + 2 + (size_t)n * 8;
    for (uint16_t k = 0; k < n; ++k) {
        uint16_t ni = 0, ti = 0;
        uint32_t vo = 0;
        size_t b = o + 2 + (size_t)k * 8;
        if (!Rd(data, size, b, ni) || !Rd(data, size, b + 2, ti) || !Rd(data, size, b + 4, vo)) return false;
        if (ni >= names.size() || ti >= names.size() || vo < 2 + (size_t)n * 8) return false;
        size_t p = o + vo;
        Node v;
        if (!ReadValue(names[ti], p, v, depth)) {
            v = Node();
        }
        if (p > end) end = p;
        out.map.emplace_back(names[ni], std::move(v));
    }
    return true;
}

bool Package::ReadValue(const std::string& t, size_t& o, Node& out, int depth) {
    if (depth > kMaxDepth) return false;
    int bytes = 0;
    bool fl = false, sg = false;
    if (t == "TweakDBID" && version < 4) {
        uint16_t n = 0;
        if (!Rd(data, size, o, n) || o + 2 + n > size) return false;
        std::string name((const char*)data + o + 2, n);
        o += 2 + (size_t)n;
        out.t = Node::T::Int;
        out.s = name;
        uint32_t c = 0xFFFFFFFFu;
        for (unsigned char ch : name) {
            c ^= ch;
            for (int k = 0; k < 8; ++k) c = (c & 1) ? 0xEDB88320u ^ (c >> 1) : c >> 1;
        }
        c ^= 0xFFFFFFFFu;
        out.i = name.empty() ? 0 : (int64_t)((uint64_t)c | ((uint64_t)(name.size() & 0xFF) << 32));
        out.f = (double)out.i;
        return true;
    }
    if (Prim(t, bytes, fl, sg)) return ReadPrim(data, size, o, bytes, fl, sg, out);
    if (t == "CName") {
        uint16_t i = 0;
        if (!Rd(data, size, o, i)) return false;
        o += 2;
        out.t = Node::T::Str;
        out.s = i < names.size() ? names[i] : std::string();
        return true;
    }
    if (t == "String" || t == "NodeRef") {
        uint16_t n = 0;
        if (!Rd(data, size, o, n) || o + 2 + n > size) return false;
        out.t = Node::T::Str;
        out.s.assign((const char*)data + o + 2, n);
        o += 2 + (size_t)n;
        return true;
    }
    if (StartsWith(t, "array:") || StartsWith(t, "static:")) {
        std::string et = StartsWith(t, "array:") ? t.substr(6) : t.substr(t.find(',') + 1);
        uint32_t n = 0;
        if (!Rd(data, size, o, n)) return false;
        o += 4;
        if (n > 50000000u) return false;
        out.t = Node::T::List;
        for (uint32_t i = 0; i < n; ++i) {
            Node v;
            if (!ReadValue(et, o, v, depth + 1)) return false;
            out.list.push_back(std::move(v));
        }
        return true;
    }
    if (StartsWith(t, "handle:") || StartsWith(t, "whandle:")) {
        out.t = Node::T::Handle;
        if (version < 4) {
            int16_t v = 0;
            if (!Rd(data, size, o, v)) return false;
            o += 2;
            out.i = v;
            return true;
        }
        int32_t v = 0;
        if (!Rd(data, size, o, v)) return false;
        o += 4;
        out.i = v;
        return true;
    }
    if (StartsWith(t, "rRef:") || StartsWith(t, "raRef:")) {
        uint16_t v = 0;
        if (!Rd(data, size, o, v)) return false;
        o += 2;
        out.t = Node::T::Ref;
        if (v < refs.size()) out.s = refs[v];
        out.i = v;
        return true;
    }
    TypeKind k = Classify(t);
    if (k == TypeKind::Struct) {
        size_t end = 0;
        if (!ReadObj(o, out, end, depth + 1)) return false;
        o = end;
        return true;
    }
    uint16_t i = 0;
    if (!Rd(data, size, o, i)) return false;
    o += 2;
    out.t = Node::T::Str;
    out.s = i < names.size() ? names[i] : std::string();
    return true;
}

}
