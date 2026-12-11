/**
 * @file    main.cpp
 * @brief   Aegis Engine Nintendo DS standalone entry point.
 * @author  Taha Rashid (TheBossT910 / thebosst)
 */

#include "Scene.hpp"
#include "systems/Systems.hpp"
#include "ui/UI.hpp"
#include <entt/entt.hpp>
#include <etl/string_view.h>
#include <filesystem.h>
#include <nds.h>

constexpr etl::string_view scenesPath = "nitro:/scenes.bin";

/**
 * @brief Entry point for the standalone Aegis Engine demo ROM.
 * @return Exit status code.
 */
int main()
{
    defaultExceptionHandler();
    const bool nitroReady = nitroFSInit(nullptr);
    entt::registry registry;

    if (nitroReady)
    {
        requestSceneTransition(registry, scenesPath);
    }

    while (true)
    {
        swiWaitForVBlank();
        uiSystem(registry);
        sceneSystem(registry);
    }

    unloadAllUIScreens(registry);
    unloadScene(registry);
    return 0;
}
