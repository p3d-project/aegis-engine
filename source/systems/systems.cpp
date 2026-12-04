/**
 * @file    systems.cpp
 * @brief   Aegis Engine core ECS systems (Nintendo DS / BlocksDS)
 * @author  Taha Rashid (TheBossT910 / thebosst)
 */

#include "systems.hpp"
#include "components_generated.h"
#include "scenes_generated.h"
#include <cinttypes>
#include <cstdio>
#include <nds.h>

namespace
{
// Verify FlatBuffers Nds enums match BlocksDS libnds values at compile time.
static_assert(static_cast<int32_t>(Nds::VideoMode_MODE_0_2D) == static_cast<int32_t>(MODE_0_2D));
static_assert(static_cast<int32_t>(Nds::VideoMode_MODE_5_2D) == static_cast<int32_t>(MODE_5_2D));
static_assert(static_cast<int32_t>(Nds::VideoMode_MODE_0_3D) == static_cast<int32_t>(MODE_0_3D));
static_assert(static_cast<int32_t>(Nds::VideoMode_MODE_5_3D) == static_cast<int32_t>(MODE_5_3D));
static_assert(static_cast<uint32_t>(Nds::DisplayFlags_BG0_ACTIVE) == static_cast<uint32_t>(DISPLAY_BG0_ACTIVE));
static_assert(static_cast<uint32_t>(Nds::DisplayFlags_BG3_ACTIVE) == static_cast<uint32_t>(DISPLAY_BG3_ACTIVE));
static_assert(static_cast<uint32_t>(Nds::DisplayFlags_SPR_ACTIVE) == static_cast<uint32_t>(DISPLAY_SPR_ACTIVE));
static_assert(static_cast<int32_t>(Nds::VramBankA_MAIN_BG) == static_cast<int32_t>(VRAM_A_MAIN_BG));
static_assert(static_cast<int32_t>(Nds::VramBankA_TEXTURE) == static_cast<int32_t>(VRAM_A_TEXTURE));
static_assert(static_cast<int32_t>(Nds::VramBankB_MAIN_BG) == static_cast<int32_t>(VRAM_B_MAIN_BG));
static_assert(static_cast<int32_t>(Nds::VramBankC_SUB_BG) == static_cast<int32_t>(VRAM_C_SUB_BG));
static_assert(static_cast<int32_t>(Nds::VramBankD_SUB_SPRITE) == static_cast<int32_t>(VRAM_D_SUB_SPRITE));
static_assert(static_cast<int32_t>(Nds::VramBankE_BG_EXT_PALETTE) == static_cast<int32_t>(VRAM_E_BG_EXT_PALETTE));
static_assert(static_cast<int32_t>(Nds::VramBankH_SUB_BG) == static_cast<int32_t>(VRAM_H_SUB_BG));
static_assert(static_cast<int32_t>(Nds::VramBankI_SUB_SPRITE) == static_cast<int32_t>(VRAM_I_SUB_SPRITE));
static_assert(static_cast<int32_t>(Nds::BgType_Bmp16) == static_cast<int32_t>(BgType_Bmp16));
static_assert(static_cast<int32_t>(Nds::BgSize_T_256x256) == static_cast<int32_t>(BgSize_T_256x256));
static_assert(static_cast<int32_t>(Nds::BgSize_B8_256x256) == static_cast<int32_t>(BgSize_B8_256x256));
static_assert(static_cast<int32_t>(Nds::BgSize_B16_256x256) == static_cast<int32_t>(BgSize_B16_256x256));

struct RenderContext
{
    const Scenes::GraphicsData* appliedGraphics = nullptr;
    bool consoleInitialized = false;
};

void applyGraphicsData(const Scenes::GraphicsData* gfx, RenderContext& ctx)
{
    if (gfx != nullptr)
    {
        if (gfx->video_set_mode() != Nds::VideoMode_None)
        {
            videoSetMode(static_cast<u32>(gfx->video_set_mode()) | static_cast<u32>(gfx->video_display_flags()));
        }
        if (gfx->video_set_mode_sub() != Nds::VideoMode_None)
        {
            videoSetModeSub(static_cast<u32>(gfx->video_set_mode_sub()) |
                            static_cast<u32>(gfx->video_display_flags_sub()));
        }
        if (gfx->vram_set_bank_a() != Nds::VramBankA_None)
            vramSetBankA(static_cast<VRAM_A_TYPE>(gfx->vram_set_bank_a()));
        if (gfx->vram_set_bank_b() != Nds::VramBankB_None)
            vramSetBankB(static_cast<VRAM_B_TYPE>(gfx->vram_set_bank_b()));
        if (gfx->vram_set_bank_c() != Nds::VramBankC_None)
            vramSetBankC(static_cast<VRAM_C_TYPE>(gfx->vram_set_bank_c()));
        if (gfx->vram_set_bank_d() != Nds::VramBankD_None)
            vramSetBankD(static_cast<VRAM_D_TYPE>(gfx->vram_set_bank_d()));
        if (gfx->vram_set_bank_e() != Nds::VramBankE_None)
            vramSetBankE(static_cast<VRAM_E_TYPE>(gfx->vram_set_bank_e()));
        if (gfx->vram_set_bank_f() != Nds::VramBankF_None)
            vramSetBankF(static_cast<VRAM_F_TYPE>(gfx->vram_set_bank_f()));
        if (gfx->vram_set_bank_g() != Nds::VramBankG_None)
            vramSetBankG(static_cast<VRAM_G_TYPE>(gfx->vram_set_bank_g()));
        if (gfx->vram_set_bank_h() != Nds::VramBankH_None)
            vramSetBankH(static_cast<VRAM_H_TYPE>(gfx->vram_set_bank_h()));
        if (gfx->vram_set_bank_i() != Nds::VramBankI_None)
            vramSetBankI(static_cast<VRAM_I_TYPE>(gfx->vram_set_bank_i()));

        if (const auto* brightness = gfx->set_brightness(); brightness != nullptr && brightness->screen() >= 0)
        {
            setBrightness(brightness->screen(), brightness->level());
        }
    }

    if (!ctx.consoleInitialized)
    {
        consoleDemoInit();
        ctx.consoleInitialized = true;
    }

    ctx.appliedGraphics = gfx;
}
} // namespace

void exampleSystem(entt::registry& registry)
{
    for (auto entity : registry.view<entt::entity>())
    {
        if (const auto* position = registry.try_get<Components::Position*>(entity);
            position != nullptr && *position != nullptr)
        {
            printf("pos:x - %" PRId32 "\n", (*position)->x());
            printf("pos:y - %" PRId32 "\n", (*position)->y());
        }

        if (const auto* velocity = registry.try_get<Components::Velocity*>(entity);
            velocity != nullptr && *velocity != nullptr)
        {
            printf("vel:dx - %" PRId32 "\n", (*velocity)->dx());
            printf("vel:dy - %" PRId32 "\n", (*velocity)->dy());
        }
    }

    printf("exampleSystem: running\n\n");
}

void renderSystem(entt::registry& registry)
{
    auto& ctx = registry.ctx().contains<RenderContext>() ? registry.ctx().get<RenderContext>()
                                                         : registry.ctx().emplace<RenderContext>();

    const Scenes::GraphicsData* currentGraphics = nullptr;
    if (const auto* const* gfxPtr = registry.ctx().find<const Scenes::GraphicsData*>())
    {
        currentGraphics = *gfxPtr;
    }

    if (!ctx.consoleInitialized || ctx.appliedGraphics != currentGraphics)
    {
        applyGraphicsData(currentGraphics, ctx);
    }

    swiWaitForVBlank();
    consoleClear();
    printf("renderSystem: running\n\n");
}

void inputSystem(entt::registry& registry)
{
    scanKeys();
    const int32_t keyState = keysDown();

    for (auto [entity, input] : registry.view<Components::Input*>().each())
    {
        (void)entity;
        if (input != nullptr)
        {
            input->mutate_key(keyState);
        }
    }
}
