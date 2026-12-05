#include "ingame/soundpage.h"
#include "ui/icons.h"
#include "ui/ui.h"
#include "vr/icons.h"
#include "vr/panel_ui.h"
#include <algorithm>

namespace soundpage {

namespace {

using namespace ui;

int page = 0;

float Volumes(core::Model* m, float x, float y, float w) {
    core::Feature* vol = m ? m->find("sound_volume") : nullptr;
    core::Feature* mine = m ? m->find("sound_hear_volume") : nullptr;
    core::Feature* hear = m ? m->find("sound_hear") : nullptr;
    float top = y;
    if (vol && mine) {
        float gap = S(8), half = (w - gap) * 0.5f;
        vrui::FeatureRow(*vol, ImVec2(x, y), half);
        vrui::FeatureRow(*mine, ImVec2(x + half + gap, y), half);
        y += std::max(vrui::RowHeight(*vol), vrui::RowHeight(*mine)) + S(8);
    } else if (vol || mine) {
        core::Feature* one = vol ? vol : mine;
        vrui::FeatureRow(*one, ImVec2(x, y), w);
        y += vrui::RowHeight(*one) + S(8);
    }
    if (hear) {
        vrui::FeatureRow(*hear, ImVec2(x, y), w);
        y += vrui::RowHeight(*hear) + S(8);
    }
    return y - top;
}

}

void Draw(ImVec2 a, ImVec2 b, const View& v, const char* warning) {
    core::Model* m = vrui::Model();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    float x = a.x, y = a.y, w = b.x - a.x;
    y += vrui::Banner(ImVec2(x, y), w, warning) + S(10);
    std::string status;
    ImU32 sc = White(0.75f);
    if (!v.playing.empty()) {
        status = "Playing " + v.playing;
        sc = IM_COL32(77, 219, 115, 255);
    } else if (v.loading) {
        status = "Loading the sound";
    } else if (!v.blocked.empty()) {
        status = v.blocked;
        sc = White(0.55f);
    } else {
        status = "Pick a sound to play it in voice chat";
    }
    float bw = S(96), bh = S(32);
    Icon(dl, ImVec2(x + S(12), y + bh * 0.5f), S(15), sc, v.playing.empty() ? VRI_MUSIC : VRI_AUDIO_LINES);
    TextFit(dl, T().medium, 13, ImVec2(x + S(28), y + bh * 0.5f - S(9)), w - bw * 2 - S(44), sc, status.c_str());
    core::Feature* stop = m ? m->find("sound_stop") : nullptr;
    core::Feature* imp = m ? m->find("sound_import") : nullptr;
    if (Button("snd_import", "Import", ImVec2(b.x - bw * 2 - S(8), y), ImVec2(bw, bh), Btn::Ghost, VRI_UPLOAD, imp && imp->available) && imp)
        vrui::Run(*imp);
    if (Button("snd_stop", "Stop", ImVec2(b.x - bw, y), ImVec2(bw, bh), Btn::Danger, VRI_SQUARE, stop && stop->available) && stop)
        vrui::Run(*stop);
    y += bh + S(10);
    y += Volumes(m, x, y, w);
    core::Feature* board = m ? m->find("sound_board") : nullptr;
    if (v.names.empty()) {
        vrui::Empty(ImVec2(x, y), b, VRI_FILE_AUDIO, "No sounds yet. Press Import, or put mp3, wav or ogg files in the sounds folder");
        return;
    }
    const int cols = 2;
    float gap = S(8);
    float cellH = S(38);
    int rows = std::max(1, (int)((b.y - y - S(40)) / (cellH + gap)));
    int per = rows * cols;
    int pages = ((int)v.names.size() + per - 1) / per;
    page = std::clamp(page, 0, std::max(0, pages - 1));
    float cellW = (w - gap) / cols;
    int first = page * per;
    for (int i = 0; i < per && first + i < (int)v.names.size(); ++i) {
        int idx = first + i;
        ImVec2 pos(x + (i % cols) * (cellW + gap), y + (i / cols) * (cellH + gap));
        std::string label = std::to_string(idx + 1) + ". " + v.names[idx];
        if (label.size() > 34) label = label.substr(0, 33) + "...";
        std::string id = "snd_" + std::to_string(idx);
        bool on = !v.playing.empty() && v.names[idx] == v.playing;
        if (Button(id.c_str(), label.c_str(), pos, ImVec2(cellW, cellH), on ? Btn::Primary : Btn::Tint, VRI_MUSIC, board && board->available) && board) {
            board->inputs = {std::to_string(idx + 1)};
            vrui::Run(*board);
        }
    }
    if (pages > 1) {
        float py = b.y - S(32);
        std::string label = "Page " + std::to_string(page + 1) + " of " + std::to_string(pages);
        ImVec2 ts = Measure(T().medium, 12, label.c_str());
        Text(dl, T().medium, 12, ImVec2(x + (w - ts.x) * 0.5f, py + S(6)), White(0.7f), label.c_str());
        if (vrui::Step("snd_prev", VRI_CHEVRON_LEFT, ImVec2(x, py), ImVec2(S(60), S(30)), page > 0)) --page;
        if (vrui::Step("snd_next", ICON_CHEVRON_RIGHT, ImVec2(b.x - S(60), py), ImVec2(S(60), S(30)), page < pages - 1)) ++page;
    }
}

}
