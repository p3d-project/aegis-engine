/**
 * @file    Renderer3D.hpp
 * @brief   Platform-independent 3D renderer, texture, matrix stack, and GX display-list HAL.
 * @author  Taha Rashid (TheBossT910 / thebosst)
 */

#pragma once

#include "core/Geometry.hpp"
#include "types/NdsTypes.hpp"
#include "types/RenderTypes.hpp"
#include "types/Types.hpp"
#include <cstdint>

namespace aegis::hal
{

/**
 * @brief Opaque handle to an uploaded 3D texture (-1 = invalid).
 */
using TextureHandle = int;

/**
 * @brief Opaque handle to a registered GX display list (0 = invalid).
 */
using DisplayListHandle = uintptr_t;

/**
 * @brief Initializes the 3D pipeline, viewport, projection, clear color, and optional fog.
 * @param config 3D view configuration parameters.
 */
void init3D(const View3DConfig& config);

/**
 * @brief Shuts down 3D state and resets uploaded textures on scene teardown.
 */
void shutdown3D();

/**
 * @brief Uploads a 16-bit RGBA/RGB555 texture bitmap for 3D rendering.
 * @param width Texture width in pixels (power of two: 8..1024).
 * @param height Texture height in pixels (power of two: 8..1024).
 * @param bitmap Pointer to raw 16-bit texel data.
 * @param isRGBA If true, bit 15 encodes 1-bit alpha (GL_RGBA); if false, all texels are opaque (GL_RGB).
 * @param wrapRepeat If true, enables S/T texture wrapping.
 * @return Valid TextureHandle (>= 0), or -1 on failure.
 */
TextureHandle createTexture3D(
    uint16_t width, uint16_t height, const void* bitmap, bool isRGBA = true, bool wrapRepeat = true);

/**
 * @brief Binds a 3D texture handle for subsequent geometry (pass -1 to unbind).
 * @param tex Texture handle returned by createTexture3D().
 */
void bindTexture3D(TextureHandle tex);

/**
 * @brief Destroys an uploaded 3D texture handle.
 * @param tex Texture handle to release.
 */
void destroyTexture3D(TextureHandle tex);

/**
 * @brief Registers a pre-baked NDS GX display-list command stream for rendering.
 * @note On NDS this returns the raw pointer directly with zero overhead; on PC/OpenGL it decodes once into a VBO.
 * @param gxCommands Pointer to uint32_t GX command stream (first word = word count, matching glCallList format).
 * @return DisplayListHandle for drawDisplayList().
 */
DisplayListHandle registerDisplayList(const uint32_t* gxCommands);

/**
 * @brief Submits a registered GX display list using the current modelview matrix and bound texture.
 * @param dl Handle returned by registerDisplayList().
 */
void drawDisplayList(DisplayListHandle dl);

/**
 * @brief Releases backend resources associated with a registered display list.
 * @param dl Handle returned by registerDisplayList().
 */
void releaseDisplayList(DisplayListHandle dl);

/**
 * @brief Sets the modelview camera transform (equivalent to gluLookAtf32).
 * @param eye Camera world position.
 * @param target Look-at world position.
 * @param up World up vector.
 */
void setCamera3D(const Vec3<ae::q20_12_t>& eye, const Vec3<ae::q20_12_t>& target, const Vec3<ae::q20_12_t>& up);

/**
 * @brief Pushes the current modelview matrix onto the matrix stack.
 */
void pushMatrix3D();

/**
 * @brief Pops the top modelview matrix off the matrix stack.
 */
void popMatrix3D();

/**
 * @brief Translates the current modelview matrix by fixed-point Q20.12 coordinates.
 * @param x X translation.
 * @param y Y translation.
 * @param z Z translation.
 */
void translate3D(ae::q20_12_t x, ae::q20_12_t y, ae::q20_12_t z);

/**
 * @brief Translates the current modelview matrix by raw 20.12 fixed-point integers.
 * @param rawX Raw Q20.12 X value.
 * @param rawY Raw Q20.12 Y value.
 * @param rawZ Raw Q20.12 Z value.
 */
void translateRaw3D(int32_t rawX, int32_t rawY, int32_t rawZ);

/**
 * @brief Rotates the current modelview matrix around the X axis (NDS 15-bit angle).
 * @param angle15 Angle in NDS 15-bit units (0..32767 = 0..360 deg).
 */
void rotateX3D(int16_t angle15);

/**
 * @brief Rotates the current modelview matrix around the Y axis (NDS 15-bit angle).
 * @param angle15 Angle in NDS 15-bit units (0..32767 = 0..360 deg).
 */
void rotateY3D(int16_t angle15);

/**
 * @brief Rotates the current modelview matrix around the Z axis (NDS 15-bit angle).
 * @param angle15 Angle in NDS 15-bit units (0..32767 = 0..360 deg).
 */
void rotateZ3D(int16_t angle15);

/**
 * @brief Multiplies the current modelview matrix by a column-major 3x3 Q20.12 rotation matrix.
 * @param m Nine Q20.12 elements in column-major order (matching libnds m3x3).
 */
void multMatrix3x3_3D(const int32_t m[9]);

/**
 * @brief Uniformly scales the current modelview matrix by fixed-point Q20.12 factor.
 * @param factor Uniform scale factor.
 */
void scale3D(ae::q20_12_t factor);

/**
 * @brief Converts integer degrees to NDS 15-bit angle units.
 * @param degrees Angle in integer degrees.
 * @return NDS 15-bit angle value.
 */
constexpr inline int16_t degreesToAngle15(int degrees)
{
    return static_cast<int16_t>((static_cast<int64_t>(degrees) * 32768) / 360);
}

/**
 * @brief Draws a Y-axis cylindrical billboard quad facing the camera.
 * @param x World X position (Q4.12).
 * @param y World Y position (Q4.12).
 * @param z World Z position (Q4.12).
 * @param halfW Half-width in world units (Q4.12).
 * @param halfH Half-height in world units (Q4.12).
 * @param u0 Left UV coordinate (Q12.4 texels).
 * @param v0 Top UV coordinate (Q12.4 texels).
 * @param u1 Right UV coordinate (Q12.4 texels).
 * @param v1 Bottom UV coordinate (Q12.4 texels).
 * @param tex Texture handle to bind.
 * @param faceCamera If true, rotates the quad around Y to face (eyeX, eyeZ); if false, aligns with world +X.
 * @param eyeX Camera world X (Q20.12).
 * @param eyeZ Camera world Z (Q20.12).
 */
void drawBillboard3D(ae::q4_12_t x,
                     ae::q4_12_t y,
                     ae::q4_12_t z,
                     ae::q4_12_t halfW,
                     ae::q4_12_t halfH,
                     ae::q12_4_t u0,
                     ae::q12_4_t v0,
                     ae::q12_4_t u1,
                     ae::q12_4_t v1,
                     TextureHandle tex,
                     bool faceCamera,
                     ae::q20_12_t eyeX,
                     ae::q20_12_t eyeZ);

/**
 * @brief Flushes the 3D scene for the current frame (equivalent to glFlush(0)).
 */
void flush3D();

} // namespace aegis::hal
