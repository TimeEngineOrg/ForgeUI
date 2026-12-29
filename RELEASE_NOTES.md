# ForgeUI v0.1.1 Release Notes

ForgeUI v0.1.1 is a backward-compatible patch release over `v0.1.0` adding optional window chrome flags, ImGui/UE5-style docking interactions, detached viewport collapse, and theme/widget polish fixes — keeping the zero-heap hot-path architecture intact.

## What's New in v0.1.1

- **Optional Window Controls (`ForgeWindowFlags`):** `BeginWindow(...)` now accepts a trailing defaulted `ForgeWindowFlags` bitmask (`None`, `NoClose`, `NoCollapse`, `NoResize`) with dynamic header button packing, title clip reserve, active ID cleanup on dynamic flag changes, and `NoCollapse` protection against trapped collapsed state.
- **Theme-Driven Docking Metrics (`ForgeTheme`):** Added `dockTabBarHeight`, `dockEdgeDropRatio`, `dockCompassBtnSize`, `dockCompassOffset`, and `dockDragThreshold`.
- **Header/Tab-Bar & Edge-Band Drop-to-Dock:** `HitTestDockDropZone()` checks compass buttons, target header/tab bars (`Center` merge with top-strip preview), and `dockEdgeDropRatio` edge bands across both in-canvas and detached viewport drags.
- **Directional Compass Icons:** `DrawDockCompassForRect()` draws crisp miniature panel-split glyphs on opaque themed buttons using `ContrastInk()`.
- **Tab Reordering & Per-Tab Mixed `NoClose`:** Added `ReorderDockNodeTab()`, horizontal drag-to-reorder in `DrawDockNodeTabBar()`, and `SetDockWindowFlags()` / `GetDockWindowFlags()` so closable and `NoClose` tabs coexist cleanly.
- **Floating-Window-to-Floating-Window Docking:** Added fixed-capacity `RegisterFloatingWindow()`, `FindFloatingWindowDropTarget()`, and `DockFloatingWindowOnto()`.
- **Detached Single-Panel Collapse & Viewport Resizing:** Added `ForgeViewportDesc::resizable`, `ForgeViewportGLFWConfig::minCollapsedHeight` (`24` default), and single-panel minimize/collapse buttons on detached OS headers respecting `NoCollapse`.
- **DockSpace Origin Offset & Showcase:** Added optional `origin` to `DockSpace(id, size, ctx, origin)`, ordering-safe active-tab matching by window name in `ForgeWindowedDemo`, `--dock-compass` / `--dock-tabs` CLI flags, new captures (`docs/images/forge_dock_compass.png`, `docs/images/forge_dock_tabs.png`), and refreshed comparison PNGs.
- **UI & Theme Fixes:** Deferred theme switches outside `PushTheme()`/`PopTheme()` in `ForgeWindowedDemo`, fixed active theme button hover contrast, lifted default unchecked `Checkbox` rims using `textMuted` (and matched hitbox width to text offset), aligned `LabelLeft` slider track columns, switched card header bars to `FORGE_CORNER_TOP` with a divider line, and unified toolbar button font size to `11.0f`.
- **Tests:** Expanded `ForgeCoreTests` from **86** to **92 / 92** passing checks.

## Repository Scope

| Area | Contents |
| :--- | :--- |
| Public headers (`include/`) | 39 headers across Core, Layout, Render, Font, HUD, Platform, Backend, and Widgets |
| Source files (`src/`) | 26 `.cpp` and `.mm` units (no OS, GLFW, or OpenGL symbols linked into `ForgeUI.lib`) |
| Test suite (`tests/`) | 18 test files, 92 passing checks in `ForgeCoreTests` |
| Examples and benchmarks (`examples/`) | `ForgeDemo`, `ForgeStressTest`, `ForgeWindowedDemo`, `ForgeBenchmark` |
| Build scripts (`scripts/`) | 6 scripts covering Windows (`.bat`) and POSIX (`.sh`) |
| License | MIT (embedded Inter Regular MSDF atlas under SIL OFL-1.1) |

## Core Architecture

- **Linear Arena and SoA Storage (`ForgeArena`, `ForgeStorage`):** Per-frame nodes, text buffers, and draw records reside in contiguous bump arenas and cache-line-aligned depth-first SoA arrays. Initial `ForgeContext` memory footprint is 0.17 MiB, growing on demand.
- **Two-Pass Flexbox Solver (`ForgeLayoutEngine`):** Measure and Arrange passes support flex grow, alignment, justification, auto-wrap, nested containers, `O(1)` subtree skipping via `subtreeSize`, and incremental recomputation via `ForgeDirtyFlags` (`ComputeLayoutIncremental`).
- **Work-Stealing Multithreading (`ForgeJobSystem`):** Lock-free `ParallelFor` and parallel prefix-sum helpers drive vertex and index generation (`100,001` elements: 3.974 ms single-core layout at 25.16M elements per second, 3.650 ms parallel vertex generation, 0 steady-state heap allocations).
- **Draw Pipeline (`ForgeDrawList`):** 32-byte aligned `ForgeDrawVertex`, `uint16_t` index chunking with `baseVertex`, fused `AddRoundedRectWithBorder` and `AddRoundedRectWithBorderGradient`, analytical alpha-masked clipping without fragment `discard`, `AddRadialGauge`, single-batch `AddNineSlice`, and painter-ordered `AddCallback`.
- **Scoped 64-Bit Identity (`ForgeID`):** Compile-time and runtime consistent hashing. Empty visible labels (`""`) retain the active `PushID` seed instead of collapsing to `FORGE_INVALID_ID`.
- **Fonts:** Embedded Inter Regular (SIL OFL-1.1) 256×256 RGB MSDF atlas (`ForgeDefaultFontData`), UTF-8 decoding with a fixed 1,024-slot LRU dynamic Unicode cache, optional `IForgeTextShaper` interface, and opt-in header-only `ForgeFont_STB.h` runtime TTF and OTF loading.
- **Nested Relative Scaling:** Fixed-capacity `PushScale`, `PopScale`, and `GetCurrentScale` stack (`effectiveScale = parentScale * localScale`, clamped to `[0.25f, 4.0f]`) wired across `Button`, `Label`, `SliderFloat`, `Checkbox`, `TextInput`, `Dropdown`, and `TabBar`.

## Rendering Backends and D-GUI Systems

### Backends (`IForgeBackend`)
Each platform builds only its default backend unless configured otherwise via CMake, verified by CI binary dependency checks (`dumpbin`, `otool -L`, `ldd`):

| Platform | Backend | Notes |
| :--- | :--- | :--- |
| Windows (default) | DirectX 11 (`vs_5_0`, `ps_5_0`) | 100.00% within ±1/255 against OpenGL 3.3 |
| macOS (enforced) | Metal (MSL, ARC) | Verified on `macos-15-intel` with AppleClang |
| Linux (default) | OpenGL 3.3 Core | 14-point GL state backup and restore, custom proc loader, DPI scaling, `SetAutoClear(false)` overlay mode |
| Mobile and embedded | OpenGL ES 3.0 (`#version 300 es`) | Opt-in (`FORGE_ENABLE_GLES=ON`), 99.93% exact against OpenGL 3.3 |
| Cross-platform | Vulkan (`#version 450`, SPIR-V) | Opt-in (`FORGE_ENABLE_VULKAN=ON`), supports `volk` plus `Vulkan-Headers` (`FORGE_VULKAN_USE_VOLK=ON`) or LunarG SDK |
| Headless | CPU and Null | Software rasterizer and no-op backend |

### Differential GPU-Resident UI and Hybrid HUD
- **Batching Modes (`ForgeBatchingMode`):** Supports `SingleDrawCall` (unified uber-shader) and overlap-aware `SpecializedFastPath` (`SDF_Shapes`, `Radial_SDF`, `Textured_Quad`, `MSDF_Text`).
- **Persistent Scene Buffer (`ForgeSceneBuffer`):** 32-byte instanced `ForgeGpuPrimitive` storage with coalesced dirty-range uploads. Updating 1 card among 10,000 uploads 32 bytes per frame (0.143 ms CPU, 0.34 MiB host RAM).
- **GPU Animation Slots (`ForgeGpuAnimTable`):** 256-slot (12 KiB) uniform buffer evaluating `Linear`, `EaseOutCubic`, `ExpDecay`, and `CritDampedSpring` curves in the vertex shader with automatic idle sleep.
- **Reactive Signals (`ForgeSignalTable`):** 1,024-slot epoch table supporting `BeginSignalRegion`, `HasPendingFrameWork`, and `MarkFramePresented` for zero-work idle frames.
- **Retained Subtree Cache (`ForgeDrawCache`):** `BeginRetainedPanel`, `EndRetainedPanel`, and `BeginCachedRegion` replay cached draw slices when theme version, bound signals, dimensions, clip state, and input state match.
- **CPU Animation and Gamepad Navigation (`ForgeAnim`, `ForgeNav`):** 512-slot exponential decay and spring table alongside spatial cone selection for D-pad and gamepad input with `ForgeFocusRingMode` (`Auto`, `Manual`, `Off`).
- **Blueprint Loader (`ForgeHUDBlueprint`):** Zero-dependency `.forgehud.ini` parser with `{key}` interpolation and `ReloadIfChanged` hot reload.
- **Semantics (`ForgeSemantics`):** Opt-in flat accessibility tree allocating 0 bytes when disabled.

## Theming and Customization

- **Theme-Driven Widgets:** Hardcoded `HexRGBA` and `FromHex` color literals have been removed from `src/Widgets/`. Luminance-aware `ContrastInk()` and `ThemeShadow()` handle both dark and light foreground and shadow polarity.
- **Built-In Themes (`ForgeTheme`):** `ObsidianIndigo` (default returned by `Dark()` and `Glass()`), `MonochromeSlate`, `DeepCanvasSky`, `CarbonCoral`, `Light`, and `Cyberpunk`. Override themes per scope using the 16-deep `PushTheme` and `PopTheme` stack.
- **POD Style Structs and Skins:** `ForgeButtonStyle`, `ForgeSliderStyle` (`Overlay`, `LabelLeft`, `LabelRight`, `LabelAbove`, `Bare`; `Pill`, `Circle`, `Rect`, and `Image` thumbs), `ForgeCheckboxStyle`, `ForgeScrollbarStyle`, `ForgeTextInputStyle`, `ForgeDropdownStyle`, `ForgeTabBarStyle`, `ForgeProgressBarStyle`, and `ForgePanelStyle`. All style types are trivially copyable POD structs with `uint8_t` enums and 24 `ForgeNineSlice` skin slots (including `cursorSkin`).
- **Window and Docking Metrics:** `windowHeaderHeight`, `windowMinWidth`, `windowMinHeight`, `windowPaddingX`, `windowPaddingY`, `windowEdgeGrip`, `windowCornerGrip`, `scrollWheelStep`, `dockTabBarHeight`, `dockEdgeDropRatio`, `dockCompassBtnSize`, `dockCompassOffset`, and `dockDragThreshold` are configured on `ForgeTheme`.
- **Alignment and Labels:** `BeginAlign`, `EndAlign`, `BeginCenter`, `EndCenter`, `BeginRow`, and `EndRow` (auto-height vertical centering across unequal-height siblings), plus `PushLabelPlacement` and `PopLabelPlacement` (`Right`, `Above`, `Left`, `None`).

## Widgets, Docking, and Ergonomics

- **Core Widgets (`ForgeWidgets.h`):** `BeginPanel`, `EndPanel`, `BeginRetainedPanel`, `EndRetainedPanel`, `BeginWindow`, `EndWindow`, `Button`, `Label`, `TextWrapped`, `SliderFloat` (`Ctrl+Click` numeric edit), `SliderInt`, `Checkbox`, `TextInput` (click-to-place caret, `0.53s` blink cadence, `Left` and `Right` navigation, `Backspace` and `Delete` at caret), `Dropdown`, `TabBar` (clipping, MSDF fit down to 9.5 px, left-align on overflow), `ColorPicker`, `ProgressBar`, `ProgressBarStyled`, `CollapsingHeader`, centered `ModalDialog` (`Escape` and click-outside dismissal), `BeginScrollView`, and `BeginScrollViewStyled` (downward wheel direction matching `BeginWindow`).
- **Editor Controls (`ForgeEditorWidgets.h`):** `BeginDisabled`, `EndDisabled`, `IsItem*` queries, `SetKeyboardFocusHere`, `PushFont`, `PopFont`, `SetMouseCursor`, viewport-clamped popups and context menus with same-frame height patching and click-outside dismissal, tooltips, `InvisibleButton`, `ImageButton`, `RadioButton`, `Selectable`, `ColorButton`, `DragFloat`, `DragFloat2`, `DragFloat3`, `DragFloat4`, `DragInt`, `InputInt`, `InputTextWithHint`, `InputTextMultiline` (blinking caret), `BeginCombo`, `EndCombo`, `BeginTabBar`, `BeginTabItem`, `BeginMenuBar`, `BeginMenu`, `MenuItem`, `TreeNodeEx`, `TreePop`, `BeginTable` (draggable column dividers, zebra row stripes, persisted widths), and drag-and-drop payloads.
- **Window Chrome and Auto-Scrollbar:** `BeginWindow` accepts optional `ForgeWindowFlags` (`None`, `NoClose`, `NoCollapse`, `NoResize`), dynamically packs enabled header buttons, supports 8-way edge and corner resizing with opposite-edge anchoring, viewport clamping, active border elevation, collapse toggle preserving expanded height, close button with automatic undock and split collapse, clipped titles and bodies, and an `AutoHide` vertical scrollbar with wheel scrolling (inner `BeginScrollView` takes wheel priority), draggable thumb, track-click jump, right-grip clearance, and dynamic `contentW` reservation.
- **Docking and Diagnostics:** Per-context `DockSpace(id, size, ctx, origin)`, collision-free `AllocUniqueDockNodeId()`, zero-heap `Splitter`, unified `HitTestDockDropZone()` (5 directional-icon opaque compass buttons via `DrawDockCompassForRect()`, header/tab-bar drop-to-merge, and theme-configured edge-band drop zones), floating-window-to-floating-window docking (`RegisterFloatingWindow`, `FindFloatingWindowDropTarget`, `DockFloatingWindowOnto`), drag-to-reorder tabs (`ReorderDockNodeTab`), per-tab mixed `NoClose` (`SetDockWindowFlags` / `GetDockWindowFlags`), safe re-docking, theme-configured drag-to-undock, closeable docked tab bars (`DrawDockNodeTabBar`), and `DrawLayoutDebugOverlay()`.

## Multi-Viewport Docking (`ForgeViewportCoordinator`)

`ForgeViewportCoordinator` is compiled into `ForgeUI.lib` without platform headers (`dumpbin` verified no `glfw`, `GetCursorPos`, `GetAsyncKeyState`, or `HWND` symbols). It pairs with `ForgeViewportManager`, `IForgeViewportBackend`, and header-only `ForgeViewportBackend_GLFW`.

- **Mid-Drag Tear-Off:** Dragging a window title bar or docked tab more than 16 px beyond the viewport edge spawns a frameless floating OS window (`decorated = false`, `topMost = true`) while the mouse button remains held, locked to global cursor coordinates (`cursorScreen - grabOffset`).
- **Explicit Compass Re-Dock:** Detached viewports remain floating above the main window and across monitors until released over a target viewport compass button.
- **Per-Viewport DockSpaces and Frameless Chrome:** Each secondary viewport owns an isolated root `DockSpace`, 8-way edge and corner resize hit-testing, per-window cursor synchronization, thin auto-scrollbars, and either a single-panel draggable header with close button or a shared draggable and closeable `TabBar`. Empty secondary OS windows are destroyed automatically.
- **Monitor DPI and INI Persistence:** Tracks per-monitor content scale and monitor index. `SaveIniToDisk` and `LoadIniFromDisk` persist `Node=`, `Win=`, `WinRect=`, `WinCollapsed=`, `Viewport=`, `WinViewport=`, and `Table=` entries.

## Interactive Demo (`ForgeWindowedDemo`)

OpenGL 3.3 Core showcase with a pinned top toolbar for live theme switching (`ObsidianIndigo`, `MonochromeSlate`, `DeepCanvasSky`, `CarbonCoral`, `Light`, `Cyberpunk`), runtime UI scale (`0.85x`, `1.0x`, `1.25x`), full-viewport view toggles (`Studio`, `Widgets`, `Themes`, `Radial`, `HUD`, `Settings`), detach and reattach buttons for both `Studio` panels, and `ForgeViewportCoordinator` multi-viewport docking.

- **`Studio`:** Left panel tabs cover `Controls`, `Audio`, `Dynamics`, and `Presets` (splitter preview plus `.ini` save and load).
- **`Widgets`:** Two-column standalone gallery (`InputTextWithHint`, `InputTextMultiline`, `DragFloat`, `DragFloat2`, `DragInt`, `BeginCombo`, `Bare` and labeled slider layouts, `Popup`, `Tooltip`, centered `ModalDialog`, `PushTheme` cross-theme override, `ColorButton`, drag-and-drop, and `BeginScrollViewStyled`).
- **`Themes`:** Live 2×2 comparison rendering `Obsidian Indigo (Default)`, `Monochrome Slate`, `Deep Canvas Sky`, and `Carbon Coral` side by side via `PushTheme` and `PopTheme`, with `Use Theme` buttons.
- **`Radial`:** Interactive 8-slice SDF radial wheel (hover cursor or press `1`-`8`).
- **`HUD`:** Interactive gameplay HUD with compass, objective card, minimap, reticle, vitals, and `Q`, `E`, `R` ability cooldown rings.
- **`Settings`:** Standalone settings menu with tabs, `LabelLeft` sliders, checkboxes, `Reset Defaults`, and `Apply Changes`.

| Key | Action |
| :--- | :--- |
| `F3` | Toggle layout debug overlay (`DrawLayoutDebugOverlay`) in `Studio` and `Widgets` |
| `F5` | Reset layout (reattach all detached viewports and clear dock state) |
| `F6` | Reopen closed and collapsed showcase windows |
| `F7` | Toggle the panel under the cursor between attached and detached states |
| `F8` | Toggle the left configuration panel between attached and detached states |
| `F12` | Create parent directories if missing and save `forge_showcase.tga` and `docs/images/forge_showcase.bmp` |
| `1`-`8` | Select radial slice in `Radial` view |
| `Q`, `E`, `R` | Trigger ability cooldown rings in `HUD` view |

CLI flags: `--screenshot`, `--view=studio|widgets|themes|radial|hud|settings`, `--tab=0|1|2|3`, `--open-dropdown`, `--dock-compass`, `--dock-tabs`, `--debug-bounds`, `--out=<path>`.

## Benchmarks and Verification

### `ForgeBenchmark` (1280×720, OpenGL 3.3 Core, Intel UHD 770, 0 ForgeUI Heap Allocations)

| Workload | ForgeUI | Dear ImGui v1.91.8 | Comparison |
| :--- | :--- | :--- | :--- |
| Showcase 2-Window UI (Dynamic) | 0.188 ms CPU, 1.175 ms GPU, 3 DC, 0.28 MiB | 0.247 ms CPU, 0.381 ms GPU, 9 DC, 0.40 MiB | 1.32× CPU, 3 vs 9 DC, 1.43× less RAM |
| Static Showcase (Retained Cache) | 0.120 ms CPU, 0.770 ms GPU, 3 DC, 0.28 MiB | 0.198 ms CPU, 0.443 ms GPU, 9 DC, 0.40 MiB | 1.65× CPU, 3 vs 9 DC, 1.43× less RAM |
| 10,000 Rounded Cards with Borders | 0.547 ms CPU, 0.688 ms GPU, 1 DC, 2.45 MiB | 4.441 ms CPU, 4.205 ms GPU, 7 DC, 13.11 MiB (18.00 peak) | 8.12× CPU, 6.11× GPU, 7.86× smaller buffer, 5.35× less RAM |
| 50,000 Buttons (Scrolled, Clipped) | 1.081 ms CPU, 0.255 ms GPU, 2 DC, 2.45 MiB | 2.074 ms CPU, 0.276 ms GPU, 2 DC, 13.13 MiB (18.00 peak) | 1.92× CPU, 1.08× GPU, 5.36× less RAM |
| 50,000 Buttons (Unclipped) | 2.352 ms CPU, 1.384 ms GPU, 4 DC, 9.14 MiB | 4.545 ms CPU, 5.213 ms GPU, 7 DC, 13.13 MiB (18.00 peak) | 1.93× CPU, 3.77× GPU, 1.57× smaller buffer, 1.44× less RAM |
| 100,000 Stress Quads | 4.724 ms CPU, 2.024 ms GPU, 7 DC, 17.89 MiB | 8.899 ms CPU, 10.324 ms GPU, 13 DC, 29.03 MiB (40.01 peak) | 1.88× CPU, 5.10× GPU, 1.57× smaller buffer, 1.62× less RAM |
| D-GUI Scene Buffer (10k cards, 1 dirty) | 0.143 ms CPU, 0.866 ms GPU, 1 DC, 32 B/frame, 0.34 MiB | — | 32 bytes uploaded per frame |
| Radial Menu (8-Slice Wheel) | 0.098 ms CPU, 380 verts, 13.0 KiB | 0.068 ms CPU, 1,714 verts, 46.2 KiB | 4.5× fewer vertices, 3.6× smaller buffer |
| Gameplay HUD | 0.027 ms CPU, 612 verts, 20.9 KiB, 3 DC | 0.050 ms CPU, 1,398 verts, 35.2 KiB, 1 DC | 1.85× CPU, 2.28× fewer vertices |
| In-Game Settings Menu | 0.036 ms CPU, 1,020 verts, 34.9 KiB, 2 DC | 0.055 ms CPU, 1,044 verts, 24.0 KiB, 2 DC | 1.53× CPU, 2 vs 2 DC |

### Verification
- **`ForgeCoreTests.exe`:** 92 passed, 0 failed.
- **`ForgeStressTest.exe`:** 100,001 DFS SoA elements, 3.974 ms single-core layout (25.16M elements per second), 3.650 ms parallel vertex generation (400,004 vertices, 600,006 indices, 8 draw calls), 0 steady-state allocations, 0.17 MiB initial RAM, 37.19 MiB warmed RAM.
- **`ForgeUI.lib` symbol check:** No `glfw`, `GetCursorPos`, `GetAsyncKeyState`, or `HWND` symbols present.
- **Cross-backend pixel parity (1280×720):** DX11 vs OpenGL 3.3 is 100.00% within ±1/255 (mean 0.1079/255); GLES 3.00 vs OpenGL 3.3 is 99.93% exact and 100.00% within ±1/255 (mean 0.0005/255).
- **CI:** GitHub Actions covering Windows (MSVC 2022, DX11), Ubuntu (GCC and Clang, OpenGL 3.3), and macOS (`macos-15-intel`, AppleClang, Metal).

## Build and Run

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release -DFORGE_BUILD_TESTS=ON
cmake --build build --config Release --parallel
ctest --test-dir build --output-on-failure

# OpenGL 3.3 interactive demo
scripts\run_windowed_demo.bat   # Windows
./scripts/run_windowed_demo.sh  # Linux
```

Documentation: [README.md](README.md), [USER_GUIDE.md](USER_GUIDE.md), [ARCHITECTURE.md](ARCHITECTURE.md), [CHANGELOG.md](CHANGELOG.md).
