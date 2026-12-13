/**
 * @file    GraphicLoader.cpp
 * @brief   Implements RAII 2D graphic asset loading and RAM lifecycle management.
 * @author  Taha Rashid (TheBossT910 / thebosst)
 */

#include "resources/GraphicLoader.hpp"

#include "core/Logger.hpp"

#include <algorithm>
#include <utility>

namespace aegis::resources
{

GraphicAsset GraphicLoader::loadGraphic(const std::string& path)
{
    if (mLoaded.full())
    {
        logMessage(LogSeverity::ERROR, "LoadedGraphics capacity exceeded");
        return GraphicAsset{};
    }

    FileBuffer tiles = aegis::io::openFileBuffer(aegis::io::getAssetFilePath(path, ".img.bin"));
    if (tiles.get() == nullptr)
    {
        logMessage(LogSeverity::WARNING, "Failed to load tiles for graphic: " + path);
        return GraphicAsset{};
    }

    FileBuffer pal = aegis::io::openFileBuffer(aegis::io::getAssetFilePath(path, ".pal.bin"));
    FileBuffer map = aegis::io::openFileBuffer(aegis::io::getAssetFilePath(path, ".map.bin"));

    StoredGraphic& entry =
        mLoaded.emplace_back(StoredGraphic{++mNextId, std::move(tiles), std::move(pal), std::move(map)});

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

void GraphicLoader::unloadGraphic(GraphicAsset& asset)
{
    if (asset.id < 0)
    {
        return;
    }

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
    mLoaded.clear();
}

} // namespace aegis::resources
