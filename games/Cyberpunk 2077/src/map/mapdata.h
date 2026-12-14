#pragma once
#include "map/labels.h"
#include "map/raster.h"
#include <atomic>
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace cpmap {

enum class PlaceKind {
    District,
    FastTravel,
    Ripperdoc,
    GunShop,
    ClothingShop,
    Apartment,
    Landmark,
    Food,
    Bar,
    Medpoint,
    JunkShop,
    MeleeShop,
    NetShop,
    Glamdoc,
    Fixer,
    CarDealer,
    Tarot,
    Stash,
    Psycho,
    Gig,
    Crime,
    Other
};

struct VariantInfo {
    const char* variant;
    PlaceKind kind;
    const char* key;
    const char* fallback;
    int group;
    float merge;
};

inline constexpr VariantInfo kVariants[] = {
    {"ServicePointRipperdocVariant", PlaceKind::Ripperdoc, "UI-MappinTypes-RipperdocServicePoint", "Ripperdoc", 3, 25.0f},
    {"ServicePointGunsVariant", PlaceKind::GunShop, "UI-MappinTypes-GunServicePoint", "Gun shop", 4, 25.0f},
    {"ServicePointClothesVariant", PlaceKind::ClothingShop, "UI-MappinTypes-ClothingServicePoint", "Clothing shop", 5, 25.0f},
    {"ServicePointFoodVariant", PlaceKind::Food, "UI-MappinTypes-FoodServicePoint", "Food", 7, 20.0f},
    {"ServicePointBarVariant", PlaceKind::Bar, "UI-MappinTypes-BarServicePoint", "Bar", 8, 20.0f},
    {"ServicePointMedsVariant", PlaceKind::Medpoint, "UI-MappinTypes-MedicineServicePoint", "Medpoint", 9, 20.0f},
    {"ServicePointJunkVariant", PlaceKind::JunkShop, "UI-MappinTypes-JunkServicePoint", "Junk shop", 10, 20.0f},
    {"ServicePointMeleeTrainerVariant", PlaceKind::MeleeShop, "UI-MappinTypes-MeleeServicePoint", "Melee weapons", 11, 20.0f},
    {"ServicePointNetTrainerVariant", PlaceKind::NetShop, "UI-MappinTypes-NetTrainerServicePoint", "Netrunner shop", 12, 20.0f},
    {"Zzz21_ServicePointGlamdocVariant", PlaceKind::Glamdoc, "UI-MappinTypes-GlamdocServicePoint", "Glamdoc", 13, 20.0f},
    {"FixerVariant", PlaceKind::Fixer, "UI-MappinTypes-Fixer", "Fixer", 14, 20.0f},
    {"Zzz01_CarForPurchaseVariant", PlaceKind::CarDealer, "UI-MappinTypes-CarForPurchase", "Car for sale", 15, 10.0f},
    {"Zzz02_MotorcycleForPurchaseVariant", PlaceKind::CarDealer, "UI-MappinTypes-MotorcycleForPurchase", "Motorcycle for sale", 15, 10.0f},
    {"TarotVariant", PlaceKind::Tarot, "UI-MappinTypes-Tarot", "Tarot card", 16, 3.0f},
    {"HiddenStashVariant", PlaceKind::Stash, "UI-MappinTypes-HiddenStash", "Hidden stash", 17, 3.0f},
    {"HuntForPsychoVariant", PlaceKind::Psycho, "UI-MappinTypes-HuntforPsycho", "Cyberpsycho sighting", 18, 5.0f},
    {"ThieveryVariant", PlaceKind::Gig, "UI-MappinTypes-Thievery", "Gig: thievery", 19, 5.0f},
    {"ClientInDistressVariant", PlaceKind::Gig, "UI-MappinTypes-ClientinDistress", "Gig: client in distress", 19, 5.0f},
    {"BountyHuntVariant", PlaceKind::Gig, "UI-MappinTypes-BountyHunt", "Gig: bounty hunt", 19, 5.0f},
    {"RetrievingVariant", PlaceKind::Gig, "UI-MappinTypes-Retrieving", "Gig: retrieving", 19, 5.0f},
    {"SabotageVariant", PlaceKind::Gig, "UI-MappinTypes-Sabotage", "Gig: sabotage", 19, 5.0f},
    {"GangWatchVariant", PlaceKind::Crime, "UI-MappinTypes-GangWatch", "Assault in progress", 20, 5.0f},
    {"OutpostVariant", PlaceKind::Crime, "UI-MappinTypes-Outpost", "Organized crime", 20, 5.0f},
    {"ResourceVariant", PlaceKind::Crime, "UI-MappinTypes-Resource", "Reported crime", 20, 5.0f},
    {"SmugglersDenVariant", PlaceKind::Crime, "UI-MappinTypes-SmugglersDen", "Smugglers' den", 20, 5.0f},
};

inline const VariantInfo* FindVariant(const std::string& v) {
    for (const VariantInfo& i : kVariants)
        if (v == i.variant) return &i;
    return nullptr;
}

struct Place {
    std::string name;
    PlaceKind kind = PlaceKind::Other;
    float x = 0, y = 0, z = 0;
    bool hasZ = true;
};

struct RawPin {
    PlaceKind kind = PlaceKind::Other;
    std::string variant;
    uint64_t record = 0;
    bool metro = false;
    float x = 0, y = 0, z = 0;
    float fx = 0, fy = 0;
};

struct DistrictArea {
    std::string key;
    std::string name;
    bool main = false;
    std::vector<float> xs, ys;
    float cx = 0, cy = 0;
    bool Contains(float x, float y) const;
};

struct HeightGrid {
    float minX = 0, minY = 0, cell = 8.0f;
    int w = 0, h = 0;
    std::vector<float> ground;
    std::vector<float> top;
    bool Sample(float wx, float wy, float& groundZ, float& topZ) const;
};

struct World {
    Scene scene;
    std::vector<Label> labels;
    std::vector<Place> places;
    std::vector<RawPin> pins;
    std::vector<DistrictArea> districts;
    HeightGrid heights;
    float minX = 0, minY = 0, maxX = 0, maxY = 0;
    std::string summary;
    std::unordered_map<uint64_t, std::string> text;
    std::unordered_map<std::string, std::string> textKeys;
    std::string locale;
};

bool LoadWorld(World& w, std::string& why, const std::atomic<bool>* cancel);

}
