#include "ingame/groups.h"
#include "ingame/overlay.h"
#include <windows.h>
#include <algorithm>
#include <cctype>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <string>
#include <unordered_set>
#include <vector>
#define STB_IMAGE_WRITE_STATIC
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"

namespace tficons {

namespace {

using tf::Ctx;
using tf::Object;
using un::Quat;
using un::Vec3;

struct Box {
    Vec3 c, e;
};

const int kSize = 128;
const int kOut = 64;
const int kMaxParts = 40;
const int kMaxRenderers = 96;
const int kMaxMarks = 16;
const int kMaxMemo = 160;
const int kMaxSkip = 64;
const float kFov = 20.0f;
const double kStartDelay = 6.0;
const Vec3 kSpot{0.0f, -5000.0f, 0.0f};

un::Fn goActiveSelf("UnityEngine.GameObject", "get_activeSelf", 0);
un::Fn trParent("UnityEngine.Transform", "get_parent", 0);
un::Fn objHide("UnityEngine.Object", "set_hideFlags", 1);
un::Fn rendEnabled("UnityEngine.Renderer", "get_enabled", 0);
un::Fn rendShadowMode("UnityEngine.Renderer", "get_shadowCastingMode", 0);
un::Fn rendSetShadowMode("UnityEngine.Renderer", "set_shadowCastingMode", 1);
un::Fn rendSetReceive("UnityEngine.Renderer", "set_receiveShadows", 1);
un::Fn rendSetProbes("UnityEngine.Renderer", "set_lightProbeUsage", 1);
un::Fn rendMats("UnityEngine.Renderer", "get_sharedMaterials", 0);
un::Fn rendSetMats("UnityEngine.Renderer", "set_sharedMaterials", 1);
un::Fn rendSetMat("UnityEngine.Renderer", "set_sharedMaterial", 1);
un::Fn mfMesh("UnityEngine.MeshFilter", "get_sharedMesh", 0);
un::Fn mfSetMesh("UnityEngine.MeshFilter", "set_sharedMesh", 1);
un::Fn smrMesh("UnityEngine.SkinnedMeshRenderer", "get_sharedMesh", 0);
un::Fn meshBounds("UnityEngine.Mesh", "get_bounds", 0);
un::Fn lodGet("UnityEngine.LODGroup", "GetLODs", 0);
un::Fd lodRenderers("UnityEngine.LOD", "renderers");
un::Fn camRender("UnityEngine.Camera", "Render", 0);
un::Fn camMask("UnityEngine.Camera", "get_cullingMask", 0);
un::Fn camSetMask("UnityEngine.Camera", "set_cullingMask", 1);
un::Fn camSetClear("UnityEngine.Camera", "set_clearFlags", 1);
un::Fn camSetBg("UnityEngine.Camera", "set_backgroundColor", 1);
un::Fn camSetFov("UnityEngine.Camera", "set_fieldOfView", 1);
un::Fn camSetNear("UnityEngine.Camera", "set_nearClipPlane", 1);
un::Fn camSetFar("UnityEngine.Camera", "set_farClipPlane", 1);
un::Fn camSetTarget("UnityEngine.Camera", "set_targetTexture", 1);
un::Fn camSetOcclusion("UnityEngine.Camera", "set_useOcclusionCulling", 1);
un::Fn camSetDepthMode("UnityEngine.Camera", "set_depthTextureMode", 1);
un::Fn camSetEvents("UnityEngine.Camera", "set_eventMask", 1);
un::Fn camSetDepth("UnityEngine.Camera", "set_depth", 1);
un::Fn camSetMsaa("UnityEngine.Camera", "set_allowMSAA", 1);
un::Fn lightSetType("UnityEngine.Light", "set_type", 1);
un::Fn lightSetIntensity("UnityEngine.Light", "set_intensity", 1);
un::Fn lightSetColor("UnityEngine.Light", "set_color", 1);
un::Fn lightSetMask("UnityEngine.Light", "set_cullingMask", 1);
un::Fn lightSetShadows("UnityEngine.Light", "set_shadows", 1);
un::Fn lightSetMode("UnityEngine.Light", "set_renderMode", 1);
un::Fn rtCtor("UnityEngine.RenderTexture", ".ctor", {"System.Int32", "System.Int32", "System.Int32"});
un::Fn rtCreate("UnityEngine.RenderTexture", "Create", 0);
un::Fn rtRelease("UnityEngine.RenderTexture", "Release", 0);
un::Fn rtActive("UnityEngine.RenderTexture", "get_active", 0);
un::Fn rtSetActive("UnityEngine.RenderTexture", "set_active", 1);
un::Fn texCtor("UnityEngine.Texture2D", ".ctor", {"System.Int32", "System.Int32", "UnityEngine.TextureFormat", "System.Boolean"});
un::Fn texRead("UnityEngine.Texture2D", "ReadPixels", {"UnityEngine.Rect", "System.Int32", "System.Int32", "System.Boolean"});
un::Fn texPixels("UnityEngine.Texture2D", "GetPixels32", 0);
un::Fn resLoad("UnityEngine.Resources", "Load", {"System.String", "System.Type"});

un::Fn dbItems("TheForest.Items.ItemDatabase", "get_Items", 0);
un::Fn dbById("TheForest.Items.ItemDatabase", "ItemById", 1);
un::Fd itId("TheForest.Items.Item", "_id");
un::Fd itType("TheForest.Items.Item", "_type");
un::Fd itName("TheForest.Items.Item", "_name");
un::Fd itPickup("TheForest.Items.Item", "_pickupPrefab");
un::Fd itPickupMp("TheForest.Items.Item", "_pickupPrefabMP");
un::Fd itBare("TheForest.Items.Item", "_bareItemPrefab");
un::Fd invViews("TheForest.Items.Inventory.PlayerInventory", "_itemViews");
un::Fd ivId("TheForest.Items.Inventory.InventoryItemView", "_itemId");
un::Fd ivRenderers("TheForest.Items.Inventory.InventoryItemView", "_renderers");
un::Fd ivHeld("TheForest.Items.Inventory.InventoryItemView", "_held");
un::Fd rdRenderer("TheForest.Items.Inventory.InventoryItemView/RendererDefinition", "_renderer");
un::Fd rdDefault("TheForest.Items.Inventory.InventoryItemView/RendererDefinition", "_defaultMaterial");

un::Fd smPrefabs[] = {{"spawnMutants", "mutant"}, {"spawnMutants", "mutant_female"}, {"spawnMutants", "mutant_pale"},
                      {"spawnMutants", "armsy"},  {"spawnMutants", "vags"},          {"spawnMutants", "baby"},
                      {"spawnMutants", "fat"}};
un::Fd mpBody("mutantPropManager", "MyBody");
un::Fd mpLow("mutantPropManager", "lowBody");
un::Fd mpLowSkinny("mutantPropManager", "lowSkinnyBody");
un::Fd mpMask("mutantPropManager", "skinnedHeadMask");
un::Fd mpCannibal("mutantPropManager", "cannibalMat");
un::Fd mpSkinny("mutantPropManager", "skinnyMat");
un::Fd mpFire("mutantPropManager", "FireManMat");
un::Fd mpDynamite("mutantPropManager", "DynamiteMat");
un::Fd mpPale("mutantPropManager", "paleMat");
un::Fd mpPainted("mutantPropManager", "paintedTribeMats");
un::Fd mpLeader("mutantPropManager", "paintedLeaderMat");
un::Fd bvSkin("setupBodyVariation", "skinRenderer");
un::Fd bvLow("setupBodyVariation", "lowSkin");
un::Fd bvLowSkinny("setupBodyVariation", "lowSkinnySkin");
un::Fd bvPainted("setupBodyVariation", "paintedMat");
un::Fd bvSkinny("setupBodyVariation", "SkinnyMat");
un::Fd bvFemale("setupBodyVariation", "femaleMat");

un::Fd saSheen("SkinAnimal", "Sheen");
un::Fd saPickup("SkinAnimal", "MyPickUp");
un::Fd saAfter("SkinAnimal", "enableAfterPickupRenderer");
un::Fd ahRagdoll("animalHealth", "RagDoll");
un::Fd ahRagdollFire("animalHealth", "RagDollFire");
un::Fd ahRagdollTrap("animalHealth", "RagDollTrap");
un::Fd ahExploded("animalHealth", "explodedGo");
un::Fd ahFire("animalHealth", "Fire");
un::Fd pmPools("PathologicalGames.PoolManager", "Pools");
un::Fn poolsHas("PathologicalGames.SpawnPoolsDict", "ContainsKey", {"System.String"});
un::Fn poolsGet("PathologicalGames.SpawnPoolsDict", "get_Item", {"System.String"});
un::Fd spPrefabs("PathologicalGames.SpawnPool", "prefabs");
un::Fn prefabsHas("PathologicalGames.PrefabsDict", "ContainsKey", {"System.String"});
un::Fn prefabsGet("PathologicalGames.PrefabsDict", "get_Item", {"System.String"});
un::Fd szSpawns("AnimalSpawnZone", "Spawns");
un::Fd scPrefab("AnimalSpawnConfig", "Prefab");

enum class Look { Plain, Regular, Painted, Skinny, Fire, Dynamite, Pale, Skinned };
enum Prefab { kMutant, kFemale, kPaleBody, kArmsy, kVags, kBaby, kFat };

struct EnemyPic {
    const char* id;
    int prefab;
    Look look;
};

const EnemyPic kEnemies[] = {
    {"male", kMutant, Look::Regular},          {"female", kFemale, Look::Regular},
    {"skinny_male", kMutant, Look::Skinny},    {"skinny_female", kFemale, Look::Skinny},
    {"painted_male", kMutant, Look::Painted},  {"painted_female", kFemale, Look::Painted},
    {"fireman", kMutant, Look::Fire},          {"dynamite", kMutant, Look::Dynamite},
    {"pale", kPaleBody, Look::Pale},           {"pale_skinny", kPaleBody, Look::Pale},
    {"skinned", kPaleBody, Look::Skinned},     {"armsy", kArmsy, Look::Plain},
    {"vags", kVags, Look::Plain},              {"baby", kBaby, Look::Plain},
    {"fat", kFat, Look::Plain},                {"family_regular", kMutant, Look::Regular},
    {"family_painted", kMutant, Look::Painted}, {"family_skinned", kPaleBody, Look::Skinned},
    {"family_skinny", kMutant, Look::Skinny},
};

const char* const kAnimals[] = {"rabbit", "lizard", "deer", "turtle", "tortoise", "raccoon", "squirrel", "boar", "crocodile"};

const int kEnemyCount = (int)(sizeof(kEnemies) / sizeof(kEnemies[0]));
const int kAnimalCount = (int)(sizeof(kAnimals) / sizeof(kAnimals[0]));

struct Part {
    Object* mesh = nullptr;
    Object* mats = nullptr;
    Object* mat = nullptr;
    Vec3 pos;
    Quat rot;
    Vec3 scale{1, 1, 1};
    Box box;
};

struct Marks {
    Object* off[kMaxMarks] = {};
    Object* on[kMaxMarks] = {};
    Object* swapFrom[kMaxMarks] = {};
    Object* swapTo[kMaxMarks] = {};
    int nOff = 0, nOn = 0, nSwap = 0;

    void Off(Object* go) {
        if (un::Alive(go) && nOff < kMaxMarks) off[nOff++] = go;
    }
    void On(Object* go) {
        if (un::Alive(go) && nOn < kMaxMarks) on[nOn++] = go;
    }
    void Swap(Object* r, Object* m) {
        if (un::Alive(r) && un::Alive(m) && nSwap < kMaxMarks) {
            swapFrom[nSwap] = r;
            swapTo[nSwap] = m;
            ++nSwap;
        }
    }
    bool IsOff(Object* go) const {
        for (int i = 0; i < nOff; ++i)
            if (off[i] == go) return true;
        return false;
    }
    bool IsOn(Object* go) const {
        for (int i = 0; i < nOn; ++i)
            if (on[i] == go) return true;
        return false;
    }
    Object* SwapFor(Object* r) const {
        for (int i = 0; i < nSwap; ++i)
            if (swapFrom[i] == r) return swapTo[i];
        return nullptr;
    }
};

struct Memo {
    Object* tr[kMaxMemo];
    bool hidden[kMaxMemo];
    int n = 0;

    int Find(Object* t) const {
        for (int i = 0; i < n; ++i)
            if (tr[i] == t) return hidden[i] ? 1 : 0;
        return -1;
    }
    void Add(Object* t, bool h) {
        if (n >= kMaxMemo) return;
        tr[n] = t;
        hidden[n] = h;
        ++n;
    }
};

enum class Kind { Item, Enemy, Animal };
enum class Result { Done, NoSource, Failed };

struct Job {
    std::string key;
    Kind kind = Kind::Item;
    int index = 0;
};

struct Rig {
    un::Hold go, cam, rt, tex;
    un::Hold lightGo[3], light[3];
    int layer = -1;
};

Rig rig;
un::Hold spawnerHold;
double spawnerRetry = 0.0;
std::vector<Job> jobs;
size_t next = 0;
bool listed = false;
int listTries = 0;
bool finished = false;
bool gaveUp = false;
bool dirMade = false;
double readyAt = -1.0;
double nextWork = 0.0;
int written = 0, failed = 0, failRun = 0, sinceAtlas = 0, rigFails = 0;
std::unordered_set<std::string> missing;
std::unordered_set<std::string> broken;

std::string Lower(std::string s) {
    for (char& ch : s) ch = (char)std::tolower((unsigned char)ch);
    return s;
}

bool NameHas(Object* o, const char* part) { return Lower(un::Name(o)).find(part) != std::string::npos; }

bool BadName(Object* go) {
    std::string n = Lower(un::Name(go));
    for (const char* w : {"sheen", "shadow", "collider", "billboard", "lod1", "lod2", "lod3", "lod4", "blood", "trigger"})
        if (n.find(w) != std::string::npos) return true;
    return false;
}

void Hide(Object* o) {
    int flags = 52;
    if (un::Alive(o) && objHide.ok()) objHide.Call(o, {&flags});
}

bool Contains(Object* const* list, int n, Object* o) {
    for (int i = 0; i < n; ++i)
        if (list[i] == o) return true;
    return false;
}

bool InArray(Object* arr, Object* o) {
    size_t n = mono::Length(arr);
    for (size_t i = 0; i < n && i < 64; ++i)
        if (mono::At(arr, i) == o) return true;
    return false;
}

Object* FirstIn(Object* root, un::Class* cls) {
    if (!root || !cls) return nullptr;
    std::vector<Object*> all = un::ComponentsInChildren(root, cls, true);
    return all.empty() ? nullptr : all[0];
}

Object* Ref(Object* o, un::Fd& f) {
    Object* r = o ? f.Ref(o) : nullptr;
    return un::Alive(r) ? r : nullptr;
}

bool Hidden(Object* tr, Object* root, const Marks& mk, bool strict, Memo& memo) {
    Object* chain[48];
    int n = 0;
    int verdict = -1;
    Object* cur = tr;
    while (cur && n < 48) {
        if (cur == root) {
            verdict = 0;
            break;
        }
        int m = memo.Find(cur);
        if (m >= 0) {
            verdict = m;
            break;
        }
        chain[n++] = cur;
        Object* up = trParent.Call(cur);
        cur = un::Alive(up) ? up : nullptr;
    }
    if (verdict < 0) verdict = 0;
    for (int i = n - 1; i >= 0; --i) {
        if (verdict == 0) {
            Object* go = un::GameObjectOf(chain[i]);
            bool hide = false;
            if (!go || mk.IsOff(go)) hide = true;
            else if (strict && !mk.IsOn(go) && !goActiveSelf.Bool(go, {}, true)) hide = true;
            verdict = hide ? 1 : 0;
        }
        memo.Add(chain[i], verdict == 1);
    }
    return verdict == 1;
}

int LodSkips(Object* root, Object** out, int cap) {
    un::Class* lodCls = un::Cls("UnityEngine.LODGroup");
    if (!lodCls || !lodGet.ok()) return 0;
    Object* groups[8];
    int ng = 0;
    {
        std::vector<Object*> found = un::ComponentsInChildren(root, lodCls, true);
        for (Object* g : found)
            if (ng < 8) groups[ng++] = g;
    }
    if (ng == 0) return 0;
    int stride = mono::ClassSize(un::Cls("UnityEngine.LOD"));
    if (stride < 16 || stride > 64) stride = 16;
    int at = lodRenderers.ok() ? lodRenderers.off - (int)(2 * sizeof(void*)) : 8;
    if (at < 0 || at + (int)sizeof(void*) > stride) at = 8;
    int n = 0;
    for (int g = 0; g < ng; ++g) {
        if (!un::Alive(groups[g])) continue;
        Object* arr = lodGet.Call(groups[g]);
        size_t len = mono::Length(arr);
        if (!arr || len < 2) continue;
        char* base = (char*)mono::Data(arr, stride);
        if (!base) continue;
        Object* keep = *(Object**)(base + at);
        for (size_t i = 1; i < len && i < 8; ++i) {
            Object* rs = *(Object**)(base + i * (size_t)stride + at);
            size_t m = mono::Length(rs);
            for (size_t k = 0; k < m && k < 32; ++k) {
                Object* r = mono::At(rs, k);
                if (!r || InArray(keep, r)) continue;
                if (n < cap) out[n++] = r;
            }
        }
    }
    return n;
}

int Collect(Object* rootAny, Object* const* only, int nOnly, const Marks& mk, bool strict, Part* out, int cap) {
    Object* root = un::TransformOf(rootAny);
    un::Class* rendCls = un::Cls("UnityEngine.Renderer");
    un::Class* mrCls = un::Cls("UnityEngine.MeshRenderer");
    un::Class* smrCls = un::Cls("UnityEngine.SkinnedMeshRenderer");
    un::Class* mfCls = un::Cls("UnityEngine.MeshFilter");
    if (!root || !rendCls || !mrCls || !smrCls || !mfCls || !meshBounds.ok() || !rendMats.ok()) return 0;
    Object* rs[kMaxRenderers];
    int nr = 0;
    if (only) {
        for (int i = 0; i < nOnly && nr < kMaxRenderers; ++i)
            if (un::Alive(only[i])) rs[nr++] = only[i];
    } else {
        std::vector<Object*> all = un::ComponentsInChildren(root, rendCls, true);
        for (Object* r : all)
            if (nr < kMaxRenderers) rs[nr++] = r;
    }
    if (nr == 0) return 0;
    Object* skips[kMaxSkip];
    int ns = LodSkips(root, skips, kMaxSkip);
    Vec3 rootPos = un::Position(root);
    Quat inv = un::Inverse(un::Rotation(root));
    Memo memo;
    int n = 0;
    for (int i = 0; i < nr && n < cap; ++i) {
        Object* r = rs[i];
        if (!un::Alive(r)) continue;
        bool skinned = un::IsA(r, smrCls);
        if (!skinned && !un::IsA(r, mrCls)) continue;
        if (Contains(skips, ns, r)) continue;
        if (strict && !rendEnabled.Bool(r, {}, true)) continue;
        if (rendShadowMode.ok() && rendShadowMode.Val<int>(r, {}, 1) == 3) continue;
        Object* go = un::GameObjectOf(r);
        Object* tr = un::TransformOf(r);
        if (!go || !tr || BadName(go)) continue;
        if (Hidden(tr, root, mk, strict, memo)) continue;
        Object* mesh = nullptr;
        if (skinned) {
            mesh = smrMesh.Call(r);
        } else {
            Object* mf = un::GetComponent(r, mfCls);
            mesh = mf ? mfMesh.Call(mf) : nullptr;
        }
        if (!un::Alive(mesh)) continue;
        bool good = false;
        Object* bx = meshBounds.Call(mesh, {}, &good);
        if (!good || !bx) continue;
        Box b = mono::Result<Box>(bx);
        float size = un::Len(b.e);
        if (!un::Finite(b.c) || !un::Finite(b.e) || !(size > 1e-5f) || size > 1e4f) continue;
        Object* mats = rendMats.Call(r);
        if (mono::Length(mats) == 0) continue;
        Vec3 pos = un::Rotate(inv, un::Sub(un::Position(tr), rootPos));
        Quat rot = un::QMul(inv, un::Rotation(tr));
        Vec3 scale = un::LossyScale(tr);
        if (!un::Finite(pos) || !un::Finite(scale) || un::Len(pos) > 1e4f) continue;
        if (std::fabs(scale.x) < 1e-4f || std::fabs(scale.y) < 1e-4f || std::fabs(scale.z) < 1e-4f) continue;
        Part& p = out[n++];
        p.mesh = mesh;
        p.mats = mats;
        p.mat = mk.SwapFor(r);
        p.pos = pos;
        p.rot = rot;
        p.scale = scale;
        p.box = b;
    }
    return n;
}

int CollectAny(Object* root, Object* const* only, int nOnly, const Marks& mk, Part* out, int cap) {
    int n = Collect(root, only, nOnly, mk, true, out, cap);
    if (n == 0) n = Collect(root, only, nOnly, mk, false, out, cap);
    return n;
}

int FromView(Object* view, Marks& mk, Part* out, int cap) {
    Object* only[kMaxRenderers];
    int no = 0;
    Object* defs = ivRenderers.Ref(view);
    size_t nd = mono::Length(defs);
    for (size_t i = 0; i < nd && i < 64 && no < kMaxRenderers; ++i) {
        Object* d = mono::At(defs, i);
        if (!d) continue;
        Object* r = Ref(d, rdRenderer);
        if (!r) continue;
        only[no++] = r;
        Object* dm = Ref(d, rdDefault);
        if (dm) mk.Swap(r, dm);
    }
    return CollectAny(view, no ? only : nullptr, no, mk, out, cap);
}

int GatherItem(const Ctx& c, int id, Marks& mk, Part* out, int cap) {
    Object* held = nullptr;
    Object* inv = c.w ? c.w->inventory : nullptr;
    Object* views = un::Alive(inv) ? invViews.Ref(inv) : nullptr;
    size_t nv = mono::Length(views);
    for (size_t i = 0; i < nv && i < 4096; ++i) {
        Object* v = mono::At(views, i);
        if (!v || ivId.Get<int>(v, -1) != id || !un::Alive(v)) continue;
        int n = FromView(v, mk, out, cap);
        if (n > 0) return n;
        if (!held) held = Ref(v, ivHeld);
    }
    Object* item = dbById.ok() ? dbById.Call(nullptr, {&id}) : nullptr;
    if (item) {
        for (un::Fd* f : {&itPickup, &itPickupMp, &itBare}) {
            Object* tr = Ref(item, *f);
            if (!tr) continue;
            int n = CollectAny(tr, nullptr, 0, mk, out, cap);
            if (n > 0) return n;
        }
    }
    if (held) return CollectAny(held, nullptr, 0, mk, out, cap);
    return 0;
}

Object* LoadPrefab(const char* name) {
    un::Class* goCls = un::Cls("UnityEngine.GameObject");
    if (!goCls || !resLoad.ok()) return nullptr;
    Object* path = mono::NewString(name);
    Object* type = un::TypeOf(goCls);
    Object* prefab = path && type ? resLoad.Call(nullptr, {path, type}) : nullptr;
    return un::Alive(prefab) ? prefab : nullptr;
}

Object* Spawner(const Ctx& c) {
    Object* held = spawnerHold.get();
    if (un::Alive(held)) return held;
    un::Class* smCls = un::Cls("spawnMutants");
    if (!smCls) return nullptr;
    for (const char* name : {"instantMutantSpawner", "instantMutantSpawnerDC"}) {
        Object* prefab = LoadPrefab(name);
        Object* sm = prefab ? un::GetComponent(prefab, smCls) : nullptr;
        if (sm) {
            spawnerHold.set(sm);
            return sm;
        }
    }
    if (c.now < spawnerRetry) return nullptr;
    spawnerRetry = c.now + 30.0;
    std::vector<Object*> all = un::FindAll(smCls);
    for (Object* sm : all)
        if (un::Alive(sm)) {
            spawnerHold.set(sm);
            return sm;
        }
    return nullptr;
}

Object* PaintedMat(Object* mp) {
    if (!mp) return nullptr;
    Object* arr = mpPainted.Ref(mp);
    size_t n = mono::Length(arr);
    for (size_t i = 0; i < n && i < 8; ++i) {
        Object* m = mono::At(arr, i);
        if (un::Alive(m)) return m;
    }
    return Ref(mp, mpLeader);
}

Object* LookMat(Object* mp, Object* bv, Look look, bool female) {
    Object* a = nullptr;
    Object* b = nullptr;
    switch (look) {
    case Look::Regular:
        a = Ref(mp, mpCannibal);
        b = Ref(bv, bvFemale);
        break;
    case Look::Painted:
        a = PaintedMat(mp);
        b = Ref(bv, bvPainted);
        break;
    case Look::Skinny:
        a = Ref(mp, mpSkinny);
        b = Ref(bv, bvSkinny);
        break;
    case Look::Fire: a = Ref(mp, mpFire); break;
    case Look::Dynamite: a = Ref(mp, mpDynamite); break;
    case Look::Pale:
    case Look::Skinned: a = Ref(mp, mpPale); break;
    default: break;
    }
    if (female) return b;
    return a ? a : b;
}

int GatherEnemy(const Ctx& c, int k, Marks& mk, Part* out, int cap) {
    if (k < 0 || k >= kEnemyCount) return 0;
    const EnemyPic& e = kEnemies[k];
    Object* sm = Spawner(c);
    if (!sm) return 0;
    Object* prefab = Ref(sm, smPrefabs[e.prefab]);
    if (!prefab) return 0;
    un::Class* mpCls = un::Cls("mutantPropManager");
    un::Class* bvCls = un::Cls("setupBodyVariation");
    un::Class* smrCls = un::Cls("UnityEngine.SkinnedMeshRenderer");
    Object* mp = FirstIn(prefab, mpCls);
    Object* bv = FirstIn(prefab, bvCls);
    Object* skin = nullptr;
    if (mp) {
        mk.Off(Ref(mp, mpLow));
        mk.Off(Ref(mp, mpLowSkinny));
        Object* body = Ref(mp, mpBody);
        if (body && smrCls) skin = un::GetComponent(body, smrCls);
        if (e.look == Look::Skinned) mk.On(Ref(mp, mpMask));
    }
    if (bv) {
        mk.Off(un::GameObjectOf(Ref(bv, bvLow)));
        mk.Off(un::GameObjectOf(Ref(bv, bvLowSkinny)));
        if (!skin) skin = Ref(bv, bvSkin);
    }
    Object* mat = LookMat(mp, bv, e.look, e.prefab == kFemale);
    if (skin && mat) mk.Swap(skin, mat);
    return CollectAny(prefab, nullptr, 0, mk, out, cap);
}

Object* PoolPrefab(const char* id) {
    if (!pmPools.ok() || !poolsHas.ok() || !poolsGet.ok() || !prefabsHas.ok() || !prefabsGet.ok()) return nullptr;
    Object* pools = pmPools.Static();
    if (!pools) return nullptr;
    Object* key = mono::NewString("creatures");
    if (!key || !poolsHas.Bool(pools, {key})) return nullptr;
    Object* pool = poolsGet.Call(pools, {key});
    if (!un::Alive(pool)) return nullptr;
    Object* prefabs = spPrefabs.Ref(pool);
    std::string want = std::string(id) + "Go";
    Object* name = mono::NewString(want.c_str());
    if (!prefabs || !name || !prefabsHas.Bool(prefabs, {name})) return nullptr;
    Object* tr = prefabsGet.Call(prefabs, {name});
    return un::Alive(tr) ? tr : nullptr;
}

Object* ZonePrefab(const char* id) {
    un::Class* zc = un::Cls("AnimalSpawnZone");
    if (!zc || !szSpawns.ok() || !scPrefab.ok()) return nullptr;
    std::vector<Object*> zones = un::FindAll(zc);
    for (size_t z = 0; z < zones.size() && z < 64; ++z) {
        Object* arr = szSpawns.Ref(zones[z]);
        size_t n = mono::Length(arr);
        for (size_t i = 0; i < n && i < 16; ++i) {
            Object* cfg = mono::At(arr, i);
            Object* go = cfg ? Ref(cfg, scPrefab) : nullptr;
            if (go && NameHas(go, id)) return go;
        }
    }
    return nullptr;
}

Object* LiveAnimal(const char* id) {
    un::Class* ac = un::Cls("animalHealth");
    if (!ac) return nullptr;
    std::vector<Object*> all = un::FindAll(ac);
    for (size_t i = 0; i < all.size() && i < 128; ++i) {
        Object* cur = un::TransformOf(all[i]);
        Object* best = nullptr;
        for (int d = 0; d < 8 && un::Alive(cur); ++d) {
            if (NameHas(cur, id)) best = cur;
            cur = trParent.Call(cur);
        }
        if (best) return best;
    }
    return nullptr;
}

int GatherAnimal(int k, Marks& mk, Part* out, int cap) {
    if (k < 0 || k >= kAnimalCount) return 0;
    const char* id = kAnimals[k];
    Object* src = PoolPrefab(id);
    if (!src) src = ZonePrefab(id);
    if (!src) src = LiveAnimal(id);
    if (!src) return 0;
    Object* sa = FirstIn(src, un::Cls("SkinAnimal"));
    if (sa) {
        mk.Off(Ref(sa, saSheen));
        mk.Off(Ref(sa, saPickup));
        mk.Off(un::GameObjectOf(Ref(sa, saAfter)));
    }
    Object* ah = FirstIn(src, un::Cls("animalHealth"));
    if (ah)
        for (un::Fd* f : {&ahRagdoll, &ahRagdollFire, &ahRagdollTrap, &ahExploded, &ahFire}) mk.Off(Ref(ah, *f));
    return CollectAny(src, nullptr, 0, mk, out, cap);
}

bool RigAlive() {
    if (!un::Alive(rig.go.get()) || !un::Alive(rig.cam.get()) || !un::Alive(rig.rt.get()) || !un::Alive(rig.tex.get())) return false;
    for (int i = 0; i < 3; ++i)
        if (!un::Alive(rig.light[i].get()) || !un::Alive(rig.lightGo[i].get())) return false;
    return rig.layer >= 0;
}

void DropRig() {
    Object* cam = rig.cam.get();
    if (un::Alive(cam)) {
        un::SetEnabled(cam, false);
        camSetTarget.Call(cam, {nullptr});
    }
    for (int i = 0; i < 3; ++i) {
        Object* li = rig.light[i].get();
        if (un::Alive(li)) un::SetEnabled(li, false);
        Object* lg = rig.lightGo[i].get();
        if (un::Alive(lg)) un::Destroy(lg);
        rig.light[i].reset();
        rig.lightGo[i].reset();
    }
    Object* rt = rig.rt.get();
    if (un::Alive(rt)) {
        rtRelease.Call(rt);
        un::Destroy(rt);
    }
    Object* tex = rig.tex.get();
    if (un::Alive(tex)) un::Destroy(tex);
    Object* go = rig.go.get();
    if (un::Alive(go)) un::Destroy(go);
    rig.go.reset();
    rig.cam.reset();
    rig.rt.reset();
    rig.tex.reset();
    rig.layer = -1;
}

int PickLayer() {
    uint32_t mask = 0xFFFFFFFFu;
    Object* mainCam = un::MainCamera();
    if (mainCam && camMask.ok()) mask = (uint32_t)camMask.Val<int>(mainCam, {}, -1);
    for (int pass = 0; pass < 3; ++pass)
        for (int l = 30; l >= 8; --l) {
            bool seen = ((mask >> l) & 1u) != 0;
            bool named = !un::LayerName(l).empty();
            if (pass == 0 && !seen && !named) return l;
            if (pass == 1 && !seen) return l;
            if (pass == 2 && !named) return l;
        }
    return 30;
}

bool MakeRig() {
    if (RigAlive()) return true;
    DropRig();
    un::Class* camCls = un::Cls("UnityEngine.Camera");
    un::Class* lightCls = un::Cls("UnityEngine.Light");
    un::Class* rtCls = un::Cls("UnityEngine.RenderTexture");
    un::Class* texCls = un::Cls("UnityEngine.Texture2D");
    if (!camCls || !lightCls || !rtCls || !texCls) return false;
    if (!camRender.ok() || !camSetTarget.ok() || !camSetBg.ok() || !camSetMask.ok() || !camSetClear.ok() || !rtCtor.ok() ||
        !rtActive.ok() || !rtSetActive.ok() || !texCtor.ok() || !texRead.ok() || !texPixels.ok() || !lightSetType.ok() ||
        !lightSetMask.ok() || !mfSetMesh.ok() || !rendSetMats.ok())
        return false;
    int layer = PickLayer();
    int bit = 1 << layer;
    Object* go = un::NewGameObject("FathomPictureCamera");
    if (!go) return false;
    rig.go.set(go);
    Hide(go);
    un::SetPosition(go, kSpot);
    Object* cam = un::AddComponent(go, camCls);
    if (!cam) {
        DropRig();
        return false;
    }
    un::SetEnabled(cam, false);
    rig.cam.set(cam);
    Hide(cam);
    int solid = 2, none = 0;
    float fov = kFov, depth = -100.0f;
    uint8_t no = 0;
    camSetClear.Call(cam, {&solid});
    camSetMask.Call(cam, {&bit});
    camSetFov.Call(cam, {&fov});
    camSetOcclusion.Call(cam, {&no});
    camSetDepthMode.Call(cam, {&none});
    camSetEvents.Call(cam, {&none});
    camSetDepth.Call(cam, {&depth});
    camSetMsaa.Call(cam, {&no});
    int w = kSize, h = kSize, zbits = 24;
    bool ok = false;
    Object* rt = mono::New(rtCls);
    if (rt) rtCtor.Call(rt, {&w, &h, &zbits}, &ok);
    if (!ok || !un::Alive(rt)) {
        DropRig();
        return false;
    }
    rig.rt.set(rt);
    Hide(rt);
    rtCreate.Call(rt);
    camSetTarget.Call(cam, {rt});
    int fmt = 4;
    ok = false;
    Object* tex = mono::New(texCls);
    if (tex) texCtor.Call(tex, {&w, &h, &fmt, &no}, &ok);
    if (!ok || !un::Alive(tex)) {
        DropRig();
        return false;
    }
    rig.tex.set(tex);
    Hide(tex);
    const un::Color colors[3] = {{1.0f, 0.96f, 0.9f, 1.0f}, {0.82f, 0.88f, 1.0f, 1.0f}, {1.0f, 1.0f, 1.0f, 1.0f}};
    const float power[3] = {0.95f, 0.42f, 0.6f};
    for (int i = 0; i < 3; ++i) {
        Object* lg = un::NewGameObject("FathomPictureLight");
        if (!lg) {
            DropRig();
            return false;
        }
        rig.lightGo[i].set(lg);
        Hide(lg);
        un::SetPosition(lg, kSpot);
        Object* li = un::AddComponent(lg, lightCls);
        if (!li) {
            DropRig();
            return false;
        }
        un::SetEnabled(li, false);
        rig.light[i].set(li);
        Hide(li);
        int directional = 1, pixel = 1;
        un::Color col = colors[i];
        float pw = power[i];
        lightSetType.Call(li, {&directional});
        lightSetMask.Call(li, {&bit});
        lightSetShadows.Call(li, {&none});
        lightSetMode.Call(li, {&pixel});
        lightSetColor.Call(li, {&col});
        lightSetIntensity.Call(li, {&pw});
    }
    rig.layer = layer;
    LOG("pictures: camera ready on layer %d", layer);
    return true;
}

Object* Build(Part* parts, int n, int layer) {
    un::Class* mfCls = un::Cls("UnityEngine.MeshFilter");
    un::Class* mrCls = un::Cls("UnityEngine.MeshRenderer");
    if (!mfCls || !mrCls) return nullptr;
    Object* root = un::NewGameObject("FathomPicture");
    if (!root) return nullptr;
    Hide(root);
    un::SetLayer(root, layer);
    un::SetPosition(root, kSpot);
    int made = 0;
    for (int i = 0; i < n; ++i) {
        Part& p = parts[i];
        if (!un::Alive(p.mesh)) continue;
        Object* go = un::NewGameObject("FathomPicturePart");
        if (!go) continue;
        Hide(go);
        un::SetLayer(go, layer);
        un::SetParent(go, root, false);
        un::SetLocalPosition(go, p.pos);
        un::SetLocalRotation(go, p.rot);
        un::SetLocalScale(go, p.scale);
        Object* mf = un::AddComponent(go, mfCls);
        Object* mr = mf ? un::AddComponent(go, mrCls) : nullptr;
        if (!mr) continue;
        mfSetMesh.Call(mf, {p.mesh});
        rendSetMats.Call(mr, {p.mats});
        if (p.mat && mono::Length(p.mats) == 1) rendSetMat.Call(mr, {p.mat});
        int off = 0;
        uint8_t no = 0;
        rendSetShadowMode.Call(mr, {&off});
        rendSetReceive.Call(mr, {&no});
        rendSetProbes.Call(mr, {&off});
        ++made;
    }
    if (made == 0) {
        un::SetActive(root, false);
        un::Destroy(root);
        return nullptr;
    }
    return root;
}

bool Grab(Object* rt, Object* tex, std::vector<uint8_t>& px) {
    rtSetActive.Call(nullptr, {rt});
    un::Rect rect{0.0f, 0.0f, (float)kSize, (float)kSize};
    int zero = 0;
    uint8_t no = 0;
    bool ok = false;
    texRead.Call(tex, {&rect, &zero, &zero, &no}, &ok);
    if (!ok) return false;
    Object* arr = texPixels.Call(tex);
    size_t n = mono::Length(arr);
    if (n != (size_t)kSize * kSize) return false;
    const uint8_t* d = (const uint8_t*)mono::Data(arr, 4);
    if (!d) return false;
    px.assign(d, d + n * 4);
    return true;
}

bool Compose(const std::vector<uint8_t>& pb, const std::vector<uint8_t>& pw, std::vector<uint8_t>& out) {
    out.assign((size_t)kOut * kOut * 4, 0);
    int solid = 0, edge = 0;
    for (int oy = 0; oy < kOut; ++oy)
        for (int ox = 0; ox < kOut; ++ox) {
            float sa = 0.0f, sr = 0.0f, sg = 0.0f, sb = 0.0f;
            for (int dy = 0; dy < 2; ++dy)
                for (int dx = 0; dx < 2; ++dx) {
                    int sx = ox * 2 + dx;
                    int sy = kSize - 1 - (oy * 2 + dy);
                    size_t at = ((size_t)sy * kSize + sx) * 4;
                    float br = pb[at] / 255.0f, bg = pb[at + 1] / 255.0f, bb = pb[at + 2] / 255.0f;
                    float wr = pw[at] / 255.0f, wg = pw[at + 1] / 255.0f, wb = pw[at + 2] / 255.0f;
                    float a = std::clamp(1.0f - ((wr - br) + (wg - bg) + (wb - bb)) / 3.0f, 0.0f, 1.0f);
                    sa += a;
                    sr += br;
                    sg += bg;
                    sb += bb;
                }
            float a = sa / 4.0f;
            if (a < 0.012f) continue;
            float inv = 1.0f / sa;
            uint8_t* d = &out[((size_t)oy * kOut + ox) * 4];
            d[0] = (uint8_t)std::lround(std::clamp(sr * inv, 0.0f, 1.0f) * 255.0f);
            d[1] = (uint8_t)std::lround(std::clamp(sg * inv, 0.0f, 1.0f) * 255.0f);
            d[2] = (uint8_t)std::lround(std::clamp(sb * inv, 0.0f, 1.0f) * 255.0f);
            d[3] = (uint8_t)std::lround(std::clamp(a, 0.0f, 1.0f) * 255.0f);
            if (a > 0.5f) ++solid;
            if ((ox == 0 || oy == 0 || ox == kOut - 1 || oy == kOut - 1) && a > 0.8f) ++edge;
        }
    return solid >= 8 && edge < (kOut * 4 - 4) / 2;
}

bool Shoot(const Part* parts, int n, bool creature, std::vector<uint8_t>& out) {
    Vec3 pts[kMaxParts * 8];
    int np = 0;
    for (int i = 0; i < n && i < kMaxParts; ++i) {
        const Part& p = parts[i];
        for (int k = 0; k < 8; ++k) {
            Vec3 l{p.box.c.x + ((k & 1) ? p.box.e.x : -p.box.e.x), p.box.c.y + ((k & 2) ? p.box.e.y : -p.box.e.y),
                   p.box.c.z + ((k & 4) ? p.box.e.z : -p.box.e.z)};
            Vec3 s{l.x * p.scale.x, l.y * p.scale.y, l.z * p.scale.z};
            Vec3 w = un::Add(p.pos, un::Rotate(p.rot, s));
            if (un::Finite(w)) pts[np++] = w;
        }
    }
    if (np == 0) return false;
    Vec3 lo = pts[0], hi = pts[0];
    for (int i = 1; i < np; ++i) {
        lo = {std::min(lo.x, pts[i].x), std::min(lo.y, pts[i].y), std::min(lo.z, pts[i].z)};
        hi = {std::max(hi.x, pts[i].x), std::max(hi.y, pts[i].y), std::max(hi.z, pts[i].z)};
    }
    Vec3 c0 = un::Mul(un::Add(lo, hi), 0.5f);
    Vec3 half = un::Mul(un::Sub(hi, lo), 0.5f);
    float ex[3] = {half.x, half.y, half.z};
    const Vec3 axes[3] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}};
    int thin = 0, wide = 0;
    for (int i = 1; i < 3; ++i) {
        if (ex[i] < ex[thin]) thin = i;
        if (ex[i] > ex[wide]) wide = i;
    }
    if (thin == wide) wide = (thin + 1) % 3;
    int mid = 3 - thin - wide;
    if (ex[wide] < 1e-4f || ex[wide] > 500.0f) return false;
    Vec3 toCam;
    Vec3 up{0, 1, 0};
    if (creature) {
        toCam = un::Norm(Vec3{0.55f, 0.3f, 1.0f});
    } else {
        if (ex[thin] < 0.45f * ex[wide])
            toCam = un::Add(axes[thin], un::Add(un::Mul(axes[(thin + 1) % 3], 0.3f), un::Mul(axes[(thin + 2) % 3], 0.2f)));
        else
            toCam = Vec3{0.6f, 0.55f, 0.75f};
        toCam = un::Norm(toCam);
    }
    Vec3 f = un::Mul(toCam, -1.0f);
    if (!creature) {
        Vec3 along = axes[wide];
        Vec3 lp = un::Sub(along, un::Mul(f, un::Dot(along, f)));
        if (ex[wide] > 2.0f * std::max(ex[mid], 1e-4f) && un::Len(lp) > 0.3f) {
            Vec3 a = un::Norm(lp);
            up = un::Norm(un::Add(a, un::Cross(f, a)));
        } else if (std::fabs(un::Dot(f, up)) > 0.9f) {
            up = un::Len(lp) > 0.3f ? un::Norm(lp) : axes[(thin + 1) % 3];
        }
    }
    Vec3 R = un::Norm(un::Cross(up, f));
    if (un::Len(R) < 0.5f) R = un::Norm(un::Cross(Vec3{0, 0, 1}, f));
    if (un::Len(R) < 0.5f) R = Vec3{1, 0, 0};
    Vec3 U = un::Cross(f, R);
    float xmin = 1e9f, xmax = -1e9f, ymin = 1e9f, ymax = -1e9f;
    for (int i = 0; i < np; ++i) {
        Vec3 q = un::Sub(pts[i], c0);
        float x = un::Dot(q, R), y = un::Dot(q, U);
        xmin = std::min(xmin, x);
        xmax = std::max(xmax, x);
        ymin = std::min(ymin, y);
        ymax = std::max(ymax, y);
    }
    Vec3 c = un::Add(c0, un::Add(un::Mul(R, (xmin + xmax) * 0.5f), un::Mul(U, (ymin + ymax) * 0.5f)));
    float th = std::tan(kFov * 0.5f * 3.14159265f / 180.0f);
    const float pad = 1.08f;
    float D = 0.0f, zmin = 1e9f, zmax = -1e9f;
    for (int i = 0; i < np; ++i) {
        Vec3 q = un::Sub(pts[i], c);
        float x = un::Dot(q, R), y = un::Dot(q, U), z = un::Dot(q, f);
        D = std::max(D, std::max(std::fabs(x), std::fabs(y)) * pad / th - z);
        zmin = std::min(zmin, z);
        zmax = std::max(zmax, z);
    }
    D = std::max(D, -zmin + 0.05f);
    if (!std::isfinite(D) || D > 4000.0f) return false;
    float nearZ = std::max(0.01f, (D + zmin) * 0.5f);
    float farZ = D + zmax + 1.0f + (zmax - zmin);
    Object* cam = rig.cam.get();
    Object* camGo = rig.go.get();
    Object* rt = rig.rt.get();
    Object* tex = rig.tex.get();
    if (!un::Alive(cam) || !un::Alive(camGo) || !un::Alive(rt) || !un::Alive(tex)) return false;
    un::SetEnabled(cam, false);
    un::SetPosition(camGo, un::Add(kSpot, un::Sub(c, un::Mul(f, D))));
    un::SetRotation(camGo, un::LookRotation(f, U));
    camSetNear.Call(cam, {&nearZ});
    camSetFar.Call(cam, {&farZ});
    camSetTarget.Call(cam, {rt});
    const Vec3 dirs[3] = {un::Norm(un::Add(f, un::Add(un::Mul(U, -0.8f), un::Mul(R, 0.55f)))),
                          un::Norm(un::Add(un::Mul(f, 0.8f), un::Add(un::Mul(U, 0.25f), un::Mul(R, -0.9f)))),
                          un::Norm(un::Add(un::Mul(f, -0.9f), un::Add(un::Mul(U, -0.6f), un::Mul(R, 0.25f))))};
    Object* lights[3] = {};
    for (int i = 0; i < 3; ++i) {
        Object* lg = rig.lightGo[i].get();
        Object* li = rig.light[i].get();
        if (!un::Alive(lg) || !un::Alive(li)) continue;
        un::SetRotation(lg, un::LookRotation(dirs[i], U));
        un::SetEnabled(li, true);
        lights[i] = li;
    }
    Object* prev = rtActive.Call(nullptr);
    std::vector<uint8_t> pb, pw;
    un::Color black{0.0f, 0.0f, 0.0f, 0.0f};
    un::Color white{1.0f, 1.0f, 1.0f, 0.0f};
    bool ok = false;
    camSetBg.Call(cam, {&black});
    camRender.Call(cam, {}, &ok);
    if (ok) ok = Grab(rt, tex, pb);
    if (ok) {
        ok = false;
        camSetBg.Call(cam, {&white});
        camRender.Call(cam, {}, &ok);
        if (ok) ok = Grab(rt, tex, pw);
    }
    for (int i = 0; i < 3; ++i)
        if (lights[i]) un::SetEnabled(lights[i], false);
    rtSetActive.Call(nullptr, {un::Alive(prev) ? prev : nullptr});
    if (!ok) return false;
    return Compose(pb, pw, out);
}

void Sink(void* ctx, void* data, int size) {
    std::vector<uint8_t>* v = (std::vector<uint8_t>*)ctx;
    if (data && size > 0) v->insert(v->end(), (uint8_t*)data, (uint8_t*)data + size);
}

bool WriteBytes(const std::wstring& path, const void* data, size_t n) {
    std::wstring tmp = path + L".tmp";
    HANDLE h = CreateFileW(tmp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    DWORD done = 0;
    BOOL ok = WriteFile(h, data, (DWORD)n, &done, nullptr);
    CloseHandle(h);
    if (!ok || done != (DWORD)n || !MoveFileExW(tmp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING)) {
        DeleteFileW(tmp.c_str());
        return false;
    }
    return true;
}

Result Picture(const Ctx& c, const Job& j, const std::wstring& path) {
    Part parts[kMaxParts];
    Marks mk;
    int n = 0;
    if (j.kind == Kind::Item) n = GatherItem(c, j.index, mk, parts, kMaxParts);
    else if (j.kind == Kind::Enemy) n = GatherEnemy(c, j.index, mk, parts, kMaxParts);
    else n = GatherAnimal(j.index, mk, parts, kMaxParts);
    if (n <= 0) return Result::NoSource;
    Object* root = Build(parts, n, rig.layer);
    if (!root) return Result::Failed;
    std::vector<uint8_t> px;
    bool ok = Shoot(parts, n, j.kind != Kind::Item, px);
    un::SetActive(root, false);
    un::Destroy(root);
    if (!ok) return Result::Failed;
    std::vector<uint8_t> png;
    if (!stbi_write_png_to_func(&Sink, &png, kOut, kOut, 4, px.data(), kOut * 4) || png.size() < 64) return Result::Failed;
    return WriteBytes(path, png.data(), png.size()) ? Result::Done : Result::Failed;
}

bool BuildJobs() {
    std::vector<Job> out;
    for (int i = 0; i < kEnemyCount; ++i) out.push_back({kEnemies[i].id, Kind::Enemy, i});
    for (int i = 0; i < kAnimalCount; ++i) out.push_back({kAnimals[i], Kind::Animal, i});
    Object* arr = dbItems.ok() ? dbItems.Call(nullptr) : nullptr;
    size_t n = mono::Length(arr);
    if ((!arr || n == 0) && ++listTries < 10) return false;
    std::unordered_set<int> seen;
    for (size_t i = 0; i < n && i < 4096; ++i) {
        Object* it = mono::At(arr, i);
        if (!it) continue;
        int id = itId.Get<int>(it, 0);
        int type = itType.Get<int>(it, 0);
        if (id <= 0 || (type & 1024) || !seen.insert(id).second) continue;
        if (mono::Str(itName.Ref(it)).empty()) continue;
        out.push_back({std::to_string(id), Kind::Item, id});
    }
    jobs = std::move(out);
    listed = true;
    LOG("pictures: %d to check", (int)jobs.size());
    return true;
}

void Finish(const std::wstring& dir) {
    DropRig();
    finished = true;
    if (sinceAtlas > 0) overlay::LoadAtlas(dir);
    sinceAtlas = 0;
    LOG("pictures ready: %d made so far, %d without a model, %d failed", written, (int)missing.size(), failed);
}

void GiveUp(const std::wstring& dir) {
    DropRig();
    gaveUp = true;
    if (sinceAtlas > 0) overlay::LoadAtlas(dir);
    sinceAtlas = 0;
    LOG("pictures stopped after %d failures (%d made)", failed, written);
}

double Ms(std::chrono::steady_clock::time_point t0) {
    return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
}

}

bool Resolve() { return true; }

bool Supported(const std::string&) { return false; }

bool HostOnly(const std::string&) { return false; }

bool SoloOnly(const std::string&) { return false; }

bool GameFlag(const std::string&) { return false; }

void Tick(const tf::Ctx& c) {
    if (!c.ready() || c.w->dead) {
        if (rig.go.held()) DropRig();
        readyAt = -1.0;
        return;
    }
    if (finished || gaveUp) return;
    if (readyAt < 0.0) {
        readyAt = c.now;
        return;
    }
    if (c.now - readyAt < kStartDelay || c.now < nextWork) return;
    const std::wstring& folder = tf::Folder();
    if (folder.empty()) {
        finished = true;
        return;
    }
    if (!listed && !BuildJobs()) {
        nextWork = c.now + 2.0;
        return;
    }
    std::wstring dir = folder + L"\\icons";
    if (!dirMade) {
        CreateDirectoryW(dir.c_str(), nullptr);
        dirMade = true;
    }
    auto t0 = std::chrono::steady_clock::now();
    int shots = 0, checks = 0;
    while (next < jobs.size() && shots < 1 && checks < 64) {
        const Job& j = jobs[next];
        ++checks;
        if (missing.count(j.key) || broken.count(j.key)) {
            ++next;
            continue;
        }
        std::wstring path = dir + L"\\" + std::wstring(j.key.begin(), j.key.end()) + L".png";
        if (GetFileAttributesW(path.c_str()) != INVALID_FILE_ATTRIBUTES) {
            ++next;
            continue;
        }
        if (!MakeRig()) {
            if (++rigFails >= 3) {
                LOG("pictures: the picture camera could not be made");
                GiveUp(dir);
                return;
            }
            nextWork = c.now + 5.0;
            return;
        }
        Result r = Picture(c, j, path);
        ++next;
        if (r != Result::NoSource) ++shots;
        if (r == Result::Done) {
            ++written;
            ++sinceAtlas;
            failRun = 0;
        } else if (r == Result::NoSource) {
            missing.insert(j.key);
        } else {
            broken.insert(j.key);
            ++failed;
            ++failRun;
        }
        if ((written == 0 && failed >= 12) || failRun >= 30) {
            GiveUp(dir);
            return;
        }
        if (sinceAtlas >= 40) {
            overlay::LoadAtlas(dir);
            sinceAtlas = 0;
        }
        if (Ms(t0) >= 3.0) break;
    }
    if (shots > 0) nextWork = c.now + 0.05;
    if (Ms(t0) > 8.0) nextWork = c.now + 0.1;
    if (next >= jobs.size()) Finish(dir);
}

void Release(const tf::Ctx& c) {
    (void)c;
    DropRig();
    spawnerHold.reset();
    spawnerRetry = 0.0;
    readyAt = -1.0;
    nextWork = 0.0;
    next = 0;
    finished = false;
    missing.clear();
}

void Action(const std::string& id, const tf::Ctx& c) {
    (void)id;
    (void)c;
}

}
