#include "ForgeUI/Core/ForgeAnim.h"
#include "ForgeUI/Core/ForgeContext.h"
#include <string>
#include <functional>
#include <cmath>

extern void RegisterTest(const std::string& name, std::function<bool()> func);
#define FORGE_TEST(name) \
    bool Test_##name(); \
    struct Register_##name { \
        Register_##name() { RegisterTest(#name, Test_##name); } \
    } g_register_##name; \
    bool Test_##name()

FORGE_TEST(Anim_ExponentialDecayConvergence) {
    forge::ForgeAnimTable table;
    table.BeginFrame(1);

    const forge::ForgeID id = 1001;
    // First touch initializes at target.
    float v = table.AnimateFloat(id, 0.0f, 10.0f, 1.0f / 60.0f);
    if (std::fabs(v - 0.0f) > 1e-4f) return false;

    for (uint64_t f = 2; f <= 120; ++f) {
        table.BeginFrame(f);
        v = table.AnimateFloat(id, 100.0f, 10.0f, 1.0f / 60.0f);
        if (f == 2 && !(v > 0.0f && v < 100.0f)) return false;
    }

    if (std::fabs(v - 100.0f) > 1e-3f) return false;
    if (table.IsAnimating(id)) return false;
    return true;
}

FORGE_TEST(Anim_SpringStabilityAndLargeDtClamp) {
    forge::ForgeAnimTable table;
    table.BeginFrame(1);
    const forge::ForgeID id = 2002;
    table.SetAnimFloat(id, 0.0f);

    // Even with huge dt (5.0s hitch), clamping keeps spring finite and stable.
    float v = 0.0f;
    for (uint64_t f = 2; f <= 80; ++f) {
        table.BeginFrame(f);
        v = table.SpringFloat(id, 50.0f, 180.0f, 22.0f, f == 2 ? 5.0f : (1.0f / 60.0f));
        if (!std::isfinite(v)) return false;
    }
    if (std::fabs(v - 50.0f) > 0.5f) return false;
    return true;
}

FORGE_TEST(Anim_Vec4ColorAndStaleEviction) {
    forge::ForgeAnimTable table;
    table.BeginFrame(1);
    const forge::ForgeID cid = 3003;
    forge::ForgeColor c = table.AnimateColor(cid, forge::ForgeColor(0.0f, 0.0f, 0.0f, 1.0f), 8.0f, 1.0f / 60.0f);
    for (uint64_t f = 2; f <= 90; ++f) {
        table.BeginFrame(f);
        c = table.AnimateColor(cid, forge::ForgeColor(1.0f, 0.5f, 0.25f, 1.0f), 12.0f, 1.0f / 60.0f);
    }
    if (std::fabs(c.r - 1.0f) > 1e-2f || std::fabs(c.g - 0.5f) > 1e-2f) return false;

    // Test ResetAnim preserves probe chain for colliding keys.
    const forge::ForgeID a = 4096;
    const forge::ForgeID b = 4096 + forge::FORGE_ANIM_TABLE_SIZE;
    table.SetAnimFloat(a, 11.0f);
    table.SetAnimFloat(b, 22.0f);
    table.ResetAnim(a);
    float vb = table.AnimateFloat(b, 22.0f, 0.0f, 1.0f / 60.0f);
    if (std::fabs(vb - 22.0f) > 1e-4f) return false;

    // Touch > FORGE_ANIM_TABLE_SIZE unique IDs across frames to exercise stale eviction.
    table.BeginFrame(10);
    for (uint64_t i = 1; i <= forge::FORGE_ANIM_TABLE_SIZE; ++i) {
        table.AnimateFloat(100000 + i, static_cast<float>(i), 5.0f, 1.0f / 60.0f);
    }
    table.BeginFrame(20); // All previous entries are now stale (>2 frames old).
    float vn = table.AnimateFloat(999999, 42.0f, 5.0f, 1.0f / 60.0f);
    if (std::fabs(vn - 42.0f) > 1e-3f) return false;

    // Ensure ForgeContext owns zero-heap anim table.
    forge::ForgeContext ctx;
    ctx.BeginFrame();
    ctx.SetDeltaTime(1.0f / 60.0f);
    ctx.AnimateFloat(77, 1.0f, 10.0f);
    ctx.EndFrame();
    return ctx.GetFrameAllocCount() == 0;
}

void RegisterAnimTests() {
    RegisterTest("Anim_ExponentialDecayConvergence", Test_Anim_ExponentialDecayConvergence);
    RegisterTest("Anim_SpringStabilityAndLargeDtClamp", Test_Anim_SpringStabilityAndLargeDtClamp);
    RegisterTest("Anim_Vec4ColorAndStaleEviction", Test_Anim_Vec4ColorAndStaleEviction);
}
