#include "game/internal.h"
#include "ingame/log.h"
#include "ingame/overlay.h"
#include "stb_image.h"
#include <windows.h>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <memory>
#include <mutex>

namespace gtav {

namespace {

const int kResource = 401;
const float kSampleStep = 100.0f;
const int kRowsPerTick = 12;

struct Fit {
    double cx = 285.0;
    double cy = 1618.0;
    double sx = 10.95;
    double sy = 11.14;
};

struct Sample {
    float x = 0, y = 0;
    bool land = false;
};

struct Picture {
    int w = 0, h = 0;
    std::vector<uint8_t> rgba;
    std::vector<int8_t> mask;
} pic;

enum class Stage { Off, Sampling, Searching, Done };

Stage stage = Stage::Off;
Fit fit;
std::vector<Sample> samples;
int row = 0, rows = 0, cols = 0;
float gridX = 0, gridY = 0;

std::atomic<int> jobs{0};
std::mutex resultLock;
bool resultReady = false;
Fit resultFit;
double resultFrom = 0, resultTo = 0;

HMODULE Self() {
    HMODULE m = nullptr;
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCWSTR)&Self, &m);
    return m;
}

bool LoadPicture() {
    HMODULE self = Self();
    HRSRC r = self ? FindResourceW(self, MAKEINTRESOURCEW(kResource), MAKEINTRESOURCEW(10)) : nullptr;
    HGLOBAL g = r ? LoadResource(self, r) : nullptr;
    const void* data = g ? LockResource(g) : nullptr;
    DWORD size = r ? SizeofResource(self, r) : 0;
    if (!data || !size) return false;
    int w = 0, h = 0, comp = 0;
    unsigned char* px = stbi_load_from_memory((const unsigned char*)data, (int)size, &w, &h, &comp, 4);
    if (!px) return false;
    pic.w = w;
    pic.h = h;
    pic.rgba.assign(px, px + (size_t)w * h * 4);
    stbi_image_free(px);
    pic.mask.resize((size_t)w * h);
    for (size_t i = 0; i < pic.mask.size(); ++i) {
        int red = pic.rgba[i * 4], green = pic.rgba[i * 4 + 1], blue = pic.rgba[i * 4 + 2];
        int d = blue - red;
        pic.mask[i] = (int8_t)(d > 35 && blue >= green - 5 ? 0 : d < 15 ? 1 : -1);
    }
    return true;
}

double Left(const Fit& f) { return f.cx - pic.w * f.sx * 0.5; }
double Top(const Fit& f) { return f.cy + pic.h * f.sy * 0.5; }

void SetBounds(const Fit& f) {
    double left = Left(f), top = Top(f);
    WithModel([&](core::Model& m) {
        m.mapMinX = (float)left;
        m.mapMaxX = (float)(left + pic.w * f.sx);
        m.mapMinY = (float)-top;
        m.mapMaxY = (float)(-top + pic.h * f.sy);
        m.mapPhotos = 0;
    });
}

double Score(const Fit& f, const std::vector<Sample>& s) {
    double left = Left(f), top = Top(f);
    int agree = 0, total = 0;
    for (const Sample& p : s) {
        double u = (p.x - left) / f.sx, v = (top - p.y) / f.sy;
        int8_t m = 0;
        if (u >= 0 && v >= 0 && u < pic.w && v < pic.h) m = pic.mask[(size_t)v * pic.w + (size_t)u];
        if (m < 0) continue;
        ++total;
        if ((m == 1) == p.land) ++agree;
    }
    return total ? (double)agree / total : 0.0;
}

Fit Search(const Fit& start, const std::vector<Sample>& s, double& from, double& to) {
    Fit best = start;
    double bestS = Score(best, s);
    from = bestS;
    for (int dx = -600; dx <= 600; dx += 50)
        for (int dy = -600; dy <= 600; dy += 50) {
            Fit f = start;
            f.cx += dx;
            f.cy += dy;
            double sc = Score(f, s);
            if (sc > bestS) {
                bestS = sc;
                best = f;
            }
        }
    double move = 100.0, scale = 0.03;
    while (move >= 2.0) {
        bool better = true;
        while (better) {
            better = false;
            for (int k = 0; k < 4; ++k)
                for (int dir = -1; dir <= 1; dir += 2) {
                    Fit f = best;
                    if (k == 0) f.cx += dir * move;
                    if (k == 1) f.cy += dir * move;
                    if (k == 2) f.sx *= 1.0 + dir * scale;
                    if (k == 3) f.sy *= 1.0 + dir * scale;
                    double sc = Score(f, s);
                    if (sc > bestS + 1e-9) {
                        bestS = sc;
                        best = f;
                        better = true;
                    }
                }
        }
        move *= 0.5;
        scale *= 0.5;
    }
    to = bestS;
    return best;
}

struct Job {
    Fit start;
    std::vector<Sample> samples;
    HMODULE pin = nullptr;
};

DWORD WINAPI JobThread(void* p) {
    HMODULE pin = ((Job*)p)->pin;
    {
        std::unique_ptr<Job> job((Job*)p);
        double from = 0, to = 0;
        Fit f = Search(job->start, job->samples, from, to);
        std::lock_guard<std::mutex> g(resultLock);
        resultFit = f;
        resultFrom = from;
        resultTo = to;
        resultReady = true;
    }
    --jobs;
    if (pin) FreeLibraryAndExitThread(pin, 0);
    return 0;
}

void StartSearch() {
    int land = 0;
    for (const Sample& s : samples) land += s.land ? 1 : 0;
    double share = samples.empty() ? 0.0 : (double)land / samples.size();
    if (samples.size() < 2000 || share < 0.1 || share > 0.8) {
        LOG("map picture: the game's height data did not look right (%zu points, %.0f%% land), keeping the built-in alignment", samples.size(),
            share * 100.0);
        stage = Stage::Done;
        samples.clear();
        return;
    }
    auto* job = new Job;
    job->start = fit;
    job->samples = std::move(samples);
    samples.clear();
    HMODULE m = nullptr;
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS, (LPCWSTR)&StartSearch, &m);
    job->pin = m;
    ++jobs;
    HANDLE t = CreateThread(nullptr, 0, JobThread, job, 0, nullptr);
    if (t) {
        CloseHandle(t);
        stage = Stage::Searching;
        return;
    }
    --jobs;
    if (job->pin) FreeLibrary(job->pin);
    delete job;
    stage = Stage::Done;
}

void BeginSampling() {
    double left = Left(fit), top = Top(fit);
    gridX = (float)(left - 400.0);
    gridY = (float)(top - pic.h * fit.sy - 400.0);
    cols = (int)((pic.w * fit.sx + 800.0) / kSampleStep) + 1;
    rows = (int)((pic.h * fit.sy + 800.0) / kSampleStep) + 1;
    row = 0;
    samples.clear();
    samples.reserve((size_t)rows * cols);
    stage = Stage::Sampling;
}

void SampleTick() {
    for (int n = 0; n < kRowsPerTick && row < rows; ++n, ++row) {
        float y = gridY + row * kSampleStep;
        for (int c = 0; c < cols; ++c) {
            float x = gridX + c * kSampleStep;
            float top = n::GET_APPROX_HEIGHT_FOR_POINT(x, y);
            float floor = n::GET_APPROX_FLOOR_FOR_POINT(x, y);
            if (floor > 1.5f) samples.push_back({x, y, true});
            else if (top < -1.0f) samples.push_back({x, y, false});
        }
    }
    if (row >= rows) StartSearch();
}

void ResultTick() {
    Fit f;
    double from = 0, to = 0;
    {
        std::lock_guard<std::mutex> g(resultLock);
        if (!resultReady) return;
        resultReady = false;
        f = resultFit;
        from = resultFrom;
        to = resultTo;
    }
    stage = Stage::Done;
    if (to >= 0.8 && to > from + 0.004) {
        fit = f;
        SetBounds(fit);
        LOG("map picture lined up with the game: match %.1f%% -> %.1f%%, center %.0f, %.0f, %.3f x %.3f m per pixel", from * 100.0, to * 100.0,
            fit.cx, fit.cy, fit.sx, fit.sy);
    } else {
        LOG("map picture kept its built-in alignment: match %.1f%%, best found %.1f%%", from * 100.0, to * 100.0);
    }
}

}

void MapInit(core::Model&) {
    if (!LoadPicture()) {
        LOG("map picture could not be loaded");
        return;
    }
    std::vector<uint8_t> copy = pic.rgba;
    overlay::SetMapImage(std::move(copy), pic.w, pic.h);
    SetBounds(fit);
    LOG("map picture loaded: %dx%d", pic.w, pic.h);
    BeginSampling();
}

void MapTick() {
    if (stage == Stage::Sampling) SampleTick();
    else if (stage == Stage::Searching) ResultTick();
}

void MapOff() {
    if (stage == Stage::Sampling) {
        samples.clear();
        stage = Stage::Done;
    }
}

bool MapWorking() { return jobs.load() > 0; }

}
