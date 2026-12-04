#include "game/hooks.h"
#include "game/internal.h"
#include "game/native.h"
#include "game/tweak.h"
#include "ingame/log.h"
#include <algorithm>
#include <atomic>
#include <cmath>
#include <string>

namespace cp {

namespace {

constexpr int kAdd = 0;
constexpr int64_t kMoneyCap = 999999999;
constexpr int32_t kComponentStock = 999;
constexpr int kPerkLevels = 227;
const char* kComponents[] = {"Items.QuickHackUncommonMaterial1", "Items.QuickHackRareMaterial1", "Items.QuickHackEpicMaterial1",
                             "Items.QuickHackLegendaryMaterial1"};
const char* kAttributes[] = {"Strength", "Reflexes", "TechnicalAbility", "Intelligence", "Cool"};

struct Skill {
    const char* id;
    const char* type;
    const char* label;
};

const Skill kSkills[] = {
    {"add_level", "Level", "Player level"},
    {"add_street_cred", "StreetCred", "Street Cred"},
    {"add_headhunter", "CoolSkill", "Headhunter"},
    {"add_netrunner", "IntelligenceSkill", "Netrunner"},
    {"add_shinobi", "ReflexesSkill", "Shinobi"},
    {"add_solo", "StrengthSkill", "Solo"},
    {"add_engineer", "TechnicalAbilitySkill", "Engineer"},
};

std::atomic<void*> gPlayer{nullptr};
std::atomic<bool> gXp{false}, gComp{false};
std::atomic<float> gXpK{1.0f};
std::atomic<void*> gAddExp{nullptr}, gCombatExp{nullptr};
uint64_t compIds[4]{};
native::Hook queueHook{"QueueRequest"};
native::Hook removeTdbHook{"RemoveItemByTDBID"};
ModSet& capacity = *new ModSet;
double capacityTried = -100;
int32_t given[4]{};
int32_t base[4]{};
bool compOn = false;
double compCheck = 0;
bool xpFailed = false;
bool xpBacked = false;
bool compHookFailed = false;

std::string Num(int64_t v) {
    std::string s = std::to_string(v < 0 ? -v : v);
    for (int i = (int)s.size() - 3; i > 0; i -= 3) s.insert((size_t)i, ",");
    return v < 0 ? "-" + s : s;
}

bool Amount(const std::string& text, int64_t& out) {
    out = 0;
    bool any = false;
    for (char c : text) {
        if (c < '0' || c > '9') continue;
        any = true;
        if (out < 100000000000LL) out = out * 10 + (c - '0');
    }
    return any && out > 0;
}

bool Backup(const char* id) {
    if (BackupOnce()) return true;
    Result(id, "Your saves could not be backed up, so nothing was changed");
    return false;
}

red::Value Who(void* fn, int index) { return red::Wrap(st.player, red::ParamType(fn, index)); }

red::Value ItemId(const char* tdb) {
    void* fn = M("ItemID", "FromTDBID", 1);
    uint64_t id = red::Tweak(tdb);
    return fn ? red::CallV(fn, nullptr, {red::A(id)}) : red::Value();
}

int32_t Quantity(const red::Value& item) {
    void* ts = GameSystem("GetTransactionSystem");
    void* fn = M("gameTransactionSystem", "GetItemQuantity", 2);
    if (!ts || !fn || !item.valid()) return -1;
    red::Value who = Who(fn, 0);
    red::Value r;
    if (!who.valid() || !red::Call(fn, ts, {red::A(who), red::A(item)}, &r)) return -1;
    return r.Get<int32_t>();
}

bool Give(const red::Value& item, int32_t n) {
    void* ts = GameSystem("GetTransactionSystem");
    void* fn = M("gameTransactionSystem", "GiveItem", 4);
    if (!ts || !fn || !item.valid() || n <= 0) return false;
    red::Value who = Who(fn, 0);
    red::Value ok;
    return who.valid() && red::Call(fn, ts, {red::A(who), red::A(item), red::N(n), red::Null()}, &ok) && ok.Get<bool>();
}

bool Take(const red::Value& item, int32_t n) {
    void* ts = GameSystem("GetTransactionSystem");
    void* fn = M("gameTransactionSystem", "RemoveItem", 3);
    if (!ts || !fn || !item.valid() || n <= 0) return false;
    red::Value who = Who(fn, 0);
    red::Value ok;
    return who.valid() && red::Call(fn, ts, {red::A(who), red::A(item), red::N(n)}, &ok) && ok.Get<bool>();
}

red::Value DevData() {
    void* fn = M("PlayerDevelopmentSystem", "GetData", 1);
    if (!fn || !st.player) return red::Value();
    red::Value who = Who(fn, 0);
    return who.valid() ? red::CallV(fn, nullptr, {red::A(who)}) : red::Value();
}

bool DevInt(void* pdd, const char* name, int64_t arg, int32_t& out) {
    void* fn = M("PlayerDevelopmentData", name, 1);
    red::Value r;
    if (!fn || !pdd || !red::Call(fn, pdd, {red::N(arg)}, &r)) return false;
    out = r.Get<int32_t>();
    return true;
}

int32_t DevPoints(void* pdd, const char* type) {
    int32_t v = 0;
    DevInt(pdd, "GetDevPoints", E("gamedataDevelopmentPointType", type), v);
    return v;
}

int32_t SpentPoints(void* pdd, const char* type) {
    void* arrType = red::FieldType(pdd, "m_devPoints");
    void* field = red::Field(pdd, "m_devPoints");
    void* elemType = red::Inner(arrType);
    uint32_t es = red::SizeOf(elemType);
    if (!field || !es) return -1;
    struct Arr {
        uint8_t* entries;
        uint32_t cap;
        uint32_t size;
    }* arr = (Arr*)field;
    int64_t want = E("gamedataDevelopmentPointType", type);
    for (uint32_t i = 0; arr->entries && i < arr->size && i < 16; ++i) {
        uint8_t* e = arr->entries + (size_t)i * es;
        void* t = StructField("SDevelopmentPoints", e, "type");
        void* s = StructField("SDevelopmentPoints", e, "spent");
        if (t && s && *(uint8_t*)t == (uint8_t)want) return *(int32_t*)s;
    }
    return -1;
}

void RefreshUi(void* pdd) {
    void* fn = M("PlayerDevelopmentData", "UpdateUIBB", 0);
    if (fn && pdd) red::Call(fn, pdd, {});
}

void AddMoney(int64_t n) {
    red::Value money = ItemId("Items.money");
    int32_t cur = Quantity(money);
    if (cur < 0) {
        Result("add_money", "Could not read your money");
        return;
    }
    int64_t room = kMoneyCap - cur;
    if (room <= 0) {
        Result("add_money", "You already have the most money the game can safely hold (" + Num(kMoneyCap) + ")");
        return;
    }
    int64_t add = std::min(n, room);
    if (!Backup("add_money")) return;
    if (!Give(money, (int32_t)add)) {
        Result("add_money", "The game did not accept the money");
        return;
    }
    int32_t after = Quantity(money);
    std::string text = "Added " + Num(after - cur) + " eurodollars. You now have " + Num(after);
    if (add < n) text += " (the most the game can safely hold)";
    Result("add_money", text);
    LOG("money %d -> %d (asked %lld)", cur, after, (long long)n);
}

void AddSkill(const Skill& s, int64_t n) {
    red::Value data = DevData();
    void* pdd = data.Object();
    int64_t type = E("gamedataProficiencyType", s.type);
    void* setLevel = M("PlayerDevelopmentData", "SetLevel", 4);
    int32_t cur = 0, max = 0;
    if (!pdd || type < 0 || !setLevel || !DevInt(pdd, "GetProficiencyLevel", type, cur) ||
        !DevInt(pdd, "GetProficiencyAbsoluteMaxLevel", type, max) || max <= 0) {
        Result(s.id, "Could not reach your character's levels");
        return;
    }
    if (cur >= max) {
        Result(s.id, std::string(s.label) + " is already at the highest level (" + std::to_string(max) + ")");
        return;
    }
    int32_t tgt = (int32_t)std::min<int64_t>(cur + n, max);
    if (!Backup(s.id)) return;
    int32_t perksBefore = DevPoints(pdd, "Primary"), attrBefore = DevPoints(pdd, "Attribute");
    int64_t reason = E("telemetryLevelGainReason", "Gameplay");
    red::Call(setLevel, pdd, {red::N(type), red::N(tgt), red::N(reason < 0 ? 1 : reason), red::N(0)});
    int32_t after = cur;
    DevInt(pdd, "GetProficiencyLevel", type, after);
    RefreshUi(pdd);
    if (after <= cur) {
        Result(s.id, std::string("The game did not raise ") + s.label);
        LOG("%s stayed at %d (wanted %d)", s.label, cur, tgt);
        return;
    }
    std::string text = std::string(s.label) + " went from " + std::to_string(cur) + " to " + std::to_string(after);
    if (tgt < cur + n) text += " (the highest level)";
    int32_t perks = DevPoints(pdd, "Primary") - perksBefore, attrs = DevPoints(pdd, "Attribute") - attrBefore;
    if (perks > 0 || attrs > 0) text += ". You got " + std::to_string(perks) + " perk and " + std::to_string(attrs) + " attribute points";
    Result(s.id, text);
    LOG("%s %d -> %d (asked +%lld), perk points +%d, attribute points +%d", s.label, cur, after, (long long)n, perks, attrs);
}

bool AddPoints(void* pdd, int32_t amount, const char* type) {
    void* fn = M("PlayerDevelopmentData", "AddDevelopmentPoints", 2);
    if (!fn || !pdd) return false;
    bool ok = red::Call(fn, pdd, {red::N(amount), red::N(E("gamedataDevelopmentPointType", type))});
    RefreshUi(pdd);
    return ok;
}

void AddAttributePoints(int64_t n) {
    red::Value data = DevData();
    void* pdd = data.Object();
    if (!pdd) {
        Result("add_attribute_points", "Could not reach your character's points");
        return;
    }
    void* sds = GameSystem("GetStatsDataSystem");
    void* curve = M("gameStatsDataSystem", "GetValueFromCurve", 4);
    uint64_t curveSet = CN("player_attributeLevelToCostIncrease");
    int64_t need = 0;
    for (const char* a : kAttributes) {
        int cur = (int)std::lround(StatValue(st.player, a));
        if (cur < 1) {
            Result("add_attribute_points", "Could not read your attributes, so nothing was added");
            LOG("attribute %s read as %d", a, cur);
            return;
        }
        float maxF = 20.0f;
        if (!tdb::ReadFloat(tdb::Id(std::string("BaseStats.") + a + ".max"), maxF) || maxF < 1.0f || maxF > 100.0f) maxF = 20.0f;
        int max = (int)std::lround(maxF);
        for (int l = std::max(cur, 0); l < max; ++l) {
            int cost = 1;
            if (sds && curve) {
                uint64_t stat = CN(a);
                float v = red::CallV(curve, sds, {red::A(curveSet), red::F(l + 1.0), red::A(stat), red::N(0)}).Get<float>();
                if (v >= 1.0f && v <= 20.0f) cost = (int)std::lround(v);
            }
            need += cost;
        }
    }
    int32_t unspent = DevPoints(pdd, "Attribute");
    int64_t room = need - unspent;
    if (room <= 0) {
        Result("add_attribute_points", "You already have enough attribute points to max every attribute");
        return;
    }
    int64_t add = std::min(n, room);
    if (!Backup("add_attribute_points")) return;
    if (!AddPoints(pdd, (int32_t)add, "Attribute")) {
        Result("add_attribute_points", "The game did not accept the points");
        return;
    }
    int32_t after = DevPoints(pdd, "Attribute");
    std::string text = "Added " + std::to_string(after - unspent) + " attribute points. You now have " + std::to_string(after);
    if (add < n) text += " (enough to max every attribute)";
    Result("add_attribute_points", text);
    LOG("attribute points %d -> %d (asked %lld, room %lld)", unspent, after, (long long)n, (long long)room);
}

void AddPerkPoints(int64_t n) {
    red::Value data = DevData();
    void* pdd = data.Object();
    if (!pdd) {
        Result("add_perk_points", "Could not reach your character's points");
        return;
    }
    int32_t unspent = DevPoints(pdd, "Primary");
    int32_t spent = SpentPoints(pdd, "Primary");
    if (spent < 0) {
        Result("add_perk_points", "Could not read your perk points, so nothing was added");
        return;
    }
    int64_t room = (int64_t)kPerkLevels - spent - unspent;
    if (room <= 0) {
        Result("add_perk_points", "You already have enough perk points to buy every perk");
        return;
    }
    int64_t add = std::min(n, room);
    if (!Backup("add_perk_points")) return;
    if (!AddPoints(pdd, (int32_t)add, "Primary")) {
        Result("add_perk_points", "The game did not accept the points");
        return;
    }
    int32_t after = DevPoints(pdd, "Primary");
    std::string text = "Added " + std::to_string(after - unspent) + " perk points. You now have " + std::to_string(after);
    if (add < n) text += " (enough to buy every perk)";
    Result("add_perk_points", text);
    LOG("perk points %d -> %d (spent %d, asked %lld)", unspent, after, spent, (long long)n);
}

void AddRelicPoints(int64_t n) {
    void* ep1 = G("IsEP1", 0);
    bool installed = ep1 && red::CallV(ep1, nullptr, {}).Get<bool>();
    if (!installed) {
        Result("add_relic_points", "Relic points come with Phantom Liberty, which is not installed. Nothing was added");
        LOG("relic points: Phantom Liberty not installed");
        return;
    }
    red::Value data = DevData();
    void* pdd = data.Object();
    int64_t prof = E("gamedataProficiencyType", "Espionage");
    int32_t cur = 0, max = 0;
    if (!pdd || prof < 0 || !DevInt(pdd, "GetProficiencyLevel", prof, cur) || !DevInt(pdd, "GetProficiencyAbsoluteMaxLevel", prof, max)) {
        Result("add_relic_points", "Could not reach your character's points");
        return;
    }
    int64_t room = (int64_t)max - cur;
    if (room <= 0) {
        Result("add_relic_points", "You already have every Relic point the game allows");
        return;
    }
    int64_t add = std::min(n, room);
    void* sys = ScriptSystem("PlayerDevelopmentSystem");
    void* queue = M("ScriptableSystem", "QueueRequest", 1);
    red::Value req = red::New("AddDevelopmentPoints");
    void* r = req.Object();
    void* set = r ? red::MethodOf(r, "Set", 3) : nullptr;
    if (!sys || !queue || !set) {
        Result("add_relic_points", "Could not reach your character's points");
        return;
    }
    if (!Backup("add_relic_points")) return;
    red::Value owner = red::Wrap(st.player, red::ParamType(set, 0));
    if (!owner.valid() || !red::Call(set, r, {red::A(owner), red::N(add), red::N(E("gamedataDevelopmentPointType", "Espionage"))}) ||
        !red::Call(queue, sys, {red::A(req)})) {
        Result("add_relic_points", "The game did not accept the points");
        return;
    }
    Result("add_relic_points", "Added " + std::to_string(add) + " Relic points");
    LOG("relic points +%lld (level %d of %d)", (long long)add, cur, max);
}

bool SameTweak(uint64_t a, uint64_t b) { return (a & 0xFFFFFFFFFFull) == (b & 0xFFFFFFFFFFull); }

void HkRemoveTdb(void* ctx, void* frame, void* result, void* rtype) {
    hooks::Scope scope;
    red::ContextScope callers(ctx);
    if (!gComp.load()) {
        removeTdbHook.original(ctx, frame, result, rtype);
        return;
    }
    native::Snapshot snap = native::Save(frame);
    std::vector<red::Value> args;
    bool skip = false;
    if (native::Read(removeTdbHook.func, frame, args) && args.size() == 4 && args[0].Object() && args[0].Object() == gPlayer.load()) {
        uint64_t id = args[1].Get<uint64_t>();
        for (uint64_t c : compIds)
            if (SameTweak(id, c)) skip = true;
    }
    if (skip) {
        native::SkipEnd(frame);
        if (result) *(bool*)result = true;
        return;
    }
    native::Load(frame, snap);
    removeTdbHook.original(ctx, frame, result, rtype);
}

void HkQueue(void* ctx, void* frame, void* result, void* rtype) {
    hooks::Scope scope;
    red::ContextScope callers(ctx);
    if (gXp.load()) {
        native::Snapshot snap = native::Save(frame);
        std::vector<red::Value> args;
        bool ok = native::Read(queueHook.func, frame, args) && args.size() == 1;
        native::Load(frame, snap);
        void* req = ok ? args[0].Object() : nullptr;
        double k = std::clamp((double)gXpK.load(), 1.0, 10.0);
        if (req && gAddExp.load() && red::Is(req, gAddExp.load())) {
            int64_t amount = 0;
            if (red::GetNum(req, "m_amount", amount) && amount > 0)
                red::SetNum(req, "m_amount", (int64_t)std::min(std::round((double)amount * k), 2147483647.0));
        } else if (req && gCombatExp.load() && red::Is(req, gCombatExp.load())) {
            double amount = 0;
            if (red::GetReal(req, "m_amount", amount) && amount > 0) red::SetReal(req, "m_amount", amount * k);
        }
    }
    queueHook.original(ctx, frame, result, rtype);
}

void XpTick() {
    float k = Value("xp_multiplier");
    bool on = k > 1.001f && !xpFailed;
    if (on && !xpBacked) {
        if (!BackupOnce()) {
            Note("Your saves could not be backed up, so the XP multiplier stays at 1x");
            xpFailed = true;
            Ready("xp_multiplier", false, "Your saves could not be backed up");
            on = false;
        } else {
            xpBacked = true;
        }
    }
    gXpK = k;
    if (on && !queueHook.created) {
        gAddExp = red::Class("AddExperience");
        gCombatExp = red::Class("QueueCombatExperience");
        if (!native::Prepare(queueHook, M("ScriptableSystem", "QueueRequest", 1), (void*)&HkQueue)) {
            xpFailed = true;
            Ready("xp_multiplier", false, "Could not start in this version of the game");
            return;
        }
        LOG("xp multiplier ready");
    }
    native::Enable(queueHook, on);
    gXp = on;
}

void ReleaseComponents() {
    for (int i = 0; i < 4; ++i) {
        if (given[i] <= 0) continue;
        red::Value item = ItemId(kComponents[i]);
        int32_t q = Quantity(item);
        int32_t take = std::min(given[i], std::max(q - base[i], 0));
        if (take > 0 && Take(item, take)) LOG("components %d: took back %d of %d added", i, take, given[i]);
        given[i] = 0;
    }
}

void ComponentsTick() {
    bool on = On("unlimited_components");
    if (st.newPlayer) {
        for (int32_t& g : given) g = 0;
        compOn = false;
    }
    if (on && !removeTdbHook.created && !compHookFailed) {
        for (int i = 0; i < 4; ++i) compIds[i] = red::Tweak(kComponents[i]);
        if (!native::Prepare(removeTdbHook, M("gameTransactionSystem", "RemoveItemByTDBID", 4), (void*)&HkRemoveTdb)) {
            compHookFailed = true;
            LOG("unlimited components: crafting still uses components, they are refilled right after");
        }
    }
    native::Enable(removeTdbHook, on);
    gComp = on;
    if (on) {
        if (!compOn) {
            if (!BackupOnce()) {
                TurnOff("unlimited_components", "Your saves could not be backed up, so Unlimited quickhack components stayed off");
                return;
            }
            compOn = true;
            compCheck = 0;
            for (int i = 0; i < 4; ++i) {
                base[i] = std::max(Quantity(ItemId(kComponents[i])), 0);
                given[i] = 0;
            }
            LOG("unlimited components on");
        }
        if (st.time - compCheck < 0.5) return;
        compCheck = st.time;
        for (int i = 0; i < 4; ++i) {
            red::Value item = ItemId(kComponents[i]);
            int32_t q = Quantity(item);
            if (q < 0 || q >= kComponentStock) continue;
            if (Give(item, kComponentStock - q)) given[i] += kComponentStock - q;
        }
    } else if (compOn) {
        ReleaseComponents();
        compOn = false;
        LOG("unlimited components off");
    }
}

void CapacityTick() {
    bool on = On("ignore_cyberware_capacity");
    if (st.newPlayer) capacity.Clear();
    if (on && capacity.Empty()) {
        if (st.time - capacityTried < 2.0) return;
        capacityTried = st.time;
        if (!BackupOnce()) {
            TurnOff("ignore_cyberware_capacity", "Your saves could not be backed up, so Ignore cyberware capacity stayed off");
            return;
        }
        if (capacity.Add(st.player, "HumanityAvailable", kAdd, 9000.0f)) LOG("cyberware capacity ignored");
    } else if (!on && !capacity.Empty()) {
        capacity.Clear();
        LOG("cyberware capacity back to normal");
    }
}

void Adds() {
    std::string text;
    int64_t n = 0;
    auto take = [&](const char* id) -> bool {
        if (!Submitted(id, text)) return false;
        if (!st.inGame || !st.player) {
            Result(id, "Load a save first");
            return false;
        }
        if (!Amount(text, n)) {
            Result(id, "Type a number first");
            return false;
        }
        return true;
    };
    if (take("add_money")) AddMoney(n);
    for (const Skill& s : kSkills)
        if (take(s.id)) AddSkill(s, n);
    if (take("add_attribute_points")) AddAttributePoints(n);
    if (take("add_perk_points")) AddPerkPoints(n);
    if (take("add_relic_points")) AddRelicPoints(n);
}

}

void ProgressionInit() {
    for (const char* id : {"add_money", "unlimited_components", "xp_multiplier", "add_attribute_points", "add_perk_points", "add_relic_points",
                           "ignore_cyberware_capacity"})
        Ready(id, true);
    for (const Skill& s : kSkills) Ready(s.id, true);
}

void ProgressionTick() {
    gPlayer = st.player;
    Adds();
    if (!st.inGame || !st.player) return;
    XpTick();
    ComponentsTick();
    CapacityTick();
}

void ProgressionOff() {
    gXp = false;
    gComp = false;
    native::Enable(queueHook, false);
    native::Enable(removeTdbHook, false);
    if (st.player) {
        capacity.Clear();
        if (compOn) ReleaseComponents();
    } else {
        capacity.list.clear();
    }
    compOn = false;
}

}
