#include "core/mcbe_features.h"
#include "core/model.h"
#include "game/game.h"
#include "game/mobicons.h"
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
#include <chrono>
#include <filesystem>
#include <future>
#include <memory>
#include <mutex>
#include <optional>
#include <vector>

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

std::string Utf8(const std::wstring& w) {
    if (w.empty()) return {};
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

fs::path Roaming() {
    PWSTR p = nullptr;
    fs::path out;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_RoamingAppData, 0, nullptr, &p)) && p) out = p;
    if (p) CoTaskMemFree(p);
    return out;
}

std::wstring MenuFolder() {
    fs::path root = Roaming();
    if (root.empty()) return {};
    fs::path f = root / L"Minecraft Bedrock" / L"fathom";
    std::error_code ec;
    fs::create_directories(f, ec);
    return f.wstring();
}

std::string BackupWorlds() {
    try {
        fs::path users = Roaming() / L"Minecraft Bedrock" / L"Users";
        std::error_code ec;
        if (!fs::is_directory(users, ec)) {
            LOG("world backup skipped: no Minecraft Bedrock user folder");
            return {};
        }
        SYSTEMTIME t;
        GetLocalTime(&t);
        wchar_t stamp[80];
        swprintf_s(stamp, L"Worlds_%04d-%02d-%02d_%02d-%02d-%02d", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond);
        fs::path root = fs::path(dir) / L"world-backups";
        fs::path dst = root / stamp;
        int copied = 0;
        for (fs::directory_iterator it(users, ec), end; !ec && it != end; it.increment(ec)) {
            fs::path src = it->path() / L"games" / L"com.mojang" / L"minecraftWorlds";
            std::error_code e2;
            if (!fs::is_directory(src, e2)) continue;
            fs::path to = dst / it->path().filename();
            fs::create_directories(to);
            fs::copy(src, to, fs::copy_options::recursive | fs::copy_options::overwrite_existing);
            ++copied;
        }
        if (!copied) {
            LOG("world backup skipped: no worlds found");
            return {};
        }
        LOG("worlds backed up to world-backups\\%s", Utf8(stamp).c_str());
        return Utf8(dst.wstring());
    } catch (...) {
        LOG("world backup failed");
        return {};
    }
}

std::string SavedText(std::optional<core::Model>& kept) {
    kept.reset();
    if (!game::HasKept()) return core::SettingsText(model);
    kept.emplace(model);
    game::KeptView(*kept);
    return core::SettingsText(*kept);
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
    for (const std::string& n : game::TakeNotes()) menu->Notify(n, ICON_INFO);
    if (menu->open && !settingsNote.empty()) {
        menu->Inform("Settings reset", settingsNote);
        settingsNote.clear();
    }
    game::Frame(model, *menu);
    menu->Frame();
    model.menuOpen = menu->open;
    game::SetMenuState(menu->open, menu->focused);
    if (model.requestUnload) {
        model.requestUnload = false;
        unloadRequested = true;
    }
}

bool Unload() {
    LOG("unloading");
    {
        std::lock_guard<std::mutex> g(modelLock);
        if (menu) menu->open = false;
        std::optional<core::Model> kept;
        SavedText(kept);
        core::SaveSettings(kept ? *kept : model);
        game::BeginUnload();
        core::DisableAll(model);
    }
    game::SetMenuState(false, false);
    bool safe = game::Shutdown();
    bool overlaySafe = overlay::Stop();
    safe = game::Detach() && safe;
    MH_DisableHook(MH_ALL_HOOKS);
    Sleep(150);
    if (!safe) {
        {
            std::lock_guard<std::mutex> g(modelLock);
            menu.reset();
        }
        if (ImGui::GetCurrentContext()) ImGui::DestroyContext();
        LOG("the menu is off, the menu file stays loaded until the game closes");
        glog::Close();
        return false;
    }
    MH_Uninitialize();
    {
        std::lock_guard<std::mutex> g(modelLock);
        menu.reset();
    }
    if (ImGui::GetCurrentContext()) ImGui::DestroyContext();
    if (!overlaySafe) LOG("the menu file stays loaded but does nothing until the game closes");
    LOG("unloaded");
    glog::Close();
    return overlaySafe;
}

DWORD WINAPI MainThread(void*) {
    glog::Open(dir + L"\\fathom.log");
    LOG("Fathom for Minecraft: Bedrock Edition starting, game %s", game::GameVersion().c_str());

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.LogFilename = nullptr;
    io.ConfigFlags |= ImGuiConfigFlags_NoMouseCursorChange;
    ui::LoadFonts();

    MH_Initialize();
    std::string why;
    bool attached = game::Attach(why);

    {
        std::lock_guard<std::mutex> g(modelLock);
        mcbe::BuildFeatures(model);
        model.settingsPath = Utf8(dir + L"\\settings.json");
        model.backupSaves = [] { return BackupWorlds(); };
        model.openFolder = [] { ShellExecuteW(nullptr, L"open", dir.c_str(), nullptr, nullptr, SW_SHOWNORMAL); };
        game::SetFolder(dir);
        game::Wire(model);
        LoadSettingsFile();
        game::LoadKept(model, dir);
        if (!attached) {
            LOG("could not connect to the game: %s", why.c_str());
            for (core::Feature& f : model.features) {
                if (f.tab == model.pickTab) continue;
                f.available = false;
                f.missing = "Could not connect to the game";
            }
        }
        menu = std::make_unique<ui::Menu>(model);
        menu->SyncFromModel();
        menu->open = false;
    }

    overlay::Callbacks cb;
    cb.frame = [] { Frame(); };
    cb.wantsInput = [] { return menu && menu->open && menu->focused; };
    cb.wantsKeyboard = [] { return true; };
    cb.filter = [](UINT msg, WPARAM w, LPARAM l) { return game::Filter(msg, w, l); };
    cb.atlasReady = [](const ui::Atlas& a, uint64_t tex) {
        std::lock_guard<std::mutex> g(modelLock);
        model.iconTexture = tex;
        model.icons.clear();
        for (const auto& [id, r] : a.rects) {
            std::string key = id;
            if (id.rfind("mob_", 0) == 0) key = "summon " + id.substr(4);
            else if (id.rfind("item_", 0) == 0) key = "minecraft:" + id.substr(5);
            model.icons[key] = {r.u0, r.v0, r.u1, r.v1};
        }
    };
    cb.logoReady = [](uint64_t tex) {
        std::lock_guard<std::mutex> g(modelLock);
        model.logoTexture = tex;
    };
    cb.folder = dir;
    if (!overlay::Start(cb)) {
        LOG("overlay failed to start");
        unloadRequested = true;
    }

    std::atomic<bool> iconStop{false};
    std::vector<std::string> mobIds = game::MobIds();
    std::vector<mobicons::ItemPic> itemPics = game::ItemPics();
    std::vector<mobicons::BuildPic> buildPics = game::BuildPics();
    std::wstring iconDir = dir + L"\\mob_icons";
    std::string iconStamp = mobicons::Stamp(game::GameVersion(), mobIds, itemPics, buildPics);
    std::future<int> iconJob = std::async(std::launch::async, [&iconStop, mobIds, itemPics, buildPics, iconDir, iconStamp] {
        return mobicons::Make(iconDir, mobicons::GamePacks(), mobIds, itemPics, buildPics, iconStamp, iconStop);
    });
    bool iconsDone = false;

    std::wstring settingsFile = dir + L"\\settings.json";
    std::string lastText;
    {
        std::lock_guard<std::mutex> g(modelLock);
        std::optional<core::Model> kept;
        lastText = SavedText(kept);
    }
    auto knownTime = FileTime(settingsFile);
    ULONGLONG lastSync = 0;
    while (!unloadRequested) {
        Sleep(50);
        ULONGLONG now = GetTickCount64();
        if (!iconsDone && iconJob.valid() && iconJob.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
            iconsDone = true;
            if (iconJob.get() > 0) overlay::LoadAtlas(iconDir);
        }
        if (now - lastSync < 500) continue;
        lastSync = now;
        std::lock_guard<std::mutex> g(modelLock);
        std::optional<core::Model> kept;
        std::string text = SavedText(kept);
        auto t = FileTime(settingsFile);
        if (text != lastText) {
            core::SaveSettings(kept ? *kept : model);
            lastText = text;
            knownTime = FileTime(settingsFile);
        } else if (t != knownTime && t != fs::file_time_type::min()) {
            LoadSettingsFile();
            menu->SyncFromModel();
            lastText = SavedText(kept);
            knownTime = t;
            LOG("settings reloaded from the app");
        }
    }
    iconStop = true;
    if (iconJob.valid()) iconJob.wait();
    if (Unload()) FreeLibraryAndExitThread(self, 0);
    ExitThread(0);
}

DWORD WINAPI Release(void*) {
    Sleep(300);
    FreeLibraryAndExitThread(self, 0);
}

DWORD Refuse(DWORD code, const std::string& why) {
    glog::Open(dir + L"\\fathom.log");
    LOG("Fathom for Minecraft: Bedrock Edition refused to start: %s", why.c_str());
    glog::Close();
    started = false;
    HANDLE t = CreateThread(nullptr, 0, Release, nullptr, 0, nullptr);
    if (t) CloseHandle(t);
    return code;
}

}

extern "C" __declspec(dllexport) DWORD WINAPI FathomInject(LPVOID) {
    if (started.exchange(true)) return 2;
    dir = MenuFolder();
    if (dir.empty()) {
        started = false;
        return 0;
    }
    std::string why;
    if (!game::RightGame(why)) return Refuse(4, why);
    if (!game::KnownBuild(why)) return Refuse(6, why);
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
