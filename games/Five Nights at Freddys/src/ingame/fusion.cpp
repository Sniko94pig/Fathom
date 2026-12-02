#include "ingame/fusion.h"
#include <windows.h>
#include <cstring>

namespace fusion {

namespace {

const uint32_t kStamp = 0x5562D670;
const uint32_t kImageSize = 0x105000;
const uint32_t kRunHeader = 0xAC9B4;
const uint32_t kApp = 0xAC9AC;

struct Sig {
    uint32_t rva;
    const char* bytes;
};

const Sig kFns[FnCount] = {
    {0x29F40, "A1 ?? ?? ?? ?? 53 83 B8 78 01 00 00 00 56 57 74 06"},
    {0x15100, "8B 02 56 8B F1 66 83 BE 02 02 00 00 00 75 71"},
    {0x0BF20, "A1 ?? ?? ?? ?? B9 01 00 00 00 66 89 48 30 C3"},
    {0x0BF40, "55 8B EC 8B 45 08 66 83 78 10 1A 0F BF 48 12 75 33"},
    {0x17EB0, "55 8B EC 53 8B 1D ?? ?? ?? ?? 56 8B 75 08 57 80 66 0A EF"},
    {0x09060, "55 8B EC 56 8B 75 08 0F BF 46 0E 8D 4E 14 03 C8"},
    {0x1C080, "56 57 8B FA 8B C7 C1 E0 04 8B F1 50 FF 36"},
    {0x022F0, "8B 81 BC 00 00 00 03 C1 0F B7 50 20 F6 C2 01 75 4B"},
    {0x02350, "53 8B D1 56 8B B2 BC 00 00 00 03 F2 0F B7 5E 20 F6 C3 01"},
    {0x31840, "55 8B EC 83 E4 F8 83 EC 5C A1 ?? ?? ?? ?? 33 C4"},
};

const Sig kLayout[] = {
    {0x0D9BE, "8B 47 58 8D 5A 02 66 83 38 FF"},
    {0x0D9D4, "05 92 00 00 00"},
    {0x01031, "8B 80 78 12 00 00 0F BF C9 8B 0C C8"},
    {0x1C183, "8B 8B 80 00 00 00 85 C9"},
    {0x1C1C2, "C1 E6 04 03 33"},
    {0x17F32, "8B 87 B8 00 00 00 41 89 0C 07 33 D2 8B CF E8"},
    {0x2A133, "FF 80 D0 00 00 00"},
};

struct Value {
    int32_t type;
    int32_t pad;
    union {
        int32_t i;
        double d;
    };
};

using CounterFn = void(__fastcall*)(uint8_t*, Value*);
using GrowFn = bool(__fastcall*)(uint8_t*, int);
using ObjFn = void(__fastcall*)(uint8_t*);
using UpdateFn = void(__fastcall*)(uint8_t*, int);

uint8_t* base = nullptr;
void* fns[FnCount] = {};

bool Match(const uint8_t* at, const char* pattern) {
    const char* s = pattern;
    while (*s) {
        while (*s == ' ') ++s;
        if (!*s) break;
        if (s[0] == '?') {
            s += 2;
            ++at;
            continue;
        }
        char hex[3] = {s[0], s[1], 0};
        if ((uint8_t)strtoul(hex, nullptr, 16) != *at) return false;
        s += 2;
        ++at;
    }
    return true;
}

uint32_t U32(uint32_t rva) {
    uint32_t v;
    std::memcpy(&v, base + rva, 4);
    return v;
}

uint8_t* Values(uint8_t* obj) {
    int32_t off = *(int32_t*)(obj + 0x80);
    return off ? obj + off : nullptr;
}

uint8_t* OiList() {
    uint8_t* rh = RunHeader();
    return rh ? *(uint8_t**)(rh + 0x58) : nullptr;
}

}

bool Check(std::string& err, bool& wrongGame) {
    wrongGame = false;
    base = (uint8_t*)GetModuleHandleW(nullptr);
    auto dos = (IMAGE_DOS_HEADER*)base;
    auto nt = (IMAGE_NT_HEADERS*)(base + dos->e_lfanew);
    if (nt->FileHeader.TimeDateStamp != kStamp || nt->OptionalHeader.SizeOfImage != kImageSize) {
        err = "this version of Five Nights at Freddy's is not supported yet";
        wrongGame = true;
        return false;
    }
    for (int i = 0; i < FnCount; ++i) {
        if (!Match(base + kFns[i].rva, kFns[i].bytes)) {
            err = "the game code is different from the version Fathom knows";
            wrongGame = true;
            return false;
        }
        fns[i] = base + kFns[i].rva;
    }
    for (const Sig& s : kLayout) {
        if (!Match(base + s.rva, s.bytes)) {
            err = "the game data layout is different from the version Fathom knows";
            wrongGame = true;
            return false;
        }
    }
    uintptr_t rhAt = (uintptr_t)(base + kRunHeader), appAt = (uintptr_t)(base + kApp);
    if (U32(kFns[Loop].rva + 1) != rhAt || U32(kFns[NextFrame].rva + 1) != rhAt || U32(0x0BF52) != appAt) {
        err = "the game globals are not where Fathom expects them";
        wrongGame = true;
        return false;
    }
    if (!RunHeader() || !OiList()) {
        err = "the game is still starting";
        return false;
    }
    return true;
}

void* Address(Fn f) { return fns[f]; }

void UseOriginal(Fn f, void* original) {
    if (original) fns[f] = original;
}

uint8_t* RunHeader() { return base ? *(uint8_t**)(base + kRunHeader) : nullptr; }

int Quit() {
    uint8_t* rh = RunHeader();
    return rh ? *(int16_t*)(rh + 0x30) : 0;
}

int Loops() {
    uint8_t* rh = RunHeader();
    return rh ? *(int32_t*)(rh + 0xD0) : 0;
}

int IndexOf(int oi) {
    uint8_t* list = OiList();
    if (!list) return -1;
    for (int i = 0; i < 4096; ++i) {
        uint8_t* e = list + (size_t)i * 0x92;
        uint16_t v = *(uint16_t*)e;
        if (v == 0xFFFF) return -1;
        if (v == (uint16_t)oi) return i;
    }
    return -1;
}

int OiAt(int index) {
    uint8_t* list = OiList();
    if (!list || index < 0 || index >= 4096) return -1;
    for (int i = 0; i <= index; ++i)
        if (*(uint16_t*)(list + (size_t)i * 0x92) == 0xFFFF) return -1;
    return *(uint16_t*)(list + (size_t)index * 0x92);
}

uint8_t* First(int oi) {
    int i = IndexOf(oi);
    if (i < 0) return nullptr;
    uint8_t* rh = RunHeader();
    int16_t n = *(int16_t*)(OiList() + (size_t)i * 0x92 + 6);
    if (n < 0) return nullptr;
    uint8_t* objs = *(uint8_t**)(rh + 0x1278);
    if (!objs) return nullptr;
    uint8_t* obj = *(uint8_t**)(objs + (size_t)n * 8);
    if (!obj || OiOf(obj) != oi) return nullptr;
    return obj;
}

uint8_t* Next(uint8_t* obj) {
    if (!obj) return nullptr;
    int16_t n = *(int16_t*)(obj + 0x16);
    if (n < 0) return nullptr;
    uint8_t* objs = *(uint8_t**)(RunHeader() + 0x1278);
    return objs ? *(uint8_t**)(objs + (size_t)n * 8) : nullptr;
}

int OiOf(uint8_t* obj) { return obj ? *(uint16_t*)(obj + 0x12) : -1; }

int Counter(uint8_t* obj) {
    int32_t type = *(int32_t*)(obj + 0x202);
    if (type == 0) return ~*(int32_t*)(obj + 0x20A);
    if (type == 2) return (int)*(double*)(obj + 0x20A);
    return 0;
}

bool SetCounter(uint8_t* obj, int v) {
    if (!obj || !fns[CounterSet]) return false;
    Value val{};
    val.type = 0;
    val.i = v;
    ((CounterFn)fns[CounterSet])(obj, &val);
    return true;
}

int Alt(uint8_t* obj, int i) {
    uint8_t* rv = obj ? Values(obj) : nullptr;
    if (!rv || i < 0 || i >= *(int32_t*)(rv + 4)) return 0;
    Value* v = *(Value**)rv + i;
    if (v->type == 0) return v->i;
    if (v->type == 2) return (int)v->d;
    return 0;
}

bool SetAlt(uint8_t* obj, int i, int v) {
    uint8_t* rv = obj ? Values(obj) : nullptr;
    if (!rv || i < 0 || i > 64) return false;
    if (i >= *(int32_t*)(rv + 4) && !((GrowFn)fns[Grow])(rv, i + 10)) return false;
    Value* val = *(Value**)rv + i;
    val->type = 0;
    val->i = v;
    return true;
}

int X(uint8_t* obj) { return *(int32_t*)(obj + 0x4C); }

int Y(uint8_t* obj) { return *(int32_t*)(obj + 0x54); }

bool Move(uint8_t* obj, int x, int y) {
    if (!obj) return false;
    int32_t movement = *(int32_t*)(obj + 0xCC);
    if (movement == 5 || movement == 0x0E) return false;
    *(int32_t*)(obj + 0x4C) = x;
    *(int32_t*)(obj + 0x54) = y;
    *(int32_t*)(obj + 0x100) = 1;
    *(int32_t*)(obj + 0x16A) = -1;
    *(int32_t*)(obj + 0xFC) = 1;
    return true;
}

bool Visible(uint8_t* obj) {
    uint8_t* rs = obj + *(int32_t*)(obj + 0xBC);
    return !(*(uint16_t*)(rs + 0x20) & 1);
}

void SetVisible(uint8_t* obj, bool on) {
    uint8_t* rs = obj + *(int32_t*)(obj + 0xBC);
    if (on) {
        *(uint16_t*)(rs + 0x20) |= 0x20;
        ((ObjFn)fns[Show])(obj);
    } else {
        ((ObjFn)fns[Hide])(obj);
        *(uint16_t*)(rs + 0x20) &= 0xFFDF;
    }
    *(int32_t*)rs = 0;
}

int Anim(uint8_t* obj) {
    uint8_t* ra = obj + *(int32_t*)(obj + 0xB8);
    return *(int32_t*)(ra + 0x10);
}

int Forced(uint8_t* obj) {
    uint8_t* ra = obj + *(int32_t*)(obj + 0xB8);
    return *(int32_t*)ra;
}

void Force(uint8_t* obj, int forced) {
    uint8_t* ra = obj + *(int32_t*)(obj + 0xB8);
    *(int32_t*)ra = forced;
    ((UpdateFn)fns[AnimUpdate])(obj, 0);
    *(int32_t*)(obj + 0xFC) = 1;
}

}
