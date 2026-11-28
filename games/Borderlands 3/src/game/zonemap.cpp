#include "game/internal.h"
#include "ingame/log.h"
#include "ingame/overlay.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <future>

namespace bl3 {

namespace {

const int kPx = 2048;
const float kRoom = 1.04f;
const float kAbove = 200.0f;
const float kFar = 65000.0f;
const int kReach = 4;
const uint8_t kBaseColor = 7, kSceneDepth = 4, kOrtho = 1, kHalfFloat = 5, kShowOnly = 2, kMovable = 2, kNoCollision = 0;
const char* kAloneOnly = "The map of this area is drawn when you play alone. Your map pictures are under All maps at the top right";
const char* kNotLoaded = "The game has not loaded the map of this area yet. Open the game's own map once, then open this page again";
const char* kNoMap = "The game has no map of this area. Your map pictures are under All maps at the top right";
const char* kPhotoWords = "Press Scan this area for a picture of the map";

enum class Phase { Idle, Drawing, Shown, Failed };

enum Told { kToldAlone = 1, kToldLoad = 2, kToldNone = 4 };

struct Point {
    float x = 0, y = 0;
};

struct Shape {
    std::vector<void*> meshes;
    ue::FVector lo, hi;
};

struct Rig {
    std::vector<void*> actors;
    void* cam = nullptr;
    void* comp = nullptr;
    void* rt = nullptr;
};

struct Result {
    std::vector<uint8_t> rgba;
    bool ok = false;
    std::string why;
    int flip = 0;
    float score[4] = {};
    int points = 0;
    float share = 0;
    bool shaded = false;
    bool fromDepth = false;
    double seconds = 0;
};

struct Area {
    ue::FWeak world;
    std::string name;
    Phase phase = Phase::Idle;
    double nextTry = 0;
    int tries = 0;
    int told = 0;
    bool waitLogged = false;
    bool pathTried = false;
    float topX = 0, leftY = 0, span = 0;
    std::future<Result> job;
} area;

std::vector<std::future<Result>> stale;
int serial = 0;
bool ready = false;
bool gridTried = false;
ue::FWeak grid;

std::wstring Dir() { return Folder() + L"\\areamap"; }

void Sweep() {
    if (Folder().empty()) return;
    std::error_code ec;
    std::filesystem::path dir(Dir());
    if (!std::filesystem::is_directory(dir, ec)) return;
    std::vector<std::filesystem::path> files;
    for (auto it = std::filesystem::directory_iterator(dir, ec); !ec && it != std::filesystem::directory_iterator(); it.increment(ec))
        if (it->path().extension() == L".hdr") files.push_back(it->path());
    for (const auto& f : files) std::filesystem::remove(f, ec);
    std::filesystem::remove(dir, ec);
}

bool MakeDir() {
    std::error_code ec;
    std::filesystem::path dir(Dir());
    std::filesystem::create_directories(dir, ec);
    return std::filesystem::is_directory(dir, ec);
}

bool SameWorld(const ue::FWeak& a, const ue::FWeak& b) {
    return a.index == b.index && a.ptr == b.ptr && (a.serial == b.serial || !a.serial || !b.serial);
}

void Tell(int what, const char* text) {
    if (area.told & what) return;
    area.told |= what;
    Note(text);
}

void Hide() {
    bool mine = area.phase == Phase::Shown && !MapPhotoShown();
    if (mine) overlay::ClearMapImage();
    WithModel([&](core::Model& m) {
        m.mapWords.photos = kPhotoWords;
        if (!mine) return;
        m.mapMinX = m.mapMinY = m.mapMaxX = m.mapMaxY = 0;
        m.mapPhotos = 0;
        m.mapTexture = 0;
    });
}

void Retire() {
    if (area.job.valid()) stale.push_back(std::move(area.job));
}

void Reap(bool wait) {
    for (auto it = stale.begin(); it != stale.end();) {
        if (wait) it->wait();
        if (it->wait_for(std::chrono::seconds(0)) != std::future_status::ready) {
            ++it;
            continue;
        }
        try {
            it->get();
        } catch (...) {
        }
        it = stale.erase(it);
    }
}

void Reset() {
    Hide();
    Retire();
    area = Area{};
    area.world = ue::MakeWeak(st.world);
}

void Fail(const std::string& why, int what, const char* text) {
    LOG("area map: %s: %s", area.name.empty() ? "this area" : area.name.c_str(), why.c_str());
    area.phase = Phase::Failed;
    Tell(what, text);
}

bool Finite(const ue::FVector& v) {
    return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z) && std::fabs(v.x) < 2.0e7f && std::fabs(v.y) < 2.0e7f &&
           std::fabs(v.z) < 2.0e7f;
}

void* MeshData(void* zone) {
    ue::Call c(zone, "GetZoneMapMeshData");
    void* md = c.Run() ? c.Get<void*>("ReturnValue") : nullptr;
    if (ue::Alive(md)) return md;
    if (area.pathTried) return nullptr;
    area.pathTried = true;
    ue::Prop p = ue::FindProp(ue::ClassOf(zone), "ZoneMapMeshAssetReference");
    if (!p) return nullptr;
    std::string path = ue::NameToString(ue::At<ue::FName>(zone, p.offset));
    if (path.empty() || path == "None" || path.find('.') == std::string::npos) return nullptr;
    md = ue::FindObject(path);
    return ue::Alive(md) ? md : nullptr;
}

std::string FindShape(void* zone, Shape& s) {
    void* md = MeshData(zone);
    if (!md) return "wait";
    void* entry = Cls("ZoneMapMeshListEntry");
    ue::Prop lp = ue::FindProp(ue::ClassOf(md), "ZoneMapMeshs");
    ue::Prop mp = entry ? ue::FindProp(entry, "ZoneMapMesh") : ue::Prop{};
    int size = entry ? ue::StructSize(entry) : 0;
    if (!lp || !mp || size <= 0) return "the map data has no shapes";
    auto list = ue::Read<ue::TArray<uint8_t>>(md, lp);
    for (int i = 0; list.data && i < list.num && i < 64; ++i) {
        void* mesh = ue::At<void*>(list.data + (size_t)i * size, mp.offset);
        if (!ue::Alive(mesh)) continue;
        ue::Call b(mesh, "GetBoundingBox");
        uint8_t box[0x1c] = {};
        if (!b.Run() || !b.GetRaw("ReturnValue", box, (int)sizeof(box)) || !box[0x18]) continue;
        ue::FVector lo, hi;
        std::memcpy(&lo, box, sizeof(lo));
        std::memcpy(&hi, box + 12, sizeof(hi));
        if (!Finite(lo) || !Finite(hi) || hi.x - lo.x < 100.0f || hi.y - lo.y < 100.0f || hi.z < lo.z) continue;
        if (s.meshes.empty()) {
            s.lo = lo;
            s.hi = hi;
        } else {
            s.lo = {std::min(s.lo.x, lo.x), std::min(s.lo.y, lo.y), std::min(s.lo.z, lo.z)};
            s.hi = {std::max(s.hi.x, hi.x), std::max(s.hi.y, hi.y), std::max(s.hi.z, hi.z)};
        }
        s.meshes.push_back(mesh);
    }
    if (s.meshes.empty()) return "the map data has no shapes (" + std::to_string(list.num) + " entries)";
    if (s.hi.x - s.lo.x > 2.0e6f || s.hi.y - s.lo.y > 2.0e6f) return "the map is too big";
    return "";
}

void* GridMaterial() {
    void* m = ue::WeakGet(grid);
    if (m || gridTried) return m;
    gridTried = true;
    for (const char* path : {"/Engine/EngineMaterials/WorldGridMaterial.WorldGridMaterial", "/Engine/EngineMaterials/DefaultMaterial.DefaultMaterial"}) {
        m = ue::FindObject(path);
        if (ue::Alive(m)) {
            grid = ue::MakeWeak(m);
            return m;
        }
    }
    LOG("area map: no plain material found, the map shapes keep their own look");
    return nullptr;
}

void Drop(Rig& r) {
    for (void* a : r.actors) DestroyActor(a);
    DestroyActor(r.cam);
    if (ue::Alive(r.rt)) {
        ue::Call rel(Lib("KismetRenderingLibrary"), "ReleaseRenderTarget2D");
        rel.Set<void*>("TextureRenderTarget", r.rt);
        rel.Run();
    }
    r = Rig{};
}

bool Build(Rig& r, const Shape& s, const ue::FVector& at, float span, std::string& why) {
    void* mat = GridMaterial();
    for (void* mesh : s.meshes) {
        void* a = SpawnActor("/Script/Engine.StaticMeshActor", ue::FVector{0.0f, 0.0f, 0.0f}, 0.0f);
        if (!a) {
            why = "the map shape could not be placed";
            return false;
        }
        r.actors.push_back(a);
        ue::Call mob(a, "SetMobility");
        mob.Set<uint8_t>("InMobility", kMovable);
        mob.Run();
        void* comp = ue::Ptr(a, "StaticMeshComponent");
        if (!comp) {
            why = "the map shape has no mesh slot";
            return false;
        }
        ue::Call col(comp, "SetCollisionEnabled");
        col.Set<uint8_t>("NewType", kNoCollision);
        col.Run();
        ue::Call set(comp, "SetStaticMesh");
        set.Set<void*>("NewMesh", mesh);
        if (!set.Run() || !set.GetBool("ReturnValue")) {
            why = "the map shape could not be loaded";
            return false;
        }
        if (!mat) continue;
        ue::Call n(comp, "GetNumMaterials");
        int count = n.Run() ? n.Get<int32_t>("ReturnValue") : 0;
        for (int i = 0; i < count && i < 64; ++i) {
            ue::Call sm(comp, "SetMaterial");
            sm.Set<int32_t>("ElementIndex", i).Set<void*>("Material", mat);
            sm.Run();
        }
    }
    r.cam = SpawnActor("/Script/Engine.SceneCapture2D", at, 0.0f);
    r.comp = r.cam ? ue::Ptr(r.cam, "CaptureComponent2D") : nullptr;
    if (r.comp) {
        ue::Call mk(Lib("KismetRenderingLibrary"), "CreateRenderTarget2D");
        mk.Set<void*>("WorldContextObject", st.world).Set<int32_t>("Width", kPx).Set<int32_t>("Height", kPx).Set<uint8_t>("Format", kHalfFloat);
        void* made = mk.Run() ? mk.Get<void*>("ReturnValue") : nullptr;
        if (ue::Alive(made)) r.rt = made;
    }
    if (!r.comp || !r.rt) {
        why = "the map camera could not be set up";
        return false;
    }
    void* cls = ue::ClassOf(r.comp);
    ue::Write<void*>(r.comp, ue::FindProp(cls, "TextureTarget"), r.rt);
    ue::Write<uint8_t>(r.comp, ue::FindProp(cls, "ProjectionType"), kOrtho);
    ue::SetFloat(r.comp, "OrthoWidth", span);
    ue::SetBool(r.comp, "bCaptureEveryFrame", false);
    ue::SetBool(r.comp, "bCaptureOnMovement", false);
    ue::Write<uint8_t>(r.comp, ue::FindProp(cls, "PrimitiveRenderMode"), kShowOnly);
    for (void* a : r.actors) {
        ue::Call show(r.comp, "ShowOnlyActorComponents");
        show.Set<void*>("InActor", a);
        show.Run();
    }
    ue::Call mv(r.cam, "K2_SetActorLocationAndRotation");
    mv.Set("NewLocation", at).Set("NewRotation", ue::FRotator{-90.0f, 0.0f, 0.0f}).SetBool("bSweep", false).SetBool("bTeleport", true);
    if (!mv.Run()) {
        why = "the map camera could not be moved";
        return false;
    }
    return true;
}

bool Snap(Rig& r, uint8_t source, const std::wstring& name) {
    void* lib = Lib("KismetRenderingLibrary");
    ue::Write<uint8_t>(r.comp, ue::FindProp(ue::ClassOf(r.comp), "CaptureSource"), source);
    ue::Call clear(lib, "ClearRenderTarget2D");
    clear.Set<void*>("WorldContextObject", st.world).Set<void*>("TextureRenderTarget", r.rt).Set("ClearColor", ue::FLinearColor{0, 0, 0, 0});
    clear.Run();
    if (!ue::Call(r.comp, "CaptureScene").Run()) return false;
    std::filesystem::path file(Dir() + L"\\" + name);
    std::error_code ec;
    std::filesystem::remove(file, ec);
    ue::Call exp(lib, "ExportRenderTarget");
    exp.Set<void*>("WorldContextObject", st.world).Set<void*>("TextureRenderTarget", r.rt);
    exp.SetString("FilePath", Dir()).SetString("FileName", name);
    if (!exp.Run()) return false;
    ec.clear();
    uintmax_t size = std::filesystem::file_size(file, ec);
    return !ec && size > 0;
}

std::vector<Point> Points() {
    std::vector<Point> out;
    WithModel([&](core::Model& m) {
        for (const core::Marker& k : m.markers)
            if (k.type == core::MarkerType::Base || k.type == core::MarkerType::Place || k.type == core::MarkerType::DataBox ||
                k.type == core::MarkerType::Player)
                out.push_back({k.x, k.y});
    });
    return out;
}

Result Develop(const std::wstring& baseFile, const std::wstring& depthFile, const std::vector<Point>& points, float topX, float leftY, float span) {
    auto start = std::chrono::steady_clock::now();
    Result r;
    try {
        std::vector<float> base, depth;
        int bw = 0, bh = 0, dw = 0, dh = 0;
        bool haveBase = ReadHdrPlane(baseFile, base, bw, bh, true);
        bool haveDepth = !depthFile.empty() && ReadHdrPlane(depthFile, depth, dw, dh, false);
        std::error_code ec;
        std::filesystem::remove(std::filesystem::path(baseFile), ec);
        if (!depthFile.empty()) std::filesystem::remove(std::filesystem::path(depthFile), ec);
        if (!haveBase || bw != kPx || bh != kPx) {
            r.why = "the saved map picture could not be read";
            return r;
        }
        if (!haveDepth || dw != kPx || dh != kPx) depth.clear();
        const int n = kPx * kPx;
        std::vector<uint8_t> mask((size_t)n, 0);
        int on = 0;
        for (int i = 0; i < n; ++i)
            if (base[i] > 0.004f) {
                mask[i] = 1;
                ++on;
            }
        std::vector<float>().swap(base);
        if (on < n / 1000 && !depth.empty()) {
            on = 0;
            for (int i = 0; i < n; ++i) {
                mask[i] = depth[i] > 1.0f && depth[i] < kFar ? 1 : 0;
                on += mask[i];
            }
            r.fromDepth = true;
        }
        r.share = (float)on / (float)n;
        if (on < n / 1000) {
            r.why = "the map picture came out empty";
            return r;
        }

        auto hit = [&](float col, float row) {
            int cx = (int)std::floor(col), cy = (int)std::floor(row);
            for (int dy = -kReach; dy <= kReach; ++dy)
                for (int dx = -kReach; dx <= kReach; ++dx) {
                    int px = cx + dx, py = cy + dy;
                    if (px >= 0 && py >= 0 && px < kPx && py < kPx && mask[(size_t)py * kPx + px]) return true;
                }
            return false;
        };
        int hits[4] = {};
        for (const Point& p : points) {
            float wx = -p.y * 100.0f, wy = p.x * 100.0f;
            float col = (wy - leftY) / span * (float)kPx, row = (topX - wx) / span * (float)kPx;
            if (!(col >= 0.0f && row >= 0.0f && col < (float)kPx && row < (float)kPx)) continue;
            ++r.points;
            for (int f = 0; f < 4; ++f) {
                float c = (f & 1) ? (float)kPx - 1.0f - col : col, w = (f & 2) ? (float)kPx - 1.0f - row : row;
                if (hit(c, w)) ++hits[f];
            }
        }
        int best = 0;
        for (int f = 0; f < 4; ++f) {
            r.score[f] = r.points ? (float)hits[f] / (float)r.points : 0.0f;
            if (r.score[f] > r.score[best]) best = f;
        }
        if (r.points >= 6 && best != 0 && r.score[best] >= 0.6f && r.score[best] >= r.score[0] + 0.15f) r.flip = best;
        if (r.points >= 6 && r.score[r.flip] < 0.25f) {
            r.why = "the map does not line up with the places of this area";
            return r;
        }

        float lo = 0, hi = 0;
        if (!depth.empty()) {
            std::vector<float> sample;
            int valid = 0;
            for (int i = 0; i < n; ++i) {
                float d = depth[i];
                if (!mask[i] || !(d > 1.0f && d < kFar)) {
                    depth[i] = -1.0f;
                    continue;
                }
                ++valid;
                if ((i & 7) == 0) sample.push_back(d);
            }
            if (valid > on / 4 && sample.size() > 16) {
                size_t a = sample.size() * 2 / 100, b = sample.size() * 98 / 100;
                std::nth_element(sample.begin(), sample.begin() + (ptrdiff_t)a, sample.end());
                lo = sample[a];
                std::nth_element(sample.begin(), sample.begin() + (ptrdiff_t)b, sample.end());
                hi = sample[b];
                r.shaded = hi - lo > 100.0f;
            }
        }

        static const uint8_t low[3] = {14, 52, 98}, high[3] = {50, 134, 206}, ledge[3] = {112, 188, 246}, rim[3] = {152, 216, 255};
        r.rgba.assign((size_t)n * 4, 0);
        for (int y = 0; y < kPx; ++y)
            for (int x = 0; x < kPx; ++x) {
                int i = y * kPx + x;
                if (!mask[i]) continue;
                bool edge = x == 0 || y == 0 || x == kPx - 1 || y == kPx - 1 || !mask[i - 1] || !mask[i + 1] || !mask[i - kPx] || !mask[i + kPx];
                bool line = false;
                float t = 0.55f;
                if (r.shaded && depth[i] > 0.0f) {
                    float d = depth[i];
                    t = 1.0f - std::clamp((d - lo) / (hi - lo), 0.0f, 1.0f);
                    auto drop = [&](int j) {
                        float e = depth[j];
                        return e > 0.0f && e - d > std::max(250.0f, 0.012f * e);
                    };
                    line = (x > 0 && drop(i - 1)) || (x < kPx - 1 && drop(i + 1)) || (y > 0 && drop(i - kPx)) || (y < kPx - 1 && drop(i + kPx));
                }
                uint8_t* o = &r.rgba[(size_t)i * 4];
                if (edge) {
                    std::memcpy(o, rim, 3);
                    o[3] = 255;
                } else if (line) {
                    std::memcpy(o, ledge, 3);
                    o[3] = 240;
                } else {
                    for (int k = 0; k < 3; ++k) o[k] = (uint8_t)std::lround(low[k] + (high[k] - low[k]) * t);
                    o[3] = 226;
                }
            }

        if (r.flip & 1)
            for (int y = 0; y < kPx; ++y) {
                uint8_t* row = &r.rgba[(size_t)y * kPx * 4];
                for (int x = 0; x < kPx / 2; ++x) std::swap_ranges(row + (size_t)x * 4, row + (size_t)x * 4 + 4, row + (size_t)(kPx - 1 - x) * 4);
            }
        if (r.flip & 2)
            for (int y = 0; y < kPx / 2; ++y)
                std::swap_ranges(r.rgba.begin() + (ptrdiff_t)y * kPx * 4, r.rgba.begin() + (ptrdiff_t)(y + 1) * kPx * 4,
                                 r.rgba.begin() + (ptrdiff_t)(kPx - 1 - y) * kPx * 4);
        r.ok = true;
    } catch (...) {
        r = Result{};
        r.why = "the map picture could not be made";
    }
    r.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    return r;
}

void Publish(Result& r) {
    float minX = area.leftY / 100.0f, maxX = (area.leftY + area.span) / 100.0f;
    float minY = -area.topX / 100.0f, maxY = (area.span - area.topX) / 100.0f;
    std::string label = (area.name.empty() ? std::string("Map of this area") : "Map of " + area.name) + "  \xc2\xb7  your map pictures are under All maps";
    overlay::ClearMapImage();
    WithModel([&](core::Model& m) {
        m.mapMinX = minX;
        m.mapMinY = minY;
        m.mapMaxX = maxX;
        m.mapMaxY = maxY;
        m.mapPhotos = 0;
        m.mapTexture = 0;
        m.mapWords.photos = label;
    });
    overlay::SetMapImage(std::move(r.rgba), kPx, kPx);
    area.phase = Phase::Shown;
}

void Finish(Result& r) {
    if (!r.ok) {
        Fail(r.why, kToldNone, kNoMap);
        return;
    }
    static const char* flips[] = {"as captured", "mirrored left to right", "mirrored top to bottom", "turned around"};
    LOG("area map: %s drawn in %.2f s, %.0f%% of the picture is map%s, %s, %s, places on the map: %.0f%% (other ways %.0f%% %.0f%% %.0f%%, %d places)",
        area.name.c_str(), r.seconds, r.share * 100.0f, r.fromDepth ? " (from height)" : "", r.shaded ? "with heights" : "flat", flips[r.flip],
        r.score[0] * 100.0f, r.score[1] * 100.0f, r.score[2] * 100.0f, r.score[3] * 100.0f, r.points);
    if (MapPhotoShown()) {
        area.phase = Phase::Failed;
        return;
    }
    Publish(r);
}

void Try() {
    ++area.tries;
    area.nextTry = st.time + 3.0;
    std::vector<Point> points = Points();
    if (points.size() < 6 && area.tries == 1) {
        area.nextTry = st.time + 1.0;
        return;
    }
    void* zone = ZoneMapHere();
    if (!zone) {
        if (area.tries >= 5) Fail("no map data for this level", kToldNone, kNoMap);
        return;
    }
    area.name = ZoneMapTitle(zone);
    Shape s;
    std::string why = FindShape(zone, s);
    if (why == "wait") {
        if (!area.waitLogged) {
            area.waitLogged = true;
            LOG("area map: the map of %s is not loaded yet", area.name.empty() ? "this area" : area.name.c_str());
        }
        if (area.tries >= 3) Tell(kToldLoad, kNotLoaded);
        return;
    }
    if (!why.empty()) {
        Fail(why, kToldNone, kNoMap);
        return;
    }
    void* me = st.vehicle ? st.vehicle : st.pawn;
    ue::FVector at = Location(me);
    float gx = (s.hi.x - s.lo.x) * 0.15f + 2000.0f, gy = (s.hi.y - s.lo.y) * 0.15f + 2000.0f;
    if (!(at.x > s.lo.x - gx && at.x < s.hi.x + gx && at.y > s.lo.y - gy && at.y < s.hi.y + gy)) {
        char buf[200];
        std::snprintf(buf, sizeof(buf), "the map is not lined up with the world (you are at %.0f %.0f, the map covers %.0f to %.0f, %.0f to %.0f)", at.x,
                      at.y, s.lo.x, s.hi.x, s.lo.y, s.hi.y);
        Fail(buf, kToldNone, kNoMap);
        return;
    }
    if (!MakeDir()) {
        Fail("the map folder could not be made", kToldNone, kNoMap);
        return;
    }
    float span = std::max(s.hi.x - s.lo.x, s.hi.y - s.lo.y) * kRoom;
    ue::FVector cam{(s.lo.x + s.hi.x) * 0.5f, (s.lo.y + s.hi.y) * 0.5f, s.hi.z + kAbove};
    LOG("area map: %s, %d map shapes, %.0f x %.0f m, %.0f m high, %d places to check", area.name.c_str(), (int)s.meshes.size(),
        (s.hi.y - s.lo.y) / 100.0f, (s.hi.x - s.lo.x) / 100.0f, (s.hi.z - s.lo.z) / 100.0f, (int)points.size());
    ++serial;
    std::wstring flatName = L"area_" + std::to_wstring(serial) + L"_flat.hdr", heightName = L"area_" + std::to_wstring(serial) + L"_height.hdr";
    Rig r;
    std::string fail;
    bool ok = Build(r, s, cam, span, fail);
    bool heights = false;
    if (ok) {
        ok = Snap(r, kBaseColor, flatName);
        if (!ok) fail = "the map picture could not be saved";
        else heights = Snap(r, kSceneDepth, heightName);
    }
    Drop(r);
    if (!ok) {
        Sweep();
        Fail(fail, kToldNone, kNoMap);
        return;
    }
    if (!heights) LOG("area map: no height picture, the map is drawn flat");
    area.topX = cam.x + span * 0.5f;
    area.leftY = cam.y - span * 0.5f;
    area.span = span;
    std::wstring flatFile = Dir() + L"\\" + flatName, heightFile = heights ? Dir() + L"\\" + heightName : std::wstring();
    float topX = area.topX, leftY = area.leftY;
    area.job = std::async(std::launch::async, [flatFile, heightFile, points, topX, leftY, span] { return Develop(flatFile, heightFile, points, topX, leftY, span); });
    area.phase = Phase::Drawing;
}

}

void ZonemapInit() {
    ready = HasFunc("ZoneMapData", "GetZoneMapMeshData") && Has("ZoneMapMeshData", "ZoneMapMeshs") && Has("ZoneMapMeshListEntry", "ZoneMapMesh") &&
            HasFunc("StaticMesh", "GetBoundingBox") && Has("StaticMeshActor", "StaticMeshComponent") && HasFunc("StaticMeshActor", "SetMobility") &&
            HasFunc("StaticMeshComponent", "SetStaticMesh") && HasFunc("PrimitiveComponent", "SetCollisionEnabled") &&
            HasFunc("SceneCaptureComponent", "ShowOnlyActorComponents") && Has("SceneCaptureComponent", "PrimitiveRenderMode") &&
            Has("SceneCaptureComponent2D", "CaptureSource") && Has("SceneCaptureComponent2D", "OrthoWidth") &&
            HasFunc("KismetRenderingLibrary", "CreateRenderTarget2D") && HasFunc("KismetRenderingLibrary", "ExportRenderTarget") &&
            HasFunc("GameplayStatics", "BeginDeferredActorSpawnFromClass") && !Folder().empty();
    if (!ready) {
        LOG("area maps are not available in this version of the game");
        return;
    }
    Sweep();
}

void ZonemapTick() {
    if (!ready) return;
    Reap(false);
    if (!SameWorld(ue::MakeWeak(st.world), area.world)) Reset();
    if (area.phase == Phase::Drawing) {
        if (area.job.wait_for(std::chrono::seconds(0)) != std::future_status::ready) return;
        Result r;
        try {
            r = area.job.get();
        } catch (...) {
            r = Result{};
            r.why = "the map picture could not be made";
        }
        Finish(r);
        return;
    }
    if (area.phase != Phase::Idle || !st.mapVisible) return;
    if (!st.alone) {
        Tell(kToldAlone, kAloneOnly);
        return;
    }
    if (MapPhotoShown() || MapshotBusy() || st.time < area.nextTry) return;
    Try();
}

void ZonemapOff() {
    if (!ready) return;
    Reap(false);
    if (!SameWorld(ue::MakeWeak(st.world), area.world)) {
        if (area.world.ptr || area.job.valid()) Reset();
        else area.world = ue::MakeWeak(st.world);
    }
    if (st.inWorld && st.mapVisible && !st.canCheat && area.phase == Phase::Idle) Tell(kToldAlone, kAloneOnly);
}

void ZonemapStop() {
    if (!ready) return;
    ready = false;
    Hide();
    Retire();
    Reap(true);
    area = Area{};
    Sweep();
}

}
