#if defined(_MSC_VER) && !defined(_CRT_SECURE_NO_WARNINGS)
#define _CRT_SECURE_NO_WARNINGS
#endif
#include "ForgeUI/Widgets/ForgeEditorWidgets.h"
#include <algorithm>
#include <cstdio>
#include <cstring>

namespace forge {

namespace {

inline ForgeColor ScaleAlpha(const ForgeColor& c, float factor) noexcept {
    return ForgeColor(c.r, c.g, c.b, std::clamp(c.a * factor, 0.0f, 1.0f));
}

inline ForgeColor ShadowColor(const ForgeTheme& theme, float alpha) noexcept {
    const float lum = 0.2126f * theme.background.r + 0.7152f * theme.background.g + 0.0722f * theme.background.b;
    return ForgeColor(0.0f, 0.0f, 0.0f, (lum > 0.5f) ? (alpha * 0.35f) : alpha);
}

inline ForgeColor ContrastInk(const ForgeColor& bg) noexcept {
    const float lum = 0.2126f * bg.r + 0.7152f * bg.g + 0.0722f * bg.b;
    return (lum > 0.55f) ? ForgeColor(0.06f, 0.07f, 0.09f, 1.0f) : ForgeColor(0.98f, 0.99f, 1.0f, 1.0f);
}

inline bool IsHovered(const ForgeRect& rect, const ForgeVec2& mousePos) noexcept {
    return rect.Contains(mousePos);
}

inline bool CanHover(const ForgeContext* c, const ForgeRect& rect) noexcept {
    return c && c->IsInputAllowedForCurrentWindow() && rect.Contains(c->GetInput().mousePos);
}

inline bool IsClippedOut(const ForgeDrawList& drawList, const ForgeRect& bounds) noexcept {
    const ForgeVec4 clip = drawList.CurrentClipRect();
    return (bounds.x + bounds.w <= clip.x) ||
           (bounds.y + bounds.h <= clip.y) ||
           (bounds.x >= clip.z) ||
           (bounds.y >= clip.w);
}

inline float CapCenterY(const ForgeFont_MSDF& font, float boxY, float boxH, float fontSize) noexcept {
    return std::round(boxY + boxH * 0.5f - font.GetCapCenterOffset(fontSize));
}

void DrawChevron(ForgeDrawList& drawList, ForgeVec2 center, float size, int dir, uint32_t color) noexcept {
    const float r = size * 0.5f;
    const float thickness = 1.5f;
    if (dir == 0) {
        drawList.AddLine(center + ForgeVec2(-r * 0.45f, -r), center + ForgeVec2(r * 0.45f, 0.0f), thickness, color);
        drawList.AddLine(center + ForgeVec2(r * 0.45f, 0.0f), center + ForgeVec2(-r * 0.45f, r), thickness, color);
    } else if (dir == 1) {
        drawList.AddLine(center + ForgeVec2(-r, -r * 0.45f), center + ForgeVec2(0.0f, r * 0.45f), thickness, color);
        drawList.AddLine(center + ForgeVec2(0.0f, r * 0.45f), center + ForgeVec2(r, -r * 0.45f), thickness, color);
    } else {
        drawList.AddLine(center + ForgeVec2(-r, r * 0.45f), center + ForgeVec2(0.0f, -r * 0.45f), thickness, color);
        drawList.AddLine(center + ForgeVec2(0.0f, -r * 0.45f), center + ForgeVec2(r, r * 0.45f), thickness, color);
    }
}

void DrawCheckmark(ForgeDrawList& drawList, ForgeVec2 boxMin, float boxSize, float thickness, uint32_t color) noexcept {
    ForgeVec2 p0(boxMin.x + boxSize * 0.23f, boxMin.y + boxSize * 0.53f);
    ForgeVec2 p1(boxMin.x + boxSize * 0.42f, boxMin.y + boxSize * 0.72f);
    ForgeVec2 p2(boxMin.x + boxSize * 0.78f, boxMin.y + boxSize * 0.30f);
    drawList.AddLine(p0, p1, thickness, color);
    drawList.AddLine(p1, p2, thickness, color);
}

void CopyStringView(char* dst, size_t dstCap, std::string_view src) noexcept {
    if (!dst || dstCap == 0) return;
    const size_t n = std::min(src.size(), dstCap - 1);
    if (n > 0) std::memcpy(dst, src.data(), n);
    dst[n] = '\0';
}

// Split the "<name>,<rest>" payload of a saved layout line at the first comma.
// The name is copied with a width derived solely from FORGE_MAX_WINDOW_NAME_LEN,
// so no sscanf width can overflow or truncate when the macro is overridden.
inline bool SplitLayoutLineName(const char* payload, char (&name)[FORGE_MAX_WINDOW_NAME_LEN],
                                const char*& rest) noexcept {
    const char* comma = std::strchr(payload, ',');
    if (!comma) return false;
    CopyStringView(name, sizeof(name), std::string_view(payload, static_cast<size_t>(comma - payload)));
    rest = comma + 1;
    return true;
}

// -----------------------------------------------------------------------------
// Fixed-capacity state pools
// -----------------------------------------------------------------------------
constexpr size_t MAX_OPEN_POPUPS = 16;
constexpr size_t MAX_TABLES = 8;
constexpr size_t MAX_TABLE_COLS = 16;
constexpr size_t MAX_TAB_BARS = 8;
constexpr size_t MAX_DOCK_NODES = FORGE_MAX_DOCK_NODES;
constexpr size_t MAX_DOCK_WINDOWS = FORGE_MAX_DOCK_WINDOWS;

struct PopupEntry {
    ForgeID id = FORGE_INVALID_ID;
    ForgeVec2 pos = {0.0f, 0.0f};
    bool hasPos = false;
    float lastH = 140.0f;
    uint64_t openedFrame = 0;
};

struct TableState {
    ForgeID id = FORGE_INVALID_ID;
    int32_t colCount = 0;
    int32_t curCol = -1;
    int32_t rowIndex = -1;
    float startX = 0.0f;
    float curY = 0.0f;
    float rowH = 24.0f;
    float totalW = 0.0f;
    float colWidths[MAX_TABLE_COLS] = {};
    char colNames[MAX_TABLE_COLS][48] = {};
    int32_t setupCount = 0;
};

struct TabBarState {
    ForgeID id = FORGE_INVALID_ID;
    int32_t* selectedIdx = nullptr;
    int32_t curIdx = 0;
    float startX = 0.0f;
    float startY = 0.0f;
    float curX = 0.0f;
    float totalW = 0.0f;
};

struct DockWindowEntry {
    char name[FORGE_MAX_WINDOW_NAME_LEN] = {};
    uint32_t nodeId = 0;
};

PopupEntry g_PopupStack[MAX_OPEN_POPUPS];
size_t g_PopupStackDepth = 0;
struct ActivePopupFrame {
    ForgeID id = FORGE_INVALID_ID;
    float posY = 0.0f;
    float startY = 0.0f;
    float initialH = 140.0f;
    uint32_t bgVertStart = 0;
    uint32_t bgVertEnd = 0;
};
ActivePopupFrame g_ActivePopupStack[MAX_OPEN_POPUPS];
size_t g_ActivePopupDepth = 0;
ForgeVec2 g_TooltipCursor = {0.0f, 0.0f};

bool g_HasNextItemOpen = false;
bool g_NextItemOpenValue = false;
float g_TreeIndent = 0.0f;

TableState g_TableStack[MAX_TABLES];
size_t g_TableStackDepth = 0;

TabBarState g_TabBarStack[MAX_TAB_BARS];
size_t g_TabBarStackDepth = 0;

ForgeVec2 g_MenuBarSavedCursor = {0.0f, 0.0f};
ForgeID g_OpenMenuId = FORGE_INVALID_ID;

ForgeDragDropPayload g_DragDropPayload{};
bool g_DragDropSourceActive = false;

struct DockTabScrollEntry {
    uint32_t nodeId = 0;
    float scrollX = 0.0f;
};
DockTabScrollEntry g_DockTabScrolls[MAX_DOCK_NODES]{};

float* GetOrAllocDockTabScroll(uint32_t nodeId) noexcept {
    if (nodeId == 0) return nullptr;
    DockTabScrollEntry* empty = nullptr;
    for (auto& e : g_DockTabScrolls) {
        if (e.nodeId == nodeId) return &e.scrollX;
        if (!empty && e.nodeId == 0) empty = &e;
    }
    if (empty) {
        empty->nodeId = nodeId;
        empty->scrollX = 0.0f;
        return &empty->scrollX;
    }
    return nullptr;
}

ForgeDockNodeInfo g_DockNodes[MAX_DOCK_NODES];
DockWindowEntry g_DockWindows[MAX_DOCK_WINDOWS];
size_t g_DockWindowCount = 0;
uint32_t g_ActiveDockSpaceId = 0;
uint32_t g_NextDockNodeId = 100u;

struct PendingDockCompass {
    uint32_t rootDockSpaceId = 0;
    uint32_t nodeId = 0;
    ForgeRect customBounds{};
    ForgeDockDropZone zone = ForgeDockDropZone::None;
    bool hasCustomBounds = false;
    bool isTabHeader = false;
    bool pending = false;
};
PendingDockCompass g_PendingDockCompasses[FORGE_MAX_VIEWPORTS]{};

struct WindowFlagsEntry {
    char name[FORGE_MAX_WINDOW_NAME_LEN] = {};
    ForgeWindowFlags flags = ForgeWindowFlags::None;
    bool valid = false;
};
WindowFlagsEntry g_WindowFlags[MAX_DOCK_WINDOWS]{};

struct FloatingWindowEntry {
    char name[FORGE_MAX_WINDOW_NAME_LEN] = {};
    ForgeRect bounds{};
    uint64_t frameIndex = 0;
    bool valid = false;
};
FloatingWindowEntry g_FloatingWindows[MAX_DOCK_WINDOWS]{};

ForgeSavedViewportEntry g_SavedViewports[FORGE_MAX_VIEWPORTS]{};
size_t g_SavedViewportCount = 0;

struct SavedWinViewportEntry {
    char name[FORGE_MAX_WINDOW_NAME_LEN] = {};
    ForgeViewportID vpId = FORGE_MAIN_VIEWPORT_ID;
};
SavedWinViewportEntry g_SavedWinViewports[MAX_DOCK_WINDOWS]{};
size_t g_SavedWinViewportCount = 0;

struct DockCompassBtn {
    ForgeRect rect{};
    ForgeDockDropZone zone = ForgeDockDropZone::None;
};

int GetDockCompassBtns(const ForgeRect& bounds, DockCompassBtn outBtns[5], const ForgeTheme* theme = nullptr) noexcept {
    const ForgeVec2 center(bounds.x + bounds.w * 0.5f, bounds.y + bounds.h * 0.5f);
    const float sz = theme ? theme->dockCompassBtnSize : 24.0f;
    const float half = sz * 0.5f;
    const float off = theme ? theme->dockCompassOffset : 28.0f;
    const ForgeVec2 centers[5] = {
        center,
        center + ForgeVec2(-off, 0.0f),
        center + ForgeVec2(off, 0.0f),
        center + ForgeVec2(0.0f, -off),
        center + ForgeVec2(0.0f, off)
    };
    const ForgeDockDropZone zones[5] = {
        ForgeDockDropZone::Center,
        ForgeDockDropZone::Left,
        ForgeDockDropZone::Right,
        ForgeDockDropZone::Top,
        ForgeDockDropZone::Bottom
    };
    for (int i = 0; i < 5; ++i) {
        outBtns[i].rect = ForgeRect(centers[i].x - half, centers[i].y - half, sz, sz);
        outBtns[i].zone = zones[i];
    }
    return 5;
}

ForgeDockDropZone HitTestRectEdgeZone(const ForgeRect& bounds, ForgeVec2 pos, float edgeRatio) noexcept {
    if (!bounds.Contains(pos) || bounds.w <= 0.0f || bounds.h <= 0.0f) return ForgeDockDropZone::None;
    const float r = std::clamp(edgeRatio, 0.05f, 0.45f);
    const float relX = (pos.x - bounds.x) / bounds.w;
    const float relY = (pos.y - bounds.y) / bounds.h;
    if (relX < r) return ForgeDockDropZone::Left;
    if (relX > 1.0f - r) return ForgeDockDropZone::Right;
    if (relY < r) return ForgeDockDropZone::Top;
    if (relY > 1.0f - r) return ForgeDockDropZone::Bottom;
    return ForgeDockDropZone::None;
}

ForgeDockDropZone HitTestRectDropZone(const ForgeRect& bounds, ForgeVec2 pos, float headerDropH,
                                      const ForgeTheme* theme) noexcept {
    if (!bounds.Contains(pos)) return ForgeDockDropZone::None;
    DockCompassBtn btns[5];
    GetDockCompassBtns(bounds, btns, theme);
    for (int i = 0; i < 5; ++i) {
        if (btns[i].rect.Contains(pos)) return btns[i].zone;
    }
    if (headerDropH > 0.0f && pos.y <= bounds.y + headerDropH) {
        return ForgeDockDropZone::Center;
    }
    const float edgeRatio = theme ? theme->dockEdgeDropRatio : 0.25f;
    return HitTestRectEdgeZone(bounds, pos, edgeRatio);
}

ForgeDockNodeInfo* FindDockNode(uint32_t id) noexcept {
    if (id == 0) return nullptr;
    for (auto& node : g_DockNodes) {
        if (node.active && node.id == id) return &node;
    }
    return nullptr;
}

ForgeDockNodeInfo* AllocDockNode(uint32_t id) noexcept {
    if (auto* existing = FindDockNode(id)) return existing;
    for (auto& node : g_DockNodes) {
        if (!node.active) {
            node = {};
            node.id = id;
            node.active = true;
            return &node;
        }
    }
    return nullptr;
}

uint32_t AllocUniqueDockNodeId() noexcept {
    for (uint32_t attempt = 0; attempt < 4096u; ++attempt) {
        uint32_t candidate = g_NextDockNodeId++;
        if (candidate >= FORGE_VIEWPORT_DOCKSPACE_BASE &&
            candidate < FORGE_VIEWPORT_DOCKSPACE_BASE + static_cast<uint32_t>(FORGE_MAX_VIEWPORTS) * 2u) {
            candidate = FORGE_VIEWPORT_DOCKSPACE_BASE + static_cast<uint32_t>(FORGE_MAX_VIEWPORTS) * 2u;
            g_NextDockNodeId = candidate + 1u;
        }
        if (!FindDockNode(candidate)) return candidate;
    }
    return g_NextDockNodeId++;
}

uint32_t FindDockRootId(uint32_t nodeId) noexcept {
    if (nodeId == 0) return 0;
    uint32_t cur = nodeId;
    for (size_t depth = 0; depth < MAX_DOCK_NODES; ++depth) {
        uint32_t parentId = 0;
        for (const auto& node : g_DockNodes) {
            if (!node.active || node.splitDir == ForgeSplitDir::None) continue;
            if (node.childA == cur || node.childB == cur) {
                parentId = node.id;
                break;
            }
        }
        if (parentId == 0) return cur;
        cur = parentId;
    }
    return cur;
}

void RecomputeDockBounds(ForgeDockNodeInfo* node, const ForgeRect& rect) noexcept {
    if (!node) return;
    node->bounds = rect;
    if (node->splitDir == ForgeSplitDir::None || node->childA == 0 || node->childB == 0) return;

    const float r = std::clamp(node->splitRatio, 0.1f, 0.9f);
    ForgeRect a = rect;
    ForgeRect b = rect;
    if (node->splitDir == ForgeSplitDir::Left) {
        a.w = rect.w * r;
        b.x = rect.x + a.w;
        b.w = rect.w - a.w;
    } else if (node->splitDir == ForgeSplitDir::Right) {
        b.w = rect.w * r;
        a.w = rect.w - b.w;
        b.x = rect.x + a.w;
    } else if (node->splitDir == ForgeSplitDir::Up) {
        a.h = rect.h * r;
        b.y = rect.y + a.h;
        b.h = rect.h - a.h;
    } else if (node->splitDir == ForgeSplitDir::Down) {
        b.h = rect.h * r;
        a.h = rect.h - b.h;
        b.y = rect.y + a.h;
    }
    RecomputeDockBounds(FindDockNode(node->childA), a);
    RecomputeDockBounds(FindDockNode(node->childB), b);
}

} // namespace

// -----------------------------------------------------------------------------
// Popups, Context Menus, and Tooltips
// -----------------------------------------------------------------------------
void OpenPopup(std::string_view strId, ForgeContext* ctx) noexcept {
    ForgeContext* c = ctx ? ctx : GetCurrentContext();
    if (!c) return;
    OpenPopup(c->GetID(strId), c);
}

void OpenPopup(ForgeID id, ForgeContext* ctx) noexcept {
    ForgeContext* c = ctx ? ctx : GetCurrentContext();
    if (!c || id == FORGE_INVALID_ID) return;
    for (size_t i = 0; i < g_PopupStackDepth; ++i) {
        if (g_PopupStack[i].id == id) return;
    }
    if (g_PopupStackDepth < MAX_OPEN_POPUPS) {
        g_PopupStack[g_PopupStackDepth++] = {id, c->GetInput().mousePos, true, 140.0f, c->FrameIndex()};
    }
}

bool IsPopupOpen(std::string_view strId, ForgeContext* ctx) noexcept {
    ForgeContext* c = ctx ? ctx : GetCurrentContext();
    if (!c) return false;
    const ForgeID id = c->GetID(strId);
    for (size_t i = 0; i < g_PopupStackDepth; ++i) {
        if (g_PopupStack[i].id == id) return true;
    }
    return false;
}

bool BeginPopup(std::string_view strId, ForgeContext* ctx) {
    ForgeContext* c = ctx ? ctx : GetCurrentContext();
    if (!c) return false;
    const ForgeID id = c->GetID(strId);

    size_t foundIdx = MAX_OPEN_POPUPS;
    for (size_t i = 0; i < g_PopupStackDepth; ++i) {
        if (g_PopupStack[i].id == id) {
            foundIdx = i;
            break;
        }
    }
    if (foundIdx == MAX_OPEN_POPUPS) return false;

    ForgeInputState& input = c->GetInput();
    if (input.keyEscape) {
        g_PopupStackDepth = foundIdx;
        return false;
    }

    const ForgeTheme& theme = c->GetTheme();
    auto ColorWithAlpha = [](const ForgeColor& col, float a) noexcept -> uint32_t {
        return ForgeColor(col.r, col.g, col.b, a).ToRGBA8();
    };
    const float w = 200.0f;
    const float h = g_PopupStack[foundIdx].lastH;
    ForgeVec2 pos = g_PopupStack[foundIdx].hasPos ? g_PopupStack[foundIdx].pos : input.mousePos;
    const float vpW = c->RootWidth();
    const float vpH = c->RootHeight();
    if (vpW > 0.0f && pos.x + w > vpW - 4.0f) {
        pos.x = std::max(4.0f, vpW - w - 4.0f);
    }
    if (vpH > 0.0f && pos.y + h > vpH - 4.0f) {
        pos.y = std::max(4.0f, vpH - h - 4.0f);
    }
    if (input.mousePressed[0] && c->FrameIndex() > g_PopupStack[foundIdx].openedFrame) {
        const ForgeRect popupBounds(pos.x, pos.y, w, h);
        if (!popupBounds.Contains(input.mousePos)) {
            g_PopupStackDepth = foundIdx;
            return false;
        }
    }
    if (g_ActivePopupDepth >= MAX_OPEN_POPUPS) return false;
    c->BeginOverlayDraw();
    ForgeDrawList& dl = c->GetDrawList();
    ForgeVec2 pMin = pos;
    ForgeVec2 pMax = pos + ForgeVec2(w, h);
    const bool openingThisFrame = (c->FrameIndex() == g_PopupStack[foundIdx].openedFrame);
    c->SubmitHoveredWindow(id, ForgeRect(pos.x, pos.y, w, h));
    const uint32_t bgVertStart = dl.GetVertexCount();
    dl.AddShadow(pMin + ForgeVec2(0.0f, 6.0f), pMax + ForgeVec2(0.0f, 6.0f), 8.0f, 16.0f, ShadowColor(theme, 0.72f).ToRGBA8());
    dl.AddRoundedRectGradient(pMin, pMax, 8.0f, ColorWithAlpha(theme.panelBg, 0.98f), ColorWithAlpha(theme.background, 0.99f));
    dl.AddBorderGradient(pMin, pMax, 8.0f, 1.0f, ScaleAlpha(theme.border, 0.95f).ToRGBA8(), ScaleAlpha(theme.border, 0.45f).ToRGBA8());
    const uint32_t bgVertEnd = dl.GetVertexCount();

    PushContainerLayout(pos.x + 8.0f, pos.y + 8.0f, w - 16.0f, 4.0f, false);
    if (g_ActivePopupDepth < MAX_OPEN_POPUPS) {
        g_ActivePopupStack[g_ActivePopupDepth++] = {id, pos.y, pos.y + 8.0f, h, bgVertStart, bgVertEnd};
        c->BeginInputWindow(id, openingThisFrame);
    }
    return true;
}

bool BeginPopupContextWindow(std::string_view strId, int32_t mouseButton, ForgeContext* ctx) {
    ForgeContext* c = ctx ? ctx : GetCurrentContext();
    if (!c || mouseButton < 0 || mouseButton >= 3) return false;
    if (c->IsInputAllowedForCurrentWindow() && c->GetInput().mousePressed[mouseButton]) {
        OpenPopup(strId, c);
    }
    return BeginPopup(strId, c);
}

bool BeginPopupContextItem(std::string_view strId, int32_t mouseButton, ForgeContext* ctx) {
    ForgeContext* c = ctx ? ctx : GetCurrentContext();
    if (!c || mouseButton < 0 || mouseButton >= 3) return false;
    if (c->IsInputAllowedForCurrentWindow() && c->GetLastItem().hovered && c->GetInput().mousePressed[mouseButton]) {
        OpenPopup(strId, c);
    }
    return BeginPopup(strId, c);
}

void EndPopup(ForgeContext* ctx) {
    ForgeContext* c = ctx ? ctx : GetCurrentContext();
    if (g_ActivePopupDepth > 0) {
        const ActivePopupFrame active = g_ActivePopupStack[--g_ActivePopupDepth];
        const float usedH = GetLayoutCursor().y - active.startY;
        const float desiredH = std::max(40.0f, usedH + 12.0f);
        if (c) {
            ForgeDrawList& dl = c->GetDrawList();
            const float deltaH = desiredH - active.initialH;
            if (std::fabs(deltaH) > 0.5f && active.bgVertEnd > active.bgVertStart) {
                dl.PatchRoundedBoxHeight(active.bgVertStart, active.bgVertEnd, deltaH);
            }
            const float vpH = c->RootHeight();
            if (vpH > 0.0f && active.posY + desiredH > vpH - 4.0f) {
                const float maxShift = (vpH - 4.0f) - (active.posY + desiredH);
                const float clampedShift = std::max(4.0f - active.posY, maxShift);
                if (clampedShift < -0.5f) {
                    dl.OffsetVertexPositions(active.bgVertStart, dl.GetVertexCount(), 0.0f, clampedShift);
                }
            }
            c->EndInputWindow();
            c->EndOverlayDraw();
        }
        for (size_t i = 0; i < g_PopupStackDepth; ++i) {
            if (g_PopupStack[i].id == active.id) {
                g_PopupStack[i].lastH = desiredH;
                break;
            }
        }
    }
    PopContainerLayout();
}

void CloseCurrentPopup(ForgeContext*) noexcept {
    if (g_ActivePopupDepth > 0) {
        const ForgeID closeId = g_ActivePopupStack[g_ActivePopupDepth - 1].id;
        for (size_t i = 0; i < g_PopupStackDepth; ++i) {
            if (g_PopupStack[i].id == closeId) {
                g_PopupStackDepth = i;
                break;
            }
        }
    } else if (g_PopupStackDepth > 0) {
        g_PopupStackDepth--;
    }
}

bool BeginTooltip(ForgeContext* ctx) {
    ForgeContext* c = ctx ? ctx : GetCurrentContext();
    if (!c) return false;
    c->BeginOverlayDraw();
    const ForgeVec2 pos = c->GetInput().mousePos + ForgeVec2(14.0f, 16.0f);
    g_TooltipCursor = pos;
    PushContainerLayout(pos.x + 8.0f, pos.y + 6.0f, 220.0f, 3.0f, false);
    return true;
}

void EndTooltip(ForgeContext* ctx) {
    PopContainerLayout();
    ForgeContext* c = ctx ? ctx : GetCurrentContext();
    if (c) c->EndOverlayDraw();
}

void SetTooltip(std::string_view text, ForgeContext* ctx) {
    ForgeContext* c = ctx ? ctx : GetCurrentContext();
    if (!c || text.empty()) return;
    ForgeDrawList& dl = c->GetOverlayDrawList();
    ForgeFont_MSDF& font = c->GetActiveFont();
    char buf[256];
    CopyStringView(buf, sizeof(buf), text);
    const ForgeVec2 ts = font.MeasureText(buf, 12.0f);
    const ForgeVec2 pos = c->GetInput().mousePos + ForgeVec2(14.0f, 16.0f);
    const ForgeVec2 pMax = pos + ForgeVec2(ts.x + 16.0f, ts.y + 12.0f);
    const ForgeTheme& theme = c->GetTheme();
    dl.AddShadow(pos + ForgeVec2(0.0f, 4.0f), pMax + ForgeVec2(0.0f, 4.0f), 6.0f, 12.0f, ShadowColor(theme, 0.63f).ToRGBA8());
    dl.AddRoundedRectGradient(pos, pMax, 6.0f, ScaleAlpha(theme.panelBg, 0.97f).ToRGBA8(), ScaleAlpha(theme.background, 0.98f).ToRGBA8());
    dl.AddBorderGradient(pos, pMax, 6.0f, 1.0f, ScaleAlpha(theme.border, 0.90f).ToRGBA8(), ScaleAlpha(theme.border, 0.40f).ToRGBA8());
    font.AppendTextToDrawList(&dl, buf, ForgeVec2(pos.x + 8.0f, CapCenterY(font, pos.y, pMax.y - pos.y, 12.0f)),
                              12.0f, theme.textPrimary.ToRGBA8());
}

// -----------------------------------------------------------------------------
// Core Editor Controls
// -----------------------------------------------------------------------------
bool InvisibleButton(std::string_view idStr, const ForgeVec2& size, ForgeContext* ctx) {
    ForgeContext* c = ctx ? ctx : GetCurrentContext();
    if (!c) return false;
    ForgeID id = c->GetID(idStr);
    ForgeInputState& input = c->GetInput();
    const bool disabled = c->IsDisabled();
    ForgeVec2 pos = AllocateSlot(size.x, size.y, c);
    ForgeRect bounds(pos.x, pos.y, size.x, size.y);
    bool hovered = !disabled && CanHover(c, bounds);
    bool clicked = false;
    if (!disabled) {
        c->ConsumeKeyboardFocusRequest(id);
        if (hovered && input.mousePressed[0]) input.activeId = id;
        if (input.activeId == id && input.mouseReleased[0]) {
            clicked = hovered;
            input.activeId = FORGE_INVALID_ID;
        }
    }
    c->RecordLastItem(id, bounds, hovered, input.activeId == id, input.focusedId == id,
                      false, clicked, hovered && input.mousePressed[1], hovered && input.mousePressed[2]);
    return clicked;
}

bool ImageButton(std::string_view idStr, ForgeTextureHandle texture, const ForgeVec2& size,
                 const ForgeVec2& uv0, const ForgeVec2& uv1, ForgeContext* ctx) {
    ForgeContext* c = ctx ? ctx : GetCurrentContext();
    if (!c) return false;
    ForgeID id = c->GetID(idStr);
    ForgeInputState& input = c->GetInput();
    ForgeDrawList& dl = c->GetDrawList();
    const bool disabled = c->IsDisabled();
    ForgeVec2 pos = AllocateSlot(size.x, size.y, c);
    ForgeRect bounds(pos.x, pos.y, size.x, size.y);
    bool hovered = !disabled && CanHover(c, bounds);
    bool clicked = false;
    if (!disabled) {
        if (hovered && input.mousePressed[0]) input.activeId = id;
        if (input.activeId == id && input.mouseReleased[0]) {
            clicked = hovered;
            input.activeId = FORGE_INVALID_ID;
        }
    }
    c->RecordLastItem(id, bounds, hovered, input.activeId == id, input.focusedId == id,
                      false, clicked, hovered && input.mousePressed[1], hovered && input.mousePressed[2]);
    if (!IsClippedOut(dl, bounds)) {
        const ForgeTheme& theme = c->GetTheme();
        const float alpha = disabled ? 0.45f : 1.0f;
        dl.AddRoundedRect(bounds.Position(), bounds.Position() + bounds.Size(), 6.0f,
                          ScaleAlpha(hovered ? theme.widgetHover : theme.widgetBase, alpha).ToRGBA8());
        if (texture != FORGE_INVALID_TEXTURE) {
            dl.AddTexturedQuad(bounds.Position() + ForgeVec2(2.0f, 2.0f),
                               bounds.Position() + bounds.Size() - ForgeVec2(2.0f, 2.0f),
                               uv0, uv1, texture, ScaleAlpha(ForgeColor(1.0f, 1.0f, 1.0f, 1.0f), alpha).ToRGBA8());
        }
        dl.AddBorder(bounds.Position(), bounds.Position() + bounds.Size(), 6.0f, 1.0f,
                     ScaleAlpha(hovered ? theme.accent : theme.border, alpha).ToRGBA8());
    }
    return clicked;
}

bool RadioButton(std::string_view label, bool active, ForgeContext* ctx) {
    ForgeContext* c = ctx ? ctx : GetCurrentContext();
    if (!c) return false;
    ForgeID id = c->GetID(label);
    ForgeInputState& input = c->GetInput();
    ForgeDrawList& dl = c->GetDrawList();
    ForgeFont_MSDF& font = c->GetActiveFont();
    const bool disabled = c->IsDisabled();

    char buf[128];
    CopyStringView(buf, sizeof(buf), label);
    const ForgeVec2 ts = font.MeasureText(buf, 13.0f);
    const float r = 8.0f;
    const float totalW = r * 2.0f + 10.0f + ts.x;
    const float totalH = std::max(r * 2.0f, ts.y);
    ForgeVec2 pos = AllocateSlot(totalW, totalH, c);
    ForgeRect bounds(pos.x, pos.y, totalW, totalH);
    bool hovered = !disabled && CanHover(c, bounds);
    bool pressed = (!disabled && ((hovered && input.mousePressed[0]) ||
                                  (input.focusedId == id && (input.navConfirm || input.keyEnter))));

    c->RecordLastItem(id, bounds, hovered, pressed, input.focusedId == id, false, pressed, false, false, true);
    if (!IsClippedOut(dl, bounds)) {
        const ForgeTheme& theme = c->GetTheme();
        const float alpha = disabled ? 0.45f : 1.0f;
        const ForgeVec2 center(pos.x + r, pos.y + totalH * 0.5f);
        dl.AddCircle(center, r, ScaleAlpha(theme.widgetBase, alpha).ToRGBA8());
        dl.AddBorder(center - ForgeVec2(r, r), center + ForgeVec2(r, r), r, 1.0f,
                     ScaleAlpha(active ? theme.accent : (hovered ? theme.textMuted : theme.border), alpha).ToRGBA8());
        if (active) {
            dl.AddCircle(center, r * 0.5f, ScaleAlpha(theme.accent, alpha).ToRGBA8());
        }
        font.AppendTextToDrawList(&dl, buf, ForgeVec2(pos.x + r * 2.0f + 10.0f, CapCenterY(font, pos.y, totalH, 13.0f)),
                                  13.0f, ScaleAlpha(theme.textPrimary, alpha).ToRGBA8());
        c->MaybeDrawFocusRing(bounds, 4.0f, input.focusedId == id);
    }
    return pressed;
}

bool RadioButton(std::string_view label, int32_t* value, int32_t buttonValue, ForgeContext* ctx) {
    if (!value) return false;
    bool pressed = RadioButton(label, *value == buttonValue, ctx);
    if (pressed) *value = buttonValue;
    return pressed;
}

bool Selectable(std::string_view label, bool selected, const ForgeVec2& size, ForgeContext* ctx) {
    ForgeContext* c = ctx ? ctx : GetCurrentContext();
    if (!c) return false;
    ForgeID id = c->GetID(label);
    ForgeInputState& input = c->GetInput();
    ForgeDrawList& dl = c->GetDrawList();
    ForgeFont_MSDF& font = c->GetActiveFont();
    const bool disabled = c->IsDisabled();

    const float w = (size.x > 0.0f) ? size.x : GetContentWidth(c);
    const float h = (size.y > 0.0f) ? size.y : 24.0f;
    ForgeVec2 pos = AllocateSlot(w, h, c);
    ForgeRect bounds(pos.x, pos.y, w, h);
    bool hovered = !disabled && CanHover(c, bounds);
    bool clicked = (!disabled && ((hovered && input.mousePressed[0]) ||
                                  (input.focusedId == id && (input.navConfirm || input.keyEnter))));

    c->RecordLastItem(id, bounds, hovered, clicked, input.focusedId == id, false, clicked, false, false, true);
    if (!IsClippedOut(dl, bounds)) {
        const ForgeTheme& theme = c->GetTheme();
        const float alpha = disabled ? 0.45f : 1.0f;
        if (selected || hovered) {
            uint32_t bg = ScaleAlpha(selected ? theme.widgetActive : theme.widgetHover, alpha).ToRGBA8();
            dl.AddRoundedRect(bounds.Position(), bounds.Position() + bounds.Size(), 5.0f, bg);
        }
        char buf[128];
        CopyStringView(buf, sizeof(buf), label);
        uint32_t txtCol = ScaleAlpha(selected ? theme.textPrimary : ScaleAlpha(theme.textPrimary, 0.88f), alpha).ToRGBA8();
        font.AppendTextToDrawList(&dl, buf, ForgeVec2(bounds.x + 8.0f, CapCenterY(font, bounds.y, bounds.h, 13.0f)), 13.0f, txtCol);
        c->MaybeDrawFocusRing(bounds, 5.0f, input.focusedId == id);
    }
    return clicked;
}

bool Selectable(std::string_view label, bool* selected, const ForgeVec2& size, ForgeContext* ctx) {
    if (!selected) return false;
    bool clicked = Selectable(label, *selected, size, ctx);
    if (clicked) *selected = !(*selected);
    return clicked;
}

bool ColorButton(std::string_view descId, const ForgeColor& color, const ForgeVec2& size, ForgeContext* ctx) {
    ForgeContext* c = ctx ? ctx : GetCurrentContext();
    if (!c) return false;
    ForgeID id = c->GetID(descId);
    ForgeInputState& input = c->GetInput();
    ForgeDrawList& dl = c->GetDrawList();
    const bool disabled = c->IsDisabled();

    ForgeVec2 pos = AllocateSlot(size.x, size.y, c);
    ForgeRect bounds(pos.x, pos.y, size.x, size.y);
    bool hovered = !disabled && CanHover(c, bounds);
    bool clicked = (!disabled && ((hovered && input.mousePressed[0]) ||
                                  (input.focusedId == id && (input.navConfirm || input.keyEnter))));

    c->RecordLastItem(id, bounds, hovered, clicked, input.focusedId == id, false, clicked, false, false, true);
    if (!IsClippedOut(dl, bounds)) {
        const float alpha = disabled ? 0.45f : 1.0f;
        dl.AddRoundedRect(bounds.Position(), bounds.Position() + bounds.Size(), 5.0f,
                          ScaleAlpha(color, alpha).ToRGBA8());
        const ForgeTheme& theme = c->GetTheme();
        dl.AddBorder(bounds.Position(), bounds.Position() + bounds.Size(), 5.0f, 1.0f,
                     hovered ? theme.textPrimary.ToRGBA8() : theme.border.ToRGBA8());
        c->MaybeDrawFocusRing(bounds, 5.0f, input.focusedId == id);
    }
    return clicked;
}

bool DragFloat(std::string_view label, float* value, float speed, float minVal, float maxVal,
               const char* format, ForgeContext* ctx) {
    ForgeContext* c = ctx ? ctx : GetCurrentContext();
    if (!c || !value) return false;
    ForgeID id = c->GetID(label);
    ForgeInputState& input = c->GetInput();
    ForgeDrawList& dl = c->GetDrawList();
    ForgeFont_MSDF& font = c->GetActiveFont();
    const bool disabled = c->IsDisabled();

    const float w = GetContentWidth(c);
    const float h = 26.0f;
    ForgeVec2 pos = AllocateSlot(w, h, c);
    ForgeRect bounds(pos.x, pos.y, w, h);
    bool hovered = !disabled && CanHover(c, bounds);
    bool changed = false;
    bool deactivated = false;

    if (!disabled) {
        c->ConsumeKeyboardFocusRequest(id);
        if (hovered) {
            c->SetMouseCursor(ForgeMouseCursor::ResizeEW);
            if (input.mousePressed[0]) input.activeId = id;
        }
        if (input.activeId == id) {
            c->SetMouseCursor(ForgeMouseCursor::ResizeEW);
            if (input.mouseDown[0]) {
                float mult = input.keyShift ? 0.1f : (input.keyAlt ? 10.0f : 1.0f);
                float next = *value + input.mouseDelta.x * speed * mult;
                if (maxVal > minVal) next = std::clamp(next, minVal, maxVal);
                if (next != *value) {
                    *value = next;
                    changed = true;
                }
            } else {
                input.activeId = FORGE_INVALID_ID;
                deactivated = true;
            }
        }
    }

    c->RecordLastItem(id, bounds, hovered, input.activeId == id, input.focusedId == id, deactivated, hovered && input.mousePressed[0]);
    if (!IsClippedOut(dl, bounds)) {
        const ForgeTheme& theme = c->GetTheme();
        const float alpha = disabled ? 0.45f : 1.0f;
        const ForgeColor& bgCol = (input.activeId == id) ? theme.widgetActive : (hovered ? theme.widgetHover : theme.widgetBase);
        dl.AddRoundedRect(bounds.Position(), bounds.Position() + bounds.Size(), 6.0f,
                          ScaleAlpha(bgCol, alpha).ToRGBA8());
        dl.AddBorder(bounds.Position(), bounds.Position() + bounds.Size(), 6.0f, 1.0f,
                     ScaleAlpha((input.activeId == id) ? theme.accent : theme.border, alpha).ToRGBA8());

        char valBuf[64];
        snprintf(valBuf, sizeof(valBuf), format ? format : "%.2f", *value);
        char lblBuf[128];
        CopyStringView(lblBuf, sizeof(lblBuf), label);
        const float textY = CapCenterY(font, bounds.y, bounds.h, 12.5f);
        font.AppendTextToDrawList(&dl, lblBuf, ForgeVec2(bounds.x + 10.0f, textY), 12.5f,
                                  ScaleAlpha(theme.textMuted, alpha).ToRGBA8());
        const ForgeVec2 vs = font.MeasureText(valBuf, 12.5f);
        font.AppendTextToDrawList(&dl, valBuf, ForgeVec2(bounds.x + bounds.w - vs.x - 10.0f, textY), 12.5f,
                                  ScaleAlpha(theme.textPrimary, alpha).ToRGBA8());
    }
    return changed;
}

static bool DragFloatN(std::string_view label, float* values, int count, float speed, float minVal, float maxVal,
                       const char* format, ForgeContext* ctx) {
    ForgeContext* c = ctx ? ctx : GetCurrentContext();
    if (!c || !values || count <= 0) return false;

    const float totalW = GetContentWidth(c);
    const float h = 26.0f;
    const float gap = 6.0f;
    const bool hasLabel = !label.empty() && !(label.size() >= 2 && label[0] == '#' && label[1] == '#');
    ForgeFont_MSDF& font = c->GetActiveFont();
    const float labelReserve = hasLabel ? std::min(140.0f, font.MeasureText(label.data(), 12.5f).x + 12.0f) : 0.0f;
    const float fieldsW = std::max(60.0f, totalW - labelReserve);
    const float itemW = (fieldsW - gap * static_cast<float>(count - 1)) / static_cast<float>(count);

    ForgeVec2 rowPos = AllocateSlot(totalW, h, c);
    ForgeDrawList& dl = c->GetDrawList();
    ForgeInputState& input = c->GetInput();
    const bool disabled = c->IsDisabled();

    c->PushID(label);
    bool changed = false;
    static constexpr const char* kAxes[4] = {"X", "Y", "Z", "W"};
    for (int i = 0; i < count; ++i) {
        c->PushID(i);
        ForgeID id = c->GetID(kAxes[i]);
        ForgeRect bounds(rowPos.x + static_cast<float>(i) * (itemW + gap), rowPos.y, itemW, h);
        bool hovered = !disabled && CanHover(c, bounds);

        if (!disabled) {
            if (hovered && input.mousePressed[0]) {
                input.activeId = id;
            }
            if (hovered) {
                c->SetMouseCursor(ForgeMouseCursor::ResizeEW);
            }
            if (input.activeId == id) {
                if (input.mouseDown[0]) {
                    float mult = 1.0f;
                    if (input.keyShift) mult = 0.1f;
                    else if (input.keyAlt) mult = 10.0f;
                    float nv = values[i] + input.mouseDelta.x * speed * mult;
                    if (maxVal > minVal) nv = std::clamp(nv, minVal, maxVal);
                    if (nv != values[i]) {
                        values[i] = nv;
                        changed = true;
                    }
                } else {
                    input.activeId = FORGE_INVALID_ID;
                }
            }
        }

        const ForgeTheme& theme = c->GetTheme();
        const uint32_t bg = (input.activeId == id) ? theme.widgetActive.ToRGBA8() : (hovered ? theme.widgetHover.ToRGBA8() : theme.widgetBase.ToRGBA8());
        const uint32_t bd = (input.activeId == id) ? theme.accent.ToRGBA8() : theme.border.ToRGBA8();
        dl.AddRoundedRectWithBorder(bounds.Position(), bounds.Position() + bounds.Size(), 5.0f, bg, 1.0f, bd);

        char valBuf[48];
        std::snprintf(valBuf, sizeof(valBuf), format ? format : "%.2f", values[i]);
        ForgeVec2 vs = font.MeasureText(valBuf, 12.0f);
        float ty = bounds.y + (bounds.h - vs.y) * 0.5f;
        font.AppendTextToDrawList(&dl, kAxes[i], ForgeVec2(bounds.x + 8.0f, ty), 11.5f, theme.textMuted.ToRGBA8());
        font.AppendTextToDrawList(&dl, valBuf, ForgeVec2(bounds.x + bounds.w - vs.x - 8.0f, ty), 12.0f, theme.textPrimary.ToRGBA8());
        c->PopID();
    }
    c->PopID();

    if (hasLabel) {
        ForgeVec2 ls = font.MeasureText(label.data(), 12.5f);
        float ly = rowPos.y + (h - ls.y) * 0.5f;
        font.AppendTextToDrawList(&dl, label.data(), ForgeVec2(rowPos.x + fieldsW + 10.0f, ly), 12.5f, c->GetTheme().textMuted.ToRGBA8());
    }
    return changed;
}

bool DragFloat2(std::string_view label, float values[2], float speed, float minVal, float maxVal,
                const char* format, ForgeContext* ctx) {
    return DragFloatN(label, values, 2, speed, minVal, maxVal, format, ctx);
}

bool DragFloat3(std::string_view label, float values[3], float speed, float minVal, float maxVal,
                const char* format, ForgeContext* ctx) {
    return DragFloatN(label, values, 3, speed, minVal, maxVal, format, ctx);
}

bool DragFloat4(std::string_view label, float values[4], float speed, float minVal, float maxVal,
                const char* format, ForgeContext* ctx) {
    return DragFloatN(label, values, 4, speed, minVal, maxVal, format, ctx);
}

bool DragInt(std::string_view label, int32_t* value, float speed, int32_t minVal, int32_t maxVal, ForgeContext* ctx) {
    if (!value) return false;
    float fv = static_cast<float>(*value);
    bool changed = DragFloat(label, &fv, speed, static_cast<float>(minVal), static_cast<float>(maxVal), "%.0f", ctx);
    if (changed) {
        *value = static_cast<int32_t>(std::round(fv));
    }
    return changed;
}

bool InputInt(std::string_view label, int32_t* value, int32_t step, int32_t stepFast, ForgeContext* ctx) {
    ForgeContext* c = ctx ? ctx : GetCurrentContext();
    if (!c || !value) return false;
    const float w = GetContentWidth(c);
    const float h = 26.0f;
    const float btnW = 24.0f;
    ForgeVec2 pos = AllocateSlot(w, h, c);
    ForgeDrawList& dl = c->GetDrawList();
    ForgeFont_MSDF& font = c->GetActiveFont();
    ForgeInputState& input = c->GetInput();
    const bool disabled = c->IsDisabled();

    ForgeRect box(pos.x, pos.y, w - btnW * 2.0f - 6.0f, h);
    ForgeRect minusRect(box.x + box.w + 3.0f, pos.y, btnW, h);
    ForgeRect plusRect(minusRect.x + btnW + 3.0f, pos.y, btnW, h);
    bool changed = false;
    const int32_t delta = input.keyShift ? stepFast : step;
    if (!disabled && c->IsInputAllowedForCurrentWindow() && input.mousePressed[0]) {
        if (IsHovered(minusRect, input.mousePos)) { *value -= delta; changed = true; }
        if (IsHovered(plusRect, input.mousePos)) { *value += delta; changed = true; }
    }

    ForgeRect full(pos.x, pos.y, w, h);
    c->RecordLastItem(c->GetID(label), full, !disabled && CanHover(c, full), false, false, changed, changed);
    if (!IsClippedOut(dl, full)) {
        const float alpha = disabled ? 0.45f : 1.0f;
        const ForgeTheme& theme = c->GetTheme();
        dl.AddRoundedRect(box.Position(), box.Position() + box.Size(), 6.0f, ScaleAlpha(theme.background, 0.72f * alpha).ToRGBA8());
        dl.AddBorder(box.Position(), box.Position() + box.Size(), 6.0f, 1.0f, ScaleAlpha(theme.border, alpha).ToRGBA8());
        char valBuf[32];
        snprintf(valBuf, sizeof(valBuf), "%d", *value);
        font.AppendTextToDrawList(&dl, valBuf, ForgeVec2(box.x + 10.0f, CapCenterY(font, box.y, box.h, 13.0f)), 13.0f,
                                  ScaleAlpha(theme.textPrimary, alpha).ToRGBA8());
        dl.AddRoundedRect(minusRect.Position(), minusRect.Position() + minusRect.Size(), 5.0f, ScaleAlpha(theme.widgetBase, alpha).ToRGBA8());
        dl.AddRoundedRect(plusRect.Position(), plusRect.Position() + plusRect.Size(), 5.0f, ScaleAlpha(theme.widgetBase, alpha).ToRGBA8());
        font.AppendTextToDrawList(&dl, "-", ForgeVec2(minusRect.x + 9.0f, CapCenterY(font, minusRect.y, h, 14.0f)), 14.0f, ScaleAlpha(theme.textPrimary, alpha).ToRGBA8());
        font.AppendTextToDrawList(&dl, "+", ForgeVec2(plusRect.x + 7.0f, CapCenterY(font, plusRect.y, h, 14.0f)), 14.0f, ScaleAlpha(theme.textPrimary, alpha).ToRGBA8());
    }
    return changed;
}

bool InputTextWithHint(std::string_view label, std::string_view hint, char* buffer, size_t bufferCapacity,
                       const ForgeDimension& width, ForgeContext* ctx) {
    bool changed = TextInput(label, buffer, bufferCapacity, width, ctx);
    ForgeContext* c = ctx ? ctx : GetCurrentContext();
    if (c && buffer && buffer[0] == '\0' && !hint.empty()) {
        ForgeRect rect = GetItemRect(c);
        ForgeFont_MSDF& font = c->GetActiveFont();
        char buf[128];
        CopyStringView(buf, sizeof(buf), hint);
        font.AppendTextToDrawList(&c->GetDrawList(), buf,
                                  ForgeVec2(rect.x + 10.0f, CapCenterY(font, rect.y, 28.0f, 13.0f)),
                                  13.0f, ScaleAlpha(c->GetTheme().textMuted, 0.72f).ToRGBA8());
    }
    return changed;
}

bool InputTextMultiline(std::string_view label, char* buffer, size_t bufferCapacity,
                        const ForgeVec2& size, ForgeContext* ctx) {
    ForgeContext* c = ctx ? ctx : GetCurrentContext();
    if (!c || !buffer || bufferCapacity == 0) return false;
    ForgeID id = c->GetID(label);
    ForgeInputState& input = c->GetInput();
    ForgeDrawList& dl = c->GetDrawList();
    ForgeFont_MSDF& font = c->GetActiveFont();
    const bool disabled = c->IsDisabled();

    const float w = (size.x > 0.0f) ? size.x : GetContentWidth(c);
    const float h = (size.y > 0.0f) ? size.y : 100.0f;
    ForgeVec2 pos = AllocateSlot(w, h, c);
    ForgeRect bounds(pos.x, pos.y, w, h);
    bool hovered = !disabled && CanHover(c, bounds);
    bool modified = false;
    bool deactivated = false;

    static ForgeID s_MultiCaretId = FORGE_INVALID_ID;
    static float s_MultiCaretBlink = 0.0f;
    static uint64_t s_MultiCaretFrame = 0;

    if (!disabled) {
        c->ConsumeKeyboardFocusRequest(id);
        if (hovered) c->SetMouseCursor(ForgeMouseCursor::IBeam);
        if (hovered && input.mousePressed[0]) {
            input.focusedId = id;
            s_MultiCaretId = id;
            s_MultiCaretBlink = 0.0f;
        }
        if (input.focusedId == id) {
            if (s_MultiCaretId != id) {
                s_MultiCaretId = id;
                s_MultiCaretBlink = 0.0f;
            }
            size_t len = std::strlen(buffer);
            if (input.keyBackspace && len > 0) {
                buffer[len - 1] = '\0';
                s_MultiCaretBlink = 0.0f;
                modified = true;
            }
            if (input.keyEnter && len + 1 < bufferCapacity) {
                buffer[len++] = '\n';
                buffer[len] = '\0';
                s_MultiCaretBlink = 0.0f;
                modified = true;
            }
            if (input.textInputLength > 0 && len + input.textInputLength < bufferCapacity) {
                std::memcpy(buffer + len, input.textInputBuffer, input.textInputLength);
                buffer[len + input.textInputLength] = '\0';
                s_MultiCaretBlink = 0.0f;
                modified = true;
            }
            if (input.mousePressed[0] && !hovered) {
                input.focusedId = FORGE_INVALID_ID;
                if (s_MultiCaretId == id) s_MultiCaretId = FORGE_INVALID_ID;
                deactivated = true;
            }
        }
    }

    const bool focused = (input.focusedId == id);
    bool showCaret = false;
    if (focused) {
        if (s_MultiCaretFrame != c->FrameIndex()) {
            s_MultiCaretFrame = c->FrameIndex();
            const float dt = std::min(c->GetDeltaTime(), 0.25f);
            s_MultiCaretBlink += dt;
            if (s_MultiCaretBlink >= 1.06f) s_MultiCaretBlink = 0.0f;
        }
        showCaret = (s_MultiCaretBlink < 0.53f);
    }
    c->RecordLastItem(id, bounds, hovered, focused, focused, deactivated, hovered && input.mousePressed[0]);
    if (!IsClippedOut(dl, bounds)) {
        const ForgeTheme& theme = c->GetTheme();
        dl.AddRoundedRect(bounds.Position(), bounds.Position() + bounds.Size(), 6.0f,
                          ScaleAlpha(theme.background, focused ? 0.88f : 0.62f).ToRGBA8());
        dl.AddBorder(bounds.Position(), bounds.Position() + bounds.Size(), 6.0f, 1.0f,
                     focused ? theme.accent.ToRGBA8() : theme.border.ToRGBA8());
        dl.PushClipRect(ForgeVec4(bounds.x + 6.0f, bounds.y + 6.0f, bounds.x + bounds.w - 6.0f, bounds.y + bounds.h - 6.0f));
        const float lineH = std::max(font.MeasureText("Ay", 13.0f).y * 1.2f, 16.0f);
        float cy = bounds.y + 8.0f;
        const char* cur = buffer;
        char lineBuf[256];
        while (*cur && cy < bounds.y + bounds.h) {
            const char* nl = std::strchr(cur, '\n');
            const size_t n = nl ? static_cast<size_t>(nl - cur) : std::strlen(cur);
            const size_t cp = std::min(n, sizeof(lineBuf) - 1);
            if (cp > 0) std::memcpy(lineBuf, cur, cp);
            lineBuf[cp] = '\0';
            font.AppendTextToDrawList(&dl, lineBuf, ForgeVec2(bounds.x + 8.0f, cy), 13.0f, theme.textPrimary.ToRGBA8());
            if (!nl && showCaret) {
                const float caretX = bounds.x + 8.0f + font.MeasureText(lineBuf, 13.0f).x + 1.0f;
                dl.AddRect(ForgeVec2(caretX, cy), ForgeVec2(caretX + 1.5f, cy + lineH - 2.0f), theme.accent.ToRGBA8());
            }
            cy += lineH;
            if (!nl) break;
            cur = nl + 1;
        }
        if (showCaret && buffer[0] == '\0') {
            dl.AddRect(ForgeVec2(bounds.x + 9.0f, bounds.y + 8.0f), ForgeVec2(bounds.x + 10.5f, bounds.y + 8.0f + lineH - 2.0f), theme.accent.ToRGBA8());
        }
        dl.PopClipRect();
    }
    return modified;
}

bool BeginCombo(std::string_view label, std::string_view previewValue, const ForgeDimension& width, ForgeContext* ctx) {
    ForgeContext* c = ctx ? ctx : GetCurrentContext();
    if (!c) return false;
    const ForgeID id = c->GetID(label);
    bool* open = c->GetBoolState(id, false);
    if (!open) return false;

    const float w = (width.mode == ForgeSizingMode::Fixed) ? width.value : GetContentWidth(c);
    const float h = 28.0f;
    ForgeVec2 pos = AllocateSlot(w, h, c);
    ForgeRect bounds(pos.x, pos.y, w, h);
    ForgeDrawList& dl = c->GetDrawList();
    ForgeFont_MSDF& font = c->GetActiveFont();
    const bool hovered = !c->IsDisabled() && CanHover(c, bounds);

    if (!c->IsDisabled() && hovered && c->GetInput().mousePressed[0]) {
        *open = !(*open);
    }

    const ForgeTheme& theme = c->GetTheme();
    dl.AddRoundedRect(bounds.Position(), bounds.Position() + bounds.Size(), 6.0f, (hovered || *open) ? theme.widgetHover.ToRGBA8() : theme.widgetBase.ToRGBA8());
    dl.AddBorder(bounds.Position(), bounds.Position() + bounds.Size(), 6.0f, 1.0f, *open ? theme.accent.ToRGBA8() : theme.border.ToRGBA8());
    char buf[128];
    CopyStringView(buf, sizeof(buf), previewValue);
    font.AppendTextToDrawList(&dl, buf, ForgeVec2(bounds.x + 10.0f, CapCenterY(font, bounds.y, h, 13.0f)), 13.0f, theme.textPrimary.ToRGBA8());
    DrawChevron(dl, ForgeVec2(bounds.x + bounds.w - 14.0f, bounds.y + h * 0.5f), 7.0f, *open ? 2 : 1, theme.textMuted.ToRGBA8());

    if (!(*open)) return false;
    PushContainerLayout(bounds.x + 4.0f, bounds.y + h + 6.0f, w - 8.0f, 2.0f, false);
    return true;
}

void EndCombo(ForgeContext*) {
    PopContainerLayout();
}

bool BeginTabBar(std::string_view idStr, ForgeContext* ctx) {
    ForgeContext* c = ctx ? ctx : GetCurrentContext();
    if (!c || g_TabBarStackDepth >= MAX_TAB_BARS) return false;
    const ForgeID id = c->GetID(idStr);
    int32_t* selected = c->GetIntState(id, 0);
    if (!selected) return false;

    const float w = GetContentWidth(c);
    ForgeVec2 pos = AllocateSlot(w, 34.0f, c);
    ForgeDrawList& dl = c->GetDrawList();
    const ForgeTheme& theme = c->GetTheme();
    dl.AddRoundedRect(pos, pos + ForgeVec2(w, 34.0f), 8.0f, ScaleAlpha(theme.panelHeader, 0.72f).ToRGBA8());
    dl.AddBorder(pos, pos + ForgeVec2(w, 34.0f), 8.0f, 1.0f, ScaleAlpha(theme.border, 0.85f).ToRGBA8());

    auto& tb = g_TabBarStack[g_TabBarStackDepth++];
    tb.id = id;
    tb.selectedIdx = selected;
    tb.curIdx = 0;
    tb.startX = pos.x + 3.0f;
    tb.startY = pos.y + 3.0f;
    tb.curX = pos.x + 3.0f;
    tb.totalW = w;
    return true;
}

bool BeginTabItem(std::string_view label, bool* open, ForgeContext* ctx) {
    ForgeContext* c = ctx ? ctx : GetCurrentContext();
    if (!c || g_TabBarStackDepth == 0) return false;
    if (open && !(*open)) return false;
    auto& tb = g_TabBarStack[g_TabBarStackDepth - 1];
    const int32_t idx = tb.curIdx++;

    ForgeFont_MSDF& font = c->GetActiveFont();
    char buf[64];
    CopyStringView(buf, sizeof(buf), label);
    const ForgeVec2 ts = font.MeasureText(buf, 12.0f);
    const float tabW = ts.x + 24.0f;
    ForgeRect tabRect(tb.curX, tb.startY, tabW, 28.0f);
    tb.curX += tabW + 3.0f;

    const bool active = (*tb.selectedIdx == idx);
    const bool hovered = CanHover(c, tabRect);
    if (hovered && c->GetInput().mousePressed[0]) {
        *tb.selectedIdx = idx;
    }

    ForgeDrawList& dl = c->GetDrawList();
    const ForgeTheme& theme = c->GetTheme();
    if (active) {
        dl.AddRoundedRect(tabRect.Position(), tabRect.Position() + tabRect.Size(), 6.0f, theme.widgetActive.ToRGBA8());
        dl.AddBorder(tabRect.Position(), tabRect.Position() + tabRect.Size(), 6.0f, 1.0f, theme.accent.ToRGBA8());
    } else if (hovered) {
        dl.AddRoundedRect(tabRect.Position(), tabRect.Position() + tabRect.Size(), 6.0f, theme.widgetHover.ToRGBA8());
    }
    font.AppendTextToDrawList(&dl, buf, ForgeVec2(tabRect.x + 12.0f, CapCenterY(font, tabRect.y, tabRect.h, 12.0f)),
                              12.0f, active ? theme.textPrimary.ToRGBA8() : theme.textMuted.ToRGBA8());
    return (*tb.selectedIdx == idx);
}

void EndTabItem(ForgeContext*) {}

void EndTabBar(ForgeContext*) {
    if (g_TabBarStackDepth > 0) g_TabBarStackDepth--;
}

// -----------------------------------------------------------------------------
// Menus, Trees, Tables, and Drag-Drop
// -----------------------------------------------------------------------------
bool BeginMenuBar(ForgeContext* ctx) {
    ForgeContext* c = ctx ? ctx : GetCurrentContext();
    if (!c) return false;
    const float w = GetContentWidth(c);
    ForgeVec2 pos = AllocateSlot(w, 26.0f, c);
    g_MenuBarSavedCursor = GetLayoutCursor();
    ForgeDrawList& dl = c->GetDrawList();
    dl.AddRoundedRect(pos, pos + ForgeVec2(w, 26.0f), 4.0f, ScaleAlpha(c->GetTheme().panelHeader, 0.85f).ToRGBA8());
    PushContainerLayout(pos.x + 6.0f, pos.y + 2.0f, w - 12.0f, 6.0f, true);
    return true;
}

void EndMenuBar(ForgeContext*) {
    PopContainerLayout();
    SetLayoutCursor(g_MenuBarSavedCursor);
}

bool BeginMenu(std::string_view label, bool enabled, ForgeContext* ctx) {
    ForgeContext* c = ctx ? ctx : GetCurrentContext();
    if (!c) return false;
    const ForgeID id = c->GetID(label);
    ForgeFont_MSDF& font = c->GetActiveFont();
    char buf[64];
    CopyStringView(buf, sizeof(buf), label);
    const ForgeVec2 ts = font.MeasureText(buf, 12.5f);
    ForgeVec2 pos = AllocateSlot(ts.x + 16.0f, 22.0f, c);
    ForgeRect bounds(pos.x, pos.y, ts.x + 16.0f, 22.0f);
    const bool hovered = enabled && CanHover(c, bounds);
    if (hovered && c->GetInput().mousePressed[0]) {
        g_OpenMenuId = (g_OpenMenuId == id) ? FORGE_INVALID_ID : id;
    }
    const bool isOpen = (g_OpenMenuId == id);
    ForgeDrawList& dl = c->GetDrawList();
    const ForgeTheme& theme = c->GetTheme();
    if (hovered || isOpen) {
        dl.AddRoundedRect(bounds.Position(), bounds.Position() + bounds.Size(), 4.0f,
                          (isOpen ? theme.widgetActive : theme.widgetHover).ToRGBA8());
    }
    font.AppendTextToDrawList(&dl, buf, ForgeVec2(bounds.x + 8.0f, CapCenterY(font, bounds.y, bounds.h, 12.5f)),
                              12.5f, ScaleAlpha(theme.textPrimary, enabled ? 1.0f : 0.45f).ToRGBA8());
    if (!isOpen) return false;
    PushContainerLayout(bounds.x, bounds.y + 24.0f, 180.0f, 2.0f, false);
    return true;
}

void EndMenu(ForgeContext*) {
    PopContainerLayout();
}

bool MenuItem(std::string_view label, std::string_view shortcut, bool selected, bool enabled, ForgeContext* ctx) {
    ForgeContext* c = ctx ? ctx : GetCurrentContext();
    if (!c) return false;
    const float w = GetContentWidth(c);
    const float h = 24.0f;
    ForgeVec2 pos = AllocateSlot(w, h, c);
    ForgeRect bounds(pos.x, pos.y, w, h);
    const bool hovered = enabled && CanHover(c, bounds);
    const bool clicked = (hovered && c->GetInput().mousePressed[0]);
    ForgeDrawList& dl = c->GetDrawList();
    ForgeFont_MSDF& font = c->GetActiveFont();
    const ForgeTheme& theme = c->GetTheme();
    if (hovered) dl.AddRoundedRect(bounds.Position(), bounds.Position() + bounds.Size(), 4.0f, theme.widgetHover.ToRGBA8());
    char buf[96];
    CopyStringView(buf, sizeof(buf), label);
    font.AppendTextToDrawList(&dl, buf, ForgeVec2(bounds.x + 10.0f, CapCenterY(font, bounds.y, h, 12.5f)),
                              12.5f, ScaleAlpha(theme.textPrimary, enabled ? 1.0f : 0.45f).ToRGBA8());
    if (!shortcut.empty()) {
        char scBuf[32];
        CopyStringView(scBuf, sizeof(scBuf), shortcut);
        const ForgeVec2 scs = font.MeasureText(scBuf, 11.5f);
        font.AppendTextToDrawList(&dl, scBuf, ForgeVec2(bounds.x + bounds.w - scs.x - 10.0f, CapCenterY(font, bounds.y, h, 11.5f)),
                                  11.5f, theme.textMuted.ToRGBA8());
    }
    if (selected) {
        DrawCheckmark(dl, ForgeVec2(bounds.x + bounds.w - 22.0f, bounds.y + 5.0f), 14.0f, 1.6f, theme.accent.ToRGBA8());
    }
    if (clicked) g_OpenMenuId = FORGE_INVALID_ID;
    return clicked;
}

bool MenuItem(std::string_view label, std::string_view shortcut, bool* selected, bool enabled, ForgeContext* ctx) {
    bool cur = selected ? *selected : false;
    bool clicked = MenuItem(label, shortcut, cur, enabled, ctx);
    if (clicked && selected) *selected = !(*selected);
    return clicked;
}

void SetNextItemOpen(bool isOpen, ForgeContext*) noexcept {
    g_HasNextItemOpen = true;
    g_NextItemOpenValue = isOpen;
}

bool TreeNodeEx(std::string_view label, bool defaultOpen, bool isLeaf, ForgeContext* ctx) {
    ForgeContext* c = ctx ? ctx : GetCurrentContext();
    if (!c) return false;
    const ForgeID id = c->GetID(label);
    bool* state = c->GetBoolState(id, defaultOpen);
    if (!state) return false;

    if (g_HasNextItemOpen) {
        *state = g_NextItemOpenValue;
        g_HasNextItemOpen = false;
    }

    const float w = GetContentWidth(c);
    const float h = 24.0f;
    ForgeVec2 pos = AllocateSlot(w, h, c);
    ForgeRect bounds(pos.x + g_TreeIndent, pos.y, std::max(w - g_TreeIndent, 20.0f), h);
    const bool hovered = !c->IsDisabled() && CanHover(c, bounds);
    bool clicked = false;
    if (!c->IsDisabled() && hovered && c->GetInput().mousePressed[0]) {
        clicked = true;
        if (!isLeaf) *state = !(*state);
    }

    c->RecordLastItem(id, bounds, hovered, false, false, false, clicked);
    ForgeDrawList& dl = c->GetDrawList();
    ForgeFont_MSDF& font = c->GetActiveFont();
    if (!IsClippedOut(dl, bounds)) {
        const ForgeTheme& theme = c->GetTheme();
        if (hovered) dl.AddRoundedRect(bounds.Position(), bounds.Position() + bounds.Size(), 4.0f, ScaleAlpha(theme.widgetHover, 0.72f).ToRGBA8());
        if (!isLeaf) {
            DrawChevron(dl, ForgeVec2(bounds.x + 10.0f, bounds.y + h * 0.5f), 6.5f, *state ? 1 : 0, theme.textMuted.ToRGBA8());
        }
        char buf[128];
        CopyStringView(buf, sizeof(buf), label);
        font.AppendTextToDrawList(&dl, buf, ForgeVec2(bounds.x + 22.0f, CapCenterY(font, bounds.y, h, 13.0f)),
                                  13.0f, theme.textPrimary.ToRGBA8());
    }

    if (!isLeaf && *state) {
        g_TreeIndent += 16.0f;
        return true;
    }
    return false;
}

void TreePop(ForgeContext*) {
    g_TreeIndent = std::max(0.0f, g_TreeIndent - 16.0f);
}

struct TablePersistEntry {
    ForgeID id = FORGE_INVALID_ID;
    int32_t colCount = 0;
    float colWidths[MAX_TABLE_COLS] = {};
};
TablePersistEntry g_TablePersist[MAX_TABLES];
size_t g_TablePersistCount = 0;

TablePersistEntry* FindOrAllocTablePersist(ForgeID id, int32_t colCount) noexcept {
    if (id == FORGE_INVALID_ID) return nullptr;
    for (size_t i = 0; i < g_TablePersistCount; ++i) {
        if (g_TablePersist[i].id == id) return &g_TablePersist[i];
    }
    if (g_TablePersistCount < MAX_TABLES) {
        auto& e = g_TablePersist[g_TablePersistCount++];
        e = {};
        e.id = id;
        e.colCount = colCount;
        return &e;
    }
    return nullptr;
}

bool BeginTable(std::string_view idStr, int32_t columnCount, float outerWidth, ForgeContext* ctx) {
    ForgeContext* c = ctx ? ctx : GetCurrentContext();
    if (!c || columnCount <= 0 || columnCount > static_cast<int32_t>(MAX_TABLE_COLS) || g_TableStackDepth >= MAX_TABLES) {
        return false;
    }
    const float w = (outerWidth > 0.0f) ? outerWidth : GetContentWidth(c);
    const ForgeVec2 cur = GetLayoutCursor();
    auto& tbl = g_TableStack[g_TableStackDepth++];
    tbl = {};
    tbl.id = c->GetID(idStr);
    tbl.colCount = columnCount;
    tbl.startX = cur.x;
    tbl.curY = cur.y;
    tbl.totalW = w;
    const float defaultW = w / static_cast<float>(columnCount);
    for (int32_t i = 0; i < columnCount; ++i) tbl.colWidths[i] = defaultW;
    if (const auto* persist = FindOrAllocTablePersist(tbl.id, columnCount)) {
        if (persist->colCount == columnCount && persist->colWidths[0] > 0.0f) {
            for (int32_t i = 0; i < columnCount; ++i) tbl.colWidths[i] = persist->colWidths[i];
        }
    }
    return true;
}

void TableSetupColumn(std::string_view label, float initWidthOrWeight, ForgeContext*) {
    if (g_TableStackDepth == 0) return;
    auto& tbl = g_TableStack[g_TableStackDepth - 1];
    if (tbl.setupCount >= tbl.colCount) return;
    const int32_t i = tbl.setupCount++;
    CopyStringView(tbl.colNames[i], sizeof(tbl.colNames[i]), label);
    if (initWidthOrWeight > 0.0f) {
        const auto* persist = FindOrAllocTablePersist(tbl.id, tbl.colCount);
        const bool hasSaved = persist && persist->colCount == tbl.colCount && persist->colWidths[i] > 0.0f;
        if (!hasSaved) tbl.colWidths[i] = initWidthOrWeight;
    }
}

void TableHeadersRow(ForgeContext* ctx) {
    ForgeContext* c = ctx ? ctx : GetCurrentContext();
    if (!c || g_TableStackDepth == 0) return;
    auto& tbl = g_TableStack[g_TableStackDepth - 1];
    ForgeDrawList& dl = c->GetDrawList();
    ForgeFont_MSDF& font = c->GetActiveFont();
    ForgeInputState& input = c->GetInput();
    const ForgeTheme& theme = c->GetTheme();
    ForgeRect rowRect(tbl.startX, tbl.curY, tbl.totalW, 24.0f);
    if (!IsClippedOut(dl, rowRect)) {
        dl.AddRoundedRect(rowRect.Position(), rowRect.Position() + rowRect.Size(), 4.0f,
                          ScaleAlpha(theme.panelHeader, 0.90f).ToRGBA8());
        float cx = tbl.startX;
        for (int32_t i = 0; i < tbl.colCount; ++i) {
            font.AppendTextToDrawList(&dl, tbl.colNames[i],
                                      ForgeVec2(cx + 8.0f, CapCenterY(font, tbl.curY, 24.0f, 12.0f)),
                                      12.0f, theme.textPrimary.ToRGBA8());
            cx += tbl.colWidths[i];
            if (i + 1 < tbl.colCount) {
                const ForgeID divId = HashCombine(tbl.id, 0x54424C434F4C00ULL + static_cast<uint64_t>(i));
                const ForgeRect divRect(cx - 3.0f, tbl.curY, 6.0f, 24.0f);
                const bool divHover = (input.activeId == FORGE_INVALID_ID) && CanHover(c, divRect);
                if (divHover && input.mousePressed[0]) {
                    input.activeId = divId;
                }
                const bool divActive = (input.activeId == divId);
                if (divActive) {
                    if (input.mouseDown[0]) {
                        const float minColW = 36.0f;
                        const float maxGrow = std::max(0.0f, tbl.colWidths[i + 1] - minColW);
                        const float maxShrink = std::max(0.0f, tbl.colWidths[i] - minColW);
                        const float d = std::clamp(input.mouseDelta.x, -maxShrink, maxGrow);
                        if (std::fabs(d) > 0.01f) {
                            tbl.colWidths[i] += d;
                            tbl.colWidths[i + 1] -= d;
                            if (auto* persist = FindOrAllocTablePersist(tbl.id, tbl.colCount)) {
                                persist->colCount = tbl.colCount;
                                for (int32_t k = 0; k < tbl.colCount; ++k) {
                                    persist->colWidths[k] = tbl.colWidths[k];
                                }
                            }
                        }
                        c->SetMouseCursor(ForgeMouseCursor::ResizeEW);
                    } else {
                        input.activeId = FORGE_INVALID_ID;
                    }
                } else if (divHover) {
                    c->SetMouseCursor(ForgeMouseCursor::ResizeEW);
                }
                const ForgeColor& dc = (divActive || divHover) ? theme.accent : theme.border;
                dl.AddRect(ForgeVec2(cx - 0.5f, tbl.curY + 3.0f), ForgeVec2(cx + 0.5f, tbl.curY + 21.0f),
                           ScaleAlpha(dc, (divActive || divHover) ? 0.90f : 0.40f).ToRGBA8());
            }
        }
    }
    tbl.curY += 26.0f;
}

void TableNextRow(float minRowHeight, ForgeContext* ctx) {
    ForgeContext* c = ctx ? ctx : GetCurrentContext();
    if (g_TableStackDepth == 0) return;
    auto& tbl = g_TableStack[g_TableStackDepth - 1];
    if (tbl.curCol >= 0) tbl.curY += tbl.rowH + 2.0f;
    tbl.rowH = minRowHeight;
    tbl.curCol = -1;
    tbl.rowIndex++;
    if (c && (tbl.rowIndex % 2 == 1)) {
        ForgeDrawList& dl = c->GetDrawList();
        const ForgeTheme& theme = c->GetTheme();
        ForgeRect rowRect(tbl.startX, tbl.curY, tbl.totalW, tbl.rowH);
        if (!IsClippedOut(dl, rowRect)) {
            dl.AddRoundedRect(rowRect.Position(), rowRect.Position() + rowRect.Size(), 3.0f,
                              ScaleAlpha(theme.widgetBase, 0.25f).ToRGBA8());
        }
    }
}

bool TableNextColumn(ForgeContext* ctx) {
    ForgeContext* c = ctx ? ctx : GetCurrentContext();
    if (!c || g_TableStackDepth == 0) return false;
    auto& tbl = g_TableStack[g_TableStackDepth - 1];
    tbl.curCol++;
    if (tbl.curCol >= tbl.colCount) {
        TableNextRow(tbl.rowH, c);
        tbl.curCol = 0;
    }
    float cx = tbl.startX;
    for (int32_t i = 0; i < tbl.curCol; ++i) cx += tbl.colWidths[i];
    SetLayoutCursor(ForgeVec2(cx, tbl.curY));
    ForgeRect cell(cx, tbl.curY, tbl.colWidths[tbl.curCol], tbl.rowH);
    return !IsClippedOut(c->GetDrawList(), cell);
}

void EndTable(ForgeContext*) {
    if (g_TableStackDepth == 0) return;
    const auto tbl = g_TableStack[--g_TableStackDepth];
    SetLayoutCursor(ForgeVec2(tbl.startX, tbl.curY + tbl.rowH + 6.0f));
}

bool BeginDragDropSource(ForgeContext* ctx) {
    ForgeContext* c = ctx ? ctx : GetCurrentContext();
    if (!c) return false;
    if (c->GetLastItem().active && c->GetInput().mouseDown[0]) {
        g_DragDropSourceActive = true;
        return true;
    }
    return false;
}

bool SetDragDropPayload(std::string_view type, const void* data, size_t size, ForgeContext*) {
    if (!g_DragDropSourceActive || size > sizeof(g_DragDropPayload.data)) return false;
    CopyStringView(g_DragDropPayload.type, sizeof(g_DragDropPayload.type), type);
    if (data && size > 0) std::memcpy(g_DragDropPayload.data, data, size);
    g_DragDropPayload.dataSize = size;
    g_DragDropPayload.active = true;
    return true;
}

void EndDragDropSource(ForgeContext*) {
    g_DragDropSourceActive = false;
}

bool BeginDragDropTarget(ForgeContext* ctx) {
    ForgeContext* c = ctx ? ctx : GetCurrentContext();
    if (!c || !g_DragDropPayload.active) return false;
    return c->GetLastItem().hovered;
}

const ForgeDragDropPayload* AcceptDragDropPayload(std::string_view type, ForgeContext* ctx) {
    ForgeContext* c = ctx ? ctx : GetCurrentContext();
    if (!c || !g_DragDropPayload.active) return nullptr;
    if (std::string_view(g_DragDropPayload.type) != type) return nullptr;
    if (c->GetInput().mouseReleased[0]) {
        return &g_DragDropPayload;
    }
    return nullptr;
}

void EndDragDropTarget(ForgeContext* ctx) {
    ForgeContext* c = ctx ? ctx : GetCurrentContext();
    if (c && c->GetInput().mouseReleased[0]) {
        g_DragDropPayload.active = false;
    }
}

const ForgeDragDropPayload* GetDragDropPayload(ForgeContext*) noexcept {
    return g_DragDropPayload.active ? &g_DragDropPayload : nullptr;
}

// -----------------------------------------------------------------------------
// Docking and Layout Persistence
// -----------------------------------------------------------------------------
bool Splitter(std::string_view idStr, const ForgeRect& parentBounds, float* ratio, ForgeSplitDir dir,
              float minRatio, float maxRatio, ForgeContext* ctx) {
    ForgeContext* c = ctx ? ctx : GetCurrentContext();
    if (!c || !ratio || dir == ForgeSplitDir::None) return false;
    if (parentBounds.w <= 1.0f || parentBounds.h <= 1.0f) return false;

    const float r = std::clamp(*ratio, minRatio, maxRatio);
    const float halfThickness = 3.0f;
    const bool vertical = (dir == ForgeSplitDir::Left || dir == ForgeSplitDir::Right);
    ForgeRect bar{};
    if (dir == ForgeSplitDir::Left) {
        const float sx = parentBounds.x + parentBounds.w * r;
        bar = ForgeRect(sx - halfThickness, parentBounds.y, halfThickness * 2.0f, parentBounds.h);
    } else if (dir == ForgeSplitDir::Right) {
        const float sx = parentBounds.x + parentBounds.w * (1.0f - r);
        bar = ForgeRect(sx - halfThickness, parentBounds.y, halfThickness * 2.0f, parentBounds.h);
    } else if (dir == ForgeSplitDir::Up) {
        const float sy = parentBounds.y + parentBounds.h * r;
        bar = ForgeRect(parentBounds.x, sy - halfThickness, parentBounds.w, halfThickness * 2.0f);
    } else {
        const float sy = parentBounds.y + parentBounds.h * (1.0f - r);
        bar = ForgeRect(parentBounds.x, sy - halfThickness, parentBounds.w, halfThickness * 2.0f);
    }

    const ForgeID id = c->GetID(idStr);
    ForgeInputState& input = c->GetInput();
    const bool hovered = (input.activeId == FORGE_INVALID_ID) && bar.Contains(input.mousePos);

    if (hovered && input.mousePressed[0]) {
        input.activeId = id;
    }

    bool changed = false;
    const bool active = (input.activeId == id);
    if (active) {
        if (input.mouseDown[0]) {
            const float delta = vertical ? (input.mouseDelta.x / parentBounds.w)
                                         : (input.mouseDelta.y / parentBounds.h);
            const float signedDelta = (dir == ForgeSplitDir::Right || dir == ForgeSplitDir::Down) ? -delta : delta;
            const float next = std::clamp(*ratio + signedDelta, minRatio, maxRatio);
            if (std::fabs(next - *ratio) > 0.0001f) {
                *ratio = next;
                changed = true;
            }
            c->SetMouseCursor(vertical ? ForgeMouseCursor::ResizeEW : ForgeMouseCursor::ResizeNS);
        } else {
            input.activeId = FORGE_INVALID_ID;
        }
    } else if (hovered) {
        c->SetMouseCursor(vertical ? ForgeMouseCursor::ResizeEW : ForgeMouseCursor::ResizeNS);
    }

    ForgeDrawList& dl = c->GetDrawList();
    const ForgeTheme& theme = c->GetTheme();
    const float lineAlpha = active ? 0.90f : (hovered ? 0.65f : 0.25f);
    const ForgeColor lineCol = (active || hovered) ? theme.accent : theme.border;
    const uint32_t col = ForgeColor(lineCol.r, lineCol.g, lineCol.b, lineAlpha).ToRGBA8();
    if (vertical) {
        const float cx = bar.x + halfThickness;
        dl.AddRect(ForgeVec2(cx - 1.0f, bar.y), ForgeVec2(cx + 1.0f, bar.y + bar.h), col);
        if (hovered || active) {
            const float cy = bar.y + bar.h * 0.5f;
            const uint32_t dotCol = ScaleAlpha(theme.textPrimary, 0.85f).ToRGBA8();
            for (int di = -1; di <= 1; ++di) {
                dl.AddCircle(ForgeVec2(cx, cy + static_cast<float>(di) * 7.0f), 1.4f, dotCol);
            }
        }
    } else {
        const float cy = bar.y + halfThickness;
        dl.AddRect(ForgeVec2(bar.x, cy - 1.0f), ForgeVec2(bar.x + bar.w, cy + 1.0f), col);
        if (hovered || active) {
            const float cx = bar.x + bar.w * 0.5f;
            const uint32_t dotCol = ScaleAlpha(theme.textPrimary, 0.85f).ToRGBA8();
            for (int di = -1; di <= 1; ++di) {
                dl.AddCircle(ForgeVec2(cx + static_cast<float>(di) * 7.0f, cy), 1.4f, dotCol);
            }
        }
    }
    return changed;
}

uint32_t DockSpace(uint32_t id, const ForgeVec2& size, ForgeContext* ctx, const ForgeVec2& origin) {
    ForgeContext* c = ctx ? ctx : GetCurrentContext();
    if (!c) return 0;
    g_ActiveDockSpaceId = id;
    c->SetActiveDockSpaceId(id);
    ForgeDockNodeInfo* root = AllocDockNode(id);
    if (!root) return 0;
    const float w = (size.x > 0.0f) ? size.x : std::max(0.0f, c->RootWidth() - origin.x);
    const float h = (size.y > 0.0f) ? size.y : std::max(0.0f, c->RootHeight() - origin.y);
    const ForgeRect rootRect(origin.x, origin.y, w, h);
    RecomputeDockBounds(root, rootRect);

    bool anyRatioChanged = false;
    c->PushID(static_cast<int32_t>(id));
    for (auto& node : g_DockNodes) {
        if (!node.active || node.splitDir == ForgeSplitDir::None || node.childA == 0 || node.childB == 0) {
            continue;
        }
        c->PushID(static_cast<int32_t>(node.id));
        if (Splitter("DockSplit", node.bounds, &node.splitRatio, node.splitDir, 0.1f, 0.9f, c)) {
            anyRatioChanged = true;
        }
        c->PopID();
    }
    c->PopID();

    if (anyRatioChanged) {
        RecomputeDockBounds(root, rootRect);
    }
    return root->id;
}

void DockBuilderRemoveNode(uint32_t nodeId, ForgeContext*) noexcept {
    if (auto* n = FindDockNode(nodeId)) n->active = false;
}

void DockBuilderAddNode(uint32_t nodeId, ForgeContext*) noexcept {
    AllocDockNode(nodeId);
}

void DockBuilderSetNodeSize(uint32_t nodeId, const ForgeVec2& size, ForgeContext*) noexcept {
    if (auto* n = FindDockNode(nodeId)) {
        n->bounds.w = size.x;
        n->bounds.h = size.y;
    }
}

uint32_t DockBuilderSplitNode(uint32_t nodeId, ForgeSplitDir dir, float sizeRatio,
                              uint32_t* outIdAtDir, uint32_t* outIdOpposite, ForgeContext*) noexcept {
    auto* parent = FindDockNode(nodeId);
    if (!parent) return 0;
    const uint32_t idA = AllocUniqueDockNodeId();
    const uint32_t idB = AllocUniqueDockNodeId();
    AllocDockNode(idA);
    AllocDockNode(idB);
    parent->splitDir = dir;
    parent->splitRatio = std::clamp(sizeRatio, 0.1f, 0.9f);
    parent->childA = idA;
    parent->childB = idB;
    if (outIdAtDir) *outIdAtDir = idA;
    if (outIdOpposite) *outIdOpposite = idB;
    RecomputeDockBounds(parent, parent->bounds);
    return idA;
}

void DockBuilderDockWindow(std::string_view windowName, uint32_t nodeId, ForgeContext*) noexcept {
    for (size_t i = 0; i < g_DockWindowCount; ++i) {
        if (std::string_view(g_DockWindows[i].name) == windowName) {
            g_DockWindows[i].nodeId = nodeId;
            return;
        }
    }
    if (g_DockWindowCount < MAX_DOCK_WINDOWS) {
        CopyStringView(g_DockWindows[g_DockWindowCount].name, sizeof(g_DockWindows[0].name), windowName);
        g_DockWindows[g_DockWindowCount].nodeId = nodeId;
        g_DockWindowCount++;
    }
}

void DockBuilderFinish(uint32_t nodeId, ForgeContext*) noexcept {
    if (auto* n = FindDockNode(nodeId)) {
        RecomputeDockBounds(n, n->bounds);
    }
}

ForgeRect GetDockNodeRect(uint32_t nodeId, ForgeContext*) noexcept {
    auto* n = FindDockNode(nodeId);
    return n ? n->bounds : ForgeRect{};
}

static uint32_t FindLeafRecursive(ForgeDockNodeInfo* node, ForgeVec2 pos, ForgeDockDropZone* outZone, float edgeRatio) noexcept {
    if (!node || !node->active || !node->bounds.Contains(pos)) return 0;
    if (node->splitDir != ForgeSplitDir::None && node->childA != 0 && node->childB != 0) {
        if (uint32_t a = FindLeafRecursive(FindDockNode(node->childA), pos, outZone, edgeRatio)) return a;
        if (uint32_t b = FindLeafRecursive(FindDockNode(node->childB), pos, outZone, edgeRatio)) return b;
        return 0;
    }
    if (outZone) {
        const ForgeDockDropZone edge = HitTestRectEdgeZone(node->bounds, pos, edgeRatio);
        *outZone = (edge != ForgeDockDropZone::None) ? edge : ForgeDockDropZone::Center;
    }
    return node->id;
}

uint32_t GetActiveDockSpaceId() noexcept {
    return g_ActiveDockSpaceId;
}

bool DockLeafHasOnlyWindow(uint32_t nodeId, std::string_view windowName) noexcept {
    if (nodeId == 0) return false;
    size_t matchCount = 0;
    size_t otherCount = 0;
    for (size_t i = 0; i < g_DockWindowCount; ++i) {
        if (g_DockWindows[i].nodeId == nodeId) {
            if (std::string_view(g_DockWindows[i].name) == windowName) matchCount++;
            else otherCount++;
        }
    }
    return matchCount > 0 && otherCount == 0;
}

size_t GetDockNodeWindowCount(uint32_t nodeId) noexcept {
    if (nodeId == 0) return 0;
    size_t count = 0;
    for (size_t i = 0; i < g_DockWindowCount; ++i) {
        if (g_DockWindows[i].nodeId == nodeId) count++;
    }
    return count;
}

ForgeDockDropZone HitTestDockCompass(uint32_t nodeId, ForgeVec2 pos, ForgeContext* ctx) noexcept {
    auto* n = FindDockNode(nodeId);
    if (!n) return ForgeDockDropZone::None;
    ForgeContext* c = ctx ? ctx : GetCurrentContext();
    const ForgeTheme* theme = c ? &c->GetTheme() : nullptr;
    DockCompassBtn btns[5];
    GetDockCompassBtns(n->bounds, btns, theme);
    for (int i = 0; i < 5; ++i) {
        if (btns[i].rect.Contains(pos)) return btns[i].zone;
    }
    return ForgeDockDropZone::None;
}

ForgeDockDropZone HitTestDockDropZone(uint32_t nodeId, ForgeVec2 pos, ForgeContext* ctx) noexcept {
    auto* n = FindDockNode(nodeId);
    if (!n) return ForgeDockDropZone::None;
    ForgeContext* c = ctx ? ctx : GetCurrentContext();
    const ForgeTheme* theme = c ? &c->GetTheme() : nullptr;
    const size_t winCount = GetDockNodeWindowCount(nodeId);
    float headerH = theme
        ? ((winCount >= 2) ? theme->dockTabBarHeight : theme->windowHeaderHeight)
        : ((winCount >= 2) ? 26.0f : 38.0f);
    if (winCount == 1) {
        const char* singleName[1]{};
        if (GetDockNodeWindows(nodeId, singleName, 1) == 1 &&
            HasWindowFlag(GetDockWindowFlags(singleName[0]), ForgeWindowFlags::NoTitleBar)) {
            headerH = 0.0f;
        }
    }
    return HitTestRectDropZone(n->bounds, pos, headerH, theme);
}

void SetDockWindowFlags(std::string_view windowName, ForgeWindowFlags flags) noexcept {
    if (windowName.empty()) return;
    for (auto& e : g_WindowFlags) {
        if (e.valid && std::string_view(e.name) == windowName) {
            e.flags = flags;
            return;
        }
    }
    for (auto& e : g_WindowFlags) {
        if (!e.valid) {
            CopyStringView(e.name, sizeof(e.name), windowName);
            e.flags = flags;
            e.valid = true;
            return;
        }
    }
}

ForgeWindowFlags GetDockWindowFlags(std::string_view windowName) noexcept {
    for (const auto& e : g_WindowFlags) {
        if (e.valid && std::string_view(e.name) == windowName) return e.flags;
    }
    return ForgeWindowFlags::None;
}

void RegisterFloatingWindow(std::string_view windowName, const ForgeRect& bounds, ForgeContext* ctx) noexcept {
    if (windowName.empty()) return;
    ForgeContext* c = ctx ? ctx : GetCurrentContext();
    const uint64_t frame = c ? c->FrameIndex() : 0;
    for (auto& e : g_FloatingWindows) {
        if (e.valid && std::string_view(e.name) == windowName) {
            e.bounds = bounds;
            e.frameIndex = frame;
            return;
        }
    }
    FloatingWindowEntry* slot = nullptr;
    for (auto& e : g_FloatingWindows) {
        if (!e.valid) { slot = &e; break; }
    }
    if (!slot) {
        slot = &g_FloatingWindows[0];
        for (auto& e : g_FloatingWindows) {
            if (e.frameIndex < slot->frameIndex) slot = &e;
        }
    }
    CopyStringView(slot->name, sizeof(slot->name), windowName);
    slot->bounds = bounds;
    slot->frameIndex = frame;
    slot->valid = true;
}

bool FindFloatingWindowDropTarget(std::string_view draggedName, ForgeVec2 pos,
                                  std::string_view* outTargetName, ForgeDockDropZone* outZone,
                                  ForgeRect* outTargetBounds, ForgeContext* ctx) noexcept {
    if (outTargetName) *outTargetName = {};
    if (outZone) *outZone = ForgeDockDropZone::None;
    ForgeContext* c = ctx ? ctx : GetCurrentContext();
    const uint64_t frame = c ? c->FrameIndex() : 0;
    const ForgeTheme* theme = c ? &c->GetTheme() : nullptr;
    const float headerH = theme ? theme->windowHeaderHeight : 38.0f;

    for (size_t i = MAX_DOCK_WINDOWS; i > 0; --i) {
        const auto& e = g_FloatingWindows[i - 1];
        if (!e.valid) continue;
        if (frame > 0 && e.frameIndex > 0 && frame > e.frameIndex + 1) continue;
        if (std::string_view(e.name) == draggedName) continue;
        if (GetWindowDockNode(e.name, c) != 0) continue;
        if (!e.bounds.Contains(pos)) continue;

        const float winHdrH = HasWindowFlag(GetDockWindowFlags(e.name), ForgeWindowFlags::NoTitleBar) ? 0.0f : headerH;
        const ForgeDockDropZone zone = HitTestRectDropZone(e.bounds, pos, winHdrH, theme);
        if (outTargetName) *outTargetName = e.name;
        if (outZone) *outZone = zone;
        if (outTargetBounds) *outTargetBounds = e.bounds;
        return true;
    }
    return false;
}

void QueueDockCompassOverlayForRect(uint32_t rootDockSpaceId, const ForgeRect& bounds,
                                    ForgeDockDropZone activeZone, bool isTabHeader) noexcept {
    for (auto& slot : g_PendingDockCompasses) {
        if (slot.pending && slot.rootDockSpaceId == rootDockSpaceId) {
            slot.nodeId = 0;
            slot.customBounds = bounds;
            slot.zone = activeZone;
            slot.hasCustomBounds = true;
            slot.isTabHeader = isTabHeader;
            return;
        }
    }
    for (auto& slot : g_PendingDockCompasses) {
        if (!slot.pending) {
            slot.rootDockSpaceId = rootDockSpaceId;
            slot.nodeId = 0;
            slot.customBounds = bounds;
            slot.zone = activeZone;
            slot.hasCustomBounds = true;
            slot.isTabHeader = isTabHeader;
            slot.pending = true;
            return;
        }
    }
}

void QueueDockCompassOverlay(uint32_t nodeId, ForgeDockDropZone activeZone) noexcept {
    if (nodeId == 0) return;
    const uint32_t rootId = FindDockRootId(nodeId);
    for (auto& slot : g_PendingDockCompasses) {
        if (slot.pending && slot.rootDockSpaceId == rootId) {
            slot.nodeId = nodeId;
            slot.zone = activeZone;
            slot.hasCustomBounds = false;
            slot.isTabHeader = false;
            return;
        }
    }
    for (auto& slot : g_PendingDockCompasses) {
        if (!slot.pending) {
            slot.rootDockSpaceId = rootId;
            slot.nodeId = nodeId;
            slot.zone = activeZone;
            slot.hasCustomBounds = false;
            slot.isTabHeader = false;
            slot.pending = true;
            return;
        }
    }
}

void FlushDockCompassOverlay(ForgeContext* ctx) noexcept {
    ForgeContext* c = ctx ? ctx : GetCurrentContext();
    const uint32_t ctxRoot = (c && c->GetActiveDockSpaceId() != 0) ? c->GetActiveDockSpaceId() : g_ActiveDockSpaceId;
    for (auto& slot : g_PendingDockCompasses) {
        if (!slot.pending) continue;
        if (ctxRoot != 0 && slot.rootDockSpaceId != ctxRoot) continue;
        const uint32_t nodeId = slot.nodeId;
        const ForgeRect customBounds = slot.customBounds;
        const bool hasCustom = slot.hasCustomBounds;
        const bool isTabHeader = slot.isTabHeader;
        const ForgeDockDropZone zone = slot.zone;
        slot = {};
        if (c) c->BeginOverlayDraw();
        if (hasCustom) {
            DrawDockCompassForRect(customBounds, zone, c, isTabHeader);
        } else {
            DrawDockCompass(nodeId, zone, c);
        }
        if (c) c->EndOverlayDraw();
        if (ctxRoot != 0) return;
    }
}

uint32_t DockFindLeafAt(uint32_t rootId, ForgeVec2 pos, ForgeDockDropZone* outZone) noexcept {
    if (outZone) *outZone = ForgeDockDropZone::None;
    ForgeContext* c = GetCurrentContext();
    const float edgeRatio = c ? c->GetTheme().dockEdgeDropRatio : 0.25f;
    const uint32_t effectiveRoot = (rootId != 0) ? rootId : g_ActiveDockSpaceId;
    if (effectiveRoot != 0) {
        return FindLeafRecursive(FindDockNode(effectiveRoot), pos, outZone, edgeRatio);
    }
    for (auto& node : g_DockNodes) {
        if (!node.active || node.splitDir != ForgeSplitDir::None) continue;
        if (node.bounds.Contains(pos)) {
            return FindLeafRecursive(&node, pos, outZone, edgeRatio);
        }
    }
    return 0;
}

void DrawDockDropPreviewRect(const ForgeRect& bounds, ForgeDockDropZone zone, ForgeContext* ctx,
                             bool isTabHeader) noexcept {
    ForgeContext* c = ctx ? ctx : GetCurrentContext();
    if (!c || zone == ForgeDockDropZone::None) return;
    ForgeRect r = bounds;
    if (zone == ForgeDockDropZone::Left) r.w *= 0.5f;
    else if (zone == ForgeDockDropZone::Right) { r.x += r.w * 0.5f; r.w *= 0.5f; }
    else if (zone == ForgeDockDropZone::Top) r.h *= 0.5f;
    else if (zone == ForgeDockDropZone::Bottom) { r.y += r.h * 0.5f; r.h *= 0.5f; }

    ForgeDrawList& dl = c->GetDrawList();
    const ForgeTheme& theme = c->GetTheme();
    const ForgeColor& acc = theme.accent;
    dl.AddRoundedRectWithBorder(r.Position(), r.Position() + r.Size(), 6.0f,
                                ScaleAlpha(acc, 0.20f).ToRGBA8(), 1.5f, ScaleAlpha(acc, 0.75f).ToRGBA8());
    if (zone == ForgeDockDropZone::Center && isTabHeader) {
        const float stripH = std::min(bounds.h, theme.dockTabBarHeight);
        dl.AddRoundedRectEx(bounds.Position(), ForgeVec2(bounds.x + bounds.w, bounds.y + stripH), 6.0f,
                            FORGE_CORNER_TOP, ScaleAlpha(acc, 0.42f).ToRGBA8());
    }
}

void DrawDockDropPreview(uint32_t nodeId, ForgeDockDropZone zone, ForgeContext* ctx) noexcept {
    auto* n = FindDockNode(nodeId);
    if (!n) return;
    DrawDockDropPreviewRect(n->bounds, zone, ctx, false);
}

uint32_t DockWindowAt(std::string_view windowName, uint32_t targetNodeId, ForgeDockDropZone zone,
                      float splitRatio, ForgeContext* ctx) noexcept {
    if (targetNodeId == 0 || zone == ForgeDockDropZone::None) return 0;

    // Ignore self-split on a leaf that contains only windowName.
    if (DockLeafHasOnlyWindow(targetNodeId, windowName)) {
        return targetNodeId;
    }

    // Detach and collapse before splitting so repeated re-docks do not leave empty ancestors.
    const uint32_t targetRootId = FindDockRootId(targetNodeId);
    const uint32_t prevNodeId = GetWindowDockNode(windowName, ctx);
    if (prevNodeId != 0) {
        if (prevNodeId == targetNodeId && zone == ForgeDockDropZone::Center) {
            return targetNodeId;
        }
        const uint32_t prevRootId = FindDockRootId(prevNodeId);
        ForgeVec2 targetCenter{};
        bool haveCenter = false;
        if (const auto* tn = FindDockNode(targetNodeId)) {
            targetCenter = ForgeVec2(tn->bounds.x + tn->bounds.w * 0.5f, tn->bounds.y + tn->bounds.h * 0.5f);
            haveCenter = true;
        }
        UndockWindow(windowName, ctx);
        if (prevRootId != 0) CollapseEmptyDockNodes(prevRootId, ctx);
        if (!FindDockNode(targetNodeId)) {
            if (haveCenter && targetRootId != 0) {
                targetNodeId = DockFindLeafAt(targetRootId, targetCenter, nullptr);
            }
            if (targetNodeId == 0) {
                targetNodeId = (targetRootId != 0) ? targetRootId : g_ActiveDockSpaceId;
            }
            if (targetNodeId == 0 || !FindDockNode(targetNodeId)) {
                return 0;
            }
        }
    }

    const uint32_t finalRootId = FindDockRootId(targetNodeId);
    if (zone == ForgeDockDropZone::Center) {
        DockBuilderDockWindow(windowName, targetNodeId, ctx);
        if (finalRootId != 0) {
            if (auto* root = FindDockNode(finalRootId)) RecomputeDockBounds(root, root->bounds);
        }
        return targetNodeId;
    }
    ForgeSplitDir dir = ForgeSplitDir::Left;
    if (zone == ForgeDockDropZone::Right) dir = ForgeSplitDir::Right;
    else if (zone == ForgeDockDropZone::Top) dir = ForgeSplitDir::Up;
    else if (zone == ForgeDockDropZone::Bottom) dir = ForgeSplitDir::Down;

    uint32_t outDir = 0, outOpp = 0;
    const uint32_t dockedId = DockBuilderSplitNode(targetNodeId, dir, splitRatio, &outDir, &outOpp, ctx);
    if (dockedId != 0) {
        // Keep existing windows in the opposite child after splitting targetNodeId.
        const uint32_t targetChild = (dir == ForgeSplitDir::Right || dir == ForgeSplitDir::Down) ? outOpp : outDir;
        const uint32_t otherChild  = (targetChild == outDir) ? outOpp : outDir;
        for (size_t i = 0; i < g_DockWindowCount; ++i) {
            if (g_DockWindows[i].nodeId == targetNodeId) {
                g_DockWindows[i].nodeId = otherChild;
            }
        }
        DockBuilderDockWindow(windowName, targetChild, ctx);
        if (finalRootId != 0) {
            if (auto* root = FindDockNode(finalRootId)) RecomputeDockBounds(root, root->bounds);
        }
        return targetChild;
    }
    return 0;
}

uint32_t DockFloatingWindowOnto(std::string_view windowName, std::string_view targetFloatingName,
                                ForgeDockDropZone zone, float splitRatio,
                                ForgeContext* ctx) noexcept {
    if (windowName.empty() || targetFloatingName.empty() || windowName == targetFloatingName) return 0;
    if (zone == ForgeDockDropZone::None) return 0;

    ForgeContext* c = ctx ? ctx : GetCurrentContext();
    uint32_t targetNode = GetWindowDockNode(targetFloatingName, c);
    if (targetNode == 0) {
        const uint32_t rootId = (c && c->GetActiveDockSpaceId() != 0) ? c->GetActiveDockSpaceId() : g_ActiveDockSpaceId;
        ForgeRect targetBounds(0.0f, 0.0f, 400.0f, 300.0f);
        for (const auto& e : g_FloatingWindows) {
            if (e.valid && std::string_view(e.name) == targetFloatingName) {
                targetBounds = e.bounds;
                break;
            }
        }
        if (rootId != 0 && FindDockNode(rootId)) {
            const ForgeVec2 targetCenter(targetBounds.x + targetBounds.w * 0.5f, targetBounds.y + targetBounds.h * 0.5f);
            targetNode = DockFindLeafAt(rootId, targetCenter, nullptr);
            if (targetNode == 0) targetNode = rootId;
        } else {
            targetNode = AllocUniqueDockNodeId();
            if (auto* n = AllocDockNode(targetNode)) {
                n->bounds = targetBounds;
            }
        }
        DockBuilderDockWindow(targetFloatingName, targetNode, c);
    }
    return DockWindowAt(windowName, targetNode, zone, splitRatio, c);
}

static bool NodeHasAnyWindow(const ForgeDockNodeInfo* node) noexcept {
    if (!node || !node->active) return false;
    if (node->splitDir != ForgeSplitDir::None && node->childA != 0 && node->childB != 0) {
        return NodeHasAnyWindow(FindDockNode(node->childA)) || NodeHasAnyWindow(FindDockNode(node->childB));
    }
    for (size_t i = 0; i < g_DockWindowCount; ++i) {
        if (g_DockWindows[i].nodeId == node->id) return true;
    }
    return false;
}

static void CollapseNodeRecursive(ForgeDockNodeInfo* node) noexcept {
    if (!node || !node->active || node->splitDir == ForgeSplitDir::None) return;
    auto* a = FindDockNode(node->childA);
    auto* b = FindDockNode(node->childB);
    CollapseNodeRecursive(a);
    CollapseNodeRecursive(b);

    const bool hasA = NodeHasAnyWindow(a);
    const bool hasB = NodeHasAnyWindow(b);
    if (hasA && !hasB && a) {
        const ForgeRect savedBounds = node->bounds;
        if (b) b->active = false;
        // Promote childA windows to the parent node before releasing childA.
        for (size_t i = 0; i < g_DockWindowCount; ++i) {
            if (g_DockWindows[i].nodeId == a->id) g_DockWindows[i].nodeId = node->id;
        }
        node->splitDir = a->splitDir;
        node->splitRatio = a->splitRatio;
        node->childA = a->childA;
        node->childB = a->childB;
        a->active = false;
        RecomputeDockBounds(node, savedBounds);
    } else if (!hasA && hasB && b) {
        const ForgeRect savedBounds = node->bounds;
        if (a) a->active = false;
        for (size_t i = 0; i < g_DockWindowCount; ++i) {
            if (g_DockWindows[i].nodeId == b->id) g_DockWindows[i].nodeId = node->id;
        }
        node->splitDir = b->splitDir;
        node->splitRatio = b->splitRatio;
        node->childA = b->childA;
        node->childB = b->childB;
        b->active = false;
        RecomputeDockBounds(node, savedBounds);
    }
}

void CollapseEmptyDockNodes(uint32_t rootId, ForgeContext*) noexcept {
    if (rootId != 0) {
        CollapseNodeRecursive(FindDockNode(rootId));
        return;
    }
    for (auto& node : g_DockNodes) {
        if (node.active && node.splitDir != ForgeSplitDir::None) {
            CollapseNodeRecursive(&node);
        }
    }
}

void DrawDockCompassForRect(const ForgeRect& bounds, ForgeDockDropZone activeZone,
                            ForgeContext* ctx, bool isTabHeader) noexcept {
    ForgeContext* c = ctx ? ctx : GetCurrentContext();
    if (!c) return;

    DrawDockDropPreviewRect(bounds, activeZone, c, isTabHeader);

    ForgeDrawList& dl = c->GetDrawList();
    const ForgeTheme& theme = c->GetTheme();
    DockCompassBtn btns[5];
    GetDockCompassBtns(bounds, btns, &theme);
    for (int i = 0; i < 5; ++i) {
        const auto& b = btns[i];
        const ForgeVec2 pMin = b.rect.Position();
        const ForgeVec2 pMax = pMin + b.rect.Size();
        const bool hot = (b.zone == activeZone);
        const ForgeColor bgSrc = hot ? theme.accent : theme.background;
        const ForgeColor bgCol(bgSrc.r, bgSrc.g, bgSrc.b, hot ? 0.96f : 0.98f);
        const uint32_t bd = ScaleAlpha(hot ? theme.accentHover : theme.border, 0.98f).ToRGBA8();
        dl.AddRoundedRectWithBorder(pMin, pMax, 4.0f, bgCol.ToRGBA8(), 1.0f, bd);

        // Miniature docked-panel directional icon inside each compass button.
        const float inset = std::max(4.0f, b.rect.w * 0.22f);
        const ForgeVec2 gMin(pMin.x + inset, pMin.y + inset);
        const ForgeVec2 gMax(pMax.x - inset, pMax.y - inset);
        const ForgeVec2 gSize = gMax - gMin;
        const ForgeColor glyphBase = hot ? ContrastInk(theme.accent) : theme.textMuted;
        const uint32_t frameCol = ScaleAlpha(glyphBase, hot ? 0.55f : 0.45f).ToRGBA8();
        const uint32_t fillCol = ScaleAlpha(glyphBase, hot ? 0.95f : 0.85f).ToRGBA8();
        dl.AddRoundedRectWithBorder(gMin, gMax, 2.0f, 0u, 1.0f, frameCol);
        if (b.zone == ForgeDockDropZone::Center) {
            const float stripH = std::max(2.5f, gSize.y * 0.30f);
            dl.AddRect(gMin, ForgeVec2(gMax.x, gMin.y + stripH), fillCol);
        } else if (b.zone == ForgeDockDropZone::Left) {
            dl.AddRect(gMin, ForgeVec2(gMin.x + gSize.x * 0.48f, gMax.y), fillCol);
        } else if (b.zone == ForgeDockDropZone::Right) {
            dl.AddRect(ForgeVec2(gMax.x - gSize.x * 0.48f, gMin.y), gMax, fillCol);
        } else if (b.zone == ForgeDockDropZone::Top) {
            dl.AddRect(gMin, ForgeVec2(gMax.x, gMin.y + gSize.y * 0.48f), fillCol);
        } else if (b.zone == ForgeDockDropZone::Bottom) {
            dl.AddRect(ForgeVec2(gMin.x, gMax.y - gSize.y * 0.48f), gMax, fillCol);
        }
    }
}

void DrawDockCompass(uint32_t nodeId, ForgeDockDropZone activeZone, ForgeContext* ctx) noexcept {
    auto* n = FindDockNode(nodeId);
    if (!n) return;
    DrawDockCompassForRect(n->bounds, activeZone, ctx, false);
}

bool ReorderDockNodeTab(uint32_t nodeId, size_t fromIdx, size_t toIdx) noexcept {
    if (nodeId == 0 || fromIdx == toIdx) return false;
    size_t indices[MAX_DOCK_WINDOWS];
    size_t count = 0;
    for (size_t i = 0; i < g_DockWindowCount; ++i) {
        if (g_DockWindows[i].nodeId == nodeId) {
            indices[count++] = i;
        }
    }
    if (fromIdx >= count || toIdx >= count) return false;
    const DockWindowEntry moved = g_DockWindows[indices[fromIdx]];
    if (fromIdx < toIdx) {
        for (size_t k = fromIdx; k < toIdx; ++k) {
            g_DockWindows[indices[k]] = g_DockWindows[indices[k + 1]];
        }
    } else {
        for (size_t k = fromIdx; k > toIdx; --k) {
            g_DockWindows[indices[k]] = g_DockWindows[indices[k - 1]];
        }
    }
    g_DockWindows[indices[toIdx]] = moved;
    return true;
}

bool DrawDockNodeTabBar(uint32_t nodeId, int32_t* activeTabIdx, std::string_view* outUndockedName,
                        ForgeContext* ctx, std::string_view* outClosedName) {
    ForgeContext* c = ctx ? ctx : GetCurrentContext();
    if (!c || nodeId == 0) return false;
    auto* n = FindDockNode(nodeId);
    if (!n) return false;

    size_t indices[MAX_DOCK_WINDOWS];
    size_t count = 0;
    for (size_t i = 0; i < g_DockWindowCount; ++i) {
        if (g_DockWindows[i].nodeId == nodeId) {
            indices[count++] = i;
        }
    }
    if (count == 0) return false;

    int32_t activeIdx = activeTabIdx ? std::clamp(*activeTabIdx, 0, static_cast<int32_t>(count) - 1) : 0;
    ForgeDrawList& dl = c->GetDrawList();
    ForgeFont_MSDF& font = c->GetActiveFont();
    ForgeInputState& input = c->GetInput();
    const ForgeTheme& theme = c->GetTheme();

    const float barH = theme.dockTabBarHeight;
    const float dragThresh = theme.dockDragThreshold;
    const float minTabW = std::max(40.0f, theme.dockTabMinWidth);
    const float maxTabW = std::max(minTabW, theme.dockTabMaxWidth);
    const float availBarW = std::max(0.0f, n->bounds.w - 8.0f);
    const float tabW = std::clamp(availBarW / static_cast<float>(count), minTabW, maxTabW);
    const float totalTabsW = tabW * static_cast<float>(count);
    const bool hasOverflow = totalTabsW > availBarW + 0.5f;
    const float scrollBtnW = 18.0f;
    const float tabAreaX = n->bounds.x + 4.0f;
    const float scrollAreaW = hasOverflow ? std::max(minTabW, availBarW - scrollBtnW * 2.0f - 4.0f) : availBarW;
    const float maxScroll = hasOverflow ? std::max(0.0f, totalTabsW - scrollAreaW) : 0.0f;
    float* scrollSlot = GetOrAllocDockTabScroll(nodeId);
    float scrollX = scrollSlot ? std::clamp(*scrollSlot, 0.0f, maxScroll) : 0.0f;
    const ForgeRect tabAreaRect(tabAreaX, n->bounds.y, scrollAreaW, barH);
    const float ty = n->bounds.y + 2.0f;
    bool undocked = false;
    const bool barAllowClose = (outClosedName != nullptr);

    static ForgeID s_TabDragId = FORGE_INVALID_ID;
    static ForgeVec2 s_TabDragOrigin{};

    dl.AddRect(ForgeVec2(n->bounds.x, n->bounds.y), ForgeVec2(n->bounds.x + n->bounds.w, n->bounds.y + barH),
               ScaleAlpha(theme.panelHeader, 0.90f).ToRGBA8());

    const uint32_t nodeRootId = FindDockRootId(nodeId);
    const bool tabBarInputAllowed = c->IsInputAllowedForCurrentWindow();

    if (hasOverflow) {
        if (tabBarInputAllowed && ForgeRect(n->bounds.x, n->bounds.y, n->bounds.w, barH).Contains(input.mousePos)) {
            const float wheel = (std::fabs(input.scrollDelta.x) > 0.0f) ? input.scrollDelta.x : input.scrollDelta.y;
            if (std::fabs(wheel) > 0.0f) {
                scrollX = std::clamp(scrollX - wheel * theme.scrollWheelStep, 0.0f, maxScroll);
                if (std::fabs(input.scrollDelta.x) > 0.0f) input.scrollDelta.x = 0.0f;
                else input.scrollDelta.y = 0.0f;
            }
        }
        const float btnY = n->bounds.y + 2.0f;
        const float btnH = std::max(10.0f, barH - 4.0f);
        const ForgeRect prevBtn(n->bounds.x + n->bounds.w - scrollBtnW * 2.0f - 6.0f, btnY, scrollBtnW, btnH);
        const ForgeRect nextBtn(n->bounds.x + n->bounds.w - scrollBtnW - 4.0f, btnY, scrollBtnW, btnH);
        const bool canPrev = scrollX > 0.5f;
        const bool canNext = scrollX < maxScroll - 0.5f;
        const bool prevHover = tabBarInputAllowed && canPrev && prevBtn.Contains(input.mousePos);
        const bool nextHover = tabBarInputAllowed && canNext && nextBtn.Contains(input.mousePos);
        if (prevHover && input.mousePressed[0]) {
            scrollX = std::max(0.0f, scrollX - tabW);
            input.mousePressed[0] = false;
        } else if (nextHover && input.mousePressed[0]) {
            scrollX = std::min(maxScroll, scrollX + tabW);
            input.mousePressed[0] = false;
        }
        auto drawScrollArrow = [&](const ForgeRect& r, bool isRight, bool enabled, bool hov) {
            const uint32_t bgCol = hov ? theme.widgetHover.ToRGBA8() : theme.widgetBase.ToRGBA8();
            const uint32_t fgCol = ScaleAlpha(enabled ? theme.textPrimary : theme.textMuted, enabled ? 1.0f : 0.45f).ToRGBA8();
            dl.AddRoundedRectWithBorder(r.Position(), r.Position() + r.Size(), 3.0f, bgCol, 1.0f, theme.border.ToRGBA8());
            const ForgeVec2 cc(r.x + r.w * 0.5f, r.y + r.h * 0.5f);
            const float dx = isRight ? 2.5f : -2.5f;
            dl.AddLine(cc + ForgeVec2(-dx, -3.5f), cc + ForgeVec2(dx, 0.0f), 1.25f, fgCol);
            dl.AddLine(cc + ForgeVec2(dx, 0.0f), cc + ForgeVec2(-dx, 3.5f), 1.25f, fgCol);
        };
        drawScrollArrow(prevBtn, false, canPrev, prevHover);
        drawScrollArrow(nextBtn, true, canNext, nextHover);
    }
    if (scrollSlot) *scrollSlot = scrollX;

    const ForgeColor inactiveBg = (theme.dockTabInactiveBg.a >= 0.0f) ? theme.dockTabInactiveBg : theme.widgetBase;
    const ForgeColor activeBg = (theme.dockTabActiveBg.a >= 0.0f) ? theme.dockTabActiveBg : theme.widgetActive;
    const ForgeColor hoverBg = (theme.dockTabHoverBg.a >= 0.0f) ? theme.dockTabHoverBg : theme.widgetHover;

    float tx = tabAreaX - scrollX;
    dl.PushClipRect(ForgeVec4(tabAreaX, n->bounds.y, tabAreaX + scrollAreaW, n->bounds.y + barH));
    for (size_t ti = 0; ti < count; ++ti) {
        const auto& win = g_DockWindows[indices[ti]];
        const bool tabAllowClose = barAllowClose && !HasWindowFlag(GetDockWindowFlags(win.name), ForgeWindowFlags::NoClose);
        const ForgeRect tabRect(tx, ty, tabW - 2.0f, barH - 4.0f);
        const bool tabVisible = (tabRect.x + tabRect.w > tabAreaX) && (tabRect.x < tabAreaX + scrollAreaW);
        const ForgeRect closeRect(tabRect.x + tabRect.w - 18.0f, tabRect.y + 3.0f, 15.0f, tabRect.h - 6.0f);
        const ForgeID tabId = HashCombine(static_cast<uint64_t>(nodeId), HashString(win.name, 0x544142ULL));
        const bool isActive = (static_cast<int32_t>(ti) == activeIdx);
        const bool inArea = tabBarInputAllowed && tabVisible && tabAreaRect.Contains(input.mousePos);
        const bool hovered = inArea && tabRect.Contains(input.mousePos);
        const bool closeHovered = inArea && tabAllowClose && closeRect.Contains(input.mousePos);

        if (closeHovered && input.mousePressed[0]) {
            static char s_ClosedWinName[FORGE_MAX_WINDOW_NAME_LEN] = {};
            CopyStringView(s_ClosedWinName, sizeof(s_ClosedWinName), win.name);
            if (outClosedName) *outClosedName = s_ClosedWinName;
            UndockWindow(s_ClosedWinName, c);
            if (nodeRootId != 0) CollapseEmptyDockNodes(nodeRootId, c);
            s_TabDragId = FORGE_INVALID_ID;
            undocked = true;
            break;
        }
        if (hovered && input.mousePressed[0]) {
            activeIdx = static_cast<int32_t>(ti);
            s_TabDragId = tabId;
            s_TabDragOrigin = input.mousePos;
        }
        const bool draggingThis = (s_TabDragId == tabId);
        if (draggingThis) {
            if (input.mouseDown[0]) {
                const float dx = input.mousePos.x - s_TabDragOrigin.x;
                const float dy = input.mousePos.y - s_TabDragOrigin.y;
                const bool outsideVert = (input.mousePos.y < n->bounds.y - dragThresh) ||
                                         (input.mousePos.y > n->bounds.y + barH + dragThresh);
                const bool outsideHorz = (input.mousePos.x < n->bounds.x - dragThresh) ||
                                         (input.mousePos.x > n->bounds.x + n->bounds.w + dragThresh);
                const bool tearOffSingle = (count == 1) && ((dx * dx + dy * dy) > dragThresh * dragThresh);
                if (outsideVert || outsideHorz || tearOffSingle) {
                    static char s_UndockedWinName[FORGE_MAX_WINDOW_NAME_LEN] = {};
                    CopyStringView(s_UndockedWinName, sizeof(s_UndockedWinName), win.name);
                    if (outUndockedName) *outUndockedName = s_UndockedWinName;
                    UndockWindow(s_UndockedWinName, c);
                    if (nodeRootId != 0) CollapseEmptyDockNodes(nodeRootId, c);
                    s_TabDragId = FORGE_INVALID_ID;
                    undocked = true;
                    break;
                }
                if (count >= 2 && std::fabs(dx) > 1.0f) {
                    const float rel = std::max(0.0f, input.mousePos.x - tabAreaX + scrollX);
                    const size_t targetIdx = std::min(count - 1, static_cast<size_t>(rel / tabW));
                    if (targetIdx != ti && ReorderDockNodeTab(nodeId, ti, targetIdx)) {
                        activeIdx = static_cast<int32_t>(targetIdx);
                        s_TabDragOrigin.x = input.mousePos.x;
                        if (activeTabIdx) *activeTabIdx = activeIdx;
                        break;
                    }
                }
            } else {
                s_TabDragId = FORGE_INVALID_ID;
            }
        }

        if (tabVisible) {
            const uint32_t bg = isActive ? activeBg.ToRGBA8()
                              : hovered  ? hoverBg.ToRGBA8()
                                         : inactiveBg.ToRGBA8();
            const uint32_t bd = draggingThis ? theme.accentHover.ToRGBA8()
                              : isActive     ? theme.accent.ToRGBA8()
                                             : theme.border.ToRGBA8();
            dl.AddRoundedRectWithBorder(tabRect.Position(), tabRect.Position() + tabRect.Size(), 4.0f, bg, 1.0f, bd);
            const float textRightPad = tabAllowClose ? 20.0f : 2.0f;
            dl.PushClipRect(ForgeVec4(tabRect.x + 2.0f, tabRect.y, tabRect.x + tabRect.w - textRightPad, tabRect.y + tabRect.h));
            font.AppendTextToDrawList(&dl, win.name,
                                      ForgeVec2(tabRect.x + 8.0f, CapCenterY(font, tabRect.y, tabRect.h, 11.5f)),
                                      11.5f, isActive ? theme.textPrimary.ToRGBA8() : theme.textMuted.ToRGBA8());
            dl.PopClipRect();
            if (tabAllowClose) {
                const ForgeVec2 cc(closeRect.x + closeRect.w * 0.5f, closeRect.y + closeRect.h * 0.5f);
                const float xr = 3.2f;
                const uint32_t xCol = closeHovered ? theme.textPrimary.ToRGBA8() : theme.textMuted.ToRGBA8();
                if (closeHovered) {
                    dl.AddRoundedRect(closeRect.Position(), closeRect.Position() + closeRect.Size(), 3.0f,
                                      ScaleAlpha(theme.error, 0.35f).ToRGBA8());
                }
                dl.AddLine(cc + ForgeVec2(-xr, -xr), cc + ForgeVec2(xr, xr), 1.2f, xCol);
                dl.AddLine(cc + ForgeVec2(xr, -xr), cc + ForgeVec2(-xr, xr), 1.2f, xCol);
            }
        }
        tx += tabW;
    }
    dl.PopClipRect();

    if (activeTabIdx && !undocked) {
        *activeTabIdx = activeIdx;
    }
    return undocked;
}

bool UndockWindow(std::string_view windowName, ForgeContext* ctx) noexcept {
    for (size_t i = 0; i < g_DockWindowCount; ++i) {
        if (std::string_view(g_DockWindows[i].name) == windowName) {
            for (size_t j = i + 1; j < g_DockWindowCount; ++j) {
                g_DockWindows[j - 1] = g_DockWindows[j];
            }
            g_DockWindowCount--;
            CollapseEmptyDockNodes(0, ctx);
            return true;
        }
    }
    return false;
}

uint32_t GetWindowDockNode(std::string_view windowName, ForgeContext*) noexcept {
    for (size_t i = 0; i < g_DockWindowCount; ++i) {
        if (std::string_view(g_DockWindows[i].name) == windowName) {
            return g_DockWindows[i].nodeId;
        }
    }
    return 0;
}

void ClearDockLayout(ForgeContext*) noexcept {
    for (auto& node : g_DockNodes) node = {};
    for (auto& s : g_DockTabScrolls) s = {};
    g_DockWindowCount = 0;
    g_ActiveDockSpaceId = 0;
    g_NextDockNodeId = 100u;
    for (auto& slot : g_PendingDockCompasses) slot = {};
}

struct SavedWindowRectEntry {
    char name[FORGE_MAX_WINDOW_NAME_LEN] = {};
    ForgeRect rect{};
};
SavedWindowRectEntry g_SavedWinRects[MAX_DOCK_WINDOWS];
size_t g_SavedWinRectCount = 0;

void RegisterWindowRect(std::string_view windowName, const ForgeRect& rect, ForgeContext*) noexcept {
    for (size_t i = 0; i < g_SavedWinRectCount; ++i) {
        if (std::string_view(g_SavedWinRects[i].name) == windowName) {
            g_SavedWinRects[i].rect = rect;
            return;
        }
    }
    if (g_SavedWinRectCount < MAX_DOCK_WINDOWS) {
        CopyStringView(g_SavedWinRects[g_SavedWinRectCount].name, sizeof(g_SavedWinRects[0].name), windowName);
        g_SavedWinRects[g_SavedWinRectCount].rect = rect;
        g_SavedWinRectCount++;
    }
}

bool GetSavedWindowRect(std::string_view windowName, ForgeRect* outRect, ForgeContext*) noexcept {
    if (!outRect) return false;
    for (size_t i = 0; i < g_SavedWinRectCount; ++i) {
        if (std::string_view(g_SavedWinRects[i].name) == windowName) {
            *outRect = g_SavedWinRects[i].rect;
            return true;
        }
    }
    return false;
}

struct SavedWindowCollapseEntry {
    char name[FORGE_MAX_WINDOW_NAME_LEN] = {};
    bool collapsed = false;
    float expandedH = 0.0f;
};
SavedWindowCollapseEntry g_WinCollapse[MAX_DOCK_WINDOWS];
size_t g_WinCollapseCount = 0;

bool IsWindowCollapsed(std::string_view title, ForgeContext*) noexcept {
    for (size_t i = 0; i < g_WinCollapseCount; ++i) {
        if (std::string_view(g_WinCollapse[i].name) == title) {
            return g_WinCollapse[i].collapsed;
        }
    }
    return false;
}

float GetWindowExpandedHeight(std::string_view title, ForgeContext*) noexcept {
    for (size_t i = 0; i < g_WinCollapseCount; ++i) {
        if (std::string_view(g_WinCollapse[i].name) == title) {
            return g_WinCollapse[i].expandedH;
        }
    }
    return 0.0f;
}

void SetWindowCollapsed(std::string_view title, bool collapsed, float expandedH, ForgeContext*) noexcept {
    for (size_t i = 0; i < g_WinCollapseCount; ++i) {
        if (std::string_view(g_WinCollapse[i].name) == title) {
            g_WinCollapse[i].collapsed = collapsed;
            if (expandedH > 0.0f) g_WinCollapse[i].expandedH = expandedH;
            return;
        }
    }
    if (g_WinCollapseCount < MAX_DOCK_WINDOWS) {
        auto& e = g_WinCollapse[g_WinCollapseCount++];
        CopyStringView(e.name, sizeof(e.name), title);
        e.collapsed = collapsed;
        e.expandedH = expandedH;
    }
}

void ClearSavedLayout(ForgeContext* ctx) noexcept {
    ClearDockLayout(ctx);
    g_SavedWinRectCount = 0;
    g_TablePersistCount = 0;
    g_WinCollapseCount = 0;
    for (auto& wf : g_WindowFlags) wf = {};
    for (auto& fw : g_FloatingWindows) fw = {};
    ClearSavedViewports();
}

void DrawLayoutDebugOverlay(bool enabled, ForgeContext* ctx) {
    if (!enabled) return;
    ForgeContext* c = ctx ? ctx : GetCurrentContext();
    if (!c) return;

    ForgeDrawList& dl = c->GetDrawList();
    ForgeFont_MSDF& font = c->GetActiveFont();
    const ForgeInputState& input = c->GetInput();
    const ForgeTheme& theme = c->GetTheme();

    const uint32_t boxCol = ForgeColor(theme.accent.r, theme.accent.g, theme.accent.b, 0.45f).ToRGBA8();
    const uint32_t hotFill = ForgeColor(theme.accent.r, theme.accent.g, theme.accent.b, 0.16f).ToRGBA8();
    const uint32_t hotBorder = theme.accentHover.ToRGBA8();

    ForgeRect hoveredRect{};
    ForgeID hoveredId = FORGE_INVALID_ID;
    bool hasHovered = false;

    const size_t debugCount = c->GetDebugRectCount();
    if (debugCount > 0) {
        const auto* rects = c->GetDebugRects();
        for (size_t i = 0; i < debugCount; ++i) {
            const ForgeRect r = rects[i].bounds;
            if (r.w <= 0.0f || r.h <= 0.0f) continue;
            dl.AddBorder(r.Position(), r.Position() + r.Size(), 0.0f, 1.0f, boxCol);
            if (r.Contains(input.mousePos)) {
                hoveredRect = r;
                hoveredId = rects[i].id;
                hasHovered = true;
            }
        }
    } else {
        // Fall back to flexbox storage when no widget bounds were recorded.
        c->ComputeLayout(c->RootWidth(), c->RootHeight());
        const auto& storage = c->GetStorage();
        const auto& layout = storage.Layout();
        const size_t count = storage.Count();
        if (count == 0 || !layout.computedX || !layout.computedY || !layout.computedWidth || !layout.computedHeight) return;
        for (size_t i = 0; i < count; ++i) {
            const float w = layout.computedWidth[i];
            const float h = layout.computedHeight[i];
            if (w <= 0.0f || h <= 0.0f) continue;
            const ForgeRect r(layout.computedX[i], layout.computedY[i], w, h);
            dl.AddBorder(r.Position(), r.Position() + r.Size(), 0.0f, 1.0f, boxCol);
            if (r.Contains(input.mousePos)) {
                hoveredRect = r;
                hoveredId = layout.ids ? layout.ids[i] : FORGE_INVALID_ID;
                hasHovered = true;
            }
        }
    }

    if (hasHovered) {
        dl.AddRoundedRectWithBorder(hoveredRect.Position(), hoveredRect.Position() + hoveredRect.Size(), 0.0f, hotFill, 1.5f, hotBorder);

        char tip[128];
        std::snprintf(tip, sizeof(tip), "ID 0x%llX  |  %.0f,%.0f  %.0fx%.0f",
                      static_cast<unsigned long long>(hoveredId), hoveredRect.x, hoveredRect.y, hoveredRect.w, hoveredRect.h);
        const ForgeVec2 ts = font.MeasureText(tip, 11.0f);
        ForgeVec2 tp = input.mousePos + ForgeVec2(14.0f, 14.0f);
        const float vpW = c->RootWidth();
        const float vpH = c->RootHeight();
        if (vpW > 0.0f && tp.x + ts.x + 14.0f > vpW) tp.x = std::max(4.0f, vpW - ts.x - 14.0f);
        if (vpH > 0.0f && tp.y + ts.y + 10.0f > vpH) tp.y = std::max(4.0f, vpH - ts.y - 10.0f);
        dl.AddRoundedRectWithBorder(tp, tp + ForgeVec2(ts.x + 12.0f, ts.y + 8.0f), 4.0f,
                                    ScaleAlpha(theme.panelBg, 0.96f).ToRGBA8(), 1.0f, theme.border.ToRGBA8());
        font.AppendTextToDrawList(&dl, tip, tp + ForgeVec2(6.0f, 4.0f), 11.0f, theme.textPrimary.ToRGBA8());
    }
}

void RegisterSavedViewport(const ForgeSavedViewportEntry& entry) noexcept {
    if (!entry.valid || entry.id == FORGE_MAIN_VIEWPORT_ID) return;
    for (size_t i = 0; i < g_SavedViewportCount; ++i) {
        if (g_SavedViewports[i].id == entry.id) {
            g_SavedViewports[i] = entry;
            return;
        }
    }
    if (g_SavedViewportCount < FORGE_MAX_VIEWPORTS) {
        g_SavedViewports[g_SavedViewportCount++] = entry;
    }
}

size_t GetSavedViewportCount() noexcept {
    return g_SavedViewportCount;
}

const ForgeSavedViewportEntry* GetSavedViewportAt(size_t index) noexcept {
    return (index < g_SavedViewportCount) ? &g_SavedViewports[index] : nullptr;
}

void RegisterSavedWindowViewport(std::string_view windowName, ForgeViewportID vpId) noexcept {
    for (size_t i = 0; i < g_SavedWinViewportCount; ++i) {
        if (std::string_view(g_SavedWinViewports[i].name) == windowName) {
            g_SavedWinViewports[i].vpId = vpId;
            return;
        }
    }
    if (g_SavedWinViewportCount < MAX_DOCK_WINDOWS) {
        CopyStringView(g_SavedWinViewports[g_SavedWinViewportCount].name, sizeof(g_SavedWinViewports[0].name), windowName);
        g_SavedWinViewports[g_SavedWinViewportCount].vpId = vpId;
        g_SavedWinViewportCount++;
    }
}

bool GetSavedWindowViewport(std::string_view windowName, ForgeViewportID* outVpId) noexcept {
    if (!outVpId) return false;
    for (size_t i = 0; i < g_SavedWinViewportCount; ++i) {
        if (std::string_view(g_SavedWinViewports[i].name) == windowName) {
            *outVpId = g_SavedWinViewports[i].vpId;
            return true;
        }
    }
    return false;
}

void ClearSavedViewports() noexcept {
    for (auto& v : g_SavedViewports) v = {};
    g_SavedViewportCount = 0;
    for (auto& w : g_SavedWinViewports) w = {};
    g_SavedWinViewportCount = 0;
}

size_t GetDockNodeWindows(uint32_t nodeId, const char** outNames, size_t maxNames) noexcept {
    if (nodeId == 0) return 0;
    size_t count = 0;
    for (size_t i = 0; i < g_DockWindowCount; ++i) {
        if (g_DockWindows[i].nodeId == nodeId) {
            if (outNames && count < maxNames) outNames[count] = g_DockWindows[i].name;
            count++;
        }
    }
    return count;
}

static void CollectLeavesImpl(uint32_t nodeId, uint32_t* outLeafIds, size_t maxLeaves, size_t* outCount) noexcept {
    if (nodeId == 0 || !outCount) return;
    const ForgeDockNodeInfo* node = FindDockNode(nodeId);
    if (!node || !node->active) return;
    if (node->splitDir != ForgeSplitDir::None && node->childA != 0 && node->childB != 0) {
        CollectLeavesImpl(node->childA, outLeafIds, maxLeaves, outCount);
        CollectLeavesImpl(node->childB, outLeafIds, maxLeaves, outCount);
        return;
    }
    if (outLeafIds && *outCount < maxLeaves) {
        outLeafIds[*outCount] = node->id;
    }
    (*outCount)++;
}

void GetDockNodeLeaves(uint32_t rootId, uint32_t* outLeafIds, size_t maxLeaves, size_t* outCount) noexcept {
    if (outCount) *outCount = 0;
    CollectLeavesImpl(rootId, outLeafIds, maxLeaves, outCount);
}

size_t SaveLayoutToMemory(char* outBuffer, size_t bufferCapacity, ForgeContext*) noexcept {
    if (!outBuffer || bufferCapacity == 0) return 0;
    size_t offset = 0;
    int hdr = snprintf(outBuffer + offset, bufferCapacity - offset, "[ForgeUI.Layout]\n");
    if (hdr > 0) offset += std::min(static_cast<size_t>(hdr), bufferCapacity - offset - 1);
    for (const auto& n : g_DockNodes) {
        if (!n.active) continue;
        int w = snprintf(outBuffer + offset, bufferCapacity - offset,
                         "Node=%u,%u,%.3f,%u,%u,%.1f,%.1f,%.1f,%.1f\n",
                         n.id, static_cast<unsigned>(n.splitDir), n.splitRatio,
                         n.childA, n.childB, n.bounds.x, n.bounds.y, n.bounds.w, n.bounds.h);
        if (w > 0 && offset + static_cast<size_t>(w) < bufferCapacity) {
            offset += static_cast<size_t>(w);
        }
    }
    for (size_t i = 0; i < g_DockWindowCount; ++i) {
        int w = snprintf(outBuffer + offset, bufferCapacity - offset,
                         "Win=%s,%u\n", g_DockWindows[i].name, g_DockWindows[i].nodeId);
        if (w > 0 && offset + static_cast<size_t>(w) < bufferCapacity) {
            offset += static_cast<size_t>(w);
        }
    }
    for (size_t i = 0; i < g_SavedWinRectCount; ++i) {
        const auto& r = g_SavedWinRects[i].rect;
        int w = snprintf(outBuffer + offset, bufferCapacity - offset,
                         "WinRect=%s,%.1f,%.1f,%.1f,%.1f\n",
                         g_SavedWinRects[i].name, r.x, r.y, r.w, r.h);
        if (w > 0 && offset + static_cast<size_t>(w) < bufferCapacity) {
            offset += static_cast<size_t>(w);
        }
    }
    for (size_t i = 0; i < g_WinCollapseCount; ++i) {
        int w = snprintf(outBuffer + offset, bufferCapacity - offset,
                         "WinCollapsed=%s,%d,%.1f\n",
                         g_WinCollapse[i].name, g_WinCollapse[i].collapsed ? 1 : 0, g_WinCollapse[i].expandedH);
        if (w > 0 && offset + static_cast<size_t>(w) < bufferCapacity) {
            offset += static_cast<size_t>(w);
        }
    }
    for (size_t i = 0; i < g_SavedViewportCount; ++i) {
        const auto& v = g_SavedViewports[i];
        if (!v.valid) continue;
        int w = snprintf(outBuffer + offset, bufferCapacity - offset,
                         "Viewport=%u,%u,%.1f,%.1f,%.1f,%.1f,%.3f,%.3f,%d\n",
                         v.id, v.dockSpaceId, v.screenRect.x, v.screenRect.y,
                         v.screenRect.w, v.screenRect.h, v.dpiScale.x, v.dpiScale.y, v.monitorIndex);
        if (w > 0 && offset + static_cast<size_t>(w) < bufferCapacity) {
            offset += static_cast<size_t>(w);
        }
    }
    for (size_t i = 0; i < g_SavedWinViewportCount; ++i) {
        int w = snprintf(outBuffer + offset, bufferCapacity - offset,
                         "WinViewport=%s,%u\n",
                         g_SavedWinViewports[i].name, g_SavedWinViewports[i].vpId);
        if (w > 0 && offset + static_cast<size_t>(w) < bufferCapacity) {
            offset += static_cast<size_t>(w);
        }
    }
    for (size_t i = 0; i < g_TablePersistCount; ++i) {
        const auto& t = g_TablePersist[i];
        int w = snprintf(outBuffer + offset, bufferCapacity - offset,
                         "Table=%llu,%d", static_cast<unsigned long long>(t.id), t.colCount);
        if (w > 0 && offset + static_cast<size_t>(w) < bufferCapacity) offset += static_cast<size_t>(w);
        for (int32_t c = 0; c < t.colCount; ++c) {
            int cw = snprintf(outBuffer + offset, bufferCapacity - offset, ",%.1f", t.colWidths[c]);
            if (cw > 0 && offset + static_cast<size_t>(cw) < bufferCapacity) offset += static_cast<size_t>(cw);
        }
        if (offset + 1 < bufferCapacity) outBuffer[offset++] = '\n';
    }
    outBuffer[std::min(offset, bufferCapacity - 1)] = '\0';
    return offset;
}

bool LoadLayoutFromMemory(std::string_view data, ForgeContext*) noexcept {
    if (data.empty()) return false;
    size_t pos = 0;
    while (pos < data.size()) {
        size_t nl = data.find('\n', pos);
        std::string_view line = (nl == std::string_view::npos) ? data.substr(pos) : data.substr(pos, nl - pos);
        pos = (nl == std::string_view::npos) ? data.size() : nl + 1;
        // Sized from the macro so a long window name is never clipped before parsing.
        char lineBuf[FORGE_MAX_WINDOW_NAME_LEN + 256];
        CopyStringView(lineBuf, sizeof(lineBuf), line);

        if (std::strncmp(lineBuf, "Node=", 5) == 0) {
            ForgeDockNodeInfo n{};
            unsigned dir = 0;
            if (sscanf(lineBuf + 5, "%u,%u,%f,%u,%u,%f,%f,%f,%f",
                       &n.id, &dir, &n.splitRatio, &n.childA, &n.childB,
                       &n.bounds.x, &n.bounds.y, &n.bounds.w, &n.bounds.h) == 9) {
                n.splitDir = static_cast<ForgeSplitDir>(dir);
                if (auto* dst = AllocDockNode(n.id)) *dst = n, dst->active = true;
            }
        } else if (std::strncmp(lineBuf, "Win=", 4) == 0) {
            char name[FORGE_MAX_WINDOW_NAME_LEN] = {};
            const char* rest = nullptr;
            unsigned nodeId = 0;
            if (SplitLayoutLineName(lineBuf + 4, name, rest) && sscanf(rest, "%u", &nodeId) == 1) {
                DockBuilderDockWindow(name, nodeId);
            }
        } else if (std::strncmp(lineBuf, "WinRect=", 8) == 0) {
            char name[FORGE_MAX_WINDOW_NAME_LEN] = {};
            const char* rest = nullptr;
            ForgeRect r{};
            if (SplitLayoutLineName(lineBuf + 8, name, rest) &&
                sscanf(rest, "%f,%f,%f,%f", &r.x, &r.y, &r.w, &r.h) == 4) {
                RegisterWindowRect(name, r);
            }
        } else if (std::strncmp(lineBuf, "WinCollapsed=", 13) == 0) {
            char name[FORGE_MAX_WINDOW_NAME_LEN] = {};
            const char* rest = nullptr;
            int col = 0;
            float expH = 0.0f;
            if (SplitLayoutLineName(lineBuf + 13, name, rest) && sscanf(rest, "%d,%f", &col, &expH) == 2) {
                SetWindowCollapsed(name, col != 0, expH);
            }
        } else if (std::strncmp(lineBuf, "Viewport=", 9) == 0) {
            ForgeSavedViewportEntry ve{};
            if (sscanf(lineBuf + 9, "%u,%u,%f,%f,%f,%f,%f,%f,%d",
                       &ve.id, &ve.dockSpaceId, &ve.screenRect.x, &ve.screenRect.y,
                       &ve.screenRect.w, &ve.screenRect.h, &ve.dpiScale.x, &ve.dpiScale.y,
                       &ve.monitorIndex) == 9) {
                ve.valid = true;
                RegisterSavedViewport(ve);
            }
        } else if (std::strncmp(lineBuf, "WinViewport=", 12) == 0) {
            char name[FORGE_MAX_WINDOW_NAME_LEN] = {};
            const char* rest = nullptr;
            unsigned vpId = 0;
            if (SplitLayoutLineName(lineBuf + 12, name, rest) && sscanf(rest, "%u", &vpId) == 1) {
                RegisterSavedWindowViewport(name, static_cast<ForgeViewportID>(vpId));
            }
        } else if (std::strncmp(lineBuf, "Table=", 6) == 0) {
            unsigned long long tid = 0;
            int32_t cols = 0;
            int consumed = 0;
            if (sscanf(lineBuf + 6, "%llu,%d%n", &tid, &cols, &consumed) == 2 &&
                cols > 0 && cols <= static_cast<int32_t>(MAX_TABLE_COLS)) {
                if (auto* persist = FindOrAllocTablePersist(static_cast<ForgeID>(tid), cols)) {
                    persist->colCount = cols;
                    const char* p = lineBuf + 6 + consumed;
                    for (int32_t c = 0; c < cols; ++c) {
                        float cw = 0.0f;
                        int step = 0;
                        if (sscanf(p, ",%f%n", &cw, &step) == 1) {
                            persist->colWidths[c] = cw;
                            p += step;
                        } else {
                            break;
                        }
                    }
                }
            }
        }
    }
    return true;
}

bool SaveIniSettingsToDisk(const char* filename, ForgeContext* ctx) noexcept {
    if (!filename) return false;
    char buf[4096];
    const size_t n = SaveLayoutToMemory(buf, sizeof(buf), ctx);
    FILE* f = std::fopen(filename, "wb");
    if (!f) return false;
    const size_t written = std::fwrite(buf, 1, n, f);
    std::fclose(f);
    return written == n;
}

bool LoadIniSettingsFromDisk(const char* filename, ForgeContext* ctx) noexcept {
    if (!filename) return false;
    FILE* f = std::fopen(filename, "rb");
    if (!f) return false;
    char buf[4096];
    const size_t n = std::fread(buf, 1, sizeof(buf) - 1, f);
    std::fclose(f);
    buf[n] = '\0';
    return LoadLayoutFromMemory(std::string_view(buf, n), ctx);
}

// -----------------------------------------------------------------------------
// Multi-Viewport Docking Coordinator
// -----------------------------------------------------------------------------
void ForgeViewportCoordinator::Initialize(ForgeViewportManager* mgr, ForgeContext* mainCtx,
                                          uint32_t mainDockSpaceId,
                                          const ForgeViewportHostCallbacks& callbacks) noexcept {
    m_mgr = mgr;
    m_mainCtx = mainCtx;
    m_mainDockSpaceId = (mainDockSpaceId != 0) ? mainDockSpaceId : 1u;
    m_cb = callbacks;
    m_drag = {};
    m_lastTrackedWinId = FORGE_INVALID_ID;
}

void ForgeViewportCoordinator::Shutdown() noexcept {
    if (m_mgr) {
        for (size_t i = 1; i < FORGE_MAX_VIEWPORTS; ++i) {
            if (const auto* entry = m_mgr->GetEntryAtSlot(i)) {
                DestroySecondaryContext(entry->id);
            }
        }
        m_mgr->DestroyAllSecondary();
    }
    for (auto& s : m_ctxSlots) s = {};
    for (auto& w : m_winVps) w = {};
    for (auto& t : m_tabStates) t = {};
    for (auto& sc : m_scrollStates) sc = {};
    m_drag = {};
}

ForgeViewportID ForgeViewportCoordinator::GetWindowViewport(std::string_view title) const noexcept {
    for (const auto& e : m_winVps) {
        if (e.valid && std::string_view(e.name) == title) return e.vpId;
    }
    return FORGE_MAIN_VIEWPORT_ID;
}

void ForgeViewportCoordinator::SetWindowFlags(std::string_view title, ForgeWindowFlags flags) noexcept {
    if (title.empty()) return;
    SetDockWindowFlags(title, flags);
    for (auto& e : m_winVps) {
        if (e.valid && std::string_view(e.name) == title) {
            e.flags = flags;
            return;
        }
    }
    for (auto& e : m_winVps) {
        if (!e.valid) {
            CopyStringView(e.name, sizeof(e.name), title);
            e.vpId = FORGE_MAIN_VIEWPORT_ID;
            e.flags = flags;
            e.valid = true;
            return;
        }
    }
}

ForgeWindowFlags ForgeViewportCoordinator::GetWindowFlags(std::string_view title) const noexcept {
    for (const auto& e : m_winVps) {
        if (e.valid && std::string_view(e.name) == title) return e.flags;
    }
    return GetDockWindowFlags(title);
}

bool ForgeViewportCoordinator::IsViewportResizable(ForgeViewportID vpId) const noexcept {
    if (!m_mgr) return false;
    const auto* entry = m_mgr->Find(vpId);
    if (!entry || !entry->resizable) return false;
    for (const auto& w : m_winVps) {
        if (w.valid && w.vpId == vpId && HasWindowFlag(w.flags, ForgeWindowFlags::NoResize)) {
            return false;
        }
    }
    return true;
}

bool ForgeViewportCoordinator::IsWindowDetached(std::string_view title) const noexcept {
    return GetWindowViewport(title) != FORGE_MAIN_VIEWPORT_ID;
}

void ForgeViewportCoordinator::SetWindowViewportInternal(std::string_view title, ForgeViewportID vpId) noexcept {
    for (auto& e : m_winVps) {
        if (e.valid && std::string_view(e.name) == title) {
            e.vpId = vpId;
            return;
        }
    }
    for (auto& e : m_winVps) {
        if (!e.valid) {
            CopyStringView(e.name, sizeof(e.name), title);
            e.vpId = vpId;
            e.valid = true;
            return;
        }
    }
}

size_t ForgeViewportCoordinator::CountWindowsInViewport(ForgeViewportID vpId) const noexcept {
    if (vpId == FORGE_MAIN_VIEWPORT_ID) {
        size_t n = 0;
        for (const auto& e : m_winVps) {
            if (e.valid && e.vpId == FORGE_MAIN_VIEWPORT_ID) n++;
        }
        return n;
    }
    size_t n = 0;
    for (const auto& e : m_winVps) {
        if (e.valid && e.vpId == vpId) n++;
    }
    return n;
}

ForgeContext* ForgeViewportCoordinator::GetSecondaryContext(ForgeViewportID vpId) const noexcept {
    for (const auto& s : m_ctxSlots) {
        if (s.active && s.vpId == vpId) return s.ctx;
    }
    return nullptr;
}

ForgeContext* ForgeViewportCoordinator::GetOrFindContext(ForgeViewportID vpId) const noexcept {
    if (vpId == FORGE_MAIN_VIEWPORT_ID) return m_mainCtx;
    return GetSecondaryContext(vpId);
}

void ForgeViewportCoordinator::DestroySecondaryContext(ForgeViewportID vpId) noexcept {
    for (auto& s : m_ctxSlots) {
        if (s.active && s.vpId == vpId) {
            if (m_cb.onDestroyContext && s.ctx) {
                m_cb.onDestroyContext(m_cb.userData, vpId, s.ctx);
            }
            s = {};
            return;
        }
    }
}

uint32_t ForgeViewportCoordinator::GetDockSpaceIdForViewport(ForgeViewportID vpId) const noexcept {
    if (vpId == FORGE_MAIN_VIEWPORT_ID) return m_mainDockSpaceId;
    if (m_mgr) {
        if (const auto* e = m_mgr->Find(vpId)) {
            if (e->dockSpaceId != 0) return e->dockSpaceId;
        }
    }
    return FORGE_VIEWPORT_DOCKSPACE_BASE + vpId;
}

int32_t* ForgeViewportCoordinator::GetTabIndexSlot(uint32_t nodeId) noexcept {
    for (auto& t : m_tabStates) {
        if (t.valid && t.nodeId == nodeId) return &t.activeIdx;
    }
    for (auto& t : m_tabStates) {
        if (!t.valid) {
            t.nodeId = nodeId;
            t.activeIdx = 0;
            t.valid = true;
            return &t.activeIdx;
        }
    }
    return nullptr;
}

ForgeViewportCoordinator::PanelScrollState* ForgeViewportCoordinator::GetScrollSlot(std::string_view title) noexcept {
    for (auto& sc : m_scrollStates) {
        if (sc.valid && std::string_view(sc.name) == title) return &sc;
    }
    for (auto& sc : m_scrollStates) {
        if (!sc.valid) {
            CopyStringView(sc.name, sizeof(sc.name), title);
            sc.scrollY = 0.0f;
            sc.lastContentH = 0.0f;
            sc.valid = true;
            return &sc;
        }
    }
    return nullptr;
}

bool ForgeViewportCoordinator::QueryCursorAndButton(ForgeVec2* outScreenPos, bool* outLeftDown) const noexcept {
    if (!m_mgr) return false;
    bool havePos = false;
    bool backendHasGlobalCursor = false;
    bool leftDown = false;
    if (const auto* be = m_mgr->GetBackend()) {
        ForgeVec2 dummy{};
        if (be->GetGlobalCursorPos(outScreenPos ? outScreenPos : &dummy)) {
            havePos = true;
            backendHasGlobalCursor = true;
        }
        leftDown = be->IsPrimaryMouseDown();
    }
    // Fallback for headless backends that feed only ForgeContext input.
    if (!backendHasGlobalCursor) {
        ForgeContext* refCtx = GetOrFindContext(m_drag.active ? m_drag.draggedVpId : FORGE_MAIN_VIEWPORT_ID);
        if (!refCtx) refCtx = m_mainCtx;
        if (refCtx) {
            const ForgeViewportID refVp = m_drag.active ? m_drag.draggedVpId : FORGE_MAIN_VIEWPORT_ID;
            if (outScreenPos) *outScreenPos = m_mgr->LocalToScreen(refVp, refCtx->GetInput().mousePos);
            leftDown = leftDown || refCtx->GetInput().mouseDown[0];
            havePos = true;
        }
    }
    if (outLeftDown) *outLeftDown = leftDown;
    return havePos;
}

void ForgeViewportCoordinator::CollectLeafNodes(uint32_t nodeId, uint32_t* outLeafIds, size_t maxLeaves, size_t* outCount) const noexcept {
    GetDockNodeLeaves(nodeId, outLeafIds, maxLeaves, outCount);
}

size_t ForgeViewportCoordinator::CollectNodeWindows(uint32_t nodeId, const char** outNames, size_t maxNames) const noexcept {
    return GetDockNodeWindows(nodeId, outNames, maxNames);
}

bool ForgeViewportCoordinator::BeginDetachedWindowDrag(ForgeViewportID vpId, std::string_view title,
                                                       const ForgeVec2& grabOffset) noexcept {
    if (!m_mgr || vpId == FORGE_MAIN_VIEWPORT_ID) return false;
    m_drag = {};
    m_drag.active = true;
    m_drag.isResizing = false;
    m_drag.draggedVpId = vpId;
    m_drag.sourceVpId = vpId;
    m_drag.grabOffset = grabOffset;
    CopyStringView(m_drag.windowTitle, sizeof(m_drag.windowTitle), title);
    m_mgr->NotifyFocused(vpId);
    return true;
}

bool ForgeViewportCoordinator::BeginDetachedWindowResize(ForgeViewportID vpId, uint8_t edgeMask,
                                                         const ForgeVec2& cursorScreenPos,
                                                         const ForgeRect& startRect) noexcept {
    if (!m_mgr || vpId == FORGE_MAIN_VIEWPORT_ID || edgeMask == 0 || !IsViewportResizable(vpId)) return false;
    m_drag = {};
    m_drag.active = true;
    m_drag.isResizing = true;
    m_drag.resizeEdgeMask = edgeMask;
    m_drag.draggedVpId = vpId;
    m_drag.sourceVpId = vpId;
    m_drag.resizeStartCursor = cursorScreenPos;
    m_drag.resizeStartRect = startRect;
    m_mgr->NotifyFocused(vpId);
    return true;
}

bool ForgeViewportCoordinator::TearOffWindow(std::string_view title, const ForgeVec2& screenPos,
                                             const ForgeVec2& size, bool beginDrag,
                                             const ForgeVec2& grabOffset) noexcept {
    if (!m_mgr || title.empty()) return false;
    const ForgeViewportID prevVp = GetWindowViewport(title);

    ForgeViewportDesc desc{};
    desc.pos = screenPos;
    desc.size = ForgeVec2(std::max(240.0f, size.x), std::max(160.0f, size.y));
    char titleBuf[FORGE_MAX_WINDOW_NAME_LEN] = {};
    CopyStringView(titleBuf, sizeof(titleBuf), title);
    desc.title = titleBuf;
    desc.focused = true;
    desc.decorated = false;
    desc.topMost = true;
    desc.resizable = !HasWindowFlag(GetWindowFlags(title), ForgeWindowFlags::NoResize);

    const ForgeViewportID newId = m_mgr->CreateSecondaryViewport(desc, ForgeVec2(1.0f, 1.0f));
    if (newId == FORGE_MAIN_VIEWPORT_ID) return false;

    ForgeContext* secCtx = nullptr;
    if (m_cb.onCreateContext) {
        secCtx = m_cb.onCreateContext(m_cb.userData, newId, desc);
    }
    if (secCtx) {
        for (auto& s : m_ctxSlots) {
            if (!s.active) {
                s.vpId = newId;
                s.ctx = secCtx;
                s.active = true;
                break;
            }
        }
        secCtx->SetRootDimensions(desc.size.x, desc.size.y);
        secCtx->SetActiveDockSpaceId(GetDockSpaceIdForViewport(newId));
        if (m_mainCtx) {
            secCtx->SetTheme(m_mainCtx->GetTheme());
        }
    }

    if (m_mgr->GetBackend()) {
        ForgeVec2 pos = desc.pos, sz = desc.size, dpi(1.0f, 1.0f);
        if (m_mgr->GetBackend()->GetViewportGeometry(newId, &pos, &sz, &dpi)) {
            m_mgr->SyncViewportGeometry(newId, pos, sz, dpi, m_mgr->GetBackend()->GetViewportMonitorIndex(newId));
        }
    }

    // Detach from the source dock node and collapse empty splits.
    const uint32_t prevNodeId = GetWindowDockNode(title, GetOrFindContext(prevVp));
    if (prevNodeId != 0) {
        const uint32_t prevRootId = FindDockRootId(prevNodeId);
        UndockWindow(title, GetOrFindContext(prevVp));
        if (prevRootId != 0) CollapseEmptyDockNodes(prevRootId, GetOrFindContext(prevVp));
    }

    // Clear source capture before transferring drag ownership.
    if (ForgeContext* srcCtx = GetOrFindContext(prevVp)) {
        srcCtx->GetInput().activeId = FORGE_INVALID_ID;
        srcCtx->GetInput().mouseDown[0] = false;
    }

    // Bind the torn-off panel to the new viewport root DockSpace.
    const uint32_t newRootId = GetDockSpaceIdForViewport(newId);
    DockBuilderAddNode(newRootId, secCtx);
    DockBuilderSetNodeSize(newRootId, desc.size, secCtx);
    if (auto* rn = FindDockNode(newRootId)) {
        RecomputeDockBounds(rn, ForgeRect(0.0f, 0.0f, desc.size.x, desc.size.y));
    }
    DockBuilderDockWindow(title, newRootId, secCtx);
    SetWindowViewportInternal(title, newId);
    m_mgr->NotifyFocused(newId);

    if (beginDrag) {
        m_drag = {};
        m_drag.active = true;
        m_drag.isResizing = false;
        m_drag.draggedVpId = newId;
        m_drag.sourceVpId = prevVp;
        m_drag.grabOffset = grabOffset;
        CopyStringView(m_drag.windowTitle, sizeof(m_drag.windowTitle), title);
    }

    RemoveEmptySecondaryViewports();
    return true;
}

bool ForgeViewportCoordinator::DockWindowToViewport(std::string_view title, ForgeViewportID targetVpId,
                                                    uint32_t targetLeafId, ForgeDockDropZone zone,
                                                    float splitRatio) noexcept {
    if (!m_mgr || targetLeafId == 0 || zone == ForgeDockDropZone::None) return false;
    const ForgeViewportID prevVp = GetWindowViewport(title);
    const uint32_t targetRootId = GetDockSpaceIdForViewport(targetVpId);
    ForgeContext* targetCtx = GetOrFindContext(targetVpId);

    // Detach only the specified panel.
    const uint32_t prevNodeId = GetWindowDockNode(title, GetOrFindContext(prevVp));
    if (prevNodeId != 0) {
        const uint32_t prevRootId = FindDockRootId(prevNodeId);
        UndockWindow(title, GetOrFindContext(prevVp));
        if (prevRootId != 0) CollapseEmptyDockNodes(prevRootId, GetOrFindContext(prevVp));
    }

    uint32_t leaf = targetLeafId;
    if (!FindDockNode(leaf)) {
        leaf = targetRootId;
        if (!FindDockNode(leaf)) DockBuilderAddNode(leaf, targetCtx);
    }

    const uint32_t dockedNode = DockWindowAt(title, leaf, zone, splitRatio, targetCtx);
    if (dockedNode == 0) return false;

    SetWindowViewportInternal(title, targetVpId);
    if (targetCtx) {
        targetCtx->GetInput().activeId = FORGE_INVALID_ID;
        targetCtx->GetInput().mouseDown[0] = false;
    }
    if (m_mgr->GetBackend()) {
        m_mgr->GetBackend()->FocusViewport(targetVpId);
    }
    m_mgr->NotifyFocused(targetVpId);
    RemoveEmptySecondaryViewports();
    return true;
}

bool ForgeViewportCoordinator::ReattachWindowToMain(std::string_view title,
                                                    float* outX, float* outY, float* outW, float* outH) noexcept {
    if (!m_mgr) return false;
    const ForgeViewportID prevVp = GetWindowViewport(title);
    if (prevVp == FORGE_MAIN_VIEWPORT_ID) return false;

    if (const auto* mainVp = m_mgr->Find(FORGE_MAIN_VIEWPORT_ID)) {
        const auto* secVp = m_mgr->Find(prevVp);
        if (secVp) {
            const float fMainW = std::max(240.0f, mainVp->size.x);
            const float fMainH = std::max(160.0f, mainVp->size.y);
            const float w = std::clamp(secVp->size.x, 220.0f, fMainW - 16.0f);
            const float h = std::clamp(secVp->size.y, 140.0f, fMainH - 16.0f);
            const float x = std::clamp(secVp->screenPos.x - mainVp->screenPos.x, 8.0f, std::max(8.0f, fMainW - w - 8.0f));
            const float y = std::clamp(secVp->screenPos.y - mainVp->screenPos.y, 8.0f, std::max(8.0f, fMainH - h - 8.0f));
            if (outX) *outX = x;
            if (outY) *outY = y;
            if (outW) *outW = w;
            if (outH) *outH = h;
        }
    }

    const uint32_t prevNodeId = GetWindowDockNode(title, GetOrFindContext(prevVp));
    if (prevNodeId != 0) {
        const uint32_t prevRootId = FindDockRootId(prevNodeId);
        UndockWindow(title, GetOrFindContext(prevVp));
        if (prevRootId != 0) CollapseEmptyDockNodes(prevRootId, GetOrFindContext(prevVp));
    }

    if (ForgeContext* secCtx = GetSecondaryContext(prevVp)) {
        secCtx->GetInput().activeId = FORGE_INVALID_ID;
        secCtx->GetInput().mouseDown[0] = false;
    }
    if (m_mainCtx) {
        m_mainCtx->GetInput().activeId = FORGE_INVALID_ID;
    }
    SetWindowViewportInternal(title, FORGE_MAIN_VIEWPORT_ID);
    RemoveEmptySecondaryViewports();
    if (m_mgr->GetBackend()) m_mgr->GetBackend()->FocusViewport(FORGE_MAIN_VIEWPORT_ID);
    return true;
}

void ForgeViewportCoordinator::RemoveEmptySecondaryViewports() noexcept {
    if (!m_mgr) return;
    ForgeViewportID toDestroy[FORGE_MAX_VIEWPORTS]{};
    size_t destroyCount = 0;
    for (size_t i = 1; i < FORGE_MAX_VIEWPORTS; ++i) {
        const auto* entry = m_mgr->GetEntryAtSlot(i);
        if (!entry) continue;
        if (CountWindowsInViewport(entry->id) == 0) {
            toDestroy[destroyCount++] = entry->id;
        }
    }
    for (size_t i = 0; i < destroyCount; ++i) {
        const ForgeViewportID id = toDestroy[i];
        const uint32_t rootId = GetDockSpaceIdForViewport(id);
        if (auto* rn = FindDockNode(rootId)) rn->active = false;
        DestroySecondaryContext(id);
        m_mgr->DestroyViewport(id);
        if (m_drag.active && m_drag.draggedVpId == id) {
            m_drag = {};
        }
    }
}

void ForgeViewportCoordinator::TrackMainWindowTearOff(std::string_view title, ForgeID winId,
                                                      float* posX, float* posY, float* width, float* height,
                                                      float tearOffMargin) noexcept {
    if (!m_mgr || !m_mainCtx || !posX || !posY || !width || !height) return;
    if (IsWindowDetached(title)) return;
    const auto& input = m_mainCtx->GetInput();
    if (input.activeId != winId || !input.mouseDown[0]) {
        if (m_lastTrackedWinId == winId) m_lastTrackedWinId = FORGE_INVALID_ID;
        return;
    }
    if (m_lastTrackedWinId != winId) {
        m_lastTrackedWinId = winId;
        m_lastTrackedGrabOffset = ForgeVec2(std::clamp(input.mousePos.x - *posX, 8.0f, std::max(8.0f, *width - 8.0f)),
                                            std::clamp(input.mousePos.y - *posY, 8.0f, 36.0f));
    }

    const auto* mainVp = m_mgr->Find(FORGE_MAIN_VIEWPORT_ID);
    if (!mainVp) return;
    ForgeVec2 cursorScreen = m_mgr->LocalToScreen(FORGE_MAIN_VIEWPORT_ID, input.mousePos);
    bool leftDown = input.mouseDown[0];
    if (const auto* be = m_mgr->GetBackend()) {
        ForgeVec2 globalPos{};
        if (be->GetGlobalCursorPos(&globalPos)) cursorScreen = globalPos;
        if (be->IsPrimaryMouseDown()) leftDown = true;
    }
    if (!leftDown) return;

    const ForgeRect mainRect(mainVp->screenPos.x, mainVp->screenPos.y, mainVp->size.x, mainVp->size.y);
    const bool outsideMain = (cursorScreen.x < mainRect.x - tearOffMargin ||
                              cursorScreen.y < mainRect.y - tearOffMargin ||
                              cursorScreen.x > mainRect.x + mainRect.w + tearOffMargin ||
                              cursorScreen.y > mainRect.y + mainRect.h + tearOffMargin);
    if (!outsideMain) return;

    // Detach mid-drag while preserving grab offset in screen coordinates.
    const ForgeVec2 targetPos = cursorScreen - m_lastTrackedGrabOffset;
    const ForgeVec2 targetSize(std::max(300.0f, *width), std::max(220.0f, *height));
    m_lastTrackedWinId = FORGE_INVALID_ID;
    TearOffWindow(title, targetPos, targetSize, true, m_lastTrackedGrabOffset);
}

void ForgeViewportCoordinator::BeginSecondaryFrames() noexcept {
    if (!m_mgr) return;
    for (size_t i = 1; i < FORGE_MAX_VIEWPORTS; ++i) {
        const auto* entry = m_mgr->GetEntryAtSlot(i);
        if (!entry) continue;
        if (ForgeContext* secCtx = GetSecondaryContext(entry->id)) {
            secCtx->BeginFrame();
        }
    }
}

void ForgeViewportCoordinator::UpdateDragAndTearOff() noexcept {
    if (!m_mgr || !m_drag.active) return;
    ForgeVec2 cursorScreen{};
    bool leftDown = false;
    if (!QueryCursorAndButton(&cursorScreen, &leftDown)) return;

    if (m_drag.isResizing) {
        if (!leftDown) {
            m_drag = {};
            return;
        }
        const ForgeVec2 delta = cursorScreen - m_drag.resizeStartCursor;
        const ForgeTheme& th = m_mainCtx ? m_mainCtx->GetTheme() : ForgeTheme::ObsidianIndigo();
        const float minW = th.windowMinWidth;
        const float minH = th.windowMinHeight;
        float x = m_drag.resizeStartRect.x;
        float y = m_drag.resizeStartRect.y;
        float w = m_drag.resizeStartRect.w;
        float h = m_drag.resizeStartRect.h;
        if (m_drag.resizeEdgeMask & 1u) {
            const float nextW = std::max(minW, m_drag.resizeStartRect.w - delta.x);
            x = (m_drag.resizeStartRect.x + m_drag.resizeStartRect.w) - nextW;
            w = nextW;
        }
        if (m_drag.resizeEdgeMask & 2u) {
            w = std::max(minW, m_drag.resizeStartRect.w + delta.x);
        }
        if (m_drag.resizeEdgeMask & 4u) {
            const float nextH = std::max(minH, m_drag.resizeStartRect.h - delta.y);
            y = (m_drag.resizeStartRect.y + m_drag.resizeStartRect.h) - nextH;
            h = nextH;
        }
        if (m_drag.resizeEdgeMask & 8u) {
            h = std::max(minH, m_drag.resizeStartRect.h + delta.y);
        }
        m_mgr->SetViewportPos(m_drag.draggedVpId, ForgeVec2(x, y));
        m_mgr->SetViewportSize(m_drag.draggedVpId, ForgeVec2(w, h));
        return;
    }

    // Track OS window directly in global screen coordinates and evaluate compass drop zones.
    const ForgeViewportID draggedVp = m_drag.draggedVpId;
    if (leftDown) {
        m_mgr->SetViewportPos(draggedVp, cursorScreen - m_drag.grabOffset);
    }

    const ForgeViewportID targetVp = m_mgr->FindViewportAtScreenPos(cursorScreen, draggedVp);
    uint32_t dropLeaf = 0;
    ForgeDockDropZone btnZone = ForgeDockDropZone::None;
    if (targetVp != static_cast<ForgeViewportID>(-1)) {
        const uint32_t targetRoot = GetDockSpaceIdForViewport(targetVp);
        ForgeContext* targetCtx = GetOrFindContext(targetVp);
        const ForgeVec2 localCursor = m_mgr->ScreenToLocal(targetVp, cursorScreen);
        dropLeaf = DockFindLeafAt(targetRoot, localCursor, nullptr);
        if (dropLeaf != 0) {
            btnZone = HitTestDockDropZone(dropLeaf, localCursor, targetCtx);
            if (leftDown) {
                const ForgeRect leafRect = GetDockNodeRect(dropLeaf, targetCtx);
                const char* leafNames[2]{};
                const size_t leafWinCount = GetDockNodeWindows(dropLeaf, leafNames, 2);
                const float hdrH = targetCtx
                    ? ((leafWinCount >= 2)
                        ? targetCtx->GetTheme().dockTabBarHeight
                        : ((leafWinCount == 1 && HasWindowFlag(GetDockWindowFlags(leafNames[0]), ForgeWindowFlags::NoTitleBar))
                            ? 0.0f : targetCtx->GetTheme().windowHeaderHeight))
                    : 38.0f;
                const bool onHeader = (btnZone == ForgeDockDropZone::Center) && (hdrH > 0.0f) &&
                                      (localCursor.y <= leafRect.y + hdrH);
                if (onHeader) {
                    QueueDockCompassOverlayForRect(targetRoot, leafRect, btnZone, true);
                } else {
                    QueueDockCompassOverlay(dropLeaf, btnZone);
                }
            }
        }
    }

    if (!leftDown) {
        if (targetVp != static_cast<ForgeViewportID>(-1) && dropLeaf != 0 && btnZone != ForgeDockDropZone::None) {
            char titleCopy[FORGE_MAX_WINDOW_NAME_LEN] = {};
            CopyStringView(titleCopy, sizeof(titleCopy), m_drag.windowTitle);
            m_drag = {};
            DockWindowToViewport(titleCopy, targetVp, dropLeaf, btnZone, 0.5f);
        } else {
            // Release outside any compass button keeps the viewport floating.
            m_drag = {};
        }
    }
}

void ForgeViewportCoordinator::RenderSecondaryViewports() noexcept {
    if (!m_mgr) return;
    ForgeViewportID activeIds[FORGE_MAX_VIEWPORTS]{};
    size_t activeCount = 0;
    for (size_t i = 1; i < FORGE_MAX_VIEWPORTS; ++i) {
        if (const auto* e = m_mgr->GetEntryAtSlot(i)) {
            activeIds[activeCount++] = e->id;
        }
    }

    ForgeContext* prevCtx = GetCurrentContext();
    for (size_t ai = 0; ai < activeCount; ++ai) {
        const ForgeViewportID vpId = activeIds[ai];
        const auto* entry = m_mgr->Find(vpId);
        if (!entry) continue;
        auto* be = m_mgr->GetBackend();
        if (be && be->ShouldCloseViewport(vpId)) {
            // Close all panels owned by this viewport (reattach to main if no close callback is bound).
            const char* winNames[MAX_DOCK_WINDOWS]{};
            size_t wn = 0;
            for (const auto& w : m_winVps) {
                if (w.valid && w.vpId == vpId && wn < MAX_DOCK_WINDOWS) winNames[wn++] = w.name;
            }
            for (size_t wi = 0; wi < wn; ++wi) {
                char nm[FORGE_MAX_WINDOW_NAME_LEN] = {};
                CopyStringView(nm, sizeof(nm), winNames[wi]);
                if (m_cb.onWindowClosed) {
                    const uint32_t pn = GetWindowDockNode(nm, GetSecondaryContext(vpId));
                    if (pn != 0) {
                        const uint32_t pr = FindDockRootId(pn);
                        UndockWindow(nm, GetSecondaryContext(vpId));
                        if (pr != 0) CollapseEmptyDockNodes(pr, GetSecondaryContext(vpId));
                    }
                    SetWindowViewportInternal(nm, FORGE_MAIN_VIEWPORT_ID);
                    m_cb.onWindowClosed(m_cb.userData, nm);
                } else {
                    ReattachWindowToMain(nm);
                }
            }
            RemoveEmptySecondaryViewports();
            continue;
        }

        if (be) {
            ForgeVec2 pos = entry->screenPos, sz = entry->size, dpi = entry->dpiScale;
            if (be->GetViewportGeometry(vpId, &pos, &sz, &dpi)) {
                m_mgr->SyncViewportGeometry(vpId, pos, sz, dpi, be->GetViewportMonitorIndex(vpId));
                entry = m_mgr->Find(vpId);
            }
        }
        if (!entry || entry->size.x <= 40.0f || entry->size.y < 24.0f) continue;

        ForgeContext* vpCtx = GetSecondaryContext(vpId);
        if (!vpCtx) continue;
        SetCurrentContext(vpCtx);
        vpCtx->SetRootDimensions(entry->size.x, entry->size.y);
        if (m_mainCtx) vpCtx->SetTheme(m_mainCtx->GetTheme());

        const ForgeTheme& theme = vpCtx->GetTheme();
        const uint32_t rootId = GetDockSpaceIdForViewport(vpId);
        ForgeDrawList& dl = vpCtx->GetDrawList();
        ForgeFont_MSDF& font = vpCtx->GetActiveFont();
        ForgeInputState& input = vpCtx->GetInput();

        if (input.mousePressed[0]) m_mgr->NotifyFocused(vpId);

        // Viewport background and outer border.
        const bool isFocusedOrDragged = (m_drag.active && m_drag.draggedVpId == vpId);
        const uint32_t outerBd = isFocusedOrDragged
            ? ScaleAlpha(theme.accent, 0.85f).ToRGBA8()
            : theme.border.ToRGBA8();
        dl.AddRoundedRectWithBorderGradient(
            ForgeVec2(0.0f, 0.0f), entry->size, 6.0f,
            theme.panelBg.ToRGBA8(), theme.background.ToRGBA8(),
            1.0f, outerBd, ScaleAlpha(outerBd == theme.border.ToRGBA8() ? theme.border : theme.accent, 0.45f).ToRGBA8());

        // Check whether a single-panel viewport is currently collapsed (disables vertical/corner resize).
        uint32_t preLeafIds[16]{};
        size_t preLeafCount = 0;
        CollectLeafNodes(rootId, preLeafIds, 16, &preLeafCount);
        bool singlePanelCollapsed = false;
        if (preLeafCount == 1) {
            const char* preWins[MAX_DOCK_WINDOWS]{};
            if (CollectNodeWindows(preLeafIds[0], preWins, MAX_DOCK_WINDOWS) == 1) {
                const ForgeWindowFlags pf = GetWindowFlags(preWins[0]);
                singlePanelCollapsed = !HasWindowFlag(pf, ForgeWindowFlags::NoTitleBar) &&
                                       !HasWindowFlag(pf, ForgeWindowFlags::NoCollapse) &&
                                       IsWindowCollapsed(preWins[0], vpCtx);
            }
        }

        // Eight-way edge and corner resize hit-testing.
        const bool vpAllowResize = IsViewportResizable(vpId) && !singlePanelCollapsed;
        const float edgeGrip = theme.windowEdgeGrip;
        const float cornerGrip = theme.windowCornerGrip;
        const float winW = entry->size.x;
        const float winH = entry->size.y;
        uint8_t hoverMask = 0;
        if (vpAllowResize) {
            if (input.mousePos.x <= edgeGrip) hoverMask |= 1u;
            else if (input.mousePos.x >= winW - edgeGrip) hoverMask |= 2u;
            if (input.mousePos.y <= edgeGrip) hoverMask |= 4u;
            else if (input.mousePos.y >= winH - edgeGrip) hoverMask |= 8u;
            if (input.mousePos.x <= cornerGrip && input.mousePos.y <= cornerGrip) hoverMask = 1u | 4u;
            else if (input.mousePos.x >= winW - cornerGrip && input.mousePos.y <= cornerGrip) hoverMask = 2u | 4u;
            else if (input.mousePos.x <= cornerGrip && input.mousePos.y >= winH - cornerGrip) hoverMask = 1u | 8u;
            else if (input.mousePos.x >= winW - cornerGrip && input.mousePos.y >= winH - cornerGrip) hoverMask = 2u | 8u;

            if (!m_drag.active && hoverMask != 0 && input.activeId == FORGE_INVALID_ID) {
                if (hoverMask == (1u | 4u) || hoverMask == (2u | 8u)) vpCtx->SetMouseCursor(ForgeMouseCursor::ResizeNWSE);
                else if (hoverMask == (2u | 4u) || hoverMask == (1u | 8u)) vpCtx->SetMouseCursor(ForgeMouseCursor::ResizeNESW);
                else if (hoverMask & (1u | 2u)) vpCtx->SetMouseCursor(ForgeMouseCursor::ResizeEW);
                else vpCtx->SetMouseCursor(ForgeMouseCursor::ResizeNS);

                if (input.mousePressed[0]) {
                    ForgeVec2 curScreen = entry->screenPos + input.mousePos;
                    if (be) be->GetGlobalCursorPos(&curScreen);
                    BeginDetachedWindowResize(vpId, hoverMask, curScreen,
                                              ForgeRect(entry->screenPos.x, entry->screenPos.y, winW, winH));
                }
            }
        }

        DockSpace(rootId, entry->size, vpCtx);

        uint32_t leafIds[16]{};
        size_t leafCount = 0;
        CollectLeafNodes(rootId, leafIds, 16, &leafCount);
        bool destroyedSelf = false;

        for (size_t li = 0; li < leafCount; ++li) {
            const uint32_t leafId = leafIds[li];
            const ForgeRect leafRect = GetDockNodeRect(leafId, vpCtx);
            const char* leafWins[MAX_DOCK_WINDOWS]{};
            const size_t winCount = CollectNodeWindows(leafId, leafWins, MAX_DOCK_WINDOWS);
            if (winCount == 0 || leafRect.w < 40.0f || leafRect.h < 24.0f) continue;

            const char* activeWinName = leafWins[0];
            float headerH = theme.windowHeaderHeight;
            bool leafCollapsed = false;
            if (winCount >= 2) {
                headerH = theme.dockTabBarHeight;
                int32_t* tabSlot = GetTabIndexSlot(leafId);
                std::string_view undockedName;
                std::string_view closedName;
                // Each tab individually checks ForgeWindowFlags::NoClose inside DrawDockNodeTabBar.
                const bool tabChanged = DrawDockNodeTabBar(leafId, tabSlot, &undockedName, vpCtx, &closedName);
                if (!closedName.empty()) {
                    char closedBuf[FORGE_MAX_WINDOW_NAME_LEN] = {};
                    CopyStringView(closedBuf, sizeof(closedBuf), closedName);
                    SetWindowViewportInternal(closedBuf, FORGE_MAIN_VIEWPORT_ID);
                    if (m_cb.onWindowClosed) m_cb.onWindowClosed(m_cb.userData, closedBuf);
                    RemoveEmptySecondaryViewports();
                    destroyedSelf = (m_mgr->Find(vpId) == nullptr);
                    break;
                }
                if (tabChanged && !undockedName.empty()) {
                    char tearBuf[FORGE_MAX_WINDOW_NAME_LEN] = {};
                    CopyStringView(tearBuf, sizeof(tearBuf), undockedName);
                    ForgeVec2 curScreen = entry->screenPos + input.mousePos;
                    if (be) be->GetGlobalCursorPos(&curScreen);
                    const ForgeVec2 grab(80.0f, 16.0f);
                    vpCtx->EndFrame();
                    SetCurrentContext(prevCtx);
                    TearOffWindow(tearBuf, curScreen - grab, ForgeVec2(480.0f, 520.0f), true, grab);
                    return;
                }
                const int32_t idx = tabSlot ? std::clamp(*tabSlot, 0, static_cast<int32_t>(winCount) - 1) : 0;
                activeWinName = leafWins[idx];

                // Empty space to the right of tabs drags the OS window.
                const float tabW = std::min(160.0f, std::max(64.0f, (leafRect.w - 8.0f) / static_cast<float>(winCount)));
                const float emptyX = leafRect.x + 4.0f + tabW * static_cast<float>(winCount);
                const ForgeRect emptyBar(emptyX, leafRect.y, std::max(0.0f, leafRect.x + leafRect.w - emptyX), headerH);
                if (!m_drag.active && hoverMask == 0 && input.mousePressed[0] && emptyBar.Contains(input.mousePos)) {
                    BeginDetachedWindowDrag(vpId, activeWinName, input.mousePos);
                }
            } else {
                // Single-panel header handles OS window drag, optional collapse, and optional close.
                const ForgeWindowFlags panelFlags = GetWindowFlags(activeWinName);
                const bool panelShowTitleBar = !HasWindowFlag(panelFlags, ForgeWindowFlags::NoTitleBar);
                if (!panelShowTitleBar) {
                    headerH = 0.0f;
                    leafCollapsed = false;
                } else {
                const bool panelAllowClose = !HasWindowFlag(panelFlags, ForgeWindowFlags::NoClose);
                const bool panelAllowCollapse = !HasWindowFlag(panelFlags, ForgeWindowFlags::NoCollapse);
                leafCollapsed = panelAllowCollapse && IsWindowCollapsed(activeWinName, vpCtx);

                const ForgeRect headerRect(leafRect.x, leafRect.y, leafRect.w, headerH);
                float nextBtnX = leafRect.x + leafRect.w - 30.0f;
                ForgeRect closeRect{};
                ForgeRect collapseRect{};
                if (panelAllowClose) {
                    closeRect = ForgeRect(nextBtnX, leafRect.y + (headerH - 22.0f) * 0.5f, 22.0f, 22.0f);
                    nextBtnX -= 24.0f;
                }
                if (panelAllowCollapse) {
                    collapseRect = ForgeRect(nextBtnX, leafRect.y + (headerH - 22.0f) * 0.5f, 22.0f, 22.0f);
                }
                const bool closeHovered = panelAllowClose && closeRect.Contains(input.mousePos);
                const bool collapseHovered = panelAllowCollapse && collapseRect.Contains(input.mousePos);

                dl.AddRoundedRectEx(headerRect.Position(), headerRect.Position() + headerRect.Size(), 6.0f,
                                    leafCollapsed ? FORGE_CORNER_ALL : FORGE_CORNER_TOP, theme.panelHeader.ToRGBA8());
                if (!leafCollapsed) {
                    dl.AddRect(ForgeVec2(leafRect.x + 1.0f, leafRect.y + headerH - 1.0f),
                               ForgeVec2(leafRect.x + leafRect.w - 1.0f, leafRect.y + headerH),
                               ScaleAlpha(theme.border, 0.65f).ToRGBA8());
                }
                if (panelAllowCollapse) {
                    if (collapseHovered) {
                        dl.AddRoundedRect(collapseRect.Position(), collapseRect.Position() + collapseRect.Size(), 5.0f,
                                          theme.widgetHover.ToRGBA8());
                    }
                    const ForgeVec2 mc(collapseRect.x + collapseRect.w * 0.5f, collapseRect.y + collapseRect.h * 0.5f);
                    const uint32_t mCol = collapseHovered ? theme.textPrimary.ToRGBA8() : theme.textMuted.ToRGBA8();
                    if (leafCollapsed) {
                        dl.AddLine(mc + ForgeVec2(-4.0f, -2.0f), mc + ForgeVec2(0.0f, 2.5f), 1.4f, mCol);
                        dl.AddLine(mc + ForgeVec2(0.0f, 2.5f), mc + ForgeVec2(4.0f, -2.0f), 1.4f, mCol);
                    } else {
                        dl.AddLine(mc + ForgeVec2(-4.5f, 0.0f), mc + ForgeVec2(4.5f, 0.0f), 1.4f, mCol);
                    }
                }
                if (panelAllowClose) {
                    if (closeHovered) {
                        dl.AddRoundedRect(closeRect.Position(), closeRect.Position() + closeRect.Size(), 5.0f,
                                          ScaleAlpha(theme.error, 0.30f).ToRGBA8());
                    }
                    const ForgeVec2 cc(closeRect.x + closeRect.w * 0.5f, closeRect.y + closeRect.h * 0.5f);
                    const uint32_t xCol = closeHovered ? theme.textPrimary.ToRGBA8() : theme.textMuted.ToRGBA8();
                    dl.AddLine(cc + ForgeVec2(-4.2f, -4.2f), cc + ForgeVec2(4.2f, 4.2f), 1.4f, xCol);
                    dl.AddLine(cc + ForgeVec2(4.2f, -4.2f), cc + ForgeVec2(-4.2f, 4.2f), 1.4f, xCol);
                }

                const int btnCount = (panelAllowClose ? 1 : 0) + (panelAllowCollapse ? 1 : 0);
                const float rightReserve = (btnCount > 0) ? (10.0f + 24.0f * static_cast<float>(btnCount)) : 16.0f;
                const float titleRight = leafRect.x + std::max(14.0f, leafRect.w - rightReserve);
                dl.PushClipRect(ForgeVec4(leafRect.x + 12.0f, leafRect.y, titleRight, leafRect.y + headerH));
                font.AppendTextToDrawList(&dl, activeWinName,
                                          ForgeVec2(leafRect.x + 14.0f, CapCenterY(font, leafRect.y, headerH, 13.0f)),
                                          13.0f, theme.textPrimary.ToRGBA8());
                dl.PopClipRect();

                if (closeHovered && input.mousePressed[0]) {
                    char closedBuf[FORGE_MAX_WINDOW_NAME_LEN] = {};
                    CopyStringView(closedBuf, sizeof(closedBuf), activeWinName);
                    UndockWindow(closedBuf, vpCtx);
                    if (rootId != 0) CollapseEmptyDockNodes(rootId, vpCtx);
                    SetWindowViewportInternal(closedBuf, FORGE_MAIN_VIEWPORT_ID);
                    if (m_cb.onWindowClosed) m_cb.onWindowClosed(m_cb.userData, closedBuf);
                    RemoveEmptySecondaryViewports();
                    destroyedSelf = (m_mgr->Find(vpId) == nullptr);
                    break;
                }
                if (collapseHovered && input.mousePressed[0]) {
                    if (!leafCollapsed) {
                        SetWindowCollapsed(activeWinName, true, entry->size.y, vpCtx);
                        m_mgr->SetViewportSize(vpId, ForgeVec2(entry->size.x, headerH));
                        leafCollapsed = true;
                    } else {
                        float savedH = GetWindowExpandedHeight(activeWinName, vpCtx);
                        if (savedH < theme.windowMinHeight) savedH = std::max(theme.windowMinHeight, 240.0f);
                        SetWindowCollapsed(activeWinName, false, savedH, vpCtx);
                        m_mgr->SetViewportSize(vpId, ForgeVec2(entry->size.x, savedH));
                        leafCollapsed = false;
                    }
                    continue;
                }
                if (!m_drag.active && hoverMask == 0 && input.mousePressed[0] &&
                    headerRect.Contains(input.mousePos) && !closeHovered && !collapseHovered) {
                    BeginDetachedWindowDrag(vpId, activeWinName, input.mousePos);
                }
                }
            }

            if (leafCollapsed) continue;

            // Resize indicator.
            if (vpAllowResize) {
                const uint32_t gripCol = ScaleAlpha((hoverMask == (2u | 8u)) ? theme.accentHover : theme.textMuted,
                                                    (hoverMask == (2u | 8u)) ? 0.90f : 0.35f).ToRGBA8();
                dl.AddLine(ForgeVec2(winW - 10.0f, winH - 3.0f), ForgeVec2(winW - 3.0f, winH - 10.0f), 1.25f, gripCol);
                dl.AddLine(ForgeVec2(winW - 6.0f, winH - 3.0f), ForgeVec2(winW - 3.0f, winH - 6.0f), 1.25f, gripCol);
            }

            // Clipped scrollable body region.
            const float padX = theme.windowPaddingX;
            const float padY = theme.windowPaddingY;
            const float bodyTopInset = (headerH > 0.0f) ? headerH : 1.0f;
            const ForgeRect bodyRect(leafRect.x + 1.0f, leafRect.y + bodyTopInset,
                                     std::max(1.0f, leafRect.w - 2.0f),
                                     std::max(1.0f, leafRect.h - bodyTopInset - 1.0f));
            PanelScrollState* sc = GetScrollSlot(activeWinName);
            const float maxScroll = sc ? std::max(0.0f, sc->lastContentH - bodyRect.h) : 0.0f;
            if (sc) {
                if (input.scrollDelta.y != 0.0f && input.activeId == FORGE_INVALID_ID && bodyRect.Contains(input.mousePos)) {
                    sc->scrollY -= input.scrollDelta.y * theme.scrollWheelStep;
                }
                sc->scrollY = (maxScroll > 0.0f) ? std::clamp(sc->scrollY, 0.0f, maxScroll) : 0.0f;
            }
            const float sbReserve = (maxScroll > 0.5f) ? 10.0f : 0.0f;
            const float scrollOffset = sc ? sc->scrollY : 0.0f;
            const float contentStartY = bodyRect.y + padY - scrollOffset;
            dl.PushClipRect(ForgeVec4(bodyRect.x, bodyRect.y, bodyRect.x + bodyRect.w, bodyRect.y + bodyRect.h));
            PushContainerLayout(bodyRect.x + padX, contentStartY, std::max(40.0f, bodyRect.w - padX * 2.0f - sbReserve), theme.itemSpacing, false);
            if (m_cb.onRenderWindowBody) {
                m_cb.onRenderWindowBody(m_cb.userData, *vpCtx, activeWinName,
                                        ForgeRect(bodyRect.x, bodyRect.y, bodyRect.w - sbReserve, bodyRect.h),
                                        vpId, entry->dpiScale);
            }
            const float endY = GetLayoutCursor().y;
            PopContainerLayout();
            dl.PopClipRect();
            if (sc) {
                const float used = (endY > contentStartY) ? (endY - contentStartY) : 0.0f;
                sc->lastContentH = padY * 2.0f + used;
            }
            if (maxScroll > 0.5f && sc && bodyRect.h > 16.0f) {
                const float trackW = 6.0f;
                const float trackX = bodyRect.x + bodyRect.w - trackW - 6.0f;
                const float trackY = bodyRect.y + 4.0f;
                const float trackH = bodyRect.h - 8.0f;
                const float ratio = std::clamp(bodyRect.h / sc->lastContentH, 0.0f, 1.0f);
                const float thumbH = std::max(std::min(24.0f, trackH), trackH * ratio);
                const float thumbY = trackY + (sc->scrollY / maxScroll) * std::max(0.0f, trackH - thumbH);
                dl.AddRoundedRect(ForgeVec2(trackX, trackY), ForgeVec2(trackX + trackW, trackY + trackH), 3.0f,
                                  ScaleAlpha(theme.widgetBase, 0.55f).ToRGBA8());
                dl.AddRoundedRect(ForgeVec2(trackX, thumbY), ForgeVec2(trackX + trackW, thumbY + thumbH), 3.0f,
                                  ScaleAlpha(theme.textMuted, 0.70f).ToRGBA8());
            }
        }

        if (destroyedSelf) {
            SetCurrentContext(prevCtx);
            continue;
        }

        FlushDockCompassOverlay(vpCtx);
        if (be) be->SetViewportCursor(vpId, vpCtx->GetMouseCursor());

        vpCtx->EndFrame();
        if (be) {
            be->RenderViewport(vpId, &vpCtx->GetDrawList());
            be->SwapViewportBuffers(vpId);
        }
    }
    SetCurrentContext(prevCtx);
}

void ForgeViewportCoordinator::ResetToMain() noexcept {
    if (!m_mgr) return;
    for (auto& w : m_winVps) {
        if (w.valid && w.vpId != FORGE_MAIN_VIEWPORT_ID) {
            w.vpId = FORGE_MAIN_VIEWPORT_ID;
        }
    }
    for (size_t i = 1; i < FORGE_MAX_VIEWPORTS; ++i) {
        if (const auto* entry = m_mgr->GetEntryAtSlot(i)) {
            DestroySecondaryContext(entry->id);
        }
    }
    m_mgr->DestroyAllSecondary();
    for (auto& t : m_tabStates) t = {};
    m_drag = {};
    if (m_mainCtx) {
        m_mainCtx->GetInput().activeId = FORGE_INVALID_ID;
        ClearSavedLayout(m_mainCtx);
    }
}

void ForgeViewportCoordinator::SyncPersistenceSnapshot() const noexcept {
    ClearSavedViewports();
    if (!m_mgr) return;
    for (size_t i = 1; i < FORGE_MAX_VIEWPORTS; ++i) {
        const auto* e = m_mgr->GetEntryAtSlot(i);
        if (!e) continue;
        ForgeSavedViewportEntry sv{};
        sv.id = e->id;
        sv.dockSpaceId = e->dockSpaceId;
        sv.screenRect = ForgeRect(e->screenPos.x, e->screenPos.y, e->size.x, e->size.y);
        sv.dpiScale = e->dpiScale;
        sv.monitorIndex = e->monitorIndex;
        sv.valid = true;
        RegisterSavedViewport(sv);
    }
    for (const auto& w : m_winVps) {
        if (w.valid && w.vpId != FORGE_MAIN_VIEWPORT_ID) {
            RegisterSavedWindowViewport(w.name, w.vpId);
        }
    }
}

void ForgeViewportCoordinator::RestoreSavedViewports() noexcept {
    if (!m_mgr) return;
    for (size_t i = 1; i < FORGE_MAX_VIEWPORTS; ++i) {
        if (const auto* entry = m_mgr->GetEntryAtSlot(i)) {
            DestroySecondaryContext(entry->id);
        }
    }
    m_mgr->DestroyAllSecondary();

    const size_t vpCount = GetSavedViewportCount();
    for (size_t i = 0; i < vpCount; ++i) {
        const auto* sv = GetSavedViewportAt(i);
        if (!sv || !sv->valid || sv->id == FORGE_MAIN_VIEWPORT_ID) continue;
        ForgeViewportDesc desc{};
        desc.id = sv->id;
        desc.pos = sv->screenRect.Position();
        desc.size = ForgeVec2(std::max(240.0f, sv->screenRect.w), std::max(160.0f, sv->screenRect.h));
        desc.title = "ForgeUI Viewport";
        desc.decorated = false;
        desc.topMost = true;
        desc.focused = false;
        desc.resizable = true;
        for (size_t wi = 0; wi < g_SavedWinViewportCount; ++wi) {
            if (g_SavedWinViewports[wi].vpId == sv->id &&
                HasWindowFlag(GetWindowFlags(g_SavedWinViewports[wi].name), ForgeWindowFlags::NoResize)) {
                desc.resizable = false;
                break;
            }
        }
        const ForgeViewportID created = m_mgr->CreateSecondaryViewport(desc, sv->dpiScale, sv->dockSpaceId, sv->monitorIndex);
        if (created == FORGE_MAIN_VIEWPORT_ID) continue;
        ForgeContext* secCtx = m_cb.onCreateContext ? m_cb.onCreateContext(m_cb.userData, created, desc) : nullptr;
        if (secCtx) {
            for (auto& s : m_ctxSlots) {
                if (!s.active) {
                    s.vpId = created;
                    s.ctx = secCtx;
                    s.active = true;
                    break;
                }
            }
            secCtx->SetRootDimensions(desc.size.x, desc.size.y);
            secCtx->SetActiveDockSpaceId(sv->dockSpaceId != 0 ? sv->dockSpaceId : (FORGE_VIEWPORT_DOCKSPACE_BASE + created));
            if (m_mainCtx) secCtx->SetTheme(m_mainCtx->GetTheme());
        }
    }

    for (size_t i = 0; i < g_SavedWinViewportCount; ++i) {
        const auto& sw = g_SavedWinViewports[i];
        if (sw.vpId != FORGE_MAIN_VIEWPORT_ID && m_mgr->Find(sw.vpId)) {
            SetWindowViewportInternal(sw.name, sw.vpId);
        } else {
            SetWindowViewportInternal(sw.name, FORGE_MAIN_VIEWPORT_ID);
        }
    }
    RemoveEmptySecondaryViewports();
}

bool ForgeViewportCoordinator::SaveIniToDisk(const char* filename) noexcept {
    SyncPersistenceSnapshot();
    return SaveIniSettingsToDisk(filename, m_mainCtx);
}

bool ForgeViewportCoordinator::LoadIniFromDisk(const char* filename) noexcept {
    if (!filename) return false;
    ClearSavedLayout(m_mainCtx);
    if (!LoadIniSettingsFromDisk(filename, m_mainCtx)) return false;
    RestoreSavedViewports();
    return true;
}

} // namespace forge
