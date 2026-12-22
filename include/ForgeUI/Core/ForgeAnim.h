#pragma once

#include "ForgeTypes.h"
#include <cstdint>
#include <cstddef>

namespace forge {

inline constexpr size_t FORGE_ANIM_TABLE_SIZE = 512;

struct ForgeAnimEntry {
    ForgeID id = FORGE_INVALID_ID;
    ForgeVec4 value{};
    ForgeVec4 velocity{};
    uint64_t lastTouchedFrame = 0;
    bool active = false;
};

class ForgeAnimTable {
public:
    ForgeAnimTable() noexcept = default;

    void BeginFrame(uint64_t frameIndex) noexcept { m_frameIndex = frameIndex; }
    void Reset() noexcept;

    float AnimateFloat(ForgeID id, float target, float speed, float dt) noexcept;
    float SpringFloat(ForgeID id, float target, float stiffness, float damping, float dt) noexcept;
    ForgeVec4 AnimateVec4(ForgeID id, const ForgeVec4& target, float speed, float dt) noexcept;
    ForgeColor AnimateColor(ForgeID id, const ForgeColor& target, float speed, float dt) noexcept;

    void SetAnimFloat(ForgeID id, float value, float velocity = 0.0f) noexcept;
    void SetAnimVec4(ForgeID id, const ForgeVec4& value, const ForgeVec4& velocity = {}) noexcept;
    void ResetAnim(ForgeID id) noexcept;
    bool IsAnimating(ForgeID id) const noexcept;
    size_t ActiveCount() const noexcept;

private:
    ForgeAnimEntry* FindOrCreate(ForgeID id, const ForgeVec4& initialValue) noexcept;
    const ForgeAnimEntry* Find(ForgeID id) const noexcept;

    ForgeAnimEntry m_entries[FORGE_ANIM_TABLE_SIZE]{};
    uint64_t m_frameIndex = 0;
};

} // namespace forge
