#include "ForgeUI/HUD/ForgeHUDBlueprint.h"
#include "ForgeUI/Core/ForgeContext.h"
#include "ForgeUI/Backend/ForgeBackend_CPU.h"
#include <string>
#include <functional>
#include <cstring>
#include <cstdio>

extern void RegisterTest(const std::string& name, std::function<bool()> func);
#define FORGE_TEST(name) \
    bool Test_##name(); \
    struct Register_##name { \
        Register_##name() { RegisterTest(#name, Test_##name); } \
    } g_register_##name; \
    bool Test_##name()

FORGE_TEST(HUDBlueprint_ParseBindAndRenderCPU) {
    const char* ini = R"(
# Sample game HUD blueprint
[root]
type = panel
x = 16
y = 16
width = 260px
height = 120px
padding = 12,12,12,12
gap = 8
bg = #12141ACC
border = #FFFFFF33
borderWidth = 1
radius = 8

[hp_bar]
parent = root
type = progress_bar
width = 236px
height = 18px
radius = 6
color = #E85544FF
bind = player.hp
bindMax = player.maxHp

[ammo_label]
parent = root
type = label
text = AMMO: {ammo}
fontSize = 14
color = #FFFFFFFF

[cooldown]
parent = root
type = radial_gauge
width = 40px
height = 40px
innerRadius = 12
color = #44BBFFFF
bind = ability.cd
max = 1.0

[static_badge]
parent = root
type = label
text = STATIC HUD
cache = true
)";

    forge::ForgeHUDBlueprint bp;
    if (!bp.LoadFromMemory(ini)) return false;
    if (bp.GetNodeCount() != 5) return false;
    if (!bp.FindNode("hp_bar") || !bp.FindNode("cooldown")) return false;

    forge::ForgeHUDBindings bindings;
    bindings.SetFloat("player.hp", 75.0f);
    bindings.SetFloat("player.maxHp", 100.0f);
    bindings.SetInt("ammo", 24);
    bindings.SetFloat("ability.cd", 0.65f);

    forge::ForgeContext ctx;
    ctx.SetRootDimensions(640.0f, 360.0f);

    forge::ForgeBackend_CPU cpu;
    cpu.Initialize();
    cpu.BeginFrame(640, 360);

    ctx.BeginFrame();
    bp.Render(&ctx, bindings);
    ctx.EndFrame();
    cpu.RenderDrawList(&ctx.GetDrawList());
    cpu.EndFrame();

    const uint32_t vCount = ctx.GetDrawList().GetVertexCount();
    const uint32_t cmdCount = ctx.GetDrawList().GetCommandCount();
    if (vCount == 0 || cmdCount == 0 || cmdCount > 6) return false;

    // Second frame should hit static_badge cache.
    ctx.BeginFrame();
    bp.Render(&ctx, bindings);
    ctx.EndFrame();
    if (ctx.GetDrawCache().GetHitCount() != 1) return false;

    cpu.Shutdown();
    return true;
}

FORGE_TEST(HUDBlueprint_RejectsMalformedINIWithLineError) {
    forge::ForgeHUDBlueprint bp;

    // Key outside section
    if (bp.LoadFromMemory("width = 100px\n")) return false;
    if (bp.GetErrorLine() != 1 || std::strstr(bp.GetLastError(), "line 1:") == nullptr) return false;

    // Unknown node type on line 2
    if (bp.LoadFromMemory("[bad]\ntype = holographic_unicorn\n")) return false;
    if (bp.GetErrorLine() != 2 || std::strstr(bp.GetLastError(), "line 2:") == nullptr) return false;

    // Unclosed section header
    if (bp.LoadFromMemory("[unclosed\n")) return false;
    if (bp.GetErrorLine() != 1) return false;

    // Duplicate section
    if (bp.LoadFromMemory("[dup]\ntype = panel\n[dup]\ntype = label\n")) return false;
    if (bp.GetErrorLine() != 3) return false;

    // Missing parent
    if (bp.LoadFromMemory("[orphan]\nparent = ghost\ntype = label\n")) return false;

    return true;
}

FORGE_TEST(HUDBlueprint_FileLoadAndHotReload) {
    const char* tmpPath = "forgehud_test_tmp.ini";
    auto writeFile = [&](const char* content) {
        FILE* f = nullptr;
#if defined(_MSC_VER)
        fopen_s(&f, tmpPath, "wb");
#else
        f = std::fopen(tmpPath, "wb");
#endif
        if (!f) return false;
        std::fwrite(content, 1, std::strlen(content), f);
        std::fclose(f);
        return true;
    };

    if (!writeFile("[hud]\ntype = panel\nwidth = 100px\nheight = 40px\n")) return false;

    forge::ForgeHUDBlueprint bp;
    if (!bp.LoadFromFile(tmpPath)) {
        std::remove(tmpPath);
        return false;
    }
    if (bp.GetNodeCount() != 1) {
        std::remove(tmpPath);
        return false;
    }
    // No change yet -> ReloadIfChanged returns false.
    if (bp.ReloadIfChanged()) {
        std::remove(tmpPath);
        return false;
    }
    // Change file size so stamp definitely changes even within same second.
    if (!writeFile("[hud]\ntype = panel\nwidth = 200px\nheight = 60px\n[extra]\nparent = hud\ntype = spacer\n")) {
        std::remove(tmpPath);
        return false;
    }
    bool reloaded = bp.ReloadIfChanged();
    const size_t newCount = bp.GetNodeCount();
    std::remove(tmpPath);
    return reloaded && newCount == 2;
}

void RegisterHUDBlueprintTests() {
    RegisterTest("HUDBlueprint_ParseBindAndRenderCPU", Test_HUDBlueprint_ParseBindAndRenderCPU);
    RegisterTest("HUDBlueprint_RejectsMalformedINIWithLineError", Test_HUDBlueprint_RejectsMalformedINIWithLineError);
    RegisterTest("HUDBlueprint_FileLoadAndHotReload", Test_HUDBlueprint_FileLoadAndHotReload);
}
