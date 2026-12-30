# ForgeUI v0.1.2

Source-compatible hotfix release over `v0.1.1` (recompile required — `ForgeContext`, `ForgeTheme`, `ForgeDrawCache`, and `ForgeCachedRegion` gained fields).

## Changes
- **`ForgeWindowFlags::NoTitleBar` (`1 << 3`):** Hides the title bar, divider, collapse, and close chrome in `BeginWindow(...)` and single-panel detached viewports, reclaims `windowHeaderHeight` for body content (clearing the top 1 px border), cancels mid-drag header drags, removes invisible `38px` tab-merge header bands on single-panel `NoTitleBar` drop targets, and keeps 8-way resize active unless `NoResize` is also set.
- **Floating Window, Popup & Modal Input Blocking:** Per-context zero-heap top-most window gating on `ForgeContext` (`SubmitHoveredWindow`, `BeginInputWindow`, `EndInputWindow`, `GetHoveredWindowID`, `IsInputAllowedForWindow`, `IsInputAllowedForCurrentWindow`). Overlapping in-viewport windows, collapsed headers, resize grips, `BeginPopup`, `FlushPendingPopup`, and `ModalDialog` backdrops block hover, clicks, context menus, tab bars, editor controls, and scroll wheel (`scrollDelta.y` consumed) from leaking behind them while letting active drags finish uninterrupted.
- **Translucent Theme Border Alpha:** Replaced `ColorWithAlpha(theme.border, ...)` with `ScaleAlpha(theme.border, ...)` in `TextInput`, `FlushPendingPopup`, `Dropdown`, and `BeginPopup` so semi-transparent theme borders preserve scaled alpha.
- **Content-Hugging `BeginCard` / `EndCard`:** Immediate-mode auto-height card container using single-pass `PatchRoundedBoxHeight()` (starts at a 2 px single-quad SDF box so frame 1 expands cleanly without band distortion), fixed 64-slot height pool for 9-slice skins, returning outer height and advancing parent cursor.
- **`BeginRow()` Wrap & Shrink (`ForgeRowFlags`):** Opt-in `ForgeRowFlags::Wrap` (per-line auto-height vertical centering) and `ForgeRowFlags::Shrink` (clamps `Button`, `SliderFloat`, `TextInput`, `Dropdown`, and `BeginCard` widths to remaining row width), plus `GetRemainingRowWidth()`.
- **Configurable Dock Capacities:** Single `#ifndef`-overridable `FORGE_MAX_DOCK_WINDOWS` (`32`) and `FORGE_MAX_DOCK_NODES` (`64`) in `ForgeEditorWidgets.h` shared with `ForgeViewportCoordinator::MAX_WINDOWS` (zero heap).
- **Dedicated Unclipped Overlay Draw List:** `ForgeContext::m_overlayDrawList` (`GetOverlayDrawList()`, `SetAutoMergeOverlay(true)` default, `BeginOverlayDraw()`/`EndOverlayDraw()`, `ForgeDrawList::MergeFrom()`). Routes `FlushPendingPopup`, `SetTooltip`, `BeginTooltip`/`EndTooltip`, `BeginPopup`/`EndPopup`, and `FlushDockCompassOverlay` unclipped on top of `m_drawList`.
- **`DrawDockNodeTabBar()` Color Slots & Overflow Scroll:** Added `dockTabMinWidth`, `dockTabMaxWidth`, `dockTabInactiveBg`, `dockTabActiveBg`, and `dockTabHoverBg` on `ForgeTheme` (negative alpha inherits `widgetBase`/`widgetActive`/`widgetHover`), plus fixed per-node `scrollX`, clip rect, `<` / `>` scroll buttons, wheel scrolling, visibility culling, and scroll-adjusted hit-test/reorder.
- **Cursor-Relative `BeginRetainedPanel()`:** Tracks `origin` in `ForgeCachedRegion`, passes `GetLayoutCursor()` through `ForgeDrawCache::BeginRegion(...)`, and translates replayed vertices and non-unclipped clip rects by `(dx, dy)` in `ForgeDrawList::AppendCachedSlice(...)` with zero cache misses.
- **Native `forge::ToggleSwitch`:** POD `ForgeToggleSwitchStyle` (`FromTheme`), `ForgeAnimTable` thumb slide, 9-slice skins, `PushScale`, `Disabled`, focus ring, and `labelPlacement` support.

## Verification & Stress Test
- **`ForgeCoreTests`:** **103 / 103** passed (+11 vs `v0.1.1`: `Widgets_WindowNoTitleBar`, `Viewport_DetachedNoTitleBar`, `Widgets_FloatingWindowInputBlocking`, `Widgets_BorderAlphaPreservation`, `Widgets_BeginCardContentHugging`, `Widgets_RowWrapAndShrink`, `Widgets_ConfigurableDockCaps`, `Widgets_OverlayDrawListUnclippedAndAutoMerge`, `Widgets_DockTabBarColorsAndOverflowScroll`, `Widgets_RetainedPanelCursorRelativeReplay`, `Widgets_ToggleSwitchInteractionAndAnim`)
- **`ForgeStressTest` (100,001 elements):** `4.226 ms` single-core layout (`23.67M elems/sec`), `3.357 ms` parallel vertex gen, `8` DC, **`0`** steady-state allocs, `0.17 MiB` initial RAM (`37.20 MiB` warmed)
- **`ForgeUI.lib` symbol check:** `SYMBOL_LEAKS=0` (`glfw`, `GetCursorPos`, `GetAsyncKeyState`, `HWND`)
- **`ForgeBenchmark`:** Not re-run for this hotfix (see `v0.1.1` for full OpenGL 3.3 vs Dear ImGui v1.91.8 numbers).

**Full Changelog:** https://github.com/TimeEngineOrg/ForgeUI/compare/v0.1.1...v0.1.2
