#pragma once
#include <windows.h>
#include <bcrypt.h>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <map>
#include <string>
#include <vector>

namespace fathomsign {

inline const wchar_t* const kInstallFiles[] = {L"Fathom.exe", L"fathom.dll", L"fathom_sn1.dll", L"fathom_sotf.dll", L"fathom_ultrakill.dll", L"fathom_gd.dll",
                                                L"fathom_bl3.dll", L"fathom_gtav.dll", L"fathom_cyberpunk.dll", L"fathom_fnaf1.dll", L"fathom_gorillatag.dll", L"fathom_totf.dll",
                                                L"fathom_schedule1.dll", L"fathom_cookieclicker.dll", L"fathom_mcbe.dll", L"fathom_theforest.dll", L"fathom_mc.jar"};
inline const wchar_t* const kSetupFile = L"FathomSetup.exe";

inline const unsigned char kPublicKey[72] = {0x45, 0x43, 0x53, 0x31, 0x20, 0x00, 0x00, 0x00, 0xc1, 0x90, 0xed, 0xd4, 0x1c, 0xe2, 0x20, 0x1b, 0x6b, 0xea, 0xf6, 0xc2, 0xdb, 0xc2, 0x86, 0x45, 0x92, 0xa3, 0xc3, 0x48, 0x75, 0xf8, 0xdf, 0xb0, 0xd6, 0x92, 0x03, 0x27, 0x65, 0x0c, 0xa5, 0x04, 0xf7, 0xfb, 0x25, 0xfb, 0xbe, 0x8b, 0x95, 0x6e, 0x0d, 0x16, 0x7a, 0xfe, 0x94, 0xe2, 0x8e, 0xa5, 0x70, 0x67, 0x66, 0xa7, 0x3c, 0x55, 0xa6, 0xd4, 0x6e, 0x55, 0x77, 0xc8, 0x3c, 0x85, 0x26, 0x50};

struct Entry {
    uint64_t size = 0;
    std::string sha;
};

struct Release {
    std::string version;
    std::map<std::string, Entry> files;
};

inline std::string Hex(const unsigned char* p, size_t n) {
    static const char* digits = "0123456789abcdef";
    std::string out;
    out.reserve(n * 2);
    for (size_t i = 0; i < n; ++i) {
        out.push_back(digits[p[i] >> 4]);
        out.push_back(digits[p[i] & 15]);
    }
    return out;
}

inline bool Unhex(const std::string& s, std::vector<unsigned char>& out) {
    if (s.size() % 2) return false;
    auto nib = [](char c) -> int {
        if (c >= '0' && c <= '9') return c - '0';
        if (c >= 'a' && c <= 'f') return c - 'a' + 10;
        return -1;
    };
    out.clear();
    for (size_t i = 0; i < s.size(); i += 2) {
        int a = nib(s[i]), b = nib(s[i + 1]);
        if (a < 0 || b < 0) return false;
        out.push_back((unsigned char)(a * 16 + b));
    }
    return true;
}

class Sha256 {
public:
    Sha256() {
        ok_ = BCryptOpenAlgorithmProvider(&alg_, BCRYPT_SHA256_ALGORITHM, nullptr, 0) == 0 &&
              BCryptCreateHash(alg_, &hash_, nullptr, 0, nullptr, 0, 0) == 0;
    }
    ~Sha256() {
        if (hash_) BCryptDestroyHash(hash_);
        if (alg_) BCryptCloseAlgorithmProvider(alg_, 0);
    }
    Sha256(const Sha256&) = delete;
    Sha256& operator=(const Sha256&) = delete;
    void Add(const void* data, size_t n) {
        const unsigned char* p = (const unsigned char*)data;
        while (ok_ && n) {
            ULONG part = n > 0x40000000 ? 0x40000000 : (ULONG)n;
            ok_ = BCryptHashData(hash_, (PUCHAR)p, part, 0) == 0;
            p += part;
            n -= part;
        }
    }
    bool Finish(unsigned char out[32]) { return ok_ && BCryptFinishHash(hash_, out, 32, 0) == 0; }

private:
    BCRYPT_ALG_HANDLE alg_ = nullptr;
    BCRYPT_HASH_HANDLE hash_ = nullptr;
    bool ok_ = false;
};

inline std::string HashBytes(const void* data, size_t n) {
    Sha256 h;
    h.Add(data, n);
    unsigned char d[32];
    return h.Finish(d) ? Hex(d, 32) : std::string();
}

inline bool HashFile(const std::filesystem::path& file, std::string& sha, uint64_t& size) {
    std::ifstream in(file, std::ios::binary);
    if (!in) return false;
    Sha256 h;
    std::vector<char> buf(1 << 20);
    size = 0;
    while (in) {
        in.read(buf.data(), (std::streamsize)buf.size());
        std::streamsize got = in.gcount();
        if (got <= 0) break;
        h.Add(buf.data(), (size_t)got);
        size += (uint64_t)got;
    }
    unsigned char d[32];
    if (!h.Finish(d)) return false;
    sha = Hex(d, 32);
    return true;
}

inline bool FileMatches(const std::filesystem::path& file, const Entry& e) {
    std::string sha;
    uint64_t size = 0;
    return HashFile(file, sha, size) && size == e.size && sha == e.sha;
}

inline bool BytesMatch(const std::string& data, const Entry& e) { return data.size() == e.size && HashBytes(data.data(), data.size()) == e.sha; }

inline bool CheckSignature(const std::string& body, const std::vector<unsigned char>& sig, const unsigned char* key, ULONG keySize) {
    unsigned char digest[32];
    Sha256 h;
    h.Add(body.data(), body.size());
    if (!h.Finish(digest)) return false;
    BCRYPT_ALG_HANDLE alg = nullptr;
    BCRYPT_KEY_HANDLE k = nullptr;
    bool ok = BCryptOpenAlgorithmProvider(&alg, BCRYPT_ECDSA_P256_ALGORITHM, nullptr, 0) == 0 &&
              BCryptImportKeyPair(alg, nullptr, BCRYPT_ECCPUBLIC_BLOB, &k, (PUCHAR)key, keySize, 0) == 0 &&
              BCryptVerifySignature(k, nullptr, digest, 32, (PUCHAR)sig.data(), (ULONG)sig.size(), 0) == 0;
    if (k) BCryptDestroyKey(k);
    if (alg) BCryptCloseAlgorithmProvider(alg, 0);
    return ok;
}

inline bool Parse(const std::string& body, Release& out, const std::string& kind = "fathom-release") {
    out = Release();
    size_t at = 0;
    bool first = true;
    while (at < body.size()) {
        size_t end = body.find('\n', at);
        if (end == std::string::npos) return false;
        std::string line = body.substr(at, end - at);
        at = end + 1;
        std::vector<std::string> parts;
        size_t p = 0;
        while (p <= line.size()) {
            size_t q = line.find(' ', p);
            if (q == std::string::npos) q = line.size();
            parts.push_back(line.substr(p, q - p));
            p = q + 1;
        }
        if (first) {
            if (line != kind + " 1") return false;
            first = false;
            continue;
        }
        if (parts.size() == 2 && parts[0] == "version") {
            if (parts[1].empty() || parts[1].find_first_not_of("0123456789.") != std::string::npos) return false;
            out.version = parts[1];
        } else if (parts.size() == 4 && parts[0] == "file") {
            const std::string& name = parts[1];
            if (name.empty() || name.find_first_of("/\\:") != std::string::npos || name == "." || name == "..") return false;
            if (parts[2].empty() || parts[2].size() > 15 || parts[2].find_first_not_of("0123456789") != std::string::npos) return false;
            if (parts[3].size() != 64 || parts[3].find_first_not_of("0123456789abcdef") != std::string::npos) return false;
            out.files[name] = {std::stoull(parts[2]), parts[3]};
        } else {
            return false;
        }
    }
    return !first && !out.version.empty() && !out.files.empty();
}

inline bool VerifyExact(const std::string& text, Release& out, const std::string& kind, const unsigned char* key, ULONG keySize);

inline bool Verify(const std::string& text, Release& out, const std::string& kind = "fathom-release", const unsigned char* key = kPublicKey,
                   ULONG keySize = sizeof(kPublicKey)) {
    std::string clean;
    clean.reserve(text.size());
    for (size_t i = 0; i < text.size(); ++i)
        if (!(text[i] == '\r' && i + 1 < text.size() && text[i + 1] == '\n')) clean.push_back(text[i]);
    return VerifyExact(clean, out, kind, key, keySize);
}

inline bool VerifyExact(const std::string& text, Release& out, const std::string& kind, const unsigned char* key, ULONG keySize) {
    size_t at = text.rfind("\nsig ");
    if (at == std::string::npos) return false;
    std::string body = text.substr(0, at + 1);
    std::string hex = text.substr(at + 5);
    while (!hex.empty() && (hex.back() == '\n' || hex.back() == '\r' || hex.back() == ' ')) hex.pop_back();
    std::vector<unsigned char> sig;
    if (!Unhex(hex, sig) || sig.size() != 64) return false;
    if (!CheckSignature(body, sig, key, keySize)) return false;
    return Parse(body, out, kind);
}

}
