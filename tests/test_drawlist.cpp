#include "ForgeUI/Render/ForgeDrawList.h"
#include "ForgeUI/Core/ForgeContext.h"
#include <string>
#include <functional>
#include <cstring>

extern void RegisterTest(const std::string& name, std::function<bool()> func);
#define FORGE_TEST(name) \
    bool Test_##name(); \
    struct Register_##name { \
        Register_##name() { RegisterTest(#name, Test_##name); } \
    } g_register_##name; \
    bool Test_##name()

FORGE_TEST(DrawList_BatchConsolidation) {
    static_assert(sizeof(forge::ForgeDrawVertex) == 32, "Vertex must be 32 bytes");

    forge::ForgeDrawList drawList;
    drawList.InitializeOwned(1024, 2048, 64, 128);

    drawList.AddRect(forge::ForgeVec2(0, 0), forge::ForgeVec2(100, 100), 0xFFFFFFFF);
    drawList.AddRect(forge::ForgeVec2(100, 0), forge::ForgeVec2(200, 100), 0xFF0000FF);
    drawList.AddRect(forge::ForgeVec2(200, 0), forge::ForgeVec2(300, 100), 0x00FF00FF);

    if (drawList.GetVertexCount() != 12) return false;
    if (drawList.GetIndexCount() != 18) return false;
    if (drawList.GetCommandCount() != 1) return false;

    const forge::ForgeDrawCmd* cmd = drawList.GetCommands();
    if (cmd[0].elemCount != 18) return false;
    if (cmd[0].elemOffset != 0) return false;
    if (cmd[0].pipeline != forge::ForgePipelineType::Unified) return false;

    // Circle AND text glyphs consolidate into the exact same Unified draw command
    drawList.AddCircle(forge::ForgeVec2(50, 50), 25.0f, 0xFFFFFFFF);
    drawList.AddTextGlyph(forge::ForgeVec2(10, 10), forge::ForgeVec2(20, 20), forge::ForgeVec2(0, 0), forge::ForgeVec2(0.1f, 0.1f), 42, 0xFFFFFFFF);
    if (drawList.GetCommandCount() != 1) return false;
    if (cmd[0].elemCount != 30) return false;
    if (cmd[0].textureHandle != 42) return false;

    return true;
}

FORGE_TEST(DrawList_ClippingStack) {
    forge::ForgeDrawList drawList;
    drawList.InitializeOwned(1024, 2048, 64, 128);

    drawList.PushClipRect(forge::ForgeVec4(10, 10, 100, 100));
    drawList.AddRect(forge::ForgeVec2(0, 0), forge::ForgeVec2(50, 50), 0xFFFFFFFF);

    const forge::ForgeDrawVertex* verts = drawList.GetVertices();
    const forge::ForgeDrawCmd* cmd = drawList.GetCommands();
    const forge::ForgeVec4 c0 = drawList.GetClipRect(cmd[0].clipBase + verts[0].clipIndex);
    if (c0.x != 10.0f || c0.y != 10.0f || c0.z != 100.0f || c0.w != 100.0f) return false;

    drawList.PushClipRect(forge::ForgeVec4(20, 20, 80, 80));
    drawList.AddRect(forge::ForgeVec2(0, 0), forge::ForgeVec2(50, 50), 0xFFFFFFFF);

    verts = drawList.GetVertices();
    const forge::ForgeVec4 c1 = drawList.GetClipRect(cmd[0].clipBase + verts[4].clipIndex);
    if (c1.x != 20.0f || c1.y != 20.0f || c1.z != 80.0f || c1.w != 80.0f) return false;

    // Both clipped rects still share a single Unified draw command via the clip UBO table
    if (drawList.GetCommandCount() != 1) return false;

    drawList.PopClipRect();
    if (drawList.CurrentClipRect().x != 10.0f) return false;
    drawList.PopClipRect();

    return true;
}

FORGE_TEST(DrawList_ClipStackOverflowProtection) {
    forge::ForgeArena arena(1024 * 1024);
    forge::ForgeDrawList drawList;
    drawList.Initialize(&arena, 1024, 2048, 64);

    for (size_t i = 0; i < 50; ++i) {
        drawList.PushClipRect(forge::ForgeVec4(0.0f, 0.0f, 100.0f, 100.0f));
    }

    for (size_t i = 0; i < 60; ++i) {
        drawList.PopClipRect();
    }

    return true;
}

FORGE_TEST(DrawList_PrimitivesAndEncoding) {
    forge::ForgeDrawList drawList;
    drawList.InitializeOwned(64, 96, 8, 16);

    drawList.AddRoundedRectEx(forge::ForgeVec2(0, 0), forge::ForgeVec2(100, 40), 6.0f, forge::FORGE_CORNER_TOP, 0xFF112233);
    drawList.AddQuadFilled(forge::ForgeVec2(0, 0), forge::ForgeVec2(10, 5), forge::ForgeVec2(5, 15), forge::ForgeVec2(-5, 10), 0xFFFFFFFF);
    drawList.AddLine(forge::ForgeVec2(10, 10), forge::ForgeVec2(50, 30), 2.0f, 0xFFFFFFFF);
    drawList.AddBorder(forge::ForgeVec2(0, 0), forge::ForgeVec2(100, 40), 6.0f, 1.5f, 0xFFFFFFFF);

    if (drawList.GetVertexCount() != 16) return false;
    if (drawList.GetIndexCount() != 24) return false;
    if (drawList.GetCommandCount() != 1) return false;

    const auto* v = drawList.GetVertices();
    // Verify shapeType & cornerMask packing
    if (((v[0].shapePacked >> 16) & 0xFu) != static_cast<uint32_t>(forge::ForgeShapeType::RoundedRect)) return false;
    if (((v[0].shapePacked >> 20) & 0xFu) != forge::FORGE_CORNER_TOP) return false;
    if (((v[4].shapePacked >> 16) & 0xFu) != static_cast<uint32_t>(forge::ForgeShapeType::Rectangle)) return false;
    if (((v[8].shapePacked >> 16) & 0xFu) != static_cast<uint32_t>(forge::ForgeShapeType::RoundedRect)) return false;
    if (((v[12].shapePacked >> 16) & 0xFu) != static_cast<uint32_t>(forge::ForgeShapeType::BorderOnly)) return false;

    return true;
}

FORGE_TEST(DrawList_Uint16ChunkSplitting) {
    forge::ForgeDrawList drawList;
    drawList.InitializeOwned(4096, 6144, 8, 128);

    // 20,000 quads = 80,000 vertices > FORGE_MAX_BATCH_VERTICES (65,532)
    for (uint32_t i = 0; i < 20000; ++i) {
        drawList.AddRect(forge::ForgeVec2(0, 0), forge::ForgeVec2(10, 10), 0xFFFFFFFF);
    }

    if (drawList.GetVertexCount() != 80000) return false;
    if (drawList.GetIndexCount() != 120000) return false;
    if (drawList.GetCommandCount() < 2) return false;

    const auto* cmds = drawList.GetCommands();
    if (cmds[0].baseVertex != 0) return false;
    if (cmds[1].baseVertex != forge::FORGE_MAX_BATCH_VERTICES) return false;
    return true;
}

FORGE_TEST(DrawList_ReserveSliceAndArenaIsolation) {
    forge::ForgeContext ctx;
    forge::SetCurrentContext(&ctx);

    ctx.BeginFrame();
    auto& dl = ctx.GetDrawList();
    forge::ForgeDrawSlice slice = dl.ReserveSlice(4, 6, 0);
    if (!slice.vertices || !slice.indices) return false;
    slice.vertices[0] = { forge::ForgeVec2(12.0f, 34.0f), forge::ForgeVec2(0, 0), 0xDEADBEEFu, 0, 0, 0 };
    slice.indices[0] = static_cast<uint16_t>(slice.localStart);

    // Overwrite the entire frame arena and verify DrawList owned memory is completely untouched
    auto& arena = ctx.GetArena();
    void* mem = arena.Allocate(arena.Remaining(), 16);
    if (mem) {
        std::memset(mem, 0xAA, arena.Capacity() > 0 ? arena.Used() : 0);
    }
    if (dl.GetVertices()[0].pos.x != 12.0f || dl.GetVertices()[0].color != 0xDEADBEEFu) return false;

    // Verify ForgeStorage grows cleanly past 65,536 elements with uint32_t subtreeSize
    auto& storage = ctx.GetStorage();
    forge::ForgeElementConfig cfg{};
    cfg.layout.width = forge::ForgeDimension::Px(10.0f);
    cfg.layout.height = forge::ForgeDimension::Px(10.0f);
    ctx.Begin("BigRoot", cfg);
    for (uint32_t i = 0; i < 66000; ++i) {
        ctx.Element("BigItem", cfg);
    }
    ctx.End();
    if (storage.Count() != 66001) return false;
    if (storage.GetSubtreeSize(0) != 66001) return false;

    return true;
}

void RegisterDrawListTests() {
    RegisterTest("DrawList_BatchConsolidation", Test_DrawList_BatchConsolidation);
    RegisterTest("DrawList_ClippingStack", Test_DrawList_ClippingStack);
    RegisterTest("DrawList_ClipStackOverflowProtection", Test_DrawList_ClipStackOverflowProtection);
    RegisterTest("DrawList_PrimitivesAndEncoding", Test_DrawList_PrimitivesAndEncoding);
    RegisterTest("DrawList_Uint16ChunkSplitting", Test_DrawList_Uint16ChunkSplitting);
    RegisterTest("DrawList_ReserveSliceAndArenaIsolation", Test_DrawList_ReserveSliceAndArenaIsolation);
}
