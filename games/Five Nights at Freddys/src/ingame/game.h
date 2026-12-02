#pragma once
#include "core/model.h"
#include <mutex>
#include <string>
#include <vector>

namespace fnaf1game {

bool Prepare(std::string& err);
bool WrongGame();
void Wire(core::Model& model, std::mutex& lock);
bool Start(std::string& err);
void RequestStop();
bool Stopped();
bool SafeToUnload();
void Shutdown();
std::vector<std::string> TakeNotes();
void SetMenu(bool open, bool focused);
void Draw(float scale);
void DeviceLost();

}
