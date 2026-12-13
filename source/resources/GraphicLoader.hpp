/**
 * @file    GraphicLoader.hpp
 * @brief   RAII 2D graphic asset loader managing tiles, palettes, and tilemaps in RAM.
 * @author  Taha Rashid (TheBossT910 / thebosst)
 */

#pragma once

#include "types/GraphicsTypes.hpp"
#include "utils/IOUtils.hpp"

#include <etl/vector.h>
#include <string>

namespace aegis::resources
{

/**
 * @brief Bitmask selecting which graphic companion files (.img.bin, .pal.bin, .map.bin) to open.
 * @details Skipping unused suffixes (e.g. .map.bin for sprites, .pal/.map for 3D textures) avoids
 *          wasted SD/FAT fopen lookups on Nintendo DS.
 */
enum class GraphicLoadFlags : uint8_t
{
    TILES = 1u << 0,
    PALETTE = 1u << 1,
    MAP = 1u << 2,
    TILES_AND_PALETTE = TILES | PALETTE,
    ALL = TILES | PALETTE | MAP,
};

constexpr GraphicLoadFlags operator|(GraphicLoadFlags a, GraphicLoadFlags b) noexcept
{
    return static_cast<GraphicLoadFlags>(static_cast<uint8_t>(a) | static_cast<uint8_t>(b));
}

constexpr bool hasGraphicFlag(GraphicLoadFlags mask, GraphicLoadFlags flag) noexcept
{
    return (static_cast<uint8_t>(mask) & static_cast<uint8_t>(flag)) != 0u;
}

/**
 * @brief Loads, tracks, and deterministically frees 2D graphic assets (tiles, palettes, maps) using RAII FileBuffer.
 */
class GraphicLoader
{
  public:
    static constexpr std::size_t kMaxLoadedGraphics = 64u;

    GraphicLoader() = default;
    ~GraphicLoader() = default;

    GraphicLoader(const GraphicLoader&) = delete;
    GraphicLoader& operator=(const GraphicLoader&) = delete;
    GraphicLoader(GraphicLoader&&) noexcept = default;
    GraphicLoader& operator=(GraphicLoader&&) noexcept = default;

    /**
     * @brief Raw RAM buffers for a single graphic asset, safe to populate on a background worker thread.
     */
    struct RawGraphicBuffers
    {
        FileBuffer tiles;
        FileBuffer pal;
        FileBuffer map;
    };

    /**
     * @brief Loads requested graphic files into main RAM without touching loader state or VRAM.
     * @note Thread-safe: may be called from a background cothread/std::thread worker.
     */
    static RawGraphicBuffers loadGraphicBuffers(const std::string& path,
                                                GraphicLoadFlags flags = GraphicLoadFlags::ALL);

    /**
     * @brief Commits preloaded RAM buffers into this loader on the main thread and returns a GraphicAsset handle.
     */
    GraphicAsset commitGraphicBuffers(RawGraphicBuffers&& buffers);

    /**
     * @brief Loads requested graphic files into RAM.
     * @param path Relative or full base asset path (supports both flat and directory-style paths).
     * @param flags Bitmask selecting which companion files (.img/.pal/.map) to load.
     * @return GraphicAsset handle (id == -1 and null buffers on failure).
     */
    GraphicAsset loadGraphic(const std::string& path, GraphicLoadFlags flags = GraphicLoadFlags::ALL);

    /**
     * @brief Releases a previously loaded graphic asset's RAM buffers immediately and invalidates @p asset.
     * @param asset GraphicAsset returned by loadGraphic().
     */
    void unloadGraphic(GraphicAsset& asset);

    /**
     * @brief Releases all currently loaded graphic assets.
     */
    void unloadAll();

    /**
     * @brief Returns the number of currently retained graphic assets in RAM.
     */
    std::size_t activeCount() const noexcept
    {
        return mLoaded.size();
    }

  private:
    struct StoredGraphic
    {
        int id = -1;
        FileBuffer tiles;
        FileBuffer pal;
        FileBuffer map;
    };

    int mNextId = -1;
    etl::vector<StoredGraphic, kMaxLoadedGraphics> mLoaded;
};

} // namespace aegis::resources
