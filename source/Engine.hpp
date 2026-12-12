/**
 * @file    Engine.hpp
 * @brief   RAII root engine class owning entt::registry and managing deterministic subsystem lifecycle.
 * @author  Taha Rashid (TheBossT910 / thebosst)
 */

#pragma once

#include "memory/MemoryArena.hpp"
#include "resources/ResourceManager.hpp"
#include "types/Types.hpp"

#include <cstdint>
#include <entt/entt.hpp>
#include <etl/delegate.h>
#include <string>

namespace aegis
{

/**
 * @brief Startup configuration for aegis::Engine.
 */
struct EngineConfig
{
    const void* soundbankBin =
        nullptr;            ///< Optional NDS Maxmod soundbank binary pointer (nullptr on PC/Web or streaming-only).
    bool initAudio = true;  ///< Whether to initialize aegis::audio.
    bool initCamera = true; ///< Whether to initialize CameraSystem.
};

/**
 * @brief Optional per-frame callbacks invoked by Engine::run() / Engine::stepFrame().
 */
struct FrameHooks
{
    using Callback = etl::delegate<void(entt::registry&, ae::q20_12_t)>;

    Callback onUpdate{};    ///< Runs after audio/camera & before uiSystem/sceneSystem (game logic, input, menus).
    Callback onPostScene{}; ///< Runs after sceneSystem & before text updates (scene flow / transitions).
};

/**
 * @brief RAII root owner of the Aegis Engine runtime, ECS registry, and subsystem lifetimes.
 *
 * Construction initializes the platform, I/O/log base paths, frame sources, and core subsystems.
 * Destruction automatically tears down all active subsystems in strict reverse order
 * (scene/UI/VRAM -> camera -> audio -> platform).
 */
class Engine
{
  public:
    /**
     * @brief Constructs and initializes the engine runtime.
     * @param argc   Command-line argument count from main().
     * @param argv   Command-line argument vector from main().
     * @param config Optional subsystem initialization flags.
     */
    Engine(int argc, char* argv[], const EngineConfig& config = {});

    /**
     * @brief Tears down active scene/UI hardware, camera, audio, and platform resources in reverse order.
     */
    ~Engine();

    Engine(const Engine&) = delete;
    Engine& operator=(const Engine&) = delete;

    /**
     * @brief Returns true if platform initialization succeeded and the engine is ready to run.
     */
    bool isReady() const
    {
        return mReady;
    }

    /**
     * @brief Returns mutable access to the owned EnTT registry.
     */
    entt::registry& registry()
    {
        return mRegistry;
    }

    /**
     * @brief Returns read-only access to the owned EnTT registry.
     */
    const entt::registry& registry() const
    {
        return mRegistry;
    }

    /**
     * @brief Returns the engine-owned arena memory manager.
     */
    aegis::mem::MemoryManager& memory()
    {
        return mMemory;
    }

    /**
     * @brief Returns the engine-owned resource cache.
     */
    aegis::resources::ResourceManager& resources()
    {
        return mResources;
    }

    /**
     * @brief Returns the resolved data directory base path (ending with '/').
     */
    const std::string& dataBasePath() const
    {
        return mBasePath;
    }

    /**
     * @brief Returns the monotonic 60 Hz frame counter value.
     */
    int32_t frameCount() const;

    /**
     * @brief Executes a single deterministic 60 Hz engine tick using @p hooks.
     */
    void stepFrame(const FrameHooks& hooks = {});

    /**
     * @brief Runs the 60 Hz deterministic ECS loop until platform exit.
     * @param hooks Optional game-specific per-frame callbacks.
     */
    void run(const FrameHooks& hooks = {});

  private:
    static void frameTickTrampoline(void* userData);

    // Declaration order is teardown order in reverse: registry dies first, then resources, then memory.
    aegis::mem::MemoryManager mMemory;
    aegis::resources::ResourceManager mResources{mMemory};
    entt::registry mRegistry;
    std::string mBasePath;
    FrameHooks mHooks;
    ae::q20_12_t mDt;
    bool mReady = false;
    bool mAudioInitialized = false;
    bool mCameraInitialized = false;
};

} // namespace aegis
