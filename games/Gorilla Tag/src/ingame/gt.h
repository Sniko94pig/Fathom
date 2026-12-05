#pragma once
#include "ingame/unity.h"
#include <cstdint>
#include <string>
#include <vector>

namespace gt {

using mono::Object;
using un::Quat;
using un::Vec3;

struct Rig {
    Object* rig = nullptr;
    Object* container = nullptr;
    Object* owner = nullptr;
    int actor = -1;
    bool local = false;
    std::string name, userId;
    bool tagged = false;
    bool muted = false;
    bool talking = false;
    bool master = false;
    Vec3 head, body;
    Quat headRot;
    float scale = 1.0f;
    un::Color color;
    float dist = 0.0f;
};

struct Hand {
    Object* tr = nullptr;
    Vec3 pos;
    Quat rot;
    Vec3 aim{0, 0, 1};
    bool valid = false;
};

struct World {
    bool ready = false;
    Object* tagger = nullptr;
    Object* player = nullptr;
    Object* rig = nullptr;
    Object* poller = nullptr;
    Object* camera = nullptr;
    Object* head = nullptr;
    Object* body = nullptr;
    Object* rb = nullptr;
    Object* net = nullptr;
    Object* localPlayer = nullptr;
    Object* game = nullptr;
    Vec3 headPos;
    Quat headRot;
    bool headValid = false;
    Vec3 velocity;
    Hand left, right;
    Vec3 finger;
    bool fingerValid = false;
    float scale = 1.0f;
    float lTrigger = 0.0f, rTrigger = 0.0f, lGrip = 0.0f, rGrip = 0.0f;
    bool lPrimary = false, lSecondary = false, rPrimary = false, rSecondary = false;
    bool lStick = false;
    bool inRoom = false;
    bool master = false;
    int playerCount = 0;
    int modeType = -1;
    std::string mode;
    bool meTagged = false;
    bool tagGame = false;
    std::vector<Rig> rigs;
};

bool Resolve(std::string& err);
void Read(World& w, bool full);
void Forget();
void Vibrate(bool left, float amplitude, float duration);
bool IsTagger(const World& w, const Rig& r);

inline bool AllButtons(const World& w) {
    return w.ready && w.lGrip > 0.6f && w.rGrip > 0.6f && w.lTrigger > 0.6f && w.rTrigger > 0.6f && w.lPrimary && w.lSecondary && w.rPrimary &&
           w.rSecondary;
}

}
