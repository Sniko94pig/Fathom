#pragma once
#include <cstddef>
#include <cstdint>
#include <string>

namespace mem {

bool Read(uintptr_t addr, void* out, size_t n);
bool Write(uintptr_t addr, const void* in, size_t n);
std::string Str(uintptr_t addr, size_t max = 256);

template <class T>
bool Get(uintptr_t addr, T& out) {
    return Read(addr, &out, sizeof(T));
}

template <class T>
T Val(uintptr_t addr, T fallback = T()) {
    T v;
    return Read(addr, &v, sizeof(T)) ? v : fallback;
}

}
