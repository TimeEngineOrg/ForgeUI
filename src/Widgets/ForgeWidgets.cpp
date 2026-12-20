#include "ForgeUI/Widgets/ForgeWidgets.h"
#include <cstdio>
#include <cstring>
#include <algorithm>

namespace forge {

static inline uint32_t HexRGBA(uint32_t rrggbbaa) noexcept {
    return ForgeColor::FromHex(rrggbbaa).ToRGBA8();
}

static bool IsHovered(const ForgeRect& rect, const ForgeVec2& mousePos) {
    return rect.Contains(mousePos);
}

static bool IsClippedOut(const ForgeDrawList& drawList, const ForgeRect& bounds) {
    const ForgeVec4 clip = drawList.CurrentClipRect();
    return (bounds.x + bounds.w <= clip.x) ||
           (bounds.y + bounds.h <= clip.y) ||
           (bounds.x >= clip.z) ||
           (bounds.y >= clip.w);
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

struct ContainerLayoutState {
    float startX = 0.0f;
    float startY = 0.0f;
    float curX = 0.0f;
    float curY = 0.0f;
    float contentW = 0.0f;
    float gap = 6.0f;
    bool isRow = false;
};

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

static ForgeVec2 AllocateWidgetSlot(float elementWidth, float elementHeight) {
    ContainerLayoutState* cont = CurrentContainer();
    if (cont) {
        ForgeVec2 pos(cont->curX, cont->curY);
        if (cont->isRow) {
            cont->curX += elementWidth + cont->gap;
        } else {
            cont->curY += elementHeight + cont->gap;
        }
        return pos;
    }
    return ForgeVec2(0.0f, 0.0f);
}

bool BeginPanel(std::string_view title, const ForgeDimension& width, const ForgeDimension& height, const ForgePanelStyle& style, ForgeContext* ctx) {
    ForgeContext* c = ctx ? ctx : GetCurrentContext();
    if (!c) return false;

    ForgeElementConfig config{};
    config.layout.width = width;
    config.layout.height = height;
    config.layout.padding = ForgeVec4(12.0f, 12.0f, 12.0f, 12.0f);
    config.layout.gap = 8.0f;
    config.layout.direction = ForgeFlexDirection::Column;

    config.style.backgroundColor = style.bgColor;
    config.style.borderColor = style.borderColor;
    config.style.shadowColor = style.shadowColor;
    config.style.cornerRadius = ForgeVec4(style.cornerRadius, style.cornerRadius, style.cornerRadius, style.cornerRadius);
    config.style.borderWidth = style.borderWidth;
    config.style.shadowBlur = style.shadowBlur;

    c->Begin(title, config);

    if (g_ContainerStackDepth < FORGE_MAX_CONTAINER_DEPTH) {
        auto& state = g_ContainerStack[g_ContainerStackDepth++];
        state.startX = 12.0f;
        state.startY = 12.0f;
        state.curX = state.startX;
        state.curY = state.startY;
        state.contentW = (width.mode == ForgeSizingMode::Fixed) ? (width.value - 24.0f) : 300.0f;
        state.gap = 8.0f;
        state.isRow = false;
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
        g_ContainerStackDepth--;
    }
}

bool BeginWindow(std::string_view title, float* posX, float* posY, float* width, float* height, bool* open, const ForgePanelStyle& style, ForgeContext* ctx) {
    ForgeContext* c = ctx ? ctx : GetCurrentContext();
    if (!c || !posX || !posY || !width || !height) return false;
    if (open && !(*open)) return false;

    ForgeID id = c->GetID(title);
    ForgeInputState& input = c->GetInput();
    ForgeDrawList& drawList = c->GetDrawList();
    ForgeFont_MSDF& font = c->GetFont();

    const float headerH = 28.0f;
    ForgeRect headerRect(*posX, *posY, *width, headerH);
    if (headerRect.Contains(input.mousePos) && input.mousePressed[0]) {
        input.activeId = id;
    }

    if (input.activeId == id) {
        if (input.mouseDown[0]) {
            *posX += input.mouseDelta.x;
            *posY += input.mouseDelta.y;
        } else {
            input.activeId = FORGE_INVALID_ID;
        }
    }

    ForgeRect winRect(*posX, *posY, *width, *height);
    ForgeVec2 winMin = winRect.Position();
    ForgeVec2 winMax = winMin + winRect.Size();

    drawList.AddShadow(winMin + ForgeVec2(0.0f, 3.0f), winMax + ForgeVec2(0.0f, 3.0f), style.cornerRadius, 10.0f, HexRGBA(0x00000055));
    drawList.AddRoundedRect(winMin, winMax, style.cornerRadius, style.bgColor.ToRGBA8());
    drawList.AddRoundedRectEx(headerRect.Position(), headerRect.Position() + headerRect.Size(), style.cornerRadius, FORGE_CORNER_TOP, style.headerColor.ToRGBA8());
    drawList.AddRect(ForgeVec2(*posX, *posY + headerH - 1.0f), ForgeVec2(*posX + *width, *posY + headerH), HexRGBA(0x2D333FFF));
    if (style.borderWidth > 0.0f) {
        drawList.AddBorder(winMin, winMax, style.cornerRadius, style.borderWidth, style.borderColor.ToRGBA8());
    }

    ForgeVec2 titleSize = font.MeasureText(title.data(), 14.0f);
    float titleY = *posY + (headerH - titleSize.y) * 0.5f;
    font.AppendTextToDrawList(&drawList, title.data(), ForgeVec2(*posX + 12.0f, titleY), 14.0f, HexRGBA(0xF1F5F9FF));

    ForgeElementConfig config{};
    config.layout.width = ForgeDimension::Px(*width);
    config.layout.height = ForgeDimension::Px(*height - headerH);
    config.layout.padding = ForgeVec4(12.0f, 12.0f, 12.0f, 12.0f);
    config.layout.gap = 8.0f;
    config.layout.direction = ForgeFlexDirection::Column;

    c->Begin(title, config);

    if (g_ContainerStackDepth < FORGE_MAX_CONTAINER_DEPTH) {
        auto& state = g_ContainerStack[g_ContainerStackDepth++];
        state.startX = *posX + 12.0f;
        state.startY = *posY + headerH + 10.0f;
        state.curX = state.startX;
        state.curY = state.startY;
        state.contentW = *width - 24.0f;
        state.gap = 8.0f;
        state.isRow = false;
    }

    return true;
}

void EndWindow(ForgeContext* ctx) {
    EndPanel(ctx);
}

bool Button(std::string_view label, const ForgeDimension& width, const ForgeDimension& height, const ForgeButtonStyle& style, ForgeContext* ctx) {
    ForgeContext* c = ctx ? ctx : GetCurrentContext();
    if (!c) return false;

    ForgeID id = c->GetID(label);
    ForgeInputState& input = c->GetInput();
    ForgeDrawList& drawList = c->GetDrawList();
    ForgeFont_MSDF& font = c->GetFont();

    ContainerLayoutState* cont = CurrentContainer();
    ForgeVec2 textSize(0.0f, 0.0f);
    bool measuredText = false;
    float elementWidth = 0.0f;
    if (width.mode == ForgeSizingMode::Fixed) {
        elementWidth = width.value;
    } else if (width.mode == ForgeSizingMode::Grow && cont) {
        elementWidth = cont->contentW;
    } else {
        textSize = font.MeasureText(label.data(), style.fontSize);
        measuredText = true;
        elementWidth = textSize.x + style.paddingX * 2.0f;
    }
    float elementHeight = (height.mode == ForgeSizingMode::Fixed) ? height.value : 30.0f;

    ForgeElementConfig config{};
    config.layout.width = ForgeDimension::Px(elementWidth);
    config.layout.height = ForgeDimension::Px(elementHeight);

    c->Element(label, config);

    ForgeVec2 pos = AllocateWidgetSlot(elementWidth, elementHeight);
    ForgeRect bounds(pos.x, pos.y, elementWidth, elementHeight);

    bool hovered = IsHovered(bounds, input.mousePos);
    bool clicked = false;

    if (hovered) {
        input.hotId = id;
        if (input.mousePressed[0]) {
            input.activeId = id;
        }
    }

    if (input.activeId == id) {
        if (input.mouseReleased[0]) {
            if (hovered) {
                clicked = true;
            }
            input.activeId = FORGE_INVALID_ID;
        }
    }

    if (IsClippedOut(drawList, bounds)) {
        return clicked;
    }

    if (!measuredText) {
        textSize = font.MeasureText(label.data(), style.fontSize);
    }

    ForgeColor bg = style.normalBg;
    if (input.activeId == id) {
        bg = style.activeBg;
    } else if (hovered) {
        bg = style.hoveredBg;
    }

    drawList.AddRoundedRect(bounds.Position(), bounds.Position() + bounds.Size(), style.cornerRadius, bg.ToRGBA8());
    if (style.borderWidth > 0.0f) {
        drawList.AddBorder(bounds.Position(), bounds.Position() + bounds.Size(), style.cornerRadius, style.borderWidth, style.borderColor.ToRGBA8());
    }

    float textX = bounds.x + (bounds.w - textSize.x) * 0.5f;
    float textY = bounds.y + (bounds.h - textSize.y) * 0.5f;
    font.AppendTextToDrawList(&drawList, label.data(), ForgeVec2(textX, textY), style.fontSize, style.textColor.ToRGBA8());

    return clicked;
}

void Label(std::string_view text, float fontSize, const ForgeColor& color, ForgeContext* ctx) {
    ForgeContext* c = ctx ? ctx : GetCurrentContext();
    if (!c) return;

    ForgeDrawList& drawList = c->GetDrawList();
    ForgeFont_MSDF& font = c->GetFont();

    ForgeVec2 textSize = font.MeasureText(text.data(), fontSize);

    ForgeElementConfig config{};
    config.layout.width = ForgeDimension::Px(textSize.x);
    config.layout.height = ForgeDimension::Px(textSize.y);

    c->Element(text, config);

    ForgeVec2 pos = AllocateWidgetSlot(textSize.x, textSize.y);
    ForgeRect bounds(pos.x, pos.y, textSize.x, textSize.y);
    if (!IsClippedOut(drawList, bounds)) {
        font.AppendTextToDrawList(&drawList, text.data(), pos, fontSize, color.ToRGBA8());
    }
}

bool SliderFloat(std::string_view label, float* value, float min, float max, const ForgeDimension& width, const ForgeSliderStyle& style, ForgeContext* ctx) {
    ForgeContext* c = ctx ? ctx : GetCurrentContext();
    if (!c || !value) return false;

    ForgeID id = c->GetID(label);
    ForgeInputState& input = c->GetInput();
    ForgeDrawList& drawList = c->GetDrawList();
    ForgeFont_MSDF& font = c->GetFont();

    ContainerLayoutState* cont = CurrentContainer();
    float fallbackW = cont ? cont->contentW : 200.0f;
    float w = (width.mode == ForgeSizingMode::Fixed) ? width.value : fallbackW;
    float h = style.height;

    ForgeElementConfig config{};
    config.layout.width = ForgeDimension::Px(w);
    config.layout.height = ForgeDimension::Px(h);

    c->Element(label, config);

    ForgeVec2 pos = AllocateWidgetSlot(w, h);
    ForgeRect bounds(pos.x, pos.y, w, h);

    bool hovered = IsHovered(bounds, input.mousePos);
    bool changed = false;

    if (input.mousePressed[0] && hovered) {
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
        }
    }

    if (IsClippedOut(drawList, bounds)) {
        return changed;
    }

    float range = max - min;
    float normVal = (range != 0.0f) ? ((*value - min) / range) : 0.0f;
    normVal = std::clamp(normVal, 0.0f, 1.0f);

    drawList.AddRoundedRect(bounds.Position(), bounds.Position() + bounds.Size(), style.cornerRadius, style.trackBg.ToRGBA8());

    ForgeVec2 fillMax(bounds.x + normVal * bounds.w, bounds.y + bounds.h);
    if (fillMax.x > bounds.x + 1.0f) {
        drawList.AddRoundedRect(bounds.Position(), fillMax, style.cornerRadius, style.fillBg.ToRGBA8());
    }

    float thumbX = bounds.x + normVal * (bounds.w - style.thumbWidth);
    ForgeVec2 thumbMin(thumbX, bounds.y);
    ForgeVec2 thumbMax(thumbX + style.thumbWidth, bounds.y + bounds.h);
    ForgeColor thumbCol = (input.activeId == id || hovered) ? style.thumbHoverBg : style.thumbBg;
    drawList.AddRoundedRect(thumbMin, thumbMax, style.cornerRadius, thumbCol.ToRGBA8());

    char buf[96];
    snprintf(buf, sizeof(buf), "%s: %.2f", label.data(), *value);
    ForgeVec2 txtSize = font.MeasureText(buf, style.fontSize);
    ForgeVec2 textPos(bounds.x + 8.0f, bounds.y + (bounds.h - txtSize.y) * 0.5f);
    font.AppendTextToDrawList(&drawList, buf, textPos, style.fontSize, style.textColor.ToRGBA8());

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

    ForgeInputState& input = c->GetInput();
    ForgeDrawList& drawList = c->GetDrawList();
    ForgeFont_MSDF& font = c->GetFont();

    ForgeVec2 textSize = font.MeasureText(label.data(), style.fontSize);
    float totalW = style.boxSize + 8.0f + textSize.x;
    float totalH = std::max(style.boxSize, textSize.y);

    ForgeElementConfig config{};
    config.layout.width = ForgeDimension::Px(totalW);
    config.layout.height = ForgeDimension::Px(totalH);

    c->Element(label, config);

    ForgeVec2 pos = AllocateWidgetSlot(totalW, totalH);
    ForgeRect bounds(pos.x, pos.y, totalW, totalH);
    bool hovered = IsHovered(bounds, input.mousePos);
    bool changed = false;

    if (hovered && input.mousePressed[0]) {
        *value = !(*value);
        changed = true;
    }

    if (IsClippedOut(drawList, bounds)) {
        return changed;
    }

    ForgeVec2 boxMin(bounds.x, bounds.y + (totalH - style.boxSize) * 0.5f);
    ForgeVec2 boxMax(boxMin.x + style.boxSize, boxMin.y + style.boxSize);

    uint32_t boxFill = *value ? style.checkColor.ToRGBA8() : style.boxBg.ToRGBA8();
    uint32_t borderCol = (hovered || *value) ? style.checkColor.ToRGBA8() : style.borderColor.ToRGBA8();
    drawList.AddRoundedRect(boxMin, boxMax, style.cornerRadius, boxFill);
    drawList.AddBorder(boxMin, boxMax, style.cornerRadius, style.borderWidth, borderCol);

    if (*value) {
        ForgeVec2 p0(boxMin.x + style.boxSize * 0.24f, boxMin.y + style.boxSize * 0.52f);
        ForgeVec2 p1(boxMin.x + style.boxSize * 0.43f, boxMin.y + style.boxSize * 0.72f);
        ForgeVec2 p2(boxMin.x + style.boxSize * 0.77f, boxMin.y + style.boxSize * 0.30f);
        uint32_t markCol = HexRGBA(0xFFFFFFFF);
        drawList.AddLine(p0, p1, 1.9f, markCol);
        drawList.AddLine(p1, p2, 1.9f, markCol);
    }

    ForgeVec2 textPos(boxMax.x + 8.0f, bounds.y + (totalH - textSize.y) * 0.5f);
    font.AppendTextToDrawList(&drawList, label.data(), textPos, style.fontSize, style.textColor.ToRGBA8());

    return changed;
}

bool TextInput(std::string_view label, char* buffer, size_t bufferCapacity, const ForgeDimension& width, ForgeContext* ctx) {
    ForgeContext* c = ctx ? ctx : GetCurrentContext();
    if (!c || !buffer || bufferCapacity == 0) return false;

    ForgeID id = c->GetID(label);
    ForgeInputState& input = c->GetInput();
    ForgeDrawList& drawList = c->GetDrawList();
    ForgeFont_MSDF& font = c->GetFont();

    ContainerLayoutState* cont = CurrentContainer();
    float fallbackW = cont ? cont->contentW : 200.0f;
    float totalW = (width.mode == ForgeSizingMode::Fixed) ? width.value : fallbackW;
    float h = 26.0f;

    ForgeVec2 labelSize = (!label.empty()) ? font.MeasureText(label.data(), 13.0f) : ForgeVec2(0.0f, 0.0f);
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
    bool hovered = IsHovered(bounds, input.mousePos);

    if (hovered && input.mousePressed[0]) {
        input.focusedId = id;
    }

    bool modified = false;
    if (input.focusedId == id) {
        size_t len = std::strlen(buffer);
        if (input.keyBackspace && len > 0) {
            buffer[len - 1] = '\0';
            modified = true;
        }

        if (input.textInputLength > 0 && len + input.textInputLength < bufferCapacity) {
            for (uint8_t i = 0; i < input.textInputLength; ++i) {
                buffer[len + i] = input.textInputBuffer[i];
            }
            buffer[len + input.textInputLength] = '\0';
            modified = true;
        }
    }

    if (IsClippedOut(drawList, fullBounds)) {
        return modified;
    }

    bool focused = (input.focusedId == id);
    uint32_t bg = focused ? HexRGBA(0x1E293BFF) : HexRGBA(0x151922FF);
    uint32_t border = focused ? HexRGBA(0x38BDF8FF) : HexRGBA(0x2A3242FF);
    drawList.AddRoundedRect(bounds.Position(), bounds.Position() + bounds.Size(), 4.0f, bg);
    drawList.AddBorder(bounds.Position(), bounds.Position() + bounds.Size(), 4.0f, 1.0f, border);

    ForgeVec2 txtSize = font.MeasureText(buffer, 13.0f);
    ForgeVec2 textPos(bounds.x + 8.0f, bounds.y + (bounds.h - txtSize.y) * 0.5f);
    drawList.PushClipRect(ForgeVec4(bounds.x + 4.0f, bounds.y, bounds.x + bounds.w - 4.0f, bounds.y + bounds.h));
    font.AppendTextToDrawList(&drawList, buffer, textPos, 13.0f, HexRGBA(0xF1F5F9FF));
    if (focused) {
        ForgeVec2 curMin(textPos.x + txtSize.x + 1.0f, bounds.y + 4.0f);
        ForgeVec2 curMax(curMin.x + 1.5f, bounds.y + bounds.h - 4.0f);
        drawList.AddRect(curMin, curMax, HexRGBA(0xFFFFFFFF));
    }
    drawList.PopClipRect();

    if (drawLabel) {
        font.AppendTextToDrawList(&drawList, label.data(), labelPos, 13.0f, HexRGBA(0xCBD5E1FF));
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
    ForgeDrawList& drawList = c->GetDrawList();
    ForgeFont_MSDF& font = c->GetFont();

    float w = g_PendingPopup.bounds.w;
    float h = g_PendingPopup.bounds.h;
    float startY = g_PendingPopup.bounds.y + h + 2.0f;
    float itemH = 26.0f;
    float totalPopupH = static_cast<float>(g_PendingPopup.itemCount) * itemH;
    ForgeRect fullMenuRect(g_PendingPopup.bounds.x, startY, w, totalPopupH);
    ForgeVec2 mMin = fullMenuRect.Position();
    ForgeVec2 mMax = mMin + fullMenuRect.Size();

    drawList.AddShadow(mMin + ForgeVec2(0.0f, 3.0f), mMax + ForgeVec2(0.0f, 3.0f), 4.0f, 8.0f, HexRGBA(0x00000080));
    drawList.AddRoundedRect(mMin, mMax, 4.0f, HexRGBA(0x11151DFF));
    drawList.AddBorder(mMin, mMax, 4.0f, 1.0f, HexRGBA(0x2A3242FF));

    for (size_t i = 0; i < g_PendingPopup.itemCount; ++i) {
        ForgeRect itemRect(g_PendingPopup.bounds.x + 2.0f, startY + static_cast<float>(i) * itemH + 1.0f, w - 4.0f, itemH - 2.0f);
        bool itemHover = IsHovered(itemRect, input.mousePos);
        bool isSelected = g_PendingPopup.selectedIndex && (*g_PendingPopup.selectedIndex == static_cast<int32_t>(i));

        if (itemHover) {
            drawList.AddRoundedRect(itemRect.Position(), itemRect.Position() + itemRect.Size(), 3.0f, HexRGBA(0x2D5A9EFF));
        } else if (isSelected) {
            drawList.AddRoundedRect(itemRect.Position(), itemRect.Position() + itemRect.Size(), 3.0f, HexRGBA(0x24344DFF));
        }

        ForgeVec2 txtSize = font.MeasureText(g_PendingPopup.items[i].text, 13.0f);
        float textY = itemRect.y + (itemRect.h - txtSize.y) * 0.5f;
        font.AppendTextToDrawList(&drawList, g_PendingPopup.items[i].text, ForgeVec2(itemRect.x + 8.0f, textY), 13.0f, HexRGBA(0xF1F5F9FF));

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

    ContainerLayoutState* cont = CurrentContainer();
    float fallbackW = cont ? cont->contentW : 200.0f;
    float totalW = (width.mode == ForgeSizingMode::Fixed) ? width.value : fallbackW;
    float h = 26.0f;

    ForgeVec2 labelSize = (!label.empty()) ? font.MeasureText(label.data(), 13.0f) : ForgeVec2(0.0f, 0.0f);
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
    bool hovered = IsHovered(bounds, input.mousePos);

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

    uint32_t bg = (hovered || *isOpen) ? HexRGBA(0x262E3FFF) : HexRGBA(0x1D2330FF);
    uint32_t border = *isOpen ? HexRGBA(0x38BDF8FF) : HexRGBA(0x2A3242FF);
    drawList.AddRoundedRect(bounds.Position(), bounds.Position() + bounds.Size(), 4.0f, bg);
    drawList.AddBorder(bounds.Position(), bounds.Position() + bounds.Size(), 4.0f, 1.0f, border);

    const char* current = (*selectedIndex >= 0 && static_cast<size_t>(*selectedIndex) < itemCount) ? items[*selectedIndex] : "Select...";
    ForgeVec2 curTxtSize = font.MeasureText(current, 13.0f);
    font.AppendTextToDrawList(&drawList, current, ForgeVec2(bounds.x + 8.0f, bounds.y + (bounds.h - curTxtSize.y) * 0.5f), 13.0f, HexRGBA(0xF1F5F9FF));

    DrawChevron(drawList, ForgeVec2(bounds.x + bounds.w - 13.0f, bounds.y + bounds.h * 0.5f), 7.5f, *isOpen ? 2 : 1, HexRGBA(0x94A3B8FF));

    if (drawLabel) {
        font.AppendTextToDrawList(&drawList, label.data(), labelPos, 13.0f, HexRGBA(0xCBD5E1FF));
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
    config.layout.height = ForgeDimension::Px(32.0f);
    config.layout.direction = ForgeFlexDirection::Row;
    config.layout.gap = 4.0f;
    c->Begin(id, config);

    ContainerLayoutState* cont = CurrentContainer();
    float totalW = cont ? cont->contentW : 300.0f;
    ForgeVec2 startPos = AllocateWidgetSlot(totalW, 32.0f);

    bool changed = false;
    float tabW = (totalW - (static_cast<float>(tabCount - 1) * 4.0f)) / static_cast<float>(tabCount);
    float curX = startPos.x;

    // Baseline divider strip underneath tabs
    drawList.AddRect(ForgeVec2(startPos.x, startPos.y + 27.0f), ForgeVec2(startPos.x + totalW, startPos.y + 28.0f), HexRGBA(0x242E40FF));

    for (size_t i = 0; i < tabCount; ++i) {
        ForgeRect tabRect(curX, startPos.y, tabW, 28.0f);

        bool active = (*selectedTab == static_cast<int32_t>(i));
        bool hover = IsHovered(tabRect, input.mousePos);

        ForgeColor activeCol(0.055f, 0.580f, 0.855f, 1.0f);
        ForgeColor hoverCol(0.129f, 0.173f, 0.247f, 1.0f);
        ForgeColor normalCol(0.082f, 0.110f, 0.157f, 1.0f);
        ForgeColor col = active ? activeCol : (hover ? hoverCol : normalCol);

        drawList.AddRoundedRectEx(tabRect.Position(), tabRect.Position() + tabRect.Size(), 4.0f, FORGE_CORNER_TOP, col.ToRGBA8());

        ForgeVec2 txtSize = font.MeasureText(tabNames[i], 12.0f);
        float tx = tabRect.x + (tabW - txtSize.x) * 0.5f;
        float ty = tabRect.y + (28.0f - txtSize.y) * 0.5f;
        uint32_t txtCol = active ? HexRGBA(0xFFFFFFFF) : HexRGBA(0xCBD5E1FF);
        font.AppendTextToDrawList(&drawList, tabNames[i], ForgeVec2(tx, ty), 12.0f, txtCol);

        if (hover && input.mousePressed[0]) {
            *selectedTab = static_cast<int32_t>(i);
            changed = true;
        }

        curX += tabW + 4.0f;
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
    config.layout.height = ForgeDimension::Px(84.0f);
    config.layout.direction = ForgeFlexDirection::Column;
    config.layout.gap = 4.0f;
    c->Begin(label, config);

    ForgeVec2 pos = AllocateWidgetSlot(w, 22.0f);
    ForgeRect preview(pos.x, pos.y, 32.0f, 18.0f);
    drawList.AddRoundedRect(preview.Position(), preview.Position() + preview.Size(), 3.0f, color->ToRGBA8());
    drawList.AddBorder(preview.Position(), preview.Position() + preview.Size(), 3.0f, 1.0f, HexRGBA(0x475569FF));
    ForgeVec2 labelSize = font.MeasureText(label.data(), 13.0f);
    font.AppendTextToDrawList(&drawList, label.data(), ForgeVec2(pos.x + 40.0f, pos.y + (18.0f - labelSize.y) * 0.5f), 13.0f, HexRGBA(0xF1F5F9FF));

    bool chgR = SliderFloat("R", &color->r, 0.0f, 1.0f, ForgeDimension::Px(w), {}, c);
    bool chgG = SliderFloat("G", &color->g, 0.0f, 1.0f, ForgeDimension::Px(w), {}, c);
    bool chgB = SliderFloat("B", &color->b, 0.0f, 1.0f, ForgeDimension::Px(w), {}, c);

    c->End();
    return chgR || chgG || chgB;
}

void ProgressBar(float fraction, const ForgeDimension& width, const ForgeDimension& height, const ForgeColor& barColor, ForgeContext* ctx) {
    ForgeContext* c = ctx ? ctx : GetCurrentContext();
    if (!c) return;

    ForgeDrawList& drawList = c->GetDrawList();

    ContainerLayoutState* cont = CurrentContainer();
    float fallbackW = cont ? cont->contentW : 200.0f;
    float w = (width.mode == ForgeSizingMode::Fixed) ? width.value : fallbackW;
    float h = (height.mode == ForgeSizingMode::Fixed) ? height.value : 16.0f;

    ForgeElementConfig config{};
    config.layout.width = ForgeDimension::Px(w);
    config.layout.height = ForgeDimension::Px(h);
    c->Element("ProgressBar", config);

    ForgeVec2 pos = AllocateWidgetSlot(w, h);
    ForgeRect bounds(pos.x, pos.y, w, h);
    if (IsClippedOut(drawList, bounds)) return;

    drawList.AddRoundedRect(bounds.Position(), bounds.Position() + bounds.Size(), 4.0f, HexRGBA(0x151922FF));

    float frac = std::clamp(fraction, 0.0f, 1.0f);
    if (frac > 0.0f) {
        ForgeVec2 fillMax(bounds.x + frac * bounds.w, bounds.y + bounds.h);
        drawList.AddRoundedRect(bounds.Position(), fillMax, 4.0f, barColor.ToRGBA8());
    }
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
    config.layout.height = ForgeDimension::Px(26.0f);
    c->Element(label, config);

    ForgeVec2 pos = AllocateWidgetSlot(w, 26.0f);
    ForgeRect bounds(pos.x, pos.y, w, 26.0f);
    bool hover = IsHovered(bounds, input.mousePos);

    if (hover && input.mousePressed[0]) {
        *isExpanded = !(*isExpanded);
    }

    if (IsClippedOut(drawList, bounds)) {
        return *isExpanded;
    }

    uint32_t bg = hover ? HexRGBA(0x262E3FFF) : HexRGBA(0x1D2330FF);
    drawList.AddRoundedRect(bounds.Position(), bounds.Position() + bounds.Size(), 4.0f, bg);

    DrawChevron(drawList, ForgeVec2(bounds.x + 12.0f, bounds.y + bounds.h * 0.5f), 7.5f, *isExpanded ? 1 : 0, HexRGBA(0x94A3B8FF));

    ForgeVec2 txtSize = font.MeasureText(label.data(), 13.0f);
    font.AppendTextToDrawList(&drawList, label.data(), ForgeVec2(bounds.x + 25.0f, bounds.y + (bounds.h - txtSize.y) * 0.5f), 13.0f, HexRGBA(0xF1F5F9FF));

    return *isExpanded;
}

bool ModalDialog(std::string_view title, bool* isOpen, const ForgeDimension& width, const ForgeDimension& height, ForgeContext* ctx) {
    ForgeContext* c = ctx ? ctx : GetCurrentContext();
    if (!c || !isOpen || !(*isOpen)) return false;

    ForgeDrawList& drawList = c->GetDrawList();

    drawList.AddRect(ForgeVec2(0.0f, 0.0f), ForgeVec2(c->RootWidth() > 0.0f ? c->RootWidth() : 1920.0f, c->RootHeight() > 0.0f ? c->RootHeight() : 1080.0f), HexRGBA(0x00000099));

    return BeginPanel(title, width, height, {}, c);
}

void EndModalDialog(ForgeContext* ctx) {
    EndPanel(ctx);
}

bool BeginScrollView(std::string_view label, const ForgeDimension& width, const ForgeDimension& height, float* scrollY, ForgeContext* ctx) {
    ForgeContext* c = ctx ? ctx : GetCurrentContext();
    if (!c || !scrollY) return false;

    ForgeInputState& input = c->GetInput();
    ForgeDrawList& drawList = c->GetDrawList();

    ContainerLayoutState* cont = CurrentContainer();
    float fallbackW = cont ? cont->contentW : 300.0f;
    float w = (width.mode == ForgeSizingMode::Fixed) ? width.value : fallbackW;
    float h = (height.mode == ForgeSizingMode::Fixed) ? height.value : 400.0f;

    ForgeVec2 pos = AllocateWidgetSlot(w, h);
    ForgeRect bounds(pos.x, pos.y, w, h);
    if (IsHovered(bounds, input.mousePos)) {
        *scrollY += input.scrollDelta.y * 20.0f;
        if (*scrollY < 0.0f) *scrollY = 0.0f;
    }

    ForgeElementConfig config{};
    config.layout.width = width;
    config.layout.height = height;
    config.layout.clipContent = true;
    config.layout.direction = ForgeFlexDirection::Column;

    c->Begin(label, config);

    drawList.PushClipRect(ForgeVec4(bounds.x, bounds.y, bounds.x + bounds.w, bounds.y + bounds.h));

    if (g_ContainerStackDepth < FORGE_MAX_CONTAINER_DEPTH) {
        auto& state = g_ContainerStack[g_ContainerStackDepth++];
        state.startX = bounds.x + 4.0f;
        state.startY = bounds.y + 4.0f - *scrollY;
        state.curX = state.startX;
        state.curY = state.startY;
        state.contentW = bounds.w - 8.0f;
        state.gap = 4.0f;
        state.isRow = false;
    }

    return true;
}

void EndScrollView(ForgeContext* ctx) {
    ForgeContext* c = ctx ? ctx : GetCurrentContext();
    if (!c) return;

    c->GetDrawList().PopClipRect();
    c->End();

    if (g_ContainerStackDepth > 0) {
        g_ContainerStackDepth--;
    }
}

}
