#include <windows.h>
#include <objbase.h>
#include <shellapi.h>
#include <shlobj.h>
#include <shobjidl.h>
#include <tlhelp32.h>
#include "../common/release_files.h"
#include <nlohmann/json.hpp>
#include <algorithm>
namespace Gdiplus {
using std::max;
using std::min;
}
#include <gdiplus.h>
#include <atomic>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <mutex>
#include <regex>
#include <string>
#include <thread>
#include <vector>

namespace fs = std::filesystem;

namespace {

const wchar_t* kLatest = L"https://github.com/Sniko94pig/Fathom/releases/latest/download/";
const wchar_t* kTagged = L"https://github.com/Sniko94pig/Fathom/releases/download/v";
const wchar_t* kManifest = L"fathom-release.txt";
const auto& kFiles = fathomsign::kInstallFiles;
const wchar_t* kKey = L"Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\Fathom";
const wchar_t* kUninstaller = L"Uninstall Fathom.exe";
const wchar_t* kSetup = L"FathomSetup.exe";
const wchar_t* kGameExes[] = {L"Subnautica2-Win64-Shipping.exe", L"Subnautica.exe", L"SonsOfTheForest.exe", L"ULTRAKILL.exe", L"GeometryDash.exe", L"Borderlands3.exe",
                              L"GTA5_Enhanced.exe", L"Cyberpunk2077.exe", L"FiveNightsatFreddys.exe", L"Gorilla Tag.exe", L"totf_oculus.exe",
                              L"The Thrill of the Fight.exe", L"Schedule I.exe", L"Cookie Clicker.exe", L"Minecraft.Windows.exe", L"TheForest.exe"};
const wchar_t* kSteamMenus[] = {L"Subnautica2/Subnautica2/Binaries/Win64", L"Subnautica", L"Sons Of The Forest", L"ULTRAKILL", L"Geometry Dash",
                                L"Borderlands 3/OakGame/Binaries/Win64", L"Cyberpunk 2077/bin/x64", L"Cookie Clicker", L"The Forest"};
const wchar_t* kMenuList = L"menu-folders.txt";
const wchar_t* kLocalMenus[] = {L"Grand Theft Auto V", L"Gorilla Tag", L"The Thrill of the Fight", L"Schedule I"};
const UINT WM_REFRESH = WM_APP + 1;
const int ID_MAIN = 101, ID_SECOND = 102, ID_CHECK = 103;

enum class Mode { Install, Uninstall };
enum Stage { Ready, Working, Done, Failed };

struct Options {
    Mode mode = Mode::Install;
    bool quiet = false, shortcut = true, registry = true, relaunched = false, update = false;
    std::wstring dir, log, snapshot, version;
} opt;

HWND wnd = nullptr, btnMain = nullptr, btnSecond = nullptr, btnCheck = nullptr;
HFONT fTitle = nullptr, fStatus = nullptr, fBody = nullptr, fButton = nullptr;
float scale = 1.0f;
std::atomic<int> stage{Ready};
std::atomic<float> progress{0.0f};
std::mutex textLock;
std::wstring status, detail;
bool removeGameData = false;
bool alreadyInstalled = false;
std::thread worker;

const COLORREF cBg = RGB(12, 12, 15), cText = RGB(246, 246, 248), cDim = RGB(143, 143, 156), cAccent = RGB(255, 70, 85),
               cAccentText = RGB(255, 255, 255), cGhost = RGB(29, 29, 36), cTrack = RGB(42, 42, 51), cLine = RGB(48, 48, 58);

int S(int v) { return (int)(v * scale + 0.5f); }

std::wstring Wide(const std::string& s) {
    int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), nullptr, 0);
    std::wstring w(n, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), w.data(), n);
    return w;
}

std::string Narrow(const std::wstring& w) {
    int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), nullptr, 0, nullptr, nullptr);
    std::string s(n, '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), s.data(), n, nullptr, nullptr);
    return s;
}

void Log(const std::wstring& line) {
    if (opt.log.empty()) return;
    std::ofstream out(fs::path(opt.log), std::ios::app | std::ios::binary);
    int n = WideCharToMultiByte(CP_UTF8, 0, line.c_str(), (int)line.size(), nullptr, 0, nullptr, nullptr);
    std::string s(n, '\0');
    WideCharToMultiByte(CP_UTF8, 0, line.c_str(), (int)line.size(), s.data(), n, nullptr, nullptr);
    out << s << "\r\n";
}

void Show(int st, const std::wstring& s, const std::wstring& d) {
    {
        std::lock_guard<std::mutex> g(textLock);
        status = s;
        detail = d;
    }
    stage = st;
    Log(s + L" - " + d);
    if (wnd) PostMessageW(wnd, WM_REFRESH, 0, 0);
}

std::wstring Known(REFKNOWNFOLDERID id) {
    PWSTR p = nullptr;
    std::wstring out;
    if (SUCCEEDED(SHGetKnownFolderPath(id, 0, nullptr, &p)) && p) out = p;
    if (p) CoTaskMemFree(p);
    return out;
}

std::wstring SelfPath() {
    wchar_t buf[MAX_PATH * 2];
    DWORD n = GetModuleFileNameW(nullptr, buf, MAX_PATH * 2);
    return std::wstring(buf, n);
}

bool Running(const wchar_t* exe) {
    bool found = false;
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return false;
    PROCESSENTRY32W pe{sizeof(pe)};
    for (BOOL ok = Process32FirstW(snap, &pe); ok && !found; ok = Process32NextW(snap, &pe)) {
        if (_wcsicmp(pe.szExeFile, exe) != 0 || pe.th32ProcessID == GetCurrentProcessId()) continue;
        found = true;
    }
    CloseHandle(snap);
    return found;
}

std::vector<fs::path> SteamLibraries() {
    HKEY key;
    wchar_t steam[MAX_PATH] = {};
    DWORD size = sizeof(steam);
    if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\Valve\\Steam", 0, KEY_READ, &key) == ERROR_SUCCESS) {
        RegQueryValueExW(key, L"SteamPath", nullptr, nullptr, (BYTE*)steam, &size);
        steam[MAX_PATH - 1] = 0;
        RegCloseKey(key);
    }
    std::vector<fs::path> libs;
    if (steam[0]) {
        libs.push_back(steam);
        std::ifstream vdf(fs::path(steam) / L"steamapps" / L"libraryfolders.vdf");
        std::string line;
        std::regex re("\"path\"\\s+\"([^\"]+)\"");
        while (std::getline(vdf, line)) {
            std::smatch m;
            if (!std::regex_search(line, m, re)) continue;
            std::string p = m[1].str(), clean;
            for (size_t i = 0; i < p.size(); ++i) {
                if (p[i] == '\\' && i + 1 < p.size() && p[i + 1] == '\\') ++i;
                clean.push_back(p[i]);
            }
            int n = MultiByteToWideChar(CP_UTF8, 0, clean.c_str(), (int)clean.size(), nullptr, 0);
            std::wstring w(n, L'\0');
            MultiByteToWideChar(CP_UTF8, 0, clean.c_str(), (int)clean.size(), w.data(), n);
            libs.push_back(w);
        }
    }
    return libs;
}

bool IsMenuFolder(const fs::path& f) {
    std::error_code ec;
    std::wstring name = f.filename().wstring();
    bool local = false;
    for (const wchar_t* m : kLocalMenus) local = local || _wcsicmp(name.c_str(), m) == 0;
    if (_wcsicmp(name.c_str(), L"fathom") != 0 && !local) return false;
    if (local) {
        std::wstring appData = Known(FOLDERID_LocalAppData);
        if (appData.empty() || !fs::equivalent(f.parent_path(), fs::path(appData) / L"Fathom", ec)) return false;
    }
    if (!fs::is_directory(f, ec)) return false;
    for (const wchar_t* n : {L"home.txt", L"settings.json", L"fathom.log", L"mods", L"native", L"The Thrill of the Fight save.reg"})
        if (fs::exists(f / n, ec)) return true;
    for (auto it = fs::directory_iterator(f, ec); !ec && it != fs::directory_iterator(); it.increment(ec))
        if (_wcsnicmp(it->path().filename().c_str(), L"fathom", 6) == 0) return true;
    return false;
}

std::vector<fs::path> MenuFolders(const fs::path& dir) {
    std::vector<fs::path> out;
    auto add = [&](const fs::path& f) {
        std::error_code ec;
        if (!IsMenuFolder(f)) return;
        for (const fs::path& o : out)
            if (fs::equivalent(o, f, ec)) return;
        out.push_back(f);
    };
    for (const fs::path& lib : SteamLibraries())
        for (const wchar_t* g : kSteamMenus) add(lib / L"steamapps" / L"common" / g / L"fathom");
    std::wstring local = Known(FOLDERID_LocalAppData);
    if (!local.empty())
        for (const wchar_t* m : kLocalMenus) add(fs::path(local) / L"Fathom" / m);
    std::wstring roaming = Known(FOLDERID_RoamingAppData);
    if (!roaming.empty()) {
        add(fs::path(roaming) / L".minecraft" / L"fathom");
        add(fs::path(roaming) / L"Minecraft Bedrock" / L"fathom");
    }
    std::ifstream list(dir / kMenuList, std::ios::binary);
    std::string line;
    while (std::getline(list, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty()) continue;
        int n = MultiByteToWideChar(CP_UTF8, 0, line.c_str(), (int)line.size(), nullptr, 0);
        std::wstring w(n, L'\0');
        MultiByteToWideChar(CP_UTF8, 0, line.c_str(), (int)line.size(), w.data(), n);
        add(fs::path(w));
    }
    return out;
}

bool FathomFolder(const fs::path& dir) {
    std::error_code ec;
    for (const wchar_t* f : kFiles)
        if (fs::exists(dir / f, ec)) return true;
    wchar_t buf[MAX_PATH * 2] = {};
    DWORD size = sizeof(buf);
    if (RegGetValueW(HKEY_CURRENT_USER, kKey, L"InstallLocation", RRF_RT_REG_SZ, nullptr, buf, &size) != ERROR_SUCCESS || !buf[0]) return false;
    return fs::equivalent(fs::path(buf), dir, ec);
}

bool KeepInMenu(const fs::path& p) {
    std::wstring n = p.filename().wstring();
    for (const wchar_t* k : {L"save_backup", L"save-backups", L"world-backups", L"macros"})
        if (_wcsicmp(n.c_str(), k) == 0) {
            std::error_code ec;
            return !(fs::is_directory(p, ec) && fs::is_empty(p, ec));
        }
    return false;
}

bool ClearMenuFolder(const fs::path& f) {
    std::error_code ec;
    std::vector<fs::path> items;
    for (auto it = fs::directory_iterator(f, ec); !ec && it != fs::directory_iterator(); it.increment(ec)) items.push_back(it->path());
    if (ec) return false;
    bool ok = true;
    for (const fs::path& p : items) {
        if (KeepInMenu(p)) continue;
        std::error_code re;
        fs::remove_all(p, re);
        if (re) ok = false;
    }
    std::error_code ee;
    if (fs::is_empty(f, ee)) fs::remove(f, ee);
    return ok;
}

void TrimOldBuilds(const fs::path& root, size_t keep, uint64_t room) {
    std::error_code ec;
    std::vector<fs::path> builds;
    for (auto it = fs::directory_iterator(root, ec); !ec && it != fs::directory_iterator(); it.increment(ec)) {
        std::error_code de;
        std::wstring n = it->path().filename().wstring();
        if (it->is_directory(de) && n.size() == 19 && n[4] == L'-' && n[7] == L'-' && n[10] == L'_' && n[13] == L'-' && n[16] == L'-')
            builds.push_back(it->path());
    }
    std::sort(builds.rbegin(), builds.rend());
    uint64_t used = 0;
    for (size_t i = 0; i < builds.size(); ++i) {
        std::error_code re;
        for (auto it = fs::directory_iterator(builds[i], re); !re && it != fs::directory_iterator(); it.increment(re)) {
            std::error_code fe;
            uintmax_t size = it->file_size(fe);
            if (!fe) used += size;
        }
        if (i == 0 || (i < keep && used <= room)) continue;
        fs::remove_all(builds[i], re);
        if (re) Log(L"could not remove the old build " + builds[i].wstring());
    }
}

bool UsedMenu(const std::vector<fs::path>& menus, const wchar_t* file) {
    std::error_code ec;
    for (const fs::path& m : menus) {
        if (fs::exists(m / file, ec)) return true;
        for (auto it = fs::directory_iterator(m / L"mods", ec); !ec && it != fs::directory_iterator(); it.increment(ec)) {
            std::error_code fe;
            if (fs::exists(it->path() / file, fe)) return true;
        }
    }
    return false;
}

std::wstring Megabytes(uint64_t bytes) {
    uint64_t mb = (bytes + 500000) / 1000000;
    return mb ? std::to_wstring(mb) + L" MB" : L"less than 1 MB";
}

bool Replace(const fs::path& from, const fs::path& to) {
    for (int i = 0; i < 30; ++i) {
        if (MoveFileExW(from.c_str(), to.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_COPY_ALLOWED)) return true;
        Sleep(100);
    }
    return false;
}

bool RemoveFile(const fs::path& file) {
    std::error_code ec;
    for (int i = 0; i < 50; ++i) {
        if (!fs::exists(file, ec)) return true;
        if (DeleteFileW(file.c_str())) return true;
        Sleep(100);
    }
    return !fs::exists(file, ec);
}

bool MakeShortcut(const fs::path& target, const fs::path& link) {
    IShellLinkW* sl = nullptr;
    if (FAILED(CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_IShellLinkW, (void**)&sl)) || !sl) return false;
    sl->SetPath(target.c_str());
    sl->SetWorkingDirectory(target.parent_path().c_str());
    sl->SetIconLocation(target.c_str(), 0);
    sl->SetDescription(L"Fathom universal mod menu");
    IPersistFile* pf = nullptr;
    bool ok = SUCCEEDED(sl->QueryInterface(IID_IPersistFile, (void**)&pf)) && pf && SUCCEEDED(pf->Save(link.c_str(), TRUE));
    if (pf) pf->Release();
    sl->Release();
    return ok;
}

void RefreshIcons(const fs::path& dir, const fs::path& link) {
    for (const fs::path& p : {dir / L"Fathom.exe", dir / kUninstaller, dir / kSetup, link})
        if (!p.empty()) SHChangeNotify(SHCNE_UPDATEITEM, SHCNF_PATHW | SHCNF_FLUSHNOWAIT, p.c_str(), nullptr);
    SHChangeNotify(SHCNE_UPDATEDIR, SHCNF_PATHW | SHCNF_FLUSHNOWAIT, dir.c_str(), nullptr);
    SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST | SHCNF_FLUSHNOWAIT, nullptr, nullptr);
}

std::wstring ShortcutTarget(const fs::path& link) {
    IShellLinkW* sl = nullptr;
    if (FAILED(CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_IShellLinkW, (void**)&sl)) || !sl) return {};
    std::wstring out;
    IPersistFile* pf = nullptr;
    if (SUCCEEDED(sl->QueryInterface(IID_IPersistFile, (void**)&pf)) && pf && SUCCEEDED(pf->Load(link.c_str(), STGM_READ))) {
        wchar_t buf[MAX_PATH * 2] = {};
        if (SUCCEEDED(sl->GetPath(buf, MAX_PATH * 2, nullptr, 0))) out = buf;
    }
    if (pf) pf->Release();
    sl->Release();
    return out;
}

void SetValue(HKEY k, const wchar_t* name, const std::wstring& v) {
    RegSetValueExW(k, name, 0, REG_SZ, (const BYTE*)v.c_str(), (DWORD)((v.size() + 1) * sizeof(wchar_t)));
}

void SetValue(HKEY k, const wchar_t* name, DWORD v) { RegSetValueExW(k, name, 0, REG_DWORD, (const BYTE*)&v, sizeof(v)); }

bool Register(const fs::path& dir) {
    HKEY k;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, kKey, 0, nullptr, 0, KEY_WRITE, nullptr, &k, nullptr) != ERROR_SUCCESS) return false;
    DWORD kb = 0;
    std::error_code ec;
    for (const wchar_t* f : kFiles) {
        uintmax_t size = fs::file_size(dir / f, ec);
        if (!ec) kb += (DWORD)(size / 1024);
    }
    SetValue(k, L"DisplayName", L"Fathom");
    SetValue(k, L"DisplayIcon", (dir / L"Fathom.exe").wstring());
    SetValue(k, L"UninstallString", L"\"" + (dir / kUninstaller).wstring() + L"\"");
    SetValue(k, L"InstallLocation", dir.wstring());
    SetValue(k, L"Publisher", L"Sniko94pig");
    SetValue(k, L"URLInfoAbout", L"https://github.com/Sniko94pig/Fathom");
    SetValue(k, L"NoModify", 1);
    SetValue(k, L"NoRepair", 1);
    SetValue(k, L"EstimatedSize", kb);
    RegCloseKey(k);
    return true;
}

bool FetchText(const std::wstring& url, std::string& text) {
    fathomsign::Bytes data;
    bool answered = false;
    fathomsign::DownloadAgain(url, data, 8u << 20, nullptr, answered);
    text.assign(data.begin(), data.end());
    return !text.empty();
}

std::wstring NewestSigned() {
    std::string body;
    if (!FetchText(L"https://api.github.com/repos/Sniko94pig/Fathom/releases?per_page=30", body)) return {};
    nlohmann::json j = nlohmann::json::parse(body, nullptr, false);
    if (!j.is_array()) return {};
    auto flag = [](const nlohmann::json& r, const char* key) {
        auto it = r.find(key);
        return it != r.end() && it->is_boolean() && it->get<bool>();
    };
    for (const nlohmann::json& r : j) {
        if (!r.is_object() || flag(r, "prerelease") || flag(r, "draft")) continue;
        auto tag = r.find("tag_name");
        auto assets = r.find("assets");
        if (tag == r.end() || !tag->is_string() || assets == r.end() || !assets->is_array()) continue;
        std::string t = tag->get<std::string>();
        if (t.size() < 2 || t[0] != 'v' || t.find_first_not_of("0123456789.", 1) != std::string::npos) continue;
        for (const nlohmann::json& a : *assets) {
            auto name = a.is_object() ? a.find("name") : a.end();
            if (a.is_object() && name != a.end() && name->is_string() && name->get<std::string>() == "fathom-release.txt") return Wide(t.substr(1));
        }
    }
    return {};
}

bool ReadRelease(const std::wstring& version, std::string& text, fathomsign::Release& release) {
    std::wstring url = version.empty() ? std::wstring(kLatest) + kManifest : std::wstring(kTagged) + version + L"/" + kManifest;
    return FetchText(url, text) && fathomsign::Verify(text, release);
}

bool Writable(const fs::path& file, DWORD& err) {
    std::error_code ec;
    if (!fs::exists(file, ec)) return true;
    for (int i = 0; i < 30; ++i) {
        HANDLE h = CreateFileW(file.c_str(), GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr);
        if (h != INVALID_HANDLE_VALUE) {
            CloseHandle(h);
            return true;
        }
        err = GetLastError();
        Sleep(100);
    }
    return false;
}

struct Change {
    const wchar_t* file;
    std::string sha;
    uint64_t bytes = 0;
};

bool Install() {
    fs::path dir = opt.dir;
    std::error_code ec;
    if (opt.update) {
        Show(Working, L"Updating Fathom...", L"Waiting for Fathom to close");
        for (int i = 0; i < 150 && Running(L"Fathom.exe"); ++i) Sleep(100);
    }
    if (Running(L"Fathom.exe")) {
        Show(Failed, L"Close Fathom first", L"Fathom is open. Close it, then press Try again.");
        return false;
    }
    fs::create_directories(dir, ec);
    if (!fs::is_directory(dir, ec)) {
        Show(Failed, L"Could not make the folder", dir.wstring());
        return false;
    }
    fathomsign::Release release;
    std::string list;
    const bool first = !fs::exists(dir / L"Fathom.exe", ec);
    Show(Working, first ? L"Downloading Fathom..." : L"Updating Fathom...", L"Getting the list of Fathom files from GitHub");
    bool listed = ReadRelease(opt.version, list, release);
    bool older = false;
    if (!listed && opt.version.empty()) {
        std::wstring signedVersion = NewestSigned();
        if (!signedVersion.empty()) {
            listed = ReadRelease(signedVersion, list, release);
            older = listed;
            if (listed) Log(L"the newest release has no valid signed file list, using " + signedVersion);
        }
    }
    if (!listed) {
        Show(Failed, L"Fathom's files could not be checked",
             L"Either the download did not work or the files on GitHub are not signed by Fathom, so nothing was installed. Check your internet connection and press Try again. If it keeps failing, ask on the Fathom Discord.");
        return false;
    }
    Log(L"installing version " + Wide(release.version));

    const bool known = fs::exists(dir / kManifest, ec);
    const std::vector<fs::path> menus = known || first ? std::vector<fs::path>() : MenuFolders(dir);
    const bool whole = !release.files.count(fathomsign::PackName(Narrow(kFiles[0])));
    std::vector<const wchar_t*> wanted{kFiles[0]}, unused;
    for (const wchar_t* f : kFiles) {
        if (f == kFiles[0] || (!whole && !fs::exists(dir / f, ec))) continue;
        if (whole || known || UsedMenu(menus, f)) wanted.push_back(f);
        else unused.push_back(f);
    }
    for (const wchar_t* f : wanted)
        if (!release.files.count(Narrow(f))) {
            Show(Failed, L"Fathom's files could not be checked", std::wstring(f) + L" is missing from the signed file list, so nothing was installed.");
            return false;
        }
    Show(Working, first ? L"Downloading Fathom..." : L"Updating Fathom...", L"Looking for the files that changed");
    std::vector<Change> changed;
    uint64_t bytes = 0;
    for (const wchar_t* f : wanted) {
        const fathomsign::Entry& entry = release.files[Narrow(f)];
        Change c{f};
        uint64_t size = 0;
        if (!fathomsign::HashFile(dir / f, c.sha, size)) c.sha.clear();
        if (c.sha == entry.sha && size == entry.size) continue;
        c.bytes = fathomsign::Sources(release, Narrow(f), c.sha).front().entry.size;
        bytes += c.bytes;
        changed.push_back(c);
    }
    Log(std::to_wstring(changed.size()) + L" of " + std::to_wstring(wanted.size()) + L" files to download, " + std::to_wstring(bytes / 1000) + L" KB");
    for (const wchar_t* f : unused) Log(std::wstring(f) + L" is not used by a game on this PC");
    auto dropParts = [&] {
        for (const wchar_t* f : kFiles) {
            std::error_code de;
            fs::remove(dir / (std::wstring(f) + L".download"), de);
        }
    };
    for (const Change& c : changed) {
        DWORD err = 0;
        if (Writable(dir / c.file, err)) continue;
        Log(L"cannot write " + (dir / c.file).wstring() + L", error " + std::to_wstring(err));
        Show(Failed, L"Could not replace the old files",
             std::wstring(c.file) + (err == ERROR_ACCESS_DENIED ? L" is read-only or protected. Check that the Fathom folder and its files aren't read-only, then press Try again."
                                                                : L" is in use by another program. Close Fathom and anything else that has it open, then press Try again."));
        return false;
    }
    if (!changed.empty()) Show(Working, first ? L"Downloading Fathom..." : L"Updating Fathom...", Megabytes(bytes) + L" to download");
    enum Trouble { None, Unreached, Mismatch, Unsaved };
    std::atomic<int> trouble{None};
    std::atomic<size_t> next{0};
    std::mutex sumLock;
    std::vector<uint64_t> done(changed.size());
    std::wstring bad;
    auto fetch = [&] {
        for (size_t i = next++; i < changed.size() && trouble == None; i = next++) {
            const Change& c = changed[i];
            fathomsign::Bytes data;
            bool reached = false;
            bool ok = fathomsign::GetFile(release, Narrow(c.file), dir / c.file, c.sha, data,
                                          [&](uint64_t n, uint64_t all) {
                                              std::lock_guard<std::mutex> g(sumLock);
                                              done[i] = (uint64_t)((double)n / (double)std::max<uint64_t>(all, 1) * (double)c.bytes);
                                              uint64_t sum = 0;
                                              for (uint64_t v : done) sum += v;
                                              float now = (float)((double)sum / (double)std::max<uint64_t>(bytes, 1));
                                              if (now > progress + 0.004f) {
                                                  progress = now;
                                                  if (wnd) PostMessageW(wnd, WM_REFRESH, 0, 0);
                                              }
                                              return trouble == None;
                                          },
                                          &reached);
            int now = !ok ? (reached ? Mismatch : Unreached) : fathomsign::WriteBytes(dir / (std::wstring(c.file) + L".download"), data) ? None : Unsaved;
            if (now == None) continue;
            std::lock_guard<std::mutex> g(sumLock);
            if (trouble != None) return;
            trouble = now;
            bad = c.file;
        }
    };
    std::vector<std::thread> crew;
    for (size_t i = 1; i < std::min<size_t>(changed.size(), 6); ++i) crew.emplace_back(fetch);
    fetch();
    for (std::thread& t : crew) t.join();
    if (trouble != None) {
        dropParts();
        Log(L"stopped at " + bad);
        if (trouble == Mismatch) Show(Failed, L"A download did not match", bad + L" is not the file Fathom signed, so nothing was installed. Press Try again.");
        else if (trouble == Unsaved) Show(Failed, L"Could not save the download", L"Check that your disk is not full, then press Try again.");
        else Show(Failed, L"The download did not work", L"Check your internet connection and press Try again. If it keeps failing, GitHub may be down for a moment.");
        return false;
    }
    progress = 1.0f;
    Show(Working, L"Setting up...", L"Putting the files in place");
    fs::create_directories(dir / L"save-backups", ec);
    if (!changed.empty() && !first) {
        SYSTEMTIME t;
        GetLocalTime(&t);
        wchar_t stamp[64];
        swprintf_s(stamp, L"%04d-%02d-%02d_%02d-%02d-%02d", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond);
        fs::path keep = dir / L"old-builds" / stamp;
        fs::create_directories(keep, ec);
        for (const Change& c : changed)
            if (!c.sha.empty()) CopyFileW((dir / c.file).c_str(), (keep / c.file).c_str(), FALSE);
        if (known) CopyFileW((dir / kManifest).c_str(), (keep / kManifest).c_str(), FALSE);
    }
    for (const Change& c : changed)
        if (!Replace(dir / (std::wstring(c.file) + L".download"), dir / c.file)) {
            dropParts();
            Show(Failed, L"Could not replace the old files", L"Close Fathom and your games, then press Try again.");
            return false;
        }
    for (const wchar_t* f : unused) fs::remove(dir / f, ec);
    {
        std::ofstream out(dir / kManifest, std::ios::binary | std::ios::trunc);
        out.write(list.data(), (std::streamsize)list.size());
    }
    TrimOldBuilds(dir / L"old-builds", 2, 100000000);
    fs::path self = SelfPath(), uninstaller = dir / kUninstaller;
    if (!fs::equivalent(self, uninstaller, ec)) CopyFileW(self.c_str(), uninstaller.c_str(), FALSE);
    fs::path setupCopy = dir / kSetup;
    if (!fs::equivalent(self, setupCopy, ec)) CopyFileW(self.c_str(), setupCopy.c_str(), FALSE);
    fs::path link;
    if (opt.shortcut) {
        std::wstring desktop = Known(FOLDERID_Desktop);
        if (!desktop.empty()) link = fs::path(desktop) / L"Fathom.lnk";
        if (link.empty() || !MakeShortcut(dir / L"Fathom.exe", link)) Log(L"could not make the desktop shortcut");
    }
    if (opt.registry) Register(dir);
    RefreshIcons(dir, link);
    Show(Done, L"Fathom " + Wide(release.version) + L" is installed",
         std::wstring(older ? L"This is the newest version on GitHub with a valid Fathom signature. " : L"") +
             L"Open it with the Fathom shortcut on your desktop. To remove it later, use Uninstall Fathom in the Fathom folder or in Windows Settings > Apps.");
    return true;
}

bool Uninstall() {
    fs::path dir = opt.dir;
    std::error_code ec;
    if (!FathomFolder(dir)) {
        Show(Failed, L"Fathom is not in this folder", L"Nothing was removed from " + dir.wstring() + L". Use Uninstall Fathom in the Fathom folder or in Windows Settings > Apps.");
        return false;
    }
    bool open = Running(L"Fathom.exe");
    for (const wchar_t* exe : kGameExes) open = open || Running(exe);
    if (open) {
        Show(Failed, L"Close Fathom and your games first", L"They have to be closed before Fathom can be removed. Then press Try again.");
        return false;
    }
    std::vector<fs::path> menus = removeGameData ? MenuFolders(dir) : std::vector<fs::path>();
    Show(Working, L"Removing Fathom...", dir.wstring());
    progress = 0.3f;
    bool ok = true;
    for (const wchar_t* f : kFiles) {
        ok = RemoveFile(dir / f) && ok;
        ok = RemoveFile(dir / (std::wstring(f) + L".download")) && ok;
    }
    fs::path uninstaller = dir / kUninstaller;
    if (!fs::equivalent(SelfPath(), uninstaller, ec)) ok = RemoveFile(uninstaller) && ok;
    fs::path setupCopy = dir / kSetup;
    if (fs::exists(setupCopy, ec) && !fs::equivalent(SelfPath(), setupCopy, ec)) ok = RemoveFile(setupCopy) && ok;
    fs::remove(dir / kManifest, ec);
    fs::remove_all(dir / L"old-builds", ec);
    fs::remove_all(dir / L"art", ec);
    fs::remove(dir / L"launcher.json", ec);
    fs::remove(dir / L"launcher.json.tmp", ec);
    if (fs::is_directory(dir / L"save-backups", ec) && fs::is_empty(dir / L"save-backups", ec)) fs::remove(dir / L"save-backups", ec);
    for (const fs::path& m : menus)
        if (!ClearMenuFolder(m)) {
            Log(L"could not remove everything in " + m.wstring());
            ok = false;
        }
    if (ok) fs::remove(dir / kMenuList, ec);
    if (removeGameData) {
        std::wstring local = Known(FOLDERID_LocalAppData);
        if (!local.empty()) {
            fs::path base = fs::path(local) / L"Fathom";
            for (const wchar_t* m : kLocalMenus)
                if (fs::is_directory(base / m, ec) && fs::is_empty(base / m, ec)) fs::remove(base / m, ec);
            if (fs::is_directory(base, ec) && fs::is_empty(base, ec)) fs::remove(base, ec);
        }
    }
    progress = 0.7f;
    if (opt.shortcut) {
        std::wstring desktop = Known(FOLDERID_Desktop);
        fs::path link = fs::path(desktop) / L"Fathom.lnk";
        std::wstring target = ShortcutTarget(link);
        if (!desktop.empty() && !target.empty() && fs::path(target).parent_path() == dir) DeleteFileW(link.c_str());
    }
    if (opt.registry && ok) {
        RegDeleteTreeW(HKEY_CURRENT_USER, kKey);
        HKEY run;
        if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Run", 0, KEY_QUERY_VALUE | KEY_SET_VALUE, &run) ==
            ERROR_SUCCESS) {
            wchar_t buf[1024];
            DWORD size = sizeof(buf), type = 0;
            if (RegQueryValueExW(run, L"Fathom", nullptr, &type, (BYTE*)buf, &size) == ERROR_SUCCESS && type == REG_SZ) {
                buf[std::min<size_t>(size / sizeof(wchar_t), 1023)] = 0;
                std::wstring cmd = buf, exe = (dir / L"Fathom.exe").wstring();
                if (_wcsnicmp(cmd.c_str() + (cmd[0] == L'"' ? 1 : 0), exe.c_str(), exe.size()) == 0) RegDeleteValueW(run, L"Fathom");
            }
            RegCloseKey(run);
        }
    }
    progress = 1.0f;
    std::wstring left;
    if (fs::is_directory(dir, ec)) {
        if (fs::is_empty(dir, ec)) fs::remove(dir, ec);
        else left = L" Your save backups and other files you added are still in " + dir.wstring() + L".";
    }
    if (!ok) {
        Show(Failed, L"Some files could not be removed", L"Close Fathom and your games, then press Try again.");
        return false;
    }
    Show(Done, L"Fathom was removed", L"The program and the desktop shortcut are gone." + left);
    return true;
}

void Start() {
    if (worker.joinable()) worker.join();
    progress = 0.0f;
    stage = Working;
    if (wnd) PostMessageW(wnd, WM_REFRESH, 0, 0);
    worker = std::thread([] {
        CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
        if (opt.mode == Mode::Install) Install();
        else Uninstall();
        CoUninitialize();
    });
}

void Fill(HDC dc, RECT r, COLORREF c) {
    HBRUSH b = CreateSolidBrush(c);
    FillRect(dc, &r, b);
    DeleteObject(b);
}

void Para(HDC dc, RECT r, COLORREF fill, COLORREF line) {
    Gdiplus::Graphics g(dc);
    g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHalf);
    float dx = (float)(r.bottom - r.top) * 0.18f;
    Gdiplus::PointF pts[4] = {Gdiplus::PointF(r.left + dx, (float)r.top), Gdiplus::PointF((float)r.right, (float)r.top),
                              Gdiplus::PointF(r.right - dx, (float)r.bottom), Gdiplus::PointF((float)r.left, (float)r.bottom)};
    Gdiplus::SolidBrush brush(Gdiplus::Color(255, GetRValue(fill), GetGValue(fill), GetBValue(fill)));
    g.FillPolygon(&brush, pts, 4);
    if (line != fill) {
        Gdiplus::PointF in[4] = {Gdiplus::PointF(r.left + dx + 0.5f, r.top + 0.5f), Gdiplus::PointF(r.right - 0.5f, r.top + 0.5f),
                                 Gdiplus::PointF(r.right - dx - 0.5f, r.bottom - 0.5f), Gdiplus::PointF(r.left + 0.5f, r.bottom - 0.5f)};
        Gdiplus::Pen pen(Gdiplus::Color(255, GetRValue(line), GetGValue(line), GetBValue(line)), 1.0f);
        g.DrawPolygon(&pen, in, 4);
    }
}

void Layout() {
    int st = stage;
    bool uninstall = opt.mode == Mode::Uninstall;
    const wchar_t* main = L"";
    const wchar_t* second = L"";
    if (st == Ready) {
        main = uninstall ? L"Remove" : alreadyInstalled ? L"Update" : L"Install";
        second = L"Cancel";
    } else if (st == Done) {
        main = uninstall ? L"Close" : L"Open Fathom";
        second = uninstall ? L"" : L"Close";
    } else if (st == Failed) {
        main = L"Try again";
        second = L"Close";
    }
    SetWindowTextW(btnMain, main);
    SetWindowTextW(btnSecond, second);
    ShowWindow(btnMain, st == Working ? SW_HIDE : SW_SHOW);
    ShowWindow(btnSecond, st == Working || second[0] == 0 ? SW_HIDE : SW_SHOW);
    ShowWindow(btnCheck, uninstall && st == Ready ? SW_SHOW : SW_HIDE);
    InvalidateRect(wnd, nullptr, FALSE);
    InvalidateRect(btnMain, nullptr, FALSE);
    InvalidateRect(btnSecond, nullptr, FALSE);
    InvalidateRect(btnCheck, nullptr, FALSE);
}

void Paint(HDC target, RECT rc) {
    HDC dc = CreateCompatibleDC(target);
    HBITMAP bmp = CreateCompatibleBitmap(target, rc.right, rc.bottom);
    HGDIOBJ old = SelectObject(dc, bmp);
    HBRUSH bg = CreateSolidBrush(cBg);
    FillRect(dc, &rc, bg);
    DeleteObject(bg);
    SetBkMode(dc, TRANSPARENT);
    RECT top{0, 0, rc.right, S(3)};
    Fill(dc, top, cAccent);
    RECT logo{S(32), S(30), S(32) + S(44), S(30) + S(44)};
    if (HICON ico = (HICON)LoadImageW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(1), IMAGE_ICON, S(44), S(44), 0)) {
        DrawIconEx(dc, logo.left, logo.top, ico, S(44), S(44), 0, nullptr, DI_NORMAL);
        DestroyIcon(ico);
    }
    SelectObject(dc, fTitle);
    SetTextColor(dc, cText);
    RECT title{S(90), S(30), rc.right - S(32), S(58)};
    DrawTextW(dc, L"FATHOM", -1, &title, DT_LEFT | DT_SINGLELINE);
    SelectObject(dc, fBody);
    SetTextColor(dc, cDim);
    RECT sub{S(90), S(58), rc.right - S(32), S(78)};
    DrawTextW(dc, L"Universal mod menu for your games", -1, &sub, DT_LEFT | DT_SINGLELINE);
    std::wstring s, d;
    {
        std::lock_guard<std::mutex> g(textLock);
        s = status;
        d = detail;
    }
    SelectObject(dc, fStatus);
    SetTextColor(dc, cText);
    RECT sr{S(32), S(104), rc.right - S(32), S(130)};
    DrawTextW(dc, s.c_str(), -1, &sr, DT_LEFT | DT_SINGLELINE | DT_END_ELLIPSIS);
    SelectObject(dc, fBody);
    SetTextColor(dc, cDim);
    RECT dr{S(32), S(136), rc.right - S(32), S(206)};
    DrawTextW(dc, d.c_str(), -1, &dr, DT_LEFT | DT_WORDBREAK | DT_END_ELLIPSIS);
    if (stage == Working) {
        RECT track{S(32), S(222), rc.right - S(32), S(222) + S(6)};
        Fill(dc, track, cTrack);
        float p = std::min(1.0f, std::max(0.0f, progress.load()));
        RECT fill = track;
        fill.right = track.left + (LONG)((track.right - track.left) * p);
        if (fill.right > fill.left) Fill(dc, fill, cAccent);
    }
    BitBlt(target, 0, 0, rc.right, rc.bottom, dc, 0, 0, SRCCOPY);
    SelectObject(dc, old);
    DeleteObject(bmp);
    DeleteDC(dc);
}

void DrawButton(const DRAWITEMSTRUCT* di) {
    HDC dc = di->hDC;
    RECT r = di->rcItem;
    HBRUSH bg = CreateSolidBrush(cBg);
    FillRect(dc, &r, bg);
    DeleteObject(bg);
    SetBkMode(dc, TRANSPARENT);
    bool pressed = (di->itemState & ODS_SELECTED) != 0;
    wchar_t text[128] = {};
    GetWindowTextW(di->hwndItem, text, 128);
    if (di->CtlID == ID_CHECK) {
        RECT box{r.left, r.top + (r.bottom - r.top - S(18)) / 2, r.left + S(18), r.top + (r.bottom - r.top + S(18)) / 2};
        Fill(dc, box, removeGameData ? cAccent : cGhost);
        if (!removeGameData) {
            HBRUSH lb = CreateSolidBrush(cLine);
            FrameRect(dc, &box, lb);
            DeleteObject(lb);
        }
        if (removeGameData) {
            HPEN pen = CreatePen(PS_SOLID, std::max(1, S(2)), cAccentText);
            HGDIOBJ op = SelectObject(dc, pen);
            MoveToEx(dc, box.left + S(4), box.top + S(9), nullptr);
            LineTo(dc, box.left + S(8), box.top + S(13));
            LineTo(dc, box.left + S(14), box.top + S(5));
            SelectObject(dc, op);
            DeleteObject(pen);
        }
        SelectObject(dc, fBody);
        SetTextColor(dc, cText);
        RECT tr{box.right + S(10), r.top, r.right, r.bottom};
        DrawTextW(dc, text, -1, &tr, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        return;
    }
    bool primary = di->CtlID == ID_MAIN;
    COLORREF fill = primary ? cAccent : cGhost;
    if (pressed) fill = primary ? RGB(214, 56, 70) : RGB(40, 40, 50);
    Para(dc, r, fill, primary ? fill : cLine);
    if (primary) CharUpperW(text);
    SelectObject(dc, fButton);
    SetTextColor(dc, primary ? cAccentText : cText);
    DrawTextW(dc, text, -1, &r, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
}

void Snapshot(const std::wstring& file) {
    RECT rc{0, 0, S(540), S(320)};
    HDC screen = GetDC(nullptr);
    HDC dc = CreateCompatibleDC(screen);
    HBITMAP bmp = CreateCompatibleBitmap(screen, rc.right, rc.bottom);
    HGDIOBJ old = SelectObject(dc, bmp);
    Paint(dc, rc);
    for (HWND b : {btnMain, btnSecond, btnCheck}) {
        if (!IsWindowVisible(b) && !(GetWindowLongW(b, GWL_STYLE) & WS_VISIBLE)) continue;
        RECT br;
        GetWindowRect(b, &br);
        MapWindowPoints(HWND_DESKTOP, wnd, (POINT*)&br, 2);
        DRAWITEMSTRUCT di{};
        di.CtlType = ODT_BUTTON;
        di.CtlID = (UINT)GetDlgCtrlID(b);
        di.hwndItem = b;
        di.hDC = dc;
        di.rcItem = RECT{0, 0, br.right - br.left, br.bottom - br.top};
        SetViewportOrgEx(dc, br.left, br.top, nullptr);
        DrawButton(&di);
        SetViewportOrgEx(dc, 0, 0, nullptr);
    }
    BITMAPINFOHEADER bi{sizeof(bi), rc.right, -rc.bottom, 1, 32, BI_RGB};
    std::vector<uint8_t> px((size_t)rc.right * rc.bottom * 4);
    GetDIBits(dc, bmp, 0, rc.bottom, px.data(), (BITMAPINFO*)&bi, DIB_RGB_COLORS);
    BITMAPFILEHEADER fh{};
    fh.bfType = 0x4D42;
    fh.bfOffBits = sizeof(fh) + sizeof(bi);
    fh.bfSize = fh.bfOffBits + (DWORD)px.size();
    std::ofstream out(fs::path(file), std::ios::binary);
    out.write((const char*)&fh, sizeof(fh));
    out.write((const char*)&bi, sizeof(bi));
    out.write((const char*)px.data(), (std::streamsize)px.size());
    SelectObject(dc, old);
    DeleteObject(bmp);
    DeleteDC(dc);
    ReleaseDC(nullptr, screen);
}

void CleanupSelf() {
    if (!opt.relaunched) return;
    std::wstring cmd = L"cmd.exe /c ping 127.0.0.1 -n 3 > nul & del /f /q \"" + SelfPath() + L"\"";
    STARTUPINFOW si{sizeof(si)};
    PROCESS_INFORMATION pi{};
    if (CreateProcessW(nullptr, cmd.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) {
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
    }
}

void OpenFathom() { ShellExecuteW(nullptr, L"open", (fs::path(opt.dir) / L"Fathom.exe").c_str(), nullptr, opt.dir.c_str(), SW_SHOWNORMAL); }

LRESULT CALLBACK Proc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_REFRESH:
        Layout();
        if (opt.update && stage == Done) {
            opt.update = false;
            OpenFathom();
            DestroyWindow(h);
        }
        return 0;
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(h, &ps);
        RECT rc;
        GetClientRect(h, &rc);
        Paint(dc, rc);
        EndPaint(h, &ps);
        return 0;
    }
    case WM_DRAWITEM:
        DrawButton((const DRAWITEMSTRUCT*)lp);
        return TRUE;
    case WM_CTLCOLORBTN:
        return (LRESULT)GetStockObject(NULL_BRUSH);
    case WM_COMMAND: {
        int id = LOWORD(wp);
        int st = stage;
        if (id == ID_CHECK) {
            removeGameData = !removeGameData;
            InvalidateRect(btnCheck, nullptr, FALSE);
        } else if (id == ID_MAIN) {
            if (st == Ready || st == Failed) {
                Start();
            } else if (st == Done) {
                if (opt.mode == Mode::Install) OpenFathom();
                DestroyWindow(h);
            }
        } else if (id == ID_SECOND && st != Working) {
            DestroyWindow(h);
        }
        return 0;
    }
    case WM_CLOSE:
        if (stage == Working) return 0;
        DestroyWindow(h);
        return 0;
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(h, msg, wp, lp);
}

HFONT Font(int px, int weight) {
    return CreateFontW(-S(px), 0, 0, 0, weight, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                       CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
}

void ParseArgs() {
    int argc = 0;
    LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    for (int i = 1; i < argc; ++i) {
        std::wstring a = argv[i];
        if (a == L"--uninstall") opt.mode = Mode::Uninstall;
        else if (a == L"--quiet") opt.quiet = true;
        else if (a == L"--update") opt.update = true;
        else if (a == L"--no-shortcut") opt.shortcut = false;
        else if (a == L"--no-registry") opt.registry = false;
        else if (a == L"--relaunched") opt.relaunched = true;
        else if (a == L"--dir" && i + 1 < argc) opt.dir = argv[++i];
        else if (a == L"--log" && i + 1 < argc) opt.log = argv[++i];
        else if (a == L"--snapshot" && i + 1 < argc) opt.snapshot = argv[++i];
        else if (a == L"--version" && i + 1 < argc) opt.version = argv[++i];
    }
    if (argv) LocalFree(argv);
    fs::path self = SelfPath();
    std::wstring name = self.filename().wstring();
    if (_wcsnicmp(name.c_str(), L"Uninstall", 9) == 0) opt.mode = Mode::Uninstall;
    if (opt.dir.empty()) opt.dir = opt.mode == Mode::Uninstall ? self.parent_path().wstring() : (fs::path(Known(FOLDERID_Profile)) / L"Fathom").wstring();
}

}

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE, PWSTR, int) {
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    ParseArgs();
    if (opt.mode == Mode::Uninstall && !opt.quiet && !opt.relaunched) {
        wchar_t tmp[MAX_PATH];
        GetTempPathW(MAX_PATH, tmp);
        fs::path copy = fs::path(tmp) / L"FathomUninstall.exe";
        if (CopyFileW(SelfPath().c_str(), copy.c_str(), FALSE)) {
            std::wstring args = L"--uninstall --relaunched --dir \"" + opt.dir + L"\"";
            if (!opt.shortcut) args += L" --no-shortcut";
            if (!opt.registry) args += L" --no-registry";
            ShellExecuteW(nullptr, L"open", copy.c_str(), args.c_str(), nullptr, SW_SHOWNORMAL);
            return 0;
        }
    }
    if (opt.quiet) {
        bool ok = opt.mode == Mode::Install ? Install() : Uninstall();
        CoUninitialize();
        return ok ? 0 : 1;
    }

    Gdiplus::GdiplusStartupInput gdipInput;
    ULONG_PTR gdipToken = 0;
    Gdiplus::GdiplusStartup(&gdipToken, &gdipInput, nullptr);
    using DpiFn = BOOL(WINAPI*)(HANDLE);
    if (auto set = (DpiFn)GetProcAddress(GetModuleHandleW(L"user32.dll"), "SetProcessDpiAwarenessContext")) set((HANDLE)-4);
    HDC screen = GetDC(nullptr);
    scale = GetDeviceCaps(screen, LOGPIXELSX) / 96.0f;
    ReleaseDC(nullptr, screen);
    fTitle = Font(22, FW_SEMIBOLD);
    fStatus = Font(16, FW_SEMIBOLD);
    fBody = Font(13, FW_NORMAL);
    fButton = Font(14, FW_SEMIBOLD);

    std::error_code ec;
    alreadyInstalled = fs::exists(fs::path(opt.dir) / L"Fathom.exe", ec);
    if (opt.mode == Mode::Install)
        Show(Ready, alreadyInstalled ? L"Update Fathom" : L"Install Fathom",
             alreadyInstalled ? L"Fathom is in " + opt.dir + L". Only what changed is downloaded, from github.com/Sniko94pig/Fathom."
                              : L"Fathom goes into " + opt.dir + L" and gets a shortcut on your desktop. It comes from github.com/Sniko94pig/Fathom. The menu of a game downloads when you open that game in Fathom.");
    else
        Show(Ready, L"Remove Fathom", L"This removes Fathom from " + opt.dir + L" and the desktop shortcut. Your save backups stay.");

    WNDCLASSW wc{};
    wc.lpfnWndProc = Proc;
    wc.hInstance = inst;
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.hIcon = LoadIconW(inst, MAKEINTRESOURCEW(1));
    wc.lpszClassName = L"FathomSetup";
    RegisterClassW(&wc);
    DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
    RECT r{0, 0, S(540), S(320)};
    AdjustWindowRect(&r, style, FALSE);
    int w = r.right - r.left, hgt = r.bottom - r.top;
    int x = (GetSystemMetrics(SM_CXSCREEN) - w) / 2, y = (GetSystemMetrics(SM_CYSCREEN) - hgt) / 2;
    wnd = CreateWindowExW(0, wc.lpszClassName, opt.mode == Mode::Install ? L"Fathom Setup" : L"Uninstall Fathom", style, x, y, w, hgt, nullptr,
                          nullptr, inst, nullptr);
    using DarkFn = HRESULT(WINAPI*)(HWND, DWORD, LPCVOID, DWORD);
    if (HMODULE dwm = LoadLibraryW(L"dwmapi.dll")) {
        if (auto set = (DarkFn)GetProcAddress(dwm, "DwmSetWindowAttribute")) {
            BOOL dark = TRUE;
            set(wnd, 20, &dark, sizeof(dark));
        }
    }
    int bw = S(150), bh = S(42), by = S(320) - S(28) - bh;
    btnMain = CreateWindowW(L"BUTTON", L"", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, S(540) - S(32) - bw, by, bw, bh, wnd, (HMENU)(INT_PTR)ID_MAIN, inst, nullptr);
    btnSecond = CreateWindowW(L"BUTTON", L"", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, S(540) - S(32) - bw - S(12) - S(120), by, S(120), bh, wnd,
                              (HMENU)(INT_PTR)ID_SECOND, inst, nullptr);
    btnCheck = CreateWindowW(L"BUTTON", L"Also remove settings, map pictures and logs from the game folders", WS_CHILD | BS_OWNERDRAW, S(32),
                             S(204), S(540) - S(64), S(28), wnd, (HMENU)(INT_PTR)ID_CHECK, inst, nullptr);
    Layout();
    if (!opt.snapshot.empty()) {
        Snapshot(opt.snapshot);
        DestroyWindow(wnd);
        Gdiplus::GdiplusShutdown(gdipToken);
        CoUninitialize();
        return 0;
    }
    ShowWindow(wnd, SW_SHOWNORMAL);
    UpdateWindow(wnd);
    if (opt.update && opt.mode == Mode::Install) Start();
    MSG m;
    while (GetMessageW(&m, nullptr, 0, 0) > 0) {
        TranslateMessage(&m);
        DispatchMessageW(&m);
    }
    if (worker.joinable()) worker.join();
    if (opt.mode == Mode::Uninstall) CleanupSelf();
    Gdiplus::GdiplusShutdown(gdipToken);
    CoUninitialize();
    return 0;
}
