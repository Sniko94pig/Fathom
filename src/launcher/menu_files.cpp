#include "launcher/menu_files.h"
#include "common/release_files.h"
#include <atomic>
#include <mutex>
#include <thread>

namespace fs = std::filesystem;

namespace launcher::menufiles {

namespace {

std::mutex work, look;
std::atomic<bool> stop{false}, running{false};
std::thread job;
std::wstring current, failed;
ULONGLONG failedAt = 0;
float part = 0.0f;
fathomsign::Release release;

fs::path Folder() {
    wchar_t path[MAX_PATH * 2];
    DWORD n = GetModuleFileNameW(nullptr, path, MAX_PATH * 2);
    return fs::path(std::wstring(path, n)).parent_path();
}

bool Have(const std::wstring& file) {
    std::error_code ec;
    return fs::exists(Folder() / file, ec);
}

bool Read(const fathomsign::Bytes& data) {
    fathomsign::Release r;
    if (!fathomsign::Verify(std::string(data.begin(), data.end()), r) || r.version != FATHOM_VERSION) return false;
    release = std::move(r);
    return true;
}

bool List() {
    if (release.version == FATHOM_VERSION) return true;
    fathomsign::Bytes data;
    if (fathomsign::ReadBytes(Folder() / L"fathom-release.txt", data) && Read(data)) return true;
    return fathomsign::Download(L"https://github.com/Sniko94pig/Fathom/releases/download/v" + fs::path(FATHOM_VERSION).wstring() + L"/fathom-release.txt", nullptr, data, 8u << 20) &&
           Read(data);
}

bool Place(const std::wstring& file, const fathomsign::Bytes& data) {
    fs::path target = Folder() / file, temp = Folder() / (file + L".download");
    bool ok = fathomsign::WriteBytes(temp, data) && MoveFileExW(temp.c_str(), target.c_str(), MOVEFILE_REPLACE_EXISTING);
    if (!ok) DeleteFileW(temp.c_str());
    return ok;
}

}

bool Ensure(const std::wstring& file, std::string& error) {
    if (Have(file)) return true;
    std::lock_guard<std::mutex> one(work);
    if (Have(file)) return true;
    {
        std::lock_guard<std::mutex> g(look);
        current = file;
        failed.clear();
        part = 0.0f;
    }
    fathomsign::Bytes data;
    bool listed = !stop && List();
    bool got = listed && fathomsign::GetFile(release, fs::path(file).string(), {}, {}, data, [](uint64_t done, uint64_t all) {
        std::lock_guard<std::mutex> g(look);
        part = all ? (float)((double)done / (double)all) : 0.0f;
        return !stop;
    });
    bool ok = got && Place(file, data);
    if (!ok)
        error = got ? "The menu could not be saved. Check that your disk is not full and the Fathom folder isn't read-only."
                    : "The menu for this game could not be downloaded. Check your internet connection and try again.";
    std::lock_guard<std::mutex> g(look);
    current.clear();
    if (!ok) {
        failed = file;
        failedAt = GetTickCount64();
    }
    return ok;
}

void Prefetch(const std::wstring& file) {
    if (file.empty() || stop || running) return;
    {
        std::lock_guard<std::mutex> g(look);
        if (!current.empty() || (failed == file && GetTickCount64() - failedAt < 60000)) return;
    }
    if (job.joinable()) job.join();
    running = true;
    job = std::thread([file] {
        std::string error;
        Ensure(file, error);
        running = false;
    });
}

Status Get(const std::wstring& file) {
    if (Have(file)) return {State::Ready, 1.0f};
    std::lock_guard<std::mutex> g(look);
    if (current == file) return {State::Getting, part};
    return {failed == file ? State::Failed : State::Missing, 0.0f};
}

void Stop() {
    stop = true;
    if (job.joinable()) job.join();
}

}
