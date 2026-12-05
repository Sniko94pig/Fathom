#include "vr/sound.h"
#include "ingame/log.h"
#include "ingame/unity.h"
#include <cmath>
#include <vector>

namespace vrsound {

namespace {

using un::Fn;
using un::Object;

Fn clipCreate("UnityEngine.AudioClip", "Create", {"System.String", "System.Int32", "System.Int32", "System.Int32", "System.Boolean"});
Fn clipSetData("UnityEngine.AudioClip", "SetData", {"System.Single[]", "System.Int32"});
Fn srcOneShot("UnityEngine.AudioSource", "PlayOneShot", {"UnityEngine.AudioClip", "System.Single"});
Fn srcSpatial("UnityEngine.AudioSource", "set_spatialBlend", 1);
Fn srcAwake("UnityEngine.AudioSource", "set_playOnAwake", 1);
Fn srcVolume("UnityEngine.AudioSource", "set_volume", 1);
Fn srcPriority("UnityEngine.AudioSource", "set_priority", 1);
Fn setFlags("UnityEngine.Object", "set_hideFlags", 1);

const int kRate = 48000;
const float kPi = 3.14159265f;

un::Hold go, source;
un::Hold clips[3];
bool ready = false;

Object* MakeClip(const char* name, const std::vector<float>& samples) {
    mono::Class* fc = un::Cls("System.Single");
    if (!fc || samples.empty()) return nullptr;
    int n = (int)samples.size(), one = 1, rate = kRate;
    bool stream = false;
    Object* clip = clipCreate.Call(nullptr, {un::Str(name), &n, &one, &rate, &stream});
    if (!un::Alive(clip)) return nullptr;
    int flags = 52;
    setFlags.Call(clip, {&flags});
    Object* arr = mono::NewArray(fc, samples.size());
    float* data = arr ? (float*)mono::Data(arr, 4) : nullptr;
    if (!data) return clip;
    for (size_t i = 0; i < samples.size(); ++i) data[i] = samples[i];
    int zero = 0;
    clipSetData.Call(clip, {arr, &zero});
    return clip;
}

std::vector<float> Tone(float f0, float f1, float len, float decay, float gain, float noise) {
    int n = (int)(len * kRate);
    std::vector<float> s((size_t)n);
    float phase = 0.0f;
    unsigned int seed = 12345u;
    for (int i = 0; i < n; ++i) {
        float t = (float)i / (float)kRate;
        float u = (float)i / (float)n;
        float f = f0 + (f1 - f0) * u;
        phase += 2.0f * kPi * f / (float)kRate;
        float env = std::exp(-t / decay) * std::fmin(1.0f, t / 0.0015f);
        seed = seed * 1664525u + 1013904223u;
        float nz = ((float)(seed >> 9) / 4194304.0f - 1.0f) * std::exp(-t / 0.0025f);
        s[(size_t)i] = (std::sin(phase) * gain + nz * noise) * env;
    }
    return s;
}

}

bool Create() {
    if (ready) return true;
    Object* g = un::NewGameObject("Fathom Sounds");
    if (!g) return false;
    int flags = 52;
    setFlags.Call(g, {&flags});
    Object* src = un::AddComponent(g, un::Cls("UnityEngine.AudioSource"));
    if (!src) {
        un::Destroy(g);
        return false;
    }
    go.set(g);
    source.set(src);
    bool no = false;
    srcAwake.Call(src, {&no});
    float flat = 0.0f, vol = 1.0f;
    srcSpatial.Call(src, {&flat});
    srcVolume.Call(src, {&vol});
    int prio = 32;
    srcPriority.Call(src, {&prio});
    clips[0].set(MakeClip("fathom-press", Tone(2100.0f, 1500.0f, 0.045f, 0.0065f, 0.55f, 0.25f)));
    clips[1].set(MakeClip("fathom-open", Tone(660.0f, 990.0f, 0.12f, 0.035f, 0.35f, 0.0f)));
    clips[2].set(MakeClip("fathom-close", Tone(880.0f, 560.0f, 0.10f, 0.03f, 0.32f, 0.0f)));
    ready = true;
    return true;
}

void Play(Cue cue, float volume) {
    if (!ready) return;
    Object* src = source.get();
    Object* clip = clips[(int)cue].get();
    if (!un::Alive(src) || !un::Alive(clip)) return;
    srcOneShot.Call(src, {clip, &volume});
}

void Destroy() {
    un::Destroy(go.get());
    go.reset();
    source.reset();
    for (un::Hold& c : clips) {
        un::Destroy(c.get());
        c.reset();
    }
    ready = false;
}

}
