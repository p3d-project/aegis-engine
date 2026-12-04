# Aegis Engine 2 Migration Manifest

> **Game repo:** `persona-3-dual` (`features/aegis-engine-2-migration`)  
> **Engine repo:** `aegis-engine` (`features/aegis-engine-code-port`)  
> **Last updated:** Phase 1 (awaiting plan sign-off)

---

## Baseline Build & Test Status (Phase 0)

### DevContainer Environments
- **`aegis-engine`:** container `b80c5db68f9c` (`optimistic_nash`), user `igor`, `/work`
- **`persona-3-dual`:** container `4e62db054617` (`reverent_yalow`), user `aigis`, `/work`
- **Toolchain:** BlocksDS `v1.23.0` (`arm-none-eabi-g++`, C++23, `-fno-exceptions -fno-rtti`), Ninja, CMake, `flatc`.

### Baseline Results
| Repo | Target / Preset | Command | Status | Warnings | Notes |
| :--- | :--- | :--- | :---: | :---: | :--- |
| `aegis-engine` | Host tests (`host-test`) | `cmake --preset host-test && cmake --build --preset host-test --parallel && ctest --preset host-test --output-on-failure` | **PASS** (5/5) | 0 | Clean |
| `aegis-engine` | NDS ROM (`debug`) | `cmake --preset debug && cmake --build --preset debug --parallel` | **PASS** | 0 | `aegis_engine.nds` (243 KB) |
| `persona-3-dual` | Game host tests (`host-debug`) | `cmake --build --preset build-host-tests --parallel && ctest --preset test-host --output-on-failure` | **PASS** (18/18) | 0 | Re-running `cmake --preset host-debug` fails due to pre-existing Makefiles cache in `out/build/host-debug/` |
| `persona-3-dual` | Bundled Aegis 1 host tests (`aegis-engine-host-debug`) | `cmake --build --preset build-aegis-engine-tests` | **FAIL** | — | Stale submodule test (`libs/aegis_engine/tests/entity_test.cpp`: `'fixed_t' is not a member of 'ae'`) |
| `persona-3-dual` | NDS ROM (`nds-debug-sdcard`) | `cmake --preset nds-debug-sdcard && cmake --build out/build/nds-debug-sdcard --parallel && cmake --build out/build/nds-debug-sdcard --target p3d_nds_rom` | **PASS** | 0 | `persona-3-dual.nds` (842 KB) |

---

## System Migration Log

| Batch | System | Status | Files Moved / Added | Commit | Build / Test Result | Notes |
| :---: | :--- | :---: | :--- | :---: | :--- | :--- |
| 0 | `p3d-qoa` submodule | Done | `libs/p3d-qoa`, `.gitmodules`, `CMakeLists.txt` | (Batch 0) | NDS PASS (0 warn), Host 5/5 PASS | Linked as `p3d::qoa` under `AE_BUILD_NDS` |
| 1 | `core/geometry.hpp` | Done | `source/core/geometry.hpp` | (Batch 1) | Header-only (verbatim) | Zero edits |
| 1 | `core/timer.{hpp,cpp}` | Done | `source/core/timer.{hpp,cpp}`, `CMakeLists.txt` | (Batch 2) | NDS PASS (0 warn) | Decoupled `frame` via `setTimerFrameSource()`; uses `ae::math::div` |
| 1 | `core/keyboard.{hpp,cpp}` | Done | `source/core/keyboard.{hpp,cpp}` | (Batch 1) | NDS PASS (0 warn) | Zero edits to source |
| 1 | Generic `types/*.hpp` (7 files) | Done | `source/types/{Animation,Camera,Environment,Model,Movement,Render,Text}Types.hpp` | (Batch 1) | ARM9 syntax-check PASS | Only include paths updated (`<aegis/*>` -> `"types/*"`) |
| 1 | `systems/TextLayout.hpp` + host test | Done | `source/systems/TextLayout.hpp`, `source/tests/test_text_layout.cpp`, `source/tests/CMakeLists.txt` | (Batch 1) | Host 18/18 PASS (0 warn) | Zero edits to source |
| 2 | `core/logger.{hpp,cpp}` | Done | `source/core/logger.{hpp,cpp}`, `CMakeLists.txt` | (Batch 2) | NDS PASS (0 warn) | Decoupled from `globals.hpp`; `#undef DEBUG` for `BlocksDS.cmake` |
| 2 | `utils/MathUtils.{hpp,cpp}` (from `MathManager`) | Done | `source/utils/MathUtils.{hpp,cpp}`, `CMakeLists.txt` | (Batch 2) | NDS PASS (0 warn) | Converted stateless manager to `namespace aegis::math` |
| 2 | `utils/IOUtils.{hpp,cpp}` (from `IOManager`) | Done | `source/utils/IOUtils.{hpp,cpp}`, `CMakeLists.txt` | (Batch 2) | NDS PASS (0 warn) | Converted stateless manager to `namespace aegis::io` with `setBasePath()` |
| 2 | `types/AudioTypes.hpp` + `systems/AudioSystem.{hpp,cpp}` (from `AudioManager`) | Done | `source/types/AudioTypes.hpp`, `source/systems/AudioSystem.{hpp,cpp}`, `CMakeLists.txt` | (Batch 2) | NDS PASS (0 warn) | State in `registry.ctx()` (`AudioContext`), `audioSystem(entt::registry&)` + `aegis::audio`, `SFXId` replaces P3D `soundbank.h` |
| 3 | `utils/RenderUtils.{hpp,cpp}` (from `RenderManager` + `UIManager`) | Done | `source/utils/RenderUtils.{hpp,cpp}`, `CMakeLists.txt` | (Batch 3) | NDS PASS (0 warn) | Converted to `namespace aegis::render`; folded `showBg`/`hideBg` |
| 3 | `utils/TextUtils.{hpp,cpp}` (from `TextManager`) | Done | `source/utils/TextUtils.{hpp,cpp}`, `CMakeLists.txt` | (Batch 3) | NDS PASS (0 warn) | Converted to `namespace aegis::text` using `aegis::io` |
| 3 | `managers/UIManager.{hpp,cpp}` | Skipped (folded) | — | — | — | `showBg`/`hideBg` folded into `utils/RenderUtils`; no UIManager class |
| 3 | `uiAnimation/*.hpp` (10 files) | Done | `source/uiAnimation/*.hpp` | (Batch 3) | ARM9 syntax-check PASS | Updated `MathManager` calls -> `ae::math::*` and `<aegis/types.hpp>` -> `"types/types.hpp"` |
| 3 | `types/GraphicsTypes.hpp` | Done | `source/types/GraphicsTypes.hpp` | (Batch 3) | ARM9 syntax-check PASS | Decoupled `SpriteType` (`data/spriteDb.hpp`) to generic `int spriteType` |
| 3 | `ui/` widget extensions + animation support | Done | `source/types/uiTypes.hpp`, `source/ui/{ui.hpp,ui.cpp,widgets.cpp}` | (Batch 3) | NDS PASS (0 warn) | Added `UIImage`, `UISprite`, `UITextBox`, `UIList`, `UIProgressBar`, `UITouchArea`, `UIMenuContainer`, and `UIAnimator` (`updateUI`) |
| 4 | `controllers/AnimationController.{hpp,cpp}` | Done | `source/controllers/AnimationController.{hpp,cpp}`, `CMakeLists.txt` | (Batch 4) | NDS PASS (0 warn) | Only include paths updated + `#include <string>` |
| 4 | `controllers/VideoController.{hpp,cpp}` | Done | `source/controllers/VideoController.{hpp,cpp}`, `CMakeLists.txt` | (Batch 4) | NDS PASS (0 warn) | Replaced P3D `ViewState` with `VideoPlaybackState`; uses `aegis::io::getBasePath()` + `aegis::audio::stopAudio()` |
| 4 | `environment/Environment.{hpp,cpp}` | Done | `source/environment/Environment.{hpp,cpp}`, `CMakeLists.txt` | (Batch 4) | NDS PASS (0 warn) | Uses `types/EnvironmentTypes.hpp`, `aegis::render`, `aegis::io::getBasePath()` |
| 4 | Asset tools (`tools/`) | Done | `tools/{build_asset.py,requirements.txt,tile_map.json,converters/*,plugins/blender/*}` | (Batch 4) | `py_compile` PASS | Verbatim copy; no CMake changes |
| 5 | `systems/TextSystem.{hpp,cpp}` | Done | `source/systems/TextSystem.{hpp,cpp}`, `CMakeLists.txt` | (Batch 5) | NDS PASS (0 warn) | Stripped Aegis 1 `ae::System`/`Singleton` in `.hpp`; `.cpp` 100% verbatim |
| 5 | `systems/CameraSystem.{hpp,cpp}` | Done | `source/types/CameraTypes.hpp`, `source/systems/CameraSystem.{hpp,cpp}`, `CMakeLists.txt` | (Batch 5) | NDS PASS (0 warn) | Stripped Aegis 1 router; added `CameraPosition`/`CameraConfig`, `keysHeld` param, and `cameraSystem(entt::registry&)` |
| 5 | `types/SaveTypes.hpp` + `systems/SaveSystem.hpp` | Done | `source/types/SaveTypes.hpp`, `source/systems/SaveSystem.hpp` | (Batch 5) | ARM9 syntax-check PASS | Generic `GameVersion`/`SaveHeader` + templated `aegis::save::{readSave,writeSave,migrateSaveVersion}` |
| 6 | `components/ModelComponent.{hpp,cpp}` | Done | `source/components/ModelComponent.{hpp,cpp}`, `CMakeLists.txt` | `a69c0dd` | NDS PASS (0 warn) | Stripped `ae::Component`; uses `aegis::render` |
| 6 | `components/SFXComponent.{hpp,cpp}` | Done | `source/components/SFXComponent.{hpp,cpp}`, `CMakeLists.txt` | `28eaac0` | NDS PASS (0 warn) | Stripped `ae::Component`; uses `SFXId` + `aegis::audio` |
| 6 | `components/UIAnimationComponent.{hpp,cpp}` | Done | `source/components/UIAnimationComponent.{hpp,cpp}`, `CMakeLists.txt` | `c975eb8` | NDS PASS (0 warn) | Stripped `ae::Component`; `.cpp` 100% verbatim |
| 6 | `components/TextComponent.{hpp,cpp}` | Done | `source/components/TextComponent.{hpp,cpp}`, `CMakeLists.txt` | `fc79643` | NDS PASS (0 warn) | Stripped `ae::Component`; uses `aegis::text` + `TextSystem` |
| 6 | `components/MusicComponent.{hpp,cpp}` | Done | `source/components/MusicComponent.{hpp,cpp}`, `CMakeLists.txt` | `0fa0d98` | NDS PASS (0 warn) | Decoupled from `audioDb`/`globals`; accepts filename + loop points + `entt::registry&` |
| 6 | `components/GraphicsComponent.{hpp,cpp}` | Done | `source/components/GraphicsComponent.{hpp,cpp}`, `CMakeLists.txt` | `f077231` | NDS PASS (0 warn) | Decoupled from `spriteDb`/`globals`; uses `aegis::io` |
| 6 | `components/MovementComponent.{hpp,cpp}` | Done | `source/components/MovementComponent.{hpp,cpp}`, `CMakeLists.txt` | `58527e5` | NDS PASS (0 warn) | Decoupled from `models/makoto.hpp`, `globals.hpp`, and Aegis 1 events |
| 6+ | FlatBuffers type schemas (`source/flatbuffers/types/*.fbs`) & `scenes.fbs`/`scene.cpp` | Done | 12 `.fbs` schemas (incl. `ndsTypes.fbs` BlocksDS enums), `scenes.fbs`, `scenes.json`, `scene.cpp`, `systems.cpp`, `migrationSmokeTest.cpp` | `c26a08f` | Host 24/24 PASS, NDS debug & release PASS (0 warn) | Data-driven JSON/scene definitions, immutable `const Types::*Config*` tables, full `applyGraphicsData` + compile-time `static_assert`-verified BlocksDS enums |
| CMake | Reusable `STATIC` `aegis::engine` library & FlatBuffers deps | Done | `CMakeLists.txt`, `source/tests/CMakeLists.txt`, `source/tests/migrationSmokeTest.cpp` | (CMake) | Host 24/24 PASS, NDS debug & release PASS (0 warn) | `aegis_engine_lib` (`STATIC`), `AE_BUILD_DEMO_ROM`, `${FB_SCHEMAS}` dep tracking, `AE_SCENES_BIN_PATH` |

---

## Deviations

1. **`core/logger.{hpp,cpp}`:** Removed `#include "core/globals.hpp"` and added `setLogBasePath()` / `setLogFrameSource()` (defaults `"fat:/data/"` and frame `0`) so logger has zero game-state coupling. Added `#ifdef DEBUG / #undef DEBUG` before `enum class LogSeverity` because `BlocksDS.cmake` passes `-DDEBUG` in Debug builds, which otherwise macro-expands `LogSeverity::DEBUG`.
2. **`utils/MathUtils.{hpp,cpp}` (from `managers/MathManager.{hpp,cpp}`):** Stripped `ae::Manager`/`ae::Singleton` class wrapper and exposed functions verbatim in `namespace aegis::math` per approved compile-time HAL pattern.
3. **`core/timer.{hpp,cpp}`:** Replaced `extern volatile int32_t frame;` with `setTimerFrameSource(const volatile int32_t*)` so engine links standalone without a game-defined global `frame`; updated `MathManager::getInstance().div` -> `ae::math::div`.
4. **`utils/IOUtils.{hpp,cpp}` (from `managers/IOManager.{hpp,cpp}`):** Kept `FileBuffer` verbatim; stripped `ae::Manager`/`ae::Singleton` wrapper and exposed functions in `namespace aegis::io` with `setBasePath()`/`getBasePath()` replacing `extern std::string fatBasePath`.
5. **`types/AudioTypes.hpp` + `systems/AudioSystem.{hpp,cpp}` (from `managers/AudioManager.{hpp,cpp}`):** Replaced P3D `soundbank.h` / `enum class SFX` with generic `using SFXId = int;` and optional `mm_addr soundbankBin` parameter in `aegis::audio::init()`. Moved stream state into `AudioContext` in `registry.ctx()` with `audioSystem(entt::registry&)` + `namespace aegis::audio`; all QOA decode/loop/stream bodies preserved verbatim.
6. **`utils/RenderUtils.{hpp,cpp}` (from `managers/RenderManager.{hpp,cpp}` + `UIManager`):** Stripped `ae::Manager`/`ae::Singleton` wrapper and exposed functions in `namespace aegis::render`; folded `UIManager`'s `showBg`/`hideBg` helpers here (no `UIManager` class).
7. **`utils/TextUtils.{hpp,cpp}` (from `managers/TextManager.{hpp,cpp}`):** Stripped `ae::Manager`/`ae::Singleton` wrapper and exposed functions in `namespace aegis::text` using `aegis::io::openFileBuffer`.
8. **`types/GraphicsTypes.hpp`:** Removed `#include "data/spriteDb.hpp"` and replaced `SpriteType` with generic `int spriteType = 0`.
9. **`controllers/VideoController.{hpp,cpp}`:** Replaced P3D `ViewState` return type with `enum class VideoPlaybackState { Playing, Finished }`; replaced `fatBasePath` with `aegis::io::getBasePath()`; replaced `AudioManager::getInstance().stopAudio()` with optional `entt::registry*` parameter calling `aegis::audio::stopAudio()`.
10. **`environment/Environment.{hpp,cpp}`:** Replaced `#include "data/environmentDb.hpp"` with `#include "types/EnvironmentTypes.hpp"`, `RenderManager` calls with `aegis::render::*`, `fatBasePath` with `aegis::io::getBasePath()`, and `Globals::enableDebugPrint` with `#ifndef NDEBUG`.
11. **`systems/CameraSystem.{hpp,cpp}`:** Stripped Aegis 1 `ae::SystemRouter`/`Singleton`; moved `CameraPosition` & `CameraConfig` into `types/CameraTypes.hpp`; replaced `systemKeysHeld` global with `u32 keysHeld` parameter; replaced `MathManager` calls with `ae::math::*`; added `cameraSystem(entt::registry&)` ECS wrapper. All Static/CCTV/Follow/Free/Path camera logic preserved verbatim.
12. **`types/SaveTypes.hpp` + `systems/SaveSystem.hpp`:** Migrated generic `GameVersion` and `SaveHeader` (leaving P3D's `Save` struct in `persona-3-dual`) and templated `SaveSystem` as `aegis::save::{readSave<SaveT>, writeSave<SaveT>, migrateSaveVersion<SaveT>}` using `aegis::io`.
13. **`components/*` (7 components):** Stripped Aegis 1 `ae::Component` virtual inheritance so all 7 are plain EnTT-ready structs/classes. Decoupled `MusicComponent` from `audioDb.hpp`/`globals.hpp`, `GraphicsComponent` from `spriteDb.hpp`, and `MovementComponent` from `models/makoto.hpp` (added `setAnimationIndices()`) and `globals.hpp` (passed `keysHeld`, `CameraSystem*`, `enableCharacterAnim`).

---

## Verification & Reviewer Log

### Phase 2 Diff Reviewer Agent
- **Verdict:** Passed after 1 fix (`a89a7c5`).
- **Finding fixed:** `aegis::render::hideBg()` had omitted `setBackdropColor(RGB15(0, 0, 0))` and `setBackdropColorSub(RGB15(0, 0, 0))` from `UIManager::hideBg()` — restored and verified.
- **Compliance:** Zero unauthorized logic rewrites; zero leftover P3D/Aegis 1 code dependencies; `persona-3-dual` remains 100% git-clean.

### Phase 3 Engine Verification (Gate 2 🛑)
| Target / Preset | Command | Status | Engine Warnings | Notes |
| :--- | :--- | :---: | :---: | :--- |
| Host tests (`host-test`) | `cmake --preset host-test && cmake --build --preset host-test --parallel && ctest --preset host-test --output-on-failure` | **PASS (23/23)** | 0 | 5 existing + 13 `TextLayoutTest` + 5 `MigrationSmokeTest` (including FlatBuffers `SceneDef` -> EnTT load/mutate/unload) |
| NDS ROM (`debug`) | `cmake --preset debug && cmake --build --preset debug --parallel` | **PASS** | 0 | `out/build/debug/aegis_engine.nds` (254 KB); all 17 migrated `.cpp` files compiled & linked |
| NDS ROM (`release`) | `cmake --preset release && cmake --build --preset release --parallel` | **PASS** | 0 | `out/build/release/aegis_engine.nds` (229 KB); 0 engine warnings (1 GCC 13 `stl_algobase.h` warning inside vendored `host_flatc` build) |
| Asset tools (`tools/`) | `python3 -m py_compile tools/build_asset.py tools/converters/*.py tools/plugins/blender/*.py` | **PASS** | 0 | All 19 tool files syntax-checked |

**Known issues / notes before Phase 4:**
- NDS hardware-dependent subsystems (`RenderUtils`, `AudioSystem`, `VideoController`, `Environment`, `AnimationController`, `CameraSystem`, `TextSystem`, `MovementComponent`) are compile- and link-verified in both `debug` and `release` ARM9 ROM builds, but have not yet been executed on NDS hardware/emulator inside `aegis-engine`'s minimal `main.cpp`.

### Phase 4 — Persona 3 Dual Refactor (`features/aegis-engine-2-migration` @ `a687dcee`)
- **Engine Pin:** `persona-3-dual/libs/aegis_engine` pinned to `a8a715d` (`features/aegis-engine-code-port`).
- **Commits (7):**
  - `45894533` — Pin `libs/aegis_engine` to `a8a715d` and wire `aegis::engine` in CMake
  - `ad374d8e` — Remove 62 migrated engine files (-9,520 LOC); add `P3DAudioTypes.hpp` & `P3DSaveTypes.hpp`
  - `ba777cc4` — Migrate `globals.hpp`, `main.cpp` (EnTT `registry`, `player`, `aegis::*` HAL init & loop), `P3DTileTypes.hpp`, `DialogueTypes.hpp`, `demo_dialogue.hpp`, and `NDS.cmake` link order
  - `c46faecb` — Migrate `BattleSystem`, `BattleEvents`, and `battleActions`
  - `36ae28a0` — Migrate `UISystem`, `UIEvents`, `DialogueComponent`, `menus/`, and `screens/`
  - `bfac24d6` — Migrate `data/` and all `views/`
  - `a687dcee` — Fix EnTT swap-and-pop stale `GraphicsComponent*` pointers in screen `unload()` (caught by Phase 4 Diff Reviewer)
- **Diff Reviewer Verdict:** Passed minimal-diff compliance; 1 critical runtime bug caught and fixed (`a687dcee`); zero leftover Aegis 1 references in `source/`.
- **Verification:**
  - `persona-3-dual` NDS ROM (`nds-debug-sdcard` -> `p3d_nds_rom`): **PASS — 0 warnings** (`persona-3-dual.nds`, 862 KB).
  - `persona-3-dual` Host Tests (`host-debug` -> `p3d_tests`): **PASS — 18/18** (0 warnings).
  - **Note on runtime launch:** NDS ROM emulation/hardware launch was not executed in this headless container environment; please smoke-test `persona-3-dual.nds` in your DS emulator (e.g., melonDS) to verify live flows (Title -> Sign Contract -> Dorm -> Streets -> Battle).
