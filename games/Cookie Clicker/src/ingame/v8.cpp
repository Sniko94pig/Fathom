#include "ingame/v8.h"
#include <windows.h>
#include <atomic>
#include <cstring>

namespace jsv8 {

namespace {

using GetCurrentFn = void* (*)();
using GetContextFn = void** (*)(void*, void**);
using ScopeCtorFn = void* (*)(void*, void*);
using DtorFn = void (*)(void*);
using HasCaughtFn = bool (*)(void*);
using ExceptionFn = void** (*)(void*, void**);
using NewUtf8Fn = void** (*)(void**, void*, const char*, int, int);
using CompileFn = void** (*)(void**, void*, void*, void*);
using RunFn = void** (*)(void*, void**, void*);
using Utf8CtorFn = void* (*)(void*, void*, void*);

struct Api {
    GetCurrentFn getCurrent;
    GetContextFn getContext;
    ScopeCtorFn handleScope;
    DtorFn handleScopeEnd;
    ScopeCtorFn tryCatch;
    DtorFn tryCatchEnd;
    HasCaughtFn hasCaught;
    ExceptionFn exception;
    NewUtf8Fn newUtf8;
    CompileFn compile;
    RunFn run;
    Utf8CtorFn utf8;
    DtorFn utf8End;
};

Api api{};
std::atomic<bool> loaded{false};

struct Export {
    void** slot;
    const char* name;
};

using Sink = void (*)(void* ctx, const char* s, int n);

int Copy(void* iso, void* value, Sink sink, void* ctx) {
    alignas(16) unsigned char buf[64] = {};
    api.utf8(buf, iso, value);
    const char* s = *(const char**)buf;
    int n = *(int*)(buf + 8);
    if (s && n > 0) sink(ctx, s, n);
    api.utf8End(buf);
    return s ? 1 : 0;
}

int Inner(const char* code, int len, Sink sink, void* ctx, volatile int* stage) {
    void* iso = api.getCurrent();
    if (!iso) return (int)Result::NoIsolate;
    alignas(16) unsigned char hs[128] = {};
    api.handleScope(hs, iso);
    void* context = nullptr;
    api.getContext(iso, &context);
    if (!context) {
        api.handleScopeEnd(hs);
        return (int)Result::NoContext;
    }
    alignas(16) unsigned char tc[256] = {};
    api.tryCatch(tc, iso);
    *stage = 1;
    void* src = nullptr;
    api.newUtf8(&src, iso, code, 0, len);
    void* script = nullptr;
    if (src) api.compile(&script, context, src, nullptr);
    void* value = nullptr;
    if (script) api.run(script, &value, context);
    int result = (int)Result::Ok;
    if (api.hasCaught(tc)) {
        result = (int)Result::Threw;
        void* ex = nullptr;
        api.exception(tc, &ex);
        if (ex) Copy(iso, ex, sink, ctx);
    } else if (value) {
        Copy(iso, value, sink, ctx);
    } else {
        result = (int)Result::Threw;
    }
    api.tryCatchEnd(tc);
    *stage = 0;
    api.handleScopeEnd(hs);
    return result;
}

int Guarded(const char* code, int len, Sink sink, void* ctx) {
    volatile int stage = 0;
    __try {
        return Inner(code, len, sink, ctx, &stage);
    } __except (stage == 0 ? EXCEPTION_EXECUTE_HANDLER : EXCEPTION_CONTINUE_SEARCH) {
        return (int)Result::Crashed;
    }
}

void Append(void* ctx, const char* s, int n) {
    try {
        ((std::string*)ctx)->append(s, (size_t)n);
    } catch (...) {
    }
}

}

bool Load(std::string& missing) {
    HMODULE m = GetModuleHandleW(nullptr);
    Export list[] = {
        {(void**)&api.getCurrent, "?GetCurrent@Isolate@v8@@SAPEAV12@XZ"},
        {(void**)&api.getContext, "?GetCurrentContext@Isolate@v8@@QEAA?AV?$Local@VContext@v8@@@2@XZ"},
        {(void**)&api.handleScope, "??0HandleScope@v8@@QEAA@PEAVIsolate@1@@Z"},
        {(void**)&api.handleScopeEnd, "??1HandleScope@v8@@QEAA@XZ"},
        {(void**)&api.tryCatch, "??0TryCatch@v8@@QEAA@PEAVIsolate@1@@Z"},
        {(void**)&api.tryCatchEnd, "??1TryCatch@v8@@QEAA@XZ"},
        {(void**)&api.hasCaught, "?HasCaught@TryCatch@v8@@QEBA_NXZ"},
        {(void**)&api.exception, "?Exception@TryCatch@v8@@QEBA?AV?$Local@VValue@v8@@@2@XZ"},
        {(void**)&api.newUtf8, "?NewFromUtf8@String@v8@@SA?AV?$MaybeLocal@VString@v8@@@2@PEAVIsolate@2@PEBDW4NewStringType@2@H@Z"},
        {(void**)&api.compile,
         "?Compile@Script@v8@@SA?AV?$MaybeLocal@VScript@v8@@@2@V?$Local@VContext@v8@@@2@V?$Local@VString@v8@@@2@PEAVScriptOrigin@2@@Z"},
        {(void**)&api.run, "?Run@Script@v8@@QEAA?AV?$MaybeLocal@VValue@v8@@@2@V?$Local@VContext@v8@@@2@@Z"},
        {(void**)&api.utf8, "??0Utf8Value@String@v8@@QEAA@PEAVIsolate@2@V?$Local@VValue@v8@@@2@@Z"},
        {(void**)&api.utf8End, "??1Utf8Value@String@v8@@QEAA@XZ"},
    };
    missing.clear();
    for (Export& e : list) {
        *e.slot = m ? (void*)GetProcAddress(m, e.name) : nullptr;
        if (!*e.slot) {
            if (!missing.empty()) missing += ", ";
            missing += e.name;
        }
    }
    loaded = missing.empty();
    return loaded;
}

bool Loaded() { return loaded.load(); }

Result Eval(const std::string& code, std::string& out) {
    out.clear();
    if (!loaded) return Result::NotLoaded;
    if (code.size() > 0x3FFFFFFF) return Result::Threw;
    return (Result)Guarded(code.data(), (int)code.size(), &Append, &out);
}

const char* Name(Result r) {
    switch (r) {
    case Result::Ok:
        return "ok";
    case Result::Threw:
        return "script error";
    case Result::NoIsolate:
        return "no JavaScript engine on this thread";
    case Result::NoContext:
        return "no JavaScript context on this thread";
    case Result::Crashed:
        return "the JavaScript engine call failed";
    case Result::NotLoaded:
        return "JavaScript engine functions not found";
    }
    return "unknown";
}

}
