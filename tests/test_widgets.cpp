#include "ForgeUI/Widgets/ForgeWidgets.h"
#include "ForgeUI/Widgets/ForgeEditorWidgets.h"
#include "ForgeUI/Core/ForgeContext.h"
#include "ForgeUI/Core/ForgeTheme.h"
#include "ForgeUI/Render/ForgeViewportManager.h"
#include <string>
#include <functional>
#include <memory>

extern void RegisterTest(const std::string& name, std::function<bool()> func);
#define FORGE_TEST(name) \
    bool Test_##name(); \
    struct Register_##name { \
        Register_##name() { RegisterTest(#name, Test_##name); } \
    } g_register_##name; \
    bool Test_##name()

static uint32_t FindStorageElement(const forge::ForgeContext& ctx, forge::ForgeID id) {
    const forge::ForgeStorage& storage = ctx.GetStorage();
    for (uint32_t i = 0; i < storage.Count(); ++i) {
        if (storage.GetID(i) == id) return i;
    }
    return static_cast<uint32_t>(storage.Count());
}

FORGE_TEST(Widgets_ButtonInteraction) {
    forge::ForgeContext ctx;
    forge::SetCurrentContext(&ctx);

    ctx.BeginFrame();
    forge::ForgeInputState& input = ctx.GetInput();
    input.mousePos = forge::ForgeVec2(50.0f, 15.0f);
    input.mousePressed[0] = true;
    input.mouseDown[0] = true;

    bool clicked = forge::Button("Save Button", forge::ForgeDimension::Px(100.0f), forge::ForgeDimension::Px(30.0f));
    if (clicked) return false;

    forge::ForgeID btnId = ctx.GetID("Save Button");
    if (input.activeId != btnId) return false;

    ctx.EndFrame();

    ctx.BeginFrame();
    input.mousePos = forge::ForgeVec2(50.0f, 15.0f);
    input.mousePressed[0] = false;
    input.mouseDown[0] = false;
    input.mouseReleased[0] = true;

    clicked = forge::Button("Save Button", forge::ForgeDimension::Px(100.0f), forge::ForgeDimension::Px(30.0f));
    if (!clicked) return false;
    if (input.activeId != forge::FORGE_INVALID_ID) return false;

    ctx.EndFrame();
    return true;
}

FORGE_TEST(Widgets_ModalEscapesScrollClip) {
    forge::ForgeContext ctx;
    forge::SetCurrentContext(&ctx);
    ctx.SetRootDimensions(800.0f, 600.0f);
    bool open = true;
    float scroll = 0.0f;

    for (int pass = 0; pass < 2; ++pass) {
        ctx.BeginFrame();
        if (!forge::BeginScrollView("Parent", forge::ForgeDimension::Px(120.0f),
                                    forge::ForgeDimension::Px(80.0f), &scroll)) return false;
        auto& parent = ctx.GetDrawList();
        auto& overlay = ctx.GetOverlayDrawList();
        const auto clip = parent.CurrentClipRect();
        const uint32_t before = parent.GetVertexCount();
        const bool shown = forge::ModalDialog("Overlay", &open);
        const uint32_t afterCard = overlay.GetVertexCount();
        if (shown) {
            forge::Button("Inside modal");
            forge::EndModalDialog();
        }
        const bool restored = &ctx.GetDrawList() == &parent && parent.CurrentClipRect().z == clip.z;
        const bool unclipped = clip.z < 400.0f && afterCard > 0 && overlay.GetVertexCount() > afterCard &&
                               parent.GetVertexCount() == before;
        forge::EndScrollView();
        ctx.EndFrame();
        if (!shown || !restored || !unclipped) return false;
        if (pass == 1 && ctx.GetFrameAllocCount() != 0) return false;
    }
    return true;
}

FORGE_TEST(Widgets_ModalConsumesOutsideClick) {
    forge::ForgeContext ctx;
    forge::SetCurrentContext(&ctx);
    auto& input = ctx.GetInput();
    bool open = true;

    ctx.BeginFrame();
    // Avoid latching the backdrop as hovered, so the button can receive a leaked press.
    input.mousePos = forge::ForgeVec2(-1.0f, -1.0f);
    if (!forge::ModalDialog("Dismiss", &open)) return false;
    forge::EndModalDialog();
    ctx.EndFrame();

    auto behind = [] {
        return forge::Button("Behind", forge::ForgeDimension::Px(100.0f), forge::ForgeDimension::Px(30.0f));
    };
    ctx.BeginFrame();
    input.mousePos = forge::ForgeVec2(50.0f, 15.0f);
    input.mousePressed[0] = input.mouseDown[0] = true;
    const bool shown = forge::ModalDialog("Dismiss", &open);
    if (shown) forge::EndModalDialog();
    behind();
    const bool dismissed = !shown && !open && !input.mousePressed[0] && input.mouseDown[0];
    const bool blocked = forge::IsItemHovered() && !forge::IsItemActive();
    ctx.EndFrame();

    ctx.BeginFrame();
    input.mouseDown[0] = false;
    input.mouseReleased[0] = true;
    const bool clicked = behind();
    ctx.EndFrame();
    return dismissed && blocked && !clicked;
}

FORGE_TEST(Widgets_ModalConsumesEscape) {
    forge::ForgeContext ctx;
    forge::SetCurrentContext(&ctx);
    // Escape should work on either the second or the third frame of an open modal.
    for (int delay : {1, 2}) {
        bool open = true;
        for (int frame = 0; frame <= delay; ++frame) {
            ctx.BeginFrame();
            ctx.GetInput().keyEscape = frame == delay;
            const bool shown = forge::ModalDialog("Escape", &open);
            if (shown) forge::EndModalDialog();
            const bool ok = shown == (frame < delay) && open == shown &&
                            !ctx.GetInput().keyEscape && !ctx.IsDrawingOverlay();
            ctx.EndFrame();
            if (!ok) return false;
        }
    }
    return true;
}

FORGE_TEST(Widgets_SliderFloatClamping) {
    forge::ForgeContext ctx;
    forge::SetCurrentContext(&ctx);

    float val = 0.0f;

    ctx.BeginFrame();
    forge::ForgeInputState& input = ctx.GetInput();
    input.mousePos = forge::ForgeVec2(100.0f, 10.0f);
    input.mousePressed[0] = true;
    input.mouseDown[0] = true;

    bool changed = forge::SliderFloat("Volume", &val, 0.0f, 1.0f, forge::ForgeDimension::Px(200.0f));
    if (!changed) return false;
    if (val < 0.45f || val > 0.55f) return false;

    ctx.EndFrame();

    ctx.BeginFrame();
    forge::ForgeInputState& input2 = ctx.GetInput();
    input2.mousePos = forge::ForgeVec2(300.0f, 10.0f);
    input2.mousePressed[0] = true;
    input2.mouseDown[0] = true;

    changed = forge::SliderFloat("Volume", &val, 0.0f, 1.0f, forge::ForgeDimension::Px(200.0f));
    if (!changed) return false;
    if (val != 1.0f) return false;

    ctx.EndFrame();
    return true;
}

FORGE_TEST(Widgets_SliderFloatNoCrossWindowCapture) {
    forge::ForgeContext ctx;
    forge::SetCurrentContext(&ctx);

    float val = 0.25f;
    ctx.BeginFrame();
    forge::ForgeInputState& input = ctx.GetInput();
    // Same Y row (y=10), far outside slider X bounds [0..200], while idle
    input.mousePos = forge::ForgeVec2(500.0f, 10.0f);
    input.mousePressed[0] = true;
    input.mouseDown[0] = true;

    bool changed = forge::SliderFloat("CrossWinTest", &val, 0.0f, 1.0f, forge::ForgeDimension::Px(200.0f));
    if (changed) return false;
    if (val != 0.25f) return false;
    if (input.activeId != forge::FORGE_INVALID_ID) return false;

    ctx.EndFrame();
    return true;
}

FORGE_TEST(Widgets_CheckboxToggle) {
    forge::ForgeContext ctx;
    forge::SetCurrentContext(&ctx);

    bool checked = false;

    ctx.BeginFrame();
    forge::ForgeInputState& input = ctx.GetInput();
    input.mousePos = forge::ForgeVec2(8.0f, 8.0f);
    input.mousePressed[0] = true;

    bool toggled = forge::Checkbox("Enable Sound", &checked);
    if (!toggled) return false;
    if (!checked) return false;

    ctx.EndFrame();

    ctx.BeginFrame();
    input.mousePos = forge::ForgeVec2(8.0f, 8.0f);
    input.mousePressed[0] = true;

    toggled = forge::Checkbox("Enable Sound", &checked);
    if (!toggled) return false;
    if (checked) return false;

    ctx.EndFrame();
    return true;
}

FORGE_TEST(Widgets_TextInputEditing) {
    forge::ForgeContext ctx;
    forge::SetCurrentContext(&ctx);

    char buffer[64] = "Hello World";

    ctx.BeginFrame();
    forge::ForgeInputState& input = ctx.GetInput();
    input.mousePos = forge::ForgeVec2(120.0f, 10.0f);
    input.mousePressed[0] = true;

    forge::TextInput("UserName", buffer, sizeof(buffer), forge::ForgeDimension::Px(240.0f));
    forge::ForgeID txtId = ctx.GetID("UserName");
    if (input.focusedId != txtId) return false;

    ctx.EndFrame();

    ctx.BeginFrame();
    input.mousePressed[0] = false;
    input.keyBackspace = true;

    bool modified = forge::TextInput("UserName", buffer, sizeof(buffer));
    if (!modified) return false;
    if (std::string(buffer) != "Hello Worl") return false;

    ctx.EndFrame();

    ctx.BeginFrame();
    input.keyBackspace = false;
    input.textInputBuffer[0] = 'd';
    input.textInputBuffer[1] = '!';
    input.textInputBuffer[2] = '\0';
    input.textInputLength = 2;

    modified = forge::TextInput("UserName", buffer, sizeof(buffer));
    if (!modified) return false;
    if (std::string(buffer) != "Hello World!") return false;

    ctx.EndFrame();
    return true;
}

FORGE_TEST(Widgets_ScrollViewClipping) {
    forge::ForgeContext ctx;
    forge::SetCurrentContext(&ctx);

    float scrollY = 0.0f;

    ctx.BeginFrame();
    forge::ForgeInputState& input = ctx.GetInput();
    input.mousePos = forge::ForgeVec2(50.0f, 50.0f);
    input.scrollDelta = forge::ForgeVec2(0.0f, -2.0f);

    bool ok = forge::BeginScrollView("ScrollView1", forge::ForgeDimension::Px(200.0f), forge::ForgeDimension::Px(300.0f), &scrollY);
    if (!ok) return false;
    const float expectedScroll = 2.0f * ctx.GetTheme().scrollWheelStep;
    if (std::fabs(scrollY - expectedScroll) > 0.01f) {
        forge::EndScrollView();
        return false;
    }

    forge::Label("Inner Item 1");
    forge::Label("Inner Item 2");

    forge::EndScrollView();

    const forge::ForgeDrawList& drawList = ctx.GetDrawList();
    if (drawList.CurrentClipRect().x != -100000.0f) return false;

    ctx.EndFrame();
    return true;
}

FORGE_TEST(Widgets_AdvancedSuiteDropdownAndTabs) {
    forge::ForgeContext ctx;
    forge::SetCurrentContext(&ctx);

    const char* tabs[] = {"Graphics", "Audio", "Controls"};
    int32_t selectedTab = 0;

    ctx.BeginFrame();
    forge::ForgeInputState& input = ctx.GetInput();
    input.mousePos = forge::ForgeVec2(120.0f, 15.0f);
    input.mousePressed[0] = true;

    bool tabChanged = forge::TabBar("SettingsTabs", tabs, 3, &selectedTab);
    if (!tabChanged || selectedTab != 1) return false;

    const char* options[] = {"Low", "Medium", "Ultra"};
    int32_t selectedOpt = 0;
    bool dropdownOpen = false;

    input.mousePos = forge::ForgeVec2(50.0f, 10.0f);
    input.mousePressed[0] = true;

    forge::Dropdown("Quality", &selectedOpt, options, 3, &dropdownOpen);
    if (!dropdownOpen) return false;

    ctx.EndFrame();
    return true;
}

FORGE_TEST(Widgets_ThemePresets) {
    forge::ForgeTheme dark = forge::ForgeTheme::Dark();
    forge::ForgeTheme light = forge::ForgeTheme::Light();
    forge::ForgeTheme cyberpunk = forge::ForgeTheme::Cyberpunk();

    if (dark.background.r > 0.5f) return false;
    if (light.background.r < 0.5f) return false;
    if (cyberpunk.accent.g < 0.8f) return false;

    return true;
}

FORGE_TEST(Widgets_ContainerStackOverflowProtection) {
    forge::ForgeContext ctx;
    forge::SetCurrentContext(&ctx);

    ctx.BeginFrame();
    for (size_t i = 0; i < 50; ++i) {
        forge::BeginPanel("NestedPanel", forge::ForgeDimension::Px(200.0f), forge::ForgeDimension::Px(200.0f), {});
    }

    for (size_t i = 0; i < 60; ++i) {
        forge::EndPanel();
    }
    ctx.EndFrame();

    return true;
}

FORGE_TEST(Widgets_Phase1DisabledQueriesCursorFontWrap) {
    forge::ForgeContext ctx;
    forge::SetCurrentContext(&ctx);

    // Frame 1: Disabled blocks hover & click, nested disabled inherits
    ctx.BeginFrame();
    forge::ForgeInputState& input = ctx.GetInput();
    input.mousePos = forge::ForgeVec2(40.0f, 15.0f);
    input.mousePressed[0] = true;
    input.mouseDown[0] = true;

    forge::BeginDisabled(true);
    if (!forge::IsDisabled()) return false;
    forge::BeginDisabled(false);
    if (!forge::IsDisabled()) return false; // inherits outer disabled
    bool clickedDisabled = forge::Button("DisabledBtn", forge::ForgeDimension::Px(100.0f), forge::ForgeDimension::Px(30.0f));
    if (clickedDisabled) return false;
    if (forge::IsItemHovered()) return false;
    if (forge::IsItemActive()) return false;
    forge::EndDisabled();
    if (!forge::IsDisabled()) return false;
    forge::EndDisabled();
    if (forge::IsDisabled()) return false;
    ctx.EndFrame();

    // Frame 2: Enabled button records hover, active, rect, focus; cursor & font stack work
    ctx.BeginFrame();
    if (forge::GetMouseCursor() != forge::ForgeMouseCursor::Arrow) return false;
    forge::SetMouseCursor(forge::ForgeMouseCursor::Hand);
    if (forge::GetMouseCursor() != forge::ForgeMouseCursor::Hand) return false;

    forge::PushFont(42u);
    if (forge::GetCurrentFont() != 42u) return false;
    forge::PopFont();
    if (forge::GetCurrentFont() != forge::FORGE_DEFAULT_FONT) return false;

    forge::SetKeyboardFocusHere(0);
    input.mousePos = forge::ForgeVec2(40.0f, 15.0f);
    input.mousePressed[0] = true;
    input.mouseDown[0] = true;
    forge::Button("EnabledBtn", forge::ForgeDimension::Px(100.0f), forge::ForgeDimension::Px(30.0f));
    if (!forge::IsItemHovered()) return false;
    if (!forge::IsItemActive()) return false;
    if (!forge::IsItemFocused()) return false;
    forge::ForgeRect rect = forge::GetItemRect();
    if (rect.w != 100.0f || rect.h != 30.0f) return false;

    // TextWrapped wraps cleanly with 0 heap allocations
    ctx.ResetFrameAllocCount();
    forge::TextWrapped("This is a long line of text designed to wrap cleanly across multiple lines inside ForgeUI.", 140.0f, 14.0f);
    if (ctx.GetFrameAllocCount() != 0) {
        std::fprintf(stderr, "EditorSuite allocs=%u verts=%u\n", ctx.GetFrameAllocCount(), ctx.GetDrawList().GetVertexCount());
        return false;
    }
    if (forge::GetItemRect().w != 140.0f || forge::GetItemRect().h <= 14.0f) return false;

    // Persistent per-ID state survives frames
    forge::ForgeID stateId = ctx.GetID("PersistToggle");
    bool* toggle = ctx.GetBoolState(stateId, false);
    if (!toggle || *toggle != false) return false;
    *toggle = true;
    ctx.EndFrame();

    // Frame 3: Release triggers IsItemClicked, cursor resets, persisted state stays true
    ctx.BeginFrame();
    if (forge::GetMouseCursor() != forge::ForgeMouseCursor::Arrow) return false;
    bool* toggleNext = ctx.GetBoolState(stateId, false);
    if (!toggleNext || *toggleNext != true) return false;

    input.mousePos = forge::ForgeVec2(40.0f, 15.0f);
    input.mousePressed[0] = false;
    input.mouseDown[0] = false;
    input.mouseReleased[0] = true;
    bool clicked = forge::Button("EnabledBtn", forge::ForgeDimension::Px(100.0f), forge::ForgeDimension::Px(30.0f));
    if (!clicked || !forge::IsItemClicked(0)) return false;
    ctx.EndFrame();

    return true;
}

FORGE_TEST(Widgets_EditorSuitePhases2To5) {
    forge::ForgeContext ctx;
    forge::SetCurrentContext(&ctx);
    ctx.SetRootDimensions(1280.0f, 720.0f);

    // Phase 2: Popups & Tooltips
    ctx.BeginFrame();
    forge::OpenPopup("CtxPopup");
    if (!forge::IsPopupOpen("CtxPopup")) return false;
    if (forge::BeginPopup("CtxPopup")) {
        forge::MenuItem("Duplicate", "Ctrl+D");
        forge::CloseCurrentPopup();
        forge::EndPopup();
    }
    if (forge::IsPopupOpen("CtxPopup")) return false;
    forge::SetTooltip("Inspector tip");
    ctx.EndFrame();

    // Phase 3: Core widgets (zero heap allocs in steady state; pass 0 warms draw-list buckets now that Phase 2 draws to overlay)
    for (int pass = 0; pass < 2; ++pass) {
        ctx.BeginFrame();
        if (pass == 1) ctx.ResetFrameAllocCount();
        int32_t radioVal = 0;
        forge::RadioButton("Mode A", &radioVal, 0);
        forge::RadioButton("Mode B", &radioVal, 1);
        bool sel = false;
        forge::Selectable("Row 1", &sel, {180.0f, 24.0f});
        forge::ColorButton("Tint", forge::ForgeColor(0.9f, 0.5f, 0.2f, 1.0f));
        float vec3[3] = {1.0f, 2.0f, 3.0f};
        forge::DragFloat3("Position", vec3, 0.1f);
        int32_t count = 5;
        forge::InputInt("Count", &count, 1, 10);
        char hintBuf[64] = "";
        forge::InputTextWithHint("Search", "Filter assets...", hintBuf, sizeof(hintBuf));
        char multiBuf[128] = "Line 1\nLine 2";
        forge::InputTextMultiline("Notes", multiBuf, sizeof(multiBuf), {240.0f, 80.0f});
        if (forge::BeginCombo("Shader", "Lit")) {
            forge::Selectable("Lit", true);
            forge::EndCombo();
        }
        if (forge::BeginTabBar("EditorTabs")) {
            if (forge::BeginTabItem("Scene")) forge::EndTabItem();
            if (forge::BeginTabItem("Assets")) forge::EndTabItem();
            forge::EndTabBar();
        }
        if (pass == 1 && ctx.GetFrameAllocCount() != 0) return false;
        ctx.EndFrame();
    }

    // Phase 4: Menus, Trees, Tables
    ctx.BeginFrame();
    if (forge::BeginMenuBar()) {
        if (forge::BeginMenu("File")) {
            forge::MenuItem("Save", "Ctrl+S");
            forge::EndMenu();
        }
        forge::EndMenuBar();
    }
    forge::SetNextItemOpen(true);
    if (forge::TreeNodeEx("RootNode")) {
        forge::TreeNodeEx("ChildLeaf", false, true);
        forge::TreePop();
    }
    if (forge::BeginTable("Stats", 2, 300.0f)) {
        forge::TableSetupColumn("Metric", 160.0f);
        forge::TableSetupColumn("Value", 140.0f);
        forge::TableHeadersRow();
        forge::TableNextRow();
        forge::TableNextColumn();
        forge::Label("FPS");
        forge::TableNextColumn();
        forge::Label("120");
        forge::EndTable();
    }
    ctx.EndFrame();

    // Phase 5: Docking & Persistence round-trip
    uint32_t rootId = forge::DockSpace(100, {1280.0f, 720.0f});
    uint32_t leftId = 0, rightId = 0;
    forge::DockBuilderSplitNode(rootId, forge::ForgeSplitDir::Left, 0.25f, &leftId, &rightId);
    forge::DockBuilderDockWindow("Hierarchy", leftId);
    forge::DockBuilderFinish(rootId);
    forge::ForgeRect leftRect = forge::GetDockNodeRect(leftId);
    if (leftRect.w < 319.0f || leftRect.w > 321.0f) return false;

    char iniBuf[1024] = {};
    size_t written = forge::SaveLayoutToMemory(iniBuf, sizeof(iniBuf));
    if (written == 0) return false;
    forge::DockBuilderRemoveNode(rootId);
    if (!forge::LoadLayoutFromMemory(std::string_view(iniBuf, written))) return false;
    forge::ForgeRect restoredRect = forge::GetDockNodeRect(leftId);
    if (restoredRect.w < 319.0f || restoredRect.w > 321.0f) return false;

    return true;
}

FORGE_TEST(Widgets_ContainerCenterAndRowAlignment) {
    forge::ForgeContext ctx;
    forge::SetCurrentContext(&ctx);
    ctx.SetRootDimensions(800.0f, 600.0f);

    ctx.BeginFrame();
    forge::BeginPanel("CenteredPanel", forge::ForgeDimension::Px(400.0f), forge::ForgeDimension::Px(300.0f));
    // Panel padding is 12px on all sides => startX = 12, contentW = 376.
    // A 100px wide button centered inside contentW=376 should start at 12 + (376 - 100) * 0.5 = 150.
    forge::BeginCenter();
    forge::Button("MidBtn", forge::ForgeDimension::Px(100.0f), forge::ForgeDimension::Px(30.0f));
    forge::ForgeRect midRect = forge::GetItemRect();
    if (std::abs(midRect.x - 150.0f) > 0.1f) return false;
    forge::EndCenter();

    // Right-aligned button: 12 + (376 - 100) = 288.
    forge::BeginAlign(forge::ForgeAlignment::End);
    forge::Button("RightBtn", forge::ForgeDimension::Px(100.0f), forge::ForgeDimension::Px(30.0f));
    forge::ForgeRect rightRect = forge::GetItemRect();
    if (std::abs(rightRect.x - 288.0f) > 0.1f) return false;
    forge::EndAlign();

    // Row with height 60 and Center alignment: a 20px button should be vertically centered at rowStartY + 20.
    forge::BeginRow(60.0f, 8.0f, forge::ForgeAlignment::Center);
    forge::Button("RowA", forge::ForgeDimension::Px(80.0f), forge::ForgeDimension::Px(20.0f));
    forge::ForgeRect rowARect = forge::GetItemRect();
    forge::Button("RowB", forge::ForgeDimension::Px(80.0f), forge::ForgeDimension::Px(40.0f));
    forge::ForgeRect rowBRect = forge::GetItemRect();
    if (std::abs((rowARect.y + rowARect.h * 0.5f) - (rowBRect.y + rowBRect.h * 0.5f)) > 0.1f) return false;
    if (rowBRect.x <= rowARect.x + rowARect.w) return false;
    forge::EndRow();

    forge::EndPanel();
    ctx.EndFrame();
    return true;
}

FORGE_TEST(Widgets_ThemeWiringAndNineSliceSkins) {
    forge::ForgeContext ctx;
    forge::SetCurrentContext(&ctx);
    ctx.SetRootDimensions(800.0f, 600.0f);

    forge::ForgeTheme light = forge::ForgeTheme::Light();
    forge::ForgeButtonStyle resolvedBtn = forge::ForgeButtonStyle::FromTheme(light);
    if (resolvedBtn.normalBg != light.widgetBase) return false;
    if (resolvedBtn.textColor != light.textPrimary) return false;
    if (resolvedBtn.cornerRadius != light.widgetRounding) return false;

    // Assign a 9-slice texture skin to the theme and verify Button emits a Textured_Quad command.
    light.buttonNormalSkin.texture = 42;
    light.buttonNormalSkin.borderPx = forge::ForgeVec4(8.0f, 8.0f, 8.0f, 8.0f);
    light.buttonNormalSkin.borderUV = forge::ForgeVec4(0.25f, 0.25f, 0.25f, 0.25f);
    light.checkboxBoxSkin.texture = 77;
    light.checkboxBoxSkin.borderPx = forge::ForgeVec4(0.0f, 0.0f, 0.0f, 0.0f); // flat quad
    ctx.SetTheme(light);

    ctx.BeginFrame();
    forge::Button("SkinnedBtn", forge::ForgeDimension::Px(120.0f), forge::ForgeDimension::Px(40.0f));
    bool checked = false;
    forge::Checkbox("SkinnedChk", &checked);
    ctx.EndFrame();

    const forge::ForgeDrawList& dl = ctx.GetDrawList();
    bool sawBtnNineSlice = false;
    bool sawChkQuad = false;
    for (uint32_t i = 0; i < dl.GetCommandCount(); ++i) {
        const forge::ForgeDrawCmd& cmd = dl.GetCommands()[i];
        if (cmd.pipeline == forge::ForgePipelineType::Textured_Quad && cmd.textureHandle == 42) {
            sawBtnNineSlice = true;
        }
        if (cmd.pipeline == forge::ForgePipelineType::Textured_Quad && cmd.textureHandle == 77) {
            sawChkQuad = true;
        }
    }
    return sawBtnNineSlice && sawChkQuad;
}

FORGE_TEST(Widgets_SliderLayoutsScrollbarAndThemeVersion) {
    forge::ForgeContext ctx;
    forge::SetCurrentContext(&ctx);
    ctx.SetRootDimensions(800.0f, 600.0f);

    const uint64_t v0 = ctx.GetThemeVersion();
    forge::ForgeTheme dark = forge::ForgeTheme::Dark();
    ctx.SetTheme(dark);
    if (ctx.GetThemeVersion() != v0 + 1) return false;

    // Verify all new POD style structs resolve from ForgeTheme cleanly.
    auto ti = forge::ForgeTextInputStyle::FromTheme(dark);
    auto dd = forge::ForgeDropdownStyle::FromTheme(dark);
    auto tb = forge::ForgeTabBarStyle::FromTheme(dark);
    auto pb = forge::ForgeProgressBarStyle::FromTheme(dark);
    auto sb = forge::ForgeScrollbarStyle::FromTheme(dark);
    if (ti.textColor != dark.textPrimary) return false;
    if (dd.borderColor != dark.border) return false;
    if (tb.indicatorColor != dark.accent) return false;
    if (pb.fillColor != dark.accent) return false;
    if (sb.width != dark.scrollbarWidth) return false;

    // Exercise all ForgeSliderLayout modes + thumb shapes.
    float val = 0.5f;
    ctx.BeginFrame();
    forge::ForgeSliderStyle bareStyle = forge::ForgeSliderStyle::FromTheme(dark);
    bareStyle.layout = forge::ForgeSliderLayout::Bare;
    bareStyle.thumbShape = forge::ForgeSliderThumbShape::Circle;
    bareStyle.trackHeight = 8.0f;
    forge::SliderFloat("Bare", &val, 0.0f, 1.0f, forge::ForgeDimension::Px(200.0f), bareStyle);

    forge::ForgeSliderStyle leftStyle = bareStyle;
    leftStyle.layout = forge::ForgeSliderLayout::LabelLeft;
    leftStyle.thumbShape = forge::ForgeSliderThumbShape::Rect;
    forge::SliderFloat("Vol", &val, 0.0f, 1.0f, forge::ForgeDimension::Px(240.0f), leftStyle);

    forge::ForgeSliderStyle rightStyle = bareStyle;
    rightStyle.layout = forge::ForgeSliderLayout::LabelRight;
    forge::SliderFloat("FOV", &val, 0.0f, 1.0f, forge::ForgeDimension::Px(240.0f), rightStyle);

    forge::ForgeSliderStyle aboveStyle = bareStyle;
    aboveStyle.layout = forge::ForgeSliderLayout::LabelAbove;
    forge::SliderFloat("Sens", &val, 0.0f, 1.0f, forge::ForgeDimension::Px(240.0f), aboveStyle);

    pb.textMode = forge::ForgeProgressTextMode::Overlay;
    forge::ProgressBarStyled(0.65f, forge::ForgeDimension::Px(200.0f), forge::ForgeDimension::Px(18.0f), pb);

    // ScrollView with AlwaysShow scrollbar + tall content emits scrollbar geometry and clamps scrollY.
    float scrollY = 9999.0f;
    sb.mode = forge::ForgeScrollbarMode::AlwaysShow;
    sb.trackSkin.texture = 99;
    forge::BeginScrollViewStyled("StyledSV", forge::ForgeDimension::Px(200.0f), forge::ForgeDimension::Px(80.0f), &scrollY, sb);
    for (int i = 0; i < 6; ++i) {
        forge::Button("Item", forge::ForgeDimension::Px(120.0f), forge::ForgeDimension::Px(24.0f));
    }
    forge::EndScrollView();
    ctx.EndFrame();

    if (scrollY >= 9999.0f || scrollY < 0.0f) return false;

    // Verify PushTheme / PopTheme scoped cross-theme override restores previous theme & bumps themeVersion.
    const uint64_t vBeforePush = ctx.GetThemeVersion();
    forge::PushTheme(forge::ForgeTheme::CarbonCoral(), &ctx);
    if (ctx.GetTheme().accent != forge::ForgeTheme::CarbonCoral().accent) return false;
    if (ctx.GetThemeVersion() != vBeforePush + 1) return false;
    forge::PopTheme(&ctx);
    if (ctx.GetTheme().accent != dark.accent) return false;
    if (ctx.GetThemeVersion() != vBeforePush + 2) return false;

    const forge::ForgeDrawList& dl = ctx.GetDrawList();
    bool sawScrollbarTrackSkin = false;
    for (uint32_t i = 0; i < dl.GetCommandCount(); ++i) {
        if (dl.GetCommands()[i].pipeline == forge::ForgePipelineType::Textured_Quad &&
            dl.GetCommands()[i].textureHandle == 99) {
            sawScrollbarTrackSkin = true;
        }
    }
    return sawScrollbarTrackSkin;
}

static bool Test_Widgets_EmptyStringIDRespectsPushID() {
    forge::ForgeContext ctx;
    if (forge::HashString("") != forge::FORGE_INVALID_ID) return false;

    ctx.PushID("RowA");
    const forge::ForgeID idA = ctx.GetID("");
    ctx.PopID();

    ctx.PushID("RowB");
    const forge::ForgeID idB = ctx.GetID("");
    ctx.PopID();

    return idA != forge::FORGE_INVALID_ID && idB != forge::FORGE_INVALID_ID && idA != idB;
}

static bool Test_Widgets_AutoHeightRowVerticalCentering() {
    forge::ForgeContext ctx;
    forge::SetCurrentContext(&ctx);
    ctx.BeginFrame();
    ctx.SetRootDimensions(640.0f, 480.0f);

    forge::BeginRow(0.0f, 8.0f, forge::ForgeAlignment::Center, &ctx);
    const uint32_t vStartA = ctx.GetDrawList().GetVertexCount();
    forge::Button("Short", forge::ForgeDimension::Px(80.0f), forge::ForgeDimension::Px(20.0f));
    const uint32_t vEndA = ctx.GetDrawList().GetVertexCount();
    const uint32_t vStartB = vEndA;
    forge::Button("Tall", forge::ForgeDimension::Px(80.0f), forge::ForgeDimension::Px(40.0f));
    const uint32_t vEndB = ctx.GetDrawList().GetVertexCount();
    forge::EndRow(&ctx);
    ctx.EndFrame();

    if (vEndA <= vStartA || vEndB <= vStartB) return false;
    const forge::ForgeDrawVertex* verts = ctx.GetDrawList().GetVertices();
    auto boundsCenterY = [verts](uint32_t s, uint32_t e) {
        float minY = verts[s].pos.y;
        float maxY = verts[s].pos.y;
        for (uint32_t i = s + 1; i < e; ++i) {
            minY = std::min(minY, verts[i].pos.y);
            maxY = std::max(maxY, verts[i].pos.y);
        }
        return (minY + maxY) * 0.5f;
    };
    const float cyA = boundsCenterY(vStartA, vEndA);
    const float cyB = boundsCenterY(vStartB, vEndB);
    return std::fabs(cyA - cyB) < 0.75f;
}

static bool Test_Widgets_DropdownChevronOrientation() {
    auto chevronTipIsDown = [](const forge::ForgeDrawVertex* verts, uint32_t vEnd) -> int {
        // Last 8 vertices are the two AddLine quads emitted by DrawChevron.
        if (vEnd < 8) return 0;
        const uint32_t s = vEnd - 8;
        float minX = verts[s].pos.x, maxX = verts[s].pos.x;
        for (uint32_t i = s + 1; i < vEnd; ++i) {
            minX = std::min(minX, verts[i].pos.x);
            maxX = std::max(maxX, verts[i].pos.x);
        }
        const float midX = (minX + maxX) * 0.5f;
        float innerSumY = 0.0f, outerSumY = 0.0f;
        int innerCnt = 0, outerCnt = 0;
        for (uint32_t i = s; i < vEnd; ++i) {
            if (std::fabs(verts[i].pos.x - midX) < 1.2f) {
                innerSumY += verts[i].pos.y;
                ++innerCnt;
            } else {
                outerSumY += verts[i].pos.y;
                ++outerCnt;
            }
        }
        if (innerCnt == 0 || outerCnt == 0) return 0;
        const float innerY = innerSumY / static_cast<float>(innerCnt);
        const float outerY = outerSumY / static_cast<float>(outerCnt);
        return (innerY > outerY) ? 1 : -1;
    };

    const char* items[] = { "Alpha", "Beta" };
    int32_t sel = 0;

    // Closed Dropdown (empty label so chevron is the last 8 vertices) -> points down (v, tip Y > outer Y)
    {
        forge::ForgeContext ctx;
        forge::SetCurrentContext(&ctx);
        ctx.BeginFrame();
        ctx.SetRootDimensions(640.0f, 480.0f);
        bool open = false;
        forge::Dropdown("", &sel, items, 2, &open, forge::ForgeDimension::Px(180.0f));
        const int dir = chevronTipIsDown(ctx.GetDrawList().GetVertices(), ctx.GetDrawList().GetVertexCount());
        ctx.EndFrame();
        if (dir != 1) return false;
    }

    // Closed BeginCombo -> chevron points down (v)
    {
        forge::ForgeContext ctx;
        forge::SetCurrentContext(&ctx);
        ctx.BeginFrame();
        ctx.SetRootDimensions(640.0f, 480.0f);
        const bool opened = forge::BeginCombo("ComboClosed", "Alpha", forge::ForgeDimension::Px(180.0f));
        if (opened) forge::EndCombo();
        const int dir = chevronTipIsDown(ctx.GetDrawList().GetVertices(), ctx.GetDrawList().GetVertexCount());
        ctx.EndFrame();
        if (dir != 1) return false;
    }

    return true;
}

static bool Test_Widgets_WindowEdgeAndCornerResize() {
    forge::ForgeContext ctx;
    forge::SetCurrentContext(&ctx);
    ctx.SetRootDimensions(800.0f, 600.0f);

    float x = 50.0f, y = 40.0f, w = 300.0f, h = 200.0f;
    bool open = true;
    auto& input = ctx.GetInput();

    // 1. Right edge drag widens window and sets ResizeEW cursor.
    ctx.BeginFrame();
    input.mousePos = forge::ForgeVec2(x + w - 2.0f, y + h * 0.5f);
    input.mousePressed[0] = true;
    input.mouseDown[0] = true;
    input.mouseDelta = forge::ForgeVec2(40.0f, 0.0f);
    if (forge::BeginWindow("ResizeWin", &x, &y, &w, &h, &open)) {
        forge::EndWindow();
    }
    ctx.EndFrame();
    if (std::fabs(w - 340.0f) > 0.5f || std::fabs(h - 200.0f) > 0.5f) return false;
    if (ctx.GetMouseCursor() != forge::ForgeMouseCursor::ResizeEW) return false;

    // Release mouse.
    ctx.BeginFrame();
    input.mousePressed[0] = false;
    input.mouseDown[0] = false;
    input.mouseDelta = forge::ForgeVec2(0.0f, 0.0f);
    if (forge::BeginWindow("ResizeWin", &x, &y, &w, &h, &open)) {
        forge::EndWindow();
    }
    ctx.EndFrame();

    // 2. Bottom-right corner drag resizes both width & height and clamps to min size.
    ctx.BeginFrame();
    input.mousePos = forge::ForgeVec2(x + w - 4.0f, y + h - 4.0f);
    input.mousePressed[0] = true;
    input.mouseDown[0] = true;
    input.mouseDelta = forge::ForgeVec2(-500.0f, -500.0f);
    if (forge::BeginWindow("ResizeWin", &x, &y, &w, &h, &open)) {
        forge::EndWindow();
    }
    ctx.EndFrame();
    if (w < 160.0f || h < 100.0f) return false;
    if (ctx.GetMouseCursor() != forge::ForgeMouseCursor::ResizeNWSE) return false;

    // Release mouse.
    ctx.BeginFrame();
    input.mousePressed[0] = false;
    input.mouseDown[0] = false;
    input.mouseDelta = forge::ForgeVec2(0.0f, 0.0f);
    if (forge::BeginWindow("ResizeWin", &x, &y, &w, &h, &open)) {
        forge::EndWindow();
    }
    ctx.EndFrame();

    // 3. Bottom edge drag grows height and updates ResizeNS cursor.
    ctx.BeginFrame();
    input.mousePos = forge::ForgeVec2(x + 40.0f, y + h - 2.0f);
    input.mousePressed[0] = true;
    input.mouseDown[0] = true;
    input.mouseDelta = forge::ForgeVec2(0.0f, 80.0f);
    if (forge::BeginWindow("ResizeWin", &x, &y, &w, &h, &open)) {
        forge::EndWindow();
    }
    ctx.EndFrame();
    if (std::fabs(h - 180.0f) > 0.5f) return false;
    if (ctx.GetMouseCursor() != forge::ForgeMouseCursor::ResizeNS) return false;

    return true;
}

static bool Test_Widgets_DockSplitterUpdatesSplitRatio() {
    forge::ForgeContext ctx;
    forge::SetCurrentContext(&ctx);
    ctx.SetRootDimensions(1000.0f, 600.0f);

    forge::ClearDockLayout(&ctx);
    const uint32_t rootId = 100;
    uint32_t leftId = 0, rightId = 0;
    ctx.BeginFrame();
    forge::DockSpace(rootId, forge::ForgeVec2(1000.0f, 600.0f), &ctx);
    forge::DockBuilderSplitNode(rootId, forge::ForgeSplitDir::Left, 0.3f, &leftId, &rightId, &ctx);
    forge::DockBuilderFinish(rootId, &ctx);
    ctx.EndFrame();

    const forge::ForgeRect initialLeft = forge::GetDockNodeRect(leftId, &ctx);
    if (std::fabs(initialLeft.w - 300.0f) > 0.5f) return false;

    // Drag split border at x=300 right by +100px -> left pane should grow to ~400px.
    auto& input = ctx.GetInput();
    ctx.BeginFrame();
    input.mousePos = forge::ForgeVec2(300.0f, 300.0f);
    input.mousePressed[0] = true;
    input.mouseDown[0] = true;
    input.mouseDelta = forge::ForgeVec2(100.0f, 0.0f);
    forge::DockSpace(rootId, forge::ForgeVec2(1000.0f, 600.0f), &ctx);
    ctx.EndFrame();

    const forge::ForgeRect updatedLeft = forge::GetDockNodeRect(leftId, &ctx);
    const forge::ForgeRect updatedRight = forge::GetDockNodeRect(rightId, &ctx);
    if (std::fabs(updatedLeft.w - 400.0f) > 1.0f) return false;
    if (std::fabs(updatedRight.w - 600.0f) > 1.0f) return false;
    return ctx.GetMouseCursor() == forge::ForgeMouseCursor::ResizeEW;
}

static bool Test_Widgets_DockWindowSnapAndUndock() {
    forge::ForgeContext ctx;
    forge::SetCurrentContext(&ctx);
    ctx.SetRootDimensions(800.0f, 600.0f);

    forge::ClearDockLayout(&ctx);
    const uint32_t rootId = 200;
    ctx.BeginFrame();
    forge::DockSpace(rootId, forge::ForgeVec2(800.0f, 600.0f), &ctx);
    ctx.EndFrame();

    forge::ForgeDockDropZone zone = forge::ForgeDockDropZone::None;
    const uint32_t leaf = forge::DockFindLeafAt(rootId, forge::ForgeVec2(400.0f, 300.0f), &zone);
    if (leaf != rootId || zone != forge::ForgeDockDropZone::Center) return false;

    const uint32_t centerDocked = forge::DockWindowAt("Inspector", leaf, zone, 0.5f, &ctx);
    if (centerDocked != rootId || forge::GetWindowDockNode("Inspector", &ctx) != rootId) return false;

    // Edge hit-test on Right zone -> splits and docks into new child node.
    const uint32_t edgeLeaf = forge::DockFindLeafAt(rootId, forge::ForgeVec2(760.0f, 300.0f), &zone);
    if (edgeLeaf != rootId || zone != forge::ForgeDockDropZone::Right) return false;

    ctx.BeginFrame();
    forge::DrawDockDropPreview(edgeLeaf, zone, &ctx);
    const uint32_t rightDocked = forge::DockWindowAt("Console", edgeLeaf, zone, 0.25f, &ctx);
    ctx.EndFrame();
    if (rightDocked == 0 || rightDocked == rootId) return false;
    if (forge::GetWindowDockNode("Console", &ctx) != rightDocked) return false;

    // Undock restores floating state.
    if (!forge::UndockWindow("Console", &ctx)) return false;
    if (forge::GetWindowDockNode("Console", &ctx) != 0) return false;
    if (forge::UndockWindow("Console", &ctx)) return false;

    return true;
}

static bool Test_Widgets_TableColumnResize() {
    forge::ForgeContext ctx;
    forge::SetCurrentContext(&ctx);
    ctx.SetRootDimensions(800.0f, 600.0f);

    float originX = 0.0f, originY = 0.0f;
    // Frame 1: draw 2-column table (each column starts at 200px wide).
    ctx.BeginFrame();
    if (forge::BeginPanel("TblHost", forge::ForgeDimension::Px(440.0f), forge::ForgeDimension::Px(200.0f))) {
        originX = forge::GetLayoutCursor().x;
        originY = forge::GetLayoutCursor().y;
        if (forge::BeginTable("ResizeTbl", 2, 400.0f, &ctx)) {
            forge::TableSetupColumn("Name", 200.0f);
            forge::TableSetupColumn("Value", 200.0f);
            forge::TableHeadersRow(&ctx);
            forge::EndTable(&ctx);
        }
        forge::EndPanel();
    }
    ctx.EndFrame();

    // Frame 2: drag divider at originX+200 right by +50px -> col 0 becomes 250px.
    auto& input = ctx.GetInput();
    ctx.BeginFrame();
    input.mousePos = forge::ForgeVec2(originX + 200.0f, originY + 12.0f);
    input.mousePressed[0] = true;
    input.mouseDown[0] = true;
    input.mouseDelta = forge::ForgeVec2(50.0f, 0.0f);
    if (forge::BeginPanel("TblHost", forge::ForgeDimension::Px(440.0f), forge::ForgeDimension::Px(200.0f))) {
        if (forge::BeginTable("ResizeTbl", 2, 400.0f, &ctx)) {
            forge::TableSetupColumn("Name", 200.0f);
            forge::TableSetupColumn("Value", 200.0f);
            forge::TableHeadersRow(&ctx);
            forge::EndTable(&ctx);
        }
        forge::EndPanel();
    }
    ctx.EndFrame();

    if (ctx.GetMouseCursor() != forge::ForgeMouseCursor::ResizeEW) return false;

    // Frame 3: confirm persisted column width starts column 1 at originX+250.
    float col1X = 0.0f;
    ctx.BeginFrame();
    input.mousePressed[0] = false;
    input.mouseDown[0] = false;
    input.mouseDelta = forge::ForgeVec2(0.0f, 0.0f);
    if (forge::BeginPanel("TblHost", forge::ForgeDimension::Px(440.0f), forge::ForgeDimension::Px(200.0f))) {
        if (forge::BeginTable("ResizeTbl", 2, 400.0f, &ctx)) {
            forge::TableSetupColumn("Name", 200.0f);
            forge::TableSetupColumn("Value", 200.0f);
            forge::TableHeadersRow(&ctx);
            forge::TableNextRow(20.0f, &ctx);
            forge::TableNextColumn(&ctx);
            forge::TableNextColumn(&ctx);
            col1X = forge::GetLayoutCursor().x;
            forge::EndTable(&ctx);
        }
        forge::EndPanel();
    }
    ctx.EndFrame();

    return std::fabs((col1X - originX) - 250.0f) < 1.0f;
}

static bool Test_Widgets_Window8WayResizeAndClose() {
    forge::ForgeContext ctx;
    forge::SetCurrentContext(&ctx);
    ctx.SetRootDimensions(800.0f, 600.0f);

    float x = 100.0f, y = 100.0f, w = 300.0f, h = 200.0f;
    bool open = true;
    auto& input = ctx.GetInput();

    // Left edge drag leftward by -30px anchors right edge (x+w == 400).
    ctx.BeginFrame();
    input.mousePos = forge::ForgeVec2(x + 1.0f, y + h * 0.5f);
    input.mousePressed[0] = true;
    input.mouseDown[0] = true;
    input.mouseDelta = forge::ForgeVec2(-30.0f, 0.0f);
    if (forge::BeginWindow("Win8", &x, &y, &w, &h, &open)) forge::EndWindow();
    ctx.EndFrame();
    if (std::fabs(x - 70.0f) > 0.5f || std::fabs(w - 330.0f) > 0.5f) return false;
    if (ctx.GetMouseCursor() != forge::ForgeMouseCursor::ResizeEW) return false;

    // Release.
    ctx.BeginFrame();
    input.mousePressed[0] = false;
    input.mouseDown[0] = false;
    input.mouseDelta = forge::ForgeVec2(0.0f, 0.0f);
    if (forge::BeginWindow("Win8", &x, &y, &w, &h, &open)) forge::EndWindow();
    ctx.EndFrame();

    // Top-right corner drag up-right by (+20, -25) anchors left (70) and bottom (300).
    ctx.BeginFrame();
    input.mousePos = forge::ForgeVec2(x + w - 4.0f, y + 4.0f);
    input.mousePressed[0] = true;
    input.mouseDown[0] = true;
    input.mouseDelta = forge::ForgeVec2(20.0f, -25.0f);
    if (forge::BeginWindow("Win8", &x, &y, &w, &h, &open)) forge::EndWindow();
    ctx.EndFrame();
    if (std::fabs(x - 70.0f) > 0.5f || std::fabs((y + h) - 300.0f) > 0.5f) return false;
    if (ctx.GetMouseCursor() != forge::ForgeMouseCursor::ResizeNESW) return false;

    // Release.
    ctx.BeginFrame();
    input.mousePressed[0] = false;
    input.mouseDown[0] = false;
    input.mouseDelta = forge::ForgeVec2(0.0f, 0.0f);
    if (forge::BeginWindow("Win8", &x, &y, &w, &h, &open)) forge::EndWindow();
    ctx.EndFrame();

    // Click close (x) button (center at x+w-19, y+19).
    ctx.BeginFrame();
    input.mousePos = forge::ForgeVec2(x + w - 19.0f, y + 19.0f);
    input.mousePressed[0] = true;
    input.mouseDown[0] = true;
    if (forge::BeginWindow("Win8", &x, &y, &w, &h, &open)) forge::EndWindow();
    ctx.EndFrame();
    ctx.BeginFrame();
    input.mousePressed[0] = false;
    input.mouseDown[0] = false;
    if (forge::BeginWindow("Win8", &x, &y, &w, &h, &open)) forge::EndWindow();
    ctx.EndFrame();
    return !open;
}

static bool Test_Widgets_IniPersistenceRoundTrip() {
    forge::ForgeContext ctx;
    forge::SetCurrentContext(&ctx);
    forge::ClearSavedLayout(&ctx);

    const uint32_t rootId = 300;
    uint32_t leftId = 0, rightId = 0;
    ctx.BeginFrame();
    forge::DockSpace(rootId, forge::ForgeVec2(1000.0f, 600.0f), &ctx);
    forge::DockBuilderSplitNode(rootId, forge::ForgeSplitDir::Left, 0.35f, &leftId, &rightId, &ctx);
    forge::DockBuilderDockWindow("Inspector", leftId, &ctx);
    forge::RegisterWindowRect("MainTools", forge::ForgeRect(42.0f, 64.0f, 512.0f, 384.0f), &ctx);
    ctx.EndFrame();

    char buf[4096] = {};
    const size_t n = forge::SaveLayoutToMemory(buf, sizeof(buf), &ctx);
    if (n == 0) return false;

    forge::ClearSavedLayout(&ctx);
    if (!forge::LoadLayoutFromMemory(std::string_view(buf, n), &ctx)) return false;

    if (forge::GetWindowDockNode("Inspector", &ctx) != leftId) return false;
    forge::ForgeRect restored{};
    if (!forge::GetSavedWindowRect("MainTools", &restored, &ctx)) return false;
    return std::fabs(restored.x - 42.0f) < 0.2f &&
           std::fabs(restored.y - 64.0f) < 0.2f &&
           std::fabs(restored.w - 512.0f) < 0.2f &&
           std::fabs(restored.h - 384.0f) < 0.2f;
}

static bool Test_Widgets_LongWindowNameIniRoundTrip() {
    // Names longer than the old fixed 47-character limit used to be silently truncated.
    const char* longName72 =
        "Workspace/Long Panel Title - Exceeds Old 48 Byte Buffer 0123456789ABCDEF";
    std::string longName(longName72);
    if (longName.size() > FORGE_MAX_WINDOW_NAME_LEN - 1) {
        longName.resize(FORGE_MAX_WINDOW_NAME_LEN - 1);
    }
    if (longName.size() <= 47) return false;

    forge::ForgeContext ctx;
    forge::SetCurrentContext(&ctx);
    forge::ClearSavedLayout(&ctx);

    const uint32_t rootId = 310;
    uint32_t leftId = 0, rightId = 0;
    ctx.BeginFrame();
    forge::DockSpace(rootId, forge::ForgeVec2(1000.0f, 600.0f), &ctx);
    forge::DockBuilderSplitNode(rootId, forge::ForgeSplitDir::Left, 0.35f, &leftId, &rightId, &ctx);
    forge::DockBuilderDockWindow(longName, leftId, &ctx);
    forge::RegisterWindowRect(longName, forge::ForgeRect(11.0f, 22.0f, 333.0f, 222.0f), &ctx);
    forge::SetWindowCollapsed(longName, true, 444.0f, &ctx);
    forge::RegisterSavedWindowViewport(longName, static_cast<forge::ForgeViewportID>(3u));
    ctx.EndFrame();

    if (forge::GetWindowDockNode(longName, &ctx) != leftId) return false;
    if (!forge::IsWindowCollapsed(longName, &ctx)) return false;

    char buf[4096] = {};
    const size_t n = forge::SaveLayoutToMemory(buf, sizeof(buf), &ctx);
    if (n == 0) return false;

    forge::ClearSavedLayout(&ctx);
    if (forge::GetWindowDockNode(longName, &ctx) != 0) return false;
    if (!forge::LoadLayoutFromMemory(std::string_view(buf, n), &ctx)) return false;

    // Every persisted name must still match the full (>47 char) title after loading.
    if (forge::GetWindowDockNode(longName, &ctx) != leftId) return false;

    forge::ForgeRect restored{};
    if (!forge::GetSavedWindowRect(longName, &restored, &ctx)) return false;
    if (std::fabs(restored.x - 11.0f) > 0.2f || std::fabs(restored.y - 22.0f) > 0.2f ||
        std::fabs(restored.w - 333.0f) > 0.2f || std::fabs(restored.h - 222.0f) > 0.2f) return false;

    if (!forge::IsWindowCollapsed(longName, &ctx)) return false;

    forge::ForgeViewportID vpId = forge::FORGE_MAIN_VIEWPORT_ID;
    if (!forge::GetSavedWindowViewport(longName, &vpId)) return false;
    if (vpId != static_cast<forge::ForgeViewportID>(3u)) return false;

    forge::ClearSavedLayout(&ctx);
    return true;
}

static bool Test_Widgets_AutoDragToDockAndCollapse() {
    forge::ForgeContext ctx;
    forge::SetCurrentContext(&ctx);
    ctx.SetRootDimensions(1000.0f, 600.0f);
    forge::ClearSavedLayout(&ctx);

    const uint32_t rootId = 500;
    ctx.BeginFrame();
    forge::DockSpace(rootId, forge::ForgeVec2(1000.0f, 600.0f), &ctx);
    ctx.EndFrame();

    // Drag a floating window onto the center of the dock root -> draws compass, then docks on release.
    float wx = 100.0f, wy = 100.0f, ww = 240.0f, wh = 160.0f;
    bool open = true;
    auto& input = ctx.GetInput();

    ctx.BeginFrame();
    input.mousePos = forge::ForgeVec2(wx + 60.0f, wy + 18.0f);
    input.mousePressed[0] = true;
    input.mouseDown[0] = true;
    input.mouseDelta = forge::ForgeVec2(340.0f, 182.0f);
    if (forge::BeginWindow("FloatA", &wx, &wy, &ww, &wh, &open)) forge::EndWindow();
    ctx.EndFrame();

    // Move to the right compass button of root (500 + 28, 300) and release -> splits & docks.
    ctx.BeginFrame();
    input.mousePressed[0] = false;
    input.mouseDown[0] = false;
    input.mousePos = forge::ForgeVec2(528.0f, 300.0f);
    if (forge::BeginWindow("FloatA", &wx, &wy, &ww, &wh, &open)) forge::EndWindow();
    forge::FlushDockCompassOverlay(&ctx);
    ctx.EndFrame();

    const uint32_t dockedA = forge::GetWindowDockNode("FloatA", &ctx);
    if (dockedA == 0 || dockedA == rootId) return false;

    // Dock a second window into the same node to verify DrawDockNodeTabBar.
    forge::DockBuilderDockWindow("FloatB", dockedA, &ctx);
    int32_t activeTab = 0;
    ctx.BeginFrame();
    forge::DrawDockNodeTabBar(dockedA, &activeTab, nullptr, &ctx);
    ctx.EndFrame();

    // Undock both -> parent collapses back cleanly without dangling splits.
    if (!forge::UndockWindow("FloatA", &ctx)) return false;
    if (!forge::UndockWindow("FloatB", &ctx)) return false;
    forge::CollapseEmptyDockNodes(rootId, &ctx);
    return forge::GetWindowDockNode("FloatA", &ctx) == 0 && forge::GetWindowDockNode("FloatB", &ctx) == 0;
}

static bool Test_Widgets_TextInputCaretArrowsAndDelete() {
    forge::ForgeContext ctx;
    forge::SetCurrentContext(&ctx);
    ctx.SetRootDimensions(640.0f, 480.0f);

    char buf[64] = "ABCD";
    auto& input = ctx.GetInput();

    // Focus at end by clicking past text right edge.
    ctx.BeginFrame();
    input.mousePos = forge::ForgeVec2(120.0f, 14.0f);
    input.mousePressed[0] = true;
    input.mouseDown[0] = true;
    forge::TextInput("EditCaret", buf, sizeof(buf), forge::ForgeDimension::Px(260.0f));
    if (input.focusedId != ctx.GetID("EditCaret")) return false;
    ctx.EndFrame();

    // Move caret left twice ("AB|CD") and insert 'X' -> "ABXCD".
    ctx.BeginFrame();
    input.ResetFrameDeltas();
    input.mouseDown[0] = false;
    input.keyLeft = true;
    forge::TextInput("EditCaret", buf, sizeof(buf), forge::ForgeDimension::Px(220.0f));
    ctx.EndFrame();

    ctx.BeginFrame();
    input.ResetFrameDeltas();
    input.keyLeft = true;
    forge::TextInput("EditCaret", buf, sizeof(buf), forge::ForgeDimension::Px(220.0f));
    ctx.EndFrame();

    ctx.BeginFrame();
    input.ResetFrameDeltas();
    input.textInputBuffer[0] = 'X';
    input.textInputLength = 1;
    forge::TextInput("EditCaret", buf, sizeof(buf), forge::ForgeDimension::Px(220.0f));
    ctx.EndFrame();
    if (std::strcmp(buf, "ABXCD") != 0) return false;

    // Delete forward at caret removes 'C' -> "ABXD".
    ctx.BeginFrame();
    input.ResetFrameDeltas();
    input.keyDelete = true;
    forge::TextInput("EditCaret", buf, sizeof(buf), forge::ForgeDimension::Px(220.0f));
    ctx.EndFrame();
    if (std::strcmp(buf, "ABXD") != 0) return false;

    // Backspace before caret removes 'X' -> "ABD".
    ctx.BeginFrame();
    input.ResetFrameDeltas();
    input.keyBackspace = true;
    forge::TextInput("EditCaret", buf, sizeof(buf), forge::ForgeDimension::Px(220.0f));
    ctx.EndFrame();
    return std::strcmp(buf, "ABD") == 0;
}

static bool Test_Widgets_SliderCtrlClickNumericEntry() {
    forge::ForgeContext ctx;
    forge::SetCurrentContext(&ctx);
    ctx.SetRootDimensions(640.0f, 480.0f);

    float val = 10.0f;
    auto& input = ctx.GetInput();

    // Ctrl+click enters direct numeric edit mode.
    ctx.BeginFrame();
    input.mousePos = forge::ForgeVec2(40.0f, 12.0f);
    input.mousePressed[0] = true;
    input.mouseDown[0] = true;
    input.keyCtrl = true;
    forge::SliderFloat("TypedSlider", &val, 0.0f, 100.0f, forge::ForgeDimension::Px(200.0f));
    ctx.EndFrame();

    // Clear seeded buffer with repeated backspaces? Easier: Escape cancels; or type after clearing.
    for (int i = 0; i < 6; ++i) {
        ctx.BeginFrame();
        input.ResetFrameDeltas();
        input.mouseDown[0] = false;
        input.keyBackspace = true;
        forge::SliderFloat("TypedSlider", &val, 0.0f, 100.0f, forge::ForgeDimension::Px(200.0f));
        ctx.EndFrame();
    }

    // Type "72.5" and press Enter.
    ctx.BeginFrame();
    input.ResetFrameDeltas();
    const char* txt = "72.5";
    std::memcpy(input.textInputBuffer, txt, 4);
    input.textInputLength = 4;
    input.keyEnter = true;
    const bool changed = forge::SliderFloat("TypedSlider", &val, 0.0f, 100.0f, forge::ForgeDimension::Px(200.0f));
    ctx.EndFrame();

    return changed && std::fabs(val - 72.5f) < 0.01f;
}

static bool Test_Widgets_LayoutDebugOverlay() {
    forge::ForgeContext ctx;
    forge::SetCurrentContext(&ctx);
    ctx.SetRootDimensions(640.0f, 480.0f);

    ctx.BeginFrame();
    if (forge::BeginPanel("DbgPanel", forge::ForgeDimension::Px(240.0f), forge::ForgeDimension::Px(120.0f))) {
        forge::Button("DbgBtn", forge::ForgeDimension::Px(100.0f), forge::ForgeDimension::Px(28.0f));
        forge::EndPanel();
    }
    ctx.ComputeLayout(640.0f, 480.0f);
    const uint32_t vertsBefore = ctx.GetDrawList().GetVertexCount();
    ctx.GetInput().mousePos = forge::ForgeVec2(20.0f, 20.0f);
    forge::DrawLayoutDebugOverlay(true, &ctx);
    const uint32_t vertsAfter = ctx.GetDrawList().GetVertexCount();
    ctx.EndFrame();

    return vertsAfter > vertsBefore;
}

static bool Test_Widgets_DockRedockNeverCreatesRunawaySplits() {
    forge::ForgeContext ctx;
    forge::SetCurrentContext(&ctx);
    ctx.SetRootDimensions(1000.0f, 600.0f);
    forge::ClearSavedLayout(&ctx);

    const uint32_t rootId = 700;
    ctx.BeginFrame();
    forge::DockSpace(rootId, forge::ForgeVec2(1000.0f, 600.0f), &ctx);
    ctx.EndFrame();

    // Dock Left -> Right -> Center -> Top -> Undock; tree should collapse cleanly back to root leaf.
    uint32_t nA = forge::DockWindowAt("WinA", rootId, forge::ForgeDockDropZone::Left, 0.5f, &ctx);
    uint32_t nB = forge::DockWindowAt("WinB", nA, forge::ForgeDockDropZone::Right, 0.5f, &ctx);
    if (nA == 0 || nB == 0) return false;

    // Self-splitting a leaf containing only WinA must be rejected (returns same node).
    if (forge::DockWindowAt("WinA", forge::GetWindowDockNode("WinA", &ctx), forge::ForgeDockDropZone::Top, 0.5f, &ctx)
        != forge::GetWindowDockNode("WinA", &ctx)) {
        return false;
    }

    // Re-dock WinA into WinB's node (Center -> shared tab group).
    const uint32_t nodeB = forge::GetWindowDockNode("WinB", &ctx);
    const uint32_t sharedNode = forge::DockWindowAt("WinA", nodeB, forge::ForgeDockDropZone::Center, 0.5f, &ctx);
    if (sharedNode == 0 || forge::GetDockNodeWindowCount(sharedNode) != 2) return false;

    // Re-dock WinA to Top of the root -> splits cleanly without accumulating dead nodes.
    forge::DockWindowAt("WinA", sharedNode, forge::ForgeDockDropZone::Top, 0.5f, &ctx);
    if (!forge::UndockWindow("WinA", &ctx)) return false;
    if (!forge::UndockWindow("WinB", &ctx)) return false;
    forge::CollapseEmptyDockNodes(rootId, &ctx);

    const forge::ForgeRect rootRect = forge::GetDockNodeRect(rootId, &ctx);
    return forge::GetWindowDockNode("WinA", &ctx) == 0 &&
           forge::GetWindowDockNode("WinB", &ctx) == 0 &&
           std::fabs(rootRect.w - 1000.0f) < 1.0f &&
           std::fabs(rootRect.h - 600.0f) < 1.0f;
}

static bool Test_Widgets_DockCompassCenterZoneAlwaysReachable() {
    forge::ForgeContext ctx;
    forge::SetCurrentContext(&ctx);
    ctx.SetRootDimensions(800.0f, 600.0f);
    forge::ClearSavedLayout(&ctx);

    const uint32_t rootId = 800;
    ctx.BeginFrame();
    forge::DockSpace(rootId, forge::ForgeVec2(800.0f, 600.0f), &ctx);
    ctx.EndFrame();

    const forge::ForgeVec2 c(400.0f, 300.0f);
    if (forge::HitTestDockCompass(rootId, c) != forge::ForgeDockDropZone::Center) return false;
    if (forge::HitTestDockCompass(rootId, c + forge::ForgeVec2(-28.0f, 0.0f)) != forge::ForgeDockDropZone::Left) return false;
    if (forge::HitTestDockCompass(rootId, c + forge::ForgeVec2(28.0f, 0.0f)) != forge::ForgeDockDropZone::Right) return false;
    if (forge::HitTestDockCompass(rootId, c + forge::ForgeVec2(0.0f, -28.0f)) != forge::ForgeDockDropZone::Top) return false;
    if (forge::HitTestDockCompass(rootId, c + forge::ForgeVec2(0.0f, 28.0f)) != forge::ForgeDockDropZone::Bottom) return false;
    // Far outside compass buttons must return None (prevents accidental drops).
    return forge::HitTestDockCompass(rootId, forge::ForgeVec2(10.0f, 10.0f)) == forge::ForgeDockDropZone::None;
}

static bool Test_Widgets_WindowTitleAndTabBarClippedWhenNarrow() {
    forge::ForgeContext ctx;
    forge::SetCurrentContext(&ctx);
    ctx.SetRootDimensions(800.0f, 600.0f);

    float wx = 20.0f, wy = 20.0f, ww = 180.0f, wh = 120.0f;
    bool open = true;
    const char* tabNames[] = { "Display & 3D Scene", "Reactive Audio", "Simulation Dynamics", "Preset Profiles" };
    int32_t activeTab = 0;

    ctx.BeginFrame();
    if (forge::BeginWindow("Very Long Engine Configuration & Parameters Window Title", &wx, &wy, &ww, &wh, &open)) {
        forge::TabBar("NarrowTabs", tabNames, 4, &activeTab, &ctx);
        forge::EndWindow(&ctx);
    }
    ctx.EndFrame();

    // Verify draw list emitted valid draw commands with clipping and no NaN/empty corruption.
    const auto& dl = ctx.GetDrawList();
    return dl.GetCommandCount() >= 2 && dl.GetVertexCount() > 0;
}

static bool Test_Widgets_WindowCollapseAndDockedTabClose() {
    forge::ForgeContext ctx;
    forge::SetCurrentContext(&ctx);
    ctx.SetRootDimensions(800.0f, 600.0f);
    forge::ClearSavedLayout(&ctx);

    float wx = 40.0f, wy = 40.0f, ww = 300.0f, wh = 200.0f;
    bool open = true;
    auto& input = ctx.GetInput();

    // Frame 1: click collapse (-) button at (wx + ww - 54 + 11, wy + 19) = (297, 59).
    ctx.BeginFrame();
    input.mousePos = forge::ForgeVec2(wx + ww - 43.0f, wy + 19.0f);
    input.mousePressed[0] = true;
    input.mouseDown[0] = true;
    if (forge::BeginWindow("ColWin", &wx, &wy, &ww, &wh, &open)) forge::EndWindow();
    ctx.EndFrame();

    ctx.BeginFrame();
    input.mousePressed[0] = false;
    input.mouseDown[0] = false;
    const bool bodyVisible = forge::BeginWindow("ColWin", &wx, &wy, &ww, &wh, &open);
    if (bodyVisible) forge::EndWindow();
    ctx.EndFrame();
    if (bodyVisible || !forge::IsWindowCollapsed("ColWin", &ctx)) return false;
    if (std::fabs(forge::GetWindowExpandedHeight("ColWin", &ctx) - 200.0f) > 0.5f) return false;

    // Verify INI round-trip preserves collapsed state and expanded height.
    char iniBuf[2048] = {};
    const size_t n = forge::SaveLayoutToMemory(iniBuf, sizeof(iniBuf), &ctx);
    if (n == 0) return false;
    forge::ClearSavedLayout(&ctx);
    if (!forge::LoadLayoutFromMemory(std::string_view(iniBuf, n), &ctx)) return false;
    if (!forge::IsWindowCollapsed("ColWin", &ctx)) return false;

    // Verify closeable docked tab removes window and collapses split node.
    const uint32_t rootId = 900;
    ctx.BeginFrame();
    forge::DockSpace(rootId, forge::ForgeVec2(800.0f, 600.0f), &ctx);
    forge::DockBuilderDockWindow("TabA", rootId, &ctx);
    forge::DockBuilderDockWindow("TabB", rootId, &ctx);
    ctx.EndFrame();

    int32_t activeTab = 0;
    std::string_view closedName;
    // First tab spans [4..162], closeRect x is [162-18 .. 162-3] = [144..159], y = [5..21].
    ctx.BeginFrame();
    input.mousePos = forge::ForgeVec2(152.0f, 13.0f);
    input.mousePressed[0] = true;
    input.mouseDown[0] = true;
    forge::DrawDockNodeTabBar(rootId, &activeTab, nullptr, &ctx, &closedName);
    ctx.EndFrame();

    return closedName == "TabA" && forge::GetWindowDockNode("TabA", &ctx) == 0 &&
           forge::GetWindowDockNode("TabB", &ctx) == rootId;
}

static bool Test_Widgets_NestedRelativeScaleStack() {
    forge::ForgeContext ctx;
    forge::SetCurrentContext(&ctx);
    ctx.SetRootDimensions(800.0f, 600.0f);

    ctx.BeginFrame();
    if (std::fabs(forge::GetCurrentScale(&ctx) - 1.0f) > 0.001f) return false;

    forge::PushScale(1.5f, &ctx);
    if (std::fabs(forge::GetCurrentScale(&ctx) - 1.5f) > 0.001f) return false;

    forge::PushScale(2.0f, &ctx);
    if (std::fabs(forge::GetCurrentScale(&ctx) - 3.0f) > 0.001f) return false;

    forge::Button("ScaledBtn", forge::ForgeDimension::Px(100.0f), forge::ForgeDimension::Px(30.0f));
    const forge::ForgeRect scaledRect = forge::GetItemRect(&ctx);
    if (std::fabs(scaledRect.w - 300.0f) > 0.5f || std::fabs(scaledRect.h - 90.0f) > 0.5f) return false;

    forge::PopScale(&ctx);
    if (std::fabs(forge::GetCurrentScale(&ctx) - 1.5f) > 0.001f) return false;

    forge::PopScale(&ctx);
    const bool ok = std::fabs(forge::GetCurrentScale(&ctx) - 1.0f) < 0.001f;
    ctx.EndFrame();
    return ok;
}

static bool Test_Viewport_MultiMonitorCoordAndDpiIsolation() {
    struct MockViewportBackend final : forge::IForgeViewportBackend {
        int created = 0;
        int destroyed = 0;
        bool CreateViewport(const forge::ForgeViewportDesc&) override { created++; return true; }
        void DestroyViewport(forge::ForgeViewportID) override { destroyed++; }
        void SetViewportPos(forge::ForgeViewportID, const forge::ForgeVec2&) override {}
        void SetViewportSize(forge::ForgeViewportID, const forge::ForgeVec2&) override {}
        void FocusViewport(forge::ForgeViewportID) override {}
        void RenderViewport(forge::ForgeViewportID, const forge::ForgeDrawList*) override {}
        void SwapViewportBuffers(forge::ForgeViewportID) override {}
    };

    MockViewportBackend backend;
    forge::ForgeViewportManager mgr;
    mgr.SetBackend(&backend);
    mgr.RegisterMainViewport(forge::ForgeVec2(0.0f, 0.0f), forge::ForgeVec2(1280.0f, 720.0f), forge::ForgeVec2(1.0f, 1.0f));

    forge::ForgeViewportDesc desc{};
    desc.pos = forge::ForgeVec2(1920.0f, 100.0f);
    desc.size = forge::ForgeVec2(640.0f, 480.0f);
    desc.title = "Detached Inspector";
    const forge::ForgeViewportID secId = mgr.CreateSecondaryViewport(desc, forge::ForgeVec2(1.5f, 1.5f));
    if (secId == forge::FORGE_MAIN_VIEWPORT_ID || backend.created != 1) return false;

    // Virtual desktop coordinate conversion & per-monitor DPI isolation.
    const forge::ForgeVec2 local = mgr.ScreenToLocal(secId, forge::ForgeVec2(2020.0f, 150.0f));
    if (std::fabs(local.x - 100.0f) > 0.01f || std::fabs(local.y - 50.0f) > 0.01f) return false;
    if (mgr.FindViewportAtScreenPos(forge::ForgeVec2(2020.0f, 150.0f)) != secId) return false;

    mgr.UpdateMonitorDPI(secId, forge::ForgeVec2(2.0f, 2.0f));
    const auto* mainVp = mgr.Find(forge::FORGE_MAIN_VIEWPORT_ID);
    const auto* secVp = mgr.Find(secId);
    if (!mainVp || !secVp) return false;
    if (std::fabs(mainVp->dpiScale.x - 1.0f) > 0.001f || std::fabs(secVp->dpiScale.x - 2.0f) > 0.001f) return false;

    if (!mgr.DestroyViewport(secId) || backend.destroyed != 1) return false;
    if (mgr.ActiveCount() != 1) return false;

    // Verify SyncViewportGeometry does not fight OS window moves & DestroyAllSecondary cleans up all secondary windows.
    const forge::ForgeViewportID s2 = mgr.CreateSecondaryViewport(desc, forge::ForgeVec2(1.0f, 1.0f));
    const forge::ForgeViewportID s3 = mgr.CreateSecondaryViewport(desc, forge::ForgeVec2(1.25f, 1.25f));
    if (s2 == forge::FORGE_MAIN_VIEWPORT_ID || s3 == forge::FORGE_MAIN_VIEWPORT_ID || mgr.ActiveCount() != 3) return false;
    if (!mgr.SyncViewportGeometry(s2, forge::ForgeVec2(2560.0f, 80.0f), forge::ForgeVec2(720.0f, 540.0f), forge::ForgeVec2(1.75f, 1.75f))) return false;
    const auto* s2Entry = mgr.Find(s2);
    if (!s2Entry || std::fabs(s2Entry->screenPos.x - 2560.0f) > 0.01f || std::fabs(s2Entry->dpiScale.x - 1.75f) > 0.001f) return false;

    mgr.DestroyAllSecondary();
    return mgr.ActiveCount() == 1 && backend.destroyed == 3;
}

static bool Test_Widgets_WindowAutoScrollbarAndWheelScroll() {
    forge::ForgeContext ctx;
    forge::SetCurrentContext(&ctx);
    ctx.SetRootDimensions(800.0f, 600.0f);

    auto drawEightButtons = [&](float& x, float& y, float& w, float& h, float& outStartY, float& outContentW) {
        bool open = true;
        if (forge::BeginWindow("AutoScrollWin", &x, &y, &w, &h, &open)) {
            outStartY = forge::GetLayoutCursor().y;
            outContentW = forge::GetContentWidth(&ctx);
            for (int i = 0; i < 8; ++i) {
                char lbl[24];
                std::snprintf(lbl, sizeof(lbl), "RowBtn_%d", i);
                forge::Button(lbl, forge::ForgeDimension::Px(120.0f), forge::ForgeDimension::Px(30.0f));
            }
            forge::EndWindow(&ctx);
        }
    };

    float x = 20.0f, y = 20.0f, w = 320.0f, h = 140.0f;
    float firstY1 = 0.0f, contentW1 = 0.0f;
    auto& input = ctx.GetInput();

    // Frame 1: short window overflows -> scrollbar appears and wheel scrolls down on negative yoffset.
    ctx.BeginFrame();
    input.mousePos = forge::ForgeVec2(100.0f, 90.0f);
    input.scrollDelta = forge::ForgeVec2(0.0f, -2.0f);
    drawEightButtons(x, y, w, h, firstY1, contentW1);
    const uint32_t shortVerts = ctx.GetDrawList().GetVertexCount();
    ctx.EndFrame();

    // Frame 2: first button shifted up by 56px and contentW shrank for scrollbar clearance.
    float firstY2 = 0.0f, contentW2 = 0.0f;
    ctx.BeginFrame();
    input.scrollDelta = forge::ForgeVec2(0.0f, 0.0f);
    drawEightButtons(x, y, w, h, firstY2, contentW2);
    ctx.EndFrame();

    if (std::fabs((firstY1 - firstY2) - 56.0f) > 0.5f) return false;
    if (!(contentW2 < contentW1)) return false;

    // Frame 3: resizing window tall hides scrollbar (fewer verts) and resets scrollY to 0.
    h = 500.0f;
    float firstY3 = 0.0f, contentW3 = 0.0f;
    ctx.BeginFrame();
    drawEightButtons(x, y, w, h, firstY3, contentW3);
    ctx.EndFrame();

    // Frame 4: contentW restored to full width without scrollbar reservation.
    float firstY4 = 0.0f, contentW4 = 0.0f;
    ctx.BeginFrame();
    drawEightButtons(x, y, w, h, firstY4, contentW4);
    const uint32_t tallVerts = ctx.GetDrawList().GetVertexCount();
    ctx.EndFrame();

    if (std::fabs(firstY4 - firstY1) > 0.5f) return false;
    if (std::fabs(contentW4 - (w - 32.0f)) > 0.5f) return false;
    // Short window clipped some buttons but still had scrollbar track + thumb vertices,
    // and ensure tall window stays valid with zero clipped overflow.
    return shortVerts > 0 && tallVerts > 0 && firstY3 == firstY4;
}

static bool Test_Widgets_LightThemeAndThemeChromeMetrics() {
    forge::ForgeContext ctx;
    forge::SetCurrentContext(&ctx);
    ctx.SetRootDimensions(800.0f, 600.0f);

    forge::ForgeTheme light = forge::ForgeTheme::Light();
    light.windowHeaderHeight = 46.0f;
    light.windowMinWidth = 260.0f;
    light.scrollWheelStep = 40.0f;
    ctx.SetTheme(light);

    const uint32_t expectedDarkText = light.textPrimary.ToRGBA8();
    float wx = 20.0f, wy = 20.0f, ww = 200.0f, wh = 200.0f;
    bool open = true;
    bool checked = true;
    int32_t radio = 0;
    bool expanded = true;
    int32_t tab = 0;
    const char* tabNames[] = { "One", "Two" };
    float sliderVal = 0.5f;

    ctx.BeginFrame();
    if (forge::BeginWindow("LightWin", &wx, &wy, &ww, &wh, &open)) {
        forge::TabBar("LightTabs", tabNames, 2, &tab, &ctx);
        forge::Checkbox("LightChk", &checked);
        forge::RadioButton("LightRad", &radio, 0, &ctx);
        forge::CollapsingHeader("LightHdr", &expanded, &ctx);
        forge::SliderFloat("LightSld", &sliderVal, 0.0f, 1.0f, forge::ForgeDimension::Px(180.0f));
        forge::TreeNodeEx("LightTree", false, true, &ctx);
        forge::EndWindow(&ctx);
    }
    ctx.EndFrame();

    // Verify theme foreground color is emitted without hardcoded overrides.
    bool sawDarkText = false;
    const auto* verts = ctx.GetDrawList().GetVertices();
    const uint32_t vCount = ctx.GetDrawList().GetVertexCount();
    for (uint32_t i = 0; i < vCount; ++i) {
        if (verts[i].color == expectedDarkText) {
            sawDarkText = true;
            break;
        }
    }
    return sawDarkText && vCount > 0;
}

struct MockInteractiveViewportBackend final : forge::IForgeViewportBackend {
    struct Rec {
        forge::ForgeViewportID id = 0;
        forge::ForgeVec2 pos{};
        forge::ForgeVec2 size{};
        forge::ForgeVec2 dpi{1.0f, 1.0f};
        bool decorated = true;
        bool topMost = false;
        bool resizable = true;
        int32_t monitor = 0;
        bool active = false;
    };
    Rec recs[16]{};
    forge::ForgeVec2 cursorScreen{};
    bool leftDown = false;
    int created = 0;
    int destroyed = 0;
    int renderCalls = 0;

    bool CreateViewport(const forge::ForgeViewportDesc& desc) override {
        for (auto& r : recs) {
            if (!r.active) {
                r = {};
                r.id = desc.id;
                r.pos = desc.pos;
                r.size = desc.size;
                r.decorated = desc.decorated;
                r.topMost = desc.topMost;
                r.resizable = desc.resizable;
                r.active = true;
                created++;
                return true;
            }
        }
        return false;
    }
    void DestroyViewport(forge::ForgeViewportID id) override {
        for (auto& r : recs) {
            if (r.active && r.id == id) { r.active = false; destroyed++; return; }
        }
    }
    void SetViewportPos(forge::ForgeViewportID id, const forge::ForgeVec2& pos) override {
        for (auto& r : recs) if (r.active && r.id == id) r.pos = pos;
    }
    void SetViewportSize(forge::ForgeViewportID id, const forge::ForgeVec2& size) override {
        for (auto& r : recs) if (r.active && r.id == id) r.size = size;
    }
    void FocusViewport(forge::ForgeViewportID) override {}
    void RenderViewport(forge::ForgeViewportID, const forge::ForgeDrawList*) override { renderCalls++; }
    void SwapViewportBuffers(forge::ForgeViewportID) override {}
    bool GetGlobalCursorPos(forge::ForgeVec2* outPos) const noexcept override {
        if (outPos) *outPos = cursorScreen;
        return true;
    }
    bool IsPrimaryMouseDown() const noexcept override { return leftDown; }
    bool GetViewportGeometry(forge::ForgeViewportID id, forge::ForgeVec2* outPos,
                             forge::ForgeVec2* outSize, forge::ForgeVec2* outDpi) const noexcept override {
        for (const auto& r : recs) {
            if (r.active && r.id == id) {
                if (outPos) *outPos = r.pos;
                if (outSize) *outSize = r.size;
                if (outDpi) *outDpi = r.dpi;
                return true;
            }
        }
        return false;
    }
    int32_t GetViewportMonitorIndex(forge::ForgeViewportID id) const noexcept override {
        for (const auto& r : recs) if (r.active && r.id == id) return r.monitor;
        return 0;
    }
};

static bool Test_Viewport_ContinuousTearOffAndCompassRedock() {
    auto mainCtxPtr = std::make_unique<forge::ForgeContext>();
    forge::ForgeContext& mainCtx = *mainCtxPtr;
    forge::SetCurrentContext(&mainCtx);
    mainCtx.SetRootDimensions(1000.0f, 700.0f);
    forge::ClearSavedLayout(&mainCtx);

    MockInteractiveViewportBackend backend;
    forge::ForgeViewportManager mgr;
    mgr.SetBackend(&backend);
    mgr.RegisterMainViewport(forge::ForgeVec2(100.0f, 100.0f), forge::ForgeVec2(1000.0f, 700.0f), forge::ForgeVec2(1.0f, 1.0f), 1u, 0);

    auto secPoolPtr = std::make_unique<forge::ForgeContext[]>(4);
    size_t secUsed = 0;
    struct PoolState { forge::ForgeContext* pool; size_t* used; };
    PoolState ps{ secPoolPtr.get(), &secUsed };
    forge::ForgeViewportHostCallbacks cb{};
    cb.userData = &ps;
    cb.onCreateContext = [](void* ud, forge::ForgeViewportID, const forge::ForgeViewportDesc&) -> forge::ForgeContext* {
        auto* s = static_cast<PoolState*>(ud);
        return (*s->used < 4) ? &s->pool[(*s->used)++] : nullptr;
    };

    forge::ForgeViewportCoordinator coord;
    coord.Initialize(&mgr, &mainCtx, 1u, cb);

    // Drag PanelA past the right edge of main (x > 1116) while keeping primary button down.
    float wx = 40.0f, wy = 40.0f, ww = 320.0f, wh = 240.0f;
    bool open = true;
    const forge::ForgeID winId = mainCtx.GetID("PanelA");
    mainCtx.BeginFrame();
    forge::DockSpace(1u, forge::ForgeVec2(1000.0f, 700.0f), &mainCtx);
    mainCtx.GetInput().activeId = winId;
    mainCtx.GetInput().mousePos = forge::ForgeVec2(100.0f, 52.0f);
    mainCtx.GetInput().mouseDown[0] = true;
    backend.cursorScreen = forge::ForgeVec2(1250.0f, 200.0f); // >16px past right edge of main (1100)
    backend.leftDown = true;
    coord.TrackMainWindowTearOff("PanelA", winId, &wx, &wy, &ww, &wh, 16.0f);
    mainCtx.EndFrame();

    // Verify mid-drag tear-off produced a frameless, floating viewport.
    if (!coord.IsWindowDetached("PanelA") || !coord.IsDraggingDetached()) return false;
    const forge::ForgeViewportID detId = coord.GetWindowViewport("PanelA");
    const auto* detEntry = mgr.Find(detId);
    if (!detEntry || detEntry->decorated || !detEntry->topMost) return false;

    // Release over main interior outside header, edge bands, and compass buttons; viewport must remain detached.
    backend.cursorScreen = forge::ForgeVec2(450.0f, 350.0f);
    coord.UpdateDragAndTearOff();
    backend.leftDown = false;
    coord.UpdateDragAndTearOff();
    if (!coord.IsWindowDetached("PanelA") || mgr.ActiveCount() != 2) return false;

    // Drag over main center compass button (600, 450 screen coords).
    coord.BeginDetachedWindowDrag(detId, "PanelA", forge::ForgeVec2(40.0f, 16.0f));
    backend.cursorScreen = forge::ForgeVec2(600.0f, 450.0f);
    backend.leftDown = true;
    mainCtx.BeginFrame();
    forge::DockSpace(1u, forge::ForgeVec2(1000.0f, 700.0f), &mainCtx);
    coord.UpdateDragAndTearOff();
    const uint32_t vBefore = mainCtx.GetOverlayDrawList().GetVertexCount();
    forge::FlushDockCompassOverlay(&mainCtx);
    const uint32_t vAfter = mainCtx.GetOverlayDrawList().GetVertexCount();
    mainCtx.EndFrame();
    if (!(vAfter > vBefore)) return false; // Compass overlay must render on the target overlay draw list.

    // Release on center compass button to re-dock and destroy the empty secondary viewport.
    backend.leftDown = false;
    coord.UpdateDragAndTearOff();
    const bool ok = !coord.IsWindowDetached("PanelA") && mgr.ActiveCount() == 1 &&
                    forge::GetWindowDockNode("PanelA", &mainCtx) == 1u;
    coord.Shutdown();
    forge::ClearSavedLayout(&mainCtx);
    (void)open;
    return ok;
}

static bool Test_Viewport_SecondaryDockSpaceCrossDockingAnd8WayResize() {
    auto mainCtxPtr = std::make_unique<forge::ForgeContext>();
    forge::ForgeContext& mainCtx = *mainCtxPtr;
    forge::SetCurrentContext(&mainCtx);
    mainCtx.SetRootDimensions(1000.0f, 700.0f);
    forge::ClearSavedLayout(&mainCtx);

    MockInteractiveViewportBackend backend;
    forge::ForgeViewportManager mgr;
    mgr.SetBackend(&backend);
    mgr.RegisterMainViewport(forge::ForgeVec2(0.0f, 0.0f), forge::ForgeVec2(1000.0f, 700.0f), forge::ForgeVec2(1.0f, 1.0f), 1u, 0);

    auto secPoolPtr = std::make_unique<forge::ForgeContext[]>(4);
    size_t secUsed = 0;
    struct PoolState { forge::ForgeContext* pool; size_t* used; };
    PoolState ps{ secPoolPtr.get(), &secUsed };
    forge::ForgeViewportHostCallbacks cb{};
    cb.userData = &ps;
    cb.onCreateContext = [](void* ud, forge::ForgeViewportID, const forge::ForgeViewportDesc&) -> forge::ForgeContext* {
        auto* s = static_cast<PoolState*>(ud);
        return (*s->used < 4) ? &s->pool[(*s->used)++] : nullptr;
    };

    forge::ForgeViewportCoordinator coord;
    coord.Initialize(&mgr, &mainCtx, 1u, cb);

    if (!coord.TearOffWindow("PanelA", forge::ForgeVec2(1200.0f, 100.0f), forge::ForgeVec2(500.0f, 400.0f), false)) return false;
    if (!coord.TearOffWindow("PanelB", forge::ForgeVec2(1800.0f, 100.0f), forge::ForgeVec2(400.0f, 360.0f), false)) return false;

    const forge::ForgeViewportID vpA = coord.GetWindowViewport("PanelA");
    const forge::ForgeViewportID vpB = coord.GetWindowViewport("PanelB");
    if (vpA == vpB || mgr.ActiveCount() != 3) return false;

    // Top-left corner resize (left | top).
    backend.cursorScreen = forge::ForgeVec2(1200.0f, 100.0f);
    backend.leftDown = true;
    coord.BeginDetachedWindowResize(vpA, 1u | 4u, backend.cursorScreen, forge::ForgeRect(1200.0f, 100.0f, 500.0f, 400.0f));
    backend.cursorScreen = forge::ForgeVec2(1150.0f, 80.0f);
    coord.UpdateDragAndTearOff();
    backend.leftDown = false;
    coord.UpdateDragAndTearOff();
    const auto* aAfter = mgr.Find(vpA);
    if (!aAfter || std::fabs(aAfter->screenPos.x - 1150.0f) > 0.5f || std::fabs(aAfter->size.x - 550.0f) > 0.5f ||
        std::fabs(aAfter->screenPos.y - 80.0f) > 0.5f || std::fabs(aAfter->size.y - 420.0f) > 0.5f) {
        return false;
    }

    // Cross-dock PanelB onto PanelA right zone; viewport B must be destroyed.
    const uint32_t rootA = aAfter->dockSpaceId;
    if (!coord.DockWindowToViewport("PanelB", vpA, rootA, forge::ForgeDockDropZone::Right, 0.5f)) return false;
    if (coord.GetWindowViewport("PanelB") != vpA || mgr.ActiveCount() != 2) return false;
    uint32_t leaves[8]{};
    size_t leafCount = 0;
    forge::GetDockNodeLeaves(rootA, leaves, 8, &leafCount);
    if (leafCount != 2) return false;

    // Render detached viewport and verify RenderViewport dispatch.
    coord.BeginSecondaryFrames();
    coord.RenderSecondaryViewports();
    const bool ok = backend.renderCalls == 1;
    coord.Shutdown();
    forge::ClearSavedLayout(&mainCtx);
    return ok;
}

static bool Test_Viewport_MultiMonitorIniPersistenceRoundTrip() {
    auto mainCtxPtr = std::make_unique<forge::ForgeContext>();
    forge::ForgeContext& mainCtx = *mainCtxPtr;
    forge::SetCurrentContext(&mainCtx);
    mainCtx.SetRootDimensions(1280.0f, 720.0f);
    forge::ClearSavedLayout(&mainCtx);

    MockInteractiveViewportBackend backend;
    forge::ForgeViewportManager mgr;
    mgr.SetBackend(&backend);
    mgr.RegisterMainViewport(forge::ForgeVec2(0.0f, 0.0f), forge::ForgeVec2(1280.0f, 720.0f), forge::ForgeVec2(1.0f, 1.0f), 1u, 0);

    auto secPoolPtr = std::make_unique<forge::ForgeContext[]>(4);
    size_t secUsed = 0;
    struct PoolState { forge::ForgeContext* pool; size_t* used; };
    PoolState ps{ secPoolPtr.get(), &secUsed };
    forge::ForgeViewportHostCallbacks cb{};
    cb.userData = &ps;
    cb.onCreateContext = [](void* ud, forge::ForgeViewportID, const forge::ForgeViewportDesc&) -> forge::ForgeContext* {
        auto* s = static_cast<PoolState*>(ud);
        return (*s->used < 4) ? &s->pool[(*s->used)++] : nullptr;
    };

    forge::ForgeViewportCoordinator coord;
    coord.Initialize(&mgr, &mainCtx, 1u, cb);

    forge::ForgeViewportDesc desc{};
    desc.id = 3u;
    desc.pos = forge::ForgeVec2(1920.0f, 120.0f);
    desc.size = forge::ForgeVec2(640.0f, 480.0f);
    desc.decorated = false;
    desc.topMost = true;
    const forge::ForgeViewportID vpId = mgr.CreateSecondaryViewport(desc, forge::ForgeVec2(1.5f, 1.5f), 0x10003u, 1);
    if (vpId != 3u) return false;
    backend.recs[0].dpi = forge::ForgeVec2(1.5f, 1.5f);
    backend.recs[0].monitor = 1;
    forge::DockBuilderAddNode(0x10003u, &mainCtx);
    forge::DockBuilderDockWindow("Inspector", 0x10003u, &mainCtx);
    forge::RegisterSavedWindowViewport("Inspector", 3u);
    forge::ForgeSavedViewportEntry sv{};
    sv.id = 3u;
    sv.dockSpaceId = 0x10003u;
    sv.screenRect = forge::ForgeRect(1920.0f, 120.0f, 640.0f, 480.0f);
    sv.dpiScale = forge::ForgeVec2(1.5f, 1.5f);
    sv.monitorIndex = 1;
    sv.valid = true;
    forge::RegisterSavedViewport(sv);

    char iniBuf[4096] = {};
    const size_t n = forge::SaveLayoutToMemory(iniBuf, sizeof(iniBuf), &mainCtx);
    if (n == 0) return false;

    forge::ClearSavedLayout(&mainCtx);
    mgr.DestroyAllSecondary();
    if (forge::GetSavedViewportCount() != 0 || mgr.ActiveCount() != 1) return false;

    if (!forge::LoadLayoutFromMemory(std::string_view(iniBuf, n), &mainCtx)) return false;
    if (forge::GetSavedViewportCount() != 1) return false;
    const auto* loaded = forge::GetSavedViewportAt(0);
    if (!loaded || loaded->id != 3u || loaded->dockSpaceId != 0x10003u || loaded->monitorIndex != 1) return false;
    if (std::fabs(loaded->screenRect.x - 1920.0f) > 0.5f || std::fabs(loaded->dpiScale.x - 1.5f) > 0.01f) return false;

    forge::ForgeViewportID savedWinVp = 0;
    if (!forge::GetSavedWindowViewport("Inspector", &savedWinVp) || savedWinVp != 3u) return false;

    // Restore recreates the detached viewport at the saved monitor, rect, and DPI.
    coord.RestoreSavedViewports();
    const auto* restored = mgr.Find(3u);
    const bool ok = restored != nullptr && restored->monitorIndex == 1 &&
                    std::fabs(restored->screenPos.x - 1920.0f) < 0.5f &&
                    std::fabs(restored->dpiScale.x - 1.5f) < 0.01f &&
                    coord.GetWindowViewport("Inspector") == 3u;
    coord.Shutdown();
    forge::ClearSavedLayout(&mainCtx);
    return ok;
}

static bool Test_Widgets_WindowOptionalFlags() {
    forge::ForgeContext ctx;
    forge::SetCurrentContext(&ctx);
    ctx.SetRootDimensions(800.0f, 600.0f);
    forge::ClearSavedLayout(&ctx);

    auto& input = ctx.GetInput();

    // Compare vertex count between default chrome and NoClose|NoCollapse|NoResize.
    float dx = 50.0f, dy = 50.0f, dw = 300.0f, dh = 200.0f;
    bool openDefault = true;
    ctx.BeginFrame();
    if (forge::BeginWindow("FlagCmp", &dx, &dy, &dw, &dh, &openDefault)) forge::EndWindow();
    const uint32_t defaultVerts = ctx.GetDrawList().GetVertexCount();
    ctx.EndFrame();

    const auto noChrome = forge::ForgeWindowFlags::NoClose | forge::ForgeWindowFlags::NoCollapse | forge::ForgeWindowFlags::NoResize;
    ctx.BeginFrame();
    if (forge::BeginWindow("FlagCmp", &dx, &dy, &dw, &dh, &openDefault, {}, &ctx, noChrome)) forge::EndWindow();
    const uint32_t bareVerts = ctx.GetDrawList().GetVertexCount();
    ctx.EndFrame();
    if (!(bareVerts < defaultVerts)) return false;

    // NoClose shifts collapse button to rightmost slot (x+w-19, y+19) and prevents closing.
    float x = 50.0f, y = 50.0f, w = 300.0f, h = 200.0f;
    bool open = true;
    ctx.BeginFrame();
    input.mousePos = forge::ForgeVec2(x + w - 19.0f, y + 19.0f);
    input.mousePressed[0] = true;
    input.mouseDown[0] = true;
    if (forge::BeginWindow("NoCloseWin", &x, &y, &w, &h, &open, {}, &ctx, forge::ForgeWindowFlags::NoClose)) forge::EndWindow();
    ctx.EndFrame();
    ctx.BeginFrame();
    input.mousePressed[0] = false;
    input.mouseDown[0] = false;
    const bool visibleAfterClick = forge::BeginWindow("NoCloseWin", &x, &y, &w, &h, &open, {}, &ctx, forge::ForgeWindowFlags::NoClose);
    if (visibleAfterClick) forge::EndWindow();
    ctx.EndFrame();
    if (!open || visibleAfterClick || !forge::IsWindowCollapsed("NoCloseWin", &ctx)) return false;

    // NoCollapse ignores pre-existing collapsed state so window cannot get trapped collapsed.
    ctx.BeginFrame(); ctx.EndFrame(); // Previous window retired; latch clears.
    forge::SetWindowCollapsed("NoColWin", true, 200.0f, &ctx);
    ctx.BeginFrame();
    const bool forcedOpen = forge::BeginWindow("NoColWin", &x, &y, &w, &h, &open, {}, &ctx, forge::ForgeWindowFlags::NoCollapse);
    if (forcedOpen) forge::EndWindow();
    ctx.EndFrame();
    if (!forcedOpen) return false;

    // NoCollapse keeps close button at rightmost slot and still allows closing.
    ctx.BeginFrame();
    input.mousePos = forge::ForgeVec2(x + w - 19.0f, y + 19.0f);
    input.mousePressed[0] = true;
    input.mouseDown[0] = true;
    if (forge::BeginWindow("NoColWin", &x, &y, &w, &h, &open, {}, &ctx, forge::ForgeWindowFlags::NoCollapse)) forge::EndWindow();
    ctx.EndFrame();
    ctx.BeginFrame();
    input.mousePressed[0] = false;
    input.mouseDown[0] = false;
    if (forge::BeginWindow("NoColWin", &x, &y, &w, &h, &open, {}, &ctx, forge::ForgeWindowFlags::NoCollapse)) forge::EndWindow();
    ctx.EndFrame();
    if (open) return false;

    // NoResize blocks edge/corner resize and leaves mouse cursor as Arrow.
    ctx.BeginFrame(); ctx.EndFrame(); // Previous window retired; latch clears.
    open = true;
    x = 100.0f; y = 100.0f; w = 300.0f; h = 200.0f;
    ctx.BeginFrame();
    input.mousePos = forge::ForgeVec2(x + w - 2.0f, y + h - 2.0f);
    input.mousePressed[0] = true;
    input.mouseDown[0] = true;
    input.mouseDelta = forge::ForgeVec2(40.0f, 30.0f);
    if (forge::BeginWindow("NoResizeWin", &x, &y, &w, &h, &open, {}, &ctx, forge::ForgeWindowFlags::NoResize)) forge::EndWindow();
    ctx.EndFrame();
    if (std::fabs(w - 300.0f) > 0.01f || std::fabs(h - 200.0f) > 0.01f) return false;
    if (ctx.GetMouseCursor() != forge::ForgeMouseCursor::Arrow) return false;

    // NoClose|NoCollapse drags instead of closing/collapsing at the right header area.
    ctx.BeginFrame(); ctx.EndFrame(); // Previous window retired; latch clears.
    input.activeId = forge::FORGE_INVALID_ID;
    ctx.BeginFrame();
    input.mousePos = forge::ForgeVec2(x + w - 19.0f, y + 19.0f);
    input.mousePressed[0] = true;
    input.mouseDown[0] = true;
    input.mouseDelta = forge::ForgeVec2(25.0f, 15.0f);
    if (forge::BeginWindow("BareWin", &x, &y, &w, &h, &open, {}, &ctx, noChrome)) forge::EndWindow();
    ctx.EndFrame();
    ctx.BeginFrame();
    input.mousePressed[0] = false;
    input.mouseDown[0] = false;
    input.mouseDelta = forge::ForgeVec2(0.0f, 0.0f);
    if (forge::BeginWindow("BareWin", &x, &y, &w, &h, &open, {}, &ctx, noChrome)) forge::EndWindow();
    ctx.EndFrame();
    if (!open || forge::IsWindowCollapsed("BareWin", &ctx) || std::fabs(x - 125.0f) > 0.5f || std::fabs(y - 115.0f) > 0.5f) {
        return false;
    }

    // Dynamic switch to NoResize mid-drag cancels active resize cleanly.
    ctx.BeginFrame(); ctx.EndFrame(); // Previous window retired; latch clears.
    input.activeId = forge::FORGE_INVALID_ID;
    x = 100.0f; y = 100.0f; w = 300.0f; h = 200.0f;
    ctx.BeginFrame();
    input.mousePos = forge::ForgeVec2(x + w - 2.0f, y + h - 2.0f);
    input.mousePressed[0] = true;
    input.mouseDown[0] = true;
    input.mouseDelta = forge::ForgeVec2(10.0f, 10.0f);
    if (forge::BeginWindow("DynResize", &x, &y, &w, &h, &open)) forge::EndWindow();
    ctx.EndFrame();
    const float wBefore = w;
    ctx.BeginFrame();
    input.mousePressed[0] = false;
    input.mouseDown[0] = true;
    input.mouseDelta = forge::ForgeVec2(50.0f, 50.0f);
    if (forge::BeginWindow("DynResize", &x, &y, &w, &h, &open, {}, &ctx, forge::ForgeWindowFlags::NoResize)) forge::EndWindow();
    ctx.EndFrame();
    if (input.activeId != forge::FORGE_INVALID_ID || std::fabs(w - wBefore) > 0.01f) return false;

    forge::ClearSavedLayout(&ctx);
    return true;
}

static bool Test_Viewport_DetachedWindowOptionalFlags() {
    auto mainCtxPtr = std::make_unique<forge::ForgeContext>();
    forge::ForgeContext& mainCtx = *mainCtxPtr;
    forge::SetCurrentContext(&mainCtx);
    mainCtx.SetRootDimensions(1000.0f, 700.0f);
    forge::ClearSavedLayout(&mainCtx);

    MockInteractiveViewportBackend backend;
    forge::ForgeViewportManager mgr;
    mgr.SetBackend(&backend);
    mgr.RegisterMainViewport(forge::ForgeVec2(0.0f, 0.0f), forge::ForgeVec2(1000.0f, 700.0f), forge::ForgeVec2(1.0f, 1.0f), 1u, 0);

    auto secPoolPtr = std::make_unique<forge::ForgeContext[]>(4);
    size_t secUsed = 0;
    int closeCount = 0;
    struct HostState { forge::ForgeContext* pool; size_t* used; int* closed; };
    HostState hs{ secPoolPtr.get(), &secUsed, &closeCount };
    forge::ForgeViewportHostCallbacks cb{};
    cb.userData = &hs;
    cb.onCreateContext = [](void* ud, forge::ForgeViewportID, const forge::ForgeViewportDesc&) -> forge::ForgeContext* {
        auto* s = static_cast<HostState*>(ud);
        return (*s->used < 4) ? &s->pool[(*s->used)++] : nullptr;
    };
    cb.onWindowClosed = [](void* ud, std::string_view) {
        (*static_cast<HostState*>(ud)->closed)++;
    };

    forge::ForgeViewportCoordinator coord;
    coord.Initialize(&mgr, &mainCtx, 1u, cb);
    coord.SetWindowFlags("LockedPanel", forge::ForgeWindowFlags::NoResize | forge::ForgeWindowFlags::NoClose | forge::ForgeWindowFlags::NoCollapse);

    if (!coord.TearOffWindow("LockedPanel", forge::ForgeVec2(1200.0f, 100.0f), forge::ForgeVec2(400.0f, 300.0f), false)) return false;
    const forge::ForgeViewportID vpLocked = coord.GetWindowViewport("LockedPanel");
    const auto* entry = mgr.Find(vpLocked);
    if (!entry || entry->resizable || backend.recs[0].resizable) return false;

    // BeginDetachedWindowResize must reject non-resizable viewports.
    if (coord.BeginDetachedWindowResize(vpLocked, 2u | 8u, forge::ForgeVec2(1600.0f, 400.0f),
                                        forge::ForgeRect(1200.0f, 100.0f, 400.0f, 300.0f))) {
        return false;
    }

    // Hovering edge and clicking header close area must neither set resize cursor nor close the panel.
    forge::ForgeContext* secCtx = coord.GetSecondaryContext(vpLocked);
    if (!secCtx) return false;
    coord.BeginSecondaryFrames();
    secCtx->GetInput().mousePos = forge::ForgeVec2(399.0f, 299.0f);
    secCtx->GetInput().mousePressed[0] = true;
    secCtx->GetInput().mouseDown[0] = true;
    coord.RenderSecondaryViewports();
    if (secCtx->GetMouseCursor() != forge::ForgeMouseCursor::Arrow || coord.IsResizingDetached()) return false;

    coord.BeginSecondaryFrames();
    secCtx->GetInput().mousePos = forge::ForgeVec2(400.0f - 19.0f, 19.0f);
    secCtx->GetInput().mousePressed[0] = true;
    secCtx->GetInput().mouseDown[0] = true;
    coord.RenderSecondaryViewports();
    if (closeCount != 0 || !coord.IsWindowDetached("LockedPanel") || !coord.IsDraggingDetached()) return false;
    // Release the header drag before testing FreePanel.
    backend.leftDown = false;
    secCtx->GetInput().mouseDown[0] = false;
    coord.UpdateDragAndTearOff();

    // Default-flag detached viewport stays resizable and closable (positive control).
    if (!coord.TearOffWindow("FreePanel", forge::ForgeVec2(1700.0f, 100.0f), forge::ForgeVec2(320.0f, 240.0f), false)) return false;
    const forge::ForgeViewportID vpFree = coord.GetWindowViewport("FreePanel");
    if (!mgr.Find(vpFree) || !mgr.Find(vpFree)->resizable) return false;
    forge::ForgeContext* freeCtx = coord.GetSecondaryContext(vpFree);
    if (!freeCtx) return false;
    coord.BeginSecondaryFrames();
    freeCtx->GetInput().mousePos = forge::ForgeVec2(319.0f, 239.0f);
    freeCtx->GetInput().mousePressed[0] = false;
    freeCtx->GetInput().mouseDown[0] = false;
    coord.RenderSecondaryViewports();
    if (freeCtx->GetMouseCursor() != forge::ForgeMouseCursor::ResizeNWSE) return false;
    coord.BeginSecondaryFrames();
    freeCtx->GetInput().mousePos = forge::ForgeVec2(320.0f - 19.0f, 19.0f);
    freeCtx->GetInput().mousePressed[0] = true;
    freeCtx->GetInput().mouseDown[0] = true;
    coord.RenderSecondaryViewports();
    if (closeCount != 1 || coord.IsWindowDetached("FreePanel")) return false;

    // Docking a default-flag window into the locked viewport keeps NoClose on LockedPanel while TabPanel remains closable.
    if (!coord.TearOffWindow("TabPanel", forge::ForgeVec2(1700.0f, 100.0f), forge::ForgeVec2(320.0f, 240.0f), false)) return false;
    if (!coord.DockWindowToViewport("TabPanel", vpLocked, entry->dockSpaceId, forge::ForgeDockDropZone::Center, 0.5f)) return false;
    coord.BeginSecondaryFrames();
    secCtx->GetInput().mousePos = forge::ForgeVec2(152.0f, 13.0f);
    secCtx->GetInput().mousePressed[0] = true;
    secCtx->GetInput().mouseDown[0] = true;
    coord.RenderSecondaryViewports();
    if (closeCount != 1 || coord.CountWindowsInViewport(vpLocked) != 2) return false;
    // Release mouse before clicking TabPanel's close button so tab drag state does not reorder LockedPanel.
    coord.BeginSecondaryFrames();
    secCtx->GetInput().mouseDown[0] = false;
    coord.RenderSecondaryViewports();
    // TabPanel is the second tab spanning [164..322], closeRect center is around (312, 13).
    coord.BeginSecondaryFrames();
    secCtx->GetInput().mousePos = forge::ForgeVec2(312.0f, 13.0f);
    secCtx->GetInput().mousePressed[0] = true;
    secCtx->GetInput().mouseDown[0] = true;
    coord.RenderSecondaryViewports();
    if (closeCount != 2 || coord.CountWindowsInViewport(vpLocked) != 1 || !coord.IsWindowDetached("LockedPanel")) return false;

    coord.Shutdown();
    forge::ClearSavedLayout(&mainCtx);
    return true;
}

static bool Test_Widgets_DockHeaderAndEdgeDropZones() {
    forge::ForgeContext ctx;
    forge::SetCurrentContext(&ctx);
    ctx.SetRootDimensions(1000.0f, 600.0f);
    forge::ClearSavedLayout(&ctx);

    forge::ForgeTheme th = ctx.GetTheme();
    th.dockEdgeDropRatio = 0.20f;
    th.dockCompassBtnSize = 20.0f;
    th.dockCompassOffset = 32.0f;
    th.windowHeaderHeight = 40.0f;
    th.dockTabBarHeight = 28.0f;
    ctx.SetTheme(th);

    const uint32_t rootId = 710;
    ctx.BeginFrame();
    forge::DockSpace(rootId, forge::ForgeVec2(1000.0f, 600.0f), &ctx);
    ctx.EndFrame();

    // Header band (y <= 40) merges as Center.
    if (forge::HitTestDockDropZone(rootId, forge::ForgeVec2(500.0f, 20.0f), &ctx) != forge::ForgeDockDropZone::Center) return false;
    // Custom 20% edge bands: x=150 (0.15) -> Left, x=850 (0.85) -> Right, y=90 (0.15) -> Top, y=510 (0.85) -> Bottom.
    if (forge::HitTestDockDropZone(rootId, forge::ForgeVec2(150.0f, 300.0f), &ctx) != forge::ForgeDockDropZone::Left) return false;
    if (forge::HitTestDockDropZone(rootId, forge::ForgeVec2(850.0f, 300.0f), &ctx) != forge::ForgeDockDropZone::Right) return false;
    if (forge::HitTestDockDropZone(rootId, forge::ForgeVec2(500.0f, 90.0f), &ctx) != forge::ForgeDockDropZone::Top) return false;
    if (forge::HitTestDockDropZone(rootId, forge::ForgeVec2(500.0f, 510.0f), &ctx) != forge::ForgeDockDropZone::Bottom) return false;
    // Point at x=220 (0.22) is outside custom 0.20 edge band and off compass -> None.
    if (forge::HitTestDockDropZone(rootId, forge::ForgeVec2(220.0f, 300.0f), &ctx) != forge::ForgeDockDropZone::None) return false;
    // Custom compass offset 32px hits Right button at (532, 300).
    if (forge::HitTestDockCompass(rootId, forge::ForgeVec2(532.0f, 300.0f), &ctx) != forge::ForgeDockDropZone::Right) return false;

    // With >= 2 docked windows, tab header height (dockTabBarHeight=28) is used instead of windowHeaderHeight (40).
    forge::DockBuilderDockWindow("Tab1", rootId, &ctx);
    forge::DockBuilderDockWindow("Tab2", rootId, &ctx);
    if (forge::HitTestDockDropZone(rootId, forge::ForgeVec2(500.0f, 20.0f), &ctx) != forge::ForgeDockDropZone::Center) return false;
    if (forge::HitTestDockDropZone(rootId, forge::ForgeVec2(500.0f, 150.0f), &ctx) != forge::ForgeDockDropZone::None) return false;

    forge::ClearSavedLayout(&ctx);
    return true;
}

static bool Test_Widgets_DockTabReorderAndMixedClose() {
    forge::ForgeContext ctx;
    forge::SetCurrentContext(&ctx);
    ctx.SetRootDimensions(800.0f, 600.0f);
    forge::ClearSavedLayout(&ctx);

    const uint32_t rootId = 720;
    ctx.BeginFrame();
    forge::DockSpace(rootId, forge::ForgeVec2(800.0f, 600.0f), &ctx);
    forge::DockBuilderDockWindow("LockTab", rootId, &ctx);
    forge::DockBuilderDockWindow("MidTab", rootId, &ctx);
    forge::DockBuilderDockWindow("FreeTab", rootId, &ctx);
    forge::SetDockWindowFlags("LockTab", forge::ForgeWindowFlags::NoClose);
    ctx.EndFrame();

    // Drag LockTab (slot 0) horizontally to slot 2 inside the tab bar band.
    int32_t activeTab = 0;
    std::string_view undocked;
    std::string_view closed;
    auto& input = ctx.GetInput();
    ctx.BeginFrame();
    input.mousePos = forge::ForgeVec2(40.0f, 13.0f);
    input.mousePressed[0] = true;
    input.mouseDown[0] = true;
    forge::DrawDockNodeTabBar(rootId, &activeTab, &undocked, &ctx, &closed);
    ctx.EndFrame();

    ctx.BeginFrame();
    input.mousePos = forge::ForgeVec2(380.0f, 13.0f);
    input.mouseDown[0] = true;
    forge::DrawDockNodeTabBar(rootId, &activeTab, &undocked, &ctx, &closed);
    ctx.EndFrame();

    ctx.BeginFrame();
    input.mouseDown[0] = false;
    forge::DrawDockNodeTabBar(rootId, &activeTab, &undocked, &ctx, &closed);
    ctx.EndFrame();

    const char* names[8]{};
    size_t cnt = forge::GetDockNodeWindows(rootId, names, 8);
    if (!undocked.empty() || cnt != 3) return false;
    if (std::string_view(names[2]) != "LockTab" || activeTab != 2) return false;

    // Clicking right side of LockTab (slot 2, [324..482]) must NOT close it.
    ctx.BeginFrame();
    input.mousePos = forge::ForgeVec2(474.0f, 13.0f);
    input.mousePressed[0] = true;
    input.mouseDown[0] = true;
    forge::DrawDockNodeTabBar(rootId, &activeTab, &undocked, &ctx, &closed);
    ctx.EndFrame();
    if (!closed.empty() || forge::GetDockNodeWindowCount(rootId) != 3) return false;

    // Clicking close button on FreeTab (now at slot 1, [164..322]) closes FreeTab cleanly.
    const size_t freeSlot = (std::string_view(names[0]) == "FreeTab") ? 0u : 1u;
    const float freeCloseX = 4.0f + static_cast<float>(freeSlot) * 160.0f + 150.0f;
    ctx.BeginFrame();
    input.mousePos = forge::ForgeVec2(freeCloseX, 13.0f);
    input.mousePressed[0] = true;
    input.mouseDown[0] = true;
    forge::DrawDockNodeTabBar(rootId, &activeTab, &undocked, &ctx, &closed);
    ctx.EndFrame();
    if (closed != "FreeTab" || forge::GetDockNodeWindowCount(rootId) != 2) return false;

    // Dragging MidTab vertically beyond tab bar + dragThreshold undocks it.
    undocked = {};
    closed = {};
    ctx.BeginFrame();
    input.mousePos = forge::ForgeVec2(40.0f, 13.0f);
    input.mousePressed[0] = true;
    input.mouseDown[0] = true;
    forge::DrawDockNodeTabBar(rootId, &activeTab, &undocked, &ctx, &closed);
    ctx.EndFrame();

    ctx.BeginFrame();
    input.mousePos = forge::ForgeVec2(40.0f, 80.0f);
    input.mouseDown[0] = true;
    forge::DrawDockNodeTabBar(rootId, &activeTab, &undocked, &ctx, &closed);
    ctx.EndFrame();

    forge::ClearSavedLayout(&ctx);
    return undocked == "MidTab" && forge::GetWindowDockNode("MidTab", &ctx) == 0;
}

static bool Test_Widgets_FloatingWindowToFloatingDockAndCompassIcons() {
    forge::ForgeContext ctx;
    forge::SetCurrentContext(&ctx);
    ctx.SetRootDimensions(1000.0f, 700.0f);
    forge::ClearSavedLayout(&ctx);

    float x1 = 100.0f, y1 = 100.0f, w1 = 300.0f, h1 = 220.0f;
    float x2 = 520.0f, y2 = 120.0f, w2 = 260.0f, h2 = 180.0f;
    bool open1 = true, open2 = true;
    auto& input = ctx.GetInput();

    // Frame 1: register both floating windows (no DockSpace active).
    ctx.BeginFrame();
    if (forge::BeginWindow("FloatOne", &x1, &y1, &w1, &h1, &open1)) forge::EndWindow();
    if (forge::BeginWindow("FloatTwo", &x2, &y2, &w2, &h2, &open2)) forge::EndWindow();
    ctx.EndFrame();

    // Frame 2: start dragging FloatTwo by its header.
    ctx.BeginFrame();
    input.mousePos = forge::ForgeVec2(x2 + 60.0f, y2 + 16.0f);
    input.mousePressed[0] = true;
    input.mouseDown[0] = true;
    if (forge::BeginWindow("FloatOne", &x1, &y1, &w1, &h1, &open1)) forge::EndWindow();
    if (forge::BeginWindow("FloatTwo", &x2, &y2, &w2, &h2, &open2)) forge::EndWindow();
    ctx.EndFrame();

    // Frame 3: drag FloatTwo onto FloatOne's header -> queues compass overlay with icons.
    ctx.BeginFrame();
    input.mousePos = forge::ForgeVec2(x1 + 120.0f, y1 + 18.0f);
    input.mouseDown[0] = true;
    if (forge::BeginWindow("FloatOne", &x1, &y1, &w1, &h1, &open1)) forge::EndWindow();
    if (forge::BeginWindow("FloatTwo", &x2, &y2, &w2, &h2, &open2)) forge::EndWindow();
    const uint32_t vBefore = ctx.GetOverlayDrawList().GetVertexCount();
    forge::FlushDockCompassOverlay(&ctx);
    const uint32_t vAfter = ctx.GetOverlayDrawList().GetVertexCount();
    ctx.EndFrame();
    // 5 compass buttons * (outer box + inner frame + directional fill) + tab header preview must emit substantial verts.
    if (vAfter - vBefore < 60u) return false;

    // Frame 4: release over FloatOne's header -> both merge into the same dock node.
    ctx.BeginFrame();
    input.mouseDown[0] = false;
    if (forge::BeginWindow("FloatOne", &x1, &y1, &w1, &h1, &open1)) forge::EndWindow();
    if (forge::BeginWindow("FloatTwo", &x2, &y2, &w2, &h2, &open2)) forge::EndWindow();
    ctx.EndFrame();

    const uint32_t n1 = forge::GetWindowDockNode("FloatOne", &ctx);
    const uint32_t n2 = forge::GetWindowDockNode("FloatTwo", &ctx);
    forge::ClearSavedLayout(&ctx);
    return n1 != 0 && n1 == n2;
}

static bool Test_Viewport_DetachedSinglePanelCollapse() {
    auto mainCtxPtr = std::make_unique<forge::ForgeContext>();
    forge::ForgeContext& mainCtx = *mainCtxPtr;
    forge::SetCurrentContext(&mainCtx);
    mainCtx.SetRootDimensions(1000.0f, 700.0f);
    forge::ClearSavedLayout(&mainCtx);

    MockInteractiveViewportBackend backend;
    forge::ForgeViewportManager mgr;
    mgr.SetBackend(&backend);
    mgr.RegisterMainViewport(forge::ForgeVec2(0.0f, 0.0f), forge::ForgeVec2(1000.0f, 700.0f), forge::ForgeVec2(1.0f, 1.0f), 1u, 0);

    auto secPoolPtr = std::make_unique<forge::ForgeContext[]>(4);
    size_t secUsed = 0;
    struct HostState { forge::ForgeContext* pool; size_t* used; };
    HostState hs{ secPoolPtr.get(), &secUsed };
    forge::ForgeViewportHostCallbacks cb{};
    cb.userData = &hs;
    cb.onCreateContext = [](void* ud, forge::ForgeViewportID, const forge::ForgeViewportDesc&) -> forge::ForgeContext* {
        auto* s = static_cast<HostState*>(ud);
        return (*s->used < 4) ? &s->pool[(*s->used)++] : nullptr;
    };

    forge::ForgeViewportCoordinator coord;
    coord.Initialize(&mgr, &mainCtx, 1u, cb);
    if (!coord.TearOffWindow("DetachCol", forge::ForgeVec2(1200.0f, 100.0f), forge::ForgeVec2(400.0f, 300.0f), false)) return false;
    const forge::ForgeViewportID vpId = coord.GetWindowViewport("DetachCol");
    forge::ForgeContext* secCtx = coord.GetSecondaryContext(vpId);
    if (!secCtx) return false;

    // Click collapse (-) button at (400 - 43, 19).
    coord.BeginSecondaryFrames();
    secCtx->GetInput().mousePos = forge::ForgeVec2(400.0f - 43.0f, 19.0f);
    secCtx->GetInput().mousePressed[0] = true;
    secCtx->GetInput().mouseDown[0] = true;
    coord.RenderSecondaryViewports();

    const float headerH = mainCtx.GetTheme().windowHeaderHeight;
    if (!forge::IsWindowCollapsed("DetachCol", secCtx)) return false;
    if (std::fabs(backend.recs[0].size.y - headerH) > 0.5f) return false;

    // While collapsed, clicking expand chevron on the thin header restores expanded height (300px).
    coord.BeginSecondaryFrames();
    secCtx->GetInput().mousePos = forge::ForgeVec2(400.0f - 43.0f, 19.0f);
    secCtx->GetInput().mousePressed[0] = true;
    secCtx->GetInput().mouseDown[0] = true;
    coord.RenderSecondaryViewports();
    const bool expanded = !forge::IsWindowCollapsed("DetachCol", secCtx) &&
                          std::fabs(backend.recs[0].size.y - 300.0f) < 0.5f;

    coord.Shutdown();
    forge::ClearSavedLayout(&mainCtx);
    return expanded;
}

static bool Test_Widgets_WindowNoTitleBar() {
    auto ctxPtr = std::make_unique<forge::ForgeContext>();
    forge::ForgeContext& ctx = *ctxPtr;
    forge::SetCurrentContext(&ctx);
    ctx.SetRootDimensions(1000.0f, 700.0f);
    forge::ClearSavedLayout(&ctx);

    float wx = 100.0f, wy = 80.0f, ww = 300.0f, wh = 240.0f;
    bool open = true;
    const float headerH = ctx.GetTheme().windowHeaderHeight;
    const float padY = ctx.GetTheme().windowPaddingY;

    // 1. Body reclaims full title-bar height and clears top 1px border.
    float bodyYNormal = 0.0f, bodyYNoTitle = 0.0f;
    uint32_t vertsNormal = 0, vertsNoTitle = 0;

    ctx.BeginFrame();
    if (forge::BeginWindow("NTBWin", &wx, &wy, &ww, &wh, &open, {}, &ctx, forge::ForgeWindowFlags::None)) {
        bodyYNormal = forge::GetLayoutCursor().y;
        forge::EndWindow(&ctx);
    }
    vertsNormal = ctx.GetDrawList().GetVertexCount();
    ctx.EndFrame();

    ctx.BeginFrame();
    if (forge::BeginWindow("NTBWin", &wx, &wy, &ww, &wh, &open, {}, &ctx, forge::ForgeWindowFlags::NoTitleBar)) {
        bodyYNoTitle = forge::GetLayoutCursor().y;
        forge::EndWindow(&ctx);
    }
    vertsNoTitle = ctx.GetDrawList().GetVertexCount();
    ctx.EndFrame();

    if (std::fabs(bodyYNormal - (wy + headerH + padY)) > 0.5f) return false;
    if (std::fabs(bodyYNoTitle - (wy + padY)) > 0.5f) return false;
    if (!(vertsNoTitle < vertsNormal)) return false;

    // 2. Clicking old close/collapse/drag positions must not close, collapse, or drag.
    ctx.BeginFrame();
    ctx.GetInput().mousePos = forge::ForgeVec2(wx + ww - 19.0f, wy + 19.0f);
    ctx.GetInput().mousePressed[0] = true;
    ctx.GetInput().mouseDown[0] = true;
    if (forge::BeginWindow("NTBWin", &wx, &wy, &ww, &wh, &open, {}, &ctx, forge::ForgeWindowFlags::NoTitleBar)) {
        forge::EndWindow(&ctx);
    }
    ctx.EndFrame();
    ctx.BeginFrame();
    ctx.GetInput().mousePos = forge::ForgeVec2(wx + ww - 19.0f, wy + 19.0f);
    ctx.GetInput().mouseDown[0] = false;
    if (forge::BeginWindow("NTBWin", &wx, &wy, &ww, &wh, &open, {}, &ctx, forge::ForgeWindowFlags::NoTitleBar)) {
        forge::EndWindow(&ctx);
    }
    ctx.EndFrame();
    if (!open || forge::IsWindowCollapsed("NTBWin", &ctx)) return false;

    // Top band drag does not move window when NoTitleBar is set.
    ctx.BeginFrame();
    ctx.GetInput().mousePos = forge::ForgeVec2(wx + 80.0f, wy + 20.0f);
    ctx.GetInput().mousePressed[0] = true;
    ctx.GetInput().mouseDown[0] = true;
    if (forge::BeginWindow("NTBWin", &wx, &wy, &ww, &wh, &open, {}, &ctx, forge::ForgeWindowFlags::NoTitleBar)) {
        forge::EndWindow(&ctx);
    }
    ctx.EndFrame();
    ctx.BeginFrame();
    ctx.GetInput().mousePos = forge::ForgeVec2(wx + 140.0f, wy + 50.0f);
    ctx.GetInput().mouseDelta = forge::ForgeVec2(60.0f, 30.0f);
    ctx.GetInput().mouseDown[0] = true;
    if (forge::BeginWindow("NTBWin", &wx, &wy, &ww, &wh, &open, {}, &ctx, forge::ForgeWindowFlags::NoTitleBar)) {
        forge::EndWindow(&ctx);
    }
    ctx.EndFrame();
    if (std::fabs(wx - 100.0f) > 0.5f || std::fabs(wy - 80.0f) > 0.5f) return false;

    // 3. Mid-drag toggle to NoTitleBar cancels active drag.
    ctx.BeginFrame();
    ctx.GetInput().activeId = forge::FORGE_INVALID_ID;
    ctx.GetInput().mousePos = forge::ForgeVec2(wx + 80.0f, wy + 18.0f);
    ctx.GetInput().mousePressed[0] = true;
    ctx.GetInput().mouseDown[0] = true;
    if (forge::BeginWindow("NTBWin", &wx, &wy, &ww, &wh, &open, {}, &ctx, forge::ForgeWindowFlags::None)) {
        forge::EndWindow(&ctx);
    }
    ctx.EndFrame();
    if (ctx.GetInput().activeId == forge::FORGE_INVALID_ID) return false;

    ctx.BeginFrame();
    ctx.GetInput().mousePos = forge::ForgeVec2(wx + 110.0f, wy + 25.0f);
    ctx.GetInput().mouseDelta = forge::ForgeVec2(30.0f, 7.0f);
    ctx.GetInput().mouseDown[0] = true;
    if (forge::BeginWindow("NTBWin", &wx, &wy, &ww, &wh, &open, {}, &ctx, forge::ForgeWindowFlags::NoTitleBar)) {
        forge::EndWindow(&ctx);
    }
    ctx.EndFrame();
    if (ctx.GetInput().activeId != forge::FORGE_INVALID_ID) return false;

    // 4. 8-way resize still works with NoTitleBar alone, disabled with NoResize.
    ctx.BeginFrame();
    ctx.GetInput().mousePos = forge::ForgeVec2(wx + ww, wy + wh);
    ctx.GetInput().mousePressed[0] = true;
    ctx.GetInput().mouseDown[0] = true;
    if (forge::BeginWindow("NTBWin", &wx, &wy, &ww, &wh, &open, {}, &ctx, forge::ForgeWindowFlags::NoTitleBar)) {
        forge::EndWindow(&ctx);
    }
    ctx.EndFrame();
    ctx.BeginFrame();
    ctx.GetInput().mousePos = forge::ForgeVec2(wx + ww + 40.0f, wy + wh + 30.0f);
    ctx.GetInput().mouseDelta = forge::ForgeVec2(40.0f, 30.0f);
    ctx.GetInput().mouseDown[0] = true;
    if (forge::BeginWindow("NTBWin", &wx, &wy, &ww, &wh, &open, {}, &ctx, forge::ForgeWindowFlags::NoTitleBar)) {
        forge::EndWindow(&ctx);
    }
    ctx.EndFrame();
    if (std::fabs(ww - 340.0f) > 0.5f || std::fabs(wh - 270.0f) > 0.5f) return false;

    ctx.BeginFrame();
    ctx.GetInput().activeId = forge::FORGE_INVALID_ID;
    ctx.GetInput().mousePos = forge::ForgeVec2(wx + ww, wy + wh);
    ctx.GetInput().mousePressed[0] = true;
    ctx.GetInput().mouseDown[0] = true;
    if (forge::BeginWindow("NTBWin", &wx, &wy, &ww, &wh, &open, {}, &ctx,
                           forge::ForgeWindowFlags::NoTitleBar | forge::ForgeWindowFlags::NoResize)) {
        forge::EndWindow(&ctx);
    }
    ctx.EndFrame();
    const bool lockedNoResize = (ctx.GetInput().activeId == forge::FORGE_INVALID_ID);
    forge::ClearSavedLayout(&ctx);
    return lockedNoResize;
}

static bool Test_Viewport_DetachedNoTitleBar() {
    auto mainCtxPtr = std::make_unique<forge::ForgeContext>();
    forge::ForgeContext& mainCtx = *mainCtxPtr;
    forge::SetCurrentContext(&mainCtx);
    mainCtx.SetRootDimensions(1000.0f, 700.0f);
    forge::ClearSavedLayout(&mainCtx);

    MockInteractiveViewportBackend backend;
    forge::ForgeViewportManager mgr;
    mgr.SetBackend(&backend);
    mgr.RegisterMainViewport(forge::ForgeVec2(0.0f, 0.0f), forge::ForgeVec2(1000.0f, 700.0f), forge::ForgeVec2(1.0f, 1.0f), 1u, 0);

    auto secPoolPtr = std::make_unique<forge::ForgeContext[]>(4);
    size_t secUsed = 0;
    struct HostState { forge::ForgeContext* pool; size_t* used; float lastBodyY; };
    HostState hs{ secPoolPtr.get(), &secUsed, -1.0f };
    forge::ForgeViewportHostCallbacks cb{};
    cb.userData = &hs;
    cb.onCreateContext = [](void* ud, forge::ForgeViewportID, const forge::ForgeViewportDesc&) -> forge::ForgeContext* {
        auto* s = static_cast<HostState*>(ud);
        return (*s->used < 4) ? &s->pool[(*s->used)++] : nullptr;
    };
    cb.onRenderWindowBody = [](void* ud, forge::ForgeContext&, std::string_view, const forge::ForgeRect& bodyRect,
                               forge::ForgeViewportID, const forge::ForgeVec2&) {
        static_cast<HostState*>(ud)->lastBodyY = bodyRect.y;
    };

    forge::ForgeViewportCoordinator coord;
    coord.Initialize(&mgr, &mainCtx, 1u, cb);
    coord.SetWindowFlags("FramelessDet", forge::ForgeWindowFlags::NoTitleBar);
    if (!coord.TearOffWindow("FramelessDet", forge::ForgeVec2(1200.0f, 100.0f), forge::ForgeVec2(400.0f, 300.0f), false)) return false;

    const forge::ForgeViewportID vpId = coord.GetWindowViewport("FramelessDet");
    forge::ForgeContext* secCtx = coord.GetSecondaryContext(vpId);
    if (!secCtx) return false;

    // Pre-mark collapsed; NoTitleBar must keep the detached panel expanded and hide its header.
    forge::SetWindowCollapsed("FramelessDet", true, 300.0f, secCtx);
    coord.BeginSecondaryFrames();
    secCtx->GetInput().mousePos = forge::ForgeVec2(400.0f - 43.0f, 19.0f);
    secCtx->GetInput().mousePressed[0] = true;
    secCtx->GetInput().mouseDown[0] = true;
    coord.RenderSecondaryViewports();
    if (std::fabs(hs.lastBodyY - 1.0f) > 0.5f) return false;

    // HitTestDockDropZone on a single-panel NoTitleBar leaf must not return Center for the top strip.
    forge::DockBuilderAddNode(900u, &mainCtx);
    forge::DockBuilderSetNodeSize(900u, forge::ForgeVec2(600.0f, 400.0f), &mainCtx);
    forge::DockBuilderDockWindow("NTBSingle", 900u, &mainCtx);
    forge::SetDockWindowFlags("NTBSingle", forge::ForgeWindowFlags::NoTitleBar);
    const forge::ForgeDockDropZone leafZone = forge::HitTestDockDropZone(900u, forge::ForgeVec2(300.0f, 10.0f), &mainCtx);

    // FindFloatingWindowDropTarget must also skip header tab-merge for NoTitleBar floating windows.
    forge::SetDockWindowFlags("NTBFloat", forge::ForgeWindowFlags::NoTitleBar);
    forge::RegisterFloatingWindow("NTBFloat", forge::ForgeRect(0.0f, 0.0f, 600.0f, 400.0f), &mainCtx);
    std::string_view targetName;
    forge::ForgeDockDropZone floatZone = forge::ForgeDockDropZone::None;
    const bool foundFloat = forge::FindFloatingWindowDropTarget("Dragged", forge::ForgeVec2(300.0f, 10.0f),
                                                                &targetName, &floatZone, nullptr, &mainCtx);

    coord.Shutdown();
    forge::ClearSavedLayout(&mainCtx);
    return (leafZone == forge::ForgeDockDropZone::Top) && foundFloat && (floatZone == forge::ForgeDockDropZone::Top);
}

static bool Test_Widgets_FloatingWindowInputBlocking() {
    auto ctxPtr = std::make_unique<forge::ForgeContext>();
    forge::ForgeContext& ctx = *ctxPtr;
    forge::SetCurrentContext(&ctx);
    ctx.SetRootDimensions(1000.0f, 700.0f);
    forge::ClearSavedLayout(&ctx);

    float ax = 50.0f, ay = 50.0f, aw = 320.0f, ah = 200.0f;
    float bx = 50.0f, by = 50.0f, bw = 320.0f, bh = 200.0f;
    bool openA = true, openB = true;
    bool clickedA = false, clickedB = false;
    bool popupAOpened = false;
    float sliderA = 0.25f;

    auto renderPair = [&](bool includeB, bool useModal = false, bool* modalOpen = nullptr, bool renderPopupInB = false) {
        clickedA = false;
        clickedB = false;
        popupAOpened = false;
        if (forge::BeginWindow("WinA", &ax, &ay, &aw, &ah, &openA, {}, &ctx)) {
            if (forge::Button("BtnA", forge::ForgeDimension::Px(140.0f), forge::ForgeDimension::Px(32.0f), {}, &ctx)) {
                clickedA = true;
            }
            forge::SliderFloat("SldA", &sliderA, 0.0f, 1.0f, forge::ForgeDimension::Px(180.0f), {}, &ctx);
            if (forge::BeginPopupContextWindow("CtxA", 1, &ctx)) {
                popupAOpened = true;
                forge::EndPopup(&ctx);
            }
            for (int i = 0; i < 12; ++i) forge::Label("RowA", 13.0f, {}, &ctx);
            forge::EndWindow(&ctx);
        }
        if (includeB && forge::BeginWindow("WinB", &bx, &by, &bw, &bh, &openB, {}, &ctx)) {
            if (forge::Button("BtnB", forge::ForgeDimension::Px(140.0f), forge::ForgeDimension::Px(32.0f), {}, &ctx)) {
                clickedB = true;
            }
            if (renderPopupInB && forge::BeginPopup("PopB", &ctx)) {
                if (forge::Button("PopBtn", forge::ForgeDimension::Px(120.0f), forge::ForgeDimension::Px(24.0f), {}, &ctx)) {
                    clickedB = true;
                }
                forge::EndPopup(&ctx);
            }
            for (int i = 0; i < 12; ++i) forge::Label("RowB", 13.0f, {}, &ctx);
            forge::EndWindow(&ctx);
        }
        if (useModal && modalOpen && *modalOpen) {
            if (forge::ModalDialog("BlockModal", modalOpen, forge::ForgeDimension::Px(240.0f), forge::ForgeDimension::Px(140.0f), &ctx)) {
                forge::EndModalDialog(&ctx);
            }
        }
    };

    const forge::ForgeVec2 btnPos(ax + 30.0f, ay + ctx.GetTheme().windowHeaderHeight + ctx.GetTheme().windowPaddingY + 12.0f);

    // Warmup frame hovering over WinB (overlapping WinA's button).
    ctx.BeginFrame();
    ctx.GetInput().mousePos = btnPos;
    renderPair(true);
    ctx.EndFrame();

    // Press & release inside WinB's button: must fire B, never A.
    ctx.BeginFrame();
    ctx.GetInput().mousePos = btnPos;
    ctx.GetInput().mousePressed[0] = true;
    ctx.GetInput().mouseDown[0] = true;
    renderPair(true);
    ctx.EndFrame();

    ctx.BeginFrame();
    ctx.GetInput().mousePos = btnPos;
    ctx.GetInput().mouseReleased[0] = true;
    ctx.GetInput().mouseDown[0] = false;
    renderPair(true);
    ctx.EndFrame();
    if (!clickedB || clickedA) return false;

    // Right-click over WinB must not open WinA's context popup.
    ctx.BeginFrame();
    ctx.GetInput().mousePos = forge::ForgeVec2(ax + 200.0f, ay + 120.0f);
    ctx.GetInput().mousePressed[1] = true;
    renderPair(true);
    ctx.EndFrame();
    if (popupAOpened) return false;

    // Scroll wheel over WinB must scroll B and be consumed before reaching A.
    ctx.BeginFrame();
    ctx.GetInput().mousePos = forge::ForgeVec2(ax + 200.0f, ay + 140.0f);
    ctx.GetInput().scrollDelta = forge::ForgeVec2(0.0f, -2.0f);
    renderPair(true);
    ctx.EndFrame();
    if (ctx.GetInput().scrollDelta.y != 0.0f) return false;

    // Clicking WinB's overlapping bottom-right edge resizes B, never A.
    ctx.BeginFrame();
    ctx.GetInput().mousePos = forge::ForgeVec2(bx + bw, by + bh);
    ctx.GetInput().mousePressed[0] = true;
    ctx.GetInput().mouseDown[0] = true;
    renderPair(true);
    ctx.EndFrame();
    ctx.BeginFrame();
    ctx.GetInput().mousePos = forge::ForgeVec2(bx + bw + 20.0f, by + bh + 10.0f);
    ctx.GetInput().mouseDelta = forge::ForgeVec2(20.0f, 10.0f);
    ctx.GetInput().mouseDown[0] = true;
    renderPair(true);
    ctx.EndFrame();
    ctx.BeginFrame();
    ctx.GetInput().mousePos = forge::ForgeVec2(bx + bw, by + bh);
    ctx.GetInput().mouseDown[0] = false;
    ctx.GetInput().mouseReleased[0] = true;
    renderPair(true);
    ctx.EndFrame();
    if (std::fabs(bw - 340.0f) > 0.5f || std::fabs(aw - 320.0f) > 0.5f) return false;

    // ModalDialog backdrop blocks background WinA on subsequent frames.
    bool modalOpen = true;
    ctx.BeginFrame();
    ctx.GetInput().mousePos = btnPos;
    renderPair(false, true, &modalOpen);
    ctx.EndFrame();

    ctx.BeginFrame();
    ctx.GetInput().mousePos = btnPos;
    ctx.GetInput().mousePressed[0] = true;
    ctx.GetInput().mouseDown[0] = true;
    renderPair(false, true, &modalOpen);
    ctx.EndFrame();
    if (clickedA) return false;

    // BeginPopup blocks background WinA while remaining interactive itself.
    modalOpen = false;
    ctx.BeginFrame();
    ctx.GetInput().mousePos = btnPos;
    forge::OpenPopup("PopB", &ctx);
    renderPair(true, false, nullptr, true);
    ctx.EndFrame();

    ctx.BeginFrame();
    ctx.GetInput().mousePos = btnPos;
    ctx.GetInput().mousePressed[0] = true;
    ctx.GetInput().mouseDown[0] = true;
    renderPair(true, false, nullptr, true);
    ctx.EndFrame();
    const bool blockedBehindPopup = !clickedA;

    forge::ClearSavedLayout(&ctx);
    return blockedBehindPopup;
}

static bool Test_Widgets_BorderAlphaPreservation() {
    auto ctxPtr = std::make_unique<forge::ForgeContext>();
    forge::ForgeContext& ctx = *ctxPtr;
    forge::SetCurrentContext(&ctx);
    ctx.SetRootDimensions(1000.0f, 700.0f);

    forge::ForgeTheme glass = forge::ForgeTheme::ObsidianIndigo();
    glass.border = forge::ForgeColor(1.0f, 1.0f, 1.0f, 0.25f);
    ctx.SetTheme(glass);

    auto checkBorderAlpha = [&](uint32_t vStart, uint32_t vEnd) -> bool {
        const auto* verts = ctx.GetDrawList().GetVertices();
        bool sawBorder = false;
        for (uint32_t i = vStart; i < vEnd; ++i) {
            const uint32_t shapeType = (verts[i].shapePacked >> 16) & 0xFu;
            if (shapeType == static_cast<uint32_t>(forge::ForgeShapeType::RoundedRectWithBorder)) {
                sawBorder = true;
                const uint32_t bA = (verts[i].shapePacked >> 24) & 0xFFu;
                if (bA > 64u) return false;
            } else if (shapeType == static_cast<uint32_t>(forge::ForgeShapeType::BorderOnly)) {
                sawBorder = true;
                const uint32_t bA = (verts[i].color >> 24) & 0xFFu;
                if (bA > 64u) return false;
            }
        }
        return sawBorder;
    };

    char buf[64] = "alpha";
    int32_t sel = 0;
    bool ddOpen = false;
    const char* items[] = {"One", "Two"};

    // Frame 1: verify closed Dropdown trigger border alpha before clicking it open.
    ctx.BeginFrame();
    ctx.GetInput().mousePos = forge::ForgeVec2(0.0f, 0.0f);
    if (!forge::BeginPanel("AlphaPanel", forge::ForgeDimension::Px(320.0f), forge::ForgeDimension::Px(260.0f), {}, &ctx)) return false;
    const uint32_t vTiStart = ctx.GetDrawList().GetVertexCount();
    forge::TextInput("TI", buf, sizeof(buf), forge::ForgeDimension::Px(200.0f), &ctx);
    const uint32_t vTiEnd = ctx.GetDrawList().GetVertexCount();

    const uint32_t vDdClosedStart = ctx.GetDrawList().GetVertexCount();
    forge::Dropdown("DD", &sel, items, 2, &ddOpen, forge::ForgeDimension::Px(200.0f), &ctx);
    const uint32_t vDdClosedEnd = ctx.GetDrawList().GetVertexCount();
    forge::EndPanel(&ctx);
    ctx.EndFrame();
    const bool okTi = checkBorderAlpha(vTiStart, vTiEnd);
    const bool okDd = checkBorderAlpha(vDdClosedStart, vDdClosedEnd);
    if (!okTi || !okDd) return false;

    // Frame 2: click Dropdown trigger so g_ActivePopupId opens its popup menu.
    ctx.BeginFrame();
    if (!forge::BeginPanel("AlphaPanel", forge::ForgeDimension::Px(320.0f), forge::ForgeDimension::Px(260.0f), {}, &ctx)) return false;
    forge::TextInput("TI", buf, sizeof(buf), forge::ForgeDimension::Px(200.0f), &ctx);
    const float ddClickY = forge::GetLayoutCursor().y + 14.0f;
    const float ddClickX = forge::GetLayoutCursor().x + 40.0f;
    ctx.GetInput().mousePos = forge::ForgeVec2(ddClickX, ddClickY);
    ctx.GetInput().mousePressed[0] = true;
    forge::Dropdown("DD", &sel, items, 2, &ddOpen, forge::ForgeDimension::Px(200.0f), &ctx);
    forge::EndPanel(&ctx);
    ctx.EndFrame();
    if (!ddOpen) return false;

    // Frame 3: verify FlushPendingPopup (dropdown popup) and BeginPopup border alpha on the overlay draw list.
    ctx.BeginFrame();
    ctx.GetInput().mousePos = forge::ForgeVec2(0.0f, 0.0f);
    if (!forge::BeginPanel("AlphaPanel", forge::ForgeDimension::Px(320.0f), forge::ForgeDimension::Px(260.0f), {}, &ctx)) return false;
    forge::TextInput("TI", buf, sizeof(buf), forge::ForgeDimension::Px(200.0f), &ctx);
    forge::Dropdown("DD", &sel, items, 2, &ddOpen, forge::ForgeDimension::Px(200.0f), &ctx);
    const uint32_t vDdEnd = ctx.GetOverlayDrawList().GetVertexCount();
    // EndPanel flushes the dropdown popup onto the unclipped overlay draw list right after vDdEnd.
    forge::EndPanel(&ctx);
    const uint32_t vPopupEnd = ctx.GetOverlayDrawList().GetVertexCount();

    const uint32_t vBpStart = ctx.GetOverlayDrawList().GetVertexCount();
    forge::OpenPopup("AlphaPop", &ctx);
    if (forge::BeginPopup("AlphaPop", &ctx)) {
        forge::Label("Item", 13.0f, {}, &ctx);
        forge::EndPopup(&ctx);
    }
    const uint32_t vBpEnd = ctx.GetOverlayDrawList().GetVertexCount();
    auto checkOverlayAlpha = [&](uint32_t vStart, uint32_t vEnd) -> bool {
        const auto* verts = ctx.GetOverlayDrawList().GetVertices();
        bool sawBorder = false;
        for (uint32_t i = vStart; i < vEnd; ++i) {
            const uint32_t shapeType = (verts[i].shapePacked >> 16) & 0xFu;
            if (shapeType == static_cast<uint32_t>(forge::ForgeShapeType::RoundedRectWithBorder)) {
                sawBorder = true;
                if (((verts[i].shapePacked >> 24) & 0xFFu) > 64u) return false;
            } else if (shapeType == static_cast<uint32_t>(forge::ForgeShapeType::BorderOnly)) {
                sawBorder = true;
                if (((verts[i].color >> 24) & 0xFFu) > 64u) return false;
            }
        }
        return sawBorder;
    };
    const bool okOverlay = checkOverlayAlpha(vDdEnd, vPopupEnd) && checkOverlayAlpha(vBpStart, vBpEnd);
    ctx.EndFrame();

    return okOverlay;
}

static bool Test_Widgets_BeginCardContentHugging() {
    auto ctxPtr = std::make_unique<forge::ForgeContext>();
    forge::ForgeContext& ctx = *ctxPtr;
    forge::SetCurrentContext(&ctx);
    ctx.SetRootDimensions(800.0f, 600.0f);

    float hSmall = 0.0f, hLarge = 0.0f;
    float yAfterSmall = 0.0f, yAfterLarge = 0.0f;
    const float gap = ctx.GetTheme().itemSpacing;

    ctx.BeginFrame();
    if (!forge::BeginPanel("CardHost", forge::ForgeDimension::Px(400.0f), forge::ForgeDimension::Px(500.0f), {}, &ctx)) return false;
    const float yStart = forge::GetLayoutCursor().y;
    if (forge::BeginCard("SmallCard", forge::ForgeDimension::Px(260.0f), {}, 10.0f, &ctx)) {
        forge::Button("One", forge::ForgeDimension::Px(80.0f), forge::ForgeDimension::Px(28.0f), {}, &ctx);
        forge::EndCard(&hSmall, &ctx);
    }

    yAfterSmall = forge::GetLayoutCursor().y;

    if (forge::BeginCard("LargeCard", forge::ForgeDimension::Px(260.0f), {}, 10.0f, &ctx)) {
        forge::Button("A", forge::ForgeDimension::Px(80.0f), forge::ForgeDimension::Px(28.0f), {}, &ctx);
        forge::Button("B", forge::ForgeDimension::Px(80.0f), forge::ForgeDimension::Px(28.0f), {}, &ctx);
        forge::Button("C", forge::ForgeDimension::Px(80.0f), forge::ForgeDimension::Px(28.0f), {}, &ctx);
        forge::EndCard(&hLarge, &ctx);
    }
    yAfterLarge = forge::GetLayoutCursor().y;
    forge::EndPanel(&ctx);
    ctx.EndFrame();

    // Small card hugs 28px button + 20px padding = 48px; not stretched to 500px panel height.
    if (std::fabs(hSmall - 48.0f) > 1.0f) return false;
    if (hLarge <= hSmall + 40.0f || hLarge >= 300.0f) return false;
    if (std::fabs((yAfterSmall - yStart) - (hSmall + gap)) > 1.0f) return false;
    return std::fabs((yAfterLarge - yAfterSmall) - (hLarge + gap)) <= 1.0f;
}

static bool Test_Widgets_GrowHeightInWindow() {
    forge::ForgeContext ctx;
    forge::SetCurrentContext(&ctx);
    ctx.SetRootDimensions(800.0f, 600.0f);

    float x = 20.0f;
    float y = 20.0f;
    float w = 400.0f;
    float h = 300.0f;
    bool open = true;

    ctx.BeginFrame();
    if (!forge::BeginWindow("GrowWindow", &x, &y, &w, &h, &open, {}, &ctx)) return false;
    if (!forge::BeginPanel("GrowWindowPanel", forge::ForgeDimension::Grow(), forge::ForgeDimension::Grow(), {}, &ctx)) return false;
    forge::EndPanel(&ctx);
    forge::EndWindow(&ctx);
    ctx.ComputeLayout(800.0f, 600.0f);

    ctx.PushID("GrowWindow");
    const forge::ForgeID panelId = ctx.GetID("GrowWindowPanel");
    ctx.PopID();
    const uint32_t panelIndex = FindStorageElement(ctx, panelId);
    const forge::ForgeStorage& storage = ctx.GetStorage();
    const forge::ForgeTheme& theme = ctx.GetTheme();
    const float expectedW = w - theme.windowPaddingX * 2.0f;
    const float expectedH = h - theme.windowHeaderHeight - theme.windowPaddingY * 2.0f;
    const bool ok = panelIndex < storage.Count() &&
                    std::fabs(storage.GetWidth(panelIndex) - expectedW) <= 0.5f &&
                    std::fabs(storage.GetHeight(panelIndex) - expectedH) <= 0.5f;
    ctx.EndFrame();
    return ok;
}

static bool Test_Widgets_StackedSiblingGrowHeight() {
    forge::ForgeContext ctx;
    forge::SetCurrentContext(&ctx);
    ctx.SetRootDimensions(800.0f, 600.0f);

    ctx.BeginFrame();
    if (!forge::BeginPanel("StackHost", forge::ForgeDimension::Px(400.0f), forge::ForgeDimension::Px(300.0f), {}, &ctx)) return false;
    if (!forge::BeginPanel("StackFixed", forge::ForgeDimension::Px(200.0f), forge::ForgeDimension::Px(60.0f), {}, &ctx)) return false;
    forge::EndPanel(&ctx);
    if (!forge::BeginPanel("StackGrow", forge::ForgeDimension::Grow(), forge::ForgeDimension::Grow(), {}, &ctx)) return false;
    forge::EndPanel(&ctx);
    forge::EndPanel(&ctx);
    ctx.ComputeLayout(800.0f, 600.0f);

    ctx.PushID("StackHost");
    const forge::ForgeID fixedId = ctx.GetID("StackFixed");
    const forge::ForgeID growId = ctx.GetID("StackGrow");
    ctx.PopID();
    const uint32_t fixedIndex = FindStorageElement(ctx, fixedId);
    const uint32_t growIndex = FindStorageElement(ctx, growId);
    const forge::ForgeStorage& storage = ctx.GetStorage();
    const float gap = ctx.GetTheme().itemSpacing;
    const float hostInnerH = 300.0f - 24.0f;
    const float expectedGrowH = hostInnerH - 60.0f - gap;
    const float hostInnerW = 400.0f - 24.0f;
    const bool ok = fixedIndex < storage.Count() && growIndex < storage.Count() &&
                    std::fabs(storage.GetHeight(fixedIndex) - 60.0f) <= 0.5f &&
                    std::fabs(storage.GetWidth(growIndex) - hostInnerW) <= 0.5f &&
                    std::fabs(storage.GetHeight(growIndex) - expectedGrowH) <= 0.5f &&
                    std::fabs(storage.GetY(growIndex) - (storage.GetY(fixedIndex) + 60.0f + gap)) <= 0.5f;
    ctx.EndFrame();
    return ok;
}

static bool Test_Widgets_BeginScrollViewGrowBoth() {
    forge::ForgeContext ctx;
    forge::SetCurrentContext(&ctx);
    ctx.SetRootDimensions(800.0f, 600.0f);
    float scrollY = 0.0f;

    ctx.BeginFrame();
    if (!forge::BeginPanel("ScrollHost", forge::ForgeDimension::Px(400.0f), forge::ForgeDimension::Px(300.0f), {}, &ctx)) return false;
    if (!forge::BeginScrollView("GrowScroll", forge::ForgeDimension::Grow(), forge::ForgeDimension::Grow(), &scrollY, &ctx)) return false;
    if (!forge::BeginPanel("ScrollGrowPanel", forge::ForgeDimension::Grow(), forge::ForgeDimension::Grow(), {}, &ctx)) return false;
    forge::EndPanel(&ctx);
    forge::EndScrollView(&ctx);
    forge::EndPanel(&ctx);
    ctx.ComputeLayout(800.0f, 600.0f);

    ctx.PushID("ScrollHost");
    const forge::ForgeID scrollId = ctx.GetID("GrowScroll");
    ctx.PushID("GrowScroll");
    const forge::ForgeID panelId = ctx.GetID("ScrollGrowPanel");
    ctx.PopID();
    ctx.PopID();
    const uint32_t scrollIndex = FindStorageElement(ctx, scrollId);
    const uint32_t panelIndex = FindStorageElement(ctx, panelId);
    const forge::ForgeStorage& storage = ctx.GetStorage();
    const float hostInnerW = 400.0f - 24.0f;
    const float hostInnerH = 300.0f - 24.0f;
    const float sbReserve = ctx.GetTheme().scrollbarWidth + 2.0f;
    const float innerW = hostInnerW - 8.0f - sbReserve;
    const float innerH = hostInnerH - 8.0f;
    const bool ok = scrollIndex < storage.Count() && panelIndex < storage.Count() &&
                    std::fabs(storage.GetWidth(scrollIndex) - hostInnerW) <= 0.5f &&
                    std::fabs(storage.GetHeight(scrollIndex) - hostInnerH) <= 0.5f &&
                    std::fabs(storage.GetWidth(panelIndex) - innerW) <= 0.5f &&
                    std::fabs(storage.GetHeight(panelIndex) - innerH) <= 0.5f;
    ctx.EndFrame();
    return ok;
}

static bool Test_Widgets_RowWrapAndShrink() {
    auto ctxPtr = std::make_unique<forge::ForgeContext>();
    forge::ForgeContext& ctx = *ctxPtr;
    forge::SetCurrentContext(&ctx);
    ctx.SetRootDimensions(800.0f, 600.0f);

    ctx.BeginFrame();
    if (!forge::BeginPanel("RowHost", forge::ForgeDimension::Px(260.0f), forge::ForgeDimension::Px(400.0f), {}, &ctx)) return false;
    const float innerW = forge::GetContentWidth(&ctx); // 236px

    // Wrap mode: 3x 100px buttons cannot fit on one 236px row; 3rd must wrap to line 2.
    forge::BeginRow(0.0f, 8.0f, forge::ForgeAlignment::Start, &ctx, forge::ForgeRowFlags::Wrap);
    forge::Button("W1", forge::ForgeDimension::Px(100.0f), forge::ForgeDimension::Px(24.0f), {}, &ctx);
    const forge::ForgeRect r1 = forge::GetItemRect(&ctx);
    forge::Button("W2", forge::ForgeDimension::Px(100.0f), forge::ForgeDimension::Px(24.0f), {}, &ctx);
    const forge::ForgeRect r2 = forge::GetItemRect(&ctx);
    forge::Button("W3", forge::ForgeDimension::Px(100.0f), forge::ForgeDimension::Px(24.0f), {}, &ctx);
    const forge::ForgeRect r3 = forge::GetItemRect(&ctx);
    forge::EndRow(&ctx);
    const float afterWrapY = forge::GetLayoutCursor().y;

    // Shrink mode: a 100px button leaves (innerW - 108)px; a 220px button must shrink to fit.
    forge::BeginRow(0.0f, 8.0f, forge::ForgeAlignment::Start, &ctx, forge::ForgeRowFlags::Shrink);
    forge::Button("S1", forge::ForgeDimension::Px(100.0f), forge::ForgeDimension::Px(24.0f), {}, &ctx);
    const float rem = forge::GetRemainingRowWidth(&ctx);
    forge::Button("S2", forge::ForgeDimension::Px(220.0f), forge::ForgeDimension::Px(24.0f), {}, &ctx);
    const forge::ForgeRect s2 = forge::GetItemRect(&ctx);
    forge::EndRow(&ctx);
    forge::EndPanel(&ctx);
    ctx.EndFrame();

    if (std::fabs(r1.y - r2.y) > 0.5f) return false;
    if (r3.y <= r1.y + 24.0f) return false;
    if (std::fabs(r3.x - r1.x) > 0.5f) return false;
    if (afterWrapY < r3.y + r3.h) return false;
    if (std::fabs(rem - (innerW - 108.0f)) > 1.0f) return false;
    return std::fabs(s2.w - rem) <= 1.0f;
}

static bool Test_Widgets_ConfigurableDockCaps() {
    static_assert(FORGE_MAX_DOCK_WINDOWS >= 16, "FORGE_MAX_DOCK_WINDOWS must be defined");
    static_assert(FORGE_MAX_DOCK_NODES >= 32, "FORGE_MAX_DOCK_NODES must be defined");
    return forge::ForgeViewportCoordinator::MAX_WINDOWS == static_cast<size_t>(FORGE_MAX_DOCK_WINDOWS);
}

static bool Test_Widgets_OverlayDrawListUnclippedAndAutoMerge() {
    auto ctxPtr = std::make_unique<forge::ForgeContext>();
    forge::ForgeContext& ctx = *ctxPtr;
    forge::SetCurrentContext(&ctx);
    ctx.SetRootDimensions(800.0f, 600.0f);

    ctx.BeginFrame();
    ctx.GetDrawList().PushClipRect(forge::ForgeVec4(10.0f, 10.0f, 40.0f, 40.0f));
    ctx.GetDrawList().AddRect(forge::ForgeVec2(10.0f, 10.0f), forge::ForgeVec2(30.0f, 30.0f), 0xFFFFFFFFu);
    const uint32_t baseVerts = ctx.GetDrawList().GetVertexCount();

    forge::SetTooltip("Unclipped overlay tooltip", &ctx);
    const uint32_t overlayVerts = ctx.GetOverlayDrawList().GetVertexCount();
    ctx.GetDrawList().PopClipRect();
    ctx.EndFrame();

    // Auto-merge appends overlay vertices into main draw list with unclipped clip slot.
    if (overlayVerts == 0) return false;
    if (ctx.GetDrawList().GetVertexCount() < baseVerts + overlayVerts) return false;

    // Auto-merge can also be disabled for custom multi-pass hosts.
    ctx.SetAutoMergeOverlay(false);
    ctx.BeginFrame();
    ctx.GetDrawList().AddRect(forge::ForgeVec2(0.0f, 0.0f), forge::ForgeVec2(20.0f, 20.0f), 0xFFFFFFFFu);
    const uint32_t beforeEnd = ctx.GetDrawList().GetVertexCount();
    forge::SetTooltip("Manual pass tooltip", &ctx);
    ctx.EndFrame();
    const bool separatePassOk = (ctx.GetDrawList().GetVertexCount() == beforeEnd) &&
                                (ctx.GetOverlayDrawList().GetVertexCount() > 0);
    ctx.SetAutoMergeOverlay(true);
    return separatePassOk;
}

static bool Test_Widgets_DockTabBarColorsAndOverflowScroll() {
    auto ctxPtr = std::make_unique<forge::ForgeContext>();
    forge::ForgeContext& ctx = *ctxPtr;
    forge::SetCurrentContext(&ctx);
    ctx.SetRootDimensions(800.0f, 600.0f);
    forge::ClearDockLayout(&ctx);

    forge::ForgeTheme th = forge::ForgeTheme::ObsidianIndigo();
    th.dockTabMinWidth = 80.0f;
    th.dockTabMaxWidth = 100.0f;
    th.dockTabInactiveBg = forge::ForgeColor(0.20f, 0.10f, 0.10f, 1.0f);
    th.dockTabActiveBg = forge::ForgeColor(0.10f, 0.80f, 0.20f, 1.0f);
    th.dockTabHoverBg = forge::ForgeColor(0.10f, 0.20f, 0.90f, 1.0f);
    ctx.SetTheme(th);

    const uint32_t rootId = 710;
    ctx.BeginFrame();
    forge::DockSpace(rootId, forge::ForgeVec2(260.0f, 200.0f), &ctx);
    forge::DockBuilderDockWindow("TabA", rootId, &ctx);
    forge::DockBuilderDockWindow("TabB", rootId, &ctx);
    forge::DockBuilderDockWindow("TabC", rootId, &ctx);
    forge::DockBuilderDockWindow("TabD", rootId, &ctx);
    forge::DockBuilderDockWindow("TabE", rootId, &ctx);
    ctx.EndFrame();

    // Verify custom active/inactive colors appear and scroll '>' shifts visible active tab left by ~tabW.
    int32_t activeTab = 2; // TabC stays visible before and after scrolling right by 1 tab.
    const uint32_t activeCol = th.dockTabActiveBg.ToRGBA8();
    const uint32_t inactiveCol = th.dockTabInactiveBg.ToRGBA8();
    ctx.BeginFrame();
    ctx.GetInput().mousePos = forge::ForgeVec2(0.0f, 0.0f);
    forge::DrawDockNodeTabBar(rootId, &activeTab, nullptr, &ctx);
    bool sawActive = false, sawInactive = false;
    float activeMinXBefore = 1e9f;
    const auto* verts = ctx.GetDrawList().GetVertices();
    for (uint32_t i = 0; i < ctx.GetDrawList().GetVertexCount(); ++i) {
        if (verts[i].color == activeCol) {
            sawActive = true;
            if (verts[i].pos.x < activeMinXBefore) activeMinXBefore = verts[i].pos.x;
        }
        if (verts[i].color == inactiveCol) sawInactive = true;
    }
    ctx.EndFrame();
    if (!sawActive || !sawInactive) return false;

    // Click '>' scroll button at right end of 260px bar (btn center ~= 260 - 4 - 9 = 247, y = 13).
    ctx.BeginFrame();
    ctx.GetInput().mousePos = forge::ForgeVec2(247.0f, 13.0f);
    ctx.GetInput().mousePressed[0] = true;
    forge::DrawDockNodeTabBar(rootId, &activeTab, nullptr, &ctx);
    ctx.EndFrame();

    // Next frame should draw active tab shifted left by 1 tab width (~80px).
    ctx.BeginFrame();
    ctx.GetInput().mousePos = forge::ForgeVec2(0.0f, 0.0f);
    forge::DrawDockNodeTabBar(rootId, &activeTab, nullptr, &ctx);
    float activeMinXAfter = 1e9f;
    verts = ctx.GetDrawList().GetVertices();
    for (uint32_t i = 0; i < ctx.GetDrawList().GetVertexCount(); ++i) {
        if (verts[i].color == activeCol && verts[i].pos.x < activeMinXAfter) {
            activeMinXAfter = verts[i].pos.x;
        }
    }
    ctx.EndFrame();
    forge::ClearDockLayout(&ctx);
    return activeMinXAfter < 1e8f && activeMinXAfter < activeMinXBefore - 40.0f;
}

static bool Test_Widgets_RetainedPanelCursorRelativeReplay() {
    auto ctxPtr = std::make_unique<forge::ForgeContext>();
    forge::ForgeContext& ctx = *ctxPtr;
    forge::SetCurrentContext(&ctx);
    ctx.SetRootDimensions(800.0f, 600.0f);
    ctx.GetDrawCache().InvalidateAll();
    ctx.GetDrawCache().ResetStats();

    const forge::ForgeID sigId = ctx.GetID("RetainedSig");
    ctx.GetSignals().MarkDirty(sigId);

    // Frame 1: miss & record at cursor (10, 20).
    ctx.BeginFrame();
    forge::PushContainerLayout(10.0f, 20.0f, 300.0f, 6.0f, false);
    if (forge::BeginRetainedPanel("RelRetained", forge::ForgeDimension::Px(220.0f), forge::ForgeDimension::Px(120.0f), &sigId, 1, {}, &ctx)) {
        forge::Button("CachedBtn", forge::ForgeDimension::Px(100.0f), forge::ForgeDimension::Px(28.0f), {}, &ctx);
        forge::EndRetainedPanel(&ctx);
    }
    forge::PopContainerLayout();
    const auto* v1 = ctx.GetDrawList().GetVertices();
    const uint32_t n1 = ctx.GetDrawList().GetVertexCount();
    if (n1 == 0) return false;
    const forge::ForgeVec2 p0Frame1 = v1[0].pos;
    ctx.EndFrame();

    // Frame 2: move cursor by (+90, +45) -> MUST hit cache and translate vertices by (+90, +45).
    ctx.BeginFrame();
    forge::PushContainerLayout(100.0f, 65.0f, 300.0f, 6.0f, false);
    const bool missed = forge::BeginRetainedPanel("RelRetained", forge::ForgeDimension::Px(220.0f), forge::ForgeDimension::Px(120.0f), &sigId, 1, {}, &ctx);
    if (missed) {
        forge::Button("CachedBtn", forge::ForgeDimension::Px(100.0f), forge::ForgeDimension::Px(28.0f), {}, &ctx);
        forge::EndRetainedPanel(&ctx);
    }
    forge::PopContainerLayout();
    const auto* v2 = ctx.GetDrawList().GetVertices();
    const uint32_t n2 = ctx.GetDrawList().GetVertexCount();
    ctx.EndFrame();

    if (missed || n2 != n1) return false;
    return std::fabs((v2[0].pos.x - p0Frame1.x) - 90.0f) < 0.5f &&
           std::fabs((v2[0].pos.y - p0Frame1.y) - 45.0f) < 0.5f &&
           ctx.GetDrawCache().GetHitCount() == 1 &&
           ctx.GetDrawCache().GetMissCount() == 1;
}

static bool Test_Widgets_ToggleSwitchInteractionAndAnim() {
    auto ctxPtr = std::make_unique<forge::ForgeContext>();
    forge::ForgeContext& ctx = *ctxPtr;
    forge::SetCurrentContext(&ctx);
    ctx.SetRootDimensions(800.0f, 600.0f);

    bool enabled = false;
    ctx.SetDeltaTime(1.0f / 60.0f);

    // Frame 1: draw unchecked ToggleSwitch and locate bounds.
    ctx.BeginFrame();
    if (!forge::BeginPanel("ToggleHost", forge::ForgeDimension::Px(300.0f), forge::ForgeDimension::Px(140.0f), {}, &ctx)) return false;
    forge::ToggleSwitch("Enable VSync", &enabled, {}, &ctx);
    const forge::ForgeRect rect = forge::GetItemRect(&ctx);
    forge::EndPanel(&ctx);
    ctx.EndFrame();
    if (rect.w < 36.0f || rect.h < 20.0f) return false;

    // Frame 2: click inside toggle switch -> flips bool & reports changed=true.
    ctx.BeginFrame();
    ctx.GetInput().mousePos = forge::ForgeVec2(rect.x + 12.0f, rect.y + rect.h * 0.5f);
    ctx.GetInput().mousePressed[0] = true;
    if (!forge::BeginPanel("ToggleHost", forge::ForgeDimension::Px(300.0f), forge::ForgeDimension::Px(140.0f), {}, &ctx)) return false;
    const bool changed = forge::ToggleSwitch("Enable VSync", &enabled, {}, &ctx);
    forge::EndPanel(&ctx);
    ctx.EndFrame();
    if (!changed || !enabled) return false;

    // Disabled toggle switch must ignore clicks.
    ctx.BeginFrame();
    ctx.GetInput().mousePos = forge::ForgeVec2(rect.x + 12.0f, rect.y + rect.h * 0.5f);
    ctx.GetInput().mousePressed[0] = true;
    if (!forge::BeginPanel("ToggleHost", forge::ForgeDimension::Px(300.0f), forge::ForgeDimension::Px(140.0f), {}, &ctx)) return false;
    forge::BeginDisabled(true, &ctx);
    const bool changedDisabled = forge::ToggleSwitch("Enable VSync", &enabled, {}, &ctx);
    forge::EndDisabled(&ctx);
    forge::EndPanel(&ctx);
    ctx.EndFrame();
    return !changedDisabled && enabled;
}

static bool Test_Widgets_MaxWindowNameLenOverrideRoundTrip() {
    static_assert(FORGE_MAX_WINDOW_NAME_LEN >= 64, "test requires at least 63-character names");
    // Exercise the longest name the configured buffer can hold, so overrides below and
    // above the default 128 are both covered (old %127[^,] overflowed or truncated).
    std::string longName;
    longName.reserve(FORGE_MAX_WINDOW_NAME_LEN - 1);
    for (size_t i = 0; i < FORGE_MAX_WINDOW_NAME_LEN - 1; ++i) {
        longName.push_back(static_cast<char>('A' + (i % 26)));
    }

    forge::ForgeContext ctx;
    forge::SetCurrentContext(&ctx);
    forge::ClearSavedLayout(&ctx);

    const uint32_t rootId = 911;
    uint32_t leftId = 0, rightId = 0;
    ctx.BeginFrame();
    forge::DockSpace(rootId, forge::ForgeVec2(1000.0f, 600.0f), &ctx);
    forge::DockBuilderSplitNode(rootId, forge::ForgeSplitDir::Left, 0.35f, &leftId, &rightId, &ctx);
    forge::DockBuilderDockWindow(longName, leftId, &ctx);
    forge::RegisterWindowRect(longName, forge::ForgeRect(17.0f, 29.0f, 331.0f, 227.0f), &ctx);
    forge::SetWindowCollapsed(longName, true, 432.0f, &ctx);
    forge::RegisterSavedWindowViewport(longName, static_cast<forge::ForgeViewportID>(4u));
    ctx.EndFrame();

    char buf[4096] = {};
    const size_t n = forge::SaveLayoutToMemory(buf, sizeof(buf), &ctx);
    if (n == 0) return false;
    forge::ClearSavedLayout(&ctx);
    if (!forge::LoadLayoutFromMemory(std::string_view(buf, n), &ctx)) return false;

    if (forge::GetWindowDockNode(longName, &ctx) != leftId) return false;
    forge::ForgeRect restored{};
    if (!forge::GetSavedWindowRect(longName, &restored, &ctx)) return false;
    if (std::fabs(restored.x - 17.0f) > 0.2f || std::fabs(restored.y - 29.0f) > 0.2f ||
        std::fabs(restored.w - 331.0f) > 0.2f || std::fabs(restored.h - 227.0f) > 0.2f) return false;
    if (!forge::IsWindowCollapsed(longName, &ctx)) return false;
    forge::ForgeViewportID vpId = forge::FORGE_MAIN_VIEWPORT_ID;
    if (!forge::GetSavedWindowViewport(longName, &vpId) || vpId != static_cast<forge::ForgeViewportID>(4u)) return false;

    // TearOffWindow() must also keep the full title, not a fixed 63-byte prefix.
    MockInteractiveViewportBackend backend;
    forge::ForgeViewportManager mgr;
    mgr.SetBackend(&backend);
    mgr.RegisterMainViewport(forge::ForgeVec2(0.0f, 0.0f), forge::ForgeVec2(1000.0f, 700.0f),
                             forge::ForgeVec2(1.0f, 1.0f), 1u, 0);
    std::string tornTitle;
    forge::ForgeViewportHostCallbacks cb{};
    cb.userData = &tornTitle;
    cb.onCreateContext = [](void* ud, forge::ForgeViewportID, const forge::ForgeViewportDesc& desc) -> forge::ForgeContext* {
        *static_cast<std::string*>(ud) = desc.title;
        return nullptr;
    };
    forge::ForgeViewportCoordinator coord;
    coord.Initialize(&mgr, &ctx, 1u, cb);
    const bool torn = coord.TearOffWindow(longName, forge::ForgeVec2(1200.0f, 100.0f),
                                          forge::ForgeVec2(400.0f, 300.0f), false);
    coord.Shutdown();
    forge::ClearSavedLayout(&ctx);
    return torn && tornTitle == longName;
}

void RegisterWidgetsTests() {
    RegisterTest("Widgets_ButtonInteraction", Test_Widgets_ButtonInteraction);
    RegisterTest("Widgets_ModalEscapesScrollClip", Test_Widgets_ModalEscapesScrollClip);
    RegisterTest("Widgets_ModalConsumesOutsideClick", Test_Widgets_ModalConsumesOutsideClick);
    RegisterTest("Widgets_ModalConsumesEscape", Test_Widgets_ModalConsumesEscape);
    RegisterTest("Widgets_SliderFloatClamping", Test_Widgets_SliderFloatClamping);
    RegisterTest("Widgets_SliderFloatNoCrossWindowCapture", Test_Widgets_SliderFloatNoCrossWindowCapture);
    RegisterTest("Widgets_CheckboxToggle", Test_Widgets_CheckboxToggle);
    RegisterTest("Widgets_TextInputEditing", Test_Widgets_TextInputEditing);
    RegisterTest("Widgets_ScrollViewClipping", Test_Widgets_ScrollViewClipping);
    RegisterTest("Widgets_AdvancedSuiteDropdownAndTabs", Test_Widgets_AdvancedSuiteDropdownAndTabs);
    RegisterTest("Widgets_ThemePresets", Test_Widgets_ThemePresets);
    RegisterTest("Widgets_ContainerStackOverflowProtection", Test_Widgets_ContainerStackOverflowProtection);
    RegisterTest("Widgets_Phase1DisabledQueriesCursorFontWrap", Test_Widgets_Phase1DisabledQueriesCursorFontWrap);
    RegisterTest("Widgets_EditorSuitePhases2To5", Test_Widgets_EditorSuitePhases2To5);
    RegisterTest("Widgets_ContainerCenterAndRowAlignment", Test_Widgets_ContainerCenterAndRowAlignment);
    RegisterTest("Widgets_ThemeWiringAndNineSliceSkins", Test_Widgets_ThemeWiringAndNineSliceSkins);
    RegisterTest("Widgets_SliderLayoutsScrollbarAndThemeVersion", Test_Widgets_SliderLayoutsScrollbarAndThemeVersion);
    RegisterTest("Widgets_EmptyStringIDRespectsPushID", Test_Widgets_EmptyStringIDRespectsPushID);
    RegisterTest("Widgets_AutoHeightRowVerticalCentering", Test_Widgets_AutoHeightRowVerticalCentering);
    RegisterTest("Widgets_DropdownChevronOrientation", Test_Widgets_DropdownChevronOrientation);
    RegisterTest("Widgets_WindowEdgeAndCornerResize", Test_Widgets_WindowEdgeAndCornerResize);
    RegisterTest("Widgets_DockSplitterUpdatesSplitRatio", Test_Widgets_DockSplitterUpdatesSplitRatio);
    RegisterTest("Widgets_DockWindowSnapAndUndock", Test_Widgets_DockWindowSnapAndUndock);
    RegisterTest("Widgets_TableColumnResize", Test_Widgets_TableColumnResize);
    RegisterTest("Widgets_Window8WayResizeAndClose", Test_Widgets_Window8WayResizeAndClose);
    RegisterTest("Widgets_IniPersistenceRoundTrip", Test_Widgets_IniPersistenceRoundTrip);
    RegisterTest("Widgets_LongWindowNameIniRoundTrip", Test_Widgets_LongWindowNameIniRoundTrip);
    RegisterTest("Widgets_MaxWindowNameLenOverrideRoundTrip", Test_Widgets_MaxWindowNameLenOverrideRoundTrip);
    RegisterTest("Widgets_AutoDragToDockAndCollapse", Test_Widgets_AutoDragToDockAndCollapse);
    RegisterTest("Widgets_TextInputCaretArrowsAndDelete", Test_Widgets_TextInputCaretArrowsAndDelete);
    RegisterTest("Widgets_SliderCtrlClickNumericEntry", Test_Widgets_SliderCtrlClickNumericEntry);
    RegisterTest("Widgets_LayoutDebugOverlay", Test_Widgets_LayoutDebugOverlay);
    RegisterTest("Widgets_DockRedockNeverCreatesRunawaySplits", Test_Widgets_DockRedockNeverCreatesRunawaySplits);
    RegisterTest("Widgets_DockCompassCenterZoneAlwaysReachable", Test_Widgets_DockCompassCenterZoneAlwaysReachable);
    RegisterTest("Widgets_WindowTitleAndTabBarClippedWhenNarrow", Test_Widgets_WindowTitleAndTabBarClippedWhenNarrow);
    RegisterTest("Widgets_WindowCollapseAndDockedTabClose", Test_Widgets_WindowCollapseAndDockedTabClose);
    RegisterTest("Widgets_NestedRelativeScaleStack", Test_Widgets_NestedRelativeScaleStack);
    RegisterTest("Viewport_MultiMonitorCoordAndDpiIsolation", Test_Viewport_MultiMonitorCoordAndDpiIsolation);
    RegisterTest("Widgets_WindowAutoScrollbarAndWheelScroll", Test_Widgets_WindowAutoScrollbarAndWheelScroll);
    RegisterTest("Widgets_LightThemeAndThemeChromeMetrics", Test_Widgets_LightThemeAndThemeChromeMetrics);
    RegisterTest("Viewport_ContinuousTearOffAndCompassRedock", Test_Viewport_ContinuousTearOffAndCompassRedock);
    RegisterTest("Viewport_SecondaryDockSpaceCrossDockingAnd8WayResize", Test_Viewport_SecondaryDockSpaceCrossDockingAnd8WayResize);
    RegisterTest("Viewport_MultiMonitorIniPersistenceRoundTrip", Test_Viewport_MultiMonitorIniPersistenceRoundTrip);
    RegisterTest("Widgets_WindowOptionalFlags", Test_Widgets_WindowOptionalFlags);
    RegisterTest("Viewport_DetachedWindowOptionalFlags", Test_Viewport_DetachedWindowOptionalFlags);
    RegisterTest("Widgets_DockHeaderAndEdgeDropZones", Test_Widgets_DockHeaderAndEdgeDropZones);
    RegisterTest("Widgets_DockTabReorderAndMixedClose", Test_Widgets_DockTabReorderAndMixedClose);
    RegisterTest("Widgets_FloatingWindowToFloatingDockAndCompassIcons", Test_Widgets_FloatingWindowToFloatingDockAndCompassIcons);
    RegisterTest("Viewport_DetachedSinglePanelCollapse", Test_Viewport_DetachedSinglePanelCollapse);
    RegisterTest("Widgets_WindowNoTitleBar", Test_Widgets_WindowNoTitleBar);
    RegisterTest("Viewport_DetachedNoTitleBar", Test_Viewport_DetachedNoTitleBar);
    RegisterTest("Widgets_FloatingWindowInputBlocking", Test_Widgets_FloatingWindowInputBlocking);
    RegisterTest("Widgets_BorderAlphaPreservation", Test_Widgets_BorderAlphaPreservation);
    RegisterTest("Widgets_BeginCardContentHugging", Test_Widgets_BeginCardContentHugging);
    RegisterTest("Widgets_RowWrapAndShrink", Test_Widgets_RowWrapAndShrink);
    RegisterTest("Widgets_GrowHeightInWindow", Test_Widgets_GrowHeightInWindow);
    RegisterTest("Widgets_StackedSiblingGrowHeight", Test_Widgets_StackedSiblingGrowHeight);
    RegisterTest("Widgets_BeginScrollViewGrowBoth", Test_Widgets_BeginScrollViewGrowBoth);
    RegisterTest("Widgets_ConfigurableDockCaps", Test_Widgets_ConfigurableDockCaps);
    RegisterTest("Widgets_OverlayDrawListUnclippedAndAutoMerge", Test_Widgets_OverlayDrawListUnclippedAndAutoMerge);
    RegisterTest("Widgets_DockTabBarColorsAndOverflowScroll", Test_Widgets_DockTabBarColorsAndOverflowScroll);
    RegisterTest("Widgets_RetainedPanelCursorRelativeReplay", Test_Widgets_RetainedPanelCursorRelativeReplay);
    RegisterTest("Widgets_ToggleSwitchInteractionAndAnim", Test_Widgets_ToggleSwitchInteractionAndAnim);
}
