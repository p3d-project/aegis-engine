/**
 * @file    Sdl3Internal.hpp
 * @brief   Internal bridge declarations shared across the SDL3 multi-platform HAL implementation.
 * @author  Taha Rashid (TheBossT910 / thebosst)
 */

#pragma once

#ifdef __APPLE__
#include <TargetConditionals.h>
#endif

#if !defined(__ANDROID__) && !(defined(__APPLE__) && TARGET_OS_IPHONE)
#ifndef SDL_MAIN_HANDLED
#define SDL_MAIN_HANDLED
#endif
#endif

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#endif

#include <SDL3/SDL.h>
#include <cstdint>
#include <string>

#include "platform/sdl3/GlLoaderSdl3.hpp"

namespace aegis::hal::sdl3
{

inline constexpr int kScreenWidth = 256;
inline constexpr int kScreenHeight = 192;

/**
 * @brief Initializes SDL3 gamepad subsystem hooks.
 */
void initInputSdl3();

/**
 * @brief Releases opened SDL3 gamepad handles.
 */
void shutdownInputSdl3();

/**
 * @brief Forwards an SDL3 event to the input subsystem.
 * @param event Polled SDL_Event.
 * @param windowW Current window width in logical pixels.
 * @param windowH Current window height in logical pixels.
 */
void handleInputEvent(const SDL_Event& event, int windowW, int windowH);

/**
 * @brief Composites a screen (0 = MAIN, 1 = SUB) into an RGBA8888 pixel buffer (256x192).
 * @param screenIndex 0 for MAIN (top), 1 for SUB (bottom).
 * @param outRgba Output buffer of kScreenWidth * kScreenHeight uint32_t pixels.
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
 * @brief Sets the resolved base data path so AudioSdl3 can locate SFX WAV files if present.
 * @param basePath Data directory path ending with '/'.
 */
void setAudioDataBasePath(const std::string& basePath);

/**
 * @brief Resumes the shared SDL3 audio playback device after a user gesture (required by WebAudio autoplay policy).
 */
void resumeAudioOnGesture();

/**
 * @brief Initializes 3D rendering context resources after SDL3 window/GL creation.
 */
void initRenderer3DContext();

/**
 * @brief Releases 3D rendering context resources prior to SDL3 teardown.
 */
void shutdownRenderer3DContext();

} // namespace aegis::hal::sdl3
