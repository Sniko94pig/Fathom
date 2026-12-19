#include "ui/menu.h"
#include <complex>
#include "ui/icons.h"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <initializer_list>

namespace ui {

using core::Feature;
using core::Kind;
using core::MarkerType;

namespace {

std::string Lower(std::string s) {
    for (char& c : s) c = (char)std::tolower((unsigned char)c);
    return s;
}

std::string FindText(const std::string& s) {
    std::string out;
    out.reserve(s.size());
    for (char ch : s) {
        unsigned char c = (unsigned char)ch;
        if (c == '\'' || c == '-') continue;
        if (c >= 0x80) out += ch;
        else if (std::isalnum(c)) out += (char)std::tolower(c);
        else out += ' ';
    }
    return out;
}

std::vector<std::string> FindWords(const std::string& s) {
    std::vector<std::string> out;
    std::string cur;
    for (char ch : FindText(s)) {
        if (ch != ' ') {
            cur += ch;
            continue;
        }
        if (!cur.empty()) out.push_back(cur);
        cur.clear();
    }
    if (!cur.empty()) out.push_back(cur);
    return out;
}

bool Finds(const std::vector<std::string>& words, const std::string& name) {
    if (words.empty()) return true;
    std::string t = FindText(name);
    for (const std::string& w : words)
        if (t.find(w) == std::string::npos) return false;
    return true;
}

void Empty(ImDrawList* dl, ImVec2 a, ImVec2 size, const char* icon, const char* text) {
    ImVec2 ts = Measure(T().regular, 12.5f, text);
    Icon(dl, ImVec2(a.x + size.x * 0.5f, a.y + size.y * 0.5f - S(16)), S(22), White(0.22f), icon);
    Text(dl, T().regular, 12.5f, ImVec2(a.x + (size.x - ts.x) * 0.5f, a.y + size.y * 0.5f + S(4)), White(0.42f), text);
}

void Panel(ImDrawList* dl, ImVec2 a, ImVec2 size) {
    dl->AddRectFilled(a, ImVec2(a.x + size.x, a.y + size.y), White(0.035f));
    dl->AddRectFilled(a, ImVec2(a.x + size.x, a.y + S(2)), White(0.09f));
}

void Label(ImDrawList* dl, ImVec2 pos, const char* text) {
    Text(dl, T().semibold, 10.5f, pos, White(0.42f), text);
}

const char* CategoryIcon(const std::string& c) {
    if (c == "Resources") return ICON_LAYERS;
    if (c == "Food") return ICON_BOX;
    if (c == "Healing") return ICON_HEART_PULSE;
    if (c == "Tools") return ICON_HAMMER;
    if (c == "Equipment") return ICON_SHIELD_CHECK;
    if (c == "Creatures" || c == "Passive") return ICON_WAVES;
    if (c == "Plants") return ICON_SPARKLES;
    if (c == "Vehicles") return ICON_SHIP;
    if (c == "Placeable gear") return ICON_ARCHIVE;
    if (c == "Hostile") return ICON_TRIANGLE_ALERT;
    if (c == "Leviathans") return ICON_ANCHOR;
    if (c == "Eggs") return ICON_CIRCLE;
    return ICON_PACKAGE;
}

const core::ListPage* FindList(const core::Model& m, const std::string& page) {
    for (const core::ListPage& lp : m.lists)
        if (lp.page == page) return &lp;
    return nullptr;
}

const char* GuessIcon(const std::string& name) {
    std::string n = Lower(name);
    auto has =[&](std::initializer_list<const char*> words) {
        for (const char* w : words)
            if (n.find(w) != std::string::npos) return true;
        return false;
    };
    if (has({"ice cave", "snow cave", "frozen"})) return PIC_CAVE_SNOW;
    if (has({"cave", "cavern", "grotto", "tunnel"})) return PIC_CAVE;
    if (has({"lifepod", "life pod", "escape pod"})) return PIC_LIFEPOD;
    if (has({"wreck", "aurora", "crash"})) return PIC_WRECK;
    if (has({"bunker"})) return PIC_BUNKER;
    if (has({"portal", " arch", "arches"})) return PIC_PORTAL;
    if (has({"precursor", "alien", "facility", "sanctuary", "temple", "cache"})) return PIC_ALIEN;
    if (has({"degasi", "habitat", "outpost", "base"})) return PIC_HABITAT;
    if (has({"black box"})) return PIC_BLACKBOX;
    if (has({"data box", "databox"})) return PIC_DATABOX;
    if (has({"signal"})) return PIC_SIGNAL;
    if (has({"beacon"})) return PIC_BEACON;
    if (has({"quartz", "crystal"})) return PIC_CRYSTAL;
    if (has({"terminal"})) return PIC_TERMINAL;
    if (has({"crate"})) return PIC_CRATE;
    if (has({"locker"})) return PIC_LOCKER;
    if (has({"chest"})) return PIC_CHEST;
    if (has({"mission"})) return PIC_MISSION;
    if (has({"waypoint"})) return PIC_PIN;
    if (has({"fast travel", "station"})) return PIC_FASTTRAVEL;
    if (has({"challenge"})) return PIC_GEM;
    if (has({"boss"})) return PIC_BOSS;
    if (has({"seamoth", "cyclops", "prawn", "exosuit", "tadpole", "seaglide", "submarine"})) return PIC_SUB;
    if (has({"golf cart", "vehicle", "truck"})) return PIC_CAR;
    if (has({"village"})) return PIC_HUTS;
    if (has({"camp"})) return PIC_TENT;
    if (has({"house", "home", "apartment"})) return PIC_HOUSE;
    if (has({"shop", "store"})) return PIC_SHOP;
    if (has({"island", "mountain", "volcano", "peak", "cliff"})) return PIC_MOUNTAIN;
    return nullptr;
}

const char* MarkerIcon(const core::Marker& k) {
    if (k.icon) return k.icon;
    if (const char* g = GuessIcon(k.name)) return g;
    switch (k.type) {
    case MarkerType::Vehicle: return PIC_SUB;
    case MarkerType::Base: return PIC_HABITAT;
    case MarkerType::Wreck: return PIC_SIGNAL;
    case MarkerType::DataBox: return PIC_DATABOX;
    case MarkerType::Beacon: return PIC_BEACON;
    case MarkerType::Place: return PIC_FLAG;
    default: return PIC_PIN;
    }
}

ImVec4 IconTint(const char* icon) {
    ImVec4 t(0.92f, 0.93f, 0.96f, 1.0f);
    PictoTint(icon, t);
    return t;
}

}

void Menu::Teleport(float x, float y, float z, bool useZ, const std::string& name) {
    if (!m.cheatsAllowed()) {
        Notify("Cheats are off: you are not the host", ICON_USERS);
        return;
    }
    if (!m.teleport) {
        Notify("Teleport is not available", ICON_LOCK);
        return;
    }
    auto go = [this, x, y, z, useZ, name] {
        if (!m.teleport) return;
        m.teleportName = name;
        m.teleport(x, y, z, useZ);
        if (!remote) Notify("Teleported to " + name, ICON_MAP_PIN);
    };
    if (m.askTeleport && !echo) {
        Ask("Teleport?", "Teleport to " + name + "?", "Teleport", go);
        return;
    }
    go();
}

void Menu::SpawnerPage() {
    ImVec2 o = ImGui::GetCursorScreenPos();
    ImVec2 av = ImGui::GetContentRegionAvail();
    static const char* seg[] = {"Spawner", "Map"};
    if (Segmented("seg", seg, 2, &spawnSub, o, S(200))) SetAnim(ImGui::GetID("subfade"), 0.0f);
    float fade = Ease(ImGui::GetID("subfade"), 1.0f, 14.0f, 1.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_Alpha, ImGui::GetStyle().Alpha * fade);
    ImVec2 b(o.x, o.y + S(52));
    if (spawnSub == 0) SpawnerView(b, av.x, av.y - S(52));
    else MapView(b, av.x, av.y - S(52));
    ImGui::PopStyleVar();
    ImGui::SetCursorScreenPos(o);
    ImGui::Dummy(av);
}

void Menu::ShopPage() {
    ImVec2 o = ImGui::GetCursorScreenPos();
    ImVec2 av = ImGui::GetContentRegionAvail();
    BrowserSpec sp;
    sp.items = &m.items;
    sp.categories = &m.categories;
    sp.key = "shop";
    sp.actionLabel = "Buy";
    sp.actionIcon = ICON_COOKIE;
    sp.doneVerb = "Bought";
    sp.action = m.buyItem;
    sp.guarded = true;
    sp.allLabel = "Buy %d of every unlocked";
    sp.allIcon = ICON_LAYERS;
    sp.all = m.buyAll;
    Browser(o, av.x, av.y, sp);
    ImGui::SetCursorScreenPos(o);
    ImGui::Dummy(av);
}

void Menu::SpawnerView(ImVec2 b, float W, float H) {
    BrowserSpec sp;
    sp.items = &m.items;
    sp.categories = &m.categories;
    sp.key = "spawner";
    sp.hiddenChip = "Show unreleased";
    sp.actionIcon = ICON_PACKAGE;
    sp.action = m.spawn;
    sp.addAll = true;
    sp.duplicate = true;
    Browser(b, W, H, sp);
}

void Menu::GuardedSpawn(std::function<void()> fn) {
    if (sessionBackup || !m.backupSaves || embedded) {
        if (fn) fn();
        return;
    }
    WithBackup([this, fn] {
        sessionBackup = true;
        if (fn) fn();
    });
}

void Menu::Browser(ImVec2 b, float W, float H, const BrowserSpec& sp) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    bool allowed = m.cheatsAllowed() && !sp.blocked;
    float rw = S(248), gap = S(16), lw = W - rw - gap;
    if (browserKey != sp.key) {
        browserKey = sp.key;
        search.clear();
        category = "All";
        selected = -1;
        showHidden = false;
    }
    static const std::vector<core::Item> none;
    static const std::vector<std::string> noCats;
    const std::vector<core::Item>& items = sp.items ? *sp.items : none;
    const std::vector<std::string>& cats = sp.categories ? *sp.categories : noCats;
    if (selected >= 0 && (selected >= (int)items.size() || items[selected].id != selectedId)) {
        int found = -1;
        for (int i = 0; i < (int)items.size(); ++i)
            if (items[i].id == selectedId) {
                found = i;
                break;
            }
        selected = found;
    }
    bool counted = sp.maxAmount > 1;
    auto act = [&](const core::Item& it, int n) {
        auto fn = sp.action;
        core::Item copy = it;
        std::string msg = std::string(sp.doneVerb) + " " + std::to_string(n) + " x " + it.name;
        const char* icon = sp.actionIcon ? sp.actionIcon : ICON_PACKAGE;
        bool loadout = std::string(sp.key) == "loadout";
        bool note = (m.itemNote || loadout) && (!remote || loadout);
        auto run = [this, fn, copy, n, msg, icon, note] {
            if (fn) fn(copy, n);
            if (note) Notify(msg, icon);
        };
        if (sp.guarded) GuardedSpawn(run);
        else run();
    };

    if (Input("search", &search, sp.searchHint, b, lw, ICON_SEARCH)) selected = -1;

    float cx = b.x, cy = b.y + S(48);
    auto chip = [&](const std::string& name) {
        float cw = ChipWidth(name.c_str());
        if (cx + cw > b.x + lw) {
            cx = b.x;
            cy += S(36);
        }
        if (Chip(name.c_str(), name.c_str(), ImVec2(cx, cy), category == name)) {
            category = name;
            selected = -1;
        }
        cx += cw + S(8);
    };
    chip("All");
    for (const std::string& c : cats) chip(c);
    bool anyHidden = false;
    for (const core::Item& it : items) anyHidden = anyHidden || it.hidden;
    if (sp.hiddenChip && anyHidden) {
        const char* lbl = sp.hiddenChip;
        float cw = ChipWidth(lbl);
        if (cx + cw > b.x + lw) {
            cx = b.x;
            cy += S(36);
        }
        if (Chip("unrel", lbl, ImVec2(cx, cy), showHidden)) {
            showHidden = !showHidden;
            selected = -1;
        }
    }

    std::string q = Lower(search);
    std::vector<int> rows;
    for (int i = 0; i < (int)items.size(); ++i) {
        const core::Item& it = items[i];
        if (it.hidden && !showHidden) continue;
        if (category != "All" && it.category != category) continue;
        if (!q.empty() && Lower(it.name).find(q) == std::string::npos && Lower(it.id).find(q) == std::string::npos) continue;
        rows.push_back(i);
    }

    ImVec2 lp(b.x, cy + S(40));
    ImVec2 ls(lw, b.y + H - lp.y);
    Panel(dl, lp, ls);
    if (rows.empty()) {
        Empty(dl, lp, ls, sp.rowIcon ? sp.rowIcon : ICON_PACKAGE,
              !items.empty()          ? (sp.emptyText ? "Nothing matches" : "No items match")
              : sp.emptyText          ? sp.emptyText
              : embedded && !remote ? "Start the game and press Inject to see the items here"
                                    : "The item list loads once you are in a save");
    } else {
        ImGui::SetCursorScreenPos(ImVec2(lp.x + S(6), lp.y + S(6)));
        ImGui::BeginChild("items", ImVec2(ls.x - S(12), ls.y - S(12)), 0, ImGuiWindowFlags_NoBackground);
        ImDrawList* cl = ImGui::GetWindowDrawList();
        float rh = S(36), rwid = ImGui::GetContentRegionAvail().x;
        ImGuiListClipper clip;
        clip.Begin((int)rows.size(), rh);
        while (clip.Step()) {
            for (int r = clip.DisplayStart; r < clip.DisplayEnd; ++r) {
                int idx = rows[r];
                const core::Item& it = items[idx];
                ImVec2 rp = ImGui::GetCursorScreenPos();
                ImGui::PushID(idx);
                if (ImGui::InvisibleButton("i", ImVec2(rwid, rh))) {
                    selected = idx;
                    selectedId = it.id;
                }
                bool hov = ImGui::IsItemHovered();
                if (hov && !it.desc.empty()) Tip(it.desc.c_str());
                if (hov && ImGui::IsMouseDoubleClicked(0) && sp.action && allowed) act(it, counted ? amount : 1);
                float hv = Ease(ImGui::GetID("h"), hov ? 1.0f : 0.0f, 18.0f);
                float sv = Ease(ImGui::GetID("s"), selected == idx ? 1.0f : 0.0f, 18.0f);
                ImGui::PopID();
                ImVec2 rq(rp.x + rwid - S(6), rp.y + rh - S(2));
                if (sv > 0.01f) cl->AddRectFilled(rp, rq, Accent(0.12f * sv));
                else if (hv > 0.01f) cl->AddRectFilled(rp, rq, White(0.04f * hv));
                ImVec2 cs = Measure(T().regular, 11.5f, it.category.c_str());
                float tx = rp.x + S(44);
                auto ic = m.icons.find(it.id);
                if (m.iconTexture && ic != m.icons.end()) {
                    const auto& u = ic->second;
                    cl->AddImage((ImTextureID)m.iconTexture, ImVec2(rp.x + S(8), rp.y + S(3)), ImVec2(rp.x + S(36), rp.y + S(31)),
                                 ImVec2(u[0], u[1]), ImVec2(u[2], u[3]));
                } else {
                    cl->AddRectFilled(ImVec2(rp.x + S(9), rp.y + S(4)), ImVec2(rp.x + S(35), rp.y + S(30)), Accent(0.10f));
                    Icon(cl, ImVec2(rp.x + S(22), rp.y + S(17)), S(14), Accent(0.85f), sp.rowIcon ? sp.rowIcon : CategoryIcon(it.category));
                }
                TextFit(cl, T().medium, 13, ImVec2(tx, rp.y + S(9)), rwid - cs.x - S(48) - (tx - rp.x - S(12)),
                        Mix(ImVec4(1, 1, 1, 0.9f), T().accent, sv), it.name.c_str());
                Text(cl, T().regular, 11.5f, ImVec2(rq.x - S(12) - cs.x, rp.y + S(10)), White(0.38f), it.category.c_str());
            }
        }
        ImGui::EndChild();
    }

    ImVec2 rp(b.x + lw + gap, b.y);
    Panel(dl, rp, ImVec2(rw, H));
    float x = rp.x + S(16), y = rp.y + S(16), iw = rw - S(32);
    Label(dl, ImVec2(x, y), "SELECTED");
    y += S(22);
    const core::Item* sel = selected >= 0 && selected < (int)items.size() ? &items[selected] : nullptr;
    if (sel && m.iconTexture) {
        auto ic = m.icons.find(sel->id);
        if (ic != m.icons.end()) {
            const auto& u = ic->second;
            dl->AddRectFilled(ImVec2(x, y), ImVec2(x + S(64), y + S(64)), White(0.04f));
            dl->AddImage((ImTextureID)m.iconTexture, ImVec2(x + S(4), y + S(4)), ImVec2(x + S(60), y + S(60)), ImVec2(u[0], u[1]),
                         ImVec2(u[2], u[3]));
            y += S(74);
        }
    }
    TextFit(dl, T().semibold, 15, ImVec2(x, y), iw, White(sel ? 0.96f : 0.4f), sel ? sel->name.c_str() : "Nothing selected");
    y += S(22);
    TextFit(dl, T().regular, 11.5f, ImVec2(x, y), iw, White(0.4f), sel ? (m.itemIds ? sel->id.c_str() : sel->category.c_str()) : "Pick an item from the list");
    y += S(32);

    if (counted) {
        Label(dl, ImVec2(x, y), "AMOUNT");
        y += S(22);
        int stepAmt = ImGui::GetIO().KeyShift ? 10 : 1;
        if (IconButton("minus", ICON_MINUS, ImVec2(x, y), S(36))) amount -= stepAmt;
        if (IconButton("plus", ICON_PLUS, ImVec2(x + iw - S(36), y), S(36))) amount += stepAmt;
        int maxAmount = m.itemMax > 0 && std::string(sp.key) != "loadout" ? std::min(sp.maxAmount, m.itemMax) : sp.maxAmount;
        amount = std::clamp(amount, 1, std::max(1, maxAmount));
        dl->AddRectFilled(ImVec2(x + S(44), y), ImVec2(x + iw - S(44), y + S(36)), White(0.05f));
        char buf[16];
        std::snprintf(buf, sizeof(buf), "%d", amount);
        ImVec2 ts = Measure(T().semibold, 14, buf);
        Text(dl, T().semibold, 14, ImVec2(x + (iw - ts.x) * 0.5f, y + (S(36) - ts.y) * 0.5f), White(0.95f), buf);
        y += S(44);
        static const int quick[] = {1, 5, 10, 50};
        float qw = (iw - S(8) * 3) / 4.0f;
        for (int i = 0; i < 4; ++i) {
            std::snprintf(buf, sizeof(buf), "%d", quick[i]);
            if (Chip(buf, buf, ImVec2(x + i * (qw + S(8)), y), amount == quick[i], qw)) amount = quick[i];
        }
        y += S(44);
    } else if (sel && !sel->desc.empty()) {
        ImGui::PushFont(T().regular, S(12.5f));
        float dh = ImGui::CalcTextSize(sel->desc.c_str(), nullptr, false, iw).y;
        ImGui::PopFont();
        Text(dl, T().regular, 12.5f, ImVec2(x, y), White(0.62f), sel->desc.c_str(), iw);
        y += dh + S(16);
    }
    if (Button("spawn", sp.actionLabel, ImVec2(x, y), ImVec2(iw, S(40)), Btn::Primary, sp.actionIcon ? sp.actionIcon : ICON_PACKAGE,
               sel && sp.action && allowed))
        act(*sel, counted ? amount : 1);
    if (sp.blocked) Text(dl, T().regular, 11.5f, ImVec2(x, y + S(52)), White(0.45f), sp.blocked, iw);

    bool dupe = sp.duplicate && m.duplicateButton;
    bool every = sp.all && sp.allLabel;
    int extras = (sp.addAll ? 1 : 0) + (dupe ? 1 : 0) + (every ? 1 : 0);
    if (extras == 0) return;
    float by = rp.y + H - S(16) - S(36) * extras - S(8) * (extras - 1);
    dl->AddLine(ImVec2(x, by - S(16)), ImVec2(x + iw, by - S(16)), White(0.06f));
    if (every) {
        char lbl[96];
        std::snprintf(lbl, sizeof(lbl), sp.allLabel, amount);
        if (Button("every", lbl, ImVec2(x, by), ImVec2(iw, S(36)), Btn::Ghost, sp.allIcon ? sp.allIcon : ICON_LAYERS, allowed)) {
            auto fn = sp.all;
            int n = amount;
            auto run = [fn, n] { fn(n); };
            if (sp.guarded) GuardedSpawn(run);
            else run();
        }
        by += S(44);
    }
    if (sp.addAll) {
        if (Button("allres", "Add all resources", ImVec2(x, by), ImVec2(iw, S(36)), Btn::Ghost, ICON_LAYERS, m.addAllResources && allowed)) {
            auto run = [this] {
                if (m.addAllResources) m.addAllResources();
                if (!remote) Notify("Added all resources", ICON_LAYERS);
            };
            if (sp.guarded) GuardedSpawn(run);
            else run();
        }
        by += S(44);
    }
    if (dupe &&
        Button("dupe", "Duplicate held item", ImVec2(x, by), ImVec2(iw, S(36)), Btn::Ghost, ICON_COPY, m.duplicateHeld && allowed)) {
        auto run = [this] {
            if (m.duplicateHeld) m.duplicateHeld();
            if (!remote) Notify("Duplicated held item", ICON_COPY);
        };
        if (sp.guarded) GuardedSpawn(run);
        else run();
    }
}

void Menu::SubPage() {
    ImVec2 o = ImGui::GetCursorScreenPos();
    ImVec2 av = ImGui::GetContentRegionAvail();
    const Feature* f = nullptr;
    for (const Feature& x : m.features)
        if (x.page == page) {
            f = &x;
            break;
        }
    if (!f) {
        page.clear();
        FeaturePage(tab);
        return;
    }
    ImDrawList* dl = ImGui::GetWindowDrawList();
    if (Button("back", "Back", o, ImVec2(S(96), S(36)), Btn::Ghost, ICON_UNDO_2)) {
        page = ParentPage(m, page);
        ImGui::SetCursorScreenPos(o);
        ImGui::Dummy(av);
        return;
    }
    TextFit(dl, T().semibold, 16, ImVec2(o.x + S(112), o.y + S(8)), av.x - S(112), White(0.95f), f->label.c_str());
    float fade = Ease(ImGui::GetID("pagefade"), 1.0f, 14.0f, 1.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_Alpha, ImGui::GetStyle().Alpha * fade);
    ImVec2 b(o.x, o.y + S(52));
    float W = av.x, H = av.y - S(52);
    BrowserSpec sp;
    sp.guarded = true;
    if (page == "add_items") {
        sp.items = &m.items;
        sp.categories = &m.categories;
        sp.key = "add_items";
        sp.hiddenChip = "Show unused";
        sp.actionLabel = "Add";
        sp.actionIcon = ICON_PLUS;
        sp.doneVerb = "Added";
        sp.action = m.spawn;
        sp.duplicate = true;
        Browser(b, W, H, sp);
    } else if (page == "spawner") {
        sp.items = &m.worldItems;
        sp.categories = &m.worldCategories;
        sp.key = "spawner_world";
        sp.hiddenChip = "Show unused";
        sp.maxAmount = 50;
        sp.actionIcon = ICON_PACKAGE;
        sp.action = m.spawnWorld;
        Browser(b, W, H, sp);
    } else if (page == "creature_spawner") {
        sp.items = &m.creatureItems;
        sp.categories = &m.creatureCategories;
        sp.key = "creatures";
        sp.maxAmount = 20;
        sp.actionIcon = m.peopleIcon ? m.peopleIcon : ICON_WAVES;
        sp.action = m.spawnCreature;
        Browser(b, W, H, sp);
    } else if (const core::ListPage* lp = FindList(m, page)) {
        sp.items = &lp->items;
        sp.categories = &lp->categories;
        sp.key = lp->page.c_str();
        sp.actionLabel = lp->action.c_str();
        sp.actionIcon = lp->icon;
        sp.doneVerb = lp->action.c_str();
        sp.maxAmount = lp->maxAmount;
        sp.action = lp->run;
        sp.guarded = lp->guarded;
        sp.rowIcon = lp->rowIcon;
        sp.emptyText = lp->empty.c_str();
        sp.searchHint = "Search";
        if (!f->available) sp.blocked = f->missing.empty() ? "Not available right now" : f->missing.c_str();
        Browser(b, W, H, sp);
    } else if (page.rfind("list_", 0) == 0) {
        TextFit(dl, T().regular, 13, ImVec2(b.x, b.y + S(8)), W, White(0.55f),
                remote ? "Open this in the menu in the game" : "Not available right now");
    } else if (page == "instant_loadout") {
        LoadoutView(b, W, H);
    } else if (page == "map") {
        MapView(b, W, H);
    } else if (m.pickTab != core::Tab::Count && page.rfind("pick_", 0) == 0) {
        PickView(b, W, H);
    } else if (m.pickTab != core::Tab::Count && page.rfind("set_", 0) == 0) {
        SetView(b, W, H);
    }
    ImGui::PopStyleVar();
    ImGui::SetCursorScreenPos(o);
    ImGui::Dummy(av);
}

void Menu::PickView(ImVec2 b, float W, float H) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    if (pickPage != page) {
        pickPage = page;
        pickSearch.clear();
        pickCat = "All";
    }
    std::vector<Feature*> all;
    std::vector<std::string> cats;
    for (Feature& f : m.features) {
        if (f.tab != m.pickTab || f.group != page) continue;
        all.push_back(&f);
        if (!f.hint.empty() && std::find(cats.begin(), cats.end(), f.hint) == cats.end()) cats.push_back(f.hint);
    }
    float bw = S(120), gap = S(8);
    float sw = W - bw * 2 - gap * 2;
    Input("picksearch", &pickSearch, "Search", b, sw, ICON_SEARCH);
    std::vector<std::string> words = FindWords(pickSearch);
    std::vector<Feature*> rows;
    for (Feature* f : all) {
        if (pickCat != "All" && f->hint != pickCat) continue;
        if (!Finds(words, f->label) && !Finds(words, f->hint)) continue;
        rows.push_back(f);
    }
    bool allowed = m.cheatsAllowed();
    auto setAll = [&](bool on) {
        int n = 0;
        for (Feature* f : rows) {
            if (f->on == on) continue;
            if (on) core::SetFeature(m, *f, true);
            else {
                f->on = false;
                if (f->apply) f->apply(*f);
            }
            ++n;
        }
        if (n && !remote) Notify(on ? "Selected " + std::to_string(n) : "Deselected " + std::to_string(n), on ? ICON_CHECK : ICON_X);
    };
    if (Button("pickall", "Select all", ImVec2(b.x + sw + gap, b.y), ImVec2(bw, S(36)), Btn::Tint, ICON_CHECK, allowed)) setAll(true);
    if (Button("picknone", "Deselect all", ImVec2(b.x + sw + gap * 2 + bw, b.y), ImVec2(bw, S(36)), Btn::Ghost, ICON_X, allowed)) setAll(false);

    int shown = 0;
    for (Feature* f : all) shown += f->on ? 1 : 0;
    char count[64];
    std::snprintf(count, sizeof(count), "%d of %d picked", shown, (int)all.size());
    float countW = Measure(T().regular, 11.5f, count).x;

    bool chips = cats.size() >= 2 && cats.size() < all.size();
    if (!chips) pickCat = "All";
    float cx = b.x, cy = b.y + S(48);
    auto chip = [&](const std::string& name) {
        float cw = ChipWidth(name.c_str());
        if (cx + cw > b.x + W - countW - S(24)) {
            cx = b.x;
            cy += S(36);
        }
        if (Chip(("pc_" + name).c_str(), name.c_str(), ImVec2(cx, cy), pickCat == name)) pickCat = name;
        cx += cw + S(8);
    };
    if (chips) {
        chip("All");
        for (const std::string& c : cats) chip(c);
    }

    ImVec2 lp(b.x, cy + S(40));
    ImVec2 ls(W, b.y + H - lp.y);
    Text(dl, T().regular, 11.5f, ImVec2(b.x + W - S(8) - countW, cy + S(10)), White(0.4f), count);
    Panel(dl, lp, ls);
    if (rows.empty()) {
        Empty(dl, lp, ls, ICON_SEARCH, "Nothing matches");
        return;
    }
    ImGui::SetCursorScreenPos(ImVec2(lp.x + S(6), lp.y + S(6)));
    ImGui::BeginChild("picks", ImVec2(ls.x - S(12), ls.y - S(12)), 0, ImGuiWindowFlags_NoBackground);
    float rh = S(52), cw = (ImGui::GetContentRegionAvail().x - S(8)) * 0.5f;
    int lines = ((int)rows.size() + 1) / 2;
    ImGuiListClipper clip;
    clip.Begin(lines, rh);
    while (clip.Step()) {
        for (int r = clip.DisplayStart; r < clip.DisplayEnd; ++r) {
            ImVec2 rp = ImGui::GetCursorScreenPos();
            for (int c = 0; c < 2; ++c) {
                int i = r * 2 + c;
                if (i >= (int)rows.size()) break;
                Feature& f = *rows[i];
                bool v = f.on;
                if (ToggleRow(f.id.c_str(), ImVec2(rp.x + c * (cw + S(8)), rp.y), cw, f.label.c_str(), f.hint.c_str(), &v, allowed)) {
                    if (v) core::SetFeature(m, f, true);
                    else {
                        f.on = false;
                        if (f.apply) f.apply(f);
                    }
                }
            }
            ImGui::SetCursorScreenPos(ImVec2(rp.x, rp.y + rh));
            ImGui::Dummy(ImVec2(1, 0));
        }
    }
    ImGui::EndChild();
}

void Menu::SetView(ImVec2 b, float W, float H) {
    std::vector<std::pair<std::string, std::vector<Feature*>>> groups;
    std::string prefix = page + "|";
    for (Feature& f : m.features) {
        if (f.tab != m.pickTab) continue;
        std::string card;
        if (f.group == page) card = "";
        else if (f.group.rfind(prefix, 0) == 0) card = f.group.substr(prefix.size());
        else continue;
        auto it = std::find_if(groups.begin(), groups.end(), [&](const auto& g) { return g.first == card; });
        if (it == groups.end()) {
            groups.push_back({card, {}});
            it = groups.end() - 1;
        }
        it->second.push_back(&f);
    }
    ImGui::SetCursorScreenPos(b);
    ImGui::BeginChild("setpage", ImVec2(W, H), 0, ImGuiWindowFlags_NoBackground);
    Masonry ms = BeginMasonry();
    for (auto& g : groups) {
        float h = (g.first.empty() ? S(8) : S(38)) + S(8);
        for (Feature* f : g.second) h += FeatureRowHeight(*f);
        ImVec2 pos = ms.Place(h);
        float y = CardBegin(pos, ms.colW, h, g.first.empty() ? nullptr : g.first.c_str());
        for (Feature* f : g.second) {
            FeatureRow(*f, ImVec2(pos.x + S(8), y), ms.colW - S(16));
            y += FeatureRowHeight(*f);
        }
    }
    ms.End();
    ImGui::EndChild();
}

void Menu::LoadoutView(ImVec2 b, float W, float H) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    bool allowed = m.cheatsAllowed();
    std::string count = "Your loadout (" + std::to_string(m.loadout.size()) + ")";
    const char* seg[] = {"Pick items", count.c_str()};
    if (Segmented("lseg", seg, 2, &loadoutSub, b, S(300))) SetAnim(ImGui::GetID("lfade"), 0.0f);
    float fade = Ease(ImGui::GetID("lfade"), 1.0f, 14.0f, 1.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_Alpha, ImGui::GetStyle().Alpha * fade);
    ImVec2 c(b.x, b.y + S(52));
    float h = H - S(52);
    if (loadoutSub == 0) {
        BrowserSpec sp;
        sp.items = &m.items;
        sp.categories = &m.categories;
        sp.key = "loadout";
        sp.hiddenChip = "Show unused";
        sp.actionLabel = "Add to loadout";
        sp.actionIcon = ICON_PLUS;
        sp.doneVerb = "Loadout +";
        sp.action = [this](const core::Item& it, int n) {
            for (auto& e : m.loadout)
                if (e.first == it.id) {
                    e.second = std::min(e.second + n, 999);
                    return;
                }
            m.loadout.push_back({it.id, n});
        };
        Browser(c, W, h, sp);
        ImGui::PopStyleVar();
        return;
    }
    float barH = S(44);
    ImVec2 lp = c, ls(W, h - barH - S(12));
    Panel(dl, lp, ls);
    int remove = -1;
    if (m.loadout.empty()) {
        Empty(dl, lp, ls, ICON_PACKAGE, "Pick items to build your loadout");
    } else {
        ImGui::SetCursorScreenPos(ImVec2(lp.x + S(6), lp.y + S(6)));
        ImGui::BeginChild("loadoutlist", ImVec2(ls.x - S(12), ls.y - S(12)), 0, ImGuiWindowFlags_NoBackground);
        ImDrawList* cl = ImGui::GetWindowDrawList();
        float rwid = ImGui::GetContentRegionAvail().x, rh = S(40);
        for (int i = 0; i < (int)m.loadout.size(); ++i) {
            auto& e = m.loadout[i];
            const core::Item* it = nullptr;
            for (const core::Item& x : m.items)
                if (x.id == e.first) {
                    it = &x;
                    break;
                }
            ImVec2 rp = ImGui::GetCursorScreenPos();
            ImGui::PushID(i);
            auto ic = m.icons.find(e.first);
            if (m.iconTexture && ic != m.icons.end()) {
                const auto& u = ic->second;
                cl->AddImage((ImTextureID)m.iconTexture, ImVec2(rp.x + S(8), rp.y + S(6)), ImVec2(rp.x + S(36), rp.y + S(34)),
                             ImVec2(u[0], u[1]), ImVec2(u[2], u[3]));
            } else {
                cl->AddRectFilled(ImVec2(rp.x + S(9), rp.y + S(7)), ImVec2(rp.x + S(35), rp.y + S(33)), Accent(0.10f));
                Icon(cl, ImVec2(rp.x + S(22), rp.y + S(20)), S(14), Accent(0.85f), CategoryIcon(it ? it->category : ""));
            }
            TextFit(cl, T().medium, 13, ImVec2(rp.x + S(46), rp.y + S(12)), rwid - S(46) - S(200), White(0.9f),
                    it ? it->name.c_str() : e.first.c_str());
            float bx = rp.x + rwid - S(196);
            int step = ImGui::GetIO().KeyShift ? 10 : 1;
            if (IconButton("m", ICON_MINUS, ImVec2(bx, rp.y + S(4)), S(32))) e.second = std::max(1, e.second - step);
            char buf[16];
            std::snprintf(buf, sizeof(buf), "%d", e.second);
            ImVec2 ts = Measure(T().semibold, 13, buf);
            cl->AddRectFilled(ImVec2(bx + S(38), rp.y + S(4)), ImVec2(bx + S(98), rp.y + S(36)), White(0.05f));
            Text(cl, T().semibold, 13, ImVec2(bx + S(68) - ts.x * 0.5f, rp.y + S(20) - ts.y * 0.5f), White(0.95f), buf);
            if (IconButton("p", ICON_PLUS, ImVec2(bx + S(104), rp.y + S(4)), S(32))) e.second = std::min(999, e.second + step);
            if (IconButton("d", ICON_TRASH_2, ImVec2(bx + S(156), rp.y + S(4)), S(32), true, true)) remove = i;
            ImGui::PopID();
            ImGui::SetCursorScreenPos(ImVec2(rp.x, rp.y + rh));
        }
        ImGui::Dummy(ImVec2(1, 1));
        ImGui::EndChild();
    }
    if (remove >= 0) m.loadout.erase(m.loadout.begin() + remove);
    float by = c.y + h - barH;
    Text(dl, T().medium, 12.5f, ImVec2(c.x + S(4), by + S(12)), White(0.6f), "Hotkey");
    KeyChip("loadoutkey", ImVec2(c.x + S(200), by + S(20)), &m.loadoutKey);
    if (Button("lclear", "Clear", ImVec2(c.x + W - S(360), by), ImVec2(S(110), S(40)), Btn::Ghost, ICON_TRASH_2, !m.loadout.empty()))
        m.loadout.clear();
    if (Button("lgive", "Get loadout", ImVec2(c.x + W - S(240), by), ImVec2(S(240), S(40)), Btn::Primary, ICON_PACKAGE,
               !m.loadout.empty() && m.giveLoadout && allowed))
        GuardedSpawn([this] {
            if (m.giveLoadout) m.giveLoadout();
            if (!remote) Notify("Loadout given", ICON_PACKAGE);
        });
    ImGui::PopStyleVar();
}

void Menu::MapView(ImVec2 b, float W, float H) {
    m.mapVisible = true;
    bool findOn = !m.mapWords.search.empty();
    bool findTop = findOn && m.mapSheets.empty();
    if (!m.mapSheets.empty()) {
        std::string all = "All maps (" + std::to_string(m.mapSheets.size()) + ")";
        const char* seg[] = {"Live map", all.c_str()};
        float sw = std::min(S(300), W * 0.5f);
        Segmented("mapmode", seg, 2, &mapMode, ImVec2(b.x + W - sw, b.y - S(52)), sw);
        if (mapMode == 1) {
            SheetView(b, W, H);
            return;
        }
    } else {
        mapMode = 0;
    }
    if (findTop) {
        float fw = std::min(S(300), W * 0.5f);
        Input("mapfind", &mapFind, m.mapWords.search.c_str(), ImVec2(b.x + W - fw, b.y - S(52)), fw, ICON_SEARCH);
    }
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImGuiIO& io = ImGui::GetIO();
    float rw = S(248), gap = S(16), lw = W - rw - gap;
    const core::Marker* me = m.player();
    if (!mapInit) {
        mapInit = true;
        mapCx = me ? me->x : 0;
        mapCy = me ? me->y : 0;
        mapZoom = 0.22f;
    }
    float zoom = mapZoom * T().scale;
    ImVec2 a = b, q(b.x + lw, b.y + H);
    ImVec2 c((a.x + q.x) * 0.5f, (a.y + q.y) * 0.5f);
    dl->AddRectFilled(a, q, Black(0.30f));

    ImGui::SetCursorScreenPos(a);
    ImGui::InvisibleButton("map", ImVec2(lw, H));
    bool hov = ImGui::IsItemHovered();
    bool act = ImGui::IsItemActive();
    if (ImGui::IsItemActivated()) mapDragged = false;
    if (act && ImGui::IsMouseDragging(0, S(4))) {
        mapDragged = true;
        mapCx -= io.MouseDelta.x / zoom;
        mapCy -= io.MouseDelta.y / zoom;
    }
    if (hov && io.MouseWheel != 0.0f) {
        float wx = mapCx + (io.MousePos.x - c.x) / zoom, wy = mapCy + (io.MousePos.y - c.y) / zoom;
        mapZoom = std::clamp(mapZoom * std::pow(1.18f, io.MouseWheel), 0.02f, 4.0f);
        zoom = mapZoom * T().scale;
        mapCx = wx - (io.MousePos.x - c.x) / zoom;
        mapCy = wy - (io.MousePos.y - c.y) / zoom;
    }
    std::vector<std::string> findWords = findOn ? FindWords(mapFind) : std::vector<std::string>();
    if (act || (hov && io.MouseWheel != 0.0f)) mapGo = false;
    if (findOn && mapFind != mapFindSeen) {
        mapFindSeen = mapFind;
        mapFindAt = ImGui::GetTime();
        mapFindFit = !findWords.empty();
    }
    if (mapFindFit && ImGui::GetTime() - mapFindAt > 0.4) {
        mapFindFit = false;
        float x0 = 0, y0 = 0, x1 = 0, y1 = 0;
        int found = 0;
        for (const core::Marker& k : m.markers) {
            if (k.type == MarkerType::Player || !showType[(int)k.type] || !Finds(findWords, k.name)) continue;
            x0 = found ? std::min(x0, k.x) : k.x;
            x1 = found ? std::max(x1, k.x) : k.x;
            y0 = found ? std::min(y0, k.y) : k.y;
            y1 = found ? std::max(y1, k.y) : k.y;
            ++found;
        }
        if (found > 0) {
            float px = std::max(lw - S(120), S(60)), py = std::max(H - S(120), S(60));
            float fit = std::min(px / std::max(x1 - x0, 1.0f), py / std::max(y1 - y0, 1.0f)) / T().scale;
            mapGo = true;
            mapGoX = (x0 + x1) * 0.5f;
            mapGoY = (y0 + y1) * 0.5f;
            mapGoZoom = std::clamp(fit, 0.02f, 1.0f);
        }
    }
    if (mapGo) {
        float t = 1.0f - std::exp(-io.DeltaTime * 8.0f);
        mapCx += (mapGoX - mapCx) * t;
        mapCy += (mapGoY - mapCy) * t;
        mapZoom = std::exp(std::log(mapZoom) + (std::log(mapGoZoom) - std::log(mapZoom)) * t);
        if (std::fabs(mapGoX - mapCx) * mapZoom < 0.5f && std::fabs(mapGoY - mapCy) * mapZoom < 0.5f &&
            std::fabs(mapGoZoom - mapZoom) < mapGoZoom * 0.01f) {
            mapCx = mapGoX;
            mapCy = mapGoY;
            mapZoom = mapGoZoom;
            mapGo = false;
        }
        zoom = mapZoom * T().scale;
    }
    auto toScreen = [&](float wx, float wy) { return ImVec2(c.x + (wx - mapCx) * zoom, c.y + (wy - mapCy) * zoom); };

    using cf = std::complex<float>;
    bool drawn = m.mapDrawn;
    const float world = 2048.0f;
    cf ca(2.0f, 0.0f), cb(0.0f, 0.0f);
    bool hasImage = m.mapImageTexture && m.mapImageW > 0 && m.mapImageH > 0;
    if (hasImage) {
        if (drawn) ca = cf(world * 2.0f / (float)std::max(1, m.mapImageW), 0.0f);
        cf z0(m.calibU[0], m.calibV[0]), z1(m.calibU[1], m.calibV[1]);
        cf w0(m.calibX[0], m.calibY[0]), w1(m.calibX[1], m.calibY[1]);
        if (m.calibPoints >= 2 && std::abs(z1 - z0) > 1.0f) {
            ca = (w1 - w0) / (z1 - z0);
            cb = w0 - ca * z0;
        } else if (m.calibPoints == 1) {
            cb = w0 - ca * z0;
        } else if (drawn) {
            cb = cf(-world, -world);
        } else {
            cf center = me ? cf(me->x, me->y) : cf(0, 0);
            cb = center - ca * cf(m.mapImageW * 0.5f, m.mapImageH * 0.5f);
        }
    }
    auto imgToScreen = [&](float u, float v) {
        cf w = ca * cf(u, v) + cb;
        return toScreen(w.real(), w.imag());
    };

    dl->PushClipRect(a, q, true);
    if (drawn && !(m.mapTexture && m.mapMaxX > m.mapMinX)) {
        ImVec2 w0 = toScreen(-world, -world), w1 = toScreen(world, world);
        dl->AddRectFilled(w0, w1, White(0.025f));
        if (hasImage && m.mapShowImage) {
            float iw0 = (float)m.mapImageW, ih0 = (float)m.mapImageH;
            dl->AddImageQuad((ImTextureID)m.mapImageTexture, imgToScreen(0, 0), imgToScreen(iw0, 0), imgToScreen(iw0, ih0),
                             imgToScreen(0, ih0));
        }
        dl->AddRect(w0, w1, White(0.12f));
    } else if (m.mapTexture && m.mapMaxX > m.mapMinX) {
        dl->AddImage((ImTextureID)m.mapTexture, toScreen(m.mapMinX, m.mapMinY), toScreen(m.mapMaxX, m.mapMaxY));
    } else {
        const char* empty = embedded && !remote ? "Start the game and press Inject to see the map here" : m.mapWords.empty.c_str();
        ImVec2 ts = Measure(T().regular, 12, empty);
        Text(dl, T().regular, 12, ImVec2(c.x - ts.x * 0.5f, a.y + S(18)), White(0.4f), empty);
    }
    static const float steps[] = {10, 25, 50, 100, 250, 500, 1000, 2500, 5000};
    float step = steps[8];
    for (float s : steps)
        if (s * zoom >= S(56)) {
            step = s;
            break;
        }
    float wx0 = mapCx - (c.x - a.x) / zoom, wx1 = mapCx + (q.x - c.x) / zoom;
    float wy0 = mapCy - (c.y - a.y) / zoom, wy1 = mapCy + (q.y - c.y) / zoom;
    for (float gx = std::floor(wx0 / step) * step; gx <= wx1; gx += step) {
        float sx = std::floor(toScreen(gx, 0).x) + 0.5f;
        dl->AddLine(ImVec2(sx, a.y), ImVec2(sx, q.y), White(gx == 0 ? 0.09f : 0.035f));
    }
    for (float gy = std::floor(wy0 / step) * step; gy <= wy1; gy += step) {
        float sy = std::floor(toScreen(0, gy).y) + 0.5f;
        dl->AddLine(ImVec2(a.x, sy), ImVec2(q.x, sy), White(gy == 0 ? 0.09f : 0.035f));
    }

    const core::Marker* hot = nullptr;
    float best = S(14);
    for (const core::Marker& k : m.markers) {
        if (k.type == MarkerType::Player || !showType[(int)k.type] || !Finds(findWords, k.name)) continue;
        ImVec2 sp = toScreen(k.x, k.y);
        ImVec2 hp = MapPinHead(sp, S(12));
        float d = std::min(std::hypot(sp.x - io.MousePos.x, sp.y - io.MousePos.y), std::hypot(hp.x - io.MousePos.x, hp.y - io.MousePos.y));
        if (hov && d < best) {
            best = d;
            hot = &k;
        }
    }
    for (const core::Marker& k : m.markers) {
        if (k.type == MarkerType::Player || !showType[(int)k.type] || !Finds(findWords, k.name)) continue;
        ImVec2 sp = toScreen(k.x, k.y);
        bool h = hot == &k || (findOn && !mapRowHover.empty() && k.name == mapRowHover);
        const char* mi = MarkerIcon(k);
        float r = h ? S(13.5f) : S(12);
        if (h) dl->AddCircle(MapPinHead(sp, r), r + S(3.5f), Accent(0.95f), 32, S(2));
        MapPin(dl, sp, r, IconTint(mi), mi);
    }
    if (me) {
        ImVec2 sp = toScreen(me->x, me->y);
        float cs = std::cos(me->yaw), sn = std::sin(me->yaw);
        auto rot = [&](float x, float y) { return ImVec2(sp.x + (x * cs - y * sn), sp.y + (x * sn + y * cs)); };
        dl->AddCircleFilled(sp, S(16), Accent(0.14f), 32);
        ImVec2 pts[4] = {rot(S(9), 0), rot(-S(6), S(6)), rot(-S(2.5f), 0), rot(-S(6), -S(6))};
        dl->AddConcavePolyFilled(pts, 4, Accent());
    }
    float bar = step * zoom;
    ImVec2 sb(a.x + S(16), q.y - S(18));
    dl->AddLine(sb, ImVec2(sb.x + bar, sb.y), White(0.5f), 1.5f);
    dl->AddLine(ImVec2(sb.x, sb.y - S(4)), ImVec2(sb.x, sb.y + S(1)), White(0.5f), 1.5f);
    dl->AddLine(ImVec2(sb.x + bar, sb.y - S(4)), ImVec2(sb.x + bar, sb.y + S(1)), White(0.5f), 1.5f);
    char buf[64];
    std::snprintf(buf, sizeof(buf), "%.0f m", step);
    Text(dl, T().medium, 11, ImVec2(sb.x + bar + S(8), sb.y - S(8)), White(0.55f), buf);
    TextRight(dl, T().regular, 11, ImVec2(q.x - S(14), q.y - S(24)), White(0.36f), "Click to teleport  \xc2\xb7  drag to move  \xc2\xb7  scroll to zoom");
    if (m.mapTexture && m.mapMaxX > m.mapMinX) {
        std::string photo = m.mapPhotos <= 0 ? m.mapWords.photos
                            : "Photo map  \xc2\xb7  " + std::to_string(m.mapPhotos) + " pieces here" +
                                  (m.mapWords.photosMore.empty() ? std::string() : ", " + m.mapWords.photosMore);
        Text(dl, T().regular, 11, ImVec2(a.x + S(16), a.y + S(14)), White(0.42f), photo.c_str());
    }
    dl->PopClipRect();
    dl->AddRect(a, q, White(0.06f));

    if (hot) {
        float d = me ? std::hypot(hot->x - me->x, hot->y - me->y) : 0;
        std::snprintf(buf, sizeof(buf), "%s  \xc2\xb7  %.0f m", hot->name.c_str(), d);
        Tip(buf);
    }
    if (ImGui::IsItemDeactivated() && !mapDragged && hov) {
        float wx = mapCx + (io.MousePos.x - c.x) / zoom, wy = mapCy + (io.MousePos.y - c.y) / zoom;
        if (calibPick && hasImage && me) {
            cf z = (cf(wx, wy) - cb) / ca;
            if (m.calibPoints >= 2) {
                m.calibU[0] = m.calibU[1];
                m.calibV[0] = m.calibV[1];
                m.calibX[0] = m.calibX[1];
                m.calibY[0] = m.calibY[1];
            }
            int i = std::min(m.calibPoints, 1);
            m.calibU[i] = z.real();
            m.calibV[i] = z.imag();
            m.calibX[i] = me->x;
            m.calibY[i] = me->y;
            m.calibPoints = std::min(2, i + 1);
            calibPick = false;
            Notify(m.calibPoints >= 2 ? "Picture lined up" : "Point set. Swim far away and line it up once more", ICON_CROSSHAIR);
        } else if (hot) {
            Teleport(hot->x, hot->y, hot->z, true, hot->name);
        } else {
            Teleport(wx, wy, 0, false, "map point");
        }
    }

    ImVec2 rp(b.x + lw + gap, b.y);
    Panel(dl, rp, ImVec2(rw, H));
    float x = rp.x + S(16), y = rp.y + S(16), iw = rw - S(32);
    Label(dl, ImVec2(x, y), "SHOW");
    y += S(22);
    static const char* names[] = {"", "Vehicles", "Bases", "Signals", "Data boxes", "Beacons", "Places"};
    static const int sn2Types[] = {1, 2, 3, 4};
    static const int sn1Types[] = {1, 2, 5, 6};
    const int* types = drawn ? sn1Types : sn2Types;
    float cw = (iw - S(8)) * 0.5f;
    for (int k = 0; k < 4; ++k) {
        int i = types[k];
        ImVec2 cp(x + (k % 2) * (cw + S(8)), y + (k / 2) * S(36));
        const char* label = m.mapWords.chips[k].empty() ? names[i] : m.mapWords.chips[k].c_str();
        if (Chip(names[i], label, cp, showType[i], cw)) showType[i] = !showType[i];
    }
    y += S(84);
    bool placesTab = drawn && !m.places.empty();
    if (placesTab) {
        static const char* lseg[] = {"Places", "Saved"};
        Segmented("mlist", lseg, 2, &mapListSub, ImVec2(x, y), iw);
        y += S(46);
    } else {
        Label(dl, ImVec2(x, y), "SAVED LOCATIONS");
        y += S(22);
    }
    if (findOn && !findTop) {
        Input("mapfind", &mapFind, m.mapWords.search.c_str(), ImVec2(x, y), iw, ICON_SEARCH);
        y += S(46);
    }

    float bottom = rp.y + H - S(16);
    bool scanning = m.mapScanning;
    bool showScan = !drawn || (bool)m.mapScan;
    bool lineUp = !showScan && hasImage;
    float scanH = showScan ? (scanning ? S(36) + S(34) : S(36)) : (lineUp ? S(36) : -S(8));
    float undoY = bottom - scanH - S(8) - S(36);
    float ny = undoY - S(8) - S(36);
    float listH = ny - S(12) - y;
    std::string rowHover;
    std::vector<int> rows;
    if (placesTab && mapListSub == 0) {
        for (int i = 0; i < (int)m.places.size(); ++i)
            if (Finds(findWords, m.places[i].name)) rows.push_back(i);
    } else {
        for (int i = 0; i < (int)m.locations.size(); ++i)
            if (Finds(findWords, m.locations[i].name)) rows.push_back(i);
    }
    if (placesTab && mapListSub == 0 && rows.empty()) {
        Empty(dl, ImVec2(x, y), ImVec2(iw, listH), ICON_SEARCH, "No places match");
    } else if (placesTab && mapListSub == 0) {
        ImGui::SetCursorScreenPos(ImVec2(x - S(8), y));
        ImGui::BeginChild("places", ImVec2(iw + S(16), listH), 0, ImGuiWindowFlags_NoBackground);
        ImDrawList* cl = ImGui::GetWindowDrawList();
        float rwid = ImGui::GetContentRegionAvail().x;
        for (int i : rows) {
            const core::Location& l = m.places[i];
            ImVec2 p = ImGui::GetCursorScreenPos();
            ImGui::PushID(i);
            bool go = ImGui::InvisibleButton("pl", ImVec2(rwid, S(36)));
            bool rh = ImGui::IsItemHovered();
            if (rh) rowHover = l.name;
            float hv = Ease(ImGui::GetID("h"), rh ? 1.0f : 0.0f, 18.0f);
            if (hv > 0.01f) cl->AddRectFilled(p, ImVec2(p.x + rwid, p.y + S(34)), White(0.04f * hv));
            const char* li = l.icon ? l.icon : GuessIcon(l.name);
            if (!li) li = PIC_FLAG;
            ImVec4 lt;
            Icon(cl, ImVec2(p.x + S(16), p.y + S(17)), S(16), PictoTint(li, lt) ? ImGui::GetColorU32(lt) : Accent(0.9f), li);
            TextFit(cl, T().medium, 12.5f, ImVec2(p.x + S(30), p.y + S(9)), rwid - S(40), White(0.9f), l.name.c_str());
            ImGui::PopID();
            ImGui::SetCursorScreenPos(ImVec2(p.x, p.y + S(36)));
            if (go) Teleport(l.x, l.y, l.z, true, l.name);
        }
        ImGui::Dummy(ImVec2(1, 1));
        ImGui::EndChild();
    } else if (m.locations.empty()) {
        Empty(dl, ImVec2(x, y), ImVec2(iw, listH), ICON_MAP_PIN, "No saved locations yet");
    } else if (rows.empty()) {
        Empty(dl, ImVec2(x, y), ImVec2(iw, listH), ICON_SEARCH, "No saved locations match");
    } else {
        ImGui::SetCursorScreenPos(ImVec2(x - S(8), y));
        ImGui::BeginChild("locs", ImVec2(iw + S(16), listH), 0, ImGuiWindowFlags_NoBackground);
        ImDrawList* cl = ImGui::GetWindowDrawList();
        float rwid = ImGui::GetContentRegionAvail().x;
        int remove = -1;
        for (int i : rows) {
            const core::Location& l = m.locations[i];
            ImVec2 p = ImGui::GetCursorScreenPos();
            ImGui::PushID(i);
            ImGui::SetNextItemAllowOverlap();
            bool go = ImGui::InvisibleButton("l", ImVec2(rwid, S(36)));
            bool rh = ImGui::IsItemHovered() || ImGui::IsMouseHoveringRect(p, ImVec2(p.x + rwid, p.y + S(36)));
            float hv = Ease(ImGui::GetID("h"), rh ? 1.0f : 0.0f, 18.0f);
            if (hv > 0.01f) cl->AddRectFilled(p, ImVec2(p.x + rwid, p.y + S(34)), White(0.04f * hv));
            Icon(cl, ImVec2(p.x + S(16), p.y + S(17)), S(14), Accent(0.9f), ICON_MAP_PIN);
            TextFit(cl, T().medium, 12.5f, ImVec2(p.x + S(30), p.y + S(9)), rwid - S(70), White(0.9f), l.name.c_str());
            ImGui::PushStyleVar(ImGuiStyleVar_Alpha, ImGui::GetStyle().Alpha * hv);
            bool del = hv > 0.05f && IconButton("d", ICON_TRASH_2, ImVec2(p.x + rwid - S(32), p.y + S(3)), S(28), true, true);
            ImGui::PopStyleVar();
            ImGui::PopID();
            ImGui::SetCursorScreenPos(ImVec2(p.x, p.y + S(36)));
            if (del) remove = i;
            else if (go) Teleport(l.x, l.y, l.z, true, l.name);
        }
        ImGui::Dummy(ImVec2(1, 1));
        ImGui::EndChild();
        if (remove >= 0) {
            Notify("Removed " + m.locations[remove].name, ICON_TRASH_2);
            m.locations.erase(m.locations.begin() + remove);
        }
    }
    mapRowHover = rowHover;

    Input("locname", &locName, "Name this spot", ImVec2(x, ny), iw - S(44));
    if (IconButton("addloc", ICON_PLUS, ImVec2(x + iw - S(36), ny), S(36), me != nullptr)) {
        std::string name = locName.empty() ? "Location " + std::to_string(m.locations.size() + 1) : locName;
        m.locations.push_back({name, me->x, me->y, me->z});
        locName.clear();
        Notify("Saved " + name, ICON_MAP_PIN);
    }
    if (Button("undo", "Undo teleport", ImVec2(x, undoY), ImVec2(iw, S(36)), Btn::Ghost, ICON_UNDO_2,
               m.undoTeleport && m.canUndoTeleport && !scanning)) {
        auto back = [this] {
            if (!m.undoTeleport || !m.canUndoTeleport) return;
            m.undoTeleport();
            if (!remote) Notify("Back where you were", ICON_UNDO_2);
        };
        if (m.askTeleport) Ask("Teleport back?", "Teleport back to where you were before?", "Teleport", back);
        else back();
    }
    if (lineUp) {
        if (Button("lineup", calibPick ? "Click where you are" : "Line up picture", ImVec2(x, bottom - S(36)), ImVec2(iw, S(36)),
                   calibPick ? Btn::Primary : Btn::Tint, ICON_CROSSHAIR, me != nullptr)) {
            calibPick = !calibPick;
            if (calibPick) Notify("Click where you are on the picture", ICON_CROSSHAIR);
        }
        return;
    }
    if (!showScan) return;
    if (scanning) {
        float sy = bottom - scanH;
        TextFit(dl, T().regular, 11.5f, ImVec2(x, sy), iw, White(0.62f), m.mapScanText.c_str());
        float py = sy + S(20);
        float fill = iw * std::clamp(m.mapScanProgress, 0.0f, 1.0f);
        dl->AddRectFilled(ImVec2(x, py), ImVec2(x + iw, py + S(4)), White(0.08f));
        if (fill > 0.5f) dl->AddRectFilled(ImVec2(x, py), ImVec2(x + fill, py + S(4)), Accent());
        if (Button("scanstop", "Stop scan", ImVec2(x, bottom - S(36)), ImVec2(iw, S(36)), Btn::Danger, ICON_X, (bool)m.mapScan)) {
            m.mapScan(false);
            if (!remote) Notify("Stopping the map scan", ICON_X);
        }
    } else if (Button("scan", m.mapWords.scanButton.c_str(), ImVec2(x, bottom - S(36)), ImVec2(iw, S(36)), Btn::Tint, ICON_MAP,
                      m.mapScan && m.cheatsAllowed() && m.inWorld)) {
        Ask(m.mapWords.scanTitle, m.mapWords.scanBody, "Start scan", [this] {
                if (m.mapScan) m.mapScan(true);
                if (!remote) Notify("Map scan started", ICON_MAP);
            });
    }
}

void Menu::SheetView(ImVec2 b, float W, float H) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImGuiIO& io = ImGui::GetIO();
    int sc = (int)m.mapSheets.size();
    int kc = std::min((int)m.sheetKinds.size(), 8);
    int total = (int)m.sheetSpots.size();
    if (m.mapSheetHere != sheetHereSheet || m.mapSpotHere != sheetHereSpot) {
        sheetHereSheet = m.mapSheetHere;
        sheetHereSpot = m.mapSpotHere;
        if (sheetHereSheet >= 0 && sheetHereSheet < sc) {
            sheetSel = sheetHereSheet;
            sheetPicking = false;
            sheetRel = 1.0f;
            sheetCu = sheetCv = 0.5f;
            sheetFly = 0.0f;
            sheetPick = -1;
            if (sheetHereSpot >= 0 && sheetHereSpot < total && m.sheetSpots[sheetHereSpot].sheet == sheetSel) {
                const core::SheetSpot& hs = m.sheetSpots[sheetHereSpot];
                sheetFly = 1.0f;
                sheetFlyU = hs.u;
                sheetFlyV = hs.v;
                sheetFlyRel = 2.5f;
            }
        }
    }
    sheetSel = std::clamp(sheetSel, 0, std::max(0, sc - 1));
    m.mapSheetShown = sheetSel;
    const core::MapSheet& sh = m.mapSheets[sheetSel];
    if (sheetPick >= total || (sheetPick >= 0 && m.sheetSpots[sheetPick].sheet != sheetSel)) sheetPick = -1;
    int here = sheetHereSheet == sheetSel && sheetHereSpot >= 0 && sheetHereSpot < total && m.sheetSpots[sheetHereSpot].sheet == sheetSel
                   ? sheetHereSpot
                   : -1;

    std::string qs = Lower(sheetSearch);
    auto visible = [&](const core::SheetSpot& s) {
        if (s.kind < 0 || s.kind >= kc || sheetHidden[s.kind]) return false;
        if (qs.empty()) return true;
        return Lower(s.name).find(qs) != std::string::npos || Lower(s.note).find(qs) != std::string::npos ||
               Lower(m.sheetKinds[s.kind].name).find(qs) != std::string::npos;
    };
    auto kindCol = [&](int k, float alpha) {
        const core::SheetKind& sk = m.sheetKinds[k];
        return IM_COL32(sk.r, sk.g, sk.b, (int)(alpha * 255.0f));
    };
    auto kindIcon = [&](int k) { return m.sheetKinds[k].icon ? m.sheetKinds[k].icon : PIC_PIN; };
    auto kindTint = [&](int k, float alpha) {
        const core::SheetKind& sk = m.sheetKinds[k];
        return ImVec4(sk.r / 255.0f, sk.g / 255.0f, sk.b / 255.0f, alpha);
    };
    std::vector<int> onSheet;
    for (int i = 0; i < total; ++i)
        if (m.sheetSpots[i].sheet == sheetSel && m.sheetSpots[i].kind >= 0 && m.sheetSpots[i].kind < kc) onSheet.push_back(i);

    float rw = S(248), gap = S(16), lw = W - rw - gap;
    ImVec2 a = b, q(b.x + lw, b.y + H), c((a.x + q.x) * 0.5f, (a.y + q.y) * 0.5f);
    dl->AddRectFilled(a, q, Black(0.30f));
    ImGui::SetCursorScreenPos(a);
    ImGui::SetNextItemAllowOverlap();
    ImGui::InvisibleButton("sheetpic", ImVec2(lw, H));
    bool hov = ImGui::IsItemHovered();
    bool act = ImGui::IsItemActive();
    bool released = ImGui::IsItemDeactivated();
    if (ImGui::IsItemActivated()) sheetDragged = false;
    bool hasTex = sh.texture && sh.w > 0 && sh.h > 0;
    if (hasTex) {
        float fit = std::min(lw / (float)sh.w, H / (float)sh.h);
        float zoom = fit * sheetRel;
        if (act && ImGui::IsMouseDragging(0, S(4))) {
            sheetDragged = true;
            sheetCu -= io.MouseDelta.x / (zoom * sh.w);
            sheetCv -= io.MouseDelta.y / (zoom * sh.h);
            sheetFly = 0.0f;
        }
        if (hov && io.MouseWheel != 0.0f) {
            float mu = sheetCu + (io.MousePos.x - c.x) / (zoom * sh.w), mv = sheetCv + (io.MousePos.y - c.y) / (zoom * sh.h);
            sheetRel = std::clamp(sheetRel * std::pow(1.2f, io.MouseWheel), 0.8f, 12.0f);
            zoom = fit * sheetRel;
            sheetCu = mu - (io.MousePos.x - c.x) / (zoom * sh.w);
            sheetCv = mv - (io.MousePos.y - c.y) / (zoom * sh.h);
            sheetFly = 0.0f;
        }
        if (hov && ImGui::IsMouseDoubleClicked(0)) {
            sheetFly = 1.0f;
            sheetFlyU = sheetFlyV = 0.5f;
            sheetFlyRel = 1.0f;
        }
        if (sheetFly > 0.0f) {
            float t = 1.0f - std::exp(-Dt() * 9.0f);
            sheetCu += (sheetFlyU - sheetCu) * t;
            sheetCv += (sheetFlyV - sheetCv) * t;
            sheetRel += (sheetFlyRel - sheetRel) * t;
            if (std::fabs(sheetFlyU - sheetCu) < 1e-4f && std::fabs(sheetFlyV - sheetCv) < 1e-4f && std::fabs(sheetFlyRel - sheetRel) < 0.002f)
                sheetFly = 0.0f;
            zoom = fit * sheetRel;
        }
        sheetCu = std::clamp(sheetCu, 0.0f, 1.0f);
        sheetCv = std::clamp(sheetCv, 0.0f, 1.0f);
        auto toScreen = [&](float u, float v) { return ImVec2(c.x + (u - sheetCu) * sh.w * zoom, c.y + (v - sheetCv) * sh.h * zoom); };
        auto inView = [&](ImVec2 p) { return p.x > a.x - S(60) && p.x < q.x + S(60) && p.y > a.y - S(20) && p.y < q.y + S(20); };
        dl->PushClipRect(a, q, true);
        dl->AddImage((ImTextureID)sh.texture, toScreen(0, 0), toScreen(1, 1));
        bool big = sheetRel >= 1.8f, names = sheetRel >= 3.2f;
        float rad = big ? S(12) : S(5.5f);
        int hot = -1;
        float best = 1e9f;
        for (int i : onSheet) {
            const core::SheetSpot& s = m.sheetSpots[i];
            if (!visible(s)) continue;
            ImVec2 p = toScreen(s.u, s.v);
            float d = std::hypot(io.MousePos.x - p.x, io.MousePos.y - p.y);
            if (big) {
                ImVec2 hp = MapPinHead(p, rad);
                d = std::min(d, std::hypot(io.MousePos.x - hp.x, io.MousePos.y - hp.y));
            }
            if (hov && d < rad + S(4) && d < best) {
                best = d;
                hot = i;
            }
        }
        std::vector<ImVec4> used;
        auto room = [&](ImVec2 p0, ImVec2 p1) {
            for (const ImVec4& r : used)
                if (p0.x < r.z && p1.x > r.x && p0.y < r.w && p1.y > r.y) return false;
            used.push_back(ImVec4(p0.x, p0.y, p1.x, p1.y));
            return true;
        };
        for (int pass = 0; pass < 2; ++pass)
            for (int i : onSheet) {
                const core::SheetSpot& s = m.sheetSpots[i];
                bool front = i == sheetPick || i == hot || i == here;
                if (front != (pass == 1) || (!visible(s) && i != sheetPick && i != here)) continue;
                ImVec2 p = toScreen(s.u, s.v);
                if (!inView(p)) continue;
                float r = front ? std::max(rad, S(13.5f)) * (i == hot ? 1.1f : 1.0f) : rad;
                bool pin = r >= S(8);
                ImVec2 hp = pin ? MapPinHead(p, r) : p;
                if (i == sheetPick || i == here) {
                    float t = (float)std::fmod(ImGui::GetTime(), 1.4) / 1.4f;
                    dl->AddEllipse(p, ImVec2(S(6) + t * S(16), (S(6) + t * S(16)) * 0.42f), Accent(0.9f * (1.0f - t)), 0.0f, 32, S(2));
                    dl->AddEllipse(p, ImVec2(S(7), S(3)), White(0.9f), 0.0f, 24, S(1.5f));
                }
                if (pin) MapPin(dl, p, r, kindTint(s.kind, 1.0f), kindIcon(s.kind));
                else MapPip(dl, p, r, kindTint(s.kind, 1.0f));
                if (i == here) {
                    const char* yt = "You are in this area";
                    ImVec2 ts = Measure(T().semibold, 11, yt);
                    ImVec2 pa(std::floor(p.x - ts.x * 0.5f - S(7)), std::floor(hp.y - r - S(14) - ts.y - S(6)));
                    ImVec2 pz(pa.x + ts.x + S(14), pa.y + ts.y + S(6));
                    dl->AddRectFilled(pa, pz, Accent());
                    Text(dl, T().semibold, 11, ImVec2(pa.x + S(7), pa.y + S(3)), White(), yt);
                }
                if (names || front) {
                    ImVec2 ts = Measure(T().medium, 12, s.name.c_str());
                    ImVec2 tp(std::floor(p.x + r + S(6)), std::floor(hp.y - ts.y * 0.5f));
                    if (front || room(ImVec2(tp.x - S(2), tp.y), ImVec2(tp.x + ts.x + S(6), tp.y + ts.y))) {
                        if (front) dl->AddRectFilled(ImVec2(tp.x - S(5), tp.y - S(3)), ImVec2(tp.x + ts.x + S(5), tp.y + ts.y + S(3)), Black(0.72f));
                        Text(dl, T().medium, 12, ImVec2(tp.x + 1, tp.y + 1), Black(0.85f), s.name.c_str());
                        Text(dl, T().medium, 12, tp, White(0.96f), s.name.c_str());
                    }
                }
            }
        if (sheetPick >= 0) {
            const core::SheetSpot& s = m.sheetSpots[sheetPick];
            float cw = std::min(S(300), lw - S(80)), pad = S(14), inner = cw - pad * 2;
            float nh = 0.0f;
            if (!s.note.empty()) {
                ImGui::PushFont(T().regular, S(12));
                nh = ImGui::CalcTextSize(s.note.c_str(), nullptr, false, inner).y;
                ImGui::PopFont();
            }
            ImVec2 ka(a.x + S(12), a.y + S(12)), kb(ka.x + cw, ka.y + pad + S(16) + S(24) + (nh > 0.0f ? nh + S(6) : 0.0f) + pad);
            dl->AddRectFilled(ka, kb, Bg(0.94f));
            dl->AddRect(ka, kb, White(0.10f));
            dl->AddRectFilled(ka, ImVec2(ka.x + S(3), kb.y), kindCol(s.kind, 1.0f));
            MapBadge(dl, ImVec2(kb.x - pad - S(15), ka.y + pad + S(15)), S(15), kindTint(s.kind, 1.0f), kindIcon(s.kind));
            UpperFit(dl, T().semibold, 10, ImVec2(ka.x + pad, ka.y + pad), inner - S(40), kindCol(s.kind, 1.0f), m.sheetKinds[s.kind].name.c_str());
            TextFit(dl, T().semibold, 15, ImVec2(ka.x + pad, ka.y + pad + S(16)), inner - S(40), White(0.97f), s.name.c_str());
            if (nh > 0.0f) Text(dl, T().regular, 12, ImVec2(ka.x + pad, ka.y + pad + S(40)), White(0.7f), s.note.c_str(), inner);
        }
        TextRight(dl, T().regular, 11, ImVec2(q.x - S(14), q.y - S(24)), White(0.45f), "Drag to move  \xc2\xb7  scroll to zoom  \xc2\xb7  double-click to fit");
        dl->PopClipRect();
        if (released && !sheetDragged && hov) sheetPick = hot;
        if (hot >= 0) {
            const core::SheetSpot& s = m.sheetSpots[hot];
            std::string tip = s.note.empty() ? s.name : s.name + "\n" + s.note;
            Tip(tip.c_str());
        }
        float bsz = S(34);
        ImVec2 bp(q.x - bsz - S(10), a.y + S(10));
        if (IconButton("sheetzin", ICON_ZOOM_IN, bp, bsz)) {
            sheetFly = 1.0f;
            sheetFlyU = sheetCu;
            sheetFlyV = sheetCv;
            sheetFlyRel = std::clamp(sheetRel * 1.6f, 0.8f, 12.0f);
        }
        if (IconButton("sheetzout", ICON_ZOOM_OUT, ImVec2(bp.x, bp.y + bsz + S(6)), bsz)) {
            sheetFly = 1.0f;
            sheetFlyU = sheetCu;
            sheetFlyV = sheetCv;
            sheetFlyRel = std::clamp(sheetRel / 1.6f, 0.8f, 12.0f);
        }
        if (IconButton("sheetfit", ICON_MAXIMIZE, ImVec2(bp.x, bp.y + (bsz + S(6)) * 2), bsz)) {
            sheetFly = 1.0f;
            sheetFlyU = sheetFlyV = 0.5f;
            sheetFlyRel = 1.0f;
        }
    } else {
        Empty(dl, a, ImVec2(lw, H), ICON_MAP, sh.failed ? "This map picture could not be loaded" : "Loading the map picture...");
    }
    dl->AddRect(a, q, White(0.06f));

    ImVec2 rp(b.x + lw + gap, b.y);
    Panel(dl, rp, ImVec2(rw, H));
    float x = rp.x + S(12), y = rp.y + S(12), iw = rw - S(24), bottom = rp.y + H - S(10);
    auto sub = [&](ImDrawList* to, float tx, float ly, float tw, const core::MapSheet& s) {
        if (s.dlc) {
            ImVec2 ds = MeasureUpper(T().semibold, 9.5f, "DLC");
            ImVec2 ca(tx, ly), cb(tx + ds.x + S(14), ly + S(16));
            Para(to, ca, cb, Accent());
            Upper(to, T().semibold, 9.5f, ImVec2(ca.x + S(7), ca.y + (S(16) - ds.y) * 0.5f), White(0.95f), "DLC");
            if (!s.note.empty()) TextFit(to, T().regular, 11, ImVec2(cb.x + S(8), ly + S(1)), tx + tw - cb.x - S(8), White(0.45f), s.note.c_str());
        } else {
            TextFit(to, T().regular, 11, ImVec2(tx, ly + S(1)), tw, White(0.45f), s.note.empty() ? "Main game" : s.note.c_str());
        }
    };
    {
        ImVec2 ra(x, y), rb(x + iw, y + S(52));
        ImGui::SetCursorScreenPos(ra);
        if (ImGui::InvisibleButton("sheetpicker", ImVec2(iw, S(52)))) sheetPicking = !sheetPicking;
        bool ph = ImGui::IsItemHovered();
        dl->AddRectFilled(ra, rb, sheetPicking ? Accent(0.16f) : White(ph ? 0.08f : 0.05f));
        dl->AddRect(ra, rb, sheetPicking ? Accent(0.7f) : White(ph ? 0.14f : 0.08f));
        ImVec2 ic(ra.x + S(20), (ra.y + rb.y) * 0.5f);
        dl->AddCircleFilled(ic, S(10), sh.dlc ? Accent() : White(0.85f), 20);
        Icon(dl, ic, S(11.5f), sh.dlc ? White() : Black(0.8f), sh.dlc ? ICON_PACKAGE : ICON_GLOBE);
        float tx = ra.x + S(38), tw = rb.x - S(30) - tx;
        TextFit(dl, T().medium, 13, ImVec2(tx, ra.y + S(8)), tw, White(0.95f), sh.name.c_str());
        sub(dl, tx, ra.y + S(29), tw, sh);
        Icon(dl, ImVec2(rb.x - S(15), ic.y), S(14), White(ph || sheetPicking ? 0.9f : 0.6f), sheetPicking ? ICON_CHEVRON_UP : ICON_CHEVRON_DOWN);
        if (ph && !sheetPicking) Tip("Pick another map");
        y += S(64);
    }
    if (sheetPicking) {
        Label(dl, ImVec2(x, y), "PICK A MAP");
        y += S(20);
        float lh = bottom - y;
        if (lh <= S(40)) return;
        ImGui::SetCursorScreenPos(ImVec2(x - S(6), y));
        ImGui::BeginChild("sheetlist", ImVec2(iw + S(12), lh), 0, ImGuiWindowFlags_NoBackground);
        ImDrawList* cl = ImGui::GetWindowDrawList();
        float rwid = ImGui::GetContentRegionAvail().x, rh = S(46);
        ImVec2 lo = ImGui::GetCursorScreenPos();
        for (int s = 0; s < sc; ++s) {
            const core::MapSheet& ms = m.mapSheets[s];
            ImVec2 p(lo.x, lo.y + rh * s);
            if (!ImGui::IsRectVisible(p, ImVec2(p.x + rwid, p.y + rh))) continue;
            ImGui::SetCursorScreenPos(p);
            ImGui::PushID(s);
            bool hit = ImGui::InvisibleButton("sh", ImVec2(rwid, rh));
            bool hv = ImGui::IsItemHovered();
            ImGui::PopID();
            bool sel = s == sheetSel;
            ImVec2 pb(p.x + rwid, p.y + rh);
            if (sel) {
                cl->AddRectFilled(p, pb, Accent(0.16f));
                cl->AddRectFilled(p, ImVec2(p.x + S(3), pb.y), Accent());
            } else if (hv) {
                cl->AddRectFilled(p, pb, White(0.04f));
            }
            ImVec2 ic(p.x + S(20), p.y + rh * 0.5f);
            cl->AddCircleFilled(ic, S(9), ms.dlc ? Accent() : White(0.85f), 18);
            Icon(cl, ic, S(10.5f), ms.dlc ? White() : Black(0.8f), ms.dlc ? ICON_PACKAGE : ICON_GLOBE);
            int n = 0;
            for (const core::SheetSpot& sp : m.sheetSpots) n += sp.sheet == s ? 1 : 0;
            std::string cnt = n > 0 ? std::to_string(n) : std::string();
            float cntW = cnt.empty() ? 0.0f : Measure(T().regular, 11.5f, cnt.c_str()).x + S(8);
            float tx = p.x + S(38), tw = rwid - S(46) - cntW;
            TextFit(cl, T().medium, 12.5f, ImVec2(tx, p.y + S(6)), tw, White(0.92f), ms.name.c_str());
            sub(cl, tx, p.y + S(25), tw, ms);
            if (!cnt.empty()) TextRight(cl, T().regular, 11.5f, ImVec2(pb.x - S(8), p.y + S(7)), White(0.4f), cnt.c_str());
            if (hit) {
                if (!sel) {
                    sheetSel = s;
                    sheetRel = 1.0f;
                    sheetCu = sheetCv = 0.5f;
                    sheetFly = 0.0f;
                    sheetPick = -1;
                }
                sheetPicking = false;
            }
        }
        ImGui::SetCursorScreenPos(ImVec2(lo.x, lo.y + rh * sc));
        ImGui::Dummy(ImVec2(1, 1));
        ImGui::EndChild();
        return;
    }
    float sideH = bottom - y;
    if (sideH <= S(40)) return;
    ImGui::SetCursorScreenPos(ImVec2(x - S(6), y));
    ImGui::BeginChild("sheetside", ImVec2(iw + S(12), sideH), 0, ImGuiWindowFlags_NoBackground);
    ImDrawList* cl = ImGui::GetWindowDrawList();
    ImVec2 co = ImGui::GetCursorScreenPos();
    float rwid = ImGui::GetContentRegionAvail().x;
    float cx = co.x + S(6), cw = rwid - S(12), cy = co.y;
    Input("sheetsearch", &sheetSearch, "Search places", ImVec2(cx, cy), cw, ICON_SEARCH);
    cy += S(46);
    if (kc > 0) {
        Label(cl, ImVec2(cx, cy), "SHOW");
        cy += S(18);
        for (int k = 0; k < kc; ++k) {
            ImVec2 ra(co.x, cy), rb(co.x + rwid, cy + S(26));
            ImGui::SetCursorScreenPos(ra);
            ImGui::PushID(700 + k);
            if (ImGui::InvisibleButton("kind", ImVec2(rb.x - ra.x, rb.y - ra.y))) sheetHidden[k] = !sheetHidden[k];
            bool kh = ImGui::IsItemHovered();
            ImGui::PopID();
            bool on = !sheetHidden[k];
            if (kh) cl->AddRectFilled(ra, rb, White(0.04f));
            ImVec2 kp(ra.x + S(16), (ra.y + rb.y) * 0.5f);
            MapBadge(cl, kp, S(10.5f), kindTint(k, on ? 1.0f : 0.35f), kindIcon(k));
            ImVec2 bx(rb.x - S(22), kp.y - S(7)), by(rb.x - S(8), kp.y + S(7));
            int n = 0;
            for (int i : onSheet) n += m.sheetSpots[i].kind == k ? 1 : 0;
            std::string cnt = std::to_string(n);
            float cntW = Measure(T().regular, 11.5f, cnt.c_str()).x;
            TextFit(cl, T().medium, 12.5f, ImVec2(ra.x + S(32), ra.y + S(5)), bx.x - S(16) - cntW - (ra.x + S(32)), White(on ? 0.92f : 0.4f),
                    m.sheetKinds[k].name.c_str());
            TextRight(cl, T().regular, 11.5f, ImVec2(bx.x - S(8), ra.y + S(6)), White(0.4f), cnt.c_str());
            if (on) {
                cl->AddRectFilled(bx, by, Accent());
                Icon(cl, ImVec2((bx.x + by.x) * 0.5f, (bx.y + by.y) * 0.5f), S(10), White(), ICON_CHECK);
            } else {
                cl->AddRect(bx, by, White(0.25f), 0.0f, S(1.5f));
            }
            cy += S(26);
        }
        cy += S(8);
    }
    cl->AddLine(ImVec2(cx, cy), ImVec2(cx + cw, cy), White(0.06f));
    cy += S(10);
    std::vector<int> list;
    for (int i : onSheet)
        if (visible(m.sheetSpots[i])) list.push_back(i);
    std::string head = "PLACES (" + std::to_string(list.size()) + ")";
    Label(cl, ImVec2(cx, cy), head.c_str());
    cy += S(20);
    if (list.empty()) {
        Text(cl, T().regular, 12, ImVec2(cx + S(4), cy + S(6)), White(0.45f), "Nothing found");
        cy += S(30);
    }
    float rh = S(42);
    for (int i : list) {
        const core::SheetSpot& s = m.sheetSpots[i];
        ImVec2 p(co.x, cy), pb(co.x + rwid, cy + rh);
        cy += rh;
        if (!ImGui::IsRectVisible(p, pb)) continue;
        ImGui::SetCursorScreenPos(p);
        ImGui::PushID(i);
        bool hit = ImGui::InvisibleButton("sp", ImVec2(rwid, rh));
        bool hv = ImGui::IsItemHovered();
        ImGui::PopID();
        if (i == sheetPick) {
            cl->AddRectFilled(p, pb, Accent(0.16f));
            cl->AddRectFilled(p, ImVec2(p.x + S(3), pb.y), Accent());
        } else if (hv) {
            cl->AddRectFilled(p, pb, White(0.04f));
        }
        ImVec2 ic(p.x + S(18), p.y + rh * 0.5f);
        MapBadge(cl, ic, S(11), kindTint(s.kind, 1.0f), kindIcon(s.kind));
        float tw = rwid - S(42);
        TextFit(cl, T().medium, 12.5f, ImVec2(p.x + S(34), p.y + S(5)), tw, White(0.92f), s.name.c_str());
        TextFit(cl, T().regular, 11, ImVec2(p.x + S(34), p.y + S(23)), tw, White(0.45f), s.note.empty() ? m.sheetKinds[s.kind].name.c_str() : s.note.c_str());
        if (hv && !s.note.empty()) {
            std::string tip = s.name + "\n" + s.note;
            Tip(tip.c_str());
        }
        if (hit) {
            sheetPick = i;
            sheetFly = 1.0f;
            sheetFlyU = s.u;
            sheetFlyV = s.v;
            sheetFlyRel = std::clamp(std::max(sheetRel, 4.0f), 0.8f, 12.0f);
        }
    }
    ImGui::SetCursorScreenPos(ImVec2(co.x, cy));
    ImGui::Dummy(ImVec2(1, 1));
    ImGui::EndChild();
}

void Menu::HubPage() {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 o = ImGui::GetCursorScreenPos();
    float W = ImGui::GetContentRegionAvail().x;
    bool allowed = m.cheatsAllowed();
    float y = o.y;
    char buf[160];

    auto baseRow = [&](const core::BaseInfo& bi, int i) {
        ImVec2 p(o.x, y);
        float h = S(64);
        Panel(dl, p, ImVec2(W, h));
        dl->AddRectFilled(ImVec2(p.x + S(14), p.y + S(14)), ImVec2(p.x + S(50), p.y + S(50)), Accent(0.10f));
        Icon(dl, ImVec2(p.x + S(32), p.y + S(32)), S(17), Accent(), ICON_HOUSE);
        std::snprintf(buf, sizeof(buf), "%d pieces  \xc2\xb7  %s", bi.pieces, bi.date.c_str());
        float tw = W - S(64) - S(260);
        TextFit(dl, T().medium, 14, ImVec2(p.x + S(64), p.y + S(14)), tw, White(0.95f), bi.name.c_str());
        TextFit(dl, T().regular, 12, ImVec2(p.x + S(64), p.y + S(35)), tw, White(0.46f), buf);
        ImGui::PushID(i);
        float bx = p.x + W - S(14), byy = p.y + S(16);
        if (IconButton("del", ICON_TRASH_2, ImVec2(bx - S(32), byy), S(32), (bool)m.deleteBase, true)) {
            core::BaseInfo copy = bi;
            Ask("Delete this base file?", "\"" + bi.name + "\" is removed from your saved bases. Bases already placed in the game stay.",
                "Delete", [this, copy] {
                    if (m.deleteBase) m.deleteBase(copy);
                    if (!remote) Notify("Deleted " + copy.name, ICON_TRASH_2);
                });
        }
        if (Button("place", "Place copy", ImVec2(bx - S(40) - S(96), byy), ImVec2(S(96), S(32)), Btn::Tint, nullptr,
                   m.placeBase && allowed && m.inWorld)) {
            core::BaseInfo copy = bi;
            Ask("Place a copy of \"" + bi.name + "\"?",
                "Experimental: the copy appears 30 m in front of you. Your save files are backed up first. Try it in a test save.",
                "Place", [this, copy] {
                    if (m.backupSaves && !embedded) {
                        std::string path = m.backupSaves();
                        if (path.empty()) {
                            Notify("Backup failed, nothing was placed", ICON_TRIANGLE_ALERT);
                            return;
                        }
                        m.lastBackup = path;
                    }
                    if (m.placeBase) m.placeBase(copy);
                    if (!remote) Notify("Placing " + copy.name + "\xe2\x80\xa6", ICON_HOUSE);
                });
        }
        if (Button("prev", "Preview", ImVec2(bx - S(40) - S(96) - S(8) - S(88), byy), ImVec2(S(88), S(32)), Btn::Ghost, nullptr,
                   m.previewBase && allowed)) {
            m.previewBase(bi);
            if (!remote) Notify("Ghost preview of " + bi.name, ICON_EYE);
        }
        ImGui::PopID();
        y += h + S(8);
    };

    float bw = S(176);
    Input("basename", &baseName, "Name for the base near you", ImVec2(o.x, y), W - bw - S(8), ICON_HOUSE);
    if (Button("savebase", "Save nearby base", ImVec2(o.x + W - bw, y), ImVec2(bw, S(36)), Btn::Primary, ICON_SAVE,
               m.saveBase && m.inWorld)) {
        std::string name = baseName.empty() ? "Base " + std::to_string(m.localBases.size() + 1) : baseName;
        m.saveBase(name);
        baseName.clear();
        if (!remote) Notify("Saved " + name, ICON_SAVE);
    }
    y += S(44);
    Text(dl, T().regular, 12, ImVec2(o.x + S(2), y), White(0.42f), "Saves the base you are in, or the closest one within 150 m (rooms and corridors).");
    y += S(28);

    Panel(dl, ImVec2(o.x, y), ImVec2(W, S(52) + S(8)));
    if (ToggleRow("legs", ImVec2(o.x + S(8), y + S(4)), W - S(16), "Foundation legs reach the seabed",
                  "Legs stretch down to the ground when a base is placed", &m.legsToSeabed, true))
        Notify(m.legsToSeabed ? "Legs reach the seabed" : "Legs keep their saved length", ICON_CHECK);
    y += S(60) + S(12);

    if (m.ghostActive) {
        ImVec2 p(o.x, y);
        dl->AddRectFilled(p, ImVec2(p.x + W, p.y + S(52)), Accent(0.10f));
        dl->AddRect(p, ImVec2(p.x + W, p.y + S(52)), Accent(0.35f));
        Icon(dl, ImVec2(p.x + S(24), p.y + S(26)), S(16), Accent(), ICON_EYE);
        std::string t = "Previewing \"" + m.ghostName + "\". Move to where you want it.";
        TextFit(dl, T().medium, 13, ImVec2(p.x + S(44), p.y + S(17)), W - S(260), Accent(), t.c_str());
        if (Button("gplace", "Place here", ImVec2(p.x + W - S(10) - S(100), p.y + S(10)), ImVec2(S(100), S(32)), Btn::Primary, nullptr,
                   (bool)m.confirmGhost)) {
            std::string placed = m.ghostName;
            m.confirmGhost();
            if (!remote) Notify("Placed " + placed, ICON_HOUSE);
        }
        if (Button("gcancel", "Cancel", ImVec2(p.x + W - S(10) - S(100) - S(8) - S(76), p.y + S(10)), ImVec2(S(76), S(32)), Btn::Ghost,
                   nullptr, (bool)m.cancelGhost))
            m.cancelGhost();
        y += S(64);
    }
    if (m.localBases.empty()) {
        Empty(dl, ImVec2(o.x, y), ImVec2(W, S(140)), ICON_HOUSE, "No saved bases yet");
        y += S(140);
    }
    for (int i = 0; i < (int)m.localBases.size(); ++i) baseRow(m.localBases[i], i);
    ImGui::SetCursorScreenPos(o);
    ImGui::Dummy(ImVec2(W, y - o.y));
}

void Menu::LegitPage() {
    m.legitVisible = true;
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 o = ImGui::GetCursorScreenPos();
    ImVec2 av = ImGui::GetContentRegionAvail();
    float W = av.x;
    float y = o.y;
    bool allowed = m.cheatsAllowed() && (bool)m.progressAction && m.inWorld;
    const core::ProgressWords& pw = m.progressWords;
    char buf[160];

    float oh = S(104);
    Panel(dl, ImVec2(o.x, y), ImVec2(W, oh));
    int done = 0, total = 0;
    for (const core::ProgressStat& s : m.progressStats) {
        done += s.done;
        total += s.total;
    }
    float overall = total ? (float)done / (float)total : 0.0f;
    if (pw.counts) std::snprintf(buf, sizeof(buf), "%d", done);
    else std::snprintf(buf, sizeof(buf), "%d%%", (int)std::round(overall * 100));
    Text(dl, T().semibold, 10.5f, ImVec2(o.x + S(16), y + S(16)), White(0.42f), pw.title.c_str());
    Text(dl, T().semibold, 26, ImVec2(o.x + S(16), y + S(36)), m.progressStats.empty() ? White(0.3f) : Accent(), m.progressStats.empty() ? "--" : buf);
    float subW = W - S(32);
    if (m.inWorld && !m.progressStage.empty()) {
        std::string stage = "Showing what fits " + m.progressStage + " and the next step";
        float stageW = std::min(Measure(T().regular, 11.5f, stage.c_str()).x, (W - S(32)) * 0.5f);
        TextFit(dl, T().regular, 11.5f, ImVec2(o.x + W - S(16) - stageW, y + S(74)), stageW, Accent(0.75f), stage.c_str());
        subW -= stageW + S(16);
    }
    TextFit(dl, T().regular, 11.5f, ImVec2(o.x + S(16), y + S(74)), subW, White(0.42f), m.inWorld ? pw.sub.c_str() : pw.noSave.c_str());
    float sx = o.x + S(120), sw = W - S(120) - S(16);
    int ns = (int)m.progressStats.size();
    if (ns > 0) {
        float cw = (sw - S(12) * (ns - 1)) / ns;
        for (int i = 0; i < ns; ++i) {
            const core::ProgressStat& s = m.progressStats[i];
            float px = sx + i * (cw + S(12));
            if (pw.counts) std::snprintf(buf, sizeof(buf), "%d", s.done);
            else std::snprintf(buf, sizeof(buf), "%d / %d", s.done, s.total);
            TextFit(dl, T().medium, 12.5f, ImVec2(px, y + S(30)), cw - Measure(T().regular, 11.5f, buf).x - S(8), White(0.85f), s.name.c_str());
            TextRight(dl, T().regular, 11.5f, ImVec2(px + cw, y + S(31)), White(0.45f), buf);
            float f = s.total ? (float)s.done / (float)s.total : 0.0f;
            ImGui::PushID(i);
            float fa = Ease(ImGui::GetID("pf"), f, 10.0f, f);
            ImGui::PopID();
            dl->AddRectFilled(ImVec2(px, y + S(56)), ImVec2(px + cw, y + S(62)), White(0.08f));
            if (fa > 0.003f) dl->AddRectFilled(ImVec2(px, y + S(56)), ImVec2(px + cw * fa, y + S(62)), Accent());
        }
    }
    y += oh + S(16);

    const char* seg[4] = {pw.tabs[0].c_str(), pw.tabs[1].c_str(), pw.tabs[2].c_str(), pw.tabs[3].c_str()};
    if (Segmented("progseg", seg, 4, &progSub, ImVec2(o.x, y), S(380))) {
        SetAnim(ImGui::GetID("progfade"), 0.0f);
        progSearch.clear();
    }
    float iw = W - S(380) - S(12);
    Input("progsearch", &progSearch, "Search", ImVec2(o.x + S(392), y), iw, ICON_SEARCH);
    y += S(48);

    std::vector<core::ProgressEntry>& list = m.progress[progSub];
    std::string q = Lower(progSearch);
    std::vector<int> rows;
    for (int i = 0; i < (int)list.size(); ++i) {
        const core::ProgressEntry& e = list[i];
        if (!q.empty() && Lower(e.name).find(q) == std::string::npos) continue;
        rows.push_back(i);
    }
    std::stable_sort(rows.begin(), rows.end(), [&](int a, int b) {
        if (list[a].done != list[b].done) return !list[a].done;
        return list[a].order < list[b].order;
    });

    ImVec2 lp(o.x, y), ls(W, o.y + av.y - y);
    Panel(dl, lp, ls);
    static const char* defaultIcon[] = {ICON_HAMMER, ICON_MAP_PIN, ICON_SEARCH, ICON_PACKAGE};
    const char* kindIcon[4];
    for (int i = 0; i < 4; ++i) kindIcon[i] = pw.icons[i] ? pw.icons[i] : defaultIcon[i];
    if (rows.empty()) {
        Empty(dl, lp, ls, kindIcon[progSub],
              !list.empty()          ? "Nothing matches"
              : embedded && !remote ? pw.offline.c_str()
                                    : pw.empty[progSub].c_str());
    } else {
        float fade = Ease(ImGui::GetID("progfade"), 1.0f, 14.0f, 1.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_Alpha, ImGui::GetStyle().Alpha * fade);
        ImGui::SetCursorScreenPos(ImVec2(lp.x + S(6), lp.y + S(6)));
        ImGui::BeginChild("proglist", ImVec2(ls.x - S(12), ls.y - S(12)), 0, ImGuiWindowFlags_NoBackground);
        ImDrawList* cl = ImGui::GetWindowDrawList();
        float rh = S(48), rw = ImGui::GetContentRegionAvail().x;
        const core::Marker* me = m.player();
        ImGuiListClipper clip;
        clip.Begin((int)rows.size(), rh);
        while (clip.Step()) {
            for (int r = clip.DisplayStart; r < clip.DisplayEnd; ++r) {
                const core::ProgressEntry& e = list[rows[r]];
                ImVec2 rp = ImGui::GetCursorScreenPos();
                ImGui::PushID(rows[r]);
                ImGui::SetNextItemAllowOverlap();
                ImGui::InvisibleButton("row", ImVec2(rw, rh - S(4)));
                float hv = Ease(ImGui::GetID("h"), ImGui::IsItemHovered() ? 1.0f : 0.0f, 18.0f);
                if (hv > 0.01f) cl->AddRectFilled(rp, ImVec2(rp.x + rw, rp.y + rh - S(4)), White(0.04f * hv));
                float dim = e.done ? 0.5f : 1.0f;
                auto ic = m.icons.find(e.icon);
                if (m.iconTexture && !e.icon.empty() && ic != m.icons.end()) {
                    const auto& u = ic->second;
                    cl->AddImage((ImTextureID)m.iconTexture, ImVec2(rp.x + S(8), rp.y + S(6)), ImVec2(rp.x + S(40), rp.y + S(38)),
                                 ImVec2(u[0], u[1]), ImVec2(u[2], u[3]), ImGui::GetColorU32(ImVec4(1, 1, 1, dim)));
                } else {
                    cl->AddRectFilled(ImVec2(rp.x + S(8), rp.y + S(6)), ImVec2(rp.x + S(40), rp.y + S(38)), Accent(0.10f * dim));
                    Icon(cl, ImVec2(rp.x + S(24), rp.y + S(22)), S(15), Accent(dim), kindIcon[progSub]);
                }
                float tw = rw - S(52) - S(210);
                TextFit(cl, T().medium, 13.5f, ImVec2(rp.x + S(52), rp.y + S(7)), tw, White(0.95f * dim), e.name.c_str());
                std::string detail = e.detail;
                if (pw.away[progSub] && e.hasPos && me) {
                    std::snprintf(buf, sizeof(buf), "%.0f m away", std::hypot(e.x - me->x, e.y - me->y));
                    detail = detail.empty() ? std::string(buf) : detail + "  \xc2\xb7  " + buf;
                }
                TextFit(cl, T().regular, 11.5f, ImVec2(rp.x + S(52), rp.y + S(26)), tw, White(0.45f * dim), detail.c_str());
                float bx = rp.x + rw - S(8);
                if (e.done && pw.showDone[progSub]) {
                    ImVec2 ts = Measure(T().medium, 12, "Done");
                    Icon(cl, ImVec2(bx - ts.x - S(14), rp.y + S(22)), S(13), Accent(0.8f), ICON_CHECK);
                    Text(cl, T().medium, 12, ImVec2(bx - ts.x, rp.y + S(22) - ts.y * 0.5f), Accent(0.8f), "Done");
                } else if (Button("act", pw.actions[progSub].c_str(), ImVec2(bx - S(100), rp.y + S(6)), ImVec2(S(100), S(32)), Btn::Tint,
                                  nullptr, allowed)) {
                    core::ProgressEntry copy = e;
                    m.progressAction(progSub, copy);
                    if (!remote) Notify(pw.doing[progSub] + copy.name, pw.away[progSub] ? ICON_MAP_PIN : progSub == 3 ? ICON_CHECK : ICON_REFRESH_CW);
                }
                ImGui::PopID();
            }
        }
        ImGui::EndChild();
        ImGui::PopStyleVar();
    }
    ImGui::SetCursorScreenPos(o);
    ImGui::Dummy(av);
}
void Menu::AllOff(bool on) {
    auto run = [this, on] {
        Feature* cam = m.find("free_camera");
        bool was = cam && cam->on;
        bool any = m.waitCount() > 0;
        if (m.allOff) m.allOff(on);
        else core::UnselectAll(m, on);
        if (!remote) {
            if (on) Notify("Everything is off", ICON_X);
            else if (!any) Notify("Unselect all is off", ICON_CHECK);
            else Notify(m.waitCount() ? "Your modules turn back on when the game is ready" : "Your modules are back on", ICON_CHECK);
        }
        if (cam && cam->on && !was && !embedded) Unfocus();
    };
    if (on) {
        if (unlockPending) unlockCancel = true;
        run();
        return;
    }
    for (const auto& h : m.held) {
        const Feature* f = m.find(h.first);
        if (!f || !f->available || h.first.rfind("unlock_", 0) != 0) continue;
        WithBackup(run);
        return;
    }
    run();
}

void Menu::ClearAll() {
    if (unlockPending) unlockCancel = true;
    if (m.clearAll) m.clearAll();
    else core::ClearAll(m);
    if (!remote) Notify("Everything is off and nothing is remembered", ICON_X);
}

void Menu::AllOffCard(Masonry& ms) {
    const Feature* first = nullptr;
    bool usable = false;
    for (const Feature& f : m.features) {
        if (!f.counts || f.building || (f.kind != Kind::Toggle && f.kind != Kind::Slider)) continue;
        if (!first) first = &f;
        usable = usable || f.available;
    }
    if (!first) return;
    float w = ms.colW;
    float h = S(38) + S(52) * 2 + S(8);
    ImVec2 p = ms.Place(h);
    float y = CardBegin(p, w, h, "Modules");
    bool enabled = !embedded || remote || usable || m.unselected;
    std::string hint = enabled ? core::UnselectHint(m) : first->missing;
    bool v = m.unselected;
    if (ToggleRow("alloff", ImVec2(p.x + S(8), y), w - S(16), "Unselect all", hint.c_str(), &v, enabled, enabled ? nullptr : hint.c_str(), !enabled))
        AllOff(v);
    y += S(52);
    std::string clearHint = enabled ? core::ClearHint(m) : first->missing;
    float bw = S(84);
    RowBase("clearall", ImVec2(p.x + S(8), y), w - S(16), S(52), "Unselect all completely", clearHint.c_str(), enabled, enabled ? nullptr : clearHint.c_str(),
            bw + S(8));
    if (Button("act_clearall", "Apply", ImVec2(p.x + w - S(16) - bw, y + S(11)), ImVec2(bw, S(30)), Btn::Act, nullptr, enabled))
        ClearAll();
}

void Menu::SettingsPage() {
    Masonry ms = BeginMasonry();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    float w = ms.colW;

    AllOffCard(ms);
    {
        float h = S(38) + S(44) * 2 + S(8);
        ImVec2 p = ms.Place(h);
        float y = CardBegin(p, w, h, "Menu keys");
        RowBase("kopen", ImVec2(p.x + S(8), y), w - S(16), S(44), "Open / close menu", "", true, nullptr, S(110));
        KeyChip("kopen", ImVec2(p.x + w - S(16), y + S(22)), &m.keyOpen);
        y += S(44);
        RowBase("kunload", ImVec2(p.x + S(8), y), w - S(16), S(44), "Unload menu from the game", "", true, nullptr, S(110));
        KeyChip("kunload", ImVec2(p.x + w - S(16), y + S(22)), &m.keyUnload);
        if (!m.keyOpen) m.keyOpen = ImGuiKey_Insert;
        if (!m.keyUnload) m.keyUnload = ImGuiKey_End;
    }
    if (!m.settingsCard.empty()) {
        std::vector<Feature*> rows;
        for (Feature& f : m.features)
            if (f.tab == core::Tab::Settings && (f.kind == Kind::Toggle || f.kind == Kind::Slider)) rows.push_back(&f);
        if (!rows.empty()) {
            float h = S(38) + S(8);
            for (const Feature* f : rows) h += f->kind == Kind::Slider ? S(60) : f->hint.empty() ? S(40) : S(52);
            ImVec2 p = ms.Place(h);
            float y = CardBegin(p, w, h, m.settingsCard.c_str());
            for (Feature* f : rows) {
                const char* tip = f->available ? nullptr : f->missing.c_str();
                if (f->kind == Kind::Toggle) {
                    bool v = f->on;
                    if (ToggleRow(f->id.c_str(), ImVec2(p.x + S(8), y), w - S(16), f->label.c_str(), f->hint.c_str(), &v, f->available, tip,
                                  !f->available))
                        Toggle(*f, v);
                    y += f->hint.empty() ? S(40) : S(52);
                } else {
                    float v = f->value;
                    if (SliderRow(f->id.c_str(), ImVec2(p.x + S(8), y), w - S(16), f->label.c_str(), &v, f->min, f->max, f->def, f->step,
                                  f->fmt.c_str(), 1.0f, f->available))
                        core::SetValue(m, *f, v);
                    y += S(60);
                }
            }
        }
    }
    {
        float h = S(38) + S(60) * 2 + S(52) + S(8);
        ImVec2 p = ms.Place(h);
        float y = CardBegin(p, w, h, "Appearance");
        bool active = false;
        SliderRow("scale", ImVec2(p.x + S(8), y), w - S(16), "Menu size", &scaleEdit, 0.8f, 1.4f, 1.0f, 0.05f, "%.0f%%", 100.0f, true, 0.0f,
                  &active);
        if (!active) m.menuScale = scaleEdit;
        y += S(60);
        SliderRow("opacity", ImVec2(p.x + S(8), y), w - S(16), "Background opacity", &m.menuOpacity, 0.5f, 1.0f, 0.78f, 0.01f, "%.0f%%",
                  100.0f, true);
        y += S(60);
        ToggleRow("blur", ImVec2(p.x + S(8), y), w - S(16), "Blur behind the menu", "Real frosted glass, costs a little FPS", &m.blur,
                  m.blurAvailable, m.blurAvailable ? nullptr : "Not built yet (last phase)", !m.blurAvailable);
    }
    {
        float h = S(38) + S(36) + S(42);
        ImVec2 p = ms.Place(h);
        float y = CardBegin(p, w, h, "Settings file");
        float bw = (w - S(32) - S(16)) / 3.0f;
        if (Button("save", "Save", ImVec2(p.x + S(16), y), ImVec2(bw, S(36)), Btn::Tint, ICON_SAVE))
            Notify(core::SaveSettings(m) ? "Settings saved" : "Could not write the settings file",
                   ICON_SAVE);
        if (Button("load", "Load", ImVec2(p.x + S(16) + bw + S(8), y), ImVec2(bw, S(36)), Btn::Ghost, ICON_FOLDER_OPEN)) {
            bool ok = core::LoadSettings(m);
            SyncFromModel();
            Notify(ok ? "Settings loaded" : "No settings file found", ICON_FOLDER_OPEN);
        }
        if (Button("reset", "Reset", ImVec2(p.x + S(16) + (bw + S(8)) * 2, y), ImVec2(bw, S(36)), Btn::Ghost, ICON_ROTATE_CCW)) {
            Ask("Reset all settings?", "Every cheat is switched off and all keys, sizes and sliders go back to their defaults.", "Reset",
                [this] {
                    core::ResetSettings(m);
                    SyncFromModel();
                    Notify("Settings reset", ICON_ROTATE_CCW);
                });
        }
        TextFit(dl, T().regular, 11.5f, ImVec2(p.x + S(16), y + S(46)), w - S(32), White(0.38f), m.settingsPath.c_str());
    }
    {
        float h = S(38) + S(36) + S(42);
        ImVec2 p = ms.Place(h);
        float y = CardBegin(p, w, h, "Save files");
        if (Button("backup", "Back up saves now", ImVec2(p.x + S(16), y), ImVec2(w - S(32), S(36)), Btn::Tint, ICON_ARCHIVE,
                   (bool)m.backupSaves)) {
            std::string path = m.backupSaves();
            if (path.empty()) {
                Notify("Backup failed", ICON_TRIANGLE_ALERT);
            } else {
                m.lastBackup = path;
                Notify("Saves backed up", ICON_ARCHIVE);
            }
        }
        std::string last = m.lastBackup.empty() ? "No backup made in this session" : "Last: " + m.lastBackup;
        TextFit(dl, T().regular, 11.5f, ImVec2(p.x + S(16), y + S(46)), w - S(32), White(0.38f), last.c_str());
    }
    {
        auto listed = [](const Feature& f) {
            return f.counts && (f.kind == Kind::Toggle || (f.kind == Kind::Action && !f.confirm && f.page.empty()));
        };
        int n = 0;
        for (const Feature& f : m.features) n += listed(f) ? 1 : 0;
        float h = S(38) + n * S(38) + S(8);
        ImVec2 p = ms.Place(h);
        float y = CardBegin(p, w, h, "Feature hotkeys");
        for (Feature& f : m.features) {
            if (!listed(f)) continue;
            std::string id = "hk_" + f.id;
            RowBase(id.c_str(), ImVec2(p.x + S(8), y), w - S(16), S(38), f.label.c_str(), "", true, nullptr, S(110));
            KeyChip(id.c_str(), ImVec2(p.x + w - S(16), y + S(19)), &f.key);
            y += S(38);
        }
    }
    ms.End();
}

}
