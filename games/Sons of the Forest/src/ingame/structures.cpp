#include "ingame/cheats.h"
#include "ingame/log.h"
#include <windows.h>
#include <shlobj.h>
#include <cctype>
#include <cstdint>
#include <filesystem>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

namespace sotf {

namespace {

namespace fs = std::filesystem;

using il2::Class;
using il2::Method;
using il2::Object;
using un::Fld;
using un::Vec3;

const char* kSons = "Sons";
const char* kBuild = "Sons.Construction";
const char* kNs = "Construction";
const char* kStructure = "Construction.Structure";
const char* kIStructure = "Construction.IStructure";
const float kReach = 8.0f;
const float kSkin = 0.6f;
const float kStep = 0.02f;
const int kCasts = 4;
const double kGiveUp = 3.0;

struct Refs {
    Class *localPlayer = nullptr, *structure = nullptr, *db = nullptr, *freeLinks = nullptr, *linker = nullptr, *storage = nullptr;
    Class *setup = nullptr, *saves = nullptr, *coop = nullptr;
    Fld lpCamStatic, lpCamTr, dbInstance, dbLocked, sId, flSupporting;
    Method *fromId = nullptr, *destroy = nullptr, *ignoring = nullptr, *loadingSave = nullptr, *screwLinked = nullptr;
    Method *link = nullptr, *unlink = nullptr;
    Method *saveType = nullptr, *gameId = nullptr, *slotForGuid = nullptr, *slotFolder = nullptr;
} R;

enum class Saved { Done, Nothing, Failed };

struct Pending {
    uint32_t h = 0;
    std::vector<uint32_t> freed;
    std::string name;
    double since = 0;
    bool active = false;
};

bool canRemove = false;
Pending pending;
bool backedUp = false;
std::string backedKey;

Method* StaticM(Class* c, const char* name, int args) {
    if (!c) return nullptr;
    Method* m = il2::FindStaticMethod(c, name, args);
    if (!m) un::Missing((std::string(il2::ClassName(c)) + "." + name).c_str());
    return m;
}

Fld StaticF(Class* c, const char* name) {
    Fld f = c ? un::F(c, name) : Fld{};
    if (f && !f.isStatic) {
        LOG("structures: %s.%s is not static", il2::ClassName(c), name);
        return Fld{};
    }
    return f;
}

Fld InstanceF(Class* c, const char* name) {
    Fld f = c ? un::F(c, name) : Fld{};
    if (f && f.isStatic) {
        LOG("structures: %s.%s is static", il2::ClassName(c), name);
        return Fld{};
    }
    return f;
}

bool Live(Object* o) { return o && un::E.object && il2::IsSubclass(il2::ClassOf(o), un::E.object) && un::Alive(o); }

void Unpin(std::vector<uint32_t>& hs) {
    for (uint32_t h : hs) il2::Unpin(h);
    hs.clear();
}

void Finish() {
    il2::Unpin(pending.h);
    Unpin(pending.freed);
    pending = Pending{};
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
        fs::path root = fs::path(base) / L"save-backups" / (std::wstring(L"RemovePiece") + stamp);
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
        LOG("structures: the save could not be backed up, nothing was removed");
        Note("Could not back up your save, so nothing was removed");
        return false;
    }
    if (saved == Saved::Done) LOG("structures: save backed up to %s", Narrow(where).c_str());
    else LOG("structures: this game has no save yet, nothing to back up");
    if (saved == Saved::Done || key != "unsaved") {
        backedUp = true;
        backedKey = key;
    }
    return true;
}

bool View(const Ctx& c, Vec3& o, Vec3& d) {
    Object* tr = un::Static(R.lpCamStatic);
    if (!un::Alive(tr)) tr = un::Ref(c.player, R.lpCamTr);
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
    if (!ok || !o || !il2::IsSubclass(il2::ClassOf(o), un::E.component)) return nullptr;
    return un::Alive(o) ? o : nullptr;
}

Object* Looked(const Ctx& c) {
    Vec3 o, d;
    if (!View(c, o, d)) return nullptr;
    float gone = 0;
    for (int i = 0; i < kCasts; ++i) {
        float left = kReach - gone;
        if (left <= 0.05f) return nullptr;
        un::RayHit hit;
        if (!un::Raycast(o, d, left, hit, ~0, 1)) return nullptr;
        Object* col = FromId(hit.collider);
        Object* s = col ? un::CompInParent(col, R.structure) : nullptr;
        if (s) return s;
        bool mine = col && R.localPlayer && un::CompInParent(col, R.localPlayer);
        gone += hit.distance + kStep;
        if (!mine && gone > kSkin) return nullptr;
        o = un::Add(hit.point, un::Mul(d, kStep));
    }
    return nullptr;
}

std::string KindOf(Object* s) { return il2::ClassName(il2::ClassOf(s)); }

bool Placed(Object* s) {
    if (!Live(s)) return false;
    std::string k = KindOf(s);
    if (k.rfind("Fake", 0) == 0 || k == "TreeStructure") return false;
    return un::Val<uint32_t>(s, R.sId, 0) != 0;
}

std::string PieceName(Object* s) {
    std::string n = KindOf(s);
    const std::string tail = "Structure";
    if (n.size() > tail.size() && n.compare(n.size() - tail.size(), tail.size(), tail) == 0) n.resize(n.size() - tail.size());
    std::string out;
    for (size_t i = 0; i < n.size(); ++i) {
        unsigned char ch = (unsigned char)n[i];
        if (i > 0 && std::isupper(ch)) out += ' ';
        out += (char)std::tolower(ch);
    }
    size_t p = out.find("pilar");
    if (p != std::string::npos) out.replace(p, 5, "pillar");
    return out.empty() ? std::string("building piece") : out;
}

Object* Database() {
    Object* db = un::Static(R.dbInstance);
    if (!un::Alive(db) && un::E.findObjectOfType) db = un::FindOne(R.db);
    return un::Alive(db) ? db : nullptr;
}

std::vector<Object*> Holding(Object* s) {
    std::vector<Object*> out;
    Object* dict = un::Static(R.flSupporting);
    if (!dict) return out;
    for (const auto& e : il2::DictEntries(dict)) {
        if (e.first != s) continue;
        for (Object* x : il2::ListItems(e.second))
            if (x && x != s) out.push_back(x);
    }
    return out;
}

std::string Blocked(Object* s, const std::string& name) {
    if (R.loadingSave && un::CallBool(R.loadingSave, nullptr, {}, true)) return "Wait until the game has finished loading";
    Object* db = Database();
    if (!db) return "Building is not ready yet, try again in a moment";
    if (R.dbLocked && un::Val<uint8_t>(db, R.dbLocked, 1) != 0) return "Building is locked right now, try again in a moment";
    if (R.ignoring && un::CallBool(R.ignoring, nullptr, {}, true)) return "The game does not allow removing pieces right now";
    if (un::CallBool(R.screwLinked, nullptr, {s}, true)) return "Take off what is attached to the " + name + " first";
    if (un::CompInChildren(s, R.storage, true)) return "The " + name + " holds storage, take it down the normal way";
    if (un::CompInChildren(s, R.localPlayer, true)) return "Step off the " + name + " first";
    if (un::CompsInChildren(s, R.structure, true).size() > 1) return "Something else is built into the " + name + ", remove that first";
    return {};
}

void Relink(Object* s, const std::vector<uint32_t>& freed) {
    for (uint32_t h : freed) {
        Object* x = il2::Pinned(h);
        if (!Live(s) || !Live(x)) continue;
        bool ok = false;
        un::Call(R.link, nullptr, {s, x}, &ok);
        if (!ok) LOG("structures: a support link could not be put back");
    }
}

void Remove(const Ctx& c) {
    if (c.session == core::Session::Client) {
        Note("That only works when you host or play alone");
        return;
    }
    if (!c.inWorld || !c.player) {
        Note("Load a save first");
        return;
    }
    if (pending.active) {
        Note("Still removing the last piece");
        return;
    }
    Object* s = Looked(c);
    if (!Placed(s)) {
        Note("Look at a building piece first");
        return;
    }
    std::string name = PieceName(s);
    std::string why = Blocked(s, name);
    if (!why.empty()) {
        LOG("structures: %s not removed: %s", KindOf(s).c_str(), why.c_str());
        Note(why);
        return;
    }
    if (!EnsureBackup()) return;
    if (!Placed(s)) {
        Note("Look at a building piece first");
        return;
    }
    std::vector<uint32_t> freed;
    bool clean = true;
    for (Object* x : Holding(s)) {
        if (!Live(x)) continue;
        bool ok = false;
        un::Call(R.unlink, nullptr, {s, x}, &ok);
        freed.push_back(il2::Pin(x));
        if (!ok) {
            clean = false;
            break;
        }
    }
    if (clean)
        for (Object* x : Holding(s))
            if (Live(x)) {
                clean = false;
                break;
            }
    if (!clean) {
        Relink(s, freed);
        Unpin(freed);
        LOG("structures: %s keeps its support links (%s), nothing removed", KindOf(s).c_str(), il2::LastException().c_str());
        Note("Could not free the " + name + " from what rests on it, nothing was removed");
        return;
    }
    bool ok = false;
    un::Call(R.destroy, nullptr, {s}, &ok);
    if (!ok) {
        Relink(s, freed);
        Unpin(freed);
        LOG("structures: removing %s failed (%s)", KindOf(s).c_str(), il2::LastException().c_str());
        Note("Could not remove the " + name + ", nothing was changed");
        return;
    }
    LOG("structures: removing %s, %d pieces resting on it were kept standing", KindOf(s).c_str(), (int)freed.size());
    pending.h = il2::Pin(s);
    pending.freed = std::move(freed);
    pending.name = name;
    pending.since = c.now;
    pending.active = true;
}

void ResolveParts() {
    R.localPlayer = un::C(kSons, "TheForest.Utils", "LocalPlayer");
    R.lpCamStatic = StaticF(R.localPlayer, "<MainCamTr>k__BackingField");
    R.lpCamTr = InstanceF(R.localPlayer, "_mainCamTr");

    R.structure = un::C(kBuild, kNs, "Structure");
    R.sId = InstanceF(R.structure, "<InstanceID>k__BackingField");
    R.db = un::C(kBuild, kNs, "RuntimeStructureDatabase");
    Class* single = R.db ? il2::Parent(R.db) : nullptr;
    R.dbInstance = StaticF(single, "_instance");
    R.dbLocked = InstanceF(R.db, "<IsLocked>k__BackingField");
    if (R.dbLocked && il2::FieldTypeName(R.dbLocked.f) != "System.Boolean") R.dbLocked = Fld{};
    R.destroy = un::M(R.db, "DestroyStructure", std::vector<std::string>{kStructure});
    if (R.destroy && il2::IsInstance(R.destroy)) R.destroy = nullptr;
    R.ignoring = StaticM(R.db, "get_IgnoreDestruction", 0);
    R.loadingSave = StaticM(R.db, "get_IsLoadingSave", 0);

    R.freeLinks = un::C(kBuild, kNs, "FreeLinksManager");
    R.flSupporting = StaticF(R.freeLinks, "SupportingStructures");
    R.link = un::M(R.freeLinks, "Link", std::vector<std::string>{kIStructure, kIStructure});
    R.unlink = un::M(R.freeLinks, "Unlink", std::vector<std::string>{kIStructure, kIStructure});
    if (R.link && il2::IsInstance(R.link)) R.link = nullptr;
    if (R.unlink && il2::IsInstance(R.unlink)) R.unlink = nullptr;

    R.linker = un::C(kBuild, kNs, "FreeFormStructureLinkerManager");
    R.screwLinked = un::M(R.linker, "IsSupportingLinkedScrewStructures", std::vector<std::string>{kStructure});
    if (R.screwLinked && il2::IsInstance(R.screwLinked)) R.screwLinked = nullptr;
    R.storage = un::C(kSons, "Sons.Inventory", "StructureStorage");

    R.fromId = un::E.object ? il2::FindStaticMethod(un::E.object, "FindObjectFromInstanceID", 1) : nullptr;
    if (!R.fromId) un::Missing("Object.FindObjectFromInstanceID");

    R.setup = un::C("Sons.Gameplay.GameSetup", "Sons.Gameplay.GameSetup", "GameSetupManager");
    R.saves = un::C("Sons.Save", "Sons.Save", "SaveGameManager");
    R.coop = un::C("Sons.Multiplayer", "Sons.Multiplayer", "CoopSaveUtils");
    R.saveType = StaticM(R.setup, "GetSaveGameType", 0);
    R.gameId = StaticM(R.setup, "GetGameId", 0);
    R.slotForGuid = un::M(R.coop, "GetSaveIdForGuid", std::vector<std::string>{"Sons.Save.SaveGameType", "System.String"});
    R.slotFolder = un::M(R.saves, "GetSaveFolderForId", std::vector<std::string>{"Sons.Save.SaveGameType", "System.Int32"});
}

bool Resolve(std::string& err) {
    ResolveParts();
    bool view = R.lpCamStatic || R.lpCamTr || un::E.camMain;
    bool look = view && un::E.raycast && R.fromId && R.structure && un::E.compGetComponentInParent;
    bool db = R.sId && R.db && (R.dbInstance || un::E.findObjectOfType) && R.destroy;
    bool links = R.flSupporting && R.link && R.unlink;
    bool guards = R.screwLinked && R.storage && R.localPlayer && un::E.compGetComponentInChildren && un::E.compGetComponentsInChildren;
    bool backup = R.saveType && R.gameId && R.slotForGuid && R.slotFolder;
    canRemove = look && db && links && guards && backup;
    LOG("structures parts: look %d, database %d (locked flag %d, ignore flag %d, loading flag %d), free links %d, guards %d, backup %d",
        look, db, R.dbLocked ? 1 : 0, R.ignoring ? 1 : 0, R.loadingSave ? 1 : 0, links, guards, backup);
    if (!canRemove) {
        err = "the game's building functions were not found";
        return false;
    }
    return true;
}

bool Supported(const std::string& id) { return id == "remove_piece" && canRemove; }

void Tick(const Ctx& c) {
    if (!pending.active) return;
    if (!c.inWorld) {
        Finish();
        return;
    }
    Object* s = il2::Pinned(pending.h);
    if (!Live(s)) {
        LOG("structures: %s removed", pending.name.c_str());
        Note("Removed " + pending.name);
        Finish();
        return;
    }
    if (c.now - pending.since < kGiveUp) return;
    LOG("structures: %s was still there after %.0f s", pending.name.c_str(), kGiveUp);
    Note("Could not remove the " + pending.name + ", it is still there");
    Finish();
}

bool Action(const std::string& id, const Ctx& c) {
    if (id != "remove_piece") return false;
    if (canRemove) Remove(c);
    return true;
}

void Release(const Ctx&) { Finish(); }

}

const Group& StructuresGroup() {
    static Group g{"Structures", &Resolve, &Supported, &Tick, &Action, &Release, nullptr, nullptr};
    return g;
}

}
