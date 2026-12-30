#pragma once

#include "../Core/ForgeTypes.h"
#include "../Core/ForgeID.h"
#include "../Core/ForgeContext.h"
#include "../Core/ForgeTheme.h"
#include <string_view>

namespace forge {

enum class ForgeSliderLayout : uint8_t {
    Overlay = 0,    // Label left + value right inside track (compact default)
    LabelLeft = 1,  // Label left, slider middle, value right
    LabelRight = 2, // Slider left, label + value right
    LabelAbove = 3, // Label above, full-width slider below
    Bare = 4        // Pure UE5 USlider: track + fill + thumb only (no text)
};

enum class ForgeSliderThumbShape : uint8_t {
    Pill = 0,
    Circle = 1,
    Rect = 2,
    Image = 3
};

enum class ForgeButtonContentAlign : uint8_t {
    Center = 0,
    Left = 1,
    Right = 2
};

enum class ForgeProgressTextMode : uint8_t {
    None = 0,    // Pure bar (Bare)
    Overlay = 1, // Centered percentage inside bar
    Right = 2,   // Percentage to the right of bar
    Left = 3     // Percentage to the left of bar
};

enum class ForgeScrollbarMode : uint8_t {
    AutoHide = 0,
    AlwaysShow = 1,
    Hidden = 2
};

enum class ForgeTabBarPlacement : uint8_t {
    Top = 0,
    Bottom = 1,
    Left = 2,
    Right = 3
};

enum class ForgeWindowFlags : uint8_t {
    None       = 0,
    NoClose    = 1 << 0, // Hide and disable close (x) button even when open != nullptr
    NoCollapse = 1 << 1, // Hide and disable minimize/collapse button
    NoResize   = 1 << 2, // Disable 8-way edge/corner resize and hide bottom-right grip
    NoTitleBar = 1 << 3  // Hide title bar, header divider, collapse, and close chrome
};

inline constexpr ForgeWindowFlags operator|(ForgeWindowFlags a, ForgeWindowFlags b) noexcept {
    return static_cast<ForgeWindowFlags>(static_cast<uint8_t>(a) | static_cast<uint8_t>(b));
}

inline constexpr ForgeWindowFlags operator&(ForgeWindowFlags a, ForgeWindowFlags b) noexcept {
    return static_cast<ForgeWindowFlags>(static_cast<uint8_t>(a) & static_cast<uint8_t>(b));
}

inline constexpr ForgeWindowFlags& operator|=(ForgeWindowFlags& a, ForgeWindowFlags b) noexcept {
    a = a | b;
    return a;
}

inline constexpr bool HasWindowFlag(ForgeWindowFlags flags, ForgeWindowFlags flag) noexcept {
    return (static_cast<uint8_t>(flags) & static_cast<uint8_t>(flag)) != 0;
}

enum class ForgeRowFlags : uint8_t {
    None   = 0,
    Wrap   = 1 << 0, // Wrap overflowing children onto the next line within contentW
    Shrink = 1 << 1  // Clamp wide/greedy row children to remaining row width
};

inline constexpr ForgeRowFlags operator|(ForgeRowFlags a, ForgeRowFlags b) noexcept {
    return static_cast<ForgeRowFlags>(static_cast<uint8_t>(a) | static_cast<uint8_t>(b));
}

inline constexpr ForgeRowFlags operator&(ForgeRowFlags a, ForgeRowFlags b) noexcept {
    return static_cast<ForgeRowFlags>(static_cast<uint8_t>(a) & static_cast<uint8_t>(b));
}

inline constexpr ForgeRowFlags& operator|=(ForgeRowFlags& a, ForgeRowFlags b) noexcept {
    a = a | b;
    return a;
}

inline constexpr bool HasRowFlag(ForgeRowFlags flags, ForgeRowFlags flag) noexcept {
    return (static_cast<uint8_t>(flags) & static_cast<uint8_t>(flag)) != 0;
}

struct ForgeButtonStyle {
    ForgeColor normalBg = ForgeColor(1.0f, 1.0f, 1.0f, 0.085f);
    ForgeColor hoveredBg = ForgeColor(1.0f, 1.0f, 1.0f, 0.145f);
    ForgeColor activeBg = ForgeColor(1.0f, 1.0f, 1.0f, 0.045f);
    ForgeColor textColor = ForgeColor(0.961f, 0.969f, 0.980f, 1.0f);
    ForgeColor borderColor = ForgeColor(1.0f, 1.0f, 1.0f, 0.16f);
    float cornerRadius = 7.0f;
    float borderWidth = 1.0f;
    float paddingX = 14.0f;
    float paddingY = 7.0f;
    float fontSize = 13.0f;
    ForgeButtonContentAlign contentAlign = ForgeButtonContentAlign::Center;
    ForgeNineSlice normalSkin{};
    ForgeNineSlice hoveredSkin{};
    ForgeNineSlice activeSkin{};
    ForgeNineSlice disabledSkin{};

    static ForgeButtonStyle FromTheme(const ForgeTheme& theme) noexcept {
        ForgeButtonStyle s;
        s.normalBg = theme.widgetBase;
        s.hoveredBg = theme.widgetHover;
        s.activeBg = theme.widgetActive;
        s.textColor = theme.textPrimary;
        s.borderColor = theme.border;
        s.cornerRadius = theme.widgetRounding;
        s.borderWidth = theme.borderWidth;
        s.normalSkin = theme.buttonNormalSkin;
        s.hoveredSkin = theme.buttonHoverSkin;
        s.activeSkin = theme.buttonActiveSkin;
        s.disabledSkin = theme.buttonDisabledSkin;
        return s;
    }

    constexpr bool operator==(const ForgeButtonStyle& rhs) const noexcept {
        return normalBg == rhs.normalBg && hoveredBg == rhs.hoveredBg && activeBg == rhs.activeBg &&
               textColor == rhs.textColor && borderColor == rhs.borderColor &&
               cornerRadius == rhs.cornerRadius && borderWidth == rhs.borderWidth &&
               paddingX == rhs.paddingX && paddingY == rhs.paddingY && fontSize == rhs.fontSize &&
               contentAlign == rhs.contentAlign &&
               normalSkin == rhs.normalSkin && hoveredSkin == rhs.hoveredSkin &&
               activeSkin == rhs.activeSkin && disabledSkin == rhs.disabledSkin;
    }
};

struct ForgeSliderStyle {
    ForgeColor trackBg = ForgeColor(0.920f, 0.945f, 0.985f, 0.065f);
    ForgeColor fillBg = ForgeColor(0.945f, 0.960f, 0.990f, 0.34f);
    ForgeColor thumbBg = ForgeColor(0.945f, 0.960f, 0.990f, 0.95f);
    ForgeColor thumbHoverBg = ForgeColor(1.000f, 1.000f, 1.000f, 1.00f);
    ForgeColor textColor = ForgeColor(0.965f, 0.972f, 0.988f, 1.0f);
    float height = 26.0f;
    float trackHeight = 0.0f; // 0 = fill full height (overlay style); >0 = slim track centered vertically
    float thumbWidth = 3.0f;
    float thumbHeight = 0.0f; // 0 = auto inset from track/bounds
    float cornerRadius = 6.0f;
    float fontSize = 12.5f;
    const char* valueFormat = nullptr; // nullptr = "%.2f"
    ForgeSliderLayout layout = ForgeSliderLayout::Overlay;
    ForgeSliderThumbShape thumbShape = ForgeSliderThumbShape::Pill;
    ForgeNineSlice trackSkin{};
    ForgeNineSlice fillSkin{};
    ForgeNineSlice thumbSkin{};

    static ForgeSliderStyle FromTheme(const ForgeTheme& theme) noexcept {
        ForgeSliderStyle s;
        s.trackBg = theme.widgetBase;
        s.fillBg = ForgeColor(theme.accent.r, theme.accent.g, theme.accent.b, 0.34f);
        s.thumbBg = theme.accent;
        s.thumbHoverBg = theme.accentHover;
        s.textColor = theme.textPrimary;
        s.cornerRadius = theme.widgetRounding;
        s.trackSkin = theme.sliderTrackSkin;
        s.fillSkin = theme.sliderFillSkin;
        s.thumbSkin = theme.sliderThumbSkin;
        return s;
    }

    constexpr bool operator==(const ForgeSliderStyle& rhs) const noexcept {
        return trackBg == rhs.trackBg && fillBg == rhs.fillBg && thumbBg == rhs.thumbBg &&
               thumbHoverBg == rhs.thumbHoverBg && textColor == rhs.textColor &&
               height == rhs.height && trackHeight == rhs.trackHeight &&
               thumbWidth == rhs.thumbWidth && thumbHeight == rhs.thumbHeight &&
               cornerRadius == rhs.cornerRadius && fontSize == rhs.fontSize &&
               valueFormat == rhs.valueFormat && layout == rhs.layout && thumbShape == rhs.thumbShape &&
               trackSkin == rhs.trackSkin && fillSkin == rhs.fillSkin && thumbSkin == rhs.thumbSkin;
    }
};

struct ForgeCheckboxStyle {
    ForgeColor boxBg = ForgeColor(0.920f, 0.945f, 0.985f, 0.065f);
    ForgeColor checkColor = ForgeColor(0.945f, 0.960f, 0.990f, 1.0f);
    ForgeColor borderColor = ForgeColor(0.900f, 0.935f, 0.990f, 0.15f);
    ForgeColor textColor = ForgeColor(0.965f, 0.972f, 0.988f, 1.0f);
    float boxSize = 16.0f;
    float cornerRadius = 5.0f;
    float borderWidth = 1.0f;
    float fontSize = 13.0f;
    uint8_t labelPlacement = 0; // matches ForgeLabelPlacement: 0=Right, 1=Above, 2=Left, 3=None (Bare)
    ForgeNineSlice boxSkin{};
    ForgeNineSlice hoverSkin{};
    ForgeNineSlice checkedSkin{};

    static ForgeCheckboxStyle FromTheme(const ForgeTheme& theme) noexcept {
        ForgeCheckboxStyle s;
        s.boxBg = theme.widgetBase;
        s.checkColor = theme.accent;
        s.borderColor = theme.border;
        s.textColor = theme.textPrimary;
        s.cornerRadius = theme.widgetRounding;
        s.borderWidth = theme.borderWidth;
        s.boxSkin = theme.checkboxBoxSkin;
        s.hoverSkin = theme.checkboxHoverSkin;
        s.checkedSkin = theme.checkboxCheckedSkin;
        return s;
    }

    constexpr bool operator==(const ForgeCheckboxStyle& rhs) const noexcept {
        return boxBg == rhs.boxBg && checkColor == rhs.checkColor && borderColor == rhs.borderColor &&
               textColor == rhs.textColor && boxSize == rhs.boxSize && cornerRadius == rhs.cornerRadius &&
               borderWidth == rhs.borderWidth && fontSize == rhs.fontSize &&
               labelPlacement == rhs.labelPlacement &&
               boxSkin == rhs.boxSkin && hoverSkin == rhs.hoverSkin && checkedSkin == rhs.checkedSkin;
    }
};

struct ForgeToggleSwitchStyle {
    ForgeColor offTrackBg = ForgeColor(0.920f, 0.945f, 0.985f, 0.14f);
    ForgeColor onTrackBg = ForgeColor(0.369f, 0.416f, 0.824f, 1.0f);
    ForgeColor trackHoverBg = ForgeColor(0.940f, 0.960f, 1.000f, 0.22f);
    ForgeColor thumbColor = ForgeColor(0.965f, 0.972f, 0.988f, 1.0f);
    ForgeColor borderColor = ForgeColor(0.900f, 0.935f, 0.990f, 0.20f);
    ForgeColor textColor = ForgeColor(0.965f, 0.972f, 0.988f, 1.0f);
    float trackWidth = 36.0f;
    float trackHeight = 20.0f;
    float thumbPadding = 2.0f;
    float borderWidth = 1.0f;
    float fontSize = 13.0f;
    float animSpeed = 16.0f;
    uint8_t labelPlacement = 0; // matches ForgeLabelPlacement: 0=Right, 1=Above, 2=Left, 3=None (Bare)
    ForgeNineSlice trackOffSkin{};
    ForgeNineSlice trackOnSkin{};
    ForgeNineSlice thumbSkin{};

    static ForgeToggleSwitchStyle FromTheme(const ForgeTheme& theme) noexcept {
        ForgeToggleSwitchStyle s;
        s.offTrackBg = theme.widgetBase;
        s.onTrackBg = theme.accent;
        s.trackHoverBg = theme.widgetHover;
        s.thumbColor = theme.textPrimary;
        s.borderColor = theme.border;
        s.textColor = theme.textPrimary;
        s.borderWidth = theme.borderWidth;
        s.trackOffSkin = theme.checkboxBoxSkin;
        s.trackOnSkin = theme.checkboxCheckedSkin;
        s.thumbSkin = theme.sliderThumbSkin;
        return s;
    }

    constexpr bool operator==(const ForgeToggleSwitchStyle& rhs) const noexcept {
        return offTrackBg == rhs.offTrackBg && onTrackBg == rhs.onTrackBg &&
               trackHoverBg == rhs.trackHoverBg && thumbColor == rhs.thumbColor &&
               borderColor == rhs.borderColor && textColor == rhs.textColor &&
               trackWidth == rhs.trackWidth && trackHeight == rhs.trackHeight &&
               thumbPadding == rhs.thumbPadding && borderWidth == rhs.borderWidth &&
               fontSize == rhs.fontSize && animSpeed == rhs.animSpeed &&
               labelPlacement == rhs.labelPlacement &&
               trackOffSkin == rhs.trackOffSkin && trackOnSkin == rhs.trackOnSkin &&
               thumbSkin == rhs.thumbSkin;
    }
};

struct ForgeScrollbarStyle {
    ForgeColor trackColor = ForgeColor(0.920f, 0.945f, 0.985f, 0.04f);
    ForgeColor thumbColor = ForgeColor(0.920f, 0.945f, 0.985f, 0.22f);
    ForgeColor thumbHoverColor = ForgeColor(0.945f, 0.960f, 0.990f, 0.38f);
    ForgeColor thumbActiveColor = ForgeColor(1.000f, 1.000f, 1.000f, 0.55f);
    float width = 8.0f;
    float minThumbSize = 24.0f;
    float rounding = 4.0f;
    ForgeScrollbarMode mode = ForgeScrollbarMode::AutoHide;
    ForgeNineSlice trackSkin{};
    ForgeNineSlice thumbSkin{};
    ForgeNineSlice thumbHoverSkin{};

    static ForgeScrollbarStyle FromTheme(const ForgeTheme& theme) noexcept {
        ForgeScrollbarStyle s;
        s.width = theme.scrollbarWidth;
        s.thumbColor = ForgeColor(theme.accent.r, theme.accent.g, theme.accent.b, 0.22f);
        s.thumbHoverColor = ForgeColor(theme.accentHover.r, theme.accentHover.g, theme.accentHover.b, 0.38f);
        s.thumbActiveColor = ForgeColor(theme.accentHover.r, theme.accentHover.g, theme.accentHover.b, 0.55f);
        s.trackSkin = theme.scrollbarTrackSkin;
        s.thumbSkin = theme.scrollbarThumbSkin;
        s.thumbHoverSkin = theme.scrollbarThumbHoverSkin;
        return s;
    }

    constexpr bool operator==(const ForgeScrollbarStyle& rhs) const noexcept {
        return trackColor == rhs.trackColor && thumbColor == rhs.thumbColor &&
               thumbHoverColor == rhs.thumbHoverColor && thumbActiveColor == rhs.thumbActiveColor &&
               width == rhs.width && minThumbSize == rhs.minThumbSize && rounding == rhs.rounding &&
               mode == rhs.mode && trackSkin == rhs.trackSkin &&
               thumbSkin == rhs.thumbSkin && thumbHoverSkin == rhs.thumbHoverSkin;
    }
};

struct ForgeTextInputStyle {
    ForgeColor bgColor = ForgeColor(0.920f, 0.945f, 0.985f, 0.065f);
    ForgeColor focusedBgColor = ForgeColor(0.940f, 0.960f, 1.000f, 0.11f);
    ForgeColor borderColor = ForgeColor(0.900f, 0.935f, 0.990f, 0.15f);
    ForgeColor focusedBorderColor = ForgeColor(0.945f, 0.960f, 0.990f, 0.70f);
    ForgeColor textColor = ForgeColor(0.965f, 0.972f, 0.988f, 1.0f);
    ForgeColor placeholderColor = ForgeColor(0.580f, 0.615f, 0.680f, 1.0f);
    ForgeColor caretColor = ForgeColor(0.965f, 0.972f, 0.988f, 1.0f);
    ForgeColor selectionColor = ForgeColor(0.945f, 0.960f, 0.990f, 0.25f);
    float cornerRadius = 6.0f;
    float borderWidth = 1.0f;
    float paddingX = 10.0f;
    float fontSize = 13.0f;
    ForgeNineSlice bgSkin{};
    ForgeNineSlice focusedSkin{};

    static ForgeTextInputStyle FromTheme(const ForgeTheme& theme) noexcept {
        ForgeTextInputStyle s;
        s.bgColor = theme.widgetBase;
        s.focusedBgColor = theme.widgetHover;
        s.borderColor = theme.border;
        s.focusedBorderColor = theme.accent;
        s.textColor = theme.textPrimary;
        s.placeholderColor = theme.textMuted;
        s.caretColor = theme.textPrimary;
        s.selectionColor = ForgeColor(theme.accent.r, theme.accent.g, theme.accent.b, 0.25f);
        s.cornerRadius = theme.widgetRounding;
        s.borderWidth = theme.borderWidth;
        s.bgSkin = theme.textInputBgSkin;
        s.focusedSkin = theme.textInputFocusedSkin;
        return s;
    }

    constexpr bool operator==(const ForgeTextInputStyle& rhs) const noexcept {
        return bgColor == rhs.bgColor && focusedBgColor == rhs.focusedBgColor &&
               borderColor == rhs.borderColor && focusedBorderColor == rhs.focusedBorderColor &&
               textColor == rhs.textColor && placeholderColor == rhs.placeholderColor &&
               caretColor == rhs.caretColor && selectionColor == rhs.selectionColor &&
               cornerRadius == rhs.cornerRadius && borderWidth == rhs.borderWidth &&
               paddingX == rhs.paddingX && fontSize == rhs.fontSize &&
               bgSkin == rhs.bgSkin && focusedSkin == rhs.focusedSkin;
    }
};

struct ForgeDropdownStyle {
    ForgeColor boxBg = ForgeColor(0.920f, 0.945f, 0.985f, 0.065f);
    ForgeColor hoverBg = ForgeColor(0.940f, 0.960f, 1.000f, 0.130f);
    ForgeColor popupBg = ForgeColor(0.055f, 0.062f, 0.076f, 0.96f);
    ForgeColor itemHoverBg = ForgeColor(0.945f, 0.960f, 0.990f, 0.18f);
    ForgeColor borderColor = ForgeColor(0.900f, 0.935f, 0.990f, 0.15f);
    ForgeColor arrowColor = ForgeColor(0.965f, 0.972f, 0.988f, 0.85f);
    ForgeColor textColor = ForgeColor(0.965f, 0.972f, 0.988f, 1.0f);
    float cornerRadius = 6.0f;
    float borderWidth = 1.0f;
    float fontSize = 13.0f;
    ForgeNineSlice boxSkin{};
    ForgeNineSlice popupSkin{};
    ForgeNineSlice itemHoverSkin{};

    static ForgeDropdownStyle FromTheme(const ForgeTheme& theme) noexcept {
        ForgeDropdownStyle s;
        s.boxBg = theme.widgetBase;
        s.hoverBg = theme.widgetHover;
        s.popupBg = ForgeColor(theme.panelBg.r, theme.panelBg.g, theme.panelBg.b, 0.96f);
        s.itemHoverBg = theme.widgetActive;
        s.borderColor = theme.border;
        s.arrowColor = theme.textPrimary;
        s.textColor = theme.textPrimary;
        s.cornerRadius = theme.widgetRounding;
        s.borderWidth = theme.borderWidth;
        s.boxSkin = theme.dropdownBoxSkin;
        s.popupSkin = theme.dropdownPopupSkin;
        s.itemHoverSkin = theme.dropdownItemHoverSkin;
        return s;
    }

    constexpr bool operator==(const ForgeDropdownStyle& rhs) const noexcept {
        return boxBg == rhs.boxBg && hoverBg == rhs.hoverBg && popupBg == rhs.popupBg &&
               itemHoverBg == rhs.itemHoverBg && borderColor == rhs.borderColor &&
               arrowColor == rhs.arrowColor && textColor == rhs.textColor &&
               cornerRadius == rhs.cornerRadius && borderWidth == rhs.borderWidth &&
               fontSize == rhs.fontSize && boxSkin == rhs.boxSkin &&
               popupSkin == rhs.popupSkin && itemHoverSkin == rhs.itemHoverSkin;
    }
};

struct ForgeTabBarStyle {
    ForgeTabBarPlacement placement = ForgeTabBarPlacement::Top;
    ForgeColor barBg = ForgeColor(0.920f, 0.945f, 0.985f, 0.045f);
    ForgeColor tabNormalBg = ForgeColor(0.0f, 0.0f, 0.0f, 0.0f);
    ForgeColor tabHoverBg = ForgeColor(0.940f, 0.960f, 1.000f, 0.08f);
    ForgeColor tabActiveBg = ForgeColor(0.945f, 0.960f, 0.990f, 0.14f);
    ForgeColor indicatorColor = ForgeColor(0.945f, 0.960f, 0.990f, 1.0f);
    float indicatorHeight = 2.0f;
    ForgeColor textColor = ForgeColor(0.580f, 0.615f, 0.680f, 1.0f);
    ForgeColor activeTextColor = ForgeColor(0.965f, 0.972f, 0.988f, 1.0f);
    float cornerRadius = 6.0f;
    float fontSize = 11.8f;
    ForgeNineSlice barSkin{};
    ForgeNineSlice tabNormalSkin{};
    ForgeNineSlice tabActiveSkin{};

    static ForgeTabBarStyle FromTheme(const ForgeTheme& theme) noexcept {
        ForgeTabBarStyle s;
        s.barBg = theme.panelHeader;
        s.tabHoverBg = theme.widgetHover;
        s.tabActiveBg = theme.widgetActive;
        s.indicatorColor = theme.accent;
        s.textColor = theme.textMuted;
        s.activeTextColor = theme.textPrimary;
        s.cornerRadius = theme.widgetRounding;
        s.barSkin = theme.tabBarBgSkin;
        s.tabNormalSkin = theme.tabNormalSkin;
        s.tabActiveSkin = theme.tabActiveSkin;
        return s;
    }

    constexpr bool operator==(const ForgeTabBarStyle& rhs) const noexcept {
        return placement == rhs.placement && barBg == rhs.barBg && tabNormalBg == rhs.tabNormalBg &&
               tabHoverBg == rhs.tabHoverBg && tabActiveBg == rhs.tabActiveBg &&
               indicatorColor == rhs.indicatorColor && indicatorHeight == rhs.indicatorHeight &&
               textColor == rhs.textColor && activeTextColor == rhs.activeTextColor &&
               cornerRadius == rhs.cornerRadius && fontSize == rhs.fontSize &&
               barSkin == rhs.barSkin && tabNormalSkin == rhs.tabNormalSkin && tabActiveSkin == rhs.tabActiveSkin;
    }
};

struct ForgeProgressBarStyle {
    ForgeProgressTextMode textMode = ForgeProgressTextMode::None;
    ForgeColor trackColor = ForgeColor(0.920f, 0.945f, 0.985f, 0.065f);
    ForgeColor fillColor = ForgeColor(0.945f, 0.960f, 0.990f, 0.90f);
    ForgeColor textColor = ForgeColor(0.965f, 0.972f, 0.988f, 1.0f);
    float cornerRadius = 4.0f;
    float fontSize = 11.5f;
    ForgeNineSlice trackSkin{};
    ForgeNineSlice fillSkin{};

    static ForgeProgressBarStyle FromTheme(const ForgeTheme& theme) noexcept {
        ForgeProgressBarStyle s;
        s.trackColor = theme.widgetBase;
        s.fillColor = theme.accent;
        s.textColor = theme.textPrimary;
        s.cornerRadius = theme.widgetRounding;
        s.trackSkin = theme.progressTrackSkin;
        s.fillSkin = theme.progressFillSkin;
        return s;
    }

    constexpr bool operator==(const ForgeProgressBarStyle& rhs) const noexcept {
        return textMode == rhs.textMode && trackColor == rhs.trackColor && fillColor == rhs.fillColor &&
               textColor == rhs.textColor && cornerRadius == rhs.cornerRadius && fontSize == rhs.fontSize &&
               trackSkin == rhs.trackSkin && fillSkin == rhs.fillSkin;
    }
};

struct ForgePanelStyle {
    ForgeColor bgColor = ForgeColor(0.055f, 0.062f, 0.076f, 0.68f);
    ForgeColor bgBottomColor = ForgeColor(0.025f, 0.028f, 0.036f, 0.82f);
    ForgeColor headerColor = ForgeColor(0.920f, 0.945f, 0.985f, 0.045f);
    ForgeColor borderColor = ForgeColor(0.900f, 0.935f, 0.990f, 0.18f);
    ForgeColor borderBottomColor = ForgeColor(0.900f, 0.935f, 0.990f, 0.06f);
    ForgeColor shadowColor = ForgeColor(0.0f, 0.0f, 0.0f, 0.72f);
    float cornerRadius = 12.0f;
    float borderWidth = 1.0f;
    float shadowBlur = 20.0f;
    ForgeNineSlice bgSkin{};

    static ForgePanelStyle FromTheme(const ForgeTheme& theme) noexcept {
        ForgePanelStyle s;
        s.bgColor = theme.panelBg;
        s.bgBottomColor = ForgeColor(theme.panelBg.r * 0.65f, theme.panelBg.g * 0.65f, theme.panelBg.b * 0.65f,
                                     theme.panelBg.a < 0.95f ? std::min(1.0f, theme.panelBg.a + 0.12f) : theme.panelBg.a);
        s.headerColor = theme.panelHeader;
        s.borderColor = theme.border;
        s.borderBottomColor = ForgeColor(theme.border.r, theme.border.g, theme.border.b, theme.border.a * 0.4f);
        s.cornerRadius = theme.windowRounding;
        s.borderWidth = theme.borderWidth;
        s.bgSkin = theme.panelBgSkin;
        return s;
    }

    constexpr bool operator==(const ForgePanelStyle& rhs) const noexcept {
        return bgColor == rhs.bgColor && bgBottomColor == rhs.bgBottomColor && headerColor == rhs.headerColor &&
               borderColor == rhs.borderColor && borderBottomColor == rhs.borderBottomColor &&
               shadowColor == rhs.shadowColor && cornerRadius == rhs.cornerRadius &&
               borderWidth == rhs.borderWidth && shadowBlur == rhs.shadowBlur && bgSkin == rhs.bgSkin;
    }
};

void SetContainerAlignment(ForgeAlignment alignment, ForgeContext* ctx = nullptr) noexcept;
void BeginAlign(ForgeAlignment alignment, float gap = -1.0f, ForgeContext* ctx = nullptr) noexcept;
void EndAlign(ForgeContext* ctx = nullptr) noexcept;
void BeginCenter(ForgeContext* ctx = nullptr) noexcept;
void EndCenter(ForgeContext* ctx = nullptr) noexcept;
void BeginRow(float height = 0.0f, float gap = 8.0f, ForgeAlignment alignment = ForgeAlignment::Center, ForgeContext* ctx = nullptr, ForgeRowFlags flags = ForgeRowFlags::None) noexcept;
void EndRow(ForgeContext* ctx = nullptr) noexcept;
float GetRemainingRowWidth(ForgeContext* ctx = nullptr) noexcept;

bool BeginPanel(std::string_view title, const ForgeDimension& width, const ForgeDimension& height, const ForgePanelStyle& style = {}, ForgeContext* ctx = nullptr);
void EndPanel(ForgeContext* ctx = nullptr);

// Immediate-mode content-hugging card container: auto-fits height around its children
// in a single pass via PatchRoundedBoxHeight and advances the parent layout cursor.
bool BeginCard(std::string_view id, const ForgeDimension& width = ForgeDimension::Grow(),
               const ForgePanelStyle& style = {}, float padding = 12.0f, ForgeContext* ctx = nullptr);
float EndCard(float* outHeight = nullptr, ForgeContext* ctx = nullptr);

// Signal-tracked retained panel: replays cached geometry in O(1) when bound signals
// and panel inputs are unchanged (returns false on cache hit; caller skips child widgets).
bool BeginRetainedPanel(std::string_view title, const ForgeDimension& width, const ForgeDimension& height,
                        const ForgeID* signalIds = nullptr, size_t signalCount = 0,
                        const ForgePanelStyle& style = {}, ForgeContext* ctx = nullptr);
void EndRetainedPanel(ForgeContext* ctx = nullptr);

bool BeginWindow(std::string_view title, float* posX, float* posY, float* width, float* height, bool* open = nullptr, const ForgePanelStyle& style = {}, ForgeContext* ctx = nullptr, ForgeWindowFlags flags = ForgeWindowFlags::None);
void EndWindow(ForgeContext* ctx = nullptr);

bool Button(std::string_view label, const ForgeDimension& width = ForgeDimension::Fit(), const ForgeDimension& height = ForgeDimension::Fit(), const ForgeButtonStyle& style = {}, ForgeContext* ctx = nullptr);

void Label(std::string_view text, float fontSize = 14.0f, const ForgeColor& color = ForgeColor(1.0f, 1.0f, 1.0f, 1.0f), ForgeContext* ctx = nullptr);

bool SliderFloat(std::string_view label, float* value, float min, float max, const ForgeDimension& width = ForgeDimension::Px(200.0f), const ForgeSliderStyle& style = {}, ForgeContext* ctx = nullptr);
bool SliderInt(std::string_view label, int32_t* value, int32_t min, int32_t max, const ForgeDimension& width = ForgeDimension::Px(200.0f), const ForgeSliderStyle& style = {}, ForgeContext* ctx = nullptr);

bool Checkbox(std::string_view label, bool* value, const ForgeCheckboxStyle& style = {}, ForgeContext* ctx = nullptr);
bool ToggleSwitch(std::string_view label, bool* value, const ForgeToggleSwitchStyle& style = {}, ForgeContext* ctx = nullptr);

enum class ForgeLabelPlacement : uint8_t {
    Right = 0, // Box on left, label to the right (default, matches Dear ImGui)
    Above = 1, // Label above full-width box (modern form layout)
    Left  = 2, // Fixed label column on left, box on right
    None  = 3  // Label hidden (still used for widget ID)
};

void SetDefaultLabelPlacement(ForgeLabelPlacement placement) noexcept;
ForgeLabelPlacement GetDefaultLabelPlacement() noexcept;
void PushLabelPlacement(ForgeLabelPlacement placement) noexcept;
void PopLabelPlacement() noexcept;

void BeginDisabled(bool disabled = true, ForgeContext* ctx = nullptr) noexcept;
void EndDisabled(ForgeContext* ctx = nullptr) noexcept;
bool IsDisabled(ForgeContext* ctx = nullptr) noexcept;

void PushFont(ForgeFontHandle font, ForgeContext* ctx = nullptr) noexcept;
void PopFont(ForgeContext* ctx = nullptr) noexcept;
ForgeFontHandle GetCurrentFont(ForgeContext* ctx = nullptr) noexcept;

void PushTheme(const ForgeTheme& theme, ForgeContext* ctx = nullptr) noexcept;
void PopTheme(ForgeContext* ctx = nullptr) noexcept;

void PushScale(float localScale, ForgeContext* ctx = nullptr) noexcept;
void PopScale(ForgeContext* ctx = nullptr) noexcept;
float GetCurrentScale(ForgeContext* ctx = nullptr) noexcept;

void SetMouseCursor(ForgeMouseCursor cursor, ForgeContext* ctx = nullptr) noexcept;
ForgeMouseCursor GetMouseCursor(ForgeContext* ctx = nullptr) noexcept;

bool IsItemHovered(ForgeContext* ctx = nullptr) noexcept;
bool IsItemActive(ForgeContext* ctx = nullptr) noexcept;
bool IsItemFocused(ForgeContext* ctx = nullptr) noexcept;
bool IsItemClicked(int32_t button = 0, ForgeContext* ctx = nullptr) noexcept;
bool IsItemDeactivatedAfterEdit(ForgeContext* ctx = nullptr) noexcept;
ForgeRect GetItemRect(ForgeContext* ctx = nullptr) noexcept;
void SetKeyboardFocusHere(int32_t offset = 0, ForgeContext* ctx = nullptr) noexcept;
bool IsItemNavFocused(ForgeContext* ctx = nullptr) noexcept;
void DrawFocusRing(const ForgeRect& bounds, float cornerRadius, ForgeContext* ctx = nullptr) noexcept;

float AnimateFloat(std::string_view id, float target, float speed, ForgeContext* ctx = nullptr) noexcept;
float SpringFloat(std::string_view id, float target, float stiffness, float damping, ForgeContext* ctx = nullptr) noexcept;
ForgeColor AnimateColor(std::string_view id, const ForgeColor& target, float speed, ForgeContext* ctx = nullptr) noexcept;

void TextWrapped(std::string_view text, float maxWidth = 0.0f, float fontSize = 14.0f, const ForgeColor& color = ForgeColor(1.0f, 1.0f, 1.0f, 1.0f), ForgeContext* ctx = nullptr);

bool TextInput(std::string_view label, char* buffer, size_t bufferCapacity, const ForgeDimension& width = ForgeDimension::Px(200.0f), ForgeContext* ctx = nullptr);

bool Dropdown(std::string_view label, int32_t* selectedIndex, const char* const* items, size_t itemCount, bool* isOpen, const ForgeDimension& width = ForgeDimension::Px(200.0f), ForgeContext* ctx = nullptr);

bool TabBar(std::string_view id, const char* const* tabNames, size_t tabCount, int32_t* selectedTab, ForgeContext* ctx = nullptr);

bool ColorPicker(std::string_view label, ForgeColor* color, const ForgeDimension& width = ForgeDimension::Px(200.0f), ForgeContext* ctx = nullptr);

void ProgressBar(float fraction, const ForgeDimension& width = ForgeDimension::Px(200.0f), const ForgeDimension& height = ForgeDimension::Px(16.0f), const ForgeColor& barColor = ForgeColor(0.20f, 0.65f, 0.95f, 1.0f), ForgeContext* ctx = nullptr);

bool CollapsingHeader(std::string_view label, bool* isExpanded, ForgeContext* ctx = nullptr);
bool CollapsingHeader(std::string_view label, bool defaultOpen = false, ForgeContext* ctx = nullptr);

bool ModalDialog(std::string_view title, bool* isOpen, const ForgeDimension& width = ForgeDimension::Px(400.0f), const ForgeDimension& height = ForgeDimension::Px(250.0f), ForgeContext* ctx = nullptr);
void EndModalDialog(ForgeContext* ctx = nullptr);

bool BeginScrollView(std::string_view label, const ForgeDimension& width, const ForgeDimension& height, float* scrollY, ForgeContext* ctx = nullptr);
bool BeginScrollViewStyled(std::string_view label, const ForgeDimension& width, const ForgeDimension& height, float* scrollY, const ForgeScrollbarStyle& scrollbarStyle, ForgeContext* ctx = nullptr);
void EndScrollView(ForgeContext* ctx = nullptr);

void ProgressBarStyled(float fraction, const ForgeDimension& width, const ForgeDimension& height, const ForgeProgressBarStyle& style, ForgeContext* ctx = nullptr);

}
