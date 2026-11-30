#pragma once
#include "game/red.h"
#include <cstdint>
#include <vector>

namespace native {

using Handler = void (*)(void* ctx, void* frame, void* result, void* resultType);

struct Hook {
    const char* name = "";
    void* func = nullptr;
    void* target = nullptr;
    Handler original = nullptr;
    bool created = false;
    bool enabled = false;
};

struct Snapshot {
    uint8_t* code = nullptr;
    void* data = nullptr;
    void* dataType = nullptr;
    uint16_t paramFlags = 0;
    uint8_t currentParam = 0;
    uint8_t direct = 0;
};

bool Prepare(Hook& h, void* func, void* detour);
void Enable(Hook& h, bool on);
Snapshot Save(void* frame);
void Load(void* frame, const Snapshot& s);
bool Read(void* func, void* frame, std::vector<red::Value>& out);
void SkipEnd(void* frame);
void* Context(void* frame);

}
