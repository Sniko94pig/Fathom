#pragma once
#include <cstdint>
#include <functional>

namespace overlay {

struct Callbacks {
    std::function<void()> frame;
    std::function<bool()> wantsInput;
    std::function<void(uint64_t)> logoReady;
    std::function<void(void*)> window;
    std::function<void()> lost;
    std::function<bool()> menuShown;
};

bool Start(Callbacks cb);
bool Stop();
bool Rendering();
uint64_t MakeTexture(const uint8_t* rgba, int w, int h);

}
