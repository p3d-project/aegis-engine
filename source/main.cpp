/**
 * @file    main.cpp
 * @brief   Example showing how to use EnTT
 * @note    Example based from https://github.com/skypjack/entt#code-example
 * @author  Taha Rashid (TheBossT910 / thebosst)
 */

#include "scene.hpp"
#include "systems/systems.hpp"
#include "ui/ui.hpp"
#include <entt/entt.hpp>

// main program execution
int main()
{
    printf("start!\n\n");

    entt::registry registry;

    const entt::entity entity = registry.create();

    // load initial scene
    loadScene(registry, SCENES_BINARY_PATH);

    // load initial UI
    loadUI(UIId::MainMenu);

    // update loop
    for (int i = 0; i < 3; i++)
    {
        // run systems
        inputSystem(registry);
        exampleSystem(registry);
        renderSystem(registry);

        // renders UI
        renderUI(registry, UIId::MainMenu);
    }

    unloadUI(UIId::MainMenu);
    unloadScene(registry);

    printf("done!\n\n");
}
