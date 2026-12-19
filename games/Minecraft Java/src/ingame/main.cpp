#include "core/mc_features.h"
#include "core/model.h"
#include "ingame/log.h"
#include "ingame/overlay.h"
#include "ingame/world3d.h"
#include "ui/icons.h"
#include "ui/menu.h"
#include "ui/ui.h"
#include "imgui.h"
#include "MinHook.h"
#include <jni.h>
#include <windows.h>
#include <shellapi.h>
#include <algorithm>
#include <cfloat>
#include <memory>
#include <string>
#include <unordered_map>

namespace {

JavaVM* vm = nullptr;
jclass bridge = nullptr;
jmethodID midState = nullptr;
jmethodID midCommand = nullptr;
jmethodID midRelease = nullptr;
jmethodID midGrab = nullptr;
jmethodID midGrabbed = nullptr;
jmethodID midData = nullptr;
std::wstring dir;
core::Model model;
std::unique_ptr<ui::Menu> menu;
std::string gotoHint;
std::string lastText;
std::unordered_map<std::string, ULONGLONG> pending;
std::unordered_map<std::string, ULONGLONG> sliders;
ULONGLONG lastState = 0, lastSave = 0;
bool greeted = false;
std::string settingsNote;
bool grabbedBefore = false;
bool unloaded = false;
bool ownSynced = false;
long long noteSeen = -1;
long long itemsGen = 0, buildsGen = 0, picsGen = 0;
std::string picDir;
mc::Hud hud;
std::vector<std::string> restored;

std::string Narrow(const std::wstring& w) {
    int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), nullptr, 0, nullptr, nullptr);
    std::string s(n, '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), s.data(), n, nullptr, nullptr);
    return s;
}

JNIEnv* Env() {
    JNIEnv* env = nullptr;
    if (!vm || !bridge || vm->GetEnv((void**)&env, JNI_VERSION_1_8) != JNI_OK) return nullptr;
    return env;
}

bool Clear(JNIEnv* env) {
    if (!env->ExceptionCheck()) return false;
    env->ExceptionClear();
    return true;
}

std::string JavaState() {
    JNIEnv* env = Env();
    if (!env) return {};
    jstring s = (jstring)env->CallStaticObjectMethod(bridge, midState);
    if (Clear(env) || !s) return {};
    const char* c = env->GetStringUTFChars(s, nullptr);
    std::string out = c ? c : "";
    if (c) env->ReleaseStringUTFChars(s, c);
    env->DeleteLocalRef(s);
    return out;
}

std::string JavaData(const char* what) {
    JNIEnv* env = Env();
    if (!env || !midData) return {};
    jstring w = env->NewStringUTF(what);
    if (!w) {
        Clear(env);
        return {};
    }
    jstring s = (jstring)env->CallStaticObjectMethod(bridge, midData, w);
    env->DeleteLocalRef(w);
    if (Clear(env) || !s) return {};
    const char* c = env->GetStringUTFChars(s, nullptr);
    std::string out = c ? c : "";
    if (c) env->ReleaseStringUTFChars(s, c);
    env->DeleteLocalRef(s);
    return out;
}

std::wstring Wide(const std::string& s) {
    int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), nullptr, 0);
    std::wstring w(n, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), w.data(), n);
    return w;
}

void Send(const nlohmann::json& cmd);

void Pick(const char* what, const core::Item& it, int n) { Send({{"op", "f"}, {"id", what}, {"item", it.id}, {"amount", n}}); }

void PutList(const char* page, const char* action, const char* icon, const char* rowIcon, int max, bool guarded, const char* empty,
             std::vector<core::Item> items, std::vector<std::string> cats, std::function<void(const core::Item&, int)> run) {
    model.lists.erase(std::remove_if(model.lists.begin(), model.lists.end(), [page](const core::ListPage& l) { return l.page == page; }), model.lists.end());
    core::ListPage lp;
    lp.page = page;
    lp.action = action;
    lp.icon = icon;
    lp.rowIcon = rowIcon;
    lp.maxAmount = max;
    lp.guarded = guarded;
    lp.empty = empty;
    lp.items = std::move(items);
    lp.categories = std::move(cats);
    lp.run = std::move(run);
    model.lists.push_back(std::move(lp));
}

void LoadItems() {
    nlohmann::json j = nlohmann::json::parse(JavaData("items"), nullptr, false);
    if (!j.is_object()) return;
    std::vector<core::Item> items, blocks;
    std::vector<std::string> cats;
    auto c = j.find("cats");
    if (c != j.end() && c->is_array())
        for (const auto& x : *c)
            if (x.is_string()) cats.push_back(x.get<std::string>());
    core::Item air;
    air.id = "minecraft:air";
    air.name = "Air";
    air.category = "Special";
    blocks.push_back(air);
    auto list = j.find("items");
    if (list != j.end() && list->is_array())
        for (const auto& x : *list) {
            if (!x.is_object()) continue;
            core::Item it;
            it.id = x.value("id", "");
            it.name = x.value("name", "");
            it.category = x.value("cat", "");
            if (it.id.empty()) continue;
            if (x.value("block", false)) {
                core::Item b = it;
                b.category = "Blocks";
                blocks.push_back(std::move(b));
            }
            items.push_back(std::move(it));
        }
    model.items = items;
    model.categories = cats;
    model.spawn = [](const core::Item& it, int n) { Pick("item_add", it, n); };
    PutList("item_spawner", "Drop in front of me", ICON_PACKAGE, nullptr, 64, true, "No items found", items, cats,
            [](const core::Item& it, int n) { Pick("item_spawn", it, n); });
    std::vector<core::Item> findable(blocks.begin() + 1, blocks.end());
    PutList("list_search", "Find this", ICON_SEARCH, ICON_BOX, 1, false, "No blocks found", std::move(findable), {"Blocks"},
            [](const core::Item& it, int n) { Pick("find_pick_set", it, n); });
    blocks[0].desc = "Clears the box";
    PutList("list_worldedit", "Fill the box", ICON_CHECK, ICON_BOX, 1, false, "No blocks found", blocks, {"Special", "Blocks"},
            [](const core::Item& it, int n) { Pick("we_pick_fill", it, n); });
    blocks[0].desc = "Paints nothing: the brush removes blocks";
    PutList("list_brush", "Brush with this", ICON_CHECK, ICON_BOX, 1, false, "No blocks found", std::move(blocks), {"Special", "Blocks"},
            [](const core::Item& it, int n) {
                if (core::Feature* f = model.find("brush_use_held"); f && f->on) core::SetFeature(model, *f, false);
                Pick("brush_pick_set", it, n);
            });
}

void LoadBuilds() {
    nlohmann::json j = nlohmann::json::parse(JavaData("builds"), nullptr, false);
    if (!j.is_object()) return;
    std::vector<core::Item> items;
    std::vector<std::string> cats;
    auto list = j.find("builds");
    if (list != j.end() && list->is_array())
        for (const auto& x : *list) {
            if (!x.is_object()) continue;
            core::Item it;
            it.id = x.value("id", "");
            it.name = x.value("name", "");
            it.category = x.value("cat", "My builds");
            it.desc = x.value("desc", "");
            if (it.id.empty()) continue;
            if (std::find(cats.begin(), cats.end(), it.category) == cats.end()) cats.push_back(it.category);
            items.push_back(std::move(it));
        }
    PutList("list_schematics", "Show the ghost", ICON_EYE, ICON_HOUSE, 1, false, "No builds found. Put files in My builds folder, then press Load my builds",
            std::move(items), std::move(cats), [](const core::Item& it, int n) { Pick("schematic_show", it, n); });
}

void AtlasReady(const ui::Atlas& a, unsigned int tex) {
    model.icons.clear();
    for (const auto& [key, r] : a.rects) {
        std::string id = key;
        size_t t = id.find('~');
        if (t != std::string::npos) {
            id[t] = ':';
            std::replace(id.begin(), id.end(), '+', '/');
        }
        model.icons[id] = {r.u0, r.v0, r.u1, r.v1};
    }
    model.iconTexture = (uint64_t)tex;
}

void DrawHud() {
    if (!hud.on) return;
    core::Feature* show = model.find("schematic_hud");
    if (show && !show->on) return;
    ImDrawList* dl = ImGui::GetBackgroundDrawList();
    ImFont* font = ImGui::GetFont();
    float k = std::clamp(ImGui::GetIO().DisplaySize.y / 1080.0f, 0.8f, 2.0f);
    float fs = 15.0f * k, row = 22.0f * k, pad = 10.0f * k, w = 270.0f * k;
    size_t rows = std::min<size_t>(hud.needs.size(), 10);
    std::vector<std::pair<std::string, ImU32>> notes;
    if (hud.wrong) notes.push_back({std::to_string(hud.wrong) + " wrong", IM_COL32(255, 90, 90, 255)});
    if (hud.turned) notes.push_back({std::to_string(hud.turned) + " facing the wrong way", IM_COL32(255, 175, 60, 255)});
    if (hud.extra) notes.push_back({std::to_string(hud.extra) + " in the way", IM_COL32(255, 120, 225, 255)});
    int kinds = std::max(hud.kinds, (int)hud.needs.size());
    if (kinds > (int)rows) notes.insert(notes.begin(), {"and " + std::to_string(kinds - (int)rows) + " more kinds", IM_COL32(200, 200, 200, 220)});
    if (!hud.hint.empty()) notes.push_back({hud.hint, IM_COL32(255, 235, 130, 255)});
    float tall = 0;
    std::vector<float> high;
    for (const auto& n : notes) {
        float t = font->CalcTextSizeA(fs * 0.93f, FLT_MAX, w - pad * 2, n.first.c_str()).y + 4.0f * k;
        high.push_back(t);
        tall += t;
    }
    float all = pad * 2 + row * 2 + 12.0f * k + rows * row + tall;
    ImVec2 p(18.0f * k, std::floor(ImGui::GetIO().DisplaySize.y * 0.24f));
    dl->AddRectFilled(p, ImVec2(p.x + w, p.y + all), IM_COL32(12, 14, 18, 175), 4.0f * k);
    float x = p.x + pad, y = p.y + pad;
    dl->PushClipRect(p, ImVec2(p.x + w, p.y + all), true);
    dl->AddText(font, fs * 1.07f, ImVec2(x, y), IM_COL32(255, 255, 255, 250), hud.name.c_str());
    y += row;
    int pct = hud.total ? (int)(hud.done * 100 / hud.total) : 0;
    std::string line = std::to_string(hud.done) + " / " + std::to_string(hud.total) + " blocks, " + std::to_string(pct) + "%";
    if (hud.layer > 0) line += ", layer " + std::to_string(hud.layer);
    dl->AddText(font, fs * 0.93f, ImVec2(x, y), IM_COL32(205, 210, 215, 240), line.c_str());
    y += row;
    dl->AddRectFilled(ImVec2(x, y), ImVec2(p.x + w - pad, y + 5.0f * k), IM_COL32(255, 255, 255, 40));
    dl->AddRectFilled(ImVec2(x, y), ImVec2(x + (w - pad * 2) * (hud.total ? (float)hud.done / hud.total : 0.0f), y + 5.0f * k), IM_COL32(95, 215, 125, 255));
    y += 12.0f * k;
    for (size_t i = 0; i < rows; ++i) {
        const mc::Need& n = hud.needs[i];
        float pic = 18.0f * k;
        auto ic = model.iconTexture ? model.icons.find(n.item) : model.icons.end();
        if (ic != model.icons.end())
            dl->AddImage((ImTextureID)model.iconTexture, ImVec2(x, y), ImVec2(x + pic, y + pic), ImVec2(ic->second[0], ic->second[1]),
                         ImVec2(ic->second[2], ic->second[3]));
        bool enough = n.have >= n.need;
        std::string amount = std::to_string(n.have) + " / " + std::to_string(n.need);
        float aw = font->CalcTextSizeA(fs * 0.93f, FLT_MAX, 0.0f, amount.c_str()).x;
        dl->PushClipRect(ImVec2(x, y), ImVec2(p.x + w - pad * 1.6f - aw, y + row), true);
        dl->AddText(font, fs * 0.93f, ImVec2(x + pic + 6.0f * k, y + 1.0f * k), IM_COL32(235, 235, 235, 240), n.name.c_str());
        dl->PopClipRect();
        dl->AddText(font, fs * 0.93f, ImVec2(p.x + w - pad - aw, y + 1.0f * k), enough ? IM_COL32(120, 225, 145, 255) : IM_COL32(255, 160, 120, 255),
                    amount.c_str());
        y += row;
    }
    for (size_t i = 0; i < notes.size(); ++i) {
        dl->AddText(font, fs * 0.93f, ImVec2(x, y), notes[i].second, notes[i].first.c_str(), nullptr, w - pad * 2);
        y += high[i];
    }
    dl->PopClipRect();
}

ImU32 Col(uint32_t rgba) { return IM_COL32((rgba >> 24) & 255, (rgba >> 16) & 255, (rgba >> 8) & 255, rgba & 255); }

void DrawMarks() {
    std::vector<world3d::Label> labels;
    std::vector<world3d::Dot> dots;
    if (!world3d::Marks(labels, dots)) return;
    ImDrawList* dl = ImGui::GetBackgroundDrawList();
    ImFont* font = ImGui::GetFont();
    ImVec2 ds = ImGui::GetIO().DisplaySize;
    float k = std::clamp(ds.y / 1080.0f, 0.8f, 2.0f);
    for (const world3d::Label& l : labels) {
        float fs = 14.0f * k * std::clamp(l.scale, 0.5f, 3.0f);
        ImVec2 ts = font->CalcTextSizeA(fs, FLT_MAX, 0.0f, l.text.c_str());
        ImVec2 p(std::floor(l.u * ds.x - ts.x * 0.5f), std::floor(l.v * ds.y - ts.y));
        float pad = 4.0f * k;
        dl->AddRectFilled(ImVec2(p.x - pad, p.y - pad * 0.6f), ImVec2(p.x + ts.x + pad, p.y + ts.y + pad * 0.6f), IM_COL32(10, 12, 16, 150), 3.0f * k);
        dl->AddText(font, fs, p, Col(l.rgba), l.text.c_str());
    }
    bool radar = false;
    for (const world3d::Dot& d : dots)
        if (d.kind == 0) radar = true;
    if (!radar) return;
    float r = 80.0f * k, m = 18.0f * k;
    ImVec2 c(ds.x - m - r, m + r + 40.0f * k);
    dl->AddCircleFilled(c, r, IM_COL32(12, 14, 18, 170), 64);
    dl->AddCircle(c, r, IM_COL32(255, 255, 255, 60), 64, 1.5f * k);
    dl->AddLine(ImVec2(c.x - r, c.y), ImVec2(c.x + r, c.y), IM_COL32(255, 255, 255, 25), 1.0f);
    dl->AddLine(ImVec2(c.x, c.y - r), ImVec2(c.x, c.y + r), IM_COL32(255, 255, 255, 25), 1.0f);
    for (const world3d::Dot& d : dots) {
        if (d.kind == 0) continue;
        float x = d.x, y = d.y, len = std::sqrt(x * x + y * y);
        if (len > 1.0f) {
            x /= len;
            y /= len;
        }
        ImVec2 p(c.x + x * (r - 4.0f * k), c.y - y * (r - 4.0f * k));
        dl->AddCircleFilled(p, (d.kind == 1 ? 4.0f : 3.0f) * k, Col(d.rgba), 12);
    }
    float a = 7.0f * k;
    dl->AddTriangleFilled(ImVec2(c.x, c.y - a), ImVec2(c.x - a * 0.7f, c.y + a * 0.7f), ImVec2(c.x + a * 0.7f, c.y + a * 0.7f), IM_COL32(255, 255, 255, 230));
}

void OwnFrame(bool linked, const mc::Live& st) {
    const mc::Own& o = st.own;
    hud = linked && o.present ? o.hud : mc::Hud();
    if (!linked || !o.present) return;
    if (o.ready && !ownSynced) {
        ownSynced = true;
        Send(mc::SyncCommand(model, restored));
        restored.clear();
    }
    if (noteSeen < 0 || o.noteSeq < noteSeen) noteSeen = o.noteSeq;
    if (o.noteSeq > noteSeen) {
        long long fresh = std::min<long long>(o.noteSeq - noteSeen, (long long)o.notes.size());
        for (size_t i = o.notes.size() - (size_t)fresh; i < o.notes.size(); ++i) menu->Notify(o.notes[i], ICON_INFO);
        noteSeen = o.noteSeq;
    }
    if (o.items != itemsGen) {
        itemsGen = o.items;
        LoadItems();
    }
    if (o.builds != buildsGen) {
        buildsGen = o.builds;
        LoadBuilds();
    }
    if (!o.picDir.empty() && (o.pics != picsGen || o.picDir != picDir)) {
        picsGen = o.pics;
        picDir = o.picDir;
        overlay::LoadAtlas(Wide(picDir));
    }
}

void Send(const nlohmann::json& cmd) {
    JNIEnv* env = Env();
    if (!env) return;
    std::string text = cmd.dump(-1, ' ', true);
    jstring s = env->NewStringUTF(text.c_str());
    if (!s) {
        Clear(env);
        return;
    }
    env->CallStaticVoidMethod(bridge, midCommand, s);
    Clear(env);
    env->DeleteLocalRef(s);
}

bool GameGrabbed() {
    JNIEnv* env = Env();
    if (!env) return true;
    jboolean b = env->CallStaticBooleanMethod(bridge, midGrabbed);
    if (Clear(env)) return true;
    return b == JNI_TRUE;
}

void Capture(bool want) {
    JNIEnv* env = Env();
    if (!env) return;
    if (want) {
        jboolean b = env->CallStaticBooleanMethod(bridge, midRelease);
        grabbedBefore = !Clear(env) && b == JNI_TRUE;
    } else if (grabbedBefore) {
        env->CallStaticVoidMethod(bridge, midGrab);
        Clear(env);
        grabbedBefore = false;
    }
}

void LoadSettingsFile() {
    std::string note = core::LoadSettingsChecked(model);
    if (note.empty()) return;
    settingsNote = note;
    LOG("%s", note.c_str());
}

void Frame() {
    if (unloaded) return;
    ULONGLONG now = GetTickCount64();
    if (!greeted) {
        greeted = true;
        menu->Notify(std::string("Fathom loaded. Press ") + core::KeyName(model.keyOpen) + " while playing to open it", ICON_HEART_PULSE);
    }
    if (menu->open && !settingsNote.empty()) {
        menu->Inform("Settings reset", settingsNote);
        settingsNote.clear();
    }
    if (now - lastState >= 250) {
        lastState = now;
        mc::Live st;
        bool linked = mc::ParseLive(JavaState(), st);
        auto hold = [&](const std::string& id) {
            if (sliders.count(id)) return true;
            auto it = pending.find(id);
            if (it == pending.end()) return false;
            if (now - it->second > 800) {
                pending.erase(it);
                return false;
            }
            return true;
        };
        mc::ApplyLive(model, linked, st, hold, gotoHint);
        for (core::Feature& f : model.features)
            if (!linked) f.missing = "Fathom could not reach the game";
        OwnFrame(linked, st);
        menu->status = !linked ? "Not connected" : st.world ? "In a world" : "Not in a world";
        menu->statusGood = linked && st.world;
    }
    for (auto it = sliders.begin(); it != sliders.end();) {
        if (now - it->second < 300) {
            ++it;
            continue;
        }
        if (core::Feature* f = model.find(it->first)) {
            nlohmann::json cmd = mc::SliderCommand(*f);
            if (!cmd.is_null() && f->available) {
                Send(cmd);
                pending[f->id] = now;
            }
        }
        it = sliders.erase(it);
    }
    DrawMarks();
    DrawHud();
    menu->Frame();
    model.menuOpen = menu->open;
    if (model.requestUnload) {
        model.requestUnload = false;
        unloaded = true;
        menu->open = false;
        if (grabbedBefore) Capture(false);
        core::SaveSettings(model);
        overlay::Stop();
        return;
    }
    if (now - lastSave >= 1000) {
        lastSave = now;
        std::string text = core::SettingsText(model);
        if (text != lastText) {
            core::SaveSettings(model);
            lastText = text;
        }
    }
}

bool Setup(JNIEnv* env, jclass cls, jstring jdir) {
    const jchar* chars = env->GetStringChars(jdir, nullptr);
    if (!chars) return false;
    dir.assign((const wchar_t*)chars, (size_t)env->GetStringLength(jdir));
    env->ReleaseStringChars(jdir, chars);
    midState = env->GetStaticMethodID(cls, "state", "()Ljava/lang/String;");
    midCommand = env->GetStaticMethodID(cls, "command", "(Ljava/lang/String;)V");
    midRelease = env->GetStaticMethodID(cls, "releaseMouse", "()Z");
    midGrab = env->GetStaticMethodID(cls, "grabMouse", "()V");
    midGrabbed = env->GetStaticMethodID(cls, "grabbed", "()Z");
    if (Clear(env) || !midState || !midCommand || !midRelease || !midGrab || !midGrabbed) return false;
    midData = env->GetStaticMethodID(cls, "data", "(Ljava/lang/String;)Ljava/lang/String;");
    if (Clear(env)) midData = nullptr;
    bridge = (jclass)env->NewGlobalRef(cls);
    env->GetJavaVM(&vm);
    slog::Open(dir + L"\\menu-log.txt");
    LOG("Fathom menu for Minecraft starting");

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.LogFilename = nullptr;
    io.ConfigFlags |= ImGuiConfigFlags_NoMouseCursorChange;
    ui::LoadFonts();

    mc::BuildFeatures(model);
    model.settingsPath = Narrow(dir + L"\\menu-settings.json");
    model.openFolder = [] { ShellExecuteW(nullptr, L"open", dir.c_str(), nullptr, nullptr, SW_SHOWNORMAL); };
    for (core::Feature& f : model.features) {
        f.available = false;
        f.apply = [](core::Feature& f) {
            ULONGLONG t = GetTickCount64();
            if (f.kind == core::Kind::Slider) {
                sliders[f.id] = t;
                return;
            }
            nlohmann::json cmd = mc::Command(f);
            if (cmd.is_null()) return;
            Send(cmd);
            if (f.kind == core::Kind::Toggle) pending[f.id] = t;
        };
    }
    model.allOff = [](bool on) {
        ULONGLONG t = GetTickCount64();
        Send({{"op", "alloff"}, {"on", on}});
        model.unselected = on;
        pending["alloff"] = t;
        if (!on && model.inWorld) model.heldCount = 0;
        for (core::Feature& f : model.features) {
            if (!f.counts || f.kind != core::Kind::Toggle) continue;
            if (!on) {
                pending.erase(f.id);
            } else if (f.on) {
                f.on = false;
                pending[f.id] = t;
            }
        }
    };
    model.clearAll = [] {
        ULONGLONG t = GetTickCount64();
        Send({{"op", "clearall"}});
        model.unselected = false;
        model.heldCount = 0;
        pending["alloff"] = t;
        for (core::Feature& f : model.features) {
            if (!f.counts || f.kind != core::Kind::Toggle || !f.on) continue;
            f.on = false;
            pending[f.id] = t;
        }
    };
    if (core::Feature* f = model.find("b_goto")) gotoHint = f->hint;
    LoadSettingsFile();
    for (const core::Feature& f : model.features)
        if (mc::IsModule(f.id) && f.kind == core::Kind::Toggle && f.counts && f.keep && f.on) restored.push_back(f.id);
    lastText = core::SettingsText(model);
    menu = std::make_unique<ui::Menu>(model);
    menu->SyncFromModel();
    menu->open = false;
    if (!model.tabs.empty()) menu->tab = model.tabs.front();

    if (MH_Initialize() != MH_OK) {
        LOG("hooks could not start");
        return false;
    }
    overlay::Callbacks cb;
    cb.frame = [] { Frame(); };
    cb.wantsInput = [] { return !unloaded && menu && menu->open && menu->focused; };
    cb.keysAllowed = [] { return (menu && menu->open) || GameGrabbed(); };
    cb.eatKey = [](int vk) { return !unloaded && model.keyOpen && vk == overlay::VirtualKeyFor(model.keyOpen); };
    cb.capture = [](bool want) { Capture(want); };
    cb.atlasReady = [](const ui::Atlas& a, unsigned int tex) { AtlasReady(a, tex); };
    cb.logoReady = [](unsigned int tex) { model.logoTexture = tex; };
    return overlay::Start(cb);
}

}

extern "C" JNIEXPORT jboolean JNICALL Java_fathom_mc_Overlay_start(JNIEnv* env, jclass cls, jstring jdir) {
    static bool started = false;
    if (started) return JNI_TRUE;
    started = true;
    bool ok = false;
    try {
        ok = Setup(env, cls, jdir);
    } catch (...) {
        ok = false;
    }
    if (!ok) LOG("the Fathom menu could not start");
    return ok ? JNI_TRUE : JNI_FALSE;
}

extern "C" JNIEXPORT jboolean JNICALL Java_fathom_mc_Overlay_rendering(JNIEnv*, jclass) {
    return overlay::Rendering() ? JNI_TRUE : JNI_FALSE;
}
