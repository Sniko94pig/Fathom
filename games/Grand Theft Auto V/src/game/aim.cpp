#include "game/internal.h"
#include "ingame/esp.h"
#include "ingame/log.h"
#include <algorithm>
#include <cmath>

namespace gtav {

namespace {

const int kHeadBone = 31086;
const int kLeftFoot = 14201;
const int kRightFoot = 52301;

std::vector<int> spared;
double nextPrune = 0;
bool espShown = false;

bool Spared(int ped) { return std::find(spared.begin(), spared.end(), ped) != spared.end(); }

bool InGroup(int ped) {
    if (st.player < 0) return false;
    int group = n::GET_PLAYER_GROUP(st.player);
    return group >= 0 && n::IS_PED_GROUP_MEMBER(ped, group);
}

bool Friend(int ped) { return Spared(ped) || InGroup(ped); }

bool Person(int ped) {
    if (!ped || ped == st.ped || !n::DOES_ENTITY_EXIST(ped)) return false;
    if (!n::IS_PED_HUMAN(ped) || n::IS_PED_DEAD_OR_DYING(ped, 1)) return false;
    return true;
}

bool SameCar(int ped) { return st.vehicle && n::IS_PED_IN_ANY_VEHICLE(ped, 0) && n::GET_VEHICLE_PED_IS_IN(ped, 0) == st.vehicle; }

float CrosshairDistance(const V3& p, bool& onScreen) {
    float sx = 0, sy = 0;
    onScreen = n::GET_SCREEN_COORD_FROM_WORLD_COORD(p.x, p.y, p.z, &sx, &sy) != 0;
    float dx = (sx - 0.5f) * 1.7778f, dy = sy - 0.5f;
    return dx * dx + dy * dy;
}

int Pick(float range, float wallRange) {
    int best = 0;
    float bestD = 1e9f;
    V3 cam = n::GET_FINAL_RENDERED_CAM_COORD();
    for (int ped : AllPeds()) {
        if (!Person(ped) || SameCar(ped) || Friend(ped)) continue;
        V3 head = n::GET_PED_BONE_COORDS(ped, kHeadBone, 0, 0, 0);
        float dist = Dist(head, cam);
        if (dist > range) continue;
        bool onScreen = false;
        float d = CrosshairDistance(head, onScreen);
        if (!onScreen || d >= bestD) continue;
        if (!n::HAS_ENTITY_CLEAR_LOS_TO_ENTITY(st.ped, ped, 17) && dist > wallRange) continue;
        bestD = d;
        best = ped;
    }
    return best;
}

int Aimed() {
    int best = 0;
    float bestD = 1e9f;
    V3 cam = n::GET_FINAL_RENDERED_CAM_COORD();
    for (int ped : AllPeds()) {
        if (!Person(ped)) continue;
        V3 head = n::GET_PED_BONE_COORDS(ped, kHeadBone, 0, 0, 0);
        if (Dist(head, cam) > 300.0f) continue;
        bool onScreen = false;
        float d = CrosshairDistance(head, onScreen);
        if (onScreen && d < bestD) {
            bestD = d;
            best = ped;
        }
    }
    return bestD < 0.04f ? best : 0;
}

void Spare() {
    if (!st.ped || !st.alive) {
        Note("Spare works when your character is alive");
        return;
    }
    int ped = Aimed();
    if (!ped) {
        Note("Put your crosshair on someone first");
        return;
    }
    auto it = std::find(spared.begin(), spared.end(), ped);
    if (it != spared.end()) {
        spared.erase(it);
        Note("Silent aim can shoot this person again");
        return;
    }
    spared.push_back(ped);
    Note("Spared: Silent aim won't shoot this person");
    LOG("silent aim: spared ped %d, %zu spared", ped, spared.size());
}

void Prune() {
    if (st.time < nextPrune) return;
    nextPrune = st.time + 1.0;
    spared.erase(std::remove_if(spared.begin(), spared.end(), [](int p) { return !n::DOES_ENTITY_EXIST(p); }), spared.end());
}

int KindOf(int ped) {
    if (Friend(ped)) return esp::Friend;
    if (n::IS_PED_IN_COMBAT(ped, st.ped)) return esp::Enemy;
    int rel = n::GET_RELATIONSHIP_BETWEEN_PEDS(ped, st.ped);
    if (rel == 4 || rel == 5) return esp::Enemy;
    int type = n::GET_PED_TYPE(ped);
    if (type == 6 || type == 27 || type == 29) return esp::Police;
    return esp::Person;
}

void EspTick() {
    bool want = On("esp") && st.ped && !st.cutscene && !st.loading && !n::IS_PAUSE_MENU_ACTIVE();
    if (!want) {
        if (espShown) esp::Clear();
        espShown = false;
        return;
    }
    espShown = true;
    float range = std::clamp(Value("esp_range"), 10.0f, 300.0f);
    std::vector<esp::Box> boxes;
    for (int ped : AllPeds()) {
        if (!Person(ped)) continue;
        V3 pos = n::GET_ENTITY_COORDS(ped, false);
        float dist = Dist(pos, st.pos);
        if (dist > range) continue;
        V3 head = n::GET_PED_BONE_COORDS(ped, kHeadBone, 0, 0, 0);
        V3 lf = n::GET_PED_BONE_COORDS(ped, kLeftFoot, 0, 0, 0);
        V3 rf = n::GET_PED_BONE_COORDS(ped, kRightFoot, 0, 0, 0);
        float topZ = head.z + 0.22f, bottomZ = std::min(lf.z, rf.z) - 0.08f;
        if (topZ - bottomZ < 0.3f) bottomZ = topZ - 1.8f;
        float tx = 0, ty = 0, bx = 0, by = 0;
        if (!n::GET_SCREEN_COORD_FROM_WORLD_COORD(pos.x, pos.y, topZ, &tx, &ty)) continue;
        if (!n::GET_SCREEN_COORD_FROM_WORLD_COORD(pos.x, pos.y, bottomZ, &bx, &by)) continue;
        esp::Box b;
        b.cx = (tx + bx) * 0.5f;
        b.top = std::min(ty, by);
        b.bottom = std::max(ty, by);
        b.dist = dist;
        int hp = n::GET_ENTITY_HEALTH(ped), max = n::GET_ENTITY_MAX_HEALTH(ped);
        if (max > 100) b.health = std::clamp((float)(hp - 100) / (float)(max - 100), 0.0f, 1.0f);
        else if (max > 0) b.health = std::clamp((float)hp / (float)max, 0.0f, 1.0f);
        b.kind = KindOf(ped);
        boxes.push_back(b);
    }
    esp::Set(std::move(boxes));
}

}

void AimInit() {
    Ready("silent_aim", true);
    Ready("aim_walls", true);
    Ready("aim_spare", true);
    Ready("aim_spare_clear", true);
    Ready("esp", true);
}

void AimTick() {
    Prune();
    if (Pressed("aim_spare")) Spare();
    if (Pressed("aim_spare_clear")) {
        Note(spared.empty() ? "Nobody is spared" : "Silent aim can shoot everyone again");
        spared.clear();
    }
    EspTick();
}

void AimOff() {
    esp::Clear();
    espShown = false;
}

void SilentShots(uint32_t weapon, int shots) {
    if (!On("silent_aim") || !st.alive || shots <= 0) return;
    static const uint32_t sniper = Joaat("GROUP_SNIPER");
    float range = n::GET_WEAPONTYPE_GROUP(weapon) == sniper ? 1500.0f : 300.0f;
    float wallRange = On("aim_walls") ? std::clamp(Value("aim_wall_range"), 10.0f, 500.0f) : 0.0f;
    int target = Pick(range, wallRange);
    if (!target) return;
    V3 head = n::GET_PED_BONE_COORDS(target, kHeadBone, 0, 0, 0);
    V3 from = n::GET_FINAL_RENDERED_CAM_COORD();
    V3 dir = Norm(Sub(head, from));
    V3 start = Sub(head, Mul(dir, 0.6f));
    int damage = std::max(1, (int)std::lround(n::GET_WEAPON_DAMAGE(weapon, 0)));
    for (int i = 0; i < shots; ++i)
        n::SHOOT_SINGLE_BULLET_BETWEEN_COORDS_IGNORE_ENTITY(start.x, start.y, start.z, head.x, head.y, head.z, damage, 1, weapon, st.ped, 0, 1, -1.0f,
                                                           st.ped, 0);
}

}
