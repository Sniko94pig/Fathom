#include "ingame/groups.h"
#include <algorithm>
#include <deque>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace tfbuild {

namespace {

using tf::Ctx;
using tf::Object;
using un::Vec3;

un::Fd chCreative("Cheats", "Creative");
un::Fn treeButton("TheForest.Utils.Input", "GetButton", {"System.String"});
un::Hold treeFire;
double treeWatch = -1.0;
un::Fd csBuilt("TheForest.Buildings.Creation.Craft_Structure", "Built");
un::Fd csRequired("TheForest.Buildings.Creation.Craft_Structure", "_requiredIngredients");
un::Fd csInit("TheForest.Buildings.Creation.Craft_Structure", "_initialized");
un::Fn csPresent("TheForest.Buildings.Creation.Craft_Structure", "GetPresentIngredients", 0);
un::Fn csActual("TheForest.Buildings.Creation.Craft_Structure", "AddIngrendient_Actual", 3);
un::Fn csAdd("TheForest.Buildings.Creation.Craft_Structure", "AddIngredient", 1);
un::Fd riAmount("TheForest.Items.Craft.ReceipeIngredient", "_amount");
un::Fd tcTree("TreeCutChunk", "MyTree");
un::Fd tcDelay("TreeCutChunk", "Delay");
un::Fd thHealth("TreeHealth", "Health");
un::Fd thSpawned("TreeHealth", "SpawnedCutTree");
un::Fn thLod("TreeHealth", "get_LodEntity", 0);
un::Fn thDamage("TreeHealth", "DamageTree", 0);
un::Fn compParent("UnityEngine.Component", "GetComponentInParent", {"System.Type"});
un::Fn trParent("UnityEngine.Transform", "get_parent", 0);
un::Fn dtRaise("DamageTree", "Raise", {"Bolt.GlobalTargets"});
un::Fn dtEntity("DamageTree", "set_TreeEntity", 1);
un::Fn dtIndex("DamageTree", "set_DamageIndex", 1);
un::Fn dtDamage("DamageTree", "set_Damage", 1);
un::Fn evSend("Bolt.Event", "Send", 0);

tf::Flag creativeF;

struct Fill {
    un::Hold cs;
    std::vector<std::pair<int, int>> todo;
};
std::deque<Fill> fills;
int fillCalls = 0;
double nextGuestFill = 0;
const float kFillRange = 40.0f;

std::unordered_set<int> felled;
double nextTree = 0;

un::Class* Cls(const char* name) {
    static std::unordered_map<std::string, un::Class*> cache;
    auto it = cache.find(name);
    if (it != cache.end()) return it->second;
    un::Class* c = un::Cls(name);
    cache[name] = c;
    return c;
}

bool Ready(Object* cs) { return un::Alive(cs) && csInit.Get<uint8_t>(cs, 0) != 0 && un::Alive(csBuilt.Ref(cs)); }

void QueueFill(const Ctx& c) {
    un::Class* cls = Cls("TheForest.Buildings.Creation.Craft_Structure");
    if (!cls || !csPresent.ok() || !riAmount.ok()) {
        c.Note("Blueprints can't be filled in this version of the game");
        return;
    }
    fills.clear();
    int total = 0;
    for (Object* cs : un::FindAll(cls)) {
        if (fills.size() >= 300 || total >= 4000) break;
        if (!Ready(cs) || un::Dist(un::Position(cs), c.w->pos) > kFillRange) continue;
        Object* present = csPresent.Call(cs);
        std::vector<Object*> need = un::ListItems(csRequired.Ref(cs));
        size_t n = std::min(need.size(), (size_t)mono::Length(present));
        Fill f;
        for (size_t i = 0; i < n; ++i) {
            Object* p = mono::At(present, i);
            if (!need[i] || !p) continue;
            int miss = riAmount.Get<int>(need[i], 0) - riAmount.Get<int>(p, 0);
            if (miss <= 0) continue;
            miss = std::min(miss, 200);
            f.todo.push_back({(int)i, miss});
            total += miss;
        }
        if (f.todo.empty()) continue;
        f.cs.set(cs);
        fills.push_back(std::move(f));
    }
    if (fills.empty()) c.Note("No blueprints within 40 m");
    else if (c.guest()) c.Note(std::to_string(fills.size()) + " blueprints. As a guest this uses your own items unless Free building is on");
    else c.Note("Filling " + std::to_string(fills.size()) + (fills.size() == 1 ? " blueprint" : " blueprints"));
}

void WorkFill(const Ctx& c) {
    if (c.guest()) {
        if (c.now < nextGuestFill) return;
        nextGuestFill = c.now + 0.07;
    }
    int budget = c.guest() ? 1 : 10;
    while (budget > 0 && !fills.empty()) {
        Fill& f = fills.front();
        Object* cs = f.cs.get();
        if (!Ready(cs) || f.todo.empty()) {
            fills.pop_front();
            continue;
        }
        auto& [index, count] = f.todo.front();
        int i = index;
        if (c.guest()) {
            if (csAdd.ok()) csAdd.Call(cs, {&i});
        } else if (csActual.ok()) {
            uint8_t local = 1;
            csActual.Call(cs, {&i, &local, nullptr});
        }
        --budget;
        if (--count <= 0) f.todo.erase(f.todo.begin());
        if (++fillCalls > 20000) {
            fills.clear();
            fillCalls = 0;
        }
    }
    if (fills.empty()) fillCalls = 0;
}

Object* TreeOf(Object* chunk) {
    un::Class* th = Cls("TreeHealth");
    Object* type = th ? un::TypeOf(th) : nullptr;
    if (!type || !compParent.ok()) return nullptr;
    Object* r = compParent.Call(chunk, {type});
    return un::Alive(r) ? r : nullptr;
}

int ChunkIndex(Object* chunk) {
    Object* t = un::TransformOf(chunk);
    Object* parent = t && trParent.ok() ? trParent.Call(t) : nullptr;
    if (!un::Alive(parent)) return -1;
    std::string name = un::Name(parent);
    if (name.empty() || name.size() > 3 || !std::all_of(name.begin(), name.end(), [](char ch) { return ch >= '0' && ch <= '9'; }))
        return -1;
    return std::stoi(name);
}

void SendChunk(Object* lod, int index) {
    if (!dtRaise.ok() || !dtEntity.ok() || !dtIndex.ok() || !dtDamage.ok() || !evSend.ok()) return;
    int onlyServer = 6;
    Object* ev = dtRaise.Call(nullptr, {&onlyServer});
    if (!ev) return;
    float dmg = 4.0f;
    dtEntity.Call(ev, {lod});
    dtIndex.Call(ev, {&index});
    dtDamage.Call(ev, {&dmg});
    evSend.Call(ev);
}

void Trees(const Ctx& c) {
    if (!c.on("one_hit_trees") || c.w->dead) {
        felled.clear();
        return;
    }
    if (!c.menuOpen && !c.typing && treeButton.ok()) {
        if (!treeFire.get()) treeFire.set(mono::NewString("Fire1"));
        if (treeFire.get() && treeButton.Bool(nullptr, {treeFire.get()})) treeWatch = c.now + 2.0;
    }
    if (c.now > treeWatch || c.now < nextTree) return;
    nextTree = c.now + 0.15;
    un::Class* cls = Cls("TreeCutChunk");
    if (!cls) return;
    std::vector<Object*> chunks = un::FindAll(cls);
    if (felled.size() > 500) felled.clear();
    for (Object* chunk : chunks) {
        if (!un::Alive(chunk) || tcDelay.Get<uint8_t>(chunk, 0) == 0) continue;
        if (un::Dist(un::Position(chunk), c.w->pos) > 12.0f) continue;
        Object* th = TreeOf(chunk);
        if (!th || felled.count(un::InstanceId(th))) continue;
        if (c.w->session == core::Session::Solo) {
            if (thSpawned.Get<uint8_t>(th, 0) && thDamage.ok()) {
                felled.insert(un::InstanceId(th));
                thHealth.Set<int>(th, 1);
                thDamage.Call(th);
            }
            continue;
        }
        Object* lod = thLod.ok() ? thLod.Call(th) : nullptr;
        if (!un::Alive(lod)) continue;
        felled.insert(un::InstanceId(th));
        for (Object* other : chunks) {
            if (!un::Alive(other) || (other != chunk && TreeOf(other) != th)) continue;
            int index = ChunkIndex(other);
            if (index >= 1 && index <= 4) SendChunk(lod, index);
        }
    }
}

}

bool Resolve() { return chCreative.ok() || csActual.ok(); }

bool Supported(const std::string& id) { return id == "free_building" || id == "fill_blueprints" || id == "one_hit_trees"; }

bool HostOnly(const std::string&) { return false; }

bool SoloOnly(const std::string&) { return false; }

bool GameFlag(const std::string& id) { return id == "free_building"; }

void Tick(const Ctx& c) {
    if (!c.ready()) {
        tf::Unflag(creativeF, chCreative);
        fills.clear();
        felled.clear();
        return;
    }
    bool creative = c.on("free_building") && c.gameCheats();
    tf::SetFlag(nullptr, chCreative, true, creative, creativeF);
    WorkFill(c);
    Trees(c);
}

void Release(const Ctx& c) {
    (void)c;
    tf::Unflag(creativeF, chCreative);
    fills.clear();
    felled.clear();
}

void Action(const std::string& id, const Ctx& c) {
    if (id == "fill_blueprints") QueueFill(c);
}

}
