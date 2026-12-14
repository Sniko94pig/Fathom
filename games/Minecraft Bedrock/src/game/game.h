#pragma once
#include "core/model.h"
#include "game/mobicons.h"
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
std::vector<mobicons::ItemPic> ItemPics();
std::vector<mobicons::BuildPic> BuildPics();
bool Attach(std::string& why);
void Wire(core::Model& m);
void Frame(core::Model& m, ui::Menu& menu);
void SetMenuState(bool open, bool focused);
bool Filter(UINT msg, WPARAM w, LPARAM l);
std::vector<std::string> TakeNotes();
void SetFolder(const std::wstring& folder);
void LoadKept(core::Model& m, const std::wstring& folder);
bool HasKept();
void KeptView(core::Model& m);
void BeginUnload();
bool Shutdown();
bool Detach();

}
