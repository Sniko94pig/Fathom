#pragma once
#include "imgui.h"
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

struct View {
    std::shared_ptr<const std::vector<Entry>> items;
    std::vector<std::string> worn, loading, failed;
    bool inWorld = false;
};

std::string Key(const std::string& text);
void Draw(ImVec2 a, ImVec2 b, const View& v, const char* warning);

}
