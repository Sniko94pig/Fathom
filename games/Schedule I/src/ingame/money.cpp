#include "ingame/cheats.h"
#include "ingame/log.h"
#include "ingame/patch.h"
#include <algorithm>
#include <atomic>
#include <cmath>
#include <memory>
#include <string>
#include <vector>

namespace schedule1 {

namespace {

using il2::Class;
using il2::Method;
using il2::Object;
using un::Fld;

const long long kMaxAdd = 1000000;
const long long kMaxXp = 100000;
const double kRefresh = 1.0;

struct Refs {
    Class *money = nullptr, *shopListing = nullptr, *phoneListing = nullptr, *weaponOption = nullptr, *delivery = nullptr, *fixer = nullptr,
          *carListing = nullptr, *property = nullptr, *employees = nullptr, *employee = nullptr, *atm = nullptr, *laundering = nullptr,
          *level = nullptr;
    Fld properties, price, signing, atmOpen;
    Fld prefabs[4];
    Method *changeCash = nullptr, *createTx = nullptr, *shopPrice = nullptr, *phonePrice = nullptr, *weaponPrice = nullptr,
           *deliveryFee = nullptr, *signingFee = nullptr, *carPrice = nullptr, *launderOpen = nullptr, *addXp = nullptr;
} R;

struct Avail {
    bool add = false, unlimited = false, free = false, xp = false;
} A;

std::atomic<bool> unlimitedOn{false}, freeOn{false}, freePrices{false}, guestOn{false};
bool pricesForced = false;
patch::ForcedMany<float> propertyPrices, signingFees;
double lastRefresh = -10.0;

using CashFn = void (*)(Object*, float, bool, bool, const void*);
using TxFn = void (*)(Object*, Object*, float, float, Object*, const void*);
using PriceFn = float (*)(Object*, const void*);
using StaticPriceFn = float (*)(const void*);

CashFn oChangeCash = nullptr;
TxFn oCreateTx = nullptr;
PriceFn oShopPrice = nullptr, oPhonePrice = nullptr, oWeaponPrice = nullptr, oDeliveryFee = nullptr, oCarPrice = nullptr;
StaticPriceFn oSigningFee = nullptr;

bool Inst(const Fld& f) { return f && !f.isStatic; }

bool BankOpen() {
    if (R.atm && Inst(R.atmOpen))
        for (Object* o : un::FindAll(R.atm))
            if (un::Alive(o) && un::Val<bool>(o, R.atmOpen, false)) return true;
    if (R.laundering && R.launderOpen)
        for (Object* o : un::FindAll(R.laundering))
            if (un::Alive(o) && un::CallBool(R.launderOpen, o)) return true;
    return false;
}

bool KeepMoney(float change) { return change < 0.0f && std::isfinite(change) && (unlimitedOn.load() || freeOn.load()) && !BankOpen(); }

void HookChangeCash(Object* self, float change, bool show, bool sound, const void* mi) {
    InHook h;
    if (KeepMoney(change)) return;
    oChangeCash(self, change, show, sound, mi);
}

void HookCreateTx(Object* self, Object* name, float unit, float qty, Object* note, const void* mi) {
    InHook h;
    if (!guestOn.load() && KeepMoney(unit * qty)) return;
    oCreateTx(self, name, unit, qty, note, mi);
}

float HookShopPrice(Object* self, const void* mi) {
    InHook h;
    return freePrices.load() ? 0.0f : oShopPrice(self, mi);
}

float HookPhonePrice(Object* self, const void* mi) {
    InHook h;
    return freePrices.load() ? 0.0f : oPhonePrice(self, mi);
}

float HookWeaponPrice(Object* self, const void* mi) {
    InHook h;
    return freePrices.load() ? 0.0f : oWeaponPrice(self, mi);
}

float HookDeliveryFee(Object* self, const void* mi) {
    InHook h;
    return freePrices.load() ? 0.0f : oDeliveryFee(self, mi);
}

float HookCarPrice(Object* self, const void* mi) {
    InHook h;
    return freePrices.load() ? 0.0f : oCarPrice(self, mi);
}

float HookSigningFee(const void* mi) {
    InHook h;
    return freePrices.load() ? 0.0f : oSigningFee(mi);
}

void ForcePrices() {
    if (R.property && R.properties && Inst(R.price)) {
        Object* list = un::Static(R.properties);
        if (list)
            for (Object* p : il2::ListItems(list))
                if (un::Alive(p)) patch::ForceOne<float>(p, R.price, 0.0f, propertyPrices);
    }
    Object* mgr = Singleton(R.employees);
    if (mgr && Inst(R.signing))
        for (const Fld& f : R.prefabs) {
            Object* prefab = un::Ref(mgr, f);
            if (un::Alive(prefab)) patch::ForceOne<float>(prefab, R.signing, 0.0f, signingFees);
        }
}

void ReleasePrices() {
    patch::ReleaseAll(propertyPrices, R.price);
    patch::ReleaseAll(signingFees, R.signing);
    pricesForced = false;
}

bool Supported(const std::string& id) {
    if (id == "add_cash") return A.add;
    if (id == "unlimited_cash") return A.unlimited;
    if (id == "free_stuff") return A.free;
    if (id == "add_xp") return A.xp;
    return false;
}

long long Digits(const core::Feature& row, long long cap) {
    std::string text = row.inputs.empty() ? std::string() : row.inputs[0];
    long long amount = 0;
    for (char ch : text) {
        if (ch < '0' || ch > '9') continue;
        amount = amount * 10 + (ch - '0');
        if (amount > cap) return cap + 1;
    }
    return amount;
}

bool Resolve(std::string& err) {
    R.money = un::C("Assembly-CSharp", "ScheduleOne.Money", "MoneyManager");
    R.shopListing = un::C("Assembly-CSharp", "ScheduleOne.UI.Shop", "ShopListing");
    Class* phone = un::C("Assembly-CSharp", "ScheduleOne.UI.Phone", "PhoneShopInterface");
    R.phoneListing = phone ? il2::Nested(phone, "Listing") : nullptr;
    Class* arms = un::C("Assembly-CSharp", "ScheduleOne.Dialogue", "DialogueController_ArmsDealer");
    R.weaponOption = arms ? il2::Nested(arms, "WeaponOption") : nullptr;
    R.delivery = un::C("Assembly-CSharp", "ScheduleOne.UI.Phone.Delivery", "DeliveryShop");
    R.fixer = un::C("Assembly-CSharp", "ScheduleOne.NPCs.CharacterClasses", "Fixer");
    Class* jeremy = un::C("Assembly-CSharp", "ScheduleOne.NPCs.CharacterClasses", "Jeremy");
    R.carListing = jeremy ? il2::Nested(jeremy, "DealershipListing") : nullptr;
    R.property = un::C("Assembly-CSharp", "ScheduleOne.Property", "Property");
    R.employees = un::C("Assembly-CSharp", "ScheduleOne.Employees", "EmployeeManager");
    R.employee = un::C("Assembly-CSharp", "ScheduleOne.Employees", "Employee");
    R.atm = un::C("Assembly-CSharp", "ScheduleOne.UI", "ATMInterface");
    R.laundering = un::C("Assembly-CSharp", "ScheduleOne.UI", "LaunderingInterface");

    R.properties = un::F(R.property, "Properties");
    R.price = un::F(R.property, "Price");
    R.signing = un::F(R.employee, "SigningFee");
    R.atmOpen = un::F(R.atm, {"isOpen", "IsOpen", "<IsOpen>k__BackingField"});
    const char* prefabs[4] = {"BotanistPrefab", "PackagerPrefab", "ChemistPrefab", "CleanerPrefab"};
    for (int i = 0; i < 4; ++i) R.prefabs[i] = un::F(R.employees, prefabs[i]);

    R.changeCash = un::M(R.money, "ChangeCashBalance", 3);
    R.createTx = un::M(R.money, "CreateOnlineTransaction", 4);
    R.shopPrice = un::M(R.shopListing, "get_Price", 0);
    R.phonePrice = un::M(R.phoneListing, "get_Price", 0);
    R.weaponPrice = un::M(R.weaponOption, "get_Price", 0);
    R.deliveryFee = un::M(R.delivery, "GetDeliveryFee", 0);
    R.signingFee = StaticMethod(R.fixer, "GetAdditionalSigningFee", 0);
    R.carPrice = un::M(R.carListing, "get_price", 0);
    R.launderOpen = un::M(R.laundering, "get_IsOpen", 0);
    R.level = un::C("Assembly-CSharp", "ScheduleOne.Levelling", "LevelManager");
    R.addXp = un::M(R.level, "AddXP", 1);
    A.xp = R.level && R.addXp;
    if (!A.xp) LOG("money: add XP is not available");

    A.add = R.money && R.changeCash;
    A.unlimited = A.add && R.createTx;
    A.free = R.shopPrice != nullptr;
    if (!A.add && !A.free) {
        err = "the game's money was not found";
        return false;
    }
    return true;
}

bool Start(std::string& err) {
    std::string why;
    bool any = false;
    if (A.unlimited) {
        bool cash = Hook(R.changeCash, (void*)&HookChangeCash, (void**)&oChangeCash, "cash changes", &why);
        bool bank = Hook(R.createTx, (void*)&HookCreateTx, (void**)&oCreateTx, "bank changes", cash ? &why : nullptr);
        if (!cash) {
            A.unlimited = false;
            Broken("unlimited_cash", why);
        } else {
            any = true;
            if (!bank) LOG("bank money is not kept, only cash");
        }
    }
    if (A.free) {
        if (Hook(R.shopPrice, (void*)&HookShopPrice, (void**)&oShopPrice, "shop prices", &why)) {
            any = true;
            if (R.phonePrice) Hook(R.phonePrice, (void*)&HookPhonePrice, (void**)&oPhonePrice, "supplier prices");
            if (R.weaponPrice) Hook(R.weaponPrice, (void*)&HookWeaponPrice, (void**)&oWeaponPrice, "weapon prices");
            if (R.deliveryFee) Hook(R.deliveryFee, (void*)&HookDeliveryFee, (void**)&oDeliveryFee, "delivery fees");
            if (R.carPrice) Hook(R.carPrice, (void*)&HookCarPrice, (void**)&oCarPrice, "car prices");
            if (R.signingFee) Hook(R.signingFee, (void*)&HookSigningFee, (void**)&oSigningFee, "hiring fees");
        } else {
            A.free = false;
            Broken("free_stuff", why);
        }
    }
    if (!any && !A.add) err = "nothing could be attached";
    return any || A.add;
}

void Tick(const Ctx& c) {
    bool live = c.inWorld && c.player && c.cheats && !c.stopping;
    guestOn = c.session == core::Session::Client;
    unlimitedOn = live && A.unlimited && c.s.On("unlimited_cash");
    bool free = live && A.free && c.s.On("free_stuff");
    freeOn = free;
    bool prices = free && !guestOn.load();
    freePrices = prices;
    if (!prices) {
        if (pricesForced || !propertyPrices.items.empty() || !signingFees.items.empty()) ReleasePrices();
        return;
    }
    if (pricesForced && c.now - lastRefresh < kRefresh) return;
    pricesForced = true;
    lastRefresh = c.now;
    ForcePrices();
}

void AddCash(long long amount, bool say) {
    Object* mgr = Singleton(R.money);
    if (!mgr) {
        Note("Money is not ready yet");
        return;
    }
    float change = (float)amount;
    bool show = true, sound = true, ok = false;
    un::Call(R.changeCash, mgr, {&change, &show, &sound}, &ok);
    if (!ok) {
        Note("That did not work this time");
        return;
    }
    LOG("added %lld cash", amount);
    if (say) Note("Added $" + std::to_string(amount) + " cash");
}

void AddXp(int amount, bool say) {
    Object* lm = Singleton(R.level);
    if (!lm) {
        Note("Your rank is not ready yet");
        return;
    }
    int xp = amount;
    bool ok = false;
    un::Call(R.addXp, lm, {&xp}, &ok);
    if (!ok) {
        Note("That did not work this time");
        return;
    }
    LOG("added %d xp", amount);
    if (say) Note("Added " + std::to_string(amount) + " XP");
}

void WireXp(core::Model& m) {
    core::Feature* f = m.find("add_xp");
    if (!f || !f->available) return;
    f->apply = [](core::Feature& row) {
        long long amount = Digits(row, kMaxXp);
        if (amount <= 0) {
            row.result = "Type how much XP to add";
            return;
        }
        if (!InWorldNow()) {
            row.result = "Load a save first";
            return;
        }
        bool capped = amount > kMaxXp;
        int xp = (int)std::min(amount, kMaxXp);
        auto inside = std::make_shared<bool>(true);
        auto queued = std::make_shared<bool>(false);
        auto run = [xp, inside, queued] {
            bool say = !*inside;
            *queued = Queue("add_xp", [xp, say](const Ctx&) { AddXp(xp, say); });
            if (!*queued && say) Note("Too much at once, try again in a moment");
        };
        Asked how = Backup(run);
        *inside = false;
        std::string sum = std::to_string(xp) + " XP";
        if (*queued) row.result = capped ? "Added " + sum + ", the most at once" : "Added " + sum;
        else if (how == Asked::Later) row.result = "Adding " + sum + " after the save backup";
        else if (how == Asked::Failed) row.result = "Backup failed, nothing was added";
        else row.result = "Too much at once, try again in a moment";
    };
}

void Wire(core::Model& m, std::mutex&) {
    WireXp(m);
    core::Feature* f = m.find("add_cash");
    if (!f || !f->available) return;
    f->apply = [](core::Feature& row) {
        std::string text = row.inputs.empty() ? std::string() : row.inputs[0];
        text.erase(std::remove_if(text.begin(), text.end(), [](char ch) { return ch < '0' || ch > '9'; }), text.end());
        long long amount = 0;
        for (char ch : text) {
            amount = amount * 10 + (ch - '0');
            if (amount > kMaxAdd) break;
        }
        if (amount <= 0) {
            row.result = "Type how much cash to add";
            return;
        }
        if (!InWorldNow()) {
            row.result = "Load a save first";
            return;
        }
        bool capped = amount > kMaxAdd;
        amount = std::min(amount, kMaxAdd);
        auto inside = std::make_shared<bool>(true);
        auto queued = std::make_shared<bool>(false);
        auto run = [amount, inside, queued] {
            bool say = !*inside;
            *queued = Queue("add_cash", [amount, say](const Ctx&) { AddCash(amount, say); });
            if (!*queued && say) Note("Too much at once, try again in a moment");
        };
        Asked how = Backup(run);
        *inside = false;
        std::string sum = "$" + std::to_string(amount);
        if (*queued) row.result = capped ? "Added " + sum + ", the most at once" : "Added " + sum + " cash";
        else if (how == Asked::Later) row.result = "Adding " + sum + " after the save backup";
        else if (how == Asked::Failed) row.result = "Backup failed, nothing was added";
        else row.result = "Too much at once, try again in a moment";
    };
}

void Release(const Ctx&) {
    unlimitedOn = false;
    freeOn = false;
    freePrices = false;
    guestOn = false;
    ReleasePrices();
    lastRefresh = -10.0;
}

}

const Group& MoneyGroup() {
    static Group g{"Money", &Resolve, &Supported, &Tick, nullptr, &Release, &Wire, &Start};
    return g;
}

}
