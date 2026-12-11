#pragma once
#include "core/model.h"
#include <string>
#include <vector>

namespace ccgame {

void Wire(core::Model& m);
void SetIconSheet(int w, int h);
void Step(core::Model& m, unsigned long long now);
std::vector<std::string> TakeNotes();
std::string Status(bool& good);

void UiTick();
void UiStop();

void RequestStop();
bool Stopped();

}
