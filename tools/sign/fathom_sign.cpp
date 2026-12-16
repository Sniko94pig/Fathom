#include "common/release_files.h"
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

namespace fs = std::filesystem;

namespace {

bool ReadAll(const fs::path& p, std::vector<unsigned char>& out) {
    std::ifstream in(p, std::ios::binary);
    if (!in) return false;
    out.assign(std::istreambuf_iterator<char>(in), {});
    return true;
}

bool WriteAll(const fs::path& p, const void* data, size_t n) {
    std::ofstream out(p, std::ios::binary | std::ios::trunc);
    out.write((const char*)data, (std::streamsize)n);
    return (bool)out;
}

std::string Narrow(const std::wstring& w) {
    int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), nullptr, 0, nullptr, nullptr);
    std::string s(n, '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), s.data(), n, nullptr, nullptr);
    return s;
}

int NewKey(const fs::path& file) {
    std::error_code ec;
    if (fs::exists(file, ec)) {
        std::fprintf(stderr, "%s already exists, refusing to replace a signing key\n", Narrow(file.wstring()).c_str());
        return 1;
    }
    BCRYPT_ALG_HANDLE alg = nullptr;
    BCRYPT_KEY_HANDLE key = nullptr;
    unsigned char priv[200], pub[100];
    ULONG privSize = 0, pubSize = 0;
    bool ok = BCryptOpenAlgorithmProvider(&alg, BCRYPT_ECDSA_P256_ALGORITHM, nullptr, 0) == 0 && BCryptGenerateKeyPair(alg, &key, 256, 0) == 0 &&
              BCryptFinalizeKeyPair(key, 0) == 0 && BCryptExportKey(key, nullptr, BCRYPT_ECCPRIVATE_BLOB, priv, sizeof(priv), &privSize, 0) == 0 &&
              BCryptExportKey(key, nullptr, BCRYPT_ECCPUBLIC_BLOB, pub, sizeof(pub), &pubSize, 0) == 0;
    if (key) BCryptDestroyKey(key);
    if (alg) BCryptCloseAlgorithmProvider(alg, 0);
    if (!ok || pubSize != 72) {
        std::fprintf(stderr, "could not make a key\n");
        return 1;
    }
    fs::create_directories(file.parent_path(), ec);
    if (!WriteAll(file, priv, privSize)) {
        std::fprintf(stderr, "could not write the key file\n");
        return 1;
    }
    std::printf("inline const unsigned char kPublicKey[72] = {");
    for (ULONG i = 0; i < pubSize; ++i) std::printf("%s0x%02x", i ? ", " : "", pub[i]);
    std::printf("};\n");
    return 0;
}

bool SignAndWrite(const std::vector<unsigned char>& priv, const std::string& body, const std::string& kind, const fs::path& out) {
    unsigned char digest[32];
    fathomsign::Sha256 h;
    h.Add(body.data(), body.size());
    if (!h.Finish(digest)) return false;
    BCRYPT_ALG_HANDLE alg = nullptr;
    BCRYPT_KEY_HANDLE key = nullptr;
    unsigned char sig[64];
    ULONG sigSize = 0;
    bool ok = BCryptOpenAlgorithmProvider(&alg, BCRYPT_ECDSA_P256_ALGORITHM, nullptr, 0) == 0 &&
              BCryptImportKeyPair(alg, nullptr, BCRYPT_ECCPRIVATE_BLOB, &key, (PUCHAR)priv.data(), (ULONG)priv.size(), 0) == 0 &&
              BCryptSignHash(key, nullptr, digest, 32, sig, sizeof(sig), &sigSize, 0) == 0;
    if (key) BCryptDestroyKey(key);
    if (alg) BCryptCloseAlgorithmProvider(alg, 0);
    if (!ok || sigSize != 64) {
        std::fprintf(stderr, "could not sign\n");
        return false;
    }
    std::string text = body + "sig " + fathomsign::Hex(sig, 64) + "\n";
    fathomsign::Release check;
    if (!fathomsign::Verify(text, check, kind)) {
        std::fprintf(stderr, "this key is not the one built into Fathom, nothing was written\n");
        return false;
    }
    if (!WriteAll(out, text.data(), text.size())) {
        std::fprintf(stderr, "could not write %s\n", Narrow(out.wstring()).c_str());
        return false;
    }
    return true;
}

int HookList(const fs::path& keyFile, const std::string& serial, const fs::path& out, const std::vector<fs::path>& files) {
    if (serial.empty() || serial.size() > 9 || serial.find_first_not_of("0123456789") != std::string::npos) {
        std::fprintf(stderr, "the list number must be a whole number with at most 9 digits\n");
        return 1;
    }
    std::vector<unsigned char> priv;
    if (!ReadAll(keyFile, priv) || priv.empty()) {
        std::fprintf(stderr, "could not read the signing key\n");
        return 1;
    }
    std::string body = "fathom-scripthook 1\nversion " + serial + "\n";
    for (const fs::path& f : files) {
        std::string name = Narrow(f.filename().wstring()), sha;
        uint64_t size = 0;
        if (name.rfind("ScriptHookV_", 0) != 0 || name.size() < 17 || name.compare(name.size() - 4, 4, ".dll") != 0) {
            std::fprintf(stderr, "%s must be named like ScriptHookV_3889.0_1158.13.dll\n", name.c_str());
            return 1;
        }
        if (!fathomsign::HashFile(f, sha, size)) {
            std::fprintf(stderr, "could not read %s\n", name.c_str());
            return 1;
        }
        body += "file " + name + " " + std::to_string(size) + " " + sha + "\n";
    }
    if (!SignAndWrite(priv, body, "fathom-scripthook", out)) return 1;
    std::printf("signed a Script Hook V list with %zu files, list number %s\n", files.size(), serial.c_str());
    return 0;
}

int Manifest(const fs::path& keyFile, const std::string& version, const fs::path& out, const std::vector<fs::path>& files) {
    if (version.empty() || version.find_first_not_of("0123456789.") != std::string::npos) {
        std::fprintf(stderr, "the version must look like 1.2.3\n");
        return 1;
    }
    std::vector<unsigned char> priv;
    if (!ReadAll(keyFile, priv) || priv.empty()) {
        std::fprintf(stderr, "could not read the signing key\n");
        return 1;
    }
    std::vector<std::wstring> needed(std::begin(fathomsign::kInstallFiles), std::end(fathomsign::kInstallFiles));
    needed.push_back(fathomsign::kSetupFile);
    for (const std::wstring& n : needed) {
        bool have = false;
        for (const fs::path& f : files) have = have || _wcsicmp(f.filename().c_str(), n.c_str()) == 0;
        if (!have) {
            std::fprintf(stderr, "%s is missing, every release needs it in the list\n", Narrow(n).c_str());
            return 1;
        }
    }
    std::string body = "fathom-release 1\nversion " + version + "\n";
    for (const fs::path& f : files) {
        std::string sha;
        uint64_t size = 0;
        if (!fathomsign::HashFile(f, sha, size)) {
            std::fprintf(stderr, "could not read %s\n", Narrow(f.wstring()).c_str());
            return 1;
        }
        body += "file " + Narrow(f.filename().wstring()) + " " + std::to_string(size) + " " + sha + "\n";
    }
    if (!SignAndWrite(priv, body, "fathom-release", out)) return 1;
    std::printf("signed %zu files for version %s\n", files.size(), version.c_str());
    return 0;
}

int PackFiles(const fs::path& out, const std::vector<fs::path>& files) {
    std::error_code ec;
    fs::create_directories(out, ec);
    for (const fs::path& f : files) {
        std::string name = Narrow(f.filename().wstring());
        fathomsign::Bytes data, packed, back;
        bool ok = fathomsign::ReadBytes(f, data) && fathomsign::Pack(data, packed) && fathomsign::Unpack(packed, data.size(), back) && back == data &&
                  fathomsign::WriteBytes(out / fathomsign::PackName(name), packed);
        if (!ok) {
            std::fprintf(stderr, "could not pack %s\n", name.c_str());
            return 1;
        }
        std::printf("%s %zu -> %zu\n", name.c_str(), data.size(), packed.size());
    }
    return 0;
}

int PatchFile(const fs::path& from, const fs::path& to, const fs::path& out) {
    std::error_code ec;
    fs::create_directories(out, ec);
    std::string name = Narrow(to.filename().wstring());
    fathomsign::Bytes a, b, patch, back;
    bool ok = fathomsign::ReadBytes(from, a) && fathomsign::ReadBytes(to, b);
    std::string sha = ok ? fathomsign::HashBytes(a.data(), a.size()) : std::string();
    if (ok && a == b) {
        std::printf("%s is the same file\n", name.c_str());
        return 0;
    }
    ok = ok && fathomsign::MakePatch(a, b, patch) && fathomsign::UsePatch(a, patch, b.size(), back) && back == b &&
         fathomsign::WriteBytes(out / fathomsign::PatchName(name, sha), patch);
    if (!ok) {
        std::fprintf(stderr, "could not make a patch for %s\n", name.c_str());
        return 1;
    }
    std::printf("%s %zu -> %zu\n", fathomsign::PatchName(name, sha).c_str(), b.size(), patch.size());
    return 0;
}

int Check(const fs::path& manifest, const std::vector<fs::path>& files) {
    std::vector<unsigned char> raw;
    if (!ReadAll(manifest, raw)) {
        std::fprintf(stderr, "could not read the list\n");
        return 1;
    }
    fathomsign::Release rel;
    std::string text(raw.begin(), raw.end());
    if (!fathomsign::Verify(text, rel) && !fathomsign::Verify(text, rel, "fathom-scripthook")) {
        std::fprintf(stderr, "the signature is not valid\n");
        return 1;
    }
    int bad = 0;
    for (const fs::path& f : files) {
        auto it = rel.files.find(Narrow(f.filename().wstring()));
        bool good = it != rel.files.end() && fathomsign::FileMatches(f, it->second);
        std::printf("%s %s\n", good ? "ok  " : "BAD ", Narrow(f.filename().wstring()).c_str());
        if (!good) ++bad;
    }
    std::printf("version %s, %zu files listed, %d bad\n", rel.version.c_str(), rel.files.size(), bad);
    return bad ? 1 : 0;
}

}

int wmain(int argc, wchar_t** argv) {
    std::wstring cmd = argc > 1 ? argv[1] : L"";
    if (cmd == L"new-key" && argc == 3) return NewKey(argv[2]);
    if (cmd == L"manifest" && argc >= 6) {
        std::vector<fs::path> files(argv + 5, argv + argc);
        return Manifest(argv[2], Narrow(argv[3]), argv[4], files);
    }
    if (cmd == L"hooklist" && argc >= 6) {
        std::vector<fs::path> files(argv + 5, argv + argc);
        return HookList(argv[2], Narrow(argv[3]), argv[4], files);
    }
    if (cmd == L"pack" && argc >= 4) {
        std::vector<fs::path> files(argv + 3, argv + argc);
        return PackFiles(argv[2], files);
    }
    if (cmd == L"patch" && argc == 5) return PatchFile(argv[2], argv[3], argv[4]);
    if (cmd == L"verify" && argc >= 3) {
        std::vector<fs::path> files(argv + 3, argv + argc);
        return Check(argv[2], files);
    }
    std::fprintf(stderr,
                 "fathom_sign new-key <key file>\n"
                 "fathom_sign manifest <key file> <version> <list file> <files...>\n"
                 "fathom_sign hooklist <key file> <list number> <list file> <ScriptHookV_x_y.dll files...>\n"
                 "fathom_sign pack <out folder> <files...>\n"
                 "fathom_sign patch <old file> <new file> <out folder>\n"
                 "fathom_sign verify <list file> [files...]\n");
    return 2;
}
