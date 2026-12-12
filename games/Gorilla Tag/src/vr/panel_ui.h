#pragma once
#include "core/model.h"
#include "imgui.h"
#include <functional>
#include <mutex>
#include <string>
#include <utility>
#include <vector>

namespace ui {
class Menu;
}

namespace vrui {

struct Page {
    std::string id;
    std::string title;
    std::function<void(ImVec2 a, ImVec2 b)> draw;
};

struct Hooks {
    std::function<std::string(bool& good)> status;
    std::vector<Page> pages;
    std::vector<std::string> hidden;
    std::vector<std::string> prefs;
    std::vector<std::string> danger;
    std::vector<std::pair<std::string, std::string>> controls;
    std::vector<std::pair<std::string, std::string>> sections;
    std::vector<std::pair<std::string, std::string>> parents;
    std::string hideHint;
    bool keybinds = false;
};

void Setup(core::Model* model, std::mutex* lock, ui::Menu* menu, Hooks hooks);
void Draw(int w, int h);
int TakePresses();
void Reset();

core::Model* Model();
std::string& KeyCapture();
bool HasPage(const std::string& id);
void ShowPage(const std::string& id);
std::string KeyName(int key);
void Notify(const std::string& text, const char* icon);
void Run(core::Feature& f);
float Card(ImVec2 pos, float w, float h, const char* title);
float Banner(ImVec2 pos, float w, const char* text);
float RowHeight(const core::Feature& f);
void FeatureRow(core::Feature& f, ImVec2 pos, float w);
bool Step(const char* id, const char* icon, ImVec2 pos, ImVec2 size, bool enabled);
float Pill(ImDrawList* dl, ImVec2 leftCenter, const char* icon, const char* text, ImU32 fg, ImU32 bg);
void Empty(ImVec2 a, ImVec2 b, const char* icon, const char* text);
void Slab(ImDrawList* dl, ImVec2 a, ImVec2 b, ImU32 col, float dx);
void SlabLine(ImDrawList* dl, ImVec2 a, ImVec2 b, ImU32 col, float dx, float th);

}
