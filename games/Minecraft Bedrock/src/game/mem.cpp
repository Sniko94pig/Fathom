#include "game/mem.h"
#include <windows.h>
#include <cstring>

namespace mem {

namespace {

int Copy(void* dst, const void* src, size_t n) {
    __try {
        std::memcpy(dst, src, n);
        return 1;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
}

bool Plausible(uintptr_t a, size_t n) { return a >= 0x10000 && a + n < 0x7ffffffff000ULL && a + n > a; }

}

bool Read(uintptr_t addr, void* out, size_t n) {
    if (!Plausible(addr, n)) return false;
    return Copy(out, (const void*)addr, n) != 0;
}

bool Write(uintptr_t addr, const void* in, size_t n) {
    if (!Plausible(addr, n)) return false;
    return Copy((void*)addr, in, n) != 0;
}

std::string Str(uintptr_t addr, size_t max) {
    uint64_t size = 0, cap = 0;
    if (!Get(addr + 0x10, size) || !Get(addr + 0x18, cap)) return {};
    if (size == 0 || size > max || cap < size || cap > 0xffffffffULL) return {};
    uintptr_t data = addr;
    if (cap >= 16 && !Get(addr, data)) return {};
    std::string s((size_t)size, '\0');
    if (!Read(data, s.data(), (size_t)size)) return {};
    return s;
}

}
