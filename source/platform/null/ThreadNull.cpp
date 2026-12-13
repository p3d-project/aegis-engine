/**
 * @file    ThreadNull.cpp
 * @brief   Headless host-test (synchronous inline) implementation of aegis::hal::Thread.
 * @author  Taha Rashid (TheBossT910 / thebosst)
 */

#include "hal/Thread.hpp"

namespace aegis::hal
{
namespace
{
struct NullTask
{
    int exitCode = 0;
};
} // namespace

TaskHandle spawnTask(TaskEntrypoint fn, void* arg, uint32_t)
{
    if (fn == nullptr)
    {
        return 0;
    }
    auto* task = new NullTask();
    task->exitCode = fn(arg);
    return reinterpret_cast<TaskHandle>(task);
}

bool isTaskDone(TaskHandle)
{
    return true;
}

void yieldThread()
{
}

int joinTask(TaskHandle handle)
{
    if (handle == 0)
    {
        return 0;
    }
    auto* task = reinterpret_cast<NullTask*>(handle);
    const int exitCode = task->exitCode;
    delete task;
    return exitCode;
}

} // namespace aegis::hal
