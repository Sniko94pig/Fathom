#include "ingame/cheats.h"
#include "ingame/log.h"
#include "ingame/patch.h"
#include <windows.h>
#include <shlobj.h>
#include <algorithm>
#include <cctype>
#include <charconv>
#include <climits>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <map>
#include <mutex>
#include <set>
#include <string>
#include <system_error>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

namespace sotf {

namespace {

namespace fs = std::filesystem;

using core::Feature;
using core::Item;
using il2::Class;
using il2::Method;
using il2::Object;
using un::Fld;
using un::Vec3;

const char* kSons = "Sons";
const char* kVail = "Sons.Ai.Vail";
const char* kItems = "Sons.Item";
const char* kBuild = "Sons.Construction";
const char* kOldPage = "fill_storage";
const char* kPickPage = "pick_fill";
const char* kSlotPrefix = "fill_item_";
const wchar_t* kPicksFile = L"fill_picks.txt";
const int kSlots = 200;
const int kLogId = 78;
const int kStickId = 392;
const int kFishId = 436;
const int kSeedIds[] = {78, 392, 640, 436};
const int kPartIds[] = {395, 406, 408, 409, 576, 577, 578};
const int kStoneIds[] = {640, 393};
const float kReach = 6.0f;
const float kNear = 15.0f;
const float kCandidate = 10.0f;
const float kPad = 0.25f;
const double kLookEvery = 0.1;
const double kPruneEvery = 1.0;
const double kIdsAt[] = {3.0, 30.0, 120.0};
const double kPublishEvery = 2.0;
const int kArrowCap = 500;
const int kGroupsPerLook = 48;
const std::vector<std::string> kCats = {"Weapons", "Ammo", "Weapon mods", "Clothing & armor", "Food & medicine", "Resources", "Tools", "Other"};

enum Junk { JLogs, JParts, JSticks, JStones, JBones, JItems, JBodies, JCount };
const char* kJunkIds[JCount] = {"cu_logs", "cu_log_parts", "cu_sticks", "cu_stones", "cu_bones", "cu_items", "cu_bodies"};
const char* kJunkOne[JCount] = {"log", "log piece", "stick", "stone", "bone", "other item", "dead body"};
const char* kJunkMany[JCount] = {"logs", "log pieces", "sticks", "stones", "bones", "other items", "dead bodies"};

enum Why { WNone, WStorage, WBuild, WHeld, WSaved, WCount };

struct Bounds {
    Vec3 center, extents;
};

struct Box {
    Vec3 lo, hi;
    bool ok = false;
};

struct Refs {
    Class *group = nullptr, *controller = nullptr, *hook = nullptr, *rack = nullptr, *instance = nullptr, *storage = nullptr,
          *pickup = nullptr, *boltEntity = nullptr, *localPlayer = nullptr, *inputSystem = nullptr, *mapping = nullptr,
          *inputAction = nullptr, *resources = nullptr, *setup = nullptr, *saves = nullptr, *coop = nullptr;
    Class *node = nullptr, *ghost = nullptr, *element = nullptr, *iStructure = nullptr, *iScrew = nullptr, *held = nullptr,
          *saver = nullptr, *hookBase = nullptr, *cooking = nullptr;
    std::vector<Class*> skipPickups;
    Class *actorManager = nullptr, *actor = nullptr, *vailTypes = nullptr, *typeIds = nullptr, *classIds = nullptr,
          *carryBody = nullptr;
    Class *itemManager = nullptr, *itemDb = nullptr, *itemData = nullptr;
    Fld gItem, gMax, gTransfer, gStorage, gBlock, gDisable, gUi, gCollider;
    Fld cHooks, cArrow;
    Fld hTemplates, hGroup;
    Fld rHooks;
    Fld pItem, pInfinite, pCollected, pDestroying, pPending, pForced, pOwnedDestroy, pOwnedHide;
    Fld lpCamTr, lpCarry, inMapping, mpPlace;
    Fld mgrInstance, mgrActive, acType, acDead, acBurning, acHeli, cbActor;
    Fld imInstance, idbItems, idId, idName;
    Method *gDrop = nullptr, *gSpace = nullptr, *gRefresh = nullptr;
    Method* cAdd = nullptr;
    Method *hHasTemplate = nullptr, *hCreate = nullptr, *hSet = nullptr;
    Method* rDrop = nullptr;
    Method* instCtor = nullptr;
    Method* pClearOut = nullptr;
    Method *beAttached = nullptr, *beScene = nullptr;
    Method* pressed = nullptr;
    Method* allAssets = nullptr;
    Method* colBounds = nullptr;
    Method* fromId = nullptr;
    Method *saveType = nullptr, *gameId = nullptr, *slotForGuid = nullptr, *slotFolder = nullptr;
    Method *removeActor = nullptr, *actorClass = nullptr, *friendly = nullptr, *carrying = nullptr;
    Method* getItems = nullptr;
    int robby = 9, virginia = 10, cannibal = 1, creepy = 2, animal = 3;
} R;

enum class Saved { Done, Nothing, Failed };

enum class Kind { Group, Controller, Rack };

struct Candidate {
    Object* o = nullptr;
    Kind kind = Kind::Group;
    float t = 0;
    float volume = 0;
};

struct Outcome {
    bool accepted = false;
    std::map<int, int> added;
    int Total() const {
        int n = 0;
        for (const auto& [id, k] : added) n += k;
        return n;
    }
};

struct Found {
    Object* o = nullptr;
    int kind = 0;
};

bool canFree = false, canFill = false, canClear = false, canBodies = false, canBackup = false;
core::Model* model = nullptr;
std::mutex* modelLock = nullptr;

patch::ForcedMany<uint8_t> blocked;
double nextLook = 0;
double nextPrune = 0;
int lastCol[2] = {0, 0};
bool lastHad[2] = {false, false};
bool keyWas = false;

std::unordered_set<int> ids;
bool idsChanged = false;
int idScans = 0;
double worldSince = -1;
double nextPublish = 0;
size_t lastItemsSize = SIZE_MAX, lastWorldSize = SIZE_MAX;
bool slotsBuilt = false;
std::unordered_map<int, std::string> names;

std::mutex pickLock;
std::set<int> picked;
bool picksDirty = false;
std::vector<int> slotIds;
std::vector<std::string> slotNames, slotCats, slotKeys;
std::vector<size_t> slotAt;
bool slotsTrimmedLogged = false;

std::vector<int> boneIds;
bool bonesKnown = false;

bool backedUp = false;
std::string backedKey;

std::string NameOf(int id) {
    auto it = names.find(id);
    return it != names.end() && !it->second.empty() ? it->second : "item " + std::to_string(id);
}

float Axis(const Vec3& v, int i) { return i == 0 ? v.x : i == 1 ? v.y : v.z; }

void Grow(Box& b, Vec3 c, Vec3 e) {
    Vec3 lo = un::Sub(c, e), hi = un::Add(c, e);
    if (!b.ok) {
        b.lo = lo;
        b.hi = hi;
        b.ok = true;
        return;
    }
    b.lo = Vec3{std::min(b.lo.x, lo.x), std::min(b.lo.y, lo.y), std::min(b.lo.z, lo.z)};
    b.hi = Vec3{std::max(b.hi.x, hi.x), std::max(b.hi.y, hi.y), std::max(b.hi.z, hi.z)};
}

bool RayBox(Vec3 o, Vec3 d, const Box& b, float& t) {
    float t0 = 0, t1 = 1e9f;
    for (int i = 0; i < 3; ++i) {
        float oi = Axis(o, i), di = Axis(d, i), lo = Axis(b.lo, i) - kPad, hi = Axis(b.hi, i) + kPad;
        if (std::fabs(di) < 1e-6f) {
            if (oi < lo || oi > hi) return false;
            continue;
        }
        float a = (lo - oi) / di, c = (hi - oi) / di;
        if (a > c) std::swap(a, c);
        t0 = std::max(t0, a);
        t1 = std::min(t1, c);
        if (t0 > t1) return false;
    }
    t = t0;
    return true;
}

bool ColliderBox(Object* col, Box& b) {
    if (!un::Alive(col) || !R.colBounds) return false;
    bool ok = false;
    Object* r = un::Call(R.colBounds, col, {}, &ok);
    if (!ok || !r) return false;
    Bounds x = il2::Result<Bounds>(r, Bounds{});
    if (x.extents.x <= 0 && x.extents.y <= 0 && x.extents.z <= 0) return false;
    if (x.extents.x > 10 || x.extents.y > 10 || x.extents.z > 10) return false;
    if (!std::isfinite(x.center.x) || !std::isfinite(x.center.y) || !std::isfinite(x.center.z)) return false;
    Grow(b, x.center, x.extents);
    return true;
}

Box BoxOf(Object* o, std::initializer_list<Object*> extra) {
    Box b;
    if (un::E.collider) {
        std::vector<Object*> cols = un::CompsInChildren(o, un::E.collider, false);
        size_t n = std::min<size_t>(cols.size(), 64);
        for (size_t i = 0; i < n; ++i) ColliderBox(cols[i], b);
    }
    for (Object* c : extra) ColliderBox(c, b);
    if (!b.ok) Grow(b, un::Position(o), Vec3{0.6f, 0.6f, 0.6f});
    return b;
}

Vec3 CenterOf(Object* g) {
    Box b;
    if (ColliderBox(un::Ref(g, R.gCollider), b)) return un::Mul(un::Add(b.lo, b.hi), 0.5f);
    return un::Position(g);
}

bool View(const Ctx& c, Vec3& o, Vec3& d) {
    Object* tr = un::Ref(c.player, R.lpCamTr);
    if (!un::Alive(tr)) {
        Object* cam = un::MainCamera();
        tr = cam ? un::TransformOf(cam) : nullptr;
    }
    if (!un::Alive(tr)) return false;
    o = un::Position(tr);
    d = un::Norm(un::Forward(tr));
    return un::Len(d) > 0.5f;
}

Object* FromId(int id) {
    if (!id || !R.fromId) return nullptr;
    bool ok = false;
    Object* o = un::Call(R.fromId, nullptr, {&id}, &ok);
    if (!ok || !o || !un::E.component || !il2::IsSubclass(il2::ClassOf(o), un::E.component)) return nullptr;
    return un::Alive(o) ? o : nullptr;
}

bool IsA(Object* o, Class* k) { return o && k && il2::IsSubclass(il2::ClassOf(o), k); }

bool IsStorage(Object* g) { return g && il2::ClassOf(g) == R.group && un::Alive(un::Ref(g, R.gStorage)); }

int Space(Object* g) { return R.gSpace ? un::CallInt(R.gSpace, g, {}, 0) : 0; }

int Drop(Object* target, Method* m, int id, int count) {
    if (!m || count <= 0) return 0;
    return std::max(0, un::CallInt(m, target, {&id, &count}, 0));
}

bool Guest(const Ctx& c) { return c.session == core::Session::Client; }

bool Flag(Object* o, const Fld& f) { return un::Val<uint8_t>(o, f, 0) != 0; }

void Refresh(Object* g) {
    if (!R.gRefresh) return;
    bool off = false, on = true;
    un::Call(R.gRefresh, g, {&off});
    un::Call(R.gRefresh, g, {&on});
}

void Unblock(patch::ForcedMany<uint8_t>::Entry& e) {
    Object* g = il2::Pinned(e.h);
    if (g && R.gBlock && un::Alive(g) && un::Val<uint8_t>(g, R.gBlock) == e.written) {
        un::SetVal<uint8_t>(g, R.gBlock, e.orig);
        if (e.orig == 0 && R.gUi && un::Val<uint8_t>(g, R.gUi) != 0) Refresh(g);
    }
    il2::Unpin(e.h);
}

void ReleaseBlocks() {
    for (auto& [id, e] : blocked.items) Unblock(e);
    blocked.items.clear();
    lastCol[0] = lastCol[1] = 0;
    lastHad[0] = lastHad[1] = false;
}

void Prune(const Ctx& c) {
    Vec3 me = un::Position(c.player);
    for (auto it = blocked.items.begin(); it != blocked.items.end();) {
        Object* g = il2::Pinned(it->second.h);
        if (g && un::Alive(g) && un::Dist(un::Position(g), me) <= kNear) {
            ++it;
            continue;
        }
        Unblock(it->second);
        it = blocked.items.erase(it);
        lastCol[0] = lastCol[1] = 0;
    }
}

void Block(Object* g) {
    int id = un::InstanceId(g);
    auto it = blocked.items.find(id);
    bool mine = it != blocked.items.end();
    uint8_t cur = un::Val<uint8_t>(g, R.gBlock);
    if (!mine && cur != 0) return;
    if (mine && it->second.orig != 0) return;
    patch::ForceOne<uint8_t>(g, R.gBlock, 1, blocked);
    if (cur == 0 && un::Val<uint8_t>(g, R.gUi) != 0) Refresh(g);
}

void GroupsAt(Object* col, std::vector<Object*>& out) {
    auto add = [&](Object* g) {
        if (IsStorage(g) && std::find(out.begin(), out.end(), g) == out.end()) out.push_back(g);
    };
    add(un::CompInParent(col, R.group));
    Object* root = nullptr;
    for (Class* k : {R.controller, R.storage, R.iScrew}) {
        if (!k) continue;
        root = un::CompInParent(col, k);
        if (root) break;
    }
    if (!root) return;
    std::vector<Object*> groups = un::CompsInChildren(root, R.group, false);
    for (size_t i = 0; i < groups.size() && (int)out.size() < kGroupsPerLook; ++i) add(groups[i]);
}

void LookAndBlock(const Ctx& c) {
    Vec3 eye, dir;
    if (!View(c, eye, dir)) return;
    const int modes[2] = {2, 1};
    for (int i = 0; i < 2; ++i) {
        un::RayHit hit;
        if (!un::Raycast(eye, dir, kReach, hit, ~0, modes[i]) || !hit.collider) {
            lastCol[i] = 0;
            lastHad[i] = false;
            continue;
        }
        if (hit.collider == lastCol[i]) {
            if (lastHad[i]) return;
            continue;
        }
        lastCol[i] = hit.collider;
        lastHad[i] = false;
        Object* col = FromId(hit.collider);
        if (!col) continue;
        std::vector<Object*> groups;
        GroupsAt(col, groups);
        if (groups.empty()) continue;
        lastHad[i] = true;
        for (Object* g : groups) Block(g);
        return;
    }
}

bool AddPressed(const Ctx& c) {
    bool key = KeyDown('X');
    bool edge = key && !keyWas;
    keyWas = key;
    if (c.s.menuFocused || !GameFocused()) return false;
    if (R.pressed && R.inMapping && R.mpPlace) {
        Object* mp = un::Static(R.inMapping);
        Object* act = mp ? un::Ref(mp, R.mpPlace) : nullptr;
        if (act) return un::CallBool(R.pressed, act);
    }
    return edge;
}

Object* ActiveGroup(const Ctx& c) {
    Vec3 o, d;
    if (!View(c, o, d)) return nullptr;
    Object* best = nullptr;
    float score = 1e9f;
    for (auto& [id, e] : blocked.items) {
        Object* g = il2::Pinned(e.h);
        if (e.orig != 0 || !IsStorage(g) || un::Val<uint8_t>(g, R.gUi) == 0 || un::Val<uint8_t>(g, R.gDisable) != 0) continue;
        Vec3 v = un::Sub(CenterOf(g), o);
        float t = un::Dot(v, d);
        if (t < -0.5f) continue;
        float perp = un::Len(un::Sub(v, un::Mul(d, t)));
        if (perp < score) {
            score = perp;
            best = g;
        }
    }
    return best;
}

void FreeAdd(Object* g) {
    int id = un::Val<int>(g, R.gItem);
    int space = Space(g);
    if (id <= 0) return;
    if (space <= 0) {
        Note("This storage is full");
        return;
    }
    int n = un::Val<int>(g, R.gTransfer);
    n = n > 0 ? std::min(n, space) : 1;
    WarnAchievementsOnce();
    int added = Drop(g, R.gDrop, id, n);
    if (added <= 0) Note("This storage takes no more right now");
}

void StepFree(const Ctx& c) {
    bool want = canFree && c.inWorld && c.player && c.cheats && !c.stopping && c.s.On("free_fill");
    if (!want) {
        if (!blocked.items.empty()) ReleaseBlocks();
        keyWas = false;
        nextLook = 0;
        nextPrune = 0;
        return;
    }
    if (c.now >= nextPrune) {
        nextPrune = c.now + kPruneEvery;
        Prune(c);
        lastCol[0] = lastCol[1] = 0;
        lastHad[0] = lastHad[1] = false;
    }
    if (c.now >= nextLook) {
        nextLook = c.now + kLookEvery;
        LookAndBlock(c);
    }
    if (!AddPressed(c)) return;
    if (Object* g = ActiveGroup(c)) FreeAdd(g);
}

std::vector<int> Picks() {
    std::lock_guard<std::mutex> g(pickLock);
    return std::vector<int>(picked.begin(), picked.end());
}

bool Has(const std::vector<int>& v, int id) { return std::find(v.begin(), v.end(), id) != v.end(); }

Outcome FillGroup(Object* g, const std::vector<int>& want) {
    Outcome r;
    int id = un::Val<int>(g, R.gItem);
    if (!Has(want, id)) return r;
    r.accepted = true;
    int n = Drop(g, R.gDrop, id, Space(g));
    if (n > 0) r.added[id] += n;
    return r;
}

int TemplateMax(Object* hook, int id) {
    for (Object* t : il2::ListItems(un::Ref(hook, R.hTemplates)))
        if (t && un::Val<int>(t, R.gItem) == id) return std::max(0, un::Val<int>(t, R.gMax));
    return 0;
}

bool HookTakes(Object* hook, int id) { return R.hHasTemplate && un::CallBool(R.hHasTemplate, hook, {&id}); }

Object* NewInstance(int id) {
    if (!R.instance || !R.instCtor) return nullptr;
    Object* inst = il2::New(R.instance);
    if (!inst) return nullptr;
    bool ok = false;
    un::Call(R.instCtor, inst, {&id}, &ok);
    return ok ? inst : nullptr;
}

Outcome FillController(const Ctx& c, Object* ctl, const std::vector<int>& want) {
    Outcome r;
    std::vector<Object*> hooks;
    for (Object* h : il2::ListItems(un::Ref(ctl, R.cHooks)))
        if (un::Alive(h)) hooks.push_back(h);
    bool arrow = un::Val<uint8_t>(ctl, R.cArrow) != 0;
    std::vector<int> takes;
    std::vector<int> caps;
    for (int id : want) {
        bool ok = false;
        int cap = 0;
        for (Object* hook : hooks) {
            Object* g = un::Ref(hook, R.hGroup);
            if (un::Alive(g)) {
                if (un::Val<int>(g, R.gItem) != id) continue;
                ok = true;
                if (arrow) cap += std::max(0, Space(g));
                continue;
            }
            if (!HookTakes(hook, id)) continue;
            ok = true;
            if (arrow) cap += TemplateMax(hook, id);
        }
        if (!ok) continue;
        takes.push_back(id);
        caps.push_back(cap);
    }
    if (takes.empty()) return r;
    r.accepted = true;
    if (arrow) {
        if (!R.cAdd) return r;
        std::vector<int> budget;
        for (int cap : caps) budget.push_back(Guest(c) ? std::min(cap, kArrowCap) : kArrowCap);
        std::vector<size_t> live;
        for (size_t i = 0; i < takes.size(); ++i)
            if (budget[i] > 0) live.push_back(i);
        int total = 0;
        size_t turn = 0;
        while (!live.empty() && total < kArrowCap) {
            size_t at = turn % live.size();
            size_t k = live[at];
            Object* inst = NewInstance(takes[k]);
            if (!inst || !un::CallBool(R.cAdd, ctl, {inst})) {
                live.erase(live.begin() + (std::ptrdiff_t)at);
                continue;
            }
            ++r.added[takes[k]];
            ++total;
            if (--budget[k] <= 0) {
                live.erase(live.begin() + (std::ptrdiff_t)at);
                continue;
            }
            ++turn;
        }
        return r;
    }
    for (Object* hook : hooks) {
        Object* g = un::Ref(hook, R.hGroup);
        if (!un::Alive(g)) continue;
        int id = un::Val<int>(g, R.gItem);
        if (!Has(takes, id)) continue;
        int n = Drop(g, R.gDrop, id, Space(g));
        if (n > 0) r.added[id] += n;
    }
    if (!R.hCreate || !R.hSet) return r;
    size_t turn = 0;
    for (Object* hook : hooks) {
        if (un::Alive(un::Ref(hook, R.hGroup))) continue;
        for (size_t k = 0; k < takes.size(); ++k) {
            int id = takes[(turn + k) % takes.size()];
            if (!HookTakes(hook, id)) continue;
            Object* ng = un::Call(R.hCreate, hook, {&id});
            if (!un::Alive(ng)) break;
            bool ok = false;
            un::Call(R.hSet, hook, {ng}, &ok);
            if (!ok || !un::Alive(un::Ref(ng, R.gStorage))) break;
            int n = Drop(ng, R.gDrop, id, Space(ng));
            if (n > 0) r.added[id] += n;
            turn = (turn + k + 1) % takes.size();
            break;
        }
    }
    return r;
}

Outcome FillRack(Object* rack, const std::vector<int>& want) {
    Outcome r;
    if (!Has(want, kFishId) || !R.rDrop) return r;
    r.accepted = true;
    int n = (int)il2::ListItems(un::Ref(rack, R.rHooks)).size();
    int added = Drop(rack, R.rDrop, kFishId, n);
    if (added > 0) r.added[kFishId] += added;
    return r;
}

void Consider(std::vector<Candidate>& out, Object* o, Kind kind, Vec3 eye, Vec3 dir, float limit, std::initializer_list<Object*> extra) {
    if (!un::Alive(o) || un::Dist(un::Position(o), eye) > kCandidate) return;
    Box b = BoxOf(o, extra);
    float t = 0;
    if (!RayBox(eye, dir, b, t) || t > limit) return;
    Candidate cd;
    cd.o = o;
    cd.kind = kind;
    cd.t = t;
    cd.volume = (b.hi.x - b.lo.x) * (b.hi.y - b.lo.y) * (b.hi.z - b.lo.z);
    out.push_back(cd);
}

bool Pick(const Ctx& c, Candidate& best) {
    Vec3 eye, dir;
    if (!View(c, eye, dir)) return false;
    un::RayHit hit;
    float limit = kReach;
    if (un::Raycast(eye, dir, kReach, hit, ~0, 1) && hit.distance > 0.2f) limit = std::min(kReach, hit.distance + 0.5f);
    std::vector<Candidate> found;
    for (Object* g : un::FindAll(R.group))
        if (IsStorage(g)) Consider(found, g, Kind::Group, eye, dir, limit, {un::Ref(g, R.gCollider)});
    if (R.controller)
        for (Object* ctl : un::FindAll(R.controller)) Consider(found, ctl, Kind::Controller, eye, dir, limit, {});
    if (R.rack)
        for (Object* rack : un::FindAll(R.rack)) Consider(found, rack, Kind::Rack, eye, dir, limit, {});
    if (found.empty()) return false;
    float first = 1e9f;
    for (const Candidate& cd : found) first = std::min(first, cd.t);
    bool have = false;
    for (const Candidate& cd : found) {
        if (cd.t > first + 0.05f) continue;
        if (!have || cd.volume < best.volume) {
            best = cd;
            have = true;
        }
    }
    return have;
}

std::string Joined(const std::vector<std::string>& parts) {
    std::string s;
    for (size_t i = 0; i < parts.size(); ++i) {
        if (i > 0) s += i + 1 == parts.size() ? " and " : ", ";
        s += parts[i];
    }
    return s;
}

std::string ListOf(const std::map<int, int>& added) {
    std::vector<std::string> parts;
    for (const auto& [id, n] : added)
        if (n > 0) parts.push_back(std::to_string(n) + " " + NameOf(id));
    return Joined(parts);
}

void Fill(const Ctx& c) {
    if (!c.inWorld || !c.player) {
        Note("Load a save first");
        return;
    }
    if (Guest(c) && !c.cheats) {
        Note("The host has cheats switched off");
        return;
    }
    std::vector<int> want = Picks();
    if (want.empty()) {
        Note("Pick items first in Items to fill");
        return;
    }
    Candidate cd;
    if (!Pick(c, cd)) {
        Note("Look at a storage first (within 6 m)");
        return;
    }
    Outcome r;
    if (cd.kind == Kind::Group) {
        Object* ctl = R.controller ? un::CompInParent(cd.o, R.controller) : nullptr;
        r = ctl ? FillController(c, ctl, want) : FillGroup(cd.o, want);
    } else if (cd.kind == Kind::Controller) {
        r = FillController(c, cd.o, want);
    } else {
        r = FillRack(cd.o, want);
    }
    if (!r.accepted) {
        if (want.size() == 1) Note("That storage cannot hold " + NameOf(want[0]));
        else Note("That storage cannot hold any of the picked items");
        return;
    }
    int total = r.Total();
    if (total <= 0) {
        Note("That storage is already full");
        return;
    }
    WarnAchievementsOnce();
    std::string what = ListOf(r.added);
    LOG("storage: filled with %d items of %d kinds%s", total, (int)r.added.size(), Guest(c) ? " (asked the host)" : "");
    if (Guest(c)) Note("Asked the host to put " + what + " in the storage");
    else Note("Filled the storage with " + what);
}

void AddId(int id) {
    if (id > 0 && id < 100000 && ids.insert(id).second) idsChanged = true;
}

std::vector<Object*> Assets(Class* type) {
    std::vector<Object*> out;
    Object* t = R.allAssets ? il2::TypeObject(type) : nullptr;
    if (!t) return out;
    Object* arr = un::Call(R.allAssets, nullptr, {t});
    size_t n = il2::Length(arr);
    out.reserve(n);
    for (size_t i = 0; i < n; ++i)
        if (Object* o = il2::At(arr, i)) out.push_back(o);
    return out;
}

void HookIds(Object* hook) {
    for (Object* t : il2::ListItems(un::Ref(hook, R.hTemplates)))
        if (t) AddId(un::Val<int>(t, R.gItem));
    Object* g = un::Ref(hook, R.hGroup);
    if (g) AddId(un::Val<int>(g, R.gItem));
}

void ScanIds() {
    for (int id : kSeedIds) AddId(id);
    std::vector<Object*> groups = un::FindAll(R.group, true);
    std::vector<Object*> assets = Assets(R.group);
    groups.insert(groups.end(), assets.begin(), assets.end());
    for (Object* g : groups)
        if (il2::ClassOf(g) == R.group && un::Ref(g, R.gStorage)) AddId(un::Val<int>(g, R.gItem));
    if (R.hook) {
        std::vector<Object*> hooks = un::FindAll(R.hook, true);
        std::vector<Object*> hookAssets = Assets(R.hook);
        hooks.insert(hooks.end(), hookAssets.begin(), hookAssets.end());
        for (Object* h : hooks) HookIds(h);
    }
}

Feature* SlotFeature(int i) {
    if (!model || i < 0 || i >= (int)slotKeys.size()) return nullptr;
    std::vector<Feature>& fs = model->features;
    size_t& at = slotAt[(size_t)i];
    if (at < fs.size() && fs[at].id == slotKeys[(size_t)i]) return &fs[at];
    for (size_t k = 0; k < fs.size(); ++k)
        if (fs[k].id == slotKeys[(size_t)i]) {
            at = k;
            return &fs[k];
        }
    at = SIZE_MAX;
    return nullptr;
}

void OnPick(int slot, bool on) {
    if (slot < 0 || slot >= (int)slotIds.size()) return;
    int id = slotIds[(size_t)slot];
    if (id <= 0) return;
    std::lock_guard<std::mutex> g(pickLock);
    bool changed = on ? picked.insert(id).second : picked.erase(id) > 0;
    if (changed) picksDirty = true;
}

void BuildSlots() {
    std::unordered_map<std::string, const Item*> known;
    for (const Item& it : model->worldItems) known[it.id] = &it;
    for (const Item& it : model->items) known[it.id] = &it;
    bool catalog = !known.empty();
    std::vector<Item> items;
    for (int id : ids) {
        std::string sid = std::to_string(id);
        auto it = known.find(sid);
        Item x;
        if (it != known.end()) {
            x = *it->second;
            x.id = sid;
            if (std::find(kCats.begin(), kCats.end(), x.category) == kCats.end()) x.category = "Other";
        } else {
            if (catalog) continue;
            x.id = sid;
            x.name = "Item " + sid;
            x.category = "Other";
        }
        if (x.name.empty()) x.name = "Item " + sid;
        names[id] = x.name;
        items.push_back(std::move(x));
    }
    auto rank = [](const std::string& c) { return (size_t)(std::find(kCats.begin(), kCats.end(), c) - kCats.begin()); };
    std::sort(items.begin(), items.end(), [&](const Item& a, const Item& b) {
        size_t ra = rank(a.category), rb = rank(b.category);
        if (ra != rb) return ra < rb;
        if (a.name != b.name) return a.name < b.name;
        return a.id < b.id;
    });
    if (items.size() > (size_t)kSlots && !slotsTrimmedLogged) {
        slotsTrimmedLogged = true;
        LOG("storage: %d storable items found, only the first %d are listed", (int)items.size(), kSlots);
    }
    for (int i = 0; i < kSlots; ++i) {
        size_t k = (size_t)i;
        if (k < items.size()) {
            slotIds[k] = std::atoi(items[k].id.c_str());
            slotNames[k] = items[k].name;
            slotCats[k] = items[k].category;
        } else {
            slotIds[k] = 0;
            slotNames[k].clear();
            slotCats[k].clear();
        }
    }
    slotsBuilt = true;
}

void PublishList() {
    if (!canFill || !model || !modelLock || slotIds.empty()) return;
    std::unique_lock<std::mutex> g(*modelLock, std::try_to_lock);
    if (!g.owns_lock()) return;
    if (!slotsBuilt || idsChanged || model->items.size() != lastItemsSize || model->worldItems.size() != lastWorldSize) {
        BuildSlots();
        idsChanged = false;
        lastItemsSize = model->items.size();
        lastWorldSize = model->worldItems.size();
    }
    std::lock_guard<std::mutex> pg(pickLock);
    for (int i = 0; i < kSlots; ++i) {
        Feature* f = SlotFeature(i);
        if (!f) continue;
        size_t k = (size_t)i;
        if (slotIds[k] > 0) {
            if (f->group != kPickPage) f->group = kPickPage;
            if (f->label != slotNames[k]) f->label = slotNames[k];
            if (f->hint != slotCats[k]) f->hint = slotCats[k];
            f->available = true;
            f->on = picked.count(slotIds[k]) > 0;
        } else {
            if (!f->group.empty()) f->group.clear();
            if (!f->label.empty()) f->label.clear();
            if (!f->hint.empty()) f->hint.clear();
            f->on = false;
        }
    }
}

fs::path PicksPath() {
    const std::wstring& base = Folder();
    return base.empty() ? fs::path() : fs::path(base) / kPicksFile;
}

void LoadPicks() {
    fs::path p = PicksPath();
    if (p.empty()) return;
    std::ifstream in(p);
    if (!in) return;
    std::set<int> got;
    std::string line;
    while (std::getline(in, line)) {
        int v = 0;
        const char* b = line.data();
        while (b < line.data() + line.size() && std::isspace((unsigned char)*b)) ++b;
        auto r = std::from_chars(b, line.data() + line.size(), v);
        if (r.ec == std::errc() && v > 0 && v < 100000) got.insert(v);
    }
    std::lock_guard<std::mutex> g(pickLock);
    picked = std::move(got);
    picksDirty = false;
}

void SavePicks() {
    std::vector<int> list;
    {
        std::lock_guard<std::mutex> g(pickLock);
        if (!picksDirty) return;
        picksDirty = false;
        list.assign(picked.begin(), picked.end());
    }
    fs::path p = PicksPath();
    if (p.empty()) return;
    std::error_code ec;
    fs::path tmp = p;
    tmp += L".tmp";
    {
        std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
        if (!out) return;
        for (int id : list) out << id << "\n";
        if (!out.good()) return;
    }
    fs::rename(tmp, p, ec);
    if (ec) {
        fs::remove(p, ec);
        fs::rename(tmp, p, ec);
    }
}

void StepList(const Ctx& c) {
    if (!canFill) return;
    if (!c.inWorld) {
        worldSince = -1;
        idScans = 0;
    } else {
        if (worldSince < 0) worldSince = c.now;
        if (idScans < (int)(sizeof(kIdsAt) / sizeof(kIdsAt[0])) && c.now - worldSince >= kIdsAt[idScans]) {
            ++idScans;
            ScanIds();
        }
    }
    if (c.now >= nextPublish) {
        nextPublish = c.now + kPublishEvery;
        PublishList();
        SavePicks();
    }
}

std::wstring Wide(const std::string& s) {
    if (s.empty()) return {};
    int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), nullptr, 0);
    if (n <= 0) return {};
    std::wstring w((size_t)n, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), w.data(), n);
    return w;
}

std::string Narrow(const std::wstring& w) {
    if (w.empty()) return {};
    int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), nullptr, 0, nullptr, nullptr);
    if (n <= 0) return {};
    std::string s((size_t)n, '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), s.data(), n, nullptr, nullptr);
    return s;
}

bool SlotFolder(std::string& dir) {
    dir.clear();
    if (!R.saveType || !R.gameId || !R.slotForGuid || !R.slotFolder) return false;
    bool ok = false;
    Object* boxed = un::Call(R.saveType, nullptr, {}, &ok);
    if (!ok || !boxed) return false;
    int type = il2::Result<int>(boxed, -1);
    if (type < 0) return false;
    Object* gid = un::Call(R.gameId, nullptr, {}, &ok);
    if (!ok || il2::Str(gid).empty()) return false;
    Object* found = un::Call(R.slotForGuid, nullptr, {&type, gid}, &ok);
    if (!ok || !found) return false;
    uint32_t slot = il2::Result<uint32_t>(found, 0);
    if (slot == 0) return true;
    int id = (int)slot;
    Object* path = un::Call(R.slotFolder, nullptr, {&type, &id}, &ok);
    if (!ok) return false;
    dir = il2::Str(path);
    return !dir.empty();
}

fs::path GameSaves() {
    PWSTR low = nullptr;
    fs::path out;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppDataLow, 0, nullptr, &low)) && low)
        out = fs::path(low) / L"Endnight" / L"SonsOfTheForest" / L"Saves";
    if (low) CoTaskMemFree(low);
    return out;
}

bool CopyTree(const fs::path& src, const fs::path& dst) {
    std::error_code ec;
    fs::create_directories(dst, ec);
    if (ec) return false;
    fs::copy(src, dst, fs::copy_options::recursive | fs::copy_options::overwrite_existing, ec);
    if (ec) return false;
    int files = 0;
    for (fs::recursive_directory_iterator it(src, ec), end; !ec && it != end; it.increment(ec)) {
        std::error_code e2;
        if (!it->is_regular_file(e2) || e2) continue;
        fs::path rel = fs::relative(it->path(), src, e2);
        if (e2) return false;
        uintmax_t a = it->file_size(e2);
        if (e2) return false;
        uintmax_t b = fs::file_size(dst / rel, e2);
        if (e2 || a != b) return false;
        ++files;
    }
    return !ec && files > 0;
}

Saved BackupSave(bool known, const std::string& dir, std::wstring& where) {
    where.clear();
    try {
        const std::wstring& base = Folder();
        if (base.empty()) return Saved::Failed;
        SYSTEMTIME t;
        GetLocalTime(&t);
        wchar_t stamp[64];
        swprintf_s(stamp, L"_%04d-%02d-%02d_%02d-%02d-%02d-%03d", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond,
                   t.wMilliseconds);
        fs::path root = fs::path(base) / L"save-backups" / (std::wstring(L"CleanUp") + stamp);
        std::error_code ec;
        fs::path src, dst;
        if (known) {
            if (dir.empty()) return Saved::Nothing;
            std::wstring w = Wide(dir);
            while (!w.empty() && (w.back() == L'/' || w.back() == L'\\')) w.pop_back();
            src = fs::path(w).make_preferred();
            if (src.empty() || !fs::is_directory(src, ec)) return Saved::Nothing;
            dst = root / src.parent_path().filename() / src.filename();
        } else {
            src = GameSaves();
            if (src.empty()) return Saved::Failed;
            if (!fs::is_directory(src, ec)) return ec ? Saved::Failed : Saved::Nothing;
            dst = root / L"Saves";
        }
        if (!CopyTree(src, dst)) return Saved::Failed;
        where = dst.lexically_relative(fs::path(base)).wstring();
        return Saved::Done;
    } catch (...) {
        return Saved::Failed;
    }
}

bool EnsureBackup() {
    std::string dir;
    bool known = SlotFolder(dir);
    std::string key = known ? (dir.empty() ? std::string("unsaved") : dir) : std::string("all");
    if (backedUp && key == backedKey) return true;
    std::wstring where;
    Saved saved = BackupSave(known, dir, where);
    if (saved == Saved::Failed) {
        LOG("clean up: the save could not be backed up, nothing was removed");
        Note("Could not back up your save, so nothing was removed");
        return false;
    }
    if (saved == Saved::Done) LOG("clean up: save backed up to %s", Narrow(where).c_str());
    else LOG("clean up: this game has no save yet, nothing to back up");
    if (saved == Saved::Done || key != "unsaved") {
        backedUp = true;
        backedKey = key;
    }
    return true;
}

Object* ItemList() {
    if (R.imInstance && R.idbItems) {
        Object* db = un::Static(R.imInstance);
        if (un::Alive(db)) return un::Ref(db, R.idbItems);
    }
    return R.getItems ? un::Call(R.getItems, nullptr) : nullptr;
}

std::string Lower(std::string s) {
    for (char& ch : s) ch = (char)std::tolower((unsigned char)ch);
    return s;
}

void FindBones() {
    if (bonesKnown || !R.idId || !R.idName) return;
    std::vector<int> got;
    bool any = false;
    for (Object* d : il2::ListItems(ItemList())) {
        if (!un::Alive(d)) continue;
        any = true;
        std::string n = Lower(il2::Str(un::Ref(d, R.idName)));
        if (n == "bone" || n == "bones" || n == "skull" || n == "skulls") got.push_back(un::Val<int>(d, R.idId));
    }
    if (!any) return;
    boneIds = std::move(got);
    bonesKnown = true;
    LOG("clean up: %d bone and skull items known", (int)boneIds.size());
}

int JunkOf(int id) {
    if (id <= 0) return -1;
    if (id == kLogId) return JLogs;
    for (int p : kPartIds)
        if (id == p) return JParts;
    if (id == kStickId) return JSticks;
    for (int s : kStoneIds)
        if (id == s) return JStones;
    if (Has(boneIds, id)) return JBones;
    return JItems;
}

Why Kept(Object* p) {
    for (Class* k : {R.group, R.controller, R.storage, R.rack, R.hook, R.hookBase, R.cooking})
        if (k && un::CompInParent(p, k)) return WStorage;
    for (Class* k : {R.node, R.ghost})
        if (k && un::CompInParent(p, k)) return WBuild;
    for (Class* k : {R.element, R.iStructure, R.iScrew})
        if (k && un::Comp(p, k)) return WBuild;
    if (Object* be = R.boltEntity ? un::CompInParent(p, R.boltEntity) : nullptr)
        for (Class* k : {R.iScrew, R.iStructure, R.element})
            if (k && un::Comp(be, k)) return WBuild;
    for (Class* k : {R.localPlayer, R.held, R.actor})
        if (k && un::CompInParent(p, k)) return WHeld;
    if (R.saver && un::CompInParent(p, R.saver)) return WSaved;
    return WNone;
}

bool Networked(Object* p, bool& scene) {
    scene = false;
    if (!R.boltEntity || !R.beAttached) return false;
    Object* be = un::CompInParent(p, R.boltEntity);
    if (!be || !un::CallBool(R.beAttached, be)) return false;
    scene = R.beScene && un::CallBool(R.beScene, be);
    return true;
}

bool Carried(const Ctx& c, Object* a) {
    Object* cb = R.lpCarry ? un::Ref(c.player, R.lpCarry) : nullptr;
    if (un::Alive(cb) && R.cbActor && un::Ref(cb, R.cbActor) == a && (!R.carrying || un::CallBool(R.carrying, cb))) return true;
    Object* tr = un::TransformOf(a);
    Object* parent = tr && un::E.trParent ? un::Call(un::E.trParent, tr) : nullptr;
    if (!un::Alive(parent)) return false;
    return (R.actor && un::CompInParent(parent, R.actor)) || (R.localPlayer && un::CompInParent(parent, R.localPlayer));
}

void FindBodies(const Ctx& c, float range, std::vector<Found>& out) {
    Object* mgr = un::Static(R.mgrInstance);
    if (!un::Alive(mgr)) return;
    Vec3 me = un::Position(c.player);
    for (Object* a : il2::ListItems(un::Ref(mgr, R.mgrActive))) {
        if (!un::Alive(a) || !Flag(a, R.acDead)) continue;
        if (Flag(a, R.acBurning) || Flag(a, R.acHeli)) continue;
        int type = un::Val<int>(a, R.acType, 0);
        if (type <= 0 || type == R.robby || type == R.virginia) continue;
        if (R.friendly && un::CallBool(R.friendly, nullptr, {&type}, true)) continue;
        int cls = un::CallInt(R.actorClass, nullptr, {&type}, 0);
        if (cls != R.cannibal && cls != R.creepy && cls != R.animal) continue;
        if (un::Dist(un::Position(a), me) > range) continue;
        if (Carried(c, a)) continue;
        out.push_back({a, JBodies});
    }
}

std::string Counted(const int* counts) {
    std::vector<std::string> parts;
    for (int k = 0; k < JCount; ++k)
        if (counts[k] > 0) parts.push_back(std::to_string(counts[k]) + " " + (counts[k] == 1 ? kJunkOne[k] : kJunkMany[k]));
    return Joined(parts);
}

void CleanUp(const Ctx& c) {
    if (!c.inWorld || !c.player) {
        Note("Load a save first");
        return;
    }
    if (Guest(c) && !c.cheats) {
        Note("The host has cheats switched off");
        return;
    }
    bool want[JCount] = {};
    bool any = false;
    for (int k = 0; k < JCount; ++k) {
        want[k] = c.s.On(kJunkIds[k]) && (k != JBodies || canBodies);
        any = any || want[k];
    }
    if (!any) {
        Note("Pick what to clean up first in What to clean up");
        return;
    }
    float range = std::clamp(c.s.Value("clear_logs_range", 30.0f), 5.0f, 200.0f);
    int meters = (int)std::lround(range);
    bool guest = Guest(c);
    if (want[JBones]) FindBones();
    Vec3 me = un::Position(c.player);
    std::vector<Found> found;
    int seen = 0, inRange = 0, guestSkipped = 0, notDropped = 0, off = 0;
    int why[WCount] = {};
    bool anyPickups = false;
    for (int k = 0; k < JCount; ++k) anyPickups = anyPickups || (k != JBodies && want[k]);
    if (anyPickups) {
        for (Object* p : un::FindAll(R.pickup)) {
            ++seen;
            int k = JunkOf(un::Val<int>(p, R.pItem, -1));
            if (k < 0 || !want[k]) continue;
            if (Flag(p, R.pInfinite) || Flag(p, R.pCollected) || Flag(p, R.pDestroying) || Flag(p, R.pPending) || Flag(p, R.pForced)) continue;
            if (Flag(p, R.pOwnedDestroy) || Flag(p, R.pOwnedHide)) continue;
            if (un::Dist(un::Position(p), me) > range) continue;
            if (!un::Enabled(p)) {
                ++off;
                continue;
            }
            ++inRange;
            bool special = false;
            for (Class* s : R.skipPickups)
                if (IsA(p, s)) special = true;
            if (special) {
                ++why[WSaved];
                continue;
            }
            Why w = Kept(p);
            if (w != WNone) {
                ++why[w];
                continue;
            }
            bool scene = false;
            bool net = Networked(p, scene);
            if (k == JItems && (!net || scene)) {
                ++notDropped;
                continue;
            }
            if (guest && !net) {
                ++guestSkipped;
                continue;
            }
            found.push_back({p, k});
        }
    }
    bool bodiesNeedHost = want[JBodies] && guest;
    if (want[JBodies] && !guest) FindBodies(c, range, found);
    LOG("clean up: %d pickups checked, %d picked kinds within %d m, %d to remove, kept: storage %d, building %d, held %d, special %d, "
        "not dropped %d, guest %d, switched off %d",
        seen, inRange, meters, (int)found.size(), why[WStorage], why[WBuild], why[WHeld], why[WSaved], notDropped, guestSkipped, off);
    if (found.empty()) {
        std::string msg = "Nothing to clean up within " + std::to_string(meters) + " m";
        if (guestSkipped > 0) msg += ". " + std::to_string(guestSkipped) + " things there can only be removed by the host";
        if (bodiesNeedHost) msg += ". Dead bodies can only be removed by the host";
        if (!guest && (want[JLogs] || want[JParts])) msg += ". Logs that are part of a building stay, Remove piece in front takes those out";
        Note(msg);
        return;
    }
    if (!EnsureBackup()) return;
    int counts[JCount] = {};
    int failed = 0;
    for (const Found& f : found) {
        if (!un::Alive(f.o)) continue;
        bool ok = false;
        if (f.kind == JBodies) {
            un::Call(R.removeActor, nullptr, {f.o}, &ok);
        } else {
            if (Flag(f.o, R.pDestroying) || Flag(f.o, R.pPending) || Flag(f.o, R.pCollected)) continue;
            bool fake = false;
            un::Call(R.pClearOut, f.o, {&fake}, &ok);
        }
        if (ok) ++counts[f.kind];
        else ++failed;
    }
    int removed = 0;
    for (int k = 0; k < JCount; ++k) removed += counts[k];
    LOG("clean up: removed %d (logs %d, log pieces %d, sticks %d, stones %d, bones %d, other %d, bodies %d), %d failed", removed,
        counts[JLogs], counts[JParts], counts[JSticks], counts[JStones], counts[JBones], counts[JItems], counts[JBodies], failed);
    if (removed <= 0) {
        Note("Could not remove anything within " + std::to_string(meters) + " m");
        return;
    }
    std::string msg = (guest ? "Asked the host to remove " : "Removed ") + Counted(counts) + " within " + std::to_string(meters) + " m";
    if (guestSkipped > 0) msg += ". " + std::to_string(guestSkipped) + " more can only be removed by the host";
    if (bodiesNeedHost) msg += ". Dead bodies can only be removed by the host";
    Note(msg);
}

Method* StaticM(Class* c, const char* name, int args) {
    if (!c) return nullptr;
    Method* m = il2::FindStaticMethod(c, name, args);
    if (!m) un::Missing((std::string(il2::ClassName(c)) + "." + name).c_str());
    return m;
}

int EnumOr(Class* c, const char* name, int fallback) {
    if (!c) return fallback;
    long long v = il2::EnumValue(c, name, LLONG_MIN);
    return v == LLONG_MIN ? fallback : (int)v;
}

void ResolveGroups() {
    R.group = un::C(kSons, "Sons.Inventory", "InWorldLayoutItemGroup");
    if (R.group) {
        R.gItem = un::F(R.group, "_itemId");
        R.gMax = un::F(R.group, "_maxAmount");
        R.gTransfer = un::F(R.group, "_transferAmount");
        R.gStorage = un::F(R.group, "_storage");
        R.gBlock = un::F(R.group, "_blockAddItemInteraction");
        R.gDisable = un::F(R.group, "_disableInteraction");
        R.gUi = un::F(R.group, "_uiIsActive");
        R.gCollider = un::F(R.group, "_interactionCollider");
        R.gDrop = un::M(R.group, "Sons.Ai.Vail.Inventory.IVailDropTarget.TryAddItem", 2);
        R.gSpace = un::M(R.group, "GetAvailableSpace", 0);
        R.gRefresh = un::M(R.group, "RefreshInteractions", 1);
    }
    R.storage = un::C(kSons, "Sons.Inventory", "StructureStorage");
    R.controller = un::C(kSons, "Sons.Gameplay", "ItemStorageController");
    if (R.controller) {
        R.cHooks = un::F(R.controller, "_hookPoints");
        R.cArrow = un::F(R.controller, "_arrowMode");
        R.cAdd = un::M(R.controller, "TryAddItem", 1);
    }
    R.hook = un::C(kSons, "Sons.Gameplay", "ItemStorageHookPoint");
    if (R.hook) {
        R.hTemplates = un::F(R.hook, "_itemLayoutGroups");
        R.hGroup = un::F(R.hook, "_layoutItemGroup");
        R.hHasTemplate = un::M(R.hook, "HasLayoutGroupTemplateForItem", 1);
        R.hCreate = un::M(R.hook, "CreateLayoutGroupForItem", 1);
        R.hSet = un::M(R.hook, "Set", 1);
    }
    R.rack = un::C(kSons, "Sons.Crafting.Structures", "DryingRackScrewStructure");
    if (R.rack) {
        R.rHooks = un::F(R.rack, "_hookPoints");
        R.rDrop = un::M(R.rack, "Sons.Ai.Vail.Inventory.IVailDropTarget.TryAddItem", 2);
    }
    R.iScrew = un::C(kSons, "Sons.Crafting.Structures", "IScrewStructure");
    R.instance = un::C(kSons, "Sons.Inventory", "ItemInstance");
    if (R.instance) R.instCtor = un::M(R.instance, ".ctor", std::vector<std::string>{"System.Int32"});
    R.resources = un::C("UnityEngine.CoreModule", "UnityEngine", "Resources");
    R.allAssets = StaticM(R.resources, "FindObjectsOfTypeAll", 1);
    R.colBounds = un::E.collider ? un::M(un::E.collider, "get_bounds", 0) : nullptr;
    R.fromId = un::E.object ? il2::FindStaticMethod(un::E.object, "FindObjectFromInstanceID", 1) : nullptr;
    if (!R.fromId) un::Missing("Object.FindObjectFromInstanceID");
}

void ResolveInput() {
    R.localPlayer = un::C(kSons, "TheForest.Utils", "LocalPlayer");
    if (R.localPlayer) {
        R.lpCamTr = un::F(R.localPlayer, "_mainCamTr");
        R.lpCarry = un::F(R.localPlayer, "_carryBody");
        if (R.lpCarry.isStatic) R.lpCarry = Fld{};
    }
    R.inputSystem = un::C("Sons.Input", "Sons.Input", "InputSystem");
    if (R.inputSystem) R.inMapping = un::F(R.inputSystem, "_sonsInputMapping");
    R.mapping = un::C("Sons.Input", "Sons.Input", "SonsInputMapping");
    if (R.mapping) R.mpPlace = un::F(R.mapping, "m_default_Place");
    R.inputAction = un::C("Unity.InputSystem", "UnityEngine.InputSystem", "InputAction");
    if (R.inputAction) R.pressed = un::M(R.inputAction, "get_triggered", 0);
    if (!R.inMapping.isStatic) R.inMapping = Fld{};
}

void ResolveCleanup() {
    R.pickup = un::C(kSons, "Sons.Gameplay", "PickUp");
    if (R.pickup) {
        R.pItem = un::F(R.pickup, "_itemId");
        R.pInfinite = un::F(R.pickup, "_infinite");
        R.pCollected = un::F(R.pickup, "_isCollected");
        R.pDestroying = un::F(R.pickup, "_isBeingDestroyed");
        R.pPending = un::F(R.pickup, "_pendingDestroyThroughBolt");
        R.pForced = un::F(R.pickup, "_forceDisabled");
        R.pOwnedDestroy = un::F(R.pickup, "_destroyIfAlreadyOwned");
        R.pOwnedHide = un::F(R.pickup, "_hideIfAlreadyOwned");
        R.pClearOut = un::M(R.pickup, "ClearOut", 1);
    }
    R.skipPickups.clear();
    for (const char* n : {"StoryPickUp", "DroppedInventoryItemsPickup", "ZiplinePickup", "RadioPickup", "ActionCameraPickup", "GatherablePickup",
                          "AlternatingPickUp"})
        if (Class* k = un::C(kSons, "Sons.Gameplay", n)) R.skipPickups.push_back(k);
    R.boltEntity = un::C("bolt", "", "BoltEntity");
    if (R.boltEntity) {
        R.beAttached = un::M(R.boltEntity, "get_isAttached", 0);
        R.beScene = un::M(R.boltEntity, "get_isSceneObject", 0);
    }
    R.node = un::C(kSons, "Sons.Crafting.Structures", "StructureCraftingNode");
    R.ghost = un::C(kBuild, "Construction", "FreeFormGhostPrefab");
    R.element = un::C(kBuild, "Construction", "StructureElement");
    R.iStructure = un::C(kBuild, "Construction", "IStructure");
    R.held = un::C(kSons, "TheForest.Items.Special", "HeldOnlyItemController");
    R.saver = un::C(kSons, "Sons.Inventory", "WorldItemSaver");
    R.hookBase = un::C(kSons, "Sons.Gameplay", "ItemHookPoint");
    R.cooking = un::C(kSons, "Sons.Gameplay.Cooking", "CookingSurface");

    R.itemManager = un::C(kItems, "Sons.Items.Core", "ItemDatabaseManager");
    if (R.itemManager) {
        R.imInstance = un::F(R.itemManager, "_instance");
        if (!R.imInstance.isStatic) R.imInstance = Fld{};
        R.getItems = il2::FindStaticMethod(R.itemManager, "get_Items", 0);
    }
    R.itemDb = un::C(kItems, "Sons.Items.Core", "ItemDatabase");
    if (R.itemDb) R.idbItems = un::F(R.itemDb, "_itemDataList");
    R.itemData = un::C(kItems, "Sons.Items.Core", "ItemData");
    if (R.itemData) {
        R.idId = un::F(R.itemData, "_id");
        R.idName = un::F(R.itemData, "_name");
    }

    R.actorManager = un::C(kVail, "Sons.Ai.Vail", "VailActorManager");
    if (R.actorManager) {
        R.mgrInstance = un::F(R.actorManager, "_instance");
        if (!R.mgrInstance.isStatic) R.mgrInstance = Fld{};
        R.mgrActive = un::F(R.actorManager, "_activeActors");
        if (R.mgrActive.isStatic) R.mgrActive = Fld{};
        R.removeActor = StaticM(R.actorManager, "RemoveActor", 1);
    }
    R.actor = un::C(kVail, "Sons.Ai.Vail", "VailActor");
    if (R.actor) {
        R.acType = un::F(R.actor, "_id");
        R.acDead = un::F(R.actor, "_isDead");
        R.acBurning = un::F(R.actor, "_isBodyBurning");
        R.acHeli = un::F(R.actor, "_helicopterHeld");
    }
    R.vailTypes = un::C(kVail, "Sons.Ai.Vail", "VailTypes");
    if (R.vailTypes) {
        R.actorClass = StaticM(R.vailTypes, "GetActorClass", 1);
        R.friendly = il2::FindStaticMethod(R.vailTypes, "IsPlayerFriendly", 1);
    }
    R.typeIds = un::C(kVail, "Sons.Ai.Vail", "VailActorTypeId");
    R.classIds = un::C(kVail, "Sons.Ai.Vail", "VailActorClassId");
    R.robby = EnumOr(R.typeIds, "Robby", 9);
    R.virginia = EnumOr(R.typeIds, "Virginia", 10);
    R.cannibal = EnumOr(R.classIds, "Cannibal", 1);
    R.creepy = EnumOr(R.classIds, "Creepy", 2);
    R.animal = EnumOr(R.classIds, "Animal", 3);
    R.carryBody = un::C(kSons, "Sons.Gameplay.CarryBody", "CarryBody");
    if (R.carryBody) {
        R.cbActor = un::F(R.carryBody, "_deadBodyActor");
        R.carrying = un::M(R.carryBody, "IsCarryingBody", 0);
    }

    R.setup = un::C("Sons.Gameplay.GameSetup", "Sons.Gameplay.GameSetup", "GameSetupManager");
    R.saves = un::C("Sons.Save", "Sons.Save", "SaveGameManager");
    R.coop = un::C("Sons.Multiplayer", "Sons.Multiplayer", "CoopSaveUtils");
    R.saveType = StaticM(R.setup, "GetSaveGameType", 0);
    R.gameId = StaticM(R.setup, "GetGameId", 0);
    R.slotForGuid = un::M(R.coop, "GetSaveIdForGuid", std::vector<std::string>{"Sons.Save.SaveGameType", "System.String"});
    R.slotFolder = un::M(R.saves, "GetSaveFolderForId", std::vector<std::string>{"Sons.Save.SaveGameType", "System.Int32"});
}

bool Resolve(std::string& err) {
    ResolveGroups();
    ResolveInput();
    ResolveCleanup();
    bool groups = R.group && R.gItem && R.gMax && R.gStorage && R.gDrop && R.gSpace && un::E.findObjectsOfType;
    bool view = R.lpCamTr || un::E.camMain;
    canFree = groups && R.gTransfer && R.gBlock && R.gDisable && R.gUi && R.gRefresh && view && un::E.raycast && R.fromId &&
              un::E.compGetComponentInParent;
    canFill = groups && view && R.colBounds && un::E.raycast;
    canBackup = R.saveType && R.gameId && R.slotForGuid && R.slotFolder;
    canClear = R.pickup && R.pItem && R.pInfinite && R.pCollected && R.pDestroying && R.pPending && R.pClearOut && un::E.findObjectsOfType &&
               un::E.compGetComponentInParent && canBackup;
    canBodies = canClear && R.mgrInstance && R.mgrActive && R.acType && R.acDead && R.removeActor && R.actorClass;
    if (canFill)
        for (int id : kSeedIds) AddId(id);
    LOG("storage parts: free fill %d (game add key %d), fill %d (shelves %d, drying racks %d, prefab scan %d), clean up %d (bodies %d, "
        "item names %d)",
        canFree, R.pressed && R.inMapping && R.mpPlace ? 1 : 0, canFill,
        R.controller && R.cHooks && R.hGroup && R.hHasTemplate && R.hCreate && R.hSet ? 1 : 0, R.rack && R.rDrop ? 1 : 0,
        R.allAssets ? 1 : 0, canClear, canBodies, R.idId && R.idName && (R.idbItems || R.getItems) ? 1 : 0);
    if (!canFree && !canFill && !canClear) {
        err = "the game's storage functions were not found";
        return false;
    }
    return true;
}

bool IsJunkId(const std::string& id) {
    for (const char* k : kJunkIds)
        if (id == k) return true;
    return false;
}

bool Supported(const std::string& id) {
    if (id == "free_fill") return canFree;
    if (id == "fill_storage" || id == "fill_pick") return canFill;
    if (id.rfind(kSlotPrefix, 0) == 0) return canFill;
    if (id == "clean_up" || id == "cleanup_pick" || id == "clear_logs_range") return canClear;
    if (id == "cu_bodies") return canBodies;
    if (IsJunkId(id)) return canClear;
    return false;
}

void Tick(const Ctx& c) {
    StepFree(c);
    StepList(c);
}

bool Action(const std::string& id, const Ctx& c) {
    if (id == "clean_up") {
        if (canClear) CleanUp(c);
        return true;
    }
    if (id == "fill_storage") {
        if (canFill) Fill(c);
        return true;
    }
    return false;
}

void Release(const Ctx&) {
    ReleaseBlocks();
    SavePicks();
    keyWas = false;
    nextLook = 0;
    nextPrune = 0;
    idScans = 0;
    worldSince = -1;
    nextPublish = 0;
}

void Wire(core::Model& m, std::mutex& lock) {
    model = &m;
    modelLock = &lock;
    m.lists.erase(std::remove_if(m.lists.begin(), m.lists.end(), [](const core::ListPage& lp) { return lp.page == kOldPage; }), m.lists.end());
    slotIds.assign((size_t)kSlots, 0);
    slotNames.assign((size_t)kSlots, std::string());
    slotCats.assign((size_t)kSlots, std::string());
    slotKeys.clear();
    for (int i = 0; i < kSlots; ++i) slotKeys.push_back(kSlotPrefix + std::to_string(i));
    slotAt.assign((size_t)kSlots, SIZE_MAX);
    slotsBuilt = false;
    LoadPicks();
    for (int i = 0; i < kSlots; ++i) {
        Feature* f = SlotFeature(i);
        if (!f) continue;
        f->group.clear();
        f->on = false;
        if (canFill) f->apply = [i](Feature& x) { OnPick(i, x.on); };
    }
}

}

const Group& StorageGroup() {
    static Group g{"Storage", &Resolve, &Supported, &Tick, &Action, &Release, &Wire, nullptr};
    return g;
}

}
