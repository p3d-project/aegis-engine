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
struct RenderContext
{
    const Scenes::GraphicsData* appliedGraphics = nullptr;
    bool consoleInitialized = false;
};

void applyGraphicsData(const Scenes::GraphicsData* gfx, RenderContext& ctx)
{
    if (gfx != nullptr)
    {
        if (gfx->video_set_mode() >= 0)
        {
            videoSetMode(static_cast<u32>(gfx->video_set_mode()));
        }
        if (gfx->video_set_mode_sub() >= 0)
        {
            videoSetModeSub(static_cast<u32>(gfx->video_set_mode_sub()));
        }
        if (gfx->vram_set_bank_a() >= 0)
        {
            vramSetBankA(static_cast<VRAM_A_TYPE>(gfx->vram_set_bank_a()));
        }
        if (gfx->vram_set_bank_b() >= 0)
        {
            vramSetBankB(static_cast<VRAM_B_TYPE>(gfx->vram_set_bank_b()));
        }
        if (gfx->vram_set_bank_c() >= 0)
        {
            vramSetBankC(static_cast<VRAM_C_TYPE>(gfx->vram_set_bank_c()));
        }
        if (gfx->vram_set_bank_d() >= 0)
        {
            vramSetBankD(static_cast<VRAM_D_TYPE>(gfx->vram_set_bank_d()));
        }
        if (gfx->vram_set_bank_e() >= 0)
        {
            vramSetBankE(static_cast<VRAM_E_TYPE>(gfx->vram_set_bank_e()));
        }
        if (gfx->vram_set_bank_f() >= 0)
        {
            vramSetBankF(static_cast<VRAM_F_TYPE>(gfx->vram_set_bank_f()));
        }
        if (gfx->vram_set_bank_g() >= 0)
        {
            vramSetBankG(static_cast<VRAM_G_TYPE>(gfx->vram_set_bank_g()));
        }
        if (gfx->vram_set_bank_h() >= 0)
        {
            vramSetBankH(static_cast<VRAM_H_TYPE>(gfx->vram_set_bank_h()));
        }
        if (gfx->vram_set_bank_i() >= 0)
        {
            vramSetBankI(static_cast<VRAM_I_TYPE>(gfx->vram_set_bank_i()));
        }

        if (const auto* brightness = gfx->set_brightness(); brightness != nullptr && brightness->first() >= 0)
        {
            setBrightness(brightness->first(), brightness->second());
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
