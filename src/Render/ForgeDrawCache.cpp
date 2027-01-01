#include "ForgeUI/Render/ForgeDrawCache.h"
#include "ForgeUI/Core/ForgeContext.h"
#include <cstdlib>
#include <cstring>
#if defined(_WIN32) || defined(_MSC_VER)
#include <malloc.h>
#endif

namespace forge {

namespace {
static inline uint64_t MixHash64(uint64_t h, uint64_t x) noexcept {
    x += 0x9E3779B97F4A7C15ULL;
    x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9ULL;
    x = (x ^ (x >> 27)) * 0x94D049BB133111EBULL;
    x = x ^ (x >> 31);
    return h ^ (x + 0x9E3779B97F4A7C15ULL + (h << 6) + (h >> 2));
}

static uint64_t ComputeContextKey(uint64_t contentHash, const ForgeContext* ctx) noexcept {
    if (!ctx) return contentHash;
    uint64_t k = contentHash;
    uint32_t rw = 0, rh = 0;
    float fW = ctx->RootWidth(), fH = ctx->RootHeight();
    std::memcpy(&rw, &fW, sizeof(uint32_t));
    std::memcpy(&rh, &fH, sizeof(uint32_t));
    k = MixHash64(k, (static_cast<uint64_t>(rw) << 32) | rh);
    k = MixHash64(k, ctx->GetCurrentFont());
    const ForgeVec4 clip = ctx->GetDrawList().CurrentClipRect();
    uint32_t c0 = 0, c1 = 0, c2 = 0, c3 = 0;
    std::memcpy(&c0, &clip.x, sizeof(uint32_t));
    std::memcpy(&c1, &clip.y, sizeof(uint32_t));
    std::memcpy(&c2, &clip.z, sizeof(uint32_t));
    std::memcpy(&c3, &clip.w, sizeof(uint32_t));
    k = MixHash64(k, (static_cast<uint64_t>(c0) << 32) | c1);
    k = MixHash64(k, (static_cast<uint64_t>(c2) << 32) | c3);
    k = MixHash64(k, ctx->GetInput().navActive ? 1ULL : 0ULL);
    k = MixHash64(k, ctx->GetInput().focusedId);
    return k;
}

static inline void* CacheAlignedAlloc(size_t bytes) noexcept {
    if (bytes == 0) return nullptr;
#if defined(_WIN32) || defined(_MSC_VER)
    return _aligned_malloc(bytes, FORGE_CACHE_LINE);
#else
    void* ptr = nullptr;
    if (posix_memalign(&ptr, FORGE_CACHE_LINE, bytes) == 0) return ptr;
    return nullptr;
#endif
}

static inline void CacheAlignedFree(void* ptr) noexcept {
    if (!ptr) return;
#if defined(_WIN32) || defined(_MSC_VER)
    _aligned_free(ptr);
#else
    free(ptr);
#endif
}

template <typename T>
static bool EnsureRegionBuffer(T*& ptr, uint32_t& capacity, uint32_t needed) noexcept {
    if (needed <= capacity) return true;
    uint32_t next = capacity ? capacity : 64u;
    while (next < needed) next *= 2u;
    T* mem = static_cast<T*>(CacheAlignedAlloc(static_cast<size_t>(next) * sizeof(T)));
    if (!mem) return false;
    if (ptr && capacity > 0) {
        std::memcpy(mem, ptr, static_cast<size_t>(capacity) * sizeof(T));
        CacheAlignedFree(ptr);
    }
    ptr = mem;
    capacity = next;
    return true;
}
} // namespace

ForgeDrawCache::~ForgeDrawCache() noexcept {
    for (size_t i = 0; i < FORGE_MAX_CACHED_REGIONS; ++i) {
        FreeRegionBuffers(m_regions[i]);
    }
}

ForgeDrawCache::ForgeDrawCache(ForgeDrawCache&& other) noexcept
    : m_activeRegion(nullptr)
    , m_activeCursor(other.m_activeCursor)
    , m_activeKey(other.m_activeKey)
    , m_hits(other.m_hits)
    , m_misses(other.m_misses)
    , m_overflows(other.m_overflows) {
    for (size_t i = 0; i < FORGE_MAX_CACHED_REGIONS; ++i) {
        m_regions[i] = other.m_regions[i];
        other.m_regions[i] = ForgeCachedRegion{};
    }
    if (other.m_activeRegion) {
        ptrdiff_t idx = other.m_activeRegion - other.m_regions;
        if (idx >= 0 && static_cast<size_t>(idx) < FORGE_MAX_CACHED_REGIONS) {
            m_activeRegion = &m_regions[idx];
        }
        other.m_activeRegion = nullptr;
    }
}

ForgeDrawCache& ForgeDrawCache::operator=(ForgeDrawCache&& other) noexcept {
    if (this != &other) {
        for (size_t i = 0; i < FORGE_MAX_CACHED_REGIONS; ++i) {
            FreeRegionBuffers(m_regions[i]);
            m_regions[i] = other.m_regions[i];
            other.m_regions[i] = ForgeCachedRegion{};
        }
        m_activeCursor = other.m_activeCursor;
        m_activeKey = other.m_activeKey;
        m_hits = other.m_hits;
        m_misses = other.m_misses;
        m_overflows = other.m_overflows;
        m_activeRegion = nullptr;
        if (other.m_activeRegion) {
            ptrdiff_t idx = other.m_activeRegion - other.m_regions;
            if (idx >= 0 && static_cast<size_t>(idx) < FORGE_MAX_CACHED_REGIONS) {
                m_activeRegion = &m_regions[idx];
            }
            other.m_activeRegion = nullptr;
        }
    }
    return *this;
}

void ForgeDrawCache::FreeRegionBuffers(ForgeCachedRegion& r) noexcept {
    CacheAlignedFree(r.vertices);
    CacheAlignedFree(r.indices);
    CacheAlignedFree(r.clips);
    CacheAlignedFree(r.cmds);
    r.vertices = nullptr;
    r.indices = nullptr;
    r.clips = nullptr;
    r.cmds = nullptr;
    r.vertCapacity = 0;
    r.idxCapacity = 0;
    r.clipCapacity = 0;
    r.cmdCapacity = 0;
    r.vertCount = 0;
    r.idxCount = 0;
    r.clipCount = 0;
    r.cmdCount = 0;
    r.valid = false;
    r.id = FORGE_INVALID_ID;
}

ForgeCachedRegion* ForgeDrawCache::FindOrAllocate(ForgeID id, uint64_t frameIndex) noexcept {
    ForgeCachedRegion* empty = nullptr;
    ForgeCachedRegion* lru = &m_regions[0];

    for (size_t i = 0; i < FORGE_MAX_CACHED_REGIONS; ++i) {
        ForgeCachedRegion& r = m_regions[i];
        if (r.id == id) {
            r.lastFrameUsed = frameIndex;
            return &r;
        }
        if (!empty && r.id == FORGE_INVALID_ID) {
            empty = &r;
        }
        if (r.lastFrameUsed < lru->lastFrameUsed) {
            lru = &r;
        }
    }

    ForgeCachedRegion* target = empty ? empty : lru;
    target->id = id;
    target->valid = false;
    target->contentKey = 0;
    target->lastFrameUsed = frameIndex;
    return target;
}

bool ForgeDrawCache::BeginRegion(ForgeID id, uint64_t contentKey, ForgeDrawList& drawList, uint64_t frameIndex,
                                 const ForgeVec2& currentOrigin) noexcept {
    if (id == FORGE_INVALID_ID || m_activeRegion != nullptr) {
        return true;
    }

    ForgeCachedRegion* r = FindOrAllocate(id, frameIndex);
    if (!r) return true;

    if (r->valid && r->contentKey == contentKey) {
        const float dx = currentOrigin.x - r->origin.x;
        const float dy = currentOrigin.y - r->origin.y;
        bool ok = true;
        for (uint32_t ci = 0; ci < r->cmdCount; ++ci) {
            const ForgeCachedCmdSlice& cs = r->cmds[ci];
            ok &= drawList.AppendCachedSlice(
                r->vertices + cs.vertOffset, cs.vertCount,
                r->indices + cs.idxOffset, cs.idxCount,
                (cs.clipCount > 0 && r->clips) ? (r->clips + cs.clipOffset) : nullptr,
                cs.clipCount,
                cs.textureHandle,
                cs.shapeType,
                dx, dy);
            if (!ok) break;
        }
        if (ok) {
            m_hits++;
            return false;
        }
    }

    m_misses++;
    m_activeRegion = r;
    m_activeKey = contentKey;
    m_activeOrigin = currentOrigin;
    m_activeCursor = drawList.CaptureCursor();
    return true;
}

void ForgeDrawCache::EndRegion(ForgeDrawList& drawList) noexcept {
    if (!m_activeRegion) return;
    ForgeCachedRegion* r = m_activeRegion;
    m_activeRegion = nullptr;

    const ForgeDrawListCursor end = drawList.CaptureCursor();

    // Never cache regions containing custom draw callbacks.
    if (end.callbackCount != m_activeCursor.callbackCount) {
        r->valid = false;
        return;
    }

    if (end.vertexCount < m_activeCursor.vertexCount || end.indexCount < m_activeCursor.indexCount) {
        r->valid = false;
        return;
    }

    const uint32_t totalVerts = end.vertexCount - m_activeCursor.vertexCount;
    const uint32_t totalIdxs = end.indexCount - m_activeCursor.indexCount;
    if (totalVerts == 0 || totalIdxs == 0) {
        r->vertCount = 0;
        r->idxCount = 0;
        r->clipCount = 0;
        r->cmdCount = 0;
        r->origin = m_activeOrigin;
        r->contentKey = m_activeKey;
        r->valid = true;
        return;
    }

    const uint32_t startCmdIdx = (m_activeCursor.commandCount > 0) ? (m_activeCursor.commandCount - 1) : 0;
    const uint32_t endCmdIdx = end.commandCount;
    if (endCmdIdx <= startCmdIdx) {
        r->valid = false;
        return;
    }

    const uint32_t rawCmdCount = endCmdIdx - startCmdIdx;
    const uint32_t neededCmdCapacity = (rawCmdCount > FORGE_MAX_CACHED_CMDS_PER_REGION) ? rawCmdCount : FORGE_MAX_CACHED_CMDS_PER_REGION;
    if (!EnsureRegionBuffer(r->cmds, r->cmdCapacity, neededCmdCapacity)) {
        r->valid = false;
        m_overflows++;
        return;
    }

    if (!EnsureRegionBuffer(r->vertices, r->vertCapacity, totalVerts) ||
        !EnsureRegionBuffer(r->indices, r->idxCapacity, totalIdxs)) {
        r->valid = false;
        return;
    }

    const ForgeDrawVertex* srcVerts = drawList.GetVertices();
    const uint16_t* srcIdxs = drawList.GetIndices();
    const ForgeDrawCmd* cmds = drawList.GetCommands();
    const ForgeVec4* srcClips = drawList.GetClipRects();
    const uint32_t totalClipsAvailable = drawList.GetClipRectCount();

    uint32_t writeV = 0;
    uint32_t writeI = 0;
    uint32_t writeClip = 0;
    uint32_t outCmdCount = 0;

    for (uint32_t ci = startCmdIdx; ci < endCmdIdx; ++ci) {
        const ForgeDrawCmd& cmd = cmds[ci];
        if (cmd.elemCount == 0 || cmd.reserved != 0) continue;

        const uint32_t cmdIdxStart = cmd.elemOffset;
        const uint32_t cmdIdxEnd = cmd.elemOffset + cmd.elemCount;
        const uint32_t sliceIdxStart = (cmdIdxStart > m_activeCursor.indexCount) ? cmdIdxStart : m_activeCursor.indexCount;
        const uint32_t sliceIdxEnd = (cmdIdxEnd < end.indexCount) ? cmdIdxEnd : end.indexCount;
        if (sliceIdxEnd <= sliceIdxStart) continue;

        const uint32_t countI = sliceIdxEnd - sliceIdxStart;
        uint16_t minLocalV = 0xFFFFu;
        uint16_t maxLocalV = 0u;
        for (uint32_t ii = 0; ii < countI; ++ii) {
            uint16_t lv = srcIdxs[sliceIdxStart + ii];
            if (lv < minLocalV) minLocalV = lv;
            if (lv > maxLocalV) maxLocalV = lv;
        }
        const uint32_t spanV = static_cast<uint32_t>(maxLocalV - minLocalV + 1);
        const uint32_t absStartV = cmd.baseVertex + minLocalV;
        if (absStartV + spanV > end.vertexCount) {
            r->valid = false;
            return;
        }

        // Compact only vertices actually referenced by this command's indices.
        // Multi-bucket batching interleaves vertices across pipelines, so [minLocalV..maxLocalV]
        // spans other buckets' vertices; compacting avoids duplicating vertices on cache replay.
        uint16_t stackRemap[4096];
        uint16_t* remap = stackRemap;
        if (spanV > 4096u) {
            remap = static_cast<uint16_t*>(CacheAlignedAlloc(static_cast<size_t>(spanV) * sizeof(uint16_t)));
            if (!remap) {
                r->valid = false;
                return;
            }
        }
        std::memset(remap, 0xFF, static_cast<size_t>(spanV) * sizeof(uint16_t));

        if (!EnsureRegionBuffer(r->vertices, r->vertCapacity, writeV + spanV) ||
            !EnsureRegionBuffer(r->indices, r->idxCapacity, writeI + countI)) {
            if (remap != stackRemap) CacheAlignedFree(remap);
            r->valid = false;
            return;
        }

        uint32_t countV = 0;
        for (uint32_t ii = 0; ii < countI; ++ii) {
            const uint16_t rel = static_cast<uint16_t>(srcIdxs[sliceIdxStart + ii] - minLocalV);
            uint16_t mapped = remap[rel];
            if (mapped == 0xFFFFu) {
                mapped = static_cast<uint16_t>(countV++);
                remap[rel] = mapped;
                r->vertices[writeV + mapped] = srcVerts[absStartV + rel];
            }
            r->indices[writeI + ii] = mapped;
        }
        if (remap != stackRemap) CacheAlignedFree(remap);

        uint32_t sliceClips = 0;
        if (srcClips && cmd.clipCount > 0 && cmd.clipBase < totalClipsAvailable) {
            sliceClips = cmd.clipCount;
            if (cmd.clipBase + sliceClips > totalClipsAvailable) {
                sliceClips = totalClipsAvailable - cmd.clipBase;
            }
            if (!EnsureRegionBuffer(r->clips, r->clipCapacity, writeClip + sliceClips)) {
                r->valid = false;
                return;
            }
            std::memcpy(r->clips + writeClip, srcClips + cmd.clipBase, static_cast<size_t>(sliceClips) * sizeof(ForgeVec4));
        }

        ForgeCachedCmdSlice& cs = r->cmds[outCmdCount++];
        cs.shapeType = static_cast<ForgeShapeType>(cmd.shapeType);
        cs.textureHandle = cmd.textureHandle;
        cs.vertOffset = writeV;
        cs.vertCount = countV;
        cs.idxOffset = writeI;
        cs.idxCount = countI;
        cs.clipOffset = writeClip;
        cs.clipCount = sliceClips;

        writeV += countV;
        writeI += countI;
        writeClip += sliceClips;
    }

    r->vertCount = writeV;
    r->idxCount = writeI;
    r->clipCount = writeClip;
    r->cmdCount = outCmdCount;
    r->origin = m_activeOrigin;
    r->contentKey = m_activeKey;
    r->valid = true;
}

void ForgeDrawCache::Invalidate(ForgeID id) noexcept {
    for (size_t i = 0; i < FORGE_MAX_CACHED_REGIONS; ++i) {
        if (m_regions[i].id == id) {
            m_regions[i].valid = false;
            return;
        }
    }
}

void ForgeDrawCache::InvalidateAll() noexcept {
    for (size_t i = 0; i < FORGE_MAX_CACHED_REGIONS; ++i) {
        m_regions[i].valid = false;
    }
}

bool BeginCachedRegion(ForgeID id, uint64_t contentHash, ForgeContext* ctx) noexcept {
    ForgeContext* c = ctx ? ctx : GetCurrentContext();
    if (!c) return true;
    const uint64_t key = ComputeContextKey(contentHash, c);
    return c->GetDrawCache().BeginRegion(id, key, c->GetDrawList(), c->FrameIndex());
}

void EndCachedRegion(ForgeContext* ctx) noexcept {
    ForgeContext* c = ctx ? ctx : GetCurrentContext();
    if (!c) return;
    c->GetDrawCache().EndRegion(c->GetDrawList());
}

void InvalidateCachedRegion(ForgeID id, ForgeContext* ctx) noexcept {
    ForgeContext* c = ctx ? ctx : GetCurrentContext();
    if (!c) return;
    c->GetDrawCache().Invalidate(id);
}

void InvalidateAllCachedRegions(ForgeContext* ctx) noexcept {
    ForgeContext* c = ctx ? ctx : GetCurrentContext();
    if (!c) return;
    c->GetDrawCache().InvalidateAll();
}

} // namespace forge
