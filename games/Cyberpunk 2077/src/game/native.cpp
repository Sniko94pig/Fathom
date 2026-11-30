#include "game/native.h"
#include "game/hooks.h"
#include "ingame/log.h"
#include "MinHook.h"
#include <windows.h>

namespace native {

namespace {

constexpr uint32_t kMemberHandlers = 0x5A7D28A9;
constexpr uint32_t kStaticHandlers = 0x39532858;

using Opcode = void (*)(void*, void*, void*, void*);

uint32_t RegIndexGuarded(void* func, bool& ok) {
    __try {
        auto fn = (uint32_t(*)(void*))((*(void***)func)[3]);
        ok = true;
        return fn(func);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        ok = false;
        return 0;
    }
}

bool RunOpcode(Opcode fn, void* ctx, void* frame, void* out) {
    __try {
        fn(ctx, frame, out, nullptr);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

}

void* Context(void* frame) { return frame ? *(void**)((uint8_t*)frame + 0x40) : nullptr; }

Snapshot Save(void* frame) {
    Snapshot s;
    uint8_t* f = (uint8_t*)frame;
    s.code = *(uint8_t**)f;
    s.data = *(void**)(f + 0x30);
    s.dataType = *(void**)(f + 0x38);
    s.paramFlags = *(uint16_t*)(f + 0x60);
    s.currentParam = *(f + 0x62);
    s.direct = *(f + 0x63);
    return s;
}

void Load(void* frame, const Snapshot& s) {
    uint8_t* f = (uint8_t*)frame;
    *(uint8_t**)f = s.code;
    *(void**)(f + 0x30) = s.data;
    *(void**)(f + 0x38) = s.dataType;
    *(uint16_t*)(f + 0x60) = s.paramFlags;
    *(f + 0x62) = s.currentParam;
    *(f + 0x63) = s.direct;
}

bool Read(void* func, void* frame, std::vector<red::Value>& out) {
    auto* ops = (Opcode*)red::Address(kStaticHandlers);
    if (!ops || !frame || !func) return false;
    int n = red::ParamCount(func);
    uint8_t* f = (uint8_t*)frame;
    for (int i = 0; i < n; ++i) {
        void* type = red::ParamType(func, i);
        red::Value v(type);
        if (!v.data()) return false;
        *(void**)(f + 0x30) = nullptr;
        *(void**)(f + 0x38) = nullptr;
        *(f + 0x62) = (uint8_t)(*(f + 0x62) + 1);
        uint8_t*& code = *(uint8_t**)f;
        uint8_t op = *code;
        ++code;
        if (!ops[op] || !RunOpcode(ops[op], Context(frame), frame, v.data())) return false;
        out.push_back(std::move(v));
    }
    return true;
}

void SkipEnd(void* frame) {
    uint8_t*& code = *(uint8_t**)frame;
    ++code;
}

bool Prepare(Hook& h, void* func, void* detour) {
    if (h.created) return true;
    if (!func) {
        LOG("native hook %s: function not found", h.name);
        return false;
    }
    bool ok = false;
    uint32_t idx = RegIndexGuarded(func, ok);
    if (!ok || idx > 0x200000) {
        LOG("native hook %s: bad index", h.name);
        return false;
    }
    bool isStatic = red::IsStatic(func);
    void** table = (void**)red::Address(isStatic ? kStaticHandlers : kMemberHandlers);
    if (!table || !red::Readable(table + idx, sizeof(void*))) {
        LOG("native hook %s: handler table missing", h.name);
        return false;
    }
    void* target = table[idx];
    if (!target) {
        LOG("native hook %s: no handler", h.name);
        return false;
    }
    h.func = func;
    h.target = target;
    if (!hooks::Create(target, detour, (void**)&h.original, h.name)) return false;
    h.created = true;
    LOG("native hook %s ready (%s #%u at %p)", h.name, isStatic ? "static" : "member", idx, target);
    return true;
}

void Enable(Hook& h, bool on) {
    if (!h.created || h.enabled == on) return;
    bool ok = on ? hooks::Enable(h.target) : hooks::Disable(h.target);
    if (ok) h.enabled = on;
    else LOG("native hook %s could not be %s", h.name, on ? "enabled" : "disabled");
}

}
