#include "ingame/groups.h"
#include "ingame/overlay.h"
#include <windows.h>
#include <algorithm>
#include <cctype>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <cwchar>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>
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

struct BoneW {
    float w[4];
    int i[4];
};

struct Space {
    Vec3 pos;
    Quat inv;
};

struct Basis {
    Vec3 R{1, 0, 0}, U{0, 1, 0}, F{0, 0, 1};
};

struct Extent {
    float lo[3] = {1e9f, 1e9f, 1e9f};
    float hi[3] = {-1e9f, -1e9f, -1e9f};
    int count = 0;

    void Add(const Basis& b, Vec3 p) {
        if (!un::Finite(p)) return;
        float v[3] = {un::Dot(p, b.R), un::Dot(p, b.U), un::Dot(p, b.F)};
        for (int k = 0; k < 3; ++k) {
            lo[k] = std::min(lo[k], v[k]);
            hi[k] = std::max(hi[k], v[k]);
        }
        ++count;
    }
    float Size() const { return count ? std::max({hi[0] - lo[0], hi[1] - lo[1], hi[2] - lo[2]}) : 0.0f; }
};

const int kSize = 128;
const int kOut = 64;
const int kMaxParts = 40;
const int kMaxRenderers = 96;
const int kMaxMarks = 16;
const int kMaxMemo = 160;
const int kMaxSkip = 64;
const int kMaxBones = 1024;
const int kMaxVerts = 400000;
const int kEdgeWhole = (kOut * 4 - 4) / 2;
const int kEdgeCrop = (kOut * 4 - 4) * 17 / 20;
const float kFov = 20.0f;
const double kStartDelay = 6.0;
const Vec3 kSpot{0.0f, -5000.0f, 0.0f};
const Vec3 kFrontCam{0.3f, 0.12f, 1.0f};
const char* const kHeadStamp = "head 3";
const char* const kClothStamp = "cloth 1";
const wchar_t* const kIndexFile = L"\\pictures.txt";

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
un::Fn smrBones("UnityEngine.SkinnedMeshRenderer", "get_bones", 0);
un::Fn smrRoot("UnityEngine.SkinnedMeshRenderer", "get_rootBone", 0);
un::Fn smrLocal("UnityEngine.SkinnedMeshRenderer", "get_localBounds", 0);
un::Fn smrBake("UnityEngine.SkinnedMeshRenderer", "BakeMesh", 1);
un::Fn meshCtor("UnityEngine.Mesh", ".ctor", 0);
un::Fn meshBounds("UnityEngine.Mesh", "get_bounds", 0);
un::Fn meshRecalc("UnityEngine.Mesh", "RecalculateBounds", 0);
un::Fn meshCount("UnityEngine.Mesh", "get_vertexCount", 0);
un::Fn meshReadable("UnityEngine.Mesh", "get_isReadable", 0);
un::Fn meshVerts("UnityEngine.Mesh", "get_vertices", 0);
un::Fn meshWeights("UnityEngine.Mesh", "get_boneWeights", 0);
un::Fn meshPoses("UnityEngine.Mesh", "get_bindposes", 0);
un::Fn animHuman("UnityEngine.Animator", "get_isHuman", 0);
un::Fn animBone("UnityEngine.Animator", "GetBoneTransform", 1);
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

un::Fn cdItems("TheForest.Player.Clothing.ClothingItemDatabase", "get_Items", 0);
un::Fn cdById("TheForest.Player.Clothing.ClothingItemDatabase", "ClothingItemById", {"System.Int32"});
un::Fd cdInstance("TheForest.Player.Clothing.ClothingItemDatabase", "_instance");
un::Fd ciId("TheForest.Player.Clothing.ClothingItem", "_id");
un::Fd ciName("TheForest.Player.Clothing.ClothingItem", "_name");
un::Fd ciDisplayName("TheForest.Player.Clothing.ClothingItem", "_displayName");
un::Fd ciDisplay("TheForest.Player.Clothing.ClothingItem", "_displayType");
un::Fd ciMeshes("TheForest.Player.Clothing.ClothingItem", "_meshLods");
un::Fd ciMats("TheForest.Player.Clothing.ClothingItem", "_materials");
un::Fd ciMatSets("TheForest.Player.Clothing.ClothingItem", "_materialVariations");
un::Fd msMats("TheForest.Player.Clothing.MaterialSet", "_materials");
un::Fd lpClothing("TheForest.Utils.LocalPlayer", "Clothing");
un::Fd pcVariation("TheForest.Player.Clothing.PlayerClothing", "_playerVariation");
un::Fd pvHat("CoopPlayerVariations", "Hat");
un::Fd pvTop("CoopPlayerVariations", "Top");
un::Fd pvPants("CoopPlayerVariations", "Pants");
un::Fd pvVariations("CoopPlayerVariations", "Variations");
un::Fd pvActive("CoopPlayerVariations", "_activeVariationIndex");
un::Fd vTShirt("CoopPlayerVariation", "TShirt");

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

enum class Frame { Head, Near, Body };

struct View {
    float yaw = 38.8f;
    float elev = 0.16f;
    float below = 0.6f;
    Frame frame = Frame::Head;
    Vec3 a{}, z{};
};

struct AnimalView {
    const char* id;
    Vec3 lo, hi;
};

const AnimalView kAnimalViews[] = {
    {"rabbit", {0.25f, 0.45f, 0.7f}, {0.75f, 0.92f, 1.0f}},    {"lizard", {0.3f, 0.25f, 0.9f}, {0.7f, 0.85f, 1.0f}},
    {"raccoon", {0.25f, 0.6f, 0.8f}, {0.75f, 1.0f, 1.0f}},     {"squirrel", {0.25f, 0.5f, 0.78f}, {0.75f, 0.95f, 1.0f}},
    {"boar", {0.2f, 0.45f, 0.72f}, {0.8f, 0.9f, 1.0f}},        {"turtle", {0.35f, 0.35f, 0.88f}, {0.65f, 0.75f, 1.0f}},
    {"tortoise", {0.35f, 0.3f, 0.86f}, {0.65f, 0.62f, 1.0f}}, {"crocodile", {0.3f, 0.05f, 0.8f}, {0.7f, 0.7f, 1.0f}},
};

const int kEnemyCount = (int)(sizeof(kEnemies) / sizeof(kEnemies[0]));
const int kAnimalCount = (int)(sizeof(kAnimals) / sizeof(kAnimals[0]));

struct Part {
    Object* mesh = nullptr;
    Object* src = nullptr;
    Object* mats = nullptr;
    Object* mat = nullptr;
    Object* tr = nullptr;
    Object* smr = nullptr;
    Object* baked = nullptr;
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

enum class Kind { Item, Enemy, Animal, Cloth };
enum class Style { Item, Front, Head };
enum class Result { Done, NoSource, Failed };

const int kKinds = 4;

struct Job {
    std::string key;
    Kind kind = Kind::Item;
    int index = 0;
    std::string stamp;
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
bool clothesQueued = false;
int clothTries = 0;
double clothRetry = 0.0;
bool finished = false;
bool gaveUp = false;
bool scanned = false;
bool indexLoaded = false;
bool indexDirty = false;
double readyAt = -1.0;
double nextWork = 0.0;
double nextSave = 0.0;
int written = 0, failed = 0, failRun = 0, sinceAtlas = 0, rigFails = 0;
int kindDone[kKinds] = {}, kindFail[kKinds] = {};
bool kindOff[kKinds] = {};
std::wstring dir;
std::unordered_set<std::string> have;
std::unordered_map<std::string, std::string> stamps;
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

bool AnyAlive(Object* arr) {
    size_t n = mono::Length(arr);
    for (size_t i = 0; i < n && i < 32; ++i)
        if (un::Alive(mono::At(arr, i))) return true;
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

Vec3 Scaled(Vec3 a, Vec3 s) { return {a.x * s.x, a.y * s.y, a.z * s.z}; }

Vec3 Place(const Part& p, Vec3 v) { return un::Add(p.pos, un::Rotate(p.rot, Scaled(v, p.scale))); }

Vec3 Point(const Basis& b, float x, float y, float z) { return un::Add(un::Mul(b.R, x), un::Add(un::Mul(b.U, y), un::Mul(b.F, z))); }

bool Near(float a, float b) { return b > 1e-6f && a > b / 3.0f && a < b * 3.0f; }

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

int Collect(Object* rootAny, Object* const* only, int nOnly, const Marks& mk, bool strict, bool skinOnly, Part* out, int cap) {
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
        if (!skinned && (skinOnly || !un::IsA(r, mrCls))) continue;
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
        p = Part{};
        p.mesh = mesh;
        p.src = mesh;
        p.mats = mats;
        p.mat = mk.SwapFor(r);
        p.tr = tr;
        p.smr = skinned ? r : nullptr;
        p.pos = pos;
        p.rot = rot;
        p.scale = scale;
        p.box = b;
    }
    return n;
}

int CollectAny(Object* root, Object* const* only, int nOnly, const Marks& mk, Part* out, int cap, bool skinOnly = false) {
    int n = Collect(root, only, nOnly, mk, true, skinOnly, out, cap);
    if (n == 0) n = Collect(root, only, nOnly, mk, false, skinOnly, out, cap);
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

int GatherEnemy(const Ctx& c, int k, Marks& mk, Part* out, int cap, Object*& root) {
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
    root = prefab;
    return CollectAny(prefab, nullptr, 0, mk, out, cap, true);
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

int GatherAnimal(int k, Marks& mk, Part* out, int cap, Object*& root) {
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
    root = src;
    return CollectAny(src, nullptr, 0, mk, out, cap, true);
}

Object* ClothSlot(int display) {
    Object* pc = lpClothing.Static();
    Object* pv = un::Alive(pc) ? Ref(pc, pcVariation) : nullptr;
    if (!pv) return nullptr;
    if (display == 64) return Ref(pv, pvHat);
    if (display == 32) return Ref(pv, pvPants);
    if (display != 16) return Ref(pv, pvTop);
    Object* arr = pvVariations.Ref(pv);
    size_t n = mono::Length(arr);
    int active = pvActive.Get<int>(pv, 0);
    if (active >= 0 && (size_t)active < n) {
        Object* v = mono::At(arr, (size_t)active);
        Object* t = v ? Ref(v, vTShirt) : nullptr;
        if (t) return t;
    }
    for (size_t i = 0; i < n && i < 16; ++i) {
        Object* v = mono::At(arr, i);
        Object* t = v ? Ref(v, vTShirt) : nullptr;
        if (t) return t;
    }
    return nullptr;
}

Object* ClothMats(Object* item) {
    Object* mats = ciMats.Ref(item);
    if (AnyAlive(mats)) return mats;
    Object* sets = ciMatSets.Ref(item);
    size_t n = mono::Length(sets);
    for (size_t i = 0; i < n && i < 16; ++i) {
        Object* s = mono::At(sets, i);
        Object* m = s ? msMats.Ref(s) : nullptr;
        if (AnyAlive(m)) return m;
    }
    return nullptr;
}

int GatherCloth(const Ctx& c, int id, Part* out, int cap) {
    if (cap < 1 || !cdById.ok() || !meshBounds.ok()) return 0;
    Object* item = cdById.Call(nullptr, {&id});
    if (!item) return 0;
    int display = ciDisplay.Get<int>(item, 0);
    Object* slot = ClothSlot(display);
    Object* mesh = nullptr;
    Object* lods = ciMeshes.Ref(item);
    size_t nl = mono::Length(lods);
    for (size_t i = 0; i < nl && i < 8 && !mesh; ++i) {
        Object* m = mono::At(lods, i);
        if (un::Alive(m)) mesh = m;
    }
    if (!mesh && slot && display == 16) {
        Object* m = smrMesh.Call(slot);
        if (un::Alive(m)) mesh = m;
    }
    Object* mats = ClothMats(item);
    if (!mesh || !mats) return 0;
    bool good = false;
    Object* bx = meshBounds.Call(mesh, {}, &good);
    if (!good || !bx) return 0;
    Box b = mono::Result<Box>(bx);
    float size = un::Len(b.e);
    if (!un::Finite(b.c) || !un::Finite(b.e) || !(size > 1e-5f) || size > 1e4f) return 0;
    Part& p = out[0];
    p = Part{};
    p.mesh = mesh;
    p.src = mesh;
    p.mats = mats;
    p.box = b;
    Object* root = c.w ? c.w->transform : nullptr;
    Object* st = slot ? un::TransformOf(slot) : nullptr;
    if (st && un::Alive(root)) {
        p.rot = un::QMul(un::Inverse(un::Rotation(root)), un::Rotation(st));
        p.scale = un::LossyScale(st);
    } else if (b.e.z > b.e.y * 1.15f) {
        p.rot = Quat{-0.70710678f, 0.0f, 0.0f, 0.70710678f};
    }
    if (!un::Finite(p.scale) || std::fabs(p.scale.x) < 1e-4f || std::fabs(p.scale.y) < 1e-4f || std::fabs(p.scale.z) < 1e-4f)
        p.scale = {1, 1, 1};
    return 1;
}

bool BonesOk(Object* smr) {
    Object* arr = smrBones.Call(smr);
    size_t n = mono::Length(arr);
    if (n == 0 || n > (size_t)kMaxBones) return false;
    for (size_t i = 0; i < n; ++i)
        if (!un::Alive(mono::At(arr, i))) return false;
    return true;
}

void Bake(Part* parts, int n) {
    un::Class* meshCls = un::Cls("UnityEngine.Mesh");
    if (!meshCls || !smrBake.ok() || !meshCtor.ok() || !meshCount.ok() || !smrBones.ok() || !meshReadable.ok()) return;
    for (int i = 0; i < n; ++i) {
        Part& p = parts[i];
        if (!p.smr || !un::Alive(p.smr) || !un::Alive(p.src) || !meshReadable.Bool(p.src) || !BonesOk(p.smr)) continue;
        int want = meshCount.Val<int>(p.src, {}, 0);
        if (want <= 0 || want > kMaxVerts) continue;
        Object* m = mono::New(meshCls);
        bool ok = false;
        if (m) meshCtor.Call(m, {}, &ok);
        if (!ok || !un::Alive(m)) continue;
        Hide(m);
        ok = false;
        smrBake.Call(p.smr, {m}, &ok);
        bool good = false;
        if (ok && meshCount.Val<int>(m, {}, 0) == want) {
            if (meshRecalc.ok()) meshRecalc.Call(m);
            Object* bx = meshBounds.Call(m, {}, &good);
            Box b = good && bx ? mono::Result<Box>(bx) : Box{};
            good = good && bx && un::Finite(b.c) && un::Finite(b.e) && un::Len(b.e) > 1e-5f;
            float before = un::Len(Scaled(p.box.e, p.scale));
            if (good && Near(un::Len(b.e), before)) {
                p.scale = {1, 1, 1};
            } else if (!(good && Near(un::Len(Scaled(b.e, p.scale)), before))) {
                good = false;
            }
            if (good) {
                p.mesh = m;
                p.baked = m;
                p.box = b;
            }
        }
        if (!good) un::Destroy(m);
    }
}

void Unbake(Part* parts, int n) {
    for (int i = 0; i < n; ++i)
        if (parts[i].baked) {
            un::Destroy(parts[i].baked);
            parts[i].baked = nullptr;
        }
}

struct Mat {
    float m[16];
};

Mat Trs(Vec3 pos, Quat rot, Vec3 s) {
    Vec3 x = un::Mul(un::Rotate(rot, Vec3{1, 0, 0}), s.x);
    Vec3 y = un::Mul(un::Rotate(rot, Vec3{0, 1, 0}), s.y);
    Vec3 z = un::Mul(un::Rotate(rot, Vec3{0, 0, 1}), s.z);
    return Mat{{x.x, x.y, x.z, 0.0f, y.x, y.y, y.z, 0.0f, z.x, z.y, z.z, 0.0f, pos.x, pos.y, pos.z, 1.0f}};
}

Mat MatMul(const Mat& a, const Mat& b) {
    Mat r{};
    for (int c = 0; c < 4; ++c)
        for (int row = 0; row < 4; ++row) {
            float sum = 0.0f;
            for (int k = 0; k < 4; ++k) sum += a.m[k * 4 + row] * b.m[c * 4 + k];
            r.m[c * 4 + row] = sum;
        }
    return r;
}

Vec3 MatPoint(const Mat& a, Vec3 v) {
    return {a.m[0] * v.x + a.m[4] * v.y + a.m[8] * v.z + a.m[12], a.m[1] * v.x + a.m[5] * v.y + a.m[9] * v.z + a.m[13],
            a.m[2] * v.x + a.m[6] * v.y + a.m[10] * v.z + a.m[14]};
}

Mat PoseAt(const float* poses, size_t i) {
    Mat a;
    std::memcpy(a.m, poses + i * 16, sizeof(a.m));
    return a;
}

Vec3 BoxCorner(const Box& b, int k) {
    return {b.c.x + ((k & 1) ? b.e.x : -b.e.x), b.c.y + ((k & 2) ? b.e.y : -b.e.y), b.c.z + ((k & 4) ? b.e.z : -b.e.z)};
}

bool SetPose(Part& p, const Mat& a) {
    Vec3 x{a.m[0], a.m[1], a.m[2]}, y{a.m[4], a.m[5], a.m[6]}, z{a.m[8], a.m[9], a.m[10]};
    Vec3 pos{a.m[12], a.m[13], a.m[14]};
    float sx = un::Len(x), sy = un::Len(y), sz = un::Len(z);
    if (!un::Finite(pos) || un::Len(pos) > 1e4f) return false;
    if (!(sx > 1e-4f && sy > 1e-4f && sz > 1e-4f) || sx > 1e4f || sy > 1e4f || sz > 1e4f) return false;
    if (un::Dot(un::Cross(x, y), z) < 0.0f) sx = -sx;
    p.pos = pos;
    p.rot = un::LookRotation(un::Mul(z, 1.0f / sz), un::Mul(y, 1.0f / sy));
    p.scale = {sx, sy, sz};
    return true;
}

size_t BestPose(const Part& p, const float* poses, size_t np) {
    if (!smrLocal.ok()) return np;
    bool good = false;
    Object* bx = smrLocal.Call(p.smr, {}, &good);
    if (!good || !bx) return np;
    Box lb = mono::Result<Box>(bx);
    float lm = std::max({lb.e.x, lb.e.y, lb.e.z});
    if (!un::Finite(lb.c) || !un::Finite(lb.e) || !(lm > 1e-6f)) return np;
    size_t best = np;
    float bestErr = 1e30f;
    for (size_t i = 0; i < np; ++i) {
        Mat a = PoseAt(poses, i);
        Vec3 lo{1e9f, 1e9f, 1e9f}, hi{-1e9f, -1e9f, -1e9f};
        for (int k = 0; k < 8; ++k) {
            Vec3 v = MatPoint(a, BoxCorner(p.box, k));
            lo = {std::min(lo.x, v.x), std::min(lo.y, v.y), std::min(lo.z, v.z)};
            hi = {std::max(hi.x, v.x), std::max(hi.y, v.y), std::max(hi.z, v.z)};
        }
        Vec3 c = un::Mul(un::Add(lo, hi), 0.5f), e = un::Mul(un::Sub(hi, lo), 0.5f);
        float em = std::max({e.x, e.y, e.z});
        if (!un::Finite(c) || !(em > 1e-6f)) continue;
        float err = std::fabs(e.x / em - lb.e.x / lm) + std::fabs(e.y / em - lb.e.y / lm) + std::fabs(e.z / em - lb.e.z / lm) +
                    std::fabs(c.x / em - lb.c.x / lm) + std::fabs(c.y / em - lb.c.y / lm) + std::fabs(c.z / em - lb.c.z / lm);
        if (err < bestErr) {
            bestErr = err;
            best = i;
        }
    }
    return best;
}

void Pose(Object* root, Part* parts, int n, Object* head) {
    if (!root || !smrBones.ok() || !meshPoses.ok()) return;
    Space sp{un::Position(root), un::Inverse(un::Rotation(root))};
    for (int i = 0; i < n; ++i) {
        Part& p = parts[i];
        if (!p.smr || p.baked || !un::Alive(p.smr) || !un::Alive(p.src)) continue;
        Object* arr = meshPoses.Call(p.src);
        size_t np = mono::Length(arr);
        if (np == 0 || np > (size_t)kMaxBones) continue;
        const float* poses = (const float*)mono::Data(arr, 64);
        if (!poses) continue;
        Object* bones = smrBones.Call(p.smr);
        size_t nb = mono::Length(bones);
        Mat to;
        if (nb > 0) {
            if (nb != np) continue;
            Object* top = smrRoot.ok() ? smrRoot.Call(p.smr) : nullptr;
            size_t at = nb, rootAt = nb, first = nb;
            for (size_t k = 0; k < nb; ++k) {
                Object* b = mono::At(bones, k);
                if (!b) continue;
                if (head && b == head && at == nb) at = k;
                if (top && b == top && rootAt == nb) rootAt = k;
                if (first == nb && un::Alive(b)) first = k;
            }
            if (at == nb) at = rootAt;
            if (at == nb) at = first;
            if (at == nb) continue;
            Object* ref = mono::At(bones, at);
            if (!un::Alive(ref)) continue;
            Vec3 pos = un::Rotate(sp.inv, un::Sub(un::Position(ref), sp.pos));
            Quat rot = un::QMul(sp.inv, un::Rotation(ref));
            to = MatMul(Trs(pos, rot, un::LossyScale(ref)), PoseAt(poses, at));
        } else {
            size_t best = BestPose(p, poses, np);
            if (best >= np) continue;
            to = MatMul(Trs(p.pos, p.rot, p.scale), PoseAt(poses, best));
        }
        SetPose(p, to);
    }
}

Basis Fixed(Vec3 toCam) {
    Basis b;
    b.F = un::Mul(un::Norm(toCam), -1.0f);
    b.R = un::Norm(un::Cross(Vec3{0, 1, 0}, b.F));
    if (un::Len(b.R) < 0.5f) b.R = Vec3{1, 0, 0};
    b.U = un::Cross(b.F, b.R);
    return b;
}

int Corners(const Part* parts, int n, Vec3* out) {
    int np = 0;
    for (int i = 0; i < n && i < kMaxParts; ++i) {
        const Part& p = parts[i];
        for (int k = 0; k < 8; ++k) {
            Vec3 w = Place(p, BoxCorner(p.box, k));
            if (un::Finite(w)) out[np++] = w;
        }
    }
    return np;
}

int Depth(Object* tr, Object* root) {
    int d = 0;
    Object* cur = tr;
    while (cur && cur != root && d < 64) {
        Object* up = trParent.Call(cur);
        cur = un::Alive(up) ? up : nullptr;
        ++d;
    }
    return d;
}

int HeadRank(const std::string& n) {
    for (const char* w : {"ctrl", "target", "look", "aim", "collid", "trigger", "light"})
        if (n.find(w) != std::string::npos) return -1;
    if (n.find("head") != std::string::npos) return 0;
    if (n.find("skull") != std::string::npos) return 1;
    if (n.find("neck") != std::string::npos) return 2;
    return -1;
}

Object* FindHead(Object* root, const Part* parts, int n) {
    std::unordered_set<Object*> seen;
    Object* best = nullptr;
    int bestScore = 1 << 30;
    for (int i = 0; i < n && smrBones.ok(); ++i) {
        if (!parts[i].smr) continue;
        Object* arr = smrBones.Call(parts[i].smr);
        size_t nb = mono::Length(arr);
        for (size_t k = 0; k < nb && k < (size_t)kMaxBones; ++k) {
            Object* b = mono::At(arr, k);
            if (!b || !seen.insert(b).second || !un::Alive(b)) continue;
            int rank = HeadRank(Lower(un::Name(b)));
            if (rank < 0 || rank * 1000 >= bestScore) continue;
            int score = rank * 1000 + Depth(b, root);
            if (score < bestScore) {
                best = b;
                bestScore = score;
            }
        }
    }
    if (best) return best;
    Object* anim = FirstIn(root, un::Cls("UnityEngine.Animator"));
    if (anim && animBone.ok() && animHuman.Bool(anim)) {
        int id = 10;
        Object* h = animBone.Call(anim, {&id});
        if (un::Alive(h)) return h;
    }
    return nullptr;
}

int Flags(Object* bones, const std::unordered_set<Object*>& set, std::vector<uint8_t>& flag) {
    size_t nb = mono::Length(bones);
    flag.assign(nb <= (size_t)kMaxBones ? nb : 0, 0);
    int hits = 0;
    for (size_t i = 0; i < flag.size(); ++i) {
        Object* b = mono::At(bones, i);
        if (b && set.count(b)) {
            flag[i] = 1;
            ++hits;
        }
    }
    return hits;
}

int HeadVerts(const Part& p, const std::vector<uint8_t>& flag, const Basis& b, Extent& e) {
    if (!meshReadable.ok() || !meshWeights.ok() || !meshVerts.ok()) return 0;
    if (!meshReadable.Bool(p.src)) return 0;
    Object* wa = meshWeights.Call(p.src);
    size_t nw = mono::Length(wa);
    if (nw == 0 || nw > (size_t)kMaxVerts) return 0;
    const BoneW* bw = (const BoneW*)mono::Data(wa, (int)sizeof(BoneW));
    if (!bw) return 0;
    std::vector<uint8_t> sel(nw, 0);
    size_t nb = flag.size();
    int picked = 0;
    for (size_t v = 0; v < nw; ++v) {
        float s = 0.0f;
        for (int k = 0; k < 4; ++k) {
            int bone = bw[v].i[k];
            if (bone >= 0 && (size_t)bone < nb && flag[(size_t)bone]) s += bw[v].w[k];
        }
        if (s >= 0.5f) {
            sel[v] = 1;
            ++picked;
        }
    }
    if (picked < 8) return 0;
    Object* va = meshVerts.Call(p.mesh);
    if (mono::Length(va) != nw) return 0;
    const Vec3* pv = (const Vec3*)mono::Data(va, (int)sizeof(Vec3));
    if (!pv) return 0;
    for (size_t v = 0; v < nw; ++v)
        if (sel[v]) e.Add(b, Place(p, pv[v]));
    return picked;
}

bool BoneSpot(const Part& p, Object* poses, size_t i, Object* bone, const Space& sp, Vec3& out) {
    if (!poses) {
        out = un::Rotate(sp.inv, un::Sub(un::Position(bone), sp.pos));
        return un::Finite(out);
    }
    if (i >= mono::Length(poses)) return false;
    const float* m = (const float*)mono::Data(poses, 64);
    if (!m) return false;
    m += i * 16;
    float a = m[0], b = m[4], c = m[8], d = m[1], e = m[5], f = m[9], g = m[2], h = m[6], k = m[10];
    float tx = -m[12], ty = -m[13], tz = -m[14];
    float det = a * (e * k - f * h) - b * (d * k - f * g) + c * (d * h - e * g);
    if (!(std::fabs(det) > 1e-12f)) return false;
    Vec3 v{(tx * (e * k - f * h) - b * (ty * k - f * tz) + c * (ty * h - e * tz)) / det,
           (a * (ty * k - f * tz) - tx * (d * k - f * g) + c * (d * tz - ty * g)) / det,
           (a * (e * tz - ty * h) - b * (d * tz - ty * g) + tx * (d * h - e * g)) / det};
    out = Place(p, v);
    return un::Finite(out);
}

void HeadBones(const Part* parts, int n, Object* head, const std::unordered_set<Object*>& set, const Space& sp, const Basis& basis,
               Extent& e) {
    Object* neck = trParent.Call(head);
    if (!un::Alive(neck)) neck = nullptr;
    Vec3 headAt, neckAt;
    bool hasHead = false, hasNeck = false;
    Vec3 lo{1e9f, 1e9f, 1e9f}, hi{-1e9f, -1e9f, -1e9f};
    int count = 0;
    for (int i = 0; i < n && !hasHead; ++i) {
        const Part& p = parts[i];
        if (!p.smr) continue;
        Object* arr = smrBones.Call(p.smr);
        size_t nb = mono::Length(arr);
        if (nb == 0 || nb > (size_t)kMaxBones) continue;
        bool found = false;
        for (size_t k = 0; k < nb && !found; ++k) found = mono::At(arr, k) == head;
        if (!found) continue;
        Object* poses = !p.baked && meshPoses.ok() ? meshPoses.Call(p.src) : nullptr;
        if (poses && mono::Length(poses) != nb) poses = nullptr;
        lo = {1e9f, 1e9f, 1e9f};
        hi = {-1e9f, -1e9f, -1e9f};
        count = 0;
        hasNeck = false;
        for (size_t k = 0; k < nb; ++k) {
            Object* bone = mono::At(arr, k);
            if (!bone) continue;
            bool inHead = set.count(bone) != 0;
            bool isNeck = neck && bone == neck;
            if (!inHead && !isNeck) continue;
            Vec3 v;
            if (!BoneSpot(p, poses, k, bone, sp, v)) continue;
            if (bone == head) {
                headAt = v;
                hasHead = true;
            }
            if (isNeck) {
                neckAt = v;
                hasNeck = true;
            }
            if (inHead) {
                lo = {std::min(lo.x, v.x), std::min(lo.y, v.y), std::min(lo.z, v.z)};
                hi = {std::max(hi.x, v.x), std::max(hi.y, v.y), std::max(hi.z, v.z)};
                ++count;
            }
        }
    }
    if (!hasHead) {
        if (!BoneSpot(parts[0], nullptr, 0, head, sp, headAt)) return;
        hasHead = true;
        lo = hi = headAt;
        count = 1;
        if (neck && BoneSpot(parts[0], nullptr, 0, neck, sp, neckAt)) hasNeck = true;
    }
    float len = hasNeck ? un::Dist(headAt, neckAt) : 0.0f;
    Vec3 size = un::Sub(hi, lo);
    float ext = std::max({size.x, size.y, size.z});
    float half = std::max(ext * 0.6f, len * 0.7f);
    if (!(half > 1e-3f) || half > 50.0f) return;
    Vec3 center = un::Mul(un::Add(lo, hi), 0.5f);
    if (count <= 1 && hasNeck && len > 1e-4f) center = un::Add(headAt, un::Mul(un::Sub(headAt, neckAt), 0.6f));
    for (int k = 0; k < 8; ++k)
        e.Add(basis, un::Add(center, Vec3{(k & 1) ? half : -half, (k & 2) ? half : -half, (k & 4) ? half : -half}));
}

void Slice(const Part* parts, int n, bool animal, const Basis& b, Extent& e) {
    Vec3 pts[kMaxParts * 8];
    int np = Corners(parts, n, pts);
    if (np == 0) return;
    Vec3 lo = pts[0], hi = pts[0];
    for (int i = 1; i < np; ++i) {
        lo = {std::min(lo.x, pts[i].x), std::min(lo.y, pts[i].y), std::min(lo.z, pts[i].z)};
        hi = {std::max(hi.x, pts[i].x), std::max(hi.y, pts[i].y), std::max(hi.z, pts[i].z)};
    }
    Vec3 s = un::Sub(hi, lo);
    Vec3 a, z;
    if (animal || s.z > s.y * 1.2f) {
        a = {lo.x, hi.y - 0.65f * s.y, hi.z - 0.38f * s.z};
        z = hi;
    } else {
        float w = 0.14f * s.y;
        float cx = (lo.x + hi.x) * 0.5f, cz = (lo.z + hi.z) * 0.5f;
        a = {std::max(lo.x, cx - w), hi.y - 0.2f * s.y, std::max(lo.z, cz - w)};
        z = {std::min(hi.x, cx + w), hi.y, std::min(hi.z, cz + w)};
    }
    for (int k = 0; k < 8; ++k) e.Add(b, Vec3{(k & 1) ? z.x : a.x, (k & 2) ? z.y : a.y, (k & 4) ? z.z : a.z});
}

bool HeadFocus(Object* root, const Part* parts, int n, Object* head, bool animal, const Basis& b, Extent& out) {
    un::Class* trCls = un::Cls("UnityEngine.Transform");
    Extent e;
    if (root && head && trCls) {
        Space sp{un::Position(root), un::Inverse(un::Rotation(root))};
        std::unordered_set<Object*> set;
        for (Object* t : un::ComponentsInChildren(head, trCls, true)) set.insert(t);
        set.insert(head);
        std::vector<uint8_t> flag;
        for (int i = 0; i < n; ++i) {
            if (!parts[i].smr || !smrBones.ok()) continue;
            if (Flags(smrBones.Call(parts[i].smr), set, flag) == 0) continue;
            HeadVerts(parts[i], flag, b, e);
        }
        if (e.count < 24) {
            e = Extent{};
            HeadBones(parts, n, head, set, sp, b, e);
        }
    }
    if (e.count == 0) Slice(parts, n, animal, b, e);
    if (e.count == 0) return false;
    out = e;
    return true;
}

View ViewFor(const Job& j) {
    View v;
    if (j.kind == Kind::Animal) {
        v.below = 0.3f;
        if (j.index < 0 || j.index >= kAnimalCount) return v;
        for (const AnimalView& a : kAnimalViews)
            if (std::strcmp(a.id, kAnimals[j.index]) == 0) {
                v.below = 0.0f;
                v.frame = Frame::Body;
                v.a = a.lo;
                v.z = a.hi;
            }
        return v;
    }
    if (j.kind != Kind::Enemy || j.index < 0 || j.index >= kEnemyCount) return v;
    switch (kEnemies[j.index].prefab) {
    case kFemale: v.yaw = 10.0f; break;
    case kArmsy: v = View{10.0f, 0.05f, 0.1f, Frame::Near, {0.0f, -0.07f, 0.03f}, {0.11f, 0.11f, 0.07f}}; break;
    case kVags: v = View{15.0f, 0.16f, 0.25f, Frame::Near, {0.008f, 0.063f, -0.004f}, {0.051f, 0.06f, 0.056f}}; break;
    case kBaby: v = View{30.0f, 0.0f, 0.2f, Frame::Near, {-0.003f, 0.048f, 0.019f}, {0.09f, 0.12f, 0.1f}}; break;
    case kFat: v = View{20.0f, -0.45f, 0.15f, Frame::Near, {-0.003f, -0.034f, 0.025f}, {0.08f, 0.09f, 0.07f}}; break;
    default: break;
    }
    return v;
}

Basis Aim(const View& v) {
    float a = v.yaw * 3.14159265f / 180.0f;
    return Fixed(Vec3{std::sin(a), v.elev, std::cos(a)});
}

bool Focus(Object* root, const Part* parts, int n, Object* head, const View& v, bool animal, const Basis& b, Extent& out) {
    Vec3 pts[kMaxParts * 8];
    int np = Corners(parts, n, pts);
    Extent e;
    if (np > 0 && v.frame != Frame::Head) {
        Vec3 lo = pts[0], hi = pts[0];
        for (int i = 1; i < np; ++i) {
            lo = {std::min(lo.x, pts[i].x), std::min(lo.y, pts[i].y), std::min(lo.z, pts[i].z)};
            hi = {std::max(hi.x, pts[i].x), std::max(hi.y, pts[i].y), std::max(hi.z, pts[i].z)};
        }
        Vec3 s = un::Sub(hi, lo);
        Vec3 a, z;
        bool ok = false;
        if (v.frame == Frame::Body) {
            a = un::Add(lo, Scaled(s, v.a));
            z = un::Add(lo, Scaled(s, v.z));
            ok = true;
        } else if (root && head && un::Alive(head) && s.y > 1e-4f) {
            Vec3 at = un::Rotate(un::Inverse(un::Rotation(root)), un::Sub(un::Position(head), un::Position(root)));
            Vec3 c = un::Add(at, un::Mul(v.a, s.y));
            Vec3 half = un::Mul(v.z, s.y);
            a = un::Sub(c, half);
            z = un::Add(c, half);
            ok = un::Finite(at);
        }
        if (ok)
            for (int k = 0; k < 8; ++k) e.Add(b, Vec3{(k & 1) ? z.x : a.x, (k & 2) ? z.y : a.y, (k & 4) ? z.z : a.z});
    }
    if (e.count == 0) return HeadFocus(root, parts, n, head, animal, b, out);
    out = e;
    return true;
}

bool ItemBasis(const Vec3* pts, int np, Basis& out) {
    Vec3 lo = pts[0], hi = pts[0];
    for (int i = 1; i < np; ++i) {
        lo = {std::min(lo.x, pts[i].x), std::min(lo.y, pts[i].y), std::min(lo.z, pts[i].z)};
        hi = {std::max(hi.x, pts[i].x), std::max(hi.y, pts[i].y), std::max(hi.z, pts[i].z)};
    }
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
    if (ex[thin] < 0.45f * ex[wide])
        toCam = un::Add(axes[thin], un::Add(un::Mul(axes[(thin + 1) % 3], 0.3f), un::Mul(axes[(thin + 2) % 3], 0.2f)));
    else
        toCam = Vec3{0.6f, 0.55f, 0.75f};
    Vec3 f = un::Mul(un::Norm(toCam), -1.0f);
    Vec3 up{0, 1, 0};
    Vec3 along = axes[wide];
    Vec3 lp = un::Sub(along, un::Mul(f, un::Dot(along, f)));
    if (ex[wide] > 2.0f * std::max(ex[mid], 1e-4f) && un::Len(lp) > 0.3f) {
        Vec3 a = un::Norm(lp);
        up = un::Norm(un::Add(a, un::Cross(f, a)));
    } else if (std::fabs(un::Dot(f, up)) > 0.9f) {
        up = un::Len(lp) > 0.3f ? un::Norm(lp) : axes[(thin + 1) % 3];
    }
    Vec3 R = un::Norm(un::Cross(up, f));
    if (un::Len(R) < 0.5f) R = un::Norm(un::Cross(Vec3{0, 0, 1}, f));
    if (un::Len(R) < 0.5f) R = Vec3{1, 0, 0};
    out.F = f;
    out.R = R;
    out.U = un::Cross(f, R);
    return true;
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

bool Compose(const std::vector<uint8_t>& pb, const std::vector<uint8_t>& pw, int maxEdge, std::vector<uint8_t>& out) {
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
    return solid >= 8 && edge < maxEdge;
}

bool Render(const Basis& b, Vec3 at, float nearZ, float farZ, int maxEdge, std::vector<uint8_t>& out) {
    Object* cam = rig.cam.get();
    Object* camGo = rig.go.get();
    Object* rt = rig.rt.get();
    Object* tex = rig.tex.get();
    if (!un::Alive(cam) || !un::Alive(camGo) || !un::Alive(rt) || !un::Alive(tex)) return false;
    un::SetEnabled(cam, false);
    un::SetPosition(camGo, un::Add(kSpot, at));
    un::SetRotation(camGo, un::LookRotation(b.F, b.U));
    camSetNear.Call(cam, {&nearZ});
    camSetFar.Call(cam, {&farZ});
    camSetTarget.Call(cam, {rt});
    const Vec3 dirs[3] = {un::Norm(un::Add(b.F, un::Add(un::Mul(b.U, -0.8f), un::Mul(b.R, 0.55f)))),
                          un::Norm(un::Add(un::Mul(b.F, 0.8f), un::Add(un::Mul(b.U, 0.25f), un::Mul(b.R, -0.9f)))),
                          un::Norm(un::Add(un::Mul(b.F, -0.9f), un::Add(un::Mul(b.U, -0.6f), un::Mul(b.R, 0.25f))))};
    Object* lights[3] = {};
    for (int i = 0; i < 3; ++i) {
        Object* lg = rig.lightGo[i].get();
        Object* li = rig.light[i].get();
        if (!un::Alive(lg) || !un::Alive(li)) continue;
        un::SetRotation(lg, un::LookRotation(dirs[i], b.U));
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
    return Compose(pb, pw, maxEdge, out);
}

bool Shoot(const Part* parts, int n, Style style, const Basis& cam, const Extent* focus, float below, std::vector<uint8_t>& out) {
    Vec3 pts[kMaxParts * 8];
    int np = Corners(parts, n, pts);
    if (np == 0) return false;
    Basis b;
    if (style == Style::Item) {
        if (!ItemBasis(pts, np, b)) return false;
    } else {
        b = style == Style::Head ? cam : Fixed(kFrontCam);
    }
    Extent all;
    for (int i = 0; i < np; ++i) all.Add(b, pts[i]);
    float big = all.Size();
    if (!(big > 2e-4f) || big > 1000.0f) return false;
    Extent area = all;
    Vec3 box[8];
    const Vec3* fit = pts;
    int nfit = np;
    float pad = 1.08f;
    bool crop = style == Style::Head && focus && focus->count > 0;
    if (crop) {
        area = *focus;
        float h = area.hi[1] - area.lo[1];
        area.lo[1] -= below * h;
        area.hi[1] += 0.06f * h;
        for (int k = 0; k < 8; ++k)
            box[k] = Point(b, (k & 1) ? area.hi[0] : area.lo[0], (k & 2) ? area.hi[1] : area.lo[1], (k & 4) ? area.hi[2] : area.lo[2]);
        fit = box;
        nfit = 8;
        pad = 1.03f;
    }
    Vec3 c = Point(b, (area.lo[0] + area.hi[0]) * 0.5f, (area.lo[1] + area.hi[1]) * 0.5f, (area.lo[2] + area.hi[2]) * 0.5f);
    float th = std::tan(kFov * 0.5f * 3.14159265f / 180.0f);
    float D = 0.0f, zfit = 1e9f;
    for (int i = 0; i < nfit; ++i) {
        Vec3 q = un::Sub(fit[i], c);
        float x = un::Dot(q, b.R), y = un::Dot(q, b.U), z = un::Dot(q, b.F);
        D = std::max(D, std::max(std::fabs(x), std::fabs(y)) * pad / th - z);
        zfit = std::min(zfit, z);
    }
    D = std::max(D, -zfit + 0.05f);
    if (!std::isfinite(D) || D > 4000.0f) return false;
    float cz = un::Dot(c, b.F);
    float zmin = all.lo[2] - cz, zmax = all.hi[2] - cz;
    float nearZ = std::max(0.01f, std::min(D + zmin, D + zfit) * 0.5f);
    float farZ = D + zmax + 1.0f + (zmax - zmin);
    return Render(b, un::Sub(c, un::Mul(b.F, D)), nearZ, farZ, crop ? kEdgeCrop : kEdgeWhole, out);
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
    Object* root = nullptr;
    int n = 0;
    Style style = Style::Item;
    switch (j.kind) {
    case Kind::Item: n = GatherItem(c, j.index, mk, parts, kMaxParts); break;
    case Kind::Enemy:
        n = GatherEnemy(c, j.index, mk, parts, kMaxParts, root);
        style = Style::Head;
        break;
    case Kind::Animal:
        n = GatherAnimal(j.index, mk, parts, kMaxParts, root);
        style = Style::Head;
        break;
    case Kind::Cloth:
        n = GatherCloth(c, j.index, parts, kMaxParts);
        style = Style::Front;
        break;
    }
    if (n <= 0) return Result::NoSource;
    Extent focus;
    bool animal = j.kind == Kind::Animal;
    View view = ViewFor(j);
    Basis cam = Aim(view);
    if (style == Style::Head) {
        Bake(parts, n);
        Object* top = un::TransformOf(root);
        Object* head = top ? FindHead(top, parts, n) : nullptr;
        Pose(top, parts, n, head);
        if (!Focus(top, parts, n, head, view, animal, cam, focus)) style = Style::Front;
    }
    Object* model = Build(parts, n, rig.layer);
    if (!model) {
        Unbake(parts, n);
        return Result::Failed;
    }
    std::vector<uint8_t> px;
    bool ok = Shoot(parts, n, style, cam, &focus, view.below, px);
    un::SetActive(model, false);
    un::Destroy(model);
    Unbake(parts, n);
    if (!ok) return Result::Failed;
    std::vector<uint8_t> png;
    if (!stbi_write_png_to_func(&Sink, &png, kOut, kOut, 4, px.data(), kOut * 4) || png.size() < 64) return Result::Failed;
    return WriteBytes(path, png.data(), png.size()) ? Result::Done : Result::Failed;
}

std::string Narrow(const std::wstring& w) {
    if (w.empty()) return {};
    int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), nullptr, 0, nullptr, nullptr);
    if (n <= 0) return {};
    std::string s((size_t)n, '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), s.data(), n, nullptr, nullptr);
    return s;
}

std::wstring Wide(const std::string& s) { return std::wstring(s.begin(), s.end()); }

std::wstring PathOf(const std::string& key) { return dir + L"\\" + Wide(key) + L".png"; }

void Scan() {
    have.clear();
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW((dir + L"\\*.png").c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) return;
    do {
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
        size_t len = wcslen(fd.cFileName);
        if (len < 5 || _wcsicmp(fd.cFileName + len - 4, L".png") != 0) continue;
        have.insert(Narrow(std::wstring(fd.cFileName, len - 4)));
    } while (FindNextFileW(h, &fd));
    FindClose(h);
}

void LoadIndex() {
    stamps.clear();
    HANDLE h = CreateFileW((dir + kIndexFile).c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return;
    std::string data;
    LARGE_INTEGER size{};
    if (GetFileSizeEx(h, &size) && size.QuadPart > 0 && size.QuadPart < (1 << 22)) {
        data.resize((size_t)size.QuadPart);
        DWORD got = 0;
        if (!ReadFile(h, data.data(), (DWORD)data.size(), &got, nullptr)) got = 0;
        data.resize(got);
    }
    CloseHandle(h);
    size_t at = 0;
    while (at < data.size()) {
        size_t end = data.find('\n', at);
        if (end == std::string::npos) end = data.size();
        std::string line = data.substr(at, end - at);
        at = end + 1;
        if (!line.empty() && line.back() == '\r') line.pop_back();
        size_t tab = line.find('\t');
        if (tab == std::string::npos || tab == 0) continue;
        stamps[line.substr(0, tab)] = line.substr(tab + 1);
    }
}

void SaveIndex() {
    if (!indexDirty || dir.empty()) return;
    std::string out;
    for (const auto& [key, stamp] : stamps) {
        out += key;
        out += '\t';
        out += stamp;
        out += '\n';
    }
    if (WriteBytes(dir + kIndexFile, out.data(), out.size())) indexDirty = false;
}

bool OldProp(const std::string& key, const std::string& stamp) {
    if (key.size() < 2 || key.size() > 7 || key[0] != 'p' || stamp.compare(0, 5, "prop ") != 0) return false;
    for (size_t i = 1; i < key.size(); ++i)
        if (!std::isdigit((unsigned char)key[i])) return false;
    return true;
}

void DropOldProps() {
    int gone = 0;
    for (auto it = stamps.begin(); it != stamps.end();) {
        if (!OldProp(it->first, it->second)) {
            ++it;
            continue;
        }
        DeleteFileW(PathOf(it->first).c_str());
        have.erase(it->first);
        it = stamps.erase(it);
        ++gone;
    }
    if (gone == 0) return;
    indexDirty = true;
    ++sinceAtlas;
    LOG("pictures: %d old prop pictures removed", gone);
}

bool Needed(const Job& j) {
    if (kindOff[(int)j.kind] || missing.count(j.key) || broken.count(j.key)) return false;
    if (!have.count(j.key)) return true;
    if (j.stamp.empty()) return false;
    auto it = stamps.find(j.key);
    return it == stamps.end() || it->second != j.stamp;
}

bool BuildJobs() {
    std::vector<Job> out;
    for (int i = 0; i < kEnemyCount; ++i) out.push_back({kEnemies[i].id, Kind::Enemy, i, kHeadStamp});
    for (int i = 0; i < kAnimalCount; ++i) out.push_back({kAnimals[i], Kind::Animal, i, kHeadStamp});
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
        out.push_back({std::to_string(id), Kind::Item, id, std::string()});
    }
    jobs.insert(jobs.begin(), std::make_move_iterator(out.begin()), std::make_move_iterator(out.end()));
    next = 0;
    listed = true;
    LOG("pictures: %d to check", (int)out.size());
    return true;
}

bool QueueClothes() {
    if (!cdItems.ok() || !cdInstance.ok() || !un::Alive(cdInstance.Static())) return false;
    Object* arr = cdItems.Call(nullptr);
    size_t n = mono::Length(arr);
    if (!arr || n == 0) return false;
    std::unordered_set<int> seen;
    int added = 0;
    for (size_t i = 0; i < n && i < 1024; ++i) {
        Object* it = mono::At(arr, i);
        if (!it) continue;
        int id = ciId.Get<int>(it, -1);
        if (id < 0 || !seen.insert(id).second) continue;
        if (mono::Str(ciDisplayName.Ref(it)).empty() && mono::Str(ciName.Ref(it)).empty()) continue;
        jobs.push_back({"c" + std::to_string(id), Kind::Cloth, id, kClothStamp});
        ++added;
    }
    LOG("pictures: %d clothes to check", added);
    return true;
}

void Finish() {
    DropRig();
    finished = true;
    if (sinceAtlas > 0) overlay::LoadAtlas(dir);
    sinceAtlas = 0;
    SaveIndex();
    LOG("pictures ready: %d made so far, %d without a model, %d failed", written, (int)missing.size(), failed);
}

void GiveUp() {
    DropRig();
    gaveUp = true;
    if (sinceAtlas > 0) overlay::LoadAtlas(dir);
    sinceAtlas = 0;
    SaveIndex();
    LOG("pictures stopped after %d failures (%d made)", failed, written);
}

double Ms(std::chrono::steady_clock::time_point t0) {
    return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
}

const char* KindName(Kind k) {
    switch (k) {
    case Kind::Enemy: return "enemy";
    case Kind::Animal: return "animal";
    case Kind::Cloth: return "clothing";
    default: return "item";
    }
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
    if (gaveUp) return;
    if (readyAt < 0.0) {
        readyAt = c.now;
        return;
    }
    if (c.now - readyAt < kStartDelay || c.now < nextWork) return;
    if (dir.empty()) {
        const std::wstring& folder = tf::Folder();
        if (folder.empty()) {
            gaveUp = true;
            return;
        }
        dir = folder + L"\\icons";
        CreateDirectoryW(dir.c_str(), nullptr);
    }
    if (!indexLoaded) {
        LoadIndex();
        indexLoaded = true;
    }
    if (!scanned) {
        Scan();
        scanned = true;
        DropOldProps();
    }
    if (!listed && !BuildJobs()) {
        nextWork = c.now + 2.0;
        return;
    }
    if (!clothesQueued && clothTries < 10 && c.now >= clothRetry) {
        ++clothTries;
        clothRetry = c.now + 15.0;
        clothesQueued = QueueClothes();
        if (clothesQueued) finished = false;
    }
    if (finished) return;
    auto t0 = std::chrono::steady_clock::now();
    int checks = 0;
    bool shot = false, tried = false;
    while (next < jobs.size() && !tried && checks < 512) {
        const Job& j = jobs[next];
        ++checks;
        if (!Needed(j)) {
            ++next;
            continue;
        }
        if (!MakeRig()) {
            if (++rigFails >= 3) {
                LOG("pictures: the picture camera could not be made");
                GiveUp();
                return;
            }
            nextWork = c.now + 5.0;
            return;
        }
        tried = true;
        Result r = Picture(c, j, PathOf(j.key));
        ++next;
        int k = (int)j.kind;
        shot = true;
        if (r == Result::Done) {
            ++written;
            ++sinceAtlas;
            ++kindDone[k];
            failRun = 0;
            have.insert(j.key);
            if (!j.stamp.empty()) {
                stamps[j.key] = j.stamp;
                indexDirty = true;
            }
        } else if (r == Result::NoSource) {
            missing.insert(j.key);
        } else {
            broken.insert(j.key);
            ++failed;
            ++failRun;
            if (++kindFail[k] >= 12 && kindDone[k] == 0 && !kindOff[k]) {
                kindOff[k] = true;
                LOG("pictures: %s pictures stopped after %d failures", KindName(j.kind), kindFail[k]);
            }
        }
        if (failRun >= 60) {
            GiveUp();
            return;
        }
        if (sinceAtlas >= 40) {
            overlay::LoadAtlas(dir);
            sinceAtlas = 0;
        }
    }
    if (shot) nextWork = c.now + 0.05;
    if (Ms(t0) > 8.0) nextWork = c.now + 0.1;
    if (indexDirty && c.now >= nextSave) {
        nextSave = c.now + 5.0;
        SaveIndex();
    }
    if (next >= jobs.size()) Finish();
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
    scanned = false;
    missing.clear();
    SaveIndex();
}

void Action(const std::string& id, const tf::Ctx& c) {
    (void)id;
    (void)c;
}

}
