#pragma once
#include "launcher/inject.h"
#include <filesystem>
#include <string>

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
};

extern const Spec kSubnautica;
extern const Spec kSonsOfTheForest;
extern const Spec kUltrakill;
extern const Spec kGeometryDash;
extern const Spec kBorderlands3;
extern const Spec kGtav;
extern const Spec kCyberpunk;

bool BattlEyeOn();
inject::Paths Locate(const Spec& s);
inject::GameState State(const Spec& s);
std::string Inject(const Spec& s, const inject::Paths& p, bool& ok, const std::string& openKey, int* why = nullptr);
bool HasScriptHook(const inject::Paths& p);
std::string InstallScriptHook(const inject::Paths& p, bool& ok, bool* found = nullptr);
std::string BackupSaves(const Spec& s, const inject::Paths& p);

}
