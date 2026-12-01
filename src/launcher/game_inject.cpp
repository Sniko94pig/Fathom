#include "launcher/game_inject.h"
#include "launcher/games.h"
#include <windows.h>
#include <shellapi.h>
#include <shlobj.h>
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

DWORD FindGame(const Spec& s) {
    DWORD pid = 0;
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return 0;
    PROCESSENTRY32W pe{sizeof(pe)};
    for (BOOL ok = Process32FirstW(snap, &pe); ok; ok = Process32NextW(snap, &pe))
        if (_wcsicmp(pe.szExeFile, s.exe) == 0) {
            pid = pe.th32ProcessID;
            break;
        }
    CloseHandle(snap);
    return pid;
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
        if (fs::exists(dir / s.exe, ec)) return dir.wstring();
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
        if (fs::exists(root / s.exe, ec)) return root.wstring();
        fs::recursive_directory_iterator it(root, fs::directory_options::skip_permission_denied, ec), end;
        for (; !ec && it != end; it.increment(ec)) {
            std::error_code dc;
            if (it->is_directory(dc)) {
                if (it.depth() >= 4) it.disable_recursion_pending();
                continue;
            }
            if (_wcsicmp(it->path().filename().c_str(), s.exe) == 0) return it->path().parent_path().wstring();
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

fs::path UkSaves(const inject::Paths& p) { return fs::path(p.win64) / L"Saves"; }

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
const char* const kScriptHookText = "Press Open download page and download Script Hook V from dev-c.com, then press Inject again. Fathom takes ScriptHookV.dll from your Downloads folder by itself.";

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

std::string InstallFrom(const fs::path& downloads, const inject::Paths& p, bool& ok, bool* found) {
    ok = false;
    if (found) *found = false;
    if (p.folder.empty()) return "The menu folder was not found";
    std::error_code ec;
    if (downloads.empty() || !fs::is_directory(downloads, ec)) return "Your Downloads folder was not found";
    std::vector<HookFile> files;
    size_t budget = 20000;
    FindHooks(downloads, 0, budget, files);
    if (files.empty()) return "No Script Hook V download was found in your Downloads folder";
    if (found) *found = true;
    std::stable_sort(files.begin(), files.end(), [](const HookFile& a, const HookFile& b) { return a.time > b.time; });
    std::string why;
    std::vector<uint8_t> dll;
    fs::path from;
    for (const HookFile& h : files) {
        std::vector<uint8_t> raw;
        std::string reason;
        dll.clear();
        std::wstring ext = h.path.extension().wstring();
        for (wchar_t& c : ext) c = (wchar_t)towlower(c);
        if (!ReadFileBytes(h.path, raw)) {
            reason = "The Script Hook V download could not be read";
        } else if (ext == L".zip") {
            if (!DllFromZip(raw, dll)) reason = "ScriptHookV.dll was not found in " + Narrow(h.path.filename().wstring());
        } else {
            dll.swap(raw);
        }
        if (reason.empty() && !LooksLikeDll(dll)) reason = "The Script Hook V download is damaged, download it again";
        if (reason.empty()) {
            from = h.path;
            break;
        }
        if (why.empty()) why = reason;
    }
    if (from.empty()) return why;
    fs::create_directories(p.folder, ec);
    fs::path target = fs::path(p.folder) / L"ScriptHookV.dll";
    fs::path temp = fs::path(p.folder) / L"ScriptHookV.dll.part";
    bool written = false;
    {
        std::ofstream f(temp, std::ios::binary | std::ios::trunc);
        if (f) {
            f.write((const char*)dll.data(), (std::streamsize)dll.size());
            f.close();
            written = !f.fail();
        }
    }
    if (written) written = fs::file_size(temp, ec) == dll.size() && !ec;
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
    return "Script Hook V added from " + Narrow(from.filename().wstring());
}

std::wstring GtavInstall() { return launcher::RockstarFolder("gtav"); }

fs::path GtavMenu() {
    PWSTR local = nullptr;
    fs::path out;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &local)) && local)
        out = fs::path(local) / L"Fathom" / L"Grand Theft Auto V";
    CoTaskMemFree(local);
    return out;
}

fs::path CyberpunkSaves(const inject::Paths&) {
    PWSTR saved = nullptr;
    fs::path out;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_SavedGames, 0, nullptr, &saved)) && saved)
        out = fs::path(saved) / L"CD Projekt Red" / L"Cyberpunk 2077";
    CoTaskMemFree(saved);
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

std::string InstallScriptHook(const inject::Paths& p, bool& ok, bool* found) {
    return InstallFrom(DownloadsFolder(), p, ok, found);
}

bool HookReady(const inject::Paths& p, DWORD pid) {
    if (HasScriptHook(p) || RemoteModule(pid, L"ScriptHookV.dll")) return true;
    std::wstring exe = ProcessPath(pid);
    std::error_code ec;
    return !exe.empty() && fs::exists(fs::path(exe).parent_path() / L"ScriptHookV.dll", ec);
}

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
    bool added = false;
    if (s.battleye && !HookReady(p, pid)) {
        bool found = false;
        std::string said = InstallScriptHook(p, added, &found);
        if (!added) {
            if (why) *why = 5;
            return found ? said + ". " + kScriptHookText : std::string(kScriptHookText);
        }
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

    HMODULE local = LoadLibraryExW(p.run.c_str(), nullptr, DONT_RESOLVE_DLL_REFERENCES);
    if (!local) return "The menu file could not be read";
    FARPROC entry = GetProcAddress(local, "FathomInject");
    uintptr_t rva = entry ? (uintptr_t)entry - (uintptr_t)local : 0;
    FreeLibrary(local);
    if (!entry) return "The menu file is outdated";

    HANDLE proc = OpenProcess(PROCESS_CREATE_THREAD | PROCESS_QUERY_INFORMATION | PROCESS_VM_OPERATION | PROCESS_VM_WRITE |
                                  PROCESS_VM_READ,
                              FALSE, pid);
    if (!proc) return "No access to the game process";
    if (!Is64Bit(proc)) {
        CloseHandle(proc);
        return "Start the 64-bit " + std::string(s.name) + " from Steam";
    }
    size_t bytes = (p.run.size() + 1) * sizeof(wchar_t);
    void* mem = VirtualAllocEx(proc, nullptr, bytes, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    std::string result;
    DWORD code = 0;
    if (!mem || !WriteProcessMemory(proc, mem, p.run.c_str(), bytes, nullptr)) {
        result = "Could not write into the game";
    } else {
        void* loadLib = (void*)GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "LoadLibraryW");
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
                result = "This is not " + std::string(s.name) + ". Start the game from Steam";
            } else if (code == 6) {
                result = "This " + std::string(s.name) + " version is newer than this Fathom. Wait for a Fathom update.";
            } else {
                ok = true;
                if (code == 2 && s.solo) {
                    DWORD freed = 0;
                    RunRemote(proc, (void*)GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "FreeLibrary"), (void*)base, freed, 5000);
                }
                result = code == 2 ? "The menu was already running" : "Injected. Press " + openKey + " in the game";
                if (added) result = "Script Hook V added from Downloads. " + result;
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
            fs::copy(src, dst, fs::copy_options::recursive | fs::copy_options::overwrite_existing);
        }
        return Narrow((root / stamp).wstring());
    } catch (...) {
        return {};
    }
}

}
