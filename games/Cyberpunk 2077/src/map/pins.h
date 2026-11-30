#pragma once
#include "map/archive.h"
#include "map/mapdata.h"
#include <atomic>
#include <string>
#include <vector>

namespace cpmap {

std::string DistrictName(const std::string& key);
bool LoadPins(Archives& ar, std::vector<Place>& out, std::string& note, const std::atomic<bool>* cancel);

}
