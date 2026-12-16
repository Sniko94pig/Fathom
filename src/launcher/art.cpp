#include "launcher/art.h"
#include "launcher/games.h"
#include "stb_image.h"
#include <nlohmann/json.hpp>
#include <windows.h>
#include <urlmon.h>
#include <wininet.h>
#include <algorithm>
#include <atomic>
#include <chrono>
#include <deque>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <thread>
#include <vector>

namespace fs = std::filesystem;

namespace launcher::art {

namespace {

std::thread worker;
std::atomic<bool> stopping{false};
std::mutex lock;
std::deque<Image> ready;
const size_t kMostWaiting = 32;

class Abort : public IBindStatusCallback {
public:
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** out) override {
        if (riid == IID_IUnknown || riid == IID_IBindStatusCallback) {
            *out = this;
            return S_OK;
        }
        *out = nullptr;
        return E_NOINTERFACE;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return 1; }
    ULONG STDMETHODCALLTYPE Release() override { return 1; }
    HRESULT STDMETHODCALLTYPE OnStartBinding(DWORD, IBinding*) override { return S_OK; }
    HRESULT STDMETHODCALLTYPE GetPriority(LONG*) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE OnLowResource(DWORD) override { return S_OK; }
    HRESULT STDMETHODCALLTYPE OnProgress(ULONG, ULONG, ULONG, LPCWSTR) override { return stopping ? E_ABORT : S_OK; }
    HRESULT STDMETHODCALLTYPE OnStopBinding(HRESULT, LPCWSTR) override { return S_OK; }
    HRESULT STDMETHODCALLTYPE GetBindInfo(DWORD*, BINDINFO*) override { return S_OK; }
    HRESULT STDMETHODCALLTYPE OnDataAvailable(DWORD, DWORD, FORMATETC*, STGMEDIUM*) override { return stopping ? E_ABORT : S_OK; }
    HRESULT STDMETHODCALLTYPE OnObjectAvailable(REFIID, IUnknown*) override { return S_OK; }
};

const wchar_t* SteamName(int kind) { return kind == Hero ? L"library_hero.jpg" : L"library_600x900.jpg"; }

bool CopyNew(const fs::path& from, const fs::path& to) {
    std::error_code a, b, c, d, ec;
    uintmax_t size = fs::file_size(from, a), have = fs::file_size(to, b);
    fs::file_time_type time = fs::last_write_time(from, c), haveTime = fs::last_write_time(to, d);
    if (!a && !b && !c && !d && size == have && time == haveTime) return true;
    return fs::copy_file(from, to, fs::copy_options::overwrite_existing, ec) && !ec;
}

bool FromSteam(int appId, int kind, const fs::path& to) {
    std::wstring steam = SteamPath();
    if (steam.empty()) return false;
    fs::path cache = fs::path(steam) / L"appcache" / L"librarycache";
    std::error_code ec;
    fs::path flat = cache / (std::to_wstring(appId) + L"_" + SteamName(kind));
    if (fs::exists(flat, ec)) return CopyNew(flat, to);
    fs::path dir = cache / std::to_wstring(appId);
    if (!fs::is_directory(dir, ec)) return false;
    for (auto it = fs::recursive_directory_iterator(dir, ec); !ec && it != fs::recursive_directory_iterator(); it.increment(ec)) {
        if (it->is_regular_file(ec) && _wcsicmp(it->path().filename().c_str(), SteamName(kind)) == 0)
            return CopyNew(it->path(), to);
    }
    return false;
}

fs::path GridFile(int appId, int kind) {
    std::wstring steam = SteamPath();
    if (steam.empty() || appId <= 0) return {};
    std::wstring base = std::to_wstring(appId) + (kind == Hero ? L"_hero" : L"p");
    std::error_code ec;
    fs::path best;
    fs::file_time_type when{};
    for (auto it = fs::directory_iterator(fs::path(steam) / L"userdata", ec); !ec && it != fs::directory_iterator(); it.increment(ec)) {
        fs::path grid = it->path() / L"config" / L"grid";
        for (const wchar_t* ext : {L".png", L".jpg", L".jpeg"}) {
            std::error_code fe;
            fs::path f = grid / (base + ext);
            if (!fs::is_regular_file(f, fe) || fs::file_size(f, fe) < 1000 || fe) continue;
            fs::file_time_type t = fs::last_write_time(f, fe);
            if (fe || (!best.empty() && t <= when)) continue;
            best = f;
            when = t;
        }
    }
    return best;
}

bool FromGrid(int appId, int kind, const fs::path& to) {
    fs::path best = GridFile(appId, kind);
    return !best.empty() && CopyNew(best, to);
}

void ForgetGridCopy(int appId, int kind, const fs::path& file) {
    fs::path grid = GridFile(appId, kind);
    std::error_code ec, fe;
    if (grid.empty() || !fs::exists(file, ec)) return;
    uintmax_t a = fs::file_size(grid, ec), b = fs::file_size(file, fe);
    if (!ec && !fe && a == b) fs::remove(file, ec);
}

bool FromLocal(int appId, const fs::path& to) {
    std::wstring file = LocalArt(appId);
    return !file.empty() && CopyNew(file, to);
}

bool Fetch(const std::wstring& url, const fs::path& to, uintmax_t minSize, bool fresh) {
    fs::path part = to;
    part += L".part";
    if (fresh) DeleteUrlCacheEntryW(url.c_str());
    Abort cb;
    if (FAILED(URLDownloadToFileW(nullptr, url.c_str(), part.c_str(), 0, &cb))) return false;
    std::error_code ec;
    if (fs::file_size(part, ec) < minSize || ec) {
        fs::remove(part, ec);
        return false;
    }
    fs::rename(part, to, ec);
    return !ec;
}

std::string AssetPath(int appId, int kind, const fs::path& to) {
    fs::path info = to;
    info += L".json";
    std::wstring url = L"https://api.steampowered.com/IStoreBrowseService/GetItems/v1/?input_json=%7B%22ids%22%3A%5B%7B%22appid%22%3A" +
                       std::to_wstring(appId) +
                       L"%7D%5D%2C%22context%22%3A%7B%22language%22%3A%22english%22%2C%22country_code%22%3A%22US%22%7D%2C%22data_request%22%3A%7B%22include_assets%22%3Atrue%7D%7D";
    if (!Fetch(url, info, 20, true)) return {};
    std::string out;
    try {
        std::ifstream in(info);
        nlohmann::json j = nlohmann::json::parse(in, nullptr, false);
        const nlohmann::json& a = j.at("response").at("store_items").at(0).at("assets");
        std::string fmt = a.value("asset_url_format", std::string());
        std::vector<std::string> keys = kind == Hero ? std::vector<std::string>{"library_hero"}
                                                     : std::vector<std::string>{"library_capsule_2x", "library_capsule"};
        std::string file;
        for (const std::string& k : keys) {
            auto it = a.find(k);
            if (it != a.end() && it->is_string()) {
                file = it->get<std::string>();
                break;
            }
        }
        size_t at = fmt.find("${FILENAME}");
        if (!file.empty() && at != std::string::npos) out = fmt.replace(at, 11, file);
    } catch (...) {
        out.clear();
    }
    std::error_code ec;
    fs::remove(info, ec);
    std::string want = "steam/apps/" + std::to_string(appId) + "/";
    if (out.rfind(want, 0) != 0 || out.find_first_of("\"<> \\") != std::string::npos || out.find("..") != std::string::npos) return {};
    return out;
}

bool FromScreenshot(int appId, const fs::path& to) {
    fs::path info = to;
    info += L".json";
    if (!Fetch(L"https://store.steampowered.com/api/appdetails?appids=" + std::to_wstring(appId) + L"&filters=screenshots", info, 20, true)) return false;
    std::string url;
    try {
        std::ifstream in(info);
        nlohmann::json j = nlohmann::json::parse(in, nullptr, false);
        const nlohmann::json& shots = j.at(std::to_string(appId)).at("data").at("screenshots");
        if (!shots.empty()) url = shots.at(0).value("path_full", std::string());
    } catch (...) {
        url.clear();
    }
    std::error_code ec;
    fs::remove(info, ec);
    std::string host = "https://shared.akamai.steamstatic.com/store_item_assets/steam/apps/" + std::to_string(appId) + "/";
    std::string host2 = "https://cdn.akamai.steamstatic.com/steam/apps/" + std::to_string(appId) + "/";
    if ((url.rfind(host, 0) != 0 && url.rfind(host2, 0) != 0) || url.find_first_of("\"<> \\") != std::string::npos || url.find("..") != std::string::npos)
        return false;
    return Fetch(std::wstring(url.begin(), url.end()), to, 1000, false);
}

bool ShotCover(int appId) { return appId == 319510; }

bool FromWeb(int appId, int kind, const fs::path& to) {
    if (kind == Capsule && ShotCover(appId)) return FromScreenshot(appId, to);
    if (Fetch(L"https://cdn.cloudflare.steamstatic.com/steam/apps/" + std::to_wstring(appId) + L"/" + SteamName(kind), to, 1000, false)) return true;
    std::string path = AssetPath(appId, kind, to);
    if (!path.empty() && Fetch(L"https://shared.akamai.steamstatic.com/store_item_assets/" + std::wstring(path.begin(), path.end()), to, 1000, false))
        return true;
    return kind == Hero && FromScreenshot(appId, to);
}

std::string MojangHero(const fs::path& dir) {
    fs::path list = dir / L"mc_games.json";
    if (!Fetch(L"https://launchercontent.mojang.com/v2/games.json", list, 2, true)) return {};
    nlohmann::json j;
    {
        std::ifstream in(list, std::ios::binary);
        j = nlohmann::json::parse(in, nullptr, false);
    }
    std::error_code ec;
    fs::remove(list, ec);
    if (!j.is_object()) return {};
    auto entries = j.find("entries");
    if (entries == j.end() || !entries->is_array()) return {};
    for (const auto& e : *entries) {
        if (!e.is_object()) continue;
        auto product = e.find("productId");
        auto hero = e.find("heroImage");
        if (product == e.end() || !product->is_string() || product->get<std::string>() != "java") continue;
        if (hero == e.end() || !hero->is_object()) continue;
        auto url = hero->find("url");
        if (url == hero->end() || !url->is_string()) continue;
        std::string path = url->get<std::string>();
        if (!path.empty() && path[0] == '/' && path.find_first_of("\"<> ") == std::string::npos) return "https://launchercontent.mojang.com" + path;
    }
    return {};
}

bool NewMinecraftArt(const fs::path& to) {
    std::error_code ec;
    fs::path src = to;
    src += L".src";
    std::string url = MojangHero(to.parent_path()), old;
    if (url.empty()) return false;
    {
        std::ifstream in(src, std::ios::binary);
        std::getline(in, old);
    }
    if (old == url && fs::exists(to, ec)) return false;
    if (!Fetch(std::wstring(url.begin(), url.end()), to, 1000, false)) return false;
    std::ofstream out(src, std::ios::binary | std::ios::trunc);
    out << url;
    return true;
}

bool NewFortniteArt(const fs::path& to) {
    std::error_code ec, te;
    fs::path src = to, info = to;
    src += L".src";
    info += L".json";
    bool have = fs::exists(to, ec);
    fs::file_time_type asked = fs::last_write_time(src, te);
    if (have && !te && fs::file_time_type::clock::now() - asked < std::chrono::hours(24 * 7)) return false;
    if (!Fetch(L"https://itunes.apple.com/lookup?id=6483539426", info, 20, true)) return false;
    std::string url, old;
    try {
        std::ifstream in(info, std::ios::binary);
        nlohmann::json j = nlohmann::json::parse(in, nullptr, false);
        const nlohmann::json& app = j.at("results").at(0);
        if (app.value("bundleId", std::string()) == "com.epicgames.FortniteGame") url = app.value("artworkUrl512", std::string());
    } catch (...) {
        url.clear();
    }
    fs::remove(info, ec);
    size_t host = url.find('/', 8);
    const std::string site = ".mzstatic.com";
    if (url.rfind("https://", 0) != 0 || host == std::string::npos || host < 8 + site.size() || url.compare(host - site.size(), site.size(), site) != 0 ||
        url.find_first_of("\"<> \\@") != std::string::npos)
        return false;
    {
        std::ifstream in(src, std::ios::binary);
        std::getline(in, old);
    }
    bool fresh = !have || old != url;
    if (fresh && !Fetch(std::wstring(url.begin(), url.end()), to, 1000, false)) return false;
    std::ofstream out(src, std::ios::binary | std::ios::trunc);
    out << url;
    return fresh;
}

bool Load(const fs::path& file, Image& img) {
    std::ifstream in(file, std::ios::binary);
    std::vector<unsigned char> bytes((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    if (bytes.size() < 100) return false;
    int w = 0, h = 0, n = 0;
    unsigned char* px = stbi_load_from_memory(bytes.data(), (int)bytes.size(), &w, &h, &n, 4);
    if (!px || w <= 0 || h <= 0) {
        if (px) stbi_image_free(px);
        return false;
    }
    img.width = w;
    img.height = h;
    img.rgba.assign(px, px + (size_t)w * h * 4);
    stbi_image_free(px);
    return true;
}

void CropPortrait(Image& img) {
    if (img.width <= img.height) return;
    int nw = std::max(1, img.height * 2 / 3);
    if (nw >= img.width) return;
    int x0 = (img.width - nw) / 2;
    std::vector<uint8_t> out((size_t)nw * img.height * 4);
    for (int y = 0; y < img.height; ++y)
        std::copy_n(img.rgba.data() + ((size_t)y * img.width + x0) * 4, (size_t)nw * 4, out.data() + (size_t)y * nw * 4);
    img.rgba.swap(out);
    img.width = nw;
}

void Shrink(Image& img, int maxW) {
    if (img.width <= maxW) return;
    int nw = maxW, nh = std::max(1, (int)((int64_t)img.height * maxW / img.width));
    std::vector<uint8_t> out((size_t)nw * nh * 4);
    for (int y = 0; y < nh; ++y) {
        int y0 = (int)((int64_t)y * img.height / nh), y1 = std::max(y0 + 1, (int)((int64_t)(y + 1) * img.height / nh));
        for (int x = 0; x < nw; ++x) {
            int x0 = (int)((int64_t)x * img.width / nw), x1 = std::max(x0 + 1, (int)((int64_t)(x + 1) * img.width / nw));
            unsigned sum[4] = {0, 0, 0, 0};
            unsigned n = 0;
            for (int yy = y0; yy < y1; ++yy)
                for (int xx = x0; xx < x1; ++xx) {
                    const uint8_t* p = img.rgba.data() + ((size_t)yy * img.width + xx) * 4;
                    for (int c = 0; c < 4; ++c) sum[c] += p[c];
                    ++n;
                }
            uint8_t* o = out.data() + ((size_t)y * nw + x) * 4;
            for (int c = 0; c < 4; ++c) o[c] = (uint8_t)(sum[c] / n);
        }
    }
    img.rgba.swap(out);
    img.width = nw;
    img.height = nh;
}

using Job = std::pair<int, int>;

fs::path FileOf(const fs::path& dir, const Job& j) {
    const auto& [appId, kind] = j;
    if (appId == kFortnite) return dir / L"fortnite_icon.img";
    if (appId == -2) return dir / L"mc_bedrock_art.img";
    if (appId < 0) return dir / L"mc_java_art.img";
    return dir / (std::to_wstring(appId) + (kind == Hero ? L"_hero.jpg" : ShotCover(appId) ? L"_cover.jpg" : L"_capsule.jpg"));
}

bool Saved(const Job& j, const fs::path& file) {
    const auto& [appId, kind] = j;
    std::error_code ec;
    if (appId < 0) return fs::exists(file, ec);
    if (kind == Capsule) ForgetGridCopy(appId, kind, file);
    if (kind == Hero && (FromGrid(appId, kind, file) || FromSteam(appId, kind, file))) return true;
    if (fs::exists(file, ec)) return true;
    return kind == Capsule && !ShotCover(appId) && FromSteam(appId, kind, file);
}

void Push(Image&& img) {
    while (!stopping) {
        {
            std::lock_guard<std::mutex> g(lock);
            if (ready.size() < kMostWaiting) {
                ready.push_back(std::move(img));
                return;
            }
        }
        Sleep(2);
    }
}

bool Show(const Job& j, const fs::path& file) {
    Image img;
    img.appId = j.first;
    img.kind = j.second;
    if (!Load(file, img)) {
        std::error_code ec;
        fs::remove(file, ec);
        return false;
    }
    if (img.kind == Capsule && img.appId >= 0) CropPortrait(img);
    Shrink(img, img.appId == kFortnite ? 256 : img.kind == Hero || img.appId < 0 ? 1280 : 360);
    Push(std::move(img));
    return true;
}

void Missing(const Job& j) {
    Image img;
    img.appId = j.first;
    img.kind = j.second;
    Push(std::move(img));
}

template <class Work>
void Together(const std::vector<Job>& jobs, size_t most, Work work) {
    std::atomic<size_t> next{0};
    auto loop = [&] {
        bool com = SUCCEEDED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED));
        for (size_t i = next++; i < jobs.size() && !stopping; i = next++) work(jobs[i]);
        if (com) CoUninitialize();
    };
    std::vector<std::thread> crew;
    for (size_t i = 0; i < std::min(most, jobs.size()); ++i) crew.emplace_back(loop);
    for (std::thread& t : crew) t.join();
}

void Run(std::vector<Job> wanted, std::wstring cacheDir, bool web) {
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    std::error_code ec;
    const fs::path dir = cacheDir;
    fs::create_directories(dir, ec);
    fs::remove(dir / L"-1_hero.jpg", ec);
    fs::remove(dir / L"-1_capsule.jpg", ec);
    std::vector<Job> minecraft;
    for (const Job& j : wanted)
        if (j.first == -1) minecraft.push_back(j);
    if (!minecraft.empty() && !fs::exists(FileOf(dir, minecraft[0]), ec)) FromLocal(-1, FileOf(dir, minecraft[0]));
    for (const Job& j : wanted)
        if (j.first == -2) {
            FromLocal(-2, FileOf(dir, j));
            break;
        }
    std::mutex restLock;
    std::vector<Job> rest;
    Together(wanted, std::clamp<size_t>(std::thread::hardware_concurrency() / 2, 2, 6), [&](const Job& j) {
        fs::path file = FileOf(dir, j);
        if (Saved(j, file) && Show(j, file)) return;
        std::lock_guard<std::mutex> g(restLock);
        rest.push_back(j);
    });
    std::sort(rest.begin(), rest.end(), [](const Job& a, const Job& b) { return a.second < b.second; });
    if (web)
        Together(rest, 4, [&](const Job& j) {
            fs::path file = FileOf(dir, j);
            if (j.first == kFortnite ? NewFortniteArt(file) && Show(j, file) : j.first > 0 && FromWeb(j.first, j.second, file) && Show(j, file)) return;
            if (j.first != -1) Missing(j);
        });
    if (web && !stopping)
        for (const Job& j : wanted)
            if (j.first == kFortnite && std::find(rest.begin(), rest.end(), j) == rest.end() && NewFortniteArt(FileOf(dir, j))) Show(j, FileOf(dir, j));
    if (!minecraft.empty() && !stopping) {
        fs::path file = FileOf(dir, minecraft[0]);
        bool fresh = web && NewMinecraftArt(file);
        for (const Job& j : minecraft) {
            bool waits = std::find(rest.begin(), rest.end(), j) != rest.end();
            if (fresh && Show(j, file)) continue;
            if (waits) Missing(j);
        }
    }
    if (!web)
        for (const Job& j : rest)
            if (j.first != -1) Missing(j);
    CoUninitialize();
}

}

void Start(const std::vector<std::pair<int, int>>& wanted, const std::wstring& cacheDir, bool web) {
    Stop();
    {
        std::lock_guard<std::mutex> g(lock);
        ready.clear();
    }
    stopping = false;
    worker = std::thread(Run, wanted, cacheDir, web);
}

bool Take(Image& out) {
    std::lock_guard<std::mutex> g(lock);
    if (ready.empty()) return false;
    out = std::move(ready.front());
    ready.pop_front();
    return true;
}

void Stop() {
    stopping = true;
    if (worker.joinable()) worker.join();
}

}
