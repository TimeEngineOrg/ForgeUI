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

## 10. Performance Best Practices

- Keep per-frame code allocation-free; check `ctx.GetFrameAllocCount()` in tests/profilers.
- Prefer fused `AddRoundedRectWithBorder` / `AddRoundedRectWithBorderGradient` (single 32-byte quad, lossless RGBA8 border color packed with zero extra vertex bytes) over separate fill + border calls.
- Wrap loop-generated widgets with `ctx.PushID(i)` / `ctx.PopID()`.
- Use `CollapsingHeader(label, defaultOpen)` without manual static booleans — ForgeUI tracks open state per ID inside a fixed-capacity table.
- Reuse registered `ForgeFontHandle`s so text stays batched in the minimum number of draw calls.

### Verified Performance Summary (`ForgeBenchmark`, OpenGL 3.3 Core, `1280×720`, Intel UHD 770)

| Workload | ForgeUI | Dear ImGui v1.91.8 | Speedup / Delta |
| :--- | :--- | :--- | :--- |
| **Showcase 2-Window UI** | `1 DC` / `0.095 ms` CPU / `0.491 ms` GPU / `64.7 KiB` | `6 DC` / `0.125 ms` CPU / `0.268 ms` GPU / `67.3 KiB` | `1.31×` CPU, `0.55×` GPU, `1.04×` smaller |
| **10,000 Rounded Cards + Borders** | `1 DC` / `0.471 ms` CPU / `0.530 ms` GPU / `1,367.2 KiB` | `7 DC` / `4.821 ms` CPU / `5.044 ms` GPU / `10,742.2 KiB` | **`10.23×` CPU, `9.51×` GPU, `7.86×` smaller** |
| **50,000 Clipped Buttons (`PushID`)** | `1 DC` / `0.508 ms` CPU / `0.113 ms` GPU / `17.1 KiB` | `2 DC` / `2.647 ms` CPU / `0.179 ms` GPU / `12.9 KiB` | **`5.21×` CPU, `1.59×` GPU**, fewer V/I (`500/750` vs `568/930`) |
| **50,000 Raw Unclipped Buttons** | `4 DC` / `2.153 ms` CPU / `0.931 ms` GPU / `6,835.9 KiB` | `7 DC` / `4.939 ms` CPU / `4.238 ms` GPU / `10,742.2 KiB` | **`2.29×` CPU, `4.55×` GPU, `1.57×` smaller** |

*Unit tests: OpenGL 3.3 `38/38`, DX11 `37/37`, GLES 3.00 `38/38`. 100k-element stress test: `2.666 ms` (`37.51 M elem/sec`), `0` steady-state allocations, `2.342 ms` parallel vertex gen.*

### Showcase Demo CLI Flags

`ForgeWindowedDemo.exe` supports deterministic captures:
- `--screenshot` — capture after warmup
- `--tab=0|1|2|3` — select initial tab (`Display`, `Audio`, `Dynamics`, `Presets`)
- `--open-dropdown` — open dropdown on launch
- `--out=<path>` — output BMP path
