#pragma once

#include "ForgeTypes.h"
#include <cstdint>
#include <cstddef>

namespace forge {

inline constexpr size_t FORGE_DEFAULT_INITIAL_ELEMENTS = 4096;

struct ForgeLayoutArray {
    float* computedWidth = nullptr;
    float* computedHeight = nullptr;
    float* computedX = nullptr;
    float* computedY = nullptr;

    uint32_t* subtreeSize = nullptr;
    uint32_t* childCount = nullptr;
    uint32_t* parentIndex = nullptr;

    ForgeCullFlags* cullFlags = nullptr;
    ForgeDirtyFlags* dirtyFlags = nullptr;
    ForgeID* ids = nullptr;
    ForgeRect* clipRects = nullptr;
    ForgeLayoutConfig* layouts = nullptr;
    ForgeStyleConfig* styles = nullptr;
};

class ForgeStorage {
public:
    explicit ForgeStorage(size_t initialCapacity = FORGE_DEFAULT_INITIAL_ELEMENTS) noexcept;
    ~ForgeStorage() noexcept;

    ForgeStorage(const ForgeStorage&) = delete;
    ForgeStorage& operator=(const ForgeStorage&) = delete;

    ForgeStorage(ForgeStorage&& other) noexcept;
    ForgeStorage& operator=(ForgeStorage&& other) noexcept;

    void Reset() noexcept;
    bool Reserve(size_t newCapacity) noexcept;

    uint32_t BeginElement(ForgeID id, const ForgeElementConfig& config) noexcept;
    uint32_t BeginElementLayout(ForgeID id, const ForgeLayoutConfig& layout) noexcept;
    void EndElement() noexcept;

    size_t Count() const noexcept { return m_count; }
    size_t Capacity() const noexcept { return m_capacity; }
    size_t AllocatedBytes() const noexcept { return m_bufferSize; }

    uint32_t NextSiblingIndex(uint32_t index) const noexcept {
        if (index >= m_count) return static_cast<uint32_t>(m_count);
        return index + m_layout.subtreeSize[index];
    }

    ForgeLayoutArray& Layout() noexcept { return m_layout; }
    const ForgeLayoutArray& Layout() const noexcept { return m_layout; }

    float GetWidth(uint32_t i) const noexcept { return m_layout.computedWidth ? m_layout.computedWidth[i] : 0.0f; }
    float GetHeight(uint32_t i) const noexcept { return m_layout.computedHeight ? m_layout.computedHeight[i] : 0.0f; }
    float GetX(uint32_t i) const noexcept { return m_layout.computedX ? m_layout.computedX[i] : 0.0f; }
    float GetY(uint32_t i) const noexcept { return m_layout.computedY ? m_layout.computedY[i] : 0.0f; }
    uint32_t GetSubtreeSize(uint32_t i) const noexcept { return m_layout.subtreeSize ? m_layout.subtreeSize[i] : 0; }
    uint32_t GetChildCount(uint32_t i) const noexcept { return m_layout.childCount ? m_layout.childCount[i] : 0; }
    uint32_t GetParentIndex(uint32_t i) const noexcept { return m_layout.parentIndex ? m_layout.parentIndex[i] : 0; }
    ForgeID GetID(uint32_t i) const noexcept { return m_layout.ids ? m_layout.ids[i] : FORGE_INVALID_ID; }
    ForgeCullFlags GetCullFlags(uint32_t i) const noexcept { return m_layout.cullFlags ? m_layout.cullFlags[i] : ForgeCullFlags::None; }
    ForgeDirtyFlags GetDirtyFlags(uint32_t i) const noexcept { return m_layout.dirtyFlags ? m_layout.dirtyFlags[i] : ForgeDirtyFlags::Clean; }

    const ForgeRect& GetClipRect(uint32_t i) const noexcept {
        static const ForgeRect defaultRect{0.0f, 0.0f, 0.0f, 0.0f};
        return m_layout.clipRects ? m_layout.clipRects[i] : defaultRect;
    }

    const ForgeLayoutConfig& GetLayoutConfig(uint32_t i) const noexcept {
        static const ForgeLayoutConfig defaultLayout{};
        return m_layout.layouts ? m_layout.layouts[i] : defaultLayout;
    }

    const ForgeStyleConfig& GetStyleConfig(uint32_t i) const noexcept {
        static const ForgeStyleConfig defaultStyle{};
        return m_layout.styles ? m_layout.styles[i] : defaultStyle;
    }

    ForgeElementConfig GetConfig(uint32_t i) const noexcept {
        return ForgeElementConfig{GetLayoutConfig(i), GetStyleConfig(i)};
    }

    void SetWidth(uint32_t i, float v) noexcept { if (m_layout.computedWidth) m_layout.computedWidth[i] = v; }
    void SetHeight(uint32_t i, float v) noexcept { if (m_layout.computedHeight) m_layout.computedHeight[i] = v; }
    void SetX(uint32_t i, float v) noexcept { if (m_layout.computedX) m_layout.computedX[i] = v; }
    void SetY(uint32_t i, float v) noexcept { if (m_layout.computedY) m_layout.computedY[i] = v; }
    void SetCullFlags(uint32_t i, ForgeCullFlags flags) noexcept { if (m_layout.cullFlags) m_layout.cullFlags[i] = flags; }
    void SetDirtyFlags(uint32_t i, ForgeDirtyFlags flags) noexcept { if (m_layout.dirtyFlags) m_layout.dirtyFlags[i] = flags; }
    void SetClipRect(uint32_t i, const ForgeRect& rect) noexcept { if (m_layout.clipRects) m_layout.clipRects[i] = rect; }

    void SetGrowthCallback(void (*cb)(void*), void* userData) noexcept {
        m_growthCb = cb;
        m_growthUser = userData;
    }

private:
    bool EnsureCapacity(size_t needed) noexcept;
    void FreeBuffer() noexcept;

    uint8_t* m_buffer = nullptr;
    size_t m_bufferSize = 0;
    size_t m_capacity = 0;
    ForgeLayoutArray m_layout{};
    size_t m_count = 0;
    uint32_t m_parentStack[FORGE_MAX_STACK_DEPTH]{};
    size_t m_stackDepth = 0;
    void (*m_growthCb)(void*) = nullptr;
    void* m_growthUser = nullptr;
};

}
