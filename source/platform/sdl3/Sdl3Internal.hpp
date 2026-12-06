/**
 * @file    Sdl3Internal.hpp
 * @brief   Internal bridge declarations shared across the SDL3 multi-platform HAL implementation.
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

#include <SDL3/SDL.h>
#include <cstdint>
#include <cstdio>
#include <string>

#include "platform/sdl3/GlLoaderSdl3.hpp"

namespace aegis::hal::sdl3
{

inline constexpr int kScreenWidth = 256;
inline constexpr int kScreenHeight = 192;

/**
 * @brief Computes a centered 2:3 (256x384) letterboxed/pillarboxed viewport within an area.
 * @param areaW Available area width in pixels.
 * @param areaH Available area height in pixels.
 * @param outX Output viewport X origin.
 * @param outY Output viewport Y origin.
 * @param outW Output viewport width.
 * @param outH Output viewport height.
 */
inline void computeLetterboxViewport(int areaW, int areaH, int& outX, int& outY, int& outW, int& outH)
{
    outW = areaW;
    outH = (areaW * 3) / 2;
    if (outH > areaH)
    {
        outH = areaH;
        outW = (areaH * 2) / 3;
    }
    outX = (areaW - outW) / 2;
    outY = (areaH - outH) / 2;
}

/**
 * @brief Compiles a single OpenGL shader stage and logs any compilation error to stderr.
 * @param type GL_VERTEX_SHADER or GL_FRAGMENT_SHADER.
 * @param src Null-terminated GLSL source string.
 * @param tag Log prefix identifying the caller.
 * @return Compiled GL shader handle (0 on compile failure).
 */
inline GLuint compileGlShader(GLenum type, const char* src, const char* tag)
{
    GLuint shader = glCreateShader(type);
    glShaderSource(shader, 1, &src, nullptr);
    glCompileShader(shader);
    GLint ok = 0;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
    if (!ok)
    {
        char logBuf[512];
        glGetShaderInfoLog(shader, sizeof(logBuf), nullptr, logBuf);
        std::fprintf(stderr, "[%s] Shader compile error: %s\n", tag != nullptr ? tag : "Sdl3", logBuf);
        glDeleteShader(shader);
        return 0;
    }
    return shader;
}

/**
 * @brief Compiles and links a vertex + fragment shader program, checking GL_LINK_STATUS.
 * @param vertSrc Null-terminated vertex shader GLSL source.
 * @param fragSrc Null-terminated fragment shader GLSL source.
 * @param tag Log prefix identifying the caller.
 * @return Linked GL program handle (0 on compile or link failure).
 */
inline GLuint linkGlProgram(const char* vertSrc, const char* fragSrc, const char* tag)
{
    GLuint vs = compileGlShader(GL_VERTEX_SHADER, vertSrc, tag);
    GLuint fs = compileGlShader(GL_FRAGMENT_SHADER, fragSrc, tag);
    if (vs == 0 || fs == 0)
    {
        if (vs != 0)
        {
            glDeleteShader(vs);
        }
        if (fs != 0)
        {
            glDeleteShader(fs);
        }
        return 0;
    }

    GLuint prog = glCreateProgram();
    glAttachShader(prog, vs);
    glAttachShader(prog, fs);
    glLinkProgram(prog);
    glDeleteShader(vs);
    glDeleteShader(fs);

    GLint linked = 0;
    glGetProgramiv(prog, GL_LINK_STATUS, &linked);
    if (!linked)
    {
        char logBuf[512];
        glGetProgramInfoLog(prog, sizeof(logBuf), nullptr, logBuf);
        std::fprintf(stderr, "[%s] Shader link error: %s\n", tag != nullptr ? tag : "Sdl3", logBuf);
        glDeleteProgram(prog);
        return 0;
    }
    return prog;
}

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
