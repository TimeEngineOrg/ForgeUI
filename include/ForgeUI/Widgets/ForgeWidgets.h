#pragma once

#include "../Core/ForgeTypes.h"
#include "../Core/ForgeID.h"
#include "../Core/ForgeContext.h"
#include "../Core/ForgeTheme.h"
#include <string_view>

namespace forge {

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
};

struct ForgeSliderStyle {
    ForgeColor trackBg = ForgeColor(1.0f, 0.973f, 0.933f, 0.055f);
    ForgeColor fillBg = ForgeColor(0.910f, 0.580f, 0.204f, 0.34f);
    ForgeColor thumbBg = ForgeColor(0.988f, 0.827f, 0.553f, 0.95f);
    ForgeColor thumbHoverBg = ForgeColor(1.0f, 0.973f, 0.933f, 1.0f);
    ForgeColor textColor = ForgeColor(0.969f, 0.961f, 0.949f, 1.0f);
    float height = 26.0f;
    float thumbWidth = 3.0f;
    float cornerRadius = 6.0f;
    float fontSize = 12.5f;
};

struct ForgeCheckboxStyle {
    ForgeColor boxBg = ForgeColor(1.0f, 0.973f, 0.933f, 0.055f);
    ForgeColor checkColor = ForgeColor(0.910f, 0.580f, 0.204f, 1.0f);
    ForgeColor borderColor = ForgeColor(1.0f, 0.973f, 0.933f, 0.22f);
    ForgeColor textColor = ForgeColor(0.925f, 0.914f, 0.898f, 1.0f);
    float boxSize = 16.0f;
    float cornerRadius = 5.0f;
    float borderWidth = 1.0f;
    float fontSize = 13.0f;
};

struct ForgePanelStyle {
    ForgeColor bgColor = ForgeColor(0.102f, 0.094f, 0.090f, 0.68f);
    ForgeColor bgBottomColor = ForgeColor(0.051f, 0.047f, 0.043f, 0.80f);
    ForgeColor headerColor = ForgeColor(1.0f, 0.973f, 0.933f, 0.036f);
    ForgeColor borderColor = ForgeColor(1.0f, 0.973f, 0.933f, 0.20f);
    ForgeColor borderBottomColor = ForgeColor(1.0f, 0.973f, 0.933f, 0.06f);
    ForgeColor shadowColor = ForgeColor(0.0f, 0.0f, 0.0f, 0.62f);
    float cornerRadius = 12.0f;
    float borderWidth = 1.0f;
    float shadowBlur = 20.0f;
};

bool BeginPanel(std::string_view title, const ForgeDimension& width, const ForgeDimension& height, const ForgePanelStyle& style = {}, ForgeContext* ctx = nullptr);
void EndPanel(ForgeContext* ctx = nullptr);

// Signal-tracked retained panel: replays cached geometry in O(1) when bound signals
// and panel inputs are unchanged (returns false on cache hit; caller skips child widgets).
bool BeginRetainedPanel(std::string_view title, const ForgeDimension& width, const ForgeDimension& height,
                        const ForgeID* signalIds = nullptr, size_t signalCount = 0,
                        const ForgePanelStyle& style = {}, ForgeContext* ctx = nullptr);
void EndRetainedPanel(ForgeContext* ctx = nullptr);

bool BeginWindow(std::string_view title, float* posX, float* posY, float* width, float* height, bool* open = nullptr, const ForgePanelStyle& style = {}, ForgeContext* ctx = nullptr);
void EndWindow(ForgeContext* ctx = nullptr);

bool Button(std::string_view label, const ForgeDimension& width = ForgeDimension::Fit(), const ForgeDimension& height = ForgeDimension::Fit(), const ForgeButtonStyle& style = {}, ForgeContext* ctx = nullptr);

void Label(std::string_view text, float fontSize = 14.0f, const ForgeColor& color = ForgeColor(1.0f, 1.0f, 1.0f, 1.0f), ForgeContext* ctx = nullptr);

bool SliderFloat(std::string_view label, float* value, float min, float max, const ForgeDimension& width = ForgeDimension::Px(200.0f), const ForgeSliderStyle& style = {}, ForgeContext* ctx = nullptr);
bool SliderInt(std::string_view label, int32_t* value, int32_t min, int32_t max, const ForgeDimension& width = ForgeDimension::Px(200.0f), const ForgeSliderStyle& style = {}, ForgeContext* ctx = nullptr);

bool Checkbox(std::string_view label, bool* value, const ForgeCheckboxStyle& style = {}, ForgeContext* ctx = nullptr);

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
void EndScrollView(ForgeContext* ctx = nullptr);

}
