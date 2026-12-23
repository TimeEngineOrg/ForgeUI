#include "ForgeUI/Render/ForgeSceneBuffer.h"
#include <cstdlib>
#include <cstring>
#include <algorithm>
#if defined(_WIN32) || defined(_MSC_VER)
#include <malloc.h>
#endif

namespace forge {

namespace {

static inline void* SceneAlignedAlloc(size_t bytes) noexcept {
    if (bytes == 0) return nullptr;
#if defined(_WIN32) || defined(_MSC_VER)
    return _aligned_malloc(bytes, FORGE_CACHE_LINE);
#else
    void* ptr = nullptr;
    if (posix_memalign(&ptr, FORGE_CACHE_LINE, bytes) == 0) return ptr;
    return nullptr;
#endif
}

static inline void SceneAlignedFree(void* ptr) noexcept {
    if (!ptr) return;
#if defined(_WIN32) || defined(_MSC_VER)
    _aligned_free(ptr);
#else
    free(ptr);
#endif
}

} // namespace

ForgeSceneBuffer::ForgeSceneBuffer(uint32_t initialCapacity) noexcept {
    if (initialCapacity > 0) {
        Reserve(initialCapacity);
    }
}

ForgeSceneBuffer::~ForgeSceneBuffer() noexcept {
    FreeBuffers();
}

ForgeSceneBuffer::ForgeSceneBuffer(ForgeSceneBuffer&& other) noexcept
    : m_primitives(other.m_primitives)
    , m_freeSlots(other.m_freeSlots)
    , m_capacity(other.m_capacity)
    , m_highWater(other.m_highWater)
    , m_liveCount(other.m_liveCount)
    , m_freeCount(other.m_freeCount)
    , m_dirtyRangeCount(other.m_dirtyRangeCount) {
    std::memcpy(m_dirtyRanges, other.m_dirtyRanges, sizeof(m_dirtyRanges));
    other.m_primitives = nullptr;
    other.m_freeSlots = nullptr;
    other.m_capacity = 0;
    other.m_highWater = 0;
    other.m_liveCount = 0;
    other.m_freeCount = 0;
    other.m_dirtyRangeCount = 0;
}

ForgeSceneBuffer& ForgeSceneBuffer::operator=(ForgeSceneBuffer&& other) noexcept {
    if (this != &other) {
        FreeBuffers();
        m_primitives = other.m_primitives;
        m_freeSlots = other.m_freeSlots;
        m_capacity = other.m_capacity;
        m_highWater = other.m_highWater;
        m_liveCount = other.m_liveCount;
        m_freeCount = other.m_freeCount;
        m_dirtyRangeCount = other.m_dirtyRangeCount;
        std::memcpy(m_dirtyRanges, other.m_dirtyRanges, sizeof(m_dirtyRanges));
        other.m_primitives = nullptr;
        other.m_freeSlots = nullptr;
        other.m_capacity = 0;
        other.m_highWater = 0;
        other.m_liveCount = 0;
        other.m_freeCount = 0;
        other.m_dirtyRangeCount = 0;
    }
    return *this;
}

void ForgeSceneBuffer::FreeBuffers() noexcept {
    SceneAlignedFree(m_primitives);
    SceneAlignedFree(m_freeSlots);
    m_primitives = nullptr;
    m_freeSlots = nullptr;
    m_capacity = 0;
    m_highWater = 0;
    m_liveCount = 0;
    m_freeCount = 0;
    m_dirtyRangeCount = 0;
}

bool ForgeSceneBuffer::Reserve(uint32_t newCapacity) noexcept {
    if (newCapacity <= m_capacity) return true;
    auto* newPrims = static_cast<ForgeGpuPrimitive*>(SceneAlignedAlloc(static_cast<size_t>(newCapacity) * sizeof(ForgeGpuPrimitive)));
    auto* newFree = static_cast<uint32_t*>(SceneAlignedAlloc(static_cast<size_t>(newCapacity) * sizeof(uint32_t)));
    if (!newPrims || !newFree) {
        SceneAlignedFree(newPrims);
        SceneAlignedFree(newFree);
        return false;
    }

    std::memset(newPrims, 0, static_cast<size_t>(newCapacity) * sizeof(ForgeGpuPrimitive));
    if (m_primitives && m_highWater > 0) {
        std::memcpy(newPrims, m_primitives, static_cast<size_t>(m_highWater) * sizeof(ForgeGpuPrimitive));
    }
    if (m_freeSlots && m_freeCount > 0) {
        std::memcpy(newFree, m_freeSlots, static_cast<size_t>(m_freeCount) * sizeof(uint32_t));
    }

    SceneAlignedFree(m_primitives);
    SceneAlignedFree(m_freeSlots);
    m_primitives = newPrims;
    m_freeSlots = newFree;
    m_capacity = newCapacity;
    return true;
}

void ForgeSceneBuffer::Clear() noexcept {
    if (m_primitives && m_highWater > 0) {
        std::memset(m_primitives, 0, static_cast<size_t>(m_highWater) * sizeof(ForgeGpuPrimitive));
    }
    m_highWater = 0;
    m_liveCount = 0;
    m_freeCount = 0;
    m_dirtyRangeCount = 0;
}

uint32_t ForgeSceneBuffer::AllocSlot() noexcept {
    if (m_freeCount > 0) {
        uint32_t slot = m_freeSlots[--m_freeCount];
        m_liveCount++;
        return slot;
    }

    if (m_highWater >= m_capacity) {
        uint32_t nextCap = m_capacity ? (m_capacity * 2u) : 1024u;
        if (!Reserve(nextCap)) {
            return FORGE_INVALID_SCENE_SLOT;
        }
    }

    uint32_t slot = m_highWater++;
    m_liveCount++;
    return slot;
}

void ForgeSceneBuffer::FreeSlot(uint32_t slot) noexcept {
    if (slot >= m_highWater || !m_primitives) return;

    ForgeGpuPrimitive zero{};
    if (std::memcmp(&m_primitives[slot], &zero, sizeof(ForgeGpuPrimitive)) != 0) {
        m_primitives[slot] = zero;
        MarkSlotDirty(slot);
    }

    if (m_liveCount > 0) m_liveCount--;
    if (m_freeSlots && m_freeCount < m_capacity) {
        m_freeSlots[m_freeCount++] = slot;
    }
}

bool ForgeSceneBuffer::WriteSlot(uint32_t slot, const ForgeGpuPrimitive& prim) noexcept {
    if (slot >= m_highWater || !m_primitives) return false;
    if (std::memcmp(&m_primitives[slot], &prim, sizeof(ForgeGpuPrimitive)) == 0) {
        return false; // Identical payload: 0 bytes to upload!
    }
    m_primitives[slot] = prim;
    MarkSlotDirty(slot);
    return true;
}

const ForgeGpuPrimitive* ForgeSceneBuffer::GetSlot(uint32_t slot) const noexcept {
    if (slot >= m_highWater || !m_primitives) return nullptr;
    return &m_primitives[slot];
}

uint32_t ForgeSceneBuffer::DirtySlotCount() const noexcept {
    uint32_t total = 0;
    for (uint32_t i = 0; i < m_dirtyRangeCount; ++i) {
        total += m_dirtyRanges[i].count;
    }
    return total;
}

void ForgeSceneBuffer::MarkSlotDirty(uint32_t slot) noexcept {
    // Keep m_dirtyRanges sorted and merged.
    uint32_t pos = 0;
    while (pos < m_dirtyRangeCount && m_dirtyRanges[pos].first + m_dirtyRanges[pos].count < slot) {
        ++pos;
    }

    // Check if slot is inside or directly adjacent to m_dirtyRanges[pos].
    if (pos < m_dirtyRangeCount) {
        ForgeDirtyRange& cur = m_dirtyRanges[pos];
        if (slot >= cur.first && slot < cur.first + cur.count) {
            return; // Already covered
        }
        if (slot == cur.first + cur.count) {
            cur.count++;
            // Merge with next if now adjacent
            if (pos + 1 < m_dirtyRangeCount && cur.first + cur.count >= m_dirtyRanges[pos + 1].first) {
                uint32_t nextEnd = m_dirtyRanges[pos + 1].first + m_dirtyRanges[pos + 1].count;
                cur.count = std::max(cur.first + cur.count, nextEnd) - cur.first;
                for (uint32_t j = pos + 1; j + 1 < m_dirtyRangeCount; ++j) {
                    m_dirtyRanges[j] = m_dirtyRanges[j + 1];
                }
                m_dirtyRangeCount--;
            }
            return;
        }
        if (slot + 1 == cur.first) {
            cur.first = slot;
            cur.count++;
            return;
        }
    }

    // Insert new range at `pos` if space permits.
    if (m_dirtyRangeCount < FORGE_MAX_DIRTY_RANGES) {
        for (uint32_t j = m_dirtyRangeCount; j > pos; --j) {
            m_dirtyRanges[j] = m_dirtyRanges[j - 1];
        }
        m_dirtyRanges[pos] = { slot, 1u };
        m_dirtyRangeCount++;
        return;
    }

    // Coalesce into a single bounding range if > FORGE_MAX_DIRTY_RANGES disjoint edits occur.
    uint32_t minFirst = std::min(m_dirtyRanges[0].first, slot);
    uint32_t maxEnd = std::max(m_dirtyRanges[m_dirtyRangeCount - 1].first + m_dirtyRanges[m_dirtyRangeCount - 1].count, slot + 1u);
    m_dirtyRanges[0] = { minFirst, maxEnd - minFirst };
    m_dirtyRangeCount = 1;
}

} // namespace forge
