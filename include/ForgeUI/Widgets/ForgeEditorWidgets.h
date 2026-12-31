#pragma once

#include "ForgeWidgets.h"
#include "../Render/ForgeViewportManager.h"
#include <cstddef>
#include <cstdint>
#include <string_view>

#ifndef FORGE_MAX_DOCK_WINDOWS
#define FORGE_MAX_DOCK_WINDOWS 32
#endif
#ifndef FORGE_MAX_DOCK_NODES
#define FORGE_MAX_DOCK_NODES 64
#endif
// Maximum size (in bytes, including the terminating null) of a window/panel name buffer.
// The old hard-coded 48 silently truncated real titles in CopyStringView and then broke the
// exact std::string_view comparisons used for dock / flag / collapse / viewport lookups, so
// every window-name buffer must use this single, larger size.
#ifndef FORGE_MAX_WINDOW_NAME_LEN
#define FORGE_MAX_WINDOW_NAME_LEN 128
#endif

namespace forge {

// -----------------------------------------------------------------------------
// Docking and Drag-Drop Types
// -----------------------------------------------------------------------------
struct ForgeDragDropPayload {
    char type[32] = {};
    uint8_t data[256] = {};
    size_t dataSize = 0;
    bool active = false;
};

enum class ForgeSplitDir : uint8_t {
    None = 0,
    Left,
    Right,
    Up,
    Down
};

struct ForgeDockNodeInfo {
    uint32_t id = 0;
    ForgeRect bounds = {0.0f, 0.0f, 0.0f, 0.0f};
    ForgeSplitDir splitDir = ForgeSplitDir::None;
    float splitRatio = 0.5f;
    uint32_t childA = 0;
    uint32_t childB = 0;
    bool active = false;
};

// Internal container cursor bridge shared with ForgeWidgets.cpp.
ForgeVec2 AllocateSlot(float width, float height, ForgeContext* ctx = nullptr) noexcept;
float GetContentWidth(ForgeContext* ctx = nullptr) noexcept;
void PushContainerLayout(float startX, float startY, float contentW, float gap, bool isRow) noexcept;
void PopContainerLayout() noexcept;
ForgeVec2 GetLayoutCursor() noexcept;
void SetLayoutCursor(const ForgeVec2& pos) noexcept;

// -----------------------------------------------------------------------------
// Popups, Context Menus, and Tooltips
// -----------------------------------------------------------------------------
void OpenPopup(std::string_view strId, ForgeContext* ctx = nullptr) noexcept;
void OpenPopup(ForgeID id, ForgeContext* ctx = nullptr) noexcept;
bool IsPopupOpen(std::string_view strId, ForgeContext* ctx = nullptr) noexcept;
bool BeginPopup(std::string_view strId, ForgeContext* ctx = nullptr);
bool BeginPopupContextWindow(std::string_view strId = "ContextWindow", int32_t mouseButton = 1, ForgeContext* ctx = nullptr);
bool BeginPopupContextItem(std::string_view strId = "ContextItem", int32_t mouseButton = 1, ForgeContext* ctx = nullptr);
void EndPopup(ForgeContext* ctx = nullptr);
void CloseCurrentPopup(ForgeContext* ctx = nullptr) noexcept;

bool BeginTooltip(ForgeContext* ctx = nullptr);
void EndTooltip(ForgeContext* ctx = nullptr);
void SetTooltip(std::string_view text, ForgeContext* ctx = nullptr);

// -----------------------------------------------------------------------------
// Core Editor Controls
// -----------------------------------------------------------------------------
bool InvisibleButton(std::string_view id, const ForgeVec2& size, ForgeContext* ctx = nullptr);
bool ImageButton(std::string_view id, ForgeTextureHandle texture, const ForgeVec2& size,
                 const ForgeVec2& uv0 = {0.0f, 0.0f}, const ForgeVec2& uv1 = {1.0f, 1.0f},
                 ForgeContext* ctx = nullptr);

bool RadioButton(std::string_view label, bool active, ForgeContext* ctx = nullptr);
bool RadioButton(std::string_view label, int32_t* value, int32_t buttonValue, ForgeContext* ctx = nullptr);

bool Selectable(std::string_view label, bool selected = false, const ForgeVec2& size = {0.0f, 0.0f}, ForgeContext* ctx = nullptr);
bool Selectable(std::string_view label, bool* selected, const ForgeVec2& size = {0.0f, 0.0f}, ForgeContext* ctx = nullptr);

bool ColorButton(std::string_view descId, const ForgeColor& color, const ForgeVec2& size = {24.0f, 24.0f}, ForgeContext* ctx = nullptr);

bool DragFloat(std::string_view label, float* value, float speed = 0.1f, float minVal = 0.0f, float maxVal = 0.0f,
               const char* format = "%.2f", ForgeContext* ctx = nullptr);
bool DragFloat2(std::string_view label, float values[2], float speed = 0.1f, float minVal = 0.0f, float maxVal = 0.0f,
                const char* format = "%.2f", ForgeContext* ctx = nullptr);
bool DragFloat3(std::string_view label, float values[3], float speed = 0.1f, float minVal = 0.0f, float maxVal = 0.0f,
                const char* format = "%.2f", ForgeContext* ctx = nullptr);
bool DragFloat4(std::string_view label, float values[4], float speed = 0.1f, float minVal = 0.0f, float maxVal = 0.0f,
                const char* format = "%.2f", ForgeContext* ctx = nullptr);
bool DragInt(std::string_view label, int32_t* value, float speed = 1.0f, int32_t minVal = 0, int32_t maxVal = 0,
             ForgeContext* ctx = nullptr);

bool InputInt(std::string_view label, int32_t* value, int32_t step = 1, int32_t stepFast = 10, ForgeContext* ctx = nullptr);
bool InputTextWithHint(std::string_view label, std::string_view hint, char* buffer, size_t bufferCapacity,
                       const ForgeDimension& width = ForgeDimension::Px(200.0f), ForgeContext* ctx = nullptr);
bool InputTextMultiline(std::string_view label, char* buffer, size_t bufferCapacity,
                        const ForgeVec2& size = {260.0f, 100.0f}, ForgeContext* ctx = nullptr);

bool BeginCombo(std::string_view label, std::string_view previewValue, const ForgeDimension& width = ForgeDimension::Px(200.0f),
                ForgeContext* ctx = nullptr);
void EndCombo(ForgeContext* ctx = nullptr);

bool BeginTabBar(std::string_view id, ForgeContext* ctx = nullptr);
bool BeginTabItem(std::string_view label, bool* open = nullptr, ForgeContext* ctx = nullptr);
void EndTabItem(ForgeContext* ctx = nullptr);
void EndTabBar(ForgeContext* ctx = nullptr);

// -----------------------------------------------------------------------------
// Menus, Trees, Tables, and Drag-Drop
// -----------------------------------------------------------------------------
bool BeginMenuBar(ForgeContext* ctx = nullptr);
void EndMenuBar(ForgeContext* ctx = nullptr);
bool BeginMenu(std::string_view label, bool enabled = true, ForgeContext* ctx = nullptr);
void EndMenu(ForgeContext* ctx = nullptr);
bool MenuItem(std::string_view label, std::string_view shortcut = "", bool selected = false,
              bool enabled = true, ForgeContext* ctx = nullptr);
bool MenuItem(std::string_view label, std::string_view shortcut, bool* selected,
              bool enabled = true, ForgeContext* ctx = nullptr);

void SetNextItemOpen(bool isOpen, ForgeContext* ctx = nullptr) noexcept;
bool TreeNodeEx(std::string_view label, bool defaultOpen = false, bool isLeaf = false, ForgeContext* ctx = nullptr);
void TreePop(ForgeContext* ctx = nullptr);

bool BeginTable(std::string_view id, int32_t columnCount, float outerWidth = 0.0f, ForgeContext* ctx = nullptr);
void TableSetupColumn(std::string_view label, float initWidthOrWeight = 0.0f, ForgeContext* ctx = nullptr);
void TableHeadersRow(ForgeContext* ctx = nullptr);
void TableNextRow(float minRowHeight = 24.0f, ForgeContext* ctx = nullptr);
bool TableNextColumn(ForgeContext* ctx = nullptr);
void EndTable(ForgeContext* ctx = nullptr);

bool BeginDragDropSource(ForgeContext* ctx = nullptr);
bool SetDragDropPayload(std::string_view type, const void* data, size_t size, ForgeContext* ctx = nullptr);
void EndDragDropSource(ForgeContext* ctx = nullptr);
bool BeginDragDropTarget(ForgeContext* ctx = nullptr);
const ForgeDragDropPayload* AcceptDragDropPayload(std::string_view type, ForgeContext* ctx = nullptr);
void EndDragDropTarget(ForgeContext* ctx = nullptr);
const ForgeDragDropPayload* GetDragDropPayload(ForgeContext* ctx = nullptr) noexcept;

// -----------------------------------------------------------------------------
// Docking and Layout Persistence
// -----------------------------------------------------------------------------
enum class ForgeDockDropZone : uint8_t {
    None = 0,
    Center,
    Left,
    Right,
    Top,
    Bottom
};

bool Splitter(std::string_view idStr, const ForgeRect& parentBounds, float* ratio, ForgeSplitDir dir,
              float minRatio = 0.1f, float maxRatio = 0.9f, ForgeContext* ctx = nullptr);

uint32_t DockSpace(uint32_t id, const ForgeVec2& size = {0.0f, 0.0f}, ForgeContext* ctx = nullptr,
                   const ForgeVec2& origin = {0.0f, 0.0f});
void DockBuilderRemoveNode(uint32_t nodeId, ForgeContext* ctx = nullptr) noexcept;
void DockBuilderAddNode(uint32_t nodeId, ForgeContext* ctx = nullptr) noexcept;
void DockBuilderSetNodeSize(uint32_t nodeId, const ForgeVec2& size, ForgeContext* ctx = nullptr) noexcept;
uint32_t DockBuilderSplitNode(uint32_t nodeId, ForgeSplitDir dir, float sizeRatio,
                              uint32_t* outIdAtDir, uint32_t* outIdOpposite, ForgeContext* ctx = nullptr) noexcept;
void DockBuilderDockWindow(std::string_view windowName, uint32_t nodeId, ForgeContext* ctx = nullptr) noexcept;
void DockBuilderFinish(uint32_t nodeId, ForgeContext* ctx = nullptr) noexcept;
ForgeRect GetDockNodeRect(uint32_t nodeId, ForgeContext* ctx = nullptr) noexcept;
uint32_t GetActiveDockSpaceId() noexcept;
uint32_t DockFindLeafAt(uint32_t rootId, ForgeVec2 pos, ForgeDockDropZone* outZone = nullptr) noexcept;
ForgeDockDropZone HitTestDockCompass(uint32_t nodeId, ForgeVec2 pos, ForgeContext* ctx = nullptr) noexcept;
ForgeDockDropZone HitTestDockDropZone(uint32_t nodeId, ForgeVec2 pos, ForgeContext* ctx = nullptr) noexcept;
void RegisterFloatingWindow(std::string_view windowName, const ForgeRect& bounds, ForgeContext* ctx = nullptr) noexcept;
bool FindFloatingWindowDropTarget(std::string_view draggedName, ForgeVec2 pos,
                                  std::string_view* outTargetName, ForgeDockDropZone* outZone,
                                  ForgeRect* outTargetBounds = nullptr, ForgeContext* ctx = nullptr) noexcept;
void QueueDockCompassOverlayForRect(uint32_t rootDockSpaceId, const ForgeRect& bounds,
                                    ForgeDockDropZone activeZone, bool isTabHeader = false) noexcept;
void DrawDockCompassForRect(const ForgeRect& bounds, ForgeDockDropZone activeZone,
                            ForgeContext* ctx = nullptr, bool isTabHeader = false) noexcept;
void SetDockWindowFlags(std::string_view windowName, ForgeWindowFlags flags) noexcept;
ForgeWindowFlags GetDockWindowFlags(std::string_view windowName) noexcept;
bool DockLeafHasOnlyWindow(uint32_t nodeId, std::string_view windowName) noexcept;
size_t GetDockNodeWindowCount(uint32_t nodeId) noexcept;
void DrawDockDropPreview(uint32_t nodeId, ForgeDockDropZone zone, ForgeContext* ctx = nullptr) noexcept;
void DrawDockDropPreviewRect(const ForgeRect& bounds, ForgeDockDropZone zone, ForgeContext* ctx = nullptr,
                             bool isTabHeader = false) noexcept;
void QueueDockCompassOverlay(uint32_t nodeId, ForgeDockDropZone activeZone) noexcept;
void FlushDockCompassOverlay(ForgeContext* ctx = nullptr) noexcept;
uint32_t DockWindowAt(std::string_view windowName, uint32_t targetNodeId, ForgeDockDropZone zone,
                      float splitRatio = 0.5f, ForgeContext* ctx = nullptr) noexcept;
uint32_t DockFloatingWindowOnto(std::string_view windowName, std::string_view targetFloatingName,
                                ForgeDockDropZone zone, float splitRatio = 0.5f,
                                ForgeContext* ctx = nullptr) noexcept;
bool UndockWindow(std::string_view windowName, ForgeContext* ctx = nullptr) noexcept;
uint32_t GetWindowDockNode(std::string_view windowName, ForgeContext* ctx = nullptr) noexcept;
void ClearDockLayout(ForgeContext* ctx = nullptr) noexcept;
void RegisterWindowRect(std::string_view windowName, const ForgeRect& rect, ForgeContext* ctx = nullptr) noexcept;
bool GetSavedWindowRect(std::string_view windowName, ForgeRect* outRect, ForgeContext* ctx = nullptr) noexcept;
void ClearSavedLayout(ForgeContext* ctx = nullptr) noexcept;
void DrawDockCompass(uint32_t nodeId, ForgeDockDropZone activeZone, ForgeContext* ctx = nullptr) noexcept;
void CollapseEmptyDockNodes(uint32_t rootId = 0, ForgeContext* ctx = nullptr) noexcept;
bool DrawDockNodeTabBar(uint32_t nodeId, int32_t* activeTabIdx, std::string_view* outUndockedName = nullptr,
                        ForgeContext* ctx = nullptr, std::string_view* outClosedName = nullptr);
bool ReorderDockNodeTab(uint32_t nodeId, size_t fromIdx, size_t toIdx) noexcept;
bool IsWindowCollapsed(std::string_view title, ForgeContext* ctx = nullptr) noexcept;
void SetWindowCollapsed(std::string_view title, bool collapsed, float expandedH = 0.0f, ForgeContext* ctx = nullptr) noexcept;
float GetWindowExpandedHeight(std::string_view title, ForgeContext* ctx = nullptr) noexcept;
void DrawLayoutDebugOverlay(bool enabled, ForgeContext* ctx = nullptr);

// -----------------------------------------------------------------------------
// Multi-Viewport Docking Coordinator (fixed-capacity, no platform headers)
// -----------------------------------------------------------------------------
struct ForgeSavedViewportEntry {
    ForgeViewportID id = FORGE_MAIN_VIEWPORT_ID;
    uint32_t dockSpaceId = 0;
    ForgeRect screenRect{};
    ForgeVec2 dpiScale = {1.0f, 1.0f};
    int32_t monitorIndex = 0;
    bool valid = false;
};

struct ForgeViewportHostCallbacks {
    void* userData = nullptr;
    ForgeContext* (*onCreateContext)(void* userData, ForgeViewportID vpId, const ForgeViewportDesc& desc) = nullptr;
    void (*onDestroyContext)(void* userData, ForgeViewportID vpId, ForgeContext* ctx) = nullptr;
    void (*onWindowClosed)(void* userData, std::string_view title) = nullptr;
    void (*onRenderWindowBody)(void* userData, ForgeContext& ctx, std::string_view title,
                               const ForgeRect& bodyRect, ForgeViewportID vpId, const ForgeVec2& dpiScale) = nullptr;
};

class ForgeViewportCoordinator {
public:
    static constexpr size_t MAX_WINDOWS = FORGE_MAX_DOCK_WINDOWS;

    void Initialize(ForgeViewportManager* mgr, ForgeContext* mainCtx, uint32_t mainDockSpaceId = 1,
                    const ForgeViewportHostCallbacks& callbacks = {}) noexcept;
    void SetCallbacks(const ForgeViewportHostCallbacks& callbacks) noexcept { m_cb = callbacks; }
    void SetMainDockSpaceId(uint32_t dockSpaceId) noexcept { m_mainDockSpaceId = dockSpaceId; }
    uint32_t GetMainDockSpaceId() const noexcept { return m_mainDockSpaceId; }

    ForgeViewportID GetWindowViewport(std::string_view title) const noexcept;
    void SetWindowFlags(std::string_view title, ForgeWindowFlags flags) noexcept;
    ForgeWindowFlags GetWindowFlags(std::string_view title) const noexcept;
    bool IsWindowDetached(std::string_view title) const noexcept;
    size_t CountWindowsInViewport(ForgeViewportID vpId) const noexcept;

    bool BeginDetachedWindowDrag(ForgeViewportID vpId, std::string_view title, const ForgeVec2& grabOffset) noexcept;
    bool BeginDetachedWindowResize(ForgeViewportID vpId, uint8_t edgeMask, const ForgeVec2& cursorScreenPos,
                                   const ForgeRect& startRect) noexcept;
    bool TearOffWindow(std::string_view title, const ForgeVec2& screenPos, const ForgeVec2& size,
                       bool beginDrag = false, const ForgeVec2& grabOffset = {0.0f, 0.0f}) noexcept;
    bool DockWindowToViewport(std::string_view title, ForgeViewportID targetVpId, uint32_t targetLeafId,
                              ForgeDockDropZone zone, float splitRatio = 0.5f) noexcept;
    bool ReattachWindowToMain(std::string_view title, float* outX = nullptr, float* outY = nullptr,
                              float* outW = nullptr, float* outH = nullptr) noexcept;

    void TrackMainWindowTearOff(std::string_view title, ForgeID winId,
                                float* posX, float* posY, float* width, float* height,
                                float tearOffMargin = 16.0f) noexcept;
    void BeginSecondaryFrames() noexcept;
    void UpdateDragAndTearOff() noexcept;
    void RenderSecondaryViewports() noexcept;
    void ResetToMain() noexcept;
    void Shutdown() noexcept;

    void SyncPersistenceSnapshot() const noexcept;
    void RestoreSavedViewports() noexcept;
    bool SaveIniToDisk(const char* filename) noexcept;
    bool LoadIniFromDisk(const char* filename) noexcept;

    bool IsDraggingDetached() const noexcept { return m_drag.active && !m_drag.isResizing && m_drag.draggedVpId != FORGE_MAIN_VIEWPORT_ID; }
    bool IsResizingDetached() const noexcept { return m_drag.active && m_drag.isResizing && m_drag.draggedVpId != FORGE_MAIN_VIEWPORT_ID; }
    ForgeViewportID GetDraggedViewportId() const noexcept { return m_drag.active ? m_drag.draggedVpId : FORGE_MAIN_VIEWPORT_ID; }
    ForgeContext* GetSecondaryContext(ForgeViewportID vpId) const noexcept;

private:
    struct WinVpEntry {
        char name[FORGE_MAX_WINDOW_NAME_LEN] = {};
        ForgeViewportID vpId = FORGE_MAIN_VIEWPORT_ID;
        ForgeWindowFlags flags = ForgeWindowFlags::None;
        bool valid = false;
    };
    struct CtxSlot {
        ForgeViewportID vpId = FORGE_MAIN_VIEWPORT_ID;
        ForgeContext* ctx = nullptr;
        bool active = false;
    };
    struct TabStateEntry {
        uint32_t nodeId = 0;
        int32_t activeIdx = 0;
        bool valid = false;
    };
    struct PanelScrollState {
        char name[FORGE_MAX_WINDOW_NAME_LEN] = {};
        float scrollY = 0.0f;
        float lastContentH = 0.0f;
        bool valid = false;
    };
    struct DragState {
        bool active = false;
        bool isResizing = false;
        uint8_t resizeEdgeMask = 0; // 1=L, 2=R, 4=T, 8=B
        ForgeViewportID draggedVpId = FORGE_MAIN_VIEWPORT_ID;
        ForgeViewportID sourceVpId = FORGE_MAIN_VIEWPORT_ID;
        char windowTitle[FORGE_MAX_WINDOW_NAME_LEN] = {};
        ForgeVec2 grabOffset = {0.0f, 0.0f};
        ForgeVec2 resizeStartCursor = {0.0f, 0.0f};
        ForgeRect resizeStartRect{};
    };

    void SetWindowViewportInternal(std::string_view title, ForgeViewportID vpId) noexcept;
    bool IsViewportResizable(ForgeViewportID vpId) const noexcept;
    void RemoveEmptySecondaryViewports() noexcept;
    void DestroySecondaryContext(ForgeViewportID vpId) noexcept;
    ForgeContext* GetOrFindContext(ForgeViewportID vpId) const noexcept;
    uint32_t GetDockSpaceIdForViewport(ForgeViewportID vpId) const noexcept;
    int32_t* GetTabIndexSlot(uint32_t nodeId) noexcept;
    PanelScrollState* GetScrollSlot(std::string_view title) noexcept;
    bool QueryCursorAndButton(ForgeVec2* outScreenPos, bool* outLeftDown) const noexcept;
    void CollectLeafNodes(uint32_t nodeId, uint32_t* outLeafIds, size_t maxLeaves, size_t* outCount) const noexcept;
    size_t CollectNodeWindows(uint32_t nodeId, const char** outNames, size_t maxNames) const noexcept;

    ForgeViewportManager* m_mgr = nullptr;
    ForgeContext* m_mainCtx = nullptr;
    uint32_t m_mainDockSpaceId = 1;
    ForgeViewportHostCallbacks m_cb{};

    WinVpEntry m_winVps[MAX_WINDOWS]{};
    CtxSlot m_ctxSlots[FORGE_MAX_VIEWPORTS]{};
    TabStateEntry m_tabStates[64]{};
    PanelScrollState m_scrollStates[MAX_WINDOWS]{};
    DragState m_drag{};
    ForgeID m_lastTrackedWinId = FORGE_INVALID_ID;
    ForgeVec2 m_lastTrackedGrabOffset = {0.0f, 0.0f};
};

void RegisterSavedViewport(const ForgeSavedViewportEntry& entry) noexcept;
size_t GetSavedViewportCount() noexcept;
const ForgeSavedViewportEntry* GetSavedViewportAt(size_t index) noexcept;
void RegisterSavedWindowViewport(std::string_view windowName, ForgeViewportID vpId) noexcept;
bool GetSavedWindowViewport(std::string_view windowName, ForgeViewportID* outVpId) noexcept;
void ClearSavedViewports() noexcept;
size_t GetDockNodeWindows(uint32_t nodeId, const char** outNames, size_t maxNames) noexcept;
void GetDockNodeLeaves(uint32_t rootId, uint32_t* outLeafIds, size_t maxLeaves, size_t* outCount) noexcept;

size_t SaveLayoutToMemory(char* outBuffer, size_t bufferCapacity, ForgeContext* ctx = nullptr) noexcept;
bool LoadLayoutFromMemory(std::string_view data, ForgeContext* ctx = nullptr) noexcept;
bool SaveIniSettingsToDisk(const char* filename, ForgeContext* ctx = nullptr) noexcept;
bool LoadIniSettingsFromDisk(const char* filename, ForgeContext* ctx = nullptr) noexcept;

}
