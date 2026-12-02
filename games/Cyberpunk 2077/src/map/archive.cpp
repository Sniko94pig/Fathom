#include "map/archive.h"
#include <windows.h>
#include <algorithm>
#include <cstring>
#include <mutex>
#include <vector>

namespace cpmap {

namespace {

using OodleFn = int64_t (*)(const void*, int64_t, void*, int64_t, int, int, int, void*, int64_t, void*, void*, void*, int64_t, int);
using OodleSizeFn = int64_t (*)(int, int64_t);
OodleFn oodle = nullptr;
int64_t decoderSize = 0;
std::once_flag oodleOnce;

void LoadOodle() {
    HMODULE m = GetModuleHandleW(L"oo2ext_7_win64.dll");
    if (!m) {
        wchar_t path[MAX_PATH * 2] = {};
        GetModuleFileNameW(nullptr, path, MAX_PATH * 2);
        std::wstring p(path);
        p = p.substr(0, p.find_last_of(L"\\/")) + L"\\oo2ext_7_win64.dll";
        m = LoadLibraryW(p.c_str());
    }
    if (!m) return;
    auto need = (OodleSizeFn)GetProcAddress(m, "OodleLZDecoder_MemorySizeNeeded");
    decoderSize = need ? need(-1, -1) : 0;
    if (decoderSize <= 0 || decoderSize > (64ll << 20)) decoderSize = 8ll << 20;
    oodle = (OodleFn)GetProcAddress(m, "OodleLZ_Decompress");
}

bool ReadAt(HANDLE f, uint64_t offset, void* dst, uint32_t size) {
    LARGE_INTEGER li;
    li.QuadPart = (LONGLONG)offset;
    if (!SetFilePointerEx(f, li, nullptr, FILE_BEGIN)) return false;
    uint8_t* p = (uint8_t*)dst;
    while (size > 0) {
        DWORD got = 0;
        if (!ReadFile(f, p, size, &got, nullptr) || got == 0) return false;
        p += got;
        size -= got;
    }
    return true;
}

}

bool Decompress(const uint8_t* src, size_t srcSize, uint8_t* dst, size_t dstSize) {
    if (srcSize == dstSize) {
        std::memcpy(dst, src, dstSize);
        return true;
    }
    std::call_once(oodleOnce, LoadOodle);
    if (!oodle) return false;
    const uint8_t* body = src;
    size_t bodySize = srcSize;
    if (srcSize >= 8 && std::memcmp(src, "KARK", 4) == 0) {
        uint32_t real = 0;
        std::memcpy(&real, src + 4, 4);
        if (real != dstSize) return false;
        body = src + 8;
        bodySize = srcSize - 8;
    }
    thread_local std::vector<uint8_t> scratch;
    if ((int64_t)scratch.size() < decoderSize) scratch.assign((size_t)decoderSize, 0);
    int64_t n = oodle(body, (int64_t)bodySize, dst, (int64_t)dstSize, 1, 0, 0, nullptr, 0, nullptr, nullptr, scratch.data(), (int64_t)scratch.size(), 3);
    return n == (int64_t)dstSize;
}

uint64_t Archives::Hash(std::string_view path) {
    uint64_t h = 0xCBF29CE484222325ull;
    for (char c : path) {
        char k = c == '/' ? '\\' : (char)std::tolower((unsigned char)c);
        h ^= (uint8_t)k;
        h *= 0x100000001B3ull;
    }
    return h;
}

bool Archives::Open(const std::wstring& dir, const std::vector<std::wstring>& names, std::string& why) {
    for (const std::wstring& name : names) {
        std::wstring path = dir + L"\\" + name;
        HANDLE f = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr);
        if (f == INVALID_HANDLE_VALUE) continue;
        uint8_t hdr[0x28] = {};
        bool ok = ReadAt(f, 0, hdr, sizeof(hdr)) && std::memcmp(hdr, "RDAR", 4) == 0;
        uint64_t ipos = 0;
        uint32_t isz = 0;
        if (ok) {
            std::memcpy(&ipos, hdr + 8, 8);
            std::memcpy(&isz, hdr + 16, 4);
            ok = isz >= 28 && isz < (256u << 20);
        }
        std::vector<uint8_t> idx;
        if (ok) {
            idx.resize(isz);
            ok = ReadAt(f, ipos, idx.data(), isz);
        }
        CloseHandle(f);
        if (!ok) continue;
        uint32_t nfiles = 0, nsegs = 0;
        std::memcpy(&nfiles, idx.data() + 16, 4);
        std::memcpy(&nsegs, idx.data() + 20, 4);
        size_t need = 28 + (size_t)nfiles * 56 + (size_t)nsegs * 16;
        if (need > idx.size()) continue;
        uint32_t a = (uint32_t)paths.size();
        paths.push_back(path);
        std::vector<Segment> segs(nsegs);
        const uint8_t* fp = idx.data() + 28;
        const uint8_t* sp = fp + (size_t)nfiles * 56;
        for (uint32_t i = 0; i < nsegs; ++i) {
            std::memcpy(&segs[i].offset, sp + (size_t)i * 16, 8);
            std::memcpy(&segs[i].zsize, sp + (size_t)i * 16 + 8, 4);
            std::memcpy(&segs[i].size, sp + (size_t)i * 16 + 12, 4);
        }
        for (uint32_t i = 0; i < nfiles; ++i) {
            const uint8_t* e = fp + (size_t)i * 56;
            uint64_t h = 0;
            uint32_t s0 = 0, s1 = 0;
            std::memcpy(&h, e, 8);
            std::memcpy(&s0, e + 20, 4);
            std::memcpy(&s1, e + 24, 4);
            if (s1 <= s0 || s1 > nsegs) continue;
            files[h] = {a, s0, s1};
        }
        segments.push_back(std::move(segs));
    }
    if (files.empty()) {
        why = "the game's archive files could not be read";
        return false;
    }
    return true;
}

bool Archives::Has(std::string_view path) const { return files.count(Hash(path)) != 0; }

bool Archives::Read(std::string_view path, Resource& out) { return Read(Hash(path), out); }

bool Archives::ReadMain(uint64_t hash, std::vector<uint8_t>& out) {
    auto it = files.find(hash);
    if (it == files.end()) return false;
    const Entry& e = it->second;
    const Segment& s = segments[e.archive][e.first];
    if (s.size > (512u << 20) || s.zsize > (512u << 20)) return false;
    HANDLE f = CreateFileW(paths[e.archive].c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr);
    if (f == INVALID_HANDLE_VALUE) return false;
    std::vector<uint8_t> packed(s.zsize);
    bool ok = ReadAt(f, s.offset, packed.data(), s.zsize);
    CloseHandle(f);
    if (!ok) return false;
    out.resize(s.size);
    return Decompress(packed.data(), packed.size(), out.data(), out.size());
}

bool Archives::Read(uint64_t hash, Resource& out) {
    auto it = files.find(hash);
    if (it == files.end()) return false;
    const Entry& e = it->second;
    HANDLE f = CreateFileW(paths[e.archive].c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr);
    if (f == INVALID_HANDLE_VALUE) return false;
    out.main.clear();
    out.buffers.clear();
    bool ok = true;
    std::vector<uint8_t> packed;
    for (uint32_t i = e.first; i < e.last && ok; ++i) {
        const Segment& s = segments[e.archive][i];
        if (s.size > (512u << 20) || s.zsize > (512u << 20)) {
            ok = false;
            break;
        }
        packed.resize(s.zsize);
        if (!ReadAt(f, s.offset, packed.data(), s.zsize)) {
            ok = false;
            break;
        }
        std::vector<uint8_t> raw(s.size);
        if (!Decompress(packed.data(), packed.size(), raw.data(), raw.size())) {
            ok = false;
            break;
        }
        if (i == e.first) out.main = std::move(raw);
        else out.buffers.push_back(std::move(raw));
    }
    CloseHandle(f);
    return ok;
}

}
