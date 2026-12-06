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
bool Valid(const std::string& code, size_t most = kMaxCode);
std::string Keep(const std::string& raw, size_t most);
void TextBox(ImDrawList* dl, ImVec2 a, ImVec2 b, const std::string& text, size_t most, const char* empty);
float Keys(const char* prefix, ImVec2 at, float w, std::string& text, size_t most, bool usable);
float LineHeight();
void Line(ImDrawList* dl, ImVec2 pos, float w, const char* icon, ImU32 col, const std::string& text);
void Draw(ImVec2 a, ImVec2 b, const View& v);

}
