#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace mcstructure {

struct Block {
    std::string name;
    std::string states;
    bool air = false;
};

struct Structure {
    int w = 0, h = 0, d = 0;
    std::vector<Block> palette;
    std::vector<int32_t> cells;
};

bool Load(const std::wstring& path, Structure& out, std::string& why);

}
