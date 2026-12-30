#pragma once

#include "ForgeTypes.h"
#include "ForgeID.h"
#include "ForgeArena.h"
#include "ForgeStorage.h"
#include "ForgeInput.h"
#include "ForgeAnim.h"
#include "ForgeGpuAnim.h"
#include "ForgeNav.h"
#include "ForgeSignal.h"
#include "ForgeSemantics.h"
#include "ForgeTheme.h"
#include "../Render/ForgeDrawList.h"
#include "../Render/ForgeDrawCache.h"
#include "../Render/ForgeSceneBuffer.h"
#include "../Font/ForgeFont_MSDF.h"
#include <string_view>

namespace forge {

struct ForgeContextConfig {
    size_t initialElements = FORGE_DEFAULT_INITIAL_ELEMENTS;
    uint32_t initialVertices = 1024;
    uint32_t initialIndices = 1536;
    uint32_t initialCommands = 32;
    size_t frameArenaBytes = 32 * 1024;
    size_t persistentArenaBytes = 16 * 1024;
};

class ForgeContext {
public:
    ForgeContext() noexcept;
    explicit ForgeContext(const ForgeContextConfig& config) noexcept;
    ~ForgeContext() noexcept = default;

    ForgeContext(const ForgeContext&) = delete;
    ForgeContext& operator=(const ForgeContext&) = delete;

    ForgeContext(ForgeContext&&) noexcept = default;
    ForgeContext& operator=(ForgeContext&&) noexcept = default;

    void BeginFrame() noexcept;
    void EndFrame() noexcept;

    void SetRootDimensions(float width, float height) noexcept {
        if (m_rootWidth != width || m_rootHeight != height) {
            m_rootWidth = width;
            m_rootHeight = height;
            m_dirtyVisual = true;
        }
    }

    void ComputeLayout(float rootWidth, float rootHeight) noexcept;

    uint32_t Begin(std::string_view name, const ForgeElementConfig& config = {}) noexcept;
    uint32_t Begin(ForgeID id, const ForgeElementConfig& config = {}) noexcept;
    void End() noexcept;

    uint32_t Element(std::string_view name, const ForgeElementConfig& config = {}) noexcept;
    uint32_t Element(ForgeID id, const ForgeElementConfig& config = {}) noexcept;

    void PushID(std::string_view str) noexcept { m_idStack.Push(str); }
    void PushID(int32_t index) noexcept { m_idStack.Push(index); }
    void PushID(ForgeID id) noexcept { m_idStack.Push(id); }
    void PopID() noexcept { m_idStack.Pop(); }

    ForgeID GetID(std::string_view str) const noexcept { return m_idStack.GetID(str); }
    ForgeID GetID(int32_t index) const noexcept { return m_idStack.GetID(index); }

    ForgeStorage& GetStorage() noexcept { return m_storage; }
    const ForgeStorage& GetStorage() const noexcept { return m_storage; }

    ForgeArena& GetArena() noexcept { return m_frameArena; }
    const ForgeArena& GetArena() const noexcept { return m_frameArena; }

    ForgeArena& GetPersistentArena() noexcept { return m_persistentArena; }
    const ForgeArena& GetPersistentArena() const noexcept { return m_persistentArena; }

    ForgeIDStack& GetIDStack() noexcept { return m_idStack; }
    const ForgeIDStack& GetIDStack() const noexcept { return m_idStack; }

    ForgeInputState& GetInput() noexcept { return m_input; }
    const ForgeInputState& GetInput() const noexcept { return m_input; }

    ForgeDrawList& GetDrawList() noexcept { return m_overlayRedirectDepth > 0 ? m_overlayDrawList : m_drawList; }
    const ForgeDrawList& GetDrawList() const noexcept { return m_overlayRedirectDepth > 0 ? m_overlayDrawList : m_drawList; }
    ForgeDrawList& GetOverlayDrawList() noexcept { return m_overlayDrawList; }
    const ForgeDrawList& GetOverlayDrawList() const noexcept { return m_overlayDrawList; }
    void SetAutoMergeOverlay(bool enable) noexcept { m_autoMergeOverlay = enable; }
    bool GetAutoMergeOverlay() const noexcept { return m_autoMergeOverlay; }
    void BeginOverlayDraw() noexcept { m_overlayRedirectDepth++; }
    void EndOverlayDraw() noexcept { if (m_overlayRedirectDepth > 0) m_overlayRedirectDepth--; }
    bool IsDrawingOverlay() const noexcept { return m_overlayRedirectDepth > 0; }

    ForgeSceneBuffer& GetSceneBuffer() noexcept { return m_sceneBuffer; }
    const ForgeSceneBuffer& GetSceneBuffer() const noexcept { return m_sceneBuffer; }

    ForgeAnimTable& GetAnimTable() noexcept { return m_animTable; }
    const ForgeAnimTable& GetAnimTable() const noexcept { return m_animTable; }

    ForgeNavSystem& GetNavSystem() noexcept { return m_nav; }
    const ForgeNavSystem& GetNavSystem() const noexcept { return m_nav; }

    ForgeDrawCache& GetDrawCache() noexcept { return m_drawCache; }
    const ForgeDrawCache& GetDrawCache() const noexcept { return m_drawCache; }

    ForgeSignalTable& GetSignals() noexcept { return m_signals; }
    const ForgeSignalTable& GetSignals() const noexcept { return m_signals; }

    ForgeGpuAnimTable& GetGpuAnimTable() noexcept { return m_gpuAnims; }
    const ForgeGpuAnimTable& GetGpuAnimTable() const noexcept { return m_gpuAnims; }

    ForgeSemantics& GetSemantics() noexcept { return m_semantics; }
    const ForgeSemantics& GetSemantics() const noexcept { return m_semantics; }
    void EnableSemantics(bool enable) noexcept { m_semantics.SetEnabled(enable); }
    bool IsSemanticsEnabled() const noexcept { return m_semantics.IsEnabled(); }

    void SetTime(double seconds) noexcept { m_timeSeconds = seconds; }
    double GetTime() const noexcept { return m_timeSeconds; }

    bool HasPendingFrameWork() const noexcept;
    void MarkFramePresented() noexcept;
    void RequestRedraw() noexcept { m_dirtyVisual = true; }

    ForgeTheme& GetTheme() noexcept { return m_theme; }
    const ForgeTheme& GetTheme() const noexcept { return m_theme; }
    void SetTheme(const ForgeTheme& theme) noexcept { m_theme = theme; ++m_themeVersion; m_dirtyVisual = true; }
    void PushTheme(const ForgeTheme& theme) noexcept {
        if (m_themeStackDepth < FORGE_MAX_THEME_STACK) {
            m_themeStack[m_themeStackDepth++] = m_theme;
        }
        m_theme = theme;
        ++m_themeVersion;
        m_dirtyVisual = true;
    }
    void PopTheme() noexcept {
        if (m_themeStackDepth > 0) {
            m_theme = m_themeStack[--m_themeStackDepth];
            ++m_themeVersion;
            m_dirtyVisual = true;
        }
    }
    uint64_t GetThemeVersion() const noexcept { return m_themeVersion; }

    void PushScale(float localScale) noexcept {
        const float cur = GetCurrentScale();
        const float safe = (localScale > 0.0f) ? localScale : 1.0f;
        float next = cur * safe;
        if (next < 0.25f) next = 0.25f;
        if (next > 4.0f) next = 4.0f;
        if (m_scaleStackDepth + 1 < FORGE_MAX_STACK_DEPTH) {
            m_scaleStack[++m_scaleStackDepth] = next;
        }
    }
    void PopScale() noexcept {
        if (m_scaleStackDepth > 0) {
            m_scaleStackDepth--;
        }
    }
    float GetCurrentScale() const noexcept {
        return m_scaleStack[m_scaleStackDepth];
    }

    void SetDeltaTime(float dt) noexcept { m_deltaTime = dt > 0.0f ? dt : 0.0f; }
    float GetDeltaTime() const noexcept { return m_deltaTime; }

    float AnimateFloat(ForgeID id, float target, float speed) noexcept {
        return m_animTable.AnimateFloat(id, target, speed, m_deltaTime);
    }
    float SpringFloat(ForgeID id, float target, float stiffness, float damping) noexcept {
        return m_animTable.SpringFloat(id, target, stiffness, damping, m_deltaTime);
    }
    ForgeVec4 AnimateVec4(ForgeID id, const ForgeVec4& target, float speed) noexcept {
        return m_animTable.AnimateVec4(id, target, speed, m_deltaTime);
    }
    ForgeColor AnimateColor(ForgeID id, const ForgeColor& target, float speed) noexcept {
        return m_animTable.AnimateColor(id, target, speed, m_deltaTime);
    }

    void SetFocusRingMode(ForgeFocusRingMode mode) noexcept { m_nav.SetFocusRingMode(mode); }
    ForgeFocusRingMode GetFocusRingMode() const noexcept { return m_nav.GetFocusRingMode(); }
    ForgeID GetFocusedID() const noexcept { return m_input.focusedId; }
    void SetFocusedID(ForgeID id) noexcept { m_input.focusedId = id; }
    bool IsNavActive() const noexcept { return m_input.navActive; }
    void RegisterFocusableItem(ForgeID id, const ForgeRect& bounds) noexcept;
    void MaybeDrawFocusRing(const ForgeRect& bounds, float cornerRadius, bool focused) noexcept;

    ForgeFont_MSDF& GetFont() noexcept { return m_font; }
    const ForgeFont_MSDF& GetFont() const noexcept { return m_font; }

    uint64_t FrameIndex() const noexcept { return m_frameIndex; }
    float RootWidth() const noexcept { return m_rootWidth; }
    float RootHeight() const noexcept { return m_rootHeight; }

    uint32_t GetFrameAllocCount() const noexcept { return m_frameAllocCount; }
    void ResetFrameAllocCount() noexcept { m_frameAllocCount = 0; }

    void BeginDisabled(bool disabled = true) noexcept;
    void EndDisabled() noexcept;
    bool IsDisabled() const noexcept;

    void PushFont(ForgeFontHandle font) noexcept;
    void PopFont() noexcept;
    ForgeFontHandle GetCurrentFont() const noexcept;
    ForgeFontHandle RegisterFont(ForgeFont_MSDF* font) noexcept;
    ForgeFont_MSDF* GetFontByHandle(ForgeFontHandle handle) noexcept;
    ForgeFont_MSDF& GetActiveFont() noexcept;
    const ForgeFont_MSDF& GetActiveFont() const noexcept;

    struct ForgeDebugRect {
        ForgeID id = FORGE_INVALID_ID;
        ForgeRect bounds{};
    };
    static constexpr size_t FORGE_MAX_DEBUG_RECTS = 256;

    void RecordDebugRect(ForgeID id, const ForgeRect& bounds) noexcept {
        if (bounds.w > 0.0f && bounds.h > 0.0f && m_debugRectCount < FORGE_MAX_DEBUG_RECTS) {
            m_debugRects[m_debugRectCount++] = {id, bounds};
        }
    }
    const ForgeDebugRect* GetDebugRects() const noexcept { return m_debugRects; }
    size_t GetDebugRectCount() const noexcept { return m_debugRectCount; }

    void SetMouseCursor(ForgeMouseCursor cursor) noexcept { m_mouseCursor = cursor; }
    ForgeMouseCursor GetMouseCursor() const noexcept { return m_mouseCursor; }

    void SetActiveDockSpaceId(uint32_t id) noexcept { m_activeDockSpaceId = id; }
    uint32_t GetActiveDockSpaceId() const noexcept { return m_activeDockSpaceId; }

    // Per-context top-most window hit-test gate (latched each frame in BeginFrame).
    void SubmitHoveredWindow(ForgeID id, const ForgeRect& bounds) noexcept {
        if (id != FORGE_INVALID_ID && bounds.Contains(m_input.mousePos)) {
            m_hoveredWindowId = id;
        }
    }
    void BeginInputWindow(ForgeID id, bool allowBypass = false) noexcept {
        if (m_inputWindowDepth < FORGE_MAX_STACK_DEPTH) {
            m_inputWindowStack[m_inputWindowDepth++] = {id, allowBypass};
        }
    }
    void EndInputWindow() noexcept {
        if (m_inputWindowDepth > 0) {
            m_inputWindowDepth--;
        }
    }
    ForgeID GetHoveredWindowID() const noexcept { return m_prevHoveredWindowId; }
    bool IsInputAllowedForWindow(ForgeID id, bool allowBypass = false) const noexcept {
        if (allowBypass || m_prevHoveredWindowId == FORGE_INVALID_ID) return true;
        return m_prevHoveredWindowId == id;
    }
    bool IsInputAllowedForCurrentWindow() const noexcept {
        if (m_prevHoveredWindowId == FORGE_INVALID_ID) return true;
        if (m_inputWindowDepth == 0) return false;
        const InputWindowEntry& top = m_inputWindowStack[m_inputWindowDepth - 1];
        return top.allowBypass || (top.id == m_prevHoveredWindowId);
    }

    void RecordLastItem(ForgeID id, const ForgeRect& bounds, bool hovered, bool active, bool focused,
                        bool deactivatedAfterEdit = false, bool clickedL = false,
                        bool clickedR = false, bool clickedM = false,
                        bool focusable = false) noexcept;
    const ForgeLastItemState& GetLastItem() const noexcept { return m_lastItem; }

    void SetKeyboardFocusHere(int32_t offset = 0) noexcept { m_focusNextOffset = offset; }
    bool ConsumeKeyboardFocusRequest(ForgeID id) noexcept;

    bool* GetBoolState(ForgeID id, bool defaultValue = false) noexcept;
    int32_t* GetIntState(ForgeID id, int32_t defaultValue = 0) noexcept;

    size_t GetAllocatedMemoryBytes() const noexcept {
        return m_storage.AllocatedBytes() +
               m_frameArena.Capacity() +
               m_persistentArena.Capacity() +
               m_drawList.GetAllocatedBytes() +
               m_overlayDrawList.GetAllocatedBytes() +
               m_sceneBuffer.AllocatedBytes();
    }

private:
    static void OnGrowthCallback(void* userData) noexcept;

    struct StateEntry {
        ForgeID id = FORGE_INVALID_ID;
        int32_t intValue = 0;
        bool boolValue = false;
        bool isBool = false;
    };

    static constexpr size_t FORGE_STATE_TABLE_SIZE = 512;
    static constexpr size_t FORGE_MAX_REGISTERED_FONTS = 16;

    StateEntry* FindOrCreateStateEntry(ForgeID id, int32_t defaultValue, bool isBool) noexcept;

    ForgeStorage m_storage;
    ForgeArena m_frameArena;
    ForgeArena m_persistentArena;
    ForgeIDStack m_idStack;
    ForgeInputState m_input;
    ForgeAnimTable m_animTable;
    ForgeNavSystem m_nav;
    ForgeDrawCache m_drawCache;
    ForgeSignalTable m_signals;
    ForgeGpuAnimTable m_gpuAnims;
    ForgeSemantics m_semantics;
    static constexpr size_t FORGE_MAX_THEME_STACK = 16;
    ForgeTheme m_theme;
    ForgeTheme m_themeStack[FORGE_MAX_THEME_STACK]{};
    size_t m_themeStackDepth = 0;
    uint64_t m_themeVersion = 0;
    ForgeDrawList m_drawList;
    ForgeDrawList m_overlayDrawList;
    uint32_t m_overlayRedirectDepth = 0;
    bool m_autoMergeOverlay = true;
    ForgeSceneBuffer m_sceneBuffer;
    float m_deltaTime = 1.0f / 60.0f;
    double m_timeSeconds = 0.0;
    bool m_dirtyVisual = true;
    ForgeFont_MSDF m_font;
    ForgeFont_MSDF* m_registeredFonts[FORGE_MAX_REGISTERED_FONTS] = {nullptr};
    size_t m_registeredFontCount = 1; // slot 0 is always m_font

    bool m_disabledStack[FORGE_MAX_STACK_DEPTH] = {false};
    size_t m_disabledDepth = 0;

    ForgeFontHandle m_fontStack[FORGE_MAX_STACK_DEPTH] = {FORGE_DEFAULT_FONT};
    size_t m_fontDepth = 0;

    float m_scaleStack[FORGE_MAX_STACK_DEPTH] = {1.0f};
    size_t m_scaleStackDepth = 0;

    ForgeMouseCursor m_mouseCursor = ForgeMouseCursor::Arrow;
    uint32_t m_activeDockSpaceId = 0;
    struct InputWindowEntry {
        ForgeID id = FORGE_INVALID_ID;
        bool allowBypass = false;
    };
    InputWindowEntry m_inputWindowStack[FORGE_MAX_STACK_DEPTH]{};
    size_t m_inputWindowDepth = 0;
    ForgeID m_prevHoveredWindowId = FORGE_INVALID_ID;
    ForgeID m_hoveredWindowId = FORGE_INVALID_ID;
    ForgeLastItemState m_lastItem{};
    ForgeDebugRect m_debugRects[FORGE_MAX_DEBUG_RECTS]{};
    size_t m_debugRectCount = 0;
    int32_t m_focusNextOffset = -1;

    StateEntry m_stateTable[FORGE_STATE_TABLE_SIZE]{};

    uint64_t m_frameIndex = 0;
    float m_rootWidth = 0.0f;
    float m_rootHeight = 0.0f;
    uint32_t m_frameAllocCount = 0;
};

ForgeContext* CreateContext() noexcept;
void DestroyContext(ForgeContext* ctx) noexcept;
void SetCurrentContext(ForgeContext* ctx) noexcept;
ForgeContext* GetCurrentContext() noexcept;

class ForgeScope {
public:
    explicit ForgeScope(std::string_view name, const ForgeElementConfig& config = {}, ForgeContext* ctx = nullptr) noexcept
        : m_ctx(ctx ? ctx : GetCurrentContext()) {
        if (m_ctx) {
            m_ctx->Begin(name, config);
        }
    }

    explicit ForgeScope(ForgeID id, const ForgeElementConfig& config = {}, ForgeContext* ctx = nullptr) noexcept
        : m_ctx(ctx ? ctx : GetCurrentContext()) {
        if (m_ctx) {
            m_ctx->Begin(id, config);
        }
    }

    ~ForgeScope() noexcept {
        if (m_ctx) {
            m_ctx->End();
        }
    }

    ForgeScope(const ForgeScope&) = delete;
    ForgeScope& operator=(const ForgeScope&) = delete;

private:
    ForgeContext* m_ctx = nullptr;
};

}

#define FORGE_CONCAT_INNER(a, b) a##b
#define FORGE_CONCAT(a, b) FORGE_CONCAT_INNER(a, b)
#define FORGE_SCOPE(name, ...) ::forge::ForgeScope FORGE_CONCAT(_forge_scope_, __LINE__)(name, ##__VA_ARGS__)
