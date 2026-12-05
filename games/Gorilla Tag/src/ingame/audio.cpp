#include "ingame/audio.h"
#include <windows.h>
#include <objbase.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <wrl/client.h>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <cwctype>
#include <filesystem>
#include <fstream>
#include <memory>
#include <mutex>
#include <new>
#include <numbers>
#include <set>
#include <system_error>
#include <utility>

#pragma warning(push, 0)
#define STB_VORBIS_NO_STDIO
#define STB_VORBIS_NO_PUSHDATA_API
#define STB_VORBIS_NO_INTEGER_CONVERSION
#include "stb_vorbis.c"
#pragma warning(pop)
#undef L
#undef C
#undef R
#undef CHECK
#undef EOP
#undef DECODE
#undef DECODE_RAW
#undef DECODE_VQ

#pragma comment(lib, "mfuuid.lib")
#pragma comment(lib, "ole32.lib")

namespace gtaudio {

namespace {

using Microsoft::WRL::ComPtr;

constexpr uintmax_t kMaxBytes = 64ull * 1024 * 1024;
constexpr size_t kMaxSeconds = 60;
constexpr DWORD kStream = (DWORD)MF_SOURCE_READER_FIRST_AUDIO_STREAM;

struct Pcm {
    std::vector<float> data;
    int rate = 0;
};

struct MfApi {
    decltype(&MFStartup) startup = nullptr;
    decltype(&MFShutdown) shutdown = nullptr;
    decltype(&MFCreateMediaType) createType = nullptr;
    decltype(&MFCreateSourceResolver) createResolver = nullptr;
    decltype(&MFCreateSourceReaderFromMediaSource) createReader = nullptr;
};

std::mutex mfLock;
MfApi mfApi{};
bool mfTried = false;
std::set<std::wstring> unreadable;

const MfApi* LoadMf() {
    std::lock_guard<std::mutex> g(mfLock);
    if (!mfTried) {
        mfTried = true;
        HMODULE plat = LoadLibraryExW(L"mfplat.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
        HMODULE rw = LoadLibraryExW(L"mfreadwrite.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
        if (plat && rw) {
            mfApi.startup = (decltype(mfApi.startup))GetProcAddress(plat, "MFStartup");
            mfApi.shutdown = (decltype(mfApi.shutdown))GetProcAddress(plat, "MFShutdown");
            mfApi.createType = (decltype(mfApi.createType))GetProcAddress(plat, "MFCreateMediaType");
            mfApi.createResolver = (decltype(mfApi.createResolver))GetProcAddress(plat, "MFCreateSourceResolver");
            mfApi.createReader = (decltype(mfApi.createReader))GetProcAddress(rw, "MFCreateSourceReaderFromMediaSource");
        }
    }
    return mfApi.startup && mfApi.shutdown && mfApi.createType && mfApi.createResolver && mfApi.createReader ? &mfApi : nullptr;
}

bool Fail(std::vector<float>& mono, std::string& err, const char* why) {
    std::vector<float>().swap(mono);
    try {
        err = why;
    } catch (...) {
        err.clear();
    }
    return false;
}

size_t Cap(int rate) { return kMaxSeconds * (size_t)rate + (size_t)rate / 10 + 64; }

std::wstring Ext(const std::wstring& path) {
    std::wstring e = std::filesystem::path(path).extension().wstring();
    for (wchar_t& c : e) c = (wchar_t)std::towlower(c);
    return e;
}

bool StartsWithOgg(const std::wstring& path) {
    std::ifstream f(std::filesystem::path(path), std::ios::binary);
    char head[4] = {};
    return f.read(head, 4) && std::memcmp(head, "OggS", 4) == 0;
}

bool LoadBytes(const std::wstring& path, std::vector<unsigned char>& bytes) {
    std::ifstream f(std::filesystem::path(path), std::ios::binary | std::ios::ate);
    if (!f) return false;
    std::streamoff n = f.tellg();
    if (n <= 0 || (uintmax_t)n > kMaxBytes) return false;
    bytes.resize((size_t)n);
    f.seekg(0, std::ios::beg);
    return (bool)f.read((char*)bytes.data(), n);
}

const char* DecodeVorbis(const std::wstring& path, Pcm& out) {
    std::vector<unsigned char> bytes;
    if (!LoadBytes(path, bytes)) return "That file could not be read";
    int code = 0;
    std::unique_ptr<stb_vorbis, decltype(&stb_vorbis_close)> v(
        stb_vorbis_open_memory(bytes.data(), (int)bytes.size(), &code, nullptr), &stb_vorbis_close);
    if (!v) return "That ogg file could not be read";
    stb_vorbis_info info = stb_vorbis_get_info(v.get());
    if (info.channels <= 0 || info.sample_rate == 0 || info.sample_rate > 1000000) return "That ogg file could not be read";
    out.rate = (int)info.sample_rate;
    size_t cap = Cap(out.rate);
    while (out.data.size() < cap) {
        int channels = 0;
        float** frame = nullptr;
        int n = stb_vorbis_get_frame_float(v.get(), &channels, &frame);
        if (n <= 0 || channels <= 0 || !frame) break;
        size_t at = out.data.size();
        size_t take = std::min((size_t)n, cap - at);
        out.data.resize(at + take);
        for (size_t i = 0; i < take; ++i) {
            float s = 0.0f;
            for (int c = 0; c < channels; ++c) s += frame[c][i];
            out.data[at + i] = std::isfinite(s) ? s / (float)channels : 0.0f;
        }
    }
    return out.data.empty() ? "That ogg file has no sound in it" : nullptr;
}

bool Format(IMFSourceReader* reader, UINT32& channels, UINT32& rate) {
    ComPtr<IMFMediaType> type;
    if (FAILED(reader->GetCurrentMediaType(kStream, &type))) return false;
    GUID sub{};
    if (FAILED(type->GetGUID(MF_MT_SUBTYPE, &sub)) || sub != MFAudioFormat_Float) return false;
    channels = MFGetAttributeUINT32(type.Get(), MF_MT_AUDIO_NUM_CHANNELS, 0);
    rate = MFGetAttributeUINT32(type.Get(), MF_MT_AUDIO_SAMPLES_PER_SECOND, 0);
    UINT32 bits = MFGetAttributeUINT32(type.Get(), MF_MT_AUDIO_BITS_PER_SAMPLE, 32);
    return channels > 0 && channels <= 64 && rate > 0 && rate <= 1000000 && bits == 32;
}

std::wstring FileKey(const std::wstring& path) {
    std::error_code ec;
    uintmax_t size = std::filesystem::file_size(std::filesystem::path(path), ec);
    long long stamp = (long long)std::filesystem::last_write_time(std::filesystem::path(path), ec).time_since_epoch().count();
    return path + L"|" + std::to_wstring(size) + L"|" + std::to_wstring(stamp);
}

ComPtr<IMFMediaSource> OpenSource(const MfApi& api, const std::wstring& path) {
    ComPtr<IMFSourceResolver> resolver;
    if (FAILED(api.createResolver(&resolver))) return nullptr;
    const DWORD flags = MF_RESOLUTION_MEDIASOURCE | MF_RESOLUTION_READ;
    MF_OBJECT_TYPE type = MF_OBJECT_INVALID;
    ComPtr<IUnknown> object;
    ComPtr<IMFMediaSource> source;
    if (SUCCEEDED(resolver->CreateObjectFromURL(path.c_str(), flags, nullptr, &type, &object)) && SUCCEEDED(object.As(&source)))
        return source;
    std::wstring key = FileKey(path);
    {
        std::lock_guard<std::mutex> g(mfLock);
        if (unreadable.count(key)) return nullptr;
    }
    object.Reset();
    const DWORD sniff = flags | MF_RESOLUTION_CONTENT_DOES_NOT_HAVE_TO_MATCH_EXTENSION_OR_MIME_TYPE;
    if (SUCCEEDED(resolver->CreateObjectFromURL(path.c_str(), sniff, nullptr, &type, &object)) && SUCCEEDED(object.As(&source)))
        return source;
    std::lock_guard<std::mutex> g(mfLock);
    unreadable.insert(key);
    return nullptr;
}

const char* ReadSource(const MfApi& api, IMFMediaSource* source, Pcm& out) {
    ComPtr<IMFSourceReader> reader;
    if (FAILED(api.createReader(source, nullptr, &reader))) return "That file could not be read";
    reader->SetStreamSelection((DWORD)MF_SOURCE_READER_ALL_STREAMS, FALSE);
    if (FAILED(reader->SetStreamSelection(kStream, TRUE))) return "That file has no sound in it";
    ComPtr<IMFMediaType> want;
    if (FAILED(api.createType(&want))) return "That file could not be read";
    want->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Audio);
    want->SetGUID(MF_MT_SUBTYPE, MFAudioFormat_Float);
    UINT32 channels = 0, rate = 0;
    if (FAILED(reader->SetCurrentMediaType(kStream, nullptr, want.Get())) || !Format(reader.Get(), channels, rate))
        return "That file could not be decoded";
    out.rate = (int)rate;
    size_t cap = Cap(out.rate);
    int empty = 0;
    while (out.data.size() < cap) {
        DWORD flags = 0;
        ComPtr<IMFSample> sample;
        if (FAILED(reader->ReadSample(kStream, 0, nullptr, &flags, nullptr, &sample)) || (flags & MF_SOURCE_READERF_ERROR)) break;
        if (flags & MF_SOURCE_READERF_CURRENTMEDIATYPECHANGED) {
            UINT32 c = 0, r = 0;
            if (!Format(reader.Get(), c, r) || (r != rate && !out.data.empty())) break;
            channels = c;
            rate = r;
            out.rate = (int)rate;
            cap = Cap(out.rate);
        }
        if (flags & MF_SOURCE_READERF_ENDOFSTREAM) break;
        if (!sample) {
            if (++empty > 1000) break;
            continue;
        }
        empty = 0;
        ComPtr<IMFMediaBuffer> buffer;
        DWORD length = 0;
        if (FAILED(sample->ConvertToContiguousBuffer(&buffer)) || FAILED(buffer->GetCurrentLength(&length))) break;
        size_t at = out.data.size();
        size_t frames = std::min((size_t)length / (sizeof(float) * channels), cap - at);
        out.data.resize(at + frames);
        BYTE* bytes = nullptr;
        DWORD locked = 0;
        if (FAILED(buffer->Lock(&bytes, nullptr, &locked))) {
            out.data.resize(at);
            break;
        }
        frames = std::min(frames, (size_t)locked / (sizeof(float) * channels));
        const float* src = (const float*)bytes;
        for (size_t i = 0; i < frames; ++i) {
            float s = 0.0f;
            for (UINT32 c = 0; c < channels; ++c) s += src[i * channels + c];
            out.data[at + i] = std::isfinite(s) ? s / (float)channels : 0.0f;
        }
        buffer->Unlock();
        out.data.resize(at + frames);
    }
    return out.data.empty() ? "That file has no sound in it" : nullptr;
}

const char* ReadMf(const MfApi& api, const std::wstring& path, Pcm& out) {
    ComPtr<IMFMediaSource> source = OpenSource(api, path);
    if (!source) return "That file could not be read";
    const char* why = nullptr;
    try {
        why = ReadSource(api, source.Get(), out);
    } catch (...) {
        source->Shutdown();
        throw;
    }
    source->Shutdown();
    return why;
}

const char* DecodeMf(const std::wstring& path, Pcm& out) {
    const MfApi* api = LoadMf();
    if (!api) return "Windows media support is missing on this PC";
    HRESULT com = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    if (FAILED(com) && com != RPC_E_CHANGED_MODE) return "That file could not be read";
    const char* why = "Windows media support is missing on this PC";
    if (SUCCEEDED(api->startup(MF_VERSION, MFSTARTUP_LITE))) {
        try {
            why = ReadMf(*api, path, out);
        } catch (const std::bad_alloc&) {
            why = "That file is too big to load";
        } catch (...) {
            why = "That file could not be read";
        }
        api->shutdown();
    }
    if (SUCCEEDED(com)) CoUninitialize();
    return why;
}

void Resample(std::vector<float>& in, int from, int to, std::vector<float>& out) {
    out.clear();
    if (in.empty() || from <= 0 || to <= 0) return;
    if (from == to) {
        out.swap(in);
        return;
    }
    const int zeros = 16;
    const int steps = 512;
    const double pi = std::numbers::pi;
    std::vector<float> table((size_t)zeros * steps + 2, 0.0f);
    for (int j = 0; j < zeros * steps; ++j) {
        double u = (double)j / steps;
        double sinc = j ? std::sin(pi * u) / (pi * u) : 1.0;
        double w = u / zeros;
        double window = 0.35875 + 0.48829 * std::cos(pi * w) + 0.14128 * std::cos(2.0 * pi * w) + 0.01168 * std::cos(3.0 * pi * w);
        table[(size_t)j] = (float)(sinc * window);
    }
    double cutoff = std::min(1.0, (double)to / from) * 0.97;
    double reach = zeros / cutoff;
    double scale = cutoff * steps;
    double step = (double)from / to;
    size_t count = (size_t)(((uint64_t)in.size() * (uint64_t)to + (uint64_t)from - 1) / (uint64_t)from);
    int64_t last = (int64_t)in.size() - 1;
    out.resize(count);
    for (size_t n = 0; n < count; ++n) {
        double t = (double)n * step;
        int64_t lo = (int64_t)std::ceil(t - reach);
        int64_t hi = (int64_t)std::floor(t + reach);
        double acc = 0.0, norm = 0.0;
        for (int64_t i = lo; i <= hi; ++i) {
            double pos = std::abs(t - (double)i) * scale;
            size_t j = (size_t)pos;
            if (j >= (size_t)zeros * steps) continue;
            double w = table[j] + (table[j + 1] - table[j]) * (pos - (double)j);
            norm += w;
            if (i >= 0 && i <= last) acc += w * in[(size_t)i];
        }
        out[n] = norm > 1e-6 ? (float)(acc / norm) : 0.0f;
    }
}

}

bool Decode(const std::wstring& path, int rate, std::vector<float>& mono, std::string& err) {
    std::vector<float>().swap(mono);
    err.clear();
    try {
        if (rate < 8000 || rate > 384000) return Fail(mono, err, "That sample rate is not supported");
        std::error_code ec;
        uintmax_t size = std::filesystem::file_size(std::filesystem::path(path), ec);
        if (ec) return Fail(mono, err, "That file could not be read");
        if (!size) return Fail(mono, err, "That file is empty");
        if (size > kMaxBytes) return Fail(mono, err, "That file is bigger than 64 MB");
        std::wstring ext = Ext(path);
        Pcm pcm;
        const char* why = nullptr;
        if (ext == L".ogg" || StartsWithOgg(path)) {
            why = DecodeVorbis(path, pcm);
            if (why) {
                Pcm other;
                if (!DecodeMf(path, other)) {
                    pcm = std::move(other);
                    why = nullptr;
                }
            }
        } else {
            why = DecodeMf(path, pcm);
            if (why && ext != L".wav" && ext != L".mp3") why = "Only wav, mp3 and ogg files work";
        }
        if (why) return Fail(mono, err, why);
        Resample(pcm.data, pcm.rate, rate, mono);
        size_t cap = kMaxSeconds * (size_t)rate;
        if (mono.size() > cap) {
            mono.resize(cap);
            size_t fade = std::min(cap, (size_t)rate / 50);
            for (size_t i = 0; i < fade; ++i) mono[cap - 1 - i] *= (float)i / (float)fade;
        }
        for (float& s : mono) s = std::isfinite(s) ? std::clamp(s, -1.0f, 1.0f) : 0.0f;
        if (mono.empty()) return Fail(mono, err, "That file has no sound in it");
        return true;
    } catch (const std::bad_alloc&) {
        return Fail(mono, err, "That file is too big to load");
    } catch (...) {
        return Fail(mono, err, "That file could not be read");
    }
}

}
