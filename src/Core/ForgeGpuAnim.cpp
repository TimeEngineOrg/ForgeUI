#include "ForgeUI/Core/ForgeGpuAnim.h"
#include <cmath>
#include <cstring>

namespace forge {

void ForgeGpuAnimTable::Reset() noexcept {
    std::memset(m_slots, 0, sizeof(m_slots));
    std::memset(m_slotIds, 0, sizeof(m_slotIds));
    m_highWater = 0;
    m_dirty = true;
}

uint16_t ForgeGpuAnimTable::FindSlot(ForgeID id) const noexcept {
    if (id == FORGE_INVALID_ID) return 0;
    for (uint32_t i = 0; i < m_highWater; ++i) {
        if (m_slotIds[i] == id) {
            return static_cast<uint16_t>(i + 1);
        }
    }
    return 0;
}

uint16_t ForgeGpuAnimTable::Trigger(ForgeID id,
                                    const float startVal[4],
                                    const float targetVal[4],
                                    float startTime,
                                    float durationOrRate,
                                    ForgeGpuAnimCurve curve,
                                    ForgeGpuAnimField field) noexcept {
    if (id == FORGE_INVALID_ID) return 0;

    uint32_t idx = FORGE_MAX_GPU_ANIMS;
    uint32_t firstFree = FORGE_MAX_GPU_ANIMS;
    for (uint32_t i = 0; i < FORGE_MAX_GPU_ANIMS; ++i) {
        if (m_slotIds[i] == id) {
            idx = i;
            break;
        }
        if (firstFree == FORGE_MAX_GPU_ANIMS && m_slotIds[i] == FORGE_INVALID_ID) {
            firstFree = i;
        }
    }
    if (idx == FORGE_MAX_GPU_ANIMS) {
        if (firstFree == FORGE_MAX_GPU_ANIMS) return 0;
        idx = firstFree;
    }

    ForgeGpuAnimSlot& s = m_slots[idx];
    for (int k = 0; k < 4; ++k) {
        s.startValue[k] = startVal ? startVal[k] : 0.0f;
        s.targetValue[k] = targetVal ? targetVal[k] : 0.0f;
    }
    s.startTime = startTime;
    s.duration = durationOrRate > 0.0f ? durationOrRate : 0.0001f;
    s.curveType = static_cast<uint32_t>(curve);
    s.targetField = static_cast<uint32_t>(field);

    m_slotIds[idx] = id;
    if (idx + 1 > m_highWater) {
        m_highWater = idx + 1;
    }
    m_dirty = true;
    return static_cast<uint16_t>(idx + 1);
}

uint16_t ForgeGpuAnimTable::TriggerScalar(ForgeID id,
                                          float startVal,
                                          float targetVal,
                                          float startTime,
                                          float durationOrRate,
                                          ForgeGpuAnimCurve curve,
                                          ForgeGpuAnimField field) noexcept {
    const float s[4] = { startVal, startVal, startVal, startVal };
    const float t[4] = { targetVal, targetVal, targetVal, targetVal };
    return Trigger(id, s, t, startTime, durationOrRate, curve, field);
}

void ForgeGpuAnimTable::ClearSlot(uint16_t oneBasedSlot) noexcept {
    if (oneBasedSlot == 0 || oneBasedSlot > FORGE_MAX_GPU_ANIMS) return;
    uint32_t idx = static_cast<uint32_t>(oneBasedSlot - 1);
    m_slots[idx] = {};
    m_slotIds[idx] = FORGE_INVALID_ID;
    m_dirty = true;
}

void ForgeGpuAnimTable::ClearByID(ForgeID id) noexcept {
    uint16_t slot = FindSlot(id);
    if (slot != 0) ClearSlot(slot);
}

float ForgeGpuAnimTable::EvaluateFactor(const ForgeGpuAnimSlot& slot, float now) noexcept {
    const float elapsed = now - slot.startTime;
    if (elapsed <= 0.0f) return 0.0f;

    const auto curve = static_cast<ForgeGpuAnimCurve>(slot.curveType);
    switch (curve) {
        case ForgeGpuAnimCurve::Linear: {
            float u = elapsed / (slot.duration > 1e-5f ? slot.duration : 1e-5f);
            return u >= 1.0f ? 1.0f : u;
        }
        case ForgeGpuAnimCurve::EaseOutCubic: {
            float u = elapsed / (slot.duration > 1e-5f ? slot.duration : 1e-5f);
            if (u >= 1.0f) return 1.0f;
            float inv = 1.0f - u;
            return 1.0f - inv * inv * inv;
        }
        case ForgeGpuAnimCurve::ExpDecay: {
            // duration holds decay rate lambda (e.g. 10.0)
            float f = 1.0f - std::exp(-slot.duration * elapsed);
            return f >= 0.9995f ? 1.0f : f;
        }
        case ForgeGpuAnimCurve::CritDampedSpring: {
            // Closed-form critically damped spring with zero initial velocity:
            // f(t) = 1 - (1 + omega * t) * exp(-omega * t)
            float wt = slot.duration * elapsed;
            float f = 1.0f - (1.0f + wt) * std::exp(-wt);
            return f >= 0.9995f ? 1.0f : f;
        }
        default:
            return 1.0f;
    }
}

bool ForgeGpuAnimTable::EvaluateCPU(uint16_t oneBasedSlot, float now, float outVal[4]) const noexcept {
    if (!outVal || oneBasedSlot == 0 || oneBasedSlot > m_highWater) return false;
    const ForgeGpuAnimSlot& s = m_slots[oneBasedSlot - 1];
    if (s.curveType == 0) return false;
    const float f = EvaluateFactor(s, now);
    for (int k = 0; k < 4; ++k) {
        outVal[k] = s.startValue[k] + (s.targetValue[k] - s.startValue[k]) * f;
    }
    return true;
}

bool ForgeGpuAnimTable::HasActiveAnimations(float now) const noexcept {
    for (uint32_t i = 0; i < m_highWater; ++i) {
        if (m_slotIds[i] == FORGE_INVALID_ID) continue;
        const ForgeGpuAnimSlot& s = m_slots[i];
        if (s.curveType == 0) continue;
        if (EvaluateFactor(s, now) < 1.0f) {
            return true;
        }
    }
    return false;
}

} // namespace forge
