#pragma once
#include "imgui.h"
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace cospage {

enum Chip { All = 0, Worn = 1, Head = 2, Face = 3, Body = 4, Hands = 5, Held = 6 };

struct Entry {
    std::string id, name, key;
    int chip = Body;
    int slot = -1;
    bool held = false;
};

struct Thumb {
    ImTextureID tex = ImTextureID_Invalid;
    std::vector<ImVec2> pos, uv;
    std::vector<unsigned short> idx;
};

struct View {
    std::shared_ptr<const std::vector<Entry>> items;
    std::vector<std::string> worn, loading, failed;
    bool inWorld = false;
    std::function<std::shared_ptr<const Thumb>(const std::string&)> thumb;
};

std::string Key(const std::string& text);
void Draw(ImVec2 a, ImVec2 b, const View& v, const char* warning);

}
