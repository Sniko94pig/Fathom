#pragma once
#include <windows.h>
#include <functional>
#include <new>
#include <utility>

namespace gtwork {

namespace detail {

struct Job {
    HMODULE module = nullptr;
    std::function<void()> fn;
};

inline DWORD WINAPI Thunk(void* p) {
    Job* job = static_cast<Job*>(p);
    HMODULE module = job->module;
    try {
        job->fn();
    } catch (...) {
    }
    delete job;
    FreeLibraryAndExitThread(module, 0);
}

}

inline bool Run(std::function<void()> fn) {
    HMODULE module = nullptr;
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS, reinterpret_cast<LPCWSTR>(&detail::Thunk), &module)) return false;
    detail::Job* job = new (std::nothrow) detail::Job{module, std::move(fn)};
    if (!job) {
        FreeLibrary(module);
        return false;
    }
    HANDLE t = CreateThread(nullptr, 0, detail::Thunk, job, 0, nullptr);
    if (!t) {
        delete job;
        FreeLibrary(module);
        return false;
    }
    CloseHandle(t);
    return true;
}

}
