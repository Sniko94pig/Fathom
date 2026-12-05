#pragma once
#include "imgui.h"
#include <string>
#include <vector>

namespace soundpage {

struct View {
    std::vector<std::string> names;
    std::string playing, blocked;
    bool loading = false;
};

void Draw(ImVec2 a, ImVec2 b, const View& v, const char* warning);

}
