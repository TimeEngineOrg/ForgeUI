#pragma once

#include "../Core/ForgeTypes.h"
#include "ForgeDrawList.h"
#include <cstdint>
#include <cstddef>

namespace forge {

class ForgeContext;

inline constexpr size_t FORGE_MAX_CACHED_REGIONS = 64;
#ifndef FORGE_MAX_CACHED_CMDS_PER_REGION
#define FORGE_MAX_CACHED_CMDS_PER_REGION 64u
#endif

struct ForgeCachedCmdSlice {
    ForgeShapeType shapeType = ForgeShapeType::Rectangle;
    uint64_t textureHandle = 0;
    uint32_t vertOffset = 0;
    uint32_t vertCount = 0;
    uint32_t idxOffset = 0;
    uint32_t idxCount = 0;
    uint32_t clipOffset = 0;
    uint32_t clipCount = 0;
};

struct ForgeCachedRegion {
    ForgeID id = FORGE_INVALID_ID;
    uint64_t contentKey = 0;
    uint64_t lastFrameUsed = 0;

    ForgeDrawVertex* vertices = nullptr;
    uint32_t vertCapacity = 0;
    uint32_t vertCount = 0;

    uint16_t* indices = nullptr;
    uint32_t idxCapacity = 0;
    uint32_t idxCount = 0;

    ForgeVec4* clips = nullptr;
    uint32_t clipCapacity = 0;
    uint32_t clipCount = 0;

    ForgeCachedCmdSlice* cmds = nullptr;
    uint32_t cmdCapacity = 0;
    uint32_t cmdCount = 0;
    ForgeVec2 origin{0.0f, 0.0f};
    bool valid = false;
};

class ForgeDrawCache {
public:
    ForgeDrawCache() noexcept = default;
    ~ForgeDrawCache() noexcept;

    ForgeDrawCache(const ForgeDrawCache&) = delete;
    ForgeDrawCache& operator=(const ForgeDrawCache&) = delete;
    ForgeDrawCache(ForgeDrawCache&& other) noexcept;
    ForgeDrawCache& operator=(ForgeDrawCache&& other) noexcept;

    // Returns true on cache MISS (caller should build the region and call EndRegion).
    // Returns false on cache HIT (cached geometry was already replayed into drawList).
    bool BeginRegion(ForgeID id, uint64_t contentKey, ForgeDrawList& drawList, uint64_t frameIndex,
                     const ForgeVec2& currentOrigin = {0.0f, 0.0f}) noexcept;
    void EndRegion(ForgeDrawList& drawList) noexcept;

    void Invalidate(ForgeID id) noexcept;
    void InvalidateAll() noexcept;

    uint32_t GetHitCount() const noexcept { return m_hits; }
    uint32_t GetMissCount() const noexcept { return m_misses; }
    uint32_t GetOverflowCount() const noexcept { return m_overflows; }
    void ResetStats() noexcept { m_hits = 0; m_misses = 0; m_overflows = 0; }

private:
    ForgeCachedRegion* FindOrAllocate(ForgeID id, uint64_t frameIndex) noexcept;
    void FreeRegionBuffers(ForgeCachedRegion& r) noexcept;

    ForgeCachedRegion m_regions[FORGE_MAX_CACHED_REGIONS]{};
    ForgeCachedRegion* m_activeRegion = nullptr;
    ForgeDrawListCursor m_activeCursor{};
    ForgeVec2 m_activeOrigin{0.0f, 0.0f};
    uint64_t m_activeKey = 0;
    uint32_t m_hits = 0;
    uint32_t m_misses = 0;
    uint32_t m_overflows = 0;
};

bool BeginCachedRegion(ForgeID id, uint64_t contentHash, ForgeContext* ctx = nullptr) noexcept;
void EndCachedRegion(ForgeContext* ctx = nullptr) noexcept;
void InvalidateCachedRegion(ForgeID id, ForgeContext* ctx = nullptr) noexcept;
void InvalidateAllCachedRegions(ForgeContext* ctx = nullptr) noexcept;

} // namespace forge
