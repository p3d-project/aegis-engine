/**
 * @file    Environment.hpp
 * @brief   Declares the 3D environment geometry and billboard renderer.
 * @author  Taha Rashid (TheBossT910 / thebosst)
 */

#pragma once
#include <array>
#include <cstdint>
#include <string>

#include "environmentTypes_generated.h"
#include "hal/Renderer3D.hpp"
#include "types/EnvironmentTypes.hpp"
#include "utils/MathUtils.hpp"
#include "utils/RenderUtils.hpp"

// Maximum number of texture slots supported by a single Environment instance.
// Bump this if an environment requires more texture slots.
constexpr int MAX_ENVIRONMENT_TEXTURES = 32;

// One generic runtime representation of a room's 3D geometry
class Environment
{
  public:
    /**
     * @brief Constructs an empty Environment with all texture and display-list
     *        slots cleared and no configuration attached.
     */
    Environment();

    /**
     * @brief Releases any owned display lists and GPU textures.
     */
    ~Environment()
    {
        cleanup();
    }

    Environment(const Environment&) = delete;
    Environment& operator=(const Environment&) = delete;

    /**
     * @brief Loads environment geometry (display lists) and textures from a
     *        FlatBuffers Types::EnvironmentConfig entry.
     *
     * Always begins with a hard reset (cleanup()) of any previously loaded
     * state, so this is safe to call repeatedly across room transitions
     * without leaking display lists or texture slots. On any failure the
     * partially loaded state is cleaned up again before returning.
     *
     * @param config  Pointer to the FlatBuffers environment configuration.
     * @param bitmaps Array of raw bitmap pointers, one per texture slot, to be
     *                uploaded to VRAM. Null entries are skipped.
     * @return true if the binary file was opened, validated, and fully loaded.
     */
    bool load(const Types::EnvironmentConfig* config,
              std::array<const unsigned int*, MAX_ENVIRONMENT_TEXTURES> bitmaps);

    /**
     * @brief Renders every loaded texture/display-list pair for the currently
     *        loaded environment.
     *
     * Does nothing if no environment is currently loaded (fbConfig is null).
     * Skips any texture slot that has no bound texture ID, and skips the draw
     * call itself if that slot has no display list.
     */
    void draw() const;

    /**
     * @brief Renders every billboard quad defined for the currently loaded
     *        environment.
     *
     * Does nothing if no environment is loaded or it has no billboards. Any
     * billboard referencing an out-of-range or unbound texture slot is skipped.
     *
     * @param faceCamera If true, each billboard's right vector is recomputed
     *                    every call so it always faces the given camera
     *                    position (classic screen-facing billboarding). If
     *                    false, billboards use a fixed world-axis-aligned
     *                    orientation.
     * @param camX World-space X coordinate of the camera, used only when
     *             @p faceCamera is true.
     * @param camY World-space Y coordinate of the camera (unused; billboards
     *             only rotate about the Y axis).
     * @param camZ World-space Z coordinate of the camera, used only when
     *             @p faceCamera is true.
     */
    void drawBillboards(bool faceCamera, ae::q20_12_t camX, ae::q20_12_t camY, ae::q20_12_t camZ) const;

    /**
     * @brief Frees all display lists and deletes all textures owned by
     *        this Environment, and clears the current configuration pointer.
     *
     * Safe to call at any time, including when no environment is loaded.
     *
     * @note Always sweeps the full fixed-size arrays rather than looping to
     *       the current config's texture count, preventing stale pointers or
     *       leaked VRAM slots after a partial load or smaller environment load.
     */
    void cleanup();

  private:
    bool loadEnvBinary(const std::string& fullBinaryPath, int maxTextureCount);

    const Types::EnvironmentConfig* fbConfig;

    uint32_t* displayLists[MAX_ENVIRONMENT_TEXTURES];
    aegis::hal::DisplayListHandle dlHandles[MAX_ENVIRONMENT_TEXTURES];
    uint32_t dlSizes[MAX_ENVIRONMENT_TEXTURES];
    int textureIDs[MAX_ENVIRONMENT_TEXTURES];
};
