#include "core/model.h"
#include "core/fnaf1_features.h"
#include "ingame/game.h"
#include "ingame/log.h"
#include "ingame/overlay.h"
#include "ui/icons.h"
#include "ui/menu.h"
#include "ui/ui.h"
#include "imgui.h"
#include "MinHook.h"
#include <windows.h>
#include <shellapi.h>
#include <shlobj.h>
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
bool greeted = false;
std::string settingsNote;
std::wstring settingsFile;
std::string lastText;
fs::file_time_type knownTime = fs::file_time_type::min();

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

fs::path SaveFile() {
    PWSTR roaming = nullptr;
    fs::path p;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_RoamingAppData, 0, nullptr, &roaming)) && roaming)
        p = fs::path(roaming) / L"MMFApplications" / L"freddy";
    if (roaming) CoTaskMemFree(roaming);
    return p;
}

std::string BackupSaves() {
    try {
        fs::path src = SaveFile();
        if (src.empty()) return {};
        fs::path home = HomeFolder();
        fs::path root = home.empty() ? fs::path(dir) / L"save-backups" : home / L"save-backups";
        SYSTEMTIME t;
        GetLocalTime(&t);
        wchar_t stamp[96];
        swprintf_s(stamp, L"FiveNightsAtFreddys_%04d-%02d-%02d_%02d-%02d-%02d", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond);
        fs::path dst = root / stamp;
        fs::create_directories(dst);
        std::error_code ec;
        if (fs::is_regular_file(src, ec)) {
            fs::copy_file(src, dst / L"freddy", fs::copy_options::overwrite_existing);
            LOG("save backed up");
        } else {
            LOG("no save file yet, nothing to back up");
        }
        return Narrow(dst.wstring());
    } catch (...) {
        return {};
    }
}

void LoadSettingsFile() {
    std::string note = core::LoadSettingsChecked(model);
    if (note.empty()) return;
    settingsNote = note;
    LOG("%s", note.c_str());
}

void Frame() {
    std::lock_guard<std::mutex> g(modelLock);
    if (!greeted) {
        greeted = true;
        menu->Notify(std::string("Fathom loaded. Press ") + core::KeyName(model.keyOpen) + " to open", ICON_ZAP);
    }
    for (const std::string& n : fnaf1game::TakeNotes()) menu->Notify(n, ICON_INFO);
    if (menu->open && !settingsNote.empty()) {
        menu->Inform("Settings reset", settingsNote);
        settingsNote.clear();
    }
    fnaf1game::Draw(model.menuScale);
    bool idle = menu->open && !menu->focused;
    menu->Frame();
    if (idle && menu->open && !menu->focused && ImGui::IsKeyPressed(ImGuiKey_Escape, false)) menu->open = false;
    model.menuOpen = menu->open;
    fnaf1game::SetMenu(menu->open, menu->focused);
    if (model.requestUnload) {
        model.requestUnload = false;
        unloadRequested = true;
    }
}

bool WaitForGame() {
    std::string err, lastErr;
    for (int i = 0; i < 2400 && !unloadRequested; ++i) {
        if (fnaf1game::Prepare(err)) return true;
        if (err != lastErr) {
            LOG("waiting for the game: %s", err.c_str());
            lastErr = err;
        }
        if (fnaf1game::WrongGame()) return false;
        Sleep(500);
    }
    return false;
}

bool Unload() {
    LOG("unloading");
    {
        std::lock_guard<std::mutex> g(modelLock);
        if (menu) menu->open = false;
    }
    fnaf1game::SetMenu(false, false);
    fnaf1game::RequestStop();
    ULONGLONG start = GetTickCount64(), told = 0;
    while (!fnaf1game::Stopped()) {
        Sleep(20);
        ULONGLONG waited = GetTickCount64() - start;
        if (waited >= 3000 && waited - told >= 10000) {
            told = waited;
            LOG("waiting for the game to run a frame so the cheats can be switched off");
        }
    }
    bool safe = fnaf1game::SafeToUnload();
    if (!safe) LOG("the menu file stays loaded but does nothing until the game closes");
    {
        std::lock_guard<std::mutex> g(modelLock);
        auto t = FileTime(settingsFile);
        bool appChanged = t != knownTime && t != fs::file_time_type::min();
        if (!appChanged && core::SettingsText(model) != lastText) core::SaveSettings(model);
    }
    bool overlayOk = overlay::Stop();
    if (!overlayOk) safe = false;
    fnaf1game::Shutdown();
    MH_DisableHook(MH_ALL_HOOKS);
    Sleep(150);
    if (safe) MH_Uninitialize();
    if (overlayOk) {
        menu.reset();
        if (ImGui::GetCurrentContext()) ImGui::DestroyContext();
    }
    LOG("unloaded");
    slog::Close();
    return safe;
}

DWORD WINAPI MainThread(void*) {
    slog::Open(dir + L"\\fathom.log");
    LOG("Fathom for Five Nights at Freddy's starting");
    if (!WaitForGame()) {
        LOG("gave up waiting for the game");
        slog::Close();
        FreeLibraryAndExitThread(self, 0);
    }
    LOG("game found");
    std::string first = BackupSaves();
    if (!first.empty()) LOG("save backup at start: %s", first.c_str());

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.LogFilename = nullptr;
    io.ConfigFlags |= ImGuiConfigFlags_NoMouseCursorChange;
    ui::LoadFonts();

    {
        std::lock_guard<std::mutex> g(modelLock);
        fnaf1::BuildFeatures(model);
        model.settingsPath = Narrow(dir + L"\\settings.json");
        model.backupSaves = [] { return BackupSaves(); };
        model.openFolder = [] { ShellExecuteW(nullptr, L"open", dir.c_str(), nullptr, nullptr, SW_SHOWNORMAL); };
        fnaf1game::Wire(model, modelLock);
        LoadSettingsFile();
        menu = std::make_unique<ui::Menu>(model);
        menu->SyncFromModel();
        menu->open = false;
    }

    MH_Initialize();
    overlay::Callbacks cb;
    cb.frame = [] { Frame(); };
    cb.wantsInput = [] { return menu && menu->open && menu->focused; };
    cb.menuShown = [] { return menu && menu->open; };
    cb.logoReady = [](uint64_t tex) {
        std::lock_guard<std::mutex> g(modelLock);
        model.logoTexture = tex;
    };
    cb.lost = [] {
        {
            std::lock_guard<std::mutex> g(modelLock);
            model.logoTexture = 0;
        }
        fnaf1game::DeviceLost();
    };
    bool overlayOk = overlay::Start(cb);
    if (!overlayOk) {
        LOG("overlay failed to start");
        unloadRequested = true;
    }
    std::string err;
    if (overlayOk && !fnaf1game::Start(err)) {
        LOG("could not connect: %s", err.c_str());
        std::lock_guard<std::mutex> g(modelLock);
        for (core::Feature& f : model.features) {
            f.available = false;
            f.missing = "Could not connect to the game";
        }
    }

    settingsFile = dir + L"\\settings.json";
    {
        std::lock_guard<std::mutex> g(modelLock);
        lastText = core::SettingsText(model);
    }
    knownTime = FileTime(settingsFile);
    ULONGLONG lastSync = 0;
    while (!unloadRequested) {
        Sleep(50);
        ULONGLONG now = GetTickCount64();
        if (now - lastSync < 500) continue;
        lastSync = now;
        std::lock_guard<std::mutex> g(modelLock);
        std::string text = core::SettingsText(model);
        auto t = FileTime(settingsFile);
        if (text != lastText) {
            if (core::SaveSettings(model)) {
                lastText = text;
                knownTime = FileTime(settingsFile);
            }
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

DWORD WINAPI Release(void*) {
    Sleep(300);
    FreeLibraryAndExitThread(self, 0);
}

DWORD Refuse(DWORD code, const std::string& why) {
    slog::Open(dir + L"\\fathom.log");
    LOG("Fathom for Five Nights at Freddy's refused to start: %s", why.c_str());
    slog::Close();
    started = false;
    HANDLE t = CreateThread(nullptr, 0, Release, nullptr, 0, nullptr);
    if (t) CloseHandle(t);
    return code;
}

std::wstring ModuleFolder() {
    wchar_t path[MAX_PATH];
    GetModuleFileNameW(self, path, MAX_PATH);
    std::wstring p(path);
    return p.substr(0, p.find_last_of(L"\\/"));
}

}

#pragma comment(linker, "/EXPORT:FathomInject=_FathomInject@4")

extern "C" DWORD WINAPI FathomInject(LPVOID) {
    if (started.exchange(true)) return 2;
    dir = ModuleFolder();
    std::string err;
    if (!fnaf1game::Prepare(err) && fnaf1game::WrongGame()) return Refuse(6, err);
    HANDLE t = CreateThread(nullptr, 0, MainThread, nullptr, 0, nullptr);
    if (!t) return Refuse(0, "could not start the menu thread");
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
