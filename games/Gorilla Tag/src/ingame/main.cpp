#include "core/gorillatag_features.h"
#include "core/model.h"
#include "ingame/game.h"
#include "ingame/groups.h"
#include "ingame/log.h"
#include "ingame/mono.h"
#include "ui/menu.h"
#include "vr/gfx.h"
#include <windows.h>
#include <shellapi.h>
#include <atomic>
#include <filesystem>
#include <memory>
#include <mutex>
#include <string>

namespace fs = std::filesystem;

namespace {

HMODULE self = nullptr;
std::wstring dir;
core::Model model;
std::mutex modelLock;
std::unique_ptr<ui::Menu> menu;
std::atomic<bool> unloadRequested{false};
std::atomic<bool> started{false};
HANDLE claim = nullptr;
mono::Thread* monoThread = nullptr;

std::string Narrow(const std::wstring& w) {
    int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), nullptr, 0, nullptr, nullptr);
    std::string s(n > 0 ? n : 0, '\0');
    if (n > 0) WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), s.data(), n, nullptr, nullptr);
    return s;
}

fs::file_time_type FileTime(const std::wstring& path) {
    std::error_code ec;
    auto t = fs::last_write_time(path, ec);
    return ec ? fs::file_time_type::min() : t;
}

std::wstring ModuleFolder() {
    wchar_t path[MAX_PATH * 2];
    DWORD n = GetModuleFileNameW(self, path, MAX_PATH * 2);
    std::wstring p(path, n < MAX_PATH * 2 ? n : 0);
    size_t cut = p.find_last_of(L"\\/");
    return cut == std::wstring::npos ? p : p.substr(0, cut);
}

std::wstring MenuFolder() {
    wchar_t buf[MAX_PATH * 2];
    DWORD n = GetEnvironmentVariableW(L"LOCALAPPDATA", buf, MAX_PATH * 2);
    if (n && n < MAX_PATH * 2) {
        fs::path p = fs::path(buf) / L"Fathom" / L"Gorilla Tag";
        std::error_code ec;
        fs::create_directories(p, ec);
        if (fs::is_directory(p, ec)) return p.wstring();
    }
    return ModuleFolder();
}

void LoadSettingsFile() {
    std::string note = core::LoadSettingsChecked(model);
    if (note.empty()) return;
    LOG("%s", note.c_str());
    gtgame::SetSettingsNote(note);
}

bool WaitForGame() {
    std::string err, lastErr;
    for (int i = 0; i < 2400 && !unloadRequested; ++i) {
        if (mono::Load(err)) {
            if (!monoThread) monoThread = mono::Attach();
            if (!monoThread) err = "could not join the game's script runtime";
            else if (gtgame::Prepare(err)) return true;
        }
        if (err != lastErr) {
            LOG("waiting for the game: %s", err.c_str());
            lastErr = err;
        }
        Sleep(500);
    }
    return false;
}

bool WaitDrawn() {
    ULONGLONG start = GetTickCount64();
    while (vrgfx::Queued() > 0) {
        if (GetTickCount64() - start > 3000) {
            LOG("the game's render thread still has menu drawing queued");
            return false;
        }
        Sleep(20);
    }
    Sleep(100);
    return true;
}

bool WaitIdle() {
    ULONGLONG start = GetTickCount64();
    while (gtplay::Busy()) {
        if (GetTickCount64() - start > 6000) return false;
        Sleep(50);
    }
    return true;
}

bool Unload() {
    LOG("unloading");
    gtgame::RequestStop();
    ULONGLONG start = GetTickCount64(), told = 0;
    while (!gtgame::Stopped()) {
        Sleep(20);
        ULONGLONG waited = GetTickCount64() - start;
        if (waited >= 3000 && waited - told >= 10000) {
            told = waited;
            LOG("waiting for the game to draw a frame so the modules can be switched off");
        }
    }
    bool safe = gtgame::SafeToUnload() && WaitDrawn();
    {
        std::lock_guard<std::mutex> g(modelLock);
        core::SaveSettings(model);
    }
    if (!WaitIdle()) {
        LOG("the file picker or a sound is still busy");
        safe = false;
    }
    if (safe) menu.reset();
    else LOG("the menu file stays loaded but does nothing until the game closes");
    if (monoThread) mono::Detach(monoThread);
    monoThread = nullptr;
    LOG("unloaded");
    slog::Close();
    return safe;
}

DWORD ClaimProcess() {
    std::wstring name = L"Local\\FathomGorillaTag-" + std::to_wstring(GetCurrentProcessId());
    HANDLE h = CreateMutexW(nullptr, FALSE, name.c_str());
    if (!h) return 0;
    if (GetLastError() == ERROR_ALREADY_EXISTS) {
        CloseHandle(h);
        return 2;
    }
    claim = h;
    return 1;
}

void ReleaseProcess() {
    if (claim) CloseHandle(claim);
    claim = nullptr;
}

DWORD WINAPI MainThread(void*) {
    dir = MenuFolder();
    slog::Open(dir + L"\\fathom.log");
    LOG("Fathom for Gorilla Tag starting");
    if (!WaitForGame()) {
        LOG("gave up waiting for the game");
        if (monoThread) mono::Detach(monoThread);
        monoThread = nullptr;
        slog::Close();
        ReleaseProcess();
        FreeLibraryAndExitThread(self, 0);
    }
    LOG("game found");

    {
        std::lock_guard<std::mutex> g(modelLock);
        gorillatag::BuildFeatures(model);
        model.settingsPath = Narrow(dir + L"\\settings.json");
        model.openFolder = [] { ShellExecuteW(nullptr, L"open", dir.c_str(), nullptr, nullptr, SW_SHOWNORMAL); };
        gtgame::SetFolder(dir);
        menu = std::make_unique<ui::Menu>(model);
        gtgame::Wire(model, modelLock, menu.get());
        LoadSettingsFile();
        menu->SyncFromModel();
        menu->open = false;
    }

    std::string err;
    if (!gtgame::Start(err)) {
        LOG("could not connect: %s", err.c_str());
        std::lock_guard<std::mutex> g(modelLock);
        for (core::Feature& f : model.features) {
            f.available = false;
            f.missing = "Could not connect to the game";
        }
    }
    if (monoThread) {
        mono::Detach(monoThread);
        monoThread = nullptr;
    }

    std::wstring settingsFile = dir + L"\\settings.json";
    std::string lastText;
    {
        std::lock_guard<std::mutex> g(modelLock);
        lastText = core::SettingsText(model);
    }
    auto knownTime = FileTime(settingsFile);
    ULONGLONG lastSync = 0;
    while (!unloadRequested) {
        Sleep(50);
        if (gtgame::UnloadWanted()) break;
        ULONGLONG now = GetTickCount64();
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
    if (Unload()) {
        ReleaseProcess();
        FreeLibraryAndExitThread(self, 0);
    }
    ExitThread(0);
}

}

extern "C" __declspec(dllexport) DWORD WINAPI FathomInject(LPVOID) {
    if (started.exchange(true)) return 2;
    DWORD claimed = ClaimProcess();
    if (claimed != 1) {
        started = false;
        return claimed;
    }
    HANDLE t = CreateThread(nullptr, 0, MainThread, nullptr, 0, nullptr);
    if (!t) {
        ReleaseProcess();
        started = false;
        return 0;
    }
    CloseHandle(t);
    return 1;
}

BOOL WINAPI DllMain(HINSTANCE inst, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        self = inst;
        DisableThreadLibraryCalls(inst);
    } else if (reason == DLL_PROCESS_DETACH) {
        mono::Shutdown();
    }
    return TRUE;
}
