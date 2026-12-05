#pragma once
#include "ingame/gt.h"
#include <string>

namespace hud {

struct Tile {
    int x0, y0, x1, y1;
    int w() const { return x1 - x0; }
    int h() const { return y1 - y0; }
};

inline constexpr int kTex = 2048;
inline constexpr Tile kBox{0, 0, 256, 384};
inline constexpr Tile kSor{256, 0, 1024, 128};
inline constexpr Tile kMode{256, 128, 1024, 256};
inline constexpr int kCardW = 384;
inline constexpr int kCardH = 240;
inline constexpr int kCards = 10;
inline constexpr Tile kToast{1024, 1536, 2048, 2048};

inline Tile CardTile(int i) {
    int x = (i % 5) * kCardW, y = 512 + (i / 5) * kCardH;
    return {x, y, x + kCardW, y + kCardH};
}

int Layer(const gt::World& w);
int CurrentLayer();
mono::Object* Camera(const gt::World& w);
bool DesktopKnown(const gt::World& w);
void SetTexture(mono::Object* tex, int w, int h);
mono::Object* Texture();
bool Alive();
void Toasts(const gt::World& w, float dt);
void Follow(un::Quat& rot, bool& init, const gt::World& w, float dt, float speed);
void Destroy();
std::string Status(bool& good);
void RoomChanged();

}
