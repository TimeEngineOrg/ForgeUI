#include "ForgeUI/Core/ForgeSignal.h"
#include "ForgeUI/Core/ForgeContext.h"
#include <cstring>

namespace forge {

namespace {

static inline uint64_t HashBytesFNV1a(const void* data, size_t len) noexcept {
    const uint8_t* p = static_cast<const uint8_t*>(data);
    uint64_t h = 14695981039346656037ULL;
    for (size_t i = 0; i < len; ++i) {
        h ^= static_cast<uint64_t>(p[i]);
        h *= 1099511628211ULL;
    }
    return h;
}

static inline uint64_t MixEpoch64(uint64_t h, uint64_t x) noexcept {
    x += 0x9E3779B97F4A7C15ULL;
    x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9ULL;
    x = (x ^ (x >> 27)) * 0x94D049BB133111EBULL;
    x = x ^ (x >> 31);
    return h ^ (x + 0x9E3779B97F4A7C15ULL + (h << 6) + (h >> 2));
}

} // namespace

void ForgeSignalTable::BeginFrame(uint64_t frameIndex) noexcept {
    m_frameIndex = frameIndex;
}

void ForgeSignalTable::Reset() noexcept {
    for (size_t i = 0; i < FORGE_SIGNAL_TABLE_SIZE; ++i) {
        m_entries[i] = {};
    }
    for (size_t i = 0; i < FORGE_SIGNAL_REGION_CACHE_SIZE; ++i) {
        m_regions[i] = {};
    }
    m_frameIndex = 0;
    m_globalEpoch = 1;
    m_signalCount = 0;
    m_regionHits = 0;
    m_regionMisses = 0;
    m_dirtySincePresent = true;
}

ForgeSignalEntry* ForgeSignalTable::FindOrCreate(ForgeID id, bool* outCreated) noexcept {
    if (outCreated) *outCreated = false;
    if (id == FORGE_INVALID_ID) return nullptr;

    const size_t mask = FORGE_SIGNAL_TABLE_SIZE - 1;
    size_t idx = static_cast<size_t>(id) & mask;
    ForgeSignalEntry* oldest = nullptr;

    for (size_t probe = 0; probe < FORGE_SIGNAL_TABLE_SIZE; ++probe) {
        ForgeSignalEntry& e = m_entries[(idx + probe) & mask];
        if (!e.occupied) {
            e.id = id;
            e.version = 1;
            e.valueHash = 0;
            e.lastTouchedFrame = m_frameIndex;
            e.occupied = true;
            m_signalCount++;
            if (outCreated) *outCreated = true;
            return &e;
        }
        if (e.id == id) {
            e.lastTouchedFrame = m_frameIndex;
            return &e;
        }
        if (!oldest || e.lastTouchedFrame < oldest->lastTouchedFrame) {
            oldest = &e;
        }
    }

    // Table full: evict least-recently-touched slot (zero heap allocations).
    if (oldest) {
        oldest->id = id;
        oldest->version = 1;
        oldest->valueHash = 0;
        oldest->lastTouchedFrame = m_frameIndex;
        oldest->occupied = true;
        if (outCreated) *outCreated = true;
        return oldest;
    }
    return nullptr;
}

const ForgeSignalEntry* ForgeSignalTable::Find(ForgeID id) const noexcept {
    if (id == FORGE_INVALID_ID) return nullptr;
    const size_t mask = FORGE_SIGNAL_TABLE_SIZE - 1;
    size_t idx = static_cast<size_t>(id) & mask;
    for (size_t probe = 0; probe < FORGE_SIGNAL_TABLE_SIZE; ++probe) {
        const ForgeSignalEntry& e = m_entries[(idx + probe) & mask];
        if (!e.occupied) return nullptr;
        if (e.id == id) return &e;
    }
    return nullptr;
}

ForgeRegionEpochEntry* ForgeSignalTable::FindOrCreateRegion(ForgeID regionId) noexcept {
    if (regionId == FORGE_INVALID_ID) return nullptr;
    const size_t mask = FORGE_SIGNAL_REGION_CACHE_SIZE - 1;
    size_t idx = static_cast<size_t>(regionId) & mask;
    ForgeRegionEpochEntry* oldest = nullptr;

    for (size_t probe = 0; probe < FORGE_SIGNAL_REGION_CACHE_SIZE; ++probe) {
        ForgeRegionEpochEntry& r = m_regions[(idx + probe) & mask];
        if (!r.occupied) {
            r.regionId = regionId;
            r.combinedEpoch = 0;
            r.lastFrame = m_frameIndex;
            r.occupied = true;
            return &r;
        }
        if (r.regionId == regionId) {
            r.lastFrame = m_frameIndex;
            return &r;
        }
        if (!oldest || r.lastFrame < oldest->lastFrame) {
            oldest = &r;
        }
    }

    if (oldest) {
        oldest->regionId = regionId;
        oldest->combinedEpoch = 0;
        oldest->lastFrame = m_frameIndex;
        oldest->occupied = true;
        return oldest;
    }
    return nullptr;
}

uint64_t ForgeSignalTable::MarkDirty(ForgeID id) noexcept {
    bool created = false;
    ForgeSignalEntry* e = FindOrCreate(id, &created);
    if (!e) return 0;
    if (!created) {
        e->version++;
    }
    m_globalEpoch++;
    m_dirtySincePresent = true;
    return e->version;
}

bool ForgeSignalTable::UpdateValue(ForgeID id, const void* bytes, size_t len) noexcept {
    if (id == FORGE_INVALID_ID || (!bytes && len > 0)) return false;
    const uint64_t h = HashBytesFNV1a(bytes, len);
    bool created = false;
    ForgeSignalEntry* e = FindOrCreate(id, &created);
    if (!e) return false;

    if (created || e->valueHash != h) {
        e->valueHash = h;
        if (!created) {
            e->version++;
        }
        m_globalEpoch++;
        m_dirtySincePresent = true;
        return true;
    }
    return false;
}

uint64_t ForgeSignalTable::GetVersion(ForgeID id) const noexcept {
    const ForgeSignalEntry* e = Find(id);
    return e ? e->version : 0;
}

bool ForgeSignalTable::BeginRegionEpoch(ForgeID regionId, const ForgeID* deps, size_t depCount) noexcept {
    if (regionId == FORGE_INVALID_ID) {
        m_regionMisses++;
        return true;
    }

    uint64_t combined = 0x517CC1B727220A95ULL;
    for (size_t i = 0; i < depCount; ++i) {
        const ForgeID depId = deps ? deps[i] : FORGE_INVALID_ID;
        combined = MixEpoch64(combined, depId);
        combined = MixEpoch64(combined, GetVersion(depId));
    }
    if (combined == 0) combined = 1; // 0 reserved for uninitialized

    ForgeRegionEpochEntry* r = FindOrCreateRegion(regionId);
    if (!r) {
        m_regionMisses++;
        return true;
    }

    if (r->combinedEpoch == combined) {
        m_regionHits++;
        return false; // Clean — caller can skip rebuilding
    }

    r->combinedEpoch = combined;
    m_regionMisses++;
    return true; // Dirty — caller should rebuild
}

void ForgeSignalTable::InvalidateRegion(ForgeID regionId) noexcept {
    if (regionId == FORGE_INVALID_ID) return;
    const size_t mask = FORGE_SIGNAL_REGION_CACHE_SIZE - 1;
    size_t idx = static_cast<size_t>(regionId) & mask;
    for (size_t probe = 0; probe < FORGE_SIGNAL_REGION_CACHE_SIZE; ++probe) {
        ForgeRegionEpochEntry& r = m_regions[(idx + probe) & mask];
        if (!r.occupied) return;
        if (r.regionId == regionId) {
            r.combinedEpoch = 0;
            m_dirtySincePresent = true;
            return;
        }
    }
}

uint64_t MarkSignalDirty(ForgeID id, ForgeContext* ctx) noexcept {
    ForgeContext* c = ctx ? ctx : GetCurrentContext();
    return c ? c->GetSignals().MarkDirty(id) : 0;
}

bool UpdateSignalValue(ForgeID id, const void* bytes, size_t len, ForgeContext* ctx) noexcept {
    ForgeContext* c = ctx ? ctx : GetCurrentContext();
    return c ? c->GetSignals().UpdateValue(id, bytes, len) : false;
}

uint64_t GetSignalVersion(ForgeID id, ForgeContext* ctx) noexcept {
    ForgeContext* c = ctx ? ctx : GetCurrentContext();
    return c ? c->GetSignals().GetVersion(id) : 0;
}

bool BeginSignalRegion(ForgeID regionId, const ForgeID* deps, size_t depCount, ForgeContext* ctx) noexcept {
    ForgeContext* c = ctx ? ctx : GetCurrentContext();
    return c ? c->GetSignals().BeginRegionEpoch(regionId, deps, depCount) : true;
}

} // namespace forge
