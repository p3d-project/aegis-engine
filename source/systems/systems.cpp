/**
 * @file    systems.cpp
 * @brief   Aegis Engine 2 core ECS systems & data-driven scene runtime (Nintendo DS / BlocksDS)
 * @author  Taha Rashid (TheBossT910 / thebosst)
 */

#include "systems.hpp"
#include "components/GraphicsComponent.hpp"
#include "components/MovementComponent.hpp"
#include "components/TextComponent.hpp"
#include "components_generated.h"
#include "controllers/AnimationController.hpp"
#include "controllers/VideoController.hpp"
#include "core/logger.hpp"
#include "core/timer.hpp"
#include "environment/Environment.hpp"
#include "mapTypes_generated.h"
#include "modelMeta_generated.h"
#include "scene.hpp"
#include "scenes_generated.h"
#include "systems/AudioSystem.hpp"
#include "systems/CameraSystem.hpp"
#include "ui/ui.hpp"
#include "utils/FlatBufferLoader.hpp"
#include "utils/IOUtils.hpp"
#include "utils/MathUtils.hpp"
#include "utils/RenderUtils.hpp"

#include <array>
#include <cinttypes>
#include <cstdio>
#include <nds.h>
#include <string>
#include <vector>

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
static_assert(static_cast<int32_t>(Nds::OamMapping_Mapping_1D_128) == static_cast<int32_t>(SpriteMapping_1D_128));
static_assert(static_cast<int32_t>(Nds::SpriteSizeMode_Size_64x64) == static_cast<int32_t>(SpriteSize_64x64));
static_assert(static_cast<int32_t>(Nds::SpriteColorMode_Color_256) == static_cast<int32_t>(SpriteColorFormat_256Color));
static_assert(static_cast<uint16_t>(Nds::BlendFlags_BLEND_ALPHA) == static_cast<uint16_t>(BLEND_ALPHA));
static_assert(static_cast<uint16_t>(Nds::BlendFlags_BG2_SRC) == static_cast<uint16_t>(BLEND_SRC_BG2));
static_assert(static_cast<uint16_t>(Nds::BlendFlags_BACKDROP_DST) == static_cast<uint16_t>(BLEND_DST_BACKDROP));
static_assert(static_cast<uint32_t>(Nds::KeyFlags_KEY_A) == static_cast<uint32_t>(KEY_A));
static_assert(static_cast<uint32_t>(Nds::KeyFlags_KEY_TOUCH) == static_cast<uint32_t>(KEY_TOUCH));
static_assert(2031744u == ((31u << 16) | static_cast<uint32_t>(POLY_CULL_BACK)));

struct RenderContext
{
    const Scenes::GraphicsData* appliedGraphics = nullptr;
    bool consoleInitialized = false;
    bool useDebugConsole = true;
    int bgHandles[8] = {-1, -1, -1, -1, -1, -1, -1, -1};
};

struct AllocatedSprite
{
    const Types::SpriteConfig* cfg = nullptr;
    u16* gfx = nullptr;
    int oamId = 0;
    bool subScreen = false;
    bool revealed = false;
};

struct EffectRuntimeState
{
    bool initialized = false;
    int currentAlpha = 0;
    int alphaDirection = 1;
    int tickCounter = 0;
    u16 waveAngle = 0;
    u16 currentRotation = 0;
};

struct SceneRuntimeContext
{
    bool initialized = false;
    bool is3DActive = false;
    int bgHandles[8] = {-1, -1, -1, -1, -1, -1, -1, -1};

    GraphicsComponent graphics;
    Environment env;
    std::vector<std::uint8_t> envMetaBuffer;
    std::vector<std::uint8_t> collisionMapBuffer;
    std::vector<StairSegment> stairsStorage;
    std::vector<HeightRegion> landingsStorage;
    std::vector<AllocatedSprite> sprites;

    entt::entity playerEntity = entt::null;
    ae::q20_12_t cameraYOffset{0};

    // Timeline execution state
    std::size_t timelineIndex = 0;
    bool stepStarted = false;
    Timer stepTimer;
    int stepValue = 0;
    int scrollX = 0;
    int scrollY = 0;

    // Fade-out transition state
    bool fadingOut = false;
    Timer fadeOutTimer;
    std::string fadeOutTargetScene;

    // Continuous effects state
    std::vector<EffectRuntimeState> effectStates;

    // Prompt state for tile triggers
    bool promptShown = false;
    std::string promptScreen;
    std::string promptWidget;
    std::string activePromptText;
    std::string savedDefaultLabelText;
    int savedDefaultLabelColor = 236;
    bool savedDefaultLabelBold = false;
};

std::string gritBaseName(const char* compiledFileName)
{
    std::string name(compiledFileName ? compiledFileName : "");
    static const std::string suffix = ".img.bin";
    if (name.size() > suffix.size() && name.compare(name.size() - suffix.size(), suffix.size(), suffix) == 0)
    {
        name.erase(name.size() - suffix.size());
    }
    return name;
}

u32 currentKeysDown(entt::registry& registry)
{
    if (const auto* uiCtx = registry.ctx().find<UIContext>())
    {
        return uiCtx->keysDown & ~uiCtx->keysConsumed;
    }
    return keysDown();
}

u32 currentKeysHeld(entt::registry& registry)
{
    if (const auto* uiCtx = registry.ctx().find<UIContext>())
    {
        return uiCtx->keysHeld;
    }
    return keysHeld();
}

CameraSystem& getOrCreateCamera(entt::registry& registry)
{
    return registry.ctx().contains<CameraSystem>() ? registry.ctx().get<CameraSystem>()
                                                   : registry.ctx().emplace<CameraSystem>();
}

void resetHardwareRegistersAndVram(SceneRuntimeContext& rt)
{
    setBrightness(3, -16);

    REG_BLDCNT = 0;
    REG_BLDCNT_SUB = 0;
    REG_BLDALPHA = 0;
    REG_BLDALPHA_SUB = 0;

    bgExtPaletteDisable();
    bgExtPaletteDisableSub();

    setBackdropColor(RGB15(0, 0, 0));
    setBackdropColorSub(RGB15(0, 0, 0));

    for (auto& sp : rt.sprites)
    {
        if (sp.gfx != nullptr)
        {
            oamFreeGfx(sp.subScreen ? &oamSub : &oamMain, sp.gfx);
            sp.gfx = nullptr;
        }
    }
    rt.sprites.clear();

    oamClear(&oamMain, 0, 0);
    oamClear(&oamSub, 0, 0);

    vramSetPrimaryBanks(VRAM_A_LCD, VRAM_B_LCD, VRAM_C_LCD, VRAM_D_LCD);
    vramSetBanks_EFG(VRAM_E_LCD, VRAM_F_LCD, VRAM_G_LCD);
    vramSetBankH(VRAM_H_LCD);
    vramSetBankI(VRAM_I_LCD);

    dmaFillHalfWords(0, VRAM_A, 0x20000);
    dmaFillHalfWords(0, VRAM_B, 0x20000);
    dmaFillHalfWords(0, VRAM_C, 0x20000);
    dmaFillHalfWords(0, VRAM_D, 0x20000);
    dmaFillHalfWords(0, VRAM_E, 0x10000);
    dmaFillHalfWords(0, VRAM_H, 0x08000);
    dmaFillHalfWords(0, VRAM_I, 0x04000);
}

void applySingleBgConfig(const Scenes::BgInitConfig* bgCfg,
                         bool isSub,
                         int handle,
                         GraphicsComponent& graphics,
                         Nds::VramBankE targetBankE,
                         Nds::VramBankH targetBankH)
{
    if (!bgCfg || handle < 0)
    {
        return;
    }

    if (bgCfg->clear_map_bytes() > 0)
    {
        dmaFillHalfWords(0, bgGetMapPtr(handle), static_cast<uint32_t>(bgCfg->clear_map_bytes()));
    }

    if (bgCfg->asset_path() && bgCfg->asset_path()->size() > 0)
    {
        GraphicAsset asset = graphics.loadGraphic(bgCfg->asset_path()->str());
        if (asset.tiles != nullptr && asset.tilesLen > 0)
        {
            dmaCopy(asset.tiles, bgGetGfxPtr(handle), asset.tilesLen);
        }
        if (asset.map != nullptr && asset.mapLen > 0)
        {
            dmaCopy(asset.map, bgGetMapPtr(handle), asset.mapLen);
        }
        if (asset.pal != nullptr && asset.palLen > 0)
        {
            const int extSlot = bgCfg->ext_palette_slot();
            if (extSlot >= 0 && extSlot < 4)
            {
                if (!isSub)
                {
                    vramSetBankE(VRAM_E_LCD);
                    dmaCopy(asset.pal, &VRAM_E_EXT_PALETTE[extSlot][0], asset.palLen);
                    vramSetBankE(targetBankE != Nds::VramBankE_None ? static_cast<VRAM_E_TYPE>(targetBankE)
                                                                    : VRAM_E_BG_EXT_PALETTE);
                }
                else
                {
                    vramSetBankH(VRAM_H_LCD);
                    dmaCopy(asset.pal, &VRAM_H_EXT_PALETTE[extSlot][0], asset.palLen);
                    vramSetBankH(targetBankH != Nds::VramBankH_None ? static_cast<VRAM_H_TYPE>(targetBankH)
                                                                    : VRAM_H_SUB_BG_EXT_PALETTE);
                }
            }
            else
            {
                dmaCopy(asset.pal, isSub ? BG_PALETTE_SUB : BG_PALETTE, asset.palLen);
            }
        }
        graphics.unloadGraphic(asset);
    }

    if (bgCfg->has_center())
    {
        bgSetCenter(handle, bgCfg->center_x(), bgCfg->center_y());
    }
    if (bgCfg->has_scroll())
    {
        bgSetScroll(handle, bgCfg->scroll_x(), bgCfg->scroll_y());
    }
    if (bgCfg->initially_hidden())
    {
        aegis::render::hideBg(handle);
    }
}

void applySceneGraphicsData(const Scenes::GraphicsData* gfx, SceneRuntimeContext& rt)
{
    for (int& handle : rt.bgHandles)
    {
        handle = -1;
    }
    if (!gfx)
    {
        return;
    }

    if (gfx->video_set_mode() != Nds::VideoMode_None)
    {
        videoSetMode(static_cast<u32>(gfx->video_set_mode()) | static_cast<u32>(gfx->video_display_flags()));
    }
    if (gfx->video_set_mode_sub() != Nds::VideoMode_None)
    {
        videoSetModeSub(static_cast<u32>(gfx->video_set_mode_sub()) | static_cast<u32>(gfx->video_display_flags_sub()));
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

    if (gfx->bg_ext_palette_enable())
    {
        bgExtPaletteEnable();
    }
    if (gfx->bg_ext_palette_enable_sub())
    {
        bgExtPaletteEnableSub();
    }

    if (gfx->oam_main_mapping() != Nds::OamMapping_None)
    {
        oamInit(&oamMain, static_cast<SpriteMapping>(gfx->oam_main_mapping()), gfx->oam_main_ext_palette());
    }
    if (gfx->oam_sub_mapping() != Nds::OamMapping_None)
    {
        oamInit(&oamSub, static_cast<SpriteMapping>(gfx->oam_sub_mapping()), gfx->oam_sub_ext_palette());
    }

    if (const auto* bgInits = gfx->bg_init())
    {
        for (const auto* bgCfg : *bgInits)
        {
            if (bgCfg && bgCfg->layer() >= 0 && bgCfg->layer() < 4 && bgCfg->type() != Nds::BgType_None &&
                bgCfg->size() != Nds::BgSize_None)
            {
                const int handle = bgInit(bgCfg->layer(),
                                          static_cast<BgType>(bgCfg->type()),
                                          static_cast<BgSize>(bgCfg->size()),
                                          bgCfg->map_base(),
                                          bgCfg->tile_base());
                rt.bgHandles[bgCfg->layer()] = handle;
                applySingleBgConfig(bgCfg, false, handle, rt.graphics, gfx->vram_set_bank_e(), gfx->vram_set_bank_h());
            }
        }
    }

    if (const auto* bgInitsSub = gfx->bg_init_sub())
    {
        for (const auto* bgCfg : *bgInitsSub)
        {
            if (bgCfg && bgCfg->layer() >= 0 && bgCfg->layer() < 4 && bgCfg->type() != Nds::BgType_None &&
                bgCfg->size() != Nds::BgSize_None)
            {
                const int handle = bgInitSub(bgCfg->layer(),
                                             static_cast<BgType>(bgCfg->type()),
                                             static_cast<BgSize>(bgCfg->size()),
                                             bgCfg->map_base(),
                                             bgCfg->tile_base());
                rt.bgHandles[4 + bgCfg->layer()] = handle;
                applySingleBgConfig(bgCfg, true, handle, rt.graphics, gfx->vram_set_bank_e(), gfx->vram_set_bank_h());
            }
        }
    }

    if (const auto* bgPriorities = gfx->bg_set_priority())
    {
        for (const auto* prio : *bgPriorities)
        {
            if (!prio || prio->bg_id() < 0 || prio->bg_id() >= 8)
            {
                continue;
            }
            const int handle = rt.bgHandles[prio->bg_id()];
            if (handle >= 0)
            {
                bgSetPriority(handle, static_cast<unsigned int>(prio->priority()));
            }
            else if (prio->bg_id() == 0)
            {
                // In 3D modes, main BG0 is the 3D engine layer (handle 0)
                bgSetPriority(0, static_cast<unsigned int>(prio->priority()));
            }
        }
    }

    if (gfx->backdrop_color() != 0)
    {
        setBackdropColor(gfx->backdrop_color());
    }
    if (gfx->backdrop_color_sub() != 0)
    {
        setBackdropColorSub(gfx->backdrop_color_sub());
    }

    if (gfx->initial_bldcnt() != 0)
    {
        REG_BLDCNT = static_cast<uint16_t>(gfx->initial_bldcnt());
        REG_BLDALPHA =
            static_cast<uint16_t>((gfx->initial_bldalpha_eva() & 31) | ((gfx->initial_bldalpha_evb() & 31) << 8));
    }
    if (gfx->initial_bldcnt_sub() != 0)
    {
        REG_BLDCNT_SUB = static_cast<uint16_t>(gfx->initial_bldcnt_sub());
        REG_BLDALPHA_SUB = static_cast<uint16_t>((gfx->initial_bldalpha_sub_eva() & 31) |
                                                 ((gfx->initial_bldalpha_sub_evb() & 31) << 8));
    }

    if (const auto* brightness = gfx->set_brightness();
        brightness != nullptr && brightness->screen() != Nds::ScreenTarget_None)
    {
        setBrightness(static_cast<int>(brightness->screen()), brightness->level());
    }
}

void revealSpriteInOam(AllocatedSprite& sp)
{
    if (!sp.cfg || !sp.gfx || sp.revealed)
    {
        return;
    }
    OamState* oam = sp.subScreen ? &oamSub : &oamMain;
    oamSet(oam,
           sp.oamId,
           sp.cfg->x(),
           sp.cfg->y(),
           sp.cfg->priority(),
           sp.cfg->palette_alpha(),
           static_cast<SpriteSize>(sp.cfg->sprite_size()),
           static_cast<SpriteColorFormat>(sp.cfg->color_format()),
           sp.gfx,
           sp.cfg->affine_index(),
           sp.cfg->size_double(),
           sp.cfg->hide(),
           sp.cfg->hflip(),
           sp.cfg->vflip(),
           sp.cfg->mosaic());
    if (sp.cfg->blended())
    {
        oam->oamMemory[sp.oamId].attribute[0] |= ATTR0_TYPE_BLENDED;
    }
    sp.revealed = true;
}

bool initializeLoadedScene(entt::registry& registry, SceneRuntimeContext& rt, const std::string& relPath)
{
    const std::string basePath = aegis::io::getBasePath();
    const std::string fullPath = basePath + relPath;
    if (!loadScene(registry, etl::string_view(fullPath.data(), fullPath.size())))
    {
        logMessage(LogSeverity::ERROR, "sceneSystem: failed to load scene " + fullPath);
        return false;
    }

    const auto* sceneDef = getActiveSceneDef(registry);
    if (!sceneDef)
    {
        return false;
    }

    rt.initialized = true;
    rt.is3DActive = false;
    rt.playerEntity = entt::null;
    rt.cameraYOffset = ae::q20_12_t{0};
    rt.timelineIndex = 0;
    rt.stepStarted = false;
    rt.fadingOut = false;
    rt.fadeOutTargetScene.clear();
    rt.promptShown = false;
    rt.savedDefaultLabelText.clear();
    rt.effectStates.clear();
    if (sceneDef->effects())
    {
        rt.effectStates.resize(sceneDef->effects()->size());
    }

    rt.graphics.init();
    setBrightness(3, -16);

    // 1. Hardware display, VRAM, BGs, and OAM
    applySceneGraphicsData(sceneDef->graphics_data(), rt);

    // 2. Bind UIContext handles (sub BGs ordered 0, 2, 1 matching EnvironmentView LRU slots)
    auto& uiCtx = getOrCreateUIContext(registry);
    uiCtx.bgMain = {rt.bgHandles[0], rt.bgHandles[1]};
    uiCtx.bgSub = {rt.bgHandles[4], (rt.bgHandles[6] >= 0) ? rt.bgHandles[6] : rt.bgHandles[5], rt.bgHandles[5]};
    uiCtx.oamMainPtr = &oamMain;
    uiCtx.oamSubPtr = &oamSub;
    uiCtx.graphics = &rt.graphics;
    uiCtx.textMain = nullptr;
    uiCtx.textSub = nullptr;
    uiCtx.textSubAlt = nullptr;
    uiCtx.textSubOptions = nullptr;
    uiCtx.textSubVideoBuffer = nullptr;
    uiCtx.nextOamIndexMain = 0;
    uiCtx.nextOamIndexSub = 0;

    // 3. 3D View, Environment, and Camera
    if (const auto* v3d = sceneDef->view_3d_config())
    {
        View3DConfig cfg{};
        cfg.settings = static_cast<int>(v3d->settings());
        cfg.polyParams = v3d->poly_params();
        if (const auto* cc = v3d->clear_color())
        {
            cfg.clearColor = RGBA(cc->red(), cc->green(), cc->blue(), cc->alpha());
        }
        cfg.clearPolyID = v3d->clear_poly_id();
        cfg.clearDepth = v3d->clear_depth();
        cfg.fov = v3d->fov();
        cfg.aspect = ae::q20_12_t::from_raw_value(v3d->aspect());
        cfg.nearPlane = ae::q20_12_t::from_raw_value(v3d->near_plane());
        cfg.farPlane = v3d->far_plane();
        cfg.outlineColor = static_cast<rgb>(v3d->outline_color());
        if (v3d->fog_enabled() && v3d->fog_color())
        {
            const auto* fc = v3d->fog_color();
            cfg.fogColor = RGBA(fc->red(), fc->green(), fc->blue(), fc->alpha());
            cfg.shift = v3d->fog_shift();
            cfg.depth = v3d->fog_depth();
            cfg.mass = v3d->fog_mass();
        }
        aegis::render::initialize3DView(cfg);
        rt.is3DActive = true;
    }

    const Types::EnvironmentConfig* envCfg = sceneDef->environment();
    if (!envCfg && sceneDef->environment_path() && sceneDef->environment_path()->size() > 0)
    {
        envCfg = aegis::io::loadFlatBuffer<Types::EnvironmentConfig>(
            basePath + sceneDef->environment_path()->str(), Types::VerifyEnvironmentConfigBuffer, rt.envMetaBuffer);
    }

    if (envCfg && envCfg->name())
    {
        GraphicAsset envTextures[MAX_ENVIRONMENT_TEXTURES] = {};
        std::array<const unsigned int*, MAX_ENVIRONMENT_TEXTURES> bitmapsEnv = {nullptr};
        const std::string envDir = basePath + "environments/" + envCfg->name()->str() + "/";
        const int texCount = envCfg->textures() ? static_cast<int>(envCfg->textures()->size()) : 0;
        for (int i = 0; i < texCount && i < MAX_ENVIRONMENT_TEXTURES; ++i)
        {
            const auto* tex = envCfg->textures()->Get(static_cast<flatbuffers::uoffset_t>(i));
            if (tex && tex->name())
            {
                envTextures[i] = rt.graphics.loadGraphic(envDir + gritBaseName(tex->name()->c_str()));
                bitmapsEnv[i] = reinterpret_cast<const unsigned int*>(envTextures[i].tiles);
            }
        }
        rt.env.load(envCfg, bitmapsEnv);
        for (int i = 0; i < texCount && i < MAX_ENVIRONMENT_TEXTURES; ++i)
        {
            rt.graphics.unloadGraphic(envTextures[i]);
        }
    }

    if (const auto* cam = sceneDef->camera())
    {
        CameraConfig camCfg{};
        camCfg.mode = static_cast<CameraMode>(cam->mode());
        if (const auto* eye = cam->eye())
        {
            camCfg.eye = {ae::q20_12_t::from_raw_value(eye->x()),
                          ae::q20_12_t::from_raw_value(eye->y()),
                          ae::q20_12_t::from_raw_value(eye->z())};
        }
        if (const auto* tgt = cam->target())
        {
            camCfg.target = {ae::q20_12_t::from_raw_value(tgt->x()),
                             ae::q20_12_t::from_raw_value(tgt->y()),
                             ae::q20_12_t::from_raw_value(tgt->z())};
        }
        camCfg.initialAngle = ae::q20_12_t::from_raw_value(cam->initial_angle());
        camCfg.distance = ae::q20_12_t::from_raw_value(cam->distance());
        camCfg.height = ae::q20_12_t::from_raw_value(cam->height());
        camCfg.lookAhead = ae::q20_12_t::from_raw_value(cam->look_ahead());
        camCfg.angleIncrement = ae::q20_12_t::from_raw_value(cam->angle_increment());
        camCfg.isRotationLocked = cam->is_rotation_locked();
        getOrCreateCamera(registry).configure(camCfg);
    }

    // 4. Entity runtime components (Text, Sprites, Movement, Animation)
    bool clearedTextBg[8] = {};
    for (auto [entity, textCfg] : registry.view<const Types::TextConfig*>().each())
    {
        if (!textCfg || textCfg->bg_id() < 0 || textCfg->bg_id() >= 8)
        {
            continue;
        }
        const int handle = rt.bgHandles[textCfg->bg_id()];
        if (handle < 0)
        {
            continue;
        }
        uint16_t* videoBuf = bgGetGfxPtr(handle);
        if (!clearedTextBg[textCfg->bg_id()])
        {
            dmaFillHalfWords(0, videoBuf, 256 * 192);
            clearedTextBg[textCfg->bg_id()] = true;
        }

        auto& tc = registry.emplace<TextComponent>(entity);
        tc.init();
        std::string fontName = textCfg->font_name_path() ? textCfg->font_name_path()->str() : "cosmetica";
        tc.configureText(TextConfig(videoBuf, &fontName, static_cast<int>(textCfg->font_size())),
                         textCfg->load_default_palette());

        if (textCfg->ui_role() == 1)
            uiCtx.textMain = &tc;
        else if (textCfg->ui_role() == 2)
        {
            uiCtx.textSub = &tc;
            uiCtx.textSubVideoBuffer = videoBuf;
        }
        else if (textCfg->ui_role() == 3)
            uiCtx.textSubAlt = &tc;
        else if (textCfg->ui_role() == 4)
            uiCtx.textSubOptions = &tc;
    }

    int nextMainOamId = 0;
    int nextSubOamId = 0;
    for (auto [entity, spCfg] : registry.view<const Types::SpriteConfig*>().each())
    {
        (void)entity;
        if (!spCfg || !spCfg->asset_path())
        {
            continue;
        }
        OamState* oam = spCfg->sub_screen() ? &oamSub : &oamMain;
        u16* gfxMem = oamAllocateGfx(
            oam, static_cast<SpriteSize>(spCfg->sprite_size()), static_cast<SpriteColorFormat>(spCfg->color_format()));
        GraphicAsset asset = rt.graphics.loadGraphic(spCfg->asset_path()->str());
        if (asset.tiles && gfxMem)
        {
            dmaCopy(asset.tiles, gfxMem, asset.tilesLen);
        }
        if (asset.pal && spCfg->copy_palette())
        {
            dmaCopy(asset.pal, spCfg->sub_screen() ? SPRITE_PALETTE_SUB : SPRITE_PALETTE, asset.palLen);
        }
        rt.graphics.unloadGraphic(asset);

        AllocatedSprite alloc{};
        alloc.cfg = spCfg;
        alloc.gfx = gfxMem;
        alloc.subScreen = spCfg->sub_screen();
        alloc.oamId = spCfg->sub_screen() ? nextSubOamId++ : nextMainOamId++;
        alloc.revealed = false;
        if (!spCfg->initially_hidden())
        {
            revealSpriteInOam(alloc);
        }
        rt.sprites.push_back(alloc);
    }

    for (auto [entity, moveCfg] : registry.view<const Types::MovementConfig*>().each())
    {
        if (!moveCfg)
        {
            continue;
        }
        auto& movement = registry.emplace<MovementComponent>(entity);
        movement.init();

        const Types::CollisionMap* cmap = nullptr;
        if (moveCfg->collision_map_path() && moveCfg->collision_map_path()->size() > 0)
        {
            cmap = aegis::io::loadFlatBuffer<Types::CollisionMap>(basePath + moveCfg->collision_map_path()->str(),
                                                                  Types::VerifyCollisionMapBuffer,
                                                                  rt.collisionMapBuffer);
        }

        const int mapW = cmap ? static_cast<int>(cmap->width()) : moveCfg->map_width();
        const int mapH = cmap ? static_cast<int>(cmap->height()) : moveCfg->map_height();
        const uint16_t* mapTiles = (cmap && cmap->tiles()) ? cmap->tiles()->data() : nullptr;

        const ae::q20_12_t worldOffX = (moveCfg->world_offset_x() != 0 || !envCfg)
                                           ? ae::q20_12_t::from_raw_value(moveCfg->world_offset_x())
                                           : ae::q20_12_t::from_raw_value(envCfg->world_offset_x());
        const ae::q20_12_t worldOffZ = (moveCfg->world_offset_z() != 0 || !envCfg)
                                           ? ae::q20_12_t::from_raw_value(moveCfg->world_offset_z())
                                           : ae::q20_12_t::from_raw_value(envCfg->world_offset_z());

        const Point2D<ae::q20_12_t> charSize =
            moveCfg->character_size()
                ? Point2D<ae::q20_12_t>{ae::q20_12_t::from_raw_value(moveCfg->character_size()->x()),
                                        ae::q20_12_t::from_raw_value(moveCfg->character_size()->z())}
                : Point2D<ae::q20_12_t>{ae::q20_12_t{0.1}, ae::q20_12_t{0.1}};
        const Point2D<ae::q20_12_t> spawnPos =
            moveCfg->character_translate()
                ? Point2D<ae::q20_12_t>{ae::q20_12_t::from_raw_value(moveCfg->character_translate()->x()),
                                        ae::q20_12_t::from_raw_value(moveCfg->character_translate()->z())}
                : Point2D<ae::q20_12_t>{ae::q20_12_t{0}, ae::q20_12_t{0}};

        MovementConfig mcfg(mapW,
                            mapH,
                            mapTiles,
                            ae::q20_12_t::from_raw_value(moveCfg->tile_size()),
                            worldOffX,
                            worldOffZ,
                            charSize,
                            ae::q20_12_t::from_raw_value(moveCfg->speed()),
                            ae::q20_12_t::from_raw_value(moveCfg->height()),
                            spawnPos,
                            ae::q20_12_t::from_raw_value(moveCfg->character_facing_angle()));

        rt.stairsStorage.clear();
        if (const auto* stairs = moveCfg->stairs())
        {
            for (const auto* s : *stairs)
            {
                if (s)
                {
                    rt.stairsStorage.push_back(StairSegment{ae::q20_12_t::from_raw_value(s->x0()),
                                                            ae::q20_12_t::from_raw_value(s->z0()),
                                                            ae::q20_12_t::from_raw_value(s->x1()),
                                                            ae::q20_12_t::from_raw_value(s->z1()),
                                                            ae::q20_12_t::from_raw_value(s->half_width()),
                                                            ae::q20_12_t::from_raw_value(s->y0()),
                                                            ae::q20_12_t::from_raw_value(s->y1())});
                }
            }
            mcfg.stairs = rt.stairsStorage.data();
            mcfg.stairCount = static_cast<int>(rt.stairsStorage.size());
        }

        rt.landingsStorage.clear();
        if (const auto* landings = moveCfg->landings())
        {
            for (const auto* l : *landings)
            {
                if (l)
                {
                    rt.landingsStorage.push_back(HeightRegion{ae::q20_12_t::from_raw_value(l->min_x()),
                                                              ae::q20_12_t::from_raw_value(l->max_x()),
                                                              ae::q20_12_t::from_raw_value(l->min_z()),
                                                              ae::q20_12_t::from_raw_value(l->max_z()),
                                                              ae::q20_12_t::from_raw_value(l->height())});
                }
            }
            mcfg.landings = rt.landingsStorage.data();
            mcfg.landingCount = static_cast<int>(rt.landingsStorage.size());
        }

        movement.configureMovement(mcfg);
        movement.start();
        rt.playerEntity = entity;
        rt.cameraYOffset = ae::q20_12_t::from_raw_value(moveCfg->camera_y_offset());
    }

    for (auto [entity, animCfg] : registry.view<const Types::AnimationConfig*>().each())
    {
        if (!animCfg || !animCfg->model_file_path())
        {
            continue;
        }
        auto* animCtrl = AnimationController::getInstance();
        const std::string modelRel = animCfg->model_file_path()->str();
        animCtrl->loadModel((basePath + modelRel).c_str());

        const std::size_t slash = modelRel.find_last_of('/');
        const std::string modelDir =
            (slash != std::string::npos) ? (basePath + modelRel.substr(0, slash + 1)) : basePath;

        if (animCfg->meta_file_path() && animCfg->meta_file_path()->size() > 0)
        {
            std::vector<std::uint8_t> metaBuf;
            const auto* meta = aegis::io::loadFlatBuffer<Types::ModelMeta>(
                basePath + animCfg->meta_file_path()->str(), Types::VerifyModelMetaBuffer, metaBuf);
            if (meta && meta->textures())
            {
                const std::size_t count = meta->textures()->size();
                std::vector<GraphicAsset> assets(count);
                std::vector<const unsigned int*> bitmaps(count, nullptr);
                for (std::size_t i = 0; i < count; ++i)
                {
                    const auto* slot = meta->textures()->Get(static_cast<flatbuffers::uoffset_t>(i));
                    if (slot && slot->name())
                    {
                        assets[i] = rt.graphics.loadGraphic(modelDir + slot->name()->str());
                        bitmaps[i] = reinterpret_cast<const unsigned int*>(assets[i].tiles);
                    }
                }
                animCtrl->loadTexturesFromMeta(meta, bitmaps.data());
                for (std::size_t i = 0; i < count; ++i)
                {
                    rt.graphics.unloadGraphic(assets[i]);
                }

                if (auto* movement = registry.try_get<MovementComponent>(entity))
                {
                    const int walkIdx =
                        animCfg->walk_clip_name()
                            ? AnimationController::getClipIndex(meta, animCfg->walk_clip_name()->c_str())
                            : 3;
                    const int idleIdx =
                        animCfg->idle_clip_name()
                            ? AnimationController::getClipIndex(meta, animCfg->idle_clip_name()->c_str())
                            : 0;
                    movement->setAnimationIndices(walkIdx >= 0 ? walkIdx : 3, idleIdx >= 0 ? idleIdx : 0);
                }
            }
        }
    }

    // 5. Preload SFX & start scene BGM
    if (const auto* sfxList = sceneDef->sfx_preload())
    {
        for (int32_t sfxId : *sfxList)
        {
            aegis::audio::registerSFX(static_cast<SFXId>(sfxId));
        }
    }

    if (const auto* music = sceneDef->music(); music && music->filename() && music->filename()->size() > 0)
    {
        aegis::audio::stopAudio(registry);
        aegis::audio::registerAudio(registry,
                                    basePath + "music/" + music->filename()->str() + ".qoa",
                                    ae::q20_12_t::from_raw_value(music->loop_start_time()),
                                    ae::q20_12_t::from_raw_value(music->loop_end_time()));
        aegis::audio::playAudio();
    }

    // 6. UI screen bindings & initial label overrides
    if (const auto* bindings = sceneDef->ui_bindings())
    {
        for (const auto* b : *bindings)
        {
            if (b && b->name() && b->path())
            {
                loadUIScreen(registry, b->name()->str(), basePath + b->path()->str());
                if (b->initially_visible())
                {
                    showUIScreen(registry, b->name()->str());
                }
            }
        }
    }

    if (const auto* overrides = sceneDef->ui_label_overrides())
    {
        for (const auto* ov : *overrides)
        {
            if (!ov || !ov->screen_name() || !ov->widget_id() || !ov->text())
            {
                continue;
            }
            if (auto* w = findUIWidget(registry, ov->screen_name()->str(), ov->widget_id()->str()))
            {
                if (auto* lbl = etl::get_if<UILabel>(&w->data()))
                {
                    lbl->text = etl::string_view(ov->text()->c_str(), ov->text()->size());
                    lbl->dirty = true;
                }
            }
        }
    }

    // 7. Video playback (if this scene streams a .vid)
    if (const auto* vid = sceneDef->video(); vid && vid->filename())
    {
        VideoController::getInstance()->init(
            vid->filename()->str(), ae::q20_12_t::from_raw_value(vid->fps_raw()), &registry);
        setBrightness(1, 0);
        setBrightness(2, -16);
    }

    bgUpdate();
    pushSceneEvent(registry, "scene_loaded", relPath);
    logMessage(LogSeverity::DEBUG, "sceneSystem: loaded " + relPath);
    return true;
}

void stepTimeline(entt::registry& registry, SceneRuntimeContext& rt, const Scenes::SceneDef* sceneDef, u32 keysPressed)
{
    const auto* timeline = sceneDef->timeline();
    if (!timeline || rt.timelineIndex >= timeline->size())
    {
        return;
    }

    const auto* step = timeline->Get(static_cast<flatbuffers::uoffset_t>(rt.timelineIndex));
    if (!step)
    {
        ++rt.timelineIndex;
        rt.stepStarted = false;
        return;
    }

    const uint32_t curFrame = getTimerFrame();

    switch (step->kind())
    {
    case Scenes::TimelineStepKind_BrightnessFade:
    {
        if (!rt.stepStarted)
        {
            rt.stepStarted = true;
            rt.stepValue = step->start_value();
            setBrightness(static_cast<int>(step->screen()), rt.stepValue);
            if (step->duration_raw() > 0)
            {
                rt.stepTimer.start(ae::q20_12_t::from_raw_value(step->duration_raw()));
            }
        }

        if (step->duration_raw() > 0)
        {
            if (rt.stepTimer.isFinished())
            {
                setBrightness(static_cast<int>(step->screen()), step->end_value());
                ++rt.timelineIndex;
                rt.stepStarted = false;
            }
            else
            {
                const int span = step->end_value() - step->start_value();
                const int delta = (rt.stepTimer.getProgress().raw_value() * span) >> 12;
                setBrightness(static_cast<int>(step->screen()), step->start_value() + delta);
            }
        }
        else
        {
            const int interval = step->frame_interval() > 0 ? step->frame_interval() : 1;
            if (curFrame % static_cast<uint32_t>(interval) == 0)
            {
                if (rt.stepValue < step->end_value())
                    ++rt.stepValue;
                else if (rt.stepValue > step->end_value())
                    --rt.stepValue;
                setBrightness(static_cast<int>(step->screen()), rt.stepValue);
            }
            if (rt.stepValue == step->end_value())
            {
                ++rt.timelineIndex;
                rt.stepStarted = false;
            }
        }
        break;
    }

    case Scenes::TimelineStepKind_Hold:
    {
        if (!rt.stepStarted)
        {
            rt.stepStarted = true;
            rt.stepTimer.start(ae::q20_12_t::from_raw_value(step->duration_raw()));
        }
        const u32 skipMask = static_cast<u32>(step->skip_keys());
        const bool skipped =
            step->skippable() && ((skipMask != 0) ? ((keysPressed & skipMask) != 0) : (keysPressed != 0));
        if (rt.stepTimer.isFinished() || skipped)
        {
            ++rt.timelineIndex;
            rt.stepStarted = false;
        }
        break;
    }

    case Scenes::TimelineStepKind_BlendFade:
    {
        if (!rt.stepStarted)
        {
            rt.stepStarted = true;
            rt.stepValue = step->start_value();
            if (step->reveal_sprites())
            {
                for (auto& sp : rt.sprites)
                {
                    revealSpriteInOam(sp);
                }
                // Match IntroView: simultaneously fade in sub attribution layer
                REG_BLDCNT_SUB = BLEND_ALPHA | BLEND_SRC_BG0 | BLEND_DST_BG1 | BLEND_DST_BACKDROP;
                REG_BLDALPHA_SUB = 0 | (16 << 8);
            }
            if (step->show_bg() && step->bg_id() >= 0 && step->bg_id() < 8 && rt.bgHandles[step->bg_id()] >= 0)
            {
                aegis::render::showBg(rt.bgHandles[step->bg_id()]);
            }
            if (step->bldcnt() != 0)
            {
                if (step->sub_screen())
                    REG_BLDCNT_SUB = static_cast<uint16_t>(step->bldcnt());
                else
                    REG_BLDCNT = static_cast<uint16_t>(step->bldcnt());
            }
            const uint16_t initAlpha = static_cast<uint16_t>((rt.stepValue & 31) | (((16 - rt.stepValue) & 31) << 8));
            if (step->sub_screen())
                REG_BLDALPHA_SUB = initAlpha;
            else
                REG_BLDALPHA = initAlpha;

            if (step->duration_raw() > 0)
            {
                rt.stepTimer.start(ae::q20_12_t::from_raw_value(step->duration_raw()));
            }
        }

        if (step->duration_raw() > 0)
        {
            if (rt.stepTimer.isFinished())
            {
                rt.stepValue = step->end_value();
                const uint16_t endAlpha =
                    static_cast<uint16_t>((rt.stepValue & 31) | (((16 - rt.stepValue) & 31) << 8));
                if (step->sub_screen())
                    REG_BLDALPHA_SUB = endAlpha;
                else
                    REG_BLDALPHA = endAlpha;
                if (step->also_fade_sub_brightness())
                {
                    setBrightness(2, 0);
                }
                if (step->clear_sprite_blend_on_end())
                {
                    for (auto& sp : rt.sprites)
                    {
                        OamState* oam = sp.subScreen ? &oamSub : &oamMain;
                        oam->oamMemory[sp.oamId].attribute[0] &= ~ATTR0_TYPE_BLENDED;
                    }
                }
                ++rt.timelineIndex;
                rt.stepStarted = false;
            }
            else
            {
                const int span = step->end_value() - step->start_value();
                const int val = step->start_value() + ((rt.stepTimer.getProgress().raw_value() * span) >> 12);
                const uint16_t alpha = static_cast<uint16_t>((val & 31) | (((16 - val) & 31) << 8));
                if (step->sub_screen())
                    REG_BLDALPHA_SUB = alpha;
                else
                    REG_BLDALPHA = alpha;
                if (step->also_fade_sub_brightness())
                {
                    setBrightness(2, -16 + val);
                }
            }
        }
        else
        {
            const int interval = step->frame_interval() > 0 ? step->frame_interval() : 4;
            if (curFrame % static_cast<uint32_t>(interval) == 0)
            {
                if (rt.stepValue < step->end_value())
                    ++rt.stepValue;
                else if (rt.stepValue > step->end_value())
                    --rt.stepValue;

                const uint16_t alpha = static_cast<uint16_t>((rt.stepValue & 31) | (((16 - rt.stepValue) & 31) << 8));
                if (step->sub_screen())
                {
                    REG_BLDALPHA_SUB = alpha;
                }
                else
                {
                    REG_BLDALPHA = alpha;
                    if (step->reveal_sprites())
                    {
                        REG_BLDALPHA_SUB = alpha;
                    }
                }
            }
            if (rt.stepValue == step->end_value())
            {
                if (step->clear_sprite_blend_on_end())
                {
                    for (auto& sp : rt.sprites)
                    {
                        OamState* oam = sp.subScreen ? &oamSub : &oamMain;
                        oam->oamMemory[sp.oamId].attribute[0] &= ~ATTR0_TYPE_BLENDED;
                    }
                }
                ++rt.timelineIndex;
                rt.stepStarted = false;
            }
        }
        break;
    }

    case Scenes::TimelineStepKind_BgScrollSlide:
    {
        if (!rt.stepStarted)
        {
            rt.stepStarted = true;
            rt.scrollX = step->start_x();
            rt.scrollY = step->start_y();
        }

        if (step->skippable() && keysPressed != 0)
        {
            rt.scrollX = step->target_x();
            rt.scrollY = step->target_y();
        }

        const int interval = step->frame_interval() > 0 ? step->frame_interval() : 5;
        const int div = step->ease_divisor() > 0 ? step->ease_divisor() : 6;
        if (curFrame % static_cast<uint32_t>(interval) == 0)
        {
            if (rt.scrollX < step->target_x())
            {
                rt.scrollX += (step->target_x() - rt.scrollX) / div + 1;
                if (rt.scrollX > step->target_x())
                    rt.scrollX = step->target_x();
            }
            else if (rt.scrollX > step->target_x())
            {
                rt.scrollX -= (rt.scrollX - step->target_x()) / div + 1;
                if (rt.scrollX < step->target_x())
                    rt.scrollX = step->target_x();
            }

            if (rt.scrollY < step->target_y())
            {
                rt.scrollY += (step->target_y() - rt.scrollY) / div + 1;
                if (rt.scrollY > step->target_y())
                    rt.scrollY = step->target_y();
            }
            else if (rt.scrollY > step->target_y())
            {
                rt.scrollY -= (rt.scrollY - step->target_y()) / div + 1;
                if (rt.scrollY < step->target_y())
                    rt.scrollY = step->target_y();
            }
        }

        if (step->bg_id() >= 0 && step->bg_id() < 8 && rt.bgHandles[step->bg_id()] >= 0)
        {
            bgSetScroll(rt.bgHandles[step->bg_id()], -rt.scrollX, -rt.scrollY);
        }

        if (rt.scrollX == step->target_x() && rt.scrollY == step->target_y())
        {
            ++rt.timelineIndex;
            rt.stepStarted = false;
        }
        break;
    }

    case Scenes::TimelineStepKind_DrawText:
    {
        if (auto* uiCtx = registry.ctx().find<UIContext>())
        {
            TextComponent* tc = step->sub_screen() ? uiCtx->textSub : uiCtx->textMain;
            if (tc && step->text())
            {
                std::string content;
                if (step->text_bold())
                {
                    content.push_back(static_cast<char>(0xFF));
                    content.push_back(static_cast<char>(0x02));
                    content.push_back(static_cast<char>(0x01));
                }
                content.append(step->text()->str());
                tc->drawText(content, step->text_x(), step->text_y(), static_cast<int>(step->text_color()));
            }
        }
        ++rt.timelineIndex;
        rt.stepStarted = false;
        break;
    }

    case Scenes::TimelineStepKind_Transition:
    {
        if (step->next_scene())
        {
            requestSceneTransition(registry, step->next_scene()->c_str());
        }
        ++rt.timelineIndex;
        rt.stepStarted = false;
        break;
    }
    }
}

void updateSceneEffects(SceneRuntimeContext& rt, const Scenes::SceneDef* sceneDef)
{
    const auto* effects = sceneDef->effects();
    if (!effects)
    {
        return;
    }

    const uint32_t curFrame = getTimerFrame();
    for (flatbuffers::uoffset_t i = 0; i < effects->size(); ++i)
    {
        const auto* fx = effects->Get(i);
        if (!fx)
        {
            continue;
        }
        auto& st = rt.effectStates[i];

        switch (fx->kind())
        {
        case Scenes::SceneEffectKind_AlphaPulse:
        {
            if (!st.initialized)
            {
                st.initialized = true;
                st.currentAlpha = fx->min_eva();
                st.alphaDirection = 1;
                st.tickCounter = 0;
                if (fx->bldcnt() != 0)
                {
                    if (fx->sub_screen())
                        REG_BLDCNT_SUB = static_cast<uint16_t>(fx->bldcnt());
                    else
                        REG_BLDCNT = static_cast<uint16_t>(fx->bldcnt());
                }
                const uint16_t alpha =
                    static_cast<uint16_t>((st.currentAlpha & 31) | (((16 - st.currentAlpha) & 31) << 8));
                if (fx->sub_screen())
                    REG_BLDALPHA_SUB = alpha;
                else
                    REG_BLDALPHA = alpha;
            }

            ++st.tickCounter;
            if (st.tickCounter >= fx->frame_interval())
            {
                st.tickCounter = 0;
                st.currentAlpha += st.alphaDirection;
                if (st.currentAlpha >= fx->max_eva())
                {
                    st.currentAlpha = fx->max_eva();
                    st.alphaDirection = -1;
                }
                else if (st.currentAlpha <= fx->min_eva())
                {
                    st.currentAlpha = fx->min_eva();
                    st.alphaDirection = 1;
                }

                if (fx->bldcnt() != 0)
                {
                    if (fx->sub_screen())
                        REG_BLDCNT_SUB = static_cast<uint16_t>(fx->bldcnt());
                    else
                        REG_BLDCNT = static_cast<uint16_t>(fx->bldcnt());
                }
                const uint16_t alpha =
                    static_cast<uint16_t>((st.currentAlpha & 31) | (((16 - st.currentAlpha) & 31) << 8));
                if (fx->sub_screen())
                    REG_BLDALPHA_SUB = alpha;
                else
                    REG_BLDALPHA = alpha;
            }
            break;
        }

        case Scenes::SceneEffectKind_BgSineRotation:
        {
            if (!st.initialized)
            {
                st.initialized = true;
                st.currentAlpha = fx->min_eva();
                if (fx->bldcnt() != 0)
                {
                    if (fx->sub_screen())
                        REG_BLDCNT_SUB = static_cast<uint16_t>(fx->bldcnt());
                    else
                        REG_BLDCNT = static_cast<uint16_t>(fx->bldcnt());
                    const uint16_t alpha =
                        static_cast<uint16_t>((st.currentAlpha & 31) | (((16 - st.currentAlpha) & 31) << 8));
                    if (fx->sub_screen())
                        REG_BLDALPHA_SUB = alpha;
                    else
                        REG_BLDALPHA = alpha;
                }
                if (fx->show_bg() && fx->bg_id() >= 0 && fx->bg_id() < 8 && rt.bgHandles[fx->bg_id()] >= 0)
                {
                    aegis::render::showBg(rt.bgHandles[fx->bg_id()]);
                }
            }

            const int interval = fx->frame_interval() > 0 ? fx->frame_interval() : 4;
            if (curFrame % static_cast<uint32_t>(interval) == 0)
            {
                if (fx->bldcnt() != 0 && st.currentAlpha < fx->max_eva())
                {
                    ++st.currentAlpha;
                    const uint16_t alpha =
                        static_cast<uint16_t>((st.currentAlpha & 31) | (((16 - st.currentAlpha) & 31) << 8));
                    if (fx->sub_screen())
                        REG_BLDALPHA_SUB = alpha;
                    else
                        REG_BLDALPHA = alpha;
                }

                st.waveAngle += static_cast<u16>(fx->wave_step());
                const int s = ae::math::sin(static_cast<ae::angle16_t>(st.waveAngle)).raw_value();
                const int rotSpeed = fx->base_speed() + ((s * fx->fluctuation()) >> 12);
                st.currentRotation += static_cast<u16>(rotSpeed);

                if (fx->bg_id() >= 0 && fx->bg_id() < 8 && rt.bgHandles[fx->bg_id()] >= 0)
                {
                    bgSetRotateScale(rt.bgHandles[fx->bg_id()], st.currentRotation, fx->scale_x(), fx->scale_y());
                }
            }
            break;
        }
        }
    }
}

void applyGraphicsData(const Scenes::GraphicsData* gfx, RenderContext& ctx)
{
    bool subBgConfigured = false;
    for (int& handle : ctx.bgHandles)
    {
        handle = -1;
    }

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

        if (gfx->bg_ext_palette_enable())
        {
            bgExtPaletteEnable();
        }
        if (gfx->bg_ext_palette_enable_sub())
        {
            bgExtPaletteEnableSub();
        }

        if (const auto* bgInits = gfx->bg_init())
        {
            for (const auto* bgCfg : *bgInits)
            {
                if (bgCfg != nullptr && bgCfg->layer() >= 0 && bgCfg->layer() < 4 &&
                    bgCfg->type() != Nds::BgType_None && bgCfg->size() != Nds::BgSize_None)
                {
                    ctx.bgHandles[bgCfg->layer()] = bgInit(bgCfg->layer(),
                                                           static_cast<BgType>(bgCfg->type()),
                                                           static_cast<BgSize>(bgCfg->size()),
                                                           bgCfg->map_base(),
                                                           bgCfg->tile_base());
                }
            }
        }

        if (const auto* bgInitsSub = gfx->bg_init_sub())
        {
            for (const auto* bgCfg : *bgInitsSub)
            {
                if (bgCfg != nullptr && bgCfg->layer() >= 0 && bgCfg->layer() < 4 &&
                    bgCfg->type() != Nds::BgType_None && bgCfg->size() != Nds::BgSize_None)
                {
                    subBgConfigured = true;
                    ctx.bgHandles[4 + bgCfg->layer()] = bgInitSub(bgCfg->layer(),
                                                                  static_cast<BgType>(bgCfg->type()),
                                                                  static_cast<BgSize>(bgCfg->size()),
                                                                  bgCfg->map_base(),
                                                                  bgCfg->tile_base());
                }
            }
        }

        if (const auto* bgPriorities = gfx->bg_set_priority())
        {
            for (const auto* prio : *bgPriorities)
            {
                if (prio != nullptr && prio->bg_id() >= 0 && prio->bg_id() < 8)
                {
                    const int handle = ctx.bgHandles[prio->bg_id()];
                    if (handle >= 0)
                    {
                        bgSetPriority(handle, static_cast<unsigned int>(prio->priority()));
                    }
                }
            }
        }

        if (const auto* brightness = gfx->set_brightness();
            brightness != nullptr && brightness->screen() != Nds::ScreenTarget_None)
        {
            setBrightness(static_cast<int>(brightness->screen()), brightness->level());
        }
    }

    ctx.useDebugConsole = !subBgConfigured;
    if (ctx.useDebugConsole && !ctx.consoleInitialized)
    {
        consoleDemoInit();
        ctx.consoleInitialized = true;
    }

    ctx.appliedGraphics = gfx;
}
} // namespace

SceneRenderSettings& getSceneRenderSettings(entt::registry& registry)
{
    return registry.ctx().contains<SceneRenderSettings>() ? registry.ctx().get<SceneRenderSettings>()
                                                          : registry.ctx().emplace<SceneRenderSettings>();
}

void shutdownSceneHardware(entt::registry& registry)
{
    auto* rt = registry.ctx().find<SceneRuntimeContext>();
    unloadAllUIScreens(registry);
    aegis::audio::stopAudio(registry);
    aegis::audio::stopSFX();
    VideoController::getInstance()->cleanup();

    for (auto [entity, tc] : registry.view<TextComponent>().each())
    {
        (void)entity;
        tc.destroy();
    }
    for (auto [entity, mc] : registry.view<MovementComponent>().each())
    {
        (void)entity;
        mc.destroy();
    }

    if (rt != nullptr)
    {
        if (rt->is3DActive)
        {
            AnimationController::getInstance()->unloadTextures();
            AnimationController::getInstance()->stop();
            rt->env.cleanup();
            aegis::render::cleanup3DView();
            rt->is3DActive = false;
        }
        rt->graphics.destroy();
        rt->envMetaBuffer.clear();
        rt->collisionMapBuffer.clear();
        resetHardwareRegistersAndVram(*rt);
        rt->initialized = false;
    }

    if (auto* uiCtx = registry.ctx().find<UIContext>())
    {
        uiCtx->graphics = nullptr;
        uiCtx->textMain = nullptr;
        uiCtx->textSub = nullptr;
        uiCtx->textSubAlt = nullptr;
        uiCtx->textSubOptions = nullptr;
        uiCtx->textSubVideoBuffer = nullptr;
    }

    unloadScene(registry);
}

void sceneSystem(entt::registry& registry)
{
    auto& rt = registry.ctx().contains<SceneRuntimeContext>() ? registry.ctx().get<SceneRuntimeContext>()
                                                              : registry.ctx().emplace<SceneRuntimeContext>();

    std::string pendingRelPath;
    std::int32_t pendingFadeRaw = 0;
    if (consumePendingSceneTransition(registry, pendingRelPath, &pendingFadeRaw))
    {
        if (pendingFadeRaw > 0 && rt.initialized)
        {
            rt.fadingOut = true;
            rt.fadeOutTargetScene = std::move(pendingRelPath);
            rt.fadeOutTimer.start(ae::q20_12_t::from_raw_value(pendingFadeRaw));
            return;
        }
        shutdownSceneHardware(registry);
        initializeLoadedScene(registry, rt, pendingRelPath);
        return;
    }

    const auto* sceneDef = getActiveSceneDef(registry);
    if (!sceneDef || !rt.initialized)
    {
        return;
    }

    // 1. Active fade-out to next scene
    if (rt.fadingOut)
    {
        if (rt.fadeOutTimer.isFinished())
        {
            setBrightness(3, -16);
            rt.fadingOut = false;
            if (!rt.fadeOutTargetScene.empty())
            {
                requestSceneTransition(registry, rt.fadeOutTargetScene.c_str());
            }
        }
        else
        {
            const int fadeVal = rt.fadeOutTimer.getProgress().raw_value() >> 8;
            setBrightness(3, -fadeVal);
        }
        return;
    }

    const u32 keysPressed = currentKeysDown(registry);
    const u32 keysHeldNow = currentKeysHeld(registry);
    const bool modalBlocked = isSceneModalBlocked(registry);

    // 2. Video scene streaming
    if (const auto* vid = sceneDef->video(); vid != nullptr)
    {
        auto* ctrl = VideoController::getInstance();
        const u32 skipMask = static_cast<u32>(vid->skip_keys());
        if (skipMask != 0 && (keysPressed & skipMask) != 0)
        {
            ctrl->stopInternalAudio();
            if (vid->skip_fade_out_raw() > 0 && vid->next_scene())
            {
                rt.fadingOut = true;
                rt.fadeOutTargetScene = vid->next_scene()->str();
                rt.fadeOutTimer.start(ae::q20_12_t::from_raw_value(vid->skip_fade_out_raw()));
            }
            else if (vid->next_scene())
            {
                requestSceneTransition(registry, vid->next_scene()->c_str());
            }
            return;
        }

        if (ctrl->update() == VideoPlaybackState::Finished)
        {
            ctrl->stopInternalAudio();
            if (vid->next_scene())
            {
                requestSceneTransition(registry, vid->next_scene()->c_str());
            }
        }
        return;
    }

    // 3. Input transitions (checked before/after timeline depending on only_when_idle / active_from_step)
    const std::size_t totalSteps = sceneDef->timeline() ? sceneDef->timeline()->size() : 0;
    const bool timelineDone = (rt.timelineIndex >= totalSteps);

    if (!modalBlocked && sceneDef->input_transitions())
    {
        for (const auto* tr : *sceneDef->input_transitions())
        {
            if (!tr || tr->keys() == 0)
            {
                continue;
            }
            const bool stepAllowed =
                timelineDone || !tr->only_when_idle() ||
                (tr->active_from_step() >= 0 && rt.timelineIndex >= static_cast<std::size_t>(tr->active_from_step()));
            if (!stepAllowed)
            {
                continue;
            }

            if ((keysPressed & static_cast<u32>(tr->keys())) != 0)
            {
                if (tr->sfx_id() >= 0)
                {
                    aegis::audio::stopSFX();
                    aegis::audio::playSFX(static_cast<SFXId>(tr->sfx_id()), 255, 128);
                }
                if (tr->pause_music())
                {
                    aegis::audio::pauseAudio();
                }
                if (tr->event_id() && tr->event_id()->size() > 0)
                {
                    pushSceneEvent(
                        registry, tr->event_id()->str(), tr->next_scene() ? tr->next_scene()->str() : std::string{});
                }
                if (tr->next_scene() && tr->next_scene()->size() > 0)
                {
                    if (tr->fade_out_raw() > 0)
                    {
                        rt.fadingOut = true;
                        rt.fadeOutTargetScene = tr->next_scene()->str();
                        rt.fadeOutTimer.start(ae::q20_12_t::from_raw_value(tr->fade_out_raw()));
                    }
                    else
                    {
                        requestSceneTransition(registry, tr->next_scene()->c_str());
                    }
                    return;
                }
            }
        }
    }

    // 4. Declarative 2D timeline & continuous effects
    if (!timelineDone)
    {
        stepTimeline(registry, rt, sceneDef, keysPressed);
    }
    else
    {
        updateSceneEffects(rt, sceneDef);
    }

    // 5. 3D movement, data-driven tile triggers, and 3D render pass
    if (rt.playerEntity != entt::null && registry.valid(rt.playerEntity))
    {
        auto* movement = registry.try_get<MovementComponent>(rt.playerEntity);
        const auto& renderSettings = getSceneRenderSettings(registry);

        if (!modalBlocked && movement && movement->active)
        {
            const ae::q20_12_t dt = ae::math::div(ae::q20_12_t{1}, ae::q20_12_t{60});
            movement->update(dt, keysHeldNow, &getOrCreateCamera(registry), renderSettings.enableCharacterAnim);

            const TileType tile = movement->isTileAt();
            bool matchedPrompt = false;
            if (const auto* triggers = sceneDef->tile_triggers())
            {
                for (const auto* trig : *triggers)
                {
                    if (!trig || static_cast<TileType>(trig->tile_id()) != tile)
                    {
                        continue;
                    }

                    if (trig->prompt_text() && trig->prompt_text()->size() > 0 && trig->prompt_screen() &&
                        trig->prompt_widget())
                    {
                        matchedPrompt = true;
                        if (!rt.promptShown || rt.activePromptText != trig->prompt_text()->str())
                        {
                            rt.promptScreen = trig->prompt_screen()->str();
                            rt.promptWidget = trig->prompt_widget()->str();
                            rt.activePromptText = trig->prompt_text()->str();
                            if (auto* w = findUIWidget(registry, rt.promptScreen, rt.promptWidget))
                            {
                                if (auto* lbl = etl::get_if<UILabel>(&w->data()))
                                {
                                    if (!rt.promptShown)
                                    {
                                        rt.savedDefaultLabelText.assign(lbl->text.data(), lbl->text.size());
                                        rt.savedDefaultLabelColor = lbl->color;
                                        rt.savedDefaultLabelBold = lbl->bold;
                                    }
                                    lbl->text =
                                        etl::string_view(rt.activePromptText.data(), rt.activePromptText.size());
                                    if (trig->prompt_color() >= 0)
                                    {
                                        lbl->color = trig->prompt_color();
                                    }
                                    lbl->bold = trig->prompt_bold();
                                    lbl->dirty = true;
                                }
                            }
                            rt.promptShown = true;
                        }
                    }

                    const u32 confirmMask = static_cast<u32>(trig->confirm_keys());
                    if (!trig->require_confirm() || (keysPressed & confirmMask) != 0)
                    {
                        if (trig->event_id() && trig->event_id()->size() > 0)
                        {
                            pushSceneEvent(registry,
                                           trig->event_id()->str(),
                                           trig->event_target() ? trig->event_target()->str() : std::string{});
                        }
                        if (trig->next_scene() && trig->next_scene()->size() > 0)
                        {
                            requestSceneTransition(registry, trig->next_scene()->c_str());
                        }
                        break;
                    }
                }
            }

            if (!matchedPrompt && rt.promptShown)
            {
                if (auto* w = findUIWidget(registry, rt.promptScreen, rt.promptWidget))
                {
                    if (auto* lbl = etl::get_if<UILabel>(&w->data()))
                    {
                        lbl->text = etl::string_view(rt.savedDefaultLabelText.data(), rt.savedDefaultLabelText.size());
                        lbl->color = rt.savedDefaultLabelColor;
                        lbl->bold = rt.savedDefaultLabelBold;
                        lbl->dirty = true;
                    }
                }
                rt.promptShown = false;
            }
        }

        if (rt.is3DActive && movement)
        {
            const CharacterPosition pos = movement->isCharacterAt();
            CharacterPosition camTarget = pos;
            camTarget.y = pos.y + rt.cameraYOffset;
            auto& camSys = getOrCreateCamera(registry);
            camSys.setCharacterPosition(camTarget);
            const CameraPosition camPos = camSys.getCameraPosition();

            glMatrixMode(GL_MODELVIEW);
            glLoadIdentity();
            gluLookAtf32(camPos.eye.x.raw_value(),
                         camPos.eye.y.raw_value(),
                         camPos.eye.z.raw_value(),
                         camPos.target.x.raw_value(),
                         camPos.target.y.raw_value(),
                         camPos.target.z.raw_value(),
                         0,
                         inttof32(1),
                         0);

            rt.env.draw();
            if (renderSettings.enableBillboards)
            {
                rt.env.drawBillboards(true, camPos.eye.x, camPos.eye.y, camPos.eye.z);
            }

            glPushMatrix();
            glTranslatef32(pos.x.raw_value(), pos.y.raw_value(), pos.z.raw_value());
            glRotateYi(degreesToAngle(static_cast<int>(pos.facingAngle)));
            auto* animCtrl = AnimationController::getInstance();
            animCtrl->update();
            animCtrl->render();
            glPopMatrix(1);

            glFlush(0);
        }
    }
}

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
    if (ctx.useDebugConsole)
    {
        consoleClear();
        printf("renderSystem: running\n\n");
    }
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
