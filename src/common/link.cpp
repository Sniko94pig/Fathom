#include "common/link.h"
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <tlhelp32.h>
#include <algorithm>
#include <vector>
#include <cstddef>
#include <cstring>
#include <cwchar>

namespace flink {

namespace {

const uint32_t kMagic = 0x4B4E4C46;
const uint32_t kVersion = 1;
const uint32_t kStateMax = 256 * 1024;
const uint32_t kCmdMax = 32 * 1024;
const uint32_t kEventMax = 16 * 1024;

struct Shared {
    uint32_t magic;
    uint32_t version;
    uint32_t gamePid;
    uint32_t appPid;
    uint64_t gameBeat;
    uint64_t appBeat;
    uint32_t stateSeq;
    uint32_t stateLen;
    uint32_t cmdLen;
    uint32_t eventLen;
    char state[kStateMax];
    char cmd[kCmdMax];
    char events[kEventMax];
};

const uint32_t kBlobMagic = 0x424B4C46;

struct BlobHead {
    uint32_t magic;
    uint32_t size;
    uint32_t w;
    uint32_t h;
};

std::wstring MapName(unsigned long pid) { return L"Local\\FathomLink-" + std::to_wstring(pid); }
std::wstring BlobName(unsigned long pid, char kind, uint32_t gen) {
    wchar_t k[2] = {(wchar_t)(unsigned char)kind, 0};
    return L"Local\\FathomBlob-" + std::to_wstring(pid) + L"-" + k + L"-" + std::to_wstring(gen);
}
std::wstring LockName(unsigned long pid) { return L"Local\\FathomLinkLock-" + std::to_wstring(pid); }

bool Acquire(void* lock, DWORD wait) {
    DWORD r = WaitForSingleObject((HANDLE)lock, wait);
    return r == WAIT_OBJECT_0 || r == WAIT_ABANDONED;
}

void Release(void* lock) { ReleaseMutex((HANDLE)lock); }

void Append(char* buf, uint32_t cap, uint32_t& len, std::deque<std::string>& lines) {
    uint32_t used = len;
    if (used > cap) used = 0;
    while (!lines.empty()) {
        const std::string& s = lines.front();
        if (s.empty() || s.size() + 1 > cap) {
            lines.pop_front();
            continue;
        }
        if (used + s.size() + 1 > cap) break;
        std::memcpy(buf + used, s.data(), s.size());
        used += (uint32_t)s.size();
        buf[used++] = '\n';
        lines.pop_front();
    }
    len = used;
}

}

uint64_t Now() { return GetTickCount64(); }

bool AppRunning() {
    HANDLE h = OpenMutexW(SYNCHRONIZE, FALSE, L"FathomLauncherSingleInstance");
    if (!h) return false;
    CloseHandle(h);
    return true;
}

bool InsideDll() {
    HMODULE self = nullptr;
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCWSTR)&InsideDll, &self);
    return self && self != GetModuleHandleW(nullptr);
}

unsigned long FindProcess(const wchar_t* exe) {
    if (!exe || !*exe) return 0;
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return 0;
    std::vector<std::pair<DWORD, DWORD>> found;
    PROCESSENTRY32W pe{sizeof(pe)};
    for (BOOL ok = Process32FirstW(snap, &pe); ok; ok = Process32NextW(snap, &pe))
        if (_wcsicmp(pe.szExeFile, exe) == 0) found.push_back({pe.th32ProcessID, pe.th32ParentProcessID});
    CloseHandle(snap);
    for (const auto& [pid, parent] : found)
        if (std::none_of(found.begin(), found.end(), [parent](const auto& f) { return f.first == parent; })) return pid;
    return found.empty() ? 0 : found.front().first;
}

void* MakeBlob(char kind, uint32_t gen, const void* data, size_t size, uint32_t w, uint32_t h) {
    if (size > 0x7FFFFFF0u - sizeof(BlobHead) || (size && !data)) return nullptr;
    uint64_t total = (uint64_t)sizeof(BlobHead) + size;
    HANDLE map = CreateFileMappingW(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, (DWORD)(total >> 32), (DWORD)total,
                                    BlobName(GetCurrentProcessId(), kind, gen).c_str());
    if (!map) return nullptr;
    if (GetLastError() == ERROR_ALREADY_EXISTS) {
        CloseHandle(map);
        return nullptr;
    }
    void* view = MapViewOfFile(map, FILE_MAP_ALL_ACCESS, 0, 0, (SIZE_T)total);
    if (!view) {
        CloseHandle(map);
        return nullptr;
    }
    BlobHead* head = (BlobHead*)view;
    if (size) std::memcpy(head + 1, data, size);
    head->size = (uint32_t)size;
    head->w = w;
    head->h = h;
    MemoryBarrier();
    head->magic = kBlobMagic;
    UnmapViewOfFile(view);
    return map;
}

void FreeBlob(void* blob) {
    if (blob) CloseHandle((HANDLE)blob);
}

bool ReadBlob(unsigned long pid, char kind, uint32_t gen, std::vector<uint8_t>& out, uint32_t& w, uint32_t& h, size_t maxSize) {
    out.clear();
    w = h = 0;
    if (!pid) return false;
    HANDLE map = OpenFileMappingW(FILE_MAP_READ, FALSE, BlobName(pid, kind, gen).c_str());
    if (!map) return false;
    const uint8_t* view = (const uint8_t*)MapViewOfFile(map, FILE_MAP_READ, 0, 0, 0);
    bool ok = false;
    if (view) {
        MEMORY_BASIC_INFORMATION mbi{};
        size_t room = VirtualQuery(view, &mbi, sizeof(mbi)) ? (size_t)mbi.RegionSize : 0;
        BlobHead head{};
        if (room >= sizeof(BlobHead)) std::memcpy(&head, view, sizeof(head));
        if (head.magic == kBlobMagic && head.size <= room - sizeof(BlobHead) && head.size <= maxSize) {
            try {
                out.assign(view + sizeof(BlobHead), view + sizeof(BlobHead) + head.size);
                w = head.w;
                h = head.h;
                ok = true;
            } catch (...) {
                out.clear();
            }
        }
        UnmapViewOfFile(view);
    }
    CloseHandle(map);
    return ok;
}

bool Blobs::Put(char kind, uint32_t gen, const void* data, size_t size, uint32_t w, uint32_t h) {
    void* blob = MakeBlob(kind, gen, data, size, w, h);
    if (!blob) return false;
    Keep(kind, gen, blob);
    return true;
}

void Blobs::Keep(char kind, uint32_t gen, void* blob) {
    if (!blob) return;
    int same = 0;
    for (const Held& x : held) same += x.kind == kind ? 1 : 0;
    while (same >= 2) {
        auto old = std::find_if(held.begin(), held.end(), [&](const Held& x) { return x.kind == kind; });
        FreeBlob(old->blob);
        held.erase(old);
        --same;
    }
    held.push_back({kind, gen, blob});
}

void Blobs::Drop(char kind) {
    for (auto it = held.begin(); it != held.end();) {
        if (it->kind != kind) {
            ++it;
            continue;
        }
        FreeBlob(it->blob);
        it = held.erase(it);
    }
}

void Blobs::Clear() {
    for (const Held& x : held) FreeBlob(x.blob);
    held.clear();
}

Host::~Host() { Close(); }

void Host::Close() {
    if (view && lock && Acquire(lock, 20)) {
        ((Shared*)view)->magic = 0;
        Release(lock);
    }
    if (view) UnmapViewOfFile(view);
    if (map) CloseHandle((HANDLE)map);
    if (lock) CloseHandle((HANDLE)lock);
    view = map = lock = nullptr;
    appBeat = 0;
}

bool Host::Start() {
    Close();
    DWORD pid = GetCurrentProcessId();
    lock = CreateMutexW(nullptr, FALSE, LockName(pid).c_str());
    if (!lock) return false;
    map = CreateFileMappingW(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, (DWORD)sizeof(Shared), MapName(pid).c_str());
    if (!map) {
        Close();
        return false;
    }
    view = MapViewOfFile((HANDLE)map, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(Shared));
    if (!view) {
        Close();
        return false;
    }
    if (!Acquire(lock, 50)) {
        Close();
        return false;
    }
    Shared* s = (Shared*)view;
    uint32_t seq = s->magic == kMagic ? s->stateSeq + 1 : (uint32_t)Now();
    std::memset(s, 0, offsetof(Shared, state));
    s->stateSeq = seq;
    s->gamePid = pid;
    s->gameBeat = Now();
    s->version = kVersion;
    s->magic = kMagic;
    Release(lock);
    return true;
}

bool Host::Swap(std::string& commands, const std::string* state, bool& sent, std::deque<std::string>& events) {
    commands.clear();
    sent = false;
    if (!view || !Acquire(lock, 0)) return false;
    Shared* s = (Shared*)view;
    s->gameBeat = Now();
    appBeat = s->appBeat;
    uint32_t n = s->cmdLen;
    n = std::min(n, kCmdMax);
    if (n) commands.assign(s->cmd, n);
    s->cmdLen = 0;
    if (state && state->size() <= kStateMax) {
        std::memcpy(s->state, state->data(), state->size());
        s->stateLen = (uint32_t)state->size();
        ++s->stateSeq;
        sent = true;
    }
    Append(s->events, kEventMax, s->eventLen, events);
    Release(lock);
    return true;
}

Client::~Client() { Close(); }

void Client::Close() {
    if (view) UnmapViewOfFile(view);
    if (map) CloseHandle((HANDLE)map);
    if (lock) CloseHandle((HANDLE)lock);
    view = map = lock = nullptr;
    pid = 0;
    seen = 0;
}

bool Client::Connect(unsigned long id) {
    Close();
    if (!id) return false;
    lock = OpenMutexW(SYNCHRONIZE | MUTEX_MODIFY_STATE, FALSE, LockName(id).c_str());
    map = lock ? OpenFileMappingW(FILE_MAP_ALL_ACCESS, FALSE, MapName(id).c_str()) : nullptr;
    view = map ? MapViewOfFile((HANDLE)map, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(Shared)) : nullptr;
    if (!view) {
        Close();
        return false;
    }
    bool ok = false;
    if (Acquire(lock, 20)) {
        Shared* s = (Shared*)view;
        ok = s->magic == kMagic && s->version == kVersion && s->gamePid == id;
        if (ok) s->eventLen = s->cmdLen = 0;
        Release(lock);
    }
    if (!ok) {
        Close();
        return false;
    }
    pid = id;
    return true;
}

int Client::Swap(std::deque<std::string>& outbox, std::string& state, bool& fresh, std::vector<std::string>& events, uint64_t& beat) {
    fresh = false;
    if (!view) return -1;
    if (!Acquire(lock, 2)) return 0;
    Shared* s = (Shared*)view;
    if (s->magic != kMagic || s->version != kVersion || s->gamePid != pid) {
        Release(lock);
        return -1;
    }
    s->appPid = GetCurrentProcessId();
    s->appBeat = Now();
    beat = s->gameBeat;
    if (s->stateSeq != seen) {
        seen = s->stateSeq;
        uint32_t n = s->stateLen;
        n = std::min(n, kStateMax);
        state.assign(s->state, n);
        fresh = true;
    }
    uint32_t en = s->eventLen;
    en = std::min(en, kEventMax);
    size_t at = 0;
    while (at < en) {
        const char* nl = (const char*)std::memchr(s->events + at, '\n', en - at);
        size_t end = nl ? (size_t)(nl - s->events) : en;
        if (end > at) events.emplace_back(s->events + at, end - at);
        at = end + 1;
    }
    s->eventLen = 0;
    Append(s->cmd, kCmdMax, s->cmdLen, outbox);
    Release(lock);
    return 1;
}

}
