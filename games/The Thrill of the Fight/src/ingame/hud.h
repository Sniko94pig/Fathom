#pragma once
#include "ingame/totf.h"
#include <string>

namespace hud {

struct Tile {
    int x0, y0, x1, y1;
    int w() const { return x1 - x0; }
    int h() const { return y1 - y0; }
};

inline constexpr int kTex = 2048;
inline constexpr Tile kToast{1024, 1536, 2048, 2048};

int Layer(const tt::World& w);
int CurrentLayer();
mono::Object* Camera(const tt::World& w);
void SetTexture(mono::Object* tex, int w, int h);
mono::Object* Texture();
bool Alive();
void Toasts(const tt::World& w, float dt);
void Follow(un::Quat& rot, bool& init, const tt::World& w, float dt, float speed);
void Destroy();
std::string Status(bool& good);

}
