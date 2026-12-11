/**
 * @file    main.cpp
 * @brief   Aegis Engine standalone entry point.
 * @author  Taha Rashid (TheBossT910 / thebosst)
 */

#include "Engine.hpp"
#include "Scene.hpp"
#include "hal/System.hpp"
#include <etl/string_view.h>

constexpr etl::string_view scenesPath = "scenes.bin";

/**
 * @brief Entry point for the standalone Aegis Engine demo.
 * @param argc Command-line argument count.
 * @param argv Command-line argument vector.
 * @return Exit status code.
 */
int main(int argc, char* argv[])
{
    aegis::Engine engine(argc, argv, {.initAudio = false, .initCamera = false});
    if (!engine.isReady())
    {
        aegis::hal::fatalError("Failed to initialize platform");
        return 1;
    }

    requestSceneTransition(engine.registry(), scenesPath);
    engine.run();
    return 0;
}
