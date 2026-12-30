#include "ForgeUI/Render/ForgeDrawList.h"
#include <cstring>
#include <cmath>
#include <cstdlib>
#if defined(_WIN32) || defined(_MSC_VER)
#include <malloc.h>
#endif

namespace forge {

static const ForgeVec4 kUnclippedRect(-100000.0f, -100000.0f, 100000.0f, 100000.0f);

static inline void* DLAlignedAlloc(size_t bytes) noexcept {
    if (bytes == 0) return nullptr;
#if defined(_WIN32) || defined(_MSC_VER)
    return _aligned_malloc(bytes, FORGE_CACHE_LINE);
#else
    void* ptr = nullptr;
    if (posix_memalign(&ptr, FORGE_CACHE_LINE, bytes) == 0) return ptr;
    return nullptr;
#endif
}

static inline void DLAlignedFree(void* ptr) noexcept {
    if (!ptr) return;
#if defined(_WIN32) || defined(_MSC_VER)
    _aligned_free(ptr);
#else
    free(ptr);
#endif
}

static inline bool ClipEquals(const ForgeVec4& a, const ForgeVec4& b) noexcept {
    return a.x == b.x && a.y == b.y && a.z == b.z && a.w == b.w;
}

ForgeDrawList::ForgeDrawList()
    : m_Arena(nullptr)
    , m_OwnsMemory(false)
    , m_Vertices(nullptr)
    , m_Indices(nullptr)
    , m_Commands(nullptr)
    , m_ClipRects(nullptr)
    , m_VertexCount(0)
    , m_IndexCount(0)
    , m_CommandCount(0)
    , m_ClipCount(0)
    , m_MaxVertices(0)
    , m_MaxIndices(0)
    , m_MaxCommands(0)
    , m_MaxClips(0)
    , m_ClipStackDepth(0) {
    m_ClipStack[0] = kUnclippedRect;
}

ForgeDrawList::~ForgeDrawList() {
    FreeOwned();
}

ForgeDrawList::ForgeDrawList(ForgeDrawList&& other) noexcept
    : m_Arena(other.m_Arena)
    , m_OwnsMemory(other.m_OwnsMemory)
    , m_Vertices(other.m_Vertices)
    , m_Indices(other.m_Indices)
    , m_Commands(other.m_Commands)
    , m_ClipRects(other.m_ClipRects)
    , m_VertexCount(other.m_VertexCount)
    , m_IndexCount(other.m_IndexCount)
    , m_CommandCount(other.m_CommandCount)
    , m_ClipCount(other.m_ClipCount)
    , m_MaxVertices(other.m_MaxVertices)
    , m_MaxIndices(other.m_MaxIndices)
    , m_MaxCommands(other.m_MaxCommands)
    , m_MaxClips(other.m_MaxClips)
    , m_ClipStackDepth(other.m_ClipStackDepth)
    , m_CallbackCount(other.m_CallbackCount)
    , m_EpochBaseVertex(other.m_EpochBaseVertex)
    , m_BucketsDirty(other.m_BucketsDirty)
    , m_GrowthCb(other.m_GrowthCb)
    , m_GrowthUser(other.m_GrowthUser) {
    std::memcpy(m_ClipStack, other.m_ClipStack, sizeof(m_ClipStack));
    std::memcpy(m_Callbacks, other.m_Callbacks, sizeof(m_Callbacks));
    for (uint32_t i = 0; i < FORGE_BUCKET_COUNT; ++i) {
        m_Buckets[i] = other.m_Buckets[i];
        other.m_Buckets[i] = {};
    }
    other.m_EpochBaseVertex = 0;
    other.m_BucketsDirty = false;
    other.m_Arena = nullptr;
    other.m_OwnsMemory = false;
    other.m_Vertices = nullptr;
    other.m_Indices = nullptr;
    other.m_Commands = nullptr;
    other.m_ClipRects = nullptr;
    other.m_VertexCount = 0;
    other.m_IndexCount = 0;
    other.m_CommandCount = 0;
    other.m_ClipCount = 0;
    other.m_MaxVertices = 0;
    other.m_MaxIndices = 0;
    other.m_MaxCommands = 0;
    other.m_MaxClips = 0;
    other.m_ClipStackDepth = 0;
}

ForgeDrawList& ForgeDrawList::operator=(ForgeDrawList&& other) noexcept {
    if (this != &other) {
        FreeOwned();
        m_Arena = other.m_Arena;
        m_OwnsMemory = other.m_OwnsMemory;
        m_Vertices = other.m_Vertices;
        m_Indices = other.m_Indices;
        m_Commands = other.m_Commands;
        m_ClipRects = other.m_ClipRects;
        m_VertexCount = other.m_VertexCount;
        m_IndexCount = other.m_IndexCount;
        m_CommandCount = other.m_CommandCount;
        m_ClipCount = other.m_ClipCount;
        m_MaxVertices = other.m_MaxVertices;
        m_MaxIndices = other.m_MaxIndices;
        m_MaxCommands = other.m_MaxCommands;
        m_MaxClips = other.m_MaxClips;
        m_ClipStackDepth = other.m_ClipStackDepth;
        m_CallbackCount = other.m_CallbackCount;
        m_EpochBaseVertex = other.m_EpochBaseVertex;
        m_BucketsDirty = other.m_BucketsDirty;
        m_GrowthCb = other.m_GrowthCb;
        m_GrowthUser = other.m_GrowthUser;
        std::memcpy(m_ClipStack, other.m_ClipStack, sizeof(m_ClipStack));
        std::memcpy(m_Callbacks, other.m_Callbacks, sizeof(m_Callbacks));
        for (uint32_t i = 0; i < FORGE_BUCKET_COUNT; ++i) {
            m_Buckets[i] = other.m_Buckets[i];
            other.m_Buckets[i] = {};
        }
        other.m_EpochBaseVertex = 0;
        other.m_BucketsDirty = false;

        other.m_Arena = nullptr;
        other.m_OwnsMemory = false;
        other.m_Vertices = nullptr;
        other.m_Indices = nullptr;
        other.m_Commands = nullptr;
        other.m_ClipRects = nullptr;
        other.m_VertexCount = 0;
        other.m_IndexCount = 0;
        other.m_CommandCount = 0;
        other.m_ClipCount = 0;
        other.m_MaxVertices = 0;
        other.m_MaxIndices = 0;
        other.m_MaxCommands = 0;
        other.m_MaxClips = 0;
        other.m_ClipStackDepth = 0;
    }
    return *this;
}

void ForgeDrawList::FreeOwned() {
    if (m_OwnsMemory) {
        DLAlignedFree(m_Vertices);
        DLAlignedFree(m_Indices);
        DLAlignedFree(m_Commands);
        DLAlignedFree(m_ClipRects);
        for (uint32_t i = 0; i < FORGE_BUCKET_COUNT; ++i) {
            DLAlignedFree(m_Buckets[i].indices);
            m_Buckets[i] = {};
        }
    }
    m_Vertices = nullptr;
    m_Indices = nullptr;
    m_Commands = nullptr;
    m_ClipRects = nullptr;
    m_OwnsMemory = false;
    m_MaxVertices = 0;
    m_MaxIndices = 0;
    m_MaxCommands = 0;
    m_MaxClips = 0;
    m_EpochBaseVertex = 0;
    m_BucketsDirty = false;
}

size_t ForgeDrawList::GetAllocatedBytes() const noexcept {
    if (!m_OwnsMemory) return 0;
    size_t bucketBytes = 0;
    for (uint32_t i = 0; i < FORGE_BUCKET_COUNT; ++i) {
        bucketBytes += static_cast<size_t>(m_Buckets[i].indexCap) * sizeof(uint16_t);
    }
    return static_cast<size_t>(m_MaxVertices) * sizeof(ForgeDrawVertex)
         + static_cast<size_t>(m_MaxIndices) * sizeof(uint16_t)
         + static_cast<size_t>(m_MaxCommands) * sizeof(ForgeDrawCmd)
         + static_cast<size_t>(m_MaxClips) * sizeof(ForgeVec4)
         + bucketBytes;
}

void ForgeDrawList::InitializeOwned(uint32_t initialVertices, uint32_t initialIndices, uint32_t initialCommands, uint32_t initialClips) {
    FreeOwned();
    m_Arena = nullptr;
    m_OwnsMemory = true;
    Reserve(initialVertices, initialIndices, initialCommands, initialClips);
    Reset();
}

bool ForgeDrawList::Reserve(uint32_t maxVertices, uint32_t maxIndices, uint32_t maxCommands, uint32_t maxClips) {
    if (!m_OwnsMemory) {
        return maxVertices <= m_MaxVertices && maxIndices <= m_MaxIndices && maxCommands <= m_MaxCommands && maxClips <= m_MaxClips;
    }

    bool grew = false;
    if (maxVertices > m_MaxVertices) {
        auto* buf = static_cast<ForgeDrawVertex*>(DLAlignedAlloc(static_cast<size_t>(maxVertices) * sizeof(ForgeDrawVertex)));
        if (!buf) return false;
        if (m_Vertices && m_VertexCount > 0) {
            std::memcpy(buf, m_Vertices, static_cast<size_t>(m_VertexCount) * sizeof(ForgeDrawVertex));
        }
        DLAlignedFree(m_Vertices);
        m_Vertices = buf;
        m_MaxVertices = maxVertices;
        grew = true;
    }

    if (maxIndices > m_MaxIndices) {
        auto* buf = static_cast<uint16_t*>(DLAlignedAlloc(static_cast<size_t>(maxIndices) * sizeof(uint16_t)));
        if (!buf) return false;
        if (m_Indices && m_IndexCount > 0) {
            std::memcpy(buf, m_Indices, static_cast<size_t>(m_IndexCount) * sizeof(uint16_t));
        }
        DLAlignedFree(m_Indices);
        m_Indices = buf;
        m_MaxIndices = maxIndices;
        grew = true;
    }

    if (maxCommands > m_MaxCommands) {
        auto* buf = static_cast<ForgeDrawCmd*>(DLAlignedAlloc(static_cast<size_t>(maxCommands) * sizeof(ForgeDrawCmd)));
        if (!buf) return false;
        if (m_Commands && m_CommandCount > 0) {
            std::memcpy(buf, m_Commands, static_cast<size_t>(m_CommandCount) * sizeof(ForgeDrawCmd));
        }
        DLAlignedFree(m_Commands);
        m_Commands = buf;
        m_MaxCommands = maxCommands;
        grew = true;
    }

    if (maxClips > m_MaxClips) {
        auto* buf = static_cast<ForgeVec4*>(DLAlignedAlloc(static_cast<size_t>(maxClips) * sizeof(ForgeVec4)));
        if (!buf) return false;
        if (m_ClipRects && m_ClipCount > 0) {
            std::memcpy(buf, m_ClipRects, static_cast<size_t>(m_ClipCount) * sizeof(ForgeVec4));
        }
        DLAlignedFree(m_ClipRects);
        m_ClipRects = buf;
        m_MaxClips = maxClips;
        grew = true;
    }

    if (grew && m_GrowthCb) m_GrowthCb(m_GrowthUser);
    return true;
}

bool ForgeDrawList::EnsureSpace(uint32_t addVerts, uint32_t addIndices, uint32_t addCmds, uint32_t addClips) const {
    uint32_t needV = m_VertexCount + addVerts;
    uint32_t needI = m_IndexCount + addIndices;
    uint32_t needC = m_CommandCount + addCmds;
    uint32_t needCl = m_ClipCount + addClips;

    if (needV <= m_MaxVertices && needI <= m_MaxIndices && needC <= m_MaxCommands && needCl <= m_MaxClips) {
        return true;
    }
    if (!m_OwnsMemory) return false;

    uint32_t nextV = m_MaxVertices;
    uint32_t nextI = m_MaxIndices;
    uint32_t nextC = m_MaxCommands;
    uint32_t nextCl = m_MaxClips;

    if (needV > nextV) { nextV = nextV ? nextV : 1024; while (nextV < needV) nextV *= 2; }
    if (needI > nextI) { nextI = nextI ? nextI : 1536; while (nextI < needI) nextI *= 2; }
    if (needC > nextC) { nextC = nextC ? nextC : 32;   while (nextC < needC) nextC *= 2; }
    if (needCl > nextCl) { nextCl = nextCl ? nextCl : 64; while (nextCl < needCl) nextCl *= 2; }

    return const_cast<ForgeDrawList*>(this)->Reserve(nextV, nextI, nextC, nextCl);
}

void ForgeDrawList::Reset() {
    m_VertexCount = 0;
    m_IndexCount = 0;
    m_CommandCount = 0;
    m_ClipStackDepth = 0;
    m_CallbackCount = 0;
    m_ClipStack[0] = kUnclippedRect;
    m_ClipCount = 0;
    if (m_ClipRects && m_MaxClips > 0) {
        m_ClipRects[0] = kUnclippedRect;
        m_ClipCount = 1;
    }
    for (uint32_t i = 0; i < FORGE_BUCKET_COUNT; ++i) {
        m_Buckets[i].indexCount = 0;
        m_Buckets[i].textureHandle = 0;
        m_Buckets[i].shapeType = 0;
        m_Buckets[i].clipCount = 0;
        m_Buckets[i].aabbCount = 0;
        m_Buckets[i].aabbOverflow = false;
    }
    m_EpochBaseVertex = 0;
    m_BucketsDirty = false;
}

void ForgeDrawList::Finalize() const noexcept {
    if (m_BucketsDirty) {
        FlushBuckets();
    }
}

void ForgeDrawList::PushClipRect(const ForgeVec4& clipRect) {
    if (m_ClipStackDepth < 31) {
        m_ClipStackDepth++;
        ForgeVec4 parent = m_ClipStack[m_ClipStackDepth - 1];
        float minX = clipRect.x > parent.x ? clipRect.x : parent.x;
        float minY = clipRect.y > parent.y ? clipRect.y : parent.y;
        float maxX = clipRect.z < parent.z ? clipRect.z : parent.z;
        float maxY = clipRect.w < parent.w ? clipRect.w : parent.w;
        m_ClipStack[m_ClipStackDepth] = ForgeVec4(minX, minY, maxX, maxY);
    }
}

void ForgeDrawList::PopClipRect() {
    if (m_ClipStackDepth > 0) {
        m_ClipStackDepth--;
    }
}

ForgeVec4 ForgeDrawList::CurrentClipRect() const {
    return m_ClipStack[m_ClipStackDepth];
}

const ForgeVec4& ForgeDrawList::GetClipRect(uint32_t index) const {
    if (m_ClipRects && index < m_ClipCount) {
        return m_ClipRects[index];
    }
    return kUnclippedRect;
}

static inline ForgePipelineType PipelineForShape(ForgeShapeType shapeType, uint64_t textureHandle) noexcept {
    if (shapeType == ForgeShapeType::TexturedQuad && textureHandle != 0) {
        return ForgePipelineType::Textured_Quad;
    }
    if (shapeType == ForgeShapeType::TextGlyph) {
        return ForgePipelineType::MSDF_Text;
    }
    if (shapeType == ForgeShapeType::RadialMask) {
        return ForgePipelineType::Radial_SDF;
    }
    return ForgePipelineType::SDF_Shapes;
}

static inline bool AABBsOverlap(const ForgeVec4& a, const ForgeVec4& b) noexcept {
    return (a.x < b.z) && (a.z > b.x) && (a.y < b.w) && (a.w > b.y);
}

bool ForgeDrawList::EnsureBucketIndexSpace(PipelineBucket& bucket, uint32_t addIndices) {
    const uint32_t need = bucket.indexCount + addIndices;
    if (need <= bucket.indexCap) return true;
    uint32_t nextCap = bucket.indexCap ? bucket.indexCap : 512;
    while (nextCap < need) nextCap *= 2;
    auto* buf = static_cast<uint16_t*>(DLAlignedAlloc(static_cast<size_t>(nextCap) * sizeof(uint16_t)));
    if (!buf) return false;
    if (bucket.indices && bucket.indexCount > 0) {
        std::memcpy(buf, bucket.indices, static_cast<size_t>(bucket.indexCount) * sizeof(uint16_t));
    }
    DLAlignedFree(bucket.indices);
    bucket.indices = buf;
    bucket.indexCap = nextCap;
    if (m_GrowthCb) m_GrowthCb(m_GrowthUser);
    return true;
}

uint32_t ForgeDrawList::GetOrAddBucketClip(PipelineBucket& bucket, const ForgeVec4& clipRect, bool* outNeedsFlush) {
    *outNeedsFlush = false;
    if (bucket.clipCount == 0) {
        bucket.clips[0] = kUnclippedRect;
        bucket.clipCount = 1;
    }
    for (uint32_t i = bucket.clipCount; i > 0; --i) {
        if (ClipEquals(bucket.clips[i - 1], clipRect)) {
            return i - 1;
        }
    }
    if (bucket.clipCount >= FORGE_MAX_CLIP_RECTS_PER_BATCH) {
        *outNeedsFlush = true;
        return 0;
    }
    uint32_t relIdx = bucket.clipCount++;
    bucket.clips[relIdx] = clipRect;
    return relIdx;
}

bool ForgeDrawList::BucketOverlapsHigher(uint32_t pipeIdx, const ForgeVec4& aabb) const noexcept {
    for (uint32_t q = pipeIdx + 1; q < FORGE_BUCKET_COUNT; ++q) {
        const PipelineBucket& higher = m_Buckets[q];
        if (higher.indexCount == 0) continue;
        if (!AABBsOverlap(aabb, higher.unionAABB)) continue;
        if (higher.aabbOverflow) return true;
        for (uint32_t i = 0; i < higher.aabbCount; ++i) {
            if (AABBsOverlap(aabb, higher.aabbs[i])) return true;
        }
    }
    return false;
}

void ForgeDrawList::RecordBucketAABB(PipelineBucket& bucket, const ForgeVec4& aabb) noexcept {
    if (bucket.aabbCount == 0 && !bucket.aabbOverflow) {
        bucket.unionAABB = aabb;
        bucket.aabbs[0] = aabb;
        bucket.aabbCount = 1;
        return;
    }
    if (aabb.x < bucket.unionAABB.x) bucket.unionAABB.x = aabb.x;
    if (aabb.y < bucket.unionAABB.y) bucket.unionAABB.y = aabb.y;
    if (aabb.z > bucket.unionAABB.z) bucket.unionAABB.z = aabb.z;
    if (aabb.w > bucket.unionAABB.w) bucket.unionAABB.w = aabb.w;

    if (bucket.aabbOverflow) return;

    // Coalesce adjacent same-line AABBs (e.g. consecutive glyphs of a text string).
    ForgeVec4& prev = bucket.aabbs[bucket.aabbCount - 1];
    const bool sameLine = (aabb.y >= prev.y - 4.0f && aabb.w <= prev.w + 4.0f &&
                           prev.y >= aabb.y - 4.0f && prev.w <= aabb.w + 4.0f);
    const bool adjacentX = (aabb.x >= prev.x - 4.0f && aabb.x <= prev.z + 20.0f);
    if (sameLine && adjacentX) {
        if (aabb.x < prev.x) prev.x = aabb.x;
        if (aabb.y < prev.y) prev.y = aabb.y;
        if (aabb.z > prev.z) prev.z = aabb.z;
        if (aabb.w > prev.w) prev.w = aabb.w;
        return;
    }

    if (bucket.aabbCount < FORGE_BUCKET_MAX_AABBS) {
        bucket.aabbs[bucket.aabbCount++] = aabb;
    } else {
        bucket.aabbOverflow = true;
    }
}

void ForgeDrawList::FlushBuckets() const noexcept {
    if (!m_BucketsDirty) return;

    uint32_t totalAddIdx = 0;
    uint32_t totalAddCmds = 0;
    uint32_t totalAddClips = 0;
    for (uint32_t i = 0; i < FORGE_BUCKET_COUNT; ++i) {
        if (m_Buckets[i].indexCount > 0) {
            totalAddIdx += m_Buckets[i].indexCount;
            totalAddCmds++;
            totalAddClips += (m_Buckets[i].clipCount > 0 ? m_Buckets[i].clipCount : 1u);
        }
    }

    if (totalAddIdx > 0 && EnsureSpace(0, totalAddIdx, totalAddCmds, totalAddClips)) {
        for (uint32_t i = 0; i < FORGE_BUCKET_COUNT; ++i) {
            PipelineBucket& b = m_Buckets[i];
            if (b.indexCount == 0) continue;

            ForgeDrawCmd* cmd = &m_Commands[m_CommandCount++];
            cmd->pipeline = static_cast<ForgePipelineType>(i);
            cmd->shapeType = b.shapeType;
            cmd->reserved = 0;
            cmd->textureHandle = b.textureHandle;
            cmd->elemOffset = m_IndexCount;
            cmd->elemCount = b.indexCount;
            cmd->baseVertex = m_EpochBaseVertex;
            cmd->clipBase = m_ClipCount;
            const uint32_t cCount = (b.clipCount > 0) ? b.clipCount : 1u;
            cmd->clipCount = cCount;
            cmd->clipRect = (cCount > 1) ? b.clips[1] : kUnclippedRect;

            if (m_ClipRects) {
                if (b.clipCount > 0) {
                    std::memcpy(m_ClipRects + m_ClipCount, b.clips, static_cast<size_t>(b.clipCount) * sizeof(ForgeVec4));
                } else {
                    m_ClipRects[m_ClipCount] = kUnclippedRect;
                }
                m_ClipCount += cCount;
            }

            std::memcpy(m_Indices + m_IndexCount, b.indices, static_cast<size_t>(b.indexCount) * sizeof(uint16_t));
            m_IndexCount += b.indexCount;
        }
    }

    for (uint32_t i = 0; i < FORGE_BUCKET_COUNT; ++i) {
        m_Buckets[i].indexCount = 0;
        m_Buckets[i].textureHandle = 0;
        m_Buckets[i].shapeType = 0;
        m_Buckets[i].clipCount = 0;
        m_Buckets[i].aabbCount = 0;
        m_Buckets[i].aabbOverflow = false;
    }
    m_EpochBaseVertex = m_VertexCount;
    m_BucketsDirty = false;
}

uint32_t ForgeDrawList::GetOrAddClipIndex(ForgeDrawCmd* cmd, const ForgeVec4& clipRect, bool* outNeedsSplit) const {
    *outNeedsSplit = false;
    if (!cmd || !m_ClipRects) return 0;

    uint32_t base = cmd->clipBase;
    uint32_t count = cmd->clipCount;
    for (uint32_t i = count; i > 0; --i) {
        if (ClipEquals(m_ClipRects[base + i - 1], clipRect)) {
            return i - 1;
        }
    }

    if (count >= FORGE_MAX_CLIP_RECTS_PER_BATCH) {
        *outNeedsSplit = true;
        return 0;
    }

    if (!EnsureSpace(0, 0, 0, 1)) {
        *outNeedsSplit = true;
        return 0;
    }

    uint32_t relIdx = count;
    m_ClipRects[base + relIdx] = clipRect;
    if (base + relIdx + 1 > m_ClipCount) {
        m_ClipCount = base + relIdx + 1;
    }
    cmd->clipCount = relIdx + 1;
    return relIdx;
}

ForgeDrawCmd* ForgeDrawList::GetOrAddCommand(uint64_t textureHandle, ForgeShapeType shapeType, const ForgeVec4& clipRect, uint32_t addVerts, uint32_t* outRelClipIdx) {
    FlushBuckets();
    const bool isCustomTexture = (shapeType == ForgeShapeType::TexturedQuad && textureHandle != 0);
    const ForgePipelineType pipe = PipelineForShape(shapeType, textureHandle);

    if (m_CommandCount > 0) {
        ForgeDrawCmd* last = &m_Commands[m_CommandCount - 1];
        const bool notCallback = (last->reserved == 0);
        const bool samePipe = (last->pipeline == pipe);
        const bool sameCustomTex = !isCustomTexture || (last->textureHandle == textureHandle);
        const bool fitsBatchVerts = (m_VertexCount - last->baseVertex + addVerts) <= FORGE_MAX_BATCH_VERTICES;
        const bool compatFontTex = isCustomTexture || textureHandle == 0 || last->textureHandle == 0 || last->textureHandle == textureHandle;

        if (notCallback && samePipe && sameCustomTex && compatFontTex && fitsBatchVerts) {
            bool needsSplit = false;
            uint32_t relClip = GetOrAddClipIndex(last, clipRect, &needsSplit);
            if (!needsSplit) {
                if (last->textureHandle == 0 && textureHandle != 0) {
                    last->textureHandle = textureHandle;
                }
                *outRelClipIdx = relClip;
                return last;
            }
        }
    }

    if (!EnsureSpace(0, 0, 1, 2)) {
        return nullptr;
    }

    ForgeDrawCmd* cmd = &m_Commands[m_CommandCount++];
    cmd->pipeline = pipe;
    cmd->shapeType = static_cast<uint8_t>(shapeType);
    cmd->reserved = 0;
    cmd->textureHandle = textureHandle;
    cmd->elemOffset = m_IndexCount;
    cmd->elemCount = 0;
    cmd->baseVertex = m_VertexCount;
    cmd->clipBase = m_ClipCount;
    cmd->clipRect = clipRect;

    if (m_ClipRects) {
        m_ClipRects[cmd->clipBase] = kUnclippedRect;
        m_ClipCount = cmd->clipBase + 1;
        cmd->clipCount = 1;
    } else {
        cmd->clipCount = 0;
    }

    bool dummySplit = false;
    *outRelClipIdx = GetOrAddClipIndex(cmd, clipRect, &dummySplit);
    return cmd;
}

static inline uint32_t LerpRGBA8(uint32_t c0, uint32_t c1, float t) noexcept {
    if (t <= 0.0f) return c0;
    if (t >= 1.0f) return c1;
    uint32_t r0 = (c0 >>  0) & 0xFFu, g0 = (c0 >>  8) & 0xFFu, b0 = (c0 >> 16) & 0xFFu, a0 = (c0 >> 24) & 0xFFu;
    uint32_t r1 = (c1 >>  0) & 0xFFu, g1 = (c1 >>  8) & 0xFFu, b1 = (c1 >> 16) & 0xFFu, a1 = (c1 >> 24) & 0xFFu;
    uint32_t r = static_cast<uint32_t>(static_cast<float>(r0) + (static_cast<float>(r1) - static_cast<float>(r0)) * t + 0.5f);
    uint32_t g = static_cast<uint32_t>(static_cast<float>(g0) + (static_cast<float>(g1) - static_cast<float>(g0)) * t + 0.5f);
    uint32_t b = static_cast<uint32_t>(static_cast<float>(b0) + (static_cast<float>(b1) - static_cast<float>(b0)) * t + 0.5f);
    uint32_t a = static_cast<uint32_t>(static_cast<float>(a0) + (static_cast<float>(a1) - static_cast<float>(a0)) * t + 0.5f);
    return (r << 0) | (g << 8) | (b << 16) | (a << 24);
}

void ForgeDrawList::AddSDFQuad(const ForgeVec2& min, const ForgeVec2& max, const ForgeVec2& uvMin, const ForgeVec2& uvMax,
                               uint32_t color, uint32_t halfSizeQ, uint32_t shapePacked, ForgeShapeType shapeType, uint64_t textureHandle) {
    AddSDFQuadGradient(min, max, uvMin, uvMax, color, color, color, color, halfSizeQ, shapePacked, shapeType, textureHandle);
}

void ForgeDrawList::AddSDFQuadGradient(const ForgeVec2& min, const ForgeVec2& max, const ForgeVec2& uvMin, const ForgeVec2& uvMax,
                                       uint32_t colTL, uint32_t colTR, uint32_t colBR, uint32_t colBL,
                                       uint32_t halfSizeQ, uint32_t shapePacked, ForgeShapeType shapeType, uint64_t textureHandle) {
    const ForgePipelineType pipe = PipelineForShape(shapeType, textureHandle);
    const uint32_t pipeIdx = static_cast<uint32_t>(pipe);
    const ForgeVec4 currentClip = CurrentClipRect();
    const ForgeVec4 aabb(min.x, min.y, max.x, max.y);

    if (!m_BucketsDirty) {
        m_EpochBaseVertex = m_VertexCount;
    } else {
        const bool texConflict = (textureHandle != 0 && m_Buckets[pipeIdx].textureHandle != 0 &&
                                  m_Buckets[pipeIdx].textureHandle != textureHandle);
        const bool vertOverflow = (m_VertexCount - m_EpochBaseVertex + 4u) > FORGE_MAX_BATCH_VERTICES;
        if (texConflict || vertOverflow || BucketOverlapsHigher(pipeIdx, aabb)) {
            FlushBuckets();
        }
    }

    PipelineBucket& bucket = m_Buckets[pipeIdx];
    bool needsFlush = false;
    uint32_t relClipIdx = GetOrAddBucketClip(bucket, currentClip, &needsFlush);
    if (needsFlush) {
        FlushBuckets();
        relClipIdx = GetOrAddBucketClip(bucket, currentClip, &needsFlush);
    }

    if (!EnsureSpace(4, 0, 0, 0) || !EnsureBucketIndexSpace(bucket, 6)) return;

    if (textureHandle != 0) bucket.textureHandle = textureHandle;
    bucket.shapeType = static_cast<uint8_t>(shapeType);

    const uint32_t vIdx = m_VertexCount;
    const uint16_t localBase = static_cast<uint16_t>(vIdx - m_EpochBaseVertex);

    ForgeDrawVertex* v = &m_Vertices[vIdx];
    v[0] = { ForgeVec2(min.x, min.y), ForgeVec2(uvMin.x, uvMin.y), colTL, halfSizeQ, shapePacked, relClipIdx };
    v[1] = { ForgeVec2(max.x, min.y), ForgeVec2(uvMax.x, uvMin.y), colTR, halfSizeQ, shapePacked, relClipIdx };
    v[2] = { ForgeVec2(max.x, max.y), ForgeVec2(uvMax.x, uvMax.y), colBR, halfSizeQ, shapePacked, relClipIdx };
    v[3] = { ForgeVec2(min.x, max.y), ForgeVec2(uvMin.x, uvMax.y), colBL, halfSizeQ, shapePacked, relClipIdx };

    uint16_t* idx = &bucket.indices[bucket.indexCount];
    idx[0] = static_cast<uint16_t>(localBase + 0);
    idx[1] = static_cast<uint16_t>(localBase + 1);
    idx[2] = static_cast<uint16_t>(localBase + 2);
    idx[3] = static_cast<uint16_t>(localBase + 0);
    idx[4] = static_cast<uint16_t>(localBase + 2);
    idx[5] = static_cast<uint16_t>(localBase + 3);

    m_VertexCount += 4;
    bucket.indexCount += 6;
    RecordBucketAABB(bucket, aabb);
    m_BucketsDirty = true;
}

void ForgeDrawList::AddRect(const ForgeVec2& min, const ForgeVec2& max, uint32_t color) {
    float hw = (max.x - min.x) * 0.5f;
    float hh = (max.y - min.y) * 0.5f;
    AddSDFQuad(min, max, ForgeVec2(-hw, -hh), ForgeVec2(hw, hh), color,
               ForgePackHalfSize(hw, hh),
               ForgePackShape(0.0f, 0.0f, ForgeShapeType::Rectangle, FORGE_CORNER_NONE),
               ForgeShapeType::Rectangle, 0);
}

void ForgeDrawList::AddRoundedRect(const ForgeVec2& min, const ForgeVec2& max, float cornerRadius, uint32_t color) {
    AddRoundedRectEx(min, max, cornerRadius, FORGE_CORNER_ALL, color);
}

void ForgeDrawList::AddRoundedRectEx(const ForgeVec2& min, const ForgeVec2& max, float cornerRadius, uint8_t cornerMask, uint32_t color) {
    AddRoundedRectGradient(min, max, cornerRadius, color, color, cornerMask);
}

void ForgeDrawList::AddRoundedRectGradient(const ForgeVec2& min, const ForgeVec2& max, float cornerRadius, uint32_t colTop, uint32_t colBottom, uint8_t cornerMask) {
    float w = max.x - min.x;
    float h = max.y - min.y;
    float hw = w * 0.5f;
    float hh = h * 0.5f;
    if (cornerRadius <= 0.0f || cornerMask == FORGE_CORNER_NONE) {
        AddSDFQuadGradient(min, max, ForgeVec2(-hw, -hh), ForgeVec2(hw, hh),
                           colTop, colTop, colBottom, colBottom,
                           ForgePackHalfSize(hw, hh),
                           ForgePackShape(0.0f, 0.0f, ForgeShapeType::Rectangle, FORGE_CORNER_NONE),
                           ForgeShapeType::Rectangle, 0);
        return;
    }
    // Split large rounded rects so the flat interior runs the zero-math solid Rectangle path.
    float band = cornerRadius + 1.5f;
    if (hw > 40.0f && hh > 40.0f && hh > band * 3.0f && h > 0.001f) {
        uint32_t c1 = LerpRGBA8(colTop, colBottom, band / h);
        uint32_t c2 = LerpRGBA8(colTop, colBottom, (h - band) / h);
        uint32_t hsQ = ForgePackHalfSize(hw, hh);
        if (cornerMask & FORGE_CORNER_TOP) {
            AddSDFQuadGradient(ForgeVec2(min.x, min.y), ForgeVec2(max.x, min.y + band),
                               ForgeVec2(-hw, -hh), ForgeVec2(hw, -hh + band),
                               colTop, colTop, c1, c1, hsQ,
                               ForgePackShape(cornerRadius, 0.0f, ForgeShapeType::RoundedRect, static_cast<uint8_t>(cornerMask & FORGE_CORNER_TOP)),
                               ForgeShapeType::RoundedRect, 0);
        } else {
            AddSDFQuadGradient(ForgeVec2(min.x, min.y), ForgeVec2(max.x, min.y + band),
                               ForgeVec2(-hw, -hh), ForgeVec2(hw, -hh + band),
                               colTop, colTop, c1, c1, hsQ,
                               ForgePackShape(0.0f, 0.0f, ForgeShapeType::Rectangle, FORGE_CORNER_NONE),
                               ForgeShapeType::Rectangle, 0);
        }
        AddSDFQuadGradient(ForgeVec2(min.x, min.y + band), ForgeVec2(max.x, max.y - band),
                           ForgeVec2(-hw, -hh + band), ForgeVec2(hw, hh - band),
                           c1, c1, c2, c2, hsQ,
                           ForgePackShape(0.0f, 0.0f, ForgeShapeType::Rectangle, FORGE_CORNER_NONE),
                           ForgeShapeType::Rectangle, 0);
        if (cornerMask & FORGE_CORNER_BOTTOM) {
            AddSDFQuadGradient(ForgeVec2(min.x, max.y - band), ForgeVec2(max.x, max.y),
                               ForgeVec2(-hw, hh - band), ForgeVec2(hw, hh),
                               c2, c2, colBottom, colBottom, hsQ,
                               ForgePackShape(cornerRadius, 0.0f, ForgeShapeType::RoundedRect, static_cast<uint8_t>(cornerMask & FORGE_CORNER_BOTTOM)),
                               ForgeShapeType::RoundedRect, 0);
        } else {
            AddSDFQuadGradient(ForgeVec2(min.x, max.y - band), ForgeVec2(max.x, max.y),
                               ForgeVec2(-hw, hh - band), ForgeVec2(hw, hh),
                               c2, c2, colBottom, colBottom, hsQ,
                               ForgePackShape(0.0f, 0.0f, ForgeShapeType::Rectangle, FORGE_CORNER_NONE),
                               ForgeShapeType::Rectangle, 0);
        }
        return;
    }

    AddSDFQuadGradient(min, max, ForgeVec2(-hw, -hh), ForgeVec2(hw, hh),
                       colTop, colTop, colBottom, colBottom,
                       ForgePackHalfSize(hw, hh),
                       ForgePackShape(cornerRadius, 0.0f, ForgeShapeType::RoundedRect, cornerMask),
                       ForgeShapeType::RoundedRect, 0);
}

void ForgeDrawList::AddRoundedRectWithBorder(const ForgeVec2& min, const ForgeVec2& max, float cornerRadius, uint32_t fillColor, float borderWidth, uint32_t borderColor, uint8_t cornerMask) {
    AddRoundedRectWithBorderGradient(min, max, cornerRadius, fillColor, fillColor, borderWidth, borderColor, borderColor, cornerMask);
}

void ForgeDrawList::AddRoundedRectWithBorderGradient(const ForgeVec2& min, const ForgeVec2& max, float cornerRadius, uint32_t fillTop, uint32_t fillBottom, float borderWidth, uint32_t borderTop, uint32_t borderBottom, uint8_t cornerMask) {
    if (borderWidth <= 0.0f || (((borderTop | borderBottom) >> 24) == 0u)) {
        AddRoundedRectGradient(min, max, cornerRadius, fillTop, fillBottom, cornerMask);
        return;
    }

    const float w = max.x - min.x;
    const float h = max.y - min.y;
    const float hw = w * 0.5f;
    const float hh = h * 0.5f;
    const uint32_t hsQ = ForgePackHalfSize(hw, hh);

    // Split large bordered rounded rects so the interior runs the zero-SDF Solid_Rect pipeline with zero border overdraw.
    const float band = std::max(cornerRadius, borderWidth) + 1.5f;
    if (hw > 40.0f && hh > 40.0f && hh > band * 3.0f && h > 0.001f && w > borderWidth * 4.0f) {
        const float t1 = band / h;
        const float t2 = (h - band) / h;
        const uint32_t f1 = LerpRGBA8(fillTop, fillBottom, t1);
        const uint32_t f2 = LerpRGBA8(fillTop, fillBottom, t2);
        const uint32_t b1 = LerpRGBA8(borderTop, borderBottom, t1);
        const uint32_t b2 = LerpRGBA8(borderTop, borderBottom, t2);

        const uint8_t topMask = static_cast<uint8_t>(cornerMask & FORGE_CORNER_TOP);
        const uint8_t botMask = static_cast<uint8_t>(cornerMask & FORGE_CORNER_BOTTOM);
        const uint32_t spTop0 = ForgePackShapeWithBorder(cornerRadius, borderWidth, topMask, borderTop);
        const uint32_t spTop1 = ForgePackShapeWithBorder(cornerRadius, borderWidth, topMask, b1);
        const uint32_t spBot0 = ForgePackShapeWithBorder(cornerRadius, borderWidth, botMask, b2);
        const uint32_t spBot1 = ForgePackShapeWithBorder(cornerRadius, borderWidth, botMask, borderBottom);
        const uint32_t spRect = ForgePackShape(0.0f, 0.0f, ForgeShapeType::Rectangle, FORGE_CORNER_NONE);

        auto overRGBA8 = [](uint32_t src, uint32_t dst) noexcept -> uint32_t {
            const float sr = static_cast<float>((src >>  0) & 0xFFu) / 255.0f;
            const float sg = static_cast<float>((src >>  8) & 0xFFu) / 255.0f;
            const float sb = static_cast<float>((src >> 16) & 0xFFu) / 255.0f;
            const float sa = static_cast<float>((src >> 24) & 0xFFu) / 255.0f;
            const float dr = static_cast<float>((dst >>  0) & 0xFFu) / 255.0f;
            const float dg = static_cast<float>((dst >>  8) & 0xFFu) / 255.0f;
            const float db = static_cast<float>((dst >> 16) & 0xFFu) / 255.0f;
            const float da = static_cast<float>((dst >> 24) & 0xFFu) / 255.0f;
            const float oa = sa + da * (1.0f - sa);
            if (oa <= 1e-5f) return 0u;
            const uint32_t r = static_cast<uint32_t>(((sr * sa + dr * da * (1.0f - sa)) / oa) * 255.0f + 0.5f);
            const uint32_t g = static_cast<uint32_t>(((sg * sa + dg * da * (1.0f - sa)) / oa) * 255.0f + 0.5f);
            const uint32_t b = static_cast<uint32_t>(((sb * sa + db * da * (1.0f - sa)) / oa) * 255.0f + 0.5f);
            const uint32_t a = static_cast<uint32_t>(oa * 255.0f + 0.5f);
            return (r << 0) | (g << 8) | (b << 16) | (a << 24);
        };
        const uint32_t side1 = overRGBA8(b1, f1);
        const uint32_t side2 = overRGBA8(b2, f2);

        auto emitBorderBand = [&](const ForgeVec2& qMin, const ForgeVec2& qMax, const ForgeVec2& uvMin, const ForgeVec2& uvMax,
                                  uint32_t cTop, uint32_t cBot, uint32_t spT, uint32_t spB, uint32_t bTop, uint32_t bBot) {
            constexpr uint32_t pipeIdx = static_cast<uint32_t>(ForgePipelineType::SDF_Shapes);
            const ForgeVec4 currentClip = CurrentClipRect();
            const ForgeVec4 aabb(qMin.x, qMin.y, qMax.x, qMax.y);
            if (!m_BucketsDirty) {
                m_EpochBaseVertex = m_VertexCount;
            } else if ((m_VertexCount - m_EpochBaseVertex + 4u) > FORGE_MAX_BATCH_VERTICES || BucketOverlapsHigher(pipeIdx, aabb)) {
                FlushBuckets();
            }
            PipelineBucket& bucket = m_Buckets[pipeIdx];
            bool needsFlush = false;
            uint32_t relClipIdx = GetOrAddBucketClip(bucket, currentClip, &needsFlush);
            if (needsFlush) {
                FlushBuckets();
                relClipIdx = GetOrAddBucketClip(bucket, currentClip, &needsFlush);
            }
            if (!EnsureSpace(4, 0, 0, 0) || !EnsureBucketIndexSpace(bucket, 6)) return;
            bucket.shapeType = static_cast<uint8_t>(ForgeShapeType::RoundedRectWithBorder);
            const uint32_t clT = ForgePackBorderColorToClip(relClipIdx, bTop);
            const uint32_t clB = ForgePackBorderColorToClip(relClipIdx, bBot);
            const uint32_t vIdx = m_VertexCount;
            const uint16_t localBase = static_cast<uint16_t>(vIdx - m_EpochBaseVertex);
            ForgeDrawVertex* v = &m_Vertices[vIdx];
            v[0] = { ForgeVec2(qMin.x, qMin.y), ForgeVec2(uvMin.x, uvMin.y), cTop, hsQ, spT, clT };
            v[1] = { ForgeVec2(qMax.x, qMin.y), ForgeVec2(uvMax.x, uvMin.y), cTop, hsQ, spT, clT };
            v[2] = { ForgeVec2(qMax.x, qMax.y), ForgeVec2(uvMax.x, uvMax.y), cBot, hsQ, spB, clB };
            v[3] = { ForgeVec2(qMin.x, qMax.y), ForgeVec2(uvMin.x, uvMax.y), cBot, hsQ, spB, clB };
            uint16_t* idx = &bucket.indices[bucket.indexCount];
            idx[0] = static_cast<uint16_t>(localBase + 0);
            idx[1] = static_cast<uint16_t>(localBase + 1);
            idx[2] = static_cast<uint16_t>(localBase + 2);
            idx[3] = static_cast<uint16_t>(localBase + 0);
            idx[4] = static_cast<uint16_t>(localBase + 2);
            idx[5] = static_cast<uint16_t>(localBase + 3);
            m_VertexCount += 4;
            bucket.indexCount += 6;
            RecordBucketAABB(bucket, aabb);
            m_BucketsDirty = true;
        };

        // Flat middle interior + left/right borders -> Solid_Rect (3-instruction shader)
        AddSDFQuadGradient(ForgeVec2(min.x + borderWidth, min.y + band), ForgeVec2(max.x - borderWidth, max.y - band),
                           ForgeVec2(-hw + borderWidth, -hh + band), ForgeVec2(hw - borderWidth, hh - band),
                           f1, f1, f2, f2, hsQ, spRect, ForgeShapeType::Rectangle, 0);
        AddSDFQuadGradient(ForgeVec2(min.x, min.y + band), ForgeVec2(min.x + borderWidth, max.y - band),
                           ForgeVec2(-hw, -hh + band), ForgeVec2(-hw + borderWidth, hh - band),
                           side1, side1, side2, side2, hsQ, spRect, ForgeShapeType::Rectangle, 0);
        AddSDFQuadGradient(ForgeVec2(max.x - borderWidth, min.y + band), ForgeVec2(max.x, max.y - band),
                           ForgeVec2(hw - borderWidth, -hh + band), ForgeVec2(hw, hh - band),
                           side1, side1, side2, side2, hsQ, spRect, ForgeShapeType::Rectangle, 0);
        // Top & bottom rounded bands -> SDF_Shapes
        emitBorderBand(ForgeVec2(min.x, min.y), ForgeVec2(max.x, min.y + band),
                       ForgeVec2(-hw, -hh), ForgeVec2(hw, -hh + band),
                       fillTop, f1, spTop0, spTop1, borderTop, b1);
        emitBorderBand(ForgeVec2(min.x, max.y - band), ForgeVec2(max.x, max.y),
                       ForgeVec2(-hw, hh - band), ForgeVec2(hw, hh),
                       f2, fillBottom, spBot0, spBot1, b2, borderBottom);
        return;
    }

    constexpr uint32_t pipeIdx = static_cast<uint32_t>(ForgePipelineType::SDF_Shapes);
    const ForgeVec4 currentClip = CurrentClipRect();
    const ForgeVec4 aabb(min.x, min.y, max.x, max.y);
    if (!m_BucketsDirty) {
        m_EpochBaseVertex = m_VertexCount;
    } else if ((m_VertexCount - m_EpochBaseVertex + 4u) > FORGE_MAX_BATCH_VERTICES || BucketOverlapsHigher(pipeIdx, aabb)) {
        FlushBuckets();
    }
    PipelineBucket& bucket = m_Buckets[pipeIdx];
    bool needsFlush = false;
    uint32_t relClipIdx = GetOrAddBucketClip(bucket, currentClip, &needsFlush);
    if (needsFlush) {
        FlushBuckets();
        relClipIdx = GetOrAddBucketClip(bucket, currentClip, &needsFlush);
    }
    if (!EnsureSpace(4, 0, 0, 0) || !EnsureBucketIndexSpace(bucket, 6)) return;
    bucket.shapeType = static_cast<uint8_t>(ForgeShapeType::RoundedRectWithBorder);

    const uint32_t spTop = ForgePackShapeWithBorder(cornerRadius, borderWidth, cornerMask, borderTop);
    const uint32_t spBot = ForgePackShapeWithBorder(cornerRadius, borderWidth, cornerMask, borderBottom);
    const uint32_t clipTop = ForgePackBorderColorToClip(relClipIdx, borderTop);
    const uint32_t clipBot = ForgePackBorderColorToClip(relClipIdx, borderBottom);

    const uint32_t vIdx = m_VertexCount;
    const uint16_t localBase = static_cast<uint16_t>(vIdx - m_EpochBaseVertex);

    ForgeDrawVertex* v = &m_Vertices[vIdx];
    v[0] = { ForgeVec2(min.x, min.y), ForgeVec2(-hw, -hh), fillTop,    hsQ, spTop, clipTop };
    v[1] = { ForgeVec2(max.x, min.y), ForgeVec2( hw, -hh), fillTop,    hsQ, spTop, clipTop };
    v[2] = { ForgeVec2(max.x, max.y), ForgeVec2( hw,  hh), fillBottom, hsQ, spBot, clipBot };
    v[3] = { ForgeVec2(min.x, max.y), ForgeVec2(-hw,  hh), fillBottom, hsQ, spBot, clipBot };

    uint16_t* idx = &bucket.indices[bucket.indexCount];
    idx[0] = static_cast<uint16_t>(localBase + 0);
    idx[1] = static_cast<uint16_t>(localBase + 1);
    idx[2] = static_cast<uint16_t>(localBase + 2);
    idx[3] = static_cast<uint16_t>(localBase + 0);
    idx[4] = static_cast<uint16_t>(localBase + 2);
    idx[5] = static_cast<uint16_t>(localBase + 3);

    m_VertexCount += 4;
    bucket.indexCount += 6;
    RecordBucketAABB(bucket, aabb);
    m_BucketsDirty = true;
}

void ForgeDrawList::AddBorder(const ForgeVec2& min, const ForgeVec2& max, float cornerRadius, float borderWidth, uint32_t borderColor, uint8_t cornerMask) {
    AddBorderGradient(min, max, cornerRadius, borderWidth, borderColor, borderColor, cornerMask);
}

void ForgeDrawList::AddBorderGradient(const ForgeVec2& min, const ForgeVec2& max, float cornerRadius, float borderWidth, uint32_t colTop, uint32_t colBottom, uint8_t cornerMask) {
    if (borderWidth <= 0.0f) return;
    float h = max.y - min.y;
    float hw = (max.x - min.x) * 0.5f;
    float hh = h * 0.5f;
    uint32_t hsQ = ForgePackHalfSize(hw, hh);
    uint32_t sp = ForgePackShape(cornerRadius, borderWidth, ForgeShapeType::BorderOnly, cornerMask);

    // Emit 4 perimeter strips for large rects (> 64px) to eliminate empty interior fragment overdraw.
    float strip = std::max(cornerRadius, borderWidth) + 2.0f;
    if (hw > strip * 4.0f && hh > strip * 4.0f && h > 0.001f) {
        uint32_t c1 = LerpRGBA8(colTop, colBottom, strip / h);
        uint32_t c2 = LerpRGBA8(colTop, colBottom, (h - strip) / h);
        // Top strip (full width)
        AddSDFQuadGradient(ForgeVec2(min.x, min.y), ForgeVec2(max.x, min.y + strip),
                           ForgeVec2(-hw, -hh), ForgeVec2(hw, -hh + strip),
                           colTop, colTop, c1, c1, hsQ, sp, ForgeShapeType::BorderOnly, 0);
        // Bottom strip (full width)
        AddSDFQuadGradient(ForgeVec2(min.x, max.y - strip), ForgeVec2(max.x, max.y),
                           ForgeVec2(-hw, hh - strip), ForgeVec2(hw, hh),
                           c2, c2, colBottom, colBottom, hsQ, sp, ForgeShapeType::BorderOnly, 0);
        // Left strip (between top & bottom)
        AddSDFQuadGradient(ForgeVec2(min.x, min.y + strip), ForgeVec2(min.x + strip, max.y - strip),
                           ForgeVec2(-hw, -hh + strip), ForgeVec2(-hw + strip, hh - strip),
                           c1, c1, c2, c2, hsQ, sp, ForgeShapeType::BorderOnly, 0);
        // Right strip (between top & bottom)
        AddSDFQuadGradient(ForgeVec2(max.x - strip, min.y + strip), ForgeVec2(max.x, max.y - strip),
                           ForgeVec2(hw - strip, -hh + strip), ForgeVec2(hw, hh - strip),
                           c1, c1, c2, c2, hsQ, sp, ForgeShapeType::BorderOnly, 0);
        return;
    }

    AddSDFQuadGradient(min, max, ForgeVec2(-hw, -hh), ForgeVec2(hw, hh),
                       colTop, colTop, colBottom, colBottom,
                       hsQ, sp, ForgeShapeType::BorderOnly, 0);
}

void ForgeDrawList::AddCircle(const ForgeVec2& center, float radius, uint32_t color) {
    if (radius <= 0.0f) return;
    float pad = 1.0f;
    float ext = radius + pad;
    AddSDFQuad(ForgeVec2(center.x - ext, center.y - ext), ForgeVec2(center.x + ext, center.y + ext),
               ForgeVec2(-ext, -ext), ForgeVec2(ext, ext), color,
               ForgePackHalfSize(radius, radius),
               ForgePackShape(radius, 0.0f, ForgeShapeType::Circle, FORGE_CORNER_ALL),
               ForgeShapeType::Circle, 0);
}

void ForgeDrawList::AddShadow(const ForgeVec2& min, const ForgeVec2& max, float cornerRadius, float shadowBlur, uint32_t shadowColor) {
    float hw = (max.x - min.x) * 0.5f;
    float hh = (max.y - min.y) * 0.5f;
    // Quadratic falloff (1 - smoothstep(-0.25*b, b, d))^2 drops below 1/255 past ~0.85*b.
    float pad = shadowBlur > 1.0f ? (shadowBlur * 0.88f) : 1.0f;
    ForgeVec2 pMin(min.x - pad, min.y - pad);
    ForgeVec2 pMax(max.x + pad, max.y + pad);
    uint32_t hsQ = ForgePackHalfSize(hw, hh);
    uint32_t sp = ForgePackShape(cornerRadius, shadowBlur, ForgeShapeType::DropShadow, FORGE_CORNER_ALL);

    // Emit 4 outer halo strips for large casters (> 64px) to skip shading occluded interior pixels.
    float inner = std::min(cornerRadius, 6.0f) + 1.0f;
    float band = pad + inner;
    if (hw > inner * 4.0f && hh > inner * 4.0f) {
        AddSDFQuad(ForgeVec2(pMin.x, pMin.y), ForgeVec2(pMax.x, pMin.y + band),
                   ForgeVec2(-hw - pad, -hh - pad), ForgeVec2(hw + pad, -hh + inner),
                   shadowColor, hsQ, sp, ForgeShapeType::DropShadow, 0);
        AddSDFQuad(ForgeVec2(pMin.x, pMax.y - band), ForgeVec2(pMax.x, pMax.y),
                   ForgeVec2(-hw - pad, hh - inner), ForgeVec2(hw + pad, hh + pad),
                   shadowColor, hsQ, sp, ForgeShapeType::DropShadow, 0);
        AddSDFQuad(ForgeVec2(pMin.x, pMin.y + band), ForgeVec2(pMin.x + band, pMax.y - band),
                   ForgeVec2(-hw - pad, -hh + inner), ForgeVec2(-hw + inner, hh - inner),
                   shadowColor, hsQ, sp, ForgeShapeType::DropShadow, 0);
        AddSDFQuad(ForgeVec2(pMax.x - band, pMin.y + band), ForgeVec2(pMax.x, pMax.y - band),
                   ForgeVec2(hw - inner, -hh + inner), ForgeVec2(hw + pad, hh - inner),
                   shadowColor, hsQ, sp, ForgeShapeType::DropShadow, 0);
        return;
    }

    AddSDFQuad(pMin, pMax, ForgeVec2(-hw - pad, -hh - pad), ForgeVec2(hw + pad, hh + pad), shadowColor,
               hsQ, sp, ForgeShapeType::DropShadow, 0);
}

void ForgeDrawList::AddQuadFilled(const ForgeVec2& p0, const ForgeVec2& p1, const ForgeVec2& p2, const ForgeVec2& p3, uint32_t color) {
    const float minX = std::min(std::min(p0.x, p1.x), std::min(p2.x, p3.x));
    const float minY = std::min(std::min(p0.y, p1.y), std::min(p2.y, p3.y));
    const float maxX = std::max(std::max(p0.x, p1.x), std::max(p2.x, p3.x));
    const float maxY = std::max(std::max(p0.y, p1.y), std::max(p2.y, p3.y));
    const ForgeVec4 aabb(minX, minY, maxX, maxY);
    constexpr uint32_t pipeIdx = static_cast<uint32_t>(ForgePipelineType::SDF_Shapes);
    const ForgeVec4 currentClip = CurrentClipRect();

    if (!m_BucketsDirty) {
        m_EpochBaseVertex = m_VertexCount;
    } else if ((m_VertexCount - m_EpochBaseVertex + 4u) > FORGE_MAX_BATCH_VERTICES || BucketOverlapsHigher(pipeIdx, aabb)) {
        FlushBuckets();
    }
    PipelineBucket& bucket = m_Buckets[pipeIdx];
    bool needsFlush = false;
    uint32_t relClipIdx = GetOrAddBucketClip(bucket, currentClip, &needsFlush);
    if (needsFlush) {
        FlushBuckets();
        relClipIdx = GetOrAddBucketClip(bucket, currentClip, &needsFlush);
    }
    if (!EnsureSpace(4, 0, 0, 0) || !EnsureBucketIndexSpace(bucket, 6)) return;
    bucket.shapeType = static_cast<uint8_t>(ForgeShapeType::Rectangle);

    uint32_t vIdx = m_VertexCount;
    uint16_t localBase = static_cast<uint16_t>(vIdx - m_EpochBaseVertex);
    uint32_t shapePacked = ForgePackShape(0.0f, 0.0f, ForgeShapeType::Rectangle, FORGE_CORNER_NONE);

    ForgeDrawVertex* v = &m_Vertices[vIdx];
    v[0] = { p0, ForgeVec2(0.0f, 0.0f), color, 0, shapePacked, relClipIdx };
    v[1] = { p1, ForgeVec2(0.0f, 0.0f), color, 0, shapePacked, relClipIdx };
    v[2] = { p2, ForgeVec2(0.0f, 0.0f), color, 0, shapePacked, relClipIdx };
    v[3] = { p3, ForgeVec2(0.0f, 0.0f), color, 0, shapePacked, relClipIdx };

    uint16_t* idx = &bucket.indices[bucket.indexCount];
    idx[0] = static_cast<uint16_t>(localBase + 0);
    idx[1] = static_cast<uint16_t>(localBase + 1);
    idx[2] = static_cast<uint16_t>(localBase + 2);
    idx[3] = static_cast<uint16_t>(localBase + 0);
    idx[4] = static_cast<uint16_t>(localBase + 2);
    idx[5] = static_cast<uint16_t>(localBase + 3);

    m_VertexCount += 4;
    bucket.indexCount += 6;
    RecordBucketAABB(bucket, aabb);
    m_BucketsDirty = true;
}

void ForgeDrawList::AddLine(const ForgeVec2& a, const ForgeVec2& b, float thickness, uint32_t color) {
    float dx = b.x - a.x;
    float dy = b.y - a.y;
    float len = std::sqrt(dx * dx + dy * dy);
    if (len < 0.001f || thickness <= 0.0f) return;

    float ux = dx / len;
    float uy = dy / len;
    float nx = -uy;
    float ny = ux;

    float halfLen = len * 0.5f;
    float halfThick = thickness * 0.5f;
    float pad = 1.0f;
    float ex = halfLen + halfThick + pad;
    float ey = halfThick + pad;
    float cx = (a.x + b.x) * 0.5f;
    float cy = (a.y + b.y) * 0.5f;

    ForgeVec2 p0(cx - ux * ex - nx * ey, cy - uy * ex - ny * ey);
    ForgeVec2 p1(cx + ux * ex - nx * ey, cy + uy * ex - ny * ey);
    ForgeVec2 p2(cx + ux * ex + nx * ey, cy + uy * ex + ny * ey);
    ForgeVec2 p3(cx - ux * ex + nx * ey, cy - uy * ex + ny * ey);

    const float minX = std::min(std::min(p0.x, p1.x), std::min(p2.x, p3.x));
    const float minY = std::min(std::min(p0.y, p1.y), std::min(p2.y, p3.y));
    const float maxX = std::max(std::max(p0.x, p1.x), std::max(p2.x, p3.x));
    const float maxY = std::max(std::max(p0.y, p1.y), std::max(p2.y, p3.y));
    const ForgeVec4 aabb(minX, minY, maxX, maxY);
    constexpr uint32_t pipeIdx = static_cast<uint32_t>(ForgePipelineType::SDF_Shapes);
    const ForgeVec4 currentClip = CurrentClipRect();

    if (!m_BucketsDirty) {
        m_EpochBaseVertex = m_VertexCount;
    } else if ((m_VertexCount - m_EpochBaseVertex + 4u) > FORGE_MAX_BATCH_VERTICES || BucketOverlapsHigher(pipeIdx, aabb)) {
        FlushBuckets();
    }
    PipelineBucket& bucket = m_Buckets[pipeIdx];
    bool needsFlush = false;
    uint32_t relClipIdx = GetOrAddBucketClip(bucket, currentClip, &needsFlush);
    if (needsFlush) {
        FlushBuckets();
        relClipIdx = GetOrAddBucketClip(bucket, currentClip, &needsFlush);
    }
    if (!EnsureSpace(4, 0, 0, 0) || !EnsureBucketIndexSpace(bucket, 6)) return;
    bucket.shapeType = static_cast<uint8_t>(ForgeShapeType::RoundedRect);

    uint32_t vIdx = m_VertexCount;
    uint16_t localBase = static_cast<uint16_t>(vIdx - m_EpochBaseVertex);
    uint32_t halfSizeQ = ForgePackHalfSize(halfLen + halfThick, halfThick);
    uint32_t shapePacked = ForgePackShape(halfThick, 0.0f, ForgeShapeType::RoundedRect, FORGE_CORNER_ALL);

    ForgeDrawVertex* v = &m_Vertices[vIdx];
    v[0] = { p0, ForgeVec2(-ex, -ey), color, halfSizeQ, shapePacked, relClipIdx };
    v[1] = { p1, ForgeVec2( ex, -ey), color, halfSizeQ, shapePacked, relClipIdx };
    v[2] = { p2, ForgeVec2( ex,  ey), color, halfSizeQ, shapePacked, relClipIdx };
    v[3] = { p3, ForgeVec2(-ex,  ey), color, halfSizeQ, shapePacked, relClipIdx };

    uint16_t* idx = &bucket.indices[bucket.indexCount];
    idx[0] = static_cast<uint16_t>(localBase + 0);
    idx[1] = static_cast<uint16_t>(localBase + 1);
    idx[2] = static_cast<uint16_t>(localBase + 2);
    idx[3] = static_cast<uint16_t>(localBase + 0);
    idx[4] = static_cast<uint16_t>(localBase + 2);
    idx[5] = static_cast<uint16_t>(localBase + 3);

    m_VertexCount += 4;
    bucket.indexCount += 6;
    RecordBucketAABB(bucket, aabb);
    m_BucketsDirty = true;
}

void ForgeDrawList::AddRadialGauge(const ForgeVec2& center, float outerRadius, float innerRadius, float progress, uint32_t color,
                                   float startAngleRad, bool clockwise, bool invert) {
    if (outerRadius <= 0.0f || progress <= 0.0f) return;
    const float clampedProg = progress > 1.0f ? 1.0f : progress;
    const float innerFrac = (innerRadius > 0.0f) ? (innerRadius >= outerRadius ? 0.99f : innerRadius / outerRadius) : 0.0f;
    const float pad = 1.5f;
    const float halfExt = outerRadius + pad;
    const ForgeVec2 pMin(center.x - halfExt, center.y - halfExt);
    const ForgeVec2 pMax(center.x + halfExt, center.y + halfExt);
    AddSDFQuad(pMin, pMax, ForgeVec2(-halfExt, -halfExt), ForgeVec2(halfExt, halfExt), color,
               ForgePackHalfSize(outerRadius, outerRadius),
               ForgePackRadialMask(clampedProg, innerFrac, startAngleRad, clockwise, invert),
               ForgeShapeType::RadialMask, 0);
}

void ForgeDrawList::AddTexturedQuad(const ForgeVec2& min, const ForgeVec2& max, const ForgeVec2& uvMin, const ForgeVec2& uvMax, uint64_t textureHandle, uint32_t tintColor) {
    AddSDFQuad(min, max, uvMin, uvMax, tintColor, 0,
               ForgePackShape(0.0f, 0.0f, ForgeShapeType::TexturedQuad, FORGE_CORNER_NONE),
               ForgeShapeType::TexturedQuad, textureHandle);
}

void ForgeDrawList::AddNineSlice(const ForgeVec2& min, const ForgeVec2& max, const ForgeVec4& borderPx,
                                 const ForgeVec2& uvMin, const ForgeVec2& uvMax, const ForgeVec4& borderUV,
                                 uint64_t textureHandle, uint32_t tintColor) {
    const float w = max.x - min.x;
    const float h = max.y - min.y;
    if (w <= 0.0f || h <= 0.0f) return;

    float bL = borderPx.x, bT = borderPx.y, bR = borderPx.z, bB = borderPx.w;
    if (bL + bR > w) { float s = w / (bL + bR); bL *= s; bR *= s; }
    if (bT + bB > h) { float s = h / (bT + bB); bT *= s; bB *= s; }

    const float xs[4] = { min.x, min.x + bL, max.x - bR, max.x };
    const float ys[4] = { min.y, min.y + bT, max.y - bB, max.y };
    const float us[4] = { uvMin.x, uvMin.x + borderUV.x, uvMax.x - borderUV.z, uvMax.x };
    const float vs[4] = { uvMin.y, uvMin.y + borderUV.y, uvMax.y - borderUV.w, uvMax.y };

    for (int row = 0; row < 3; ++row) {
        if (ys[row + 1] <= ys[row]) continue;
        for (int col = 0; col < 3; ++col) {
            if (xs[col + 1] <= xs[col]) continue;
            AddTexturedQuad(ForgeVec2(xs[col], ys[row]), ForgeVec2(xs[col + 1], ys[row + 1]),
                            ForgeVec2(us[col], vs[row]), ForgeVec2(us[col + 1], vs[row + 1]),
                            textureHandle, tintColor);
        }
    }
}

bool ForgeDrawList::AddCallback(ForgeDrawCallbackFn fn, void* userData) {
    if (!fn || m_CallbackCount >= FORGE_MAX_DRAW_CALLBACKS) return false;
    FlushBuckets();
    if (!EnsureSpace(0, 0, 1, 1)) return false;

    const uint32_t cbIdx = m_CallbackCount++;
    m_Callbacks[cbIdx].fn = fn;
    m_Callbacks[cbIdx].userData = userData;

    ForgeDrawCmd* cmd = &m_Commands[m_CommandCount++];
    cmd->pipeline = ForgePipelineType::SDF_Shapes;
    cmd->shapeType = 0;
    cmd->reserved = static_cast<uint16_t>(cbIdx + 1);
    cmd->textureHandle = 0;
    cmd->elemOffset = m_IndexCount;
    cmd->elemCount = 0;
    cmd->baseVertex = m_VertexCount;
    cmd->clipBase = m_ClipCount;
    cmd->clipCount = 0;
    cmd->clipRect = CurrentClipRect();
    return true;
}

bool ForgeDrawList::InvokeCallback(const ForgeDrawCmd& cmd) const noexcept {
    if (cmd.reserved == 0 || cmd.reserved > m_CallbackCount) return false;
    const ForgeDrawCallbackEntry& entry = m_Callbacks[cmd.reserved - 1];
    if (entry.fn) {
        entry.fn(this, &cmd, entry.userData);
    }
    return true;
}

ForgeDrawListCursor ForgeDrawList::CaptureCursor() const noexcept {
    FlushBuckets();
    return ForgeDrawListCursor{m_VertexCount, m_IndexCount, m_CommandCount, m_ClipCount, m_CallbackCount};
}

bool ForgeDrawList::AppendCachedSlice(const ForgeDrawVertex* verts, uint32_t vertCount,
                                      const uint16_t* indices, uint32_t idxCount,
                                      const ForgeVec4* clips, uint32_t clipCount,
                                      uint64_t textureHandle,
                                      ForgeShapeType shapeType,
                                      float offsetX,
                                      float offsetY) noexcept {
    if (vertCount == 0 || idxCount == 0) return true;
    if (!verts || !indices || vertCount > FORGE_MAX_BATCH_VERTICES) return false;
    if (!EnsureSpace(vertCount, idxCount, 1, clipCount > 0 ? clipCount : 1)) return false;

    const bool hasOffset = (offsetX != 0.0f || offsetY != 0.0f);
    auto shiftClip = [&](const ForgeVec4& clip) noexcept -> ForgeVec4 {
        if (!hasOffset || clip.x <= -99999.0f) return clip;
        return ForgeVec4(clip.x + offsetX, clip.y + offsetY, clip.z + offsetX, clip.w + offsetY);
    };

    const ForgeVec4 fallbackClip = (clips && clipCount > 0) ? shiftClip(clips[0]) : CurrentClipRect();
    uint32_t relClip0 = 0;
    ForgeDrawCmd* cmd = GetOrAddCommand(textureHandle, shapeType, fallbackClip, vertCount, &relClip0);
    if (!cmd) return false;

    uint32_t clipRemap[FORGE_MAX_CLIP_RECTS_PER_BATCH];
    const uint32_t safeClips = (clipCount > FORGE_MAX_CLIP_RECTS_PER_BATCH) ? FORGE_MAX_CLIP_RECTS_PER_BATCH : clipCount;
    if (clips && safeClips > 0) {
        clipRemap[0] = 0;
        for (uint32_t ci = 1; ci < safeClips; ++ci) {
            bool needsSplit = false;
            uint32_t mapped = GetOrAddClipIndex(cmd, shiftClip(clips[ci]), &needsSplit);
            if (needsSplit) {
                return false;
            }
            clipRemap[ci] = mapped;
        }
    }

    const uint32_t dstVertBase = m_VertexCount;
    const uint16_t localBase = static_cast<uint16_t>(dstVertBase - cmd->baseVertex);

    ForgeDrawVertex* dstV = m_Vertices + dstVertBase;
    std::memcpy(dstV, verts, static_cast<size_t>(vertCount) * sizeof(ForgeDrawVertex));

    if (hasOffset) {
        for (uint32_t vi = 0; vi < vertCount; ++vi) {
            dstV[vi].pos.x += offsetX;
            dstV[vi].pos.y += offsetY;
        }
    }

    if (clips && safeClips > 0) {
        for (uint32_t vi = 0; vi < vertCount; ++vi) {
            const uint32_t oldClip = dstV[vi].clipIndex & 0x7Fu;
            const uint32_t preserved = dstV[vi].clipIndex & ~0x7Fu;
            const uint32_t newClip = (oldClip < safeClips) ? clipRemap[oldClip] : 0u;
            dstV[vi].clipIndex = preserved | (newClip & 0x7Fu);
        }
    }

    uint16_t* dstI = m_Indices + m_IndexCount;
    for (uint32_t ii = 0; ii < idxCount; ++ii) {
        dstI[ii] = static_cast<uint16_t>(localBase + indices[ii]);
    }

    m_VertexCount += vertCount;
    m_IndexCount += idxCount;
    cmd->elemCount += idxCount;
    return true;
}

bool ForgeDrawList::MergeFrom(const ForgeDrawList& other) noexcept {
    if (this == &other) return false;
    other.Finalize();
    if (other.m_VertexCount == 0 || other.m_IndexCount == 0 || other.m_CommandCount == 0) {
        return true;
    }

    FlushBuckets();
    if (!EnsureSpace(other.m_VertexCount, other.m_IndexCount, other.m_CommandCount, other.m_ClipCount)) {
        return false;
    }

    const uint32_t dstVertBase = m_VertexCount;
    const uint32_t dstIdxBase = m_IndexCount;
    const uint32_t dstClipBase = m_ClipCount;
    const uint32_t dstCbBase = m_CallbackCount;

    std::memcpy(m_Vertices + dstVertBase, other.m_Vertices,
                static_cast<size_t>(other.m_VertexCount) * sizeof(ForgeDrawVertex));
    std::memcpy(m_Indices + dstIdxBase, other.m_Indices,
                static_cast<size_t>(other.m_IndexCount) * sizeof(uint16_t));
    if (other.m_ClipCount > 0 && other.m_ClipRects && m_ClipRects) {
        std::memcpy(m_ClipRects + dstClipBase, other.m_ClipRects,
                    static_cast<size_t>(other.m_ClipCount) * sizeof(ForgeVec4));
    }

    for (uint32_t ci = 0; ci < other.m_CommandCount; ++ci) {
        ForgeDrawCmd cmd = other.m_Commands[ci];
        cmd.elemOffset += dstIdxBase;
        cmd.baseVertex += dstVertBase;
        cmd.clipBase += dstClipBase;
        if (cmd.reserved != 0) {
            const uint32_t srcCbIdx = static_cast<uint32_t>(cmd.reserved - 1u);
            if (srcCbIdx < other.m_CallbackCount && m_CallbackCount < FORGE_MAX_DRAW_CALLBACKS) {
                const uint32_t newCbIdx = m_CallbackCount++;
                m_Callbacks[newCbIdx] = other.m_Callbacks[srcCbIdx];
                cmd.reserved = static_cast<uint16_t>(newCbIdx + 1u);
            } else {
                continue;
            }
        }
        m_Commands[m_CommandCount++] = cmd;
    }

    m_VertexCount += other.m_VertexCount;
    m_IndexCount += other.m_IndexCount;
    m_ClipCount += other.m_ClipCount;
    (void)dstCbBase;
    return true;
}

void ForgeDrawList::AddTextGlyph(const ForgeVec2& min, const ForgeVec2& max, const ForgeVec2& uvMin, const ForgeVec2& uvMax, uint64_t fontAtlasHandle, uint32_t color) {
    AddSDFQuad(min, max, uvMin, uvMax, color, 0,
               ForgePackShape(0.0f, 0.0f, ForgeShapeType::TextGlyph, FORGE_CORNER_NONE),
               ForgeShapeType::TextGlyph, fontAtlasHandle);
}

ForgeDrawSlice ForgeDrawList::ReserveSlice(uint32_t vertexCount, uint32_t indexCount, uint64_t textureHandle) {
    ForgeDrawSlice slice{};
    if (vertexCount == 0 || indexCount == 0 || vertexCount > FORGE_MAX_BATCH_VERTICES) {
        return slice;
    }
    if (!EnsureSpace(vertexCount, indexCount, 1, 2)) {
        return slice;
    }

    ForgeVec4 currentClip = CurrentClipRect();
    uint32_t relClipIdx = 0;
    ForgeDrawCmd* cmd = GetOrAddCommand(textureHandle, ForgeShapeType::Rectangle, currentClip, vertexCount, &relClipIdx);
    if (!cmd) return slice;

    slice.vertices = m_Vertices + m_VertexCount;
    slice.indices = m_Indices + m_IndexCount;
    slice.baseVertex = cmd->baseVertex;
    slice.localStart = m_VertexCount - cmd->baseVertex;
    slice.vertexCount = vertexCount;
    slice.indexCount = indexCount;

    m_VertexCount += vertexCount;
    m_IndexCount += indexCount;
    cmd->elemCount += indexCount;
    return slice;
}

}
