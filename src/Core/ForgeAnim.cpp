#include "ForgeUI/Core/ForgeAnim.h"
#include <cmath>
#include <algorithm>

namespace forge {

namespace {
inline constexpr float kAnimEpsilon = 1e-4f;
inline constexpr float kMaxSpringDt = 0.05f;
inline constexpr uint64_t kStaleFrameThreshold = 2;

static inline float ClampDt(float dt) noexcept {
    if (dt < 0.0f) return 0.0f;
    return std::min(dt, kMaxSpringDt);
}

static inline bool NearEqual(float a, float b) noexcept {
    return std::fabs(a - b) < kAnimEpsilon;
}
} // namespace

void ForgeAnimTable::Reset() noexcept {
    for (size_t i = 0; i < FORGE_ANIM_TABLE_SIZE; ++i) {
        m_entries[i] = {};
    }
    m_frameIndex = 0;
}

const ForgeAnimEntry* ForgeAnimTable::Find(ForgeID id) const noexcept {
    if (id == FORGE_INVALID_ID) return nullptr;
    const size_t mask = FORGE_ANIM_TABLE_SIZE - 1;
    const size_t start = static_cast<size_t>(id) & mask;
    for (size_t i = 0; i < FORGE_ANIM_TABLE_SIZE; ++i) {
        const ForgeAnimEntry& e = m_entries[(start + i) & mask];
        if (e.id == id) return &e;
        if (e.id == FORGE_INVALID_ID) return nullptr;
    }
    return nullptr;
}

ForgeAnimEntry* ForgeAnimTable::FindOrCreate(ForgeID id, const ForgeVec4& initialValue) noexcept {
    if (id == FORGE_INVALID_ID) return nullptr;
    const size_t mask = FORGE_ANIM_TABLE_SIZE - 1;
    const size_t start = static_cast<size_t>(id) & mask;

    ForgeAnimEntry* staleCandidate = nullptr;
    size_t emptyCount = 0;

    for (size_t i = 0; i < FORGE_ANIM_TABLE_SIZE; ++i) {
        ForgeAnimEntry& e = m_entries[(start + i) & mask];
        if (e.id == id) {
            e.lastTouchedFrame = m_frameIndex;
            return &e;
        }
        if (e.id == FORGE_INVALID_ID) {
            // Track if table is under high load (>75%) so we can reclaim stale slots instead of filling completely.
            emptyCount++;
            if (staleCandidate && i > (FORGE_ANIM_TABLE_SIZE * 3) / 4) {
                *staleCandidate = {};
                staleCandidate->id = id;
                staleCandidate->value = initialValue;
                staleCandidate->lastTouchedFrame = m_frameIndex;
                return staleCandidate;
            }
            e = {};
            e.id = id;
            e.value = initialValue;
            e.lastTouchedFrame = m_frameIndex;
            return &e;
        }
        if (!staleCandidate && m_frameIndex > e.lastTouchedFrame &&
            (m_frameIndex - e.lastTouchedFrame) > kStaleFrameThreshold) {
            staleCandidate = &e;
        }
    }

    (void)emptyCount;
    if (staleCandidate) {
        *staleCandidate = {};
        staleCandidate->id = id;
        staleCandidate->value = initialValue;
        staleCandidate->lastTouchedFrame = m_frameIndex;
        return staleCandidate;
    }
    return nullptr;
}

float ForgeAnimTable::AnimateFloat(ForgeID id, float target, float speed, float dt) noexcept {
    ForgeAnimEntry* e = FindOrCreate(id, ForgeVec4(target, 0.0f, 0.0f, 0.0f));
    if (!e) return target;

    const float cdt = std::max(0.0f, dt);
    if (speed <= 0.0f || cdt == 0.0f) {
        e->active = !NearEqual(e->value.x, target);
        return e->value.x;
    }

    const float diff = e->value.x - target;
    if (std::fabs(diff) < kAnimEpsilon) {
        e->value.x = target;
        e->velocity.x = 0.0f;
        e->active = false;
        return target;
    }

    const float factor = std::exp(-speed * cdt);
    const float next = target + diff * factor;
    if (NearEqual(next, target)) {
        e->value.x = target;
        e->velocity.x = 0.0f;
        e->active = false;
    } else {
        e->velocity.x = (next - e->value.x) / cdt;
        e->value.x = next;
        e->active = true;
    }
    return e->value.x;
}

float ForgeAnimTable::SpringFloat(ForgeID id, float target, float stiffness, float damping, float dt) noexcept {
    ForgeAnimEntry* e = FindOrCreate(id, ForgeVec4(target, 0.0f, 0.0f, 0.0f));
    if (!e) return target;

    const float h = ClampDt(dt);
    if (h <= 0.0f) {
        return e->value.x;
    }

    const float k = std::max(0.0f, stiffness);
    const float c = std::max(0.0f, damping);
    const float disp = e->value.x - target;
    const float accel = -k * disp - c * e->velocity.x;

    e->velocity.x += accel * h;
    e->value.x += e->velocity.x * h;

    if (std::fabs(e->value.x - target) < kAnimEpsilon && std::fabs(e->velocity.x) < kAnimEpsilon) {
        e->value.x = target;
        e->velocity.x = 0.0f;
        e->active = false;
    } else {
        e->active = true;
    }
    return e->value.x;
}

ForgeVec4 ForgeAnimTable::AnimateVec4(ForgeID id, const ForgeVec4& target, float speed, float dt) noexcept {
    ForgeAnimEntry* e = FindOrCreate(id, target);
    if (!e) return target;

    const float cdt = std::max(0.0f, dt);
    if (speed <= 0.0f || cdt == 0.0f) {
        e->active = !(NearEqual(e->value.x, target.x) && NearEqual(e->value.y, target.y) &&
                      NearEqual(e->value.z, target.z) && NearEqual(e->value.w, target.w));
        return e->value;
    }

    const float factor = std::exp(-speed * cdt);
    auto step = [factor](float& cur, float tgt, float& vel, float delta) noexcept -> bool {
        const float d = cur - tgt;
        if (std::fabs(d) < kAnimEpsilon) {
            cur = tgt;
            vel = 0.0f;
            return false;
        }
        const float next = tgt + d * factor;
        if (NearEqual(next, tgt)) {
            cur = tgt;
            vel = 0.0f;
            return false;
        }
        vel = (next - cur) / delta;
        cur = next;
        return true;
    };

    bool any = false;
    any |= step(e->value.x, target.x, e->velocity.x, cdt);
    any |= step(e->value.y, target.y, e->velocity.y, cdt);
    any |= step(e->value.z, target.z, e->velocity.z, cdt);
    any |= step(e->value.w, target.w, e->velocity.w, cdt);
    e->active = any;
    return e->value;
}

ForgeColor ForgeAnimTable::AnimateColor(ForgeID id, const ForgeColor& target, float speed, float dt) noexcept {
    ForgeVec4 v = AnimateVec4(id, ForgeVec4(target.r, target.g, target.b, target.a), speed, dt);
    return ForgeColor(v.x, v.y, v.z, v.w);
}

void ForgeAnimTable::SetAnimFloat(ForgeID id, float value, float velocity) noexcept {
    ForgeAnimEntry* e = FindOrCreate(id, ForgeVec4(value, 0.0f, 0.0f, 0.0f));
    if (!e) return;
    e->value.x = value;
    e->velocity.x = velocity;
    e->active = (std::fabs(velocity) >= kAnimEpsilon);
}

void ForgeAnimTable::SetAnimVec4(ForgeID id, const ForgeVec4& value, const ForgeVec4& velocity) noexcept {
    ForgeAnimEntry* e = FindOrCreate(id, value);
    if (!e) return;
    e->value = value;
    e->velocity = velocity;
    e->active = (std::fabs(velocity.x) >= kAnimEpsilon || std::fabs(velocity.y) >= kAnimEpsilon ||
                 std::fabs(velocity.z) >= kAnimEpsilon || std::fabs(velocity.w) >= kAnimEpsilon);
}

void ForgeAnimTable::ResetAnim(ForgeID id) noexcept {
    if (id == FORGE_INVALID_ID) return;
    const size_t mask = FORGE_ANIM_TABLE_SIZE - 1;
    const size_t start = static_cast<size_t>(id) & mask;
    for (size_t i = 0; i < FORGE_ANIM_TABLE_SIZE; ++i) {
        size_t hole = (start + i) & mask;
        if (m_entries[hole].id == id) {
            // Backward-shift deletion preserves open-addressing probe chains without tombstones.
            size_t scan = (hole + 1) & mask;
            for (size_t j = 1; j < FORGE_ANIM_TABLE_SIZE; ++j) {
                if (m_entries[scan].id == FORGE_INVALID_ID) {
                    break;
                }
                const size_t natural = static_cast<size_t>(m_entries[scan].id) & mask;
                const size_t distScan = (scan - natural) & mask;
                const size_t distHole = (hole - natural) & mask;
                if (distHole < distScan) {
                    m_entries[hole] = m_entries[scan];
                    hole = scan;
                }
                scan = (scan + 1) & mask;
            }
            m_entries[hole] = {};
            return;
        }
        if (m_entries[hole].id == FORGE_INVALID_ID) return;
    }
}

bool ForgeAnimTable::IsAnimating(ForgeID id) const noexcept {
    const ForgeAnimEntry* e = Find(id);
    return e ? e->active : false;
}

size_t ForgeAnimTable::ActiveCount() const noexcept {
    size_t n = 0;
    for (size_t i = 0; i < FORGE_ANIM_TABLE_SIZE; ++i) {
        if (m_entries[i].id != FORGE_INVALID_ID && m_entries[i].active) {
            ++n;
        }
    }
    return n;
}

} // namespace forge
