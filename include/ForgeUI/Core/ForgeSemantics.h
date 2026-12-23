#pragma once

#include "ForgeTypes.h"
#include <cstdint>
#include <cstddef>
#include <string_view>

namespace forge {

enum class ForgeSemanticRole : uint8_t {
    Unknown = 0,
    Window,
    Panel,
    Button,
    Label,
    TextInput,
    Checkbox,
    RadioButton,
    Slider,
    Tab,
    TreeItem,
    MenuItem,
    Tooltip
};

enum class ForgeSemanticState : uint8_t {
    None     = 0,
    Focused  = 1 << 0,
    Disabled = 1 << 1,
    Checked  = 1 << 2,
    Expanded = 1 << 3,
    Hovered  = 1 << 4
};

inline constexpr ForgeSemanticState operator|(ForgeSemanticState a, ForgeSemanticState b) noexcept {
    return static_cast<ForgeSemanticState>(static_cast<uint8_t>(a) | static_cast<uint8_t>(b));
}

inline constexpr ForgeSemanticState operator&(ForgeSemanticState a, ForgeSemanticState b) noexcept {
    return static_cast<ForgeSemanticState>(static_cast<uint8_t>(a) & static_cast<uint8_t>(b));
}

struct ForgeSemanticNode {
    ForgeID id = FORGE_INVALID_ID;
    ForgeID parentId = FORGE_INVALID_ID;
    ForgeRect bounds{};
    ForgeSemanticRole role = ForgeSemanticRole::Unknown;
    uint8_t stateFlags = 0;
    uint16_t labelLength = 0;
    uint32_t labelOffset = 0;
};

// Opt-in AccessKit-style flat semantics sidecar for OS screen readers (UIA / AT-SPI / NSAccessibility)
// and IME hosts. Disabled by default: 0 bytes allocated and 0 writes in game builds.
class ForgeSemantics {
public:
    static constexpr uint32_t DEFAULT_NODE_CAPACITY = 1024;
    static constexpr uint32_t DEFAULT_LABEL_BYTES = 16384;

    ForgeSemantics() noexcept = default;
    ~ForgeSemantics() noexcept;

    ForgeSemantics(const ForgeSemantics&) = delete;
    ForgeSemantics& operator=(const ForgeSemantics&) = delete;
    ForgeSemantics(ForgeSemantics&& other) noexcept;
    ForgeSemantics& operator=(ForgeSemantics&& other) noexcept;

    void SetEnabled(bool enabled) noexcept;
    bool IsEnabled() const noexcept { return m_enabled; }

    void BeginFrame() noexcept;

    // No-op (1 predicted branch) when disabled.
    void EmitNode(ForgeID id, ForgeID parentId, ForgeSemanticRole role,
                  const ForgeRect& bounds, std::string_view label,
                  ForgeSemanticState state = ForgeSemanticState::None) noexcept;

    uint32_t NodeCount() const noexcept { return m_nodeCount; }
    const ForgeSemanticNode* Nodes() const noexcept { return m_nodes; }
    std::string_view GetNodeLabel(const ForgeSemanticNode& node) const noexcept;
    size_t AllocatedBytes() const noexcept { return m_allocatedBytes; }

private:
    void FreeBuffers() noexcept;

    bool m_enabled = false;
    ForgeSemanticNode* m_nodes = nullptr;
    char* m_labelBuffer = nullptr;
    uint32_t m_nodeCapacity = 0;
    uint32_t m_labelCapacity = 0;
    uint32_t m_nodeCount = 0;
    uint32_t m_labelUsed = 0;
    size_t m_allocatedBytes = 0;
};

} // namespace forge
