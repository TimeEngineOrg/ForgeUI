#include "ForgeUI/Render/ForgeDrawCache.h"
#include "ForgeUI/Core/ForgeContext.h"
#include "ForgeUI/Core/ForgeDirty.h"
#include "ForgeUI/Layout/ForgeLayoutEngine.h"
#include <string>
#include <functional>

extern void RegisterTest(const std::string& name, std::function<bool()> func);
#define FORGE_TEST(name) \
    bool Test_##name(); \
    struct Register_##name { \
        Register_##name() { RegisterTest(#name, Test_##name); } \
    } g_register_##name; \
    bool Test_##name()

FORGE_TEST(DrawCache_MissHitAndInvalidate) {
    forge::ForgeContext ctx;
    forge::SetCurrentContext(&ctx);
    ctx.SetRootDimensions(1280.0f, 720.0f);

    const forge::ForgeID regionId = forge::HashString("static_hud_card");
    int buildCount = 0;

    // Frame 1: MISS -> builds and caches.
    ctx.BeginFrame();
    if (forge::BeginCachedRegion(regionId, 100ULL, &ctx)) {
        ++buildCount;
        ctx.GetDrawList().AddRoundedRectWithBorder(forge::ForgeVec2(10, 10), forge::ForgeVec2(210, 70),
                                                   8.0f, 0xCC222222, 1.5f, 0xFF88AAFF);
        forge::EndCachedRegion(&ctx);
    }
    const uint32_t v1 = ctx.GetDrawList().GetVertexCount();
    const uint32_t i1 = ctx.GetDrawList().GetIndexCount();
    const uint32_t c1 = ctx.GetDrawList().GetCommandCount();
    ctx.EndFrame();

    if (buildCount != 1 || v1 == 0 || i1 == 0 || c1 != 1) return false;
    if (ctx.GetDrawCache().GetMissCount() != 1 || ctx.GetDrawCache().GetHitCount() != 0) return false;

    // Frame 2: HIT -> skips build, replays identical geometry in 1 draw call.
    ctx.BeginFrame();
    if (forge::BeginCachedRegion(regionId, 100ULL, &ctx)) {
        ++buildCount;
        forge::EndCachedRegion(&ctx);
    }
    if (buildCount != 1) return false;
    if (ctx.GetDrawList().GetVertexCount() != v1 || ctx.GetDrawList().GetIndexCount() != i1) return false;
    if (ctx.GetDrawList().GetCommandCount() != 1) return false;
    if (ctx.GetDrawCache().GetHitCount() != 1) return false;

    // Frame 3: contentHash change -> MISS -> rebuilds.
    ctx.BeginFrame();
    if (forge::BeginCachedRegion(regionId, 200ULL, &ctx)) {
        ++buildCount;
        ctx.GetDrawList().AddRect(forge::ForgeVec2(10, 10), forge::ForgeVec2(110, 40), 0xFFFFFFFF);
        forge::EndCachedRegion(&ctx);
    }
    if (buildCount != 2 || ctx.GetDrawList().GetVertexCount() != 4) return false;

    // Explicit invalidation triggers MISS.
    forge::InvalidateCachedRegion(regionId, &ctx);
    ctx.BeginFrame();
    if (forge::BeginCachedRegion(regionId, 200ULL, &ctx)) {
        ++buildCount;
        ctx.GetDrawList().AddRect(forge::ForgeVec2(10, 10), forge::ForgeVec2(110, 40), 0xFFFFFFFF);
        forge::EndCachedRegion(&ctx);
    }
    return buildCount == 3;
}

FORGE_TEST(DrawCache_SkipsCustomCallbacksAndRespectsResize) {
    forge::ForgeContext ctx;
    ctx.SetRootDimensions(800.0f, 600.0f);
    const forge::ForgeID regionId = forge::HashString("cb_region");
    auto noop = [](const forge::ForgeDrawList*, const forge::ForgeDrawCmd*, void*) {};

    int builds = 0;
    ctx.BeginFrame();
    if (forge::BeginCachedRegion(regionId, 1ULL, &ctx)) {
        ++builds;
        ctx.GetDrawList().AddCallback(noop, nullptr);
        forge::EndCachedRegion(&ctx);
    }
    ctx.BeginFrame();
    if (forge::BeginCachedRegion(regionId, 1ULL, &ctx)) {
        ++builds;
        ctx.GetDrawList().AddRect(forge::ForgeVec2(0, 0), forge::ForgeVec2(20, 20), 0xFFFFFFFF);
        forge::EndCachedRegion(&ctx);
    }
    if (builds != 2) return false;

    // Resize changes cache key -> rebuilds.
    ctx.SetRootDimensions(1024.0f, 768.0f);
    ctx.BeginFrame();
    if (forge::BeginCachedRegion(regionId, 1ULL, &ctx)) {
        ++builds;
        ctx.GetDrawList().AddRect(forge::ForgeVec2(0, 0), forge::ForgeVec2(20, 20), 0xFFFFFFFF);
        forge::EndCachedRegion(&ctx);
    }
    return builds == 3;
}

FORGE_TEST(Layout_IncrementalSkipsCleanSubtrees) {
    forge::ForgeStorage storage(16);
    forge::ForgeElementConfig rootCfg{};
    rootCfg.layout.width = forge::ForgeDimension::Px(400.0f);
    rootCfg.layout.height = forge::ForgeDimension::Px(300.0f);
    rootCfg.layout.direction = forge::ForgeFlexDirection::Column;

    storage.BeginElement(1, rootCfg);
    forge::ForgeElementConfig childCfg{};
    childCfg.layout.width = forge::ForgeDimension::Px(100.0f);
    childCfg.layout.height = forge::ForgeDimension::Px(50.0f);
    storage.BeginElement(2, childCfg);
    storage.EndElement();
    storage.BeginElement(3, childCfg);
    storage.EndElement();
    storage.EndElement();

    uint32_t first = forge::ForgeLayoutEngine::ComputeLayoutIncremental(storage, 400.0f, 300.0f);
    if (first != 3) return false;
    if (storage.GetY(2) != 50.0f) return false;

    // Second pass with nothing dirty should process 0 nodes.
    uint32_t second = forge::ForgeLayoutEngine::ComputeLayoutIncremental(storage, 400.0f, 300.0f);
    if (second != 0) return false;

    // Dirty only child 1 via BubbleUpDirty -> recomputes cleanly.
    storage.Layout().layouts[1].height = forge::ForgeDimension::Px(80.0f);
    forge::ForgeDirtySystem::BubbleUpDirty(storage, 1);
    uint32_t third = forge::ForgeLayoutEngine::ComputeLayoutIncremental(storage, 400.0f, 300.0f);
    if (third == 0) return false;
    return storage.GetY(2) == 80.0f;
}

FORGE_TEST(DrawCache_CachesRegionsWithManyCommands) {
    forge::ForgeContext ctx;
    ctx.SetRootDimensions(800.0f, 600.0f);
    const forge::ForgeID regionId = forge::HashString("many_cmds_region");

    auto build = [&ctx]() {
        // Overlapping rect + radial gauge forces a bucket flush each iteration -> many draw commands.
        for (int i = 0; i < 36; ++i) {
            ctx.GetDrawList().AddRect(forge::ForgeVec2(10, 10), forge::ForgeVec2(26, 26), 0xFFFFFFFFu);
            ctx.GetDrawList().AddRadialGauge(forge::ForgeVec2(18, 18), 6.0f, 3.0f, 0.5f, 0xFF00FF00u);
        }
    };

    int builds = 0;
    ctx.BeginFrame();
    if (forge::BeginCachedRegion(regionId, 42ULL, &ctx)) {
        ++builds;
        build();
        forge::EndCachedRegion(&ctx);
    }
    const uint32_t v1 = ctx.GetDrawList().GetVertexCount();
    const uint32_t i1 = ctx.GetDrawList().GetIndexCount();
    const uint32_t c1 = ctx.GetDrawList().GetCommandCount();
    ctx.EndFrame();
    if (builds != 1 || c1 <= FORGE_MAX_CACHED_CMDS_PER_REGION) return false;

    // Second frame: cache HIT replays the same geometry with zero rebuilds.
    ctx.BeginFrame();
    if (forge::BeginCachedRegion(regionId, 42ULL, &ctx)) {
        ++builds;
        forge::EndCachedRegion(&ctx);
    }
    const bool ok = builds == 1 &&
                    ctx.GetDrawList().GetVertexCount() == v1 &&
                    ctx.GetDrawList().GetIndexCount() == i1 &&
                    ctx.GetDrawList().GetCommandCount() == c1 &&
                    ctx.GetDrawCache().GetHitCount() == 1 &&
                    ctx.GetDrawCache().GetOverflowCount() == 0;
    ctx.EndFrame();
    return ok;
}

void RegisterDrawCacheTests() {
    RegisterTest("DrawCache_MissHitAndInvalidate", Test_DrawCache_MissHitAndInvalidate);
    RegisterTest("DrawCache_SkipsCustomCallbacksAndRespectsResize", Test_DrawCache_SkipsCustomCallbacksAndRespectsResize);
    RegisterTest("DrawCache_CachesRegionsWithManyCommands", Test_DrawCache_CachesRegionsWithManyCommands);
    RegisterTest("Layout_IncrementalSkipsCleanSubtrees", Test_Layout_IncrementalSkipsCleanSubtrees);
}
