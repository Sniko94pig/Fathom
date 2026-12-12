#include "launcher/games.h"
#include <windows.h>
#include <shellapi.h>
#include <cstring>
#include <cwchar>
#include <cwctype>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <mutex>
#include <optional>
#include <regex>

namespace fs = std::filesystem;

namespace launcher {

const std::vector<GameDef>& Games() {
    static const std::vector<GameDef> list = {
        {"subnautica2", "Subnautica 2", 1962700, "SN2", true},
        {"borderlands", "Borderlands", 729040, "BL", false},
        {"borderlands2", "Borderlands 2", 49520, "BL2", false},
        {"borderlands3", "Borderlands 3", 397540, "BL3", true},
        {"borderlands4", "Borderlands 4", 1285190, "BL4", false},
        {"cookieclicker", "Cookie Clicker", 1454400, "CC", true},
        {"thrillofthefight", "The Thrill of the Fight", 494150, "TOTF", true, false, nullptr, "ian-fitz-the-thrill-of-the-fight"},
        {"gorillatag", "Gorilla Tag", 1533390, "GT", true, false, nullptr, "another-axiom-gorilla-tag"},
        {"bladeandsorcery", "Blade and Sorcery", 629730, "B&S", false, true, nullptr, "warpfrog-blade-sorcery"},
        {"cyberpunk2077", "Cyberpunk 2077", 1091500, "CP", true},
        {"doom", "DOOM + DOOM II", 2280, "DOOM", false, true},
        {"dunea", "Dune: Awakening", 1172710, "DUNE", false},
        {"dyinglight", "Dying Light", 239140, "DL", false},
        {"backrooms", "Escape the Backrooms", 1943950, "ETB", false, true},
        {"fallout3", "Fallout 3", 22370, "FO3", false},
        {"fallout4", "Fallout 4", 377160, "FO4", false},
        {"falloutnv", "Fallout: New Vegas", 22380, "FNV", false},
        {"fnaf1", "Five Nights at Freddy's", 319510, "FNAF", true},
        {"geometrydash", "Geometry Dash", 322170, "GD", true},
        {"gtav", "Grand Theft Auto V", 3240220, "GTA", true},
        {"greenhell", "Green Hell", 815370, "GH", false},
        {"helloneighbor", "Hello Neighbor", 521890, "HN", false},
        {"hogwartslegacy", "Hogwarts Legacy", 990080, "HL", false},
        {"hollowknight", "Hollow Knight", 367520, "HK", false},
        {"icarus", "Icarus", 1149460, "ICA", false},
        {"lethalcompany", "Lethal Company", 1966720, "LC", false},
        {"littlenightmares2", "Little Nightmares II", 860510, "LN2", false},
        {"minecraft", "Minecraft: Java Edition", -1, "MC", true, false, "https://www.minecraft.net/"},
        {"minecraftbedrock", "Minecraft: Bedrock Edition", -2, "MCBE", true, false, "https://www.minecraft.net/"},
        {"nomanssky", "No Man's Sky", 275850, "NMS", false},
        {"outlast", "Outlast", 238320, "OL", false},
        {"poppyplaytime", "Poppy Playtime", 1721470, "PP", false},
        {"repo", "R.E.P.O.", 3241660, "REPO", false},
        {"raft", "Raft", 648800, "RAFT", false},
        {"reddead1", "Red Dead Redemption", 2668510, "RDR", false},
        {"reddead2", "Red Dead Redemption 2", 1174180, "RDR2", false},
        {"rvthereyet", "RV There Yet?", 3949040, "RV", false},
        {"satisfactory", "Satisfactory", 526870, "SAT", false},
        {"schedule1", "Schedule I", 3164500, "S1", true},
        {"sideeffects", "Side Effects", 3799100, "SE", false, true},
        {"skyrimse", "Skyrim Special Edition", 489830, "TES", false},
        {"sonsoftheforest", "Sons of the Forest", 1326470, "SOF", true},
        {"stardewvalley", "Stardew Valley", 413150, "SDV", false},
        {"subnautica", "Subnautica", 264710, "SN", true},
        {"belowzero", "Subnautica: Below Zero", 848450, "BZ", false},
        {"terraria", "Terraria", 105600, "TER", false, true},
        {"theforest", "The Forest", 242760, "TF", false, true},
        {"tlou1", "The Last of Us Part I", 1888930, "TLOU", false},
        {"tlou2", "The Last of Us Part II", 2531310, "TLOU2", false},
        {"witcher3", "The Witcher 3: Wild Hunt", 292030, "TW3", false},
        {"titanfall2", "Titanfall 2", 1237970, "TF2", false},
        {"ultrakill", "ULTRAKILL", 1229490, "UK", true},
        {"waterpark", "Waterpark Simulator", 3293260, "WPS", false, true},
    };
    return list;
}

int FindGame(const char* id) {
    const auto& list = Games();
    for (size_t i = 0; i < list.size(); ++i)
        if (std::strcmp(list[i].id, id) == 0) return (int)i;
    return -1;
}

std::wstring SteamPath() {
    HKEY key;
    wchar_t steam[MAX_PATH] = {};
    DWORD size = sizeof(steam);
    if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\Valve\\Steam", 0, KEY_READ, &key) == ERROR_SUCCESS) {
        RegQueryValueExW(key, L"SteamPath", nullptr, nullptr, (BYTE*)steam, &size);
        steam[MAX_PATH - 1] = 0;
        RegCloseKey(key);
    }
    return steam;
}

std::vector<std::wstring> SteamLibraries() {
    std::vector<std::wstring> libs;
    std::wstring steam = SteamPath();
    if (steam.empty()) return libs;
    libs.push_back(fs::path(steam).wstring());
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
    return libs;
}

namespace {

const wchar_t* const kPackages = L"Software\\Classes\\Local Settings\\Software\\Microsoft\\Windows\\CurrentVersion\\AppModel\\Repository\\Packages";

const char* const kEditions[] = {"enhanced",          "enhancededition", "gameoftheyear",   "gameoftheyearedition", "gameoftheyearenhanced",
                                 "goty",              "gotyedition",     "gotyenhanced",    "definitiveedition",    "completeedition",
                                 "deluxeedition",     "ultimateedition", "remastered",      "directorscut",         "standardedition"};

struct Found {
    std::string key;
    const char* with = nullptr;
    std::wstring folder;
    std::wstring launch;
    std::wstring manifest;
};

std::string Squash(const std::wstring& s) {
    std::string out;
    for (wchar_t c : s)
        if (c < 128 && std::iswalnum(c)) out.push_back((char)std::towlower(c));
    return out;
}

std::wstring Wide(const std::string& s) {
    if (s.empty()) return {};
    int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), nullptr, 0);
    std::wstring w(n, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), w.data(), n);
    return w;
}

std::wstring Lower(std::wstring s) {
    for (wchar_t& c : s) c = (wchar_t)std::towlower(c);
    return s;
}

std::string ReadText(const fs::path& p) {
    std::ifstream f(p, std::ios::binary);
    if (!f) return {};
    return std::string((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
}

std::wstring RegText(HKEY root, const std::wstring& sub, const wchar_t* name) {
    wchar_t buf[2048] = {};
    DWORD size = sizeof(buf);
    if (RegGetValueW(root, sub.c_str(), name, RRF_RT_REG_SZ | RRF_RT_REG_EXPAND_SZ | RRF_NOEXPAND, nullptr, buf, &size) != ERROR_SUCCESS) return {};
    std::wstring out = buf;
    if (out.find(L'%') != std::wstring::npos) {
        wchar_t full[2048] = {};
        DWORD n = ExpandEnvironmentStringsW(out.c_str(), full, 2048);
        if (n && n <= 2048) out = full;
    }
    return out;
}

std::vector<std::wstring> RegKeys(HKEY root, const std::wstring& sub) {
    std::vector<std::wstring> out;
    HKEY key;
    if (RegOpenKeyExW(root, sub.c_str(), 0, KEY_READ, &key) != ERROR_SUCCESS) return out;
    wchar_t name[512];
    for (DWORD i = 0;; ++i) {
        DWORD n = 512;
        LONG r = RegEnumKeyExW(key, i, name, &n, nullptr, nullptr, nullptr, nullptr);
        if (r == ERROR_NO_MORE_ITEMS) break;
        if (r == ERROR_SUCCESS) out.emplace_back(name, n);
    }
    RegCloseKey(key);
    return out;
}

std::wstring CleanPath(std::wstring s, bool icon) {
    size_t q = s.find(L'"');
    if (q != std::wstring::npos) {
        size_t e = s.find(L'"', q + 1);
        s = s.substr(q + 1, e == std::wstring::npos ? std::wstring::npos : e - q - 1);
    } else if (icon) {
        size_t comma = s.rfind(L',');
        size_t slash = s.find_last_of(L"\\/");
        if (comma != std::wstring::npos && (slash == std::wstring::npos || comma > slash)) s.erase(comma);
    }
    while (!s.empty() && s.back() == L' ') s.pop_back();
    return s;
}

std::string JsonText(const std::string& s, const char* name) {
    std::string key = std::string("\"") + name + "\"";
    size_t p = s.find(key);
    if (p == std::string::npos) return {};
    p = s.find(':', p + key.size());
    if (p == std::string::npos) return {};
    p = s.find_first_not_of(" \t\r\n", p + 1);
    if (p == std::string::npos) return {};
    if (s[p] != '"') {
        size_t e = s.find_first_of(",}\r\n", p);
        std::string raw = s.substr(p, e == std::string::npos ? std::string::npos : e - p);
        while (!raw.empty() && raw.back() == ' ') raw.pop_back();
        return raw;
    }
    std::string out;
    for (++p; p < s.size() && s[p] != '"'; ++p) {
        if (s[p] != '\\' || p + 1 >= s.size()) {
            out.push_back(s[p]);
            continue;
        }
        char c = s[++p];
        if (c == 'n') out.push_back('\n');
        else if (c == 't') out.push_back('\t');
        else if (c == 'u' && p + 4 < s.size()) {
            unsigned cp = (unsigned)std::strtoul(s.substr(p + 1, 4).c_str(), nullptr, 16);
            p += 4;
            if (cp < 0x80) {
                out.push_back((char)cp);
            } else if (cp < 0x800) {
                out.push_back((char)(0xC0 | (cp >> 6)));
                out.push_back((char)(0x80 | (cp & 0x3F)));
            } else {
                out.push_back((char)(0xE0 | (cp >> 12)));
                out.push_back((char)(0x80 | ((cp >> 6) & 0x3F)));
                out.push_back((char)(0x80 | (cp & 0x3F)));
            }
        } else {
            out.push_back(c);
        }
    }
    return out;
}

bool IsDir(const std::wstring& p) {
    std::error_code ec;
    return !p.empty() && fs::is_directory(p, ec);
}

std::vector<fs::path> XboxRoots() {
    std::vector<fs::path> out;
    auto add = [&](const fs::path& p) {
        std::error_code ec;
        if (!fs::is_directory(p, ec)) return;
        for (const fs::path& o : out)
            if (fs::equivalent(o, p, ec)) return;
        out.push_back(p);
    };
    DWORD mask = GetLogicalDrives();
    for (int d = 0; d < 26; ++d) {
        if (!(mask & (1u << d))) continue;
        wchar_t root[] = {wchar_t(L'A' + d), L':', L'\\', 0};
        if (GetDriveTypeW(root) != DRIVE_FIXED) continue;
        std::string g = ReadText(fs::path(root) / L".GamingRoot");
        if (g.size() >= 8 && g.compare(0, 4, "RGBX") == 0) {
            size_t pos = 8;
            while (pos + 1 < g.size()) {
                std::wstring rel;
                while (pos + 1 < g.size()) {
                    wchar_t c = (wchar_t)((unsigned char)g[pos] | ((unsigned char)g[pos + 1] << 8));
                    pos += 2;
                    if (!c) break;
                    rel.push_back(c);
                }
                if (!rel.empty()) add(fs::path(root) / rel);
            }
        }
        add(fs::path(root) / L"XboxGames");
    }
    return out;
}

const std::vector<std::wstring>& PackageIds() {
    static const std::vector<std::wstring> ids = RegKeys(HKEY_CURRENT_USER, kPackages);
    return ids;
}

std::wstring AppsFolderLink(const fs::path& folder) {
    std::string x = ReadText(folder / L"appxmanifest.xml");
    if (x.empty()) return {};
    static const std::regex idRe("<Identity\\b[^>]*?\\sName=\"([^\"]+)\"");
    static const std::regex appRe("<Application\\b[^>]*?\\sId=\"([^\"]+)\"");
    std::smatch m;
    if (!std::regex_search(x, m, idRe)) return {};
    std::wstring name = Wide(m[1].str());
    if (!std::regex_search(x, m, appRe)) return {};
    std::wstring app = Wide(m[1].str());
    std::wstring low = Lower(name) + L"_";
    for (const std::wstring& id : PackageIds()) {
        if (Lower(id).rfind(low, 0) != 0) continue;
        size_t u = id.rfind(L'_');
        if (u == std::wstring::npos || u + 1 >= id.size()) continue;
        return L"shell:AppsFolder\\" + name + id.substr(u) + L"!" + app;
    }
    return {};
}

void AddEpic(std::vector<Found>& out) {
    fs::path dir;
    std::wstring data = RegText(HKEY_LOCAL_MACHINE, L"SOFTWARE\\WOW6432Node\\Epic Games\\EpicGamesLauncher", L"AppDataPath");
    if (!data.empty()) dir = fs::path(CleanPath(data, false)) / L"Manifests";
    if (!IsDir(dir.wstring())) {
        wchar_t pd[MAX_PATH];
        DWORD n = GetEnvironmentVariableW(L"ProgramData", pd, MAX_PATH);
        if (!n || n >= MAX_PATH) return;
        dir = fs::path(pd) / L"Epic" / L"EpicGamesLauncher" / L"Data" / L"Manifests";
    }
    std::error_code ec;
    for (fs::directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec)) {
        if (Lower(it->path().extension().wstring()) != L".item") continue;
        std::string j = ReadText(it->path());
        if (j.empty() || JsonText(j, "bIsIncompleteInstall") == "true") continue;
        std::string app = JsonText(j, "AppName"), main = JsonText(j, "MainGameAppName");
        if (!main.empty() && main != app) continue;
        Found f;
        f.key = Squash(Wide(JsonText(j, "DisplayName")));
        f.with = "Installed with Epic Games";
        f.folder = Wide(JsonText(j, "InstallLocation"));
        std::string ns = JsonText(j, "CatalogNamespace"), item = JsonText(j, "CatalogItemId");
        if (!ns.empty() && !item.empty() && !app.empty())
            f.launch = Wide("com.epicgames.launcher://apps/" + ns + "%3A" + item + "%3A" + app + "?action=launch&silent=true");
        if (!f.key.empty() && IsDir(f.folder)) out.push_back(std::move(f));
    }
}

void AddXbox(std::vector<Found>& out) {
    for (const fs::path& root : XboxRoots()) {
        std::error_code ec;
        for (fs::directory_iterator it(root, ec), end; !ec && it != end; it.increment(ec)) {
            std::error_code dc;
            if (!it->is_directory(dc)) continue;
            fs::path content = it->path() / L"Content";
            if (!fs::is_directory(content, dc)) content = it->path();
            Found f;
            f.key = Squash(it->path().filename().wstring());
            f.with = "Installed with the Xbox app";
            f.folder = content.wstring();
            f.manifest = f.folder;
            if (!f.key.empty()) out.push_back(std::move(f));
        }
    }
    for (const std::wstring& id : PackageIds()) {
        std::wstring sub = std::wstring(kPackages) + L"\\" + id;
        std::wstring name = RegText(HKEY_CURRENT_USER, sub, L"DisplayName");
        if (name.empty() || name[0] == L'@') continue;
        Found f;
        f.key = Squash(name);
        f.with = "Installed with the Xbox app";
        f.folder = RegText(HKEY_CURRENT_USER, sub, L"PackageRootFolder");
        f.manifest = f.folder;
        if (!f.key.empty() && !f.folder.empty()) out.push_back(std::move(f));
    }
}

void AddGog(std::vector<Found>& out) {
    const std::wstring base = L"SOFTWARE\\WOW6432Node\\GOG.com\\Games";
    for (const std::wstring& id : RegKeys(HKEY_LOCAL_MACHINE, base)) {
        std::wstring sub = base + L"\\" + id;
        Found f;
        f.key = Squash(RegText(HKEY_LOCAL_MACHINE, sub, L"gameName"));
        f.with = "Installed with GOG";
        f.folder = CleanPath(RegText(HKEY_LOCAL_MACHINE, sub, L"path"), false);
        std::wstring exe = CleanPath(RegText(HKEY_LOCAL_MACHINE, sub, L"exe"), false);
        std::error_code ec;
        if (!exe.empty() && fs::is_regular_file(exe, ec)) f.launch = exe;
        if (!f.key.empty() && IsDir(f.folder)) out.push_back(std::move(f));
    }
}

void AddUninstall(std::vector<Found>& out) {
    struct Root {
        HKEY key;
        const wchar_t* path;
    };
    const Root roots[] = {{HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Uninstall"},
                          {HKEY_LOCAL_MACHINE, L"SOFTWARE\\WOW6432Node\\Microsoft\\Windows\\CurrentVersion\\Uninstall"},
                          {HKEY_CURRENT_USER, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Uninstall"}};
    for (const Root& r : roots)
        for (const std::wstring& id : RegKeys(r.key, r.path)) {
            std::wstring sub = std::wstring(r.path) + L"\\" + id;
            std::wstring name = RegText(r.key, sub, L"DisplayName");
            if (name.empty()) continue;
            std::wstring un = Lower(RegText(r.key, sub, L"UninstallString")), pub = Lower(RegText(r.key, sub, L"Publisher")), lowId = Lower(id);
            auto has = [&](const wchar_t* t) { return un.find(t) != std::wstring::npos; };
            Found f;
            if (lowId.rfind(L"uplay install ", 0) == 0) {
                f.with = "Installed with Ubisoft Connect";
                f.launch = L"uplay://launch/" + id.substr(14) + L"/0";
            } else if (has(L"eainstaller") || has(L"ea desktop") || has(L"\\origin\\")) {
                f.with = "Installed with the EA app";
            } else if (has(L"battle.net")) {
                f.with = "Installed with Battle.net";
            } else if (has(L"amazon games") || lowId.rfind(L"amazongames/", 0) == 0) {
                f.with = "Installed with Amazon Games";
            } else if (pub == L"gog.com" || has(L"gog galaxy") || has(L"gog games")) {
                f.with = "Installed with GOG";
            } else if (has(L"rockstar games")) {
                f.with = "Installed with the Rockstar Games Launcher";
            } else {
                continue;
            }
            f.key = Squash(name);
            f.folder = CleanPath(RegText(r.key, sub, L"InstallLocation"), false);
            if (f.key.empty() || !IsDir(f.folder)) continue;
            if (f.launch.empty()) {
                std::wstring icon = CleanPath(RegText(r.key, sub, L"DisplayIcon"), true), li = Lower(icon);
                std::error_code ec;
                if (li.size() > 4 && li.compare(li.size() - 4, 4, L".exe") == 0 && li.find(L"unins") == std::wstring::npos &&
                    li.find(L"cleanup") == std::wstring::npos && fs::is_regular_file(icon, ec))
                    f.launch = icon;
            }
            out.push_back(std::move(f));
        }
}

std::string TopText(const std::string& s, const char* name) {
    std::string key = std::string("\"") + name + "\"";
    int depth = 0;
    for (size_t i = 0; i < s.size(); ++i) {
        char c = s[i];
        if (c == '"') {
            size_t start = i;
            for (++i; i < s.size() && s[i] != '"'; ++i)
                if (s[i] == '\\') ++i;
            if (depth == 1 && i < s.size() && i == start + key.size() - 1 && s.compare(start, key.size(), key) == 0) {
                size_t colon = s.find_first_not_of(" \t\r\n", i + 1);
                if (colon != std::string::npos && s[colon] == ':') return JsonText(s.substr(start), name);
            }
        } else if (c == '{' || c == '[') {
            ++depth;
        } else if (c == '}' || c == ']') {
            --depth;
        }
    }
    return {};
}

bool SafeRelative(const std::wstring& p) {
    if (p.empty() || p.find(L':') != std::wstring::npos || p[0] == L'\\' || p[0] == L'/') return false;
    for (const fs::path& part : fs::path(p))
        if (part == L"..") return false;
    return true;
}

std::wstring DrivePath(const std::wstring& p) {
    const std::wstring head = L"\\\\?\\Volume{";
    if (p.compare(0, head.size(), head) != 0) return p;
    size_t close = p.find(L"}\\", head.size());
    if (close == std::wstring::npos) return p;
    std::wstring volume = p.substr(0, close + 2);
    wchar_t names[1024] = {};
    DWORD len = 0;
    if (!GetVolumePathNamesForVolumeNameW(volume.c_str(), names, 1024, &len) || !names[0]) return p;
    return std::wstring(names) + p.substr(close + 2);
}

std::vector<fs::path> MetaLibraries() {
    std::vector<fs::path> out;
    auto add = [&](const std::wstring& p) {
        if (p.empty()) return;
        fs::path dir(p);
        std::error_code ec;
        if (!fs::is_directory(dir / L"Manifests", ec)) return;
        bool plain = p.rfind(L"\\\\?\\", 0) != 0;
        for (fs::path& o : out)
            if (fs::equivalent(o, dir, ec)) {
                if (plain && o.wstring().rfind(L"\\\\?\\", 0) == 0) o = dir;
                return;
            }
        out.push_back(dir);
    };
    const std::wstring libs = L"Software\\Oculus VR, LLC\\Oculus\\Libraries";
    for (const std::wstring& id : RegKeys(HKEY_CURRENT_USER, libs)) {
        std::wstring sub = libs + L"\\" + id;
        add(DrivePath(CleanPath(RegText(HKEY_CURRENT_USER, sub, L"Path"), false)));
        add(CleanPath(RegText(HKEY_CURRENT_USER, sub, L"OriginalPath"), false));
    }
    std::wstring base = CleanPath(RegText(HKEY_LOCAL_MACHINE, L"SOFTWARE\\WOW6432Node\\Oculus VR, LLC\\Oculus", L"Base"), false);
    if (!base.empty()) add((fs::path(base) / L"Software").wstring());
    return out;
}

void AddMeta(std::vector<Found>& out) {
    for (const fs::path& lib : MetaLibraries()) {
        std::error_code ec;
        for (fs::directory_iterator it(lib / L"Manifests", ec), end; !ec && it != end; it.increment(ec)) {
            std::wstring file = Lower(it->path().filename().wstring());
            auto ends = [&](const wchar_t* tail) {
                size_t n = std::wcslen(tail);
                return file.size() > n && file.compare(file.size() - n, n, tail) == 0;
            };
            if (!ends(L".json.mini")) {
                std::error_code mc;
                if (!ends(L".json") || fs::exists(it->path().wstring() + L".mini", mc)) continue;
            }
            std::string j = ReadText(it->path());
            if (j.empty() || TopText(j, "isCore") == "true" || TopText(j, "thirdParty") == "true") continue;
            std::string type = TopText(j, "packageType"), canonical = TopText(j, "canonicalName");
            if (!type.empty() && type != "APP") continue;
            std::wstring name = Wide(canonical), launch = Wide(TopText(j, "launchFile"));
            if (name == L"null" || launch == L"null" || !SafeRelative(name) || !SafeRelative(launch) || name.find_first_of(L"\\/") != std::wstring::npos)
                continue;
            fs::path folder = lib / L"Software" / name;
            fs::path exe = folder / launch;
            std::error_code fc;
            if (!fs::is_regular_file(exe, fc)) continue;
            Found f;
            f.key = "meta:" + canonical;
            f.with = "Installed with the Meta Horizon app";
            f.folder = folder.wstring();
            f.launch = exe.wstring();
            out.push_back(std::move(f));
        }
    }
}

std::vector<Found> ScanInstalls() {
    std::vector<Found> out;
    try {
        AddEpic(out);
    } catch (...) {
    }
    try {
        AddXbox(out);
    } catch (...) {
    }
    try {
        AddGog(out);
    } catch (...) {
    }
    try {
        AddUninstall(out);
    } catch (...) {
    }
    try {
        AddMeta(out);
    } catch (...) {
    }
    return out;
}

std::mutex installsLock;
std::shared_ptr<const std::vector<Found>> installsNow;
std::vector<std::wstring> steamLibs;
bool steamLibsRead = false;

std::shared_ptr<const std::vector<Found>> Installs() {
    std::lock_guard<std::mutex> hold(installsLock);
    if (!installsNow) installsNow = std::make_shared<const std::vector<Found>>(ScanInstalls());
    return installsNow;
}

bool NameMatches(const std::string& key, const std::string& base) {
    if (key == base) return true;
    if (base.empty() || key.size() <= base.size() || key.compare(0, base.size(), base) != 0) return false;
    std::string rest = key.substr(base.size());
    for (const char* e : kEditions)
        if (rest == e) return true;
    return false;
}

std::optional<Found> FindInstall(const GameDef& g) {
    if (std::strcmp(g.id, "minecraft") == 0) return std::nullopt;
    std::string base = Squash(Wide(g.name));
    bool bedrock = std::strcmp(g.id, "minecraftbedrock") == 0;
    const wchar_t* need = std::strcmp(g.id, "gtav") == 0 ? L"GTA5_Enhanced.exe" : bedrock ? L"Minecraft.Windows.exe" : nullptr;
    std::string meta = g.meta ? std::string("meta:") + g.meta : std::string();
    std::shared_ptr<const std::vector<Found>> list = Installs();
    for (const Found& f : *list) {
        if (!(!meta.empty() && f.key == meta) && !NameMatches(f.key, base) && !(bedrock && f.key == "minecraftforwindows")) continue;
        std::error_code ec;
        if (need && !fs::exists(fs::path(f.folder) / need, ec)) continue;
        return f;
    }
    return std::nullopt;
}

const char* kMinecraftApp = "shell:AppsFolder\\Microsoft.4297127D64EC6_8wekyb3d8bbwe!Minecraft";

}

std::wstring RockstarFolder(const char* id) {
    if (std::strcmp(id, "gtav") != 0) return {};
    wchar_t buf[MAX_PATH] = {};
    DWORD size = sizeof(buf);
    if (RegGetValueW(HKEY_LOCAL_MACHINE, L"SOFTWARE\\WOW6432Node\\Rockstar Games\\GTAV Enhanced", L"InstallFolder", RRF_RT_REG_SZ, nullptr, buf, &size) != ERROR_SUCCESS)
        return {};
    std::error_code ec;
    fs::path dir(buf);
    if (!fs::exists(dir / L"GTA5_Enhanced.exe", ec)) return {};
    return dir.wstring();
}

void RescanInstalls() {
    std::shared_ptr<const std::vector<Found>> fresh = std::make_shared<const std::vector<Found>>(ScanInstalls());
    std::vector<std::wstring> libs = SteamLibraries();
    std::lock_guard<std::mutex> hold(installsLock);
    installsNow = std::move(fresh);
    steamLibs = std::move(libs);
    steamLibsRead = true;
}

std::wstring InstallFolder(const GameDef& g) {
    std::wstring rockstar = RockstarFolder(g.id);
    if (!rockstar.empty()) return rockstar;
    std::optional<Found> f = FindInstall(g);
    return f ? f->folder : std::wstring();
}

std::wstring LaunchTarget(const GameDef& g) {
    std::wstring rockstar = RockstarFolder(g.id);
    if (!rockstar.empty()) {
        std::error_code ec;
        fs::path play = fs::path(rockstar) / L"PlayGTAV.exe";
        if (fs::exists(play, ec)) return play.wstring();
    }
    std::optional<Found> f = FindInstall(g);
    if (!f) return {};
    if (!f->launch.empty()) return f->launch;
    if (!f->manifest.empty()) return AppsFolderLink(f->manifest);
    return {};
}

std::wstring BedrockArt() {
    for (const fs::path& dir : XboxRoots()) {
        fs::path assets = dir / L"Minecraft for Windows" / L"Content" / L"data" / L"gui" / L"dist" / L"hbui" / L"assets";
        for (const wchar_t* prefix : {L"default-", L"Realms_Default_Thumbnail_"}) {
            fs::path best;
            uintmax_t bestSize = 0;
            std::error_code ec;
            for (fs::directory_iterator it(assets, ec), end; !ec && it != end; it.increment(ec)) {
                std::wstring name = it->path().filename().wstring(), ext = it->path().extension().wstring();
                if (name.rfind(prefix, 0) != 0 || (ext != L".png" && ext != L".jpg")) continue;
                std::error_code sc;
                uintmax_t size = it->file_size(sc);
                if (!sc && size > bestSize) {
                    bestSize = size;
                    best = it->path();
                }
            }
            if (!best.empty()) return best.wstring();
        }
    }
    return {};
}

std::wstring LocalArt(int appId) {
    if (appId == -2) return BedrockArt();
    if (appId != -1) return {};
    std::error_code ec;
    for (const fs::path& dir : XboxRoots()) {
        fs::path file = dir / L"Minecraft Launcher" / L"Content" / L"SplashScreen.png";
        if (fs::exists(file, ec)) return file.wstring();
    }
    return {};
}

bool StartGame(const GameDef& g) {
    if (!(g.appId > 0 && SteamInstalled(g.appId)) && (FindInstall(g) || !RockstarFolder(g.id).empty())) {
        std::wstring target = LaunchTarget(g);
        if (target.empty()) return false;
        bool file = target.find(L"://") == std::wstring::npos && target.rfind(L"shell:", 0) != 0;
        std::wstring dir = file ? fs::path(target).parent_path().wstring() : std::wstring();
        return (INT_PTR)ShellExecuteW(nullptr, L"open", target.c_str(), nullptr, dir.empty() ? nullptr : dir.c_str(), SW_SHOWNORMAL) > 32;
    }
    std::wstring url;
    if (g.appId > 0) url = L"steam://rungameid/" + std::to_wstring(g.appId);
    else if (std::strcmp(g.id, "minecraft") == 0) url = std::wstring(kMinecraftApp, kMinecraftApp + std::strlen(kMinecraftApp));
    else if (g.site) url = std::wstring(g.site, g.site + std::strlen(g.site));
    if (url.empty()) return false;
    ShellExecuteW(nullptr, L"open", url.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
    return true;
}

const char* InstalledWith(const GameDef& g) {
    if (g.appId > 0 && SteamInstalled(g.appId)) return "Installed with Steam";
    if (!RockstarFolder(g.id).empty()) return "Installed with the Rockstar Games Launcher";
    if (std::strcmp(g.id, "minecraft") == 0) {
        wchar_t buf[MAX_PATH];
        DWORD n = GetEnvironmentVariableW(L"APPDATA", buf, MAX_PATH);
        std::error_code ec;
        if (n && n < MAX_PATH && fs::is_directory(fs::path(buf) / L".minecraft" / L"versions", ec)) return "Installed on this PC";
        return nullptr;
    }
    if (std::optional<Found> f = FindInstall(g)) return f->with;
    return nullptr;
}

long long LastPlayed(int appId) {
    if (appId <= 0) return 0;
    std::vector<std::wstring> libs;
    {
        std::lock_guard<std::mutex> hold(installsLock);
        if (!steamLibsRead) {
            steamLibs = SteamLibraries();
            steamLibsRead = true;
        }
        libs = steamLibs;
    }
    static const std::regex played("\"LastPlayed\"\\s+\"(\\d+)\"");
    for (const std::wstring& lib : libs) {
        std::ifstream in(fs::path(lib) / L"steamapps" / (L"appmanifest_" + std::to_wstring(appId) + L".acf"));
        if (!in) continue;
        std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        std::smatch m;
        if (std::regex_search(text, m, played)) {
            try {
                return std::stoll(m[1].str());
            } catch (...) {
                return 0;
            }
        }
    }
    return 0;
}

bool SteamInstalled(int appId) {
    std::vector<std::wstring> libs;
    {
        std::lock_guard<std::mutex> hold(installsLock);
        if (!steamLibsRead) {
            steamLibs = SteamLibraries();
            steamLibsRead = true;
        }
        libs = steamLibs;
    }
    std::error_code ec;
    for (const std::wstring& lib : libs)
        if (fs::exists(fs::path(lib) / L"steamapps" / (L"appmanifest_" + std::to_wstring(appId) + L".acf"), ec)) return true;
    return false;
}

}
