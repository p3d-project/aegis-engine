/**
 * @file    ThreadSdl3.cpp
 * @brief   Multi-platform SDL3/PC (std::thread) & Web (inline fallback) implementation of aegis::hal::Thread.
 * @author  Taha Rashid (TheBossT910 / thebosst)
 */

#include "hal/Thread.hpp"

#ifndef __EMSCRIPTEN__
#include <atomic>
#include <thread>
#endif

namespace aegis::hal
{
namespace
{
#ifdef __EMSCRIPTEN__
struct Sdl3Task
{
    int exitCode = 0;
};
#else
struct Sdl3Task
{
    std::thread worker;
    std::atomic<bool> done{false};
    int exitCode = 0;
};
#endif
} // namespace

TaskHandle spawnTask(TaskEntrypoint fn, void* arg, uint32_t)
{
    if (fn == nullptr)
    {
        return 0;
    }
    auto* task = new Sdl3Task();
#ifdef __EMSCRIPTEN__
    task->exitCode = fn(arg);
#else
    task->worker = std::thread(
        [task, fn, arg]()
        {
            task->exitCode = fn(arg);
            task->done.store(true, std::memory_order_release);
        });
#endif
    return reinterpret_cast<TaskHandle>(task);
}

bool isTaskDone(TaskHandle handle)
{
    if (handle == 0)
    {
        return true;
    }
#ifdef __EMSCRIPTEN__
    return true;
#else
    const auto* task = reinterpret_cast<const Sdl3Task*>(handle);
    return task->done.load(std::memory_order_acquire);
#endif
}

void yieldThread()
{
#ifndef __EMSCRIPTEN__
    std::this_thread::yield();
#endif
}

int joinTask(TaskHandle handle)
{
    if (handle == 0)
    {
        return 0;
    }
    auto* task = reinterpret_cast<Sdl3Task*>(handle);
#ifndef __EMSCRIPTEN__
    if (task->worker.joinable())
    {
        task->worker.join();
    }
#endif
    const int exitCode = task->exitCode;
    delete task;
    return exitCode;
}

} // namespace aegis::hal
