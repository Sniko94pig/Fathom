#pragma once
#include <cstdint>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace cpmap {

struct Resource {
    std::vector<uint8_t> main;
    std::vector<std::vector<uint8_t>> buffers;
};

class Archives {
public:
    bool Open(const std::wstring& contentDir, const std::vector<std::wstring>& names, std::string& why);
    bool Read(std::string_view path, Resource& out);
    bool Read(uint64_t hash, Resource& out);
    bool ReadMain(uint64_t hash, std::vector<uint8_t>& out);
    bool Has(std::string_view path) const;
    static uint64_t Hash(std::string_view path);
    size_t Count() const { return files.size(); }

private:
    struct Segment {
        uint64_t offset;
        uint32_t zsize;
        uint32_t size;
    };
    struct Entry {
        uint32_t archive;
        uint32_t first;
        uint32_t last;
    };
    std::vector<std::wstring> paths;
    std::vector<std::vector<Segment>> segments;
    std::unordered_map<uint64_t, Entry> files;
};

bool Decompress(const uint8_t* src, size_t srcSize, uint8_t* dst, size_t dstSize);

}
