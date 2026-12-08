#include "game/internal.h"
#include "ingame/log.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <array>
#include <cstdlib>
#include <future>

namespace bl3 {

namespace {

const wchar_t* kReason = L"FathomMenu";
const int kMaxLevel = 72;

void* CoreLib() { return Lib("GbxGameSystemCoreBlueprintLibrary"); }

bool LockCall(const char* func, void* actor) {
    ue::Call c(CoreLib(), func);
    c.Set("Reason", ue::MakeName(kReason)).Set<void*>("Actor", actor);
    return c.Run();
}

bool SetTargetable(void* actor, bool targetable) {
    ue::Call c(CoreLib(), "ResourceLockTargetable");
    c.Set("Reason", ue::MakeName(kReason)).Set<void*>("Actor", actor).SetBool("bTargetable", targetable);
    return c.Run();
}

struct Applied {
    ue::FWeak pawn;
    bool active = false;
    void* Get() const { return ue::WeakGet(pawn); }
};

Applied god, demigod, hidden;
std::vector<Tracked> xpScale;
bool selfDamageOff = false;
ue::FWeak selfGlobals;
float savedSelfConst = 0.0f, savedSelfScale = 1.0f;

struct LevelJob {
    bool active = false;
    int target = 0;
    int tries = 0;
    double next = 0;
} levelJob;

void* DamageGlobals() {
    static double retry = 0;
    void* d = ue::WeakGet(selfGlobals);
    if (d || st.time < retry) return d;
    d = ue::FindFirstOf(Cls("DamageGlobalsData"));
    if (d) selfGlobals = ue::MakeWeak(d);
    else retry = st.time + 5.0;
    return d;
}

void* Balance() { return st.pawn ? ue::Ptr(st.pawn, "PlayerBalanceComponent") : nullptr; }

void* Inventory() { return st.pawn ? ue::Ptr(st.pawn, "OakCharacterInventory") : nullptr; }

void ToggleLock(Applied& a, bool want, const char* lockFn, const char* unlockFn) {
    void* cur = a.Get();
    if (a.active && (!want || cur != st.pawn)) {
        if (cur) LockCall(unlockFn, cur);
        a.active = false;
        a.pawn = {};
    }
    if (want && !a.active && st.pawn) {
        if (LockCall(lockFn, st.pawn)) {
            a.active = true;
            a.pawn = ue::MakeWeak(st.pawn);
        }
    }
}

void ToggleHidden(bool want) {
    void* cur = hidden.Get();
    if (hidden.active && (!want || cur != st.pawn)) {
        if (cur) SetTargetable(cur, true);
        hidden.active = false;
        hidden.pawn = {};
    }
    if (want && !hidden.active && st.pawn) {
        if (SetTargetable(st.pawn, false)) {
            hidden.active = true;
            hidden.pawn = ue::MakeWeak(st.pawn);
        }
    }
}

void RefillHealth() {
    void* d = DamageComp(st.pawn);
    if (!d) return;
    ue::Call mx(d, "GetMaxHealth"), cur(d, "GetCurrentHealth");
    if (!mx.Run() || !cur.Run()) return;
    float m = mx.Get<float>("ReturnValue"), c = cur.Get<float>("ReturnValue");
    if (m > 0 && c < m) {
        ue::Call set(d, "SetCurrentHealth");
        set.Set("NewCurrentHealth", m);
        set.Run();
    }
}

void RefillShield() {
    void* d = DamageComp(st.pawn);
    if (!d) return;
    ue::Call mx(d, "GetMaxShield"), cur(d, "GetCurrentShield");
    if (!mx.Run() || !cur.Run()) return;
    float m = mx.Get<float>("ReturnValue"), c = cur.Get<float>("ReturnValue");
    if (m > 0 && c < m) {
        ue::Call set(d, "SetCurrentShield");
        set.Set("NewCurrentShield", m);
        set.Run();
    }
}

void SelfDamage(bool want) {
    if (want == selfDamageOff) return;
    void* g = want ? DamageGlobals() : ue::WeakGet(selfGlobals);
    if (!g && !want) {
        selfDamageOff = false;
        return;
    }
    ue::Prop p = g ? ue::FindProp(ue::ClassOf(g), "DefaultInstigatorSelfDamageScale") : ue::Prop{};
    if (!p) return;
    if (want && !selfDamageOff) {
        savedSelfConst = ue::At<float>(g, p.offset);
        savedSelfScale = ue::At<float>(g, p.offset + 0x30);
        ue::Put<float>(g, p.offset, 0.0f);
        ue::Put<float>(g, p.offset + 0x30, 0.0f);
        selfDamageOff = true;
    } else if (!want && selfDamageOff) {
        ue::Put<float>(g, p.offset, savedSelfConst);
        ue::Put<float>(g, p.offset + 0x30, savedSelfScale);
        selfDamageOff = false;
    }
}

int ExperienceFor(int level) {
    void* g = Globals();
    void* eg = g ? ue::Ptr(g, "ExperienceGlobals") : nullptr;
    ue::Prop p = eg ? ue::FindProp(ue::ClassOf(eg), "PlayerExperienceFormula") : ue::Prop{};
    if (!p) return -1;
    float mul = ue::At<float>(eg, p.offset), pw = ue::At<float>(eg, p.offset + 4), add = ue::At<float>(eg, p.offset + 8);
    if (mul <= 0 || pw <= 0 || pw > 10) return -1;
    double xp = (double)mul * std::pow((double)level, (double)pw) + add;
    return xp < 0 ? 0 : (int)std::ceil(xp);
}

int CurrentLevel() {
    void* b = Balance();
    ue::Call c(b, "GetExperienceLevel");
    return c.Run() ? c.Get<int32_t>("ReturnValue") : -1;
}

void AddXp(int amount) {
    void* b = Balance();
    if (!b || amount <= 0) return;
    ue::Call c(b, "AddExperience");
    c.Set<int32_t>("Amount", amount).Set<uint8_t>("Type", 0).Set<uint8_t>("Source", 0);
    c.Run();
}

void StepLevelJob() {
    if (!levelJob.active || st.time < levelJob.next) return;
    levelJob.next = st.time + 0.4;
    int lvl = CurrentLevel();
    if (lvl < 0) {
        levelJob.active = false;
        Note("Could not read your level");
        return;
    }
    if (lvl >= levelJob.target) {
        levelJob.active = false;
        Note("You are now level " + std::to_string(lvl));
        return;
    }
    if (++levelJob.tries > 12) {
        levelJob.active = false;
        Note("Stopped at level " + std::to_string(lvl));
        return;
    }
    void* b = Balance();
    int xp = ue::GetInt(b, "Experience", -1);
    int need = ExperienceFor(levelJob.target);
    if (xp < 0 || need < 0) {
        levelJob.active = false;
        Note("Could not read your XP");
        return;
    }
    float scale = 1.0f;
    ue::Prop sp = ue::FindProp(ue::ClassOf(b), "AllExperienceScale");
    if (sp) scale = ue::At<float>(b, sp.offset + 4);
    if (!(scale > 0.0001f) || scale > 1000.0f) scale = 1.0f;
    int add = need - xp;
    if (add <= 0) add = 2 + levelJob.tries;
    AddXp((int)std::ceil(add / scale));
}

bool ParseAmount(const std::vector<std::string>& in, long long& out) {
    if (in.empty()) return false;
    std::string s;
    for (char c : in[0]) {
        if (c == '-' || c == '.') return false;
        if (c >= '0' && c <= '9') s.push_back(c);
    }
    if (s.empty() || s.size() > 12) return false;
    out = std::atoll(s.c_str());
    return true;
}

int CategoryQuantity(void* inv, void* cat) {
    ue::Call c(inv, "GetCategoryItemQuantity");
    c.Set<void*>("ItemCategory", cat);
    return c.Run() ? c.Get<int32_t>("ReturnValue") : -1;
}

bool AddToCategory(void* inv, void* cat, int amount) {
    ue::Call c(inv, "AddOrUpdateCategoryOnly");
    c.Set<void*>("ItemCategory", cat).Set<int32_t>("Quantity", amount);
    return c.Run();
}

void Added(const char* label, int before, int after, bool capped, long long cap) {
    std::string s = std::string(label) + ": added " + std::to_string(after - before) + ", you now have " + std::to_string(after);
    if (capped) s += ". The menu stops at " + std::to_string(cap);
    Note(s);
}

bool Full(const char* label, long long before, long long cap) {
    if (before < cap) return false;
    Note(std::string(label) + ": you already have " + std::to_string(before) + ", the menu stops at " + std::to_string(cap));
    return true;
}

void ApplyBackpackCurrency(void* cat, const char* label, long long add, long long cap) {
    void* inv = Inventory();
    if (!inv) {
        Note(std::string(label) + ": not found in the game");
        return;
    }
    int before = CategoryQuantity(inv, cat);
    if (before < 0) {
        Note(std::string(label) + ": could not read the amount");
        return;
    }
    if (Full(label, before, cap)) return;
    int change = (int)std::min(add, cap - before);
    if (!AddToCategory(inv, cat, change)) {
        Note(std::string(label) + ": the game refused the change");
        return;
    }
    int after = CategoryQuantity(inv, cat);
    LOG("%s: %d -> %d (added %d of %lld)", label, before, after, change, add);
    Added(label, before, after, change < add, cap);
}

struct PremiumStore {
    int state = 0;
    std::future<void*> scan;
    void* add = nullptr;
    int list = -1;
};
PremiumStore premium;

bool CallPremiumAdd(void* fn, void* pc, int32_t amount, void* cat) {
    using AddFn = void(__fastcall*)(void*, int32_t, void*);
    __try {
        ((AddFn)fn)(pc, amount, cat);
        return true;
    } __except (1) {
        return false;
    }
}

void StartPremiumScan() {
    premium.add = nullptr;
    premium.list = -1;
    premium.state = 3;
    void* pcCls = Cls("OakPlayerController");
    ue::Prop mgr = pcCls ? ue::FindProp(pcCls, "PremiumCurrencyManager") : ue::Prop{};
    void* mgrStruct = Cls("PremiumCurrencyManager");
    void* dataStruct = Cls("PremiumCurrencyData");
    ue::Prop list = mgrStruct ? ue::FindProp(mgrStruct, "Currencies") : ue::Prop{};
    ue::Prop data = dataStruct ? ue::FindProp(dataStruct, "CategoryData") : ue::Prop{};
    void* catCls = Cls("GbxInventoryCategoryData");
    ue::Prop flag = catCls ? ue::FindProp(catCls, "bIsPremiumCurrencyCategory") : ue::Prop{};
    int size = dataStruct ? ue::StructSize(dataStruct) : 0;
    void* cdo = pcCls ? Lib("OakPlayerController") : nullptr;
    if (!mgr || !list || !data || !flag || !cdo || size != 0x10 || data.offset != 0 || flag.offset >= 0x80 || mgr.offset < 0x80) {
        LOG("keys: key store layout not as expected (manager %d, list %d, size 0x%X, flag %d)", mgr.offset, list.offset, size, flag.offset);
        return;
    }
    std::array<int16_t, 29> pat = {0x49, 0x8B, 0xC0, 0x4D, 0x85, 0xC0, 0x74, -1, 0x41, 0x80, 0x78, (int16_t)flag.offset, 0x00, 0x74, -1,
                                   0x44, 0x8B, 0xC2, 0x48, 0x81, 0xC1, 0,    0,    0,    0,    0x48, 0x8B, 0xD0, 0xE9};
    for (int i = 0; i < 4; ++i) pat[21 + i] = (int16_t)((mgr.offset >> (8 * i)) & 0xFF);
    premium.list = mgr.offset + list.offset;
    premium.state = 1;
    premium.scan = std::async(std::launch::async, [pat, cdo]() -> void* {
        void* fn = ue::FindCodeUnique(pat.data(), (int)pat.size());
        return fn && ue::VtableHas(cdo, fn, 1600) ? fn : nullptr;
    });
}

void PollPremium() {
    if (premium.state != 1 || premium.scan.wait_for(std::chrono::seconds(0)) != std::future_status::ready) return;
    premium.add = premium.scan.get();
    premium.state = premium.add ? 2 : 3;
    if (premium.add) {
        LOG("keys: key store found, add code at %p", premium.add);
        return;
    }
    LOG("keys: the game's own add-keys code was not found");
    Ready("golden_keys", false, "Not found in this version of the game");
    Ready("diamond_keys", false, "Not found in this version of the game");
}

uint8_t* PremiumEntry(void* cat) {
    auto arr = ue::At<ue::TArray<uint8_t>>(st.pc, premium.list);
    for (int i = 0; arr.data && i < arr.num && i < 64; ++i) {
        uint8_t* e = arr.data + (size_t)i * 0x10;
        if (ue::At<void*>(e, 0) == cat) return e;
    }
    return nullptr;
}

void ApplyKeys(void* cat, const char* label, long long add, long long cap) {
    if (!st.pc || premium.state != 2) {
        Note(std::string(label) + ": could not find where the game keeps them");
        return;
    }
    uint8_t* e = PremiumEntry(cat);
    int before = e ? ue::At<int32_t>(e, 8) : 0;
    if (Full(label, before, cap)) return;
    int change = (int)std::min(add, cap - before);
    bool ok = CallPremiumAdd(premium.add, st.pc, (int32_t)change, cat);
    e = PremiumEntry(cat);
    int after = e ? ue::At<int32_t>(e, 8) : 0;
    if (!ok && e) {
        ue::Put<int32_t>(e, 8, before);
        after = before;
    }
    int shown = CategoryQuantity(Inventory(), cat);
    LOG("%s: %d -> %d (added %d of %lld, call %s, the game shows %d)", label, before, after, change, add, ok ? "ok" : "crashed", shown);
    if (!ok) {
        Note(std::string(label) + ": the game refused the change");
        return;
    }
    Added(label, before, after, change < add, cap);
}

struct SkillCheck {
    bool active = false;
    int before = 0;
    bool capped = false;
    double at = 0;
} skillCheck;

void* AbilityTree() {
    void* mgr = st.pawn ? ue::Ptr(st.pawn, "PlayerAbilityManagerComponent") : nullptr;
    void* tree = ue::Alive(mgr) ? ue::Ptr(mgr, "PlayerAbilityTree") : nullptr;
    return ue::Alive(tree) ? tree : nullptr;
}

void ApplySkillPoints(const char* label, long long add, long long cap) {
    void* tree = AbilityTree();
    ue::Prop pp = tree ? ue::FindProp(ue::ClassOf(tree), "AbilityPoints") : ue::Prop{};
    if (!tree || !pp) {
        Note(std::string(label) + ": your skill tree is not loaded yet");
        return;
    }
    int before = ue::Read<int32_t>(tree, pp);
    if (before < 0) {
        Note(std::string(label) + ": could not read your skill points");
        return;
    }
    if (Full(label, before, cap)) return;
    int change = (int)std::min(add, cap - before);
    ue::Call c(tree, "GiveAbilityPoints");
    c.Set<int32_t>("Points", change);
    bool ran = c.Run();
    int after = ue::Read<int32_t>(tree, pp);
    LOG("%s: %d -> %d (added %d of %lld, call %s)", label, before, after, change, add, ran ? "ok" : "failed");
    if (!ran) {
        Note(std::string(label) + ": the game refused the change");
        return;
    }
    if (after <= before) {
        skillCheck = {true, before, change < add, st.time + 1.0};
        return;
    }
    Added(label, before, after, change < add, cap);
}

void CheckSkillPoints() {
    if (!skillCheck.active || st.time < skillCheck.at) return;
    skillCheck.active = false;
    void* tree = AbilityTree();
    ue::Prop pp = tree ? ue::FindProp(ue::ClassOf(tree), "AbilityPoints") : ue::Prop{};
    int after = pp ? ue::Read<int32_t>(tree, pp) : -1;
    LOG("Skill points: %d a second later", after);
    if (after <= skillCheck.before) {
        Note("Skill points: the game refused the change");
        return;
    }
    Added("Skill points", skillCheck.before, after, skillCheck.capped, 999ll);
}

enum class Job { Backpack, Keys, Skill };

struct CurrencyJob {
    const char* catProp;
    const char* label;
    Job kind;
    long long add, cap;
    std::shared_future<std::string> backup;
};
std::vector<CurrencyJob> currencyJobs;
std::shared_future<std::string> runningBackup;
std::string lastBackup;
double lastBackupAt = -100;

std::shared_future<std::string> SharedBackup() {
    if (runningBackup.valid() && runningBackup.wait_for(std::chrono::seconds(0)) != std::future_status::ready) return runningBackup;
    if (!lastBackup.empty() && st.time >= lastBackupAt && st.time - lastBackupAt < 10.0) {
        std::promise<std::string> done;
        done.set_value(lastBackup);
        return done.get_future().share();
    }
    runningBackup = std::async(std::launch::async, [] { return BackupNow(); }).share();
    return runningBackup;
}

void ApplyCurrency(const CurrencyJob& j) {
    if (j.kind == Job::Skill) {
        ApplySkillPoints(j.label, j.add, j.cap);
        return;
    }
    void* gg = GameplayGlobals();
    void* cat = gg ? ue::Ptr(gg, j.catProp) : nullptr;
    if (!cat) {
        Note(std::string(j.label) + ": not found in the game");
        return;
    }
    if (j.kind == Job::Keys) ApplyKeys(cat, j.label, j.add, j.cap);
    else ApplyBackpackCurrency(cat, j.label, j.add, j.cap);
}

void SubmitCurrency(const char* id, const char* catProp, const char* label, Job kind, long long cap) {
    std::vector<std::string> in;
    if (!Submitted(id, in)) return;
    long long asked = 0;
    if (!ParseAmount(in, asked) || asked <= 0) {
        Note(std::string(label) + ": type a whole number above 0, then press Add");
        return;
    }
    long long add = std::min(asked, cap);
    for (CurrencyJob& j : currencyJobs)
        if (j.label == label) {
            j.add = std::min(j.add + add, cap);
            return;
        }
    currencyJobs.push_back({catProp, label, kind, add, cap, SharedBackup()});
    if (currencyJobs.back().backup.wait_for(std::chrono::seconds(0)) != std::future_status::ready) Note("Backing up your saves first...");
}

void PumpCurrency() {
    PollPremium();
    for (auto it = currencyJobs.begin(); it != currencyJobs.end();) {
        bool waiting = it->backup.wait_for(std::chrono::seconds(0)) != std::future_status::ready || (it->kind == Job::Keys && premium.state == 1);
        if (waiting) {
            ++it;
            continue;
        }
        std::string path = it->backup.get();
        if (st.guest) {
            Note(std::string("Adding ") + it->label + " only works as host, nothing was changed");
        } else if (path.empty()) {
            Note(std::string("Save backup failed, so ") + it->label + " stayed the same");
        } else {
            if (path != lastBackup) {
                lastBackup = path;
                lastBackupAt = st.time;
            }
            ApplyCurrency(*it);
        }
        it = currencyJobs.erase(it);
    }
}

}

bool PlayerBusy() {
    auto running = [](const auto& f) { return f.valid() && f.wait_for(std::chrono::seconds(0)) != std::future_status::ready; };
    return running(runningBackup) || running(premium.scan);
}

void PlayerInit() {
    bool lib = HasFunc("GbxGameSystemCoreBlueprintLibrary", "ResourceLockGod") && HasFunc("GbxGameSystemCoreBlueprintLibrary", "ResourceUnlockGod");
    bool demi = HasFunc("GbxGameSystemCoreBlueprintLibrary", "ResourceLockDemigod") && HasFunc("GbxGameSystemCoreBlueprintLibrary", "ResourceUnlockDemigod");
    bool health = HasFunc("DamageComponent", "SetCurrentHealth") && HasFunc("DamageComponent", "GetMaxHealth");
    bool shield = HasFunc("DamageComponent", "SetCurrentShield") && HasFunc("DamageComponent", "GetMaxShield");
    Ready("god_mode", lib);
    Ready("unlimited_health", demi && health);
    Ready("heal_health", health);
    Ready("unlimited_shield", shield);
    Ready("restore_shield", shield);
    Ready("no_self_damage", Has("DamageGlobalsData", "DefaultInstigatorSelfDamageScale"));
    Ready("invisibility", HasFunc("GbxGameSystemCoreBlueprintLibrary", "ResourceLockTargetable"));
    Ready("mega_xp", Has("PlayerBalanceStateComponent", "AllExperienceScale"));
    bool level = HasFunc("PlayerBalanceStateComponent", "AddExperience") && HasFunc("BalanceStateComponent", "GetExperienceLevel") &&
                 Has("ExperienceGlobals", "PlayerExperienceFormula") && Has("OakGlobalsData", "ExperienceGlobals");
    Ready("add_levels", level);
    Ready("add_levels_apply", level);
    Ready("skill_points", Has("OakCharacter_Player", "PlayerAbilityManagerComponent") && Has("OakPlayerAbilityManagerComponent", "PlayerAbilityTree") &&
                              Has("OakPlayerAbilityTree", "AbilityPoints") && HasFunc("OakPlayerAbilityTree", "GiveAbilityPoints"));
    bool cur = HasFunc("InventoryListComponent", "AddOrUpdateCategoryOnly") && HasFunc("InventoryListComponent", "GetCategoryItemQuantity");
    Ready("money", cur && Has("GameplayGlobals", "CreditsInventoryType"));
    Ready("eridium", cur && Has("GameplayGlobals", "EridiumInventoryType"));
    bool keys = HasFunc("InventoryListComponent", "GetCategoryItemQuantity") && Has("OakPlayerController", "PremiumCurrencyManager") &&
                Has("PremiumCurrencyManager", "Currencies") && Has("GbxInventoryCategoryData", "bIsPremiumCurrencyCategory");
    if (keys) StartPremiumScan();
    keys = keys && premium.state == 1;
    Ready("golden_keys", keys && Has("GameplayGlobals", "GoldenKeyInventoryType"));
    Ready("diamond_keys", keys && Has("GameplayGlobals", "DiamondKeyInventoryType"));
}

void PlayerTick() {
    ToggleLock(god, On("god_mode"), "ResourceLockGod", "ResourceUnlockGod");
    ToggleLock(demigod, On("unlimited_health"), "ResourceLockDemigod", "ResourceUnlockDemigod");
    if (On("unlimited_health")) RefillHealth();
    if (On("unlimited_shield")) RefillShield();
    if (Pressed("heal_health")) {
        RefillHealth();
        Note("Health restored");
    }
    if (Pressed("restore_shield")) {
        RefillShield();
        Note("Shield restored");
    }
    SelfDamage((On("no_self_damage") || On("one_hit_kill") || Value("damage_mult") > 1.001f) && !st.guest);
    ToggleHidden(On("invisibility") && !st.guest);
    float m = Value("mega_xp");
    void* b = Balance();
    if (m > 1.001f && b) ScaleAttr(xpScale, b, "AllExperienceScale", m);
    else if (!xpScale.empty()) RestoreAttrs(xpScale);
    if (Pressed("add_levels_apply")) {
        int add = std::clamp((int)std::lround(Value("add_levels")), 1, kMaxLevel - 1);
        int lvl = CurrentLevel();
        bool more = levelJob.active;
        int from = more ? std::max(lvl, levelJob.target) : lvl;
        if (lvl < 0) {
            Note("Could not read your level");
        } else if (from >= kMaxLevel) {
            Note(more ? "Already going up to level " + std::to_string(kMaxLevel) + ", the highest level"
                      : "You are already level " + std::to_string(lvl) + ", the highest level");
        } else {
            int target = std::min(from + add, kMaxLevel);
            levelJob = {};
            levelJob.active = true;
            levelJob.target = target;
            levelJob.next = st.time;
            if (more) Note("Going up to level " + std::to_string(target) + " now");
            else
                Note("Adding " + std::to_string(target - lvl) + (target - lvl == 1 ? " level" : " levels") + ", from level " + std::to_string(lvl) +
                     " to " + std::to_string(target));
        }
    }
    StepLevelJob();
    SubmitCurrency("money", "CreditsInventoryType", "Money", Job::Backpack, 1000000000ll);
    SubmitCurrency("eridium", "EridiumInventoryType", "Eridium", Job::Backpack, 1000000000ll);
    SubmitCurrency("golden_keys", "GoldenKeyInventoryType", "Golden keys", Job::Keys, 999ll);
    SubmitCurrency("diamond_keys", "DiamondKeyInventoryType", "Diamond keys", Job::Keys, 999ll);
    SubmitCurrency("skill_points", "", "Skill points", Job::Skill, 999ll);
    PumpCurrency();
    CheckSkillPoints();
}

void PlayerOff() {
    ToggleLock(god, false, "ResourceLockGod", "ResourceUnlockGod");
    ToggleLock(demigod, false, "ResourceLockDemigod", "ResourceUnlockDemigod");
    SelfDamage(false);
    ToggleHidden(false);
    if (!xpScale.empty()) RestoreAttrs(xpScale);
    levelJob.active = false;
    skillCheck.active = false;
}

}
