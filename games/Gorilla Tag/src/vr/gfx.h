#pragma once
#include <functional>
#include <string>

namespace vrgfx {

using Build = std::function<void(int w, int h)>;

bool Setup(void* unityNativeTexture, bool linearColor, std::string& err);
int Add(int w, int h, Build build);
void* Srv(int id);
void SetPointer(int id, float x, float y, bool present, bool down);
void SetActive(int id, bool on);
void* Callback();
int EventId();
bool Failed();
void Stop();
void Queue(int delta);
int Queued();
bool Stopped();
void Retire();
void RunAlone(void (*fn)());

}
