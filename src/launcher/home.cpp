#include "launcher/home.h"
#include "launcher/art.h"
#include "launcher/games.h"
#include "launcher/maps.h"
#include "ui/icons.h"
#include "ui/ui.h"
#include <windows.h>
#include <shellapi.h>
#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <vector>

namespace launcher {

using namespace ui;
namespace mapdata = launcher::maps;

namespace {

std::string Narrow(const std::wstring& w) {
    int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), nullptr, 0, nullptr, nullptr);
    std::string s(n, '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), s.data(), n, nullptr, nullptr);
    return s;
}

std::string Lower(std::string s) {
    for (char& c : s) c = (char)std::tolower((unsigned char)c);
    return s;
}

void Card(ImDrawList* dl, ImVec2 a, ImVec2 b, bool hot = false) {
    dl->AddRectFilled(a, b, White(0.035f));
    dl->AddRectFilled(a, ImVec2(b.x, a.y + S(2)), hot ? Accent() : White(0.09f));
}

void Caption(ImDrawList* dl, ImVec2 p, const char* t) { Title(dl, p, t); }

void Step(ImDrawList* dl, ImVec2 p, float w, int n, const char* title, const char* body, bool done) {
    ImVec2 a(p.x, p.y + S(1)), b(p.x + S(28), p.y + S(27));
    Para(dl, a, b, done ? Accent(0.18f) : White(0.06f));
    ParaLine(dl, a, b, done ? Accent(0.5f) : White(0.10f));
    ImVec2 c((a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f);
    char num[4];
    std::snprintf(num, sizeof(num), "%d", n);
    if (done) {
        Icon(dl, c, S(14), Accent(), ICON_CHECK);
    } else {
        ImVec2 ts = Measure(T().semibold, 12, num);
        Text(dl, T().semibold, 12, ImVec2(c.x - ts.x * 0.5f, c.y - ts.y * 0.5f), White(0.9f), num);
    }
    bool cut = TextFit(dl, T().medium, 13.5f, ImVec2(p.x + S(40), p.y + S(1)), w - S(40), White(done ? 0.55f : 0.95f), title);
    cut = TextFit(dl, T().regular, 12, ImVec2(p.x + S(40), p.y + S(19)), w - S(40), White(0.45f), body) || cut;
    if (cut && ImGui::IsMouseHoveringRect(p, ImVec2(p.x + w, p.y + S(36))) && ImGui::IsWindowHovered()) Tip((std::string(title) + ": " + body).c_str());
}

void Row(ImDrawList* dl, ImVec2 p, float w, const char* label, const std::string& value, bool good) {
    TextFit(dl, T().medium, 12.5f, p, S(112), White(0.55f), label);
    Icon(dl, ImVec2(p.x + w - S(8), p.y + S(8)), S(14), good ? Good() : Danger(), good ? ICON_CIRCLE_CHECK : ICON_TRIANGLE_ALERT);
    TextFit(dl, T().medium, 12.5f, ImVec2(p.x + S(120), p.y), w - S(150), White(0.9f), value.c_str());
    dl->AddLine(ImVec2(p.x, p.y + S(22)), ImVec2(p.x + w, p.y + S(22)), White(0.06f));
}

ImVec2 Badge(ImDrawList* dl, ImVec2 p, const GameDef& g) {
    const char* text = g.ready ? "Ready" : g.building ? "Being built" : "Soon";
    ImVec2 ts = MeasureUpper(T().semibold, 10, text);
    float h = S(20);
    ImVec2 b(p.x + ts.x + S(18), p.y + h);
    ImU32 bg = g.ready ? Accent() : g.building ? ImGui::GetColorU32(ImVec4(0.98f, 0.74f, 0.30f, 1.0f)) : Black(0.72f);
    Para(dl, p, b, bg);
    Upper(dl, T().semibold, 10, ImVec2(p.x + S(9), p.y + (h - ts.y) * 0.5f), g.building ? Black(0.9f) : White(0.95f), text);
    return b;
}

void Status(ImDrawList* dl, ImVec2 p, bool inst) {
    if (inst) {
        Diamond(dl, ImVec2(p.x + S(4), p.y + S(7)), S(3.5f), Accent());
        Text(dl, T().regular, 11.5f, ImVec2(p.x + S(13), p.y), White(0.75f), "Installed");
    } else {
        Text(dl, T().regular, 11.5f, p, White(0.38f), "Not installed");
    }
}

void Cover(ImDrawList* dl, const Art& art, ImVec2 a, ImVec2 b, float rounding, ImU32 tint) {
    if (art.since >= 0) {
        float t = std::clamp((float)(ImGui::GetTime() - art.since) / 0.25f, 0.0f, 1.0f);
        ImVec4 c = ImGui::ColorConvertU32ToFloat4(tint);
        c.w *= t * t * (3.0f - 2.0f * t);
        tint = ImGui::ColorConvertFloat4ToU32(c);
    }
    float ar = art.w / std::max(1.0f, art.h), br = (b.x - a.x) / std::max(1.0f, b.y - a.y);
    ImVec2 uv0(0, 0), uv1(1, 1);
    if (ar > br) {
        float f = br / ar;
        uv0.x = (1 - f) * 0.5f;
        uv1.x = 1 - uv0.x;
    } else {
        float f = ar / br;
        uv0.y = (1 - f) * 0.5f;
        uv1.y = 1 - uv0.y;
    }
    dl->AddImageRounded(art.tex, a, b, uv0, uv1, tint, rounding);
}

void Loading(ImDrawList* dl, ImVec2 a, ImVec2 b, float rounding) {
    const float w = b.x - a.x, h = b.y - a.y;
    dl->AddRectFilled(a, b, White(0.045f), rounding);
    if (rounding <= 0.0f) dl->AddRect(a, b, White(0.06f));
    bool wide = w > S(400) && h > S(120);
    float r = std::clamp(std::min(w, h) * 0.13f, S(9), S(18)), thick = std::max(S(2), r * 0.17f);
    ImVec2 c((a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f - (wide ? S(14) : 0.0f));
    float turn = (float)std::fmod(ImGui::GetTime(), 0.9) / 0.9f * 6.2832f;
    float open = 1.5f + 0.7f * std::sin((float)std::fmod(ImGui::GetTime(), 1.8) / 1.8f * 6.2832f);
    dl->AddCircle(c, r, White(0.10f), 40, thick);
    dl->PathArcTo(c, r, turn, turn + open, 28);
    dl->PathStroke(Accent(), thick);
    if (!wide) return;
    const char* text = "Loading artwork";
    ImVec2 ts = Measure(T().medium, 12.5f, text);
    Text(dl, T().medium, 12.5f, ImVec2(std::floor(c.x - ts.x * 0.5f), std::floor(c.y + r + S(12))), White(0.6f), text);
}

void Placeholder(ImDrawList* dl, ImVec2 a, ImVec2 b, const GameDef& g, float rounding) {
    dl->AddRectFilled(a, b, g.ready ? Accent(0.10f) : White(0.045f), rounding);
    if (rounding <= 0.0f) dl->AddRect(a, b, White(0.06f));
    float size = std::strlen(g.tag) > 3 ? 18.0f : 24.0f;
    ImVec2 ts = Measure(T().semibold, size, g.tag);
    Text(dl, T().semibold, size, ImVec2((a.x + b.x - ts.x) * 0.5f, (a.y + b.y - ts.y) * 0.5f), g.ready ? Accent(0.9f) : White(0.4f), g.tag);
}

}

long long ArtKey(int appId, int kind) { return (long long)appId * 4 + kind; }

const Art* Home::Find(int appId, int kind) const {
    auto it = art.find(ArtKey(appId, kind));
    return it != art.end() && it->second.tex ? &it->second : nullptr;
}

bool Home::ArtLoading(int appId, int kind) const { return appId != 0 && !artMissing.count(ArtKey(appId, kind)) && !Find(appId, kind); }

int MapGameIndex(int g) {
    static const char* const ids[maps::Count] = {"subnautica", "subnautica2", "sonsoftheforest", "borderlands3", "gtav", "schedule1", "theforest", ""};
    return g < 0 || g >= maps::Count ? -1 : FindGame(ids[g]);
}

int MapAppId(int g) {
    int i = MapGameIndex(g);
    return i >= 0 ? Games()[i].appId : g == maps::Fortnite ? art::kFortnite : 0;
}

const Art* Home::MapArt(int g, int kind) const {
    int id = MapAppId(g);
    return id != 0 ? Find(id, kind) : nullptr;
}

void Home::Draw() {
    if (game >= 0 && game < (int)Games().size()) DrawGame();
    else if (maps) DrawMaps();
    else if (help) DrawHelp();
    else DrawLibrary();
}

namespace {

const char* const kHelpEmail = "ion_fiber94@tutamail.com";
const char* const kDiscordUrl = "https://discord.gg/vsyAbTkvRm";
const char* const kWebsiteUrl = "";

void OpenLicenses() {
    HRSRC res = FindResourceW(nullptr, MAKEINTRESOURCEW(301), MAKEINTRESOURCEW(10));
    HGLOBAL data = res ? LoadResource(nullptr, res) : nullptr;
    const char* text = data ? (const char*)LockResource(data) : nullptr;
    DWORD size = res ? SizeofResource(nullptr, res) : 0;
    if (!text || !size) return;
    wchar_t tmp[MAX_PATH] = {};
    if (!GetTempPathW(MAX_PATH, tmp)) return;
    std::filesystem::path file = std::filesystem::path(tmp) / L"Fathom licenses.txt";
    {
        std::ofstream out(file, std::ios::binary | std::ios::trunc);
        out.write(text, (std::streamsize)size);
        if (!out) return;
    }
    ShellExecuteW(nullptr, L"open", file.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
}

struct Faq {
    const char* q;
    const char* a;
};

const Faq kFaq[] = {
    {"Is Fathom free?", "Yes. For now Fathom is also open source, so you can read all of its code on GitHub. Updates are free too."},
    {"How do I open the menu in a game?",
     "Open the game's page in Fathom and press Start game. When the game has loaded, press Inject. Then press the open key in the game. The game's page shows which key that is, and you can change it in the menu's Settings."},
    {"The menu doesn't show up. What can I do?",
     "Wait until the game's main menu or your save has fully loaded, then press Inject again. If it still doesn't show, press Open log on the game's page and send the log to us by email, or join our Discord and ask there."},
    {"Can I get banned?",
     "Fathom is made for single-player and co-op games you play with friends. Never use cheats in online matches, ranked modes or on public servers. Where a game has leaderboards, Fathom tries to keep cheated runs off them, but using cheats online is always at your own risk."},
    {"Will cheats break my save?",
     "Every cheat switches off cleanly when you turn it off or close the menu. Fathom also backs up a game's saves every time you inject, and you can find every backup with its date and time in Settings."},
    {"My antivirus warns about Fathom.",
     "Mod menus load a menu file into the game, and some antivirus apps flag anything that does that. Fathom is open source, so anyone can check what it does. Only download Fathom from its GitHub releases page."},
    {"How do I update Fathom?", "Fathom checks for updates when it starts. You can also look for one yourself under Settings, Updates."},
    {"My game says Coming soon.",
     "More games are added all the time. Games marked Being built already show the modules that are coming. Want a game added? Send us an email or ask on our Discord."},
    {"How do I uninstall Fathom?",
     "Use Uninstall Fathom in the Fathom folder, or find Fathom in Windows Settings, Apps. Your game saves are not touched."},
};

}

void Home::DrawHelp() {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 o = ImGui::GetCursorScreenPos();
    float w = ImGui::GetContentRegionAvail().x;
    Text(dl, T().regular, 13, o, White(0.55f), "Stuck or found a bug? Ask on Discord, send us an email, or look at the common questions below.", w);
    float gap = S(16), top = o.y + S(36);
    int cols = w >= S(640) ? 3 : 1;
    float cw = std::floor((w - gap * (cols - 1)) / cols), ch = S(186);
    std::string mail = std::string("mailto:") + kHelpEmail;
    struct Contact {
        const char* id;
        const char* icon;
        const char* title;
        const char* body;
        const char* url;
        const char* button;
    };
    const Contact cs[3] = {
        {"discord", ICON_MESSAGE_CIRCLE, "Discord", "Chat with other players, share tips and get help fast.", kDiscordUrl, "Join Discord"},
        {"email", ICON_MAIL, "Email", "Questions, bugs or a game you want added.", mail.c_str(), "Send email"},
        {"website", ICON_GLOBE, "Website", "Guides, news and every Fathom download in one place.", kWebsiteUrl, "Open website"},
    };
    for (int i = 0; i < 3; ++i) {
        const Contact& c = cs[i];
        bool ready = c.url && *c.url;
        ImVec2 a(o.x + (i % cols) * (cw + gap), top + (i / cols) * (ch + gap)), b(a.x + cw, a.y + ch);
        Card(dl, a, b, ready);
        ImVec2 ta(a.x + S(16), a.y + S(18)), tb(ta.x + S(42), ta.y + S(38));
        Para(dl, ta, tb, ready ? Accent(0.18f) : White(0.06f));
        Icon(dl, ImVec2((ta.x + tb.x) * 0.5f, (ta.y + tb.y) * 0.5f), S(18), ready ? Accent() : White(0.55f), c.icon);
        Text(dl, T().semibold, 15, ImVec2(tb.x + S(14), ta.y + S(1)), White(0.96f), c.title);
        {
            const char* tag = ready ? "Open" : "Coming soon";
            ImVec2 bs = MeasureUpper(T().semibold, 9.5f, tag);
            ImVec2 ba(tb.x + S(14), ta.y + S(22)), bb(ba.x + bs.x + S(16), ba.y + S(16));
            Para(dl, ba, bb, ready ? Accent() : ImGui::GetColorU32(ImVec4(0.98f, 0.74f, 0.30f, 1.0f)));
            Upper(dl, T().semibold, 9.5f, ImVec2(ba.x + S(8), ba.y + (S(16) - bs.y) * 0.5f), ready ? White(0.95f) : Black(0.9f), tag);
        }
        float by = a.y + S(70);
        if (i == 1) {
            TextFit(dl, T().medium, 13, ImVec2(a.x + S(16), by), cw - S(32), Accent(), kHelpEmail);
            by += S(22);
        }
        Text(dl, T().regular, 12.5f, ImVec2(a.x + S(16), by), White(0.6f), c.body, cw - S(32));
        ImVec2 bp(a.x + S(16), b.y - S(50));
        float bw = cw - S(32) - (i == 1 ? S(42) : 0.0f);
        if (ready) {
            if (Button(c.id, c.button, bp, ImVec2(bw, S(34)), i <= 1 ? Btn::Primary : Btn::Tint, c.icon, true)) {
                std::wstring url(c.url, c.url + std::strlen(c.url));
                ShellExecuteW(nullptr, L"open", url.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
            }
        } else {
            Button(c.id, "Coming soon", bp, ImVec2(bw, S(34)), Btn::Ghost, ICON_LOCK, false);
        }
        if (i == 1) {
            if (IconButton("copymail", ICON_COPY, ImVec2(b.x - S(16) - S(34), bp.y), S(34))) {
                ImGui::SetClipboardText(kHelpEmail);
                helpCopied = ImGui::GetTime();
            }
            if (ImGui::IsItemHovered()) Tip(ImGui::GetTime() - helpCopied < 2.0 ? "Copied" : "Copy the email address");
        }
    }
    int rows = (3 + cols - 1) / cols;
    float y = top + rows * (ch + gap) + S(10);
    Caption(dl, ImVec2(o.x, y), "Common questions");
    y += S(34);
    float tw = w - S(42) - S(48);
    for (int i = 0; i < (int)(sizeof(kFaq) / sizeof(kFaq[0])); ++i) {
        const Faq& f = kFaq[i];
        float hh = S(46);
        ImGui::SetCursorScreenPos(ImVec2(o.x, y));
        ImGui::PushID(i);
        bool clicked = ImGui::InvisibleButton("faq", ImVec2(w, hh));
        bool hov = ImGui::IsItemHovered();
        float t = Ease(ImGui::GetID("open"), helpOpen == i ? 1.0f : 0.0f, 14.0f);
        float hv = Ease(ImGui::GetID("hover"), hov ? 1.0f : 0.0f, 18.0f);
        ImGui::PopID();
        if (clicked) helpOpen = helpOpen == i ? -1 : i;
        if (hov) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
        ImGui::PushFont(T().regular, S(13));
        ImVec2 as = ImGui::CalcTextSize(f.a, nullptr, false, tw);
        ImGui::PopFont();
        float ah = std::floor((as.y + S(16)) * t);
        ImVec2 a(o.x, y), b(o.x + w, y + hh + ah);
        dl->AddRectFilled(a, b, White(0.035f + 0.025f * std::max(hv, t)));
        dl->AddRectFilled(a, ImVec2(a.x + S(2), b.y), Accent(0.25f + 0.75f * t));
        Icon(dl, ImVec2(o.x + S(22), y + hh * 0.5f), S(15), t > 0.5f ? Accent() : White(0.45f), ICON_CIRCLE_HELP);
        ImVec2 qs = Measure(T().medium, 13.5f, f.q);
        TextFit(dl, T().medium, 13.5f, ImVec2(o.x + S(42), y + std::floor((hh - qs.y) * 0.5f)), tw, White(0.94f), f.q);
        Icon(dl, ImVec2(o.x + w - S(24), y + hh * 0.5f), S(15), White(0.45f + 0.4f * hv), helpOpen == i ? ICON_CHEVRON_UP : ICON_CHEVRON_DOWN);
        if (ah > 0.5f) {
            dl->PushClipRect(ImVec2(o.x, y + hh - S(8)), b, true);
            Text(dl, T().regular, 13, ImVec2(o.x + S(42), y + hh - S(4)), White(0.62f * t), f.a, tw);
            dl->PopClipRect();
        }
        y = b.y + S(6);
    }
    {
        const char* lic = "Open-source licenses";
        ImVec2 ls = Measure(T().regular, 12.5f, lic);
        y += S(10);
        ImGui::SetCursorScreenPos(ImVec2(o.x, y));
        bool clicked = ImGui::InvisibleButton("licenses", ImVec2(ls.x, ls.y + S(4)));
        bool hov = ImGui::IsItemHovered();
        if (hov) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
        Text(dl, T().regular, 12.5f, ImVec2(o.x, y), hov ? Accent() : White(0.45f), lic);
        if (clicked) OpenLicenses();
        y += ls.y + S(4);
    }
    ImGui::SetCursorScreenPos(o);
    ImGui::Dummy(ImVec2(w, y - o.y + S(10)));
}

void Home::DrawMaps() {
    mapsWanted = true;
    double now = ImGui::GetTime();
    if (!mapsBusy && !mapsReload && s1Paths.found && now >= mapCheck) {
        mapCheck = now + 2.0;
        long long st = mapdata::Stamp(mapdata::ScheduleI, s1Paths.folder);
        if (st != mapStamp[mapdata::ScheduleI]) {
            mapStamp[mapdata::ScheduleI] = st;
            mapsReload = true;
            mapsReloadGame = mapdata::ScheduleI;
        }
    }
    if (mapGame < 0 || mapGame >= mapdata::Count) DrawMapList();
    else DrawMapView();
}

void Home::DrawMapList() {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 o = ImGui::GetCursorScreenPos();
    float w = ImGui::GetContentRegionAvail().x;
    Input("maplistsearch", &mapListSearch, "Search maps or places", o, S(280), ICON_SEARCH);
    TextFit(dl, T().regular, 13, ImVec2(o.x + S(296), o.y + S(10)), w - S(296), White(0.55f), "Pick a game to open its map. Every place is marked, and you can filter and search them.");
    std::string q = Lower(mapListSearch);
    std::vector<int> shown;
    for (int g = 0; g < mapdata::Count; ++g) {
        bool match = q.empty() || Lower(mapdata::Title(g)).find(q) != std::string::npos;
        int pc = 0;
        const mapdata::Place* ps = match ? nullptr : mapdata::Places(g, pc);
        for (int i = 0; i < pc && !match; ++i) match = ps[i].name && Lower(ps[i].name).find(q) != std::string::npos;
        if (match) shown.push_back(g);
    }
    float gap = S(16), top = o.y + S(56);
    int rcols = std::clamp((int)((w + gap) / (S(320) + gap)), 2, 5);
    float rw = std::floor((w - gap * (rcols - 1)) / rcols);
    int cols = std::clamp((int)((w + gap) / (S(560) + gap)), 2, 3);
    float cw = std::floor((w - gap * (cols - 1)) / cols), ch = std::floor(cw * 0.57f), r = S(14);
    float is = std::floor(std::clamp(rw * 0.27f, S(72), S(120))), ir = std::floor(is * 0.2f), m = S(18);
    float tbase = std::clamp(rw / S(1.0f) * 0.09f, 24.0f, 34.0f), ssz = std::clamp(tbase * 0.62f, 16.0f, 22.0f);
    if (shown.empty()) Text(dl, T().regular, 13, ImVec2(o.x, top + S(8)), White(0.45f), "No map or place matches your search.");
    ImVec4 shade = ImGui::ColorConvertU32ToFloat4(Bg(1.0f));
    for (int n = 0; n < (int)shown.size(); ++n) {
        const int g = shown[n];
        const MapPic& pic = mapPics[g];
        int sc = 0;
        mapdata::Sheets(g, sc);
        ImVec2 a(o.x + (n % cols) * (cw + gap), top + (n / cols) * (ch + gap));
        ImGui::SetCursorScreenPos(a);
        ImGui::PushID(g);
        bool clicked = ImGui::InvisibleButton("mapcard", ImVec2(cw, ch));
        bool hov = ImGui::IsItemHovered();
        float hv = Ease(ImGui::GetID("hover"), hov ? 1.0f : 0.0f, 18.0f);
        ImGui::PopID();
        float lift = std::floor(hv * S(3));
        ImVec2 pa(a.x, a.y - lift), pb(a.x + cw, a.y + ch - lift);
        dl->AddRectFilled(pa, pb, sc > 0 && pic.bg ? pic.bg : ImGui::GetColorU32(ImVec4(0.027f, 0.063f, 0.122f, 1.0f)), r);
        if (pic.tex && pic.w > 0 && pic.h > 0) {
            float zoom = 1.0f + 0.05f * hv;
            float ar = cw / ch, pr = pic.w / pic.h;
            float uw = std::min(1.0f, ar / pr) / zoom, vh = std::min(1.0f, pr / ar) / zoom;
            dl->AddImageRounded(pic.tex, pa, pb, ImVec2(0.5f - uw * 0.5f, 0.5f - vh * 0.5f), ImVec2(0.5f + uw * 0.5f, 0.5f + vh * 0.5f), IM_COL32_WHITE, r);
        } else {
            float my = pa.y + (ch - is - S(30)) * 0.5f;
            Icon(dl, ImVec2((pa.x + pb.x) * 0.5f, my - S(10)), S(34), White(0.18f), ICON_MAP);
            const char* msg = !mapStatus[g].empty() ? mapStatus[g].c_str() : pic.loaded ? "Not drawn yet" : "Loading\xe2\x80\xa6";
            ImVec2 ms = Measure(T().regular, 12, msg);
            Text(dl, T().regular, 12, ImVec2(std::floor((pa.x + pb.x - ms.x) * 0.5f), my + S(18)), White(0.45f), msg);
        }
        {
            float gy = pb.y - std::floor(ch * 0.6f);
            int v0 = dl->VtxBuffer.Size;
            dl->AddRectFilled(ImVec2(pa.x, gy), pb, IM_COL32_WHITE, r, ImDrawFlags_RoundCornersBottom);
            for (int i = v0; i < dl->VtxBuffer.Size; ++i) {
                ImDrawVert& v = dl->VtxBuffer[i];
                float t = std::clamp((v.pos.y - gy) / (pb.y - gy), 0.0f, 1.0f);
                float al = ((v.col >> IM_COL32_A_SHIFT) & 0xFF) / 255.0f * 0.9f * t;
                v.col = ImGui::ColorConvertFloat4ToU32(ImVec4(shade.x, shade.y, shade.z, al));
            }
        }
        dl->AddRect(pa, pb, hv > 0.01f ? Mix(ImVec4(1, 1, 1, 0.08f), T().accent, hv, 0.9f) : White(0.08f), r, hv > 0.01f ? S(1.5f) : 1.0f);
        std::string many = std::to_string(sc) + " maps";
        const char* badge = !pic.tex ? (pic.loaded ? "Not drawn yet" : "Loading") : sc > 0 ? many.c_str() : pic.partial ? "Partly drawn" : nullptr;
        if (badge) {
            ImVec2 bs = MeasureUpper(T().semibold, 12, badge);
            ImVec2 ba(pa.x + S(14), pa.y + S(14)), bb(ba.x + bs.x + S(18), ba.y + S(24));
            bool dark = !pic.tex;
            ImU32 bcol = dark ? Black(0.72f) : pic.partial && sc <= 0 ? ImGui::GetColorU32(ImVec4(0.98f, 0.74f, 0.30f, 1.0f)) : White(0.96f);
            dl->AddRectFilled(ba, bb, bcol, S(5));
            Upper(dl, T().semibold, 12, ImVec2(ba.x + S(9), ba.y + (S(24) - bs.y) * 0.5f), dark ? White(0.95f) : IM_COL32(12, 14, 20, 255), badge);
        }
        ImVec2 ia(pa.x + m, pb.y - m - is), ib(ia.x + is, ia.y + is);
        int gd = MapGameIndex(g);
        if (const Art* cap = MapArt(g, art::Capsule)) Cover(dl, *cap, ia, ib, ir, IM_COL32_WHITE);
        else if (ArtLoading(MapAppId(g), art::Capsule)) Loading(dl, ia, ib, ir);
        else if (gd >= 0) Placeholder(dl, ia, ib, Games()[gd], ir);
        else {
            dl->AddRectFilled(ia, ib, White(0.10f), ir);
            Icon(dl, ImVec2((ia.x + ib.x) * 0.5f, (ia.y + ib.y) * 0.5f), is * 0.4f, White(0.6f), ICON_MAP);
        }
        dl->AddRect(ia, ib, White(0.16f), ir);
        int pc = 0;
        mapdata::Places(g, pc);
        std::string sub = pc ? std::to_string(pc) + " places" : pic.partial ? std::string("Places you've been") : std::string("No places yet");
        float tx = ib.x + S(16), tw = pb.x - m - tx;
        const char* title = mapdata::Title(g);
        float tsz = tbase;
        while (tsz > tbase * 0.86f && Measure(T().semibold, tsz, title).x > tw) tsz -= 1.0f;
        std::string l1 = title, l2;
        if (Measure(T().semibold, tsz, title).x > tw) {
            std::string all = title, cur;
            size_t at = 0;
            while (at < all.size()) {
                size_t sp = all.find(' ', at);
                std::string word = all.substr(at, sp == std::string::npos ? std::string::npos : sp - at);
                std::string tryLine = cur.empty() ? word : cur + " " + word;
                if (!cur.empty() && Measure(T().semibold, tsz, tryLine.c_str()).x > tw) break;
                cur = tryLine;
                at = sp == std::string::npos ? all.size() : sp + 1;
            }
            l1 = cur;
            l2 = at < all.size() ? all.substr(at) : std::string();
        }
        float lh = Measure(T().semibold, tsz, "Ag").y, sh = Measure(T().regular, ssz, "Ag").y;
        float th = lh * (l2.empty() ? 1.0f : 2.0f) - (l2.empty() ? 0.0f : S(3)) + S(3) + sh;
        float ty = std::floor((ia.y + ib.y - th) * 0.5f);
        TextFit(dl, T().semibold, tsz, ImVec2(tx, ty), tw, White(0.98f), l1.c_str());
        if (!l2.empty()) {
            ty += lh - S(3);
            TextFit(dl, T().semibold, tsz, ImVec2(tx, ty), tw, White(0.98f), l2.c_str());
        }
        TextFit(dl, T().regular, ssz, ImVec2(tx, ty + lh + S(3)), tw, White(0.7f), sub.c_str());
        if (clicked) {
            mapGame = g;
            mapSearch = q.empty() || Lower(mapdata::Title(g)).find(q) != std::string::npos ? std::string() : mapListSearch;
        }
    }
    int rows = std::max(1, ((int)shown.size() + cols - 1) / cols);
    ImGui::SetCursorScreenPos(o);
    ImGui::Dummy(ImVec2(w, top + rows * (ch + gap) - o.y));
}

void Home::ReadFound() {
    if (mapFoundRead) return;
    mapFoundRead = true;
    if (mapFoundPath.empty()) return;
    std::ifstream f{std::filesystem::path(mapFoundPath)};
    std::string line;
    while (std::getline(f, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (!line.empty()) mapFound.insert(line);
    }
}

void Home::SaveFound() {
    if (mapFoundPath.empty()) return;
    std::ofstream f{std::filesystem::path(mapFoundPath), std::ios::trunc};
    for (const std::string& k : mapFound) f << k << '\n';
}

void Home::DrawMapView() {
    const int gi = mapGame;
    ReadFound();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImGuiIO& io = ImGui::GetIO();
    ImVec2 o = ImGui::GetCursorScreenPos();
    float w = ImGui::GetContentRegionAvail().x, avail = ImGui::GetContentRegionAvail().y;
    int sc = 0;
    const mapdata::Sheet* sheets = mapdata::Sheets(gi, sc);
    int& si = mapSheet[gi];
    si = std::clamp(si, 0, std::max(0, sc - 1));
    MapPic none;
    MapPic& pic = sc <= 0 ? mapPics[gi] : si < (int)mapSheets[gi].size() ? mapSheets[gi][si] : none;
    const std::string& status = mapStatus[gi];
    int kc = 0, pc = 0, ac = 0;
    const mapdata::Kind* kinds = mapdata::Kinds(gi, kc);
    const mapdata::Place* places = sc > 0 ? mapdata::SheetPlaces(gi, si, pc) : mapdata::Places(gi, pc);
    const mapdata::Area* areas = mapdata::Areas(gi, ac);
    float wx0 = 0, wz0 = 0, wx1 = 1, wz1 = 1;
    bool flat = sc > 0 || mapdata::Flat(gi);
    bool world = flat || mapdata::World(gi, wx0, wz0, wx1, wz1);
    auto toUv = [&](float x, float z) { return flat ? ImVec2(x, z) : ImVec2((x - wx0) / (wx1 - wx0), (wz1 - z) / (wz1 - wz0)); };
    auto kindCol = [&](int k, float alpha) { return IM_COL32(kinds[k].r, kinds[k].g, kinds[k].b, (int)(alpha * 255)); };
    auto kindTint = [&](int k) { return ImVec4(kinds[k].r / 255.0f, kinds[k].g / 255.0f, kinds[k].b / 255.0f, 1.0f); };
    auto foundKey = [&](int i) {
        const mapdata::Place& p = places[i];
        std::string k = std::to_string(gi) + "|" + (sc > 0 ? sheets[si].file : "") + "|" + std::to_string((int)std::lround(p.x * 1000)) + "|" +
                        std::to_string((int)std::lround(p.z * 1000)) + "|" + p.name;
        return k;
    };
    auto isFound = [&](int i) { return mapFound.count(foundKey(i)) > 0; };
    if (mapPick[gi] >= pc) mapPick[gi] = -1;

    if (Button("mapback", "All maps", o, ImVec2(S(124), S(34)), Btn::Ghost, ICON_ARROW_LEFT)) {
        mapGame = -1;
        ImGui::SetCursorScreenPos(o);
        ImGui::Dummy(ImVec2(w, S(40)));
        return;
    }
    Upper(dl, T().semibold, 18, ImVec2(o.x + S(142), o.y + S(7)), White(0.98f), mapdata::Title(gi));
    if (sc > 0) {
        float tx = o.x + S(142) + MeasureUpper(T().semibold, 18, mapdata::Title(gi)).x + S(14);
        TextFit(dl, T().regular, 14, ImVec2(tx, o.y + S(9)), o.x + w - tx, White(0.55f), sheets[si].name);
    }
    if (gi == mapdata::Subnautica2 && pic.partial &&
        Button("mapredo", "Refresh", ImVec2(o.x + w - S(130), o.y), ImVec2(S(130), S(34)), Btn::Ghost, ICON_REFRESH_CW, !mapsBusy)) {
        mapsReload = true;
        mapsReloadGame = gi;
    }

    float top = o.y + S(50), h = std::max(S(320), avail - S(50) - S(34));
    float side = sc > 0 ? S(300) : kc > 0 ? S(256) : 0.0f, sgap = side > 0 ? S(16) : 0.0f;
    std::string q = Lower(mapSearch);
    auto visible = [&](int i) {
        const mapdata::Place& p = places[i];
        if (p.kind < 0 || p.kind >= 8 || mapHidden[gi][p.kind]) return false;
        if (q.empty()) return true;
        return Lower(p.name).find(q) != std::string::npos || Lower(p.note).find(q) != std::string::npos ||
               Lower(kinds[p.kind].name).find(q) != std::string::npos;
    };
    bool fly = false;
    bool picking = sc > 0 && mapSheetOpen;
    ImVec2 sa(o.x, top), sb(o.x + side, top + h);
    float y = top + S(12);
    if (side > 0) {
        dl->AddRectFilled(sa, sb, White(0.03f));
        dl->AddRect(sa, sb, White(0.06f));
    }
    auto sheetSub = [&](ImDrawList* to, float tx, float ly, float tw, const mapdata::Sheet& sh) {
        if (sh.dlc) {
            ImVec2 ds = MeasureUpper(T().semibold, 9.5f, "DLC");
            ImVec2 ca(tx, ly), cb(tx + ds.x + S(14), ly + S(16));
            Para(to, ca, cb, Accent());
            Upper(to, T().semibold, 9.5f, ImVec2(ca.x + S(7), ca.y + (S(16) - ds.y) * 0.5f), White(0.95f), "DLC");
            if (*sh.note) TextFit(to, T().regular, 11, ImVec2(cb.x + S(8), ly + S(1)), tx + tw - cb.x - S(8), White(0.45f), sh.note);
        } else {
            TextFit(to, T().regular, 11, ImVec2(tx, ly + S(1)), tw, White(0.45f), "Main game");
        }
    };
    if (sc > 0) {
        const mapdata::Sheet& cur = sheets[si];
        ImVec2 ra(sa.x + S(8), y), rb(sb.x - S(8), y + S(54));
        ImGui::SetCursorScreenPos(ra);
        if (ImGui::InvisibleButton("mappicker", ImVec2(rb.x - ra.x, rb.y - ra.y))) mapSheetOpen = !mapSheetOpen;
        bool ph = ImGui::IsItemHovered();
        picking = mapSheetOpen;
        dl->AddRectFilled(ra, rb, picking ? Accent(0.16f) : White(ph ? 0.08f : 0.05f));
        dl->AddRect(ra, rb, picking ? Accent(0.7f) : White(ph ? 0.14f : 0.08f));
        ImVec2 c(ra.x + S(20), (ra.y + rb.y) * 0.5f);
        dl->AddCircleFilled(c, S(10), cur.dlc ? Accent() : White(0.85f), 20);
        Icon(dl, c, S(11.5f), cur.dlc ? White() : Black(0.8f), cur.dlc ? ICON_PACKAGE : ICON_GLOBE);
        float tx = ra.x + S(40), tw = rb.x - S(34) - tx;
        TextFit(dl, T().medium, 13, ImVec2(tx, ra.y + S(9)), tw, White(0.95f), cur.name);
        sheetSub(dl, tx, ra.y + S(30), tw, cur);
        Icon(dl, ImVec2(rb.x - S(17), c.y), S(15), White(ph || picking ? 0.9f : 0.6f), picking ? ICON_CHEVRON_UP : ICON_CHEVRON_DOWN);
        if (ph && !picking) Tip("Pick another map");
        y += S(66);
    }
    if (kc > 0 && !picking) {
        Input("mapsearch", &mapSearch, "Search places", ImVec2(sa.x + S(12), y), side - S(24), ICON_SEARCH);
        y += S(50);
        Upper(dl, T().semibold, 10.5f, ImVec2(sa.x + S(14), y), White(0.5f), "Show on the map");
        y += S(20);
        int rowsTotal = kc + (ac > 0 ? 1 : 0);
        for (int r = 0; r < rowsTotal; ++r) {
            bool isArea = r == kc;
            bool on = isArea ? mapAreaNames[gi] : !mapHidden[gi][r];
            ImVec2 ra(sa.x + S(6), y), rb(sb.x - S(6), y + S(30));
            ImGui::SetCursorScreenPos(ra);
            ImGui::PushID(1000 + r);
            if (ImGui::InvisibleButton("kind", ImVec2(rb.x - ra.x, rb.y - ra.y))) {
                if (isArea) mapAreaNames[gi] = !mapAreaNames[gi];
                else mapHidden[gi][r] = !mapHidden[gi][r];
            }
            bool rh = ImGui::IsItemHovered();
            ImGui::PopID();
            if (rh) dl->AddRectFilled(ra, rb, White(0.04f));
            ImVec2 c(ra.x + S(18), (ra.y + rb.y) * 0.5f);
            ImVec4 kt = isArea ? ImVec4(0.92f, 0.93f, 0.96f, 1.0f) : kindTint(r);
            kt.w = on ? 1.0f : 0.35f;
            MapBadge(dl, c, S(11), kt, isArea ? ICON_LANDMARK : kinds[r].icon);
            Text(dl, T().medium, 12.5f, ImVec2(ra.x + S(36), ra.y + S(7)), White(on ? 0.92f : 0.4f), isArea ? "Area names" : kinds[r].name);
            ImVec2 bx(rb.x - S(24), c.y - S(8)), by(rb.x - S(8), c.y + S(8));
            dl->AddRect(bx, by, White(on ? 0.0f : 0.25f), 0.0f, S(1.5f));
            if (on) {
                dl->AddRectFilled(bx, by, Accent());
                Icon(dl, ImVec2((bx.x + by.x) * 0.5f, (bx.y + by.y) * 0.5f), S(11), White(), ICON_CHECK);
            }
            if (!isArea) {
                int n = 0;
                for (int i = 0; i < pc; ++i) n += places[i].kind == r;
                std::string cnt = std::to_string(n);
                TextRight(dl, T().regular, 11.5f, ImVec2(bx.x - S(8), ra.y + S(8)), White(0.4f), cnt.c_str());
            }
            y += S(30);
        }
        y += S(10);
        dl->AddLine(ImVec2(sa.x + S(12), y), ImVec2(sb.x - S(12), y), White(0.06f));
        y += S(12);
        std::vector<int> list;
        for (int i = 0; i < pc; ++i)
            if (visible(i)) list.push_back(i);
        int done = 0;
        for (int i : list) done += isFound(i) ? 1 : 0;
        std::string head = "Places (" + std::to_string(list.size()) + ")";
        if (done > 0) head += "  ·  " + std::to_string(done) + " found";
        Upper(dl, T().semibold, 10.5f, ImVec2(sa.x + S(14), y), White(0.5f), head.c_str());
        y += S(22);
        float lh = sb.y - S(8) - y;
        if (lh > S(40)) {
            ImGui::SetCursorScreenPos(ImVec2(sa.x + S(4), y));
            ImGui::BeginChild("mapplaces", ImVec2(side - S(8), lh), ImGuiChildFlags_None, ImGuiWindowFlags_NoBackground);
            ImDrawList* cl = ImGui::GetWindowDrawList();
            ImVec2 co = ImGui::GetCursorScreenPos();
            float rw = ImGui::GetContentRegionAvail().x, rh = S(44);
            for (size_t n = 0; n < list.size(); ++n) {
                int i = list[n];
                const mapdata::Place& p = places[i];
                ImVec2 ra(co.x, co.y + n * rh), rb(co.x + rw, co.y + (n + 1) * rh);
                ImGui::SetCursorScreenPos(ra);
                ImGui::PushID(i);
                bool hit = ImGui::InvisibleButton("place", ImVec2(rw, rh));
                bool hovered = ImGui::IsItemHovered();
                ImGui::PopID();
                bool sel = mapPick[gi] == i;
                if (sel) cl->AddRectFilled(ra, rb, Accent(0.16f));
                else if (hovered) cl->AddRectFilled(ra, rb, White(0.04f));
                if (sel) cl->AddRectFilled(ra, ImVec2(ra.x + S(3), rb.y), Accent());
                ImVec2 c(ra.x + S(20), ra.y + rh * 0.5f);
                MapBadge(cl, c, S(12), kindTint(p.kind), kinds[p.kind].icon);
                bool got = isFound(i);
                float tw = rw - S(44) - (got ? S(22) : 0.0f);
                TextFit(cl, T().medium, 12.5f, ImVec2(ra.x + S(38), ra.y + S(6)), tw, White(got ? 0.6f : 0.92f), p.name);
                const char* sub = p.note && *p.note ? p.note : kinds[p.kind].name;
                TextFit(cl, T().regular, 11, ImVec2(ra.x + S(38), ra.y + S(24)), tw, White(0.45f), sub);
                if (got) Icon(cl, ImVec2(rb.x - S(16), ra.y + rh * 0.5f), S(14), Good(), ICON_CIRCLE_CHECK);
                if (hit) {
                    mapPick[gi] = i;
                    fly = true;
                }
            }
            if (list.empty()) Text(cl, T().regular, 12, ImVec2(co.x + S(10), co.y + S(6)), White(0.45f), "Nothing found");
            ImGui::SetCursorScreenPos(co);
            ImGui::Dummy(ImVec2(rw, std::max(1.0f, list.size() * rh)));
            ImGui::EndChild();
            dl = ImGui::GetWindowDrawList();
        }
    }
    if (picking) {
        std::string head = "Pick a map (" + std::to_string(sc) + ")";
        Upper(dl, T().semibold, 10.5f, ImVec2(sa.x + S(14), y), White(0.5f), head.c_str());
        y += S(22);
        float lh = sb.y - S(8) - y;
        if (lh > S(40)) {
            ImGui::SetCursorScreenPos(ImVec2(sa.x + S(4), y));
            ImGui::BeginChild("mapsheets", ImVec2(side - S(8), lh), ImGuiChildFlags_None, ImGuiWindowFlags_NoBackground);
            ImDrawList* cl = ImGui::GetWindowDrawList();
            ImVec2 co = ImGui::GetCursorScreenPos();
            float rw = ImGui::GetContentRegionAvail().x, rh = S(48);
            for (int s = 0; s < sc; ++s) {
                const mapdata::Sheet& sh = sheets[s];
                ImVec2 ra(co.x, co.y + s * rh), rb(co.x + rw, co.y + (s + 1) * rh);
                ImGui::SetCursorScreenPos(ra);
                ImGui::PushID(s);
                bool hit = ImGui::InvisibleButton("sheet", ImVec2(rw, rh));
                bool hovered = ImGui::IsItemHovered();
                ImGui::PopID();
                bool sel = si == s;
                if (sel) cl->AddRectFilled(ra, rb, Accent(0.16f));
                else if (hovered) cl->AddRectFilled(ra, rb, White(0.04f));
                if (sel) cl->AddRectFilled(ra, ImVec2(ra.x + S(3), rb.y), Accent());
                ImVec2 c(ra.x + S(20), ra.y + rh * 0.5f);
                cl->AddCircleFilled(c, S(9), sh.dlc ? Accent() : White(0.85f), 18);
                Icon(cl, c, S(10.5f), sh.dlc ? White() : Black(0.8f), sh.dlc ? ICON_PACKAGE : ICON_GLOBE);
                float tx = ra.x + S(38), tw = rw - S(44);
                TextFit(cl, T().medium, 12.5f, ImVec2(tx, ra.y + S(7)), tw, White(0.92f), sh.name);
                sheetSub(cl, tx, ra.y + S(26), tw, sh);
                int n = 0;
                mapdata::SheetPlaces(gi, s, n);
                if (n > 0) TextRight(cl, T().regular, 11.5f, ImVec2(rb.x - S(8), ra.y + S(8)), White(0.4f), std::to_string(n).c_str());
                if (hovered) {
                    std::string tip = sh.name;
                    if (sh.dlc) tip += "\nDLC";
                    if (*sh.note) tip += std::string("\n") + sh.note;
                    Tip(tip.c_str());
                }
                if (hit) {
                    if (!sel) {
                        si = s;
                        mapZoom[gi] = 0;
                        mapCx[gi] = mapCy[gi] = 0.5f;
                        mapFly[gi] = 0;
                        mapPick[gi] = -1;
                    }
                    mapSheetOpen = false;
                }
            }
            ImGui::SetCursorScreenPos(co);
            ImGui::Dummy(ImVec2(rw, sc * rh));
            ImGui::EndChild();
            dl = ImGui::GetWindowDrawList();
        }
    }

    ImVec2 a(o.x + side + sgap, top), b(o.x + w, top + h), c((a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f);
    float cw = b.x - a.x;
    dl->AddRectFilled(a, b, sc > 0 && pic.bg ? pic.bg : ImGui::GetColorU32(ImVec4(0.027f, 0.063f, 0.122f, 1.0f)));
    auto wrapH = [&](ImFont* f, float size, const char* text, float width) {
        ImGui::PushFont(f, S(size));
        float hh = ImGui::CalcTextSize(text, nullptr, false, width).y;
        ImGui::PopFont();
        return hh;
    };
    const int card = pic.tex && world ? mapPick[gi] : -1;
    float cardW = std::min(S(300), cw - S(80)), pad = S(16), inner = cardW - pad * 2;
    float bandH = S(96), nameH = 0, noteH = 0, cardH = 0;
    const char* cardNote = "";
    ImVec2 ka, kb;
    if (card >= 0) {
        const mapdata::Place& p = places[card];
        cardNote = p.note && *p.note ? p.note : "No extra notes for this place yet.";
        nameH = wrapH(T().semibold, 17, p.name, inner);
        noteH = wrapH(T().regular, 12.5f, cardNote, inner - S(24));
        cardH = bandH + S(32) + S(20) + nameH + S(14) + S(14) + S(34) + noteH + S(12) + S(22) + S(12) + S(14) + S(40) + S(12) + S(22) + S(14);
        ka = ImVec2(b.x - S(54) - cardW, a.y + S(10));
        kb = ImVec2(ka.x + cardW, std::min(ka.y + cardH, b.y - S(10)));
    }
    auto inCard = [&](ImVec2 m) { return card >= 0 && m.x >= ka.x && m.x <= kb.x && m.y >= ka.y && m.y <= kb.y; };
    if (pic.tex && pic.w > 0 && pic.h > 0) {
        float fit = std::min(cw / pic.w, h / pic.h);
        float& zoom = mapZoom[gi];
        float& cu = mapCx[gi];
        float& cv = mapCy[gi];
        if (zoom <= 0) zoom = fit;
        float zmin = fit * 0.8f, zmax = fit * 16.0f;
        if (fly && mapPick[gi] >= 0 && world) {
            ImVec2 uv = toUv(places[mapPick[gi]].x, places[mapPick[gi]].z);
            mapFly[gi] = 1.0f;
            mapFlyU[gi] = uv.x;
            mapFlyV[gi] = uv.y;
            mapFlyZoom[gi] = std::clamp(std::max(zoom, fit * 4.0f), zmin, zmax);
        }
        ImGui::SetCursorScreenPos(a);
        ImGui::SetNextItemAllowOverlap();
        ImGui::InvisibleButton("mapview", ImVec2(cw, h));
        bool hov = ImGui::IsItemHovered() && !inCard(io.MousePos);
        bool dragging = ImGui::IsItemActive() && ImGui::IsMouseDragging(0, S(3));
        if (dragging) {
            cu -= io.MouseDelta.x / (zoom * pic.w);
            cv -= io.MouseDelta.y / (zoom * pic.h);
            mapFly[gi] = 0;
        }
        auto zoomAt = [&](ImVec2 at, float nz) {
            float mu = cu + (at.x - c.x) / (zoom * pic.w), mv = cv + (at.y - c.y) / (zoom * pic.h);
            zoom = std::clamp(nz, zmin, zmax);
            cu = mu - (at.x - c.x) / (zoom * pic.w);
            cv = mv - (at.y - c.y) / (zoom * pic.h);
            mapFly[gi] = 0;
        };
        if (hov && io.MouseWheel != 0.0f) zoomAt(io.MousePos, zoom * std::pow(1.2f, io.MouseWheel));
        if (hov && ImGui::IsMouseDoubleClicked(0)) {
            mapFly[gi] = 1.0f;
            mapFlyU[gi] = mapFlyV[gi] = 0.5f;
            mapFlyZoom[gi] = fit;
        }
        if (mapFly[gi] > 0) {
            float t = 1.0f - std::exp(-Dt() * 9.0f);
            cu += (mapFlyU[gi] - cu) * t;
            cv += (mapFlyV[gi] - cv) * t;
            zoom += (mapFlyZoom[gi] - zoom) * t;
            if (std::fabs(mapFlyU[gi] - cu) < 1e-4f && std::fabs(mapFlyV[gi] - cv) < 1e-4f && std::fabs(mapFlyZoom[gi] - zoom) < fit * 0.002f) mapFly[gi] = 0;
        }
        cu = std::clamp(cu, 0.0f, 1.0f);
        cv = std::clamp(cv, 0.0f, 1.0f);
        auto toScreen = [&](float u, float v) { return ImVec2(c.x + (u - cu) * pic.w * zoom, c.y + (v - cv) * pic.h * zoom); };
        dl->PushClipRect(a, b, true);
        dl->AddImage(pic.tex, toScreen(0, 0), toScreen(1, 1));
        std::vector<ImVec4> used;
        auto room = [&](ImVec2 p0, ImVec2 p1) {
            for (const ImVec4& r : used)
                if (p0.x < r.z && p1.x > r.x && p0.y < r.w && p1.y > r.y) return false;
            used.push_back(ImVec4(p0.x, p0.y, p1.x, p1.y));
            return true;
        };
        auto inView = [&](ImVec2 p) { return p.x > a.x - S(80) && p.x < b.x + S(80) && p.y > a.y - S(20) && p.y < b.y + S(20); };
        float lpad = S(6);
        if (world && mapAreaNames[gi]) {
            std::vector<std::pair<const char*, ImVec2>> named;
            for (int i = 0; i < ac; ++i) {
                const mapdata::Area& ar = areas[i];
                ImVec2 uv = toUv(ar.x, ar.z);
                ImVec2 p = toScreen(uv.x, uv.y);
                if (!inView(p)) continue;
                bool twice = false;
                for (const auto& n : named)
                    if (std::strcmp(n.first, ar.name) == 0 && std::hypot(n.second.x - p.x, n.second.y - p.y) < S(240)) twice = true;
                if (twice) continue;
                ImVec2 ts = MeasureUpper(T().semibold, 11, ar.name);
                float reach = ar.reach / (wx1 - wx0) * pic.w * zoom;
                static const ImVec2 moves[] = {{0, 0}, {0, -1}, {0, 1}, {-0.5f, 0}, {0.5f, 0}, {-0.5f, -1}, {0.5f, -1}, {-0.5f, 1}, {0.5f, 1}};
                for (const ImVec2& m : moves) {
                    ImVec2 shift(m.x * (ts.x * 0.5f + lpad), m.y * (ts.y + lpad));
                    if (std::hypot(shift.x, shift.y) > reach && (m.x != 0 || m.y != 0)) continue;
                    ImVec2 tp(std::floor(p.x + shift.x - ts.x * 0.5f), std::floor(p.y + shift.y - ts.y * 0.5f));
                    if (!room(ImVec2(tp.x - lpad, tp.y - lpad * 0.5f), ImVec2(tp.x + ts.x + lpad, tp.y + ts.y + lpad * 0.5f))) continue;
                    Upper(dl, T().semibold, 11, ImVec2(tp.x + 1, tp.y + 1), Black(0.85f), ar.name);
                    Upper(dl, T().semibold, 11, tp, White(0.9f), ar.name);
                    named.push_back({ar.name, p});
                    break;
                }
            }
        }
        int hot = -1;
        float hotDist = 1e9f;
        bool big = zoom >= fit * 1.8f, outline = gi == mapdata::Fortnite, names = outline || zoom >= fit * 3.2f;
        float rad = big ? S(12) : S(5.5f);
        bool solo = mapSolo[gi] && mapPick[gi] >= 0;
        auto shown = [&](int i) { return solo ? i == mapPick[gi] : visible(i); };
        if (world) {
            for (int i = 0; i < pc; ++i) {
                if (!shown(i)) continue;
                ImVec2 uv = toUv(places[i].x, places[i].z);
                ImVec2 p = toScreen(uv.x, uv.y);
                if (!inView(p)) continue;
                float d = std::hypot(io.MousePos.x - p.x, io.MousePos.y - p.y);
                if (big) {
                    ImVec2 hp = MapPinHead(p, rad);
                    d = std::min(d, std::hypot(io.MousePos.x - hp.x, io.MousePos.y - hp.y));
                }
                if (hov && d < rad + S(4) && d < hotDist) {
                    hot = i;
                    hotDist = d;
                }
            }
            int pick = mapPick[gi];
            for (int pass = 0; pass < 2; ++pass)
                for (int i = 0; i < pc; ++i) {
                    bool front = i == pick || i == hot;
                    if (front != (pass == 1) || !shown(i)) continue;
                    const mapdata::Place& pl = places[i];
                    ImVec2 uv = toUv(pl.x, pl.z);
                    ImVec2 p = toScreen(uv.x, uv.y);
                    if (!inView(p)) continue;
                    float r = front ? std::max(rad, S(13.5f)) * (i == hot ? 1.1f : 1.0f) : rad;
                    bool pin = r >= S(9);
                    ImVec2 hp = pin ? MapPinHead(p, r) : p;
                    if (i == pick) {
                        float t = (float)std::fmod(ImGui::GetTime(), 1.4) / 1.4f;
                        dl->AddEllipse(p, ImVec2(S(6) + t * S(16), (S(6) + t * S(16)) * 0.42f), Accent(0.9f * (1.0f - t)), 0.0f, 32, S(2));
                        dl->AddEllipse(p, ImVec2(S(7), S(3)), White(0.9f), 0.0f, 24, S(1.5f));
                    }
                    bool got = isFound(i);
                    if (pin) MapPin(dl, p, r, kindTint(pl.kind), kinds[pl.kind].icon, got && !front ? 1.0f : 0.0f);
                    else MapPip(dl, p, r, kindTint(pl.kind), got ? 0.8f : 0.0f);
                    if ((names || front) && i != card) {
                        ImFont* nf = outline ? T().semibold : T().medium;
                        float ns = outline ? 13.5f : 12.0f;
                        ImVec2 ts = Measure(nf, ns, pl.name);
                        ImVec2 tp(std::floor(p.x + r + S(6)), std::floor(hp.y - ts.y * 0.5f));
                        if (front || room(ImVec2(tp.x - S(2), tp.y), ImVec2(tp.x + ts.x + lpad, tp.y + ts.y))) {
                            if (front) dl->AddRectFilled(ImVec2(tp.x - S(5), tp.y - S(3)), ImVec2(tp.x + ts.x + S(5), tp.y + ts.y + S(3)), Black(0.72f));
                            if (outline && !front)
                                for (int k = 0; k < 12; ++k) Text(dl, nf, ns, ImVec2(tp.x + std::cos(k * 0.5236f) * S(1.8f), tp.y + std::sin(k * 0.5236f) * S(1.8f)), Black(0.8f), pl.name);
                            else Text(dl, nf, ns, ImVec2(tp.x + 1, tp.y + 1), Black(0.85f), pl.name);
                            Text(dl, nf, ns, tp, White(outline ? 1.0f : 0.96f), pl.name);
                        }
                    }
                }
        }
        if (hov && world && !flat) {
            float mu = cu + (io.MousePos.x - c.x) / (zoom * pic.w), mv = cv + (io.MousePos.y - c.y) / (zoom * pic.h);
            if (mu >= 0 && mu <= 1 && mv >= 0 && mv <= 1) {
                char buf[64];
                std::snprintf(buf, sizeof(buf), "X %d   %s %d", (int)std::lround(wx0 + mu * (wx1 - wx0)), mapdata::Axis(gi), (int)std::lround(wz1 - mv * (wz1 - wz0)));
                ImVec2 ts = Measure(T().medium, 11.5f, buf);
                ImVec2 pa(a.x + S(10), b.y - S(10) - ts.y - S(10)), pb(pa.x + ts.x + S(16), b.y - S(10));
                dl->AddRectFilled(pa, pb, Black(0.65f));
                Text(dl, T().medium, 11.5f, ImVec2(pa.x + S(8), pa.y + S(5)), White(0.85f), buf);
            }
        }
        dl->PopClipRect();
        if (hov && !dragging && ImGui::IsMouseReleased(0) && io.MouseDragMaxDistanceSqr[0] < S(4) * S(4) && (hot >= 0 || !mapSolo[gi])) mapPick[gi] = hot;
        if (hot >= 0 && !dragging && hot != card) {
            const mapdata::Place& pl = places[hot];
            char tip[512];
            if (flat) std::snprintf(tip, sizeof(tip), "%s\n%s", pl.name, pl.note && *pl.note ? pl.note : kinds[pl.kind].name);
            else std::snprintf(tip, sizeof(tip), "%s\n%s\nX %d   %s %d", pl.name, pl.note && *pl.note ? pl.note : kinds[pl.kind].name, (int)std::lround(pl.x),
                          mapdata::Axis(gi), (int)std::lround(pl.z));
            Tip(tip);
        }
        float bsz = S(34);
        ImVec2 bp(b.x - bsz - S(10), a.y + S(10));
        if (IconButton("mapzin", ICON_ZOOM_IN, bp, bsz)) {
            mapFly[gi] = 1.0f;
            mapFlyU[gi] = cu;
            mapFlyV[gi] = cv;
            mapFlyZoom[gi] = std::clamp(zoom * 1.6f, zmin, zmax);
        }
        if (IconButton("mapzout", ICON_ZOOM_OUT, ImVec2(bp.x, bp.y + bsz + S(6)), bsz)) {
            mapFly[gi] = 1.0f;
            mapFlyU[gi] = cu;
            mapFlyV[gi] = cv;
            mapFlyZoom[gi] = std::clamp(zoom / 1.6f, zmin, zmax);
        }
        if (IconButton("mapfit", ICON_MAXIMIZE, ImVec2(bp.x, bp.y + (bsz + S(6)) * 2), bsz)) {
            mapFly[gi] = 1.0f;
            mapFlyU[gi] = mapFlyV[gi] = 0.5f;
            mapFlyZoom[gi] = fit;
        }
        if (card >= 0) {
            const mapdata::Place& p = places[card];
            const mapdata::Kind& k = kinds[p.kind];
            dl->PushClipRect(ka, kb, true);
            dl->AddRectFilled(ImVec2(ka.x + S(3), ka.y + S(4)), ImVec2(kb.x + S(3), kb.y + S(4)), Black(0.35f));
            dl->AddRectFilled(ka, kb, ImGui::GetColorU32(ImVec4(0.075f, 0.08f, 0.095f, 0.97f)));
            ImVec2 ba(ka.x, ka.y), bb(kb.x, ka.y + bandH);
            ImVec4 kt = kindTint(p.kind);
            ImU32 band = Mix(ImVec4(0.075f, 0.08f, 0.095f, 1.0f), ImVec4(kt.x * 0.84f, kt.y * 0.84f, kt.z * 0.84f, 1.0f), 0.34f);
            dl->AddRectFilled(ba, bb, band);
            ImVec2 hc(ka.x + cardW - pad - S(36), ka.y + bandH * 0.48f);
            if (IsPicto(k.icon)) Picto(dl, hc, S(58), kindCol(p.kind, 1.0f), k.icon, band);
            else Icon(dl, hc, S(50), kindCol(p.kind, 1.0f), k.icon);
            ImVec2 ic(ka.x + pad + S(24), ka.y + bandH);
            dl->AddCircleFilled(ic, S(28), ImGui::GetColorU32(ImVec4(0.075f, 0.08f, 0.095f, 1.0f)), 40);
            MapBadge(dl, ic, S(25), kindTint(p.kind), k.icon);
            float cy = ka.y + bandH + S(32);
            Upper(dl, T().semibold, 10.5f, ImVec2(ka.x + pad, cy), kindCol(p.kind, 1.0f), k.name);
            cy += S(20);
            Text(dl, T().semibold, 17, ImVec2(ka.x + pad, cy), White(0.98f), p.name, inner);
            cy += nameH + S(14);
            dl->AddLine(ImVec2(ka.x + pad, cy), ImVec2(kb.x - pad, cy), White(0.09f));
            cy += S(14);
            float dh = S(34) + noteH + S(12) + S(22) + S(12);
            ImVec2 da(ka.x + pad, cy), db(kb.x - pad, cy + dh);
            dl->AddRectFilled(da, db, White(0.045f));
            dl->AddRect(da, db, White(0.07f));
            Upper(dl, T().semibold, 10.5f, ImVec2(da.x + S(12), da.y + S(12)), White(0.55f), "Details");
            Text(dl, T().regular, 12.5f, ImVec2(da.x + S(12), da.y + S(34)), White(p.note && *p.note ? 0.85f : 0.5f), cardNote, inner - S(24));
            float ry = da.y + S(34) + noteH + S(12);
            dl->AddLine(ImVec2(da.x + S(12), ry - S(4)), ImVec2(db.x - S(12), ry - S(4)), White(0.06f));
            char where[128];
            if (flat) std::snprintf(where, sizeof(where), "%s", sc > 0 ? sheets[si].name : mapdata::Title(gi));
            else std::snprintf(where, sizeof(where), "X %d   %s %d", (int)std::lround(p.x), mapdata::Axis(gi), (int)std::lround(p.z));
            Text(dl, T().regular, 12, ImVec2(da.x + S(12), ry + S(3)), White(0.45f), flat ? "Map" : "Position");
            float lw = S(74);
            TextFit(dl, T().medium, 12, ImVec2(da.x + S(12) + lw, ry + S(3)), db.x - S(12) - da.x - S(12) - lw, White(0.85f), where);
            cy += dh + S(14);
            dl->PopClipRect();
            bool got = isFound(card);
            float bw = inner - S(40) - S(8);
            if (cy + S(40) <= kb.y) {
                if (Button("mapfound", got ? "Found" : "Mark as found", ImVec2(ka.x + pad, cy), ImVec2(bw, S(40)), got ? Btn::Primary : Btn::Ghost,
                           got ? ICON_CIRCLE_CHECK : ICON_CHECK)) {
                    if (got) mapFound.erase(foundKey(card));
                    else mapFound.insert(foundKey(card));
                    SaveFound();
                }
                if (ImGui::IsItemHovered()) Tip(got ? "Click to mark it as not found" : "Remember that you found this place");
                if (IconButton("mapgoto", ICON_CROSSHAIR, ImVec2(kb.x - pad - S(40), cy), S(40))) {
                    ImVec2 uv = toUv(p.x, p.z);
                    mapFly[gi] = 1.0f;
                    mapFlyU[gi] = uv.x;
                    mapFlyV[gi] = uv.y;
                    mapFlyZoom[gi] = std::clamp(std::max(zoom, fit * 4.0f), zmin, zmax);
                }
                if (ImGui::IsItemHovered()) Tip("Zoom to it");
            }
            cy += S(40) + S(12);
            if (cy + S(22) <= kb.y) {
                ImVec2 ra(ka.x + pad, cy), rb(kb.x - pad, cy + S(22));
                ImGui::SetCursorScreenPos(ra);
                if (ImGui::InvisibleButton("mapsolo", ImVec2(rb.x - ra.x, rb.y - ra.y))) mapSolo[gi] = !mapSolo[gi];
                bool sh = ImGui::IsItemHovered();
                bool on = mapSolo[gi];
                ImVec2 bx(ra.x, ra.y + S(3)), by(ra.x + S(16), ra.y + S(19));
                if (on) {
                    dl->AddRectFilled(bx, by, Accent());
                    Icon(dl, ImVec2((bx.x + by.x) * 0.5f, (bx.y + by.y) * 0.5f), S(11), White(), ICON_CHECK);
                } else {
                    dl->AddRect(bx, by, White(sh ? 0.5f : 0.3f), 0.0f, S(1.5f));
                }
                Upper(dl, T().semibold, 10.5f, ImVec2(ra.x + S(26), ra.y + S(5)), White(sh || on ? 0.9f : 0.65f), "Hide other places on the map");
            }
            dl->AddRect(ka, kb, White(0.1f));
            if (IconButton("mapclose", ICON_X, ImVec2(kb.x - S(38), ka.y + S(8)), S(30))) {
                mapPick[gi] = -1;
                mapSolo[gi] = false;
            }
        }
    } else {
        std::string msg = !status.empty() ? status + "\xe2\x80\xa6" : pic.loaded ? pic.note : "Loading the map\xe2\x80\xa6";
        float tw = std::min(cw - S(64), S(520));
        ImGui::PushFont(T().regular, S(13));
        ImVec2 ts = ImGui::CalcTextSize(msg.c_str(), nullptr, false, tw);
        ImGui::PopFont();
        Icon(dl, ImVec2(c.x, c.y - ts.y * 0.5f - S(28)), S(34), White(0.18f), ICON_MAP);
        Text(dl, T().regular, 13, ImVec2(std::floor(c.x - ts.x * 0.5f), std::floor(c.y - ts.y * 0.5f)), White(0.6f), msg.c_str(), tw);
    }
    dl->AddRect(a, b, White(0.07f));
    std::string foot = !status.empty() ? status + "\xe2\x80\xa6"
                       : !pic.tex      ? std::string()
                       : sc > 0        ? std::string("Markers sit next to each area's name on the picture.  Scroll to zoom, drag to move, click a marker or a place in the list.")
                                       : pic.note + "  Scroll to zoom, drag to move, click a marker or a place in the list.";
    TextFit(dl, T().regular, 12, ImVec2(a.x, b.y + S(12)), cw, White(0.5f), foot.c_str());
    ImGui::SetCursorScreenPos(o);
    ImGui::Dummy(ImVec2(w, b.y + S(32) - o.y));
}

void Home::DrawLibrary() {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 o = ImGui::GetCursorScreenPos();
    float w = ImGui::GetContentRegionAvail().x;
    const auto& games = Games();
    int ready = 0, building = 0;
    for (const GameDef& g : games) {
        ready += g.ready ? 1 : 0;
        building += g.building ? 1 : 0;
    }
    int owned = 0;
    for (int i = 0; i < (int)games.size(); ++i) owned += games[i].ready && i < (int)installed.size() && installed[i] ? 1 : 0;
    Input(mine ? "minesearch" : "gamesearch", &search, mine ? "Search your games" : "Search games", o, S(280), ICON_SEARCH);
    char buf[96];
    if (mine)
        std::snprintf(buf, sizeof(buf), owned == 1 ? "%d game with mods on this PC" : "%d games with mods on this PC", owned);
    else if (building)
        std::snprintf(buf, sizeof(buf), "%d ready  \xc2\xb7  %d being built  \xc2\xb7  %d coming soon", ready, building,
                      (int)games.size() - ready - building);
    else
        std::snprintf(buf, sizeof(buf), "%d ready  \xc2\xb7  %d coming soon", ready, (int)games.size() - ready);
    TextRight(dl, T().regular, 12, ImVec2(o.x + w, o.y + S(11)), White(0.45f), buf);

    std::string q = Lower(search);
    std::vector<int> shown;
    for (int i = 0; i < (int)games.size(); ++i)
        if ((showSoon || games[i].ready || games[i].building) && (q.empty() || Lower(games[i].name).find(q) != std::string::npos)) shown.push_back(i);
    int& sort = sortPick ? *sortPick : sortLocal;
    auto readyRank = [&](int i) { return games[i].ready ? 0 : games[i].building ? 1 : 2; };
    auto played = [&](int i) { return i < (int)lastPlayed.size() ? lastPlayed[i] : 0LL; };
    auto isInst = [&](int i) { return i < (int)installed.size() && installed[i]; };
    std::vector<std::string>& favs = favPick ? *favPick : favLocal;
    auto isFav = [&](int i) { return std::find(favs.begin(), favs.end(), std::string(games[i].id)) != favs.end(); };
    std::stable_sort(shown.begin(), shown.end(), [&](int a, int b) {
        if (sort == 1 || sort == 2) {
            std::string la = Lower(games[a].name), lb = Lower(games[b].name);
            return sort == 1 ? la < lb : la > lb;
        }
        if (sort == 3 && isInst(a) != isInst(b)) return isInst(a);
        if (sort == 4 && played(a) != played(b)) return played(a) > played(b);
        if (sort == 5 && isFav(a) != isFav(b)) return isFav(a);
        return readyRank(a) < readyRank(b);
    });

    std::vector<int> feat, rest = shown;
    for (int i : shown)
        if (games[i].ready) feat.push_back(i);
    float gap = S(16), top = o.y + S(54);
    if (mine) {
        std::vector<int> own;
        for (int i : feat)
            if (i < (int)installed.size() && installed[i]) own.push_back(i);
        rest.swap(own);
        feat.clear();
        if (rest.empty()) {
            float eh = S(110);
            Card(dl, ImVec2(o.x, top), ImVec2(o.x + w, top + eh));
            Caption(dl, ImVec2(o.x + S(16), top + S(15)), q.empty() ? "No games yet" : "Nothing found");
            Text(dl, T().regular, 13, ImVec2(o.x + S(16), top + S(40)), White(0.7f),
                 q.empty() ? "A game shows up here when Fathom has mods for it and it is installed with Steam on this PC."
                           : "None of your games match the search.",
                 w - S(32));
            ImGui::SetCursorScreenPos(o);
            ImGui::Dummy(ImVec2(w, top + eh - o.y));
            return;
        }
    }

    if (!feat.empty()) {
        int n = (int)feat.size();
        int fc = std::min(n, 2);
        bool carousel = !mine && n > fc;
        int rows = carousel ? 1 : (n + fc - 1) / fc;
        float arrow = S(44);
        float areaW = carousel ? w - arrow - gap : w;
        float fw = std::floor((areaW - gap * (fc - 1)) / fc), fh = S(240), step = fw + gap;
        float off = carousel ? Ease(ImGui::GetID("featoff"), (float)featStart, 10.0f, (float)featStart) : 0.0f;
        if (carousel) dl->PushClipRect(ImVec2(o.x, top - S(2)), ImVec2(o.x + areaW, top + fh + S(2)), true);
        for (int k = 0; k < n; ++k) {
            float p = (float)(k % fc), row = carousel ? 0.0f : (float)(k / fc);
            if (carousel) {
                p = std::fmod((float)k - off, (float)n);
                if (p < -1.0f) p += (float)n;
                if (p >= (float)(n - 1)) p -= (float)n;
                if (p <= -1.0f || p >= (float)fc) continue;
            }
            int idx = feat[k];
            const GameDef& g = games[idx];
            ImVec2 a(std::floor(o.x + p * step), top + row * (fh + gap)), b(a.x + fw, a.y + fh);
            bool whole = p > -0.02f && p < (float)fc - 0.98f;
            bool clicked = false, hovered = false;
            ImGui::PushID(idx);
            if (whole) {
                ImGui::SetCursorScreenPos(a);
                clicked = ImGui::InvisibleButton("feat", ImVec2(fw, fh));
                hovered = ImGui::IsItemHovered();
            }
            float hv = Ease(ImGui::GetID("hover"), hovered ? 1.0f : 0.0f, 18.0f);
            ImGui::PopID();
            float shade = 0.8f + 0.2f * hv;
            ImU32 tint = ImGui::GetColorU32(ImVec4(shade, shade, shade, 1));
            bool loading = ArtLoading(g.appId, art::Hero);
            if (const Art* hero = Find(g.appId, art::Hero)) Cover(dl, *hero, a, b, 0.0f, tint);
            else if (loading) dl->AddRectFilled(a, b, White(0.045f));
            else if (const Art* cap = Find(g.appId, art::Capsule)) Cover(dl, *cap, a, b, 0.0f, tint);
            else Placeholder(dl, a, b, g, 0.0f);
            float mid = a.x + fw * 0.6f;
            dl->AddRectFilledMultiColor(a, ImVec2(mid, b.y), Bg(0.97f), Bg(0.55f), Bg(0.55f), Bg(0.97f));
            dl->AddRectFilledMultiColor(ImVec2(mid, a.y), b, Bg(0.55f), Bg(0.05f), Bg(0.05f), Bg(0.55f));
            if (loading) Loading(dl, a, b, 0.0f);
            dl->AddRect(a, b, hv > 0.01f ? Mix(ImVec4(1, 1, 1, 0.07f), T().accent, hv, 0.9f) : White(0.07f));
            dl->AddRectFilled(a, ImVec2(a.x + S(4), b.y), Accent());
            float x = a.x + S(22);
            float size = 24.0f;
            ImVec2 ts = MeasureUpper(T().semibold, size, g.name);
            while (size > 15.0f && ts.x > fw - S(44)) {
                size -= 1.0f;
                ts = MeasureUpper(T().semibold, size, g.name);
            }
            float ty = b.y - S(18) - S(16) - S(8) - ts.y;
            Badge(dl, ImVec2(x, ty - S(28)), g);
            UpperFit(dl, T().semibold, size, ImVec2(x, ty), fw - S(44), White(0.98f), g.name);
            bool inst = idx < (int)installed.size() && installed[idx];
            Text(dl, T().regular, 12, ImVec2(x, b.y - S(18) - S(15)), White(0.6f), inst ? "Installed on this PC" : "Not installed");
            if (clicked) game = idx;
        }
        if (carousel) dl->PopClipRect();
        if (carousel && IconButton("featnext", ICON_CHEVRON_RIGHT, ImVec2(o.x + w - arrow, top + std::floor((fh - arrow) * 0.5f)), arrow))
            ++featStart;
        top += rows * (fh + gap) + S(6);
    }
    if (!mine) {
        ImVec2 ls = MeasureUpper(T().semibold, 11.5f, "All games");
        Upper(dl, T().semibold, 11.5f, ImVec2(o.x, top), White(0.92f), "All games");
        dl->AddRectFilled(ImVec2(o.x, top + ls.y + S(5)), ImVec2(o.x + ls.x, top + ls.y + S(7)), Accent());
        static const char* const kSorts[] = {"Ready first", "A to Z", "Z to A", "Installed", "Recently played", "Favorites"};
        static const int kOrder[] = {0, 5, 1, 2, 3, 4};
        float cgap = S(6), cx = o.x + w;
        for (int k = 5; k >= 0; --k) cx -= ChipWidth(kSorts[kOrder[k]]) + (k < 5 ? cgap : 0.0f);
        float cy = top + std::floor((ls.y - S(28)) * 0.5f);
        ImVec2 sl = Measure(T().regular, 12, "Sort");
        Text(dl, T().regular, 12, ImVec2(cx - S(10) - sl.x, cy + std::floor((S(28) - sl.y) * 0.5f)), White(0.45f), "Sort");
        for (int j = 0; j < 6; ++j) {
            int k = kOrder[j];
            char id[16];
            std::snprintf(id, sizeof(id), "sort%d", k);
            if (Chip(id, kSorts[k], ImVec2(cx, cy), sort == k)) {
                sort = k;
                featStart = 0;
            }
            cx += ChipWidth(kSorts[k]) + cgap;
        }
        top += std::max(ls.y + S(22), S(28) + S(14));
    }

    float minW = mine ? S(210) : S(118);
    int cols = std::clamp((int)((w + gap) / (minW + gap)), mine ? 2 : 3, 14);
    float cw = std::floor((w - gap * (cols - 1)) / cols), ph = std::floor(cw * 1.5f), ch = ph + (mine ? S(56) : S(46));
    for (int k = 0; k < (int)rest.size(); ++k) {
        int idx = rest[k];
        const GameDef& g = games[idx];
        ImVec2 a(o.x + (k % cols) * (cw + gap), top + (k / cols) * (ch + gap));
        ImGui::SetCursorScreenPos(a);
        ImGui::PushID(idx);
        ImGui::SetNextItemAllowOverlap();
        bool clicked = ImGui::InvisibleButton("game", ImVec2(cw, ch));
        bool hov = ImGui::IsItemHovered();
        float star = S(30);
        ImVec2 sa(a.x + cw - star - S(6), a.y + S(4));
        ImGui::SetCursorScreenPos(sa);
        bool starClick = ImGui::InvisibleButton("fav", ImVec2(star, star));
        bool starHov = ImGui::IsItemHovered();
        if (starHov) hov = true;
        float hv = Ease(ImGui::GetID("hover"), hov ? 1.0f : 0.0f, 18.0f);
        ImGui::PopID();
        bool fav = isFav(idx);
        if (starClick) {
            if (fav) favs.erase(std::remove(favs.begin(), favs.end(), std::string(g.id)), favs.end());
            else favs.push_back(g.id);
            fav = !fav;
            clicked = false;
        }
        float lift = std::floor(hv * S(3));
        ImVec2 pa(a.x, a.y - lift), pb(a.x + cw, a.y + ph - lift);
        float shade = g.ready || g.building ? 1.0f : 0.5f + 0.35f * hv;
        if (const Art* cap = Find(g.appId, art::Capsule)) Cover(dl, *cap, pa, pb, 0.0f, ImGui::GetColorU32(ImVec4(shade, shade, shade, 1)));
        else if (ArtLoading(g.appId, art::Capsule)) Loading(dl, pa, pb, 0.0f);
        else Placeholder(dl, pa, pb, g, 0.0f);
        dl->AddRect(pa, pb, hv > 0.01f ? Mix(ImVec4(1, 1, 1, 0.06f), T().accent, hv) : White(0.06f));
        if (g.ready || hv > 0.01f) dl->AddRectFilled(ImVec2(pa.x, pb.y - S(4)), pb, Accent(g.ready ? 1.0f : hv));
        Badge(dl, ImVec2(pa.x + S(8), pa.y + S(8)), g);
        if (fav || hv > 0.01f) {
            ImVec2 sc(pa.x + cw - S(6) - star * 0.5f, pa.y + S(6) + star * 0.5f);
            float sa2 = fav ? 1.0f : hv;
            dl->AddCircleFilled(sc, star * 0.5f, Bg(0.8f * sa2), 24);
            Icon(dl, sc, S(15), fav ? Accent() : White((starHov ? 0.95f : 0.6f) * hv), ICON_STAR);
            if (starHov) Tip(fav ? "Remove from favorites" : "Add to favorites");
        }
        TextFit(dl, T().semibold, mine ? 16.0f : 13.0f, ImVec2(a.x, a.y + ph + S(10)), cw, White(g.ready || g.building ? 0.96f : 0.8f), g.name);
        bool inst = idx < (int)installed.size() && installed[idx];
        Status(dl, ImVec2(a.x, a.y + ph + (mine ? S(34) : S(28))), inst);
        if (clicked) game = idx;
    }
    if (shown.empty()) Text(dl, T().regular, 13, ImVec2(o.x, top + S(8)), White(0.45f), "No game matches your search");
    int rows = rest.empty() ? 0 : ((int)rest.size() + cols - 1) / cols;
    ImGui::SetCursorScreenPos(o);
    ImGui::Dummy(ImVec2(w, std::max(top + rows * (ch + gap), top + S(40)) - o.y));
}

void Home::DrawGame() {
    const GameDef& g = Games()[game];
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 o = ImGui::GetCursorScreenPos();
    float w = ImGui::GetContentRegionAvail().x;
    float bh = std::min(std::floor(w * 0.28f), S(300));
    ImVec2 a = o, b(o.x + w, o.y + bh);
    bool loading = ArtLoading(g.appId, art::Hero);
    if (const Art* hero = Find(g.appId, art::Hero)) Cover(dl, *hero, a, b, 0.0f, IM_COL32_WHITE);
    else if (loading) dl->AddRectFilled(a, b, White(0.045f));
    else if (const Art* cap = Find(g.appId, art::Capsule)) Cover(dl, *cap, a, b, 0.0f, ImGui::GetColorU32(ImVec4(0.55f, 0.55f, 0.55f, 1)));
    else Placeholder(dl, a, b, g, 0.0f);
    float mid = a.x + w * 0.55f;
    dl->AddRectFilledMultiColor(a, ImVec2(mid, b.y), Bg(0.96f), Bg(0.6f), Bg(0.6f), Bg(0.96f));
    dl->AddRectFilledMultiColor(ImVec2(mid, a.y), b, Bg(0.6f), Bg(0.1f), Bg(0.1f), Bg(0.6f));
    dl->AddRectFilledMultiColor(ImVec2(a.x, b.y - bh * 0.35f), b, Bg(0.0f), Bg(0.0f), Bg(0.7f), Bg(0.7f));
    if (loading) Loading(dl, a, b, 0.0f);
    dl->AddRect(a, b, White(0.07f));
    dl->AddRectFilled(a, ImVec2(a.x + S(4), b.y), Accent());

    bool sn2 = std::strcmp(g.id, "subnautica2") == 0;
    bool sn1 = std::strcmp(g.id, "subnautica") == 0;
    bool sotf = std::strcmp(g.id, "sonsoftheforest") == 0;
    bool ukGame = std::strcmp(g.id, "ultrakill") == 0;
    bool gdGame = std::strcmp(g.id, "geometrydash") == 0;
    bool bl3Game = std::strcmp(g.id, "borderlands3") == 0;
    bool gtavGame = std::strcmp(g.id, "gtav") == 0;
    bool cpGame = std::strcmp(g.id, "cyberpunk2077") == 0;
    bool fnafGame = std::strcmp(g.id, "fnaf1") == 0;
    bool gtGame = std::strcmp(g.id, "gorillatag") == 0;
    bool totfGame = std::strcmp(g.id, "thrillofthefight") == 0;
    bool s1Game = std::strcmp(g.id, "schedule1") == 0;
    bool ccGame = std::strcmp(g.id, "cookieclicker") == 0;
    bool beGame = std::strcmp(g.id, "minecraftbedrock") == 0;
    bool forestGame = std::strcmp(g.id, "theforest") == 0;
    bool mc = std::strcmp(g.id, "minecraft") == 0;
    const inject::Paths& gp = sn1 ? sn1Paths : sotf ? sotfPaths : ukGame ? ukPaths : gdGame ? gdPaths : bl3Game ? bl3Paths : gtavGame ? gtavPaths : cpGame ? cpPaths : fnafGame ? fnafPaths : gtGame ? gtPaths : totfGame ? totfPaths : s1Game ? s1Paths : ccGame ? ccPaths : beGame ? bePaths : forestGame ? forestPaths : paths;
    inject::GameState gs = sn1 ? sn1State : sotf ? sotfState : ukGame ? ukState : gdGame ? gdState : bl3Game ? bl3State : gtavGame ? gtavState : cpGame ? cpState : fnafGame ? fnafState : gtGame ? gtState : totfGame ? totfState : s1Game ? s1State : ccGame ? ccState : beGame ? beState : forestGame ? forestState : state;
    bool running = gs != inject::GameState::NotRunning;
    bool injected = gs == inject::GameState::Injected;
    std::string line;
    if (mc)
        line = mcBusy ? "Setting up the Fathom install in the Minecraft Launcher."
               : mcLinked && !mcWorld ? "Connected. Join a world, then press " + openKey + " in the game for the Fathom menu."
               : mcLinked && mcMenu ? "Connected. Press " + openKey + " in the game for the Fathom menu, or use the pages on the left."
               : mcLinked ? "Connected. If the menu does not open, set Graphics API to Prefer OpenGL in Video Settings."
               : mcOpen ? "Minecraft is open without Fathom. Close it, press Start game and play the Fathom install."
               : mcNeedFabric ? "Install Fabric first, then press Start game."
                              : "Press Start game. Fathom makes its own install in the Minecraft Launcher.";
    else if (g.building) line = "The menu for this game is being built. Look at the modules on the left.";
    else if (!g.ready) line = "Coming soon. Fathom does not support this game yet.";
    else if (gtavGame && gtavBattlEye) line = "BattlEye is on. Turn it off in the Rockstar Games Launcher settings, then start GTA V again.";
    else if (gtGame && injected && liveLinked && inGameMenu) line = "Cheats work right here in the pages on the left. In the game, Y on the left controller or " + openKey + " opens the menu on your left hand.";
    else if (gtGame && injected && liveLinked) line = "Cheats work right here in the pages on the left. Press Unload to take the menu out of the game.";
    else if (gtGame && injected) line = "The menu is running. Press Y on the left controller or " + openKey + " to open it on your left hand, " + unloadKey + " to unload it.";
    else if (totfGame && injected && liveLinked && inGameMenu) line = "Cheats work right here in the pages on the left. In the game, press Y on the left controller (the menu button on Steam) to open the menu above your left hand.";
    else if (totfGame && injected && liveLinked) line = "Cheats work right here in the pages on the left. Press Unload to take the menu out of the game.";
    else if (totfGame && injected) line = "The menu is running. Press Y on the left controller (the menu button on Steam) to open it above your left hand. Unload it in its Settings tab.";
    else if (injected && liveLinked && inGameMenu) line = "Cheats work right here in the pages on the left. In the game, " + openKey + " opens the menu and " + unloadKey + " unloads it.";
    else if (injected && liveLinked) line = "Cheats work right here in the pages on the left. Press " + unloadKey + " in the game to unload the menu.";
    else if (injected) line = "The menu is running. Press " + openKey + " in the game to open it, " + unloadKey + " to unload it.";
    else if (running) line = "The game is open. Press Inject to load the menu into it.";
    else line = "Start the game first, then press Inject.";
    bool unloadButton = !mc && g.ready && injected && liveLinked && canUnload && !busy;
    float nameW = w - S(28) - S(28) - S(196) - S(16) - (unloadButton ? S(152) : 0.0f);
    float nameSize = 32.0f;
    while (nameSize > 20.0f && MeasureUpper(T().semibold, nameSize, g.name).x > nameW) nameSize -= 1.0f;
    ImVec2 ns = MeasureUpper(T().semibold, nameSize, g.name);
    UpperFit(dl, T().semibold, nameSize, ImVec2(a.x + S(28), b.y - S(50) - ns.y), nameW, White(0.98f), g.name);
    Text(dl, T().regular, 13, ImVec2(a.x + S(28), b.y - S(40)), White(0.8f), line.c_str(), w - S(unloadButton ? 440.0f : 280.0f));

    ImVec2 bs(S(196), S(50));
    ImVec2 bp(b.x - S(28) - bs.x, b.y - S(28) - bs.y);
    if (unloadButton && Button("unload", "Unload", ImVec2(bp.x - S(12) - S(140), bp.y), ImVec2(S(140), bs.y), Btn::Ghost, ICON_X, true)) unloadNow = true;
    if (mc) {
        if (mcBusy) Button("main", mcStep.c_str(), bp, bs, Btn::Primary, ICON_REFRESH_CW, false);
        else if (mcLinked) Button("main", "Connected", bp, bs, Btn::Tint, ICON_CHECK, false);
        else if (mcOpen) Button("main", "Running", bp, bs, Btn::Tint, ICON_PLAY, false);
        else if (Button("main", "Start game", bp, bs, Btn::Primary, ICON_PLAY, true)) startNow = true;
    } else if (g.building) {
        if (Button("main", "Start game", bp, bs, Btn::Primary, ICON_PLAY, true)) StartGame(g);
    } else if (!g.ready) {
        Button("main", "Coming soon", bp, bs, Btn::Ghost, ICON_LOCK, false);
    } else if (busy) {
        Button("main", "Injecting\xe2\x80\xa6", bp, bs, Btn::Primary, ICON_REFRESH_CW, false);
    } else if (injected) {
        Button("main", "Injected", bp, bs, Btn::Tint, ICON_CHECK, false);
    } else if (running) {
        if (Button("main", "Inject", bp, bs, Btn::Primary, ICON_ZAP, gp.found)) {
            injectNow = true;
            injectGame = sn1 ? 1 : sotf ? 2 : ukGame ? 3 : gdGame ? 4 : bl3Game ? 5 : gtavGame ? 6 : cpGame ? 7 : fnafGame ? 8 : gtGame ? 9 : totfGame ? 10 : s1Game ? 11 : ccGame ? 12 : beGame ? 13 : forestGame ? 14 : 0;
        }
    } else {
        if (Button("main", "Start game", bp, bs, Btn::Primary, ICON_PLAY, true)) startNow = true;
    }

    float y = b.y + S(16);
    if (mc) {
        DrawMinecraftCards(y, w, o);
        return;
    }
    if ((sn2 || sn1 || sotf || ukGame || gdGame || bl3Game || gtavGame || cpGame || fnafGame || gtGame || totfGame || s1Game || ccGame || beGame || forestGame) && g.ready) {
        bool steam = Narrow(gp.win64).find("steamapps") != std::string::npos;
        DrawGameCards(y, w, o, gp, gs,
                      gtGame ? (gp.win64.empty() ? "Gorilla Tag" : steam ? "Gorilla Tag (Steam)" : "Gorilla Tag (Meta)") : totfGame ? (gp.win64.empty() ? "The Thrill of the Fight" : steam ? "The Thrill of the Fight (Steam)" : "The Thrill of the Fight (Meta)") : sn1 ? "Subnautica (Steam)" : sotf ? "Sons Of The Forest (Steam)" : ukGame ? "ULTRAKILL (Steam)" : gdGame ? "Geometry Dash (Steam)" : bl3Game ? "Borderlands 3 (Steam)" : gtavGame ? "Grand Theft Auto V Enhanced" : cpGame ? "Cyberpunk 2077 (Steam)" : fnafGame ? "Five Nights at Freddy's (Steam)" : s1Game ? "Schedule I (Steam)" : ccGame ? "Cookie Clicker (Steam)" : beGame ? "Minecraft for Windows (Xbox app)" : forestGame ? "The Forest (Steam)" : "Subnautica2 (Steam)",
                      sn1 ? "fathom_sn1.dll" : sotf ? "fathom_sotf.dll" : ukGame ? "fathom_ultrakill.dll" : gdGame ? "fathom_gd.dll" : bl3Game ? "fathom_bl3.dll" : gtavGame ? "fathom_gtav.dll" : cpGame ? "fathom_cyberpunk.dll" : fnafGame ? "fathom_fnaf1.dll" : gtGame ? "fathom_gorillatag.dll" : totfGame ? "fathom_totf.dll" : s1Game ? "fathom_schedule1.dll" : ccGame ? "fathom_cookieclicker.dll" : beGame ? "fathom_mcbe.dll" : forestGame ? "fathom_theforest.dll" : "fathom.dll", gtavGame, gtGame ? 1 : totfGame ? 2 : 0);
        return;
    }
    float ch = S(132);
    Card(dl, ImVec2(o.x, y), ImVec2(o.x + w, y + ch), g.building);
    Caption(dl, ImVec2(o.x + S(16), y + S(15)), g.building ? "Being built" : "Coming soon");
    Text(dl, T().regular, 13, ImVec2(o.x + S(16), y + S(40)), White(0.7f),
         g.building ? "Every page on the left shows the modules that are coming. They do not work in the game yet, so there is no Inject button."
                    : "Fathom will get a menu for this game in a later update.",
         w - S(32));
    bool inst = game < (int)installed.size() && installed[game];
    Row(dl, ImVec2(o.x + S(16), y + S(86)), w - S(32) - S(140) - S(24), "On this PC",
        inst ? (game < (int)installedWith.size() && installedWith[game] ? installedWith[game] : "Installed on this PC") : "Not installed", inst);
    std::string store = g.appId > 0 ? "https://store.steampowered.com/app/" + std::to_string(g.appId) : g.site ? g.site : "";
    if (!store.empty() &&
        Button("store", g.appId > 0 ? "Steam page" : "Website", ImVec2(o.x + w - S(16) - S(140), y + ch - S(50)), ImVec2(S(140), S(34)), Btn::Ghost, ICON_GLOBE, true)) {
        std::wstring url(store.begin(), store.end());
        ShellExecuteW(nullptr, L"open", url.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
    }
    ImGui::SetCursorScreenPos(o);
    ImGui::Dummy(ImVec2(w, y + ch - o.y));
}

void Home::DrawMinecraftCards(float y, float w, ImVec2 o) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    float colW = std::floor((w - S(16)) * 0.5f);
    float ch = S(220);
    ImVec2 c1(o.x, y), c2(o.x + colW + S(16), y);
    Card(dl, c1, ImVec2(c1.x + colW, y + ch), true);
    Caption(dl, ImVec2(c1.x + S(16), y + S(15)), "How it works");
    Step(dl, ImVec2(c1.x + S(16), y + S(44)), colW - S(32), 1, "Press Start game", "Fathom makes a Fathom install with Fabric API.", mcReady);
    Step(dl, ImVec2(c1.x + S(16), y + S(98)), colW - S(32), 2, "Play Fathom", "Pick Fathom in the Minecraft Launcher.", mcLinked);
    std::string last = "Press " + openKey + " in a world";
    Step(dl, ImVec2(c1.x + S(16), y + S(152)), colW - S(32), 3, last.c_str(), "The Fathom menu opens in the game.", mcLinked && mcWorld && mcMenu);

    Card(dl, c2, ImVec2(c2.x + colW, y + ch));
    Caption(dl, ImVec2(c2.x + S(16), y + S(15)), "Fathom install");
    std::string api = mcApi;
    if (api.rfind("fabric-api-", 0) == 0) api = api.substr(11);
    if (api.size() > 4 && api.compare(api.size() - 4, 4, ".jar") == 0) api.resize(api.size() - 4);
    Row(dl, ImVec2(c2.x + S(16), y + S(46)), colW - S(32), "Minecraft", mcGame.empty() ? (mcNeedFabric ? "Needs Fabric" : "-") : mcGame, !mcGame.empty());
    Row(dl, ImVec2(c2.x + S(16), y + S(74)), colW - S(32), "Fabric API", api.empty() ? "Added on Start game" : api, !api.empty());
    Row(dl, ImVec2(c2.x + S(16), y + S(102)), colW - S(32), "Fathom mod", mcReady ? "Ready" : "Added on Start game", mcReady);
    if (!mcMods.empty() && ImGui::IsMouseHoveringRect(ImVec2(c2.x, y + S(40)), ImVec2(c2.x + colW, y + S(124)))) Tip(Narrow(mcMods).c_str());
    float bw = std::floor((colW - S(40)) * 0.5f);
    std::error_code ec;
    if (mcNeedFabric) {
        if (Button("mcfabric", "Get Fabric", ImVec2(c2.x + S(16), y + ch - S(52)), ImVec2(bw, S(34)), Btn::Tint, ICON_DOWNLOAD, true))
            ShellExecuteW(nullptr, L"open", L"https://fabricmc.net/use/installer/", nullptr, nullptr, SW_SHOWNORMAL);
    } else {
        bool hasMods = !mcMods.empty() && std::filesystem::is_directory(mcMods, ec);
        if (Button("mcmods", "Mods folder", ImVec2(c2.x + S(16), y + ch - S(52)), ImVec2(bw, S(34)), Btn::Ghost, ICON_FOLDER_OPEN, hasMods))
            ShellExecuteW(nullptr, L"open", mcMods.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
    }
    bool hasLog = !mcLog.empty() && std::filesystem::exists(mcLog, ec);
    if (Button("mclog", "Open log", ImVec2(c2.x + S(24) + bw, y + ch - S(52)), ImVec2(bw, S(34)), Btn::Ghost, ICON_INFO, hasLog)) {
        logPath = mcLog;
        logTitle = "Minecraft";
    }
    ImGui::SetCursorScreenPos(o);
    ImGui::Dummy(ImVec2(w, y + ch - o.y));
}

void Home::DrawGameCards(float y, float w, ImVec2 o, const inject::Paths& paths, inject::GameState state, const char* folderName, const char* dllName, bool gtav, int vr) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    bool running = state != inject::GameState::NotRunning;
    bool injected = state == inject::GameState::Injected;
    float colW = std::floor((w - S(16)) * 0.5f);
    float ch = S(220);
    ImVec2 c1(o.x, y), c2(o.x + colW + S(16), y);
    Card(dl, c1, ImVec2(c1.x + colW, y + ch), true);
    Caption(dl, ImVec2(c1.x + S(16), y + S(15)), "How it works");
    Step(dl, ImVec2(c1.x + S(16), y + S(44)), colW - S(32), 1, "Check the cheats", "Every page on the left is a part of the menu.", false);
    Step(dl, ImVec2(c1.x + S(16), y + S(98)), colW - S(32), 2, "Start the game", gtav ? "Turn BattlEye off in the Rockstar Games Launcher, then load Story Mode." : vr ? "Put on your headset and wait until you're in the game." : "Wait for the main menu or load your save.", running);
    std::string last = vr && inGameMenu ? std::string("Then turn cheats on here, or open the menu with your left controller in VR.")
                       : inGameMenu ? "Then turn cheats on here, or press " + openKey + " in the game." : std::string("Then turn cheats on in the pages on the left.");
    Step(dl, ImVec2(c1.x + S(16), y + S(152)), colW - S(32), 3, "Press Inject", last.c_str(), injected);

    Card(dl, c2, ImVec2(c2.x + colW, y + ch));
    Caption(dl, ImVec2(c2.x + S(16), y + S(15)), "Files");
    std::error_code ec;
    bool hasDll = !paths.bundled.empty() && std::filesystem::exists(paths.bundled, ec);
    if (paths.found && !paths.bundled.empty() && !hasDll) menuWanted = std::filesystem::path(paths.bundled).filename().wstring();
    Row(dl, ImVec2(c2.x + S(16), y + S(46)), colW - S(32), "Game folder", !paths.win64.empty() ? folderName : "Not found", !paths.win64.empty());
    if (!paths.win64.empty() && ImGui::IsMouseHoveringRect(ImVec2(c2.x, y + S(40)), ImVec2(c2.x + colW, y + S(66)))) Tip(Narrow(paths.win64).c_str());
    Row(dl, ImVec2(c2.x + S(16), y + S(74)), colW - S(32), "Menu file", hasDll ? dllName : !menuWanted.empty() && !menuNote.empty() ? menuNote.c_str() : "Downloads when you need it", hasDll || menuWanted.empty() || !menuFailed);
    Row(dl, ImVec2(c2.x + S(16), y + S(102)), colW - S(32), "Settings", paths.found ? "settings.json" : "-", paths.found);
    if (gtav) {
        bool shv = (!paths.folder.empty() && std::filesystem::exists(std::filesystem::path(paths.folder) / L"ScriptHookV.dll", ec)) ||
                   (!paths.win64.empty() && std::filesystem::exists(std::filesystem::path(paths.win64) / L"ScriptHookV.dll", ec));
        Row(dl, ImVec2(c2.x + S(16), y + S(130)), colW - S(32), "Script Hook V", shv ? "ScriptHookV.dll" : "", shv);
        if (!shv) {
            float room = colW - S(32) - S(150);
            const char* label = Measure(T().medium, 13, "Find in Downloads").x + S(46) <= room ? "Find in Downloads" : "Find";
            float fw = std::min(room, Measure(T().medium, 13, label).x + S(46));
            ImVec2 fp(c2.x + S(16) + S(120), y + S(125));
            if (fw > S(40) && Button("findhook", label, fp, ImVec2(fw, S(24)), Btn::Tint, ICON_SEARCH, !busy && paths.found)) findHook = true;
            if (ImGui::IsMouseHoveringRect(ImVec2(c2.x, y + S(124)), ImVec2(c2.x + colW, y + S(150))))
                Tip("Download Script Hook V from dev-c.com, then press Find in Downloads. Fathom checks that it is the official file and asks before it installs it");
        }
    }
    float bw = std::floor((colW - S(40)) * 0.5f);
    if (Button("folder", "Open folder", ImVec2(c2.x + S(16), y + ch - S(52)), ImVec2(bw, S(34)), Btn::Ghost, ICON_FOLDER_OPEN, paths.found))
        ShellExecuteW(nullptr, L"open", paths.folder.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
    bool hasLog = paths.found && std::filesystem::exists(paths.log, ec);
    if (Button("log", "Open log", ImVec2(c2.x + S(24) + bw, y + ch - S(52)), ImVec2(bw, S(34)), Btn::Ghost, ICON_INFO, hasLog))
    {
        logPath = paths.log;
        logTitle = Games()[game].name;
    }

    if (vr) {
        std::vector<std::array<std::string, 2>> controls;
        if (vr == 1 && inGameMenu)
            controls = {{"Y (left controller)", "Open or close the menu"},
                         {openKey, "Open or close, game window in front"},
                         {"Right index finger", "Press buttons"},
                         {unloadKey, "Unload, game window in front"},
                         {"Right trigger", "Press while pointing (Hand pointer)"},
                         {"Hold B", "Fly"},
                         {"Hold a trigger", "Jetpack"},
                         {"Hold grip", "Platforms, or stick to a wall or tree"},
                         {"Hold every button", "Leave the room (Hold to leave)"}};
        else if (vr == 1)
            controls = {{unloadKey, "Unload, game window in front"}, {"Hold B", "Fly"}, {"Hold a trigger", "Jetpack"},
                        {"Hold grip", "Platforms, or stick to a wall or tree"}, {"Hold every button", "Leave the room (Hold to leave)"}};
        else if (inGameMenu)
            controls = {{"Y or menu button", "Open or close (menu button on Steam)"},
                         {"Right glove", "Aim the beam or tap a button"},
                         {"Right trigger", "Press where the beam points"},
                         {"Menu presses", "Never count as punches"},
                         {"Unload", "Settings tab on the board, or the app's Unload"}};
        else
            controls = {{"Unload", "The app's Unload button"}};
        bool online = vr == 1;
        int rows = ((int)controls.size() + 1) / 2;
        y += ch + S(16);
        float vh = S(46) + S(28) * rows + (online ? S(52) : S(14));
        Card(dl, ImVec2(o.x, y), ImVec2(o.x + w, y + vh));
        Caption(dl, ImVec2(o.x + S(16), y + S(15)), "Controls");
        float cw = std::floor((w - S(48)) * 0.5f);
        for (int i = 0; i < (int)controls.size(); ++i) {
            ImVec2 p(o.x + S(16) + (i % 2) * (cw + S(16)), y + S(46) + (i / 2) * S(28));
            TextFit(dl, T().medium, 12.5f, p, S(132), White(0.55f), controls[i][0].c_str());
            TextFit(dl, T().medium, 12.5f, ImVec2(p.x + S(140), p.y), cw - S(140), White(0.9f), controls[i][1].c_str());
            dl->AddLine(ImVec2(p.x, p.y + S(22)), ImVec2(p.x + cw, p.y + S(22)), White(0.06f));
        }
        if (online) {
            Icon(dl, ImVec2(o.x + S(24), y + vh - S(24)), S(14), Danger(), ICON_TRIANGLE_ALERT);
            Text(dl, T().regular, 12.5f, ImVec2(o.x + S(38), y + vh - S(32)), White(0.7f), "Gorilla Tag is online. Other players can see what you do and report you.", w - S(60));
        }
        ImGui::SetCursorScreenPos(o);
        ImGui::Dummy(ImVec2(w, y + vh - o.y));
        return;
    }

    ImGui::SetCursorScreenPos(o);
    ImGui::Dummy(ImVec2(w, y + ch - o.y));
}

}
