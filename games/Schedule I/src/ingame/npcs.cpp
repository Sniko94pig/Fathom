#include "ingame/cheats.h"
#include <cmath>
#include <unordered_map>

namespace schedule1 {

namespace {

using il2::Class;
using il2::Method;
using il2::Object;
using un::Fld;
using un::Vec3;

struct Refs {
    Class *npc = nullptr, *manager = nullptr, *police = nullptr, *goon = nullptr, *cartelDealer = nullptr, *dealer = nullptr,
          *employee = nullptr, *supplier = nullptr, *customer = nullptr, *health = nullptr, *avatar = nullptr;
    Fld registry, nHealth, nAvatar, nScale, nBuilding, hDead, hKnocked, hCur, hMax, aSpine, cAwaiting, cContract;
    Method *first = nullptr, *last = nullptr;
} R;

struct Info {
    NpcKind kind = NpcKind::Other;
    uint32_t cust = 0;
    std::string name;
};

int state = 0;
std::unordered_map<int, Info> infos;

bool Is(Class* k, Class* parent) { return k && parent && (k == parent || il2::IsSubclass(k, parent)); }

bool Resolve() {
    const char* a = "Assembly-CSharp";
    R.npc = il2::FindClass(a, "ScheduleOne.NPCs", "NPC");
    R.manager = il2::FindClass(a, "ScheduleOne.NPCs", "NPCManager");
    R.police = il2::FindClass(a, "ScheduleOne.Police", "PoliceOfficer");
    R.goon = il2::FindClass(a, "ScheduleOne.Cartel", "CartelGoon");
    R.cartelDealer = il2::FindClass(a, "ScheduleOne.Cartel", "CartelDealer");
    R.dealer = il2::FindClass(a, "ScheduleOne.Economy", "Dealer");
    R.employee = il2::FindClass(a, "ScheduleOne.Employees", "Employee");
    R.supplier = il2::FindClass(a, "ScheduleOne.Economy", "Supplier");
    R.customer = il2::FindClass(a, "ScheduleOne.Economy", "Customer");
    R.health = il2::FindClass(a, "ScheduleOne.NPCs", "NPCHealth");
    R.avatar = il2::FindClass(a, "ScheduleOne.AvatarFramework", "Avatar");
    if (!R.npc || !R.manager) return false;
    R.registry = un::F(R.manager, "NPCRegistry");
    R.nHealth = un::F(R.npc, "<Health>k__BackingField");
    R.nAvatar = un::F(R.npc, "<Avatar>k__BackingField");
    R.nScale = un::F(R.npc, "<Scale>k__BackingField");
    R.nBuilding = un::F(R.npc, "<CurrentBuilding>k__BackingField");
    R.hDead = un::F(R.health, "<IsDead>k__BackingField");
    R.hKnocked = un::F(R.health, "<IsKnockedOut>k__BackingField");
    R.hCur = un::F(R.health, "_currentHealth");
    R.hMax = un::F(R.health, "<MaxHealth>k__BackingField");
    R.aSpine = un::F(R.avatar, "MiddleSpine");
    R.cAwaiting = un::F(R.customer, "<IsAwaitingDelivery>k__BackingField");
    R.cContract = un::F(R.customer, "<CurrentContract>k__BackingField");
    R.first = un::M(R.npc, "get_FirstName", 0);
    R.last = un::M(R.npc, "get_LastName", 0);
    return R.registry && R.registry.isStatic;
}

std::string Str(Method* m, Object* o) {
    Object* s = m ? un::Call(m, o) : nullptr;
    return s ? il2::Str(s) : std::string();
}

Info& InfoOf(Object* npc) {
    int id = un::InstanceId(npc);
    auto it = infos.find(id);
    if (it != infos.end()) return it->second;
    Info in;
    Class* k = il2::ClassOf(npc);
    if (Is(k, R.police)) in.kind = NpcKind::Police;
    else if (Is(k, R.goon) || Is(k, R.cartelDealer)) in.kind = NpcKind::Benzies;
    else if (Is(k, R.employee)) in.kind = NpcKind::Worker;
    else if (Is(k, R.supplier)) in.kind = NpcKind::Supplier;
    else if (Is(k, R.dealer)) in.kind = NpcKind::Dealer;
    else {
        Object* c = R.customer ? un::Comp(npc, R.customer) : nullptr;
        if (!c && R.customer) c = un::CompInChildren(npc, R.customer, true);
        if (c) {
            in.kind = NpcKind::Customer;
            in.cust = il2::Weak(c);
        }
    }
    std::string f = Str(R.first, npc), l = Str(R.last, npc);
    in.name = l.empty() ? f : f.empty() ? l : f + " " + l;
    if (in.name.empty()) in.name = "Someone";
    return infos.emplace(id, in).first->second;
}

}

bool NpcsReady() {
    if (state == 0) state = Resolve() ? 1 : 2;
    return state == 1;
}

std::vector<Object*> Npcs() {
    if (!NpcsReady()) return {};
    return il2::ListItems(un::Static(R.registry));
}

NpcKind KindOf(Object* npc) { return npc && NpcsReady() ? InfoOf(npc).kind : NpcKind::Other; }

std::string NpcName(Object* npc) { return npc && NpcsReady() ? InfoOf(npc).name : std::string(); }

bool NpcUp(Object* npc) {
    if (!npc || !un::Alive(npc) || !NpcsReady()) return false;
    if (un::Ref(npc, R.nBuilding)) return false;
    Object* go = un::GameObjectOf(npc);
    if (!go || (un::E.goActiveInHierarchy && !un::CallBool(un::E.goActiveInHierarchy, go))) return false;
    Object* hp = un::Ref(npc, R.nHealth);
    if (hp && (un::Val<bool>(hp, R.hDead, false) || un::Val<bool>(hp, R.hKnocked, false))) return false;
    return true;
}

float NpcHeight(Object* npc) {
    float s = npc ? un::Val<float>(npc, R.nScale, 1.0f) : 1.0f;
    if (!std::isfinite(s) || s < 0.3f || s > 3.0f) s = 1.0f;
    return 1.8f * s;
}

bool NpcChest(Object* npc, Vec3& out) {
    if (!npc) return false;
    Object* av = un::Ref(npc, R.nAvatar);
    Object* spine = av && un::Alive(av) ? un::Ref(av, R.aSpine) : nullptr;
    if (spine && un::Alive(spine)) {
        out = un::Position(spine);
        if (std::isfinite(out.x) && std::isfinite(out.y) && std::isfinite(out.z)) return true;
    }
    Vec3 p = un::Position(npc);
    if (!std::isfinite(p.x) || !std::isfinite(p.y) || !std::isfinite(p.z)) return false;
    out = {p.x, p.y + NpcHeight(npc) * 0.7f, p.z};
    return true;
}

float NpcHealth(Object* npc) {
    Object* hp = npc ? un::Ref(npc, R.nHealth) : nullptr;
    if (!hp) return -1.0f;
    float cur = un::Val<float>(hp, R.hCur, -1.0f), top = un::Val<float>(hp, R.hMax, 100.0f);
    if (!std::isfinite(cur) || cur < 0.0f || !std::isfinite(top) || top <= 0.0f) return -1.0f;
    return std::fmin(1.0f, cur / top);
}

bool NpcDead(Object* npc) {
    Object* hp = npc ? un::Ref(npc, R.nHealth) : nullptr;
    return hp && un::Val<bool>(hp, R.hDead, false);
}

bool NpcWaiting(Object* npc) {
    if (!npc || !NpcsReady()) return false;
    Info& in = InfoOf(npc);
    if (in.kind != NpcKind::Customer || !in.cust) return false;
    Object* c = il2::Pinned(in.cust);
    if (!c || !un::Alive(c)) return false;
    return un::Val<bool>(c, R.cAwaiting, false) || un::Ref(c, R.cContract) != nullptr;
}

void ForgetNpcs() {
    for (auto& [id, in] : infos)
        if (in.cust) il2::Unpin(in.cust);
    infos.clear();
}

}
