#include "ingame/cheats.h"
#include "ingame/log.h"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

namespace schedule1 {

namespace {

using il2::Class;
using il2::Method;
using il2::Object;
using un::Fld;
using un::Vec3;

const char* kAsm = "Assembly-CSharp";

struct Guid {
    uint32_t a = 0;
    uint16_t b = 0, c = 0;
    uint8_t d[8] = {0, 0, 0, 0, 0, 0, 0, 0};
};
static_assert(sizeof(Guid) == 16, "Guid is 16 bytes");

struct Refs {
    Class *customer = nullptr, *npc = nullptr, *contract = nullptr, *quest = nullptr, *info = nullptr, *location = nullptr, *map = nullptr,
          *region = nullptr;
    Fld unlocked, locked, offer, current, waiting, npcOf, dealer, conDealer, conPlace, state, infoGuid, infoPlace, stand, locStatic, locGuid,
        regions, regionPlaces;
    Method* fullName = nullptr;
} R;

struct Known {
    std::string name;
    int rank = 0;
};

std::mutex lk;
std::vector<Known> known;
std::unordered_map<Object*, std::string> names;
double nextScan = 0, nextFlush = 0;
bool can = false;

bool Inst(const Fld& f) { return f && !f.isStatic; }

bool Stat(const Fld& f) { return f && f.isStatic; }

std::string StrOf(Object* s) { return s ? il2::Str(s) : std::string(); }

std::string Lower(std::string s) {
    for (char& ch : s) ch = (char)std::tolower((unsigned char)ch);
    return s;
}

std::string Trim(const std::string& s) {
    size_t a = s.find_first_not_of(" \t\r\n"), b = s.find_last_not_of(" \t\r\n");
    return a == std::string::npos ? std::string() : s.substr(a, b - a + 1);
}

int Hex(char ch) {
    if (ch >= '0' && ch <= '9') return ch - '0';
    ch = (char)std::tolower((unsigned char)ch);
    return ch >= 'a' && ch <= 'f' ? ch - 'a' + 10 : -1;
}

bool ParseGuid(const std::string& s, Guid& g) {
    std::string h;
    for (char ch : s) {
        if (ch == '-' || ch == '{' || ch == '}') continue;
        if (Hex(ch) < 0) return false;
        h.push_back(ch);
    }
    if (h.size() != 32) return false;
    auto byte = [&h](size_t i) { return (uint8_t)(Hex(h[i * 2]) * 16 + Hex(h[i * 2 + 1])); };
    g.a = ((uint32_t)byte(0) << 24) | ((uint32_t)byte(1) << 16) | ((uint32_t)byte(2) << 8) | byte(3);
    g.b = (uint16_t)((byte(4) << 8) | byte(5));
    g.c = (uint16_t)((byte(6) << 8) | byte(7));
    for (size_t i = 0; i < 8; ++i) g.d[i] = byte(8 + i);
    return true;
}

std::vector<Object*> Customers() {
    std::vector<Object*> out = il2::ListItems(un::Static(R.unlocked));
    if (Stat(R.locked))
        for (Object* c : il2::ListItems(un::Static(R.locked))) out.push_back(c);
    return out;
}

std::string NameOf(Object* cust) {
    Object* npc = un::Ref(cust, R.npcOf);
    if (!un::Alive(npc)) return {};
    auto it = names.find(npc);
    if (it != names.end()) return it->second;
    std::string n = Trim(StrOf(un::Call(R.fullName, npc)));
    names[npc] = n;
    return n;
}

bool MyDeal(Object* con) {
    return un::Alive(con) && un::Val<int>(con, R.state, 0) == 1 && !un::Alive(un::Ref(con, R.conDealer));
}

int RankOf(Object* cust) {
    if (MyDeal(un::Ref(cust, R.current))) return un::Val<bool>(cust, R.waiting, false) ? 3 : 2;
    if (un::Ref(cust, R.offer) && !un::Alive(un::Ref(cust, R.dealer))) return 1;
    return 0;
}

Object* OfferPlace(Object* info) {
    Object* loc = un::Ref(info, R.infoPlace);
    if (un::Alive(loc)) return loc;
    std::string text = StrOf(un::Ref(info, R.infoGuid));
    if (text.empty()) return nullptr;
    Guid want;
    bool parsed = ParseGuid(text, want);
    std::string low = Lower(text);
    Object* regs = un::Ref(Singleton(R.map), R.regions);
    size_t nr = regs ? il2::Length(regs) : 0;
    for (size_t i = 0; i < nr && i < 64; ++i) {
        Object* locs = un::Ref(il2::At(regs, i), R.regionPlaces);
        size_t nl = locs ? il2::Length(locs) : 0;
        for (size_t k = 0; k < nl && k < 256; ++k) {
            Object* l = il2::At(locs, k);
            if (!un::Alive(l)) continue;
            if (parsed && Inst(R.locGuid)) {
                Guid have = un::Val<Guid>(l, R.locGuid, Guid{});
                if (std::memcmp(&have, &want, sizeof(Guid)) == 0) return l;
            }
            if (Lower(StrOf(un::Ref(l, R.locStatic))) == low) return l;
        }
    }
    return nullptr;
}

Object* PlaceOf(Object* cust) {
    Object* con = un::Ref(cust, R.current);
    if (MyDeal(con)) {
        Object* place = un::Ref(con, R.conPlace);
        return un::Alive(place) ? place : nullptr;
    }
    Object* info = un::Ref(cust, R.offer);
    if (info && !un::Alive(un::Ref(cust, R.dealer))) return OfferPlace(info);
    return nullptr;
}

void Scan(double now) {
    if (now < nextScan) return;
    nextScan = now + 1.5;
    if (now >= nextFlush) {
        names.clear();
        nextFlush = now + 60.0;
    }
    std::vector<Known> list;
    for (Object* cust : Customers()) {
        if (!un::Alive(cust)) continue;
        Known k;
        k.name = NameOf(cust);
        if (k.name.empty()) continue;
        k.rank = RankOf(cust);
        list.push_back(k);
        if (list.size() >= 400) break;
    }
    std::lock_guard<std::mutex> g(lk);
    known = std::move(list);
}

std::string Pick(const std::string& typed, std::string& why) {
    std::lock_guard<std::mutex> g(lk);
    if (known.empty()) {
        why = "Customers are not ready yet, try again in a moment";
        return {};
    }
    if (typed.empty()) {
        const Known* best = nullptr;
        for (const Known& k : known)
            if (k.rank > 0 && (!best || k.rank > best->rank)) best = &k;
        if (!best) {
            why = "You have no deals right now. Type a customer's name to go to them";
            return {};
        }
        return best->name;
    }
    std::string t = Lower(typed);
    const Known* hit = nullptr;
    int score = 0;
    for (const Known& k : known) {
        std::string n = Lower(k.name);
        int s = n == t ? 3 : n.rfind(t, 0) == 0 ? 2 : n.find(t) != std::string::npos ? 1 : 0;
        if (s > score) {
            score = s;
            hit = &k;
        }
    }
    if (!hit) {
        why = "No customer is called " + typed;
        return {};
    }
    return hit->name;
}

void Go(const Ctx& c, const std::string& name) {
    if (!c.inWorld || !c.player) return;
    Object* cust = nullptr;
    for (Object* x : Customers())
        if (un::Alive(x) && NameOf(x) == name) {
            cust = x;
            break;
        }
    if (!cust) {
        Note(name + " was not found");
        return;
    }
    Object* npc = un::Ref(cust, R.npcOf);
    Object* place = PlaceOf(cust);
    Object* stand = place ? un::Ref(place, R.stand) : nullptr;
    bool spot = un::Alive(stand);
    Object* from = spot ? stand : npc;
    if (!un::Alive(from)) {
        Note("Can't find where " + name + " is");
        return;
    }
    Vec3 at = un::Position(from);
    Vec3 f = un::Flat(un::Forward(from));
    if (un::Len(f) < 0.1f) f = Vec3{0, 0, 1};
    Vec3 target = un::Add(at, un::Mul(un::Norm(f), 1.5f));
    std::string result;
    if (Teleport(c, target, true, result)) Note(spot ? "You are at " + name + "'s deal spot" : "You are next to " + name);
    else Note(result.empty() ? std::string("That did not work this time") : result);
}

bool Resolve(std::string&) {
    R.customer = un::C(kAsm, "ScheduleOne.Economy", "Customer");
    R.npc = un::C(kAsm, "ScheduleOne.NPCs", "NPC");
    R.contract = un::C(kAsm, "ScheduleOne.Quests", "Contract");
    R.quest = un::C(kAsm, "ScheduleOne.Quests", "Quest");
    R.info = un::C(kAsm, "ScheduleOne.Quests", "ContractInfo");
    R.location = un::C(kAsm, "ScheduleOne.Economy", "DeliveryLocation");
    R.map = un::C(kAsm, "ScheduleOne.Map", "Map");
    R.region = un::C(kAsm, "ScheduleOne.Map", "MapRegionData");
    R.unlocked = un::F(R.customer, "UnlockedCustomers");
    R.locked = un::F(R.customer, "LockedCustomers");
    R.offer = un::F(R.customer, "offeredContractInfo");
    R.current = un::F(R.customer, "<CurrentContract>k__BackingField");
    R.waiting = un::F(R.customer, "<IsAwaitingDelivery>k__BackingField");
    R.npcOf = un::F(R.customer, "<NPC>k__BackingField");
    R.dealer = un::F(R.customer, "<AssignedDealer>k__BackingField");
    R.conDealer = un::F(R.contract, "<Dealer>k__BackingField");
    R.conPlace = un::F(R.contract, "DeliveryLocation");
    R.state = un::F(R.quest, "<State>k__BackingField");
    R.infoGuid = un::F(R.info, "DeliveryLocationGUID");
    R.infoPlace = un::F(R.info, "<DeliveryLocation>k__BackingField");
    R.stand = un::F(R.location, "CustomerStandPoint");
    R.locStatic = un::F(R.location, "StaticGUID");
    R.locGuid = un::F(R.location, "<GUID>k__BackingField");
    R.regions = un::F(R.map, "Regions");
    R.regionPlaces = un::F(R.region, "RegionDeliveryLocations");
    R.fullName = un::M(R.npc, "get_FullName", 0);
    can = R.customer && Stat(R.unlocked) && Inst(R.npcOf) && R.fullName && Inst(R.current) && Inst(R.conPlace) && Inst(R.stand) &&
          Inst(R.state);
    if (!can) LOG("customers: teleport to customer is not available");
    return true;
}

bool Supported(const std::string& id) { return id == "tp_customer" && can && CanTeleport(); }

void Tick(const Ctx& c) {
    if (!can) return;
    if (!c.inWorld || !c.player || c.stopping) {
        if (nextScan != 0) {
            std::lock_guard<std::mutex> g(lk);
            known.clear();
        }
        names.clear();
        nextScan = nextFlush = 0;
        return;
    }
    Scan(c.now);
}

void Release(const Ctx&) {
    {
        std::lock_guard<std::mutex> g(lk);
        known.clear();
    }
    names.clear();
    nextScan = nextFlush = 0;
}

void Wire(core::Model& m, std::mutex&) {
    core::Feature* f = m.find("tp_customer");
    if (!f || !f->available) return;
    f->apply = [](core::Feature& row) {
        if (!InWorldNow()) {
            row.result = "Load a save first";
            return;
        }
        std::string typed = Trim(row.inputs.empty() ? std::string() : row.inputs[0]);
        std::string why, name = Pick(typed, why);
        if (name.empty()) {
            row.result = why;
            return;
        }
        AskTeleport(name, [name] {
            if (!Queue("tp_customer", [name](const Ctx& c) { Go(c, name); })) Note("Too much at once, try again in a moment");
        });
        row.result = AskFirstOn() ? "Confirm to teleport" : "Teleporting to " + name;
    };
}

}

const Group& CustomerGroup() {
    static Group g{"Customers", &Resolve, &Supported, &Tick, nullptr, &Release, &Wire, nullptr};
    return g;
}

}
