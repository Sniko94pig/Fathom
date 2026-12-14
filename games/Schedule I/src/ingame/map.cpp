#include "ingame/cheats.h"
#include "ingame/log.h"
#include "ingame/overlay.h"
#include "ui/icons.h"
#include <windows.h>
#include <algorithm>
#include <cctype>
#include <cmath>
#include <complex>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

namespace schedule1 {

namespace {

using il2::Class;
using il2::Method;
using il2::Object;
using un::Fld;
using un::Vec2;
using un::Vec3;

const char* kAsm = "Assembly-CSharp";
const char* kCore = "UnityEngine.CoreModule";
const int kMaxSide = 2048;

struct URect {
    float x = 0, y = 0, w = 0, h = 0;
};
static_assert(sizeof(URect) == 16, "Rect is 16 bytes");

struct Refs {
    Class *app = nullptr, *mpu = nullptr, *property = nullptr, *building = nullptr, *door = nullptr, *image = nullptr, *sprite = nullptr,
          *texture = nullptr, *rectTransform = nullptr, *renderTexture = nullptr, *graphics = nullptr, *texture2d = nullptr,
          *imageConversion = nullptr, *application = nullptr, *deadDrop = nullptr, *atm = nullptr, *payPhone = nullptr, *supplierSpot = nullptr;
    Fld appContent, appBg, appSprite, props, propName, propSpawn, propOwned, bName, bDoors, dAccess, dUsable, ddList, ddName, ssList, ssName;
    Method *mapPos = nullptr, *imgSprite = nullptr, *spriteTex = nullptr, *spriteRect = nullptr, *texW = nullptr, *texH = nullptr,
           *rtRect = nullptr, *trPoint = nullptr, *trInverse = nullptr, *rtGet = nullptr, *rtRelease = nullptr, *rtActiveGet = nullptr,
           *rtActiveSet = nullptr, *blit = nullptr, *tex2dCtor = nullptr, *readPixels = nullptr, *encodePng = nullptr, *version = nullptr,
           *spritePacked = nullptr;
} R;

bool canPlaces = false, canBuildings = false, canPicture = false;

struct Place {
    core::Location loc;
    core::MarkerType type = core::MarkerType::Place;
    const char* key = "building";
};

struct Info {
    std::string game;
    int w = 0, h = 0;
    float p[2][4] = {{0, 0, 0, 0}, {0, 0, 0, 0}};
};

core::Model* mdl = nullptr;
std::mutex* mlock = nullptr;
std::vector<Place> places;
std::vector<core::Marker> pendMarkers;
bool pubPlaces = false, pubMarkers = false, pubUndo = false, pubCalib = false, undoState = false, shownAny = false;
double nextPlaces = 0, nextMarkers = 0;
Info calib;

enum class Pic { Wait, Try, Done };
Pic pic = Pic::Wait;
double picStart = 0, picNext = 0;
int picTries = 0;

bool Inst(const Fld& f) { return f && !f.isStatic; }

bool Finite(Vec3 v) { return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z); }

std::string StrOf(Object* s) { return s ? il2::Str(s) : std::string(); }

std::string Lower(std::string s) {
    for (char& ch : s) ch = (char)std::tolower((unsigned char)ch);
    return s;
}

bool WriteBytes(const std::wstring& path, const void* data, size_t n) {
    std::wstring tmp = path + L".tmp";
    HANDLE h = CreateFileW(tmp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    DWORD written = 0;
    BOOL ok = WriteFile(h, data, (DWORD)n, &written, nullptr);
    CloseHandle(h);
    if (!ok || written != (DWORD)n || !MoveFileExW(tmp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING)) {
        DeleteFileW(tmp.c_str());
        return false;
    }
    return true;
}

bool Exists(const std::wstring& path) { return GetFileAttributesW(path.c_str()) != INVALID_FILE_ATTRIBUTES; }

std::string InfoText(const Info& i) {
    char buf[512];
    std::snprintf(buf, sizeof(buf), "game %s\nsize %d %d\npoint %.3f %.3f %.3f %.3f\npoint %.3f %.3f %.3f %.3f\n", i.game.c_str(), i.w, i.h,
                  i.p[0][0], i.p[0][1], i.p[0][2], i.p[0][3], i.p[1][0], i.p[1][1], i.p[1][2], i.p[1][3]);
    return buf;
}

bool ReadInfo(Info& out) {
    if (Folder().empty()) return false;
    std::wstring path = Folder() + L"\\map.txt";
    HANDLE h = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    char buf[1024];
    DWORD n = 0;
    BOOL ok = ReadFile(h, buf, sizeof(buf) - 1, &n, nullptr);
    CloseHandle(h);
    if (!ok) return false;
    buf[n] = 0;
    Info i;
    int pts = 0;
    char* save = nullptr;
    for (char* line = strtok_s(buf, "\r\n", &save); line; line = strtok_s(nullptr, "\r\n", &save)) {
        if (std::strncmp(line, "game ", 5) == 0) i.game = line + 5;
        else if (std::strncmp(line, "size ", 5) == 0) sscanf_s(line + 5, "%d %d", &i.w, &i.h);
        else if (pts < 2 && std::strncmp(line, "point ", 6) == 0 &&
                 sscanf_s(line + 6, "%f %f %f %f", &i.p[pts][0], &i.p[pts][1], &i.p[pts][2], &i.p[pts][3]) == 4)
            ++pts;
    }
    if (pts < 2 || i.w <= 0 || i.h <= 0) return false;
    for (auto& p : i.p)
        for (float v : p)
            if (!std::isfinite(v)) return false;
    out = i;
    return true;
}

bool SameInfo(const Info& a, const Info& b) {
    if (a.game != b.game || a.w != b.w || a.h != b.h) return false;
    for (int k = 0; k < 2; ++k)
        for (int j = 0; j < 4; ++j)
            if (std::fabs(a.p[k][j] - b.p[k][j]) > 0.5f) return false;
    return true;
}

void SetCalib(const Info& i) {
    calib = i;
    pubCalib = true;
}

void CopyCalib(core::Model& m, const Info& i) {
    m.calibPoints = 2;
    for (int k = 0; k < 2; ++k) {
        m.calibU[k] = i.p[k][0];
        m.calibV[k] = i.p[k][1];
        m.calibX[k] = i.p[k][2];
        m.calibY[k] = i.p[k][3];
    }
}

void Publish() {
    if (!mdl || !mlock) return;
    if (!pubPlaces && !pubMarkers && !pubUndo && !pubCalib) return;
    std::unique_lock<std::mutex> g(*mlock, std::try_to_lock);
    if (!g.owns_lock()) return;
    if (pubUndo) mdl->canUndoTeleport = undoState;
    if (pubPlaces) {
        std::vector<core::Location> list;
        list.reserve(places.size());
        for (const Place& p : places) list.push_back(p.loc);
        mdl->places.swap(list);
    }
    if (pubMarkers) mdl->markers.swap(pendMarkers);
    if (pubCalib) CopyCalib(*mdl, calib);
    pendMarkers.clear();
    pubUndo = pubPlaces = pubMarkers = pubCalib = false;
}

core::Location Loc(const std::string& name, Vec3 p, const char* icon) {
    core::Location l;
    l.name = name;
    l.x = p.x;
    l.y = -p.z;
    l.z = p.y;
    l.icon = icon;
    return l;
}

const char* BuildingIcon(const std::string& name) {
    std::string n = Lower(name);
    if (n.find("police") != std::string::npos) return PIC_POLICE;
    if (n.find("hospital") != std::string::npos || n.find("medical") != std::string::npos || n.find("clinic") != std::string::npos)
        return PIC_HOSPITAL;
    return PIC_SHOP;
}

Object* DoorSpot(Object* building) {
    Object* arr = un::Ref(building, R.bDoors);
    size_t n = std::min<size_t>(il2::Length(arr), 32);
    Object* fallback = nullptr;
    for (size_t i = 0; i < n; ++i) {
        Object* d = il2::At(arr, i);
        if (!un::Alive(d)) continue;
        Object* ap = un::Ref(d, R.dAccess);
        if (!un::Alive(ap)) continue;
        if (!Inst(R.dUsable) || un::Val<bool>(d, R.dUsable, true)) return ap;
        if (!fallback) fallback = ap;
    }
    return fallback;
}

std::string GameVersion();

void SavePlacesFile() {
    if (Folder().empty()) return;
    std::string text = "game " + GameVersion() + "\n";
    char buf[384];
    for (const Place& p : places) {
        std::string name = p.loc.name;
        for (char& ch : name)
            if (ch == '\r' || ch == '\n') ch = ' ';
        const char* kind = p.type == core::MarkerType::Base ? "yours" : p.type == core::MarkerType::Beacon ? "forsale" : p.key;
        std::snprintf(buf, sizeof(buf), "place %s %.2f %.2f %.2f %s\n", kind, p.loc.x, p.loc.y, p.loc.z, name.c_str());
        text += buf;
    }
    if (!WriteBytes(Folder() + L"\\places.txt", text.data(), text.size())) LOG("map: could not save places.txt");
}

bool SamePlaces(const std::vector<Place>& a, const std::vector<Place>& b) {
    if (a.size() != b.size()) return false;
    for (size_t i = 0; i < a.size(); ++i) {
        const core::Location &x = a[i].loc, &y = b[i].loc;
        if (a[i].type != b[i].type || std::strcmp(a[i].key, b[i].key) != 0 || x.name != y.name || std::fabs(x.x - y.x) > 0.25f || std::fabs(x.y - y.y) > 0.25f ||
            std::fabs(x.z - y.z) > 0.25f)
            return false;
    }
    return true;
}

void BuildPlaces() {
    struct Taken {
        std::string key;
        float x = 0, y = 0;
    };
    std::vector<Place> owned, sale, other;
    std::vector<Taken> taken;
    std::unordered_map<std::string, int> count;
    if (canPlaces) {
        for (Object* p : il2::ListItems(un::Static(R.props))) {
            if (!un::Alive(p)) continue;
            std::string name = StrOf(un::Ref(p, R.propName));
            Object* sp = un::Ref(p, R.propSpawn);
            if (name.empty() || !un::Alive(sp)) continue;
            Vec3 pos = un::Position(sp);
            std::string key = Lower(name);
            if (!Finite(pos) || ++count[key] > 1) continue;
            bool mine = Inst(R.propOwned) && un::Val<bool>(p, R.propOwned, false);
            Place pl;
            pl.type = mine ? core::MarkerType::Base : core::MarkerType::Beacon;
            pl.loc = Loc(name, pos, mine ? PIC_HOUSE : PIC_TAG);
            taken.push_back({key, pl.loc.x, pl.loc.y});
            (mine ? owned : sale).push_back(pl);
        }
    }
    if (canBuildings) {
        std::vector<Place> found;
        for (Object* b : un::FindAll(R.building, false)) {
            if (!un::Alive(b)) continue;
            std::string name = StrOf(un::Ref(b, R.bName));
            while (!name.empty() && std::isspace((unsigned char)name.back())) name.pop_back();
            if (name.empty()) continue;
            Object* ap = DoorSpot(b);
            if (!ap) continue;
            Vec3 pos = un::Position(ap);
            if (!Finite(pos)) continue;
            Place pl;
            pl.type = core::MarkerType::Place;
            pl.loc = Loc(name, pos, BuildingIcon(name));
            found.push_back(pl);
        }
        std::sort(found.begin(), found.end(), [](const Place& a, const Place& b) {
            if (a.loc.name != b.loc.name) return a.loc.name < b.loc.name;
            if (a.loc.x != b.loc.x) return a.loc.x < b.loc.x;
            return a.loc.y < b.loc.y;
        });
        for (Place& pl : found) {
            std::string key = Lower(pl.loc.name);
            bool dup = false;
            for (const Taken& t : taken)
                if (t.key == key && std::hypot(t.x - pl.loc.x, t.y - pl.loc.y) < 30.0f) {
                    dup = true;
                    break;
                }
            if (dup) continue;
            int k = ++count[key];
            taken.push_back({key, pl.loc.x, pl.loc.y});
            if (k > 1) pl.loc.name += " " + std::to_string(k);
            other.push_back(pl);
        }
    }
    std::vector<Place> extra;
    auto add = [&](const std::string& name, Object* o, const char* key, const char* icon) {
        if (!un::Alive(o)) return;
        Vec3 pos = un::Position(o);
        if (!Finite(pos) || (std::fabs(pos.x) < 0.01f && std::fabs(pos.z) < 0.01f)) return;
        for (const Place& e : extra)
            if (std::strcmp(e.key, key) == 0 && std::hypot(e.loc.x - pos.x, e.loc.y + pos.z) < 2.0f) return;
        Place pl;
        pl.type = core::MarkerType::Place;
        pl.key = key;
        pl.loc = Loc(name, pos, icon);
        extra.push_back(pl);
    };
    auto nameOr = [](Object* o, const Fld& f, const char* fallback) {
        std::string n = Inst(f) ? StrOf(un::Ref(o, f)) : std::string();
        while (!n.empty() && std::isspace((unsigned char)n.back())) n.pop_back();
        return n.empty() ? std::string(fallback) : n;
    };
    if (R.deadDrop && R.ddList && R.ddList.isStatic)
        for (Object* d : il2::ListItems(un::Static(R.ddList)))
            if (un::Alive(d)) add("Dead drop: " + nameOr(d, R.ddName, "dead drop"), d, "deaddrop", PIC_CRATE);
    if (R.supplierSpot && R.ssList && R.ssList.isStatic)
        for (Object* l : il2::ListItems(un::Static(R.ssList)))
            if (un::Alive(l)) add("Supplier meetup: " + nameOr(l, R.ssName, "meeting spot"), l, "supplier", PIC_PERSON);
    if (R.atm)
        for (Object* a : un::FindAll(R.atm, false)) add("ATM", a, "atm", PIC_TERMINAL);
    if (R.payPhone)
        for (Object* p : un::FindAll(R.payPhone, false)) add("Pay phone", p, "payphone", PIC_SIGNAL);
    auto byName = [](const Place& a, const Place& b) { return a.loc.name < b.loc.name; };
    std::sort(owned.begin(), owned.end(), byName);
    std::sort(sale.begin(), sale.end(), byName);
    std::stable_sort(extra.begin(), extra.end(), [](const Place& a, const Place& b) {
        int c = std::strcmp(a.key, b.key);
        if (c != 0) return c < 0;
        if (a.loc.name != b.loc.name) return a.loc.name < b.loc.name;
        if (a.loc.x != b.loc.x) return a.loc.x < b.loc.x;
        return a.loc.y < b.loc.y;
    });
    std::unordered_map<std::string, int> extraCount, extraSeen;
    for (const Place& pl : extra) ++extraCount[pl.loc.name];
    for (Place& pl : extra)
        if (extraCount[pl.loc.name] > 1) pl.loc.name += " " + std::to_string(++extraSeen[pl.loc.name]);
    std::vector<Place> out;
    out.reserve(owned.size() + sale.size() + other.size() + extra.size());
    out.insert(out.end(), owned.begin(), owned.end());
    out.insert(out.end(), sale.begin(), sale.end());
    out.insert(out.end(), other.begin(), other.end());
    out.insert(out.end(), extra.begin(), extra.end());
    shownAny = true;
    if (SamePlaces(out, places)) return;
    places = std::move(out);
    pubPlaces = true;
    LOG("map places: %d", (int)places.size());
    SavePlacesFile();
}

void BuildMarkers(const Ctx& c) {
    std::vector<core::Marker> mk;
    if (c.player) {
        Vec3 p = un::Position(c.player);
        Object* cam = un::MainCamera();
        Vec3 f = cam ? un::Forward(cam) : un::Forward(c.player);
        float yaw = std::fabs(f.x) + std::fabs(f.z) > 1e-4f ? std::atan2(-f.z, f.x) : 0.0f;
        if (Finite(p)) mk.push_back({core::MarkerType::Player, "You", p.x, -p.z, p.y, yaw, nullptr});
    }
    CarMarkers(mk);
    for (const Place& pl : places) mk.push_back({pl.type, pl.loc.name, pl.loc.x, pl.loc.y, pl.loc.z, 0.0f, pl.loc.icon});
    pendMarkers = std::move(mk);
    pubMarkers = true;
    shownAny = true;
}

bool GetRect(Method* m, Object* o, URect& out) {
    if (!m || !o) return false;
    bool ok = false;
    Object* r = un::Call(m, o, {}, &ok);
    if (!ok || !r) return false;
    out = il2::Result<URect>(r, URect{});
    return std::isfinite(out.x) && std::isfinite(out.y) && out.w > 1.0f && out.h > 1.0f && out.w < 1e6f && out.h < 1e6f;
}

bool V3(Method* m, Object* self, Vec3 in, Vec3& out) {
    if (!m || !self) return false;
    bool ok = false;
    Object* r = un::Call(m, self, {&in}, &ok);
    if (!ok || !r) return false;
    out = il2::Result<Vec3>(r, Vec3{});
    return Finite(out);
}

bool MapPos(Object* mpu, Vec3 w, Vec2& out) {
    bool ok = false;
    Object* r = un::Call(R.mapPos, mpu, {&w}, &ok);
    if (!ok || !r) return false;
    out = il2::Result<Vec2>(r, Vec2{});
    return std::isfinite(out.x) && std::isfinite(out.y);
}

struct View {
    Object* content = nullptr;
    Object* bg = nullptr;
    bool same = false;
    URect cr, br;
};

bool Pixel(const View& v, Vec2 m, int pw, int ph, float& u, float& w) {
    Vec3 local{v.cr.x + v.cr.w * 0.5f + m.x, v.cr.y + v.cr.h * 0.5f + m.y, 0.0f};
    float nx = (local.x - v.cr.x) / v.cr.w, ny = (local.y - v.cr.y) / v.cr.h;
    Vec3 world, bl;
    if (!v.same && V3(R.trPoint, v.content, local, world) && V3(R.trInverse, v.bg, world, bl)) {
        float bx = (bl.x - v.br.x) / v.br.w, by = (bl.y - v.br.y) / v.br.h;
        if (std::isfinite(bx) && std::isfinite(by)) {
            nx = bx;
            ny = by;
        }
    }
    u = nx * (float)pw;
    w = (1.0f - ny) * (float)ph;
    return std::isfinite(u) && std::isfinite(w);
}

bool SameNative(Object* a, Object* b) {
    if (!un::Alive(a) || !un::Alive(b)) return false;
    return il2::Get<void*>(a, un::E.cachedPtr.off) == il2::Get<void*>(b, un::E.cachedPtr.off);
}

std::vector<uint8_t> GrabPng(Object* tex, float u0, float v0, float uw, float vh, int pw, int ph) {
    std::vector<uint8_t> out;
    int depth = 0;
    Object* rt = un::Call(R.rtGet, nullptr, {&pw, &ph, &depth});
    if (!un::Alive(rt)) return out;
    Object* prev = un::Call(R.rtActiveGet, nullptr);
    Vec2 scale{uw, vh}, offset{u0, v0};
    bool blitted = false;
    un::Call(R.blit, nullptr, {tex, rt, &scale, &offset}, &blitted);
    un::Call(R.rtActiveSet, nullptr, {rt});
    bool active = SameNative(un::Call(R.rtActiveGet, nullptr), rt);
    Object* t2 = nullptr;
    bool made = false;
    if (blitted && active) {
        t2 = il2::New(R.texture2d);
        if (t2) un::Call(R.tex2dCtor, t2, {&pw, &ph}, &made);
    }
    if (made) {
        float rect[4] = {0.0f, 0.0f, (float)pw, (float)ph};
        int zero = 0;
        bool read = false;
        un::Call(R.readPixels, t2, {rect, &zero, &zero}, &read);
        Object* png = read ? un::Call(R.encodePng, nullptr, {t2}) : nullptr;
        size_t n = il2::Length(png);
        if (n >= 1000) {
            const uint8_t* d = (const uint8_t*)il2::Data(png);
            out.assign(d, d + n);
        }
    }
    un::Call(R.rtActiveSet, nullptr, {un::Alive(prev) ? prev : nullptr});
    un::Call(R.rtRelease, nullptr, {rt});
    if (made) un::Destroy(t2);
    return out;
}

std::string GameVersion() {
    Object* s = R.version ? un::Call(R.version, nullptr) : nullptr;
    std::string v = StrOf(s);
    for (char& ch : v)
        if (std::isspace((unsigned char)ch)) ch = '_';
    return v.empty() ? "unknown" : v;
}

bool ExportPicture() {
    Object* app = Singleton(R.app);
    Object* mpu = Singleton(R.mpu);
    if (!app || !mpu) return false;
    Object* bgImg = un::Ref(app, R.appBg);
    Object* content = un::Ref(app, R.appContent);
    if (!un::Alive(bgImg) || !un::Alive(content)) return false;
    Object* sprite = R.imgSprite ? un::Call(R.imgSprite, bgImg) : nullptr;
    if (!un::Alive(sprite)) sprite = un::Ref(app, R.appSprite);
    if (!un::Alive(sprite)) return false;
    if (R.spritePacked && un::CallBool(R.spritePacked, sprite)) {
        LOG("map: the phone map picture is packed, it can't be saved");
        pic = Pic::Done;
        return false;
    }
    Object* tex = un::Call(R.spriteTex, sprite);
    if (!un::Alive(tex)) return false;
    int tw = un::CallInt(R.texW, tex, {}, 0), th = un::CallInt(R.texH, tex, {}, 0);
    URect sr;
    if (tw < 64 || th < 64 || !GetRect(R.spriteRect, sprite, sr)) return false;
    View v;
    v.content = content;
    v.bg = un::TransformOf(bgImg);
    if (!v.bg || !GetRect(R.rtRect, content, v.cr) || !GetRect(R.rtRect, v.bg, v.br)) return false;
    v.same = SameNative(v.bg, content);
    int pw = (int)std::lround(std::clamp(sr.w, 256.0f, (float)kMaxSide));
    int ph = (int)std::lround((float)pw * sr.h / sr.w);
    if (ph > kMaxSide) {
        pw = (int)std::lround((float)pw * (float)kMaxSide / (float)ph);
        ph = kMaxSide;
    }
    if (pw < 64 || ph < 64) return false;
    Vec3 wa{0.0f, 0.0f, 0.0f}, wb{200.0f, 0.0f, 200.0f}, wc{200.0f, 0.0f, 0.0f};
    Vec2 ma, mb, mc;
    if (!MapPos(mpu, wa, ma) || !MapPos(mpu, wb, mb) || !MapPos(mpu, wc, mc)) return false;
    float ua = 0, va = 0, ub = 0, vb = 0, uc = 0, vc = 0;
    if (!Pixel(v, ma, pw, ph, ua, va) || !Pixel(v, mb, pw, ph, ub, vb) || !Pixel(v, mc, pw, ph, uc, vc)) return false;
    using cf = std::complex<float>;
    cf za(ua, va), zb(ub, vb), zc(uc, vc);
    if (!(std::abs(zb - za) > 4.0f)) {
        LOG("map: the phone map scale looks wrong");
        return false;
    }
    cf a = (cf(wb.x, -wb.z) - cf(wa.x, -wa.z)) / (zb - za);
    cf b = cf(wa.x, -wa.z) - a * za;
    cf pred = (cf(wc.x, -wc.z) - b) / a;
    if (std::abs(pred - zc) > 0.02f * std::abs(zb - za)) LOG("map: the picture is stretched, places may be a little off");
    Info now;
    now.game = GameVersion();
    now.w = pw;
    now.h = ph;
    float pts[2][4] = {{ua, va, wa.x, -wa.z}, {ub, vb, wb.x, -wb.z}};
    std::memcpy(now.p, pts, sizeof(pts));
    std::wstring png = Folder() + L"\\map.png", txt = Folder() + L"\\map.txt";
    Info old;
    if (!(ReadInfo(old) && SameInfo(old, now) && Exists(png))) {
        std::vector<uint8_t> bytes = GrabPng(tex, sr.x / (float)tw, sr.y / (float)th, sr.w / (float)tw, sr.h / (float)th, pw, ph);
        if (bytes.empty()) return false;
        if (!WriteBytes(png, bytes.data(), bytes.size())) {
            LOG("map: could not save map.png");
            return false;
        }
        std::string text = InfoText(now);
        if (!WriteBytes(txt, text.data(), text.size())) LOG("map: could not save map.txt");
        overlay::ReloadMap();
        LOG("map picture saved from the phone map (%dx%d)", pw, ph);
    }
    SetCalib(now);
    return true;
}

void StepPicture(double now) {
    if (pic == Pic::Done) return;
    if (!canPicture || Folder().empty()) {
        pic = Pic::Done;
        return;
    }
    if (pic == Pic::Wait) {
        if (picStart <= 0) picStart = now;
        if (now - picStart < 5.0) return;
        pic = Pic::Try;
        picTries = 0;
        picNext = 0;
    }
    if (now < picNext) return;
    picNext = now + 2.0;
    if (ExportPicture()) {
        pic = Pic::Done;
        return;
    }
    if (++picTries >= 10) {
        pic = Pic::Done;
        LOG("map: the map picture could not be saved");
    }
}

bool Resolve(std::string&) {
    R.app = un::C(kAsm, "ScheduleOne.UI.Phone.Map", "MapApp");
    R.mpu = un::C(kAsm, "ScheduleOne.Map", "MapPositionUtility");
    R.property = un::C(kAsm, "ScheduleOne.Property", "Property");
    R.building = un::C(kAsm, "ScheduleOne.Map", "NPCEnterableBuilding");
    R.door = un::C(kAsm, "ScheduleOne.Doors", "StaticDoor");
    R.image = un::C("UnityEngine.UI", "UnityEngine.UI", "Image");
    R.sprite = un::C(kCore, "UnityEngine", "Sprite");
    R.texture = un::C(kCore, "UnityEngine", "Texture");
    R.rectTransform = un::C(kCore, "UnityEngine", "RectTransform");
    R.renderTexture = un::C(kCore, "UnityEngine", "RenderTexture");
    R.graphics = un::C(kCore, "UnityEngine", "Graphics");
    R.texture2d = un::C(kCore, "UnityEngine", "Texture2D");
    R.imageConversion = un::C("UnityEngine.ImageConversionModule", "UnityEngine", "ImageConversion");
    R.application = un::C(kCore, "UnityEngine", "Application");
    R.deadDrop = un::C(kAsm, "ScheduleOne.Economy", "DeadDrop");
    R.atm = un::C(kAsm, "ScheduleOne.Money", "ATM");
    R.payPhone = un::C(kAsm, "ScheduleOne.Calling", "PayPhone");
    R.supplierSpot = un::C(kAsm, "ScheduleOne.Economy", "SupplierLocation");

    R.appContent = un::F(R.app, "ContentRect");
    R.appBg = un::F(R.app, "BackgroundImage");
    R.appSprite = un::F(R.app, "MainMapSprite");
    R.props = un::F(R.property, "Properties");
    R.propName = un::F(R.property, "propertyName");
    R.propSpawn = un::F(R.property, "SpawnPoint");
    R.propOwned = un::F(R.property, "<IsOwned>k__BackingField");
    R.bName = un::F(R.building, "BuildingName");
    R.bDoors = un::F(R.building, "Doors");
    R.dAccess = un::F(R.door, "AccessPoint");
    R.dUsable = un::F(R.door, "Usable");
    R.ddList = un::F(R.deadDrop, "DeadDrops");
    R.ddName = un::F(R.deadDrop, "DeadDropName");
    R.ssList = un::F(R.supplierSpot, "AllLocations");
    R.ssName = un::F(R.supplierSpot, "LocationName");

    R.mapPos = un::M(R.mpu, "GetMapPosition", {"UnityEngine.Vector3"});
    R.imgSprite = un::M(R.image, "get_sprite", 0);
    R.spriteTex = un::M(R.sprite, "get_texture", 0);
    R.spriteRect = un::M(R.sprite, "get_rect", 0);
    R.spritePacked = un::M(R.sprite, "get_packed", 0);
    R.texW = un::M(R.texture, "get_width", 0);
    R.texH = un::M(R.texture, "get_height", 0);
    R.rtRect = un::M(R.rectTransform, "get_rect", 0);
    R.trPoint = un::E.transform ? un::M(un::E.transform, "TransformPoint", {"UnityEngine.Vector3"}) : nullptr;
    R.trInverse = un::E.transform ? un::M(un::E.transform, "InverseTransformPoint", {"UnityEngine.Vector3"}) : nullptr;
    R.rtGet = un::M(R.renderTexture, "GetTemporary", {"System.Int32", "System.Int32", "System.Int32"});
    R.rtRelease = un::M(R.renderTexture, "ReleaseTemporary", 1);
    R.rtActiveGet = StaticMethod(R.renderTexture, "get_active", 0);
    R.rtActiveSet = StaticMethod(R.renderTexture, "set_active", 1);
    R.blit = un::M(R.graphics, "Blit", {"UnityEngine.Texture", "UnityEngine.RenderTexture", "UnityEngine.Vector2", "UnityEngine.Vector2"});
    R.tex2dCtor = un::M(R.texture2d, ".ctor", {"System.Int32", "System.Int32"});
    R.readPixels = un::M(R.texture2d, "ReadPixels", {"UnityEngine.Rect", "System.Int32", "System.Int32"});
    R.encodePng = un::M(R.imageConversion, "EncodeToPNG", {"UnityEngine.Texture2D"});
    R.version = StaticMethod(R.application, "get_version", 0);

    canPlaces = R.props && R.props.isStatic && Inst(R.propName) && Inst(R.propSpawn);
    canBuildings = R.building && Inst(R.bName) && Inst(R.bDoors) && Inst(R.dAccess);
    canPicture = R.app && R.mpu && R.mapPos && Inst(R.appContent) && Inst(R.appBg) && R.spriteTex && R.spriteRect && R.texW && R.texH &&
                 R.rtRect && R.trPoint && R.trInverse && R.rtGet && R.rtRelease && R.rtActiveGet && R.rtActiveSet && R.blit && R.texture2d &&
                 R.tex2dCtor && R.readPixels && R.encodePng && un::E.cachedPtr;
    if (!canPlaces) LOG("map: properties were not found");
    if (!canBuildings) LOG("map: buildings were not found");
    LOG("map: dead drops %s, supplier spots %s, ATMs %s, pay phones %s", R.ddList.isStatic ? "found" : "missing",
        R.ssList.isStatic ? "found" : "missing", R.atm ? "found" : "missing", R.payPhone ? "found" : "missing");
    if (!canPicture) LOG("map: the phone map picture can't be saved");
    if (!CanTeleport()) LOG("map: teleport is not available");
    return true;
}

bool Supported(const std::string& id) { return id == "map" && CanTeleport(); }

void ClearLists() {
    places.clear();
    pendMarkers.clear();
    pubPlaces = pubMarkers = true;
    shownAny = false;
    nextPlaces = nextMarkers = 0;
}

void Tick(const Ctx& c) {
    if (!mdl) return;
    bool u = CanUndoTeleport();
    if (u != undoState) {
        undoState = u;
        pubUndo = true;
    }
    bool active = c.inWorld && c.player && c.cheats && !c.stopping;
    if (!active) {
        if (shownAny) ClearLists();
        Publish();
        return;
    }
    if (c.now >= nextPlaces && (c.s.mapVisible || places.empty())) {
        nextPlaces = c.now + 10.0;
        BuildPlaces();
    }
    if (c.s.mapVisible && c.now >= nextMarkers && !pubMarkers) {
        nextMarkers = c.now + 0.1;
        BuildMarkers(c);
    }
    StepPicture(c.now);
    Publish();
}

void Release(const Ctx&) {
    ClearLists();
    undoState = false;
    pubUndo = true;
    if (pic != Pic::Done) {
        pic = Pic::Wait;
        picStart = picNext = 0;
        picTries = 0;
    }
    Publish();
}

void Wire(core::Model& m, std::mutex& lock) {
    mdl = &m;
    mlock = &lock;
    Info saved;
    if (ReadInfo(saved) && Exists(Folder() + L"\\map.png")) {
        calib = saved;
        CopyCalib(m, saved);
    }
    if (!CanTeleport()) return;
    m.teleport = [](float x, float y, float z, bool useZ) {
        if (!InWorldNow()) {
            Note("Load a save first");
            return;
        }
        Queue("teleport", [x, y, z, useZ](const Ctx& c) {
            Vec3 target{x, useZ ? z : 0.0f, -y};
            Vec3 side;
            if (useZ && CarSideSpot(target, side)) target = side;
            std::string result;
            Teleport(c, target, useZ, result);
            if (!result.empty()) Note(result);
        });
    };
    m.undoTeleport = [] {
        Queue("undo_teleport", [](const Ctx& c) {
            std::string result;
            UndoTeleport(c, result);
            if (!result.empty()) Note(result);
        });
    };
}

}

const Group& MapGroup() {
    static Group g{"Map", &Resolve, &Supported, &Tick, nullptr, &Release, &Wire, nullptr};
    return g;
}

}
