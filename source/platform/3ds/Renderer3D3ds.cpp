/**
 * @file    Renderer3D3ds.cpp
 * @brief   Native Nintendo 3DS (citro3d / PICA200 hardware GPU) implementation of aegis::hal::Renderer3D.
 * @author  Taha Rashid (TheBossT910 / thebosst)
 */

#include "hal/Renderer3D.hpp"
#include "platform/3ds/CtrInternal.hpp"
#include "platform/sdl3/GxDecoderSdl3.hpp"
#include "utils/MathUtils.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <vector>

namespace aegis::hal
{
namespace
{
constexpr float kPiF = 3.14159265358979323846f;
constexpr u32 kTexSwizzleFlags3D = GX_TRANSFER_FLIP_VERT(0) | GX_TRANSFER_OUT_TILED(1) | GX_TRANSFER_RAW_COPY(0) |
                                   GX_TRANSFER_IN_FORMAT(GX_TRANSFER_FMT_RGBA8) |
                                   GX_TRANSFER_OUT_FORMAT(GX_TRANSFER_FMT_RGBA8) |
                                   GX_TRANSFER_SCALING(GX_TRANSFER_SCALE_NO);

struct CtrTextureSlot
{
    C3D_Tex tex{};
    uint16_t width = 8;
    uint16_t height = 8;
    bool inUse = false;
};

struct CtrDisplayListMesh
{
    ctr::PicaVertex* verts = nullptr;
    int vertexCount = 0;
};

struct QueuedDrawCmd
{
    ctr::PicaVertex* verts = nullptr;
    int vertexCount = 0;
    C3D_Mtx modelView{};
    TextureHandle tex = -1;
};

bool g3DActive = false;
C3D_Mtx gProjMtx{};
std::array<C3D_Mtx, 32> gMvStack{};
int gMvTop = 0;

std::vector<CtrTextureSlot> gTextures;
TextureHandle gBoundTex = -1;
std::vector<QueuedDrawCmd> gDrawQueue;

// Dynamic linear vertex scratch pool for billboards (per frame)
constexpr size_t kMaxBillboardVerts = 2048;
ctr::PicaVertex* gBillboardPool = nullptr;
size_t gBillboardPoolUsed = 0;

inline uint32_t rgb555ToPicaRgba(uint16_t c, uint8_t alpha = 255)
{
    const uint32_t r = ((c & 0x1Fu) * 255u) / 31u;
    const uint32_t g = (((c >> 5) & 0x1Fu) * 255u) / 31u;
    const uint32_t b = (((c >> 10) & 0x1Fu) * 255u) / 31u;
    return (r << 24) | (g << 16) | (b << 8) | static_cast<uint32_t>(alpha);
}

uint16_t clampPicaTexDim(int dim)
{
    int p = 8;
    while (p < dim && p < 1024)
    {
        p <<= 1;
    }
    return static_cast<uint16_t>(std::clamp(p, 8, 1024));
}

bool decodeNdsTextureToPicaRgba(TextureFormat format,
                                int width,
                                int height,
                                const void* texData,
                                const void* palData,
                                bool color0Transparent,
                                std::vector<uint32_t>& outRgba)
{
    outRgba.assign(static_cast<size_t>(width) * static_cast<size_t>(height), 0x000000FFu);
    if (texData == nullptr)
    {
        return false;
    }
    const auto* bytes = static_cast<const uint8_t*>(texData);
    const auto* pal = static_cast<const uint16_t*>(palData);
    const size_t totalPx = static_cast<size_t>(width) * static_cast<size_t>(height);

    switch (format)
    {
    case TextureFormat::RGBA16:
    {
        const auto* words = static_cast<const uint16_t*>(texData);
        for (size_t i = 0; i < totalPx; ++i)
        {
            const uint16_t c = words[i];
            const uint8_t a = (c & 0x8000u) ? 255u : 0u;
            outRgba[i] = rgb555ToPicaRgba(c, a);
        }
        return true;
    }
    case TextureFormat::PAL256:
    {
        if (pal == nullptr)
            return false;
        for (size_t i = 0; i < totalPx; ++i)
        {
            const uint8_t idx = bytes[i];
            outRgba[i] = (color0Transparent && idx == 0) ? 0u : rgb555ToPicaRgba(pal[idx], 255u);
        }
        return true;
    }
    case TextureFormat::PAL16:
    {
        if (pal == nullptr)
            return false;
        for (size_t i = 0; i < totalPx; ++i)
        {
            const uint8_t b = bytes[i >> 1];
            const uint8_t idx = ((i & 1u) == 0) ? (b & 0x0Fu) : ((b >> 4) & 0x0Fu);
            outRgba[i] = (color0Transparent && idx == 0) ? 0u : rgb555ToPicaRgba(pal[idx], 255u);
        }
        return true;
    }
    case TextureFormat::PAL4:
    {
        if (pal == nullptr)
            return false;
        for (size_t i = 0; i < totalPx; ++i)
        {
            const uint8_t b = bytes[i >> 2];
            const uint8_t idx = (b >> ((i & 3u) * 2u)) & 0x03u;
            outRgba[i] = (color0Transparent && idx == 0) ? 0u : rgb555ToPicaRgba(pal[idx], 255u);
        }
        return true;
    }
    case TextureFormat::A3I5:
    {
        if (pal == nullptr)
            return false;
        for (size_t i = 0; i < totalPx; ++i)
        {
            const uint8_t v = bytes[i];
            const uint8_t idx = v & 0x1Fu;
            const uint8_t a = static_cast<uint8_t>(((v >> 5) & 0x07u) * 255u / 7u);
            outRgba[i] = rgb555ToPicaRgba(pal[idx], a);
        }
        return true;
    }
    case TextureFormat::A5I3:
    {
        if (pal == nullptr)
            return false;
        for (size_t i = 0; i < totalPx; ++i)
        {
            const uint8_t v = bytes[i];
            const uint8_t idx = v & 0x07u;
            const uint8_t a = static_cast<uint8_t>(((v >> 3) & 0x1Fu) * 255u / 31u);
            outRgba[i] = rgb555ToPicaRgba(pal[idx], a);
        }
        return true;
    }
    }
    return false;
}
} // namespace

namespace ctr
{
bool is3DActive3ds()
{
    return g3DActive;
}

void render3DPass3ds(int viewportX, int viewportY, int viewportW, int viewportH)
{
    if (!g3DActive)
    {
        return;
    }

    // 3DS render target coordinates are rotated 90 degrees (240 wide x 400 tall in GPU memory).
    const u32 vpX = static_cast<u32>(kTopHeight - (viewportY + viewportH));
    const u32 vpY = static_cast<u32>(viewportX);
    C3D_SetViewport(vpX, vpY, static_cast<u32>(viewportH), static_cast<u32>(viewportW));

    bindSharedShader3ds();
    C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER, getProjUniformLoc(), &gProjMtx);

    C3D_DepthTest(true, GPU_LEQUAL, GPU_WRITE_ALL);
    C3D_AlphaTest(true, GPU_GREATER, 127);
    C3D_CullFace(GPU_CULL_NONE);
    C3D_AlphaBlend(GPU_BLEND_ADD, GPU_BLEND_ADD, GPU_ONE, GPU_ZERO, GPU_ONE, GPU_ZERO);
    C3D_FogGasMode(GPU_NO_FOG, GPU_PLAIN_DENSITY, false);

    if (gBillboardPool != nullptr && gBillboardPoolUsed > 0)
    {
        GSPGPU_FlushDataCache(gBillboardPool, static_cast<u32>(gBillboardPoolUsed * sizeof(PicaVertex)));
    }

    for (const auto& cmd : gDrawQueue)
    {
        if (cmd.verts == nullptr || cmd.vertexCount <= 0)
        {
            continue;
        }

        C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER, getModelViewUniformLoc(), &cmd.modelView);

        C3D_TexEnv* env = C3D_GetTexEnv(0);
        C3D_TexEnvInit(env);
        if (cmd.tex >= 0 && static_cast<size_t>(cmd.tex) < gTextures.size() &&
            gTextures[static_cast<size_t>(cmd.tex)].inUse)
        {
            auto& slot = gTextures[static_cast<size_t>(cmd.tex)];
            C3D_TexBind(0, &slot.tex);
            C3D_FVUnifSet(GPU_VERTEX_SHADER,
                          getTexInvSizeUniformLoc(),
                          1.0f / static_cast<float>(slot.width),
                          1.0f / static_cast<float>(slot.height),
                          0.0f,
                          0.0f);
            C3D_TexEnvSrc(env, C3D_Both, GPU_TEXTURE0, GPU_PRIMARY_COLOR, GPU_PRIMARY_COLOR);
            C3D_TexEnvFunc(env, C3D_Both, GPU_MODULATE);
        }
        else
        {
            C3D_FVUnifSet(GPU_VERTEX_SHADER, getTexInvSizeUniformLoc(), 1.0f, 1.0f, 0.0f, 0.0f);
            C3D_TexEnvSrc(env, C3D_Both, GPU_PRIMARY_COLOR, GPU_PRIMARY_COLOR, GPU_PRIMARY_COLOR);
            C3D_TexEnvFunc(env, C3D_Both, GPU_REPLACE);
        }

        C3D_BufInfo bufInfo;
        BufInfo_Init(&bufInfo);
        BufInfo_Add(&bufInfo, cmd.verts, sizeof(PicaVertex), 3, 0x210);
        C3D_SetBufInfo(&bufInfo);
        C3D_DrawArrays(GPU_TRIANGLES, 0, cmd.vertexCount);
    }

    gDrawQueue.clear();
    gBillboardPoolUsed = 0;
}
} // namespace ctr

void init3D(const Config3D& config)
{
    g3DActive = true;
    gMvTop = 0;
    Mtx_Identity(&gMvStack[0]);
    gDrawQueue.clear();
    gBillboardPoolUsed = 0;

    if (gBillboardPool == nullptr)
    {
        gBillboardPool = static_cast<ctr::PicaVertex*>(linearAlloc(kMaxBillboardVerts * sizeof(ctr::PicaVertex)));
    }

    const float fovRad = (static_cast<float>(config.fovDegrees) * kPiF) / 180.0f;
    const float aspect = static_cast<float>(config.aspectRatio.raw_value()) / 4096.0f;
    const float zNear = static_cast<float>(config.nearPlane.raw_value()) / 4096.0f;
    const float zFar = static_cast<float>(config.farPlane.raw_value()) / 4096.0f;
    Mtx_PerspTilt(&gProjMtx, fovRad, aspect > 0.01f ? aspect : (4.0f / 3.0f), zNear, zFar, false);
}

void shutdown3D()
{
    g3DActive = false;
    gBoundTex = -1;
    gDrawQueue.clear();
    gBillboardPoolUsed = 0;
    if (gBillboardPool != nullptr)
    {
        linearFree(gBillboardPool);
        gBillboardPool = nullptr;
    }
    resetTextures3D();
}

void resetTextures3D()
{
    for (auto& slot : gTextures)
    {
        if (slot.inUse)
        {
            C3D_TexDelete(&slot.tex);
            slot.inUse = false;
        }
    }
    gTextures.clear();
    gBoundTex = -1;
}

TextureHandle uploadTexture3D(TextureFormat format,
                              int width,
                              int height,
                              const void* texData,
                              const void* palData,
                              bool repeatS,
                              bool repeatT,
                              bool color0Transparent)
{
    if (width <= 0 || height <= 0 || texData == nullptr)
    {
        return -1;
    }

    std::vector<uint32_t> decoded;
    if (!decodeNdsTextureToPicaRgba(format, width, height, texData, palData, color0Transparent, decoded))
    {
        return -1;
    }

    const uint16_t texW = clampPicaTexDim(width);
    const uint16_t texH = clampPicaTexDim(height);

    CtrTextureSlot slot{};
    if (!C3D_TexInit(&slot.tex, texW, texH, GPU_RGBA8))
    {
        return -1;
    }
    C3D_TexSetFilter(&slot.tex, GPU_NEAREST, GPU_NEAREST);
    C3D_TexSetWrap(&slot.tex, repeatS ? GPU_REPEAT : GPU_CLAMP_TO_EDGE, repeatT ? GPU_REPEAT : GPU_CLAMP_TO_EDGE);

    uint32_t* staging = static_cast<uint32_t*>(linearAlloc(static_cast<size_t>(texW) * texH * sizeof(uint32_t)));
    if (staging == nullptr)
    {
        C3D_TexDelete(&slot.tex);
        return -1;
    }
    std::memset(staging, 0, static_cast<size_t>(texW) * texH * sizeof(uint32_t));
    const int copyW = std::min<int>(width, texW);
    const int copyH = std::min<int>(height, texH);
    for (int y = 0; y < copyH; ++y)
    {
        std::memcpy(&staging[static_cast<size_t>(y) * texW],
                    &decoded[static_cast<size_t>(y) * width],
                    static_cast<size_t>(copyW) * sizeof(uint32_t));
    }
    GSPGPU_FlushDataCache(staging, static_cast<u32>(static_cast<size_t>(texW) * texH * sizeof(uint32_t)));
    C3D_SyncDisplayTransfer(reinterpret_cast<u32*>(staging),
                            GX_BUFFER_DIM(texW, texH),
                            static_cast<u32*>(slot.tex.data),
                            GX_BUFFER_DIM(texW, texH),
                            kTexSwizzleFlags3D);
    linearFree(staging);

    slot.width = texW;
    slot.height = texH;
    slot.inUse = true;

    const TextureHandle handle = static_cast<TextureHandle>(gTextures.size());
    gTextures.push_back(slot);
    return handle;
}

void bindTexture3D(TextureHandle handle)
{
    gBoundTex = handle;
}

DisplayListHandle compileDisplayList(const uint32_t* gxList)
{
    if (gxList == nullptr)
    {
        return 0;
    }
    std::vector<sdl3::GxVertex> decoded;
    sdl3::decodeGxDisplayList(gxList, decoded);
    if (decoded.empty())
    {
        return 0;
    }

    auto* verts = static_cast<ctr::PicaVertex*>(linearAlloc(decoded.size() * sizeof(ctr::PicaVertex)));
    if (verts == nullptr)
    {
        return 0;
    }
    for (size_t i = 0; i < decoded.size(); ++i)
    {
        const auto& s = decoded[i];
        verts[i] = {s.x, s.y, s.z, s.u, s.v, s.r, s.g, s.b};
    }
    GSPGPU_FlushDataCache(verts, static_cast<u32>(decoded.size() * sizeof(ctr::PicaVertex)));

    auto* mesh = new CtrDisplayListMesh{verts, static_cast<int>(decoded.size())};
    return reinterpret_cast<DisplayListHandle>(mesh);
}

void drawDisplayList(DisplayListHandle dl)
{
    if (!g3DActive || dl == 0)
    {
        return;
    }
    const auto* mesh = reinterpret_cast<const CtrDisplayListMesh*>(dl);
    if (mesh->verts == nullptr || mesh->vertexCount <= 0)
    {
        return;
    }
    gDrawQueue.push_back(
        QueuedDrawCmd{mesh->verts, mesh->vertexCount, gMvStack[static_cast<size_t>(gMvTop)], gBoundTex});
}

void releaseDisplayList(DisplayListHandle dl)
{
    if (dl == 0)
    {
        return;
    }
    auto* mesh = reinterpret_cast<CtrDisplayListMesh*>(dl);
    if (mesh->verts != nullptr)
    {
        linearFree(mesh->verts);
    }
    delete mesh;
}

void setCamera3D(const Vec3<ae::q20_12_t>& eye, const Vec3<ae::q20_12_t>& target, const Vec3<ae::q20_12_t>& up)
{
    gMvTop = 0;
    C3D_FVec vEye = FVec3_New(static_cast<float>(eye.x.raw_value()) / 4096.0f,
                              static_cast<float>(eye.y.raw_value()) / 4096.0f,
                              static_cast<float>(eye.z.raw_value()) / 4096.0f);
    C3D_FVec vTarget = FVec3_New(static_cast<float>(target.x.raw_value()) / 4096.0f,
                                 static_cast<float>(target.y.raw_value()) / 4096.0f,
                                 static_cast<float>(target.z.raw_value()) / 4096.0f);
    C3D_FVec vUp = FVec3_New(static_cast<float>(up.x.raw_value()) / 4096.0f,
                             static_cast<float>(up.y.raw_value()) / 4096.0f,
                             static_cast<float>(up.z.raw_value()) / 4096.0f);
    Mtx_LookAt(&gMvStack[0], vEye, vTarget, vUp, false);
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
    Mtx_Translate(&gMvStack[static_cast<size_t>(gMvTop)],
                  static_cast<float>(rawX) / 4096.0f,
                  static_cast<float>(rawY) / 4096.0f,
                  static_cast<float>(rawZ) / 4096.0f,
                  true);
}

void rotateX3D(int16_t angle15)
{
    const float rad = (static_cast<float>(angle15) * 2.0f * kPiF) / 32768.0f;
    Mtx_RotateX(&gMvStack[static_cast<size_t>(gMvTop)], rad, true);
}

void rotateY3D(int16_t angle15)
{
    const float rad = (static_cast<float>(angle15) * 2.0f * kPiF) / 32768.0f;
    Mtx_RotateY(&gMvStack[static_cast<size_t>(gMvTop)], rad, true);
}

void rotateZ3D(int16_t angle15)
{
    const float rad = (static_cast<float>(angle15) * 2.0f * kPiF) / 32768.0f;
    Mtx_RotateZ(&gMvStack[static_cast<size_t>(gMvTop)], rad, true);
}

void scale3D(ae::q20_12_t factor)
{
    const float s = static_cast<float>(factor.raw_value()) / 4096.0f;
    Mtx_Scale(&gMvStack[static_cast<size_t>(gMvTop)], s, s, s);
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
    if (!g3DActive || gBillboardPool == nullptr || gBillboardPoolUsed + 6 > kMaxBillboardVerts)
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

    ctr::PicaVertex* dst = gBillboardPool + gBillboardPoolUsed;
    const ctr::PicaVertex vBL{cx - rx, cy - hh, cz - rz, fu0, fv1, 1.0f, 1.0f, 1.0f};
    const ctr::PicaVertex vBR{cx + rx, cy - hh, cz + rz, fu1, fv1, 1.0f, 1.0f, 1.0f};
    const ctr::PicaVertex vTR{cx + rx, cy + hh, cz + rz, fu1, fv0, 1.0f, 1.0f, 1.0f};
    const ctr::PicaVertex vTL{cx - rx, cy + hh, cz - rz, fu0, fv0, 1.0f, 1.0f, 1.0f};
    dst[0] = vBL;
    dst[1] = vBR;
    dst[2] = vTR;
    dst[3] = vBL;
    dst[4] = vTR;
    dst[5] = vTL;
    gBillboardPoolUsed += 6;

    const TextureHandle useTex = (tex >= 0) ? tex : gBoundTex;
    gDrawQueue.push_back(QueuedDrawCmd{dst, 6, gMvStack[static_cast<size_t>(gMvTop)], useTex});
}

void flush3D()
{
    // Hardware PICA200 rendering executes inside System3ds::endFrame() within C3D_FrameBegin/End.
}

} // namespace aegis::hal
