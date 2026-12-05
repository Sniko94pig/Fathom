#pragma once
#include "core/model.h"
#include <mutex>
#include <string>
#include <vector>

namespace ui {
class Menu;
}

namespace ttgame {

bool Prepare(std::string& err);
void Wire(core::Model& model, std::mutex& lock, ui::Menu* menu);
bool Start(std::string& err);
void RequestStop();
bool Stopped();
bool SafeToUnload();
bool UnloadWanted();
bool PausedUnload();
void SetFolder(const std::wstring& dir);
void SetSettingsNote(const std::string& note);
void Note(const std::string& text);
void PumpApp(bool alone);
void DropApp();

}
