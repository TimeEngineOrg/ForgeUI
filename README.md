# ForgeUI

> **Flex-Oriented Real-time Graphical Engine for User Interfaces**  
> A lightweight, data-oriented, immediate-mode C++20 GUI library engineered for real-time creative tools, workstation applications, simulation software, and game engines.

[![CI](https://github.com/TimeEngineOrg/ForgeUI/actions/workflows/ci.yml/badge.svg)](https://github.com/TimeEngineOrg/ForgeUI/actions)
![C++20](https://img.shields.io/badge/c%2B%2B-20-blue.svg)
[![License](https://img.shields.io/badge/license-MIT-green.svg)](LICENSE)
![Zero-Heap Hot-Path](https://img.shields.io/badge/hot--path%20heap-0%20bytes-orange.svg)

---

![ForgeUI Hardware OpenGL Demo](docs/images/forge_showcase.png)

| Reactive Audio Tab | Preset Profiles & Docking |
| :---: | :---: |
| ![ForgeUI Reactive Audio Tab](docs/images/forge_tab_audio.png) | ![ForgeUI Presets Tab](docs/images/forge_tab_dropdown.png) |
| Simulation Dynamics Tab | Standalone Widgets View |
| ![ForgeUI Simulation Dynamics Tab](docs/images/forge_tab_dynamics.png) | ![ForgeUI Standalone Widgets View](docs/images/forge_tab_widgets.png) |

### Built-In Dark Themes (Zero Extra Cost)

`ForgeTheme::Dark()` and `ForgeTheme::Glass()` default to **Obsidian Indigo** (`#0B0F19`, `#111827`, `#5E6AD2`). Also included: `DeepCanvasSky()`, `CarbonCoral()`, `MonochromeSlate()`, `Light()`, and `Cyberpunk()`. Mix themes per panel or per widget with `forge::PushTheme(...)` and `forge::PopTheme()` or pass a custom `Forge*Style` struct directly.

Preview all four dark presets side by side inside `ForgeWindowedDemo` via the top toolbar **Themes** button (`--view=themes`).

### Designer Ergonomics, Window Controls, and Multi-Viewport (`v0.1.1`)

- **8-way window resizing, optional flags, collapse toggle, and auto-scrollbar** in `BeginWindow` and `EndWindow`: trailing `ForgeWindowFlags` (`None`, `NoClose`, `NoCollapse`, `NoResize`), four edges and four corners with anchored opposite edges, theme-configured `windowHeaderHeight`, `windowMinWidth`, `windowMinHeight`, and `scrollWheelStep`, collapse button preserving expanded height, dynamic right-to-left header packing, active border highlight, clipped titles and bodies, `TabBar` width fitting and left-alignment on overflow, and a zero-heap vertical scrollbar with wheel input, draggable thumb, track-click jump, and dynamic `contentW` reservation.
- **Full ImGui/UE5-style docking and closeable tabs**: Per-context `DockSpace(..., origin)` targeting (`ForgeContext::GetActiveDockSpaceId`), collision-free node ID allocation across all 16 viewports, theme-configured docking metrics (`dockTabBarHeight`, `dockEdgeDropRatio`, `dockCompassBtnSize`, `dockCompassOffset`, `dockDragThreshold`), header/tab-bar drop-to-dock merging (`HitTestDockDropZone`), edge-band drop zones, directional vector icons on all 5 opaque compass buttons (`DrawDockCompassForRect`), floating-window-to-floating-window docking (`RegisterFloatingWindow`, `FindFloatingWindowDropTarget`, `DockFloatingWindowOnto`), drag-to-reorder tabs (`ReorderDockNodeTab`), per-tab mixed `NoClose` (`SetDockWindowFlags` / `GetDockWindowFlags`), safe re-docking (rejects self-splits and collapses empty ancestors), drag-to-undock, closeable tab strips (`DrawDockNodeTabBar`), `F5` layout reset, and `F6` window reopen.
- **Nested relative UI scaling (`PushScale`, `PopScale`)**: Fixed-capacity scale stack (`effectiveScale = parentScale * localScale`, clamped to `[0.25f, 4.0f]`) wired across `Button`, `Label`, `SliderFloat`, `Checkbox`, `TextInput`, `Dropdown`, and `TabBar`.
- **Multi-viewport docking (`ForgeViewportCoordinator`)**:
  - **Mid-drag tear-off**: Dragging a title bar or docked tab more than 16 px beyond the viewport edge spawns a frameless floating OS window (`decorated = false`, `topMost = true`, optional `ForgeViewportDesc::resizable`) while the primary button remains held, locked to global cursor coordinates.
  - **Header, edge-band, and compass re-dock**: Detached windows remain floating above the main window and across monitors until released over a target viewport compass button, header/tab strip, or edge band.
  - **Per-viewport `DockSpace` and frameless chrome**: Each secondary viewport runs an isolated root `DockSpace`, 8-way edge and corner resizing (respecting `NoResize` and `ForgeViewportDesc::resizable`), per-window OS cursor sync, thin auto-scrollbars, single-panel collapse/minimize toggle (respecting `NoCollapse`) or shared draggable/reorderable tab strip with mixed per-tab `NoClose`. Empty secondary OS windows are destroyed automatically.
  - **Platform separation**: `ForgeViewportCoordinator` lives in `ForgeUI.lib` with no OS, GLFW, or Win32 headers, paired with `ForgeViewportManager` (`include/ForgeUI/Render/ForgeViewportManager.h`) and header-only `ForgeViewportBackend_GLFW` (`include/ForgeUI/Platform/ForgeViewport_GLFW.h`, with configurable `minCollapsedHeight`).
- **Theme-driven widgets & UI polish**: Removed remaining `HexRGBA` and `FromHex` color literals in `src/Widgets/`. Added luminance-aware `ContrastInk()` and `ThemeShadow()` for dark and light theme polarity, aligned `LabelLeft` slider track columns, lifted unchecked default checkbox borders for visibility on dark themes, matched checkbox hitbox width to text offset, deferred theme switching outside `PushTheme`/`PopTheme` scopes, and preserved accent hover/active fill on active theme buttons.
- **Splitters, tables, and INI persistence**: Zero-heap `Splitter`, draggable `BeginTable` column dividers, and `SaveIniSettingsToDisk` and `LoadIniSettingsFromDisk` (`Node=`, `Win=`, `WinRect=`, `WinCollapsed=`, `Viewport=`, `WinViewport=`, `Table=`).
- **Widget controls and diagnostics**: `TextInput` click-to-place caret with `Left`, `Right`, `Backspace`, and `Delete`; `InputTextMultiline` caret; `SliderFloat` `Ctrl+Click` numeric entry; `DrawLayoutDebugOverlay` (`F3` in demo).
- **Verification**: **92 of 92** `ForgeCoreTests` passing; 0 steady-state heap allocations across all 10 benchmark workloads and the 100k stress test (`3.974 ms` single-core layout at `25.16M` elements per second); no platform symbol leaks in `ForgeUI.lib`.

| Docking Compass Icons & Header Drop Highlight | Shared Tab Bar (Mixed Per-Tab `NoClose`) |
| :---: | :---: |
| ![ForgeUI Docking Compass Icons](docs/images/forge_dock_compass.png) | ![ForgeUI Shared Docked Tab Bar](docs/images/forge_dock_tabs.png) |

![ForgeUI Built-In Themes Showcase](docs/images/themes_showcase.png)

### Visual Comparison (ForgeUI vs Dear ImGui v1.91.8)

![ForgeUI vs Dear ImGui v1.91.8](docs/images/comparison_forgeui_vs_imgui.png)

#### Radial Menu (8-Slice Analytical SDF Wheel)
Interactive view in `ForgeWindowedDemo`: top toolbar **Radial** (`--view=radial`, hover or keys `1`-`8`).
![Radial Menu Comparison](docs/images/comparison_radial_menu.png)

#### Gameplay HUD (Compass, Minimap, Vitals, Cooldowns)
Interactive view in `ForgeWindowedDemo`: top toolbar **HUD** (`--view=hud`, keys `Q`, `E`, `R`).
![Gameplay HUD Comparison](docs/images/comparison_gameplay_hud.png)

#### In-Game Settings Menu (`LabelLeft` Slider Layout)
Interactive view in `ForgeWindowedDemo`: top toolbar **Settings** (`--view=settings`).
![Settings Menu Comparison](docs/images/comparison_settings_menu.png)

| Workload (`1280×720`, OpenGL 3.3 Core, Intel UHD 770) | ForgeUI | Dear ImGui v1.91.8 | Delta |
| :--- | :--- | :--- | :--- |
| **Showcase 2-Window UI (Dynamic)** | `0.188 ms` CPU / `1.175 ms` GPU / `3 DC` / `0.28 MiB` RAM | `0.247 ms` CPU / `0.381 ms` GPU / `9 DC` / `0.40 MiB` RAM | **`1.32×` CPU, `3 vs 9 DC`, `1.43×` less RAM, `1.12×` smaller buf** |
| **Static Showcase UI (Retained Cache)** | `0.120 ms` CPU / `0.770 ms` GPU / `3 DC` / `0.28 MiB` RAM | `0.198 ms` CPU / `0.443 ms` GPU / `9 DC` / `0.40 MiB` RAM | **`1.65×` CPU, `3 vs 9 DC`, `1.43×` less RAM** |
| **10,000 Rounded Cards + Borders** | `0.547 ms` CPU / `0.688 ms` GPU / `1 DC` / `2.45 MiB` RAM | `4.441 ms` CPU / `4.205 ms` GPU / `7 DC` / `13.11 MiB` (`18.00` peak) | **`8.12×` CPU, `6.11×` GPU, `7.86×` smaller buf, `5.35×` less RAM** |
| **50,000 Buttons (Scrolled/Clipped)** | `1.081 ms` CPU / `0.255 ms` GPU / `2 DC` / `2.45 MiB` RAM | `2.074 ms` CPU / `0.276 ms` GPU / `2 DC` / `13.13 MiB` (`18.00` peak) | **`1.92×` CPU, `1.08×` GPU, `5.36×` less RAM** |
| **50,000 Buttons (Raw Unclipped)** | `2.352 ms` CPU / `1.384 ms` GPU / `4 DC` / `9.14 MiB` RAM | `4.545 ms` CPU / `5.213 ms` GPU / `7 DC` / `13.13 MiB` (`18.00` peak) | **`1.93×` CPU, `3.77×` GPU, `1.57×` smaller buf, `1.44×` less RAM** |
| **100,000 Stress Quads** | `4.724 ms` CPU / `2.024 ms` GPU / `7 DC` / `17.89 MiB` RAM | `8.899 ms` CPU / `10.324 ms` GPU / `13 DC` / `29.03 MiB` (`40.01` peak) | **`1.88×` CPU, `5.10×` GPU, `1.57×` smaller buf, `1.62×` less RAM** |
| **D-GUI Persistent SceneBuf (10k cards, 1 dirty)** | `0.143 ms` CPU / `0.866 ms` GPU / `1 DC` / `32 B/f` / `0.34 MiB` | — | **`10,000` cards, `32 B/frame` upload** |
| **Radial Menu (8-Slice Wheel)** | `0.098 ms` CPU / `380` verts / `13.0 KiB` | `0.068 ms` CPU / `1,714` verts / `46.2 KiB` | **`4.5×` fewer verts, `3.6×` smaller buf** |
| **Gameplay HUD** | `0.027 ms` CPU / `612` verts / `20.9 KiB` / `3 DC` | `0.050 ms` CPU / `1,398` verts / `35.2 KiB` / `1 DC` | **`1.85×` faster CPU, `2.28×` fewer verts** |
| **In-Game Settings Menu** | `0.036 ms` CPU / `1,020` verts / `34.9 KiB` / `2 DC` | `0.055 ms` CPU / `1,044` verts / `24.0 KiB` / `2 DC` | **`1.53×` faster CPU, `2 vs 2 DC`** |

---

## ⚡ Key Highlights

ForgeUI bridges the ergonomic simplicity of **Immediate-Mode APIs** with the cache efficiency of **Structure-of-Arrays (SoA) Data-Oriented Design**, delivering sub-microsecond flexbox layout passes with zero hot-path heap churn:

* **Zero Hot-Path Allocations:** All per-frame storage, layout nodes, text strings, and draw lists operate within contiguous, linear bump arenas (`ForgeArena`).
* **Two-Pass Flexbox Solver:** Parallelizable Measure and Arrange passes executing in contiguous cache lines. Full auto-wrap, alignment, flexing, and nesting.
* **Production-Grade OpenGL 3.3+ Backend:**
  * **14-Point GL State Isolation:** Complete state backup and restoration (`BackupGLState()` / `RestoreGLState()`), ensuring game engine viewports, VAO/VBO bindings, blend modes, and depth tests are left completely undisturbed.
  * **Custom Loader Agility:** Full compatibility with any proc loader (`glfwGetProcAddress`, `gladLoadGLLoader`, SDL, or direct `wglGetProcAddress`).
  * **High-DPI / Retina Synchronization:** Automatic framebuffer-to-window scaling for crisp pixel-perfect rendering across multi-monitor setups.
  * **Non-Destructive Viewport Clearing:** Configurable `SetAutoClear(false)` allows seamless overlay rendering on top of complex 3D engine scenes.
* **Single-Draw-Call Unified Uber-Shader:** GLSL 330 core pipeline with per-batch clip-rect UBO, pixel-space anti-aliased SDF rounded rects, analytical drop shadows, inner borders, and median-of-3 RGB MSDF text (supports **1 draw call** in `SingleDrawCall` mode or **3 draw calls** in overlap-aware `SpecializedFastPath` mode on the full showcase UI).
* **Compact Geometry & Memory Layout:** 32-byte aligned vertices (`ForgeDrawVertex`), `uint16_t` indices with `baseVertex` chunking, growable SoA storage (`ForgeStorage`), and **0.17 MiB** initial `ForgeContext` footprint.
* **Dual-Tier Font Architecture:** Ships zero-dependency with an embedded **Inter Regular (SIL OFL-1.1)** `256×256` RGB MSDF atlas (sharp at every DPI), plus an opt-in header-only `ForgeFont_STB.h` runtime TTF/OTF loader.
* **Configurable Label Placement:** User-defined `ForgeLabelPlacement` (`Right`, `Above`, `Left`, `None`) per widget or via `Push/PopLabelPlacement`.
* **Work-Stealing Multithreading:** Lock-free `ForgeJobSystem` with `ParallelFor` and parallel prefix sums for high-throughput vertex and index batching.
* **Complete Editor Widget Suite (`ForgeEditorWidgets.h`):** Disabled stack, `IsItem*` queries, focus control, OS cursor requests, `TextWrapped`, font stack, popups/context menus/tooltips, `RadioButton`, `InvisibleButton`, `ImageButton`, `Selectable`, `ColorButton`, `DragFloat*`/`DragInt`, `InputInt`, `InputTextWithHint`, `InputTextMultiline`, `BeginCombo`/`EndCombo`, `BeginTabBar`/`BeginTabItem`, menus, trees, tables, drag-and-drop, docking, and INI layout persistence — all zero-heap in steady state.
* **Data-Oriented Hybrid HUD Suite (Zero-Heap):** Built directly on ForgeUI's flat arrays and 32-byte vertex pipeline without retained-mode OOP overhead:
  * **Animation Table (`ForgeAnim.h`):** Fixed 512-slot `ForgeID → Vec4` exponential decay & semi-implicit Euler springs with stale-entry eviction.
  * **Spatial Gamepad Navigation (`ForgeNav.h`):** Weighted cone scoring over frame-registered rects, `ForgePlatform_GLFW::OnGamepadButtonsAndAxes`, `IsItemNavFocused()`, and user-defined `ForgeFocusRingMode` (`Auto` / `Manual` / `Off`) styled on `ForgeTheme`.
  * **Static-HUD Draw Cache & Incremental Layout (`ForgeDrawCache.h`):** Dirty/content-hash vertex slice replay (`BeginCachedRegion` / `EndCachedRegion`) with automatic invalidation on resize/font/clip/focus changes, plus `ForgeLayoutEngine::ComputeLayoutIncremental` backed by `ForgeDirtyFlags`.
  * **Game-HUD Primitives:** Single-pass analytical `ForgeShapeType::RadialMask` pie/donut gauges (`AddRadialGauge`), 1-draw-call `AddNineSlice`, and painter-ordered `AddCallback` hooks across all 5 GPU backends + CPU.
  * **Declarative `.forgehud.ini` Blueprints (`ForgeHUDBlueprint.h`):** Zero-dependency INI parser matching ForgeUI's persistence style, `{key}` text interpolation, live `ReloadIfChanged()` hot reload, and opt-in `cache = true` regions.
* **Differential GPU-Resident UI (D-GUI) Architecture:**
  * **Specialized Fast-Path Shaders (`ForgeBatchingMode`):** Toggle between `SingleDrawCall` (1 DC unified uber-shader) and `SpecializedFastPath` (`SDF_Shapes`, `MSDF_Text`, `Textured_Quad`, `Unified`) across all 5 GPU backends.
  * **Reactive Signal Table & Idle Frame-Skip (`ForgeSignal.h`):** Fixed 1,024-slot zero-heap epoch table with `BeginSignalRegion`, `HasPendingFrameWork()`, and `MarkFramePresented()` for true 0% idle CPU in tools.
  * **Persistent 32 B/Primitive GPU Scene Buffer (`ForgeSceneBuffer.h`):** Instanced `ForgeGpuPrimitive` (`4.375×` smaller than 140 B quads, 0 index buffer) with sorted dirty-range coalescing (`glBufferSubData` / DX11 `UpdateSubresource` / Metal & Vulkan dirty copies) — updating 1 card out of 10,000 uploads **32 bytes/frame** in **0.038 ms CPU**.
  * **GPU Closed-Form Animation Slots (`ForgeGpuAnim.h`):** 256-slot (`12 KiB`) `AnimBlock` UBO/cbuffer evaluating `Linear`, `EaseOutCubic`, `ExpDecay`, and `CritDampedSpring` directly in the vertex shader with automatic idle sleep.
  * **Unicode Dynamic LRU MSDF Atlas & Opt-In Semantics (`ForgeSemantics.h`):** UTF-8 decoding + 1,024-slot LRU non-ASCII glyph cache + `IForgeTextShaper` hook, plus an opt-in AccessKit-style semantics sidecar (**0 bytes** when disabled in game builds).
* **Modular Multi-Backend Architecture:** Native single-draw-call unified uber-shader backends for **DirectX 11**, **Metal**, **OpenGL 3.3+**, **OpenGL ES 3.0**, and **Vulkan** (plus headless **CPU** and **Null** backends), plus opt-in `FORGE_ENABLE_MULTI_VIEWPORT` host contract.

---

## 🖥️ Platform & Backend Support

Each platform compiles only its default backend unless explicitly overridden, verified in CI with binary dependency leak checks (`dumpbin`, `otool -L`, `ldd`).

| Platform | Default Backend | CMake Option | Status |
| :--- | :--- | :--- | :--- |
| **Windows** | **DirectX 11** (`vs_5_0`/`ps_5_0`) | `FORGE_ENABLE_DX11=ON` (default) | Verified (CI + `±1/255` GL parity) |
| **macOS** | **Metal only** (MSL, ARC) | `FORGE_ENABLE_METAL=ON` (enforced) | Verified (CI, rejects OpenGL/GLES/DX11/Vulkan) |
| **Linux** | **OpenGL 3.3 Core** | `FORGE_ENABLE_OPENGL=ON` (default) | Verified (CI GCC & Clang) |
| **Mobile / Embedded** | **OpenGL ES 3.0** (`#version 300 es`) | `FORGE_ENABLE_GLES=ON` (opt-in) | Verified (shader parity `99.93%` exact) |
| **Cross-Platform** | **Vulkan** (`#version 450`, SPIR-V) | `FORGE_ENABLE_VULKAN=ON` (opt-in; `FORGE_VULKAN_USE_VOLK=ON` for SDK-free builds) | Implemented (`volk` or system SDK) |
| **Headless / Tests** | **CPU** & **Null** | Always available | Verified (CI) |

---

## 🚀 Interactive Windowed Demo

Run the fully interactive hardware-accelerated OpenGL 3.3 demo (pictured above), featuring real-time audio equalizers, 3D viewport controls, High-DPI scaling, and live GPU telemetry:

### Windows (Command Prompt / PowerShell)
```cmd
scripts\run_windowed_demo.bat
```

### Linux / macOS (Bash)
```bash
./scripts/run_windowed_demo.sh
```

### Interactive Keybinds and Demo Controls
* **Top toolbar:** Switch live themes (`Obsidian`, `Slate`, `Sky`, `Coral`, `Light`, `Cyber`), UI scale (`0.85x`, `1.0x`, `1.25x`), full views (`Studio`, `Widgets`, `Themes`, `Radial`, `HUD`, `Settings`), detach or reattach either panel in `Studio` (`Cfg Pop`, `VP Pop`), and trigger shortcut actions.
* **Views:**
  * `Studio`: Dockable two-window editor showcase with `Controls`, `Audio`, `Dynamics`, and `Presets` (splitter preview plus `.ini` save and load) tabs.
  * `Widgets`: Two-column standalone gallery for `InputTextWithHint`, `InputTextMultiline`, `DragFloat`, `DragFloat2`, `DragInt`, `BeginCombo`, slider layouts, `Popup`, `Tooltip`, centered `ModalDialog`, `PushTheme` override, `ColorButton`, drag-and-drop, and `BeginScrollViewStyled`.
  * `Themes`: Live 2×2 grid rendering `Obsidian Indigo (Default)`, `Monochrome Slate`, `Deep Canvas Sky`, and `Carbon Coral` simultaneously via `PushTheme` and `PopTheme`, with `Use Theme` buttons.
  * `Radial`: Full-viewport interactive 8-slice SDF radial wheel (hover cursor or press `1`-`8`).
  * `HUD`: Full-viewport gameplay HUD with compass, objective card, minimap, reticle, vitals, and `Q`, `E`, `R` ability cooldown rings.
  * `Settings`: Full-viewport settings menu with tabs, `LabelLeft` sliders, checkboxes, `Reset Defaults`, and `Apply Changes`.
* **F3:** Toggle layout debug overlay (`DrawLayoutDebugOverlay`) in `Studio` and `Widgets`.
* **F5:** Reset layout (reattach detached OS windows and clear dock state).
* **F6:** Reopen closed and collapsed showcase windows.
* **F7:** Toggle the panel under the cursor between attached and detached states.
* **F8:** Toggle the left configuration panel between attached and detached states.
* **F12:** Save `forge_showcase.tga` and `docs/images/forge_showcase.bmp` (creates parent directory if absent).
* **CLI flags:** `--screenshot`, `--view=studio|widgets|themes|radial|hud|settings`, `--tab=0|1|2|3`, `--open-dropdown`, `--debug-bounds`, `--out=<path>`.

---

## 💻 Quickstart (C++20)

```cpp
#include <ForgeUI/ForgeUI.h>
#include <ForgeUI/Backend/ForgeBackend_OpenGL.h>

forge::ForgeContext context;
forge::ForgeBackend_OpenGL backend;

// 1. Initialize context and backend
forge::SetCurrentContext(&context);
backend.SetCustomLoader((forge::ForgeGLLoaderFunc)glfwGetProcAddress);
backend.Initialize();

// 2. Render loop
while (!glfwWindowShouldClose(window)) {
    context.SetDeltaTime(deltaTime);
    context.BeginFrame();

    // Immediate-mode flexbox layout
    forge::BeginWindow("Engine Viewport Settings", 40.0f, 40.0f, 500.0f, 600.0f);
    
    static float fov = 90.0f;
    static bool wireframe = false;
    
    forge::SliderFloat("Field of View", &fov, 45.0f, 120.0f);
    forge::Checkbox("Wireframe Mode", &wireframe);
    
    if (forge::Button("Reset Defaults")) {
        fov = 90.0f;
        wireframe = false;
    }
    
    forge::EndWindow();

    // 3. Layout resolution & GPU submission
    context.EndFrame();
    backend.RenderDrawList(&context.GetDrawList());
    backend.EndFrame();

    glfwSwapBuffers(window);
}
```

---

## 📊 Benchmarks & Architecture Comparison

### Architectural Comparison

| Feature | Electron / WebViews | Dear ImGui | egui (Rust) | **ForgeUI (C++20)** |
| :--- | :--- | :--- | :--- | :--- |
| **Paradigm** | Retained DOM / HTML | Immediate-mode | Immediate-mode | **Immediate-mode Flexbox** |
| **Memory Footprint** | 150MB – 500MB+ | ~10MB | ~15MB | **< 4MB Contiguous Arena** |
| **Layout Model** | Full CSS Engine | 1-Pass Cursor | Simple Auto-layout | **2-Pass Flexbox (Measure + Arrange)** |
| **Memory Architecture** | Garbage-collected heap | Dynamic heap (`ImVector`) | Rust alloc / Vec | **Zero-Heap Hot-Path (Linear SoA)** |
| **Multithreading** | Main thread / IPC | Single-threaded | Single-threaded | **Work-stealing `ForgeJobSystem`** |
| **Multi-Language Interop** | IPC / Node FFI | C++ only (cimgui wrappers) | Rust-ecosystem centric | **Zero-overhead C-ABI (C++, Rust, Zig, C#)** |
| **Viewport State Isolation** | N/A (separate window) | Manual user wrappers | Native wgpu integration | **14-point automatic state backup & restore** |

---

### Cross-Backend Pixel Parity (Fresh HEAD Capture, `1280×720`)

| Comparison | Mean RGB Diff | Max Diff | Exact (`0`) | Within `±1/255` |
| :--- | :--- | :--- | :--- | :--- |
| **DX11 vs OpenGL 3.3** | `0.1079/255` | `1/255` | `75.51%` | **`100.00%`** |
| **GLES 3.00 vs OpenGL 3.3** | `0.0005/255` | `1/255` | **`99.93%`** | **`100.00%`** |
| **DX11 vs GLES 3.00** | `0.1084/255` | `2/255` | `75.45%` | **`100.00%`** |

*Note: Vulkan supports SDK-free `volk` builds (`FORGE_VULKAN_USE_VOLK=ON`) or the LunarG Vulkan SDK; Metal is macOS-only (verified via GitHub Actions CI).*

### 100,000-Element Stress Test (`ForgeStressTest`, Release)

| Metric | Result |
| :--- | :--- |
| **Initial `ForgeContext` RAM** | `0.17 MiB` |
| **Warmed `ForgeContext` RAM** | `37.19 MiB` |
| **Single-Core Layout (100,001 elements)** | `3.402 ms` (`29.39 M elem/sec`) |
| **Steady-State Allocations** | `0` |
| **Parallel Vertex Generation** | `3.496 ms` (`400,004` verts / `600,006` idx / `8` chunked cmds) |

---

## 🛠️ Building & Running Unit Tests

### Fast Build & Test Scripts

```cmd
:: Windows (MSVC 2022 / Ninja)
scripts\build_and_test.bat

:: Linux / macOS (GCC / Clang)
./scripts/build_and_test.sh
```

### Direct CMake Workflow
```bash
# Uses each platform's default backend (Windows: DX11, macOS: Metal, Linux: OpenGL)
cmake -B build -DCMAKE_BUILD_TYPE=Release -DFORGE_BUILD_TESTS=ON
cmake --build build --config Release --parallel
ctest --test-dir build --output-on-failure

# Optional explicit backend selection (non-macOS)
cmake -B build-gl -DFORGE_ENABLE_OPENGL=ON -DFORGE_ENABLE_DX11=OFF -DFORGE_BUILD_WINDOWED_DEMO=ON
cmake -B build-gles -DFORGE_ENABLE_GLES=ON -DFORGE_ENABLE_OPENGL=OFF -DFORGE_ENABLE_DX11=OFF
cmake -B build-vk -DFORGE_ENABLE_VULKAN=ON -DFORGE_ENABLE_OPENGL=OFF -DFORGE_ENABLE_DX11=OFF
```

The test suite validates memory allocation invariants, dirty tree cascades, incremental layout, flexbox layouts, clipping stacks, widget interactions, editor widgets (popups, menus, trees, tables, docking, persistence), multi-viewport tear-off/compass re-docking/cross-docking/8-way frameless resize/`.ini` round-trip, the hybrid HUD suite (animation table, spatial gamepad nav, draw cache, `RadialMask`/`AddNineSlice`/callbacks, `.forgehud.ini` blueprint loader), the D-GUI architecture (reactive signal epochs, idle frame-skip, persistent 32 B `ForgeSceneBuffer` dirty-slot patching, closed-form `ForgeGpuAnimTable`, Unicode LRU glyph cache, opt-in `ForgeSemantics`), parallel work-stealing job systems, shader profile parity, and backend lifecycle checks (**`86/86` passing** in `ForgeCoreTests`).

For full API usage and integration patterns, see the [User Guide](USER_GUIDE.md).

---

## 🤝 Contributing

We welcome contributions from graphics engineers, tools developers, and systems programmers. Please see our [Contributing Guide](CONTRIBUTING.md) for architectural invariants, zero-heap rules, and PR guidelines.

Community interactions are governed by our [Code of Conduct](CODE_OF_CONDUCT.md). For security vulnerabilities, review our [Security Policy](SECURITY.md).

---

## 📄 License

ForgeUI is licensed under the [MIT License](LICENSE). The embedded default font atlas uses [Inter](https://github.com/rsms/inter) (free & open-source under the SIL Open Font License 1.1).
