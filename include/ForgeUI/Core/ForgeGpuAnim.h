#pragma once

#include "ForgeTypes.h"
#include <cstdint>
#include <cstddef>

namespace forge {

inline constexpr uint32_t FORGE_MAX_GPU_ANIMS = 256;

enum class ForgeGpuAnimCurve : uint32_t {
    None = 0,
    Linear = 1,
    EaseOutCubic = 2,
    ExpDecay = 3,
    CritDampedSpring = 4
};

enum class ForgeGpuAnimField : uint32_t {
    Opacity = 0,
    Color = 1,
    WidthFrac = 2,
    RadialProgress = 3,
    OffsetXY = 4
};

// Closed-form GPU animation slot (48 bytes, std140/HLSL/MSL friendly: 3 x float4).
// 256 slots = 12,288 bytes (12 KiB), fitting comfortably in a single 16 KiB UBO/cbuffer.
struct alignas(16) ForgeGpuAnimSlot {
    float startValue[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
    float targetValue[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
    float startTime = 0.0f;
    float duration = 0.0f;       // > 0 for Linear/EaseOutCubic; rate/omega for ExpDecay/CritDampedSpring
    uint32_t curveType = 0;      // ForgeGpuAnimCurve
    uint32_t targetField = 0;    // ForgeGpuAnimField
};

static_assert(sizeof(ForgeGpuAnimSlot) == 48, "ForgeGpuAnimSlot must remain 48 bytes");

class ForgeGpuAnimTable {
public:
    ForgeGpuAnimTable() noexcept = default;

    void Reset() noexcept;

    // Allocates or updates a 1-based slot (1..FORGE_MAX_GPU_ANIMS) associated with `id`.
    // Returns 0 on failure.
    uint16_t Trigger(ForgeID id,
                     const float startVal[4],
                     const float targetVal[4],
                     float startTime,
                     float durationOrRate,
                     ForgeGpuAnimCurve curve,
                     ForgeGpuAnimField field) noexcept;

    uint16_t TriggerScalar(ForgeID id,
                           float startVal,
                           float targetVal,
                           float startTime,
                           float durationOrRate,
                           ForgeGpuAnimCurve curve,
                           ForgeGpuAnimField field) noexcept;

    void ClearSlot(uint16_t oneBasedSlot) noexcept;
    void ClearByID(ForgeID id) noexcept;

    uint16_t FindSlot(ForgeID id) const noexcept;

    // Closed-form evaluation matching the GPU vertex shader exactly.
    static float EvaluateFactor(const ForgeGpuAnimSlot& slot, float now) noexcept;
    bool EvaluateCPU(uint16_t oneBasedSlot, float now, float outVal[4]) const noexcept;

    // Returns true if any slot is still animating at `now`; false enables idle frame-skip.
    bool HasActiveAnimations(float now) const noexcept;

    const ForgeGpuAnimSlot* Slots() const noexcept { return m_slots; }
    uint32_t SlotCount() const noexcept { return m_highWater; }
    bool IsDirty() const noexcept { return m_dirty; }
    void ClearDirty() noexcept { m_dirty = false; }

private:
    ForgeGpuAnimSlot m_slots[FORGE_MAX_GPU_ANIMS]{};
    ForgeID m_slotIds[FORGE_MAX_GPU_ANIMS]{};
    uint32_t m_highWater = 0;
    bool m_dirty = false;
};

} // namespace forge
