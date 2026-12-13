/**
 * @file    Thread.hpp
 * @brief   Platform-independent lightweight background task HAL (BlocksDS cothread on NDS, std::thread on PC).
 * @author  Taha Rashid (TheBossT910 / thebosst)
 */

#pragma once

#include <cstdint>

namespace aegis::hal
{

/**
 * @brief Opaque handle to a background task (0 = invalid).
 */
using TaskHandle = uintptr_t;

/**
 * @brief Entrypoint signature for a background worker task.
 * @param arg User data pointer passed to spawnTask().
 * @return Integer exit code returned by joinTask().
 */
using TaskEntrypoint = int (*)(void* arg);

/**
 * @brief Spawns a lightweight background worker task for non-blocking I/O or CPU work.
 * @note On Nintendo DS (BlocksDS 2.0.2 cothread), background tasks MUST NOT touch VRAM, OAM,
 *       palette registers, or 3D GL state — restrict them to filesystem reads into main RAM.
 * @param fn Entrypoint function to run.
 * @param arg User data pointer forwarded to @p fn.
 * @param stackBytes Stack size in bytes (used by NDS cothread; defaults to 8 KB).
 * @return Valid TaskHandle, or 0 on failure.
 */
TaskHandle spawnTask(TaskEntrypoint fn, void* arg, uint32_t stackBytes = 8192);

/**
 * @brief Returns true if the task has completed (or if @p handle is invalid).
 * @param handle Task handle returned by spawnTask().
 */
bool isTaskDone(TaskHandle handle);

/**
 * @brief Cooperatively yields execution to allow other tasks (e.g. NDS cothreads) to make progress.
 */
void yieldThread();

/**
 * @brief Waits for @p handle to complete, releases its resources, and returns its exit code.
 * @param handle Task handle returned by spawnTask().
 * @return Exit code returned by the task entrypoint (0 if handle is invalid).
 */
int joinTask(TaskHandle handle);

} // namespace aegis::hal
