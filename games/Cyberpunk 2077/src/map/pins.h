#pragma once
#include "map/archive.h"
#include "map/mapdata.h"
#include <atomic>
#include <cstdint>
#include <string>
#include <vector>

namespace cpmap {

std::string DistrictName(const std::string& key);
bool LoadPins(Archives& ar, std::vector<RawPin>& out, std::string& note, const std::atomic<bool>* cancel);
uint32_t Murmur3(const std::string& s, uint32_t seed);

}
