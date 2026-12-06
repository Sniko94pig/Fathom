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
const int kNetConnecting = 3;
const int kNetInGame = 4;
const int kKidMultiplayer = 0;
const int kKidGroups = 4;
const double kCheckGap = 0.25;
const double kJoinWait = 15.0;
const int kTries = 3;
const double kFirstGap = 0.5;
const double kRetryGap = 1.5;
const double kLeaveWait = 20.0;
const double kStartWait = 6.0;
const double kArriveWait = 45.0;

un::Fd computerInst("GorillaNetworking.GorillaComputer", "instance");
un::Fd roomToJoin("GorillaNetworking.GorillaComputer", "roomToJoin");
un::Fd inStump("GorillaNetworking.GorillaComputer", "playerInVirtualStump");
un::Fd limited("GorillaNetworking.GorillaComputer", "limitOnlineScreens");
un::Fd roomFull("GorillaNetworking.GorillaComputer", "roomFull");
un::Fd notAllowed("GorillaNetworking.GorillaComputer", "roomNotAllowed");
un::Fn checkName("GorillaNetworking.GorillaComputer", "CheckAutoBanListForRoomName", {"System.String"});
un::Fn screenState("GorillaNetworking.GorillaComputer", "get_currentState", 0);
un::Fn kidAllowed("KIDManager", "HasPermissionToUseFeature", 1);
un::Fd ctrlInst("GorillaNetworking.PhotonNetworkController", "Instance");
un::Fd ctrlTrigger("GorillaNetworking.PhotonNetworkController", "currentJoinTrigger");
un::Fd ctrlPrivate("GorillaNetworking.PhotonNetworkController", "privateTrigger");
un::Fn boxTriggered("GorillaNetworking.GorillaNetworkJoinTrigger", "OnBoxTriggered", 0);
un::Fn netState("NetworkSystem", "get_netState", 0);
un::Fn netRoom("NetworkSystem", "get_RoomName", 0);
un::Fn netPrivate("NetworkSystem", "get_SessionIsPrivate", 0);
un::Fn netLeave("NetworkSystem", "ReturnToSinglePlayer", 0);

std::mutex lock;
std::string saved, joining, blocked, room;
bool inRoomNow = false;

double joinedAt = 0.0, nextCheck = 0.0;
bool fullAtJoin = false;
std::string why = "Wait until the game is online";

enum class Phase { Off, Wait, Joining };

struct AutoJoin {
    Phase phase = Phase::Off;
    un::Hold trigger;
    std::string left;
    int tries = 0;
    double since = 0.0, idleSince = -1.0, gap = 0.0;
    bool connecting = false, refused = false, stopped = false, drop = false;
} aj;

int Allowed(int feature) {
    bool ok = false;
    mono::Object* r = kidAllowed.Call(nullptr, {&feature}, &ok);
    if (!ok) return -1;
    return mono::Result<uint8_t>(r, 0) ? 1 : 0;
}

int NetState(const World& w) { return w.net ? netState.ValV<int>(w.net, {}, -1) : -1; }

std::string Why(const World& w, mono::Object* comp, bool kid) {
    if (!un::Alive(comp)) return "The room computer is not loaded yet";
    int ns = NetState(w);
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

mono::Object* Live(mono::Object* o) { return un::Alive(o) ? o : nullptr; }

mono::Object* UsedTrigger() {
    mono::Object* ctrl = Live(ctrlInst.Static());
    mono::Object* cur = ctrl ? Live(ctrlTrigger.Ref(ctrl)) : nullptr;
    mono::Object* priv = ctrl ? Live(ctrlPrivate.Ref(ctrl)) : nullptr;
    return cur && cur != priv ? cur : nullptr;
}

bool Refused() {
    mono::Object* comp = Live(computerInst.Static());
    return comp && notAllowed.ok() && notAllowed.Get<uint8_t>(comp) != 0;
}

bool LeaveRoom(const World& w) {
    bool ok = false;
    if (w.net) netLeave.CallV(w.net, {}, &ok);
    return ok;
}

void StopAuto() {
    aj.phase = Phase::Off;
    aj.trigger.reset();
    aj.left.clear();
    aj.tries = 0;
    aj.since = 0.0;
    aj.idleSince = -1.0;
    aj.connecting = aj.refused = aj.stopped = aj.drop = false;
}

void Again(const Ctx& c) {
    aj.phase = Phase::Wait;
    aj.since = c.now;
    aj.idleSince = -1.0;
    aj.gap = kRetryGap;
    aj.connecting = false;
}

void CancelAuto(const Ctx& c, const World& w, bool quiet) {
    if (aj.phase == Phase::Off) return;
    if (aj.phase == Phase::Joining && NetState(w) == kNetConnecting) {
        LeaveRoom(w);
        StopAuto();
    } else if (aj.phase == Phase::Joining) {
        aj.drop = true;
        aj.stopped = true;
    } else {
        StopAuto();
    }
    if (!quiet) c.Note("Auto join stopped");
}

void Fire(const Ctx& c) {
    mono::Object* t = Live(aj.trigger.get());
    if (!t) {
        c.Note("Auto join could not find the join tunnel for this place");
        StopAuto();
        return;
    }
    aj.refused = Refused();
    aj.connecting = false;
    bool ok = false;
    boxTriggered.CallV(t, {}, &ok);
    ++aj.tries;
    aj.phase = Phase::Joining;
    aj.since = c.now;
    if (!ok) {
        c.Note("Auto join could not start a join");
        StopAuto();
        return;
    }
    LOG("auto join: joining a public room, try %d of %d", aj.tries, kTries);
    if (aj.tries == 1) c.Note("Auto join: joining a new public room");
}

void Arrive(const Ctx& c, const World& w) {
    mono::Object* used = UsedTrigger();
    if (Private(w) || !used || used != aj.trigger.get()) {
        StopAuto();
        return;
    }
    if (!aj.refused && Refused()) {
        StopAuto();
        return;
    }
    std::string name = RoomName(w);
    if (name.empty()) return;
    bool old = name == aj.left;
    if (!aj.drop && !old) {
        if (!aj.stopped) c.Note("Auto join: you're in a new public room");
        StopAuto();
        return;
    }
    if (!LeaveRoom(w)) {
        c.Note("Could not leave the room");
        StopAuto();
        return;
    }
    if (aj.drop || aj.stopped) {
        if (old && !aj.drop) c.Note("That was the room you left, so Auto join left it");
        StopAuto();
        return;
    }
    if (aj.tries >= kTries) {
        c.Note("Auto join stopped: the game kept picking the room you left");
        StopAuto();
        return;
    }
    c.Note("That was the room you left, Auto join tries again");
    Again(c);
}

void Ended(const Ctx& c) {
    bool quiet = aj.drop || aj.stopped;
    if (!aj.refused && Refused()) {
        if (!quiet) c.Note("Auto join: the game did not allow a room here");
        StopAuto();
        return;
    }
    if (!aj.connecting) {
        if (!quiet) c.Note("Auto join: the game did not start a join here");
        StopAuto();
        return;
    }
    if (quiet) {
        StopAuto();
        return;
    }
    if (aj.tries >= kTries) {
        c.Note("Auto join could not get a new room, walk through the join tunnel");
        StopAuto();
        return;
    }
    Again(c);
}

void AutoTick(const Ctx& c, const World& w) {
    if (aj.phase == Phase::Off || !w.ready) return;
    bool want = c.on("auto_join");
    int ns = NetState(w);
    bool late = c.now < aj.since;
    if (aj.phase == Phase::Wait) {
        late = late || c.now - aj.since > kLeaveWait;
        if (!want) {
            StopAuto();
            return;
        }
        if (w.inRoom) {
            if (late || RoomName(w) != aj.left) StopAuto();
            return;
        }
        if (ns != kNetIdle) {
            aj.idleSince = -1.0;
            if (late) {
                c.Note("Auto join stopped: the game did not finish leaving");
                StopAuto();
            }
            return;
        }
        if (aj.idleSince < 0.0 || c.now < aj.idleSince) aj.idleSince = c.now;
        if (c.now - aj.idleSince >= aj.gap) Fire(c);
        return;
    }
    late = late || c.now - aj.since > kArriveWait;
    if (!want) aj.stopped = true;
    if (ns == kNetConnecting) aj.connecting = true;
    if (w.inRoom) {
        if (late) StopAuto();
        else Arrive(c, w);
        return;
    }
    bool over = ns == kNetIdle && (aj.connecting || c.now - aj.since > kStartWait);
    if (late) StopAuto();
    else if (over) Ended(c);
}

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

}

bool Resolve() { return true; }

bool Supported(const std::string& id) {
    if (id == "join_room")
        return computerInst.ok() && roomToJoin.ok() && checkName.ok() && screenState.ok() && kidAllowed.ok() && netState.ok() && netRoom.ok();
    if (id == "auto_join")
        return ctrlInst.ok() && ctrlTrigger.ok() && ctrlPrivate.ok() && boxTriggered.ok() && netState.ok() && netRoom.ok() && netPrivate.ok() &&
               netLeave.ok();
    return false;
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
        {
            std::lock_guard<std::mutex> g(lock);
            blocked = why;
            inRoomNow = w.inRoom;
            room = name;
            if (!joining.empty()) {
                bool ended = false;
                if (w.inRoom && name == joining) {
                    ended = true;
                } else if (wanted.empty() && un::Alive(comp)) {
                    note = "Room code " + joining + " was not accepted";
                    ended = true;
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
        if (!note.empty()) c.Note(note);
    }
    AutoTick(c, w);
}

void Release(const Ctx&) {
    StopAuto();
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
    CancelAuto(c, *c.w, true);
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

void Leaving(const Ctx& c, bool panic) {
    if (!c.w) return;
    const World& w = *c.w;
    if (panic || !w.inRoom) {
        CancelAuto(c, w, panic);
        return;
    }
    StopAuto();
    if (!c.on("auto_join")) return;
    std::string name = RoomName(w);
    if (name.empty()) return;
    mono::Object* used = UsedTrigger();
    if (Private(w) || !used) {
        c.Note("Auto join only follows public rooms you walked into");
        return;
    }
    aj.phase = Phase::Wait;
    aj.trigger.set(used);
    aj.left = name;
    aj.since = c.now;
    aj.idleSince = -1.0;
    aj.gap = kFirstGap;
}

void LeaveFailed() { StopAuto(); }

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
    }
    roompage::Draw(a, b, v);
}

}
