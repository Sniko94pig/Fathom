#include "core/model.h"
#include "launcher/art.h"
#include "launcher/games.h"
#include "launcher/home.h"
#include "launcher/logview.h"
#include "launcher/inject.h"
#include "launcher/game_inject.h"
#include "launcher/mc_link.h"
#include "launcher/live.h"
#include "launcher/soon.h"
#include "launcher/maps.h"
#include "core/sn1_features.h"
#include "core/sotf_features.h"
#include "core/mc_features.h"
#include "core/ultrakill_features.h"
#include "core/gd_features.h"
#include "core/bl3_features.h"
#include "core/gtav_features.h"
#include "core/cyberpunk_features.h"
#include "core/fnaf1_features.h"
#include "core/gorillatag_features.h"
#include "core/thrillofthefight_features.h"
#include "core/schedule1_features.h"
#include "core/cookieclicker_features.h"
#include "core/mcbe_features.h"
#include "core/theforest_features.h"
#include "launcher/prefs.h"
#include "launcher/menu_files.h"
#include "launcher/backups.h"
#include "ui/icons.h"
#include "ui/atlas.h"
#include "common/dx12_texture.h"
#include "ui/menu.h"
#include "ui/ui.h"
#include "imgui.h"
#include "imgui_impl_win32.h"
#include "imgui_impl_dx12.h"
#include <d3d12.h>
#include <dxgi1_5.h>
#include <tchar.h>
#include <dwmapi.h>
#include <shellapi.h>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstring>
#include <vector>
#include <filesystem>
#include <string>
#include <thread>
#include <unordered_map>

#ifdef _DEBUG
#define DX12_ENABLE_DEBUG_LAYER
#endif

#ifdef DX12_ENABLE_DEBUG_LAYER
#include <dxgidebug.h>
#pragma comment(lib, "dxguid.lib")
#endif

static const int APP_NUM_FRAMES_IN_FLIGHT = 2;
static const int APP_NUM_BACK_BUFFERS = 2;
static const int APP_SRV_HEAP_SIZE = 256;

struct FrameContext
{
    ID3D12CommandAllocator*     CommandAllocator;
    UINT64                      FenceValue;
};

struct ExampleDescriptorHeapAllocator
{
    ID3D12DescriptorHeap*       Heap = nullptr;
    D3D12_DESCRIPTOR_HEAP_TYPE  HeapType = D3D12_DESCRIPTOR_HEAP_TYPE_NUM_TYPES;
    D3D12_CPU_DESCRIPTOR_HANDLE HeapStartCpu;
    D3D12_GPU_DESCRIPTOR_HANDLE HeapStartGpu;
    UINT                        HeapHandleIncrement;
    ImVector<int>               FreeIndices;

    void Create(ID3D12Device* device, ID3D12DescriptorHeap* heap)
    {
        IM_ASSERT(Heap == nullptr && FreeIndices.empty());
        Heap = heap;
        D3D12_DESCRIPTOR_HEAP_DESC desc = heap->GetDesc();
        HeapType = desc.Type;
        HeapStartCpu = Heap->GetCPUDescriptorHandleForHeapStart();
        HeapStartGpu = Heap->GetGPUDescriptorHandleForHeapStart();
        HeapHandleIncrement = device->GetDescriptorHandleIncrementSize(HeapType);
        FreeIndices.reserve((int)desc.NumDescriptors);
        for (int n = desc.NumDescriptors; n > 0; n--)
            FreeIndices.push_back(n - 1);
    }
    void Destroy()
    {
        Heap = nullptr;
        FreeIndices.clear();
    }
    void Alloc(D3D12_CPU_DESCRIPTOR_HANDLE* out_cpu_desc_handle, D3D12_GPU_DESCRIPTOR_HANDLE* out_gpu_desc_handle)
    {
        IM_ASSERT(FreeIndices.Size > 0);
        int idx = FreeIndices.back();
        FreeIndices.pop_back();
        out_cpu_desc_handle->ptr = HeapStartCpu.ptr + (idx * HeapHandleIncrement);
        out_gpu_desc_handle->ptr = HeapStartGpu.ptr + (idx * HeapHandleIncrement);
    }
    void Free(D3D12_CPU_DESCRIPTOR_HANDLE out_cpu_desc_handle, D3D12_GPU_DESCRIPTOR_HANDLE out_gpu_desc_handle)
    {
        int cpu_idx = (int)((out_cpu_desc_handle.ptr - HeapStartCpu.ptr) / HeapHandleIncrement);
        int gpu_idx = (int)((out_gpu_desc_handle.ptr - HeapStartGpu.ptr) / HeapHandleIncrement);
        IM_ASSERT(cpu_idx == gpu_idx);
        FreeIndices.push_back(cpu_idx);
    }
};

static FrameContext                 g_frameContext[APP_NUM_FRAMES_IN_FLIGHT] = {};
static UINT                         g_frameIndex = 0;

static ID3D12Device*                g_pd3dDevice = nullptr;
static ID3D12DescriptorHeap*        g_pd3dRtvDescHeap = nullptr;
static ID3D12DescriptorHeap*        g_pd3dSrvDescHeap = nullptr;
static ExampleDescriptorHeapAllocator g_pd3dSrvDescHeapAlloc;
static ID3D12CommandQueue*          g_pd3dCommandQueue = nullptr;
static ID3D12GraphicsCommandList*   g_pd3dCommandList = nullptr;
static ID3D12Fence*                 g_fence = nullptr;
static HANDLE                       g_fenceEvent = nullptr;
static UINT64                       g_fenceLastSignaledValue = 0;
static IDXGISwapChain3*             g_pSwapChain = nullptr;
static bool                         g_SwapChainTearingSupport = false;
static bool                         g_SwapChainOccluded = false;
static HANDLE                       g_hSwapChainWaitableObject = nullptr;
static ID3D12Resource*              g_mainRenderTargetResource[APP_NUM_BACK_BUFFERS] = {};
static D3D12_CPU_DESCRIPTOR_HANDLE  g_mainRenderTargetDescriptor[APP_NUM_BACK_BUFFERS] = {};

bool CreateDeviceD3D(HWND hWnd);
void CleanupDeviceD3D();
void CreateRenderTarget();
void CleanupRenderTarget();
void WaitForPendingOperations();
FrameContext* WaitForNextFrameContext();
LRESULT WINAPI WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);


static std::string Narrow(const std::wstring& w)
{
    int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), nullptr, 0, nullptr, nullptr);
    std::string s(n, '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), s.data(), n, nullptr, nullptr);
    return s;
}

static std::wstring ExeDir()
{
    wchar_t path[MAX_PATH];
    GetModuleFileNameW(nullptr, path, MAX_PATH);
    return std::filesystem::path(path).parent_path().wstring();
}

static std::filesystem::file_time_type FileTime(const std::wstring& path)
{
    std::error_code ec;
    auto t = std::filesystem::last_write_time(path, ec);
    return ec ? std::filesystem::file_time_type::min() : t;
}

static SIZE ClientSize(float scale)
{
    return SIZE{ (LONG)std::lround(960.0f * scale), (LONG)std::lround(620.0f * scale) };
}

static float g_uiScale = 1.0f;
static float g_dpi = 1.0f;
static bool g_dpiMoved = false;

static void FitWindow(HWND hwnd, float from, float to)
{
    if (IsZoomed(hwnd) || from <= 0.0f)
        return;
    RECT c;
    GetClientRect(hwnd, &c);
    float k = to / from;
    RECT r = { 0, 0, (LONG)std::lround((c.right - c.left) * k), (LONG)std::lround((c.bottom - c.top) * k) };
    DWORD style = (DWORD)GetWindowLongPtrW(hwnd, GWL_STYLE);
    AdjustWindowRectEx(&r, style, FALSE, 0);
    SetWindowPos(hwnd, nullptr, 0, 0, r.right - r.left, r.bottom - r.top, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
}

int WINAPI WinMain(HINSTANCE, HINSTANCE, LPSTR cmd, int)
{
    if (cmd && strstr(cmd, "--inject"))
    {
        bool ok = false;
        inject::Inject(inject::Locate(), ok);
        return ok ? 0 : 1;
    }
    HANDLE single = CreateMutexW(nullptr, TRUE, L"FathomLauncherSingleInstance");
    if (GetLastError() == ERROR_ALREADY_EXISTS)
    {
        HWND other = FindWindowW(L"FathomLauncher", nullptr);
        if (other) { ShowWindow(other, SW_RESTORE); SetForegroundWindow(other); }
        return 0;
    }

    ImGui_ImplWin32_EnableDpiAwareness();

    core::Model model;
    core::BuildFeatures(model);
    core::Model sn1Model;
    sn1::BuildFeatures(sn1Model);
    launcher::Home home;
    home.paths = inject::Locate();
    home.sn1Paths = gameinject::Locate(gameinject::kSubnautica);
    std::wstring sn1SettingsPath = home.sn1Paths.found ? home.sn1Paths.settings : (std::filesystem::path(ExeDir()) / L"subnautica-settings.json").wstring();
    if (home.sn1Paths.found) { std::error_code ec; std::filesystem::create_directories(home.sn1Paths.folder, ec); }
    sn1Model.settingsPath = Narrow(sn1SettingsPath);
    std::wstring settingsPath = home.paths.found ? home.paths.settings : L"settings.json";
    if (home.paths.found) { std::error_code ec; std::filesystem::create_directories(home.paths.folder, ec); }
    model.settingsPath = Narrow(settingsPath);
    for (core::Feature& f : model.features)
    {
        f.available = false;
        f.missing = "Turn this on inside the game.";
    }
    model.backupSaves = [] { return inject::BackupSaves(); };
    std::string settingsNotes;
    auto loadChecked = [&settingsNotes](core::Model& m, const char* game) {
        m.modsRestored = true;
        m.keepFileMods = true;
        std::string note = core::LoadSettingsChecked(m);
        if (!note.empty()) settingsNotes += (settingsNotes.empty() ? "" : "\n\n") + std::string(game) + ": " + note;
    };
    loadChecked(model, "Subnautica 2");
    std::string lastText = core::SettingsText(model, false);
    auto knownTime = FileTime(settingsPath);
    for (core::Feature& f : sn1Model.features)
    {
        f.available = false;
        f.missing = "Turn this on inside the game.";
    }
    sn1Model.backupSaves = [&home] { return gameinject::BackupSaves(gameinject::kSubnautica, home.sn1Paths); };
    loadChecked(sn1Model, "Subnautica");
    std::string sn1LastText = core::SettingsText(sn1Model, false);
    auto sn1KnownTime = FileTime(sn1SettingsPath);
    core::Model sotfModel;
    sotf::BuildFeatures(sotfModel);
    home.sotfPaths = gameinject::Locate(gameinject::kSonsOfTheForest);
    std::wstring sotfSettingsPath = home.sotfPaths.found ? home.sotfPaths.settings : (std::filesystem::path(ExeDir()) / L"sonsoftheforest-settings.json").wstring();
    if (home.sotfPaths.found) { std::error_code ec; std::filesystem::create_directories(home.sotfPaths.folder, ec); }
    sotfModel.settingsPath = Narrow(sotfSettingsPath);
    for (core::Feature& f : sotfModel.features)
    {
        f.available = false;
        f.missing = "Turn this on inside the game.";
    }
    sotfModel.backupSaves = [&home] { return gameinject::BackupSaves(gameinject::kSonsOfTheForest, home.sotfPaths); };
    loadChecked(sotfModel, "Sons of the Forest");
    std::string sotfLastText = core::SettingsText(sotfModel, false);
    auto sotfKnownTime = FileTime(sotfSettingsPath);
    core::Model mcModel;
    mc::BuildFeatures(mcModel);
    mcModel.settingsPath = Narrow((std::filesystem::path(ExeDir()) / L"minecraft-settings.json").wstring());
    loadChecked(mcModel, "Minecraft");
    std::string mcLastText = core::SettingsText(mcModel);
    std::unordered_map<std::string, std::pair<long long, ULONGLONG>> mcPending;
    std::unordered_map<std::string, ULONGLONG> mcSliders;
    for (core::Feature& f : mcModel.features)
    {
        f.available = false;
        f.apply = [&mcPending, &mcSliders](core::Feature& f) {
            ULONGLONG t = GetTickCount64();
            if (f.kind == core::Kind::Slider)
            {
                mcSliders[f.id] = t;
                return;
            }
            nlohmann::json cmd = mc::Command(f);
            if (cmd.is_null())
                return;
            long long seq = launcher::mclink::Send(cmd);
            if (f.kind == core::Kind::Toggle)
                mcPending[f.id] = { seq, t };
        };
    }
    mcModel.allOff = [&mcModel, &mcPending](bool on) {
        ULONGLONG t = GetTickCount64();
        long long seq = launcher::mclink::Send({ { "op", "alloff" }, { "on", on } });
        mcModel.unselected = on;
        mcPending["alloff"] = { seq, t };
        if (!on && mcModel.inWorld)
            mcModel.heldCount = 0;
        for (core::Feature& f : mcModel.features)
        {
            if (!f.counts || f.kind != core::Kind::Toggle)
                continue;
            if (!on)
                mcPending.erase(f.id);
            else if (f.on)
            {
                f.on = false;
                mcPending[f.id] = { seq, t };
            }
        }
    };
    mcModel.clearAll = [&mcModel, &mcPending]() {
        ULONGLONG t = GetTickCount64();
        long long seq = launcher::mclink::Send({ { "op", "clearall" } });
        mcModel.unselected = false;
        mcModel.heldCount = 0;
        mcPending["alloff"] = { seq, t };
        for (core::Feature& f : mcModel.features)
        {
            if (!f.counts || f.kind != core::Kind::Toggle || !f.on)
                continue;
            f.on = false;
            mcPending[f.id] = { seq, t };
        }
    };
    const std::string gotoHint = mcModel.find("b_goto") ? mcModel.find("b_goto")->hint : std::string();
    const std::filesystem::path mcJar = std::filesystem::path(ExeDir()) / L"fathom_mc.jar";
    const std::string mcAgent = std::string("Fathom/") + FATHOM_VERSION + " (github.com/Sniko94pig/Fathom)";
    core::Model ukModel;
    uk::BuildFeatures(ukModel);
    home.ukPaths = gameinject::Locate(gameinject::kUltrakill);
    std::wstring ukSettingsPath = home.ukPaths.found ? home.ukPaths.settings : (std::filesystem::path(ExeDir()) / L"ultrakill-settings.json").wstring();
    if (home.ukPaths.found) { std::error_code ec; std::filesystem::create_directories(home.ukPaths.folder, ec); }
    ukModel.settingsPath = Narrow(ukSettingsPath);
    for (core::Feature& f : ukModel.features)
    {
        f.available = false;
        f.missing = "Turn this on inside the game.";
    }
    ukModel.backupSaves = [&home] { return gameinject::BackupSaves(gameinject::kUltrakill, home.ukPaths); };
    loadChecked(ukModel, "ULTRAKILL");
    std::string ukLastText = core::SettingsText(ukModel, false);
    auto ukKnownTime = FileTime(ukSettingsPath);
    core::Model gdModel;
    gd::BuildFeatures(gdModel);
    home.gdPaths = gameinject::Locate(gameinject::kGeometryDash);
    std::wstring gdSettingsPath = home.gdPaths.found ? home.gdPaths.settings : (std::filesystem::path(ExeDir()) / L"geometrydash-settings.json").wstring();
    if (home.gdPaths.found) { std::error_code ec; std::filesystem::create_directories(home.gdPaths.folder, ec); }
    gdModel.settingsPath = Narrow(gdSettingsPath);
    for (core::Feature& f : gdModel.features)
    {
        f.available = false;
        f.missing = "Turn this on inside the game.";
    }
    gdModel.backupSaves = [&home] { return gameinject::BackupSaves(gameinject::kGeometryDash, home.gdPaths); };
    loadChecked(gdModel, "Geometry Dash");
    std::string gdLastText = core::SettingsText(gdModel, false);
    auto gdKnownTime = FileTime(gdSettingsPath);
    core::Model bl3Model;
    bl3::BuildFeatures(bl3Model);
    home.bl3Paths = gameinject::Locate(gameinject::kBorderlands3);
    std::wstring bl3SettingsPath = home.bl3Paths.found ? home.bl3Paths.settings : (std::filesystem::path(ExeDir()) / L"borderlands3-settings.json").wstring();
    if (home.bl3Paths.found) { std::error_code ec; std::filesystem::create_directories(home.bl3Paths.folder, ec); }
    bl3Model.settingsPath = Narrow(bl3SettingsPath);
    for (core::Feature& f : bl3Model.features)
    {
        f.available = false;
        f.missing = "Turn this on inside the game.";
    }
    bl3Model.backupSaves = [&home] { return gameinject::BackupSaves(gameinject::kBorderlands3, home.bl3Paths); };
    loadChecked(bl3Model, "Borderlands 3");
    std::string bl3LastText = core::SettingsText(bl3Model, false);
    auto bl3KnownTime = FileTime(bl3SettingsPath);
    core::Model gtavModel;
    gtav::BuildFeatures(gtavModel);
    home.gtavPaths = gameinject::Locate(gameinject::kGtav);
    std::wstring gtavSettingsPath = home.gtavPaths.found ? home.gtavPaths.settings : (std::filesystem::path(ExeDir()) / L"gtav-settings.json").wstring();
    if (home.gtavPaths.found) { std::error_code ec; std::filesystem::create_directories(home.gtavPaths.folder, ec); }
    gtavModel.settingsPath = Narrow(gtavSettingsPath);
    for (core::Feature& f : gtavModel.features)
    {
        f.available = false;
        f.missing = "Turn this on inside the game.";
    }
    gtavModel.backupSaves = [&home] { return gameinject::BackupSaves(gameinject::kGtav, home.gtavPaths); };
    loadChecked(gtavModel, "Grand Theft Auto V");
    std::string gtavLastText = core::SettingsText(gtavModel, false);
    auto gtavKnownTime = FileTime(gtavSettingsPath);
    core::Model cpModel;
    cyberpunk::BuildFeatures(cpModel);
    home.cpPaths = gameinject::Locate(gameinject::kCyberpunk);
    std::wstring cpSettingsPath = home.cpPaths.found ? home.cpPaths.settings : (std::filesystem::path(ExeDir()) / L"cyberpunk-settings.json").wstring();
    if (home.cpPaths.found) { std::error_code ec; std::filesystem::create_directories(home.cpPaths.folder, ec); }
    cpModel.settingsPath = Narrow(cpSettingsPath);
    for (core::Feature& f : cpModel.features)
    {
        f.available = false;
        f.missing = "Turn this on inside the game.";
    }
    cpModel.backupSaves = [&home] { return gameinject::BackupSaves(gameinject::kCyberpunk, home.cpPaths); };
    loadChecked(cpModel, "Cyberpunk 2077");
    std::string cpLastText = core::SettingsText(cpModel, false);
    auto cpKnownTime = FileTime(cpSettingsPath);
    core::Model fnafModel;
    fnaf1::BuildFeatures(fnafModel);
    home.fnafPaths = gameinject::Locate(gameinject::kFnaf1);
    std::wstring fnafSettingsPath = home.fnafPaths.found ? home.fnafPaths.settings : (std::filesystem::path(ExeDir()) / L"fnaf1-settings.json").wstring();
    if (home.fnafPaths.found) { std::error_code ec; std::filesystem::create_directories(home.fnafPaths.folder, ec); }
    fnafModel.settingsPath = Narrow(fnafSettingsPath);
    for (core::Feature& f : fnafModel.features)
    {
        f.available = false;
        f.missing = "Turn this on inside the game.";
    }
    fnafModel.backupSaves = [&home] { return gameinject::BackupSaves(gameinject::kFnaf1, home.fnafPaths); };
    loadChecked(fnafModel, "Five Nights at Freddy's");
    std::string fnafLastText = core::SettingsText(fnafModel, false);
    auto fnafKnownTime = FileTime(fnafSettingsPath);
    core::Model gtModel;
    gorillatag::BuildFeatures(gtModel);
    home.gtPaths = gameinject::Locate(gameinject::kGorillaTag);
    std::wstring gtSettingsPath = home.gtPaths.found ? home.gtPaths.settings : (std::filesystem::path(ExeDir()) / L"gorillatag-settings.json").wstring();
    if (home.gtPaths.found) { std::error_code ec; std::filesystem::create_directories(home.gtPaths.folder, ec); }
    gtModel.settingsPath = Narrow(gtSettingsPath);
    for (core::Feature& f : gtModel.features)
    {
        f.available = false;
        f.missing = "Turn this on inside the game. The modules you had on come back on when you inject.";
    }
    loadChecked(gtModel, "Gorilla Tag");
    std::string gtLastText = core::SettingsText(gtModel, false);
    auto gtKnownTime = FileTime(gtSettingsPath);
    core::Model totfModel;
    thrillofthefight::BuildFeatures(totfModel);
    home.totfPaths = gameinject::Locate(gameinject::kThrillOfTheFight);
    std::wstring totfSettingsPath = home.totfPaths.found ? home.totfPaths.settings : (std::filesystem::path(ExeDir()) / L"thrillofthefight-settings.json").wstring();
    if (home.totfPaths.found) { std::error_code ec; std::filesystem::create_directories(home.totfPaths.folder, ec); }
    totfModel.settingsPath = Narrow(totfSettingsPath);
    for (core::Feature& f : totfModel.features)
    {
        f.available = false;
        f.missing = "Turn this on inside the game.";
    }
    loadChecked(totfModel, "The Thrill of the Fight");
    std::string totfLastText = core::SettingsText(totfModel, false);
    auto totfKnownTime = FileTime(totfSettingsPath);
    core::Model s1Model;
    schedule1::BuildFeatures(s1Model);
    home.s1Paths = gameinject::Locate(gameinject::kScheduleI);
    std::wstring s1SettingsPath = home.s1Paths.found ? home.s1Paths.settings : (std::filesystem::path(ExeDir()) / L"schedule1-settings.json").wstring();
    if (home.s1Paths.found) { std::error_code ec; std::filesystem::create_directories(home.s1Paths.folder, ec); }
    s1Model.settingsPath = Narrow(s1SettingsPath);
    for (core::Feature& f : s1Model.features)
    {
        f.available = false;
        f.missing = "Turn this on inside the game.";
    }
    s1Model.backupSaves = [&home] { return gameinject::BackupSaves(gameinject::kScheduleI, home.s1Paths); };
    loadChecked(s1Model, "Schedule I");
    std::string s1LastText = core::SettingsText(s1Model, false);
    auto s1KnownTime = FileTime(s1SettingsPath);
    core::Model ccModel;
    cookieclicker::BuildFeatures(ccModel);
    home.ccPaths = gameinject::Locate(gameinject::kCookieClicker);
    std::wstring ccSettingsPath = home.ccPaths.found ? home.ccPaths.settings : (std::filesystem::path(ExeDir()) / L"cookieclicker-settings.json").wstring();
    if (home.ccPaths.found) { std::error_code ec; std::filesystem::create_directories(home.ccPaths.folder, ec); }
    ccModel.settingsPath = Narrow(ccSettingsPath);
    for (core::Feature& f : ccModel.features)
    {
        f.available = false;
        f.missing = "Turn this on inside the game.";
    }
    ccModel.backupSaves = [&home] { return gameinject::BackupSaves(gameinject::kCookieClicker, home.ccPaths); };
    loadChecked(ccModel, "Cookie Clicker");
    std::string ccLastText = core::SettingsText(ccModel, false);
    auto ccKnownTime = FileTime(ccSettingsPath);
    core::Model beModel;
    mcbe::BuildFeatures(beModel);
    home.bePaths = gameinject::Locate(gameinject::kMinecraftBedrock);
    std::wstring beSettingsPath = home.bePaths.found ? home.bePaths.settings : (std::filesystem::path(ExeDir()) / L"mcbe-settings.json").wstring();
    if (home.bePaths.found) { std::error_code ec; std::filesystem::create_directories(home.bePaths.folder, ec); }
    beModel.settingsPath = Narrow(beSettingsPath);
    for (core::Feature& f : beModel.features)
    {
        f.available = false;
        f.missing = "Turn this on inside the game.";
    }
    beModel.backupSaves = [&home] { return gameinject::BackupSaves(gameinject::kMinecraftBedrock, home.bePaths); };
    loadChecked(beModel, "Minecraft: Bedrock Edition");
    std::string beLastText = core::SettingsText(beModel, false);
    auto beKnownTime = FileTime(beSettingsPath);
    core::Model forestModel;
    theforest::BuildFeatures(forestModel);
    home.forestPaths = gameinject::Locate(gameinject::kTheForest);
    std::wstring forestSettingsPath = home.forestPaths.found ? home.forestPaths.settings : (std::filesystem::path(ExeDir()) / L"theforest-settings.json").wstring();
    if (home.forestPaths.found) { std::error_code ec; std::filesystem::create_directories(home.forestPaths.folder, ec); }
    forestModel.settingsPath = Narrow(forestSettingsPath);
    for (core::Feature& f : forestModel.features)
    {
        f.available = false;
        f.missing = "Turn this on inside the game.";
    }
    forestModel.backupSaves = [&home] { return gameinject::BackupSaves(gameinject::kTheForest, home.forestPaths); };
    loadChecked(forestModel, "The Forest");
    std::string forestLastText = core::SettingsText(forestModel, false);
    auto forestKnownTime = FileTime(forestSettingsPath);

    launcher::live::Game sn2Live(model, L"Subnautica2-Win64-Shipping.exe");
    launcher::live::Game sn1Live(sn1Model, gameinject::kSubnautica.exe);
    launcher::live::Game sotfLive(sotfModel, gameinject::kSonsOfTheForest.exe);
    launcher::live::Game ukLive(ukModel, gameinject::kUltrakill.exe);
    launcher::live::Game gdLive(gdModel, gameinject::kGeometryDash.exe);
    launcher::live::Game bl3Live(bl3Model, gameinject::kBorderlands3.exe);
    launcher::live::Game gtavLive(gtavModel, gameinject::kGtav.exe);
    launcher::live::Game cpLive(cpModel, gameinject::kCyberpunk.exe);
    launcher::live::Game fnafLive(fnafModel, gameinject::kFnaf1.exe);
    launcher::live::Game gtLive(gtModel, gameinject::kGorillaTag.exe);
    launcher::live::Game totfLive(totfModel, gameinject::kThrillOfTheFight.exe, gameinject::kThrillOfTheFight.exe2);
    launcher::live::Game s1Live(s1Model, gameinject::kScheduleI.exe);
    s1Live.AskFirst("ask_first", { "base_*", "remove_spawned", "tp_deal", "list_builds", "list_customers" });
    launcher::live::Game ccLive(ccModel, gameinject::kCookieClicker.exe);
    launcher::live::Game beLive(beModel, gameinject::kMinecraftBedrock.exe);
    launcher::live::Game forestLive(forestModel, gameinject::kTheForest.exe);

    ui::Loader loader;
    loader.version = FATHOM_VERSION;
    loader.gameFound = home.paths.found;
    const std::wstring prefsPath = (std::filesystem::path(ExeDir()) / L"launcher.json").wstring();
    home.mapFoundPath = (std::filesystem::path(ExeDir()) / L"map-found.txt").wstring();
    launcher::LoadPrefs(loader.s, prefsPath);
    loader.s.startWithWindows = launcher::StartupEnabled();
    ui::LoaderSettings applied = loader.s;
    std::string prefsText = launcher::PrefsText(loader.s);

    g_dpi = std::clamp(ImGui_ImplWin32_GetDpiScaleForMonitor(MonitorFromPoint(POINT{ 0, 0 }, MONITOR_DEFAULTTOPRIMARY)), 1.0f, 4.0f);
    SIZE cs = ClientSize(loader.s.scale * g_dpi);
    DWORD style = WS_OVERLAPPEDWINDOW;
    g_uiScale = loader.s.scale * g_dpi;
    RECT wr = { 0, 0, cs.cx, cs.cy };
    AdjustWindowRectEx(&wr, style, FALSE, 0);
    WNDCLASSEXW wc = { sizeof(wc), CS_CLASSDC, WndProc, 0L, 0L, GetModuleHandle(nullptr), LoadIconW(GetModuleHandle(nullptr), MAKEINTRESOURCEW(1)), LoadCursor(nullptr, IDC_ARROW), nullptr, nullptr, L"FathomLauncher", nullptr };
    ::RegisterClassExW(&wc);
    HWND hwnd = ::CreateWindowW(wc.lpszClassName, L"Fathom", style, CW_USEDEFAULT, CW_USEDEFAULT, wr.right - wr.left, wr.bottom - wr.top, nullptr, nullptr, wc.hInstance, nullptr);
    BOOL dark = TRUE;
    DwmSetWindowAttribute(hwnd, 20, &dark, sizeof(dark));
    {
        float actual = std::clamp(ImGui_ImplWin32_GetDpiScaleForHwnd(hwnd), 1.0f, 4.0f);
        if (std::fabs(actual - g_dpi) > 0.01f)
        {
            FitWindow(hwnd, loader.s.scale * g_dpi, loader.s.scale * actual);
            g_dpi = actual;
            g_uiScale = loader.s.scale * g_dpi;
        }
    }

    if (!(cmd && strstr(cmd, "--minimized")))
    {
        MONITORINFO mi{ sizeof(mi) };
        if (GetMonitorInfoW(MonitorFromWindow(hwnd, MONITOR_DEFAULTTOPRIMARY), &mi))
        {
            RECT work = mi.rcWork;
            RECT cur;
            GetWindowRect(hwnd, &cur);
            LONG ww = work.right - work.left, wh = work.bottom - work.top;
            LONG nw = std::max<LONG>(cur.right - cur.left, (LONG)std::lround(ww * 0.8)), nh = std::max<LONG>(cur.bottom - cur.top, (LONG)std::lround(wh * 0.8));
            nw = std::min(nw, ww);
            nh = std::min(nh, wh);
            SetWindowPos(hwnd, nullptr, work.left + (ww - nw) / 2, work.top + (wh - nh) / 2, nw, nh, SWP_NOZORDER | SWP_NOACTIVATE);
        }
    }

    if (!CreateDeviceD3D(hwnd))
    {
        CleanupDeviceD3D();
        ::UnregisterClassW(wc.lpszClassName, wc.hInstance);
        MessageBoxW(nullptr, L"Your graphics card could not start DirectX 12.", L"Fathom", MB_ICONERROR);
        return 1;
    }

    if (loader.s.onTop)
        SetWindowPos(hwnd, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    ::ShowWindow(hwnd, cmd && strstr(cmd, "--minimized") ? SW_SHOWMINNOACTIVE : SW_SHOWDEFAULT);
    ::UpdateWindow(hwnd);

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    ui::LoadFonts();
    ui::LoadMonoFont();
    launcher::LogView logView;
    ui::Menu mainMenu(model);
    ui::Menu sn1Menu(sn1Model);
    ui::Menu sotfMenu(sotfModel);
    ui::Menu mcMenu(mcModel);
    ui::Menu ukMenu(ukModel);
    ui::Menu gdMenu(gdModel);
    ui::Menu bl3Menu(bl3Model);
    ui::Menu gtavMenu(gtavModel);
    ui::Menu cpMenu(cpModel);
    ui::Menu fnafMenu(fnafModel);
    ui::Menu gtMenu(gtModel);
    ui::Menu totfMenu(totfModel);
    ui::Menu s1Menu(s1Model);
    ui::Menu ccMenu(ccModel);
    ui::Menu beMenu(beModel);
    ui::Menu forestMenu(forestModel);
    std::vector<std::string> soonIds;
    std::vector<std::unique_ptr<core::Model>> soonModels;
    std::vector<std::unique_ptr<ui::Menu>> soonMenus;
    for (const launcher::SoonMenu& s : launcher::SoonMenus())
    {
        auto sm = std::make_unique<core::Model>();
        s.build(*sm);
        soonIds.push_back(s.id);
        soonMenus.push_back(std::make_unique<ui::Menu>(*sm));
        soonModels.push_back(std::move(sm));
    }
    std::vector<ui::Menu*> allMenus = { &mainMenu, &sn1Menu, &sotfMenu, &mcMenu, &ukMenu, &gdMenu, &bl3Menu, &gtavMenu, &cpMenu, &fnafMenu, &gtMenu, &totfMenu, &s1Menu, &ccMenu, &beMenu, &forestMenu };
    for (auto& sm : soonMenus)
        allMenus.push_back(sm.get());
    for (ui::Menu* mm : allMenus)
    {
        mm->embedded = true;
        mm->homePage = [&home, mm] {
            home.mine = mm->ActiveHome() == 1;
            home.maps = mm->ActiveHome() == 2;
            home.help = mm->ActiveHome() == 3;
            home.Draw();
        };
        mm->homeName = "Games";
        mm->homeIcon = ICON_LAYERS;
        mm->onHome = true;
        mm->showGameTabs = false;
        mm->onBack = [&] { home.game = -1; mainMenu.onHome = true; sn1Menu.onHome = true; sotfMenu.onHome = true; mcMenu.onHome = true; ukMenu.onHome = true; gdMenu.onHome = true; bl3Menu.onHome = true; gtavMenu.onHome = true; cpMenu.onHome = true; fnafMenu.onHome = true; gtMenu.onHome = true; totfMenu.onHome = true; s1Menu.onHome = true; ccMenu.onHome = true; beMenu.onHome = true; forestMenu.onHome = true; for (auto& sm : soonMenus) sm->onHome = true; };
        mm->loader = &loader;
        mm->uiScale = loader.s.scale * g_dpi;
    }
    ui::T().accent = ui::AccentColor(loader.s.accent);
    bool artRefresh = false, artWipe = false, downloading = false, updateAsked = false;
    ULONGLONG closeAt = 0;
    struct Watch
    {
        inject::GameState last = inject::GameState::NotRunning;
        ULONGLONG since = 0;
        bool tried = false;
    };
    Watch watch[15];
    auto openPath = [](const std::wstring& path) {
        std::error_code ec;
        std::filesystem::create_directories(path, ec);
        ShellExecuteW(nullptr, L"open", path.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
    };
    loader.openHome = [&] { openPath(ExeDir()); };
    loader.openBackups = [&] { openPath((std::filesystem::path(ExeDir()) / L"save-backups").wstring()); };
    loader.openGame = [&] { openPath(home.paths.folder); };
    loader.backupSaves = [&home] {
        std::string last;
        for (const std::string& p : { inject::BackupSaves(), gameinject::BackupSaves(gameinject::kSubnautica, home.sn1Paths),
                                      gameinject::BackupSaves(gameinject::kSonsOfTheForest, home.sotfPaths),
                                      gameinject::BackupSaves(gameinject::kUltrakill, home.ukPaths),
                                      gameinject::BackupSaves(gameinject::kGeometryDash, home.gdPaths),
                                      gameinject::BackupSaves(gameinject::kBorderlands3, home.bl3Paths),
                                      gameinject::BackupSaves(gameinject::kGtav, home.gtavPaths),
                                      gameinject::BackupSaves(gameinject::kCyberpunk, home.cpPaths),
                                      gameinject::BackupSaves(gameinject::kFnaf1, home.fnafPaths),
                                      gameinject::BackupSaves(gameinject::kGorillaTag, home.gtPaths),
                                      gameinject::BackupSaves(gameinject::kThrillOfTheFight, home.totfPaths),
                                      gameinject::BackupSaves(gameinject::kScheduleI, home.s1Paths),
                                      gameinject::BackupSaves(gameinject::kCookieClicker, home.ccPaths),
                                      gameinject::BackupSaves(gameinject::kMinecraftBedrock, home.bePaths),
                                      gameinject::BackupSaves(gameinject::kTheForest, home.forestPaths) })
            if (!p.empty())
                last = p;
        return last;
    };
    auto backupRoots = [&home] {
        std::vector<launcher::backups::Root> roots{ { (std::filesystem::path(ExeDir()) / L"save-backups").wstring(), nullptr } };
        if (home.ukPaths.found)
            roots.push_back({ (std::filesystem::path(home.ukPaths.folder) / L"save_backup").wstring(), "ULTRAKILL" });
        if (home.gdPaths.found)
            roots.push_back({ (std::filesystem::path(home.gdPaths.folder) / L"save_backup").wstring(), "Geometry Dash" });
        return roots;
    };
    loader.listBackups = [backupRoots] { return launcher::backups::List(backupRoots()); };
    auto oldFolders = [] {
        wchar_t tmp[MAX_PATH] = {};
        GetTempPathW(MAX_PATH, tmp);
        return std::vector<std::wstring>{ (std::filesystem::path(ExeDir()) / L"old-builds").wstring(), (std::filesystem::path(tmp) / L"FathomUpdate").wstring() };
    };
    loader.scanOldBuilds = [oldFolders](std::string& size) {
        unsigned long long bytes = 0;
        int n = launcher::backups::ScanOld({ oldFolders()[0] }, bytes);
        unsigned long long extra = 0;
        launcher::backups::ScanOld({ oldFolders()[1] }, extra);
        size = launcher::backups::SizeText(bytes + extra);
        return n;
    };
    loader.deleteOldBuilds = [oldFolders] { return launcher::backups::DeleteOld(oldFolders()); };
    loader.recycleBackups = [backupRoots](const std::vector<std::wstring>& paths) { return launcher::backups::Recycle(backupRoots(), paths); };
    loader.refreshArt = [&] { artRefresh = true; artWipe = true; };
    loader.checkUpdates = [] { launcher::update::Check(); };
    loader.installUpdate = [&] { downloading = true; launcher::update::Download(); };
    if (loader.s.checkUpdates)
        launcher::update::Check();
    const auto& games = launcher::Games();
    home.installed.resize(games.size());
    home.installedWith.resize(games.size());
    home.lastPlayed.resize(games.size());
    home.sortPick = &loader.s.gameSort;
    home.favPick = &loader.s.favorites;
    std::vector<std::pair<int, int>> wantedArt;
    for (size_t i = 0; i < games.size(); ++i)
    {
        home.installedWith[i] = launcher::InstalledWith(games[i]);
        home.installed[i] = home.installedWith[i] != nullptr;
        home.lastPlayed[i] = launcher::LastPlayed(games[i].appId);
        if (games[i].appId != 0 && std::find(wantedArt.begin(), wantedArt.end(), std::make_pair(games[i].appId, (int)launcher::art::Capsule)) == wantedArt.end())
            wantedArt.push_back({ games[i].appId, launcher::art::Capsule });
    }
    for (const auto& g : games)
        if (g.appId != 0 && std::find(wantedArt.begin(), wantedArt.end(), std::make_pair(g.appId, (int)launcher::art::Hero)) == wantedArt.end())
            wantedArt.push_back({ g.appId, launcher::art::Hero });
    wantedArt.push_back({ launcher::art::kFortnite, launcher::art::Capsule });
    auto artRank = [&games](const std::pair<int, int>& want)
    {
        for (const auto& g : games)
            if (g.appId == want.first)
                return want.second * 3 + (g.ready ? 0 : g.building ? 1 : 2);
        return want.second * 3 + 2;
    };
    std::stable_sort(wantedArt.begin(), wantedArt.end(), [&](const auto& a, const auto& b) { return artRank(a) < artRank(b); });
    const std::wstring artDir = (std::filesystem::path(ExeDir()) / L"art").wstring();
    launcher::art::Start(wantedArt, artDir, loader.s.webArt);
    struct ArtTex { ID3D12Resource* tex; D3D12_CPU_DESCRIPTOR_HANDLE cpu; D3D12_GPU_DESCRIPTOR_HANDLE gpu; };
    std::vector<ArtTex> artTex;
    ArtTex mapTex[launcher::maps::Count] = {};
    std::vector<ArtTex> sheetTex;
    bool mapsStarted = false;
    bool mapKeepZoom[launcher::maps::Count] = {};

    ImGui_ImplWin32_Init(hwnd);

    ImGui_ImplDX12_InitInfo init_info = {};
    init_info.Device = g_pd3dDevice;
    init_info.CommandQueue = g_pd3dCommandQueue;
    init_info.NumFramesInFlight = APP_NUM_FRAMES_IN_FLIGHT;
    init_info.RTVFormat = DXGI_FORMAT_R8G8B8A8_UNORM;
    init_info.DSVFormat = DXGI_FORMAT_UNKNOWN;
    init_info.SrvDescriptorHeap = g_pd3dSrvDescHeap;
    init_info.SrvDescriptorAllocFn = [](ImGui_ImplDX12_InitInfo*, D3D12_CPU_DESCRIPTOR_HANDLE* out_cpu_handle, D3D12_GPU_DESCRIPTOR_HANDLE* out_gpu_handle) { return g_pd3dSrvDescHeapAlloc.Alloc(out_cpu_handle, out_gpu_handle); };
    init_info.SrvDescriptorFreeFn = [](ImGui_ImplDX12_InitInfo*, D3D12_CPU_DESCRIPTOR_HANDLE cpu_handle, D3D12_GPU_DESCRIPTOR_HANDLE gpu_handle)            { return g_pd3dSrvDescHeapAlloc.Free(cpu_handle, gpu_handle); };
    ImGui_ImplDX12_Init(&init_info);

    struct LiveTex { ID3D12Resource* tex; D3D12_CPU_DESCRIPTOR_HANDLE cpu; D3D12_GPU_DESCRIPTOR_HANDLE gpu; };
    std::unordered_map<uint64_t, LiveTex> liveTex;
    launcher::live::SetTextures({
        [&](const uint8_t* rgba, int w, int h, bool mips) -> uint64_t {
            if (g_pd3dSrvDescHeapAlloc.FreeIndices.Size < 8)
                return 0;
            D3D12_CPU_DESCRIPTOR_HANDLE cpu;
            D3D12_GPU_DESCRIPTOR_HANDLE gpu;
            g_pd3dSrvDescHeapAlloc.Alloc(&cpu, &gpu);
            ID3D12Resource* tex = dx12::CreateTexture(g_pd3dDevice, g_pd3dCommandQueue, rgba, w, h, cpu, mips);
            if (!tex)
            {
                g_pd3dSrvDescHeapAlloc.Free(cpu, gpu);
                return 0;
            }
            liveTex[(uint64_t)gpu.ptr] = { tex, cpu, gpu };
            return (uint64_t)gpu.ptr;
        },
        [&](uint64_t id) {
            auto it = liveTex.find(id);
            if (it == liveTex.end())
                return;
            WaitForPendingOperations();
            it->second.tex->Release();
            g_pd3dSrvDescHeapAlloc.Free(it->second.cpu, it->second.gpu);
            liveTex.erase(it);
        } });

    ID3D12Resource* iconTex = nullptr;
    ID3D12Resource* logoTex = nullptr;
    {
        std::vector<uint8_t> px;
        int lw = 0, lh = 0;
        if (ui::LogoPixels(px, lw, lh))
        {
            D3D12_CPU_DESCRIPTOR_HANDLE cpu;
            D3D12_GPU_DESCRIPTOR_HANDLE gpu;
            g_pd3dSrvDescHeapAlloc.Alloc(&cpu, &gpu);
            logoTex = dx12::CreateTexture(g_pd3dDevice, g_pd3dCommandQueue, px.data(), lw, lh, cpu);
            if (logoTex)
                model.logoTexture = (uint64_t)gpu.ptr;
        }
    }
    if (home.paths.found)
    {
        core::LoadItems(model.items, Narrow(home.paths.folder + L"\\items.json"));
        std::error_code bec;
        for (const auto& e : std::filesystem::directory_iterator(home.paths.folder + L"\\bases", bec))
        {
            if (e.path().extension() != L".json")
                continue;
            core::BaseInfo b;
            try
            {
                b.name = e.path().stem().string();
                b.file = e.path().string();
            }
            catch (const std::exception&)
            {
                continue;
            }
            model.localBases.push_back(b);
        }
        ui::Atlas atlas = ui::BuildAtlas(home.paths.folder + L"\\icons", 64);
        if (!atlas.rgba.empty())
        {
            D3D12_CPU_DESCRIPTOR_HANDLE cpu;
            D3D12_GPU_DESCRIPTOR_HANDLE gpu;
            g_pd3dSrvDescHeapAlloc.Alloc(&cpu, &gpu);
            iconTex = dx12::CreateTexture(g_pd3dDevice, g_pd3dCommandQueue, atlas.rgba.data(), atlas.width, atlas.height, cpu);
            if (iconTex)
            {
                model.iconTexture = (uint64_t)gpu.ptr;
                for (auto& [id, r] : atlas.rects) model.icons[id] = { r.u0, r.v0, r.u1, r.v1 };
            }
        }
    }

    sn1Model.logoTexture = model.logoTexture;
    sotfModel.logoTexture = model.logoTexture;
    mcModel.logoTexture = model.logoTexture;
    ukModel.logoTexture = model.logoTexture;
    gdModel.logoTexture = model.logoTexture;
    bl3Model.logoTexture = model.logoTexture;
    gtavModel.logoTexture = model.logoTexture;
    cpModel.logoTexture = model.logoTexture;
    fnafModel.logoTexture = model.logoTexture;
    gtModel.logoTexture = model.logoTexture;
    totfModel.logoTexture = model.logoTexture;
    s1Model.logoTexture = model.logoTexture;
    ccModel.logoTexture = model.logoTexture;
    beModel.logoTexture = model.logoTexture;
    forestModel.logoTexture = model.logoTexture;
    for (auto& sm : soonModels)
        sm->logoTexture = model.logoTexture;

    std::thread worker;
    std::atomic<bool> workerDone{ false };
    std::string workerResult;
    bool workerOk = false;
    int workerWhy = 0;
    bool workerFind = false;
    bool workerHookInstall = false, hookInstallNow = false, hookInjectAfter = false, hookFromInject = false;
    gameinject::HookCandidate hookFound;
    std::thread hookWatcher;
    std::atomic<bool> hookWatchStop{ false }, hookArrived{ false };
    auto getHook = [&] {
        ShellExecuteW(nullptr, L"open", L"https://www.dev-c.com/gtav/scripthookv/", nullptr, nullptr, SW_SHOWNORMAL);
        if (hookWatcher.joinable())
        {
            hookWatchStop = true;
            hookWatcher.join();
        }
        hookWatchStop = false;
        hookArrived = false;
        hookWatcher = std::thread([&] {
            std::filesystem::file_time_type seen{};
            uintmax_t seenSize = 0, lastSize = 0;
            gameinject::NewestHookFile(seen, seenSize);
            std::wstring lastPath;
            for (int i = 0; i < 450 && !hookWatchStop; ++i)
            {
                for (int k = 0; k < 20 && !hookWatchStop; ++k)
                    Sleep(100);
                std::filesystem::file_time_type t{};
                uintmax_t size = 0;
                std::wstring path = gameinject::NewestHookFile(t, size);
                if (path.empty() || t <= seen || size == 0)
                    continue;
                if (path == lastPath && size == lastSize)
                {
                    hookArrived = true;
                    return;
                }
                lastPath = path;
                lastSize = size;
            }
        });
    };
    ULONGLONG lastPoll = 0, lastSync = 0;
    std::thread scanWorker;
    std::atomic<bool> scanDone{ false };
    std::vector<const char*> scanWith;
    std::vector<long long> scanPlayed;
    ULONGLONG lastScan = GetTickCount64();
    bool wasFront = true;
    launcher::mclink::State mcState;
    bool mcLinked = false, mcWindow = false;
    ULONGLONG lastMc = 0, lastMcWindow = 0, lastMcInstalls = 0;
    std::thread mcWorker;
    std::atomic<bool> mcWorkerDone{ false };
    launcher::mclink::Profile mcResult;
    auto refreshMc = [&home] {
        launcher::mclink::Profile p = launcher::mclink::Current();
        home.mcReady = p.ok;
        home.mcNeedFabric = p.needFabric;
        home.mcGame = p.mc;
        home.mcApi = p.api;
        home.mcMods = p.mods.wstring();
    };
    refreshMc();
    home.mcLog = launcher::mclink::LogFile().wstring();
    float shownScale = loader.s.scale * g_dpi;

    bool done = false;
    while (!done)
    {
        MSG msg;
        while (::PeekMessage(&msg, nullptr, 0U, 0U, PM_REMOVE))
        {
            ::TranslateMessage(&msg);
            ::DispatchMessage(&msg);
            if (msg.message == WM_QUIT)
                done = true;
        }
        if (done)
            break;

        bool sn1Open = home.game >= 0 && home.game < (int)games.size() && strcmp(games[home.game].id, "subnautica") == 0;
        bool sotfOpen = home.game >= 0 && home.game < (int)games.size() && strcmp(games[home.game].id, "sonsoftheforest") == 0;
        bool mcOpen = home.game >= 0 && home.game < (int)games.size() && strcmp(games[home.game].id, "minecraft") == 0;
        bool ukOpen = home.game >= 0 && home.game < (int)games.size() && strcmp(games[home.game].id, "ultrakill") == 0;
        bool gdOpen = home.game >= 0 && home.game < (int)games.size() && strcmp(games[home.game].id, "geometrydash") == 0;
        bool bl3Open = home.game >= 0 && home.game < (int)games.size() && strcmp(games[home.game].id, "borderlands3") == 0;
        bool gtavOpen = home.game >= 0 && home.game < (int)games.size() && strcmp(games[home.game].id, "gtav") == 0;
        bool cpOpen = home.game >= 0 && home.game < (int)games.size() && strcmp(games[home.game].id, "cyberpunk2077") == 0;
        bool fnafOpen = home.game >= 0 && home.game < (int)games.size() && strcmp(games[home.game].id, "fnaf1") == 0;
        bool gtOpen = home.game >= 0 && home.game < (int)games.size() && strcmp(games[home.game].id, "gorillatag") == 0;
        bool totfOpen = home.game >= 0 && home.game < (int)games.size() && strcmp(games[home.game].id, "thrillofthefight") == 0;
        bool s1Open = home.game >= 0 && home.game < (int)games.size() && strcmp(games[home.game].id, "schedule1") == 0;
        bool ccOpen = home.game >= 0 && home.game < (int)games.size() && strcmp(games[home.game].id, "cookieclicker") == 0;
        bool beOpen = home.game >= 0 && home.game < (int)games.size() && strcmp(games[home.game].id, "minecraftbedrock") == 0;
        bool forestOpen = home.game >= 0 && home.game < (int)games.size() && strcmp(games[home.game].id, "theforest") == 0;
        int soonOpen = -1;
        if (home.game >= 0 && home.game < (int)games.size())
            for (size_t si = 0; si < soonIds.size(); ++si)
                if (soonIds[si] == games[home.game].id)
                    soonOpen = (int)si;
        ui::Menu& menu = sn1Open ? sn1Menu : sotfOpen ? sotfMenu : mcOpen ? mcMenu : ukOpen ? ukMenu : gdOpen ? gdMenu : bl3Open ? bl3Menu : gtavOpen ? gtavMenu : cpOpen ? cpMenu : fnafOpen ? fnafMenu : gtOpen ? gtMenu : totfOpen ? totfMenu : s1Open ? s1Menu : ccOpen ? ccMenu : beOpen ? beMenu : forestOpen ? forestMenu : soonOpen >= 0 ? *soonMenus[soonOpen] : mainMenu;
        ULONGLONG now = GetTickCount64();
        bool front = GetForegroundWindow() == hwnd;
        if (front && !scanWorker.joinable() && (now - lastScan >= 5000 || !wasFront))
        {
            lastScan = now;
            scanDone = false;
            scanWorker = std::thread([&] {
                launcher::RescanInstalls();
                std::vector<const char*> with(games.size());
                std::vector<long long> played(games.size());
                for (size_t i = 0; i < games.size(); ++i)
                {
                    with[i] = launcher::InstalledWith(games[i]);
                    played[i] = launcher::LastPlayed(games[i].appId);
                }
                scanWith = std::move(with);
                scanPlayed = std::move(played);
                scanDone = true;
            });
        }
        wasFront = front;
        if (scanWorker.joinable() && scanDone)
        {
            scanWorker.join();
            for (size_t i = 0; i < scanWith.size() && i < home.installedWith.size(); ++i)
            {
                home.installedWith[i] = scanWith[i];
                home.installed[i] = scanWith[i] != nullptr;
            }
            for (size_t i = 0; i < scanPlayed.size() && i < home.lastPlayed.size(); ++i)
                home.lastPlayed[i] = scanPlayed[i];
        }
        if (now - lastPoll >= 1000)
        {
            lastPoll = now;
            home.state = inject::State(home.paths);
            home.sn1State = gameinject::State(gameinject::kSubnautica);
            home.sotfState = gameinject::State(gameinject::kSonsOfTheForest);
            home.ukState = gameinject::State(gameinject::kUltrakill);
            home.gdState = gameinject::State(gameinject::kGeometryDash);
            home.bl3State = gameinject::State(gameinject::kBorderlands3);
            home.gtavBattlEye = gameinject::BattlEyeOn();
            home.gtavState = gameinject::State(gameinject::kGtav);
            home.cpState = gameinject::State(gameinject::kCyberpunk);
            home.fnafState = gameinject::State(gameinject::kFnaf1);
            home.gtState = gameinject::State(gameinject::kGorillaTag);
            home.totfState = gameinject::State(gameinject::kThrillOfTheFight);
            home.s1State = gameinject::State(gameinject::kScheduleI);
            home.ccState = gameinject::State(gameinject::kCookieClicker);
            home.beState = gameinject::State(gameinject::kMinecraftBedrock);
            home.forestState = gameinject::State(gameinject::kTheForest);
            for (int gi = 0; gi < 15; ++gi)
            {
                inject::GameState st = gi == 1 ? home.sn1State : gi == 2 ? home.sotfState : gi == 3 ? home.ukState : gi == 4 ? home.gdState : gi == 5 ? home.bl3State : gi == 6 ? home.gtavState : gi == 7 ? home.cpState : gi == 8 ? home.fnafState : gi == 9 ? home.gtState : gi == 10 ? home.totfState : gi == 11 ? home.s1State : gi == 12 ? home.ccState : gi == 13 ? home.beState : gi == 14 ? home.forestState : home.state;
                bool found = gi == 1 ? home.sn1Paths.found : gi == 2 ? home.sotfPaths.found : gi == 3 ? home.ukPaths.found : gi == 4 ? home.gdPaths.found : gi == 5 ? home.bl3Paths.found : gi == 6 ? home.gtavPaths.found : gi == 7 ? home.cpPaths.found : gi == 8 ? home.fnafPaths.found : gi == 9 ? home.gtPaths.found : gi == 10 ? home.totfPaths.found : gi == 11 ? home.s1Paths.found : gi == 12 ? home.ccPaths.found : gi == 13 ? home.bePaths.found : gi == 14 ? home.forestPaths.found : home.paths.found;
                Watch& wt = watch[gi];
                if (wt.last == inject::GameState::Injected && st == inject::GameState::Running)
                    menu.Notify("The menu was unloaded from the game", ICON_INFO);
                wt.last = st;
                if (st == inject::GameState::NotRunning)
                {
                    wt.since = 0;
                    wt.tried = false;
                }
                else if (wt.since == 0)
                    wt.since = now;
                if (st == inject::GameState::Injected)
                    wt.tried = true;
                if (loader.s.autoInject && !wt.tried && !home.busy && !home.injectNow && found && st == inject::GameState::Running && now - wt.since >= 30000)
                {
                    wt.tried = true;
                    home.injectNow = true;
                    home.injectGame = gi;
                    menu.Notify("Injecting the menu automatically", ICON_ZAP);
                }
            }
        }
        {
            launcher::live::Game* lives[15] = { &sn2Live, &sn1Live, &sotfLive, &ukLive, &gdLive, &bl3Live, &gtavLive, &cpLive, &fnafLive, &gtLive, &totfLive, &s1Live, &ccLive, &beLive, &forestLive };
            ui::Menu* owners[15] = { &mainMenu, &sn1Menu, &sotfMenu, &ukMenu, &gdMenu, &bl3Menu, &gtavMenu, &cpMenu, &fnafMenu, &gtMenu, &totfMenu, &s1Menu, &ccMenu, &beMenu, &forestMenu };
            core::Model* liveModels[15] = { &model, &sn1Model, &sotfModel, &ukModel, &gdModel, &bl3Model, &gtavModel, &cpModel, &fnafModel, &gtModel, &totfModel, &s1Model, &ccModel, &beModel, &forestModel };
            inject::GameState liveStates[15] = { home.state, home.sn1State, home.sotfState, home.ukState, home.gdState, home.bl3State, home.gtavState, home.cpState, home.fnafState, home.gtState, home.totfState, home.s1State, home.ccState, home.beState, home.forestState };
            bool appVisible = !::IsIconic(hwnd) && !g_SwapChainOccluded;
            for (int gi = 0; gi < 15; ++gi)
            {
                lives[gi]->Pump(liveStates[gi] == inject::GameState::Injected, *owners[gi], menu, appVisible);
                liveModels[gi]->inGameMenu = loader.s.inGameMenu;
            }
        }
        if (now - lastMc >= 250)
        {
            lastMc = now;
            mcLinked = launcher::mclink::Read(mcState);
            if (mcLinked)
                mcWindow = true;
            else if (now - lastMcWindow >= 1000)
            {
                lastMcWindow = now;
                mcWindow = launcher::mclink::GameOpen();
            }
            for (auto it = mcSliders.begin(); it != mcSliders.end();)
            {
                core::Feature* f = mcModel.find(it->first);
                if (f && now - it->second < 300)
                {
                    ++it;
                    continue;
                }
                if (f && f->available)
                {
                    nlohmann::json cmd = mc::SliderCommand(*f);
                    if (!cmd.is_null())
                        mcPending[f->id] = { launcher::mclink::Send(cmd), now };
                }
                it = mcSliders.erase(it);
            }
            bool sameSession = mcLinked && mcState.session == launcher::mclink::Session();
            auto hold = [&](const std::string& id) {
                if (mcSliders.count(id))
                    return true;
                auto it = mcPending.find(id);
                if (it == mcPending.end())
                    return false;
                if ((sameSession && mcState.ack >= it->second.first) || now - it->second.second > 3000)
                {
                    mcPending.erase(it);
                    return false;
                }
                return true;
            };
            mc::ApplyLive(mcModel, mcLinked, mcState, hold, gotoHint);
            home.mcOpen = mcWindow;
            home.mcLinked = mcLinked;
            home.mcWorld = mcLinked && mcState.world;
            home.mcMenu = mcLinked && mcState.menu;
            home.mcVersion = mcState.mc;
            if (mcOpen && !home.mcBusy && now - lastMcInstalls >= 5000)
            {
                lastMcInstalls = now;
                refreshMc();
            }
        }
        {
            bool inGame = home.game >= 0 && home.game < (int)games.size();
            bool sn2 = inGame && strcmp(games[home.game].id, "subnautica2") == 0;
            menu.showGameTabs = sn2 || sn1Open || sotfOpen || mcOpen || ukOpen || gdOpen || bl3Open || gtavOpen || cpOpen || fnafOpen || gtOpen || totfOpen || s1Open || ccOpen || beOpen || forestOpen || soonOpen >= 0;
            menu.homeName = inGame ? games[home.game].name : "Games";
            menu.homeIcon = inGame ? ICON_PLAY : ICON_LAYERS;
            menu.backName = inGame ? (mainMenu.homeIndex == 1 ? "My games" : "All games") : nullptr;
            if (inGame)
                mainMenu.homeTabs.clear();
            else if (mainMenu.homeTabs.empty())
            {
                mainMenu.homeTabs.push_back({ "My games", ICON_GAMEPAD_2 });
                mainMenu.homeTabs.push_back({ "Maps", ICON_MAP });
                mainMenu.homeTabs.push_back({ "Help", ICON_CIRCLE_HELP });
            }
            const core::Model& keyModel = sn1Open ? sn1Model : sotfOpen ? sotfModel : mcOpen ? mcModel : ukOpen ? ukModel : gdOpen ? gdModel : bl3Open ? bl3Model : gtavOpen ? gtavModel : cpOpen ? cpModel : fnafOpen ? fnafModel : gtOpen ? gtModel : totfOpen ? totfModel : s1Open ? s1Model : ccOpen ? ccModel : beOpen ? beModel : forestOpen ? forestModel : soonOpen >= 0 ? *soonModels[soonOpen] : model;
            home.openKey = core::KeyName(keyModel.keyOpen);
            home.showSoon = loader.s.showSoon;
            ui::T().accent = ui::AccentColor(loader.s.accent);
            if (!settingsNotes.empty())
            {
                menu.Inform("Settings reset", settingsNotes);
                settingsNotes.clear();
            }
            launcher::update::Status us = launcher::update::Get();
            if (us.checked && us.newer && !updateAsked && !downloading)
            {
                updateAsked = true;
                menu.Ask("Update available",
                    "Fathom " + us.latest + " is out. You have " + loader.version + ". Update now? Fathom closes, updates and opens again by itself.",
                    "Update", [&] { downloading = true; launcher::update::Download(); });
            }
            loader.updateBusy = us.busy;
            loader.updateReady = us.checked && us.newer;
            if (downloading)
                loader.updateText = us.busy ? "Getting the update\xe2\x80\xa6" : us.installerReady ? "Updating\xe2\x80\xa6" : "The download did not work. Try again later.";
            else if (us.busy)
                loader.updateText = "Checking for updates\xe2\x80\xa6";
            else if (us.failed)
                loader.updateText = "Could not reach GitHub. Check your internet.";
            else if (us.checked)
                loader.updateText = us.newer ? "Version " + us.latest + " is out" : "You have the newest version";
            if (downloading && !us.busy)
            {
                downloading = false;
                if (us.installerReady)
                {
                    std::error_code ec;
                    std::wstring args = L"--update";
                    if (std::filesystem::exists(std::filesystem::path(ExeDir()) / L"Uninstall Fathom.exe", ec))
                        args += L" --dir \"" + ExeDir() + L"\"";
                    ShellExecuteW(nullptr, L"open", us.installer.c_str(), args.c_str(), nullptr, SW_SHOWNORMAL);
                    done = true;
                }
            }
            home.unloadKey = core::KeyName(keyModel.keyUnload);
            if (sn2)
            {
                menu.status = home.state == inject::GameState::Injected ? "Menu active in game" : home.state == inject::GameState::Running ? "Game running" : "Game not running";
                menu.statusGood = home.state != inject::GameState::NotRunning;
            }
            else if (sn1Open)
            {
                menu.status = home.sn1State == inject::GameState::Injected ? "Menu active in game" : home.sn1State == inject::GameState::Running ? "Game running" : "Game not running";
                menu.statusGood = home.sn1State != inject::GameState::NotRunning;
            }
            else if (sotfOpen)
            {
                menu.status = home.sotfState == inject::GameState::Injected ? "Menu active in game" : home.sotfState == inject::GameState::Running ? "Game running" : "Game not running";
                menu.statusGood = home.sotfState != inject::GameState::NotRunning;
            }
            else if (mcOpen)
            {
                menu.status = mcLinked ? (mcState.world ? "In a world" : "In the menus") : mcWindow ? "Running without Fathom" : "Game not running";
                menu.statusGood = mcLinked;
            }
            else if (ukOpen)
            {
                menu.status = home.ukState == inject::GameState::Injected ? "Menu active in game" : home.ukState == inject::GameState::Running ? "Game running" : "Game not running";
                menu.statusGood = home.ukState != inject::GameState::NotRunning;
            }
            else if (gdOpen)
            {
                menu.status = home.gdState == inject::GameState::Injected ? "Menu active in game" : home.gdState == inject::GameState::Running ? "Game running" : "Game not running";
                menu.statusGood = home.gdState != inject::GameState::NotRunning;
            }
            else if (bl3Open)
            {
                menu.status = home.bl3State == inject::GameState::Injected ? "Menu active in game" : home.bl3State == inject::GameState::Running ? "Game running" : "Game not running";
                menu.statusGood = home.bl3State != inject::GameState::NotRunning;
            }
            else if (gtavOpen)
            {
                menu.status = home.gtavBattlEye ? "BattlEye is on" : home.gtavState == inject::GameState::Injected ? "Menu active in game" : home.gtavState == inject::GameState::Running ? "Game running" : "Game not running";
                menu.statusGood = !home.gtavBattlEye && home.gtavState != inject::GameState::NotRunning;
            }
            else if (cpOpen)
            {
                menu.status = home.cpState == inject::GameState::Injected ? "Menu active in game" : home.cpState == inject::GameState::Running ? "Game running" : "Game not running";
                menu.statusGood = home.cpState != inject::GameState::NotRunning;
            }
            else if (fnafOpen)
            {
                menu.status = home.fnafState == inject::GameState::Injected ? "Menu active in game" : home.fnafState == inject::GameState::Running ? "Game running" : "Game not running";
                menu.statusGood = home.fnafState != inject::GameState::NotRunning;
            }
            else if (gtOpen)
            {
                menu.status = home.gtState == inject::GameState::Injected ? "Menu active in game" : home.gtState == inject::GameState::Running ? "Game running" : "Game not running";
                menu.statusGood = home.gtState != inject::GameState::NotRunning;
            }
            else if (totfOpen)
            {
                menu.status = home.totfState == inject::GameState::Injected ? "Menu active in game" : home.totfState == inject::GameState::Running ? "Game running" : "Game not running";
                menu.statusGood = home.totfState != inject::GameState::NotRunning;
            }
            else if (s1Open)
            {
                menu.status = home.s1State == inject::GameState::Injected ? "Menu active in game" : home.s1State == inject::GameState::Running ? "Game running" : "Game not running";
                menu.statusGood = home.s1State != inject::GameState::NotRunning;
            }
            else if (ccOpen)
            {
                menu.status = home.ccState == inject::GameState::Injected ? "Menu active in game" : home.ccState == inject::GameState::Running ? "Game running" : "Game not running";
                menu.statusGood = home.ccState != inject::GameState::NotRunning;
            }
            else if (beOpen)
            {
                menu.status = home.beState == inject::GameState::Injected ? "Menu active in game" : home.beState == inject::GameState::Running ? "Game running" : "Game not running";
                menu.statusGood = home.beState != inject::GameState::NotRunning;
            }
            else if (forestOpen)
            {
                menu.status = home.forestState == inject::GameState::Injected ? "Menu active in game" : home.forestState == inject::GameState::Running ? "Game running" : "Game not running";
                menu.statusGood = home.forestState != inject::GameState::NotRunning;
            }
            else if (soonOpen >= 0)
            {
                menu.status = "Being built";
                menu.statusGood = false;
            }
            else
            {
                menu.status = inGame ? "Coming soon" : "Pick a game";
                menu.statusGood = false;
            }
            launcher::live::Game* shownLive = sn2 ? &sn2Live : sn1Open ? &sn1Live : sotfOpen ? &sotfLive : ukOpen ? &ukLive : gdOpen ? &gdLive : bl3Open ? &bl3Live : gtavOpen ? &gtavLive : cpOpen ? &cpLive : fnafOpen ? &fnafLive : gtOpen ? &gtLive : totfOpen ? &totfLive : s1Open ? &s1Live : ccOpen ? &ccLive : beOpen ? &beLive : forestOpen ? &forestLive : nullptr;
            home.liveLinked = shownLive && shownLive->Linked();
            home.canUnload = shownLive && shownLive->CanUnload();
            if (home.unloadNow)
            {
                home.unloadNow = false;
                if (home.canUnload)
                {
                    shownLive->Unload();
                    menu.Notify("Unloading the menu from the game", ICON_X);
                }
            }
            home.inGameMenu = loader.s.inGameMenu;
            if (home.liveLinked && !(gtavOpen && home.gtavBattlEye))
            {
                menu.status = shownLive->Waiting() ? "Game paused, changes wait" : "Linked to the game";
                menu.statusGood = true;
            }
            launcher::art::Image img;
            for (ULONGLONG from = GetTickCount64(); GetTickCount64() - from < 16 && launcher::art::Take(img);)
            {
                if (img.width <= 0)
                {
                    home.artMissing[launcher::ArtKey(img.appId, img.kind)] = true;
                    continue;
                }
                D3D12_CPU_DESCRIPTOR_HANDLE cpu;
                D3D12_GPU_DESCRIPTOR_HANDLE gpu;
                g_pd3dSrvDescHeapAlloc.Alloc(&cpu, &gpu);
                ID3D12Resource* tex = dx12::CreateTexture(g_pd3dDevice, g_pd3dCommandQueue, img.rgba.data(), img.width, img.height, cpu);
                if (!tex)
                {
                    g_pd3dSrvDescHeapAlloc.Free(cpu, gpu);
                    continue;
                }
                artTex.push_back({ tex, cpu, gpu });
                home.art[launcher::ArtKey(img.appId, img.kind)] = { (ImTextureID)gpu.ptr, (float)img.width, (float)img.height, ImGui::GetTime() };
            }
        }
        if ((home.mapsWanted && !mapsStarted) || (home.mapsReload && !launcher::maps::Busy()))
        {
            launcher::maps::Request r;
            r.only = mapsStarted ? home.mapsReloadGame : -1;
            for (int g = 0; g < launcher::maps::Count; ++g)
                mapKeepZoom[g] = g == r.only;
            mapsStarted = true;
            home.mapsReload = false;
            home.mapsReloadGame = -1;
            static const inject::Paths noPaths;
            const inject::Paths* gp[launcher::maps::Count] = { &home.sn1Paths, &home.paths, &home.sotfPaths, &home.bl3Paths, &home.gtavPaths, &home.s1Paths, &noPaths, &noPaths };
            for (int g = 0; g < launcher::maps::Count; ++g)
            {
                r.folder[g] = gp[g]->folder;
                r.found[g] = gp[g]->found;
            }
            WaitForPendingOperations();
            for (int g = 0; g < launcher::maps::Count; ++g)
            {
                if (r.only >= 0 && g != r.only)
                    continue;
                if (mapTex[g].tex)
                {
                    mapTex[g].tex->Release();
                    g_pd3dSrvDescHeapAlloc.Free(mapTex[g].cpu, mapTex[g].gpu);
                }
                mapTex[g] = {};
                home.mapPics[g] = launcher::MapPic();
                home.mapSheets[g].clear();
            }
            if (r.only < 0 || r.only == launcher::maps::Borderlands3)
            {
                for (const ArtTex& t : sheetTex)
                {
                    t.tex->Release();
                    g_pd3dSrvDescHeapAlloc.Free(t.cpu, t.gpu);
                }
                sheetTex.clear();
            }
            launcher::maps::Start(r);
        }
        home.mapsBusy = launcher::maps::Busy();
        for (int g = 0; g < launcher::maps::Count; ++g)
            home.mapStatus[g] = launcher::maps::Status(g);
        {
            launcher::maps::Image mi;
            while (launcher::maps::Take(mi))
            {
                if (mi.game < 0 || mi.game >= launcher::maps::Count)
                    continue;
                if (mi.game == launcher::maps::ScheduleI)
                {
                    launcher::maps::SetPlaces(mi.game, mi.places);
                    home.mapStamp[mi.game] = mi.stamp;
                }
                int sheets = 0;
                launcher::maps::Sheets(mi.game, sheets);
                launcher::MapPic pic;
                pic.loaded = true;
                pic.note = mi.note;
                if (sheets > 0 && mi.rgba.size() >= 4)
                    pic.bg = IM_COL32(mi.rgba[0], mi.rgba[1], mi.rgba[2], 255);
                pic.partial = mi.partial;
                if (mi.width > 0 && mi.height > 0)
                {
                    D3D12_CPU_DESCRIPTOR_HANDLE cpu;
                    D3D12_GPU_DESCRIPTOR_HANDLE gpu;
                    g_pd3dSrvDescHeapAlloc.Alloc(&cpu, &gpu);
                    ID3D12Resource* tex = dx12::CreateTexture(g_pd3dDevice, g_pd3dCommandQueue, mi.rgba.data(), mi.width, mi.height, cpu, true);
                    if (tex)
                    {
                        if (sheets > 0)
                            sheetTex.push_back({ tex, cpu, gpu });
                        else
                            mapTex[mi.game] = { tex, cpu, gpu };
                        pic.tex = (ImTextureID)gpu.ptr;
                        pic.w = (float)mi.width;
                        pic.h = (float)mi.height;
                    }
                    else
                        g_pd3dSrvDescHeapAlloc.Free(cpu, gpu);
                }
                if (sheets > 0)
                {
                    std::vector<launcher::MapPic>& list = home.mapSheets[mi.game];
                    if ((int)list.size() < sheets)
                        list.resize(sheets);
                    if (mi.sheet >= 0 && mi.sheet < sheets)
                        list[mi.sheet] = pic;
                    if (mi.sheet != 0)
                        continue;
                }
                if (!mapKeepZoom[mi.game])
                    home.mapZoom[mi.game] = 0;
                mapKeepZoom[mi.game] = false;
                home.mapPics[mi.game] = std::move(pic);
            }
        }
        if (!home.logPath.empty())
        {
            logView.Open(home.logPath, home.logTitle);
            home.logPath.clear();
        }
        if (home.startNow)
        {
            home.startNow = false;
            if (mcOpen)
            {
                if (!home.mcBusy)
                {
                    if (mcWorker.joinable())
                        mcWorker.join();
                    home.mcBusy = true;
                    home.mcStep = "Setting up\xe2\x80\xa6";
                    mcWorkerDone = false;
                    mcWorker = std::thread([&] {
                        std::string error;
                        mcResult = launcher::mclink::Profile();
                        if (launcher::menufiles::Ensure(mcJar.filename().wstring(), error))
                            mcResult = launcher::mclink::Prepare(mcJar, mcAgent, nullptr);
                        else
                            mcResult.error = error;
                        mcWorkerDone = true;
                    });
                }
            }
            else
            {
                const launcher::GameDef& sg = games[home.game >= 0 && home.game < (int)games.size() ? home.game : launcher::FindGame("subnautica2")];
                if (launcher::StartGame(sg))
                    menu.Notify(std::string("Starting ") + sg.name + "\xe2\x80\xa6", ICON_PLAY);
                else
                    menu.Notify(std::string("Start ") + sg.name + " from its launcher", ICON_INFO);
            }
        }
        if (!home.menuWanted.empty())
        {
            launcher::menufiles::Status ms = launcher::menufiles::Get(home.menuWanted);
            home.menuFailed = ms.state == launcher::menufiles::State::Failed;
            home.menuNote = ms.state == launcher::menufiles::State::Getting ? "Downloading " + std::to_string((int)(ms.part * 100.0f)) + "%"
                          : home.menuFailed ? "Could not download, check your internet" : "Downloading";
            launcher::menufiles::Prefetch(home.menuWanted);
            home.menuWanted.clear();
        }
        if (home.mcBusy && !mcWorkerDone)
        {
            launcher::menufiles::Status ms = launcher::menufiles::Get(mcJar.filename().wstring());
            home.mcStep = ms.state == launcher::menufiles::State::Getting ? "Downloading " + std::to_string((int)(ms.part * 100.0f)) + "%" : "Setting up\xe2\x80\xa6";
        }
        if (home.mcBusy && mcWorkerDone)
        {
            mcWorker.join();
            home.mcBusy = false;
            refreshMc();
            if (mcResult.needFabric)
                menu.Ask("Install Fabric first",
                    "Fathom runs Minecraft through Fabric. Install Fabric for Minecraft 1.20.1 or newer with the Fabric installer, then press Start game again.",
                    "Open fabricmc.net", [] { ShellExecuteW(nullptr, L"open", L"https://fabricmc.net/use/installer/", nullptr, nullptr, SW_SHOWNORMAL); });
            else if (!mcResult.ok)
                menu.Notify(mcResult.error, ICON_TRIANGLE_ALERT);
            else
            {
                launcher::StartGame(games[launcher::FindGame("minecraft")]);
                menu.Notify("Pick Fathom in the Minecraft Launcher and press Play", ICON_PLAY);
            }
        }
        if (hookArrived && !home.busy)
        {
            hookArrived = false;
            if (hookWatcher.joinable())
                hookWatcher.join();
            home.findHook = true;
        }
        if (home.findHook && !home.busy)
        {
            home.findHook = false;
            home.busy = true;
            workerFind = true;
            workerDone = false;
            workerWhy = 0;
            hookInstallNow = false;
            if (hookFromInject)
                hookInjectAfter = true;
            hookFromInject = false;
            inject::Paths paths = home.gtavPaths;
            worker = std::thread([&, paths] {
                hookFound = gameinject::FindScriptHook(paths);
                workerOk = hookFound.official && hookFound.fits;
                workerResult = hookFound.message;
                workerDone = true;
            });
        }
        if (hookInstallNow && !home.busy)
        {
            hookInstallNow = false;
            home.busy = true;
            workerHookInstall = true;
            workerDone = false;
            workerWhy = 0;
            inject::Paths paths = home.gtavPaths;
            worker = std::thread([&, paths] {
                workerResult = gameinject::InstallHook(paths, hookFound, workerOk);
                workerDone = true;
            });
        }
        if (home.injectNow && !home.busy)
        {
            home.injectNow = false;
            home.busy = true;
            int target = home.injectGame;
            if (target == 1)
            {
                core::SaveSettings(sn1Model);
                sn1LastText = core::SettingsText(sn1Model, false);
                sn1KnownTime = FileTime(sn1SettingsPath);
            }
            else if (target == 2)
            {
                core::SaveSettings(sotfModel);
                sotfLastText = core::SettingsText(sotfModel, false);
                sotfKnownTime = FileTime(sotfSettingsPath);
            }
            else if (target == 3)
            {
                core::SaveSettings(ukModel);
                ukLastText = core::SettingsText(ukModel, false);
                ukKnownTime = FileTime(ukSettingsPath);
            }
            else if (target == 4)
            {
                core::SaveSettings(gdModel);
                gdLastText = core::SettingsText(gdModel, false);
                gdKnownTime = FileTime(gdSettingsPath);
            }
            else if (target == 5)
            {
                core::SaveSettings(bl3Model);
                bl3LastText = core::SettingsText(bl3Model, false);
                bl3KnownTime = FileTime(bl3SettingsPath);
            }
            else if (target == 6)
            {
                core::SaveSettings(gtavModel);
                gtavLastText = core::SettingsText(gtavModel, false);
                gtavKnownTime = FileTime(gtavSettingsPath);
            }
            else if (target == 7)
            {
                core::SaveSettings(cpModel);
                cpLastText = core::SettingsText(cpModel, false);
                cpKnownTime = FileTime(cpSettingsPath);
            }
            else if (target == 8)
            {
                core::SaveSettings(fnafModel);
                fnafLastText = core::SettingsText(fnafModel, false);
                fnafKnownTime = FileTime(fnafSettingsPath);
            }
            else if (target == 9)
            {
                core::SaveSettings(gtModel);
                gtLastText = core::SettingsText(gtModel, false);
                gtKnownTime = FileTime(gtSettingsPath);
            }
            else if (target == 10)
            {
                core::SaveSettings(totfModel);
                totfLastText = core::SettingsText(totfModel, false);
                totfKnownTime = FileTime(totfSettingsPath);
            }
            else if (target == 11)
            {
                core::SaveSettings(s1Model);
                s1LastText = core::SettingsText(s1Model, false);
                s1KnownTime = FileTime(s1SettingsPath);
            }
            else if (target == 12)
            {
                core::SaveSettings(ccModel);
                ccLastText = core::SettingsText(ccModel, false);
                ccKnownTime = FileTime(ccSettingsPath);
            }
            else if (target == 13)
            {
                core::SaveSettings(beModel);
                beLastText = core::SettingsText(beModel, false);
                beKnownTime = FileTime(beSettingsPath);
            }
            else if (target == 14)
            {
                core::SaveSettings(forestModel);
                forestLastText = core::SettingsText(forestModel, false);
                forestKnownTime = FileTime(forestSettingsPath);
            }
            else
            {
                core::SaveSettings(model);
                lastText = core::SettingsText(model, false);
                knownTime = FileTime(settingsPath);
            }
            workerDone = false;
            workerWhy = 0;
            inject::Paths paths = target == 1 ? home.sn1Paths : target == 2 ? home.sotfPaths : target == 3 ? home.ukPaths : target == 4 ? home.gdPaths : target == 5 ? home.bl3Paths : target == 6 ? home.gtavPaths : target == 7 ? home.cpPaths : target == 8 ? home.fnafPaths : target == 9 ? home.gtPaths : target == 10 ? home.totfPaths : target == 11 ? home.s1Paths : target == 12 ? home.ccPaths : target == 13 ? home.bePaths : target == 14 ? home.forestPaths : home.paths;
            std::string key = target == 10 ? std::string("Y on the left controller (the menu button on Steam)") : target == 9 ? std::string("Y on the left controller") : core::KeyName(target == 2 ? sotfModel.keyOpen : target == 3 ? ukModel.keyOpen : target == 4 ? gdModel.keyOpen : target == 5 ? bl3Model.keyOpen : target == 6 ? gtavModel.keyOpen : target == 7 ? cpModel.keyOpen : target == 8 ? fnafModel.keyOpen : target == 11 ? s1Model.keyOpen : target == 12 ? ccModel.keyOpen : target == 13 ? beModel.keyOpen : target == 14 ? forestModel.keyOpen : sn1Model.keyOpen);
            bool backupFirst = loader.s.backupOnInject;
            worker = std::thread([&, paths, target, key, backupFirst] {
                if (backupFirst)
                {
                    if (target == 1)
                        gameinject::BackupSaves(gameinject::kSubnautica, paths);
                    else if (target == 2)
                        gameinject::BackupSaves(gameinject::kSonsOfTheForest, paths);
                    else if (target == 3)
                        gameinject::BackupSaves(gameinject::kUltrakill, paths);
                    else if (target == 4)
                        gameinject::BackupSaves(gameinject::kGeometryDash, paths);
                    else if (target == 5)
                        gameinject::BackupSaves(gameinject::kBorderlands3, paths);
                    else if (target == 6)
                        gameinject::BackupSaves(gameinject::kGtav, paths);
                    else if (target == 7)
                        gameinject::BackupSaves(gameinject::kCyberpunk, paths);
                    else if (target == 8)
                        gameinject::BackupSaves(gameinject::kFnaf1, paths);
                    else if (target == 9)
                        gameinject::BackupSaves(gameinject::kGorillaTag, paths);
                    else if (target == 10)
                        gameinject::BackupSaves(gameinject::kThrillOfTheFight, paths);
                    else if (target == 11)
                        gameinject::BackupSaves(gameinject::kScheduleI, paths);
                    else if (target == 12)
                        gameinject::BackupSaves(gameinject::kCookieClicker, paths);
                    else if (target == 13)
                        gameinject::BackupSaves(gameinject::kMinecraftBedrock, paths);
                    else if (target == 14)
                        gameinject::BackupSaves(gameinject::kTheForest, paths);
                    else
                        inject::BackupSaves();
                }
                workerOk = false;
                if (paths.found && !launcher::menufiles::Ensure(std::filesystem::path(paths.bundled).filename().wstring(), workerResult))
                {
                    workerDone = true;
                    return;
                }
                workerResult = target == 1 ? gameinject::Inject(gameinject::kSubnautica, paths, workerOk, key)
                             : target == 2 ? gameinject::Inject(gameinject::kSonsOfTheForest, paths, workerOk, key)
                             : target == 3 ? gameinject::Inject(gameinject::kUltrakill, paths, workerOk, key)
                             : target == 4 ? gameinject::Inject(gameinject::kGeometryDash, paths, workerOk, key)
                             : target == 5 ? gameinject::Inject(gameinject::kBorderlands3, paths, workerOk, key)
                             : target == 6 ? gameinject::Inject(gameinject::kGtav, paths, workerOk, key, &workerWhy)
                             : target == 7 ? gameinject::Inject(gameinject::kCyberpunk, paths, workerOk, key)
                             : target == 8 ? gameinject::Inject(gameinject::kFnaf1, paths, workerOk, key)
                             : target == 9 ? gameinject::Inject(gameinject::kGorillaTag, paths, workerOk, key)
                             : target == 10 ? gameinject::Inject(gameinject::kThrillOfTheFight, paths, workerOk, key)
                             : target == 11 ? gameinject::Inject(gameinject::kScheduleI, paths, workerOk, key)
                             : target == 12 ? gameinject::Inject(gameinject::kCookieClicker, paths, workerOk, key)
                             : target == 13 ? gameinject::Inject(gameinject::kMinecraftBedrock, paths, workerOk, key)
                             : target == 14 ? gameinject::Inject(gameinject::kTheForest, paths, workerOk, key)
                                           : inject::Inject(paths, workerOk);
                workerDone = true;
            });
        }
        if (home.busy && workerDone)
        {
            worker.join();
            home.busy = false;
            bool workerWasFind = workerFind, workerWasInstall = workerHookInstall;
            workerFind = false;
            workerHookInstall = false;
            if (workerWasInstall)
            {
                menu.Notify(workerResult, workerOk ? ICON_CHECK : ICON_TRIANGLE_ALERT);
                if (workerOk && hookInjectAfter)
                {
                    home.injectNow = true;
                    home.injectGame = 6;
                }
                hookInjectAfter = false;
            }
            else if (workerWasFind)
            {
                std::string file = Narrow(std::filesystem::path(hookFound.file).filename().wstring());
                if (hookFound.official && hookFound.fits)
                    menu.Ask("Install Script Hook V?",
                             "Found " + file + " in your Downloads folder. It is the official Script Hook V " + hookFound.label + " from dev-c.com. " + hookFound.message +
                                 " Install it for Fathom's GTA V menu?",
                             "Install", [&] { hookInstallNow = true; });
                else if (hookFound.official)
                    menu.Ask("Script Hook V does not fit", "Found the official Script Hook V " + hookFound.label + ". " + hookFound.message, "Get Script Hook V", getHook);
                else if (hookFound.found)
                    menu.Ask("Script Hook V could not be checked", hookFound.message, "Get Script Hook V", getHook);
                else
                    menu.Ask("Script Hook V is needed",
                             hookFound.message + " Press Get Script Hook V and download it on dev-c.com. Fathom notices the download and asks before it installs it.",
                             "Get Script Hook V", getHook);
            }
            else if (workerWhy == 3)
                menu.Ask("BattlEye is on", workerResult, "OK", [] {});
            else if (workerWhy == 9)
            {
                home.findHook = true;
                hookFromInject = true;
            }
            else if (workerWhy == 5)
                menu.Ask("Script Hook V is needed", workerResult, "Get Script Hook V", getHook);
            else
                menu.Notify(workerResult, workerOk ? ICON_CHECK : ICON_TRIANGLE_ALERT);
            if (!workerWasFind && !workerWasInstall)
            {
                loader.backupsTime = -100.0;
                lastPoll = 0;
                if (workerOk && loader.s.closeAfterInject)
                    closeAt = now + 2000;
            }
        }
        if (now - lastSync >= 500)
        {
            lastSync = now;
            auto sync = [](core::Model& m, ui::Menu& mm, const std::wstring& path, std::string& last, std::filesystem::file_time_type& known) {
                std::string text = core::SettingsText(m, false);
                auto t = FileTime(path);
                if (text != last)
                {
                    core::SaveSettings(m);
                    last = text;
                    known = FileTime(path);
                }
                else if (t != known && t != std::filesystem::file_time_type::min())
                {
                    core::LoadSettings(m);
                    mm.SyncFromModel();
                    last = core::SettingsText(m, false);
                    known = t;
                }
            };
            sync(model, mainMenu, settingsPath, lastText, knownTime);
            sync(sn1Model, sn1Menu, sn1SettingsPath, sn1LastText, sn1KnownTime);
            sync(sotfModel, sotfMenu, sotfSettingsPath, sotfLastText, sotfKnownTime);
            sync(ukModel, ukMenu, ukSettingsPath, ukLastText, ukKnownTime);
            sync(gdModel, gdMenu, gdSettingsPath, gdLastText, gdKnownTime);
            sync(bl3Model, bl3Menu, bl3SettingsPath, bl3LastText, bl3KnownTime);
            sync(gtavModel, gtavMenu, gtavSettingsPath, gtavLastText, gtavKnownTime);
            sync(cpModel, cpMenu, cpSettingsPath, cpLastText, cpKnownTime);
            sync(fnafModel, fnafMenu, fnafSettingsPath, fnafLastText, fnafKnownTime);
            sync(gtModel, gtMenu, gtSettingsPath, gtLastText, gtKnownTime);
            sync(totfModel, totfMenu, totfSettingsPath, totfLastText, totfKnownTime);
            sync(s1Model, s1Menu, s1SettingsPath, s1LastText, s1KnownTime);
            sync(ccModel, ccMenu, ccSettingsPath, ccLastText, ccKnownTime);
            sync(beModel, beMenu, beSettingsPath, beLastText, beKnownTime);
            sync(forestModel, forestMenu, forestSettingsPath, forestLastText, forestKnownTime);
        }
        if (closeAt && now >= closeAt)
            done = true;
        {
            std::string text = launcher::PrefsText(loader.s);
            if (text != prefsText)
            {
                prefsText = text;
                launcher::SavePrefs(loader.s, prefsPath);
                if (loader.s.startWithWindows != applied.startWithWindows && !launcher::SetStartup(loader.s.startWithWindows))
                {
                    loader.s.startWithWindows = applied.startWithWindows;
                    menu.Notify("Windows did not allow the startup change", ICON_TRIANGLE_ALERT);
                }
                if (loader.s.onTop != applied.onTop)
                    SetWindowPos(hwnd, loader.s.onTop ? HWND_TOPMOST : HWND_NOTOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
                if (loader.s.webArt && !applied.webArt)
                    artRefresh = true;
                applied = loader.s;
            }
        }
        float wantScale = loader.s.scale * g_dpi;
        menu.uiScale = wantScale;
        if (std::fabs(shownScale - wantScale) > 0.001f)
        {
            if (g_dpiMoved)
                g_dpiMoved = false;
            else
                FitWindow(hwnd, shownScale, wantScale);
            shownScale = wantScale;
            g_uiScale = shownScale;
        }
        if (artRefresh)
        {
            artRefresh = false;
            launcher::art::Stop();
            WaitForPendingOperations();
            for (const ArtTex& t : artTex)
            {
                t.tex->Release();
                g_pd3dSrvDescHeapAlloc.Free(t.cpu, t.gpu);
            }
            artTex.clear();
            home.art.clear();
            home.artMissing.clear();
            if (artWipe)
            {
                std::error_code ec;
                for (const auto& e : std::filesystem::directory_iterator(artDir, ec))
                    std::filesystem::remove(e.path(), ec);
            }
            artWipe = false;
            launcher::art::Start(wantedArt, artDir, loader.s.webArt);
        }
        if (done)
            break;

        if ((g_SwapChainOccluded && g_pSwapChain->Present(0, DXGI_PRESENT_TEST) == DXGI_STATUS_OCCLUDED) || ::IsIconic(hwnd))
        {
            ::Sleep(10);
            continue;
        }
        g_SwapChainOccluded = false;

        ImGui_ImplDX12_NewFrame();
        ImGui_ImplWin32_NewFrame();
        ImGui::NewFrame();
        menu.Frame();
        logView.Draw();
        model.requestUnload = false;
        sn1Model.requestUnload = false;
        sotfModel.requestUnload = false;
        mcModel.requestUnload = false;
        ukModel.requestUnload = false;
        gdModel.requestUnload = false;
        bl3Model.requestUnload = false;
        gtavModel.requestUnload = false;
        cpModel.requestUnload = false;
        fnafModel.requestUnload = false;
        gtModel.requestUnload = false;
        totfModel.requestUnload = false;
        s1Model.requestUnload = false;
        ccModel.requestUnload = false;
        beModel.requestUnload = false;
        forestModel.requestUnload = false;
        for (auto& sm : soonModels)
            sm->requestUnload = false;
        ImGui::Render();

        FrameContext* frameCtx = WaitForNextFrameContext();
        UINT backBufferIdx = g_pSwapChain->GetCurrentBackBufferIndex();
        frameCtx->CommandAllocator->Reset();

        D3D12_RESOURCE_BARRIER barrier = {};
        barrier.Type                   = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
        barrier.Flags                  = D3D12_RESOURCE_BARRIER_FLAG_NONE;
        barrier.Transition.pResource   = g_mainRenderTargetResource[backBufferIdx];
        barrier.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
        barrier.Transition.StateBefore = D3D12_RESOURCE_STATE_PRESENT;
        barrier.Transition.StateAfter  = D3D12_RESOURCE_STATE_RENDER_TARGET;
        g_pd3dCommandList->Reset(frameCtx->CommandAllocator, nullptr);
        g_pd3dCommandList->ResourceBarrier(1, &barrier);

        const float clear_color_with_alpha[4] = { 0.047f, 0.047f, 0.059f, 1.0f };
        g_pd3dCommandList->ClearRenderTargetView(g_mainRenderTargetDescriptor[backBufferIdx], clear_color_with_alpha, 0, nullptr);
        g_pd3dCommandList->OMSetRenderTargets(1, &g_mainRenderTargetDescriptor[backBufferIdx], FALSE, nullptr);
        g_pd3dCommandList->SetDescriptorHeaps(1, &g_pd3dSrvDescHeap);
        ImGui_ImplDX12_RenderDrawData(ImGui::GetDrawData(), g_pd3dCommandList);
        barrier.Transition.StateBefore = D3D12_RESOURCE_STATE_RENDER_TARGET;
        barrier.Transition.StateAfter  = D3D12_RESOURCE_STATE_PRESENT;
        g_pd3dCommandList->ResourceBarrier(1, &barrier);
        g_pd3dCommandList->Close();

        g_pd3dCommandQueue->ExecuteCommandLists(1, (ID3D12CommandList* const*)&g_pd3dCommandList);
        g_pd3dCommandQueue->Signal(g_fence, ++g_fenceLastSignaledValue);
        frameCtx->FenceValue = g_fenceLastSignaledValue;

        HRESULT hr = g_pSwapChain->Present(1, 0);
        g_SwapChainOccluded = (hr == DXGI_STATUS_OCCLUDED);
        g_frameIndex++;
    }

    launcher::menufiles::Stop();
    if (worker.joinable())
        worker.join();
    hookWatchStop = true;
    if (hookWatcher.joinable())
        hookWatcher.join();
    if (mcWorker.joinable())
        mcWorker.join();
    if (scanWorker.joinable())
        scanWorker.join();
    if (core::SettingsText(model, false) != lastText)
        core::SaveSettings(model);
    if (core::SettingsText(sn1Model, false) != sn1LastText)
        core::SaveSettings(sn1Model);
    if (core::SettingsText(sotfModel, false) != sotfLastText)
        core::SaveSettings(sotfModel);
    if (core::SettingsText(mcModel) != mcLastText)
        core::SaveSettings(mcModel);
    if (core::SettingsText(ukModel, false) != ukLastText)
        core::SaveSettings(ukModel);
    if (core::SettingsText(gdModel, false) != gdLastText)
        core::SaveSettings(gdModel);
    if (core::SettingsText(bl3Model, false) != bl3LastText)
        core::SaveSettings(bl3Model);
    if (core::SettingsText(gtavModel, false) != gtavLastText)
        core::SaveSettings(gtavModel);
    if (core::SettingsText(cpModel, false) != cpLastText)
        core::SaveSettings(cpModel);
    if (core::SettingsText(fnafModel, false) != fnafLastText)
        core::SaveSettings(fnafModel);
    if (core::SettingsText(gtModel, false) != gtLastText)
        core::SaveSettings(gtModel);
    if (core::SettingsText(totfModel, false) != totfLastText)
        core::SaveSettings(totfModel);
    if (core::SettingsText(s1Model, false) != s1LastText)
        core::SaveSettings(s1Model);
    if (core::SettingsText(ccModel, false) != ccLastText)
        core::SaveSettings(ccModel);
    if (core::SettingsText(beModel, false) != beLastText)
        core::SaveSettings(beModel);
    if (core::SettingsText(forestModel, false) != forestLastText)
        core::SaveSettings(forestModel);

    launcher::art::Stop();
    launcher::maps::Stop();
    launcher::update::Wait();
    WaitForPendingOperations();
    for (const ArtTex& t : artTex)
        t.tex->Release();
    for (const ArtTex& t : mapTex)
        if (t.tex)
            t.tex->Release();
    for (const ArtTex& t : sheetTex)
        t.tex->Release();
    if (iconTex)
        iconTex->Release();
    if (logoTex)
        logoTex->Release();

    ImGui_ImplDX12_Shutdown();
    ImGui_ImplWin32_Shutdown();
    ImGui::DestroyContext();

    CleanupDeviceD3D();
    ::DestroyWindow(hwnd);
    ::UnregisterClassW(wc.lpszClassName, wc.hInstance);
    if (single)
        CloseHandle(single);

    return 0;
}

bool CreateDeviceD3D(HWND hWnd)
{
    DXGI_SWAP_CHAIN_DESC1 sd;
    {
        ZeroMemory(&sd, sizeof(sd));
        sd.BufferCount = APP_NUM_BACK_BUFFERS;
        sd.Width = 0;
        sd.Height = 0;
        sd.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
        sd.Flags = DXGI_SWAP_CHAIN_FLAG_FRAME_LATENCY_WAITABLE_OBJECT;
        sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
        sd.SampleDesc.Count = 1;
        sd.SampleDesc.Quality = 0;
        sd.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
        sd.AlphaMode = DXGI_ALPHA_MODE_UNSPECIFIED;
        sd.Scaling = DXGI_SCALING_STRETCH;
        sd.Stereo = FALSE;
    }

#ifdef DX12_ENABLE_DEBUG_LAYER
    ID3D12Debug* pdx12Debug = nullptr;
    if (SUCCEEDED(D3D12GetDebugInterface(IID_PPV_ARGS(&pdx12Debug))))
        pdx12Debug->EnableDebugLayer();
#endif

    D3D_FEATURE_LEVEL featureLevel = D3D_FEATURE_LEVEL_11_0;
    if (D3D12CreateDevice(nullptr, featureLevel, IID_PPV_ARGS(&g_pd3dDevice)) != S_OK)
        return false;

#ifdef DX12_ENABLE_DEBUG_LAYER
    if (pdx12Debug != nullptr)
    {
        ID3D12InfoQueue* pInfoQueue = nullptr;
        g_pd3dDevice->QueryInterface(IID_PPV_ARGS(&pInfoQueue));
        pInfoQueue->SetBreakOnSeverity(D3D12_MESSAGE_SEVERITY_ERROR, true);
        pInfoQueue->SetBreakOnSeverity(D3D12_MESSAGE_SEVERITY_CORRUPTION, true);
        pInfoQueue->SetBreakOnSeverity(D3D12_MESSAGE_SEVERITY_WARNING, true);

        const int D3D12_MESSAGE_ID_FENCE_ZERO_WAIT_ = 1424;
        D3D12_MESSAGE_ID disabledMessages[] = { (D3D12_MESSAGE_ID)D3D12_MESSAGE_ID_FENCE_ZERO_WAIT_ };
        D3D12_INFO_QUEUE_FILTER filter = {};
        filter.DenyList.NumIDs = 1;
        filter.DenyList.pIDList = disabledMessages;
        pInfoQueue->AddStorageFilterEntries(&filter);

        pInfoQueue->Release();
        pdx12Debug->Release();
    }
#endif

    {
        D3D12_DESCRIPTOR_HEAP_DESC desc = {};
        desc.Type = D3D12_DESCRIPTOR_HEAP_TYPE_RTV;
        desc.NumDescriptors = APP_NUM_BACK_BUFFERS;
        desc.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_NONE;
        desc.NodeMask = 1;
        if (g_pd3dDevice->CreateDescriptorHeap(&desc, IID_PPV_ARGS(&g_pd3dRtvDescHeap)) != S_OK)
            return false;

        SIZE_T rtvDescriptorSize = g_pd3dDevice->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_RTV);
        D3D12_CPU_DESCRIPTOR_HANDLE rtvHandle = g_pd3dRtvDescHeap->GetCPUDescriptorHandleForHeapStart();
        for (UINT i = 0; i < APP_NUM_BACK_BUFFERS; i++)
        {
            g_mainRenderTargetDescriptor[i] = rtvHandle;
            rtvHandle.ptr += rtvDescriptorSize;
        }
    }

    {
        D3D12_DESCRIPTOR_HEAP_DESC desc = {};
        desc.Type = D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV;
        desc.NumDescriptors = APP_SRV_HEAP_SIZE;
        desc.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE;
        if (g_pd3dDevice->CreateDescriptorHeap(&desc, IID_PPV_ARGS(&g_pd3dSrvDescHeap)) != S_OK)
            return false;
        g_pd3dSrvDescHeapAlloc.Create(g_pd3dDevice, g_pd3dSrvDescHeap);
    }

    {
        D3D12_COMMAND_QUEUE_DESC desc = {};
        desc.Type = D3D12_COMMAND_LIST_TYPE_DIRECT;
        desc.Flags = D3D12_COMMAND_QUEUE_FLAG_NONE;
        desc.NodeMask = 1;
        if (g_pd3dDevice->CreateCommandQueue(&desc, IID_PPV_ARGS(&g_pd3dCommandQueue)) != S_OK)
            return false;
    }

    for (UINT i = 0; i < APP_NUM_FRAMES_IN_FLIGHT; i++)
        if (g_pd3dDevice->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, IID_PPV_ARGS(&g_frameContext[i].CommandAllocator)) != S_OK)
            return false;

    if (g_pd3dDevice->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT, g_frameContext[0].CommandAllocator, nullptr, IID_PPV_ARGS(&g_pd3dCommandList)) != S_OK ||
        g_pd3dCommandList->Close() != S_OK)
        return false;

    if (g_pd3dDevice->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&g_fence)) != S_OK)
        return false;

    g_fenceEvent = CreateEvent(nullptr, FALSE, FALSE, nullptr);
    if (g_fenceEvent == nullptr)
        return false;

    {
        IDXGIFactory5* dxgiFactory = nullptr;
        IDXGISwapChain1* swapChain1 = nullptr;
        if (CreateDXGIFactory1(IID_PPV_ARGS(&dxgiFactory)) != S_OK)
            return false;

        BOOL allow_tearing = FALSE;
        dxgiFactory->CheckFeatureSupport(DXGI_FEATURE_PRESENT_ALLOW_TEARING, &allow_tearing, sizeof(allow_tearing));
        g_SwapChainTearingSupport = (allow_tearing == TRUE);
        if (g_SwapChainTearingSupport)
            sd.Flags |= DXGI_SWAP_CHAIN_FLAG_ALLOW_TEARING;

        if (dxgiFactory->CreateSwapChainForHwnd(g_pd3dCommandQueue, hWnd, &sd, nullptr, nullptr, &swapChain1) != S_OK)
            return false;
        if (swapChain1->QueryInterface(IID_PPV_ARGS(&g_pSwapChain)) != S_OK)
            return false;
        if (g_SwapChainTearingSupport)
            dxgiFactory->MakeWindowAssociation(hWnd, DXGI_MWA_NO_ALT_ENTER);

        swapChain1->Release();
        dxgiFactory->Release();
        g_pSwapChain->SetMaximumFrameLatency(APP_NUM_BACK_BUFFERS);
        g_hSwapChainWaitableObject = g_pSwapChain->GetFrameLatencyWaitableObject();
    }

    CreateRenderTarget();
    return true;
}

void CleanupDeviceD3D()
{
    CleanupRenderTarget();
    if (g_pSwapChain) { g_pSwapChain->SetFullscreenState(false, nullptr); g_pSwapChain->Release(); g_pSwapChain = nullptr; }
    if (g_hSwapChainWaitableObject != nullptr) { CloseHandle(g_hSwapChainWaitableObject); }
    for (UINT i = 0; i < APP_NUM_FRAMES_IN_FLIGHT; i++)
        if (g_frameContext[i].CommandAllocator) { g_frameContext[i].CommandAllocator->Release(); g_frameContext[i].CommandAllocator = nullptr; }
    if (g_pd3dCommandQueue) { g_pd3dCommandQueue->Release(); g_pd3dCommandQueue = nullptr; }
    if (g_pd3dCommandList) { g_pd3dCommandList->Release(); g_pd3dCommandList = nullptr; }
    if (g_pd3dRtvDescHeap) { g_pd3dRtvDescHeap->Release(); g_pd3dRtvDescHeap = nullptr; }
    if (g_pd3dSrvDescHeap) { g_pd3dSrvDescHeap->Release(); g_pd3dSrvDescHeap = nullptr; }
    if (g_fence) { g_fence->Release(); g_fence = nullptr; }
    if (g_fenceEvent) { CloseHandle(g_fenceEvent); g_fenceEvent = nullptr; }
    if (g_pd3dDevice) { g_pd3dDevice->Release(); g_pd3dDevice = nullptr; }

#ifdef DX12_ENABLE_DEBUG_LAYER
    IDXGIDebug1* pDebug = nullptr;
    if (SUCCEEDED(DXGIGetDebugInterface1(0, IID_PPV_ARGS(&pDebug))))
    {
        pDebug->ReportLiveObjects(DXGI_DEBUG_ALL, DXGI_DEBUG_RLO_SUMMARY);
        pDebug->Release();
    }
#endif
}

void CreateRenderTarget()
{
    for (UINT i = 0; i < APP_NUM_BACK_BUFFERS; i++)
    {
        ID3D12Resource* pBackBuffer = nullptr;
        g_pSwapChain->GetBuffer(i, IID_PPV_ARGS(&pBackBuffer));
        g_pd3dDevice->CreateRenderTargetView(pBackBuffer, nullptr, g_mainRenderTargetDescriptor[i]);
        g_mainRenderTargetResource[i] = pBackBuffer;
    }
}

void CleanupRenderTarget()
{
    WaitForPendingOperations();

    for (UINT i = 0; i < APP_NUM_BACK_BUFFERS; i++)
        if (g_mainRenderTargetResource[i]) { g_mainRenderTargetResource[i]->Release(); g_mainRenderTargetResource[i] = nullptr; }
}

void WaitForPendingOperations()
{
    g_pd3dCommandQueue->Signal(g_fence, ++g_fenceLastSignaledValue);

    g_fence->SetEventOnCompletion(g_fenceLastSignaledValue, g_fenceEvent);
    ::WaitForSingleObject(g_fenceEvent, INFINITE);
}

FrameContext* WaitForNextFrameContext()
{
    FrameContext* frame_context = &g_frameContext[g_frameIndex % APP_NUM_FRAMES_IN_FLIGHT];
    if (g_fence->GetCompletedValue() < frame_context->FenceValue)
    {
        g_fence->SetEventOnCompletion(frame_context->FenceValue, g_fenceEvent);
        HANDLE waitableObjects[] = { g_hSwapChainWaitableObject, g_fenceEvent };
        ::WaitForMultipleObjects(2, waitableObjects, TRUE, INFINITE);
    }
    else
        ::WaitForSingleObject(g_hSwapChainWaitableObject, INFINITE);

    return frame_context;
}

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

LRESULT WINAPI WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    if (ImGui_ImplWin32_WndProcHandler(hWnd, msg, wParam, lParam))
        return true;

    switch (msg)
    {
    case WM_SIZE:
        if (g_pd3dDevice != nullptr && wParam != SIZE_MINIMIZED)
        {
            CleanupRenderTarget();
            DXGI_SWAP_CHAIN_DESC1 desc = {};
            g_pSwapChain->GetDesc1(&desc);
            HRESULT result = g_pSwapChain->ResizeBuffers(0, (UINT)LOWORD(lParam), (UINT)HIWORD(lParam), desc.Format, desc.Flags);
            IM_ASSERT(SUCCEEDED(result) && "Failed to resize swapchain.");
            CreateRenderTarget();
        }
        return 0;
    case WM_DPICHANGED:
    {
        g_dpi = std::clamp(HIWORD(wParam) / 96.0f, 1.0f, 4.0f);
        const RECT* r = (const RECT*)lParam;
        SetWindowPos(hWnd, nullptr, r->left, r->top, r->right - r->left, r->bottom - r->top, SWP_NOZORDER | SWP_NOACTIVATE);
        g_dpiMoved = true;
        return 0;
    }
    case WM_GETMINMAXINFO:
    {
        RECT r = { 0, 0, (LONG)std::lround(820.0f * g_uiScale), (LONG)std::lround(540.0f * g_uiScale) };
        AdjustWindowRectEx(&r, (DWORD)GetWindowLongPtrW(hWnd, GWL_STYLE), FALSE, 0);
        MINMAXINFO* mm = (MINMAXINFO*)lParam;
        mm->ptMinTrackSize.x = r.right - r.left;
        mm->ptMinTrackSize.y = r.bottom - r.top;
        return 0;
    }
    case WM_SYSCOMMAND:
        if ((wParam & 0xfff0) == SC_KEYMENU)
            return 0;
        break;
    case WM_DESTROY:
        ::PostQuitMessage(0);
        return 0;
    }
    return ::DefWindowProcW(hWnd, msg, wParam, lParam);
}


