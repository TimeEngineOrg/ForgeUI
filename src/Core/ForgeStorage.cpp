#include "ForgeUI/Core/ForgeStorage.h"
#include <cstdlib>
#include <cstring>
#include <algorithm>
#if defined(_WIN32) || defined(_MSC_VER)
#include <malloc.h>
#endif

namespace forge {

static inline size_t AlignUp(size_t value, size_t alignment) noexcept {
    return (value + (alignment - 1)) & ~(alignment - 1);
}

static inline void* AlignedAllocBytes(size_t size, size_t alignment) noexcept {
    if (size == 0) return nullptr;
#if defined(_WIN32) || defined(_MSC_VER)
    return _aligned_malloc(size, alignment);
#else
    void* ptr = nullptr;
    if (posix_memalign(&ptr, alignment, size) == 0) {
        return ptr;
    }
    return nullptr;
#endif
}

static inline void AlignedFreeBytes(void* ptr) noexcept {
    if (!ptr) return;
#if defined(_WIN32) || defined(_MSC_VER)
    _aligned_free(ptr);
#else
    free(ptr);
#endif
}

struct StorageOffsets {
    size_t computedWidth;
    size_t computedHeight;
    size_t computedX;
    size_t computedY;
    size_t subtreeSize;
    size_t childCount;
    size_t parentIndex;
    size_t cullFlags;
    size_t dirtyFlags;
    size_t ids;
    size_t clipRects;
    size_t layouts;
    size_t styles;
    size_t totalBytes;
};

static StorageOffsets ComputeStorageOffsets(size_t cap) noexcept {
    StorageOffsets o{};
    size_t off = 0;
    auto push = [&](size_t bytes) -> size_t {
        size_t res = off;
        off += AlignUp(bytes, FORGE_CACHE_LINE);
        return res;
    };
    o.computedWidth  = push(cap * sizeof(float));
    o.computedHeight = push(cap * sizeof(float));
    o.computedX      = push(cap * sizeof(float));
    o.computedY      = push(cap * sizeof(float));
    o.subtreeSize    = push(cap * sizeof(uint32_t));
    o.childCount     = push(cap * sizeof(uint32_t));
    o.parentIndex    = push(cap * sizeof(uint32_t));
    o.cullFlags      = push(cap * sizeof(ForgeCullFlags));
    o.dirtyFlags     = push(cap * sizeof(ForgeDirtyFlags));
    o.ids            = push(cap * sizeof(ForgeID));
    o.clipRects      = push(cap * sizeof(ForgeRect));
    o.layouts        = push(cap * sizeof(ForgeLayoutConfig));
    o.styles         = push(cap * sizeof(ForgeStyleConfig));
    o.totalBytes     = off;
    return o;
}

static ForgeLayoutArray BindLayoutPointers(uint8_t* base, const StorageOffsets& o) noexcept {
    ForgeLayoutArray arr{};
    arr.computedWidth  = reinterpret_cast<float*>(base + o.computedWidth);
    arr.computedHeight = reinterpret_cast<float*>(base + o.computedHeight);
    arr.computedX      = reinterpret_cast<float*>(base + o.computedX);
    arr.computedY      = reinterpret_cast<float*>(base + o.computedY);
    arr.subtreeSize    = reinterpret_cast<uint32_t*>(base + o.subtreeSize);
    arr.childCount     = reinterpret_cast<uint32_t*>(base + o.childCount);
    arr.parentIndex    = reinterpret_cast<uint32_t*>(base + o.parentIndex);
    arr.cullFlags      = reinterpret_cast<ForgeCullFlags*>(base + o.cullFlags);
    arr.dirtyFlags     = reinterpret_cast<ForgeDirtyFlags*>(base + o.dirtyFlags);
    arr.ids            = reinterpret_cast<ForgeID*>(base + o.ids);
    arr.clipRects      = reinterpret_cast<ForgeRect*>(base + o.clipRects);
    arr.layouts        = reinterpret_cast<ForgeLayoutConfig*>(base + o.layouts);
    arr.styles         = reinterpret_cast<ForgeStyleConfig*>(base + o.styles);
    return arr;
}

ForgeStorage::ForgeStorage(size_t initialCapacity) noexcept {
    if (initialCapacity > 0) {
        Reserve(initialCapacity);
    }
    Reset();
}

ForgeStorage::~ForgeStorage() noexcept {
    FreeBuffer();
}

void ForgeStorage::FreeBuffer() noexcept {
    if (m_buffer) {
        AlignedFreeBytes(m_buffer);
        m_buffer = nullptr;
    }
    m_bufferSize = 0;
    m_capacity = 0;
    m_layout = {};
}

ForgeStorage::ForgeStorage(ForgeStorage&& other) noexcept
    : m_buffer(other.m_buffer)
    , m_bufferSize(other.m_bufferSize)
    , m_capacity(other.m_capacity)
    , m_layout(other.m_layout)
    , m_count(other.m_count)
    , m_stackDepth(other.m_stackDepth)
    , m_growthCb(other.m_growthCb)
    , m_growthUser(other.m_growthUser) {
    std::memcpy(m_parentStack, other.m_parentStack, sizeof(m_parentStack));
    other.m_buffer = nullptr;
    other.m_bufferSize = 0;
    other.m_capacity = 0;
    other.m_layout = {};
    other.m_count = 0;
    other.m_stackDepth = 0;
}

ForgeStorage& ForgeStorage::operator=(ForgeStorage&& other) noexcept {
    if (this != &other) {
        FreeBuffer();
        m_buffer = other.m_buffer;
        m_bufferSize = other.m_bufferSize;
        m_capacity = other.m_capacity;
        m_layout = other.m_layout;
        m_count = other.m_count;
        m_stackDepth = other.m_stackDepth;
        m_growthCb = other.m_growthCb;
        m_growthUser = other.m_growthUser;
        std::memcpy(m_parentStack, other.m_parentStack, sizeof(m_parentStack));

        other.m_buffer = nullptr;
        other.m_bufferSize = 0;
        other.m_capacity = 0;
        other.m_layout = {};
        other.m_count = 0;
        other.m_stackDepth = 0;
    }
    return *this;
}

void ForgeStorage::Reset() noexcept {
    m_count = 0;
    m_stackDepth = 0;
}

bool ForgeStorage::Reserve(size_t newCapacity) noexcept {
    if (newCapacity <= m_capacity) return true;

    StorageOffsets newOff = ComputeStorageOffsets(newCapacity);
    uint8_t* newBuf = static_cast<uint8_t*>(AlignedAllocBytes(newOff.totalBytes, FORGE_CACHE_LINE));
    if (!newBuf) return false;

    ForgeLayoutArray newLayout = BindLayoutPointers(newBuf, newOff);
    if (m_count > 0 && m_buffer) {
        std::memcpy(newLayout.computedWidth,  m_layout.computedWidth,  m_count * sizeof(float));
        std::memcpy(newLayout.computedHeight, m_layout.computedHeight, m_count * sizeof(float));
        std::memcpy(newLayout.computedX,      m_layout.computedX,      m_count * sizeof(float));
        std::memcpy(newLayout.computedY,      m_layout.computedY,      m_count * sizeof(float));
        std::memcpy(newLayout.subtreeSize,    m_layout.subtreeSize,    m_count * sizeof(uint32_t));
        std::memcpy(newLayout.childCount,     m_layout.childCount,     m_count * sizeof(uint32_t));
        std::memcpy(newLayout.parentIndex,    m_layout.parentIndex,    m_count * sizeof(uint32_t));
        std::memcpy(newLayout.cullFlags,      m_layout.cullFlags,      m_count * sizeof(ForgeCullFlags));
        std::memcpy(newLayout.dirtyFlags,     m_layout.dirtyFlags,     m_count * sizeof(ForgeDirtyFlags));
        std::memcpy(newLayout.ids,            m_layout.ids,            m_count * sizeof(ForgeID));
        std::memcpy(newLayout.clipRects,      m_layout.clipRects,      m_count * sizeof(ForgeRect));
        std::memcpy(newLayout.layouts,        m_layout.layouts,        m_count * sizeof(ForgeLayoutConfig));
        std::memcpy(newLayout.styles,         m_layout.styles,         m_count * sizeof(ForgeStyleConfig));
    }

    AlignedFreeBytes(m_buffer);
    m_buffer = newBuf;
    m_bufferSize = newOff.totalBytes;
    m_capacity = newCapacity;
    m_layout = newLayout;
    if (m_growthCb) m_growthCb(m_growthUser);
    return true;
}

bool ForgeStorage::EnsureCapacity(size_t needed) noexcept {
    if (needed <= m_capacity) return true;
    size_t next = (m_capacity == 0) ? FORGE_DEFAULT_INITIAL_ELEMENTS : m_capacity;
    while (next < needed) {
        next *= 2;
    }
    return Reserve(next);
}

uint32_t ForgeStorage::BeginElement(ForgeID id, const ForgeElementConfig& config) noexcept {
    if (!EnsureCapacity(m_count + 1)) {
        return (m_count > 0) ? static_cast<uint32_t>(m_count - 1) : 0;
    }

    uint32_t index = static_cast<uint32_t>(m_count++);
    m_layout.ids[index] = id;
    m_layout.layouts[index] = config.layout;
    m_layout.styles[index] = config.style;
    m_layout.computedWidth[index] = 0.0f;
    m_layout.computedHeight[index] = 0.0f;
    m_layout.computedX[index] = 0.0f;
    m_layout.computedY[index] = 0.0f;
    m_layout.subtreeSize[index] = 1;
    m_layout.childCount[index] = 0;
    m_layout.cullFlags[index] = ForgeCullFlags::None;
    m_layout.dirtyFlags[index] = ForgeDirtyFlags::SizeDirty | ForgeDirtyFlags::OffsetDirty;
    m_layout.clipRects[index] = ForgeRect{0.0f, 0.0f, 0.0f, 0.0f};

    if (m_stackDepth > 0) {
        uint32_t parent = m_parentStack[m_stackDepth - 1];
        m_layout.parentIndex[index] = parent;
        m_layout.childCount[parent] += 1;
    } else {
        m_layout.parentIndex[index] = index;
    }

    if (m_stackDepth < FORGE_MAX_STACK_DEPTH) {
        m_parentStack[m_stackDepth++] = index;
    }

    return index;
}

uint32_t ForgeStorage::BeginElementLayout(ForgeID id, const ForgeLayoutConfig& layout) noexcept {
    if (!EnsureCapacity(m_count + 1)) {
        return (m_count > 0) ? static_cast<uint32_t>(m_count - 1) : 0;
    }

    uint32_t index = static_cast<uint32_t>(m_count++);
    m_layout.ids[index] = id;
    m_layout.layouts[index] = layout;
    m_layout.styles[index] = ForgeStyleConfig{};
    m_layout.computedWidth[index] = 0.0f;
    m_layout.computedHeight[index] = 0.0f;
    m_layout.computedX[index] = 0.0f;
    m_layout.computedY[index] = 0.0f;
    m_layout.subtreeSize[index] = 1;
    m_layout.childCount[index] = 0;
    m_layout.cullFlags[index] = ForgeCullFlags::None;
    m_layout.dirtyFlags[index] = ForgeDirtyFlags::SizeDirty | ForgeDirtyFlags::OffsetDirty;
    m_layout.clipRects[index] = ForgeRect{0.0f, 0.0f, 0.0f, 0.0f};

    if (m_stackDepth > 0) {
        uint32_t parent = m_parentStack[m_stackDepth - 1];
        m_layout.parentIndex[index] = parent;
        m_layout.childCount[parent] += 1;
    } else {
        m_layout.parentIndex[index] = index;
    }

    if (m_stackDepth < FORGE_MAX_STACK_DEPTH) {
        m_parentStack[m_stackDepth++] = index;
    }

    return index;
}

void ForgeStorage::EndElement() noexcept {
    if (m_stackDepth == 0 || !m_layout.subtreeSize) return;

    uint32_t index = m_parentStack[--m_stackDepth];
    m_layout.subtreeSize[index] = static_cast<uint32_t>(m_count - index);
}

}
