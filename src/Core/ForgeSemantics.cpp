#include "ForgeUI/Core/ForgeSemantics.h"
#include <cstdlib>
#include <cstring>

namespace forge {

ForgeSemantics::~ForgeSemantics() noexcept {
    FreeBuffers();
}

ForgeSemantics::ForgeSemantics(ForgeSemantics&& other) noexcept
    : m_enabled(other.m_enabled)
    , m_nodes(other.m_nodes)
    , m_labelBuffer(other.m_labelBuffer)
    , m_nodeCapacity(other.m_nodeCapacity)
    , m_labelCapacity(other.m_labelCapacity)
    , m_nodeCount(other.m_nodeCount)
    , m_labelUsed(other.m_labelUsed)
    , m_allocatedBytes(other.m_allocatedBytes) {
    other.m_enabled = false;
    other.m_nodes = nullptr;
    other.m_labelBuffer = nullptr;
    other.m_nodeCapacity = 0;
    other.m_labelCapacity = 0;
    other.m_nodeCount = 0;
    other.m_labelUsed = 0;
    other.m_allocatedBytes = 0;
}

ForgeSemantics& ForgeSemantics::operator=(ForgeSemantics&& other) noexcept {
    if (this != &other) {
        FreeBuffers();
        m_enabled = other.m_enabled;
        m_nodes = other.m_nodes;
        m_labelBuffer = other.m_labelBuffer;
        m_nodeCapacity = other.m_nodeCapacity;
        m_labelCapacity = other.m_labelCapacity;
        m_nodeCount = other.m_nodeCount;
        m_labelUsed = other.m_labelUsed;
        m_allocatedBytes = other.m_allocatedBytes;
        other.m_enabled = false;
        other.m_nodes = nullptr;
        other.m_labelBuffer = nullptr;
        other.m_nodeCapacity = 0;
        other.m_labelCapacity = 0;
        other.m_nodeCount = 0;
        other.m_labelUsed = 0;
        other.m_allocatedBytes = 0;
    }
    return *this;
}

void ForgeSemantics::FreeBuffers() noexcept {
    std::free(m_nodes);
    std::free(m_labelBuffer);
    m_nodes = nullptr;
    m_labelBuffer = nullptr;
    m_nodeCapacity = 0;
    m_labelCapacity = 0;
    m_nodeCount = 0;
    m_labelUsed = 0;
    m_allocatedBytes = 0;
}

void ForgeSemantics::SetEnabled(bool enabled) noexcept {
    if (m_enabled == enabled) return;
    m_enabled = enabled;
    if (!enabled) {
        FreeBuffers();
        return;
    }
    if (!m_nodes) {
        const size_t nodeBytes = static_cast<size_t>(DEFAULT_NODE_CAPACITY) * sizeof(ForgeSemanticNode);
        const size_t labelBytes = static_cast<size_t>(DEFAULT_LABEL_BYTES);
        m_nodes = static_cast<ForgeSemanticNode*>(std::malloc(nodeBytes));
        m_labelBuffer = static_cast<char*>(std::malloc(labelBytes));
        if (!m_nodes || !m_labelBuffer) {
            FreeBuffers();
            m_enabled = false;
            return;
        }
        m_nodeCapacity = DEFAULT_NODE_CAPACITY;
        m_labelCapacity = DEFAULT_LABEL_BYTES;
        m_allocatedBytes = nodeBytes + labelBytes;
    }
    m_nodeCount = 0;
    m_labelUsed = 0;
}

void ForgeSemantics::BeginFrame() noexcept {
    if (!m_enabled) return;
    m_nodeCount = 0;
    m_labelUsed = 0;
}

void ForgeSemantics::EmitNode(ForgeID id, ForgeID parentId, ForgeSemanticRole role,
                              const ForgeRect& bounds, std::string_view label,
                              ForgeSemanticState state) noexcept {
    if (!m_enabled || !m_nodes || m_nodeCount >= m_nodeCapacity) return;

    ForgeSemanticNode& node = m_nodes[m_nodeCount++];
    node.id = id;
    node.parentId = parentId;
    node.bounds = bounds;
    node.role = role;
    node.stateFlags = static_cast<uint8_t>(state);
    node.labelOffset = m_labelUsed;
    node.labelLength = 0;

    if (!label.empty() && m_labelBuffer && m_labelUsed < m_labelCapacity) {
        uint32_t avail = m_labelCapacity - m_labelUsed;
        uint32_t copyLen = static_cast<uint32_t>(label.size());
        if (copyLen > avail) copyLen = avail;
        if (copyLen > 0xFFFFu) copyLen = 0xFFFFu;
        if (copyLen > 0) {
            std::memcpy(m_labelBuffer + m_labelUsed, label.data(), copyLen);
            m_labelUsed += copyLen;
            node.labelLength = static_cast<uint16_t>(copyLen);
        }
    }
}

std::string_view ForgeSemantics::GetNodeLabel(const ForgeSemanticNode& node) const noexcept {
    if (!m_labelBuffer || node.labelLength == 0 || node.labelOffset + node.labelLength > m_labelUsed) {
        return {};
    }
    return std::string_view(m_labelBuffer + node.labelOffset, node.labelLength);
}

} // namespace forge
