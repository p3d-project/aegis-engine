/**
 * @file    ResourceManager.cpp
 * @brief   Implements generational-handle resource caching, shared palette deduplication, and VRAM tracking.
 * @author  Taha Rashid (TheBossT910 / thebosst)
 */

#include "resources/ResourceManager.hpp"

#include "core/Logger.hpp"
#include "utils/FlatBufferLoader.hpp"
#include "utils/IOUtils.hpp"

#include <cstdio>
#include <cstring>

namespace aegis::resources
{
namespace
{
bool readFileIntoArena(const std::string& fullPath,
                       aegis::mem::LinearArena& arena,
                       std::uint8_t*& outPtr,
                       std::size_t& outSize)
{
    outPtr = nullptr;
    outSize = 0u;
    if (fullPath.empty())
    {
        return false;
    }

    aegis::io::ScopedFile file(std::fopen(fullPath.c_str(), "rb"), &std::fclose);
    if (!file)
    {
        return false;
    }

    if (std::fseek(file.get(), 0, SEEK_END) != 0)
    {
        return false;
    }

    const long fileSize = std::ftell(file.get());
    std::rewind(file.get());
    if (fileSize <= 0)
    {
        return false;
    }

    const std::size_t byteCount = static_cast<std::size_t>(fileSize);
    std::uint8_t* dest = arena.allocate(byteCount, 8u);
    if (dest == nullptr)
    {
        return false;
    }

    if (std::fread(dest, 1u, byteCount, file.get()) != byteCount)
    {
        return false;
    }

    outPtr = dest;
    outSize = byteCount;
    return true;
}
} // namespace

std::string resolveStoragePath(std::string_view relativePath, StorageMount mount)
{
    if (relativePath.empty())
    {
        return {};
    }

    // Already absolute, dot-relative, or explicitly scheme-prefixed (e.g., "/...", "./...", "fat:/...", "nitro:/...")
    if (relativePath.front() == '/' || relativePath.rfind("./", 0) == 0 || relativePath.rfind("../", 0) == 0 ||
        relativePath.find(":/") != std::string_view::npos)
    {
        return std::string(relativePath);
    }

    const std::string basePath = aegis::io::getBasePath();
    if (!basePath.empty() && relativePath.size() >= basePath.size() &&
        relativePath.compare(0, basePath.size(), basePath) == 0)
    {
        return std::string(relativePath);
    }

#ifdef AE_PLATFORM_NDS
    if (mount == StorageMount::NitroFs)
    {
        return "nitro:/" + std::string(relativePath);
    }
    if (mount == StorageMount::Fat)
    {
        return "fat:/data/" + std::string(relativePath);
    }
#else
    (void)mount;
#endif

    return aegis::io::getBasePath() + std::string(relativePath);
}

FlatBufferHandle ResourceManager::loadBinary(std::string_view path, aegis::mem::ResourceScope scope, StorageMount mount)
{
    const std::string resolved = resolveStoragePath(path, mount);
    if (resolved.empty())
    {
        return {};
    }

    const std::uint32_t hash = fnv1a32(resolved);
    for (std::size_t i = 0u; i < mBinaries.size(); ++i)
    {
        if (mBinaries[i].active && mBinaries[i].pathHash == hash)
        {
            ++mStats.cacheHits;
            return FlatBufferHandle{static_cast<std::uint16_t>(i), mBinaries[i].generation};
        }
    }

    for (std::size_t i = 0u; i < mBinaries.size(); ++i)
    {
        if (!mBinaries[i].active)
        {
            std::uint8_t* ptr = nullptr;
            std::size_t size = 0u;
            if (!readFileIntoArena(resolved, mMemory.arenaFor(scope), ptr, size))
            {
                return {};
            }

            ++mStats.cacheMisses;
            mBinaries[i].pathHash = hash;
            mBinaries[i].active = true;
            mBinaries[i].scope = scope;
            mBinaries[i].data = ptr;
            mBinaries[i].size = size;
            return FlatBufferHandle{static_cast<std::uint16_t>(i), mBinaries[i].generation};
        }
    }

    return {};
}

const std::uint8_t* ResourceManager::getBinaryData(FlatBufferHandle handle, std::size_t* outSize) const noexcept
{
    if (!handle.isValid() || handle.index >= mBinaries.size())
    {
        return nullptr;
    }
    const BinarySlot& slot = mBinaries[handle.index];
    if (!slot.active || slot.generation != handle.generation)
    {
        return nullptr;
    }
    if (outSize != nullptr)
    {
        *outSize = slot.size;
    }
    return slot.data;
}

std::uint8_t* ResourceManager::internPalette(const void* pal, std::size_t palSize, aegis::mem::ResourceScope scope)
{
    if (pal == nullptr || palSize == 0u)
    {
        return nullptr;
    }

    const auto* palBytes = static_cast<const std::uint8_t*>(pal);
    const std::uint32_t contentHash = fnv1a32Bytes(palBytes, palSize);

    // Deduplicate identical palettes across sprites/backgrounds (matches P3D Filesystem HLD)
    for (const PaletteSlot& slot : mPalettes)
    {
        if (slot.active && slot.contentHash == contentHash && slot.size == palSize &&
            std::memcmp(slot.data, palBytes, palSize) == 0)
        {
            // Only reuse a Persistent palette for a Persistent asset (or any palette for a Scene asset)
            if (scope == aegis::mem::ResourceScope::Scene || slot.scope == aegis::mem::ResourceScope::Persistent)
            {
                ++mStats.deduplicatedPaletteHits;
                return slot.data;
            }
        }
    }

    for (PaletteSlot& slot : mPalettes)
    {
        if (!slot.active)
        {
            std::uint8_t* dest = mMemory.arenaFor(scope).allocate(palSize, 4u);
            if (dest == nullptr)
            {
                return nullptr;
            }
            std::memcpy(dest, palBytes, palSize);
            slot.contentHash = contentHash;
            slot.active = true;
            slot.scope = scope;
            slot.data = dest;
            slot.size = palSize;
            ++mStats.uniquePalettes;
            mStats.graphicPaletteBytes += palSize;
            return dest;
        }
    }

    return nullptr;
}

GraphicHandle ResourceManager::loadGraphicFromMemory(std::string_view cacheKey,
                                                     const void* tiles,
                                                     std::size_t tilesSize,
                                                     const void* pal,
                                                     std::size_t palSize,
                                                     const void* map,
                                                     std::size_t mapSize,
                                                     aegis::mem::ResourceScope scope)
{
    if (cacheKey.empty() || tiles == nullptr || tilesSize == 0u)
    {
        return {};
    }

    const std::uint32_t hash = fnv1a32(cacheKey);
    for (std::size_t i = 0u; i < mGraphics.size(); ++i)
    {
        if (mGraphics[i].active && mGraphics[i].pathHash == hash)
        {
            ++mStats.cacheHits;
            return GraphicHandle{static_cast<std::uint16_t>(i), mGraphics[i].generation};
        }
    }

    for (std::size_t i = 0u; i < mGraphics.size(); ++i)
    {
        if (!mGraphics[i].active)
        {
            auto& arena = mMemory.arenaFor(scope);
            std::uint8_t* tilesCopy = arena.allocate(tilesSize, 4u);
            if (tilesCopy == nullptr)
            {
                return {};
            }
            std::memcpy(tilesCopy, tiles, tilesSize);

            std::uint8_t* mapCopy = nullptr;
            if (map != nullptr && mapSize > 0u)
            {
                mapCopy = arena.allocate(mapSize, 4u);
                if (mapCopy == nullptr)
                {
                    return {};
                }
                std::memcpy(mapCopy, map, mapSize);
            }

            std::uint8_t* palPtr = internPalette(pal, palSize, scope);

            ++mStats.cacheMisses;
            GraphicSlot& slot = mGraphics[i];
            slot.pathHash = hash;
            slot.active = true;
            slot.scope = scope;
            slot.asset.id = static_cast<int>(i);
            slot.asset.tiles = tilesCopy;
            slot.asset.tilesLen = static_cast<uint32_t>(tilesSize);
            slot.asset.pal = palPtr;
            slot.asset.palLen = (palPtr != nullptr) ? static_cast<uint32_t>(palSize) : 0u;
            slot.asset.map = mapCopy;
            slot.asset.mapLen = (mapCopy != nullptr) ? static_cast<uint32_t>(mapSize) : 0u;
            mStats.graphicTileBytes += tilesSize + ((mapCopy != nullptr) ? mapSize : 0u);
            return GraphicHandle{static_cast<std::uint16_t>(i), slot.generation};
        }
    }

    return {};
}

GraphicHandle ResourceManager::loadGraphic(std::string_view relativeBasePath,
                                           aegis::mem::ResourceScope scope,
                                           StorageMount mount)
{
    (void)mount;
    if (relativeBasePath.empty())
    {
        return {};
    }

    // getAssetFilePath also resolves directory-style references (dir -> dir/dir.<suffix>) used by asset data.
    const std::string baseStr(relativeBasePath);
    const std::string imgPath = aegis::io::getAssetFilePath(baseStr, ".img.bin");
    const std::string mapPath = aegis::io::getAssetFilePath(baseStr, ".map.bin");
    const std::string palPath = aegis::io::getAssetFilePath(baseStr, ".pal.bin");

    const std::uint32_t hash = fnv1a32(imgPath);
    for (std::size_t i = 0u; i < mGraphics.size(); ++i)
    {
        if (mGraphics[i].active && mGraphics[i].pathHash == hash)
        {
            ++mStats.cacheHits;
            return GraphicHandle{static_cast<std::uint16_t>(i), mGraphics[i].generation};
        }
    }

    auto& arena = mMemory.arenaFor(scope);
    std::uint8_t* tilesPtr = nullptr;
    std::size_t tilesSize = 0u;
    if (!readFileIntoArena(imgPath, arena, tilesPtr, tilesSize))
    {
        logMessage(LogSeverity::WARNING, "Failed to load tiles for graphic: " + baseStr);
        return {};
    }

    std::uint8_t* mapPtr = nullptr;
    std::size_t mapSize = 0u;
    readFileIntoArena(mapPath, arena, mapPtr, mapSize);

    std::vector<std::uint8_t> palTmp;
    std::uint8_t* palPtr = nullptr;
    std::size_t palSize = 0u;
    if (aegis::io::readBinaryFile(palPath, palTmp) && !palTmp.empty())
    {
        palPtr = internPalette(palTmp.data(), palTmp.size(), scope);
        if (palPtr != nullptr)
        {
            palSize = palTmp.size();
        }
    }

    for (std::size_t i = 0u; i < mGraphics.size(); ++i)
    {
        if (!mGraphics[i].active)
        {
            ++mStats.cacheMisses;
            GraphicSlot& slot = mGraphics[i];
            slot.pathHash = hash;
            slot.active = true;
            slot.scope = scope;
            slot.asset.id = static_cast<int>(i);
            slot.asset.tiles = tilesPtr;
            slot.asset.tilesLen = static_cast<uint32_t>(tilesSize);
            slot.asset.pal = palPtr;
            slot.asset.palLen = static_cast<uint32_t>(palSize);
            slot.asset.map = mapPtr;
            slot.asset.mapLen = static_cast<uint32_t>(mapSize);
            mStats.graphicTileBytes += tilesSize + mapSize;
            return GraphicHandle{static_cast<std::uint16_t>(i), slot.generation};
        }
    }

    return {};
}

const GraphicAsset* ResourceManager::getGraphic(GraphicHandle handle) const noexcept
{
    if (!handle.isValid() || handle.index >= mGraphics.size())
    {
        return nullptr;
    }
    const GraphicSlot& slot = mGraphics[handle.index];
    if (!slot.active || slot.generation != handle.generation)
    {
        return nullptr;
    }
    return &slot.asset;
}

GraphicAsset ResourceManager::loadGraphicAsset(std::string_view relativeBasePath,
                                               aegis::mem::ResourceScope scope,
                                               StorageMount mount)
{
    const GraphicAsset* asset = getGraphic(loadGraphic(relativeBasePath, scope, mount));
    return (asset != nullptr) ? *asset : GraphicAsset{};
}

Texture3DHandle ResourceManager::loadTexture3D(std::string_view cacheKey,
                                               std::uint16_t width,
                                               std::uint16_t height,
                                               const void* bitmap,
                                               bool isRGBA,
                                               bool wrapRepeat,
                                               aegis::mem::ResourceScope scope)
{
    if (cacheKey.empty() || bitmap == nullptr || width == 0u || height == 0u)
    {
        return {};
    }

    const std::uint32_t hash = fnv1a32(cacheKey);
    for (std::size_t i = 0u; i < mTextures3D.size(); ++i)
    {
        if (mTextures3D[i].active && mTextures3D[i].pathHash == hash)
        {
            ++mStats.cacheHits;
            return Texture3DHandle{static_cast<std::uint16_t>(i), mTextures3D[i].generation};
        }
    }

    for (std::size_t i = 0u; i < mTextures3D.size(); ++i)
    {
        if (!mTextures3D[i].active)
        {
            const aegis::hal::TextureHandle rawHandle =
                aegis::hal::createTexture3D(width, height, bitmap, isRGBA, wrapRepeat);
            if (rawHandle < 0)
            {
                return {};
            }

            ++mStats.cacheMisses;
            const std::size_t bytes = static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * 2u;
            Texture3DSlot& slot = mTextures3D[i];
            slot.pathHash = hash;
            slot.active = true;
            slot.scope = scope;
            slot.texture.reset(rawHandle);
            slot.vramBytes = bytes;
            mStats.texture3DBytes += bytes;
            return Texture3DHandle{static_cast<std::uint16_t>(i), slot.generation};
        }
    }

    return {};
}

aegis::hal::TextureHandle ResourceManager::getTexture3D(Texture3DHandle handle) const noexcept
{
    if (!handle.isValid() || handle.index >= mTextures3D.size())
    {
        return -1;
    }
    const Texture3DSlot& slot = mTextures3D[handle.index];
    if (!slot.active || slot.generation != handle.generation)
    {
        return -1;
    }
    return slot.texture.get();
}

void ResourceManager::releaseScope(aegis::mem::ResourceScope scope)
{
    for (BinarySlot& slot : mBinaries)
    {
        if (slot.active && slot.scope == scope)
        {
            slot.active = false;
            slot.data = nullptr;
            slot.size = 0u;
            ++slot.generation;
        }
    }

    for (GraphicSlot& slot : mGraphics)
    {
        if (slot.active && slot.scope == scope)
        {
            const std::size_t bytes =
                static_cast<std::size_t>(slot.asset.tilesLen) + static_cast<std::size_t>(slot.asset.mapLen);
            mStats.graphicTileBytes = (mStats.graphicTileBytes >= bytes) ? (mStats.graphicTileBytes - bytes) : 0u;
            slot.active = false;
            slot.asset = GraphicAsset{};
            ++slot.generation;
        }
    }

    for (PaletteSlot& slot : mPalettes)
    {
        if (slot.active && slot.scope == scope)
        {
            mStats.graphicPaletteBytes =
                (mStats.graphicPaletteBytes >= slot.size) ? (mStats.graphicPaletteBytes - slot.size) : 0u;
            if (mStats.uniquePalettes > 0u)
            {
                --mStats.uniquePalettes;
            }
            slot.active = false;
            slot.data = nullptr;
            slot.size = 0u;
        }
    }

    for (Texture3DSlot& slot : mTextures3D)
    {
        if (slot.active && slot.scope == scope)
        {
            mStats.texture3DBytes =
                (mStats.texture3DBytes >= slot.vramBytes) ? (mStats.texture3DBytes - slot.vramBytes) : 0u;
            slot.texture.reset();
            slot.active = false;
            slot.vramBytes = 0u;
            ++slot.generation;
        }
    }

    if (scope == aegis::mem::ResourceScope::Scene)
    {
        mMemory.resetSceneArena();
    }
    else if (scope == aegis::mem::ResourceScope::Persistent)
    {
        mMemory.persistentArena().reset();
    }
}

void ResourceManager::releaseAll()
{
    releaseScope(aegis::mem::ResourceScope::Scene);
    releaseScope(aegis::mem::ResourceScope::Persistent);
}

} // namespace aegis::resources
