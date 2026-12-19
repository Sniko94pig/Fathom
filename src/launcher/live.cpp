#include "launcher/live.h"
#include "ui/icons.h"
#include "ui/menu.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <set>
#include <vector>

namespace launcher::live {

using nlohmann::json;

namespace {

const uint64_t kGrace = 2500;
const uint64_t kStartWait = 120000;
const uint64_t kToggleHold = 6000;
const uint64_t kSliderHold = 4000;
const size_t kJsonMax = 8u << 20;
const size_t kListMax = 100000;
const int kPicSide = 4096;

Textures textures;

const char* Intern(const std::string& icon) {
    static std::set<std::string> pool;
    if (icon.empty() || icon.size() > 8) return ICON_INFO;
    if (pool.size() > 256 && !pool.count(icon)) return ICON_INFO;
    return pool.insert(icon).first->c_str();
}

const char* Glyph(const json& v) {
    if (!v.is_string()) return nullptr;
    const std::string& s = v.get_ref<const std::string&>();
    return s.empty() ? nullptr : Intern(s);
}

json Parse(const std::string& s) {
    try {
        return json::parse(s, nullptr, false);
    } catch (...) {
        return json(json::value_t::discarded);
    }
}

json Parse(const std::vector<uint8_t>& raw) {
    try {
        return json::parse(raw.begin(), raw.end(), nullptr, false);
    } catch (...) {
        return json(json::value_t::discarded);
    }
}

bool Flag(const json& j, const char* key, bool def) {
    auto it = j.find(key);
    return it != j.end() && it->is_boolean() ? it->get<bool>() : def;
}

long long Whole(const json& j, const char* key, long long def) {
    auto it = j.find(key);
    return it != j.end() && it->is_number_integer() ? it->get<long long>() : def;
}

float Num(const json& v, float def) {
    if (!v.is_number()) return def;
    float x = v.get<float>();
    return std::isfinite(x) ? x : def;
}

std::string Str(const json& v, size_t max = 4096) {
    if (!v.is_string()) return {};
    std::string s = v.get<std::string>();
    if (s.size() > max) {
        size_t n = max;
        while (n > 0 && ((unsigned char)s[n] & 0xC0) == 0x80) --n;
        s.resize(n);
    }
    return s;
}

std::string Str(const json& o, const char* key, size_t max) {
    auto it = o.find(key);
    return it == o.end() ? std::string() : Str(*it, max);
}

std::wstring Wide(const std::string& s) {
    try {
        std::u8string u;
        u.reserve(s.size());
        for (char c : s) u.push_back((char8_t)c);
        return std::filesystem::path(u).wstring();
    } catch (...) {
        return {};
    }
}

void FreeTex(uint64_t& tex) {
    if (tex && textures.free) textures.free(tex);
    tex = 0;
}

uint64_t MakeTex(const uint8_t* rgba, int w, int h, bool mips) {
    if (!textures.make || !rgba || w <= 0 || h <= 0) return 0;
    try {
        return textures.make(rgba, w, h, mips);
    } catch (...) {
        return 0;
    }
}

template <class T>
bool Done(std::future<T>& f) {
    return f.valid() && f.wait_for(std::chrono::seconds(0)) == std::future_status::ready;
}

template <class T>
bool Take(std::future<T>& f, T& out) {
    try {
        out = f.get();
        return true;
    } catch (...) {
        return false;
    }
}

}

void SetTextures(Textures t) { textures = std::move(t); }

Game::Game(core::Model& model, const wchar_t* name, const wchar_t* name2) : m(model), exe(name ? name : L""), exe2(name2 ? name2 : L"") {
    seq = (long long)flink::Now();
    for (core::Feature& f : m.features)
        f.apply = [this](core::Feature& x) {
            if (!linked) return;
            uint64_t now = flink::Now();
            if (x.kind == core::Kind::Slider) {
                sliders[x.id].first = now;
                return;
            }
            if (x.kind != core::Kind::Toggle && own && Asks(x)) {
                std::string id = x.id;
                own->Ask(x.label + "?", x.hint, x.actionLabel.empty() ? std::string("Yes") : x.actionLabel, [this, id] {
                    core::Feature* f = m.find(id);
                    if (f && linked && f->available && !f->building) Queue(*f, "run", flink::Now());
                });
                return;
            }
            Queue(x, x.kind == core::Kind::Toggle ? "on" : "run", now);
        };
    m.allOff = [this](bool on) { AllOff(on); };
    m.clearAll = [this] { ClearAll(); };
    Offline(0);
}

void Game::AskFirst(const std::string& toggle, std::vector<std::string> ids) {
    askToggle = toggle;
    askIds = std::move(ids);
}

bool Game::Asks(const core::Feature& f) const { return AsksId(f.id); }

bool Game::AsksId(const std::string& key) const {
    if (askToggle.empty() || m.inGameMenu) return false;
    const core::Feature* t = m.find(askToggle);
    if (!t || !t->on) return false;
    for (const std::string& id : askIds) {
        if (id.empty()) continue;
        if (id.back() == '*' ? key.compare(0, id.size() - 1, id, 0, id.size() - 1) == 0 : key == id) return true;
    }
    return false;
}

bool Game::Waiting() const { return linked && beat && flink::Now() > beat + 3000; }

void Game::Unload() {
    if (CanUnload()) Send({{"op", "unload"}});
}

long long Game::Send(json c) {
    if (!linked) return 0;
    c["s"] = ++seq;
    outbox.push_back(c.dump(-1, ' ', false, json::error_handler_t::replace));
    while (outbox.size() > 200) outbox.pop_front();
    return seq;
}

void Game::Queue(core::Feature& f, const char* op, uint64_t now) {
    json c = {{"id", f.id}, {"op", op}};
    if (f.kind == core::Kind::Toggle) c["v"] = f.on;
    else if (f.kind == core::Kind::Slider) c["v"] = f.value;
    else c["in"] = f.inputs;
    long long s = Send(std::move(c));
    if (s && (f.kind == core::Kind::Toggle || f.kind == core::Kind::Slider)) pending[f.id] = {s, now, f.on};
}

void Game::AllOff(bool on) {
    long long s = Send({{"op", "alloff"}, {"v", on}});
    if (!s) return;
    uint64_t now = flink::Now();
    m.unselected = on;
    offSeq = s;
    offAt = now;
    for (core::Feature& f : m.features) {
        if (!f.counts || (f.kind != core::Kind::Toggle && f.kind != core::Kind::Slider)) continue;
        sliders.erase(f.id);
        if (!on) {
            pending.erase(f.id);
            continue;
        }
        if (f.kind == core::Kind::Toggle) f.on = false;
        else f.value = f.def;
        pending[f.id] = {s, now, false};
    }
}

void Game::ClearAll() {
    long long s = Send({{"op", "clearall"}});
    if (!s) return;
    uint64_t now = flink::Now();
    m.unselected = false;
    m.heldCount = 0;
    offSeq = s;
    offAt = now;
    for (core::Feature& f : m.features) {
        if (!f.counts || (f.kind != core::Kind::Toggle && f.kind != core::Kind::Slider)) continue;
        sliders.erase(f.id);
        if (f.kind == core::Kind::Toggle) f.on = false;
        else f.value = f.def;
        pending[f.id] = {s, now, false};
    }
}

void Game::Drop() {
    pending.clear();
    offAt = 0;
    sliders.clear();
    outbox.clear();
    state.clear();
    ack = 0;
    beat = 0;
    fresh = false;
    DropPages();
}

void Game::DropPages() {
    ++epoch;
    FreeTex(mapPic.tex);
    mapPic = Pic();
    FreeTex(sheetPic.tex);
    sheetPic = Pic();
    sheetIndex = -1;
    FreeTex(imgTex);
    imgW = imgH = 0;
    imgRetry = 0;
    imgKey.clear();
    imgWant.clear();
    FreeTex(iconTex);
    iconRetry = 0;
    atlasRetry = 0;
    atlasWant = atlasLoaded = 0;
    atlasW = atlasH = 0;
    atlasRects.clear();
    iconKey.clear();
    iconWant.clear();
    iconFolder.clear();
    if (saved) {
        m.items = std::move(orig.items);
        m.worldItems = std::move(orig.worldItems);
        m.creatureItems = std::move(orig.creatureItems);
        m.categories = std::move(orig.categories);
        m.worldCategories = std::move(orig.worldCategories);
        m.creatureCategories = std::move(orig.creatureCategories);
        m.itemMax = orig.itemMax;
        m.itemIds = orig.itemIds;
        m.duplicateButton = orig.duplicateButton;
        m.itemNote = orig.itemNote;
        m.mapDrawn = orig.mapDrawn;
        m.places = std::move(orig.places);
        m.mapWords = std::move(orig.mapWords);
        m.mapSheets = std::move(orig.mapSheets);
        m.sheetKinds = std::move(orig.sheetKinds);
        m.sheetSpots = std::move(orig.sheetSpots);
        m.adaptations = std::move(orig.adaptations);
        m.lists = std::move(orig.lists);
        m.localBases = std::move(orig.localBases);
        m.progressStats = std::move(orig.progressStats);
        for (int k = 0; k < 4; ++k) m.progress[k] = std::move(orig.progress[k]);
        m.progressStage = std::move(orig.progressStage);
        m.progressLoaded = orig.progressLoaded;
        m.ghostActive = orig.ghostActive;
        m.ghostName = std::move(orig.ghostName);
        m.iconTexture = orig.iconTexture;
        m.icons = std::move(orig.icons);
        orig = Saved();
        saved = false;
    }
    m.spawn = nullptr;
    m.spawnWorld = nullptr;
    m.spawnCreature = nullptr;
    m.buyItem = nullptr;
    m.buyAll = nullptr;
    m.addAllResources = nullptr;
    m.duplicateHeld = nullptr;
    m.giveLoadout = nullptr;
    m.teleport = nullptr;
    m.undoTeleport = nullptr;
    m.mapScan = nullptr;
    m.setAdaptation = nullptr;
    m.saveBase = nullptr;
    m.previewBase = nullptr;
    m.placeBase = nullptr;
    m.deleteBase = nullptr;
    m.confirmGhost = nullptr;
    m.cancelGhost = nullptr;
    m.progressAction = nullptr;
    m.markers.clear();
    m.mapTexture = 0;
    m.mapImageTexture = 0;
    m.mapImageW = m.mapImageH = 0;
    m.mapMinX = m.mapMinY = m.mapMaxX = m.mapMaxY = 0;
    m.mapPhotos = 0;
    m.canUndoTeleport = false;
    m.askTeleport = false;
    m.mapScanning = false;
    m.mapScanProgress = 0;
    m.mapScanText.clear();
    m.mapSheetHere = m.mapSpotHere = -1;
    bounds = Bounds();
    sheetsOk = false;
    pages = false;
    dir.clear();
    catGen = mkGen = prGen = 0;
    catRetry = mkRetry = prRetry = picRetry = 0;
    viewMap = viewAdapt = viewLegit = false;
    viewSheet = -1;
    viewSent = 0;
}

void Game::Offline(int next) {
    mode = next;
    const char* why = next == 0   ? "Start the game and press Inject to use this here"
                      : next == 1 ? "Waiting for the menu in the game to start\xe2\x80\xa6"
                                  : "Restart the game to use this here, or use the menu in the game";
    for (core::Feature& f : m.features) {
        f.available = false;
        f.missing = why;
        if (f.counts && f.kind == core::Kind::Toggle) f.on = false;
        if (f.counts && f.kind == core::Kind::Slider) f.value = f.def;
    }
    m.inWorld = false;
    m.unselected = false;
    m.heldCount = 0;
    unloadable = false;
    m.session = core::Session::Solo;
    m.guestCheats = false;
    m.legit = false;
    Drop();
}

void Game::Save() {
    if (saved) return;
    orig.items = m.items;
    orig.worldItems = m.worldItems;
    orig.creatureItems = m.creatureItems;
    orig.categories = m.categories;
    orig.worldCategories = m.worldCategories;
    orig.creatureCategories = m.creatureCategories;
    orig.itemMax = m.itemMax;
    orig.itemIds = m.itemIds;
    orig.duplicateButton = m.duplicateButton;
    orig.itemNote = m.itemNote;
    orig.mapDrawn = m.mapDrawn;
    orig.places = m.places;
    orig.mapWords = m.mapWords;
    orig.mapSheets = m.mapSheets;
    orig.sheetKinds = m.sheetKinds;
    orig.sheetSpots = m.sheetSpots;
    orig.adaptations = m.adaptations;
    orig.lists = m.lists;
    orig.localBases = m.localBases;
    orig.progressStats = m.progressStats;
    for (int k = 0; k < 4; ++k) orig.progress[k] = m.progress[k];
    orig.progressStage = m.progressStage;
    orig.progressLoaded = m.progressLoaded;
    orig.ghostActive = m.ghostActive;
    orig.ghostName = m.ghostName;
    orig.iconTexture = m.iconTexture;
    orig.icons = m.icons;
    saved = true;
}

void Game::Catalog(const json& c) {
    auto fill = [&](const json& arr, std::vector<core::Item>& out) {
        out.clear();
        if (!arr.is_array()) return;
        for (const json& e : arr) {
            if (out.size() >= kListMax) break;
            if (!e.is_array() || e.size() < 4 || !e[0].is_string() || !e[1].is_string() || !e[2].is_string()) continue;
            core::Item x;
            x.id = Str(e[0], 256);
            x.name = Str(e[1], 256);
            x.category = Str(e[2], 256);
            x.hidden = e[3].is_boolean() && e[3].get<bool>();
            if (e.size() > 4 && e[4].is_string()) x.desc = Str(e[4], 1024);
            if (!x.id.empty()) out.push_back(std::move(x));
        }
    };
    auto items = [&](const char* key, std::vector<core::Item>& out) {
        auto it = c.find(key);
        if (it == c.end()) out.clear();
        else fill(*it, out);
    };
    auto words = [&](const json& arr, std::vector<std::string>& out) {
        out.clear();
        if (!arr.is_array()) return;
        for (const json& e : arr)
            if (e.is_string() && out.size() < 256) out.push_back(Str(e, 256));
    };
    auto strings = [&](const char* key, std::vector<std::string>& out) {
        auto it = c.find(key);
        if (it == c.end()) out.clear();
        else words(*it, out);
    };
    items("it", m.items);
    strings("ic", m.categories);
    items("wi", m.worldItems);
    strings("wc", m.worldCategories);
    items("ci", m.creatureItems);
    strings("cc", m.creatureCategories);
    bool has[20] = {};
    auto hs = c.find("has");
    if (hs != c.end() && hs->is_array())
        for (size_t i = 0; i < 20 && i < hs->size(); ++i) has[i] = (*hs)[i].is_boolean() && (*hs)[i].get<bool>();
    m.itemMax = (int)std::clamp<long long>(Whole(c, "max", 0), 0, 999);
    m.itemIds = Flag(c, "ids", true);
    m.duplicateButton = Flag(c, "dup", true);
    m.itemNote = Flag(c, "note", true);
    auto give = [this](int list) {
        return std::function<void(const core::Item&, int)>([this, list](const core::Item& it, int n) {
            Send({{"op", "give"}, {"l", list}, {"id", it.id}, {"n", n}});
        });
    };
    m.spawn = has[0] ? give(0) : nullptr;
    m.spawnWorld = has[1] ? give(1) : nullptr;
    m.spawnCreature = has[2] ? give(2) : nullptr;
    m.addAllResources = has[3] ? std::function<void()>([this] { Send({{"op", "allres"}}); }) : nullptr;
    m.duplicateHeld = has[4] ? std::function<void()>([this] { Send({{"op", "dupe"}}); }) : nullptr;
    m.giveLoadout = has[5] ? std::function<void()>([this] {
        json list = json::array();
        for (const auto& e : m.loadout) {
            if (list.size() >= 200) break;
            list.push_back(json::array({e.first, e.second}));
        }
        Send({{"op", "loadout"}, {"items", list}});
    })
                           : nullptr;
    m.teleport = has[6] ? std::function<void(float, float, float, bool)>([this](float x, float y, float z, bool useZ) {
        if (!std::isfinite(x) || !std::isfinite(y) || !std::isfinite(z)) return;
        Send({{"op", "tp"}, {"x", x}, {"y", y}, {"z", z}, {"uz", useZ}, {"name", m.teleportName}});
    })
                        : nullptr;
    m.undoTeleport = has[7] ? std::function<void()>([this] { Send({{"op", "undo"}}); }) : nullptr;
    m.mapScan = has[8] ? std::function<void(bool)>([this](bool on) { Send({{"op", "scan"}, {"on", on}}); }) : nullptr;
    m.setAdaptation = has[9] ? std::function<void(int, bool)>([this](int i, bool on) {
        if (i < 0 || i >= (int)m.adaptations.size()) return;
        std::string id = m.adaptations[(size_t)i].id;
        long long s = Send({{"op", "adapt"}, {"id", id}, {"on", on}});
        if (s) pending["\x01" + id] = {s, flink::Now(), on};
    })
                             : nullptr;
    sheetsOk = has[10];
    auto base = [this](const char* what) {
        return std::function<void(const core::BaseInfo&)>([this, what](const core::BaseInfo& b) {
            Send({{"op", "base"}, {"do", what}, {"f", b.file}});
        });
    };
    m.saveBase = has[11] ? std::function<void(const std::string&)>([this](const std::string& name) {
        Send({{"op", "base"}, {"do", "save"}, {"name", name}});
    })
                         : nullptr;
    m.previewBase = has[12] ? base("preview") : nullptr;
    m.placeBase = has[13] ? base("place") : nullptr;
    m.deleteBase = has[14] ? base("delete") : nullptr;
    m.confirmGhost = has[15] ? std::function<void()>([this] { Send({{"op", "base"}, {"do", "confirm"}}); }) : nullptr;
    m.cancelGhost = has[16] ? std::function<void()>([this] { Send({{"op", "base"}, {"do", "cancel"}}); }) : nullptr;
    m.progressAction = has[17] ? std::function<void(int, const core::ProgressEntry&)>([this](int kind, const core::ProgressEntry& e) {
        json c = {{"op", "prog"}, {"k", kind}, {"id", e.id}, {"name", e.name}};
        if (e.hasPos) {
            c["x"] = e.x;
            c["y"] = e.y;
            c["z"] = e.z;
        }
        Send(std::move(c));
    })
                               : nullptr;
    m.buyItem = has[18] ? std::function<void(const core::Item&, int)>([this](const core::Item& it, int n) {
        Send({{"op", "buy"}, {"id", it.id}, {"n", n}});
    })
                        : nullptr;
    m.buyAll = has[19] ? std::function<void(int)>([this](int n) { Send({{"op", "buyall"}, {"n", n}}); }) : nullptr;

    m.places.clear();
    auto pl = c.find("pl");
    if (pl != c.end() && pl->is_array())
        for (const json& e : *pl) {
            if (m.places.size() >= kListMax) break;
            if (!e.is_array() || e.size() < 5 || !e[1].is_number() || !e[2].is_number() || !e[3].is_number()) continue;
            core::Location l;
            l.name = Str(e[0], 256);
            l.x = Num(e[1], 0);
            l.y = Num(e[2], 0);
            l.z = Num(e[3], 0);
            l.icon = Glyph(e[4]);
            m.places.push_back(std::move(l));
        }
    auto w = c.find("w");
    if (w != c.end() && w->is_array() && w->size() >= 11) {
        core::MapWords& mw = m.mapWords;
        for (int i = 0; i < 4; ++i) mw.chips[i] = Str((*w)[i], 64);
        mw.empty = Str((*w)[4], 256);
        mw.photos = Str((*w)[5], 256);
        mw.photosMore = Str((*w)[6], 256);
        mw.scanButton = Str((*w)[7], 128);
        mw.scanTitle = Str((*w)[8], 128);
        mw.scanBody = Str((*w)[9], 1024);
        mw.search = Str((*w)[10], 128);
    }
    m.mapSheets.clear();
    m.sheetKinds.clear();
    m.sheetSpots.clear();
    if (sheetsOk) {
        auto sh = c.find("sh");
        if (sh != c.end() && sh->is_array())
            for (const json& e : *sh) {
                if (m.mapSheets.size() >= 256) break;
                if (!e.is_array() || e.size() < 3) continue;
                core::MapSheet s;
                s.name = Str(e[0], 256);
                s.note = Str(e[1], 256);
                s.dlc = e[2].is_boolean() && e[2].get<bool>();
                m.mapSheets.push_back(std::move(s));
            }
        auto sk = c.find("sk");
        if (sk != c.end() && sk->is_array())
            for (const json& e : *sk) {
                if (m.sheetKinds.size() >= 8) break;
                if (!e.is_array() || e.size() < 5) continue;
                core::SheetKind k;
                k.name = Str(e[0], 128);
                k.icon = Glyph(e[1]);
                k.r = (unsigned char)std::clamp<long long>(e[2].is_number_integer() ? e[2].get<long long>() : 255, 0, 255);
                k.g = (unsigned char)std::clamp<long long>(e[3].is_number_integer() ? e[3].get<long long>() : 255, 0, 255);
                k.b = (unsigned char)std::clamp<long long>(e[4].is_number_integer() ? e[4].get<long long>() : 255, 0, 255);
                m.sheetKinds.push_back(std::move(k));
            }
        auto sp = c.find("sp");
        if (sp != c.end() && sp->is_array())
            for (const json& e : *sp) {
                if (m.sheetSpots.size() >= kListMax) break;
                if (!e.is_array() || e.size() < 6 || !e[0].is_number_integer() || !e[1].is_number_integer()) continue;
                core::SheetSpot s;
                s.sheet = (int)std::clamp<long long>(e[0].get<long long>(), -1, 1 << 20);
                s.kind = (int)std::clamp<long long>(e[1].get<long long>(), -1, 1 << 20);
                if (s.sheet < 0 || s.sheet >= (int)m.mapSheets.size() || s.kind < 0 || s.kind >= (int)m.sheetKinds.size()) continue;
                s.name = Str(e[2], 256);
                s.note = Str(e[3], 1024);
                s.u = std::clamp(Num(e[4], 0.5f), 0.0f, 1.0f);
                s.v = std::clamp(Num(e[5], 0.5f), 0.0f, 1.0f);
                m.sheetSpots.push_back(std::move(s));
            }
    }
    if (sheetIndex >= 0 && sheetIndex < (int)m.mapSheets.size() && sheetPic.tex) {
        core::MapSheet& s = m.mapSheets[sheetIndex];
        s.texture = sheetPic.tex;
        s.w = sheetPic.w;
        s.h = sheetPic.h;
    } else {
        FreeTex(sheetPic.tex);
        sheetPic = Pic();
        sheetIndex = -1;
    }
    std::vector<core::Adaptation> old = std::move(m.adaptations);
    m.adaptations.clear();
    auto ad = c.find("ad");
    if (ad != c.end() && ad->is_array())
        for (const json& e : *ad) {
            if (m.adaptations.size() >= 512) break;
            if (!e.is_array() || e.size() < 3) continue;
            core::Adaptation a;
            a.id = Str(e[0], 128);
            a.name = Str(e[1], 256);
            a.hint = Str(e[2], 512);
            for (const core::Adaptation& o : old)
                if (o.id == a.id) a.on = o.on;
            m.adaptations.push_back(std::move(a));
        }
    m.lists.clear();
    auto ls = c.find("ls");
    if (ls != c.end() && ls->is_array())
        for (const json& e : *ls) {
            if (m.lists.size() >= 32) break;
            if (!e.is_array() || e.size() < 9 || !e[0].is_string()) continue;
            core::ListPage lp;
            lp.page = Str(e[0], 128);
            if (lp.page.empty()) continue;
            lp.action = Str(e[1], 64);
            if (lp.action.empty()) lp.action = "Go";
            lp.icon = Glyph(e[2]);
            lp.rowIcon = Glyph(e[3]);
            lp.empty = Str(e[4], 256);
            lp.maxAmount = (int)std::clamp<long long>(e[5].is_number_integer() ? e[5].get<long long>() : 1, 1, 999);
            lp.guarded = e[6].is_boolean() && e[6].get<bool>();
            fill(e[7], lp.items);
            words(e[8], lp.categories);
            std::string page = lp.page, action = lp.action;
            lp.run = [this, page, action](const core::Item& it, int n) {
                json cmd = {{"op", "list"}, {"page", page}, {"id", it.id}, {"n", n}};
                if (own && AsksId(page)) {
                    own->Ask(action + " " + it.name + "?", it.desc, action, [this, cmd] {
                        if (linked) Send(cmd);
                    });
                    return;
                }
                Send(std::move(cmd));
            };
            m.lists.push_back(std::move(lp));
        }
    dir = Str(c, "dir", 1024);
    auto ic = c.find("icons");
    if (ic != c.end() && ic->is_string() && !ic->get_ref<const std::string&>().empty()) {
        iconFolder = Wide(Str(*ic, 1024));
        iconWant = Str(*ic, 1024) + "#" + std::to_string(Whole(c, "ig", 0));
    }
    atlasWant = 0;
    auto at = c.find("atlas");
    if (at != c.end() && at->is_object()) {
        long long g = Whole(*at, "g", 0), w = Whole(*at, "w", 0), h = Whole(*at, "h", 0);
        auto r = at->find("r");
        if (g > 0 && w > 0 && h > 0 && w <= kPicSide && h <= kPicSide && r != at->end() && r->is_object()) {
            atlasRects.clear();
            for (const auto& [id, u] : r->items()) {
                if (atlasRects.size() >= kListMax) break;
                if (id.empty() || id.size() > 256 || !u.is_array() || u.size() < 4) continue;
                std::array<float, 4> q = {std::clamp(Num(u[0], 0), 0.0f, 1.0f), std::clamp(Num(u[1], 0), 0.0f, 1.0f),
                                          std::clamp(Num(u[2], 0), 0.0f, 1.0f), std::clamp(Num(u[3], 0), 0.0f, 1.0f)};
                atlasRects[id] = q;
            }
            atlasW = (int)w;
            atlasH = (int)h;
            if ((uint32_t)g == atlasLoaded) m.icons = atlasRects;
            atlasWant = (uint32_t)g;
        }
    }
}

void Game::Markers(const json& a) {
    core::Marker me;
    bool hasMe = false;
    for (const core::Marker& k : m.markers)
        if (k.type == core::MarkerType::Player) {
            me = k;
            hasMe = true;
            break;
        }
    m.markers.clear();
    if (hasMe) m.markers.push_back(me);
    for (const json& e : a) {
        if (m.markers.size() >= 20000) break;
        if (!e.is_array() || e.size() < 7 || !e[0].is_number_integer()) continue;
        int type = (int)std::clamp<long long>(e[0].get<long long>(), 0, 6);
        if (type == (int)core::MarkerType::Player) continue;
        core::Marker k;
        k.type = (core::MarkerType)type;
        k.name = Str(e[1], 256);
        k.x = Num(e[2], 0);
        k.y = Num(e[3], 0);
        k.z = Num(e[4], 0);
        k.yaw = Num(e[5], 0);
        k.icon = Glyph(e[6]);
        m.markers.push_back(std::move(k));
    }
}

void Game::Progress(const json& p) {
    m.progressLoaded = Flag(p, "ld", false);
    m.progressStage = Str(p, "sg", 256);
    m.progressStats.clear();
    auto st = p.find("st");
    if (st != p.end() && st->is_array())
        for (const json& e : *st) {
            if (m.progressStats.size() >= 16) break;
            if (!e.is_array() || e.size() < 3 || !e[1].is_number_integer() || !e[2].is_number_integer()) continue;
            core::ProgressStat s;
            s.name = Str(e[0], 128);
            s.done = (int)std::clamp<long long>(e[1].get<long long>(), 0, 1 << 24);
            s.total = (int)std::clamp<long long>(e[2].get<long long>(), 0, 1 << 24);
            m.progressStats.push_back(std::move(s));
        }
    auto ls = p.find("l");
    for (int k = 0; k < 4; ++k) {
        std::vector<core::ProgressEntry>& out = m.progress[k];
        out.clear();
        if (ls == p.end() || !ls->is_array() || (size_t)k >= ls->size() || !(*ls)[k].is_array()) continue;
        for (const json& e : (*ls)[k]) {
            if (out.size() >= 20000) break;
            if (!e.is_array() || e.size() < 10) continue;
            core::ProgressEntry x;
            x.id = Str(e[0], 256);
            x.name = Str(e[1], 256);
            x.detail = Str(e[2], 512);
            x.icon = Str(e[3], 256);
            x.done = e[4].is_boolean() && e[4].get<bool>();
            x.hasPos = e[5].is_boolean() && e[5].get<bool>();
            x.x = Num(e[6], 0);
            x.y = Num(e[7], 0);
            x.z = Num(e[8], 0);
            x.order = e[9].is_number_integer() ? (int)std::clamp<long long>(e[9].get<long long>(), -(1LL << 30), 1LL << 30) : 0;
            out.push_back(std::move(x));
        }
    }
}

bool Game::Picture(char kind, uint32_t gen, int w, int h, Pic& out) {
    if (w <= 0 || h <= 0 || w > kPicSide || h > kPicSide) return false;
    std::vector<uint8_t> raw;
    uint32_t bw = 0, bh = 0;
    if (!flink::ReadBlob(client.Pid(), kind, gen, raw, bw, bh, (size_t)kPicSide * kPicSide * 4)) return false;
    if ((int)bw != w || (int)bh != h || raw.size() != (size_t)w * (size_t)h * 4) return false;
    uint64_t tex = MakeTex(raw.data(), w, h, true);
    if (!tex) return false;
    out.tex = tex;
    out.gen = gen;
    out.w = w;
    out.h = h;
    return true;
}

void Game::PumpJobs(uint64_t now) {
    if (Done(imgJob)) {
        Image r;
        bool got = Take(imgJob, r);
        bool current = imgEpoch == epoch && pages && saved && imgKey == imgWant;
        bool ok = false;
        if (got && current && r.w > 0 && r.h > 0 && r.rgba.size() == (size_t)r.w * (size_t)r.h * 4) {
            uint64_t t = MakeTex(r.rgba.data(), r.w, r.h, true);
            if (t) {
                bool shown = m.mapImageTexture != 0;
                FreeTex(imgTex);
                imgTex = t;
                imgW = r.w;
                imgH = r.h;
                if (shown) {
                    m.mapImageTexture = imgTex;
                    m.mapImageW = imgW;
                    m.mapImageH = imgH;
                }
                ok = true;
            }
        }
        if (current && !ok) {
            imgKey.clear();
            imgRetry = now + 5000;
        }
    }
    if (Done(iconJob)) {
        ui::Atlas a;
        bool got = Take(iconJob, a);
        bool current = iconEpoch == epoch && pages && saved && iconKey == iconWant && !atlasWant;
        bool ok = false;
        if (got && current && !a.rects.empty() && a.width > 0 && a.height > 0 && a.width <= 16384 && a.height <= 16384 &&
            a.rgba.size() == (size_t)a.width * (size_t)a.height * 4) {
            uint64_t t = MakeTex(a.rgba.data(), a.width, a.height, false);
            if (t) {
                FreeTex(iconTex);
                iconTex = t;
                m.iconTexture = t;
                m.icons.clear();
                for (const auto& [id, r] : a.rects) m.icons[id] = {r.u0, r.v0, r.u1, r.v1};
                ok = true;
            }
        }
        if (current && !ok) {
            iconKey.clear();
            iconRetry = now + 10000;
        }
    }
    if (!pages || !saved) return;
    if (!imgJob.valid() && !imgWant.empty() && imgWant != imgKey && now >= imgRetry && !dir.empty()) {
        imgKey = imgWant;
        imgEpoch = epoch;
        std::wstring folder = Wide(dir);
        imgJob = std::async(std::launch::async, [folder] {
            Image r;
            try {
                if (folder.empty()) return r;
                for (const wchar_t* name : {L"\\map.png", L"\\map.jpg", L"\\map.jpeg"}) {
                    r = Image();
                    if (ui::LoadImageFile(folder + name, r.rgba, r.w, r.h)) return r;
                }
            } catch (...) {
            }
            return Image();
        });
    }
    if (!iconJob.valid() && !atlasWant && !iconWant.empty() && iconWant != iconKey && now >= iconRetry && !iconFolder.empty()) {
        iconKey = iconWant;
        iconEpoch = epoch;
        std::wstring folder = iconFolder;
        iconJob = std::async(std::launch::async, [folder] {
            try {
                return ui::BuildAtlas(folder, 64);
            } catch (...) {
                return ui::Atlas();
            }
        });
    }
}

void Game::Pages(const json& j, uint64_t now) {
    if (!j.contains("pg")) {
        if (pages) DropPages();
        return;
    }
    Save();
    pages = true;
    unsigned long pid = client.Pid();
    auto cat = j.find("cat");
    if (cat != j.end() && cat->is_array() && !cat->empty() && (*cat)[0].is_number_integer()) {
        uint32_t gen = (uint32_t)(*cat)[0].get<long long>();
        if (gen != catGen && now >= catRetry) {
            std::vector<uint8_t> raw;
            uint32_t w = 0, h = 0;
            if (flink::ReadBlob(pid, 'c', gen, raw, w, h, kJsonMax)) {
                catGen = gen;
                json c = Parse(raw);
                raw.clear();
                if (c.is_object()) Catalog(c);
            } else {
                catRetry = now + 400;
            }
        }
    }
    if (atlasWant && atlasWant != atlasLoaded && now >= atlasRetry) {
        std::vector<uint8_t> raw;
        uint32_t bw = 0, bh = 0;
        uint64_t t = 0;
        if (flink::ReadBlob(pid, 'a', atlasWant, raw, bw, bh, (size_t)kPicSide * kPicSide * 4) && (int)bw == atlasW && (int)bh == atlasH &&
            raw.size() == (size_t)atlasW * (size_t)atlasH * 4)
            t = MakeTex(raw.data(), atlasW, atlasH, false);
        if (t) {
            FreeTex(iconTex);
            iconTex = t;
            m.iconTexture = t;
            m.icons = atlasRects;
            atlasLoaded = atlasWant;
        } else {
            atlasRetry = now + 2000;
        }
    }
    auto ad = j.find("ad");
    if (ad != j.end() && ad->is_array())
        for (const json& e : *ad) {
            if (!e.is_array() || e.size() < 2 || !e[0].is_string() || !e[1].is_boolean()) continue;
            const std::string& id = e[0].get_ref<const std::string&>();
            bool on = e[1].get<bool>();
            for (core::Adaptation& a : m.adaptations) {
                if (a.id != id) continue;
                auto p = pending.find("\x01" + id);
                if (p != pending.end()) {
                    bool waiting = p->second.seq > ack || on != p->second.on;
                    if (waiting && now < p->second.at + kToggleHold) break;
                    pending.erase(p);
                }
                a.on = on;
                break;
            }
        }
    auto hub = j.find("hub");
    if (hub != j.end() && hub->is_object()) {
        auto bl = hub->find("b");
        if (bl != hub->end() && bl->is_array()) {
            m.localBases.clear();
            for (const json& e : *bl) {
                if (m.localBases.size() >= 500) break;
                if (!e.is_array() || e.size() < 4 || !e[0].is_string() || !e[3].is_string()) continue;
                core::BaseInfo b;
                b.name = Str(e[0], 256);
                b.date = Str(e[1], 64);
                b.pieces = e[2].is_number_integer() ? (int)std::clamp<long long>(e[2].get<long long>(), 0, 1 << 24) : 0;
                b.file = Str(e[3], 512);
                m.localBases.push_back(std::move(b));
            }
        }
        auto g = hub->find("g");
        if (g != hub->end() && g->is_array() && g->size() >= 2) {
            m.ghostActive = (*g)[0].is_boolean() && (*g)[0].get<bool>();
            m.ghostName = Str((*g)[1], 256);
        }
    }
    auto mp = j.find("mp");
    auto pr = j.find("pr");
    auto me = j.find("me");
    auto meIt = std::find_if(m.markers.begin(), m.markers.end(), [](const core::Marker& k) { return k.type == core::MarkerType::Player; });
    if (me != j.end() && me->is_array() && me->size() >= 4 && (*me)[0].is_number() && (*me)[1].is_number()) {
        if (meIt == m.markers.end()) {
            core::Marker k;
            k.type = core::MarkerType::Player;
            k.name = "You";
            m.markers.insert(m.markers.begin(), k);
            meIt = m.markers.begin();
        }
        meIt->x = Num((*me)[0], 0);
        meIt->y = Num((*me)[1], 0);
        meIt->z = Num((*me)[2], 0);
        meIt->yaw = Num((*me)[3], 0);
    } else if (meIt != m.markers.end() && ((mp != j.end() && mp->is_object()) || pr != j.end())) {
        m.markers.erase(meIt);
    }
    if (pr != j.end() && pr->is_number_integer()) {
        uint32_t gen = (uint32_t)pr->get<long long>();
        if (gen != prGen && now >= prRetry) {
            std::vector<uint8_t> raw;
            uint32_t w = 0, h = 0;
            if (flink::ReadBlob(pid, 'p', gen, raw, w, h, kJsonMax)) {
                prGen = gen;
                json p = Parse(raw);
                raw.clear();
                if (p.is_object()) Progress(p);
            } else {
                prRetry = now + 300;
            }
        }
    }
    if (mp == j.end() || !mp->is_object()) return;
    m.mapDrawn = Flag(*mp, "d", m.mapDrawn);
    m.mapPhotos = (int)std::clamp<long long>(Whole(*mp, "ph", 0), 0, 1 << 30);
    m.canUndoTeleport = Flag(*mp, "u", false);
    auto sc = mp->find("sc");
    if (sc != mp->end() && sc->is_array() && sc->size() >= 3) {
        m.mapScanning = (*sc)[0].is_boolean() && (*sc)[0].get<bool>();
        m.mapScanProgress = std::clamp(Num((*sc)[1], 0), 0.0f, 1.0f);
        m.mapScanText = Str((*sc)[2], 256);
    }
    auto here = mp->find("h");
    if (here != mp->end() && here->is_array() && here->size() >= 2 && (*here)[0].is_number_integer() && (*here)[1].is_number_integer()) {
        long long hs = (*here)[0].get<long long>(), hp = (*here)[1].get<long long>();
        m.mapSheetHere = hs >= 0 && hs < (long long)m.mapSheets.size() ? (int)hs : -1;
        m.mapSpotHere = hp >= 0 && hp < (long long)m.sheetSpots.size() ? (int)hp : -1;
    }
    Bounds sb;
    auto b = mp->find("b");
    if (b != mp->end() && b->is_array() && b->size() >= 4 && (*b)[0].is_number() && (*b)[1].is_number() && (*b)[2].is_number() &&
        (*b)[3].is_number()) {
        sb.x0 = Num((*b)[0], 0);
        sb.y0 = Num((*b)[1], 0);
        sb.x1 = Num((*b)[2], 0);
        sb.y1 = Num((*b)[3], 0);
        sb.ok = sb.x1 > sb.x0 && sb.y1 > sb.y0;
    }
    auto img = mp->find("img");
    if (img != mp->end() && img->is_array() && img->size() >= 3 && !dir.empty()) {
        long long g = (*img)[2].is_number_integer() ? (*img)[2].get<long long>() : 0;
        imgWant = dir + "|" + std::to_string(g);
        m.mapImageTexture = imgTex;
        m.mapImageW = imgTex ? imgW : 0;
        m.mapImageH = imgTex ? imgH : 0;
    } else {
        m.mapImageTexture = 0;
        m.mapImageW = m.mapImageH = 0;
    }
    auto mk = j.find("mk");
    if (mk != j.end() && mk->is_number_integer()) {
        uint32_t gen = (uint32_t)mk->get<long long>();
        if (gen != mkGen && now >= mkRetry) {
            std::vector<uint8_t> raw;
            uint32_t w = 0, h = 0;
            if (flink::ReadBlob(pid, 'k', gen, raw, w, h, kJsonMax)) {
                mkGen = gen;
                json a = Parse(raw);
                raw.clear();
                if (a.is_array()) Markers(a);
            } else {
                mkRetry = now + 300;
            }
        }
    }
    auto pm = j.find("pm");
    if (pm != j.end() && pm->is_array() && pm->size() >= 3 && (*pm)[0].is_number_integer() && (*pm)[1].is_number_integer() &&
        (*pm)[2].is_number_integer()) {
        uint32_t gen = (uint32_t)(*pm)[0].get<long long>();
        if (gen != mapPic.gen && now >= picRetry) {
            Pic p;
            if (Picture('m', gen, (int)(*pm)[1].get<long long>(), (int)(*pm)[2].get<long long>(), p)) {
                FreeTex(mapPic.tex);
                mapPic = p;
                bounds = sb;
                picRetry = now + 500;
            } else {
                picRetry = now + 2000;
            }
        }
        if (gen == mapPic.gen && sb.ok) bounds = sb;
    } else if (mapPic.tex) {
        FreeTex(mapPic.tex);
        mapPic = Pic();
        bounds = Bounds();
    }
    if (mapPic.tex && bounds.ok) {
        m.mapMinX = bounds.x0;
        m.mapMinY = bounds.y0;
        m.mapMaxX = bounds.x1;
        m.mapMaxY = bounds.y1;
        m.mapTexture = mapPic.tex;
    } else {
        m.mapTexture = 0;
    }
    auto ps = j.find("ps");
    if (ps != j.end() && ps->is_array() && ps->size() >= 4 && (*ps)[0].is_number_integer() && (*ps)[1].is_number_integer() &&
        (*ps)[2].is_number_integer() && (*ps)[3].is_number_integer()) {
        long long idx = (*ps)[0].get<long long>();
        uint32_t gen = (uint32_t)(*ps)[1].get<long long>();
        if (idx >= 0 && idx < (long long)m.mapSheets.size() && gen != sheetPic.gen) {
            Pic p;
            if (Picture('s', gen, (int)(*ps)[2].get<long long>(), (int)(*ps)[3].get<long long>(), p)) {
                if (sheetIndex >= 0 && sheetIndex < (int)m.mapSheets.size()) {
                    m.mapSheets[sheetIndex].texture = 0;
                    m.mapSheets[sheetIndex].w = m.mapSheets[sheetIndex].h = 0;
                }
                FreeTex(sheetPic.tex);
                sheetPic = p;
                sheetIndex = (int)idx;
                core::MapSheet& s = m.mapSheets[sheetIndex];
                s.texture = p.tex;
                s.w = p.w;
                s.h = p.h;
                s.failed = false;
            } else {
                sheetPic.gen = gen;
                if (idx != sheetIndex) m.mapSheets[(size_t)idx].failed = true;
            }
        }
    }
    auto pf = j.find("pf");
    if (pf != j.end() && pf->is_array())
        for (const json& e : *pf)
            if (e.is_number_integer()) {
                long long idx = e.get<long long>();
                if (idx >= 0 && idx < (long long)m.mapSheets.size() && idx != sheetIndex) m.mapSheets[(size_t)idx].failed = true;
            }
}

void Game::Mirror(uint64_t now) {
    mirrored = now;
    json j = Parse(state);
    if (!j.is_object()) return;
    ack = std::max(ack, Whole(j, "ack", 0));
    if (fresh) {
        fresh = false;
        seq = std::max(seq, ack);
    }
    bool pg = j.contains("pg");
    m.inWorld = Flag(j, "world", false);
    unloadable = Flag(j, "ul", false);
    m.session = (core::Session)std::clamp((int)Whole(j, "session", 0), 0, 2);
    m.guestCheats = Flag(j, "guest", false);
    m.legit = Flag(j, "legit", false);
    m.askTeleport = Flag(j, "at", false);
    m.legitTier = std::clamp((int)Whole(j, "tier", 0), 0, 3);
    auto off = j.find("off");
    bool held = off != j.end() && off->is_array() && off->size() == 2 && (*off)[0].is_boolean() && (*off)[1].is_number_integer();
    bool unselected = held && (*off)[0].get<bool>();
    if (!offAt || now >= offAt + kToggleHold || (offSeq <= ack && unselected == m.unselected)) {
        offAt = 0;
        m.unselected = unselected;
        m.heldCount = held ? std::clamp((*off)[1].get<int>(), 0, 10000) : 0;
    }
    auto fs = j.find("f");
    bool list = fs != j.end() && fs->is_object();
    for (core::Feature& f : m.features) {
        auto e = list ? fs->find(f.id) : j.end();
        if (!list || e == fs->end() || !e->is_array() || e->size() < 5) {
            f.available = false;
            f.missing = "Restart the game to use this here";
            continue;
        }
        const json& a = *e;
        f.building = a[3].is_boolean() && a[3].get<bool>();
        if (!f.page.empty() && !pg) {
            f.available = false;
            f.missing = m.inGameMenu ? "Open this in the menu in the game" : "Turn on Menu in the game in Settings to use this";
            continue;
        }
        f.available = a[2].is_boolean() && a[2].get<bool>();
        f.missing = a[4].is_string() ? a[4].get<std::string>() : std::string("Not available right now");
        bool on = a[0].is_boolean() && a[0].get<bool>();
        float v = a[1].is_number() ? a[1].get<float>() : f.value;
        if (sliders.count(f.id)) continue;
        auto p = pending.find(f.id);
        if (p != pending.end()) {
            bool waiting = p->second.seq > ack;
            if (f.kind == core::Kind::Toggle) waiting = waiting || on != p->second.on;
            uint64_t hold = f.kind == core::Kind::Toggle ? kToggleHold : kSliderHold;
            if (waiting && now < p->second.at + hold) continue;
            pending.erase(p);
        }
        if (f.kind == core::Kind::Toggle && a[0].is_boolean()) f.on = on;
        if (f.kind == core::Kind::Slider && std::isfinite(v)) f.value = v;
    }
    Pages(j, now);
}

void Game::Pump(bool injected, ui::Menu& own, ui::Menu& shown, bool visible) {
    try {
        Step(injected, own, shown, visible);
    } catch (...) {
    }
}

void Game::Step(bool injected, ui::Menu& own, ui::Menu& shown, bool visible) {
    uint64_t now = flink::Now();
    this->own = &own;
    PumpJobs(now);
    if (injected) seen = now;
    bool running = injected || (seen && now < seen + kGrace);
    if (!running) {
        if (client.Connected()) client.Close();
        since = 0;
        seen = 0;
        linked = false;
        if (mode != 0) Offline(0);
        own.remote = false;
        return;
    }
    if (!since) since = now;
    if (!client.Connected() && injected && now >= retry) {
        retry = now + 1000;
        unsigned long pid = flink::FindProcess(exe.c_str());
        if (!pid && !exe2.empty()) pid = flink::FindProcess(exe2.c_str());
        if (client.Connect(pid)) {
            Drop();
            fresh = true;
        }
    }
    if (client.Connected()) {
        if (linked && pages && !Waiting()) {
            bool page = visible && &shown == &own && !own.onHome;
            bool map = page && m.mapVisible;
            bool adapt = page && own.tab == core::Tab::Biomods && (bool)m.setAdaptation;
            bool legit = page && own.tab == core::Tab::Legit && (bool)m.progressAction;
            int sheet = map ? m.mapSheetShown : -1;
            bool want = map || adapt || legit;
            bool changed = map != viewMap || adapt != viewAdapt || legit != viewLegit || sheet != viewSheet;
            if (changed || (want && now >= viewSent + 1000)) {
                if (want || viewMap || viewAdapt || viewLegit) {
                    outbox.erase(std::remove_if(outbox.begin(), outbox.end(),
                                                [](const std::string& s) { return s.find("\"op\":\"view\"") != std::string::npos; }),
                                 outbox.end());
                    Send({{"op", "view"}, {"map", map}, {"adapt", adapt}, {"legit", legit}, {"sheet", sheet}});
                }
                viewMap = map;
                viewAdapt = adapt;
                viewLegit = legit;
                viewSheet = sheet;
                viewSent = now;
            }
        }
        for (auto it = sliders.begin(); it != sliders.end();) {
            core::Feature* f = m.find(it->first);
            if (!f) {
                it = sliders.erase(it);
                continue;
            }
            bool settled = now >= it->second.first + 60;
            if (settled || now >= it->second.second + 100) {
                Queue(*f, "value", now);
                it->second.second = now;
            }
            if (settled) it = sliders.erase(it);
            else ++it;
        }
        std::string text;
        bool got = false;
        std::vector<std::string> events;
        uint64_t b = 0;
        int r = client.Swap(outbox, text, got, events, b);
        if (r < 0) {
            client.Close();
            linked = false;
        } else if (r > 0) {
            beat = b;
            if (got) {
                state = std::move(text);
                if (!linked) {
                    linked = true;
                    mode = 3;
                }
                Mirror(now);
            }
            for (const std::string& line : events) {
                json e = Parse(line);
                if (!e.is_object()) continue;
                auto t = e.find("t");
                auto i = e.find("i");
                if (t == e.end() || !t->is_string() || t->get<std::string>().empty()) continue;
                shown.Notify(t->get<std::string>(), Intern(i != e.end() && i->is_string() ? i->get<std::string>() : std::string()));
            }
        }
    } else {
        linked = false;
    }
    if (linked && !state.empty() && now >= mirrored + 500) Mirror(now);
    if (!linked) {
        int want = now < since + kStartWait ? 1 : 2;
        if (mode != want) Offline(want);
    }
    own.remote = linked;
}

}
