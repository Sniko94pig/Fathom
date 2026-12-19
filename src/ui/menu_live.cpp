#include "ui/menu.h"
#include "common/link.h"
#include "ui/atlas.h"
#include "ui/icons.h"
#include "ui/live_pictures.h"
#include <nlohmann/json.hpp>
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <future>
#include <map>
#include <mutex>
#include <set>
#include <unordered_map>

namespace ui {

using core::Feature;
using core::Kind;
using nlohmann::json;

namespace {

const int kPicMax = 2048;
const int kSheetMax = 4096;
const unsigned long long kWatch = 3000;

uint32_t NextGen() {
    static std::atomic<uint32_t> gen{(uint32_t)(flink::Now() % 1000000000ull) + 1};
    uint32_t g = ++gen;
    return g ? g : ++gen;
}

struct Board {
    std::mutex lock;
    flink::Blobs held;
    struct Slot {
        uint32_t gen = 0;
        int w = 0, h = 0;
    };
    std::map<char, Slot> slots;
    uint32_t atlasGen = 0;
    int atlasW = 0, atlasH = 0;
    std::unordered_map<std::string, AtlasRect> atlasRects;
};

Board board;

float Finite(float v) { return std::isfinite(v) ? v : 0.0f; }

void Half(const uint8_t* src, int w, int h, std::vector<uint8_t>& out, int& ow, int& oh) {
    ow = std::max(1, w / 2);
    oh = std::max(1, h / 2);
    out.assign((size_t)ow * (size_t)oh * 4, 0);
    for (int y = 0; y < oh; ++y) {
        int y0 = std::min(y * 2, h - 1), y1 = std::min(y * 2 + 1, h - 1);
        for (int x = 0; x < ow; ++x) {
            int x0 = std::min(x * 2, w - 1), x1 = std::min(x * 2 + 1, w - 1);
            const uint8_t* a = src + ((size_t)y0 * w + x0) * 4;
            const uint8_t* b = src + ((size_t)y0 * w + x1) * 4;
            const uint8_t* c = src + ((size_t)y1 * w + x0) * 4;
            const uint8_t* d = src + ((size_t)y1 * w + x1) * 4;
            uint8_t* o = out.data() + ((size_t)y * ow + x) * 4;
            for (int k = 0; k < 4; ++k) o[k] = (uint8_t)((a[k] + b[k] + c[k] + d[k] + 2) / 4);
        }
    }
}

void* PictureBlob(char slot, uint32_t gen, const uint8_t* rgba, int w, int h, int cap, int& ow, int& oh) {
    std::vector<uint8_t> cur, next;
    const uint8_t* px = rgba;
    while (w > cap || h > cap) {
        int nw = 0, nh = 0;
        Half(px, w, h, next, nw, nh);
        cur.swap(next);
        px = cur.data();
        w = nw;
        h = nh;
    }
    ow = w;
    oh = h;
    return flink::MakeBlob(slot, gen, px, (size_t)w * (size_t)h * 4, (uint32_t)w, (uint32_t)h);
}

struct Hash {
    uint64_t v = 1469598103934665603ull;
    void Bytes(const void* p, size_t n) {
        const unsigned char* c = (const unsigned char*)p;
        for (size_t i = 0; i < n; ++i) {
            v ^= c[i];
            v *= 1099511628211ull;
        }
    }
    void Int(long long x) { Bytes(&x, sizeof(x)); }
    void Str(const std::string& s) {
        Bytes(s.data(), s.size());
        Int((long long)s.size());
    }
    void Text(const char* s) { Str(s ? std::string(s) : std::string()); }
    void Num(float f, float step) { Int(std::isfinite(f) ? (long long)std::floor(f / step) : 0); }
};

void HashItems(Hash& h, const std::vector<core::Item>& list, const std::vector<std::string>& cats) {
    h.Int((long long)list.size());
    for (const core::Item& it : list) {
        h.Str(it.id);
        h.Str(it.name);
        h.Str(it.category);
        h.Int(it.hidden ? 1 : 0);
        h.Str(it.desc);
    }
    h.Int((long long)cats.size());
    for (const std::string& c : cats) h.Str(c);
}

std::string Cut(std::string s, size_t max) {
    if (s.size() <= max) return s;
    size_t n = max;
    while (n > 0 && ((unsigned char)s[n] & 0xC0) == 0x80) --n;
    s.resize(n);
    return s;
}

json Items(const std::vector<core::Item>& list) {
    json a = json::array();
    for (const core::Item& it : list) {
        json e = json::array({it.id, it.name, it.category, it.hidden});
        if (!it.desc.empty()) e.push_back(Cut(it.desc, 1024));
        a.push_back(std::move(e));
    }
    return a;
}

std::string Utf8(const std::wstring& w) {
    try {
        std::u8string u = std::filesystem::path(w).u8string();
        return std::string(u.begin(), u.end());
    } catch (...) {
        return {};
    }
}

std::string BaseKey(const core::BaseInfo& b) {
    size_t cut = b.file.find_last_of("\\/");
    return cut == std::string::npos ? b.file : b.file.substr(cut + 1);
}

bool PageExists(const core::Model& m, const char* page) {
    for (const Feature& f : m.features)
        if (f.page == page) return true;
    return false;
}

}

void LivePicture(char slot, const uint8_t* rgba, size_t bytes, int width, int height) {
    if (!rgba || width <= 0 || height <= 0 || width > 16384 || height > 16384 || bytes < (size_t)width * (size_t)height * 4) return;
    try {
        uint32_t gen = NextGen();
        int w = 0, h = 0;
        void* blob = PictureBlob(slot, gen, rgba, width, height, kPicMax, w, h);
        if (!blob) return;
        std::lock_guard<std::mutex> g(board.lock);
        board.held.Keep(slot, gen, blob);
        board.slots[slot] = {gen, w, h};
    } catch (...) {
    }
}

void LiveAtlas(const Atlas& a) {
    if (a.width <= 0 || a.height <= 0 || a.width > 4096 || a.height > 4096 || a.rects.empty() ||
        a.rgba.size() < (size_t)a.width * (size_t)a.height * 4)
        return;
    try {
        uint32_t gen = NextGen();
        void* blob = flink::MakeBlob('a', gen, a.rgba.data(), (size_t)a.width * (size_t)a.height * 4, (uint32_t)a.width, (uint32_t)a.height);
        if (!blob) return;
        std::lock_guard<std::mutex> g(board.lock);
        board.held.Drop('a');
        board.held.Keep('a', gen, blob);
        board.atlasGen = gen;
        board.atlasW = a.width;
        board.atlasH = a.height;
        board.atlasRects = a.rects;
    } catch (...) {
    }
}

void LivePictureClear(char slot) {
    try {
        std::lock_guard<std::mutex> g(board.lock);
        board.slots.erase(slot);
        board.held.Drop(slot);
    } catch (...) {
    }
}

struct Menu::LiveHost {
    struct SheetJob {
        void* blob = nullptr;
        uint32_t gen = 0;
        int w = 0, h = 0;
    };

    ~LiveHost() {
        if (!sheetJob.valid()) return;
        try {
            if (sheetJob.wait_for(std::chrono::seconds(3)) == std::future_status::ready) flink::FreeBlob(sheetJob.get().blob);
            else (void)new std::future<SheetJob>(std::move(sheetJob));
        } catch (...) {
        }
    }

    flink::Host host;
    flink::Blobs blobs;
    unsigned long long retry = 0;
    unsigned long long nextState = 0;
    bool dirty = true;
    std::string last;
    long long ack = 0;
    std::deque<std::string> events;
    uint32_t catGen = 0;
    size_t catSize = 0;
    uint64_t catHash = 0;
    unsigned long long nextCat = 0;
    uint32_t mkGen = 0;
    uint64_t mkHash = 0;
    unsigned long long nextMk = 0;
    unsigned long long viewUntil = 0;
    bool viewMap = false;
    bool viewAdapt = false;
    bool viewLegit = false;
    int viewSheet = -1;
    uint32_t prGen = 0;
    uint64_t prHash = 0;
    unsigned long long nextPr = 0;
    uint64_t imgSeen = 0;
    uint32_t imgGen = 0;
    std::future<SheetJob> sheetJob;
    int sheetJobIndex = -1;
    int sheetIndex = -1;
    uint32_t sheetGen = 0;
    int sheetW = 0, sheetH = 0;
    std::vector<int> sheetFailed;
};

void Menu::LiveFree::operator()(LiveHost* p) const { delete p; }

Menu::~Menu() = default;

bool Menu::InGameAllowed() {
    if (embedded || m.inGameMenu || !live || !live->host.Ready()) return true;
    return flink::Now() >= live->host.AppBeat() + kWatch;
}

bool Menu::AppWatching() const {
    if (!live || !live->host.Ready()) return false;
    unsigned long long now = flink::Now();
    return (live->viewMap || live->viewAdapt || live->viewLegit) && now < live->viewUntil && now < live->host.AppBeat() + kWatch;
}

void Menu::LiveWatch() {
    if (!AppWatching()) return;
    if (live->viewMap) m.mapVisible = true;
    if (live->viewLegit) m.legitVisible = true;
}

void Menu::Echo(const std::string& text, const char* icon) {
    if (!live || !live->host.Ready()) return;
    json e = {{"t", text}, {"i", icon ? icon : ""}};
    live->events.push_back(e.dump(-1, ' ', false, json::error_handler_t::replace));
    while (live->events.size() > 32) live->events.pop_front();
}

std::string Menu::LiveState(long long ack) const {
    json fs = json::object();
    for (const Feature& f : m.features)
        fs[f.id] = json::array({f.on, std::isfinite(f.value) ? f.value : f.def, f.available, f.building, f.missing});
    json j = {{"v", 1},
              {"ack", ack},
              {"world", m.inWorld},
              {"session", (int)m.session},
              {"guest", m.guestCheats},
              {"legit", m.legit},
              {"tier", m.legitTier},
              {"at", m.askTeleport},
              {"f", fs},
              {"pg", 1},
              {"off", json::array({m.unselected, m.waitCount()})},
              {"ul", true}};
    const LiveHost* L = live.get();
    if (L && L->catGen) j["cat"] = json::array({L->catGen, L->catSize});
    if (!m.adaptations.empty()) {
        json ad = json::array();
        for (const core::Adaptation& a : m.adaptations) ad.push_back(json::array({a.id, a.on}));
        j["ad"] = ad;
    }
    if (m.saveBase || !m.localBases.empty() || m.ghostActive) {
        json bl = json::array();
        for (const core::BaseInfo& b : m.localBases) {
            if (bl.size() >= 500) break;
            bl.push_back(json::array({b.name, b.date, b.pieces, BaseKey(b)}));
        }
        j["hub"] = {{"b", bl}, {"g", json::array({m.ghostActive, m.ghostName})}};
    }
    bool watching = L && AppWatching();
    if (watching && (L->viewMap || L->viewLegit))
        if (const core::Marker* me = m.player()) j["me"] = json::array({Finite(me->x), Finite(me->y), Finite(me->z), Finite(me->yaw)});
    if (watching && L->viewLegit && L->prGen) j["pr"] = L->prGen;
    if (watching && L->viewMap) {
        if (L->mkGen) j["mk"] = L->mkGen;
        json mp = {{"d", m.mapDrawn},
                   {"ph", m.mapPhotos},
                   {"u", m.canUndoTeleport},
                   {"sc", json::array({m.mapScanning, Finite(m.mapScanProgress), m.mapScanText})},
                   {"h", json::array({m.mapSheetHere, m.mapSpotHere})}};
        if (m.mapTexture && std::isfinite(m.mapMinX) && std::isfinite(m.mapMinY) && std::isfinite(m.mapMaxX) && std::isfinite(m.mapMaxY) &&
            m.mapMaxX > m.mapMinX && m.mapMaxY > m.mapMinY)
            mp["b"] = json::array({m.mapMinX, m.mapMinY, m.mapMaxX, m.mapMaxY});
        if (m.mapImageTexture && m.mapImageW > 0 && m.mapImageH > 0) mp["img"] = json::array({m.mapImageW, m.mapImageH, L->imgGen});
        j["mp"] = mp;
        {
            std::lock_guard<std::mutex> g(board.lock);
            auto it = board.slots.find('m');
            if (it != board.slots.end() && it->second.gen) j["pm"] = json::array({it->second.gen, it->second.w, it->second.h});
        }
        if (L->sheetGen) j["ps"] = json::array({L->sheetIndex, L->sheetGen, L->sheetW, L->sheetH});
        if (!L->sheetFailed.empty()) j["pf"] = L->sheetFailed;
    }
    return j.dump(-1, ' ', false, json::error_handler_t::replace);
}

void Menu::LiveExtras(unsigned long long now) {
    LiveHost& L = *live;
    if (now >= L.host.AppBeat() + kWatch) return;
    if (m.mapImageTexture != L.imgSeen) {
        L.imgSeen = m.mapImageTexture;
        ++L.imgGen;
        L.dirty = true;
    }
    if (now >= L.nextCat) {
        L.nextCat = now + 1000;
        std::wstring iconFolder;
        uint32_t iconGen = 0;
        bool icons = m.iconTexture && AtlasSource(iconFolder, iconGen);
        bool has[] = {(bool)m.spawn,         (bool)m.spawnWorld,  (bool)m.spawnCreature, (bool)m.addAllResources, (bool)m.duplicateHeld,
                      (bool)m.giveLoadout,   (bool)m.teleport,    (bool)m.undoTeleport,  (bool)m.mapScan,         (bool)m.setAdaptation,
                      (bool)m.sheetPixels,   (bool)m.saveBase,    (bool)m.previewBase,   (bool)m.placeBase,       (bool)m.deleteBase,
                      (bool)m.confirmGhost,  (bool)m.cancelGhost, (bool)m.progressAction, (bool)m.buyItem,         (bool)m.buyAll};
        Hash h;
        HashItems(h, m.items, m.categories);
        HashItems(h, m.worldItems, m.worldCategories);
        HashItems(h, m.creatureItems, m.creatureCategories);
        for (bool b : has) h.Int(b ? 1 : 0);
        h.Int(m.itemMax);
        h.Int(m.itemIds ? 1 : 0);
        h.Int(m.duplicateButton ? 1 : 0);
        h.Int(m.itemNote ? 1 : 0);
        h.Int(icons ? iconGen : 0);
        if (icons) h.Bytes(iconFolder.data(), iconFolder.size() * sizeof(wchar_t));
        h.Str(m.settingsPath);
        uint32_t atlasGen = 0;
        {
            std::lock_guard<std::mutex> g(board.lock);
            atlasGen = board.atlasGen;
        }
        h.Int(atlasGen);
        if (atlasGen) h.Int((long long)m.icons.size());
        h.Int((long long)m.places.size());
        for (const core::Location& p : m.places) {
            h.Str(p.name);
            h.Num(p.x, 0.5f);
            h.Num(p.y, 0.5f);
            h.Num(p.z, 0.5f);
            h.Text(p.icon);
        }
        const core::MapWords& w = m.mapWords;
        for (const std::string& c : w.chips) h.Str(c);
        for (const std::string* s : {&w.empty, &w.photos, &w.photosMore, &w.scanButton, &w.scanTitle, &w.scanBody, &w.search}) h.Str(*s);
        h.Int((long long)m.mapSheets.size());
        for (const core::MapSheet& s : m.mapSheets) {
            h.Str(s.name);
            h.Str(s.note);
            h.Int(s.dlc ? 1 : 0);
        }
        h.Int((long long)m.sheetKinds.size());
        for (const core::SheetKind& k : m.sheetKinds) {
            h.Str(k.name);
            h.Text(k.icon);
            h.Int(k.r | (k.g << 8) | (k.b << 16));
        }
        h.Int((long long)m.sheetSpots.size());
        for (const core::SheetSpot& s : m.sheetSpots) {
            h.Int(s.sheet);
            h.Int(s.kind);
            h.Str(s.name);
            h.Str(s.note);
            h.Num(s.u, 0.0001f);
            h.Num(s.v, 0.0001f);
        }
        h.Int((long long)m.adaptations.size());
        for (const core::Adaptation& a : m.adaptations) {
            h.Str(a.id);
            h.Str(a.name);
            h.Str(a.hint);
        }
        h.Int((long long)m.lists.size());
        for (const core::ListPage& lp : m.lists) {
            h.Str(lp.page);
            h.Str(lp.action);
            h.Str(lp.empty);
            h.Text(lp.icon);
            h.Text(lp.rowIcon);
            h.Int(lp.maxAmount);
            h.Int(lp.guarded ? 1 : 0);
            HashItems(h, lp.items, lp.categories);
        }
        if (h.v != L.catHash || !L.catGen) {
            size_t cut = m.settingsPath.find_last_of("\\/");
            json c = {{"v", 1},
                      {"it", Items(m.items)},
                      {"ic", m.categories},
                      {"wi", Items(m.worldItems)},
                      {"wc", m.worldCategories},
                      {"ci", Items(m.creatureItems)},
                      {"cc", m.creatureCategories},
                      {"has", json::array()},
                      {"max", m.itemMax},
                      {"ids", m.itemIds},
                      {"dup", m.duplicateButton},
                      {"note", m.itemNote},
                      {"dir", cut == std::string::npos ? std::string() : m.settingsPath.substr(0, cut)}};
            for (bool b : has) c["has"].push_back(b);
            if (icons) {
                c["icons"] = Utf8(iconFolder);
                c["ig"] = iconGen;
            }
            if (atlasGen) {
                std::lock_guard<std::mutex> g(board.lock);
                json r = json::object();
                std::set<std::array<float, 4>> cells;
                for (const auto& [id, u] : board.atlasRects) {
                    r[id] = json::array({u.u0, u.v0, u.u1, u.v1});
                    cells.insert({u.u0, u.v0, u.u1, u.v1});
                }
                for (const auto& [id, u] : m.icons)
                    if (!r.contains(id) && cells.count(u)) r[id] = json::array({u[0], u[1], u[2], u[3]});
                c["atlas"] = {{"g", board.atlasGen}, {"w", board.atlasW}, {"h", board.atlasH}, {"r", r}};
            }
            json pl = json::array();
            for (const core::Location& p : m.places) pl.push_back(json::array({p.name, Finite(p.x), Finite(p.y), Finite(p.z), p.icon ? p.icon : ""}));
            c["pl"] = pl;
            c["w"] = json::array({w.chips[0], w.chips[1], w.chips[2], w.chips[3], w.empty, w.photos, w.photosMore, w.scanButton, w.scanTitle,
                                  w.scanBody, w.search});
            json sh = json::array();
            for (const core::MapSheet& s : m.mapSheets) sh.push_back(json::array({s.name, s.note, s.dlc}));
            c["sh"] = sh;
            json sk = json::array();
            for (const core::SheetKind& k : m.sheetKinds) sk.push_back(json::array({k.name, k.icon ? k.icon : "", k.r, k.g, k.b}));
            c["sk"] = sk;
            json sp = json::array();
            for (const core::SheetSpot& s : m.sheetSpots) sp.push_back(json::array({s.sheet, s.kind, s.name, s.note, Finite(s.u), Finite(s.v)}));
            c["sp"] = sp;
            json ad = json::array();
            for (const core::Adaptation& a : m.adaptations) ad.push_back(json::array({a.id, a.name, a.hint}));
            c["ad"] = ad;
            json ls = json::array();
            for (const core::ListPage& lp : m.lists)
                ls.push_back(json::array({lp.page, lp.action, lp.icon ? lp.icon : "", lp.rowIcon ? lp.rowIcon : "", lp.empty, lp.maxAmount,
                                          lp.guarded, Items(lp.items), lp.categories}));
            c["ls"] = ls;
            std::string text = c.dump(-1, ' ', false, json::error_handler_t::replace);
            uint32_t gen = NextGen();
            if (L.blobs.Put('c', gen, text.data(), text.size())) {
                L.catGen = gen;
                L.catSize = text.size();
                L.catHash = h.v;
                L.dirty = true;
            }
        }
    }
    bool watching = AppWatching();
    if (watching && L.viewMap && now >= L.nextMk) {
        L.nextMk = now + 300;
        Hash h;
        for (const core::Marker& k : m.markers) {
            if (k.type == core::MarkerType::Player) continue;
            h.Int((int)k.type);
            h.Str(k.name);
            h.Num(k.x, 1.0f);
            h.Num(k.y, 1.0f);
            h.Num(k.z, 1.0f);
            h.Text(k.icon);
        }
        if (h.v != L.mkHash || !L.mkGen) {
            json a = json::array();
            for (const core::Marker& k : m.markers) {
                if (k.type == core::MarkerType::Player) continue;
                a.push_back(json::array({(int)k.type, k.name, Finite(k.x), Finite(k.y), Finite(k.z), Finite(k.yaw), k.icon ? k.icon : ""}));
            }
            std::string text = a.dump(-1, ' ', false, json::error_handler_t::replace);
            uint32_t gen = NextGen();
            if (L.blobs.Put('k', gen, text.data(), text.size())) {
                L.mkGen = gen;
                L.mkHash = h.v;
                L.dirty = true;
            }
        }
    }
    if (watching && L.viewLegit && now >= L.nextPr) {
        L.nextPr = now + 1000;
        Hash h;
        h.Int(m.progressLoaded ? 1 : 0);
        h.Str(m.progressStage);
        h.Int((long long)m.progressStats.size());
        for (const core::ProgressStat& s : m.progressStats) {
            h.Str(s.name);
            h.Int(s.done);
            h.Int(s.total);
        }
        for (const std::vector<core::ProgressEntry>& list : m.progress) {
            h.Int((long long)list.size());
            for (const core::ProgressEntry& e : list) {
                h.Str(e.id);
                h.Str(e.name);
                h.Str(e.detail);
                h.Str(e.icon);
                h.Int((e.done ? 1 : 0) | (e.hasPos ? 2 : 0));
                h.Num(e.x, 0.5f);
                h.Num(e.y, 0.5f);
                h.Num(e.z, 0.5f);
                h.Int(e.order);
            }
        }
        if (h.v != L.prHash || !L.prGen) {
            json st = json::array();
            for (const core::ProgressStat& s : m.progressStats) st.push_back(json::array({s.name, s.done, s.total}));
            json lists = json::array();
            for (const std::vector<core::ProgressEntry>& list : m.progress) {
                json a = json::array();
                for (const core::ProgressEntry& e : list)
                    a.push_back(json::array({e.id, e.name, e.detail, e.icon, e.done, e.hasPos, Finite(e.x), Finite(e.y), Finite(e.z), e.order}));
                lists.push_back(std::move(a));
            }
            json p = {{"ld", m.progressLoaded}, {"sg", m.progressStage}, {"st", st}, {"l", lists}};
            std::string text = p.dump(-1, ' ', false, json::error_handler_t::replace);
            uint32_t gen = NextGen();
            if (L.blobs.Put('p', gen, text.data(), text.size())) {
                L.prGen = gen;
                L.prHash = h.v;
                L.dirty = true;
            }
        }
    }
    if (L.sheetJob.valid() && L.sheetJob.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
        LiveHost::SheetJob r = L.sheetJob.get();
        int idx = L.sheetJobIndex;
        L.sheetJobIndex = -1;
        if (r.blob) {
            L.blobs.Drop('s');
            L.blobs.Keep('s', r.gen, r.blob);
            L.sheetIndex = idx;
            L.sheetGen = r.gen;
            L.sheetW = r.w;
            L.sheetH = r.h;
        } else if (std::find(L.sheetFailed.begin(), L.sheetFailed.end(), idx) == L.sheetFailed.end()) {
            L.sheetFailed.push_back(idx);
        }
        L.dirty = true;
    }
    int want = watching && L.viewMap ? L.viewSheet : -1;
    if (want >= 0 && want < (int)m.mapSheets.size() && want != L.sheetIndex && !L.sheetJob.valid() && m.sheetPixels &&
        std::find(L.sheetFailed.begin(), L.sheetFailed.end(), want) == L.sheetFailed.end()) {
        auto fn = m.sheetPixels;
        L.sheetJobIndex = want;
        L.sheetJob = std::async(std::launch::async, [fn, want] {
            LiveHost::SheetJob r;
            try {
                std::vector<uint8_t> px;
                int w = 0, h = 0;
                if (fn(want, px, w, h) && w > 0 && h > 0 && w <= 16384 && h <= 16384 && px.size() >= (size_t)w * (size_t)h * 4) {
                    r.gen = NextGen();
                    r.blob = PictureBlob('s', r.gen, px.data(), w, h, kSheetMax, r.w, r.h);
                }
            } catch (...) {
                r.blob = nullptr;
            }
            return r;
        });
    }
}

void Menu::RemoteCommand(const std::string& line) {
    json j = json::parse(line, nullptr, false);
    if (!j.is_object()) return;
    auto text = [&](const char* key) {
        auto it = j.find(key);
        return it != j.end() && it->is_string() ? it->get<std::string>() : std::string();
    };
    auto flag = [&](const char* key, bool def) {
        auto it = j.find(key);
        return it != j.end() && it->is_boolean() ? it->get<bool>() : def;
    };
    auto whole = [&](const char* key, long long def) {
        auto it = j.find(key);
        return it != j.end() && it->is_number_integer() ? it->get<long long>() : def;
    };
    auto num = [&](const char* key, double def) {
        auto it = j.find(key);
        if (it == j.end() || !it->is_number()) return def;
        double x = it->get<double>();
        return std::isfinite(x) ? x : def;
    };
    auto seq = j.find("s");
    if (seq != j.end() && seq->is_number_integer()) live->ack = std::max(live->ack, seq->get<long long>());
    std::string op = text("op");
    if (op == "view") {
        live->viewUntil = flink::Now() + kWatch;
        live->viewMap = flag("map", false);
        live->viewAdapt = flag("adapt", false);
        live->viewLegit = flag("legit", false);
        live->viewSheet = (int)std::clamp<long long>(whole("sheet", -1), -1, 4096);
        return;
    }
    if (op == "unload") {
        m.requestUnload = true;
        closing = true;
        return;
    }
    echo = true;
    if (op == "alloff") {
        AllOff(flag("v", true));
        echo = false;
        return;
    }
    if (op == "clearall") {
        ClearAll();
        echo = false;
        return;
    }
    bool page = true;
    if (op == "give") {
        long long l = whole("l", -1);
        const std::vector<core::Item>* list = l == 0 ? &m.items : l == 1 ? &m.worldItems : l == 2 ? &m.creatureItems : nullptr;
        std::function<void(const core::Item&, int)> fn = l == 0 ? m.spawn : l == 1 ? m.spawnWorld : l == 2 ? m.spawnCreature : nullptr;
        std::string id = text("id");
        const core::Item* it = nullptr;
        if (list)
            for (const core::Item& x : *list)
                if (x.id == id) {
                    it = &x;
                    break;
                }
        if (!it || !fn) {
            Notify("That item can't be given right now", ICON_PACKAGE);
        } else if (!m.cheatsAllowed()) {
            Notify("Cheats are off: you are not the host", ICON_USERS);
        } else {
            bool addPage = PageExists(m, "add_items");
            int cap = l == 0 ? 999 : l == 1 ? 50 : 20;
            if (m.itemMax > 0) cap = std::min(cap, m.itemMax);
            int n = (int)std::clamp<long long>(whole("n", 1), 1, std::max(1, cap));
            const char* verb = l == 0 && addPage ? "Added" : "Spawned";
            const char* icon = l == 0 ? (addPage ? ICON_PLUS : ICON_PACKAGE) : l == 1 ? ICON_PACKAGE : ICON_WAVES;
            bool guarded = PageExists(m, l == 0 ? "add_items" : l == 1 ? "spawner" : "creature_spawner");
            core::Item copy = *it;
            std::string msg = std::string(verb) + " " + std::to_string(n) + " x " + copy.name;
            bool note = m.itemNote;
            auto run = [this, fn, copy, n, msg, icon, note] {
                if (fn) fn(copy, n);
                if (note) Notify(msg, icon);
            };
            if (guarded) GuardedSpawn(run);
            else run();
        }
    } else if (op == "allres") {
        if (!m.addAllResources) {
            Notify("Add all resources is not available", ICON_LOCK);
        } else if (!m.cheatsAllowed()) {
            Notify("Cheats are off: you are not the host", ICON_USERS);
        } else {
            m.addAllResources();
            Notify("Added all resources", ICON_LAYERS);
        }
    } else if (op == "dupe") {
        if (!m.duplicateHeld) {
            Notify("Duplicate is not available", ICON_LOCK);
        } else if (!m.cheatsAllowed()) {
            Notify("Cheats are off: you are not the host", ICON_USERS);
        } else {
            auto run = [this] {
                if (m.duplicateHeld) m.duplicateHeld();
                Notify("Duplicated held item", ICON_COPY);
            };
            if (PageExists(m, "add_items")) GuardedSpawn(run);
            else run();
        }
    } else if (op == "buy") {
        std::string id = text("id");
        const core::Item* it = nullptr;
        for (const core::Item& x : m.items)
            if (x.id == id) {
                it = &x;
                break;
            }
        if (!it || !m.buyItem) {
            Notify("That can't be bought right now", ICON_LOCK);
        } else if (!m.cheatsAllowed()) {
            Notify("Cheats are off: you are not the host", ICON_USERS);
        } else {
            int cap = m.itemMax > 0 ? std::min(999, m.itemMax) : 999;
            int n = (int)std::clamp<long long>(whole("n", 1), 1, cap);
            core::Item copy = *it;
            std::string msg = "Bought " + std::to_string(n) + " x " + copy.name;
            bool note = m.itemNote;
            GuardedSpawn([this, copy, n, msg, note] {
                if (m.buyItem) m.buyItem(copy, n);
                if (note) Notify(msg, ICON_COOKIE);
            });
        }
    } else if (op == "buyall") {
        if (!m.buyAll) {
            Notify("Buy all is not available", ICON_LOCK);
        } else if (!m.cheatsAllowed()) {
            Notify("Cheats are off: you are not the host", ICON_USERS);
        } else {
            int cap = m.itemMax > 0 ? std::min(999, m.itemMax) : 999;
            int n = (int)std::clamp<long long>(whole("n", 1), 1, cap);
            GuardedSpawn([this, n] {
                if (m.buyAll) m.buyAll(n);
            });
        }
    } else if (op == "loadout") {
        std::vector<std::pair<std::string, int>> list;
        auto in = j.find("items");
        if (in != j.end() && in->is_array())
            for (const json& e : *in) {
                if (list.size() >= 200) break;
                if (!e.is_array() || e.size() < 2 || !e[0].is_string() || !e[1].is_number_integer()) continue;
                std::string id = Cut(e[0].get<std::string>(), 200);
                if (!id.empty()) list.push_back({id, (int)std::clamp<long long>(e[1].get<long long>(), 1, 999)});
            }
        if (list.empty()) {
            Notify("Your loadout is empty", ICON_INFO);
        } else if (!m.giveLoadout) {
            Notify("Instant loadout is not available", ICON_LOCK);
        } else if (!m.cheatsAllowed()) {
            Notify("Cheats are off: you are not the host", ICON_USERS);
        } else {
            m.loadout = list;
            GuardedSpawn([this] {
                if (m.giveLoadout) m.giveLoadout();
                Notify("Loadout given", ICON_PACKAGE);
            });
        }
    } else if (op == "tp") {
        double x = num("x", NAN), y = num("y", NAN), z = num("z", 0.0);
        if (std::isfinite(x) && std::isfinite(y) && std::fabs(x) < 1e7 && std::fabs(y) < 1e7 && std::fabs(z) < 1e7) {
            std::string name = Cut(text("name"), 80);
            Teleport((float)x, (float)y, (float)z, flag("uz", false), name.empty() ? std::string("map point") : name);
        }
    } else if (op == "undo") {
        if (m.undoTeleport && m.canUndoTeleport && !m.mapScanning) {
            m.undoTeleport();
            Notify("Back where you were", ICON_UNDO_2);
        }
    } else if (op == "scan") {
        bool on = flag("on", false);
        if (!m.mapScan) {
        } else if (!on) {
            m.mapScan(false);
            Notify("Stopping the map scan", ICON_X);
        } else if (!m.cheatsAllowed()) {
            Notify("Cheats are off: you are not the host", ICON_USERS);
        } else if (!m.inWorld) {
            Notify("Load a save first", ICON_INFO);
        } else if (!m.mapScanning) {
            m.mapScan(true);
            Notify("Map scan started", ICON_MAP);
        }
    } else if (op == "base") {
        std::string what = text("do");
        if (what == "save") {
            std::string name = Cut(text("name"), 80);
            if (!m.saveBase) {
                Notify("Saving bases is not available", ICON_LOCK);
            } else if (!m.inWorld) {
                Notify("Load a save first", ICON_INFO);
            } else {
                if (name.empty()) name = "Base " + std::to_string(m.localBases.size() + 1);
                m.saveBase(name);
                Notify("Saved " + name, ICON_SAVE);
            }
        } else if (what == "confirm") {
            if (m.confirmGhost && m.ghostActive) {
                std::string name = m.ghostName;
                m.confirmGhost();
                Notify("Placed " + name, ICON_HOUSE);
            }
        } else if (what == "cancel") {
            if (m.cancelGhost && m.ghostActive) m.cancelGhost();
        } else if (what == "delete" || what == "place" || what == "preview") {
            std::string key = text("f");
            const core::BaseInfo* found = nullptr;
            for (const core::BaseInfo& b : m.localBases)
                if (!key.empty() && BaseKey(b) == key) {
                    found = &b;
                    break;
                }
            if (!found) {
                Notify("That base file is not there any more", ICON_HOUSE);
            } else {
                core::BaseInfo copy = *found;
                if (what == "delete") {
                    if (m.deleteBase) {
                        m.deleteBase(copy);
                        Notify("Deleted " + copy.name, ICON_TRASH_2);
                    }
                } else if (what == "preview") {
                    if (!m.previewBase) {
                    } else if (!m.cheatsAllowed()) {
                        Notify("Cheats are off: you are not the host", ICON_USERS);
                    } else {
                        m.previewBase(copy);
                        Notify("Ghost preview of " + copy.name, ICON_EYE);
                    }
                } else if (!m.placeBase) {
                } else if (!m.cheatsAllowed()) {
                    Notify("Cheats are off: you are not the host", ICON_USERS);
                } else if (!m.inWorld) {
                    Notify("Load a save first", ICON_INFO);
                } else {
                    WithBackup([this, copy] {
                        if (m.placeBase) m.placeBase(copy);
                        Notify("Placing " + copy.name + "\xe2\x80\xa6", ICON_HOUSE);
                    });
                }
            }
        }
    } else if (op == "prog") {
        long long k = whole("k", -1);
        std::string id = text("id"), name = text("name");
        double px = num("x", NAN), py = num("y", NAN), pz = num("z", NAN);
        const core::ProgressEntry* e = nullptr;
        if (k >= 0 && k < 4)
            for (const core::ProgressEntry& x : m.progress[k]) {
                bool same = !id.empty() ? x.id == id
                                        : !x.id.empty() || x.name != name ? false
                                        : !x.hasPos || (std::fabs(x.x - px) < 2.0 && std::fabs(x.y - py) < 2.0 && std::fabs(x.z - pz) < 2.0);
                if (same) {
                    e = &x;
                    break;
                }
            }
        if (!m.progressAction) {
        } else if (!e) {
            Notify("That entry is not in the list right now", ICON_INFO);
        } else if (!m.cheatsAllowed()) {
            Notify("Cheats are off: you are not the host", ICON_USERS);
        } else if (!m.inWorld) {
            Notify("Load a save first", ICON_INFO);
        } else {
            core::ProgressEntry copy = *e;
            m.progressAction((int)k, copy);
            const core::ProgressWords& pw = m.progressWords;
            Notify(pw.doing[(size_t)k] + copy.name, pw.away[(size_t)k] ? ICON_MAP_PIN : k == 3 ? ICON_CHECK : ICON_REFRESH_CW);
        }
    } else if (op == "adapt") {
        std::string id = text("id");
        long long i = -1;
        for (size_t k = 0; k < m.adaptations.size(); ++k)
            if (m.adaptations[k].id == id) {
                i = (long long)k;
                break;
            }
        bool on = flag("on", false);
        if (i < 0 || !m.setAdaptation) {
            Notify("That adaptation can't be changed right now", ICON_LOCK);
        } else {
            if (!m.cheatsAllowed()) {
                Notify("Cheats are off: you are not the host", ICON_USERS);
            } else {
                core::Adaptation& a = m.adaptations[(size_t)i];
                a.on = on;
                m.setAdaptation((int)i, on);
                Notify(a.name + (on ? " added" : " removed"), on ? ICON_CHECK : ICON_X);
            }
        }
    } else if (op == "list") {
        std::string pg = text("page"), id = text("id");
        const core::ListPage* lp = nullptr;
        for (const core::ListPage& x : m.lists)
            if (x.page == pg) {
                lp = &x;
                break;
            }
        const core::Item* it = nullptr;
        if (lp)
            for (const core::Item& x : lp->items)
                if (x.id == id) {
                    it = &x;
                    break;
                }
        const Feature* row = nullptr;
        for (const Feature& x : m.features)
            if (x.page == pg) {
                row = &x;
                break;
            }
        if (!lp || !it || !lp->run) {
            Notify("That can't be done right now", ICON_INFO);
        } else if (row && !row->available) {
            Notify(row->missing.empty() ? std::string("Not available right now") : row->missing, ICON_LOCK);
        } else if (!m.cheatsAllowed()) {
            Notify("Cheats are off: you are not the host", ICON_USERS);
        } else {
            int n = (int)std::clamp<long long>(whole("n", 1), 1, std::clamp(lp->maxAmount, 1, 999));
            auto fn = lp->run;
            core::Item copy = *it;
            auto run = [fn, copy, n] {
                if (fn) fn(copy, n);
            };
            if (lp->guarded) GuardedSpawn(run);
            else run();
        }
    } else {
        page = false;
    }
    if (page) {
        echoUntil = flink::Now() + 6000;
        echo = false;
        return;
    }
    Feature* f = m.find(text("id"));
    if (!f) {
        echo = false;
        return;
    }
    auto v = j.find("v");
    if (op == "on" && f->kind == Kind::Toggle && v != j.end() && v->is_boolean()) {
        bool on = v->get<bool>();
        if (on && f->building) Notify(f->label + " is still being built", ICON_HAMMER);
        else if (on && !f->available) Notify(f->label + " is not available", ICON_LOCK);
        else if (on && !m.cheatsAllowed()) Notify("Cheats are off: you are not the host", ICON_USERS);
        else if (on != f->on || (!on && unlockPending == f)) Toggle(*f, on);
    } else if (op == "value" && f->kind == Kind::Slider && v != j.end() && v->is_number()) {
        float x = v->get<float>();
        if (std::isfinite(x)) core::SetValue(m, *f, x);
    } else if (op == "run" && (f->kind == Kind::Action || f->kind == Kind::Input) && f->page.empty()) {
        if (f->building) {
            Notify(f->label + " is still being built", ICON_HAMMER);
        } else if (!f->available) {
            Notify(f->label + " is not available", ICON_LOCK);
        } else if (!m.cheatsAllowed()) {
            Notify("Cheats are off: you are not the host", ICON_USERS);
        } else {
            auto in = j.find("in");
            if (in != j.end() && in->is_array())
                for (size_t i = 0; i < f->inputs.size() && i < in->size(); ++i)
                    if ((*in)[i].is_string()) f->inputs[i] = Cut((*in)[i].get<std::string>(), 256);
            if (f->kind == Kind::Input) {
                f->result.clear();
                if (f->apply) f->apply(*f);
                Notify(f->result.empty() ? f->label + " sent" : f->result, f->result.empty() ? ICON_CHECK : ICON_INFO);
            } else if (f->confirm) {
                Feature* pf = f;
                WithBackup([this, pf] {
                    if (pf->apply) pf->apply(*pf);
                    Notify(pf->label + " done", ICON_CHECK);
                });
            } else {
                RunAction(*f);
            }
        }
    }
    echo = false;
}

void Menu::Live() {
    if (embedded || liveOff || closing) return;
    try {
        if (!live) {
            if (!flink::InsideDll()) {
                liveOff = true;
                return;
            }
            live.reset(new LiveHost());
        }
        LiveHost& L = *live;
        unsigned long long now = flink::Now();
        if (!L.host.Ready()) {
            if (now < L.retry) return;
            L.retry = now + 5000;
            if (!L.host.Start()) return;
            L.dirty = true;
        }
        LiveExtras(now);
        std::string state;
        const std::string* publish = nullptr;
        if (L.dirty || now >= L.nextState) {
            state = LiveState(L.ack);
            L.nextState = now + 200;
            L.dirty = false;
            if (state != L.last) publish = &state;
        }
        std::string commands;
        bool sent = false;
        if (!L.host.Swap(commands, publish, sent, L.events)) {
            if (publish) L.dirty = true;
            return;
        }
        if (sent) L.last = std::move(state);
        size_t at = 0;
        while (at < commands.size()) {
            size_t nl = commands.find('\n', at);
            if (nl == std::string::npos) nl = commands.size();
            if (nl > at) RemoteCommand(commands.substr(at, nl - at));
            at = nl + 1;
            L.dirty = true;
        }
    } catch (...) {
        echo = false;
    }
}

}
