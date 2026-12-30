#include "ForgeUI/Core/ForgeContext.h"
#include "ForgeUI/Layout/ForgeLayoutEngine.h"

namespace forge {

static ForgeContext* g_CurrentContext = nullptr;

void ForgeContext::OnGrowthCallback(void* userData) noexcept {
    if (userData) {
        static_cast<ForgeContext*>(userData)->m_frameAllocCount++;
    }
}

ForgeContext::ForgeContext() noexcept
    : ForgeContext(ForgeContextConfig{}) {}

ForgeContext::ForgeContext(const ForgeContextConfig& config) noexcept
    : m_storage(config.initialElements)
    , m_frameArena(config.frameArenaBytes)
    , m_persistentArena(config.persistentArenaBytes)
    , m_idStack()
    , m_input()
    , m_drawList()
    , m_font()
    , m_frameIndex(0)
    , m_rootWidth(1920.0f)
    , m_rootHeight(1080.0f)
    , m_frameAllocCount(0) {
    m_drawList.InitializeOwned(config.initialVertices, config.initialIndices, config.initialCommands);
    m_overlayDrawList.InitializeOwned(256, 384, 8, 16);
    m_font.Initialize(&m_persistentArena);
    m_storage.SetGrowthCallback(&ForgeContext::OnGrowthCallback, this);
    m_drawList.SetGrowthCallback(&ForgeContext::OnGrowthCallback, this);
    m_overlayDrawList.SetGrowthCallback(&ForgeContext::OnGrowthCallback, this);
}

void ForgeContext::BeginFrame() noexcept {
    m_frameIndex++;
    m_frameAllocCount = 0;
    m_storage.Reset();
    m_frameArena.Reset();
    m_idStack.Reset();
    m_drawList.Reset();
    m_overlayDrawList.Reset();
    m_overlayRedirectDepth = 0;
    m_input.ResetFrameDeltas();
    m_animTable.BeginFrame(m_frameIndex);
    m_nav.BeginFrame();
    m_signals.BeginFrame(m_frameIndex);
    m_semantics.BeginFrame();
    m_disabledDepth = 0;
    m_disabledStack[0] = false;
    m_fontDepth = 0;
    m_fontStack[0] = FORGE_DEFAULT_FONT;
    m_scaleStackDepth = 0;
    m_scaleStack[0] = 1.0f;
    m_mouseCursor = ForgeMouseCursor::Arrow;
    m_prevHoveredWindowId = m_hoveredWindowId;
    m_hoveredWindowId = FORGE_INVALID_ID;
    m_inputWindowDepth = 0;
    m_lastItem = {};
    m_debugRectCount = 0;
    m_focusNextOffset = -1;
}

void ForgeContext::BeginDisabled(bool disabled) noexcept {
    const bool inherited = IsDisabled() || disabled;
    if (m_disabledDepth + 1 < FORGE_MAX_STACK_DEPTH) {
        m_disabledStack[++m_disabledDepth] = inherited;
    }
}

void ForgeContext::EndDisabled() noexcept {
    if (m_disabledDepth > 0) {
        m_disabledDepth--;
    }
}

bool ForgeContext::IsDisabled() const noexcept {
    return m_disabledStack[m_disabledDepth];
}

void ForgeContext::PushFont(ForgeFontHandle font) noexcept {
    if (m_fontDepth + 1 < FORGE_MAX_STACK_DEPTH) {
        m_fontStack[++m_fontDepth] = font;
    }
}

void ForgeContext::PopFont() noexcept {
    if (m_fontDepth > 0) {
        m_fontDepth--;
    }
}

ForgeFontHandle ForgeContext::GetCurrentFont() const noexcept {
    return m_fontStack[m_fontDepth];
}

ForgeFontHandle ForgeContext::RegisterFont(ForgeFont_MSDF* font) noexcept {
    if (!font || m_registeredFontCount >= FORGE_MAX_REGISTERED_FONTS) {
        return FORGE_DEFAULT_FONT;
    }
    ForgeFontHandle handle = static_cast<ForgeFontHandle>(m_registeredFontCount++);
    m_registeredFonts[handle] = font;
    return handle;
}

ForgeFont_MSDF* ForgeContext::GetFontByHandle(ForgeFontHandle handle) noexcept {
    if (handle == FORGE_DEFAULT_FONT || handle >= m_registeredFontCount || !m_registeredFonts[handle]) {
        return &m_font;
    }
    return m_registeredFonts[handle];
}

ForgeFont_MSDF& ForgeContext::GetActiveFont() noexcept {
    ForgeFontHandle handle = m_fontStack[m_fontDepth];
    if (handle != FORGE_DEFAULT_FONT && handle < m_registeredFontCount && m_registeredFonts[handle]) {
        return *m_registeredFonts[handle];
    }
    return m_font;
}

const ForgeFont_MSDF& ForgeContext::GetActiveFont() const noexcept {
    ForgeFontHandle handle = m_fontStack[m_fontDepth];
    if (handle != FORGE_DEFAULT_FONT && handle < m_registeredFontCount && m_registeredFonts[handle]) {
        return *m_registeredFonts[handle];
    }
    return m_font;
}

void ForgeContext::RegisterFocusableItem(ForgeID id, const ForgeRect& bounds) noexcept {
    if (!IsDisabled()) {
        m_nav.RegisterItem(id, bounds);
    }
}

void ForgeContext::MaybeDrawFocusRing(const ForgeRect& bounds, float cornerRadius, bool focused) noexcept {
    if (focused && m_input.navActive && m_nav.GetFocusRingMode() == ForgeFocusRingMode::Auto) {
        ForgeNavSystem::DrawFocusRing(m_drawList, bounds, cornerRadius, m_theme);
    }
}

void ForgeContext::RecordLastItem(ForgeID id, const ForgeRect& bounds, bool hovered, bool active, bool focused,
                                  bool deactivatedAfterEdit, bool clickedL, bool clickedR, bool clickedM,
                                  bool focusable) noexcept {
    m_lastItem.id = id;
    m_lastItem.bounds = bounds;
    m_lastItem.hovered = hovered;
    m_lastItem.active = active;
    m_lastItem.focused = focused;
    m_lastItem.deactivatedAfterEdit = deactivatedAfterEdit;
    m_lastItem.clicked[0] = clickedL;
    m_lastItem.clicked[1] = clickedR;
    m_lastItem.clicked[2] = clickedM;
    if (focusable && !IsDisabled()) {
        m_nav.RegisterItem(id, bounds);
    }
    RecordDebugRect(id, bounds);
}

bool ForgeContext::ConsumeKeyboardFocusRequest(ForgeID id) noexcept {
    if (m_focusNextOffset < 0) {
        return false;
    }
    if (m_focusNextOffset == 0) {
        m_focusNextOffset = -1;
        m_input.focusedId = id;
        return true;
    }
    m_focusNextOffset--;
    return false;
}

ForgeContext::StateEntry* ForgeContext::FindOrCreateStateEntry(ForgeID id, int32_t defaultValue, bool isBool) noexcept {
    if (id == FORGE_INVALID_ID) {
        return nullptr;
    }
    const size_t mask = FORGE_STATE_TABLE_SIZE - 1;
    size_t slot = static_cast<size_t>(id) & mask;
    for (size_t i = 0; i < FORGE_STATE_TABLE_SIZE; ++i) {
        StateEntry& entry = m_stateTable[(slot + i) & mask];
        if (entry.id == id) {
            return &entry;
        }
        if (entry.id == FORGE_INVALID_ID) {
            entry.id = id;
            entry.intValue = defaultValue;
            entry.boolValue = (defaultValue != 0);
            entry.isBool = isBool;
            return &entry;
        }
    }
    return nullptr;
}

bool* ForgeContext::GetBoolState(ForgeID id, bool defaultValue) noexcept {
    StateEntry* entry = FindOrCreateStateEntry(id, defaultValue ? 1 : 0, true);
    if (!entry) {
        return nullptr;
    }
    return &entry->boolValue;
}

int32_t* ForgeContext::GetIntState(ForgeID id, int32_t defaultValue) noexcept {
    StateEntry* entry = FindOrCreateStateEntry(id, defaultValue, false);
    if (!entry) {
        return nullptr;
    }
    return &entry->intValue;
}

void ForgeContext::EndFrame() noexcept {
    m_nav.ProcessInput(m_input);
    ComputeLayout(m_rootWidth, m_rootHeight);
    m_overlayDrawList.Finalize();
    if (m_autoMergeOverlay && m_overlayDrawList.GetVertexCount() > 0) {
        m_drawList.MergeFrom(m_overlayDrawList);
    }
    m_drawList.Finalize();
}

bool ForgeContext::HasPendingFrameWork() const noexcept {
    if (m_dirtyVisual) return true;
    if (m_signals.AnyDirtySinceLastPresent()) return true;
    if (m_input.HasFrameActivity()) return true;
    if (m_animTable.ActiveCount() > 0) return true;
    if (m_gpuAnims.HasActiveAnimations(static_cast<float>(m_timeSeconds))) return true;
    return false;
}

void ForgeContext::MarkFramePresented() noexcept {
    m_dirtyVisual = false;
    m_signals.MarkPresented();
}

void ForgeContext::ComputeLayout(float rootWidth, float rootHeight) noexcept {
    m_rootWidth = rootWidth;
    m_rootHeight = rootHeight;
    ForgeLayoutEngine::ComputeLayout(m_storage, rootWidth, rootHeight);
}

uint32_t ForgeContext::Begin(std::string_view name, const ForgeElementConfig& config) noexcept {
    ForgeID id = m_idStack.GetID(name);
    m_idStack.Push(name);
    return m_storage.BeginElement(id, config);
}

uint32_t ForgeContext::Begin(ForgeID id, const ForgeElementConfig& config) noexcept {
    m_idStack.Push(id);
    return m_storage.BeginElement(id, config);
}

void ForgeContext::End() noexcept {
    m_idStack.Pop();
    m_storage.EndElement();
}

uint32_t ForgeContext::Element(std::string_view name, const ForgeElementConfig& config) noexcept {
    ForgeID id = m_idStack.GetID(name);
    uint32_t idx = m_storage.BeginElement(id, config);
    m_storage.EndElement();
    return idx;
}

uint32_t ForgeContext::Element(ForgeID id, const ForgeElementConfig& config) noexcept {
    uint32_t idx = m_storage.BeginElement(id, config);
    m_storage.EndElement();
    return idx;
}

ForgeContext* CreateContext() noexcept {
    return new (std::nothrow) ForgeContext();
}

void DestroyContext(ForgeContext* ctx) noexcept {
    delete ctx;
}

void SetCurrentContext(ForgeContext* ctx) noexcept {
    g_CurrentContext = ctx;
}

ForgeContext* GetCurrentContext() noexcept {
    return g_CurrentContext;
}

}
