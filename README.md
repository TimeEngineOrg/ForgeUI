# ForgeUI

> **Flex-Oriented Real-time Graphical Engine for User Interfaces**  
> A lightweight, data-oriented, immediate-mode C++20 GUI library engineered for real-time creative tools, workstation applications, simulation software, and game engines.

[![CI](https://github.com/TimeEngineOrg/ForgeUI/actions/workflows/ci.yml/badge.svg)](https://github.com/TimeEngineOrg/ForgeUI/actions)
![C++20](https://img.shields.io/badge/c%2B%2B-20-blue.svg)
[![License](https://img.shields.io/badge/license-MIT-green.svg)](LICENSE)
![Zero-Heap Hot-Path](https://img.shields.io/badge/hot--path%20heap-0%20bytes-orange.svg)

---

![ForgeUI Hardware OpenGL Demo](docs/images/forge_showcase.png)

| Reactive Audio Tab | Preset Profiles & Dropdown |
| :---: | :---: |
| ![ForgeUI Reactive Audio Tab](docs/images/forge_tab_audio.png) | ![ForgeUI Dropdown Tab](docs/images/forge_tab_dropdown.png) |

### Built-In Dark Themes (Zero Extra Cost)

`ForgeTheme::Dark()` / `Glass()` defaults to **Obsidian Indigo** (Linear-inspired `#0B0F19` / `#111827` / `#5E6AD2`). Also included: `DeepCanvasSky()`, `CarbonCoral()`, `MonochromeSlate()`, `Light()`, and `Cyberpunk()`. Mix themes per panel or per widget with `forge::PushTheme(...)` / `forge::PopTheme()` or pass a custom `Forge*Style` struct directly:

### Designer Ergonomics, Window Controls & Multi-Viewport (`v0.1.0`)

- **Full 8-way window resizing, collapse/minimize & auto-scrollbar** in `BeginWindow`/`EndWindow` (4 edges + 4 corners with anchored opposite edges, theme-configurable `windowHeaderHeight`/`windowMinWidth`/`windowMinHeight`/`scrollWheelStep`, header collapse `−` / chevron toggle preserving expanded height, close `×` button, active border elevation, `PushClipRect` title & body clipping, narrow `TabBar` fit/left-align polish, and automatic zero-heap vertical scrollbar with wheel scrolling, draggable thumb, track-click jump, and dynamic `contentW` reservation).
- **ImGui-style drag-to-dock & closeable tabs**: Root `DockSpace` targeting (`GetActiveDockSpaceId`), exact 5-button compass hit-testing (`HitTestDockCompass`) in a deferred top-most overlay pass (`QueueDockCompassOverlay` / `FlushDockCompassOverlay`), safe re-docking (no self-splits/runaway trees), `>10px` drag-to-undock, clickable docked tab strip with optional close `×` button (`DrawDockNodeTabBar`), **`F5` Reset Layout**, and **`F6` Reopen All Windows**.
- **Nested Relative UI Scaling (`PushScale` / `PopScale`)**: Zero-heap scale stack (`effectiveScale = parentScale * localScale`, clamped `[0.25f, 4.0f]`) wired across `Button`, `Label`, `SliderFloat`, `Checkbox`, `TextInput`, `Dropdown`, and `TabBar`.
- **Multi-Window / Multi-Monitor Viewports & Per-Monitor DPI**: Zero-heap `ForgeViewportManager` (`include/ForgeUI/Render/ForgeViewportManager.h`) plus header-only `ForgeViewportBackend_GLFW` (`include/ForgeUI/Platform/ForgeViewport_GLFW.h`, configurable via `ForgeViewportGLFWConfig`) spawning shared-GL-context secondary OS windows with independent `ForgeContext` & live `glfwGetWindowContentScale` DPI. Drag floating windows past the edge (or press **`F7`**) to tear off onto another monitor; drag back, click **Dock Back**, close, or press **`F5`** to re-attach.
- **100% Theme-Driven Widgets (Zero Hardcoded Colors)**: Eliminated all remaining hardcoded `HexRGBA` / `FromHex` color literals in `src/Widgets/`; added luminance-aware `ContrastInk()` (for `Checkbox` checkmarks) and `ThemeShadow()` so `ForgeTheme::Light()`, `ObsidianIndigo`, and custom themes render cleanly across every widget.
- **Draggable `Splitter`, Resizable Tables & `.ini` Persistence**: Zero-heap `Splitter` with grip dots, draggable `BeginTable` column dividers, and full `SaveIniSettingsToDisk` / `LoadIniSettingsFromDisk` (`Node=`, `Win=`, `WinRect=`, `WinCollapsed=`, `Table=`).
- **Widget polish & Debug Overlay**: `TextInput` click-to-place caret + Left/Right arrows + Backspace/Delete at caret; `InputTextMultiline` visible caret; `SliderFloat` Ctrl+click direct numeric entry; `DrawLayoutDebugOverlay` (`F3` in demo).
- **Verified**: **83 / 83** OpenGL `ForgeCoreTests` passing; **0 steady-state heap allocations** across all 10 benchmark workloads & 100k stress test (`3.131 ms` single-core layout / `31.94M elems/s`).

![ForgeUI Built-In Themes Showcase](docs/images/themes_showcase.png)

### Visual Comparison (ForgeUI vs Dear ImGui v1.91.8)

![ForgeUI vs Dear ImGui v1.91.8](docs/images/comparison_forgeui_vs_imgui.png)

#### Radial Menu (8-Slice Analytical SDF Wheel)
![Radial Menu Comparison](docs/images/comparison_radial_menu.png)

#### Gameplay HUD (Compass / Minimap / Vitals / Cooldowns)
![Gameplay HUD Comparison](docs/images/comparison_gameplay_hud.png)

#### AAAA In-Game Settings Menu (`LabelLeft` + Slim Track + Circle Thumb)
![Settings Menu Comparison](docs/images/comparison_settings_menu.png)

| Workload (`1280×720`, OpenGL 3.3 Core, Intel UHD 770) | ForgeUI | Dear ImGui v1.91.8 | Delta |
| :--- | :--- | :--- | :--- |
| **Showcase 2-Window UI (Dynamic)** | `0.118 ms` CPU / `0.754 ms` GPU / `3 DC` / `0.28 MiB` RAM | `0.111 ms` CPU / `0.293 ms` GPU / `9 DC` / `0.40 MiB` RAM | **`3 vs 9 DC`, `1.43×` less RAM, `1.12×` smaller buf** |
| **Static Showcase UI (Retained Cache)** | `0.097 ms` CPU / `0.575 ms` GPU / `3 DC` / `0.28 MiB` RAM | `0.113 ms` CPU / `0.294 ms` GPU / `9 DC` / `0.40 MiB` RAM | **`1.17×` CPU, `3 vs 9 DC`, `1.43×` less RAM** |
| **10,000 Rounded Cards + Borders** | `0.405 ms` CPU / `0.606 ms` GPU / `1 DC` / `2.45 MiB` RAM | `4.341 ms` CPU / `3.626 ms` GPU / `7 DC` / `13.11 MiB` (`18.00` peak) | **`10.71×` CPU, `5.98×` GPU, `5.35×` less RAM** |
| **50,000 Buttons (Scrolled/Clipped)** | `1.117 ms` CPU / `0.090 ms` GPU / `2 DC` / `2.45 MiB` RAM | `2.037 ms` CPU / `0.153 ms` GPU / `2 DC` / `13.13 MiB` (`18.00` peak) | **`1.82×` CPU, `1.69×` GPU, `5.36×` less RAM** |
| **50,000 Buttons (Raw Unclipped)** | `2.282 ms` CPU / `1.360 ms` GPU / `4 DC` / `9.14 MiB` RAM | `3.923 ms` CPU / `4.099 ms` GPU / `7 DC` / `13.13 MiB` (`18.00` peak) | **`1.72×` CPU, `3.01×` GPU, `1.44×` less RAM** |
| **100,000 Stress Quads** | `5.664 ms` CPU / `2.033 ms` GPU / `7 DC` / `17.89 MiB` RAM | `7.964 ms` CPU / `8.696 ms` GPU / `13 DC` / `29.03 MiB` (`40.01` peak) | **`1.41×` CPU, `4.28×` GPU, `1.62×` less RAM** |
| **D-GUI Persistent SceneBuf (10k cards, 1 dirty)** | `0.095 ms` CPU / `0.759 ms` GPU / `1 DC` / `32 B/f` / `0.34 MiB` | — | **`10,000` cards, `32 B/frame` upload** |
| **Radial Menu (8-Slice Wheel)** | `0.095 ms` CPU / `380` verts / `13.0 KiB` | `0.053 ms` CPU / `1,714` verts / `46.2 KiB` | **`4.5×` fewer verts, `3.6×` smaller buf** |
| **Gameplay HUD** | `0.015 ms` CPU / `612` verts / `20.9 KiB` / `3 DC` | `0.042 ms` CPU / `1,398` verts / `35.2 KiB` / `1 DC` | **`2.80×` faster CPU, `2.28×` fewer verts** |
| **AAAA In-Game Settings Menu** | `0.030 ms` CPU / `1,020` verts / `34.9 KiB` / `2 DC` | `0.064 ms` CPU / `1,044` verts / `24.0 KiB` / `2 DC` | **`2.13×` faster CPU, `2 vs 2 DC`** |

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
* **Single-Draw-Call Unified Uber-Shader:** GLSL 330 core pipeline with per-batch clip-rect UBO, pixel-space anti-aliased SDF rounded rects, analytical drop shadows, inner borders, and median-of-3 RGB MSDF text — rendering the full showcase UI in **1 draw call**.
* **Compact Geometry & Memory Layout:** 32-byte aligned vertices (`ForgeDrawVertex`), `uint16_t` indices with `baseVertex` chunking, growable SoA storage (`ForgeStorage`), and **1.20 MiB** startup context footprint.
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

### Interactive Keybinds
* **Left Click / Drag:** Interact with tabs, sliders, checkboxes, and text inputs.
* **F12:** Capture a high-resolution lossless screenshot directly to `docs/images/forge_showcase.bmp`.
* **CLI Headless / Test Flag:** Run `build\ForgeWindowedDemo.exe --screenshot` (or `./build/ForgeWindowedDemo --screenshot`) for automated CI screenshot verification.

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

### Hardware OpenGL 3.3 Core Benchmark (CPU, GPU & Memory)

*Measured on `1280×720`, 13th Gen Intel Core i5-13500HX / Intel UHD Graphics 770, Release build, 60 frames (20 warmup), GPU `GL_TIME_ELAPSED` queries, tracked ImGui heap allocator (`ImGui::SetAllocatorFunctions`), 0 dropped items. Initial `ForgeContext` RAM: **0.17 MiB** (right-sized on-demand arenas).*

| Workload | Metric | **ForgeUI** | **Dear ImGui v1.91.8** | **Delta / Speedup** |
| :--- | :--- | :--- | :--- | :--- |
| **Matching Showcase UI (Multi-Bucket Specialized)** | DC / CPU / GPU / Buf / RAM | **3 DC** / **0.146 ms** / 0.936 ms / **108.0 KiB** / **0.28 MiB** | 9 DC / 0.161 ms / **0.512 ms** / 121.6 KiB / 0.40 MiB (0.42 peak) | **3 vs 9 DC**, **1.11× CPU**, **1.13×** buf, **30% less RAM** |
| **Static Showcase UI (`BeginRetainedPanel` vs ImGui)** | DC / CPU / GPU / Buf / RAM | **3 DC** / **0.060 ms** / 0.787 ms / **108.0 KiB** / **0.28 MiB** | 9 DC / 0.143 ms / **0.438 ms** / 121.6 KiB / 0.40 MiB (0.42 peak) | **2.37× CPU**, **3 vs 9 DC**, **30% less RAM** |
| **10,000 Rounded Cards + Borders (DrawList)** | DC / CPU / GPU / Buf / RAM | **1 DC** / **0.294 ms** / **0.789 ms** / **1,367.2 KiB** / **2.45 MiB** | 7 DC / 3.518 ms / 3.859 ms / 10,742.2 KiB / 13.11 MiB (18.00 peak) | **11.99× CPU**, **4.89× GPU**, **7.86×** buf, **5.35×** less RAM |
| **10,000 Rounded Cards (D-GUI SceneBuffer, 1 dirty/frame)** | DC / CPU / GPU / Upload / RAM | **1 DC** / **0.131 ms** / **0.608 ms** / **32 B/frame** (`312.5 KiB`) / **0.34 MiB** | 7 DC / 3.518 ms / 3.859 ms / 10,742.2 KiB/frame / 13.11 MiB (18.00 peak) | **26.9× CPU**, **6.35× GPU**, **34.4×** buf, **38.6×** less RAM |
| **50,000 Clipped Buttons (`PushID`)** | DC / CPU / GPU / Buf / RAM | **2 DC** / **0.457 ms** / **0.070 ms** / 17.1 KiB / **2.45 MiB** | 2 DC / 1.685 ms / 0.102 ms / **12.9 KiB** / 13.13 MiB (18.00 peak) | **3.69× CPU**, **1.46× GPU**, **5.36×** less RAM |
| **50,000 Raw Unclipped Buttons** | DC / CPU / GPU / Buf / RAM | **4 DC** / **1.756 ms** / **0.819 ms** / **6,835.9 KiB** / **9.14 MiB** | 7 DC / 3.545 ms / 4.073 ms / 10,742.2 KiB / 13.13 MiB (18.00 peak) | **2.02× CPU**, **4.97× GPU**, **1.57×** buf, **1.44×** less RAM |
| **100,000 Stress Elements (raw rounded quads)** | DC / CPU / GPU / Buf / RAM | **7 DC** / **3.583 ms** / **1.234 ms** / **13,671.9 KiB** / **17.89 MiB** | 13 DC / 6.828 ms / 8.244 ms / 21,484.4 KiB / 29.02 MiB (40.01 peak) | **1.91× CPU**, **6.68× GPU**, **1.57×** buf, **1.62×** less RAM (`2.24×` vs peak) |

*ForgeUI renders the matching upgraded Showcase (including analytical window drop shadows, RGB MSDF Inter text, and 3 `RadialMask` donut gauges) using **overlap-aware 4-pipeline batching** (`SDF_Shapes`, `Radial_SDF`, `Textured_Quad`, `MSDF_Text`) in **3 draw calls** with **0** steady-state heap allocations and **0.28 MiB** RAM (beating Dear ImGui's **9 draw calls** and **0.40 MiB**). With `BeginRetainedPanel`, unchanged subtrees replay in **0.060 ms CPU** (**2.37×** faster than ImGui). On heavy workloads and 100k stress elements, ForgeUI wins decisively on **CPU, GPU, draw calls, GPU buffer size, and host RAM** — and with the persistent **D-GUI `ForgeSceneBuffer`**, updating 1 card out of 10,000 uploads **32 bytes/frame** in **0.131 ms CPU** using **0.34 MiB** host RAM.*

### Cross-Backend Pixel Parity (Fresh HEAD Capture, `1280×720`)

| Comparison | Mean RGB Diff | Max Diff | Exact (`0`) | Within `±1/255` |
| :--- | :--- | :--- | :--- | :--- |
| **DX11 vs OpenGL 3.3** | `0.1079/255` | `1/255` | `75.51%` | **`100.00%`** |
| **GLES 3.00 vs OpenGL 3.3** | `0.0005/255` | `1/255` | **`99.93%`** | **`100.00%`** |
| **DX11 vs GLES 3.00** | `0.1084/255` | `2/255` | `75.45%` | **`100.00%`** |

*Note: Vulkan requires the Vulkan SDK (not installed on this test machine) and Metal is macOS-only (verified via GitHub Actions CI).*

### 100,000-Element Stress Test (`ForgeStressTest`, Release)

| Metric | Result |
| :--- | :--- |
| **Initial `ForgeContext` RAM** | `1.20 MiB` |
| **Warmed `ForgeContext` RAM** | `37.42 MiB` |
| **Single-Core Layout (100,001 elements)** | `2.823 ms` (`35.42 M elem/sec`) |
| **Steady-State Allocations** | `0` |
| **Parallel Vertex Generation** | `2.390 ms` (`400,004` verts / `600,006` idx / `8` chunked cmds) |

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

The test suite validates memory allocation invariants, dirty tree cascades, incremental layout, flexbox layouts, clipping stacks, widget interactions, editor widgets (popups, menus, trees, tables, docking, persistence), the hybrid HUD suite (animation table, spatial gamepad nav, draw cache, `RadialMask`/`AddNineSlice`/callbacks, `.forgehud.ini` blueprint loader), the D-GUI architecture (reactive signal epochs, idle frame-skip, persistent 32 B `ForgeSceneBuffer` dirty-slot patching, closed-form `ForgeGpuAnimTable`, Unicode LRU glyph cache, opt-in `ForgeSemantics`), parallel work-stealing job systems, shader profile parity, and backend lifecycle checks (**`59/59` OpenGL 3.3**, **`58/58` DX11**, **`59/59` GLES 3.00**).

For full API usage and integration patterns, see the [User Guide](USER_GUIDE.md).

---

## 🤝 Contributing

We welcome contributions from graphics engineers, tools developers, and systems programmers. Please see our [Contributing Guide](CONTRIBUTING.md) for architectural invariants, zero-heap rules, and PR guidelines.

Community interactions are governed by our [Code of Conduct](CODE_OF_CONDUCT.md). For security vulnerabilities, review our [Security Policy](SECURITY.md).

---

## 📄 License

ForgeUI is licensed under the [MIT License](LICENSE). The embedded default font atlas uses [Inter](https://github.com/rsms/inter) (free & open-source under the SIL Open Font License 1.1).
