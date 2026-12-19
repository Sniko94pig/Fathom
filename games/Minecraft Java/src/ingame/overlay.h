#pragma once
#include "ui/atlas.h"
#include <functional>
#include <string>

namespace overlay {

struct Callbacks {
    std::function<void()> frame;
    std::function<bool()> wantsInput;
    std::function<bool()> keysAllowed;
    std::function<bool(int)> eatKey;
    std::function<void(bool)> capture;
    std::function<void(const ui::Atlas&, unsigned int)> atlasReady;
    std::function<void(unsigned int)> logoReady;
};

bool Start(Callbacks cb);
void Stop();
bool Rendering();
int VirtualKeyFor(int imguiKey);
void LoadAtlas(const std::wstring& folder);

}
