# Changelog

All notable changes to **ForgeUI** are documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.1.0/), and this project adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

---

## [0.1.0] - 2026-12-29

**Initial public release of ForgeUI** — a lightweight, data-oriented, immediate-mode C++20 GUI library engineered for real-time creative tools, workstation applications, simulation software, and game engines.

### Architecture & Core
- **Zero-Heap Hot Path:** Linear bump arena (`ForgeArena`), contiguous Structure-of-Arrays storage (`ForgeStorage`), compact 32-byte aligned vertices (`ForgeDrawVertex`), and `uint16_t` index chunking with `baseVertex`.
- **Two-Pass Flexbox Layout Engine:** Cache-friendly Measure and Arrange passes with auto-wrap, alignment, flex grow, nesting, and `ForgeDirtyFlags` incremental subtree skipping.
- **Work-Stealing Multithreading:** Lock-free `ForgeJobSystem` supporting `ParallelFor` and parallel prefix sums for vertex/index generation.
- **Scoped ID Hashing:** Compile-time and runtime consistent hashing (`ForgeID.h`); empty visible labels (`""`) preserve the active `PushID` seed instead of colliding on `FORGE_INVALID_ID`.
- **Dual-Tier Font System:** Built-in zero-dependency **Inter Regular (SIL OFL-1.1)** `256×256` RGB MSDF atlas plus opt-in `ForgeFont_STB.h` runtime TTF/OTF loader and dynamic LRU Unicode glyph cache.
- **Nested Relative UI Scaling:** Zero-heap `PushScale()` / `PopScale()` / `GetCurrentScale()` stack (`effectiveScale = parentScale * localScale`, clamped `[0.25f, 4.0f]`) wired across `Button`, `Label`, `SliderFloat`, `Checkbox`, `TextInput`, `Dropdown`, and `TabBar`.

### Rendering & Multi-Backend Support
- **Unified Single-Draw-Call Uber-Shader & Specialized Fast Paths (`ForgeBatchingMode`):** Pixel-space anti-aliased SDF rounded rects, analytical drop shadows, gradients, borders, median-of-3 RGB MSDF text, `RadialMask` gauges, `AddNineSlice`, and painter-ordered `AddCallback`.
- **Backends:**
  - **Windows:** DirectX 11 (`vs_5_0` / `ps_5_0`, default)
  - **macOS:** Metal only (MSL, ARC, enforced)
  - **Linux:** OpenGL 3.3 Core (default, 14-point GL state isolation, custom proc loader, High-DPI scaling)
  - **Mobile / Embedded:** OpenGL ES 3.0 (`#version 300 es`, opt-in)
  - **Cross-Platform:** Vulkan (`#version 450`, SPIR-V, opt-in with SDK-free `volk` support via `FORGE_VULKAN_USE_VOLK=ON`)
  - **Headless / Testing:** CPU software rasterizer and Null backend
- **Multi-Window & Multi-Monitor Viewports:** Zero-heap `ForgeViewportManager` (`include/ForgeUI/Render/ForgeViewportManager.h`) with virtual desktop coordinates (`ScreenToLocal`, `LocalToScreen`, `FindViewportAtScreenPos`), non-fighting `SyncViewportGeometry`, per-monitor DPI (`UpdateMonitorDPI`), and `DestroyAllSecondary`. Ships with header-only `ForgeViewportBackend_GLFW` (`include/ForgeUI/Platform/ForgeViewport_GLFW.h`, configurable via `ForgeViewportGLFWConfig`) using shared GL contexts so `ForgeUI.lib` remains free of GLFW/OpenGL dependencies.
- **Differential GPU-Resident UI (D-GUI):** Persistent 32 B/primitive instanced `ForgeSceneBuffer` with dirty-range coalescing, 256-slot `ForgeGpuAnim` closed-form vertex-shader animations, and 1,024-slot `ForgeSignalTable` idle frame-skipping.

### Theming & Customization (ECS-Friendly)
- **100% Theme-Driven Widgets (Zero Hardcoded Widget Hex Literals):** Every widget in `ForgeWidgets.cpp` and `ForgeEditorWidgets.cpp` reads from `ctx->GetTheme()`. Added luminance-aware `ContrastInk()` (automatic dark/light `Checkbox` checkmark contrast) and `ThemeShadow()` / `ShadowColor()` for crisp `ForgeTheme::Light()` rendering.
- **Configurable Chrome Metrics on `ForgeTheme`:** `windowHeaderHeight`, `windowMinWidth`, `windowMinHeight`, `windowPaddingX`, `windowPaddingY`, `windowEdgeGrip`, `windowCornerGrip`, and `scrollWheelStep`.
- **Built-In Themes:** `ObsidianIndigo` (default dark), `MonochromeSlate`, `DeepCanvasSky`, `CarbonCoral`, `Glass`, `Light`, and `Cyberpunk`. Mix themes per panel or widget with `PushTheme()` / `PopTheme()`.
- **9-Slice Skins & Configurable Sliders:** Support for textured 9-slice widget skins, configurable `ForgeLabelPlacement` (`Right`, `Above`, `Left`, `None`), and multiple slider/scrollbar visual layouts.

### Widgets & Designer Ergonomics
- **Core Widgets:** `Button`, `Label`, `TextWrapped`, `SliderFloat` (with `Ctrl+Click` direct numeric entry), `SliderInt`, `Checkbox`, `RadioButton`, `Selectable`, `ColorButton`, `ColorPicker`, `TextInput` (click-to-place caret, `Left`/`Right` arrows, `Backspace`/`Delete` at caret), `InputTextWithHint`, `InputTextMultiline` (visible caret), `InputInt`, `DragFloat*`/`DragInt`, `ProgressBar`, `CollapsingHeader`, `ScrollView`, `Dropdown`, `BeginCombo`/`EndCombo`, `TabBar` (per-tab clipping, MSDF fit-to-width down to `9.5px`, and left-align on overflow), and `ModalDialog`.
- **Editor Suite (`ForgeEditorWidgets.h`):** Disabled stack, `IsItem*` queries, focus control, OS cursor requests, viewport-clamped popups/context menus with same-frame height patching, tooltips, menus, trees (`TreeNodeEx`), tables (`BeginTable` with draggable column dividers and zebra row stripes), and drag-and-drop.
- **Window Controls, 8-Way Resizing & Auto-Scrollbar:**
  - `BeginWindow` supports all 4 edges and 4 corners with anchored opposite edges, viewport clamping, active-window border elevation, close (`×`) button (automatically undocks & collapses), in-place header collapse/minimize (`−` / chevron preserving expanded height), header title clipping, and body `PushClipRect`/`PopClipRect`.
  - Automatic zero-heap vertical scrollbar (`AutoHide` by default) in `BeginWindow` / `EndWindow`: mouse-wheel scrolling (inner `BeginScrollView` consumes wheel first), draggable thumb, track-click jump, clearance from the right resize grip, and dynamic `contentW` reservation.
- **ImGui-Style Docking:**
  - Root `DockSpace` targeting (`GetActiveDockSpaceId()`), zero-heap `Splitter` with hover grip dots, and live draggable split borders.
  - Exact 5-button compass hit-testing (`HitTestDockCompass()`) rendered in a deferred top-most overlay pass (`QueueDockCompassOverlay()` / `FlushDockCompassOverlay()`).
  - Safe re-docking (rejects self-splits, undocks and collapses empty splits before re-docking), `>10px` drag-to-undock from docked title bars, and shared center tab strip (`DrawDockNodeTabBar()`) with optional per-tab close (`×`) button.
- **Layout Persistence & Diagnostics:** Host-agnostic memory and disk `.ini` persistence (`SaveIniSettingsToDisk` / `LoadIniSettingsFromDisk`) covering dock trees (`Node=`), docked windows (`Win=`), floating window rects (`WinRect=`), collapsed state (`WinCollapsed=`), and table column widths (`Table=`). Includes zero-heap `DrawLayoutDebugOverlay()` (`F3` in demo).

### Data-Oriented Hybrid HUD Suite
- Fixed 512-slot `ForgeAnim` exponential decay and spring table.
- Spatial gamepad/D-pad navigation (`ForgeNav`) with configurable focus ring modes.
- Static-HUD `ForgeDrawCache` retained subtree replay (`BeginRetainedPanel` / `EndRetainedPanel`).
- Declarative `.forgehud.ini` blueprints (`ForgeHUDBlueprint`) with `{key}` interpolation and hot reload.
- Opt-in AccessKit-style semantics sidecar (`ForgeSemantics`, 0 bytes when disabled).

### Interactive Demo, Benchmarks & Verification
- **Windowed Demo (`ForgeWindowedDemo`):** Obsidian Indigo frosted-glass showcase with live 3D rotating quad, 18-band reactive audio equalizer, radial SDF gauges, interactive splitter preview, native OS cursor sync, tear-off / re-attach multi-monitor OS windows with live per-monitor DPI (`F7` pop-out toggle, drag-outside tear-off, drag-back / **Dock Back** re-attach), `F3` layout debug overlay, **`F5` Reset Layout**, **`F6` Reopen All Windows**, and `F12` screenshot capture.
- **Test Suite:** **83 / 83** unit tests passing (`ForgeCoreTests`).
- **100k DOD Stress Test (`ForgeStressTest`):** `3.131 ms` single-core layout (`31.94M elems/sec`), `2.416 ms` parallel vertex gen, `8` draw calls, `0` steady-state heap allocations, `0.17 MiB` initial RAM.
- **Hardware Benchmarks (`1280×720`, OpenGL 3.3 Core, Intel UHD 770 — `0` ForgeUI allocs across all workloads):**
  - Showcase 2-Window UI (Dynamic): `0.118 ms` CPU / `0.754 ms` GPU / `3 vs 9` DC / `0.28 vs 0.40 MiB` RAM
  - Static Showcase (Retained Cache): `0.097 ms` CPU vs Dear ImGui v1.91.8 `0.113 ms` (`1.17×`), `3 vs 9` DC
  - 10,000 Rounded Cards + Borders: `0.405 ms` CPU (`10.71×`), `0.606 ms` GPU (`5.98×`), `1 vs 7` DC, `2.45 vs 13.11 MiB` RAM
  - 50,000 Buttons (Scrolled/Clipped): `1.117 ms` CPU (`1.82×`), `0.090 ms` GPU (`1.69×`), `2.45 vs 13.13 MiB` RAM
  - 50,000 Buttons (Raw Unclipped): `2.282 ms` CPU (`1.72×`), `1.360 ms` GPU (`3.01×`), `4 vs 7` DC
  - 100,000 Stress Quads: `5.664 ms` CPU (`1.41×`), `2.033 ms` GPU (`4.28×`), `17.89 vs 29.03 MiB` RAM
  - D-GUI Persistent Scene Buffer (10k cards, 1 dirty slot/frame): `0.095 ms` CPU, `1` DC, `32 B/frame` upload
  - Gameplay HUD / AAAA Settings Menu: `0.015 ms` (`2.80×` CPU) / `0.030 ms` (`2.13×` CPU)
- **CI:** GitHub Actions covering Windows (MSVC 2022, DX11), Ubuntu (GCC & Clang, OpenGL 3.3), and macOS (`macos-15-intel`, AppleClang, Metal only) with binary backend leak checks.

[0.1.0]: https://github.com/TimeEngineOrg/ForgeUI/releases/tag/v0.1.0
