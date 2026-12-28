#pragma once

#include "ForgeWidgets.h"
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace forge {

// -----------------------------------------------------------------------------
// Shared Payload & Docking Types (zero-heap, fixed-capacity)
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
// Phase 2: Popups, Context Menus & Tooltips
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
// Phase 3: Missing Core Widgets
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
// Phase 4: Menus, Trees, Tables & Drag & Drop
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
// Phase 5: Layout Persistence & Docking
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

uint32_t DockSpace(uint32_t id, const ForgeVec2& size = {0.0f, 0.0f}, ForgeContext* ctx = nullptr);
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
ForgeDockDropZone HitTestDockCompass(uint32_t nodeId, ForgeVec2 pos) noexcept;
bool DockLeafHasOnlyWindow(uint32_t nodeId, std::string_view windowName) noexcept;
size_t GetDockNodeWindowCount(uint32_t nodeId) noexcept;
void DrawDockDropPreview(uint32_t nodeId, ForgeDockDropZone zone, ForgeContext* ctx = nullptr) noexcept;
void QueueDockCompassOverlay(uint32_t nodeId, ForgeDockDropZone activeZone) noexcept;
void FlushDockCompassOverlay(ForgeContext* ctx = nullptr) noexcept;
uint32_t DockWindowAt(std::string_view windowName, uint32_t targetNodeId, ForgeDockDropZone zone,
                      float splitRatio = 0.5f, ForgeContext* ctx = nullptr) noexcept;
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
bool IsWindowCollapsed(std::string_view title, ForgeContext* ctx = nullptr) noexcept;
void SetWindowCollapsed(std::string_view title, bool collapsed, float expandedH = 0.0f, ForgeContext* ctx = nullptr) noexcept;
float GetWindowExpandedHeight(std::string_view title, ForgeContext* ctx = nullptr) noexcept;
void DrawLayoutDebugOverlay(bool enabled, ForgeContext* ctx = nullptr);

size_t SaveLayoutToMemory(char* outBuffer, size_t bufferCapacity, ForgeContext* ctx = nullptr) noexcept;
bool LoadLayoutFromMemory(std::string_view data, ForgeContext* ctx = nullptr) noexcept;
bool SaveIniSettingsToDisk(const char* filename, ForgeContext* ctx = nullptr) noexcept;
bool LoadIniSettingsFromDisk(const char* filename, ForgeContext* ctx = nullptr) noexcept;

}
