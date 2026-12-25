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
| Vulkan | Vulkan (requires SDK) | `-DFORGE_ENABLE_VULKAN=ON -DFORGE_ENABLE_OPENGL=OFF -DFORGE_ENABLE_DX11=OFF` |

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

// Host-agnostic memory persistence (or optional disk helpers)
char buf[4096];
size_t bytes = forge::SaveLayoutToMemory(buf, sizeof(buf));
forge::LoadLayoutFromMemory(std::string_view(buf, bytes));
forge::SaveIniSettingsToDisk("layout.ini");
forge::LoadIniSettingsFromDisk("layout.ini");
```

---

## 9. Multi-Viewport Interface (Opt-In)

When compiled with `-DFORGE_ENABLE_MULTI_VIEWPORT=ON`, implement `forge::IForgeViewportBackend` (`include/ForgeUI/Render/IForgeViewportBackend.h`) to manage detached OS windows and secondary swapchains.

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
ctx.GetTheme().focusRingColor = forge::ForgeColor::FromHex(0xE89434E6);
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

*Unit tests: OpenGL 3.3 `59/59`, DX11 `58/58`, GLES 3.00 `59/59`. 100k-element `ForgeStressTest`: `1.20 MiB` initial RAM, `2.823 ms` (`35.42 M elem/sec`), `0` steady-state allocations, `2.390 ms` parallel vertex gen, `37.42 MiB` warmed RAM.*

### Showcase Demo CLI Flags

`ForgeWindowedDemo.exe` supports deterministic captures:
- `--screenshot` — capture after warmup
- `--tab=0|1|2|3` — select initial tab (`Display`, `Audio`, `Dynamics`, `Presets`)
- `--open-dropdown` — open dropdown on launch
- `--out=<path>` — output BMP path
