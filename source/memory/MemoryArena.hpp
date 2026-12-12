/**
 * @file    MemoryArena.hpp
 * @brief   Three-tier DS-safe linear bump memory arenas (Persistent, Scene, Stream) with zero heap fragmentation.
 * @author  Taha Rashid (TheBossT910 / thebosst)
 */

#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>

namespace aegis::mem
{

/**
 * @brief Asset lifetime tier matching the P3D Filesystem HLD (Persistent vs. On-Demand Scene vs. Stream).
 */
enum class ResourceScope : std::uint8_t
{
    Persistent = 0, ///< Survives scene transitions (save, default font, core HUD/UI, player model).
    Scene = 1,      ///< Freed in O(1) on scene/environment unload (environments, one-shot views, scripts).
    Stream = 2      ///< Ring-buffered streaming media (QOA music, .vid video).
};

/**
 * @brief Contiguous bump/linear byte arena with power-of-two alignment and O(1) reset().
 *
 * Eliminates heap fragmentation on 4 MB Nintendo DS RAM for variable-size assets
 * (FlatBuffers binaries, collision maps, 2D graphic tiles/maps/palettes).
 */
class LinearArena
{
  public:
    LinearArena() = default;

    /**
     * @brief Allocates a backing buffer of @p capacityBytes bytes.
     */
    explicit LinearArena(std::size_t capacityBytes)
        : mOwnedStorage(capacityBytes > 0 ? std::make_unique<std::uint8_t[]>(capacityBytes) : nullptr),
          mBase(mOwnedStorage.get()), mCapacity(capacityBytes)
    {
    }

    /**
     * @brief Wraps an externally-owned buffer (e.g., static .bss storage on NDS) without heap allocation.
     */
    LinearArena(std::uint8_t* externalBuffer, std::size_t capacityBytes) noexcept
        : mBase(externalBuffer), mCapacity(externalBuffer != nullptr ? capacityBytes : 0u)
    {
    }

    LinearArena(const LinearArena&) = delete;
    LinearArena& operator=(const LinearArena&) = delete;
    LinearArena(LinearArena&&) noexcept = default;
    LinearArena& operator=(LinearArena&&) noexcept = default;

    /**
     * @brief Allocates @p sizeBytes aligned to @p alignment (must be power of two, default 8).
     * @return Pointer to allocated bytes, or nullptr if capacity is exceeded or size is 0.
     */
    std::uint8_t* allocate(std::size_t sizeBytes, std::size_t alignment = 8u) noexcept
    {
        if (mBase == nullptr || sizeBytes == 0u)
        {
            return nullptr;
        }
        if (alignment == 0u || (alignment & (alignment - 1u)) != 0u)
        {
            alignment = 8u;
        }

        const std::size_t alignedOffset = (mOffset + (alignment - 1u)) & ~(alignment - 1u);
        if (alignedOffset > mCapacity || sizeBytes > (mCapacity - alignedOffset))
        {
            return nullptr;
        }

        std::uint8_t* ptr = mBase + alignedOffset;
        mOffset = alignedOffset + sizeBytes;
        if (mOffset > mHighWaterMark)
        {
            mHighWaterMark = mOffset;
        }
        return ptr;
    }

    /**
     * @brief Resets the arena offset to 0 in O(1) time without freeing backing storage.
     */
    void reset() noexcept
    {
        mOffset = 0u;
    }

    std::size_t used() const noexcept
    {
        return mOffset;
    }

    std::size_t capacity() const noexcept
    {
        return mCapacity;
    }

    std::size_t remaining() const noexcept
    {
        return mCapacity - mOffset;
    }

    std::size_t highWaterMark() const noexcept
    {
        return mHighWaterMark;
    }

  private:
    std::unique_ptr<std::uint8_t[]> mOwnedStorage;
    std::uint8_t* mBase = nullptr;
    std::size_t mCapacity = 0u;
    std::size_t mOffset = 0u;
    std::size_t mHighWaterMark = 0u;
};

/**
 * @brief Owns the Persistent and Scene linear arenas for an aegis::Engine instance.
 */
class MemoryManager
{
  public:
#ifdef AE_PLATFORM_NDS
    static constexpr std::size_t kDefaultPersistentBytes = 256u * 1024u; ///< 256 KB NDS persistent asset arena.
    static constexpr std::size_t kDefaultSceneBytes = 1536u * 1024u;     ///< 1.5 MB NDS scene-scoped bump arena.
#else
    static constexpr std::size_t kDefaultPersistentBytes = 512u * 1024u; ///< 512 KB persistent asset arena.
    static constexpr std::size_t kDefaultSceneBytes = 4096u * 1024u;     ///< 4 MB scene-scoped bump arena.
#endif

    explicit MemoryManager(std::size_t persistentBytes = kDefaultPersistentBytes,
                           std::size_t sceneBytes = kDefaultSceneBytes)
        : mPersistentArena(persistentBytes), mSceneArena(sceneBytes)
    {
    }

    LinearArena& arenaFor(ResourceScope scope) noexcept
    {
        return (scope == ResourceScope::Persistent) ? mPersistentArena : mSceneArena;
    }

    const LinearArena& arenaFor(ResourceScope scope) const noexcept
    {
        return (scope == ResourceScope::Persistent) ? mPersistentArena : mSceneArena;
    }

    LinearArena& persistentArena() noexcept
    {
        return mPersistentArena;
    }

    const LinearArena& persistentArena() const noexcept
    {
        return mPersistentArena;
    }

    LinearArena& sceneArena() noexcept
    {
        return mSceneArena;
    }

    const LinearArena& sceneArena() const noexcept
    {
        return mSceneArena;
    }

    void resetSceneArena() noexcept
    {
        mSceneArena.reset();
    }

  private:
    LinearArena mPersistentArena;
    LinearArena mSceneArena;
};

} // namespace aegis::mem
