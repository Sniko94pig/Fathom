#pragma once
#include "map/labels.h"
#include "map/raster.h"
#include <atomic>
#include <cstdint>
#include <string>
#include <vector>

namespace cpmap {

enum class PlaceKind { District, FastTravel, Ripperdoc, GunShop, ClothingShop, Apartment, Landmark, Other };

struct Place {
    std::string name;
    PlaceKind kind = PlaceKind::Other;
    float x = 0, y = 0, z = 0;
    bool hasZ = true;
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
    HeightGrid heights;
    float minX = 0, minY = 0, maxX = 0, maxY = 0;
    std::string summary;
};

bool LoadWorld(World& w, std::string& why, const std::atomic<bool>* cancel);

}
