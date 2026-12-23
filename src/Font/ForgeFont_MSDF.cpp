#include "ForgeUI/Font/ForgeFont_MSDF.h"
#include "ForgeUI/Font/ForgeDefaultFontData.h"
#include <cmath>
#include <cstring>

namespace forge {

ForgeAtlasAllocator::ForgeAtlasAllocator()
    : m_Arena(nullptr)
    , m_Nodes(nullptr)
    , m_NodeCount(0)
    , m_MaxNodes(0)
    , m_Width(0)
    , m_Height(0) {}

ForgeAtlasAllocator::~ForgeAtlasAllocator() {}

void ForgeAtlasAllocator::Initialize(ForgeArena* arena, uint32_t width, uint32_t height, uint32_t maxNodes) {
    m_Arena = arena;
    m_Width = width;
    m_Height = height;
    m_MaxNodes = maxNodes;
    m_Nodes = m_Arena ? static_cast<ForgeAtlasNode*>(m_Arena->Allocate(sizeof(ForgeAtlasNode) * m_MaxNodes, 16)) : nullptr;
    Reset();
}

void ForgeAtlasAllocator::Reset() {
    m_NodeCount = 1;
    if (m_Nodes) {
        m_Nodes[0].x = 0;
        m_Nodes[0].y = 0;
        m_Nodes[0].width = static_cast<int16_t>(m_Width);
    }
}

bool ForgeAtlasAllocator::Allocate(uint32_t width, uint32_t height, uint32_t* outX, uint32_t* outY) {
    if (!m_Nodes || !outX || !outY) return false;

    int bestHeight = static_cast<int>(m_Height);
    int bestIndex = -1;
    int bestWidth = static_cast<int>(m_Width);

    for (uint32_t i = 0; i < m_NodeCount; ++i) {
        int y = m_Nodes[i].y;
        if (m_Nodes[i].x + static_cast<int>(width) > static_cast<int>(m_Width)) {
            continue;
        }

        int maxBottom = y + static_cast<int>(height);
        if (maxBottom > static_cast<int>(m_Height)) {
            continue;
        }

        int shrinkWidth = 0;
        for (uint32_t j = i; j < m_NodeCount && shrinkWidth < static_cast<int>(width); ++j) {
            if (m_Nodes[j].y > y) {
                y = m_Nodes[j].y;
            }
            shrinkWidth += m_Nodes[j].width;
        }

        if (y + static_cast<int>(height) <= static_cast<int>(m_Height)) {
            if (y < bestHeight || (y == bestHeight && m_Nodes[i].width < bestWidth)) {
                bestHeight = y;
                bestIndex = static_cast<int>(i);
                bestWidth = m_Nodes[i].width;
            }
        }
    }

    if (bestIndex == -1) {
        return false;
    }

    *outX = static_cast<uint32_t>(m_Nodes[bestIndex].x);
    *outY = static_cast<uint32_t>(bestHeight);

    if (m_NodeCount >= m_MaxNodes) {
        return false;
    }

    ForgeAtlasNode newNode;
    newNode.x = static_cast<int16_t>(*outX);
    newNode.y = static_cast<int16_t>(bestHeight + height);
    newNode.width = static_cast<int16_t>(width);

    if (m_Nodes[bestIndex].width == static_cast<int16_t>(width)) {
        m_Nodes[bestIndex] = newNode;
    } else {
        m_Nodes[bestIndex].x = static_cast<int16_t>(*outX + width);
        m_Nodes[bestIndex].width = static_cast<int16_t>(m_Nodes[bestIndex].width - width);

        for (uint32_t i = m_NodeCount; i > static_cast<uint32_t>(bestIndex); --i) {
            m_Nodes[i] = m_Nodes[i - 1];
        }
        m_Nodes[bestIndex] = newNode;
        m_NodeCount++;
    }

    return true;
}

ForgeFont_MSDF::ForgeFont_MSDF()
    : m_Arena(nullptr)
    , m_AtlasTextureHandle(0)
    , m_LineHeight(kDefaultFontLineHeight)
    , m_Ascent(kDefaultFontAscent)
    , m_Descent(kDefaultFontDescent) {
    for (int i = 0; i < 128; ++i) {
        m_StaticGlyphLoaded[i] = false;
    }
}

ForgeFont_MSDF::~ForgeFont_MSDF() {}

void ForgeFont_MSDF::Initialize(ForgeArena* arena, uint64_t atlasTextureHandle) {
    m_Arena = arena;
    m_AtlasTextureHandle = atlasTextureHandle;
    m_LineHeight = kDefaultFontLineHeight;
    m_Ascent = kDefaultFontAscent;
    m_Descent = kDefaultFontDescent;

    m_AtlasAllocator.Initialize(m_Arena, kDefaultFontAtlasSize, kDefaultFontAtlasSize, 512);

    for (int c = 0; c < 128; ++c) {
        m_StaticGlyphs[c] = s_DefaultFontMetrics[c];
        m_StaticGlyphLoaded[c] = (c >= 32 && c < 127);
    }
}

void ForgeFont_MSDF::LoadCustomAtlasMetrics(const ForgeGlyphMetrics* glyphs128, const bool* loaded128,
                                            float lineHeight, float ascent, float descent, uint64_t atlasTextureHandle) {
    if (!glyphs128 || !loaded128) return;
    for (int c = 0; c < 128; ++c) {
        m_StaticGlyphs[c] = glyphs128[c];
        m_StaticGlyphLoaded[c] = loaded128[c];
    }
    m_LineHeight = lineHeight;
    m_Ascent = ascent;
    m_Descent = descent;
    m_AtlasTextureHandle = atlasTextureHandle;
}

namespace {

static inline uint32_t DecodeUTF8(const char*& ptr) noexcept {
    const unsigned char c0 = static_cast<unsigned char>(*ptr);
    if (c0 < 0x80u) {
        ptr += 1;
        return c0;
    }
    if ((c0 & 0xE0u) == 0xC0u && ptr[1]) {
        uint32_t cp = ((c0 & 0x1Fu) << 6) | (static_cast<unsigned char>(ptr[1]) & 0x3Fu);
        ptr += 2;
        return cp;
    }
    if ((c0 & 0xF0u) == 0xE0u && ptr[1] && ptr[2]) {
        uint32_t cp = ((c0 & 0x0Fu) << 12) |
                      ((static_cast<unsigned char>(ptr[1]) & 0x3Fu) << 6) |
                      (static_cast<unsigned char>(ptr[2]) & 0x3Fu);
        ptr += 3;
        return cp;
    }
    if ((c0 & 0xF8u) == 0xF0u && ptr[1] && ptr[2] && ptr[3]) {
        uint32_t cp = ((c0 & 0x07u) << 18) |
                      ((static_cast<unsigned char>(ptr[1]) & 0x3Fu) << 12) |
                      ((static_cast<unsigned char>(ptr[2]) & 0x3Fu) << 6) |
                      (static_cast<unsigned char>(ptr[3]) & 0x3Fu);
        ptr += 4;
        return cp;
    }
    ptr += 1;
    return c0;
}

} // namespace

bool ForgeFont_MSDF::InsertDynamicGlyph(uint32_t codepoint, const ForgeGlyphMetrics& metrics) noexcept {
    if (codepoint < 128) {
        m_StaticGlyphs[codepoint] = metrics;
        m_StaticGlyphLoaded[codepoint] = true;
        return true;
    }

    const size_t mask = FORGE_DYNAMIC_GLYPH_CACHE_SIZE - 1;
    size_t start = static_cast<size_t>(codepoint * 2654435761u) & mask;
    DynamicGlyphEntry* lru = &m_DynamicGlyphs[start];

    for (size_t probe = 0; probe < FORGE_DYNAMIC_GLYPH_CACHE_SIZE; ++probe) {
        DynamicGlyphEntry& e = m_DynamicGlyphs[(start + probe) & mask];
        if (!e.occupied) {
            e.codepoint = codepoint;
            e.metrics = metrics;
            e.lastUsed = ++m_LruClock;
            e.occupied = true;
            m_DynamicGlyphCount++;
            return true;
        }
        if (e.codepoint == codepoint) {
            e.metrics = metrics;
            e.lastUsed = ++m_LruClock;
            return true;
        }
        if (e.lastUsed < lru->lastUsed) {
            lru = &e;
        }
    }

    // Cache full: evict least-recently-used slot (zero heap allocations).
    lru->codepoint = codepoint;
    lru->metrics = metrics;
    lru->lastUsed = ++m_LruClock;
    lru->occupied = true;
    return true;
}

const ForgeGlyphMetrics* ForgeFont_MSDF::FindDynamicGlyph(uint32_t codepoint) const noexcept {
    if (codepoint < 128) {
        return m_StaticGlyphLoaded[codepoint] ? &m_StaticGlyphs[codepoint] : nullptr;
    }
    const size_t mask = FORGE_DYNAMIC_GLYPH_CACHE_SIZE - 1;
    size_t start = static_cast<size_t>(codepoint * 2654435761u) & mask;
    for (size_t probe = 0; probe < FORGE_DYNAMIC_GLYPH_CACHE_SIZE; ++probe) {
        DynamicGlyphEntry& e = m_DynamicGlyphs[(start + probe) & mask];
        if (!e.occupied) return nullptr;
        if (e.codepoint == codepoint) {
            e.lastUsed = ++m_LruClock;
            return &e.metrics;
        }
    }
    return nullptr;
}

void ForgeFont_MSDF::ClearDynamicGlyphs() noexcept {
    for (size_t i = 0; i < FORGE_DYNAMIC_GLYPH_CACHE_SIZE; ++i) {
        m_DynamicGlyphs[i] = {};
    }
    m_DynamicGlyphCount = 0;
    m_LruClock = 0;
}

bool ForgeFont_MSDF::GetGlyphMetrics(uint32_t codepoint, ForgeGlyphMetrics* outMetrics) {
    if (!outMetrics) return false;
    if (codepoint < 128 && m_StaticGlyphLoaded[codepoint]) {
        *outMetrics = m_StaticGlyphs[codepoint];
        return true;
    }
    const ForgeGlyphMetrics* dyn = FindDynamicGlyph(codepoint);
    if (dyn) {
        *outMetrics = *dyn;
        return true;
    }
    return false;
}

ForgeVec2 ForgeFont_MSDF::MeasureText(const char* text, float fontSize) const {
    if (!text) {
        return ForgeVec2(0.0f, 0.0f);
    }

    const float scale = fontSize / kDefaultFontBaseEm;
    const float lineStep = m_LineHeight * scale;
    float currentLineWidth = 0.0f;
    float maxLineWidth = 0.0f;
    float totalHeight = lineStep;

    const char* ptr = text;
    while (*ptr) {
        if (*ptr == '\n') {
            if (currentLineWidth > maxLineWidth) {
                maxLineWidth = currentLineWidth;
            }
            currentLineWidth = 0.0f;
            totalHeight += lineStep;
            ptr++;
            continue;
        }

        uint32_t cp = DecodeUTF8(ptr);
        const ForgeGlyphMetrics* gm = (cp < 128 && m_StaticGlyphLoaded[cp])
                                      ? &m_StaticGlyphs[cp]
                                      : FindDynamicGlyph(cp);
        if (gm) {
            currentLineWidth += gm->advanceX * scale;
        } else {
            currentLineWidth += 7.0f * scale;
        }
    }

    if (currentLineWidth > maxLineWidth) {
        maxLineWidth = currentLineWidth;
    }

    return ForgeVec2(maxLineWidth, totalHeight);
}

float ForgeFont_MSDF::GetCapCenterOffset(float fontSize) const noexcept {
    const float scale = fontSize / kDefaultFontBaseEm;
    // Visually center on uppercase cap height rather than full lineHeight (which skews upward from descender space).
    float capH = m_Ascent * 0.74f;
    if (m_StaticGlyphLoaded['H'] && m_StaticGlyphs['H'].bearingY > 0.0f) {
        const float sdfPad = m_IsMSDF ? (m_PxRange * (kDefaultFontBaseEm / 32.0f) * 0.5f) : 0.0f;
        const float inkedTop = m_StaticGlyphs['H'].bearingY - sdfPad;
        if (inkedTop > 0.0f && inkedTop <= m_Ascent) {
            capH = inkedTop;
        }
    }
    return (m_Ascent - capH * 0.5f) * scale;
}

void ForgeFont_MSDF::AppendTextToDrawList(ForgeDrawList* drawList, const char* text, const ForgeVec2& pos, float fontSize, uint32_t color) const {
    if (!drawList || !text) {
        return;
    }

    const float scale = fontSize / kDefaultFontBaseEm;
    const float lineStep = m_LineHeight * scale;
    const float baseOriginX = std::round(pos.x);
    float curX = baseOriginX;
    float curY = std::round(pos.y);

    const char* ptr = text;
    while (*ptr) {
        if (*ptr == '\n') {
            curX = baseOriginX;
            curY = std::round(curY + lineStep);
            ptr++;
            continue;
        }

        uint32_t cp = DecodeUTF8(ptr);
        const ForgeGlyphMetrics* gm = (cp < 128 && m_StaticGlyphLoaded[cp])
                                      ? &m_StaticGlyphs[cp]
                                      : FindDynamicGlyph(cp);
        if (gm) {
            const ForgeGlyphMetrics& m = *gm;
            if (cp != ' ' && m.width > 0.0f && m.height > 0.0f) {
                ForgeVec2 minPos(curX + m.bearingX * scale, curY + (m_Ascent - m.bearingY) * scale);
                ForgeVec2 maxPos(minPos.x + m.width * scale, minPos.y + m.height * scale);
                ForgeVec2 uvMin(m.uvMinX, m.uvMinY);
                ForgeVec2 uvMax(m.uvMaxX, m.uvMaxY);
                drawList->AddTextGlyph(minPos, maxPos, uvMin, uvMax, m_AtlasTextureHandle, color);
            }
            curX += m.advanceX * scale;
        } else {
            curX += 7.0f * scale;
        }
    }
}

}
