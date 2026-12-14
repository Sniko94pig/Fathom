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
    {"LTD Gasoline (store to rob)", "Little Seoul", PIC_SHOP, -711.8f, -915.9f, 0.0f, false},
    {"LTD Gasoline (store to rob)", "Davis", PIC_SHOP, -52.7f, -1756.2f, 0.0f, false},
    {"LTD Gasoline (store to rob)", "Mirror Park", PIC_SHOP, 1159.4f, -325.7f, 0.0f, false},
    {"LTD Gasoline (store to rob)", "Grapeseed Main Street", PIC_SHOP, 1699.4f, 4928.6f, 0.0f, false},
    {"LTD Gasoline (store to rob)", "Richman Glen", PIC_SHOP, -1822.9f, 789.0f, 0.0f, false},
    {"Scoops Liquor Barn (store to rob)", "Route 68", PIC_SHOP, 1166.4f, 2703.5f, 0.0f, false},
    {"Rob's Liquor (store to rob)", "Banham Canyon", PIC_SHOP, -2973.4f, 390.7f, 0.0f, false},
    {"Rob's Liquor (store to rob)", "Vespucci Canals", PIC_SHOP, -1225.9f, -903.6f, 0.0f, false},
    {"Rob's Liquor (store to rob)", "Murrieta Heights", PIC_SHOP, 1140.7f, -981.1f, 0.0f, false},
    {"Rob's Liquor (store to rob)", "Morningwood", PIC_SHOP, -1490.3f, -382.9f, 0.0f, false},
    {"24/7 Supermarket (store to rob)", "Chumash", PIC_SHOP, -3240.7f, 1004.5f, 0.0f, false},
    {"24/7 Supermarket (store to rob)", "Ineseno Road", PIC_SHOP, -3039.2f, 589.4f, 0.0f, false},
    {"24/7 Supermarket (store to rob)", "Harmony", PIC_SHOP, 544.4f, 2672.1f, 0.0f, false},
    {"24/7 Supermarket (store to rob)", "Tataviam Truckstop", PIC_SHOP, 2558.8f, 385.6f, 0.0f, false},
    {"24/7 Supermarket (store to rob)", "Earl's Mini-Mart", PIC_SHOP, 2681.5f, 3282.8f, 0.0f, false},
    {"24/7 Supermarket (store to rob)", "Procopio Truck Stop", PIC_SHOP, 1731.2f, 6411.6f, 0.0f, false},
    {"24/7 Supermarket (store to rob)", "Sandy Shores", PIC_SHOP, 1964.9f, 3741.2f, 0.0f, false},
    {"24/7 Supermarket (store to rob)", "Strawberry", PIC_SHOP, 29.1f, -1348.8f, 0.0f, false},
    {"24/7 Supermarket (store to rob)", "Downtown Vinewood", PIC_SHOP, 376.9f, 324.0f, 0.0f, false},
    {"Liquor Ace (store to rob)", "Sandy Shores", PIC_SHOP, 1397.4f, 3604.8f, 0.0f, false},
    {"Spaceship part 1", "LSIA", PIC_ALIEN, -1219.0f, -3495.9f, 0.0f, false},
    {"Spaceship part 2", "Elysian Island port", PIC_ALIEN, 634.6f, -3232.8f, 0.0f, false},
    {"Spaceship part 3", "Rocky islet east of Terminal", PIC_ALIEN, 1590.6f, -2810.2f, 0.0f, false},
    {"Spaceship part 4", "Elysian Island", PIC_ALIEN, 338.4f, -2762.1f, 0.0f, false},
    {"Spaceship part 5", "El Burro Heights", PIC_ALIEN, 1133.7f, -2605.1f, 0.0f, false},
    {"Spaceship part 6", "Rancho", PIC_ALIEN, 369.9f, -2116.8f, 0.0f, false},
    {"Spaceship part 7", "El Burro oil field", PIC_ALIEN, 1742.0f, -1618.8f, 0.0f, false},
    {"Spaceship part 8", "Davis", PIC_ALIEN, 287.7f, -1444.4f, 0.0f, false},
    {"Spaceship part 9", "Strawberry", PIC_ALIEN, 17.6f, -1213.2f, 0.0f, false},
    {"Spaceship part 10", "Vespucci Canals", PIC_ALIEN, -900.4f, -1165.6f, 0.0f, false},
    {"Spaceship part 11", "Murrieta Heights", PIC_ALIEN, 1232.0f, -1102.3f, 0.0f, false},
    {"Spaceship part 12", "Lake Vinewood", PIC_ALIEN, 81.2f, 814.0f, 0.0f, false},
    {"Spaceship part 13", "Tongva Hills", PIC_ALIEN, -1907.5f, 1388.7f, 0.0f, false},
    {"Spaceship part 14", "Textile City", PIC_ALIEN, 469.9f, -730.8f, 0.0f, false},
    {"Spaceship part 15", "Downtown", PIC_ALIEN, 202.1f, -569.7f, 0.0f, false},
    {"Spaceship part 16", "Unfinished subway station", PIC_ALIEN, 159.4f, -563.8f, 0.0f, false},
    {"Spaceship part 17", "Richards Majestic", PIC_ALIEN, -1182.5f, -525.6f, 0.0f, false},
    {"Spaceship part 18", "Burton", PIC_ALIEN, -228.0f, -236.4f, 0.0f, false},
    {"Spaceship part 19", "Burton", PIC_ALIEN, -407.7f, -151.8f, 0.0f, false},
    {"Spaceship part 20", "Rockford Hills", PIC_ALIEN, -1175.5f, -65.5f, 0.0f, false},
    {"Spaceship part 21", "Land Act Dam", PIC_ALIEN, 1684.7f, 40.7f, 0.0f, false},
    {"Spaceship part 22", "Tataviam", PIC_ALIEN, 1965.6f, 556.0f, 0.0f, false},
    {"Spaceship part 23", "Lake Vinewood dam", PIC_ALIEN, 22.4f, 638.8f, 0.0f, false},
    {"Spaceship part 24", "Tataviam east coast", PIC_ALIEN, 2901.2f, 796.1f, 0.0f, false},
    {"Spaceship part 25", "Richman Glen", PIC_ALIEN, -1529.7f, 871.4f, 0.0f, false},
    {"Spaceship part 26", "Galileo Observatory roof terrace", PIC_ALIEN, -404.3f, 1100.9f, 0.0f, false},
    {"Spaceship part 27", "Banham Canyon", PIC_ALIEN, -2809.4f, 1449.6f, 0.0f, false},
    {"Spaceship part 28", "East coast sea cave", PIC_ALIEN, 3144.0f, 2184.4f, 0.0f, false},
    {"Spaceship part 29", "Grand Senora", PIC_ALIEN, 815.8f, 1850.9f, 0.0f, false},
    {"Spaceship part 30", "Tongva Hills", PIC_ALIEN, -1944.2f, 1941.1f, 0.0f, false},
    {"Spaceship part 31", "Tongva Valley", PIC_ALIEN, -1436.9f, 2130.2f, 0.0f, false},
    {"Spaceship part 32", "Behind house east of Redwood Lights", PIC_ALIEN, 1367.4f, 2180.6f, 0.0f, false},
    {"Spaceship part 33", "Abandoned house porch", PIC_ALIEN, 172.1f, 2220.1f, 0.0f, false},
    {"Spaceship part 34", "Desert southwest of Sandy Shores Airfield", PIC_ALIEN, 889.3f, 2870.1f, 0.0f, false},
    {"Spaceship part 35", "Satellite Relay Station", PIC_ALIEN, 1963.5f, 2922.8f, 0.0f, false},
    {"Spaceship part 36", "Zancudo River", PIC_ALIEN, -390.4f, 2963.3f, 0.0f, false},
    {"Spaceship part 37", "Zancudo River mouth", PIC_ALIEN, 71.7f, 3279.4f, 0.0f, false},
    {"Spaceship part 38", "Rock outcrop south of Sandy Shores", PIC_ALIEN, 1924.2f, 3471.3f, 0.0f, false},
    {"Spaceship part 39", "Mount Josiah", PIC_ALIEN, -583.2f, 3580.4f, 0.0f, false},
    {"Spaceship part 40", "Hilltop east of Sandy Shores", PIC_ALIEN, 2517.0f, 3789.3f, 0.0f, false},
    {"Spaceship part 41", "Alamo Sea off Sandy Shores", PIC_ALIEN, 1486.0f, 3857.2f, 0.0f, false},
    {"Spaceship part 42", "Cassidy Creek island", PIC_ALIEN, -528.8f, 4440.6f, 0.0f, false},
    {"Spaceship part 43", "East coast boatshed", PIC_ALIEN, 3820.8f, 4441.7f, 0.0f, false},
    {"Spaceship part 44", "Raton Canyon", PIC_ALIEN, -1943.1f, 4585.2f, 0.0f, false},
    {"Spaceship part 45", "Grapeseed cow farm", PIC_ALIEN, 2437.5f, 4780.0f, 0.0f, false},
    {"Spaceship part 46", "Paleto Cove", PIC_ALIEN, -1441.5f, 5414.9f, 0.0f, false},
    {"Spaceship part 47", "Farm shed north of Grapeseed", PIC_ALIEN, 2196.3f, 5599.0f, 0.0f, false},
    {"Spaceship part 48", "Paleto Forest", PIC_ALIEN, -503.2f, 5665.6f, 0.0f, false},
    {"Spaceship part 49", "Paleto Bay fire station tower", PIC_ALIEN, -381.3f, 6086.9f, 0.0f, false},
    {"Spaceship part 50", "Barn east of Paleto Bay", PIC_ALIEN, 441.0f, 6459.6f, 0.0f, false},
    {"Letter scrap 1", "Terminal", PIC_DATABOX, 1026.7f, -3026.1f, 0.0f, false},
    {"Letter scrap 2", "LSIA", PIC_DATABOX, -1048.6f, -2734.2f, 0.0f, false},
    {"Letter scrap 3", "Elysian Island", PIC_DATABOX, -81.1f, -2726.5f, 0.0f, false},
    {"Letter scrap 4", "LSIA", PIC_DATABOX, -917.7f, -2527.4f, 0.0f, false},
    {"Letter scrap 5", "Cypress Flats", PIC_DATABOX, 748.9f, -2298.1f, 0.0f, false},
    {"Letter scrap 6", "El Burro Heights scrapyard", PIC_DATABOX, 1509.1f, -2120.6f, 0.0f, false},
    {"Letter scrap 7", "Davis", PIC_DATABOX, 76.0f, -1970.5f, 0.0f, false},
    {"Letter scrap 8", "Davis", PIC_DATABOX, 0.1f, -1734.0f, 0.0f, false},
    {"Letter scrap 9", "Vespucci Beach skate bowl", PIC_DATABOX, -1380.5f, -1404.4f, 0.0f, false},
    {"Letter scrap 10", "Island southeast of NOOSE HQ", PIC_DATABOX, 2864.8f, -1372.8f, 0.0f, false},
    {"Letter scrap 11", "La Puerta", PIC_DATABOX, -1035.8f, -1273.1f, 0.0f, false},
    {"Letter scrap 12", "Del Perro Pier", PIC_DATABOX, -1821.1f, -1201.4f, 0.0f, false},
    {"Letter scrap 13", "La Mesa", PIC_DATABOX, 643.0f, -1035.7f, 0.0f, false},
    {"Letter scrap 14", "Pillbox Hill", PIC_DATABOX, -119.1f, -977.2f, 0.0f, false},
    {"Letter scrap 15", "Richards Majestic", PIC_DATABOX, -1238.8f, -506.7f, 0.0f, false},
    {"Letter scrap 16", "Alta", PIC_DATABOX, 86.4f, -433.9f, 0.0f, false},
    {"Letter scrap 17", "East Vinewood", PIC_DATABOX, 1096.0f, -210.5f, 0.0f, false},
    {"Letter scrap 18", "Pacific Bluffs cemetery pond island", PIC_DATABOX, -1724.5f, -196.0f, 0.0f, false},
    {"Letter scrap 19", "Hawick", PIC_DATABOX, 265.4f, -199.5f, 0.0f, false},
    {"Letter scrap 20", "Pacific Bluffs", PIC_DATABOX, -3021.4f, 38.0f, 0.0f, false},
    {"Letter scrap 21", "West Vinewood", PIC_DATABOX, -347.3f, 54.9f, 0.0f, false},
    {"Letter scrap 22", "Vinewood Racetrack grandstand", PIC_DATABOX, 1052.2f, 167.6f, 0.0f, false},
    {"Letter scrap 23", "Kortz Center hedge maze center", PIC_DATABOX, -2303.8f, 217.4f, 0.0f, false},
    {"Letter scrap 24", "Lake Vinewood Estates mansion games room", PIC_DATABOX, -138.9f, 868.4f, 0.0f, false},
    {"Letter scrap 25", "Vinewood sign", PIC_DATABOX, 682.5f, 1204.9f, 0.0f, false},
    {"Letter scrap 26", "Tongva Valley roadside fruit stand", PIC_DATABOX, -1548.8f, 1380.2f, 0.0f, false},
    {"Letter scrap 27", "Juice stand north of Galileo Observatory", PIC_DATABOX, -432.0f, 1597.1f, 0.0f, false},
    {"Letter scrap 28", "Island east of Palmer-Taylor Power Station", PIC_DATABOX, 3081.9f, 1648.3f, 0.0f, false},
    {"Letter scrap 29", "Great Chaparral", PIC_DATABOX, -594.4f, 2092.0f, 0.0f, false},
    {"Letter scrap 30", "Sea cove east of wind farm", PIC_DATABOX, 3063.6f, 2212.6f, 0.0f, false},
    {"Letter scrap 31", "Grand Senora", PIC_DATABOX, 180.2f, 2263.8f, 0.0f, false},
    {"Letter scrap 32", "Redwood Lights Track", PIC_DATABOX, 929.7f, 2444.1f, 0.0f, false},
    {"Letter scrap 33", "Lago Zancudo marsh", PIC_DATABOX, -2379.9f, 2657.0f, 0.0f, false},
    {"Letter scrap 34", "Zancudo River", PIC_DATABOX, -861.4f, 2753.3f, 0.0f, false},
    {"Letter scrap 35", "Great Chaparral church graveyard", PIC_DATABOX, -289.0f, 2848.9f, 0.0f, false},
    {"Letter scrap 36", "Stoner Cement Works roof", PIC_DATABOX, 265.7f, 2866.4f, 0.0f, false},
    {"Letter scrap 37", "Rock beside Sandy Shores Airfield runway", PIC_DATABOX, 1294.2f, 3001.9f, 0.0f, false},
    {"Letter scrap 38", "Sandy Shores", PIC_DATABOX, 1568.7f, 3572.8f, 0.0f, false},
    {"Letter scrap 39", "Raton Canyon clifftop over Cassidy Creek", PIC_DATABOX, -1608.6f, 4274.2f, 0.0f, false},
    {"Letter scrap 40", "Northwest Alamo Sea shore", PIC_DATABOX, -2.0f, 4334.8f, 0.0f, false},
    {"Letter scrap 41", "Galilee", PIC_DATABOX, 1336.7f, 4307.2f, 0.0f, false},
    {"Letter scrap 42", "Altruist Camp communications tower", PIC_DATABOX, -1001.5f, 4851.3f, 0.0f, false},
    {"Letter scrap 43", "Grapeseed farm", PIC_DATABOX, 1877.1f, 5079.0f, 0.0f, false},
    {"Letter scrap 44", "El Gordo Lighthouse", PIC_DATABOX, 3436.5f, 5176.9f, 0.0f, false},
    {"Letter scrap 45", "Paleto Forest", PIC_DATABOX, -578.8f, 5470.2f, 0.0f, false},
    {"Letter scrap 46", "Mount Chiliad summit cable-car platform", PIC_DATABOX, 444.7f, 5571.8f, 0.0f, false},
    {"Letter scrap 47", "Paleto Bay beach house deck", PIC_DATABOX, -403.0f, 6319.3f, 0.0f, false},
    {"Letter scrap 48", "Dignity Village camp", PIC_DATABOX, 1439.6f, 6335.2f, 0.0f, false},
    {"Letter scrap 49", "Procopio public restroom steps", PIC_DATABOX, 1469.6f, 6552.2f, 0.0f, false},
    {"Letter scrap 50", "Northern Paleto Bay derelict house", PIC_DATABOX, 66.7f, 6663.2f, 0.0f, false},
    {"Nuclear waste 1", "Paleto Cove", PIC_BLACKBOX, -1435.6f, 5781.1f, 0.0f, false},
    {"Nuclear waste 2", "Northwest of Del Perro Pier end", PIC_BLACKBOX, -1956.5f, -1125.1f, 0.0f, false},
    {"Nuclear waste 3", "Off Palomino Highlands east coast", PIC_BLACKBOX, 2752.9f, -1212.8f, 0.0f, false},
    {"Nuclear waste 4", "Southeast of Palomino Highlands island", PIC_BLACKBOX, 3188.0f, -1668.2f, 0.0f, false},
    {"Nuclear waste 5", "Off south Palomino Highlands", PIC_BLACKBOX, 2555.0f, -2372.5f, 0.0f, false},
    {"Nuclear waste 6", "Off Mount Gordo north shore", PIC_BLACKBOX, 2945.9f, 6537.4f, 0.0f, false},
    {"Nuclear waste 7", "West of Paleto Forest sandy spit", PIC_BLACKBOX, -1266.7f, 6261.8f, 0.0f, false},
    {"Nuclear waste 8", "Off Mount Gordo", PIC_BLACKBOX, 3034.7f, 6550.4f, 0.0f, false},
    {"Nuclear waste 9", "Off Procopio Beach", PIC_BLACKBOX, 1694.5f, 6991.7f, 0.0f, false},
    {"Nuclear waste 10", "Off Procopio Beach", PIC_BLACKBOX, 1233.4f, 7081.1f, 0.0f, false},
    {"Nuclear waste 11", "South of Chumash pier", PIC_BLACKBOX, -3413.7f, 830.2f, 0.0f, false},
    {"Nuclear waste 12", "Off Procopio Beach", PIC_BLACKBOX, 1422.5f, 6854.7f, 0.0f, false},
    {"Nuclear waste 13", "Off west end of Zancudo runway", PIC_BLACKBOX, -3345.1f, 3547.8f, 0.0f, false},
    {"Nuclear waste 14", "Southwest of Zancudo runway west end", PIC_BLACKBOX, -3437.9f, 3069.6f, 0.0f, false},
    {"Nuclear waste 15", "West of North Chumash", PIC_BLACKBOX, -2909.3f, 4204.3f, 0.0f, false},
    {"Nuclear waste 16", "South of Zancudo River mouth", PIC_BLACKBOX, -3179.1f, 2151.3f, 0.0f, false},
    {"Nuclear waste 17", "East of Humane Labs bay mouth", PIC_BLACKBOX, 4146.1f, 3825.9f, 0.0f, false},
    {"Nuclear waste 18", "North of Mount Gordo", PIC_BLACKBOX, 2716.6f, 6956.9f, 0.0f, false},
    {"Nuclear waste 19", "North of Mount Gordo", PIC_BLACKBOX, 2487.5f, 7001.7f, 0.0f, false},
    {"Nuclear waste 20", "Off Pacific Bluffs", PIC_BLACKBOX, -3043.2f, -212.2f, 0.0f, false},
    {"Nuclear waste 21", "West of North Chumash", PIC_BLACKBOX, -2871.1f, 4268.2f, 0.0f, false},
    {"Nuclear waste 22", "Off west side of Paleto Bay", PIC_BLACKBOX, -777.2f, 6726.7f, 0.0f, false},
    {"Nuclear waste 23", "Between Zancudo River mouth and runway", PIC_BLACKBOX, -3008.3f, 2877.7f, 0.0f, false},
    {"Nuclear waste 24", "Under Del Perro Pier far end", PIC_BLACKBOX, -1843.1f, -1260.7f, 0.0f, false},
    {"Nuclear waste 25", "Off Pacific Bluffs", PIC_BLACKBOX, -2591.6f, -470.3f, 0.0f, false},
    {"Nuclear waste 26", "Humane Labs bay", PIC_BLACKBOX, 3825.0f, 3729.2f, 0.0f, false},
    {"Nuclear waste 27", "Humane Labs bay", PIC_BLACKBOX, 3885.4f, 3797.2f, 0.0f, false},
    {"Nuclear waste 28", "Off south tip of Palomino Highlands", PIC_BLACKBOX, 2153.9f, -2826.4f, 0.0f, false},
    {"Nuclear waste 29", "Plane wreck east of Terminal", PIC_BLACKBOX, 1873.5f, -3012.6f, 0.0f, false},
    {"Nuclear waste 30", "Far northwest of Del Perro Pier", PIC_BLACKBOX, -2325.1f, -1046.7f, 0.0f, false},
    {"Stunt jump 1", "LSIA gate ramp", PIC_CAR, -963.2f, -2778.5f, 0.0f, false},
    {"Stunt jump 2", "LSIA east Prepare for Takeoff ramp", PIC_CAR, -854.3f, -2551.8f, 0.0f, false},
    {"Stunt jump 3", "LSIA west Prepare for Takeoff ramp", PIC_CAR, -986.5f, -2507.2f, 0.0f, false},
    {"Stunt jump 4", "Banning", PIC_CAR, 84.7f, -2196.3f, 0.0f, false},
    {"Stunt jump 5", "Elysian Island", PIC_CAR, 367.2f, -2522.3f, 0.0f, false},
    {"Stunt jump 6", "Elysian Island pier end", PIC_CAR, 108.2f, -2815.1f, 0.0f, false},
    {"Stunt jump 7", "Elysian Island pier north", PIC_CAR, 174.6f, -2782.5f, 0.0f, false},
    {"Stunt jump 8", "Elysian Island", PIC_CAR, 124.2f, -2954.8f, 0.0f, false},
    {"Stunt jump 9", "Elysian Island pier east", PIC_CAR, 163.7f, -2961.3f, 0.0f, false},
    {"Stunt jump 10", "Elysian Island", PIC_CAR, 109.1f, -3209.3f, 0.0f, false},
    {"Stunt jump 11", "Elysian Island pier east edge", PIC_CAR, 285.8f, -3014.1f, 0.0f, false},
    {"Stunt jump 12", "Bristols Coke Storage", PIC_CAR, 371.5f, -2635.3f, 0.0f, false},
    {"Stunt jump 13", "Elysian Island rock pile", PIC_CAR, 672.3f, -3003.4f, 0.0f, false},
    {"Stunt jump 14", "Terminal north edge rubble pile", PIC_CAR, 787.8f, -2912.4f, 0.0f, false},
    {"Stunt jump 15", "El Burro oil-field hills", PIC_CAR, 1480.2f, -2218.5f, 0.0f, false},
    {"Stunt jump 16", "Rancho", PIC_CAR, 396.1f, -1656.2f, 0.0f, false},
    {"Stunt jump 17", "Strawberry", PIC_CAR, 453.0f, -1374.9f, 0.0f, false},
    {"Stunt jump 18", "Get Aweigh dealership", PIC_CAR, 364.7f, -1163.0f, 0.0f, false},
    {"Stunt jump 19", "Pillbox Hill", PIC_CAR, -7.6f, -1037.7f, 0.0f, false},
    {"Stunt jump 20", "La Puerta Freeway", PIC_CAR, -425.6f, -1555.6f, 0.0f, false},
    {"Stunt jump 21", "La Puerta", PIC_CAR, -589.3f, -1532.2f, 0.0f, false},
    {"Stunt jump 22", "La Puerta", PIC_CAR, -524.7f, -1489.9f, 0.0f, false},
    {"Stunt jump 23", "Little Seoul", PIC_CAR, -453.6f, -1397.4f, 0.0f, false},
    {"Stunt jump 24", "Little Seoul", PIC_CAR, -437.4f, -1196.3f, 0.0f, false},
    {"Stunt jump 25", "Little Seoul", PIC_CAR, -626.6f, -1075.9f, 0.0f, false},
    {"Stunt jump 26", "Vespucci Canals", PIC_CAR, -882.8f, -854.3f, 0.0f, false},
    {"Stunt jump 27", "Del Perro", PIC_CAR, -1594.8f, -762.4f, 0.0f, false},
    {"Stunt jump 28", "Pacific Bluffs", PIC_CAR, -2009.7f, -319.3f, 0.0f, false},
    {"Stunt jump 29", "Pillbox Hill", PIC_CAR, -268.1f, -770.6f, 0.0f, false},
    {"Stunt jump 30", "San Andreas Avenue overpass broken wall", PIC_CAR, 52.5f, -779.2f, 0.0f, false},
    {"Stunt jump 31", "La Mesa", PIC_CAR, 566.7f, -594.2f, 0.0f, false},
    {"Stunt jump 32", "Pillbox Hill Medical Center stair railing", PIC_CAR, 307.4f, -621.0f, 0.0f, false},
    {"Stunt jump 33", "Freeway overpass north of Arcadius", PIC_CAR, -86.2f, -537.1f, 0.0f, false},
    {"Stunt jump 34", "Little Seoul", PIC_CAR, -445.2f, -542.0f, 0.0f, false},
    {"Stunt jump 35", "Burton", PIC_CAR, -248.7f, -215.4f, 0.0f, false},
    {"Stunt jump 36", "Rockford Hills", PIC_CAR, -594.9f, -109.9f, 0.0f, false},
    {"Stunt jump 37", "Rockford Hills", PIC_CAR, -726.3f, -58.8f, 0.0f, false},
    {"Stunt jump 38", "Golf course broken footbridge", PIC_CAR, -1070.8f, 10.7f, 0.0f, false},
    {"Stunt jump 39", "Richman", PIC_CAR, -1442.9f, 403.0f, 0.0f, false},
    {"Stunt jump 40", "Grand Senora", PIC_CAR, 2.1f, 1720.5f, 0.0f, false},
    {"Stunt jump 41", "Dirt road west of wind farm", PIC_CAR, 1978.7f, 1925.9f, 0.0f, false},
    {"Stunt jump 42", "Freeway broken guard rail dirt ramp", PIC_CAR, 1789.0f, 2049.2f, 0.0f, false},
    {"Stunt jump 43", "Clifftop into Bolingbroke Penitentiary", PIC_CAR, 1687.5f, 2340.3f, 0.0f, false},
    {"Stunt jump 44", "South side of Sandy Shores Airfield", PIC_CAR, 1671.9f, 3151.2f, 0.0f, false},
    {"Stunt jump 45", "Sandy Shores", PIC_CAR, 1637.9f, 3608.3f, 0.0f, false},
    {"Stunt jump 46", "Alamo Sea", PIC_CAR, 466.7f, 4319.4f, 0.0f, false},
    {"Stunt jump 47", "Raton Pass rock ramp over ravine", PIC_CAR, -977.3f, 4180.2f, 0.0f, false},
    {"Stunt jump 48", "Paleto Bay", PIC_CAR, -166.3f, 6578.9f, 0.0f, false},
    {"Stunt jump 49", "Paleto Bay construction site dirt ramp", PIC_CAR, 32.6f, 6526.1f, 0.0f, false},
    {"Stunt jump 50", "Mount Gordo", PIC_CAR, 3352.0f, 5156.3f, 0.0f, false},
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
