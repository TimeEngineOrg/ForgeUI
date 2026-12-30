#pragma once

#include "../Core/ForgeTypes.h"
#include "../Core/ForgeArena.h"
#include <cstdint>

namespace forge {

enum class ForgePipelineType : uint8_t {
    SDF_Shapes = 0,
    Radial_SDF = 1,
    Textured_Quad = 2,
    MSDF_Text = 3,
    Count
};

enum class ForgeShapeType : uint8_t {
    Rectangle = 0,
    RoundedRect = 1,
    Circle = 2,
    BorderOnly = 3,
    DropShadow = 4,
    TextGlyph = 5,
    TexturedQuad = 6,
    RoundedRectWithBorder = 7,
    RadialMask = 8
};

inline constexpr uint8_t FORGE_CORNER_NONE   = 0;
inline constexpr uint8_t FORGE_CORNER_TL     = 1 << 0;
inline constexpr uint8_t FORGE_CORNER_TR     = 1 << 1;
inline constexpr uint8_t FORGE_CORNER_BR     = 1 << 2;
inline constexpr uint8_t FORGE_CORNER_BL     = 1 << 3;
inline constexpr uint8_t FORGE_CORNER_TOP    = FORGE_CORNER_TL | FORGE_CORNER_TR;
inline constexpr uint8_t FORGE_CORNER_BOTTOM = FORGE_CORNER_BL | FORGE_CORNER_BR;
inline constexpr uint8_t FORGE_CORNER_LEFT   = FORGE_CORNER_TL | FORGE_CORNER_BL;
inline constexpr uint8_t FORGE_CORNER_RIGHT  = FORGE_CORNER_TR | FORGE_CORNER_BR;
inline constexpr uint8_t FORGE_CORNER_ALL    = FORGE_CORNER_TL | FORGE_CORNER_TR | FORGE_CORNER_BR | FORGE_CORNER_BL;

inline constexpr uint32_t FORGE_MAX_CLIP_RECTS_PER_BATCH = 128;
inline constexpr uint32_t FORGE_MAX_BATCH_VERTICES = 65532;

// Compact 32-byte vertex: exactly 2 vertices per 64-byte CPU cache line.
struct alignas(16) ForgeDrawVertex {
    ForgeVec2 pos;        // 8 B: screen x, y
    ForgeVec2 uv;         // 8 B: atlas UV (text/image) OR pixel-space local coords (SDF)
    uint32_t color;       // 4 B: packed RGBA8 (R in byte 0, A in byte 3)
    uint32_t halfSizeQ;   // 4 B: packed uint16 halfW, halfH in Q14.2 (0..16383.75 px, 0.25 px step)
    uint32_t shapePacked; // 4 B: 0..7 radius (0.5px), 8..15 border/blur (0.5px), 16..19 shapeType, 20..23 cornerMask, 24..31 flags
    uint32_t clipIndex;   // 4 B: relative index into batch clip-rect UBO (0 = unclipped)
};

static_assert(sizeof(ForgeDrawVertex) == 32, "ForgeDrawVertex must remain 32 bytes");

inline uint32_t ForgePackHalfSize(float halfW, float halfH) noexcept {
    auto quant = [](float v) noexcept -> uint32_t {
        if (v <= 0.0f) return 0u;
        float q = v * 4.0f + 0.5f;
        if (q > 65535.0f) return 65535u;
        return static_cast<uint32_t>(q);
    };
    return quant(halfW) | (quant(halfH) << 16);
}

inline uint32_t ForgePackShape(float radius, float borderOrBlur, ForgeShapeType shapeType, uint8_t cornerMask = FORGE_CORNER_ALL, uint8_t flags = 0) noexcept {
    auto quantHalf = [](float v) noexcept -> uint32_t {
        if (v <= 0.0f) return 0u;
        float q = v * 2.0f + 0.5f;
        if (q > 255.0f) return 255u;
        return static_cast<uint32_t>(q);
    };
    return quantHalf(radius)
         | (quantHalf(borderOrBlur) << 8)
         | ((static_cast<uint32_t>(shapeType) & 0xFu) << 16)
         | ((static_cast<uint32_t>(cornerMask) & 0xFu) << 20)
         | (static_cast<uint32_t>(flags) << 24);
}

inline uint32_t ForgePackBorderColorToClip(uint32_t clipIndex, uint32_t borderRGBA) noexcept {
    return (clipIndex & 0x7Fu) | ((borderRGBA & 0x00FFFFFFu) << 7);
}

inline uint32_t ForgePackShapeWithBorder(float radius, float borderWidth, uint8_t cornerMask, uint32_t borderRGBA) noexcept {
    uint8_t borderA = static_cast<uint8_t>((borderRGBA >> 24) & 0xFFu);
    return ForgePackShape(radius, borderWidth, ForgeShapeType::RoundedRectWithBorder, cornerMask, borderA);
}

inline uint32_t ForgePackRadialMask(float progress, float innerRadiusFrac, float startAngleRad, bool clockwise = true, bool invert = false) noexcept {
    auto quantNorm = [](float v) noexcept -> uint32_t {
        if (v <= 0.0f) return 0u;
        if (v >= 1.0f) return 255u;
        return static_cast<uint32_t>(v * 255.0f + 0.5f);
    };
    constexpr float kTwoPi = 6.28318530717958647692f;
    float wrapped = std::fmod(startAngleRad, kTwoPi);
    if (wrapped < 0.0f) wrapped += kTwoPi;
    uint32_t angleQ = quantNorm(wrapped / kTwoPi);
    uint8_t flags = static_cast<uint8_t>((clockwise ? 1u : 0u) | (invert ? 2u : 0u));
    return quantNorm(progress)
         | (quantNorm(innerRadiusFrac) << 8)
         | ((static_cast<uint32_t>(ForgeShapeType::RadialMask) & 0xFu) << 16)
         | ((static_cast<uint32_t>(flags) & 0xFu) << 20)
         | (angleQ << 24);
}

struct ForgeDrawCmd;
class ForgeDrawList;
using ForgeDrawCallbackFn = void(*)(const ForgeDrawList* drawList, const ForgeDrawCmd* cmd, void* userData);

struct ForgeDrawCallbackEntry {
    ForgeDrawCallbackFn fn = nullptr;
    void* userData = nullptr;
};

struct ForgeDrawListCursor {
    uint32_t vertexCount = 0;
    uint32_t indexCount = 0;
    uint32_t commandCount = 0;
    uint32_t clipCount = 0;
    uint32_t callbackCount = 0;
};

inline constexpr uint32_t FORGE_MAX_DRAW_CALLBACKS = 32;

struct ForgeDrawCmd {
    ForgePipelineType pipeline = ForgePipelineType::SDF_Shapes;
    uint8_t shapeType = 0;
    uint16_t reserved = 0;
    uint64_t textureHandle = 0;
    uint32_t elemOffset = 0;
    uint32_t elemCount = 0;
    uint32_t baseVertex = 0;
    uint32_t clipBase = 0;
    uint32_t clipCount = 1;
    ForgeVec4 clipRect{};
};

struct ForgeDrawSlice {
    ForgeDrawVertex* vertices = nullptr;
    uint16_t* indices = nullptr;
    uint32_t baseVertex = 0;   // Base vertex of the owning draw command
    uint32_t localStart = 0;   // First vertex index relative to baseVertex
    uint32_t vertexCount = 0;
    uint32_t indexCount = 0;
};

class ForgeDrawList {
public:
    ForgeDrawList();
    ~ForgeDrawList();

    ForgeDrawList(const ForgeDrawList&) = delete;
    ForgeDrawList& operator=(const ForgeDrawList&) = delete;
    ForgeDrawList(ForgeDrawList&& other) noexcept;
    ForgeDrawList& operator=(ForgeDrawList&& other) noexcept;

    // Owning growable initialization (safe across arena resets).
    void InitializeOwned(uint32_t initialVertices = 1024, uint32_t initialIndices = 1536, uint32_t initialCommands = 32, uint32_t initialClips = 64);

    void Reset();
    bool Reserve(uint32_t maxVertices, uint32_t maxIndices, uint32_t maxCommands = 0, uint32_t maxClips = 0);
    void Finalize() const noexcept;

    void PushClipRect(const ForgeVec4& clipRect);
    void PopClipRect();
    ForgeVec4 CurrentClipRect() const;
    const ForgeVec4& GetClipRect(uint32_t index) const;
    const ForgeVec4* GetClipRects() const { return m_ClipRects; }
    uint32_t GetClipRectCount() const { return m_ClipCount; }

    void AddRect(const ForgeVec2& min, const ForgeVec2& max, uint32_t color);
    void AddRoundedRect(const ForgeVec2& min, const ForgeVec2& max, float cornerRadius, uint32_t color);
    void AddRoundedRectEx(const ForgeVec2& min, const ForgeVec2& max, float cornerRadius, uint8_t cornerMask, uint32_t color);
    void AddRoundedRectGradient(const ForgeVec2& min, const ForgeVec2& max, float cornerRadius, uint32_t colTop, uint32_t colBottom, uint8_t cornerMask = FORGE_CORNER_ALL);
    void AddRoundedRectWithBorder(const ForgeVec2& min, const ForgeVec2& max, float cornerRadius, uint32_t fillColor, float borderWidth, uint32_t borderColor, uint8_t cornerMask = FORGE_CORNER_ALL);
    void AddRoundedRectWithBorderGradient(const ForgeVec2& min, const ForgeVec2& max, float cornerRadius, uint32_t fillTop, uint32_t fillBottom, float borderWidth, uint32_t borderTop, uint32_t borderBottom, uint8_t cornerMask = FORGE_CORNER_ALL);
    void AddBorder(const ForgeVec2& min, const ForgeVec2& max, float cornerRadius, float borderWidth, uint32_t borderColor, uint8_t cornerMask = FORGE_CORNER_ALL);
    void AddBorderGradient(const ForgeVec2& min, const ForgeVec2& max, float cornerRadius, float borderWidth, uint32_t colTop, uint32_t colBottom, uint8_t cornerMask = FORGE_CORNER_ALL);
    void AddCircle(const ForgeVec2& center, float radius, uint32_t color);
    void AddRadialGauge(const ForgeVec2& center, float outerRadius, float innerRadius, float progress, uint32_t color,
                        float startAngleRad = -1.57079632679f, bool clockwise = true, bool invert = false);
    void AddShadow(const ForgeVec2& min, const ForgeVec2& max, float cornerRadius, float shadowBlur, uint32_t shadowColor);
    void AddQuadFilled(const ForgeVec2& p0, const ForgeVec2& p1, const ForgeVec2& p2, const ForgeVec2& p3, uint32_t color);
    void AddLine(const ForgeVec2& a, const ForgeVec2& b, float thickness, uint32_t color);

    void AddTexturedQuad(const ForgeVec2& min, const ForgeVec2& max, const ForgeVec2& uvMin, const ForgeVec2& uvMax, uint64_t textureHandle, uint32_t tintColor = 0xFFFFFFFF);
    void AddNineSlice(const ForgeVec2& min, const ForgeVec2& max, const ForgeVec4& borderPx,
                      const ForgeVec2& uvMin, const ForgeVec2& uvMax, const ForgeVec4& borderUV,
                      uint64_t textureHandle, uint32_t tintColor = 0xFFFFFFFF);
    void AddTextGlyph(const ForgeVec2& min, const ForgeVec2& max, const ForgeVec2& uvMin, const ForgeVec2& uvMax, uint64_t fontAtlasHandle, uint32_t color);

    bool AddCallback(ForgeDrawCallbackFn fn, void* userData = nullptr);
    bool InvokeCallback(const ForgeDrawCmd& cmd) const noexcept;
    uint32_t GetCallbackCount() const noexcept { return m_CallbackCount; }

    ForgeDrawListCursor CaptureCursor() const noexcept;
    bool AppendCachedSlice(const ForgeDrawVertex* verts, uint32_t vertCount,
                           const uint16_t* indices, uint32_t idxCount,
                           const ForgeVec4* clips, uint32_t clipCount,
                           uint64_t textureHandle = 0,
                           ForgeShapeType shapeType = ForgeShapeType::Rectangle,
                           float offsetX = 0.0f,
                           float offsetY = 0.0f) noexcept;
    bool MergeFrom(const ForgeDrawList& other) noexcept;

    // Reserve a non-overlapping slice within a single uint16_t baseVertex command chunk (<= 65532 vertices).
    ForgeDrawSlice ReserveSlice(uint32_t vertexCount, uint32_t indexCount, uint64_t textureHandle = 0);

    const ForgeDrawVertex* GetVertices() const { return m_Vertices; }
    const uint16_t* GetIndices() const { Finalize(); return m_Indices; }
    const ForgeDrawCmd* GetCommands() const { Finalize(); return m_Commands; }

    uint32_t GetVertexCount() const { return m_VertexCount; }
    void OffsetVertexPositions(uint32_t startVert, uint32_t endVert, float dx, float dy) noexcept {
        if (!m_Vertices || (dx == 0.0f && dy == 0.0f)) return;
        const uint32_t clampedEnd = std::min(endVert, m_VertexCount);
        for (uint32_t i = startVert; i < clampedEnd; ++i) {
            m_Vertices[i].pos.x += dx;
            m_Vertices[i].pos.y += dy;
        }
    }
    void PatchRoundedBoxHeight(uint32_t startVert, uint32_t endVert, float deltaH) noexcept {
        if (!m_Vertices || std::fabs(deltaH) < 0.001f) return;
        const uint32_t clampedEnd = std::min(endVert, m_VertexCount);
        const float deltaHalfH = deltaH * 0.5f;
        for (uint32_t i = startVert; i < clampedEnd; ++i) {
            ForgeDrawVertex& v = m_Vertices[i];
            const uint32_t hwQ = v.halfSizeQ & 0xFFFFu;
            const float hh = static_cast<float>(v.halfSizeQ >> 16) * 0.25f;
            const float newHH = std::max(0.0f, hh + deltaHalfH);
            const uint32_t newHhq = static_cast<uint32_t>(std::min(65535.0f, newHH * 4.0f + 0.5f));
            v.halfSizeQ = hwQ | (newHhq << 16);
            if (v.uv.y < 0.0f) {
                v.uv.y -= deltaHalfH;
            } else {
                v.pos.y += deltaH;
                v.uv.y += deltaHalfH;
            }
        }
    }
    uint32_t GetIndexCount() const { Finalize(); return m_IndexCount; }
    uint32_t GetCommandCount() const { Finalize(); return m_CommandCount; }
    size_t GetAllocatedBytes() const noexcept;

    void SetGrowthCallback(void (*cb)(void*), void* userData) noexcept {
        m_GrowthCb = cb;
        m_GrowthUser = userData;
    }

private:
    static constexpr uint32_t FORGE_BUCKET_COUNT = static_cast<uint32_t>(ForgePipelineType::Count);
    static constexpr uint32_t FORGE_BUCKET_MAX_AABBS = 128;

    struct PipelineBucket {
        uint16_t* indices = nullptr;
        uint32_t indexCount = 0;
        uint32_t indexCap = 0;
        uint64_t textureHandle = 0;
        uint8_t shapeType = 0;
        ForgeVec4 clips[FORGE_MAX_CLIP_RECTS_PER_BATCH]{};
        uint32_t clipCount = 0;
        ForgeVec4 aabbs[FORGE_BUCKET_MAX_AABBS]{};
        uint32_t aabbCount = 0;
        ForgeVec4 unionAABB{0.0f, 0.0f, 0.0f, 0.0f};
        bool aabbOverflow = false;
    };

    void FreeOwned();
    bool EnsureSpace(uint32_t addVerts, uint32_t addIndices, uint32_t addCmds, uint32_t addClips) const;
    bool EnsureBucketIndexSpace(PipelineBucket& bucket, uint32_t addIndices);
    uint32_t GetOrAddBucketClip(PipelineBucket& bucket, const ForgeVec4& clipRect, bool* outNeedsFlush);
    bool BucketOverlapsHigher(uint32_t pipeIdx, const ForgeVec4& aabb) const noexcept;
    void RecordBucketAABB(PipelineBucket& bucket, const ForgeVec4& aabb) noexcept;
    void FlushBuckets() const noexcept;
    uint32_t GetOrAddClipIndex(ForgeDrawCmd* cmd, const ForgeVec4& clipRect, bool* outNeedsSplit) const;
    ForgeDrawCmd* GetOrAddCommand(uint64_t textureHandle, ForgeShapeType shapeType, const ForgeVec4& clipRect, uint32_t addVerts, uint32_t* outRelClipIdx);
    void AddSDFQuad(const ForgeVec2& min, const ForgeVec2& max, const ForgeVec2& uvMin, const ForgeVec2& uvMax,
                    uint32_t color, uint32_t halfSizeQ, uint32_t shapePacked, ForgeShapeType shapeType, uint64_t textureHandle);
    void AddSDFQuadGradient(const ForgeVec2& min, const ForgeVec2& max, const ForgeVec2& uvMin, const ForgeVec2& uvMax,
                            uint32_t colTL, uint32_t colTR, uint32_t colBR, uint32_t colBL,
                            uint32_t halfSizeQ, uint32_t shapePacked, ForgeShapeType shapeType, uint64_t textureHandle);

    ForgeArena* m_Arena;
    bool m_OwnsMemory;

    mutable ForgeDrawVertex* m_Vertices;
    mutable uint16_t* m_Indices;
    mutable ForgeDrawCmd* m_Commands;
    mutable ForgeVec4* m_ClipRects;

    uint32_t m_VertexCount;
    mutable uint32_t m_IndexCount;
    mutable uint32_t m_CommandCount;
    mutable uint32_t m_ClipCount;

    mutable uint32_t m_MaxVertices;
    mutable uint32_t m_MaxIndices;
    mutable uint32_t m_MaxCommands;
    mutable uint32_t m_MaxClips;

    ForgeVec4 m_ClipStack[32];
    uint32_t m_ClipStackDepth;

    ForgeDrawCallbackEntry m_Callbacks[FORGE_MAX_DRAW_CALLBACKS]{};
    uint32_t m_CallbackCount = 0;

    mutable PipelineBucket m_Buckets[FORGE_BUCKET_COUNT]{};
    mutable uint32_t m_EpochBaseVertex = 0;
    mutable bool m_BucketsDirty = false;

    void (*m_GrowthCb)(void*) = nullptr;
    void* m_GrowthUser = nullptr;
};

}
