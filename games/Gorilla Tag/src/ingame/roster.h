#pragma once
#include "imgui.h"
#include <string>
#include <vector>

namespace roster {

struct Row {
    std::string name, user;
    int actor = -1;
    bool tagged = false, muted = false, talking = false, master = false, local = false;
    bool reported = false, canReport = false;
    bool sent[3] = {false, false, false};
    ImU32 color = 0;
};

struct View {
    std::vector<Row> rows;
    std::string mode;
    bool inRoom = false, tagGame = false, gamemode = false;
    bool canMute = false, allMuted = false;
};

enum class Ask { None, Mute, Unmute, Report, MuteAll, UnmuteAll };

enum Reason { HateSpeech = 0, Cheating = 1, Toxicity = 2 };

struct Press {
    Ask ask = Ask::None;
    int actor = -1;
    int reason = -1;
};

Press Draw(ImVec2 a, ImVec2 b, const View& v, const char* warning);

}
