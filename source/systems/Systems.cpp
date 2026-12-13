/**
 * @file    Systems.cpp
 * @brief   Aegis Engine 2 core ECS systems & data-driven scene runtime (Nintendo DS / BlocksDS)
 * @author  Taha Rashid (TheBossT910 / thebosst)
 */

#include "Systems.hpp"
#include "Scene.hpp"
#include "components/Model.hpp"
#include "components/ModelAnimator.hpp"
#include "components/Movement.hpp"
#include "components/TextLayer.hpp"
#include "components/Transform.hpp"
#include "controllers/VideoController.hpp"
#include "core/Logger.hpp"
#include "core/Timer.hpp"
#include "environment/Environment.hpp"
#include "hal/Display2D.hpp"
#include "hal/Input.hpp"
#include "hal/Renderer3D.hpp"
#include "hal/Thread.hpp"
#include "mapTypes_generated.h"
#include "resources/GraphicLoader.hpp"
#include "scenes_generated.h"
#include "systems/AudioSystem.hpp"
#include "systems/CameraSystem.hpp"
#include "systems/ModelAnimatorSystem.hpp"
#include "systems/ModelSystem.hpp"
#include "systems/MovementSystem.hpp"
#include "systems/TextSystem.hpp"
#include "ui/UI.hpp"
#include "utils/FlatBufferLoader.hpp"
#include "utils/IOUtils.hpp"
#include "utils/MathUtils.hpp"
#include "utils/RenderUtils.hpp"

#include <array>
#include <cinttypes>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

namespace
{
struct AllocatedSprite
{
    const Types::SpriteConfig* cfg = nullptr;
    aegis::hal::SpriteGfxHandle gfx = nullptr;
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
    uint16_t waveAngle = 0;
    uint16_t currentRotation = 0;
};

struct SceneRuntimeContext
{
    bool initialized = false;
    bool is3DActive = false;
    int bgHandles[8] = {-1, -1, -1, -1, -1, -1, -1, -1};

    aegis::resources::GraphicLoader graphics;
    Environment env;
    std::vector<uint8_t> envMetaBuffer;
    std::vector<uint8_t> collisionMapBuffer;
    etl::vector<StairSegment, 16> stairsStorage;
    etl::vector<HeightRegion, 8> landingsStorage;
    etl::vector<AllocatedSprite, 16> sprites;

    entt::entity playerEntity = entt::null;
    ae::q20_12_t cameraYOffset{0};

    // Timeline execution state
    std::size_t timelineIndex = 0;
    bool stepStarted = false;
    Timer stepTimer;
    int stepValue = 0;
    int scrollX = 0;
    int scrollY = 0;

    // Fade-out transition state & background next-scene preloading
    bool fadingOut = false;
    Timer fadeOutTimer;
    std::string fadeOutTargetScene;
    aegis::hal::TaskHandle preloadedSceneTask = 0;
    std::string preloadedScenePath;
    std::string preloadedSceneFullPath;
    std::vector<uint8_t> preloadedSceneBuffer;

    // Continuous effects state
    etl::vector<EffectRuntimeState, 8> effectStates;

    // Prompt state for tile triggers
    bool promptShown = false;
    std::string promptScreen;
    std::string promptWidget;
    std::string activePromptText;
    std::string savedDefaultLabelText;
    int savedDefaultLabelColor = static_cast<int>(TextColor::WHITE);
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

uint32_t currentKeysDown(entt::registry& registry)
{
    if (const auto* uiCtx = registry.ctx().find<UIContext>())
    {
        return uiCtx->keysDown & ~uiCtx->keysConsumed;
    }
    return aegis::hal::keysDown();
}

uint32_t currentKeysHeld(entt::registry& registry)
{
    if (const auto* uiCtx = registry.ctx().find<UIContext>())
    {
        return uiCtx->keysHeld;
    }
    return aegis::hal::keysHeld();
}

CameraSystem& getOrCreateCamera(entt::registry& registry)
{
    return registry.ctx().contains<CameraSystem>() ? registry.ctx().get<CameraSystem>()
                                                   : registry.ctx().emplace<CameraSystem>();
}

void writeBlendAlpha(bool subScreen, int eva)
{
    const aegis::hal::Screen screen = subScreen ? aegis::hal::Screen::SUB : aegis::hal::Screen::MAIN;
    aegis::hal::setBlendAlpha(screen, static_cast<uint8_t>(eva), static_cast<uint8_t>(16 - eva));
}

void applyBlendState(bool subScreen, uint16_t bldcnt, int eva)
{
    const aegis::hal::Screen screen = subScreen ? aegis::hal::Screen::SUB : aegis::hal::Screen::MAIN;
    if (bldcnt != 0)
    {
        aegis::hal::setBlend(screen, bldcnt, static_cast<uint8_t>(eva), static_cast<uint8_t>(16 - eva));
    }
    else
    {
        aegis::hal::setBlendAlpha(screen, static_cast<uint8_t>(eva), static_cast<uint8_t>(16 - eva));
    }
}

void resetHardwareRegistersAndVram(SceneRuntimeContext& rt)
{
    for (auto& sp : rt.sprites)
    {
        if (sp.gfx != nullptr)
        {
            aegis::hal::freeSpriteGfx(sp.subScreen ? aegis::hal::Screen::SUB : aegis::hal::Screen::MAIN, sp.gfx);
            sp.gfx = nullptr;
        }
    }
    rt.sprites.clear();
    aegis::hal::resetDisplay2D();
}

void applySingleBgConfig(const Scenes::BgInitConfig* bgCfg,
                         bool isSub,
                         int handle,
                         aegis::resources::GraphicLoader& graphics)
{
    if (!bgCfg || handle < 0)
    {
        return;
    }

    if (bgCfg->clear_map_bytes() > 0)
    {
        aegis::hal::clearBgMap(handle, static_cast<uint32_t>(bgCfg->clear_map_bytes()));
    }

    if (bgCfg->asset_path() && bgCfg->asset_path()->size() > 0)
    {
        GraphicAsset asset = graphics.loadGraphic(bgCfg->asset_path()->str());
        if (asset.tiles != nullptr && asset.tilesLen > 0)
        {
            aegis::hal::uploadBgTiles(handle, asset.tiles, asset.tilesLen);
        }
        if (asset.map != nullptr && asset.mapLen > 0)
        {
            aegis::hal::uploadBgMap(handle, asset.map, asset.mapLen);
        }
        if (asset.pal != nullptr && asset.palLen > 0)
        {
            aegis::hal::uploadBgPalette(isSub ? aegis::hal::Screen::SUB : aegis::hal::Screen::MAIN,
                                        asset.pal,
                                        asset.palLen,
                                        bgCfg->ext_palette_slot());
        }
        graphics.unloadGraphic(asset);
    }

    if (bgCfg->has_center())
    {
        aegis::hal::setBgCenter(handle, bgCfg->center_x(), bgCfg->center_y());
    }
    if (bgCfg->has_scroll())
    {
        aegis::hal::setBgScroll(handle, bgCfg->scroll_x(), bgCfg->scroll_y());
    }
    if (bgCfg->initially_hidden())
    {
        aegis::render::hideBg(handle);
    }
}

void applySceneGraphicsData(const Scenes::GraphicsData* gfx, SceneRuntimeContext& rt)
{
    aegis::hal::configureSceneGraphics(gfx, rt.bgHandles);
    if (!gfx)
    {
        return;
    }

    if (const auto* bgInits = gfx->bg_init())
    {
        for (const auto* bgCfg : *bgInits)
        {
            if (bgCfg && bgCfg->layer() >= 0 && bgCfg->layer() < 4 && rt.bgHandles[bgCfg->layer()] >= 0)
            {
                applySingleBgConfig(bgCfg, false, rt.bgHandles[bgCfg->layer()], rt.graphics);
            }
        }
    }

    if (const auto* bgInitsSub = gfx->bg_init_sub())
    {
        for (const auto* bgCfg : *bgInitsSub)
        {
            if (bgCfg && bgCfg->layer() >= 0 && bgCfg->layer() < 4 && rt.bgHandles[4 + bgCfg->layer()] >= 0)
            {
                applySingleBgConfig(bgCfg, true, rt.bgHandles[4 + bgCfg->layer()], rt.graphics);
            }
        }
    }
}

void revealSpriteInOam(AllocatedSprite& sp)
{
    if (!sp.cfg || !sp.gfx || sp.revealed)
    {
        return;
    }
    const aegis::hal::Screen screenTarget = sp.subScreen ? aegis::hal::Screen::SUB : aegis::hal::Screen::MAIN;
    aegis::hal::SpriteDrawDesc desc{};
    desc.x = static_cast<int16_t>(sp.cfg->x());
    desc.y = static_cast<int16_t>(sp.cfg->y());
    desc.priority = static_cast<uint8_t>(sp.cfg->priority());
    desc.paletteSlot = static_cast<uint8_t>(sp.cfg->palette_alpha());
    desc.dims = aegis::hal::resolveSpriteDimsFromNdsSize(static_cast<int>(sp.cfg->sprite_size()));
    desc.depth = (sp.cfg->color_format() == Nds::SpriteColorMode_Color_256) ? aegis::hal::SpriteColorDepth::COLOR_256
                                                                            : aegis::hal::SpriteColorDepth::COLOR_16;
    desc.gfx = sp.gfx;
    desc.affineIndex = static_cast<int8_t>(sp.cfg->affine_index());
    desc.sizeDouble = sp.cfg->size_double();
    desc.hidden = sp.cfg->hide();
    desc.hflip = sp.cfg->hflip();
    desc.vflip = sp.cfg->vflip();
    desc.mosaic = sp.cfg->mosaic();
    aegis::hal::setSprite(screenTarget, sp.oamId, desc);
    if (sp.cfg->blended())
    {
        aegis::hal::setSpriteBlended(screenTarget, sp.oamId, true);
    }
    sp.revealed = true;
}

void cancelScenePreload(SceneRuntimeContext& rt)
{
    if (rt.preloadedSceneTask != 0)
    {
        aegis::hal::joinTask(rt.preloadedSceneTask);
        rt.preloadedSceneTask = 0;
    }
    rt.preloadedScenePath.clear();
    rt.preloadedSceneFullPath.clear();
    rt.preloadedSceneBuffer.clear();
}

void startScenePreload(SceneRuntimeContext& rt, const std::string& relPath)
{
    cancelScenePreload(rt);
    if (relPath.empty())
    {
        return;
    }

    rt.preloadedScenePath = relPath;
    rt.preloadedSceneFullPath = aegis::io::getBasePath() + relPath;
    rt.preloadedSceneBuffer.clear();

    auto worker = [](void* arg) -> int
    {
        auto* ctx = static_cast<SceneRuntimeContext*>(arg);
        if (!aegis::io::readBinaryFile(ctx->preloadedSceneFullPath, ctx->preloadedSceneBuffer))
        {
            ctx->preloadedSceneBuffer.clear();
        }
        return 0;
    };

    rt.preloadedSceneTask = aegis::hal::spawnTask(worker, &rt, 8192);
    if (rt.preloadedSceneTask == 0)
    {
        worker(&rt);
    }
}

void beginSceneFadeOut(SceneRuntimeContext& rt, std::string targetScene, std::int32_t fadeRaw)
{
    rt.fadingOut = true;
    rt.fadeOutTargetScene = std::move(targetScene);
    rt.fadeOutTimer.start(ae::q20_12_t::from_raw_value(fadeRaw));
    startScenePreload(rt, rt.fadeOutTargetScene);
}

bool initializeLoadedScene(entt::registry& registry,
                           SceneRuntimeContext& rt,
                           const std::string& relPath,
                           std::vector<uint8_t>* preloadedBytes = nullptr)
{
    const std::string basePath = aegis::io::getBasePath();
    const std::string fullPath = basePath + relPath;
    const bool loaded = (preloadedBytes != nullptr && !preloadedBytes->empty())
                            ? loadSceneFromBuffer(registry, std::move(*preloadedBytes))
                            : loadScene(registry, etl::string_view(fullPath.data(), fullPath.size()));
    if (!loaded)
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
        const std::size_t count = std::min<std::size_t>(sceneDef->effects()->size(), rt.effectStates.max_size());
        rt.effectStates.resize(count);
    }

    aegis::hal::setBrightness(aegis::hal::Screen::BOTH, -16);

    // 1. Hardware display, VRAM, BGs, and OAM
    applySceneGraphicsData(sceneDef->graphics_data(), rt);

    // 2. Bind UIContext handles (sub BGs ordered 0, 2, 1 for UI sub-screen BG slots)
    auto& uiCtx = getOrCreateUIContext(registry);
    uiCtx.bgMain = {rt.bgHandles[0], rt.bgHandles[1]};
    uiCtx.bgSub = {rt.bgHandles[4], (rt.bgHandles[6] >= 0) ? rt.bgHandles[6] : rt.bgHandles[5], rt.bgHandles[5]};
    uiCtx.graphics = &rt.graphics;
    uiCtx.textMain = nullptr;
    uiCtx.textSub = nullptr;
    uiCtx.textSubAlt = nullptr;
    uiCtx.textSubOptions = nullptr;
    uiCtx.textSubVideoBuffer = nullptr;
    uiCtx.resetOamSlots();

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
        cfg.outlineColor = static_cast<int16_t>(v3d->outline_color());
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
        struct EnvTextureLoadJob
        {
            std::string envDir;
            const Types::EnvironmentConfig* envCfg = nullptr;
            int texCount = 0;
            aegis::resources::GraphicLoader::RawGraphicBuffers rawBuffers[MAX_ENVIRONMENT_TEXTURES] = {};
        };

        auto job = std::make_unique<EnvTextureLoadJob>();
        job->envDir = basePath + "environments/" + envCfg->name()->str() + "/";
        job->envCfg = envCfg;
        job->texCount = envCfg->textures()
                            ? std::min<int>(static_cast<int>(envCfg->textures()->size()), MAX_ENVIRONMENT_TEXTURES)
                            : 0;

        auto loadWorker = [](void* arg) -> int
        {
            auto* j = static_cast<EnvTextureLoadJob*>(arg);
            for (int i = 0; i < j->texCount; ++i)
            {
                const auto* tex = j->envCfg->textures()->Get(static_cast<flatbuffers::uoffset_t>(i));
                if (tex && tex->name())
                {
                    j->rawBuffers[i] = aegis::resources::GraphicLoader::loadGraphicBuffers(
                        j->envDir + gritBaseName(tex->name()->c_str()), aegis::resources::GraphicLoadFlags::TILES);
                }
                aegis::hal::yieldThread();
            }
            return 0;
        };

        // Stream environment textures from SD/NitroFS into main RAM on a background cothread
        // while keeping audio pumping on the main thread. All VRAM/GL uploads happen on the main thread below.
        const aegis::hal::TaskHandle task = aegis::hal::spawnTask(loadWorker, job.get(), 8192);
        if (task != 0)
        {
            while (!aegis::hal::isTaskDone(task))
            {
                audioSystem(registry);
                aegis::hal::yieldThread();
            }
            aegis::hal::joinTask(task);
        }
        else
        {
            loadWorker(job.get());
        }

        GraphicAsset envTextures[MAX_ENVIRONMENT_TEXTURES] = {};
        std::array<const unsigned int*, MAX_ENVIRONMENT_TEXTURES> bitmapsEnv = {nullptr};
        for (int i = 0; i < job->texCount; ++i)
        {
            if (job->rawBuffers[i].tiles.get() != nullptr)
            {
                envTextures[i] = rt.graphics.commitGraphicBuffers(std::move(job->rawBuffers[i]));
                bitmapsEnv[i] = reinterpret_cast<const unsigned int*>(envTextures[i].tiles);
            }
        }
        rt.env.load(envCfg, bitmapsEnv);
        for (int i = 0; i < job->texCount; ++i)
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
        camCfg.targetYOffset = ae::q20_12_t::from_raw_value(cam->target_y_offset());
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
        if (!textCfg->font_name_path() || textCfg->font_name_path()->size() == 0)
        {
            logMessage(LogSeverity::WARNING, "sceneSystem: TextConfig missing font_name_path; skipping entity");
            continue;
        }
        const int handle = rt.bgHandles[textCfg->bg_id()];
        if (handle < 0)
        {
            continue;
        }
        uint16_t* videoBuf = aegis::hal::getBitmapSurface(handle);
        if (!clearedTextBg[textCfg->bg_id()])
        {
            aegis::hal::clearBitmapSurface(handle, 256 * 192);
            clearedTextBg[textCfg->bg_id()] = true;
        }

        auto& tc = registry.emplace_or_replace<aegis::components::TextLayer>(entity);
        std::string fontName = textCfg->font_name_path()->str();
        aegis::text::configure(tc,
                               TextConfig(videoBuf, &fontName, static_cast<int>(textCfg->font_size())),
                               textCfg->load_default_palette());

        if (textCfg->ui_role() == 1)
        {
            uiCtx.textMain = &tc;
        }
        else if (textCfg->ui_role() == 2)
        {
            uiCtx.textSub = &tc;
            uiCtx.textSubVideoBuffer = videoBuf;
        }
        else if (textCfg->ui_role() == 3)
        {
            uiCtx.textSubAlt = &tc;
        }
        else if (textCfg->ui_role() == 4)
        {
            uiCtx.textSubOptions = &tc;
        }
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
        const aegis::hal::Screen screenTarget =
            spCfg->sub_screen() ? aegis::hal::Screen::SUB : aegis::hal::Screen::MAIN;
        const aegis::hal::SpriteDims dims =
            aegis::hal::resolveSpriteDimsFromNdsSize(static_cast<int>(spCfg->sprite_size()));
        const aegis::hal::SpriteColorDepth depth = (spCfg->color_format() == Nds::SpriteColorMode_Color_256)
                                                       ? aegis::hal::SpriteColorDepth::COLOR_256
                                                       : aegis::hal::SpriteColorDepth::COLOR_16;
        aegis::hal::SpriteGfxHandle gfxMem = aegis::hal::allocSpriteGfx(screenTarget, dims, depth);
        GraphicAsset asset =
            rt.graphics.loadGraphic(spCfg->asset_path()->str(), aegis::resources::GraphicLoadFlags::TILES_AND_PALETTE);
        if (asset.tiles && gfxMem)
        {
            aegis::hal::uploadSpriteTiles(gfxMem, asset.tiles, asset.tilesLen);
        }
        if (asset.pal && spCfg->copy_palette())
        {
            aegis::hal::uploadSpritePalette(screenTarget,
                                            asset.pal,
                                            asset.palLen,
                                            static_cast<uint8_t>(spCfg->palette_alpha()),
                                            depth == aegis::hal::SpriteColorDepth::COLOR_256);
        }
        rt.graphics.unloadGraphic(asset);

        AllocatedSprite alloc{};
        alloc.cfg = spCfg;
        alloc.gfx = gfxMem;
        alloc.subScreen = spCfg->sub_screen();
        alloc.oamId = spCfg->sub_screen() ? nextSubOamId++ : nextMainOamId++;
        alloc.revealed = false;
        if (rt.sprites.full())
        {
            if (gfxMem != nullptr)
            {
                aegis::hal::freeSpriteGfx(screenTarget, gfxMem);
            }
            logMessage(LogSeverity::WARNING, "sceneSystem: sprite capacity exceeded");
            break;
        }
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
        auto& movement = registry.emplace_or_replace<aegis::components::Movement>(entity);
        aegis::movement::reset(movement);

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
                : Point2D<ae::q20_12_t>{ae::q20_12_t::from_raw_value(410), ae::q20_12_t::from_raw_value(410)};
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
                if (s && !rt.stairsStorage.full())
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
                if (l && !rt.landingsStorage.full())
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

        aegis::movement::configure(movement, mcfg);
        aegis::movement::start(movement);
        registry.emplace_or_replace<aegis::components::Transform>(
            entity, mcfg.characterTranslate.x, mcfg.height, mcfg.characterTranslate.z, mcfg.characterFacingAngle);
        rt.playerEntity = entity;
        rt.cameraYOffset = ae::q20_12_t::from_raw_value(moveCfg->camera_y_offset());
    }

    for (auto [entity, animCfg] : registry.view<const Types::AnimationConfig*>().each())
    {
        if (!animCfg || !animCfg->model_file_path())
        {
            continue;
        }

        const bool isAnimated = animCfg->animated();
        auto& modelComp = registry.emplace_or_replace<aegis::components::Model>(entity);
        aegis::components::ModelAnimator* animatorPtr = nullptr;
        if (isAnimated)
        {
            animatorPtr = &registry.emplace_or_replace<aegis::components::ModelAnimator>(entity);
        }

        const std::string fullModelPath = basePath + animCfg->model_file_path()->str();
        if (!aegis::model::loadMesh(modelComp, fullModelPath, isAnimated, animatorPtr))
        {
            continue;
        }

        if (auto* movement = registry.try_get<aegis::components::Movement>(entity))
        {
            int walkIdx = animCfg->walk_clip_index();
            if (animatorPtr && animCfg->walk_clip_name() && animCfg->walk_clip_name()->size() > 0)
            {
                const int resolved =
                    aegis::modelAnimator::findAnimationIndex(*animatorPtr, animCfg->walk_clip_name()->c_str());
                if (resolved >= 0)
                {
                    walkIdx = resolved;
                }
            }
            int idleIdx = animCfg->idle_clip_index();
            if (animatorPtr && animCfg->idle_clip_name() && animCfg->idle_clip_name()->size() > 0)
            {
                const int resolved =
                    aegis::modelAnimator::findAnimationIndex(*animatorPtr, animCfg->idle_clip_name()->c_str());
                if (resolved >= 0)
                {
                    idleIdx = resolved;
                }
            }
            aegis::movement::setAnimationIndices(*movement, walkIdx, idleIdx);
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
        aegis::hal::setBrightness(aegis::hal::Screen::MAIN, 0);
        aegis::hal::setBrightness(aegis::hal::Screen::SUB, -16);
    }

    aegis::hal::commitDisplay2D();
    pushSceneEvent(registry, "scene_loaded", relPath);
    logMessage(LogSeverity::DEBUG, "sceneSystem: loaded " + relPath);
    return true;
}

void stepTimeline(entt::registry& registry,
                  SceneRuntimeContext& rt,
                  const Scenes::SceneDef* sceneDef,
                  uint32_t keysPressed)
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
            aegis::hal::setBrightness(static_cast<aegis::hal::Screen>(step->screen()),
                                      static_cast<int8_t>(rt.stepValue));
            if (step->duration_raw() > 0)
            {
                rt.stepTimer.start(ae::q20_12_t::from_raw_value(step->duration_raw()));
            }
        }

        if (step->duration_raw() > 0)
        {
            if (rt.stepTimer.isFinished())
            {
                aegis::hal::setBrightness(static_cast<aegis::hal::Screen>(step->screen()),
                                          static_cast<int8_t>(step->end_value()));
                ++rt.timelineIndex;
                rt.stepStarted = false;
            }
            else
            {
                const int span = step->end_value() - step->start_value();
                const int delta = (rt.stepTimer.getProgress().raw_value() * span) >> 12;
                aegis::hal::setBrightness(static_cast<aegis::hal::Screen>(step->screen()),
                                          static_cast<int8_t>(step->start_value() + delta));
            }
        }
        else
        {
            const int interval = step->frame_interval() > 0 ? step->frame_interval() : 1;
            if (curFrame % static_cast<uint32_t>(interval) == 0)
            {
                if (rt.stepValue < step->end_value())
                {
                    ++rt.stepValue;
                }
                else if (rt.stepValue > step->end_value())
                {
                    --rt.stepValue;
                }
                aegis::hal::setBrightness(static_cast<aegis::hal::Screen>(step->screen()),
                                          static_cast<int8_t>(rt.stepValue));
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
        const uint32_t skipMask = static_cast<uint32_t>(step->skip_keys());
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
        const uint16_t subBldcnt = static_cast<uint16_t>(step->sub_bldcnt());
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
            }
            if (step->show_bg() && step->bg_id() >= 0 && step->bg_id() < 8 && rt.bgHandles[step->bg_id()] >= 0)
            {
                aegis::render::showBg(rt.bgHandles[step->bg_id()]);
            }
            applyBlendState(step->sub_screen(), static_cast<uint16_t>(step->bldcnt()), rt.stepValue);
            if (subBldcnt != 0)
            {
                applyBlendState(true, subBldcnt, rt.stepValue);
            }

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
                writeBlendAlpha(step->sub_screen(), rt.stepValue);
                if (subBldcnt != 0)
                {
                    writeBlendAlpha(true, rt.stepValue);
                }
                if (step->also_fade_sub_brightness())
                {
                    aegis::hal::setBrightness(aegis::hal::Screen::SUB, 0);
                }
                if (step->clear_sprite_blend_on_end())
                {
                    for (auto& sp : rt.sprites)
                    {
                        aegis::hal::setSpriteBlended(
                            sp.subScreen ? aegis::hal::Screen::SUB : aegis::hal::Screen::MAIN, sp.oamId, false);
                    }
                }
                ++rt.timelineIndex;
                rt.stepStarted = false;
            }
            else
            {
                const int span = step->end_value() - step->start_value();
                const int val = step->start_value() + ((rt.stepTimer.getProgress().raw_value() * span) >> 12);
                writeBlendAlpha(step->sub_screen(), val);
                if (subBldcnt != 0)
                {
                    writeBlendAlpha(true, val);
                }
                if (step->also_fade_sub_brightness())
                {
                    aegis::hal::setBrightness(aegis::hal::Screen::SUB, static_cast<int8_t>(-16 + val));
                }
            }
        }
        else
        {
            const int interval = step->frame_interval() > 0 ? step->frame_interval() : 4;
            if (curFrame % static_cast<uint32_t>(interval) == 0)
            {
                if (rt.stepValue < step->end_value())
                {
                    ++rt.stepValue;
                }
                else if (rt.stepValue > step->end_value())
                {
                    --rt.stepValue;
                }

                writeBlendAlpha(step->sub_screen(), rt.stepValue);
                if (subBldcnt != 0)
                {
                    writeBlendAlpha(true, rt.stepValue);
                }
            }
            if (rt.stepValue == step->end_value())
            {
                if (step->clear_sprite_blend_on_end())
                {
                    for (auto& sp : rt.sprites)
                    {
                        aegis::hal::setSpriteBlended(
                            sp.subScreen ? aegis::hal::Screen::SUB : aegis::hal::Screen::MAIN, sp.oamId, false);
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
                {
                    rt.scrollX = step->target_x();
                }
            }
            else if (rt.scrollX > step->target_x())
            {
                rt.scrollX -= (rt.scrollX - step->target_x()) / div + 1;
                if (rt.scrollX < step->target_x())
                {
                    rt.scrollX = step->target_x();
                }
            }

            if (rt.scrollY < step->target_y())
            {
                rt.scrollY += (step->target_y() - rt.scrollY) / div + 1;
                if (rt.scrollY > step->target_y())
                {
                    rt.scrollY = step->target_y();
                }
            }
            else if (rt.scrollY > step->target_y())
            {
                rt.scrollY -= (rt.scrollY - step->target_y()) / div + 1;
                if (rt.scrollY < step->target_y())
                {
                    rt.scrollY = step->target_y();
                }
            }
        }

        if (step->bg_id() >= 0 && step->bg_id() < 8 && rt.bgHandles[step->bg_id()] >= 0)
        {
            aegis::hal::setBgScroll(rt.bgHandles[step->bg_id()], -rt.scrollX, -rt.scrollY);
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
            aegis::components::TextLayer* tc = step->sub_screen() ? uiCtx->textSub : uiCtx->textMain;
            if (tc && step->text())
            {
                std::string content;
                if (step->text_bold())
                {
                    content.push_back(static_cast<char>(kTextInstructionMarker));
                    content.push_back(static_cast<char>(TextOpcode::STYLE_CHANGE));
                    content.push_back(static_cast<char>(TextStyleFlag::BOLD));
                }
                content.append(step->text()->str());
                aegis::text::drawText(
                    *tc, content, step->text_x(), step->text_y(), static_cast<TextColor>(step->text_color()));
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
    const flatbuffers::uoffset_t effectCount =
        static_cast<flatbuffers::uoffset_t>(std::min<std::size_t>(effects->size(), rt.effectStates.size()));
    for (flatbuffers::uoffset_t i = 0; i < effectCount; ++i)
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
                applyBlendState(fx->sub_screen(), static_cast<uint16_t>(fx->bldcnt()), st.currentAlpha);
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

                applyBlendState(fx->sub_screen(), static_cast<uint16_t>(fx->bldcnt()), st.currentAlpha);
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
                    applyBlendState(fx->sub_screen(), static_cast<uint16_t>(fx->bldcnt()), st.currentAlpha);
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
                    writeBlendAlpha(fx->sub_screen(), st.currentAlpha);
                }

                st.waveAngle += static_cast<uint16_t>(fx->wave_step());
                const int s = ae::math::sin(static_cast<ae::angle16_t>(st.waveAngle)).raw_value();
                const int rotSpeed = fx->base_speed() + ((s * fx->fluctuation()) >> 12);
                st.currentRotation += static_cast<uint16_t>(rotSpeed);

                if (fx->bg_id() >= 0 && fx->bg_id() < 8 && rt.bgHandles[fx->bg_id()] >= 0)
                {
                    aegis::hal::setBgRotateScale(rt.bgHandles[fx->bg_id()],
                                                 static_cast<int16_t>(st.currentRotation),
                                                 fx->scale_x(),
                                                 fx->scale_y());
                }
            }
            break;
        }
        }
    }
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

    for (auto [entity, tc] : registry.view<aegis::components::TextLayer>().each())
    {
        (void)entity;
        aegis::text::reset(tc);
    }
    for (auto [entity, mc] : registry.view<aegis::components::Movement>().each())
    {
        (void)entity;
        aegis::movement::reset(mc);
    }
    registry.clear<aegis::components::TextLayer>();
    registry.clear<aegis::components::Movement>();
    for (auto [entity, modelComp] : registry.view<aegis::components::Model>().each())
    {
        (void)entity;
        aegis::model::reset(modelComp);
    }
    for (auto [entity, animator] : registry.view<aegis::components::ModelAnimator>().each())
    {
        (void)entity;
        aegis::modelAnimator::reset(animator);
    }
    registry.clear<aegis::components::Model>();
    registry.clear<aegis::components::ModelAnimator>();
    registry.clear<aegis::components::Transform>();

    if (rt != nullptr)
    {
        cancelScenePreload(*rt);
        rt->env.cleanup();
        if (rt->is3DActive)
        {
            aegis::render::cleanup3DView();
            rt->is3DActive = false;
        }
        rt->graphics.unloadAll();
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
            beginSceneFadeOut(rt, std::move(pendingRelPath), pendingFadeRaw);
            return;
        }

        std::vector<uint8_t> preloadedBytes;
        if (rt.preloadedScenePath == pendingRelPath)
        {
            if (rt.preloadedSceneTask != 0)
            {
                while (!aegis::hal::isTaskDone(rt.preloadedSceneTask))
                {
                    audioSystem(registry);
                    aegis::hal::yieldThread();
                }
                aegis::hal::joinTask(rt.preloadedSceneTask);
                rt.preloadedSceneTask = 0;
            }
            preloadedBytes = std::move(rt.preloadedSceneBuffer);
            rt.preloadedScenePath.clear();
            rt.preloadedSceneFullPath.clear();
        }

        shutdownSceneHardware(registry);
        initializeLoadedScene(registry, rt, pendingRelPath, preloadedBytes.empty() ? nullptr : &preloadedBytes);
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
            aegis::hal::setBrightness(aegis::hal::Screen::BOTH, -16);
            rt.fadingOut = false;
            if (!rt.fadeOutTargetScene.empty())
            {
                requestSceneTransition(registry, rt.fadeOutTargetScene.c_str());
            }
        }
        else
        {
            const int fadeVal = rt.fadeOutTimer.getProgress().raw_value() >> 8;
            aegis::hal::setBrightness(aegis::hal::Screen::BOTH, static_cast<int8_t>(-fadeVal));
        }
        return;
    }

    const uint32_t keysPressed = currentKeysDown(registry);
    const uint32_t keysHeldNow = currentKeysHeld(registry);
    const bool modalBlocked = isSceneModalBlocked(registry);

    // 2. Video scene streaming
    if (const auto* vid = sceneDef->video(); vid != nullptr)
    {
        auto* ctrl = VideoController::getInstance();
        const uint32_t skipMask = static_cast<uint32_t>(vid->skip_keys());
        if (skipMask != 0 && (keysPressed & skipMask) != 0)
        {
            ctrl->stopInternalAudio();
            if (vid->skip_fade_out_raw() > 0 && vid->next_scene())
            {
                beginSceneFadeOut(rt, vid->next_scene()->str(), vid->skip_fade_out_raw());
            }
            else if (vid->next_scene())
            {
                requestSceneTransition(registry, vid->next_scene()->c_str());
            }
            return;
        }

        if (ctrl->update() == VideoPlaybackState::FINISHED)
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

            if ((keysPressed & static_cast<uint32_t>(tr->keys())) != 0)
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
                        beginSceneFadeOut(rt, tr->next_scene()->str(), tr->fade_out_raw());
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
    if (rt.timelineIndex >= totalSteps)
    {
        updateSceneEffects(rt, sceneDef);
    }

    // 5. 3D movement, data-driven tile triggers, and 3D render pass
    if (rt.playerEntity != entt::null && registry.valid(rt.playerEntity))
    {
        auto* movement = registry.try_get<aegis::components::Movement>(rt.playerEntity);
        const auto& renderSettings = getSceneRenderSettings(registry);

        if (!modalBlocked && movement && movement->active)
        {
            constexpr ae::q20_12_t dt = ae::q20_12_t::from_raw_value(68);
            auto* transform = registry.try_get<aegis::components::Transform>(rt.playerEntity);
            auto* animator = registry.try_get<aegis::components::ModelAnimator>(rt.playerEntity);
            aegis::movement::update(*movement,
                                    transform,
                                    dt,
                                    keysHeldNow,
                                    &getOrCreateCamera(registry),
                                    renderSettings.enableCharacterAnim,
                                    animator);

            const TileType tile = aegis::movement::getCurrentTile(*movement);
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

                    const uint32_t confirmMask = static_cast<uint32_t>(trig->confirm_keys());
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
            const CharacterPosition pos = aegis::movement::getPosition(*movement);
            auto& camSys = getOrCreateCamera(registry);
            camSys.setCharacterPosition(pos);
            const CameraPosition camPos = camSys.getCameraPosition();

            const Vec3<ae::q20_12_t> eye{camPos.eye.x, camPos.eye.y + rt.cameraYOffset, camPos.eye.z};
            aegis::hal::setCamera3D(eye, camPos.target, camPos.up);

            rt.env.draw();
            if (renderSettings.enableBillboards)
            {
                rt.env.drawBillboards(true, camPos.eye.x, camPos.eye.y, camPos.eye.z);
            }

            if (renderSettings.enableCharacterAnim)
            {
                constexpr ae::q20_12_t dt = ae::q20_12_t::from_raw_value(68);
                modelAnimatorSystem(registry, dt);
            }
            modelSystem(registry);

            aegis::hal::flush3D();
        }
    }
}
