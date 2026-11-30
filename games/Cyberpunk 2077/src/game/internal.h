#pragma once
#include "core/model.h"
#include "game/red.h"
#include "game/util.h"
#include <cmath>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace cp {

struct V3 {
    float x = 0, y = 0, z = 0;
};

inline V3 Add(const V3& a, const V3& b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline V3 Sub(const V3& a, const V3& b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline V3 Mul(const V3& a, float s) { return {a.x * s, a.y * s, a.z * s}; }
inline float Dot(const V3& a, const V3& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline float Len(const V3& a) { return std::sqrt(Dot(a, a)); }
inline float Dist(const V3& a, const V3& b) { return Len(Sub(a, b)); }
inline V3 Norm(const V3& a) {
    float l = Len(a);
    return l > 1e-5f ? Mul(a, 1.0f / l) : V3{0, 0, 0};
}
inline red::Vec4 ToVec4(const V3& v) { return {v.x, v.y, v.z, 1.0f}; }
inline V3 FromVec4(const red::Vec4& v) { return {v.x, v.y, v.z}; }

struct State {
    red::GameRef game;
    void* player = nullptr;
    red::Value playerRef;
    bool inGame = false;
    bool alive = false;
    bool inVehicle = false;
    bool menuOpen = false;
    bool menuFocused = false;
    bool mapVisible = false;
    float dt = 0;
    double time = 0;
    uint64_t tick = 0;
    V3 pos;
    uint64_t session = 0;
    uint64_t playerHash = 0;
    bool newPlayer = false;
    Flags flags;
};

extern State st;

struct Fn {
    const char* cls;
    const char* name;
    int params;
    void* ptr = nullptr;
    bool tried = false;
    void* Get();
};

struct Glob {
    const char* name;
    int params;
    void* ptr = nullptr;
    bool tried = false;
    void* Get();
};

bool On(const char* id);
float Value(const char* id);
bool Pressed(const char* id);
bool Submitted(const char* id, std::string& text);
void Ready(const char* id, bool ok, const char* missing = nullptr);
void Note(const std::string& text);
void Result(const char* id, const std::string& text);
void TurnOff(const char* id, const std::string& why);
void WithModel(const std::function<void(core::Model&)>& fn);
core::Model* LockedModel();
bool KeyDown(int vk);
bool BackupOnce();
std::wstring Folder();
double Now();
void Post(std::function<void()> fn);
void* Sys(const char* cls);
bool PlayerIs(void* object);
uint64_t EntityHash(void* entity);
bool GetPos(void* entity, V3& out);
bool GetYaw(void* entity, float& out);
red::Value StatsId(void* object);
bool Teleport(void* entity, const V3& pos, float yaw);
bool Ray(const V3& from, const V3& to, V3& hit, V3* normal = nullptr);
bool Blocked(const V3& center, const V3& half);
bool Camera(V3& pos, V3& fwd, V3& right, float& fovDeg);
void* StructField(const char* structType, void* data, const char* field);

void PlayerInit();
void PlayerTick();
void PlayerOff();
void MovementInit();
void MovementTick();
void MovementOff();
void WeaponsInit();
void WeaponsTick();
void WeaponsOff();
void AimInit();
void AimTick();
void AimOff();
void AimDraw();
float AimCircleRadius(float screenH);
void* RightWeapon();
void ProgressionInit();
void ProgressionTick();
void ProgressionOff();
void WorldInit();
void WorldTick();
void WorldOff();
void MapInit(core::Model& m);
void MapTick();
void MapOff();
void MapAfterMenu();
void MapTexture(uint64_t tex);
void MapDetailReady(uint64_t tex, uint64_t tag);
bool MapBusy();

}
