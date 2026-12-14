#pragma once
#include <array>
#include <atomic>
#include <cstdint>
#include <string>
#include <vector>

namespace mobicons {

struct ItemPic {
    std::string id, how;
};

struct BuildPic {
    std::string id;
    int w = 0, h = 0, d = 0;
    std::vector<std::array<int, 3>> at;
    std::vector<std::array<uint8_t, 4>> rgba;
};

std::wstring GamePacks();
std::string Stamp(const std::string& version, const std::vector<std::string>& mobs, const std::vector<ItemPic>& items,
                  const std::vector<BuildPic>& builds);
int Make(const std::wstring& out, const std::wstring& packs, const std::vector<std::string>& ids, const std::vector<ItemPic>& items,
         const std::vector<BuildPic>& builds, const std::string& stamp, const std::atomic<bool>& stop);

}
