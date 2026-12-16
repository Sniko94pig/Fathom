#include "game/internal.h"
#include "ingame/log.h"
#include "ui/icons.h"
#include <algorithm>
#include <cmath>
#include <string>
#include <unordered_map>

namespace gtav {

namespace {

const char* const kCar = PIC_CAR;
const char* const kPlane = PIC_PLANE;
const char* const kBoat = "\xee\x8d\xbe";
const char* const kBike = "\xee\x87\x92";
const char* const kMartini = "\xee\x8b\xa3";
const char* const kBeer = "\xee\x8b\x8f";
const char* const kShirt = PIC_SHIRT;
const char* const kScissors = "\xee\x85\x8e";
const char* const kWrench = PIC_GARAGE;
const char* const kHospital = PIC_HOSPITAL;
const char* const kShield = PIC_POLICE;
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
    {"Michael's house", nullptr, PIC_HOUSE, -827.1f, 176.4f, 70.5f, true},
    {"Franklin's house", nullptr, PIC_HOUSE, 10.9f, 545.7f, 175.4f, true},
    {"Franklin's old house", nullptr, PIC_HOUSE, -18.0f, -1456.9f, 30.5f, true},
    {"Trevor's trailer", nullptr, PIC_HOUSE, 1982.1f, 3829.4f, 32.4f, true},
    {"Floyd's apartment", nullptr, PIC_HOUSE, -1157.1f, -1512.7f, 4.2f, true},
    {"Trevor's office in the strip club", nullptr, PIC_HOUSE, 96.2f, -1290.7f, 29.3f, true},
    {"Lester's house", nullptr, PIC_HOUSE, 1273.9f, -1719.3f, 54.8f, true},
    {"Devin Weston's house", nullptr, PIC_HOUSE, -2639.9f, 1866.8f, 160.1f, true},

    {"Vanilla Unicorn strip club", nullptr, kMartini, 126.1f, -1278.6f, 29.3f, false},
    {"Yellow Jack Inn", nullptr, kBeer, 1986.2f, 3054.3f, 47.2f, false},

    {"Ammu-Nation", "Little Seoul", PIC_GUN, -662.0f, -933.5f, 21.8f, false},
    {"Ammu-Nation", "Cypress Flats", PIC_GUN, 809.7f, -2159.1f, 29.6f, false},
    {"Ammu-Nation", "Sandy Shores", PIC_GUN, 1692.7f, 3761.4f, 34.7f, false},
    {"Ammu-Nation", "Paleto Bay", PIC_GUN, -331.2f, 6085.4f, 31.5f, false},
    {"Ammu-Nation", "Hawick", PIC_GUN, 253.6f, -51.0f, 69.9f, false},
    {"Ammu-Nation", "Pillbox Hill", PIC_GUN, 23.0f, -1105.7f, 29.8f, false},
    {"Ammu-Nation", "Tataviam Mountains", PIC_GUN, 2567.5f, 292.6f, 108.7f, false},
    {"Ammu-Nation", "Route 68", PIC_GUN, -1118.6f, 2700.1f, 18.6f, false},
    {"Ammu-Nation", "La Mesa", PIC_GUN, 841.9f, -1035.3f, 28.2f, false},
    {"Ammu-Nation", "Morningwood", PIC_GUN, -1304.2f, -395.1f, 36.7f, false},
    {"Ammu-Nation", "Chumash", PIC_GUN, -3173.3f, 1088.9f, 20.8f, false},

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
    {"Bolingbroke Penitentiary", nullptr, PIC_PRISON, 1845.9f, 2585.9f, 45.7f, false},

    {"Los Santos airport", nullptr, kPlane, -1034.6f, -2733.6f, 13.8f, false},
    {"Airport runway", nullptr, kPlane, -1336.0f, -3044.0f, 13.9f, false},
    {"Airport control tower roof", nullptr, kControl, -982.7f, -2638.2f, 89.5f, false},
    {"Sandy Shores airfield", nullptr, kPlane, 1747.0f, 3273.7f, 41.1f, false},
    {"McKenzie airfield", nullptr, kPlane, 2121.7f, 4796.3f, 41.1f, false},
    {"Fort Zancudo", nullptr, PIC_MILITARY, -2047.4f, 3132.1f, 32.8f, false},

    {"Del Perro Pier", nullptr, PIC_ANCHOR, -1850.1f, -1231.7f, 13.0f, false},
    {"Pier ferris wheel", nullptr, kFerris, -1670.7f, -1125.0f, 13.0f, false},
    {"Vespucci Beach", nullptr, kUmbrella, -1385.0f, -1530.0f, 0.0f, false},
    {"Paleto Bay pier", nullptr, PIC_ANCHOR, -275.5f, 6635.8f, 7.4f, false},
    {"Chumash pier", nullptr, PIC_ANCHOR, -3426.7f, 967.7f, 8.3f, false},
    {"Merryweather dock", nullptr, PIC_ANCHOR, 486.4f, -3339.7f, 6.1f, false},
    {"Cargo ship", nullptr, PIC_SHIP, 899.7f, -2882.2f, 19.0f, false},
    {"Elysian Island", nullptr, PIC_CRANE, 338.2f, -2715.9f, 38.5f, false},
    {"Jetsam terminal", nullptr, PIC_CRANE, 760.4f, -2943.2f, 5.8f, false},

    {"Maze Bank Tower roof", nullptr, kTower, -75.0f, -818.2f, 326.2f, false},
    {"FIB building roof", nullptr, kTower, 150.1f, -754.6f, 262.9f, false},
    {"IAA building roof", nullptr, kTower, 134.1f, -637.9f, 262.9f, false},
    {"Legion Square", nullptr, PIC_MONUMENT, 195.2f, -933.8f, 0.0f, false},
    {"Pacific Standard Bank", nullptr, kVault, 235.0f, 216.4f, 106.3f, false},
    {"Blaine County Savings Bank", nullptr, kVault, -109.3f, 6464.0f, 31.6f, false},
    {"Maze Bank Arena roof", nullptr, kTrophy, -324.3f, -1968.5f, 67.0f, false},
    {"Vinewood sign", nullptr, kStar, 711.4f, 1198.1f, 0.0f, false},
    {"Vinewood Bowl", nullptr, kStage, 686.2f, 578.0f, 130.5f, false},
    {"Galileo Observatory", nullptr, kTelescope, -438.8f, 1076.1f, 352.4f, false},
    {"Kortz Center", nullptr, PIC_MONUMENT, -2243.8f, 264.0f, 174.6f, false},
    {"El Burro Heights oil fields", nullptr, kFactory, 1384.0f, -2057.1f, 52.0f, false},
    {"NOOSE headquarters", nullptr, kShield, 2535.2f, -383.8f, 93.0f, false},

    {"Mount Chiliad", nullptr, PIC_MOUNTAIN, 450.7f, 5566.6f, 806.2f, false},
    {"Mount Gordo", nullptr, PIC_MOUNTAIN, 3059.6f, 5564.2f, 197.1f, false},
    {"God's Thumb", nullptr, PIC_MOUNTAIN, -1006.4f, 6272.4f, 1.5f, false},
    {"Northern tip", nullptr, PIC_FLAG, 24.8f, 7644.1f, 19.1f, false},
    {"Calafia train bridge", nullptr, kTrain, -517.9f, 4425.3f, 89.8f, false},
    {"Altruist camp", nullptr, PIC_TENT, -1170.8f, 4926.6f, 224.3f, false},
    {"Hippy camp", nullptr, PIC_TENT, 2476.7f, 3789.6f, 41.2f, false},
    {"Stab City", nullptr, PIC_TENT, 127.0f, 3714.4f, 46.8f, false},
    {"Grapeseed", nullptr, PIC_TOWN, 1680.0f, 4800.0f, 0.0f, false},
    {"Chumash", nullptr, PIC_TOWN, -3192.6f, 1100.0f, 20.2f, false},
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
    {"LTD Gasoline (store to rob)", "Little Seoul", PIC_SHOP, -707.5f, -914.3f, 19.2f, false},
    {"LTD Gasoline (store to rob)", "Davis", PIC_SHOP, -48.5f, -1757.5f, 29.4f, false},
    {"LTD Gasoline (store to rob)", "Mirror Park", PIC_SHOP, 1163.4f, -323.8f, 69.2f, false},
    {"LTD Gasoline (store to rob)", "Grapeseed", PIC_SHOP, 1698.4f, 4924.4f, 42.1f, false},
    {"LTD Gasoline (store to rob)", "Richman Glen", PIC_SHOP, -1820.5f, 792.5f, 138.1f, false},
    {"Scoops Liquor Barn (store to rob)", "Route 68", PIC_SHOP, 1166.0f, 2708.9f, 38.2f, false},
    {"Rob's Liquor (store to rob)", "Banham Canyon", PIC_SHOP, -2968.2f, 390.9f, 15.0f, false},
    {"Rob's Liquor (store to rob)", "Vespucci Canals", PIC_SHOP, -1222.9f, -907.0f, 12.3f, false},
    {"Rob's Liquor (store to rob)", "Murrieta Heights", PIC_SHOP, 1135.8f, -982.3f, 46.4f, false},
    {"Rob's Liquor (store to rob)", "Morningwood", PIC_SHOP, -1487.6f, -379.1f, 40.2f, false},
    {"24/7 Supermarket (store to rob)", "Chumash", PIC_SHOP, -3241.9f, 1001.5f, 12.8f, false},
    {"24/7 Supermarket (store to rob)", "Banham Canyon", PIC_SHOP, -3038.9f, 585.9f, 7.9f, false},
    {"24/7 Supermarket (store to rob)", "Harmony", PIC_SHOP, 547.4f, 2671.7f, 42.2f, false},
    {"24/7 Supermarket (store to rob)", "Tataviam Mountains", PIC_SHOP, 2557.5f, 382.3f, 108.6f, false},
    {"24/7 Supermarket (store to rob)", "Grand Senora Desert", PIC_SHOP, 2678.9f, 3280.7f, 55.2f, false},
    {"24/7 Supermarket (store to rob)", "Mount Chiliad", PIC_SHOP, 1729.2f, 6414.1f, 35.0f, false},
    {"24/7 Supermarket (store to rob)", "Sandy Shores", PIC_SHOP, 1961.5f, 3740.7f, 32.3f, false},
    {"24/7 Supermarket (store to rob)", "Strawberry", PIC_SHOP, 25.7f, -1347.3f, 29.5f, false},
    {"24/7 Supermarket (store to rob)", "Downtown Vinewood", PIC_SHOP, 373.9f, 325.9f, 103.6f, false},
    {"Liquor Ace (store to rob)", "Sandy Shores", PIC_SHOP, 1392.6f, 3604.7f, 35.0f, false},
    {"Spaceship part 1", "Los Santos International Airport", PIC_ALIEN, -1218.0f, -3502.8f, 0.0f, false},
    {"Spaceship part 2", "Elysian Island", PIC_ALIEN, 338.5f, -2753.0f, 0.0f, false},
    {"Spaceship part 3", "Elysian Island", PIC_ALIEN, 627.2f, -3242.8f, 0.0f, false},
    {"Spaceship part 4", "El Burro Heights", PIC_ALIEN, 1129.0f, -2620.0f, 0.0f, false},
    {"Spaceship part 5", "El Burro Heights", PIC_ALIEN, 1586.7f, -2807.8f, 0.0f, false},
    {"Spaceship part 6", "El Burro Heights", PIC_ALIEN, 1744.0f, -1616.7f, 0.0f, false},
    {"Spaceship part 7", "Murrieta Heights", PIC_ALIEN, 1239.9f, -1092.6f, 0.0f, false},
    {"Spaceship part 8", "Rancho", PIC_ALIEN, 383.2f, -2127.5f, 0.0f, false},
    {"Spaceship part 9", "Davis", PIC_ALIEN, 291.4f, -1443.5f, 0.0f, false},
    {"Spaceship part 10", "Strawberry", PIC_ALIEN, 19.7f, -1206.5f, 0.0f, false},
    {"Spaceship part 11", "Textile City", PIC_ALIEN, 469.5f, -724.6f, 0.0f, false},
    {"Spaceship part 12", "Textile City", PIC_ALIEN, 204.2f, -563.7f, 0.0f, false},
    {"Spaceship part 13", "Textile City", PIC_ALIEN, 165.2f, -560.3f, 0.0f, false},
    {"Spaceship part 14", "Burton", PIC_ALIEN, -226.0f, -230.8f, 0.0f, false},
    {"Spaceship part 15", "Burton", PIC_ALIEN, -410.2f, -152.3f, 0.0f, false},
    {"Spaceship part 16", "Vespucci Canals", PIC_ALIEN, -906.4f, -1157.5f, 0.0f, false},
    {"Spaceship part 17", "Backlot City", PIC_ALIEN, -1181.1f, -521.7f, 0.0f, false},
    {"Spaceship part 18", "GWC and Golfing Society", PIC_ALIEN, -1179.5f, -67.2f, 0.0f, false},
    {"Spaceship part 19", "Vinewood Hills", PIC_ALIEN, 20.9f, 641.8f, 0.0f, false},
    {"Spaceship part 20", "Vinewood Hills", PIC_ALIEN, 81.2f, 819.2f, 0.0f, false},
    {"Spaceship part 21", "Vinewood Hills", PIC_ALIEN, -403.3f, 1102.9f, 0.0f, false},
    {"Spaceship part 22", "Richman Glen", PIC_ALIEN, -1524.5f, 865.1f, 0.0f, false},
    {"Spaceship part 23", "Tongva Hills", PIC_ALIEN, -1894.6f, 1386.0f, 0.0f, false},
    {"Spaceship part 24", "Banham Canyon", PIC_ALIEN, -2821.3f, 1447.0f, 0.0f, false},
    {"Spaceship part 25", "Tongva Hills", PIC_ALIEN, -1947.6f, 1937.9f, 0.0f, false},
    {"Spaceship part 26", "Tongva Hills", PIC_ALIEN, -1443.7f, 2120.8f, 0.0f, false},
    {"Spaceship part 27", "Grand Senora Desert", PIC_ALIEN, 169.0f, 2217.4f, 0.0f, false},
    {"Spaceship part 28", "Grand Senora Desert", PIC_ALIEN, 809.3f, 1841.4f, 0.0f, false},
    {"Spaceship part 29", "Land Act Dam", PIC_ALIEN, 1681.2f, 44.8f, 0.0f, false},
    {"Spaceship part 30", "Tataviam Mountains", PIC_ALIEN, 1966.4f, 558.5f, 0.0f, false},
    {"Spaceship part 31", "Tataviam Mountains", PIC_ALIEN, 2903.4f, 800.6f, 0.0f, false},
    {"Spaceship part 32", "RON Alternates Wind Farm", PIC_ALIEN, 3146.3f, 2187.4f, 0.0f, false},
    {"Spaceship part 33", "Grand Senora Desert", PIC_ALIEN, 1375.6f, 2171.5f, 0.0f, false},
    {"Spaceship part 34", "Grand Senora Desert", PIC_ALIEN, 1970.2f, 2923.1f, 0.0f, false},
    {"Spaceship part 35", "Sandy Shores", PIC_ALIEN, 1920.3f, 3465.3f, 0.0f, false},
    {"Spaceship part 36", "Sandy Shores", PIC_ALIEN, 2516.5f, 3790.8f, 0.0f, false},
    {"Spaceship part 37", "Sandy Shores", PIC_ALIEN, 1470.4f, 3850.2f, 0.0f, false},
    {"Spaceship part 38", "Grand Senora Desert", PIC_ALIEN, 883.9f, 2865.9f, 0.0f, false},
    {"Spaceship part 39", "Zancudo River", PIC_ALIEN, 70.5f, 3275.8f, 0.0f, false},
    {"Spaceship part 40", "Zancudo River", PIC_ALIEN, -390.4f, 2960.1f, 0.0f, false},
    {"Spaceship part 41", "Mount Josiah", PIC_ALIEN, -581.1f, 3581.9f, 0.0f, false},
    {"Spaceship part 42", "Cassidy Creek", PIC_ALIEN, -529.5f, 4441.7f, 0.0f, false},
    {"Spaceship part 43", "Raton Canyon", PIC_ALIEN, -1927.7f, 4610.5f, 0.0f, false},
    {"Spaceship part 44", "Paleto Cove", PIC_ALIEN, -1450.8f, 5415.9f, 0.0f, false},
    {"Spaceship part 45", "Paleto Forest", PIC_ALIEN, -503.4f, 5659.1f, 0.0f, false},
    {"Spaceship part 46", "Paleto Bay", PIC_ALIEN, -382.2f, 6092.4f, 0.0f, false},
    {"Spaceship part 47", "Paleto Bay", PIC_ALIEN, 447.6f, 6451.2f, 0.0f, false},
    {"Spaceship part 48", "Mount Chiliad", PIC_ALIEN, 2195.4f, 5600.6f, 0.0f, false},
    {"Spaceship part 49", "Grapeseed", PIC_ALIEN, 2440.8f, 4781.2f, 0.0f, false},
    {"Spaceship part 50", "San Chianski Mountain Range", PIC_ALIEN, 3817.3f, 4443.1f, 0.0f, false},
    {"Letter scrap 1", "Los Santos International Airport", PIC_DATABOX, -1045.6f, -2727.0f, 0.0f, false},
    {"Letter scrap 2", "Los Santos International Airport", PIC_DATABOX, -924.3f, -2536.8f, 0.0f, false},
    {"Letter scrap 3", "Elysian Island", PIC_DATABOX, -82.6f, -2731.1f, 0.0f, false},
    {"Letter scrap 4", "Terminal", PIC_DATABOX, 1027.7f, -3026.6f, 0.0f, false},
    {"Letter scrap 5", "Cypress Flats", PIC_DATABOX, 737.9f, -2297.5f, 0.0f, false},
    {"Letter scrap 6", "El Burro Heights", PIC_DATABOX, 1499.1f, -2106.1f, 0.0f, false},
    {"Letter scrap 7", "Pacific Ocean", PIC_DATABOX, 2870.1f, -1390.8f, 0.0f, false},
    {"Letter scrap 8", "Davis", PIC_DATABOX, 74.3f, -1968.7f, 0.0f, false},
    {"Letter scrap 9", "Davis", PIC_DATABOX, -10.5f, -1746.3f, 0.0f, false},
    {"Letter scrap 10", "Pillbox Hill", PIC_DATABOX, -121.1f, -970.0f, 0.0f, false},
    {"Letter scrap 11", "La Mesa", PIC_DATABOX, 658.0f, -1030.2f, 0.0f, false},
    {"Letter scrap 12", "East Vinewood", PIC_DATABOX, 1098.7f, -209.4f, 0.0f, false},
    {"Letter scrap 13", "Vinewood Racetrack", PIC_DATABOX, 1048.2f, 161.1f, 0.0f, false},
    {"Letter scrap 14", "Hawick", PIC_DATABOX, 272.1f, -199.5f, 0.0f, false},
    {"Letter scrap 15", "Alta", PIC_DATABOX, 77.9f, -436.4f, 0.0f, false},
    {"Letter scrap 16", "West Vinewood", PIC_DATABOX, -357.8f, 54.1f, 0.0f, false},
    {"Letter scrap 17", "La Puerta", PIC_DATABOX, -1036.7f, -1268.9f, 0.0f, false},
    {"Letter scrap 18", "Vespucci Beach", PIC_DATABOX, -1382.9f, -1404.0f, 0.0f, false},
    {"Letter scrap 19", "Del Perro Beach", PIC_DATABOX, -1815.6f, -1200.4f, 0.0f, false},
    {"Letter scrap 20", "Backlot City", PIC_DATABOX, -1252.4f, -498.8f, 0.0f, false},
    {"Letter scrap 21", "Pacific Bluffs", PIC_DATABOX, -1727.6f, -190.3f, 0.0f, false},
    {"Letter scrap 22", "Pacific Bluffs", PIC_DATABOX, -2318.2f, 222.8f, 0.0f, false},
    {"Letter scrap 23", "Pacific Bluffs", PIC_DATABOX, -3034.9f, 45.2f, 0.0f, false},
    {"Letter scrap 24", "Tongva Hills", PIC_DATABOX, -1530.5f, 1396.5f, 0.0f, false},
    {"Letter scrap 25", "Vinewood Hills", PIC_DATABOX, -139.3f, 872.8f, 0.0f, false},
    {"Letter scrap 26", "Vinewood Hills", PIC_DATABOX, 676.1f, 1197.9f, 0.0f, false},
    {"Letter scrap 27", "Vinewood Hills", PIC_DATABOX, -421.5f, 1588.3f, 0.0f, false},
    {"Letter scrap 28", "Great Chaparral", PIC_DATABOX, -596.3f, 2087.8f, 0.0f, false},
    {"Letter scrap 29", "Grand Senora Desert", PIC_DATABOX, 182.6f, 2264.3f, 0.0f, false},
    {"Letter scrap 30", "Redwood Lights Track", PIC_DATABOX, 929.8f, 2448.1f, 0.0f, false},
    {"Letter scrap 31", "Pacific Ocean", PIC_DATABOX, 3089.6f, 1639.5f, 0.0f, false},
    {"Letter scrap 32", "RON Alternates Wind Farm", PIC_DATABOX, 3087.6f, 2212.7f, 0.0f, false},
    {"Letter scrap 33", "Sandy Shores", PIC_DATABOX, 1566.2f, 3577.9f, 0.0f, false},
    {"Letter scrap 34", "Grand Senora Desert", PIC_DATABOX, 1300.4f, 2999.4f, 0.0f, false},
    {"Letter scrap 35", "Grand Senora Desert", PIC_DATABOX, 270.8f, 2868.7f, 0.0f, false},
    {"Letter scrap 36", "Great Chaparral", PIC_DATABOX, -287.6f, 2855.8f, 0.0f, false},
    {"Letter scrap 37", "Zancudo River", PIC_DATABOX, -870.5f, 2749.6f, 0.0f, false},
    {"Letter scrap 38", "Lago Zancudo", PIC_DATABOX, -2367.3f, 2653.0f, 0.0f, false},
    {"Letter scrap 39", "Raton Canyon", PIC_DATABOX, -1596.5f, 4278.8f, 0.0f, false},
    {"Letter scrap 40", "Mount Chiliad", PIC_DATABOX, 3.3f, 4352.3f, 0.0f, false},
    {"Letter scrap 41", "Galilee", PIC_DATABOX, 1332.5f, 4315.8f, 0.0f, false},
    {"Letter scrap 42", "Grapeseed", PIC_DATABOX, 1871.8f, 5080.3f, 0.0f, false},
    {"Letter scrap 43", "El Gordo Lighthouse", PIC_DATABOX, 3439.4f, 5183.6f, 0.0f, false},
    {"Letter scrap 44", "Procopio Beach", PIC_DATABOX, 1464.2f, 6545.1f, 0.0f, false},
    {"Letter scrap 45", "Mount Chiliad", PIC_DATABOX, 1438.1f, 6345.8f, 0.0f, false},
    {"Letter scrap 46", "Paleto Bay", PIC_DATABOX, 68.1f, 6678.6f, 0.0f, false},
    {"Letter scrap 47", "Paleto Bay", PIC_DATABOX, -408.8f, 6328.4f, 0.0f, false},
    {"Letter scrap 48", "Mount Chiliad", PIC_DATABOX, 452.2f, 5572.6f, 0.0f, false},
    {"Letter scrap 49", "Paleto Forest", PIC_DATABOX, -578.3f, 5480.1f, 0.0f, false},
    {"Letter scrap 50", "Chiliad Mountain State Wilderness", PIC_DATABOX, -1004.2f, 4866.9f, 0.0f, false},
    {"Nuclear waste 1", "Paleto Cove", PIC_BLACKBOX, -1432.2f, 5768.5f, 0.0f, false},
    {"Nuclear waste 2", "Pacific Ocean", PIC_BLACKBOX, -1259.0f, 6251.0f, 0.0f, false},
    {"Nuclear waste 3", "Pacific Ocean", PIC_BLACKBOX, -778.7f, 6723.8f, 0.0f, false},
    {"Nuclear waste 4", "Pacific Ocean", PIC_BLACKBOX, 1233.8f, 7078.4f, 0.0f, false},
    {"Nuclear waste 5", "Pacific Ocean", PIC_BLACKBOX, 1415.7f, 6860.7f, 0.0f, false},
    {"Nuclear waste 6", "Pacific Ocean", PIC_BLACKBOX, 1681.7f, 6983.6f, 0.0f, false},
    {"Nuclear waste 7", "Pacific Ocean", PIC_BLACKBOX, 2477.1f, 7008.4f, 0.0f, false},
    {"Nuclear waste 8", "Pacific Ocean", PIC_BLACKBOX, 2706.8f, 6950.5f, 0.0f, false},
    {"Nuclear waste 9", "Pacific Ocean", PIC_BLACKBOX, 2945.9f, 6524.3f, 0.0f, false},
    {"Nuclear waste 10", "Pacific Ocean", PIC_BLACKBOX, 3021.7f, 6552.7f, 0.0f, false},
    {"Nuclear waste 11", "Pacific Ocean", PIC_BLACKBOX, 4139.9f, 3817.6f, 0.0f, false},
    {"Nuclear waste 12", "San Chianski Mountain Range", PIC_BLACKBOX, 3882.8f, 3778.3f, 0.0f, false},
    {"Nuclear waste 13", "San Chianski Mountain Range", PIC_BLACKBOX, 3836.6f, 3718.4f, 0.0f, false},
    {"Nuclear waste 14", "Palomino Highlands", PIC_BLACKBOX, 2757.4f, -1221.9f, 0.0f, false},
    {"Nuclear waste 15", "Pacific Ocean", PIC_BLACKBOX, 3193.0f, -1666.3f, 0.0f, false},
    {"Nuclear waste 16", "Pacific Ocean", PIC_BLACKBOX, 2552.7f, -2372.3f, 0.0f, false},
    {"Nuclear waste 17", "Pacific Ocean", PIC_BLACKBOX, 2142.4f, -2821.0f, 0.0f, false},
    {"Nuclear waste 18", "Pacific Ocean", PIC_BLACKBOX, 1871.8f, -3003.4f, 0.0f, false},
    {"Nuclear waste 19", "Del Perro Beach", PIC_BLACKBOX, -1836.6f, -1267.6f, 0.0f, false},
    {"Nuclear waste 20", "Del Perro Beach", PIC_BLACKBOX, -1959.1f, -1134.5f, 0.0f, false},
    {"Nuclear waste 21", "Pacific Ocean", PIC_BLACKBOX, -2307.4f, -1056.3f, 0.0f, false},
    {"Nuclear waste 22", "Pacific Bluffs", PIC_BLACKBOX, -2595.4f, -471.8f, 0.0f, false},
    {"Nuclear waste 23", "Pacific Bluffs", PIC_BLACKBOX, -3043.5f, -225.9f, 0.0f, false},
    {"Nuclear waste 24", "Chumash", PIC_BLACKBOX, -3414.0f, 831.4f, 0.0f, false},
    {"Nuclear waste 25", "Pacific Ocean", PIC_BLACKBOX, -3182.4f, 2128.1f, 0.0f, false},
    {"Nuclear waste 26", "Lago Zancudo", PIC_BLACKBOX, -3012.4f, 2873.4f, 0.0f, false},
    {"Nuclear waste 27", "Pacific Ocean", PIC_BLACKBOX, -3436.7f, 3075.7f, 0.0f, false},
    {"Nuclear waste 28", "Pacific Ocean", PIC_BLACKBOX, -3343.0f, 3537.1f, 0.0f, false},
    {"Nuclear waste 29", "Pacific Ocean", PIC_BLACKBOX, -2898.4f, 4194.9f, 0.0f, false},
    {"Nuclear waste 30", "Pacific Ocean", PIC_BLACKBOX, -2863.5f, 4274.3f, 0.0f, false},
    {"Stunt jump 1", "El Burro Heights", PIC_CAR, 1467.4f, -2219.5f, 0.0f, false},
    {"Stunt jump 2", "Terminal", PIC_CAR, 784.1f, -2906.2f, 0.0f, false},
    {"Stunt jump 3", "Elysian Island", PIC_CAR, 671.3f, -3014.8f, 0.0f, false},
    {"Stunt jump 4", "Elysian Island", PIC_CAR, 369.6f, -2529.4f, 0.0f, false},
    {"Stunt jump 5", "Elysian Island", PIC_CAR, 354.5f, -2643.1f, 0.0f, false},
    {"Stunt jump 6", "Elysian Island", PIC_CAR, 181.7f, -2783.7f, 0.0f, false},
    {"Stunt jump 7", "Elysian Island", PIC_CAR, 114.0f, -2820.3f, 0.0f, false},
    {"Stunt jump 8", "Elysian Island", PIC_CAR, 167.7f, -2951.3f, 0.0f, false},
    {"Stunt jump 9", "Elysian Island", PIC_CAR, 124.8f, -2966.4f, 0.0f, false},
    {"Stunt jump 10", "Elysian Island", PIC_CAR, 108.7f, -3215.6f, 0.0f, false},
    {"Stunt jump 11", "Elysian Island", PIC_CAR, 283.7f, -2991.1f, 0.0f, false},
    {"Stunt jump 12", "Banning", PIC_CAR, 76.5f, -2185.8f, 0.0f, false},
    {"Stunt jump 13", "Los Santos International Airport", PIC_CAR, -960.7f, -2758.9f, 0.0f, false},
    {"Stunt jump 14", "Los Santos International Airport", PIC_CAR, -852.4f, -2558.3f, 0.0f, false},
    {"Stunt jump 15", "Los Santos International Airport", PIC_CAR, -982.3f, -2493.8f, 0.0f, false},
    {"Stunt jump 16", "La Puerta", PIC_CAR, -593.6f, -1534.8f, 0.0f, false},
    {"Stunt jump 17", "La Puerta", PIC_CAR, -535.7f, -1510.0f, 0.0f, false},
    {"Stunt jump 18", "La Puerta", PIC_CAR, -421.8f, -1574.4f, 0.0f, false},
    {"Stunt jump 19", "La Puerta", PIC_CAR, -454.0f, -1401.6f, 0.0f, false},
    {"Stunt jump 20", "Little Seoul", PIC_CAR, -434.7f, -1197.5f, 0.0f, false},
    {"Stunt jump 21", "Rancho", PIC_CAR, 425.3f, -1637.7f, 0.0f, false},
    {"Stunt jump 22", "Strawberry", PIC_CAR, 442.6f, -1374.7f, 0.0f, false},
    {"Stunt jump 23", "Mission Row", PIC_CAR, 362.1f, -1156.7f, 0.0f, false},
    {"Stunt jump 24", "Pillbox Hill", PIC_CAR, -3.0f, -1033.2f, 0.0f, false},
    {"Stunt jump 25", "La Mesa", PIC_CAR, 575.7f, -594.0f, 0.0f, false},
    {"Stunt jump 26", "Textile City", PIC_CAR, 307.3f, -615.4f, 0.0f, false},
    {"Stunt jump 27", "Pillbox Hill", PIC_CAR, 44.2f, -777.6f, 0.0f, false},
    {"Stunt jump 28", "Downtown Los Santos", PIC_CAR, -72.8f, -532.7f, 0.0f, false},
    {"Stunt jump 29", "Pillbox Hill", PIC_CAR, -283.2f, -784.9f, 0.0f, false},
    {"Stunt jump 30", "Little Seoul", PIC_CAR, -616.1f, -1074.9f, 0.0f, false},
    {"Stunt jump 31", "Vespucci Canals", PIC_CAR, -892.0f, -854.9f, 0.0f, false},
    {"Stunt jump 32", "Little Seoul", PIC_CAR, -434.6f, -547.4f, 0.0f, false},
    {"Stunt jump 33", "Burton", PIC_CAR, -247.8f, -210.3f, 0.0f, false},
    {"Stunt jump 34", "Rockford Hills", PIC_CAR, -606.3f, -120.0f, 0.0f, false},
    {"Stunt jump 35", "Rockford Hills", PIC_CAR, -722.4f, -44.8f, 0.0f, false},
    {"Stunt jump 36", "GWC and Golfing Society", PIC_CAR, -1085.3f, 2.5f, 0.0f, false},
    {"Stunt jump 37", "Del Perro", PIC_CAR, -1616.8f, -729.4f, 0.0f, false},
    {"Stunt jump 38", "Pacific Bluffs", PIC_CAR, -2022.2f, -328.6f, 0.0f, false},
    {"Stunt jump 39", "Richman", PIC_CAR, -1448.3f, 411.0f, 0.0f, false},
    {"Stunt jump 40", "Grand Senora Desert", PIC_CAR, 12.4f, 1721.7f, 0.0f, false},
    {"Stunt jump 41", "RON Alternates Wind Farm", PIC_CAR, 1991.1f, 1943.8f, 0.0f, false},
    {"Stunt jump 42", "Grand Senora Desert", PIC_CAR, 1777.2f, 2056.2f, 0.0f, false},
    {"Stunt jump 43", "Grand Senora Desert", PIC_CAR, 1693.7f, 2323.5f, 0.0f, false},
    {"Stunt jump 44", "Grand Senora Desert", PIC_CAR, 1681.5f, 3145.0f, 0.0f, false},
    {"Stunt jump 45", "Sandy Shores", PIC_CAR, 1632.9f, 3605.4f, 0.0f, false},
    {"Stunt jump 46", "Raton Canyon", PIC_CAR, -968.1f, 4174.8f, 0.0f, false},
    {"Stunt jump 47", "Alamo Sea", PIC_CAR, 478.6f, 4314.6f, 0.0f, false},
    {"Stunt jump 48", "El Gordo Lighthouse", PIC_CAR, 3351.2f, 5163.5f, 0.0f, false},
    {"Stunt jump 49", "Paleto Bay", PIC_CAR, 61.4f, 6533.8f, 0.0f, false},
    {"Stunt jump 50", "Paleto Bay", PIC_CAR, -165.1f, 6580.9f, 0.0f, false},
    {"Bridge flight 1", "La Puerta", PIC_PLANE, -714.8f, -1543.4f, 0.0f, false},
    {"Bridge flight 2", "La Puerta", PIC_PLANE, -664.3f, -1519.7f, 0.0f, false},
    {"Bridge flight 3", "La Puerta", PIC_PLANE, -621.4f, -1509.0f, 0.0f, false},
    {"Bridge flight 4", "La Puerta", PIC_PLANE, -442.1f, -1592.8f, 0.0f, false},
    {"Bridge flight 5", "La Puerta", PIC_PLANE, -369.8f, -1675.8f, 0.0f, false},
    {"Bridge flight 6", "Maze Bank Arena", PIC_PLANE, -207.4f, -1801.9f, 0.0f, false},
    {"Bridge flight 7", "Banning", PIC_PLANE, 53.9f, -2041.9f, 0.0f, false},
    {"Bridge flight 8", "Elysian Island", PIC_PLANE, -399.5f, -2331.2f, 0.0f, false},
    {"Bridge flight 9", "Banning", PIC_PLANE, 218.8f, -2313.5f, 0.0f, false},
    {"Bridge flight 10", "Banning", PIC_PLANE, 353.1f, -2315.6f, 0.0f, false},
    {"Bridge flight 11", "Cypress Flats", PIC_PLANE, 592.8f, -2500.8f, 0.0f, false},
    {"Bridge flight 12", "Cypress Flats", PIC_PLANE, 681.0f, -2570.2f, 0.0f, false},
    {"Bridge flight 13", "Cypress Flats", PIC_PLANE, 730.9f, -2591.7f, 0.0f, false},
    {"Bridge flight 14", "Cypress Flats", PIC_PLANE, 796.4f, -2625.5f, 0.0f, false},
    {"Bridge flight 15", "Cypress Flats", PIC_PLANE, 637.1f, -2052.5f, 0.0f, false},
    {"Bridge flight 16", "Cypress Flats", PIC_PLANE, 669.0f, -1733.1f, 0.0f, false},
    {"Bridge flight 17", "La Mesa", PIC_PLANE, 636.8f, -1433.7f, 0.0f, false},
    {"Bridge flight 18", "La Mesa", PIC_PLANE, 589.0f, -1198.3f, 0.0f, false},
    {"Bridge flight 19", "La Mesa", PIC_PLANE, 588.4f, -1025.8f, 0.0f, false},
    {"Bridge flight 20", "La Mesa", PIC_PLANE, 589.8f, -852.8f, 0.0f, false},
    {"Bridge flight 21", "La Mesa", PIC_PLANE, 626.4f, -566.1f, 0.0f, false},
    {"Bridge flight 22", "East Vinewood", PIC_PLANE, 726.2f, -456.5f, 0.0f, false},
    {"Bridge flight 23", "Mirror Park", PIC_PLANE, 1023.7f, -325.4f, 0.0f, false},
    {"Bridge flight 24", "East Vinewood", PIC_PLANE, 1077.9f, -230.7f, 0.0f, false},
    {"Bridge flight 25", "Murrieta Heights", PIC_PLANE, 982.9f, -844.2f, 0.0f, false},
    {"Bridge flight 26", "Murrieta Heights", PIC_PLANE, 1036.5f, -986.0f, 0.0f, false},
    {"Bridge flight 27", "Murrieta Heights", PIC_PLANE, 1230.4f, -1162.5f, 0.0f, false},
    {"Bridge flight 28", "Palomino Highlands", PIC_PLANE, 1899.7f, -757.0f, 0.0f, false},
    {"Bridge flight 29", "Palomino Highlands", PIC_PLANE, 2362.7f, -416.8f, 0.0f, false},
    {"Bridge flight 30", "Tataviam Mountains", PIC_PLANE, 2961.0f, 799.3f, 0.0f, false},
    {"Bridge flight 31", "RON Alternates Wind Farm", PIC_PLANE, 2359.0f, 1172.1f, 0.0f, false},
    {"Bridge flight 32", "Tataviam Mountains", PIC_PLANE, 2310.4f, 1126.6f, 0.0f, false},
    {"Bridge flight 33", "RON Alternates Wind Farm", PIC_PLANE, 2554.9f, 2180.5f, 0.0f, false},
    {"Bridge flight 34", "Grand Senora Desert", PIC_PLANE, 1826.0f, 2045.5f, 0.0f, false},
    {"Bridge flight 35", "Grand Senora Desert", PIC_PLANE, 2413.5f, 2911.9f, 0.0f, false},
    {"Bridge flight 36", "San Chianski Mountain Range", PIC_PLANE, 2704.1f, 4858.9f, 0.0f, false},
    {"Bridge flight 37", "San Chianski Mountain Range", PIC_PLANE, 2835.7f, 4992.6f, 0.0f, false},
    {"Bridge flight 38", "Mount Chiliad", PIC_PLANE, 1979.7f, 6213.6f, 0.0f, false},
    {"Bridge flight 39", "Raton Canyon", PIC_PLANE, -1882.0f, 4643.0f, 0.0f, false},
    {"Bridge flight 40", "Chiliad Mountain State Wilderness", PIC_PLANE, -1047.6f, 4757.9f, 0.0f, false},
    {"Bridge flight 41", "Cassidy Creek", PIC_PLANE, -521.5f, 4432.5f, 0.0f, false},
    {"Bridge flight 42", "Calafia Bridge", PIC_PLANE, -167.1f, 4250.0f, 0.0f, false},
    {"Bridge flight 43", "Zancudo River", PIC_PLANE, 146.4f, 3416.5f, 0.0f, false},
    {"Bridge flight 44", "Zancudo River", PIC_PLANE, 130.5f, 3366.5f, 0.0f, false},
    {"Bridge flight 45", "Great Chaparral", PIC_PLANE, -179.2f, 2868.2f, 0.0f, false},
    {"Bridge flight 46", "Zancudo River", PIC_PLANE, -412.6f, 2970.4f, 0.0f, false},
    {"Bridge flight 47", "Fort Zancudo", PIC_PLANE, -1409.5f, 2633.5f, 0.0f, false},
    {"Bridge flight 48", "Lago Zancudo", PIC_PLANE, -1480.1f, 2406.9f, 0.0f, false},
    {"Bridge flight 49", "Lago Zancudo", PIC_PLANE, -2662.7f, 2602.9f, 0.0f, false},
    {"Bridge flight 50", "Chumash", PIC_PLANE, -3109.3f, 803.4f, 0.0f, false},
    {"Knife flight 1", "Hawick", PIC_PLANE, 365.0f, -53.8f, 0.0f, false},
    {"Knife flight 2", "Downtown Vinewood", PIC_PLANE, 258.5f, 122.6f, 0.0f, false},
    {"Knife flight 3", "West Vinewood", PIC_PLANE, -728.0f, 232.0f, 0.0f, false},
    {"Knife flight 4", "West Vinewood", PIC_PLANE, -780.2f, 291.2f, 0.0f, false},
    {"Knife flight 5", "Pacific Bluffs", PIC_PLANE, -1856.8f, -331.7f, 0.0f, false},
    {"Knife flight 6", "Del Perro", PIC_PLANE, -1554.8f, -550.2f, 0.0f, false},
    {"Knife flight 7", "Del Perro", PIC_PLANE, -1474.2f, -571.5f, 0.0f, false},
    {"Knife flight 8", "Rockford Hills", PIC_PLANE, -1191.9f, -374.1f, 0.0f, false},
    {"Knife flight 9", "Rockford Hills", PIC_PLANE, -918.7f, -410.5f, 0.0f, false},
    {"Knife flight 10", "Little Seoul", PIC_PLANE, -695.4f, -609.4f, 0.0f, false},
    {"Knife flight 11", "Pillbox Hill", PIC_PLANE, -241.4f, -718.8f, 0.0f, false},
    {"Knife flight 12", "Pillbox Hill", PIC_PLANE, -297.2f, -762.9f, 0.0f, false},
    {"Knife flight 13", "Pillbox Hill", PIC_PLANE, -276.0f, -825.1f, 0.0f, false},
    {"Knife flight 14", "Pillbox Hill", PIC_PLANE, -230.5f, -800.9f, 0.0f, false},
    {"Knife flight 15", "Pillbox Hill", PIC_PLANE, 136.8f, -700.6f, 0.0f, false},
    {"Submarine part 1", "Pacific Ocean", PIC_SUB, -903.0f, 6655.5f, 0.0f, false},
    {"Submarine part 2", "Pacific Ocean", PIC_SUB, -984.9f, 6695.3f, 0.0f, false},
    {"Submarine part 3", "Pacific Ocean", PIC_SUB, -1045.6f, 6713.5f, 0.0f, false},
    {"Submarine part 4", "Pacific Ocean", PIC_SUB, -3137.9f, 3621.2f, 0.0f, false},
    {"Submarine part 5", "Pacific Ocean", PIC_SUB, -3274.9f, 3663.5f, 0.0f, false},
    {"Submarine part 6", "Pacific Ocean", PIC_SUB, -3314.5f, 3669.6f, 0.0f, false},
    {"Submarine part 7", "Pacific Ocean", PIC_SUB, -3387.4f, 3721.2f, 0.0f, false},
    {"Submarine part 8", "Pacific Ocean", PIC_SUB, -3436.1f, 3724.3f, 0.0f, false},
    {"Submarine part 9", "Lago Zancudo", PIC_SUB, -3184.3f, 3053.2f, 0.0f, false},
    {"Submarine part 10", "Lago Zancudo", PIC_SUB, -3202.3f, 3004.4f, 0.0f, false},
    {"Submarine part 11", "Pacific Ocean", PIC_SUB, -702.6f, -2837.1f, 0.0f, false},
    {"Submarine part 12", "Banning", PIC_SUB, 176.1f, -2255.1f, 0.0f, false},
    {"Submarine part 13", "Cypress Flats", PIC_SUB, 630.3f, -2220.7f, 0.0f, false},
    {"Submarine part 14", "Cypress Flats", PIC_SUB, 581.9f, -2475.8f, 0.0f, false},
    {"Submarine part 15", "Elysian Island", PIC_SUB, 375.6f, -3220.2f, 0.0f, false},
    {"Submarine part 16", "Terminal", PIC_SUB, 685.2f, -3444.9f, 0.0f, false},
    {"Submarine part 17", "Terminal", PIC_SUB, 919.1f, -3475.3f, 0.0f, false},
    {"Submarine part 18", "Terminal", PIC_SUB, 1344.1f, -3041.1f, 0.0f, false},
    {"Submarine part 19", "Terminal", PIC_SUB, 1159.1f, -2868.0f, 0.0f, false},
    {"Submarine part 20", "Terminal", PIC_SUB, 958.7f, -2843.5f, 0.0f, false},
    {"Submarine part 21", "Terminal", PIC_SUB, 779.6f, -2873.8f, 0.0f, false},
    {"Submarine part 22", "Pacific Ocean", PIC_SUB, 1765.9f, -3007.5f, 0.0f, false},
    {"Submarine part 23", "Pacific Ocean", PIC_SUB, 1769.6f, -2958.9f, 0.0f, false},
    {"Submarine part 24", "Pacific Ocean", PIC_SUB, 1824.3f, -2913.3f, 0.0f, false},
    {"Submarine part 25", "Pacific Ocean", PIC_SUB, 3212.2f, -428.5f, 0.0f, false},
    {"Submarine part 26", "Pacific Ocean", PIC_SUB, 3184.8f, -392.0f, 0.0f, false},
    {"Submarine part 27", "Pacific Ocean", PIC_SUB, 3157.5f, -306.9f, 0.0f, false},
    {"Submarine part 28", "Pacific Ocean", PIC_SUB, 3130.2f, -276.7f, 0.0f, false},
    {"Submarine part 29", "Pacific Ocean", PIC_SUB, 3269.4f, 6418.7f, 0.0f, false},
    {"Submarine part 30", "Pacific Ocean", PIC_SUB, 3212.1f, 6494.7f, 0.0f, false},
    {"Monkey mosaic 1", "Los Santos International Airport", PIC_GEM, -1169.0f, -2038.5f, 0.0f, false},
    {"Monkey mosaic 2", "Los Santos International Airport", PIC_GEM, -811.9f, -2758.2f, 0.0f, false},
    {"Monkey mosaic 3", "Elysian Island", PIC_GEM, -359.3f, -2271.4f, 0.0f, false},
    {"Monkey mosaic 4", "Rancho", PIC_GEM, 199.4f, -2031.1f, 0.0f, false},
    {"Monkey mosaic 5", "Elysian Island", PIC_GEM, 245.0f, -3311.1f, 0.0f, false},
    {"Monkey mosaic 6", "Terminal", PIC_GEM, 1241.4f, -3316.9f, 0.0f, false},
    {"Monkey mosaic 7", "El Burro Heights", PIC_GEM, 1570.5f, -2126.9f, 0.0f, false},
    {"Monkey mosaic 8", "Murrieta Heights", PIC_GEM, 1134.5f, -1265.7f, 0.0f, false},
    {"Monkey mosaic 9", "Cypress Flats", PIC_GEM, 756.7f, -1856.7f, 0.0f, false},
    {"Monkey mosaic 10", "Rancho", PIC_GEM, 476.0f, -1470.4f, 0.0f, false},
    {"Monkey mosaic 11", "Strawberry", PIC_GEM, 152.8f, -1167.5f, 0.0f, false},
    {"Monkey mosaic 12", "Strawberry", PIC_GEM, 133.5f, -1185.7f, 0.0f, false},
    {"Monkey mosaic 13", "La Puerta", PIC_GEM, -468.0f, -1447.3f, 0.0f, false},
    {"Monkey mosaic 14", "La Puerta", PIC_GEM, -815.9f, -1251.9f, 0.0f, false},
    {"Monkey mosaic 15", "Vespucci Beach", PIC_GEM, -1282.8f, -1607.7f, 0.0f, false},
    {"Monkey mosaic 16", "Del Perro Beach", PIC_GEM, -1828.2f, -1261.8f, 0.0f, false},
    {"Monkey mosaic 17", "Vespucci Beach", PIC_GEM, -1384.4f, -903.6f, 0.0f, false},
    {"Monkey mosaic 18", "Vespucci Canals", PIC_GEM, -960.0f, -782.9f, 0.0f, false},
    {"Monkey mosaic 19", "Del Perro", PIC_GEM, -1376.2f, -524.1f, 0.0f, false},
    {"Monkey mosaic 20", "Morningwood", PIC_GEM, -1379.9f, -356.1f, 0.0f, false},
    {"Monkey mosaic 21", "Pacific Bluffs", PIC_GEM, -1950.2f, -403.9f, 0.0f, false},
    {"Monkey mosaic 22", "Pacific Bluffs", PIC_GEM, -1707.1f, -258.1f, 0.0f, false},
    {"Monkey mosaic 23", "Richman", PIC_GEM, -1678.0f, 180.4f, 0.0f, false},
    {"Monkey mosaic 24", "GWC and Golfing Society", PIC_GEM, -944.8f, 329.0f, 0.0f, false},
    {"Monkey mosaic 25", "Rockford Hills", PIC_GEM, -1026.9f, -166.5f, 0.0f, false},
    {"Monkey mosaic 26", "Burton", PIC_GEM, -464.0f, -16.7f, 0.0f, false},
    {"Monkey mosaic 27", "Rockford Hills", PIC_GEM, -499.9f, -456.3f, 0.0f, false},
    {"Monkey mosaic 28", "Pillbox Hill", PIC_GEM, -89.1f, -735.0f, 0.0f, false},
    {"Monkey mosaic 29", "Vinewood", PIC_GEM, 284.9f, -479.0f, 0.0f, false},
    {"Monkey mosaic 30", "La Mesa", PIC_GEM, 555.6f, -550.9f, 0.0f, false},
    {"Monkey mosaic 31", "Mirror Park", PIC_GEM, 1145.4f, -661.1f, 0.0f, false},
    {"Monkey mosaic 32", "Downtown Vinewood", PIC_GEM, 587.4f, 146.0f, 0.0f, false},
    {"Monkey mosaic 33", "Downtown Vinewood", PIC_GEM, 342.1f, 352.5f, 0.0f, false},
    {"Monkey mosaic 34", "Downtown Vinewood", PIC_GEM, 91.8f, 219.8f, 0.0f, false},
    {"Monkey mosaic 35", "West Vinewood", PIC_GEM, -148.6f, 235.0f, 0.0f, false},
    {"Monkey mosaic 36", "Vinewood Hills", PIC_GEM, -419.6f, 1087.4f, 0.0f, false},
    {"Monkey mosaic 37", "Tataviam Mountains", PIC_GEM, 2549.4f, 395.1f, 0.0f, false},
    {"Monkey mosaic 38", "Grand Senora Desert", PIC_GEM, 2401.6f, 3150.6f, 0.0f, false},
    {"Monkey mosaic 39", "Humane Labs and Research", PIC_GEM, 3416.1f, 3763.4f, 0.0f, false},
    {"Monkey mosaic 40", "Sandy Shores", PIC_GEM, 1915.3f, 3737.4f, 0.0f, false},
    {"Monkey mosaic 41", "Sandy Shores", PIC_GEM, 1511.0f, 3578.1f, 0.0f, false},
    {"Monkey mosaic 42", "Alamo Sea", PIC_GEM, 876.6f, 3608.7f, 0.0f, false},
    {"Monkey mosaic 43", "Grand Senora Desert", PIC_GEM, 348.1f, 3398.4f, 0.0f, false},
    {"Monkey mosaic 44", "Grand Senora Desert", PIC_GEM, 556.3f, 2811.6f, 0.0f, false},
    {"Monkey mosaic 45", "Zancudo River", PIC_GEM, -1109.4f, 2728.9f, 0.0f, false},
    {"Monkey mosaic 46", "North Chumash", PIC_GEM, -1987.2f, 4521.7f, 0.0f, false},
    {"Monkey mosaic 47", "Paleto Bay", PIC_GEM, -259.6f, 6240.7f, 0.0f, false},
    {"Monkey mosaic 48", "Paleto Bay", PIC_GEM, 186.0f, 6659.7f, 0.0f, false},
    {"Monkey mosaic 49", "Grapeseed", PIC_GEM, 1674.1f, 4969.3f, 0.0f, false},
    {"Monkey mosaic 50", "Grapeseed", PIC_GEM, 1729.6f, 4783.7f, 0.0f, false},
    {"For sale sign 1", "Del Perro", PIC_SIGNPOST, -1771.6f, -436.5f, 0.0f, false},
    {"For sale sign 2", "Del Perro", PIC_SIGNPOST, -1636.1f, -411.7f, 0.0f, false},
    {"For sale sign 3", "Richman", PIC_SIGNPOST, -1472.8f, -5.3f, 0.0f, false},
    {"For sale sign 4", "Rockford Hills", PIC_SIGNPOST, -820.0f, -30.1f, 0.0f, false},
    {"For sale sign 5", "GWC and Golfing Society", PIC_SIGNPOST, -1161.2f, 315.6f, 0.0f, false},
    {"For sale sign 6", "Vinewood Hills", PIC_SIGNPOST, -815.7f, 438.4f, 0.0f, false},
    {"For sale sign 7", "Vinewood Hills", PIC_SIGNPOST, -491.1f, 585.2f, 0.0f, false},
    {"For sale sign 8", "West Vinewood", PIC_SIGNPOST, -389.0f, 430.8f, 0.0f, false},
    {"For sale sign 9", "Vinewood Hills", PIC_SIGNPOST, 139.9f, 488.7f, 0.0f, false},
    {"For sale sign 10", "Vinewood Hills", PIC_SIGNPOST, -165.1f, 995.5f, 0.0f, false},
    {"For sale sign 11", "Vinewood Hills", PIC_SIGNPOST, -916.6f, 788.3f, 0.0f, false},
    {"For sale sign 12", "Vinewood Hills", PIC_SIGNPOST, -1349.5f, 614.3f, 0.0f, false},
    {"For sale sign 13", "Vinewood Hills", PIC_SIGNPOST, -1574.0f, 448.9f, 0.0f, false},
    {"For sale sign 14", "Vinewood Hills", PIC_SIGNPOST, -1257.6f, 496.1f, 0.0f, false},
    {"For sale sign 15", "Vinewood Hills", PIC_SIGNPOST, -1112.1f, 585.9f, 0.0f, false},
    {"Mount Chiliad mural", "Mount Chiliad", PIC_GEM, 457.3f, 5578.0f, 0.0f, false},
    {"Mount Chiliad glyph", "Mount Chiliad", PIC_GEM, 506.1f, 5614.8f, 0.0f, false},
    {"Mount Chiliad glyph", "Mount Chiliad", PIC_GEM, 366.2f, 5523.9f, 0.0f, false},
    {"Mount Chiliad glyph", "Mount Chiliad", PIC_GEM, 227.6f, 5363.1f, 0.0f, false},
    {"Mount Chiliad glyph", "Mount Chiliad", PIC_GEM, 395.9f, 5724.6f, 0.0f, false},
    {"Mount Chiliad glyph", "Mount Chiliad", PIC_GEM, 42.8f, 5980.0f, 0.0f, false},
    {"Beam Me Up paint", "Grand Senora Desert", PIC_GEM, 2584.4f, 3315.8f, 0.0f, false},
    {"Beam Me Up paint", "Sandy Shores", PIC_GEM, 2460.3f, 3737.6f, 0.0f, false},
    {"Beam Me Up paint", "Sandy Shores", PIC_GEM, 2515.1f, 3784.1f, 0.0f, false},
    {"Mount Chiliad message", "Mount Chiliad", PIC_GEM, 506.2f, 5616.5f, 0.0f, false},
    {"Rockstar Leeds signature", "Mount Chiliad", PIC_GEM, 435.4f, 5807.5f, 0.0f, false},
    {"Rockstar Leeds signature", "Sandy Shores", PIC_GEM, 2458.6f, 3761.0f, 0.0f, false},
    {"Rockstar Leeds signature", "Sandy Shores", PIC_GEM, 2482.5f, 3766.8f, 0.0f, false},
    {"UFO", "Mount Chiliad", PIC_ALIEN, 501.2f, 5502.1f, 0.0f, false},
    {"UFO", "Sandy Shores", PIC_ALIEN, 2491.0f, 3778.9f, 0.0f, false},
    {"UFO", "Fort Zancudo", PIC_ALIEN, -2057.4f, 3254.3f, 0.0f, false},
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
