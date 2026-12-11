#include "core/cookieclicker_features.h"
#include "core/model.h"
#include "ingame/game.h"
#include "ingame/log.h"
#include "ingame/overlay.h"
#include "ingame/v8.h"
#include "ui/icons.h"
#include "ui/menu.h"
#include "ui/ui.h"
#include "imgui.h"
#include "stb_image.h"
#include <windows.h>
#include <shellapi.h>
#include <atomic>
#include <filesystem>
#include <fstream>
#include <memory>
#include <mutex>

namespace fs = std::filesystem;

namespace {

HMODULE self = nullptr;
std::wstring dir;
core::Model model;
std::mutex modelLock;
std::unique_ptr<ui::Menu> menu;
std::atomic<bool> unloadRequested{false};
std::atomic<bool> started{false};
std::atomic<bool> interactive{false};
bool greeted = false;
std::string settingsNote;

std::string Narrow(const std::wstring& w) {
    int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), nullptr, 0, nullptr, nullptr);
    std::string s(n, '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), s.data(), n, nullptr, nullptr);
    return s;
}

fs::file_time_type FileTime(const std::wstring& path) {
    std::error_code ec;
    auto t = fs::last_write_time(path, ec);
    return ec ? fs::file_time_type::min() : t;
}

fs::path HomeFolder() {
    std::ifstream h(fs::path(dir) / L"home.txt", std::ios::binary);
    std::string raw((std::istreambuf_iterator<char>(h)), std::istreambuf_iterator<char>());
    if (raw.empty() || raw.size() % 2 != 0) return {};
    std::wstring home((const wchar_t*)raw.data(), raw.size() / 2);
    std::error_code ec;
    return fs::is_directory(fs::path(home), ec) ? fs::path(home) : fs::path();
}

fs::path SteamFolder() {
    wchar_t buf[MAX_PATH] = {};
    DWORD size = sizeof(buf);
    if (RegGetValueW(HKEY_CURRENT_USER, L"Software\\Valve\\Steam", L"SteamPath", RRF_RT_REG_SZ, nullptr, buf, &size) != ERROR_SUCCESS) return {};
    std::error_code ec;
    fs::path p = fs::path(buf).make_preferred();
    return fs::is_directory(p, ec) ? p : fs::path();
}

std::string BackupSaves() {
    try {
        fs::path gameSave = fs::path(dir).parent_path() / L"resources" / L"app" / L"save";
        std::vector<std::pair<fs::path, fs::path>> cloud;
        fs::path steam = SteamFolder();
        std::error_code ec;
        if (!steam.empty() && fs::is_directory(steam / L"userdata", ec)) {
            for (const auto& user : fs::directory_iterator(steam / L"userdata", ec)) {
                fs::path remote = user.path() / L"1454400" / L"remote";
                if (fs::is_directory(remote, ec)) cloud.push_back({remote, user.path().filename()});
            }
        }
        bool haveGame = fs::is_directory(gameSave, ec);
        if (!haveGame && cloud.empty()) return {};
        fs::path home = HomeFolder();
        fs::path root = home.empty() ? fs::path(dir) / L"save-backups" : home / L"save-backups";
        SYSTEMTIME t;
        GetLocalTime(&t);
        wchar_t stamp[80];
        swprintf_s(stamp, L"CookieClicker_%04d-%02d-%02d_%02d-%02d-%02d", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond);
        fs::path dst = root / stamp;
        if (haveGame) {
            fs::create_directories(dst / L"game save");
            fs::copy(gameSave, dst / L"game save", fs::copy_options::recursive | fs::copy_options::overwrite_existing);
        }
        for (const auto& [src, id] : cloud) {
            fs::path to = dst / L"steam cloud" / id;
            fs::create_directories(to);
            fs::copy(src, to, fs::copy_options::recursive | fs::copy_options::overwrite_existing);
        }
        LOG("saves backed up");
        return Narrow(dst.wstring());
    } catch (...) {
        LOG("saves could not be backed up");
        return {};
    }
}

void LoadSettingsFile() {
    std::string note = core::LoadSettingsChecked(model);
    if (note.empty()) return;
    settingsNote = note;
    LOG("%s", note.c_str());
}

void LoadBuildingIcons() {
    wchar_t exe[MAX_PATH * 2] = {};
    GetModuleFileNameW(nullptr, exe, MAX_PATH * 2);
    fs::path sheet = fs::path(exe).parent_path() / L"resources" / L"app" / L"src" / L"img" / L"buildings.png";
    std::ifstream f(sheet, std::ios::binary);
    std::vector<unsigned char> bytes((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    if (bytes.empty() || bytes.size() > 64u * 1024 * 1024) {
        LOG("building pictures not found, the lists show plain icons");
        return;
    }
    int w = 0, h = 0, n = 0;
    unsigned char* px = stbi_load_from_memory(bytes.data(), (int)bytes.size(), &w, &h, &n, 4);
    if (!px) {
        LOG("building pictures could not be read, the lists show plain icons");
        return;
    }
    uint64_t tex = overlay::AddTexture(px, w, h);
    stbi_image_free(px);
    if (!tex) return;
    std::lock_guard<std::mutex> g(modelLock);
    model.iconTexture = tex;
    ccgame::SetIconSheet(w, h);
    LOG("building pictures loaded: %dx%d", w, h);
}

void Frame() {
    std::lock_guard<std::mutex> g(modelLock);
    if (!greeted) {
        greeted = true;
        menu->Notify(std::string("Fathom loaded. Press ") + core::KeyName(model.keyOpen) + " to open", ICON_COOKIE);
    }
    for (const std::string& n : ccgame::TakeNotes()) menu->Notify(n, ICON_INFO);
    if (menu->open && !settingsNote.empty()) {
        menu->Inform("Settings reset", settingsNote);
        settingsNote.clear();
    }
    bool good = false;
    menu->status = ccgame::Status(good);
    menu->statusGood = good;
    model.inWorld = good;
    menu->Frame();
    model.menuOpen = menu->open;
    interactive = menu->open && menu->focused;
    if (model.requestUnload) {
        model.requestUnload = false;
        unloadRequested = true;
    }
}

void StopCheats() {
    {
        std::lock_guard<std::mutex> g(modelLock);
        ccgame::RequestStop();
    }
    ULONGLONG start = GetTickCount64();
    while (GetTickCount64() - start < 3000) {
        bool done = false;
        {
            std::lock_guard<std::mutex> g(modelLock);
            ccgame::Step(model, GetTickCount64());
            done = ccgame::Stopped();
        }
        if (done) return;
        overlay::PostTick();
        Sleep(20);
    }
    LOG("the game did not confirm, so the cheats switch themselves off within 15 seconds");
}

bool Unload() {
    LOG("unloading");
    {
        std::lock_guard<std::mutex> g(modelLock);
        if (menu) menu->open = false;
    }
    interactive = false;
    overlay::Hide();
    StopCheats();
    {
        std::lock_guard<std::mutex> g(modelLock);
        core::SaveSettings(model);
    }
    {
        std::lock_guard<std::mutex> g(modelLock);
        model.iconTexture = 0;
        model.logoTexture = 0;
    }
    bool safe = overlay::Stop();
    menu.reset();
    if (ImGui::GetCurrentContext()) ImGui::DestroyContext();
    Sleep(200);
    LOG(safe ? "unloaded" : "the menu file stays loaded but does nothing until the game closes");
    slog::Close();
    return safe;
}

DWORD WINAPI MainThread(void*) {
    slog::Open(dir + L"\\fathom.log");
    LOG("Fathom for Cookie Clicker starting");
    BackupSaves();
    HWND gw = nullptr;
    for (int i = 0; i < 1200 && !gw; ++i) {
        gw = (HWND)overlay::FindGameWindow();
        if (!gw) Sleep(250);
    }
    if (!gw) {
        LOG("gave up waiting for the game window");
        slog::Close();
        started = false;
        FreeLibraryAndExitThread(self, 0);
    }
    LOG("game window found");

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.LogFilename = nullptr;
    io.ConfigFlags |= ImGuiConfigFlags_NoMouseCursorChange;
    ui::LoadFonts();

    {
        std::lock_guard<std::mutex> g(modelLock);
        cookieclicker::BuildFeatures(model);
        model.settingsPath = Narrow(dir + L"\\settings.json");
        model.backupSaves = [] { return BackupSaves(); };
        model.openFolder = [] { ShellExecuteW(nullptr, L"open", dir.c_str(), nullptr, nullptr, SW_SHOWNORMAL); };
        ccgame::Wire(model);
        LoadSettingsFile();
        menu = std::make_unique<ui::Menu>(model);
        menu->SyncFromModel();
        menu->open = false;
    }

    overlay::Callbacks cb;
    cb.frame = [] { Frame(); };
    cb.interactive = [] { return interactive.load(); };
    cb.logoReady = [](uint64_t tex) {
        std::lock_guard<std::mutex> g(modelLock);
        model.logoTexture = tex;
    };
    cb.uiTick = [] { ccgame::UiTick(); };
    cb.uiStop = [] { ccgame::UiStop(); };
    std::string err;
    if (!overlay::Start(gw, cb, err)) {
        LOG("the menu could not start: %s", err.c_str());
        bool safe = overlay::Stop();
        menu.reset();
        ImGui::DestroyContext();
        slog::Close();
        started = false;
        if (safe) FreeLibraryAndExitThread(self, 0);
        ExitThread(0);
    }

    LoadBuildingIcons();
    std::wstring settingsFile = dir + L"\\settings.json";
    std::string lastText;
    {
        std::lock_guard<std::mutex> g(modelLock);
        lastText = core::SettingsText(model);
    }
    auto knownTime = FileTime(settingsFile);
    ULONGLONG lastSync = 0, lastTick = 0;
    while (!unloadRequested && !overlay::GameGone()) {
        overlay::Frame();
        ULONGLONG now = GetTickCount64();
        if (now - lastTick >= 100) {
            lastTick = now;
            {
                std::lock_guard<std::mutex> g(modelLock);
                ccgame::Step(model, now);
            }
            overlay::PostTick();
        }
        if (now - lastSync < 500) continue;
        lastSync = now;
        std::lock_guard<std::mutex> g(modelLock);
        std::string text = core::SettingsText(model);
        auto t = FileTime(settingsFile);
        if (text != lastText) {
            core::SaveSettings(model);
            lastText = text;
            knownTime = FileTime(settingsFile);
        } else if (t != knownTime && t != fs::file_time_type::min()) {
            LoadSettingsFile();
            menu->SyncFromModel();
            lastText = core::SettingsText(model);
            knownTime = t;
            LOG("settings reloaded from the app");
        }
    }
    if (Unload()) FreeLibraryAndExitThread(self, 0);
    ExitThread(0);
}

std::wstring ModuleFolder() {
    wchar_t path[MAX_PATH];
    GetModuleFileNameW(self, path, MAX_PATH);
    std::wstring p(path);
    return p.substr(0, p.find_last_of(L"\\/"));
}

DWORD WINAPI Release(void*) {
    Sleep(300);
    FreeLibraryAndExitThread(self, 0);
}

DWORD Refuse(DWORD code, const std::string& why) {
    if (!why.empty()) {
        slog::Open(dir + L"\\fathom.log");
        LOG("Fathom for Cookie Clicker refused to start: %s", why.c_str());
        slog::Close();
    }
    HANDLE t = CreateThread(nullptr, 0, Release, nullptr, 0, nullptr);
    if (t) CloseHandle(t);
    return code;
}

}

extern "C" __declspec(dllexport) DWORD WINAPI FathomInject(LPVOID) {
    if (wcsstr(GetCommandLineW(), L"--type=")) return Refuse(7, {});
    if (started.exchange(true)) return Refuse(2, {});
    dir = ModuleFolder();
    std::string missing;
    if (!jsv8::Load(missing)) {
        started = false;
        return Refuse(6, "the game's JavaScript engine functions were not found: " + missing);
    }
    HANDLE t = CreateThread(nullptr, 0, MainThread, nullptr, 0, nullptr);
    if (!t) {
        started = false;
        return Refuse(0, "could not start the menu thread");
    }
    CloseHandle(t);
    return 1;
}

BOOL WINAPI DllMain(HINSTANCE inst, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        self = inst;
        DisableThreadLibraryCalls(inst);
    }
    return TRUE;
}
