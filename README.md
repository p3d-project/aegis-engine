# Aegis Engine

Aegis Engine is a lightweight, data-driven C++23 Entity-Component-System (ECS) game framework targeting the Nintendo DS platform via **BlocksDS**.

Built for highly constrained embedded environments (67 MHz ARM946E-S, 4 MB EWRAM, no FPU), Aegis pairs a sparse-set ECS with binary FlatBuffers schemas, fixed-capacity embedded containers, and Q20.12 fixed-point math to maximize cache locality and avoid software floating-point overhead.

The Aegis engine was named as such for two reasons:
- It is a play on the character *Aigis'* name
- It means *protection, backing, or sponsorship by a particularly powerful person, organization, or system* which plays into the idea that a game engine *backs* a game

> Want to help develop the engine? Join the [Discord!](https://discord.gg/CQnkc5gS6a) Any help, big or small, would be greatly appreciated!

![Stars](https://img.shields.io/github/stars/p3d-project/aegis-engine?style=flat-square&color=gold)
![Forks](https://img.shields.io/github/forks/p3d-project/aegis-engine?style=flat-square&color=blue)
![Last Commit](https://img.shields.io/github/last-commit/p3d-project/aegis-engine?style=flat-square&color=green)
![License](https://img.shields.io/github/license/p3d-project/aegis-engine?style=flat-square)

[![C++](https://img.shields.io/badge/C++-%2300599C.svg?logo=c%2B%2B&logoColor=white)](#)

[![Discord](https://img.shields.io/discord/1498850477545357482?label=Discord&logo=discord&style=flat-square&color=5865F2)](https://discord.gg/CQnkc5gS6a)

## Architecture

Aegis uses EnTT's entity-component registry, FlatBuffers scene data, and fixed-capacity ETL containers for the UI. The current executable is an early framework/demo: the systems report sample data to the console, and a complete game renderer and gameplay update are not implemented yet.

* **Entities and components:** The registry stores scene entities. The FlatBuffers schemas in `source/flatbuffers/` define `Position`, `Velocity`, and `Input`; generated mutable component views are attached to entities rather than copied into separate component objects. Component coordinates and velocities are stored as raw integers, with `ae::q20_12_t` available for Q20.12 fixed-point operations.
* **Scene loading:** CMake generates C++ headers from `.fbs` schemas and generates `scenes.bin` from the matching `scenes.json`. The file-based loader reads the binary into a retained `std::vector` buffer and points ECS components into that buffer. Debug builds verify the FlatBuffer before replacing the current scene. The overload accepting a mutable FlatBuffers root does not own its memory; that buffer must outlive the loaded scene.
* **Systems:** `inputSystem` polls DS keys and updates each scene `Input` component. `renderSystem` applies supported video, VRAM, and brightness settings, initializes the console, waits for VBlank, and clears the console; it does not yet draw scene entities. `exampleSystem` prints position and velocity data.
* **UI:** The UI code builds a widget tree in place, using ETL fixed-capacity containers and an `etl::variant` for widget data. Only `UIScreenId::MainMenu` is currently defined. The widgets print labels, panels, and buttons to the console.

### Main loop

`main()` initializes NitroFS and attempts to load `nitro:/scenes.bin`, then loads the main menu. Each iteration waits for VBlank, polls input, runs `renderSystem`, runs `exampleSystem`, and renders the UI. `renderSystem` also waits for VBlank, so the current loop contains two VBlank waits per iteration.

### Project layout

* `source/main.cpp` — Nintendo DS entry point and main loop.
* `source/scene.hpp` and `source/scene.cpp` — scene load and unload functions.
* `source/systems/` — input, console/render setup, and example systems.
* `source/ui/` — UI widget tree and main menu.
* `source/types/` — engine fixed-point and UI types.
* `source/flatbuffers/` — FlatBuffers schemas and scene JSON source.
* `source/tests/` — host-side unit tests.

---

## Quick Start

### Build the Nintendo DS ROM

```bash
cmake --preset debug
cmake --build --preset debug --parallel
```

The ROM is written to `out/build/debug/aegis_engine.nds`. To build an optimized ROM, replace `debug` with `release`.

### Build and run host tests

Host tests do not require the BlocksDS toolchain:

```bash
cmake --preset host-test
cmake --build --preset host-test --parallel
ctest --preset host-test
```

The host test target covers the EnTT/ETL/FlatBuffers integrations, fixed-point basics, and scene loading. It does not build or emulate the Nintendo DS.

---

![Alt](https://repobeats.axiom.co/api/embed/688e10f06f887746a68124a2d64b2da43f99ff19.svg "Repobeats analytics image")

---

## Legal
### License
The codebase is licensed under the Creative Commons **Attribution-NonCommercial-ShareAlike 4.0 International License (CC BY-NC-SA 4.0).**

For the codebase, the license means:

- **Attribution (BY)**: You must give appropriate credit, provide a link to the license, and indicate if changes were made. You may do so in any reasonable manner, but not in any way that suggests the licensor endorses you or your use.
- **NonCommercial (NC)**: You may not utilize this codebase for commercial purposes.
- **ShareAlike (SA)**: If you remix, transform, or build upon the engine code, you must distribute your contributions under the same license as the original.

### Libraries
**[EnTT](https://github.com/skypjack/entt)**
- Copyright © 2017–2026, Michele Caini
- Licensed under the MIT License

**[ETL](https://github.com/etlcpp/etl)**
- Copyright © 2014–2026, Embedded Template Library
- Licensed under the MIT License

**[FlatBuffers](https://github.com/google/flatbuffers)**
- Copyright © Google Inc.
- Licensed under the Apache License 2.0

**[fpm](https://github.com/MikeLankamp/fpm)**
- Copyright © 2019, Mike Lankamp
- Licensed under the MIT License

**[GoogleTest](https://github.com/google/googletest)**
- Copyright © 2008, Google Inc.
- Licensed under the BSD 3-Clause License

**[BlocksDS](https://blocksds.skylyrac.net/)**
- Licensed under the zlib / MPL-2.0 / MIT licenses (see BlocksDS SDK for per-component terms)

If you want to use the codebase in a commercial application, contact thep3dproject@gmail.com for solutions.
