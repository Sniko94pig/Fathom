#pragma once
#include "map/labels.h"
#include "map/raster.h"
#include <atomic>
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace cpmap {

enum class PlaceKind { District, FastTravel, Ripperdoc, GunShop, ClothingShop, Apartment, Landmark, Other };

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
