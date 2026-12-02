#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace assets {

enum class Id { Face, Scream, GoldenScream };

struct Picture {
    int w = 0, h = 0;
    std::vector<uint8_t> rgba;
};

bool Raw(const std::wstring& exe, Id id, std::vector<uint8_t>& out, std::string& err);
bool Face(const std::wstring& exe, Picture& out, std::string& err);
bool Sound(const std::wstring& exe, Id id, std::vector<uint8_t>& wav, std::string& err);

}
