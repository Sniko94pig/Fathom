#include "game/internal.h"
#include "ingame/log.h"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace gtav {

namespace {

const int kHeadBone = 31086;
const int kLeftFoot = 14201;
const int kRightFoot = 52301;
const size_t kMaxBoxes = 30;
const int kMaxLabels = 16;

enum Kind { KindPerson, KindEnemy, KindPolice, KindFriend };
const int kColors[4][3] = {{255, 255, 255}, {255, 82, 77}, {92, 158, 255}, {92, 230, 122}};

struct Seen {
    float dist = 0;
    float cx = 0, top = 0, bottom = 0;
    float health = -1;
    int kind = KindPerson;
};

std::vector<int> spared;
double nextPrune = 0;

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
    if (Friend(ped)) return KindFriend;
    if (n::IS_PED_IN_COMBAT(ped, st.ped)) return KindEnemy;
    int rel = n::GET_RELATIONSHIP_BETWEEN_PEDS(ped, st.ped);
    if (rel == 4 || rel == 5) return KindEnemy;
    int type = n::GET_PED_TYPE(ped);
    if (type == 6 || type == 27 || type == 29) return KindPolice;
    return KindPerson;
}

void Rect(float cx, float cy, float w, float h, int r, int g, int b, int a) { n::DRAW_RECT(cx, cy, w, h, r, g, b, a, 0); }

void Label(float x, float y, const int* c, const char* text) {
    n::SET_TEXT_FONT(4);
    n::SET_TEXT_SCALE(0.0f, 0.34f);
    n::SET_TEXT_COLOUR(c[0], c[1], c[2], 235);
    n::SET_TEXT_OUTLINE();
    n::SET_TEXT_CENTRE(1);
    n::BEGIN_TEXT_COMMAND_DISPLAY_TEXT("STRING");
    n::ADD_TEXT_COMPONENT_SUBSTRING_PLAYER_NAME(text);
    n::END_TEXT_COMMAND_DISPLAY_TEXT(x, y, 0);
}

void DrawBoxes(std::vector<Seen>& seen) {
    std::sort(seen.begin(), seen.end(), [](const Seen& a, const Seen& b) { return a.dist < b.dist; });
    if (seen.size() > kMaxBoxes) seen.resize(kMaxBoxes);
    int sw = 0, sh = 0;
    n::GET_ACTUAL_SCREEN_RESOLUTION(&sw, &sh);
    if (sw < 320 || sh < 240) {
        sw = 1920;
        sh = 1080;
    }
    float px = std::max(1.0f, std::round((float)sh / 720.0f));
    float lw = px / (float)sw, lh = px / (float)sh;
    float barW = std::max(2.0f, 2.0f * px) / (float)sw, gap = 3.0f * px / (float)sw;
    int labels = 0;
    for (const Seen& s : seen) {
        float h = s.bottom - s.top;
        float hpx = h * (float)sh;
        if (hpx < 6.0f || hpx > (float)sh * 1.5f) continue;
        float w = hpx * 0.42f / (float)sw;
        float l = s.cx - w * 0.5f, r = s.cx + w * 0.5f, mid = (s.top + s.bottom) * 0.5f;
        const int* c = kColors[s.kind];
        Rect(s.cx, s.top, w + lw, lh, c[0], c[1], c[2], 235);
        Rect(s.cx, s.bottom, w + lw, lh, c[0], c[1], c[2], 235);
        Rect(l, mid, lw, h, c[0], c[1], c[2], 235);
        Rect(r, mid, lw, h, c[0], c[1], c[2], 235);
        if (s.health >= 0.0f) {
            float bx = l - gap - barW * 0.5f;
            Rect(bx, mid, barW, h, 0, 0, 0, 150);
            float fill = std::clamp(s.health, 0.0f, 1.0f), fh = h * fill;
            if (fh > lh) Rect(bx, s.bottom - fh * 0.5f, barW, fh, (int)(255 * (1.0f - fill * 0.7f)), (int)(255 * (0.35f + fill * 0.55f)), 90, 240);
        }
        if (labels < kMaxLabels) {
            ++labels;
            char buf[24];
            std::snprintf(buf, sizeof(buf), "%.0f m", s.dist);
            Label(s.cx, s.bottom + 3.0f * lh, c, buf);
        }
    }
}

void EspTick() {
    if (!On("esp") || !st.ped || st.cutscene || st.loading || n::IS_PAUSE_MENU_ACTIVE()) return;
    float range = std::clamp(Value("esp_range"), 10.0f, 300.0f);
    std::vector<Seen> seen;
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
        Seen s;
        s.cx = (tx + bx) * 0.5f;
        s.top = std::min(ty, by);
        s.bottom = std::max(ty, by);
        s.dist = dist;
        int hp = n::GET_ENTITY_HEALTH(ped), max = n::GET_ENTITY_MAX_HEALTH(ped);
        if (max > 100) s.health = std::clamp((float)(hp - 100) / (float)(max - 100), 0.0f, 1.0f);
        else if (max > 0) s.health = std::clamp((float)hp / (float)max, 0.0f, 1.0f);
        s.kind = KindOf(ped);
        seen.push_back(s);
    }
    if (!seen.empty()) DrawBoxes(seen);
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

void AimOff() {}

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
