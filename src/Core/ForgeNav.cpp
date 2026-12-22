#include "ForgeUI/Core/ForgeNav.h"
#include "ForgeUI/Render/ForgeDrawList.h"
#include <cmath>
#include <limits>

namespace forge {

void ForgeNavSystem::Reset() noexcept {
    m_counts[0] = 0;
    m_counts[1] = 0;
    m_currBank = 0;
    m_ringMode = ForgeFocusRingMode::Auto;
}

void ForgeNavSystem::BeginFrame() noexcept {
    m_currBank ^= 1;
    m_counts[m_currBank] = 0;
}

void ForgeNavSystem::RegisterItem(ForgeID id, const ForgeRect& bounds) noexcept {
    if (id == FORGE_INVALID_ID || bounds.w <= 0.0f || bounds.h <= 0.0f) {
        return;
    }
    size_t& count = m_counts[m_currBank];
    if (count >= FORGE_MAX_NAV_ITEMS) {
        return;
    }
    ForgeNavItem& item = m_items[m_currBank][count];
    item.id = id;
    item.bounds = bounds;
    item.order = static_cast<uint32_t>(count);
    ++count;
}

bool ForgeNavSystem::FindItemBounds(ForgeID id, ForgeRect& outBounds) const noexcept {
    if (id == FORGE_INVALID_ID) return false;
    const uint8_t prevBank = m_currBank ^ 1;
    for (size_t i = 0; i < m_counts[prevBank]; ++i) {
        if (m_items[prevBank][i].id == id) {
            outBounds = m_items[prevBank][i].bounds;
            return true;
        }
    }
    for (size_t i = 0; i < m_counts[m_currBank]; ++i) {
        if (m_items[m_currBank][i].id == id) {
            outBounds = m_items[m_currBank][i].bounds;
            return true;
        }
    }
    return false;
}

ForgeID ForgeNavSystem::MoveFocus(ForgeID currentId, ForgeNavDir dir) const noexcept {
    const uint8_t bank = (m_counts[m_currBank] > 0) ? m_currBank : (m_currBank ^ 1);
    const size_t count = m_counts[bank];
    if (count == 0) return currentId;

    const ForgeNavItem* items = m_items[bank];
    if (currentId == FORGE_INVALID_ID || dir == ForgeNavDir::None) {
        return items[0].id;
    }

    size_t curIdx = count;
    for (size_t i = 0; i < count; ++i) {
        if (items[i].id == currentId) {
            curIdx = i;
            break;
        }
    }
    if (curIdx == count) {
        return items[0].id;
    }

    const ForgeRect& cb = items[curIdx].bounds;
    const float cx = cb.x + cb.w * 0.5f;
    const float cy = cb.y + cb.h * 0.5f;

    float bestScore = std::numeric_limits<float>::max();
    ForgeID bestId = FORGE_INVALID_ID;

    for (size_t i = 0; i < count; ++i) {
        if (i == curIdx || items[i].id == currentId) continue;

        const ForgeRect& tb = items[i].bounds;
        const float tx = tb.x + tb.w * 0.5f;
        const float ty = tb.y + tb.h * 0.5f;
        const float dx = tx - cx;
        const float dy = ty - cy;

        float primary = 0.0f;
        float perp = 0.0f;
        bool valid = false;

        switch (dir) {
            case ForgeNavDir::Right:
                if (dx > 1.0f) { primary = dx; perp = std::fabs(dy); valid = true; }
                break;
            case ForgeNavDir::Left:
                if (dx < -1.0f) { primary = -dx; perp = std::fabs(dy); valid = true; }
                break;
            case ForgeNavDir::Down:
                if (dy > 1.0f) { primary = dy; perp = std::fabs(dx); valid = true; }
                break;
            case ForgeNavDir::Up:
                if (dy < -1.0f) { primary = -dy; perp = std::fabs(dx); valid = true; }
                break;
            case ForgeNavDir::None:
            default:
                break;
        }

        if (!valid) continue;

        // Weighted cone scoring strongly prefers aligned neighbors in grids and lists.
        const float score = primary + 2.0f * perp;
        if (score < bestScore) {
            bestScore = score;
            bestId = items[i].id;
        }
    }

    return (bestId != FORGE_INVALID_ID) ? bestId : currentId;
}

void ForgeNavSystem::ProcessInput(ForgeInputState& input) noexcept {
    const size_t count = m_counts[m_currBank];
    if (count == 0) return;

    const bool anyDir = input.navUp || input.navDown || input.navLeft || input.navRight;
    const bool anyCycle = input.navPrev || input.navNext;
    if (!anyDir && !anyCycle) return;

    input.navActive = true;
    const ForgeNavItem* items = m_items[m_currBank];

    size_t curIdx = count;
    for (size_t i = 0; i < count; ++i) {
        if (items[i].id == input.focusedId) {
            curIdx = i;
            break;
        }
    }

    if (curIdx == count) {
        input.focusedId = items[0].id;
        return;
    }

    if (input.navNext) {
        input.focusedId = items[(curIdx + 1) % count].id;
        return;
    }
    if (input.navPrev) {
        input.focusedId = items[(curIdx + count - 1) % count].id;
        return;
    }

    ForgeNavDir dir = ForgeNavDir::None;
    if (input.navRight) dir = ForgeNavDir::Right;
    else if (input.navLeft) dir = ForgeNavDir::Left;
    else if (input.navDown) dir = ForgeNavDir::Down;
    else if (input.navUp) dir = ForgeNavDir::Up;

    ForgeID nextId = MoveFocus(input.focusedId, dir);
    if (nextId != input.focusedId) {
        input.focusedId = nextId;
    }
}

void ForgeNavSystem::DrawFocusRing(ForgeDrawList& drawList, const ForgeRect& bounds, float cornerRadius, const ForgeTheme& theme) noexcept {
    const float offset = theme.focusRingOffset;
    const float thickness = theme.focusRingThickness;
    if (thickness <= 0.0f || theme.focusRingColor.a <= 0.0f) return;

    const ForgeVec2 pMin(bounds.x - offset, bounds.y - offset);
    const ForgeVec2 pMax(bounds.x + bounds.w + offset, bounds.y + bounds.h + offset);
    drawList.AddBorder(pMin, pMax, cornerRadius + offset, thickness, theme.focusRingColor.ToRGBA8());
}

} // namespace forge
