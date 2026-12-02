/**
 * @file    main.cpp
 * @brief   Aegis Engine Nintendo DS entry point
 * @author  Taha Rashid (TheBossT910 / thebosst)
 */

#include "scene.hpp"
#include "systems/systems.hpp"
#include "ui/ui.hpp"
#include <entt/entt.hpp>
#include <etl/string_view.h>
#include <filesystem.h>
#include <nds.h>

constexpr etl::string_view scenesPath = "nitro:/scenes.bin";

int main()
{
    defaultExceptionHandler();
    const bool nitroReady = nitroFSInit(nullptr);
    entt::registry registry;
    UIScreenId uiScreen = UIScreenId::MainMenu;

    // load initial scene
    if (nitroReady)
    {
        loadScene(registry, scenesPath.data());
    }

    // load initial UI
    loadUI(uiScreen);

    // Run ECS
    while (true)
    {
        swiWaitForVBlank();
        inputSystem(registry);
        renderSystem(registry);
        exampleSystem(registry);
        renderUI(registry, UIScreenId::MainMenu);
    }

    unloadUI(uiScreen);
    unloadScene(registry);
}
