/**
 * @file    ThreadNds.cpp
 * @brief   Nintendo DS (BlocksDS 2.0.2 cothread) implementation of aegis::hal::Thread.
 * @author  Taha Rashid (TheBossT910 / thebosst)
 */

#include "hal/Thread.hpp"

#include <nds.h>

namespace aegis::hal
{
namespace
{
struct NdsTask
{
    cothread_t thread = -1;
};
} // namespace

TaskHandle spawnTask(TaskEntrypoint fn, void* arg, uint32_t stackBytes)
{
    if (fn == nullptr)
    {
        return 0;
    }

    auto* task = new NdsTask();
    task->thread = cothread_create(fn, arg, stackBytes, 0);
    if (task->thread < 0)
    {
        delete task;
        return 0;
    }
    return reinterpret_cast<TaskHandle>(task);
}

bool isTaskDone(TaskHandle handle)
{
    if (handle == 0)
    {
        return true;
    }
    const auto* task = reinterpret_cast<const NdsTask*>(handle);
    return task->thread < 0 || cothread_has_joined(task->thread);
}

void yieldThread()
{
    cothread_yield();
}

int joinTask(TaskHandle handle)
{
    if (handle == 0)
    {
        return 0;
    }
    auto* task = reinterpret_cast<NdsTask*>(handle);
    int exitCode = 0;
    if (task->thread >= 0)
    {
        while (!cothread_has_joined(task->thread))
        {
            cothread_yield();
        }
        exitCode = cothread_get_exit_code(task->thread);
    }
    delete task;
    return exitCode;
}

} // namespace aegis::hal
