/**
 * @file    ResourceManager.hpp
 * @brief   Generational-handle resource cache, FAT/NitroFS path router, shared palette deduplicator, and VRAM tracker.
 * @author  Taha Rashid (TheBossT910 / thebosst)
 */

#pragma once

#include "memory/MemoryArena.hpp"
#include "memory/ScopedHandles.hpp"
#include "types/GraphicsTypes.hpp"

#include <cstddef>
#include <cstdint>
#include <etl/array.h>
#include <flatbuffers/flatbuffers.h>
#include <string>
#include <string_view>

namespace aegis::resources
{

/**
 * @brief Storage mount selector supporting FAT (writable/large) vs. NitroFS (read-only/small) on NDS.
 */
enum class StorageMount : std::uint8_t
{
    Auto = 0,   ///< Uses aegis::io::getBasePath() (unified /data/ on PC/Web, fat:/data/ on NDS).
    Fat = 1,    ///< Explicitly targets FAT storage on NDS (same as Auto on PC/Web).
    NitroFs = 2 ///< Explicitly targets NitroFS (nitro:/) on NDS (falls back to Auto on PC/Web).
};

/**
 * @brief Lightweight 4-byte generational handle into a ResourceManager slot table.
 */
template <typename TagT> struct ResourceHandle
{
    static constexpr std::uint16_t kInvalidIndex = 0xFFFFu;

    std::uint16_t index = kInvalidIndex;
    std::uint16_t generation = 0u;

    bool isValid() const noexcept
    {
        return index != kInvalidIndex;
    }

    bool operator==(const ResourceHandle&) const noexcept = default;
};

struct FlatBufferTag
{
};
struct GraphicTag
{
};
struct Texture3DTag
{
};

using FlatBufferHandle = ResourceHandle<FlatBufferTag>;
using GraphicHandle = ResourceHandle<GraphicTag>;
using Texture3DHandle = ResourceHandle<Texture3DTag>;

/**
 * @brief Live VRAM and RAM cache telemetry tracked by ResourceManager.
 */
struct VramBudgetStats
{
    std::size_t texture3DBytes = 0u;
    std::size_t graphicTileBytes = 0u;
    std::size_t graphicPaletteBytes = 0u;
    std::uint32_t uniquePalettes = 0u;
    std::uint32_t deduplicatedPaletteHits = 0u;
    std::uint32_t cacheHits = 0u;
    std::uint32_t cacheMisses = 0u;
};

/**
 * @brief Computes a deterministic 32-bit FNV-1a hash over a byte range.
 */
inline constexpr std::uint32_t fnv1a32Bytes(const std::uint8_t* data, std::size_t size) noexcept
{
    std::uint32_t hash = 2166136261u;
    for (std::size_t i = 0u; i < size; ++i)
    {
        hash ^= data[i];
        hash *= 16777619u;
    }
    return hash;
}

/**
 * @brief Computes a deterministic 32-bit FNV-1a hash over a string_view.
 */
inline constexpr std::uint32_t fnv1a32(std::string_view text) noexcept
{
    std::uint32_t hash = 2166136261u;
    for (char c : text)
    {
        hash ^= static_cast<std::uint8_t>(c);
        hash *= 16777619u;
    }
    return hash;
}

/**
 * @brief Resolves a relative asset path against the configured StorageMount.
 */
std::string resolveStoragePath(std::string_view relativePath, StorageMount mount = StorageMount::Auto);

/**
 * @brief Arena-backed, generational-handle resource cache owned by aegis::Engine.
 *
 * Supports Persistent vs. Scene lifetime scopes, shared 16-color palette deduplication,
 * 3D texture caching with RAII UniqueTexture ownership, and O(1) scene arena reclamation.
 */
class ResourceManager
{
  public:
    static constexpr std::size_t kMaxFlatBuffers = 64u;
    static constexpr std::size_t kMaxGraphics = 64u;
    static constexpr std::size_t kMaxPalettes = 64u;
    static constexpr std::size_t kMaxTextures3D = 64u;

    explicit ResourceManager(aegis::mem::MemoryManager& memory) noexcept : mMemory(memory)
    {
    }

    ~ResourceManager()
    {
        releaseAll();
    }

    ResourceManager(const ResourceManager&) = delete;
    ResourceManager& operator=(const ResourceManager&) = delete;

    /**
     * @brief Loads (or returns cached) binary file into the arena for @p scope.
     */
    FlatBufferHandle loadBinary(std::string_view path,
                                aegis::mem::ResourceScope scope = aegis::mem::ResourceScope::Scene,
                                StorageMount mount = StorageMount::Auto);

    /**
     * @brief Loads and verifies a FlatBuffers root table into the arena for @p scope.
     */
    template <typename RootT>
    const RootT* loadFlatBuffer(std::string_view path,
                                bool (*verifyFn)(flatbuffers::Verifier&),
                                aegis::mem::ResourceScope scope = aegis::mem::ResourceScope::Scene,
                                StorageMount mount = StorageMount::Auto,
                                FlatBufferHandle* outHandle = nullptr)
    {
        const FlatBufferHandle handle = loadBinary(path, scope, mount);
        if (!handle.isValid())
        {
            return nullptr;
        }
        std::size_t size = 0u;
        const std::uint8_t* data = getBinaryData(handle, &size);
        if (data == nullptr || size == 0u)
        {
            return nullptr;
        }
#ifndef NDEBUG
        if (verifyFn != nullptr)
        {
            flatbuffers::Verifier verifier(data, size);
            if (!verifyFn(verifier))
            {
                return nullptr;
            }
        }
#else
        (void)verifyFn;
#endif
        if (outHandle != nullptr)
        {
            *outHandle = handle;
        }
        return flatbuffers::GetRoot<RootT>(data);
    }

    /**
     * @brief Returns raw bytes for a valid FlatBufferHandle (or nullptr if stale/invalid).
     */
    const std::uint8_t* getBinaryData(FlatBufferHandle handle, std::size_t* outSize = nullptr) const noexcept;

    /**
     * @brief Registers or deduplicates a 2D graphic asset (tiles, optional map, and content-hashed shared palette).
     */
    GraphicHandle loadGraphicFromMemory(std::string_view cacheKey,
                                        const void* tiles,
                                        std::size_t tilesSize,
                                        const void* pal,
                                        std::size_t palSize,
                                        const void* map,
                                        std::size_t mapSize,
                                        aegis::mem::ResourceScope scope = aegis::mem::ResourceScope::Scene);

    /**
     * @brief Loads a 2D graphic (.img.bin / .pal.bin / .map.bin) from storage with shared palette deduplication.
     */
    GraphicHandle loadGraphic(std::string_view relativeBasePath,
                              aegis::mem::ResourceScope scope = aegis::mem::ResourceScope::Scene,
                              StorageMount mount = StorageMount::Auto);

    /**
     * @brief Returns a pointer to the cached GraphicAsset (or nullptr if stale/invalid).
     */
    const GraphicAsset* getGraphic(GraphicHandle handle) const noexcept;

    /**
     * @brief Loads (or returns cached) a graphic and returns a by-value view of its arena-backed buffers.
     * @return GraphicAsset with `id == -1` and null buffers if loading failed. Buffers remain valid until the
     *         owning scope is released.
     */
    GraphicAsset loadGraphicAsset(std::string_view relativeBasePath,
                                  aegis::mem::ResourceScope scope = aegis::mem::ResourceScope::Scene,
                                  StorageMount mount = StorageMount::Auto);

    /**
     * @brief Uploads or returns a deduplicated 3D GPU texture owned via RAII UniqueTexture.
     */
    Texture3DHandle loadTexture3D(std::string_view cacheKey,
                                  std::uint16_t width,
                                  std::uint16_t height,
                                  const void* bitmap,
                                  bool isRGBA,
                                  bool wrapRepeat,
                                  aegis::mem::ResourceScope scope = aegis::mem::ResourceScope::Scene);

    /**
     * @brief Returns the underlying HAL TextureHandle (or -1 if stale/invalid).
     */
    aegis::hal::TextureHandle getTexture3D(Texture3DHandle handle) const noexcept;

    /**
     * @brief Releases all resources in @p scope (destroying RAII VRAM handles, bumping generations,
     *        and resetting the Scene bump arena when @p scope == ResourceScope::Scene).
     */
    void releaseScope(aegis::mem::ResourceScope scope);

    /**
     * @brief Releases both Scene and Persistent scopes cleanly (called during Engine teardown).
     */
    void releaseAll();

    /**
     * @brief Returns live VRAM & cache hit/dedup telemetry.
     */
    const VramBudgetStats& stats() const noexcept
    {
        return mStats;
    }

  private:
    struct BinarySlot
    {
        std::uint32_t pathHash = 0u;
        std::uint16_t generation = 1u;
        bool active = false;
        aegis::mem::ResourceScope scope = aegis::mem::ResourceScope::Scene;
        std::uint8_t* data = nullptr;
        std::size_t size = 0u;
    };

    struct PaletteSlot
    {
        std::uint32_t contentHash = 0u;
        bool active = false;
        aegis::mem::ResourceScope scope = aegis::mem::ResourceScope::Scene;
        std::uint8_t* data = nullptr;
        std::size_t size = 0u;
    };

    struct GraphicSlot
    {
        std::uint32_t pathHash = 0u;
        std::uint16_t generation = 1u;
        bool active = false;
        aegis::mem::ResourceScope scope = aegis::mem::ResourceScope::Scene;
        GraphicAsset asset{};
    };

    struct Texture3DSlot
    {
        std::uint32_t pathHash = 0u;
        std::uint16_t generation = 1u;
        bool active = false;
        aegis::mem::ResourceScope scope = aegis::mem::ResourceScope::Scene;
        aegis::mem::UniqueTexture texture;
        std::size_t vramBytes = 0u;
    };

    std::uint8_t* internPalette(const void* pal, std::size_t palSize, aegis::mem::ResourceScope scope);

    aegis::mem::MemoryManager& mMemory;
    etl::array<BinarySlot, kMaxFlatBuffers> mBinaries{};
    etl::array<PaletteSlot, kMaxPalettes> mPalettes{};
    etl::array<GraphicSlot, kMaxGraphics> mGraphics{};
    etl::array<Texture3DSlot, kMaxTextures3D> mTextures3D{};
    VramBudgetStats mStats{};
};

} // namespace aegis::resources
