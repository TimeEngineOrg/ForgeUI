#pragma once

// Default embedded font: Inter Regular (SIL Open Font License 1.1)
// Baked offline as a 256x256 RGB MSDF atlas (pxRange = 4.0, 95 printable ASCII glyphs).

#include "IForgeFontRasterizer.h"
#include <cstdint>

namespace forge {

inline constexpr uint32_t kDefaultFontAtlasSize = 256u;
inline constexpr bool kDefaultFontIsMSDF = true;
inline constexpr float kDefaultFontPxRange = 4.00f;
inline constexpr float kDefaultFontBaseEm = 14.0f;
inline constexpr float kDefaultFontAscent = 13.5625f;
inline constexpr float kDefaultFontDescent = 3.3770f;
inline constexpr float kDefaultFontLineHeight = 18.0000f;

extern const ForgeGlyphMetrics s_DefaultFontMetrics[128];
void UnpackDefaultFontAtlas(uint8_t* outRGBA, uint32_t atlasSize);

}
