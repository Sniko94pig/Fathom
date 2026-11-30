#include "game/hooks.h"
#include "ingame/log.h"
#include "MinHook.h"
#include <windows.h>
#include <atomic>
#include <mutex>
#include <vector>

namespace hooks {

namespace {

using TickFn = bool (*)(void*, void*);
TickFn oTick = nullptr;
void* tickTarget = nullptr;
std::function<void()> tickFn;
std::atomic<int> busy{0};
std::mutex lock;
std::vector<void*> created;

bool HookTick(void* state, void* app) {
    Scope s;
    bool r = oTick(state, app);
    if (tickFn) tickFn();
    return r;
}

}

Scope::Scope() { ++busy; }

Scope::~Scope() { --busy; }

bool Create(void* target, void* detour, void** original, const char* name) {
    if (!target) {
        LOG("hook %s: target not found", name);
        return false;
    }
    MH_STATUS s = MH_CreateHook(target, detour, original);
    if (s != MH_OK) {
        LOG("hook %s could not be created (%d)", name, (int)s);
        return false;
    }
    std::lock_guard<std::mutex> g(lock);
    created.push_back(target);
    return true;
}

bool Enable(void* target) { return target && MH_EnableHook(target) == MH_OK; }

bool Disable(void* target) { return target && MH_DisableHook(target) == MH_OK; }

bool InstallTick(void* target, std::function<void()> fn) {
    tickFn = std::move(fn);
    if (!Create(target, (void*)&HookTick, (void**)&oTick, "game update")) return false;
    if (!Enable(target)) {
        LOG("game update hook could not be enabled");
        return false;
    }
    tickTarget = target;
    LOG("game update hook installed at %p", target);
    return true;
}

void DisableAll() {
    std::vector<void*> list;
    {
        std::lock_guard<std::mutex> g(lock);
        list = created;
    }
    for (void* t : list) MH_DisableHook(t);
}

bool Idle() { return busy.load() == 0; }

int Busy() { return busy.load(); }

}
