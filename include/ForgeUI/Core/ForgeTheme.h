#pragma once

#include "ForgeTypes.h"

namespace forge {

struct ForgeNineSlice {
    ForgeTextureHandle texture = FORGE_INVALID_TEXTURE;
    ForgeVec2 uvMin{0.0f, 0.0f};
    ForgeVec2 uvMax{1.0f, 1.0f};
    ForgeVec4 borderPx{0.0f, 0.0f, 0.0f, 0.0f}; // left, top, right, bottom in pixels
    ForgeVec4 borderUV{0.0f, 0.0f, 0.0f, 0.0f}; // left, top, right, bottom in UV space
    ForgeColor tint{1.0f, 1.0f, 1.0f, 1.0f};

    constexpr bool IsValid() const noexcept { return texture != FORGE_INVALID_TEXTURE; }
    constexpr bool HasBorders() const noexcept {
        return borderPx.x > 0.0f || borderPx.y > 0.0f || borderPx.z > 0.0f || borderPx.w > 0.0f;
    }

    constexpr bool operator==(const ForgeNineSlice& rhs) const noexcept {
        return texture == rhs.texture && uvMin == rhs.uvMin && uvMax == rhs.uvMax &&
               borderPx == rhs.borderPx && borderUV == rhs.borderUV && tint == rhs.tint;
    }
    constexpr bool operator!=(const ForgeNineSlice& rhs) const noexcept { return !(*this == rhs); }
};

struct ForgeTheme {
    // Default: Linear-inspired Obsidian Indigo (#0B0F19 / #111827 / #5E6AD2)
    ForgeColor background{0.043f, 0.059f, 0.098f, 1.0f};
    ForgeColor panelBg{0.067f, 0.094f, 0.153f, 0.82f};
    ForgeColor panelHeader{0.122f, 0.161f, 0.216f, 0.65f};
    ForgeColor widgetBase{0.122f, 0.161f, 0.216f, 0.72f};
    ForgeColor widgetHover{0.216f, 0.255f, 0.318f, 0.85f};
    ForgeColor widgetActive{0.369f, 0.416f, 0.824f, 0.42f};
    ForgeColor accent{0.369f, 0.416f, 0.824f, 1.0f};
    ForgeColor accentHover{0.506f, 0.549f, 0.973f, 1.0f};
    ForgeColor textPrimary{0.953f, 0.957f, 0.965f, 1.0f};
    ForgeColor textMuted{0.612f, 0.639f, 0.686f, 1.0f};
    ForgeColor border{0.122f, 0.161f, 0.216f, 1.0f};
    ForgeColor success{0.431f, 0.906f, 0.718f, 1.0f};
    ForgeColor warning{0.957f, 0.722f, 0.376f, 1.0f};
    ForgeColor error{0.910f, 0.420f, 0.350f, 1.0f};

    float windowRounding{12.0f};
    float widgetRounding{6.0f};
    float borderWidth{1.0f};
    float itemSpacing{10.0f};
    float scrollbarWidth{8.0f};

    // Window & scroll chrome metrics (zero overhead; read directly by BeginWindow/EndWindow).
    float windowHeaderHeight{38.0f};
    float windowMinWidth{220.0f};
    float windowMinHeight{100.0f};
    float windowPaddingX{16.0f};
    float windowPaddingY{14.0f};
    float windowEdgeGrip{6.0f};
    float windowCornerGrip{14.0f};
    float scrollWheelStep{28.0f};

    // Docking chrome metrics (zero overhead; read directly by docking helpers & viewports).
    float dockTabBarHeight{26.0f};
    float dockEdgeDropRatio{0.25f};
    float dockCompassBtnSize{24.0f};
    float dockCompassOffset{28.0f};
    float dockDragThreshold{10.0f};
    float dockTabMinWidth{64.0f};
    float dockTabMaxWidth{160.0f};
    // Negative alpha (< 0) inherits widgetBase / widgetActive / widgetHover respectively.
    ForgeColor dockTabInactiveBg{0.0f, 0.0f, 0.0f, -1.0f};
    ForgeColor dockTabActiveBg{0.0f, 0.0f, 0.0f, -1.0f};
    ForgeColor dockTabHoverBg{0.0f, 0.0f, 0.0f, -1.0f};

    ForgeColor focusRingColor{0.506f, 0.549f, 0.973f, 0.90f};
    float focusRingThickness{2.0f};
    float focusRingOffset{2.0f};

    // Optional image / 9-slice skins. When texture != FORGE_INVALID_TEXTURE,
    // widgets render these skins instead of SDF rounded rects.
    ForgeNineSlice panelBgSkin{};
    ForgeNineSlice buttonNormalSkin{};
    ForgeNineSlice buttonHoverSkin{};
    ForgeNineSlice buttonActiveSkin{};
    ForgeNineSlice buttonDisabledSkin{};
    ForgeNineSlice sliderTrackSkin{};
    ForgeNineSlice sliderFillSkin{};
    ForgeNineSlice sliderThumbSkin{};
    ForgeNineSlice checkboxBoxSkin{};
    ForgeNineSlice checkboxHoverSkin{};
    ForgeNineSlice checkboxCheckedSkin{};
    ForgeNineSlice scrollbarTrackSkin{};
    ForgeNineSlice scrollbarThumbSkin{};
    ForgeNineSlice scrollbarThumbHoverSkin{};
    ForgeNineSlice textInputBgSkin{};
    ForgeNineSlice textInputFocusedSkin{};
    ForgeNineSlice dropdownBoxSkin{};
    ForgeNineSlice dropdownPopupSkin{};
    ForgeNineSlice dropdownItemHoverSkin{};
    ForgeNineSlice tabBarBgSkin{};
    ForgeNineSlice tabNormalSkin{};
    ForgeNineSlice tabActiveSkin{};
    ForgeNineSlice progressTrackSkin{};
    ForgeNineSlice progressFillSkin{};
    ForgeNineSlice cursorSkin{};

    static ForgeTheme Dark() noexcept {
        return ObsidianIndigo();
    }

    static ForgeTheme Glass() noexcept {
        return ObsidianIndigo();
    }

    // Pitch-black obsidian slate monochrome preset
    static ForgeTheme MonochromeSlate() noexcept {
        ForgeTheme t;
        t.background = ForgeColor{0.020f, 0.022f, 0.028f, 1.0f};
        t.panelBg = ForgeColor{0.055f, 0.062f, 0.076f, 0.68f};
        t.panelHeader = ForgeColor{0.920f, 0.945f, 0.985f, 0.045f};
        t.widgetBase = ForgeColor{0.920f, 0.945f, 0.985f, 0.065f};
        t.widgetHover = ForgeColor{0.940f, 0.960f, 1.000f, 0.130f};
        t.widgetActive = ForgeColor{0.945f, 0.960f, 0.990f, 0.24f};
        t.accent = ForgeColor{0.945f, 0.960f, 0.990f, 1.0f};
        t.accentHover = ForgeColor{1.000f, 1.000f, 1.000f, 1.0f};
        t.textPrimary = ForgeColor{0.965f, 0.972f, 0.988f, 1.0f};
        t.textMuted = ForgeColor{0.580f, 0.615f, 0.680f, 1.0f};
        t.border = ForgeColor{0.900f, 0.935f, 0.990f, 0.15f};
        t.focusRingColor = ForgeColor{0.945f, 0.960f, 0.990f, 0.85f};
        return t;
    }

    static ForgeTheme Light() noexcept {
        ForgeTheme t;
        t.background = ForgeColor{0.92f, 0.93f, 0.95f, 1.0f};
        t.panelBg = ForgeColor{0.98f, 0.98f, 0.99f, 0.98f};
        t.panelHeader = ForgeColor{0.88f, 0.90f, 0.94f, 1.0f};
        t.widgetBase = ForgeColor{0.84f, 0.86f, 0.90f, 1.0f};
        t.widgetHover = ForgeColor{0.78f, 0.82f, 0.88f, 1.0f};
        t.widgetActive = ForgeColor{0.15f, 0.45f, 0.85f, 1.0f};
        t.accent = ForgeColor{0.15f, 0.45f, 0.85f, 1.0f};
        t.accentHover = ForgeColor{0.20f, 0.55f, 0.95f, 1.0f};
        t.textPrimary = ForgeColor{0.10f, 0.12f, 0.15f, 1.0f};
        t.textMuted = ForgeColor{0.45f, 0.50f, 0.55f, 1.0f};
        t.border = ForgeColor{0.75f, 0.78f, 0.84f, 1.0f};
        return t;
    }

    static ForgeTheme Cyberpunk() noexcept {
        ForgeTheme t;
        t.background = ForgeColor{0.05f, 0.05f, 0.08f, 1.0f};
        t.panelBg = ForgeColor{0.09f, 0.08f, 0.14f, 0.96f};
        t.panelHeader = ForgeColor{0.14f, 0.11f, 0.22f, 1.0f};
        t.widgetBase = ForgeColor{0.15f, 0.12f, 0.25f, 1.0f};
        t.widgetHover = ForgeColor{0.25f, 0.18f, 0.40f, 1.0f};
        t.widgetActive = ForgeColor{0.95f, 0.10f, 0.50f, 1.0f};
        t.accent = ForgeColor{0.00f, 0.95f, 0.85f, 1.0f};
        t.accentHover = ForgeColor{0.20f, 1.0f, 0.90f, 1.0f};
        t.textPrimary = ForgeColor{0.95f, 0.95f, 1.0f, 1.0f};
        t.textMuted = ForgeColor{0.55f, 0.50f, 0.70f, 1.0f};
        t.border = ForgeColor{0.00f, 0.95f, 0.85f, 0.4f};
        return t;
    }

    // Linear-inspired Obsidian Indigo (#0B0F19 / #111827 / #5E6AD2)
    static ForgeTheme ObsidianIndigo() noexcept {
        ForgeTheme t;
        t.background = ForgeColor::FromHex(0x0B0F19FF);
        t.panelBg = ForgeColor{0.067f, 0.094f, 0.153f, 0.82f};
        t.panelHeader = ForgeColor{0.122f, 0.161f, 0.216f, 0.65f};
        t.widgetBase = ForgeColor{0.122f, 0.161f, 0.216f, 0.72f};
        t.widgetHover = ForgeColor{0.216f, 0.255f, 0.318f, 0.85f};
        t.widgetActive = ForgeColor{0.369f, 0.416f, 0.824f, 0.42f};
        t.accent = ForgeColor::FromHex(0x5E6AD2FF);
        t.accentHover = ForgeColor::FromHex(0x818CF8FF);
        t.textPrimary = ForgeColor::FromHex(0xF3F4F6FF);
        t.textMuted = ForgeColor::FromHex(0x9CA3AFFF);
        t.border = ForgeColor::FromHex(0x1F2937FF);
        t.focusRingColor = ForgeColor::FromHex(0x818CF8E6);
        return t;
    }

    // Zed-inspired Deep Canvas Sky (#0F1117 / #161821 / #38BDF8)
    static ForgeTheme DeepCanvasSky() noexcept {
        ForgeTheme t;
        t.background = ForgeColor::FromHex(0x0F1117FF);
        t.panelBg = ForgeColor{0.086f, 0.094f, 0.129f, 0.84f};
        t.panelHeader = ForgeColor{0.118f, 0.133f, 0.165f, 0.72f};
        t.widgetBase = ForgeColor{0.118f, 0.133f, 0.165f, 0.78f};
        t.widgetHover = ForgeColor{0.169f, 0.176f, 0.227f, 0.90f};
        t.widgetActive = ForgeColor{0.220f, 0.741f, 0.973f, 0.32f};
        t.accent = ForgeColor::FromHex(0x38BDF8FF);
        t.accentHover = ForgeColor::FromHex(0x7DD3FCFF);
        t.textPrimary = ForgeColor::FromHex(0xD1D5DBFF);
        t.textMuted = ForgeColor::FromHex(0x6B7280FF);
        t.border = ForgeColor::FromHex(0x2B2D3AFF);
        t.focusRingColor = ForgeColor::FromHex(0x38BDF8E6);
        return t;
    }

    // Raycast-inspired Carbon Coral (#0D0D0E / #161618 / #FF6363)
    static ForgeTheme CarbonCoral() noexcept {
        ForgeTheme t;
        t.background = ForgeColor::FromHex(0x0D0D0EFF);
        t.panelBg = ForgeColor{0.086f, 0.086f, 0.094f, 0.84f};
        t.panelHeader = ForgeColor{0.153f, 0.153f, 0.165f, 0.65f};
        t.widgetBase = ForgeColor{0.153f, 0.153f, 0.165f, 0.70f};
        t.widgetHover = ForgeColor{0.212f, 0.212f, 0.231f, 0.88f};
        t.widgetActive = ForgeColor{1.000f, 0.388f, 0.388f, 0.32f};
        t.accent = ForgeColor::FromHex(0xFF6363FF);
        t.accentHover = ForgeColor::FromHex(0xFF8585FF);
        t.textPrimary = ForgeColor::FromHex(0xFFFFFFFF);
        t.textMuted = ForgeColor::FromHex(0xA1A1AAFF);
        t.border = ForgeColor::FromHex(0x27272AFF);
        t.focusRingColor = ForgeColor::FromHex(0xFF6363E6);
        return t;
    }
};

}
