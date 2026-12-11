/**
 * @file    main.cpp
 * @brief   Aegis Engine Nintendo DS standalone entry point.
 * @author  Taha Rashid (TheBossT910 / thebosst)
 */

#include "Engine.hpp"
#include "Scene.hpp"
#include <etl/string_view.h>

constexpr etl::string_view scenesPath = "scenes.bin";

/**
 * @brief Entry point for the standalone Aegis Engine demo ROM.
 * @param argc Command-line argument count.
 * @param argv Command-line argument vector.
 * @return Exit status code.
 */
int main(int argc, char* argv[])
{
    aegis::Engine engine(argc, argv, {.initAudio = false, .initCamera = false, .useNitroFs = true});
    if (!engine.isReady())
    {
        return 1;
    }

    requestSceneTransition(engine.registry(), scenesPath);
    engine.run();
    return 0;
}
