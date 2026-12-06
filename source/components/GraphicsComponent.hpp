/**
 * @file GraphicsComponent.hpp
 * @brief Orchestrates graphic loading and management
 *
 * @author Taha Rashid (TheBossT910 / thebosst)
 */

#pragma once

#include "types/GraphicsTypes.hpp"
#include "types/types.hpp"
#include "utils/IOUtils.hpp"

#include <etl/vector.h>
#include <string>

class GraphicsComponent
{
  public:
    bool active = false;

    void init()
    {
    }

    void destroy();

    void update(ae::q20_12_t /*dt*/)
    {
    }

    /**
     * @brief Loads a graphic asset's tiles, pal, and map into memory
     *
     * @param path Path relative to the base path.
     * @return GraphicAsset with the loaded graphics data
     */
    GraphicAsset loadGraphic(const std::string& path);

    /**
     * @brief Loads a sprite graphic asset into memory
     *
     * @param spritePath Base sprite directory path relative to the IO base path.
     * @param filename Sprite asset leaf name (resolved by the game's asset registry).
     * @return GraphicAsset with the loaded graphics data
     */
    GraphicAsset loadSpriteGraphic(const std::string& spritePath, const std::string& filename);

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
