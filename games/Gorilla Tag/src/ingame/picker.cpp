#include "ingame/picker.h"
#include "ingame/worker.h"
#include <windows.h>
#include <objbase.h>
#include <shobjidl.h>
#include <wrl/client.h>
#include <atomic>
#include <cwctype>
#include <filesystem>
#include <iterator>
#include <memory>
#include <system_error>
#include <utility>

#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "uuid.lib")

namespace fs = std::filesystem;

namespace gtpicker {

namespace {

using Microsoft::WRL::ComPtr;
using Done = std::function<void(std::vector<std::wstring> copied, std::string note)>;

constexpr uintmax_t kMaxBytes = 64ull * 1024 * 1024;

enum class Pick { Chosen, Cancelled, Failed };

std::atomic<bool> busy{false};
HWND dialog = nullptr;
UINT_PTR raiseTimer = 0;

void Raise(HWND w) {
    if (!w || !IsWindow(w) || GetForegroundWindow() == w) return;
    SetWindowPos(w, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    SetWindowPos(w, HWND_NOTOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    HWND front = GetForegroundWindow();
    DWORD pid = 0;
    DWORD other = front ? GetWindowThreadProcessId(front, &pid) : 0;
    DWORD self = GetCurrentThreadId();
    bool joined = other && other != self && pid != GetCurrentProcessId() && AttachThreadInput(self, other, TRUE);
    BringWindowToTop(w);
    SetForegroundWindow(w);
    if (joined) AttachThreadInput(self, other, FALSE);
}

void CALLBACK RaiseLater(HWND, UINT, UINT_PTR id, DWORD) {
    KillTimer(nullptr, id);
    if (id == raiseTimer) raiseTimer = 0;
    Raise(dialog);
}

class Events final : public IFileDialogEvents {
public:
    IFACEMETHODIMP QueryInterface(REFIID riid, void** out) override {
        if (!out) return E_POINTER;
        if (riid == __uuidof(IUnknown) || riid == __uuidof(IFileDialogEvents)) {
            *out = static_cast<IFileDialogEvents*>(this);
            AddRef();
            return S_OK;
        }
        *out = nullptr;
        return E_NOINTERFACE;
    }

    IFACEMETHODIMP_(ULONG) AddRef() override { return (ULONG)InterlockedIncrement(&refs); }

    IFACEMETHODIMP_(ULONG) Release() override {
        LONG n = InterlockedDecrement(&refs);
        if (!n) delete this;
        return (ULONG)n;
    }

    IFACEMETHODIMP OnFileOk(IFileDialog*) override { return S_OK; }

    IFACEMETHODIMP OnFolderChanging(IFileDialog*, IShellItem*) override { return S_OK; }

    IFACEMETHODIMP OnFolderChange(IFileDialog* d) override {
        if (raised || !d) return S_OK;
        raised = true;
        ComPtr<IOleWindow> ole;
        HWND w = nullptr;
        if (FAILED(d->QueryInterface(IID_PPV_ARGS(&ole))) || FAILED(ole->GetWindow(&w)) || !w) return S_OK;
        dialog = w;
        Raise(w);
        if (!raiseTimer) raiseTimer = SetTimer(nullptr, 0, 200, &RaiseLater);
        return S_OK;
    }

    IFACEMETHODIMP OnSelectionChange(IFileDialog*) override { return S_OK; }

    IFACEMETHODIMP OnShareViolation(IFileDialog*, IShellItem*, FDE_SHAREVIOLATION_RESPONSE*) override { return E_NOTIMPL; }

    IFACEMETHODIMP OnTypeChange(IFileDialog*) override { return S_OK; }

    IFACEMETHODIMP OnOverwrite(IFileDialog*, IShellItem*, FDE_OVERWRITE_RESPONSE*) override { return E_NOTIMPL; }

private:
    LONG refs = 1;
    bool raised = false;
};

Pick Choose(std::vector<std::wstring>& paths) {
    ComPtr<IFileOpenDialog> dlg;
    if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&dlg)))) return Pick::Failed;
    FILEOPENDIALOGOPTIONS opts = 0;
    dlg->GetOptions(&opts);
    dlg->SetOptions(opts | FOS_FORCEFILESYSTEM | FOS_ALLOWMULTISELECT | FOS_FILEMUSTEXIST | FOS_PATHMUSTEXIST);
    const COMDLG_FILTERSPEC types[] = {{L"Audio files (*.mp3;*.wav;*.ogg)", L"*.mp3;*.wav;*.ogg"}, {L"All files", L"*.*"}};
    dlg->SetFileTypes((UINT)std::size(types), types);
    dlg->SetFileTypeIndex(1);
    dlg->SetTitle(L"Import sounds for the Fathom sound board");
    ComPtr<IFileDialogEvents> events;
    events.Attach(new Events());
    DWORD cookie = 0;
    bool advised = SUCCEEDED(dlg->Advise(events.Get(), &cookie));
    AllowSetForegroundWindow(ASFW_ANY);
    HRESULT hr = dlg->Show(nullptr);
    if (raiseTimer) KillTimer(nullptr, raiseTimer);
    raiseTimer = 0;
    dialog = nullptr;
    if (advised) dlg->Unadvise(cookie);
    if (hr == HRESULT_FROM_WIN32(ERROR_CANCELLED)) return Pick::Cancelled;
    if (FAILED(hr)) return Pick::Failed;
    ComPtr<IShellItemArray> items;
    if (FAILED(dlg->GetResults(&items))) return Pick::Failed;
    DWORD count = 0;
    items->GetCount(&count);
    for (DWORD i = 0; i < count; ++i) {
        ComPtr<IShellItem> item;
        PWSTR p = nullptr;
        if (FAILED(items->GetItemAt(i, &item)) || FAILED(item->GetDisplayName(SIGDN_FILESYSPATH, &p)) || !p) continue;
        std::unique_ptr<wchar_t, decltype(&CoTaskMemFree)> owned(p, &CoTaskMemFree);
        paths.emplace_back(p);
    }
    return Pick::Chosen;
}

bool Audio(const fs::path& p) {
    std::wstring e = p.extension().wstring();
    for (wchar_t& c : e) c = (wchar_t)std::towlower(c);
    return e == L".mp3" || e == L".wav" || e == L".ogg";
}

bool CopyUnique(const fs::path& src, const fs::path& dir, fs::path& dst) {
    std::wstring stem = src.stem().wstring(), ext = src.extension().wstring();
    for (int n = 1; n < 1000; ++n) {
        dst = dir / (n == 1 ? stem + ext : stem + L" (" + std::to_wstring(n) + L")" + ext);
        std::error_code ec;
        if (fs::exists(dst, ec)) continue;
        if (ec) return false;
        if (fs::copy_file(src, dst, fs::copy_options::none, ec)) return true;
        if (ec != std::errc::file_exists) return false;
    }
    return false;
}

std::string Count(int n, const char* word) { return std::to_string(n) + " " + word + (n == 1 ? "" : "s"); }

std::string Note(int imported, int big, int already, int wrong, int failed) {
    std::vector<std::string> skipped;
    if (big) skipped.push_back(Count(big, "file") + " over 64 MB");
    if (already) skipped.push_back(Count(already, "file") + " already in the sound board");
    if (wrong) skipped.push_back(Count(wrong, "file") + (wrong == 1 ? " that is" : " that are") + " not mp3, wav or ogg");
    std::string s = imported ? "Imported " + Count(imported, "sound") : std::string("No sounds were imported");
    if (failed) s += ", " + Count(failed, "file") + " could not be copied";
    for (size_t i = 0; i < skipped.size(); ++i) s += (i == 0 ? ", skipped " : i + 1 == skipped.size() ? " and " : ", ") + skipped[i];
    return s;
}

void Import(const std::wstring& folder, std::vector<std::wstring>& copied, std::string& note) {
    fs::path dir(folder);
    std::error_code ec;
    if (!folder.empty()) fs::create_directories(dir, ec);
    if (folder.empty() || !fs::is_directory(dir, ec)) {
        note = "The sounds folder could not be created";
        return;
    }
    std::vector<std::wstring> paths;
    Pick pick = Pick::Failed;
    HRESULT com = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    if (SUCCEEDED(com)) {
        try {
            pick = Choose(paths);
        } catch (...) {
            pick = Pick::Failed;
        }
        CoUninitialize();
    }
    if (pick == Pick::Failed) {
        note = "The file picker could not be opened";
        return;
    }
    if (pick == Pick::Cancelled || paths.empty()) {
        note = "No files were chosen";
        return;
    }
    int imported = 0, big = 0, already = 0, wrong = 0, failed = 0;
    for (const std::wstring& p : paths) {
        fs::path src(p);
        if (!Audio(src)) {
            ++wrong;
            continue;
        }
        uintmax_t size = fs::file_size(src, ec);
        if (ec) {
            ++failed;
            continue;
        }
        if (size > kMaxBytes) {
            ++big;
            continue;
        }
        if (fs::equivalent(src, dir / src.filename(), ec)) {
            ++already;
            continue;
        }
        fs::path dst;
        if (!CopyUnique(src, dir, dst)) {
            ++failed;
            continue;
        }
        copied.push_back(dst.wstring());
        ++imported;
    }
    note = Note(imported, big, already, wrong, failed);
}

void Run(std::wstring folder, Done done) {
    std::vector<std::wstring> copied;
    std::string note;
    try {
        Import(folder, copied, note);
    } catch (...) {
        try {
            note = "The import stopped because of an error";
        } catch (...) {
        }
    }
    try {
        if (done) done(std::move(copied), std::move(note));
    } catch (...) {
    }
    done = nullptr;
    busy = false;
}

}

void Start(const std::wstring& targetFolder, std::function<void(std::vector<std::wstring> copied, std::string note)> done) {
    bool expected = false;
    if (!busy.compare_exchange_strong(expected, true)) return;
    bool started = false;
    try {
        auto fn = std::make_shared<std::function<void(std::vector<std::wstring>, std::string)>>(std::move(done));
        started = gtwork::Run([targetFolder, fn] { Run(targetFolder, std::move(*fn)); });
    } catch (...) {
    }
    if (!started) busy = false;
}

bool Busy() { return busy.load(); }

}
