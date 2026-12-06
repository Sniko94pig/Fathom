#pragma once
#include "imgui.h"
#include <cstddef>
#include <string>

namespace roompage {

inline constexpr size_t kMaxCode = 10;

struct View {
    bool inRoom = false;
    std::string room, joining, blocked, saved;
};

std::string Clean(const std::string& raw);
bool Valid(const std::string& code);
void Draw(ImVec2 a, ImVec2 b, const View& v);

}
