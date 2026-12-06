/**
 * @file    System3ds.cpp
 * @brief   Native Nintendo 3DS (libctru + citro3d) implementation of aegis::hal::System.
 * @author  Taha Rashid (TheBossT910 / thebosst)
 */

#include "hal/System.hpp"
#include "platform/3ds/CtrInternal.hpp"

#include "aegis_3d_shbin.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <string>
#include <sys/stat.h>

namespace aegis::hal
{
namespace
{
constexpr u32 kDisplayTransferFlags = GX_TRANSFER_FLIP_VERT(0) | GX_TRANSFER_OUT_TILED(0) | GX_TRANSFER_RAW_COPY(0) |
                                      GX_TRANSFER_IN_FORMAT(GX_TRANSFER_FMT_RGBA8) |
                                      GX_TRANSFER_OUT_FORMAT(GX_TRANSFER_FMT_RGB8) |
                                      GX_TRANSFER_SCALING(GX_TRANSFER_SCALE_NO);

constexpr u32 kTexSwizzleFlags = GX_TRANSFER_FLIP_VERT(1) | GX_TRANSFER_OUT_TILED(1) | GX_TRANSFER_RAW_COPY(0) |
                                 GX_TRANSFER_IN_FORMAT(GX_TRANSFER_FMT_RGBA8) |
                                 GX_TRANSFER_OUT_FORMAT(GX_TRANSFER_FMT_RGBA8) |
                                 GX_TRANSFER_SCALING(GX_TRANSFER_SCALE_NO);

C3D_RenderTarget* gTopTarget = nullptr;
C3D_RenderTarget* gBotTarget = nullptr;

DVLB_s* gDvlb = nullptr;
shaderProgram_s gShaderProgram{};
int gProjLoc = -1;
int gModelViewLoc = -1;
int gTexInvSizeLoc = -1;
C3D_AttrInfo gAttrInfo{};

C3D_Tex gScreenTex[2]{};
uint32_t* gScreenStaging[2] = {nullptr, nullptr};
ctr::PicaVertex* gQuadVbo = nullptr;

volatile int32_t gFrameCounter = 0;
bool gQuitRequested = false;
bool gGfxReady = false;

std::string resolveDataPath3ds(int argc, char* argv[])
{
    const char* candidates[] = {
        "romfs:/data/",
        "sdmc:/3ds/persona-3-dual/data/",
        "sdmc:/data/",
        "./data/",
    };
    struct stat st{};
    for (const char* cand : candidates)
    {
        const std::string probe = std::string(cand) + "db/assets_db.bin";
        if (stat(probe.c_str(), &st) == 0)
        {
            return cand;
        }
    }
    if (argc > 0 && argv != nullptr && argv[0] != nullptr)
    {
        std::string exe(argv[0]);
        const size_t slash = exe.find_last_of('/');
        if (slash != std::string::npos)
        {
            const std::string beside = exe.substr(0, slash + 1) + "data/";
            const std::string probe = beside + "db/assets_db.bin";
            if (stat(probe.c_str(), &st) == 0)
            {
                return beside;
            }
        }
    }
    return "sdmc:/3ds/persona-3-dual/data/";
}

void upload2DScreenTex(int idx)
{
    if (gScreenStaging[idx] == nullptr)
    {
        return;
    }
    GSPGPU_FlushDataCache(gScreenStaging[idx], 256u * 256u * sizeof(uint32_t));
    C3D_SyncDisplayTransfer(reinterpret_cast<u32*>(gScreenStaging[idx]),
                            GX_BUFFER_DIM(256, 256),
                            static_cast<u32*>(gScreenTex[idx].data),
                            GX_BUFFER_DIM(256, 256),
                            kTexSwizzleFlags);
}
} // namespace

namespace ctr
{
int getProjUniformLoc()
{
    return gProjLoc;
}

int getModelViewUniformLoc()
{
    return gModelViewLoc;
}

int getTexInvSizeUniformLoc()
{
    return gTexInvSizeLoc;
}

void bindSharedShader3ds()
{
    C3D_BindProgram(&gShaderProgram);
    C3D_SetAttrInfo(&gAttrInfo);
}

bool initGpu3ds()
{
    gDvlb = DVLB_ParseFile(const_cast<u32*>(reinterpret_cast<const u32*>(aegis_3d_shbin)), aegis_3d_shbin_size);
    if (gDvlb == nullptr)
    {
        return false;
    }
    shaderProgramInit(&gShaderProgram);
    shaderProgramSetVsh(&gShaderProgram, &gDvlb->DVLE[0]);

    gProjLoc = shaderInstanceGetUniformLocation(gShaderProgram.vertexShader, "projection");
    gModelViewLoc = shaderInstanceGetUniformLocation(gShaderProgram.vertexShader, "modelView");
    gTexInvSizeLoc = shaderInstanceGetUniformLocation(gShaderProgram.vertexShader, "texInvSize");

    AttrInfo_Init(&gAttrInfo);
    AttrInfo_AddLoader(&gAttrInfo, 0, GPU_FLOAT, 3); // v0 = position
    AttrInfo_AddLoader(&gAttrInfo, 1, GPU_FLOAT, 2); // v1 = texcoord
    AttrInfo_AddLoader(&gAttrInfo, 2, GPU_FLOAT, 3); // v2 = color

    gQuadVbo = static_cast<PicaVertex*>(linearAlloc(12u * sizeof(PicaVertex)));
    if (gQuadVbo == nullptr)
    {
        return false;
    }

    for (int i = 0; i < 2; ++i)
    {
        if (!C3D_TexInit(&gScreenTex[i], 256, 256, GPU_RGBA8))
        {
            return false;
        }
        C3D_TexSetFilter(&gScreenTex[i], GPU_NEAREST, GPU_NEAREST);
        C3D_TexSetWrap(&gScreenTex[i], GPU_CLAMP_TO_EDGE, GPU_CLAMP_TO_EDGE);
        gScreenStaging[i] = static_cast<uint32_t*>(linearAlloc(256u * 256u * sizeof(uint32_t)));
        if (gScreenStaging[i] == nullptr)
        {
            return false;
        }
        std::memset(gScreenStaging[i], 0, 256u * 256u * sizeof(uint32_t));
    }

    return true;
}

void shutdownGpu3ds()
{
    for (int i = 0; i < 2; ++i)
    {
        if (gScreenStaging[i] != nullptr)
        {
            linearFree(gScreenStaging[i]);
            gScreenStaging[i] = nullptr;
        }
        C3D_TexDelete(&gScreenTex[i]);
    }
    if (gQuadVbo != nullptr)
    {
        linearFree(gQuadVbo);
        gQuadVbo = nullptr;
    }
    if (gDvlb != nullptr)
    {
        shaderProgramFree(&gShaderProgram);
        DVLB_Free(gDvlb);
        gDvlb = nullptr;
    }
}

void drawScreenQuad3ds(C3D_Tex* tex, float x, float y, float w, float h, float screenW, float screenH, bool alphaBlend)
{
    if (gQuadVbo == nullptr || tex == nullptr)
    {
        return;
    }

    C3D_SetViewport(0, 0, static_cast<u32>(screenH), static_cast<u32>(screenW));
    bindSharedShader3ds();

    C3D_Mtx proj;
    C3D_Mtx mv;
    Mtx_OrthoTilt(&proj, 0.0f, screenW, screenH, 0.0f, -1.0f, 1.0f, true);
    Mtx_Identity(&mv);
    C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER, gProjLoc, &proj);
    C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER, gModelViewLoc, &mv);
    C3D_FVUnifSet(GPU_VERTEX_SHADER, gTexInvSizeLoc, 1.0f / 256.0f, 1.0f / 256.0f, 0.0f, 0.0f);

    // Note: GX_TRANSFER_FLIP_VERT(1) placed row 0 of our 256x192 image at v = 256 (top of PICA texture)
    // down to v = 256 - 192 = 64.
    const float u0 = 0.0f;
    const float u1 = static_cast<float>(kScreenWidth);
    const float vTop = 256.0f;
    const float vBot = 256.0f - static_cast<float>(kScreenHeight);

    PicaVertex* v = gQuadVbo;
    v[0] = {x, y, 0.0f, u0, vTop, 1.0f, 1.0f, 1.0f};
    v[1] = {x + w, y, 0.0f, u1, vTop, 1.0f, 1.0f, 1.0f};
    v[2] = {x + w, y + h, 0.0f, u1, vBot, 1.0f, 1.0f, 1.0f};
    v[3] = {x, y, 0.0f, u0, vTop, 1.0f, 1.0f, 1.0f};
    v[4] = {x + w, y + h, 0.0f, u1, vBot, 1.0f, 1.0f, 1.0f};
    v[5] = {x, y + h, 0.0f, u0, vBot, 1.0f, 1.0f, 1.0f};
    GSPGPU_FlushDataCache(v, 6u * sizeof(PicaVertex));

    C3D_BufInfo bufInfo;
    BufInfo_Init(&bufInfo);
    BufInfo_Add(&bufInfo, v, sizeof(PicaVertex), 3, 0x210);
    C3D_SetBufInfo(&bufInfo);

    C3D_TexBind(0, tex);
    C3D_TexEnv* env = C3D_GetTexEnv(0);
    C3D_TexEnvInit(env);
    C3D_TexEnvSrc(env, C3D_Both, GPU_TEXTURE0, GPU_PRIMARY_COLOR, GPU_PRIMARY_COLOR);
    C3D_TexEnvFunc(env, C3D_Both, GPU_REPLACE);

    C3D_DepthTest(false, GPU_ALWAYS, GPU_WRITE_COLOR);
    C3D_AlphaTest(false, GPU_ALWAYS, 0);
    C3D_CullFace(GPU_CULL_NONE);
    if (alphaBlend)
    {
        C3D_AlphaBlend(GPU_BLEND_ADD, GPU_BLEND_ADD, GPU_SRC_ALPHA, GPU_ONE_MINUS_SRC_ALPHA, GPU_ONE, GPU_ZERO);
    }
    else
    {
        C3D_AlphaBlend(GPU_BLEND_ADD, GPU_BLEND_ADD, GPU_ONE, GPU_ZERO, GPU_ONE, GPU_ZERO);
    }
    C3D_FogGasMode(GPU_NO_FOG, GPU_PLAIN_DENSITY, false);

    C3D_DrawArrays(GPU_TRIANGLES, 0, 6);
}

void drawFadeQuad3ds(
    float r, float g, float b, float a, float x, float y, float w, float h, float screenW, float screenH)
{
    if (gQuadVbo == nullptr || a <= 0.001f)
    {
        return;
    }

    C3D_SetViewport(0, 0, static_cast<u32>(screenH), static_cast<u32>(screenW));
    bindSharedShader3ds();

    C3D_Mtx proj;
    C3D_Mtx mv;
    Mtx_OrthoTilt(&proj, 0.0f, screenW, screenH, 0.0f, -1.0f, 1.0f, true);
    Mtx_Identity(&mv);
    C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER, gProjLoc, &proj);
    C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER, gModelViewLoc, &mv);
    C3D_FVUnifSet(GPU_VERTEX_SHADER, gTexInvSizeLoc, 1.0f, 1.0f, 0.0f, 0.0f);

    PicaVertex* v = gQuadVbo + 6;
    v[0] = {x, y, 0.0f, 0.0f, 0.0f, r, g, b};
    v[1] = {x + w, y, 0.0f, 0.0f, 0.0f, r, g, b};
    v[2] = {x + w, y + h, 0.0f, 0.0f, 0.0f, r, g, b};
    v[3] = {x, y, 0.0f, 0.0f, 0.0f, r, g, b};
    v[4] = {x + w, y + h, 0.0f, 0.0f, 0.0f, r, g, b};
    v[5] = {x, y + h, 0.0f, 0.0f, 0.0f, r, g, b};
    GSPGPU_FlushDataCache(v, 6u * sizeof(PicaVertex));

    C3D_BufInfo bufInfo;
    BufInfo_Init(&bufInfo);
    BufInfo_Add(&bufInfo, v, sizeof(PicaVertex), 3, 0x210);
    C3D_SetBufInfo(&bufInfo);

    const u32 alphaByte = static_cast<u32>(a * 255.0f) & 0xFFu;
    C3D_TexEnv* env = C3D_GetTexEnv(0);
    C3D_TexEnvInit(env);
    C3D_TexEnvColor(env, (alphaByte << 24) | 0x00FFFFFFu);
    C3D_TexEnvSrc(env, C3D_RGB, GPU_PRIMARY_COLOR, GPU_PRIMARY_COLOR, GPU_PRIMARY_COLOR);
    C3D_TexEnvFunc(env, C3D_RGB, GPU_REPLACE);
    C3D_TexEnvSrc(env, C3D_Alpha, GPU_CONSTANT, GPU_CONSTANT, GPU_CONSTANT);
    C3D_TexEnvFunc(env, C3D_Alpha, GPU_REPLACE);

    C3D_DepthTest(false, GPU_ALWAYS, GPU_WRITE_COLOR);
    C3D_AlphaTest(false, GPU_ALWAYS, 0);
    C3D_CullFace(GPU_CULL_NONE);
    C3D_AlphaBlend(GPU_BLEND_ADD, GPU_BLEND_ADD, GPU_SRC_ALPHA, GPU_ONE_MINUS_SRC_ALPHA, GPU_ONE, GPU_ZERO);
    C3D_FogGasMode(GPU_NO_FOG, GPU_PLAIN_DENSITY, false);

    C3D_DrawArrays(GPU_TRIANGLES, 0, 6);
}
} // namespace ctr

bool initSystem(int argc, char* argv[], std::string& outDataBasePath)
{
    romfsInit();
    gfxInitDefault();
    if (!C3D_Init(C3D_DEFAULT_CMDBUF_SIZE))
    {
        return false;
    }

    gTopTarget = C3D_RenderTargetCreate(ctr::kTopHeight, ctr::kTopWidth, GPU_RB_RGBA8, GPU_RB_DEPTH24_STENCIL8);
    gBotTarget = C3D_RenderTargetCreate(ctr::kBotHeight, ctr::kBotWidth, GPU_RB_RGBA8, GPU_RB_DEPTH24_STENCIL8);
    if (gTopTarget == nullptr || gBotTarget == nullptr)
    {
        return false;
    }
    C3D_RenderTargetSetOutput(gTopTarget, GFX_TOP, GFX_LEFT, kDisplayTransferFlags);
    C3D_RenderTargetSetOutput(gBotTarget, GFX_BOTTOM, GFX_LEFT, kDisplayTransferFlags);

    if (!ctr::initGpu3ds())
    {
        return false;
    }

    gGfxReady = true;
    std::srand(static_cast<unsigned int>(std::time(nullptr)));
    gFrameCounter = 0;
    gQuitRequested = false;

    outDataBasePath = resolveDataPath3ds(argc, argv);
    ctr::setAudioDataBasePath(outDataBasePath);
    return true;
}

void shutdownSystem()
{
    if (gGfxReady)
    {
        ctr::shutdownGpu3ds();
        if (gTopTarget != nullptr)
        {
            C3D_RenderTargetDelete(gTopTarget);
            gTopTarget = nullptr;
        }
        if (gBotTarget != nullptr)
        {
            C3D_RenderTargetDelete(gBotTarget);
            gBotTarget = nullptr;
        }
        C3D_Fini();
        gGfxReady = false;
    }
    gfxExit();
    romfsExit();
}

bool shouldQuit()
{
    return gQuitRequested || !aptMainLoop();
}

void beginFrame()
{
    if (!aptMainLoop())
    {
        gQuitRequested = true;
        return;
    }
    ctr::pumpAudio3ds();
    gFrameCounter = gFrameCounter + 1;
}

void endFrame()
{
    if (!gGfxReady)
    {
        return;
    }

    const bool has3D = ctr::is3DActive3ds();
    int8_t topBright = 0;
    int8_t botBright = 0;
    ctr::compositeScreen2D3ds(0, gScreenStaging[0], has3D, topBright);
    ctr::compositeScreen2D3ds(1, gScreenStaging[1], false, botBright);

    upload2DScreenTex(0);
    upload2DScreenTex(1);

    constexpr float kTopOffX = static_cast<float>((ctr::kTopWidth - ctr::kScreenWidth) / 2);
    constexpr float kTopOffY = static_cast<float>((ctr::kTopHeight - ctr::kScreenHeight) / 2);
    constexpr float kBotOffX = static_cast<float>((ctr::kBotWidth - ctr::kScreenWidth) / 2);
    constexpr float kBotOffY = static_cast<float>((ctr::kBotHeight - ctr::kScreenHeight) / 2);

    C3D_FrameBegin(C3D_FRAME_SYNCDRAW);

    // ---- Top Screen (400x240): Hardware 3D + 2D overlay ----
    C3D_RenderTargetClear(gTopTarget, C3D_CLEAR_ALL, 0x000000FFu, 0);
    C3D_FrameDrawOn(gTopTarget);
    if (has3D)
    {
        ctr::render3DPass3ds(
            static_cast<int>(kTopOffX), static_cast<int>(kTopOffY), ctr::kScreenWidth, ctr::kScreenHeight);
    }
    ctr::drawScreenQuad3ds(&gScreenTex[0],
                           kTopOffX,
                           kTopOffY,
                           static_cast<float>(ctr::kScreenWidth),
                           static_cast<float>(ctr::kScreenHeight),
                           static_cast<float>(ctr::kTopWidth),
                           static_cast<float>(ctr::kTopHeight),
                           has3D);
    if (topBright != 0)
    {
        const float a = static_cast<float>(topBright < 0 ? -topBright : topBright) / 16.0f;
        const float c = (topBright > 0) ? 1.0f : 0.0f;
        ctr::drawFadeQuad3ds(c,
                             c,
                             c,
                             a,
                             kTopOffX,
                             kTopOffY,
                             static_cast<float>(ctr::kScreenWidth),
                             static_cast<float>(ctr::kScreenHeight),
                             static_cast<float>(ctr::kTopWidth),
                             static_cast<float>(ctr::kTopHeight));
    }

    // ---- Bottom Screen (320x240): 2D UI + Touch ----
    C3D_RenderTargetClear(gBotTarget, C3D_CLEAR_ALL, 0x000000FFu, 0);
    C3D_FrameDrawOn(gBotTarget);
    ctr::drawScreenQuad3ds(&gScreenTex[1],
                           kBotOffX,
                           kBotOffY,
                           static_cast<float>(ctr::kScreenWidth),
                           static_cast<float>(ctr::kScreenHeight),
                           static_cast<float>(ctr::kBotWidth),
                           static_cast<float>(ctr::kBotHeight),
                           false);
    if (botBright != 0)
    {
        const float a = static_cast<float>(botBright < 0 ? -botBright : botBright) / 16.0f;
        const float c = (botBright > 0) ? 1.0f : 0.0f;
        ctr::drawFadeQuad3ds(c,
                             c,
                             c,
                             a,
                             kBotOffX,
                             kBotOffY,
                             static_cast<float>(ctr::kScreenWidth),
                             static_cast<float>(ctr::kScreenHeight),
                             static_cast<float>(ctr::kBotWidth),
                             static_cast<float>(ctr::kBotHeight));
    }

    C3D_FrameEnd(0);
}

volatile int32_t* frameCounter()
{
    return &gFrameCounter;
}

void fatalError(const char* message)
{
    if (gGfxReady)
    {
        shutdownSystem();
        gfxInitDefault();
    }
    consoleInit(GFX_TOP, nullptr);
    std::printf("\n[AEGIS FATAL ERROR]\n%s\n\nPress START to exit.\n", message != nullptr ? message : "(null)");
    while (aptMainLoop())
    {
        hidScanInput();
        if (hidKeysDown() & KEY_START)
        {
            break;
        }
        gfxFlushBuffers();
        gfxSwapBuffers();
        gspWaitForVBlank();
    }
    gfxExit();
    std::exit(1);
}

void runMainLoop(void (*frameCallback)(void*), void* userData)
{
    while (!shouldQuit())
    {
        beginFrame();
        if (frameCallback != nullptr)
        {
            frameCallback(userData);
        }
        endFrame();
    }
}

void flushDataCache(const void* addr, uint32_t size)
{
    if (addr != nullptr && size > 0)
    {
        GSPGPU_FlushDataCache(addr, size);
    }
}

} // namespace aegis::hal
