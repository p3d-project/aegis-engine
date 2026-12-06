# Aegis Engine

Aegis Engine is a lightweight, data-driven C++23 Entity-Component-System (ECS) game framework targeting the **Nintendo DS** (via **BlocksDS**), **Nintendo 3DS** (via native **libctru + citro3d**), and **Desktop / Web / Mobile** (Windows, Linux, macOS, Web/Emscripten, Android, and iOS via **SDL3**) through a zero-overhead compile-time Hardware Abstraction Layer (HAL).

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

Aegis pairs **EnTT**'s sparse-set ECS with **FlatBuffers** data-driven scenes/UI, fixed-capacity **ETL** containers, Q20.12 fixed-point math (**fpm**), and a compile-time **Hardware Abstraction Layer (`aegis::hal`)** that keeps all engine subsystems 100% platform-independent.

* **Compile-Time HAL (`AE_PLATFORM`):** Selected at CMake configure time with zero virtual dispatch overhead on DS:
  * `NDS` — Direct BlocksDS (`libnds`, `maxmod9`, `libfat`) implementation for Nintendo DS hardware.
  * `3DS` — Native Nintendo 3DS (`libctru`, `citro3d` PICA200 hardware GPU, `ndsp` hardware DSP audio, `hid` input) implementation.
  * `NULL` — Headless backend for fast host-side GoogleTest unit tests.
  * `SDL3` — Cross-platform backend (Windows, Linux, macOS, Web/Emscripten, Android, iOS) featuring a dual-screen software NDS 2D compositor (4bpp/8bpp/bitmap BGs, 128 OAM sprites, affine transforms, alpha blend, brightness), SDL3 `SDL_AudioStream` PCM streaming + SFX mixer, keyboard/mouse/touch/gamepad input, and an OpenGL 3.3 Core / GLES 3.0 / WebGL 2.0 3D renderer powered by a pre-baked NDS GX display-list decoder.
* **Data-Driven Scenes & UI:** CMake compiles `.fbs` schemas into C++ headers and `.json` definitions into `.bin` FlatBuffers binaries loaded into ECS context/components. UI screens are built in-place using ETL fixed-capacity containers and `etl::variant`.

### Project layout

* `source/hal/` — Platform-independent HAL headers (`System.hpp`, `Input.hpp`, `Audio.hpp`, `Display2D.hpp`, `Renderer3D.hpp`).
* `source/platform/nds/` — Nintendo DS (BlocksDS) HAL backend.
* `source/platform/3ds/` — Nintendo 3DS (`libctru` + `citro3d` PICA200 GPU) HAL backend.
* `source/platform/null/` — Headless host-test HAL backend.
* `source/platform/sdl3/` — Multi-platform SDL3 HAL backend (Desktop OpenGL 3.3, WebGL 2.0, Android/iOS GLES 3.0 + GX display-list decoder).
* `source/systems/`, `source/components/`, `source/controllers/`, `source/environment/`, `source/ui/` — Portable ECS runtime, 2D/3D rendering, audio/video streaming, camera, movement, text, and UI widgets.
* `source/flatbuffers/` — FlatBuffers schemas and scene JSON source.
* `source/tests/` — Host-side unit tests.

---

## Build Options & Presets

| Preset | `AE_PLATFORM` | Target | Notes |
| --- | --- | --- | --- |
| `default` / `debug` | `NDS` | Nintendo DS (Debug) | Requires BlocksDS toolchain (`out/build/debug/aegis_engine.nds`) |
| `release` | `NDS` | Nintendo DS (Release) | Optimized NDS ROM (`out/build/release/aegis_engine.nds`) |
| `host-test` | `NULL` | Host Unit Tests | No BlocksDS required; runs GoogleTest suite |
| `pc-debug` | `SDL3` | Native PC (Debug) | Windows, Linux, or macOS (x86_64 / ARM64); auto-fetches SDL3 if not installed |
| `pc-release` | `SDL3` | Native PC (Release) | Optimized native PC static library (`aegis::engine`) |

### Build the Nintendo DS ROM

```bash
cmake --preset debug
cmake --build --preset debug --parallel
```

The ROM is written to `out/build/debug/aegis_engine.nds`. Replace `debug` with `release` for an optimized ROM.

### Build and run host tests

Host tests do not require the BlocksDS toolchain:

```bash
cmake --preset host-test
cmake --build --preset host-test --parallel
ctest --preset host-test
```

### Build the SDL3 library

Works natively on **Windows (MSVC/MinGW)**, **Linux**, **macOS** (`x86_64` or `arm64`), **Web (Emscripten)**, **Nintendo 3DS (`devkitARM`)**, **Android (NDK)**, and **iOS (Xcode)**, as well as inside the `aegis-engine` Dev Container (`pc-debug` / `pc-release`). If SDL3 is not installed via your system package manager, CMake automatically fetches and builds `SDL3` statically via `FetchContent`:

```bash
cmake --preset pc-debug
cmake --build --preset pc-debug --parallel
```

You can also override the backend manually on any CMake configure invocation with `-DAE_PLATFORM=NDS|NULL|SDL3`.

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

**[SDL3](https://libsdl.org/)**
- Copyright © 1997–2026, Sam Lantinga and contributors
- Licensed under the zlib License

If you want to use the codebase in a commercial application, contact thep3dproject@gmail.com for solutions.
