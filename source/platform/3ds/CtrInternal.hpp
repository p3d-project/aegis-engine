/**
 * @file    CtrInternal.hpp
 * @brief   Internal bridge declarations shared across the native Nintendo 3DS (libctru + citro3d) HAL backend.
 * @author  Taha Rashid (TheBossT910 / thebosst)
 */

#pragma once

#include <3ds.h>
#include <citro3d.h>
#ifdef keysDown
#undef keysDown
#endif
#ifdef keysHeld
#undef keysHeld
#endif
#ifdef keysUp
#undef keysUp
#endif
#include <cstdint>
#include <string>

namespace aegis::hal::ctr
{

inline constexpr int kScreenWidth = 256;
inline constexpr int kScreenHeight = 192;
inline constexpr int kTopWidth = 400;
inline constexpr int kTopHeight = 240;
inline constexpr int kBotWidth = 320;
inline constexpr int kBotHeight = 240;

struct PicaVertex
{
    float x, y, z;
    float u, v;
    float r, g, b;
};

/**
 * @brief Sets the resolved base data path so Audio3ds can locate SFX WAV files.
 */
void setAudioDataBasePath(const std::string& basePath);

/**
 * @brief Pumps NDSP streaming audio buffers once per frame.
 */
void pumpAudio3ds();

/**
 * @brief Initializes PICA200 shader program and shared GPU resources.
 */
bool initGpu3ds();

/**
 * @brief Releases PICA200 shader program and shared GPU resources.
 */
void shutdownGpu3ds();

/**
 * @brief Returns true if the 3D renderer is currently active for the top screen.
 */
bool is3DActive3ds();

/**
 * @brief Replays queued hardware 3D draw commands onto the currently bound C3D_RenderTarget (top screen).
 */
void render3DPass3ds(int viewportX, int viewportY, int viewportW, int viewportH);

/**
 * @brief Composites a 2D screen (0 = MAIN/top, 1 = SUB/bottom) into a 256x192 RGBA8888 pixel buffer.
 * @param screenIndex 0 for MAIN (top), 1 for SUB (bottom).
 * @param outRgba Output buffer of kScreenWidth * kScreenHeight uint32_t pixels (ABGR8888 / RGBA8888).
 * @param skipBg0 If true, leaves transparent background where 3D shows through on MAIN screen.
 * @param outBrightness Output brightness level [-16..16] for hardware overlay fade.
 */
void compositeScreen2D3ds(int screenIndex, uint32_t* outRgba, bool skipBg0, int8_t& outBrightness);

/**
 * @brief Draws a 2D RGBA8888 texture quad onto the currently bound C3D_RenderTarget.
 */
void drawScreenQuad3ds(C3D_Tex* tex, float x, float y, float w, float h, float screenW, float screenH, bool alphaBlend);

/**
 * @brief Draws a solid color fade quad (brightness fade) onto the currently bound C3D_RenderTarget.
 */
void drawFadeQuad3ds(
    float r, float g, float b, float a, float x, float y, float w, float h, float screenW, float screenH);

/**
 * @brief Returns shader uniform locations for the shared PICA200 vertex shader.
 */
int getProjUniformLoc();
int getModelViewUniformLoc();
int getTexInvSizeUniformLoc();

/**
 * @brief Binds the shared PICA200 vertex shader and PicaVertex attribute layout.
 */
void bindSharedShader3ds();

} // namespace aegis::hal::ctr
