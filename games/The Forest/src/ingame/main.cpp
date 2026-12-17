#include "core/model.h"
#include "core/theforest_features.h"
#include "ingame/game.h"
#include "ingame/log.h"
#include "ingame/mono.h"
#include "ingame/overlay.h"
#include "ui/icons.h"
#include "ui/menu.h"
#include "ui/ui.h"
#include "imgui.h"
#include "MinHook.h"
#include <windows.h>
#include <shellapi.h>
#include <shlobj.h>
#include <algorithm>
#include <atomic>
#include <cmath>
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
mono::Thread* monoThread = nullptr;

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

fs::path LocalLow() {
    PWSTR p = nullptr;
    fs::path out;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppDataLow, 0, nullptr, &p)) && p) out = fs::path(p);
    if (p) CoTaskMemFree(p);
    return out;
}

fs::path SteamFolder() {
    wchar_t buf[MAX_PATH] = {};
    DWORD size = sizeof(buf);
    if (RegGetValueW(HKEY_CURRENT_USER, L"Software\\Valve\\Steam", L"SteamPath", RRF_RT_REG_SZ, nullptr, buf, &size) != ERROR_SUCCESS) return {};
    return fs::path(buf);
}

int CopyTree(const fs::path& src, const fs::path& dst) {
    int copied = 0;
    std::error_code ec;
    if (!fs::is_directory(src, ec)) return 0;
    for (fs::recursive_directory_iterator it(src, fs::directory_options::skip_permission_denied, ec), end; !ec && it != end; it.increment(ec)) {
        const fs::path& p = it->path();
        std::wstring name = p.filename().wstring();
        if (it->is_directory(ec)) {
            if (name == L"Crashes") it.disable_recursion_pending();
            continue;
        }
        if (name == L"output_log.txt") continue;
        fs::path rel = fs::relative(p, src, ec);
        if (ec) {
            ec.clear();
            continue;
        }
        fs::path to = dst / rel;
        std::error_code e2;
        fs::create_directories(to.parent_path(), e2);
        if (fs::copy_file(p, to, fs::copy_options::overwrite_existing, e2)) ++copied;
    }
    return copied;
}

std::string BackupSaves() {
    try {
        fs::path saves = LocalLow() / L"SKS" / L"TheForest";
        std::error_code ec;
        if (saves.empty() || !fs::is_directory(saves, ec)) return {};
        fs::path home = HomeFolder();
        fs::path root = home.empty() ? fs::path(dir) / L"save-backups" : home / L"save-backups";
        SYSTEMTIME t;
        GetLocalTime(&t);
        wchar_t stamp[80];
        swprintf_s(stamp, L"TheForest_%04d-%02d-%02d_%02d-%02d-%02d", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond);
        fs::path dst = root / stamp;
        int n = CopyTree(saves, dst / L"TheForest");
        fs::path steam = SteamFolder();
        if (!steam.empty()) {
            std::error_code e2;
            for (fs::directory_iterator it(steam / L"userdata", e2), end; !e2 && it != end; it.increment(e2)) {
                fs::path cloud = it->path() / L"242760";
                std::error_code e3;
                if (fs::is_directory(cloud, e3)) n += CopyTree(cloud, dst / L"SteamCloud" / it->path().filename() / L"242760");
            }
        }
        if (n == 0) return {};
        LOG("saves backed up (%d files)", n);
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

void DrawCrosshair() {
    core::Feature* on = model.find("crosshair");
    if (!on || !on->on || !on->available || (menu->open && menu->focused) || !model.inWorld || !tfitems::HudShown()) return;
    core::Feature* size = model.find("crosshair_size");
    core::Feature* opacity = model.find("crosshair_opacity");
    float len = size ? std::clamp(size->value, 2.0f, 40.0f) : 8.0f;
    float alpha = opacity ? std::clamp(opacity->value / 100.0f, 0.05f, 1.0f) : 0.8f;
    ImVec2 ds = ImGui::GetIO().DisplaySize;
    if (ds.x <= 0 || ds.y <= 0) return;
    ImVec2 c(std::floor(ds.x * 0.5f) + 0.5f, std::floor(ds.y * 0.5f) + 0.5f);
    float gap = std::max(2.0f, len * 0.35f);
    static bool told = false;
    if (!told) {
        told = true;
        LOG("crosshair shown");
    }
    ImDrawList* dl = ImGui::GetForegroundDrawList();
    ImU32 dark = ImGui::GetColorU32(ImVec4(0, 0, 0, alpha * 0.7f));
    ImU32 light = ImGui::GetColorU32(ImVec4(1, 1, 1, alpha));
    const ImVec2 dirs[4] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
    for (int pass = 0; pass < 2; ++pass) {
        for (const ImVec2& d : dirs) {
            ImVec2 a(c.x + d.x * gap, c.y + d.y * gap);
            ImVec2 b(c.x + d.x * (gap + len), c.y + d.y * (gap + len));
            dl->AddLine(a, b, pass == 0 ? dark : light, pass == 0 ? 4.0f : 2.0f);
        }
    }
    dl->AddCircleFilled(c, 1.5f, light);
}

void Frame() {
    std::lock_guard<std::mutex> g(modelLock);
    if (!greeted) {
        greeted = true;
        menu->Notify(std::string("Fathom loaded. Press ") + core::KeyName(model.keyOpen) + " to open", ICON_TENT);
    }
    for (const std::string& n : tfgame::TakeNotes()) menu->Notify(n, ICON_INFO);
    if (menu->open && !settingsNote.empty()) {
        menu->Inform("Settings reset", settingsNote);
        settingsNote.clear();
    }
    DrawCrosshair();
    menu->Frame();
    model.menuOpen = menu->open;
    tfgame::SetMenu(menu->open, menu->focused);
    if (model.requestUnload) {
        model.requestUnload = false;
        unloadRequested = true;
    }
}

bool WaitForGame() {
    std::string err, lastErr;
    for (int i = 0; i < 2400 && !unloadRequested; ++i) {
        if (mono::Load(err)) {
            if (!monoThread) monoThread = mono::Attach();
            if (monoThread && mono::FindImage("Assembly-CSharp") && tfgame::Prepare(err)) return true;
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
    tfgame::SetMenu(false, false);
    tfgame::RequestStop();
    ULONGLONG start = GetTickCount64(), told = 0;
    while (!tfgame::Stopped()) {
        Sleep(20);
        ULONGLONG waited = GetTickCount64() - start;
        if (waited >= 3000 && waited - told >= 10000) {
            told = waited;
            LOG("waiting for the game to draw a frame so the cheats can be switched off");
        }
    }
    bool safe = tfgame::SafeToUnload();
    if (!safe) LOG("the menu file stays loaded but does nothing until the game closes");
    {
        std::lock_guard<std::mutex> g(modelLock);
        core::SaveSettings(model);
    }
    if (!overlay::Stop()) safe = false;
    MH_DisableHook(MH_ALL_HOOKS);
    Sleep(150);
    MH_Uninitialize();
    menu.reset();
    if (ImGui::GetCurrentContext()) ImGui::DestroyContext();
    Sleep(300);
    if (monoThread) mono::Detach(monoThread);
    monoThread = nullptr;
    LOG("unloaded");
    slog::Close();
    return safe;
}

DWORD WINAPI MainThread(void*) {
    slog::Open(dir + L"\\fathom.log");
    LOG("Fathom for The Forest starting");
    if (!WaitForGame()) {
        LOG("gave up waiting for the game");
        if (monoThread) mono::Detach(monoThread);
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
        theforest::BuildFeatures(model);
        model.settingsPath = Narrow(dir + L"\\settings.json");
        model.backupSaves = [] { return BackupSaves(); };
        model.openFolder = [] { ShellExecuteW(nullptr, L"open", dir.c_str(), nullptr, nullptr, SW_SHOWNORMAL); };
        tfgame::SetFolder(dir);
        tfgame::Wire(model, modelLock);
        LoadSettingsFile();
        menu = std::make_unique<ui::Menu>(model);
        menu->SyncFromModel();
        menu->open = false;
    }

    MH_Initialize();
    overlay::Callbacks cb;
    cb.frame = [] { Frame(); };
    cb.wantsInput = [] { return menu && menu->open && menu->focused; };
    cb.wantsKeyboard = [] { return true; };
    cb.logoReady = [](uint64_t tex) {
        std::lock_guard<std::mutex> g(modelLock);
        model.logoTexture = tex;
    };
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
    if (overlayOk && !tfgame::Start(err)) {
        LOG("could not connect: %s", err.c_str());
        std::lock_guard<std::mutex> g(modelLock);
        for (core::Feature& f : model.features) {
            f.available = false;
            f.missing = "Could not connect to the game";
        }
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
