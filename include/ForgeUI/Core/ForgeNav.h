#pragma once

#include "ForgeTypes.h"
#include "ForgeInput.h"
#include "ForgeTheme.h"
#include <cstdint>
#include <cstddef>

namespace forge {

class ForgeDrawList;

inline constexpr size_t FORGE_MAX_NAV_ITEMS = 512;

enum class ForgeFocusRingMode : uint8_t {
    Auto = 0,
    Manual = 1,
    Off = 2
};

enum class ForgeNavDir : uint8_t {
    None = 0,
    Up,
    Down,
    Left,
    Right
};

struct ForgeNavItem {
    ForgeID id = FORGE_INVALID_ID;
    ForgeRect bounds{};
    uint32_t order = 0;
};

class ForgeNavSystem {
public:
    ForgeNavSystem() noexcept = default;

    void BeginFrame() noexcept;
    void RegisterItem(ForgeID id, const ForgeRect& bounds) noexcept;
    void ProcessInput(ForgeInputState& input) noexcept;
    void Reset() noexcept;

    void SetFocusRingMode(ForgeFocusRingMode mode) noexcept { m_ringMode = mode; }
    ForgeFocusRingMode GetFocusRingMode() const noexcept { return m_ringMode; }

    size_t PrevItemCount() const noexcept { return m_counts[m_currBank ^ 1]; }
    size_t CurrentItemCount() const noexcept { return m_counts[m_currBank]; }
    const ForgeNavItem* PrevItems() const noexcept { return m_items[m_currBank ^ 1]; }
    const ForgeNavItem* CurrentItems() const noexcept { return m_items[m_currBank]; }

    ForgeID MoveFocus(ForgeID currentId, ForgeNavDir dir) const noexcept;
    bool FindItemBounds(ForgeID id, ForgeRect& outBounds) const noexcept;

    static void DrawFocusRing(ForgeDrawList& drawList, const ForgeRect& bounds, float cornerRadius, const ForgeTheme& theme) noexcept;

private:
    ForgeNavItem m_items[2][FORGE_MAX_NAV_ITEMS]{};
    size_t m_counts[2] = {0, 0};
    uint8_t m_currBank = 0;
    ForgeFocusRingMode m_ringMode = ForgeFocusRingMode::Auto;
};

} // namespace forge
