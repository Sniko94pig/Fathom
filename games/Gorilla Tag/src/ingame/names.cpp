#include "ingame/groups.h"
#include "ingame/gt.h"
#include "ingame/roompage.h"
#include "ui/icons.h"
#include "ui/ui.h"
#include "vr/panel_ui.h"
#include <cctype>
#include <cmath>
#include <mutex>

namespace gtname {

namespace {

using gt::Ctx;
using gt::World;

const size_t kMaxName = 12;
const int kEnterKey = 13;
const int kWarning = 13;
const int kLoading = 14;
const int kNetIdle = 2;
const int kNetInGame = 4;
const int kKidNames = 1;
const double kCheckGap = 0.25;
const double kWait = 15.0;
const double kCooldown = 10.0;

un::Fd computerInst("GorillaNetworking.GorillaComputer", "instance");
un::Fd inited("GorillaNetworking.GorillaComputer", "initialized");
un::Fd currentName("GorillaNetworking.GorillaComputer", "currentName");
un::Fd savedName("GorillaNetworking.GorillaComputer", "savedName");
un::Fd rateLimited("GorillaNetworking.GorillaComputer", "nameCheckRateLimited");
un::Fd screenText("GorillaNetworking.GorillaComputer", "screenText");
un::Fn processName("GorillaNetworking.GorillaComputer", "ProcessNameState", {"GorillaNetworking.GorillaKeyboardBindings"});
un::Fn screenState("GorillaNetworking.GorillaComputer", "get_currentState", 0);
un::Fn tagsOn("GorillaNetworking.GorillaComputer", "get_NametagsEnabled", 0);
un::Fn nameAllowed("GorillaNetworking.GorillaComputer", "CheckAutoBanListForName", {"System.String"});
un::Fn updateScreen("GorillaNetworking.GorillaComputer", "UpdateScreen", 0);
un::Fn popState("GorillaNetworking.GorillaComputer", "PopState", 0);
un::Fn textFailed("GorillaNetworking.GorillaText", "get_IsFailed", 0);
un::Fn kidAllowed("KIDManager", "HasPermissionToUseFeature", 1);
un::Fn netState("NetworkSystem", "get_netState", 0);
un::Fn myNick("NetworkSystem", "GetMyNickName", 0);
un::Fd serverInst("GorillaNetworking.GorillaServer", "Instance");
un::Fd authInst("GorillaNetworking.PlayFabAuthenticator", "instance");
un::Fn loggedIn("PlayFab.PlayFabCloudScriptAPI", "IsEntityLoggedIn", 0);

std::mutex lock;
std::string mine, setting, blocked = "Wait until the game is online";
double sentAt = 0.0, lastSent = -1000.0, nextCheck = 0.0;

std::string Upper(std::string s) {
    for (char& ch : s) ch = (char)std::toupper((unsigned char)ch);
    return s;
}

std::string Lower(std::string s) {
    for (char& ch : s) ch = (char)std::tolower((unsigned char)ch);
    return s;
}

std::string Text(un::Fd& fd, mono::Object* comp) {
    mono::Object* s = un::Alive(comp) ? fd.Ref(comp) : nullptr;
    return s ? mono::Str(s) : std::string();
}

int State(mono::Object* comp) { return un::Alive(comp) ? screenState.Val<int>(comp, {}, 0) : 0; }

bool Failed(mono::Object* comp) {
    if (!screenText.ok() || !textFailed.ok() || !un::Alive(comp)) return false;
    mono::Object* t = screenText.Ref(comp);
    return t && textFailed.Bool(t);
}

bool Limited(mono::Object* comp) { return rateLimited.ok() && un::Alive(comp) && rateLimited.Get<uint8_t>(comp) != 0; }

int Allowed(int feature) {
    bool ok = false;
    mono::Object* r = kidAllowed.Call(nullptr, {&feature}, &ok);
    if (!ok) return -1;
    return mono::Result<uint8_t>(r, 0) ? 1 : 0;
}

bool Online(const World& w) {
    int ns = w.net ? netState.Val<int>(w.net, {}, -1) : -1;
    if (ns != kNetIdle && ns != kNetInGame) return false;
    if (serverInst.ok() && !serverInst.Static()) return false;
    if (authInst.ok() && !authInst.Static()) return false;
    if (loggedIn.ok() && !loggedIn.Bool(nullptr)) return false;
    return true;
}

std::string Nick(const World& w) {
    if (!w.net || !myNick.ok()) return {};
    bool ok = false;
    mono::Object* s = myNick.CallV(w.net, {}, &ok);
    return ok && s ? mono::Str(s) : std::string();
}

std::string Why(const World& w, mono::Object* comp) {
    if (!un::Alive(comp) || !inited.Get<uint8_t>(comp)) return "The room computer is not loaded yet";
    if (!Online(w)) return "Wait until the game is online";
    if (Failed(comp)) return "The room computer shows an error";
    int k = Allowed(kKidNames);
    if (k < 0) return "Wait until the game is online";
    if (!k) return "Your account settings don't allow custom names";
    if (!tagsOn.Bool(comp)) return "Turn on name tags on the room computer first";
    int st = State(comp);
    if (st == kWarning) return "Type YES on the room computer's name screen first";
    if (st == kLoading) return "The room computer is busy, try again in a moment";
    return {};
}

std::string Check(const World& w, mono::Object* comp, const std::string& name, double now) {
    std::string no = Why(w, comp);
    if (!no.empty()) return no;
    if (Text(savedName, comp) == name) return "Your name is already " + name;
    {
        std::lock_guard<std::mutex> g(lock);
        if (!setting.empty()) return "Still checking the name " + setting;
        if (now >= lastSent && now - lastSent < kCooldown) return "Wait a few seconds before the next name";
    }
    bool ok = false;
    mono::Object* r = nameAllowed.Call(comp, {un::Str(name.c_str())}, &ok);
    if (!ok) return "Could not check the name, try again";
    if (!mono::Result<uint8_t>(r, 0)) return "Gorilla Tag does not allow that name";
    return {};
}

void Set(const Ctx& c, const World& w, const std::string& name) {
    mono::Object* comp = computerInst.Static();
    std::string no = Check(w, comp, name, c.now);
    if (!no.empty()) {
        c.Note(no);
        return;
    }
    mono::Object* s = un::Str(name.c_str());
    if (!s) return;
    currentName.SetRef(comp, s);
    if (rateLimited.ok()) rateLimited.Set<uint8_t>(comp, 0);
    int key = kEnterKey;
    bool ok = false;
    processName.Call(comp, {&key}, &ok);
    int st = State(comp);
    if (!ok) {
        if (st == kLoading && popState.ok()) popState.Call(comp);
        c.Note("Could not change your name");
        return;
    }
    if (updateScreen.ok()) updateScreen.Call(comp);
    if (st != kLoading) {
        c.Note("The game did not take the name " + name);
        return;
    }
    LOG("changing the player name");
    std::lock_guard<std::mutex> g(lock);
    setting = name;
    sentAt = c.now;
    lastSent = c.now;
}

std::string Outcome(const World& w, mono::Object* comp, const std::string& name, double now, double sent, bool& done) {
    done = true;
    if (Text(savedName, comp) == name) {
        std::string nick = Nick(w);
        if (!nick.empty() && nick != name) return "The name " + name + " is saved and shows after a restart";
        return "Your name is now " + name;
    }
    if (Lower(Text(currentName, comp)) == "gorilla") {
        if (State(comp) == kWarning) return "The game refused " + name + ", type YES on the room computer";
        return "The game refused the name " + name;
    }
    if (Limited(comp)) return "Too many name checks, wait a minute and try again";
    if (Failed(comp)) return "The room computer shows an error";
    if (State(comp) != kLoading) return "Could not check the name, try again later";
    if (now - sent > kWait || now < sent) return "No answer about the name, try again later";
    done = false;
    return {};
}

void Status(ImDrawList* dl, ImVec2 pos, float w, const std::string& now, const std::string& busy, const std::string& no) {
    if (!busy.empty())
        roompage::Line(dl, pos, w, ICON_REFRESH_CW, ui::Accent(), "Checking the name " + busy);
    else if (!no.empty())
        roompage::Line(dl, pos, w, ICON_INFO, ui::White(0.55f), no);
    else if (!now.empty())
        roompage::Line(dl, pos, w, ICON_CIRCLE_CHECK, ui::Good(), "Your name is " + Upper(now));
    else
        roompage::Line(dl, pos, w, ICON_INFO, ui::White(0.55f), "Type a name, then press Set name");
}

}

bool Resolve() { return true; }

bool Supported(const std::string& id) {
    if (id != "name_changer") return false;
    return computerInst.ok() && inited.ok() && currentName.ok() && savedName.ok() && processName.ok() && screenState.ok() && tagsOn.ok() &&
           nameAllowed.ok() && kidAllowed.ok() && netState.ok();
}

void Tick(const Ctx& c) {
    if (!c.w || c.stopping) return;
    const World& w = *c.w;
    if (c.now < nextCheck && c.now >= nextCheck - 5.0) return;
    nextCheck = c.now + kCheckGap;
    mono::Object* comp = computerInst.Static();
    std::string why = w.ready ? Why(w, comp) : std::string("Wait until the game has loaded");
    std::string now = Text(savedName, comp);
    std::string busy;
    double sent = 0.0;
    {
        std::lock_guard<std::mutex> g(lock);
        busy = setting;
        sent = sentAt;
    }
    std::string note;
    bool done = false;
    if (!busy.empty()) note = Outcome(w, comp, busy, c.now, sent, done);
    {
        std::lock_guard<std::mutex> g(lock);
        blocked = why;
        mine = now;
        if (done) setting.clear();
    }
    if (done && !note.empty()) c.Note(note);
}

void Release(const Ctx&) {
    std::lock_guard<std::mutex> g(lock);
    setting.clear();
}

void Action(const std::string& id, const std::vector<std::string>& in, const Ctx& c) {
    if (id != "name_changer" || !c.w) return;
    std::string name = roompage::Clean(in.empty() ? std::string() : in[0]);
    if (!roompage::Valid(name, kMaxName)) return;
    Set(c, *c.w, name);
}

std::string Result(const std::string& id, const std::vector<std::string>& in) {
    if (id != "name_changer") return {};
    std::string name = roompage::Clean(in.empty() ? std::string() : in[0]);
    if (name.empty()) return "Type a name first";
    if (name.size() > kMaxName) return "Names are at most 12 letters and numbers";
    if (!roompage::Valid(name, kMaxName)) return "Names only use letters and numbers";
    std::lock_guard<std::mutex> g(lock);
    if (!setting.empty()) return "Still checking the name " + setting;
    if (!blocked.empty()) return blocked;
    if (mine == name) return "Your name is already " + name;
    return "Checking the name " + name;
}

void NamePage(ImVec2 a, ImVec2 b) {
    std::string now, busy, no;
    {
        std::lock_guard<std::mutex> g(lock);
        now = mine;
        busy = setting;
        no = blocked;
    }
    core::Model* m = vrui::Model();
    core::Feature* f = m ? m->find("name_changer") : nullptr;
    ImDrawList* dl = ImGui::GetWindowDrawList();
    float x = a.x, y = a.y, w = b.x - a.x;
    if (f && f->inputs.empty()) f->inputs = {""};
    std::string name = f ? roompage::Keep(f->inputs[0], kMaxName) : std::string();
    if (f && f->inputs[0] != name) f->inputs[0] = name;
    float boxH = ui::S(62);
    roompage::TextBox(dl, ImVec2(x, y), ImVec2(b.x, y + boxH), name, kMaxName, "Type a name");
    y += boxH + ui::S(6);
    Status(dl, ImVec2(x, y), w, now, busy, no);
    y += roompage::LineHeight() + ui::S(10);
    bool usable = f && f->available && !f->building;
    std::string typed = name;
    y += roompage::Keys("nk", ImVec2(x, y), w, typed, kMaxName, usable) + ui::S(12);
    if (f && typed != name) f->inputs[0] = typed;
    float bh = ui::S(46), clearW = std::floor((w - ui::S(8)) / 3);
    bool canSet = usable && !name.empty() && busy.empty();
    if (ui::Button("nk_clear", "Clear", ImVec2(x, y), ImVec2(clearW, bh), ui::Btn::Ghost, ICON_X, usable && !name.empty()) && f) f->inputs[0].clear();
    if (ui::Button("nk_set", "Set name", ImVec2(x + clearW + ui::S(8), y), ImVec2(b.x - x - clearW - ui::S(8), bh), ui::Btn::Primary, ICON_CHECK, canSet) && f)
        vrui::Run(*f);
    y += bh + ui::S(12);
    ui::TextFit(dl, ui::T().medium, 12, ImVec2(x + ui::S(12), y + ui::S(2)), w - ui::S(24), ui::White(0.5f),
                "Others in the room may see it after you rejoin");
}

}
