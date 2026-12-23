#pragma once

#include "ForgeTypes.h"
#include <cstdint>
#include <cstddef>

namespace forge {

class ForgeContext;

inline constexpr size_t FORGE_SIGNAL_TABLE_SIZE = 1024;
inline constexpr size_t FORGE_SIGNAL_REGION_CACHE_SIZE = 128;

struct ForgeSignalEntry {
    ForgeID id = FORGE_INVALID_ID;
    uint64_t version = 0;
    uint64_t valueHash = 0;
    uint64_t lastTouchedFrame = 0;
    bool occupied = false;
};

struct ForgeRegionEpochEntry {
    ForgeID regionId = FORGE_INVALID_ID;
    uint64_t combinedEpoch = 0;
    uint64_t lastFrame = 0;
    bool occupied = false;
};

class ForgeSignalTable {
public:
    ForgeSignalTable() noexcept = default;

    void BeginFrame(uint64_t frameIndex) noexcept;
    void Reset() noexcept;

    // Unconditionally bumps a signal's version and marks the frame dirty.
    uint64_t MarkDirty(ForgeID id) noexcept;

    // Hashes raw value bytes; bumps version and returns true ONLY if the value changed (or is new).
    bool UpdateValue(ForgeID id, const void* bytes, size_t len) noexcept;

    template <typename T>
    bool UpdateScalar(ForgeID id, const T& value) noexcept {
        return UpdateValue(id, &value, sizeof(T));
    }

    uint64_t GetVersion(ForgeID id) const noexcept;
    uint64_t GlobalEpoch() const noexcept { return m_globalEpoch; }

    // Combines versions of `deps[0..depCount)` and compares against the cached epoch for `regionId`.
    // Returns true if the region is dirty (caller should rebuild), false if clean (caller can skip).
    bool BeginRegionEpoch(ForgeID regionId, const ForgeID* deps, size_t depCount) noexcept;
    void InvalidateRegion(ForgeID regionId) noexcept;

    bool AnyDirtySinceLastPresent() const noexcept { return m_dirtySincePresent; }
    void MarkPresented() noexcept { m_dirtySincePresent = false; }

    size_t SignalCount() const noexcept { return m_signalCount; }
    uint32_t RegionHitCount() const noexcept { return m_regionHits; }
    uint32_t RegionMissCount() const noexcept { return m_regionMisses; }
    void ResetStats() noexcept { m_regionHits = 0; m_regionMisses = 0; }

private:
    ForgeSignalEntry* FindOrCreate(ForgeID id, bool* outCreated) noexcept;
    const ForgeSignalEntry* Find(ForgeID id) const noexcept;
    ForgeRegionEpochEntry* FindOrCreateRegion(ForgeID regionId) noexcept;

    ForgeSignalEntry m_entries[FORGE_SIGNAL_TABLE_SIZE]{};
    ForgeRegionEpochEntry m_regions[FORGE_SIGNAL_REGION_CACHE_SIZE]{};
    uint64_t m_frameIndex = 0;
    uint64_t m_globalEpoch = 1;
    size_t m_signalCount = 0;
    uint32_t m_regionHits = 0;
    uint32_t m_regionMisses = 0;
    bool m_dirtySincePresent = true;
};

uint64_t MarkSignalDirty(ForgeID id, ForgeContext* ctx = nullptr) noexcept;
bool UpdateSignalValue(ForgeID id, const void* bytes, size_t len, ForgeContext* ctx = nullptr) noexcept;
uint64_t GetSignalVersion(ForgeID id, ForgeContext* ctx = nullptr) noexcept;
bool BeginSignalRegion(ForgeID regionId, const ForgeID* deps, size_t depCount, ForgeContext* ctx = nullptr) noexcept;

} // namespace forge
