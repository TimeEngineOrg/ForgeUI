#include "ForgeUI/Core/ForgeNav.h"
#include "ForgeUI/Core/ForgeContext.h"
#include "ForgeUI/Widgets/ForgeWidgets.h"
#include "ForgeUI/Platform/ForgePlatform_GLFW.h"
#include <string>
#include <functional>

extern void RegisterTest(const std::string& name, std::function<bool()> func);
#define FORGE_TEST(name) \
    bool Test_##name(); \
    struct Register_##name { \
        Register_##name() { RegisterTest(#name, Test_##name); } \
    } g_register_##name; \
    bool Test_##name()

FORGE_TEST(Nav_GridDirectionalConeSelection) {
    forge::ForgeNavSystem nav;
    nav.BeginFrame();

    // 2x2 grid:
    //  [1] (0,0)     [2] (100,0)
    //  [3] (0,80)    [4] (100,80)
    nav.RegisterItem(1, forge::ForgeRect(0, 0, 80, 40));
    nav.RegisterItem(2, forge::ForgeRect(100, 0, 80, 40));
    nav.RegisterItem(3, forge::ForgeRect(0, 80, 80, 40));
    nav.RegisterItem(4, forge::ForgeRect(100, 80, 80, 40));

    if (nav.MoveFocus(1, forge::ForgeNavDir::Right) != 2) return false;
    if (nav.MoveFocus(1, forge::ForgeNavDir::Down) != 3) return false;
    if (nav.MoveFocus(4, forge::ForgeNavDir::Left) != 3) return false;
    if (nav.MoveFocus(4, forge::ForgeNavDir::Up) != 2) return false;
    // No candidate further left from 1 -> stays on 1.
    if (nav.MoveFocus(1, forge::ForgeNavDir::Left) != 1) return false;
    return true;
}

FORGE_TEST(Nav_ButtonConfirmAndFocusRingModes) {
    forge::ForgeContext ctx;
    forge::SetCurrentContext(&ctx);
    ctx.SetRootDimensions(800.0f, 600.0f);

    // Frame 1: register two buttons and navigate right.
    ctx.BeginFrame();
    ctx.GetInput().navActive = true;
    forge::BeginPanel("NavPanel", forge::ForgeDimension::Px(400), forge::ForgeDimension::Px(200));
    forge::Button("Play", forge::ForgeDimension::Px(120), forge::ForgeDimension::Px(32));
    forge::Button("Quit", forge::ForgeDimension::Px(120), forge::ForgeDimension::Px(32));
    forge::EndPanel();
    ctx.GetInput().navNext = true;
    ctx.EndFrame();

    const forge::ForgeID playId = ctx.GetFocusedID();
    if (playId == forge::FORGE_INVALID_ID) return false;

    // Frame 2: confirm focused button ("Play") with Auto focus ring mode.
    ctx.SetFocusRingMode(forge::ForgeFocusRingMode::Auto);
    ctx.BeginFrame();
    ctx.GetInput().navActive = true;
    ctx.GetInput().navConfirm = true;
    forge::BeginPanel("NavPanel", forge::ForgeDimension::Px(400), forge::ForgeDimension::Px(200));
    bool playClicked = forge::Button("Play", forge::ForgeDimension::Px(120), forge::ForgeDimension::Px(32));
    bool navFocused = forge::IsItemNavFocused();
    forge::Button("Quit", forge::ForgeDimension::Px(120), forge::ForgeDimension::Px(32));
    forge::EndPanel();
    const uint32_t autoVerts = ctx.GetDrawList().GetVertexCount();
    ctx.EndFrame();
    if (!playClicked || !navFocused) return false;

    // Frame 3: Manual mode suppresses auto focus ring (fewer vertices) while still exposing IsItemNavFocused().
    ctx.SetFocusRingMode(forge::ForgeFocusRingMode::Manual);
    ctx.BeginFrame();
    ctx.GetInput().navActive = true;
    forge::BeginPanel("NavPanel", forge::ForgeDimension::Px(400), forge::ForgeDimension::Px(200));
    forge::Button("Play", forge::ForgeDimension::Px(120), forge::ForgeDimension::Px(32));
    bool manualNavFocused = forge::IsItemNavFocused();
    forge::Button("Quit", forge::ForgeDimension::Px(120), forge::ForgeDimension::Px(32));
    forge::EndPanel();
    const uint32_t manualVerts = ctx.GetDrawList().GetVertexCount();
    ctx.EndFrame();
    if (!manualNavFocused || !(manualVerts < autoVerts)) return false;

    // Mouse movement clears navActive.
    forge::ForgePlatform_GLFW::OnMouseMove(&ctx.GetInput(), 12.0f, 34.0f);
    if (ctx.IsNavActive()) return false;

    // Disabled widgets are skipped by nav registration.
    forge::ForgeNavSystem nav2;
    nav2.BeginFrame();
    ctx.BeginFrame();
    ctx.BeginDisabled(true);
    ctx.RecordLastItem(555, forge::ForgeRect(0, 0, 50, 30), false, false, false, false, false, false, false, true);
    ctx.EndDisabled();
    if (ctx.GetNavSystem().CurrentItemCount() != 0) return false;

    return true;
}

FORGE_TEST(Nav_SliderSteppingAndGamepadBridge) {
    forge::ForgeContext ctx;
    forge::SetCurrentContext(&ctx);
    ctx.SetRootDimensions(800.0f, 600.0f);

    float val = 0.5f;
    ctx.BeginFrame();
    forge::BeginPanel("SP", forge::ForgeDimension::Px(300), forge::ForgeDimension::Px(100));
    forge::SliderFloat("Vol", &val, 0.0f, 1.0f);
    forge::EndPanel();
    ctx.GetInput().navNext = true;
    ctx.EndFrame();

    // Gamepad bridge sets navRight / navActive.
    unsigned char buttons[15]{};
    buttons[12] = 1; // D-Pad Right
    float axes[2] = {0.0f, 0.0f};
    ctx.BeginFrame();
    forge::ForgePlatform_GLFW::OnGamepadButtonsAndAxes(&ctx.GetInput(), buttons, 15, axes, 2);
    forge::BeginPanel("SP", forge::ForgeDimension::Px(300), forge::ForgeDimension::Px(100));
    bool changed = forge::SliderFloat("Vol", &val, 0.0f, 1.0f);
    forge::EndPanel();
    ctx.EndFrame();

    return changed && val > 0.5f;
}

void RegisterNavTests() {
    RegisterTest("Nav_GridDirectionalConeSelection", Test_Nav_GridDirectionalConeSelection);
    RegisterTest("Nav_ButtonConfirmAndFocusRingModes", Test_Nav_ButtonConfirmAndFocusRingModes);
    RegisterTest("Nav_SliderSteppingAndGamepadBridge", Test_Nav_SliderSteppingAndGamepadBridge);
}
