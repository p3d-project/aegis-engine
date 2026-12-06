/**
 * @file    Sdl2Internal.hpp
 * @brief   Internal bridge declarations shared across the SDL2 + OpenGL 3.3 HAL implementation.
 * @author  Taha Rashid (TheBossT910 / thebosst)
 */

#pragma once

#ifndef SDL_MAIN_HANDLED
#define SDL_MAIN_HANDLED
#endif

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#endif

#include <SDL.h>
#include <cstdint>
#include <string>

#include "platform/sdl2/GlLoaderSdl2.hpp"

namespace aegis::hal::sdl2
{

inline constexpr int kScreenWidth = 256;
inline constexpr int kScreenHeight = 192;

/**
 * @brief Forwards an SDL event to the input subsystem.
 * @param event Polled SDL_Event.
 * @param windowW Current window width in pixels.
 * @param windowH Current window height in pixels.
 */
void handleInputEvent(const SDL_Event& event, int windowW, int windowH);

/**
 * @brief Composites a screen (0 = MAIN, 1 = SUB) into an RGBA8888 pixel buffer (256x192).
 * @param screenIndex 0 for MAIN (top), 1 for SUB (bottom).
 * @param outRgba Output buffer of kScreenWidth * kScreenHeight uint32_t pixels (ABGR/RGBA little-endian).
 * @param bg0Pixels3D Optional 256x192 RGBA8888 3D framebuffer pixels for MAIN BG0 (nullptr if 3D inactive).
 */
void compositeScreen2D(int screenIndex, uint32_t* outRgba, const uint32_t* bg0Pixels3D);

/**
 * @brief Returns true if the 3D renderer is currently active and has a rendered framebuffer.
 * @return True if 3D output should be composited onto MAIN BG0.
 */
bool is3DActive();

/**
 * @brief Returns pointer to the latest 256x192 RGBA8888 3D framebuffer pixels (top-to-bottom), or nullptr.
 * @return Pointer to kScreenWidth * kScreenHeight uint32_t pixels, or nullptr.
 */
const uint32_t* get3DFramebufferRgba();

/**
 * @brief Sets the resolved base data path so AudioSdl2 can locate SFX WAV files if present.
 * @param basePath Data directory path ending with '/'.
 */
void setAudioDataBasePath(const std::string& basePath);

/**
 * @brief Initializes OpenGL 3D resources once the SDL2 GL context is current.
 */
void initRenderer3DContext();

/**
 * @brief Releases OpenGL 3D resources before destroying the SDL2 GL context.
 */
void shutdownRenderer3DContext();

} // namespace aegis::hal::sdl2
