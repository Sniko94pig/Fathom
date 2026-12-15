#include "launcher/game_inject.h"
#include "launcher/games.h"
#include "common/release_sign.h"
#include <windows.h>
#include <shellapi.h>
#include <shlobj.h>
#include <wininet.h>
#include <tlhelp32.h>
#include "stb_image.h"
#include <algorithm>
#include <cctype>
#include <cstring>
#include <cwctype>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <vector>

namespace fs = std::filesystem;

namespace gameinject {

namespace {

std::string Narrow(const std::wstring& w) {
    int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), nullptr, 0, nullptr, nullptr);
    std::string s(n, '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), s.data(), n, nullptr, nullptr);
    return s;
}

bool IsExe(const Spec& s, const wchar_t* name) {
    return _wcsicmp(name, s.exe) == 0 || (s.exe2 && _wcsicmp(name, s.exe2) == 0);
}

DWORD FindGame(const Spec& s) {
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return 0;
    std::vector<std::pair<DWORD, DWORD>> found;
    PROCESSENTRY32W pe{sizeof(pe)};
    for (BOOL ok = Process32FirstW(snap, &pe); ok; ok = Process32NextW(snap, &pe))
        if (IsExe(s, pe.szExeFile)) found.push_back({pe.th32ProcessID, pe.th32ParentProcessID});
    CloseHandle(snap);
    for (const auto& [pid, parent] : found)
        if (std::none_of(found.begin(), found.end(), [parent](const auto& f) { return f.first == parent; })) return pid;
    return found.empty() ? 0 : found.front().first;
}

uintptr_t RemoteModule(DWORD pid, const wchar_t* name) {
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE | TH32CS_SNAPMODULE32, pid);
    if (snap == INVALID_HANDLE_VALUE) return 0;
    uintptr_t base = 0;
    MODULEENTRY32W me{sizeof(me)};
    for (BOOL ok = Module32FirstW(snap, &me); ok; ok = Module32NextW(snap, &me))
        if (_wcsicmp(me.szModule, name) == 0) {
            base = (uintptr_t)me.modBaseAddr;
            break;
        }
    CloseHandle(snap);
    return base;
}

std::wstring ProcessPath(DWORD pid) {
    HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!h) return {};
    wchar_t buf[MAX_PATH * 2];
    DWORD n = MAX_PATH * 2;
    std::wstring out;
    if (QueryFullProcessImageNameW(h, 0, buf, &n)) out.assign(buf, n);
    CloseHandle(h);
    return out;
}

std::wstring SteamFolder(const Spec& s) {
    for (const std::wstring& lib : launcher::SteamLibraries()) {
        fs::path dir = fs::path(lib) / L"steamapps" / L"common" / s.steamDir;
        std::error_code ec;
        if (fs::exists(dir / s.exe, ec) || (s.exe2 && fs::exists(dir / s.exe2, ec))) return dir.wstring();
    }
    return {};
}

std::wstring ExeFolder() {
    wchar_t path[MAX_PATH];
    GetModuleFileNameW(nullptr, path, MAX_PATH);
    return fs::path(path).parent_path().wstring();
}

std::wstring OtherFolder(const Spec& s) {
    for (const launcher::GameDef& g : launcher::Games()) {
        if (std::strcmp(g.name, s.name) != 0) continue;
        std::wstring dir = launcher::InstallFolder(g);
        if (dir.empty()) return {};
        std::error_code ec;
        fs::path root(dir);
        if (fs::exists(root / s.exe, ec) || (s.exe2 && fs::exists(root / s.exe2, ec))) return root.wstring();
        fs::recursive_directory_iterator it(root, fs::directory_options::skip_permission_denied, ec), end;
        for (; !ec && it != end; it.increment(ec)) {
            std::error_code dc;
            if (it->is_directory(dc)) {
                if (it.depth() >= 4) it.disable_recursion_pending();
                continue;
            }
            if (IsExe(s, it->path().filename().c_str())) return it->path().parent_path().wstring();
        }
        return {};
    }
    return {};
}

bool SameFile(const fs::path& a, const fs::path& b) {
    std::error_code ec;
    if (!fs::exists(a, ec) || !fs::exists(b, ec)) return false;
    if (fs::file_size(a, ec) != fs::file_size(b, ec)) return false;
    std::ifstream fa(a, std::ios::binary), fb(b, std::ios::binary);
    std::vector<char> x((std::istreambuf_iterator<char>(fa)), {}), y((std::istreambuf_iterator<char>(fb)), {});
    return x == y;
}

bool Is64Bit(HANDLE proc) {
    USHORT process = 0, machine = 0;
    if (IsWow64Process2(proc, &process, &machine)) return process == IMAGE_FILE_MACHINE_UNKNOWN;
    return true;
}

uint32_t ExportRva(const fs::path& file, const char* name) {
    std::vector<uint8_t> d;
    {
        std::ifstream in(file, std::ios::binary);
        if (!in) return 0;
        d.assign(std::istreambuf_iterator<char>(in), {});
    }
    auto u16 = [&](size_t at, uint32_t& v) {
        if (at + 2 > d.size()) return false;
        v = (uint32_t)d[at] | ((uint32_t)d[at + 1] << 8);
        return true;
    };
    auto u32 = [&](size_t at, uint32_t& v) {
        if (at + 4 > d.size()) return false;
        v = (uint32_t)d[at] | ((uint32_t)d[at + 1] << 8) | ((uint32_t)d[at + 2] << 16) | ((uint32_t)d[at + 3] << 24);
        return true;
    };
    uint32_t pe = 0, sig = 0, sections = 0, optSize = 0, magic = 0;
    if (d.size() < 64 || d[0] != 'M' || d[1] != 'Z' || !u32(0x3c, pe) || !u32(pe, sig) || sig != 0x4550) return 0;
    if (!u16(pe + 6, sections) || !u16(pe + 20, optSize) || !u16(pe + 24, magic)) return 0;
    size_t opt = (size_t)pe + 24;
    size_t dirs = opt + (magic == 0x10b ? 96 : magic == 0x20b ? 112 : 0);
    if (dirs == opt || dirs + 8 > opt + optSize) return 0;
    uint32_t expRva = 0, expSize = 0;
    if (!u32(dirs, expRva) || !u32(dirs + 4, expSize) || !expRva) return 0;
    size_t table = opt + optSize;
    auto offset = [&](uint32_t rva, size_t& out) {
        for (uint32_t i = 0; i < sections; ++i) {
            size_t s = table + (size_t)i * 40;
            uint32_t vsize = 0, va = 0, rawSize = 0, raw = 0;
            if (!u32(s + 8, vsize) || !u32(s + 12, va) || !u32(s + 16, rawSize) || !u32(s + 20, raw)) return false;
            uint32_t span = std::max(vsize, rawSize);
            if (rva >= va && rva - va < span) {
                out = (size_t)raw + (rva - va);
                return out < d.size();
            }
        }
        return false;
    };
    size_t exp = 0;
    uint32_t count = 0, funcs = 0, names = 0, ords = 0, funcCount = 0;
    if (!offset(expRva, exp) || !u32(exp + 20, funcCount) || !u32(exp + 24, count) || !u32(exp + 28, funcs) || !u32(exp + 32, names) ||
        !u32(exp + 36, ords))
        return 0;
    size_t nameTable = 0, ordTable = 0, funcTable = 0;
    if (!offset(names, nameTable) || !offset(ords, ordTable) || !offset(funcs, funcTable)) return 0;
    size_t want = std::strlen(name);
    for (uint32_t i = 0; i < count && i < 65536; ++i) {
        uint32_t nameRva = 0, ord = 0, fn = 0;
        size_t at = 0;
        if (!u32(nameTable + (size_t)i * 4, nameRva) || !offset(nameRva, at)) return 0;
        if (at + want + 1 > d.size() || std::memcmp(d.data() + at, name, want) != 0 || d[at + want] != 0) continue;
        if (!u16(ordTable + (size_t)i * 2, ord) || ord >= funcCount || !u32(funcTable + (size_t)ord * 4, fn)) return 0;
        if (fn >= expRva && fn - expRva < expSize) return 0;
        return fn;
    }
    return 0;
}

fs::path Wow64Kernel32() {
    wchar_t dir[MAX_PATH] = {};
    UINT n = GetSystemWow64DirectoryW(dir, MAX_PATH);
    if (!n || n >= MAX_PATH) return {};
    return fs::path(dir) / L"kernel32.dll";
}

uintptr_t RemoteKernel32x86(DWORD pid) {
    fs::path want = Wow64Kernel32();
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE | TH32CS_SNAPMODULE32, pid);
    if (snap == INVALID_HANDLE_VALUE) return 0;
    uintptr_t base = 0, any = 0;
    MODULEENTRY32W me{sizeof(me)};
    for (BOOL ok = Module32FirstW(snap, &me); ok; ok = Module32NextW(snap, &me)) {
        if (_wcsicmp(me.szModule, L"kernel32.dll") != 0) continue;
        if (!any) any = (uintptr_t)me.modBaseAddr;
        if (!want.empty() && _wcsicmp(me.szExePath, want.c_str()) == 0) {
            base = (uintptr_t)me.modBaseAddr;
            break;
        }
    }
    CloseHandle(snap);
    return base ? base : any;
}

bool RunRemote(HANDLE proc, void* start, void* param, DWORD& code, DWORD wait) {
    HANDLE t = CreateRemoteThread(proc, nullptr, 0, (LPTHREAD_START_ROUTINE)start, param, 0, nullptr);
    if (!t) return false;
    bool done = WaitForSingleObject(t, wait) == WAIT_OBJECT_0;
    code = 0;
    if (done) GetExitCodeThread(t, &code);
    CloseHandle(t);
    return done;
}

fs::path Sn1Saves(const inject::Paths& p) { return fs::path(p.win64) / L"SNAppData" / L"SavedGames"; }

fs::path SotfSaves(const inject::Paths&) {
    wchar_t buf[MAX_PATH * 2];
    DWORD n = GetEnvironmentVariableW(L"USERPROFILE", buf, MAX_PATH * 2);
    if (!n || n >= MAX_PATH * 2) return {};
    return fs::path(buf) / L"AppData" / L"LocalLow" / L"Endnight" / L"SonsOfTheForest" / L"Saves";
}

fs::path S1Saves(const inject::Paths&) {
    wchar_t buf[MAX_PATH * 2];
    DWORD n = GetEnvironmentVariableW(L"USERPROFILE", buf, MAX_PATH * 2);
    if (!n || n >= MAX_PATH * 2) return {};
    return fs::path(buf) / L"AppData" / L"LocalLow" / L"TVGS" / L"Schedule I" / L"Saves";
}

fs::path TheForestSaves(const inject::Paths&) {
    wchar_t buf[MAX_PATH * 2];
    DWORD n = GetEnvironmentVariableW(L"USERPROFILE", buf, MAX_PATH * 2);
    if (!n || n >= MAX_PATH * 2) return {};
    return fs::path(buf) / L"AppData" / L"LocalLow" / L"SKS" / L"TheForest";
}

void CopySaves(const fs::path& src, const fs::path& dst) {
    fs::create_directories(dst);
    for (const auto& e : fs::directory_iterator(src)) {
        fs::path name = e.path().filename();
        if (e.is_directory()) {
            if (name != L"Crashes") CopySaves(e.path(), dst / name);
        } else if (e.is_regular_file() && name != L"output_log.txt") {
            fs::copy_file(e.path(), dst / name, fs::copy_options::overwrite_existing);
        }
    }
}

fs::path UkSaves(const inject::Paths& p) { return fs::path(p.win64) / L"Saves"; }

fs::path CookieClickerSaves(const inject::Paths& p) { return fs::path(p.win64) / L"resources" / L"app" / L"save"; }

fs::path GdSaves(const inject::Paths&) {
    wchar_t buf[MAX_PATH * 2];
    DWORD n = GetEnvironmentVariableW(L"LOCALAPPDATA", buf, MAX_PATH * 2);
    if (!n || n >= MAX_PATH * 2) return {};
    return fs::path(buf) / L"GeometryDash";
}

fs::path Bl3Saves(const inject::Paths&) {
    PWSTR docs = nullptr;
    fs::path out;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Documents, 0, nullptr, &docs)) && docs)
        out = fs::path(docs) / L"My Games" / L"Borderlands 3" / L"Saved" / L"SaveGames";
    CoTaskMemFree(docs);
    return out;
}

const char* const kBattlEyeText = "BattlEye is on. Turn it off for Story Mode first: close GTA V, open the Rockstar Games Launcher, click Settings, untick BattlEye, then start GTA V again.";
const char* const kScriptHookText = "GTA V needs Script Hook V. Press Get Script Hook V and download it on dev-c.com. Fathom finds it in your Downloads folder, checks that it is the official file and asks before it installs it.";

fs::path DownloadsFolder() {
    PWSTR d = nullptr;
    fs::path out;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Downloads, 0, nullptr, &d)) && d) out = d;
    CoTaskMemFree(d);
    return out;
}

bool ReadFileBytes(const fs::path& p, std::vector<uint8_t>& out) {
    std::ifstream f(p, std::ios::binary);
    if (!f) return false;
    out.assign(std::istreambuf_iterator<char>(f), {});
    return !out.empty();
}

uint32_t Le32(const std::vector<uint8_t>& b, size_t o) { return (uint32_t)b[o] | ((uint32_t)b[o + 1] << 8) | ((uint32_t)b[o + 2] << 16) | ((uint32_t)b[o + 3] << 24); }

uint16_t Le16(const std::vector<uint8_t>& b, size_t o) { return (uint16_t)(b[o] | (b[o + 1] << 8)); }

bool LooksLikeDll(const std::vector<uint8_t>& b) { return b.size() > 100000 && b.size() < 60000000 && b[0] == 'M' && b[1] == 'Z'; }

bool DllFromZip(const std::vector<uint8_t>& zip, std::vector<uint8_t>& out) {
    if (zip.size() < 22) return false;
    size_t eocd = 0;
    bool found = false;
    size_t lowest = zip.size() > 65557 ? zip.size() - 65557 : 0;
    for (size_t i = zip.size() - 22;; --i) {
        if (Le32(zip, i) == 0x06054b50) {
            eocd = i;
            found = true;
            break;
        }
        if (i == lowest) break;
    }
    if (!found) return false;
    size_t count = Le16(zip, eocd + 10), dir = Le32(zip, eocd + 16);
    size_t pick = 0;
    bool have = false;
    bool inBin = false;
    for (size_t i = 0, p = dir; i < count; ++i) {
        if (p + 46 > zip.size() || Le32(zip, p) != 0x02014b50) return false;
        size_t nlen = Le16(zip, p + 28), xlen = Le16(zip, p + 30), clen = Le16(zip, p + 32);
        if (p + 46 + nlen > zip.size()) return false;
        std::string name((const char*)zip.data() + p + 46, nlen);
        for (char& c : name) c = (char)std::tolower((unsigned char)c);
        bool dll = name.size() >= 15 && name.compare(name.size() - 15, 15, "scripthookv.dll") == 0;
        bool bin = name.find("bin/") != std::string::npos;
        if (dll && (!have || (bin && !inBin))) {
            pick = p;
            have = true;
            inBin = bin;
        }
        p += 46 + nlen + xlen + clen;
    }
    if (!have) return false;
    uint16_t method = Le16(zip, pick + 10);
    size_t csize = Le32(zip, pick + 20), usize = Le32(zip, pick + 24), local = Le32(zip, pick + 42);
    if (local + 30 > zip.size() || Le32(zip, local) != 0x04034b50) return false;
    size_t data = local + 30 + Le16(zip, local + 26) + Le16(zip, local + 28);
    if (data + csize > zip.size() || usize == 0 || usize > 60000000) return false;
    if (method == 0) {
        if (csize != usize) return false;
        out.assign(zip.begin() + data, zip.begin() + data + csize);
        return true;
    }
    if (method != 8) return false;
    out.resize(usize);
    int got = stbi_zlib_decode_noheader_buffer((char*)out.data(), (int)usize, (const char*)zip.data() + data, (int)csize);
    return got == (int)usize;
}

struct HookFile {
    fs::path path;
    fs::file_time_type time;
};

bool HookName(const std::wstring& low) {
    if (low == L"scripthookv.dll") return true;
    if (low.size() < 15 || low.rfind(L"scripthookv", 0) != 0 || low.compare(low.size() - 4, 4, L".zip") != 0) return false;
    return !iswalpha(low[11]) && low.find(L"sdk") == std::wstring::npos;
}

void FindHooks(const fs::path& dir, int depth, size_t& budget, std::vector<HookFile>& out) {
    std::error_code ec;
    fs::directory_iterator it(dir, fs::directory_options::skip_permission_denied, ec), end;
    std::vector<fs::path> subs;
    for (; !ec && it != end && budget > 0; it.increment(ec)) {
        --budget;
        std::error_code fe;
        if (it->is_directory(fe)) {
            if (depth < 3) subs.push_back(it->path());
            continue;
        }
        std::wstring name = it->path().filename().wstring();
        for (wchar_t& c : name) c = (wchar_t)towlower(c);
        if (!HookName(name) || !it->is_regular_file(fe)) continue;
        fs::file_time_type t = it->last_write_time(fe);
        if (!fe) out.push_back({it->path(), t});
    }
    for (const fs::path& sub : subs) FindHooks(sub, depth + 1, budget, out);
}

bool FetchUrl(const wchar_t* url, std::string& out) {
    HINTERNET net = InternetOpenW(L"Fathom", INTERNET_OPEN_TYPE_PRECONFIG, nullptr, nullptr, 0);
    if (!net) return false;
    DWORD ms = 8000;
    InternetSetOptionW(net, INTERNET_OPTION_CONNECT_TIMEOUT, &ms, sizeof(ms));
    InternetSetOptionW(net, INTERNET_OPTION_RECEIVE_TIMEOUT, &ms, sizeof(ms));
    bool ok = false;
    HINTERNET h = InternetOpenUrlW(net, url, nullptr, 0, INTERNET_FLAG_RELOAD | INTERNET_FLAG_NO_CACHE_WRITE | INTERNET_FLAG_SECURE | INTERNET_FLAG_NO_UI, 0);
    if (h) {
        DWORD code = 0, len = sizeof(code);
        HttpQueryInfoW(h, HTTP_QUERY_STATUS_CODE | HTTP_QUERY_FLAG_NUMBER, &code, &len, nullptr);
        char buf[8192];
        DWORD got = 0;
        while (InternetReadFile(h, buf, sizeof(buf), &got) && got && out.size() < (1u << 20)) out.append(buf, got);
        ok = code == 200 && !out.empty();
        InternetCloseHandle(h);
    }
    InternetCloseHandle(net);
    return ok;
}

uint64_t ListNumber(const fathomsign::Release& r) {
    return r.version.empty() || r.version.size() > 9 || r.version.find('.') != std::string::npos ? 0 : std::stoull(r.version);
}

fathomsign::Release HookList() {
    fathomsign::Release best;
    HRSRC res = FindResourceW(nullptr, MAKEINTRESOURCEW(302), MAKEINTRESOURCEW(10));
    HGLOBAL data = res ? LoadResource(nullptr, res) : nullptr;
    const char* text = data ? (const char*)LockResource(data) : nullptr;
    if (text && !fathomsign::Verify(std::string(text, SizeofResource(nullptr, res)), best, "fathom-scripthook")) best = fathomsign::Release();
    std::string body;
    fathomsign::Release web;
    if (FetchUrl(L"https://raw.githubusercontent.com/Sniko94pig/Fathom/main/assets/scripthookv.txt", body) &&
        fathomsign::Verify(body, web, "fathom-scripthook") && ListNumber(web) >= ListNumber(best))
        best = web;
    return best;
}

std::string GameVersion(const inject::Paths& p) {
    if (p.win64.empty()) return {};
    std::wstring exe = (fs::path(p.win64) / L"GTA5_Enhanced.exe").wstring();
    DWORD handle = 0, size = GetFileVersionInfoSizeW(exe.c_str(), &handle);
    if (!size) return {};
    std::vector<uint8_t> info(size);
    VS_FIXEDFILEINFO* fixed = nullptr;
    UINT len = 0;
    if (!GetFileVersionInfoW(exe.c_str(), 0, size, info.data()) || !VerQueryValueW(info.data(), L"\\", (void**)&fixed, &len) || !fixed) return {};
    char buf[64];
    std::snprintf(buf, sizeof(buf), "%u.%u.%u.%u", HIWORD(fixed->dwFileVersionMS), LOWORD(fixed->dwFileVersionMS), HIWORD(fixed->dwFileVersionLS),
                  LOWORD(fixed->dwFileVersionLS));
    return buf;
}

std::vector<std::string> Supported(const std::string& label) {
    std::vector<std::string> out;
    size_t at = 0;
    while (at <= label.size()) {
        size_t end = label.find('_', at);
        if (end == std::string::npos) end = label.size();
        if (end > at) out.push_back("1.0." + label.substr(at, end - at));
        at = end + 1;
    }
    return out;
}

std::string Build(const std::string& v) {
    size_t a = v.find('.'), b = a == std::string::npos ? a : v.find('.', a + 1), c = b == std::string::npos ? b : v.find('.', b + 1);
    return c == std::string::npos ? v : v.substr(0, c);
}

void Fit(HookCandidate& c) {
    c.fits = false;
    c.closeFit = false;
    std::vector<std::string> versions = Supported(c.label);
    std::string list;
    for (const std::string& v : versions) list += (list.empty() ? "" : " and ") + v;
    if (c.game.empty()) {
        c.fits = true;
        c.message = "It is made for GTA V " + list + ". Fathom could not read your GTA V version.";
        return;
    }
    for (const std::string& v : versions)
        if (v == c.game) {
            c.fits = true;
            c.message = "It is made for your GTA V version " + c.game + ".";
            return;
        }
    for (const std::string& v : versions)
        if (Build(v) == Build(c.game)) {
            c.fits = true;
            c.closeFit = true;
            c.message = "It is made for GTA V " + list + " and your game is " + c.game +
                        ". That is the same game build, so it should work. If GTA V shows a Script Hook V error at start, a newer Script Hook V is needed.";
            return;
        }
    c.message = "It is made for GTA V " + list + ", but your game is " + c.game + ". Download the newest Script Hook V from dev-c.com.";
}

}

HookCandidate FindScriptHook(const inject::Paths& p) {
    HookCandidate none;
    fs::path downloads = DownloadsFolder();
    std::error_code ec;
    if (downloads.empty() || !fs::is_directory(downloads, ec)) {
        none.message = "Your Downloads folder was not found.";
        return none;
    }
    std::vector<HookFile> files;
    size_t budget = 20000;
    FindHooks(downloads, 0, budget, files);
    if (files.empty()) {
        none.message = "No Script Hook V download was found in your Downloads folder.";
        return none;
    }
    std::stable_sort(files.begin(), files.end(), [](const HookFile& a, const HookFile& b) { return a.time > b.time; });
    fathomsign::Release list = HookList();
    std::string game = GameVersion(p);
    for (const HookFile& h : files) {
        std::vector<uint8_t> raw, dll;
        std::wstring ext = h.path.extension().wstring();
        for (wchar_t& ch : ext) ch = (wchar_t)towlower(ch);
        if (!ReadFileBytes(h.path, raw)) continue;
        if (ext == L".zip") {
            if (!DllFromZip(raw, dll)) continue;
        } else {
            dll.swap(raw);
        }
        if (!LooksLikeDll(dll)) continue;
        std::string sha = fathomsign::HashBytes(dll.data(), dll.size());
        std::string name;
        for (const auto& [n, e] : list.files)
            if (e.size == dll.size() && e.sha == sha) name = n;
        HookCandidate c;
        c.found = true;
        c.file = h.path.wstring();
        c.game = game;
        if (name.empty()) {
            c.message = Narrow(h.path.filename().wstring()) +
                        " is not on Fathom's list of official Script Hook V files. It may be a fake copy, or a new version Fathom does not know yet. Only download Script Hook V from dev-c.com, and if it is new, wait for a Fathom update.";
            return c;
        }
        c.official = true;
        c.label = name.substr(12, name.size() - 16);
        c.dll = std::move(dll);
        Fit(c);
        return c;
    }
    none.message = "No usable Script Hook V download was found in your Downloads folder.";
    return none;
}

std::string InstallHook(const inject::Paths& p, const HookCandidate& c, bool& ok) {
    ok = false;
    if (!c.official || !c.fits || c.dll.empty()) return "This Script Hook V file was not checked";
    if (p.folder.empty()) return "The menu folder was not found";
    std::error_code ec;
    fs::create_directories(p.folder, ec);
    fs::path target = fs::path(p.folder) / L"ScriptHookV.dll";
    fs::path temp = fs::path(p.folder) / L"ScriptHookV.dll.part";
    bool written = false;
    {
        std::ofstream f(temp, std::ios::binary | std::ios::trunc);
        if (f) {
            f.write((const char*)c.dll.data(), (std::streamsize)c.dll.size());
            f.close();
            written = !f.fail();
        }
    }
    if (written) written = fs::file_size(temp, ec) == c.dll.size() && !ec;
    if (written) {
        fs::rename(temp, target, ec);
        written = !ec;
    }
    if (!written) {
        std::error_code rc;
        fs::remove(temp, rc);
        return "ScriptHookV.dll could not be saved in the menu folder";
    }
    ok = true;
    return "Script Hook V " + c.label + " is installed";
}

std::wstring NewestHookFile(fs::file_time_type& time, uintmax_t& size) {
    fs::path downloads = DownloadsFolder();
    std::error_code ec;
    if (downloads.empty() || !fs::is_directory(downloads, ec)) return {};
    std::vector<HookFile> files;
    size_t budget = 20000;
    FindHooks(downloads, 0, budget, files);
    if (files.empty()) return {};
    auto it = std::max_element(files.begin(), files.end(), [](const HookFile& a, const HookFile& b) { return a.time < b.time; });
    time = it->time;
    size = fs::file_size(it->path, ec);
    if (ec) size = 0;
    return it->path.wstring();
}

namespace {

std::wstring GtavInstall() { return launcher::RockstarFolder("gtav"); }

fs::path GtavMenu() {
    PWSTR local = nullptr;
    fs::path out;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &local)) && local)
        out = fs::path(local) / L"Fathom" / L"Grand Theft Auto V";
    CoTaskMemFree(local);
    return out;
}

fs::path ThrillOfTheFightMenu() {
    PWSTR local = nullptr;
    fs::path out;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &local)) && local)
        out = fs::path(local) / L"Fathom" / L"The Thrill of the Fight";
    CoTaskMemFree(local);
    return out;
}

fs::path ScheduleIMenu() {
    PWSTR local = nullptr;
    fs::path out;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &local)) && local)
        out = fs::path(local) / L"Fathom" / L"Schedule I";
    CoTaskMemFree(local);
    return out;
}

fs::path GorillaTagMenu() {
    PWSTR local = nullptr;
    fs::path out;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &local)) && local)
        out = fs::path(local) / L"Fathom" / L"Gorilla Tag";
    CoTaskMemFree(local);
    return out;
}

fs::path GorillaTagSaves(const inject::Paths&) { return {}; }

fs::path MinecraftBedrockMenu() {
    PWSTR roaming = nullptr;
    fs::path out;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_RoamingAppData, 0, nullptr, &roaming)) && roaming)
        out = fs::path(roaming) / L"Minecraft Bedrock" / L"fathom";
    CoTaskMemFree(roaming);
    return out;
}

fs::path MinecraftBedrockSaves(const inject::Paths&) { return {}; }

bool ExportRegistryKey(HKEY root, const wchar_t* rootName, const wchar_t* sub, const fs::path& file) {
    HKEY k = nullptr;
    if (RegOpenKeyExW(root, sub, 0, KEY_READ, &k) != ERROR_SUCCESS) return false;
    std::wstring out = L"Windows Registry Editor Version 5.00\r\n\r\n[" + std::wstring(rootName) + L"\\" + sub + L"]\r\n";
    DWORD count = 0, maxName = 0, maxData = 0;
    RegQueryInfoKeyW(k, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, &count, &maxName, &maxData, nullptr, nullptr);
    std::vector<wchar_t> name(maxName + 2);
    std::vector<BYTE> data(maxData + 2);
    int written = 0;
    for (DWORD i = 0; i < count && i < 100000; ++i) {
        DWORD nl = (DWORD)name.size(), dl = (DWORD)data.size(), type = 0;
        LONG r = RegEnumValueW(k, i, name.data(), &nl, nullptr, &type, data.data(), &dl);
        if (r == ERROR_MORE_DATA) {
            name.resize(name.size() * 2 + 256);
            data.resize((size_t)dl + 2);
            nl = (DWORD)name.size();
            dl = (DWORD)data.size();
            r = RegEnumValueW(k, i, name.data(), &nl, nullptr, &type, data.data(), &dl);
        }
        if (r != ERROR_SUCCESS) continue;
        std::wstring line;
        if (nl) {
            line = L"\"";
            for (DWORD c = 0; c < nl; ++c) {
                if (name[c] == L'\\' || name[c] == L'"') line += L'\\';
                line += name[c];
            }
            line += L"\"=";
        } else {
            line = L"@=";
        }
        wchar_t b[24];
        if (type == REG_DWORD && dl == 4) {
            DWORD v = 0;
            std::memcpy(&v, data.data(), 4);
            swprintf_s(b, L"dword:%08lx", (unsigned long)v);
            line += b;
        } else {
            if (type == REG_BINARY) {
                line += L"hex:";
            } else {
                swprintf_s(b, L"hex(%lx):", (unsigned long)type);
                line += b;
            }
            for (DWORD j = 0; j < dl; ++j) {
                swprintf_s(b, j + 1 < dl ? L"%02x," : L"%02x", data[j]);
                line += b;
            }
        }
        out += line + L"\r\n";
        ++written;
    }
    RegCloseKey(k);
    if (!written) return false;
    std::ofstream f(file, std::ios::binary | std::ios::trunc);
    if (!f) return false;
    const unsigned char bom[2] = {0xFF, 0xFE};
    f.write((const char*)bom, 2);
    f.write((const char*)out.data(), (std::streamsize)(out.size() * sizeof(wchar_t)));
    return (bool)f;
}

fs::path ThrillOfTheFightSaves(const inject::Paths& p) {
    fs::path folder = p.folder.empty() ? ThrillOfTheFightMenu() : fs::path(p.folder);
    if (folder.empty()) return {};
    std::error_code ec;
    fs::create_directories(folder, ec);
    fs::path file = folder / L"The Thrill of the Fight save.reg";
    if (!ExportRegistryKey(HKEY_CURRENT_USER, L"HKEY_CURRENT_USER", L"Software\\Ian Fitz\\The Thrill of the Fight", file)) return {};
    return file;
}

fs::path CyberpunkSaves(const inject::Paths&) {
    PWSTR saved = nullptr;
    fs::path out;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_SavedGames, 0, nullptr, &saved)) && saved)
        out = fs::path(saved) / L"CD Projekt Red" / L"Cyberpunk 2077";
    CoTaskMemFree(saved);
    return out;
}

fs::path Fnaf1Saves(const inject::Paths&) {
    PWSTR roaming = nullptr;
    fs::path out;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_RoamingAppData, 0, nullptr, &roaming)) && roaming)
        out = fs::path(roaming) / L"MMFApplications" / L"freddy";
    CoTaskMemFree(roaming);
    return out;
}

fs::path GtavSaves(const inject::Paths&) {
    PWSTR docs = nullptr;
    fs::path out;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Documents, 0, nullptr, &docs)) && docs)
        out = fs::path(docs) / L"Rockstar Games" / L"GTAV Enhanced" / L"Profiles";
    CoTaskMemFree(docs);
    return out;
}

void Remember(const std::wstring& folder) {
    fs::path list = fs::path(ExeFolder()) / L"menu-folders.txt";
    std::string line = Narrow(folder);
    {
        std::ifstream in(list, std::ios::binary);
        std::string have;
        while (std::getline(in, have)) {
            if (!have.empty() && have.back() == '\r') have.pop_back();
            if (_stricmp(have.c_str(), line.c_str()) == 0) return;
        }
    }
    std::ofstream out(list, std::ios::binary | std::ios::app);
    out << line << "\r\n";
}

bool MenuLoaded(DWORD pid, const Spec& s) { return RemoteModule(pid, s.run) || (s.solo && RemoteModule(pid, s.solo)); }

bool GdKeep(const std::wstring& name) {
    std::wstring low = name;
    for (wchar_t& c : low) c = (wchar_t)towlower(c);
    if (low.size() < 4 || low.compare(low.size() - 4, 4, L".dat") != 0) return false;
    return low.rfind(L"ccgamemanager", 0) == 0 || low.rfind(L"cclocallevels", 0) == 0;
}

}

const Spec kSubnautica{L"Subnautica.exe", L"Subnautica", L"fathom_sn1.dll", L"fathom_sn1.run.dll", "Subnautica", 264710, L"Subnautica", Sn1Saves};
const Spec kSonsOfTheForest{L"SonsOfTheForest.exe", L"Sons Of The Forest", L"fathom_sotf.dll", L"fathom_sotf.run.dll", "Sons of the Forest", 1326470,
                            L"SonsOfTheForest", SotfSaves};
const Spec kUltrakill{L"ULTRAKILL.exe", L"ULTRAKILL", L"fathom_ultrakill.dll", L"fathom_ultrakill.run.dll", "ULTRAKILL", 1229490, L"ULTRAKILL", UkSaves,
                      nullptr, nullptr, nullptr, false, L"fathom_ultrakill.dll"};
const Spec kGeometryDash{L"GeometryDash.exe", L"Geometry Dash", L"fathom_gd.dll", L"fathom_gd.run.dll", "Geometry Dash", 322170, L"GeometryDash", GdSaves,
                         GdKeep};
const Spec kBorderlands3{L"Borderlands3.exe", L"Borderlands 3\\OakGame\\Binaries\\Win64", L"fathom_bl3.dll", L"fathom_bl3.run.dll", "Borderlands 3", 397540,
                         L"Borderlands3", Bl3Saves};
const Spec kGtav{L"GTA5_Enhanced.exe", L"Grand Theft Auto V Enhanced", L"fathom_gtav.dll", L"fathom_gtav.run.dll", "Grand Theft Auto V", 3240220, L"GTAV",
                 GtavSaves, nullptr, GtavInstall, GtavMenu, true};
const Spec kCyberpunk{L"Cyberpunk2077.exe", L"Cyberpunk 2077\\bin\\x64", L"fathom_cyberpunk.dll", L"fathom_cyberpunk.run.dll", "Cyberpunk 2077", 1091500,
                      L"Cyberpunk2077", CyberpunkSaves};
const Spec kFnaf1{L"FiveNightsatFreddys.exe", L"Five Nights at Freddy's", L"fathom_fnaf1.dll", L"fathom_fnaf1.run.dll", "Five Nights at Freddy's", 319510,
                  L"FiveNightsAtFreddys", Fnaf1Saves, nullptr, nullptr, nullptr, false, nullptr, true};
const Spec kGorillaTag{L"Gorilla Tag.exe", L"Gorilla Tag", L"fathom_gorillatag.dll", L"fathom_gorillatag.run.dll", "Gorilla Tag", 1533390,
                       L"GorillaTag", GorillaTagSaves, nullptr, nullptr, GorillaTagMenu};
const Spec kThrillOfTheFight{L"totf_oculus.exe", L"The Thrill of the Fight", L"fathom_totf.dll", L"fathom_totf.run.dll", "The Thrill of the Fight", 494150,
                             L"TheThrillOfTheFight", ThrillOfTheFightSaves, nullptr, nullptr, ThrillOfTheFightMenu, false, nullptr, false,
                             L"The Thrill of the Fight.exe"};
const Spec kScheduleI{L"Schedule I.exe", L"Schedule I", L"fathom_schedule1.dll", L"fathom_schedule1.run.dll", "Schedule I", 3164500, L"ScheduleI", S1Saves,
                      nullptr, nullptr, ScheduleIMenu};
const Spec kCookieClicker{L"Cookie Clicker.exe", L"Cookie Clicker", L"fathom_cookieclicker.dll", L"fathom_cookieclicker.run.dll", "Cookie Clicker", 1454400,
                          L"CookieClicker", CookieClickerSaves};
const Spec kMinecraftBedrock{L"Minecraft.Windows.exe", L"Minecraft for Windows", L"fathom_mcbe.dll", L"fathom_mcbe.run.dll", "Minecraft: Bedrock Edition", 0,
                             L"MinecraftBedrock", MinecraftBedrockSaves, nullptr, nullptr, MinecraftBedrockMenu};
const Spec kTheForest{L"TheForest.exe", L"The Forest", L"fathom_theforest.dll", L"fathom_theforest.run.dll", "The Forest", 242760, L"TheForest",
                      TheForestSaves};

bool BattlEyeOn() {
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return true;
    bool on = false;
    PROCESSENTRY32W pe{sizeof(pe)};
    for (BOOL ok = Process32FirstW(snap, &pe); ok && !on; ok = Process32NextW(snap, &pe)) {
        std::wstring name = pe.szExeFile;
        for (wchar_t& c : name) c = (wchar_t)std::towlower(c);
        on = name.rfind(L"beservice", 0) == 0 || name == L"gta5_enhanced_be.exe" || name == L"gta5_be.exe";
    }
    CloseHandle(snap);
    return on;
}

inject::Paths Locate(const Spec& s) {
    inject::Paths p;
    p.win64 = SteamFolder(s);
    if (p.win64.empty() && s.install) p.win64 = s.install();
    if (p.win64.empty()) p.win64 = OtherFolder(s);
    if (p.win64.empty() && !(s.battleye && BattlEyeOn())) {
        DWORD pid = FindGame(s);
        if (pid) {
            std::wstring exe = ProcessPath(pid);
            if (!exe.empty()) p.win64 = fs::path(exe).parent_path().wstring();
        }
    }
    p.bundled = (fs::path(ExeFolder()) / s.dll).wstring();
    fs::path folder = s.menuFolder ? s.menuFolder() : p.win64.empty() ? fs::path() : fs::path(p.win64) / L"fathom";
    if (folder.empty()) return p;
    p.folder = folder.wstring();
    p.dll = (folder / s.dll).wstring();
    p.run = (folder / s.run).wstring();
    p.settings = (folder / L"settings.json").wstring();
    p.log = (folder / L"fathom.log").wstring();
    p.found = true;
    return p;
}

inject::GameState State(const Spec& s) {
    DWORD pid = FindGame(s);
    if (!pid) return inject::GameState::NotRunning;
    if (s.battleye && BattlEyeOn()) return inject::GameState::Running;
    return MenuLoaded(pid, s) ? inject::GameState::Injected : inject::GameState::Running;
}

bool HasScriptHook(const inject::Paths& p) {
    std::error_code ec;
    return (!p.folder.empty() && fs::exists(fs::path(p.folder) / L"ScriptHookV.dll", ec)) ||
           (!p.win64.empty() && fs::exists(fs::path(p.win64) / L"ScriptHookV.dll", ec));
}

bool HookReady(const inject::Paths& p, DWORD pid) {
    if (HasScriptHook(p) || RemoteModule(pid, L"ScriptHookV.dll")) return true;
    std::wstring exe = ProcessPath(pid);
    std::error_code ec;
    return !exe.empty() && fs::exists(fs::path(exe).parent_path() / L"ScriptHookV.dll", ec);
}

static std::string Store(const Spec& s) { return s.appId > 0 ? "Steam" : "the Xbox app"; }

std::string Inject(const Spec& s, const inject::Paths& p, bool& ok, const std::string& openKey, int* why) {
    ok = false;
    if (why) *why = 0;
    if (s.battleye && BattlEyeOn()) {
        if (why) *why = 3;
        return kBattlEyeText;
    }
    if (!p.found) return std::string(s.name) + " was not found";
    DWORD pid = FindGame(s);
    if (!pid) return "Start the game first";
    if (MenuLoaded(pid, s)) return "The menu is already running in the game";
    if (s.battleye && !HookReady(p, pid)) {
        if (why) *why = 9;
        return kScriptHookText;
    }

    std::error_code ec;
    fs::create_directories(p.folder, ec);
    Remember(p.folder);
    {
        std::wstring home = ExeFolder();
        std::ofstream h(fs::path(p.folder) / L"home.txt", std::ios::binary | std::ios::trunc);
        h.write((const char*)home.data(), (std::streamsize)(home.size() * sizeof(wchar_t)));
    }
    if (fs::exists(p.bundled, ec) && !SameFile(p.bundled, p.dll)) fs::copy_file(p.bundled, p.dll, fs::copy_options::overwrite_existing, ec);
    if (!fs::exists(p.dll, ec)) return Narrow(s.dll) + " is missing";
    fs::copy_file(p.dll, p.run, fs::copy_options::overwrite_existing, ec);
    if (ec) return "Could not prepare the menu file";

    uintptr_t rva = 0;
    if (s.x86) {
        rva = ExportRva(p.run, "FathomInject");
        if (!rva) return "The menu file could not be read";
    } else {
        HMODULE local = LoadLibraryExW(p.run.c_str(), nullptr, DONT_RESOLVE_DLL_REFERENCES);
        if (!local) return "The menu file could not be read";
        FARPROC entry = GetProcAddress(local, "FathomInject");
        rva = entry ? (uintptr_t)entry - (uintptr_t)local : 0;
        FreeLibrary(local);
        if (!entry) return "The menu file is outdated";
    }

    HANDLE proc = OpenProcess(PROCESS_CREATE_THREAD | PROCESS_QUERY_INFORMATION | PROCESS_VM_OPERATION | PROCESS_VM_WRITE |
                                  PROCESS_VM_READ,
                              FALSE, pid);
    if (!proc) return "No access to the game process";
    if (Is64Bit(proc) == s.x86) {
        CloseHandle(proc);
        return s.x86 ? "This is not " + std::string(s.name) + ". Start the game from " + Store(s) : "Start the 64-bit " + std::string(s.name) + " from " + Store(s);
    }
    void* loadLib = (void*)GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "LoadLibraryW");
    if (s.x86) {
        uintptr_t k32 = RemoteKernel32x86(pid);
        uint32_t at = ExportRva(Wow64Kernel32(), "LoadLibraryW");
        loadLib = k32 && at ? (void*)(k32 + at) : nullptr;
        if (!loadLib) {
            CloseHandle(proc);
            return "The game is not ready yet. Try again in a moment";
        }
    }
    size_t bytes = (p.run.size() + 1) * sizeof(wchar_t);
    void* mem = VirtualAllocEx(proc, nullptr, bytes, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    std::string result;
    DWORD code = 0;
    if (!mem || !WriteProcessMemory(proc, mem, p.run.c_str(), bytes, nullptr)) {
        result = "Could not write into the game";
    } else {
        if (!RunRemote(proc, loadLib, mem, code, 15000)) {
            result = "The game did not respond";
        } else {
            uintptr_t base = RemoteModule(pid, s.run);
            if (!base) {
                result = "The game refused to load the menu";
            } else if (!RunRemote(proc, (void*)(base + rva), nullptr, code, 5000) || code == 0) {
                result = "The menu did not start";
            } else if (code == 3) {
                if (why) *why = 3;
                result = kBattlEyeText;
            } else if (code == 5) {
                if (why) *why = 5;
                result = kScriptHookText;
            } else if (code == 4) {
                result = "This is not " + std::string(s.name) + ". Start the game from " + Store(s);
            } else if (code == 6) {
                result = "This " + std::string(s.name) + " version is newer than this Fathom. Wait for a Fathom update.";
            } else if (code == 7) {
                result = "Wait until the game window is open and press Inject again";
            } else {
                ok = true;
                if (code == 2 && s.solo && !s.x86) {
                    DWORD freed = 0;
                    RunRemote(proc, (void*)GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "FreeLibrary"), (void*)base, freed, 5000);
                }
                result = code == 2 ? "The menu was already running" : "Injected. Press " + openKey + " in the game";
            }
        }
    }
    if (mem) VirtualFreeEx(proc, mem, 0, MEM_RELEASE);
    CloseHandle(proc);
    return result;
}

std::string BackupSaves(const Spec& s, const inject::Paths& p) {
    try {
        if (!p.found) return {};
        fs::path src = s.saves(p);
        if (src.empty() || !fs::exists(src)) return {};
        fs::path root = fs::path(ExeFolder()) / L"save-backups";
        SYSTEMTIME t;
        GetLocalTime(&t);
        wchar_t stamp[64];
        swprintf_s(stamp, L"%s_%04d-%02d-%02d_%02d-%02d-%02d", s.backupName, t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond);
        fs::path dst = root / stamp / src.filename();
        if (fs::is_regular_file(src)) {
            fs::create_directories(root / stamp);
            fs::copy_file(src, dst, fs::copy_options::overwrite_existing);
            return Narrow((root / stamp).wstring());
        }
        fs::create_directories(dst);
        if (s.keep) {
            int copied = 0;
            for (const auto& e : fs::directory_iterator(src)) {
                if (!e.is_regular_file() || !s.keep(e.path().filename().wstring())) continue;
                fs::copy_file(e.path(), dst / e.path().filename(), fs::copy_options::overwrite_existing);
                ++copied;
            }
            if (!copied) {
                std::error_code ec;
                fs::remove_all(root / stamp, ec);
                return {};
            }
        } else {
            CopySaves(src, dst);
        }
        return Narrow((root / stamp).wstring());
    } catch (...) {
        return {};
    }
}

}
