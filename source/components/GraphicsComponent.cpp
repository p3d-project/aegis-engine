/**
 * @file    GraphicsComponent.cpp
 * @brief   Implements 2D graphic asset loading and RAM lifecycle management.
 * @author  Taha Rashid (TheBossT910 / thebosst)
 */

#include "GraphicsComponent.hpp"
#include "core/Logger.hpp"
#include <algorithm>

void GraphicsComponent::destroy()
{
    unloadAll();
}

GraphicAsset GraphicsComponent::loadGraphic(const std::string& path)
{
    GraphicAsset asset;

    if (loadedGraphics.full())
    {
        logMessage(LogSeverity::ERROR, "LoadedGraphics capacity exceeded");
        return asset;
    }

    asset.id = ++id;
    asset.tiles = aegis::io::loadToRAM(aegis::io::getAssetFilePath(path, ".img.bin"), &asset.tilesLen);
    asset.pal = aegis::io::loadToRAM(aegis::io::getAssetFilePath(path, ".pal.bin"), &asset.palLen);
    asset.map = aegis::io::loadToRAM(aegis::io::getAssetFilePath(path, ".map.bin"), &asset.mapLen);

    if (asset.tiles == nullptr)
    {
        logMessage(LogSeverity::WARNING, "Failed to load tiles for graphic: " + path);
        aegis::io::unloadFromRAM(asset.tiles);
        aegis::io::unloadFromRAM(asset.pal);
        aegis::io::unloadFromRAM(asset.map);
        return GraphicAsset{};
    }

    loadedGraphics.push_back(asset);

    return asset;
}

void GraphicsComponent::unloadGraphic(GraphicAsset& asset)
{
    if (asset.id < 0)
    {
        return;
    }

    auto it = std::find_if(
        loadedGraphics.begin(), loadedGraphics.end(), [id = asset.id](const GraphicAsset& ga) { return ga.id == id; });

    // asset was not found
    if (it == loadedGraphics.end())
    {
        return;
    }

    aegis::io::unloadFromRAM(asset.tiles);
    aegis::io::unloadFromRAM(asset.pal);
    aegis::io::unloadFromRAM(asset.map);

    asset.id = -1;
    asset.tiles = nullptr;
    asset.tilesLen = 0;
    asset.pal = nullptr;
    asset.palLen = 0;
    asset.map = nullptr;
    asset.mapLen = 0;

    loadedGraphics.erase(it);
}

void GraphicsComponent::unloadAll()
{
    while (!loadedGraphics.empty())
    {
        unloadGraphic(loadedGraphics.back());
    }
}
