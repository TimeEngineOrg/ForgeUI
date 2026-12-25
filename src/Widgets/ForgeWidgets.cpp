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
        state.gap = gap;
        state.isRow = isRow;
    }
}

void PopContainerLayout() noexcept {
    if (g_ContainerStackDepth > 0) {
        g_ContainerStackDepth--;
    }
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

    const float headerH = 38.0f;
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

    drawList.AddShadow(winMin + ForgeVec2(0.0f, 6.0f), winMax + ForgeVec2(0.0f, 6.0f), style.cornerRadius, style.shadowBlur, style.shadowColor.ToRGBA8());
    drawList.AddRoundedRectWithBorderGradient(winMin, winMax, style.cornerRadius,
                                              style.bgColor.ToRGBA8(), style.bgBottomColor.ToRGBA8(),
                                              style.borderWidth, style.borderColor.ToRGBA8(), style.borderBottomColor.ToRGBA8());
    drawList.AddRoundedRectEx(headerRect.Position(), headerRect.Position() + headerRect.Size(), style.cornerRadius, FORGE_CORNER_TOP, style.headerColor.ToRGBA8());
    drawList.AddRect(ForgeVec2(*posX + 1.0f, *posY + headerH - 1.0f), ForgeVec2(*posX + *width - 1.0f, *posY + headerH), HexRGBA(0xFFFFFF12));

    float titleY = CapCenterY(font, *posY, headerH, 13.5f);
    font.AppendTextToDrawList(&drawList, title.data(), ForgeVec2(*posX + 16.0f, titleY), 13.5f, HexRGBA(0xF5F7FAFF));

    ForgeElementConfig config{};
    config.layout.width = ForgeDimension::Px(*width);
    config.layout.height = ForgeDimension::Px(*height - headerH);
    config.layout.padding = ForgeVec4(16.0f, 14.0f, 16.0f, 14.0f);
    config.layout.gap = 10.0f;
    config.layout.direction = ForgeFlexDirection::Column;

    c->Begin(title, config);

    if (g_ContainerStackDepth < FORGE_MAX_CONTAINER_DEPTH) {
        auto& state = g_ContainerStack[g_ContainerStackDepth++];
        state.startX = *posX + 16.0f;
        state.startY = *posY + headerH + 14.0f;
        state.curX = state.startX;
        state.curY = state.startY;
        state.contentW = *width - 32.0f;
        state.gap = 10.0f;
        state.isRow = false;
    }

    return true;
}

void EndWindow(ForgeContext* ctx) {
    EndPanel(ctx);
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

    if (!c->GetDrawCache().BeginRegion(panelId, key, c->GetDrawList(), c->FrameIndex())) {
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

    ForgeVec2 pos = AllocateWidgetSlot(elementWidth, elementHeight);
    ForgeRect bounds(pos.x, pos.y, elementWidth, elementHeight);

    const bool clippedOut = IsClippedOut(drawList, bounds);
    if (clippedOut && input.activeId == FORGE_INVALID_ID) {
        return false;
    }

    ForgeID id = c->GetID(label);
    const bool disabled = c->IsDisabled();
    bool hovered = !clippedOut && !disabled && IsHovered(bounds, input.mousePos);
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
        textSize = font.MeasureText(label.data(), style.fontSize);
    }

    ForgeColor bg = style.normalBg;
    if (!disabled) {
        if (input.activeId == id) {
            bg = style.activeBg;
        } else if (hovered) {
            bg = style.hoveredBg;
        }
    }
    const float alphaScale = disabled ? 0.45f : 1.0f;
    bg = ScaleAlpha(bg, alphaScale);

    ForgeColor bgBot = ScaleAlpha(bg, 0.58f);
    if (style.borderWidth > 0.0f) {
        ForgeColor rimTop = ScaleAlpha(style.borderColor, alphaScale);
        ForgeColor rimBot = ScaleAlpha(rimTop, 0.42f);
        drawList.AddRoundedRectWithBorderGradient(bounds.Position(), bounds.Position() + bounds.Size(), style.cornerRadius,
                                                  bg.ToRGBA8(), bgBot.ToRGBA8(), style.borderWidth, rimTop.ToRGBA8(), rimBot.ToRGBA8());
    } else {
        drawList.AddRoundedRectGradient(bounds.Position(), bounds.Position() + bounds.Size(), style.cornerRadius, bg.ToRGBA8(), bgBot.ToRGBA8());
    }

    float textX = bounds.x + (bounds.w - textSize.x) * 0.5f;
    float textY = CapCenterY(font, bounds.y, bounds.h, style.fontSize);
    font.AppendTextToDrawList(&drawList, label.data(), ForgeVec2(textX, textY), style.fontSize,
                              ScaleAlpha(style.textColor, alphaScale).ToRGBA8());
    c->MaybeDrawFocusRing(bounds, style.cornerRadius, input.focusedId == id);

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
        const ForgeColor finalColor = c->IsDisabled() ? ScaleAlpha(color, 0.45f) : color;
        font.AppendTextToDrawList(&drawList, text.data(), pos, fontSize, finalColor.ToRGBA8());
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

    bool hovered = !disabled && IsHovered(bounds, input.mousePos);
    bool changed = false;
    bool deactivatedAfterEdit = false;

    if (!disabled) {
        c->ConsumeKeyboardFocusRequest(id);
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

    const float alphaScale = disabled ? 0.45f : 1.0f;
    float range = max - min;
    float normVal = (range != 0.0f) ? ((*value - min) / range) : 0.0f;
    normVal = std::clamp(normVal, 0.0f, 1.0f);

    drawList.AddRoundedRect(bounds.Position(), bounds.Position() + bounds.Size(), style.cornerRadius,
                            ScaleAlpha(style.trackBg, alphaScale).ToRGBA8());

    float fillW = normVal * bounds.w;
    if (fillW > 2.0f) {
        ForgeVec2 fillMax(bounds.x + fillW, bounds.y + bounds.h);
        ForgeColor fillTop = (hovered || input.activeId == id) ? ScaleAlpha(style.fillBg, 1.25f * alphaScale) : ScaleAlpha(style.fillBg, alphaScale);
        ForgeColor fillBot = ScaleAlpha(fillTop, 0.72f);
        drawList.AddRoundedRectGradient(bounds.Position(), fillMax, style.cornerRadius, fillTop.ToRGBA8(), fillBot.ToRGBA8());
    }

    drawList.AddBorderGradient(bounds.Position(), bounds.Position() + bounds.Size(), style.cornerRadius, 1.0f,
                               HexRGBA(hovered || input.activeId == id ? 0xFFFFFF2A : 0xFFFFFF18), HexRGBA(0xFFFFFF0B));

    // Sleek inset indicator pill at fill edge instead of a full-height block cutting through text.
    float thumbX = std::clamp(bounds.x + fillW - style.thumbWidth * 0.5f, bounds.x + 3.0f, bounds.x + bounds.w - style.thumbWidth - 3.0f);
    ForgeVec2 thumbMin(thumbX, bounds.y + 4.0f);
    ForgeVec2 thumbMax(thumbX + style.thumbWidth, bounds.y + bounds.h - 4.0f);
    ForgeColor thumbCol = ScaleAlpha((input.activeId == id || hovered) ? style.thumbHoverBg : style.thumbBg, alphaScale);
    drawList.AddRoundedRect(thumbMin, thumbMax, style.thumbWidth * 0.5f, thumbCol.ToRGBA8());

    // Ergonomic split layout: label left-aligned, tabular numeric value right-aligned.
    char valBuf[48];
    snprintf(valBuf, sizeof(valBuf), "%.2f", *value);
    ForgeVec2 valSize = font.MeasureText(valBuf, style.fontSize);
    float textY = CapCenterY(font, bounds.y, bounds.h, style.fontSize);
    font.AppendTextToDrawList(&drawList, label.data(), ForgeVec2(bounds.x + 10.0f, textY), style.fontSize,
                              ScaleAlpha(style.textColor, alphaScale).ToRGBA8());
    font.AppendTextToDrawList(&drawList, valBuf, ForgeVec2(bounds.x + bounds.w - valSize.x - 10.0f, textY), style.fontSize,
                              ScaleAlpha(ForgeColor(1.0f, 1.0f, 1.0f, 1.0f), alphaScale).ToRGBA8());
    c->MaybeDrawFocusRing(bounds, style.cornerRadius, input.focusedId == id);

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

    ForgeVec2 textSize = font.MeasureText(label.data(), style.fontSize);
    float totalW = style.boxSize + 8.0f + textSize.x;
    float totalH = std::max(style.boxSize, textSize.y);

    ForgeElementConfig config{};
    config.layout.width = ForgeDimension::Px(totalW);
    config.layout.height = ForgeDimension::Px(totalH);

    c->Element(id, config);

    ForgeVec2 pos = AllocateWidgetSlot(totalW, totalH);
    ForgeRect bounds(pos.x, pos.y, totalW, totalH);
    bool hovered = !disabled && IsHovered(bounds, input.mousePos);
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

    const float alphaScale = disabled ? 0.45f : 1.0f;
    ForgeVec2 boxMin(bounds.x, bounds.y + (totalH - style.boxSize) * 0.5f);
    ForgeVec2 boxMax(boxMin.x + style.boxSize, boxMin.y + style.boxSize);

    uint32_t boxFill = ScaleAlpha(*value ? style.checkColor : style.boxBg, alphaScale).ToRGBA8();
    uint32_t borderTop = *value ? HexRGBA(0xFFFFFF40) : (hovered ? HexRGBA(0xFFFFFF55) : ScaleAlpha(style.borderColor, alphaScale).ToRGBA8());
    uint32_t borderBot = *value ? HexRGBA(0xFFFFFF18) : HexRGBA(0xFFFFFF12);
    drawList.AddRoundedRectWithBorderGradient(boxMin, boxMax, style.cornerRadius, boxFill, boxFill, style.borderWidth, borderTop, borderBot);

    if (*value) {
        DrawCheckmark(drawList, boxMin, style.boxSize, 1.95f, ScaleAlpha(ForgeColor::FromHex(0x14100DFF), alphaScale).ToRGBA8());
    }

    float textY = CapCenterY(font, bounds.y, totalH, style.fontSize);
    font.AppendTextToDrawList(&drawList, label.data(), ForgeVec2(boxMax.x + 10.0f, textY), style.fontSize,
                              ScaleAlpha(style.textColor, alphaScale).ToRGBA8());
    c->MaybeDrawFocusRing(bounds, style.cornerRadius, input.focusedId == id);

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
    float h = 28.0f;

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
    const bool disabled = c->IsDisabled();
    bool hovered = !disabled && IsHovered(bounds, input.mousePos);
    bool wasFocused = (input.focusedId == id);
    bool deactivatedAfterEdit = false;

    if (!disabled) {
        c->ConsumeKeyboardFocusRequest(id);
        if (hovered && input.mousePressed[0]) {
            input.focusedId = id;
        }
        if (hovered) {
            c->SetMouseCursor(ForgeMouseCursor::IBeam);
        }
    }

    bool modified = false;
    if (!disabled && input.focusedId == id) {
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

        if (input.keyEnter || (input.mousePressed[0] && !hovered)) {
            input.focusedId = FORGE_INVALID_ID;
            deactivatedAfterEdit = true;
        }
    } else if (wasFocused && input.focusedId != id) {
        deactivatedAfterEdit = true;
    }

    c->RecordLastItem(id, fullBounds, hovered, input.focusedId == id, input.focusedId == id,
                      deactivatedAfterEdit, hovered && input.mousePressed[0],
                      hovered && input.mousePressed[1], hovered && input.mousePressed[2]);

    if (IsClippedOut(drawList, fullBounds)) {
        return modified;
    }

    bool focused = (input.focusedId == id);
    uint32_t bg = focused ? HexRGBA(0x110E0CBC) : HexRGBA(0x08070678);
    uint32_t borderTop = focused ? HexRGBA(0xE89434FF) : HexRGBA(0xFFF8EE22);
    uint32_t borderBot = focused ? HexRGBA(0xE89434AA) : HexRGBA(0xFFF8EE0E);
    if (focused) {
        drawList.AddBorder(bounds.Position() - ForgeVec2(1.0f, 1.0f), bounds.Position() + bounds.Size() + ForgeVec2(1.0f, 1.0f), 7.0f, 2.0f, HexRGBA(0xE894343D));
    }
    drawList.AddRoundedRectWithBorderGradient(bounds.Position(), bounds.Position() + bounds.Size(), 6.0f, bg, bg, 1.0f, borderTop, borderBot);

    ForgeVec2 txtSize = font.MeasureText(buffer, 13.0f);
    ForgeVec2 textPos(bounds.x + 10.0f, CapCenterY(font, bounds.y, bounds.h, 13.0f));
    drawList.PushClipRect(ForgeVec4(bounds.x + 4.0f, bounds.y, bounds.x + bounds.w - 4.0f, bounds.y + bounds.h));
    font.AppendTextToDrawList(&drawList, buffer, textPos, 13.0f, HexRGBA(0xF7F5F2FF));
    if (focused) {
        ForgeVec2 curMin(textPos.x + txtSize.x + 1.0f, bounds.y + 6.0f);
        ForgeVec2 curMax(curMin.x + 1.5f, bounds.y + bounds.h - 6.0f);
        drawList.AddRect(curMin, curMax, HexRGBA(0xE89434FF));
    }
    drawList.PopClipRect();

    if (drawLabel) {
        float ly = CapCenterY(font, labelPos.y, (placement == ForgeLabelPlacement::Above) ? labelSize.y : bounds.h, 12.5f);
        if (placement != ForgeLabelPlacement::Above) ly = CapCenterY(font, bounds.y, bounds.h, 12.5f);
        font.AppendTextToDrawList(&drawList, label.data(), ForgeVec2(labelPos.x, ly), 12.5f, HexRGBA(0xC9C2B8FF));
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
    float startY = g_PendingPopup.bounds.y + h + 5.0f;
    float pad = 4.0f;
    float itemH = 28.0f;
    float totalPopupH = static_cast<float>(g_PendingPopup.itemCount) * itemH + pad * 2.0f;
    ForgeRect fullMenuRect(g_PendingPopup.bounds.x, startY, w, totalPopupH);
    ForgeVec2 mMin = fullMenuRect.Position();
    ForgeVec2 mMax = mMin + fullMenuRect.Size();

    drawList.AddShadow(mMin + ForgeVec2(0.0f, 8.0f), mMax + ForgeVec2(0.0f, 8.0f), 8.0f, 18.0f, HexRGBA(0x000000C8));
    drawList.AddRoundedRectGradient(mMin, mMax, 8.0f, HexRGBA(0x191614FC), HexRGBA(0x100E0CFE));
    drawList.AddBorderGradient(mMin, mMax, 8.0f, 1.0f, HexRGBA(0xFFF8EE30), HexRGBA(0xFFF8EE12));

    for (size_t i = 0; i < g_PendingPopup.itemCount; ++i) {
        ForgeRect itemRect(g_PendingPopup.bounds.x + pad, startY + pad + static_cast<float>(i) * itemH, w - pad * 2.0f, itemH);
        bool itemHover = IsHovered(itemRect, input.mousePos);
        bool isSelected = g_PendingPopup.selectedIndex && (*g_PendingPopup.selectedIndex == static_cast<int32_t>(i));

        if (itemHover) {
            drawList.AddRoundedRect(itemRect.Position(), itemRect.Position() + itemRect.Size(), 5.0f, HexRGBA(0xFFF8EE16));
        } else if (isSelected) {
            drawList.AddRoundedRect(itemRect.Position(), itemRect.Position() + itemRect.Size(), 5.0f, HexRGBA(0xE8943436));
        }

        float textY = CapCenterY(font, itemRect.y, itemRect.h, 13.0f);
        uint32_t txtCol = (isSelected || itemHover) ? HexRGBA(0xFFFFFFFF) : HexRGBA(0xDDD7CFFF);
        font.AppendTextToDrawList(&drawList, g_PendingPopup.items[i].text, ForgeVec2(itemRect.x + 10.0f, textY), 13.0f, txtCol);
        if (isSelected) {
            ForgeVec2 ckMin(itemRect.x + itemRect.w - 22.0f, itemRect.y + (itemRect.h - 14.0f) * 0.5f);
            DrawCheckmark(drawList, ckMin, 14.0f, 1.75f, HexRGBA(0xF5B05AFF));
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

    ContainerLayoutState* cont = CurrentContainer();
    float fallbackW = cont ? cont->contentW : 200.0f;
    float totalW = (width.mode == ForgeSizingMode::Fixed) ? width.value : fallbackW;
    float h = 28.0f;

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

    uint32_t bg = (hovered || *isOpen) ? HexRGBA(0xFFF8EE1C) : HexRGBA(0xFFF8EE10);
    uint32_t borderTop = *isOpen ? HexRGBA(0xE89434FF) : HexRGBA(0xFFF8EE26);
    uint32_t borderBot = *isOpen ? HexRGBA(0xE8943499) : HexRGBA(0xFFF8EE0E);
    drawList.AddRoundedRectWithBorderGradient(bounds.Position(), bounds.Position() + bounds.Size(), 6.0f, bg, bg, 1.0f, borderTop, borderBot);

    const char* current = (*selectedIndex >= 0 && static_cast<size_t>(*selectedIndex) < itemCount) ? items[*selectedIndex] : "Select...";
    font.AppendTextToDrawList(&drawList, current, ForgeVec2(bounds.x + 10.0f, CapCenterY(font, bounds.y, bounds.h, 13.0f)), 13.0f, HexRGBA(0xF7F5F2FF));

    DrawChevron(drawList, ForgeVec2(bounds.x + bounds.w - 14.0f, bounds.y + bounds.h * 0.5f), 7.0f, *isOpen ? 2 : 1, HexRGBA(0xADA59BFF));

    if (drawLabel) {
        float ly = (placement == ForgeLabelPlacement::Above) ? labelPos.y : CapCenterY(font, bounds.y, bounds.h, 12.5f);
        font.AppendTextToDrawList(&drawList, label.data(), ForgeVec2(labelPos.x, ly), 12.5f, HexRGBA(0xC9C2B8FF));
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

    ContainerLayoutState* cont = CurrentContainer();
    float totalW = cont ? cont->contentW : 300.0f;
    ForgeVec2 startPos = AllocateWidgetSlot(totalW, 34.0f);

    bool changed = false;
    // Recessed frosted glass segmented pill track
    const float barH = 34.0f;
    const float pad = 3.0f;
    ForgeVec2 barMin(startPos.x, startPos.y);
    ForgeVec2 barMax(startPos.x + totalW, startPos.y + barH);
    drawList.AddRoundedRect(barMin, barMax, 8.0f, HexRGBA(0xFFFFFF0B));
    drawList.AddBorderGradient(barMin, barMax, 8.0f, 1.0f, HexRGBA(0xFFFFFF18), HexRGBA(0xFFFFFF0A));

    float innerW = totalW - pad * 2.0f;
    float gap = 3.0f;
    float tabW = (innerW - (static_cast<float>(tabCount - 1) * gap)) / static_cast<float>(tabCount);
    float curX = startPos.x + pad;

    for (size_t i = 0; i < tabCount; ++i) {
        ForgeRect tabRect(curX, startPos.y + pad, tabW, barH - pad * 2.0f);

        bool active = (*selectedTab == static_cast<int32_t>(i));
        bool hover = IsHovered(tabRect, input.mousePos);

        if (active) {
            drawList.AddRoundedRectGradient(tabRect.Position(), tabRect.Position() + tabRect.Size(), 6.0f,
                                            HexRGBA(0xFFFFFF2A), HexRGBA(0xFFFFFF16));
            drawList.AddBorderGradient(tabRect.Position(), tabRect.Position() + tabRect.Size(), 6.0f, 1.0f,
                                       HexRGBA(0xFFFFFF38), HexRGBA(0xFFFFFF12));
        } else if (hover) {
            drawList.AddRoundedRect(tabRect.Position(), tabRect.Position() + tabRect.Size(), 6.0f, HexRGBA(0xFFFFFF10));
        }

        ForgeVec2 txtSize = font.MeasureText(tabNames[i], 11.8f);
        float tx = std::round(tabRect.x + (tabW - txtSize.x) * 0.5f);
        float ty = CapCenterY(font, tabRect.y, tabRect.h, 11.8f);
        uint32_t txtCol = active ? HexRGBA(0xFFFFFFFF) : (hover ? HexRGBA(0xE8ECF4FF) : HexRGBA(0xA6B0C2FF));
        font.AppendTextToDrawList(&drawList, tabNames[i], ForgeVec2(tx, ty), 11.8f, txtCol);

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

    ForgeVec2 pos = AllocateWidgetSlot(w, 22.0f);
    ForgeRect preview(pos.x, pos.y, 32.0f, 18.0f);
    drawList.AddRoundedRect(preview.Position(), preview.Position() + preview.Size(), 4.0f, color->ToRGBA8());
    drawList.AddBorderGradient(preview.Position(), preview.Position() + preview.Size(), 4.0f, 1.0f, HexRGBA(0xFFFFFF40), HexRGBA(0xFFFFFF18));
    font.AppendTextToDrawList(&drawList, label.data(), ForgeVec2(pos.x + 42.0f, CapCenterY(font, pos.y, 18.0f, 13.0f)), 13.0f, HexRGBA(0xF1F5F9FF));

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

    ForgeVec2 pos = AllocateWidgetSlot(w, h);
    ForgeRect bounds(pos.x, pos.y, w, h);
    if (IsClippedOut(drawList, bounds)) return;

    ForgeElementConfig config{};
    config.layout.width = ForgeDimension::Px(w);
    config.layout.height = ForgeDimension::Px(h);
    c->Element("ProgressBar", config);

    drawList.AddRoundedRect(bounds.Position(), bounds.Position() + bounds.Size(), bounds.h * 0.5f, HexRGBA(0xFFFFFF10));
    drawList.AddBorderGradient(bounds.Position(), bounds.Position() + bounds.Size(), bounds.h * 0.5f, 1.0f, HexRGBA(0xFFFFFF18), HexRGBA(0xFFFFFF0A));

    float frac = std::clamp(fraction, 0.0f, 1.0f);
    if (frac > 0.0f) {
        ForgeVec2 fillMax(bounds.x + std::max(bounds.h, frac * bounds.w), bounds.y + bounds.h);
        ForgeColor fillBot = ScaleAlpha(barColor, 0.72f);
        drawList.AddRoundedRectGradient(bounds.Position(), fillMax, bounds.h * 0.5f, barColor.ToRGBA8(), fillBot.ToRGBA8());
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
    config.layout.height = ForgeDimension::Px(30.0f);
    c->Element(label, config);

    ForgeVec2 pos = AllocateWidgetSlot(w, 30.0f);
    ForgeRect bounds(pos.x, pos.y, w, 30.0f);
    bool hover = !c->IsDisabled() && IsHovered(bounds, input.mousePos);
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

    const float alphaScale = c->IsDisabled() ? 0.45f : 1.0f;
    uint32_t bg = hover ? HexRGBA(0xFFFFFF17) : HexRGBA(0xFFFFFF0D);
    drawList.AddRoundedRect(bounds.Position(), bounds.Position() + bounds.Size(), 6.0f, bg);
    drawList.AddBorderGradient(bounds.Position(), bounds.Position() + bounds.Size(), 6.0f, 1.0f, HexRGBA(0xFFFFFF1E), HexRGBA(0xFFFFFF0A));

    DrawChevron(drawList, ForgeVec2(bounds.x + 14.0f, bounds.y + bounds.h * 0.5f), 7.0f, *isExpanded ? 1 : 0,
                ScaleAlpha(ForgeColor::FromHex(0xAEB6C4FF), alphaScale).ToRGBA8());

    font.AppendTextToDrawList(&drawList, label.data(), ForgeVec2(bounds.x + 28.0f, CapCenterY(font, bounds.y, bounds.h, 13.0f)), 13.0f,
                              ScaleAlpha(ForgeColor::FromHex(0xF0F3F8FF), alphaScale).ToRGBA8());

    return *isExpanded;
}

bool CollapsingHeader(std::string_view label, bool defaultOpen, ForgeContext* ctx) {
    ForgeContext* c = ctx ? ctx : GetCurrentContext();
    if (!c) return false;
    bool* state = c->GetBoolState(c->GetID(label), defaultOpen);
    if (!state) return defaultOpen;
    return CollapsingHeader(label, state, c);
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
