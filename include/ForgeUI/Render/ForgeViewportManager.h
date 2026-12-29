#pragma once

#include "IForgeViewportBackend.h"
#include <algorithm>
#include <cstring>

namespace forge {

inline constexpr size_t FORGE_MAX_VIEWPORTS = 16;
inline constexpr uint32_t FORGE_VIEWPORT_DOCKSPACE_BASE = 0x10000u;

struct ForgeViewportEntry {
    ForgeViewportID id = FORGE_MAIN_VIEWPORT_ID;
    uint32_t dockSpaceId = 0;
    ForgeVec2 screenPos = {0.0f, 0.0f};
    ForgeVec2 size = {0.0f, 0.0f};
    ForgeVec2 dpiScale = {1.0f, 1.0f};
    int32_t monitorIndex = 0;
    uint64_t focusSerial = 0;
    char title[64] = {};
    bool active = false;
    bool isMain = false;
    bool decorated = true;
    bool topMost = false;
    bool resizable = true;
};

// Fixed-capacity coordinator for secondary OS viewports and per-monitor DPI.
class ForgeViewportManager {
public:
    void SetBackend(IForgeViewportBackend* backend) noexcept { m_backend = backend; }
    IForgeViewportBackend* GetBackend() const noexcept { return m_backend; }

    void Reset() noexcept {
        for (auto& v : m_viewports) v = {};
        m_nextId = 1;
        m_nextFocusSerial = 1;
    }

    bool RegisterMainViewport(const ForgeVec2& screenPos, const ForgeVec2& size,
                              const ForgeVec2& dpiScale = {1.0f, 1.0f},
                              uint32_t mainDockSpaceId = 1,
                              int32_t monitorIndex = 0) noexcept {
        auto& v = m_viewports[0];
        const uint64_t prevSerial = v.active ? v.focusSerial : 0;
        const uint32_t prevDockId = v.active ? v.dockSpaceId : mainDockSpaceId;
        v = {};
        v.id = FORGE_MAIN_VIEWPORT_ID;
        v.dockSpaceId = (mainDockSpaceId != 0) ? mainDockSpaceId : prevDockId;
        v.screenPos = screenPos;
        v.size = size;
        v.dpiScale = SanitizeDPI(dpiScale);
        v.monitorIndex = monitorIndex;
        v.focusSerial = prevSerial;
        v.active = true;
        v.isMain = true;
        v.decorated = true;
        v.topMost = false;
        v.resizable = true;
        CopyTitle(v.title, sizeof(v.title), "Main Viewport");
        return true;
    }

    ForgeViewportID CreateSecondaryViewport(const ForgeViewportDesc& desc,
                                            const ForgeVec2& dpiScale = {1.0f, 1.0f},
                                            uint32_t customDockSpaceId = 0,
                                            int32_t monitorIndex = 0) noexcept {
        size_t slot = FORGE_MAX_VIEWPORTS;
        for (size_t i = 1; i < FORGE_MAX_VIEWPORTS; ++i) {
            if (!m_viewports[i].active) { slot = i; break; }
        }
        if (slot == FORGE_MAX_VIEWPORTS) return FORGE_MAIN_VIEWPORT_ID;

        const ForgeViewportID id = (desc.id != FORGE_MAIN_VIEWPORT_ID) ? desc.id : m_nextId++;
        if (id >= m_nextId) m_nextId = id + 1;
        ForgeViewportDesc actualDesc = desc;
        actualDesc.id = id;
        if (m_backend && !m_backend->CreateViewport(actualDesc)) {
            return FORGE_MAIN_VIEWPORT_ID;
        }

        auto& v = m_viewports[slot];
        v = {};
        v.id = id;
        v.dockSpaceId = (customDockSpaceId != 0) ? customDockSpaceId : (FORGE_VIEWPORT_DOCKSPACE_BASE + id);
        v.screenPos = desc.pos;
        v.size = desc.size;
        v.dpiScale = SanitizeDPI(dpiScale);
        v.monitorIndex = monitorIndex;
        v.focusSerial = m_nextFocusSerial++;
        v.active = true;
        v.isMain = false;
        v.decorated = desc.decorated;
        v.topMost = desc.topMost;
        v.resizable = desc.resizable;
        CopyTitle(v.title, sizeof(v.title), desc.title ? desc.title : "ForgeUI Viewport");
        return id;
    }

    bool DestroyViewport(ForgeViewportID id) noexcept {
        if (id == FORGE_MAIN_VIEWPORT_ID) return false;
        auto* v = FindMutable(id);
        if (!v) return false;
        if (m_backend) m_backend->DestroyViewport(id);
        *v = {};
        return true;
    }

    void DestroyAllSecondary() noexcept {
        for (size_t i = 1; i < FORGE_MAX_VIEWPORTS; ++i) {
            if (m_viewports[i].active) {
                if (m_backend) m_backend->DestroyViewport(m_viewports[i].id);
                m_viewports[i] = {};
            }
        }
    }

    bool UpdateMonitorDPI(ForgeViewportID id, const ForgeVec2& dpiScale) noexcept {
        auto* v = FindMutable(id);
        if (!v) return false;
        v->dpiScale = SanitizeDPI(dpiScale);
        return true;
    }

    bool SetViewportDockSpaceId(ForgeViewportID id, uint32_t dockSpaceId) noexcept {
        auto* v = FindMutable(id);
        if (!v) return false;
        v->dockSpaceId = dockSpaceId;
        return true;
    }

    bool SetViewportMonitorIndex(ForgeViewportID id, int32_t monitorIndex) noexcept {
        auto* v = FindMutable(id);
        if (!v) return false;
        v->monitorIndex = monitorIndex;
        return true;
    }

    void NotifyFocused(ForgeViewportID id) noexcept {
        if (auto* v = FindMutable(id)) {
            v->focusSerial = m_nextFocusSerial++;
        }
    }

    // Sync cached geometry and DPI without issuing OS move or resize calls.
    bool SyncViewportGeometry(ForgeViewportID id, const ForgeVec2& screenPos,
                              const ForgeVec2& size, const ForgeVec2& dpiScale,
                              int32_t monitorIndex = -1) noexcept {
        auto* v = FindMutable(id);
        if (!v) return false;
        v->screenPos = screenPos;
        v->size = size;
        v->dpiScale = SanitizeDPI(dpiScale);
        if (monitorIndex >= 0) v->monitorIndex = monitorIndex;
        return true;
    }

    void SyncAllSecondaryFromBackend() noexcept {
        if (!m_backend) return;
        for (size_t i = 1; i < FORGE_MAX_VIEWPORTS; ++i) {
            auto& v = m_viewports[i];
            if (!v.active) continue;
            ForgeVec2 pos = v.screenPos, sz = v.size, dpi = v.dpiScale;
            if (m_backend->GetViewportGeometry(v.id, &pos, &sz, &dpi)) {
                v.screenPos = pos;
                v.size = sz;
                v.dpiScale = SanitizeDPI(dpi);
            }
            v.monitorIndex = m_backend->GetViewportMonitorIndex(v.id);
        }
    }

    bool SetViewportPos(ForgeViewportID id, const ForgeVec2& screenPos) noexcept {
        auto* v = FindMutable(id);
        if (!v) return false;
        v->screenPos = screenPos;
        if (m_backend && !v->isMain) m_backend->SetViewportPos(id, screenPos);
        return true;
    }

    bool SetViewportSize(ForgeViewportID id, const ForgeVec2& size) noexcept {
        auto* v = FindMutable(id);
        if (!v) return false;
        v->size = size;
        if (m_backend && !v->isMain) m_backend->SetViewportSize(id, size);
        return true;
    }

    const ForgeViewportEntry* Find(ForgeViewportID id) const noexcept {
        for (const auto& v : m_viewports) {
            if (v.active && v.id == id) return &v;
        }
        return nullptr;
    }

    const ForgeViewportEntry* FindByDockSpaceId(uint32_t dockSpaceId) const noexcept {
        if (dockSpaceId == 0) return nullptr;
        for (const auto& v : m_viewports) {
            if (v.active && v.dockSpaceId == dockSpaceId) return &v;
        }
        return nullptr;
    }

    const ForgeViewportEntry* GetEntryAtSlot(size_t slot) const noexcept {
        if (slot >= FORGE_MAX_VIEWPORTS || !m_viewports[slot].active) return nullptr;
        return &m_viewports[slot];
    }

    ForgeViewportID FindViewportAtScreenPos(const ForgeVec2& screenPos,
                                            ForgeViewportID ignoreId = static_cast<ForgeViewportID>(-1)) const noexcept {
        // Check secondary viewports by highest focusSerial before falling back to main.
        ForgeViewportID bestId = static_cast<ForgeViewportID>(-1);
        uint64_t bestSerial = 0;
        bool foundSecondary = false;
        for (size_t i = FORGE_MAX_VIEWPORTS; i-- > 1;) {
            const auto& v = m_viewports[i];
            if (!v.active || v.id == ignoreId) continue;
            const ForgeRect r(v.screenPos.x, v.screenPos.y, v.size.x, v.size.y);
            if (r.Contains(screenPos) && (!foundSecondary || v.focusSerial >= bestSerial)) {
                bestId = v.id;
                bestSerial = v.focusSerial;
                foundSecondary = true;
            }
        }
        if (foundSecondary) return bestId;
        const auto& mainVp = m_viewports[0];
        if (mainVp.active && mainVp.id != ignoreId) {
            const ForgeRect r(mainVp.screenPos.x, mainVp.screenPos.y, mainVp.size.x, mainVp.size.y);
            if (r.Contains(screenPos)) return mainVp.id;
        }
        return static_cast<ForgeViewportID>(-1);
    }

    ForgeVec2 ScreenToLocal(ForgeViewportID id, const ForgeVec2& screenPos) const noexcept {
        const auto* v = Find(id);
        return v ? (screenPos - v->screenPos) : screenPos;
    }

    ForgeVec2 LocalToScreen(ForgeViewportID id, const ForgeVec2& localPos) const noexcept {
        const auto* v = Find(id);
        return v ? (localPos + v->screenPos) : localPos;
    }

    size_t ActiveCount() const noexcept {
        size_t n = 0;
        for (const auto& v : m_viewports) if (v.active) n++;
        return n;
    }

private:
    static ForgeVec2 SanitizeDPI(const ForgeVec2& d) noexcept {
        return ForgeVec2(std::clamp(d.x > 0.0f ? d.x : 1.0f, 0.5f, 4.0f),
                         std::clamp(d.y > 0.0f ? d.y : 1.0f, 0.5f, 4.0f));
    }

    static void CopyTitle(char* dst, size_t cap, const char* src) noexcept {
        if (!dst || cap == 0) return;
        const size_t n = src ? std::min(std::strlen(src), cap - 1) : 0;
        if (n > 0) std::memcpy(dst, src, n);
        dst[n] = '\0';
    }

    ForgeViewportEntry* FindMutable(ForgeViewportID id) noexcept {
        for (auto& v : m_viewports) {
            if (v.active && v.id == id) return &v;
        }
        return nullptr;
    }

    IForgeViewportBackend* m_backend = nullptr;
    ForgeViewportEntry m_viewports[FORGE_MAX_VIEWPORTS]{};
    ForgeViewportID m_nextId = 1;
    uint64_t m_nextFocusSerial = 1;
};

} // namespace forge
