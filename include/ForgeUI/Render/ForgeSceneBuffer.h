#pragma once

#include "../Core/ForgeTypes.h"
#include "ForgeDrawList.h"
#include <cstdint>
#include <cstddef>

namespace forge {

inline constexpr uint32_t FORGE_INVALID_SCENE_SLOT = 0xFFFFFFFFu;
inline constexpr uint32_t FORGE_MAX_DIRTY_RANGES = 64;

// Compact 32-byte per-primitive GPU instance record (2 primitives per 64-byte cache line).
// Replaces 4 x 32 B vertices + 6 x 2 B indices (140 B/quad) with 32 B/primitive (4.375x smaller).
struct alignas(16) ForgeGpuPrimitive {
    float x = 0.0f;                  // 4 B: screen left
    float y = 0.0f;                  // 4 B: screen top
    float w = 0.0f;                  // 4 B: width in px (0 = hidden/freed slot)
    float h = 0.0f;                  // 4 B: height in px
    uint32_t colorRGBA = 0;          // 4 B: packed fill RGBA8
    uint32_t borderRGBAndClip = 0;   // 4 B: bits 0..6 clipIndex (0..127), bits 7..30 border RGB
    uint32_t shapePacked = 0;        // 4 B: same encoding as ForgePackShape / ForgePackShapeWithBorder / ForgePackRadialMask
    uint32_t animAndAux = 0;         // 4 B: bits 0..15 animSlot (0 = none, 1..256 = 1-based slot), bits 16..31 aux/flags

    static ForgeGpuPrimitive MakeRect(float x_, float y_, float w_, float h_, uint32_t colorRGBA_, uint32_t clipIdx = 0) noexcept {
        ForgeGpuPrimitive p{};
        p.x = x_; p.y = y_; p.w = w_; p.h = h_;
        p.colorRGBA = colorRGBA_;
        p.borderRGBAndClip = clipIdx & 0x7Fu;
        p.shapePacked = ForgePackShape(0.0f, 0.0f, ForgeShapeType::Rectangle, FORGE_CORNER_NONE);
        return p;
    }

    static ForgeGpuPrimitive MakeRoundedRect(float x_, float y_, float w_, float h_, float radius,
                                             uint32_t colorRGBA_, uint8_t cornerMask = FORGE_CORNER_ALL, uint32_t clipIdx = 0) noexcept {
        ForgeGpuPrimitive p{};
        p.x = x_; p.y = y_; p.w = w_; p.h = h_;
        p.colorRGBA = colorRGBA_;
        p.borderRGBAndClip = clipIdx & 0x7Fu;
        p.shapePacked = ForgePackShape(radius, 0.0f, ForgeShapeType::RoundedRect, cornerMask);
        return p;
    }

    static ForgeGpuPrimitive MakeRoundedRectWithBorder(float x_, float y_, float w_, float h_, float radius,
                                                       uint32_t fillRGBA, float borderWidth, uint32_t borderRGBA,
                                                       uint8_t cornerMask = FORGE_CORNER_ALL, uint32_t clipIdx = 0) noexcept {
        ForgeGpuPrimitive p{};
        p.x = x_; p.y = y_; p.w = w_; p.h = h_;
        p.colorRGBA = fillRGBA;
        p.borderRGBAndClip = ForgePackBorderColorToClip(clipIdx, borderRGBA);
        p.shapePacked = ForgePackShapeWithBorder(radius, borderWidth, cornerMask, borderRGBA);
        return p;
    }

    static ForgeGpuPrimitive MakeCircle(float cx, float cy, float radius, uint32_t colorRGBA_, uint32_t clipIdx = 0) noexcept {
        ForgeGpuPrimitive p{};
        p.x = cx - radius; p.y = cy - radius; p.w = radius * 2.0f; p.h = radius * 2.0f;
        p.colorRGBA = colorRGBA_;
        p.borderRGBAndClip = clipIdx & 0x7Fu;
        p.shapePacked = ForgePackShape(radius, 0.0f, ForgeShapeType::Circle, FORGE_CORNER_ALL);
        return p;
    }

    static ForgeGpuPrimitive MakeRadialGauge(float cx, float cy, float outerRadius, float innerRadius,
                                             float progress, uint32_t colorRGBA_,
                                             float startAngleRad = -1.57079632679f,
                                             bool clockwise = true, bool invert = false,
                                             uint32_t clipIdx = 0) noexcept {
        ForgeGpuPrimitive p{};
        p.x = cx - outerRadius; p.y = cy - outerRadius;
        p.w = outerRadius * 2.0f; p.h = outerRadius * 2.0f;
        p.colorRGBA = colorRGBA_;
        p.borderRGBAndClip = clipIdx & 0x7Fu;
        float innerFrac = (outerRadius > 0.0f) ? (innerRadius / outerRadius) : 0.0f;
        p.shapePacked = ForgePackRadialMask(progress, innerFrac, startAngleRad, clockwise, invert);
        return p;
    }

    void SetAnimSlot(uint16_t oneBasedSlot) noexcept {
        animAndAux = (animAndAux & 0xFFFF0000u) | static_cast<uint32_t>(oneBasedSlot);
    }

    uint16_t GetAnimSlot() const noexcept {
        return static_cast<uint16_t>(animAndAux & 0xFFFFu);
    }
};

static_assert(sizeof(ForgeGpuPrimitive) == 32, "ForgeGpuPrimitive must remain 32 bytes");

struct ForgeDirtyRange {
    uint32_t first = 0;
    uint32_t count = 0;
};

class ForgeSceneBuffer {
public:
    explicit ForgeSceneBuffer(uint32_t initialCapacity = 1024) noexcept;
    ~ForgeSceneBuffer() noexcept;

    ForgeSceneBuffer(const ForgeSceneBuffer&) = delete;
    ForgeSceneBuffer& operator=(const ForgeSceneBuffer&) = delete;
    ForgeSceneBuffer(ForgeSceneBuffer&& other) noexcept;
    ForgeSceneBuffer& operator=(ForgeSceneBuffer&& other) noexcept;

    bool Reserve(uint32_t newCapacity) noexcept;
    void Clear() noexcept;

    // O(1) slot allocation & release (zero heap allocations in steady state).
    uint32_t AllocSlot() noexcept;
    void FreeSlot(uint32_t slot) noexcept;

    // Writes primitive data and records a dirty range ONLY if the 32-byte payload changed.
    bool WriteSlot(uint32_t slot, const ForgeGpuPrimitive& prim) noexcept;
    const ForgeGpuPrimitive* GetSlot(uint32_t slot) const noexcept;

    const ForgeGpuPrimitive* Data() const noexcept { return m_primitives; }
    uint32_t Capacity() const noexcept { return m_capacity; }
    uint32_t ActiveSpan() const noexcept { return m_highWater; }
    uint32_t LiveCount() const noexcept { return m_liveCount; }

    const ForgeDirtyRange* DirtyRanges() const noexcept { return m_dirtyRanges; }
    uint32_t DirtyRangeCount() const noexcept { return m_dirtyRangeCount; }
    uint32_t DirtySlotCount() const noexcept;
    bool IsDirty() const noexcept { return m_dirtyRangeCount > 0; }
    void ClearDirty() noexcept { m_dirtyRangeCount = 0; }

    size_t AllocatedBytes() const noexcept {
        return static_cast<size_t>(m_capacity) * (sizeof(ForgeGpuPrimitive) + sizeof(uint32_t));
    }

private:
    void MarkSlotDirty(uint32_t slot) noexcept;
    void FreeBuffers() noexcept;

    ForgeGpuPrimitive* m_primitives = nullptr;
    uint32_t* m_freeSlots = nullptr;
    uint32_t m_capacity = 0;
    uint32_t m_highWater = 0;
    uint32_t m_liveCount = 0;
    uint32_t m_freeCount = 0;

    ForgeDirtyRange m_dirtyRanges[FORGE_MAX_DIRTY_RANGES]{};
    uint32_t m_dirtyRangeCount = 0;
};

} // namespace forge
