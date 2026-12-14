#pragma once
#include "core/model.h"
#include <mutex>
#include <string>
#include <vector>

namespace tfgame {

bool Prepare(std::string& err);
void Wire(core::Model& model, std::mutex& lock);
bool Start(std::string& err);
void RequestStop();
bool Stopped();
bool SafeToUnload();
std::vector<std::string> TakeNotes();
void SetMenu(bool open, bool focused);
void SetFolder(const std::wstring& dir);
void Note(const std::string& text);

}

namespace tfitems {
bool HudShown();
}
