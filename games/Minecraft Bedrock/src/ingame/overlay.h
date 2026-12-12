#pragma once
#include "ui/atlas.h"
#include <windows.h>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace overlay {

struct Callbacks {
    std::function<void()> frame;
    std::function<bool()> wantsInput;
    std::function<bool()> wantsKeyboard;
    std::function<void(const ui::Atlas&, uint64_t)> atlasReady;
    std::function<void(uint64_t)> mapReady;
    std::function<void(uint64_t, uint64_t)> detailReady;
    std::function<void(uint64_t)> logoReady;
    std::function<void(uint64_t, int, int)> mapImageReady;
    std::function<void(void*)> window;
    std::function<bool(UINT, WPARAM, LPARAM)> filter;
    std::wstring folder;
};

bool Start(Callbacks cb);
void LoadAtlas(const std::wstring& folder);
void SetMapImage(std::vector<uint8_t>&& rgba, int width, int height);
void SetMapLevels(std::vector<std::vector<uint8_t>>&& levels, int width, int height);
void SetDetail(std::vector<uint8_t>&& rgba, int width, int height, uint64_t tag);
bool Stop();
bool Running();
bool Failed();
int VirtualKeyFor(int imguiKey);
uint64_t FrameCount();
void TakeLook(float& dx, float& dy);
void AddMouse(float dx, float dy);
bool GameActive();
void ScreenSize(float& w, float& h);
LRESULT CallGame(UINT msg, WPARAM w, LPARAM l);
void PostGame(UINT msg, WPARAM w, LPARAM l);

}
