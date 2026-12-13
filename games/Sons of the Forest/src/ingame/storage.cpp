#include "ingame/cheats.h"
#include "ingame/log.h"
#include "ingame/patch.h"
#include <windows.h>
#include <shlobj.h>
#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <mutex>
#include <string>
#include <system_error>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

namespace sotf {

namespace {

namespace fs = std::filesystem;

using core::Item;
using il2::Class;
using il2::Method;
using il2::Object;
using un::Fld;
using un::Vec3;

const char* kSons = "Sons";
const char* kPage = "fill_storage";
const int kLogId = 78;
const int kFishId = 436;
const int kSeedIds[] = {78, 392, 640, 436};
const float kReach = 6.0f;
const float kNear = 15.0f;
const float kCandidate = 10.0f;
const float kPad = 0.25f;
const double kScanEvery = 0.75;
const double kIdsEvery = 15.0;
const double kIdsLater = 120.0;
int idScans = 0;
const double kPublishEvery = 2.0;
const int kArrowCap = 500;
const std::vector<std::string> kCats = {"Weapons", "Ammo", "Weapon mods", "Clothing & armor", "Food & medicine", "Resources", "Tools", "Other"};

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
    Fld gItem, gMax, gTransfer, gStorage, gBlock, gDisable, gUi, gCollider;
    Fld cHooks, cArrow;
    Fld hTemplates, hGroup;
    Fld rHooks;
    Fld pItem, pInfinite, pCollected, pDestroying, pPending, pForced;
    Fld lpCamTr, inMapping, mpPlace;
    Method *gDrop = nullptr, *gSpace = nullptr, *gRefresh = nullptr;
    Method* cAdd = nullptr;
    Method *hHasTemplate = nullptr, *hCreate = nullptr, *hSet = nullptr;
    Method* rDrop = nullptr;
    Method* instCtor = nullptr;
    Method* pClearOut = nullptr;
    Method* beAttached = nullptr;
    Method* pressed = nullptr;
    Method* allAssets = nullptr;
    Method* colBounds = nullptr;
    Method *saveType = nullptr, *gameId = nullptr, *slotForGuid = nullptr, *slotFolder = nullptr;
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
    int added = 0;
};

bool canFree = false, canFill = false, canClear = false, canBackup = false;
core::Model* model = nullptr;
std::mutex* modelLock = nullptr;
std::mutex qLock;
std::vector<std::string> fills;

patch::ForcedMany<uint8_t> blocked;
double nextScan = 0;
bool keyWas = false;

std::unordered_set<int> ids;
bool idsChanged = false;
double nextIds = 0;
double nextPublish = 0;
size_t lastItemsSize = SIZE_MAX, lastWorldSize = SIZE_MAX;
std::unordered_map<int, std::string> names;

bool backedUp = false;
std::string backedKey;

int ParseId(const std::string& s) {
    int v = 0;
    auto r = std::from_chars(s.data(), s.data() + s.size(), v);
    return r.ec == std::errc() ? v : 0;
}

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

bool IsStorage(Object* g) { return g && il2::ClassOf(g) == R.group && un::Alive(un::Ref(g, R.gStorage)); }

int Space(Object* g) { return R.gSpace ? un::CallInt(R.gSpace, g, {}, 0) : 0; }

int Drop(Object* target, Method* m, int id, int count) {
    if (!m || count <= 0) return 0;
    return std::max(0, un::CallInt(m, target, {&id, &count}, 0));
}

bool Guest(const Ctx& c) { return c.session == core::Session::Client; }

void Refresh(Object* g);

void ReleaseBlocks() {
    std::vector<Object*> active;
    if (R.gUi)
        for (auto& [id, e] : blocked.items) {
            Object* g = il2::Pinned(e.h);
            if (g && un::Alive(g) && un::Val<uint8_t>(g, R.gUi) != 0) active.push_back(g);
        }
    if (R.gBlock) patch::ReleaseAll<uint8_t>(blocked, R.gBlock);
    else blocked.items.clear();
    for (Object* g : active)
        if (un::Alive(g) && (!R.gBlock || un::Val<uint8_t>(g, R.gBlock) == 0)) Refresh(g);
}

void Refresh(Object* g) {
    if (!R.gRefresh) return;
    bool off = false, on = true;
    un::Call(R.gRefresh, g, {&off});
    un::Call(R.gRefresh, g, {&on});
}

void Prune() {
    for (auto it = blocked.items.begin(); it != blocked.items.end();) {
        if (un::Alive(il2::Pinned(it->second.h))) {
            ++it;
            continue;
        }
        il2::Unpin(it->second.h);
        it = blocked.items.erase(it);
    }
}

void ScanNear(const Ctx& c) {
    Prune();
    Vec3 me = un::Position(c.player);
    for (Object* g : un::FindAll(R.group)) {
        if (!IsStorage(g) || un::Dist(un::Position(g), me) > kNear) continue;
        auto it = blocked.items.find(un::InstanceId(g));
        bool mine = it != blocked.items.end();
        uint8_t cur = un::Val<uint8_t>(g, R.gBlock);
        if (!mine && cur != 0) continue;
        if (mine && it->second.orig != 0) continue;
        patch::ForceOne<uint8_t>(g, R.gBlock, 1, blocked);
        if (cur == 0 && un::Val<uint8_t>(g, R.gUi) != 0) Refresh(g);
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
        nextScan = 0;
        return;
    }
    if (c.now >= nextScan) {
        nextScan = c.now + kScanEvery;
        ScanNear(c);
    }
    if (!AddPressed(c)) return;
    if (Object* g = ActiveGroup(c)) FreeAdd(g);
}

Outcome FillGroup(Object* g, int id) {
    Outcome r;
    if (un::Val<int>(g, R.gItem) != id) return r;
    r.accepted = true;
    r.added = Drop(g, R.gDrop, id, Space(g));
    return r;
}

int TemplateMax(Object* hook, int id) {
    for (Object* t : il2::ListItems(un::Ref(hook, R.hTemplates)))
        if (t && un::Val<int>(t, R.gItem) == id) return std::max(0, un::Val<int>(t, R.gMax));
    return 0;
}

Object* NewInstance(int id) {
    if (!R.instance || !R.instCtor) return nullptr;
    Object* inst = il2::New(R.instance);
    if (!inst) return nullptr;
    bool ok = false;
    un::Call(R.instCtor, inst, {&id}, &ok);
    return ok ? inst : nullptr;
}

Outcome FillController(const Ctx& c, Object* ctl, int id) {
    Outcome r;
    std::vector<Object*> hooks = il2::ListItems(un::Ref(ctl, R.cHooks));
    bool arrow = un::Val<uint8_t>(ctl, R.cArrow) != 0;
    int cap = 0;
    for (Object* hook : hooks) {
        if (!un::Alive(hook)) continue;
        Object* g = un::Ref(hook, R.hGroup);
        if (un::Alive(g)) {
            if (un::Val<int>(g, R.gItem) != id) continue;
            r.accepted = true;
            if (arrow) {
                cap += std::max(0, Space(g));
                continue;
            }
            r.added += Drop(g, R.gDrop, id, Space(g));
            continue;
        }
        if (!R.hHasTemplate || !un::CallBool(R.hHasTemplate, hook, {&id})) continue;
        r.accepted = true;
        if (arrow) {
            cap += TemplateMax(hook, id);
            continue;
        }
        if (!R.hCreate || !R.hSet) continue;
        Object* ng = un::Call(R.hCreate, hook, {&id});
        if (!un::Alive(ng)) continue;
        bool ok = false;
        un::Call(R.hSet, hook, {ng}, &ok);
        if (!ok || !un::Alive(un::Ref(ng, R.gStorage))) continue;
        r.added += Drop(ng, R.gDrop, id, Space(ng));
    }
    if (arrow && r.accepted && R.cAdd) {
        cap = Guest(c) ? std::min(cap, kArrowCap) : kArrowCap;
        for (int i = 0; i < cap; ++i) {
            Object* inst = NewInstance(id);
            if (!inst || !un::CallBool(R.cAdd, ctl, {inst})) break;
            ++r.added;
        }
    }
    return r;
}

Outcome FillRack(Object* rack, int id) {
    Outcome r;
    if (id != kFishId || !R.rDrop) return r;
    r.accepted = true;
    int n = (int)il2::ListItems(un::Ref(rack, R.rHooks)).size();
    r.added = Drop(rack, R.rDrop, id, n);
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

void Fill(const Ctx& c, int id) {
    if (!c.inWorld || !c.player) {
        Note("Load a save first");
        return;
    }
    if (Guest(c) && !c.cheats) {
        Note("The host has cheats switched off");
        return;
    }
    std::string name = NameOf(id);
    Candidate cd;
    if (id <= 0 || !Pick(c, cd)) {
        Note("Look at a storage first (within 6 m)");
        return;
    }
    Outcome r;
    if (cd.kind == Kind::Group) {
        Object* ctl = R.controller ? un::CompInParent(cd.o, R.controller) : nullptr;
        r = ctl ? FillController(c, ctl, id) : FillGroup(cd.o, id);
    } else if (cd.kind == Kind::Controller) {
        r = FillController(c, cd.o, id);
    } else {
        r = FillRack(cd.o, id);
    }
    if (!r.accepted) {
        Note("That storage cannot hold " + name);
        return;
    }
    if (r.added <= 0) {
        Note("That storage is already full");
        return;
    }
    WarnAchievementsOnce();
    LOG("storage: filled with %d x item %d%s", r.added, id, Guest(c) ? " (asked the host)" : "");
    if (Guest(c)) Note("Asked the host to put " + std::to_string(r.added) + " " + name + " in the storage");
    else Note("Filled the storage with " + std::to_string(r.added) + " " + name);
}

void RunFills(const Ctx& c) {
    std::vector<std::string> todo;
    {
        std::lock_guard<std::mutex> g(qLock);
        todo.swap(fills);
    }
    for (const std::string& s : todo) Fill(c, ParseId(s));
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

void PublishList() {
    if (!canFill || !model || !modelLock) return;
    std::unique_lock<std::mutex> g(*modelLock, std::try_to_lock);
    if (!g.owns_lock()) return;
    if (!idsChanged && model->items.size() == lastItemsSize && model->worldItems.size() == lastWorldSize) return;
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
            x.real = true;
            if (std::find(kCats.begin(), kCats.end(), x.category) == kCats.end()) x.category = "Other";
        } else {
            if (catalog) continue;
            x.id = sid;
            x.name = "Item " + sid;
            x.category = "Other";
        }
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
    std::vector<std::string> cats;
    for (const std::string& cat : kCats)
        for (const Item& it : items)
            if (it.category == cat) {
                cats.push_back(cat);
                break;
            }
    for (core::ListPage& lp : model->lists) {
        if (lp.page != kPage) continue;
        lp.items = std::move(items);
        lp.categories = std::move(cats);
        break;
    }
    idsChanged = false;
    lastItemsSize = model->items.size();
    lastWorldSize = model->worldItems.size();
}

void StepList(const Ctx& c) {
    if (!canFill) return;
    if (c.inWorld && c.now >= nextIds) {
        nextIds = c.now + (idScans < 3 ? kIdsEvery : kIdsLater);
        ++idScans;
        ScanIds();
    }
    if (c.now >= nextPublish) {
        nextPublish = c.now + kPublishEvery;
        PublishList();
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
        fs::path root = fs::path(base) / L"save-backups" / (std::wstring(L"ClearLogs") + stamp);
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
        LOG("clear logs: the save could not be backed up, nothing was removed");
        Note("Could not back up your save, so no logs were removed");
        return false;
    }
    if (saved == Saved::Done) LOG("clear logs: save backed up to %s", Narrow(where).c_str());
    else LOG("clear logs: this game has no save yet, nothing to back up");
    if (saved == Saved::Done || key != "unsaved") {
        backedUp = true;
        backedKey = key;
    }
    return true;
}

bool Flag(Object* o, const Fld& f) { return un::Val<uint8_t>(o, f, 0) != 0; }

bool InsideStorage(Object* p) {
    for (Class* k : {R.group, R.controller, R.storage, R.rack})
        if (k && un::CompInParent(p, k)) return true;
    return false;
}

bool Networked(Object* p) {
    if (!R.boltEntity || !R.beAttached) return false;
    Object* be = un::CompInParent(p, R.boltEntity);
    return be && un::CallBool(R.beAttached, be);
}

void ClearLogs(const Ctx& c) {
    if (!c.inWorld || !c.player) {
        Note("Load a save first");
        return;
    }
    float range = std::clamp(c.s.Value("clear_logs_range", 30.0f), 5.0f, 200.0f);
    Vec3 me = un::Position(c.player);
    bool guest = Guest(c);
    std::vector<Object*> logs;
    int skipped = 0;
    for (Object* p : un::FindAll(R.pickup)) {
        if (un::Val<int>(p, R.pItem, -1) != kLogId || !un::Enabled(p)) continue;
        if (Flag(p, R.pInfinite) || Flag(p, R.pCollected) || Flag(p, R.pDestroying) || Flag(p, R.pPending) || Flag(p, R.pForced)) continue;
        if (un::Dist(un::Position(p), me) > range || InsideStorage(p)) continue;
        if (guest && !Networked(p)) {
            ++skipped;
            continue;
        }
        logs.push_back(p);
    }
    int meters = (int)std::lround(range);
    if (logs.empty()) {
        Note("No loose logs within " + std::to_string(meters) + " m");
        return;
    }
    if (!EnsureBackup()) return;
    int removed = 0;
    for (Object* p : logs) {
        if (!un::Alive(p)) continue;
        bool fake = false, ok = false;
        un::Call(R.pClearOut, p, {&fake}, &ok);
        if (ok) ++removed;
    }
    LOG("clear logs: %d of %d removed within %d m, %d skipped", removed, (int)logs.size(), meters, skipped);
    Note("Removed " + std::to_string(removed) + (removed == 1 ? " log" : " logs") + " within " + std::to_string(meters) + " m");
}

Method* StaticM(Class* c, const char* name, int args) {
    if (!c) return nullptr;
    Method* m = il2::FindStaticMethod(c, name, args);
    if (!m) un::Missing((std::string(il2::ClassName(c)) + "." + name).c_str());
    return m;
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
    R.instance = un::C(kSons, "Sons.Inventory", "ItemInstance");
    if (R.instance) R.instCtor = un::M(R.instance, ".ctor", std::vector<std::string>{"System.Int32"});
    R.resources = un::C("UnityEngine.CoreModule", "UnityEngine", "Resources");
    R.allAssets = StaticM(R.resources, "FindObjectsOfTypeAll", 1);
    R.colBounds = un::E.collider ? un::M(un::E.collider, "get_bounds", 0) : nullptr;
}

void ResolveInput() {
    R.localPlayer = un::C(kSons, "TheForest.Utils", "LocalPlayer");
    if (R.localPlayer) R.lpCamTr = un::F(R.localPlayer, "_mainCamTr");
    R.inputSystem = un::C("Sons.Input", "Sons.Input", "InputSystem");
    if (R.inputSystem) R.inMapping = un::F(R.inputSystem, "_sonsInputMapping");
    R.mapping = un::C("Sons.Input", "Sons.Input", "SonsInputMapping");
    if (R.mapping) R.mpPlace = un::F(R.mapping, "m_default_Place");
    R.inputAction = un::C("Unity.InputSystem", "UnityEngine.InputSystem", "InputAction");
    if (R.inputAction) R.pressed = un::M(R.inputAction, "get_triggered", 0);
    if (!R.inMapping.isStatic) R.inMapping = Fld{};
}

void ResolveLogs() {
    R.pickup = un::C(kSons, "Sons.Gameplay", "PickUp");
    if (R.pickup) {
        R.pItem = un::F(R.pickup, "_itemId");
        R.pInfinite = un::F(R.pickup, "_infinite");
        R.pCollected = un::F(R.pickup, "_isCollected");
        R.pDestroying = un::F(R.pickup, "_isBeingDestroyed");
        R.pPending = un::F(R.pickup, "_pendingDestroyThroughBolt");
        R.pForced = un::F(R.pickup, "_forceDisabled");
        R.pClearOut = un::M(R.pickup, "ClearOut", 1);
    }
    R.boltEntity = un::C("bolt", "", "BoltEntity");
    if (R.boltEntity) R.beAttached = un::M(R.boltEntity, "get_isAttached", 0);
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
    ResolveLogs();
    bool groups = R.group && R.gItem && R.gMax && R.gStorage && R.gDrop && R.gSpace && un::E.findObjectsOfType;
    bool view = R.lpCamTr || un::E.camMain;
    canFree = groups && R.gTransfer && R.gBlock && R.gDisable && R.gUi && R.gRefresh && view;
    canFill = groups && view && R.colBounds && un::E.raycast;
    canBackup = R.saveType && R.gameId && R.slotForGuid && R.slotFolder;
    canClear = R.pickup && R.pItem && R.pInfinite && R.pCollected && R.pDestroying && R.pPending && R.pClearOut && un::E.findObjectsOfType &&
               canBackup;
    LOG("storage parts: free fill %d (game add key %d), fill %d (shelves %d, drying racks %d, prefab scan %d), clear logs %d", canFree,
        R.pressed && R.inMapping && R.mpPlace ? 1 : 0, canFill,
        R.controller && R.cHooks && R.hGroup && R.hHasTemplate && R.hCreate && R.hSet ? 1 : 0, R.rack && R.rDrop ? 1 : 0,
        R.allAssets ? 1 : 0, canClear);
    if (!canFree && !canFill && !canClear) {
        err = "the game's storage functions were not found";
        return false;
    }
    return true;
}

bool Supported(const std::string& id) {
    if (id == "free_fill") return canFree;
    if (id == "fill_storage") return canFill;
    if (id == "clear_logs" || id == "clear_logs_range") return canClear;
    return false;
}

void Tick(const Ctx& c) {
    StepFree(c);
    StepList(c);
    if (!c.inWorld || !c.player) {
        std::vector<std::string> todo;
        {
            std::lock_guard<std::mutex> g(qLock);
            todo.swap(fills);
        }
        if (!todo.empty()) Note("Load a save first");
        return;
    }
    if (canFill) RunFills(c);
}

bool Action(const std::string& id, const Ctx& c) {
    if (id == "clear_logs") {
        if (canClear) ClearLogs(c);
        return true;
    }
    return id == "fill_storage";
}

void Release(const Ctx&) {
    ReleaseBlocks();
    {
        std::lock_guard<std::mutex> g(qLock);
        fills.clear();
    }
    keyWas = false;
    nextScan = 0;
    nextIds = 0;
    idScans = 0;
    nextPublish = 0;
}

void Wire(core::Model& m, std::mutex& lock) {
    model = &m;
    modelLock = &lock;
    if (!canFill) return;
    core::ListPage lp;
    lp.page = kPage;
    lp.action = "Fill";
    lp.empty = "Walk up to a storage to fill this list";
    lp.maxAmount = 1;
    lp.categories = kCats;
    lp.run = [](const Item& it, int) {
        std::lock_guard<std::mutex> g(qLock);
        if (fills.size() < 8) fills.push_back(it.id);
    };
    for (core::ListPage& x : m.lists)
        if (x.page == kPage) {
            x = std::move(lp);
            return;
        }
    m.lists.push_back(std::move(lp));
}

}

const Group& StorageGroup() {
    static Group g{"Storage", &Resolve, &Supported, &Tick, &Action, &Release, &Wire, nullptr};
    return g;
}

}
