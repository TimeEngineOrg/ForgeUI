# Changelog

All notable changes to **ForgeUI** are documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.1.0/), and this project adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

---

## [0.1.1] - 2026-12-29

Patch release adding optional window chrome flags, full ImGui/UE5-style docking interactions, detached viewport collapse, and theme/widget polish fixes — strictly zero-heap and backward-compatible with `0.1.0`.

### Added
- **Optional Window Controls (`ForgeWindowFlags`):** Added `ForgeWindowFlags` (`None`, `NoClose`, `NoCollapse`, `NoResize`) with bitwise operators and `HasWindowFlag(...)`, wired as a trailing defaulted parameter on `BeginWindow(...)` with dynamic right-to-left header packing, title clip reserve calculation, and mid-interaction active ID cleanup. Windows with `NoCollapse` ignore pre-existing collapsed state so they cannot be trapped collapsed.
- **Viewport Resizable & Collapse Support:** Added `bool resizable = true` to `ForgeViewportDesc` and `ForgeViewportEntry`, mapped `GLFW_RESIZABLE` in `ForgeViewportBackend_GLFW` (restoring `GLFW_TRUE` afterward), added `ForgeViewportGLFWConfig::minCollapsedHeight` (`24` default), and added minimize/collapse buttons on detached single-panel OS headers respecting `NoCollapse`.
- **Theme-Driven Docking Metrics (`ForgeTheme`):** Added `dockTabBarHeight`, `dockEdgeDropRatio`, `dockCompassBtnSize`, `dockCompassOffset`, and `dockDragThreshold` (zero hardcoded magic numbers across docking helpers, tab bars, window drag, and secondary viewports).
- **Header/Tab-Bar & Edge-Band Drop-to-Dock:** Added `HitTestDockDropZone()` prioritizing (1) the 5 compass buttons, (2) the target leaf header or tab-bar band (`Center` tab-merge with top-strip highlight), and (3) edge bands sized by `dockEdgeDropRatio`. Wired into both `BeginWindow` and `ForgeViewportCoordinator::UpdateDragAndTearOff()`.
- **Directional Compass Icons:** Updated `DrawDockCompassForRect()` to render miniature docked-panel glyphs (`Center` tab strip + `Left`/`Right`/`Top`/`Bottom` filled halves) on opaque themed buttons using `ContrastInk()`.
- **Tab Reordering & Per-Tab Mixed `NoClose`:** Added `ReorderDockNodeTab()`, horizontal drag-to-reorder inside `DrawDockNodeTabBar()` (dragging outside the bar + `dockDragThreshold` undocks/tears off), and fixed-capacity `SetDockWindowFlags()` / `GetDockWindowFlags()` so closable and `NoClose` tabs coexist in the same tab bar.
- **Floating-Window-to-Floating-Window Docking:** Added fixed-capacity per-frame `RegisterFloatingWindow()`, `FindFloatingWindowDropTarget()`, and `DockFloatingWindowOnto()` so floating windows can dock/split onto each other with or without an active `DockSpace`.
- **DockSpace Origin Offset & Demo Flags:** Added optional `origin` parameter to `DockSpace(id, size, ctx, origin)` (so docked tab bars sit cleanly below pinned toolbars), matched shared-dock active tabs by window name (reordering-safe), and added `--dock-compass` and `--dock-tabs` CLI flags to `ForgeWindowedDemo`.
- **New Showcase Captures:** Added `docs/images/forge_dock_compass.png` and `docs/images/forge_dock_tabs.png`; refreshed all showcase and side-by-side Dear ImGui comparison PNGs.

### Fixed
- **Theme Switching Reverted by `PopTheme()` (`ForgeWindowedDemo`):** Deferred `applyThemePreset(...)` until after `PopTheme()` in the `Themes` view and after the top toolbar loop so clicking `Use Theme` or a toolbar preset updates the entire frame and backdrop consistently.
- **Active Theme Button Hover Inversion (`ForgeWindowedDemo`):** Set `hoveredBg`, `activeBg`, and `borderColor` to accent colors on active theme buttons so dark text on bright accents (`Slate`, etc.) stays legible on hover.
- **Unchecked Checkbox Visibility & Width (`ForgeWidgets.cpp`):** Lifted default theme-bordered unchecked `Checkbox` rims using `textMuted` (`0.55f` top / `0.32f` bottom alpha) so boxes remain visible on `ObsidianIndigo`, `CarbonCoral`, and `MonochromeSlate` (leaving custom `borderColor` styles untouched), and matched hitbox width (`boxSize + 10px + textW`) to the rendered text offset.
- **Misaligned `LabelLeft` Slider Tracks (`ForgeWidgets.cpp`):** Aligned `leftCol` (up to `130px * uiScale`, capped `0.30`–`0.35` of width) and `rightCol` (minimum `44px * uiScale`) so stacked `LabelLeft` slider tracks line up cleanly in a column.
- **Inner Card Header Corners & Toolbar Font (`ForgeWindowedDemo`):** Switched `SETTINGS // VIDEO & GRAPHICS` headers to `FORGE_CORNER_TOP` with a 1 px divider line and unified toolbar button font size to `11.0f`.

### Verification
- **Test Suite:** **92 / 92** unit tests passing (`ForgeCoreTests`, up from `86 / 86` in `0.1.0`) — added `Widgets_WindowOptionalFlags`, `Viewport_DetachedWindowOptionalFlags`, `Widgets_DockHeaderAndEdgeDropZones`, `Widgets_DockTabReorderAndMixedClose`, `Widgets_FloatingWindowToFloatingDockAndCompassIcons`, and `Viewport_DetachedSinglePanelCollapse`.
- **100k DOD Stress Test (`ForgeStressTest`):** `3.974 ms` single-core layout (`25.16M elems/sec`), `3.650 ms` parallel vertex gen, `8` draw calls, `0` steady-state heap allocations, `0.17 MiB` initial RAM (`37.19 MiB` warmed).
- **Hardware Benchmarks (`1280×720`, OpenGL 3.3 Core, Intel UHD 770 — `0` ForgeUI allocs across all 10 workloads):**
  - Showcase 2-Window UI (Dynamic): `0.188 ms` CPU (`1.32×` vs ImGui) / `1.175 ms` GPU / `3 vs 9` DC / `0.28 vs 0.40 MiB` RAM
  - Static Showcase (Retained Cache): `0.120 ms` CPU vs Dear ImGui v1.91.8 `0.198 ms` (`1.65×`), `3 vs 9` DC
  - 10,000 Rounded Cards + Borders: `0.547 ms` CPU (`8.12×`), `0.688 ms` GPU (`6.11×`), `1 vs 7` DC, `2.45 vs 13.11 MiB` RAM
  - 50,000 Buttons (Scrolled/Clipped): `1.081 ms` CPU (`1.92×`), `0.255 ms` GPU (`1.08×`), `2.45 vs 13.13 MiB` RAM
  - 50,000 Buttons (Raw Unclipped): `2.352 ms` CPU (`1.93×`), `1.384 ms` GPU (`3.77×`), `4 vs 7` DC
  - 100,000 Stress Quads: `4.724 ms` CPU (`1.88×`), `2.024 ms` GPU (`5.10×`), `17.89 vs 29.03 MiB` RAM
  - D-GUI Persistent Scene Buffer (10k cards, 1 dirty slot/frame): `0.143 ms` CPU, `0.866 ms` GPU, `1` DC, `32 B/frame` upload
  - Radial Menu (8-Slice Wheel): `0.098 ms` CPU, `380` verts (`4.5×` fewer than ImGui), `13.0 KiB`
  - Gameplay HUD and In-Game Settings Menu: `0.027 ms` (`1.85×` CPU) and `0.036 ms` (`1.53×` CPU)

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
- **Multi-Viewport Coordinator (`ForgeViewportCoordinator`):**
  - Fixed-capacity `ForgeViewportCoordinator` (`include/ForgeUI/Widgets/ForgeEditorWidgets.h`, `src/Widgets/ForgeEditorWidgets.cpp`) compiled into `ForgeUI.lib` without platform headers, paired with `ForgeViewportManager` (`dockSpaceId`, `monitorIndex`, `focusSerial`, `SyncAllSecondaryFromBackend`) and `IForgeViewportBackend` (`topMost`, `GetGlobalCursorPos`, `IsPrimaryMouseDown`, `SetViewportCursor`, `ShouldCloseViewport`, `GetViewportGeometry`, `GetViewportMonitorIndex`).
  - **Mid-drag tear-off:** Dragging a title bar or docked tab more than 16 px beyond the viewport edge spawns a frameless floating OS window (`decorated = false`, `topMost = true`) while the primary button remains held, locked to global cursor coordinates.
  - **Explicit compass re-dock:** Detached windows stay floating above main and across monitors until released over a target viewport compass button.
  - **Per-viewport `DockSpace` and frameless chrome:** Isolated root `DockSpace` per viewport (collision-free `AllocUniqueDockNodeId()`), per-dockspace compass queue (`g_PendingDockCompasses`), 8-way edge and corner resizing, per-window cursor sync, auto-scrollbars, single header or shared draggable and closeable `TabBar`, cross-docking between detached panels, and automatic destruction of empty secondary OS windows.
  - **Header-only GLFW adapter:** `ForgeViewportBackend_GLFW` (`include/ForgeUI/Platform/ForgeViewport_GLFW.h`, configured via `ForgeViewportGLFWConfig`) providing shared GL contexts, `glfwGetWindowContentScale` DPI, `GLFW_FLOATING`, Win32 and GLFW global cursor and button queries, monitor index lookup, and cached per-window cursors. Excluded from `ForgeUI.lib`.
- **Differential GPU-Resident UI (D-GUI):** Persistent 32 B/primitive instanced `ForgeSceneBuffer` with dirty-range coalescing, 256-slot `ForgeGpuAnim` closed-form vertex-shader animations, and 1,024-slot `ForgeSignalTable` idle frame-skipping.

### Theming & Customization (ECS-Friendly)
- **100% Theme-Driven Widgets (Zero Hardcoded Widget Hex Literals):** Every widget in `ForgeWidgets.cpp` and `ForgeEditorWidgets.cpp` reads from `ctx->GetTheme()`. Added luminance-aware `ContrastInk()` (automatic dark/light `Checkbox` checkmark contrast) and `ThemeShadow()` / `ShadowColor()` for crisp `ForgeTheme::Light()` rendering.
- **Configurable Chrome Metrics on `ForgeTheme`:** `windowHeaderHeight`, `windowMinWidth`, `windowMinHeight`, `windowPaddingX`, `windowPaddingY`, `windowEdgeGrip`, `windowCornerGrip`, and `scrollWheelStep`.
- **Built-In Themes:** `ObsidianIndigo` (default dark), `MonochromeSlate`, `DeepCanvasSky`, `CarbonCoral`, `Glass`, `Light`, and `Cyberpunk`. Mix themes per panel or widget with `PushTheme()` / `PopTheme()`.
- **9-Slice Skins & Configurable Sliders:** Support for textured 9-slice widget skins, configurable `ForgeLabelPlacement` (`Right`, `Above`, `Left`, `None`), and multiple slider/scrollbar visual layouts.

### Widgets & Designer Ergonomics
- **Core Widgets:** `Button`, `Label`, `TextWrapped`, `SliderFloat` (with `Ctrl+Click` direct numeric entry), `SliderInt`, `Checkbox`, `RadioButton`, `Selectable`, `ColorButton`, `ColorPicker`, `TextInput` (click-to-place caret, blinking `0.53s` cadence, `Left`/`Right` arrows, `Backspace`/`Delete` at caret), `InputTextWithHint`, `InputTextMultiline` (blinking caret), `InputInt`, `DragFloat*`/`DragInt`, `ProgressBar`, `CollapsingHeader`, `ScrollView` (standard downward wheel direction matching `BeginWindow`), `Dropdown`, `BeginCombo`/`EndCombo`, `TabBar` (per-tab clipping, MSDF fit-to-width down to `9.5px`, and left-align on overflow), and centered `ModalDialog` (`Escape` and click-outside dismissal).
- **Editor Suite (`ForgeEditorWidgets.h`):** Disabled stack, `IsItem*` queries, focus control, OS cursor requests, viewport-clamped popups/context menus with same-frame height patching and click-outside dismissal, tooltips, menus, trees (`TreeNodeEx`), tables (`BeginTable` with draggable column dividers and zebra row stripes), and drag-and-drop.
- **Window Controls, 8-Way Resizing & Auto-Scrollbar:**
  - `BeginWindow` supports all 4 edges and 4 corners with anchored opposite edges, viewport clamping, active-window border elevation, close (`×`) button (automatically undocks & collapses), in-place header collapse/minimize (`−` / chevron preserving expanded height), header title clipping, and body `PushClipRect`/`PopClipRect`.
  - Automatic zero-heap vertical scrollbar (`AutoHide` by default) in `BeginWindow` / `EndWindow`: mouse-wheel scrolling (inner `BeginScrollView` consumes wheel first), draggable thumb, track-click jump, clearance from the right resize grip, and dynamic `contentW` reservation.
- **ImGui-Style Docking:**
  - Root `DockSpace` targeting (`GetActiveDockSpaceId()`), zero-heap `Splitter` with hover grip dots, and live draggable split borders.
  - Exact 5-button compass hit-testing (`HitTestDockCompass()`) rendered in a deferred top-most overlay pass (`QueueDockCompassOverlay()` / `FlushDockCompassOverlay()`).
  - Safe re-docking (rejects self-splits, undocks and collapses empty splits before re-docking), `>10px` drag-to-undock from docked title bars, and shared center tab strip (`DrawDockNodeTabBar()`) with optional per-tab close (`×`) button.
- **Layout Persistence & Diagnostics:** Host-agnostic memory and disk `.ini` persistence (`SaveIniSettingsToDisk` / `LoadIniSettingsFromDisk` and `ForgeViewportCoordinator::SaveIniToDisk` / `LoadIniFromDisk`) covering dock trees (`Node=`), docked windows (`Win=`), floating window rects (`WinRect=`), collapsed state (`WinCollapsed=`), detached OS viewports (`Viewport=` & `WinViewport=` with monitor index, screen rect, and DPI), and table column widths (`Table=`). Includes zero-heap `DrawLayoutDebugOverlay()` (`F3` in demo) backed by per-frame screen-space `ForgeDebugRect` bounds.

### Data-Oriented Hybrid HUD Suite
- Fixed 512-slot `ForgeAnim` exponential decay and spring table.
- Spatial gamepad/D-pad navigation (`ForgeNav`) with configurable focus ring modes.
- Static-HUD `ForgeDrawCache` retained subtree replay (`BeginRetainedPanel` / `EndRetainedPanel`).
- Declarative `.forgehud.ini` blueprints (`ForgeHUDBlueprint`) with `{key}` interpolation and hot reload.
- Opt-in AccessKit-style semantics sidecar (`ForgeSemantics`, 0 bytes when disabled).

### Interactive Demo, Benchmarks & Verification
- **Windowed Demo (`ForgeWindowedDemo`):** Obsidian Indigo showcase with a pinned top toolbar switching themes (`Obsidian`, `Slate`, `Sky`, `Coral`, `Light`, `Cyber`), UI scale (`0.85x`, `1.0x`, `1.25x`), and full views (`Studio`, `Widgets`, `Themes`, `Radial`, `HUD`, `Settings`), live 3D rotating quad, 18-band reactive audio equalizer, radial SDF gauges, splitter preview, native OS cursor sync, `ForgeViewportCoordinator` multi-viewport docking, `F3` layout debug bounds, `F5` reset layout, `F6` reopen windows, `F7`/`F8` panel detach toggles, and `F12` screenshot capture.
- **Test Suite:** **86 / 86** unit tests passing (`ForgeCoreTests`).
- **100k DOD Stress Test (`ForgeStressTest`):** `3.402 ms` single-core layout (`29.39M elems/sec`), `3.496 ms` parallel vertex gen, `8` draw calls, `0` steady-state heap allocations, `0.17 MiB` initial RAM (`37.19 MiB` warmed).
- **Hardware Benchmarks (`1280×720`, OpenGL 3.3 Core, Intel UHD 770 — `0` ForgeUI allocs across all 10 workloads):**
  - Showcase 2-Window UI (Dynamic): `0.134 ms` CPU (`1.61×` vs ImGui) / `0.792 ms` GPU / `3 vs 9` DC / `0.28 vs 0.40 MiB` RAM
  - Static Showcase (Retained Cache): `0.119 ms` CPU vs Dear ImGui v1.91.8 `0.154 ms` (`1.29×`), `3 vs 9` DC
  - 10,000 Rounded Cards + Borders: `0.542 ms` CPU (`11.24×`), `0.649 ms` GPU (`7.49×`), `1 vs 7` DC, `2.45 vs 13.11 MiB` RAM
  - 50,000 Buttons (Scrolled/Clipped): `1.266 ms` CPU (`1.88×`), `0.137 ms` GPU (`1.51×`), `2.45 vs 13.13 MiB` RAM
  - 50,000 Buttons (Raw Unclipped): `2.549 ms` CPU (`1.90×`), `1.297 ms` GPU (`3.37×`), `4 vs 7` DC
  - 100,000 Stress Quads: `12.689 ms` CPU (`1.65×`), `2.640 ms` GPU (`7.07×`), `17.89 vs 29.03 MiB` RAM
  - D-GUI Persistent Scene Buffer (10k cards, 1 dirty slot/frame): `0.142 ms` CPU, `0.760 ms` GPU, `1` DC, `32 B/frame` upload
  - Radial Menu (8-Slice Wheel): `0.070 ms` CPU, `380` verts (`4.5×` fewer than ImGui), `13.0 KiB`
  - Gameplay HUD and In-Game Settings Menu: `0.016 ms` (`4.06×` CPU) and `0.044 ms` (`1.70×` CPU)
- **CI:** GitHub Actions covering Windows (MSVC 2022, DX11), Ubuntu (GCC & Clang, OpenGL 3.3), and macOS (`macos-15-intel`, AppleClang, Metal only) with binary backend leak checks (`SYMBOL_LEAKS=0` verified locally on `ForgeUI.lib`).

[0.1.1]: https://github.com/TimeEngineOrg/ForgeUI/compare/v0.1.0...v0.1.1
[0.1.0]: https://github.com/TimeEngineOrg/ForgeUI/releases/tag/v0.1.0
