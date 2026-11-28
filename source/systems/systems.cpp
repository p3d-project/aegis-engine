/**
 * @file    systems.cpp
 * @brief   Example showing how to make systems
 * @note    Example based from https://github.com/skypjack/entt#code-example
 * @author  Taha Rashid (TheBossT910 / thebosst)
 */

#include "systems.hpp"
#include "components_generated.h"

namespace
{
template <typename Component>
[[nodiscard]] Component* tryGetPointerComponent(entt::registry& registry, entt::entity entity)
{
    const auto* component = registry.try_get<Component*>(entity);
    return component != nullptr ? *component : nullptr;
}
} // namespace

void exampleSystem(entt::registry& registry)
{
    for (auto entity : registry.view<entt::entity>())
    {
        if (auto* pos = tryGetPointerComponent<Components::Position>(registry, entity))
        {
            printf("pos:x - %f\n", pos->x());
            printf("pos:y - %f\n", pos->y());
        }

        if (auto* vel = tryGetPointerComponent<Components::Velocity>(registry, entity))
        {
            printf("vel:dx - %f\n", vel->dx());
            printf("vel:dy - %f\n", vel->dy());
        }
    }

    printf("exampleSystem: running\n\n");
}

// TODO: implement
void renderSystem(entt::registry& registry)
{
    // GraphicsData is stored as a pointer into the scene buffer.
    // ...
    printf("renderSystem: running\n\n");
}

// TODO: implement
void inputSystem(entt::registry& registry)
{
    // ...
    printf("inputSystem: running\n\n");
}
