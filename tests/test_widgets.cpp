#include "ForgeUI/Widgets/ForgeWidgets.h"
#include "ForgeUI/Widgets/ForgeEditorWidgets.h"
#include "ForgeUI/Core/ForgeContext.h"
#include "ForgeUI/Core/ForgeTheme.h"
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
    input.mousePos = forge::ForgeVec2(50.0f, 10.0f);
    input.mousePressed[0] = true;

    forge::TextInput("UserName", buffer, sizeof(buffer));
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
}
