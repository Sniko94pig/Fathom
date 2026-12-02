#include "game/internal.h"
#include "ingame/log.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <unordered_map>

namespace gtav {

namespace {

const int kHeadBone = 31086;
const int kLeftFoot = 14201;
const int kRightFoot = 52301;
const int kMaxGlued = 24;
const int kMaxBoxes = 60;
const int kMaxLabels = 20;
const float kRad = 3.14159265f / 180.0f;

enum Kind { KindPerson, KindEnemy, KindPolice, KindFriend, KindAnimal, KindCar, KindPoliceCar };
const int kColors[7][3] = {{255, 255, 255}, {255, 82, 77}, {92, 158, 255}, {92, 230, 122}, {255, 204, 77}, {190, 140, 255}, {92, 158, 255}};

struct View {
    bool valid = false;
    V3 pos, rot;
    float fov = 50.0f;
    V3 fwd, right, up;
};

struct Box {
    V3 center;
    float worldH = 0, worldW = 0;
    float sx = 0, sy = 0, w = 0, h = 0;
    float dist = 0;
    float health = -1;
    int kind = KindPerson;
    uint32_t model = 0;
    bool vehicle = false;
};

std::vector<int> spared;
double nextPrune = 0;
View lastView;
std::unordered_map<uint32_t, std::string> carNames;
int projectionChecks = 0;

bool Spared(int ped) { return std::find(spared.begin(), spared.end(), ped) != spared.end(); }

bool InGroup(int ped) {
    if (st.player < 0) return false;
    int group = n::GET_PLAYER_GROUP(st.player);
    return group >= 0 && n::IS_PED_GROUP_MEMBER(ped, group);
}

bool Friend(int ped) { return Spared(ped) || InGroup(ped); }

bool Gone(int ped) {
    return n::IS_ENTITY_DEAD(ped, 0) || n::IS_PED_DEAD_OR_DYING(ped, 1) || n::IS_PED_FATALLY_INJURED(ped) || n::IS_PED_INJURED(ped);
}

bool Person(int ped) {
    if (!ped || ped == st.ped || !n::DOES_ENTITY_EXIST(ped)) return false;
    if (!n::IS_PED_HUMAN(ped) || Gone(ped)) return false;
    return true;
}

bool SameCar(int ped) { return st.vehicle && n::IS_PED_IN_ANY_VEHICLE(ped, 0) && n::GET_VEHICLE_PED_IS_IN(ped, 0) == st.vehicle; }

float Dot(const V3& a, const V3& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }

V3 Cross(const V3& a, const V3& b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }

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

View MakeView(const V3& pos, const V3& rot, float fov) {
    View v;
    v.valid = true;
    v.pos = pos;
    v.rot = rot;
    v.fov = std::clamp(fov, 1.0f, 170.0f);
    v.fwd = RotToDir(rot);
    float yaw = rot.z * kRad;
    v.right = {std::cos(yaw), std::sin(yaw), 0.0f};
    v.up = Cross(v.right, v.fwd);
    return v;
}

View Predict(const View& now, const View& before) {
    if (!before.valid) return now;
    float dyaw = std::remainder(now.rot.z - before.rot.z, 360.0f);
    float dpitch = now.rot.x - before.rot.x;
    V3 dpos = Sub(now.pos, before.pos);
    if (std::fabs(dyaw) > 25.0f || std::fabs(dpitch) > 25.0f || Len(dpos) > 10.0f) return now;
    return MakeView(Add(now.pos, dpos), V3{now.rot.x + dpitch, now.rot.y, now.rot.z + dyaw}, now.fov + (now.fov - before.fov));
}

bool Project(const View& v, const V3& p, float aspect, float& sx, float& sy, float& depth) {
    V3 d = Sub(p, v.pos);
    depth = Dot(d, v.fwd);
    if (depth < 0.2f) return false;
    float t = std::tan(v.fov * 0.5f * kRad);
    sx = 0.5f + 0.5f * Dot(d, v.right) / (depth * t * aspect);
    sy = 0.5f - 0.5f * Dot(d, v.up) / (depth * t);
    return true;
}

float HealthOf(int e, bool ped) {
    int hp = n::GET_ENTITY_HEALTH(e), max = n::GET_ENTITY_MAX_HEALTH(e);
    if (ped && max > 100) return std::clamp((float)(hp - 100) / (float)(max - 100), 0.0f, 1.0f);
    if (max > 0) return std::clamp((float)hp / (float)max, 0.0f, 1.0f);
    return -1.0f;
}

void Extent(int e, const View& v, V3& center, float& worldW, float& worldH) {
    shv::NVec3 lo{}, hi{};
    n::GET_MODEL_DIMENSIONS(n::GET_ENTITY_MODEL(e), &lo, &hi);
    shv::NVec3 f{}, r{}, u{}, p{};
    n::GET_ENTITY_MATRIX(e, &f, &r, &u, &p);
    V3 fwd{f.x, f.y, f.z}, right{r.x, r.y, r.z}, up{u.x, u.y, u.z};
    float dx = hi.x - lo.x, dy = hi.y - lo.y, dz = hi.z - lo.z;
    V3 mid{(hi.x + lo.x) * 0.5f, (hi.y + lo.y) * 0.5f, (hi.z + lo.z) * 0.5f};
    center = Add(Add(Add(V3{p.x, p.y, p.z}, Mul(right, mid.x)), Mul(fwd, mid.y)), Mul(up, mid.z));
    worldW = std::fabs(dx * Dot(right, v.right)) + std::fabs(dy * Dot(fwd, v.right)) + std::fabs(dz * Dot(up, v.right));
    worldH = std::fabs(dx * Dot(right, v.up)) + std::fabs(dy * Dot(fwd, v.up)) + std::fabs(dz * Dot(up, v.up));
}

bool PoliceCar(uint32_t model) {
    static const char* const names[] = {"police",  "police2", "police3", "police4", "policeb", "policet", "policeold1", "policeold2", "pranger",
                                        "sheriff", "sheriff2", "fbi",     "fbi2",    "riot",    "riot2",   "polmav",     "predator"};
    static std::vector<uint32_t> hashes;
    if (hashes.empty())
        for (const char* name : names) hashes.push_back(Joaat(name));
    return std::find(hashes.begin(), hashes.end(), model) != hashes.end();
}

const std::string& CarName(uint32_t model) {
    auto it = carNames.find(model);
    if (it != carNames.end()) return it->second;
    if (carNames.size() > 512) carNames.clear();
    return carNames[model] = VehicleName(model);
}

void Collect(std::vector<Box>& out, const View& view, float range, float lead) {
    bool people = On("esp_people"), enemies = On("esp_enemies"), police = On("esp_police"), animals = On("esp_animals");
    for (int ped : AllPeds()) {
        if (!ped || ped == st.ped || !n::DOES_ENTITY_EXIST(ped)) continue;
        V3 pos = n::GET_ENTITY_COORDS(ped, false);
        float dist = Dist(pos, st.pos);
        if (dist > range || Gone(ped)) continue;
        bool human = n::IS_PED_HUMAN(ped) != 0;
        int kind = human ? KindOf(ped) : KindAnimal;
        bool wanted = kind == KindAnimal ? animals : kind == KindEnemy ? enemies : kind == KindPolice ? police : people;
        if (!wanted || SameCar(ped)) continue;
        Box b;
        b.kind = kind;
        b.dist = dist;
        if (human) {
            V3 head = n::GET_PED_BONE_COORDS(ped, kHeadBone, 0, 0, 0);
            V3 lf = n::GET_PED_BONE_COORDS(ped, kLeftFoot, 0, 0, 0);
            V3 rf = n::GET_PED_BONE_COORDS(ped, kRightFoot, 0, 0, 0);
            float topZ = head.z + 0.22f, bottomZ = std::min(lf.z, rf.z) - 0.08f;
            if (std::fabs(head.z - pos.z) > 2.5f) topZ = pos.z + 0.95f;
            if (topZ - bottomZ < 0.3f || topZ - bottomZ > 2.6f) bottomZ = topZ - 1.8f;
            b.center = {pos.x, pos.y, (topZ + bottomZ) * 0.5f};
            b.worldH = topZ - bottomZ;
            b.worldW = b.worldH * 0.42f;
        } else {
            Extent(ped, view, b.center, b.worldW, b.worldH);
        }
        b.health = HealthOf(ped, true);
        V3 vel = n::GET_ENTITY_VELOCITY(ped);
        b.center = Add(b.center, Mul(vel, lead));
        out.push_back(b);
    }
    if (!On("esp_vehicles")) return;
    for (int veh : AllVehicles()) {
        if (!veh || veh == st.vehicle || !n::DOES_ENTITY_EXIST(veh) || n::IS_ENTITY_DEAD(veh, 0)) continue;
        V3 pos = n::GET_ENTITY_COORDS(veh, false);
        float dist = Dist(pos, st.pos);
        if (dist > range) continue;
        Box b;
        b.vehicle = true;
        b.dist = dist;
        b.model = (uint32_t)n::GET_ENTITY_MODEL(veh);
        b.kind = PoliceCar(b.model) ? KindPoliceCar : KindCar;
        Extent(veh, view, b.center, b.worldW, b.worldH);
        b.health = HealthOf(veh, false);
        V3 vel = n::GET_ENTITY_VELOCITY(veh);
        b.center = Add(b.center, Mul(vel, lead));
        out.push_back(b);
    }
}

void Rect(float cx, float cy, float w, float h, const int* c, int a) { n::DRAW_RECT(cx, cy, w, h, c[0], c[1], c[2], a, 0); }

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

struct Pixels {
    float lw = 0, lh = 0, barW = 0, gap = 0;
};

void DrawBox(const Box& b, float cx, float cy, const Pixels& px, bool label, bool bars, bool distance) {
    const int* c = kColors[b.kind];
    float top = cy - b.h * 0.5f, bottom = cy + b.h * 0.5f, l = cx - b.w * 0.5f, r = cx + b.w * 0.5f;
    Rect(cx, top, b.w + px.lw, px.lh, c, 235);
    Rect(cx, bottom, b.w + px.lw, px.lh, c, 235);
    Rect(l, cy, px.lw, b.h, c, 235);
    Rect(r, cy, px.lw, b.h, c, 235);
    if (bars && b.health >= 0.0f) {
        static const int dark[3] = {0, 0, 0};
        float bx = l - px.gap - px.barW * 0.5f;
        Rect(bx, cy, px.barW, b.h, dark, 150);
        float fill = std::clamp(b.health, 0.0f, 1.0f), fh = b.h * fill;
        int hc[3] = {(int)(255 * (1.0f - fill * 0.7f)), (int)(255 * (0.35f + fill * 0.55f)), 90};
        if (fh > px.lh) Rect(bx, bottom - fh * 0.5f, px.barW, fh, hc, 240);
    }
    if (!label) return;
    char buf[96];
    if (b.vehicle && distance) std::snprintf(buf, sizeof(buf), "%s  %.0f m", CarName(b.model).c_str(), b.dist);
    else if (b.vehicle) std::snprintf(buf, sizeof(buf), "%s", CarName(b.model).c_str());
    else if (distance) std::snprintf(buf, sizeof(buf), "%.0f m", b.dist);
    else return;
    Label(cx, bottom + 3.0f * px.lh, c, buf);
}

void CheckProjection(const View& now, const Box& b, float aspect) {
    if (projectionChecks >= 3) return;
    float gx = 0, gy = 0, ox = 0, oy = 0, depth = 0;
    if (!n::GET_SCREEN_COORD_FROM_WORLD_COORD(b.center.x, b.center.y, b.center.z, &gx, &gy)) return;
    if (!Project(now, b.center, aspect, ox, oy, depth)) return;
    ++projectionChecks;
    LOG("esp: screen math check, game %.3f %.3f, menu %.3f %.3f, fov %.1f, aspect %.2f", gx, gy, ox, oy, now.fov, aspect);
}

void EspTick() {
    if (!On("esp") || !st.ped || st.cutscene || st.loading || st.switching || st.faded || n::IS_PAUSE_MENU_ACTIVE()) {
        lastView = View{};
        return;
    }
    View now = MakeView(n::GET_FINAL_RENDERED_CAM_COORD(), n::GET_FINAL_RENDERED_CAM_ROT(2), n::GET_FINAL_RENDERED_CAM_FOV());
    View before = lastView;
    lastView = now;
    View next = Predict(now, before);
    int sw = 0, sh = 0;
    n::GET_ACTUAL_SCREEN_RESOLUTION(&sw, &sh);
    if (sw < 320 || sh < 240) {
        sw = 1920;
        sh = 1080;
    }
    float aspect = (float)sw / (float)sh;
    float range = std::clamp(Value("esp_range"), 10.0f, 300.0f);
    float lead = st.dt * std::clamp(Value("game_speed"), 0.1f, 1.0f);
    std::vector<Box> boxes;
    Collect(boxes, next, range, lead);
    float t = std::tan(next.fov * 0.5f * kRad);
    std::vector<Box> shown;
    for (Box& b : boxes) {
        float depth = 0;
        if (!Project(next, b.center, aspect, b.sx, b.sy, depth) || depth < 0.5f) continue;
        b.h = b.worldH / (2.0f * depth * t);
        b.w = b.worldW / (2.0f * depth * t * aspect);
        float hpx = b.h * (float)sh;
        if (hpx < 5.0f || b.h > 1.6f) continue;
        if (b.sx + b.w * 0.5f < -0.02f || b.sx - b.w * 0.5f > 1.02f || b.sy + b.h * 0.5f < -0.02f || b.sy - b.h * 0.5f > 1.02f) continue;
        shown.push_back(b);
    }
    if (shown.empty()) return;
    std::sort(shown.begin(), shown.end(), [](const Box& a, const Box& b) { return a.dist < b.dist; });
    if ((int)shown.size() > kMaxBoxes) shown.resize(kMaxBoxes);
    CheckProjection(now, shown.front(), aspect);
    Pixels px;
    float unit = std::max(1.0f, std::round((float)sh / 720.0f));
    px.lw = unit / (float)sw;
    px.lh = unit / (float)sh;
    px.barW = std::max(2.0f, 2.0f * unit) / (float)sw;
    px.gap = 3.0f * unit / (float)sw;
    bool bars = On("esp_health"), distance = On("esp_distance");
    int glued = std::min((int)shown.size(), kMaxGlued);
    for (int i = (int)shown.size() - 1; i >= glued; --i) {
        Box& b = shown[i];
        float gx = 0, gy = 0, ox = 0, oy = 0, depth = 0;
        float cx = b.sx, cy = b.sy;
        if (n::GET_SCREEN_COORD_FROM_WORLD_COORD(b.center.x, b.center.y, b.center.z, &gx, &gy) && Project(now, b.center, aspect, ox, oy, depth)) {
            cx = gx + (b.sx - ox);
            cy = gy + (b.sy - oy);
        }
        DrawBox(b, cx, cy, px, false, bars, distance);
    }
    for (int i = glued - 1; i >= 0; --i) {
        const Box& b = shown[i];
        n::SET_DRAW_ORIGIN(b.center.x, b.center.y, b.center.z, 0);
        DrawBox(b, 0.0f, 0.0f, px, i < kMaxLabels, bars, distance);
        n::CLEAR_DRAW_ORIGIN();
    }
}

int Blocker(const V3& from, const V3& to) {
    int skip = st.vehicle ? st.vehicle : st.ped;
    int handle = n::START_EXPENSIVE_SYNCHRONOUS_SHAPE_TEST_LOS_PROBE(from.x, from.y, from.z, to.x, to.y, to.z, 2, skip, 7);
    int hit = 0, entity = 0;
    shv::NVec3 end{}, normal{};
    if (n::GET_SHAPE_TEST_RESULT(handle, &hit, &end, &normal, &entity) == 2 && hit && entity && n::DOES_ENTITY_EXIST(entity) &&
        n::IS_ENTITY_A_VEHICLE(entity))
        return entity;
    return 0;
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

void AimOff() { lastView = View{}; }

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
    int ignore = st.vehicle ? st.vehicle : st.ped;
    int car = n::IS_PED_IN_ANY_VEHICLE(target, 0) ? n::GET_VEHICLE_PED_IS_IN(target, 0) : 0;
    if (car && car != st.vehicle) ignore = car;
    else if (int block = Blocker(from, head)) ignore = block;
    V3 start = Sub(head, Mul(dir, car ? 0.35f : 0.25f));
    int damage = std::max(1, (int)std::lround(n::GET_WEAPON_DAMAGE(weapon, 0)));
    for (int i = 0; i < shots; ++i)
        n::SHOOT_SINGLE_BULLET_BETWEEN_COORDS_IGNORE_ENTITY(start.x, start.y, start.z, head.x, head.y, head.z, damage, 1, weapon, st.ped, 0, 1, -1.0f,
                                                           ignore, 0);
}

}
