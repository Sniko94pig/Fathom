#include "ingame/groups.h"
#include <algorithm>
#include <cctype>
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
un::Fd rdInstance("TheForest.Items.Craft.ReceipeDatabase", "_instance");
un::Fd rdList("TheForest.Items.Craft.ReceipeDatabase", "_receipes");
un::Fd rcType("TheForest.Items.Craft.Receipe", "_type");
un::Fd rcHidden("TheForest.Items.Craft.Receipe", "_hidden");
un::Fd rcProduct("TheForest.Items.Craft.Receipe", "_productItemID");
un::Fd rcAmount("TheForest.Items.Craft.Receipe", "_productItemAmount");
un::Fd rrMin("TheForest.Utils.RandomRange", "_min");
un::Fn spawnItem("TheForest.Items.Utils.ItemUtils", "SpawnItem", {"System.Int32", "UnityEngine.Vector3", "UnityEngine.Quaternion", "System.Boolean"});

const int kStory = 1024;

struct Entry {
    int id = 0;
    std::string name, category;
    bool inventory = false;
    bool pickup = false;
    bool pickupMp = false;
};

enum class Where { Inventory, World, Craft };

struct Request {
    Where where = Where::Inventory;
    int id = 0;
    int amount = 1;
};

const char* const kRecipePage = "list_recipes";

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
        e.inventory = itMax.Get<int>(it, -1) >= 0 && (!views || HasKey(views, e.id));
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
        return std::stoi(it.id);
    } catch (...) {
        return 0;
    }
}

bool AddToInventory(Object* inv, int id, int amount) {
    if (!inv || !invAdd.ok()) return false;
    uint8_t yes = 1, no = 0;
    if (invWoosh.ok()) invWoosh.Call(inv, {&yes});
    void* props = nullptr;
    bool ok = false;
    Object* r = invAdd.Call(inv, {&id, &amount, &yes, &no, props}, &ok);
    return ok && mono::Result<uint8_t>(r, 0) != 0;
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

bool Supported(const std::string& id) { return id == "add_items" || id == "spawner" || id == "free_crafting"; }

bool HostOnly(const std::string&) { return false; }

bool SoloOnly(const std::string&) { return false; }

bool GameFlag(const std::string&) { return false; }

void Tick(const Ctx& c) {
    std::vector<Request> todo;
    {
        std::lock_guard<std::mutex> g(qLock);
        todo.swap(requests);
    }
    if (!c.ready() || c.w->dead) {
        pendingSpawns.clear();
        if (!todo.empty()) c.Note("Load a save first");
        return;
    }
    if (!listed && ++listTries % 30 == 1) listed = BuildList(*c.w);
    if (listed && !recipesListed && listTries % 30 == 1) recipesListed = BuildRecipes();
    for (const Request& r : todo) {
        if (r.where == Where::Inventory) {
            int amount = std::clamp(r.amount, 1, 500);
            if (!AddToInventory(c.w->inventory, r.id, amount)) c.Note("No room for that in your inventory");
        } else if (r.where == Where::Craft) {
            auto it = perCraft.find(r.id);
            int amount = std::clamp(r.amount, 1, 50) * (it == perCraft.end() ? 1 : it->second);
            if (!AddToInventory(c.w->inventory, r.id, amount)) c.Note("No room for that in your inventory");
        } else {
            for (int i = 0; i < std::clamp(r.amount, 1, 50) && pendingSpawns.size() < 200; ++i) pendingSpawns.push_back({Where::World, r.id, i});
        }
    }
    if (!pendingSpawns.empty() && c.now >= nextSpawn) {
        bool mp = c.w->session != core::Session::Solo;
        nextSpawn = c.now + (mp ? 0.1 : 0.05);
        for (int i = 0; i < (mp ? 1 : 3) && !pendingSpawns.empty(); ++i) {
            Request r = pendingSpawns.front();
            pendingSpawns.pop_front();
            SpawnOne(*c.w, r.id, r.amount);
        }
    }
}

void Release(const Ctx& c) {
    (void)c;
    pendingSpawns.clear();
}

void Action(const std::string& id, const Ctx& c) {
    (void)id;
    (void)c;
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
}

void Publish(core::Model& m, const tf::World& w) {
    if (recipesListed && !recipesPublished) {
        for (core::ListPage& lp : m.lists)
            if (lp.page == kRecipePage) lp.items = recipes;
        recipesPublished = true;
    }
    if (!listed) return;
    if (published && publishedFor == w.session) return;
    Fill(m, w.session);
    published = true;
    publishedFor = w.session;
}

}
