# ForgeUI

> **Flex-Oriented Real-time Graphical Engine for User Interfaces**  
> A lightweight, data-oriented, immediate-mode C++20 GUI library for real-time creative tools, workstation apps, simulations, and game engines.

[![CI](https://github.com/TimeEngineOrg/ForgeUI/actions/workflows/ci.yml/badge.svg)](https://github.com/TimeEngineOrg/ForgeUI/actions)
[![Latest Release](https://img.shields.io/github/v/release/TimeEngineOrg/ForgeUI)](https://github.com/TimeEngineOrg/ForgeUI/releases/latest)
![C++20](https://img.shields.io/badge/c%2B%2B-20-blue.svg)
[![License](https://img.shields.io/badge/license-MIT-green.svg)](LICENSE)
![Zero-Heap Hot-Path](https://img.shields.io/badge/hot--path%20heap-0%20bytes-orange.svg)

---

![ForgeUI Hardware OpenGL Demo](docs/images/forge_showcase.png)

*See more tabs, docking, built-in themes, and ImGui side-by-side comparisons in the [Screenshot Gallery](docs/GALLERY.md).*

---

## Key Highlights

- **Zero Hot-Path Allocations:** Linear bump arenas (`ForgeArena`) and contiguous SoA storage (`ForgeStorage`) with `0` steady-state heap allocations.
- **Two-Pass Flexbox Solver:** Cache-friendly Measure and Arrange passes with auto-wrap, alignment, flexing, nesting, and incremental dirty layout.
- **Single-Draw-Call Uber-Shader & D-GUI Fast Paths:** SDF rounded rects, borders, shadows, and RGB MSDF text (embedded **Inter Regular** atlas + optional TTF/OTF via `ForgeFont_STB.h`), plus persistent 32 B/primitive GPU scene buffers and closed-form GPU animations.
- **Full Editor & Docking Suite:** 8-way resizing, collapse, auto-scrollbars, ImGui/UE5-style docking with compass drop zones, multi-viewport OS tear-off (`ForgeViewportCoordinator`), tables, splitters, menus, popups, drag-and-drop, and `.ini` layout persistence.
- **Built-In Themes & Relative Scaling:** `Obsidian Indigo` (default), `DeepCanvasSky`, `CarbonCoral`, `MonochromeSlate`, `Light`, and `Cyberpunk`, with scoped `PushTheme`/`PopTheme` and nested `PushScale`/`PopScale`.
- **Hybrid Game HUD Suite:** Zero-heap animation table, spatial gamepad navigation, retained draw caching, analytical radial gauges, 9-slice sprites, and live-reloading `.forgehud.ini` blueprints.
- **Work-Stealing Multithreading:** Lock-free `ForgeJobSystem` for parallel layout and vertex/index batching.
- **State-Isolated Backends:** Native DX11, Metal, OpenGL 3.3+, OpenGL ES 3.0, Vulkan, CPU, and Null backends with 14-point GL state backup/restore.

---

## Platform & Backend Support

Each platform compiles only its default backend unless explicitly overridden, verified in CI with binary dependency leak checks (`dumpbin`, `otool -L`, `ldd`).

| Platform | Default Backend | CMake Option | Status |
| :--- | :--- | :--- | :--- |
| **Windows** | **DirectX 11** (`vs_5_0`/`ps_5_0`) | `FORGE_ENABLE_DX11=ON` (default) | Verified (MSVC, Clang-CL, MinGW-w64) |
| **macOS** | **Metal only** (MSL, ARC) | `FORGE_ENABLE_METAL=ON` (enforced) | Verified (Xcode / AppleClang, Homebrew Clang) |
| **Linux** | **OpenGL 3.3 Core** | `FORGE_ENABLE_OPENGL=ON` (default) | Verified (GCC, Clang) |
| **Mobile / Embedded** | **OpenGL ES 3.0** (`#version 300 es`) | `FORGE_ENABLE_GLES=ON` (opt-in) | Verified (shader parity `99.93%` exact) |
| **Cross-Platform** | **Vulkan** (`#version 450`, SPIR-V) | `FORGE_ENABLE_VULKAN=ON` (opt-in) | Implemented (`volk` or system SDK) |
| **Headless / Tests** | **CPU** & **Null** | Always available | Verified (CI) |

---

## Quickstart (C++20)

```cpp
#include <ForgeUI/ForgeUI.h>
#include <ForgeUI/Backend/ForgeBackend_OpenGL.h>

forge::ForgeContext context;
forge::ForgeBackend_OpenGL backend;

forge::SetCurrentContext(&context);
backend.SetCustomLoader((forge::ForgeGLLoaderFunc)glfwGetProcAddress);
backend.Initialize();

while (!glfwWindowShouldClose(window)) {
    context.SetDeltaTime(deltaTime);
    context.BeginFrame();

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

    context.EndFrame();
    backend.RenderDrawList(&context.GetDrawList());
    backend.EndFrame();
    glfwSwapBuffers(window);
}
```

### Build & Run Tests

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release -DFORGE_BUILD_TESTS=ON
cmake --build build --config Release --parallel
ctest --test-dir build --output-on-failure
```

Or use the helper scripts: `scripts\build_and_test.bat` / `./scripts/build_and_test.sh` and `scripts\run_windowed_demo.bat` / `./scripts/run_windowed_demo.sh`.

---

## Documentation

| Document | Contents |
| :--- | :--- |
| **[User Guide](USER_GUIDE.md)** | Full API usage, widget reference, theming, docking, and integration patterns |
| **[Architecture](ARCHITECTURE.md)** | SoA memory layout, flexbox solver, D-GUI pipeline, shaders, and backends |
| **[Benchmarks & Parity](docs/BENCHMARKS.md)** | ForgeUI vs Dear ImGui timings, architectural comparison, pixel parity, and 100k stress test |
| **[Screenshot Gallery](docs/GALLERY.md)** | Demo tabs, docking, themes, radial menu, HUD, settings, and visual comparisons |
| **[Releases](https://github.com/TimeEngineOrg/ForgeUI/releases)** & **[Changelog](CHANGELOG.md)** | Version history and detailed release notes |

---

## Contributing & License

Contributions are welcome — see [CONTRIBUTING.md](CONTRIBUTING.md), [CODE_OF_CONDUCT.md](CODE_OF_CONDUCT.md), and [SECURITY.md](SECURITY.md).

Licensed under the [MIT License](LICENSE). The embedded default font atlas uses [Inter](https://github.com/rsms/inter) (SIL Open Font License 1.1).
