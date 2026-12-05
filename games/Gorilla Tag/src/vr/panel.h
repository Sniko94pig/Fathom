#pragma once
#include "ingame/unity.h"

namespace vrpanel {

using un::Object;
using un::Quat;
using un::Vec3;

struct Pose {
    Vec3 pos;
    Quat rot;
    bool valid = false;
};

struct Input {
    Object* anchor = nullptr;
    Pose anchorPose;
    float anchorScale = 1.0f;
    Pose right, head;
    Vec3 finger;
    bool fingerValid = false;
    float trigger = 0.0f;
    bool toggle = false;
    bool allowOpen = true;
    bool ray = true;
    float scale = 1.0f;
    float dt = 0.0f;
};

struct Feedback {
    bool opened = false;
    bool closed = false;
    bool refused = false;
    bool touched = false;
};

struct Config {
    int texW = 1280;
    int texH = 832;
    float width = 0.30f;
    int layer = 0;
    int target = -1;
};

bool Create(const Config& cfg, Object* texture);
bool Alive();
Feedback Update(const Input& in);
bool IsOpen();
bool Visible();
bool HandBusy();
void SetOpen(bool open);
void Hide();
void Destroy();

}
