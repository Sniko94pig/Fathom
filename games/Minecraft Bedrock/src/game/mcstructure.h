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

struct SaveState {
    std::string key;
    int type = 1;
    int32_t num = 0;
    std::string text;
};

struct SaveBlock {
    std::string name;
    int32_t version = 0;
    std::vector<SaveState> states;
};

bool Load(const std::wstring& path, Structure& out, std::string& why);
bool Save(const std::wstring& path, int w, int h, int d, const std::vector<SaveBlock>& palette, const std::vector<int32_t>& cells);

}
