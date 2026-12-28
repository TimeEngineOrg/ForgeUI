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

### Window Collapse, Closeable Docked Tabs & Auto-Scrollbar
- `BeginWindow(title, &x, &y, &w, &h, &open)` provides a header collapse toggle (`−` / chevron), optional close (`×`) button, automatic `UndockWindow` + `CollapseEmptyDockNodes` on close, and an **automatic vertical scrollbar** (`AutoHide` by default, wheel scrolling, draggable thumb, track-click jump, dynamic `contentW` reservation).
- Query or restore collapse state with `IsWindowCollapsed`, `SetWindowCollapsed`, and `GetWindowExpandedHeight` (persisted in `.ini` as `WinCollapsed=<name>,<0|1>,<expandedH>`).
- Pass `std::string_view* outClosedName` to `DrawDockNodeTabBar` to enable per-tab close (`×`) buttons.

### Nested Relative UI Scaling
```cpp
forge::PushScale(1.5f);      // 1.5×
forge::PushScale(2.0f);      // 3.0× effective (clamped [0.25f, 4.0f])
forge::Button("Scaled", {100.0f, 30.0f}); // lays out as 300×90
forge::PopScale();           // back to 1.5×
forge::PopScale();           // back to 1.0×
```

### Configurable Window & Scroll Chrome (`ForgeTheme`)
Adjust `windowHeaderHeight`, `windowMinWidth`, `windowMinHeight`, `windowPaddingX`, `windowPaddingY`, `windowEdgeGrip`, `windowCornerGrip`, and `scrollWheelStep` directly on `ForgeTheme` (all widgets read `ctx->GetTheme()` with zero hardcoded color literals).

### Multi-Viewport Manager & GLFW Adapter (`FORGE_ENABLE_MULTI_VIEWPORT=ON`)
- Implement `forge::IForgeViewportBackend` (`include/ForgeUI/Render/IForgeViewportBackend.h`) or use the header-only OpenGL 3.3 Core adapter `forge::ForgeViewportBackend_GLFW` (`include/ForgeUI/Platform/ForgeViewport_GLFW.h`, configured with `ForgeViewportGLFWConfig`).
- Coordinate secondary OS windows, virtual desktop coordinates (`ScreenToLocal` / `LocalToScreen` / `FindViewportAtScreenPos`), non-fighting geometry updates (`SyncViewportGeometry`), per-monitor DPI (`UpdateMonitorDPI`), and clean shutdown (`DestroyAllSecondary`) with `forge::ForgeViewportManager` (`include/ForgeUI/Render/ForgeViewportManager.h`).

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
Combine `ForgeSignalTable` versions with `ForgeDrawCache` so unchanged panels replay their compacted draw slices in O(1) without re-running layout or widget vertex generation:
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
| **Matching Showcase UI (`SingleDrawCall`)** | `1 DC` / `0.086 ms` CPU / `0.741 ms` GPU / `108.0 KiB` / `1.20 MiB` RAM | `9 DC` / `0.077 ms` CPU / `0.291 ms` GPU / `121.6 KiB` / `0.40 MiB` RAM | `1 vs 9 DC`, `1.13×` smaller buf |
| **Matching Showcase UI (`SpecializedFastPath`)** | `46 DC` / `0.042 ms` CPU / `0.522 ms` GPU / `108.0 KiB` / `1.20 MiB` RAM | `9 DC` / `0.077 ms` CPU / `0.293 ms` GPU / `121.6 KiB` / `0.40 MiB` RAM | **`1.85×` CPU**, `1.13×` smaller buf |
| **10,000 Rounded Cards + Borders (DrawList)** | `1 DC` / `0.356 ms` CPU / `0.523 ms` GPU / `1,367.2 KiB` / `3.25 MiB` RAM | `7 DC` / `3.484 ms` CPU / `3.625 ms` GPU / `10,742.2 KiB` / `13.11 MiB` (`18.00` peak) | **`9.80×` CPU, `6.93×` GPU, `7.86×` buf, `4.03×` less RAM** |
| **10,000 Rounded Cards (D-GUI SceneBuffer, 1 dirty/frame)** | `1 DC` / `0.051 ms` CPU / `0.522 ms` GPU / `32 B/frame` (`312.5 KiB`) / `0.34 MiB` RAM | `7 DC` / `3.484 ms` CPU / `3.625 ms` GPU / `10,742.2 KiB` / `13.11 MiB` (`18.00` peak) | **`68.3×` CPU, `6.94×` GPU, `34.4×` buf, `38.6×` less RAM** |
| **50,000 Clipped Buttons (`PushID`)** | `1 DC` / `0.445 ms` CPU / `0.064 ms` GPU / `17.1 KiB` / `3.25 MiB` RAM | `2 DC` / `1.769 ms` CPU / `0.096 ms` GPU / `12.9 KiB` / `13.13 MiB` (`18.00` peak) | **`3.97×` CPU, `1.49×` GPU, `4.04×` less RAM** |
| **50,000 Raw Unclipped Buttons** | `4 DC` / `1.496 ms` CPU / `0.861 ms` GPU / `6,835.9 KiB` / `9.81 MiB` RAM | `7 DC` / `3.376 ms` CPU / `4.067 ms` GPU / `10,742.2 KiB` / `13.13 MiB` (`18.00` peak) | **`2.26×` CPU, `4.72×` GPU, `1.57×` buf, `1.34×` less RAM** |
| **100,000 Stress Elements (raw rounded quads)** | `7 DC` / `3.108 ms` CPU / `1.216 ms` GPU / `13,671.9 KiB` / `18.56 MiB` RAM | `13 DC` / `6.900 ms` CPU / `8.244 ms` GPU / `21,484.4 KiB` / `29.02 MiB` (`40.01` peak) | **`2.22×` CPU, `6.78×` GPU, `1.57×` buf, `1.56×` less RAM (`2.16×` vs peak)** |
| **Radial Menu (8-Slice Wheel)** | `20 DC` / `0.047 ms` CPU / `1.018 ms` GPU / `380` verts / `13.0 KiB` | `1 DC` / `0.051 ms` CPU / `0.112 ms` GPU / `1,714` verts / `46.2 KiB` | **`4.5×` fewer verts, `3.6×` smaller buf** |
| **Gameplay HUD (Compass/Map/Vitals/CDs)** | `3 DC` / `0.017 ms` CPU / `0.073 ms` GPU / `568` verts / `19.4 KiB` | `1 DC` / `0.045 ms` CPU / `0.064 ms` GPU / `1,346` verts / `34.0 KiB` | **`2.65×` faster CPU, `2.37×` fewer verts** |
| **AAAA In-Game Settings Menu** | `2 DC` / `0.029 ms` CPU / `0.210 ms` GPU / `1,008` verts / `34.5 KiB` | `2 DC` / `0.041 ms` CPU / `0.110 ms` GPU / `1,044` verts / `24.0 KiB` | **`1.41×` faster CPU, `2 vs 2 DC`** |

*Unit tests: OpenGL 3.3 `59/59`, DX11 `58/58`, GLES 3.00 `59/59`. 100k-element `ForgeStressTest`: `1.20 MiB` initial RAM, `2.823 ms` (`35.42 M elem/sec`), `0` steady-state allocations, `2.390 ms` parallel vertex gen, `37.42 MiB` warmed RAM.*

### Showcase Demo CLI Flags

`ForgeWindowedDemo.exe` supports deterministic captures:
- `--screenshot` — capture after warmup
- `--tab=0|1|2|3` — select initial tab (`Display`, `Audio`, `Dynamics`, `Presets`)
- `--open-dropdown` — open dropdown on launch
- `--out=<path>` — output BMP path

---

## 14. Pitch-Black Slate Glassy Theme, Image Skins & UE5/ECS Customization

### Default Theme & Global Skinning (`ForgeTheme` + `ForgeNineSlice`)
ForgeUI ships with 4 refined dark presets plus `Light()` and `Cyberpunk()`:
- `ForgeTheme::Dark()` / `Glass()` / `ObsidianIndigo()` — Linear-inspired (`#0B0F19` / `#111827` / `#5E6AD2`, default)
- `ForgeTheme::DeepCanvasSky()` — Zed-inspired (`#0F1117` / `#161821` / `#38BDF8`)
- `ForgeTheme::CarbonCoral()` — Raycast-inspired (`#0D0D0E` / `#161618` / `#FF6363`)
- `ForgeTheme::MonochromeSlate()` — Pitch-black monochrome obsidian slate

Mix themes per panel or per widget with `forge::PushTheme(theme)` / `forge::PopTheme()` (16-deep fixed stack, zero heap allocations), or pass a custom `Forge*Style` struct directly.

Every core widget accepts an optional POD style struct (`ForgeButtonStyle`, `ForgeSliderStyle`, `ForgeCheckboxStyle`, `ForgePanelStyle`, `ForgeScrollbarStyle`, `ForgeTextInputStyle`, `ForgeDropdownStyle`, `ForgeTabBarStyle`, `ForgeProgressBarStyle`). Passing `{}` automatically resolves colors, rounding, borders, and optional 9-slice image skins from `ctx->GetTheme()`:

```cpp
forge::ForgeTheme theme = forge::ForgeTheme::Dark();
theme.buttonNormalSkin = { myTex, {0,0}, {1,1}, {8,8,8,8}, {0.25f,0.25f,0.25f,0.25f} };
ctx.SetTheme(theme); // bumps themeVersion -> invalidates BeginRetainedPanel cache automatically
```

### Container Centering, Row Alignment & UE5 `Bare` Slider
```cpp
forge::BeginPanel("Menu", forge::ForgeDimension::Px(400), forge::ForgeDimension::Px(300));
    forge::BeginCenter();
        forge::Button("Play", forge::ForgeDimension::Px(140), forge::ForgeDimension::Px(36));
    forge::EndCenter();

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

- **8-Way Window Resizing & Clipping**: `BeginWindow` supports dragging all 4 edges (`ResizeEW` / `ResizeNS`) and 4 corners (`ResizeNWSE` / `ResizeNESW`), clamps to `160x100` and the root viewport, clips body contents via `PushClipRect` / `PopClipRect`, highlights the active border, and renders a close (`×`) button when `bool* open != nullptr`.
- **OS Cursor Sync**: Poll `ctx.GetMouseCursor()` each frame and map it to your windowing backend (e.g. `glfwSetCursor` in `examples/WindowedDemo/main.cpp`).
- **ImGui-Style Drag-to-Dock**:
  - Call `forge::DockSpace(1, ForgeVec2(winW, winH), &ctx)` at the root each frame.
  - Dragging a `BeginWindow` title bar over any leaf displays the 5-zone `DrawDockCompass` + `DrawDockDropPreview` and docks/splits via `DockWindowAt` on release.
  - Use `GetWindowDockNode(title)` + `GetDockNodeRect(nodeId)` to snap docked windows into their leaf bounds.
  - Use `DrawDockNodeTabBar(nodeId, &activeTab)` for multi-window tab strips (`>10px` drag automatically undocks) and `CollapseEmptyDockNodes()` to clean up empty splits.
- **Draggable `Splitter` & Resizable Tables**: Call `forge::Splitter(id, bounds, &ratio, dir)` for live split panes with hover grip dots. `BeginTable` headers expose draggable `6px` column dividers with persisted widths and alternating zebra row stripes.
- **`.ini` Layout Persistence**: `SaveIniSettingsToDisk` / `LoadIniSettingsFromDisk` (and `SaveLayoutToMemory` / `LoadLayoutFromMemory`) persist dock nodes (`Node=`), docked windows (`Win=`), floating window rects (`WinRect=` via `RegisterWindowRect` / `GetSavedWindowRect`), and table column widths (`Table=`).
- **Direct Widget Editing & Debug Overlay**:
  - `TextInput`: click-to-place caret, `Left`/`Right` arrow navigation, `Backspace`/`Delete` at caret.
  - `SliderFloat`: **Ctrl+click** to type an exact numeric value (`Enter` commits clamped to `[min, max]`, `Escape` cancels).
  - `DrawLayoutDebugOverlay(enabled)`: zero-heap bounding box overlay with hover tooltip showing `ForgeID`, position, and size (`F3` in `ForgeWindowedDemo`).
