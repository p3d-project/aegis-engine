/**
 * @file    Renderer3DSdl3.cpp
 * @brief   Multi-platform SDL3 3D renderer (OpenGL 3.3 Core / WebGL 2.0).
 * @author  Taha Rashid (TheBossT910 / thebosst)
 */

#include "hal/Renderer3D.hpp"
#include "platform/sdl3/GxDecoderSdl3.hpp"
#include "platform/sdl3/Sdl3Internal.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <numbers>
#include <vector>

namespace aegis::hal
{
namespace
{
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
    const float f = 1.0f / std::tan((fovDeg * 0.5f) * (std::numbers::pi_v<float> / 180.0f));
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
GLint gLocProj = -1;
GLint gLocModelView = -1;
GLint gLocFogEnabled = -1;
GLint gLocFogColor = -1;
GLint gLocFogStart = -1;
GLint gLocFogEnd = -1;
GLint gLocTex = -1;
GLint gLocUseTex = -1;
GLint gLocTexSize = -1;
GLuint gBillboardVao = 0;
GLuint gBillboardVbo = 0;
std::vector<GlTextureSlot> gTextures;
uint32_t gReadbackTmp[sdl3::kScreenWidth * sdl3::kScreenHeight]{};

#if AE_USE_GLES3
#define AE_SHADER_HEADER "#version 300 es\nprecision highp float;\n"
#else
#define AE_SHADER_HEADER "#version 330 core\n"
#endif

constexpr const char* k3DVertSrc = AE_SHADER_HEADER R"(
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

constexpr const char* k3DFragSrc = AE_SHADER_HEADER R"(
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

#undef AE_SHADER_HEADER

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
    glUniformMatrix4fv(gLocProj, 1, GL_FALSE, gProjMatrix.m);
    glUniformMatrix4fv(gLocModelView, 1, GL_FALSE, gMvStack[gMvTop].m);
    glUniform1i(gLocFogEnabled, gFogEnabled ? 1 : 0);
    glUniform3fv(gLocFogColor, 1, gFogColor);
    glUniform1f(gLocFogStart, gFogStart);
    glUniform1f(gLocFogEnd, gFogEnd);

    if (gBoundTex >= 0 && static_cast<size_t>(gBoundTex) < gTextures.size() &&
        gTextures[static_cast<size_t>(gBoundTex)].inUse)
    {
        const auto& slot = gTextures[static_cast<size_t>(gBoundTex)];
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, slot.glId);
        glUniform1i(gLocTex, 0);
        glUniform1i(gLocUseTex, 1);
        glUniform2f(gLocTexSize, static_cast<float>(slot.width), static_cast<float>(slot.height));
    }
    else
    {
        glUniform1i(gLocUseTex, 0);
        glUniform2f(gLocTexSize, 1.0f, 1.0f);
    }
}
} // namespace

namespace sdl3
{
void initRenderer3DContext()
{
    if (gContextReady)
    {
        return;
    }

    gShaderProg = linkGlProgram(k3DVertSrc, k3DFragSrc, "Renderer3DSdl3");
    if (gShaderProg == 0)
    {
        return;
    }

    gLocProj = glGetUniformLocation(gShaderProg, "uProj");
    gLocModelView = glGetUniformLocation(gShaderProg, "uModelView");
    gLocFogEnabled = glGetUniformLocation(gShaderProg, "uFogEnabled");
    gLocFogColor = glGetUniformLocation(gShaderProg, "uFogColor");
    gLocFogStart = glGetUniformLocation(gShaderProg, "uFogStart");
    gLocFogEnd = glGetUniformLocation(gShaderProg, "uFogEnd");
    gLocTex = glGetUniformLocation(gShaderProg, "uTex");
    gLocUseTex = glGetUniformLocation(gShaderProg, "uUseTex");
    gLocTexSize = glGetUniformLocation(gShaderProg, "uTexSize");

    glGenFramebuffers(1, &gFbo);
    glBindFramebuffer(GL_FRAMEBUFFER, gFbo);

    glGenTextures(1, &gColorTex);
    glBindTexture(GL_TEXTURE_2D, gColorTex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, kScreenWidth, kScreenHeight, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, gColorTex, 0);

    glGenRenderbuffers(1, &gDepthRb);
    glBindRenderbuffer(GL_RENDERBUFFER, gDepthRb);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, kScreenWidth, kScreenHeight);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, gDepthRb);
    glBindRenderbuffer(GL_RENDERBUFFER, 0);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);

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

    gContextReady = true;
}

void shutdownRenderer3DContext()
{
    if (!gContextReady)
    {
        return;
    }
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

    gFrameStarted = false;
}

void shutdown3D()
{
    if (gContextReady)
    {
        for (auto& slot : gTextures)
        {
            if (slot.inUse && slot.glId != 0)
            {
                glDeleteTextures(1, &slot.glId);
            }
        }
    }
    gTextures.clear();
    g3DActive = false;
    gFrameStarted = false;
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
}

void bindTexture3D(TextureHandle tex)
{
    gBoundTex = tex;
}

void destroyTexture3D(TextureHandle tex)
{
    if (tex < 0 || static_cast<size_t>(tex) >= gTextures.size())
    {
        return;
    }
    auto& slot = gTextures[static_cast<size_t>(tex)];
    if (slot.inUse)
    {
        if (gContextReady && slot.glId != 0)
        {
            glDeleteTextures(1, &slot.glId);
        }
        slot = GlTextureSlot{};
    }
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
}

void drawDisplayList(DisplayListHandle dl)
{
    if (!gContextReady || !g3DActive || dl == 0)
    {
        return;
    }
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
}

void releaseDisplayList(DisplayListHandle dl)
{
    if (dl == 0)
    {
        return;
    }
    auto* mesh = reinterpret_cast<GlDisplayListMesh*>(dl);
    if (gContextReady)
    {
        if (mesh->vbo != 0)
        {
            glDeleteBuffers(1, &mesh->vbo);
        }
        if (mesh->vao != 0)
        {
            glDeleteVertexArrays(1, &mesh->vao);
        }
    }
    delete mesh;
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
    const float rad = (static_cast<float>(angle15) * 2.0f * std::numbers::pi_v<float>) / 32768.0f;
    gMvStack[static_cast<size_t>(gMvTop)] = matMul(gMvStack[static_cast<size_t>(gMvTop)], matRotateX(rad));
}

void rotateY3D(int16_t angle15)
{
    const float rad = (static_cast<float>(angle15) * 2.0f * std::numbers::pi_v<float>) / 32768.0f;
    gMvStack[static_cast<size_t>(gMvTop)] = matMul(gMvStack[static_cast<size_t>(gMvTop)], matRotateY(rad));
}

void rotateZ3D(int16_t angle15)
{
    const float rad = (static_cast<float>(angle15) * 2.0f * std::numbers::pi_v<float>) / 32768.0f;
    gMvStack[static_cast<size_t>(gMvTop)] = matMul(gMvStack[static_cast<size_t>(gMvTop)], matRotateZ(rad));
}

void multMatrix3x3_3D(const int32_t m[9])
{
    Mat4 rot = matIdentity();
    rot.m[0] = static_cast<float>(m[0]) / 4096.0f;
    rot.m[1] = static_cast<float>(m[1]) / 4096.0f;
    rot.m[2] = static_cast<float>(m[2]) / 4096.0f;
    rot.m[4] = static_cast<float>(m[3]) / 4096.0f;
    rot.m[5] = static_cast<float>(m[4]) / 4096.0f;
    rot.m[6] = static_cast<float>(m[5]) / 4096.0f;
    rot.m[8] = static_cast<float>(m[6]) / 4096.0f;
    rot.m[9] = static_cast<float>(m[7]) / 4096.0f;
    rot.m[10] = static_cast<float>(m[8]) / 4096.0f;
    gMvStack[static_cast<size_t>(gMvTop)] = matMul(gMvStack[static_cast<size_t>(gMvTop)], rot);
}

void scale3D(ae::q20_12_t factor)
{
    const float s = static_cast<float>(factor.raw_value()) / 4096.0f;
    gMvStack[static_cast<size_t>(gMvTop)] = matMul(gMvStack[static_cast<size_t>(gMvTop)], matScale(s));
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
            rX = dz;
            rZ = -dx;
        }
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
    begin3DPassIfNeeded();
    bindCommonUniforms();
    glBindVertexArray(gBillboardVao);
    glBindBuffer(GL_ARRAY_BUFFER, gBillboardVbo);
    glBufferSubData(GL_ARRAY_BUFFER, 0, sizeof(quadTris), quadTris);
    glDrawArrays(GL_TRIANGLES, 0, 6);
    glBindVertexArray(0);
}

void flush3D()
{
    if (!gContextReady || !g3DActive)
    {
        return;
    }
    if (!gFrameStarted)
    {
        begin3DPassIfNeeded();
    }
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
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

} // namespace aegis::hal
