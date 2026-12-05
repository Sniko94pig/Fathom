#pragma once
#include "imgui.h"
#include <string>
#include <vector>

namespace roster {

struct Row {
    std::string name, user;
    bool tagged = false, muted = false, talking = false, master = false, local = false;
    ImU32 color = 0;
};

struct View {
    std::vector<Row> rows;
    std::string mode;
    bool inRoom = false, tagGame = false, gamemode = false;
};

void Draw(ImVec2 a, ImVec2 b, const View& v, const char* warning);

}
