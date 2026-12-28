#pragma once

#include "IForgeViewportBackend.h"
#include <algorithm>
#include <cstring>

namespace forge {

inline constexpr size_t FORGE_MAX_VIEWPORTS = 16;

struct ForgeViewportEntry {
    ForgeViewportID id = FORGE_MAIN_VIEWPORT_ID;
    ForgeVec2 screenPos = {0.0f, 0.0f};
    ForgeVec2 size = {0.0f, 0.0f};
    ForgeVec2 dpiScale = {1.0f, 1.0f};
    char title[64] = {};
    bool active = false;
    bool isMain = false;
};

// Zero-heap fixed-capacity multi-window & per-monitor DPI coordinator.
// Works cleanly with any IForgeViewportBackend implementation (GLFW/Win32/Metal/mock).
class ForgeViewportManager {
public:
    void SetBackend(IForgeViewportBackend* backend) noexcept { m_backend = backend; }
    IForgeViewportBackend* GetBackend() const noexcept { return m_backend; }

    void Reset() noexcept {
        for (auto& v : m_viewports) v = {};
        m_nextId = 1;
    }

    bool RegisterMainViewport(const ForgeVec2& screenPos, const ForgeVec2& size,
                              const ForgeVec2& dpiScale = {1.0f, 1.0f}) noexcept {
        auto& v = m_viewports[0];
        v = {};
        v.id = FORGE_MAIN_VIEWPORT_ID;
        v.screenPos = screenPos;
        v.size = size;
        v.dpiScale = SanitizeDPI(dpiScale);
        v.active = true;
        v.isMain = true;
        CopyTitle(v.title, sizeof(v.title), "Main Viewport");
        return true;
    }

    ForgeViewportID CreateSecondaryViewport(const ForgeViewportDesc& desc,
                                            const ForgeVec2& dpiScale = {1.0f, 1.0f}) noexcept {
        size_t slot = FORGE_MAX_VIEWPORTS;
        for (size_t i = 1; i < FORGE_MAX_VIEWPORTS; ++i) {
            if (!m_viewports[i].active) { slot = i; break; }
        }
        if (slot == FORGE_MAX_VIEWPORTS) return FORGE_MAIN_VIEWPORT_ID;

        const ForgeViewportID id = (desc.id != FORGE_MAIN_VIEWPORT_ID) ? desc.id : m_nextId++;
        ForgeViewportDesc actualDesc = desc;
        actualDesc.id = id;
        if (m_backend && !m_backend->CreateViewport(actualDesc)) {
            return FORGE_MAIN_VIEWPORT_ID;
        }

        auto& v = m_viewports[slot];
        v = {};
        v.id = id;
        v.screenPos = desc.pos;
        v.size = desc.size;
        v.dpiScale = SanitizeDPI(dpiScale);
        v.active = true;
        v.isMain = false;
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

    // Updates cached OS geometry & DPI without invoking SetViewportPos/Size on the OS window.
    bool SyncViewportGeometry(ForgeViewportID id, const ForgeVec2& screenPos,
                              const ForgeVec2& size, const ForgeVec2& dpiScale) noexcept {
        auto* v = FindMutable(id);
        if (!v) return false;
        v->screenPos = screenPos;
        v->size = size;
        v->dpiScale = SanitizeDPI(dpiScale);
        return true;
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

    ForgeViewportID FindViewportAtScreenPos(const ForgeVec2& screenPos,
                                            ForgeViewportID ignoreId = static_cast<ForgeViewportID>(-1)) const noexcept {
        // Prefer secondary (top-most) viewports over main viewport when overlapping.
        for (size_t i = FORGE_MAX_VIEWPORTS; i-- > 0;) {
            const auto& v = m_viewports[i];
            if (!v.active || v.id == ignoreId) continue;
            const ForgeRect r(v.screenPos.x, v.screenPos.y, v.size.x, v.size.y);
            if (r.Contains(screenPos)) return v.id;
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
};

} // namespace forge
