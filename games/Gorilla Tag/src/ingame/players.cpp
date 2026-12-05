#include "ingame/audio.h"
#include "ingame/groups.h"
#include "ingame/gt.h"
#include "ingame/picker.h"
#include "ingame/worker.h"
#include "ui/icons.h"
#include "ui/ui.h"
#include "vr/icons.h"
#include "vr/panel_ui.h"
#include <windows.h>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cwctype>
#include <mutex>

namespace gtplay {

namespace {

using gt::Ctx;
using gt::World;
using namespace ui;

const char* const kIds[] = {"player_list", "invisibility", "sound_board", "sound_stop", "sound_import", "sound_volume", "leave_server"};
const char* const kWarning = "Warning: can get you banned in public lobbies";
const char* const kClipName = "Fathom Sound";
const double kRestartGap = 0.75;

enum VoiceState { VoiceOk, VoiceNoRoom, VoiceOff, VoiceMuted, VoiceMissing };

struct Entry {
    std::string name, user;
    bool tagged = false, muted = false, talking = false, master = false, local = false;
    un::Color color;
};

struct SoundFile {
    std::wstring path;
    std::string name;
};

struct Decoded {
    bool ready = false;
    std::vector<float> samples;
    std::string err, name;
    int rate = 48000;
};

struct Playback {
    bool active = false;
    un::Hold recorder, clip, clipWas, data;
    int sourceWas = 0;
    bool loopWas = false;
    double started = 0.0, length = 0.0, volSince = 0.0;
    float volume = -1.0f, volWant = -1.0f;
    std::vector<float> samples;
    std::string name;
};

un::Fn netRecorder("NetworkSystem", "get_LocalRecorder", 0);
un::Fn leaveRoom("NetworkSystem", "ReturnToSinglePlayer", 0);
un::Fn recSetSource("Photon.Voice.Unity.Recorder", "set_SourceType", 1);
un::Fn recGetSource("Photon.Voice.Unity.Recorder", "get_SourceType", 0);
un::Fn recSetClip("Photon.Voice.Unity.Recorder", "set_AudioClip", 1);
un::Fn recGetClip("Photon.Voice.Unity.Recorder", "get_AudioClip", 0);
un::Fn recSetLoop("Photon.Voice.Unity.Recorder", "set_LoopAudioClip", 1);
un::Fn recGetLoop("Photon.Voice.Unity.Recorder", "get_LoopAudioClip", 0);
un::Fn recRestart("Photon.Voice.Unity.Recorder", "RestartRecording", 1);
un::Fn recRate("Photon.Voice.Unity.Recorder", "get_SamplingRate", 0);
un::Fn recRecording("Photon.Voice.Unity.Recorder", "get_IsRecording", 0);
un::Fn recTransmit("Photon.Voice.Unity.Recorder", "get_TransmitEnabled", 0);
un::Fd computerInst("GorillaNetworking.GorillaComputer", "instance");
un::Fd computerVoice("GorillaNetworking.GorillaComputer", "voiceChatOn");
un::Fd computerPtt("GorillaNetworking.GorillaComputer", "pttType");
un::Fd moderationMuted("GorillaTagger", "moderationMutedTime");
un::Fn clipCreate("UnityEngine.AudioClip", "Create", {"System.String", "System.Int32", "System.Int32", "System.Int32", "System.Boolean"});
un::Fn clipSetData("UnityEngine.AudioClip", "SetData", {"System.Single[]", "System.Int32"});
un::Fn setFlags("UnityEngine.Object", "set_hideFlags", 1);

std::mutex listLock;
std::vector<Entry> entries;
bool listInRoom = false, listTagGame = false;
std::string listMode;

std::mutex soundLock;
std::vector<SoundFile> sounds;
std::string playingName;
std::atomic<int> voice{VoiceNoRoom};
std::atomic<bool> inRoom{false};
std::atomic<bool> playingNow{false};

std::atomic<bool> decoding{false};
std::mutex decodeLock;
Decoded decoded;
bool discard = false;

std::mutex pickLock;
bool picked = false;
std::string pickNote;

Playback play;
float scanIn = 0.0f;
bool folderMade = false;
FILETIME folderTime{};
double lastRestart = -10.0;

struct PendingStop {
    bool active = false;
    un::Hold recorder, clip;
};

PendingStop pending;
int soundPage = 0;

std::wstring SoundFolder() { return gt::Folder() + L"\\sounds"; }

double Now() { return (double)GetTickCount64() / 1000.0; }

bool FolderChanged() {
    WIN32_FILE_ATTRIBUTE_DATA a{};
    if (!GetFileAttributesExW(SoundFolder().c_str(), GetFileExInfoStandard, &a)) return true;
    bool changed = CompareFileTime(&a.ftLastWriteTime, &folderTime) != 0;
    folderTime = a.ftLastWriteTime;
    return changed;
}

std::string Utf8(const std::wstring& w) {
    if (w.empty()) return {};
    int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), nullptr, 0, nullptr, nullptr);
    std::string s(n > 0 ? n : 0, '\0');
    if (n > 0) WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), s.data(), n, nullptr, nullptr);
    return s;
}

std::string LowerAscii(std::string s) {
    for (char& ch : s)
        if (ch >= 'A' && ch <= 'Z') ch = (char)(ch - 'A' + 'a');
    return s;
}

bool AudioExt(const std::wstring& name) {
    size_t dot = name.find_last_of(L'.');
    if (dot == std::wstring::npos) return false;
    std::wstring ext = name.substr(dot + 1);
    for (wchar_t& ch : ext) ch = (wchar_t)std::towlower(ch);
    return ext == L"mp3" || ext == L"wav" || ext == L"ogg";
}

void ScanSounds() {
    std::wstring dir = SoundFolder();
    if (!folderMade && !gt::Folder().empty()) {
        CreateDirectoryW(dir.c_str(), nullptr);
        folderMade = true;
    }
    std::vector<SoundFile> found;
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW((dir + L"\\*").c_str(), &fd);
    if (h != INVALID_HANDLE_VALUE) {
        do {
            if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
            std::wstring name = fd.cFileName;
            if (!AudioExt(name)) continue;
            SoundFile f;
            f.path = dir + L"\\" + name;
            f.name = Utf8(name.substr(0, name.find_last_of(L'.')));
            found.push_back(std::move(f));
        } while (FindNextFileW(h, &fd) && found.size() < 200);
        FindClose(h);
    }
    std::sort(found.begin(), found.end(), [](const SoundFile& a, const SoundFile& b) { return LowerAscii(a.name) < LowerAscii(b.name); });
    std::lock_guard<std::mutex> g(soundLock);
    sounds = std::move(found);
}

int Match(const std::vector<SoundFile>& list, const std::string& text) {
    std::string t = text;
    while (!t.empty() && t.back() == ' ') t.pop_back();
    while (!t.empty() && t.front() == ' ') t.erase(t.begin());
    if (t.empty()) return -2;
    bool digits = std::all_of(t.begin(), t.end(), [](char ch) { return ch >= '0' && ch <= '9'; });
    if (digits && t.size() < 5) {
        int n = std::stoi(t);
        return n >= 1 && n <= (int)list.size() ? n - 1 : -1;
    }
    std::string low = LowerAscii(t);
    for (size_t i = 0; i < list.size(); ++i)
        if (LowerAscii(list[i].name) == low) return (int)i;
    for (size_t i = 0; i < list.size(); ++i)
        if (LowerAscii(list[i].name).find(low) != std::string::npos) return (int)i;
    return -1;
}

const char* VoiceText(int v) {
    switch (v) {
        case VoiceNoRoom: return "Join a room first";
        case VoiceOff: return "Voice chat is off for your account";
        case VoiceMuted: return "You are muted in voice chat";
        case VoiceMissing: return "Voice chat is not ready yet";
        default: return "";
    }
}

int VoiceNow(const World& w, mono::Object** recOut) {
    if (recOut) *recOut = nullptr;
    if (!w.inRoom || !w.net) return VoiceNoRoom;
    mono::Object* rec = netRecorder.Call(w.net);
    if (!un::Alive(rec)) return VoiceMissing;
    mono::Object* comp = computerInst.Static();
    if (!un::Alive(comp)) return VoiceMissing;
    std::string v = mono::Str(computerVoice.Ref(comp));
    if (v.empty()) return VoiceMissing;
    if (v != "TRUE") return VoiceOff;
    if (moderationMuted.StaticVal<float>(0.0f) > 0.0f) return VoiceMuted;
    if (recRecording.ok() && !recRecording.Bool(rec)) return VoiceMissing;
    if (recOut) *recOut = rec;
    return VoiceOk;
}

mono::Object* NewSamples(size_t n) {
    mono::Class* fc = un::Cls("System.Single");
    return fc && n ? mono::NewArray(fc, n) : nullptr;
}

bool WriteClip(mono::Object* clip, mono::Object* arr, const std::vector<float>& s, float vol) {
    float* d = arr && mono::Length(arr) >= s.size() ? (float*)mono::Data(arr, 4) : nullptr;
    if (!d || !un::Alive(clip)) return false;
    for (size_t i = 0; i < s.size(); ++i) d[i] = s[i] * vol;
    int off = 0;
    bool ok = false;
    mono::Object* r = clipSetData.Call(clip, {arr, &off}, &ok);
    return ok && mono::Result<uint8_t>(r, 1) != 0;
}

void Restart(mono::Object* rec) {
    if (recRecording.ok() && !recRecording.Bool(rec)) return;
    uint8_t force = 1;
    recRestart.Call(rec, {&force});
    lastRestart = Now();
}

void FinishStop() {
    if (!pending.active) return;
    mono::Object* rec = pending.recorder.get();
    if (un::Alive(rec)) Restart(rec);
    un::Destroy(pending.clip.get());
    pending = PendingStop{};
}

void StopPlayback(bool now = false) {
    if (play.active) {
        mono::Object* rec = play.recorder.get();
        mono::Object* clip = play.clip.get();
        bool ours = un::Alive(rec) && clip && recGetClip.Call(rec) == clip;
        if (ours) {
            int src = play.sourceWas;
            recSetSource.Call(rec, {&src});
            recSetClip.Call(rec, {play.clipWas.get()});
            uint8_t loop = play.loopWas ? 1 : 0;
            recSetLoop.Call(rec, {&loop});
        }
        if (ours && !now && Now() - lastRestart < kRestartGap) {
            FinishStop();
            pending.recorder.set(rec);
            pending.clip.set(clip);
            pending.active = true;
        } else {
            if (ours) Restart(rec);
            un::Destroy(clip);
        }
    }
    play = Playback{};
    playingNow = false;
    std::lock_guard<std::mutex> g(soundLock);
    playingName.clear();
}

void TalkHint(mono::Object* rec) {
    if (!recTransmit.ok() || recTransmit.Bool(rec, {}, true)) return;
    mono::Object* comp = computerInst.Static();
    std::string ptt = un::Alive(comp) ? mono::Str(computerPtt.Ref(comp)) : std::string();
    if (ptt == "PUSH TO TALK") gt::Note("Hold push to talk so others hear it");
    else if (ptt == "PUSH TO MUTE") gt::Note("Let go of push to mute so others hear it");
}

float Volume(const Ctx& c) { return std::clamp(c.value("sound_volume", 80.0f), 0.0f, 100.0f) / 100.0f; }

void StartPlayback(const Ctx& c, const World& w, Decoded& d) {
    FinishStop();
    mono::Object* rec = nullptr;
    int v = VoiceNow(w, &rec);
    voice = v;
    if (v != VoiceOk) {
        gt::Note(VoiceText(v));
        return;
    }
    if (play.active && play.recorder.get() != rec) StopPlayback();
    if (d.samples.empty()) return;
    int n = (int)d.samples.size(), ch = 1, rate = d.rate;
    uint8_t stream = 0;
    bool ok = false;
    mono::Object* clip = clipCreate.Call(nullptr, {un::Str(kClipName), &n, &ch, &rate, &stream}, &ok);
    if (!ok || !un::Alive(clip)) {
        gt::Note("The sound could not be played");
        return;
    }
    int flags = 52;
    setFlags.Call(clip, {&flags});
    float vol = Volume(c);
    mono::Object* arr = NewSamples(d.samples.size());
    if (!WriteClip(clip, arr, d.samples, vol)) {
        un::Destroy(clip);
        gt::Note("The sound could not be played");
        return;
    }
    if (!play.active) {
        int src = recGetSource.Val<int>(rec, {}, 0);
        mono::Object* was = recGetClip.Call(rec);
        if (src == 1 && (!un::Alive(was) || un::Name(was) == kClipName)) {
            src = 0;
            was = nullptr;
        }
        play.sourceWas = src;
        play.clipWas.set(un::Alive(was) ? was : nullptr);
        play.loopWas = recGetLoop.Bool(rec);
    }
    mono::Object* old = play.active ? play.clip.get() : nullptr;
    int src = 1;
    recSetSource.Call(rec, {&src});
    recSetClip.Call(rec, {clip});
    uint8_t loop = 0;
    recSetLoop.Call(rec, {&loop});
    Restart(rec);
    if (old && old != clip) un::Destroy(old);
    play.recorder.set(rec);
    play.clip.set(clip);
    play.data.set(arr);
    play.active = true;
    play.started = c.now;
    play.length = (double)n / rate;
    play.volume = vol;
    play.volWant = vol;
    play.volSince = c.now;
    play.samples = std::move(d.samples);
    play.name = d.name;
    playingNow = true;
    {
        std::lock_guard<std::mutex> g(soundLock);
        playingName = d.name;
    }
    TalkHint(rec);
}

void Request(const Ctx& c, const World& w, const std::string& text) {
    std::vector<SoundFile> list;
    {
        std::lock_guard<std::mutex> g(soundLock);
        list = sounds;
    }
    int i = Match(list, text);
    if (i < 0) return;
    int v = VoiceNow(w, nullptr);
    voice = v;
    if (v != VoiceOk) return;
    if (decoding) {
        gt::Note("Still loading the last sound");
        return;
    }
    mono::Object* rec = nullptr;
    VoiceNow(w, &rec);
    int rate = rec ? recRate.Val<int>(rec, {}, 48000) : 48000;
    if (rate != 8000 && rate != 12000 && rate != 16000 && rate != 24000 && rate != 48000) rate = 48000;
    (void)c;
    discard = false;
    decoding = true;
    std::wstring path = list[i].path;
    std::string name = list[i].name;
    bool started = gtwork::Run([path, name, rate] {
        struct Done {
            ~Done() { decoding = false; }
        } done;
        Decoded d;
        std::string err;
        bool ok = gtaudio::Decode(path, rate, d.samples, err);
        d.err = ok ? std::string() : (err.empty() ? std::string("That file could not be read") : err);
        d.name = name;
        d.rate = rate;
        d.ready = true;
        std::lock_guard<std::mutex> g(decodeLock);
        decoded = std::move(d);
    });
    if (!started) {
        decoding = false;
        gt::Note("Could not load that sound");
    }
}

void SoundTick(const Ctx& c, const World& w) {
    scanIn -= c.dt;
    if (scanIn <= 0.0f) {
        scanIn = 2.0f;
        if (FolderChanged()) ScanSounds();
        voice = VoiceNow(w, nullptr);
    }
    {
        bool got = false;
        std::string note;
        {
            std::lock_guard<std::mutex> g(pickLock);
            if (picked) {
                got = true;
                note = pickNote;
                picked = false;
            }
        }
        if (got) {
            if (!note.empty()) gt::Note(note);
            ScanSounds();
        }
    }
    Decoded d;
    if (Now() - lastRestart >= kRestartGap) {
        std::lock_guard<std::mutex> g(decodeLock);
        if (decoded.ready) {
            d = std::move(decoded);
            decoded = Decoded{};
        }
    }
    if (d.ready) {
        if (discard) discard = false;
        else if (!d.err.empty()) gt::Note(d.err);
        else StartPlayback(c, w, d);
    }
    if (!play.active) return;
    mono::Object* rec = play.recorder.get();
    if (!un::Alive(rec)) play.recorder.reset();
    if (!w.inRoom || !un::Alive(rec) || recGetClip.Call(rec) != play.clip.get()) {
        StopPlayback();
        return;
    }
    if (c.now - play.started > play.length + 0.3) {
        StopPlayback();
        return;
    }
    float vol = Volume(c);
    if (std::fabs(vol - play.volume) <= 0.02f) {
        play.volWant = play.volume;
        return;
    }
    if (std::fabs(vol - play.volWant) > 0.001f) {
        play.volWant = vol;
        play.volSince = c.now;
    } else if (c.now - play.volSince >= 0.5) {
        WriteClip(play.clip.get(), play.data.get(), play.samples, vol);
        play.volume = vol;
    }
}

void PublishList(const World& w) {
    std::vector<Entry> out;
    for (const gt::Rig& r : w.rigs) {
        if (!r.local && !r.owner) continue;
        Entry e;
        e.name = r.name;
        e.user = r.userId;
        e.tagged = r.tagged;
        e.muted = r.muted;
        e.talking = r.talking;
        e.master = r.master;
        e.local = r.local;
        e.color = r.color;
        out.push_back(std::move(e));
    }
    std::stable_sort(out.begin(), out.end(), [](const Entry& a, const Entry& b) { return a.local && !b.local; });
    std::lock_guard<std::mutex> g(listLock);
    entries = w.inRoom ? std::move(out) : std::vector<Entry>();
    listInRoom = w.inRoom;
    listTagGame = w.tagGame;
    listMode = w.mode;
}

ImU32 Col(const un::Color& c, float a = 1.0f) {
    auto f = [](float v) { return (int)(std::clamp(v * 0.7f + 0.3f, 0.0f, 1.0f) * 255); };
    return IM_COL32(f(c.r), f(c.g), f(c.b), (int)(255 * a));
}

float Tag(ImDrawList* dl, float right, float cy, const char* icon, const char* text, ImU32 fg, ImU32 bg) {
    ImVec2 ts = Measure(T().medium, 11.5f, text);
    float iw = icon ? S(17) : 0.0f;
    float wdt = ts.x + S(16) + iw, h = S(22);
    ImVec2 a(right - wdt, cy - h * 0.5f);
    dl->AddRectFilled(a, ImVec2(right, cy + h * 0.5f), bg, h * 0.5f);
    float x = a.x + S(8);
    if (icon) {
        Icon(dl, ImVec2(x + S(6), cy), S(12), fg, icon);
        x += iw;
    }
    Text(dl, T().medium, 11.5f, ImVec2(x, cy - ts.y * 0.5f), fg, text);
    return wdt + S(6);
}

}

bool Resolve() { return true; }

bool Supported(const std::string& id) {
    if (id == "player_list" || id == "invisibility") return true;
    if (id == "leave_server") return leaveRoom.ok();
    if (id == "sound_board" || id == "sound_stop" || id == "sound_import" || id == "sound_volume")
        return netRecorder.ok() && recSetSource.ok() && recSetClip.ok() && recRestart.ok() && clipCreate.ok() && clipSetData.ok();
    return false;
}

void Tick(const Ctx& c) {
    if (!c.w) return;
    const World& w = *c.w;
    inRoom = w.inRoom;
    if (c.stopping) return;
    if (pending.active && Now() - lastRestart >= kRestartGap) FinishStop();
    if (!w.ready) {
        if (play.active) StopPlayback();
        return;
    }
    PublishList(w);
    SoundTick(c, w);
}

void Release(const Ctx&) {
    discard = decoding.load();
    {
        std::lock_guard<std::mutex> g(decodeLock);
        decoded = Decoded{};
    }
    StopPlayback(true);
    FinishStop();
    std::lock_guard<std::mutex> g(listLock);
    entries.clear();
    listInRoom = false;
}

void Action(const std::string& id, const std::vector<std::string>& in, const Ctx& c) {
    if (!c.w) return;
    const World& w = *c.w;
    if (id == "sound_board") {
        Request(c, w, in.empty() ? std::string() : in[0]);
    } else if (id == "sound_stop") {
        discard = decoding.load();
        {
            std::lock_guard<std::mutex> g(decodeLock);
            decoded = Decoded{};
        }
        StopPlayback();
    } else if (id == "sound_import") {
        if (gtpicker::Busy()) return;
        if (!folderMade) ScanSounds();
        gtpicker::Start(SoundFolder(), [](std::vector<std::wstring> copied, std::string note) {
            (void)copied;
            std::lock_guard<std::mutex> g(pickLock);
            picked = true;
            pickNote = std::move(note);
        });
    } else if (id == "leave_server") {
        if (!w.inRoom || !w.net) return;
        StopPlayback();
        bool ok = false;
        leaveRoom.CallV(w.net, {}, &ok);
        if (!ok) gt::Note("Could not leave the room");
    }
}

std::string Result(const std::string& id, const std::vector<std::string>& in) {
    if (id == "player_list") {
        std::lock_guard<std::mutex> g(listLock);
        if (!listInRoom) return "You are not in a room";
        std::string out = std::to_string(entries.size()) + (entries.size() == 1 ? " player: " : " players: ");
        for (size_t i = 0; i < entries.size(); ++i) {
            const Entry& e = entries[i];
            if (i) out += ", ";
            out += e.local ? std::string("you") : (e.name.empty() ? std::string("Gorilla") : e.name);
            std::string tags;
            if (listTagGame && e.tagged) tags += "tagged";
            if (e.muted) tags += tags.empty() ? "muted" : ", muted";
            if (!tags.empty()) out += " (" + tags + ")";
        }
        return out;
    }
    if (id == "sound_board") {
        std::lock_guard<std::mutex> g(soundLock);
        if (sounds.empty()) return "No sounds yet. Press Import to add some";
        int i = Match(sounds, in.empty() ? std::string() : in[0]);
        if (i == -2) return "Type a sound number or name";
        if (i < 0) return "No sound matches that";
        int v = voice.load();
        if (v != VoiceOk) return VoiceText(v);
        return "Playing " + sounds[i].name;
    }
    if (id == "sound_stop") return playingNow.load() || decoding.load() ? "Stopped" : "Nothing is playing";
    if (id == "sound_import") return gtpicker::Busy() ? "The file picker is already open" : "Opening the file picker on your PC";
    if (id == "leave_server") return inRoom.load() ? "Leaving the room" : "You are not in a room";
    return {};
}

bool Busy() { return gtpicker::Busy() || decoding.load(); }

void PlayerPage(ImVec2 a, ImVec2 b) {
    std::vector<Entry> list;
    bool room = false, tagGame = false;
    std::string mode;
    {
        std::lock_guard<std::mutex> g(listLock);
        list = entries;
        room = listInRoom;
        tagGame = listTagGame;
        mode = listMode;
    }
    bool gm = gtesp::GamemodeColors();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    float x = a.x, y = a.y, w = b.x - a.x;
    y += vrui::Banner(ImVec2(x, y), w, kWarning) + S(10);
    if (!room) {
        vrui::Empty(ImVec2(x, y), b, ICON_USERS, "Join a room to see the players");
        return;
    }
    std::string head = std::to_string(list.size()) + (list.size() == 1 ? " player" : " players") + "  \xC2\xB7  " + mode;
    Text(dl, T().semibold, 14, ImVec2(x + S(4), y), White(0.9f), head.c_str());
    y += S(26);
    float rowH = list.size() > 8 ? S(32) : S(36);
    for (size_t i = 0; i < list.size() && y + rowH <= b.y + S(2); ++i) {
        const Entry& e = list[i];
        ImVec2 ra(x, y), rb(x + w, y + rowH - S(4));
        dl->AddRectFilled(ra, rb, e.local ? Accent(0.10f) : White(0.04f), S(8));
        float cy = (ra.y + rb.y) * 0.5f;
        ImU32 dot = gm ? (tagGame && e.tagged ? IM_COL32(240, 69, 77, 255) : IM_COL32(77, 219, 115, 255)) : Col(e.color);
        dl->AddCircleFilled(ImVec2(ra.x + S(16), cy), S(6), dot);
        float right = rb.x - S(8);
        if (e.master) right -= Tag(dl, right, cy, VRI_CROWN, "Master", Accent(), Accent(0.14f));
        if (e.talking) right -= Tag(dl, right, cy, VRI_MIC, "Talking", IM_COL32(77, 219, 115, 255), IM_COL32(77, 219, 115, 36));
        if (e.muted) right -= Tag(dl, right, cy, VRI_MIC_OFF, "Muted", White(0.85f), White(0.08f));
        if (tagGame) {
            ImU32 fg = gm ? (e.tagged ? IM_COL32(240, 69, 77, 255) : IM_COL32(77, 219, 115, 255)) : White(0.85f);
            ImU32 bg = gm ? (e.tagged ? IM_COL32(240, 69, 77, 40) : IM_COL32(77, 219, 115, 32)) : White(0.08f);
            right -= Tag(dl, right, cy, e.tagged ? VRI_TAG : nullptr, e.tagged ? "Tagged" : "Not tagged", fg, bg);
        }
        float nx = ra.x + S(30);
        float nameW = std::max(S(60), (right - nx) * 0.55f);
        std::string name = e.name.empty() ? std::string("Gorilla") : e.name;
        if (e.local) name += " (you)";
        TextFit(dl, T().semibold, 13, ImVec2(nx, cy - S(9)), nameW, White(), name.c_str());
        float idx = nx + nameW + S(10);
        if (right - idx > S(40)) TextFit(dl, T().mono ? T().mono : T().regular, 11, ImVec2(idx, cy - S(7)), right - idx - S(6), White(0.5f), e.user.c_str());
        y += rowH;
    }
}

void SoundPage(ImVec2 a, ImVec2 b) {
    std::vector<SoundFile> list;
    std::string now;
    {
        std::lock_guard<std::mutex> g(soundLock);
        list = sounds;
        now = playingName;
    }
    core::Model* m = vrui::Model();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    float x = a.x, y = a.y, w = b.x - a.x;
    y += vrui::Banner(ImVec2(x, y), w, kWarning) + S(10);
    int v = voice.load();
    std::string status;
    ImU32 sc = White(0.75f);
    if (!now.empty()) {
        status = "Playing " + now;
        sc = IM_COL32(77, 219, 115, 255);
    } else if (decoding.load()) {
        status = "Loading the sound";
    } else if (v != VoiceOk) {
        status = VoiceText(v);
        sc = White(0.55f);
    } else {
        status = "Pick a sound to play it in voice chat";
    }
    float bw = S(96), bh = S(32);
    Icon(dl, ImVec2(x + S(12), y + bh * 0.5f), S(15), sc, now.empty() ? VRI_MUSIC : VRI_AUDIO_LINES);
    TextFit(dl, T().medium, 13, ImVec2(x + S(28), y + bh * 0.5f - S(9)), w - bw * 2 - S(44), sc, status.c_str());
    core::Feature* stop = m ? m->find("sound_stop") : nullptr;
    core::Feature* imp = m ? m->find("sound_import") : nullptr;
    if (Button("snd_import", "Import", ImVec2(b.x - bw * 2 - S(8), y), ImVec2(bw, bh), Btn::Ghost, VRI_UPLOAD, imp && imp->available) && imp)
        vrui::Run(*imp);
    if (Button("snd_stop", "Stop", ImVec2(b.x - bw, y), ImVec2(bw, bh), Btn::Danger, VRI_SQUARE, stop && stop->available) && stop)
        vrui::Run(*stop);
    y += bh + S(10);
    core::Feature* vol = m ? m->find("sound_volume") : nullptr;
    if (vol) {
        vrui::FeatureRow(*vol, ImVec2(x, y), w);
        y += vrui::RowHeight(*vol) + S(8);
    }
    core::Feature* board = m ? m->find("sound_board") : nullptr;
    if (list.empty()) {
        vrui::Empty(ImVec2(x, y), b, VRI_FILE_AUDIO, "No sounds yet. Press Import, or put mp3, wav or ogg files in the sounds folder");
        return;
    }
    const int cols = 2;
    float gap = S(8);
    float cellH = S(38);
    int rows = std::max(1, (int)((b.y - y - S(40)) / (cellH + gap)));
    int per = rows * cols;
    int pages = ((int)list.size() + per - 1) / per;
    soundPage = std::clamp(soundPage, 0, std::max(0, pages - 1));
    float cellW = (w - gap) / cols;
    int first = soundPage * per;
    for (int i = 0; i < per && first + i < (int)list.size(); ++i) {
        int idx = first + i;
        ImVec2 pos(x + (i % cols) * (cellW + gap), y + (i / cols) * (cellH + gap));
        std::string label = std::to_string(idx + 1) + ". " + list[idx].name;
        if (label.size() > 34) label = label.substr(0, 33) + "...";
        std::string id = "snd_" + std::to_string(idx);
        bool on = !now.empty() && list[idx].name == now;
        if (Button(id.c_str(), label.c_str(), pos, ImVec2(cellW, cellH), on ? Btn::Primary : Btn::Tint, VRI_MUSIC, board && board->available) && board) {
            board->inputs = {std::to_string(idx + 1)};
            vrui::Run(*board);
        }
    }
    if (pages > 1) {
        float py = b.y - S(32);
        std::string label = "Page " + std::to_string(soundPage + 1) + " of " + std::to_string(pages);
        ImVec2 ts = Measure(T().medium, 12, label.c_str());
        Text(dl, T().medium, 12, ImVec2(x + (w - ts.x) * 0.5f, py + S(6)), White(0.7f), label.c_str());
        if (vrui::Step("snd_prev", VRI_CHEVRON_LEFT, ImVec2(x, py), ImVec2(S(60), S(30)), soundPage > 0)) --soundPage;
        if (vrui::Step("snd_next", ICON_CHEVRON_RIGHT, ImVec2(b.x - S(60), py), ImVec2(S(60), S(30)), soundPage < pages - 1)) ++soundPage;
    }
}

}
