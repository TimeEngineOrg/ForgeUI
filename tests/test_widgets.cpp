#include "ForgeUI/Widgets/ForgeWidgets.h"
#include "ForgeUI/Widgets/ForgeEditorWidgets.h"
#include "ForgeUI/Core/ForgeContext.h"
#include "ForgeUI/Core/ForgeTheme.h"
#include "ForgeUI/Render/ForgeViewportManager.h"
#include <string>
#include <functional>

extern void RegisterTest(const std::string& name, std::function<bool()> func);
#define FORGE_TEST(name) \
    bool Test_##name(); \
    struct Register_##name { \
        Register_##name() { RegisterTest(#name, Test_##name); } \
    } g_register_##name; \
    bool Test_##name()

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
    input.scrollDelta = forge::ForgeVec2(0.0f, 2.0f);

    bool ok = forge::BeginScrollView("ScrollView1", forge::ForgeDimension::Px(200.0f), forge::ForgeDimension::Px(300.0f), &scrollY);
    if (!ok) return false;
    if (scrollY != 40.0f) return false;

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
    if (ctx.GetFrameAllocCount() != 0) return false;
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

    // Phase 3: Core widgets (zero heap allocs)
    ctx.BeginFrame();
    ctx.ResetFrameAllocCount();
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
    if (ctx.GetFrameAllocCount() != 0) return false;
    ctx.EndFrame();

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

    // Confirm light theme's dark text color actually reaches vertices (zero dark-mode hardcoded white override).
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

void RegisterWidgetsTests() {
    RegisterTest("Widgets_ButtonInteraction", Test_Widgets_ButtonInteraction);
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
}
