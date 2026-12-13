# Aegis Engine 2 Migration Plan

> **Game repo:** `persona-3-dual` (`features/aegis-engine-2-migration`)  
> **Engine repo:** `aegis-engine` (`features/aegis-engine-code-port`)  
> **Standards reference:** [`ECS_UI_STANDARDS.md`](./ECS_UI_STANDARDS.md)  
> **Status:** Approved — Executing Phase 2 ✅

## Approved Decisions (Gate 1)
- **HAL / Managers:** Zero-overhead compile-time HAL — stateless managers (`MathManager`, `IOManager`, `RenderManager`, `TextManager`, `UIManager`'s `showBg`/`hideBg`) migrate as free utility functions in namespaces (`ae::math`, `ae::io`, `ae::render`, `ae::text`). Stateful `AudioManager` migrates as `AudioContext` (in `registry.ctx()`) + `audioSystem(entt::registry&)` + `ae::audio` utility functions. No `ae::Manager` or `UIManager` class.
- **UI:** Do NOT migrate any screens (`UIScreen`, `UIMenu`, `DialogueScreen`, etc.). Migrate `uiAnimation/` and integrate animation support into `UIWidget`, plus add generic `UIWidget` structs (`UIImage`, `UISprite`, `UITextBox`, `UIList`, `UIProgressBar`, `UITouchArea`, `UIMenuContainer`).
- **Borderline systems:** Migrate generic `SaveSystem`; leave `DialogueComponent`/`DialogueScreen` in `persona-3-dual`.
- **Dependencies & Tools:** Add `libs/p3d-qoa` submodule to `aegis-engine`. Migrate asset converters & Blender plugins (`tools/`).
- **Conventions:** Preserve `persona-3-dual` conventions (`PascalCase` filenames, etc.) and bring them into `aegis-engine`.
- **CMake (Option A):** No structural CMake refactor or asset-pipeline CMake changes yet (separate plan later). Only add migrated `.cpp` files and `libs/p3d-qoa` to `aegis-engine/CMakeLists.txt` (and host-testable files to `source/tests/CMakeLists.txt`) so every Phase 2 commit is compile-verified.

---

## 1. Classification Table

| System | Files / Dirs | Verdict | Reason | Depends on | Depended on by | Risk |
| :--- | :--- | :--- | :--- | :--- | :--- | :---: |
| **Core Utilities** | `source/core/{geometry.hpp, keyboard.*, timer.*, logger.*, globals.*, routerIDs.hpp}` | **Split** | `geometry`, `keyboard`, `timer`, and `logger` are generic NDS utilities; `globals` and `routerIDs` are P3D game state & Aegis 1 config. | `components`, `managers`, `systems`, `types` (via `globals.hpp` only) | Almost all modules | **M** |
| **Shared Types** | `source/types/*.hpp` (14 files) | **Split** | 7 pure generic POD headers (`Animation`, `Camera`, `Environment`, `Model`, `Movement`, `Render`, `Text`); 5 borderline headers coupled to P3D enums/DBs (`Audio`, `Graphics`, `Dialogue`, `UI`, `aeTypes`); 2 game-specific (`StateTypes`, `SaveTypes`). | `components`, `core`, `data` | Most modules | **M** |
| **Managers** | `source/managers/{MathManager, IOManager, RenderManager, TextManager, UIManager, AudioManager}.{hpp,cpp}` | **Migrate** (with thin decoupling) | All 6 are generic NDS hardware/engine managers. Only `AudioManager` has minor P3D coupling (`globals.hpp` `frame`/`player` and generated `soundbank.h`) and requires `p3d-qoa`. All 6 inherit Aegis 1 `ae::Manager`/`ae::Singleton` (see Conflict Report). | `core`, `types`, `p3d-qoa` | `battleActions`, `components`, `controllers`, `core`, `environment`, `systems`, `uiAnimation`, `views` | **M** |
| **UI Animation** | `source/uiAnimation/*.hpp` (10 header-only files) | **Migrate** | 100% generic tweening/easing/sequence animation framework; zero P3D references. | `core/geometry.hpp`, `managers/MathManager.hpp` | `components` | **L** |
| **Controllers** | `source/controllers/{AnimationController, VideoController}.{hpp,cpp}` | **Split / Migrate** | `AnimationController` is 100% generic 3D skeletal/vertex animation. `VideoController` is a generic `.vid` streaming player except it returns P3D's `ViewState` and reads `globals.hpp` (`frame`, `fatBasePath`, `player`). | `core`, `managers`, `types` | `components`, `models`, `views` | **M** |
| **Environment Renderer** | `source/environment/Environment.{hpp,cpp}` | **Migrate** (with thin decoupling) | Generic 3D room display-list + VRAM texture + billboard renderer; currently coupled to `data/environmentDb.hpp` (`EnvironmentDbEntry`) and `globals.hpp` (`fatBasePath`, `enableBillboards`). | `core`, `data`, `managers`, `types` | `views` | **M** |
| **Systems** | `source/systems/{TextLayout.hpp, TextSystem.*, CameraSystem.*, SaveSystem.*, UISystem.*, BattleSystem.*}` | **Split** | `TextLayout` and `TextSystem` are generic; `CameraSystem` is generic (only uses `systemKeysHeld` from globals); `SaveSystem` is borderline (generic file I/O but hardcoded to P3D `Save` struct); `UISystem` mixes generic screen/menu management with P3D screens/menus and conflicts with Aegis 2's `source/ui/`; `BattleSystem` is 100% P3D. | `battleActions`, `components`, `core`, `data`, `events`, `managers`, `types` | `components`, `core`, `views` | **H** |
| **Components** | `source/components/*.{hpp,cpp}`, `menus/*`, `screens/*` | **Split** | Generic: `ModelComponent`, `SFXComponent`, `TextComponent`, `UIAnimationComponent`, base `UIMenu`, base `UIScreen`. Borderline: `GraphicsComponent`, `MusicComponent`, `MovementComponent`, `DialogueComponent` (generic logic with P3D DB/model/screen refs). Stay: concrete `menus/{Battle,Main,Pause}Menu` & `screens/{Dialogue,MenuHUD,PauseMenu,SignContract}Screen`. | `battleActions`, `controllers`, `core`, `data`, `events`, `managers`, `models`, `systems`, `types`, `uiAnimation` | `core`, `events`, `systems`, `types`, `views` | **H** |
| **Events** | `source/events/{Battle,Camera,Generic,Save,UI}Events.hpp` | **Unsure / Split** | `BattleEvents` stays (P3D). `Camera/Save/UI/GenericEvents` are Aegis 1 ETL message structs (`ae::SystemRouter` + `EventID`), which Aegis 2 (EnTT + free-function systems) does not use. | `battleActions`, `components`, `core`, `types` | `battleActions`, `components`, `systems`, `views` | **H** |
| **Views** | `source/views/{BaseView, EnvironmentView, *View}.{hpp,cpp}` | **Stay** | All 9 concrete views and `EnvironmentView` are strictly P3D scenes. `BaseView` is a tiny P3D `ViewState` loop wrapper that is superseded by Aegis 2's `loadScene`/`unloadScene` lifecycle. | Almost all modules | `main.cpp` | **L** |
| **Battle Actions & RPG Data** | `source/battleActions/**` (53 files) | **Stay** | Persona 3 combat rules, Personas, Skills, Armours, Weapons, Enemies, Party, `BattleCalcs`. | `core`, `events`, `managers` | `components`, `events`, `systems`, `views`, `main.cpp` | **L** |
| **Game Data Tables** | `source/data/{audioDb, environmentDb, spriteDb}.{hpp,cpp}` | **Stay** | Game-specific asset registries (`MASS_DESTRUCTION`, `IWATODAI_DORM`, `MoonSprite`, etc.). Only generic descriptor structs (e.g., `EnvironmentDbEntry` shape) should be decoupled into engine types. | `core`, `types` | `components`, `demo`, `environment`, `systems`, `types`, `views` | **L** |
| **Game Content & Entry** | `source/demo/*`, `source/dialogue/*`, `source/maps/*`, `source/models/*`, `source/main.cpp` | **Stay** | Hardcoded/generated P3D dialogue scripts, map collision headers, `makoto.hpp`, and P3D boot/main loop. | `battleActions`, `controllers`, `core`, `data`, `types`, `views` | `components`, `views` | **L** |
| **Asset Pipeline & Tools** | `tools/converters/*`, `tools/plugins/blender/*`, `tools/build_asset.py` | **Unsure** | Converters (`glb2anim_model`, `obj2environment`, `mp32qoa`, `video2vid`, etc.) and Blender plugins produce the exact binary formats consumed by `RenderManager`, `Environment`, `AudioManager`, and `VideoController` — reusable by any Aegis 2 game, but currently wired into P3D's `cmake/Assets.cmake`. | Python packages (`tools/requirements.txt`) | `cmake/Assets.cmake` | **L** |

---

## 2. Split Systems (Exact Separation Boundaries)

### 2.1 `source/core/`
- **Migrate to `aegis-engine/source/core/`:**
  - `geometry.hpp` (no edits beyond includes/namespace)
  - `keyboard.{hpp,cpp}` (generic NDS touchscreen keyboard)
  - `timer.{hpp,cpp}` (generic frame timer)
  - `logger.{hpp,cpp}` — **minimal decoupling:** remove `#include "core/globals.hpp"`; inject `fatBasePath` via `Logger::init(std::string_view basePath)` (or setter) and pass/supply frame counter via a callback or `setFrameSource(const volatile int32_t*)` so logger logic stays untouched.
- **Stay in `persona-3-dual/source/core/`:**
  - `globals.{hpp,cpp}` (P3D game state: `saveData`, `nextView`, `gameVersion`, `player`)
  - `routerIDs.hpp` (P3D Aegis 1 router IDs; removed/adapted in Phase 4)

### 2.2 `source/types/`
- **Migrate unchanged (generic PODs):**
  - `AnimationTypes.hpp`, `CameraTypes.hpp`, `EnvironmentTypes.hpp`, `ModelTypes.hpp`, `MovementTypes.hpp`, `RenderTypes.hpp`, `TextTypes.hpp`
- **Migrate with minimal decoupling:**
  - `AudioTypes.hpp`: Move `qoaplay_desc` and generic SFX handle/ID type (`using SFXId = int;` or `mm_word`) to engine; keep P3D's `SFX` enum (`SFX_CANCEL`, `SFX_MENU`, `SFX_SELECT` from `"soundbank.h"`) in `persona-3-dual`.
  - `GraphicsTypes.hpp`: Move generic sprite/graphic asset metadata structs to engine; remove `#include "data/spriteDb.hpp"` by accepting a generic descriptor/path struct instead of `SpriteType`.
  - `DialogueTypes.hpp`: Keep only generic dialogue data structs if `DialogueComponent` migrates; otherwise keep in `persona-3-dual` (see Open Question #4).
- **Stay in `persona-3-dual/source/types/`:**
  - `StateTypes.hpp` (P3D `ViewState` enum)
  - `SaveTypes.hpp` (P3D `Save` struct with `firstName`/`lastName`)
  - `UITypes.hpp` (P3D `UIScreen`/`UIMenu` types tied to `ViewState`; engine already has `source/types/uiTypes.hpp`)
  - `aeTypes.hpp` (Aegis 1 `EventID` and `ComponentType` enums; replaced by EnTT types in Phase 4)

### 2.3 `source/controllers/`
- **Migrate unchanged:** `AnimationController.{hpp,cpp}`
- **Migrate with minimal decoupling:** `VideoController.{hpp,cpp}`
  - Replace `ViewState` return type with a generic `bool` / `VideoPlaybackState` enum (e.g., `Playing`, `Finished`, `Cancelled`) so the caller (`VideoView`) maps completion to its own `ViewState`.
  - Pass `fatBasePath`, frame counter, and audio hook as constructor/init parameters instead of reading `core/globals.hpp`.

### 2.4 `source/systems/`
- **Migrate:**
  - `TextLayout.hpp` (pure, host-testable — migrate along with `tests/source/test_text_layout.cpp`!)
  - `TextSystem.{hpp,cpp}` (drop `ae::System`/`routerIDs.hpp` inheritance via thin adapter or standalone service; keep all rendering/pagination/wrapping methods intact)
  - `CameraSystem.{hpp,cpp}` (replace `systemKeysHeld` global read with an input parameter / EnTT `Components::Input*` or `u32 keysHeld` argument; see Conflict #1 on `ae::SystemRouter` vs EnTT)
- **Borderline (see Open Questions):**
  - `SaveSystem.{hpp,cpp}`: Only 124 LOC. Either migrate a generic `readBlob/writeBlob` (or templated `readSave<T>/writeSave<T>`) helper and keep P3D's `Save` schema in the game repo, or leave `SaveSystem` in `persona-3-dual` (since `IOManager` already provides the generic file I/O).
  - `UISystem.{hpp,cpp}`: Heavily coupled to P3D menus/screens (`BattleMenu`, `MainMenu`, `PauseMenu`, `DialogueScreen`, `MenuHUDScreen`), `SFX_*`, and `ViewState`, AND overlaps with Aegis 2's existing `source/ui/`. **Recommendation:** Keep P3D's `UISystem` in `persona-3-dual` for Phase 2; migrate generic low-level UI rendering (`UIManager` + `uiAnimation`) into Aegis 2 and bridge/unify with Aegis 2's `source/ui/` in Phase 4.
- **Stay:** `BattleSystem.{hpp,cpp}`

### 2.5 `source/components/`
- **Migrate (generic data/behavior, wrapped as EnTT components or thin Aegis 2 structs):**
  - Pure generic: `ModelComponent`, `SFXComponent`, `TextComponent`, `UIAnimationComponent`
  - Decoupled generic:
    - `GraphicsComponent` — replace `SpriteType` lookup (`data/spriteDb.hpp`) with a generic `SpriteDescriptor` struct passed in by the caller.
    - `MusicComponent` — replace `data/audioDb.hpp` lookup & `fatBasePath` global with a generic audio path + loop descriptor.
    - `MovementComponent` — remove `#include "models/makoto.hpp"` (accept animation indices via config struct instead of Makoto constants) and pass `keysHeld` + `enableAnim` instead of reading `globals.hpp`.
- **Borderline / Stay:**
  - `DialogueComponent`: Tightly coupled to `DialogueScreen` (P3D UI) and `globals.hpp`. **Recommendation:** Stay in `persona-3-dual` unless you want a generic engine dialogue runner decoupled from `DialogueScreen`.
  - `menus/UIMenu` & `screens/UIScreen`: Virtual base classes from Aegis 1 UI pattern; conflict directly with Aegis 2's non-virtual `etl::variant` UI (`ECS_UI_STANDARDS.md §4`). **Recommendation:** Stay in `persona-3-dual` (or adapt in Phase 4).
  - Concrete menus & screens (`BattleMenu`, `MainMenu`, `PauseMenu`, `DialogueScreen`, `MenuHUDScreen`, `PauseMenuScreen`, `SignContractScreen`): **Stay** in `persona-3-dual`.

### 2.6 `source/events/`
- **Stay:** `BattleEvents.hpp`, `GenericEvents.hpp` (uses `ViewState`).
- **Retire / Adapter-only:** `CameraEvents.hpp`, `SaveEvents.hpp`, `UIEvents.hpp` — these are Aegis 1 ETL message payloads. In Aegis 2 (EnTT), systems mutate components or expose direct methods/context calls rather than using `ae::SystemRouter`. See Conflict #1.

---

## 3. Migration Order (Dependency-Sorted Batches, Leaf-First)

> Each system gets its own commit in `aegis-engine` after building cleanly. Parallel agents can execute independent items within the same batch.

### Batch 0 — Engine Prerequisites & Dependencies
1. **Add `p3d-qoa` submodule** to `aegis-engine/libs/p3d-qoa` (required by `AudioTypes` and `AudioManager`).
2. **Decide & establish Aegis 2 Manager/Service pattern** (thin `registry.ctx()` registration or lightweight `ae::Singleton` adapter — see Conflict #1).

### Batch 1 — Pure Leaf Utilities & Generic Types (No internal dependencies; parallelizable)
1. `source/core/geometry.hpp`
2. `source/core/timer.{hpp,cpp}`
3. `source/core/keyboard.{hpp,cpp}`
4. `source/types/{Animation,Camera,Environment,Model,Movement,Render,Text}Types.hpp`
5. `source/systems/TextLayout.hpp` (+ migrate `test_text_layout.cpp` to `aegis-engine/source/tests/` for host test coverage!)

### Batch 2 — Core Logging & Base Hardware Managers (Depend on Batch 1; parallelizable)
1. `source/core/logger.{hpp,cpp}` (decoupled from `globals.hpp`)
2. `source/managers/MathManager.{hpp,cpp}`
3. `source/managers/IOManager.{hpp,cpp}`
4. `source/types/AudioTypes.hpp` (decoupled from `soundbank.h`) + `source/managers/AudioManager.{hpp,cpp}` (decoupled from `globals.hpp` & `soundbank.h`)

### Batch 3 — Graphics, Rendering, Text & UI Low-Level Managers (Depend on Batch 1–2; parallelizable)
1. `source/managers/RenderManager.{hpp,cpp}`
2. `source/managers/TextManager.{hpp,cpp}`
3. `source/managers/UIManager.{hpp,cpp}`
4. `source/uiAnimation/*.hpp` (depends on `geometry.hpp` + `MathManager`)
5. `source/types/GraphicsTypes.hpp` (decoupled from `spriteDb.hpp`)

### Batch 4 — Controllers & Environment Renderer (Depend on Batch 1–3; parallelizable)
1. `source/controllers/AnimationController.{hpp,cpp}`
2. `source/controllers/VideoController.{hpp,cpp}` (decoupled from `ViewState` & `globals.hpp`)
3. `source/environment/Environment.{hpp,cpp}` (decoupled from `environmentDb.hpp` & `globals.hpp`)

### Batch 5 — Engine Systems (Depend on Batch 1–4; parallelizable)
1. `source/systems/TextSystem.{hpp,cpp}`
2. `source/systems/CameraSystem.{hpp,cpp}` (adapted to Aegis 2 ECS/API per Conflict #1)
3. *(Optional, pending Open Question #3)* Generic `SaveSystem` helper

### Batch 6 — Generic ECS Components (Depend on Batch 1–5; parallelizable)
1. `ModelComponent.{hpp,cpp}`
2. `TextComponent.{hpp,cpp}`
3. `SFXComponent.{hpp,cpp}`
4. `MusicComponent.{hpp,cpp}` (decoupled from `audioDb.hpp` & `globals.hpp`)
5. `GraphicsComponent.{hpp,cpp}` (decoupled from `spriteDb.hpp`)
6. `UIAnimationComponent.{hpp,cpp}`
7. `MovementComponent.{hpp,cpp}` (decoupled from `models/makoto.hpp` & `globals.hpp`)

---

## 4. Conflict Report (Clashes with Existing Aegis Engine 2 Code)

### Conflict 1: Aegis 1 OOP/Router Architecture (`ae::Manager`, `ae::System`, `ae::Component`, `ae::Singleton`) vs. Aegis 2 EnTT ECS
- **Where:** All 6 `managers/*`, all `systems/*`, and all `components/*` in `persona-3-dual` inherit from Aegis 1 base classes (`<aegis/manager.hpp>`, `<aegis/system.hpp>`, `<aegis/component.hpp>`) which **do not exist** in Aegis 2.
- **Minimal-diff recommendation:**
  - **Managers:** Drop `: public ae::Manager, public ae::Singleton<T>` inheritance (or provide a tiny 10-line `ae::Singleton` / `registry.ctx()` helper in Aegis 2) so all existing manager methods stay 100% verbatim. Storing manager instances in `registry.ctx()` (or keeping `getInstance()` during transition) avoids rewriting every call site in Phase 2 while staying EnTT-idiomatic.
  - **Systems (`TextSystem`, `CameraSystem`):** Keep the existing class/logic verbatim, strip the Aegis 1 `ae::System` / `ae::SystemRouter` base class, expose direct methods (`configure()`, `setMode()`, `setPath()`, `update()`), and add a thin free-function wrapper `cameraSystem(entt::registry&)` per `ECS_UI_STANDARDS.md §3.5`.
  - **Components:** Strip `: public ae::Component` virtual inheritance (which also removes vtable overhead and aligns with `-fno-rtti`) so the existing structs can be emplaced directly into `entt::registry`.

### Conflict 2: UI Architecture & Naming Collision (`UITypes.hpp` vs `uiTypes.hpp`, `UISystem`/`UIMenu`/`UIScreen` vs Aegis 2 `source/ui/`)
- **Where:**
  - `aegis-engine` already has `source/types/uiTypes.hpp` and `source/ui/{ui.hpp, uiDetail.hpp, ui.cpp, widgets.cpp, mainMenu.cpp}` using zero-allocation `etl::variant` static dispatch (`UIWidget`, `UIWidgetTree`).
  - `persona-3-dual` has `source/types/UITypes.hpp`, `source/managers/UIManager`, `source/systems/UISystem`, and virtual `UIMenu`/`UIScreen` hierarchies.
  - Note: macOS has a case-insensitive filesystem by default, so `UITypes.hpp` and `uiTypes.hpp` **will collide** if placed in `source/types/`!
- **Recommendation:**
  - Migrate `UIManager` (low-level NDS 2D/BG/OAM UI hardware manager) and `uiAnimation/` (generic tweening) into Aegis 2 — these complement Aegis 2's `source/ui/` (which currently only prints via `printf`).
  - Keep `persona-3-dual`'s `UITypes.hpp`, `UISystem`, `UIMenu`, and `UIScreen` in `persona-3-dual` during Phase 2. In Phase 4, refactor `persona-3-dual`'s UI screens/menus to follow `ECS_UI_STANDARDS.md §4` (or keep a thin adapter if full conversion is out of scope).

### Conflict 3: Render System Overlap (`RenderManager` vs Aegis 2 `renderSystem`)
- **Where:** `aegis-engine/source/systems/systems.cpp:16-67, 91-110` already has a minimal `renderSystem(entt::registry&)` that applies FlatBuffers `GraphicsData` (`videoSetMode`, `vramSetBankA..I`, `setBrightness`, `consoleDemoInit`, `swiWaitForVBlank`). `persona-3-dual` has `RenderManager` (3D GL view init, texture upload, MDL3 display-list rendering, billboards).
- **Recommendation:** No real conflict — they are complementary! Keep `renderSystem` for scene/VRAM mode setup and VBlank, and migrate `RenderManager` alongside it for 3D GL / texture / model rendering.

### Conflict 4: Input Handling (`globals.hpp` `systemKeysDown`/`systemKeysHeld` vs Aegis 2 `inputSystem`)
- **Where:** `aegis-engine/source/systems/systems.cpp:112-125` has `inputSystem(entt::registry&)` calling `scanKeys()` + `keysDown()` only (no `keysHeld()` yet). `persona-3-dual`'s `CameraSystem` and `MovementComponent` read global `systemKeysHeld`.
- **Recommendation:** Extend Aegis 2's `inputSystem` (or pass `u32 keysHeld` into `CameraSystem`/`MovementComponent` via a thin parameter) without breaking existing `Components::Input*` tests.

### Conflict 5: Build & Portability (`AE_BUILD_NDS=OFF` Host Tests vs `<nds.h>` / `p3d-qoa`)
- **Where:** `aegis-engine` builds both NDS ROM (`AE_BUILD_NDS=ON`) and host GoogleTests (`AE_BUILD_TESTS=ON`, no `<nds.h>`). Most migrated managers/controllers include `<nds.h>` or `<maxmod9.h>` and `std::string`.
- **Recommendation:**
  - Keep NDS-dependent `.cpp` files only in the `aegis_engine` NDS target (matching `ECS_UI_STANDARDS.md §6.1`).
  - Add platform-independent headers/sources (`geometry.hpp`, `TextLayout.hpp`, `uiAnimation/*`, etc.) to `aegis_engine_test` for host unit tests.
  - Note: `aegis-engine` currently has `aegis_engine_lib` as an `INTERFACE` library whose `.cpp` files are listed directly on `add_executable(aegis_engine ...)`. For `persona-3-dual` to consume `aegis-engine` as a library in Phase 4, `aegis-engine` will need a reusable static library target (e.g. `aegis_engine_nds` or compiling engine `.cpp` files into `aegis_engine_lib` as `STATIC` when consumed as a subproject).

### Conflict 6: Naming & Formatting Style (`PascalCase` filenames vs Aegis 2 `camelCase` filenames)
- **Where:** `persona-3-dual` uses `PascalCase` filenames (`RenderManager.hpp`, `CameraSystem.hpp`, `UIAnimator.hpp`), whereas `aegis-engine` uses `camelCase` (`ndsTypes.hpp`, `uiTypes.hpp`, `exampleTest.cpp`) and enforces `.clang-format`.
- **Recommendation:** Per Global Rule #1 (Minimal-diff: do not rename for style or reformat), preserve existing filenames and formatting during migration unless you explicitly want filenames normalized to `camelCase`.

---

## 5. Open Questions for Sign-Off 🛑

1. **Manager & System Adaptation Pattern (Conflict #1):** For migrated managers (`RenderManager`, `AudioManager`, `IOManager`, `MathManager`, `TextManager`, `UIManager`) and systems (`CameraSystem`, `TextSystem`), do you prefer:
   - **(A) Thin `registry.ctx()` / EnTT integration** (store manager instances in `registry.ctx()` and wrap systems as `void fooSystem(entt::registry&)` free functions, matching `ECS_UI_STANDARDS.md`), OR
   - **(B) Preserve `getInstance()` singletons** in Aegis 2 for now (minimal diff for call sites) and wrap only ECS-facing systems as free functions?
2. **`p3d-qoa` Dependency:** Should we add `libs/p3d-qoa` as a git submodule inside `aegis-engine` so `AudioManager` owns QOA playback natively?
3. **Borderline Systems — `SaveSystem` & `DialogueComponent`:**
   - **`SaveSystem`:** Migrate a generic templated/blob save helper to Aegis 2, or leave `SaveSystem` in `persona-3-dual` (since `IOManager` already covers generic file I/O)?
   - **`DialogueComponent`:** Leave in `persona-3-dual` (coupled to `DialogueScreen`), or decouple and migrate?
4. **Asset Converters & Blender Plugins (`tools/`):** Should `tools/converters/*` and `tools/plugins/blender/*` stay in `persona-3-dual` for this migration, or also move to `aegis-engine`?
5. **Filenames & Formatting (Conflict #6):** Keep `persona-3-dual`'s original `PascalCase` filenames (strictest minimal-diff), or rename to Aegis 2's `camelCase` convention when moving?
6. **Engine Library Target for Phase 4:** Should we expose a `STATIC` library target (or attach engine `.cpp` sources to `aegis::engine`) in `aegis-engine/CMakeLists.txt` so `persona-3-dual` links against `aegis::engine` cleanly in Phase 4 without compiling `aegis-engine/source/main.cpp`?
