#include "map/mapdata.h"
#include "map/archive.h"
#include "map/cr2w.h"
#include "map/pins.h"
#include <windows.h>
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <map>
#include <unordered_map>

namespace cpmap {

namespace {

const char* kEnt = "base\\entities\\cameras\\3dmap\\3dmap_view.ent";
const char* kSoup = "base\\entities\\cameras\\3dmap\\3dmap_triangle_soup.mesh";

struct M4 {
    double r[3][3] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}};
    double t[3] = {0, 0, 0};
};

M4 Mul(const M4& a, const M4& b) {
    M4 o;
    for (int i = 0; i < 3; ++i) {
        for (int j = 0; j < 3; ++j) o.r[i][j] = a.r[i][0] * b.r[0][j] + a.r[i][1] * b.r[1][j] + a.r[i][2] * b.r[2][j];
        o.t[i] = a.r[i][0] * b.t[0] + a.r[i][1] * b.t[1] + a.r[i][2] * b.t[2] + a.t[i];
    }
    return o;
}

void Apply(const M4& m, double x, double y, double z, double& ox, double& oy, double& oz) {
    ox = m.r[0][0] * x + m.r[0][1] * y + m.r[0][2] * z + m.t[0];
    oy = m.r[1][0] * x + m.r[1][1] * y + m.r[1][2] * z + m.t[1];
    oz = m.r[2][0] * x + m.r[2][1] * y + m.r[2][2] * z + m.t[2];
}

void QuatRot(double i, double j, double k, double r, double out[3][3]) {
    double n = std::sqrt(i * i + j * j + k * k + r * r);
    if (n < 1e-12) {
        i = j = k = 0;
        r = 1;
    } else {
        i /= n;
        j /= n;
        k /= n;
        r /= n;
    }
    out[0][0] = 1 - 2 * (j * j + k * k);
    out[0][1] = 2 * (i * j - k * r);
    out[0][2] = 2 * (i * k + j * r);
    out[1][0] = 2 * (i * j + k * r);
    out[1][1] = 1 - 2 * (i * i + k * k);
    out[1][2] = 2 * (j * k - i * r);
    out[2][0] = 2 * (i * k - j * r);
    out[2][1] = 2 * (j * k + i * r);
    out[2][2] = 1 - 2 * (i * i + j * j);
}

M4 LocalMatrix(const Node& comp) {
    M4 m;
    const Node* lt = comp.Get("localTransform");
    if (!lt) return m;
    const Node& p = (*lt)["Position"];
    const double fix = 1.0 / 131072.0;
    m.t[0] = p["x"].Num("Bits", 0) * fix;
    m.t[1] = p["y"].Num("Bits", 0) * fix;
    m.t[2] = p["z"].Num("Bits", 0) * fix;
    const Node& q = (*lt)["Orientation"];
    QuatRot(q.Num("i", 0), q.Num("j", 0), q.Num("k", 0), q.Num("r", 1), m.r);
    return m;
}

std::wstring ContentDir() {
    wchar_t path[MAX_PATH * 2] = {};
    GetModuleFileNameW(nullptr, path, MAX_PATH * 2);
    std::wstring p(path);
    std::wstring exeName = p.substr(p.find_last_of(L"\\/") + 1);
    std::transform(exeName.begin(), exeName.end(), exeName.begin(), ::towlower);
    if (exeName == L"cyberpunk2077.exe") {
        p = p.substr(0, p.find_last_of(L"\\/"));
        p = p.substr(0, p.find_last_of(L"\\/"));
        p = p.substr(0, p.find_last_of(L"\\/"));
        return p + L"\\archive\\pc\\content";
    }
    return L"C:\\Program Files (x86)\\Steam\\steamapps\\common\\Cyberpunk 2077\\archive\\pc\\content";
}

std::vector<std::wstring> ArchiveNames(const std::wstring& dir) {
    std::vector<std::wstring> out;
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW((dir + L"\\*.archive").c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) return out;
    do {
        std::wstring n = fd.cFileName;
        std::wstring low = n;
        std::transform(low.begin(), low.end(), low.begin(), ::towlower);
        if (low.find(L"audio") == 0 || low.find(L"_voice") != std::wstring::npos || low.find(L"video") != std::wstring::npos) continue;
        if (low.find(L"lang_") == 0 && low.find(L"_text.archive") == std::wstring::npos) continue;
        out.push_back(n);
    } while (FindNextFileW(h, &fd));
    FindClose(h);
    std::sort(out.begin(), out.end());
    return out;
}

struct Comp {
    size_t chunk = 0;
    std::string cls;
};

class MapEntity {
public:
    bool Load(Archives& ar, std::string& why) {
        if (!ar.Read(kEnt, res)) {
            why = "the 3D map entity was not found";
            return false;
        }
        if (!file.Parse(res.main.data(), res.main.size())) {
            why = "the 3D map entity could not be read";
            return false;
        }
        const Node& root = file.Chunk(0);
        int64_t bi = 0;
        const Node* cd = root.Get("compiledData");
        if (cd && cd->t == Node::T::Buffer) bi = cd->i;
        if (bi < 0 || (size_t)bi >= res.buffers.size()) {
            why = "the 3D map entity has no compiled data";
            return false;
        }
        if (!pkg.Parse(res.buffers[(size_t)bi].data(), res.buffers[(size_t)bi].size())) {
            why = "the 3D map entity's data could not be read";
            return false;
        }
        for (size_t i = 0; i < pkg.ChunkCount(); ++i) {
            const std::string& cls = pkg.ChunkClass(i);
            bool comp = (cls.rfind("ent", 0) == 0 && cls.size() > 9 && cls.compare(cls.size() - 9, 9, "Component") == 0) ||
                        cls == "gameStaticTriggerAreaComponent";
            if (!comp) continue;
            const Node& p = pkg.Chunk(i);
            std::string name = p.Str("name");
            if (!name.empty()) comps[name] = {i, cls};
        }
        return !comps.empty();
    }

    M4 World(const std::string& name, int depth = 0) {
        auto c = cache.find(name);
        if (c != cache.end()) return c->second;
        auto it = comps.find(name);
        if (it == comps.end()) return M4();
        const Node& p = pkg.Chunk(it->second.chunk);
        M4 m = LocalMatrix(p);
        const Node* pt = p.Get("parentTransform");
        if (pt && pt->t == Node::T::Handle && pt->i >= 0 && depth < 32) {
            const Node& b = pkg.Chunk((size_t)pt->i);
            std::string bn = b.Str("bindName");
            if (!bn.empty() && bn != name && comps.count(bn)) m = Mul(World(bn, depth + 1), m);
        }
        cache[name] = m;
        return m;
    }

    Resource res;
    CR2W file;
    Package pkg;
    std::map<std::string, Comp> comps;
    std::map<std::string, M4> cache;
};

int PackBytes(const std::string& t, int& count, int& kind) {
    struct P {
        const char* n;
        int bytes, count, kind;
    };
    static const P list[] = {{"PT_Float1", 4, 1, 0},  {"PT_Float2", 4, 2, 0},  {"PT_Float3", 4, 3, 0},   {"PT_Float4", 4, 4, 0},
                             {"PT_Float16_2", 2, 2, 1}, {"PT_Float16_4", 2, 4, 1}, {"PT_Short4N", 2, 4, 2}, {"PT_Short2", 2, 2, 3},
                             {"PT_Short4", 2, 4, 3},  {"PT_UShort4N", 2, 4, 4}, {"PT_UByte4N", 1, 4, 5}, {"PT_UByte4", 1, 4, 6},
                             {"PT_Color", 1, 4, 6},   {"PT_Dec4", 4, 1, 7},    {"PT_UInt1", 4, 1, 7}};
    for (const P& p : list)
        if (t == p.n) {
            count = p.count;
            kind = p.kind;
            return p.bytes;
        }
    count = 0;
    kind = -1;
    return 0;
}

struct MeshPart {
    std::vector<float> pos;
    std::vector<uint32_t> idx;
};

bool DecodeMesh(Archives& ar, const std::string& path, std::vector<MeshPart>& parts) {
    Resource r;
    if (!ar.Read(path, r)) return false;
    CR2W f;
    if (!f.Parse(r.main.data(), r.main.size())) return false;
    const Node& root = f.Chunk(0);
    const Node* bh = root.Get("renderResourceBlob");
    if (!bh || bh->t != Node::T::Handle || bh->i < 0) return false;
    const Node& blob = f.Chunk((size_t)bh->i);
    const Node& hdr = blob["header"];
    const Node* rb = blob.Get("renderBuffer");
    if (!rb || rb->t != Node::T::Buffer || rb->i < 0 || (size_t)rb->i >= r.buffers.size()) return false;
    const std::vector<uint8_t>& buf = r.buffers[(size_t)rb->i];
    const Node& qs = hdr["quantizationScale"];
    const Node& qo = hdr["quantizationOffset"];
    double sx = qs.Num("X", 1), sy = qs.Num("Y", 1), sz = qs.Num("Z", 1);
    double ox = qo.Num("X", 0), oy = qo.Num("Y", 0), oz = qo.Num("Z", 0);
    size_t ibo = (size_t)hdr.Int("indexBufferOffset", 0);
    const Node* infos = hdr.Get("renderChunkInfos");
    if (!infos) return false;
    for (const Node& ch : infos->list) {
        int64_t lod = ch.Int("lodMask", 1);
        if (!(lod & 1)) continue;
        const Node& cv = ch["chunkVertices"];
        const Node& vl = cv["vertexLayout"];
        const Node* strides = vl.Get("slotStrides");
        const Node* offs = cv.Get("byteOffsets");
        const Node* elems = vl.Get("elements");
        if (!strides || !offs || !elems) continue;
        size_t nv = (size_t)ch.Int("numVertices", 0), ni = (size_t)ch.Int("numIndices", 0);
        if (nv == 0 || ni < 3) continue;
        std::map<int64_t, int> soff;
        MeshPart part;
        bool got = false;
        for (const Node& el : elems->list) {
            std::string t = el.Str("type");
            if (t.empty()) t = "PT_Float1";
            if (t == "PT_Invalid") break;
            int64_t s = el.Int("streamIndex", 0);
            int cnt = 0, kind = 0;
            int bytes = PackBytes(t, cnt, kind);
            if (bytes == 0) break;
            int esz = bytes * cnt;
            int o = soff[s];
            std::string usage = el.Str("usage");
            std::string stype = el.Str("streamType");
            if (!got && usage == "PS_Position" && (stype.empty() || stype == "ST_PerVertex") && (size_t)s < strides->list.size() &&
                (size_t)s < offs->list.size()) {
                size_t stride = (size_t)strides->list[(size_t)s].Num(0.0);
                size_t base = (size_t)offs->list[(size_t)s].Num(0.0);
                size_t read = kind == 2 ? 6 : kind == 0 && cnt >= 3 ? 12 : 0;
                if (stride == 0 || (size_t)o + read > stride || base > buf.size() || nv > (buf.size() - base) / stride) break;
                part.pos.resize(nv * 3);
                for (size_t v = 0; v < nv; ++v) {
                    const uint8_t* p = buf.data() + base + v * stride + o;
                    double x = 0, y = 0, z = 0;
                    if (kind == 2) {
                        int16_t q[3];
                        std::memcpy(q, p, 6);
                        x = q[0] / 32767.0 * sx + ox;
                        y = q[1] / 32767.0 * sy + oy;
                        z = q[2] / 32767.0 * sz + oz;
                    } else if (kind == 0 && cnt >= 3) {
                        float fq[3];
                        std::memcpy(fq, p, 12);
                        x = fq[0];
                        y = fq[1];
                        z = fq[2];
                    }
                    part.pos[v * 3] = (float)x;
                    part.pos[v * 3 + 1] = (float)y;
                    part.pos[v * 3 + 2] = (float)z;
                }
                got = true;
            }
            soff[s] = o + esz;
        }
        if (!got) continue;
        const Node& ic = ch["chunkIndices"];
        size_t te = (size_t)ic.Int("teOffset", 0);
        bool u16 = ic.Str("pe") == "IBCT_IndexUShort";
        size_t at = ibo + te;
        size_t isz = u16 ? 2 : 4;
        if (at < ibo || at > buf.size() || ni > (buf.size() - at) / isz) continue;
        part.idx.resize(ni);
        for (size_t i = 0; i < ni; ++i) {
            if (u16) {
                uint16_t v;
                std::memcpy(&v, buf.data() + at + i * 2, 2);
                part.idx[i] = v;
            } else {
                uint32_t v;
                std::memcpy(&v, buf.data() + at + i * 4, 4);
                part.idx[i] = v;
            }
            if (part.idx[i] >= nv) part.idx[i] = 0;
        }
        parts.push_back(std::move(part));
    }
    return !parts.empty();
}

struct Tri3 {
    float x[3], y[3], z[3];
};

enum Layer { Terrain, Cliffs, Water, RoadBorders, Roads, Metro, Landmarks, LayerCount };

Layer LayerOf(const std::string& path) {
    std::string p = path;
    std::transform(p.begin(), p.end(), p.begin(), ::tolower);
    if (p.find("3dmap_terrain") != std::string::npos) return Terrain;
    if (p.find("3dmap_cliffs") != std::string::npos) return Cliffs;
    if (p.find("3dmap_water") != std::string::npos) return Water;
    if (p.find("3dmap_roads_borders") != std::string::npos) return RoadBorders;
    if (p.find("3dmap_roads") != std::string::npos) return Roads;
    if (p.find("3dmap_metro") != std::string::npos) return Metro;
    return Landmarks;
}

struct Box {
    double cx, cy, cz;
    double ax, ay, bx, by;
    double top;
};

std::map<std::string, std::map<std::string, Node>> MaterialParams(const Resource& soupRes, CR2W& soup) {
    std::map<std::string, std::map<std::string, Node>> out;
    const Node& root = soup.Chunk(0);
    const Node& lmb = root["localMaterialBuffer"];
    const Node* raw = lmb.Get("rawData");
    const Node* heads = lmb.Get("rawDataHeaders");
    const Node* entries = root.Get("materialEntries");
    if (!raw || !heads || !entries || raw->t != Node::T::Buffer || raw->i < 0 || (size_t)raw->i >= soupRes.buffers.size()) return out;
    const std::vector<uint8_t>& buf = soupRes.buffers[(size_t)raw->i];
    for (size_t k = 0; k < heads->list.size() && k < entries->list.size(); ++k) {
        size_t off = (size_t)heads->list[k].Int("offset", 0), sz = (size_t)heads->list[k].Int("size", 0);
        if (off > buf.size() || sz > buf.size() - off || sz < 40) continue;
        std::string name = entries->list[k].Str("name");
        CR2W sub;
        if (!sub.Parse(buf.data() + off, sz)) continue;
        sub.Chunk(0);
        auto tail = sub.ChunkTail(0);
        const uint8_t* d = sub.Data();
        size_t t0 = tail.first, t1 = tail.second;
        if (t0 + 4 > t1) continue;
        uint32_t n = 0;
        std::memcpy(&n, d + t0, 4);
        size_t p = t0 + 4;
        std::map<std::string, Node> params;
        for (uint32_t i = 0; i < n && p + 8 <= t1; ++i) {
            uint32_t psz = 0;
            uint16_t ni = 0, ti = 0;
            std::memcpy(&psz, d + p, 4);
            std::memcpy(&ni, d + p + 4, 2);
            std::memcpy(&ti, d + p + 6, 2);
            if (psz < 8 || p + psz > t1) break;
            Node v;
            size_t vo = p + 8;
            if (ni < sub.NameCount() && ti < sub.NameCount() && sub.ReadValue(sub.NameAt(ti), vo, p + psz, v))
                params[sub.NameAt(ni)] = std::move(v);
            p += psz;
        }
        out[name] = std::move(params);
    }
    return out;
}

double NodeVec(const Node& n, const char* axis, double def) { return n.Num(axis, def); }

bool BuildingBoxes(Archives& ar, MapEntity& ent, std::vector<Box>& boxes, std::string& note, const std::atomic<bool>* cancel) {
    Resource soupRes;
    if (!ar.Read(kSoup, soupRes)) return false;
    CR2W soup;
    if (!soup.Parse(soupRes.main.data(), soupRes.main.size())) return false;
    auto mats = MaterialParams(soupRes, soup);
    int used = 0;
    for (auto& [name, comp] : ent.comps) {
        if (cancel && cancel->load()) return false;
        const Node& p = ent.pkg.Chunk(comp.chunk);
        const Node* mesh = p.Get("mesh");
        if (!mesh || mesh->t != Node::T::Ref) continue;
        std::string path = mesh->s;
        std::transform(path.begin(), path.end(), path.begin(), ::tolower);
        if (path.find("triangle_soup.mesh") == std::string::npos) continue;
        std::string app = p.Str("meshAppearance");
        auto mit = mats.find(app);
        if (mit == mats.end()) continue;
        auto& prm = mit->second;
        auto tex = prm.find("WorldPosTex");
        if (tex == prm.end() || tex->second.s.empty()) continue;
        double hv = prm.count("PointCloudTextureHeight") ? prm["PointCloudTextureHeight"].Num(0.0) : 0.0;
        int H = hv >= 1.0 && hv < 2147483648.0 ? (int)hv : 0;
        double cube = prm.count("CubeSize") ? prm["CubeSize"].Num(1.0) : 1.0;
        const Node& tmin = prm["TransMin"];
        const Node& tmax = prm["TransMax"];
        double mn[3] = {NodeVec(tmin, "X", 0), NodeVec(tmin, "Y", 0), NodeVec(tmin, "Z", 0)};
        double mx[3] = {NodeVec(tmax, "X", 1), NodeVec(tmax, "Y", 1), NodeVec(tmax, "Z", 1)};
        Resource tr;
        if (!ar.Read(tex->second.s, tr) || tr.buffers.empty()) continue;
        CR2W tf;
        if (!tf.Parse(tr.main.data(), tr.main.size())) continue;
        const Node& troot = tf.Chunk(0);
        int w = (int)troot.Int("width", 0), h = (int)troot.Int("height", 0);
        if (w <= 0 || h <= 0 || H <= 0 || H > w / 3 || tr.buffers[0].size() / 8 / (size_t)w < (size_t)h) continue;
        const uint16_t* px = (const uint16_t*)tr.buffers[0].data();
        M4 M = ent.World(name);
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < H; ++x) {
                const uint16_t* P = px + ((size_t)y * w + x) * 4;
                if (P[3] < 32768) continue;
                const uint16_t* R = px + ((size_t)y * w + x + H) * 4;
                const uint16_t* S = px + ((size_t)y * w + x + 2 * H) * 4;
                double lx = mn[0] + P[0] / 65535.0 * (mx[0] - mn[0]);
                double ly = mn[1] + P[1] / 65535.0 * (mx[1] - mn[1]);
                double lz = mn[2] + P[2] / 65535.0 * (mx[2] - mn[2]);
                double qi = R[0] / 65535.0 * 2 - 1, qj = R[1] / 65535.0 * 2 - 1, qk = R[2] / 65535.0 * 2 - 1, qr = R[3] / 65535.0 * 2 - 1;
                double sxv = S[0] / 65535.0 * cube, syv = S[1] / 65535.0 * cube, szv = S[2] / 65535.0 * cube;
                double rot[3][3];
                QuatRot(qi, qj, qk, qr, rot);
                M4 L;
                for (int a = 0; a < 3; ++a)
                    for (int b = 0; b < 3; ++b) L.r[a][b] = rot[a][b];
                M4 W = Mul(M, L);
                double cx, cy, cz;
                Apply(M, lx, ly, lz, cx, cy, cz);
                Box b;
                b.cx = cx;
                b.cy = cy;
                b.cz = cz;
                b.ax = W.r[0][0] * sxv * 0.5;
                b.ay = W.r[1][0] * sxv * 0.5;
                b.bx = W.r[0][1] * syv * 0.5;
                b.by = W.r[1][1] * syv * 0.5;
                b.top = cz + std::fabs(W.r[2][2]) * szv * 0.5 + std::fabs(W.r[2][0]) * sxv * 0.5 + std::fabs(W.r[2][1]) * syv * 0.5;
                boxes.push_back(b);
            }
        ++used;
    }
    note = std::to_string(boxes.size()) + " buildings from " + std::to_string(used) + " districts";
    return !boxes.empty();
}

uint32_t TerrainColor(const Tri3& t) {
    double ux = t.x[1] - t.x[0], uy = t.y[1] - t.y[0], uz = t.z[1] - t.z[0];
    double vx = t.x[2] - t.x[0], vy = t.y[2] - t.y[0], vz = t.z[2] - t.z[0];
    double nx = uy * vz - uz * vy, ny = uz * vx - ux * vz, nz = ux * vy - uy * vx;
    double l = std::sqrt(nx * nx + ny * ny + nz * nz);
    if (l < 1e-9) return Rgba(24, 31, 70);
    nx /= l;
    ny /= l;
    nz /= l;
    if (nz < 0) {
        nx = -nx;
        ny = -ny;
        nz = -nz;
    }
    double lx = -0.45, ly = 0.45, lz = 0.77;
    double d = nx * lx + ny * ly + nz * lz;
    double k = std::clamp(0.55 + 0.6 * d, 0.55, 1.25);
    double hz = (t.z[0] + t.z[1] + t.z[2]) / 3.0;
    double lift = std::clamp(hz / 400.0, 0.0, 1.0);
    uint32_t base = Mix(Rgba(22, 29, 66), Rgba(40, 48, 92), (float)lift);
    return Shade(base, (float)k);
}

uint32_t LayerColor(Layer l) {
    switch (l) {
    case Cliffs: return Rgba(30, 37, 78);
    case Water: return Rgba(36, 48, 110);
    case RoadBorders: return Rgba(38, 74, 160);
    case Roads: return Rgba(70, 118, 236);
    case Metro: return Rgba(126, 160, 255);
    case Landmarks: return Rgba(214, 78, 84);
    default: return Rgba(24, 31, 70);
    }
}

uint32_t BuildingColor(double height) {
    float t = (float)std::clamp(height / 180.0, 0.0, 1.0);
    return Mix(Rgba(176, 58, 70), Rgba(255, 112, 112), t);
}

void AddTri(Scene& s, const Tri3& t, uint32_t c, bool depth = false) {
    Tri o;
    for (int k = 0; k < 3; ++k) {
        o.x[k] = t.x[k];
        o.y[k] = -t.y[k];
    }
    o.color = c;
    if (depth) {
        o.depth = (int32_t)s.depthZ.size();
        s.depthZ.push_back(t.z[0]);
        s.depthZ.push_back(t.z[1]);
        s.depthZ.push_back(t.z[2]);
    }
    s.tris.push_back(o);
}

void Rasterize(HeightGrid& g, std::vector<float>& field, const Tri3& t) {
    double ax = (t.x[0] - g.minX) / g.cell, ay = (t.y[0] - g.minY) / g.cell;
    double bx = (t.x[1] - g.minX) / g.cell, by = (t.y[1] - g.minY) / g.cell;
    double cx = (t.x[2] - g.minX) / g.cell, cy = (t.y[2] - g.minY) / g.cell;
    int x0 = std::max(0, (int)std::floor(std::min({ax, bx, cx}))), x1 = std::min(g.w - 1, (int)std::ceil(std::max({ax, bx, cx})));
    int y0 = std::max(0, (int)std::floor(std::min({ay, by, cy}))), y1 = std::min(g.h - 1, (int)std::ceil(std::max({ay, by, cy})));
    double den = (by - cy) * (ax - cx) + (cx - bx) * (ay - cy);
    if (std::fabs(den) < 1e-12) return;
    for (int y = y0; y <= y1; ++y)
        for (int x = x0; x <= x1; ++x) {
            double px = x + 0.5, py = y + 0.5;
            double w0 = ((by - cy) * (px - cx) + (cx - bx) * (py - cy)) / den;
            double w1 = ((cy - ay) * (px - cx) + (ax - cx) * (py - cy)) / den;
            double w2 = 1 - w0 - w1;
            if (w0 < -0.02 || w1 < -0.02 || w2 < -0.02) continue;
            float z = (float)(w0 * t.z[0] + w1 * t.z[1] + w2 * t.z[2]);
            float& cur = field[(size_t)y * g.w + x];
            if (std::isnan(cur) || z > cur) cur = z;
        }
}

void BoxTris(const Box& b, Tri3 out[2], double inset = 0) {
    double la = std::sqrt(b.ax * b.ax + b.ay * b.ay), lb = std::sqrt(b.bx * b.bx + b.by * b.by);
    double ka = la > inset * 2 ? (la - inset) / la : 0.5, kb = lb > inset * 2 ? (lb - inset) / lb : 0.5;
    double ax = b.ax * ka, ay = b.ay * ka, bx = b.bx * kb, by = b.by * kb;
    double c[4][2] = {{b.cx - ax - bx, b.cy - ay - by}, {b.cx + ax - bx, b.cy + ay - by}, {b.cx + ax + bx, b.cy + ay + by}, {b.cx - ax + bx, b.cy - ay + by}};
    int idx[2][3] = {{0, 1, 2}, {0, 2, 3}};
    for (int t = 0; t < 2; ++t)
        for (int k = 0; k < 3; ++k) {
            out[t].x[k] = (float)c[idx[t][k]][0];
            out[t].y[k] = (float)c[idx[t][k]][1];
            out[t].z[k] = (float)b.top;
        }
}

bool MainDistrict(const std::string& key, uint32_t& color) {
    struct D {
        const char* key;
        uint32_t color;
    };
    static const D list[] = {{"Watson", Rgba(232, 70, 70)},        {"Westbrook", Rgba(232, 70, 70)},     {"CityCenter", Rgba(236, 226, 96)},
                             {"Heywood", Rgba(110, 220, 120)},     {"SantoDomingo", Rgba(90, 214, 240)}, {"Pacifica", Rgba(232, 70, 70)},
                             {"Dogtown", Rgba(110, 220, 120)},     {"MorroRock", Rgba(90, 214, 240)}};
    for (const D& d : list)
        if (key == d.key) {
            color = d.color;
            return true;
        }
    color = Rgba(255, 255, 255, 70);
    return false;
}

void PolygonCentroid(const std::vector<double>& xs, const std::vector<double>& ys, double& cx, double& cy) {
    double a = 0, sx = 0, sy = 0;
    size_t n = xs.size();
    for (size_t i = 0; i < n; ++i) {
        size_t j = (i + 1) % n;
        double cr = xs[i] * ys[j] - xs[j] * ys[i];
        a += cr;
        sx += (xs[i] + xs[j]) * cr;
        sy += (ys[i] + ys[j]) * cr;
    }
    if (std::fabs(a) < 1e-6) {
        cx = cy = 0;
        for (size_t i = 0; i < n; ++i) {
            cx += xs[i] / n;
            cy += ys[i] / n;
        }
        return;
    }
    cx = sx / (3 * a);
    cy = sy / (3 * a);
}

}

bool DistrictArea::Contains(float x, float y) const {
    bool inside = false;
    size_t n = xs.size();
    for (size_t i = 0, j = n - 1; i < n; j = i++) {
        if ((ys[i] > y) != (ys[j] > y) && x < (xs[j] - xs[i]) * (y - ys[i]) / (ys[j] - ys[i] + 1e-30f) + xs[i]) inside = !inside;
    }
    return inside;
}

bool HeightGrid::Sample(float wx, float wy, float& groundZ, float& topZ) const {
    if (w <= 0 || h <= 0) return false;
    int x = (int)std::floor((wx - minX) / cell), y = (int)std::floor((wy - minY) / cell);
    if (x < 0 || y < 0 || x >= w || y >= h) return false;
    float best = NAN;
    for (int r = 0; r <= 2 && std::isnan(best); ++r)
        for (int dy = -r; dy <= r; ++dy)
            for (int dx = -r; dx <= r; ++dx) {
                int xx = x + dx, yy = y + dy;
                if (xx < 0 || yy < 0 || xx >= w || yy >= h) continue;
                float v = ground[(size_t)yy * w + xx];
                if (!std::isnan(v) && (std::isnan(best) || v > best)) best = v;
            }
    if (std::isnan(best)) return false;
    groundZ = best;
    float t = top.empty() ? NAN : top[(size_t)y * w + x];
    topZ = std::isnan(t) ? best : std::max(t, best);
    return true;
}

std::string OnScreenLocale() {
    std::string out = "en-us";
    wchar_t* local = nullptr;
    size_t len = 0;
    if (_wdupenv_s(&local, &len, L"LOCALAPPDATA") != 0 || !local) return out;
    std::wstring path = std::wstring(local) + L"\\CD Projekt Red\\Cyberpunk 2077\\UserSettings.json";
    free(local);
    std::ifstream f(path, std::ios::binary);
    std::string s((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    size_t k = s.find("\"OnScreen\"");
    size_t v = k == std::string::npos ? std::string::npos : s.find("\"value\"", k);
    if (v == std::string::npos || v - k > 400) return out;
    size_t colon = s.find(':', v);
    size_t q1 = colon == std::string::npos ? std::string::npos : s.find('"', colon);
    size_t q2 = q1 == std::string::npos ? std::string::npos : s.find('"', q1 + 1);
    if (q2 == std::string::npos || q2 - q1 < 3 || q2 - q1 > 12) return out;
    std::string code = s.substr(q1 + 1, q2 - q1 - 1);
    for (char c : code)
        if (!((c >= 'a' && c <= 'z') || c == '-')) return out;
    return code;
}

void LoadText(Archives& ar, World& w) {
    std::string wanted = OnScreenLocale();
    for (const std::string& loc : {wanted, std::string("en-us")}) {
        Resource r;
        if (!ar.Read("base\\localization\\" + loc + "\\onscreens\\onscreens.json", r)) continue;
        CR2W f;
        if (!f.Parse(r.main.data(), r.main.size()) || f.ChunkCount() == 0) continue;
        const Node* root = f.Chunk(0).Get("root");
        if (!root || root->t != Node::T::Handle || root->i < 0 || (size_t)root->i >= f.ChunkCount()) continue;
        const Node* entries = f.Chunk((size_t)root->i).Get("entries");
        if (!entries) continue;
        for (const Node& e : entries->list) {
            std::string t = e.Str("femaleVariant");
            if (t.empty()) t = e.Str("maleVariant");
            if (t.empty()) continue;
            uint64_t key = (uint64_t)e.Int("primaryKey", 0);
            if (key) w.text.emplace(key, t);
            std::string name = e.Str("secondaryKey");
            if (!name.empty()) w.textKeys.emplace(name, t);
        }
        if (w.text.empty() && w.textKeys.empty()) continue;
        auto probe = w.textKeys.find("UI-MappinTypes-FastTravel");
        if (loc != "en-us" && (probe == w.textKeys.end() || !CanDraw(probe->second))) {
            w.text.clear();
            w.textKeys.clear();
            continue;
        }
        w.locale = loc;
        return;
    }
}

bool LoadWorld(World& w, std::string& why, const std::atomic<bool>* cancel) {
    std::wstring dir = ContentDir();
    Archives ar;
    if (!ar.Open(dir, ArchiveNames(dir), why)) return false;
    MapEntity ent;
    if (!ent.Load(ar, why)) return false;
    std::vector<Tri3> layers[LayerCount];
    int meshes = 0;
    for (auto& [name, comp] : ent.comps) {
        if (cancel && cancel->load()) {
            why = "stopped";
            return false;
        }
        const Node& p = ent.pkg.Chunk(comp.chunk);
        const Node* mesh = p.Get("mesh");
        if (!mesh || mesh->t != Node::T::Ref || mesh->s.empty()) continue;
        std::string path = mesh->s;
        std::string low = path;
        std::transform(low.begin(), low.end(), low.begin(), ::tolower);
        if (low.find("triangle_soup.mesh") != std::string::npos || low.find(".w2mesh") != std::string::npos ||
            low.find("mappin_geo") != std::string::npos || low.find("3dmap_coll_") != std::string::npos)
            continue;
        std::vector<MeshPart> parts;
        if (!DecodeMesh(ar, path, parts)) continue;
        M4 M = ent.World(name);
        const Node* vs = p.Get("visualScale");
        double s[3] = {vs ? vs->Num("X", 1) : 1, vs ? vs->Num("Y", 1) : 1, vs ? vs->Num("Z", 1) : 1};
        Layer layer = LayerOf(low);
        for (const MeshPart& part : parts) {
            size_t nv = part.pos.size() / 3;
            std::vector<double> wp(nv * 3);
            for (size_t v = 0; v < nv; ++v)
                Apply(M, part.pos[v * 3] * s[0], part.pos[v * 3 + 1] * s[1], part.pos[v * 3 + 2] * s[2], wp[v * 3], wp[v * 3 + 1],
                      wp[v * 3 + 2]);
            for (size_t i = 0; i + 2 < part.idx.size(); i += 3) {
                Tri3 t;
                for (int k = 0; k < 3; ++k) {
                    size_t v = part.idx[i + k];
                    t.x[k] = (float)wp[v * 3];
                    t.y[k] = (float)wp[v * 3 + 1];
                    t.z[k] = (float)wp[v * 3 + 2];
                }
                layers[layer].push_back(t);
            }
        }
        ++meshes;
    }
    if (layers[Terrain].empty() && layers[Roads].empty()) {
        why = "the 3D map meshes could not be read";
        return false;
    }
    std::vector<Box> boxes;
    std::string boxNote;
    BuildingBoxes(ar, ent, boxes, boxNote, cancel);
    if (cancel && cancel->load()) {
        why = "stopped";
        return false;
    }
    double minX = 1e30, minY = 1e30, maxX = -1e30, maxY = -1e30;
    for (int l : {Terrain, Water, Roads, RoadBorders}) {
        for (const Tri3& t : layers[l])
            for (int k = 0; k < 3; ++k) {
                minX = std::min(minX, (double)t.x[k]);
                maxX = std::max(maxX, (double)t.x[k]);
                minY = std::min(minY, (double)t.y[k]);
                maxY = std::max(maxY, (double)t.y[k]);
            }
    }
    if (maxX <= minX || maxY <= minY) {
        why = "the map has no size";
        return false;
    }
    w.minX = (float)minX;
    w.maxX = (float)maxX;
    w.minY = (float)-maxY;
    w.maxY = (float)-minY;

    Scene& sc = w.scene;
    sc.tris.clear();
    sc.lines.clear();
    sc.background = Rgba(16, 22, 52);
    for (const Tri3& t : layers[Water]) AddTri(sc, t, LayerColor(Water), true);
    for (const Tri3& t : layers[Terrain]) AddTri(sc, t, TerrainColor(t), true);
    for (const Tri3& t : layers[Cliffs]) AddTri(sc, t, Shade(TerrainColor(t), 0.85f), true);
    for (const Tri3& t : layers[RoadBorders]) AddTri(sc, t, LayerColor(RoadBorders));
    for (const Tri3& t : layers[Roads]) AddTri(sc, t, LayerColor(Roads));
    for (const Tri3& t : layers[Metro]) AddTri(sc, t, LayerColor(Metro));
    std::sort(boxes.begin(), boxes.end(), [](const Box& a, const Box& b) { return a.top < b.top; });
    for (const Box& b : boxes) {
        Tri3 tt[2];
        uint32_t c = BuildingColor(b.top);
        BoxTris(b, tt);
        AddTri(sc, tt[0], Shade(c, 0.62f));
        AddTri(sc, tt[1], Shade(c, 0.62f));
        BoxTris(b, tt, 0.7);
        AddTri(sc, tt[0], c);
        AddTri(sc, tt[1], c);
    }
    for (const Tri3& t : layers[Landmarks]) AddTri(sc, t, LayerColor(Landmarks));

    std::vector<Place> places;
    int districtIndex = 0;
    const Node& root = ent.pkg.Chunk(0);
    std::map<std::string, std::string> dmap;
    if (const Node* ds = root.Get("districts"))
        for (const Node& d : ds->list) dmap[d.Str("triggerName")] = d.Str("district");
    double bminX = 1e30, bminY = 1e30, bmaxX = -1e30, bmaxY = -1e30;
    auto grow = [&](double x, double y) {
        bminX = std::min(bminX, x);
        bmaxX = std::max(bmaxX, x);
        bminY = std::min(bminY, y);
        bmaxY = std::max(bmaxY, y);
    };
    for (int l : {Roads, Metro})
        for (const Tri3& t : layers[l])
            for (int k = 0; k < 3; ++k) grow(t.x[k], t.y[k]);
    for (const Box& b : boxes) grow(b.cx, b.cy);
    std::vector<Label> subLabels;
    for (auto& [name, comp] : ent.comps) {
        if (comp.cls != "gameStaticTriggerAreaComponent" || !dmap.count(name)) continue;
        std::string key = dmap[name];
        if (key.find("Worldmap") != std::string::npos || key.find("_NCX") != std::string::npos) continue;
        const Node& p = ent.pkg.Chunk(comp.chunk);
        const Node* ol = p.Get("outline");
        if (!ol || ol->t != Node::T::Handle || ol->i < 0) continue;
        const Node& o = ent.pkg.Chunk((size_t)ol->i);
        const Node* pts = o.Get("points");
        if (!pts || pts->list.size() < 3) continue;
        M4 M = ent.World(name);
        std::vector<double> xs, ys;
        for (const Node& v : pts->list) {
            double x, y, z;
            Apply(M, v.Num("X", 0), v.Num("Y", 0), v.Num("Z", 0), x, y, z);
            xs.push_back(x);
            ys.push_back(y);
            grow(x, y);
        }
        uint32_t col = 0;
        bool main = MainDistrict(key, col);
        for (size_t i = 0; i < xs.size(); ++i) {
            size_t j = (i + 1) % xs.size();
            sc.lines.push_back({(float)xs[i], (float)-ys[i], (float)xs[j], (float)-ys[j], col, main ? 2.0f : 1.0f});
        }
        ++districtIndex;
        double cx = 0, cy = 0;
        PolygonCentroid(xs, ys, cx, cy);
        DistrictArea area;
        area.key = key;
        area.name = DistrictName(key);
        area.main = main;
        for (size_t i = 0; i < xs.size(); ++i) {
            area.xs.push_back((float)xs[i]);
            area.ys.push_back((float)ys[i]);
        }
        area.cx = (float)cx;
        area.cy = (float)cy;
        w.districts.push_back(std::move(area));
        Label lb;
        lb.text = DistrictName(key);
        lb.x = (float)cx;
        lb.y = (float)-cy;
        lb.size = main ? 17.0f : 12.0f;
        lb.color = main ? Rgba(255, 255, 255, 240) : Rgba(220, 226, 255, 200);
        lb.minScale = main ? 0.0f : 0.25f;
        if (main) w.labels.push_back(lb);
        else subLabels.push_back(lb);
        if (key == "Dogtown") continue;
        Place pl;
        pl.kind = PlaceKind::District;
        pl.name = lb.text;
        pl.x = (float)cx;
        pl.y = (float)cy;
        pl.hasZ = false;
        places.push_back(pl);
    }
    for (Label& l : subLabels) w.labels.push_back(std::move(l));
    if (bmaxX > bminX && bmaxY > bminY) {
        const double margin = 900;
        w.minX = (float)std::max(minX, bminX - margin);
        w.maxX = (float)std::min(maxX, bmaxX + margin);
        w.minY = (float)-std::min(maxY, bmaxY + margin);
        w.maxY = (float)-std::max(minY, bminY - margin);
    }
    sc.minX = w.minX;
    sc.minY = w.minY;
    sc.maxX = w.maxX;
    sc.maxY = w.maxY;
    sc.Build(96.0f);

    HeightGrid& g = w.heights;
    g.cell = 8.0f;
    g.minX = (float)minX;
    g.minY = (float)minY;
    g.w = (int)std::ceil((maxX - minX) / g.cell) + 1;
    g.h = (int)std::ceil((maxY - minY) / g.cell) + 1;
    g.ground.assign((size_t)g.w * g.h, NAN);
    g.top.assign((size_t)g.w * g.h, NAN);
    for (int l : {Terrain, Cliffs, Roads, RoadBorders, Metro})
        for (const Tri3& t : layers[l]) Rasterize(g, g.ground, t);
    for (const Box& b : boxes) {
        Tri3 tt[2];
        BoxTris(b, tt);
        Rasterize(g, g.top, tt[0]);
        Rasterize(g, g.top, tt[1]);
    }
    for (Place& p : places) {
        float gz = 0, tz = 0;
        if (g.Sample(p.x, p.y, gz, tz)) p.z = gz;
    }
    std::string pinNote;
    w.pins.clear();
    LoadPins(ar, w.pins, pinNote, cancel);
    LoadText(ar, w);
    w.places = std::move(places);
    pinNote += ", " + std::to_string(w.text.size()) + " texts in " + (w.locale.empty() ? std::string("no language") : w.locale);
    w.summary = std::to_string(meshes) + " map meshes, " + std::to_string(sc.tris.size()) + " triangles, " + boxNote + ", " +
                std::to_string(districtIndex) + " districts, " + pinNote;
    return true;
}

}
