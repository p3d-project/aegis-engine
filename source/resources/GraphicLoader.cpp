/**
 * @file    GraphicLoader.cpp
 * @brief   Implements RAII 2D graphic asset loading and RAM lifecycle management.
 * @author  Taha Rashid (TheBossT910 / thebosst)
 */

#include "resources/GraphicLoader.hpp"

#include "core/Logger.hpp"
#include "hal/Display2D.hpp"

#include <algorithm>
#include <utility>

namespace aegis::resources
{

GraphicLoader::RawGraphicBuffers GraphicLoader::loadGraphicBuffers(const std::string& path, GraphicLoadFlags flags)
{
    RawGraphicBuffers out{};
    if (hasGraphicFlag(flags, GraphicLoadFlags::TILES))
    {
        out.tiles = aegis::io::openAssetFileBuffer(path, ".img.bin");
        if (out.tiles.get() == nullptr)
        {
            logMessage(LogSeverity::WARNING, "Failed to load tiles for graphic: " + path);
            return out;
        }
    }

    if (hasGraphicFlag(flags, GraphicLoadFlags::PALETTE))
    {
        out.pal = aegis::io::openAssetFileBuffer(path, ".pal.bin");
    }
    if (hasGraphicFlag(flags, GraphicLoadFlags::MAP))
    {
        out.map = aegis::io::openAssetFileBuffer(path, ".map.bin");
    }
    return out;
}

GraphicAsset GraphicLoader::commitGraphicBuffers(RawGraphicBuffers&& buffers)
{
    if (buffers.tiles.get() == nullptr)
    {
        return GraphicAsset{};
    }
    if (mLoaded.full())
    {
        logMessage(LogSeverity::ERROR, "LoadedGraphics capacity exceeded");
        return GraphicAsset{};
    }

    StoredGraphic& entry = mLoaded.emplace_back(
        StoredGraphic{++mNextId, std::move(buffers.tiles), std::move(buffers.pal), std::move(buffers.map)});

    GraphicAsset asset;
    asset.id = entry.id;
    asset.tiles = entry.tiles.get();
    asset.tilesLen = entry.tiles.length();
    asset.pal = entry.pal.get();
    asset.palLen = entry.pal.length();
    asset.map = entry.map.get();
    asset.mapLen = entry.map.length();
    return asset;
}

GraphicAsset GraphicLoader::loadGraphic(const std::string& path, GraphicLoadFlags flags)
{
    if (mLoaded.full())
    {
        logMessage(LogSeverity::ERROR, "LoadedGraphics capacity exceeded");
        return GraphicAsset{};
    }

    return commitGraphicBuffers(loadGraphicBuffers(path, flags));
}

void GraphicLoader::unloadGraphic(GraphicAsset& asset)
{
    if (asset.id < 0)
    {
        return;
    }

    // Ensure any in-flight async DMA reading from this buffer has finished before freeing RAM.
    aegis::hal::waitForDma();

    auto it = std::find_if(
        mLoaded.begin(), mLoaded.end(), [id = asset.id](const StoredGraphic& entry) { return entry.id == id; });

    if (it != mLoaded.end())
    {
        mLoaded.erase(it);
    }

    asset = GraphicAsset{};
}

void GraphicLoader::unloadAll()
{
    aegis::hal::waitForDma();
    mLoaded.clear();
}

} // namespace aegis::resources
