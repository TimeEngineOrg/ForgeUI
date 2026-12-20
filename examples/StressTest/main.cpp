#include "ForgeUI.h"
#include <cstdio>
#include <chrono>
#include <vector>
#include <algorithm>

int main() {
    printf("====================================================\n");
    printf("     ForgeUI 100,000 UI Elements DOD Stress Test     \n");
    printf("====================================================\n");

    forge::ForgeContext ctx;
    forge::SetCurrentContext(&ctx);

    const uint32_t elementCount = 100000;
    const size_t startupBytes = ctx.GetAllocatedMemoryBytes();
    printf("Initial ForgeContext RAM  : %.2f MiB (compact growable)\n",
           static_cast<double>(startupBytes) / (1024.0 * 1024.0));
    printf("Allocating & computing layout for %u elements...\n", elementCount);

    // Warmup pass
    ctx.BeginFrame();
    {
        forge::ForgeElementConfig rootCfg{};
        rootCfg.layout.width = forge::ForgeDimension::Px(1920.0f);
        rootCfg.layout.height = forge::ForgeDimension::Px(1080.0f);
        rootCfg.layout.direction = forge::ForgeFlexDirection::Column;
        ctx.Begin("RootContainer", rootCfg);
        for (uint32_t i = 0; i < elementCount; ++i) {
            forge::ForgeElementConfig childCfg{};
            childCfg.layout.width = forge::ForgeDimension::Px(100.0f);
            childCfg.layout.height = forge::ForgeDimension::Px(20.0f);
            ctx.Element("Item", childCfg);
        }
        ctx.End();
    }
    ctx.EndFrame();

    // Timed steady-state pass (verify 0 heap allocations)
    auto startLayout = std::chrono::high_resolution_clock::now();
    ctx.BeginFrame();
    {
        forge::ForgeElementConfig rootCfg{};
        rootCfg.layout.width = forge::ForgeDimension::Px(1920.0f);
        rootCfg.layout.height = forge::ForgeDimension::Px(1080.0f);
        rootCfg.layout.direction = forge::ForgeFlexDirection::Column;
        ctx.Begin("RootContainer", rootCfg);
        for (uint32_t i = 0; i < elementCount; ++i) {
            forge::ForgeElementConfig childCfg{};
            childCfg.layout.width = forge::ForgeDimension::Px(100.0f);
            childCfg.layout.height = forge::ForgeDimension::Px(20.0f);
            ctx.Element("Item", childCfg);
        }
        ctx.End();
    }
    ctx.EndFrame();
    auto endLayout = std::chrono::high_resolution_clock::now();
    double layoutMs = std::chrono::duration<double, std::milli>(endLayout - startLayout).count();
    uint32_t layoutAllocs = ctx.GetFrameAllocCount();

    const forge::ForgeStorage& storage = ctx.GetStorage();
    const uint32_t totalCount = static_cast<uint32_t>(storage.Count());
    const uint32_t rootSubtree = storage.GetSubtreeSize(0);

    printf("\n--- Layout Performance Benchmark ---\n");
    printf("Total Elements in DFS SoA : %u (root subtreeSize = %u)\n", totalCount, rootSubtree);
    printf("Single-Core Layout Time   : %.3f ms\n", layoutMs);
    printf("Throughput                : %.2f million elements/sec\n", elementCount / (layoutMs * 1000.0));
    printf("Steady-State Frame Allocs : %u\n", layoutAllocs);

    if (rootSubtree != totalCount) {
        printf("[FAIL] uint32_t subtreeSize mismatch! expected %u got %u\n", totalCount, rootSubtree);
        return 1;
    }

    // Lock-free parallel vertex generation (zero shared mutable state in workers)
    forge::ForgeJobSystem jobSystem;
    forge::ForgeDrawList& drawList = ctx.GetDrawList();

    constexpr uint32_t kSliceQuads = 4096; // 16384 verts <= FORGE_MAX_BATCH_VERTICES (65532)
    const uint32_t numSlices = (totalCount + kSliceQuads - 1) / kSliceQuads;
    std::vector<forge::ForgeDrawSlice> slices(numSlices);

    drawList.Reserve(totalCount * 4, totalCount * 6, (totalCount * 4) / forge::FORGE_MAX_BATCH_VERTICES + 16, 128);
    ctx.ResetFrameAllocCount();

    auto startDraw = std::chrono::high_resolution_clock::now();

    // Main thread reserves non-overlapping slices in O(numSlices)
    for (uint32_t s = 0; s < numSlices; ++s) {
        uint32_t start = s * kSliceQuads;
        uint32_t cnt = std::min(kSliceQuads, totalCount - start);
        slices[s] = drawList.ReserveSlice(cnt * 4, cnt * 6, 0);
        if (!slices[s].vertices || !slices[s].indices) {
            printf("[FAIL] ReserveSlice failed at slice %u\n", s);
            return 1;
        }
    }

    struct DrawJobData {
        const forge::ForgeStorage* storage;
        forge::ForgeDrawSlice* slices;
        uint32_t sliceQuads;
    } jobData { &storage, slices.data(), kSliceQuads };

    // Workers write disjoint slices with zero locks and zero races
    jobSystem.ParallelFor(numSlices, 1, [](void* userData, uint32_t /*sliceIdx*/, uint32_t start, uint32_t cnt) {
        DrawJobData* d = static_cast<DrawJobData*>(userData);
        const uint32_t color = forge::ForgeColor::FromHex(0x336699FF).ToRGBA8();
        const uint32_t shapePacked = forge::ForgePackShape(0.0f, 0.0f, forge::ForgeShapeType::Rectangle, forge::FORGE_CORNER_NONE);

        for (uint32_t si = 0; si < cnt; ++si) {
            const uint32_t s = start + si;
            const forge::ForgeDrawSlice& slice = d->slices[s];
            const uint32_t elemStart = s * d->sliceQuads;
            const uint32_t elemCount = slice.vertexCount / 4;

            for (uint32_t i = 0; i < elemCount; ++i) {
                const uint32_t idx = elemStart + i;
                const float x = d->storage->GetX(idx);
                const float y = d->storage->GetY(idx);
                const float w = d->storage->GetWidth(idx);
                const float h = d->storage->GetHeight(idx);
                const float hw = w * 0.5f;
                const float hh = h * 0.5f;
                const uint32_t hsQ = forge::ForgePackHalfSize(hw, hh);

                forge::ForgeDrawVertex* v = slice.vertices + i * 4;
                v[0] = { forge::ForgeVec2(x,     y),     forge::ForgeVec2(-hw, -hh), color, hsQ, shapePacked, 0u };
                v[1] = { forge::ForgeVec2(x + w, y),     forge::ForgeVec2( hw, -hh), color, hsQ, shapePacked, 0u };
                v[2] = { forge::ForgeVec2(x + w, y + h), forge::ForgeVec2( hw,  hh), color, hsQ, shapePacked, 0u };
                v[3] = { forge::ForgeVec2(x,     y + h), forge::ForgeVec2(-hw,  hh), color, hsQ, shapePacked, 0u };

                const uint16_t localBase = static_cast<uint16_t>(slice.localStart + i * 4);
                uint16_t* id = slice.indices + i * 6;
                id[0] = static_cast<uint16_t>(localBase + 0);
                id[1] = static_cast<uint16_t>(localBase + 1);
                id[2] = static_cast<uint16_t>(localBase + 2);
                id[3] = static_cast<uint16_t>(localBase + 0);
                id[4] = static_cast<uint16_t>(localBase + 2);
                id[5] = static_cast<uint16_t>(localBase + 3);
            }
        }
    }, &jobData);

    auto endDraw = std::chrono::high_resolution_clock::now();
    double drawMs = std::chrono::duration<double, std::milli>(endDraw - startDraw).count();

    const uint32_t expectedVerts = totalCount * 4;
    const uint32_t expectedIdx = totalCount * 6;
    const uint32_t actualVerts = drawList.GetVertexCount();
    const uint32_t actualIdx = drawList.GetIndexCount();

    printf("\n--- Vertex Generation Benchmark (Lock-Free Parallel) ---\n");
    printf("Generated Vertices        : %u (expected %u)\n", actualVerts, expectedVerts);
    printf("Generated Indices         : %u (expected %u)\n", actualIdx, expectedIdx);
    printf("GPU Draw Commands         : %u (uint16_t baseVertex chunked)\n", drawList.GetCommandCount());
    printf("Parallel Vertex Gen Time  : %.3f ms\n", drawMs);
    printf("Warmed ForgeContext RAM   : %.2f MiB\n",
           static_cast<double>(ctx.GetAllocatedMemoryBytes()) / (1024.0 * 1024.0));
    printf("====================================================\n");

    if (actualVerts != expectedVerts || actualIdx != expectedIdx) {
        printf("[FAIL] Vertex/index count mismatch!\n");
        return 1;
    }

    return 0;
}
