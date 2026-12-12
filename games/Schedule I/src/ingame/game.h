#pragma once
#include "core/model.h"
#include <functional>
#include <mutex>
#include <string>
#include <vector>

namespace s1game {

using Asker = std::function<bool(const std::string&, const std::string&, const std::string&, std::function<void()>)>;

bool Prepare(std::string& err);
void Wire(core::Model& model, std::mutex& lock);
bool Start(std::string& err);
void RequestStop();
bool Stopped();
bool SafeToUnload();
void FinishBackup();
bool Idle();
std::vector<std::string> TakeNotes();
void SetMenu(bool open, bool focused);
void SetGameWindow(void* hwnd);
void SetFolder(const std::wstring& dir);
void SetAsker(Asker ask);

}
