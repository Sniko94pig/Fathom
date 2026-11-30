#pragma once
#include <cstdint>
#include <string_view>

namespace tdb {

uint64_t Id(std::string_view name);
bool Ready();
bool ReadFloat(uint64_t id, float& out);
bool ReadInt(uint64_t id, int32_t& out);
bool SetFloat(uint64_t id, float want, float& got);
bool SetInt(uint64_t id, int32_t want, int32_t& got);
bool Changed(uint64_t id);
void Restore(uint64_t id);
void RestoreAll();

}
