#pragma once
#include <cstdint>
#include <functional>
#include <string>

namespace overlay {

struct Callbacks {
    std::function<void()> frame;
    std::function<bool()> interactive;
    std::function<void(uint64_t)> logoReady;
    std::function<void()> uiTick;
    std::function<void()> uiStop;
};

void* FindGameWindow();
bool Start(void* gameWindow, Callbacks cb, std::string& err);
void Frame();
bool GameGone();
void Hide();
uint64_t AddTexture(const uint8_t* rgba, int w, int h);
void PostTick();
bool Stop();

}
