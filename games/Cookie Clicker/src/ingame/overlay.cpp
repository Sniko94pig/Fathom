#include "ingame/overlay.h"
#include "ingame/log.h"
#include "imgui.h"
#include "imgui_impl_dx11.h"
#include "ui/atlas.h"
#include <windows.h>
#include <d3d11.h>
#include <dwmapi.h>
#include <dxgi.h>
#include <algorithm>
#include <atomic>
#include <cfloat>
#include <mutex>
#include <vector>

extern "C" IMAGE_DOS_HEADER __ImageBase;

namespace overlay {

LRESULT CALLBACK GameProcEntry(HWND h, UINT msg, WPARAM w, LPARAM l);

namespace {

enum : WPARAM { kTick = 1, kCreate = 2, kDestroy = 3, kStyle = 4 };
const wchar_t* kClass = L"FathomCookieOverlay";

Callbacks cbs;
HWND game = nullptr;
HWND over = nullptr;
std::atomic<WNDPROC> oWndProc{nullptr};
std::atomic<int> active{0};
UINT kMsg = 0;
HINSTANCE module = nullptr;
std::atomic<bool> wantInteractive{false};
std::atomic<bool> applied{false};
std::atomic<bool> tickQueued{false};
std::atomic<bool> stopping{false};
std::atomic<bool> gone{false};
std::atomic<bool> stuck{false};
std::atomic<bool> attached{false};
HHOOK hook = nullptr;
RECT placed{};
int uiDepth = 0;

ID3D11Device* device = nullptr;
ID3D11DeviceContext* context = nullptr;
IDXGISwapChain* chain = nullptr;
ID3D11RenderTargetView* rtv = nullptr;
ID3D11ShaderResourceView* logoSrv = nullptr;
UINT bufW = 0, bufH = 0;
bool backend = false;
bool lastEmpty = true;
LARGE_INTEGER freq{}, last{};

enum class EvType { Key, Char, Button, Wheel, Focus };
struct Ev {
    EvType type;
    int a;
    bool down;
    float f;
    unsigned mods;
};
std::mutex evLock;
std::vector<Ev> events;

struct KeyMap {
    int vk;
    ImGuiKey key;
};

const KeyMap kKeys[] = {
    {VK_TAB, ImGuiKey_Tab}, {VK_LEFT, ImGuiKey_LeftArrow}, {VK_RIGHT, ImGuiKey_RightArrow}, {VK_UP, ImGuiKey_UpArrow},
    {VK_DOWN, ImGuiKey_DownArrow}, {VK_PRIOR, ImGuiKey_PageUp}, {VK_NEXT, ImGuiKey_PageDown}, {VK_HOME, ImGuiKey_Home},
    {VK_END, ImGuiKey_End}, {VK_INSERT, ImGuiKey_Insert}, {VK_DELETE, ImGuiKey_Delete}, {VK_BACK, ImGuiKey_Backspace},
    {VK_SPACE, ImGuiKey_Space}, {VK_RETURN, ImGuiKey_Enter}, {VK_ESCAPE, ImGuiKey_Escape}, {VK_OEM_7, ImGuiKey_Apostrophe},
    {VK_OEM_COMMA, ImGuiKey_Comma}, {VK_OEM_MINUS, ImGuiKey_Minus}, {VK_OEM_PERIOD, ImGuiKey_Period},
    {VK_OEM_2, ImGuiKey_Slash}, {VK_OEM_1, ImGuiKey_Semicolon}, {VK_OEM_PLUS, ImGuiKey_Equal},
    {VK_OEM_4, ImGuiKey_LeftBracket}, {VK_OEM_5, ImGuiKey_Backslash}, {VK_OEM_6, ImGuiKey_RightBracket},
    {VK_OEM_3, ImGuiKey_GraveAccent}, {VK_CAPITAL, ImGuiKey_CapsLock}, {VK_SCROLL, ImGuiKey_ScrollLock},
    {VK_NUMLOCK, ImGuiKey_NumLock}, {VK_SNAPSHOT, ImGuiKey_PrintScreen}, {VK_PAUSE, ImGuiKey_Pause},
    {VK_NUMPAD0, ImGuiKey_Keypad0}, {VK_NUMPAD1, ImGuiKey_Keypad1}, {VK_NUMPAD2, ImGuiKey_Keypad2},
    {VK_NUMPAD3, ImGuiKey_Keypad3}, {VK_NUMPAD4, ImGuiKey_Keypad4}, {VK_NUMPAD5, ImGuiKey_Keypad5},
    {VK_NUMPAD6, ImGuiKey_Keypad6}, {VK_NUMPAD7, ImGuiKey_Keypad7}, {VK_NUMPAD8, ImGuiKey_Keypad8},
    {VK_NUMPAD9, ImGuiKey_Keypad9}, {VK_DECIMAL, ImGuiKey_KeypadDecimal}, {VK_DIVIDE, ImGuiKey_KeypadDivide},
    {VK_MULTIPLY, ImGuiKey_KeypadMultiply}, {VK_SUBTRACT, ImGuiKey_KeypadSubtract}, {VK_ADD, ImGuiKey_KeypadAdd},
    {VK_LSHIFT, ImGuiKey_LeftShift}, {VK_RSHIFT, ImGuiKey_RightShift}, {VK_LCONTROL, ImGuiKey_LeftCtrl},
    {VK_RCONTROL, ImGuiKey_RightCtrl}, {VK_LMENU, ImGuiKey_LeftAlt}, {VK_RMENU, ImGuiKey_RightAlt},
    {VK_LWIN, ImGuiKey_LeftSuper}, {VK_RWIN, ImGuiKey_RightSuper}, {VK_APPS, ImGuiKey_Menu},
};

ImGuiKey ToKey(int vk) {
    if (vk >= '0' && vk <= '9') return (ImGuiKey)(ImGuiKey_0 + (vk - '0'));
    if (vk >= 'A' && vk <= 'Z') return (ImGuiKey)(ImGuiKey_A + (vk - 'A'));
    if (vk >= VK_F1 && vk <= VK_F12) return (ImGuiKey)(ImGuiKey_F1 + (vk - VK_F1));
    for (const KeyMap& k : kKeys)
        if (k.vk == vk) return k.key;
    return ImGuiKey_None;
}

int Resolve(WPARAM w, LPARAM l) {
    int vk = (int)w;
    bool ext = (l & 0x01000000) != 0;
    if (vk == VK_SHIFT) return (int)MapVirtualKeyW((UINT)((l >> 16) & 0xFF), MAPVK_VSC_TO_VK_EX);
    if (vk == VK_CONTROL) return ext ? VK_RCONTROL : VK_LCONTROL;
    if (vk == VK_MENU) return ext ? VK_RMENU : VK_LMENU;
    return vk;
}

unsigned Mods() {
    unsigned m = 0;
    if (GetKeyState(VK_CONTROL) & 0x8000) m |= 1;
    if (GetKeyState(VK_SHIFT) & 0x8000) m |= 2;
    if (GetKeyState(VK_MENU) & 0x8000) m |= 4;
    return m;
}

void Push(EvType type, int a, bool down, float f = 0) {
    std::lock_guard<std::mutex> g(evLock);
    if (events.size() < 512) events.push_back({type, a, down, f, Mods()});
}

void Place() {
    if (!over || !game || !IsWindow(game)) return;
    RECT rc{};
    GetClientRect(game, &rc);
    POINT tl{0, 0};
    ClientToScreen(game, &tl);
    RECT r{tl.x, tl.y, tl.x + std::max<LONG>(1, rc.right - rc.left), tl.y + std::max<LONG>(1, rc.bottom - rc.top)};
    if (EqualRect(&r, &placed)) return;
    placed = r;
    SetWindowPos(over, nullptr, r.left, r.top, r.right - r.left, r.bottom - r.top, SWP_NOACTIVATE | SWP_NOZORDER | SWP_NOOWNERZORDER);
}

void ApplyStyle() {
    if (!over) return;
    bool want = !stopping && wantInteractive.load();
    if (want == applied.load()) return;
    applied = want;
    LONG_PTR ex = GetWindowLongPtrW(over, GWL_EXSTYLE);
    ex = want ? (ex & ~(LONG_PTR)WS_EX_TRANSPARENT) : (ex | WS_EX_TRANSPARENT);
    SetWindowLongPtrW(over, GWL_EXSTYLE, ex);
    SetWindowPos(over, nullptr, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOOWNERZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
    if (!want) {
        if (GetCapture() == over) ReleaseCapture();
        for (int b = 0; b < 3; ++b) Push(EvType::Button, b, false);
    }
}

struct Busy {
    Busy() { ++active; }
    ~Busy() { --active; }
};

LRESULT CALLBACK OverProc(HWND h, UINT msg, WPARAM w, LPARAM l) {
    Busy busy;
    switch (msg) {
    case WM_NCHITTEST:
        return applied.load() ? HTCLIENT : HTTRANSPARENT;
    case WM_MOUSEACTIVATE:
        if (game && IsWindow(game) && GetForegroundWindow() != game) SetForegroundWindow(game);
        return MA_NOACTIVATE;
    case WM_SETCURSOR:
        if (LOWORD(l) == HTCLIENT) {
            SetCursor(LoadCursorA(nullptr, IDC_ARROW));
            return TRUE;
        }
        break;
    case WM_LBUTTONDOWN:
    case WM_LBUTTONDBLCLK:
    case WM_RBUTTONDOWN:
    case WM_RBUTTONDBLCLK:
    case WM_MBUTTONDOWN:
    case WM_MBUTTONDBLCLK: {
        int b = (msg == WM_LBUTTONDOWN || msg == WM_LBUTTONDBLCLK) ? 0 : (msg == WM_RBUTTONDOWN || msg == WM_RBUTTONDBLCLK) ? 1 : 2;
        Push(EvType::Button, b, true);
        if (GetCapture() != h) SetCapture(h);
        return 0;
    }
    case WM_LBUTTONUP:
    case WM_RBUTTONUP:
    case WM_MBUTTONUP: {
        int b = msg == WM_LBUTTONUP ? 0 : msg == WM_RBUTTONUP ? 1 : 2;
        Push(EvType::Button, b, false);
        if (!(w & (MK_LBUTTON | MK_RBUTTON | MK_MBUTTON)) && GetCapture() == h) ReleaseCapture();
        return 0;
    }
    case WM_MOUSEWHEEL:
        Push(EvType::Wheel, 0, true, (float)GET_WHEEL_DELTA_WPARAM(w) / WHEEL_DELTA);
        return 0;
    case WM_MOUSEHWHEEL:
        Push(EvType::Wheel, 1, true, (float)GET_WHEEL_DELTA_WPARAM(w) / WHEEL_DELTA);
        return 0;
    case WM_CAPTURECHANGED:
        if ((HWND)l != h)
            for (int b = 0; b < 3; ++b) Push(EvType::Button, b, false);
        return 0;
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT:
        ValidateRect(h, nullptr);
        return 0;
    }
    return DefWindowProcW(h, msg, w, l);
}

bool WantKeys() { return !stopping && applied.load() && wantInteractive.load(); }

bool KeyMessage(UINT msg, WPARAM w, LPARAM l) {
    bool down = msg == WM_KEYDOWN || msg == WM_SYSKEYDOWN;
    int vk = Resolve(w, l);
    Push(EvType::Key, vk, down);
    return down && WantKeys() && !(vk == VK_F4 && msg == WM_SYSKEYDOWN);
}

LRESULT CALLBACK GetMsgProc(int code, WPARAM w, LPARAM l) {
    Busy busy;
    if (code == HC_ACTION && w == PM_REMOVE && l && !stopping) {
        MSG* m = (MSG*)l;
        switch (m->message) {
        case WM_KEYDOWN:
        case WM_SYSKEYDOWN:
        case WM_KEYUP:
        case WM_SYSKEYUP:
            if (KeyMessage(m->message, m->wParam, m->lParam)) {
                MSG copy = *m;
                TranslateMessage(&copy);
                m->message = WM_NULL;
            }
            break;
        case WM_CHAR:
            Push(EvType::Char, (int)m->wParam, true);
            if (WantKeys()) m->message = WM_NULL;
            break;
        case WM_SYSCHAR:
        case WM_SYSDEADCHAR:
        case WM_DEADCHAR:
            if (WantKeys()) m->message = WM_NULL;
            break;
        case WM_MOUSEWHEEL:
            if (m->hwnd != over && WantKeys()) {
                Push(EvType::Wheel, 0, true, (float)GET_WHEEL_DELTA_WPARAM(m->wParam) / WHEEL_DELTA);
                m->message = WM_NULL;
            }
            break;
        }
    }
    return CallNextHookEx(nullptr, code, w, l);
}

bool CreateOverlay() {
    if (over) return true;
    WNDCLASSEXW wc{sizeof(wc)};
    wc.lpfnWndProc = OverProc;
    wc.hInstance = module;
    wc.hCursor = LoadCursorA(nullptr, IDC_ARROW);
    wc.lpszClassName = kClass;
    RegisterClassExW(&wc);
    RECT rc{};
    GetClientRect(game, &rc);
    POINT tl{0, 0};
    ClientToScreen(game, &tl);
    over = CreateWindowExW(WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, kClass, L"", WS_POPUP, tl.x, tl.y,
                           std::max<LONG>(1, rc.right), std::max<LONG>(1, rc.bottom), game, nullptr, module, nullptr);
    if (!over) return false;
    SetLayeredWindowAttributes(over, 0, 254, LWA_ALPHA);
    MARGINS margins{-1, -1, -1, -1};
    DwmExtendFrameIntoClientArea(over, &margins);
    applied = false;
    placed = RECT{};
    Place();
    ShowWindow(over, SW_SHOWNOACTIVATE);
    if (!hook) hook = SetWindowsHookExW(WH_GETMESSAGE, GetMsgProc, nullptr, GetCurrentThreadId());
    if (!hook) LOG("keyboard hook could not be set, using the game window only");
    return true;
}

void Unhook() {
    if (hook) UnhookWindowsHookEx(hook);
    hook = nullptr;
}

LRESULT DestroyAll() {
    stopping = true;
    if (cbs.uiStop) {
        try {
            cbs.uiStop();
        } catch (...) {
        }
    }
    Unhook();
    if (over) {
        if (GetCapture() == over) ReleaseCapture();
        DestroyWindow(over);
        over = nullptr;
    }
    UnregisterClassW(kClass, module);
    if (!attached || !game || !IsWindow(game)) return 1;
    if (GetWindowLongPtrW(game, GWLP_WNDPROC) == (LONG_PTR)&GameProcEntry) {
        SetWindowLongPtrW(game, GWLP_WNDPROC, (LONG_PTR)oWndProc.load());
        attached = false;
        return 1;
    }
    stuck = true;
    return 2;
}

}

namespace {

LRESULT HandleOwn(WPARAM w) {
    switch (w) {
    case kTick:
        tickQueued = false;
        if (stopping) return 0;
        Place();
        ApplyStyle();
        if (cbs.uiTick && uiDepth == 0) {
            ++uiDepth;
            try {
                cbs.uiTick();
            } catch (...) {
            }
            --uiDepth;
        }
        return 0;
    case kCreate:
        return CreateOverlay() ? 1 : 0;
    case kDestroy:
        return DestroyAll();
    case kStyle:
        ApplyStyle();
        return 0;
    }
    return 0;
}

}

LRESULT CALLBACK GameProcEntry(HWND h, UINT msg, WPARAM w, LPARAM l) {
    Busy busy;
    if (kMsg && msg == kMsg) return HandleOwn(w);
    WNDPROC next = oWndProc.load();
    if (stopping) return CallWindowProcW(next, h, msg, w, l);
    switch (msg) {
    case WM_KEYDOWN:
    case WM_SYSKEYDOWN:
    case WM_KEYUP:
    case WM_SYSKEYUP:
        if (!hook && KeyMessage(msg, w, l)) return 0;
        break;
    case WM_CHAR:
        if (!hook) {
            Push(EvType::Char, (int)w, true);
            if (WantKeys()) return 0;
        }
        break;
    case WM_MOUSEWHEEL:
        if (!hook && WantKeys()) {
            Push(EvType::Wheel, 0, true, (float)GET_WHEEL_DELTA_WPARAM(w) / WHEEL_DELTA);
            return 0;
        }
        break;
    case WM_ACTIVATEAPP:
        if (!w) Push(EvType::Focus, 0, false);
        break;
    case WM_NCDESTROY: {
        gone = true;
        stopping = true;
        Unhook();
        over = nullptr;
        UnregisterClassW(kClass, module);
        if (GetWindowLongPtrW(h, GWLP_WNDPROC) == (LONG_PTR)&GameProcEntry) {
            SetWindowLongPtrW(h, GWLP_WNDPROC, (LONG_PTR)next);
            attached = false;
        }
        return CallWindowProcW(next, h, msg, w, l);
    }
    case WM_WINDOWPOSCHANGED:
    case WM_SIZE:
    case WM_MOVE:
    case WM_DPICHANGED: {
        LRESULT r = CallWindowProcW(next, h, msg, w, l);
        Place();
        return r;
    }
    }
    return CallWindowProcW(next, h, msg, w, l);
}

namespace {

void ReleaseTarget() {
    if (rtv) rtv->Release();
    rtv = nullptr;
}

bool CreateTarget() {
    ID3D11Texture2D* bb = nullptr;
    if (FAILED(chain->GetBuffer(0, __uuidof(ID3D11Texture2D), (void**)&bb)) || !bb) return false;
    D3D11_TEXTURE2D_DESC td{};
    bb->GetDesc(&td);
    HRESULT hr = device->CreateRenderTargetView(bb, nullptr, &rtv);
    bufW = td.Width;
    bufH = td.Height;
    bb->Release();
    return SUCCEEDED(hr) && rtv;
}

ID3D11ShaderResourceView* MakeTexture(const uint8_t* rgba, int w, int h) {
    D3D11_TEXTURE2D_DESC d{};
    d.Width = (UINT)w;
    d.Height = (UINT)h;
    d.MipLevels = 1;
    d.ArraySize = 1;
    d.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    d.SampleDesc.Count = 1;
    d.Usage = D3D11_USAGE_DEFAULT;
    d.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    D3D11_SUBRESOURCE_DATA s{rgba, (UINT)w * 4, 0};
    ID3D11Texture2D* tex = nullptr;
    if (FAILED(device->CreateTexture2D(&d, &s, &tex)) || !tex) return nullptr;
    ID3D11ShaderResourceView* srv = nullptr;
    device->CreateShaderResourceView(tex, nullptr, &srv);
    tex->Release();
    return srv;
}

std::vector<ID3D11ShaderResourceView*> extraTextures;

void ReleaseD3D() {
    if (backend) ImGui_ImplDX11_Shutdown();
    backend = false;
    ReleaseTarget();
    if (logoSrv) logoSrv->Release();
    logoSrv = nullptr;
    for (ID3D11ShaderResourceView* t : extraTextures) t->Release();
    extraTextures.clear();
    if (chain) chain->Release();
    chain = nullptr;
    if (context) {
        context->ClearState();
        context->Flush();
        context->Release();
    }
    context = nullptr;
    if (device) device->Release();
    device = nullptr;
}

bool InitD3D(std::string& err) {
    DXGI_SWAP_CHAIN_DESC sd{};
    sd.BufferCount = 2;
    sd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    sd.OutputWindow = over;
    sd.SampleDesc.Count = 1;
    sd.Windowed = TRUE;
    sd.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;
    const D3D_FEATURE_LEVEL levels[] = {D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_1, D3D_FEATURE_LEVEL_10_0};
    D3D_FEATURE_LEVEL got{};
    HRESULT hr = D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0, levels, 3, D3D11_SDK_VERSION, &sd, &chain,
                                               &device, &got, &context);
    if (FAILED(hr))
        hr = D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, 0, levels, 3, D3D11_SDK_VERSION, &sd, &chain, &device,
                                           &got, &context);
    if (FAILED(hr) || !chain || !device) {
        char b[64];
        sprintf_s(b, "DirectX 11 could not start (0x%08lX)", (unsigned long)hr);
        err = b;
        ReleaseD3D();
        return false;
    }
    IDXGIFactory* factory = nullptr;
    if (SUCCEEDED(chain->GetParent(__uuidof(IDXGIFactory), (void**)&factory)) && factory) {
        factory->MakeWindowAssociation(over, DXGI_MWA_NO_WINDOW_CHANGES | DXGI_MWA_NO_ALT_ENTER);
        factory->Release();
    }
    if (!CreateTarget()) {
        err = "the menu could not get a drawing surface";
        ReleaseD3D();
        return false;
    }
    if (!ImGui_ImplDX11_Init(device, context)) {
        err = "menu renderer failed to start";
        ReleaseD3D();
        return false;
    }
    backend = true;
    std::vector<uint8_t> px;
    int w = 0, h = 0;
    if (ui::LogoPixels(px, w, h)) logoSrv = MakeTexture(px.data(), w, h);
    if (logoSrv && cbs.logoReady) cbs.logoReady((uint64_t)logoSrv);
    QueryPerformanceFrequency(&freq);
    LOG("overlay ready: %ux%u", bufW, bufH);
    return true;
}

void FeedInput() {
    ImGuiIO& io = ImGui::GetIO();
    io.DisplaySize = ImVec2((float)std::max<UINT>(1, bufW), (float)std::max<UINT>(1, bufH));
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    io.DeltaTime = last.QuadPart ? (float)(now.QuadPart - last.QuadPart) / (float)freq.QuadPart : 1.0f / 60.0f;
    if (io.DeltaTime <= 0) io.DeltaTime = 1.0f / 60.0f;
    if (io.DeltaTime > 0.5f) io.DeltaTime = 0.5f;
    last = now;
    std::vector<Ev> evs;
    {
        std::lock_guard<std::mutex> g(evLock);
        evs.swap(events);
    }
    for (const Ev& e : evs) {
        switch (e.type) {
        case EvType::Key: {
            io.AddKeyEvent(ImGuiMod_Ctrl, (e.mods & 1) != 0);
            io.AddKeyEvent(ImGuiMod_Shift, (e.mods & 2) != 0);
            io.AddKeyEvent(ImGuiMod_Alt, (e.mods & 4) != 0);
            ImGuiKey k = ToKey(e.a);
            if (k != ImGuiKey_None) io.AddKeyEvent(k, e.down);
            break;
        }
        case EvType::Char:
            if (e.a > 0 && e.a < 0x10000) io.AddInputCharacterUTF16((unsigned short)e.a);
            break;
        case EvType::Button:
            io.AddMouseButtonEvent(e.a, e.down);
            break;
        case EvType::Wheel:
            if (e.a == 1) io.AddMouseWheelEvent(e.f, 0);
            else io.AddMouseWheelEvent(0, e.f);
            break;
        case EvType::Focus:
            io.AddFocusEvent(false);
            io.AddFocusEvent(true);
            break;
        }
    }
    float mx = -FLT_MAX, my = -FLT_MAX;
    if (applied.load() && over) {
        POINT p;
        RECT rc{};
        if (GetCursorPos(&p) && ScreenToClient(over, &p) && GetClientRect(over, &rc)) {
            float sx = rc.right > 0 ? (float)bufW / (float)rc.right : 1.0f;
            float sy = rc.bottom > 0 ? (float)bufH / (float)rc.bottom : 1.0f;
            mx = (float)p.x * sx;
            my = (float)p.y * sy;
        }
    }
    io.AddMousePosEvent(mx, my);
}

void Resize() {
    RECT rc{};
    if (!over || !GetClientRect(over, &rc)) return;
    UINT w = (UINT)std::max<LONG>(1, rc.right), h = (UINT)std::max<LONG>(1, rc.bottom);
    if (w == bufW && h == bufH && rtv) return;
    ReleaseTarget();
    if (FAILED(chain->ResizeBuffers(0, w, h, DXGI_FORMAT_UNKNOWN, 0))) {
        static int told = 0;
        if (told++ < 3) LOG("menu surface resize failed");
    }
    CreateTarget();
    lastEmpty = false;
}

}

void* FindGameWindow() {
    struct Best {
        HWND h = nullptr;
        long long area = 0;
    } best;
    EnumWindows(
        [](HWND h, LPARAM p) -> BOOL {
            DWORD pid = 0;
            GetWindowThreadProcessId(h, &pid);
            if (pid != GetCurrentProcessId() || !IsWindowVisible(h) || GetWindow(h, GW_OWNER)) return TRUE;
            wchar_t cls[64] = {};
            GetClassNameW(h, cls, 64);
            if (wcscmp(cls, L"Chrome_WidgetWin_1") != 0) return TRUE;
            RECT r{};
            GetWindowRect(h, &r);
            long long area = (long long)(r.right - r.left) * (long long)(r.bottom - r.top);
            Best* b = (Best*)p;
            if (area > b->area) {
                b->area = area;
                b->h = h;
            }
            return TRUE;
        },
        (LPARAM)&best);
    return best.area > 0 ? best.h : nullptr;
}

bool Start(void* gameWindow, Callbacks cb, std::string& err) {
    cbs = std::move(cb);
    game = (HWND)gameWindow;
    module = (HINSTANCE)&__ImageBase;
    kMsg = RegisterWindowMessageW(L"FathomCookieClickerMenu");
    if (!kMsg) {
        err = "could not register the menu message";
        return false;
    }
    WNDPROC prev = (WNDPROC)GetWindowLongPtrW(game, GWLP_WNDPROC);
    if (!prev) {
        err = "could not read the game window";
        return false;
    }
    oWndProc = prev;
    SetLastError(0);
    WNDPROC got = (WNDPROC)SetWindowLongPtrW(game, GWLP_WNDPROC, (LONG_PTR)&GameProcEntry);
    if (!got && GetLastError() != 0) {
        err = "could not attach to the game window";
        return false;
    }
    if (got && got != prev) oWndProc = got;
    attached = true;
    DWORD_PTR res = 0;
    if (!SendMessageTimeoutW(game, kMsg, kCreate, 0, SMTO_NORMAL | SMTO_ABORTIFHUNG, 10000, &res) || res != 1) {
        err = "the menu window could not be made";
        DWORD_PTR ignored = 0;
        if (!SendMessageTimeoutW(game, kMsg, kDestroy, 0, SMTO_NORMAL | SMTO_ABORTIFHUNG, 5000, &ignored)) stuck = true;
        return false;
    }
    if (!InitD3D(err)) {
        DWORD_PTR ignored = 0;
        if (!SendMessageTimeoutW(game, kMsg, kDestroy, 0, SMTO_NORMAL | SMTO_ABORTIFHUNG, 5000, &ignored)) stuck = true;
        return false;
    }
    return true;
}

void Frame() {
    if (!device || !chain || stopping || gone) {
        Sleep(50);
        return;
    }
    Resize();
    FeedInput();
    ImGui_ImplDX11_NewFrame();
    ImGui::NewFrame();
    try {
        if (cbs.frame) cbs.frame();
    } catch (...) {
        static int reported = 0;
        if (reported++ < 5) LOG("error while drawing the menu");
    }
    ImGui::Render();
    bool want = cbs.interactive && cbs.interactive();
    if (want != wantInteractive.exchange(want) && game) PostMessageW(game, kMsg, kStyle, 0);
    ImDrawData* dd = ImGui::GetDrawData();
    bool empty = !dd || dd->TotalVtxCount == 0;
    if (empty && lastEmpty) {
        Sleep(30);
        return;
    }
    if (!rtv) {
        Sleep(30);
        return;
    }
    const float clear[4] = {0, 0, 0, 0};
    context->OMSetRenderTargets(1, &rtv, nullptr);
    context->ClearRenderTargetView(rtv, clear);
    if (!empty) ImGui_ImplDX11_RenderDrawData(dd);
    HRESULT hr = chain->Present(1, 0);
    lastEmpty = empty;
    if (hr == DXGI_STATUS_OCCLUDED) {
        lastEmpty = false;
        Sleep(50);
    } else if (FAILED(hr)) {
        static int told = 0;
        if (told++ < 3) LOG("menu present failed 0x%08lX", (unsigned long)hr);
        lastEmpty = false;
        Sleep(50);
    }
}

bool GameGone() { return gone.load(); }

uint64_t AddTexture(const uint8_t* rgba, int w, int h) {
    if (!device || !rgba || w <= 0 || h <= 0) return 0;
    ID3D11ShaderResourceView* srv = MakeTexture(rgba, w, h);
    if (!srv) return 0;
    extraTextures.push_back(srv);
    return (uint64_t)srv;
}

void Hide() {
    wantInteractive = false;
    if (game && !gone) PostMessageW(game, kMsg, kStyle, 0);
    if (!device || !chain || !rtv || gone) return;
    const float clear[4] = {0, 0, 0, 0};
    context->OMSetRenderTargets(1, &rtv, nullptr);
    context->ClearRenderTargetView(rtv, clear);
    chain->Present(0, 0);
    lastEmpty = true;
}

void PostTick() {
    if (stopping || gone || !game) return;
    if (tickQueued.exchange(true)) return;
    if (!PostMessageW(game, kMsg, kTick, 0)) tickQueued = false;
}

bool Stop() {
    ReleaseD3D();
    bool ok = true;
    if (attached && !gone && game && IsWindow(game)) {
        DWORD_PTR res = 0;
        if (!SendMessageTimeoutW(game, kMsg, kDestroy, 0, SMTO_NORMAL | SMTO_ABORTIFHUNG, 5000, &res)) {
            ok = false;
            LOG("the game window did not answer, so the menu file stays loaded but does nothing until the game closes");
        } else if (res != 1) {
            ok = false;
            LOG("another program changed the game window after Fathom, so the menu file stays loaded but does nothing until the game closes");
        }
    }
    stopping = true;
    ULONGLONG start = GetTickCount64();
    while (active.load() > 0 && GetTickCount64() - start < 60000) Sleep(20);
    if (active.load() > 0) {
        ok = false;
        LOG("the game window is still busy with Fathom's code, so the menu file stays loaded but does nothing until the game closes");
    }
    return ok && !stuck;
}

}
