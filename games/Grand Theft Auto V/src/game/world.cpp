#include "game/internal.h"
#include "ingame/log.h"
#include "ui/icons.h"
#include <algorithm>
#include <cmath>
#include <string>
#include <unordered_map>

namespace gtav {

namespace {

const char* const kCar = "\xee\x87\x95";
const char* const kPlane = "\xee\x87\x9e";
const char* const kBoat = "\xee\x8d\xbe";
const char* const kBike = "\xee\x87\x92";
const char* const kMartini = "\xee\x8b\xa3";
const char* const kBeer = "\xee\x8b\x8f";
const char* const kShirt = "\xee\x87\x8a";
const char* const kScissors = "\xee\x85\x8e";
const char* const kWrench = "\xee\x86\xb1";
const char* const kHospital = "\xee\x97\x98";
const char* const kShield = "\xee\x85\x98";
const char* const kPen = "\xee\x84\xb1";
const char* const kUmbrella = "\xee\x86\x99";
const char* const kFerris = "\xee\x91\xbf";
const char* const kTower = "\xee\x8a\x90";
const char* const kTelescope = "\xee\x97\x85";
const char* const kWind = "\xee\x86\xb0";
const char* const kDish = "\xee\x91\x88";
const char* const kStar = "\xee\x85\xb6";
const char* const kHazard = "\xee\x91\x81";
const char* const kControl = "\xee\x8e\xbc";
const char* const kRadio = "\xee\x90\x84";
const char* const kFactory = "\xee\x8a\x9f";
const char* const kPickaxe = "\xee\x97\x86";
const char* const kTrees = "\xee\x8b\xb5";
const char* const kTrophy = "\xee\x8d\xb3";
const char* const kTrain = "\xee\x94\x86";
const char* const kVault = "\xee\x96\x8f";
const char* const kWine = "\xee\x8b\xb8";
const char* const kStage = "\xee\x94\xa1";

struct Place {
    const char* name;
    const char* area;
    const char* icon;
    float x, y, z;
    bool home;
};

const Place kPlaces[] = {
    {"Michael's house", nullptr, ICON_HOUSE, -827.1f, 176.4f, 70.5f, true},
    {"Franklin's house", nullptr, ICON_HOUSE, 10.9f, 545.7f, 175.4f, true},
    {"Franklin's old house", nullptr, ICON_HOUSE, -18.0f, -1456.9f, 30.5f, true},
    {"Trevor's trailer", nullptr, ICON_HOUSE, 1982.1f, 3829.4f, 32.4f, true},
    {"Floyd's apartment", nullptr, ICON_HOUSE, -1157.1f, -1512.7f, 4.2f, true},
    {"Trevor's office in the strip club", nullptr, ICON_HOUSE, 96.2f, -1290.7f, 29.3f, true},
    {"Lester's house", nullptr, ICON_HOUSE, 1273.9f, -1719.3f, 54.8f, true},
    {"Devin Weston's house", nullptr, ICON_HOUSE, -2639.9f, 1866.8f, 160.1f, true},

    {"Vanilla Unicorn strip club", nullptr, kMartini, 126.1f, -1278.6f, 29.3f, false},
    {"Yellow Jack Inn", nullptr, kBeer, 1986.2f, 3054.3f, 47.2f, false},

    {"Ammu-Nation", "Little Seoul", ICON_CROSSHAIR, -662.0f, -933.5f, 21.8f, false},
    {"Ammu-Nation", "Cypress Flats", ICON_CROSSHAIR, 809.7f, -2159.1f, 29.6f, false},
    {"Ammu-Nation", "Sandy Shores", ICON_CROSSHAIR, 1692.7f, 3761.4f, 34.7f, false},
    {"Ammu-Nation", "Paleto Bay", ICON_CROSSHAIR, -331.2f, 6085.4f, 31.5f, false},
    {"Ammu-Nation", "Hawick", ICON_CROSSHAIR, 253.6f, -51.0f, 69.9f, false},
    {"Ammu-Nation", "Pillbox Hill", ICON_CROSSHAIR, 23.0f, -1105.7f, 29.8f, false},
    {"Ammu-Nation", "Tataviam Mountains", ICON_CROSSHAIR, 2567.5f, 292.6f, 108.7f, false},
    {"Ammu-Nation", "Route 68", ICON_CROSSHAIR, -1118.6f, 2700.1f, 18.6f, false},
    {"Ammu-Nation", "La Mesa", ICON_CROSSHAIR, 841.9f, -1035.3f, 28.2f, false},
    {"Ammu-Nation", "Morningwood", ICON_CROSSHAIR, -1304.2f, -395.1f, 36.7f, false},
    {"Ammu-Nation", "Chumash", ICON_CROSSHAIR, -3173.3f, 1088.9f, 20.8f, false},

    {"LS Customs", "Burton", kWrench, -365.4f, -131.8f, 37.9f, false},
    {"LS Customs", "Los Santos airport", kWrench, -1155.5f, -2007.2f, 13.7f, false},
    {"LS Customs", "La Mesa", kWrench, 731.8f, -1088.8f, 22.7f, false},
    {"LS Customs", "Route 68", kWrench, 1175.0f, 2640.2f, 38.3f, false},
    {"Beeker's Garage", "Paleto Bay", kWrench, 111.0f, 6626.4f, 31.9f, false},

    {"Clothes store", "Grapeseed", kShirt, 1693.3f, 4823.5f, 42.1f, false},
    {"Clothes store", "Rockford Hills", kShirt, -712.2f, -155.4f, 38.4f, false},
    {"Clothes store", "Del Perro", kShirt, -1192.9f, -772.7f, 18.3f, false},
    {"Clothes store", "Textile City", kShirt, 425.2f, -806.0f, 29.5f, false},
    {"Clothes store", "Burton", kShirt, -162.7f, -303.4f, 39.7f, false},
    {"Clothes store", "Strawberry", kShirt, 76.0f, -1392.9f, 29.4f, false},
    {"Clothes store", "Vespucci Canals", kShirt, -822.2f, -1074.1f, 11.3f, false},
    {"Clothes store", "Morningwood", kShirt, -1450.7f, -236.8f, 49.8f, false},
    {"Clothes store", "Paleto Bay", kShirt, 4.3f, 6512.8f, 31.9f, false},
    {"Clothes store", "Harmony", kShirt, 615.2f, 2762.9f, 42.1f, false},
    {"Clothes store", "Grand Senora Desert", kShirt, 1196.8f, 2709.6f, 38.2f, false},
    {"Clothes store", "Chumash", kShirt, -3171.5f, 1043.9f, 20.9f, false},
    {"Clothes store", "Route 68", kShirt, -1101.0f, 2710.2f, 19.1f, false},
    {"Clothes store", "Vespucci Beach", kShirt, -1207.7f, -1456.9f, 5.4f, false},
    {"Clothes store", "Hawick", kShirt, 121.8f, -224.6f, 54.6f, false},

    {"Barber", "Rockford Hills", kScissors, -814.3f, -183.8f, 37.6f, false},
    {"Barber", "Davis", kScissors, 136.8f, -1708.4f, 29.3f, false},
    {"Barber", "Vespucci", kScissors, -1282.6f, -1116.8f, 7.0f, false},
    {"Barber", "Sandy Shores", kScissors, 1931.5f, 3729.7f, 32.8f, false},
    {"Barber", "Mirror Park", kScissors, 1212.8f, -472.9f, 66.2f, false},
    {"Barber", "Hawick", kScissors, -32.9f, -152.3f, 57.1f, false},
    {"Barber", "Paleto Bay", kScissors, -278.1f, 6228.5f, 31.7f, false},

    {"Tattoo parlor", "El Burro Heights", kPen, 1322.6f, -1651.9f, 52.2f, false},
    {"Tattoo parlor", "Vespucci Beach", kPen, -1153.6f, -1425.6f, 5.9f, false},
    {"Tattoo parlor", "Downtown Vinewood", kPen, 322.1f, 180.4f, 104.5f, false},
    {"Tattoo parlor", "Chumash", kPen, -3170.0f, 1075.0f, 21.8f, false},
    {"Tattoo parlor", "Sandy Shores", kPen, 1864.6f, 3747.7f, 34.0f, false},
    {"Tattoo parlor", "Paleto Bay", kPen, -293.7f, 6200.0f, 32.4f, false},

    {"Hospital", "Strawberry", kHospital, 307.7f, -1433.4f, 29.9f, false},
    {"Hospital", "Pillbox Hill", kHospital, 357.4f, -593.4f, 28.8f, false},
    {"Hospital", "Rockford Hills", kHospital, -449.7f, -340.8f, 34.5f, false},
    {"Hospital", "Sandy Shores", kHospital, 1839.6f, 3672.9f, 34.3f, false},
    {"Hospital", "Paleto Bay", kHospital, -247.8f, 6331.2f, 32.4f, false},
    {"Hospital", "El Burro Heights", kHospital, 1151.2f, -1529.6f, 35.4f, false},

    {"Police station", "Mission Row", kShield, 425.1f, -979.5f, 30.7f, false},
    {"Police station", "Sandy Shores", kShield, 1853.2f, 3686.6f, 34.3f, false},
    {"Police station", "Paleto Bay", kShield, -446.1f, 6012.9f, 31.7f, false},
    {"Bolingbroke Penitentiary", nullptr, ICON_LOCK, 1845.9f, 2585.9f, 45.7f, false},

    {"Los Santos airport", nullptr, kPlane, -1034.6f, -2733.6f, 13.8f, false},
    {"Airport runway", nullptr, kPlane, -1336.0f, -3044.0f, 13.9f, false},
    {"Airport control tower roof", nullptr, kControl, -982.7f, -2638.2f, 89.5f, false},
    {"Sandy Shores airfield", nullptr, kPlane, 1747.0f, 3273.7f, 41.1f, false},
    {"McKenzie airfield", nullptr, kPlane, 2121.7f, 4796.3f, 41.1f, false},
    {"Fort Zancudo", nullptr, ICON_TRIANGLE_ALERT, -2047.4f, 3132.1f, 32.8f, false},

    {"Del Perro Pier", nullptr, ICON_ANCHOR, -1850.1f, -1231.7f, 13.0f, false},
    {"Pier ferris wheel", nullptr, kFerris, -1670.7f, -1125.0f, 13.0f, false},
    {"Vespucci Beach", nullptr, kUmbrella, -1385.0f, -1530.0f, 0.0f, false},
    {"Paleto Bay pier", nullptr, ICON_ANCHOR, -275.5f, 6635.8f, 7.4f, false},
    {"Chumash pier", nullptr, ICON_ANCHOR, -3426.7f, 967.7f, 8.3f, false},
    {"Merryweather dock", nullptr, ICON_ANCHOR, 486.4f, -3339.7f, 6.1f, false},
    {"Cargo ship", nullptr, ICON_SHIP, 899.7f, -2882.2f, 19.0f, false},
    {"Elysian Island", nullptr, ICON_WAREHOUSE, 338.2f, -2715.9f, 38.5f, false},
    {"Jetsam terminal", nullptr, ICON_WAREHOUSE, 760.4f, -2943.2f, 5.8f, false},

    {"Maze Bank Tower roof", nullptr, kTower, -75.0f, -818.2f, 326.2f, false},
    {"FIB building roof", nullptr, kTower, 150.1f, -754.6f, 262.9f, false},
    {"IAA building roof", nullptr, kTower, 134.1f, -637.9f, 262.9f, false},
    {"Legion Square", nullptr, ICON_LANDMARK, 195.2f, -933.8f, 0.0f, false},
    {"Pacific Standard Bank", nullptr, kVault, 235.0f, 216.4f, 106.3f, false},
    {"Blaine County Savings Bank", nullptr, kVault, -109.3f, 6464.0f, 31.6f, false},
    {"Maze Bank Arena roof", nullptr, kTrophy, -324.3f, -1968.5f, 67.0f, false},
    {"Vinewood sign", nullptr, kStar, 711.4f, 1198.1f, 0.0f, false},
    {"Vinewood Bowl", nullptr, kStage, 686.2f, 578.0f, 130.5f, false},
    {"Galileo Observatory", nullptr, kTelescope, -438.8f, 1076.1f, 352.4f, false},
    {"Kortz Center", nullptr, ICON_LANDMARK, -2243.8f, 264.0f, 174.6f, false},
    {"El Burro Heights oil fields", nullptr, kFactory, 1384.0f, -2057.1f, 52.0f, false},
    {"NOOSE headquarters", nullptr, kShield, 2535.2f, -383.8f, 93.0f, false},

    {"Mount Chiliad", nullptr, ICON_MOUNTAIN_SNOW, 450.7f, 5566.6f, 806.2f, false},
    {"Mount Gordo", nullptr, ICON_MOUNTAIN, 3059.6f, 5564.2f, 197.1f, false},
    {"God's Thumb", nullptr, ICON_MOUNTAIN, -1006.4f, 6272.4f, 1.5f, false},
    {"Northern tip", nullptr, ICON_NAVIGATION, 24.8f, 7644.1f, 19.1f, false},
    {"Calafia train bridge", nullptr, kTrain, -517.9f, 4425.3f, 89.8f, false},
    {"Altruist camp", nullptr, ICON_TENT, -1170.8f, 4926.6f, 224.3f, false},
    {"Hippy camp", nullptr, ICON_TENT, 2476.7f, 3789.6f, 41.2f, false},
    {"Stab City", nullptr, ICON_TENT, 127.0f, 3714.4f, 46.8f, false},
    {"Grapeseed", nullptr, ICON_MAP_PIN, 1680.0f, 4800.0f, 0.0f, false},
    {"Chumash", nullptr, ICON_MAP_PIN, -3192.6f, 1100.0f, 20.2f, false},
    {"Marlowe Vineyards", nullptr, kWine, -1869.0f, 2095.7f, 139.1f, false},
    {"Weed farm", nullptr, kTrees, 2208.8f, 5578.2f, 53.7f, false},
    {"Humane Labs", nullptr, kHazard, 3618.5f, 3755.8f, 28.7f, false},
    {"Trevor's meth lab", nullptr, kFactory, 1391.8f, 3608.7f, 39.0f, false},
    {"Wind farm", nullptr, kWind, 2354.0f, 1830.3f, 101.1f, false},
    {"Satellite dishes", nullptr, kDish, 2062.1f, 2942.1f, 47.4f, false},
    {"Rebel Radio", nullptr, kRadio, 736.2f, 2583.1f, 79.6f, false},
    {"Power station chimney", nullptr, kFactory, 2732.9f, 1577.5f, 83.7f, false},
    {"Airplane graveyard", nullptr, kPlane, 2395.1f, 3049.6f, 60.1f, false},
    {"Quarry", nullptr, kPickaxe, 2954.2f, 2783.4f, 41.0f, false},
    {"Mineshaft", nullptr, kPickaxe, -595.3f, 2086.0f, 131.4f, false},
};

enum class Land { Exact, Near, Top };

struct Teleport {
    bool active = false;
    int entity = 0;
    bool vehicle = false;
    bool findFloor = false;
    float x = 0, y = 0, hover = 0, hint = 0;
    double started = 0;
} tp;

struct CarMark {
    int vehicle = 0;
    float x = 0, y = 0, z = 0;
};

V3 undoPos;
bool canUndo = false;
double nextMarkers = 0;
std::vector<core::Marker> placeMarks;
std::vector<CarMark> carMarks;

bool speedScaled = false;

bool clockPaused = false;

std::string Label(const char* code) {
    if (!code || !*code || !n::DOES_TEXT_LABEL_EXIST(code)) return {};
    const char* t = n::GET_FILENAME_FOR_AUDIO_CONVERSATION(code);
    if (!t || !*t || std::string(t) == "NULL") return {};
    return t;
}

std::string PlaceName(const Place& p) {
    if (!p.area) return p.name;
    std::string zone = Label(n::GET_NAME_OF_ZONE(p.x, p.y, p.z));
    return std::string(p.name) + ", " + (zone.empty() ? std::string(p.area) : zone);
}

int TpEntity(bool& vehicle) {
    vehicle = st.vehicle != 0;
    return st.vehicle ? st.vehicle : st.ped;
}

void PutAt(int e, bool vehicle, float x, float y, float z) {
    n::SET_ENTITY_COORDS_NO_OFFSET(e, x, y, z, 0, 0, 0);
    n::SET_ENTITY_VELOCITY(e, 0, 0, 0);
    if (vehicle) n::SET_VEHICLE_ON_GROUND_PROPERLY(e, 5.0f);
}

void Finish(bool ok) {
    if (tp.entity && n::DOES_ENTITY_EXIST(tp.entity)) n::FREEZE_ENTITY_POSITION(tp.entity, 0);
    n::CLEAR_FOCUS();
    if (!ok) Note("Could not find the ground there");
    tp = Teleport{};
}

void StartTeleport(float x, float y, float z, Land how) {
    if (!st.ped || !st.alive) {
        Note("Teleport works when your character is alive");
        return;
    }
    bool vehicle = false;
    int e = TpEntity(vehicle);
    undoPos = n::GET_ENTITY_COORDS(e, false);
    canUndo = true;
    if (tp.active) Finish(true);
    if (how == Land::Exact) {
        n::REQUEST_COLLISION_AT_COORD(x, y, z);
        PutAt(e, vehicle, x, y, z);
        return;
    }
    bool findFloor = how == Land::Near && z != 0.0f;
    float approx = n::GET_APPROX_HEIGHT_FOR_POINT(x, y);
    tp.active = true;
    tp.entity = e;
    tp.vehicle = vehicle;
    tp.findFloor = findFloor;
    tp.x = x;
    tp.y = y;
    tp.hint = z;
    tp.hover = findFloor ? z + 0.5f : (approx > -100.0f && approx < 1500.0f ? approx : 150.0f) + 5.0f;
    tp.started = st.time;
    n::FREEZE_ENTITY_POSITION(e, 1);
    n::SET_ENTITY_COORDS_NO_OFFSET(e, x, y, tp.hover, 0, 0, 0);
    n::SET_FOCUS_POS_AND_VEL(x, y, tp.hover, 0, 0, 0);
}

void LandAt(float groundZ) {
    n::FREEZE_ENTITY_POSITION(tp.entity, 0);
    PutAt(tp.entity, tp.vehicle, tp.x, tp.y, groundZ + (tp.vehicle ? 1.5f : 1.0f));
    Finish(true);
}

void TeleportTick() {
    if (!tp.active) return;
    if (!n::DOES_ENTITY_EXIST(tp.entity)) {
        Finish(true);
        return;
    }
    n::FREEZE_ENTITY_POSITION(tp.entity, 1);
    n::SET_ENTITY_COORDS_NO_OFFSET(tp.entity, tp.x, tp.y, tp.hover, 0, 0, 0);
    n::REQUEST_COLLISION_AT_COORD(tp.x, tp.y, tp.hover);
    n::SET_FOCUS_POS_AND_VEL(tp.x, tp.y, tp.hover, 0, 0, 0);
    double age = st.time - tp.started;
    bool loaded = n::HAS_COLLISION_LOADED_AROUND_ENTITY(tp.entity) != 0;
    float gz = 0;
    if (tp.findFloor) {
        if (loaded || age > 2.0) {
            float top = tp.hint + 1.5f;
            if (n::GET_GROUND_Z_FOR_3D_COORD(tp.x, tp.y, top, &gz, 0, 0) && gz > tp.hint - 4.0f && gz < top) {
                float wh = 0;
                if (n::GET_WATER_HEIGHT(tp.x, tp.y, top, &wh) && wh > gz && wh < top) gz = wh;
                LandAt(gz);
                return;
            }
        }
        if (age < 8.0 && !(loaded && age > 4.0)) return;
        tp.findFloor = false;
        tp.started = st.time - 2.0;
        age = 2.0;
    }
    if ((loaded || age > 2.0) && n::GET_GROUND_Z_FOR_3D_COORD(tp.x, tp.y, 1000.0f, &gz, 0, 0) && gz != 0.0f) {
        float wh = 0;
        if (n::GET_WATER_HEIGHT(tp.x, tp.y, gz + 50.0f, &wh) && wh > gz) gz = wh;
        LandAt(gz);
        return;
    }
    if (age < 8.0) return;
    float wh = 0;
    float z = n::GET_APPROX_HEIGHT_FOR_POINT(tp.x, tp.y);
    if (n::GET_WATER_HEIGHT(tp.x, tp.y, 100.0f, &wh) && wh > z) z = wh;
    LOG("teleport used the rough height %.1f at %.0f, %.0f", z, tp.x, tp.y);
    LandAt(z + 1.0f);
}

float HalfSize(int e, bool length) {
    shv::NVec3 lo{}, hi{};
    n::GET_MODEL_DIMENSIONS(n::GET_ENTITY_MODEL(e), &lo, &hi);
    float w = (hi.x - lo.x) * 0.5f, l = (hi.y - lo.y) * 0.5f;
    return std::clamp(length ? std::max(w, l) : w, 0.5f, 15.0f);
}

V3 Beside(int v) {
    V3 p = n::GET_ENTITY_COORDS(v, false);
    float h = n::GET_ENTITY_HEADING(v) * 3.14159265f / 180.0f;
    float own = st.vehicle ? HalfSize(st.vehicle, true) : 0.5f;
    float d = HalfSize(v, false) + own + 1.0f;
    return {p.x - std::cos(h) * d, p.y - std::sin(h) * d, p.z + 0.5f};
}

bool GoToCar(float x, float y, float z) {
    for (const CarMark& c : carMarks) {
        if (std::fabs(c.x - x) > 3.0f || std::fabs(c.y - y) > 3.0f || std::fabs(c.z - z) > 3.0f) continue;
        int v = c.vehicle;
        if (!n::DOES_ENTITY_EXIST(v)) {
            Note("That vehicle is gone");
            return true;
        }
        if (v == st.vehicle) {
            Note("You are already in it");
            return true;
        }
        if (!st.ped || !st.alive) {
            Note("Teleport works when your character is alive");
            return true;
        }
        if (!n::IS_ENTITY_DEAD(v, 0) && n::IS_VEHICLE_SEAT_FREE(v, -1, 0)) {
            if (tp.active) Finish(true);
            canUndo = false;
            n::SET_PED_INTO_VEHICLE(st.ped, v, -1);
            return true;
        }
        V3 side = Beside(v);
        StartTeleport(side.x, side.y, side.z, Land::Near);
        return true;
    }
    return false;
}

float MapYaw(float heading) {
    const float d = 3.14159265f / 180.0f;
    float h = heading * d;
    return std::atan2(-std::cos(h), -std::sin(h));
}

const char* CarIcon(uint32_t model) {
    if (n::IS_THIS_MODEL_A_PLANE(model) || n::IS_THIS_MODEL_A_HELI(model)) return kPlane;
    if (n::IS_THIS_MODEL_A_BOAT(model)) return kBoat;
    if (n::IS_THIS_MODEL_A_BIKE(model) || n::IS_THIS_MODEL_A_BICYCLE(model)) return kBike;
    return kCar;
}

void AddCar(std::vector<core::Marker>& marks, int v, const char* how) {
    if (!v || v == st.vehicle || !n::DOES_ENTITY_EXIST(v) || !n::IS_ENTITY_A_VEHICLE(v)) return;
    for (const CarMark& c : carMarks)
        if (c.vehicle == v) return;
    V3 p = n::GET_ENTITY_COORDS(v, false);
    uint32_t model = (uint32_t)n::GET_ENTITY_MODEL(v);
    core::Marker mk;
    mk.type = core::MarkerType::Vehicle;
    mk.name = VehicleName(model) + how;
    mk.x = p.x;
    mk.y = -p.y;
    mk.z = p.z;
    mk.icon = CarIcon(model);
    marks.push_back(mk);
    carMarks.push_back({v, p.x, p.y, p.z});
}

bool FindWaypoint(V3& out) {
    int listed = n::GET_WAYPOINT_BLIP_ENUM_ID();
    const int sprites[2] = {listed > 0 ? listed : 8, 8};
    for (int i = 0; i < 2; ++i) {
        if (i == 1 && sprites[1] == sprites[0]) break;
        int s = sprites[i];
        bool spare = false;
        V3 spareAt{};
        int b = n::GET_FIRST_BLIP_INFO_ID(s);
        for (int guard = 0; guard < 32 && b && n::DOES_BLIP_EXIST(b); ++guard, b = n::GET_NEXT_BLIP_INFO_ID(s)) {
            V3 w = n::GET_BLIP_INFO_ID_COORD(b);
            if (w.x == 0.0f && w.y == 0.0f) continue;
            if (n::GET_BLIP_INFO_ID_TYPE(b) == 4) {
                out = w;
                return true;
            }
            if (!spare) {
                spare = true;
                spareAt = w;
            }
        }
        if (spare) {
            out = spareAt;
            return true;
        }
    }
    return false;
}

void GoToWaypoint() {
    if (!st.ped || !st.alive) {
        Note("Teleport works when your character is alive");
        return;
    }
    V3 w{};
    if (!FindWaypoint(w)) {
        LOG("teleport to waypoint: none found, waypoint active %d", n::IS_WAYPOINT_ACTIVE() ? 1 : 0);
        Note("Put a waypoint on the game's map first");
        return;
    }
    LOG("teleport to waypoint at %.0f, %.0f", w.x, w.y);
    StartTeleport(w.x, w.y, 0.0f, Land::Top);
    Note("Teleporting to your waypoint");
}

void MarkersTick() {
    if (st.time < nextMarkers) return;
    nextMarkers = st.time + (st.mapVisible ? 0.1 : 0.5);
    std::vector<core::Marker> marks;
    marks.reserve(placeMarks.size() + 16);
    if (st.ped) {
        core::Marker me;
        me.type = core::MarkerType::Player;
        me.name = "You";
        me.x = st.pos.x;
        me.y = -st.pos.y;
        me.z = st.pos.z;
        float heading = st.vehicle ? n::GET_ENTITY_HEADING(st.vehicle) : st.heading;
        me.yaw = MapYaw(heading);
        marks.push_back(me);
    }
    V3 w{};
    if (FindWaypoint(w)) {
        core::Marker wp;
        wp.type = core::MarkerType::Beacon;
        wp.name = "Waypoint";
        wp.x = w.x;
        wp.y = -w.y;
        wp.z = 0;
        marks.push_back(wp);
    }
    carMarks.clear();
    if (st.ped) {
        AddCar(marks, n::GET_PLAYERS_LAST_VEHICLE(), ", last used");
        for (int v : SpawnedCars())
            if (carMarks.size() < 12) AddCar(marks, v, ", spawned");
    }
    marks.insert(marks.end(), placeMarks.begin(), placeMarks.end());
    std::vector<core::Marker> missions = MissionMarkers();
    marks.insert(marks.end(), missions.begin(), missions.end());
    bool undo = canUndo;
    WithModel([&](core::Model& m) {
        m.markers = std::move(marks);
        m.canUndoTeleport = undo;
        m.inWorld = st.ped != 0;
    });
}

void SpeedTick() {
    float v = std::clamp(Value("game_speed"), 0.1f, 1.0f);
    if (std::fabs(v - 1.0f) < 0.001f) {
        if (speedScaled) n::SET_TIME_SCALE(1.0f);
        speedScaled = false;
        return;
    }
    n::SET_TIME_SCALE(v);
    speedScaled = true;
}

void ClockTick() {
    if (On("stop_time")) {
        n::PAUSE_CLOCK(1);
        clockPaused = true;
    } else if (clockPaused) {
        n::PAUSE_CLOCK(0);
        clockPaused = false;
    }
}

}

void WorldInit(core::Model& m) {
    (void)m;
    std::vector<core::Location> places;
    placeMarks.clear();
    std::unordered_map<std::string, int> seen;
    for (const Place& p : kPlaces) {
        std::string name = PlaceName(p);
        int k = ++seen[name];
        if (k > 1) name += " " + std::to_string(k);
        core::Location l;
        l.name = name;
        l.x = p.x;
        l.y = -p.y;
        l.z = p.z;
        l.icon = p.icon;
        places.push_back(l);
        core::Marker mk;
        mk.type = p.home ? core::MarkerType::Base : core::MarkerType::Place;
        mk.name = name;
        mk.x = p.x;
        mk.y = -p.y;
        mk.z = p.z;
        mk.icon = p.icon;
        placeMarks.push_back(mk);
    }
    LOG("map: %zu places", places.size());
    WithModel([&](core::Model& mm) {
        mm.places = std::move(places);
        mm.mapDrawn = true;
        mm.mapWords.chips = {"Vehicles", "Houses", "Waypoint", "Places"};
        mm.mapWords.empty = "Click anywhere to teleport";
        mm.mapWords.search = "Search places";
        mm.mapWords.photos = "";
        mm.mapWords.photosMore = "";
        mm.teleport = [](float x, float y, float z, bool useZ) {
            Post([x, y, z, useZ] {
                if (useZ && GoToCar(x, -y, z)) return;
                StartTeleport(x, -y, z, useZ && z != 0.0f ? Land::Near : Land::Top);
            });
        };
        mm.undoTeleport = [] {
            Post([] {
                if (canUndo) StartTeleport(undoPos.x, undoPos.y, undoPos.z, Land::Exact);
            });
        };
    });
    Ready("map", true);
    Ready("waypoint_tp", true);
    Ready("game_speed", true);
    Ready("stop_time", true);
}

void TeleportTo(float x, float y, float z) { StartTeleport(x, y, z, z != 0.0f ? Land::Near : Land::Top); }

void WorldTick() {
    TeleportTick();
    if (Pressed("waypoint_tp")) GoToWaypoint();
    MarkersTick();
    SpeedTick();
    ClockTick();
}

void WorldOff() {
    if (tp.active) Finish(true);
    carMarks.clear();
    if (speedScaled) n::SET_TIME_SCALE(1.0f);
    speedScaled = false;
    if (clockPaused) n::PAUSE_CLOCK(0);
    clockPaused = false;
}

}
