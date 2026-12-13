/**
 * @file    TextLayer.hpp
 * @brief   Pure POD bitmap text layer ECS component stored by value in entt::registry.
 * @author  Gregory Munro (ggmini)
 * @author  Taha Rashid (TheBossT910 / thebosst)
 */

#pragma once

#include "systems/TextSystem.hpp"
#include "types/TextTypes.hpp"

#include <cstdint>
#include <memory>

namespace aegis::components
{

/**
 * @brief Live 8bpp bitmap text rendering state driven by TextSystem.
 */
struct TextLayer
{
    bool active = false;
    TextSystem ts{};
    std::unique_ptr<Text> appearingText;
    std::unique_ptr<Font> font;
    uint16_t* videoBuffer = nullptr;
    int fontSize = 0;
    int letterSpacing = 1;
    int lineSpacing = 2;
    int spaceWidth = 2;
};

} // namespace aegis::components
