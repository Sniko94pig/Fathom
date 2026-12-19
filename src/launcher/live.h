#pragma once
#include "common/link.h"
#include "core/model.h"
#include "ui/atlas.h"
#include <nlohmann/json.hpp>
#include <cstdint>
#include <deque>
#include <functional>
#include <future>
#include <string>
#include <unordered_map>
#include <vector>

namespace ui {
class Menu;
}

namespace launcher::live {

struct Textures {
    std::function<uint64_t(const uint8_t* rgba, int w, int h, bool mips)> make;
    std::function<void(uint64_t tex)> free;
};

void SetTextures(Textures t);

class Game {
public:
    Game(core::Model& model, const wchar_t* exe, const wchar_t* exe2 = nullptr);
    Game(const Game&) = delete;
    Game& operator=(const Game&) = delete;

    void Pump(bool injected, ui::Menu& own, ui::Menu& shown, bool visible);
    bool Linked() const { return linked; }
    bool Waiting() const;
    bool CanUnload() const { return linked && unloadable; }
    void Unload();
    void AskFirst(const std::string& toggle, std::vector<std::string> ids);

private:
    struct Sent {
        long long seq = 0;
        uint64_t at = 0;
        bool on = false;
    };
    struct Pic {
        uint64_t tex = 0;
        uint32_t gen = 0;
        int w = 0, h = 0;
    };
    struct Bounds {
        float x0 = 0, y0 = 0, x1 = 0, y1 = 0;
        bool ok = false;
    };
    struct Image {
        std::vector<uint8_t> rgba;
        int w = 0, h = 0;
    };
    struct Saved {
        std::vector<core::Item> items, worldItems, creatureItems;
        std::vector<std::string> categories, worldCategories, creatureCategories;
        int itemMax = 0;
        bool itemIds = true, duplicateButton = true, itemNote = true, mapDrawn = false;
        std::vector<core::Location> places;
        core::MapWords mapWords;
        std::vector<core::MapSheet> mapSheets;
        std::vector<core::SheetKind> sheetKinds;
        std::vector<core::SheetSpot> sheetSpots;
        std::vector<core::Adaptation> adaptations;
        std::vector<core::ListPage> lists;
        std::vector<core::BaseInfo> localBases;
        std::vector<core::ProgressStat> progressStats;
        std::vector<core::ProgressEntry> progress[4];
        std::string progressStage, ghostName;
        bool progressLoaded = false, ghostActive = false;
        uint64_t iconTexture = 0;
        std::unordered_map<std::string, std::array<float, 4>> icons;
    };

    void AllOff(bool on);
    void ClearAll();
    void Queue(core::Feature& f, const char* op, uint64_t now);
    bool Asks(const core::Feature& f) const;
    bool AsksId(const std::string& key) const;
    long long Send(nlohmann::json c);
    void Mirror(uint64_t now);
    void Pages(const nlohmann::json& j, uint64_t now);
    void Catalog(const nlohmann::json& c);
    void Markers(const nlohmann::json& a);
    void Progress(const nlohmann::json& p);
    bool Picture(char kind, uint32_t gen, int w, int h, Pic& pic);
    void Step(bool injected, ui::Menu& own, ui::Menu& shown, bool visible);
    void PumpJobs(uint64_t now);
    void Save();
    void DropPages();
    void Offline(int mode);
    void Drop();

    core::Model& m;
    std::wstring exe, exe2;
    flink::Client client;
    std::deque<std::string> outbox;
    std::unordered_map<std::string, Sent> pending;
    std::unordered_map<std::string, std::pair<uint64_t, uint64_t>> sliders;
    std::string state;
    long long seq = 0, ack = 0, offSeq = 0;
    uint64_t offAt = 0;
    uint64_t retry = 0, beat = 0, since = 0, seen = 0, mirrored = 0;
    bool linked = false, fresh = false, unloadable = false;
    int mode = -1;

    bool pages = false, saved = false, sheetsOk = false;
    Saved orig;
    uint32_t catGen = 0, mkGen = 0, prGen = 0;
    uint64_t catRetry = 0, mkRetry = 0, prRetry = 0, picRetry = 0;
    Pic mapPic, sheetPic;
    int sheetIndex = -1;
    Bounds bounds;
    std::string dir;
    std::string imgKey, imgWant;
    uint64_t imgTex = 0, imgRetry = 0;
    int imgW = 0, imgH = 0;
    std::future<Image> imgJob;
    std::string iconKey, iconWant;
    std::wstring iconFolder;
    uint64_t iconTex = 0, iconRetry = 0, atlasRetry = 0;
    uint32_t atlasWant = 0, atlasLoaded = 0;
    int atlasW = 0, atlasH = 0;
    std::unordered_map<std::string, std::array<float, 4>> atlasRects;
    std::future<ui::Atlas> iconJob;
    uint32_t epoch = 0, imgEpoch = 0, iconEpoch = 0;
    ui::Menu* own = nullptr;
    std::string askToggle;
    std::vector<std::string> askIds;
    bool viewMap = false, viewAdapt = false, viewLegit = false;
    int viewSheet = -1;
    uint64_t viewSent = 0;
};

}
