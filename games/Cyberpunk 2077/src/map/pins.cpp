#include "map/pins.h"
#include "map/cr2w.h"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstring>
#include <map>
#include <unordered_map>
#include <unordered_set>

namespace cpmap {

namespace {

const char* kJournal = "base\\journal\\cooked_journal.journal";
const char* kPoi = "base\\worlds\\03_night_city\\_compiled\\default\\03_night_city.poimappins";
const char* kBlock = "base\\worlds\\03_night_city\\_compiled\\default\\blocks\\all.streamingblock";
const char* kTerm = "base\\gameplay\\devices\\fast_travel\\data_term_1.ent";
const char* kGate = "base\\gameplay\\devices\\fast_travel\\fast_travel_gate_1.ent";

bool Vlq(const uint8_t* d, size_t n, size_t& o, int64_t& v) {
    if (o >= n) return false;
    uint8_t b = d[o++];
    bool neg = b & 0x80;
    int64_t val = b & 0x3F;
    bool cont = b & 0x40;
    int sh = 6;
    while (cont) {
        if (o >= n || sh > 56) return false;
        b = d[o++];
        val |= (int64_t)(b & 0x7F) << sh;
        cont = b & 0x80;
        sh += 7;
    }
    v = neg ? -val : val;
    return true;
}

bool SkipLp(const uint8_t* d, size_t n, size_t& o) {
    int64_t len = 0;
    if (!Vlq(d, n, o, len)) return false;
    size_t bytes = len < 0 ? (size_t)(-len) : (size_t)len * 2;
    if (o + bytes > n) return false;
    o += bytes;
    return true;
}

std::string Lower(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return (char)std::tolower(c); });
    return s;
}

PlaceKind VariantKind(const std::string& v) {
    if (v == "ServicePointRipperdocVariant") return PlaceKind::Ripperdoc;
    if (v == "ServicePointGunsVariant") return PlaceKind::GunShop;
    if (v == "ServicePointClothesVariant") return PlaceKind::ClothingShop;
    if (v == "ApartmentVariant" || v == "Zzz05_ApartmentToPurchaseVariant") return PlaceKind::Apartment;
    return PlaceKind::Other;
}

void Journal(Archives& ar, std::unordered_map<uint32_t, std::string>& variants, const std::atomic<bool>* cancel) {
    Resource r;
    if (!ar.Read(kJournal, r)) return;
    CR2W j;
    if (!j.Parse(r.main.data(), r.main.size()) || j.ChunkCount() < 2) return;
    struct Item {
        size_t chunk;
        std::string prefix;
    };
    std::vector<Item> stack;
    const Node& top = j.Chunk(1);
    if (const Node* e = top.Get("entries"))
        for (const Node& h : e->list)
            if (h.t == Node::T::Handle && h.i >= 0) stack.push_back({(size_t)h.i, std::string()});
    std::unordered_set<size_t> seen;
    while (!stack.empty()) {
        if (cancel && cancel->load()) return;
        Item it = std::move(stack.back());
        stack.pop_back();
        if (it.chunk >= j.ChunkCount() || !seen.insert(it.chunk).second) continue;
        const Node& p = j.Chunk(it.chunk);
        std::string id = p.Str("id");
        std::string path = it.prefix.empty() ? id : it.prefix + "/" + id;
        const Node* md = p.Get("mappinData");
        if (md) {
            const Node* tv = md->Get("typedVariant");
            if (tv && tv->t == Node::T::Handle && tv->i >= 0) {
                std::string v = j.Chunk((size_t)tv->i).Str("variant");
                if (VariantKind(v) != PlaceKind::Other) variants[Murmur3(path, 0x5EEDBA5Eu)] = v;
            }
        }
        if (const Node* e = p.Get("entries"))
            for (const Node& h : e->list)
                if (h.t == Node::T::Handle && h.i >= 0) stack.push_back({(size_t)h.i, path});
    }
}

int Poi(Archives& ar, const std::unordered_map<uint32_t, std::string>& variants, std::vector<RawPin>& out) {
    Resource r;
    if (!ar.Read(kPoi, r)) return 0;
    CR2W f;
    if (!f.Parse(r.main.data(), r.main.size())) return 0;
    const Node* cd = f.Chunk(0).Get("cookedData");
    if (!cd) return 0;
    int n = 0;
    for (const Node& x : cd->list) {
        uint32_t h = (uint32_t)x.Int("journalPathHash", 0);
        auto it = variants.find(h);
        if (it == variants.end()) continue;
        const Node& p = x["position"];
        RawPin pin;
        pin.kind = VariantKind(it->second);
        pin.variant = it->second;
        pin.x = (float)p.Num("X", 0);
        pin.y = (float)p.Num("Y", 0);
        pin.z = (float)p.Num("Z", 0);
        out.push_back(pin);
        ++n;
    }
    return n;
}

int Terminals(Archives& ar, std::vector<RawPin>& out, const std::atomic<bool>* cancel) {
    Resource br;
    if (!ar.Read(kBlock, br)) return 0;
    CR2W block;
    if (!block.Parse(br.main.data(), br.main.size())) return 0;
    const std::string term = Lower(kTerm), gate = Lower(kGate);
    int n = 0;
    std::unordered_set<uint64_t> seenRecords;
    for (size_t i = 0; i < block.ImportCount(); ++i) {
        if (cancel && cancel->load()) return n;
        const std::string& path = block.Import(i);
        size_t slash = path.find_last_of('\\');
        std::string name = slash == std::string::npos ? path : path.substr(slash + 1);
        if (name.rfind("exterior_", 0) != 0) continue;
        size_t dot = name.find('.');
        std::string stem = name.substr(0, dot);
        char lvl = stem.empty() ? 0 : stem.back();
        if (lvl != '0' && lvl != '1') continue;
        std::vector<uint8_t> mainSeg;
        if (!ar.ReadMain(Archives::Hash(path), mainSeg)) continue;
        static const char needle[] = "fast_travel";
        if (std::search(mainSeg.begin(), mainSeg.end(), needle, needle + sizeof(needle) - 1) == mainSeg.end()) continue;
        Resource sr;
        if (!ar.Read(path, sr)) continue;
        CR2W s;
        if (!s.Parse(sr.main.data(), sr.main.size())) continue;
        bool has = false;
        for (size_t k = 0; k < s.ImportCount() && !has; ++k) {
            std::string imp = Lower(s.Import(k));
            has = imp == term || imp == gate;
        }
        if (!has) continue;
        auto tail = s.ChunkTail(0);
        const uint8_t* d = s.Data();
        size_t o = tail.first, end = tail.second;
        if (o + 12 > end) continue;
        uint32_t nd = 0;
        std::memcpy(&nd, d + o + 8, 4);
        o += 12;
        int64_t nn = 0;
        if (!Vlq(d, end, o, nn) || nn < 0 || (size_t)nn > (end - o) / 4) continue;
        std::vector<int32_t> nodes((size_t)nn);
        for (int64_t k = 0; k < nn; ++k) {
            int32_t v = 0;
            std::memcpy(&v, d + o + k * 4, 4);
            nodes[(size_t)k] = v - 1;
        }
        int ndBuf = (nd & 0x80000000u) ? (int)(nd & 0xFFFF) - 1 : -1;
        if (ndBuf < 0 || (size_t)ndBuf >= sr.buffers.size()) continue;
        const std::vector<uint8_t>& recs = sr.buffers[(size_t)ndBuf];
        std::multimap<uint16_t, size_t> byNode;
        for (size_t k = 0; k + 144 <= recs.size(); k += 144) {
            uint16_t ni = 0;
            std::memcpy(&ni, recs.data() + k + 0x70, 2);
            byNode.emplace(ni, k);
        }
        for (size_t ni = 0; ni < nodes.size(); ++ni) {
            int32_t ci = nodes[ni];
            if (ci < 0 || (size_t)ci >= s.ChunkCount() || s.ChunkClass((size_t)ci) != "worldEntityNode") continue;
            const Node& q = s.Chunk((size_t)ci);
            const Node* et = q.Get("entityTemplate");
            if (!et) continue;
            std::string tp = Lower(et->s);
            bool isGate = tp == gate;
            if (tp != term && !isGate) continue;
            uint64_t record = 0;
            const Node* inst = q.Get("instanceData");
            if (inst && inst->t == Node::T::Handle && inst->i >= 0) {
                const Node& ip = s.Chunk((size_t)inst->i);
                const Node* b = ip.Get("buffer");
                if (b && b->t == Node::T::Buffer && b->i >= 0 && (size_t)b->i < sr.buffers.size()) {
                    Package pk;
                    const std::vector<uint8_t>& pb = sr.buffers[(size_t)b->i];
                    if (pk.Parse(pb.data(), pb.size()))
                        for (size_t c = 0; c < pk.ChunkCount(); ++c)
                            if (pk.ChunkClass(c) == "gameFastTravelPointData") {
                                const Node& v = pk.Chunk(c);
                                const Node* pr = v.Get("pointRecord");
                                if (pr && pr->t == Node::T::Int && pr->i) record = (uint64_t)pr->i;
                            }
                }
            }
            if (!record) continue;
            auto range = byNode.equal_range((uint16_t)ni);
            for (auto it = range.first; it != range.second; ++it) {
                float pos[3], q[4];
                std::memcpy(pos, recs.data() + it->second, 12);
                std::memcpy(q, recs.data() + it->second + 0x10, 16);
                RawPin pin;
                pin.kind = PlaceKind::FastTravel;
                pin.record = record;
                pin.metro = isGate;
                pin.x = pos[0];
                pin.y = pos[1];
                pin.z = pos[2];
                float fx = 2.0f * (q[0] * q[1] - q[3] * q[2]), fy = 1.0f - 2.0f * (q[0] * q[0] + q[2] * q[2]);
                float fl = std::sqrt(fx * fx + fy * fy);
                if (fl > 1e-3f && std::isfinite(fl)) {
                    pin.fx = fx / fl;
                    pin.fy = fy / fl;
                }
                if (seenRecords.insert(record).second) {
                    out.push_back(pin);
                    ++n;
                }
                break;
            }
        }
    }
    return n;
}

}

uint32_t Murmur3(const std::string& s, uint32_t seed) {
    const uint8_t* data = (const uint8_t*)s.data();
    size_t n = s.size();
    uint32_t h = seed;
    const uint32_t c1 = 0xcc9e2d51, c2 = 0x1b873593;
    size_t r = n & ~(size_t)3;
    for (size_t i = 0; i < r; i += 4) {
        uint32_t k;
        std::memcpy(&k, data + i, 4);
        k *= c1;
        k = (k << 15) | (k >> 17);
        k *= c2;
        h ^= k;
        h = (h << 13) | (h >> 19);
        h = h * 5 + 0xe6546b64;
    }
    uint32_t k = 0;
    size_t t = n & 3;
    if (t == 3) k ^= (uint32_t)data[r + 2] << 16;
    if (t >= 2) k ^= (uint32_t)data[r + 1] << 8;
    if (t >= 1) {
        k ^= data[r];
        k *= c1;
        k = (k << 15) | (k >> 17);
        k *= c2;
        h ^= k;
    }
    h ^= (uint32_t)n;
    h ^= h >> 16;
    h *= 0x85ebca6b;
    h ^= h >> 13;
    h *= 0xc2b2ae35;
    h ^= h >> 16;
    return h;
}

std::string DistrictName(const std::string& key) {
    std::string out;
    for (size_t i = 0; i < key.size(); ++i) {
        char c = key[i];
        if (c == '_') {
            out.push_back(' ');
            continue;
        }
        if (i > 0 && std::isupper((unsigned char)c) && std::islower((unsigned char)key[i - 1])) out.push_back(' ');
        out.push_back(c);
    }
    return out;
}

bool LoadPins(Archives& ar, std::vector<RawPin>& out, std::string& note, const std::atomic<bool>* cancel) {
    std::unordered_map<uint32_t, std::string> variants;
    Journal(ar, variants, cancel);
    int poi = Poi(ar, variants, out);
    int ft = Terminals(ar, out, cancel);
    note = std::to_string(ft) + " fast travel points, " + std::to_string(poi) + " shops and apartments";
    return !out.empty();
}

}
