/**
 * @file    Engine.cpp
 * @brief   Implements RAII aegis::Engine initialization, deterministic 60 Hz tick, and teardown.
 * @author  Taha Rashid (TheBossT910 / thebosst)
 */

#include "Engine.hpp"

#include "Scene.hpp"
#include "ui/UI.hpp"
#include "utils/MathUtils.hpp"

#ifdef __NDS__
#include "components/TextComponent.hpp"
#include "core/Logger.hpp"
#include "core/Timer.hpp"
#include "systems/AudioSystem.hpp"
#include "systems/CameraSystem.hpp"
#include "systems/Systems.hpp"
#include "utils/IOUtils.hpp"

#include <cstdlib>
#include <fat.h>
#include <filesystem.h>
#include <nds.h>
#endif

namespace aegis
{
namespace
{
volatile int32_t gEngineFrameCounter = 0;

#ifdef __NDS__
void vblankFrameHandler()
{
    gEngineFrameCounter = gEngineFrameCounter + 1;
}
#endif
} // namespace

Engine::Engine(int argc, char* argv[], const EngineConfig& config)
    : mDt(ae::math::div(ae::q20_12_t{1}, ae::q20_12_t{60}))
{
#ifdef __NDS__
    defaultExceptionHandler();
    irqSet(IRQ_VBLANK, vblankFrameHandler);
    irqEnable(IRQ_VBLANK);
    consoleDebugInit(DebugDevice_NOCASH);

    if (config.useNitroFs)
    {
        if (!nitroFSInit(nullptr))
        {
            return;
        }
        mBasePath = "nitro:/";
    }
    else
    {
        if (!fatInitDefault())
        {
            return;
        }
        mBasePath = "fat:/data/";
        if (argc > 0 && argv[0] != nullptr)
        {
            const std::string execPath(argv[0]);
            const std::size_t lastSlash = execPath.find_last_of('/');
            if (lastSlash != std::string::npos)
            {
                mBasePath = execPath.substr(0, lastSlash + 1) + "data/";
            }
        }
    }

    TIMER0_CR = TIMER_ENABLE | TIMER_DIV_1;
    std::srand(TIMER0_DATA);

    setLogBasePath(mBasePath);
    setLogFrameSource(&gEngineFrameCounter);
    setTimerFrameSource(&gEngineFrameCounter);
    aegis::io::setBasePath(mBasePath);
    clearLog();

    if (config.initAudio)
    {
        aegis::audio::init(mRegistry, const_cast<void*>(config.soundbankBin));
        mAudioInitialized = true;
    }

    if (config.initCamera)
    {
        auto& cam = mRegistry.ctx().contains<CameraSystem>() ? mRegistry.ctx().get<CameraSystem>()
                                                             : mRegistry.ctx().emplace<CameraSystem>();
        cam.init();
        mCameraInitialized = true;
    }
#else
    (void)argc;
    (void)argv;
    (void)config;
    mBasePath = "data/";
#endif

    mReady = true;
}

Engine::~Engine()
{
    if (!mReady)
    {
        return;
    }

#ifdef __NDS__
    shutdownSceneHardware(mRegistry);
    if (mCameraInitialized)
    {
        if (auto* cam = mRegistry.ctx().find<CameraSystem>())
        {
            cam->shutdown();
        }
    }
    if (mAudioInitialized)
    {
        aegis::audio::shutdown(mRegistry);
    }
#else
    unloadAllUIScreens(mRegistry);
    unloadScene(mRegistry);
#endif
}

int32_t Engine::frameCount() const
{
    return gEngineFrameCounter;
}

void Engine::stepFrame(const FrameHooks& hooks)
{
    if (!mReady)
    {
        return;
    }

#ifdef __NDS__
    scanKeys();

    auto& uiCtx = getOrCreateUIContext(mRegistry);
    uiCtx.keysDown = keysDown();
    uiCtx.keysHeld = keysHeld();
    uiCtx.keysConsumed = 0;
    uiCtx.dt = mDt;

    if (mAudioInitialized)
    {
        audioSystem(mRegistry);
    }
    if (mCameraInitialized)
    {
        cameraSystem(mRegistry);
    }
    if (hooks.onUpdate.is_valid())
    {
        hooks.onUpdate(mRegistry, mDt);
    }

    uiSystem(mRegistry);
    sceneSystem(mRegistry);

    if (hooks.onPostScene.is_valid())
    {
        hooks.onPostScene(mRegistry, mDt);
    }

    for (auto [entity, text] : mRegistry.view<TextComponent>().each())
    {
        (void)entity;
        if (text.active)
        {
            text.update(mDt);
        }
    }

    bgUpdate();
    oamUpdate(&oamMain);
    oamUpdate(&oamSub);
#else
    gEngineFrameCounter = gEngineFrameCounter + 1;
    auto& uiCtx = getOrCreateUIContext(mRegistry);
    uiCtx.keysConsumed = 0;
    uiCtx.dt = mDt;

    if (hooks.onUpdate.is_valid())
    {
        hooks.onUpdate(mRegistry, mDt);
    }

    uiSystem(mRegistry);

    if (hooks.onPostScene.is_valid())
    {
        hooks.onPostScene(mRegistry, mDt);
    }
#endif
}

void Engine::run(const FrameHooks& hooks)
{
    if (!mReady)
    {
        return;
    }

    mHooks = hooks;

#ifdef __NDS__
    while (true)
    {
        swiWaitForVBlank();
        stepFrame(mHooks);
    }
#else
    stepFrame(mHooks);
#endif
}

} // namespace aegis
