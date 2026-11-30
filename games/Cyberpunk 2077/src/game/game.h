#pragma once
#include "core/model.h"
#include <cstdint>
#include <functional>
#include <mutex>
#include <string>
#include <vector>

namespace game {

std::string GameVersion();
bool RightGame(std::string& why);
bool KnownBuild(std::string& why);
void Wire(core::Model& model, std::mutex& lock);
void SetFolder(const std::wstring& folder);
void SetBackup(std::function<std::string()> fn);
bool Attach(void* module, std::string& why);
bool Shutdown();
bool Detach();
bool WantsUnload(std::string& why);
bool Ticking();
std::vector<std::string> TakeNotes();
void SetMenuState(bool open, bool focused, bool mapVisible);
void DrawWorld();
void AfterMenu();
void MapTextureReady(uint64_t tex);
void MapDetailReady(uint64_t tex, uint64_t tag);

}
