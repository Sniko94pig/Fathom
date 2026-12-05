#pragma once
#include "imgui.h"
#include <string>

namespace huddraw {

enum Sor { SorSafe, SorNotSafe, SorIt, SorNoTaggers, SorNoRoom };

struct CardInfo {
    std::string name, user;
    bool tagged = false, muted = false, talking = false, master = false, tagGame = false;
    ImU32 accent = 0;
    float dist = 0.0f;
};

void Box(ImDrawList* dl);
void SorSign(ImDrawList* dl, int state, float meters);
void ModeSign(ImDrawList* dl, const std::string& mode, int players, bool inRoom);
void Ring(ImDrawList* dl);
void Card(ImDrawList* dl, int slot, const CardInfo& c);

}
