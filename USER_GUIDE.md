# ForgeUI User Guide

> **Flex-Oriented Real-time Graphical Engine for User Interfaces** (`C++20`, MIT License)

This guide covers building, integrating, and using ForgeUI's core and editor widget APIs with **zero steady-state heap allocations**.

---

## 1. Architecture Overview

ForgeUI is split into two clean layers so both immediate-mode tools and custom/retained engines can adopt it cleanly:

- **Layer 0 — Paradigm-Agnostic Foundation:** `ForgeArena`, `ForgeStorage` (SoA), `ForgeLayoutEngine` (2-pass Flexbox), `ForgeDrawList` (1-draw-call SDF/MSDF batcher), and `IForgeBackend` (`DX11`, `Metal`, `Vulkan`, `OpenGL 3.3`, `OpenGL ES 3.0`, `CPU`, `Null`).
- **Layer 1 — Immediate-Mode UI & Editor API (`forge::*`):**
  - Core widgets: `ForgeUI/Widgets/ForgeWidgets.h`
  - Editor suite: `ForgeUI/Widgets/ForgeEditorWidgets.h`

Include everything via:

```cpp
#include <ForgeUI.h>
```

---

## 2. Building & Backend Selection

Each platform compiles only its default backend unless explicitly overridden:

| Platform | Default Backend | CMake Flag |
| :--- | :--- | :--- |
| Windows | DirectX 11 | `-DFORGE_ENABLE_DX11=ON` |
| macOS | Metal only (enforced) | `-DFORGE_ENABLE_METAL=ON` |
| Linux | OpenGL 3.3 Core | `-DFORGE_ENABLE_OPENGL=ON` |
| Mobile / Embedded | OpenGL ES 3.0 | `-DFORGE_ENABLE_GLES=ON -DFORGE_ENABLE_OPENGL=OFF -DFORGE_ENABLE_DX11=OFF` |
| Vulkan | Vulkan (`volk` SDK-free or system SDK) | `-DFORGE_ENABLE_VULKAN=ON -DFORGE_VULKAN_USE_VOLK=ON` (optional `-DFORGE_VULKAN_HEADERS_DIR=... -DFORGE_VOLK_DIR=...`) |

Optional multi-viewport OS window contract (zero cost when `OFF`):

```bash
cmake -B build -DFORGE_ENABLE_MULTI_VIEWPORT=ON
```

Standard build & test:

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release -DFORGE_BUILD_TESTS=ON
cmake --build build --config Release --parallel
ctest --test-dir build --output-on-failure
```

---

## 3. Frame Lifecycle

```cpp
forge::ForgeContext ctx;
forge::SetCurrentContext(&ctx);

// Per frame
ctx.SetRootDimensions(width, height);
ctx.BeginFrame();

// Build UI here...

ctx.EndFrame();
backend.RenderDrawList(&ctx.GetDrawList());
backend.EndFrame();
```

### GLFW Input & Cursor Wiring

Use `ForgePlatform_GLFW` helpers:
- `OnMouseMove`, `OnMouseButton`, `OnScroll`, `OnChar`, `OnKey` (includes `Shift`/`Ctrl`/`Alt` and arrow keys).
- Map `forge::GetMouseCursor()` with `ForgePlatform_GLFW::ToGLFWStandardCursor(cursor)` to update the OS cursor.

---

## 4. State, Queries, Focus, Cursor & Fonts

### Disabled Stack (Nested Inheritance)
```cpp
forge::BeginDisabled(!canSave);
if (forge::Button("Save")) { /* ... */ }
forge::EndDisabled();
```

### Last-Item Queries & Focus
- `forge::IsItemHovered()`
- `forge::IsItemActive()`
- `forge::IsItemFocused()`
- `forge::IsItemClicked(0)` (`0=L`, `1=R`, `2=M`)
- `forge::IsItemDeactivatedAfterEdit()`
- `forge::GetItemRect()`
- `forge::SetKeyboardFocusHere(offset)`

### Text Wrapping & Multi-Font Stack
```cpp
forge::TextWrapped("Long description wrapped with zero heap allocations.", 240.0f, 13.0f);

auto handle = ctx.RegisterFont(&secondaryFont); // opaque ForgeFontHandle
forge::PushFont(handle);
forge::Label("Secondary font text");
forge::PopFont();
```

---

## 5. Popups, Context Menus & Tooltips

```cpp
if (forge::Button("Actions")) {
    forge::OpenPopup("ActionsPopup");
}
if (forge::BeginPopup("ActionsPopup")) {
    if (forge::MenuItem("Duplicate", "Ctrl+D")) { /* ... */ }
    if (forge::MenuItem("Delete")) { forge::CloseCurrentPopup(); }
    forge::EndPopup();
}

// Right-click context menus
if (forge::BeginPopupContextItem("ItemMenu")) {
    forge::MenuItem("Rename");
    forge::EndPopup();
}

// Tooltip on hover
if (forge::IsItemHovered()) {
    forge::SetTooltip("Adjusts field of view");
}
```

---

## 6. Core & Inspector Widgets

- **Buttons & Selection:** `Button`, `InvisibleButton`, `ImageButton`, `RadioButton` (`bool` and `int32_t*` group), `Selectable`, `ColorButton`.
- **Numeric Scrubbing:** `SliderFloat`, `SliderInt`, `DragFloat`, `DragFloat2/3/4`, `DragInt` (hold `Shift` for `0.1×` precision, `Alt` for `10×` speed), `InputInt` (`+/-` step buttons).
- **Text Inputs:** `TextInput`, `InputTextWithHint`, `InputTextMultiline`.
- **Combos & Tabs:** `Dropdown`, `BeginCombo`/`EndCombo`, `TabBar`, `BeginTabBar`/`BeginTabItem`/`EndTabItem`/`EndTabBar`.
- **Label Placement:** `SetDefaultLabelPlacement`, `PushLabelPlacement`, `PopLabelPlacement` (`Right`, `Above`, `Left`, `None`).

---

## 7. Menus, Trees, Tables & Drag-and-Drop

### Menus
```cpp
if (forge::BeginMenuBar()) {
    if (forge::BeginMenu("File")) {
        if (forge::MenuItem("Save", "Ctrl+S")) { /* ... */ }
        forge::EndMenu();
    }
    forge::EndMenuBar();
}
```

### Trees & Tables
```cpp
forge::SetNextItemOpen(true);
if (forge::TreeNodeEx("Scene Root")) {
    forge::TreeNodeEx("Camera", false, true);
    forge::TreePop();
}

if (forge::BeginTable("Inspector", 2, 320.0f)) {
    forge::TableSetupColumn("Property", 140.0f);
    forge::TableSetupColumn("Value", 180.0f);
    forge::TableHeadersRow();
    forge::TableNextRow();
    if (forge::TableNextColumn()) forge::Label("Exposure");
    if (forge::TableNextColumn()) forge::DragFloat("##exp", &exposure, 0.05f);
    forge::EndTable();
}
```

### Drag & Drop
```cpp
forge::Selectable("Hero.mesh");
if (forge::BeginDragDropSource()) {
    const char path[] = "assets/Hero.mesh";
    forge::SetDragDropPayload("ASSET_PATH", path, sizeof(path));
    forge::EndDragDropSource();
}

forge::InvisibleButton("ViewportDrop", {320.0f, 200.0f});
if (forge::BeginDragDropTarget()) {
    if (const auto* payload = forge::AcceptDragDropPayload("ASSET_PATH")) {
        // payload->data contains "assets/Hero.mesh"
    }
    forge::EndDragDropTarget();
}
```

---

## 8. Docking & Layout Persistence

```cpp
uint32_t root = forge::DockSpace(1, {1280.0f, 720.0f});
uint32_t left = 0, right = 0;
forge::DockBuilderSplitNode(root, forge::ForgeSplitDir::Left, 0.25f, &left, &right);
forge::DockBuilderDockWindow("Hierarchy", left);
forge::DockBuilderFinish(root);

forge::ForgeRect hierarchyRect = forge::GetDockNodeRect(left);

// Explicit root targeting, exact compass hit-testing & deferred overlay pass
uint32_t rootId = forge::GetActiveDockSpaceId();
uint32_t leaf = forge::DockFindLeafAt(rootId, mousePos);
forge::ForgeDockDropZone zone = forge::HitTestDockCompass(leaf, mousePos);
forge::QueueDockCompassOverlay(leaf, zone); // rendered on top when FlushDockCompassOverlay() is called
forge::FlushDockCompassOverlay();

// Host-agnostic memory persistence (or optional disk helpers)
char buf[4096];
size_t bytes = forge::SaveLayoutToMemory(buf, sizeof(buf));
forge::LoadLayoutFromMemory(std::string_view(buf, bytes));
forge::SaveIniSettingsToDisk("layout.ini");
forge::LoadIniSettingsFromDisk("layout.ini");
```

---

## 9. Multi-Window Viewports, Nested Scaling & Window Controls

### Window Controls (`ForgeWindowFlags`), Collapse, Tab Reordering, Mixed Close & Auto-Scrollbar
- `BeginWindow(title, &x, &y, &w, &h, &open, style, ctx, flags)` accepts optional `ForgeWindowFlags` (`None`, `NoClose`, `NoCollapse`, `NoResize`, `NoTitleBar`) to toggle close (`×`), collapse (`−` / chevron), 8-way resize/grip, and the title bar individually. Header buttons pack right-to-left dynamically, windows cannot get trapped collapsed when `NoCollapse` or `NoTitleBar` is set, and `NoTitleBar` also hides single-panel headers in detached secondary viewports (and removes their invisible tab-merge header drop band) while keeping 8-way resize active unless `NoResize` is also set.
- Overlapping in-viewport `BeginWindow` instances, `BeginPopup`, `FlushPendingPopup`, and `ModalDialog` backdrops block hover, clicks, context menus, and scroll wheel (`scrollDelta.y` consumed) from leaking to earlier-drawn panels via `ForgeContext`'s per-context top-most window latch (standard 1-frame IMGUI lag when the cursor teleports across overlapping windows and clicks on the same frame). Active drags persist uninterrupted even if the cursor passes over another window.
- `DockSpace(id, size, ctx, origin)` offsets the dock tree cleanly below pinned toolbars.
- `HitTestDockDropZone(nodeId, pos, ctx)` supports the 5 directional compass buttons (`DrawDockCompassForRect` renders miniature panel-split glyphs on opaque themed buttons), header/tab-bar drop-to-merge (`Center`), and configurable edge-band drop zones (`ForgeTheme::dockEdgeDropRatio`, default `0.25f`).
- `RegisterFloatingWindow`, `FindFloatingWindowDropTarget`, and `DockFloatingWindowOnto` allow dragging one floating window directly onto another floating window's header, edge band, or compass buttons.
- `DrawDockNodeTabBar` supports dragging tabs horizontally within the tab bar to reorder (`ReorderDockNodeTab`), dragging outside to undock/tear off, per-tab mixed `NoClose` via `SetDockWindowFlags(name, flags)` / `GetDockWindowFlags(name)`, custom `ForgeTheme` tab color slots (`dockTabInactiveBg`, `dockTabActiveBg`, `dockTabHoverBg`; negative alpha inherits `widgetBase`/`widgetActive`/`widgetHover`), and automatic horizontal overflow scrolling (`<` / `>` buttons, mouse wheel, clip rect, and scroll-adjusted reorder hit-testing bounded by `dockTabMinWidth` / `dockTabMaxWidth`).
- Override `FORGE_MAX_DOCK_WINDOWS` (default `32`) and `FORGE_MAX_DOCK_NODES` (default `64`) at compile time before including `ForgeEditorWidgets.h` to raise fixed zero-heap docking capacities (shared with `ForgeViewportCoordinator::MAX_WINDOWS`).
- Query or restore collapse state with `IsWindowCollapsed`, `SetWindowCollapsed`, and `GetWindowExpandedHeight` (persisted in `.ini` as `WinCollapsed=<name>,<0|1>,<expandedH>`).
- `BeginWindow` includes an **automatic vertical scrollbar** (`AutoHide` by default, wheel scrolling, draggable thumb, track-click jump, dynamic `contentW` reservation).

### Nested Relative UI Scaling
```cpp
forge::PushScale(1.5f);      // 1.5×
forge::PushScale(2.0f);      // 3.0× effective (clamped [0.25f, 4.0f])
forge::Button("Scaled", {100.0f, 30.0f}); // lays out as 300×90
forge::PopScale();           // back to 1.5×
forge::PopScale();           // back to 1.0×
```

### Configurable Window & Scroll Chrome (`ForgeTheme`)
Adjust `windowHeaderHeight`, `windowMinWidth`, `windowMinHeight`, `windowPaddingX`, `windowPaddingY`, `windowEdgeGrip`, `windowCornerGrip`, `scrollWheelStep`, `dockTabBarHeight`, `dockEdgeDropRatio`, `dockCompassBtnSize`, `dockCompassOffset`, `dockDragThreshold`, `dockTabMinWidth`, `dockTabMaxWidth`, `dockTabInactiveBg`, `dockTabActiveBg`, and `dockTabHoverBg` directly on `ForgeTheme` (all widgets and docking helpers read `ctx->GetTheme()` with zero hardcoded literals).

### Multi-Viewport Coordinator, Manager, and GLFW Adapter (`FORGE_ENABLE_MULTI_VIEWPORT=ON`)
- Implement `forge::IForgeViewportBackend` (`include/ForgeUI/Render/IForgeViewportBackend.h`) or use the header-only OpenGL 3.3 Core adapter `forge::ForgeViewportBackend_GLFW` (`include/ForgeUI/Platform/ForgeViewport_GLFW.h`, configured with `ForgeViewportGLFWConfig`).
  - Required methods: `CreateViewport`, `DestroyViewport`, `SetViewportPos`, `SetViewportSize`, `FocusViewport`, `RenderViewport`, `SwapViewportBuffers`.
  - Optional hooks (safe defaults provided): `GetGlobalCursorPos`, `IsPrimaryMouseDown`, `SetViewportCursor`, `ShouldCloseViewport`, `GetViewportGeometry`, `GetViewportMonitorIndex`, plus `ForgeViewportDesc::topMost` and `ForgeViewportDesc::resizable`.
  - `ForgeViewportBackend_GLFW` maps `desc.resizable` to `GLFW_RESIZABLE` (restoring `GLFW_TRUE` afterward) and supports `ForgeViewportGLFWConfig::minCollapsedHeight` (`24` default) so detached single-panel windows can shrink to header height on collapse.
- Track OS viewports, virtual desktop conversions (`ScreenToLocal`, `LocalToScreen`, `FindViewportAtScreenPos` ordered by `focusSerial`), cached geometry updates (`SyncViewportGeometry`, `SyncAllSecondaryFromBackend`), per-monitor DPI (`UpdateMonitorDPI`), and teardown (`DestroyAllSecondary`) with `forge::ForgeViewportManager` (`include/ForgeUI/Render/ForgeViewportManager.h`).
- Use `forge::ForgeViewportCoordinator` (declared in `ForgeEditorWidgets.h`, fixed-capacity, no platform headers) for multi-viewport docking:
  - **Mid-drag tear-off**: Call `TrackMainWindowTearOff(title, winId, &x, &y, &w, &h, 16.0f)` after `BeginWindow` on the main viewport, and `UpdateDragAndTearOff()` prior to rendering viewports.
  - **Header, edge-band & compass re-dock**: Detached frameless OS windows (`decorated = false`, `topMost = true`) stay floating above main until released over a target viewport compass button, header/tab strip, or edge band.
  - **Per-viewport `DockSpace` and frameless chrome**: Call `BeginSecondaryFrames()` before polling events and `RenderSecondaryViewports()` after swapping main. Secondary viewports draw a single header (with optional collapse and close buttons respecting `ForgeViewportCoordinator::SetWindowFlags`) or a shared draggable/reorderable `TabBar` with per-tab mixed `NoClose`, handle 8-way edge and corner resizing (respecting `NoResize` / `desc.resizable` and disabled when collapsed), sync native OS cursors, display auto-scrollbars, allow cross-docking between detached windows, and destroy empty secondary OS windows automatically.
  - **INI persistence**: `coord.SaveIniToDisk("forgeui_layout.ini")` and `coord.LoadIniFromDisk("forgeui_layout.ini")` (or `RestoreSavedViewports()`) persist and restore `Viewport=<id>,<dockSpaceId>,<x>,<y>,<w>,<h>,<dpiX>,<dpiY>,<monitor>` and `WinViewport=<name>,<vpId>` alongside dock trees and window rects.

---

## 10. Data-Oriented Hybrid HUD Suite

ForgeUI extends its immediate-mode API with five thin, flat-array systems so game HUDs get smooth animations, controller navigation, cached static regions, radial gauges, and designer hot reload **without** retained-mode OOP overhead.

### Spring & Tween Animations (`ForgeAnim.h`)
```cpp
ctx.SetDeltaTime(deltaTime);
float smoothHp = forge::AnimateFloat("hp_bar", targetHp, 10.0f);
float springY  = forge::SpringFloat("toast_y", targetY, 180.0f, 22.0f);
forge::ForgeColor tint = forge::AnimateColor("dmg_flash", targetColor, 14.0f);
```
Stored in a fixed 512-slot open-addressed table (`FORGE_ANIM_TABLE_SIZE`) with backward-shift removal and stale-entry eviction (>2 frames untouched under load).

### Retained Subtree Panels (`BeginRetainedPanel` / `EndRetainedPanel`)
Combine `ForgeSignalTable` versions with `ForgeDrawCache` so unchanged panels replay their compacted draw slices in O(1) without re-running layout or widget vertex generation. Retained regions record their `GetLayoutCursor()` origin and translate replayed vertices and non-unclipped clip rects by `(dx, dy)` when moved — zero cache misses when scrolling or repositioning:
```cpp
const uint64_t deps[] = { hpSignalId, ammoSignalId };
if (forge::BeginRetainedPanel("StatusPanel", deps, 2)) {
    forge::Label("Health & Telemetry");
    forge::ProgressBar(hp, 200.0f, 12.0f);
    forge::EndRetainedPanel();
}
```

### Spatial Gamepad / D-Pad Navigation (`ForgeNav.h`)
```cpp
// Feed GLFW gamepad state each frame after BeginFrame()
forge::ForgePlatform_GLFW::OnGamepadButtonsAndAxes(&ctx.GetInput(), state.buttons, 15, state.axes, 6);

// User-defined focus ring behavior: Auto (default), Manual, or Off
ctx.SetFocusRingMode(forge::ForgeFocusRingMode::Auto);
ctx.GetTheme().focusRingColor = forge::ForgeColor::FromHex(0x818CF8E6);
ctx.GetTheme().focusRingThickness = 2.0f;
ctx.GetTheme().focusRingOffset = 2.0f;

// Query focus inside Manual mode (or custom styling in any mode)
if (forge::Button("Continue")) { /* triggered by click OR navConfirm/Enter */ }
if (forge::IsItemNavFocused()) {
    forge::DrawFocusRing(forge::GetItemRect(), 6.0f);
}
```
Focus rings are automatically suppressed when mouse movement is detected (`navActive = false`).

### Static-HUD Draw Cache & Incremental Layout (`ForgeDrawCache.h`)
```cpp
const forge::ForgeID cacheId = forge::HashString("objective_card");
if (forge::BeginCachedRegion(cacheId, objectiveHash)) {
    // Only executed on MISS (first frame or when hash/resize/font/clip/focus changes)
    forge::Label(objectiveText);
    forge::EndCachedRegion();
}
```
For callers retaining a `ForgeStorage` tree across frames, mark mutated nodes with `ForgeDirtySystem::BubbleUpDirty(storage, idx)` and run `ForgeLayoutEngine::ComputeLayoutIncremental(storage, w, h)` to skip clean subtrees via `subtreeSize` jumps.

### Radial Gauges, 9-Slice Frames & Custom Draw Callbacks (`ForgeDrawList.h`)
```cpp
// Analytical SDF donut/pie gauge in the SAME 1 draw call (zero extra vertex bytes)
dl.AddRadialGauge(center, /*outerR*/32.0f, /*innerR*/20.0f, /*progress*/0.65f, 0xFF44BBFF);

// 9-slice textured panel (9 quads consolidated into 1 draw call for that texture)
dl.AddNineSlice(min, max, {12,12,12,12}, {0,0}, {1,1}, {0.25f,0.25f,0.25f,0.25f}, texHandle);

// Custom render hook in exact painter's order (minimap / custom shader pass)
dl.AddCallback([](const forge::ForgeDrawList*, const forge::ForgeDrawCmd*, void* ud) {
    // Execute custom GPU draw calls here
}, myUserData);
```

### Declarative `.forgehud.ini` Blueprints (`ForgeHUDBlueprint.h`)
```ini
[hud_root]
type = panel
x = 20
y = 20
width = 260px
height = 110px
padding = 12,12,12,12
gap = 8
bg = #12141ACC
radius = 8

[hp_bar]
parent = hud_root
type = progress_bar
width = 236px
height = 18px
color = #E85544FF
bind = player.hp
bindMax = player.maxHp

[ammo]
parent = hud_root
type = label
text = AMMO: {ammo}
```
```cpp
forge::ForgeHUDBlueprint bp;
bp.LoadFromFile("assets/hud.forgehud.ini");

forge::ForgeHUDBindings bindings;
bindings.SetFloat("player.hp", hp);
bindings.SetFloat("player.maxHp", maxHp);
bindings.SetInt("ammo", ammo);

// Per frame
bp.ReloadIfChanged(); // live designer hot reload
bp.Render(&ctx, bindings);
```

---

## 11. Differential GPU-Resident UI (D-GUI) Architecture

For workloads that demand **0% idle CPU** (desktop editors/tools) or **minimal-bandwidth 240 FPS updates** (game HUDs with thousands of indicators):

### Reactive Signals & Idle Frame-Skip (`ForgeSignal.h`)
```cpp
const auto hpSig = forge::HashString("player.hp");
const auto regionId = forge::HashString("hud.vitals");

// Only bumps version if the bytes actually changed
forge::UpdateSignalValue(hpSig, &hp, sizeof(hp), &ctx);

// Tooling event loop: skip BeginFrame/EndFrame when nothing changed
if (ctx.HasPendingFrameWork()) {
    ctx.SetTime(elapsedSeconds);
    ctx.BeginFrame();
    if (forge::BeginSignalRegion(regionId, &hpSig, 1, &ctx)) {
        // Rebuild only when hpSig changed
    }
    ctx.EndFrame();
    backend.RenderDrawList(&ctx.GetDrawList());
    ctx.MarkFramePresented();
}
```

### Persistent 32 B/Primitive GPU Scene Buffer (`ForgeSceneBuffer.h`) & GPU Animation Slots (`ForgeGpuAnim.h`)
```cpp
forge::ForgeSceneBuffer scene(1024);
uint32_t barSlot = scene.AllocSlot();

// Trigger a GPU-evaluated critically damped spring (0 CPU work after trigger)
uint16_t animSlot = ctx.GetGpuAnimTable().TriggerScalar(
    forge::HashString("hud.hp.fill"), 1.0f, hp / maxHp,
    static_cast<float>(ctx.GetTime()), 14.0f,
    forge::ForgeGpuAnimCurve::CritDampedSpring,
    forge::ForgeGpuAnimField::WidthFrac);

auto bar = forge::ForgeGpuPrimitive::MakeRoundedRect(24, 24, 240, 18, 6.0f, 0x22C55EFF);
bar.SetAnimSlot(animSlot);
scene.WriteSlot(barSlot, bar); // marks only 1 slot (32 B) dirty

// Sync only dirty ranges + render in 1 instanced draw call (0 index buffer)
backend.SetGpuTime(static_cast<float>(ctx.GetTime()));
if (ctx.GetGpuAnimTable().IsDirty()) {
    backend.SyncGpuAnimSlots(ctx.GetGpuAnimTable().Slots(), ctx.GetGpuAnimTable().SlotCount());
    ctx.GetGpuAnimTable().ClearDirty();
}
backend.SyncSceneBuffer(scene.Data(), scene.ActiveSpan(), scene.DirtyRanges(), scene.DirtyRangeCount());
scene.ClearDirty();
backend.RenderSceneBuffer(scene.ActiveSpan());
```

### Dynamic LRU Unicode MSDF Cache & Opt-In Semantics Sidecar (`ForgeSemantics.h`)
- `ForgeFont_MSDF::InsertDynamicGlyph(codepoint, metrics)` caches up to `1,024` non-ASCII glyphs with zero-heap LRU eviction alongside the O(1) ASCII table; `MeasureText` and `AppendTextToDrawList` decode UTF-8 natively, and `SetTextShaper(const IForgeTextShaper*)` hooks into custom/HarfBuzz shapers.
- `ctx.EnableSemantics(true)` activates the flat AccessKit-style `ForgeSemantics` tree for OS screen readers and IME hosts. Disabled by default (**0 bytes allocated, 0 writes** in game builds).

---

## 12. Performance Best Practices

- Keep per-frame code allocation-free; check `ctx.GetFrameAllocCount()` in tests/profilers.
- Prefer fused `AddRoundedRectWithBorder` / `AddRoundedRectWithBorderGradient` (single 32-byte quad, lossless RGBA8 border color packed with zero extra vertex bytes) over separate fill + border calls.
- Use `ForgeDrawList::SetBatchingMode(ForgeBatchingMode::SpecializedFastPath)` to reduce fragment register pressure on small/medium UIs, or `SingleDrawCall` for strict 1-DC batching.
- Wrap loop-generated widgets with `ctx.PushID(i)` / `ctx.PopID()`.
- Use `CollapsingHeader(label, defaultOpen)` without manual static booleans — ForgeUI tracks open state per ID inside a fixed-capacity table.
- Reuse registered `ForgeFontHandle`s so text stays batched in the minimum number of draw calls.

### Verified Performance & Memory Summary (`ForgeBenchmark`, OpenGL 3.3 Core, `1280×720`, Intel UHD 770)

| Workload | ForgeUI | Dear ImGui v1.91.8 | Speedup / Delta |
| :--- | :--- | :--- | :--- |
| **Showcase 2-Window UI (Dynamic, Multi-Bucket)** | `3 DC` / `0.134 ms` CPU / `0.792 ms` GPU / `108.8 KiB` / `0.28 MiB` RAM | `9 DC` / `0.215 ms` CPU / `0.453 ms` GPU / `121.6 KiB` / `0.40 MiB` RAM | **`1.61×` CPU, `3 vs 9 DC`, `1.43×` less RAM** |
| **Static Showcase UI (`BeginRetainedPanel`)** | `3 DC` / `0.119 ms` CPU / `0.677 ms` GPU / `108.8 KiB` / `0.28 MiB` RAM | `9 DC` / `0.154 ms` CPU / `0.336 ms` GPU / `121.6 KiB` / `0.40 MiB` RAM | **`1.29×` CPU, `3 vs 9 DC`, `1.43×` less RAM** |
| **10,000 Rounded Cards + Borders (DrawList)** | `1 DC` / `0.542 ms` CPU / `0.649 ms` GPU / `1,367.2 KiB` / `2.45 MiB` RAM | `7 DC` / `6.089 ms` CPU / `4.864 ms` GPU / `10,742.2 KiB` / `13.11 MiB` (`18.00` peak) | **`11.24×` CPU, `7.49×` GPU, `7.86×` buf, `5.35×` less RAM** |
| **10,000 Rounded Cards (D-GUI SceneBuffer, 1 dirty/frame)** | `1 DC` / `0.142 ms` CPU / `0.760 ms` GPU / `32 B/frame` (`312.5 KiB`) / `0.34 MiB` RAM | — | **`10,000` cards, `32 B/frame` upload** |
| **50,000 Clipped Buttons (`PushID`)** | `2 DC` / `1.266 ms` CPU / `0.137 ms` GPU / `17.4 KiB` / `2.45 MiB` RAM | `2 DC` / `2.383 ms` CPU / `0.206 ms` GPU / `12.9 KiB` / `13.13 MiB` (`18.00` peak) | **`1.88×` CPU, `1.51×` GPU, `5.36×` less RAM** |
| **50,000 Raw Unclipped Buttons** | `4 DC` / `2.549 ms` CPU / `1.297 ms` GPU / `6,835.9 KiB` / `9.14 MiB` RAM | `7 DC` / `4.855 ms` CPU / `4.366 ms` GPU / `10,742.2 KiB` / `13.13 MiB` (`18.00` peak) | **`1.90×` CPU, `3.37×` GPU, `1.57×` buf, `1.44×` less RAM** |
| **100,000 Stress Elements (raw rounded quads)** | `7 DC` / `12.689 ms` CPU / `2.640 ms` GPU / `13,671.9 KiB` / `17.89 MiB` RAM | `13 DC` / `20.944 ms` CPU / `18.658 ms` GPU / `21,484.4 KiB` / `29.03 MiB` (`40.01` peak) | **`1.65×` CPU, `7.07×` GPU, `1.57×` buf, `1.62×` less RAM** |
| **Radial Menu (8-Slice Wheel)** | `20 DC` / `0.070 ms` CPU / `1.144 ms` GPU / `380` verts / `13.0 KiB` | `1 DC` / `0.066 ms` CPU / `0.131 ms` GPU / `1,714` verts / `46.2 KiB` | **`4.5×` fewer verts, `3.6×` smaller buf** |
| **Gameplay HUD (Compass/Map/Vitals/CDs)** | `3 DC` / `0.016 ms` CPU / `0.082 ms` GPU / `612` verts / `20.9 KiB` | `1 DC` / `0.065 ms` CPU / `0.074 ms` GPU / `1,398` verts / `35.2 KiB` | **`4.06×` faster CPU, `2.28×` fewer verts** |
| **In-Game Settings Menu** | `2 DC` / `0.044 ms` CPU / `0.257 ms` GPU / `1,020` verts / `34.9 KiB` | `2 DC` / `0.075 ms` CPU / `0.121 ms` GPU / `1,044` verts / `24.0 KiB` | **`1.70×` faster CPU, `2 vs 2 DC`** |

*Unit tests: **`96 / 96` passing** (`ForgeCoreTests`). 100k-element `ForgeStressTest`: `0.17 MiB` initial RAM, `2.780 ms` (`35.97 M elem/sec`), `0` steady-state allocations, `3.106 ms` parallel vertex gen, `37.19 MiB` warmed RAM.*

### Showcase Demo CLI Flags

`ForgeWindowedDemo.exe` supports deterministic captures:
- `--screenshot` — capture after warmup
- `--view=studio|widgets|themes|radial|hud|settings` — select demo view
- `--tab=0|1|2|3` — select initial `Studio` tab (`Controls`, `Audio`, `Dynamics`, `Presets`)
- `--open-dropdown` — open dropdown on launch
- `--debug-bounds` — enable `DrawLayoutDebugOverlay`
- `--out=<path>` — output BMP path

---

## 14. Pitch-Black Slate Glassy Theme, Image Skins & UE5/ECS Customization

### Default Theme & Global Skinning (`ForgeTheme` + `ForgeNineSlice`)
ForgeUI ships with 4 refined dark presets plus `Light()` and `Cyberpunk()`:
- `ForgeTheme::Dark()` / `Glass()` / `ObsidianIndigo()` — `#0B0F19`, `#111827`, `#5E6AD2` (default)
- `ForgeTheme::DeepCanvasSky()` — `#0F1117`, `#161821`, `#38BDF8`
- `ForgeTheme::CarbonCoral()` — `#0D0D0E`, `#161618`, `#FF6363`
- `ForgeTheme::MonochromeSlate()` — `#060709`, `#121418`, `#E2E8F0`

Mix themes per panel or per widget with `forge::PushTheme(theme)` / `forge::PopTheme()` (16-deep fixed stack, zero heap allocations), or pass a custom `Forge*Style` struct directly.

Every core widget accepts an optional POD style struct (`ForgeButtonStyle`, `ForgeSliderStyle`, `ForgeCheckboxStyle`, `ForgePanelStyle`, `ForgeScrollbarStyle`, `ForgeTextInputStyle`, `ForgeDropdownStyle`, `ForgeTabBarStyle`, `ForgeProgressBarStyle`). Passing `{}` automatically resolves colors, rounding, borders, and optional 9-slice image skins from `ctx->GetTheme()`:

```cpp
forge::ForgeTheme theme = forge::ForgeTheme::Dark();
theme.buttonNormalSkin = { myTex, {0,0}, {1,1}, {8,8,8,8}, {0.25f,0.25f,0.25f,0.25f} };
ctx.SetTheme(theme); // bumps themeVersion -> invalidates BeginRetainedPanel cache automatically
```

### Container Centering, Row Wrap/Shrink, Auto-Height Cards, Overlay Draw List & `ToggleSwitch`
```cpp
forge::BeginPanel("Menu", forge::ForgeDimension::Px(400), forge::ForgeDimension::Px(300));
    forge::BeginCenter();
        forge::Button("Play", forge::ForgeDimension::Px(140), forge::ForgeDimension::Px(36));
    forge::EndCenter();

    // Wrap overflowing items across lines or shrink wide controls with ForgeRowFlags::Wrap / Shrink
    forge::BeginRow(0.0f, 8.0f, forge::ForgeAlignment::Center, nullptr,
                    forge::ForgeRowFlags::Wrap | forge::ForgeRowFlags::Shrink);
        forge::ToggleSwitch("VSync", &vsyncEnabled);
        float rem = forge::GetRemainingRowWidth();
        (void)rem;
    forge::EndRow();

    // Content-hugging card: fits its children in a single pass and advances the parent cursor
    float cardH = 0.0f;
    if (forge::BeginCard("MetricsCard", forge::ForgeDimension::Grow())) {
        forge::Label("Auto-height card body");
        forge::EndCard(&cardH);
    }

    forge::BeginRow(44.0f, 8.0f, forge::ForgeAlignment::Center);
        forge::Label("Volume");
        forge::ForgeSliderStyle bare = forge::ForgeSliderStyle::FromTheme(ctx.GetTheme());
        bare.layout = forge::ForgeSliderLayout::Bare; // pure UE5 USlider
        bare.thumbShape = forge::ForgeSliderThumbShape::Circle;
        bare.trackHeight = 8.0f;
        forge::SliderFloat("Vol", &volume, 0.0f, 1.0f, forge::ForgeDimension::Px(160), bare);
    forge::EndRow();
forge::EndPanel();
```
Popups (`BeginPopup`, `FlushPendingPopup`), tooltips (`BeginTooltip`, `SetTooltip`), and `FlushDockCompassOverlay` render onto `ctx.GetOverlayDrawList()` — a dedicated unclipped draw list automatically merged on top of `ctx.GetDrawList()` during `EndFrame()` (toggle with `ctx.SetAutoMergeOverlay(false)` for custom multi-pass hosts).

### Styled Scrollbar
```cpp
forge::ForgeScrollbarStyle sb = forge::ForgeScrollbarStyle::FromTheme(ctx.GetTheme());
sb.mode = forge::ForgeScrollbarMode::AlwaysShow;
sb.thumbSkin = myThumbNineSlice;
forge::BeginScrollViewStyled("List", forge::ForgeDimension::Px(260), forge::ForgeDimension::Px(180), &scrollY, sb);
    // items...
forge::EndScrollView();
```

### ECS & Hybrid Caching Note
All style structs are trivially copyable PODs and layout/placement options are 1-byte `uint8_t` enums — they can live directly as ECS components with zero heap allocations. Static panels wrapped in `BeginRetainedPanel` / `EndRetainedPanel` replay cached draw slices in **O(1)** and automatically invalidate when `ctx.SetTheme(...)` bumps `themeVersion`.

### SDK-Free Vulkan (`volk` + `Vulkan-Headers`)
You do **not** need the LunarG Vulkan SDK to compile `ForgeBackend_Vulkan`:
```bash
cmake -B build \
  -DFORGE_ENABLE_VULKAN=ON \
  -DFORGE_VULKAN_USE_VOLK=ON \
  -DFORGE_VULKAN_HEADERS_DIR=/path/to/Vulkan-Headers/include \
  -DFORGE_VOLK_DIR=/path/to/volk
```
If your host engine already compiles `volk.c`, pass `-DFORGE_VULKAN_HOST_PROVIDES_VOLK=ON` and supply `instance` / `getInstanceProcAddr` / `device` in `ForgeVulkanInitInfo`.

---

## 15. Designer Ergonomics, Resizing, Docking & `.ini` Persistence

- **8-Way Window Resizing & Clipping**: `BeginWindow` supports dragging all 4 edges (`ResizeEW` / `ResizeNS`) and 4 corners (`ResizeNWSE` / `ResizeNESW`), clamps to `ForgeTheme::windowMinWidth` × `windowMinHeight` (default `220×140`) and the root viewport, clips title and body contents via `PushClipRect` / `PopClipRect`, highlights the active border, provides a collapse (`−`/chevron) button, and renders a close (`×`) button when `bool* open != nullptr`.
- **OS Cursor Sync**: Poll `ctx.GetMouseCursor()` each frame and map it to your windowing backend (or use `ForgeViewportBackend_GLFW::SetViewportCursor`, which manages main and all secondary OS windows).
- **ImGui-Style Drag-to-Dock**:
  - Call `forge::DockSpace(1, ForgeVec2(winW, winH), &ctx)` at the root each frame (`ForgeContext::GetActiveDockSpaceId()` tracks per-viewport dockspaces cleanly without clobbering).
  - Dragging a `BeginWindow` title bar over any leaf displays the 5-button `HitTestDockCompass` + `DrawDockDropPreview` in a deferred top-most pass (`QueueDockCompassOverlay` / `FlushDockCompassOverlay`) and docks/splits via `DockWindowAt` on release (rejecting self-splits and collapsing empty splits first).
  - Use `GetWindowDockNode(title)` + `GetDockNodeRect(nodeId)` to snap docked windows into their leaf bounds.
  - Use `DrawDockNodeTabBar(nodeId, &activeTab, &outUndockedName, &ctx, &outClosedName)` for multi-window tab strips (`>10px` drag automatically undocks; `outClosedName` enables per-tab close `×` buttons) and `CollapseEmptyDockNodes()` to clean up empty splits.
- **Draggable `Splitter` & Resizable Tables**: Call `forge::Splitter(id, bounds, &ratio, dir)` for live split panes with hover grip dots. `BeginTable` headers expose draggable `6px` column dividers with persisted widths and alternating zebra row stripes.
- **`.ini` Layout Persistence**: `SaveIniSettingsToDisk` / `LoadIniSettingsFromDisk` (and `SaveLayoutToMemory` / `LoadLayoutFromMemory`) persist dock nodes (`Node=`), docked windows (`Win=`), floating window rects (`WinRect=` via `RegisterWindowRect` / `GetSavedWindowRect`), collapsed state (`WinCollapsed=`), detached OS viewports (`Viewport=` & `WinViewport=`), and table column widths (`Table=`).
- **Direct Widget Editing & Debug Overlay**:
  - `TextInput`: click-to-place caret, `Left`/`Right` arrow navigation, `Backspace`/`Delete` at caret.
  - `SliderFloat`: **Ctrl+click** to type an exact numeric value (`Enter` commits clamped to `[min, max]`, `Escape` cancels).
  - `DrawLayoutDebugOverlay(enabled)`: zero-heap bounding box overlay with hover tooltip showing `ForgeID`, position, and size (`F3` in `ForgeWindowedDemo`; `F5` Reset Layout, `F6` Reopen All Windows, `F7` Pop-out/Re-attach Viewport, `F12` Screenshot).
