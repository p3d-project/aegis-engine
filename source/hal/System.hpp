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
 * @brief Runs the platform main loop, invoking frameCallback once per 60 Hz frame until exit.
 * @note Uses emscripten_set_main_loop_arg on Web and a direct frame-paced loop elsewhere.
 * @param frameCallback Per-frame game tick function.
 * @param userData Opaque context pointer forwarded to frameCallback.
 */
void runMainLoop(void (*frameCallback)(void*), void* userData);

/**
 * @brief Flushes CPU data cache for a memory range prior to DMA (no-op on PC/Null).
 * @param addr Base address of the memory range.
 * @param size Size of the memory range in bytes.
 */
void flushDataCache(const void* addr, uint32_t size);

/**
 * @brief Decompresses a Nintendo LZ77 (0x10 header) payload into a pre-allocated destination buffer.
 * @note Uses hardware BIOS swiDecompressLZSSWram on NDS and a portable decoder on PC/Web/Null.
 * @param src Pointer to compressed data starting with the 4-byte 0x10 header.
 * @param srcSize Size of compressed buffer in bytes.
 * @param dst Destination buffer of at least @p dstSize bytes.
 * @param dstSize Expected uncompressed byte length (matching the 24-bit length in the 0x10 header).
 * @return True if decompression succeeded; false if the header or stream is malformed.
 */
bool decompressLzss(const void* src, uint32_t srcSize, void* dst, uint32_t dstSize);

} // namespace aegis::hal
