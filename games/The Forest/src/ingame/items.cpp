#include "ingame/groups.h"
#include <algorithm>
#include <atomic>
#include <cctype>
#include <tuple>
#include <cmath>
#include <deque>
#include <unordered_map>
#include <unordered_set>
#include "ui/icons.h"

namespace tfitems {

namespace {

using tf::Ctx;
using tf::Object;
using un::Vec3;

un::Fn dbItems("TheForest.Items.ItemDatabase", "get_Items", 0);
un::Fd dbInstance("TheForest.Items.ItemDatabase", "_instance");
un::Fd itId("TheForest.Items.Item", "_id");
un::Fd itType("TheForest.Items.Item", "_type");
un::Fd itName("TheForest.Items.Item", "_name");
un::Fd itMax("TheForest.Items.Item", "_maxAmount");
un::Fd itPickup("TheForest.Items.Item", "_pickupPrefab");
un::Fd itPickupMp("TheForest.Items.Item", "_pickupPrefabMP");

un::Fn invAdd("TheForest.Items.Inventory.PlayerInventory", "AddItem",
              {"System.Int32", "System.Int32", "System.Boolean", "System.Boolean", "TheForest.Items.Inventory.ItemProperties"});
un::Fn invViews("TheForest.Items.Inventory.PlayerInventory", "get_InventoryItemViewsCache", 0);
un::Fn invWoosh("TheForest.Items.Inventory.PlayerInventory", "set_SkipNextAddItemWoosh", 1);
un::Fn invWeight("TheForest.Items.Inventory.PlayerInventory", "RefreshCurrentWeight", 0);
un::Fd rdInstance("TheForest.Items.Craft.ReceipeDatabase", "_instance");
un::Fd rdList("TheForest.Items.Craft.ReceipeDatabase", "_receipes");
un::Fd rcType("TheForest.Items.Craft.Receipe", "_type");
un::Fd rcHidden("TheForest.Items.Craft.Receipe", "_hidden");
un::Fd rcProduct("TheForest.Items.Craft.Receipe", "_productItemID");
un::Fd rcAmount("TheForest.Items.Craft.Receipe", "_productItemAmount");
un::Fd rrMin("TheForest.Utils.RandomRange", "_min");
un::Fn spawnItem("TheForest.Items.Utils.ItemUtils", "SpawnItem", {"System.Int32", "UnityEngine.Vector3", "UnityEngine.Quaternion", "System.Boolean"});
un::Fn invView("TheForest.Items.Inventory.PlayerInventory", "get_CurrentView", 0);
un::Fn invAmount("TheForest.Items.Inventory.PlayerInventory", "AmountOfNF", {"System.Int32", "System.Boolean"});
un::Fn invRemove("TheForest.Items.Inventory.PlayerInventory", "RemoveItemNF", {"System.Int32", "System.Int32", "System.Boolean", "System.Boolean"});
un::Fd cdInstance("TheForest.Player.Clothing.ClothingItemDatabase", "_instance");
un::Fn cdItems("TheForest.Player.Clothing.ClothingItemDatabase", "get_Items", 0);
un::Fn cdById("TheForest.Player.Clothing.ClothingItemDatabase", "ClothingItemById", {"System.Int32"});
un::Fn cdCombine("TheForest.Player.Clothing.ClothingItemDatabase", "CombineClothingItemWithOutfit", 2);
un::Fd ciId("TheForest.Player.Clothing.ClothingItem", "_id");
un::Fd ciDisplay("TheForest.Player.Clothing.ClothingItem", "_displayType");
un::Fd ciName("TheForest.Player.Clothing.ClothingItem", "_name");
un::Fd ciDisplayName("TheForest.Player.Clothing.ClothingItem", "_displayName");
un::Fd lpClothing("TheForest.Utils.LocalPlayer", "Clothing");
un::Fd pcWorn("TheForest.Player.Clothing.PlayerClothing", "_wornClothingItems");
un::Fn pcAdd("TheForest.Player.Clothing.PlayerClothing", "AddClothingOutfit", 2);
un::Fn pcRefresh("TheForest.Player.Clothing.PlayerClothing", "RefreshVisibleClothing", 0);
un::Fn psArms("PlayerStats", "CheckArmsStart", 0);
un::Fn resFindAll("UnityEngine.Resources", "FindObjectsOfTypeAll", {"System.Type"});
un::Fn objInstantiate("UnityEngine.Object", "Instantiate", {"UnityEngine.Object", "UnityEngine.Vector3", "UnityEngine.Quaternion"});
un::Fn physRay("UnityEngine.Physics", "Raycast",
               {"UnityEngine.Vector3", "UnityEngine.Vector3", "UnityEngine.RaycastHit&", "System.Single", "System.Int32",
                "UnityEngine.QueryTriggerInteraction"});
un::Fd gzDefs("GreebleZone", "GreebleDefinitions");
un::Fd gdPrefab("GreebleDefinition", "Prefab");
un::Fd ciInMp("CoopInstantiate", "InMP");
un::Fd ciPrefab("CoopInstantiate", "Prefab");
un::Fn beGetPrefabId("BoltEntity", "get_prefabId", 0);
un::Fn pdFind("Bolt.PrefabDatabase", "Find", {"Bolt.PrefabId"});
un::Fn boltInstantiate("BoltNetwork", "Instantiate", {"UnityEngine.GameObject", "UnityEngine.Vector3", "UnityEngine.Quaternion"});
un::Fn diCreate("DropItem", "Create", {"Bolt.GlobalTargets"});
un::Fn diPrefab("DropItem", "set_PrefabId", 1);
un::Fn diPos("DropItem", "set_Position", 1);
un::Fn diRot("DropItem", "set_Rotation", 1);
un::Fn diAvoid("DropItem", "set_AvoidImpacts", 1);
un::Fn evSend("Bolt.Event", "Send", 0);

const int kStory = 1024;
const int kNetPerMinute = 30;

struct Entry {
    int id = 0;
    std::string name, category;
    bool inventory = false;
    bool pickup = false;
    bool pickupMp = false;
    int max = 0;
};

enum class Where { Inventory, World, Craft, Remove, Wear, Prop };

struct Request {
    Where where = Where::Inventory;
    int id = 0;
    int amount = 1;
};

const char* const kRecipePage = "list_recipes";
const char* const kRemovePage = "list_remove";
const char* const kClothingPage = "list_clothing";
const char* const kPropsPage = "list_props";
const char* const kEveryone = "Warning: every player in the game sees this one, and it can stay in the host's world";
const char* const kOnlyYou = "Only you see this one. The other players don't";

struct Hit {
    Vec3 point, normal;
    int face = 0;
    float distance = 0;
    float uv[2] = {0, 0};
    void* collider = nullptr;
    char pad[16] = {};
};

core::Model* model = nullptr;
std::mutex qLock;
std::vector<Request> requests;
std::deque<Request> pendingSpawns;
std::vector<Entry> entries;
std::vector<core::Item> recipes;
std::unordered_map<int, int> perCraft;
bool listed = false;
bool recipesListed = false;
bool recipesPublished = false;
bool published = false;
int listTries = 0;
core::Session publishedFor = core::Session::Solo;
double nextSpawn = 0;
std::vector<core::Item> owned;
bool ownedDirty = false;
double nextOwned = 0;
std::vector<core::Item> clothes;
bool clothesListed = false;
bool clothesPublished = false;
int clothesTries = 0;
double nextClothes = 0;
int pendingWear = -1;
double nextWear = 0;
std::vector<un::Hold> propPrefabs;
std::vector<un::Hold> propNet;
std::vector<int> propNetId;
std::vector<bool> propLocalOk;
std::vector<core::Item> props;
bool propsListed = false;
int propsRev = 0;
int propsShownRev = -1;
core::Session propsFor = core::Session::Solo;
core::Session classFor = core::Session::Solo;
std::deque<double> netTimes;
int propTries = 0;
double nextPropTry = 0;
std::deque<int> pendingProps;
std::deque<std::tuple<int, int, bool>> pendingAll;
int allAdded = 0, allFailed = 0;
double nextProp = 0;
std::atomic<bool> hud{false};

std::string Pretty(const std::string& raw) {
    std::string out;
    for (size_t i = 0; i < raw.size(); ++i) {
        char ch = raw[i];
        if (ch == '_') ch = ' ';
        bool upper = std::isupper((unsigned char)ch) != 0;
        bool prevLower = i > 0 && (std::islower((unsigned char)raw[i - 1]) || std::isdigit((unsigned char)raw[i - 1]));
        if (upper && prevLower && !out.empty() && out.back() != ' ') out += ' ';
        if (ch == ' ' && !out.empty() && out.back() == ' ') continue;
        out += ch;
    }
    while (!out.empty() && out.back() == ' ') out.pop_back();
    if (!out.empty()) out[0] = (char)std::toupper((unsigned char)out[0]);
    return out;
}

std::string Category(int type) {
    if (type & 16384) return "Armor";
    if (type & (4096 | 512)) return "Weapons";
    if (type & (32 | 64)) return "Ammo";
    if (type & 8) return "Food";
    if (type & 256) return "Plants";
    if (type & 4) return "Materials";
    if (type & (1 | 2 | 8192)) return "Tools";
    return "Other";
}

bool HasKey(Object* dict, int key) {
    if (!dict) return false;
    static mono::Method* contains = nullptr;
    static mono::Class* seen = nullptr;
    mono::Class* c = mono::ClassOf(dict);
    if (c != seen) {
        seen = c;
        contains = c ? mono::FindMethod(c, "ContainsKey", 1) : nullptr;
    }
    if (!contains) return true;
    void* args[1] = {&key};
    bool ok = false;
    Object* r = mono::Invoke(contains, dict, args, &ok);
    return ok && mono::Result<uint8_t>(r, 0) != 0;
}

bool BuildList(const tf::World& w) {
    if (!dbInstance.ok() || !un::Alive(dbInstance.Static())) return false;
    Object* arr = dbItems.ok() ? dbItems.Call(nullptr) : nullptr;
    size_t n = mono::Length(arr);
    if (!arr || n == 0) return false;
    Object* views = w.inventory && invViews.ok() ? invViews.Call(w.inventory) : nullptr;
    std::vector<Entry> out;
    std::unordered_map<std::string, int> seen;
    for (size_t i = 0; i < n && i < 4096; ++i) {
        Object* it = mono::At(arr, i);
        if (!it) continue;
        Entry e;
        e.id = itId.Get<int>(it, 0);
        int type = itType.Get<int>(it, 0);
        std::string raw = mono::Str(itName.Ref(it));
        if (e.id <= 0 || raw.empty() || (type & kStory)) continue;
        e.name = Pretty(raw);
        e.category = Category(type);
        e.max = itMax.Get<int>(it, -1);
        e.inventory = e.max >= 0 && (!views || HasKey(views, e.id));
        e.pickup = un::Alive(itPickup.Ref(it));
        e.pickupMp = un::Alive(itPickupMp.Ref(it));
        if (!e.inventory && !e.pickup && !e.pickupMp) continue;
        int& count = seen[e.name];
        if (++count > 1) e.name += " (" + std::to_string(count) + ")";
        out.push_back(std::move(e));
    }
    std::sort(out.begin(), out.end(), [](const Entry& a, const Entry& b) { return a.name < b.name; });
    entries = std::move(out);
    LOG("items listed: %d", (int)entries.size());
    return !entries.empty();
}

bool BuildRecipes() {
    Object* db = rdInstance.Static();
    if (!un::Alive(db)) return false;
    Object* arr = rdList.Ref(db);
    size_t n = mono::Length(arr);
    if (!arr || n == 0) return false;
    std::unordered_map<int, const Entry*> byId;
    for (const Entry& e : entries) byId[e.id] = &e;
    std::vector<core::Item> out;
    std::unordered_set<int> seen;
    for (size_t i = 0; i < n && i < 4096; ++i) {
        Object* r = mono::At(arr, i);
        if (!r || rcType.Get<int>(r, -1) != 0 || rcHidden.Get<uint8_t>(r, 0) != 0) continue;
        int product = rcProduct.Get<int>(r, 0);
        auto it = byId.find(product);
        if (it == byId.end() || !it->second->inventory || !seen.insert(product).second) continue;
        Object* range = rcAmount.Ref(r);
        perCraft[product] = std::clamp(range ? rrMin.Get<int>(range, 1) : 1, 1, 100);
        core::Item item;
        item.id = std::to_string(product);
        item.name = it->second->name;
        item.category = it->second->category;
        out.push_back(std::move(item));
    }
    std::sort(out.begin(), out.end(), [](const core::Item& a, const core::Item& b) { return a.name < b.name; });
    recipes = std::move(out);
    LOG("recipes listed: %d", (int)recipes.size());
    return !recipes.empty();
}

const std::vector<std::string> kCategories = {"Weapons", "Ammo", "Armor", "Tools", "Materials", "Food", "Plants", "Other"};

void Fill(core::Model& m, core::Session s) {
    bool mp = s != core::Session::Solo;
    m.items.clear();
    m.worldItems.clear();
    for (const Entry& e : entries) {
        core::Item it;
        it.id = std::to_string(e.id);
        it.name = e.name;
        it.category = e.category;
        if (e.inventory) m.items.push_back(it);
        if (mp ? e.pickupMp : e.pickup) m.worldItems.push_back(it);
    }
    m.categories = kCategories;
    m.worldCategories = kCategories;
}

void Push(const Request& r) {
    std::lock_guard<std::mutex> g(qLock);
    if (requests.size() < 64) requests.push_back(r);
}

int ToId(const core::Item& it) {
    try {
        size_t skip = !it.id.empty() && std::isalpha((unsigned char)it.id[0]) ? 1 : 0;
        return std::stoi(it.id.substr(skip));
    } catch (...) {
        return 0;
    }
}

int AmountOf(Object* inv, int id) {
    if (!inv || !invAmount.ok()) return 0;
    uint8_t no = 0;
    return invAmount.Val<int>(inv, {&id, &no}, 0);
}

bool AddToInventory(Object* inv, int id, int amount) {
    if (!inv || !invAdd.ok()) return false;
    uint8_t yes = 1;
    if (invWoosh.ok()) invWoosh.Call(inv, {&yes});
    void* props = nullptr;
    int before = AmountOf(inv, id);
    bool ok = false;
    invAdd.Call(inv, {&id, &amount, &yes, &yes, props}, &ok);
    return ok && AmountOf(inv, id) > before;
}

void RefreshWeight(Object* inv) {
    if (inv && invWeight.ok()) invWeight.Call(inv);
}

bool RemoveFrom(Object* inv, int id, int amount) {
    if (!inv || !invRemove.ok() || amount <= 0) return false;
    uint8_t yes = 1;
    return invRemove.Bool(inv, {&id, &amount, &yes, &yes});
}

void RefreshOwned(Object* inv) {
    std::vector<core::Item> out;
    if (inv) {
        for (const Entry& e : entries) {
            if (!e.inventory) continue;
            int have = AmountOf(inv, e.id);
            if (have <= 0) continue;
            core::Item it;
            it.id = std::to_string(e.id);
            it.name = e.name;
            it.category = e.category;
            it.desc = "You have " + std::to_string(have);
            out.push_back(std::move(it));
        }
    }
    bool same = out.size() == owned.size();
    for (size_t i = 0; same && i < out.size(); ++i) same = out[i].id == owned[i].id && out[i].desc == owned[i].desc;
    if (same) return;
    owned = std::move(out);
    ownedDirty = true;
}

int ClearInventory(Object* inv) {
    int kinds = 0;
    for (const Entry& e : entries) {
        if (!e.inventory) continue;
        int have = AmountOf(inv, e.id);
        if (have > 0 && RemoveFrom(inv, e.id, have)) ++kinds;
    }
    return kinds;
}

std::string ClothingCategory(int display) {
    if (display & 64) return "Hats";
    if (display & 32) return "Pants";
    if (display & 128) return "Full body";
    return "Tops";
}

bool BuildClothes() {
    if (!cdItems.ok() || !un::Alive(cdInstance.Static())) return false;
    Object* arr = cdItems.Call(nullptr);
    size_t n = mono::Length(arr);
    if (!arr || n == 0) return false;
    std::vector<core::Item> out;
    std::unordered_map<std::string, int> seen;
    for (size_t i = 0; i < n && i < 1024; ++i) {
        Object* it = mono::At(arr, i);
        if (!it) continue;
        int id = ciId.Get<int>(it, -1);
        if (id < 0) continue;
        std::string name = mono::Str(ciDisplayName.Ref(it));
        if (name.empty()) name = Pretty(mono::Str(ciName.Ref(it)));
        if (name.empty()) continue;
        int& count = seen[name];
        if (++count > 1) name += " (" + std::to_string(count) + ")";
        core::Item item;
        item.id = "c" + std::to_string(id);
        item.name = name;
        item.category = ClothingCategory(ciDisplay.Get<int>(it, 0));
        out.push_back(std::move(item));
    }
    std::sort(out.begin(), out.end(), [](const core::Item& a, const core::Item& b) { return a.name < b.name; });
    clothes = std::move(out);
    LOG("clothes listed: %d", (int)clothes.size());
    return !clothes.empty();
}

bool Wear(const tf::World& w, int id) {
    Object* pc = lpClothing.Static();
    if (!un::Alive(pc) || !pcWorn.ok() || !pcAdd.ok() || !cdCombine.ok()) return false;
    Object* item = cdById.Call(nullptr, {&id});
    if (!item) return false;
    mono::Class* lc = mono::FieldClass(pcWorn.f);
    mono::Method* ctor = lc ? mono::FindMethod(lc, ".ctor", 0) : nullptr;
    mono::Method* count = lc ? mono::FindMethod(lc, "get_Count", 0) : nullptr;
    mono::Method* at = lc ? mono::FindMethod(lc, "get_Item", 1) : nullptr;
    if (!ctor || !count || !at) return false;
    Object* list = mono::New(lc);
    bool ok = false;
    if (list) mono::Invoke(ctor, list, nullptr, &ok);
    if (!ok || !cdCombine.Bool(nullptr, {list, item})) return false;
    Object* worn = pcWorn.Ref(pc);
    if (worn) {
        Object* r = mono::Invoke(count, worn, nullptr, &ok);
        int n = ok ? std::clamp(mono::Result<int>(r, 0), 0, 32) : 0;
        for (int i = 0; i < n; ++i) {
            void* a1[1] = {&i};
            Object* v = mono::Invoke(at, worn, a1, &ok);
            if (!ok) break;
            int cid = mono::Result<int>(v, -1);
            if (cid == id) return true;
            if (cid < 0) continue;
            Object* other = cdById.Call(nullptr, {&cid});
            if (other) cdCombine.Call(nullptr, {list, other});
        }
    }
    uint8_t yes = 1;
    if (!pcAdd.Bool(pc, {list, &yes})) return false;
    if (pcRefresh.ok()) pcRefresh.Call(pc);
    if (w.stats && psArms.ok()) psArms.Call(w.stats);
    return true;
}

bool BuildProps() {
    un::Class* zc = un::Cls("GreebleZone");
    Object* type = zc ? un::TypeOf(zc) : nullptr;
    Object* arr = type && resFindAll.ok() ? resFindAll.Call(nullptr, {type}) : nullptr;
    if (!arr) return false;
    std::vector<std::pair<std::string, Object*>> found;
    std::unordered_set<int> seenIds;
    std::unordered_map<std::string, int> seenNames;
    size_t n = mono::Length(arr);
    for (size_t i = 0; i < n && i < 40000 && found.size() < 300; ++i) {
        Object* zone = mono::At(arr, i);
        if (!zone) continue;
        Object* defs = gzDefs.Ref(zone);
        size_t dn = mono::Length(defs);
        for (size_t d = 0; defs && d < dn && d < 64; ++d) {
            Object* def = mono::At(defs, d);
            Object* prefab = def ? gdPrefab.Ref(def) : nullptr;
            if (!un::Alive(prefab) || !seenIds.insert(un::InstanceId(prefab)).second) continue;
            std::string name = Pretty(un::Name(prefab));
            if (name.empty()) continue;
            int& count = seenNames[name];
            if (++count > 1) name += " (" + std::to_string(count) + ")";
            found.push_back({name, prefab});
        }
    }
    std::sort(found.begin(), found.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
    propPrefabs.clear();
    props.clear();
    for (auto& f : found) {
        un::Hold h;
        h.set(f.second);
        core::Item item;
        item.id = "p" + std::to_string(propPrefabs.size());
        item.name = f.first;
        props.push_back(std::move(item));
        propPrefabs.push_back(std::move(h));
    }
    propNet.clear();
    propNetId.clear();
    propLocalOk.clear();
    LOG("props listed: %d", (int)props.size());
    return !props.empty();
}

Object* NetPrefab(Object* prefab, int& id) {
    id = -1;
    un::Class* beCls = un::Cls("BoltEntity");
    if (!beCls || !beGetPrefabId.ok() || !pdFind.ok() || !un::Alive(prefab)) return nullptr;
    Object* net = un::GetComponent(prefab, beCls) ? prefab : nullptr;
    un::Class* ciCls = net ? nullptr : un::Cls("CoopInstantiate");
    if (ciCls)
        for (Object* ci : un::ComponentsInChildren(prefab, ciCls, true)) {
            Object* p = ciInMp.Get<uint8_t>(ci, 0) ? ciPrefab.Ref(ci) : nullptr;
            if (un::Alive(p) && un::GetComponent(p, beCls)) {
                net = p;
                break;
            }
        }
    if (!net) return nullptr;
    int pid = beGetPrefabId.Val<int>(un::GetComponent(net, beCls), {}, -1);
    if (pid < 0) return nullptr;
    bool ok = false;
    Object* back = pdFind.Call(nullptr, {&pid}, &ok);
    if (!ok || !un::Alive(back) || un::InstanceId(back) != un::InstanceId(net)) return nullptr;
    id = pid;
    return net;
}

void ClassifyProps() {
    propNet.clear();
    propNetId.clear();
    propLocalOk.clear();
    un::Class* ciCls = un::Cls("CoopInstantiate");
    int shared = 0, hidden = 0;
    for (const un::Hold& h : propPrefabs) {
        int id = -1;
        Object* net = NetPrefab(h.get(), id);
        un::Hold keep;
        keep.set(net);
        propNet.push_back(std::move(keep));
        propNetId.push_back(net ? id : -1);
        bool spawner = !net && ciCls && un::Alive(h.get()) && !un::ComponentsInChildren(h.get(), ciCls, true).empty();
        propLocalOk.push_back(!spawner);
        if (net) ++shared;
        if (spawner) ++hidden;
    }
    LOG("props in co-op: %d of %d show for every player, %d left out", shared, (int)propPrefabs.size(), hidden);
}

bool LocalOk(int index) { return index < 0 || index >= (int)propLocalOk.size() || propLocalOk[(size_t)index]; }

bool Shared(int index) { return index >= 0 && index < (int)propNetId.size() && propNetId[(size_t)index] >= 0; }

void PropSpot(const tf::World& w, int slot, Vec3& pos, un::Quat& rot) {
    Vec3 fwd = w.camForward;
    fwd.y = 0;
    fwd = un::Norm(fwd);
    if (un::Len(fwd) < 0.5f) fwd = {0, 0, 1};
    Vec3 right = un::Norm(un::Cross({0, 1, 0}, fwd));
    pos = un::Add(un::Add(w.pos, un::Mul(fwd, 3.0f)), un::Mul(right, (float)((slot % 5) - 2) * 1.2f));
    Vec3 from = {pos.x, pos.y + 3.0f, pos.z};
    Vec3 down = {0, -1, 0};
    Hit hit;
    float dist = 12.0f;
    int mask = ~(1 << 2);
    int ignoreTriggers = 1;
    if (physRay.ok() && physRay.Bool(nullptr, {&from, &down, &hit, &dist, &mask, &ignoreTriggers}) && un::Finite(hit.point))
        pos = hit.point;
    else
        pos.y -= 1.0f;
    rot = un::LookRotation(fwd, {0, 1, 0});
}

void SpawnProp(const tf::World& w, int index, int slot) {
    if (index < 0 || index >= (int)propPrefabs.size() || !objInstantiate.ok()) return;
    Object* prefab = propPrefabs[(size_t)index].get();
    if (!un::Alive(prefab)) return;
    Vec3 pos;
    un::Quat rot;
    PropSpot(w, slot, pos, rot);
    objInstantiate.Call(nullptr, {prefab, &pos, &rot});
}

bool SpawnSharedProp(const tf::World& w, int index, int slot) {
    if (!Shared(index)) return false;
    Object* net = propNet[(size_t)index].get();
    int pid = propNetId[(size_t)index];
    if (!un::Alive(net)) return false;
    Vec3 pos;
    un::Quat rot;
    PropSpot(w, slot, pos, rot);
    bool ok = false;
    if (w.session == core::Session::Host) {
        if (!boltInstantiate.ok()) return false;
        Object* made = boltInstantiate.Call(nullptr, {net, &pos, &rot}, &ok);
        return ok && made;
    }
    if (!diCreate.ok() || !diPrefab.ok() || !diPos.ok() || !diRot.ok() || !evSend.ok()) return false;
    uint8_t onlyServer = 6;
    Object* ev = diCreate.Call(nullptr, {&onlyServer});
    if (!ev) return false;
    uint8_t no = 0;
    diPrefab.Call(ev, {&pid});
    diPos.Call(ev, {&pos});
    diRot.Call(ev, {&rot});
    if (diAvoid.ok()) diAvoid.Call(ev, {&no});
    evSend.Call(ev, {}, &ok);
    return ok;
}

void SpawnOne(const tf::World& w, int id, int index) {
    if (!spawnItem.ok()) return;
    Vec3 fwd = w.camForward;
    fwd.y = 0;
    fwd = un::Norm(fwd);
    if (un::Len(fwd) < 0.5f) fwd = {0, 0, 1};
    Vec3 right = un::Norm(un::Cross({0, 1, 0}, fwd));
    float side = (float)((index % 5) - 2) * 0.45f;
    Vec3 pos = un::Add(un::Add(w.pos, un::Mul(fwd, 2.0f)), un::Mul(right, side));
    pos.y += 0.6f + (float)(index / 5) * 0.4f;
    un::Quat rot;
    uint8_t avoid = 1;
    spawnItem.Call(nullptr, {&id, &pos, &rot, &avoid});
}

}

bool Resolve() { return dbItems.ok() && itId.ok() && invAdd.ok(); }

bool Supported(const std::string& id) {
    static const std::unordered_set<std::string> ids = {"add_items",       "spawner",  "free_crafting",  "remove_items",     "clear_inventory",
                                                        "clothing",        "spawn_props", "crosshair",   "crosshair_size",   "crosshair_opacity",
                                                        "add_all_items"};
    return ids.count(id) != 0;
}

bool HostOnly(const std::string&) { return false; }

bool SoloOnly(const std::string&) { return false; }

bool HudShown() { return hud.load(); }

bool GameFlag(const std::string&) { return false; }

void Tick(const Ctx& c) {
    std::vector<Request> todo;
    {
        std::lock_guard<std::mutex> g(qLock);
        todo.swap(requests);
    }
    if (!c.ready() || c.w->dead) {
        hud = false;
        pendingSpawns.clear();
        pendingProps.clear();
        pendingAll.clear();
        pendingWear = -1;
        if (!owned.empty()) {
            owned.clear();
            ownedDirty = true;
        }
        if (!todo.empty()) c.Note("Load a save first");
        return;
    }
    hud = !(c.w->inventory && invView.ok() && invView.Val<int>(c.w->inventory, {}, 2) != 2);
    if (!listed && ++listTries % 30 == 1) listed = BuildList(*c.w);
    if (listed && !recipesListed && listTries % 30 == 1) recipesListed = BuildRecipes();
    if (!clothesListed && clothesTries < 20 && c.now >= nextClothes) {
        ++clothesTries;
        nextClothes = c.now + 1.0;
        clothesListed = BuildClothes();
    }
    bool solo = c.w->session == core::Session::Solo;
    if (propsListed && c.menuOpen && !propPrefabs.empty() && !un::Alive(propPrefabs[0].get())) {
        propsListed = false;
        propTries = 0;
        nextPropTry = 0;
    }
    bool propAsked = false;
    for (const Request& r : todo) propAsked = propAsked || r.where == Where::Prop;
    if (c.menuOpen && !propsListed && propTries < 3 && c.now >= nextPropTry) {
        ++propTries;
        nextPropTry = c.now + 5.0;
        propsListed = BuildProps();
        if (propsListed) {
            ++propsRev;
            classFor = core::Session::Solo;
        }
    }
    if ((c.menuOpen || propAsked) && propsListed && !solo && classFor != c.w->session) {
        ClassifyProps();
        classFor = c.w->session;
        ++propsRev;
    }
    if (c.menuOpen && listed && c.now >= nextOwned) {
        nextOwned = c.now + 1.0;
        RefreshOwned(c.w->inventory);
    }
    for (const Request& r : todo) {
        if (r.where == Where::Inventory) {
            int amount = std::clamp(r.amount, 1, 500);
            if (!AddToInventory(c.w->inventory, r.id, amount)) c.Note("You already have the most of that you can carry");
            RefreshWeight(c.w->inventory);
        } else if (r.where == Where::Craft) {
            auto it = perCraft.find(r.id);
            int amount = std::clamp(r.amount, 1, 50) * (it == perCraft.end() ? 1 : it->second);
            if (!AddToInventory(c.w->inventory, r.id, amount)) c.Note("You already have the most of that you can carry");
            RefreshWeight(c.w->inventory);
        } else if (r.where == Where::Remove) {
            int have = AmountOf(c.w->inventory, r.id);
            if (have <= 0)
                c.Note("You don't have that anymore");
            else if (!RemoveFrom(c.w->inventory, r.id, std::min(have, std::clamp(r.amount, 1, 1000))))
                c.Note("That item can't be removed right now");
            nextOwned = 0;
        } else if (r.where == Where::Wear) {
            pendingWear = r.id;
        } else if (r.where == Where::Prop) {
            for (int i = 0; i < std::clamp(r.amount, 1, 10) && pendingProps.size() < 30; ++i) pendingProps.push_back(r.id);
        } else {
            for (int i = 0; i < std::clamp(r.amount, 1, 50) && pendingSpawns.size() < 200; ++i) pendingSpawns.push_back({Where::World, r.id, i});
        }
    }
    if (pendingWear >= 0 && c.now >= nextWear) {
        int id = pendingWear;
        pendingWear = -1;
        nextWear = c.now + 0.5;
        if (!Wear(*c.w, id)) c.Note("Those clothes can't be worn right now");
    }
    if (!pendingProps.empty() && c.now >= nextProp) {
        static int slot = 0;
        int index = pendingProps.front();
        pendingProps.pop_front();
        if (!solo && Shared(index)) {
            nextProp = c.now + 0.25;
            while (!netTimes.empty() && c.now - netTimes.front() > 60.0) netTimes.pop_front();
            if ((int)netTimes.size() >= kNetPerMinute) {
                pendingProps.clear();
                c.Note("In co-op you can spawn 30 props a minute that everyone sees. Wait a moment");
            } else {
                netTimes.push_back(c.now);
                if (!SpawnSharedProp(*c.w, index, slot++)) {
                    pendingProps.clear();
                    c.Note("That prop can't be spawned right now");
                }
            }
        } else if (!solo && !LocalOk(index)) {
            c.Note("That prop can't be spawned in co-op");
        } else {
            nextProp = c.now + 0.1;
            SpawnProp(*c.w, index, slot++);
        }
    }
    if (!pendingAll.empty()) {
        for (int i = 0; i < 6 && !pendingAll.empty(); ++i) {
            auto [id, amount, counted] = pendingAll.front();
            pendingAll.pop_front();
            if (AddToInventory(c.w->inventory, id, amount)) ++allAdded;
            else if (counted) ++allFailed;
        }
        if (pendingAll.empty()) {
            nextOwned = 0;
            std::string msg = "Added " + std::to_string(allAdded) + " items";
            if (allFailed > 0) msg += ", " + std::to_string(allFailed) + " were already full";
            RefreshWeight(c.w->inventory);
            c.Note(msg);
        }
    }
    if (!pendingSpawns.empty() && c.now >= nextSpawn) {
        bool mp = c.w->session != core::Session::Solo;
        nextSpawn = c.now + (mp ? 0.05 : 0.0);
        for (int i = 0; i < (mp ? 1 : 8) && !pendingSpawns.empty(); ++i) {
            Request r = pendingSpawns.front();
            pendingSpawns.pop_front();
            SpawnOne(*c.w, r.id, r.amount);
        }
    }
}

void Release(const Ctx& c) {
    (void)c;
    hud = false;
    pendingSpawns.clear();
    pendingProps.clear();
    pendingAll.clear();
    pendingWear = -1;
}

void Action(const std::string& id, const Ctx& c) {
    if (id != "clear_inventory" && id != "add_all_items") return;
    if (!c.ready() || c.w->dead || !listed) {
        c.Note("Load a save first");
        return;
    }
    if (id == "add_all_items") {
        if (!pendingAll.empty()) {
            c.Note("Still adding items");
            return;
        }
        allAdded = allFailed = 0;
        for (const Entry& e : entries)
            if (e.inventory) pendingAll.push_back({e.id, e.max > 0 ? 100000 : 100, e.max > 0});
        if (pendingAll.empty()) c.Note("No items found");
        return;
    }
    int kinds = ClearInventory(c.w->inventory);
    nextOwned = 0;
    RefreshWeight(c.w->inventory);
    std::string msg = kinds > 0 ? "Removed " + std::to_string(kinds) + " kinds of items" : "Your inventory is already empty";
    if (c.on("item_hack")) {
        tf::TurnOff("item_hack");
        msg += ". Item hack is now off, so you see your real inventory";
    }
    c.Note(msg);
}

void Wire(core::Model& m, std::mutex& lock) {
    (void)lock;
    model = &m;
    m.categories = kCategories;
    m.worldCategories = kCategories;
    m.spawn = [](const core::Item& it, int amount) {
        int id = ToId(it);
        if (id > 0) Push({Where::Inventory, id, amount});
    };
    m.spawnWorld = [](const core::Item& it, int amount) {
        int id = ToId(it);
        if (id > 0) Push({Where::World, id, amount});
    };
    m.lists.erase(std::remove_if(m.lists.begin(), m.lists.end(), [](const core::ListPage& l) { return l.page == kRecipePage; }), m.lists.end());
    core::ListPage lp;
    lp.page = kRecipePage;
    lp.action = "Craft";
    lp.icon = ICON_HAMMER;
    lp.rowIcon = ICON_HAMMER;
    lp.empty = "Load a save to see what you can craft";
    lp.maxAmount = 10;
    lp.categories = kCategories;
    lp.run = [](const core::Item& it, int amount) {
        int id = ToId(it);
        if (id > 0) Push({Where::Craft, id, amount});
    };
    m.lists.push_back(std::move(lp));
    for (const char* page : {kRemovePage, kClothingPage, kPropsPage})
        m.lists.erase(std::remove_if(m.lists.begin(), m.lists.end(), [page](const core::ListPage& l) { return l.page == page; }), m.lists.end());
    core::ListPage rm;
    rm.page = kRemovePage;
    rm.action = "Remove";
    rm.icon = ICON_TRASH_2;
    rm.rowIcon = ICON_TRASH_2;
    rm.empty = "Your inventory is empty";
    rm.maxAmount = 100;
    rm.categories = kCategories;
    rm.run = [](const core::Item& it, int amount) {
        int id = ToId(it);
        if (id > 0) Push({Where::Remove, id, amount});
    };
    m.lists.push_back(std::move(rm));
    core::ListPage cl;
    cl.page = kClothingPage;
    cl.action = "Wear";
    cl.icon = ICON_SHIRT;
    cl.rowIcon = ICON_SHIRT;
    cl.empty = "Load a save to see the clothes";
    cl.categories = {"Hats", "Tops", "Pants", "Full body"};
    cl.run = [](const core::Item& it, int) {
        int id = ToId(it);
        if (id >= 0 && it.id != "") Push({Where::Wear, id, 1});
    };
    m.lists.push_back(std::move(cl));
    core::ListPage pr;
    pr.page = kPropsPage;
    pr.action = "Spawn";
    pr.icon = ICON_BOX;
    pr.rowIcon = ICON_BOX;
    pr.empty = "Load a save to see the props";
    pr.maxAmount = 10;
    pr.run = [](const core::Item& it, int amount) {
        int id = ToId(it);
        if (it.id != "") Push({Where::Prop, id, amount});
    };
    m.lists.push_back(std::move(pr));
}

void Publish(core::Model& m, const tf::World& w) {
    if (recipesListed && !recipesPublished) {
        for (core::ListPage& lp : m.lists)
            if (lp.page == kRecipePage) lp.items = recipes;
        recipesPublished = true;
    }
    if (clothesListed && !clothesPublished) {
        for (core::ListPage& lp : m.lists)
            if (lp.page == kClothingPage) lp.items = clothes;
        clothesPublished = true;
    }
    if (propsListed && (propsShownRev != propsRev || propsFor != w.session)) {
        bool coop = w.session != core::Session::Solo;
        for (core::ListPage& lp : m.lists) {
            if (lp.page != kPropsPage) continue;
            lp.items.clear();
            for (size_t i = 0; i < props.size(); ++i) {
                if (coop && !Shared((int)i) && !LocalOk((int)i)) continue;
                lp.items.push_back(props[i]);
                if (coop) lp.items.back().desc = Shared((int)i) ? kEveryone : kOnlyYou;
            }
        }
        propsShownRev = propsRev;
        propsFor = w.session;
    }
    if (ownedDirty) {
        for (core::ListPage& lp : m.lists)
            if (lp.page == kRemovePage) lp.items = owned;
        ownedDirty = false;
    }
    if (!listed) return;
    if (published && publishedFor == w.session) return;
    Fill(m, w.session);
    published = true;
    publishedFor = w.session;
}

int PropRevision() { return propsRev; }

std::vector<std::pair<std::string, Object*>> PropPictures() {
    std::vector<std::pair<std::string, Object*>> out;
    if (!propsListed) return out;
    size_t n = std::min(props.size(), propPrefabs.size());
    out.reserve(n);
    for (size_t i = 0; i < n; ++i) out.emplace_back(props[i].id, propPrefabs[i].get());
    return out;
}

}
