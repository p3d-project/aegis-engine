/**
 * @file    System.hpp
 * @brief   Platform-independent system lifecycle, VBlank pacing, and filesystem root HAL.
 * @author  Taha Rashid (TheBossT910 / thebosst)
 */

#pragma once

#include <cstdint>
#include <string>

namespace aegis::hal
{

/**
 * @brief Initializes the underlying platform (display, filesystem, VBlank timer, RNG seed).
 * @param argc Command-line argument count from main().
 * @param argv Command-line argument vector from main().
 * @param outDataBasePath Receives the resolved base data directory path (ending with '/').
 * @return True if initialization succeeded; false if a fatal startup error occurred.
 */
bool initSystem(int argc, char* argv[], std::string& outDataBasePath);

/**
 * @brief Shuts down the platform and releases window/hardware resources.
 */
void shutdownSystem();

/**
 * @brief Returns true when the platform requests application exit (always false on NDS).
 * @return True if the main loop should terminate.
 */
bool shouldQuit();

/**
 * @brief Waits for the start of the next 60 Hz frame and polls platform events.
 */
void beginFrame();

/**
 * @brief Commits 2D/OAM state and presents the completed frame to the display.
 */
void endFrame();

/**
 * @brief Returns a pointer to the monotonic 60 Hz frame counter (used by Timer and Logger).
 * @return Pointer to the platform frame counter.
 */
volatile int32_t* frameCounter();

/**
 * @brief Displays a fatal error message and halts or exits cleanly.
 * @param message Human-readable error description.
 */
void fatalError(const char* message);

/**
 * @brief Flushes CPU data cache for a memory range prior to DMA (no-op on PC/Null).
 * @param addr Base address of the memory range.
 * @param size Size of the memory range in bytes.
 */
void flushDataCache(const void* addr, uint32_t size);

} // namespace aegis::hal
