#include "ingame/cospage.h"
#include "ingame/groups.h"
#include "ingame/gt.h"
#include "vr/gfx.h"
#include <windows.h>
#include <d3d11.h>
#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstring>
#include <cstdint>
#include <memory>
#include <mutex>
#include <unordered_map>
#include <unordered_set>

namespace gtcos {

namespace {

using gt::Ctx;
using gt::World;
using mono::Object;
using un::Quat;
using un::Vec3;

const char* const kWarning = "Warning: can get you banned in public lobbies";
const char* const kIds[] = {"cosmetics", "cosmetics_show", "cosmetics_clear"};
const char* const kTalks[] = {
    "Breakable", "Bubbler", "CatchableProjectile", "CosmeticCritter", "CosmeticCritterCatcher", "CosmeticCritterSpawner",
    "Cosmetics.CosmeticParticleSurfaceEffect", "Cosmetics.CountDrivenEvents", "Cosmetics.GenericNetworkedEventsProvider", "CrittersActor",
    "DJScratchSoundPlayer", "DeployableObject", "DrumsItem", "ElfLauncher", "GeodeItem", "GorillaNetworking.SubCosmeticCycleController",
    "GorillaPressableButton", "GorillaTag.CosmeticTryOnNotifier", "GorillaTag.Cosmetics.ChickenSword",
    "GorillaTag.Cosmetics.CosmeticEffectsOnPlayers", "GorillaTag.Cosmetics.CosmeticSwapper", "GorillaTag.Cosmetics.EdibleWearable",
    "GorillaTag.Cosmetics.EvolvingCosmetic", "GorillaTag.Cosmetics.GlowBugsInJar", "GorillaTag.Cosmetics.ShakeReactorCosmetic",
    "GorillaTag.Cosmetics.SprayCanCosmeticNetworked", "GrabbingColorPicker", "GrabbyTentacleNetworking", "HoldableHand", "LegacyTransferrableObject",
    "MagicIngredient", "MoodRing", "NonCosmeticItemProvider", "OneStringGuitar", "ProjectileWeapon", "RequestableOwnershipGuard", "RoomSystemEffect",
    "RubberDuck", "RubberDuckEvents", "SecondLookSkeleton", "SplineWalker", "StopwatchCosmetic", "TakeMyHand_HandLink", "ThrowableBug",
    "ThrowableSetDressing", "TransferrableObject", "TriggerOnJump", "UmbrellaItem", "UseableObject", "UseableObjectEvents"};
const char* const kTalkFields[] = {"PhotonEvent", "PhotonSignal", "PhotonView", "NetworkView", "RequestableOwnershipGuard"};
const char* const kCloneName = "Fathom Cosmetic";
const char* const kHolderName = "Fathom Cosmetics";
const int kHeader = 16;
const int kHideFlags = 52;
const int kNoSlot = 35;
const int kHeldSlot = 100;
const int kRightHand = 8;
const int kMaxLoads = 200;
const size_t kMaxOutfit = 40;
const size_t kMaxId = 64;
const double kLoadWait = 20.0;
const double kSettle = 0.3;
const int kStripTries = 6;
const int kRebuilds = 3;
const int kThumbsPerTick = 12;
const size_t kMaxWanted = 48;
const size_t kMaxViews = 256;
const size_t kMaxReady = 600;
const size_t kMaxMesh = 4096;
const double kNoneRetry = 15.0;

struct Mat4 {
    float m[16];
};

struct Catalog {
    std::vector<cospage::Entry> items;
    std::unordered_map<std::string, size_t> byId;
    std::unordered_map<std::string, int> at;
};

struct Thumbs {
    std::unordered_map<std::string, std::shared_ptr<const cospage::Thumb>> ready;
    std::unordered_set<std::string> wanted, none;
};

enum class Stage { Asked, Waiting, Settling, Building, Stripping, Shown, Failed };

struct Piece {
    un::Hold go, parent;
    Vec3 pos, scale{1, 1, 1};
    Quat rot;
    bool pose = false, placed = false, dead = false;
    int tries = 0;
};

struct Built {
    std::string id, name;
    int slot = kNoSlot;
    bool held = false;
    Stage stage = Stage::Asked;
    double since = 0.0, poll = 0.0, settle = 0.0, check = 0.0;
    int parts = -1, rebuilds = 0;
    bool limit = false, real = false, copy = false;
    un::Hold inst;
    std::vector<Piece> pieces;
};

struct Hidden {
    std::string id;
};

struct Layout {
    bool ready = false;
    int size = 0, name = -1, category = -1, holdable = -1, throwable = -1, display = -1, rename = -1, null = -1, picture = -1;
};

struct Kinds {
    bool tried = false;
    mono::Class *component = nullptr, *transform = nullptr, *meshFilter = nullptr, *renderer = nullptr, *particles = nullptr, *lod = nullptr,
                *behaviour = nullptr, *joint = nullptr, *to = nullptr;
    std::vector<mono::Class*> talks;
};

std::mutex lock;
std::shared_ptr<const Catalog> catalog;
std::vector<std::string> outfit;
std::vector<std::string> loadingIds;
std::unordered_set<std::string> failedIds;
std::unordered_set<std::string> asked;
bool inWorld = false;
Thumbs thumbs;

std::unordered_map<void*, ID3D11ShaderResourceView*> views;
ID3D11Device* device = nullptr;
double noneAt = 0.0;

std::unordered_map<std::string, Built> built;
std::unordered_map<int, Hidden> hidden;
std::unordered_map<int, int> slotOf;
un::Hold holder, rigSeen;
Layout layout;
Kinds kinds;
std::unordered_map<mono::Class*, bool> talkers;
double catalogAt = 0.0, hideAt = 0.0;
int catalogCount = -1;
bool catalogLogged = false;
bool modeLogged = false;

un::Fd ctrlInstance("GorillaNetworking.CosmeticsController", "instance");
un::Fn ctrlAll("GorillaNetworking.CosmeticsController", "get_allCosmetics", 0);
un::Fn ctrlReady("GorillaNetworking.CosmeticsController", "get_allCosmeticsDict_isInitialized", 0);
un::Fn ctrlSlot("GorillaNetworking.CosmeticsController", "CategoryToNonTransferrableSlot", 1);
un::Fn spawnerReady("CosmeticsV2Spawner_Dirty", "get_isPrepared", 0);
un::Fd itemName("GorillaNetworking.CosmeticsController/CosmeticItem", "itemName");
un::Fd itemCategory("GorillaNetworking.CosmeticsController/CosmeticItem", "itemCategory");
un::Fd itemHoldable("GorillaNetworking.CosmeticsController/CosmeticItem", "isHoldable");
un::Fd itemThrowable("GorillaNetworking.CosmeticsController/CosmeticItem", "isThrowable");
un::Fd itemDisplay("GorillaNetworking.CosmeticsController/CosmeticItem", "displayName");
un::Fd itemRename("GorillaNetworking.CosmeticsController/CosmeticItem", "overrideDisplayName");
un::Fd itemNull("GorillaNetworking.CosmeticsController/CosmeticItem", "isNullItem");
un::Fd itemPicture("GorillaNetworking.CosmeticsController/CosmeticItem", "itemPicture");
un::Fn spriteTexture("UnityEngine.Sprite", "get_texture", 0);
un::Fn spriteUv("UnityEngine.Sprite", "get_uv", 0);
un::Fn spriteVerts("UnityEngine.Sprite", "get_vertices", 0);
un::Fn spriteTris("UnityEngine.Sprite", "get_triangles", 0);
un::Fn texNative("UnityEngine.Texture", "GetNativeTexturePtr", 0);
un::Fd rigRegistry("VRRig", "cosmeticsObjectRegistry");
un::Fd rigMerged("VRRig", "mergedSet");
un::Fd setItems("GorillaNetworking.CosmeticsController/CosmeticSet", "items");
un::Fn regCosmetic("GorillaNetworking.CosmeticItemRegistry", "Cosmetic", {"System.String"});
un::Fn regTryGet("GorillaNetworking.CosmeticItemRegistry", "TryGetLoaded", {"System.String", "GorillaNetworking.CosmeticItemInstance&"});
un::Fd instObjects("GorillaNetworking.CosmeticItemInstance", "objects");
un::Fd instLeft("GorillaNetworking.CosmeticItemInstance", "leftObjects");
un::Fd instRight("GorillaNetworking.CosmeticItemInstance", "rightObjects");
un::Fd instHoldable("GorillaNetworking.CosmeticItemInstance", "holdableObjects");
un::Fn toDock("TransferrableObject", "GetTargetDock", {"TransferrableObject.PositionState", "VRRig"});
un::Fd toRightMatrix("TransferrableObject", "rightHandMatrix");
un::Fn objInstantiate("UnityEngine.Object", "Instantiate", {"UnityEngine.Object", "UnityEngine.Transform", "System.Boolean"});
un::Fn objSetFlags("UnityEngine.Object", "set_hideFlags", 1);
un::Fn objSetName("UnityEngine.Object", "set_name", 1);
un::Fn trParent("UnityEngine.Transform", "get_parent", 0);
un::Fn instEnable("GorillaNetworking.CosmeticItemInstance", "EnableItem", {"GorillaNetworking.CosmeticsController.CosmeticSlots", "VRRig"});
un::Fn instDisable("GorillaNetworking.CosmeticItemInstance", "DisableItem", 1);
un::Fn goActiveSelf("UnityEngine.GameObject", "get_activeSelf", 0);

void LoadKinds() {
    if (kinds.tried) return;
    kinds.tried = true;
    kinds.component = un::Cls("UnityEngine.Component");
    kinds.transform = un::Cls("UnityEngine.Transform");
    kinds.meshFilter = un::Cls("UnityEngine.MeshFilter");
    kinds.renderer = un::Cls("UnityEngine.Renderer");
    kinds.particles = un::Cls("UnityEngine.ParticleSystemModule", "UnityEngine.ParticleSystem");
    kinds.lod = un::Cls("UnityEngine.LODGroup");
    kinds.behaviour = un::Cls("UnityEngine.MonoBehaviour");
    kinds.joint = un::Cls("UnityEngine.Joint");
    kinds.to = un::Cls("TransferrableObject");
    for (const char* n : kTalks)
        if (mono::Class* k = un::Cls(n)) kinds.talks.push_back(k);
}

bool KindsOk() {
    LoadKinds();
    return kinds.component && kinds.transform && kinds.meshFilter && kinds.renderer && kinds.behaviour;
}

bool Ok() {
    return ctrlInstance.ok() && ctrlAll.ok() && ctrlReady.ok() && spawnerReady.ok() && itemName.ok() && itemCategory.ok() && itemHoldable.ok() &&
           itemThrowable.ok() && itemNull.ok() && rigRegistry.ok() && regCosmetic.ok() && regTryGet.ok() && instObjects.ok() && instLeft.ok() &&
           instRight.ok() && objInstantiate.ok() && objSetFlags.ok() && trParent.ok() && KindsOk();
}

bool HeldOk() { return instHoldable.ok() && toDock.ok() && toRightMatrix.ok() && KindsOk() && kinds.to; }

bool RealOk() { return instEnable.ok() && instDisable.ok() && goActiveSelf.ok() && KindsOk(); }

bool HideOk() { return rigMerged.ok() && setItems.ok() && RealOk(); }

int Inner(un::Fd& f, int size, int bytes) {
    if (!f.ok() || f.isStatic || f.size != bytes) return -1;
    int o = f.off - kHeader;
    return o >= 0 && o + bytes <= size ? o : -1;
}

bool LoadLayout() {
    if (layout.ready) return true;
    mono::Class* ic = un::Cls("GorillaNetworking.CosmeticsController/CosmeticItem");
    int size = ic && mono::IsValueType(ic) ? mono::ClassSize(ic) : 0;
    if (size <= 0) return false;
    Layout l;
    l.size = size;
    int ref = (int)sizeof(Object*);
    l.name = Inner(itemName, size, ref);
    l.category = Inner(itemCategory, size, 4);
    l.holdable = Inner(itemHoldable, size, 1);
    l.throwable = Inner(itemThrowable, size, 1);
    l.null = Inner(itemNull, size, 1);
    l.display = Inner(itemDisplay, size, ref);
    l.rename = Inner(itemRename, size, ref);
    l.picture = Inner(itemPicture, size, ref);
    if (l.name < 0 || l.category < 0 || l.holdable < 0 || l.throwable < 0 || l.null < 0) return false;
    l.ready = true;
    layout = l;
    return true;
}

std::string RefText(const char* e, int off) {
    if (off < 0) return {};
    return mono::Str(*(Object* const*)(e + off));
}

std::string Clean(const std::string& raw) {
    std::string out;
    out.reserve(raw.size());
    bool space = false;
    for (char ch : raw) {
        unsigned char u = (unsigned char)ch;
        if (u < 0x20 || u > 0x7E || ch == ' ') {
            space = !out.empty();
            continue;
        }
        if (space) out += ' ';
        space = false;
        out += ch;
    }
    return out;
}

bool UsableId(const std::string& id) {
    if (id.empty() || id.size() > kMaxId || id == "NOTHING" || id == "null") return false;
    for (char ch : id)
        if ((unsigned char)ch < 0x20) return false;
    return true;
}

int TableSlot(int cat) {
    switch (cat) {
    case 1: return 0;
    case 2: return 1;
    case 3: return 2;
    case 4: return 8;
    case 5: return 9;
    case 6: return 10;
    case 7: return 11;
    case 8: return 13;
    case 9: return 14;
    case 10: return 12;
    case 12: return 18;
    case 13: return 21;
    case 14: return 24;
    case 15: return 27;
    case 16: return 28;
    case 17: return 29;
    case 18: return 30;
    case 19: return 31;
    default: return kNoSlot;
    }
}

int SlotOf(int cat) {
    auto it = slotOf.find(cat);
    if (it != slotOf.end()) return it->second;
    int slot = TableSlot(cat);
    if (ctrlSlot.ok()) {
        int c = cat;
        bool ok = false;
        Object* r = ctrlSlot.Call(nullptr, {&c}, &ok);
        if (ok && r) slot = mono::Result<int>(r, slot);
    }
    if (slot < 0 || slot > kNoSlot) slot = kNoSlot;
    slotOf[cat] = slot;
    return slot;
}

int ChipOf(int cat) {
    switch (cat) {
    case 1:
    case 12:
    case 17: return cospage::Head;
    case 3:
    case 13:
    case 14:
    case 15:
    case 16:
    case 18: return cospage::Face;
    case 2:
    case 5:
    case 6:
    case 7:
    case 8:
    case 9:
    case 10:
    case 19: return cospage::Body;
    case 4: return cospage::Hands;
    default: return -1;
    }
}

bool Left(int slot) { return slot == 3 || slot == 5 || slot == 7 || slot == 16 || slot == 19 || slot == 22 || slot == 25; }

bool Right(int slot) { return slot == 4 || slot == 6 || slot == 8 || slot == 17 || slot == 20 || slot == 23 || slot == 26; }

std::vector<int> Related(int slot) {
    for (int base : {16, 19, 22, 25})
        if (slot >= base && slot <= base + 2) return {base, base + 1, base + 2};
    return {slot};
}

bool ListArray(Object* list, Object*& arr, int& count) {
    arr = nullptr;
    count = 0;
    if (!list) return false;
    mono::Class* lc = mono::ClassOf(list);
    mono::Field* fi = mono::FindField(lc, "_items");
    mono::Field* fs = mono::FindField(lc, "_size");
    if (!fi || !fs) return false;
    arr = mono::Get<Object*>(list, mono::Offset(fi));
    count = mono::Get<int>(list, mono::Offset(fs));
    return arr && count >= 0 && (size_t)count <= mono::Length(arr);
}

std::shared_ptr<Catalog> Build(Object* arr, int count) {
    char* base = (char*)mono::Data(arr, layout.size);
    if (!base) return nullptr;
    auto cat = std::make_shared<Catalog>();
    bool heldOk = HeldOk();
    cat->items.reserve((size_t)count);
    std::unordered_set<std::string> seen;
    for (int i = 0; i < count; ++i) {
        const char* e = base + (size_t)i * (size_t)layout.size;
        if (*(const uint8_t*)(e + layout.null)) continue;
        if (*(const uint8_t*)(e + layout.throwable)) continue;
        std::string id = RefText(e, layout.name);
        if (!UsableId(id) || !seen.insert(id).second) continue;
        std::string shown = Clean(RefText(e, layout.rename));
        if (shown.empty()) shown = Clean(RefText(e, layout.display));
        if (shown.empty()) shown = Clean(id);
        if (shown.empty()) continue;
        std::string key = cospage::Key(shown);
        if (key.find("SLINGSHOT") != std::string::npos || cospage::Key(id).find("SLINGSHOT") != std::string::npos) continue;
        int category = *(const int32_t*)(e + layout.category);
        bool holdable = *(const uint8_t*)(e + layout.holdable) != 0;
        cospage::Entry entry;
        entry.id = id;
        entry.name = shown;
        entry.key = key.empty() ? cospage::Key(id) : key;
        if (holdable) {
            if (!heldOk) continue;
            entry.held = true;
            entry.chip = cospage::Held;
            entry.slot = kHeldSlot;
        } else {
            int chip = ChipOf(category);
            if (chip < 0) continue;
            int slot = SlotOf(category);
            if (slot >= kNoSlot) continue;
            entry.chip = chip;
            entry.slot = slot;
        }
        cat->at[id] = i;
        cat->items.push_back(std::move(entry));
    }
    std::sort(cat->items.begin(), cat->items.end(), [](const cospage::Entry& a, const cospage::Entry& b) {
        if (a.name != b.name) return a.name < b.name;
        return a.id < b.id;
    });
    for (size_t i = 0; i < cat->items.size(); ++i) cat->byId[cat->items[i].id] = i;
    return cat;
}

const cospage::Entry* Find(const Catalog& cat, const std::string& id) {
    auto it = cat.byId.find(id);
    return it == cat.byId.end() ? nullptr : &cat.items[it->second];
}

const cospage::Entry* Match(const Catalog& cat, const std::string& text) {
    if (text.empty()) return nullptr;
    if (const cospage::Entry* e = Find(cat, text)) return e;
    std::string k = cospage::Key(text);
    if (k.empty()) return nullptr;
    const cospage::Entry* best = nullptr;
    for (const cospage::Entry& e : cat.items) {
        if (e.key == k) return &e;
        if (e.key.find(k) != std::string::npos && (!best || e.key.size() < best->key.size())) best = &e;
    }
    return best;
}

void Tidy(const Catalog& cat, std::vector<std::string>& list) {
    std::vector<std::string> out;
    for (auto it = list.rbegin(); it != list.rend(); ++it) {
        const cospage::Entry* e = Find(cat, *it);
        if (!e) continue;
        bool clash = false;
        for (const std::string& kept : out) {
            const cospage::Entry* k = Find(cat, kept);
            if (k && (k->id == e->id || k->slot == e->slot)) clash = true;
        }
        if (!clash && out.size() < kMaxOutfit) out.push_back(e->id);
    }
    std::reverse(out.begin(), out.end());
    list.swap(out);
}

void CatalogTick(const Ctx& c) {
    if (c.now < catalogAt) return;
    catalogAt = c.now + (catalogCount >= 0 ? 5.0 : 1.0);
    Object* ctrl = ctrlInstance.Static();
    if (!un::Alive(ctrl) || !ctrlReady.Bool(ctrl) || !LoadLayout()) return;
    Object* arr = nullptr;
    int count = 0;
    if (!ListArray(ctrlAll.Call(ctrl), arr, count) || count <= 0 || count == catalogCount) return;
    std::shared_ptr<Catalog> cat = Build(arr, count);
    if (!cat) return;
    catalogCount = count;
    if (!catalogLogged) {
        catalogLogged = true;
        LOG("cosmetic giver: %d cosmetics can be worn", (int)cat->items.size());
    }
    if (!modeLogged) {
        modeLogged = true;
        LOG(RealOk() ? "cosmetic giver: real cosmetics on" : "cosmetic giver: real cosmetics not found, copies only");
    }
    std::lock_guard<std::mutex> g(lock);
    catalog = cat;
    Tidy(*cat, outfit);
}

DXGI_FORMAT Plain(DXGI_FORMAT f) {
    switch (f) {
    case DXGI_FORMAT_R8G8B8A8_TYPELESS:
    case DXGI_FORMAT_R8G8B8A8_UNORM:
    case DXGI_FORMAT_R8G8B8A8_UNORM_SRGB: return DXGI_FORMAT_R8G8B8A8_UNORM;
    case DXGI_FORMAT_B8G8R8A8_TYPELESS:
    case DXGI_FORMAT_B8G8R8A8_UNORM:
    case DXGI_FORMAT_B8G8R8A8_UNORM_SRGB: return DXGI_FORMAT_B8G8R8A8_UNORM;
    case DXGI_FORMAT_B8G8R8X8_TYPELESS:
    case DXGI_FORMAT_B8G8R8X8_UNORM:
    case DXGI_FORMAT_B8G8R8X8_UNORM_SRGB: return DXGI_FORMAT_B8G8R8X8_UNORM;
    case DXGI_FORMAT_BC1_TYPELESS:
    case DXGI_FORMAT_BC1_UNORM:
    case DXGI_FORMAT_BC1_UNORM_SRGB: return DXGI_FORMAT_BC1_UNORM;
    case DXGI_FORMAT_BC2_TYPELESS:
    case DXGI_FORMAT_BC2_UNORM:
    case DXGI_FORMAT_BC2_UNORM_SRGB: return DXGI_FORMAT_BC2_UNORM;
    case DXGI_FORMAT_BC3_TYPELESS:
    case DXGI_FORMAT_BC3_UNORM:
    case DXGI_FORMAT_BC3_UNORM_SRGB: return DXGI_FORMAT_BC3_UNORM;
    case DXGI_FORMAT_BC7_TYPELESS:
    case DXGI_FORMAT_BC7_UNORM:
    case DXGI_FORMAT_BC7_UNORM_SRGB: return DXGI_FORMAT_BC7_UNORM;
    default: return DXGI_FORMAT_UNKNOWN;
    }
}

ID3D11ShaderResourceView* ViewFor(void* native) {
    auto it = views.find(native);
    if (it != views.end()) return it->second;
    ID3D11ShaderResourceView* srv = nullptr;
    ID3D11Texture2D* t = nullptr;
    if (SUCCEEDED(((IUnknown*)native)->QueryInterface(__uuidof(ID3D11Texture2D), (void**)&t)) && t) {
        if (!device) t->GetDevice(&device);
        D3D11_TEXTURE2D_DESC d{};
        t->GetDesc(&d);
        D3D11_SHADER_RESOURCE_VIEW_DESC sd{};
        sd.Format = Plain(d.Format);
        sd.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
        sd.Texture2D.MostDetailedMip = 0;
        sd.Texture2D.MipLevels = (UINT)-1;
        if (device && sd.Format != DXGI_FORMAT_UNKNOWN && d.ArraySize == 1 && d.SampleDesc.Count == 1 && (d.BindFlags & D3D11_BIND_SHADER_RESOURCE) &&
            FAILED(device->CreateShaderResourceView(t, &sd, &srv)))
            srv = nullptr;
        t->Release();
    }
    views[native] = srv;
    return srv;
}

std::shared_ptr<const cospage::Thumb> MakeThumb(Object* sprite) {
    if (!un::Alive(sprite)) return nullptr;
    Object* tex = spriteTexture.Call(sprite);
    if (!un::Alive(tex)) return nullptr;
    Object* uvs = spriteUv.Call(sprite);
    Object* verts = spriteVerts.Call(sprite);
    Object* tris = spriteTris.Call(sprite);
    if (!uvs || !verts || !tris) return nullptr;
    size_t nv = mono::Length(verts), nt = mono::Length(tris);
    if (nv < 3 || nv > kMaxMesh || mono::Length(uvs) != nv || nt < 3 || nt % 3 || nt > kMaxMesh * 3) return nullptr;
    const float* uv = (const float*)mono::Data(uvs, 8);
    const float* vs = (const float*)mono::Data(verts, 8);
    const uint16_t* tr = (const uint16_t*)mono::Data(tris, 2);
    if (!uv || !vs || !tr) return nullptr;
    float x0 = FLT_MAX, y0 = FLT_MAX, x1 = -FLT_MAX, y1 = -FLT_MAX;
    for (size_t i = 0; i < nv; ++i) {
        float x = vs[i * 2], y = vs[i * 2 + 1];
        if (!std::isfinite(x) || !std::isfinite(y) || !std::isfinite(uv[i * 2]) || !std::isfinite(uv[i * 2 + 1])) return nullptr;
        x0 = std::min(x0, x);
        y0 = std::min(y0, y);
        x1 = std::max(x1, x);
        y1 = std::max(y1, y);
    }
    float w = x1 - x0, h = y1 - y0, side = std::max(w, h);
    if (!(side > 1e-6f)) return nullptr;
    auto t = std::make_shared<cospage::Thumb>();
    float ox = (side - w) * 0.5f, oy = (side - h) * 0.5f;
    t->pos.reserve(nv);
    t->uv.reserve(nv);
    for (size_t i = 0; i < nv; ++i) {
        t->pos.emplace_back((ox + vs[i * 2] - x0) / side, (oy + y1 - vs[i * 2 + 1]) / side);
        t->uv.emplace_back(uv[i * 2], uv[i * 2 + 1]);
    }
    t->idx.reserve(nt);
    for (size_t i = 0; i < nt; ++i) {
        if (tr[i] >= nv) return nullptr;
        t->idx.push_back(tr[i]);
    }
    void* native = texNative.Val<void*>(tex, {}, nullptr);
    ID3D11ShaderResourceView* srv = native ? ViewFor(native) : nullptr;
    if (!srv) return nullptr;
    t->tex = (ImTextureID)(uintptr_t)srv;
    return t;
}

void ClearViews() {
    {
        std::lock_guard<std::mutex> g(lock);
        thumbs.ready.clear();
        thumbs.wanted.clear();
    }
    for (auto& kv : views)
        if (kv.second) kv.second->Release();
    views.clear();
}

void ForgetViews() {
    ClearViews();
    {
        std::lock_guard<std::mutex> g(lock);
        thumbs.none.clear();
    }
    if (device) device->Release();
    device = nullptr;
}

bool ThumbsOk() {
    return layout.ready && layout.picture >= 0 && spriteTexture.ok() && spriteUv.ok() && spriteVerts.ok() && spriteTris.ok() && texNative.ok();
}

void ThumbTick(const Ctx& c) {
    if (vrgfx::Stopped() || !ThumbsOk()) return;
    std::vector<std::string> todo;
    std::shared_ptr<const Catalog> cat;
    bool full = false;
    {
        std::lock_guard<std::mutex> g(lock);
        if (c.now >= noneAt) {
            thumbs.none.clear();
            noneAt = c.now + kNoneRetry;
        }
        full = thumbs.ready.size() >= kMaxReady;
        for (auto it = thumbs.wanted.begin(); it != thumbs.wanted.end() && (int)todo.size() < kThumbsPerTick;) {
            todo.push_back(*it);
            it = thumbs.wanted.erase(it);
        }
        cat = catalog;
    }
    if (full || views.size() >= kMaxViews) {
        vrgfx::RunAlone(ClearViews);
        return;
    }
    if (todo.empty() || !cat) return;
    Object* ctrl = ctrlInstance.Static();
    Object* arr = nullptr;
    int count = 0;
    if (!un::Alive(ctrl) || !ListArray(ctrlAll.Call(ctrl), arr, count) || count != catalogCount) return;
    const char* base = (const char*)mono::Data(arr, layout.size);
    if (!base) return;
    std::vector<std::pair<std::string, std::shared_ptr<const cospage::Thumb>>> got;
    got.reserve(todo.size());
    for (const std::string& id : todo) {
        std::shared_ptr<const cospage::Thumb> t;
        auto at = cat->at.find(id);
        if (at != cat->at.end() && at->second >= 0 && at->second < count) {
            const char* e = base + (size_t)at->second * (size_t)layout.size;
            if (RefText(e, layout.name) == id) t = MakeThumb(*(Object* const*)(e + layout.picture));
        }
        got.emplace_back(id, std::move(t));
    }
    std::lock_guard<std::mutex> g(lock);
    for (auto& [id, t] : got) {
        if (t) thumbs.ready[id] = std::move(t);
        else thumbs.none.insert(id);
    }
}

std::shared_ptr<const cospage::Thumb> ThumbFor(const std::string& id) {
    std::lock_guard<std::mutex> g(lock);
    auto it = thumbs.ready.find(id);
    if (it != thumbs.ready.end()) return it->second;
    if (!thumbs.none.count(id) && thumbs.wanted.size() < kMaxWanted) thumbs.wanted.insert(id);
    return nullptr;
}

Object* TryGet(Object* reg, const std::string& id) {
    if (!reg) return nullptr;
    Object* inst = nullptr;
    bool found = regTryGet.Bool(reg, {un::Str(id.c_str()), &inst});
    return found && inst ? inst : nullptr;
}

std::vector<Object*> Items(un::Fd& f, Object* inst) {
    std::vector<Object*> out;
    for (Object* go : un::ListItems(f.Ref(inst)))
        if (un::Alive(go)) out.push_back(go);
    return out;
}

int PartCount(Object* inst) {
    return (int)(Items(instObjects, inst).size() + Items(instLeft, inst).size() + Items(instRight, inst).size() +
                 (instHoldable.ok() ? Items(instHoldable, inst).size() : 0));
}

std::vector<Object*> Sources(Object* inst, int slot, bool held) {
    std::vector<Object*> out;
    if (held) {
        std::vector<Object*> all = Items(instHoldable, inst);
        for (Object* go : all)
            if (un::Name(go).find("LEFT.") == std::string::npos) return {go};
        if (!all.empty()) out.push_back(all.front());
        return out;
    }
    out = Items(instObjects, inst);
    std::vector<Object*> left = Items(instLeft, inst), right = Items(instRight, inst);
    bool sided = false;
    if (Left(slot)) {
        out.insert(out.end(), left.begin(), left.end());
        sided = true;
    }
    if (Right(slot)) {
        out.insert(out.end(), right.begin(), right.end());
        sided = true;
    }
    if (out.empty() && !sided) {
        out.insert(out.end(), left.begin(), left.end());
        out.insert(out.end(), right.begin(), right.end());
    }
    return out;
}

std::vector<Object*> AllParts(Object* inst) {
    std::vector<Object*> out;
    for (un::Fd* f : {&instObjects, &instLeft, &instRight})
        for (Object* go : Items(*f, inst)) out.push_back(go);
    return out;
}

bool TalkField(mono::Class* k) {
    for (mono::Field* f : mono::Fields(k)) {
        mono::Class* fc = mono::FieldClass(f);
        const char* n = fc ? mono::ClassName(fc) : nullptr;
        if (!n) continue;
        for (const char* t : kTalkFields)
            if (std::strncmp(n, t, std::strlen(t)) == 0) return true;
    }
    return false;
}

bool Talks(mono::Class* c) {
    if (!c) return false;
    auto it = talkers.find(c);
    if (it != talkers.end()) return it->second;
    bool talks = false;
    for (mono::Class* k = c; k && k != kinds.behaviour && !talks; k = mono::Parent(k)) {
        if (std::find(kinds.talks.begin(), kinds.talks.end(), k) != kinds.talks.end()) talks = true;
        else if (TalkField(k)) talks = true;
    }
    talkers[c] = talks;
    return talks;
}

bool PartsTalk(Object* inst) {
    for (Object* part : AllParts(inst))
        for (Object* comp : un::ComponentsInChildren(part, kinds.behaviour, true))
            if (comp && Talks(mono::ClassOf(comp))) return true;
    return false;
}

bool InSet(Object* rig, const std::string& id);

bool WearReal(const Built& b, Object* inst, Object* rig) {
    int slot = b.slot;
    bool ok = false;
    instEnable.Call(inst, {&slot, rig}, &ok);
    return ok;
}

void TakeOffReal(Built& b) {
    if (!b.real) return;
    b.real = false;
    Object* inst = b.inst.get();
    Object* rig = rigSeen.get();
    if (!inst || AllParts(inst).empty() || (un::Alive(rig) && InSet(rig, b.id))) return;
    int slot = b.slot;
    instDisable.Call(inst, {&slot});
}

bool Decompose(const Mat4& mt, Vec3& pos, Quat& rot, Vec3& scale) {
    for (float f : mt.m)
        if (!std::isfinite(f)) return false;
    if (std::fabs(mt.m[15] - 1.0f) > 1e-3f) return false;
    Vec3 c0{mt.m[0], mt.m[1], mt.m[2]}, c1{mt.m[4], mt.m[5], mt.m[6]}, c2{mt.m[8], mt.m[9], mt.m[10]};
    float sx = un::Len(c0), sy = un::Len(c1), sz = un::Len(c2);
    if (sx < 1e-5f || sy < 1e-5f || sz < 1e-5f || sx > 1e3f || sy > 1e3f || sz > 1e3f) return false;
    if (un::Dot(un::Cross(c0, c1), c2) < 0.0f) sx = -sx;
    pos = {mt.m[12], mt.m[13], mt.m[14]};
    if (!un::Finite(pos) || un::Len(pos) > 100.0f) return false;
    rot = un::LookRotation(un::Mul(c2, 1.0f / sz), un::Mul(c1, 1.0f / sy));
    scale = {sx, sy, sz};
    return true;
}

Object* Holder() {
    Object* h = holder.get();
    if (un::Alive(h)) return h;
    holder.reset();
    h = un::NewGameObject(kHolderName);
    if (!h) return nullptr;
    int flags = kHideFlags;
    objSetFlags.Call(h, {&flags});
    un::SetActive(h, false);
    if (un::ActiveInHierarchy(h)) {
        un::Destroy(h);
        return nullptr;
    }
    holder.set(h);
    return h;
}

void MakePiece(Built& b, Object* src, Object* rig, Object* box) {
    Piece p;
    Object* parent = nullptr;
    if (b.held) {
        int state = kRightHand;
        bool ok = false;
        parent = toDock.Call(nullptr, {&state, rig}, &ok);
        if (!ok) parent = nullptr;
        Object* to = un::GetComponent(src, kinds.to);
        p.pose = true;
        if (!to || !Decompose(toRightMatrix.Get<Mat4>(to, Mat4{}), p.pos, p.rot, p.scale)) {
            p.pos = {};
            p.rot = {};
            p.scale = {1, 1, 1};
        }
    } else {
        Object* tr = un::TransformOf(src);
        parent = tr ? trParent.Call(tr) : nullptr;
    }
    Object* boxTr = un::TransformOf(box);
    if (!un::Alive(parent) || !boxTr) return;
    bool world = false;
    bool ok = false;
    Object* clone = objInstantiate.Call(nullptr, {src, boxTr, &world}, &ok);
    Object* go = ok ? un::GameObjectOf(clone) : nullptr;
    if (!go) return;
    int flags = kHideFlags;
    objSetFlags.Call(go, {&flags});
    if (objSetName.ok()) objSetName.Call(go, {un::Str(kCloneName)});
    p.go.set(go);
    p.parent.set(parent);
    b.pieces.push_back(std::move(p));
}

bool Keep(Object* comp) {
    return un::IsA(comp, kinds.transform) || un::IsA(comp, kinds.meshFilter) || un::IsA(comp, kinds.renderer) ||
           (kinds.particles && un::IsA(comp, kinds.particles)) || (kinds.lod && un::IsA(comp, kinds.lod));
}

int Rank(Object* comp) {
    if (un::IsA(comp, kinds.behaviour)) return 0;
    if (kinds.joint && un::IsA(comp, kinds.joint)) return 1;
    return 2;
}

bool Strip(Object* go) {
    std::vector<Object*> extra;
    int low = 3;
    for (Object* comp : un::ComponentsInChildren(go, kinds.component, true)) {
        if (Keep(comp)) continue;
        low = std::min(low, Rank(comp));
        extra.push_back(comp);
    }
    if (extra.empty()) return true;
    for (Object* comp : extra)
        if (Rank(comp) == low) un::Destroy(comp);
    return false;
}

void Kill(Piece& p) {
    Object* go = p.go.get();
    if (un::Alive(go)) un::Destroy(go);
    p.go.reset();
    p.parent.reset();
    p.dead = true;
}

void Place(Piece& p) {
    Object* go = p.go.get();
    Object* parent = p.parent.get();
    if (!un::Alive(go) || !un::Alive(parent)) {
        Kill(p);
        return;
    }
    un::SetParent(go, parent, false);
    if (p.pose) {
        un::SetLocalPosition(go, p.pos);
        un::SetLocalRotation(go, p.rot);
        un::SetLocalScale(go, p.scale);
    }
    un::SetActive(go, true);
    p.placed = true;
}

void DropPieces(Built& b) {
    for (Piece& p : b.pieces) Kill(p);
    b.pieces.clear();
}

Object* RegOf(Object* rig) { return un::Alive(rig) ? rigRegistry.Ref(rig) : nullptr; }

std::string RealIn(Object* rig, int slot);

void Unhide(Object* rig, Object* reg, int slot, const Hidden& h) {
    if (!reg || RealIn(rig, slot) != h.id) return;
    Object* inst = TryGet(reg, h.id);
    if (!inst || AllParts(inst).empty()) return;
    int s = slot;
    instEnable.Call(inst, {&s, rig});
}

void UnhideId(const std::string& id) {
    Object* rig = rigSeen.get();
    Object* reg = RegOf(rig);
    for (auto it = hidden.begin(); it != hidden.end();) {
        if (it->second.id != id) {
            ++it;
            continue;
        }
        Unhide(rig, reg, it->first, it->second);
        it = hidden.erase(it);
    }
}

void DropAll() {
    Object* rig = rigSeen.get();
    Object* reg = RegOf(rig);
    for (auto& [id, b] : built) {
        DropPieces(b);
        TakeOffReal(b);
    }
    built.clear();
    for (auto& [s, h] : hidden) Unhide(rig, reg, s, h);
    hidden.clear();
}

std::string RealIn(Object* rig, int slot) {
    if (!layout.ready) return {};
    Object* set = rigMerged.Ref(rig);
    Object* arr = set ? setItems.Ref(set) : nullptr;
    if (!arr || slot < 0 || (size_t)slot >= mono::Length(arr)) return {};
    const char* base = (const char*)mono::Data(arr, layout.size);
    if (!base) return {};
    const char* e = base + (size_t)slot * (size_t)layout.size;
    if (*(const uint8_t*)(e + layout.null)) return {};
    std::string id = RefText(e, layout.name);
    return UsableId(id) ? id : std::string();
}

bool InSet(Object* rig, const std::string& id) {
    Object* set = rigMerged.Ref(rig);
    Object* arr = set ? setItems.Ref(set) : nullptr;
    size_t n = arr ? mono::Length(arr) : 0;
    for (size_t s = 0; s < n && s < (size_t)kNoSlot; ++s)
        if (RealIn(rig, (int)s) == id) return true;
    return false;
}

bool Showing(Object* inst, int slot) {
    for (Object* go : Sources(inst, slot, false))
        if (goActiveSelf.Bool(go)) return true;
    return false;
}

bool HideReal(Object* reg, int slot, const std::string& id) {
    Object* inst = TryGet(reg, id);
    if (!inst || !Showing(inst, slot)) return false;
    int s = slot;
    instDisable.Call(inst, {&s});
    return true;
}

void HideUnder(Object* rig, Object* reg, const Built& b) {
    for (int s : Related(b.slot)) {
        std::string real = RealIn(rig, s);
        if (real.empty() || real == b.id) continue;
        HideReal(reg, s, real);
        hidden[s].id = real;
    }
}

void HideTick(const Ctx& c, const World& w, Object* reg) {
    if (c.now < hideAt) return;
    hideAt = c.now + 0.25;
    if (!HideOk()) return;
    std::unordered_map<int, std::string> want;
    for (auto& [id, b] : built) {
        if (b.held || b.stage != Stage::Shown) continue;
        for (int s : Related(b.slot)) {
            std::string real = RealIn(w.rig, s);
            if (!real.empty() && real != b.id) want[s] = real;
        }
    }
    bool again = false;
    for (auto it = hidden.begin(); it != hidden.end();) {
        auto f = want.find(it->first);
        if (f != want.end() && f->second == it->second.id) {
            ++it;
            continue;
        }
        Unhide(w.rig, reg, it->first, it->second);
        it = hidden.erase(it);
        again = true;
    }
    for (auto& [s, id] : want) {
        if (HideReal(reg, s, id)) again = true;
        hidden[s].id = id;
    }
    if (!again) return;
    for (auto& [id, b] : built) {
        Object* inst = b.inst.get();
        if (b.real && inst) WearReal(b, inst, w.rig);
    }
}

void Advance(const Ctx& c, const World& w, Object* reg, Built& b) {
    switch (b.stage) {
    case Stage::Asked: {
        if (!spawnerReady.Bool(nullptr)) return;
        b.since = c.now;
        b.poll = c.now + 0.1;
        Object* inst = TryGet(reg, b.id);
        if (!inst) {
            bool call = false;
            {
                std::lock_guard<std::mutex> g(lock);
                if (!asked.count(b.id)) {
                    if ((int)asked.size() >= kMaxLoads) {
                        b.limit = true;
                        b.stage = Stage::Failed;
                        return;
                    }
                    asked.insert(b.id);
                    call = true;
                }
            }
            if (call) inst = regCosmetic.Call(reg, {un::Str(b.id.c_str())});
        }
        b.stage = Stage::Waiting;
        if (inst) {
            b.inst.set(inst);
            b.parts = PartCount(inst);
            b.settle = c.now + kSettle;
            b.stage = Stage::Settling;
        }
        return;
    }
    case Stage::Waiting: {
        if (c.now < b.poll) return;
        b.poll = c.now + 0.1;
        if (Object* inst = TryGet(reg, b.id)) {
            b.inst.set(inst);
            b.parts = PartCount(inst);
            b.settle = c.now + kSettle;
            b.stage = Stage::Settling;
        } else if (c.now - b.since > kLoadWait) {
            b.stage = Stage::Failed;
        }
        return;
    }
    case Stage::Settling: {
        Object* inst = b.inst.get();
        if (!inst) {
            b.stage = Stage::Asked;
            return;
        }
        int n = PartCount(inst);
        if (n != b.parts) {
            b.parts = n;
            b.settle = c.now + kSettle;
        }
        if (c.now >= b.settle || c.now - b.since > kLoadWait) b.stage = Stage::Building;
        return;
    }
    case Stage::Building: {
        Object* inst = b.inst.get();
        if (!inst) {
            b.stage = Stage::Failed;
            return;
        }
        UnhideId(b.id);
        if (!b.held && !b.copy && RealOk()) {
            if (InSet(w.rig, b.id)) {
                b.stage = Stage::Shown;
                b.check = c.now + 0.5;
                return;
            }
            b.copy = true;
            if (PartsTalk(inst)) {
                LOG("cosmetic giver: %s shows as a still copy", b.id.c_str());
                c.Note(b.name + " shows as a still copy, because the real one sends effects to other players");
            } else if (HideOk()) {
                HideUnder(w.rig, reg, b);
                if (WearReal(b, inst, w.rig)) {
                    b.copy = false;
                    b.real = true;
                    b.stage = Stage::Shown;
                    b.check = c.now + 0.5;
                    return;
                }
            }
        }
        Object* box = Holder();
        if (!box) {
            b.stage = Stage::Failed;
            return;
        }
        for (Object* src : Sources(inst, b.slot, b.held)) MakePiece(b, src, w.rig, box);
        b.stage = b.pieces.empty() ? Stage::Failed : Stage::Stripping;
        return;
    }
    case Stage::Stripping: {
        bool done = true, any = false;
        for (Piece& p : b.pieces) {
            if (!p.placed && !p.dead) {
                if (!un::Alive(p.go.get())) Kill(p);
                else if (Strip(p.go.get())) Place(p);
                else if (++p.tries > kStripTries) Kill(p);
            }
            if (!p.placed && !p.dead) done = false;
            if (p.placed) any = true;
        }
        if (!done) return;
        b.stage = any ? Stage::Shown : Stage::Failed;
        b.check = c.now + 0.5;
        return;
    }
    case Stage::Shown: {
        if (c.now < b.check) return;
        b.check = c.now + 0.5;
        if (b.real) {
            Object* inst = b.inst.get();
            bool gone = !inst || Sources(inst, b.slot, false).empty();
            if (!gone && Showing(inst, b.slot)) return;
            if (++b.rebuilds > kRebuilds) {
                b.stage = Stage::Failed;
                return;
            }
            if (!gone && WearReal(b, inst, w.rig)) return;
            b.real = false;
            b.inst.reset();
            b.stage = Stage::Asked;
            return;
        }
        bool broken = false;
        for (Piece& p : b.pieces)
            if (p.placed && (!un::Alive(p.go.get()) || !un::Alive(p.parent.get()))) broken = true;
        if (!broken) return;
        DropPieces(b);
        if (++b.rebuilds > kRebuilds) {
            b.stage = Stage::Failed;
            return;
        }
        b.inst.reset();
        b.stage = Stage::Asked;
        return;
    }
    case Stage::Failed: return;
    }
}

void Publish(bool world) {
    std::vector<std::string> now;
    for (auto& [id, b] : built)
        if (b.stage != Stage::Shown && b.stage != Stage::Failed) now.push_back(id);
    std::lock_guard<std::mutex> g(lock);
    inWorld = world;
    if (now != loadingIds) loadingIds.swap(now);
}

void Failures(const Ctx& c) {
    for (auto it = built.begin(); it != built.end();) {
        Built& b = it->second;
        if (b.stage != Stage::Failed) {
            ++it;
            continue;
        }
        DropPieces(b);
        TakeOffReal(b);
        UnhideId(b.id);
        c.Note(b.limit ? "Too many cosmetics loaded, restart the game to load more" : "Could not show " + b.name);
        {
            std::lock_guard<std::mutex> g(lock);
            outfit.erase(std::remove(outfit.begin(), outfit.end(), b.id), outfit.end());
            if (!b.limit) failedIds.insert(b.id);
        }
        it = built.erase(it);
    }
}

}

bool Resolve() {
    Ok();
    HeldOk();
    HideOk();
    RealOk();
    ctrlSlot.ok();
    itemDisplay.ok();
    itemRename.ok();
    objSetName.ok();
    return true;
}

bool Supported(const std::string& id) {
    for (const char* k : kIds)
        if (id == k) return Ok();
    return false;
}

void Tick(const Ctx& c) {
    if (!c.w) return;
    const World& w = *c.w;
    if (c.stopping) {
        DropAll();
        Publish(false);
        return;
    }
    bool ready = w.ready && un::Alive(w.rig);
    if (!ready) {
        if (!built.empty() || !hidden.empty()) DropAll();
        Publish(false);
        return;
    }
    if (rigSeen.get() != w.rig) {
        DropAll();
        rigSeen.set(w.rig);
    }
    CatalogTick(c);
    ThumbTick(c);
    std::shared_ptr<const Catalog> cat;
    std::vector<std::string> want;
    {
        std::lock_guard<std::mutex> g(lock);
        cat = catalog;
        want = outfit;
    }
    if (!cat || !c.on("cosmetics_show")) {
        if (!built.empty() || !hidden.empty()) DropAll();
        Publish(true);
        return;
    }
    Object* reg = rigRegistry.Ref(w.rig);
    if (!reg) {
        Publish(true);
        return;
    }
    for (auto it = built.begin(); it != built.end();) {
        if (std::find(want.begin(), want.end(), it->first) != want.end()) {
            ++it;
            continue;
        }
        DropPieces(it->second);
        TakeOffReal(it->second);
        UnhideId(it->first);
        it = built.erase(it);
    }
    for (const std::string& id : want) {
        if (built.count(id)) continue;
        const cospage::Entry* e = Find(*cat, id);
        if (!e) continue;
        Built& b = built[id];
        b.id = id;
        b.name = e->name;
        b.slot = e->slot;
        b.held = e->held;
    }
    for (auto& [id, b] : built) Advance(c, w, reg, b);
    Failures(c);
    HideTick(c, w, reg);
    Publish(true);
}

void Release(const Ctx&) {
    DropAll();
    Object* h = holder.get();
    if (un::Alive(h)) un::Destroy(h);
    holder.reset();
    rigSeen.reset();
    Publish(false);
    vrgfx::RunAlone(ForgetViews);
}

void Action(const std::string& id, const std::vector<std::string>& in, const Ctx&) {
    std::lock_guard<std::mutex> g(lock);
    if (id == "cosmetics_clear") {
        outfit.clear();
        return;
    }
    if (id != "cosmetics" || !catalog) return;
    const cospage::Entry* e = Match(*catalog, in.empty() ? std::string() : in[0]);
    if (!e) return;
    auto it = std::find(outfit.begin(), outfit.end(), e->id);
    if (it != outfit.end()) {
        outfit.erase(it);
        return;
    }
    if (!asked.count(e->id) && (int)asked.size() >= kMaxLoads) return;
    const Catalog& cat = *catalog;
    outfit.erase(std::remove_if(outfit.begin(), outfit.end(),
                                [&](const std::string& worn) {
                                    const cospage::Entry* k = Find(cat, worn);
                                    return !k || k->slot == e->slot;
                                }),
                 outfit.end());
    if (outfit.size() >= kMaxOutfit) return;
    outfit.push_back(e->id);
    failedIds.erase(e->id);
}

std::string Result(const std::string& id, const std::vector<std::string>& in) {
    std::lock_guard<std::mutex> g(lock);
    if (id == "cosmetics_clear") return outfit.empty() ? "Nothing to take off" : "Took off every cosmetic";
    if (id != "cosmetics") return {};
    if (!catalog) return inWorld ? "The cosmetics list is still loading" : "Load into the game first";
    std::string text = in.empty() ? std::string() : in[0];
    if (cospage::Key(text).empty() && !Find(*catalog, text)) return "Type a cosmetic name";
    const cospage::Entry* e = Match(*catalog, text);
    if (!e) return "No cosmetic matches that";
    if (std::find(outfit.begin(), outfit.end(), e->id) != outfit.end()) return "Took off " + e->name;
    if (!asked.count(e->id) && (int)asked.size() >= kMaxLoads) return "Too many cosmetics loaded, restart the game to load more";
    if (outfit.size() >= kMaxOutfit) return "Take something off first";
    return (e->held ? "Holding " : "Wearing ") + e->name + ", only you see it";
}

void CosmeticPage(ImVec2 a, ImVec2 b) {
    cospage::View v;
    {
        std::lock_guard<std::mutex> g(lock);
        if (catalog) v.items = std::shared_ptr<const std::vector<cospage::Entry>>(catalog, &catalog->items);
        v.worn = outfit;
        v.loading = loadingIds;
        v.failed.assign(failedIds.begin(), failedIds.end());
        v.inWorld = inWorld;
    }
    v.thumb = ThumbFor;
    cospage::Draw(a, b, v, kWarning);
}

std::vector<std::string> Outfit() {
    std::lock_guard<std::mutex> g(lock);
    return outfit;
}

void SetOutfit(const std::vector<std::string>& ids) {
    std::vector<std::string> list;
    for (const std::string& id : ids)
        if (UsableId(id) && std::find(list.begin(), list.end(), id) == list.end() && list.size() < kMaxOutfit) list.push_back(id);
    std::lock_guard<std::mutex> g(lock);
    if (catalog) Tidy(*catalog, list);
    outfit.swap(list);
}

}
