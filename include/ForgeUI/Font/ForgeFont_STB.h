#pragma once

// Opt-in runtime TTF/OTF font loader backed by public-domain stb_truetype.h.
// ForgeUI uses its embedded OFL-1.1 Inter Regular RGB MSDF atlas by default (zero deps).
// To load a custom font at runtime, provide stb_truetype.h on your include path and:
//   #define STB_TRUETYPE_IMPLEMENTATION (in one .cpp file)
//   #include "ForgeUI/Font/ForgeFont_STB.h"

#include "ForgeFont_MSDF.h"
#include "ForgeDefaultFontData.h"
#include "../Render/IForgeBackend.h"
#include <cstdint>
#include <cstdio>
#include <vector>
#include <cmath>
#include <algorithm>

#ifdef STB_TRUETYPE_H_INCLUDED
#elif __has_include("stb_truetype.h")
#include "stb_truetype.h"
#endif

namespace forge {

#if defined(STB_TRUETYPE_H_INCLUDED) || defined(__STB_INCLUDE_STB_TRUETYPE_H__)

struct ForgeSTBFontLoadResult {
    bool success = false;
    uint64_t atlasTexture = 0;
    uint32_t atlasWidth = 0;
    uint32_t atlasHeight = 0;
};

// Rasterize ASCII [32..126] from TTF/OTF memory into an RGBA8 alpha atlas and install into ForgeFont_MSDF.
// Remember to call backend.SetTextMode(0) so the shader samples smooth alpha instead of MSDF.
inline ForgeSTBFontLoadResult LoadFontFromMemorySTB(ForgeFont_MSDF& targetFont,
                                                    IForgeBackend& backend,
                                                    const uint8_t* ttfBytes,
                                                    size_t ttfSize,
                                                    float pixelHeight = 16.0f,
                                                    uint32_t atlasSize = 512u) {
    ForgeSTBFontLoadResult res{};
    if (!ttfBytes || ttfSize == 0 || atlasSize == 0 || pixelHeight <= 0.0f) return res;

    stbtt_fontinfo info{};
    if (!stbtt_InitFont(&info, ttfBytes, stbtt_GetFontOffsetForIndex(ttfBytes, 0))) {
        return res;
    }

    std::vector<uint8_t> alphaAtlas(static_cast<size_t>(atlasSize) * atlasSize, 0);
    stbtt_bakedchar baked[96]{};
    int bakeRes = stbtt_BakeFontBitmap(ttfBytes, 0, pixelHeight, alphaAtlas.data(),
                                       static_cast<int>(atlasSize), static_cast<int>(atlasSize),
                                       32, 95, baked);
    if (bakeRes <= 0) return res;

    std::vector<uint8_t> rgba(static_cast<size_t>(atlasSize) * atlasSize * 4u, 255u);
    const size_t totalPx = static_cast<size_t>(atlasSize) * atlasSize;
    for (size_t i = 0; i < totalPx; ++i) {
        rgba[i * 4u + 3u] = alphaAtlas[i];
    }

    uint64_t tex = backend.CreateTexture(atlasSize, atlasSize, rgba.data(), true);
    if (!tex) return res;

    int ascent = 0, descent = 0, lineGap = 0;
    stbtt_GetFontVMetrics(&info, &ascent, &descent, &lineGap);
    const float pxScale = stbtt_ScaleForPixelHeight(&info, pixelHeight);
    const float normToBase = kDefaultFontBaseEm / pixelHeight;

    ForgeGlyphMetrics metrics[128]{};
    bool loaded[128]{};
    const float invAtlas = 1.0f / static_cast<float>(atlasSize);

    for (int cp = 32; cp < 127; ++cp) {
        const stbtt_bakedchar& b = baked[cp - 32];
        ForgeGlyphMetrics& m = metrics[cp];
        m.codepoint = static_cast<uint32_t>(cp);
        m.advanceX = b.xadvance * normToBase;
        m.bearingX = b.xoff * normToBase;
        m.bearingY = (-b.yoff) * normToBase;
        m.width = static_cast<float>(b.x1 - b.x0) * normToBase;
        m.height = static_cast<float>(b.y1 - b.y0) * normToBase;
        m.uvMinX = static_cast<float>(b.x0) * invAtlas;
        m.uvMinY = static_cast<float>(b.y0) * invAtlas;
        m.uvMaxX = static_cast<float>(b.x1) * invAtlas;
        m.uvMaxY = static_cast<float>(b.y1) * invAtlas;
        loaded[cp] = true;
    }

    const float lineH = (ascent - descent + lineGap) * pxScale * normToBase;
    const float asc = ascent * pxScale * normToBase;
    const float desc = (-descent) * pxScale * normToBase;

    targetFont.LoadCustomAtlasMetrics(metrics, loaded, lineH, asc, desc, tex);
    targetFont.SetIsMSDF(false, 0.0f);

    res.success = true;
    res.atlasTexture = tex;
    res.atlasWidth = atlasSize;
    res.atlasHeight = atlasSize;
    return res;
}

inline ForgeSTBFontLoadResult LoadFontFromFileSTB(ForgeFont_MSDF& targetFont,
                                                  IForgeBackend& backend,
                                                  const char* filePath,
                                                  float pixelHeight = 16.0f,
                                                  uint32_t atlasSize = 512u) {
    ForgeSTBFontLoadResult res{};
    if (!filePath) return res;
    FILE* f = std::fopen(filePath, "rb");
    if (!f) return res;
    std::fseek(f, 0, SEEK_END);
    long sz = std::ftell(f);
    std::fseek(f, 0, SEEK_SET);
    if (sz <= 0) {
        std::fclose(f);
        return res;
    }
    std::vector<uint8_t> buf(static_cast<size_t>(sz));
    size_t readBytes = std::fread(buf.data(), 1, static_cast<size_t>(sz), f);
    std::fclose(f);
    if (readBytes != static_cast<size_t>(sz)) return res;
    return LoadFontFromMemorySTB(targetFont, backend, buf.data(), buf.size(), pixelHeight, atlasSize);
}

#endif // STB_TRUETYPE_H_INCLUDED

}
