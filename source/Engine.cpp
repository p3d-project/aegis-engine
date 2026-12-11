/**
 * @file    Engine.cpp
 * @brief   Implements portable RAII aegis::Engine lifecycle and 60 Hz deterministic ECS loop via aegis::hal.
 * @author  Taha Rashid (TheBossT910 / thebosst)
 */

#include "Engine.hpp"

#include "Scene.hpp"
#include "components/TextComponent.hpp"
#include "core/Logger.hpp"
#include "core/Timer.hpp"
#include "hal/Input.hpp"
#include "hal/System.hpp"
#include "systems/AudioSystem.hpp"
#include "systems/CameraSystem.hpp"
#include "systems/Systems.hpp"
#include "ui/UI.hpp"
#include "utils/IOUtils.hpp"
#include "utils/MathUtils.hpp"

namespace aegis
{

Engine::Engine(int argc, char* argv[], const EngineConfig& config)
    : mDt(ae::math::div(ae::q20_12_t{1}, ae::q20_12_t{60}))
{
    if (!aegis::hal::initSystem(argc, argv, mBasePath))
    {
        return;
    }

    setLogBasePath(mBasePath);
    setLogFrameSource(aegis::hal::frameCounter());
    setTimerFrameSource(aegis::hal::frameCounter());
    aegis::io::setBasePath(mBasePath);
    clearLog();

    if (config.initAudio)
    {
        aegis::audio::init(mRegistry, config.soundbankBin);
        mAudioInitialized = true;
    }

    if (config.initCamera)
    {
        auto& cam = mRegistry.ctx().contains<CameraSystem>() ? mRegistry.ctx().get<CameraSystem>()
                                                             : mRegistry.ctx().emplace<CameraSystem>();
        cam.init();
        mCameraInitialized = true;
    }

    mReady = true;
}

Engine::~Engine()
{
    if (!mReady)
    {
        return;
    }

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
    aegis::hal::shutdownSystem();
}

int32_t Engine::frameCount() const
{
    return *aegis::hal::frameCounter();
}

void Engine::frameTickTrampoline(void* userData)
{
    auto* engine = static_cast<Engine*>(userData);
    if (engine != nullptr)
    {
        engine->stepFrame(engine->mHooks);
    }
}

void Engine::stepFrame(const FrameHooks& hooks)
{
    if (!mReady)
    {
        return;
    }

    aegis::hal::pollInput();

    auto& uiCtx = getOrCreateUIContext(mRegistry);
    uiCtx.keysDown = aegis::hal::keysDown();
    uiCtx.keysHeld = aegis::hal::keysHeld();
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
}

void Engine::run(const FrameHooks& hooks)
{
    if (!mReady)
    {
        return;
    }

    mHooks = hooks;
    aegis::hal::runMainLoop(frameTickTrampoline, this);
}

} // namespace aegis
