#include "ingame/cospage.h"
#include "ingame/roompage.h"
#include "ui/icons.h"
#include "ui/ui.h"
#include "vr/icons.h"
#include "vr/panel_ui.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <unordered_set>

namespace cospage {

namespace {

using namespace ui;

const size_t kMaxSearch = 16;
const char* const kChips[] = {"All", "Worn", "Head", "Face", "Body", "Hands", "Held"};
const int kChipCount = (int)(sizeof(kChips) / sizeof(kChips[0]));

int chip = All;
int page = 0;
bool keys = false;
std::string search;

bool Tab(const char* id, const char* label, ImVec2 pos, ImVec2 size, bool on) {
    ImGui::SetCursorScreenPos(pos);
    ImGui::PushID(id);
    bool pressed = ImGui::InvisibleButton("t", size);
    float h = Ease(ImGui::GetID("h"), ImGui::IsItemHovered() ? 1.0f : 0.0f, 18.0f);
    float s = Ease(ImGui::GetID("s"), on ? 1.0f : 0.0f, 18.0f, on ? 1.0f : 0.0f);
    ImGui::PopID();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 b(pos.x + size.x, pos.y + size.y);
    Para(dl, pos, b, Mix(ImVec4(1, 1, 1, 0.06f + 0.05f * h), T().accent, s));
    if (s < 0.99f) ParaLine(dl, pos, b, White(0.10f * (1.0f - s)));
    ImVec2 ts = Measure(T().semibold, 13, label);
    Text(dl, T().semibold, 13, ImVec2(std::floor(pos.x + (size.x - ts.x) * 0.5f), std::floor(pos.y + (size.y - ts.y) * 0.5f)),
         Mix(ImVec4(1, 1, 1, 0.65f + 0.3f * h), ImVec4(1, 1, 1, 1), s), label);
    return pressed;
}

bool Square(const char* id, const char* icon, ImVec2 pos, ImVec2 size, bool on) {
    ImGui::SetCursorScreenPos(pos);
    ImGui::PushID(id);
    bool pressed = ImGui::InvisibleButton("q", size);
    float h = Ease(ImGui::GetID("h"), ImGui::IsItemHovered() ? 1.0f : 0.0f, 18.0f);
    bool held = ImGui::IsItemActive();
    ImGui::PopID();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 b(pos.x + size.x, pos.y + size.y);
    if (on) Para(dl, pos, b, Accent(held ? 0.8f : 1.0f));
    else Para(dl, pos, b, White((0.06f + 0.06f * h) * (held ? 0.75f : 1.0f)));
    if (!on) ParaLine(dl, pos, b, White(0.11f));
    Icon(dl, ImVec2((pos.x + b.x) * 0.5f, (pos.y + b.y) * 0.5f), S(17), White(on ? 1.0f : 0.9f), icon);
    return pressed;
}

void SearchBox(ImDrawList* dl, ImVec2 a, ImVec2 b, const std::string& text, bool typing) {
    float dx = S(10);
    vrui::Slab(dl, a, b, White(0.06f), dx);
    vrui::SlabLine(dl, a, b, typing || !text.empty() ? Accent(0.7f) : White(0.14f), dx, S(1.5f));
    float cy = (a.y + b.y) * 0.5f;
    Icon(dl, ImVec2(a.x + dx + S(16), cy), S(15), White(0.5f), ICON_SEARCH);
    float x = a.x + dx + S(34);
    if (text.empty()) {
        const char* hint = typing ? "Type part of a name" : "Search cosmetics";
        ImVec2 ts = Measure(T().medium, 15, hint);
        Text(dl, T().medium, 15, ImVec2(x, std::floor(cy - ts.y * 0.5f)), White(0.38f), hint);
        return;
    }
    ImVec2 ts = Measure(T().semibold, 18, text.c_str());
    TextFit(dl, T().semibold, 18, ImVec2(x, std::floor(cy - ts.y * 0.5f)), b.x - x - dx - S(8), White(), text.c_str());
}

std::string Count(size_t n) { return std::to_string(n) + (n == 1 ? " cosmetic" : " cosmetics"); }

void Picture(ImDrawList* dl, const Thumb& ic, ImVec2 a, ImVec2 b, float alpha) {
    if (ic.tex == ImTextureID_Invalid || ic.pos.empty() || ic.pos.size() != ic.uv.size() || ic.idx.empty()) return;
    float side = std::min(b.x - a.x, b.y - a.y);
    if (side <= 1.0f) return;
    ImVec2 o(std::floor((a.x + b.x - side) * 0.5f), std::floor((a.y + b.y - side) * 0.5f));
    ImU32 col = IM_COL32(255, 255, 255, (int)(std::clamp(alpha, 0.0f, 1.0f) * 255.0f));
    dl->PushTexture(ImTextureRef(ic.tex));
    dl->PrimReserve((int)ic.idx.size(), (int)ic.pos.size());
    unsigned int base = dl->_VtxCurrentIdx;
    for (size_t i = 0; i < ic.pos.size(); ++i) dl->PrimWriteVtx(ImVec2(o.x + ic.pos[i].x * side, o.y + ic.pos[i].y * side), ic.uv[i], col);
    for (unsigned short k : ic.idx) dl->PrimWriteIdx((ImDrawIdx)(base + k));
    dl->PopTexture();
}

bool Tile(const char* id, const Entry& e, ImVec2 pos, ImVec2 size, bool on, bool wait, bool bad, const Thumb* pic, bool enabled) {
    ImGui::SetCursorScreenPos(pos);
    ImGui::PushID(id);
    bool pressed = ImGui::InvisibleButton("c", size) && enabled;
    bool hov = ImGui::IsItemHovered() && enabled;
    bool held = ImGui::IsItemActive() && enabled;
    float h = Ease(ImGui::GetID("h"), hov ? 1.0f : 0.0f, 18.0f);
    ImGui::PopID();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    float dim = enabled ? 1.0f : 0.38f, press = held ? 0.85f : 1.0f;
    ImVec2 b(pos.x + size.x, pos.y + size.y);
    float dx = S(10);
    if (on) {
        vrui::Slab(dl, pos, b, Accent((0.34f + 0.10f * h) * dim * press), dx);
        vrui::SlabLine(dl, pos, b, Accent(dim), dx, S(2));
    } else {
        vrui::Slab(dl, pos, b, Accent((0.10f + 0.08f * h) * dim * press), dx);
        vrui::SlabLine(dl, pos, b, Accent((bad ? 0.75f : 0.30f) * dim), dx, S(1));
    }
    float pad = S(6), nameH = S(15);
    ImVec2 pa(pos.x + dx * 0.5f + pad, pos.y + pad), pb(b.x - dx * 0.5f - pad, b.y - pad - nameH - S(3));
    if (pic) Picture(dl, *pic, pa, pb, dim);
    else Icon(dl, ImVec2((pa.x + pb.x) * 0.5f, (pa.y + pb.y) * 0.5f), S(22), Accent(0.6f * dim), e.held ? VRI_HAND : ICON_SHIRT);
    ImU32 fg = on ? White(dim) : Accent(dim);
    ImFont* font = on ? T().semibold : T().medium;
    float maxW = size.x - dx - S(8);
    ImVec2 ts = Measure(font, 12, e.name.c_str());
    float ny = b.y - pad - nameH;
    if (ts.x <= maxW) Text(dl, font, 12, ImVec2(std::floor(pos.x + (size.x - ts.x) * 0.5f), ny), fg, e.name.c_str());
    else TextFit(dl, font, 12, ImVec2(std::floor(pos.x + (size.x - maxW) * 0.5f), ny), maxW, fg, e.name.c_str());
    const char* badge = wait ? ICON_REFRESH_CW : on ? ICON_CHECK : bad ? ICON_TRIANGLE_ALERT : (e.held && pic) ? VRI_HAND : nullptr;
    if (badge) {
        ImVec2 c(b.x - S(15), pos.y + S(13));
        dl->AddCircleFilled(c, S(10), on || wait ? Accent(dim) : bad ? Danger(0.9f * dim) : White(0.16f * dim), 24);
        Icon(dl, c, S(12), White(dim), badge);
    }
    return pressed;
}

void Status(ImDrawList* dl, ImVec2 pos, float w, const View& v, bool shown, bool ready) {
    if (!v.inWorld)
        roompage::Line(dl, pos, w, ICON_INFO, White(0.55f), "Load into the game to wear cosmetics");
    else if (!ready)
        roompage::Line(dl, pos, w, ICON_REFRESH_CW, White(0.55f), "Loading the cosmetics list");
    else if (!v.loading.empty() && shown)
        roompage::Line(dl, pos, w, ICON_REFRESH_CW, Accent(), "Loading " + Count(v.loading.size()));
    else if (!v.worn.empty() && !shown)
        roompage::Line(dl, pos, w, ICON_EYE, White(0.55f), "Hidden, press Show to see them");
    else if (!v.worn.empty())
        roompage::Line(dl, pos, w, ICON_CIRCLE_CHECK, Good(), "Wearing " + Count(v.worn.size()) + ", only you see them");
    else
        roompage::Line(dl, pos, w, ICON_SHIRT, White(0.55f), "Pick cosmetics, only you see them");
}

std::vector<const Entry*> Pick(const View& v, const std::unordered_set<std::string>& worn) {
    std::vector<const Entry*> out;
    if (!v.items) return out;
    const std::vector<Entry>& all = *v.items;
    std::string k = Key(search);
    out.reserve(chip == Worn ? worn.size() : all.size());
    for (const Entry& e : all) {
        if (chip == Worn ? worn.count(e.id) == 0 : chip != All && e.chip != chip) continue;
        if (!k.empty() && e.key.find(k) == std::string::npos) continue;
        out.push_back(&e);
    }
    return out;
}

}

std::string Key(const std::string& text) {
    std::string out;
    out.reserve(text.size());
    for (char ch : text) {
        if (ch >= 'a' && ch <= 'z') ch = (char)(ch - 'a' + 'A');
        if ((ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9')) out += ch;
    }
    return out;
}

void Draw(ImVec2 a, ImVec2 b, const View& v, const char* warning) {
    core::Model* m = vrui::Model();
    core::Feature* give = m ? m->find("cosmetics") : nullptr;
    core::Feature* show = m ? m->find("cosmetics_show") : nullptr;
    core::Feature* clear = m ? m->find("cosmetics_clear") : nullptr;
    ImDrawList* dl = ImGui::GetWindowDrawList();
    float x = a.x, y = a.y, w = b.x - a.x;
    y += vrui::Banner(ImVec2(x, y), w, warning) + S(10);
    bool ready = v.items != nullptr;
    bool usable = give && give->available && !give->building;
    bool shown = show && show->on;
    std::unordered_set<std::string> worn(v.worn.begin(), v.worn.end());
    std::unordered_set<std::string> loading(v.loading.begin(), v.loading.end());
    std::unordered_set<std::string> failed(v.failed.begin(), v.failed.end());

    float bh = S(32), gap = S(8), showW = S(96), offW = S(118);
    Status(dl, ImVec2(x, y + std::floor((bh - roompage::LineHeight()) * 0.5f)), w - showW - offW - gap * 2, v, shown, ready);
    bool canShow = m && show && show->available && !show->building;
    if (Button("cos_show", shown ? "Hide" : "Show", ImVec2(b.x - offW - gap - showW, y), ImVec2(showW, bh), shown ? Btn::Ghost : Btn::Primary, ICON_EYE,
               canShow) &&
        canShow) {
        core::SetFeature(*m, *show, !show->on);
        vrui::Notify(show->label + (show->on ? " on" : " off"), show->on ? ICON_CHECK : ICON_X);
    }
    bool canClear = clear && clear->available && !clear->building && !v.worn.empty();
    if (Button("cos_off", "Take off", ImVec2(b.x - offW, y), ImVec2(offW, bh), Btn::Danger, ICON_X, canClear) && canClear) vrui::Run(*clear);
    y += bh + S(10);

    float cg = S(6), ch = S(30);
    float cw = std::floor((w - cg * (kChipCount - 1)) / kChipCount);
    for (int i = 0; i < kChipCount; ++i) {
        char id[16];
        snprintf(id, sizeof id, "cos_chip%d", i);
        float cx = x + i * (cw + cg);
        float cwi = i == kChipCount - 1 ? b.x - cx : cw;
        if (Tab(id, kChips[i], ImVec2(cx, y), ImVec2(cwi, ch), chip == i) && chip != i) {
            chip = i;
            page = 0;
        }
    }
    y += ch + S(8);

    float sh = S(40), kw = S(52);
    bool hasText = !search.empty();
    float boxR = b.x - kw - gap - (hasText ? kw + gap : 0.0f);
    SearchBox(dl, ImVec2(x, y), ImVec2(boxR, y + sh), search, keys);
    ImGui::SetCursorScreenPos(ImVec2(x, y));
    if (ImGui::InvisibleButton("cos_box", ImVec2(std::max(1.0f, boxR - x), sh))) keys = !keys;
    if (hasText && Square("cos_clear", ICON_X, ImVec2(boxR + gap, y), ImVec2(kw, sh), false)) {
        search.clear();
        page = 0;
    }
    if (Square("cos_keys", ICON_KEYBOARD, ImVec2(b.x - kw, y), ImVec2(kw, sh), keys)) keys = !keys;
    y += sh + S(8);

    if (keys) {
        std::string typed = search;
        y += roompage::Keys("ck", ImVec2(x, y), w, typed, kMaxSearch, true) + S(10);
        typed = roompage::Keep(typed, kMaxSearch);
        if (typed != search) {
            search = typed;
            page = 0;
        }
    }

    if (!ready) {
        vrui::Empty(ImVec2(x, y), b, ICON_REFRESH_CW, v.inWorld ? "Loading the cosmetics list" : "The list shows once you are in the game");
        return;
    }
    std::vector<const Entry*> list = Pick(v, worn);
    if (list.empty()) {
        const char* text = chip == Worn && search.empty() ? "Nothing given yet. Pick a cosmetic to wear it" : "No cosmetics match that";
        vrui::Empty(ImVec2(x, y), b, chip == Worn ? ICON_SHIRT : ICON_SEARCH, text);
        return;
    }
    const int cols = 4;
    float tgap = S(8), pagerH = S(40);
    float avail = b.y - y - pagerH;
    float minH = S(78), maxH = S(112);
    int rows = std::max(1, (int)((avail + tgap) / (minH + tgap)));
    float tileH = std::max(S(44), std::min(maxH, std::floor((avail + tgap) / rows - tgap)));
    int per = rows * cols;
    int pages = ((int)list.size() + per - 1) / per;
    page = std::clamp(page, 0, std::max(0, pages - 1));
    float tileW = std::floor((w - tgap * (cols - 1)) / cols);
    int first = page * per;
    for (int i = 0; i < per && first + i < (int)list.size(); ++i) {
        const Entry& e = *list[first + i];
        ImVec2 pos(x + (i % cols) * (tileW + tgap), y + (i / cols) * (tileH + tgap));
        bool on = worn.count(e.id) != 0;
        bool wait = on && shown && loading.count(e.id) != 0;
        bool bad = !on && failed.count(e.id) != 0;
        std::shared_ptr<const Thumb> pic = v.thumb ? v.thumb(e.id) : nullptr;
        std::string id = "cos_" + e.id;
        if (Tile(id.c_str(), e, pos, ImVec2(tileW, tileH), on, wait, bad, pic.get(), usable) && usable) {
            give->inputs = {e.id};
            vrui::Run(*give);
        }
    }
    float py = b.y - S(32);
    std::string info = std::to_string(list.size()) + (list.size() == 1 ? " cosmetic" : " cosmetics");
    if (pages > 1) info = "Page " + std::to_string(page + 1) + " of " + std::to_string(pages) + ", " + info;
    ImVec2 ts = Measure(T().medium, 12, info.c_str());
    Text(dl, T().medium, 12, ImVec2(x + (w - ts.x) * 0.5f, py + S(8)), White(0.6f), info.c_str());
    if (pages > 1) {
        if (vrui::Step("cos_prev", VRI_CHEVRON_LEFT, ImVec2(x, py), ImVec2(S(60), S(30)), page > 0)) --page;
        if (vrui::Step("cos_next", ICON_CHEVRON_RIGHT, ImVec2(b.x - S(60), py), ImVec2(S(60), S(30)), page < pages - 1)) ++page;
    }
}

}
