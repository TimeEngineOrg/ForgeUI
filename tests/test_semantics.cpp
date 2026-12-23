#include "ForgeUI/Core/ForgeSemantics.h"
#include "ForgeUI/Core/ForgeContext.h"
#include "ForgeUI/Font/ForgeFont_MSDF.h"
#include <cstdio>
#include <functional>
#include <string>

extern void RegisterTest(const std::string& name, std::function<bool()> func);

using namespace forge;

static bool Test_Semantics_ZeroBytesDisabledAndEnabledTree() {
    ForgeContext ctx;
    // Disabled by default -> 0 bytes allocated, EmitNode is a no-op.
    if (ctx.IsSemanticsEnabled()) return false;
    if (ctx.GetSemantics().AllocatedBytes() != 0) return false;

    const ForgeID winId = HashString("MainWin");
    const ForgeID btnId = HashString("SaveBtn");
    ctx.GetSemantics().EmitNode(btnId, winId, ForgeSemanticRole::Button, { 10, 20, 100, 30 }, "Save");
    if (ctx.GetSemantics().NodeCount() != 0) return false;

    // Enable -> allocates flat buffer and captures nodes.
    ctx.EnableSemantics(true);
    if (!ctx.IsSemanticsEnabled() || ctx.GetSemantics().AllocatedBytes() == 0) return false;

    ctx.BeginFrame();
    ctx.GetSemantics().EmitNode(winId, FORGE_INVALID_ID, ForgeSemanticRole::Window, { 0, 0, 800, 600 }, "Inspector");
    ctx.GetSemantics().EmitNode(btnId, winId, ForgeSemanticRole::Button, { 10, 20, 100, 30 }, "Save",
                                ForgeSemanticState::Focused | ForgeSemanticState::Hovered);

    if (ctx.GetSemantics().NodeCount() != 2) return false;
    const ForgeSemanticNode* nodes = ctx.GetSemantics().Nodes();
    if (nodes[0].role != ForgeSemanticRole::Window || ctx.GetSemantics().GetNodeLabel(nodes[0]) != "Inspector") return false;
    if (nodes[1].parentId != winId || ctx.GetSemantics().GetNodeLabel(nodes[1]) != "Save") return false;
    if ((nodes[1].stateFlags & static_cast<uint8_t>(ForgeSemanticState::Focused)) == 0) return false;

    // Disabling frees buffers cleanly back to 0 bytes.
    ctx.EnableSemantics(false);
    if (ctx.GetSemantics().AllocatedBytes() != 0) return false;
    return true;
}

static bool Test_Font_DynamicLRUGlyphCacheAndUTF8() {
    ForgeArena arena(64 * 1024);
    ForgeFont_MSDF font;
    font.Initialize(&arena, 1);

    // Insert Unicode glyph U+00E9 ('é') and U+4E2D ('中')
    ForgeGlyphMetrics gmE{};
    gmE.codepoint = 0x00E9u;
    gmE.advanceX = 9.0f;
    gmE.width = 8.0f;
    gmE.height = 12.0f;
    if (!font.InsertDynamicGlyph(0x00E9u, gmE)) return false;

    ForgeGlyphMetrics gmCJK{};
    gmCJK.codepoint = 0x4E2Du;
    gmCJK.advanceX = 16.0f;
    gmCJK.width = 14.0f;
    gmCJK.height = 14.0f;
    if (!font.InsertDynamicGlyph(0x4E2Du, gmCJK)) return false;

    ForgeGlyphMetrics out{};
    if (!font.GetGlyphMetrics(0x00E9u, &out) || out.advanceX != 9.0f) return false;
    if (!font.GetGlyphMetrics(0x4E2Du, &out) || out.advanceX != 16.0f) return false;

    // UTF-8 string "A\xC3\xA9\xE4\xB8\xAD" ("Aé中") must measure all 3 codepoints!
    const char utf8Sample[] = "A\xC3\xA9\xE4\xB8\xAD";
    ForgeVec2 sz = font.MeasureText(utf8Sample, 16.0f);
    if (sz.x <= 20.0f) return false;

    // Fill beyond FORGE_DYNAMIC_GLYPH_CACHE_SIZE to verify LRU eviction works with 0 crashes.
    for (uint32_t cp = 0x0100u; cp < 0x0100u + static_cast<uint32_t>(ForgeFont_MSDF::FORGE_DYNAMIC_GLYPH_CACHE_SIZE) + 64u; ++cp) {
        ForgeGlyphMetrics m{};
        m.codepoint = cp;
        m.advanceX = 10.0f;
        if (!font.InsertDynamicGlyph(cp, m)) return false;
    }
    if (font.GetDynamicGlyphCount() != ForgeFont_MSDF::FORGE_DYNAMIC_GLYPH_CACHE_SIZE) return false;
    return true;
}

void RegisterSemanticsTests() {
    RegisterTest("Semantics_ZeroBytesDisabledAndEnabledTree", Test_Semantics_ZeroBytesDisabledAndEnabledTree);
    RegisterTest("Font_DynamicLRUGlyphCacheAndUTF8", Test_Font_DynamicLRUGlyphCacheAndUTF8);
}
