#include "core/model.h"
#include "core/schedule1_features.h"
#include "ingame/editor.h"
#include "ingame/espview.h"
#include "ingame/game.h"
#include "ingame/il2cpp.h"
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
il2::Thread* gameThread = nullptr;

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

fs::path SaveFolder() {
    PWSTR low = nullptr;
    fs::path out;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppDataLow, 0, nullptr, &low)) && low)
        out = fs::path(low) / L"TVGS" / L"Schedule I" / L"Saves";
    if (low) CoTaskMemFree(low);
    return out;
}

std::string BackupSaves() {
    try {
        fs::path src = SaveFolder();
        if (src.empty() || !fs::exists(src)) return {};
        fs::path home = HomeFolder();
        fs::path root = home.empty() ? fs::path(dir) / L"save-backups" : home / L"save-backups";
        SYSTEMTIME t;
        GetLocalTime(&t);
        wchar_t stamp[80];
        swprintf_s(stamp, L"ScheduleI_%04d-%02d-%02d_%02d-%02d-%02d", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond);
        fs::path dst = root / stamp / L"Saves";
        fs::create_directories(dst);
        fs::copy(src, dst, fs::copy_options::recursive | fs::copy_options::overwrite_existing);
        LOG("saves backed up");
        return Narrow((root / stamp).wstring());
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
        menu->Notify(std::string("Fathom loaded. Press ") + core::KeyName(model.keyOpen) + " to open", ICON_HEART_PULSE);
    }
    for (const std::string& n : s1game::TakeNotes()) menu->Notify(n, ICON_INFO);
    if (menu->open && !settingsNote.empty()) {
        menu->Inform("Settings reset", settingsNote);
        settingsNote.clear();
    }
    espview::Draw(model.menuScale);
    bool ed = editor::Active();
    if (editor::TakeHideMenu()) menu->open = false;
    else if (ed && menu->open) editor::Close();
    if (editor::TakeShowMenu()) menu->open = true;
    editor::Draw();
    menu->Frame();
    model.menuOpen = menu->open;
    s1game::SetMenu(menu->open || ed, menu->focused || ed);
    if (model.requestUnload) {
        model.requestUnload = false;
        unloadRequested = true;
    }
}

bool WaitForGame() {
    std::string err, lastErr;
    for (int i = 0; i < 2400 && !unloadRequested; ++i) {
        if (il2::Load(err)) {
            if (!gameThread) gameThread = il2::Attach();
            if (gameThread && il2::FindImage("Assembly-CSharp") && s1game::Prepare(err)) return true;
        }
        if (err != lastErr) {
            LOG("waiting for the game: %s", err.c_str());
            lastErr = err;
        }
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
    s1game::SetMenu(false, false);
    s1game::RequestStop();
    ULONGLONG start = GetTickCount64(), told = 0;
    while (!s1game::Stopped()) {
        Sleep(20);
        ULONGLONG waited = GetTickCount64() - start;
        if (waited >= 3000 && waited - told >= 10000) {
            told = waited;
            LOG("waiting for the game to draw a frame so the cheats can be switched off");
        }
    }
    s1game::FinishBackup();
    bool safe = s1game::SafeToUnload();
    if (!safe) LOG("the menu file stays loaded but does nothing until the game closes");
    {
        std::lock_guard<std::mutex> g(modelLock);
        core::SaveSettings(model);
    }
    if (!overlay::Stop()) safe = false;
    MH_DisableHook(MH_ALL_HOOKS);
    for (int i = 0; i < 200 && !s1game::Idle(); ++i) Sleep(10);
    Sleep(150);
    if (s1game::Idle()) {
        MH_Uninitialize();
    } else {
        LOG("a game hook is still running, the menu file stays loaded but does nothing until the game closes");
        safe = false;
    }
    s1game::SetAsker(nullptr);
    menu.reset();
    espview::Clear();
    if (ImGui::GetCurrentContext()) ImGui::DestroyContext();
    Sleep(300);
    if (gameThread) il2::Detach(gameThread);
    gameThread = nullptr;
    LOG("unloaded");
    slog::Close();
    return safe;
}

DWORD WINAPI MainThread(void*) {
    slog::Open(dir + L"\\fathom.log");
    LOG("Fathom for Schedule I starting");
    if (!WaitForGame()) {
        LOG("gave up waiting for the game");
        if (gameThread) il2::Detach(gameThread);
        slog::Close();
        FreeLibraryAndExitThread(self, 0);
    }
    LOG("game found");

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.LogFilename = nullptr;
    io.ConfigFlags |= ImGuiConfigFlags_NoMouseCursorChange;
    ui::LoadFonts();

    {
        std::lock_guard<std::mutex> g(modelLock);
        schedule1::BuildFeatures(model);
        model.settingsPath = Narrow(dir + L"\\settings.json");
        model.backupSaves = [] { return BackupSaves(); };
        model.openFolder = [] { ShellExecuteW(nullptr, L"open", dir.c_str(), nullptr, nullptr, SW_SHOWNORMAL); };
        s1game::SetFolder(dir);
        s1game::Wire(model, modelLock);
        LoadSettingsFile();
        menu = std::make_unique<ui::Menu>(model);
        menu->SyncFromModel();
        menu->open = false;
        s1game::SetAsker([](const std::string& title, const std::string& body, const std::string& yes, std::function<void()> fn) {
            if (!menu) return;
            if (!menu->InGameAllowed()) {
                if (fn) fn();
                return;
            }
            if (!menu->open) {
                menu->open = true;
                menu->focused = true;
            }
            menu->Ask(title, body, yes, std::move(fn));
        });
    }

    MH_Initialize();
    overlay::Callbacks cb;
    cb.frame = [] { Frame(); };
    cb.wantsInput = [] { return (menu && menu->open && menu->focused) || editor::Active(); };
    cb.wantsKeyboard = [] { return true; };
    cb.logoReady = [](uint64_t tex) {
        std::lock_guard<std::mutex> g(modelLock);
        model.logoTexture = tex;
    };
    cb.window = [](void* h) { s1game::SetGameWindow(h); };
    cb.atlasReady = [](const ui::Atlas& a, uint64_t tex) {
        std::lock_guard<std::mutex> g(modelLock);
        model.iconTexture = tex;
        model.icons.clear();
        for (const auto& [id, r] : a.rects) model.icons[id] = {r.u0, r.v0, r.u1, r.v1};
    };
    cb.mapImageReady = [](uint64_t tex, int w, int h) {
        std::lock_guard<std::mutex> g(modelLock);
        model.mapImageTexture = tex;
        model.mapImageW = w;
        model.mapImageH = h;
    };
    cb.folder = dir;
    bool overlayOk = overlay::Start(cb);
    if (!overlayOk) {
        LOG("overlay failed to start");
        unloadRequested = true;
    } else {
        std::error_code ec;
        if (fs::is_directory(fs::path(dir) / L"icons", ec)) overlay::LoadAtlas(dir + L"\\icons");
    }
    std::string err;
    if (overlayOk && !s1game::Start(err)) {
        LOG("could not connect: %s", err.c_str());
        std::lock_guard<std::mutex> g(modelLock);
        for (core::Feature& f : model.features) {
            f.available = false;
            f.missing = "Could not connect to the game";
        }
    }
    if (gameThread) {
        il2::Detach(gameThread);
        gameThread = nullptr;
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
    if (Unload()) FreeLibraryAndExitThread(self, 0);
    ExitThread(0);
}

std::wstring ModuleFolder() {
    wchar_t path[MAX_PATH];
    GetModuleFileNameW(self, path, MAX_PATH);
    std::wstring p(path);
    return p.substr(0, p.find_last_of(L"\\/"));
}

}

extern "C" __declspec(dllexport) DWORD WINAPI FathomInject(LPVOID) {
    if (started.exchange(true)) return 2;
    dir = ModuleFolder();
    HANDLE t = CreateThread(nullptr, 0, MainThread, nullptr, 0, nullptr);
    if (!t) return 0;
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
