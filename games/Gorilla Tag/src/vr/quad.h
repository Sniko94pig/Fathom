#pragma once
#include "ingame/unity.h"

namespace vrq {

using un::Color;
using un::Object;
using un::Quat;
using un::Rect;
using un::Vec3;

bool Resolve();
Object* ExternalTexture(int w, int h, void* srv);
Object* OnTopMaterial();
void DropShared();

struct Quad {
    un::Hold go, canvas, image, rect;
    bool shown = true;
    float w = -1, h = -1;
    Rect uv{-9, -9, 0, 0};
    Color color{-1, -1, -1, -1};
    float parentScale = 1.0f;

    bool Create(const char* name, int layer, Object* texture, bool onTop, int order);
    bool Alive() const;
    void SetTexture(Object* texture);
    void SetUv(Rect r);
    void SetUvPixels(float x0, float y0, float x1, float y1, float texW, float texH);
    void SetColor(Color c);
    void SetSize(float wMeters, float hMeters);
    void SetPose(Vec3 p, Quat q);
    void SetParent(Object* parent);
    void Rescale(Object* parent);
    void ScaleTo(float parentLossy);
    void SetLocalPose(Vec3 p, Quat q);
    void Show(bool on);
    void Destroy();
};

}
