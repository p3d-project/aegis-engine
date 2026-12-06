/**
 * @file    SystemNull.cpp
 * @brief   Headless host-test implementation of aegis::hal::System.
 * @author  Taha Rashid (TheBossT910 / thebosst)
 */

#include "hal/System.hpp"

#include <cstdio>

namespace aegis::hal
{
namespace
{
volatile int32_t gFrameCount = 0;
} // namespace

bool initSystem(int, char**, std::string& outDataBasePath)
{
    outDataBasePath = "data/";
    return true;
}

void shutdownSystem()
{
}

bool shouldQuit()
{
    return false;
}

void beginFrame()
{
    gFrameCount = gFrameCount + 1;
}

void endFrame()
{
}

volatile int32_t* frameCounter()
{
    return &gFrameCount;
}

void fatalError(const char* message)
{
    std::fprintf(stderr, "FATAL: %s\n", message ? message : "unknown");
}

void runMainLoop(void (*frameCallback)(void*), void* userData)
{
    while (!shouldQuit())
    {
        beginFrame();
        if (frameCallback != nullptr)
        {
            frameCallback(userData);
        }
        endFrame();
    }
}

void flushDataCache(const void*, uint32_t)
{
}

} // namespace aegis::hal
