#include "ForgeUI/Widgets/ForgeWidgets.h"
#include "ForgeUI/Widgets/ForgeEditorWidgets.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <algorithm>

namespace forge {

static bool IsHovered(const ForgeRect& rect, const ForgeVec2& mousePos) {
    return rect.Contains(mousePos);
}

static bool CanHover(const ForgeContext* c, const ForgeRect& rect) noexcept {
    return c && c->IsInputAllowedForCurrentWindow() && rect.Contains(c->GetInput().mousePos);
}

static bool IsClippedOut(const ForgeDrawList& drawList, const ForgeRect& bounds) {
    const ForgeVec4 clip = drawList.CurrentClipRect();
    return (bounds.x + bounds.w <= clip.x) ||
           (bounds.y + bounds.h <= clip.y) ||
           (bounds.x >= clip.z) ||
           (bounds.y >= clip.w);
}

static void DrawCheckmark(ForgeDrawList& drawList, ForgeVec2 boxMin, float boxSize, float thickness, uint32_t color) {
    ForgeVec2 p0(boxMin.x + boxSize * 0.23f, boxMin.y + boxSize * 0.53f);
    ForgeVec2 p1(boxMin.x + boxSize * 0.42f, boxMin.y + boxSize * 0.72f);
    ForgeVec2 p2(boxMin.x + boxSize * 0.78f, boxMin.y + boxSize * 0.30f);
    drawList.AddLine(p0, p1, thickness, color);
    drawList.AddLine(p1, p2, thickness, color);
}

static inline float CapCenterY(const ForgeFont_MSDF& font, float boxY, float boxH, float fontSize) noexcept {
    return std::round(boxY + boxH * 0.5f - font.GetCapCenterOffset(fontSize));
}

static inline ForgeColor ScaleAlpha(const ForgeColor& c, float factor) noexcept {
    return ForgeColor(c.r, c.g, c.b, std::clamp(c.a * factor, 0.0f, 1.0f));
}

static inline ForgeColor ContrastInk(const ForgeColor& bg) noexcept {
    const float lum = 0.2126f * bg.r + 0.7152f * bg.g + 0.0722f * bg.b;
    return (lum > 0.55f) ? ForgeColor(0.06f, 0.07f, 0.09f, 1.0f) : ForgeColor(0.98f, 0.99f, 1.0f, 1.0f);
}

static inline ForgeColor ThemeShadow(const ForgeTheme& theme, float alpha) noexcept {
    const float lum = 0.2126f * theme.background.r + 0.7152f * theme.background.g + 0.0722f * theme.background.b;
    return ForgeColor(0.0f, 0.0f, 0.0f, (lum > 0.5f) ? (alpha * 0.35f) : alpha);
}

static void DrawSkin(ForgeDrawList& drawList, const ForgeVec2& min, const ForgeVec2& max,
                     const ForgeNineSlice& skin, float alphaScale = 1.0f) noexcept {
    if (!skin.IsValid()) return;
    const uint32_t tint = ScaleAlpha(skin.tint, alphaScale).ToRGBA8();
    if (skin.HasBorders()) {
        drawList.AddNineSlice(min, max, skin.borderPx, skin.uvMin, skin.uvMax, skin.borderUV, skin.texture, tint);
    } else {
        drawList.AddTexturedQuad(min, max, skin.uvMin, skin.uvMax, skin.texture, tint);
    }
}

static ForgeButtonStyle ResolveButtonStyle(const ForgeButtonStyle& style, const ForgeTheme& theme) noexcept {
    const ForgeButtonStyle defaults{};
    ForgeButtonStyle r = (style == defaults) ? ForgeButtonStyle::FromTheme(theme) : style;
    if (!r.normalSkin.IsValid()) r.normalSkin = theme.buttonNormalSkin;
    if (!r.hoveredSkin.IsValid()) r.hoveredSkin = theme.buttonHoverSkin;
    if (!r.activeSkin.IsValid()) r.activeSkin = theme.buttonActiveSkin;
    if (!r.disabledSkin.IsValid()) r.disabledSkin = theme.buttonDisabledSkin;
    return r;
}

static ForgeSliderStyle ResolveSliderStyle(const ForgeSliderStyle& style, const ForgeTheme& theme) noexcept {
    const ForgeSliderStyle defaults{};
    ForgeSliderStyle r = (style == defaults) ? ForgeSliderStyle::FromTheme(theme) : style;
    if (!r.trackSkin.IsValid()) r.trackSkin = theme.sliderTrackSkin;
    if (!r.fillSkin.IsValid()) r.fillSkin = theme.sliderFillSkin;
    if (!r.thumbSkin.IsValid()) r.thumbSkin = theme.sliderThumbSkin;
    return r;
}

static ForgeCheckboxStyle ResolveCheckboxStyle(const ForgeCheckboxStyle& style, const ForgeTheme& theme) noexcept {
    const ForgeCheckboxStyle defaults{};
    ForgeCheckboxStyle r = (style == defaults) ? ForgeCheckboxStyle::FromTheme(theme) : style;
    if (!r.boxSkin.IsValid()) r.boxSkin = theme.checkboxBoxSkin;
    if (!r.hoverSkin.IsValid()) r.hoverSkin = theme.checkboxHoverSkin;
    if (!r.checkedSkin.IsValid()) r.checkedSkin = theme.checkboxCheckedSkin;
    return r;
}

static ForgeToggleSwitchStyle ResolveToggleSwitchStyle(const ForgeToggleSwitchStyle& style, const ForgeTheme& theme) noexcept {
    const ForgeToggleSwitchStyle defaults{};
    ForgeToggleSwitchStyle r = (style == defaults) ? ForgeToggleSwitchStyle::FromTheme(theme) : style;
    if (!r.trackOffSkin.IsValid()) r.trackOffSkin = theme.checkboxBoxSkin;
    if (!r.trackOnSkin.IsValid()) r.trackOnSkin = theme.checkboxCheckedSkin;
    if (!r.thumbSkin.IsValid()) r.thumbSkin = theme.sliderThumbSkin;
    return r;
}

static ForgeScrollbarStyle ResolveScrollbarStyle(const ForgeScrollbarStyle& style, const ForgeTheme& theme) noexcept {
    const ForgeScrollbarStyle defaults{};
    ForgeScrollbarStyle r = (style == defaults) ? ForgeScrollbarStyle::FromTheme(theme) : style;
    if (!r.trackSkin.IsValid()) r.trackSkin = theme.scrollbarTrackSkin;
    if (!r.thumbSkin.IsValid()) r.thumbSkin = theme.scrollbarThumbSkin;
    if (!r.thumbHoverSkin.IsValid()) r.thumbHoverSkin = theme.scrollbarThumbHoverSkin;
    return r;
}

static ForgeProgressBarStyle ResolveProgressBarStyle(const ForgeProgressBarStyle& style, const ForgeTheme& theme) noexcept {
    const ForgeProgressBarStyle defaults{};
    ForgeProgressBarStyle r = (style == defaults) ? ForgeProgressBarStyle::FromTheme(theme) : style;
    if (!r.trackSkin.IsValid()) r.trackSkin = theme.progressTrackSkin;
    if (!r.fillSkin.IsValid()) r.fillSkin = theme.progressFillSkin;
    return r;
}

static ForgePanelStyle ResolvePanelStyle(const ForgePanelStyle& style, const ForgeTheme& theme) noexcept {
    const ForgePanelStyle defaults{};
    ForgePanelStyle r = (style == defaults) ? ForgePanelStyle::FromTheme(theme) : style;
    if (!r.bgSkin.IsValid()) r.bgSkin = theme.panelBgSkin;
    return r;
}

static void DrawChevron(ForgeDrawList& drawList, ForgeVec2 center, float size, int dir, uint32_t color) {
    // dir: 0 = right (>), 1 = down (v), 2 = up (^)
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

static void FlushPendingPopup(ForgeContext* c);

struct AutoRowSlot {
    uint32_t vertStart = 0;
    float height = 0.0f;
};
static constexpr size_t FORGE_MAX_AUTO_ROW_SLOTS = 32;

struct WindowScrollEntry {
    ForgeID id = FORGE_INVALID_ID;
    float scrollY = 0.0f;
    float lastContentH = 0.0f;
    bool hadScrollbar = false;
};

struct WindowRuntimeState {
    ForgeID id = FORGE_INVALID_ID;
    ForgeRect bodyRect{};
    float startY = 0.0f;
    float padTop = 14.0f;
    float padBottom = 14.0f;
    float gap = 6.0f;
    ForgeScrollbarStyle sbStyle{};
    size_t poolIdx = 0;
    bool valid = false;
    bool wheelConsumed = false;
};

static constexpr size_t FORGE_MAX_WINDOW_SCROLL = 64;
static WindowScrollEntry g_WindowScrollPool[FORGE_MAX_WINDOW_SCROLL]{};
static size_t g_WindowScrollCount = 0;
static WindowRuntimeState g_WindowRuntimeStack[32]{};
static size_t g_WindowRuntimeDepth = 0;

static size_t FindOrAllocWindowScroll(ForgeID id) noexcept {
    if (id == FORGE_INVALID_ID) return FORGE_MAX_WINDOW_SCROLL;
    for (size_t i = 0; i < g_WindowScrollCount; ++i) {
        if (g_WindowScrollPool[i].id == id) return i;
    }
    if (g_WindowScrollCount < FORGE_MAX_WINDOW_SCROLL) {
        const size_t idx = g_WindowScrollCount++;
        g_WindowScrollPool[idx] = { id, 0.0f, 0.0f, false };
        return idx;
    }
    return FORGE_MAX_WINDOW_SCROLL;
}

struct ContainerLayoutState {
    float startX = 0.0f;
    float startY = 0.0f;
    float curX = 0.0f;
    float curY = 0.0f;
    float contentW = 0.0f;
    float contentH = 0.0f;
    float outerW = 0.0f;
    float outerH = 0.0f;
    bool widthConcrete = false;
    bool heightConcrete = false;
    float maxCrossUsed = 0.0f;
    float gap = 6.0f;
    bool isRow = false;
    ForgeAlignment alignment = ForgeAlignment::Start;
    ForgeRowFlags rowFlags = ForgeRowFlags::None;
    float lineStartY = 0.0f;
    float lineMaxH = 0.0f;
    uint32_t lineAutoSlotStart = 0;
    uint32_t autoSlotCount = 0;
    AutoRowSlot autoSlots[FORGE_MAX_AUTO_ROW_SLOTS]{};
    ContainerLayoutState* parent = nullptr;
};

struct CardHeightEntry {
    ForgeID id = FORGE_INVALID_ID;
    float lastH = 0.0f;
};

struct CardRuntimeFrame {
    ForgeID id = FORGE_INVALID_ID;
    ForgeVec2 slotPos{};
    float cardW = 0.0f;
    float pad = 12.0f;
    float initialH = 2.0f;
    uint32_t bgVertStart = 0;
    uint32_t bgVertEnd = 0;
    uint32_t layoutIndex = 0;
    bool usesSkin = false;
};

static constexpr size_t FORGE_MAX_CARDS = 64;
static CardHeightEntry g_CardHeightPool[FORGE_MAX_CARDS]{};
static size_t g_CardHeightCount = 0;
static CardRuntimeFrame g_CardRuntimeStack[32]{};
static size_t g_CardRuntimeDepth = 0;

static CardHeightEntry* FindOrAllocCardHeight(ForgeID id) noexcept {
    if (id == FORGE_INVALID_ID) return nullptr;
    for (size_t i = 0; i < g_CardHeightCount; ++i) {
        if (g_CardHeightPool[i].id == id) return &g_CardHeightPool[i];
    }
    if (g_CardHeightCount < FORGE_MAX_CARDS) {
        CardHeightEntry& e = g_CardHeightPool[g_CardHeightCount++];
        e = { id, 0.0f };
        return &e;
    }
    return nullptr;
}

static constexpr size_t FORGE_MAX_CONTAINER_DEPTH = 32;
static ContainerLayoutState g_ContainerStack[FORGE_MAX_CONTAINER_DEPTH];
static size_t g_ContainerStackDepth = 0;

static ForgeLabelPlacement g_LabelPlacementStack[FORGE_MAX_CONTAINER_DEPTH] = { ForgeLabelPlacement::Right };
static size_t g_LabelPlacementDepth = 0;

void SetDefaultLabelPlacement(ForgeLabelPlacement placement) noexcept {
    g_LabelPlacementStack[0] = placement;
}

ForgeLabelPlacement GetDefaultLabelPlacement() noexcept {
    return g_LabelPlacementStack[g_LabelPlacementDepth];
}

void PushLabelPlacement(ForgeLabelPlacement placement) noexcept {
    if (g_LabelPlacementDepth + 1 < FORGE_MAX_CONTAINER_DEPTH) {
        g_LabelPlacementStack[++g_LabelPlacementDepth] = placement;
    }
}

void PopLabelPlacement() noexcept {
    if (g_LabelPlacementDepth > 0) {
        g_LabelPlacementDepth--;
    }
}

void BeginDisabled(bool disabled, ForgeContext* ctx) noexcept {
    ForgeContext* c = ctx ? ctx : GetCurrentContext();
    if (c) c->BeginDisabled(disabled);
}

void EndDisabled(ForgeContext* ctx) noexcept {
    ForgeContext* c = ctx ? ctx : GetCurrentContext();
    if (c) c->EndDisabled();
}

bool IsDisabled(ForgeContext* ctx) noexcept {
    ForgeContext* c = ctx ? ctx : GetCurrentContext();
    return c ? c->IsDisabled() : false;
}

void PushFont(ForgeFontHandle font, ForgeContext* ctx) noexcept {
    ForgeContext* c = ctx ? ctx : GetCurrentContext();
    if (c) c->PushFont(font);
}

void PopFont(ForgeContext* ctx) noexcept {
    ForgeContext* c = ctx ? ctx : GetCurrentContext();
    if (c) c->PopFont();
}

ForgeFontHandle GetCurrentFont(ForgeContext* ctx) noexcept {
    ForgeContext* c = ctx ? ctx : GetCurrentContext();
    return c ? c->GetCurrentFont() : FORGE_DEFAULT_FONT;
}

void PushTheme(const ForgeTheme& theme, ForgeContext* ctx) noexcept {
    ForgeContext* c = ctx ? ctx : GetCurrentContext();
    if (c) c->PushTheme(theme);
}

void PopTheme(ForgeContext* ctx) noexcept {
    ForgeContext* c = ctx ? ctx : GetCurrentContext();
    if (c) c->PopTheme();
}

void PushScale(float localScale, ForgeContext* ctx) noexcept {
    ForgeContext* c = ctx ? ctx : GetCurrentContext();
    if (c) c->PushScale(localScale);
}

void PopScale(ForgeContext* ctx) noexcept {
    ForgeContext* c = ctx ? ctx : GetCurrentContext();
    if (c) c->PopScale();
}

float GetCurrentScale(ForgeContext* ctx) noexcept {
    ForgeContext* c = ctx ? ctx : GetCurrentContext();
    return c ? c->GetCurrentScale() : 1.0f;
}

void SetMouseCursor(ForgeMouseCursor cursor, ForgeContext* ctx) noexcept {
    ForgeContext* c = ctx ? ctx : GetCurrentContext();
    if (c) c->SetMouseCursor(cursor);
}

ForgeMouseCursor GetMouseCursor(ForgeContext* ctx) noexcept {
    ForgeContext* c = ctx ? ctx : GetCurrentContext();
    return c ? c->GetMouseCursor() : ForgeMouseCursor::Arrow;
}

bool IsItemHovered(ForgeContext* ctx) noexcept {
    ForgeContext* c = ctx ? ctx : GetCurrentContext();
    return c ? c->GetLastItem().hovered : false;
}

bool IsItemActive(ForgeContext* ctx) noexcept {
    ForgeContext* c = ctx ? ctx : GetCurrentContext();
    return c ? c->GetLastItem().active : false;
}

bool IsItemFocused(ForgeContext* ctx) noexcept {
    ForgeContext* c = ctx ? ctx : GetCurrentContext();
    return c ? c->GetLastItem().focused : false;
}

bool IsItemClicked(int32_t button, ForgeContext* ctx) noexcept {
    ForgeContext* c = ctx ? ctx : GetCurrentContext();
    if (!c || button < 0 || button >= 3) return false;
    return c->GetLastItem().clicked[button];
}

bool IsItemDeactivatedAfterEdit(ForgeContext* ctx) noexcept {
    ForgeContext* c = ctx ? ctx : GetCurrentContext();
    return c ? c->GetLastItem().deactivatedAfterEdit : false;
}

ForgeRect GetItemRect(ForgeContext* ctx) noexcept {
    ForgeContext* c = ctx ? ctx : GetCurrentContext();
    return c ? c->GetLastItem().bounds : ForgeRect{};
}

void SetKeyboardFocusHere(int32_t offset, ForgeContext* ctx) noexcept {
    ForgeContext* c = ctx ? ctx : GetCurrentContext();
    if (c) c->SetKeyboardFocusHere(offset);
}

bool IsItemNavFocused(ForgeContext* ctx) noexcept {
    ForgeContext* c = ctx ? ctx : GetCurrentContext();
    if (!c) return false;
    return c->IsNavActive() && c->GetLastItem().focused;
}

void DrawFocusRing(const ForgeRect& bounds, float cornerRadius, ForgeContext* ctx) noexcept {
    ForgeContext* c = ctx ? ctx : GetCurrentContext();
    if (!c) return;
    ForgeNavSystem::DrawFocusRing(c->GetDrawList(), bounds, cornerRadius, c->GetTheme());
}

float AnimateFloat(std::string_view id, float target, float speed, ForgeContext* ctx) noexcept {
    ForgeContext* c = ctx ? ctx : GetCurrentContext();
    if (!c) return target;
    return c->AnimateFloat(c->GetID(id), target, speed);
}

float SpringFloat(std::string_view id, float target, float stiffness, float damping, ForgeContext* ctx) noexcept {
    ForgeContext* c = ctx ? ctx : GetCurrentContext();
    if (!c) return target;
    return c->SpringFloat(c->GetID(id), target, stiffness, damping);
}

ForgeColor AnimateColor(std::string_view id, const ForgeColor& target, float speed, ForgeContext* ctx) noexcept {
    ForgeContext* c = ctx ? ctx : GetCurrentContext();
    if (!c) return target;
    return c->AnimateColor(c->GetID(id), target, speed);
}

static void ComputeLabeledBoxLayout(const ForgeVec2& slotPos, float totalW, float boxH,
                                    const ForgeVec2& labelSize, bool hasLabel,
                                    ForgeLabelPlacement placement,
                                    ForgeRect& outBox, ForgeVec2& outLabelPos,
                                    bool& outDrawLabel, float& outTotalH) {
    outDrawLabel = false;
    outTotalH = boxH;
    outLabelPos = slotPos;
    outBox = ForgeRect(slotPos.x, slotPos.y, totalW, boxH);

    if (!hasLabel || placement == ForgeLabelPlacement::None) {
        return;
    }

    if (placement == ForgeLabelPlacement::Above) {
        const float gapY = 3.0f;
        outLabelPos = ForgeVec2(slotPos.x, slotPos.y);
        outBox = ForgeRect(slotPos.x, slotPos.y + labelSize.y + gapY, totalW, boxH);
        outTotalH = labelSize.y + gapY + boxH;
        outDrawLabel = true;
    } else if (placement == ForgeLabelPlacement::Left) {
        if (totalW > 140.0f) {
            float reserve = (totalW >= 280.0f) ? std::max(118.0f, labelSize.x + 12.0f) : (labelSize.x + 10.0f);
            if (totalW - reserve >= 80.0f) {
                outLabelPos = ForgeVec2(slotPos.x, slotPos.y + (boxH - labelSize.y) * 0.5f);
                outBox = ForgeRect(slotPos.x + reserve, slotPos.y, totalW - reserve, boxH);
                outDrawLabel = true;
            }
        }
    } else {
        // Right (default, matches Dear ImGui)
        if (totalW > 140.0f) {
            float reserve = (totalW >= 280.0f) ? std::max(118.0f, labelSize.x + 12.0f) : (labelSize.x + 10.0f);
            if (totalW - reserve >= 80.0f) {
                float boxW = totalW - reserve;
                outBox = ForgeRect(slotPos.x, slotPos.y, boxW, boxH);
                outLabelPos = ForgeVec2(slotPos.x + boxW + 10.0f, slotPos.y + (boxH - labelSize.y) * 0.5f);
                outDrawLabel = true;
            }
        }
    }
}

static ContainerLayoutState* CurrentContainer() {
    if (g_ContainerStackDepth > 0) {
        return &g_ContainerStack[g_ContainerStackDepth - 1];
    }
    return nullptr;
}

static void FlushRowLineAutoSlots(ContainerLayoutState& state, uint32_t endVert, ForgeContext* ctx) noexcept {
    if (state.contentH > 0.0f || state.lineMaxH <= 0.0f || state.autoSlotCount <= state.lineAutoSlotStart) return;
    if (state.alignment != ForgeAlignment::Center && state.alignment != ForgeAlignment::End) return;
    ForgeContext* c = ctx ? ctx : GetCurrentContext();
    if (!c) return;
    ForgeDrawList& dl = c->GetDrawList();
    for (uint32_t i = state.lineAutoSlotStart; i < state.autoSlotCount; ++i) {
        const uint32_t vStart = state.autoSlots[i].vertStart;
        const uint32_t vEnd = (i + 1 < state.autoSlotCount) ? state.autoSlots[i + 1].vertStart : endVert;
        const float diff = state.lineMaxH - state.autoSlots[i].height;
        if (diff <= 0.0f || vEnd <= vStart) continue;
        const float dy = (state.alignment == ForgeAlignment::Center) ? (diff * 0.5f) : diff;
        dl.OffsetVertexPositions(vStart, vEnd, 0.0f, dy);
    }
    state.lineAutoSlotStart = state.autoSlotCount;
}

static float ClampRowWidth(const ContainerLayoutState* cont, float desiredW) noexcept {
    if (cont && cont->isRow && HasRowFlag(cont->rowFlags, ForgeRowFlags::Shrink) && cont->contentW > 0.0f) {
        const float remaining = std::max(0.0f, (cont->startX + cont->contentW) - cont->curX);
        if (desiredW > remaining) return remaining;
    }
    return desiredW;
}

static ForgeVec2 AllocateWidgetSlot(float elementWidth, float elementHeight) {
    ContainerLayoutState* cont = CurrentContainer();
    if (cont) {
        if (cont->isRow) {
            if (HasRowFlag(cont->rowFlags, ForgeRowFlags::Wrap) && cont->contentW > 0.0f &&
                cont->curX > cont->startX && (cont->curX + elementWidth > cont->startX + cont->contentW)) {
                if (ForgeContext* c = GetCurrentContext()) {
                    FlushRowLineAutoSlots(*cont, c->GetDrawList().GetVertexCount(), c);
                }
                const float lineH = (cont->contentH > 0.0f) ? cont->contentH : cont->lineMaxH;
                cont->curX = cont->startX;
                cont->lineStartY += lineH + cont->gap;
                cont->curY = cont->lineStartY;
                cont->lineMaxH = 0.0f;
            }
            ForgeVec2 pos(cont->curX, cont->lineStartY);
            if (cont->contentH > 0.0f) {
                if (cont->alignment == ForgeAlignment::Center) {
                    pos.y = cont->lineStartY + (cont->contentH - elementHeight) * 0.5f;
                } else if (cont->alignment == ForgeAlignment::End) {
                    pos.y = cont->lineStartY + (cont->contentH - elementHeight);
                }
            } else if ((cont->alignment == ForgeAlignment::Center || cont->alignment == ForgeAlignment::End) &&
                       cont->autoSlotCount < FORGE_MAX_AUTO_ROW_SLOTS) {
                if (ForgeContext* c = GetCurrentContext()) {
                    cont->autoSlots[cont->autoSlotCount++] = { c->GetDrawList().GetVertexCount(), elementHeight };
                }
            }
            cont->curX += elementWidth + cont->gap;
            if (elementHeight > cont->lineMaxH) cont->lineMaxH = elementHeight;
            if (elementHeight > cont->maxCrossUsed) cont->maxCrossUsed = elementHeight;
            return pos;
        } else {
            ForgeVec2 pos(cont->curX, cont->curY);
            if (cont->contentW > 0.0f) {
                if (cont->alignment == ForgeAlignment::Center) {
                    pos.x = cont->startX + (cont->contentW - elementWidth) * 0.5f;
                } else if (cont->alignment == ForgeAlignment::End) {
                    pos.x = cont->startX + (cont->contentW - elementWidth);
                }
            }
            cont->curY += elementHeight + cont->gap;
            if (elementWidth > cont->maxCrossUsed) cont->maxCrossUsed = elementWidth;
            return pos;
        }
    }
    return ForgeVec2(0.0f, 0.0f);
}

ForgeVec2 AllocateSlot(float width, float height, ForgeContext*) noexcept {
    return AllocateWidgetSlot(width, height);
}

float GetContentWidth(ForgeContext*) noexcept {
    ContainerLayoutState* cont = CurrentContainer();
    return cont ? cont->contentW : 240.0f;
}

void PushContainerLayout(float startX, float startY, float contentW, float gap, bool isRow) noexcept {
    if (g_ContainerStackDepth < FORGE_MAX_CONTAINER_DEPTH) {
        auto& state = g_ContainerStack[g_ContainerStackDepth++];
        state.startX = startX;
        state.startY = startY;
        state.curX = startX;
        state.curY = startY;
        state.contentW = contentW;
        state.contentH = 0.0f;
        state.widthConcrete = true;
        state.heightConcrete = false;
        state.maxCrossUsed = 0.0f;
        state.gap = gap;
        state.isRow = isRow;
        state.alignment = ForgeAlignment::Start;
        state.rowFlags = ForgeRowFlags::None;
        state.lineStartY = startY;
        state.lineMaxH = 0.0f;
        state.lineAutoSlotStart = 0;
        state.autoSlotCount = 0;
    }
}

void PopContainerLayout() noexcept {
    if (g_ContainerStackDepth > 0) {
        g_ContainerStackDepth--;
    }
}

void SetContainerAlignment(ForgeAlignment alignment, ForgeContext*) noexcept {
    ContainerLayoutState* cont = CurrentContainer();
    if (cont) {
        cont->alignment = alignment;
    }
}

void BeginAlign(ForgeAlignment alignment, float gap, ForgeContext*) noexcept {
    if (g_ContainerStackDepth >= FORGE_MAX_CONTAINER_DEPTH) return;
    ContainerLayoutState* parent = CurrentContainer();
    auto& state = g_ContainerStack[g_ContainerStackDepth++];
    if (parent) {
        state.startX = parent->startX;
        state.startY = parent->curY;
        state.curX = parent->startX;
        state.curY = parent->curY;
        state.contentW = parent->contentW;
        state.contentH = 0.0f;
        state.gap = (gap >= 0.0f) ? gap : parent->gap;
    } else {
        state.startX = 0.0f;
        state.startY = 0.0f;
        state.curX = 0.0f;
        state.curY = 0.0f;
        state.contentW = 0.0f;
        state.contentH = 0.0f;
        state.gap = (gap >= 0.0f) ? gap : 6.0f;
    }
    state.maxCrossUsed = 0.0f;
    state.isRow = false;
    state.alignment = alignment;
}

void EndAlign(ForgeContext*) noexcept {
    if (g_ContainerStackDepth == 0) return;
    ContainerLayoutState ended = g_ContainerStack[--g_ContainerStackDepth];
    ContainerLayoutState* parent = CurrentContainer();
    if (parent) {
        parent->curY = ended.curY;
    }
}

void BeginCenter(ForgeContext* ctx) noexcept {
    BeginAlign(ForgeAlignment::Center, -1.0f, ctx);
}

void EndCenter(ForgeContext* ctx) noexcept {
    EndAlign(ctx);
}

void BeginRow(float height, float gap, ForgeAlignment alignment, ForgeContext* ctx, ForgeRowFlags flags) noexcept {
    if (g_ContainerStackDepth >= FORGE_MAX_CONTAINER_DEPTH) return;
    ContainerLayoutState* parent = CurrentContainer();
    ForgeContext* c = ctx ? ctx : GetCurrentContext();
    const float rowW = (parent && parent->widthConcrete) ? parent->contentW : 0.0f;
    const bool rowWConcrete = (parent && parent->widthConcrete);
    if (c) {
        ForgeElementConfig config{};
        config.layout.width = rowWConcrete ? ForgeDimension::Px(rowW) : ForgeDimension::Fit();
        config.layout.height = (height > 0.0f) ? ForgeDimension::Px(height) : ForgeDimension::Fit();
        config.layout.direction = ForgeFlexDirection::Row;
        c->Begin(c->GetID("ForgeRow"), config);
    }
    auto& state = g_ContainerStack[g_ContainerStackDepth++];
    if (parent) {
        state.startX = parent->curX;
        state.startY = parent->curY;
        state.curX = parent->curX;
        state.curY = parent->curY;
        state.contentW = parent->contentW;
    } else {
        state.startX = 0.0f;
        state.startY = 0.0f;
        state.curX = 0.0f;
        state.curY = 0.0f;
        state.contentW = 0.0f;
    }
    state.contentH = height;
    state.widthConcrete = rowWConcrete;
    state.heightConcrete = (height > 0.0f);
    state.maxCrossUsed = 0.0f;
    state.gap = gap;
    state.isRow = true;
    state.alignment = alignment;
    state.rowFlags = flags;
    state.lineStartY = state.startY;
    state.lineMaxH = 0.0f;
    state.lineAutoSlotStart = 0;
    state.autoSlotCount = 0;
}

void EndRow(ForgeContext* ctx) noexcept {
    if (g_ContainerStackDepth == 0) return;
    ContainerLayoutState ended = g_ContainerStack[--g_ContainerStackDepth];
    if (ForgeContext* c = ctx ? ctx : GetCurrentContext()) {
        FlushRowLineAutoSlots(ended, c->GetDrawList().GetVertexCount(), c);
    }
    ContainerLayoutState* parent = CurrentContainer();
    if (parent) {
        const float lastLineH = (ended.contentH > 0.0f) ? ended.contentH : ended.lineMaxH;
        const float rowH = (ended.lineStartY - ended.startY) + lastLineH;
        parent->curY = ended.startY + rowH + parent->gap;
        parent->curX = parent->startX;
    }
    if (ForgeContext* c = ctx ? ctx : GetCurrentContext()) {
        c->End();
    }
}

bool ResolveRemainingRowWidth(const ContainerLayoutState* cont, float* out) noexcept {
    if (!cont || !cont->widthConcrete || !out) return false;
    if (cont->contentW <= 0.0f) {
        *out = 0.0f;
        return true;
    }
    if (cont->isRow) {
        *out = std::max(0.0f, (cont->startX + cont->contentW) - cont->curX);
    } else {
        *out = cont->contentW;
    }
    return true;
}

bool ResolveRemainingColHeight(const ContainerLayoutState* cont, float* out) noexcept {
    if (!cont || !cont->heightConcrete || !out) return false;
    if (cont->contentH <= 0.0f) {
        *out = 0.0f;
        return true;
    }

    if (!cont->isRow)
    {
        *out = std::max(0.0f,(cont->startY + cont->contentH) - cont->curY);
    } else {
        *out = cont->contentH;
    }
    return true;
}

float GetRemainingRowWidth(ForgeContext* ctx) noexcept {
    (void)ctx;
    ContainerLayoutState* cont = CurrentContainer();
    float out = 0.0f;
    if (!cont) return 240.0f;
    return ResolveRemainingRowWidth(cont, &out) ? out : 0.0f;
}

ForgeVec2 GetLayoutCursor() noexcept {
    ContainerLayoutState* cont = CurrentContainer();
    return cont ? ForgeVec2(cont->curX, cont->curY) : ForgeVec2(0.0f, 0.0f);
}

void SetLayoutCursor(const ForgeVec2& pos) noexcept {
    ContainerLayoutState* cont = CurrentContainer();
    if (cont) {
        cont->curX = pos.x;
        cont->curY = pos.y;
    }
}

bool BeginPanel(std::string_view title, const ForgeDimension& width, const ForgeDimension& height, const ForgePanelStyle& style, ForgeContext* ctx) {
    ForgeContext* c = ctx ? ctx : GetCurrentContext();
    if (!c) return false;

    const ForgePanelStyle resolved = ResolvePanelStyle(style, c->GetTheme());

    ContainerLayoutState* parent = CurrentContainer();
    float remainingW = 0.0f;
    float remainingH = 0.0f;
    const bool hasRemainingW = ResolveRemainingRowWidth(parent, &remainingW);
    const bool hasRemainingH = ResolveRemainingColHeight(parent, &remainingH);
    const bool resolvedWidthGrow = (width.mode == ForgeSizingMode::Grow && hasRemainingW);
    const bool resolvedHeightGrow = (height.mode == ForgeSizingMode::Grow && hasRemainingH);

    ForgeElementConfig config{};
    config.layout.width = resolvedWidthGrow ? ForgeDimension::Px(std::max(0.0f, remainingW)) : width;
    config.layout.height = resolvedHeightGrow ? ForgeDimension::Px(std::max(0.0f, remainingH)) : height;
    config.layout.padding = ForgeVec4(12.0f, 12.0f, 12.0f, 12.0f);
    config.layout.gap = c->GetTheme().itemSpacing;
    config.layout.direction = ForgeFlexDirection::Column;

    config.style.backgroundColor = resolved.bgColor;
    config.style.borderColor = resolved.borderColor;
    config.style.shadowColor = resolved.shadowColor;
    config.style.cornerRadius = ForgeVec4(resolved.cornerRadius, resolved.cornerRadius, resolved.cornerRadius, resolved.cornerRadius);
    config.style.borderWidth = resolved.borderWidth;
    config.style.shadowBlur = resolved.shadowBlur;

    c->Begin(title, config);

    if (g_ContainerStackDepth < FORGE_MAX_CONTAINER_DEPTH) {
        auto& state = g_ContainerStack[g_ContainerStackDepth++];
        state.startX = 12.0f;
        state.startY = 12.0f;
        state.curX = state.startX;
        state.curY = state.startY;
        state.parent = parent;
        state.outerW = (width.mode == ForgeSizingMode::Fixed) ? width.value
                     : (resolvedWidthGrow ? std::max(0.0f, remainingW) : 0.0f);
        state.outerH = (height.mode == ForgeSizingMode::Fixed) ? height.value
                     : (resolvedHeightGrow ? std::max(0.0f, remainingH) : 0.0f);
        if (width.mode == ForgeSizingMode::Fixed)
        {
            state.contentW = std::max(0.0f,width.value - 24.0f);
        }
        else if(width.mode == ForgeSizingMode::Grow)
        {
            state.contentW = hasRemainingW ? std::max(0.0f,remainingW - 24.0f) : 300.0f;
        }
        else 
        {
            state.contentW = 300.0f;
        }
        if (height.mode == ForgeSizingMode::Fixed)
        {
            state.contentH = std::max(0.0f,height.value - 24.0f);
        }
        else if(height.mode == ForgeSizingMode::Grow)
        {
            state.contentH = hasRemainingH ? std::max(0.0f,remainingH - 24.0f) : 0.0f;
        }
        else 
        {
            state.contentH = 0.0f;
        }
        state.maxCrossUsed = 0.0f;
        state.gap = c->GetTheme().itemSpacing;
        state.isRow = false;
        state.alignment = ForgeAlignment::Start;
        state.widthConcrete = (width.mode == ForgeSizingMode::Fixed) || resolvedWidthGrow;
        state.heightConcrete = (height.mode == ForgeSizingMode::Fixed) || resolvedHeightGrow;
    }

    return true;
}

void EndPanel(ForgeContext* ctx) {
    ForgeContext* c = ctx ? ctx : GetCurrentContext();
    if (c) {
        FlushPendingPopup(c);
        c->End();
    }
    if (g_ContainerStackDepth > 0) {
        const ContainerLayoutState ended = g_ContainerStack[--g_ContainerStackDepth];
        ContainerLayoutState* parent = ended.parent;
        if (parent) {
            float outerW = ended.outerW;
            float outerH = ended.outerH;
            if (outerW <= 0.0f && ended.maxCrossUsed > 0.0f) {
                outerW = ended.maxCrossUsed + 24.0f;
            }
            if (outerH <= 0.0f && ended.curY > ended.startY) {
                outerH = std::max(0.0f, (ended.curY - ended.startY) - ended.gap) + 24.0f;
            }
            if (parent->isRow) {
                if (outerW > 0.0f) {
                    parent->curX += outerW + parent->gap;
                }
                if (outerH > 0.0f && outerH > parent->lineMaxH) {
                    parent->lineMaxH = outerH;
                }
            } else if (outerH > 0.0f) {
                parent->curY += outerH + parent->gap;
                parent->curX = parent->startX;
            }
        }
    }
}

bool BeginCard(std::string_view idStr, const ForgeDimension& width, const ForgePanelStyle& style, float padding, ForgeContext* ctx) {
    ForgeContext* c = ctx ? ctx : GetCurrentContext();
    if (!c || g_CardRuntimeDepth >= 32 || g_ContainerStackDepth >= FORGE_MAX_CONTAINER_DEPTH) return false;

    const ForgeID id = c->GetID(idStr);
    const ForgeTheme& theme = c->GetTheme();
    const ForgePanelStyle resolved = ResolvePanelStyle(style, theme);
    const float uiScale = c->GetCurrentScale();
    const float pad = std::max(0.0f, padding * uiScale);

    ContainerLayoutState* parent = CurrentContainer();
    const float fallbackW = (parent && parent->contentW > 0.0f) ? parent->contentW : 240.0f * uiScale;
    float remainingW = 0.0f;
    const bool hasRemainingW = ResolveRemainingRowWidth(parent, &remainingW);
    const bool resolvedGrow = (width.mode == ForgeSizingMode::Grow && hasRemainingW);
    float cardW = (width.mode == ForgeSizingMode::Fixed) ? (width.value * uiScale)
                : (resolvedGrow ? std::max(0.0f, remainingW) : fallbackW);
    if (parent && parent->isRow) {
        cardW = ClampRowWidth(parent, cardW);
        if (HasRowFlag(parent->rowFlags, ForgeRowFlags::Wrap) && parent->contentW > 0.0f &&
            parent->curX > parent->startX && (parent->curX + cardW > parent->startX + parent->contentW)) {
            FlushRowLineAutoSlots(*parent, c->GetDrawList().GetVertexCount(), c);
            const float lineH = (parent->contentH > 0.0f) ? parent->contentH : parent->lineMaxH;
            parent->curX = parent->startX;
            parent->lineStartY += lineH + parent->gap;
            parent->curY = parent->lineStartY;
            parent->lineMaxH = 0.0f;
        }
    }

    ForgeVec2 slotPos(0.0f, 0.0f);
    if (parent) {
        slotPos = parent->isRow ? ForgeVec2(parent->curX, parent->lineStartY) : ForgeVec2(parent->curX, parent->curY);
        if (!parent->isRow && parent->contentW > 0.0f) {
            if (parent->alignment == ForgeAlignment::Center) {
                slotPos.x = parent->startX + (parent->contentW - cardW) * 0.5f;
            } else if (parent->alignment == ForgeAlignment::End) {
                slotPos.x = parent->startX + (parent->contentW - cardW);
            }
        }
    }

    CardHeightEntry* entry = FindOrAllocCardHeight(id);
    const bool usesSkin = resolved.bgSkin.IsValid();
    // SDF path starts at 2px (always single-quad, never band-split) so PatchRoundedBoxHeight expands cleanly on frame 1.
    const float initialH = usesSkin
        ? ((entry && entry->lastH > 0.0f) ? entry->lastH : std::max(4.0f, pad * 2.0f))
        : 2.0f;

    ForgeDrawList& dl = c->GetDrawList();
    const uint32_t bgVertStart = dl.GetVertexCount();
    const ForgeVec2 cMin = slotPos;
    const ForgeVec2 cMax(slotPos.x + cardW, slotPos.y + initialH);
    if (resolved.shadowBlur > 0.0f && resolved.shadowColor.a > 0.0f) {
        dl.AddShadow(cMin + ForgeVec2(0.0f, 4.0f), cMax + ForgeVec2(0.0f, 4.0f),
                     resolved.cornerRadius, resolved.shadowBlur, resolved.shadowColor.ToRGBA8());
    }
    if (usesSkin) {
        DrawSkin(dl, cMin, cMax, resolved.bgSkin);
    } else {
        dl.AddRoundedRectWithBorderGradient(cMin, cMax, resolved.cornerRadius,
                                            resolved.bgColor.ToRGBA8(), resolved.bgBottomColor.ToRGBA8(),
                                            resolved.borderWidth,
                                            resolved.borderColor.ToRGBA8(), resolved.borderBottomColor.ToRGBA8());
    }
    const uint32_t bgVertEnd = dl.GetVertexCount();

    ForgeElementConfig config{};
    config.layout.width = ForgeDimension::Px(cardW);
    config.layout.height = ForgeDimension::Fit();
    config.layout.padding = ForgeVec4(pad, pad, pad, pad);
    config.layout.gap = theme.itemSpacing;
    config.layout.direction = ForgeFlexDirection::Column;
    const uint32_t layoutIndex = c->Begin(id, config);
    g_CardRuntimeStack[g_CardRuntimeDepth++] = { id, slotPos, cardW, pad, initialH, bgVertStart, bgVertEnd, layoutIndex, usesSkin };
    PushContainerLayout(slotPos.x + pad, slotPos.y + pad, std::max(0.0f, cardW - pad * 2.0f), theme.itemSpacing, false);
    if (ContainerLayoutState* card = CurrentContainer()) {
        card->widthConcrete = true;
        card->heightConcrete = false;
    }
    return true;
}

float EndCard(float* outHeight, ForgeContext* ctx) {
    if (g_CardRuntimeDepth == 0) {
        if (outHeight) *outHeight = 0.0f;
        return 0.0f;
    }
    ForgeContext* c = ctx ? ctx : GetCurrentContext();
    const CardRuntimeFrame frame = g_CardRuntimeStack[--g_CardRuntimeDepth];

    float usedH = 0.0f;
    if (g_ContainerStackDepth > 0) {
        const ContainerLayoutState ended = g_ContainerStack[--g_ContainerStackDepth];
        if (ended.curY > ended.startY) {
            usedH = std::max(0.0f, (ended.curY - ended.startY) - ended.gap);
        }
    }
    const float cardH = std::max(frame.pad * 2.0f, usedH + frame.pad * 2.0f);

    if (c) {
        if (!frame.usesSkin) {
            const float deltaH = cardH - frame.initialH;
            if (std::fabs(deltaH) > 0.5f && frame.bgVertEnd > frame.bgVertStart) {
                c->GetDrawList().PatchRoundedBoxHeight(frame.bgVertStart, frame.bgVertEnd, deltaH);
            }
        }
        c->RecordLastItem(frame.id, ForgeRect(frame.slotPos.x, frame.slotPos.y, frame.cardW, cardH), false, false, false);
        c->GetStorage().SetHeight(frame.layoutIndex, cardH);
        c->End();
    }

    if (CardHeightEntry* entry = FindOrAllocCardHeight(frame.id)) {
        entry->lastH = cardH;
    }

    if (ContainerLayoutState* parent = CurrentContainer()) {
        if (parent->isRow) {
            parent->curX = frame.slotPos.x + frame.cardW + parent->gap;
            if (cardH > parent->lineMaxH) parent->lineMaxH = cardH;
            if (cardH > parent->maxCrossUsed) parent->maxCrossUsed = cardH;
        } else {
            parent->curY = frame.slotPos.y + cardH + parent->gap;
            parent->curX = parent->startX;
            if (frame.cardW > parent->maxCrossUsed) parent->maxCrossUsed = frame.cardW;
        }
    }

    if (outHeight) *outHeight = cardH;
    return cardH;
}

bool BeginWindow(std::string_view title, float* posX, float* posY, float* width, float* height, bool* open, const ForgePanelStyle& style, ForgeContext* ctx, ForgeWindowFlags flags) {
    ForgeContext* c = ctx ? ctx : GetCurrentContext();
    if (!c || !posX || !posY || !width || !height) return false;
    if (open && !(*open)) return false;

    const bool showTitleBar = !HasWindowFlag(flags, ForgeWindowFlags::NoTitleBar);
    const bool allowClose = showTitleBar && (open != nullptr) && !HasWindowFlag(flags, ForgeWindowFlags::NoClose);
    const bool allowCollapse = showTitleBar && !HasWindowFlag(flags, ForgeWindowFlags::NoCollapse);
    const bool allowResize = !HasWindowFlag(flags, ForgeWindowFlags::NoResize);

    ForgeID id = c->GetID(title);
    ForgeInputState& input = c->GetInput();
    ForgeDrawList& drawList = c->GetDrawList();
    ForgeFont_MSDF& font = c->GetFont();

    const ForgeTheme& winTheme = c->GetTheme();
    const float headerH = showTitleBar ? winTheme.windowHeaderHeight : 0.0f;
    const float minW = winTheme.windowMinWidth;
    const float minH = winTheme.windowMinHeight;
    const float edgeGrip = winTheme.windowEdgeGrip;
    const float cornerGrip = winTheme.windowCornerGrip;

    const ForgeID resizeLId  = HashCombine(id, 0x524553495A454CULL);
    const ForgeID resizeRId  = HashCombine(id, 0x524553495A4552ULL);
    const ForgeID resizeTId  = HashCombine(id, 0x524553495A4554ULL);
    const ForgeID resizeBId  = HashCombine(id, 0x524553495A4542ULL);
    const ForgeID resizeTLId = HashCombine(id, 0x524553495A45544CULL);
    const ForgeID resizeTRId = HashCombine(id, 0x524553495A455452ULL);
    const ForgeID resizeBLId = HashCombine(id, 0x524553495A45424CULL);
    const ForgeID resizeBRId = HashCombine(id, 0x524553495A4543ULL);
    const ForgeID closeBtnId = HashCombine(id, 0x57494E434C4F5345ULL);
    const ForgeID collapseBtnId = HashCombine(id, 0x57494E434F4C4C41ULL);

    bool isCollapsed = allowCollapse && IsWindowCollapsed(title, c);
    const float activeH = isCollapsed ? headerH : *height;

    auto computeHeaderBtnRects = [posX, posY, width, headerH, allowClose, allowCollapse](ForgeRect* outClose, ForgeRect* outCollapse) noexcept {
        float nextBtnX = *posX + *width - 30.0f;
        *outClose = {};
        *outCollapse = {};
        if (allowClose) {
            *outClose = ForgeRect(nextBtnX, *posY + (headerH - 22.0f) * 0.5f, 22.0f, 22.0f);
            nextBtnX -= 24.0f;
        }
        if (allowCollapse) {
            *outCollapse = ForgeRect(nextBtnX, *posY + (headerH - 22.0f) * 0.5f, 22.0f, 22.0f);
        }
    };

    ForgeRect tlRect(*posX - 2.0f, *posY - 2.0f, cornerGrip, cornerGrip);
    ForgeRect trRect(*posX + *width - cornerGrip + 2.0f, *posY - 2.0f, cornerGrip, cornerGrip);
    ForgeRect blRect(*posX - 2.0f, *posY + activeH - cornerGrip + 2.0f, cornerGrip, cornerGrip);
    ForgeRect brRect(*posX + *width - cornerGrip, *posY + activeH - cornerGrip, cornerGrip + 2.0f, cornerGrip + 2.0f);
    ForgeRect leftRect(*posX - 2.0f, *posY + cornerGrip - 2.0f, edgeGrip + 2.0f, std::max(0.0f, activeH - cornerGrip * 2.0f + 4.0f));
    ForgeRect rightRect(*posX + *width - edgeGrip, *posY + cornerGrip - 2.0f, edgeGrip + 2.0f, std::max(0.0f, activeH - cornerGrip * 2.0f + 4.0f));
    ForgeRect topRect(*posX + cornerGrip - 2.0f, *posY - 2.0f, std::max(0.0f, *width - cornerGrip * 2.0f + 4.0f), edgeGrip);
    ForgeRect bottomRect(*posX + cornerGrip - 2.0f, *posY + activeH - edgeGrip, std::max(0.0f, *width - cornerGrip * 2.0f + 4.0f), edgeGrip + 2.0f);
    ForgeRect closeRect{};
    ForgeRect collapseRect{};
    computeHeaderBtnRects(&closeRect, &collapseRect);
    ForgeRect headerRect(*posX, *posY, *width, headerH);

    static ForgeID s_WinDragId = FORGE_INVALID_ID;
    static ForgeVec2 s_WinDragOrigin{};

    const bool winInputAllowed = c->IsInputAllowedForWindow(id);
    if (winInputAllowed && input.activeId == FORGE_INVALID_ID && input.mousePressed[0]) {
        if (allowResize && !isCollapsed && brRect.Contains(input.mousePos)) input.activeId = resizeBRId;
        else if (allowResize && !isCollapsed && tlRect.Contains(input.mousePos)) input.activeId = resizeTLId;
        else if (allowResize && !isCollapsed && trRect.Contains(input.mousePos)) input.activeId = resizeTRId;
        else if (allowResize && !isCollapsed && blRect.Contains(input.mousePos)) input.activeId = resizeBLId;
        else if (allowResize && !isCollapsed && rightRect.Contains(input.mousePos)) input.activeId = resizeRId;
        else if (allowResize && !isCollapsed && leftRect.Contains(input.mousePos)) input.activeId = resizeLId;
        else if (allowResize && !isCollapsed && bottomRect.Contains(input.mousePos)) input.activeId = resizeBId;
        else if (allowResize && !isCollapsed && topRect.Contains(input.mousePos)) input.activeId = resizeTId;
        else if (allowClose && closeRect.Contains(input.mousePos)) input.activeId = closeBtnId;
        else if (allowCollapse && collapseRect.Contains(input.mousePos)) input.activeId = collapseBtnId;
        else if (showTitleBar && headerRect.Contains(input.mousePos)) {
            input.activeId = id;
            s_WinDragId = id;
            s_WinDragOrigin = input.mousePos;
        }
    }

    auto clampWindowSize = [c, posX, posY, width, height, minW, minH]() noexcept {
        const float vpW = c->RootWidth();
        const float vpH = c->RootHeight();
        const float maxW = (vpW > 0.0f && *posX < vpW - minW) ? (vpW - *posX) : std::max(minW, *width);
        const float maxH = (vpH > 0.0f && *posY < vpH - minH) ? (vpH - *posY) : std::max(minH, *height);
        *width = std::clamp(*width, minW, maxW);
        *height = std::clamp(*height, minH, maxH);
    };

    auto applyLeft = [&](float dx) noexcept {
        const float right = *posX + *width;
        const float nextW = std::max(minW, *width - dx);
        *posX = right - nextW;
        *width = nextW;
    };
    auto applyTop = [&](float dy) noexcept {
        const float bottom = *posY + *height;
        const float nextH = std::max(minH, *height - dy);
        *posY = bottom - nextH;
        *height = nextH;
    };

    bool cornerActive = false;
    bool winActive = false;
    if (input.activeId == closeBtnId) {
        if (!allowClose) {
            input.activeId = FORGE_INVALID_ID;
        } else if (!input.mouseDown[0]) {
            input.activeId = FORGE_INVALID_ID;
            if (closeRect.Contains(input.mousePos)) {
                *open = false;
                if (GetWindowDockNode(title, c) != 0) {
                    const uint32_t rootId = (c->GetActiveDockSpaceId() != 0) ? c->GetActiveDockSpaceId() : GetActiveDockSpaceId();
                    UndockWindow(title, c);
                    CollapseEmptyDockNodes(rootId, c);
                }
                return false;
            }
        } else {
            winActive = true;
        }
    } else if (input.activeId == collapseBtnId) {
        if (!allowCollapse) {
            input.activeId = FORGE_INVALID_ID;
        } else if (!input.mouseDown[0]) {
            input.activeId = FORGE_INVALID_ID;
            if (collapseRect.Contains(input.mousePos)) {
                if (!isCollapsed) {
                    SetWindowCollapsed(title, true, *height, c);
                    isCollapsed = true;
                } else {
                    const float savedH = GetWindowExpandedHeight(title, c);
                    if (savedH >= minH) *height = savedH;
                    SetWindowCollapsed(title, false, *height, c);
                    isCollapsed = false;
                }
            }
        } else {
            winActive = true;
        }
    } else if (input.activeId == id) {
        if (!showTitleBar) {
            s_WinDragId = FORGE_INVALID_ID;
            input.activeId = FORGE_INVALID_ID;
        } else {
        const uint32_t rootId = (c->GetActiveDockSpaceId() != 0) ? c->GetActiveDockSpaceId() : GetActiveDockSpaceId();
        const float dragThreshSq = winTheme.dockDragThreshold * winTheme.dockDragThreshold;
        auto resolveDropTarget = [&](uint32_t* outLeaf, ForgeDockDropZone* outZone, bool* outIsTabHeader,
                                     std::string_view* outFloatTarget, ForgeRect* outFloatBounds) noexcept {
            *outLeaf = 0;
            *outZone = ForgeDockDropZone::None;
            *outIsTabHeader = false;
            *outFloatTarget = {};
            *outFloatBounds = {};
            // Prefer hovered floating window target when another floating window is under cursor.
            if (FindFloatingWindowDropTarget(title, input.mousePos, outFloatTarget, outZone, outFloatBounds, c)) {
                const float floatHdrH = HasWindowFlag(GetDockWindowFlags(*outFloatTarget), ForgeWindowFlags::NoTitleBar)
                    ? 0.0f : winTheme.windowHeaderHeight;
                *outIsTabHeader = (*outZone == ForgeDockDropZone::Center) && (floatHdrH > 0.0f) &&
                                  (input.mousePos.y <= outFloatBounds->y + floatHdrH);
                if (*outZone != ForgeDockDropZone::None) return;
                // Keep floating target bounds visible so its compass overlay can render.
                return;
            }
            if (rootId != 0) {
                const uint32_t dropLeaf = DockFindLeafAt(rootId, input.mousePos, nullptr);
                if (dropLeaf != 0 && !DockLeafHasOnlyWindow(dropLeaf, title)) {
                    *outLeaf = dropLeaf;
                    *outZone = HitTestDockDropZone(dropLeaf, input.mousePos, c);
                    const ForgeRect leafRect = GetDockNodeRect(dropLeaf, c);
                    const char* leafNames[2]{};
                    const size_t leafWinCount = GetDockNodeWindows(dropLeaf, leafNames, 2);
                    const float hdrH = (leafWinCount >= 2)
                        ? winTheme.dockTabBarHeight
                        : ((leafWinCount == 1 && HasWindowFlag(GetDockWindowFlags(leafNames[0]), ForgeWindowFlags::NoTitleBar))
                            ? 0.0f : winTheme.windowHeaderHeight);
                    *outIsTabHeader = (*outZone == ForgeDockDropZone::Center) && (hdrH > 0.0f) &&
                                      (input.mousePos.y <= leafRect.y + hdrH);
                }
            }
        };
        if (input.mouseDown[0]) {
            *posX += input.mouseDelta.x;
            *posY += input.mouseDelta.y;
            if (s_WinDragId == id && GetWindowDockNode(title, c) != 0) {
                const float dx = input.mousePos.x - s_WinDragOrigin.x;
                const float dy = input.mousePos.y - s_WinDragOrigin.y;
                if ((dx * dx + dy * dy) > dragThreshSq) {
                    UndockWindow(title, c);
                    CollapseEmptyDockNodes(rootId, c);
                }
            }
            uint32_t dropLeaf = 0;
            ForgeDockDropZone dropZone = ForgeDockDropZone::None;
            bool isTabHeader = false;
            std::string_view floatTarget;
            ForgeRect floatBounds{};
            resolveDropTarget(&dropLeaf, &dropZone, &isTabHeader, &floatTarget, &floatBounds);
            if (!floatTarget.empty()) {
                QueueDockCompassOverlayForRect(rootId, floatBounds, dropZone, isTabHeader);
            } else if (dropLeaf != 0) {
                if (isTabHeader) {
                    QueueDockCompassOverlayForRect(rootId, GetDockNodeRect(dropLeaf, c), dropZone, true);
                } else {
                    QueueDockCompassOverlay(dropLeaf, dropZone);
                }
            }
        } else {
            uint32_t dropLeaf = 0;
            ForgeDockDropZone dropZone = ForgeDockDropZone::None;
            bool isTabHeader = false;
            std::string_view floatTarget;
            ForgeRect floatBounds{};
            resolveDropTarget(&dropLeaf, &dropZone, &isTabHeader, &floatTarget, &floatBounds);
            if (!floatTarget.empty() && dropZone != ForgeDockDropZone::None) {
                DockFloatingWindowOnto(title, floatTarget, dropZone, 0.5f, c);
            } else if (dropLeaf != 0 && dropZone != ForgeDockDropZone::None) {
                DockWindowAt(title, dropLeaf, dropZone, 0.5f, c);
            }
            s_WinDragId = FORGE_INVALID_ID;
            input.activeId = FORGE_INVALID_ID;
        }
        winActive = true;
        }
    } else if (input.activeId == resizeBRId) {
        if (allowResize && input.mouseDown[0]) {
            *width += input.mouseDelta.x;
            *height += input.mouseDelta.y;
            clampWindowSize();
            c->SetMouseCursor(ForgeMouseCursor::ResizeNWSE);
            cornerActive = true;
            winActive = true;
        } else {
            input.activeId = FORGE_INVALID_ID;
        }
    } else if (input.activeId == resizeTLId) {
        if (allowResize && input.mouseDown[0]) {
            applyLeft(input.mouseDelta.x);
            applyTop(input.mouseDelta.y);
            c->SetMouseCursor(ForgeMouseCursor::ResizeNWSE);
            winActive = true;
        } else {
            input.activeId = FORGE_INVALID_ID;
        }
    } else if (input.activeId == resizeTRId) {
        if (allowResize && input.mouseDown[0]) {
            *width += input.mouseDelta.x;
            applyTop(input.mouseDelta.y);
            clampWindowSize();
            c->SetMouseCursor(ForgeMouseCursor::ResizeNESW);
            winActive = true;
        } else {
            input.activeId = FORGE_INVALID_ID;
        }
    } else if (input.activeId == resizeBLId) {
        if (allowResize && input.mouseDown[0]) {
            applyLeft(input.mouseDelta.x);
            *height += input.mouseDelta.y;
            clampWindowSize();
            c->SetMouseCursor(ForgeMouseCursor::ResizeNESW);
            winActive = true;
        } else {
            input.activeId = FORGE_INVALID_ID;
        }
    } else if (input.activeId == resizeRId) {
        if (allowResize && input.mouseDown[0]) {
            *width += input.mouseDelta.x;
            clampWindowSize();
            c->SetMouseCursor(ForgeMouseCursor::ResizeEW);
            winActive = true;
        } else {
            input.activeId = FORGE_INVALID_ID;
        }
    } else if (input.activeId == resizeLId) {
        if (allowResize && input.mouseDown[0]) {
            applyLeft(input.mouseDelta.x);
            c->SetMouseCursor(ForgeMouseCursor::ResizeEW);
            winActive = true;
        } else {
            input.activeId = FORGE_INVALID_ID;
        }
    } else if (input.activeId == resizeBId) {
        if (allowResize && input.mouseDown[0]) {
            *height += input.mouseDelta.y;
            clampWindowSize();
            c->SetMouseCursor(ForgeMouseCursor::ResizeNS);
            winActive = true;
        } else {
            input.activeId = FORGE_INVALID_ID;
        }
    } else if (input.activeId == resizeTId) {
        if (allowResize && input.mouseDown[0]) {
            applyTop(input.mouseDelta.y);
            c->SetMouseCursor(ForgeMouseCursor::ResizeNS);
            winActive = true;
        } else {
            input.activeId = FORGE_INVALID_ID;
        }
    }

    const bool cornerHovered = (winInputAllowed && allowResize && !isCollapsed && input.activeId == FORGE_INVALID_ID && brRect.Contains(input.mousePos));
    const bool closeHovered = (winInputAllowed && allowClose && closeRect.Contains(input.mousePos));
    const bool collapseHovered = (winInputAllowed && allowCollapse && collapseRect.Contains(input.mousePos));
    if (winInputAllowed && allowResize && !isCollapsed && input.activeId == FORGE_INVALID_ID) {
        if (cornerHovered || tlRect.Contains(input.mousePos)) {
            c->SetMouseCursor(ForgeMouseCursor::ResizeNWSE);
        } else if (trRect.Contains(input.mousePos) || blRect.Contains(input.mousePos)) {
            c->SetMouseCursor(ForgeMouseCursor::ResizeNESW);
        } else if (rightRect.Contains(input.mousePos) || leftRect.Contains(input.mousePos)) {
            c->SetMouseCursor(ForgeMouseCursor::ResizeEW);
        } else if (bottomRect.Contains(input.mousePos) || topRect.Contains(input.mousePos)) {
            c->SetMouseCursor(ForgeMouseCursor::ResizeNS);
        }
    }

    // Recompute header controls after drag or resize for same-frame alignment.
    const float renderH = isCollapsed ? headerH : *height;
    headerRect = ForgeRect(*posX, *posY, *width, headerH);
    computeHeaderBtnRects(&closeRect, &collapseRect);

    const ForgePanelStyle resolved = ResolvePanelStyle(style, c->GetTheme());
    ForgeRect winRect(*posX, *posY, *width, renderH);
    const ForgeRect hitRect = (allowResize && !isCollapsed)
        ? ForgeRect(*posX - 2.0f, *posY - 2.0f, *width + 4.0f, renderH + 4.0f)
        : winRect;
    c->SubmitHoveredWindow(id, hitRect);
    c->RecordDebugRect(id, winRect);
    if (GetWindowDockNode(title, c) == 0 && input.activeId != id) {
        RegisterFloatingWindow(title, winRect, c);
    }
    ForgeVec2 winMin = winRect.Position();
    ForgeVec2 winMax = winMin + winRect.Size();

    drawList.AddShadow(winMin + ForgeVec2(0.0f, 6.0f), winMax + ForgeVec2(0.0f, 6.0f), resolved.cornerRadius, resolved.shadowBlur, resolved.shadowColor.ToRGBA8());
    if (resolved.bgSkin.IsValid()) {
        DrawSkin(drawList, winMin, winMax, resolved.bgSkin);
    } else {
        const ForgeColor& accent = c->GetTheme().accent;
        const uint32_t bdTop = winActive ? ForgeColor(accent.r, accent.g, accent.b, 0.80f).ToRGBA8() : resolved.borderColor.ToRGBA8();
        const uint32_t bdBot = winActive ? ForgeColor(accent.r, accent.g, accent.b, 0.35f).ToRGBA8() : resolved.borderBottomColor.ToRGBA8();
        drawList.AddRoundedRectWithBorderGradient(winMin, winMax, resolved.cornerRadius,
                                                  resolved.bgColor.ToRGBA8(), resolved.bgBottomColor.ToRGBA8(),
                                                  resolved.borderWidth, bdTop, bdBot);
        if (showTitleBar) {
            drawList.AddRoundedRectEx(headerRect.Position(), headerRect.Position() + headerRect.Size(), resolved.cornerRadius,
                                      isCollapsed ? FORGE_CORNER_ALL : FORGE_CORNER_TOP, resolved.headerColor.ToRGBA8());
            if (!isCollapsed) {
                drawList.AddRect(ForgeVec2(*posX + 1.0f, *posY + headerH - 1.0f), ForgeVec2(*posX + *width - 1.0f, *posY + headerH),
                                 ScaleAlpha(c->GetTheme().border, 0.65f).ToRGBA8());
            }
        }
    }

    // Bottom-right resize indicator (expanded and resizable only).
    if (allowResize && !isCollapsed) {
        const ForgeColor& gripBase = (cornerHovered || cornerActive) ? c->GetTheme().accentHover : c->GetTheme().textMuted;
        const uint32_t gripCol = ForgeColor(gripBase.r, gripBase.g, gripBase.b, (cornerHovered || cornerActive) ? 0.90f : 0.35f).ToRGBA8();
        drawList.AddLine(ForgeVec2(winMax.x - 10.0f, winMax.y - 3.0f), ForgeVec2(winMax.x - 3.0f, winMax.y - 10.0f), 1.25f, gripCol);
        drawList.AddLine(ForgeVec2(winMax.x - 6.0f, winMax.y - 3.0f), ForgeVec2(winMax.x - 3.0f, winMax.y - 6.0f), 1.25f, gripCol);
    }

    if (showTitleBar) {
        // Collapse toggle (minus when expanded, chevron down when collapsed).
        if (allowCollapse) {
            if (collapseHovered) {
                drawList.AddRoundedRect(collapseRect.Position(), collapseRect.Position() + collapseRect.Size(), 5.0f,
                                        c->GetTheme().widgetHover.ToRGBA8());
            }
            const ForgeVec2 mc(collapseRect.x + collapseRect.w * 0.5f, collapseRect.y + collapseRect.h * 0.5f);
            const uint32_t mCol = collapseHovered ? c->GetTheme().textPrimary.ToRGBA8() : c->GetTheme().textMuted.ToRGBA8();
            if (isCollapsed) {
                drawList.AddLine(mc + ForgeVec2(-4.0f, -2.0f), mc + ForgeVec2(0.0f, 2.5f), 1.4f, mCol);
                drawList.AddLine(mc + ForgeVec2(0.0f, 2.5f), mc + ForgeVec2(4.0f, -2.0f), 1.4f, mCol);
            } else {
                drawList.AddLine(mc + ForgeVec2(-4.5f, 0.0f), mc + ForgeVec2(4.5f, 0.0f), 1.4f, mCol);
            }
        }

        // Close button (shown only when open is non-null and NoClose is not set).
        if (allowClose) {
            if (closeHovered) {
                drawList.AddRoundedRect(closeRect.Position(), closeRect.Position() + closeRect.Size(), 5.0f,
                                        ForgeColor(c->GetTheme().error.r, c->GetTheme().error.g, c->GetTheme().error.b, 0.30f).ToRGBA8());
            }
            const ForgeVec2 cc(closeRect.x + closeRect.w * 0.5f, closeRect.y + closeRect.h * 0.5f);
            const float xr = 4.2f;
            const uint32_t xCol = closeHovered ? c->GetTheme().textPrimary.ToRGBA8() : c->GetTheme().textMuted.ToRGBA8();
            drawList.AddLine(cc + ForgeVec2(-xr, -xr), cc + ForgeVec2(xr, xr), 1.4f, xCol);
            drawList.AddLine(cc + ForgeVec2(xr, -xr), cc + ForgeVec2(-xr, xr), 1.4f, xCol);
        }

        const int btnCount = (allowClose ? 1 : 0) + (allowCollapse ? 1 : 0);
        const float rightReserve = (btnCount > 0) ? (10.0f + 24.0f * static_cast<float>(btnCount)) : 16.0f;
        const float titleClipW = std::max(0.0f, *width - 16.0f - rightReserve);
        drawList.PushClipRect(ForgeVec4(*posX + 12.0f, *posY, *posX + 16.0f + titleClipW, *posY + headerH));
        float titleY = CapCenterY(font, *posY, headerH, 13.5f);
        font.AppendTextToDrawList(&drawList, title.data(), ForgeVec2(*posX + 16.0f, titleY), 13.5f, c->GetTheme().textPrimary.ToRGBA8());
        drawList.PopClipRect();
    }

    if (isCollapsed) {
        return false;
    }

    const float padX = winTheme.windowPaddingX;
    const float padTop = winTheme.windowPaddingY;
    const float padBottom = winTheme.windowPaddingY;
    const float topInset = showTitleBar ? headerH : 1.0f;
    const ForgeRect bodyRect(*posX + 1.0f, *posY + topInset, std::max(0.0f, *width - 2.0f), std::max(0.0f, *height - topInset - 1.0f));
    const float bodyViewH = bodyRect.h;
    const ForgeScrollbarStyle sbStyle = ResolveScrollbarStyle(ForgeScrollbarStyle{}, c->GetTheme());
    const size_t scrollIdx = FindOrAllocWindowScroll(id);
    float winScrollY = 0.0f;
    float sbReserve = 0.0f;
    if (scrollIdx < FORGE_MAX_WINDOW_SCROLL) {
        WindowScrollEntry& entry = g_WindowScrollPool[scrollIdx];
        const float prevMaxScroll = std::max(0.0f, entry.lastContentH - bodyViewH);
        entry.scrollY = std::clamp(entry.scrollY, 0.0f, prevMaxScroll);
        winScrollY = entry.scrollY;
        if (sbStyle.mode != ForgeScrollbarMode::Hidden &&
            (sbStyle.mode == ForgeScrollbarMode::AlwaysShow || entry.hadScrollbar) &&
            sbStyle.width > 0.0f) {
            sbReserve = sbStyle.width + 2.0f;
        }
    }

    ForgeElementConfig config{};
    config.layout.width = ForgeDimension::Px(*width);
    config.layout.height = ForgeDimension::Px(*height - headerH);
    config.layout.padding = ForgeVec4(padX, padTop, padX + sbReserve, padBottom);
    config.layout.gap = c->GetTheme().itemSpacing;
    config.layout.direction = ForgeFlexDirection::Column;

    c->Begin(title, config);

    const float startY = *posY + headerH + padTop - winScrollY;
    if (g_ContainerStackDepth < FORGE_MAX_CONTAINER_DEPTH) {
        auto& state = g_ContainerStack[g_ContainerStackDepth++];
        state.startX = *posX + padX;
        state.startY = startY;
        state.curX = state.startX;
        state.curY = state.startY;
        state.contentW = std::max(0.0f, *width - padX * 2.0f - sbReserve);
        state.contentH = std::max(0.0f, *height - headerH - padTop - padBottom);
        state.widthConcrete = true;
        state.heightConcrete = true;
        state.maxCrossUsed = 0.0f;
        state.gap = c->GetTheme().itemSpacing;
        state.isRow = false;
        state.alignment = ForgeAlignment::Start;
    }

    if (g_WindowRuntimeDepth < 32) {
        WindowRuntimeState& ws = g_WindowRuntimeStack[g_WindowRuntimeDepth++];
        ws.id = id;
        ws.bodyRect = bodyRect;
        ws.startY = startY;
        ws.padTop = padTop;
        ws.padBottom = padBottom;
        ws.gap = c->GetTheme().itemSpacing;
        ws.sbStyle = sbStyle;
        ws.poolIdx = scrollIdx;
        ws.valid = (scrollIdx < FORGE_MAX_WINDOW_SCROLL);
        ws.wheelConsumed = false;
    }

    c->BeginInputWindow(id);
    drawList.PushClipRect(ForgeVec4(bodyRect.x, bodyRect.y, bodyRect.x + bodyRect.w, bodyRect.y + bodyRect.h));
    return true;
}

void EndWindow(ForgeContext* ctx) {
    ForgeContext* c = ctx ? ctx : GetCurrentContext();
    float usedH = 0.0f;
    if (g_ContainerStackDepth > 0 && g_WindowRuntimeDepth > 0) {
        usedH = g_ContainerStack[g_ContainerStackDepth - 1].curY - g_WindowRuntimeStack[g_WindowRuntimeDepth - 1].startY;
    }

    if (c) {
        c->GetDrawList().PopClipRect();
    }
    EndPanel(ctx);

    if (g_WindowRuntimeDepth == 0) {
        if (c) c->EndInputWindow();
        return;
    }
    const WindowRuntimeState ws = g_WindowRuntimeStack[--g_WindowRuntimeDepth];
    if (!c || !ws.valid || ws.poolIdx >= FORGE_MAX_WINDOW_SCROLL) {
        if (c) c->EndInputWindow();
        return;
    }

    WindowScrollEntry& entry = g_WindowScrollPool[ws.poolIdx];
    const float bodyViewH = ws.bodyRect.h;
    const float trimmedUsed = (usedH > 0.0f) ? std::max(0.0f, usedH - ws.gap) : 0.0f;
    const float contentH = ws.padTop + trimmedUsed + ws.padBottom;
    entry.lastContentH = contentH;

    const float maxScroll = std::max(0.0f, contentH - bodyViewH);
    ForgeInputState& input = c->GetInput();
    const bool allowWinInput = c->IsInputAllowedForCurrentWindow();
    if (!ws.wheelConsumed && allowWinInput && input.scrollDelta.y != 0.0f &&
        input.activeId == FORGE_INVALID_ID && ws.bodyRect.Contains(input.mousePos)) {
        // GLFW convention: wheel down produces negative yoffset.
        entry.scrollY -= input.scrollDelta.y * c->GetTheme().scrollWheelStep;
        input.scrollDelta.y = 0.0f;
    }
    entry.scrollY = (maxScroll > 0.0f) ? std::clamp(entry.scrollY, 0.0f, maxScroll) : 0.0f;

    const bool showBar = (ws.sbStyle.mode == ForgeScrollbarMode::AlwaysShow) ||
                         (ws.sbStyle.mode == ForgeScrollbarMode::AutoHide && maxScroll > 0.5f);
    entry.hadScrollbar = (ws.sbStyle.mode == ForgeScrollbarMode::AutoHide && maxScroll > 0.5f);

    if (!showBar || ws.sbStyle.width <= 0.0f || bodyViewH <= 12.0f) {
        c->EndInputWindow();
        return;
    }

    // Reserve 6px on the right for the window resize grip.
    const float trackX = ws.bodyRect.x + ws.bodyRect.w - ws.sbStyle.width - 6.0f;
    const float trackY = ws.bodyRect.y + 4.0f;
    const float trackH = std::max(1.0f, bodyViewH - 8.0f);
    const ForgeRect trackRect(trackX, trackY, ws.sbStyle.width, trackH);

    const float ratio = (contentH > 0.0f) ? std::clamp(bodyViewH / contentH, 0.0f, 1.0f) : 1.0f;
    const float thumbH = std::max(std::min(ws.sbStyle.minThumbSize, trackH), std::min(trackH, trackH * ratio));
    const float scrollFrac = (maxScroll > 0.0f) ? (entry.scrollY / maxScroll) : 0.0f;
    const float trackTravel = std::max(0.0f, trackH - thumbH);
    const float thumbY = trackY + scrollFrac * trackTravel;
    const ForgeRect thumbRect(trackX, thumbY, ws.sbStyle.width, thumbH);

    const ForgeID sbId = HashCombine(ws.id, 0x57494E5343524F4Cull);
    const bool thumbHovered = (input.activeId == sbId || (allowWinInput && input.activeId == FORGE_INVALID_ID)) && IsHovered(thumbRect, input.mousePos);
    const bool trackHovered = (allowWinInput && input.activeId == FORGE_INVALID_ID) && IsHovered(trackRect, input.mousePos);

    if (allowWinInput && input.activeId == FORGE_INVALID_ID && input.mousePressed[0]) {
        if (thumbHovered) {
            input.activeId = sbId;
        } else if (trackHovered && maxScroll > 0.0f && trackTravel > 0.0f) {
            const float targetFrac = std::clamp((input.mousePos.y - trackY - thumbH * 0.5f) / trackTravel, 0.0f, 1.0f);
            entry.scrollY = targetFrac * maxScroll;
            input.activeId = sbId;
        }
    }
    if (input.activeId == sbId) {
        if (input.mouseDown[0]) {
            if (maxScroll > 0.0f && trackTravel > 0.0f) {
                entry.scrollY = std::clamp(entry.scrollY + (input.mouseDelta.y / trackTravel) * maxScroll, 0.0f, maxScroll);
            }
        } else {
            input.activeId = FORGE_INVALID_ID;
        }
    }
    c->EndInputWindow();

    ForgeDrawList& drawList = c->GetDrawList();
    if (ws.sbStyle.trackSkin.IsValid()) {
        DrawSkin(drawList, trackRect.Position(), trackRect.Position() + trackRect.Size(), ws.sbStyle.trackSkin);
    } else {
        drawList.AddRoundedRect(trackRect.Position(), trackRect.Position() + trackRect.Size(), ws.sbStyle.rounding, ws.sbStyle.trackColor.ToRGBA8());
    }

    const float finalFrac = (maxScroll > 0.0f) ? (entry.scrollY / maxScroll) : 0.0f;
    const ForgeRect drawThumbRect(trackX, trackY + finalFrac * trackTravel, ws.sbStyle.width, thumbH);
    const bool isActive = (input.activeId == sbId);
    const ForgeNineSlice& thumbSkin = ((thumbHovered || isActive) && ws.sbStyle.thumbHoverSkin.IsValid())
        ? ws.sbStyle.thumbHoverSkin : ws.sbStyle.thumbSkin;
    if (thumbSkin.IsValid()) {
        DrawSkin(drawList, drawThumbRect.Position(), drawThumbRect.Position() + drawThumbRect.Size(), thumbSkin);
    } else {
        const ForgeColor col = isActive ? ws.sbStyle.thumbActiveColor
                             : (thumbHovered ? ws.sbStyle.thumbHoverColor : ws.sbStyle.thumbColor);
        drawList.AddRoundedRect(drawThumbRect.Position(), drawThumbRect.Position() + drawThumbRect.Size(), ws.sbStyle.rounding, col.ToRGBA8());
    }
}

bool BeginRetainedPanel(std::string_view title, const ForgeDimension& width, const ForgeDimension& height,
                        const ForgeID* signalIds, size_t signalCount,
                        const ForgePanelStyle& style, ForgeContext* ctx) {
    ForgeContext* c = ctx ? ctx : GetCurrentContext();
    if (!c) return false;

    const ForgeID panelId = c->GetID(title);
    uint64_t key = 14695981039346656037ull;
    auto mix = [&](uint64_t v) noexcept {
        key ^= v;
        key *= 1099511628211ull;
    };

    mix(panelId);
    mix(c->GetThemeVersion());
    if (signalIds && signalCount > 0) {
        for (size_t i = 0; i < signalCount; ++i) {
            mix(c->GetSignals().GetVersion(signalIds[i]));
        }
    }
    uint32_t wBits = 0, hBits = 0, rwBits = 0, rhBits = 0;
    std::memcpy(&wBits, &width.value, sizeof(uint32_t));
    std::memcpy(&hBits, &height.value, sizeof(uint32_t));
    const float rw = c->RootWidth();
    const float rh = c->RootHeight();
    std::memcpy(&rwBits, &rw, sizeof(uint32_t));
    std::memcpy(&rhBits, &rh, sizeof(uint32_t));
    mix((static_cast<uint64_t>(wBits) << 32) | hBits);
    mix((static_cast<uint64_t>(rwBits) << 32) | rhBits);
    if (c->GetInput().HasFrameActivity()) {
        mix(c->FrameIndex());
    }

    const ForgeVec2 cursorOrigin = GetLayoutCursor();
    if (!c->GetDrawCache().BeginRegion(panelId, key, c->GetDrawList(), c->FrameIndex(), cursorOrigin)) {
        return false;
    }

    return BeginPanel(title, width, height, style, c);
}

void EndRetainedPanel(ForgeContext* ctx) {
    ForgeContext* c = ctx ? ctx : GetCurrentContext();
    if (!c) return;
    EndPanel(c);
    c->GetDrawCache().EndRegion(c->GetDrawList());
}

bool Button(std::string_view label, const ForgeDimension& width, const ForgeDimension& height, const ForgeButtonStyle& style, ForgeContext* ctx) {
    ForgeContext* c = ctx ? ctx : GetCurrentContext();
    if (!c) return false;

    ForgeInputState& input = c->GetInput();
    ForgeDrawList& drawList = c->GetDrawList();
    ForgeFont_MSDF& font = c->GetFont();

    const float uiScale = c->GetCurrentScale();
    const float fontSizeScaled = style.fontSize * uiScale;
    const float padXScaled = style.paddingX * uiScale;

    ContainerLayoutState* cont = CurrentContainer();
    ForgeVec2 textSize(0.0f, 0.0f);
    bool measuredText = false;
    float elementWidth = 0.0f;
    if (width.mode == ForgeSizingMode::Fixed) {
        elementWidth = width.value * uiScale;
    } else if (width.mode == ForgeSizingMode::Grow && cont) {
        elementWidth = cont->contentW;
    } else {
        textSize = font.MeasureText(label.data(), fontSizeScaled);
        measuredText = true;
        elementWidth = textSize.x + padXScaled * 2.0f;
    }
    elementWidth = ClampRowWidth(cont, elementWidth);
    float elementHeight = (height.mode == ForgeSizingMode::Fixed) ? (height.value * uiScale) : (30.0f * uiScale);

    ForgeVec2 pos = AllocateWidgetSlot(elementWidth, elementHeight);
    ForgeRect bounds(pos.x, pos.y, elementWidth, elementHeight);

    const bool clippedOut = IsClippedOut(drawList, bounds);
    if (clippedOut && input.activeId == FORGE_INVALID_ID) {
        return false;
    }

    ForgeID id = c->GetID(label);
    const bool disabled = c->IsDisabled();
    bool hovered = !clippedOut && !disabled && CanHover(c, bounds);
    bool clicked = false;
    bool rightClicked = false;
    bool midClicked = false;

    if (!disabled) {
        c->ConsumeKeyboardFocusRequest(id);
        if (hovered) {
            input.hotId = id;
            if (input.mousePressed[0]) {
                input.activeId = id;
            }
            rightClicked = input.mousePressed[1];
            midClicked = input.mousePressed[2];
        }

        if (input.activeId == id) {
            if (input.mouseReleased[0]) {
                if (hovered) {
                    clicked = true;
                }
                input.activeId = FORGE_INVALID_ID;
            }
        }
        if (input.focusedId == id && (input.navConfirm || input.keyEnter)) {
            clicked = true;
        }
    }

    c->RecordLastItem(id, bounds, hovered, input.activeId == id, input.focusedId == id,
                      false, clicked, rightClicked, midClicked, true);

    if (clippedOut) {
        return clicked;
    }

    ForgeElementConfig config{};
    config.layout.width = ForgeDimension::Px(elementWidth);
    config.layout.height = ForgeDimension::Px(elementHeight);
    c->Element(id, config);

    if (!measuredText) {
        textSize = font.MeasureText(label.data(), fontSizeScaled);
    }

    const ForgeButtonStyle resolved = ResolveButtonStyle(style, c->GetTheme());
    const float cornerScaled = resolved.cornerRadius * uiScale;
    ForgeColor bg = resolved.normalBg;
    const ForgeNineSlice* skin = &resolved.normalSkin;
    if (disabled) {
        if (resolved.disabledSkin.IsValid()) skin = &resolved.disabledSkin;
    } else {
        if (input.activeId == id) {
            bg = resolved.activeBg;
            if (resolved.activeSkin.IsValid()) skin = &resolved.activeSkin;
        } else if (hovered) {
            bg = resolved.hoveredBg;
            if (resolved.hoveredSkin.IsValid()) skin = &resolved.hoveredSkin;
        }
    }
    const float alphaScale = disabled ? 0.45f : 1.0f;
    bg = ScaleAlpha(bg, alphaScale);

    if (skin->IsValid()) {
        DrawSkin(drawList, bounds.Position(), bounds.Position() + bounds.Size(), *skin, alphaScale);
    } else {
        ForgeColor bgBot = ScaleAlpha(bg, 0.58f);
        if (resolved.borderWidth > 0.0f) {
            ForgeColor rimTop = ScaleAlpha(resolved.borderColor, alphaScale);
            ForgeColor rimBot = ScaleAlpha(rimTop, 0.42f);
            drawList.AddRoundedRectWithBorderGradient(bounds.Position(), bounds.Position() + bounds.Size(), resolved.cornerRadius,
                                                      bg.ToRGBA8(), bgBot.ToRGBA8(), resolved.borderWidth, rimTop.ToRGBA8(), rimBot.ToRGBA8());
        } else {
            drawList.AddRoundedRectGradient(bounds.Position(), bounds.Position() + bounds.Size(), resolved.cornerRadius, bg.ToRGBA8(), bgBot.ToRGBA8());
        }
    }

    float textX = bounds.x + (bounds.w - textSize.x) * 0.5f;
    if (resolved.contentAlign == ForgeButtonContentAlign::Left) {
        textX = bounds.x + padXScaled;
    } else if (resolved.contentAlign == ForgeButtonContentAlign::Right) {
        textX = bounds.x + bounds.w - textSize.x - padXScaled;
    }
    float textY = CapCenterY(font, bounds.y, bounds.h, fontSizeScaled);
    font.AppendTextToDrawList(&drawList, label.data(), ForgeVec2(textX, textY), fontSizeScaled,
                              ScaleAlpha(resolved.textColor, alphaScale).ToRGBA8());
    c->MaybeDrawFocusRing(bounds, cornerScaled, input.focusedId == id);

    return clicked;
}

void Label(std::string_view text, float fontSize, const ForgeColor& color, ForgeContext* ctx) {
    ForgeContext* c = ctx ? ctx : GetCurrentContext();
    if (!c) return;

    ForgeDrawList& drawList = c->GetDrawList();
    ForgeFont_MSDF& font = c->GetFont();
    const float scaledFontSize = fontSize * c->GetCurrentScale();

    ForgeVec2 textSize = font.MeasureText(text.data(), scaledFontSize);

    ForgeElementConfig config{};
    config.layout.width = ForgeDimension::Px(textSize.x);
    config.layout.height = ForgeDimension::Px(textSize.y);

    c->Element(text, config);

    ForgeVec2 pos = AllocateWidgetSlot(textSize.x, textSize.y);
    ForgeRect bounds(pos.x, pos.y, textSize.x, textSize.y);
    if (!IsClippedOut(drawList, bounds)) {
        const ForgeColor finalColor = c->IsDisabled() ? ScaleAlpha(color, 0.45f) : color;
        font.AppendTextToDrawList(&drawList, text.data(), pos, scaledFontSize, finalColor.ToRGBA8());
    }
    c->RecordLastItem(c->GetID(text), bounds, IsHovered(bounds, c->GetInput().mousePos), false, false);
}

void TextWrapped(std::string_view text, float maxWidth, float fontSize, const ForgeColor& color, ForgeContext* ctx) {
    ForgeContext* c = ctx ? ctx : GetCurrentContext();
    if (!c || text.empty()) return;

    ForgeDrawList& drawList = c->GetDrawList();
    ForgeFont_MSDF& font = c->GetFont();
    ContainerLayoutState* cont = CurrentContainer();

    float wrapW = maxWidth;
    if (wrapW <= 0.0f) {
        wrapW = cont ? cont->contentW : 240.0f;
    }

    const float baseLineH = font.MeasureText("Ay", fontSize).y;
    const float lineHeight = (baseLineH > 0.0f) ? (baseLineH * 1.15f) : (fontSize * 1.25f);
    const uint32_t colRGBA = (c->IsDisabled() ? ScaleAlpha(color, 0.45f) : color).ToRGBA8();

    char lineBuf[512];
    size_t lineLen = 0;
    size_t posIdx = 0;
    float totalH = 0.0f;
    float startX = cont ? cont->curX : 0.0f;
    float startY = cont ? cont->curY : 0.0f;
    bool emittedAny = false;

    auto flushLine = [&]() {
        lineBuf[lineLen] = '\0';
        ForgeVec2 pos = AllocateWidgetSlot(wrapW, lineHeight);
        if (!emittedAny) {
            startX = pos.x;
            startY = pos.y;
            emittedAny = true;
        }
        ForgeRect lineBounds(pos.x, pos.y, wrapW, lineHeight);
        if (lineLen > 0 && !IsClippedOut(drawList, lineBounds)) {
            font.AppendTextToDrawList(&drawList, lineBuf, pos, fontSize, colRGBA);
        }
        totalH += lineHeight + (cont ? cont->gap : 0.0f);
        lineLen = 0;
    };

    while (posIdx < text.size()) {
        if (text[posIdx] == '\n') {
            flushLine();
            posIdx++;
            continue;
        }

        size_t wordStart = posIdx;
        while (posIdx < text.size() && text[posIdx] != ' ' && text[posIdx] != '\n') {
            posIdx++;
        }
        const size_t wordLen = posIdx - wordStart;
        const bool hasTrailingSpace = (posIdx < text.size() && text[posIdx] == ' ');

        if (wordLen > 0) {
            const size_t needSpace = (lineLen > 0) ? 1 : 0;
            const size_t copyLen = std::min(wordLen, sizeof(lineBuf) - 1);
            if (lineLen + needSpace + copyLen < sizeof(lineBuf)) {
                char probeBuf[512];
                size_t probeLen = lineLen;
                if (probeLen > 0) {
                    std::memcpy(probeBuf, lineBuf, lineLen);
                }
                if (needSpace) {
                    probeBuf[probeLen++] = ' ';
                }
                std::memcpy(probeBuf + probeLen, text.data() + wordStart, copyLen);
                probeLen += copyLen;
                probeBuf[probeLen] = '\0';

                ForgeVec2 measured = font.MeasureText(probeBuf, fontSize);
                if (lineLen > 0 && measured.x > wrapW) {
                    flushLine();
                    std::memcpy(lineBuf, text.data() + wordStart, copyLen);
                    lineLen = copyLen;
                } else {
                    std::memcpy(lineBuf, probeBuf, probeLen);
                    lineLen = probeLen;
                }
            } else if (lineLen > 0) {
                flushLine();
                std::memcpy(lineBuf, text.data() + wordStart, copyLen);
                lineLen = copyLen;
            }
        }

        if (hasTrailingSpace) {
            posIdx++;
        }
    }

    if (lineLen > 0 || !emittedAny) {
        flushLine();
    }

    const float contentH = (totalH > 0.0f && cont) ? (totalH - cont->gap) : totalH;
    ForgeElementConfig config{};
    config.layout.width = ForgeDimension::Px(wrapW);
    config.layout.height = ForgeDimension::Px(contentH);
    c->Element(text, config);
    ForgeRect bounds(startX, startY, wrapW, contentH);
    c->RecordLastItem(c->GetID(text), bounds, IsHovered(bounds, c->GetInput().mousePos), false, false);
}

bool SliderFloat(std::string_view label, float* value, float min, float max, const ForgeDimension& width, const ForgeSliderStyle& style, ForgeContext* ctx) {
    ForgeContext* c = ctx ? ctx : GetCurrentContext();
    if (!c || !value) return false;

    ForgeID id = c->GetID(label);
    ForgeInputState& input = c->GetInput();
    ForgeDrawList& drawList = c->GetDrawList();
    ForgeFont_MSDF& font = c->GetActiveFont();
    const bool disabled = c->IsDisabled();

    const float sScale = c->GetCurrentScale();
    ContainerLayoutState* cont = CurrentContainer();
    float fallbackW = cont ? cont->contentW : 200.0f * sScale;
    float w = (width.mode == ForgeSizingMode::Fixed) ? width.value * sScale : fallbackW;
    w = ClampRowWidth(cont, w);
    float h = style.height * sScale;

    ForgeElementConfig config{};
    config.layout.width = ForgeDimension::Px(w);
    config.layout.height = ForgeDimension::Px(h);

    c->Element(label, config);

    ForgeVec2 pos = AllocateWidgetSlot(w, h);
    ForgeRect bounds(pos.x, pos.y, w, h);

    bool hovered = !disabled && CanHover(c, bounds);
    bool changed = false;
    bool deactivatedAfterEdit = false;

    static ForgeID s_SliderEditId = FORGE_INVALID_ID;
    static char s_SliderEditBuf[32] = {};

    if (!disabled && input.mousePressed[0] && hovered && input.keyCtrl) {
        s_SliderEditId = id;
        input.focusedId = id;
        input.activeId = FORGE_INVALID_ID;
        std::snprintf(s_SliderEditBuf, sizeof(s_SliderEditBuf), "%.2f", *value);
    }

    if (!disabled && s_SliderEditId == id) {
        if (input.focusedId != id || input.keyEscape) {
            s_SliderEditId = FORGE_INVALID_ID;
            if (input.focusedId == id) input.focusedId = FORGE_INVALID_ID;
        } else {
            size_t len = std::strlen(s_SliderEditBuf);
            if (input.keyBackspace && len > 0) {
                s_SliderEditBuf[len - 1] = '\0';
            }
            for (uint8_t i = 0; i < input.textInputLength; ++i) {
                const char ch = input.textInputBuffer[i];
                const bool allowed = (ch >= '0' && ch <= '9') || ch == '.' || ch == '-' || ch == '+';
                if (allowed && len + 1 < sizeof(s_SliderEditBuf)) {
                    s_SliderEditBuf[len++] = ch;
                    s_SliderEditBuf[len] = '\0';
                }
            }
            if (input.keyEnter) {
                char* endPtr = nullptr;
                const float parsed = std::strtof(s_SliderEditBuf, &endPtr);
                if (endPtr && endPtr != s_SliderEditBuf) {
                    const float clamped = std::clamp(parsed, min, max);
                    if (clamped != *value) {
                        *value = clamped;
                        changed = true;
                    }
                }
                s_SliderEditId = FORGE_INVALID_ID;
                input.focusedId = FORGE_INVALID_ID;
                deactivatedAfterEdit = true;
            } else if (input.mousePressed[0] && !hovered) {
                s_SliderEditId = FORGE_INVALID_ID;
                input.focusedId = FORGE_INVALID_ID;
                deactivatedAfterEdit = true;
            }
        }
        c->RecordLastItem(id, bounds, hovered, s_SliderEditId == id, input.focusedId == id,
                          deactivatedAfterEdit, hovered && input.mousePressed[0],
                          hovered && input.mousePressed[1], hovered && input.mousePressed[2], true);
        if (s_SliderEditId == id) {
            const ForgeTheme& theme = c->GetTheme();
            drawList.AddRoundedRectWithBorder(bounds.Position(), bounds.Position() + bounds.Size(), 6.0f,
                                              ForgeColor(theme.background.r, theme.background.g, theme.background.b, 0.92f).ToRGBA8(),
                                              1.5f, theme.accent.ToRGBA8());
            const ForgeVec2 tPos(bounds.x + 10.0f, CapCenterY(font, bounds.y, bounds.h, 13.0f));
            font.AppendTextToDrawList(&drawList, s_SliderEditBuf, tPos, 13.0f, theme.textPrimary.ToRGBA8());
            const float cx = tPos.x + font.MeasureText(s_SliderEditBuf, 13.0f).x + 1.0f;
            drawList.AddRect(ForgeVec2(cx, bounds.y + 6.0f), ForgeVec2(cx + 1.5f, bounds.y + bounds.h - 6.0f), theme.accent.ToRGBA8());
            return changed;
        }
    }

    if (!disabled) {
        c->ConsumeKeyboardFocusRequest(id);
        if (input.mousePressed[0] && hovered && !input.keyCtrl) {
            input.activeId = id;
        }

        if (input.activeId == id) {
            if (input.mouseDown[0]) {
                float norm = (bounds.w > 0.0f) ? ((input.mousePos.x - bounds.x) / bounds.w) : 0.0f;
                norm = std::clamp(norm, 0.0f, 1.0f);
                float newVal = min + norm * (max - min);
                if (newVal != *value) {
                    *value = newVal;
                    changed = true;
                }
            } else {
                input.activeId = FORGE_INVALID_ID;
                deactivatedAfterEdit = true;
            }
        } else if (input.focusedId == id && input.navActive) {
            const float step = (max - min) * 0.05f;
            if (input.navRight && *value < max) {
                *value = std::min(max, *value + step);
                changed = true;
            } else if (input.navLeft && *value > min) {
                *value = std::max(min, *value - step);
                changed = true;
            }
        }
    }

    c->RecordLastItem(id, bounds, hovered, input.activeId == id, input.focusedId == id,
                      deactivatedAfterEdit, hovered && input.mousePressed[0],
                      hovered && input.mousePressed[1], hovered && input.mousePressed[2], true);

    if (IsClippedOut(drawList, bounds)) {
        return changed;
    }

    const ForgeSliderStyle resolved = ResolveSliderStyle(style, c->GetTheme());
    const float alphaScale = disabled ? 0.45f : 1.0f;
    float range = max - min;
    float normVal = (range != 0.0f) ? ((*value - min) / range) : 0.0f;
    normVal = std::clamp(normVal, 0.0f, 1.0f);

    const float uiScale = c->GetCurrentScale();
    const float fontSizeScaled = resolved.fontSize * uiScale;
    char valBuf[48];
    const char* fmt = resolved.valueFormat ? resolved.valueFormat : "%.2f";
    snprintf(valBuf, sizeof(valBuf), fmt, *value);
    ForgeVec2 valSize = font.MeasureText(valBuf, fontSizeScaled);
    ForgeVec2 lblSize = (!label.empty()) ? font.MeasureText(label.data(), fontSizeScaled) : ForgeVec2(0.0f, 0.0f);

    // Compute track rect based on ForgeSliderLayout (Overlay, LabelLeft, LabelRight, LabelAbove, Bare)
    ForgeRect trackBounds = bounds;
    if (resolved.layout == ForgeSliderLayout::LabelLeft && !label.empty()) {
        const float minLeftCol = std::min(bounds.w * 0.30f, 130.0f * uiScale);
        const float leftCol = std::min(bounds.w * 0.35f, std::max(minLeftCol, lblSize.x + 12.0f * uiScale));
        const float rightCol = std::min(bounds.w * 0.25f, std::max(44.0f * uiScale, valSize.x + 10.0f * uiScale));
        trackBounds.x = bounds.x + leftCol;
        trackBounds.w = std::max(24.0f, bounds.w - leftCol - rightCol);
    } else if (resolved.layout == ForgeSliderLayout::LabelRight && !label.empty()) {
        const float rightCol = std::min(bounds.w * 0.45f, lblSize.x + valSize.x + 18.0f);
        trackBounds.w = std::max(24.0f, bounds.w - rightCol);
    } else if (resolved.layout == ForgeSliderLayout::LabelAbove && !label.empty()) {
        const float topH = lblSize.y + 3.0f;
        trackBounds.y = bounds.y + topH;
        trackBounds.h = std::max(8.0f, bounds.h - topH);
    }

    if (resolved.trackHeight > 0.0f && resolved.trackHeight < trackBounds.h) {
        trackBounds.y = trackBounds.y + (trackBounds.h - resolved.trackHeight) * 0.5f;
        trackBounds.h = resolved.trackHeight;
    }

    if (resolved.trackSkin.IsValid()) {
        DrawSkin(drawList, trackBounds.Position(), trackBounds.Position() + trackBounds.Size(), resolved.trackSkin, alphaScale);
    } else {
        drawList.AddRoundedRect(trackBounds.Position(), trackBounds.Position() + trackBounds.Size(), resolved.cornerRadius,
                                ScaleAlpha(resolved.trackBg, alphaScale).ToRGBA8());
    }

    float fillW = normVal * trackBounds.w;
    if (fillW > 2.0f) {
        ForgeVec2 fillMax(trackBounds.x + fillW, trackBounds.y + trackBounds.h);
        if (resolved.fillSkin.IsValid()) {
            DrawSkin(drawList, trackBounds.Position(), fillMax, resolved.fillSkin, alphaScale);
        } else {
            ForgeColor fillTop = (hovered || input.activeId == id) ? ScaleAlpha(resolved.fillBg, 1.25f * alphaScale) : ScaleAlpha(resolved.fillBg, alphaScale);
            ForgeColor fillBot = ScaleAlpha(fillTop, 0.72f);
            drawList.AddRoundedRectGradient(trackBounds.Position(), fillMax, resolved.cornerRadius, fillTop.ToRGBA8(), fillBot.ToRGBA8());
        }
    }

    if (!resolved.trackSkin.IsValid()) {
        const ForgeTheme& theme = c->GetTheme();
        const ForgeColor rim = (hovered || input.activeId == id) ? theme.accent : theme.border;
        drawList.AddBorderGradient(trackBounds.Position(), trackBounds.Position() + trackBounds.Size(), resolved.cornerRadius, 1.0f,
                                   ScaleAlpha(rim, (hovered || input.activeId == id) ? 0.85f : 0.70f).ToRGBA8(),
                                   ScaleAlpha(rim, 0.35f).ToRGBA8());
    }

    // Thumb rendering honoring thumbShape (Pill, Circle, Rect, Image)
    const float thumbH = (resolved.thumbHeight > 0.0f) ? resolved.thumbHeight : std::max(6.0f, trackBounds.h - 8.0f);
    const float thumbW = (resolved.thumbShape == ForgeSliderThumbShape::Circle) ? std::max(resolved.thumbWidth, thumbH) : resolved.thumbWidth;
    const float thumbX = std::clamp(trackBounds.x + fillW - thumbW * 0.5f, trackBounds.x + 2.0f, trackBounds.x + trackBounds.w - thumbW - 2.0f);
    const float thumbY = trackBounds.y + (trackBounds.h - thumbH) * 0.5f;
    ForgeVec2 thumbMin(thumbX, thumbY);
    ForgeVec2 thumbMax(thumbX + thumbW, thumbY + thumbH);
    if (resolved.thumbSkin.IsValid() || resolved.thumbShape == ForgeSliderThumbShape::Image) {
        if (resolved.thumbSkin.IsValid()) {
            DrawSkin(drawList, thumbMin, thumbMax, resolved.thumbSkin, alphaScale);
        }
    } else {
        ForgeColor thumbCol = ScaleAlpha((input.activeId == id || hovered) ? resolved.thumbHoverBg : resolved.thumbBg, alphaScale);
        if (resolved.thumbShape == ForgeSliderThumbShape::Circle) {
            drawList.AddCircle(ForgeVec2(thumbX + thumbW * 0.5f, thumbY + thumbH * 0.5f), thumbW * 0.5f, thumbCol.ToRGBA8());
        } else if (resolved.thumbShape == ForgeSliderThumbShape::Rect) {
            drawList.AddRect(thumbMin, thumbMax, thumbCol.ToRGBA8());
        } else {
            drawList.AddRoundedRect(thumbMin, thumbMax, thumbW * 0.5f, thumbCol.ToRGBA8());
        }
    }

    // Text rendering per ForgeSliderLayout (Bare draws no text)
    const uint32_t textCol = ScaleAlpha(resolved.textColor, alphaScale).ToRGBA8();
    if (resolved.layout == ForgeSliderLayout::Overlay) {
        float textY = CapCenterY(font, trackBounds.y, trackBounds.h, fontSizeScaled);
        font.AppendTextToDrawList(&drawList, label.data(), ForgeVec2(trackBounds.x + 10.0f * uiScale, textY), fontSizeScaled, textCol);
        font.AppendTextToDrawList(&drawList, valBuf, ForgeVec2(trackBounds.x + trackBounds.w - valSize.x - 10.0f * uiScale, textY), fontSizeScaled, textCol);
    } else if (resolved.layout == ForgeSliderLayout::LabelLeft) {
        float textY = CapCenterY(font, bounds.y, bounds.h, fontSizeScaled);
        if (!label.empty()) {
            font.AppendTextToDrawList(&drawList, label.data(), ForgeVec2(bounds.x, textY), fontSizeScaled, textCol);
        }
        font.AppendTextToDrawList(&drawList, valBuf, ForgeVec2(bounds.x + bounds.w - valSize.x, textY), fontSizeScaled, textCol);
    } else if (resolved.layout == ForgeSliderLayout::LabelRight) {
        float textY = CapCenterY(font, bounds.y, bounds.h, fontSizeScaled);
        float rx = trackBounds.x + trackBounds.w + 8.0f * uiScale;
        if (!label.empty()) {
            font.AppendTextToDrawList(&drawList, label.data(), ForgeVec2(rx, textY), fontSizeScaled, textCol);
            rx += lblSize.x + 8.0f * uiScale;
        }
        font.AppendTextToDrawList(&drawList, valBuf, ForgeVec2(rx, textY), fontSizeScaled, textCol);
    } else if (resolved.layout == ForgeSliderLayout::LabelAbove) {
        float topY = CapCenterY(font, bounds.y, lblSize.y, fontSizeScaled);
        if (!label.empty()) {
            font.AppendTextToDrawList(&drawList, label.data(), ForgeVec2(bounds.x, topY), fontSizeScaled, textCol);
        }
        font.AppendTextToDrawList(&drawList, valBuf, ForgeVec2(bounds.x + bounds.w - valSize.x, topY), fontSizeScaled, textCol);
    }
    c->MaybeDrawFocusRing(bounds, resolved.cornerRadius, input.focusedId == id);

    return changed;
}

bool SliderInt(std::string_view label, int32_t* value, int32_t min, int32_t max, const ForgeDimension& width, const ForgeSliderStyle& style, ForgeContext* ctx) {
    if (!value) return false;
    float fVal = static_cast<float>(*value);
    bool changed = SliderFloat(label, &fVal, static_cast<float>(min), static_cast<float>(max), width, style, ctx);
    if (changed) {
        *value = static_cast<int32_t>(fVal + 0.5f);
    }
    return changed;
}

bool Checkbox(std::string_view label, bool* value, const ForgeCheckboxStyle& style, ForgeContext* ctx) {
    ForgeContext* c = ctx ? ctx : GetCurrentContext();
    if (!c || !value) return false;

    ForgeID id = c->GetID(label);
    ForgeInputState& input = c->GetInput();
    ForgeDrawList& drawList = c->GetDrawList();
    ForgeFont_MSDF& font = c->GetActiveFont();
    const bool disabled = c->IsDisabled();

    const float uiScale = c->GetCurrentScale();
    const float boxSizeScaled = style.boxSize * uiScale;
    const float fontSizeScaled = style.fontSize * uiScale;
    ForgeVec2 textSize = font.MeasureText(label.data(), fontSizeScaled);
    float totalW = boxSizeScaled + 10.0f * uiScale + textSize.x;
    float totalH = std::max(boxSizeScaled, textSize.y);

    ForgeElementConfig config{};
    config.layout.width = ForgeDimension::Px(totalW);
    config.layout.height = ForgeDimension::Px(totalH);

    c->Element(id, config);

    ForgeVec2 pos = AllocateWidgetSlot(totalW, totalH);
    ForgeRect bounds(pos.x, pos.y, totalW, totalH);
    bool hovered = !disabled && CanHover(c, bounds);
    bool changed = false;

    if (!disabled) {
        c->ConsumeKeyboardFocusRequest(id);
        if ((hovered && input.mousePressed[0]) ||
            (input.focusedId == id && (input.navConfirm || input.keyEnter))) {
            *value = !(*value);
            changed = true;
        }
    }

    c->RecordLastItem(id, bounds, hovered, input.activeId == id, input.focusedId == id,
                      changed, changed, hovered && input.mousePressed[1], hovered && input.mousePressed[2], true);

    if (IsClippedOut(drawList, bounds)) {
        return changed;
    }

    const ForgeCheckboxStyle resolved = ResolveCheckboxStyle(style, c->GetTheme());
    const float rBoxSize = resolved.boxSize * uiScale;
    const float rFontSize = resolved.fontSize * uiScale;
    const float rCorner = resolved.cornerRadius * uiScale;
    const float alphaScale = disabled ? 0.45f : 1.0f;
    ForgeVec2 boxMin(bounds.x, bounds.y + (totalH - rBoxSize) * 0.5f);
    ForgeVec2 boxMax(boxMin.x + rBoxSize, boxMin.y + rBoxSize);
    const uint32_t checkInk = ScaleAlpha(ContrastInk(resolved.checkColor), alphaScale).ToRGBA8();

    const ForgeNineSlice& activeSkin = (*value && resolved.checkedSkin.IsValid()) ? resolved.checkedSkin : resolved.boxSkin;
    if (activeSkin.IsValid()) {
        DrawSkin(drawList, boxMin, boxMax, activeSkin, alphaScale);
        if (*value && !resolved.checkedSkin.IsValid()) {
            DrawCheckmark(drawList, boxMin, rBoxSize, 1.95f * uiScale, checkInk);
        }
    } else {
        uint32_t boxFill = ScaleAlpha(*value ? resolved.checkColor : resolved.boxBg, alphaScale).ToRGBA8();
        uint32_t borderTop = 0;
        uint32_t borderBot = 0;
        if (*value || hovered) {
            const ForgeColor rimBase = c->GetTheme().accent;
            borderTop = ScaleAlpha(rimBase, alphaScale * 0.90f).ToRGBA8();
            borderBot = ScaleAlpha(rimBase, alphaScale * 0.42f).ToRGBA8();
        } else if (resolved.borderColor == c->GetTheme().border) {
            // Theme borders often match boxBg RGB or use very low alpha; lift unchecked rim with textMuted.
            const ForgeColor rimBase = c->GetTheme().textMuted;
            borderTop = ScaleAlpha(rimBase, alphaScale * 0.55f).ToRGBA8();
            borderBot = ScaleAlpha(rimBase, alphaScale * 0.32f).ToRGBA8();
        } else {
            borderTop = ScaleAlpha(resolved.borderColor, alphaScale * 0.78f).ToRGBA8();
            borderBot = ScaleAlpha(resolved.borderColor, alphaScale * 0.42f).ToRGBA8();
        }
        drawList.AddRoundedRectWithBorderGradient(boxMin, boxMax, rCorner, boxFill, boxFill, resolved.borderWidth, borderTop, borderBot);

        if (*value) {
            DrawCheckmark(drawList, boxMin, rBoxSize, 1.95f * uiScale, checkInk);
        }
    }

    float textY = CapCenterY(font, bounds.y, totalH, rFontSize);
    font.AppendTextToDrawList(&drawList, label.data(), ForgeVec2(boxMax.x + 10.0f * uiScale, textY), rFontSize,
                              ScaleAlpha(resolved.textColor, alphaScale).ToRGBA8());
    c->MaybeDrawFocusRing(bounds, rCorner, input.focusedId == id);

    return changed;
}

bool ToggleSwitch(std::string_view label, bool* value, const ForgeToggleSwitchStyle& style, ForgeContext* ctx) {
    ForgeContext* c = ctx ? ctx : GetCurrentContext();
    if (!c || !value) return false;

    ForgeID id = c->GetID(label);
    ForgeInputState& input = c->GetInput();
    ForgeDrawList& drawList = c->GetDrawList();
    ForgeFont_MSDF& font = c->GetActiveFont();
    const bool disabled = c->IsDisabled();

    const ForgeToggleSwitchStyle resolved = ResolveToggleSwitchStyle(style, c->GetTheme());
    const float uiScale = c->GetCurrentScale();
    const float trackW = resolved.trackWidth * uiScale;
    const float trackH = resolved.trackHeight * uiScale;
    const float pad = resolved.thumbPadding * uiScale;
    const float rFontSize = resolved.fontSize * uiScale;
    const bool hasLabel = !label.empty() && resolved.labelPlacement != 3;
    const ForgeVec2 textSize = hasLabel ? font.MeasureText(label.data(), rFontSize) : ForgeVec2(0.0f, 0.0f);
    const float labelGap = hasLabel ? (10.0f * uiScale) : 0.0f;

    float totalW = trackW;
    float totalH = trackH;
    if (hasLabel) {
        if (resolved.labelPlacement == 1) { // Above
            totalW = std::max(trackW, textSize.x);
            totalH = textSize.y + 3.0f * uiScale + trackH;
        } else {
            totalW = trackW + labelGap + textSize.x;
            totalH = std::max(trackH, textSize.y);
        }
    }

    ForgeElementConfig config{};
    config.layout.width = ForgeDimension::Px(totalW);
    config.layout.height = ForgeDimension::Px(totalH);
    c->Element(id, config);

    ForgeVec2 pos = AllocateWidgetSlot(totalW, totalH);
    ForgeRect bounds(pos.x, pos.y, totalW, totalH);
    bool hovered = !disabled && CanHover(c, bounds);
    bool changed = false;

    if (!disabled) {
        c->ConsumeKeyboardFocusRequest(id);
        if ((hovered && input.mousePressed[0]) ||
            (input.focusedId == id && (input.navConfirm || input.keyEnter))) {
            *value = !(*value);
            changed = true;
        }
    }

    c->RecordLastItem(id, bounds, hovered, input.activeId == id, input.focusedId == id,
                      changed, changed, hovered && input.mousePressed[1], hovered && input.mousePressed[2], true);

    if (IsClippedOut(drawList, bounds)) {
        return changed;
    }

    ForgeRect trackRect{};
    ForgeVec2 labelPos{};
    if (resolved.labelPlacement == 1 && hasLabel) {
        labelPos = ForgeVec2(bounds.x, bounds.y);
        trackRect = ForgeRect(bounds.x, bounds.y + textSize.y + 3.0f * uiScale, trackW, trackH);
    } else if (resolved.labelPlacement == 2 && hasLabel) {
        labelPos = ForgeVec2(bounds.x, CapCenterY(font, bounds.y, totalH, rFontSize));
        trackRect = ForgeRect(bounds.x + textSize.x + labelGap, bounds.y + (totalH - trackH) * 0.5f, trackW, trackH);
    } else {
        trackRect = ForgeRect(bounds.x, bounds.y + (totalH - trackH) * 0.5f, trackW, trackH);
        labelPos = ForgeVec2(trackRect.x + trackW + labelGap, CapCenterY(font, bounds.y, totalH, rFontSize));
    }

    const float t = std::clamp(c->AnimateFloat(id, *value ? 1.0f : 0.0f, resolved.animSpeed), 0.0f, 1.0f);
    const float alphaScale = disabled ? 0.45f : 1.0f;
    const float radius = trackH * 0.5f;

    const ForgeNineSlice& trackSkin = (*value && resolved.trackOnSkin.IsValid()) ? resolved.trackOnSkin : resolved.trackOffSkin;
    if (trackSkin.IsValid()) {
        DrawSkin(drawList, trackRect.Position(), trackRect.Position() + trackRect.Size(), trackSkin, alphaScale);
    } else {
        const ForgeColor offCol = hovered ? resolved.trackHoverBg : resolved.offTrackBg;
        const ForgeColor trackCol(
            offCol.r + (resolved.onTrackBg.r - offCol.r) * t,
            offCol.g + (resolved.onTrackBg.g - offCol.g) * t,
            offCol.b + (resolved.onTrackBg.b - offCol.b) * t,
            offCol.a + (resolved.onTrackBg.a - offCol.a) * t);
        const ForgeColor rimBase = (*value || hovered) ? c->GetTheme().accent : resolved.borderColor;
        drawList.AddRoundedRectWithBorderGradient(
            trackRect.Position(), trackRect.Position() + trackRect.Size(), radius,
            ScaleAlpha(trackCol, alphaScale).ToRGBA8(), ScaleAlpha(trackCol, alphaScale).ToRGBA8(),
            resolved.borderWidth,
            ScaleAlpha(rimBase, alphaScale * ((*value || hovered) ? 0.90f : 0.72f)).ToRGBA8(),
            ScaleAlpha(rimBase, alphaScale * 0.40f).ToRGBA8());
    }

    const float thumbDia = std::max(4.0f, trackH - pad * 2.0f);
    const float travel = std::max(0.0f, trackW - thumbDia - pad * 2.0f);
    const float thumbX = trackRect.x + pad + t * travel;
    const float thumbY = trackRect.y + (trackH - thumbDia) * 0.5f;
    if (resolved.thumbSkin.IsValid()) {
        DrawSkin(drawList, ForgeVec2(thumbX, thumbY), ForgeVec2(thumbX + thumbDia, thumbY + thumbDia), resolved.thumbSkin, alphaScale);
    } else {
        drawList.AddCircle(ForgeVec2(thumbX + thumbDia * 0.5f, thumbY + thumbDia * 0.5f),
                           thumbDia * 0.5f, ScaleAlpha(resolved.thumbColor, alphaScale).ToRGBA8());
    }

    if (hasLabel) {
        font.AppendTextToDrawList(&drawList, label.data(), labelPos, rFontSize,
                                  ScaleAlpha(resolved.textColor, alphaScale).ToRGBA8());
    }
    c->MaybeDrawFocusRing(trackRect, radius, input.focusedId == id);
    return changed;
}

bool TextInput(std::string_view label, char* buffer, size_t bufferCapacity, const ForgeDimension& width, ForgeContext* ctx) {
    ForgeContext* c = ctx ? ctx : GetCurrentContext();
    if (!c || !buffer || bufferCapacity == 0) return false;

    ForgeID id = c->GetID(label);
    ForgeInputState& input = c->GetInput();
    ForgeDrawList& drawList = c->GetDrawList();
    ForgeFont_MSDF& font = c->GetFont();

    const float uiScale = c->GetCurrentScale();
    ContainerLayoutState* cont = CurrentContainer();
    float fallbackW = cont ? cont->contentW : 200.0f * uiScale;
    float totalW = (width.mode == ForgeSizingMode::Fixed) ? width.value * uiScale : fallbackW;
    totalW = ClampRowWidth(cont, totalW);
    float h = 28.0f * uiScale;

    ForgeVec2 labelSize = (!label.empty()) ? font.MeasureText(label.data(), 13.0f * uiScale) : ForgeVec2(0.0f, 0.0f);
    const ForgeLabelPlacement placement = GetDefaultLabelPlacement();
    const bool hasLabel = !label.empty();
    const float extraAboveH = (hasLabel && placement == ForgeLabelPlacement::Above) ? (labelSize.y + 3.0f) : 0.0f;
    const float totalH = h + extraAboveH;

    ForgeElementConfig config{};
    config.layout.width = ForgeDimension::Px(totalW);
    config.layout.height = ForgeDimension::Px(totalH);

    c->Element(label, config);

    ForgeVec2 pos = AllocateWidgetSlot(totalW, totalH);
    ForgeRect bounds{};
    ForgeVec2 labelPos{};
    bool drawLabel = false;
    float computedH = totalH;
    ComputeLabeledBoxLayout(pos, totalW, h, labelSize, hasLabel, placement, bounds, labelPos, drawLabel, computedH);
    ForgeRect fullBounds(pos.x, pos.y, totalW, computedH);
    const bool disabled = c->IsDisabled();
    bool hovered = !disabled && CanHover(c, bounds);
    bool wasFocused = (input.focusedId == id);
    bool deactivatedAfterEdit = false;

    static ForgeID s_CaretId = FORGE_INVALID_ID;
    static size_t s_CaretPos = 0;
    static float s_CaretBlink = 0.0f;
    static uint64_t s_CaretBlinkFrame = 0;

    if (!disabled) {
        c->ConsumeKeyboardFocusRequest(id);
        if (hovered && input.mousePressed[0]) {
            input.focusedId = id;
            s_CaretId = id;
            s_CaretBlink = 0.0f;
            const size_t len = std::strlen(buffer);
            const float relX = input.mousePos.x - (bounds.x + 10.0f);
            const float fullW = font.MeasureText(buffer, 13.0f).x;
            if (fullW <= 0.0f || relX >= fullW) {
                s_CaretPos = len;
            } else {
                size_t bestIdx = 0;
                float bestDist = std::fabs(relX);
                char tmp[512];
                for (size_t i = 1; i <= len && i < sizeof(tmp); ++i) {
                    std::memcpy(tmp, buffer, i);
                    tmp[i] = '\0';
                    const float w = font.MeasureText(tmp, 13.0f).x;
                    const float dist = std::fabs(relX - w);
                    if (dist <= bestDist) {
                        bestDist = dist;
                        bestIdx = i;
                    }
                }
                s_CaretPos = bestIdx;
            }
        }
        if (hovered) {
            c->SetMouseCursor(ForgeMouseCursor::IBeam);
        }
    }

    bool modified = false;
    if (!disabled && input.focusedId == id) {
        size_t len = std::strlen(buffer);
        if (s_CaretId != id) {
            s_CaretId = id;
            s_CaretPos = len;
            s_CaretBlink = 0.0f;
        }
        if (s_CaretPos > len) s_CaretPos = len;

        if (input.keyLeft && s_CaretPos > 0) { --s_CaretPos; s_CaretBlink = 0.0f; }
        if (input.keyRight && s_CaretPos < len) { ++s_CaretPos; s_CaretBlink = 0.0f; }

        if (input.keyBackspace && s_CaretPos > 0) {
            std::memmove(buffer + s_CaretPos - 1, buffer + s_CaretPos, len - s_CaretPos + 1);
            --s_CaretPos;
            --len;
            s_CaretBlink = 0.0f;
            modified = true;
        }
        if (input.keyDelete && s_CaretPos < len) {
            std::memmove(buffer + s_CaretPos, buffer + s_CaretPos + 1, len - s_CaretPos);
            --len;
            s_CaretBlink = 0.0f;
            modified = true;
        }

        if (input.textInputLength > 0 && len + input.textInputLength < bufferCapacity) {
            std::memmove(buffer + s_CaretPos + input.textInputLength,
                         buffer + s_CaretPos,
                         len - s_CaretPos + 1);
            std::memcpy(buffer + s_CaretPos, input.textInputBuffer, input.textInputLength);
            s_CaretPos += input.textInputLength;
            s_CaretBlink = 0.0f;
            modified = true;
        }

        if (input.keyEnter || (input.mousePressed[0] && !hovered)) {
            input.focusedId = FORGE_INVALID_ID;
            if (s_CaretId == id) s_CaretId = FORGE_INVALID_ID;
            deactivatedAfterEdit = true;
        }
    } else if (wasFocused && input.focusedId != id) {
        if (s_CaretId == id) s_CaretId = FORGE_INVALID_ID;
        deactivatedAfterEdit = true;
    }

    c->RecordLastItem(id, fullBounds, hovered, input.focusedId == id, input.focusedId == id,
                      deactivatedAfterEdit, hovered && input.mousePressed[0],
                      hovered && input.mousePressed[1], hovered && input.mousePressed[2]);

    if (IsClippedOut(drawList, fullBounds)) {
        return modified;
    }

    const ForgeTheme& theme = c->GetTheme();
    auto ColorWithAlpha = [](const ForgeColor& col, float a) noexcept -> uint32_t {
        return ForgeColor(col.r, col.g, col.b, a).ToRGBA8();
    };
    bool focused = (input.focusedId == id);
    uint32_t bg = focused ? ColorWithAlpha(theme.background, 0.88f) : ColorWithAlpha(theme.background, 0.62f);
    uint32_t borderTop = focused ? theme.accent.ToRGBA8() : ScaleAlpha(theme.border, 0.85f).ToRGBA8();
    uint32_t borderBot = focused ? ColorWithAlpha(theme.accent, 0.66f) : ScaleAlpha(theme.border, 0.45f).ToRGBA8();
    if (focused) {
        drawList.AddBorder(bounds.Position() - ForgeVec2(1.0f, 1.0f), bounds.Position() + bounds.Size() + ForgeVec2(1.0f, 1.0f), 7.0f, 2.0f, ColorWithAlpha(theme.accent, 0.28f));
    }
    drawList.AddRoundedRectWithBorderGradient(bounds.Position(), bounds.Position() + bounds.Size(), 6.0f, bg, bg, 1.0f, borderTop, borderBot);

    const float tiFont = 13.0f * uiScale;
    const float tiLblFont = 12.5f * uiScale;
    ForgeVec2 textPos(bounds.x + 10.0f * uiScale, CapCenterY(font, bounds.y, bounds.h, tiFont));
    drawList.PushClipRect(ForgeVec4(bounds.x + 4.0f, bounds.y, bounds.x + bounds.w - 4.0f, bounds.y + bounds.h));
    font.AppendTextToDrawList(&drawList, buffer, textPos, tiFont, theme.textPrimary.ToRGBA8());
    if (focused) {
        if (s_CaretBlinkFrame != c->FrameIndex()) {
            s_CaretBlinkFrame = c->FrameIndex();
            const float dt = std::min(c->GetDeltaTime(), 0.25f);
            s_CaretBlink += dt;
            if (s_CaretBlink >= 1.06f) s_CaretBlink = 0.0f;
        }
        if (s_CaretBlink < 0.53f) {
            const size_t caretIdx = (s_CaretId == id) ? std::min(s_CaretPos, std::strlen(buffer)) : std::strlen(buffer);
            char prefix[512];
            const size_t cp = std::min(caretIdx, sizeof(prefix) - 1);
            if (cp > 0) std::memcpy(prefix, buffer, cp);
            prefix[cp] = '\0';
            const float caretX = textPos.x + font.MeasureText(prefix, tiFont).x + 1.0f;
            drawList.AddRect(ForgeVec2(caretX, bounds.y + 6.0f), ForgeVec2(caretX + 1.5f, bounds.y + bounds.h - 6.0f), theme.accent.ToRGBA8());
        }
    }
    drawList.PopClipRect();

    if (drawLabel) {
        float ly = CapCenterY(font, labelPos.y, (placement == ForgeLabelPlacement::Above) ? labelSize.y : bounds.h, tiLblFont);
        if (placement != ForgeLabelPlacement::Above) ly = CapCenterY(font, bounds.y, bounds.h, tiLblFont);
        font.AppendTextToDrawList(&drawList, label.data(), ForgeVec2(labelPos.x, ly), tiLblFont, theme.textMuted.ToRGBA8());
    }

    return modified;
}

struct PopupOverlayItem {
    char text[64];
};

struct PopupOverlayState {
    ForgeID id = FORGE_INVALID_ID;
    ForgeRect bounds;
    int32_t* selectedIndex = nullptr;
    bool* isOpen = nullptr;
    PopupOverlayItem items[16];
    size_t itemCount = 0;
    bool active = false;
};

static ForgeID g_ActivePopupId = FORGE_INVALID_ID;
static PopupOverlayState g_PendingPopup;

static void FlushPendingPopup(ForgeContext* c) {
    if (!g_PendingPopup.active || !c) return;

    ForgeInputState& input = c->GetInput();
    ForgeDrawList& drawList = c->GetOverlayDrawList();
    ForgeFont_MSDF& font = c->GetFont();

    const ForgeTheme& theme = c->GetTheme();
    auto ColorWithAlpha = [](const ForgeColor& col, float a) noexcept -> uint32_t {
        return ForgeColor(col.r, col.g, col.b, a).ToRGBA8();
    };
    float w = g_PendingPopup.bounds.w;
    float h = g_PendingPopup.bounds.h;
    float pad = 4.0f;
    float itemH = 28.0f;
    float totalPopupH = static_cast<float>(g_PendingPopup.itemCount) * itemH + pad * 2.0f;
    float startX = g_PendingPopup.bounds.x;
    float startY = g_PendingPopup.bounds.y + h + 5.0f;
    const float vpW = c->RootWidth();
    const float vpH = c->RootHeight();
    if (vpH > 0.0f && startY + totalPopupH > vpH - 4.0f) {
        float aboveY = g_PendingPopup.bounds.y - totalPopupH - 5.0f;
        startY = (aboveY >= 4.0f) ? aboveY : std::max(4.0f, vpH - totalPopupH - 4.0f);
    }
    if (vpW > 0.0f && startX + w > vpW - 4.0f) {
        startX = std::max(4.0f, vpW - w - 4.0f);
    }
    ForgeRect fullMenuRect(startX, startY, w, totalPopupH);
    c->SubmitHoveredWindow(g_PendingPopup.id, fullMenuRect);
    ForgeVec2 mMin = fullMenuRect.Position();
    ForgeVec2 mMax = mMin + fullMenuRect.Size();

    drawList.AddShadow(mMin + ForgeVec2(0.0f, 8.0f), mMax + ForgeVec2(0.0f, 8.0f), 8.0f, 18.0f, ThemeShadow(theme, 0.78f).ToRGBA8());
    drawList.AddRoundedRectGradient(mMin, mMax, 8.0f, ColorWithAlpha(theme.panelBg, 0.98f), ColorWithAlpha(theme.background, 0.99f));
    drawList.AddBorderGradient(mMin, mMax, 8.0f, 1.0f, ScaleAlpha(theme.border, 0.95f).ToRGBA8(), ScaleAlpha(theme.border, 0.45f).ToRGBA8());

    for (size_t i = 0; i < g_PendingPopup.itemCount; ++i) {
        ForgeRect itemRect(startX + pad, startY + pad + static_cast<float>(i) * itemH, w - pad * 2.0f, itemH);
        bool itemHover = IsHovered(itemRect, input.mousePos);
        bool isSelected = g_PendingPopup.selectedIndex && (*g_PendingPopup.selectedIndex == static_cast<int32_t>(i));

        if (itemHover) {
            drawList.AddRoundedRect(itemRect.Position(), itemRect.Position() + itemRect.Size(), 5.0f, theme.widgetHover.ToRGBA8());
        } else if (isSelected) {
            drawList.AddRoundedRect(itemRect.Position(), itemRect.Position() + itemRect.Size(), 5.0f, ColorWithAlpha(theme.accent, 0.24f));
        }

        float textY = CapCenterY(font, itemRect.y, itemRect.h, 13.0f);
        uint32_t txtCol = (isSelected || itemHover) ? theme.textPrimary.ToRGBA8() : ColorWithAlpha(theme.textPrimary, 0.85f);
        font.AppendTextToDrawList(&drawList, g_PendingPopup.items[i].text, ForgeVec2(itemRect.x + 10.0f, textY), 13.0f, txtCol);
        if (isSelected) {
            ForgeVec2 ckMin(itemRect.x + itemRect.w - 22.0f, itemRect.y + (itemRect.h - 14.0f) * 0.5f);
            DrawCheckmark(drawList, ckMin, 14.0f, 1.75f, theme.accentHover.ToRGBA8());
        }

        if (itemHover && input.mousePressed[0]) {
            if (g_PendingPopup.selectedIndex) {
                *g_PendingPopup.selectedIndex = static_cast<int32_t>(i);
            }
            if (g_PendingPopup.isOpen) {
                *g_PendingPopup.isOpen = false;
            }
            g_ActivePopupId = FORGE_INVALID_ID;
            input.mousePressed[0] = false;
            break;
        }
    }

    if (input.mousePressed[0] && !IsHovered(fullMenuRect, input.mousePos) && !IsHovered(g_PendingPopup.bounds, input.mousePos)) {
        if (g_PendingPopup.isOpen) {
            *g_PendingPopup.isOpen = false;
        }
        g_ActivePopupId = FORGE_INVALID_ID;
    }

    g_PendingPopup.active = false;
}

bool Dropdown(std::string_view label, int32_t* selectedIndex, const char* const* items, size_t itemCount, bool* isOpen, const ForgeDimension& width, ForgeContext* ctx) {
    ForgeContext* c = ctx ? ctx : GetCurrentContext();
    if (!c || !selectedIndex || !items || itemCount == 0 || !isOpen) return false;

    ForgeID id = c->GetID(label);
    ForgeInputState& input = c->GetInput();
    ForgeDrawList& drawList = c->GetDrawList();
    ForgeFont_MSDF& font = c->GetFont();

    const float uiScale = c->GetCurrentScale();
    ContainerLayoutState* cont = CurrentContainer();
    float fallbackW = cont ? cont->contentW : 200.0f * uiScale;
    float totalW = (width.mode == ForgeSizingMode::Fixed) ? width.value * uiScale : fallbackW;
    totalW = ClampRowWidth(cont, totalW);
    float h = 28.0f * uiScale;

    ForgeVec2 labelSize = (!label.empty()) ? font.MeasureText(label.data(), 13.0f * uiScale) : ForgeVec2(0.0f, 0.0f);
    const ForgeLabelPlacement placement = GetDefaultLabelPlacement();
    const bool hasLabel = !label.empty();
    const float extraAboveH = (hasLabel && placement == ForgeLabelPlacement::Above) ? (labelSize.y + 3.0f) : 0.0f;
    const float totalH = h + extraAboveH;

    ForgeElementConfig config{};
    config.layout.width = ForgeDimension::Px(totalW);
    config.layout.height = ForgeDimension::Px(totalH);
    c->Element(label, config);

    ForgeVec2 pos = AllocateWidgetSlot(totalW, totalH);
    ForgeRect bounds{};
    ForgeVec2 labelPos{};
    bool drawLabel = false;
    float computedH = totalH;
    ComputeLabeledBoxLayout(pos, totalW, h, labelSize, hasLabel, placement, bounds, labelPos, drawLabel, computedH);
    bool hovered = CanHover(c, bounds);

    if (hovered && input.mousePressed[0]) {
        if (g_ActivePopupId == id) {
            g_ActivePopupId = FORGE_INVALID_ID;
            *isOpen = false;
        } else {
            g_ActivePopupId = id;
            *isOpen = true;
        }
        input.mousePressed[0] = false;
    }

    if (g_ActivePopupId != id) {
        *isOpen = false;
    }

    const ForgeTheme& theme = c->GetTheme();
    auto ColorWithAlpha = [](const ForgeColor& col, float a) noexcept -> uint32_t {
        return ForgeColor(col.r, col.g, col.b, a).ToRGBA8();
    };
    uint32_t bg = (hovered || *isOpen) ? theme.widgetHover.ToRGBA8() : theme.widgetBase.ToRGBA8();
    uint32_t borderTop = *isOpen ? theme.accent.ToRGBA8() : ScaleAlpha(theme.border, 0.90f).ToRGBA8();
    uint32_t borderBot = *isOpen ? ColorWithAlpha(theme.accent, 0.60f) : ScaleAlpha(theme.border, 0.45f).ToRGBA8();
    drawList.AddRoundedRectWithBorderGradient(bounds.Position(), bounds.Position() + bounds.Size(), 6.0f, bg, bg, 1.0f, borderTop, borderBot);

    const char* current = (*selectedIndex >= 0 && static_cast<size_t>(*selectedIndex) < itemCount) ? items[*selectedIndex] : "Select...";
    font.AppendTextToDrawList(&drawList, current, ForgeVec2(bounds.x + 10.0f, CapCenterY(font, bounds.y, bounds.h, 13.0f)), 13.0f, theme.textPrimary.ToRGBA8());

    DrawChevron(drawList, ForgeVec2(bounds.x + bounds.w - 14.0f, bounds.y + bounds.h * 0.5f), 7.0f, *isOpen ? 2 : 1, theme.textMuted.ToRGBA8());

    if (drawLabel) {
        float ly = (placement == ForgeLabelPlacement::Above) ? labelPos.y : CapCenterY(font, bounds.y, bounds.h, 12.5f);
        font.AppendTextToDrawList(&drawList, label.data(), ForgeVec2(labelPos.x, ly), 12.5f, theme.textMuted.ToRGBA8());
    }

    if (*isOpen) {
        g_PendingPopup.id = id;
        g_PendingPopup.bounds = bounds;
        g_PendingPopup.selectedIndex = selectedIndex;
        g_PendingPopup.isOpen = isOpen;
        g_PendingPopup.itemCount = std::min(itemCount, size_t(16));
        for (size_t i = 0; i < g_PendingPopup.itemCount; ++i) {
            snprintf(g_PendingPopup.items[i].text, sizeof(g_PendingPopup.items[i].text), "%s", items[i]);
        }
        g_PendingPopup.active = true;
    }

    return false;
}

bool TabBar(std::string_view id, const char* const* tabNames, size_t tabCount, int32_t* selectedTab, ForgeContext* ctx) {
    ForgeContext* c = ctx ? ctx : GetCurrentContext();
    if (!c || !tabNames || tabCount == 0 || !selectedTab) return false;

    ForgeInputState& input = c->GetInput();
    ForgeDrawList& drawList = c->GetDrawList();
    ForgeFont_MSDF& font = c->GetFont();

    ForgeElementConfig config{};
    config.layout.width = ForgeDimension::Grow();
    config.layout.height = ForgeDimension::Px(34.0f);
    config.layout.direction = ForgeFlexDirection::Row;
    config.layout.gap = 3.0f;
    c->Begin(id, config);

    const float uiScale = c->GetCurrentScale();
    ContainerLayoutState* cont = CurrentContainer();
    float totalW = cont ? cont->contentW : 300.0f;
    const float barH = 34.0f * uiScale;
    const float pad = 3.0f * uiScale;
    ForgeVec2 startPos = AllocateWidgetSlot(totalW, barH);

    bool changed = false;
    const ForgeTheme& theme = c->GetTheme();
    ForgeVec2 barMin(startPos.x, startPos.y);
    ForgeVec2 barMax(startPos.x + totalW, startPos.y + barH);
    drawList.AddRoundedRect(barMin, barMax, 8.0f * uiScale, ScaleAlpha(theme.panelHeader, 0.72f).ToRGBA8());
    drawList.AddBorderGradient(barMin, barMax, 8.0f * uiScale, 1.0f, ScaleAlpha(theme.border, 0.90f).ToRGBA8(), ScaleAlpha(theme.border, 0.40f).ToRGBA8());

    float innerW = totalW - pad * 2.0f;
    float gap = 3.0f * uiScale;
    float tabW = (innerW - (static_cast<float>(tabCount - 1) * gap)) / static_cast<float>(tabCount);
    float curX = startPos.x + pad;

    for (size_t i = 0; i < tabCount; ++i) {
        ForgeRect tabRect(curX, startPos.y + pad, tabW, barH - pad * 2.0f);

        bool active = (*selectedTab == static_cast<int32_t>(i));
        bool hover = CanHover(c, tabRect);

        if (active) {
            drawList.AddRoundedRectGradient(tabRect.Position(), tabRect.Position() + tabRect.Size(), 6.0f * uiScale,
                                            theme.widgetActive.ToRGBA8(), ScaleAlpha(theme.widgetActive, 0.75f).ToRGBA8());
            drawList.AddBorderGradient(tabRect.Position(), tabRect.Position() + tabRect.Size(), 6.0f * uiScale, 1.0f,
                                       theme.accent.ToRGBA8(), ScaleAlpha(theme.accent, 0.45f).ToRGBA8());
        } else if (hover) {
            drawList.AddRoundedRect(tabRect.Position(), tabRect.Position() + tabRect.Size(), 6.0f * uiScale, theme.widgetHover.ToRGBA8());
        }

        const float baseTabFont = 11.8f * uiScale;
        const float maxTextW = std::max(0.0f, tabW - 8.0f);
        ForgeVec2 txtSize = font.MeasureText(tabNames[i], baseTabFont);
        float tabFontSize = baseTabFont;
        if (txtSize.x > maxTextW && maxTextW > 12.0f) {
            tabFontSize = std::max(9.5f * uiScale, baseTabFont * (maxTextW / txtSize.x));
            txtSize = font.MeasureText(tabNames[i], tabFontSize);
        }
        float tx = (txtSize.x > maxTextW)
            ? std::round(tabRect.x + 5.0f)
            : std::round(tabRect.x + (tabW - txtSize.x) * 0.5f);
        float ty = CapCenterY(font, tabRect.y, tabRect.h, tabFontSize);
        uint32_t txtCol = active ? theme.textPrimary.ToRGBA8() : (hover ? theme.textPrimary.ToRGBA8() : theme.textMuted.ToRGBA8());
        drawList.PushClipRect(ForgeVec4(tabRect.x + 3.0f, tabRect.y, tabRect.x + tabRect.w - 3.0f, tabRect.y + tabRect.h));
        font.AppendTextToDrawList(&drawList, tabNames[i], ForgeVec2(tx, ty), tabFontSize, txtCol);
        drawList.PopClipRect();

        if (hover && input.mousePressed[0]) {
            *selectedTab = static_cast<int32_t>(i);
            changed = true;
        }

        curX += tabW + gap;
    }

    c->End();
    return changed;
}

bool ColorPicker(std::string_view label, ForgeColor* color, const ForgeDimension& width, ForgeContext* ctx) {
    ForgeContext* c = ctx ? ctx : GetCurrentContext();
    if (!c || !color) return false;

    ForgeDrawList& drawList = c->GetDrawList();
    ForgeFont_MSDF& font = c->GetFont();

    ContainerLayoutState* cont = CurrentContainer();
    float fallbackW = cont ? cont->contentW : 200.0f;
    float w = (width.mode == ForgeSizingMode::Fixed) ? width.value : fallbackW;

    ForgeElementConfig config{};
    config.layout.width = ForgeDimension::Px(w);
    config.layout.height = ForgeDimension::Px(110.0f);
    config.layout.direction = ForgeFlexDirection::Column;
    config.layout.gap = 6.0f;
    c->Begin(label, config);

    const ForgeTheme& theme = c->GetTheme();
    ForgeVec2 pos = AllocateWidgetSlot(w, 22.0f);
    ForgeRect preview(pos.x, pos.y, 32.0f, 18.0f);
    drawList.AddRoundedRect(preview.Position(), preview.Position() + preview.Size(), 4.0f, color->ToRGBA8());
    drawList.AddBorderGradient(preview.Position(), preview.Position() + preview.Size(), 4.0f, 1.0f,
                               ScaleAlpha(theme.border, 0.95f).ToRGBA8(), ScaleAlpha(theme.border, 0.45f).ToRGBA8());
    font.AppendTextToDrawList(&drawList, label.data(), ForgeVec2(pos.x + 42.0f, CapCenterY(font, pos.y, 18.0f, 13.0f)), 13.0f, theme.textPrimary.ToRGBA8());

    bool chgR = SliderFloat("R", &color->r, 0.0f, 1.0f, ForgeDimension::Px(w), {}, c);
    bool chgG = SliderFloat("G", &color->g, 0.0f, 1.0f, ForgeDimension::Px(w), {}, c);
    bool chgB = SliderFloat("B", &color->b, 0.0f, 1.0f, ForgeDimension::Px(w), {}, c);

    c->End();
    return chgR || chgG || chgB;
}

void ProgressBarStyled(float fraction, const ForgeDimension& width, const ForgeDimension& height, const ForgeProgressBarStyle& style, ForgeContext* ctx) {
    ForgeContext* c = ctx ? ctx : GetCurrentContext();
    if (!c) return;

    ForgeDrawList& drawList = c->GetDrawList();
    ForgeFont_MSDF& font = c->GetActiveFont();
    const ForgeProgressBarStyle resolved = ResolveProgressBarStyle(style, c->GetTheme());

    ContainerLayoutState* cont = CurrentContainer();
    float fallbackW = cont ? cont->contentW : 200.0f;
    float w = (width.mode == ForgeSizingMode::Fixed) ? width.value : fallbackW;
    float h = (height.mode == ForgeSizingMode::Fixed) ? height.value : 16.0f;

    ForgeVec2 pos = AllocateWidgetSlot(w, h);
    ForgeRect bounds(pos.x, pos.y, w, h);
    if (IsClippedOut(drawList, bounds)) return;

    ForgeElementConfig config{};
    config.layout.width = ForgeDimension::Px(w);
    config.layout.height = ForgeDimension::Px(h);
    c->Element("ProgressBar", config);

    float frac = std::clamp(fraction, 0.0f, 1.0f);
    char pctBuf[24];
    snprintf(pctBuf, sizeof(pctBuf), "%.0f%%", frac * 100.0f);
    ForgeVec2 pctSize = (resolved.textMode != ForgeProgressTextMode::None)
        ? font.MeasureText(pctBuf, resolved.fontSize) : ForgeVec2(0.0f, 0.0f);

    ForgeRect barBounds = bounds;
    if (resolved.textMode == ForgeProgressTextMode::Right) {
        barBounds.w = std::max(16.0f, bounds.w - pctSize.x - 8.0f);
    } else if (resolved.textMode == ForgeProgressTextMode::Left) {
        barBounds.x += pctSize.x + 8.0f;
        barBounds.w = std::max(16.0f, bounds.w - pctSize.x - 8.0f);
    }

    const float radius = (resolved.cornerRadius > 0.0f) ? resolved.cornerRadius : (barBounds.h * 0.5f);
    if (resolved.trackSkin.IsValid()) {
        DrawSkin(drawList, barBounds.Position(), barBounds.Position() + barBounds.Size(), resolved.trackSkin);
    } else {
        drawList.AddRoundedRect(barBounds.Position(), barBounds.Position() + barBounds.Size(), radius, resolved.trackColor.ToRGBA8());
        const ForgeTheme& theme = c->GetTheme();
        drawList.AddBorderGradient(barBounds.Position(), barBounds.Position() + barBounds.Size(), radius, 1.0f,
                                   ScaleAlpha(theme.border, 0.85f).ToRGBA8(), ScaleAlpha(theme.border, 0.35f).ToRGBA8());
    }

    if (frac > 0.0f) {
        ForgeVec2 fillMax(barBounds.x + std::max(barBounds.h * 0.5f, frac * barBounds.w), barBounds.y + barBounds.h);
        if (resolved.fillSkin.IsValid()) {
            DrawSkin(drawList, barBounds.Position(), fillMax, resolved.fillSkin);
        } else {
            ForgeColor fillBot = ScaleAlpha(resolved.fillColor, 0.72f);
            drawList.AddRoundedRectGradient(barBounds.Position(), fillMax, radius, resolved.fillColor.ToRGBA8(), fillBot.ToRGBA8());
        }
    }

    if (resolved.textMode != ForgeProgressTextMode::None) {
        float textY = CapCenterY(font, bounds.y, bounds.h, resolved.fontSize);
        float textX = barBounds.x + (barBounds.w - pctSize.x) * 0.5f;
        if (resolved.textMode == ForgeProgressTextMode::Right) {
            textX = barBounds.x + barBounds.w + 8.0f;
        } else if (resolved.textMode == ForgeProgressTextMode::Left) {
            textX = bounds.x;
        }
        font.AppendTextToDrawList(&drawList, pctBuf, ForgeVec2(textX, textY), resolved.fontSize, resolved.textColor.ToRGBA8());
    }
}

void ProgressBar(float fraction, const ForgeDimension& width, const ForgeDimension& height, const ForgeColor& barColor, ForgeContext* ctx) {
    ForgeContext* c = ctx ? ctx : GetCurrentContext();
    ForgeProgressBarStyle style = c ? ForgeProgressBarStyle::FromTheme(c->GetTheme()) : ForgeProgressBarStyle{};
    style.fillColor = barColor;
    ProgressBarStyled(fraction, width, height, style, c);
}

bool CollapsingHeader(std::string_view label, bool* isExpanded, ForgeContext* ctx) {
    ForgeContext* c = ctx ? ctx : GetCurrentContext();
    if (!c || !isExpanded) return false;

    ForgeInputState& input = c->GetInput();
    ForgeDrawList& drawList = c->GetDrawList();
    ForgeFont_MSDF& font = c->GetFont();

    ContainerLayoutState* cont = CurrentContainer();
    float w = cont ? cont->contentW : 300.0f;

    ForgeElementConfig config{};
    config.layout.width = ForgeDimension::Grow();
    config.layout.height = ForgeDimension::Px(30.0f);
    c->Element(label, config);

    ForgeVec2 pos = AllocateWidgetSlot(w, 30.0f);
    ForgeRect bounds(pos.x, pos.y, w, 30.0f);
    bool hover = !c->IsDisabled() && CanHover(c, bounds);
    bool clicked = false;

    if (!c->IsDisabled()) {
        c->ConsumeKeyboardFocusRequest(c->GetID(label));
        if (hover && input.mousePressed[0]) {
            *isExpanded = !(*isExpanded);
            clicked = true;
        }
    }

    c->RecordLastItem(c->GetID(label), bounds, hover, false, input.focusedId == c->GetID(label),
                      false, clicked, hover && input.mousePressed[1], hover && input.mousePressed[2]);

    if (IsClippedOut(drawList, bounds)) {
        return *isExpanded;
    }

    const ForgeTheme& theme = c->GetTheme();
    const float alphaScale = c->IsDisabled() ? 0.45f : 1.0f;
    uint32_t bg = ScaleAlpha(hover ? theme.widgetHover : theme.widgetBase, alphaScale).ToRGBA8();
    drawList.AddRoundedRect(bounds.Position(), bounds.Position() + bounds.Size(), 6.0f, bg);
    drawList.AddBorderGradient(bounds.Position(), bounds.Position() + bounds.Size(), 6.0f, 1.0f,
                               ScaleAlpha(theme.border, alphaScale * 0.90f).ToRGBA8(), ScaleAlpha(theme.border, alphaScale * 0.40f).ToRGBA8());

    DrawChevron(drawList, ForgeVec2(bounds.x + 14.0f, bounds.y + bounds.h * 0.5f), 7.0f, *isExpanded ? 1 : 0,
                ScaleAlpha(theme.textMuted, alphaScale).ToRGBA8());

    font.AppendTextToDrawList(&drawList, label.data(), ForgeVec2(bounds.x + 28.0f, CapCenterY(font, bounds.y, bounds.h, 13.0f)), 13.0f,
                              ScaleAlpha(theme.textPrimary, alphaScale).ToRGBA8());

    return *isExpanded;
}

bool CollapsingHeader(std::string_view label, bool defaultOpen, ForgeContext* ctx) {
    ForgeContext* c = ctx ? ctx : GetCurrentContext();
    if (!c) return false;
    bool* state = c->GetBoolState(c->GetID(label), defaultOpen);
    if (!state) return defaultOpen;
    return CollapsingHeader(label, state, c);
}

static size_t g_ModalDepth = 0;

bool ModalDialog(std::string_view title, bool* isOpen, const ForgeDimension& width, const ForgeDimension& height, ForgeContext* ctx) {
    ForgeContext* c = ctx ? ctx : GetCurrentContext();
    if (!c || !isOpen || !*isOpen || g_ContainerStackDepth >= FORGE_MAX_CONTAINER_DEPTH) return false;

    const ForgeID id = c->GetID(title);
    ForgeInputState& input = c->GetInput();
    const float vpW = c->RootWidth() > 0.0f ? c->RootWidth() : 1280.0f;
    const float vpH = c->RootHeight() > 0.0f ? c->RootHeight() : 720.0f;
    const float mw = (width.mode == ForgeSizingMode::Fixed) ? width.value : 360.0f;
    const float mh = (height.mode == ForgeSizingMode::Fixed) ? height.value : 200.0f;
    const float mx = std::max(8.0f, (vpW - mw) * 0.5f);
    const float my = std::max(8.0f, (vpH - mh) * 0.5f);
    const ForgeRect cardRect(mx, my, mw, mh);

    static ForgeID s_ModalId = FORGE_INVALID_ID;
    static uint64_t s_LastModalFrame = 0;
    // Ignore the opening click only on the first frame of a continuous run.
    const bool openingThisFrame = (s_ModalId != id || c->FrameIndex() > s_LastModalFrame + 1);
    const bool outsideClick = input.mousePressed[0] && !cardRect.Contains(input.mousePos);
    if (!openingThisFrame && (input.keyEscape || outsideClick)) {
        if (outsideClick) input.mousePressed[0] = false;
        input.keyEscape = false;
        *isOpen = false;
        s_ModalId = FORGE_INVALID_ID;
        return false;
    }
    s_ModalId = id;
    s_LastModalFrame = c->FrameIndex();

    c->SubmitHoveredWindow(id, ForgeRect(0.0f, 0.0f, vpW, vpH));

    const ForgeTheme& theme = c->GetTheme();
    c->BeginOverlayDraw();
    ForgeDrawList& dl = c->GetDrawList();
    ForgeFont_MSDF& font = c->GetActiveFont();

    dl.AddRect(ForgeVec2(0.0f, 0.0f), ForgeVec2(vpW, vpH), ThemeShadow(theme, 0.55f).ToRGBA8());
    dl.AddShadow(cardRect.Position() + ForgeVec2(0.0f, 8.0f), cardRect.Position() + cardRect.Size() + ForgeVec2(0.0f, 8.0f),
                 8.0f, 20.0f, ThemeShadow(theme, 0.72f).ToRGBA8());
    dl.AddRoundedRectWithBorderGradient(cardRect.Position(), cardRect.Position() + cardRect.Size(), 8.0f,
                                        theme.panelBg.ToRGBA8(), theme.background.ToRGBA8(),
                                        1.0f, theme.border.ToRGBA8(), ScaleAlpha(theme.border, 0.55f).ToRGBA8());

    const float headerH = 32.0f;
    dl.AddRoundedRectEx(cardRect.Position(), ForgeVec2(mx + mw, my + headerH), 8.0f, FORGE_CORNER_TOP, theme.panelHeader.ToRGBA8());
    dl.AddRect(ForgeVec2(mx + 1.0f, my + headerH - 1.0f), ForgeVec2(mx + mw - 1.0f, my + headerH),
               ScaleAlpha(theme.border, 0.65f).ToRGBA8());
    char titleBuf[128];
    const size_t cp = std::min(title.size(), sizeof(titleBuf) - 1);
    if (cp > 0) std::memcpy(titleBuf, title.data(), cp);
    titleBuf[cp] = '\0';
    font.AppendTextToDrawList(&dl, titleBuf, ForgeVec2(mx + 14.0f, CapCenterY(font, my, headerH, 13.0f)),
                              13.0f, theme.textPrimary.ToRGBA8());

    c->RecordDebugRect(id, cardRect);
    PushContainerLayout(mx + 16.0f, my + headerH + 14.0f, std::max(0.0f, mw - 32.0f), theme.itemSpacing, false);
    CurrentContainer()->contentH = std::max(0.0f, mh - headerH - 28.0f);
    CurrentContainer()->heightConcrete = true;
    ++g_ModalDepth;
    c->BeginInputWindow(id, openingThisFrame);
    return true;
}

void EndModalDialog(ForgeContext* ctx) {
    ForgeContext* c = ctx ? ctx : GetCurrentContext();
    if (c) FlushPendingPopup(c);
    if (g_ModalDepth > 0) {
        PopContainerLayout();
        --g_ModalDepth;
        if (c) {
            c->EndInputWindow();
            c->EndOverlayDraw();
        }
    }
}

struct ScrollViewRuntimeState {
    ForgeID id = FORGE_INVALID_ID;
    ForgeRect bounds{};
    float* scrollY = nullptr;
    ForgeScrollbarStyle style{};
    float startY = 0.0f;
};

static ScrollViewRuntimeState g_ScrollViewStack[FORGE_MAX_CONTAINER_DEPTH];
static size_t g_ScrollViewDepth = 0;

bool BeginScrollViewStyled(std::string_view label, const ForgeDimension& width, const ForgeDimension& height, float* scrollY, const ForgeScrollbarStyle& scrollbarStyle, ForgeContext* ctx) {
    ForgeContext* c = ctx ? ctx : GetCurrentContext();
    if (!c || !scrollY) return false;

    ForgeInputState& input = c->GetInput();
    ForgeDrawList& drawList = c->GetDrawList();
    const ForgeScrollbarStyle resolved = ResolveScrollbarStyle(scrollbarStyle, c->GetTheme());

    ContainerLayoutState* cont = CurrentContainer();
    float fallbackW = cont ? cont->contentW : 300.0f;
    float w = (width.mode == ForgeSizingMode::Fixed) ? width.value : fallbackW;
    float h = (height.mode == ForgeSizingMode::Fixed) ? height.value : 400.0f;

    float remainingW = 0.0f;
    float remainingH = 0.0f;
    const bool hasRemainingW = ResolveRemainingRowWidth(cont, &remainingW);
    const bool hasRemainingH = ResolveRemainingColHeight(cont, &remainingH);
    const bool resolvedWidthGrow = (width.mode == ForgeSizingMode::Grow && hasRemainingW);
    const bool resolvedHeightGrow = (height.mode == ForgeSizingMode::Grow && hasRemainingH);
    if (resolvedWidthGrow) w = std::max(0.0f, remainingW);
    if (resolvedHeightGrow) h = std::max(0.0f, remainingH);

    ForgeVec2 pos = AllocateWidgetSlot(w, h);
    ForgeRect bounds(pos.x, pos.y, w, h);
    if (CanHover(c, bounds) && input.scrollDelta.y != 0.0f) {
        *scrollY -= input.scrollDelta.y * c->GetTheme().scrollWheelStep;
        if (*scrollY < 0.0f) *scrollY = 0.0f;
        input.scrollDelta.y = 0.0f;
        if (g_WindowRuntimeDepth > 0) {
            g_WindowRuntimeStack[g_WindowRuntimeDepth - 1].wheelConsumed = true;
        }
    }

    ForgeElementConfig config{};
    config.layout.width = resolvedWidthGrow ? ForgeDimension::Px(w) : width;
    config.layout.height = resolvedHeightGrow ? ForgeDimension::Px(h) : height;
    config.layout.clipContent = true;
    config.layout.direction = ForgeFlexDirection::Column;

    c->Begin(label, config);

    drawList.PushClipRect(ForgeVec4(bounds.x, bounds.y, bounds.x + bounds.w, bounds.y + bounds.h));

    const float sbReserve = (resolved.mode != ForgeScrollbarMode::Hidden) ? (resolved.width + 2.0f) : 0.0f;
    const float startY = bounds.y + 4.0f - *scrollY;

    if (g_ContainerStackDepth < FORGE_MAX_CONTAINER_DEPTH) {
        auto& state = g_ContainerStack[g_ContainerStackDepth++];
        state.startX = bounds.x + 4.0f;
        state.startY = startY;
        state.curX = state.startX;
        state.curY = state.startY;
        state.contentW = std::max(0.0f, bounds.w - 8.0f - sbReserve);
        state.contentH = std::max(0.0f, bounds.h - 8.0f);
        state.maxCrossUsed = 0.0f;
        state.gap = 4.0f;
        state.isRow = false;
        state.alignment = ForgeAlignment::Start;
        state.widthConcrete = (width.mode == ForgeSizingMode::Fixed) || resolvedWidthGrow;
        state.heightConcrete = (height.mode == ForgeSizingMode::Fixed) || resolvedHeightGrow;
    }

    if (g_ScrollViewDepth < FORGE_MAX_CONTAINER_DEPTH) {
        auto& sv = g_ScrollViewStack[g_ScrollViewDepth++];
        sv.id = c->GetID(label);
        sv.bounds = bounds;
        sv.scrollY = scrollY;
        sv.style = resolved;
        sv.startY = startY;
    }

    return true;
}

bool BeginScrollView(std::string_view label, const ForgeDimension& width, const ForgeDimension& height, float* scrollY, ForgeContext* ctx) {
    return BeginScrollViewStyled(label, width, height, scrollY, {}, ctx);
}

void EndScrollView(ForgeContext* ctx) {
    ForgeContext* c = ctx ? ctx : GetCurrentContext();
    if (!c) return;

    float contentH = 0.0f;
    if (g_ContainerStackDepth > 0) {
        contentH = g_ContainerStack[g_ContainerStackDepth - 1].curY - (g_ScrollViewDepth > 0 ? g_ScrollViewStack[g_ScrollViewDepth - 1].startY : 0.0f);
        g_ContainerStackDepth--;
    }

    ForgeDrawList& drawList = c->GetDrawList();
    drawList.PopClipRect();

    if (g_ScrollViewDepth > 0) {
        ScrollViewRuntimeState sv = g_ScrollViewStack[--g_ScrollViewDepth];
        const float viewH = sv.bounds.h;
        const float maxScroll = std::max(0.0f, contentH - viewH + 8.0f);
        if (sv.scrollY && *sv.scrollY > maxScroll) *sv.scrollY = maxScroll;
        if (sv.scrollY && *sv.scrollY < 0.0f) *sv.scrollY = 0.0f;

        const bool showBar = (sv.style.mode == ForgeScrollbarMode::AlwaysShow) ||
                             (sv.style.mode == ForgeScrollbarMode::AutoHide && contentH > viewH);
        if (showBar && sv.style.width > 0.0f && viewH > 0.0f) {
            ForgeInputState& input = c->GetInput();
            const float sbX = sv.bounds.x + sv.bounds.w - sv.style.width;
            ForgeRect trackRect(sbX, sv.bounds.y, sv.style.width, viewH);

            const float ratio = (contentH > 0.0f) ? std::clamp(viewH / contentH, 0.0f, 1.0f) : 1.0f;
            const float thumbH = std::max(sv.style.minThumbSize, std::min(viewH, viewH * ratio));
            const float scrollFrac = (maxScroll > 0.0f && sv.scrollY) ? (*sv.scrollY / maxScroll) : 0.0f;
            const float thumbY = sv.bounds.y + scrollFrac * std::max(0.0f, viewH - thumbH);
            ForgeRect thumbRect(sbX, thumbY, sv.style.width, thumbH);

            const ForgeID sbId = sv.id ^ 0x5C8011BA2ull;
            const bool thumbHovered = (input.activeId == sbId || c->IsInputAllowedForCurrentWindow()) && IsHovered(thumbRect, input.mousePos);
            if (c->IsInputAllowedForCurrentWindow() && thumbHovered && input.mousePressed[0]) {
                input.activeId = sbId;
            }
            if (input.activeId == sbId) {
                if (input.mouseDown[0] && maxScroll > 0.0f && sv.scrollY) {
                    const float trackTravel = std::max(1.0f, viewH - thumbH);
                    *sv.scrollY = std::clamp(*sv.scrollY + (input.mouseDelta.y / trackTravel) * maxScroll, 0.0f, maxScroll);
                } else {
                    input.activeId = FORGE_INVALID_ID;
                }
            }

            if (sv.style.trackSkin.IsValid()) {
                DrawSkin(drawList, trackRect.Position(), trackRect.Position() + trackRect.Size(), sv.style.trackSkin);
            } else {
                drawList.AddRoundedRect(trackRect.Position(), trackRect.Position() + trackRect.Size(), sv.style.rounding, sv.style.trackColor.ToRGBA8());
            }

            const bool isActive = (input.activeId == sbId);
            const ForgeNineSlice& thumbSkin = ((thumbHovered || isActive) && sv.style.thumbHoverSkin.IsValid())
                ? sv.style.thumbHoverSkin : sv.style.thumbSkin;
            if (thumbSkin.IsValid()) {
                DrawSkin(drawList, thumbRect.Position(), thumbRect.Position() + thumbRect.Size(), thumbSkin);
            } else {
                const ForgeColor col = isActive ? sv.style.thumbActiveColor
                                     : (thumbHovered ? sv.style.thumbHoverColor : sv.style.thumbColor);
                drawList.AddRoundedRect(thumbRect.Position(), thumbRect.Position() + thumbRect.Size(), sv.style.rounding, col.ToRGBA8());
            }
        }
    }

    c->End();
}

}
