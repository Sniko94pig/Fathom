#include "ingame/world3d.h"
#include "ingame/log.h"
#include <jni.h>
#include <windows.h>
#include <GL/gl.h>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <mutex>
#include <unordered_set>
#include <vector>

namespace {

typedef char GLchar;
typedef ptrdiff_t GLsizeiptr;

constexpr GLenum kArrayBuffer = 0x8892, kStaticDraw = 0x88E4, kStreamDraw = 0x88E0;
constexpr GLenum kVertexShader = 0x8B31, kFragmentShader = 0x8B30, kGeometryShader = 0x8DD9;
constexpr GLenum kCompileStatus = 0x8B81, kLinkStatus = 0x8B82;
constexpr GLenum kFramebuffer = 0x8D40, kDrawFramebuffer = 0x8CA9, kReadFramebuffer = 0x8CA8;
constexpr GLenum kDrawFbBinding = 0x8CA6, kReadFbBinding = 0x8CAA;
constexpr GLenum kColor0 = 0x8CE0, kDepthAttach = 0x8D00, kDepthStencilAttach = 0x821A, kComplete = 0x8CD5;
constexpr GLenum kCurrentProgram = 0x8B8D, kVaoBinding = 0x85B5, kArrayBinding = 0x8894;
constexpr GLenum kBlendSrcRgb = 0x80C9, kBlendDstRgb = 0x80C8, kBlendSrcA = 0x80CB, kBlendDstA = 0x80CA;
constexpr GLenum kBlendEqRgb = 0x8009, kBlendEqA = 0x883D, kFuncAdd = 0x8006;
constexpr GLenum kInternalFormat = 0x1003, kD24S8 = 0x88F0, kD32FS8 = 0x8CAD, kActiveTexture = 0x84E0, kTexture0 = 0x84C0;
constexpr GLenum kPolygonOffsetFill = 0x8037, kStencilTest = 0x0B90, kScissorTest = 0x0C11;

using CreateShaderFn = GLuint(APIENTRY*)(GLenum);
using ShaderSourceFn = void(APIENTRY*)(GLuint, GLsizei, const GLchar* const*, const GLint*);
using CompileShaderFn = void(APIENTRY*)(GLuint);
using GetShaderivFn = void(APIENTRY*)(GLuint, GLenum, GLint*);
using GetLogFn = void(APIENTRY*)(GLuint, GLsizei, GLsizei*, GLchar*);
using CreateProgramFn = GLuint(APIENTRY*)();
using AttachShaderFn = void(APIENTRY*)(GLuint, GLuint);
using BindAttribFn = void(APIENTRY*)(GLuint, GLuint, const GLchar*);
using LinkProgramFn = void(APIENTRY*)(GLuint);
using UseProgramFn = void(APIENTRY*)(GLuint);
using UniformLocFn = GLint(APIENTRY*)(GLuint, const GLchar*);
using UniformMat4Fn = void(APIENTRY*)(GLint, GLsizei, GLboolean, const GLfloat*);
using Uniform3fFn = void(APIENTRY*)(GLint, GLfloat, GLfloat, GLfloat);
using Uniform2fFn = void(APIENTRY*)(GLint, GLfloat, GLfloat);
using Uniform1fFn = void(APIENTRY*)(GLint, GLfloat);
using GenFn = void(APIENTRY*)(GLsizei, GLuint*);
using BindVaoFn = void(APIENTRY*)(GLuint);
using BindBufferFn = void(APIENTRY*)(GLenum, GLuint);
using BufferDataFn = void(APIENTRY*)(GLenum, GLsizeiptr, const void*, GLenum);
using EnableAttribFn = void(APIENTRY*)(GLuint);
using AttribPtrFn = void(APIENTRY*)(GLuint, GLint, GLenum, GLboolean, GLsizei, const void*);
using BindFbFn = void(APIENTRY*)(GLenum, GLuint);
using FbTexFn = void(APIENTRY*)(GLenum, GLenum, GLenum, GLuint, GLint);
using CheckFbFn = GLenum(APIENTRY*)(GLenum);
using BlendSepFn = void(APIENTRY*)(GLenum, GLenum, GLenum, GLenum);
using BlendEqSepFn = void(APIENTRY*)(GLenum, GLenum);
using ActiveTexFn = void(APIENTRY*)(GLenum);

struct Gl {
    CreateShaderFn createShader;
    ShaderSourceFn shaderSource;
    CompileShaderFn compileShader;
    GetShaderivFn getShaderiv;
    GetLogFn getShaderLog;
    CreateProgramFn createProgram;
    AttachShaderFn attachShader;
    BindAttribFn bindAttrib;
    LinkProgramFn linkProgram;
    GetShaderivFn getProgramiv;
    GetLogFn getProgramLog;
    UseProgramFn useProgram;
    UniformLocFn uniformLoc;
    UniformMat4Fn uniformMat4;
    Uniform3fFn uniform3f;
    Uniform2fFn uniform2f;
    Uniform1fFn uniform1f;
    GenFn genVaos, genBuffers, genFbs;
    BindVaoFn bindVao;
    BindBufferFn bindBuffer;
    BufferDataFn bufferData;
    EnableAttribFn enableAttrib;
    AttribPtrFn attribPtr;
    BindFbFn bindFb;
    FbTexFn fbTex;
    CheckFbFn checkFb;
    BlendSepFn blendSep;
    BlendEqSepFn blendEqSep;
    ActiveTexFn activeTex;
} gl{};

template <class T>
bool Load(T& out, const char* name) {
    out = (T)wglGetProcAddress(name);
    return out != nullptr;
}

bool LoadGl() {
    bool ok = true;
    ok &= Load(gl.createShader, "glCreateShader");
    ok &= Load(gl.shaderSource, "glShaderSource");
    ok &= Load(gl.compileShader, "glCompileShader");
    ok &= Load(gl.getShaderiv, "glGetShaderiv");
    ok &= Load(gl.getShaderLog, "glGetShaderInfoLog");
    ok &= Load(gl.createProgram, "glCreateProgram");
    ok &= Load(gl.attachShader, "glAttachShader");
    ok &= Load(gl.bindAttrib, "glBindAttribLocation");
    ok &= Load(gl.linkProgram, "glLinkProgram");
    ok &= Load(gl.getProgramiv, "glGetProgramiv");
    ok &= Load(gl.getProgramLog, "glGetProgramInfoLog");
    ok &= Load(gl.useProgram, "glUseProgram");
    ok &= Load(gl.uniformLoc, "glGetUniformLocation");
    ok &= Load(gl.uniformMat4, "glUniformMatrix4fv");
    ok &= Load(gl.uniform3f, "glUniform3f");
    ok &= Load(gl.uniform2f, "glUniform2f");
    ok &= Load(gl.uniform1f, "glUniform1f");
    ok &= Load(gl.genVaos, "glGenVertexArrays");
    ok &= Load(gl.genBuffers, "glGenBuffers");
    ok &= Load(gl.genFbs, "glGenFramebuffers");
    ok &= Load(gl.bindVao, "glBindVertexArray");
    ok &= Load(gl.bindBuffer, "glBindBuffer");
    ok &= Load(gl.bufferData, "glBufferData");
    ok &= Load(gl.enableAttrib, "glEnableVertexAttribArray");
    ok &= Load(gl.attribPtr, "glVertexAttribPointer");
    ok &= Load(gl.bindFb, "glBindFramebuffer");
    ok &= Load(gl.fbTex, "glFramebufferTexture2D");
    ok &= Load(gl.checkFb, "glCheckFramebufferStatus");
    ok &= Load(gl.blendSep, "glBlendFuncSeparate");
    ok &= Load(gl.blendEqSep, "glBlendEquationSeparate");
    ok &= Load(gl.activeTex, "glActiveTexture");
    return ok;
}

const char* kVert = R"(#version 150
in vec3 pos;
in vec4 col;
uniform mat4 mvp;
uniform vec3 off;
out vec4 vcol;
void main() {
    gl_Position = mvp * vec4(pos + off, 1.0);
    vcol = col;
}
)";

const char* kFrag = R"(#version 150
in vec4 vcol;
uniform float alpha;
out vec4 outColor;
void main() {
    outColor = vec4(vcol.rgb, vcol.a * alpha);
}
)";

const char* kLineGeom = R"(#version 150
layout(lines) in;
layout(triangle_strip, max_vertices = 4) out;
in vec4 vcol[];
out vec4 gcol;
uniform vec2 halfSize;
uniform float width;
void main() {
    vec4 a = gl_in[0].gl_Position;
    vec4 b = gl_in[1].gl_Position;
    float e = 0.01;
    if (a.w < e && b.w < e) return;
    if (a.w < e) a = mix(a, b, (e - a.w) / (b.w - a.w));
    if (b.w < e) b = mix(b, a, (e - b.w) / (a.w - b.w));
    vec2 sa = a.xy / a.w * halfSize;
    vec2 sb = b.xy / b.w * halfSize;
    vec2 d = sb - sa;
    float len = length(d);
    d = len > 0.0001 ? d / len : vec2(1.0, 0.0);
    vec2 n = vec2(-d.y, d.x) * width * 0.5 / halfSize;
    gcol = vcol[0];
    gl_Position = vec4(a.xy + n * a.w, a.zw);
    EmitVertex();
    gl_Position = vec4(a.xy - n * a.w, a.zw);
    EmitVertex();
    gl_Position = vec4(b.xy + n * b.w, b.zw);
    EmitVertex();
    gl_Position = vec4(b.xy - n * b.w, b.zw);
    EmitVertex();
    EndPrimitive();
}
)";

const char* kLineFrag = R"(#version 150
in vec4 gcol;
uniform float alpha;
out vec4 outColor;
void main() {
    outColor = vec4(gcol.rgb, gcol.a * alpha);
}
)";

struct Vtx {
    float x, y, z;
    uint32_t c;
};

struct Prog {
    GLuint id = 0;
    GLint mvp = -1, off = -1, alpha = -1, half = -1, width = -1;
};

bool tried = false, ready = false;
Prog faces, lines;
GLuint vao = 0, ghostBuf = 0, boxBuf = 0, lineBuf = 0, fbo = 0, foundBuf = 0, foundLineBuf = 0;
GLuint lastColor = 0, lastDepth = 0;
bool fboOk = false;

std::mutex ghostLock;
std::vector<Vtx> ghostPending;
bool ghostDirty = false;
GLsizei ghostCount = 0;
int ghostOrigin[3] = {0, 0, 0};

std::mutex foundLock;
std::vector<Vtx> foundFacesPending, foundLinesPending;
bool foundDirty = false;
GLsizei foundFaces = 0, foundLines = 0;
int foundOrigin[3] = {0, 0, 0}, foundPendingOrigin[3] = {0, 0, 0};

GLuint Compile(GLenum type, const char* src) {
    GLuint s = gl.createShader(type);
    gl.shaderSource(s, 1, &src, nullptr);
    gl.compileShader(s);
    GLint ok = 0;
    gl.getShaderiv(s, kCompileStatus, &ok);
    if (!ok) {
        char log[512] = {};
        gl.getShaderLog(s, sizeof(log) - 1, nullptr, log);
        LOG("3D shader failed: %s", log);
        return 0;
    }
    return s;
}

bool Link(Prog& p, const char* geom, const char* frag) {
    GLuint v = Compile(kVertexShader, kVert);
    GLuint f = Compile(kFragmentShader, frag);
    GLuint g = geom ? Compile(kGeometryShader, geom) : 0;
    if (!v || !f || (geom && !g)) return false;
    p.id = gl.createProgram();
    gl.attachShader(p.id, v);
    gl.attachShader(p.id, f);
    if (g) gl.attachShader(p.id, g);
    gl.bindAttrib(p.id, 0, "pos");
    gl.bindAttrib(p.id, 1, "col");
    gl.linkProgram(p.id);
    GLint ok = 0;
    gl.getProgramiv(p.id, kLinkStatus, &ok);
    if (!ok) {
        char log[512] = {};
        gl.getProgramLog(p.id, sizeof(log) - 1, nullptr, log);
        LOG("3D program failed: %s", log);
        return false;
    }
    p.mvp = gl.uniformLoc(p.id, "mvp");
    p.off = gl.uniformLoc(p.id, "off");
    p.alpha = gl.uniformLoc(p.id, "alpha");
    p.half = gl.uniformLoc(p.id, "halfSize");
    p.width = gl.uniformLoc(p.id, "width");
    return true;
}

bool Init() {
    if (tried) return ready;
    tried = true;
    if (!LoadGl()) {
        LOG("3D drawing is not available on this graphics card");
        return false;
    }
    if (!Link(faces, nullptr, kFrag) || !Link(lines, kLineGeom, kLineFrag)) return false;
    gl.genVaos(1, &vao);
    gl.genBuffers(1, &ghostBuf);
    gl.genBuffers(1, &boxBuf);
    gl.genBuffers(1, &lineBuf);
    gl.genBuffers(1, &foundBuf);
    gl.genBuffers(1, &foundLineBuf);
    gl.genFbs(1, &fbo);
    ready = vao && ghostBuf && boxBuf && lineBuf && foundBuf && foundLineBuf && fbo;
    LOG("3D drawing %s", ready ? "ready" : "could not start");
    return ready;
}

void Attribs() {
    gl.enableAttrib(0);
    gl.attribPtr(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vtx), (const void*)0);
    gl.enableAttrib(1);
    gl.attribPtr(1, 4, GL_UNSIGNED_BYTE, GL_TRUE, sizeof(Vtx), (const void*)(sizeof(float) * 3));
}

uint32_t Rgba(int c) {
    uint32_t v = (uint32_t)c;
    uint32_t r = (v >> 24) & 255, g = (v >> 16) & 255, b = (v >> 8) & 255, a = v & 255;
    return r | (g << 8) | (b << 16) | (a << 24);
}

void Quad(std::vector<Vtx>& out, const float* p0, const float* p1, const float* p2, const float* p3, uint32_t c) {
    out.push_back({p0[0], p0[1], p0[2], c});
    out.push_back({p1[0], p1[1], p1[2], c});
    out.push_back({p2[0], p2[1], p2[2], c});
    out.push_back({p0[0], p0[1], p0[2], c});
    out.push_back({p2[0], p2[1], p2[2], c});
    out.push_back({p3[0], p3[1], p3[2], c});
}

void Cube(std::vector<Vtx>& out, float x0, float y0, float z0, float x1, float y1, float z1, uint32_t c, int mask) {
    float v[8][3] = {{x0, y0, z0}, {x1, y0, z0}, {x1, y1, z0}, {x0, y1, z0}, {x0, y0, z1}, {x1, y0, z1}, {x1, y1, z1}, {x0, y1, z1}};
    auto shade = [c](float k) {
        uint32_t r = (uint32_t)((c & 255) * k), g = (uint32_t)(((c >> 8) & 255) * k), b = (uint32_t)(((c >> 16) & 255) * k);
        return r | (g << 8) | (b << 16) | (c & 0xFF000000u);
    };
    if (mask & 1) Quad(out, v[0], v[1], v[5], v[4], shade(0.5f));
    if (mask & 2) Quad(out, v[3], v[7], v[6], v[2], shade(1.0f));
    if (mask & 4) Quad(out, v[0], v[3], v[2], v[1], shade(0.8f));
    if (mask & 8) Quad(out, v[4], v[5], v[6], v[7], shade(0.8f));
    if (mask & 16) Quad(out, v[0], v[4], v[7], v[3], shade(0.6f));
    if (mask & 32) Quad(out, v[1], v[2], v[6], v[5], shade(0.6f));
}

void Edges(std::vector<Vtx>& out, float x0, float y0, float z0, float x1, float y1, float z1, uint32_t c) {
    float v[8][3] = {{x0, y0, z0}, {x1, y0, z0}, {x1, y1, z0}, {x0, y1, z0}, {x0, y0, z1}, {x1, y0, z1}, {x1, y1, z1}, {x0, y1, z1}};
    const int e[12][2] = {{0, 1}, {1, 2}, {2, 3}, {3, 0}, {4, 5}, {5, 6}, {6, 7}, {7, 4}, {0, 4}, {1, 5}, {2, 6}, {3, 7}};
    for (const auto& k : e) {
        out.push_back({v[k[0]][0], v[k[0]][1], v[k[0]][2], c});
        out.push_back({v[k[1]][0], v[k[1]][1], v[k[1]][2], c});
    }
}

struct Saved {
    GLint drawFb = 0, readFb = 0, program = 0, vao = 0, array = 0, viewport[4] = {}, activeTex = 0;
    GLint srcRgb = 0, dstRgb = 0, srcA = 0, dstA = 0, eqRgb = 0, eqA = 0, depthFunc = 0;
    GLboolean blend = 0, depth = 0, cull = 0, scissor = 0, stencil = 0, offset = 0, depthMask = 0, colorMask[4] = {};

    void Take() {
        glGetIntegerv(kDrawFbBinding, &drawFb);
        glGetIntegerv(kReadFbBinding, &readFb);
        glGetIntegerv(kCurrentProgram, &program);
        glGetIntegerv(kVaoBinding, &vao);
        glGetIntegerv(kArrayBinding, &array);
        glGetIntegerv(GL_VIEWPORT, viewport);
        glGetIntegerv(kBlendSrcRgb, &srcRgb);
        glGetIntegerv(kBlendDstRgb, &dstRgb);
        glGetIntegerv(kBlendSrcA, &srcA);
        glGetIntegerv(kBlendDstA, &dstA);
        glGetIntegerv(kBlendEqRgb, &eqRgb);
        glGetIntegerv(kBlendEqA, &eqA);
        glGetIntegerv(GL_DEPTH_FUNC, &depthFunc);
        glGetBooleanv(GL_DEPTH_WRITEMASK, &depthMask);
        glGetBooleanv(GL_COLOR_WRITEMASK, colorMask);
        blend = glIsEnabled(GL_BLEND);
        depth = glIsEnabled(GL_DEPTH_TEST);
        cull = glIsEnabled(GL_CULL_FACE);
        scissor = glIsEnabled(kScissorTest);
        stencil = glIsEnabled(kStencilTest);
        offset = glIsEnabled(kPolygonOffsetFill);
    }

    static void Flag(GLenum cap, GLboolean on) {
        if (on)
            glEnable(cap);
        else
            glDisable(cap);
    }

    void Put() const {
        Flag(GL_BLEND, blend);
        Flag(GL_DEPTH_TEST, depth);
        Flag(GL_CULL_FACE, cull);
        Flag(kScissorTest, scissor);
        Flag(kStencilTest, stencil);
        Flag(kPolygonOffsetFill, offset);
        glDepthFunc((GLenum)depthFunc);
        glDepthMask(depthMask);
        glColorMask(colorMask[0], colorMask[1], colorMask[2], colorMask[3]);
        gl.blendSep((GLenum)srcRgb, (GLenum)dstRgb, (GLenum)srcA, (GLenum)dstA);
        gl.blendEqSep((GLenum)eqRgb, (GLenum)eqA);
        glViewport(viewport[0], viewport[1], viewport[2], viewport[3]);
        gl.useProgram((GLuint)program);
        gl.bindVao((GLuint)vao);
        gl.bindBuffer(kArrayBuffer, (GLuint)array);
        gl.bindFb(kDrawFramebuffer, (GLuint)drawFb);
        gl.bindFb(kReadFramebuffer, (GLuint)readFb);
    }
};

bool Target(GLuint color, GLuint depth) {
    if (color == lastColor && depth == lastDepth) return fboOk;
    lastColor = color;
    lastDepth = depth;
    GLint active = 0, bound = 0, fmt = 0;
    glGetIntegerv(kActiveTexture, &active);
    gl.activeTex(kTexture0);
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &bound);
    glBindTexture(GL_TEXTURE_2D, depth);
    glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, kInternalFormat, &fmt);
    glBindTexture(GL_TEXTURE_2D, (GLuint)bound);
    gl.activeTex((GLenum)active);
    bool stencil = fmt == (GLint)kD24S8 || fmt == (GLint)kD32FS8;
    gl.bindFb(kFramebuffer, fbo);
    gl.fbTex(kFramebuffer, kColor0, GL_TEXTURE_2D, color, 0);
    gl.fbTex(kFramebuffer, kDepthAttach, GL_TEXTURE_2D, 0, 0);
    gl.fbTex(kFramebuffer, kDepthStencilAttach, GL_TEXTURE_2D, 0, 0);
    gl.fbTex(kFramebuffer, stencil ? kDepthStencilAttach : kDepthAttach, GL_TEXTURE_2D, depth, 0);
    fboOk = gl.checkFb(kFramebuffer) == kComplete;
    if (!fboOk) LOG("3D drawing could not use the game picture (format %d)", fmt);
    return fboOk;
}

std::vector<Vtx> boxFaces, boxLines;
std::vector<Vtx> dynFaces[2], dynLines[2];

struct Shapes {
    const float* geo = nullptr;
    const int* meta = nullptr;
    int count = 0;
    const std::vector<std::string>* labels = nullptr;
};

std::mutex markLock;
std::vector<world3d::Label> markLabels;
std::vector<world3d::Dot> markDots;
ULONGLONG markTime = 0;

void BuildShapes(const float* mvp, const Shapes& s) {
    for (int k = 0; k < 2; ++k) {
        dynFaces[k].clear();
        dynLines[k].clear();
    }
    std::vector<world3d::Label> labels;
    std::vector<world3d::Dot> dots;
    for (int i = 0; i < s.count; ++i) {
        const float* g = s.geo + i * 6;
        int type = s.meta[i * 3], flags = s.meta[i * 3 + 2];
        uint32_t c = Rgba(s.meta[i * 3 + 1]);
        int through = (flags & 4) ? 1 : 0;
        if (type == 0) {
            float x0 = std::min(g[0], g[3]), y0 = std::min(g[1], g[4]), z0 = std::min(g[2], g[5]);
            float x1 = std::max(g[0], g[3]), y1 = std::max(g[1], g[4]), z1 = std::max(g[2], g[5]);
            if (flags & 1) {
                uint32_t a = (c >> 24) & 255;
                Cube(dynFaces[through], x0, y0, z0, x1, y1, z1, (c & 0x00FFFFFFu) | ((a * 70 / 255) << 24), 63);
            }
            if ((flags & 2) || !(flags & 1)) Edges(dynLines[through], x0, y0, z0, x1, y1, z1, c);
        } else if (type == 1) {
            dynLines[through].push_back({g[0], g[1], g[2], c});
            dynLines[through].push_back({g[3], g[4], g[5], c});
        } else if (type == 2) {
            if (!s.labels || flags < 0 || flags >= (int)s.labels->size()) continue;
            float x = g[0], y = g[1], z = g[2];
            float cxp = mvp[0] * x + mvp[4] * y + mvp[8] * z + mvp[12];
            float cyp = mvp[1] * x + mvp[5] * y + mvp[9] * z + mvp[13];
            float cw = mvp[3] * x + mvp[7] * y + mvp[11] * z + mvp[15];
            if (cw < 0.05f) continue;
            world3d::Label l;
            l.u = cxp / cw * 0.5f + 0.5f;
            l.v = 0.5f - cyp / cw * 0.5f;
            if (l.u < -0.2f || l.u > 1.2f || l.v < -0.2f || l.v > 1.2f) continue;
            l.depth = std::sqrt(x * x + y * y + z * z);
            l.scale = g[3] > 0 ? g[3] : 1.0f;
            l.rgba = s.meta[i * 3 + 1];
            l.text = (*s.labels)[flags];
            labels.push_back(std::move(l));
        } else if (type == 3) {
            world3d::Dot d;
            d.x = g[0];
            d.y = g[1];
            d.rgba = s.meta[i * 3 + 1];
            d.kind = flags;
            dots.push_back(d);
        }
    }
    std::sort(labels.begin(), labels.end(), [](const world3d::Label& a, const world3d::Label& b) { return a.depth > b.depth; });
    std::lock_guard<std::mutex> l(markLock);
    markLabels.swap(labels);
    markDots.swap(dots);
    markTime = GetTickCount64();
}

void DrawDynamic(const float* mvp, int w, int h, GLenum test) {
    for (int through = 0; through < 2; ++through) {
        if (!dynFaces[through].empty()) {
            gl.useProgram(faces.id);
            gl.uniformMat4(faces.mvp, 1, GL_FALSE, mvp);
            gl.uniform3f(faces.off, 0, 0, 0);
            gl.uniform1f(faces.alpha, 1.0f);
            gl.bindBuffer(kArrayBuffer, boxBuf);
            gl.bufferData(kArrayBuffer, (GLsizeiptr)(dynFaces[through].size() * sizeof(Vtx)), dynFaces[through].data(), kStreamDraw);
            Attribs();
            if (through)
                glDisable(GL_DEPTH_TEST);
            else {
                glEnable(GL_DEPTH_TEST);
                glDepthFunc(test);
            }
            glDrawArrays(GL_TRIANGLES, 0, (GLsizei)dynFaces[through].size());
        }
        if (!dynLines[through].empty()) {
            gl.useProgram(lines.id);
            gl.uniformMat4(lines.mvp, 1, GL_FALSE, mvp);
            gl.uniform3f(lines.off, 0, 0, 0);
            gl.uniform2f(lines.half, w * 0.5f, h * 0.5f);
            gl.uniform1f(lines.width, std::max(1.5f, h / 540.0f));
            gl.uniform1f(lines.alpha, 1.0f);
            gl.bindBuffer(kArrayBuffer, lineBuf);
            gl.bufferData(kArrayBuffer, (GLsizeiptr)(dynLines[through].size() * sizeof(Vtx)), dynLines[through].data(), kStreamDraw);
            Attribs();
            if (through)
                glDisable(GL_DEPTH_TEST);
            else {
                glEnable(GL_DEPTH_TEST);
                glDepthFunc(test);
            }
            glDrawArrays(GL_LINES, 0, (GLsizei)dynLines[through].size());
        }
    }
    glEnable(GL_DEPTH_TEST);
}

void Draw(const float* mvp, double cx, double cy, double cz, GLuint color, GLuint depth, int w, int h, bool reversed, const int* boxes, int boxCount,
          float ghostAlpha, const Shapes& shapes) {
    BuildShapes(mvp, shapes);
    bool dyn = !dynFaces[0].empty() || !dynFaces[1].empty() || !dynLines[0].empty() || !dynLines[1].empty();
    {
        std::lock_guard<std::mutex> g(ghostLock);
        if (ghostDirty) {
            ghostDirty = false;
            gl.bindVao(vao);
            gl.bindBuffer(kArrayBuffer, ghostBuf);
            gl.bufferData(kArrayBuffer, (GLsizeiptr)(ghostPending.size() * sizeof(Vtx)), ghostPending.empty() ? nullptr : ghostPending.data(), kStaticDraw);
            ghostCount = (GLsizei)ghostPending.size();
            std::vector<Vtx>().swap(ghostPending);
        }
    }
    {
        std::lock_guard<std::mutex> g(foundLock);
        if (foundDirty) {
            foundDirty = false;
            gl.bindVao(vao);
            gl.bindBuffer(kArrayBuffer, foundBuf);
            gl.bufferData(kArrayBuffer, (GLsizeiptr)(foundFacesPending.size() * sizeof(Vtx)), foundFacesPending.empty() ? nullptr : foundFacesPending.data(),
                          kStaticDraw);
            gl.bindBuffer(kArrayBuffer, foundLineBuf);
            gl.bufferData(kArrayBuffer, (GLsizeiptr)(foundLinesPending.size() * sizeof(Vtx)), foundLinesPending.empty() ? nullptr : foundLinesPending.data(),
                          kStaticDraw);
            foundFaces = (GLsizei)foundFacesPending.size();
            foundLines = (GLsizei)foundLinesPending.size();
            std::copy(foundPendingOrigin, foundPendingOrigin + 3, foundOrigin);
            std::vector<Vtx>().swap(foundFacesPending);
            std::vector<Vtx>().swap(foundLinesPending);
        }
    }
    if (ghostCount == 0 && boxCount == 0 && foundFaces == 0 && foundLines == 0 && !dyn) return;
    if (!Target(color, depth)) return;
    gl.bindFb(kFramebuffer, fbo);
    glViewport(0, 0, w, h);
    glDisable(GL_CULL_FACE);
    glDisable(kScissorTest);
    glDisable(kStencilTest);
    glDisable(kPolygonOffsetFill);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glEnable(GL_BLEND);
    gl.blendSep(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    gl.blendEqSep(kFuncAdd, kFuncAdd);
    glDepthMask(GL_FALSE);
    GLenum test = reversed ? GL_GEQUAL : GL_LEQUAL;
    gl.bindVao(vao);

    if (ghostCount > 0) {
        gl.useProgram(faces.id);
        gl.uniformMat4(faces.mvp, 1, GL_FALSE, mvp);
        gl.uniform3f(faces.off, (float)(ghostOrigin[0] - cx), (float)(ghostOrigin[1] - cy), (float)(ghostOrigin[2] - cz));
        gl.uniform1f(faces.alpha, ghostAlpha);
        gl.bindBuffer(kArrayBuffer, ghostBuf);
        Attribs();
        glEnable(GL_DEPTH_TEST);
        glDepthFunc(test);
        glDrawArrays(GL_TRIANGLES, 0, ghostCount);
    }

    if (boxCount > 0) {
        boxFaces.clear();
        boxLines.clear();
        for (int i = 0; i < boxCount; ++i) {
            const int* b = boxes + i * 7;
            float g = 0.004f;
            float x0 = (float)(b[0] - cx) - g, y0 = (float)(b[1] - cy) - g, z0 = (float)(b[2] - cz) - g;
            float x1 = (float)(b[3] + 1 - cx) + g, y1 = (float)(b[4] + 1 - cy) + g, z1 = (float)(b[5] + 1 - cz) + g;
            uint32_t c = Rgba(b[6]);
            uint32_t soft = (c & 0x00FFFFFFu) | (36u << 24);
            Cube(boxFaces, x0, y0, z0, x1, y1, z1, soft, 63);
            Edges(boxLines, x0, y0, z0, x1, y1, z1, c);
        }
        gl.useProgram(faces.id);
        gl.uniformMat4(faces.mvp, 1, GL_FALSE, mvp);
        gl.uniform3f(faces.off, 0, 0, 0);
        gl.uniform1f(faces.alpha, 1.0f);
        gl.bindBuffer(kArrayBuffer, boxBuf);
        gl.bufferData(kArrayBuffer, (GLsizeiptr)(boxFaces.size() * sizeof(Vtx)), boxFaces.data(), kStreamDraw);
        Attribs();
        glEnable(GL_DEPTH_TEST);
        glDepthFunc(test);
        glDrawArrays(GL_TRIANGLES, 0, (GLsizei)boxFaces.size());

        gl.useProgram(lines.id);
        gl.uniformMat4(lines.mvp, 1, GL_FALSE, mvp);
        gl.uniform3f(lines.off, 0, 0, 0);
        gl.uniform2f(lines.half, w * 0.5f, h * 0.5f);
        gl.uniform1f(lines.width, std::max(2.0f, h / 400.0f));
        gl.bindBuffer(kArrayBuffer, lineBuf);
        gl.bufferData(kArrayBuffer, (GLsizeiptr)(boxLines.size() * sizeof(Vtx)), boxLines.data(), kStreamDraw);
        Attribs();
        glDisable(GL_DEPTH_TEST);
        gl.uniform1f(lines.alpha, 0.3f);
        glDrawArrays(GL_LINES, 0, (GLsizei)boxLines.size());
        glEnable(GL_DEPTH_TEST);
        gl.uniform1f(lines.alpha, 1.0f);
        glDrawArrays(GL_LINES, 0, (GLsizei)boxLines.size());
    }

    if (foundFaces > 0 || foundLines > 0) {
        float ox = (float)(foundOrigin[0] - cx), oy = (float)(foundOrigin[1] - cy), oz = (float)(foundOrigin[2] - cz);
        glDisable(GL_DEPTH_TEST);
        if (foundFaces > 0) {
            gl.useProgram(faces.id);
            gl.uniformMat4(faces.mvp, 1, GL_FALSE, mvp);
            gl.uniform3f(faces.off, ox, oy, oz);
            gl.uniform1f(faces.alpha, 1.0f);
            gl.bindBuffer(kArrayBuffer, foundBuf);
            Attribs();
            glDrawArrays(GL_TRIANGLES, 0, foundFaces);
        }
        if (foundLines > 0) {
            gl.useProgram(lines.id);
            gl.uniformMat4(lines.mvp, 1, GL_FALSE, mvp);
            gl.uniform3f(lines.off, ox, oy, oz);
            gl.uniform2f(lines.half, w * 0.5f, h * 0.5f);
            gl.uniform1f(lines.width, std::max(1.5f, h / 540.0f));
            gl.uniform1f(lines.alpha, 0.9f);
            gl.bindBuffer(kArrayBuffer, foundLineBuf);
            Attribs();
            glDrawArrays(GL_LINES, 0, foundLines);
        }
        glEnable(GL_DEPTH_TEST);
    }

    if (dyn) DrawDynamic(mvp, w, h, test);
}

}

namespace world3d {

bool Marks(std::vector<Label>& labels, std::vector<Dot>& dots) {
    std::lock_guard<std::mutex> l(markLock);
    if (GetTickCount64() - markTime > 250) {
        markLabels.clear();
        markDots.clear();
        return false;
    }
    labels = markLabels;
    dots = markDots;
    return !labels.empty() || !dots.empty();
}

}

extern "C" JNIEXPORT void JNICALL Java_fathom_mc_Overlay_world(JNIEnv* env, jclass, jfloatArray jmvp, jdouble cx, jdouble cy, jdouble cz, jint color,
                                                               jint depth, jint w, jint h, jboolean reversed, jintArray jboxes, jfloat ghostAlpha,
                                                               jfloatArray jgeo, jintArray jmeta, jint count, jobjectArray jlabels) {
    if (!jmvp || env->GetArrayLength(jmvp) < 16 || w <= 0 || h <= 0 || color <= 0 || depth <= 0) return;
    if (wglGetCurrentContext() == nullptr || !Init()) return;
    float mvp[16];
    env->GetFloatArrayRegion(jmvp, 0, 16, mvp);
    std::vector<int> boxes;
    if (jboxes) {
        jsize n = env->GetArrayLength(jboxes);
        boxes.resize((size_t)(n - n % 7));
        if (!boxes.empty()) env->GetIntArrayRegion(jboxes, 0, (jsize)boxes.size(), boxes.data());
    }
    std::vector<float> geo;
    std::vector<int> meta;
    std::vector<std::string> labels;
    int shapes = 0;
    if (jgeo && jmeta && count > 0) {
        jsize gn = env->GetArrayLength(jgeo), mn = env->GetArrayLength(jmeta);
        shapes = std::min<int>(count, std::min<int>(gn / 6, mn / 3));
        if (shapes > 0) {
            geo.resize((size_t)shapes * 6);
            meta.resize((size_t)shapes * 3);
            env->GetFloatArrayRegion(jgeo, 0, (jsize)geo.size(), geo.data());
            env->GetIntArrayRegion(jmeta, 0, (jsize)meta.size(), meta.data());
        }
    }
    if (jlabels) {
        jsize n = std::min<jsize>(env->GetArrayLength(jlabels), 4096);
        labels.reserve((size_t)n);
        for (jsize i = 0; i < n && !env->ExceptionCheck(); ++i) {
            jstring js = (jstring)env->GetObjectArrayElement(jlabels, i);
            std::string text;
            if (js) {
                const char* utf = env->GetStringUTFChars(js, nullptr);
                if (utf) {
                    text = utf;
                    env->ReleaseStringUTFChars(js, utf);
                }
                env->DeleteLocalRef(js);
            }
            labels.push_back(std::move(text));
        }
    }
    if (env->ExceptionCheck()) {
        env->ExceptionClear();
        return;
    }
    Shapes sh;
    sh.geo = geo.data();
    sh.meta = meta.data();
    sh.count = shapes;
    sh.labels = &labels;
    Saved s;
    s.Take();
    try {
        Draw(mvp, cx, cy, cz, (GLuint)color, (GLuint)depth, w, h, reversed == JNI_TRUE, boxes.data(), (int)(boxes.size() / 7), ghostAlpha, sh);
    } catch (...) {
        static int reported = 0;
        if (reported++ < 3) LOG("error while drawing in 3D");
    }
    s.Put();
}

extern "C" JNIEXPORT void JNICALL Java_fathom_mc_Overlay_ghost(JNIEnv* env, jclass, jint ox, jint oy, jint oz, jintArray jcells) {
    if (!jcells) {
        std::lock_guard<std::mutex> l(ghostLock);
        ghostOrigin[0] = ox;
        ghostOrigin[1] = oy;
        ghostOrigin[2] = oz;
        return;
    }
    std::vector<int> cells;
    if (jcells) {
        jsize n = env->GetArrayLength(jcells);
        cells.resize((size_t)(n - n % 5));
        if (!cells.empty()) env->GetIntArrayRegion(jcells, 0, (jsize)cells.size(), cells.data());
        if (env->ExceptionCheck()) {
            env->ExceptionClear();
            return;
        }
    }
    std::vector<Vtx> out;
    out.reserve(cells.size() / 5 * 12);
    const float g = 0.003f;
    for (size_t i = 0; i + 4 < cells.size(); i += 5) {
        float x = (float)cells[i], y = (float)cells[i + 1], z = (float)cells[i + 2];
        Cube(out, x - g, y - g, z - g, x + 1 + g, y + 1 + g, z + 1 + g, Rgba(cells[i + 3]), cells[i + 4]);
    }
    std::lock_guard<std::mutex> l(ghostLock);
    ghostOrigin[0] = ox;
    ghostOrigin[1] = oy;
    ghostOrigin[2] = oz;
    ghostPending.swap(out);
    ghostDirty = true;
}

extern "C" JNIEXPORT void JNICALL Java_fathom_mc_Overlay_found(JNIEnv* env, jclass, jint ox, jint oy, jint oz, jintArray jcells) {
    std::vector<int> cells;
    if (jcells) {
        jsize n = env->GetArrayLength(jcells);
        cells.resize((size_t)(n - n % 5));
        if (!cells.empty()) env->GetIntArrayRegion(jcells, 0, (jsize)cells.size(), cells.data());
        if (env->ExceptionCheck()) {
            env->ExceptionClear();
            return;
        }
    }
    auto key = [](int x, int y, int z, int c) {
        uint64_t h = (uint64_t)(uint32_t)x * 0x9E3779B97F4A7C15ull;
        h ^= (uint64_t)(uint32_t)y * 0xC2B2AE3D27D4EB4Full + (h << 6) + (h >> 2);
        h ^= (uint64_t)(uint32_t)z * 0x165667B19E3779F9ull + (h << 6) + (h >> 2);
        h ^= (uint64_t)(uint32_t)c * 0x27D4EB2F165667C5ull + (h << 6) + (h >> 2);
        return h;
    };
    std::unordered_set<uint64_t> at;
    at.reserve(cells.size() / 5 * 2);
    for (size_t i = 0; i + 4 < cells.size(); i += 5) at.insert(key(cells[i], cells[i + 1], cells[i + 2], cells[i + 3]));
    std::vector<Vtx> faceOut, lineOut;
    faceOut.reserve(cells.size() / 5 * 12);
    const float g = 0.002f;
    for (size_t i = 0; i + 4 < cells.size(); i += 5) {
        int x = cells[i], y = cells[i + 1], z = cells[i + 2], c = cells[i + 3];
        bool edges = (cells[i + 4] & 1) != 0;
        int mask = 0;
        if (!at.count(key(x, y - 1, z, c))) mask |= 1;
        if (!at.count(key(x, y + 1, z, c))) mask |= 2;
        if (!at.count(key(x, y, z - 1, c))) mask |= 4;
        if (!at.count(key(x, y, z + 1, c))) mask |= 8;
        if (!at.count(key(x - 1, y, z, c))) mask |= 16;
        if (!at.count(key(x + 1, y, z, c))) mask |= 32;
        uint32_t col = Rgba(c);
        uint32_t soft = (col & 0x00FFFFFFu) | ((edges ? 56u : 72u) << 24);
        float x0 = (float)x - g, y0 = (float)y - g, z0 = (float)z - g, x1 = (float)x + 1 + g, y1 = (float)y + 1 + g, z1 = (float)z + 1 + g;
        if (mask) Cube(faceOut, x0, y0, z0, x1, y1, z1, soft, mask);
        if (edges) Edges(lineOut, x0, y0, z0, x1, y1, z1, col);
    }
    std::lock_guard<std::mutex> l(foundLock);
    foundPendingOrigin[0] = ox;
    foundPendingOrigin[1] = oy;
    foundPendingOrigin[2] = oz;
    foundFacesPending.swap(faceOut);
    foundLinesPending.swap(lineOut);
    foundDirty = true;
}
