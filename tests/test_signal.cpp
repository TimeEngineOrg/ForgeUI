#include "ForgeUI/Core/ForgeSignal.h"
#include "ForgeUI/Core/ForgeContext.h"
#include <cstdio>
#include <functional>
#include <string>

extern void RegisterTest(const std::string& name, std::function<bool()> func);

using namespace forge;

static bool Test_Signal_EpochBumpAndNoChangeSuppression() {
    ForgeSignalTable sig;
    sig.BeginFrame(1);

    const ForgeID hpId = HashString("player.hp");
    float hp = 100.0f;
    if (!sig.UpdateScalar(hpId, hp)) return false;
    const uint64_t v1 = sig.GetVersion(hpId);
    if (v1 != 1) return false;

    // Writing identical value must NOT bump version or dirty the frame.
    sig.MarkPresented();
    if (sig.UpdateScalar(hpId, hp)) return false;
    if (sig.GetVersion(hpId) != v1) return false;
    if (sig.AnyDirtySinceLastPresent()) return false;

    // Changing value MUST bump version and mark dirty.
    hp = 85.0f;
    if (!sig.UpdateScalar(hpId, hp)) return false;
    if (sig.GetVersion(hpId) != v1 + 1) return false;
    if (!sig.AnyDirtySinceLastPresent()) return false;

    // Explicit MarkDirty always bumps version.
    const uint64_t v3 = sig.MarkDirty(hpId);
    if (v3 != v1 + 2) return false;
    return true;
}

static bool Test_Signal_RegionEpochSkipAndWake() {
    ForgeContext ctx;
    SetCurrentContext(&ctx);

    const ForgeID hpId = HashString("hud.hp");
    const ForgeID ammoId = HashString("hud.ammo");
    const ForgeID regionId = HashString("hud.region.vitals");
    const ForgeID deps[2] = { hpId, ammoId };

    float hp = 100.0f;
    int32_t ammo = 30;
    UpdateSignalValue(hpId, &hp, sizeof(hp), &ctx);
    UpdateSignalValue(ammoId, &ammo, sizeof(ammo), &ctx);

    // First evaluation: cache miss -> must rebuild.
    if (!BeginSignalRegion(regionId, deps, 2, &ctx)) return false;

    // Second evaluation with identical values: cache hit -> skip rebuild.
    if (BeginSignalRegion(regionId, deps, 2, &ctx)) return false;
    if (ctx.GetSignals().RegionHitCount() != 1) return false;

    // Updating an unrelated signal does NOT invalidate this region.
    int32_t score = 500;
    UpdateSignalValue(HashString("hud.score"), &score, sizeof(score), &ctx);
    if (BeginSignalRegion(regionId, deps, 2, &ctx)) return false;

    // Updating ammo invalidates the region.
    ammo = 29;
    UpdateSignalValue(ammoId, &ammo, sizeof(ammo), &ctx);
    if (!BeginSignalRegion(regionId, deps, 2, &ctx)) return false;

    // Next frame clean again.
    if (BeginSignalRegion(regionId, deps, 2, &ctx)) return false;
    SetCurrentContext(nullptr);
    return true;
}

static bool Test_Signal_ContextIdleSleepAndWake() {
    ForgeContext ctx;
    ctx.SetRootDimensions(1280.0f, 720.0f);
    ctx.BeginFrame();
    ctx.EndFrame();
    ctx.MarkFramePresented();

    // No input, no active animations, no dirty signals -> true idle sleep!
    if (ctx.HasPendingFrameWork()) return false;

    // Mouse movement wakes the frame.
    ctx.GetInput().mouseDelta = { 3.0f, 0.0f };
    if (!ctx.HasPendingFrameWork()) return false;

    // After next frame + present, returns to idle sleep.
    ctx.BeginFrame();
    ctx.EndFrame();
    ctx.MarkFramePresented();
    if (ctx.HasPendingFrameWork()) return false;

    // Signal change wakes the frame.
    MarkSignalDirty(HashString("tool.inspector.dirty"), &ctx);
    if (!ctx.HasPendingFrameWork()) return false;

    ctx.MarkFramePresented();
    if (ctx.HasPendingFrameWork()) return false;

    // Resize wakes the frame.
    ctx.SetRootDimensions(1920.0f, 1080.0f);
    if (!ctx.HasPendingFrameWork()) return false;

    return true;
}

void RegisterSignalTests() {
    RegisterTest("Signal_EpochBumpAndNoChangeSuppression", Test_Signal_EpochBumpAndNoChangeSuppression);
    RegisterTest("Signal_RegionEpochSkipAndWake", Test_Signal_RegionEpochSkipAndWake);
    RegisterTest("Signal_ContextIdleSleepAndWake", Test_Signal_ContextIdleSleepAndWake);
}
