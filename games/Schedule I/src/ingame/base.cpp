#include "ingame/basekit.h"
#include "ingame/cheats.h"
#include "ingame/log.h"
#include "ui/icons.h"
#include <algorithm>
#include <cctype>
#include <chrono>
#include <climits>
#include <cmath>
#include <cstring>
#include <functional>
#include <memory>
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
using Clock = std::chrono::steady_clock;

const int kHostBatch = 8;
const int kGuestBatch = 2;
const int kGuestOpen = 4;
const int kHostOps = 40;
const int kGuestOps = 3;
const size_t kTop = 24;
const size_t kHistory = 8;
const double kItemWait = 20.0;
const double kLightWait = 60.0;
const double kHireWait = 15.0;
const double kSettleWait = 10.0;
const double kFeedDelay = 1.5;
const double kLightDelay = 1.0;
const double kGuestGap = 0.3;
const double kGuestFresh = 1.5;
const double kGuestOpGap = 0.25;
const double kMgrWait = 10.0;
const double kAlertEvery = 3.0;
const double kAlertRepeat = 600.0;
const double kBudget = 0.003;
const float kDoorRange = 80.0f;
const float kRise = 2.5f;

enum Role {
    rPot,
    rRack,
    rLight,
    rTent,
    rShroom,
    rSpawn,
    rChem,
    rOven,
    rCauldron,
    rMixer,
    rPacker,
    rPress,
    rDryer,
    rFarmShelf,
    rChemShelf,
    rPackShelf,
    rMixShelf,
    rOutShelf,
    rSmallShelf,
    rStore,
    rSafe,
    rHome,
    rBin,
    rRug,
    rTv,
    rTable,
    rJukebox,
    rLamp,
    rClock,
    rAc,
    rCool,
    rOther,
    rCount
};

struct RoleSpec {
    const char* ids[3];
    bool access;
    bool center;
};

const RoleSpec kRoles[rCount] = {
    {{"airpot", "moisturepreservingpot", "plasticpot"}, true, false},
    {{"suspensionrack"}, false, false},
    {{"fullspectrumgrowlight", "ledgrowlight", "halogengrowlight"}, false, false},
    {{"growtent"}, true, false},
    {{"mushroombed"}, true, false},
    {{"mushroomspawnstation"}, true, false},
    {{"chemistrystation"}, true, false},
    {{"laboven"}, true, false},
    {{"cauldron"}, true, false},
    {{"mixingstationmk2", "mixingstation"}, true, false},
    {{"packagingstationmk2", "packagingstation"}, true, false},
    {{"brickpress"}, true, false},
    {{"dryingrack"}, true, false},
    {{"largestoragerack", "mediumstoragerack", "smallstoragerack"}, true, false},
    {{"largestoragerack", "mediumstoragerack", "smallstoragerack"}, true, false},
    {{"largestoragerack", "mediumstoragerack", "smallstoragerack"}, true, false},
    {{"largestoragerack", "mediumstoragerack", "smallstoragerack"}, true, false},
    {{"largestoragerack", "mediumstoragerack", "smallstoragerack"}, true, false},
    {{"smallstoragerack", "mediumstoragerack", "largestoragerack"}, true, false},
    {{"hugestoragecloset", "largestoragecloset", "largestoragerack"}, true, false},
    {{"safe"}, true, false},
    {{"locker", "bed"}, true, false},
    {{"trashcan"}, true, false},
    {{"persianrug", "blackrubbermat_4x4"}, false, true},
    {{"TV"}, true, false},
    {{"coffeetable", "woodsquaretable"}, false, true},
    {{"jukebox"}, true, false},
    {{"floorlamp"}, false, false},
    {{"grandfatherclock"}, false, false},
    {{"acunit"}, false, false},
    {{"acunit"}, false, false},
    {{nullptr}, false, false},
};

enum Kind { kAuto, kWeed, kCoke, kMeth, kShroom, kMix, kPack, kDry, kStorage, kMixed, kStarter, kHomes, kLounge, kKinds };

struct KindSpec {
    const char* id;
    const char* label;
};

const KindSpec kKindSpecs[kKinds] = {
    {"base_setup", "Best setup"},       {"base_weed", "Weed farm"},         {"base_coke", "Cocaine farm and lab"},
    {"base_meth", "Meth lab"},          {"base_shroom", "Mushroom farm"},   {"base_mix", "Mixing lab"},
    {"base_pack", "Packaging hub"},     {"base_dry", "Drying room"},        {"base_storage", "Storage room"},
    {"base_mixed", "All-in-one"},       {"base_starter", "Starter setup"},  {"base_homes", "Worker homes"},
    {"base_lounge", "Lounge"},
};

const char* kBuildsPage = "list_builds";
const char* kBuildCats[] = {"Setups", "Farms", "Labs", "Rooms", "Your builds"};

struct KindInfo {
    int cat;
    const char* desc;
};

const KindInfo kKindInfo[kKinds] = {
    {0, "The best setup for the property you stand in, with workers and supplies"},
    {1, "Pots under grow lights, packaging and shelves, with botanists and a handler"},
    {1, "Coca plants, a cauldron, a lab oven and packaging, with botanists, a chemist and a handler"},
    {2, "Chemistry stations, lab ovens and packaging, with chemists and a handler"},
    {1, "A spawn station, mushroom beds and packaging, with botanists and a handler"},
    {2, "Mixing stations, a shelf of mixers and packaging, with chemists and a handler"},
    {2, "Packaging stations, a brick press and shelves, with handlers"},
    {2, "Drying racks and a shelf to raise your product's quality, with botanists"},
    {3, "Closets, shelves and a safe along the walls"},
    {0, "Weed, meth, mixing and packaging together, with every kind of worker"},
    {0, "Grow tents, a packaging station and a small shelf. Fits small places like the RV"},
    {3, "Lockers for every worker who needs a home and every free worker spot, with a week of wages"},
    {3, "A rug, TV, table, jukebox, lamps and a clock to make the place nice"},
};

const char* const kWeedSeeds[] = {"granddaddypurpleseed", "greencrackseed", "sourdieselseed", "ogkushseed"};
const char* const kSoils[] = {"extralonglifesoil", "longlifesoil", "soil"};
const char* const kPseudo[] = {"highqualitypseudo", "pseudo", "lowqualitypseudo"};
const char* const kMixers[] = {"cuke",    "banana",   "paracetamol", "donut",   "viagor",  "mouthwash", "flumedicine", "gasoline",
                               "energydrink", "motoroil", "megabean", "chili", "battery", "iodine",    "addy",        "horsesemen"};

const char* kBusy = "The base setup is still busy, wait until it says it's done";

struct Refs {
    Class *property = nullptr, *rv = nullptr, *manor = nullptr, *business = nullptr, *player = nullptr, *grid = nullptr, *tile = nullptr,
          *coord = nullptr, *footTile = nullptr, *procTile = nullptr, *buildable = nullptr, *gridItem = nullptr, *floorItem = nullptr,
          *procItem = nullptr, *netBeh = nullptr, *buildMgr = nullptr, *registry = nullptr, *itemDef = nullptr, *buildDef = nullptr,
          *soilDef = nullptr, *itemInst = nullptr, *cash = nullptr, *slot = nullptr, *storage = nullptr, *empMgr = nullptr,
          *employee = nullptr, *botanist = nullptr, *home = nullptr, *npc = nullptr, *grow = nullptr, *pot = nullptr, *bed = nullptr,
          *floorRack = nullptr, *chem = nullptr, *oven = nullptr, *cauldron = nullptr, *mixer = nullptr, *packer = nullptr,
          *press = nullptr, *dryer = nullptr, *spawnSt = nullptr, *placeable = nullptr, *door = nullptr, *roller = nullptr,
          *sliding = nullptr, *objField = nullptr, *listField = nullptr, *itemField = nullptr, *npcField = nullptr,
          *recipeField = nullptr, *recipe = nullptr, *pairList = nullptr, *ac = nullptr, *route = nullptr, *transit = nullptr,
          *routeField = nullptr, *filter = nullptr, *transitIf = nullptr;
    Fld pList, pOwned, pIsOwned, pEmployees, pName, pCode, pCapacity, pInterior, pNpcSpawn, pIdle, pDocks, pItems, pGrids, rvDestroyed,
        manorState, gTiles, tX, tY, tOcc, itemGuid, npcGuid, builtItem, soilUses, defId, defStack, procTiles, procOcc, botMax, botPrefab,
        empType, empFired, empWage, homeStorage, potPlant, bedColony, chemSlots, cauldronSlots, cauldronLiquid, mixerSlot, packSlot,
        grainSlot, syringeSlot, placeStorage, storeSlots, objSelected, listSelected, listMax, itemSelected, npcSelected, recipeOptions,
        recipeTitle, defName, defCat, bItem, ownerGrid, origin, rotation, matches, routes, maxRoutes, acCur, recipeSel;
    Method *currentProperty = nullptr, *getItem = nullptr, *createGrid = nullptr, *createProc = nullptr, *tileValid = nullptr,
           *cornerBlocked = nullptr, *coordCtor = nullptr, *isSpawned = nullptr, *netObject = nullptr, *initialized = nullptr,
           *destroy = nullptr, *newEmployee = nullptr, *sendFire = nullptr, *cashSum = nullptr, *setBalance = nullptr,
           *storeInsert = nullptr, *storeFit = nullptr, *slotQty = nullptr, *slotItem = nullptr, *instDef = nullptr,
           *setSoilAmount = nullptr, *setUses = nullptr, *syncSoil = nullptr, *syncMoisture = nullptr, *soilCap = nullptr,
           *moistCap = nullptr, *soilAllowed = nullptr, *soilNorm = nullptr, *moistNorm = nullptr, *applyAdditive = nullptr,
           *canSeed = nullptr, *plant = nullptr, *colony = nullptr, *setObject = nullptr, *addItem = nullptr, *setItem = nullptr,
           *setRecipe = nullptr, *footX = nullptr, *footY = nullptr, *pairCtor = nullptr, *pairAdd = nullptr, *fullSoil = nullptr,
           *allItems = nullptr, *acMode = nullptr, *routeCtor = nullptr, *routeAdd = nullptr, *routeSrc = nullptr, *routeDst = nullptr,
           *routeFilter = nullptr, *filterMode = nullptr, *filterAdd = nullptr;
} R;

struct Avail {
    bool build = false, lights = false, hire = false, config = false, fill = false, undo = false, routes = false, heat = false,
         capture = false;
} A;

struct Guid {
    unsigned char b[16] = {};
    bool Zero() const {
        for (unsigned char v : b)
            if (v) return false;
        return true;
    }
    bool Same(const Guid& o) const { return std::memcmp(b, o.b, sizeof(b)) == 0; }
};

struct Info {
    Object* def = nullptr;
    Object* prefab = nullptr;
    int fx = 0, fy = 0;
    bool floor = false, rack = false, proc = false;
};

struct Off {
    int i = 0, j = 0, dx = 0, dy = 0;
};

struct Shape {
    std::vector<Off> foot, aisle, back, side;
};

enum Use : unsigned char { uFree, uFoot, uAisle, uWalk };

struct Cell {
    Object* tile = nullptr;
    int x = 0, y = 0;
    un::Vec3 pos;
    bool taken = false, soft = false, rug = false;
    unsigned char use = uFree;
};

struct Map {
    Object* grid = nullptr;
    int minX = 0, minY = 0, w = 0, h = 0;
    std::vector<int> at;
    std::vector<Cell> cells;
    std::vector<int> comp;
    int comps = 0;
    std::vector<int> anchors;
    std::vector<std::vector<int>> needs;
    int free = 0;
    float cx = 0, cy = 0;
    std::vector<unsigned char> res;
    un::Vec3 o, ax, ay;
    float floorY = 0;

    int Index(int x, int y) const {
        x -= minX;
        y -= minY;
        return x >= 0 && y >= 0 && x < w && y < h ? x + y * w : -1;
    }
    Cell* Get(int x, int y) {
        int i = Index(x, y);
        return i >= 0 && at[(size_t)i] >= 0 ? &cells[(size_t)at[(size_t)i]] : nullptr;
    }
};

struct Planned {
    int role = 0;
    std::string id;
    int map = 0, ox = 0, oy = 0, rot = 0, pair = -1;
    int state = 0;
    uint32_t pin = 0;
    Guid guid;
    double placed = 0, ready = 0;
};

struct Worker {
    int type = 0;
    uint32_t pin = 0;
    Guid guid;
    bool ours = true;
    int slot = -1;
};

struct Want {
    int role = 0;
    int n = 0;
    bool optional = false;
    bool upTo = false;
    bool started = false;
    int left = 0;
};

struct Tally {
    int pots = 0, beds = 0, planted = 0, stations = 0, shelves = 0, wages = 0, fed = 0, removed = 0, fired = 0, kept = 0;
};

using Op = std::function<void(Tally&)>;
using Stock = std::vector<std::pair<Object*, int>>;

enum Mode { mBuild, mFill, mUndo };
enum Stage { sMaps, sPlan, sPlace, sLights, sHire, sSettle, sConfig, sFill, sFeed, sRun };
enum Planning { pPlaced, pNoRoom, pLocked, pLater };

struct Job {
    Mode mode = mBuild;
    int kind = kAuto;
    Stage stage = sMaps;
    double stageAt = 0;
    uint32_t prop = 0;
    std::string code, where, label;
    bool guest = false, hire = false, supplies = false, unlocked = true, business = false, grow = false, full = false,
         noWorkers = true, fed = false, hiring = false;
    std::vector<uint32_t> grids;
    size_t gi = 0;
    std::vector<Map> maps;
    std::vector<int> order;
    std::vector<std::pair<un::Vec3, float>> anchors;
    std::string pick[rCount];
    int count[rCount] = {};
    std::vector<Want> wants;
    size_t wi = 0;
    int scanPass = 0;
    size_t scanMap = 0;
    std::vector<Planned> items;
    size_t pi = 0;
    double lastPut = -1e9, opsAt = -1e9;
    int undoOf = 0;
    int bot = 0, chem = 0, hand = 0, clean = 0, maxPots = 8;
    std::vector<int> hires;
    std::vector<int> hireSlot;
    size_t hq = 0;
    double hireAt = 0;
    std::unordered_set<Object*> before;
    std::vector<Worker> workers;
    std::vector<Op> ops;
    size_t oi = 0;
    std::vector<uint32_t> pins;
    std::vector<uint32_t> feedPots;
    Tally tally;
    Object* seed = nullptr;
    int skipped = 0, locked = 0, failed = 0, hired = 0, hireFailed = 0;
    bool layout = false;
    bool cool = false;
    kit::Layout plan;
};

struct Record {
    int serial = 0;
    std::string code, label, where;
    std::vector<std::pair<Guid, int>> items;
    std::vector<Guid> workers;
};

struct Alert {
    int last = 0;
    double said = -1e9;
};

std::unordered_map<Class*, std::unordered_map<std::string, Method*>> methods;
std::unordered_map<Class*, std::unordered_map<std::string, Fld>> fields;
std::unordered_map<Class*, bool> unityKinds;
std::unordered_map<std::string, Object*> defs;
std::unordered_map<std::string, Info> infos;
std::unordered_map<int, Shape> shapes;
std::unique_ptr<Job> job;
std::vector<Record> history;
std::string fillNext;

struct Ed {
    Job j;
    std::vector<int> mapOf;
    bool unlocked = false;
    std::string pot, rack, light;
};

std::unique_ptr<Ed> ed;
std::vector<kit::Part> partList;
bool partsMade = false;
int serials = 0;
std::unordered_map<std::string, Alert> alerts;
size_t alertNext = 0;
double alertAt = 0;

bool Inst(const Fld& f) { return f && !f.isStatic; }

bool Stat(const Fld& f) { return f && f.isStatic; }

double Seconds(Clock::time_point t0) { return std::chrono::duration<double>(Clock::now() - t0).count(); }

bool Is(Object* o, Class* c) { return o && c && il2::IsSubclass(il2::ClassOf(o), c); }

bool Live(Object* o) {
    if (!o) return false;
    Class* k = il2::ClassOf(o);
    if (!k) return false;
    auto it = unityKinds.find(k);
    if (it == unityKinds.end()) it = unityKinds.emplace(k, un::E.object && il2::IsSubclass(k, un::E.object)).first;
    return !it->second || un::Alive(o);
}

std::string Text(Object* s) { return s ? il2::Str(s) : std::string(); }

std::string Lower(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char ch) { return (char)std::tolower(ch); });
    return s;
}

Method* Virt(Object* o, const char* name, int args) {
    Class* k = o ? il2::ClassOf(o) : nullptr;
    if (!k) return nullptr;
    auto& byName = methods[k];
    std::string key = std::string(name) + "/" + std::to_string(args);
    auto it = byName.find(key);
    if (it != byName.end()) return it->second;
    Method* m = il2::FindMethod(k, name, args);
    byName.emplace(key, m);
    return m;
}

Object* CallV(Object* o, const char* name, std::initializer_list<void*> args = {}, bool* ok = nullptr) {
    if (ok) *ok = false;
    Method* m = Virt(o, name, (int)args.size());
    return m ? un::Call(m, o, args, ok) : nullptr;
}

bool CallVBool(Object* o, const char* name, std::initializer_list<void*> args, bool fallback) {
    Method* m = Virt(o, name, (int)args.size());
    return m ? un::CallBool(m, o, args, fallback) : fallback;
}

int CallVInt(Object* o, const char* name, std::initializer_list<void*> args, int fallback) {
    Method* m = Virt(o, name, (int)args.size());
    return m ? un::CallInt(m, o, args, fallback) : fallback;
}

Fld FieldOf(Object* o, const char* name) {
    Class* k = o ? il2::ClassOf(o) : nullptr;
    if (!k) return {};
    auto& byName = fields[k];
    auto it = byName.find(name);
    if (it != byName.end()) return it->second;
    Fld f;
    f.f = il2::FindField(k, name);
    if (f.f) {
        f.isStatic = il2::IsStatic(f.f);
        f.off = f.isStatic ? -1 : il2::Offset(f.f);
    }
    byName.emplace(name, f);
    return f;
}

Object* RefOf(Object* o, const char* name) { return un::Ref(o, FieldOf(o, name)); }

Guid GuidOf(Object* o, const Fld& f) {
    Guid g;
    if (o && Inst(f)) std::memcpy(g.b, (const char*)o + f.off, sizeof(g.b));
    return g;
}

bool HasGuid(const std::vector<Guid>& list, const Guid& g) {
    for (const Guid& x : list)
        if (x.Same(g)) return true;
    return false;
}

Object* Config(Object* o) { return Live(o) ? CallV(o, "get_Configuration") : nullptr; }

Object* FieldObj(Object* owner, const char* name) {
    Object* cfg = Config(owner);
    return cfg ? RefOf(cfg, name) : nullptr;
}

Object* NewCoord(int x, int y) {
    Object* c = R.coord ? il2::New(R.coord) : nullptr;
    if (!c) return nullptr;
    bool ok = false;
    un::Call(R.coordCtor, c, {&x, &y}, &ok);
    return ok ? c : nullptr;
}

Object* Def(const std::string& id) {
    if (id.empty() || !R.getItem) return nullptr;
    auto it = defs.find(id);
    if (it == defs.end()) {
        Object* s = il2::NewString(id.c_str());
        Object* d = s ? un::Call(R.getItem, nullptr, {s}) : nullptr;
        it = defs.emplace(id, un::Alive(d) ? d : nullptr).first;
    }
    return it->second && un::Alive(it->second) ? it->second : nullptr;
}

std::string IdOf(Object* def) { return def ? Text(un::Ref(def, R.defId)) : std::string(); }

int StackOf(Object* def) { return std::clamp(un::Val<int>(def, R.defStack, 10), 1, 1000); }

bool Unlocked(Object* def) {
    Method* m = Virt(def, "get_IsUnlocked", 0);
    return !m || un::CallBool(m, def, {}, true);
}

Object* Supply(const char* id, bool unlocked) {
    Object* d = Def(id);
    return d && (!unlocked || Unlocked(d)) ? d : nullptr;
}

template <size_t N>
Object* PickDef(const char* const (&ids)[N], bool unlocked) {
    for (const char* id : ids)
        if (Object* d = Supply(id, unlocked)) return d;
    return nullptr;
}

Object* Instance(Object* def, int qty) {
    if (!def) return nullptr;
    int q = std::max(1, qty);
    return CallV(def, "GetDefaultInstance", {&q});
}

const Info* InfoOf(const std::string& id) {
    if (id.empty()) return nullptr;
    auto it = infos.find(id);
    if (it == infos.end()) {
        Info in;
        Object* d = Def(id);
        Object* p = d && Is(d, R.buildDef) ? un::Ref(d, R.builtItem) : nullptr;
        if (p && un::Alive(p)) {
            in.def = d;
            in.prefab = p;
            if (Is(p, R.gridItem)) {
                in.fx = un::CallInt(R.footX, p, {}, 0);
                in.fy = un::CallInt(R.footY, p, {}, 0);
                in.floor = Is(p, R.floorItem);
                in.rack = Is(p, R.floorRack);
            } else {
                in.fx = in.fy = 2;
                in.proc = Is(p, R.procItem);
            }
        }
        it = infos.emplace(id, in).first;
    }
    const Info& in = it->second;
    if (!in.def || !un::Alive(in.def) || !un::Alive(in.prefab)) return nullptr;
    return in.fx > 0 && in.fy > 0 && in.fx <= 16 && in.fy <= 16 ? &in : nullptr;
}

std::string Pick(int role, bool unlocked) {
    for (const char* id : kRoles[role].ids) {
        if (!id) break;
        const Info* in = InfoOf(id);
        if (in && (!unlocked || Unlocked(in->def))) return id;
    }
    return {};
}

void Turn(int rot, int i, int j, int& dx, int& dy) {
    switch (rot) {
    case 90:
        dx = j;
        dy = -i;
        break;
    case 180:
        dx = -i;
        dy = -j;
        break;
    case 270:
        dx = -j;
        dy = i;
        break;
    default:
        dx = i;
        dy = j;
        break;
    }
}

const Shape& ShapeOf(int fx, int fy, int rot, int depth) {
    int key = ((fx * 32 + fy) * 4 + rot / 90) * 4 + depth;
    auto it = shapes.find(key);
    if (it != shapes.end()) return it->second;
    Shape s;
    auto add = [rot](std::vector<Off>& v, int i, int j) {
        Off o;
        o.i = i;
        o.j = j;
        Turn(rot, i, j, o.dx, o.dy);
        v.push_back(o);
    };
    for (int j = 0; j < fy; ++j)
        for (int i = 0; i < fx; ++i) add(s.foot, i, j);
    for (int j = fy; j < fy + depth; ++j)
        for (int i = 0; i < fx; ++i) add(s.aisle, i, j);
    for (int i = 0; i < fx; ++i) add(s.back, i, -1);
    for (int j = 0; j < fy; ++j) {
        add(s.side, -1, j);
        add(s.side, fx, j);
    }
    return shapes.emplace(key, std::move(s)).first->second;
}

bool Passable(const Cell* c) { return c && !c->taken && c->use != uFoot; }

bool OpenWin(Map& m, int k) {
    int x = k % m.w, y = k / m.w;
    if (x + 1 >= m.w || y + 1 >= m.h) return false;
    int gx = x + m.minX, gy = y + m.minY;
    return Passable(m.Get(gx, gy)) && Passable(m.Get(gx + 1, gy)) && Passable(m.Get(gx, gy + 1)) && Passable(m.Get(gx + 1, gy + 1));
}

int Label(Map& m) {
    size_t n = (size_t)m.w * (size_t)m.h;
    m.comp.assign(n, -1);
    std::vector<char> open(n, 0);
    for (size_t i = 0; i < n; ++i) open[i] = OpenWin(m, (int)i) ? 1 : 0;
    int id = 0;
    std::vector<int> stack;
    for (size_t i = 0; i < n; ++i) {
        if (!open[i] || m.comp[i] >= 0) continue;
        m.comp[i] = id;
        stack.push_back((int)i);
        while (!stack.empty()) {
            int k = stack.back();
            stack.pop_back();
            int x = k % m.w, y = k / m.w;
            int nb[4] = {x > 0 ? k - 1 : -1, x + 1 < m.w ? k + 1 : -1, y > 0 ? k - m.w : -1, y + 1 < m.h ? k + m.w : -1};
            for (int q : nb)
                if (q >= 0 && open[(size_t)q] && m.comp[(size_t)q] < 0) {
                    m.comp[(size_t)q] = id;
                    stack.push_back(q);
                }
        }
        ++id;
    }
    return id;
}

void WinsAround(const Map& m, int x, int y, std::vector<int>& out) {
    for (int wy = y - 1; wy <= y; ++wy)
        for (int wx = x - 1; wx <= x; ++wx) {
            int k = m.Index(wx, wy);
            if (k < 0 || wx - m.minX + 1 >= m.w || wy - m.minY + 1 >= m.h) continue;
            if (std::find(out.begin(), out.end(), k) == out.end()) out.push_back(k);
        }
}

int MainComp(const Map& m) {
    std::unordered_map<int, int> score;
    for (int k : m.anchors)
        if (m.comp[(size_t)k] >= 0) ++score[m.comp[(size_t)k]];
    if (score.empty())
        for (int c : m.comp)
            if (c >= 0) ++score[c];
    int best = -1, bestN = 0;
    for (const auto& kv : score)
        if (kv.second > bestN || (kv.second == bestN && kv.first < best)) {
            best = kv.first;
            bestN = kv.second;
        }
    return best;
}

bool Reached(const Map& m, const std::vector<int>& wins, int main) {
    for (int k : wins)
        if (m.comp[(size_t)k] == main) return true;
    return false;
}

bool NeedsOk(const Map& m, int main) {
    for (const auto& n : m.needs)
        if (!Reached(m, n, main)) return false;
    return true;
}

bool LocalOk(Map& m, const Shape& s, int ox, int oy, bool floor, bool access, bool onRug) {
    for (const Off& o : s.foot) {
        const Cell* c = m.Get(ox + o.dx, oy + o.dy);
        if (!c || c->taken || c->soft) return false;
        if (floor) {
            if (c->use == uFoot || c->rug) return false;
            continue;
        }
        if (c->use != uFree || (c->rug && !onRug)) return false;
    }
    if (access)
        for (const Off& o : s.aisle)
            if (!Passable(m.Get(ox + o.dx, oy + o.dy))) return false;
    return true;
}

float Score(Map& m, const Shape& s, int ox, int oy) {
    int back = 0, side = 0, reuse = 0;
    for (const Off& o : s.back)
        if (!Passable(m.Get(ox + o.dx, oy + o.dy))) ++back;
    for (const Off& o : s.side)
        if (!Passable(m.Get(ox + o.dx, oy + o.dy))) ++side;
    for (const Off& o : s.aisle) {
        const Cell* c = m.Get(ox + o.dx, oy + o.dy);
        if (c && (c->use == uAisle || c->use == uWalk)) ++reuse;
    }
    return (float)(back * 6 + side + reuse * 2);
}

float CenterDist(const Map& m, const Shape& s, int ox, int oy) {
    float sx = 0, sy = 0;
    for (const Off& o : s.foot) {
        sx += (float)(ox + o.dx);
        sy += (float)(oy + o.dy);
    }
    float n = (float)std::max<size_t>(1, s.foot.size());
    float dx = sx / n - m.cx, dy = sy / n - m.cy;
    return dx * dx + dy * dy;
}

bool GameOk(Map& m, const Info& in, const Shape& s, int ox, int oy) {
    if (!un::Alive(m.grid)) return false;
    for (const Off& o : s.foot) {
        Cell* c = m.Get(ox + o.dx, oy + o.dy);
        if (!c || !un::Alive(c->tile)) return false;
        Object* fc = NewCoord(o.i, o.j);
        Object* ft = fc ? CallV(in.prefab, "GetFootprintTile", {fc}) : nullptr;
        if (!ft) return false;
        if (R.cornerBlocked && un::CallBool(R.cornerBlocked, ft, {c->tile}, true)) return false;
        Object* gc = NewCoord(c->x, c->y);
        if (!gc) return false;
        if (R.tileValid && !un::CallBool(R.tileValid, m.grid, {gc, ft, in.prefab}, false)) return false;
    }
    return true;
}

bool TryCommit(Map& m, const Shape& s, int ox, int oy, bool floor, bool access) {
    if (floor) {
        for (const Off& o : s.foot)
            if (Cell* c = m.Get(ox + o.dx, oy + o.dy)) c->rug = true;
        return true;
    }
    std::vector<std::pair<Cell*, unsigned char>> old;
    for (const Off& o : s.foot) {
        Cell* c = m.Get(ox + o.dx, oy + o.dy);
        if (!c) continue;
        old.push_back({c, c->use});
        c->use = uFoot;
    }
    std::vector<int> need;
    if (access)
        for (const Off& o : s.aisle) {
            Cell* c = m.Get(ox + o.dx, oy + o.dy);
            if (!c) continue;
            if (c->use == uFree) {
                old.push_back({c, c->use});
                c->use = uAisle;
            }
            WinsAround(m, c->x, c->y, need);
        }
    int comps = Label(m);
    int main = MainComp(m);
    bool ok = comps <= m.comps && main >= 0 && NeedsOk(m, main) && (!access || Reached(m, need, main));
    if (!ok) {
        for (auto it = old.rbegin(); it != old.rend(); ++it) it->first->use = it->second;
        Label(m);
        return false;
    }
    m.comps = comps;
    if (access && !need.empty()) m.needs.push_back(std::move(need));
    return true;
}

Object* CurrentProperty(Object* player) {
    Object* p = player && R.currentProperty ? un::Call(R.currentProperty, player) : nullptr;
    return un::Alive(p) ? p : nullptr;
}

bool Owned(Object* p) { return un::Val<bool>(p, R.pIsOwned, false); }

std::string NameOf(Object* p) {
    std::string n = Text(un::Ref(p, R.pName));
    return n.empty() ? std::string("this property") : n;
}

std::string CodeOf(Object* p) { return Text(un::Ref(p, R.pCode)); }

int Capacity(Object* p) { return un::Val<int>(p, R.pCapacity, 0); }

int Staff(Object* p) { return il2::ListCount(un::Ref(p, R.pEmployees)); }

std::vector<Object*> EmployeesOf(Object* p) {
    std::vector<Object*> out;
    for (Object* e : il2::ListItems(un::Ref(p, R.pEmployees)))
        if (Live(e) && !un::Val<bool>(e, R.empFired, false)) out.push_back(e);
    return out;
}

std::string Unusable(Object* p) {
    if (!p || !Owned(p)) return "Stand inside a property you own first";
    if (Is(p, R.rv) && un::Val<bool>(p, R.rvDestroyed, false)) return "The RV is gone";
    if (Is(p, R.manor) && un::Val<int>(p, R.manorState, 0) == 1) return "The manor has to be rebuilt first";
    if (il2::ListCount(un::Ref(p, R.pGrids)) == 0) return "There is nowhere to build in this property";
    return {};
}

Object* FindProperty(const std::string& code) {
    if (code.empty()) return nullptr;
    for (Object* p : il2::ListItems(un::Static(R.pList)))
        if (un::Alive(p) && CodeOf(p) == code) return p;
    return nullptr;
}

int MaxPots() {
    Object* mgr = Singleton(R.empMgr);
    Object* prefab = mgr ? un::Ref(mgr, R.botPrefab) : nullptr;
    int n = prefab && un::Alive(prefab) ? un::Val<int>(prefab, R.botMax, 8) : 8;
    return std::clamp(n, 1, 64);
}

void AddAnchor(Job& j, Object* o, float r) {
    if (un::Alive(o)) j.anchors.push_back({un::Position(o), r});
}

void Anchors(Job& j, Object* prop, Object* player) {
    j.anchors.clear();
    un::Vec3 me = un::Position(player);
    j.anchors.push_back({me, 1.0f});
    AddAnchor(j, un::Ref(prop, R.pInterior), 1.4f);
    AddAnchor(j, un::Ref(prop, R.pNpcSpawn), 1.4f);
    Object* idle = un::Ref(prop, R.pIdle);
    for (size_t i = 0, n = il2::Length(idle); i < n && i < 64; ++i) AddAnchor(j, il2::At(idle, i), 0.8f);
    Object* docks = un::Ref(prop, R.pDocks);
    for (size_t i = 0, n = il2::Length(docks); i < n && i < 16; ++i) AddAnchor(j, il2::At(docks, i), 2.0f);
    const std::pair<Class*, float> doors[] = {{R.door, 1.6f}, {R.roller, 2.6f}, {R.sliding, 1.6f}};
    for (const auto& d : doors) {
        if (!d.first) continue;
        for (Object* o : un::FindAll(d.first)) {
            if (!un::Alive(o)) continue;
            un::Vec3 p = un::Position(o);
            if (un::Dist(p, me) <= kDoorRange) j.anchors.push_back({p, d.second});
        }
    }
}

void BuildMap(Job& j, Object* grid) {
    std::vector<Object*> tiles = il2::ListItems(un::Ref(grid, R.gTiles));
    if (tiles.size() < 4 || tiles.size() > 20000) return;
    Object* first = nullptr;
    for (Object* t : tiles)
        if (un::Alive(t)) {
            first = t;
            break;
        }
    if (!first || !CallVBool(first, "CanBeBuiltOn", {}, false)) return;
    Map m;
    m.grid = grid;
    int minX = INT_MAX, minY = INT_MAX, maxX = INT_MIN, maxY = INT_MIN;
    for (Object* t : tiles) {
        if (!un::Alive(t)) continue;
        Cell c;
        c.tile = t;
        c.x = un::Val<int>(t, R.tX, 0);
        c.y = un::Val<int>(t, R.tY, 0);
        c.pos = un::Position(t);
        minX = std::min(minX, c.x);
        minY = std::min(minY, c.y);
        maxX = std::max(maxX, c.x);
        maxY = std::max(maxY, c.y);
        m.cells.push_back(c);
    }
    if (m.cells.size() < 4) return;
    long long area = (long long)(maxX - minX + 1) * (long long)(maxY - minY + 1);
    if (area <= 0 || area > 40000) return;
    m.minX = minX;
    m.minY = minY;
    m.w = maxX - minX + 1;
    m.h = maxY - minY + 1;
    m.at.assign((size_t)area, -1);
    for (size_t i = 0; i < m.cells.size(); ++i) {
        int k = m.Index(m.cells[i].x, m.cells[i].y);
        if (k >= 0 && m.at[(size_t)k] < 0) m.at[(size_t)k] = (int)i;
    }
    std::unordered_map<Object*, std::vector<int>> occupants;
    for (size_t i = 0; i < m.cells.size(); ++i) {
        Cell& c = m.cells[i];
        bool hard = false, soft = false;
        for (Object* o : il2::ListItems(un::Ref(c.tile, R.tOcc))) {
            if (!o) continue;
            if (Is(o, R.floorItem)) {
                soft = true;
            } else {
                hard = true;
                occupants[o].push_back((int)i);
            }
        }
        c.taken = hard;
        c.soft = soft && !hard;
    }
    for (Cell& c : m.cells) {
        if (c.taken) continue;
        for (const auto& a : j.anchors) {
            if (std::fabs(c.pos.y - a.first.y) > kRise) continue;
            float dx = c.pos.x - a.first.x, dz = c.pos.z - a.first.z;
            if (dx * dx + dz * dz > a.second * a.second) continue;
            c.use = uWalk;
            WinsAround(m, c.x, c.y, m.anchors);
            break;
        }
    }
    m.comps = Label(m);
    int main = MainComp(m);
    const int nb[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
    for (const auto& kv : occupants) {
        std::vector<int> wins;
        for (int ci : kv.second) {
            const Cell& c = m.cells[(size_t)ci];
            for (const auto& d : nb) {
                const Cell* n = m.Get(c.x + d[0], c.y + d[1]);
                if (n && !n->taken) WinsAround(m, n->x, n->y, wins);
            }
        }
        if (!wins.empty() && main >= 0 && Reached(m, wins, main)) m.needs.push_back(std::move(wins));
    }
    float sx = 0, sy = 0;
    for (const Cell& c : m.cells) {
        sx += (float)c.x;
        sy += (float)c.y;
        if (!c.taken && !c.soft && c.use == uFree) ++m.free;
    }
    m.cx = sx / (float)m.cells.size();
    m.cy = sy / (float)m.cells.size();
    j.maps.push_back(std::move(m));
}

struct Spot {
    int map = -1, ox = 0, oy = 0, rot = 0;
};

struct Cand {
    int ox = 0, oy = 0, rot = 0;
    float score = 0;
};

struct Warm {
    float x = 0, y = 0, have = 0;
};

void CenterOf(const Shape& s, int ox, int oy, float& x, float& y) {
    float sx = 0, sy = 0;
    for (const Off& o : s.foot) {
        sx += (float)(ox + o.dx);
        sy += (float)(oy + o.dy);
    }
    float n = (float)std::max<size_t>(1, s.foot.size());
    x = sx / n;
    y = sy / n;
}

float HeatAt(float dx, float dy) {
    float d2 = (dx * dx + dy * dy) * 0.25f;
    return std::max(0.0f, 1.0f - d2 / 16.0f);
}

std::vector<Warm> Targets(const Job& j, int mi, bool cool) {
    std::vector<Warm> out;
    std::vector<std::pair<float, float>> acs;
    for (const Planned& p : j.items) {
        if (p.map != mi || p.state == 4) continue;
        bool target = cool ? p.role == rShroom : (p.role == rPot || p.role == rTent || p.role == rDryer);
        if (!target && p.role != (cool ? rCool : rAc)) continue;
        const Info* in = InfoOf(p.id);
        if (!in) continue;
        float x, y;
        CenterOf(ShapeOf(in->fx, in->fy, p.rot, 0), p.ox, p.oy, x, y);
        if (target) {
            Warm w;
            w.x = x;
            w.y = y;
            out.push_back(w);
        } else {
            acs.push_back({x, y});
        }
    }
    for (Warm& w : out) {
        for (const auto& a : acs) w.have += HeatAt(w.x - a.first, w.y - a.second);
        w.have = std::min(1.0f, w.have);
    }
    return out;
}

float HeatScore(const std::vector<Warm>& targets, const Shape& s, int ox, int oy, float cap) {
    float x, y, gain = 0;
    CenterOf(s, ox, oy, x, y);
    for (const Warm& w : targets) {
        float add = HeatAt(w.x - x, w.y - y);
        if (add > 0) gain += std::min(add, std::max(0.0f, cap - w.have));
    }
    return gain;
}

bool BedInfo(const Info* in) { return in && Is(in->prefab, R.bed); }

std::vector<Warm> Beds(const Job& j, int mi) {
    std::vector<Warm> out;
    if (mi < 0 || (size_t)mi >= j.maps.size()) return out;
    for (const Planned& p : j.items) {
        if (p.map != mi || p.state == 4) continue;
        const Info* in = InfoOf(p.id);
        if (!in || (p.role != rShroom && !BedInfo(in))) continue;
        Warm w;
        CenterOf(ShapeOf(in->fx, in->fy, p.rot, 0), p.ox, p.oy, w.x, w.y);
        out.push_back(w);
    }
    const Map& m = j.maps[(size_t)mi];
    Object* prop = j.prop ? il2::Pinned(j.prop) : nullptr;
    for (Object* it : il2::ListItems(un::Ref(prop, R.pItems))) {
        if (!Is(it, R.bed) || !Live(it) || un::Ref(it, R.ownerGrid) != m.grid) continue;
        un::Vec3 at = un::Position(it);
        const Cell* best = nullptr;
        float bd = 1e9f;
        for (const Cell& c : m.cells) {
            float dx = c.pos.x - at.x, dz = c.pos.z - at.z, d = dx * dx + dz * dz;
            if (d < bd) {
                bd = d;
                best = &c;
            }
        }
        if (!best || bd > 4.0f) continue;
        Warm w;
        w.x = (float)best->x;
        w.y = (float)best->y;
        out.push_back(w);
    }
    return out;
}

bool NearAny(const std::vector<Warm>& spots, const Shape& s, int ox, int oy) {
    float x, y;
    CenterOf(s, ox, oy, x, y);
    for (const Warm& w : spots) {
        float dx = w.x - x, dy = w.y - y;
        if ((dx * dx + dy * dy) * 0.25f < 25.0f) return true;
    }
    return false;
}

std::vector<Warm> Coolers(const Job& j, int mi) {
    std::vector<Warm> out;
    for (const Planned& p : j.items) {
        if (p.map != mi || p.state == 4 || p.role != rCool) continue;
        const Info* in = InfoOf(p.id);
        if (!in) continue;
        Warm w;
        CenterOf(ShapeOf(in->fx, in->fy, p.rot, 0), p.ox, p.oy, w.x, w.y);
        out.push_back(w);
    }
    return out;
}

float ColdAt(const std::vector<Warm>& coolers, float x, float y) {
    float sum = 0;
    for (const Warm& w : coolers) sum += HeatAt(w.x - x, w.y - y);
    return sum;
}

float ColdAt(const std::vector<Warm>& coolers, const Shape& s, int ox, int oy) {
    float x, y;
    CenterOf(s, ox, oy, x, y);
    return ColdAt(coolers, x, y);
}

float RoomScore(Map& m, const std::vector<Warm>& coolers, const Shape& s, int ox, int oy) {
    float x, y;
    CenterOf(s, ox, oy, x, y);
    int cx = (int)std::lround(x), cy = (int)std::lround(y), n = 0;
    for (int dy = -6; dy <= 6; ++dy)
        for (int dx = -6; dx <= 6; ++dx) {
            if (dx * dx + dy * dy > 36) continue;
            const Cell* c = m.Get(cx + dx, cy + dy);
            if (!c || c->taken || c->soft || c->use != uFree) continue;
            if (!coolers.empty() && ColdAt(coolers, (float)(cx + dx), (float)(cy + dy)) >= 0.4f) continue;
            ++n;
        }
    return (float)n;
}

bool FindSpot(Job& j, int role, const Info& in, const Info* also, int depth, Spot& out, Clock::time_point t0, bool& later) {
    const RoleSpec& rs = kRoles[role];
    bool access = rs.access, floor = in.floor, onRug = role == rTable;
    int d = access ? depth : 0;
    std::vector<Cand> cands;
    size_t first = j.scanMap;
    for (; j.scanMap < j.order.size(); ++j.scanMap) {
        if (j.scanMap > first && Seconds(t0) > kBudget) {
            later = true;
            return false;
        }
        int mi = j.order[j.scanMap];
        Map& m = j.maps[(size_t)mi];
        cands.clear();
        bool heat = role == rAc, cool = role == rCool, coldBed = role == rShroom && j.cool && j.count[rCool] > 0;
        std::vector<Warm> warm, beds, coolers;
        if (heat) {
            warm = Targets(j, mi, false);
            if (warm.empty()) continue;
            beds = Beds(j, mi);
        } else if (cool) {
            warm = Targets(j, mi, true);
            coolers = Coolers(j, mi);
        } else if (coldBed) {
            coolers = Coolers(j, mi);
            if (coolers.empty()) continue;
        }
        for (const Cell& c : m.cells)
            for (int rot = 0; rot < 360; rot += 90) {
                if ((heat || cool) && rot > 0) break;
                const Shape& s = ShapeOf(in.fx, in.fy, rot, d);
                if (!LocalOk(m, s, c.x, c.y, floor, access, onRug)) continue;
                if (heat && NearAny(beds, s, c.x, c.y)) continue;
                if (coldBed && ColdAt(coolers, s, c.x, c.y) < 0.4f) continue;
                Cand cd;
                cd.ox = c.x;
                cd.oy = c.y;
                cd.rot = rot;
                if (heat) cd.score = HeatScore(warm, s, c.x, c.y, 1.0f);
                else if (cool) cd.score = RoomScore(m, coolers, s, c.x, c.y) + 8.0f * HeatScore(warm, s, c.x, c.y, 0.5f);
                else cd.score = rs.center ? -CenterDist(m, s, c.x, c.y) : Score(m, s, c.x, c.y);
                if (heat && cd.score < 1.5f) continue;
                if (cool && cd.score < 12.0f) continue;
                cands.push_back(cd);
            }
        if (cands.empty()) continue;
        size_t top = std::min(kTop, cands.size());
        std::partial_sort(cands.begin(), cands.begin() + (std::ptrdiff_t)top, cands.end(),
                          [](const Cand& a, const Cand& b) { return a.score > b.score; });
        for (size_t k = 0; k < top; ++k) {
            const Cand& cd = cands[k];
            const Shape& s = ShapeOf(in.fx, in.fy, cd.rot, d);
            if (!GameOk(m, in, s, cd.ox, cd.oy)) continue;
            if (also && !GameOk(m, *also, ShapeOf(also->fx, also->fy, cd.rot, 0), cd.ox, cd.oy)) continue;
            if (!TryCommit(m, s, cd.ox, cd.oy, floor, access)) continue;
            out.map = mi;
            out.ox = cd.ox;
            out.oy = cd.oy;
            out.rot = cd.rot;
            return true;
        }
    }
    return false;
}

Planning PlanOne(Job& j, int role, Clock::time_point t0) {
    int use = role == rPot && !j.grow ? rTent : role;
    const Info* in = InfoOf(j.pick[use]);
    if (!in) return pLocked;
    const Info* rack = use == rPot ? InfoOf(j.pick[rRack]) : nullptr;
    if (use == rPot && !rack) return pLocked;
    Spot sp;
    bool found = false, later = false;
    if (j.scanPass == 0) {
        found = FindSpot(j, use, *in, rack, 2, sp, t0, later);
        if (later) return pLater;
        if (!found && kRoles[use].access && j.noWorkers) {
            j.scanPass = 1;
            j.scanMap = 0;
            if (Seconds(t0) > kBudget) return pLater;
        }
    }
    if (!found && j.scanPass == 1) {
        found = FindSpot(j, use, *in, rack, 1, sp, t0, later);
        if (later) return pLater;
    }
    j.scanPass = 0;
    j.scanMap = 0;
    if (!found) return pNoRoom;
    Planned p;
    p.role = use;
    p.id = j.pick[use];
    p.map = sp.map;
    p.ox = sp.ox;
    p.oy = sp.oy;
    p.rot = sp.rot;
    j.items.push_back(p);
    if (use == rPot) {
        Planned r = p;
        r.role = rRack;
        r.id = j.pick[rRack];
        j.items.push_back(r);
        Planned l;
        l.role = rLight;
        l.id = j.pick[rLight];
        l.map = sp.map;
        l.pair = (int)j.items.size() - 1;
        j.items.push_back(l);
    }
    ++j.count[role];
    return pPlaced;
}

void AddWant(Job& j, int role, int n, bool optional = false, bool upTo = false) {
    if (n <= 0) return;
    Want w;
    w.role = role;
    w.n = n;
    w.optional = optional;
    w.upTo = upTo;
    j.wants.push_back(w);
}

void SetMix(Job& j, int n) {
    j.bot = j.chem = j.hand = j.clean = 0;
    if (n <= 0) return;
    switch (j.kind) {
    case kWeed:
        j.clean = n >= 5 ? 1 : 0;
        j.hand = n >= 2 ? std::min(2, std::max(1, n / 5)) : 0;
        j.bot = std::min(8, n - j.clean - j.hand);
        break;
    case kShroom:
        j.clean = n >= 5 ? 1 : 0;
        j.hand = n >= 2 ? 1 : 0;
        j.bot = std::min(4, n - j.clean - j.hand);
        break;
    case kDry:
        j.hand = n >= 3 ? 1 : 0;
        j.bot = std::min(2, n - j.hand);
        break;
    case kCoke:
        j.clean = n >= 6 ? 1 : 0;
        j.hand = n >= 3 ? 1 : 0;
        j.chem = n >= 6 ? 2 : 1;
        j.bot = std::min(6, n - j.clean - j.hand - j.chem);
        break;
    case kMeth:
        j.clean = n >= 5 ? 1 : 0;
        j.hand = n >= 2 ? std::min(2, std::max(1, n / 4)) : 0;
        j.chem = std::min(4, n - j.clean - j.hand);
        break;
    case kMix:
        j.clean = n >= 6 ? 1 : 0;
        j.chem = std::min(2, n - j.clean);
        j.hand = n - j.clean - j.chem >= 1 ? 1 : 0;
        break;
    case kPack:
        j.clean = n >= 6 ? 1 : 0;
        j.hand = std::min(4, n - j.clean);
        break;
    case kMixed: {
        j.clean = n >= 5 ? 1 : 0;
        int rem = n - j.clean;
        j.hand = rem >= 2 ? std::min(2, std::max(1, rem / 5)) : 0;
        rem -= j.hand;
        j.chem = std::min(3, std::max(rem > 0 ? 1 : 0, rem / 3));
        rem -= j.chem;
        j.bot = std::min(6, rem);
        break;
    }
    case kStarter:
        j.hand = n >= 2 ? 1 : 0;
        j.bot = 1;
        break;
    default:
        break;
    }
    j.bot = std::max(0, j.bot);
    j.chem = std::max(0, j.chem);
    j.hand = std::max(0, j.hand);
    j.clean = std::max(0, j.clean);
}

void HeatWants(Job& j, int role, int total) {
    bool heat = A.heat && !j.pick[rAc].empty();
    const int step = 6;
    int have = 0;
    while (have < total) {
        have = std::min(total, have + step);
        AddWant(j, role, have, true, true);
        if (heat && have >= 4) AddWant(j, rAc, (have + step - 1) / step, true, true);
    }
}

void CoolWants(Job& j, int role, int total) {
    const int step = 8;
    int have = 2, acs = 1;
    while (have < total) {
        have = std::min(total, have + step);
        AddWant(j, role, have, true, true);
        if (j.cool && have < total) AddWant(j, rCool, ++acs, true, true);
    }
    if (j.cool) AddWant(j, role, total, true, true);
}

void PlanWants(Job& j, int homes) {
    j.cool = j.kind == kShroom && A.heat && !j.pick[rCool].empty();
    int workers = j.bot + j.chem + j.hand + j.clean;
    int bins = j.clean > 0 ? 2 : 0;
    int grow = j.bot * j.maxPots;
    switch (j.kind) {
    case kWeed:
        AddWant(j, rPot, 2);
        AddWant(j, rPacker, 1);
        AddWant(j, rFarmShelf, 1);
        AddWant(j, rOutShelf, 1);
        if (j.hand > 0) AddWant(j, rPackShelf, 1);
        AddWant(j, rHome, workers);
        AddWant(j, rBin, bins);
        if (j.hand >= 2) AddWant(j, rPacker, 1, true);
        HeatWants(j, rPot, grow > 0 ? std::clamp(grow, 4, 64) : 12);
        break;
    case kCoke:
        AddWant(j, rPot, 2);
        AddWant(j, rCauldron, 1);
        AddWant(j, rOven, 1);
        AddWant(j, rPacker, 1);
        AddWant(j, rFarmShelf, 1);
        AddWant(j, rChemShelf, 1);
        AddWant(j, rOutShelf, 1);
        if (j.hand > 0) AddWant(j, rPackShelf, 1);
        AddWant(j, rHome, workers);
        AddWant(j, rBin, bins);
        if (j.chem >= 2) AddWant(j, rCauldron, 1, true);
        HeatWants(j, rPot, grow > 0 ? std::clamp(grow, 4, 48) : 12);
        break;
    case kMeth: {
        AddWant(j, rChem, 1);
        AddWant(j, rOven, 1);
        AddWant(j, rPacker, 1);
        AddWant(j, rChemShelf, 1);
        AddWant(j, rOutShelf, 1);
        if (j.hand > 0) AddWant(j, rPackShelf, 1);
        AddWant(j, rHome, workers);
        AddWant(j, rBin, bins);
        int pairs = std::clamp(j.chem * 2, 2, 8);
        for (int k = 1; k < pairs; ++k) {
            AddWant(j, rChem, 1, true);
            AddWant(j, rOven, 1, true);
        }
        if (j.hand >= 2) AddWant(j, rPacker, 1, true);
        break;
    }
    case kShroom:
        AddWant(j, rSpawn, 1);
        if (j.cool) AddWant(j, rCool, 1, true);
        AddWant(j, rShroom, 2);
        AddWant(j, rPacker, 1);
        AddWant(j, rFarmShelf, 1);
        AddWant(j, rOutShelf, 1);
        if (j.hand > 0) AddWant(j, rPackShelf, 1);
        AddWant(j, rHome, workers);
        AddWant(j, rBin, bins);
        CoolWants(j, rShroom, grow > 0 ? std::clamp(grow - 1, 4, 32) : 12);
        break;
    case kMix:
        AddWant(j, rMixer, 1);
        AddWant(j, rMixShelf, 1);
        AddWant(j, rPacker, 1);
        AddWant(j, rOutShelf, 1);
        AddWant(j, rHome, workers);
        AddWant(j, rBin, bins);
        AddWant(j, rMixer, std::clamp(j.chem * 4, 2, 8), true, true);
        break;
    case kPack:
        AddWant(j, rPacker, 1);
        AddWant(j, rPackShelf, 1);
        AddWant(j, rOutShelf, 1);
        AddWant(j, rPress, 1);
        AddWant(j, rHome, workers);
        AddWant(j, rBin, bins);
        AddWant(j, rPacker, std::clamp(j.hand * 2, 2, 8), true, true);
        AddWant(j, rOutShelf, 1, true);
        break;
    case kDry:
        AddWant(j, rDryer, 2);
        AddWant(j, rOutShelf, 1);
        AddWant(j, rHome, workers);
        AddWant(j, rBin, bins);
        HeatWants(j, rDryer, 12);
        break;
    case kStorage:
        AddWant(j, rSafe, 1);
        AddWant(j, rStore, 24, true, true);
        break;
    case kMixed:
        AddWant(j, rPot, 2);
        AddWant(j, rChem, 1);
        AddWant(j, rOven, 1);
        AddWant(j, rMixer, 1);
        AddWant(j, rPacker, 1);
        AddWant(j, rFarmShelf, 1);
        AddWant(j, rChemShelf, 1);
        AddWant(j, rOutShelf, 1);
        if (j.hand > 0) AddWant(j, rPackShelf, 1);
        AddWant(j, rHome, workers);
        AddWant(j, rBin, bins);
        for (int k = 1; k < j.chem; ++k) {
            AddWant(j, rChem, 1, true);
            AddWant(j, rOven, 1, true);
        }
        if (j.hand >= 2) AddWant(j, rPacker, 1, true);
        HeatWants(j, rPot, grow > 0 ? std::clamp(grow, 4, 48) : 12);
        break;
    case kStarter:
        AddWant(j, rTent, 2);
        AddWant(j, rPacker, 1);
        AddWant(j, rSmallShelf, 1);
        AddWant(j, rHome, workers);
        AddWant(j, rTent, 8, true, true);
        break;
    case kHomes:
        AddWant(j, rHome, homes);
        break;
    case kLounge:
        AddWant(j, rRug, 1);
        AddWant(j, rTv, 1);
        AddWant(j, rTable, 1);
        AddWant(j, rJukebox, 1);
        AddWant(j, rLamp, 2);
        AddWant(j, rClock, 1);
        break;
    default:
        break;
    }
}

std::string SlotItemId(Object* slot) {
    Object* inst = slot && R.slotItem ? un::Call(R.slotItem, slot) : nullptr;
    Object* def = inst && R.instDef ? un::Call(R.instDef, inst) : nullptr;
    return IdOf(def);
}

int SlotQty(Object* slot) { return slot && R.slotQty ? un::CallInt(R.slotQty, slot, {}, 0) : 0; }

std::vector<Object*> SlotsOf(Object* arr) {
    std::vector<Object*> out;
    for (size_t i = 0, n = il2::Length(arr); i < n && i < 32; ++i)
        if (Object* s = il2::At(arr, i)) out.push_back(s);
    return out;
}

bool AllEmpty(const std::vector<Object*>& slots) {
    for (Object* s : slots)
        if (SlotQty(s) > 0) return false;
    return !slots.empty();
}

int TopSlot(Object* slot, Object* def) {
    if (!slot || !def) return 0;
    std::string have = SlotItemId(slot);
    if (!have.empty() && have != IdOf(def)) return 0;
    Object* probe = Instance(def, 1);
    bool filters = false;
    int cap = probe ? CallVInt(slot, "GetCapacityForItem", {probe, &filters}, 0) : 0;
    if (cap <= 0) return 0;
    int q = std::min(cap, StackOf(def));
    Object* inst = Instance(def, q);
    bool ok = false;
    if (inst) CallV(slot, "InsertItem", {inst}, &ok);
    return ok ? q : 0;
}

int TopOrStart(Object* slot, Object* fallback) {
    if (!slot) return 0;
    std::string id = SlotItemId(slot);
    return TopSlot(slot, id.empty() ? fallback : Def(id));
}

bool FillGrow(Object* g, Object* soil, bool busy) {
    if (!Live(g)) return false;
    bool changed = false;
    if (!busy && soil && R.soilAllowed && un::CallBool(R.soilAllowed, g, {soil}, false) && un::CallFloat(R.soilNorm, g, {}, 1.0f) < 0.99f) {
        float cap = un::CallFloat(R.soilCap, g, {}, 0.0f);
        int uses = std::max(1, un::Val<int>(soil, R.soilUses, 1));
        bool ok = false;
        if (cap > 0) CallV(g, "SetSoil", {soil}, &ok);
        if (ok) {
            un::Call(R.setSoilAmount, g, {&cap});
            un::Call(R.setUses, g, {&uses});
            un::Call(R.syncSoil, g);
            changed = true;
        }
    }
    if (R.moistNorm && un::CallFloat(R.moistNorm, g, {}, 1.0f) < 0.95f) {
        float cap = un::CallFloat(R.moistCap, g, {}, 0.0f);
        bool ok = false;
        if (cap > 0) CallV(g, "SetMoistureAmount", {&cap}, &ok);
        if (ok) {
            un::Call(R.syncMoisture, g);
            changed = true;
        }
    }
    return changed;
}

bool PlantPot(Object* pot, const std::string& seedId) {
    if (seedId.empty() || !R.canSeed || !R.plant || !Live(pot) || un::Ref(pot, R.potPlant)) return false;
    Object* reason = nullptr;
    if (!un::CallBool(R.canSeed, pot, {&reason}, false)) return false;
    Object* s = il2::NewString(seedId.c_str());
    float progress = 0.0f;
    bool ok = false;
    if (s) un::Call(R.plant, pot, {s, &progress}, &ok);
    return ok;
}

bool StartColony(Object* bed) {
    if (!R.colony || !R.fullSoil || !Live(bed) || un::Ref(bed, R.bedColony)) return false;
    if (!un::CallBool(R.fullSoil, bed, {}, false)) return false;
    Object* s = il2::NewString("shroomspawn");
    bool ok = false;
    if (s) un::Call(R.colony, bed, {s}, &ok);
    return ok;
}

int FillChem(Object* st, bool unlocked) {
    std::vector<Object*> slots = SlotsOf(un::Ref(st, R.chemSlots));
    if (slots.empty()) return 0;
    int added = 0;
    if (!AllEmpty(slots)) {
        for (Object* s : slots) {
            std::string id = SlotItemId(s);
            if (!id.empty()) added += TopSlot(s, Def(id));
        }
        return added;
    }
    std::vector<Object*> used;
    for (Object* d : {Supply("acid", unlocked), PickDef(kPseudo, unlocked), Supply("phosphorus", unlocked)}) {
        if (!d) continue;
        for (Object* s : slots) {
            if (std::find(used.begin(), used.end(), s) != used.end()) continue;
            int q = TopSlot(s, d);
            if (q <= 0) continue;
            added += q;
            used.push_back(s);
            break;
        }
    }
    return added;
}

int FillCauldron(Object* st, bool unlocked) {
    int added = 0;
    Object* leaf = Supply("cocaleaf", unlocked);
    for (Object* s : SlotsOf(un::Ref(st, R.cauldronSlots))) added += TopSlot(s, leaf);
    return added + TopSlot(un::Ref(st, R.cauldronLiquid), Supply("gasoline", unlocked));
}

int FillStation(Object* st, bool unlocked) {
    if (!Live(st)) return 0;
    if (Is(st, R.chem)) return FillChem(st, unlocked);
    if (Is(st, R.cauldron)) return FillCauldron(st, unlocked);
    if (Is(st, R.mixer)) return TopOrStart(un::Ref(st, R.mixerSlot), PickDef(kMixers, unlocked));
    if (Is(st, R.packer)) return TopOrStart(un::Ref(st, R.packSlot), Supply("baggie", unlocked));
    if (Is(st, R.spawnSt))
        return TopSlot(un::Ref(st, R.grainSlot), Supply("grainbag", unlocked)) +
               TopSlot(un::Ref(st, R.syringeSlot), Supply("sporesyringe", unlocked));
    return 0;
}

Object* StoreOf(Object* item) { return Live(item) && Is(item, R.placeable) ? un::Ref(item, R.placeStorage) : nullptr; }

Object* HomeOf(Object* item) { return Live(item) && R.home ? un::CompInChildren(item, R.home, true) : nullptr; }

int TopUpStore(Object* se, Object* def, int stacks) {
    if (!Live(se) || !def || stacks <= 0) return 0;
    std::string id = IdOf(def);
    int stack = StackOf(def);
    int target = stacks * stack, have = 0, added = 0;
    for (Object* s : il2::ListItems(un::Ref(se, R.storeSlots)))
        if (SlotItemId(s) == id) have += SlotQty(s);
    for (int guard = 0; have < target && guard < stacks + 2; ++guard) {
        int q = std::min(stack, target - have);
        Object* inst = Instance(def, q);
        if (!inst) break;
        int fit = un::CallInt(R.storeFit, se, {inst}, 0);
        if (fit <= 0) break;
        if (fit < q) {
            q = fit;
            inst = Instance(def, q);
            if (!inst) break;
        }
        bool net = true, ok = false;
        un::Call(R.storeInsert, se, {inst, &net}, &ok);
        if (!ok) break;
        have += q;
        added += q;
    }
    return added;
}

int StockUp(Object* se, const Stock& stock) {
    int added = 0;
    for (const auto& s : stock) added += TopUpStore(se, s.first, s.second);
    return added;
}

bool Wage(Object* home, float wage) {
    if (!Live(home) || !R.cashSum || !R.setBalance || !(wage > 0)) return false;
    float have = un::CallFloat(R.cashSum, home, {}, 0.0f);
    if (have >= wage * 2.0f) return false;
    float add = wage * 7.0f - have;
    Object* se = un::Ref(home, R.homeStorage);
    Object* inst = Instance(Def("cash"), 1);
    if (!Live(se) || !inst || !Is(inst, R.cash)) return false;
    bool keep = false, ok = false;
    un::Call(R.setBalance, inst, {&add, &keep}, &ok);
    if (!ok || un::CallInt(R.storeFit, se, {inst}, 0) < 1) return false;
    bool net = true;
    ok = false;
    un::Call(R.storeInsert, se, {inst, &net}, &ok);
    return ok;
}

bool Feed(Object* pot, Object* fert) {
    if (!fert || !R.applyAdditive || !Live(pot) || !Is(pot, R.pot) || !un::Ref(pot, R.potPlant)) return false;
    Object* reason = nullptr;
    if (!CallVBool(pot, "CanApplyAdditive", {fert, &reason}, false)) return false;
    Object* s = il2::NewString(IdOf(fert).c_str());
    bool ok = false;
    if (s) un::Call(R.applyAdditive, pot, {s}, &ok);
    return ok;
}

Object* SeedOf(Object* pot) {
    Object* f = FieldObj(pot, "Seed");
    Object* d = f ? un::Ref(f, R.itemSelected) : nullptr;
    return un::Alive(d) ? d : nullptr;
}

bool Staffed(Object* item, const char* field) {
    Object* f = FieldObj(item, field);
    return f && un::Ref(f, R.npcSelected) != nullptr;
}

bool SetObj(Object* owner, const char* name, Object* value) {
    Object* f = FieldObj(owner, name);
    if (!f || !Live(value) || !R.setObject || un::Ref(f, R.objSelected) == value) return false;
    bool net = true, ok = false;
    un::Call(R.setObject, f, {value, &net}, &ok);
    return ok;
}

bool AddAssign(Object* worker, const char* name, Object* item) {
    Object* f = FieldObj(worker, name);
    if (!f || !Live(item) || !R.addItem) return false;
    std::vector<Object*> have = il2::ListItems(un::Ref(f, R.listSelected));
    if (std::find(have.begin(), have.end(), item) != have.end()) return false;
    int max = un::Val<int>(f, R.listMax, 0);
    if (max > 0 && (int)have.size() >= max) return false;
    bool ok = false;
    un::Call(R.addItem, f, {item}, &ok);
    return ok;
}

bool SetItemField(Object* owner, const char* name, Object* def) {
    Object* f = FieldObj(owner, name);
    if (!f || !def || !R.setItem) return false;
    bool net = true, ok = false;
    un::Call(R.setItem, f, {def, &net}, &ok);
    return ok;
}

bool SetRecipe(Object* station, const std::string& title) {
    Object* f = FieldObj(station, "Recipe");
    if (!f || !R.setRecipe) return false;
    std::vector<Object*> opts = il2::ListItems(un::Ref(f, R.recipeOptions));
    Object* pick = nullptr;
    std::string want = Lower(title);
    if (!want.empty())
        for (Object* r : opts)
            if (Lower(Text(un::Ref(r, R.recipeTitle))) == want) pick = r;
    if (!pick)
        for (Object* r : opts)
            if (Lower(Text(un::Ref(r, R.recipeTitle))) == "liquid meth") pick = r;
    if (!pick)
        for (Object* r : opts)
            if (Lower(Text(un::Ref(r, R.recipeTitle))).find("meth") != std::string::npos) {
                pick = r;
                break;
            }
    if (!pick && !opts.empty()) pick = opts[0];
    if (!pick) return false;
    if (Inst(R.recipeSel) && un::Ref(f, R.recipeSel) == pick) return true;
    bool net = true, ok = false;
    un::Call(R.setRecipe, f, {pick, &net}, &ok);
    return ok;
}

int MaxOf(uint32_t worker, const char* field, int fallback) {
    Object* f = FieldObj(il2::Pinned(worker), field);
    int n = f ? un::Val<int>(f, R.listMax, fallback) : fallback;
    return n > 0 ? n : fallback;
}

std::vector<uint32_t> Pins(const Job& j, std::initializer_list<int> roles) {
    std::vector<uint32_t> v;
    for (const Planned& p : j.items)
        if (p.state == 2 && p.pin && std::find(roles.begin(), roles.end(), p.role) != roles.end()) v.push_back(p.pin);
    return v;
}

uint32_t FirstPin(const Job& j, std::initializer_list<int> roles) {
    for (int r : roles)
        for (const Planned& p : j.items)
            if (p.role == r && p.state == 2 && p.pin) return p.pin;
    return 0;
}

int Spread(Job& j, const std::vector<uint32_t>& workers, const std::vector<uint32_t>& items, const char* field, bool pairs, int fallback) {
    if (workers.empty() || items.empty()) return 0;
    int maxItems = MaxOf(workers[0], field, fallback);
    int w = (int)workers.size(), n = (int)items.size();
    int q = std::min(maxItems, (n + w - 1) / w);
    if (pairs && q % 2 == 1) q = q + 1 <= maxItems ? q + 1 : std::max(1, q - 1);
    q = std::max(1, q);
    for (int k = 0; k < n; ++k) {
        int who = k / q;
        if (who >= w) break;
        uint32_t wp = workers[(size_t)who], ip = items[(size_t)k];
        j.ops.push_back([wp, ip, field](Tally&) { AddAssign(il2::Pinned(wp), field, il2::Pinned(ip)); });
    }
    return q;
}

bool SameEnds(Object* route, Object* from, Object* to) {
    return R.routeSrc && R.routeDst && un::Call(R.routeSrc, route) == from && un::Call(R.routeDst, route) == to;
}

bool AddRoute(Object* worker, Object* from, Object* to, int mode, const std::vector<Object*>& only) {
    Object* f = FieldObj(worker, "Routes");
    if (!A.routes || !f || !Live(from) || !Live(to) || from == to || !Is(from, R.transitIf) || !Is(to, R.transitIf)) return false;
    std::vector<Object*> have = il2::ListItems(un::Ref(f, R.routes));
    int max = un::Val<int>(f, R.maxRoutes, 5);
    if (max > 0 && (int)have.size() >= max) return false;
    for (Object* r : have)
        if (r && SameEnds(r, from, to)) return false;
    Object* r = il2::New(R.route);
    bool ok = false;
    if (r) un::Call(R.routeCtor, r, {from, to}, &ok);
    if (!ok) return false;
    if ((mode == 0 || (mode == 1 && !only.empty())) && R.routeFilter && R.filterMode && R.filterAdd) {
        Object* flt = un::Call(R.routeFilter, r);
        if (flt) {
            un::Call(R.filterMode, flt, {&mode});
            for (Object* d : only)
                if (d) un::Call(R.filterAdd, flt, {d});
        }
    }
    ok = false;
    un::Call(R.routeAdd, f, {r}, &ok);
    return ok;
}

bool SetAcMode(Object* ac, int mode) {
    if (!Live(ac) || !R.acMode || !Is(ac, R.ac) || mode < 0 || mode > 2) return false;
    if (Inst(R.acCur) && un::Val<int>(ac, R.acCur, -1) == mode) return true;
    bool ok = false;
    un::Call(R.acMode, ac, {&mode}, &ok);
    return ok;
}

bool NearBed(const Job& j, size_t k) {
    const Planned& p = j.items[k];
    const Info* in = InfoOf(p.id);
    if (!in || p.map < 0 || (size_t)p.map >= j.maps.size()) return false;
    return NearAny(Beds(j, p.map), ShapeOf(in->fx, in->fy, p.rot, 0), p.ox, p.oy);
}

void Dest(Job& j, uint32_t item, uint32_t dest) {
    if (!item || !dest) return;
    j.ops.push_back([item, dest](Tally&) { SetObj(il2::Pinned(item), "Destination", il2::Pinned(dest)); });
}

void BuildConfigOps(Job& j) {
    j.ops.clear();
    j.oi = 0;
    std::vector<uint32_t> pots = Pins(j, {rPot, rTent}), beds = Pins(j, {rShroom}), spawns = Pins(j, {rSpawn}), dryers = Pins(j, {rDryer}),
                          chems = Pins(j, {rChem}), ovens = Pins(j, {rOven}), cauldrons = Pins(j, {rCauldron}),
                          mixers = Pins(j, {rMixer}), packers = Pins(j, {rPacker}), presses = Pins(j, {rPress}), homes = Pins(j, {rHome}),
                          bins = Pins(j, {rBin});
    uint32_t out = FirstPin(j, {rOutShelf, rSmallShelf, rPackShelf, rStore, rFarmShelf});
    uint32_t farm = FirstPin(j, {rFarmShelf, rSmallShelf, rOutShelf});
    size_t kd = 0, kp = 0, kc = 0;
    auto packOr = [&]() { return packers.empty() ? out : packers[kp++ % packers.size()]; };
    auto potTo = [&]() -> uint32_t {
        if (j.kind == kCoke) return !cauldrons.empty() ? cauldrons[kc++ % cauldrons.size()] : out;
        return !dryers.empty() ? dryers[kd++ % dryers.size()] : packOr();
    };
    Object* seed = j.seed;
    Object* fert = j.kind == kDry ? nullptr : Supply("fertilizer", j.unlocked);
    for (uint32_t p : pots) {
        if (seed) j.ops.push_back([p, seed](Tally&) { SetItemField(il2::Pinned(p), "Seed", seed); });
        if (fert) j.ops.push_back([p, fert](Tally&) { SetItemField(il2::Pinned(p), "Additive1", fert); });
        Dest(j, p, potTo());
    }
    for (uint32_t a : Pins(j, {rAc})) j.ops.push_back([a](Tally&) { SetAcMode(il2::Pinned(a), 2); });
    for (uint32_t a : Pins(j, {rCool})) j.ops.push_back([a](Tally&) { SetAcMode(il2::Pinned(a), 1); });
    Object* spawnDef = Def("shroomspawn");
    for (uint32_t b : beds) {
        if (spawnDef) j.ops.push_back([b, spawnDef](Tally&) { SetItemField(il2::Pinned(b), "Spawn", spawnDef); });
        Dest(j, b, packOr());
    }
    for (uint32_t s : spawns) Dest(j, s, farm ? farm : out);
    for (uint32_t d : dryers) Dest(j, d, packOr());
    for (size_t k = 0; k < chems.size(); ++k) {
        uint32_t c = chems[k];
        j.ops.push_back([c](Tally&) { SetRecipe(il2::Pinned(c), std::string()); });
        Dest(j, c, !ovens.empty() ? ovens[k % ovens.size()] : packOr());
    }
    for (size_t k = 0; k < cauldrons.size(); ++k) Dest(j, cauldrons[k], !ovens.empty() ? ovens[(chems.size() + k) % ovens.size()] : packOr());
    for (uint32_t o : ovens) Dest(j, o, packOr());
    for (uint32_t m : mixers) Dest(j, m, packOr());
    for (uint32_t p : packers) Dest(j, p, out);
    for (uint32_t p : presses) Dest(j, p, out);

    std::vector<uint32_t> all, bots, chemists, handlers, cleaners;
    for (const Worker& w : j.workers) {
        if (!w.pin) continue;
        all.push_back(w.pin);
        if (!w.ours) continue;
        if (w.type == 0) bots.push_back(w.pin);
        else if (w.type == 1) handlers.push_back(w.pin);
        else if (w.type == 2) chemists.push_back(w.pin);
        else if (w.type == 3) cleaners.push_back(w.pin);
    }
    for (size_t k = 0; k < all.size() && k < homes.size(); ++k) {
        uint32_t wp = all[k], hp = homes[k];
        j.ops.push_back([wp, hp](Tally&) { SetObj(il2::Pinned(wp), "Home", il2::Pinned(hp)); });
    }
    if (!bots.empty()) {
        if (farm)
            for (uint32_t b : bots) j.ops.push_back([b, farm](Tally&) { SetObj(il2::Pinned(b), "Supplies", il2::Pinned(farm)); });
        std::vector<uint32_t> work = pots;
        work.insert(work.end(), beds.begin(), beds.end());
        work.insert(work.end(), spawns.begin(), spawns.end());
        work.insert(work.end(), dryers.begin(), dryers.end());
        Spread(j, bots, work, "Assigns", false, 8);
    }
    std::vector<uint32_t> sources = chems, list;
    sources.insert(sources.end(), cauldrons.begin(), cauldrons.end());
    for (size_t k = 0; k < sources.size(); ++k) {
        list.push_back(sources[k]);
        if (k < ovens.size()) list.push_back(ovens[k]);
    }
    for (size_t k = sources.size(); k < ovens.size(); ++k) list.push_back(ovens[k]);
    list.insert(list.end(), mixers.begin(), mixers.end());
    Spread(j, chemists, list, "Stations", true, 4);
    std::vector<uint32_t> packing = packers;
    packing.insert(packing.end(), presses.begin(), presses.end());
    int q = Spread(j, handlers, packing, "Stations", false, 4);
    Spread(j, cleaners, bins, "Bins", false, 6);
    uint32_t packFrom = FirstPin(j, {rPackShelf});
    if (A.routes && q > 0 && packFrom) {
        std::vector<Object*> only;
        for (const char* id : {"baggie", "jar"})
            if (Object* d = Def(id)) only.push_back(d);
        for (size_t k = 0; k < packers.size(); ++k) {
            size_t who = k / (size_t)q;
            if (who >= handlers.size()) break;
            uint32_t h = handlers[who], st = packers[k];
            j.ops.push_back([h, packFrom, st, only](Tally&) { AddRoute(il2::Pinned(h), il2::Pinned(packFrom), il2::Pinned(st), 0, only); });
        }
    }
    uint32_t mixFrom = FirstPin(j, {rMixShelf});
    if (A.routes && mixFrom && !handlers.empty())
        for (size_t k = 0; k < mixers.size(); ++k) {
            uint32_t h = handlers[k % handlers.size()], st = mixers[k];
            j.ops.push_back([h, mixFrom, st](Tally&) { AddRoute(il2::Pinned(h), il2::Pinned(mixFrom), il2::Pinned(st), -1, {}); });
        }
    uint32_t chemFrom = FirstPin(j, {rChemShelf});
    Object* gas = Def("gasoline");
    if (A.routes && chemFrom && gas && !handlers.empty())
        for (size_t k = 0; k < cauldrons.size(); ++k) {
            uint32_t h = handlers[k % handlers.size()], st = cauldrons[k];
            std::vector<Object*> only{gas};
            j.ops.push_back([h, chemFrom, st, only](Tally&) { AddRoute(il2::Pinned(h), il2::Pinned(chemFrom), il2::Pinned(st), 0, only); });
        }
}

bool NeedsConfig(const Job& j, int k) {
    for (const kit::Setting& s : j.plan.settings)
        if (s.item == k && (!s.seed.empty() || !s.adds.empty() || s.dest >= 0 || !s.recipe.empty())) return true;
    for (const kit::Hire& h : j.plan.workers) {
        if (h.type == 3) continue;
        for (int x : h.jobs)
            if (x == k) return true;
    }
    const Info* in = k >= 0 && (size_t)k < j.items.size() ? InfoOf(j.items[(size_t)k].id) : nullptr;
    return in && Is(in->prefab, R.chem);
}

void BuildLayoutOps(Job& j) {
    j.ops.clear();
    j.oi = 0;
    auto pinOf = [&j](int k) -> uint32_t {
        return k >= 0 && (size_t)k < j.items.size() && j.items[(size_t)k].state == 2 ? j.items[(size_t)k].pin : 0;
    };
    std::vector<int> acMode(j.items.size(), -1);
    std::vector<std::string> recipeOf(j.items.size());
    for (const kit::Setting& s : j.plan.settings) {
        if (s.item < 0 || (size_t)s.item >= j.items.size()) continue;
        if (s.mode >= 0) acMode[(size_t)s.item] = s.mode;
        if (!s.recipe.empty()) recipeOf[(size_t)s.item] = s.recipe;
        uint32_t ip = pinOf(s.item);
        if (!ip) continue;
        Object* seed = s.seed.empty() ? nullptr : Def(s.seed);
        if (seed)
            j.ops.push_back([ip, seed](Tally&) {
                Object* o = il2::Pinned(ip);
                SetItemField(o, Is(o, R.bed) ? "Spawn" : "Seed", seed);
            });
        for (size_t a = 0; a < s.adds.size() && a < 3; ++a) {
            Object* add = s.adds[a].empty() ? nullptr : Def(s.adds[a]);
            if (!add) continue;
            const char* field = a == 0 ? "Additive1" : a == 1 ? "Additive2" : "Additive3";
            j.ops.push_back([ip, add, field](Tally&) { SetItemField(il2::Pinned(ip), field, add); });
        }
        if (uint32_t dp = pinOf(s.dest)) Dest(j, ip, dp);
    }
    for (size_t k = 0; k < j.items.size(); ++k) {
        uint32_t ip = pinOf((int)k);
        Object* o = ip ? il2::Pinned(ip) : nullptr;
        if (!o) continue;
        if (Is(o, R.ac)) {
            int mode = acMode[k] >= 0 ? std::clamp(acMode[k], 0, 2) : NearBed(j, k) ? 1 : 2;
            j.ops.push_back([ip, mode](Tally&) { SetAcMode(il2::Pinned(ip), mode); });
        } else if (Is(o, R.chem)) {
            std::string title = recipeOf[k];
            j.ops.push_back([ip, title](Tally&) { SetRecipe(il2::Pinned(ip), title); });
        }
    }
    for (const Worker& w : j.workers) {
        if (!w.pin || w.slot < 0 || (size_t)w.slot >= j.plan.workers.size()) continue;
        const kit::Hire& h = j.plan.workers[(size_t)w.slot];
        uint32_t wp = w.pin;
        if (uint32_t hp = pinOf(h.home)) j.ops.push_back([wp, hp](Tally&) { SetObj(il2::Pinned(wp), "Home", il2::Pinned(hp)); });
        if (uint32_t sp = pinOf(h.supplies)) j.ops.push_back([wp, sp](Tally&) { SetObj(il2::Pinned(wp), "Supplies", il2::Pinned(sp)); });
        const char* field = w.type == 0 ? "Assigns" : w.type == 3 ? "Bins" : "Stations";
        for (int x : h.jobs)
            if (uint32_t ip = pinOf(x)) j.ops.push_back([wp, ip, field](Tally&) { AddAssign(il2::Pinned(wp), field, il2::Pinned(ip)); });
        for (const kit::Route& r : j.plan.routes) {
            if (r.worker != w.slot) continue;
            uint32_t a = pinOf(r.from), b = pinOf(r.to);
            if (!a || !b) continue;
            std::vector<Object*> only;
            for (const std::string& id : r.items)
                if (Object* d = Def(id)) only.push_back(d);
            int mode = r.mode;
            j.ops.push_back([wp, a, b, mode, only](Tally&) { AddRoute(il2::Pinned(wp), il2::Pinned(a), il2::Pinned(b), mode, only); });
        }
    }
}

void ShelfOps(Job& j, std::initializer_list<int> roles, const Stock& stock) {
    if (stock.empty()) return;
    for (uint32_t p : Pins(j, roles))
        j.ops.push_back([p, stock](Tally& t) {
            if (StockUp(StoreOf(il2::Pinned(p)), stock) > 0) ++t.shelves;
        });
}

void BuildFillOps(Job& j) {
    j.ops.clear();
    j.oi = 0;
    bool u = j.unlocked;
    Object* soil = PickDef(kSoils, u);
    Object* sub = Supply("mushroomsubstrate", u);
    Object* fert = Supply("fertilizer", u);
    std::string seedId = IdOf(j.seed);
    for (uint32_t p : Pins(j, {rPot, rTent}))
        j.ops.push_back([p, soil, seedId](Tally& t) {
            Object* o = il2::Pinned(p);
            if (FillGrow(o, soil, Live(o) && un::Ref(o, R.potPlant) != nullptr)) ++t.pots;
            if (PlantPot(o, seedId)) ++t.planted;
        });
    for (uint32_t b : Pins(j, {rShroom}))
        j.ops.push_back([b, sub](Tally& t) {
            Object* o = il2::Pinned(b);
            if (FillGrow(o, sub, Live(o) && un::Ref(o, R.bedColony) != nullptr)) ++t.beds;
            if (StartColony(o)) ++t.planted;
        });
    for (uint32_t s : Pins(j, {rChem, rCauldron, rMixer, rPacker, rSpawn}))
        j.ops.push_back([s, u](Tally& t) {
            if (FillStation(il2::Pinned(s), u) > 0) ++t.stations;
        });
    Stock farm, chem, pack, mix, small;
    if (j.kind == kShroom) {
        farm = {{sub, 3}, {Supply("grainbag", u), 2}, {Supply("sporesyringe", u), 2}};
    } else {
        farm = {{soil, 3}, {j.seed, 2}, {fert, 2}};
    }
    if (j.kind == kCoke) chem = {{Supply("gasoline", u), 3}};
    else chem = {{Supply("acid", u), 2}, {PickDef(kPseudo, u), 2}, {Supply("phosphorus", u), 2}};
    pack = {{Supply("baggie", u), 3}, {Supply("jar", u), 2}};
    for (const char* id : kMixers) {
        if (mix.size() >= 8) break;
        if (Object* d = Supply(id, u)) mix.push_back({d, 1});
    }
    small = {{soil, 1}, {j.seed, 1}, {Supply("baggie", u), 1}, {fert, 1}};
    ShelfOps(j, {rFarmShelf}, farm);
    ShelfOps(j, {rChemShelf}, chem);
    ShelfOps(j, {rPackShelf}, pack);
    ShelfOps(j, {rMixShelf}, mix);
    ShelfOps(j, {rSmallShelf}, small);
    std::vector<uint32_t> homes = Pins(j, {rHome});
    size_t k = 0;
    for (const Worker& w : j.workers) {
        if (!w.pin) continue;
        if (k >= homes.size()) break;
        uint32_t wp = w.pin, hp = homes[k++];
        j.ops.push_back([wp, hp](Tally& t) {
            Object* e = il2::Pinned(wp);
            if (Live(e) && Wage(HomeOf(il2::Pinned(hp)), un::Val<float>(e, R.empWage, 0.0f))) ++t.wages;
        });
    }
}

void BuildFeedOps(Job& j) {
    j.ops.clear();
    j.oi = 0;
    Object* fert = Supply("fertilizer", j.unlocked);
    if (!fert) return;
    std::vector<uint32_t> pots = j.mode == mBuild ? Pins(j, {rPot, rTent}) : j.feedPots;
    for (uint32_t p : pots)
        j.ops.push_back([p, fert](Tally& t) {
            if (Feed(il2::Pinned(p), fert)) ++t.fed;
        });
}

bool RunOps(Job& j, double now) {
    int budget = kHostOps;
    if (j.guest) {
        if (now - j.opsAt < kGuestOpGap) return j.oi >= j.ops.size();
        j.opsAt = now;
        budget = kGuestOps;
    }
    while (j.oi < j.ops.size() && budget-- > 0) {
        size_t k = j.oi++;
        j.ops[k](j.tally);
    }
    return j.oi >= j.ops.size();
}

void Remember(Job& j) {
    if (j.mode != mBuild) return;
    Record r;
    r.code = j.code;
    r.label = j.label;
    r.where = j.where;
    for (Planned& p : j.items) {
        if (p.state == 0) continue;
        if (p.guid.Zero() && p.pin) p.guid = GuidOf(il2::Pinned(p.pin), R.itemGuid);
        if (p.guid.Zero()) continue;
        r.items.push_back({p.guid, p.role == rLight ? 0 : p.role == rRack ? 1 : 2});
    }
    for (Worker& w : j.workers) {
        if (!w.ours) continue;
        if (w.guid.Zero() && w.pin) w.guid = GuidOf(il2::Pinned(w.pin), R.npcGuid);
        if (!w.guid.Zero()) r.workers.push_back(w.guid);
    }
    if (r.items.empty() && r.workers.empty()) return;
    r.serial = ++serials;
    history.push_back(std::move(r));
    if (history.size() > kHistory) history.erase(history.begin());
}

void UnpinAll(Job& j) {
    for (Planned& p : j.items)
        if (p.pin) {
            il2::Unpin(p.pin);
            p.pin = 0;
        }
    for (Worker& w : j.workers)
        if (w.pin) {
            il2::Unpin(w.pin);
            w.pin = 0;
        }
    for (uint32_t& h : j.grids)
        if (h) {
            il2::Unpin(h);
            h = 0;
        }
    for (uint32_t& h : j.pins)
        if (h) {
            il2::Unpin(h);
            h = 0;
        }
    if (j.prop) {
        il2::Unpin(j.prop);
        j.prop = 0;
    }
}

void Close(const std::string& text) {
    if (!job) return;
    Remember(*job);
    UnpinAll(*job);
    job.reset();
    if (!text.empty()) Note(text);
}

void Go(Job& j, Stage s, double now) {
    j.stage = s;
    j.stageAt = now;
}

std::string Count(int n, const char* one, const char* many) { return std::to_string(n) + " " + (n == 1 ? one : many); }

void FinishBuild() {
    Job& j = *job;
    int placed = 0;
    for (const Planned& p : j.items)
        if (p.state == 2) ++placed;
    std::string text = "Built " + j.label + " in " + j.where + ": " + Count(placed, "thing", "things");
    if (j.hired > 0) text += ", " + Count(j.hired, "worker", "workers") + " hired";
    if (j.skipped > 0) text += ", " + std::to_string(j.skipped) + " did not fit";
    if (j.locked > 0) text += ", " + std::to_string(j.locked) + " need a higher rank";
    if (j.failed > 0) text += ", " + std::to_string(j.failed) + " could not be placed";
    if (j.hireFailed > 0) text += ", " + Count(j.hireFailed, "worker", "workers") + " could not be hired";
    LOG("base: %s", text.c_str());
    Close(text);
}

std::string Parts(const Tally& t) {
    std::vector<std::string> parts;
    if (t.pots > 0) parts.push_back(Count(t.pots, "pot", "pots"));
    if (t.beds > 0) parts.push_back(Count(t.beds, "mushroom bed", "mushroom beds"));
    if (t.planted > 0) parts.push_back(std::to_string(t.planted) + " planted");
    if (t.stations > 0) parts.push_back(Count(t.stations, "station", "stations"));
    if (t.shelves > 0) parts.push_back(Count(t.shelves, "shelf", "shelves"));
    if (t.wages > 0) parts.push_back(Count(t.wages, "wage", "wages"));
    if (t.fed > 0) parts.push_back(std::to_string(t.fed) + " fertilized");
    std::string out;
    for (size_t i = 0; i < parts.size(); ++i) out += (i ? ", " : "") + parts[i];
    return out;
}

void FinishFill() {
    Job& j = *job;
    std::string parts = Parts(j.tally);
    std::string text = parts.empty() ? "Everything in " + j.where + " is already full" : "Filled " + j.where + ": " + parts;
    LOG("base: %s", text.c_str());
    Close(text);
}

void Forget(int serial) {
    history.erase(std::remove_if(history.begin(), history.end(), [serial](const Record& r) { return r.serial == serial; }),
                  history.end());
}

void FinishUndo() {
    Job& j = *job;
    Forget(j.undoOf);
    std::string text = "Removed " + Count(j.tally.removed, "thing", "things");
    if (j.tally.fired > 0) text += " and fired " + Count(j.tally.fired, "worker", "workers");
    text += " in " + j.where;
    if (j.tally.kept > 0) text += ", kept " + Count(j.tally.kept, "rack that holds your own light", "racks that hold your own lights");
    LOG("base: %s", text.c_str());
    Close(text);
}

bool ReadyNow(Object* o) {
    return Live(o) && un::CallBool(R.isSpawned, o, {}, false) && (!R.initialized || un::CallBool(R.initialized, o, {}, false));
}

void Refresh(Job& j, double now) {
    for (Planned& p : j.items) {
        if (p.state != 1) continue;
        Object* o = il2::Pinned(p.pin);
        if (!Live(o)) {
            p.state = 3;
            ++j.failed;
            continue;
        }
        if (p.guid.Zero()) p.guid = GuidOf(o, R.itemGuid);
        if (ReadyNow(o)) {
            p.state = 2;
            p.ready = now;
        } else if (now - p.placed > kItemWait) {
            p.state = 3;
            ++j.failed;
        }
    }
}

void PlaceGrid(Job& j, Planned& p, Object* mgr, double now) {
    const Map& m = j.maps[(size_t)p.map];
    const Info* in = InfoOf(p.id);
    Object* inst = in ? Instance(in->def, 1) : nullptr;
    Object* guid = il2::NewString("");
    if (!inst || !guid || !un::Alive(m.grid)) {
        p.state = 3;
        ++j.failed;
        return;
    }
    float origin[2] = {(float)p.ox, (float)p.oy};
    int rot = p.rot;
    bool ok = false;
    Object* made = un::Call(R.createGrid, mgr, {inst, m.grid, origin, &rot, guid, nullptr}, &ok);
    if (!ok || !made) {
        p.state = 3;
        ++j.failed;
        return;
    }
    p.pin = il2::Pin(made);
    p.guid = GuidOf(made, R.itemGuid);
    p.state = 1;
    p.placed = now;
}

void PlaceLight(Job& j, Planned& p, Planned& rack, Object* mgr, double now) {
    static const int kMatch[4][3] = {{0, 0, 2}, {1, 0, 3}, {0, 1, 1}, {1, 1, 0}};
    auto fail = [&j, &p] {
        p.state = 3;
        ++j.failed;
    };
    Object* r = il2::Pinned(rack.pin);
    const Info* in = InfoOf(p.id);
    Object* no = Live(r) && R.netObject ? un::Call(R.netObject, r) : nullptr;
    std::vector<Object*> tiles = Live(r) ? il2::ListItems(un::Ref(r, R.procTiles)) : std::vector<Object*>();
    if (!in || !no || tiles.size() < 4 || !R.pairList || !R.pairCtor || !R.pairAdd) return fail();
    for (const auto& mm : kMatch)
        if (!tiles[(size_t)mm[2]] || il2::ListCount(un::Ref(tiles[(size_t)mm[2]], R.procOcc)) > 0) return fail();
    Object* list = il2::New(R.pairList);
    bool ok = false;
    if (list) un::Call(R.pairCtor, list, {}, &ok);
    if (!ok) return fail();
    struct Pair {
        Object* coord;
        Object* parent;
        int index;
        int pad;
    };
    for (const auto& mm : kMatch) {
        Pair pr{NewCoord(mm[0], mm[1]), no, mm[2], 0};
        ok = false;
        if (pr.coord) un::Call(R.pairAdd, list, {&pr}, &ok);
        if (!ok) return fail();
    }
    Object* inst = Instance(in->def, 1);
    Object* guid = il2::NewString("");
    int rot = 0;
    ok = false;
    Object* made = inst && guid ? un::Call(R.createProc, mgr, {inst, &rot, list, guid}, &ok) : nullptr;
    if (!ok || !made) return fail();
    p.pin = il2::Pin(made);
    p.guid = GuidOf(made, R.itemGuid);
    p.state = 1;
    p.placed = now;
}

void Setup(Job& j, const Ctx& c) {
    j.order.clear();
    for (size_t i = 0; i < j.maps.size(); ++i) j.order.push_back((int)i);
    std::stable_sort(j.order.begin(), j.order.end(), [&j](int a, int b) { return j.maps[(size_t)a].free > j.maps[(size_t)b].free; });
    Object* prop = il2::Pinned(j.prop);
    int area = 0;
    for (const Map& m : j.maps) area += m.free;
    int cap = Capacity(prop), staff = Staff(prop);
    int freeCap = j.hire ? std::max(0, cap - staff) : 0;
    if (j.kind == kAuto) {
        if (j.business) j.kind = kStorage;
        else if (area < 70) j.kind = kStarter;
        else if (freeCap <= 0) j.kind = area < 150 ? kStarter : kWeed;
        else j.kind = freeCap >= 5 ? kMixed : kWeed;
    }
    j.label = kKindSpecs[j.kind].label;
    if (j.kind != kHomes && j.kind != kLounge && j.kind != kStorage) SetMix(j, freeCap);
    j.noWorkers = j.bot + j.chem + j.hand + j.clean == 0;
    for (int k = 0; k < j.bot; ++k) j.hires.push_back(0);
    for (int k = 0; k < j.chem; ++k) j.hires.push_back(2);
    for (int k = 0; k < j.hand; ++k) j.hires.push_back(1);
    for (int k = 0; k < j.clean; ++k) j.hires.push_back(3);
    j.maxPots = MaxPots();
    for (int r = 0; r < rCount; ++r) j.pick[r] = Pick(r, j.unlocked);
    j.grow = A.lights && !j.pick[rPot].empty() && !j.pick[rRack].empty() && !j.pick[rLight].empty();
    j.seed = j.kind == kCoke ? Supply("cocaseed", j.unlocked) : PickDef(kWeedSeeds, j.unlocked);
    int homes = 0;
    if (j.kind == kHomes) {
        for (Object* e : EmployeesOf(prop)) {
            if (Live(CallV(e, "GetHome"))) continue;
            Worker w;
            w.type = un::Val<int>(e, R.empType, 0);
            w.pin = il2::Pin(e);
            w.guid = GuidOf(e, R.npcGuid);
            w.ours = false;
            j.workers.push_back(w);
        }
        homes = (int)j.workers.size() + std::max(0, cap - staff);
    }
    PlanWants(j, homes);
    Note("Planning " + j.label + " in " + j.where);
    Go(j, sPlan, c.now);
}

void SetupLayout(Job& j, const Ctx& c);

enum Bits : unsigned char { bFloor = 1, bRack = 2, bOther = 4 };

unsigned char KindBit(const Info& in) { return in.floor ? bFloor : in.rack ? bRack : bOther; }

bool Shares(unsigned char mine, unsigned char there) { return (there & mine) == 0; }

bool ResOk(Map& m, const Shape& s, int ox, int oy, unsigned char bit) {
    if (m.res.size() != m.cells.size()) m.res.assign(m.cells.size(), 0);
    for (const Off& o : s.foot) {
        Cell* c = m.Get(ox + o.dx, oy + o.dy);
        if (!c || !Shares(bit, m.res[(size_t)(c - m.cells.data())])) return false;
    }
    return true;
}

void Reserve(Map& m, const Shape& s, int ox, int oy, unsigned char bit) {
    if (m.res.size() != m.cells.size()) m.res.assign(m.cells.size(), 0);
    for (const Off& o : s.foot)
        if (Cell* c = m.Get(ox + o.dx, oy + o.dy)) m.res[(size_t)(c - m.cells.data())] |= bit;
}

int Turned(int rot) { return ((rot % 360) + 360) % 360 / 90 * 90; }

void SetupLayout(Job& j, const Ctx& c) {
    std::vector<int> mapOf(j.grids.size(), -1);
    for (size_t g = 0; g < j.grids.size(); ++g) {
        Object* go = j.grids[g] ? il2::Pinned(j.grids[g]) : nullptr;
        for (size_t m = 0; go && m < j.maps.size(); ++m)
            if (j.maps[m].grid == go) mapOf[g] = (int)m;
    }
    for (const kit::Spot& s : j.plan.items) {
        Planned p;
        p.id = s.id;
        p.ox = s.x;
        p.oy = s.y;
        p.rot = Turned(s.rot);
        const Info* in = InfoOf(s.id);
        if (s.on >= 0) {
            p.role = rLight;
            p.pair = s.on;
            if (!in || !in->proc || !A.lights) p.state = 4;
        } else {
            p.role = in && in->rack ? rRack : rOther;
            p.map = s.grid >= 0 && (size_t)s.grid < mapOf.size() ? mapOf[(size_t)s.grid] : -1;
            if (!in || in->proc || p.map < 0) {
                p.state = 4;
            } else {
                Map& m = j.maps[(size_t)p.map];
                const Shape& sh = ShapeOf(in->fx, in->fy, p.rot, 0);
                unsigned char bit = KindBit(*in);
                if (ResOk(m, sh, p.ox, p.oy, bit) && GameOk(m, *in, sh, p.ox, p.oy)) Reserve(m, sh, p.ox, p.oy, bit);
                else p.state = 4;
            }
        }
        j.items.push_back(p);
    }
    std::vector<bool> lit(j.items.size(), false);
    for (Planned& p : j.items) {
        if (p.role != rLight || p.state != 0) continue;
        bool ok = p.pair >= 0 && (size_t)p.pair < j.items.size() && j.items[(size_t)p.pair].role == rRack &&
                  j.items[(size_t)p.pair].state == 0 && !lit[(size_t)p.pair];
        if (ok) {
            lit[(size_t)p.pair] = true;
            p.map = j.items[(size_t)p.pair].map;
        } else {
            p.state = 4;
        }
    }
    bool any = false;
    for (const Planned& p : j.items) {
        if (p.state == 4) ++j.skipped;
        if (p.state == 0) any = true;
    }
    if (j.hire) {
        auto fresh = [&j](int k) { return k >= 0 && (size_t)k < j.items.size() && j.items[(size_t)k].state == 0; };
        for (size_t wi = 0; wi < j.plan.workers.size(); ++wi) {
            const kit::Hire& h = j.plan.workers[wi];
            bool useful = fresh(h.home) || fresh(h.supplies);
            for (int x : h.jobs) useful = useful || fresh(x);
            if (!useful) continue;
            j.hires.push_back(std::clamp(h.type, 0, 3));
            j.hireSlot.push_back((int)wi);
        }
    }
    j.noWorkers = j.hires.empty();
    if (!any && j.hires.empty()) {
        Close("Nothing from " + j.label + " fits in " + j.where + " right now. Clear the spots first");
        return;
    }
    Note("Building " + j.label + " in " + j.where);
    Go(j, sPlace, c.now);
}

void StepMaps(Job& j, const Ctx& c) {
    Clock::time_point t0 = Clock::now();
    while (j.gi < j.grids.size()) {
        uint32_t h = j.grids[j.gi++];
        Object* g = h ? il2::Pinned(h) : nullptr;
        if (un::Alive(g)) BuildMap(j, g);
        if (Seconds(t0) > kBudget) return;
    }
    if (j.maps.empty()) {
        Close("There is no free room to build in " + j.where);
        return;
    }
    if (j.layout) SetupLayout(j, c);
    else Setup(j, c);
}

void StepPlan(Job& j, const Ctx& c) {
    Clock::time_point t0 = Clock::now();
    while (j.wi < j.wants.size()) {
        if (Seconds(t0) > kBudget) return;
        Want& w = j.wants[j.wi];
        if (!w.started) {
            w.started = true;
            w.left = w.upTo ? std::max(0, w.n - j.count[w.role]) : w.n;
        }
        if (w.left <= 0 || (w.optional && j.full)) {
            ++j.wi;
            continue;
        }
        Planning got = PlanOne(j, w.role, t0);
        if (got == pLater) return;
        if (got == pPlaced) {
            --w.left;
            continue;
        }
        if (w.optional) {
            if (got == pNoRoom && w.role != rAc && !(w.role == rShroom && j.cool && j.count[rCool] > 0)) j.full = true;
            ++j.wi;
            continue;
        }
        if (got == pLocked) {
            j.locked += w.left;
            w.left = 0;
        } else {
            ++j.skipped;
            --w.left;
        }
    }
    bool any = false;
    for (const Planned& p : j.items)
        if (p.role != rLight) any = true;
    if (!any) {
        Close("Nothing fits in " + j.where + ". Make some room and try again");
        return;
    }
    LOG("base: planned %d items for %s", (int)j.items.size(), j.label.c_str());
    Go(j, sPlace, c.now);
}

int Open(const Job& j, double now, bool lights) {
    int n = 0;
    for (const Planned& p : j.items) {
        if ((p.role == rLight) != lights) continue;
        if (p.state == 1 || (j.guest && p.state == 2 && now - p.placed < kGuestFresh)) ++n;
    }
    return n;
}

bool Paced(const Job& j, double now, int open) { return j.guest && (open >= kGuestOpen || now - j.lastPut < kGuestGap); }

void StepPlace(Job& j, const Ctx& c) {
    Object* mgr = Singleton(R.buildMgr);
    if (!mgr) {
        if (c.now - j.stageAt > kMgrWait) Close("The game's builder was not ready, nothing was built");
        return;
    }
    Refresh(j, c.now);
    int open = Open(j, c.now, false);
    int batch = j.guest ? kGuestBatch : kHostBatch;
    while (j.pi < j.items.size() && batch > 0) {
        Planned& p = j.items[j.pi];
        if (p.role == rLight || p.state != 0) {
            ++j.pi;
            continue;
        }
        if (Paced(j, c.now, open)) break;
        PlaceGrid(j, p, mgr, c.now);
        j.lastPut = c.now;
        ++j.pi;
        --batch;
        if (p.state == 1) ++open;
    }
    if (j.pi >= j.items.size() && Open(j, c.now, false) == 0) Go(j, sLights, c.now);
}

void StepLights(Job& j, const Ctx& c) {
    Refresh(j, c.now);
    Object* mgr = Singleton(R.buildMgr);
    int open = Open(j, c.now, true);
    int batch = j.guest ? kGuestBatch : kHostBatch;
    bool waiting = open > 0;
    for (Planned& p : j.items) {
        if (p.role != rLight || p.state != 0) continue;
        if (p.pair < 0 || (size_t)p.pair >= j.items.size()) {
            p.state = 3;
            ++j.failed;
            continue;
        }
        Planned& rack = j.items[(size_t)p.pair];
        if (rack.state >= 3) {
            p.state = 3;
            ++j.failed;
            continue;
        }
        waiting = true;
        if (rack.state != 2 || !mgr || batch <= 0) continue;
        if (j.guest && (c.now - rack.ready < kLightDelay || Paced(j, c.now, open))) continue;
        PlaceLight(j, p, rack, mgr, c.now);
        j.lastPut = c.now;
        --batch;
        if (p.state == 1) ++open;
    }
    if (waiting && c.now - j.stageAt <= kLightWait) return;
    for (Planned& p : j.items)
        if (p.role == rLight && (p.state == 0 || p.state == 1)) {
            p.state = 3;
            ++j.failed;
        }
    Go(j, j.hires.empty() ? sSettle : sHire, c.now);
}

void StepHire(Job& j, const Ctx& c) {
    Object* prop = il2::Pinned(j.prop);
    if (j.hiring) {
        Object* fresh = nullptr;
        int want = j.hires[j.hq - 1];
        for (Object* e : il2::ListItems(un::Ref(prop, R.pEmployees))) {
            if (!Live(e) || j.before.count(e)) continue;
            if (R.empType && un::Val<int>(e, R.empType, want) != want) {
                j.before.insert(e);
                continue;
            }
            fresh = e;
            break;
        }
        if (fresh) {
            Worker w;
            w.type = want;
            w.slot = j.hq - 1 < j.hireSlot.size() ? j.hireSlot[j.hq - 1] : (int)j.hq - 1;
            w.pin = il2::Pin(fresh);
            w.guid = GuidOf(fresh, R.npcGuid);
            j.workers.push_back(w);
            j.hiring = false;
            ++j.hired;
        } else if (c.now - j.hireAt > kHireWait) {
            j.hiring = false;
            ++j.hireFailed;
        }
        return;
    }
    Object* mgr = Singleton(R.empMgr);
    if (j.hq >= j.hires.size() || !mgr || Staff(prop) >= Capacity(prop)) {
        if (j.hq < j.hires.size()) j.hireFailed += (int)(j.hires.size() - j.hq);
        j.hq = j.hires.size();
        Go(j, sSettle, c.now);
        return;
    }
    int type = j.hires[j.hq++];
    j.before.clear();
    for (Object* e : il2::ListItems(un::Ref(prop, R.pEmployees))) j.before.insert(e);
    bool ok = false;
    un::Call(R.newEmployee, mgr, {prop, &type}, &ok);
    if (!ok) {
        ++j.hireFailed;
        return;
    }
    j.hiring = true;
    j.hireAt = c.now;
}

bool Configurable(int role) {
    switch (role) {
    case rPot:
    case rTent:
    case rShroom:
    case rSpawn:
    case rChem:
    case rOven:
    case rCauldron:
    case rMixer:
    case rPacker:
    case rPress:
    case rDryer:
        return true;
    default:
        return false;
    }
}

void StepSettle(Job& j, const Ctx& c) {
    bool ready = true;
    for (Worker& w : j.workers) {
        Object* e = il2::Pinned(w.pin);
        if (!Live(e)) continue;
        if (w.guid.Zero()) w.guid = GuidOf(e, R.npcGuid);
        if (!Config(e) || (w.ours && w.guid.Zero())) ready = false;
    }
    for (size_t k = 0; k < j.items.size(); ++k) {
        const Planned& p = j.items[k];
        if (p.state != 2) continue;
        bool needs = j.layout ? NeedsConfig(j, (int)k) : Configurable(p.role);
        Object* o = il2::Pinned(p.pin);
        if (needs && j.layout && !Virt(o, "get_Configuration", 0)) needs = false;
        if (needs && !Config(o)) ready = false;
    }
    if (!ready && c.now - j.stageAt < kSettleWait) return;
    j.ops.clear();
    j.oi = 0;
    if (A.config) {
        if (j.layout) BuildLayoutOps(j);
        else BuildConfigOps(j);
    }
    Go(j, sConfig, c.now);
}

void StepFeed(Job& j, const Ctx& c) {
    if (!j.fed) {
        if (c.now - j.stageAt < kFeedDelay) return;
        BuildFeedOps(j);
        j.fed = true;
    }
    if (!RunOps(j, c.now)) return;
    if (j.mode == mFill) FinishFill();
    else FinishBuild();
}

void Step(const Ctx& c) {
    Job& j = *job;
    if (!Live(il2::Pinned(j.prop))) {
        Close("The property is gone, the base setup stopped");
        return;
    }
    switch (j.stage) {
    case sMaps:
        StepMaps(j, c);
        break;
    case sPlan:
        StepPlan(j, c);
        break;
    case sPlace:
        StepPlace(j, c);
        break;
    case sLights:
        StepLights(j, c);
        break;
    case sHire:
        StepHire(j, c);
        break;
    case sSettle:
        StepSettle(j, c);
        break;
    case sConfig:
        if (!RunOps(j, c.now)) break;
        if (j.layout) {
            if (j.supplies && A.fill) fillNext = j.code;
            FinishBuild();
        } else if (j.supplies && A.fill) {
            BuildFillOps(j);
            Go(j, sFill, c.now);
        } else {
            FinishBuild();
        }
        break;
    case sFill:
        if (RunOps(j, c.now)) Go(j, sFeed, c.now);
        break;
    case sFeed:
        StepFeed(j, c);
        break;
    case sRun:
        if (!RunOps(j, c.now)) break;
        if (j.mode == mFill) Go(j, sFeed, c.now);
        else FinishUndo();
        break;
    }
}

void StartBuild(int kind, const Ctx& c) {
    if (job) {
        Note(kBusy);
        return;
    }
    Object* prop = CurrentProperty(c.player);
    std::string why = Unusable(prop);
    if (!why.empty()) {
        Note(why);
        return;
    }
    auto j = std::make_unique<Job>();
    j->mode = mBuild;
    j->kind = kind;
    j->prop = il2::Pin(prop);
    j->code = CodeOf(prop);
    j->where = NameOf(prop);
    j->guest = c.session == core::Session::Client;
    j->hire = A.hire && c.s.On("base_hire");
    j->supplies = c.s.On("base_supplies");
    j->unlocked = c.s.On("base_unlocked");
    j->business = Is(prop, R.business);
    j->label = kKindSpecs[kind].label;
    for (Object* g : il2::ListItems(un::Ref(prop, R.pGrids)))
        if (un::Alive(g)) j->grids.push_back(il2::Pin(g));
    Anchors(*j, prop, c.player);
    Go(*j, sMaps, c.now);
    job = std::move(j);
}

void StartFill(int, const Ctx& c) {
    if (job) {
        Note(kBusy);
        return;
    }
    Object* prop = CurrentProperty(c.player);
    if (!prop || !Owned(prop)) {
        Note("Stand inside a property you own first");
        return;
    }
    auto j = std::make_unique<Job>();
    j->mode = mFill;
    j->prop = il2::Pin(prop);
    j->code = CodeOf(prop);
    j->where = NameOf(prop);
    j->guest = c.session == core::Session::Client;
    j->unlocked = c.s.On("base_unlocked");
    bool u = j->unlocked;
    Object* soil = PickDef(kSoils, u);
    Object* sub = Supply("mushroomsubstrate", u);
    Object* best = PickDef(kWeedSeeds, u);
    Object* fert = Supply("fertilizer", u);
    Job& jb = *j;
    auto pin = [&jb](Object* o) {
        uint32_t h = il2::Pin(o);
        jb.pins.push_back(h);
        return h;
    };
    for (Object* it : il2::ListItems(un::Ref(prop, R.pItems))) {
        if (!Live(it)) continue;
        if (Is(it, R.pot)) {
            Object* chosen = SeedOf(it);
            std::string seedId = IdOf(chosen ? chosen : best);
            uint32_t h = pin(it);
            jb.feedPots.push_back(h);
            jb.ops.push_back([h, soil, seedId](Tally& t) {
                Object* o = il2::Pinned(h);
                if (FillGrow(o, soil, Live(o) && un::Ref(o, R.potPlant) != nullptr)) ++t.pots;
                if (PlantPot(o, seedId)) ++t.planted;
            });
        } else if (Is(it, R.bed)) {
            uint32_t h = pin(it);
            jb.ops.push_back([h, sub](Tally& t) {
                Object* o = il2::Pinned(h);
                if (FillGrow(o, sub, Live(o) && un::Ref(o, R.bedColony) != nullptr)) ++t.beds;
                if (StartColony(o)) ++t.planted;
            });
        } else if (Is(it, R.chem) || Is(it, R.cauldron) || Is(it, R.mixer) || Is(it, R.packer) || Is(it, R.spawnSt)) {
            uint32_t h = pin(it);
            jb.ops.push_back([h, u](Tally& t) {
                if (FillStation(il2::Pinned(h), u) > 0) ++t.stations;
            });
        }
    }
    std::vector<Object*> shelves;
    for (Object* e : EmployeesOf(prop)) {
        if (Is(e, R.botanist)) {
            Object* sf = FieldObj(e, "Supplies");
            Object* shelf = sf ? un::Ref(sf, R.objSelected) : nullptr;
            if (Live(shelf) && Is(shelf, R.placeable) && std::find(shelves.begin(), shelves.end(), shelf) == shelves.end()) {
                shelves.push_back(shelf);
                Object* af = FieldObj(e, "Assigns");
                bool pots = false, beds = false, spawn = false;
                std::vector<Object*> seeds;
                for (Object* a : il2::ListItems(af ? un::Ref(af, R.listSelected) : nullptr)) {
                    if (!Live(a)) continue;
                    if (Is(a, R.pot)) {
                        pots = true;
                        Object* s = SeedOf(a);
                        if (s && seeds.size() < 3 && std::find(seeds.begin(), seeds.end(), s) == seeds.end()) seeds.push_back(s);
                    } else if (Is(a, R.bed)) {
                        beds = true;
                    } else if (Is(a, R.spawnSt)) {
                        spawn = true;
                    }
                }
                Stock st;
                if (pots) {
                    st.push_back({soil, 2});
                    if (seeds.empty() && best) seeds.push_back(best);
                    for (Object* s : seeds) st.push_back({s, 1});
                    st.push_back({fert, 1});
                }
                if (beds) st.push_back({sub, 2});
                if (spawn) {
                    st.push_back({Supply("grainbag", u), 1});
                    st.push_back({Supply("sporesyringe", u), 1});
                }
                if (!st.empty()) {
                    uint32_t h = pin(shelf);
                    jb.ops.push_back([h, st](Tally& t) {
                        if (StockUp(StoreOf(il2::Pinned(h)), st) > 0) ++t.shelves;
                    });
                }
            }
        }
        Object* home = CallV(e, "GetHome");
        if (Live(home)) {
            uint32_t he = pin(e), hh = pin(home);
            jb.ops.push_back([he, hh](Tally& t) {
                Object* emp = il2::Pinned(he);
                if (Live(emp) && Wage(il2::Pinned(hh), un::Val<float>(emp, R.empWage, 0.0f))) ++t.wages;
            });
        }
    }
    Go(jb, sRun, c.now);
    Note("Filling " + jb.where);
    job = std::move(j);
}

bool Holds(Object* rack, const std::vector<Guid>& ours, std::vector<Guid>& gone, int& removed) {
    bool held = false;
    for (Object* tile : il2::ListItems(un::Ref(rack, R.procTiles))) {
        if (!tile) continue;
        for (Object* o : il2::ListItems(un::Ref(tile, R.procOcc))) {
            if (!Live(o)) continue;
            Guid g = GuidOf(o, R.itemGuid);
            if (HasGuid(gone, g)) continue;
            bool ok = false;
            if (HasGuid(ours, g)) un::Call(R.destroy, o, {}, &ok);
            if (ok) {
                ++removed;
                gone.push_back(g);
            } else {
                held = true;
            }
        }
    }
    return held;
}

void StartUndo(int, const Ctx& c) {
    if (job) {
        Note(kBusy);
        return;
    }
    if (history.empty()) {
        Note("Nothing to undo");
        return;
    }
    Record rec = history.back();
    Object* prop = FindProperty(rec.code);
    if (!prop) {
        Note("The property of the last build was not found");
        return;
    }
    auto j = std::make_unique<Job>();
    j->mode = mUndo;
    j->undoOf = rec.serial;
    j->prop = il2::Pin(prop);
    j->code = rec.code;
    j->where = rec.where;
    j->label = rec.label;
    j->guest = c.session == core::Session::Client;
    Job& jb = *j;
    for (Object* e : il2::ListItems(un::Ref(prop, R.pEmployees))) {
        if (!Live(e) || un::Val<bool>(e, R.empFired, false) || !HasGuid(rec.workers, GuidOf(e, R.npcGuid))) continue;
        uint32_t h = il2::Pin(e);
        jb.pins.push_back(h);
        jb.ops.push_back([h](Tally& t) {
            Object* o = il2::Pinned(h);
            bool ok = false;
            if (Live(o) && !un::Val<bool>(o, R.empFired, false)) un::Call(R.sendFire, o, {}, &ok);
            if (ok) ++t.fired;
        });
    }
    auto lights = std::make_shared<std::vector<Guid>>();
    auto gone = std::make_shared<std::vector<Guid>>();
    for (const auto& ri : rec.items)
        if (ri.second == 0) lights->push_back(ri.first);
    std::vector<Object*> items = il2::ListItems(un::Ref(prop, R.pItems));
    for (int order = 0; order < 3; ++order)
        for (Object* it : items) {
            if (!Live(it)) continue;
            Guid g = GuidOf(it, R.itemGuid);
            bool mine = false;
            for (const auto& ri : rec.items)
                if (ri.second == order && ri.first.Same(g)) mine = true;
            if (!mine) continue;
            uint32_t h = il2::Pin(it);
            jb.pins.push_back(h);
            jb.ops.push_back([h, g, order, lights, gone](Tally& t) {
                Object* o = il2::Pinned(h);
                if (!Live(o) || HasGuid(*gone, g)) return;
                if (order == 1 && Holds(o, *lights, *gone, t.removed)) {
                    ++t.kept;
                    return;
                }
                bool ok = false;
                un::Call(R.destroy, o, {}, &ok);
                if (!ok) return;
                ++t.removed;
                gone->push_back(g);
            });
        }
    if (jb.ops.empty()) {
        UnpinAll(jb);
        Forget(rec.serial);
        Note("Nothing from the last build is left in " + rec.where);
        return;
    }
    Go(jb, sRun, c.now);
    Note("Undoing " + rec.label + " in " + rec.where);
    job = std::move(j);
}

void CheckProperty(Object* p, const std::string& code, const Ctx& c) {
    int grow = 0, stations = 0, wages = 0, homeless = 0;
    for (Object* it : il2::ListItems(un::Ref(p, R.pItems))) {
        if (!Live(it)) continue;
        if (Is(it, R.pot)) {
            if (!un::Ref(it, R.potPlant) && Staffed(it, "AssignedBotanist") && un::CallFloat(R.soilNorm, it, {}, 1.0f) < 0.02f) ++grow;
        } else if (Is(it, R.bed)) {
            if (!un::Ref(it, R.bedColony) && Staffed(it, "AssignedBotanist") && un::CallFloat(R.soilNorm, it, {}, 1.0f) < 0.02f) ++grow;
        } else if (Is(it, R.chem)) {
            if (Staffed(it, "AssignedChemist") && AllEmpty(SlotsOf(un::Ref(it, R.chemSlots)))) ++stations;
        } else if (Is(it, R.cauldron)) {
            if (Staffed(it, "AssignedChemist") && AllEmpty(SlotsOf(un::Ref(it, R.cauldronSlots)))) ++stations;
        } else if (Is(it, R.packer)) {
            Object* s = un::Ref(it, R.packSlot);
            if (s && Staffed(it, "AssignedPackager") && SlotQty(s) == 0) ++stations;
        } else if (Is(it, R.spawnSt)) {
            if (Staffed(it, "AssignedBotanist") && (SlotQty(un::Ref(it, R.grainSlot)) == 0 || SlotQty(un::Ref(it, R.syringeSlot)) == 0))
                ++stations;
        }
    }
    for (Object* e : EmployeesOf(p)) {
        Object* home = CallV(e, "GetHome");
        if (!Live(home)) {
            ++homeless;
            continue;
        }
        float wage = un::Val<float>(e, R.empWage, 0.0f);
        if (!c.s.On("workers_247") && wage > 0 && un::CallFloat(R.cashSum, home, {}, 0.0f) < wage) ++wages;
    }
    int total = grow + stations + wages + homeless;
    Alert& a = alerts[code];
    bool worse = total > a.last;
    a.last = total;
    if (total == 0 || (!worse && c.now - a.said < kAlertRepeat)) return;
    a.said = c.now;
    std::vector<std::string> parts;
    if (grow > 0) parts.push_back(Count(grow, "empty pot or bed", "empty pots and beds"));
    if (stations > 0) parts.push_back(Count(stations, "station without supplies", "stations without supplies"));
    if (wages > 0) parts.push_back(Count(wages, "worker without wages", "workers without wages"));
    if (homeless > 0) parts.push_back(Count(homeless, "worker without a home", "workers without a home"));
    std::string text = NameOf(p) + " needs a refill: ";
    for (size_t i = 0; i < parts.size(); ++i) text += (i ? ", " : "") + parts[i];
    Note(text + ". Use Fill everything there");
}

void Alerts(const Ctx& c) {
    if (c.now < alertAt) return;
    alertAt = c.now + kAlertEvery;
    std::vector<Object*> props = il2::ListItems(un::Static(R.pOwned));
    for (size_t tries = 0; tries < props.size(); ++tries) {
        Object* p = props[alertNext++ % props.size()];
        if (!un::Alive(p)) continue;
        std::string code = CodeOf(p);
        bool ours = false;
        for (const Record& r : history)
            if (r.code == code) ours = true;
        if (!ours && Staff(p) == 0) continue;
        CheckProperty(p, code, c);
        return;
    }
}

bool Supported(const std::string& id) {
    if (id.rfind("base_", 0) != 0) return false;
    if (id == "base_fill" || id == "base_alerts") return A.fill;
    if (id == "base_undo") return A.undo;
    if (id == "base_hire") return A.build && A.hire;
    if (id == "base_supplies") return A.build && A.fill;
    return A.build;
}

bool Resolve(std::string& err) {
    const char* a = "Assembly-CSharp";
    R.property = un::C(a, "ScheduleOne.Property", "Property");
    R.rv = un::C(a, "ScheduleOne.Property", "RV");
    R.manor = un::C(a, "ScheduleOne.Property", "Manor");
    R.business = un::C(a, "ScheduleOne.Property", "Business");
    R.player = un::C(a, "ScheduleOne.PlayerScripts", "Player");
    R.grid = un::C(a, "ScheduleOne.Tiles", "Grid");
    R.tile = un::C(a, "ScheduleOne.Tiles", "Tile");
    R.coord = un::C(a, "ScheduleOne.Tiles", "Coordinate");
    R.footTile = un::C(a, "ScheduleOne.Tiles", "FootprintTile");
    R.procTile = un::C(a, "ScheduleOne.Tiles", "ProceduralTile");
    R.buildable = un::C(a, "ScheduleOne.EntityFramework", "BuildableItem");
    R.gridItem = un::C(a, "ScheduleOne.EntityFramework", "GridItem");
    R.floorItem = un::C(a, "ScheduleOne.EntityFramework", "FloorItem");
    R.procItem = un::C(a, "ScheduleOne.EntityFramework", "ProceduralGridItem");
    R.netBeh = un::C("FishNet.Runtime", "FishNet.Object", "NetworkBehaviour");
    R.buildMgr = un::C(a, "ScheduleOne.Building", "BuildManager");
    R.registry = un::C(a, "ScheduleOne", "Registry");
    R.itemDef = un::C(a, "ScheduleOne.ItemFramework", "ItemDefinition");
    R.buildDef = un::C(a, "ScheduleOne.ItemFramework", "BuildableItemDefinition");
    R.soilDef = un::C(a, "ScheduleOne.ItemFramework", "SoilDefinition");
    R.itemInst = un::C(a, "ScheduleOne.ItemFramework", "ItemInstance");
    R.cash = un::C(a, "ScheduleOne.ItemFramework", "CashInstance");
    R.slot = un::C(a, "ScheduleOne.ItemFramework", "ItemSlot");
    R.storage = un::C(a, "ScheduleOne.Storage", "StorageEntity");
    R.empMgr = un::C(a, "ScheduleOne.Employees", "EmployeeManager");
    R.employee = un::C(a, "ScheduleOne.Employees", "Employee");
    R.botanist = un::C(a, "ScheduleOne.Employees", "Botanist");
    R.home = un::C(a, "ScheduleOne.Employees", "EmployeeHome");
    R.npc = un::C(a, "ScheduleOne.NPCs", "NPC");
    R.grow = un::C(a, "ScheduleOne.Growing", "GrowContainer");
    R.pot = un::C(a, "ScheduleOne.ObjectScripts", "Pot");
    R.bed = un::C(a, "ScheduleOne.ObjectScripts", "MushroomBed");
    R.floorRack = un::C(a, "ScheduleOne.ObjectScripts", "FloorRack");
    R.chem = un::C(a, "ScheduleOne.ObjectScripts", "ChemistryStation");
    R.oven = un::C(a, "ScheduleOne.ObjectScripts", "LabOven");
    R.cauldron = un::C(a, "ScheduleOne.ObjectScripts", "Cauldron");
    R.mixer = un::C(a, "ScheduleOne.ObjectScripts", "MixingStation");
    R.packer = un::C(a, "ScheduleOne.ObjectScripts", "PackagingStation");
    R.press = un::C(a, "ScheduleOne.ObjectScripts", "BrickPress");
    R.dryer = un::C(a, "ScheduleOne.ObjectScripts", "DryingRack");
    R.spawnSt = un::C(a, "ScheduleOne.StationFramework", "MushroomSpawnStation");
    R.placeable = un::C(a, "ScheduleOne.ObjectScripts", "PlaceableStorageEntity");
    R.door = un::C(a, "ScheduleOne.Doors", "DoorController");
    R.roller = un::C(a, "ScheduleOne.Doors", "RollerDoor");
    R.sliding = un::C(a, "ScheduleOne.Doors", "SlidingDoor");
    R.objField = un::C(a, "ScheduleOne.Management", "ObjectField");
    R.listField = un::C(a, "ScheduleOne.Management", "ObjectListField");
    R.itemField = un::C(a, "ScheduleOne.Management", "ItemField");
    R.npcField = un::C(a, "ScheduleOne.Management", "NPCField");
    R.recipeField = un::C(a, "ScheduleOne.Management", "StationRecipeField");
    R.recipe = un::C(a, "ScheduleOne.StationFramework", "StationRecipe");

    R.pList = un::F(R.property, "Properties");
    R.pOwned = un::F(R.property, "OwnedProperties");
    R.pIsOwned = un::F(R.property, "<IsOwned>k__BackingField");
    R.pEmployees = un::F(R.property, "<Employees>k__BackingField");
    R.pName = un::F(R.property, "propertyName");
    R.pCode = un::F(R.property, "propertyCode");
    R.pCapacity = un::F(R.property, "EmployeeCapacity");
    R.pInterior = un::F(R.property, "InteriorSpawnPoint");
    R.pNpcSpawn = un::F(R.property, "NPCSpawnPoint");
    R.pIdle = un::F(R.property, "EmployeeIdlePoints");
    R.pDocks = un::F(R.property, "LoadingDocks");
    R.pItems = un::F(R.property, "BuildableItems");
    R.pGrids = un::F(R.property, "Grids");
    R.rvDestroyed = un::F(R.rv, "<IsDestroyed>k__BackingField");
    R.manorState = un::F(R.manor, "<ManorState>k__BackingField");
    R.gTiles = un::F(R.grid, "Tiles");
    R.tX = un::F(R.tile, "x");
    R.tY = un::F(R.tile, "y");
    R.tOcc = un::F(R.tile, "BuildableOccupants");
    R.itemGuid = un::F(R.buildable, "<GUID>k__BackingField");
    R.npcGuid = un::F(R.npc, "<GUID>k__BackingField");
    R.builtItem = un::F(R.buildDef, "BuiltItem");
    R.soilUses = un::F(R.soilDef, "Uses");
    R.defId = un::F(R.itemDef, "ID");
    R.defStack = un::F(R.itemDef, "StackLimit");
    R.procTiles = un::F(R.floorRack, "procTiles");
    R.procOcc = un::F(R.procTile, "Occupants");
    R.botMax = un::F(R.botanist, "MaxAssignedPots");
    R.botPrefab = un::F(R.empMgr, "BotanistPrefab");
    R.empType = un::F(R.employee, "Type");
    R.empFired = un::F(R.employee, "<Fired>k__BackingField");
    R.empWage = un::F(R.employee, "DailyWage");
    R.homeStorage = un::F(R.home, "Storage");
    R.potPlant = un::F(R.pot, "<Plant>k__BackingField");
    R.bedColony = un::F(R.bed, "<CurrentColony>k__BackingField");
    R.chemSlots = un::F(R.chem, "IngredientSlots");
    R.cauldronSlots = un::F(R.cauldron, "IngredientSlots");
    R.cauldronLiquid = un::F(R.cauldron, "LiquidSlot");
    R.mixerSlot = un::F(R.mixer, "MixerSlot");
    R.packSlot = un::F(R.packer, "PackagingSlot");
    R.grainSlot = un::F(R.spawnSt, "<GrainBagSlot>k__BackingField");
    R.syringeSlot = un::F(R.spawnSt, "<SyringeSlot>k__BackingField");
    R.placeStorage = un::F(R.placeable, "StorageEntity");
    R.storeSlots = un::F(R.storage, {"<ItemSlots>k__BackingField", "ItemSlots"});
    R.objSelected = un::F(R.objField, "SelectedObject");
    R.listSelected = un::F(R.listField, "SelectedObjects");
    R.listMax = un::F(R.listField, "MaxItems");
    R.itemSelected = un::F(R.itemField, "<SelectedItem>k__BackingField");
    R.npcSelected = un::F(R.npcField, "<SelectedNPC>k__BackingField");
    R.recipeOptions = un::F(R.recipeField, "Options");
    R.recipeTitle = un::F(R.recipe, "RecipeTitle");

    R.currentProperty = un::M(R.player, "get_CurrentProperty", 0);
    R.getItem = StaticMethod(R.registry, "GetItem", 1);
    R.createGrid = un::M(R.buildMgr, "CreateGridItem", 6);
    R.createProc = un::M(R.buildMgr, "CreateProceduralGridItem", 4);
    R.tileValid = un::M(R.grid, "IsTileValidAtCoordinate", 3);
    R.cornerBlocked = un::M(R.footTile, "AreCornerObstaclesBlocked", 1);
    R.coordCtor = un::M(R.coord, ".ctor", 2);
    R.isSpawned = un::M(R.netBeh, "get_IsSpawned", 0);
    R.netObject = un::M(R.netBeh, "get_NetworkObject", 0);
    R.initialized = un::M(R.buildable, "get_Initialized", 0);
    R.destroy = un::M(R.buildable, "Destroy_Server", 0);
    R.newEmployee = un::M(R.empMgr, "CreateNewEmployee", 2);
    R.sendFire = un::M(R.employee, "SendFire", 0);
    R.cashSum = un::M(R.home, "GetCashSum", 0);
    R.setBalance = un::M(R.cash, "SetBalance", 2);
    R.storeInsert = un::M(R.storage, "InsertItem", 2);
    R.storeFit = un::M(R.storage, "HowManyCanFit", 1);
    R.slotQty = un::M(R.slot, "get_Quantity", 0);
    R.slotItem = un::M(R.slot, "get_ItemInstance", 0);
    R.instDef = un::M(R.itemInst, "get_Definition", 0);
    R.setSoilAmount = un::M(R.grow, "SetSoilAmount", 1);
    R.setUses = un::M(R.grow, "SetRemainingSoilUses", 1);
    R.syncSoil = un::M(R.grow, "SyncSoilData", 0);
    R.syncMoisture = un::M(R.grow, "SyncMoistureData", 0);
    R.soilCap = un::M(R.grow, "get_SoilCapacity", 0);
    R.moistCap = un::M(R.grow, "get_MoistureCapacity", 0);
    R.soilAllowed = un::M(R.grow, "IsSoilAllowed", 1);
    R.soilNorm = un::M(R.grow, "get_NormalizedSoilAmount", 0);
    R.fullSoil = un::M(R.grow, "get_IsFullyFilledWithSoil", 0);
    R.moistNorm = un::M(R.grow, "get_NormalizedMoistureAmount", 0);
    R.applyAdditive = un::M(R.grow, "ApplyAdditive_Server", 1);
    R.canSeed = un::M(R.pot, "CanAcceptSeed", 1);
    R.plant = un::M(R.pot, "PlantSeed_Server", 2);
    R.colony = un::M(R.bed, "CreateAndAssignColony_Server", 1);
    R.setObject = un::M(R.objField, "SetObject", 2);
    R.addItem = un::M(R.listField, "AddItem", 1);
    R.setItem = un::M(R.itemField, "SetItem", 2);
    R.setRecipe = un::M(R.recipeField, "SetRecipe", 2);
    R.footX = un::M(R.gridItem, "get_FootprintX", 0);
    R.footY = un::M(R.gridItem, "get_FootprintY", 0);
    R.ac = un::C(a, "ScheduleOne.Temperature", "AirConditioner");
    R.acCur = un::F(R.ac, "<CurrentMode>k__BackingField");
    R.recipeSel = un::F(R.recipeField, "<SelectedRecipe>k__BackingField");
    R.transitIf = un::C(a, "ScheduleOne.Management", "ITransitEntity");
    R.route = un::C(a, "ScheduleOne.Management", "AdvancedTransitRoute");
    R.transit = un::C(a, "ScheduleOne.Management", "TransitRoute");
    R.routeField = un::C(a, "ScheduleOne.Management", "RouteListField");
    R.filter = un::C(a, "ScheduleOne.Management", "ManagementItemFilter");
    R.defName = un::F(R.itemDef, "Name");
    R.defCat = un::F(R.itemDef, "Category");
    R.bItem = un::F(R.buildable, "<ItemInstance>k__BackingField");
    R.ownerGrid = un::F(R.gridItem, "<OwnerGrid>k__BackingField");
    R.origin = un::F(R.gridItem, "_originCoordinate");
    R.rotation = un::F(R.gridItem, "_rotation");
    R.matches = un::F(R.procItem, "footprintTileMatches");
    R.routes = un::F(R.routeField, "Routes");
    R.maxRoutes = un::F(R.routeField, "MaxRoutes");
    R.allItems = un::M(R.registry, "GetAllItems", 0);
    R.acMode = un::M(R.ac, "SetMode_Server", 1);
    R.routeCtor = un::M(R.route, ".ctor", 2);
    R.routeAdd = un::M(R.routeField, "AddItem", 1);
    R.routeSrc = un::M(R.transit, "get_Source", 0);
    R.routeDst = un::M(R.transit, "get_Destination", 0);
    R.routeFilter = un::M(R.route, "get_Filter", 0);
    R.filterMode = un::M(R.filter, "SetMode", 1);
    R.filterAdd = un::M(R.filter, "AddItem", 1);
    R.pairList = R.createProc ? il2::ParamClass(R.createProc, 2) : nullptr;
    R.pairCtor = R.pairList ? il2::FindMethod(R.pairList, ".ctor", 0) : nullptr;
    R.pairAdd = R.pairList ? il2::FindMethod(R.pairList, "Add", 1) : nullptr;

    A.build = R.property && Stat(R.pList) && Inst(R.pIsOwned) && Inst(R.pCode) && Inst(R.pGrids) && Inst(R.pItems) && R.currentProperty &&
              Inst(R.gTiles) && Inst(R.tX) && Inst(R.tY) && Inst(R.tOcc) && R.buildMgr && R.createGrid && R.coord && R.coordCtor &&
              R.getItem && R.buildDef && Inst(R.builtItem) && R.isSpawned && Inst(R.itemGuid) && R.footX && R.footY && Inst(R.defId);
    A.lights = A.build && R.createProc && R.pairList && R.pairCtor && R.pairAdd && Inst(R.procTiles) && Inst(R.procOcc) && R.netObject;
    A.hire = A.build && R.empMgr && R.newEmployee && Inst(R.pEmployees) && Inst(R.pCapacity) && Inst(R.npcGuid);
    A.config = R.setObject && R.addItem && R.setItem && Inst(R.objSelected) && Inst(R.listSelected) && Inst(R.listMax);
    A.fill = R.getItem && R.currentProperty && Inst(R.pIsOwned) && Inst(R.pItems) && Inst(R.defId) && R.storeInsert && R.storeFit &&
             R.slotQty && R.slotItem && R.instDef && R.setSoilAmount && R.syncSoil && R.soilCap && R.soilNorm;
    A.undo = Stat(R.pList) && Inst(R.pCode) && Inst(R.pItems) && R.destroy && Inst(R.itemGuid);
    A.routes = R.route && R.routeCtor && R.routeAdd && Inst(R.routes) && R.setObject && R.transitIf;
    A.heat = A.build && R.ac && R.acMode;
    A.capture = A.build && Inst(R.bItem) && Inst(R.ownerGrid) && Inst(R.origin) && Inst(R.rotation) && R.instDef && R.routeSrc && R.routeDst;
    if (!A.routes) LOG("base: handler routes can't be made");
    if (!A.heat) LOG("base: heaters can't be switched on");
    if (!A.build && !A.fill && !A.undo) {
        err = "the game's building parts were not found";
        return false;
    }
    if (!A.lights) LOG("base: grow lights can't be hung, grow tents are used instead");
    return true;
}

std::vector<core::Item> buildsShown, buildsWaiting;
bool buildsPending = false;
double nextBuilds = 0;

std::vector<core::Item> ReadyItems() {
    std::vector<core::Item> out;
    for (int cat = 0; cat < 4; ++cat)
        for (int k = 0; k < kKinds; ++k) {
            if (kKindInfo[k].cat != cat) continue;
            core::Item it;
            it.id = kKindSpecs[k].id;
            it.name = kKindSpecs[k].label;
            it.category = kBuildCats[cat];
            it.desc = kKindInfo[k].desc;
            out.push_back(it);
        }
    return out;
}

void PublishBuilds(const Ctx& c) {
    if (!A.build) return;
    static const std::vector<std::string> cats(std::begin(kBuildCats), std::end(kBuildCats));
    if (buildsPending) {
        if (!PublishList(kBuildsPage, buildsWaiting, cats)) return;
        buildsShown = std::move(buildsWaiting);
        buildsWaiting.clear();
        buildsPending = false;
        return;
    }
    if (!c.s.menuOpen || c.now < nextBuilds) return;
    nextBuilds = c.now + 2.0;
    std::vector<core::Item> items = ReadyItems();
    for (const SavedBuild& s : SavedBuilds()) {
        core::Item it;
        it.id = "saved:" + s.key;
        it.name = s.name;
        it.category = kBuildCats[4];
        it.desc = "Your build for " + (s.where.empty() ? std::string("a property") : s.where) + ", " + Count(s.items, "item", "items");
        if (s.workers > 0) it.desc += ", " + Count(s.workers, "worker", "workers");
        if (!s.made.empty()) it.desc += ". Saved " + s.made;
        items.push_back(it);
    }
    if (SameRows(items, buildsShown)) return;
    if (PublishList(kBuildsPage, items, cats)) {
        buildsShown = std::move(items);
    } else {
        buildsWaiting = std::move(items);
        buildsPending = true;
    }
}

void Tick(const Ctx& c) {
    if (!c.stopping) PublishBuilds(c);
    if (!c.inWorld || !c.player || c.stopping) return;
    if (job) {
        try {
            Step(c);
        } catch (...) {
            LOG("base: the job stopped after an error");
            Close("The base setup stopped after an error in the game");
        }
    }
    if (!job && !fillNext.empty()) {
        std::string code = fillNext;
        fillNext.clear();
        Object* here = CurrentProperty(c.player);
        if (here && CodeOf(here) == code) StartFill(0, c);
    }
    if (A.fill && c.s.On("base_alerts")) {
        try {
            Alerts(c);
        } catch (...) {
            alertAt = c.now + 30.0;
        }
    }
}

void Release(const Ctx& c) {
    if (job) Close(c.stopping ? std::string() : std::string("The base setup stopped when you left the game"));
    if (ed) {
        UnpinAll(ed->j);
        ed.reset();
    }
    fillNext.clear();
    partList.clear();
    partsMade = false;
    alerts.clear();
    alertAt = 0;
    alertNext = 0;
    defs.clear();
    infos.clear();
    if (c.stopping) {
        history.clear();
        methods.clear();
        fields.clear();
        unityKinds.clear();
        shapes.clear();
    }
}

const char* kBuildHost = "Builds items, hires workers and fills supplies in the property you stand in. It changes your save. Your saves are "
                         "backed up first.";
const char* kBuildGuest = "Builds items, hires workers and fills supplies in your friend's property. It stays in your friend's save. "
                          "Undo last build can take it back.";
const char* kFillHost = "Fills soil, water, seeds, station ingredients, packaging and a week of wages in the property you stand in. It "
                        "changes your save. Your saves are backed up first.";
const char* kFillGuest = "Fills soil, water, seeds, station ingredients, packaging and wages in your friend's property. It stays in your "
                         "friend's save.";
const char* kUndoHost = "Removes everything the last build placed, with what is inside, and fires the workers it hired. Your saves are "
                        "backed up first.";
const char* kUndoGuest = "Removes everything the last build placed in your friend's property, with what is inside, and fires the workers "
                         "it hired.";

void Arm(core::Model& m, const char* id, const char* key, const char* title, const char* host, const char* guest, const char* verb,
         void (*start)(int, const Ctx&), int arg) {
    core::Feature* f = m.find(id);
    if (!f || !f->available) return;
    std::string k = key, t = title, h = host, g = guest, v = verb, qid = id;
    f->apply = [k, t, h, g, v, qid, start, arg](core::Feature& row) {
        if (!InWorldNow()) {
            row.result = "Load a save first";
            return;
        }
        auto inside = std::make_shared<bool>(true);
        auto queued = std::make_shared<bool>(false);
        auto run = [qid, start, arg, inside, queued] {
            bool late = !*inside;
            *queued = Queue(qid, [start, arg](const Ctx& c) { start(arg, c); });
            if (!*queued && late) Note("Too much at once, try again in a moment");
        };
        std::string yes = v;
        if (!yes.empty()) yes[0] = (char)std::toupper((unsigned char)yes[0]);
        Asked how = AskSaved(t, GuestNow() ? g : h, yes, run);
        *inside = false;
        if (*queued) row.result = "Started";
        else if (how == Asked::Asking) row.result = "Confirm to " + v;
        else if (how == Asked::Later) row.result = "Starts after the save backup";
        else if (how == Asked::Failed) row.result = "Backup failed, nothing was changed";
        else row.result = "Too much at once, try again in a moment";
    };
}

void RunKind(int k) {
    if (!InWorldNow()) {
        Note("Load a save first");
        return;
    }
    auto inside = std::make_shared<bool>(true);
    auto queued = std::make_shared<bool>(false);
    auto run = [k, inside, queued] {
        bool late = !*inside;
        *queued = Queue("base_setup", [k](const Ctx& c) { StartBuild(k, c); });
        if (!*queued && late) Note("Too much at once, try again in a moment");
    };
    Asked how = AskSaved(std::string("Build ") + kKindSpecs[k].label + "?", GuestNow() ? kBuildGuest : kBuildHost, "Build", run);
    *inside = false;
    if (how == Asked::Later) Note("The build starts after the save backup");
    else if (how == Asked::Failed) Note("Backup failed, nothing was changed");
    else if (how == Asked::Done && !*queued) Note("Too much at once, try again in a moment");
}

void RunBuild(const core::Item& it) {
    if (it.id.rfind("saved:", 0) == 0) {
        BuildSaved(it.id.substr(6), it.name);
        return;
    }
    for (int k = 0; k < kKinds; ++k)
        if (it.id == kKindSpecs[k].id) {
            RunKind(k);
            return;
        }
}

void Wire(core::Model& m, std::mutex&) {
    if (A.build) {
        m.lists.erase(std::remove_if(m.lists.begin(), m.lists.end(), [](const core::ListPage& l) { return l.page == kBuildsPage; }),
                      m.lists.end());
        core::ListPage lp;
        lp.page = kBuildsPage;
        lp.action = "Build";
        lp.icon = ICON_HAMMER;
        lp.rowIcon = ICON_HAMMER;
        lp.empty = "No builds yet";
        lp.items = ReadyItems();
        lp.categories.assign(std::begin(kBuildCats), std::end(kBuildCats));
        lp.run = [](const core::Item& it, int) { RunBuild(it); };
        m.lists.push_back(std::move(lp));
    }
    Arm(m, "base_fill", "base_fill", "Fill everything?", kFillHost, kFillGuest, "fill", &StartFill, 0);
    Arm(m, "base_undo", "base_undo", "Undo last build?", kUndoHost, kUndoGuest, "undo", &StartUndo, 0);
}

}

const Group& BaseGroup() {
    static Group g{"Base", &Resolve, &Supported, &Tick, nullptr, &Release, &Wire, nullptr};
    return g;
}

namespace kit {

namespace {

using un::Vec3;

const char* const kGroups[] = {"Products", "Packaging", "Growing", "Tools", "Furniture", "Lights", "Cash",
                               "Consumables", "Equipment", "Ingredients", "Decoration", "Clothing", "Storage"};

const char* const kCombo = "@growspot";

std::string GroupOf(int c) { return c >= 0 && c < (int)(sizeof(kGroups) / sizeof(kGroups[0])) ? kGroups[c] : "Other"; }

float HeightOf(const Info& in) { return in.floor ? 0.03f : in.rack ? 1.25f : 1.0f; }

void Axes(Map& m) {
    Object* g = m.grid;
    float sum = 0;
    for (const Cell& c : m.cells) sum += c.pos.y;
    m.floorY = m.cells.empty() ? 0.0f : sum / (float)m.cells.size();
    m.o = un::Position(g);
    m.ax = un::Mul(un::Right(g), 0.5f);
    m.ay = un::Mul(un::Forward(g), 0.5f);
    float err = 0;
    int n = 0;
    for (const Cell& c : m.cells) {
        Vec3 p = un::Add(m.o, un::Add(un::Mul(m.ax, (float)c.x), un::Mul(m.ay, (float)c.y)));
        err += std::hypot(p.x - c.pos.x, p.z - c.pos.z);
        if (++n >= 16) break;
    }
    if (n > 0 && err / (float)n < 0.12f) return;
    for (const Cell& c : m.cells) {
        const Cell* rx = m.Get(c.x + 1, c.y);
        const Cell* ry = m.Get(c.x, c.y + 1);
        if (!rx || !ry) continue;
        m.ax = un::Sub(rx->pos, c.pos);
        m.ay = un::Sub(ry->pos, c.pos);
        m.ax.y = 0;
        m.ay.y = 0;
        m.o = un::Sub(c.pos, un::Add(un::Mul(m.ax, (float)c.x), un::Mul(m.ay, (float)c.y)));
        return;
    }
}

int MapOf(int grid) { return ed && grid >= 0 && (size_t)grid < ed->mapOf.size() ? ed->mapOf[(size_t)grid] : -1; }

int GridOf(int mi) {
    if (!ed) return -1;
    for (size_t g = 0; g < ed->mapOf.size(); ++g)
        if (ed->mapOf[g] == mi) return (int)g;
    return -1;
}

bool Cursor(Vec3 from, Vec3 dir, int& mi, int& cx, int& cy) {
    if (!ed || std::fabs(dir.y) < 1e-4f) return false;
    float best = 1e9f;
    bool found = false;
    for (size_t k = 0; k < ed->j.maps.size(); ++k) {
        Map& m = ed->j.maps[k];
        float t = (m.floorY - from.y) / dir.y;
        if (t <= 0.05f || t > 250.0f || t >= best) continue;
        Vec3 d = un::Sub(un::Add(from, un::Mul(dir, t)), m.o);
        float ax2 = un::Dot(m.ax, m.ax), ay2 = un::Dot(m.ay, m.ay);
        if (ax2 < 1e-6f || ay2 < 1e-6f) continue;
        int x = (int)std::lround(un::Dot(d, m.ax) / ax2), y = (int)std::lround(un::Dot(d, m.ay) / ay2);
        if (!m.Get(x, y)) continue;
        best = t;
        mi = (int)k;
        cx = x;
        cy = y;
        found = true;
    }
    return found;
}

void Origin(const Info& in, int rot, int cx, int cy, int& ox, int& oy) {
    float x, y;
    CenterOf(ShapeOf(in.fx, in.fy, rot, 0), 0, 0, x, y);
    ox = cx - (int)std::lround(x);
    oy = cy - (int)std::lround(y);
}

Box BoxAt(const Map& m, const Shape& s, int ox, int oy, float lift, float h) {
    int x0 = INT_MAX, y0 = INT_MAX, x1 = INT_MIN, y1 = INT_MIN;
    for (const Off& o : s.foot) {
        x0 = std::min(x0, ox + o.dx);
        y0 = std::min(y0, oy + o.dy);
        x1 = std::max(x1, ox + o.dx);
        y1 = std::max(y1, oy + o.dy);
    }
    auto at = [&m, lift](float u, float v) {
        Vec3 p = un::Add(m.o, un::Add(un::Mul(m.ax, u), un::Mul(m.ay, v)));
        p.y = m.floorY + lift;
        return p;
    };
    Box b;
    if (x0 > x1) return b;
    b.c[0] = at((float)x0 - 0.5f, (float)y0 - 0.5f);
    b.c[1] = at((float)x1 + 0.5f, (float)y0 - 0.5f);
    b.c[2] = at((float)x1 + 0.5f, (float)y1 + 0.5f);
    b.c[3] = at((float)x0 - 0.5f, (float)y1 + 0.5f);
    b.h = h;
    return b;
}

bool Overlaps(const Shape& a, int ax, int ay, const Shape& b, int bx, int by) {
    for (const Off& p : a.foot)
        for (const Off& q : b.foot)
            if (ax + p.dx == bx + q.dx && ay + p.dy == by + q.dy) return true;
    return false;
}

struct Seen {
    int mi = -1, ox = 0, oy = 0, rot = 0;
    std::string id;
    size_t n = 0;
    int lx = 0, ly = 0;
    bool fits = false;
    Clock::time_point at;
} seen;

bool FitsPlans(const Info& in, const std::string& id, int mi, int ox, int oy, int rot, const std::vector<Spot>& plans) {
    int lx = plans.empty() ? 0 : plans.back().x, ly = plans.empty() ? 0 : plans.back().y;
    if (seen.mi == mi && seen.ox == ox && seen.oy == oy && seen.rot == rot && seen.id == id && seen.n == plans.size() && seen.lx == lx &&
        seen.ly == ly && Seconds(seen.at) < 0.4)
        return seen.fits;
    Map& m = ed->j.maps[(size_t)mi];
    const Shape& s = ShapeOf(in.fx, in.fy, rot, 0);
    bool ok = true;
    for (const Off& o : s.foot)
        if (!m.Get(ox + o.dx, oy + o.dy)) ok = false;
    unsigned char bit = KindBit(in);
    for (size_t k = 0; ok && k < plans.size(); ++k) {
        const Spot& p = plans[k];
        if (p.on >= 0 || MapOf(p.grid) != mi) continue;
        const Info* pi = InfoOf(p.id);
        if (!pi || pi->proc || Shares(bit, KindBit(*pi))) continue;
        if (Overlaps(s, ox, oy, ShapeOf(pi->fx, pi->fy, Turned(p.rot), 0), p.x, p.y)) ok = false;
    }
    if (ok) ok = GameOk(m, in, s, ox, oy);
    seen.mi = mi;
    seen.ox = ox;
    seen.oy = oy;
    seen.rot = rot;
    seen.id = id;
    seen.n = plans.size();
    seen.lx = lx;
    seen.ly = ly;
    seen.fits = ok;
    seen.at = Clock::now();
    return ok;
}

Spot Make(const std::string& id, int grid, int x, int y, int rot, int on) {
    Spot s;
    s.id = id;
    s.grid = grid;
    s.x = x;
    s.y = y;
    s.rot = rot;
    s.on = on;
    return s;
}

std::string ItemIdOf(Object* it) {
    Object* inst = un::Ref(it, R.bItem);
    Object* def = inst && R.instDef ? un::Call(R.instDef, inst) : nullptr;
    return IdOf(def);
}

Object* RackNetOf(Object* light) {
    Object* list = un::Ref(light, R.matches);
    if (!list) return nullptr;
    Object* arr = RefOf(list, "_items");
    int n = un::Val<int>(list, FieldOf(list, "_size"), 0);
    if (!arr || n < 1 || il2::Length(arr) < 1) return nullptr;
    Object* parent = nullptr;
    std::memcpy(&parent, (const char*)il2::Data(arr) + 8, sizeof(parent));
    return parent;
}

std::string SelectedId(Object* cfg, const char* name) {
    Object* f = cfg ? RefOf(cfg, name) : nullptr;
    return f ? IdOf(un::Ref(f, R.itemSelected)) : std::string();
}

}

bool Ready() { return A.build; }

bool Busy() { return job != nullptr; }

std::vector<Part> Parts() {
    if (partsMade) return partList;
    partList.clear();
    Object* reg = Singleton(R.registry);
    Object* list = reg && R.allItems ? un::Call(R.allItems, reg) : nullptr;
    std::unordered_set<std::string> ids;
    for (Object* d : il2::ListItems(list)) {
        if (!un::Alive(d) || !Is(d, R.buildDef)) continue;
        std::string id = IdOf(d);
        if (id.empty() || !ids.insert(id).second) continue;
        const Info* in = InfoOf(id);
        if (!in || (in->proc ? !A.lights : !Is(in->prefab, R.gridItem))) continue;
        Part p;
        p.id = id;
        p.name = Text(un::Ref(d, R.defName));
        if (p.name.empty()) p.name = id;
        p.group = in->proc ? std::string("Lights") : GroupOf(un::Val<int>(d, R.defCat, -1));
        p.fx = in->fx;
        p.fy = in->fy;
        p.hang = in->proc;
        p.locked = !Unlocked(d);
        partList.push_back(p);
    }
    std::sort(partList.begin(), partList.end(), [](const Part& a, const Part& b) {
        if (a.group != b.group) return a.group < b.group;
        return a.name < b.name;
    });
    if (partList.empty()) return partList;
    partsMade = true;
    if (A.lights && !Pick(rPot, false).empty() && !Pick(rRack, false).empty() && !Pick(rLight, false).empty()) {
        Part g;
        g.id = kCombo;
        g.name = "Grow spot: pot, rack and light";
        g.group = "Combos";
        g.fx = 2;
        g.fy = 2;
        g.combo = true;
        partList.insert(partList.begin(), g);
    }
    return partList;
}

void End() {
    if (!ed) return;
    UnpinAll(ed->j);
    ed.reset();
}

std::string Begin(const Ctx& c, std::string& code, std::string& where) {
    End();
    if (!A.build) return "Building is not available in this game version";
    Object* prop = CurrentProperty(c.player);
    std::string why = Unusable(prop);
    if (!why.empty()) return why;
    auto e = std::make_unique<Ed>();
    e->j.prop = il2::Pin(prop);
    e->j.code = CodeOf(prop);
    e->j.where = NameOf(prop);
    for (Object* g : il2::ListItems(un::Ref(prop, R.pGrids))) e->j.grids.push_back(un::Alive(g) ? il2::Pin(g) : 0);
    Anchors(e->j, prop, c.player);
    for (uint32_t h : e->j.grids) {
        Object* g = h ? il2::Pinned(h) : nullptr;
        if (un::Alive(g)) BuildMap(e->j, g);
    }
    if (e->j.maps.empty()) {
        UnpinAll(e->j);
        return "There is no room to build in " + NameOf(prop);
    }
    e->mapOf.assign(e->j.grids.size(), -1);
    for (size_t g = 0; g < e->j.grids.size(); ++g) {
        Object* go = e->j.grids[g] ? il2::Pinned(e->j.grids[g]) : nullptr;
        for (size_t m = 0; go && m < e->j.maps.size(); ++m)
            if (e->j.maps[m].grid == go) e->mapOf[g] = (int)m;
    }
    for (Map& m : e->j.maps) Axes(m);
    e->unlocked = c.s.On("base_unlocked");
    e->pot = Pick(rPot, e->unlocked);
    e->rack = Pick(rRack, e->unlocked);
    e->light = Pick(rLight, e->unlocked);
    code = e->j.code;
    where = e->j.where;
    ed = std::move(e);
    seen = Seen();
    return {};
}

bool Hover(Vec3 from, Vec3 dir, const Part& part, int rot, const std::vector<Spot>& plans, std::vector<Spot>& at, Box& box, bool& fits) {
    at.clear();
    fits = false;
    int mi = -1, cx = 0, cy = 0;
    if (!ed || !Cursor(from, dir, mi, cx, cy)) return false;
    Map& m = ed->j.maps[(size_t)mi];
    int grid = GridOf(mi);
    rot = Turned(rot);
    if (part.hang) {
        const Info* li = InfoOf(part.id);
        int rack = -1;
        for (size_t k = plans.size(); k-- > 0 && rack < 0;) {
            const Spot& p = plans[k];
            if (p.on >= 0 || MapOf(p.grid) != mi) continue;
            const Info* pi = InfoOf(p.id);
            if (!pi || !pi->rack) continue;
            for (const Off& o : ShapeOf(pi->fx, pi->fy, Turned(p.rot), 0).foot)
                if (p.x + o.dx == cx && p.y + o.dy == cy) rack = (int)k;
        }
        if (rack < 0) {
            box = BoxAt(m, ShapeOf(2, 2, 0, 0), cx, cy, 1.05f, 0.2f);
            return true;
        }
        const Spot& r = plans[(size_t)rack];
        const Info* ri = InfoOf(r.id);
        box = BoxAt(m, ShapeOf(ri->fx, ri->fy, Turned(r.rot), 0), r.x, r.y, 1.05f, 0.2f);
        bool taken = false;
        for (const Spot& p : plans)
            if (p.on == rack) taken = true;
        fits = li && li->proc && A.lights && !taken;
        if (fits) at.push_back(Make(part.id, r.grid, r.x, r.y, 0, rack));
        return true;
    }
    if (part.combo) {
        const Info* pot = InfoOf(ed->pot);
        const Info* rk = InfoOf(ed->rack);
        const Info* lt = InfoOf(ed->light);
        if (!pot || !rk || !lt) return false;
        int ox, oy;
        Origin(*pot, rot, cx, cy, ox, oy);
        box = BoxAt(m, ShapeOf(pot->fx, pot->fy, rot, 0), ox, oy, 0.0f, 1.25f);
        fits = A.lights && FitsPlans(*pot, ed->pot, mi, ox, oy, rot, plans);
        if (fits) {
            int ox2, oy2;
            Origin(*rk, rot, cx, cy, ox2, oy2);
            fits = ox2 == ox && oy2 == oy && GameOk(m, *rk, ShapeOf(rk->fx, rk->fy, rot, 0), ox, oy);
            for (size_t k = 0; fits && k < plans.size(); ++k) {
                const Spot& p = plans[k];
                if (p.on >= 0 || MapOf(p.grid) != mi) continue;
                const Info* pi = InfoOf(p.id);
                if (pi && pi->rack && Overlaps(ShapeOf(rk->fx, rk->fy, rot, 0), ox, oy, ShapeOf(pi->fx, pi->fy, Turned(p.rot), 0), p.x, p.y))
                    fits = false;
            }
        }
        if (fits) {
            at.push_back(Make(ed->pot, grid, ox, oy, rot, -1));
            at.push_back(Make(ed->rack, grid, ox, oy, rot, -1));
            at.push_back(Make(ed->light, grid, ox, oy, 0, -11));
        }
        return true;
    }
    const Info* in = InfoOf(part.id);
    if (!in || in->proc) return false;
    int ox, oy;
    Origin(*in, rot, cx, cy, ox, oy);
    box = BoxAt(m, ShapeOf(in->fx, in->fy, rot, 0), ox, oy, 0.0f, HeightOf(*in));
    fits = FitsPlans(*in, part.id, mi, ox, oy, rot, plans);
    if (fits) at.push_back(Make(part.id, grid, ox, oy, rot, -1));
    return true;
}

int PlanAt(Vec3 from, Vec3 dir, const std::vector<Spot>& plans) {
    int mi = -1, cx = 0, cy = 0;
    if (!ed || !Cursor(from, dir, mi, cx, cy)) return -1;
    for (size_t k = plans.size(); k-- > 0;) {
        const Spot* base = &plans[k];
        if (base->on >= 0) {
            if ((size_t)base->on >= plans.size()) continue;
            base = &plans[(size_t)base->on];
        }
        if (MapOf(base->grid) != mi) continue;
        const Info* in = InfoOf(base->id);
        if (!in) continue;
        for (const Off& o : ShapeOf(in->fx, in->fy, Turned(base->rot), 0).foot)
            if (base->x + o.dx == cx && base->y + o.dy == cy) return (int)k;
    }
    return -1;
}

bool BoxOf(const std::vector<Spot>& plans, size_t i, Box& box) {
    if (!ed || i >= plans.size()) return false;
    const Spot& p = plans[i];
    bool light = p.on >= 0 && (size_t)p.on < plans.size();
    const Spot& base = light ? plans[(size_t)p.on] : p;
    int mi = MapOf(base.grid);
    const Info* in = InfoOf(base.id);
    if (mi < 0 || !in) return false;
    const Map& m = ed->j.maps[(size_t)mi];
    const Shape& s = ShapeOf(in->fx, in->fy, Turned(base.rot), 0);
    box = light ? BoxAt(m, s, base.x, base.y, 1.05f, 0.2f) : BoxAt(m, s, base.x, base.y, 0.0f, HeightOf(*in));
    return true;
}

std::string Build(const Layout& l, const Ctx& c) {
    if (job) return kBusy;
    if (l.items.empty() && l.workers.empty()) return "This build is empty";
    Object* prop = CurrentProperty(c.player);
    std::string why = Unusable(prop);
    if (!why.empty()) return why;
    if (!l.code.empty() && CodeOf(prop) != l.code)
        return "This build is for " + (l.where.empty() ? std::string("another property") : l.where) + ". Go there first";
    auto j = std::make_unique<Job>();
    j->mode = mBuild;
    j->layout = true;
    j->plan = l;
    j->prop = il2::Pin(prop);
    j->code = CodeOf(prop);
    j->where = NameOf(prop);
    j->guest = c.session == core::Session::Client;
    j->hire = A.hire && !l.workers.empty() && c.s.On("base_hire");
    j->supplies = c.s.On("base_supplies");
    j->unlocked = c.s.On("base_unlocked");
    j->label = l.name.empty() ? std::string("your build") : l.name;
    for (Object* g : il2::ListItems(un::Ref(prop, R.pGrids))) j->grids.push_back(un::Alive(g) ? il2::Pin(g) : 0);
    Anchors(*j, prop, c.player);
    Go(*j, sMaps, c.now);
    job = std::move(j);
    return {};
}

std::string Capture(const Ctx& c, Vec3 center, float range, Layout& out) {
    out = Layout();
    if (!A.capture) return "Saving areas is not available in this game version";
    Object* prop = ed ? il2::Pinned(ed->j.prop) : nullptr;
    if (!Live(prop)) prop = CurrentProperty(c.player);
    if (!prop || !Owned(prop)) return "Stand inside a property you own first";
    out.code = CodeOf(prop);
    out.where = NameOf(prop);
    std::vector<Object*> grids = il2::ListItems(un::Ref(prop, R.pGrids));
    std::unordered_map<Object*, int> gridIx, ix, byNet;
    for (size_t g = 0; g < grids.size(); ++g)
        if (grids[g]) gridIx[grids[g]] = (int)g;
    std::vector<Object*> kept, lights;
    float r2 = range * range;
    for (Object* it : il2::ListItems(un::Ref(prop, R.pItems))) {
        if (!Live(it)) continue;
        Vec3 p = un::Position(it);
        float dx = p.x - center.x, dz = p.z - center.z;
        if (dx * dx + dz * dz > r2 || std::fabs(p.y - center.y) > 6.0f) continue;
        if (Is(it, R.procItem)) {
            lights.push_back(it);
            continue;
        }
        if (!Is(it, R.gridItem)) continue;
        auto gi = gridIx.find(un::Ref(it, R.ownerGrid));
        if (gi == gridIx.end()) continue;
        std::string id = ItemIdOf(it);
        if (id.empty() || !InfoOf(id)) continue;
        un::Vec2 o = un::Val<un::Vec2>(it, R.origin, un::Vec2{});
        ix[it] = (int)out.items.size();
        out.items.push_back(Make(id, gi->second, (int)std::lround(o.x), (int)std::lround(o.y), Turned(un::Val<int>(it, R.rotation, 0)), -1));
        kept.push_back(it);
        if (out.items.size() >= 3000) break;
    }
    for (size_t k = 0; k < kept.size(); ++k)
        if (Is(kept[k], R.floorRack) && R.netObject)
            if (Object* no = un::Call(R.netObject, kept[k])) byNet[no] = (int)k;
    for (Object* l : lights) {
        auto r = byNet.find(RackNetOf(l));
        if (r == byNet.end()) continue;
        std::string id = ItemIdOf(l);
        if (id.empty()) continue;
        const Spot& rack = out.items[(size_t)r->second];
        out.items.push_back(Make(id, rack.grid, rack.x, rack.y, 0, r->second));
        byNet.erase(r);
    }
    auto find = [&ix](Object* o) {
        auto f = o ? ix.find(o) : ix.end();
        return f == ix.end() ? -1 : f->second;
    };
    for (size_t k = 0; k < kept.size(); ++k) {
        if (Is(kept[k], R.ac)) {
            if (Inst(R.acCur)) {
                Setting st;
                st.item = (int)k;
                st.mode = std::clamp(un::Val<int>(kept[k], R.acCur, 0), 0, 2);
                out.settings.push_back(st);
            }
            continue;
        }
        Object* cfg = Config(kept[k]);
        if (!cfg) continue;
        Setting st;
        st.item = (int)k;
        bool bed = Is(kept[k], R.bed), pot = Is(kept[k], R.pot);
        if (bed || pot) {
            st.seed = SelectedId(cfg, bed ? "Spawn" : "Seed");
            for (const char* a : {"Additive1", "Additive2", "Additive3"}) st.adds.push_back(SelectedId(cfg, a));
            while (!st.adds.empty() && st.adds.back().empty()) st.adds.pop_back();
        }
        if (Is(kept[k], R.chem)) {
            Object* rf = RefOf(cfg, "Recipe");
            Object* sel = rf ? un::Ref(rf, R.recipeSel) : nullptr;
            if (sel) st.recipe = Text(un::Ref(sel, R.recipeTitle));
        }
        Object* df = RefOf(cfg, "Destination");
        if (df) st.dest = find(un::Ref(df, R.objSelected));
        if (!st.seed.empty() || !st.adds.empty() || st.dest >= 0 || !st.recipe.empty()) out.settings.push_back(st);
    }
    for (Object* e : EmployeesOf(prop)) {
        Object* cfg = Config(e);
        if (!cfg) continue;
        Hire h;
        h.type = std::clamp(un::Val<int>(e, R.empType, 0), 0, 3);
        if (Object* f = RefOf(cfg, "Home")) h.home = find(un::Ref(f, R.objSelected));
        if (Object* f = RefOf(cfg, "Supplies")) h.supplies = find(un::Ref(f, R.objSelected));
        const char* field = h.type == 0 ? "Assigns" : h.type == 3 ? "Bins" : "Stations";
        if (Object* f = RefOf(cfg, field))
            for (Object* o : il2::ListItems(un::Ref(f, R.listSelected))) {
                int x = find(o);
                if (x >= 0) h.jobs.push_back(x);
            }
        std::vector<Route> rs;
        if (Object* f = RefOf(cfg, "Routes"))
            for (Object* r : il2::ListItems(un::Ref(f, R.routes))) {
                if (!r) continue;
                Route rt;
                rt.from = find(un::Call(R.routeSrc, r));
                rt.to = find(un::Call(R.routeDst, r));
                if (rt.from < 0 || rt.to < 0) continue;
                Object* flt = R.routeFilter ? un::Call(R.routeFilter, r) : nullptr;
                if (flt) {
                    rt.mode = un::Val<int>(flt, FieldOf(flt, "<Mode>k__BackingField"), -1);
                    for (Object* d : il2::ListItems(RefOf(flt, "<Items>k__BackingField"))) {
                        std::string id = IdOf(d);
                        if (!id.empty()) rt.items.push_back(id);
                    }
                }
                rs.push_back(rt);
            }
        if (h.home < 0 && h.supplies < 0 && h.jobs.empty() && rs.empty()) continue;
        int wi = (int)out.workers.size();
        for (Route& rt : rs) {
            rt.worker = wi;
            out.routes.push_back(rt);
        }
        out.workers.push_back(h);
    }
    if (out.items.empty()) return "There is nothing to save in that range";
    return {};
}

void Count(const Ctx& c, Vec3 center, float range, int& items, int& workers, int& routes) {
    items = workers = routes = 0;
    Layout l;
    if (!Capture(c, center, range, l).empty()) return;
    items = (int)l.items.size();
    workers = (int)l.workers.size();
    routes = (int)l.routes.size();
}

}

}
