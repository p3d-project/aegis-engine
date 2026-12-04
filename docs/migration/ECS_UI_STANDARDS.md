# Aegis Engine 2 — ECS, UI & Codebase Standards

> **Target repository:** `aegis-engine` (branch `features/aegis-engine-code-port`)  
> **Purpose:** Authoritative reference for Aegis Engine 2's architecture, ECS patterns, UI patterns, build/test registration, and coding conventions, used to guide porting subsystems from `persona-3-dual` into Aegis Engine 2.

---

## 1. Repository & Module Layout

Aegis Engine 2 does **not** use a runtime plugin loader. Instead, all engine code is organized into flat feature directories under `source/` and exposed via a single CMake `INTERFACE` library (`aegis_engine_lib`, aliased as `aegis::engine`) consumed by both the Nintendo DS ROM (`aegis_engine`) and host unit tests (`aegis_engine_test`).

```text
aegis-engine/
├── CMakeLists.txt                  # Build, FlatBuffers codegen, NDS ROM, host tests
├── CMakePresets.json               # Ninja presets: debug, release, default, host-test
├── .clang-format                   # Enforced via .pre-commit-config.yaml (clang-format v19.1.7)
├── include/
│   └── vscode_fix.hpp              # IntelliSense helper for GCC __attribute__
├── libs/                           # Vendored git submodules
│   ├── entt/                       # EnTT (sparse-set ECS)
│   ├── etl/                        # Embedded Template Library (fixed-capacity containers)
│   ├── flatbuffers/                # FlatBuffers (runtime headers + host flatc build)
│   ├── fpm/                        # Fixed-point math library
│   └── googletest/                 # GoogleTest (host tests only)
└── source/
    ├── main.cpp                    # NDS entry point & main loop
    ├── scene.hpp / scene.cpp       # FlatBuffers-backed scene loader/unloader
    ├── flatbuffers/                # Data schemas (*.fbs) & optional JSON data (*.json)
    │   ├── components/components.fbs
    │   ├── scenes/scenes.fbs, scenes.json
    │   └── tags/tags.fbs
    ├── systems/
    │   └── systems.hpp / systems.cpp   # Core ECS systems (input, render/graphics, example)
    ├── types/
    │   ├── types.hpp               # Engine-wide types (q20_12_t, EngineLimits, AE_ITCM_CODE)
    │   ├── ndsTypes.hpp            # libnds-aligned fixed-point types (q4_12_t, etc.)
    │   └── uiTypes.hpp             # UI screen IDs, widget POD structs, maxUIWidgets
    ├── ui/
    │   ├── ui.hpp / ui.cpp         # Public UIWidget, UIWidgetTree, loadUI/unloadUI/renderUI
    │   ├── uiDetail.hpp            # Internal ui_detail namespace (storage & screen builders)
    │   ├── widgets.cpp             # Per-widget onDraw() implementations
    │   └── mainMenu.cpp            # MainMenu screen builder (TODO: move to source/ui/screens/)
    └── tests/
        ├── CMakeLists.txt          # Host GoogleTest executable (aegis_engine_test)
        └── exampleTest.cpp         # Submodule, scene, and fixed-point unit tests
```

---

## 2. Language, Platform, Namespaces & Coding Conventions

### Language & Compiler Constraints
- **Standard:** C++23 (`cxx_std_23` in `CMakeLists.txt:75`).
- **NDS-only flags:** `-fno-exceptions -fno-rtti` (`CMakeLists.txt:92-94`). All engine code ported to Aegis 2 **must** compile cleanly without exceptions or RTTI.
- **No dynamic heap churn / embedded-first containers:** Prefer `etl::vector`, `etl::map`, `etl::variant`, `etl::delegate`, `etl::string_view` over `std::string`, `std::function`, or per-frame heap allocations. (`std::vector<std::uint8_t>` is only used for single exact-size binary file reads such as `SceneBuffer` in `source/scene.cpp:17-20, 48-52`.)
- **Fixed-point math (no FPU on ARM946E-S):**
  - Default general-purpose type: `ae::q20_12_t` (`source/types/types.hpp:22`).
  - NDS GPU/libnds-aligned types: `ae::q4_12_t`, `ae::q0_10_t`, `ae::q12_4_t`, `ae::q12_3_t`, `ae::angle16_t` (`source/types/ndsTypes.hpp:15-38`).
- **ITCM placement macro:** `AE_ITCM_CODE` (`__attribute__((section(".itcm"), long_call))`) is defined in `source/types/types.hpp:11` for hot-path ARM9 functions.

### Namespaces
- **Engine types & limits:** `namespace aegis` with global alias `namespace ae = aegis;` (`source/types/types.hpp:13-34`, `source/types/ndsTypes.hpp:9-41`). Engine-wide limits live in `aegis::EngineLimits` (`source/types/types.hpp:27-30`).
- **FlatBuffers schemas:** PascalCase schema namespaces:
  - `namespace Components;` (`source/flatbuffers/components/components.fbs:1`)
  - `namespace Scenes;` (`source/flatbuffers/scenes/scenes.fbs:5`)
  - `namespace Tags;` (`source/flatbuffers/tags/tags.fbs:1`)
- **UI internals:** `namespace ui_detail` (`source/ui/uiDetail.hpp:11-41`, `source/ui/ui.cpp:13-38`, `source/ui/mainMenu.cpp:12-42`).
- **Translation-unit internals:** Anonymous `namespace { ... }` for file-private structs and helpers (`source/scene.cpp:15-102`, `source/systems/systems.cpp:14-67`, `source/ui/widgets.cpp:13-26`).
- **Public API functions:** Currently declared at global scope (`loadScene`, `unloadScene`, `inputSystem`, `renderSystem`, `exampleSystem`, `loadUI`, `unloadUI`, `renderUI`, `UIWidget`, `UIWidgetTree`, `UIScreenId`). New subsystems should follow either `namespace aegis` / `ae::` or match the existing module boundary consistently.

### Header, Source, Include & Formatting Conventions
- **File extensions:** `.hpp` for hand-written C++ headers, `.cpp` for sources, `.h` only for FlatBuffers-generated headers (`*_generated.h`).
- **File naming:** Preserve `persona-3-dual` conventions (`PascalCase` filenames for migrated classes/modules, e.g., `AnimationController.hpp`, `UIAnimator.hpp`, `CameraSystem.hpp`, while existing Aegis 2 files keep their current `camelCase` names until normalized).
- **HAL / Hardware Utilities:** Zero-overhead compile-time HAL — stateless hardware managers (`Math`, `IO`, `Render`, `Text`) are exposed as free utility functions under `namespace ae::math`, `ae::io`, `ae::render`, `ae::text` (no virtual HAL or `ae::Manager`/`ae::Singleton`). Stateful hardware subsystems (`Audio`) store runtime state in `registry.ctx()` (e.g., `AudioContext`) driven by a free-function system (`audioSystem(entt::registry&)`).
- **Include guards:** `#pragma once` (no `#ifndef` header guards).
- **File header docblock:** Doxygen `@file`, `@brief`, `@author` at the top of each file (e.g., `source/scene.hpp:1-5`, `source/ui/ui.hpp:1-5`).
- **Include paths & ordering:**
  - `source/` and `${FB_HDR_DIR}` are on the include path (`CMakeLists.txt:80-86`), so local includes use paths relative to `source/` (e.g., `#include "types/types.hpp"`, `#include "systems/systems.hpp"`) or bare filenames for sibling/generated headers (e.g., `#include "components_generated.h"`, `#include "scenes_generated.h"`).
  - Third-party and platform headers use angle brackets (`<entt/entt.hpp>`, `<etl/vector.h>`, `<fpm/fixed.hpp>`, `<nds.h>`).
  - Includes are sorted alphabetically, case-sensitive (`.clang-format:24`).
- **Formatting (`.clang-format:1-28`):**
  - `BasedOnStyle: Microsoft`, `IndentWidth: 4`, `ColumnLimit: 120`.
  - Allman braces (`BreakBeforeBraces: Allman`), no single-line functions/ifs/loops.
  - Left-aligned pointers/references (`int* x`, `entt::registry& registry`).
  - `BinPackArguments: false`, `BinPackParameters: false`.
- **Naming:**
  - Types / structs / classes / enum classes: `PascalCase` (`UIWidget`, `UIScreenId`, `RenderContext`).
  - Functions / methods / local variables / constants: `camelCase` (`loadScene`, `addChild`, `maxUIWidgets`, `maxUIWidgetChildren`).
  - Private member variables: trailing underscore `camelCase_` (`x_`, `y_`, `data_`, `children_`, `widgets_`, `root_` — see `source/ui/ui.hpp:40-42, 78-79`).
  - FlatBuffers fields: `snake_case` (`scene_data`, `graphics_data`, `video_set_mode` — see `source/flatbuffers/scenes/scenes.fbs:24-57`).

---

## 3. ECS Conventions

Aegis 2 uses **EnTT** (`entt::registry`) configured with small embedded page sizes (`ENTT_SPARSE_PAGE=256`, `ENTT_PACKED_PAGE=256` in `CMakeLists.txt:76-79`) paired with **mutable FlatBuffers** for zero-copy data-driven scenes.

### 3.1 Data-Driven Components (FlatBuffers + Zero-Copy Pointers)
1. Define component structs in `source/flatbuffers/components/components.fbs` (or additional `.fbs` files under `source/flatbuffers/`):
   ```fbs
   // source/flatbuffers/components/components.fbs:1-15
   namespace Components;

   struct Position {
     x:int32;
     y:int32;
   }
   ```
2. Expose optional component fields on `Scenes::Entity` in `source/flatbuffers/scenes/scenes.fbs:45-50`:
   ```fbs
   table Entity {
     name:string;
     position:Components.Position;
     velocity:Components.Velocity;
     input:Components.Input;
   }
   ```
3. CMake invokes `flatc --cpp --gen-mutable` (`CMakeLists.txt:49-50`), generating mutable accessors (`mutable_position()`, `mutate_key(...)`, `mutate_dx(...)`).
4. **Storage pattern:** When loading a scene, `populateScene()` (`source/scene.cpp:57-101`) attaches **non-owning pointers** (`Components::Position*`, `Components::Velocity*`, `Components::Input*`) directly into the FlatBuffer memory rather than copying data into separate C++ structs:
   ```cpp
   // source/scene.cpp:83-98
   const entt::entity entity = registry.create();
   registry.emplace<SceneEntityTag>(entity);

   if (auto* position = sceneEntity->mutable_position())
   {
       registry.emplace<Components::Position*>(entity, position);
   }
   ```
   > **Ownership rule:** Because components are raw pointers into the FlatBuffer, the backing buffer must outlive all scene entities. File-backed loads store ownership in `registry.ctx()` via `SceneBuffer` (`source/scene.cpp:17-20, 136`).

   *(Note: Pure runtime / non-serialized components can still be emplaced by value directly into `entt::registry` as standard EnTT structs, as demonstrated in `source/tests/exampleTest.cpp:12-27`.)*

### 3.2 Registry Context Singletons (`registry.ctx()`)
Scene-wide and system-wide singleton state is stored in `registry.ctx()` rather than globals:
- Scene metadata pointers: `const Scenes::SceneData*` and `const Scenes::GraphicsData*` (`source/scene.cpp:59-66`, erased on unload at `source/scene.cpp:144-145`).
- File-backed buffer ownership: `SceneBuffer` (`source/scene.cpp:136, 146`).
- System-local persistent state: lazily emplaced on first run, e.g., `RenderContext` in `source/systems/systems.cpp:93-94`:
  ```cpp
  auto& ctx = registry.ctx().contains<RenderContext>() ? registry.ctx().get<RenderContext>()
                                                       : registry.ctx().emplace<RenderContext>();
  ```

### 3.3 Entity Tagging & Pool Pre-Sizing
- Scene-owned entities receive an empty tag struct (`SceneEntityTag` in `source/scene.cpp:22-24, 84`) so `unloadScene()` destroys only scene entities without touching persistent entities (`source/scene.cpp:142-143`).
- Before bulk entity creation, pre-size EnTT storage pools once (`source/scene.cpp:72-73`):
  ```cpp
  registry.storage<entt::entity>().reserve(registry.storage<entt::entity>().size() + entities->size());
  registry.storage<SceneEntityTag>().reserve(entities->size());
  ```

### 3.4 Scene Lifecycle
Defined in `source/scene.hpp:22-52` and `source/scene.cpp:104-147`:
- `loadScene(entt::registry& registry, Scenes::SceneDef* sceneDef)` — caller-owned mutable buffer (used by host tests and in-memory scenes).
- `loadScene(entt::registry& registry, etl::string_view binaryPath)` — reads `binaryPath` (max 255 chars) into a single exact-size buffer, verifies with `flatbuffers::Verifier` in debug builds (`#ifndef NDEBUG`, `source/scene.cpp:125-133`), and **only unloads the old scene after load+verify succeeds** (failure leaves the existing scene intact).
- `unloadScene(entt::registry& registry)` — destroys `SceneEntityTag` entities and erases `SceneData*`, `GraphicsData*`, and `SceneBuffer` from `registry.ctx()`.

### 3.5 Systems & Queries
- **System signature:** Free functions taking `entt::registry&` (`source/systems/systems.hpp:14-26`).
- **Execution model:** Explicit, deterministic sequential calls inside the `while (true)` loop in `source/main.cpp:34-40` (no dynamic system scheduler):
  ```cpp
  // source/main.cpp:34-40
  while (true)
  {
      inputSystem(registry);
      renderSystem(registry);
      exampleSystem(registry);
      renderUI(registry, UIScreenId::MainMenu);
  }
  ```
- **Query patterns:**
  - Single/multi-component iteration using structured bindings (`.each()`), always checking pointer validity (`source/systems/systems.cpp:117-124`):
    ```cpp
    for (auto [entity, input] : registry.view<Components::Input*>().each())
    {
        (void)entity;
        if (input != nullptr)
        {
            input->mutate_key(keyState);
        }
    }
    ```
  - Optional component inspection via `registry.try_get<T>(entity)` (`source/systems/systems.cpp:71-86`).

---

## 4. UI Conventions

Aegis 2's UI subsystem (`source/types/uiTypes.hpp`, `source/ui/*`) is **zero-allocation, non-virtual (no RTTI/vtable overhead), and statically dispatched** via `etl::variant` + `etl::visit`.

### 4.1 Widget Types & Variant Dispatch
- Each widget type is a plain struct in `source/types/uiTypes.hpp:27-56` (`UIEmpty`, `UIButton`, `UILabel`, `UIPanel`) using `etl::string_view` for text and `etl::delegate<void()>` for callbacks.
- All widget variants are aggregated into `UIWidgetData` (`source/ui/ui.hpp:14`):
  ```cpp
  using UIWidgetData = etl::variant<UIEmpty, UIButton, UILabel, UIPanel>;
  ```
- `UIWidget::draw(entt::registry& registry)` (`source/ui/ui.cpp:46-58`) dispatches via `etl::visit` to private overloaded `onDraw(entt::registry&, WidgetType&)` methods implemented in `source/ui/widgets.cpp:28-62`, then recurses depth-first over `children_`.

### 4.2 Fixed-Capacity Ownership & Tree Construction
- **Capacity limits:**
  - `ae::EngineLimits::maxUIWidgetChildren = 5` (`source/types/types.hpp:29`)
  - `maxUIWidgets = 16` per screen (`source/types/uiTypes.hpp:14`)
  - `ui_detail::maxLoadedUIs = 8` concurrent screens (`source/ui/uiDetail.hpp:13`)
- **In-place storage:** `UIWidgetTree` (`source/ui/ui.hpp:76-80`) owns all widgets for a screen in `etl::vector<UIWidget, maxUIWidgets> widgets_` and stores a non-owning `UIWidget* root_`. Because `etl::vector` has fixed inline storage and never reallocates, pointers to elements remain stable as long as widgets are only appended during screen creation.
- **Screen registry:** `ui_detail::loadedUIs` (`etl::map<UIScreenId, UIWidgetTree, maxLoadedUIs>`, `source/ui/uiDetail.hpp:16`) holds loaded screens in-place.
- **Building a screen:** Add an enum value to `UIScreenId` (`source/types/uiTypes.hpp:19-22`), add a `case` in `ui_detail::createUI` (`source/ui/ui.cpp:17-32`), and construct the tree using `ui_detail::addWidget` + fluent `UIWidget::addChild` (`source/ui/mainMenu.cpp:14-41`):
  ```cpp
  // source/ui/mainMenu.cpp:16-40 (abbreviated)
  UIWidget& title = addWidget(ui, 2, 0, UILabel("AEGIS Engine"));
  UIWidget& panel = addWidget(ui, 0, 0, UIPanel("Main Menu"));
  UIWidget& root  = addWidget(ui, 0, 0, UIEmpty());

  root.addChild(panel.addChild(title));
  ui.root_ = &root;
  ```

### 4.3 UI Lifecycle, Input & Rendering
- **Lifecycle:** `loadUI(UIScreenId)` -> `renderUI(entt::registry&, UIScreenId)` -> `unloadUI(UIScreenId)` (`source/ui/ui.hpp:85-97`, `source/ui/ui.cpp:60-87`). `loadUI` is idempotent and erases the entry if `createUI` returns `false`.
- **Input:** Currently polled via ECS `inputSystem` into `Components::Input*`, then read inside `UIWidget::onDraw(entt::registry&, UIButton&)` (`source/ui/widgets.cpp:40-47`).
- **Rendering:** Currently prints indented text to the BlocksDS console (`printf` in `source/ui/widgets.cpp:19-62`); no 2D/3D hardware sprite or BG renderer is implemented yet.

---

## 5. Existing Subsystems Inventory (Conflict / Overlap Reference)

| Subsystem | Files | Status & Summary |
| :--- | :--- | :--- |
| **Core Types & Fixed-Point** | `source/types/types.hpp`, `source/types/ndsTypes.hpp` | Implemented. `ae::q20_12_t`, libnds GPU fixed-point aliases (`q4_12_t`, `q0_10_t`, `q12_4_t`, `q12_3_t`, `angle16_t`), `AE_ITCM_CODE`, `ae::EngineLimits`. |
| **FlatBuffers Schemas & Codegen** | `source/flatbuffers/components/components.fbs`, `scenes/scenes.fbs`, `scenes/scenes.json`, `tags/tags.fbs` | Prototype. `Position`, `Velocity`, `Input`, `SceneDef`, `SceneData`, `GraphicsData`, `Entity`, `SceneEntityTag` (tag schema unused by C++ yet). Auto-compiled via CMake `host_flatc`. |
| **Scene Loader / Unloader** | `source/scene.hpp`, `source/scene.cpp` | Implemented. Loads `SceneDef` from memory or NitroFS `.bin` file, debug-verifies FlatBuffer, populates EnTT registry & `registry.ctx()`, cleans up via `SceneEntityTag`. |
| **Input System** | `source/systems/systems.hpp`, `source/systems/systems.cpp:112-125` | Minimal. Calls `scanKeys()` + `keysDown()` and writes bitmask to every `Components::Input*`. Does not yet track held/released/touch/repeat states. |
| **Render / Graphics Setup System** | `source/systems/systems.hpp`, `source/systems/systems.cpp:16-67, 91-110` | Minimal. Applies `GraphicsData` (`videoSetMode`, `videoSetModeSub`, `vramSetBankA..I`, `setBrightness`), initializes `consoleDemoInit()`, calls `swiWaitForVBlank()` and `consoleClear()`. Does **not** yet configure `bg_init`/`bg_init_sub`/`bg_set_priority` (fields exist in `scenes.fbs` but are not applied) or render 2D/3D entities. |
| **Example System** | `source/systems/systems.cpp:69-89` | Demo only. Prints `Position` and `Velocity` components to console. |
| **UI Framework** | `source/types/uiTypes.hpp`, `source/ui/ui.hpp`, `uiDetail.hpp`, `ui.cpp`, `widgets.cpp`, `mainMenu.cpp` | Prototype. Static `etl::variant` widget tree (`UIEmpty`, `UIButton`, `UILabel`, `UIPanel`), `UIScreenId::MainMenu`, console `printf` rendering, `KEY_A` button trigger. |
| **Audio (ARM7 Maxmod)** | `CMakeLists.txt:104, 110` | Linked only (`mm9` + `arm7_maxmod.elf` in ROM creation). No C++ audio subsystem or API implemented yet. |
| **Entry Point & Main Loop** | `source/main.cpp` | Minimal. `defaultExceptionHandler()`, `nitroFSInit(nullptr)`, loads `nitro:/scenes.bin`, loads `MainMenu`, runs systems in `while (true)`. |

---

## 6. Build System & Testing Conventions

### 6.1 CMake Targets & Presets
- **Presets (`CMakePresets.json:3-79`):**
  - NDS ROM: `debug` (default), `release` — uses Ninja + `$ENV{BLOCKSDS}/cmake/BlocksDS.cmake`, sets `AE_BUILD_NDS=ON`, `AE_BUILD_TESTS=OFF`, outputs `out/build/<preset>/aegis_engine.nds`.
  - Host tests: `host-test` — uses host compiler (no BlocksDS required), sets `AE_BUILD_NDS=OFF`, `AE_BUILD_TESTS=ON`, outputs under `out/build/host-test/`.
- **FlatBuffers pipeline (`CMakeLists.txt:16-68`):**
  - Builds `host_flatc` via `ExternalProject_Add` from `libs/flatbuffers`.
  - Automatically globs `source/flatbuffers/**/*.fbs` (`CONFIGURE_DEPENDS`) -> generates `<build>/aegis_flatbuffers/<stem>_generated.h`.
  - If a sibling `<stem>.json` exists next to `<stem>.fbs`, compiles `<build>/autogenerated/flatbuffers/data/<stem>.bin`, which is automatically packaged into NitroFS (`NITROFS "${FB_DATA_DIR}"` at `CMakeLists.txt:111`).
- **Registering new source files:**
  - Add NDS/engine `.cpp` files to `add_executable(aegis_engine ...)` in `CMakeLists.txt:96-103`.
  - Add platform-independent `.cpp` files that need host unit testing to `add_executable(aegis_engine_test ...)` in `source/tests/CMakeLists.txt:1-4`.
  - **Portability rule:** Keep hardware/libnds calls (`<nds.h>`, `scanKeys`, `videoSetMode`, etc.) isolated from pure ECS/data/logic `.cpp` files so core engine modules can be linked into `aegis_engine_test` on the host without BlocksDS.

### 6.2 Host Unit Tests
- Framework: **GoogleTest** (`libs/googletest`, linked with `gtest_main` and discovered via `gtest_discover_tests` in `source/tests/CMakeLists.txt:6-12`).
- Existing test file: `source/tests/exampleTest.cpp:1-87` (tests EnTT registry, ETL `etl::vector`, FlatBuffers builder, `loadScene`/`unloadScene` in-place component mutation, and `ae::q20_12_t`).
- Commands:
  ```bash
  cmake --preset host-test
  cmake --build --preset host-test --parallel
  ctest --preset host-test
  ```
