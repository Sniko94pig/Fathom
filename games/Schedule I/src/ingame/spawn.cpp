#include "ingame/cheats.h"
#include "ingame/log.h"
#include "ingame/overlay.h"
#include <windows.h>
#include <algorithm>
#include <cctype>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <memory>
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

const int kPerClick = 10;
const int kMaxPeople = 30;
const int kMaxAdd = 999;
const float kPi = 3.14159265f;

const char* kCats[] = {"Products", "Packaging", "Growing", "Tools", "Furniture", "Lights", "Cash",
                       "Consumables", "Equipment", "Ingredients", "Decoration", "Clothing", "Storage"};
const char* kQuality[] = {"Trash", "Poor", "Standard", "Premium", "Heavenly"};

struct Refs {
    Class *registry = nullptr, *inventory = nullptr, *goonPool = nullptr, *station = nullptr, *police = nullptr, *npc = nullptr,
          *building = nullptr, *texture = nullptr, *sprite = nullptr, *renderTexture = nullptr, *graphics = nullptr,
          *texture2d = nullptr, *imageConversion = nullptr, *productDef = nullptr, *productInst = nullptr, *iconMaker = nullptr,
          *employee = nullptr, *cartelDealer = nullptr, *goonClass = nullptr;
    Fld defName, defId, defCat, defIcon, defStack, stations, stPool, pAuto, nMovement, nBuilding, nVehicle, gSpawned, gLook, packs, packUnits;
    Method *allItems = nullptr, *getItem = nullptr, *canFit = nullptr, *addItem = nullptr, *pull = nullptr, *deactivate = nullptr,
           *spawnGoon = nullptr, *despawn = nullptr, *warp = nullptr, *exitBuilding = nullptr, *clearInv = nullptr, *setQuality = nullptr,
           *packIcon = nullptr, *dressGoon = nullptr, *setVisible = nullptr;
    Method *spriteTex = nullptr, *spriteRect = nullptr, *spritePacked = nullptr, *texW = nullptr, *texH = nullptr, *rtGet = nullptr,
           *rtRelease = nullptr, *rtActiveGet = nullptr, *rtActiveSet = nullptr, *blit = nullptr, *tex2dCtor = nullptr,
           *readPixels = nullptr, *encodePng = nullptr;
} R;

struct Avail {
    bool items = false, icons = false, police = false, goons = false, bring = false, packs = false, clear = false, dress = false;
} A;

struct Spawned {
    uint32_t h = 0;
    bool cop = false;
    bool autoOff = false;
    double dressAt = 0;
};

struct Face {
    std::string id;
    uint32_t h = 0;
};

core::Model* mdl = nullptr;
std::mutex* mlock = nullptr;
std::vector<core::Item> itemList;
bool itemsBuilt = false, itemsShown = false;
double nextItemTry = 0;
int itemTries = 0;
std::vector<core::Item> peopleShown;
double lastPeople = -10.0;
std::vector<Spawned> people;
std::vector<std::string> iconQueue;
size_t iconNext = 0;
bool iconsDone = false, iconDirMade = false;
int iconsTried = 0, iconsWritten = 0, iconsFresh = 0;
std::unordered_set<std::string> iconQueued;
int regCount = -1, regIcons = -1;
double nextRegCheck = 0;
std::vector<Face> faces;
size_t faceNext = 0;
int facesWritten = 0;
std::unordered_set<std::string> faceSeen, packIds;

bool Inst(const Fld& f) { return f && !f.isStatic; }

bool Is(Object* o, Class* parent) {
    Class* k = o ? il2::ClassOf(o) : nullptr;
    return k && parent && (k == parent || il2::IsSubclass(k, parent));
}

std::vector<std::string> ItemCats() {
    std::vector<std::string> c(std::begin(kCats), std::end(kCats));
    c.insert(c.begin() + 1, "Packaged");
    return c;
}

int QualityOf(const Ctx& c) { return std::clamp((int)std::lround(c.s.Value("product_quality", 3.0f)) - 1, 0, 4); }

bool SplitPack(const std::string& id, std::string& base, std::string& pack) {
    size_t cut = id.rfind("__");
    if (cut == std::string::npos || cut == 0) return false;
    std::string p = id.substr(cut + 2);
    if (!packIds.count(p)) return false;
    base = id.substr(0, cut);
    pack = p;
    return true;
}

std::string StrOf(Object* s) { return s ? il2::Str(s) : std::string(); }

std::string CatName(int c) { return c >= 0 && c < (int)(sizeof(kCats) / sizeof(kCats[0])) ? kCats[c] : "Other"; }

bool SafeFile(const std::string& id) {
    if (id.empty() || id.size() > 80) return false;
    for (char ch : id)
        if (!(std::isalnum((unsigned char)ch) || ch == '_' || ch == '-' || ch == '.' || ch == ' ')) return false;
    return id.front() != '.' && id.back() != '.' && id.back() != ' ';
}

std::wstring Wide(const std::string& s) {
    if (s.empty()) return {};
    int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0);
    std::wstring w(n, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), w.data(), n);
    return w;
}

bool Publish(std::vector<core::Item>& target, const std::vector<core::Item>& items, std::vector<std::string>* cats,
             const std::vector<std::string>& catList) {
    if (!mdl || !mlock) return false;
    std::unique_lock<std::mutex> g(*mlock, std::try_to_lock);
    if (!g.owns_lock()) return false;
    target = items;
    if (cats) *cats = catList;
    return true;
}

bool SameItems(const std::vector<core::Item>& a, const std::vector<core::Item>& b) {
    if (a.size() != b.size()) return false;
    for (size_t i = 0; i < a.size(); ++i)
        if (a[i].id != b[i].id || a[i].name != b[i].name || a[i].category != b[i].category) return false;
    return true;
}

Object* ItemDef(const std::string& id) {
    if (!R.getItem) return nullptr;
    Object* s = il2::NewString(id.c_str());
    Object* d = s ? un::Call(R.getItem, nullptr, {s}) : nullptr;
    return un::Alive(d) ? d : nullptr;
}

Object* IconOf(const std::string& id) {
    std::string base, pack;
    if (!SplitPack(id, base, pack)) {
        Object* def = ItemDef(id);
        return def ? un::Ref(def, R.defIcon) : nullptr;
    }
    Object* maker = R.packIcon ? Singleton(R.iconMaker) : nullptr;
    if (!maker) return nullptr;
    Object* a = il2::NewString(base.c_str());
    Object* b = il2::NewString(pack.c_str());
    bool quiet = true;
    Object* s = a && b ? un::Call(R.packIcon, maker, {a, b, &quiet}) : nullptr;
    return s && un::Alive(s) ? s : nullptr;
}

void AddPacks(Object* def, const core::Item& base, std::vector<core::Item>& out) {
    Object* arr = un::Ref(def, R.packs);
    size_t n = arr ? il2::Length(arr) : 0;
    for (size_t i = 0; i < n && i < 8; ++i) {
        Object* p = il2::At(arr, i);
        if (!un::Alive(p)) continue;
        std::string pid = StrOf(un::Ref(p, R.defId));
        if (pid.empty() || pid == "none" || pid.find("__") != std::string::npos) continue;
        std::string pname = StrOf(un::Ref(p, R.defName));
        int units = Inst(R.packUnits) ? un::Val<int>(p, R.packUnits, 0) : 0;
        packIds.insert(pid);
        core::Item it;
        it.id = base.id + "__" + pid;
        it.name = base.name + " (" + (pname.empty() ? pid : pname) + ")";
        it.category = "Packaged";
        it.hidden = base.hidden;
        if (units > 0) it.desc = "Each one holds " + std::to_string(units) + (units == 1 ? " unit" : " units");
        out.push_back(it);
        if (A.icons && SafeFile(it.id) && iconQueued.insert(it.id).second) {
            iconQueue.push_back(it.id);
            iconsDone = false;
        }
    }
}

int IconCount(const std::vector<Object*>& defs) {
    if (!Inst(R.defIcon)) return 0;
    int n = 0;
    for (Object* d : defs)
        if (un::Alive(d) && un::Alive(un::Ref(d, R.defIcon))) ++n;
    return n;
}

void BuildItems(double now) {
    if (itemsBuilt || now < nextItemTry || itemTries >= 30) return;
    ++itemTries;
    nextItemTry = now + 2.0;
    Object* reg = Singleton(R.registry);
    Object* list = reg && R.allItems ? un::Call(R.allItems, reg) : nullptr;
    std::vector<Object*> defs = il2::ListItems(list);
    if (defs.empty()) return;
    std::vector<core::Item> items, packed;
    std::unordered_map<std::string, bool> seen;
    for (Object* d : defs) {
        if (!un::Alive(d)) continue;
        std::string id = StrOf(un::Ref(d, R.defId));
        if (id.empty() || seen[id]) continue;
        seen[id] = true;
        if (id == "defaultweed" || (Inst(R.defIcon) && !un::Alive(un::Ref(d, R.defIcon)))) continue;
        std::string name = StrOf(un::Ref(d, R.defName));
        core::Item it;
        it.id = id;
        it.name = name.empty() ? id : name;
        it.category = CatName(un::Val<int>(d, R.defCat, -1));
        it.hidden = name.empty();
        items.push_back(it);
        if (A.icons && SafeFile(id) && iconQueued.insert(id).second) {
            iconQueue.push_back(id);
            iconsDone = false;
        }
        if (A.packs && Is(d, R.productDef)) AddPacks(d, it, packed);
    }
    items.insert(items.end(), packed.begin(), packed.end());
    regCount = (int)defs.size();
    regIcons = IconCount(defs);
    std::sort(items.begin(), items.end(), [](const core::Item& a, const core::Item& b) {
        if (a.category != b.category) return a.category < b.category;
        return a.name < b.name;
    });
    itemList = std::move(items);
    itemsBuilt = true;
    LOG("items: %d in the game", (int)itemList.size());
}

bool WriteBytes(const std::wstring& path, const void* data, size_t n) {
    std::wstring tmp = path + L".tmp";
    HANDLE h = CreateFileW(tmp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    DWORD written = 0;
    BOOL ok = WriteFile(h, data, (DWORD)n, &written, nullptr);
    CloseHandle(h);
    if (!ok || written != (DWORD)n || !MoveFileExW(tmp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING)) {
        DeleteFileW(tmp.c_str());
        return false;
    }
    return true;
}

bool SameNative(Object* a, Object* b) {
    if (!un::Alive(a) || !un::Alive(b)) return false;
    return il2::Get<void*>(a, un::E.cachedPtr.off) == il2::Get<void*>(b, un::E.cachedPtr.off);
}

bool ExportSprite(Object* sprite, const std::wstring& path) {
    if (!un::Alive(sprite)) return false;
    if (R.spritePacked && un::CallBool(R.spritePacked, sprite)) return false;
    Object* tex = un::Call(R.spriteTex, sprite);
    if (!un::Alive(tex)) return false;
    int tw = un::CallInt(R.texW, tex, {}, 0), th = un::CallInt(R.texH, tex, {}, 0);
    bool rok = false;
    Object* rbox = un::Call(R.spriteRect, sprite, {}, &rok);
    if (!rok || !rbox || tw <= 0 || th <= 0) return false;
    float rect[4] = {0, 0, 0, 0};
    void* rp = il2::Unbox(rbox);
    if (!rp) return false;
    std::memcpy(rect, rp, sizeof(rect));
    if (!(rect[2] > 1.0f) || !(rect[3] > 1.0f)) return false;
    float scale[2] = {rect[2] / (float)tw, rect[3] / (float)th};
    float offset[2] = {rect[0] / (float)tw, rect[1] / (float)th};
    int size = 64, depth = 0;
    Object* rt = un::Call(R.rtGet, nullptr, {&size, &size, &depth});
    if (!un::Alive(rt)) return false;
    Object* prev = un::Call(R.rtActiveGet, nullptr);
    bool blitted = false;
    un::Call(R.blit, nullptr, {tex, rt, scale, offset}, &blitted);
    un::Call(R.rtActiveSet, nullptr, {rt});
    bool active = SameNative(un::Call(R.rtActiveGet, nullptr), rt);
    Object* t2 = nullptr;
    bool made = false, wrote = false;
    if (blitted && active) {
        t2 = il2::New(R.texture2d);
        if (t2) un::Call(R.tex2dCtor, t2, {&size, &size}, &made);
    }
    if (made) {
        float area[4] = {0.0f, 0.0f, (float)size, (float)size};
        int zero = 0;
        bool read = false;
        un::Call(R.readPixels, t2, {area, &zero, &zero}, &read);
        Object* png = read ? un::Call(R.encodePng, nullptr, {t2}) : nullptr;
        size_t n = il2::Length(png);
        if (n >= 200) wrote = WriteBytes(path, il2::Data(png), n);
    }
    un::Call(R.rtActiveSet, nullptr, {un::Alive(prev) ? prev : nullptr});
    un::Call(R.rtRelease, nullptr, {rt});
    if (made) un::Destroy(t2);
    return wrote;
}

void StepIcons() {
    if (iconsDone || !itemsBuilt) return;
    if (!A.icons || Folder().empty()) {
        iconsDone = true;
        return;
    }
    std::wstring dir = Folder() + L"\\icons";
    if (!iconDirMade) {
        CreateDirectoryW(dir.c_str(), nullptr);
        iconDirMade = true;
    }
    auto t0 = std::chrono::steady_clock::now();
    int work = 0, checks = 0;
    while (iconNext < iconQueue.size() && work < 4 && checks < 96) {
        const std::string& id = iconQueue[iconNext++];
        ++checks;
        std::wstring path = dir + L"\\" + Wide(id) + L".png";
        if (GetFileAttributesW(path.c_str()) == INVALID_FILE_ATTRIBUTES) {
            ++work;
            ++iconsTried;
            Object* pic = IconOf(id);
            if (pic && ExportSprite(pic, path)) ++iconsWritten;
        }
        if (std::chrono::steady_clock::now() - t0 > std::chrono::milliseconds(5)) break;
    }
    bool gaveUp = iconsTried >= 24 && iconsWritten == 0;
    if (iconNext < iconQueue.size() && !gaveUp) return;
    iconsDone = true;
    if (gaveUp) {
        iconNext = iconQueue.size();
        LOG("item pictures could not be saved, the menu shows category pictures instead");
        return;
    }
    int fresh = iconsWritten - iconsFresh;
    iconsFresh = iconsWritten;
    LOG("item pictures ready (%d new)", fresh);
    if (fresh > 0) overlay::LoadAtlas(dir);
}

void StepFaces() {
    if (faceNext >= faces.size()) return;
    if (!A.icons || Folder().empty()) {
        for (Face& f : faces)
            if (f.h) il2::Unpin(f.h);
        faces.clear();
        faceNext = 0;
        return;
    }
    std::wstring dir = Folder() + L"\\icons";
    if (!iconDirMade) {
        CreateDirectoryW(dir.c_str(), nullptr);
        iconDirMade = true;
    }
    int work = 0;
    while (faceNext < faces.size() && work < 2) {
        Face& f = faces[faceNext++];
        std::wstring path = dir + L"\\" + Wide(f.id) + L".png";
        if (GetFileAttributesW(path.c_str()) == INVALID_FILE_ATTRIBUTES) {
            ++work;
            Object* pic = f.h ? il2::Pinned(f.h) : nullptr;
            if (pic && un::Alive(pic) && ExportSprite(pic, path)) ++facesWritten;
        }
        if (f.h) il2::Unpin(f.h);
        f.h = 0;
    }
    if (faceNext < faces.size()) return;
    faces.clear();
    faceNext = 0;
    if (facesWritten > 0) {
        LOG("people pictures ready (%d new)", facesWritten);
        facesWritten = 0;
        overlay::LoadAtlas(dir);
    }
}

void WatchRegistry(double now) {
    if (!itemsBuilt || now < nextRegCheck) return;
    nextRegCheck = now + 5.0;
    Object* reg = Singleton(R.registry);
    Object* list = reg && R.allItems ? un::Call(R.allItems, reg) : nullptr;
    std::vector<Object*> defs = il2::ListItems(list);
    int n = (int)defs.size(), icons = IconCount(defs);
    if (n <= 0 || (n == regCount && icons == regIcons)) return;
    LOG("items: the game list changed (%d items, %d pictures)", n, icons);
    itemsBuilt = false;
    itemsShown = false;
    itemTries = 0;
    nextItemTry = 0;
}

void AddItems(const std::string& id, int wanted, int quality) {
    std::string base = id, pack;
    bool packed = SplitPack(id, base, pack);
    Object* def = ItemDef(base);
    Object* box = packed ? ItemDef(pack) : nullptr;
    Object* inv = Singleton(R.inventory);
    if (!def || (packed && !box)) {
        Note("That item was not found");
        return;
    }
    if (!inv) {
        Note("Your pockets are not ready yet");
        return;
    }
    std::string name = StrOf(un::Ref(def, R.defName));
    if (name.empty()) name = base;
    if (packed) {
        std::string boxName = StrOf(un::Ref(box, R.defName));
        name += " (" + (boxName.empty() ? pack : boxName) + ")";
    }
    Method* make = il2::FindMethod(il2::ClassOf(def), "GetDefaultInstance", 1);
    if (!make) {
        Note("That item can't be added");
        return;
    }
    int stack = std::clamp(un::Val<int>(def, R.defStack, 1), 1, 1000);
    int left = std::clamp(wanted, 1, kMaxAdd), added = 0;
    bool graded = false, failed = false;
    for (int guard = 0; left > 0 && guard < 200; ++guard) {
        int q = std::min(left, stack);
        Object* inst = un::Call(make, def, {&q});
        if (!inst) break;
        bool product = R.productInst && Is(inst, R.productInst);
        if (product && R.setQuality) {
            int grade = quality;
            bool set = false;
            un::Call(R.setQuality, inst, {&grade}, &set);
            graded = graded || set;
        }
        if (packed) {
            Method* wrap = product ? il2::FindMethod(il2::ClassOf(inst), "SetPackaging", 1) : nullptr;
            bool done = false;
            if (wrap) un::Call(wrap, inst, {box}, &done);
            if (!done) {
                failed = true;
                break;
            }
        }
        if (R.canFit && !un::CallBool(R.canFit, inv, {inst, &q})) break;
        bool ok = false;
        un::Call(R.addItem, inv, {inst}, &ok);
        if (!ok) break;
        added += q;
        left -= q;
    }
    if (failed && added == 0) {
        Note(name + " can't be added right now");
        return;
    }
    std::string what = std::to_string(added) + " x " + name + (graded ? ", " + std::string(kQuality[quality]) + " quality" : std::string());
    if (added == 0) Note("Your pockets are full");
    else if (left > 0) Note("Added " + what + ", your pockets are full");
    else Note("Added " + what);
}

void ClearPockets() {
    Object* inv = Singleton(R.inventory);
    if (!inv || !R.clearInv) {
        Note("Your pockets are not ready yet");
        return;
    }
    bool ok = false;
    un::Call(R.clearInv, inv, {}, &ok);
    Note(ok ? "Your inventory is cleared" : "That did not work this time");
}

void Dress(Object* goon) {
    if (!A.dress || !goon || !un::Alive(goon)) return;
    if (Inst(R.gSpawned) && !un::Val<bool>(goon, R.gSpawned, false)) return;
    Object* look = un::Ref(goon, R.gLook);
    if (!look) return;
    bool ok = false;
    un::Call(R.dressGoon, goon, {nullptr, look}, &ok);
    if (!ok) LOG("Spawn: a Benzies member could not be dressed");
    if (R.setVisible) {
        bool show = true, networked = true;
        un::Call(R.setVisible, goon, {&show, &networked});
    }
}

void DressGoons(double now) {
    if (!A.dress) return;
    for (Spawned& s : people) {
        if (s.cop || s.dressAt <= 0 || now < s.dressAt) continue;
        s.dressAt = 0;
        Dress(il2::Pinned(s.h));
    }
}

Object* FindPerson(const std::string& id) {
    bool byInstance = id.rfind("npc:", 0) == 0;
    int want = byInstance ? std::atoi(id.c_str() + 4) : 0;
    for (Object* o : Npcs())
        if (un::Alive(o) && (byInstance ? un::InstanceId(o) == want : NpcKey(o) == id)) return o;
    return nullptr;
}

std::string PeopleCat(NpcKind k) {
    switch (k) {
    case NpcKind::Customer: return "Customers";
    case NpcKind::Police: return "Police";
    case NpcKind::Dealer: return "Dealers";
    case NpcKind::Benzies: return "Benzies";
    case NpcKind::Worker: return "Workers";
    case NpcKind::Supplier: return "Suppliers";
    default: return "Others";
    }
}

void PublishPeople(const Ctx& c) {
    if (!mdl || !mlock) return;
    bool want = c.inWorld && !c.stopping;
    if (want && !c.s.menuOpen && !peopleShown.empty()) return;
    if (c.now - lastPeople < 2.0) return;
    lastPeople = c.now;
    std::vector<core::Item> items;
    if (want) {
        if (A.police) items.push_back({"spawn:police", "Police officer", "Spawn", false, true, "Calls a police officer from the nearest station"});
        if (A.goons) items.push_back({"spawn:goon", "Benzies member", "Spawn", false, true, "Spawns a Benzies gang member next to you"});
        if (A.bring) {
            std::vector<core::Item> found;
            std::unordered_set<std::string> used;
            for (Object* npc : Npcs()) {
                if (!un::Alive(npc)) continue;
                core::Item it;
                std::string key = NpcKey(npc);
                bool own = !key.empty() && used.insert(key).second;
                it.id = own ? key : "npc:" + std::to_string(un::InstanceId(npc));
                if (own) QueueFace(key, npc);
                it.name = NpcName(npc);
                it.category = PeopleCat(KindOf(npc));
                it.desc = "Brings this person next to you";
                found.push_back(it);
            }
            std::sort(found.begin(), found.end(), [](const core::Item& a, const core::Item& b) {
                if (a.category != b.category) return a.category < b.category;
                return a.name < b.name;
            });
            items.insert(items.end(), found.begin(), found.end());
        }
    }
    if (SameItems(items, peopleShown)) return;
    static const std::vector<std::string> cats{"Spawn", "Customers", "Dealers", "Police", "Benzies", "Workers", "Suppliers", "Others"};
    if (!Publish(mdl->creatureItems, items, &mdl->creatureCategories, cats)) {
        lastPeople = -10.0;
        return;
    }
    peopleShown = std::move(items);
}

void PublishItems() {
    if (!itemsBuilt || itemsShown || !mdl) return;
    if (Publish(mdl->items, itemList, &mdl->categories, ItemCats())) itemsShown = true;
}

Vec3 Near(Object* player, int i, int n) {
    Vec3 me = un::Position(player);
    Object* cam = un::MainCamera();
    Vec3 f = un::Flat(cam ? un::Forward(cam) : un::Forward(player));
    f = un::Len(f) > 0.1f ? un::Norm(f) : Vec3{0, 0, 1};
    float spread = n > 1 ? 1.8f : 0.0f;
    float a = std::atan2(f.x, f.z) + ((float)i - (float)(n - 1) * 0.5f) * (spread / std::max(1.0f, (float)n) + 0.25f);
    float dist = 3.0f + (float)(i / 6) * 1.5f;
    Vec3 p{me.x + std::sin(a) * dist, me.y, me.z + std::cos(a) * dist};
    un::RayHit h;
    if (un::Raycast({p.x, me.y + 2.0f, p.z}, {0, -1, 0}, 6.0f, h, ~(1 << 2), 1) && h.normal.y > 0.5f) p = h.point;
    return p;
}

bool Warp(Object* npc, Vec3 pos) {
    Object* mv = un::Ref(npc, R.nMovement);
    if (!mv || !R.warp) return false;
    bool ok = false;
    un::Call(R.warp, mv, {&pos}, &ok);
    return ok;
}

void Prune() {
    if (people.empty()) return;
    std::unordered_set<Object*> pooled;
    bool cops = false;
    for (const Spawned& s : people) cops = cops || s.cop;
    if (cops && R.stations && Inst(R.stPool))
        for (Object* st : il2::ListItems(un::Static(R.stations))) {
            Object* pool = un::Alive(st) ? un::Ref(st, R.stPool) : nullptr;
            if (pool)
                for (Object* o : il2::ListItems(pool)) pooled.insert(o);
        }
    std::vector<Spawned> keep;
    for (Spawned& s : people) {
        Object* o = il2::Pinned(s.h);
        bool gone = !o || !un::Alive(o);
        if (!gone && s.cop && pooled.count(o)) {
            un::SetVal<bool>(o, R.pAuto, s.autoOff);
            gone = true;
        }
        if (!gone && !s.cop && Inst(R.gSpawned) && !un::Val<bool>(o, R.gSpawned, true)) gone = true;
        if (gone) il2::Unpin(s.h);
        else keep.push_back(s);
    }
    people.swap(keep);
}

int AlivePeople() {
    Prune();
    int n = 0;
    for (const Spawned& s : people)
        if (!NpcDead(il2::Pinned(s.h))) ++n;
    return n;
}

Object* FreeStation(Vec3 me) {
    Object* best = nullptr;
    float bestD = 1e30f;
    for (Object* st : il2::ListItems(un::Static(R.stations))) {
        if (!un::Alive(st)) continue;
        Object* pool = un::Ref(st, R.stPool);
        if (!pool || il2::ListCount(pool) <= 0) continue;
        float d = un::Dist(un::Position(st), me);
        if (d < bestD) {
            bestD = d;
            best = st;
        }
    }
    return best;
}

void SpawnPeople(const Ctx& c, bool cops, int wanted) {
    if (!c.player) return;
    int alive = AlivePeople();
    int n = SpawnCap(wanted, alive, kPerClick, kMaxPeople);
    if (n <= 0) {
        Note("You already have " + std::to_string(alive) + " spawned people. Remove some, or turn on Remove spawn limits");
        return;
    }
    Object* pool = cops ? nullptr : un::FindOne(R.goonPool);
    if (!cops && !pool) {
        Note("Benzies can't be spawned right now");
        return;
    }
    Vec3 me = un::Position(c.player);
    int made = 0;
    for (int i = 0; i < n; ++i) {
        Vec3 pos = Near(c.player, i, n);
        Object* npc = nullptr;
        Spawned s;
        if (cops) {
            Object* st = FreeStation(me);
            npc = st ? un::Call(R.pull, st) : nullptr;
            if (!un::Alive(npc)) break;
            s.cop = true;
            s.autoOff = un::Val<bool>(npc, R.pAuto, true);
            un::SetVal<bool>(npc, R.pAuto, false);
            Warp(npc, pos);
        } else {
            npc = un::Call(R.spawnGoon, pool, {&pos});
            if (!un::Alive(npc)) break;
            s.dressAt = c.now + 0.5;
        }
        s.h = il2::Pin(npc);
        people.push_back(s);
        ++made;
    }
    const char* what = cops ? " police officer" : " Benzies member";
    if (made == 0) {
        Note(cops ? "No police officers are free right now" : "No Benzies are free right now");
        return;
    }
    std::string msg = "Spawned " + std::to_string(made) + what + (made == 1 ? "" : "s");
    if (made < n) msg += ", no more are free";
    else if (n < wanted) msg += alive + made >= kMaxPeople ? ", the spawn limit is reached" : ", the most at once";
    Note(msg);
}

void BringPerson(const Ctx& c, const std::string& id) {
    Object* npc = FindPerson(id);
    if (!npc || !c.player) {
        Note("That person is gone");
        return;
    }
    std::string name = NpcName(npc);
    if (un::Ref(npc, R.nVehicle)) {
        Note(name + " is driving right now, try again soon");
        return;
    }
    if (un::Ref(npc, R.nBuilding) && R.exitBuilding) {
        Object* none = il2::NewString("");
        if (none) un::Call(R.exitBuilding, npc, {none});
    }
    if (!Warp(npc, Near(c.player, 0, 1))) {
        Note(name + " can't be moved right now");
        return;
    }
    Note(name + " is here");
}

void RemoveAll() {
    Prune();
    int removed = 0;
    for (Spawned& s : people) {
        Object* o = il2::Pinned(s.h);
        if (o && un::Alive(o)) {
            if (s.cop) {
                un::SetVal<bool>(o, R.pAuto, s.autoOff);
                if (R.deactivate) un::Call(R.deactivate, o);
            } else if (R.despawn) {
                un::Call(R.despawn, o);
            }
            ++removed;
        }
        il2::Unpin(s.h);
    }
    people.clear();
    int skipped = 0;
    int cars = RemoveSpawnedCars(skipped);
    std::string msg;
    if (removed == 0 && cars == 0) msg = skipped ? "The spawned car you are in was left alone" : "Nothing spawned to remove";
    else {
        msg = "Removed";
        if (removed) msg += " " + std::to_string(removed) + (removed == 1 ? " person" : " people");
        if (removed && cars) msg += " and";
        if (cars) msg += " " + std::to_string(cars) + (cars == 1 ? " car" : " cars");
        if (skipped) msg += ", cars in use were left alone";
    }
    Note(msg);
}

bool Supported(const std::string& id) {
    if (id == "add_items") return A.items;
    if (id == "people_spawner") return A.police || A.goons || A.bring;
    if (id == "remove_spawned" || id == "no_limits") return true;
    if (id == "product_quality") return A.items && R.setQuality;
    if (id == "clear_inventory") return A.clear;
    return false;
}

bool Resolve(std::string& err) {
    const char* a = "Assembly-CSharp";
    R.registry = un::C(a, "ScheduleOne", "Registry");
    Class* base = un::C(a, "ScheduleOne.ItemFramework", "ItemDefinition");
    R.inventory = un::C(a, "ScheduleOne.PlayerScripts", "PlayerInventory");
    R.goonPool = un::C(a, "ScheduleOne.Cartel", "GoonPool");
    R.station = un::C(a, "ScheduleOne.Map", "PoliceStation");
    R.police = un::C(a, "ScheduleOne.Police", "PoliceOfficer");
    R.npc = un::C(a, "ScheduleOne.NPCs", "NPC");
    Class* goon = un::C(a, "ScheduleOne.Cartel", "CartelGoon");
    Class* movement = un::C(a, "ScheduleOne.NPCs", "NPCMovement");
    R.goonClass = goon;
    R.employee = un::C(a, "ScheduleOne.Employees", "Employee");
    R.cartelDealer = un::C(a, "ScheduleOne.Cartel", "CartelDealer");
    Class* quality = un::C(a, "ScheduleOne.ItemFramework", "QualityItemInstance");
    Class* packDef = un::C(a, "ScheduleOne.Product.Packaging", "PackagingDefinition");
    R.productDef = un::C(a, "ScheduleOne.Product", "ProductDefinition");
    R.productInst = un::C(a, "ScheduleOne.Product", "ProductItemInstance");
    R.iconMaker = un::C(a, "ScheduleOne.Product", "ProductIconManager");

    R.defName = un::F(base, "Name");
    R.defId = un::F(base, "ID");
    R.defCat = un::F(base, "Category");
    R.defIcon = un::F(base, "Icon");
    R.defStack = un::F(base, "StackLimit");
    R.stations = un::F(R.station, "PoliceStations");
    R.stPool = un::F(R.station, "<OfficerPool>k__BackingField");
    R.pAuto = un::F(R.police, "AutoDeactivate");
    R.nMovement = un::F(R.npc, "<Movement>k__BackingField");
    R.nBuilding = un::F(R.npc, "<CurrentBuilding>k__BackingField");
    R.nVehicle = un::F(R.npc, "<CurrentVehicle>k__BackingField");

    R.allItems = un::M(R.registry, "GetAllItems", 0);
    R.getItem = R.registry ? il2::FindStaticMethod(R.registry, "GetItem", 1) : nullptr;
    R.canFit = un::M(R.inventory, "CanItemFitInInventory", 2);
    R.addItem = un::M(R.inventory, "AddItemToInventory", 1);
    R.pull = un::M(R.station, "PullOfficer", 0);
    R.deactivate = un::M(R.police, "Deactivate", 0);
    R.spawnGoon = un::M(R.goonPool, "SpawnGoon", 1);
    R.despawn = un::M(goon, "Despawn", 0);
    R.gSpawned = un::F(goon, "<IsGoonSpawned>k__BackingField");
    R.exitBuilding = un::M(R.npc, "ExitBuilding", std::vector<std::string>{"System.String"});
    R.gLook = un::F(goon, "_appearance");
    R.dressGoon = un::M(goon, "ConfigureGoonSettings", 2);
    R.setVisible = un::M(R.npc, "SetVisible", 2);
    R.clearInv = un::M(R.inventory, "ClearInventory", 0);
    R.setQuality = un::M(quality, "SetQuality", 1);
    R.packs = un::F(R.productDef, "ValidPackaging");
    R.packUnits = un::F(packDef, "Quantity");
    R.packIcon = un::M(R.iconMaker, "GetIcon", 3);
    R.warp = movement ? un::M(movement, "Warp", std::vector<std::string>{"UnityEngine.Vector3"}) : nullptr;

    const char* core = "UnityEngine.CoreModule";
    R.texture = un::C(core, "UnityEngine", "Texture");
    R.sprite = un::C(core, "UnityEngine", "Sprite");
    R.renderTexture = un::C(core, "UnityEngine", "RenderTexture");
    R.graphics = un::C(core, "UnityEngine", "Graphics");
    R.texture2d = un::C(core, "UnityEngine", "Texture2D");
    R.imageConversion = un::C("UnityEngine.ImageConversionModule", "UnityEngine", "ImageConversion");
    R.spriteTex = un::M(R.sprite, "get_texture", 0);
    R.spriteRect = un::M(R.sprite, "get_rect", 0);
    R.spritePacked = un::M(R.sprite, "get_packed", 0);
    R.texW = un::M(R.texture, "get_width", 0);
    R.texH = un::M(R.texture, "get_height", 0);
    R.rtGet = un::M(R.renderTexture, "GetTemporary", std::vector<std::string>{"System.Int32", "System.Int32", "System.Int32"});
    R.rtRelease = un::M(R.renderTexture, "ReleaseTemporary", 1);
    R.rtActiveGet = StaticMethod(R.renderTexture, "get_active", 0);
    R.rtActiveSet = StaticMethod(R.renderTexture, "set_active", 1);
    R.blit = un::M(R.graphics, "Blit",
                   std::vector<std::string>{"UnityEngine.Texture", "UnityEngine.RenderTexture", "UnityEngine.Vector2", "UnityEngine.Vector2"});
    R.tex2dCtor = un::M(R.texture2d, ".ctor", std::vector<std::string>{"System.Int32", "System.Int32"});
    R.readPixels = un::M(R.texture2d, "ReadPixels", std::vector<std::string>{"UnityEngine.Rect", "System.Int32", "System.Int32"});
    R.encodePng = un::M(R.imageConversion, "EncodeToPNG", std::vector<std::string>{"UnityEngine.Texture2D"});

    A.items = R.registry && R.allItems && R.getItem && Inst(R.defId) && Inst(R.defName) && R.addItem && R.inventory;
    A.icons = A.items && Inst(R.defIcon) && R.spriteTex && R.spriteRect && R.texW && R.texH && R.rtGet && R.rtRelease && R.rtActiveGet &&
              R.rtActiveSet && R.blit && R.tex2dCtor && R.readPixels && R.encodePng && un::E.cachedPtr;
    A.police = R.pull && R.stations && R.stations.isStatic && Inst(R.stPool) && R.warp && Inst(R.nMovement);
    A.goons = R.goonPool && R.spawnGoon && R.despawn;
    A.bring = NpcsReady() && R.warp && Inst(R.nMovement);
    A.packs = A.items && R.productDef && R.productInst && Inst(R.packs);
    A.clear = R.inventory && R.clearInv;
    A.dress = A.goons && R.dressGoon && Inst(R.gLook);
    if (!A.items) LOG("Spawn: add items is not available");
    if (!A.icons) LOG("Spawn: item pictures are not available");
    if (!A.police) LOG("Spawn: police spawning is not available");
    if (!A.goons) LOG("Spawn: Benzies spawning is not available");
    if (!A.bring) LOG("Spawn: bringing people is not available");
    if (!A.packs) LOG("Spawn: packaged products are not available");
    if (!A.clear) LOG("Spawn: clear inventory is not available");
    err.clear();
    return true;
}

void Tick(const Ctx& c) {
    if (c.stopping) return;
    if (c.inWorld) {
        Prune();
        DressGoons(c.now);
    }
    if (A.items && c.inWorld) {
        WatchRegistry(c.now);
        BuildItems(c.now);
        PublishItems();
        StepIcons();
    }
    PublishPeople(c);
    StepFaces();
}

bool Action(const std::string& id, const Ctx& c) {
    if (id != "remove_spawned" || !c.inWorld) return false;
    RemoveAll();
    return true;
}

void Release(const Ctx&) {
    for (Spawned& s : people) {
        Object* o = il2::Pinned(s.h);
        if (o && s.cop && un::Alive(o)) un::SetVal<bool>(o, R.pAuto, s.autoOff);
        il2::Unpin(s.h);
    }
    people.clear();
    lastPeople = -10.0;
    for (size_t i = 0; i < faces.size(); ++i) {
        if (faces[i].h) il2::Unpin(faces[i].h);
        if (i >= faceNext) faceSeen.erase(faces[i].id);
    }
    faces.clear();
    faceNext = 0;
    if (mdl && mlock && !peopleShown.empty()) {
        std::unique_lock<std::mutex> g(*mlock, std::try_to_lock);
        if (g.owns_lock()) {
            mdl->creatureItems.clear();
            peopleShown.clear();
        }
    }
}

void Wire(core::Model& m, std::mutex& lock) {
    mdl = &m;
    mlock = &lock;
    m.categories = ItemCats();
    m.creatureCategories = {"Spawn", "Customers", "Dealers", "Police", "Benzies", "Workers", "Suppliers", "Others"};
    if (A.items) {
        m.spawn = [](const core::Item& it, int n) {
            if (!InWorldNow()) {
                Note("Load a save first");
                return;
            }
            std::string id = it.id;
            int count = std::clamp(n, 1, kMaxAdd);
            Backup([id, count] { Queue("add_items", [id, count](const Ctx& c) { AddItems(id, count, QualityOf(c)); }); });
        };
    }
    if (core::Feature* f = m.find("clear_inventory"); f && f->available) {
        f->apply = [](core::Feature& row) {
            if (!InWorldNow()) {
                row.result = "Load a save first";
                return;
            }
            auto inside = std::make_shared<bool>(true);
            auto queued = std::make_shared<bool>(false);
            auto run = [inside, queued] {
                bool late = !*inside;
                *queued = Queue("clear_inventory", [](const Ctx&) { ClearPockets(); });
                if (!*queued && late) Note("Too much at once, try again in a moment");
            };
            Asked how = AskSure("Clear inventory?",
                                "Removes every item in your hotbar, also the one in your hand. Your cash stays. This can't be undone.",
                                "Clear", run);
            *inside = false;
            if (*queued) row.result = "Clearing";
            else if (how == Asked::Asking) row.result = "Confirm to clear";
            else if (how == Asked::Later) row.result = "Clears after the save backup";
            else if (how == Asked::Failed) row.result = "Backup failed, nothing was cleared";
            else if (how == Asked::Refused) row.result = "Turn on Menu in the game in Settings to use this. It asks there first";
            else row.result = "Too much at once, try again in a moment";
        };
    }
    if (A.police || A.goons || A.bring) {
        m.spawnCreature = [](const core::Item& it, int n) {
            if (!InWorldNow()) {
                Note("Load a save first");
                return;
            }
            int count = std::max(1, n);
            if (it.id == "spawn:police" || it.id == "spawn:goon") {
                bool cops = it.id == "spawn:police";
                Queue("spawn_people", [cops, count](const Ctx& c) { SpawnPeople(c, cops, count); });
            } else if (it.id.rfind("npc", 0) == 0) {
                std::string id = it.id;
                Queue("bring_person", [id](const Ctx& c) { BringPerson(c, id); });
            }
        };
    }
}

}

void QueueFace(const std::string& id, il2::Object* npc) {
    if (!A.icons || id.empty() || faceSeen.count(id) || !SafeFile(id)) return;
    if (Is(npc, R.employee) || Is(npc, R.police) || Is(npc, R.goonClass) || Is(npc, R.cartelDealer)) return;
    il2::Object* pic = NpcFace(npc);
    if (!pic) return;
    faceSeen.insert(id);
    faces.push_back({id, il2::Weak(pic)});
}

const Group& SpawnGroup() {
    static Group g{"Spawn", &Resolve, &Supported, &Tick, &Action, &Release, &Wire, nullptr};
    return g;
}

}
