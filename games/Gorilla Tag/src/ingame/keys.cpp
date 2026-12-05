#include "ingame/keys.h"
#include "imgui.h"
#include <windows.h>
#include <cwchar>

namespace gtkeys {

namespace {

struct Map {
    int key;
    int vk;
};

const Map kMap[] = {
    {ImGuiKey_Tab, VK_TAB},
    {ImGuiKey_LeftArrow, VK_LEFT},
    {ImGuiKey_RightArrow, VK_RIGHT},
    {ImGuiKey_UpArrow, VK_UP},
    {ImGuiKey_DownArrow, VK_DOWN},
    {ImGuiKey_PageUp, VK_PRIOR},
    {ImGuiKey_PageDown, VK_NEXT},
    {ImGuiKey_Home, VK_HOME},
    {ImGuiKey_End, VK_END},
    {ImGuiKey_Insert, VK_INSERT},
    {ImGuiKey_Delete, VK_DELETE},
    {ImGuiKey_Backspace, VK_BACK},
    {ImGuiKey_Space, VK_SPACE},
    {ImGuiKey_Enter, VK_RETURN},
    {ImGuiKey_Escape, VK_ESCAPE},
    {ImGuiKey_LeftCtrl, VK_LCONTROL},
    {ImGuiKey_LeftShift, VK_LSHIFT},
    {ImGuiKey_LeftAlt, VK_LMENU},
    {ImGuiKey_LeftSuper, VK_LWIN},
    {ImGuiKey_RightCtrl, VK_RCONTROL},
    {ImGuiKey_RightShift, VK_RSHIFT},
    {ImGuiKey_RightAlt, VK_RMENU},
    {ImGuiKey_RightSuper, VK_RWIN},
    {ImGuiKey_Menu, VK_APPS},
    {ImGuiKey_Apostrophe, VK_OEM_7},
    {ImGuiKey_Comma, VK_OEM_COMMA},
    {ImGuiKey_Minus, VK_OEM_MINUS},
    {ImGuiKey_Period, VK_OEM_PERIOD},
    {ImGuiKey_Slash, VK_OEM_2},
    {ImGuiKey_Semicolon, VK_OEM_1},
    {ImGuiKey_Equal, VK_OEM_PLUS},
    {ImGuiKey_LeftBracket, VK_OEM_4},
    {ImGuiKey_Backslash, VK_OEM_5},
    {ImGuiKey_RightBracket, VK_OEM_6},
    {ImGuiKey_GraveAccent, VK_OEM_3},
    {ImGuiKey_Oem102, VK_OEM_102},
    {ImGuiKey_CapsLock, VK_CAPITAL},
    {ImGuiKey_ScrollLock, VK_SCROLL},
    {ImGuiKey_NumLock, VK_NUMLOCK},
    {ImGuiKey_PrintScreen, VK_SNAPSHOT},
    {ImGuiKey_Pause, VK_PAUSE},
    {ImGuiKey_KeypadDecimal, VK_DECIMAL},
    {ImGuiKey_KeypadDivide, VK_DIVIDE},
    {ImGuiKey_KeypadMultiply, VK_MULTIPLY},
    {ImGuiKey_KeypadSubtract, VK_SUBTRACT},
    {ImGuiKey_KeypadAdd, VK_ADD},
};

bool down[256] = {};
bool away = true;
bool lastAll = false;

int Vk(int key) {
    if (key >= ImGuiKey_A && key <= ImGuiKey_Z) return 'A' + (key - ImGuiKey_A);
    if (key >= ImGuiKey_0 && key <= ImGuiKey_9) return '0' + (key - ImGuiKey_0);
    if (key >= ImGuiKey_F1 && key <= ImGuiKey_F24) return VK_F1 + (key - ImGuiKey_F1);
    if (key >= ImGuiKey_Keypad0 && key <= ImGuiKey_Keypad9) return VK_NUMPAD0 + (key - ImGuiKey_Keypad0);
    for (const Map& m : kMap)
        if (m.key == key) return m.vk;
    return 0;
}

const std::vector<int>& All() {
    static std::vector<int> all;
    if (!all.empty()) return all;
    for (int k = ImGuiKey_A; k <= ImGuiKey_Z; ++k) all.push_back(k);
    for (int k = ImGuiKey_0; k <= ImGuiKey_9; ++k) all.push_back(k);
    for (int k = ImGuiKey_F1; k <= ImGuiKey_F24; ++k) all.push_back(k);
    for (int k = ImGuiKey_Keypad0; k <= ImGuiKey_Keypad9; ++k) all.push_back(k);
    for (const Map& m : kMap) all.push_back(m.key);
    return all;
}

bool Foreground() {
    HWND w = GetForegroundWindow();
    DWORD pid = 0;
    if (w) GetWindowThreadProcessId(w, &pid);
    if (pid == 0 || pid != GetCurrentProcessId()) return false;
    wchar_t cls[32] = {};
    if (!GetClassNameW(w, cls, 32)) return false;
    return std::wcscmp(cls, L"UnityWndClass") == 0;
}

}

void Pause() { away = true; }

void Scan(const std::vector<int>* watch, std::vector<int>& fresh) {
    fresh.clear();
    if (!Foreground()) {
        away = true;
        return;
    }
    bool all = watch == nullptr;
    bool first = away || all != lastAll;
    away = false;
    lastAll = all;
    for (int k : all ? All() : *watch) {
        int vk = Vk(k);
        if (vk <= 0 || vk > 255) continue;
        bool d = (GetAsyncKeyState(vk) & 0x8000) != 0;
        if (d && !down[vk] && !first) fresh.push_back(k);
        down[vk] = d;
    }
}

}
