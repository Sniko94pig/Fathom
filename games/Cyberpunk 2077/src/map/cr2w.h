#pragma once
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace cpmap {

struct Node {
    enum class T { Null, Int, Float, Str, List, Map, Handle, Ref, Buffer, Bytes };
    T t = T::Null;
    int64_t i = 0;
    double f = 0;
    std::string s;
    std::vector<Node> list;
    std::vector<std::pair<std::string, Node>> map;
    std::vector<uint8_t> bytes;

    const Node* Get(const char* key) const;
    const Node& operator[](const char* key) const;
    double Num(double def = 0) const;
    double Num(const char* key, double def = 0) const;
    int64_t Int(const char* key, int64_t def = 0) const;
    std::string Str(const char* key) const;
    bool Is(T k) const { return t == k; }
};

enum class TypeKind { Unknown, Enum, Struct, BitField };
using Classifier = std::function<TypeKind(const std::string&)>;
void SetClassifier(Classifier c);

class CR2W {
public:
    bool Parse(const uint8_t* data, size_t size);
    size_t ChunkCount() const { return chunks.size(); }
    const std::string& ChunkClass(size_t i) const { return chunks[i].cls; }
    const Node& Chunk(size_t i);
    std::pair<size_t, size_t> ChunkTail(size_t i);
    const std::string& Import(size_t i) const { return imports[i]; }
    size_t ImportCount() const { return imports.size(); }
    const std::string& NameAt(size_t i) const;
    size_t NameCount() const { return names.size(); }
    bool ReadValue(const std::string& type, size_t& o, size_t end, Node& out, int depth = 0);
    const uint8_t* Data() const { return data; }

private:
    struct ChunkInfo {
        std::string cls;
        uint32_t offset = 0, size = 0;
        bool parsed = false;
        Node node;
        size_t tail0 = 0, tail1 = 0;
    };
    const uint8_t* data = nullptr;
    size_t size = 0;
    std::vector<std::string> names;
    std::vector<std::string> imports;
    std::vector<ChunkInfo> chunks;
    bool ReadProps(size_t& o, size_t end, Node& out, int depth);
    std::string CStr(size_t off) const;
    std::vector<char> strings;
};

class Package {
public:
    bool Parse(const uint8_t* data, size_t size);
    size_t ChunkCount() const { return chunks.size(); }
    const std::string& ChunkClass(size_t i) const { return chunks[i].first; }
    const Node& Chunk(size_t i);

private:
    const uint8_t* data = nullptr;
    size_t size = 0;
    int version = 4;
    std::vector<std::string> refs;
    std::vector<std::string> names;
    std::vector<std::pair<std::string, size_t>> chunks;
    std::vector<std::unique_ptr<Node>> cache;
    bool ReadObj(size_t o, Node& out, size_t& end, int depth);
    bool ReadValue(const std::string& type, size_t& o, Node& out, int depth);
};

}
