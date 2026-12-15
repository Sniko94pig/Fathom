#pragma once
#include "launcher/inject.h"
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace gameinject {

struct Spec {
    const wchar_t* exe;
    const wchar_t* steamDir;
    const wchar_t* dll;
    const wchar_t* run;
    const char* name;
    int appId;
    const wchar_t* backupName;
    std::filesystem::path (*saves)(const inject::Paths& p);
    bool (*keep)(const std::wstring& name) = nullptr;
    std::wstring (*install)() = nullptr;
    std::filesystem::path (*menuFolder)() = nullptr;
    bool battleye = false;
    const wchar_t* solo = nullptr;
    bool x86 = false;
    const wchar_t* exe2 = nullptr;
};

extern const Spec kSubnautica;
extern const Spec kFnaf1;
extern const Spec kSonsOfTheForest;
extern const Spec kUltrakill;
extern const Spec kGeometryDash;
extern const Spec kBorderlands3;
extern const Spec kGtav;
extern const Spec kCyberpunk;
extern const Spec kGorillaTag;
extern const Spec kThrillOfTheFight;
extern const Spec kScheduleI;
extern const Spec kCookieClicker;
extern const Spec kMinecraftBedrock;
extern const Spec kTheForest;

bool BattlEyeOn();
inject::Paths Locate(const Spec& s);
inject::GameState State(const Spec& s);
std::string Inject(const Spec& s, const inject::Paths& p, bool& ok, const std::string& openKey, int* why = nullptr);
bool HasScriptHook(const inject::Paths& p);

struct HookCandidate {
    bool found = false;
    bool official = false;
    bool fits = false;
    bool closeFit = false;
    std::wstring file;
    std::string label;
    std::string game;
    std::string message;
    std::vector<uint8_t> dll;
};

HookCandidate FindScriptHook(const inject::Paths& p);
std::string InstallHook(const inject::Paths& p, const HookCandidate& c, bool& ok);
std::wstring NewestHookFile(std::filesystem::file_time_type& time, uintmax_t& size);
std::string BackupSaves(const Spec& s, const inject::Paths& p);

}
