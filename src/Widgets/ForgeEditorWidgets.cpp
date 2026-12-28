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

inline bool IsHovered(const ForgeRect& rect, const ForgeVec2& mousePos) noexcept {
    return rect.Contains(mousePos);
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

// -----------------------------------------------------------------------------
// Fixed-capacity editor state pools (0 steady-state heap allocations)
// -----------------------------------------------------------------------------
constexpr size_t MAX_OPEN_POPUPS = 16;
constexpr size_t MAX_TABLES = 8;
constexpr size_t MAX_TABLE_COLS = 16;
constexpr size_t MAX_TAB_BARS = 8;
constexpr size_t MAX_DOCK_NODES = 32;
constexpr size_t MAX_DOCK_WINDOWS = 32;

struct PopupEntry {
    ForgeID id = FORGE_INVALID_ID;
    ForgeVec2 pos = {0.0f, 0.0f};
    bool hasPos = false;
    float lastH = 140.0f;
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
    char name[48] = {};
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

ForgeDockNodeInfo g_DockNodes[MAX_DOCK_NODES];
DockWindowEntry g_DockWindows[MAX_DOCK_WINDOWS];
size_t g_DockWindowCount = 0;
uint32_t g_ActiveDockSpaceId = 0;

struct PendingDockCompass {
    uint32_t nodeId = 0;
    ForgeDockDropZone zone = ForgeDockDropZone::None;
    bool pending = false;
};
PendingDockCompass g_PendingDockCompass{};

struct DockCompassBtn {
    ForgeRect rect{};
    ForgeDockDropZone zone = ForgeDockDropZone::None;
};

int GetDockCompassBtns(const ForgeRect& bounds, DockCompassBtn outBtns[5]) noexcept {
    const ForgeVec2 center(bounds.x + bounds.w * 0.5f, bounds.y + bounds.h * 0.5f);
    const float sz = 24.0f;
    const float half = sz * 0.5f;
    const float off = 28.0f;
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
// Phase 2: Popups, Context Menus & Tooltips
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
        g_PopupStack[g_PopupStackDepth++] = {id, c->GetInput().mousePos, true};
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
    ForgeDrawList& dl = c->GetDrawList();
    ForgeVec2 pMin = pos;
    ForgeVec2 pMax = pos + ForgeVec2(w, h);
    const uint32_t bgVertStart = dl.GetVertexCount();
    dl.AddShadow(pMin + ForgeVec2(0.0f, 6.0f), pMax + ForgeVec2(0.0f, 6.0f), 8.0f, 16.0f, ShadowColor(theme, 0.72f).ToRGBA8());
    dl.AddRoundedRectGradient(pMin, pMax, 8.0f, ColorWithAlpha(theme.panelBg, 0.98f), ColorWithAlpha(theme.background, 0.99f));
    dl.AddBorderGradient(pMin, pMax, 8.0f, 1.0f, ColorWithAlpha(theme.border, 0.95f), ColorWithAlpha(theme.border, 0.45f));
    const uint32_t bgVertEnd = dl.GetVertexCount();

    PushContainerLayout(pos.x + 8.0f, pos.y + 8.0f, w - 16.0f, 4.0f, false);
    if (g_ActivePopupDepth < MAX_OPEN_POPUPS) {
        g_ActivePopupStack[g_ActivePopupDepth++] = {id, pos.y, pos.y + 8.0f, h, bgVertStart, bgVertEnd};
    }
    return true;
}

bool BeginPopupContextWindow(std::string_view strId, int32_t mouseButton, ForgeContext* ctx) {
    ForgeContext* c = ctx ? ctx : GetCurrentContext();
    if (!c || mouseButton < 0 || mouseButton >= 3) return false;
    if (c->GetInput().mousePressed[mouseButton]) {
        OpenPopup(strId, c);
    }
    return BeginPopup(strId, c);
}

bool BeginPopupContextItem(std::string_view strId, int32_t mouseButton, ForgeContext* ctx) {
    ForgeContext* c = ctx ? ctx : GetCurrentContext();
    if (!c || mouseButton < 0 || mouseButton >= 3) return false;
    if (c->GetLastItem().hovered && c->GetInput().mousePressed[mouseButton]) {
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
    const ForgeVec2 pos = c->GetInput().mousePos + ForgeVec2(14.0f, 16.0f);
    g_TooltipCursor = pos;
    PushContainerLayout(pos.x + 8.0f, pos.y + 6.0f, 220.0f, 3.0f, false);
    return true;
}

void EndTooltip(ForgeContext*) {
    PopContainerLayout();
}

void SetTooltip(std::string_view text, ForgeContext* ctx) {
    ForgeContext* c = ctx ? ctx : GetCurrentContext();
    if (!c || text.empty()) return;
    ForgeDrawList& dl = c->GetDrawList();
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
// Phase 3: Missing Core Widgets
// -----------------------------------------------------------------------------
bool InvisibleButton(std::string_view idStr, const ForgeVec2& size, ForgeContext* ctx) {
    ForgeContext* c = ctx ? ctx : GetCurrentContext();
    if (!c) return false;
    ForgeID id = c->GetID(idStr);
    ForgeInputState& input = c->GetInput();
    const bool disabled = c->IsDisabled();
    ForgeVec2 pos = AllocateSlot(size.x, size.y, c);
    ForgeRect bounds(pos.x, pos.y, size.x, size.y);
    bool hovered = !disabled && IsHovered(bounds, input.mousePos);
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
    bool hovered = !disabled && IsHovered(bounds, input.mousePos);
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
    bool hovered = !disabled && IsHovered(bounds, input.mousePos);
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
    bool hovered = !disabled && IsHovered(bounds, input.mousePos);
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
    bool hovered = !disabled && IsHovered(bounds, input.mousePos);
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
    bool hovered = !disabled && IsHovered(bounds, input.mousePos);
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
        bool hovered = !disabled && IsHovered(bounds, input.mousePos);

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
    if (!disabled && input.mousePressed[0]) {
        if (IsHovered(minusRect, input.mousePos)) { *value -= delta; changed = true; }
        if (IsHovered(plusRect, input.mousePos)) { *value += delta; changed = true; }
    }

    ForgeRect full(pos.x, pos.y, w, h);
    c->RecordLastItem(c->GetID(label), full, !disabled && IsHovered(full, input.mousePos), false, false, changed, changed);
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
    bool hovered = !disabled && IsHovered(bounds, input.mousePos);
    bool modified = false;
    bool deactivated = false;

    if (!disabled) {
        c->ConsumeKeyboardFocusRequest(id);
        if (hovered) c->SetMouseCursor(ForgeMouseCursor::IBeam);
        if (hovered && input.mousePressed[0]) input.focusedId = id;
        if (input.focusedId == id) {
            size_t len = std::strlen(buffer);
            if (input.keyBackspace && len > 0) {
                buffer[len - 1] = '\0';
                modified = true;
            }
            if (input.keyEnter && len + 1 < bufferCapacity) {
                buffer[len++] = '\n';
                buffer[len] = '\0';
                modified = true;
            }
            if (input.textInputLength > 0 && len + input.textInputLength < bufferCapacity) {
                std::memcpy(buffer + len, input.textInputBuffer, input.textInputLength);
                buffer[len + input.textInputLength] = '\0';
                modified = true;
            }
            if (input.mousePressed[0] && !hovered) {
                input.focusedId = FORGE_INVALID_ID;
                deactivated = true;
            }
        }
    }

    const bool focused = (input.focusedId == id);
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
            if (!nl && focused) {
                const float caretX = bounds.x + 8.0f + font.MeasureText(lineBuf, 13.0f).x + 1.0f;
                dl.AddRect(ForgeVec2(caretX, cy), ForgeVec2(caretX + 1.5f, cy + lineH - 2.0f), theme.accent.ToRGBA8());
            }
            cy += lineH;
            if (!nl) break;
            cur = nl + 1;
        }
        if (focused && buffer[0] == '\0') {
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
    const bool hovered = !c->IsDisabled() && IsHovered(bounds, c->GetInput().mousePos);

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
    const bool hovered = IsHovered(tabRect, c->GetInput().mousePos);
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
// Phase 4: Menus, Trees, Tables & Drag & Drop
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
    const bool hovered = enabled && IsHovered(bounds, c->GetInput().mousePos);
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
    const bool hovered = enabled && IsHovered(bounds, c->GetInput().mousePos);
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
    const bool hovered = !c->IsDisabled() && IsHovered(bounds, c->GetInput().mousePos);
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
                const bool divHover = (input.activeId == FORGE_INVALID_ID) && divRect.Contains(input.mousePos);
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
// Phase 5: Layout Persistence & Docking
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

uint32_t DockSpace(uint32_t id, const ForgeVec2& size, ForgeContext* ctx) {
    ForgeContext* c = ctx ? ctx : GetCurrentContext();
    if (!c) return 0;
    g_ActiveDockSpaceId = id;
    ForgeDockNodeInfo* root = AllocDockNode(id);
    if (!root) return 0;
    const float w = (size.x > 0.0f) ? size.x : c->RootWidth();
    const float h = (size.y > 0.0f) ? size.y : c->RootHeight();
    const ForgeRect rootRect(0.0f, 0.0f, w, h);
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
    const uint32_t idA = nodeId * 31u + 1u;
    const uint32_t idB = nodeId * 31u + 2u;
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

static uint32_t FindLeafRecursive(ForgeDockNodeInfo* node, ForgeVec2 pos, ForgeDockDropZone* outZone) noexcept {
    if (!node || !node->active || !node->bounds.Contains(pos)) return 0;
    if (node->splitDir != ForgeSplitDir::None && node->childA != 0 && node->childB != 0) {
        if (uint32_t a = FindLeafRecursive(FindDockNode(node->childA), pos, outZone)) return a;
        if (uint32_t b = FindLeafRecursive(FindDockNode(node->childB), pos, outZone)) return b;
        return 0;
    }
    if (outZone) {
        const float relX = (node->bounds.w > 0.0f) ? (pos.x - node->bounds.x) / node->bounds.w : 0.5f;
        const float relY = (node->bounds.h > 0.0f) ? (pos.y - node->bounds.y) / node->bounds.h : 0.5f;
        if (relX < 0.25f) *outZone = ForgeDockDropZone::Left;
        else if (relX > 0.75f) *outZone = ForgeDockDropZone::Right;
        else if (relY < 0.25f) *outZone = ForgeDockDropZone::Top;
        else if (relY > 0.75f) *outZone = ForgeDockDropZone::Bottom;
        else *outZone = ForgeDockDropZone::Center;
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

ForgeDockDropZone HitTestDockCompass(uint32_t nodeId, ForgeVec2 pos) noexcept {
    auto* n = FindDockNode(nodeId);
    if (!n) return ForgeDockDropZone::None;
    DockCompassBtn btns[5];
    GetDockCompassBtns(n->bounds, btns);
    for (int i = 0; i < 5; ++i) {
        if (btns[i].rect.Contains(pos)) return btns[i].zone;
    }
    return ForgeDockDropZone::None;
}

void QueueDockCompassOverlay(uint32_t nodeId, ForgeDockDropZone activeZone) noexcept {
    g_PendingDockCompass.nodeId = nodeId;
    g_PendingDockCompass.zone = activeZone;
    g_PendingDockCompass.pending = (nodeId != 0);
}

void FlushDockCompassOverlay(ForgeContext* ctx) noexcept {
    if (!g_PendingDockCompass.pending) return;
    const uint32_t nodeId = g_PendingDockCompass.nodeId;
    const ForgeDockDropZone zone = g_PendingDockCompass.zone;
    g_PendingDockCompass.pending = false;
    g_PendingDockCompass.nodeId = 0;
    g_PendingDockCompass.zone = ForgeDockDropZone::None;
    DrawDockCompass(nodeId, zone, ctx);
}

uint32_t DockFindLeafAt(uint32_t rootId, ForgeVec2 pos, ForgeDockDropZone* outZone) noexcept {
    if (outZone) *outZone = ForgeDockDropZone::None;
    const uint32_t effectiveRoot = (rootId != 0) ? rootId : g_ActiveDockSpaceId;
    if (effectiveRoot != 0) {
        return FindLeafRecursive(FindDockNode(effectiveRoot), pos, outZone);
    }
    for (auto& node : g_DockNodes) {
        if (!node.active || node.splitDir != ForgeSplitDir::None) continue;
        if (node.bounds.Contains(pos)) {
            return FindLeafRecursive(&node, pos, outZone);
        }
    }
    return 0;
}

void DrawDockDropPreview(uint32_t nodeId, ForgeDockDropZone zone, ForgeContext* ctx) noexcept {
    ForgeContext* c = ctx ? ctx : GetCurrentContext();
    if (!c || zone == ForgeDockDropZone::None) return;
    auto* n = FindDockNode(nodeId);
    if (!n) return;
    ForgeRect r = n->bounds;
    if (zone == ForgeDockDropZone::Left) r.w *= 0.5f;
    else if (zone == ForgeDockDropZone::Right) { r.x += r.w * 0.5f; r.w *= 0.5f; }
    else if (zone == ForgeDockDropZone::Top) r.h *= 0.5f;
    else if (zone == ForgeDockDropZone::Bottom) { r.y += r.h * 0.5f; r.h *= 0.5f; }

    ForgeDrawList& dl = c->GetDrawList();
    const ForgeColor& acc = c->GetTheme().accent;
    dl.AddRoundedRectWithBorder(r.Position(), r.Position() + r.Size(), 6.0f,
                                ScaleAlpha(acc, 0.20f).ToRGBA8(), 1.5f, ScaleAlpha(acc, 0.75f).ToRGBA8());
}

uint32_t DockWindowAt(std::string_view windowName, uint32_t targetNodeId, ForgeDockDropZone zone,
                      float splitRatio, ForgeContext* ctx) noexcept {
    if (targetNodeId == 0 || zone == ForgeDockDropZone::None) return 0;

    // Prevent self-splitting a leaf node that already only holds this window.
    if (DockLeafHasOnlyWindow(targetNodeId, windowName)) {
        return targetNodeId;
    }

    // Undock from previous node and collapse empty splits BEFORE re-docking
    // so repeated drags never accumulate irreversible nested splits.
    const uint32_t prevNodeId = GetWindowDockNode(windowName, ctx);
    if (prevNodeId != 0) {
        if (prevNodeId == targetNodeId && zone == ForgeDockDropZone::Center) {
            return targetNodeId;
        }
        ForgeVec2 targetCenter{};
        bool haveCenter = false;
        if (const auto* tn = FindDockNode(targetNodeId)) {
            targetCenter = ForgeVec2(tn->bounds.x + tn->bounds.w * 0.5f, tn->bounds.y + tn->bounds.h * 0.5f);
            haveCenter = true;
        }
        UndockWindow(windowName, ctx);
        CollapseEmptyDockNodes(g_ActiveDockSpaceId, ctx);
        if (!FindDockNode(targetNodeId)) {
            if (haveCenter) {
                targetNodeId = DockFindLeafAt(g_ActiveDockSpaceId, targetCenter, nullptr);
            }
            if (targetNodeId == 0) {
                targetNodeId = g_ActiveDockSpaceId;
            }
            if (targetNodeId == 0 || !FindDockNode(targetNodeId)) {
                return 0;
            }
        }
    }

    if (zone == ForgeDockDropZone::Center) {
        DockBuilderDockWindow(windowName, targetNodeId, ctx);
        if (g_ActiveDockSpaceId != 0) {
            if (auto* root = FindDockNode(g_ActiveDockSpaceId)) RecomputeDockBounds(root, root->bounds);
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
        // Move any existing windows on targetNodeId into the surviving opposite child
        // so they remain visible alongside the newly docked window.
        const uint32_t targetChild = (dir == ForgeSplitDir::Right || dir == ForgeSplitDir::Down) ? outOpp : outDir;
        const uint32_t otherChild  = (targetChild == outDir) ? outOpp : outDir;
        for (size_t i = 0; i < g_DockWindowCount; ++i) {
            if (g_DockWindows[i].nodeId == targetNodeId) {
                g_DockWindows[i].nodeId = otherChild;
            }
        }
        DockBuilderDockWindow(windowName, targetChild, ctx);
        if (g_ActiveDockSpaceId != 0) {
            if (auto* root = FindDockNode(g_ActiveDockSpaceId)) RecomputeDockBounds(root, root->bounds);
        }
        return targetChild;
    }
    return 0;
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
        // Reassign any windows on childA to parent node so parent becomes the surviving leaf.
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

void DrawDockCompass(uint32_t nodeId, ForgeDockDropZone activeZone, ForgeContext* ctx) noexcept {
    ForgeContext* c = ctx ? ctx : GetCurrentContext();
    if (!c) return;
    auto* n = FindDockNode(nodeId);
    if (!n) return;

    DrawDockDropPreview(nodeId, activeZone, c);

    ForgeDrawList& dl = c->GetDrawList();
    const ForgeTheme& theme = c->GetTheme();
    DockCompassBtn btns[5];
    GetDockCompassBtns(n->bounds, btns);
    for (int i = 0; i < 5; ++i) {
        const auto& b = btns[i];
        const ForgeVec2 pMin = b.rect.Position();
        const ForgeVec2 pMax = pMin + b.rect.Size();
        const bool hot = (b.zone == activeZone);
        const uint32_t bg = ScaleAlpha(hot ? theme.accent : theme.panelBg, hot ? 0.88f : 0.90f).ToRGBA8();
        const uint32_t bd = ScaleAlpha(hot ? theme.accentHover : theme.border, 0.95f).ToRGBA8();
        dl.AddRoundedRectWithBorder(pMin, pMax, 4.0f, bg, 1.0f, bd);
    }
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

    const float barH = 26.0f;
    const float tabW = std::min(160.0f, std::max(64.0f, (n->bounds.w - 8.0f) / static_cast<float>(count)));
    float tx = n->bounds.x + 4.0f;
    const float ty = n->bounds.y + 2.0f;
    bool undocked = false;
    const bool allowClose = (outClosedName != nullptr);

    static ForgeID s_TabDragId = FORGE_INVALID_ID;
    static ForgeVec2 s_TabDragOrigin{};

    dl.AddRect(ForgeVec2(n->bounds.x, n->bounds.y), ForgeVec2(n->bounds.x + n->bounds.w, n->bounds.y + barH),
               ScaleAlpha(theme.panelHeader, 0.90f).ToRGBA8());

    for (size_t ti = 0; ti < count; ++ti) {
        const auto& win = g_DockWindows[indices[ti]];
        const ForgeRect tabRect(tx, ty, tabW - 2.0f, barH - 4.0f);
        const ForgeRect closeRect(tabRect.x + tabRect.w - 18.0f, tabRect.y + 3.0f, 15.0f, tabRect.h - 6.0f);
        const ForgeID tabId = HashCombine(static_cast<uint64_t>(nodeId), HashString(win.name, 0x544142ULL));
        const bool isActive = (static_cast<int32_t>(ti) == activeIdx);
        const bool hovered = tabRect.Contains(input.mousePos);
        const bool closeHovered = allowClose && closeRect.Contains(input.mousePos);

        if (closeHovered && input.mousePressed[0]) {
            static char s_ClosedWinName[48] = {};
            CopyStringView(s_ClosedWinName, sizeof(s_ClosedWinName), win.name);
            if (outClosedName) *outClosedName = s_ClosedWinName;
            UndockWindow(s_ClosedWinName, c);
            CollapseEmptyDockNodes(g_ActiveDockSpaceId, c);
            s_TabDragId = FORGE_INVALID_ID;
            undocked = true;
            break;
        }
        if (hovered && input.mousePressed[0]) {
            activeIdx = static_cast<int32_t>(ti);
            s_TabDragId = tabId;
            s_TabDragOrigin = input.mousePos;
        }
        if (s_TabDragId == tabId) {
            if (input.mouseDown[0]) {
                const float dx = input.mousePos.x - s_TabDragOrigin.x;
                const float dy = input.mousePos.y - s_TabDragOrigin.y;
                if ((dx * dx + dy * dy) > 100.0f) { // > 10px drag threshold
                    static char s_UndockedWinName[48] = {};
                    CopyStringView(s_UndockedWinName, sizeof(s_UndockedWinName), win.name);
                    if (outUndockedName) *outUndockedName = s_UndockedWinName;
                    UndockWindow(s_UndockedWinName, c);
                    CollapseEmptyDockNodes(g_ActiveDockSpaceId, c);
                    s_TabDragId = FORGE_INVALID_ID;
                    undocked = true;
                    break;
                }
            } else {
                s_TabDragId = FORGE_INVALID_ID;
            }
        }

        const uint32_t bg = isActive ? theme.widgetActive.ToRGBA8()
                          : hovered  ? theme.widgetHover.ToRGBA8()
                                     : theme.widgetBase.ToRGBA8();
        dl.AddRoundedRectWithBorder(tabRect.Position(), tabRect.Position() + tabRect.Size(), 4.0f,
                                    bg, 1.0f, isActive ? theme.accent.ToRGBA8() : theme.border.ToRGBA8());
        const float textRightPad = allowClose ? 20.0f : 2.0f;
        dl.PushClipRect(ForgeVec4(tabRect.x + 2.0f, tabRect.y, tabRect.x + tabRect.w - textRightPad, tabRect.y + tabRect.h));
        font.AppendTextToDrawList(&dl, win.name,
                                  ForgeVec2(tabRect.x + 8.0f, CapCenterY(font, tabRect.y, tabRect.h, 11.5f)),
                                  11.5f, isActive ? theme.textPrimary.ToRGBA8() : theme.textMuted.ToRGBA8());
        dl.PopClipRect();
        if (allowClose) {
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
        tx += tabW;
    }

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
    g_DockWindowCount = 0;
    g_ActiveDockSpaceId = 0;
    g_PendingDockCompass = {};
}

struct SavedWindowRectEntry {
    char name[48] = {};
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
    char name[48] = {};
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
}

void DrawLayoutDebugOverlay(bool enabled, ForgeContext* ctx) {
    if (!enabled) return;
    ForgeContext* c = ctx ? ctx : GetCurrentContext();
    if (!c) return;

    const auto& storage = c->GetStorage();
    const auto& layout = storage.Layout();
    const size_t count = storage.Count();
    if (count == 0 || !layout.computedX || !layout.computedY || !layout.computedWidth || !layout.computedHeight) return;

    ForgeDrawList& dl = c->GetDrawList();
    ForgeFont_MSDF& font = c->GetActiveFont();
    const ForgeInputState& input = c->GetInput();
    const ForgeTheme& theme = c->GetTheme();

    const uint32_t boxCol = ForgeColor(theme.accent.r, theme.accent.g, theme.accent.b, 0.45f).ToRGBA8();
    const uint32_t hotFill = ForgeColor(theme.accent.r, theme.accent.g, theme.accent.b, 0.16f).ToRGBA8();
    const uint32_t hotBorder = theme.accentHover.ToRGBA8();

    size_t hoveredIdx = SIZE_MAX;
    for (size_t i = 0; i < count; ++i) {
        const float w = layout.computedWidth[i];
        const float h = layout.computedHeight[i];
        if (w <= 0.0f || h <= 0.0f) continue;
        const ForgeRect r(layout.computedX[i], layout.computedY[i], w, h);
        dl.AddBorder(r.Position(), r.Position() + r.Size(), 0.0f, 1.0f, boxCol);
        if (r.Contains(input.mousePos)) {
            hoveredIdx = i;
        }
    }

    if (hoveredIdx != SIZE_MAX) {
        const ForgeRect r(layout.computedX[hoveredIdx], layout.computedY[hoveredIdx],
                          layout.computedWidth[hoveredIdx], layout.computedHeight[hoveredIdx]);
        const ForgeID elemId = layout.ids ? layout.ids[hoveredIdx] : FORGE_INVALID_ID;
        dl.AddRoundedRectWithBorder(r.Position(), r.Position() + r.Size(), 0.0f, hotFill, 1.5f, hotBorder);

        char tip[128];
        std::snprintf(tip, sizeof(tip), "ID 0x%llX  |  %.0f,%.0f  %.0fx%.0f",
                      static_cast<unsigned long long>(elemId), r.x, r.y, r.w, r.h);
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
        char lineBuf[256];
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
            char name[48] = {};
            uint32_t nodeId = 0;
            if (sscanf(lineBuf + 4, "%47[^,],%u", name, &nodeId) == 2) {
                DockBuilderDockWindow(name, nodeId);
            }
        } else if (std::strncmp(lineBuf, "WinRect=", 8) == 0) {
            char name[48] = {};
            ForgeRect r{};
            if (sscanf(lineBuf + 8, "%47[^,],%f,%f,%f,%f", name, &r.x, &r.y, &r.w, &r.h) == 5) {
                RegisterWindowRect(name, r);
            }
        } else if (std::strncmp(lineBuf, "WinCollapsed=", 13) == 0) {
            char name[48] = {};
            int col = 0;
            float expH = 0.0f;
            if (sscanf(lineBuf + 13, "%47[^,],%d,%f", name, &col, &expH) == 3) {
                SetWindowCollapsed(name, col != 0, expH);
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

} // namespace forge
