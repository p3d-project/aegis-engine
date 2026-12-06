/**
 * @file    Renderer3DSdl3.cpp
 * @brief   Multi-platform SDL3 3D renderer (OpenGL 3.3 Core / GLES 3.0 / WebGL 2.0 + 3DS software fallback).
 * @author  Taha Rashid (TheBossT910 / thebosst)
 */

#include "hal/Renderer3D.hpp"
#include "platform/sdl3/GxDecoderSdl3.hpp"
#include "platform/sdl3/Sdl3Internal.hpp"
#include "utils/MathUtils.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>

namespace aegis::hal
{
namespace
{
constexpr float kPiF = 3.14159265358979323846f;

struct Mat4
{
    float m[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
};

Mat4 matIdentity()
{
    return Mat4{};
}

Mat4 matMul(const Mat4& a, const Mat4& b)
{
    Mat4 r{};
    for (int col = 0; col < 4; ++col)
    {
        for (int row = 0; row < 4; ++row)
        {
            r.m[col * 4 + row] = a.m[0 * 4 + row] * b.m[col * 4 + 0] + a.m[1 * 4 + row] * b.m[col * 4 + 1] +
                                 a.m[2 * 4 + row] * b.m[col * 4 + 2] + a.m[3 * 4 + row] * b.m[col * 4 + 3];
        }
    }
    return r;
}

Mat4 matPerspective(float fovDeg, float aspect, float zNear, float zFar)
{
    const float f = 1.0f / std::tan((fovDeg * 0.5f) * (kPiF / 180.0f));
    Mat4 r{};
    std::memset(r.m, 0, sizeof(r.m));
    r.m[0] = f / (aspect > 0.001f ? aspect : 1.333333f);
    r.m[5] = f;
    r.m[10] = (zFar + zNear) / (zNear - zFar);
    r.m[11] = -1.0f;
    r.m[14] = (2.0f * zFar * zNear) / (zNear - zFar);
    return r;
}

Mat4 matLookAt(float ex, float ey, float ez, float tx, float ty, float tz, float ux, float uy, float uz)
{
    float fx = tx - ex;
    float fy = ty - ey;
    float fz = tz - ez;
    float fLen = std::sqrt(fx * fx + fy * fy + fz * fz);
    if (fLen > 1e-6f)
    {
        fx /= fLen;
        fy /= fLen;
        fz /= fLen;
    }

    float sx = fy * uz - fz * uy;
    float sy = fz * ux - fx * uz;
    float sz = fx * uy - fy * ux;
    float sLen = std::sqrt(sx * sx + sy * sy + sz * sz);
    if (sLen > 1e-6f)
    {
        sx /= sLen;
        sy /= sLen;
        sz /= sLen;
    }

    const float vx = sy * fz - sz * fy;
    const float vy = sz * fx - sx * fz;
    const float vz = sx * fy - sy * fx;

    Mat4 r = matIdentity();
    r.m[0] = sx;
    r.m[4] = sy;
    r.m[8] = sz;
    r.m[1] = vx;
    r.m[5] = vy;
    r.m[9] = vz;
    r.m[2] = -fx;
    r.m[6] = -fy;
    r.m[10] = -fz;
    r.m[12] = -(sx * ex + sy * ey + sz * ez);
    r.m[13] = -(vx * ex + vy * ey + vz * ez);
    r.m[14] = (fx * ex + fy * ey + fz * ez);
    return r;
}

Mat4 matTranslate(float x, float y, float z)
{
    Mat4 r = matIdentity();
    r.m[12] = x;
    r.m[13] = y;
    r.m[14] = z;
    return r;
}

Mat4 matRotateX(float rad)
{
    Mat4 r = matIdentity();
    const float c = std::cos(rad);
    const float s = std::sin(rad);
    r.m[5] = c;
    r.m[6] = s;
    r.m[9] = -s;
    r.m[10] = c;
    return r;
}

Mat4 matRotateY(float rad)
{
    Mat4 r = matIdentity();
    const float c = std::cos(rad);
    const float s = std::sin(rad);
    r.m[0] = c;
    r.m[2] = -s;
    r.m[8] = s;
    r.m[10] = c;
    return r;
}

Mat4 matRotateZ(float rad)
{
    Mat4 r = matIdentity();
    const float c = std::cos(rad);
    const float s = std::sin(rad);
    r.m[0] = c;
    r.m[1] = s;
    r.m[4] = -s;
    r.m[5] = c;
    return r;
}

Mat4 matScale(float s)
{
    Mat4 r = matIdentity();
    r.m[0] = s;
    r.m[5] = s;
    r.m[10] = s;
    return r;
}

bool gContextReady = false;
bool g3DActive = false;
bool gFrameStarted = false;
float gClearColor[4] = {0.0f, 0.0f, 0.0f, 1.0f};
bool gFogEnabled = false;
float gFogColor[3] = {0.0f, 0.0f, 0.0f};
float gFogStart = 10.0f;
float gFogEnd = 40.0f;

Mat4 gProjMatrix = matIdentity();
std::array<Mat4, 32> gMvStack{};
int gMvTop = 0;
TextureHandle gBoundTex = -1;
uint32_t gFramebufferRgba[sdl3::kScreenWidth * sdl3::kScreenHeight]{};

#if AE_USE_OPENGL
struct GlTextureSlot
{
    GLuint glId = 0;
    uint16_t width = 1;
    uint16_t height = 1;
    bool inUse = false;
};

struct GlDisplayListMesh
{
    GLuint vao = 0;
    GLuint vbo = 0;
    GLsizei vertexCount = 0;
};

GLuint gFbo = 0;
GLuint gColorTex = 0;
GLuint gDepthRb = 0;
GLuint gShaderProg = 0;
GLuint gBillboardVao = 0;
GLuint gBillboardVbo = 0;
std::vector<GlTextureSlot> gTextures;
uint32_t gReadbackTmp[sdl3::kScreenWidth * sdl3::kScreenHeight]{};

#if AE_USE_GLES3
constexpr const char* k3DVertSrc = R"(#version 300 es
precision highp float;
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec2 aUvTexels;
layout(location = 2) in vec3 aColor;

uniform mat4 uProj;
uniform mat4 uModelView;
uniform vec2 uTexSize;

out vec2 vUv;
out vec3 vColor;
out float vViewDist;

void main() {
    vec4 viewPos = uModelView * vec4(aPos, 1.0);
    gl_Position = uProj * viewPos;
    vUv = aUvTexels / uTexSize;
    vColor = aColor;
    vViewDist = -viewPos.z;
}
)";

constexpr const char* k3DFragSrc = R"(#version 300 es
precision highp float;
in vec2 vUv;
in vec3 vColor;
in float vViewDist;

uniform sampler2D uTex;
uniform int uUseTex;
uniform int uFogEnabled;
uniform vec3 uFogColor;
uniform float uFogStart;
uniform float uFogEnd;

out vec4 fragColor;

void main() {
    vec4 base = vec4(vColor, 1.0);
    if (uUseTex != 0) {
        vec4 texel = texture(uTex, vUv);
        if (texel.a < 0.5) {
            discard;
        }
        base *= texel;
    }
    if (uFogEnabled != 0) {
        float f = clamp((vViewDist - uFogStart) / max(0.001, uFogEnd - uFogStart), 0.0, 1.0);
        base.rgb = mix(base.rgb, uFogColor, f);
    }
    fragColor = vec4(base.rgb, 1.0);
}
)";
#else
constexpr const char* k3DVertSrc = R"(#version 330 core
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec2 aUvTexels;
layout(location = 2) in vec3 aColor;

uniform mat4 uProj;
uniform mat4 uModelView;
uniform vec2 uTexSize;

out vec2 vUv;
out vec3 vColor;
out float vViewDist;

void main() {
    vec4 viewPos = uModelView * vec4(aPos, 1.0);
    gl_Position = uProj * viewPos;
    vUv = aUvTexels / uTexSize;
    vColor = aColor;
    vViewDist = -viewPos.z;
}
)";

constexpr const char* k3DFragSrc = R"(#version 330 core
in vec2 vUv;
in vec3 vColor;
in float vViewDist;

uniform sampler2D uTex;
uniform int uUseTex;
uniform int uFogEnabled;
uniform vec3 uFogColor;
uniform float uFogStart;
uniform float uFogEnd;

out vec4 fragColor;

void main() {
    vec4 base = vec4(vColor, 1.0);
    if (uUseTex != 0) {
        vec4 texel = texture(uTex, vUv);
        if (texel.a < 0.5) {
            discard;
        }
        base *= texel;
    }
    if (uFogEnabled != 0) {
        float f = clamp((vViewDist - uFogStart) / max(0.001, uFogEnd - uFogStart), 0.0, 1.0);
        base.rgb = mix(base.rgb, uFogColor, f);
    }
    fragColor = vec4(base.rgb, 1.0);
}
)";
#endif

GLuint compile3DShader(GLenum type, const char* src)
{
    GLuint s = glCreateShader(type);
    glShaderSource(s, 1, &src, nullptr);
    glCompileShader(s);
    GLint ok = 0;
    glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok)
    {
        char logBuf[512];
        glGetShaderInfoLog(s, sizeof(logBuf), nullptr, logBuf);
        std::fprintf(stderr, "[Renderer3DSdl3] Shader compile error: %s\n", logBuf);
    }
    return s;
}

void begin3DPassIfNeeded()
{
    glBindFramebuffer(GL_FRAMEBUFFER, gFbo);
    glViewport(0, 0, sdl3::kScreenWidth, sdl3::kScreenHeight);
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LEQUAL);
    glDepthMask(GL_TRUE);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glDisable(GL_CULL_FACE);
    glDisable(GL_BLEND);
    if (!gFrameStarted)
    {
        glClearColor(gClearColor[0], gClearColor[1], gClearColor[2], gClearColor[3]);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        gFrameStarted = true;
    }
}

void bindCommonUniforms()
{
    glUseProgram(gShaderProg);
    glUniformMatrix4fv(glGetUniformLocation(gShaderProg, "uProj"), 1, GL_FALSE, gProjMatrix.m);
    glUniformMatrix4fv(glGetUniformLocation(gShaderProg, "uModelView"), 1, GL_FALSE, gMvStack[gMvTop].m);
    glUniform1i(glGetUniformLocation(gShaderProg, "uFogEnabled"), gFogEnabled ? 1 : 0);
    glUniform3fv(glGetUniformLocation(gShaderProg, "uFogColor"), 1, gFogColor);
    glUniform1f(glGetUniformLocation(gShaderProg, "uFogStart"), gFogStart);
    glUniform1f(glGetUniformLocation(gShaderProg, "uFogEnd"), gFogEnd);

    if (gBoundTex >= 0 && static_cast<size_t>(gBoundTex) < gTextures.size() &&
        gTextures[static_cast<size_t>(gBoundTex)].inUse)
    {
        const auto& slot = gTextures[static_cast<size_t>(gBoundTex)];
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, slot.glId);
        glUniform1i(glGetUniformLocation(gShaderProg, "uTex"), 0);
        glUniform1i(glGetUniformLocation(gShaderProg, "uUseTex"), 1);
        glUniform2f(glGetUniformLocation(gShaderProg, "uTexSize"),
                    static_cast<float>(slot.width),
                    static_cast<float>(slot.height));
    }
    else
    {
        glUniform1i(glGetUniformLocation(gShaderProg, "uUseTex"), 0);
        glUniform2f(glGetUniformLocation(gShaderProg, "uTexSize"), 1.0f, 1.0f);
    }
}
#else
struct SwTextureSlot
{
    std::vector<uint32_t> rgba;
    uint16_t width = 1;
    uint16_t height = 1;
    bool inUse = false;
};

struct SwDisplayListMesh
{
    std::vector<sdl3::GxVertex> verts;
};

std::vector<SwTextureSlot> gSwTextures;
float gDepthBuf[sdl3::kScreenWidth * sdl3::kScreenHeight]{};
uint32_t gSwBackBuf[sdl3::kScreenWidth * sdl3::kScreenHeight]{};

void swClear()
{
    const uint32_t r = static_cast<uint32_t>(gClearColor[0] * 255.0f);
    const uint32_t g = static_cast<uint32_t>(gClearColor[1] * 255.0f);
    const uint32_t b = static_cast<uint32_t>(gClearColor[2] * 255.0f);
    const uint32_t a = static_cast<uint32_t>(gClearColor[3] * 255.0f);
    const uint32_t clearPx = r | (g << 8) | (b << 16) | (a << 24);
    const size_t n = static_cast<size_t>(sdl3::kScreenWidth) * static_cast<size_t>(sdl3::kScreenHeight);
    std::fill(gSwBackBuf, gSwBackBuf + n, clearPx);
    std::fill(gDepthBuf, gDepthBuf + n, 1.0f);
}

void swRasterizeTriangles(const sdl3::GxVertex* verts, size_t count)
{
    const Mat4 mvp = matMul(gProjMatrix, gMvStack[static_cast<size_t>(gMvTop)]);
    const SwTextureSlot* tex = (gBoundTex >= 0 && static_cast<size_t>(gBoundTex) < gSwTextures.size() &&
                                gSwTextures[static_cast<size_t>(gBoundTex)].inUse)
                                   ? &gSwTextures[static_cast<size_t>(gBoundTex)]
                                   : nullptr;

    auto project = [&](const sdl3::GxVertex& v, float& sx, float& sy, float& sz, float& invW) -> bool
    {
        const float cx = mvp.m[0] * v.x + mvp.m[4] * v.y + mvp.m[8] * v.z + mvp.m[12];
        const float cy = mvp.m[1] * v.x + mvp.m[5] * v.y + mvp.m[9] * v.z + mvp.m[13];
        const float cz = mvp.m[2] * v.x + mvp.m[6] * v.y + mvp.m[10] * v.z + mvp.m[14];
        const float cw = mvp.m[3] * v.x + mvp.m[7] * v.y + mvp.m[11] * v.z + mvp.m[15];
        if (cw <= 0.01f)
        {
            return false;
        }
        invW = 1.0f / cw;
        sx = (cx * invW * 0.5f + 0.5f) * static_cast<float>(sdl3::kScreenWidth);
        sy = (0.5f - cy * invW * 0.5f) * static_cast<float>(sdl3::kScreenHeight);
        sz = cz * invW * 0.5f + 0.5f;
        return true;
    };

    for (size_t i = 0; i + 2u < count; i += 3u)
    {
        float x0, y0, z0, w0, x1, y1, z1, w1, x2, y2, z2, w2;
        if (!project(verts[i], x0, y0, z0, w0) || !project(verts[i + 1], x1, y1, z1, w1) ||
            !project(verts[i + 2], x2, y2, z2, w2))
        {
            continue;
        }
        const float area = (x1 - x0) * (y2 - y0) - (y1 - y0) * (x2 - x0);
        if (std::fabs(area) < 1e-4f)
        {
            continue;
        }
        const int minX = std::max(0, static_cast<int>(std::floor(std::min({x0, x1, x2}))));
        const int maxX = std::min(sdl3::kScreenWidth - 1, static_cast<int>(std::ceil(std::max({x0, x1, x2}))));
        const int minY = std::max(0, static_cast<int>(std::floor(std::min({y0, y1, y2}))));
        const int maxY = std::min(sdl3::kScreenHeight - 1, static_cast<int>(std::ceil(std::max({y0, y1, y2}))));
        const float invArea = 1.0f / area;

        for (int py = minY; py <= maxY; ++py)
        {
            for (int px = minX; px <= maxX; ++px)
            {
                const float fx = static_cast<float>(px) + 0.5f;
                const float fy = static_cast<float>(py) + 0.5f;
                const float b0 = ((x1 - fx) * (y2 - fy) - (y1 - fy) * (x2 - fx)) * invArea;
                const float b1 = ((x2 - fx) * (y0 - fy) - (y2 - fy) * (x0 - fx)) * invArea;
                const float b2 = 1.0f - b0 - b1;
                if (b0 < 0.0f || b1 < 0.0f || b2 < 0.0f)
                {
                    continue;
                }
                const float z = b0 * z0 + b1 * z1 + b2 * z2;
                const size_t idx = static_cast<size_t>(py) * sdl3::kScreenWidth + static_cast<size_t>(px);
                if (z < 0.0f || z >= gDepthBuf[idx])
                {
                    continue;
                }
                float cr = b0 * verts[i].r + b1 * verts[i + 1].r + b2 * verts[i + 2].r;
                float cg = b0 * verts[i].g + b1 * verts[i + 1].g + b2 * verts[i + 2].g;
                float cb = b0 * verts[i].b + b1 * verts[i + 1].b + b2 * verts[i + 2].b;
                if (tex != nullptr)
                {
                    const float u = b0 * verts[i].u + b1 * verts[i + 1].u + b2 * verts[i + 2].u;
                    const float v = b0 * verts[i].v + b1 * verts[i + 1].v + b2 * verts[i + 2].v;
                    int tx = static_cast<int>(std::floor(u)) % tex->width;
                    int ty = static_cast<int>(std::floor(v)) % tex->height;
                    if (tx < 0)
                    {
                        tx += tex->width;
                    }
                    if (ty < 0)
                    {
                        ty += tex->height;
                    }
                    const uint32_t texel = tex->rgba[static_cast<size_t>(ty) * tex->width + static_cast<size_t>(tx)];
                    if ((texel >> 24) < 128u)
                    {
                        continue;
                    }
                    cr *= static_cast<float>(texel & 0xFFu) / 255.0f;
                    cg *= static_cast<float>((texel >> 8) & 0xFFu) / 255.0f;
                    cb *= static_cast<float>((texel >> 16) & 0xFFu) / 255.0f;
                }
                gDepthBuf[idx] = z;
                const uint32_t r = static_cast<uint32_t>(std::clamp(cr, 0.0f, 1.0f) * 255.0f);
                const uint32_t g = static_cast<uint32_t>(std::clamp(cg, 0.0f, 1.0f) * 255.0f);
                const uint32_t b = static_cast<uint32_t>(std::clamp(cb, 0.0f, 1.0f) * 255.0f);
                gSwBackBuf[idx] = r | (g << 8) | (b << 16) | 0xFF000000u;
            }
        }
    }
}
#endif
} // namespace

namespace sdl3
{
void initRenderer3DContext()
{
    if (gContextReady)
    {
        return;
    }

#if AE_USE_OPENGL
    GLuint vs = compile3DShader(GL_VERTEX_SHADER, k3DVertSrc);
    GLuint fs = compile3DShader(GL_FRAGMENT_SHADER, k3DFragSrc);
    gShaderProg = glCreateProgram();
    glAttachShader(gShaderProg, vs);
    glAttachShader(gShaderProg, fs);
    glLinkProgram(gShaderProg);
    glDeleteShader(vs);
    glDeleteShader(fs);

    GLint prevFbo = 0;
    glGetIntegerv(GL_FRAMEBUFFER_BINDING, &prevFbo);

    glGenFramebuffers(1, &gFbo);
    glBindFramebuffer(GL_FRAMEBUFFER, gFbo);

    glGenTextures(1, &gColorTex);
    glBindTexture(GL_TEXTURE_2D, gColorTex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, kScreenWidth, kScreenHeight, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, gColorTex, 0);

    GLint prevRb = 0;
    glGetIntegerv(GL_RENDERBUFFER_BINDING, &prevRb);
    glGenRenderbuffers(1, &gDepthRb);
    glBindRenderbuffer(GL_RENDERBUFFER, gDepthRb);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, kScreenWidth, kScreenHeight);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, gDepthRb);
    glBindRenderbuffer(GL_RENDERBUFFER, static_cast<GLuint>(prevRb));
    glBindFramebuffer(GL_FRAMEBUFFER, static_cast<GLuint>(prevFbo));

    glGenVertexArrays(1, &gBillboardVao);
    glGenBuffers(1, &gBillboardVbo);
    glBindVertexArray(gBillboardVao);
    glBindBuffer(GL_ARRAY_BUFFER, gBillboardVbo);
    glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(6u * sizeof(GxVertex)), nullptr, GL_DYNAMIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(GxVertex), reinterpret_cast<void*>(0));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(GxVertex), reinterpret_cast<void*>(3 * sizeof(float)));
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 3, GL_FLOAT, GL_FALSE, sizeof(GxVertex), reinterpret_cast<void*>(5 * sizeof(float)));
    glBindVertexArray(0);
#endif

    gContextReady = true;
}

void shutdownRenderer3DContext()
{
    if (!gContextReady)
    {
        return;
    }
#if AE_USE_OPENGL
    for (auto& slot : gTextures)
    {
        if (slot.inUse && slot.glId != 0)
        {
            glDeleteTextures(1, &slot.glId);
        }
    }
    gTextures.clear();
    if (gBillboardVbo != 0)
    {
        glDeleteBuffers(1, &gBillboardVbo);
        gBillboardVbo = 0;
    }
    if (gBillboardVao != 0)
    {
        glDeleteVertexArrays(1, &gBillboardVao);
        gBillboardVao = 0;
    }
    if (gDepthRb != 0)
    {
        glDeleteRenderbuffers(1, &gDepthRb);
        gDepthRb = 0;
    }
    if (gColorTex != 0)
    {
        glDeleteTextures(1, &gColorTex);
        gColorTex = 0;
    }
    if (gFbo != 0)
    {
        glDeleteFramebuffers(1, &gFbo);
        gFbo = 0;
    }
    if (gShaderProg != 0)
    {
        glDeleteProgram(gShaderProg);
        gShaderProg = 0;
    }
#else
    gSwTextures.clear();
#endif
    gContextReady = false;
    g3DActive = false;
}

bool is3DActive()
{
    return g3DActive;
}

const uint32_t* get3DFramebufferRgba()
{
    return gFramebufferRgba;
}
} // namespace sdl3

void init3D(const View3DConfig& config)
{
    if (!gContextReady)
    {
        return;
    }
    g3DActive = true;
    gClearColor[0] = static_cast<float>(std::clamp<int>(config.clearColor.red, 0, 31)) / 31.0f;
    gClearColor[1] = static_cast<float>(std::clamp<int>(config.clearColor.green, 0, 31)) / 31.0f;
    gClearColor[2] = static_cast<float>(std::clamp<int>(config.clearColor.blue, 0, 31)) / 31.0f;
    gClearColor[3] = static_cast<float>(std::clamp<int>(config.clearColor.alpha, 0, 31)) / 31.0f;

    const float fovDeg = static_cast<float>(config.fov > 0 ? config.fov : 70);
    const float aspect = static_cast<float>(config.aspect.raw_value()) / 4096.0f;
    const float zNear = std::max(0.05f, static_cast<float>(config.nearPlane.raw_value()) / 4096.0f);
    const float zFar = static_cast<float>(config.farPlane > 1 ? config.farPlane : 100);
    gProjMatrix = matPerspective(fovDeg, aspect, zNear, zFar);

    gMvTop = 0;
    gMvStack[0] = matIdentity();
    gBoundTex = -1;

    if (config.fogColor.red != -1)
    {
        gFogEnabled = true;
        gFogColor[0] = static_cast<float>(std::clamp<int>(config.fogColor.red, 0, 31)) / 31.0f;
        gFogColor[1] = static_cast<float>(std::clamp<int>(config.fogColor.green, 0, 31)) / 31.0f;
        gFogColor[2] = static_cast<float>(std::clamp<int>(config.fogColor.blue, 0, 31)) / 31.0f;
        gFogStart = std::max(2.0f, zFar * 0.25f);
        gFogEnd = std::max(gFogStart + 5.0f, zFar * 0.85f);
    }
    else
    {
        gFogEnabled = false;
    }

#if AE_USE_OPENGL
    gFrameStarted = false;
    GLint prevFbo = 0;
    glGetIntegerv(GL_FRAMEBUFFER_BINDING, &prevFbo);
    begin3DPassIfNeeded();
    glBindFramebuffer(GL_FRAMEBUFFER, static_cast<GLuint>(prevFbo));
    gFrameStarted = false;
#else
    swClear();
#endif
}

void shutdown3D()
{
    g3DActive = false;
    gBoundTex = -1;
    std::memset(gFramebufferRgba, 0, sizeof(gFramebufferRgba));
}

TextureHandle createTexture3D(uint16_t width, uint16_t height, const void* bitmap, bool isRGBA, bool wrapRepeat)
{
    if (!gContextReady || bitmap == nullptr || width == 0 || height == 0)
    {
        return -1;
    }

    const size_t pixelCount = static_cast<size_t>(width) * static_cast<size_t>(height);
    const uint16_t* src = static_cast<const uint16_t*>(bitmap);

#if AE_USE_OPENGL
    std::vector<uint8_t> rgba(pixelCount * 4u);
    for (size_t i = 0; i < pixelCount; ++i)
    {
        const uint16_t c = src[i];
        rgba[i * 4 + 0] = static_cast<uint8_t>(((c & 0x1Fu) * 255u) / 31u);
        rgba[i * 4 + 1] = static_cast<uint8_t>((((c >> 5) & 0x1Fu) * 255u) / 31u);
        rgba[i * 4 + 2] = static_cast<uint8_t>((((c >> 10) & 0x1Fu) * 255u) / 31u);
        rgba[i * 4 + 3] = (!isRGBA || ((c & 0x8000u) != 0)) ? 255u : 0u;
    }

    GLuint glId = 0;
    glGenTextures(1, &glId);
    glBindTexture(GL_TEXTURE_2D, glId);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    const GLint wrapMode = wrapRepeat ? GL_REPEAT : GL_CLAMP_TO_EDGE;
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, wrapMode);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, wrapMode);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba.data());
    glBindTexture(GL_TEXTURE_2D, 0);

    for (size_t i = 0; i < gTextures.size(); ++i)
    {
        if (!gTextures[i].inUse)
        {
            gTextures[i] = GlTextureSlot{glId, width, height, true};
            return static_cast<TextureHandle>(i);
        }
    }
    gTextures.push_back(GlTextureSlot{glId, width, height, true});
    return static_cast<TextureHandle>(gTextures.size() - 1u);
#else
    (void)wrapRepeat;
    SwTextureSlot slot{};
    slot.width = width;
    slot.height = height;
    slot.inUse = true;
    slot.rgba.resize(pixelCount);
    for (size_t i = 0; i < pixelCount; ++i)
    {
        const uint16_t c = src[i];
        const uint32_t r = ((c & 0x1Fu) * 255u) / 31u;
        const uint32_t g = (((c >> 5) & 0x1Fu) * 255u) / 31u;
        const uint32_t b = (((c >> 10) & 0x1Fu) * 255u) / 31u;
        const uint32_t a = (!isRGBA || ((c & 0x8000u) != 0)) ? 255u : 0u;
        slot.rgba[i] = r | (g << 8) | (b << 16) | (a << 24);
    }
    gSwTextures.push_back(std::move(slot));
    return static_cast<TextureHandle>(gSwTextures.size() - 1u);
#endif
}

void bindTexture3D(TextureHandle tex)
{
    gBoundTex = tex;
}

void destroyTexture3D(TextureHandle tex)
{
#if AE_USE_OPENGL
    if (tex < 0 || static_cast<size_t>(tex) >= gTextures.size())
    {
        return;
    }
    auto& slot = gTextures[static_cast<size_t>(tex)];
    if (slot.inUse)
    {
        if (slot.glId != 0)
        {
            glDeleteTextures(1, &slot.glId);
        }
        slot = GlTextureSlot{};
    }
#else
    if (tex >= 0 && static_cast<size_t>(tex) < gSwTextures.size())
    {
        gSwTextures[static_cast<size_t>(tex)] = SwTextureSlot{};
    }
#endif
    if (gBoundTex == tex)
    {
        gBoundTex = -1;
    }
}

DisplayListHandle registerDisplayList(const uint32_t* gxCommands)
{
    if (!gContextReady || gxCommands == nullptr)
    {
        return 0;
    }
    std::vector<sdl3::GxVertex> verts = sdl3::decodeGxDisplayList(gxCommands);
    if (verts.empty())
    {
        return 0;
    }

#if AE_USE_OPENGL
    auto* mesh = new GlDisplayListMesh{};
    mesh->vertexCount = static_cast<GLsizei>(verts.size());
    glGenVertexArrays(1, &mesh->vao);
    glGenBuffers(1, &mesh->vbo);
    glBindVertexArray(mesh->vao);
    glBindBuffer(GL_ARRAY_BUFFER, mesh->vbo);
    glBufferData(
        GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(verts.size() * sizeof(sdl3::GxVertex)), verts.data(), GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(sdl3::GxVertex), reinterpret_cast<void*>(0));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(sdl3::GxVertex), reinterpret_cast<void*>(3 * sizeof(float)));
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 3, GL_FLOAT, GL_FALSE, sizeof(sdl3::GxVertex), reinterpret_cast<void*>(5 * sizeof(float)));
    glBindVertexArray(0);
    return reinterpret_cast<DisplayListHandle>(mesh);
#else
    auto* mesh = new SwDisplayListMesh{std::move(verts)};
    return reinterpret_cast<DisplayListHandle>(mesh);
#endif
}

void drawDisplayList(DisplayListHandle dl)
{
    if (!gContextReady || !g3DActive || dl == 0)
    {
        return;
    }
#if AE_USE_OPENGL
    const auto* mesh = reinterpret_cast<const GlDisplayListMesh*>(dl);
    if (mesh->vao == 0 || mesh->vertexCount <= 0)
    {
        return;
    }
    begin3DPassIfNeeded();
    bindCommonUniforms();
    glBindVertexArray(mesh->vao);
    glDrawArrays(GL_TRIANGLES, 0, mesh->vertexCount);
    glBindVertexArray(0);
#else
    const auto* mesh = reinterpret_cast<const SwDisplayListMesh*>(dl);
    swRasterizeTriangles(mesh->verts.data(), mesh->verts.size());
#endif
}

void releaseDisplayList(DisplayListHandle dl)
{
    if (dl == 0)
    {
        return;
    }
#if AE_USE_OPENGL
    auto* mesh = reinterpret_cast<GlDisplayListMesh*>(dl);
    if (mesh->vbo != 0)
    {
        glDeleteBuffers(1, &mesh->vbo);
    }
    if (mesh->vao != 0)
    {
        glDeleteVertexArrays(1, &mesh->vao);
    }
    delete mesh;
#else
    delete reinterpret_cast<SwDisplayListMesh*>(dl);
#endif
}

void setCamera3D(const Vec3<ae::q20_12_t>& eye, const Vec3<ae::q20_12_t>& target, const Vec3<ae::q20_12_t>& up)
{
    gMvTop = 0;
    gMvStack[0] = matLookAt(static_cast<float>(eye.x.raw_value()) / 4096.0f,
                            static_cast<float>(eye.y.raw_value()) / 4096.0f,
                            static_cast<float>(eye.z.raw_value()) / 4096.0f,
                            static_cast<float>(target.x.raw_value()) / 4096.0f,
                            static_cast<float>(target.y.raw_value()) / 4096.0f,
                            static_cast<float>(target.z.raw_value()) / 4096.0f,
                            static_cast<float>(up.x.raw_value()) / 4096.0f,
                            static_cast<float>(up.y.raw_value()) / 4096.0f,
                            static_cast<float>(up.z.raw_value()) / 4096.0f);
}

void pushMatrix3D()
{
    if (gMvTop + 1 < static_cast<int>(gMvStack.size()))
    {
        gMvStack[static_cast<size_t>(gMvTop + 1)] = gMvStack[static_cast<size_t>(gMvTop)];
        ++gMvTop;
    }
}

void popMatrix3D()
{
    if (gMvTop > 0)
    {
        --gMvTop;
    }
}

void translate3D(ae::q20_12_t x, ae::q20_12_t y, ae::q20_12_t z)
{
    translateRaw3D(x.raw_value(), y.raw_value(), z.raw_value());
}

void translateRaw3D(int32_t rawX, int32_t rawY, int32_t rawZ)
{
    const Mat4 t = matTranslate(
        static_cast<float>(rawX) / 4096.0f, static_cast<float>(rawY) / 4096.0f, static_cast<float>(rawZ) / 4096.0f);
    gMvStack[static_cast<size_t>(gMvTop)] = matMul(gMvStack[static_cast<size_t>(gMvTop)], t);
}

void rotateX3D(int16_t angle15)
{
    const float rad = (static_cast<float>(angle15) * 2.0f * kPiF) / 32768.0f;
    gMvStack[static_cast<size_t>(gMvTop)] = matMul(gMvStack[static_cast<size_t>(gMvTop)], matRotateX(rad));
}

void rotateY3D(int16_t angle15)
{
    const float rad = (static_cast<float>(angle15) * 2.0f * kPiF) / 32768.0f;
    gMvStack[static_cast<size_t>(gMvTop)] = matMul(gMvStack[static_cast<size_t>(gMvTop)], matRotateY(rad));
}

void rotateZ3D(int16_t angle15)
{
    const float rad = (static_cast<float>(angle15) * 2.0f * kPiF) / 32768.0f;
    gMvStack[static_cast<size_t>(gMvTop)] = matMul(gMvStack[static_cast<size_t>(gMvTop)], matRotateZ(rad));
}

void scale3D(ae::q20_12_t factor)
{
    const float s = static_cast<float>(factor.raw_value()) / 4096.0f;
    gMvStack[static_cast<size_t>(gMvTop)] = matMul(gMvStack[static_cast<size_t>(gMvTop)], matScale(s));
}

int16_t degreesToAngle15(int degrees)
{
    return static_cast<int16_t>((degrees * 32768) / 360);
}

void setPolyFormat3D(uint32_t)
{
}

void drawBillboard3D(ae::q4_12_t x,
                     ae::q4_12_t y,
                     ae::q4_12_t z,
                     ae::q4_12_t halfW,
                     ae::q4_12_t halfH,
                     ae::q12_4_t u0,
                     ae::q12_4_t v0,
                     ae::q12_4_t u1,
                     ae::q12_4_t v1,
                     TextureHandle tex,
                     bool faceCamera,
                     ae::q20_12_t eyeX,
                     ae::q20_12_t eyeZ)
{
    if (!gContextReady || !g3DActive)
    {
        return;
    }

    const float cx = static_cast<float>(x.raw_value()) / 4096.0f;
    const float cy = static_cast<float>(y.raw_value()) / 4096.0f;
    const float cz = static_cast<float>(z.raw_value()) / 4096.0f;
    const float hw = static_cast<float>(halfW.raw_value()) / 4096.0f;
    const float hh = static_cast<float>(halfH.raw_value()) / 4096.0f;

    float rX = 1.0f;
    float rZ = 0.0f;
    if (faceCamera)
    {
        float dx = static_cast<float>(eyeX.raw_value()) / 4096.0f - cx;
        float dz = static_cast<float>(eyeZ.raw_value()) / 4096.0f - cz;
        const float dist = std::sqrt(dx * dx + dz * dz);
        if (dist > 0.001f)
        {
            dx /= dist;
            dz /= dist;
        }
        rX = dz;
        rZ = -dx;
    }

    const float rx = rX * hw;
    const float rz = rZ * hw;
    const float fu0 = static_cast<float>(u0.raw_value()) / 16.0f;
    const float fv0 = static_cast<float>(v0.raw_value()) / 16.0f;
    const float fu1 = static_cast<float>(u1.raw_value()) / 16.0f;
    const float fv1 = static_cast<float>(v1.raw_value()) / 16.0f;

    const sdl3::GxVertex vBL{cx - rx, cy - hh, cz - rz, fu0, fv1, 1.0f, 1.0f, 1.0f};
    const sdl3::GxVertex vBR{cx + rx, cy - hh, cz + rz, fu1, fv1, 1.0f, 1.0f, 1.0f};
    const sdl3::GxVertex vTR{cx + rx, cy + hh, cz + rz, fu1, fv0, 1.0f, 1.0f, 1.0f};
    const sdl3::GxVertex vTL{cx - rx, cy + hh, cz - rz, fu0, fv0, 1.0f, 1.0f, 1.0f};
    const sdl3::GxVertex quadTris[6] = {vBL, vBR, vTR, vBL, vTR, vTL};

    if (tex >= 0)
    {
        gBoundTex = tex;
    }
#if AE_USE_OPENGL
    begin3DPassIfNeeded();
    bindCommonUniforms();
    glBindVertexArray(gBillboardVao);
    glBindBuffer(GL_ARRAY_BUFFER, gBillboardVbo);
    glBufferSubData(GL_ARRAY_BUFFER, 0, sizeof(quadTris), quadTris);
    glDrawArrays(GL_TRIANGLES, 0, 6);
    glBindVertexArray(0);
#else
    swRasterizeTriangles(quadTris, 6);
#endif
}

void flush3D()
{
    if (!gContextReady || !g3DActive)
    {
        return;
    }
#if AE_USE_OPENGL
    if (!gFrameStarted)
    {
        return;
    }
    GLint prevFbo = 0;
    glGetIntegerv(GL_FRAMEBUFFER_BINDING, &prevFbo);
    glBindFramebuffer(GL_FRAMEBUFFER, gFbo);
    glFinish();
    glReadPixels(0, 0, sdl3::kScreenWidth, sdl3::kScreenHeight, GL_RGBA, GL_UNSIGNED_BYTE, gReadbackTmp);

    // Flip vertically from OpenGL bottom-up to NDS top-down
    for (int y = 0; y < sdl3::kScreenHeight; ++y)
    {
        const int srcRow = (sdl3::kScreenHeight - 1) - y;
        std::memcpy(&gFramebufferRgba[y * sdl3::kScreenWidth],
                    &gReadbackTmp[srcRow * sdl3::kScreenWidth],
                    static_cast<size_t>(sdl3::kScreenWidth) * sizeof(uint32_t));
    }

    gFrameStarted = false;
    glBindFramebuffer(GL_FRAMEBUFFER, static_cast<GLuint>(prevFbo));
#else
    std::memcpy(gFramebufferRgba, gSwBackBuf, sizeof(gFramebufferRgba));
    swClear();
#endif
}

} // namespace aegis::hal
