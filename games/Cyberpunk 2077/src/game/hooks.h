#pragma once
#include <cstdint>
#include <functional>

namespace hooks {

bool InstallTick(void* target, std::function<void()> fn);
bool Create(void* target, void* detour, void** original, const char* name);
bool Enable(void* target);
bool Disable(void* target);
void DisableAll();
bool Idle();
int Busy();

struct Scope {
    Scope();
    ~Scope();
};

}
