#pragma once
#include "ingame/gt.h"
#include "ingame/hud_tiles.h"
#include <string>

namespace hud {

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
