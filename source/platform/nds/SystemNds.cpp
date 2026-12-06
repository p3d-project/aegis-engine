/**
 * @file    SystemNds.cpp
 * @brief   Nintendo DS (BlocksDS) implementation of aegis::hal::System.
 * @author  Taha Rashid (TheBossT910 / thebosst)
 */

#include "hal/System.hpp"

#include <cstdio>
#include <cstdlib>
#include <fat.h>
#include <nds.h>

namespace aegis::hal
{
namespace
{
volatile int32_t gFrameCount = 0;

void vblankHandler()
{
    gFrameCount = gFrameCount + 1;
}
} // namespace

bool initSystem(int argc, char* argv[], std::string& outDataBasePath)
{
    irqSet(IRQ_VBLANK, vblankHandler);
    irqEnable(IRQ_VBLANK);
    consoleDebugInit(DebugDevice_NOCASH);

    if (!fatInitDefault())
    {
        return false;
    }

    outDataBasePath = "fat:/data/";
    if (argc > 0 && argv[0] != nullptr)
    {
        const std::string execPath(argv[0]);
        const std::size_t lastSlash = execPath.find_last_of('/');
        if (lastSlash != std::string::npos)
        {
            outDataBasePath = execPath.substr(0, lastSlash + 1) + "data/";
        }
    }

    TIMER0_CR = TIMER_ENABLE | TIMER_DIV_1;
    std::srand(TIMER0_DATA);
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
    swiWaitForVBlank();
}

void endFrame()
{
    bgUpdate();
    oamUpdate(&oamMain);
    oamUpdate(&oamSub);
}

volatile int32_t* frameCounter()
{
    return &gFrameCount;
}

void fatalError(const char* message)
{
    consoleDemoInit();
    std::fprintf(stderr, "%s\n", message ? message : "Fatal error");
    while (true)
    {
        swiWaitForVBlank();
    }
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

void flushDataCache(const void* addr, uint32_t size)
{
    if (addr != nullptr && size > 0)
    {
        DC_FlushRange(addr, size);
    }
}

} // namespace aegis::hal
