#include "ingame/audio.h"
#include "ingame/groups.h"
#include "ingame/gt.h"
#include "ingame/picker.h"
#include "ingame/roster.h"
#include "ingame/soundpage.h"
#include "ingame/worker.h"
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

const char* const kIds[] = {"player_list", "sound_board", "sound_stop", "sound_import", "sound_volume", "sound_hear", "sound_hear_volume",
                            "leave_server"};
const char* const kWarning = "Warning: can get you banned in public lobbies";
const char* const kClipName = "Fathom Sound";
const char* const kLocalName = "Fathom Sound Local";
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
    un::Hold recorder, clip, clipWas, data, local;
    int sourceWas = 0, rate = 48000;
    bool loopWas = false, hearWas = false;
    double started = 0.0, length = 0.0, volSince = 0.0;
    float volume = -1.0f, volWant = -1.0f, localVol = -1.0f;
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
un::Fn srcPlay("UnityEngine.AudioSource", "Play", 0);
un::Fn srcStop("UnityEngine.AudioSource", "Stop", 0);
un::Fn srcSetClip("UnityEngine.AudioSource", "set_clip", 1);
un::Fn srcSetVolume("UnityEngine.AudioSource", "set_volume", 1);
un::Fn srcSetTime("UnityEngine.AudioSource", "set_timeSamples", 1);
un::Fn srcSetBlend("UnityEngine.AudioSource", "set_spatialBlend", 1);
un::Fn srcSetLoop("UnityEngine.AudioSource", "set_loop", 1);
un::Fn srcSetAwake("UnityEngine.AudioSource", "set_playOnAwake", 1);
un::Fn srcSetPriority("UnityEngine.AudioSource", "set_priority", 1);
un::Fn srcSetDoppler("UnityEngine.AudioSource", "set_dopplerLevel", 1);
un::Fn srcBypassZones("UnityEngine.AudioSource", "set_bypassReverbZones", 1);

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
un::Hold speakerGo, speakerSrc;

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

bool BoardOk() {
    return netRecorder.ok() && recSetSource.ok() && recSetClip.ok() && recRestart.ok() && clipCreate.ok() && clipSetData.ok();
}

bool HearOk() { return BoardOk() && srcPlay.ok() && srcStop.ok() && srcSetClip.ok() && srcSetVolume.ok(); }

float HearVolume(const Ctx& c) { return std::clamp(c.value("sound_hear_volume", 80.0f), 0.0f, 100.0f) / 100.0f; }

void DropSpeaker() {
    un::Destroy(speakerGo.get());
    speakerGo.reset();
    speakerSrc.reset();
}

mono::Object* Speaker() {
    mono::Object* src = speakerSrc.get();
    if (un::Alive(src)) return src;
    DropSpeaker();
    mono::Object* go = un::NewGameObject("Fathom Sound Player");
    if (!go) return nullptr;
    int flags = 52;
    setFlags.Call(go, {&flags});
    src = un::AddComponent(go, un::Cls("UnityEngine.AudioSource"));
    if (!src) {
        un::Destroy(go);
        return nullptr;
    }
    uint8_t no = 0, yes = 1;
    float zero = 0.0f;
    int prio = 0;
    srcSetAwake.Call(src, {&no});
    srcSetLoop.Call(src, {&no});
    srcSetBlend.Call(src, {&zero});
    srcSetDoppler.Call(src, {&zero});
    srcBypassZones.Call(src, {&yes});
    srcSetPriority.Call(src, {&prio});
    speakerGo.set(go);
    speakerSrc.set(src);
    return src;
}

void StopLocal() {
    mono::Object* clip = play.local.get();
    if (!clip) return;
    mono::Object* src = speakerSrc.get();
    if (un::Alive(src)) {
        srcStop.Call(src);
        srcSetClip.Call(src, {nullptr});
    }
    un::Destroy(clip);
    play.local.reset();
    play.localVol = -1.0f;
}

void StartLocal(const Ctx& c) {
    StopLocal();
    if (!c.on("sound_hear") || play.samples.empty()) return;
    int n = (int)play.samples.size(), ch = 1, rate = play.rate;
    int at = std::max(0, (int)((c.now - play.started) * rate));
    if (at >= n) return;
    mono::Object* src = Speaker();
    if (!src) return;
    uint8_t stream = 0;
    bool ok = false;
    mono::Object* clip = clipCreate.Call(nullptr, {un::Str(kLocalName), &n, &ch, &rate, &stream}, &ok);
    if (!ok || !un::Alive(clip)) return;
    int flags = 52;
    setFlags.Call(clip, {&flags});
    if (!WriteClip(clip, play.data.get(), play.samples, 1.0f)) {
        un::Destroy(clip);
        return;
    }
    float vol = HearVolume(c);
    srcSetClip.Call(src, {clip});
    srcSetVolume.Call(src, {&vol});
    srcPlay.Call(src);
    if (at > 0) srcSetTime.Call(src, {&at});
    play.local.set(clip);
    play.localVol = vol;
}

void LocalTick(const Ctx& c) {
    bool want = c.on("sound_hear");
    if (want != play.hearWas) {
        play.hearWas = want;
        if (want) StartLocal(c);
        else StopLocal();
        return;
    }
    mono::Object* clip = play.local.get();
    if (!clip) return;
    mono::Object* src = speakerSrc.get();
    if (!un::Alive(src) || !un::Alive(clip)) {
        StopLocal();
        return;
    }
    float vol = HearVolume(c);
    if (std::fabs(vol - play.localVol) > 0.001f) {
        srcSetVolume.Call(src, {&vol});
        play.localVol = vol;
    }
}

void FinishStop() {
    if (!pending.active) return;
    mono::Object* rec = pending.recorder.get();
    if (un::Alive(rec)) Restart(rec);
    un::Destroy(pending.clip.get());
    pending = PendingStop{};
}

void StopPlayback(bool now = false) {
    StopLocal();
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
    play.rate = rate;
    play.hearWas = c.on("sound_hear");
    StartLocal(c);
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
    LocalTick(c);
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

}

bool Resolve() { return true; }

bool Supported(const std::string& id) {
    if (id == "player_list") return true;
    if (id == "leave_server") return leaveRoom.ok();
    if (id == "sound_board" || id == "sound_stop" || id == "sound_import" || id == "sound_volume") return BoardOk();
    if (id == "sound_hear" || id == "sound_hear_volume") return HearOk();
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
    DropSpeaker();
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
        gtroom::Leaving(c, !in.empty() && in[0] == "panic");
        if (!w.inRoom || !w.net) return;
        StopPlayback();
        bool ok = false;
        leaveRoom.CallV(w.net, {}, &ok);
        if (ok) return;
        gtroom::LeaveFailed();
        gt::Note("Could not leave the room");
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
    roster::View v;
    {
        std::lock_guard<std::mutex> g(listLock);
        v.inRoom = listInRoom;
        v.tagGame = listTagGame;
        v.mode = listMode;
        v.rows.reserve(entries.size());
        for (const Entry& e : entries) {
            roster::Row r;
            r.name = e.name;
            r.user = e.user;
            r.tagged = e.tagged;
            r.muted = e.muted;
            r.talking = e.talking;
            r.master = e.master;
            r.local = e.local;
            r.color = Col(e.color);
            v.rows.push_back(std::move(r));
        }
    }
    v.gamemode = gtesp::GamemodeColors();
    roster::Draw(a, b, v, kWarning);
}

void SoundPage(ImVec2 a, ImVec2 b) {
    soundpage::View v;
    {
        std::lock_guard<std::mutex> g(soundLock);
        v.names.reserve(sounds.size());
        for (const SoundFile& f : sounds) v.names.push_back(f.name);
        v.playing = playingName;
    }
    v.loading = decoding.load();
    int vs = voice.load();
    if (vs != VoiceOk) v.blocked = VoiceText(vs);
    soundpage::Draw(a, b, v, kWarning);
}

}
