#include "ingame/cheats.h"
#include "ingame/log.h"
#include "ui/icons.h"
#include <algorithm>
#include <atomic>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <mutex>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace schedule1 {

namespace {

using il2::Class;
using il2::Method;
using il2::Object;
using un::Fld;
using un::Vec3;

const char* kAsm = "Assembly-CSharp";
const char* kPage = "list_customers";
const char* kListCats[] = {"Deals", "Customers", "Locked"};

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
    Method *evaluate = nullptr, *sampleAsk = nullptr, *offerChance = nullptr, *sampleTry = nullptr, *counter = nullptr;
} R;

struct Avail {
    bool happy = false, sure = false;
} A;

struct Known {
    std::string name, key;
    int rank = 0;
    bool locked = false;
};

std::mutex lk;
std::vector<Known> known;
std::unordered_map<Object*, std::string> names;
std::vector<core::Item> listShown, listWaiting;
bool listPending = false;
double nextScan = 0, nextFlush = 0;
bool can = false;

std::atomic<bool> happyOn{false}, sureOn{false};

using EvaluateFn = float (*)(Object*, Object*, Object*, float*, int*, int*, float*, const void*);
using ChanceFn = float (*)(Object*, const void*);
using OfferFn = float (*)(Object*, Object*, float, const void*);
using SampleFn = float (*)(Object*, Object*, const void*);
using CounterFn = bool (*)(Object*, Object*, int, float, const void*);

EvaluateFn oEvaluate = nullptr;
ChanceFn oSampleAsk = nullptr;
OfferFn oOfferChance = nullptr;
SampleFn oSampleTry = nullptr;
CounterFn oCounter = nullptr;

float HookEvaluate(Object* self, Object* contract, Object* items, float* addiction, int* type, int* matched, float* gap, const void* mi) {
    InHook h;
    float r = oEvaluate(self, contract, items, addiction, type, matched, gap, mi);
    return happyOn.load() ? 1.0f : r;
}

float HookSampleAsk(Object* self, const void* mi) {
    InHook h;
    return happyOn.load() ? 1.0f : oSampleAsk(self, mi);
}

float HookOfferChance(Object* self, Object* items, float price, const void* mi) {
    InHook h;
    return happyOn.load() ? 1.0f : oOfferChance(self, items, price, mi);
}

float HookSampleTry(Object* self, Object* items, const void* mi) {
    InHook h;
    return sureOn.load() ? 1.0f : oSampleTry(self, items, mi);
}

bool HookCounter(Object* self, Object* product, int quantity, float price, const void* mi) {
    InHook h;
    return sureOn.load() ? true : oCounter(self, product, quantity, price, mi);
}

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

int CatOrder(const Known& k) { return k.rank > 0 ? 0 : k.locked ? 2 : 1; }

const std::vector<std::string>& Cats() {
    static const std::vector<std::string> cats(std::begin(kListCats), std::end(kListCats));
    return cats;
}

void PublishKnown(std::vector<Known> list) {
    std::stable_sort(list.begin(), list.end(), [](const Known& a, const Known& b) {
        if (CatOrder(a) != CatOrder(b)) return CatOrder(a) < CatOrder(b);
        if (a.rank != b.rank) return a.rank > b.rank;
        return a.name < b.name;
    });
    std::vector<core::Item> items;
    std::unordered_set<std::string> used;
    for (const Known& k : list) {
        core::Item it;
        it.id = !k.key.empty() && used.insert(k.key).second ? k.key : "cust:" + k.name;
        it.name = k.name;
        it.category = kListCats[CatOrder(k)];
        it.desc = k.rank == 3   ? "Waiting for you at the deal spot. Takes you there"
                  : k.rank == 2 ? "Has a deal with you. Takes you to the deal spot"
                  : k.rank == 1 ? "Wants to make a deal. Takes you to where they want to meet"
                  : k.locked    ? "Not unlocked yet. Takes you next to them"
                                : "Takes you next to them";
        items.push_back(it);
    }
    listPending = false;
    listWaiting.clear();
    if (SameRows(items, listShown)) return;
    if (PublishList(kPage, items, Cats())) {
        listShown = std::move(items);
    } else {
        listWaiting = std::move(items);
        listPending = true;
    }
}

void RetryList() {
    if (!listPending || !PublishList(kPage, listWaiting, Cats())) return;
    listShown = std::move(listWaiting);
    listWaiting.clear();
    listPending = false;
}

void ClearList() {
    listPending = false;
    listWaiting.clear();
    if (listShown.empty()) return;
    if (PublishList(kPage, {}, Cats())) listShown.clear();
}

void Scan(double now) {
    if (now < nextScan) return;
    nextScan = now + 1.5;
    if (now >= nextFlush) {
        names.clear();
        nextFlush = now + 60.0;
    }
    std::vector<Known> list;
    auto take = [&list](Object* cust, bool locked) {
        if (!un::Alive(cust) || list.size() >= 400) return;
        Known k;
        k.name = NameOf(cust);
        if (k.name.empty()) return;
        Object* npc = un::Ref(cust, R.npcOf);
        k.key = NpcKey(npc);
        k.rank = RankOf(cust);
        k.locked = locked;
        if (!k.key.empty()) QueueFace(k.key, npc);
        list.push_back(k);
    };
    for (Object* cust : il2::ListItems(un::Static(R.unlocked))) take(cust, false);
    if (Stat(R.locked))
        for (Object* cust : il2::ListItems(un::Static(R.locked))) take(cust, true);
    PublishKnown(list);
    std::lock_guard<std::mutex> g(lk);
    known = std::move(list);
}

std::string NextDeal(std::string& why) {
    std::lock_guard<std::mutex> g(lk);
    if (known.empty()) {
        why = "Customers are not ready yet, try again in a moment";
        return {};
    }
    const Known* best = nullptr;
    for (const Known& k : known)
        if (k.rank > 0 && (!best || k.rank > best->rank)) best = &k;
    if (!best) {
        why = "You have no deals right now. Pick a customer from Teleport to customer";
        return {};
    }
    return best->name;
}

void GoTo(const Ctx& c, Object* cust, const std::string& name) {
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

void Go(const Ctx& c, const std::string& key, const std::string& name) {
    if (!c.inWorld || !c.player) return;
    bool byKey = key.rfind("npc_", 0) == 0;
    for (Object* x : Customers()) {
        if (!un::Alive(x)) continue;
        if (byKey ? NpcKey(un::Ref(x, R.npcOf)) == key : NameOf(x) == name) {
            GoTo(c, x, name);
            return;
        }
    }
    Note(name + " was not found");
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
    R.evaluate = un::M(R.customer, "EvaluateDelivery", 6);
    R.sampleAsk = un::M(R.customer, "GetSampleRequestSuccessChance", 0);
    R.offerChance = un::M(R.customer, "GetOfferSuccessChance", 2);
    R.sampleTry = un::M(R.customer, "GetSampleSuccess", 1);
    R.counter = un::M(R.customer, "EvaluateCounteroffer", 3);
    can = R.customer && Stat(R.unlocked) && Inst(R.npcOf) && R.fullName && Inst(R.current) && Inst(R.conPlace) && Inst(R.stand) &&
          Inst(R.state);
    A.happy = R.evaluate != nullptr;
    A.sure = R.sampleTry || R.counter;
    if (!can) LOG("customers: teleport to customer is not available");
    if (!A.happy) LOG("customers: always satisfy is not available");
    return true;
}

bool Start(std::string& err) {
    std::string why;
    if (A.happy) {
        if (Hook(R.evaluate, (void*)&HookEvaluate, (void**)&oEvaluate, "deal results", &why)) {
            if (R.sampleAsk) Hook(R.sampleAsk, (void*)&HookSampleAsk, (void**)&oSampleAsk, "sample answers");
            if (R.offerChance) Hook(R.offerChance, (void*)&HookOfferChance, (void**)&oOfferChance, "deal offers");
        } else {
            A.happy = false;
            Broken("satisfy_customers", why);
        }
    }
    if (A.sure) {
        bool tried = R.sampleTry && Hook(R.sampleTry, (void*)&HookSampleTry, (void**)&oSampleTry, "sample results", &why);
        bool countered = R.counter && Hook(R.counter, (void*)&HookCounter, (void**)&oCounter, "counteroffers", tried ? nullptr : &why);
        if (!tried && !countered) {
            A.sure = false;
            Broken("sure_deals", why);
        }
    }
    if (!A.happy && !A.sure) err = "nothing could be attached";
    return A.happy || A.sure;
}

bool Supported(const std::string& id) {
    if (id == "tp_customer" || id == "tp_deal") return can && CanTeleport();
    if (id == "satisfy_customers") return A.happy;
    if (id == "sure_deals") return A.sure;
    return false;
}

void Tick(const Ctx& c) {
    bool live = c.inWorld && c.player && c.cheats && !c.stopping;
    happyOn = live && A.happy && c.s.On("satisfy_customers");
    sureOn = live && A.sure && c.s.On("sure_deals");
    if (!can) return;
    if (!c.inWorld || !c.player || c.stopping) {
        if (nextScan != 0) {
            std::lock_guard<std::mutex> g(lk);
            known.clear();
        }
        names.clear();
        nextScan = nextFlush = 0;
        ClearList();
        return;
    }
    RetryList();
    Scan(c.now);
}

void Release(const Ctx&) {
    happyOn = false;
    sureOn = false;
    {
        std::lock_guard<std::mutex> g(lk);
        known.clear();
    }
    names.clear();
    nextScan = nextFlush = 0;
    ClearList();
}

void Wire(core::Model& m, std::mutex&) {
    if (can) {
        m.lists.erase(std::remove_if(m.lists.begin(), m.lists.end(), [](const core::ListPage& l) { return l.page == kPage; }), m.lists.end());
        core::ListPage lp;
        lp.page = kPage;
        lp.action = "Teleport";
        lp.icon = ICON_NAVIGATION;
        lp.rowIcon = ICON_USERS;
        lp.empty = "Your customers show up here once you are in a save";
        lp.categories.assign(std::begin(kListCats), std::end(kListCats));
        lp.run = [](const core::Item& it, int) {
            if (!InWorldNow()) {
                Note("Load a save first");
                return;
            }
            std::string key = it.id, name = it.name;
            AskTeleport(name, [key, name] {
                if (!Queue("tp_customer", [key, name](const Ctx& c) { Go(c, key, name); })) Note("Too much at once, try again in a moment");
            });
        };
        m.lists.push_back(std::move(lp));
    }
    core::Feature* f = m.find("tp_deal");
    if (!f || !f->available) return;
    f->apply = [](core::Feature& row) {
        if (!InWorldNow()) {
            row.result = "Load a save first";
            return;
        }
        std::string why, name = NextDeal(why);
        if (name.empty()) {
            row.result = why;
            return;
        }
        AskTeleport(name, [name] {
            if (!Queue("tp_customer", [name](const Ctx& c) { Go(c, std::string(), name); })) Note("Too much at once, try again in a moment");
        });
        row.result = AskFirstOn() ? "Confirm to teleport" : "Teleporting to " + name;
    };
}

}

const Group& CustomerGroup() {
    static Group g{"Customers", &Resolve, &Supported, &Tick, nullptr, &Release, &Wire, &Start};
    return g;
}

}
