#include "ingame/overlay.h"
#include "ingame/log.h"
#include "imgui.h"
#include "imgui_impl_dx9.h"
#include "ui/atlas.h"
#include "MinHook.h"
#include <windows.h>
#include <d3d9.h>
#include <algorithm>
#include <atomic>
#include <cfloat>
#include <cstring>
#include <mutex>
#include <vector>

namespace overlay {

namespace {

using PresentFn = HRESULT(__stdcall*)(IDirect3DDevice9*, const RECT*, const RECT*, HWND, const RGNDATA*);
using ChainPresentFn = HRESULT(__stdcall*)(IDirect3DSwapChain9*, const RECT*, const RECT*, HWND, const RGNDATA*, DWORD);
using ResetFn = HRESULT(__stdcall*)(IDirect3DDevice9*, D3DPRESENT_PARAMETERS*);
using CursorFn = BOOL(WINAPI*)(LPPOINT);
using KeyStateFn = SHORT(WINAPI*)(int);
using KeyboardFn = BOOL(WINAPI*)(PBYTE);

PresentFn oPresent = nullptr;
ChainPresentFn oChainPresent = nullptr;
ResetFn oReset = nullptr;
void* tPresent = nullptr;
void* tChainPresent = nullptr;
void* tReset = nullptr;

Callbacks cbs;
std::atomic<int> inflight{0};
std::atomic<bool> stopping{false};
std::atomic<bool> drawn{false};
std::atomic<bool> capture{false};
std::atomic<bool> cleanupWanted{false};
std::atomic<bool> cleaned{false};
std::atomic<bool> ready{false};
std::atomic<ULONGLONG> frameAt{0};
thread_local int depth = 0;

struct Guard {
    Guard() { ++inflight; }
    ~Guard() { --inflight; }
};

struct Sub {
    HWND hwnd = nullptr;
    WNDPROC proc = nullptr;
};
Sub subs[8];

struct Slot {
    const char* name;
    void* hook;
    void** at = nullptr;
    void* real = nullptr;
};

IDirect3DDevice9* device = nullptr;
HWND hwnd = nullptr;
bool failed = false;
bool patched = false;
bool captured = false;
bool capturing = false;
bool masked[256] = {};
LARGE_INTEGER freq{}, last{};
IDirect3DTexture9* logoTex = nullptr;
bool logoTried = false;
std::vector<IDirect3DTexture9*> made;
RECT srcRect{}, dstRect{};
bool hasSrc = false, hasDst = false;
HWND dstWnd = nullptr;
UINT bufW = 0, bufH = 0;
POINT lastSeen{};
bool seen = false;

enum class EvType { Key, Char, Button, Wheel, Focus };
struct Ev {
    EvType type;
    int a;
    bool down;
    float f;
    int mods;
};
std::mutex evLock;
std::vector<Ev> events;
std::mutex lifeLock;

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
    {VK_XBUTTON1, ImGuiKey_MouseX1}, {VK_XBUTTON2, ImGuiKey_MouseX2}, {VK_MBUTTON, ImGuiKey_MouseMiddle},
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

void Push(const Ev& e) {
    std::lock_guard<std::mutex> g(evLock);
    if (events.size() < 512) events.push_back(e);
}

bool Down(int vk) { return (GetKeyState(vk) & 0x8000) != 0; }

int Mods() { return (Down(VK_CONTROL) ? 1 : 0) | (Down(VK_SHIFT) ? 2 : 0) | (Down(VK_MENU) ? 4 : 0); }

bool Fresh() {
    ULONGLONG at = frameAt.load();
    return at != 0 && GetTickCount64() - at < 250;
}

bool WantsInput() { return !stopping.load() && Fresh() && cbs.wantsInput && cbs.wantsInput(); }

bool Capturing() { return capture.load() && !stopping.load() && Fresh(); }

bool Shown() { return !stopping.load() && Fresh() && cbs.menuShown && cbs.menuShown(); }

void Track() {
    if (Capturing()) {
        capturing = true;
        return;
    }
    if (!capturing) return;
    capturing = false;
    BYTE ks[256] = {};
    if (!GetKeyboardState(ks)) return;
    for (int vk = 1; vk < 256; ++vk)
        if (ks[vk] & 0x80) masked[vk] = true;
}

bool IsMasked(int vk) { return vk > 0 && vk < 256 && masked[vk]; }

void Unmask(int vk) {
    if (vk > 0 && vk < 256) masked[vk] = false;
}

bool ButtonDown(UINT msg) {
    return msg == WM_LBUTTONDOWN || msg == WM_LBUTTONDBLCLK || msg == WM_RBUTTONDOWN || msg == WM_RBUTTONDBLCLK || msg == WM_MBUTTONDOWN ||
           msg == WM_MBUTTONDBLCLK;
}

bool ButtonUp(UINT msg) { return msg == WM_LBUTTONUP || msg == WM_RBUTTONUP || msg == WM_MBUTTONUP; }

WNDPROC Original(HWND h) {
    for (const Sub& s : subs)
        if (s.hwnd == h) return s.proc;
    return nullptr;
}

LRESULT CALLBACK WndProc(HWND h, UINT msg, WPARAM w, LPARAM l) {
    Guard guard;
    WNDPROC orig = Original(h);
    bool want = WantsInput();
    capture = want;
    Track();
    bool input = false;
    bool swallow = false;
    switch (msg) {
    case WM_KEYDOWN:
    case WM_SYSKEYDOWN:
    case WM_KEYUP:
    case WM_SYSKEYUP: {
        bool down = msg == WM_KEYDOWN || msg == WM_SYSKEYDOWN;
        int vk = Resolve(w, l);
        Push({EvType::Key, vk, down, 0, Mods()});
        input = down;
        if (vk == VK_F4 && msg == WM_SYSKEYDOWN) input = false;
        if (down && !want && !stopping) {
            if ((vk == VK_ESCAPE || (int)w == VK_ESCAPE) && Shown()) {
                masked[VK_ESCAPE] = true;
                swallow = true;
            } else if (!(l & 0x40000000)) {
                Unmask(vk);
                Unmask((int)w);
            } else if (IsMasked(vk) || IsMasked((int)w)) {
                swallow = true;
            }
        }
        break;
    }
    case WM_CHAR:
    case WM_SYSCHAR:
        if (msg == WM_CHAR) Push({EvType::Char, (int)w, true, 0, 0});
        input = true;
        if (!want && !stopping && (int)w == VK_ESCAPE && IsMasked(VK_ESCAPE)) swallow = true;
        break;
    case WM_LBUTTONDOWN:
    case WM_LBUTTONDBLCLK:
        Push({EvType::Button, 0, true, 0, 0});
        input = true;
        break;
    case WM_RBUTTONDOWN:
    case WM_RBUTTONDBLCLK:
        Push({EvType::Button, 1, true, 0, 0});
        input = true;
        break;
    case WM_MBUTTONDOWN:
    case WM_MBUTTONDBLCLK:
        Push({EvType::Button, 2, true, 0, 0});
        input = true;
        break;
    case WM_LBUTTONUP:
        Push({EvType::Button, 0, false, 0, 0});
        break;
    case WM_RBUTTONUP:
        Push({EvType::Button, 1, false, 0, 0});
        break;
    case WM_MBUTTONUP:
        Push({EvType::Button, 2, false, 0, 0});
        break;
    case WM_MOUSEWHEEL:
        Push({EvType::Wheel, 0, true, (float)GET_WHEEL_DELTA_WPARAM(w) / WHEEL_DELTA, 0});
        input = true;
        break;
    case WM_MOUSEMOVE:
        input = true;
        break;
    case WM_SETFOCUS:
        Push({EvType::Focus, 1, true, 0, 0});
        break;
    case WM_KILLFOCUS:
        Push({EvType::Focus, 0, false, 0, 0});
        break;
    case WM_CAPTURECHANGED:
        captured = false;
        break;
    case WM_SETCURSOR:
        if (want && LOWORD(l) == HTCLIENT) input = true;
        break;
    }
    if (want && input) {
        if (msg == WM_SETCURSOR) {
            SetCursor(LoadCursor(nullptr, IDC_ARROW));
            return TRUE;
        }
        if (ButtonDown(msg) && !captured) {
            SetCapture(h);
            captured = true;
        }
        return 0;
    }
    if (captured && (ButtonUp(msg) || msg == WM_KILLFOCUS || stopping) && !Down(VK_LBUTTON) && !Down(VK_RBUTTON) &&
        !Down(VK_MBUTTON)) {
        captured = false;
        if (GetCapture() == h) ReleaseCapture();
    }
    if (swallow) return 0;
    if (!orig) return DefWindowProcW(h, msg, w, l);
    return CallWindowProcW(orig, h, msg, w, l);
}

Slot slots[] = {
    {"GetCursorPos", nullptr},
    {"GetKeyState", nullptr},
    {"GetAsyncKeyState", nullptr},
    {"GetKeyboardState", nullptr},
};

BOOL WINAPI HookCursor(LPPOINT p) {
    Guard guard;
    BOOL r = ((CursorFn)slots[0].real)(p);
    if (!r || !p) return r;
    if (Capturing() && seen) *p = lastSeen;
    else {
        lastSeen = *p;
        seen = true;
    }
    return r;
}

SHORT Filter(int vk, SHORT r) {
    if (stopping.load()) return r;
    Track();
    if (Capturing()) return 0;
    if (vk == VK_ESCAPE && Shown()) {
        if ((r & 0x8000) || Down(VK_ESCAPE)) masked[VK_ESCAPE] = true;
        return 0;
    }
    if (!IsMasked(vk)) return r;
    if (!(r & 0x8000) && !Down(vk)) masked[vk] = false;
    return 0;
}

SHORT WINAPI HookKeyState(int vk) {
    Guard guard;
    SHORT r = ((KeyStateFn)slots[1].real)(vk);
    return Filter(vk, r);
}

SHORT WINAPI HookAsyncKeyState(int vk) {
    Guard guard;
    SHORT r = ((KeyStateFn)slots[2].real)(vk);
    return Filter(vk, r);
}

BOOL WINAPI HookKeyboard(PBYTE keys) {
    Guard guard;
    BOOL r = ((KeyboardFn)slots[3].real)(keys);
    if (!r || !keys || stopping.load()) return r;
    Track();
    if (Capturing()) {
        std::memset(keys, 0, 256);
        return r;
    }
    for (int vk = 1; vk < 256; ++vk) {
        if (!masked[vk]) continue;
        if (keys[vk] & 0x80) keys[vk] &= 0x7F;
        else masked[vk] = false;
    }
    if (Shown()) {
        if (keys[VK_ESCAPE] & 0x80) masked[VK_ESCAPE] = true;
        keys[VK_ESCAPE] &= 0x7F;
    }
    return r;
}

void** FindImport(const char* dll, const char* name) {
    auto base = (uint8_t*)GetModuleHandleW(nullptr);
    auto dos = (IMAGE_DOS_HEADER*)base;
    auto nt = (IMAGE_NT_HEADERS*)(base + dos->e_lfanew);
    const IMAGE_DATA_DIRECTORY& dir = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
    if (!dir.VirtualAddress) return nullptr;
    for (auto imp = (IMAGE_IMPORT_DESCRIPTOR*)(base + dir.VirtualAddress); imp->Name; ++imp) {
        if (_stricmp((const char*)(base + imp->Name), dll) != 0 || !imp->OriginalFirstThunk) continue;
        auto names = (IMAGE_THUNK_DATA*)(base + imp->OriginalFirstThunk);
        auto at = (IMAGE_THUNK_DATA*)(base + imp->FirstThunk);
        for (; names->u1.AddressOfData; ++names, ++at) {
            if (IMAGE_SNAP_BY_ORDINAL(names->u1.Ordinal)) continue;
            auto byName = (IMAGE_IMPORT_BY_NAME*)(base + names->u1.AddressOfData);
            if (std::strcmp((const char*)byName->Name, name) == 0) return (void**)&at->u1.Function;
        }
    }
    return nullptr;
}

bool Write(void** at, void* value) {
    DWORD prot = 0;
    if (!VirtualProtect(at, sizeof(void*), PAGE_READWRITE, &prot)) return false;
    InterlockedExchangePointer(at, value);
    VirtualProtect(at, sizeof(void*), prot, &prot);
    return true;
}

void PatchInput() {
    if (patched) return;
    patched = true;
    slots[0].hook = (void*)&HookCursor;
    slots[1].hook = (void*)&HookKeyState;
    slots[2].hook = (void*)&HookAsyncKeyState;
    slots[3].hook = (void*)&HookKeyboard;
    int done = 0;
    for (Slot& s : slots) {
        s.at = FindImport("user32.dll", s.name);
        if (!s.at) continue;
        s.real = *s.at;
        if (s.real && Write(s.at, s.hook)) ++done;
        else s.at = nullptr;
    }
    LOG("game input hooks: %d of 4", done);
}

bool UnpatchInput() {
    bool clean = true;
    for (Slot& s : slots) {
        if (!s.at) continue;
        if (*s.at == s.hook) {
            Write(s.at, s.real);
        } else {
            LOG("%s was changed by another program after Fathom", s.name);
            clean = false;
        }
        s.at = nullptr;
    }
    return clean;
}

void Subclass(HWND w) {
    if (!w || Original(w)) return;
    for (Sub& s : subs) {
        if (s.hwnd) continue;
        WNDPROC old = (WNDPROC)GetWindowLongPtrW(w, GWLP_WNDPROC);
        if (!old) return;
        s.hwnd = w;
        s.proc = old;
        SetWindowLongPtrW(w, GWLP_WNDPROC, (LONG_PTR)&WndProc);
        return;
    }
}

void FeedInput() {
    ImGuiIO& io = ImGui::GetIO();
    bool srcAtZero = hasSrc && srcRect.left == 0 && srcRect.top == 0 && srcRect.right > 0 && srcRect.bottom > 0;
    float dw = srcAtZero ? (float)srcRect.right : (float)std::max<UINT>(1, bufW);
    float dh = srcAtZero ? (float)srcRect.bottom : (float)std::max<UINT>(1, bufH);
    io.DisplaySize = ImVec2(dw, dh);
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    io.DeltaTime = last.QuadPart ? (float)(now.QuadPart - last.QuadPart) / (float)freq.QuadPart : 1.0f / 60.0f;
    if (io.DeltaTime <= 0) io.DeltaTime = 1.0f / 60.0f;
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
        case EvType::Focus:
            io.AddFocusEvent(e.down);
            break;
        case EvType::Char:
            if (e.a > 0 && e.a < 0x10000) io.AddInputCharacterUTF16((unsigned short)e.a);
            break;
        case EvType::Button:
            io.AddMouseButtonEvent(e.a, e.down);
            break;
        case EvType::Wheel:
            io.AddMouseWheelEvent(0, e.f);
            break;
        }
    }
    if (ImGui::IsKeyDown(ImGuiKey_LeftShift) && !Down(VK_LSHIFT)) io.AddKeyEvent(ImGuiKey_LeftShift, false);
    if (ImGui::IsKeyDown(ImGuiKey_RightShift) && !Down(VK_RSHIFT)) io.AddKeyEvent(ImGuiKey_RightShift, false);
    if (ImGui::IsKeyDown(ImGuiKey_LeftSuper) && !Down(VK_LWIN)) io.AddKeyEvent(ImGuiKey_LeftSuper, false);
    if (ImGui::IsKeyDown(ImGuiKey_RightSuper) && !Down(VK_RWIN)) io.AddKeyEvent(ImGuiKey_RightSuper, false);

    bool want = WantsInput();
    capture = want;
    float mx = -FLT_MAX, my = -FLT_MAX;
    HWND target = dstWnd ? dstWnd : hwnd;
    POINT p;
    RECT cr{};
    if (want && GetCursorPos(&p) && ScreenToClient(target, &p) && GetClientRect(target, &cr)) {
        RECT d = hasDst ? dstRect : cr;
        RECT s = hasSrc ? srcRect : RECT{0, 0, (LONG)bufW, (LONG)bufH};
        float ddw = (float)std::max<LONG>(1, d.right - d.left), ddh = (float)std::max<LONG>(1, d.bottom - d.top);
        mx = (float)(p.x - d.left) * (float)(s.right - s.left) / ddw + (float)s.left;
        my = (float)(p.y - d.top) * (float)(s.bottom - s.top) / ddh + (float)s.top;
    }
    io.AddMousePosEvent(mx, my);
    CURSORINFO ci{sizeof(ci)};
    GetCursorInfo(&ci);
    io.MouseDrawCursor = want && !(ci.flags & CURSOR_SHOWING);
}

IDirect3DTexture9* Texture(const uint8_t* rgba, int w, int h) {
    if (!device || !rgba || w <= 0 || h <= 0) return nullptr;
    IDirect3DTexture9* t = nullptr;
    if (FAILED(device->CreateTexture((UINT)w, (UINT)h, 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, &t, nullptr)) || !t) return nullptr;
    D3DLOCKED_RECT lr{};
    if (FAILED(t->LockRect(0, &lr, nullptr, 0))) {
        t->Release();
        return nullptr;
    }
    for (int y = 0; y < h; ++y) {
        uint8_t* d = (uint8_t*)lr.pBits + (size_t)y * (size_t)lr.Pitch;
        const uint8_t* s = rgba + (size_t)y * (size_t)w * 4;
        for (int x = 0; x < w; ++x) {
            d[x * 4 + 0] = s[x * 4 + 2];
            d[x * 4 + 1] = s[x * 4 + 1];
            d[x * 4 + 2] = s[x * 4 + 0];
            d[x * 4 + 3] = s[x * 4 + 3];
        }
    }
    t->UnlockRect(0);
    return t;
}

void Cleanup() {
    if (!ready) return;
    if (captured) {
        captured = false;
        HWND c = GetCapture();
        if (c && Original(c)) ReleaseCapture();
    }
    ImGui_ImplDX9_Shutdown();
    if (logoTex) logoTex->Release();
    logoTex = nullptr;
    logoTried = false;
    for (IDirect3DTexture9* t : made)
        if (t) t->Release();
    made.clear();
    if (device) device->Release();
    device = nullptr;
    ready = false;
}

bool Init(IDirect3DDevice9* dev) {
    D3DDEVICE_CREATION_PARAMETERS cp{};
    dev->GetCreationParameters(&cp);
    HWND w = nullptr;
    IDirect3DSwapChain9* sc = nullptr;
    if (SUCCEEDED(dev->GetSwapChain(0, &sc)) && sc) {
        D3DPRESENT_PARAMETERS pp{};
        if (SUCCEEDED(sc->GetPresentParameters(&pp))) w = pp.hDeviceWindow;
        sc->Release();
    }
    if (!w) w = cp.hFocusWindow;
    if (!w) {
        LOG("the game window was not found, the menu cannot be shown");
        failed = true;
        return false;
    }
    if (!ImGui_ImplDX9_Init(dev)) {
        LOG("menu renderer failed to start");
        failed = true;
        return false;
    }
    device = dev;
    device->AddRef();
    hwnd = w;
    QueryPerformanceFrequency(&freq);
    Subclass(hwnd);
    Subclass(GetAncestor(hwnd, GA_ROOT));
    Subclass(cp.hFocusWindow);
    PatchInput();
    if (cbs.window) cbs.window(hwnd);
    LOG("overlay ready: window %p, root %p, focus %p, device flags %lx", hwnd, GetAncestor(hwnd, GA_ROOT), cp.hFocusWindow,
        (unsigned long)cp.BehaviorFlags);
    ready = true;
    return true;
}

void Render(IDirect3DDevice9* dev, IDirect3DSurface9* bb, const RECT* src, const RECT* dst, HWND over) {
    if (cleanupWanted) {
        if (!cleaned) {
            Cleanup();
            cleaned = true;
        }
        return;
    }
    {
        std::lock_guard<std::mutex> g(lifeLock);
        if (failed || stopping || !dev || !bb) return;
        if (ready && dev != device) {
            LOG("the game made a new display device, the menu starts again on it");
            Cleanup();
            if (cbs.lost) {
                try {
                    cbs.lost();
                } catch (...) {
                }
            }
        }
        if (!ready && !Init(dev)) return;
    }
    if (dev->TestCooperativeLevel() != D3D_OK) return;
    hasSrc = src != nullptr;
    if (src) srcRect = *src;
    hasDst = dst != nullptr;
    if (dst) dstRect = *dst;
    dstWnd = over;
    D3DSURFACE_DESC bd{};
    if (FAILED(bb->GetDesc(&bd))) return;
    bufW = bd.Width;
    bufH = bd.Height;
    if (!logoTried) {
        logoTried = true;
        std::vector<uint8_t> px;
        int w = 0, h = 0;
        if (ui::LogoPixels(px, w, h)) logoTex = Texture(px.data(), w, h);
        if (logoTex && cbs.logoReady) cbs.logoReady((uint64_t)(uintptr_t)logoTex);
    }
    FeedInput();
    ImGui_ImplDX9_NewFrame();
    ImGui::NewFrame();
    try {
        if (cbs.frame) cbs.frame();
    } catch (...) {
        static int reported = 0;
        if (reported++ < 5) LOG("error while drawing the menu");
    }
    frameAt = GetTickCount64();
    ImGui::Render();
    ImDrawData* dd = ImGui::GetDrawData();
    IDirect3DStateBlock9* saved = nullptr;
    if (dd && dd->TotalVtxCount > 0 && SUCCEEDED(dev->CreateStateBlock(D3DSBT_ALL, &saved)) && saved) {
        saved->Capture();
        IDirect3DSurface9* oldRt = nullptr;
        IDirect3DSurface9* oldDs = nullptr;
        dev->GetRenderTarget(0, &oldRt);
        dev->GetDepthStencilSurface(&oldDs);
        D3DVIEWPORT9 vp{};
        bool gotVp = SUCCEEDED(dev->GetViewport(&vp));
        dev->SetRenderTarget(0, bb);
        dev->SetDepthStencilSurface(nullptr);
        dev->SetRenderState(D3DRS_SRGBWRITEENABLE, FALSE);
        dev->SetRenderState(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_BLUE |
                                                        D3DCOLORWRITEENABLE_ALPHA);
        dev->SetSamplerState(0, D3DSAMP_SRGBTEXTURE, FALSE);
        dev->SetTextureStageState(0, D3DTSS_TEXCOORDINDEX, 0);
        dev->SetTextureStageState(0, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_DISABLE);
        if (SUCCEEDED(dev->BeginScene())) {
            ImGui_ImplDX9_RenderDrawData(dd);
            dev->EndScene();
        }
        if (oldRt) dev->SetRenderTarget(0, oldRt);
        dev->SetDepthStencilSurface(oldDs);
        saved->Apply();
        saved->Release();
        if (gotVp) dev->SetViewport(&vp);
        if (oldRt) oldRt->Release();
        if (oldDs) oldDs->Release();
    }
    drawn = true;
}

HRESULT __stdcall HookPresent(IDirect3DDevice9* dev, const RECT* src, const RECT* dst, HWND over, const RGNDATA* dirty) {
    Guard guard;
    if (depth++ == 0) {
        IDirect3DSurface9* bb = nullptr;
        if (SUCCEEDED(dev->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &bb)) && bb) {
            Render(dev, bb, src, dst, over);
            bb->Release();
        } else if (cleanupWanted && !cleaned) {
            Cleanup();
            cleaned = true;
        }
    }
    HRESULT hr = oPresent(dev, src, dst, over, dirty);
    --depth;
    return hr;
}

HRESULT __stdcall HookChainPresent(IDirect3DSwapChain9* sc, const RECT* src, const RECT* dst, HWND over, const RGNDATA* dirty, DWORD flags) {
    Guard guard;
    if (depth++ == 0) {
        IDirect3DDevice9* dev = nullptr;
        IDirect3DSurface9* bb = nullptr;
        if (SUCCEEDED(sc->GetDevice(&dev)) && dev) {
            if (SUCCEEDED(sc->GetBackBuffer(0, D3DBACKBUFFER_TYPE_MONO, &bb)) && bb) {
                Render(dev, bb, src, dst, over);
                bb->Release();
            }
            dev->Release();
        }
    }
    HRESULT hr = oChainPresent(sc, src, dst, over, dirty, flags);
    --depth;
    return hr;
}

HRESULT __stdcall HookReset(IDirect3DDevice9* dev, D3DPRESENT_PARAMETERS* pp) {
    Guard guard;
    if (ready && dev == device && cleanupWanted && !cleaned) {
        Cleanup();
        cleaned = true;
        return oReset(dev, pp);
    }
    bool mine = ready && dev == device;
    if (mine) ImGui_ImplDX9_InvalidateDeviceObjects();
    HRESULT hr = oReset(dev, pp);
    if (mine && SUCCEEDED(hr)) ImGui_ImplDX9_CreateDeviceObjects();
    if (mine) LOG("display reset: %s", SUCCEEDED(hr) ? "ok" : "failed");
    return hr;
}

bool FindTargets() {
    WNDCLASSEXW wc{sizeof(wc)};
    wc.lpfnWndProc = DefWindowProcW;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.lpszClassName = L"FathomFnaf1Probe";
    RegisterClassExW(&wc);
    HWND w = CreateWindowExW(0, wc.lpszClassName, L"", WS_OVERLAPPEDWINDOW, 0, 0, 64, 64, nullptr, nullptr, wc.hInstance, nullptr);
    if (!w) return false;
    bool ok = false;
    IDirect3D9* d3d = Direct3DCreate9(D3D_SDK_VERSION);
    if (d3d) {
        D3DPRESENT_PARAMETERS pp{};
        pp.Windowed = TRUE;
        pp.SwapEffect = D3DSWAPEFFECT_DISCARD;
        pp.hDeviceWindow = w;
        pp.BackBufferFormat = D3DFMT_UNKNOWN;
        IDirect3DDevice9* dev = nullptr;
        HRESULT hr = d3d->CreateDevice(D3DADAPTER_DEFAULT, D3DDEVTYPE_NULLREF, w,
                                       D3DCREATE_SOFTWARE_VERTEXPROCESSING | D3DCREATE_DISABLE_DRIVER_MANAGEMENT, &pp, &dev);
        if (FAILED(hr) || !dev) hr = d3d->CreateDevice(D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, w, D3DCREATE_SOFTWARE_VERTEXPROCESSING, &pp, &dev);
        if (SUCCEEDED(hr) && dev) {
            void** vt = *(void***)dev;
            tReset = vt[16];
            tPresent = vt[17];
            IDirect3DSwapChain9* sc = nullptr;
            if (SUCCEEDED(dev->GetSwapChain(0, &sc)) && sc) {
                tChainPresent = (*(void***)sc)[3];
                sc->Release();
            }
            ok = true;
            dev->Release();
        }
        d3d->Release();
    }
    DestroyWindow(w);
    UnregisterClassW(wc.lpszClassName, wc.hInstance);
    return ok;
}

}

bool Start(Callbacks cb) {
    cbs = std::move(cb);
    if (!FindTargets()) {
        LOG("could not find the DirectX 9 functions");
        return false;
    }
    if (MH_CreateHook(tPresent, (void*)&HookPresent, (void**)&oPresent) != MH_OK ||
        MH_CreateHook(tReset, (void*)&HookReset, (void**)&oReset) != MH_OK) {
        LOG("render hooks could not be created");
        return false;
    }
    if (tChainPresent && MH_CreateHook(tChainPresent, (void*)&HookChainPresent, (void**)&oChainPresent) != MH_OK) tChainPresent = nullptr;
    MH_EnableHook(tReset);
    if (tChainPresent) MH_EnableHook(tChainPresent);
    MH_EnableHook(tPresent);
    LOG("render hooks installed");
    return true;
}

bool Stop() {
    {
        std::lock_guard<std::mutex> g(lifeLock);
        stopping = true;
    }
    capture = false;
    bool stuck = false;
    for (Sub& s : subs) {
        if (!s.hwnd || !s.proc) continue;
        if (GetWindowLongPtrW(s.hwnd, GWLP_WNDPROC) == (LONG_PTR)&WndProc) SetWindowLongPtrW(s.hwnd, GWLP_WNDPROC, (LONG_PTR)s.proc);
        else if (IsWindow(s.hwnd)) stuck = true;
    }
    bool inputClean = UnpatchInput();
    cleanupWanted = true;
    ULONGLONG start = GetTickCount64(), told = 0;
    while (ready && !cleaned) {
        Sleep(20);
        ULONGLONG waited = GetTickCount64() - start;
        if (waited >= 3000 && waited - told >= 10000) {
            told = waited;
            LOG("waiting for the game to draw a frame so the menu can be removed");
        }
    }
    if (tPresent) MH_DisableHook(tPresent);
    if (tChainPresent) MH_DisableHook(tChainPresent);
    if (tReset) MH_DisableHook(tReset);
    for (int i = 0; i < 200 && inflight.load() > 0; ++i) Sleep(10);
    bool busy = inflight.load() > 0;
    Sleep(100);
    bool leftover = ready && !cleaned;
    if (stuck) LOG("another program changed the game window after Fathom, so the menu file stays loaded but does nothing until the game closes");
    else if (!inputClean) LOG("another program changed the game's input after Fathom, so the menu file stays loaded but does nothing until the game closes");
    else if (busy) LOG("the game is still running Fathom's overlay code, so the menu file stays loaded but does nothing until the game closes");
    else if (leftover) LOG("the menu could not be removed from the game's display, so the menu file stays loaded but does nothing until the game closes");
    return !stuck && inputClean && !busy && !leftover;
}

bool Rendering() { return drawn.load(); }

uint64_t MakeTexture(const uint8_t* rgba, int w, int h) {
    IDirect3DTexture9* t = Texture(rgba, w, h);
    if (!t) return 0;
    made.push_back(t);
    return (uint64_t)(uintptr_t)t;
}

}
