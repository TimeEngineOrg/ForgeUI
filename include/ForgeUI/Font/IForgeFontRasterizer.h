#pragma once

#include "../Core/ForgeTypes.h"

namespace forge {

struct ForgeGlyphMetrics {
    uint32_t codepoint;
    float advanceX;
    float bearingX;
    float bearingY;
    float width;
    float height;
    float uvMinX;
    float uvMinY;
    float uvMaxX;
    float uvMaxY;
};

struct ForgeShapedGlyph {
    uint32_t codepoint = 0;
    float xOffset = 0.0f;
    float yOffset = 0.0f;
    float xAdvance = 0.0f;
    uint32_t cluster = 0;
};

// Optional text shaping hook (e.g. HarfBuzz for ligatures, RTL bidi, CJK).
// Core ForgeUI ships with zero external dependencies and uses UTF-8 decoding when null.
class IForgeTextShaper {
public:
    virtual ~IForgeTextShaper() {}
    virtual size_t ShapeUTF8(const char* utf8, size_t byteLen,
                             ForgeShapedGlyph* outGlyphs, size_t maxGlyphs) const = 0;
};

class IForgeFontRasterizer {
public:
    virtual ~IForgeFontRasterizer() {}

    virtual bool GetGlyphMetrics(uint32_t codepoint, ForgeGlyphMetrics* outMetrics) = 0;
    virtual float GetLineHeight() const = 0;
    virtual float GetAscent() const = 0;
    virtual float GetDescent() const = 0;
};

}
