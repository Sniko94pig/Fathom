#include "ingame/editor.h"
#include "ingame/basekit.h"
#include "ingame/cheats.h"
#include "ingame/log.h"
#include "ingame/overlay.h"
#include "imgui.h"
#include "ui/icons.h"
#include "ui/ui.h"
#include <nlohmann/json.hpp>
#include <windows.h>
#include <shellapi.h>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <memory>
#include <mutex>
#include <unordered_map>

namespace schedule1 {

namespace {

namespace fs = std::filesystem;
using il2::Method;
using il2::Object;
using un::Vec3;
using namespace ui;

enum Tabs { tPlace, tSaved, tArea };

enum CmdKind { cPick, cRotate, cPlace, cErase, cUndo, cClear, cRemove, cBuild, cSave, cCapture, cRebuild, cClose };

struct Cmd {
    CmdKind kind = cPick;
    std::string text;
    int n = 0;
    kit::Layout layout;
};

struct Line {
    kit::Box box;
    int kind = 0;
};

struct Saved {
    std::wstring file;
    std::string name, where, code, made;
    int items = 0, workers = 0, routes = 0;
};

std::mutex lk;
std::vector<Cmd> cmds;
float vp[16]{};
bool vpOk = false;
std::vector<kit::Part> parts;
std::vector<Line> lines;
std::vector<std::string> planNames;
std::string where, code, status;
bool ring = false;
Vec3 ringAt;
int inItems = 0, inWorkers = 0, inRoutes = 0;
bool listDirty = true;
std::string pickShown;

std::atomic<bool> active{false}, hideMenu{false}, showMenu{false};
std::atomic<int> tab{tPlace};
std::atomic<float> mouseX{-1}, mouseY{-1}, dispW{0}, dispH{0}, rangeM{20};
std::atomic<bool> overPanel{false}, typing{false};

struct Refs {
    Method *ray = nullptr, *w2c = nullptr, *proj = nullptr, *getLP = nullptr, *setLP = nullptr, *getLR = nullptr, *setLR = nullptr;
} R;

bool ready = false;
uint32_t camH = 0;
Vec3 camPos;
float yaw = 0, pitch = 0;
bool looking = false, rmbWas = false, wasBusy = false;
uint32_t homeH = 0;
Vec3 homePos;
un::Quat homeRot;
std::vector<kit::Spot> plans;
std::vector<kit::Spot> lastBuilt;
std::vector<size_t> marks;
std::string plansCode;
std::string pick;
int rot = 0;
double nextCount = 0;
bool begun = false;

std::string search, nameBox, renameBox, areaName;
int catPick = 0;
int savedPick = -1;
bool renaming = false;
int confirmWhat = 0;
std::vector<Saved> savedList;

struct SavedFile {
    fs::file_time_type at;
    uintmax_t size = 0;
    bool ok = false;
    Saved s;
};
std::unordered_map<std::wstring, SavedFile> savedFiles;
const uintmax_t kMaxBuildFile = 2u * 1024 * 1024;

void Push(Cmd c) {
    std::lock_guard<std::mutex> g(lk);
    if (cmds.size() < 64) cmds.push_back(std::move(c));
}

void ClearPlans() {
    plans.clear();
    lastBuilt.clear();
    marks.clear();
    plansCode.clear();
}

void Push(CmdKind k, const std::string& text = {}, int n = 0) {
    Cmd c;
    c.kind = k;
    c.text = text;
    c.n = n;
    Push(std::move(c));
}

std::wstring Wide(const std::string& s) {
    if (s.empty()) return {};
    int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0);
    std::wstring w((size_t)n, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), w.data(), n);
    return w;
}

std::string Narrow(const std::wstring& w) {
    if (w.empty()) return {};
    int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), nullptr, 0, nullptr, nullptr);
    std::string s((size_t)n, '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), s.data(), n, nullptr, nullptr);
    return s;
}

fs::path BuildsDir() { return fs::path(Folder()) / L"builds"; }

std::string Stamp() {
    SYSTEMTIME t;
    GetLocalTime(&t);
    char buf[64];
    std::snprintf(buf, sizeof(buf), "%04d-%02d-%02d %02d:%02d", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute);
    return buf;
}

nlohmann::json ToJson(const kit::Layout& l) {
    nlohmann::json j;
    j["format"] = 1;
    j["name"] = l.name;
    j["code"] = l.code;
    j["where"] = l.where;
    j["made"] = l.made;
    nlohmann::json items = nlohmann::json::array();
    for (const kit::Spot& s : l.items) {
        nlohmann::json o{{"id", s.id}, {"grid", s.grid}, {"x", s.x}, {"y", s.y}, {"rot", s.rot}};
        if (s.on >= 0) o["on"] = s.on;
        items.push_back(o);
    }
    j["items"] = items;
    nlohmann::json workers = nlohmann::json::array();
    for (const kit::Hire& h : l.workers) workers.push_back({{"type", h.type}, {"home", h.home}, {"supplies", h.supplies}, {"jobs", h.jobs}});
    j["workers"] = workers;
    nlohmann::json routes = nlohmann::json::array();
    for (const kit::Route& r : l.routes) {
        nlohmann::json o{{"worker", r.worker}, {"from", r.from}, {"to", r.to}};
        if (r.mode >= 0) {
            o["mode"] = r.mode;
            o["items"] = r.items;
        }
        routes.push_back(o);
    }
    j["routes"] = routes;
    nlohmann::json settings = nlohmann::json::array();
    for (const kit::Setting& s : l.settings) {
        nlohmann::json o{{"item", s.item}, {"dest", s.dest}};
        if (!s.seed.empty()) o["seed"] = s.seed;
        if (!s.adds.empty()) o["adds"] = s.adds;
        if (s.mode >= 0) o["mode"] = s.mode;
        if (!s.recipe.empty()) o["recipe"] = s.recipe;
        settings.push_back(o);
    }
    j["settings"] = settings;
    return j;
}

int Int(const nlohmann::json& o, const char* k, int fallback) {
    auto it = o.find(k);
    return it != o.end() && it->is_number_integer() ? it->get<int>() : fallback;
}

std::string Str(const nlohmann::json& o, const char* k) {
    auto it = o.find(k);
    return it != o.end() && it->is_string() ? it->get<std::string>() : std::string();
}

std::vector<std::string> Strs(const nlohmann::json& o, const char* k) {
    std::vector<std::string> out;
    auto it = o.find(k);
    if (it == o.end() || !it->is_array()) return out;
    for (const auto& v : *it)
        if (v.is_string() && out.size() < 64) out.push_back(v.get<std::string>());
    return out;
}

bool FromJson(const nlohmann::json& j, kit::Layout& l) {
    if (!j.is_object() || !j.contains("items") || !j["items"].is_array()) return false;
    l.name = Str(j, "name");
    l.code = Str(j, "code");
    l.where = Str(j, "where");
    l.made = Str(j, "made");
    int n = (int)j["items"].size();
    if (n > 4000) return false;
    for (const auto& o : j["items"]) {
        if (!o.is_object()) return false;
        kit::Spot s;
        s.id = Str(o, "id");
        s.grid = Int(o, "grid", 0);
        s.x = Int(o, "x", 0);
        s.y = Int(o, "y", 0);
        s.rot = Int(o, "rot", 0);
        s.on = Int(o, "on", -1);
        if (s.id.empty() || s.on >= n) return false;
        l.items.push_back(s);
    }
    auto inRange = [n](int v) { return v >= -1 && v < n; };
    if (j.contains("workers") && j["workers"].is_array())
        for (const auto& o : j["workers"]) {
            if (!o.is_object() || l.workers.size() >= 64) continue;
            kit::Hire h;
            h.type = std::clamp(Int(o, "type", 0), 0, 3);
            h.home = Int(o, "home", -1);
            h.supplies = Int(o, "supplies", -1);
            if (!inRange(h.home)) h.home = -1;
            if (!inRange(h.supplies)) h.supplies = -1;
            if (o.contains("jobs") && o["jobs"].is_array())
                for (const auto& v : o["jobs"])
                    if (v.is_number_integer() && v.get<int>() >= 0 && v.get<int>() < n && h.jobs.size() < 64) h.jobs.push_back(v.get<int>());
            l.workers.push_back(h);
        }
    int w = (int)l.workers.size();
    if (j.contains("routes") && j["routes"].is_array())
        for (const auto& o : j["routes"]) {
            if (!o.is_object() || l.routes.size() >= 256) continue;
            kit::Route r;
            r.worker = Int(o, "worker", -1);
            r.from = Int(o, "from", -1);
            r.to = Int(o, "to", -1);
            if (r.worker < 0 || r.worker >= w || r.from < 0 || r.from >= n || r.to < 0 || r.to >= n) continue;
            r.mode = std::clamp(Int(o, "mode", -1), -1, 1);
            r.items = Strs(o, "items");
            l.routes.push_back(r);
        }
    if (j.contains("settings") && j["settings"].is_array())
        for (const auto& o : j["settings"]) {
            if (!o.is_object() || l.settings.size() >= 4000) continue;
            kit::Setting s;
            s.item = Int(o, "item", -1);
            s.seed = Str(o, "seed");
            s.adds = Strs(o, "adds");
            if (s.adds.size() > 3) s.adds.resize(3);
            s.dest = Int(o, "dest", -1);
            s.mode = std::clamp(Int(o, "mode", -1), -1, 2);
            s.recipe = Str(o, "recipe");
            if (s.recipe.size() > 64) s.recipe.clear();
            if (s.item < 0 || s.item >= n || !inRange(s.dest)) continue;
            l.settings.push_back(s);
        }
    return true;
}

bool ReadLayout(const fs::path& file, kit::Layout& l) {
    try {
        std::error_code ec;
        uintmax_t size = fs::file_size(file, ec);
        if (ec || size > kMaxBuildFile) return false;
        std::ifstream in(file);
        if (!in) return false;
        nlohmann::json j = nlohmann::json::parse(in, nullptr, false);
        return FromJson(j, l);
    } catch (...) {
        return false;
    }
}

bool WriteJson(const fs::path& file, const nlohmann::json& j) {
    try {
        fs::create_directories(file.parent_path());
        fs::path tmp = file;
        tmp += L".tmp";
        {
            std::ofstream out(tmp, std::ios::trunc | std::ios::binary);
            if (!out) return false;
            out << j.dump(2);
            if (!out) return false;
        }
        fs::rename(tmp, file);
        return true;
    } catch (...) {
        return false;
    }
}

std::wstring SafeName(const std::string& name) {
    std::wstring w = Wide(name), out;
    for (wchar_t ch : w) {
        if (ch < 32 || std::wcschr(L"<>:\"/\\|?*", ch)) continue;
        out += ch;
        if (out.size() >= 40) break;
    }
    while (!out.empty() && (out.back() == L' ' || out.back() == L'.')) out.pop_back();
    return out.empty() ? L"build" : out;
}

bool SaveLayout(kit::Layout l, std::string& said) {
    if (Folder().empty()) {
        said = "No folder to save builds in";
        return false;
    }
    if (l.made.empty()) l.made = Stamp();
    SYSTEMTIME t;
    GetLocalTime(&t);
    wchar_t stamp[40];
    swprintf_s(stamp, L"-%04d%02d%02d-%02d%02d%02d", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond);
    fs::path file = BuildsDir() / (SafeName(l.name) + stamp + L".json");
    if (!WriteJson(file, ToJson(l))) {
        said = "Could not save the build file";
        return false;
    }
    {
        std::lock_guard<std::mutex> g(lk);
        listDirty = true;
    }
    said = "Saved " + l.name;
    return true;
}

std::mutex scanLock;

std::vector<Saved> ScanList() {
    std::lock_guard<std::mutex> g(scanLock);
    std::vector<Saved> list;
    std::unordered_map<std::wstring, SavedFile> seen;
    try {
        fs::path dir = BuildsDir();
        if (!Folder().empty() && fs::exists(dir))
            for (const auto& e : fs::directory_iterator(dir)) {
                if (!e.is_regular_file() || e.path().extension() != L".json") continue;
                std::error_code ec;
                SavedFile f;
                f.at = e.last_write_time(ec);
                if (ec) continue;
                f.size = e.file_size(ec);
                if (ec) continue;
                std::wstring key = e.path().wstring();
                auto it = savedFiles.find(key);
                if (it != savedFiles.end() && it->second.at == f.at && it->second.size == f.size) {
                    f = it->second;
                } else {
                    kit::Layout l;
                    f.ok = f.size <= kMaxBuildFile && ReadLayout(e.path(), l);
                    if (f.ok) {
                        Saved& s = f.s;
                        s.file = key;
                        s.name = l.name.empty() ? "Build" : l.name;
                        s.where = l.where;
                        s.code = l.code;
                        s.made = l.made;
                        for (const kit::Spot& sp : l.items)
                            if (sp.on < 0) ++s.items;
                        s.workers = (int)l.workers.size();
                        s.routes = (int)l.routes.size();
                    }
                }
                if (f.ok) list.push_back(f.s);
                seen[key] = std::move(f);
                if (list.size() >= 500) break;
            }
    } catch (...) {
    }
    savedFiles.swap(seen);
    std::sort(list.begin(), list.end(), [](const Saved& a, const Saved& b) { return a.made > b.made; });
    return list;
}

void LoadList() {
    std::vector<Saved> list = ScanList();
    savedList.swap(list);
    if (savedPick >= (int)savedList.size()) savedPick = -1;
}

bool Rename(const Saved& s, const std::string& name) {
    kit::Layout l;
    if (!ReadLayout(s.file, l)) return false;
    l.name = name;
    return WriteJson(s.file, ToJson(l));
}

bool Remove(const Saved& s) {
    try {
        return fs::remove(fs::path(s.file));
    } catch (...) {
        return false;
    }
}

un::Quat QuatOf(float yawDeg, float pitchDeg) {
    float y = yawDeg * 0.01745329f * 0.5f, p = pitchDeg * 0.01745329f * 0.5f;
    float sy = std::sin(y), cy = std::cos(y), sp = std::sin(p), cp = std::cos(p);
    return {cy * sp, sy * cp, -sy * sp, cy * cp};
}

Vec3 Forward(float yawDeg, float pitchDeg) {
    float y = yawDeg * 0.01745329f, p = pitchDeg * 0.01745329f;
    return {std::sin(y) * std::cos(p), -std::sin(p), std::cos(y) * std::cos(p)};
}

bool Matrix(Method* m, Object* cam, float* out) {
    if (!m) return false;
    bool ok = false;
    Object* r = un::Call(m, cam, {}, &ok);
    if (!ok || !r) return false;
    void* p = il2::Unbox(r);
    if (!p) return false;
    std::memcpy(out, p, sizeof(float) * 16);
    for (int i = 0; i < 16; ++i)
        if (!std::isfinite(out[i])) return false;
    return true;
}

void Mul(const float* a, const float* b, float* c) {
    for (int col = 0; col < 4; ++col)
        for (int row = 0; row < 4; ++row) {
            float s = 0;
            for (int k = 0; k < 4; ++k) s += a[k * 4 + row] * b[col * 4 + k];
            c[col * 4 + row] = s;
        }
}

bool Held(int vk) { return !typing.load() && GameFocused() && (GetAsyncKeyState(vk) & 0x8000) != 0; }

Object* Camera() {
    Object* cam = il2::Pinned(camH);
    if (cam && un::Alive(cam)) return cam;
    il2::Unpin(camH);
    camH = 0;
    cam = un::MainCamera();
    if (!cam || !un::Alive(cam)) return nullptr;
    camH = il2::Pin(cam);
    return cam;
}

void Unhold() {
    il2::Unpin(homeH);
    homeH = 0;
    il2::Unpin(camH);
    camH = 0;
}

bool Ray(Vec3& from, Vec3& dir) {
    Object* cam = Camera();
    float mx = mouseX.load(), my = mouseY.load(), h = dispH.load();
    if (!cam || !R.ray || mx < 0 || my < 0 || h <= 0) return false;
    float pt[3] = {mx, h - my, 0.0f};
    bool ok = false;
    Object* r = un::Call(R.ray, cam, {pt}, &ok);
    if (!ok || !r) return false;
    const float* f = (const float*)il2::Unbox(r);
    if (!f) return false;
    from = {f[0], f[1], f[2]};
    dir = un::Norm({f[3], f[4], f[5]});
    return std::isfinite(from.x) && std::isfinite(dir.x) && un::Len(dir) > 0.5f;
}

void Finish(bool backToMenu) {
    if (!active.load()) return;
    active = false;
    overlay::SetLook(false);
    looking = false;
    rmbWas = false;
    kit::End();
    begun = false;
    Object* home = il2::Pinned(homeH);
    if (home && un::Alive(home) && R.setLP && R.setLR) {
        un::Call(R.setLP, home, {&homePos});
        un::Call(R.setLR, home, {&homeRot});
    }
    Unhold();
    {
        std::lock_guard<std::mutex> g(lk);
        lines.clear();
        ring = false;
        vpOk = false;
        cmds.clear();
    }
    if (backToMenu) showMenu = true;
}

void Begin(const Ctx& c) {
    std::string cd, wh;
    std::string why = kit::Begin(c, cd, wh);
    begun = why.empty();
    if (begun && cd != plansCode) {
        ClearPlans();
        plansCode = cd;
    }
    std::lock_guard<std::mutex> g(lk);
    code = cd;
    where = wh;
    status = why;
}

void Open(const Ctx& c, int which) {
    if (!c.player) {
        Note("Your character is not ready yet");
        return;
    }
    Object* cam = Camera();
    if (!cam) {
        Note("The camera is not ready yet");
        return;
    }
    il2::Unpin(homeH);
    homeH = 0;
    Object* tr = un::TransformOf(cam);
    if (tr && R.getLP && R.getLR) {
        bool okP = false, okR = false;
        Object* lp = un::Call(R.getLP, tr, {}, &okP);
        Object* lr = un::Call(R.getLR, tr, {}, &okR);
        const float* p = okP && lp ? (const float*)il2::Unbox(lp) : nullptr;
        const float* q = okR && lr ? (const float*)il2::Unbox(lr) : nullptr;
        if (p && q) {
            homePos = {p[0], p[1], p[2]};
            homeRot = {q[0], q[1], q[2], q[3]};
            homeH = il2::Pin(tr);
        }
    }
    if (!homeH) {
        Note("The camera is not ready yet");
        return;
    }
    camPos = un::Position(cam);
    Vec3 f = un::Forward(cam);
    yaw = std::atan2(f.x, f.z) * 57.29578f;
    pitch = std::clamp(-std::asin(std::clamp(f.y, -1.0f, 1.0f)) * 57.29578f, -89.0f, 89.0f);
    Begin(c);
    std::vector<kit::Part> list = kit::Parts();
    {
        std::lock_guard<std::mutex> g(lk);
        parts.swap(list);
        listDirty = true;
    }
    if (pick.empty() || std::none_of(parts.begin(), parts.end(), [](const kit::Part& p) { return p.id == pick; })) pick.clear();
    tab = which;
    hideMenu = true;
    {
        std::lock_guard<std::mutex> g(lk);
        cmds.clear();
    }
    active = true;
    Note(which == tPlace ? "Build editor: left click places, right mouse looks around, Esc closes" : "Build editor open");
}

const kit::Part* PartOf(const std::string& id) {
    for (const kit::Part& p : parts)
        if (p.id == id) return &p;
    return nullptr;
}

void Fly(const Ctx& c) {
    Object* cam = Camera();
    if (!cam) return;
    bool rmb = GameFocused() && (GetAsyncKeyState(VK_RBUTTON) & 0x8000) != 0;
    if (rmb && !rmbWas && !overPanel.load()) looking = true;
    if (!rmb) looking = false;
    rmbWas = rmb;
    overlay::SetLook(looking);
    float dx = 0, dy = 0;
    overlay::TakeLook(dx, dy);
    if (looking) {
        yaw = std::fmod(yaw + dx * 0.12f, 360.0f);
        pitch = std::clamp(pitch + dy * 0.12f, -89.0f, 89.0f);
    }
    float dt = std::clamp(c.dt, 0.0f, 0.1f);
    float speed = Held(VK_SHIFT) ? 18.0f : 6.0f;
    Vec3 f = Forward(yaw, pitch);
    float yr = yaw * 0.01745329f;
    Vec3 r{std::cos(yr), 0.0f, -std::sin(yr)};
    Vec3 mv;
    if (Held('W')) mv = un::Add(mv, f);
    if (Held('S')) mv = un::Sub(mv, f);
    if (Held('D')) mv = un::Add(mv, r);
    if (Held('A')) mv = un::Sub(mv, r);
    if (Held(VK_SPACE) || Held('E')) mv.y += 1.0f;
    if (Held(VK_CONTROL) || Held('Q')) mv.y -= 1.0f;
    if (un::Len(mv) > 0.01f) camPos = un::Add(camPos, un::Mul(un::Norm(mv), speed * dt));
    if (c.player) {
        Vec3 me = un::Position(c.player);
        Vec3 off = un::Sub(camPos, me);
        float d = un::Len(off);
        if (d > 150.0f) camPos = un::Add(me, un::Mul(off, 150.0f / d));
    }
    un::SetPosition(cam, camPos);
    un::SetRotation(cam, QuatOf(yaw, pitch));
}

void DropPlan(size_t i) {
    if (i >= plans.size()) return;
    std::vector<kit::Spot> out;
    std::vector<int> map(plans.size(), -1);
    for (size_t k = 0; k < plans.size(); ++k) {
        if (k == i || (plans[k].on >= 0 && (size_t)plans[k].on == i)) continue;
        map[k] = (int)out.size();
        out.push_back(plans[k]);
    }
    for (kit::Spot& s : out)
        if (s.on >= 0) s.on = map[(size_t)s.on];
    plans.swap(out);
}

std::string PartName(const std::string& id) {
    const kit::Part* p = PartOf(id);
    return p ? p->name : id;
}

kit::Layout FromPlans(const std::vector<kit::Spot>& list, const std::string& name) {
    kit::Layout l;
    l.name = name.empty() ? "My build" : name;
    l.code = code;
    l.where = where;
    l.made = Stamp();
    l.items = list;
    return l;
}

void Run(Cmd& m, const Ctx& c) {
    switch (m.kind) {
    case cPick:
        pick = m.text;
        break;
    case cRotate:
        rot = (rot + 90) % 360;
        break;
    case cPlace: {
        const kit::Part* p = PartOf(pick);
        Vec3 from, dir;
        if (!begun || !p || !Ray(from, dir)) break;
        std::vector<kit::Spot> at;
        kit::Box box;
        bool fits = false;
        if (!kit::Hover(from, dir, *p, rot, plans, at, box, fits) || !fits) {
            Note(p->hang ? "Point at a rack plan to hang the light on" : "It doesn't fit there");
            break;
        }
        if (plans.size() + at.size() > 400) {
            Note("That's the most plans at once");
            break;
        }
        int base = (int)plans.size();
        marks.push_back(plans.size());
        for (kit::Spot s : at) {
            if (s.on <= -10) s.on = base + (-10 - s.on);
            plans.push_back(s);
        }
        break;
    }
    case cErase: {
        Vec3 from, dir;
        if (!Ray(from, dir)) break;
        int i = kit::PlanAt(from, dir, plans);
        if (i >= 0) {
            DropPlan((size_t)i);
            marks.clear();
        }
        break;
    }
    case cUndo:
        if (!marks.empty()) {
            size_t to = std::min(marks.back(), plans.size());
            marks.pop_back();
            plans.resize(to);
        } else if (!plans.empty()) {
            DropPlan(plans.size() - 1);
        }
        break;
    case cRemove:
        if (m.n >= 0) {
            DropPlan((size_t)m.n);
            marks.clear();
        }
        break;
    case cClear:
        plans.clear();
        marks.clear();
        break;
    case cBuild: {
        if (plans.empty()) {
            Note("Place something first");
            break;
        }
        std::string why = kit::Build(FromPlans(plans, m.text), c);
        if (!why.empty()) {
            Note(why);
            break;
        }
        lastBuilt = plans;
        plans.clear();
        marks.clear();
        break;
    }
    case cSave: {
        const std::vector<kit::Spot>& list = plans.empty() ? lastBuilt : plans;
        if (list.empty()) {
            Note("Place something first");
            break;
        }
        std::string said;
        SaveLayout(FromPlans(list, m.text), said);
        Note(said);
        break;
    }
    case cCapture: {
        kit::Layout l;
        Vec3 center = c.player ? un::Position(c.player) : camPos;
        std::string why = kit::Capture(c, center, std::clamp(rangeM.load(), 3.0f, 100.0f), l);
        if (!why.empty()) {
            Note(why);
            break;
        }
        l.name = m.text.empty() ? "Saved area" : m.text;
        l.made = Stamp();
        std::string said;
        SaveLayout(l, said);
        Note(said);
        break;
    }
    case cRebuild: {
        if (!begun) {
            Begin(c);
            if (!begun) {
                Note(status.empty() ? "Stand in one of your properties first" : status);
                break;
            }
        }
        if (!m.layout.code.empty() && m.layout.code != code) {
            Note("This build is for " + (m.layout.where.empty() ? std::string("another property") : m.layout.where) + ". Go there first");
            break;
        }
        std::string why = kit::Build(m.layout, c);
        if (!why.empty()) Note(why);
        break;
    }
    case cClose:
        Finish(true);
        break;
    }
}

void Publish(const Ctx& c) {
    std::vector<Line> out;
    std::vector<std::string> names;
    for (size_t i = 0; i < plans.size(); ++i) {
        Line ln;
        ln.kind = 2;
        if (kit::BoxOf(plans, i, ln.box)) out.push_back(ln);
        std::string n = PartName(plans[i].id);
        if (plans[i].on >= 0) n += " (on rack)";
        names.push_back(n);
    }
    int t = tab.load();
    Vec3 from, dir;
    bool hasRay = !overPanel.load() && !looking && Ray(from, dir);
    if (hasRay && t == tPlace && begun) {
        int under = kit::PlanAt(from, dir, plans);
        if (under >= 0 && (size_t)under < plans.size()) {
            Line ln;
            ln.kind = 3;
            if (kit::BoxOf(plans, (size_t)under, ln.box)) out.push_back(ln);
        }
        const kit::Part* p = PartOf(pick);
        if (p) {
            std::vector<kit::Spot> at;
            Line ln;
            bool fits = false;
            if (kit::Hover(from, dir, *p, rot, plans, at, ln.box, fits)) {
                ln.kind = fits ? 0 : 1;
                out.push_back(ln);
            }
        }
    }
    bool showRing = t == tArea && c.player;
    Vec3 me = c.player ? un::Position(c.player) : Vec3{};
    float range = std::clamp(rangeM.load(), 3.0f, 100.0f);
    if (showRing && c.now >= nextCount) {
        nextCount = c.now + 0.5;
        int a = 0, b = 0, d = 0;
        kit::Count(c, me, range, a, b, d);
        std::lock_guard<std::mutex> g(lk);
        inItems = a;
        inWorkers = b;
        inRoutes = d;
    }
    float v[16], p[16], m[16];
    Object* cam = Camera();
    bool ok = cam && Matrix(R.w2c, cam, v) && Matrix(R.proj, cam, p);
    if (ok) Mul(p, v, m);
    std::lock_guard<std::mutex> g(lk);
    lines.swap(out);
    planNames.swap(names);
    pickShown = pick;
    ring = showRing;
    ringAt = me;
    vpOk = ok;
    if (ok) std::memcpy(vp, m, sizeof(vp));
}

bool Resolve(std::string& err) {
    R.ray = un::E.camera ? un::M(un::E.camera, "ScreenPointToRay", std::vector<std::string>{"UnityEngine.Vector3"}) : nullptr;
    R.w2c = un::E.camera ? un::M(un::E.camera, "get_worldToCameraMatrix", 0) : nullptr;
    R.proj = un::E.camera ? un::M(un::E.camera, "get_projectionMatrix", 0) : nullptr;
    if (un::E.transform) {
        R.getLP = un::M(un::E.transform, "get_localPosition", 0);
        R.setLP = un::M(un::E.transform, "set_localPosition", 1);
        R.getLR = un::M(un::E.transform, "get_localRotation", 0);
        R.setLR = un::M(un::E.transform, "set_localRotation", 1);
    }
    ready = R.ray && R.w2c && R.proj && un::E.camMain && R.getLP && R.setLP && R.getLR && R.setLR && kit::Ready();
    if (!ready) err = "build editor parts are missing";
    return ready;
}

bool Supported(const std::string& id) {
    return ready && (id == "build_editor" || id == "saved_builds" || id == "save_area");
}

bool Action(const std::string& id, const Ctx& c) {
    int which = id == "build_editor" ? tPlace : id == "saved_builds" ? tSaved : id == "save_area" ? tArea : -1;
    if (which < 0) return false;
    if (active.load()) {
        tab = which;
        return true;
    }
    Open(c, which);
    return true;
}

void Tick(const Ctx& c) {
    if (!c.inWorld && (!plans.empty() || !lastBuilt.empty() || !plansCode.empty())) ClearPlans();
    if (!active.load()) return;
    if (!c.inWorld || !c.player || c.stopping) {
        Finish(false);
        return;
    }
    std::vector<Cmd> todo;
    {
        std::lock_guard<std::mutex> g(lk);
        todo.swap(cmds);
    }
    for (Cmd& m : todo) {
        Run(m, c);
        if (!active.load()) return;
    }
    bool busy = kit::Busy();
    if (wasBusy && !busy) Begin(c);
    wasBusy = busy;
    if (!begun && c.now >= nextCount && tab.load() == tPlace) {
        nextCount = c.now + 2.0;
        Begin(c);
    }
    Fly(c);
    Publish(c);
}

void Release(const Ctx&) {
    Finish(false);
    Unhold();
}

void Wire(core::Model&, std::mutex&) {}

ImU32 Col(int kind, float a) {
    switch (kind) {
    case 0:
        return Good(a);
    case 1:
        return Danger(a);
    case 3:
        return IM_COL32(255, 210, 80, (int)(255 * a));
    default:
        return Accent(a);
    }
}

bool Project(const float* m, Vec3 p, ImVec2 ds, ImVec2& out) {
    float x = m[0] * p.x + m[4] * p.y + m[8] * p.z + m[12];
    float y = m[1] * p.x + m[5] * p.y + m[9] * p.z + m[13];
    float w = m[3] * p.x + m[7] * p.y + m[11] * p.z + m[15];
    if (w < 0.05f) return false;
    out.x = (x / w * 0.5f + 0.5f) * ds.x;
    out.y = (1.0f - (y / w * 0.5f + 0.5f)) * ds.y;
    return std::isfinite(out.x) && std::isfinite(out.y);
}

void DrawBox(ImDrawList* dl, const float* m, ImVec2 ds, const Line& ln) {
    ImVec2 lo[4], hi[4];
    for (int i = 0; i < 4; ++i) {
        Vec3 top = ln.box.c[i];
        top.y += ln.box.h;
        if (!Project(m, ln.box.c[i], ds, lo[i]) || !Project(m, top, ds, hi[i])) return;
    }
    ImU32 edge = Col(ln.kind, 0.95f), fill = Col(ln.kind, ln.kind == 2 ? 0.12f : 0.22f);
    dl->AddQuadFilled(lo[0], lo[1], lo[2], lo[3], fill);
    float t = ln.kind == 2 ? 1.5f : 2.5f;
    for (int i = 0; i < 4; ++i) {
        int k = (i + 1) % 4;
        dl->AddLine(lo[i], lo[k], edge, t);
        dl->AddLine(hi[i], hi[k], edge, t);
        dl->AddLine(lo[i], hi[i], edge, t);
    }
}

void DrawRing(ImDrawList* dl, const float* m, ImVec2 ds, Vec3 c, float r) {
    const int n = 72;
    ImVec2 prev;
    bool have = false;
    for (int i = 0; i <= n; ++i) {
        float a = (float)i / n * 6.2831853f;
        Vec3 p{c.x + std::cos(a) * r, c.y + 0.05f, c.z + std::sin(a) * r};
        ImVec2 s;
        bool ok = Project(m, p, ds, s);
        if (ok && have) dl->AddLine(prev, s, Accent(0.9f), 2.5f);
        prev = s;
        have = ok;
    }
}

const char* kHelp[] = {"Left click: place", "Right mouse: look around", "W A S D: fly, Space / Ctrl: up and down", "Shift: faster",
                       "R: turn, X: remove the plan you point at", "Ctrl+Z: remove the last plan, Esc: close"};

float PlaceTab(ImDrawList* dl, ImVec2 o, float w, float h) {
    std::vector<kit::Part> list;
    std::vector<std::string> names;
    std::string st, picked;
    {
        std::lock_guard<std::mutex> g(lk);
        list = parts;
        names = planNames;
        st = status;
        picked = pickShown;
    }
    float y = o.y;
    if (!st.empty()) {
        Text(dl, T().medium, 12.5f, ImVec2(o.x, y), Danger(0.95f), st.c_str(), w);
        y += S(36);
    }
    Input("edsearch", &search, "Search items", ImVec2(o.x, y), w, ICON_SEARCH);
    y += S(44);
    std::vector<std::string> groups{"All"};
    for (const kit::Part& p : list)
        if (std::find(groups.begin(), groups.end(), p.group) == groups.end()) groups.push_back(p.group);
    if (catPick >= (int)groups.size()) catPick = 0;
    float cx = o.x;
    for (int i = 0; i < (int)groups.size(); ++i) {
        float cw = ChipWidth(groups[(size_t)i].c_str());
        if (cx + cw > o.x + w) {
            cx = o.x;
            y += S(34);
        }
        std::string id = "edcat" + std::to_string(i);
        if (Chip(id.c_str(), groups[(size_t)i].c_str(), ImVec2(cx, y), catPick == i)) catPick = i;
        cx += cw + S(6);
    }
    y += S(40);
    std::string want = search;
    for (char& ch : want) ch = (char)std::tolower((unsigned char)ch);
    float listH = std::max(S(120), (o.y + h) * 0.55f - y);
    ImGui::SetCursorScreenPos(ImVec2(o.x, y));
    ImGui::BeginChild("edparts", ImVec2(w, listH), false);
    float rh = S(34);
    std::string chosen;
    for (const kit::Part& p : list) {
        if (catPick > 0 && p.group != groups[(size_t)catPick]) continue;
        if (!want.empty()) {
            std::string n = p.name;
            for (char& ch : n) ch = (char)std::tolower((unsigned char)ch);
            if (n.find(want) == std::string::npos) continue;
        }
        ImVec2 pos = ImGui::GetCursorScreenPos();
        ImGui::PushID(p.id.c_str());
        bool hit = ImGui::InvisibleButton("part", ImVec2(w - S(8), rh));
        bool hv = ImGui::IsItemHovered();
        ImGui::PopID();
        ImDrawList* cl = ImGui::GetWindowDrawList();
        bool sel = p.id == picked;
        if (sel) cl->AddRectFilled(pos, ImVec2(pos.x + w - S(8), pos.y + rh), Accent(0.18f), S(6));
        else if (hv) cl->AddRectFilled(pos, ImVec2(pos.x + w - S(8), pos.y + rh), White(0.05f), S(6));
        TextFit(cl, T().medium, 12.5f, ImVec2(pos.x + S(10), pos.y + S(9)), w - S(110), White(p.locked ? 0.55f : 0.92f), p.name.c_str());
        char sz[32];
        if (p.hang) std::snprintf(sz, sizeof(sz), "on a rack");
        else std::snprintf(sz, sizeof(sz), "%dx%d", p.fx, p.fy);
        TextRight(cl, T().regular, 11.5f, ImVec2(pos.x + w - S(18), pos.y + S(10)), White(0.45f), sz);
        if (hv && p.locked) Tip("Not unlocked at your rank yet. It can still be built");
        if (hit) chosen = p.id;
    }
    ImGui::EndChild();
    if (!chosen.empty()) Push(cPick, chosen);
    y += listH + S(10);
    char buf[64];
    std::snprintf(buf, sizeof(buf), "PLANS (%d)", (int)names.size());
    Upper(dl, T().semibold, 11, ImVec2(o.x, y), White(0.45f), buf);
    y += S(22);
    float plansH = std::max(S(60), o.y + h - y - S(44) * 2 - S(8));
    ImGui::SetCursorScreenPos(ImVec2(o.x, y));
    ImGui::BeginChild("edplans", ImVec2(w, plansH), false);
    int drop = -1;
    for (size_t i = 0; i < names.size(); ++i) {
        ImVec2 pos = ImGui::GetCursorScreenPos();
        ImDrawList* cl = ImGui::GetWindowDrawList();
        TextFit(cl, T().regular, 12, ImVec2(pos.x + S(6), pos.y + S(6)), w - S(60), White(0.8f), names[i].c_str());
        std::string bid = "edx" + std::to_string(i);
        if (IconButton(bid.c_str(), ICON_X, ImVec2(pos.x + w - S(40), pos.y), S(26))) drop = (int)i;
        ImGui::SetCursorScreenPos(ImVec2(pos.x, pos.y + S(28)));
    }
    if (names.empty()) Text(ImGui::GetWindowDrawList(), T().regular, 12, ImGui::GetCursorScreenPos(), White(0.4f), "Pick an item and click the floor", w);
    ImGui::Dummy(ImVec2(1, 1));
    ImGui::EndChild();
    if (drop >= 0) Push(cRemove, {}, drop);
    y += plansH + S(8);
    Input("edname", &nameBox, "Name for this build", ImVec2(o.x, y), w, nullptr);
    y += S(44);
    float bw = (w - S(16)) / 3.0f;
    bool any = !names.empty();
    if (Button("edbuild", "Build", ImVec2(o.x, y), ImVec2(bw, S(36)), Btn::Primary, ICON_HAMMER, any)) {
        if (AskFirstOn()) {
            confirmWhat = 1;
        } else {
            std::string n = nameBox;
            Backup([n] { Push(cBuild, n); });
        }
    }
    if (Button("edsave", "Save", ImVec2(o.x + bw + S(8), y), ImVec2(bw, S(36)), Btn::Tint, ICON_SAVE)) Push(cSave, nameBox);
    if (Button("edclear", "Clear", ImVec2(o.x + (bw + S(8)) * 2, y), ImVec2(bw, S(36)), Btn::Ghost, ICON_TRASH_2, any)) Push(cClear);
    return y + S(36);
}

float SavedTab(ImDrawList* dl, ImVec2 o, float w, float h) {
    bool dirty;
    std::string here;
    {
        std::lock_guard<std::mutex> g(lk);
        dirty = listDirty;
        listDirty = false;
        here = code;
    }
    if (dirty) LoadList();
    float y = o.y;
    if (Button("edfolder", "Open builds folder", ImVec2(o.x, y), ImVec2(w, S(34)), Btn::Ghost, ICON_FOLDER_OPEN, !Folder().empty())) {
        std::error_code ec;
        fs::create_directories(BuildsDir(), ec);
        ShellExecuteW(nullptr, L"open", BuildsDir().c_str(), nullptr, nullptr, SW_SHOWNORMAL);
    }
    y += S(44);
    float actH = savedPick >= 0 ? S(132) : 0.0f;
    float listH = std::max(S(80), o.y + h - y - actH);
    ImGui::SetCursorScreenPos(ImVec2(o.x, y));
    ImGui::BeginChild("edsaved", ImVec2(w, listH), false);
    float rh = S(52);
    for (int i = 0; i < (int)savedList.size(); ++i) {
        const Saved& s = savedList[(size_t)i];
        ImVec2 pos = ImGui::GetCursorScreenPos();
        ImGui::PushID(i);
        bool hit = ImGui::InvisibleButton("sv", ImVec2(w - S(8), rh));
        bool hv = ImGui::IsItemHovered();
        ImGui::PopID();
        ImDrawList* cl = ImGui::GetWindowDrawList();
        if (i == savedPick) cl->AddRectFilled(pos, ImVec2(pos.x + w - S(8), pos.y + rh), Accent(0.18f), S(6));
        else if (hv) cl->AddRectFilled(pos, ImVec2(pos.x + w - S(8), pos.y + rh), White(0.05f), S(6));
        TextFit(cl, T().medium, 13, ImVec2(pos.x + S(10), pos.y + S(7)), w - S(30), White(0.95f), s.name.c_str());
        char buf[200];
        std::snprintf(buf, sizeof(buf), "%s  \xc2\xb7  %d items, %d workers, %d routes  \xc2\xb7  %s", s.where.empty() ? "?" : s.where.c_str(),
                      s.items, s.workers, s.routes, s.made.c_str());
        TextFit(cl, T().regular, 11.5f, ImVec2(pos.x + S(10), pos.y + S(28)), w - S(30), White(s.code == here ? 0.6f : 0.38f), buf);
        if (hit) {
            savedPick = i;
            renaming = false;
            confirmWhat = 0;
        }
    }
    if (savedList.empty())
        Text(ImGui::GetWindowDrawList(), T().regular, 12, ImGui::GetCursorScreenPos(), White(0.4f),
             "No saved builds yet. Save one in the Place or Save area tab", w);
    ImGui::Dummy(ImVec2(1, 1));
    ImGui::EndChild();
    y += listH + S(8);
    if (savedPick < 0 || savedPick >= (int)savedList.size()) return y;
    const Saved s = savedList[(size_t)savedPick];
    bool sameProp = !s.code.empty() && s.code == here;
    if (!sameProp)
        TextFit(dl, T().regular, 11.5f, ImVec2(o.x, y), w, White(0.5f), ("Builds only in " + (s.where.empty() ? std::string("its property") : s.where)).c_str());
    y += S(20);
    if (renaming) {
        Input("edrename", &renameBox, "New name", ImVec2(o.x, y), w - S(96), nullptr);
        if (Button("edrenok", "Rename", ImVec2(o.x + w - S(88), y), ImVec2(S(88), S(36)), Btn::Primary, nullptr, !renameBox.empty())) {
            Note(Rename(s, renameBox) ? "Renamed to " + renameBox : "Could not rename it");
            renaming = false;
            LoadList();
        }
        return y + S(44);
    }
    float bw = (w - S(16)) / 3.0f;
    if (Button("edrb", "Build", ImVec2(o.x, y), ImVec2(bw, S(36)), Btn::Primary, ICON_HAMMER, sameProp)) {
        if (AskFirstOn()) confirmWhat = 2;
        else {
            kit::Layout l;
            if (ReadLayout(s.file, l)) {
                Backup([l] {
                    Cmd c;
                    c.kind = cRebuild;
                    c.layout = l;
                    Push(std::move(c));
                });
            } else {
                Note("Could not read that build file");
            }
        }
    }
    if (Button("edrn", "Rename", ImVec2(o.x + bw + S(8), y), ImVec2(bw, S(36)), Btn::Tint, nullptr)) {
        renaming = true;
        renameBox = s.name;
    }
    if (Button("eddel", "Delete", ImVec2(o.x + (bw + S(8)) * 2, y), ImVec2(bw, S(36)), Btn::Danger, ICON_TRASH_2)) {
        if (AskFirstOn()) confirmWhat = 3;
        else {
            Note(Remove(s) ? "Deleted " + s.name : "Could not delete it");
            savedPick = -1;
            LoadList();
        }
    }
    return y + S(44);
}

float AreaTab(ImDrawList* dl, ImVec2 o, float w) {
    int a, b, d;
    {
        std::lock_guard<std::mutex> g(lk);
        a = inItems;
        b = inWorkers;
        d = inRoutes;
    }
    float y = o.y;
    Text(dl, T().regular, 12.5f, ImVec2(o.x, y), White(0.7f),
         "Saves the items, workers and routes around you as a build you can build again later. The ring on the floor shows the range.", w);
    y += S(58);
    Upper(dl, T().semibold, 11, ImVec2(o.x, y), White(0.45f), "RANGE");
    y += S(22);
    float r = rangeM.load();
    ImGui::SetCursorScreenPos(ImVec2(o.x, y));
    ImGui::SetNextItemWidth(w);
    if (ImGui::SliderFloat("##edrange", &r, 3.0f, 100.0f, "%.0f m")) rangeM = r;
    y += S(40);
    char buf[160];
    std::snprintf(buf, sizeof(buf), "In range: %d items, %d workers, %d routes", a, b, d);
    Text(dl, T().medium, 13, ImVec2(o.x, y), White(0.9f), buf);
    y += S(32);
    Input("edarea", &areaName, "Name for this area", ImVec2(o.x, y), w, nullptr);
    y += S(44);
    if (Button("edcap", "Save area", ImVec2(o.x, y), ImVec2(w, S(36)), Btn::Primary, ICON_SAVE, a > 0)) Push(cCapture, areaName);
    return y + S(36);
}

void Confirm(ImDrawList* dl, ImVec2 o, float w) {
    if (!confirmWhat) return;
    const char* title = confirmWhat == 1 ? "Build these plans?" : confirmWhat == 2 ? "Build this saved build?" : "Delete this saved build?";
    const char* body = confirmWhat == 3 ? "The file is removed. What is built in the game stays."
                                         : "It changes your save. Undo last build can take it back. Your saves are backed up first.";
    float h = S(124);
    dl->AddRectFilled(o, ImVec2(o.x + w, o.y + h), Bg(0.98f), S(10));
    dl->AddRect(o, ImVec2(o.x + w, o.y + h), Accent(0.6f), S(10));
    Text(dl, T().semibold, 14, ImVec2(o.x + S(14), o.y + S(12)), White(0.95f), title);
    Text(dl, T().regular, 12, ImVec2(o.x + S(14), o.y + S(36)), White(0.65f), body, w - S(28));
    float bw = (w - S(36)) * 0.5f;
    const char* yes = confirmWhat == 3 ? "Delete" : "Build";
    if (Button("edyes", yes, ImVec2(o.x + S(14), o.y + h - S(46)), ImVec2(bw, S(34)), confirmWhat == 3 ? Btn::Danger : Btn::Primary)) {
        int what = confirmWhat;
        confirmWhat = 0;
        if (what == 1) {
            std::string n = nameBox;
            Backup([n] { Push(cBuild, n); });
        } else if (savedPick >= 0 && savedPick < (int)savedList.size()) {
            const Saved s = savedList[(size_t)savedPick];
            if (what == 2) {
                kit::Layout l;
                if (ReadLayout(s.file, l))
                    Backup([l] {
                        Cmd c;
                        c.kind = cRebuild;
                        c.layout = l;
                        Push(std::move(c));
                    });
                else Note("Could not read that build file");
            } else {
                Note(Remove(s) ? "Deleted " + s.name : "Could not delete it");
                savedPick = -1;
                LoadList();
            }
        }
    }
    if (Button("edno", "Cancel", ImVec2(o.x + S(22) + bw, o.y + h - S(46)), ImVec2(bw, S(34)), Btn::Ghost)) confirmWhat = 0;
}

}

std::vector<SavedBuild> SavedBuilds() {
    std::vector<SavedBuild> out;
    for (const Saved& s : ScanList()) {
        SavedBuild b;
        b.key = Narrow(fs::path(s.file).filename().wstring());
        b.name = s.name;
        b.where = s.where;
        b.made = s.made;
        b.items = s.items;
        b.workers = s.workers;
        out.push_back(std::move(b));
    }
    return out;
}

void BuildSaved(const std::string& key, const std::string& name) {
    if (!InWorldNow()) {
        Note("Load a save first");
        return;
    }
    kit::Layout l;
    bool plain = !key.empty() && key != "." && key != ".." && key.find_first_of("/\\:") == std::string::npos;
    if (!plain || Folder().empty() || !ReadLayout(BuildsDir() / Wide(key), l)) {
        Note("Could not read that build file");
        return;
    }
    auto inside = std::make_shared<bool>(true);
    auto queued = std::make_shared<bool>(false);
    auto run = [l, inside, queued] {
        bool late = !*inside;
        *queued = Queue("base_setup", [l](const Ctx& c) {
            std::string why = kit::Build(l, c);
            if (!why.empty()) Note(why);
        });
        if (!*queued && late) Note("Too much at once, try again in a moment");
    };
    std::string where = l.where.empty() ? std::string("its property") : l.where;
    std::string body = GuestNow() ? "Builds " + name + " in your friend's property. It stays in your friend's save. Undo last build can take it back."
                                  : "Builds " + name + " in " + where + ". Stand in that property first. It changes your save. Your saves are backed up first.";
    Asked how = AskSaved("Build " + name + "?", body, "Build", run);
    *inside = false;
    if (how == Asked::Later) Note("The build starts after the save backup");
    else if (how == Asked::Failed) Note("Backup failed, nothing was changed");
    else if (how == Asked::Done && !*queued) Note("Too much at once, try again in a moment");
}

const Group& EditorGroup() {
    static Group g{"Editor", &Resolve, &Supported, &Tick, &Action, &Release, &Wire, nullptr};
    return g;
}

}

namespace editor {

using namespace schedule1;

bool Active() { return active.load(); }

void Close() {
    if (active.load()) Push(cClose);
}

bool TakeHideMenu() { return hideMenu.exchange(false); }

bool TakeShowMenu() { return showMenu.exchange(false); }

void Draw() {
    if (!active.load()) return;
    ImGuiIO& io = ImGui::GetIO();
    dispW = io.DisplaySize.x;
    dispH = io.DisplaySize.y;
    mouseX = io.MousePos.x;
    mouseY = io.MousePos.y;
    ImVec2 ds = io.DisplaySize;
    {
        float m[16];
        bool ok;
        std::vector<Line> ls;
        bool rg;
        Vec3 at;
        {
            std::lock_guard<std::mutex> g(lk);
            ok = vpOk;
            std::memcpy(m, vp, sizeof(m));
            ls = lines;
            rg = ring;
            at = ringAt;
        }
        if (ok) {
            ImDrawList* bg = ImGui::GetBackgroundDrawList();
            for (const Line& ln : ls) DrawBox(bg, m, ds, ln);
            if (rg) DrawRing(bg, m, ds, at, std::clamp(rangeM.load(), 3.0f, 100.0f));
        }
    }
    float pw = std::min(S(400), ds.x * 0.4f), margin = S(16);
    ImVec2 wp(ds.x - pw - margin, margin), wsz(pw, ds.y - margin * 2);
    ImGui::SetNextWindowPos(wp);
    ImGui::SetNextWindowSize(wsz);
    ImGuiWindowFlags fl = ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoScrollbar |
                          ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoBackground;
    ImGui::Begin("##s1editor", nullptr, fl);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->AddRectFilled(wp, ImVec2(wp.x + wsz.x, wp.y + wsz.y), Bg(0.94f), S(14));
    dl->AddRect(wp, ImVec2(wp.x + wsz.x, wp.y + wsz.y), White(0.08f), S(14));
    float pad = S(18), w = pw - pad * 2;
    ImVec2 o(wp.x + pad, wp.y + pad);
    std::string wh;
    {
        std::lock_guard<std::mutex> g(lk);
        wh = where;
    }
    Text(dl, T().semibold, 17, o, White(0.97f), "Build editor");
    if (!wh.empty()) TextFit(dl, T().regular, 12, ImVec2(o.x, o.y + S(24)), w - S(40), White(0.5f), wh.c_str());
    if (IconButton("edclose", ICON_X, ImVec2(o.x + w - S(30), o.y), S(30))) Close();
    o.y += S(50);
    static const char* segs[] = {"Place", "Saved", "Save area"};
    int t = tab.load();
    if (Segmented("edtabs", segs, 3, &t, o, w)) {
        tab = t;
        confirmWhat = 0;
        renaming = false;
        if (t == tSaved) {
            std::lock_guard<std::mutex> g(lk);
            listDirty = true;
        }
    }
    o.y += S(52);
    float helpH = t == tPlace ? S(18) * (float)(sizeof(kHelp) / sizeof(kHelp[0])) + S(8) : 0.0f;
    float h = wp.y + wsz.y - pad - o.y - helpH;
    if (confirmWhat) Confirm(dl, o, w);
    else if (t == tPlace) PlaceTab(dl, o, w, h);
    else if (t == tSaved) SavedTab(dl, o, w, h);
    else AreaTab(dl, o, w);
    if (t == tPlace && !confirmWhat) {
        float hy = wp.y + wsz.y - pad - helpH + S(8);
        for (const char* line : kHelp) {
            Text(dl, T().regular, 11.5f, ImVec2(o.x, hy), White(0.42f), line);
            hy += S(18);
        }
    }
    ImGui::End();
    overPanel = io.WantCaptureMouse || ImGui::IsMouseHoveringRect(wp, ImVec2(wp.x + wsz.x, wp.y + wsz.y), false);
    bool text = io.WantTextInput;
    typing = text;
    if (!text && !confirmWhat) {
        if (ImGui::IsKeyPressed(ImGuiKey_Escape, false)) Close();
        if (t == tPlace) {
            if (ImGui::IsKeyPressed(ImGuiKey_R, false)) Push(cRotate);
            if (ImGui::IsKeyPressed(ImGuiKey_X, false) || ImGui::IsKeyPressed(ImGuiKey_Delete, false)) Push(cErase);
            if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_Z, false)) Push(cUndo);
            if (ImGui::IsMouseClicked(0) && !overPanel.load()) Push(cPlace);
        }
    }
}

}
