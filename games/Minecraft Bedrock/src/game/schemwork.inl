namespace sr = schemrules;

enum : uint8_t { csUnknown, csMissing, csDone, csWrong, csTurned, csExtra };

struct PKind {
    std::string name, full;
    std::vector<sr::State> st;
    sr::Need need;
    bool air = false, late = false, partner = false, falls = false;
    uint8_t r = 150, g = 150, b = 150;
};

struct Plan {
    BuildList list;
    const RBuild* b = nullptr;
    int pick = -1, rot = 0, w = 0, h = 0, d = 0;
    size_t cells = 0, solid = 0;
    std::vector<PKind> kinds;
    std::vector<int32_t> grid;
    std::unique_ptr<std::atomic<uint8_t>[]> stat;
    bool In(int x, int y, int z) const { return x >= 0 && y >= 0 && z >= 0 && x < w && y < h && z < d; }
    size_t Idx(int x, int y, int z) const { return ((size_t)y * d + z) * w + x; }
};

struct BlockFacts {
    std::string name;
    int32_t version = 0;
    std::vector<mcstructure::SaveState> save;
    std::vector<sr::State> st;
    bool ok = false;
};

struct SchemNeed {
    std::string item;
    int need = 0, have = 0;
};

struct SchemHud {
    bool on = false;
    std::string name, hint;
    size_t total = 0, done = 0;
    int wrong = 0, turned = 0, extra = 0, layer = 0;
    std::vector<SchemNeed> needs;
};

struct Slot {
    std::string name;
    int count = 0;
};

std::atomic<bool> schemEasy{false}, schemAuto{false}, schemCheck{true}, schemStep{false}, schemHudOn{true}, schemReload{false}, schemMark{false};
std::atomic<int> schemLayer{0}, stepLayer{0}, creative{-1};
std::atomic<float> schemRate{6.0f};
std::atomic<bool> easyHas{false}, easyHold{false}, wantPickBlock{false};
std::atomic<int> easyCell[3];
std::atomic<int> lookNow{0};
std::shared_ptr<Plan> planNow;
std::mutex hudLock, saveLock;
SchemHud hudNow;
std::string saveName;
std::vector<Slot> inv;
uint64_t invAt = 0, putAt = 0, selAt = 0, modeAt = 0, whyAt = 0, nearAt = 0;
std::unordered_map<size_t, uint64_t> putPending;
std::unordered_map<uintptr_t, BlockFacts> factsOf;
std::unordered_map<uint64_t, uint8_t> judged;
size_t scanAt = 0;
bool loggedFacts = false, loggedPut = false;
std::string autoWhy;

void TagNodes(uintptr_t map, std::vector<uintptr_t>& out) {
    out.clear();
    uintptr_t head = Val<uintptr_t>(map);
    uint64_t size = Val<uint64_t>(map + 8);
    if (!head || !size || size > 64) return;
    std::vector<uintptr_t> stack{Val<uintptr_t>(head + 8)};
    while (!stack.empty() && out.size() < size) {
        uintptr_t n = stack.back();
        stack.pop_back();
        if (!n || n == head || Val<uint8_t>(n + 0x19, 1)) continue;
        out.push_back(n);
        stack.push_back(Val<uintptr_t>(n));
        stack.push_back(Val<uintptr_t>(n + 0x10));
    }
}

const BlockFacts& Facts(uintptr_t block) {
    auto it = factsOf.find(block);
    if (it != factsOf.end()) return it->second;
    if (factsOf.size() > 20000) factsOf.clear();
    BlockFacts f;
    f.name = BlockName(block);
    std::vector<uintptr_t> nodes, states;
    if (blocks::InImage(Val<uintptr_t>(block + 0xf8))) TagNodes(block + 0x100, nodes);
    for (uintptr_t n : nodes) {
        std::string key = mem::Str(n + 0x20);
        uint8_t type = Val<uint8_t>(n + 0x68, 0xff);
        if (key == "name" && type == 8) f.ok = mem::Str(n + 0x48) == f.name;
        else if (key == "version" && type == 3) f.version = Val<int32_t>(n + 0x48);
        else if (key == "states" && type == 10) TagNodes(n + 0x48, states);
    }
    if (f.ok)
        for (uintptr_t n : states) {
            mcstructure::SaveState s;
            s.key = mem::Str(n + 0x20);
            s.type = Val<uint8_t>(n + 0x68, 0xff);
            if (s.key.empty()) continue;
            if (s.type == 8) s.text = mem::Str(n + 0x48);
            else if (s.type == 3) s.num = Val<int32_t>(n + 0x48);
            else if (s.type == 1) s.num = Val<uint8_t>(n + 0x48);
            else continue;
            f.st.push_back({s.key, s.type == 8 ? s.text : std::to_string(s.num)});
            f.save.push_back(std::move(s));
        }
    if (!loggedFacts && f.name != "minecraft:air") {
        loggedFacts = true;
        LOG("schematics: block details %s (%s, %d states)", f.ok ? "found" : "not found", f.name.c_str(), (int)f.save.size());
    }
    return factsOf[block] = std::move(f);
}

std::shared_ptr<Plan> MakePlan(const BuildList& list, int pick, int rot) {
    auto p = std::make_shared<Plan>();
    p->list = list;
    p->b = &(*list)[(size_t)pick];
    p->pick = pick;
    p->rot = rot;
    const RBuild& b = *p->b;
    SchemSize(b, rot, p->w, p->d);
    p->h = b.h;
    if (p->w <= 0 || p->h <= 0 || p->d <= 0) return nullptr;
    size_t vol = (size_t)p->w * (size_t)p->h * (size_t)p->d;
    if (vol > 40000000) return nullptr;
    p->cells = vol;
    for (const RBlock& k : b.blocks) {
        PKind pk;
        std::string st = sr::Turn(k.states, rot);
        pk.name = k.id;
        pk.full = st.empty() ? k.id : k.id + " " + st;
        pk.st = sr::Parse(st);
        pk.need = sr::NeedFor(k.id, pk.st);
        pk.air = k.air;
        pk.late = sr::Late(k.id, k.states);
        pk.partner = pk.need.skip && (k.id.find("door") != std::string::npos || sr::Short(k.id) == "bed");
        pk.falls = sr::Falls(k.id);
        pk.r = k.r, pk.g = k.g, pk.b = k.b;
        p->kinds.push_back(std::move(pk));
    }
    p->grid.assign(vol, -1);
    const int zero[3] = {0, 0, 0};
    for (const SchemCell& c : b.cells) {
        int at[3];
        SchemWorld(b, rot, zero, c, at);
        if (c.block < 0 || c.block >= (int)p->kinds.size() || !p->In(at[0], at[1], at[2])) continue;
        p->grid[p->Idx(at[0], at[1], at[2])] = c.block;
    }
    for (int32_t k : p->grid)
        if (k >= 0 && !p->kinds[(size_t)k].air) ++p->solid;
    p->stat = std::make_unique<std::atomic<uint8_t>[]>(vol);
    for (size_t i = 0; i < vol; ++i) p->stat[i].store(csUnknown, std::memory_order_relaxed);
    return p;
}

uint8_t Judge(const Plan& p, int kind, uintptr_t have) {
    if (!have) return csUnknown;
    uint64_t key = (uint64_t)have * 1000003ull + (uint64_t)kind;
    auto it = judged.find(key);
    if (it != judged.end()) return it->second;
    if (judged.size() > 60000) judged.clear();
    const PKind& k = p.kinds[(size_t)kind];
    const BlockFacts& f = Facts(have);
    if (f.name.empty()) return csUnknown;
    int solid = SolidKind(have);
    uint8_t r;
    if (k.air) r = solid == 0 || sr::Soft(f.name) ? csDone : csExtra;
    else if (sr::SameBlock(k.name, f.name)) r = sr::SameFacing(k.st, f.st) ? csDone : csTurned;
    else if (solid == 0 || sr::Soft(f.name)) r = csMissing;
    else r = csWrong;
    judged[key] = r;
    return r;
}

void Check(Plan& p, const int lo[3], int x, int y, int z) {
    if (!p.In(x, y, z)) return;
    size_t i = p.Idx(x, y, z);
    int32_t k = p.grid[i];
    if (k < 0) return;
    uint8_t s = Judge(p, k, BlockAt(lo[0] + x, lo[1] + y, lo[2] + z));
    if (s != csUnknown) p.stat[i].store(s, std::memory_order_relaxed);
}

bool LayerOk(int y) {
    if (schemStep.load()) return y <= stepLayer.load();
    int l = schemLayer.load();
    return l <= 0 || y == l - 1;
}

void ReadInv(uintptr_t actor, uint64_t now) {
    if (now - invAt < 200) return;
    invAt = now;
    inv.assign(36, {});
    uintptr_t sup = Val<uintptr_t>(actor + 0x5f8), cont = sup ? Val<uintptr_t>(sup + 0xb8) : 0;
    uintptr_t from = cont ? Val<uintptr_t>(cont + 0x198) : 0, to = cont ? Val<uintptr_t>(cont + 0x1a0) : 0;
    if (!from || to - from != 36 * 0x98) return;
    static std::unordered_map<uintptr_t, std::string> names;
    if (names.size() > 4000) names.clear();
    for (int i = 0; i < 36; ++i) {
        uintptr_t s = from + (uintptr_t)i * 0x98;
        int n = Val<uint8_t>(s + 0x22);
        uintptr_t weak = n ? Val<uintptr_t>(s + 8) : 0, item = weak ? Val<uintptr_t>(weak) : 0;
        if (!item) continue;
        auto it = names.find(item);
        if (it == names.end()) it = names.emplace(item, ItemFullName(item)).first;
        inv[(size_t)i] = {it->second, n};
    }
}

int CountOf(const std::string& item) {
    int n = 0;
    for (const Slot& s : inv)
        if (s.count && sr::Short(s.name) == item) n += s.count;
    return n;
}

int SlotOf(const sr::Need& need, int slots) {
    for (const std::string& want : need.items)
        for (int i = 0; i < slots && i < (int)inv.size(); ++i)
            if (inv[(size_t)i].count >= 1 && sr::Short(inv[(size_t)i].name) == want) return i;
    return -1;
}

std::string Pretty(std::string s) {
    s = sr::Short(s);
    for (char& c : s)
        if (c == '_') c = ' ';
    return s;
}

int LookCard(uintptr_t actor) {
    float o[3], d[3];
    if (!Eye(actor, o, d)) return 0;
    float yaw = std::atan2(-d[0], d[2]) * 57.29578f;
    return (int)std::lround(yaw / 90.0f) & 3;
}

int FaceFor(const PKind& k, const int at[3], int look, bool force, std::string& why) {
    static const char* const kDir[4] = {"south", "west", "north", "east"};
    std::string id = sr::Short(k.name);
    int mask = 63;
    bool hand = false;
    auto get = [&](const char* key) { return sr::Get(k.st, key); };
    auto face = [&](int want) {
        if (want == look) return true;
        why = std::string("Turn to face ") + kDir[want & 3] + " for the " + Pretty(id);
        return false;
    };
    std::string axis = get("pillar_axis"), half = get("minecraft:vertical_half"), weird = get("weirdo_direction"), card = get("minecraft:cardinal_direction"),
                torch = get("torch_facing_direction"), hang = get("hanging"), facing = get("facing_direction");
    if (axis == "y") mask = 3;
    else if (axis == "x") mask = 48;
    else if (axis == "z") mask = 12;
    if (id.find("double_slab") != std::string::npos) hand = true;
    else if (half == "bottom") mask = 2;
    else if (half == "top") mask = 1;
    if (!weird.empty()) {
        static const int kTo[4] = {3, 1, 0, 2};
        if (!face(kTo[std::atoi(weird.c_str()) & 3])) return -1;
        mask = get("upside_down_bit") == "1" ? 1 : 2;
    }
    if (!card.empty()) {
        static const char* const kBox[] = {"chest", "trapped_chest", "ender_chest", "furnace", "smoker", "blast_furnace", "loom", "stonecutter", "carved_pumpkin", "lit_pumpkin"};
        bool box = false;
        for (const char* b : kBox) box = box || id == b;
        int n = 0;
        while (n < 4 && card != kDir[n]) ++n;
        if (box && n < 4) {
            if (!face((n + 2) & 3)) return -1;
        } else {
            hand = true;
        }
    }
    if (!torch.empty()) {
        if (torch == "top" || torch == "unknown") mask = 2;
        else hand = true;
    }
    if (hang == "1") mask = 1;
    else if (hang == "0") mask = 2;
    if (!facing.empty()) {
        int f = std::atoi(facing.c_str());
        if (id == "ladder" && f >= 2 && f <= 5) mask = 1 << f;
        else if (id.find("glazed") == std::string::npos) hand = true;
    }
    for (const char* key : {"direction", "lever_direction", "attachment", "minecraft:block_face", "minecraft:facing_direction", "ground_sign_direction"})
        if (!get(key).empty()) hand = true;
    if (hand && !force) {
        why = "Place the " + Pretty(id) + " yourself: it has to face the right way";
        return -1;
    }
    if (hand) mask = 63;
    for (int f : {1, 0, 2, 3, 4, 5}) {
        if (!(mask & (1 << f))) continue;
        int n[3] = {at[0], at[1], at[2]};
        Side(f ^ 1, n);
        uintptr_t b = BlockAt(n[0], n[1], n[2]);
        if (SolidKind(b) != 1) continue;
        std::string nb = BlockName(b);
        if (sr::Opens(nb) || sr::Soft(nb)) continue;
        return f;
    }
    why = "Nothing next to the " + Pretty(id) + " to place it on yet";
    return -1;
}

bool InBody(uintptr_t actor, const int c[3]) {
    float b[6];
    uintptr_t bx = ecs::Of(ecs::Storage(Val<uintptr_t>(actor + 0x10), kAabb), Val<uint32_t>(actor + 0x18), 32);
    if (!bx || !mem::Read(bx, b, sizeof(b)) || !Finite(b, 6)) return true;
    for (int a = 0; a < 3; ++a)
        if (b[a + 3] <= c[a] + 0.01f || b[a] >= c[a] + 0.99f) return false;
    return true;
}

bool PutCell(uintptr_t actor, uintptr_t gm, Plan& p, const int lo[3], const int c[3], bool force, std::string& why) {
    uint64_t now = Now();
    size_t i = p.Idx(c[0], c[1], c[2]);
    const PKind& k = p.kinds[(size_t)p.grid[i]];
    int at[3] = {lo[0] + c[0], lo[1] + c[1], lo[2] + c[2]};
    bool own = ownWorld.load(), gratis = own && creative.load() == 1;
    if (!k.late && InBody(actor, at)) {
        why = "You are standing where the next block goes";
        return false;
    }
    if (k.need.skip && !k.partner && !gratis) {
        why = "The " + Pretty(k.name) + " can't be placed in Survival";
        return false;
    }
    if (own) {
        std::string item;
        int n = 0;
        if (!gratis && !k.partner) {
            for (const std::string& want : k.need.items)
                if (CountOf(want) >= k.need.count) {
                    item = want;
                    break;
                }
            if (item.empty()) {
                why = "You have no " + Pretty(k.need.items.empty() ? k.name : k.need.items[0]);
                return false;
            }
            n = k.need.count;
        }
        std::string text = At("setblock " + P(at[0], at[1], at[2]) + " " + k.full);
        if (text.empty()) return false;
        if (!k.partner) {
            static const int kNext[5][3] = {{0, 1, 0}, {1, 0, 0}, {-1, 0, 0}, {0, 0, 1}, {0, 0, -1}};
            for (const auto& o : kNext) {
                int x = c[0] + o[0], y = c[1] + o[1], z = c[2] + o[2];
                if (!p.In(x, y, z)) continue;
                size_t ni = p.Idx(x, y, z);
                int32_t nk = p.grid[ni];
                if (nk < 0 || !p.kinds[(size_t)nk].partner || p.kinds[(size_t)nk].name != k.name || p.stat[ni].load(std::memory_order_relaxed) != csMissing) continue;
                text += "\n" + At("setblock " + P(lo[0] + x, lo[1] + y, lo[2] + z) + " " + p.kinds[(size_t)nk].full);
                putPending[ni] = now;
                break;
            }
        }
        cmd::Push(text, 0, cmd::SchemPut, n, item.empty() ? item : "minecraft:" + item);
        for (Slot& s : inv) {
            if (n <= 0) break;
            if (!s.count || sr::Short(s.name) != item) continue;
            int take = std::min(n, s.count);
            s.count -= take;
            n -= take;
        }
        putPending[i] = now;
        putAt = now;
        return true;
    }
    if (k.partner) return false;
    int slot = SlotOf(k.need, 9);
    if (slot < 0) {
        std::string nm = Pretty(k.need.items.empty() ? k.name : k.need.items[0]);
        why = SlotOf(k.need, 36) >= 0 ? "Put " + nm + " in your hotbar" : "You have no " + nm;
        return false;
    }
    int f = FaceFor(k, at, LookCard(actor), force, why);
    if (f < 0) return false;
    uintptr_t sup = Val<uintptr_t>(actor + 0x5f8);
    int32_t cur = -1;
    if (!sup || !Get(sup + 0x10, cur)) return false;
    if (cur != slot) {
        if (!targets[tSelectSlot].ok || !CallSelect(sup, slot)) return false;
        selAt = now;
        return true;
    }
    if (now - selAt < 90) return true;
    int n[3] = {at[0], at[1], at[2]};
    Side(f ^ 1, n);
    bool ok = Put(gm, n, f);
    if (!loggedPut) {
        loggedPut = true;
        LOG("schematics: placed a block from your hotbar (%d)", (int)ok);
    }
    putPending[i] = now;
    putAt = now;
    return ok;
}

bool Waits(size_t i, uint64_t now) {
    auto it = putPending.find(i);
    if (it == putPending.end()) return false;
    if (now - it->second < 900) return true;
    putPending.erase(it);
    return false;
}

bool GhostRay(uintptr_t actor, const Plan& p, const int lo[3], int out[3]) {
    float o[3], d[3];
    if (!Eye(actor, o, d)) return false;
    bool got = false;
    int last[3] = {INT_MIN, 0, 0};
    for (float t = 0.2f; t < 5.2f; t += 0.04f) {
        int c[3];
        for (int a = 0; a < 3; ++a) c[a] = (int)std::floor(o[a] + d[a] * t);
        if (!std::memcmp(c, last, sizeof(c))) continue;
        std::memcpy(last, c, sizeof(c));
        int x = c[0] - lo[0], y = c[1] - lo[1], z = c[2] - lo[2];
        if (p.In(x, y, z) && LayerOk(y)) {
            size_t i = p.Idx(x, y, z);
            int32_t k = p.grid[i];
            if (k >= 0 && !p.kinds[(size_t)k].air && p.stat[i].load(std::memory_order_relaxed) == csMissing) {
                out[0] = x, out[1] = y, out[2] = z;
                got = true;
            }
        }
        uintptr_t b = BlockAt(c[0], c[1], c[2]);
        if (SolidKind(b) == 1 && !sr::Soft(BlockName(b))) return got;
    }
    return got;
}

void AutoPut(uintptr_t actor, uintptr_t gm, Plan& p, const int lo[3], uint64_t now) {
    float o[3], dir[3];
    if (!Eye(actor, o, dir)) return;
    float reach = ownWorld.load() ? 5.6f : 4.6f;
    struct Cand {
        int c[3];
        float score;
    };
    std::vector<Cand> list;
    int e[3];
    for (int a = 0; a < 3; ++a) e[a] = (int)std::floor(o[a]) - lo[a];
    for (int y = e[1] - 6; y <= e[1] + 6; ++y)
        for (int z = e[2] - 6; z <= e[2] + 6; ++z)
            for (int x = e[0] - 6; x <= e[0] + 6; ++x) {
                if (!p.In(x, y, z) || !LayerOk(y)) continue;
                size_t i = p.Idx(x, y, z);
                int32_t k = p.grid[i];
                if (k < 0 || p.kinds[(size_t)k].air || p.stat[i].load(std::memory_order_relaxed) != csMissing) continue;
                float dx = lo[0] + x + 0.5f - o[0], dy = lo[1] + y + 0.5f - o[1], dz = lo[2] + z + 0.5f - o[2];
                float dist = std::sqrt(dx * dx + dy * dy + dz * dz);
                if (dist > reach || Waits(i, now)) continue;
                const PKind& pk = p.kinds[(size_t)k];
                if (pk.late || pk.falls) {
                    bool hold = false;
                    for (int f = 0; f < (pk.falls ? 1 : 6) && !hold; ++f) {
                        int n[3] = {lo[0] + x, lo[1] + y, lo[2] + z};
                        Side(f, n);
                        hold = Solid(n[0], n[1], n[2]);
                    }
                    if (!hold) continue;
                }
                list.push_back({{x, y, z}, (pk.partner ? 8000.0f : pk.late ? 4000.0f : 0.0f) + y * 10.0f + dist});
            }
    std::sort(list.begin(), list.end(), [](const Cand& a, const Cand& b) { return a.score < b.score; });
    std::string first;
    int tries = 0;
    for (const Cand& c : list) {
        std::string why;
        if (PutCell(actor, gm, p, lo, c.c, false, why)) {
            autoWhy.clear();
            return;
        }
        if (first.empty()) first = why;
        if (++tries >= 60) break;
    }
    autoWhy = first;
}

void PublishHud(const Plan& p) {
    std::map<std::string, int> need;
    SchemHud h;
    h.on = true;
    h.name = p.b->name;
    h.total = p.solid;
    int low = p.h;
    size_t flat = (size_t)p.w * p.d;
    std::vector<int> all(p.kinds.size(), 0), missing(p.kinds.size(), 0);
    for (size_t i = 0; i < p.cells; ++i) {
        int32_t k = p.grid[i];
        if (k < 0) continue;
        uint8_t s = p.stat[i].load(std::memory_order_relaxed);
        if (p.kinds[(size_t)k].air) {
            if (s == csExtra) ++h.extra;
            continue;
        }
        if (s == csDone) {
            ++h.done;
            continue;
        }
        if (s == csWrong) ++h.wrong;
        if (s == csTurned) {
            ++h.turned;
            continue;
        }
        int y = (int)(i / flat);
        if (y < low && s == csMissing) low = y;
        if (schemStep.load() ? y == stepLayer.load() : LayerOk(y)) ++missing[(size_t)k];
    }
    stepLayer = std::min(low, p.h - 1);
    h.layer = schemStep.load() ? stepLayer.load() + 1 : schemLayer.load();
    for (size_t k = 0; k < p.kinds.size(); ++k)
        if (missing[k] && !p.kinds[k].need.skip && !p.kinds[k].need.items.empty()) need[p.kinds[k].need.items[0]] += missing[k] * p.kinds[k].need.count;
    for (const auto& n : need) h.needs.push_back({"minecraft:" + n.first, n.second, CountOf(n.first)});
    std::sort(h.needs.begin(), h.needs.end(), [](const SchemNeed& a, const SchemNeed& b) {
        bool x = a.have < a.need, y = b.have < b.need;
        if (x != y) return x;
        return a.need != b.need ? a.need > b.need : a.item < b.item;
    });
    if (schemAuto.load()) h.hint = autoWhy;
    std::lock_guard<std::mutex> l(hudLock);
    hudNow = std::move(h);
}

void HudOff() {
    std::lock_guard<std::mutex> l(hudLock);
    hudNow.on = false;
}

void SavePlace() {
    if (schemDir.empty()) return;
    BuildList list = Builds();
    std::string id;
    int v[5];
    {
        std::lock_guard<std::mutex> l(schemLock);
        if (!schemLocked || schemPick < 0 || schemPick >= (int)list->size()) return;
        id = (*list)[(size_t)schemPick].id;
        v[0] = schemRot, v[1] = schemLo[0], v[2] = schemLo[1], v[3] = schemLo[2], v[4] = schemDim;
    }
    std::error_code ec;
    fs::create_directories(schemDir, ec);
    std::ofstream f(fs::path(schemDir) / "placement.txt", std::ios::trunc);
    f << id << "\n" << v[0] << " " << v[1] << " " << v[2] << " " << v[3] << " " << v[4] << "\n";
}

bool LoadPlace(std::string& name) {
    if (schemDir.empty()) return false;
    std::ifstream f(fs::path(schemDir) / "placement.txt");
    std::string id;
    int v[5];
    if (!std::getline(f, id) || !(f >> v[0] >> v[1] >> v[2] >> v[3] >> v[4])) return false;
    while (!id.empty() && (id.back() == '\r' || id.back() == ' ')) id.pop_back();
    BuildList list = Builds();
    for (int i = 0; i < (int)list->size(); ++i) {
        if ((*list)[(size_t)i].id != id) continue;
        std::lock_guard<std::mutex> l(schemLock);
        schemPick = i;
        schemRot = v[0] & 7;
        schemLo[0] = v[1], schemLo[1] = v[2], schemLo[2] = v[3];
        schemDim = v[4];
        schemHas = schemLocked = true;
        name = (*list)[(size_t)i].name;
        return true;
    }
    return false;
}

void SaveBuildNow(const std::string& name) {
    int lo[3], hi[3];
    {
        std::lock_guard<std::mutex> l(boxLock);
        if (!hasCorner[0] || !hasCorner[1]) return Note("Set Corner 1 and Corner 2 first");
    }
    Box(lo, hi);
    int w = hi[0] - lo[0] + 1, h = hi[1] - lo[1] + 1, d = hi[2] - lo[2] + 1;
    if (w > 256 || h > 384 || d > 256 || (int64_t)w * h * d > 400000) return Note("The box is too big to save: at most 400,000 blocks");
    if (schemDir.empty()) return Note("The schematics folder was not found");
    std::vector<mcstructure::SaveBlock> pal;
    std::unordered_map<uintptr_t, int32_t> index;
    std::vector<int32_t> cells((size_t)w * h * d, -1);
    size_t solid = 0;
    for (int x = 0; x < w; ++x)
        for (int y = 0; y < h; ++y)
            for (int z = 0; z < d; ++z) {
                uintptr_t b = BlockAt(lo[0] + x, lo[1] + y, lo[2] + z);
                if (!b) return Note("Part of the box is not loaded: walk closer and save again");
                auto it = index.find(b);
                if (it == index.end()) {
                    const BlockFacts& f = Facts(b);
                    if (!f.ok) return Note("The blocks could not be read in this version of the game");
                    it = index.emplace(b, (int32_t)pal.size()).first;
                    pal.push_back({f.name, f.version, f.save});
                }
                cells[((size_t)x * h + y) * d + z] = it->second;
                if (pal[(size_t)it->second].name != "minecraft:air") ++solid;
            }
    if (!solid) return Note("There are no blocks in the box");
    std::wstring file;
    for (char c : name)
        if (std::isalnum((unsigned char)c) || c == ' ' || c == '_' || c == '-') file += (wchar_t)(unsigned char)c;
    while (!file.empty() && file.back() == L' ') file.pop_back();
    if (file.size() > 60) file.resize(60);
    if (file.empty()) file = L"My build";
    std::error_code ec;
    fs::create_directories(schemDir, ec);
    fs::path path = fs::path(schemDir) / (file + L".mcstructure");
    for (int n = 2; fs::exists(path, ec) && n < 1000; ++n) path = fs::path(schemDir) / (file + L" " + std::to_wstring(n) + L".mcstructure");
    if (!mcstructure::Save(path.wstring(), w, h, d, pal, cells)) return Note("The file could not be written");
    LOG("schematic saved: %d x %d x %d, %zu blocks", w, h, d, solid);
    schemMark = false;
    schemReload = true;
    Note("Saved " + U8(path.stem().wstring()) + " with " + std::to_string(solid) + " blocks. Find it under My builds");
}

void SchemTick(uintptr_t actor, uintptr_t gm, bool live) {
    uint64_t now = Now();
    if (easyHold.load() && !(GetAsyncKeyState(VK_RBUTTON) & 0x8000)) easyHold = false;
    lookNow = LookCard(actor);
    std::string save;
    {
        std::lock_guard<std::mutex> l(saveLock);
        save.swap(saveName);
    }
    if (!save.empty()) SaveBuildNow(save);
    int pick, rot, lo[3], dim;
    bool locked;
    std::shared_ptr<Plan> p;
    {
        std::lock_guard<std::mutex> l(schemLock);
        pick = schemPick;
        rot = schemRot;
        locked = schemLocked && schemHas;
        dim = schemDim;
        std::memcpy(lo, schemLo, sizeof(lo));
        p = planNow;
    }
    auto rest = [] {
        easyHas = false;
        easyHold = false;
        HudOff();
    };
    BuildList list = Builds();
    if (pick < 0 || pick >= (int)list->size()) {
        rest();
        if (p) {
            std::lock_guard<std::mutex> l(schemLock);
            planNow.reset();
        }
        return;
    }
    static int scanLo[3] = {INT_MIN, 0, 0};
    if (!p || p->list != list || p->pick != pick || p->rot != rot) {
        p = MakePlan(list, pick, rot);
        judged.clear();
        putPending.clear();
        scanAt = 0;
        scanLo[0] = INT_MIN;
        {
            std::lock_guard<std::mutex> l(schemLock);
            planNow = p;
            if (!p) schemPick = -1;
        }
        if (!p) {
            rest();
            return Note("This build is too big to show");
        }
    }
    if (!locked) {
        rest();
        scanLo[0] = INT_MIN;
        return SchemTrack(actor);
    }
    if (dim != curDim.load() || !posOk) return rest();
    if (std::memcmp(scanLo, lo, sizeof(scanLo))) {
        std::memcpy(scanLo, lo, sizeof(scanLo));
        for (size_t i = 0; i < p->cells; ++i) p->stat[i].store(csUnknown, std::memory_order_relaxed);
        scanAt = 0;
        putPending.clear();
    }
    ReadInv(actor, now);
    int px = (int)std::floor(pos[0]) - lo[0], py = (int)std::floor(pos[1]) - lo[1], pz = (int)std::floor(pos[2]) - lo[2];
    if (now - nearAt > 80) {
        nearAt = now;
        for (int y = py - 7; y <= py + 6; ++y)
            for (int z = pz - 6; z <= pz + 6; ++z)
                for (int x = px - 6; x <= px + 6; ++x) Check(*p, lo, x, y, z);
    }
    static uint64_t hudAt = 0;
    for (int budget = 3000, step = 0; budget > 0 && step < 40000; ++step) {
        if (scanAt >= p->cells) {
            if (now - hudAt < 250) break;
            hudAt = now;
            scanAt = 0;
            PublishHud(*p);
            break;
        }
        size_t i = scanAt++;
        if (p->grid[i] < 0) continue;
        int x = (int)(i % (size_t)p->w), z = (int)(i / (size_t)p->w % (size_t)p->d), y = (int)(i / ((size_t)p->w * p->d));
        if (std::abs(x - px) > 72 || std::abs(z - pz) > 72) continue;
        --budget;
        Check(*p, lo, x, y, z);
    }
    if ((schemEasy.load() || schemAuto.load()) && ownWorld.load() && now - modeAt > 1500) {
        modeAt = now;
        std::string me = Me();
        if (!me.empty()) cmd::Push("testfor " + me.substr(0, me.size() - 1) + ",m=creative]", 0, cmd::ModeTest);
    }
    int c[3];
    bool has = live && schemEasy.load() && GhostRay(actor, *p, lo, c);
    if (has)
        for (int a = 0; a < 3; ++a) easyCell[a] = lo[a] + c[a];
    easyHas = has;
    if (wantPickBlock.exchange(false) && has) {
        const PKind& k = p->kinds[(size_t)p->grid[p->Idx(c[0], c[1], c[2])]];
        int slot = SlotOf(k.need, 9);
        uintptr_t sup = Val<uintptr_t>(actor + 0x5f8);
        if (slot >= 0 && sup && targets[tSelectSlot].ok) CallSelect(sup, slot);
        else Note("Put " + Pretty(k.need.items.empty() ? k.name : k.need.items[0]) + " in your hotbar");
    }
    if (!gm || !live || (ownWorld.load() && creative.load() < 0)) return;
    if (easyHold.load()) {
        if (!has || now - putAt < 170 || Waits(p->Idx(c[0], c[1], c[2]), now)) return;
        std::string why;
        if (!PutCell(actor, gm, *p, lo, c, true, why) && !why.empty() && now - whyAt > 2500) {
            whyAt = now;
            Note(why);
        }
        return;
    }
    uint64_t gap = (uint64_t)(1000.0f / std::clamp(schemRate.load(), 1.0f, 20.0f));
    if (!ownWorld.load()) gap = std::max<uint64_t>(gap, 160);
    if (schemAuto.load() && now - putAt >= gap && cmd::Pending() < 200) AutoPut(actor, gm, *p, lo, now);
}
