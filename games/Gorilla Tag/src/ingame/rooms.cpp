#include "ingame/groups.h"
#include "ingame/gt.h"
#include "ingame/roompage.h"
#include <mutex>

namespace gtroom {

namespace {

using gt::Ctx;
using gt::World;

const int kComputerLoading = 14;
const int kNetIdle = 2;
const int kNetInGame = 4;
const int kKidMultiplayer = 0;
const int kKidGroups = 4;
const double kCheckGap = 0.25;
const double kSettle = 4.0;
const double kRetry = 20.0;
const int kTries = 3;
const double kJoinWait = 15.0;
const double kWindow = 120.0;

un::Fd computerInst("GorillaNetworking.GorillaComputer", "instance");
un::Fd roomToJoin("GorillaNetworking.GorillaComputer", "roomToJoin");
un::Fd inStump("GorillaNetworking.GorillaComputer", "playerInVirtualStump");
un::Fd limited("GorillaNetworking.GorillaComputer", "limitOnlineScreens");
un::Fd roomFull("GorillaNetworking.GorillaComputer", "roomFull");
un::Fn checkName("GorillaNetworking.GorillaComputer", "CheckAutoBanListForRoomName", {"System.String"});
un::Fn screenState("GorillaNetworking.GorillaComputer", "get_currentState", 0);
un::Fn kidAllowed("KIDManager", "HasPermissionToUseFeature", 1);
un::Fn netState("NetworkSystem", "get_netState", 0);
un::Fn netRoom("NetworkSystem", "get_RoomName", 0);
un::Fn netPrivate("NetworkSystem", "get_SessionIsPrivate", 0);

std::mutex lock;
std::string saved, joining, blocked, room;
bool inRoomNow = false;

double joinedAt = 0.0, nextCheck = 0.0, readySince = -1.0, lastTry = -1000.0, windowStart = -1.0;
bool fullAtJoin = false;
bool autoDone = false, autoPending = false;
int tries = 0;
std::string autoFrom;
std::string why = "Wait until the game is online";

int Allowed(int feature) {
    bool ok = false;
    mono::Object* r = kidAllowed.Call(nullptr, {&feature}, &ok);
    if (!ok) return -1;
    return mono::Result<uint8_t>(r, 0) ? 1 : 0;
}

std::string Why(const World& w, mono::Object* comp, bool kid) {
    if (!un::Alive(comp)) return "The room computer is not loaded yet";
    int ns = w.net ? netState.Val<int>(w.net, {}, -1) : -1;
    if (ns != kNetIdle && ns != kNetInGame) return "Wait until the game is online";
    if (inStump.ok() && inStump.Get<uint8_t>(comp)) return "Leave the Virtual Stump to join by code";
    if (limited.ok() && limited.Get<uint8_t>(comp)) return "Room codes are off in ranked right now";
    if (kid) {
        int a = Allowed(kKidMultiplayer), b = Allowed(kKidGroups);
        if (a < 0 || b < 0) return "Wait until the game is online";
        if (!a || !b) return "Your account settings don't allow joining by code";
    }
    if (screenState.Val<int>(comp, {}, 0) == kComputerLoading) return "The room computer is busy, try again in a moment";
    return {};
}

bool Full(mono::Object* comp) { return un::Alive(comp) && roomFull.ok() && roomFull.Get<uint8_t>(comp) != 0; }

std::string Wanted(mono::Object* comp) {
    mono::Object* s = un::Alive(comp) ? roomToJoin.Ref(comp) : nullptr;
    return s ? mono::Str(s) : std::string();
}

std::string RoomName(const World& w) {
    if (!w.inRoom || !w.net) return {};
    bool ok = false;
    mono::Object* s = netRoom.CallV(w.net, {}, &ok);
    return ok && s ? mono::Str(s) : std::string();
}

bool Private(const World& w) { return w.inRoom && w.net && netPrivate.ValV<uint8_t>(w.net, {}, 1) != 0; }

bool Join(const Ctx& c, const World& w, const std::string& code, bool quiet) {
    mono::Object* comp = computerInst.Static();
    std::string no = Why(w, comp, true);
    if (!no.empty()) {
        if (!quiet) c.Note(no);
        return false;
    }
    if (w.inRoom && RoomName(w) == code) {
        if (!quiet) c.Note("You are already in room " + code);
        return false;
    }
    mono::Object* s = un::Str(code.c_str());
    if (!s) return false;
    fullAtJoin = Full(comp);
    roomToJoin.SetRef(comp, s);
    bool ok = false;
    checkName.Call(comp, {un::Str(code.c_str())}, &ok);
    if (!ok) {
        c.Note("Could not join room " + code);
        return false;
    }
    LOG("joining a room by its code");
    std::lock_guard<std::mutex> g(lock);
    joining = code;
    joinedAt = c.now;
    return true;
}

void AutoJoin(const Ctx& c, const World& w) {
    if (autoDone || !w.ready) return;
    if (windowStart < 0.0 || c.now < windowStart) windowStart = c.now;
    if (tries == 0 && c.now - windowStart > kWindow) {
        autoDone = true;
        return;
    }
    if (!why.empty() || autoPending) {
        readySince = -1.0;
        return;
    }
    if (readySince < 0.0 || c.now < readySince) readySince = c.now;
    if (c.now - readySince < kSettle) return;
    if (c.now >= lastTry && c.now - lastTry < kRetry) return;
    std::string code;
    {
        std::lock_guard<std::mutex> g(lock);
        if (!joining.empty()) return;
        code = saved;
    }
    std::string here = RoomName(w);
    bool stop = !c.on("auto_join") || !roompage::Valid(code) || tries >= kTries || (w.inRoom && here == code);
    if (tries == 0)
        stop = stop || Private(w);
    else
        stop = stop || (w.inRoom && here != autoFrom);
    if (stop) {
        autoDone = true;
        return;
    }
    if (tries == 0) autoFrom = here;
    lastTry = c.now;
    ++tries;
    if (!Join(c, w, code, true)) return;
    autoPending = true;
    c.Note("Auto join: joining room " + code);
}

}

bool Resolve() { return true; }

bool Supported(const std::string& id) {
    if (id != "join_room" && id != "auto_join") return false;
    return computerInst.ok() && roomToJoin.ok() && checkName.ok() && screenState.ok() && kidAllowed.ok() && netState.ok() && netRoom.ok();
}

void Tick(const Ctx& c) {
    if (!c.w || c.stopping) return;
    const World& w = *c.w;
    if (c.now >= nextCheck || c.now < nextCheck - 5.0) {
        nextCheck = c.now + kCheckGap;
        mono::Object* comp = computerInst.Static();
        why = w.ready ? Why(w, comp, false) : std::string("Wait until the game has loaded");
        std::string name = RoomName(w);
        std::string wanted = Wanted(comp);
        bool full = Full(comp);
        std::string note;
        bool ended = false, refused = false;
        {
            std::lock_guard<std::mutex> g(lock);
            blocked = why;
            inRoomNow = w.inRoom;
            room = name;
            if (!joining.empty()) {
                if (w.inRoom && name == joining) {
                    ended = true;
                } else if (wanted.empty() && un::Alive(comp)) {
                    note = "Room code " + joining + " was not accepted";
                    ended = refused = true;
                } else if (full && !fullAtJoin) {
                    note = "Room " + joining + " is full";
                    ended = true;
                } else if (c.now - joinedAt > kJoinWait || c.now < joinedAt) {
                    note = "Could not join room " + joining;
                    ended = true;
                }
                if (ended) joining.clear();
            }
        }
        if (ended && autoPending) {
            autoPending = false;
            if (refused) autoDone = true;
        }
        if (!note.empty()) c.Note(note);
    }
    AutoJoin(c, w);
}

void Release(const Ctx&) {
    std::lock_guard<std::mutex> g(lock);
    joining.clear();
    blocked.clear();
    room.clear();
    inRoomNow = false;
}

void Action(const std::string& id, const std::vector<std::string>& in, const Ctx& c) {
    if (id != "join_room" || !c.w) return;
    std::string code = roompage::Clean(in.empty() ? std::string() : in[0]);
    if (!roompage::Valid(code)) return;
    autoDone = true;
    autoPending = false;
    bool told = false;
    {
        std::lock_guard<std::mutex> g(lock);
        saved = code;
        told = !blocked.empty() || (inRoomNow && room == code);
    }
    Join(c, *c.w, code, told);
}

std::string Result(const std::string& id, const std::vector<std::string>& in) {
    if (id != "join_room") return {};
    std::string code = roompage::Clean(in.empty() ? std::string() : in[0]);
    if (code.empty()) return "Type a room code first";
    if (code.size() > roompage::kMaxCode) return "Room codes are at most 10 letters and numbers";
    if (!roompage::Valid(code)) return "Room codes only use letters and numbers";
    std::lock_guard<std::mutex> g(lock);
    if (!blocked.empty()) return blocked;
    if (inRoomNow && room == code) return "You are already in room " + code;
    return "Joining room " + code;
}

void SetCode(const std::string& code) {
    std::string c = roompage::Clean(code);
    if (!roompage::Valid(c)) return;
    std::lock_guard<std::mutex> g(lock);
    saved = c;
}

std::string Code() {
    std::lock_guard<std::mutex> g(lock);
    return saved;
}

void RoomPage(ImVec2 a, ImVec2 b) {
    roompage::View v;
    {
        std::lock_guard<std::mutex> g(lock);
        v.inRoom = inRoomNow;
        v.room = room;
        v.joining = joining;
        v.blocked = blocked;
        v.saved = saved;
    }
    roompage::Draw(a, b, v);
}

}
