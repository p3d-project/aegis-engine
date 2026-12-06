/**
 * @file    main.cpp
 * @brief   Aegis Engine standalone entry point.
 * @author  Taha Rashid (TheBossT910 / thebosst)
 */

#include "Scene.hpp"
#include "hal/System.hpp"
#include "systems/Systems.hpp"
#include "ui/UI.hpp"
#include "utils/IOUtils.hpp"
#include <entt/entt.hpp>
#include <etl/string_view.h>
#include <string>

constexpr etl::string_view scenesPath = "nitro:/scenes.bin";

/**
 * @brief Entry point for the standalone Aegis Engine demo.
 * @param argc Command-line argument count.
 * @param argv Command-line argument vector.
 * @return Exit status code.
 */
int main(int argc, char* argv[])
{
    std::string basePath;
    if (!aegis::hal::initSystem(argc, argv, basePath))
    {
        aegis::hal::fatalError("Failed to initialize platform");
        return 1;
    }
    aegis::io::setBasePath(basePath);

    entt::registry registry;
    loadScene(registry, scenesPath);

    while (!aegis::hal::shouldQuit())
    {
        aegis::hal::beginFrame();
        uiSystem(registry);
        sceneSystem(registry);
        aegis::hal::endFrame();
    }

    unloadAllUIScreens(registry);
    unloadScene(registry);
    aegis::hal::shutdownSystem();
    return 0;
}
