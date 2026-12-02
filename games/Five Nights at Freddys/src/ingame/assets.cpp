#include "ingame/assets.h"
#include "stb_image.h"
#include <windows.h>
#include <cstring>

namespace assets {

namespace {

struct Entry {
    uint64_t at;
    int32_t handle;
    int32_t size;
    int32_t packed;
    int32_t nameChars;
};

const Entry kFace{0x8d7331d, 549, 2764832, 570823, 0};
const Entry kScream{0xa52ea56, 16, 115376, 88304, 8};
const Entry kGoldenScream{0xdc2060a, 47, 698956, 623342, 12};

const Entry& Find(Id id) {
    if (id == Id::Face) return kFace;
    if (id == Id::Scream) return kScream;
    return kGoldenScream;
}

class File {
public:
    explicit File(const std::wstring& path) {
        h = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING,
                        FILE_ATTRIBUTE_NORMAL, nullptr);
    }
    ~File() {
        if (h != INVALID_HANDLE_VALUE) CloseHandle(h);
    }
    File(const File&) = delete;
    File& operator=(const File&) = delete;
    bool Ok() const { return h != INVALID_HANDLE_VALUE; }
    bool Read(uint64_t at, void* buf, uint32_t len) const {
        LARGE_INTEGER li;
        li.QuadPart = (LONGLONG)at;
        if (!SetFilePointerEx(h, li, nullptr, FILE_BEGIN)) return false;
        uint8_t* p = (uint8_t*)buf;
        while (len) {
            DWORD got = 0;
            if (!ReadFile(h, p, len, &got, nullptr) || !got) return false;
            p += got;
            len -= got;
        }
        return true;
    }

private:
    HANDLE h = INVALID_HANDLE_VALUE;
};

int32_t I32(const uint8_t* p) {
    int32_t v;
    std::memcpy(&v, p, 4);
    return v;
}

uint16_t U16(const uint8_t* p) {
    uint16_t v;
    std::memcpy(&v, p, 2);
    return v;
}

}

bool Raw(const std::wstring& exe, Id id, std::vector<uint8_t>& out, std::string& err) {
    const Entry& e = Find(id);
    File f(exe);
    if (!f.Ok()) {
        err = "the game file could not be opened";
        return false;
    }
    uint8_t head[32] = {};
    uint64_t data = 0;
    if (id == Id::Face) {
        if (!f.Read(e.at, head, 12) || I32(head) != e.handle || I32(head + 4) != e.size || I32(head + 8) != e.packed) {
            err = "the picture is not where this game version keeps it";
            return false;
        }
        data = e.at + 12;
    } else {
        if (!f.Read(e.at, head, 32) || I32(head) != e.handle || I32(head + 12) != e.size || I32(head + 24) != e.nameChars ||
            I32(head + 28) != e.packed) {
            err = "the sound is not where this game version keeps it";
            return false;
        }
        data = e.at + 32;
    }
    std::vector<uint8_t> packed((size_t)e.packed);
    if (!f.Read(data, packed.data(), (uint32_t)packed.size())) {
        err = "the game file could not be read";
        return false;
    }
    out.assign((size_t)e.size, 0);
    int n = stbi_zlib_decode_buffer((char*)out.data(), (int)out.size(), (const char*)packed.data(), (int)packed.size());
    if (n != e.size) {
        out.clear();
        err = "the game file data could not be unpacked";
        return false;
    }
    return true;
}

bool Face(const std::wstring& exe, Picture& out, std::string& err) {
    std::vector<uint8_t> raw;
    if (!Raw(exe, Id::Face, raw, err)) return false;
    const uint8_t* h = raw.data();
    int w = U16(h + 12), ht = U16(h + 14);
    if (I32(h + 8) != w * ht * 3 || raw.size() != 32u + (size_t)w * (size_t)ht * 3u || h[16] != 4 || (h[17] & 0x10)) {
        err = "the picture has an unexpected format";
        return false;
    }
    out.w = w;
    out.h = ht;
    out.rgba.assign((size_t)w * (size_t)ht * 4u, 255);
    const uint8_t* s = h + 32;
    uint8_t* d = out.rgba.data();
    for (size_t i = 0, n = (size_t)w * (size_t)ht; i < n; ++i) {
        d[i * 4 + 0] = s[i * 3 + 2];
        d[i * 4 + 1] = s[i * 3 + 1];
        d[i * 4 + 2] = s[i * 3 + 0];
    }
    return true;
}

bool Sound(const std::wstring& exe, Id id, std::vector<uint8_t>& wav, std::string& err) {
    if (id == Id::Face) {
        err = "not a sound";
        return false;
    }
    std::vector<uint8_t> raw;
    if (!Raw(exe, id, raw, err)) return false;
    size_t skip = (size_t)Find(id).nameChars * 2;
    if (raw.size() < skip + 44 || std::memcmp(raw.data() + skip, "RIFF", 4) != 0 || std::memcmp(raw.data() + skip + 8, "WAVE", 4) != 0) {
        err = "the sound has an unexpected format";
        return false;
    }
    wav.assign(raw.begin() + (ptrdiff_t)skip, raw.end());
    return true;
}

}
