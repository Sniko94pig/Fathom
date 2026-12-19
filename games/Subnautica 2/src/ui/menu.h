#pragma once
#include "core/model.h"
#include "ui/loader.h"
#include "ui/ui.h"
#include <deque>
#include <functional>
#include <future>
#include <memory>
#include <string>
#include <vector>

namespace ui {

std::string ParentPage(const core::Model& m, const std::string& page);

class Menu {
public:
    explicit Menu(core::Model& model);
    ~Menu();
    void Frame();
    void Notify(const std::string& text, const char* icon = nullptr);
    void Ask(const std::string& title, const std::string& body, const std::string& yes, std::function<void()> fn);
    void Inform(const std::string& title, const std::string& body);
    void SyncFromModel();
    bool Capturing() const { return capture != nullptr; }
    bool InGameAllowed();
    bool AppWatching() const;

    bool open = true;
    bool focused = true;
    core::Tab tab = core::Tab::Survival;
    int spawnSub = 0;
    std::string page;
    ImVec2 windowPos{0, 0};
    ImVec2 windowSize{0, 0};
    float openAnim = 0.0f;

    std::function<void()> homePage;
    const char* homeName = "Home";
    const char* homeIcon = nullptr;
    bool onHome = false;
    struct HomeTab {
        const char* name;
        const char* icon;
    };
    std::vector<HomeTab> homeTabs;
    int homeIndex = 0;
    int ActiveHome() const { return homeIndex >= 0 && homeIndex <= (int)homeTabs.size() ? homeIndex : 0; }
    bool embedded = false;
    bool showGameTabs = true;
    const char* backName = nullptr;
    std::function<void()> onBack;
    std::string status;
    bool statusGood = false;
    Loader* loader = nullptr;
    float uiScale = 0.0f;
    bool remote = false;

private:
    struct ToastMsg {
        std::string text;
        const char* icon;
        float age;
        float y;
        bool placed;
    };
    struct Masonry {
        ImVec2 origin;
        float colW, gap;
        float y[2];
        ImVec2 Place(float h);
        void End();
    };
    struct BrowserSpec {
        const std::vector<core::Item>* items = nullptr;
        const std::vector<std::string>* categories = nullptr;
        const char* key = "";
        const char* hiddenChip = nullptr;
        int maxAmount = 999;
        const char* actionLabel = "Spawn";
        const char* actionIcon = nullptr;
        const char* doneVerb = "Spawned";
        std::function<void(const core::Item&, int)> action;
        bool guarded = false;
        bool addAll = false;
        bool duplicate = false;
        const char* allLabel = nullptr;
        const char* allIcon = nullptr;
        std::function<void(int)> all;
        const char* rowIcon = nullptr;
        const char* emptyText = nullptr;
        const char* searchHint = "Search items";
        const char* blocked = nullptr;
    };

    struct LiveHost;
    struct LiveFree {
        void operator()(LiveHost* p) const;
    };
    void Live();
    void LiveExtras(unsigned long long now);
    void LiveWatch();
    void RemoteCommand(const std::string& line);
    std::string LiveState(long long ack) const;
    void Echo(const std::string& text, const char* icon);
    std::unique_ptr<LiveHost, LiveFree> live;
    bool liveOff = false;
    bool echo = false;
    bool backupEcho = false;
    bool closing = false;
    unsigned long long echoUntil = 0;

    void HandleKeys();
    void Unfocus();
    void Sidebar(ImVec2 p, ImVec2 size);
    void TopBar(ImVec2 p, ImVec2 size);
    void Content(ImVec2 p, ImVec2 size);
    void Banner();
    void Confirm();
    void Toasts();

    Masonry BeginMasonry();
    float CardBegin(ImVec2 pos, float w, float h, const char* title);
    bool RowBase(const char* id, ImVec2 pos, float w, float h, const char* label, const char* hint, bool enabled,
                 const char* tip, float reserveRight);
    bool ToggleRow(const char* id, ImVec2 pos, float w, const char* label, const char* hint, bool* v, bool enabled,
                   const char* tip = nullptr, bool locked = false);
    bool SliderRow(const char* id, ImVec2 pos, float w, const char* label, float* v, float mn, float mx, float def,
                   float step, const char* fmt, float fmtMul, bool enabled, float cap = 0.0f, bool* active = nullptr);
    bool KeyChip(const char* id, ImVec2 rightCenter, int* key);
    float FeatureRowHeight(const core::Feature& f) const;
    void FeatureRow(core::Feature& f, ImVec2 pos, float w);
    void FeaturePage(core::Tab t);

    void SpawnerPage();
    void ShopPage();
    void SpawnerView(ImVec2 b, float W, float H);
    void Browser(ImVec2 b, float W, float H, const BrowserSpec& spec);
    void SubPage();
    void LoadoutView(ImVec2 b, float W, float H);
    void PickView(ImVec2 b, float W, float H);
    void SetView(ImVec2 b, float W, float H);
    void GuardedSpawn(std::function<void()> fn);
    void MapView(ImVec2 b, float W, float H);
    void SheetView(ImVec2 b, float W, float H);
    void HubPage();
    void LegitPage();
    void SettingsPage();
    void AllOffCard(Masonry& ms);
    void AllOff(bool on);
    void ClearAll();
    void LoaderPage();
    void Teleport(float x, float y, float z, bool useZ, const std::string& name);
    void RunPermanent(core::Feature& f);
    void RunAction(core::Feature& f);
    void WithBackup(std::function<void()> then);
    void PumpBackup();
    void Toggle(core::Feature& f, bool on);
    std::future<std::string> backupJob;
    std::function<void()> afterBackup;
    core::Feature* unlockPending = nullptr;
    bool unlockCancel = false;

    core::Model& m;
    std::vector<ToastMsg> toasts;

    bool confirmOpen = false;
    bool confirmNotice = false;
    float confirmAnim = 0.0f;
    std::string confirmTitle, confirmBody, confirmYes;
    std::function<void()> confirmFn;

    int* capture = nullptr;
    int captureFrame = -1;
    int skipKeysFrame = -1;

    float fpsShown = 0.0f;
    float fpsTimer = 1.0f;
    int lastTab = -2;

    std::string search;
    std::string pickSearch;
    std::string pickCat = "All";
    std::string pickPage;
    std::string category = "All";
    int selected = -1;
    int amount = 1;

    float mapCx = 0, mapCy = 0, mapZoom = 0;
    bool mapInit = false;
    bool mapDragged = false;
    bool calibPick = false;
    int mapMode = 0;
    int sheetSel = 0;
    int sheetPick = -1;
    int sheetHereSheet = -2, sheetHereSpot = -2;
    bool sheetPicking = false;
    bool sheetDragged = false;
    float sheetCu = 0.5f, sheetCv = 0.5f, sheetRel = 1.0f;
    float sheetFly = 0.0f, sheetFlyU = 0.5f, sheetFlyV = 0.5f, sheetFlyRel = 1.0f;
    std::string sheetSearch;
    bool sheetHidden[8] = {};
    bool showHidden = false;
    std::string browserKey;
    std::string selectedId;
    bool sessionBackup = false;
    int loadoutSub = 0;
    int mapListSub = 0;
    std::string mapFind;
    std::string mapFindSeen;
    double mapFindAt = 0;
    bool mapFindFit = false;
    bool mapGo = false;
    float mapGoX = 0, mapGoY = 0, mapGoZoom = 0.22f;
    std::string mapRowHover;
    int progSub = 0;
    std::string progSearch;
    bool progHideDone = false;
    bool showType[7] = {true, true, true, true, true, true, true};
    std::string locName;
    std::string baseName;
    float scaleEdit = 1.0f;
    float appScaleEdit = -1.0f;
};

}
