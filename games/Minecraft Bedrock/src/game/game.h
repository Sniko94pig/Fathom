#pragma once
#include "core/model.h"
#include <windows.h>
#include <string>
#include <vector>

namespace ui {
class Menu;
}

namespace game {

bool RightGame(std::string& why);
bool KnownBuild(std::string& why);
std::string GameVersion();
std::vector<std::string> MobIds();
bool Attach(std::string& why);
void Wire(core::Model& m);
void Frame(core::Model& m, ui::Menu& menu);
void SetMenuState(bool open, bool focused);
bool Filter(UINT msg, WPARAM w, LPARAM l);
std::vector<std::string> TakeNotes();
void LoadKept(core::Model& m, const std::wstring& folder);
bool HasKept();
void KeptView(core::Model& m);
void BeginUnload();
bool Shutdown();
bool Detach();

}
