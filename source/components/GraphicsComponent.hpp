/**
 * @file GraphicsComponent.hpp
 * @brief Orchestrates graphic loading and management
 *
 * @author Taha Rashid (TheBossT910 / thebosst)
 */

#pragma once

#include "types/GraphicsTypes.hpp"
#include "utils/IOUtils.hpp"

#include <etl/vector.h>
#include <string>
#include <utility>

/**
 * @brief Component that loads, tracks, and frees 2D graphic assets (tiles, palettes, and maps) in RAM.
 */
class GraphicsComponent
{
  public:
    GraphicsComponent() = default;

    ~GraphicsComponent()
    {
        destroy();
    }

    GraphicsComponent(const GraphicsComponent&) = delete;
    GraphicsComponent& operator=(const GraphicsComponent&) = delete;

    GraphicsComponent(GraphicsComponent&& other) noexcept
        : id(other.id), loadedGraphics(std::move(other.loadedGraphics))
    {
        other.id = -1;
        other.loadedGraphics.clear();
    }

    GraphicsComponent& operator=(GraphicsComponent&& other) noexcept
    {
        if (this != &other)
        {
            destroy();
            id = other.id;
            loadedGraphics = std::move(other.loadedGraphics);
            other.id = -1;
            other.loadedGraphics.clear();
        }
        return *this;
    }

    void destroy();

    /**
     * @brief Loads a graphic asset's tiles, pal, and map into memory
     *
     * @param path Path relative to the base path.
     * @return GraphicAsset with the loaded graphics data
     */
    GraphicAsset loadGraphic(const std::string& path);

    /**
     * @brief Unload a specific graphic asset from memory
     *
     * @param asset Asset to unload
     */
    void unloadGraphic(GraphicAsset& asset);

    /**
     * @brief Unload all graphic assets from memory
     */
    void unloadAll();

  private:
    /// @brief A GraphicAsset's index in loadedGraphics
    int id = -1;

    // TODO: set vector size to something appropriate
    etl::vector<GraphicAsset, 64> loadedGraphics;
};
