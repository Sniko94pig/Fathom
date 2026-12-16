#pragma once
#include "imgui.h"
#include "launcher/inject.h"
#include "launcher/maps.h"
#include <set>
#include <string>
#include <unordered_map>
#include <vector>

namespace launcher {

struct Art {
    ImTextureID tex = 0;
    float w = 0, h = 0;
    double since = -1;
};

struct MapPic {
    ImTextureID tex = 0;
    float w = 0, h = 0;
    ImU32 bg = 0;
    std::string note;
    bool partial = false;
    bool loaded = false;
};

struct Home {
    inject::Paths paths;
    inject::GameState state = inject::GameState::NotRunning;
    inject::Paths sn1Paths;
    inject::GameState sn1State = inject::GameState::NotRunning;
    inject::Paths sotfPaths;
    inject::GameState sotfState = inject::GameState::NotRunning;
    inject::Paths ukPaths;
    inject::GameState ukState = inject::GameState::NotRunning;
    inject::Paths gdPaths;
    inject::GameState gdState = inject::GameState::NotRunning;
    inject::Paths bl3Paths;
    inject::GameState bl3State = inject::GameState::NotRunning;
    inject::Paths gtavPaths;
    inject::GameState gtavState = inject::GameState::NotRunning;
    bool gtavBattlEye = false;
    inject::Paths cpPaths;
    inject::GameState cpState = inject::GameState::NotRunning;
    inject::Paths fnafPaths;
    inject::GameState fnafState = inject::GameState::NotRunning;
    inject::Paths gtPaths;
    inject::GameState gtState = inject::GameState::NotRunning;
    inject::Paths totfPaths;
    inject::GameState totfState = inject::GameState::NotRunning;
    inject::Paths s1Paths;
    inject::GameState s1State = inject::GameState::NotRunning;
    inject::Paths ccPaths;
    inject::GameState ccState = inject::GameState::NotRunning;
    inject::Paths bePaths;
    inject::GameState beState = inject::GameState::NotRunning;
    inject::Paths forestPaths;
    inject::GameState forestState = inject::GameState::NotRunning;
    bool findHook = false;
    bool busy = false;
    bool injectNow = false;
    int injectGame = 0;
    bool startNow = false;
    std::wstring menuWanted;
    std::string menuNote;
    bool menuFailed = false;
    std::wstring logPath;
    std::string logTitle;
    int game = -1;
    std::string search;
    std::string openKey = "Right Shift";
    bool liveLinked = false;
    bool canUnload = false;
    bool unloadNow = false;
    bool inGameMenu = true;
    std::string unloadKey = "End";
    std::vector<bool> installed;
    std::vector<const char*> installedWith;
    bool showSoon = true;
    std::vector<long long> lastPlayed;
    int* sortPick = nullptr;
    int sortLocal = 0;
    std::vector<std::string>* favPick = nullptr;
    std::vector<std::string> favLocal;
    int featStart = 0;
    bool mine = false;
    bool mcOpen = false;
    bool mcLinked = false;
    bool mcWorld = false;
    bool mcMenu = false;
    bool mcBusy = false;
    bool mcReady = false;
    bool mcNeedFabric = false;
    std::string mcVersion;
    std::string mcGame;
    std::string mcApi;
    std::string mcStep;
    std::wstring mcMods;
    std::wstring mcLog;
    bool help = false;
    int helpOpen = -1;
    double helpCopied = -10.0;
    bool maps = false;
    bool mapsWanted = false;
    bool mapsReload = false;
    int mapsReloadGame = -1;
    long long mapStamp[maps::Count] = {};
    double mapCheck = 0;
    bool mapsBusy = false;
    int mapGame = -1;
    MapPic mapPics[maps::Count];
    std::vector<MapPic> mapSheets[maps::Count];
    int mapSheet[maps::Count] = {};
    bool mapSheetOpen = false;
    std::string mapStatus[maps::Count];
    float mapZoom[maps::Count] = {};
    float mapCx[maps::Count] = {0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f};
    float mapCy[maps::Count] = {0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f};
    bool mapHidden[maps::Count][8] = {};
    bool mapAreaNames[maps::Count] = {true, true, true, true, true, true, true, true};
    int mapPick[maps::Count] = {-1, -1, -1, -1, -1, -1, -1, -1};
    float mapFly[maps::Count] = {};
    float mapFlyU[maps::Count] = {};
    float mapFlyV[maps::Count] = {};
    float mapFlyZoom[maps::Count] = {};
    bool mapSolo[maps::Count] = {};
    std::set<std::string> mapFound;
    std::wstring mapFoundPath;
    bool mapFoundRead = false;
    std::string mapSearch;
    std::string mapListSearch;
    std::unordered_map<long long, Art> art;
    std::unordered_map<long long, bool> artMissing;
    void Draw();

private:
    void DrawLibrary();
    void DrawGame();
    void DrawGameCards(float top, float w, ImVec2 o, const inject::Paths& paths, inject::GameState state, const char* folderName, const char* dllName, bool gtav = false, int vr = 0);
    void DrawMinecraftCards(float top, float w, ImVec2 o);
    void DrawMaps();
    void DrawHelp();
    void DrawMapList();
    void DrawMapView();
    void ReadFound();
    void SaveFound();
    const Art* Find(int appId, int kind) const;
    bool ArtLoading(int appId, int kind) const;
    const Art* MapArt(int g, int kind) const;
};

long long ArtKey(int appId, int kind);

}
