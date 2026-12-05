#pragma once
#include "ingame/unity.h"
#include <string>

namespace tt {

using mono::Object;
using un::Quat;
using un::Vec3;

struct Hand {
    Object* tr = nullptr;
    Object* fist = nullptr;
    Object* target = nullptr;
    Object* ctrl = nullptr;
    Vec3 pos;
    Quat rot;
    Vec3 fwd;
    bool valid = false;
    bool fwdValid = false;
};

struct World {
    bool ready = false;
    Object* vrm = nullptr;
    Object* player = nullptr;
    Object* camera = nullptr;
    Vec3 headPos;
    Quat headRot;
    bool headValid = false;
    Hand left, right;
    Vec3 finger;
    bool fingerValid = false;
    Vec3 aim;
    bool aimValid = false;
    Vec3 rightGlove;
    bool rightGloveValid = false;
    float scale = 1.0f;
    float rTrigger = 0.0f;
    bool lSecondary = false;
    bool steam = false;
    Object* bout = nullptr;
    Object* enemy = nullptr;
    bool fight = false;
    bool paused = false;
    bool enemyDown = false;
};

bool Resolve(std::string& err);
void Read(World& w, bool full);
void Forget();
void Vibrate(bool left, float amplitude, float duration);
void Haptics();

bool HitReady();
bool GlovesReady();
Object* EnemyHurtbox(Object* enemy, int type);
bool Hit(const World& w, bool head, float force, bool right);
bool IsDown(Object* boxer);
void StayDown(Object* boxer, bool on);
bool StayingDown(Object* boxer);
bool Rising(Object* boxer);
void LetUp(Object* boxer);
bool KoCalled(Object* bout);

Vec3 GloveBase(const Hand& h, int index);
void GloveSet(int index, Object* target, Object* ctrl, Vec3 worldOffset);
void GloveRestore(int index);
Vec3 TransformPoint(Object* tr, Vec3 local);
Vec3 LocalPosition(Object* tr);

}
