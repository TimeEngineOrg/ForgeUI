#if defined(_MSC_VER) && !defined(_CRT_SECURE_NO_WARNINGS)
#define _CRT_SECURE_NO_WARNINGS
#endif
#include "ForgeUI/Widgets/ForgeEditorWidgets.h"
#include <algorithm>
#include <cstdio>
#include <cstring>

namespace forge {

namespace {

inline uint32_t HexRGBA(uint32_t rrggbbaa) noexcept {
    return ForgeColor::FromHex(rrggbbaa).ToRGBA8();
}

inline ForgeColor ScaleAlpha(const ForgeColor& c, float factor) noexcept {
    return ForgeColor(c.r, c.g, c.b, std::clamp(c.a * factor, 0.0f, 1.0f));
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
};

struct TableState {
    ForgeID id = FORGE_INVALID_ID;
    int32_t colCount = 0;
    int32_t curCol = -1;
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
ForgeID g_ActivePopupStack[MAX_OPEN_POPUPS];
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

    const ForgeVec2 pos = g_PopupStack[foundIdx].hasPos ? g_PopupStack[foundIdx].pos : input.mousePos;
    const float w = 200.0f;
    const float h = 140.0f;
    ForgeDrawList& dl = c->GetDrawList();
    ForgeVec2 pMin = pos;
    ForgeVec2 pMax = pos + ForgeVec2(w, h);
    dl.AddShadow(pMin + ForgeVec2(0.0f, 6.0f), pMax + ForgeVec2(0.0f, 6.0f), 8.0f, 16.0f, HexRGBA(0x000000B8));
    dl.AddRoundedRectGradient(pMin, pMax, 8.0f, HexRGBA(0x1B1816FC), HexRGBA(0x12100EFE));
    dl.AddBorderGradient(pMin, pMax, 8.0f, 1.0f, HexRGBA(0xFFF8EE30), HexRGBA(0xFFF8EE12));

    PushContainerLayout(pos.x + 8.0f, pos.y + 8.0f, w - 16.0f, 4.0f, false);
    if (g_ActivePopupDepth < MAX_OPEN_POPUPS) {
        g_ActivePopupStack[g_ActivePopupDepth++] = id;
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

void EndPopup(ForgeContext*) {
    if (g_ActivePopupDepth > 0) g_ActivePopupDepth--;
    PopContainerLayout();
}

void CloseCurrentPopup(ForgeContext*) noexcept {
    if (g_ActivePopupDepth > 0) {
        const ForgeID closeId = g_ActivePopupStack[g_ActivePopupDepth - 1];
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
    dl.AddShadow(pos + ForgeVec2(0.0f, 4.0f), pMax + ForgeVec2(0.0f, 4.0f), 6.0f, 12.0f, HexRGBA(0x000000A0));
    dl.AddRoundedRectGradient(pos, pMax, 6.0f, HexRGBA(0x1E1B18F8), HexRGBA(0x141210FA));
    dl.AddBorderGradient(pos, pMax, 6.0f, 1.0f, HexRGBA(0xFFF8EE2C), HexRGBA(0xFFF8EE10));
    font.AppendTextToDrawList(&dl, buf, ForgeVec2(pos.x + 8.0f, CapCenterY(font, pos.y, pMax.y - pos.y, 12.0f)),
                              12.0f, HexRGBA(0xF7F5F2FF));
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
        const float alpha = disabled ? 0.45f : 1.0f;
        dl.AddRoundedRect(bounds.Position(), bounds.Position() + bounds.Size(), 6.0f,
                          ScaleAlpha(ForgeColor::FromHex(hovered ? 0xFFFFFF22 : 0xFFFFFF12), alpha).ToRGBA8());
        if (texture != FORGE_INVALID_TEXTURE) {
            dl.AddTexturedQuad(bounds.Position() + ForgeVec2(2.0f, 2.0f),
                               bounds.Position() + bounds.Size() - ForgeVec2(2.0f, 2.0f),
                               uv0, uv1, texture, ScaleAlpha(ForgeColor(1.0f, 1.0f, 1.0f, 1.0f), alpha).ToRGBA8());
        }
        dl.AddBorder(bounds.Position(), bounds.Position() + bounds.Size(), 6.0f, 1.0f,
                     HexRGBA(hovered ? 0xE89434CC : 0xFFF8EE24));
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
        const float alpha = disabled ? 0.45f : 1.0f;
        const ForgeVec2 center(pos.x + r, pos.y + totalH * 0.5f);
        dl.AddCircle(center, r, ScaleAlpha(ForgeColor::FromHex(0xFFFFFF10), alpha).ToRGBA8());
        dl.AddBorder(center - ForgeVec2(r, r), center + ForgeVec2(r, r), r, 1.0f,
                     HexRGBA(active ? 0xE89434FF : (hovered ? 0xFFFFFF55 : 0xFFF8EE30)));
        if (active) {
            dl.AddCircle(center, r * 0.5f, ScaleAlpha(ForgeColor::FromHex(0xE89434FF), alpha).ToRGBA8());
        }
        font.AppendTextToDrawList(&dl, buf, ForgeVec2(pos.x + r * 2.0f + 10.0f, CapCenterY(font, pos.y, totalH, 13.0f)),
                                  13.0f, ScaleAlpha(ForgeColor::FromHex(0xF0F3F8FF), alpha).ToRGBA8());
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
        if (selected || hovered) {
            uint32_t bg = selected ? HexRGBA(0xE894343B) : HexRGBA(0xFFF8EE16);
            dl.AddRoundedRect(bounds.Position(), bounds.Position() + bounds.Size(), 5.0f, bg);
        }
        char buf[128];
        CopyStringView(buf, sizeof(buf), label);
        const float alpha = disabled ? 0.45f : 1.0f;
        uint32_t txtCol = ScaleAlpha(ForgeColor::FromHex(selected ? 0xFFFFFFFF : 0xDDD7CFFF), alpha).ToRGBA8();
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
        dl.AddBorder(bounds.Position(), bounds.Position() + bounds.Size(), 5.0f, 1.0f,
                     HexRGBA(hovered ? 0xFFFFFFFF : 0xFFF8EE36));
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
        const float alpha = disabled ? 0.45f : 1.0f;
        dl.AddRoundedRect(bounds.Position(), bounds.Position() + bounds.Size(), 6.0f,
                          ScaleAlpha(ForgeColor::FromHex(input.activeId == id ? 0xE8943426 : (hovered ? 0xFFF8EE1A : 0xFFF8EE10)), alpha).ToRGBA8());
        dl.AddBorder(bounds.Position(), bounds.Position() + bounds.Size(), 6.0f, 1.0f,
                     HexRGBA(input.activeId == id ? 0xE89434CC : 0xFFF8EE22));

        char valBuf[64];
        snprintf(valBuf, sizeof(valBuf), format ? format : "%.2f", *value);
        char lblBuf[128];
        CopyStringView(lblBuf, sizeof(lblBuf), label);
        const float textY = CapCenterY(font, bounds.y, bounds.h, 12.5f);
        font.AppendTextToDrawList(&dl, lblBuf, ForgeVec2(bounds.x + 10.0f, textY), 12.5f,
                                  ScaleAlpha(ForgeColor::FromHex(0xC9C2B8FF), alpha).ToRGBA8());
        const ForgeVec2 vs = font.MeasureText(valBuf, 12.5f);
        font.AppendTextToDrawList(&dl, valBuf, ForgeVec2(bounds.x + bounds.w - vs.x - 10.0f, textY), 12.5f,
                                  ScaleAlpha(ForgeColor::FromHex(0xFFFFFFFF), alpha).ToRGBA8());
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

        const uint32_t bg = (input.activeId == id) ? HexRGBA(0x2B241EFF) : (hovered ? HexRGBA(0x241F1BFF) : HexRGBA(0x181512FF));
        const uint32_t bd = (input.activeId == id) ? HexRGBA(0xE89434FF) : HexRGBA(0xFFF8EE24);
        dl.AddRoundedRectWithBorder(bounds.Position(), bounds.Position() + bounds.Size(), 5.0f, bg, 1.0f, bd);

        char valBuf[48];
        std::snprintf(valBuf, sizeof(valBuf), format ? format : "%.2f", values[i]);
        ForgeVec2 vs = font.MeasureText(valBuf, 12.0f);
        float ty = bounds.y + (bounds.h - vs.y) * 0.5f;
        font.AppendTextToDrawList(&dl, kAxes[i], ForgeVec2(bounds.x + 8.0f, ty), 11.5f, HexRGBA(0xE89434FF));
        font.AppendTextToDrawList(&dl, valBuf, ForgeVec2(bounds.x + bounds.w - vs.x - 8.0f, ty), 12.0f, HexRGBA(0xF7F5F2FF));
        c->PopID();
    }
    c->PopID();

    if (hasLabel) {
        ForgeVec2 ls = font.MeasureText(label.data(), 12.5f);
        float ly = rowPos.y + (h - ls.y) * 0.5f;
        font.AppendTextToDrawList(&dl, label.data(), ForgeVec2(rowPos.x + fieldsW + 10.0f, ly), 12.5f, HexRGBA(0xC9C2B8FF));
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
        dl.AddRoundedRect(box.Position(), box.Position() + box.Size(), 6.0f, ScaleAlpha(ForgeColor::FromHex(0x08070678), alpha).ToRGBA8());
        dl.AddBorder(box.Position(), box.Position() + box.Size(), 6.0f, 1.0f, HexRGBA(0xFFF8EE22));
        char valBuf[32];
        snprintf(valBuf, sizeof(valBuf), "%d", *value);
        font.AppendTextToDrawList(&dl, valBuf, ForgeVec2(box.x + 10.0f, CapCenterY(font, box.y, box.h, 13.0f)), 13.0f,
                                  ScaleAlpha(ForgeColor::FromHex(0xFFFFFFFF), alpha).ToRGBA8());
        dl.AddRoundedRect(minusRect.Position(), minusRect.Position() + minusRect.Size(), 5.0f, HexRGBA(0xFFFFFF16));
        dl.AddRoundedRect(plusRect.Position(), plusRect.Position() + plusRect.Size(), 5.0f, HexRGBA(0xFFFFFF16));
        font.AppendTextToDrawList(&dl, "-", ForgeVec2(minusRect.x + 9.0f, CapCenterY(font, minusRect.y, h, 14.0f)), 14.0f, HexRGBA(0xFFFFFFFF));
        font.AppendTextToDrawList(&dl, "+", ForgeVec2(plusRect.x + 7.0f, CapCenterY(font, plusRect.y, h, 14.0f)), 14.0f, HexRGBA(0xFFFFFFFF));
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
                                  13.0f, HexRGBA(0x9CA3AF88));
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
        dl.AddRoundedRect(bounds.Position(), bounds.Position() + bounds.Size(), 6.0f, HexRGBA(focused ? 0x110E0CBC : 0x08070678));
        dl.AddBorder(bounds.Position(), bounds.Position() + bounds.Size(), 6.0f, 1.0f, HexRGBA(focused ? 0xE89434FF : 0xFFF8EE22));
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
            font.AppendTextToDrawList(&dl, lineBuf, ForgeVec2(bounds.x + 8.0f, cy), 13.0f, HexRGBA(0xF7F5F2FF));
            cy += lineH;
            if (!nl) break;
            cur = nl + 1;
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

    dl.AddRoundedRect(bounds.Position(), bounds.Position() + bounds.Size(), 6.0f, HexRGBA(hovered || *open ? 0xFFF8EE1C : 0xFFF8EE10));
    dl.AddBorder(bounds.Position(), bounds.Position() + bounds.Size(), 6.0f, 1.0f, HexRGBA(*open ? 0xE89434FF : 0xFFF8EE26));
    char buf[128];
    CopyStringView(buf, sizeof(buf), previewValue);
    font.AppendTextToDrawList(&dl, buf, ForgeVec2(bounds.x + 10.0f, CapCenterY(font, bounds.y, h, 13.0f)), 13.0f, HexRGBA(0xF7F5F2FF));
    DrawChevron(dl, ForgeVec2(bounds.x + bounds.w - 14.0f, bounds.y + h * 0.5f), 7.0f, *open ? 2 : 1, HexRGBA(0xADA59BFF));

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
    dl.AddRoundedRect(pos, pos + ForgeVec2(w, 34.0f), 8.0f, HexRGBA(0xFFFFFF0B));
    dl.AddBorder(pos, pos + ForgeVec2(w, 34.0f), 8.0f, 1.0f, HexRGBA(0xFFFFFF18));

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
    if (active) {
        dl.AddRoundedRect(tabRect.Position(), tabRect.Position() + tabRect.Size(), 6.0f, HexRGBA(0xFFFFFF2A));
        dl.AddBorder(tabRect.Position(), tabRect.Position() + tabRect.Size(), 6.0f, 1.0f, HexRGBA(0xFFFFFF38));
    } else if (hovered) {
        dl.AddRoundedRect(tabRect.Position(), tabRect.Position() + tabRect.Size(), 6.0f, HexRGBA(0xFFFFFF10));
    }
    font.AppendTextToDrawList(&dl, buf, ForgeVec2(tabRect.x + 12.0f, CapCenterY(font, tabRect.y, tabRect.h, 12.0f)),
                              12.0f, HexRGBA(active ? 0xFFFFFFFF : 0xA6B0C2FF));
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
    dl.AddRoundedRect(pos, pos + ForgeVec2(w, 26.0f), 4.0f, HexRGBA(0xFFFFFF0D));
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
    if (hovered || isOpen) {
        dl.AddRoundedRect(bounds.Position(), bounds.Position() + bounds.Size(), 4.0f, HexRGBA(isOpen ? 0xE894343B : 0xFFF8EE16));
    }
    font.AppendTextToDrawList(&dl, buf, ForgeVec2(bounds.x + 8.0f, CapCenterY(font, bounds.y, bounds.h, 12.5f)),
                              12.5f, HexRGBA(enabled ? 0xF0F3F8FF : 0x80808088));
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
    if (hovered) dl.AddRoundedRect(bounds.Position(), bounds.Position() + bounds.Size(), 4.0f, HexRGBA(0xFFF8EE18));
    char buf[96];
    CopyStringView(buf, sizeof(buf), label);
    font.AppendTextToDrawList(&dl, buf, ForgeVec2(bounds.x + 10.0f, CapCenterY(font, bounds.y, h, 12.5f)),
                              12.5f, HexRGBA(enabled ? 0xF0F3F8FF : 0x80808088));
    if (!shortcut.empty()) {
        char scBuf[32];
        CopyStringView(scBuf, sizeof(scBuf), shortcut);
        const ForgeVec2 scs = font.MeasureText(scBuf, 11.5f);
        font.AppendTextToDrawList(&dl, scBuf, ForgeVec2(bounds.x + bounds.w - scs.x - 10.0f, CapCenterY(font, bounds.y, h, 11.5f)),
                                  11.5f, HexRGBA(0x9CA3AFFF));
    }
    if (selected) {
        DrawCheckmark(dl, ForgeVec2(bounds.x + bounds.w - 22.0f, bounds.y + 5.0f), 14.0f, 1.6f, HexRGBA(0xF5B05AFF));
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
        if (hovered) dl.AddRoundedRect(bounds.Position(), bounds.Position() + bounds.Size(), 4.0f, HexRGBA(0xFFF8EE14));
        if (!isLeaf) {
            DrawChevron(dl, ForgeVec2(bounds.x + 10.0f, bounds.y + h * 0.5f), 6.5f, *state ? 1 : 0, HexRGBA(0xAEB6C4FF));
        }
        char buf[128];
        CopyStringView(buf, sizeof(buf), label);
        font.AppendTextToDrawList(&dl, buf, ForgeVec2(bounds.x + 22.0f, CapCenterY(font, bounds.y, h, 13.0f)),
                                  13.0f, HexRGBA(0xF0F3F8FF));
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
    return true;
}

void TableSetupColumn(std::string_view label, float initWidthOrWeight, ForgeContext*) {
    if (g_TableStackDepth == 0) return;
    auto& tbl = g_TableStack[g_TableStackDepth - 1];
    if (tbl.setupCount >= tbl.colCount) return;
    const int32_t i = tbl.setupCount++;
    CopyStringView(tbl.colNames[i], sizeof(tbl.colNames[i]), label);
    if (initWidthOrWeight > 0.0f) tbl.colWidths[i] = initWidthOrWeight;
}

void TableHeadersRow(ForgeContext* ctx) {
    ForgeContext* c = ctx ? ctx : GetCurrentContext();
    if (!c || g_TableStackDepth == 0) return;
    auto& tbl = g_TableStack[g_TableStackDepth - 1];
    ForgeDrawList& dl = c->GetDrawList();
    ForgeFont_MSDF& font = c->GetActiveFont();
    ForgeRect rowRect(tbl.startX, tbl.curY, tbl.totalW, 24.0f);
    if (!IsClippedOut(dl, rowRect)) {
        dl.AddRoundedRect(rowRect.Position(), rowRect.Position() + rowRect.Size(), 4.0f, HexRGBA(0xFFFFFF12));
        float cx = tbl.startX;
        for (int32_t i = 0; i < tbl.colCount; ++i) {
            font.AppendTextToDrawList(&dl, tbl.colNames[i],
                                      ForgeVec2(cx + 8.0f, CapCenterY(font, tbl.curY, 24.0f, 12.0f)),
                                      12.0f, HexRGBA(0xF5B05AFF));
            cx += tbl.colWidths[i];
        }
    }
    tbl.curY += 26.0f;
}

void TableNextRow(float minRowHeight, ForgeContext*) {
    if (g_TableStackDepth == 0) return;
    auto& tbl = g_TableStack[g_TableStackDepth - 1];
    if (tbl.curCol >= 0) tbl.curY += tbl.rowH + 2.0f;
    tbl.rowH = minRowHeight;
    tbl.curCol = -1;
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
uint32_t DockSpace(uint32_t id, const ForgeVec2& size, ForgeContext* ctx) {
    ForgeContext* c = ctx ? ctx : GetCurrentContext();
    if (!c) return 0;
    ForgeDockNodeInfo* root = AllocDockNode(id);
    if (!root) return 0;
    const float w = (size.x > 0.0f) ? size.x : c->RootWidth();
    const float h = (size.y > 0.0f) ? size.y : c->RootHeight();
    RecomputeDockBounds(root, ForgeRect(0.0f, 0.0f, w, h));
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
