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

### Visual Comparison (ForgeUI vs Dear ImGui v1.91.8)

![ForgeUI vs Dear ImGui v1.91.8](docs/images/comparison_forgeui_vs_imgui.png)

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
| **Cross-Platform** | **Vulkan** (`#version 450`, SPIR-V) | `FORGE_ENABLE_VULKAN=ON` (opt-in) | Implemented (requires Vulkan SDK) |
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

### Hardware OpenGL 3.3 Core Benchmark

*Measured on `1280×720`, 13th Gen Intel Core i5-13500HX / Intel UHD Graphics 770, Release build, 60 frames (20 warmup), GPU `GL_TIME_ELAPSED` queries, 0 dropped items.*

| Workload | Metric | **ForgeUI** | **Dear ImGui v1.91.8** |
| :--- | :--- | :--- | :--- |
| **Showcase 2-Window UI (`SingleDrawCall`)** | Draw Calls / CPU / GPU / Buffer | **1 DC** / **0.074 ms** / 0.852 ms / **64.7 KiB** | 6 DC / 0.074 ms / **0.470 ms** / 67.3 KiB |
| **Showcase 2-Window UI (`SpecializedFastPath`)** | Draw Calls / CPU / GPU / Buffer | 25 DC / 0.069 ms / 0.689 ms / **64.7 KiB** | 6 DC / **0.061 ms** / **0.364 ms** / 67.3 KiB |
| **10,000 Rounded Cards + Borders (DrawList)** | Draw Calls / CPU / GPU / Buffer | **1 DC** / **0.350 ms** / **0.681 ms** / **1,367.2 KiB** | 7 DC / 3.662 ms / 3.779 ms / 10,742.2 KiB |
| **10,000 Rounded Cards (D-GUI SceneBuffer, 1 dirty/frame)** | Draw Calls / CPU / GPU / Upload | **1 DC** / **0.038 ms** / **0.522 ms** / **32 B/frame** (`312.5 KiB` persistent) | 7 DC / 3.662 ms / 3.779 ms / 10,742.2 KiB/frame |
| **50,000 Clipped Buttons (`PushID`)** | Draw Calls / CPU / GPU / Buffer | **1 DC** / **0.449 ms** / **0.072 ms** / 17.1 KiB | 2 DC / 1.623 ms / 0.105 ms / **12.9 KiB** |
| **50,000 Raw Unclipped Buttons** | Draw Calls / CPU / GPU / Buffer | **4 DC** / **1.521 ms** / **0.819 ms** / **6,835.9 KiB** | 7 DC / 3.565 ms / 4.066 ms / 10,742.2 KiB |

*Single-pass `ForgeShapeType::RoundedRectWithBorder` packs lossless 32-bit RGBA8 border colors into the 32-byte `ForgeDrawVertex` (**10.48× faster CPU / 5.55× faster GPU / 7.86× smaller** on 10k cards). With the persistent **D-GUI `ForgeSceneBuffer`**, updating 1 card out of 10,000 runs in **0.038 ms CPU** (**96.4× faster CPU**, **7.24× faster GPU**, **34.4× smaller** GPU buffer, and **32 B/frame** uploaded).*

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
