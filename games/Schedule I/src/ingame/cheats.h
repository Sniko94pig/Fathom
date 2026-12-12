#pragma once
#include "core/model.h"
#include "ingame/il2cpp.h"
#include "ingame/unity.h"
#include <functional>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

namespace schedule1 {

struct Snap {
    std::unordered_map<std::string, bool> on;
    std::unordered_map<std::string, float> value;
    bool menuOpen = false;
    bool menuFocused = false;
    bool mapVisible = false;

    bool On(const char* id) const {
        auto it = on.find(id);
        return it != on.end() && it->second;
    }
    float Value(const char* id, float fallback = 1.0f) const {
        auto it = value.find(id);
        return it != value.end() ? it->second : fallback;
    }
};

struct Ctx {
    const Snap& s;
    const Snap& prev;
    il2::Object* player = nullptr;
    bool inWorld = false;
    bool stopping = false;
    core::Session session = core::Session::Solo;
    double now = 0;
    float dt = 0;
    bool cheats = true;
    bool others = false;
};

struct Group {
    const char* name = "";
    bool (*resolve)(std::string& err) = nullptr;
    bool (*supported)(const std::string& id) = nullptr;
    void (*tick)(const Ctx& c) = nullptr;
    bool (*action)(const std::string& id, const Ctx& c) = nullptr;
    void (*release)(const Ctx& c) = nullptr;
    void (*wire)(core::Model& m, std::mutex& lock) = nullptr;
    bool (*start)(std::string& err) = nullptr;
};

struct InHook {
    InHook();
    ~InHook();
};

void Note(const std::string& text);
bool GameFocused();
bool KeyDown(int vk);
const std::wstring& Folder();
il2::Object* LocalPlayer();
il2::Object* PlayerMovementOf(il2::Object* player);
il2::Object* PlayerCameraObj();
bool Teleport(const Ctx& c, un::Vec3 target, bool knownHeight, std::string& result);
bool UndoTeleport(const Ctx& c, std::string& result);
bool CanUndoTeleport();
bool CanTeleport();
bool CarSideSpot(un::Vec3 target, un::Vec3& out);
int RemoveSpawnedCars(int& skipped);
void CarMarkers(std::vector<core::Marker>& out);
enum class Asked { Done, Later, Asking, Failed, Refused };

bool Queue(const std::string& id, const std::function<void(const Ctx&)>& fn);
Asked Backup(const std::function<void()>& then);
bool AskFirstOn();
void AskFirst(const std::string& title, const std::string& body, const std::string& yes, const std::function<void()>& then);
Asked AskSaved(const std::string& title, const std::string& body, const std::string& yes, const std::function<void()>& then);
Asked AskSure(const std::string& title, const std::string& body, const std::string& yes, const std::function<void()>& then);
void AskTeleport(const std::string& where, const std::function<void()>& go);
bool NoLimits();
int SpawnCap(int wanted, int alive, int perClick, int total);
bool InWorldNow();
bool AloneNow();
bool GuestNow();
bool Hook(il2::Method* m, void* detour, void** orig, const char* what, std::string* why = nullptr);
void Broken(const std::string& id, const std::string& why);
il2::Method* StaticMethod(il2::Class* c, const char* name, int args);
il2::Object* Singleton(il2::Class* c);
bool SameRows(const std::vector<core::Item>& a, const std::vector<core::Item>& b);
bool PublishList(const std::string& page, const std::vector<core::Item>& items, const std::vector<std::string>& cats);

enum class NpcKind { Customer, Police, Dealer, Benzies, Worker, Supplier, Other };
bool NpcsReady();
std::vector<il2::Object*> Npcs();
NpcKind KindOf(il2::Object* npc);
std::string NpcName(il2::Object* npc);
bool NpcUp(il2::Object* npc);
float NpcHeight(il2::Object* npc);
bool NpcChest(il2::Object* npc, un::Vec3& out);
bool NpcBody(il2::Object* npc, un::Vec3& feet, float& height);
std::string NpcKey(il2::Object* npc);
il2::Object* NpcFace(il2::Object* npc);
void QueueFace(const std::string& id, il2::Object* npc);
float NpcHealth(il2::Object* npc);
bool NpcDead(il2::Object* npc);
bool NpcWaiting(il2::Object* npc);
void ForgetNpcs();

struct SavedBuild {
    std::string key, name, where, made;
    int items = 0, workers = 0;
};
std::vector<SavedBuild> SavedBuilds();
void BuildSaved(const std::string& key, const std::string& name);

const Group& PlayerGroup();
const Group& MoneyGroup();
const Group& ProductionGroup();
const Group& WorldGroup();
const Group& VehicleGroup();
const Group& WeaponGroup();
const Group& EspGroup();
const Group& SpawnGroup();
const Group& MapGroup();
const Group& BaseGroup();
const Group& EditorGroup();
const Group& CustomerGroup();
const Group& CasinoGroup();

}
