#include "vr/gfx.h"
#include "ingame/log.h"
#include "ui/ui.h"
#include "imgui.h"
#include "imgui_impl_dx11.h"
#include <windows.h>
#include <d3d11.h>
#include <atomic>
#include <memory>
#include <mutex>
#include <vector>

namespace vrgfx {

namespace {

struct Target {
    int w = 0, h = 0;
    ID3D11Texture2D* tex = nullptr;
    ID3D11ShaderResourceView* srv = nullptr;
    ID3D11RenderTargetView* rtv = nullptr;
    ImGuiContext* ctx = nullptr;
    bool backend = false;
    Build build;
    std::atomic<bool> active{true};
    std::mutex inLock;
    float px = -1, py = -1;
    bool present = false, down = false;
    bool sentPresent = false, sentDown = false;
};

const int kEvent = 0x46A7031;

std::mutex lock;
std::vector<std::unique_ptr<Target>> targets;
std::atomic<int> count{0};
ID3D11Device* device = nullptr;
ID3D11DeviceContext* immediate = nullptr;
bool linear = true;
bool imguiReady = false;
std::atomic<bool> failed{false};
std::atomic<bool> stopWanted{false};
std::atomic<bool> stopped{false};
std::atomic<bool> retired{false};
std::atomic<int> queued{0};
LARGE_INTEGER freq{}, last{};
int faults = 0;
unsigned int faultCode = 0;

void Fail(const char* why) {
    if (!failed.exchange(true)) LOG("vr drawing stopped: %s", why);
}

template <class T>
void Drop(T*& p) {
    if (p) p->Release();
    p = nullptr;
}

void InitContext(Target& t, ImFontAtlas* shared) {
    t.ctx = ImGui::CreateContext(shared);
    ImGui::SetCurrentContext(t.ctx);
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.LogFilename = nullptr;
    io.ConfigFlags |= ImGuiConfigFlags_NoMouseCursorChange;
    io.MouseDrawCursor = false;
    io.DisplaySize = ImVec2((float)t.w, (float)t.h);
    if (!shared) ui::LoadFonts();
    t.backend = ImGui_ImplDX11_Init(device, immediate);
    if (!t.backend) Fail("the drawing backend did not start");
}

bool InitImGui() {
    std::lock_guard<std::mutex> g(lock);
    if (retired || targets.empty()) return false;
    ImFontAtlas* atlas = nullptr;
    for (auto& t : targets) {
        InitContext(*t, atlas);
        if (!atlas) atlas = ImGui::GetIO().Fonts;
        if (failed) return false;
    }
    QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&last);
    imguiReady = true;
    LOG("vr drawing started on the game's render thread");
    return true;
}

void FeedInput(Target& t) {
    float x, y;
    bool present, down;
    {
        std::lock_guard<std::mutex> g(t.inLock);
        x = t.px;
        y = t.py;
        present = t.present;
        down = t.down;
    }
    ImGuiIO& io = ImGui::GetIO();
    if (present) io.AddMousePosEvent(x, y);
    else if (t.sentPresent) io.AddMousePosEvent(-FLT_MAX, -FLT_MAX);
    t.sentPresent = present;
    bool d = present && down;
    if (!present && t.sentDown) d = false;
    if (d != t.sentDown) io.AddMouseButtonEvent(0, d);
    t.sentDown = d;
}

void DrawTarget(Target& t, float dt) {
    if (!t.ctx || !t.rtv || !t.backend || !t.active.load()) return;
    ImGui::SetCurrentContext(t.ctx);
    ImGuiIO& io = ImGui::GetIO();
    io.DisplaySize = ImVec2((float)t.w, (float)t.h);
    io.DeltaTime = dt;
    FeedInput(t);
    ImGui_ImplDX11_NewFrame();
    ImGui::NewFrame();
    if (t.build) t.build(t.w, t.h);
    ImGui::Render();
    ID3D11RenderTargetView* oldRtv[D3D11_SIMULTANEOUS_RENDER_TARGET_COUNT] = {};
    ID3D11DepthStencilView* oldDsv = nullptr;
    ID3D11ShaderResourceView* oldSrv[D3D11_COMMONSHADER_INPUT_RESOURCE_SLOT_COUNT] = {};
    immediate->OMGetRenderTargets(D3D11_SIMULTANEOUS_RENDER_TARGET_COUNT, oldRtv, &oldDsv);
    immediate->PSGetShaderResources(0, D3D11_COMMONSHADER_INPUT_RESOURCE_SLOT_COUNT, oldSrv);
    const float clear[4] = {0, 0, 0, 0};
    immediate->OMSetRenderTargets(1, &t.rtv, nullptr);
    immediate->ClearRenderTargetView(t.rtv, clear);
    ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
    immediate->OMSetRenderTargets(D3D11_SIMULTANEOUS_RENDER_TARGET_COUNT, oldRtv, oldDsv);
    immediate->GenerateMips(t.srv);
    immediate->PSSetShaderResources(0, D3D11_COMMONSHADER_INPUT_RESOURCE_SLOT_COUNT, oldSrv);
    for (ID3D11RenderTargetView*& r : oldRtv) Drop(r);
    for (ID3D11ShaderResourceView*& r : oldSrv) Drop(r);
    Drop(oldDsv);
}

void Teardown() {
    std::lock_guard<std::mutex> g(lock);
    for (auto it = targets.rbegin(); it != targets.rend(); ++it) {
        Target& t = **it;
        if (!t.ctx) continue;
        ImGui::SetCurrentContext(t.ctx);
        if (t.backend) ImGui_ImplDX11_Shutdown();
        t.backend = false;
        ImGui::DestroyContext(t.ctx);
        t.ctx = nullptr;
    }
    ImGui::SetCurrentContext(nullptr);
    imguiReady = false;
    for (auto& t : targets) {
        Drop(t->rtv);
        Drop(t->srv);
        Drop(t->tex);
    }
    Drop(immediate);
    Drop(device);
}

void Render() {
    if (stopped) return;
    if (stopWanted) {
        stopped = true;
        Teardown();
        LOG("vr drawing switched off");
        return;
    }
    if (failed || !device) return;
    if (!immediate) device->GetImmediateContext(&immediate);
    if (!immediate) {
        Fail("no drawing context");
        return;
    }
    if (!imguiReady && !InitImGui()) return;
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    float dt = freq.QuadPart ? (float)(now.QuadPart - last.QuadPart) / (float)freq.QuadPart : 1.0f / 72.0f;
    last = now;
    if (!(dt > 0.0f) || dt > 0.25f) dt = 1.0f / 72.0f;
    std::lock_guard<std::mutex> g(lock);
    if (retired) return;
    for (auto& t : targets) DrawTarget(*t, dt);
}

int Filter(unsigned int code) {
    faultCode = code;
    return EXCEPTION_EXECUTE_HANDLER;
}

void Faulted() {
    if (faults++ < 10) LOG("vr drawing error avoided (code %08X)", faultCode);
    Fail("an error while drawing");
}

void SafeRender() {
    __try {
        Render();
    } __except (Filter(GetExceptionCode())) {
        Faulted();
    }
}

void __stdcall OnEvent(int id) {
    if (id != kEvent) return;
    SafeRender();
    queued.fetch_sub(1);
}

}

bool Setup(void* unityNativeTexture, bool linearColor, std::string& err) {
    if (device) return true;
    if (!unityNativeTexture) {
        err = "no texture from the game";
        return false;
    }
    IUnknown* u = (IUnknown*)unityNativeTexture;
    ID3D11DeviceChild* child = nullptr;
    if (FAILED(u->QueryInterface(__uuidof(ID3D11DeviceChild), (void**)&child)) || !child) {
        err = "the game's texture is not a Direct3D 11 texture";
        return false;
    }
    child->GetDevice(&device);
    child->Release();
    if (!device) {
        err = "no Direct3D 11 device";
        return false;
    }
    linear = linearColor;
    LOG("vr drawing: Direct3D 11 feature level %X, %s color", (unsigned)device->GetFeatureLevel(), linear ? "linear" : "gamma");
    return true;
}

int Add(int w, int h, Build build) {
    if (!device || w <= 0 || h <= 0 || w > 4096 || h > 4096) return -1;
    auto t = std::make_unique<Target>();
    t->w = w;
    t->h = h;
    t->build = std::move(build);
    D3D11_TEXTURE2D_DESC d{};
    d.Width = (UINT)w;
    d.Height = (UINT)h;
    d.MipLevels = 0;
    d.ArraySize = 1;
    d.Format = DXGI_FORMAT_R8G8B8A8_TYPELESS;
    d.SampleDesc.Count = 1;
    d.Usage = D3D11_USAGE_DEFAULT;
    d.BindFlags = D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_RENDER_TARGET;
    d.MiscFlags = D3D11_RESOURCE_MISC_GENERATE_MIPS;
    if (FAILED(device->CreateTexture2D(&d, nullptr, &t->tex))) return -1;
    D3D11_SHADER_RESOURCE_VIEW_DESC sd{};
    sd.Format = linear ? DXGI_FORMAT_R8G8B8A8_UNORM_SRGB : DXGI_FORMAT_R8G8B8A8_UNORM;
    sd.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
    sd.Texture2D.MipLevels = (UINT)-1;
    D3D11_RENDER_TARGET_VIEW_DESC rd{};
    rd.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    rd.ViewDimension = D3D11_RTV_DIMENSION_TEXTURE2D;
    if (FAILED(device->CreateShaderResourceView(t->tex, &sd, &t->srv)) || FAILED(device->CreateRenderTargetView(t->tex, &rd, &t->rtv))) {
        Drop(t->rtv);
        Drop(t->srv);
        Drop(t->tex);
        return -1;
    }
    std::lock_guard<std::mutex> g(lock);
    if (imguiReady) {
        Drop(t->rtv);
        Drop(t->srv);
        Drop(t->tex);
        return -1;
    }
    targets.push_back(std::move(t));
    count = (int)targets.size();
    return (int)targets.size() - 1;
}

void* Srv(int id) {
    std::lock_guard<std::mutex> g(lock);
    return id >= 0 && id < (int)targets.size() ? targets[(size_t)id]->srv : nullptr;
}

void SetPointer(int id, float x, float y, bool present, bool down) {
    if (id < 0 || id >= count.load()) return;
    Target& t = *targets[(size_t)id];
    std::lock_guard<std::mutex> g(t.inLock);
    t.px = x;
    t.py = y;
    t.present = present;
    t.down = down;
}

void SetActive(int id, bool on) {
    if (id < 0 || id >= count.load()) return;
    targets[(size_t)id]->active = on;
}

void* Callback() { return (void*)&OnEvent; }

int EventId() { return kEvent; }

bool Failed() { return failed.load(); }

void Stop() { stopWanted = true; }

void Queue(int delta) { queued.fetch_add(delta); }

int Queued() { return queued.load(); }

bool Stopped() { return stopped.load() || !device; }

void Retire() { retired = true; }

void RunAlone(void (*fn)()) {
    std::lock_guard<std::mutex> g(lock);
    fn();
}

}
