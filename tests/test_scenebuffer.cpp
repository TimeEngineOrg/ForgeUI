#include "ForgeUI/Render/ForgeSceneBuffer.h"
#include "ForgeUI/Backend/ForgeBackend_CPU.h"
#include "ForgeUI/Core/ForgeGpuAnim.h"
#include "ForgeUI/Core/ForgeID.h"
#include <cstdio>
#include <cmath>
#include <functional>
#include <string>

extern void RegisterTest(const std::string& name, std::function<bool()> func);

using namespace forge;

static bool Test_SceneBuffer_SizeAllocReuseAndCoalescing() {
    static_assert(sizeof(ForgeGpuPrimitive) == 32, "ForgeGpuPrimitive must be 32 bytes");

    ForgeSceneBuffer sb(16);
    uint32_t s0 = sb.AllocSlot();
    uint32_t s1 = sb.AllocSlot();
    uint32_t s2 = sb.AllocSlot();
    if (s0 != 0 || s1 != 1 || s2 != 2) return false;
    if (sb.LiveCount() != 3 || sb.ActiveSpan() != 3) return false;

    const uint32_t red = ForgeColor::FromHex(0xFF0000FF).ToRGBA8();
    const uint32_t green = ForgeColor::FromHex(0x00FF00FF).ToRGBA8();

    if (!sb.WriteSlot(s0, ForgeGpuPrimitive::MakeRect(0, 0, 10, 10, red))) return false;
    if (!sb.WriteSlot(s1, ForgeGpuPrimitive::MakeRect(10, 0, 10, 10, green))) return false;

    // Adjacent writes [0] and [1] must coalesce into a single dirty range [0, count=2).
    if (sb.DirtyRangeCount() != 1) return false;
    if (sb.DirtyRanges()[0].first != 0 || sb.DirtyRanges()[0].count != 2) return false;

    // Writing identical payload must NOT mark dirty.
    sb.ClearDirty();
    if (sb.WriteSlot(s0, ForgeGpuPrimitive::MakeRect(0, 0, 10, 10, red))) return false;
    if (sb.IsDirty()) return false;

    // Freeing s1 zeroes it and marks only slot 1 dirty; reallocating reuses s1.
    sb.FreeSlot(s1);
    if (sb.LiveCount() != 2 || sb.DirtyRangeCount() != 1 || sb.DirtyRanges()[0].first != 1 || sb.DirtyRanges()[0].count != 1) {
        return false;
    }
    uint32_t sReused = sb.AllocSlot();
    if (sReused != s1 || sb.LiveCount() != 3) return false;

    return true;
}

static bool Test_SceneBuffer_CPUParityAndDirtyPatch() {
    ForgeSceneBuffer sb(8);
    uint32_t bgSlot = sb.AllocSlot();
    uint32_t barSlot = sb.AllocSlot();

    const uint32_t blue = ForgeColor::FromHex(0x204080FF).ToRGBA8();
    const uint32_t amber = ForgeColor::FromHex(0xF59E0BFF).ToRGBA8();
    const uint32_t green = ForgeColor::FromHex(0x22C55EFF).ToRGBA8();

    sb.WriteSlot(bgSlot, ForgeGpuPrimitive::MakeRect(0, 0, 64, 64, blue));
    sb.WriteSlot(barSlot, ForgeGpuPrimitive::MakeRect(10, 10, 20, 10, amber));

    ForgeBackend_CPU cpu;
    cpu.Initialize();
    cpu.BeginFrame(64, 64);
    cpu.SyncSceneBuffer(sb.Data(), sb.ActiveSpan(), sb.DirtyRanges(), sb.DirtyRangeCount());
    sb.ClearDirty();
    cpu.RenderSceneBuffer(sb.ActiveSpan());
    cpu.EndFrame();

    const uint32_t* fb = cpu.GetFramebuffer();
    if (!fb) return false;
    if (fb[5 * 64 + 5] != blue) return false;
    if (fb[15 * 64 + 15] != amber) return false;

    // Patch ONLY barSlot (32 bytes!) and verify pixel updates while bgSlot stays intact.
    sb.WriteSlot(barSlot, ForgeGpuPrimitive::MakeRect(10, 10, 20, 10, green));
    if (sb.DirtySlotCount() != 1) return false;

    cpu.BeginFrame(64, 64);
    cpu.SyncSceneBuffer(sb.Data(), sb.ActiveSpan(), sb.DirtyRanges(), sb.DirtyRangeCount());
    sb.ClearDirty();
    cpu.RenderSceneBuffer(sb.ActiveSpan());
    cpu.EndFrame();

    fb = cpu.GetFramebuffer();
    if (fb[5 * 64 + 5] != blue) return false;
    if (fb[15 * 64 + 15] != green) return false;

    cpu.Shutdown();
    return true;
}

static bool Test_GpuAnim_CurvesAutoSleepAndCPUIntegration() {
    static_assert(sizeof(ForgeGpuAnimSlot) == 48, "ForgeGpuAnimSlot must be 48 bytes");

    ForgeGpuAnimTable anims;
    const ForgeID hpBarId = HashString("hud.hp.width");
    uint16_t slot = anims.TriggerScalar(hpBarId, 1.0f, 0.5f, 10.0f, 0.5f,
                                        ForgeGpuAnimCurve::Linear, ForgeGpuAnimField::WidthFrac);
    if (slot != 1) return false;
    if (!anims.HasActiveAnimations(10.25f)) return false;

    float val[4]{};
    if (!anims.EvaluateCPU(slot, 10.25f, val)) return false;
    if (std::fabs(val[0] - 0.75f) > 1e-3f) return false;

    // After duration (10.5f), animation completes and auto-sleeps!
    if (!anims.EvaluateCPU(slot, 10.6f, val)) return false;
    if (std::fabs(val[0] - 0.5f) > 1e-3f) return false;
    if (anims.HasActiveAnimations(10.6f)) return false;

    // Critically damped spring monotonicity & convergence
    const ForgeID springId = HashString("hud.spring");
    uint16_t sSlot = anims.TriggerScalar(springId, 0.0f, 1.0f, 0.0f, 12.0f,
                                         ForgeGpuAnimCurve::CritDampedSpring, ForgeGpuAnimField::Opacity);
    if (sSlot != 2) return false;
    float sMid[4]{}, sEnd[4]{};
    anims.EvaluateCPU(sSlot, 0.15f, sMid);
    anims.EvaluateCPU(sSlot, 2.0f, sEnd);
    if (!(sMid[0] > 0.2f && sMid[0] < 0.95f)) return false;
    if (std::fabs(sEnd[0] - 1.0f) > 1e-3f) return false;

    // Verify CPU backend evaluates WidthFrac GPU anim slot directly at render time!
    ForgeSceneBuffer sb(4);
    uint32_t barSlot = sb.AllocSlot();
    ForgeGpuPrimitive bar = ForgeGpuPrimitive::MakeRect(0, 0, 100, 10, ForgeColor::FromHex(0xFFFFFFFF).ToRGBA8());
    bar.SetAnimSlot(slot);
    sb.WriteSlot(barSlot, bar);

    ForgeBackend_CPU cpu;
    cpu.Initialize();
    cpu.SyncSceneBuffer(sb.Data(), sb.ActiveSpan(), sb.DirtyRanges(), sb.DirtyRangeCount());
    cpu.SyncGpuAnimSlots(anims.Slots(), anims.SlotCount());
    cpu.SetGpuTime(10.25f); // WidthFrac = 0.75 -> width = 75 px
    cpu.BeginFrame(100, 20);
    cpu.RenderSceneBuffer(sb.ActiveSpan());
    cpu.EndFrame();

    const uint32_t* fb = cpu.GetFramebuffer();
    if (fb[5 * 100 + 70] == 0) return false; // inside 75 px
    if (fb[5 * 100 + 80] != 0) return false; // outside 75 px

    cpu.Shutdown();
    return true;
}

void RegisterSceneBufferTests() {
    RegisterTest("SceneBuffer_SizeAllocReuseAndCoalescing", Test_SceneBuffer_SizeAllocReuseAndCoalescing);
    RegisterTest("SceneBuffer_CPUParityAndDirtyPatch", Test_SceneBuffer_CPUParityAndDirtyPatch);
    RegisterTest("GpuAnim_CurvesAutoSleepAndCPUIntegration", Test_GpuAnim_CurvesAutoSleepAndCPUIntegration);
}
