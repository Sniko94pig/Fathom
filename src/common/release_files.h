#pragma once
#include "release_sign.h"
#include <compressapi.h>
#include <msdelta.h>
#include <wininet.h>
#include <algorithm>
#include <functional>

namespace fathomsign {

using Bytes = std::vector<unsigned char>;

inline std::string PackName(const std::string& file) { return file + ".lz"; }
inline std::string PatchName(const std::string& file, const std::string& oldSha) { return file + "." + oldSha.substr(0, 12) + ".patch"; }

inline bool ReadBytes(const std::filesystem::path& file, Bytes& out) {
    std::ifstream in(file, std::ios::binary | std::ios::ate);
    if (!in) return false;
    std::streamoff size = in.tellg();
    if (size < 0) return false;
    out.resize((size_t)size);
    in.seekg(0);
    return out.empty() || (bool)in.read((char*)out.data(), size);
}

inline bool WriteBytes(const std::filesystem::path& file, const Bytes& data) {
    std::ofstream out(file, std::ios::binary | std::ios::trunc);
    out.write((const char*)data.data(), (std::streamsize)data.size());
    out.close();
    return (bool)out;
}

inline bool Matches(const Bytes& data, const Entry& e) { return data.size() == e.size && HashBytes(data.data(), data.size()) == e.sha; }

inline bool Pack(const Bytes& in, Bytes& out) {
    COMPRESSOR_HANDLE h = nullptr;
    if (!CreateCompressor(COMPRESS_ALGORITHM_LZMS, nullptr, &h)) return false;
    DWORD block = 64u << 20;
    SetCompressorInformation(h, COMPRESS_INFORMATION_CLASS_BLOCK_SIZE, &block, sizeof(block));
    SIZE_T need = 0;
    Compress(h, in.data(), in.size(), nullptr, 0, &need);
    out.resize(need);
    bool ok = need && Compress(h, in.data(), in.size(), out.data(), out.size(), &need);
    CloseCompressor(h);
    out.resize(ok ? need : 0);
    return ok;
}

inline bool Unpack(const Bytes& in, uint64_t size, Bytes& out) {
    DECOMPRESSOR_HANDLE h = nullptr;
    if (!CreateDecompressor(COMPRESS_ALGORITHM_LZMS, nullptr, &h)) return false;
    SIZE_T need = 0;
    Decompress(h, in.data(), in.size(), nullptr, 0, &need);
    bool ok = need && need == size;
    if (ok) {
        out.resize(need);
        ok = Decompress(h, in.data(), in.size(), out.data(), out.size(), &need) && need == size;
    }
    CloseDecompressor(h);
    if (!ok) out.clear();
    return ok;
}

inline DELTA_INPUT DeltaBytes(const Bytes& b) {
    DELTA_INPUT in{};
    in.lpcStart = b.data();
    in.uSize = b.size();
    in.Editable = FALSE;
    return in;
}

inline bool MakePatch(const Bytes& from, const Bytes& to, Bytes& out) {
    DELTA_INPUT none{};
    DELTA_OUTPUT made{};
    DELTA_FILE_TYPE kind = std::max(from.size(), to.size()) > (32u << 20) ? DELTA_FILE_TYPE_RAW : DELTA_FILE_TYPE_SET_EXECUTABLES;
    if (!CreateDeltaB(kind, DELTA_FLAG_IGNORE_FILE_SIZE_LIMIT, DELTA_FLAG_NONE, DeltaBytes(from), DeltaBytes(to), none, none, none, nullptr, 0, &made)) return false;
    out.assign((const unsigned char*)made.lpStart, (const unsigned char*)made.lpStart + made.uSize);
    DeltaFree(made.lpStart);
    return true;
}

inline bool UsePatch(const Bytes& from, const Bytes& patch, uint64_t size, Bytes& out) {
    DELTA_HEADER_INFO info{};
    if (!GetDeltaInfoB(DeltaBytes(patch), &info) || info.TargetSize != size) return false;
    DELTA_OUTPUT made{};
    if (!ApplyDeltaB(DELTA_FLAG_NONE, DeltaBytes(from), DeltaBytes(patch), &made)) return false;
    out.assign((const unsigned char*)made.lpStart, (const unsigned char*)made.lpStart + made.uSize);
    DeltaFree(made.lpStart);
    return true;
}

inline HINTERNET Session() {
    static HINTERNET net = [] {
        DWORD most = 8;
        InternetSetOptionW(nullptr, INTERNET_OPTION_MAX_CONNS_PER_SERVER, &most, sizeof(most));
        HINTERNET h = InternetOpenW(L"Fathom", INTERNET_OPEN_TYPE_PRECONFIG, nullptr, nullptr, 0);
        DWORD ms = 20000;
        if (h) {
            InternetSetOptionW(h, INTERNET_OPTION_CONNECT_TIMEOUT, &ms, sizeof(ms));
            InternetSetOptionW(h, INTERNET_OPTION_RECEIVE_TIMEOUT, &ms, sizeof(ms));
            DWORD tries = 1;
            InternetSetOptionW(h, INTERNET_OPTION_CONNECT_RETRIES, &tries, sizeof(tries));
        }
        return h;
    }();
    return net;
}

inline bool Download(const std::wstring& url, const wchar_t* headers, Bytes& out, uint64_t limit, const std::function<bool(uint64_t)>& got = nullptr, bool* answered = nullptr) {
    out.clear();
    HINTERNET net = Session();
    if (!net) return false;
    bool ok = false;
    HINTERNET h = InternetOpenUrlW(net, url.c_str(), headers, headers ? (DWORD)-1 : 0,
                                   INTERNET_FLAG_RELOAD | INTERNET_FLAG_NO_CACHE_WRITE | INTERNET_FLAG_SECURE | INTERNET_FLAG_NO_UI, 0);
    if (h) {
        DWORD code = 0, len = sizeof(code);
        HttpQueryInfoW(h, HTTP_QUERY_STATUS_CODE | HTTP_QUERY_FLAG_NUMBER, &code, &len, nullptr);
        if (answered) *answered = true;
        ok = code == 200;
        Bytes buf(1 << 16);
        DWORD n = 0;
        while (ok) {
            if (!InternetReadFile(h, buf.data(), (DWORD)buf.size(), &n)) ok = false;
            else if (!n) break;
            else if (out.size() + n > limit) ok = false;
            else {
                out.insert(out.end(), buf.begin(), buf.begin() + n);
                if (got && !got(out.size())) ok = false;
            }
        }
        InternetCloseHandle(h);
    }
    if (!ok || out.empty()) out.clear();
    return !out.empty();
}

inline bool DownloadAgain(const std::wstring& url, Bytes& out, uint64_t limit, const std::function<bool(uint64_t)>& got, bool& answered) {
    ULONGLONG start = GetTickCount64();
    if (Download(url, nullptr, out, limit, got, &answered)) return true;
    if (!answered && GetTickCount64() - start > 3000) return false;
    Sleep(700);
    return Download(url, nullptr, out, limit, got, &answered);
}

struct Source {
    std::string asset;
    Entry entry;
    enum Kind { Patch, Packed, Plain } kind = Plain;
};

inline std::vector<Source> Sources(const Release& r, const std::string& file, const std::string& haveSha) {
    std::vector<Source> out;
    auto add = [&](const std::string& name, Source::Kind kind) {
        auto it = r.files.find(name);
        if (it != r.files.end()) out.push_back({name, it->second, kind});
    };
    if (haveSha.size() == 64) add(PatchName(file, haveSha), Source::Patch);
    add(PackName(file), Source::Packed);
    add(file, Source::Plain);
    return out;
}

inline bool GetFile(const Release& r, const std::string& file, const std::filesystem::path& have, const std::string& haveSha, Bytes& out,
                    const std::function<bool(uint64_t, uint64_t)>& progress, bool* reached = nullptr) {
    auto want = r.files.find(file);
    if (want == r.files.end()) return false;
    const std::wstring base = L"https://github.com/Sniko94pig/Fathom/releases/download/v" + std::wstring(r.version.begin(), r.version.end()) + L"/";
    bool stopped = false, answered = false;
    for (const Source& s : Sources(r, file, haveSha)) {
        if (stopped) break;
        Bytes data, old;
        bool ok = DownloadAgain(base + std::wstring(s.asset.begin(), s.asset.end()), data, s.entry.size, [&](uint64_t n) {
            stopped = stopped || (progress && !progress(n, s.entry.size));
            return !stopped;
        }, answered);
        if (!answered) break;
        if (ok && reached) *reached = true;
        if (!ok || !Matches(data, s.entry)) continue;
        if (s.kind == Source::Plain) out = std::move(data);
        else if (s.kind == Source::Packed) ok = Unpack(data, want->second.size, out);
        else ok = ReadBytes(have, old) && UsePatch(old, data, want->second.size, out);
        if (ok && Matches(out, want->second)) return true;
    }
    out.clear();
    return false;
}

}
