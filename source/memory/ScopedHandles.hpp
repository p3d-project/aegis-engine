/**
 * @file    ScopedHandles.hpp
 * @brief   Zero-overhead move-only RAII wrappers for HAL VRAM, sprite, display-list, and audio handles.
 * @author  Taha Rashid (TheBossT910 / thebosst)
 */

#pragma once

#include "hal/Display2D.hpp"
#include "hal/Renderer3D.hpp"

#include <cstdint>
#include <utility>

namespace aegis::mem
{

/**
 * @brief Move-only RAII owner for a 3D GPU texture handle (auto-calls destroyTexture3D on destruction).
 */
class UniqueTexture
{
  public:
    UniqueTexture() = default;

    explicit UniqueTexture(aegis::hal::TextureHandle handle) noexcept : mHandle(handle)
    {
    }

    ~UniqueTexture()
    {
        reset();
    }

    UniqueTexture(const UniqueTexture&) = delete;
    UniqueTexture& operator=(const UniqueTexture&) = delete;

    UniqueTexture(UniqueTexture&& other) noexcept : mHandle(std::exchange(other.mHandle, -1))
    {
    }

    UniqueTexture& operator=(UniqueTexture&& other) noexcept
    {
        if (this != &other)
        {
            reset();
            mHandle = std::exchange(other.mHandle, -1);
        }
        return *this;
    }

    void reset(aegis::hal::TextureHandle newHandle = -1) noexcept
    {
        if (mHandle >= 0)
        {
            aegis::hal::destroyTexture3D(mHandle);
        }
        mHandle = newHandle;
    }

    aegis::hal::TextureHandle release() noexcept
    {
        return std::exchange(mHandle, -1);
    }

    aegis::hal::TextureHandle get() const noexcept
    {
        return mHandle;
    }

    explicit operator bool() const noexcept
    {
        return mHandle >= 0;
    }

  private:
    aegis::hal::TextureHandle mHandle = -1;
};

/**
 * @brief Move-only RAII owner for an OAM sprite graphics allocation (auto-calls freeSpriteGfx on destruction).
 */
class UniqueSpriteGfx
{
  public:
    UniqueSpriteGfx() = default;

    UniqueSpriteGfx(aegis::hal::Screen screen, aegis::hal::SpriteGfxHandle handle) noexcept
        : mScreen(screen), mHandle(handle)
    {
    }

    ~UniqueSpriteGfx()
    {
        reset();
    }

    UniqueSpriteGfx(const UniqueSpriteGfx&) = delete;
    UniqueSpriteGfx& operator=(const UniqueSpriteGfx&) = delete;

    UniqueSpriteGfx(UniqueSpriteGfx&& other) noexcept
        : mScreen(other.mScreen), mHandle(std::exchange(other.mHandle, nullptr))
    {
    }

    UniqueSpriteGfx& operator=(UniqueSpriteGfx&& other) noexcept
    {
        if (this != &other)
        {
            reset();
            mScreen = other.mScreen;
            mHandle = std::exchange(other.mHandle, nullptr);
        }
        return *this;
    }

    void reset(aegis::hal::Screen screen = aegis::hal::Screen::MAIN,
               aegis::hal::SpriteGfxHandle newHandle = nullptr) noexcept
    {
        if (mHandle != nullptr)
        {
            aegis::hal::freeSpriteGfx(mScreen, mHandle);
        }
        mScreen = screen;
        mHandle = newHandle;
    }

    aegis::hal::SpriteGfxHandle release() noexcept
    {
        return std::exchange(mHandle, nullptr);
    }

    aegis::hal::SpriteGfxHandle get() const noexcept
    {
        return mHandle;
    }

    aegis::hal::Screen screen() const noexcept
    {
        return mScreen;
    }

    explicit operator bool() const noexcept
    {
        return mHandle != nullptr;
    }

  private:
    aegis::hal::Screen mScreen = aegis::hal::Screen::MAIN;
    aegis::hal::SpriteGfxHandle mHandle = nullptr;
};

/**
 * @brief Move-only RAII owner for a compiled 3D GX display list handle (auto-calls releaseDisplayList).
 */
class UniqueDisplayList
{
  public:
    UniqueDisplayList() = default;

    explicit UniqueDisplayList(aegis::hal::DisplayListHandle handle) noexcept : mHandle(handle)
    {
    }

    ~UniqueDisplayList()
    {
        reset();
    }

    UniqueDisplayList(const UniqueDisplayList&) = delete;
    UniqueDisplayList& operator=(const UniqueDisplayList&) = delete;

    UniqueDisplayList(UniqueDisplayList&& other) noexcept : mHandle(std::exchange(other.mHandle, 0))
    {
    }

    UniqueDisplayList& operator=(UniqueDisplayList&& other) noexcept
    {
        if (this != &other)
        {
            reset();
            mHandle = std::exchange(other.mHandle, 0);
        }
        return *this;
    }

    void reset(aegis::hal::DisplayListHandle newHandle = 0) noexcept
    {
        if (mHandle != 0)
        {
            aegis::hal::releaseDisplayList(mHandle);
        }
        mHandle = newHandle;
    }

    aegis::hal::DisplayListHandle release() noexcept
    {
        return std::exchange(mHandle, 0);
    }

    aegis::hal::DisplayListHandle get() const noexcept
    {
        return mHandle;
    }

    explicit operator bool() const noexcept
    {
        return mHandle != 0;
    }

  private:
    aegis::hal::DisplayListHandle mHandle = 0;
};

} // namespace aegis::mem
