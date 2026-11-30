#pragma once
#include "game/red.h"
#include <cstdint>
#include <string>
#include <vector>

namespace cp {

void* GameSystem(const char* getter);
void* ScriptSystem(const char* name);
void TickCacheClear();
red::Value EntityIdOf(void* entity);
red::Value StatsIdOf(void* entity);
int64_t E(const char* enumName, const char* value);
uint64_t CN(const char* s);
void* M(const char* cls, const char* name, int params);
void* G(const char* name, int params);
void* MO(const char* cls, const char* name, std::initializer_list<std::string_view> params, const char* ret = "");
void* GO(const char* name, std::initializer_list<std::string_view> params, const char* ret = "");

struct ModSet {
    struct Entry {
        red::Value id;
        red::Value mod;
    };
    std::vector<Entry> list;
    void* owner = nullptr;
    bool Add(void* entity, const char* stat, int type, float value);
    void Clear();
    bool Empty() const { return list.empty(); }
};

bool QueueEvent(void* entity, const red::Value& evt);
bool PsmBool(void* player, const char* name, bool value);
bool PsmInt(void* player, const char* name, int32_t value);
float StatValue(void* entity, const char* stat);
float PoolValue(void* entity, const char* pool, bool percent);
float PoolMax(void* entity, const char* pool);
bool PoolToMax(void* entity, const char* pool);

struct Flags {
    bool menu = false;
    bool photo = false;
    bool dead = false;
    bool vehicle = false;
    bool workspot = false;
    bool scene = false;
    bool swimming = false;
    int highLevel = 0;
    bool valid = false;
};

Flags ReadFlags(void* player);

}
