#pragma once

#include "../Core/ForgeTypes.h"
#include "ForgeDrawList.h"
#include <cstdint>

namespace forge {

using ForgeViewportID = uint32_t;
inline constexpr ForgeViewportID FORGE_MAIN_VIEWPORT_ID = 0;

struct ForgeViewportDesc {
    ForgeViewportID id = FORGE_MAIN_VIEWPORT_ID;
    ForgeVec2 pos = {0.0f, 0.0f};
    ForgeVec2 size = {800.0f, 600.0f};
    const char* title = "ForgeUI Viewport";
    bool focused = false;
    bool decorated = true;
    bool topMost = false;
    bool resizable = true;
};

// Optional contract enabled when FORGE_ENABLE_MULTI_VIEWPORT=ON.
class IForgeViewportBackend {
public:
    virtual ~IForgeViewportBackend() = default;

    virtual bool CreateViewport(const ForgeViewportDesc& desc) = 0;
    virtual void DestroyViewport(ForgeViewportID id) = 0;
    virtual void SetViewportPos(ForgeViewportID id, const ForgeVec2& pos) = 0;
    virtual void SetViewportSize(ForgeViewportID id, const ForgeVec2& size) = 0;
    virtual void FocusViewport(ForgeViewportID id) = 0;
    virtual void RenderViewport(ForgeViewportID id, const ForgeDrawList* drawList) = 0;
    virtual void SwapViewportBuffers(ForgeViewportID id) = 0;

    // Optional hooks for continuous drag tear-off, frameless resize, cursor sync, and monitor lookup.
    virtual bool GetGlobalCursorPos(ForgeVec2* outPos) const noexcept { (void)outPos; return false; }
    virtual bool IsPrimaryMouseDown() const noexcept { return false; }
    virtual void SetViewportCursor(ForgeViewportID id, ForgeMouseCursor cursor) noexcept { (void)id; (void)cursor; }
    virtual bool ShouldCloseViewport(ForgeViewportID id) const noexcept { (void)id; return false; }
    virtual bool GetViewportGeometry(ForgeViewportID id, ForgeVec2* outPos, ForgeVec2* outSize,
                                     ForgeVec2* outDpi) const noexcept {
        (void)id; (void)outPos; (void)outSize; (void)outDpi;
        return false;
    }
    virtual int32_t GetViewportMonitorIndex(ForgeViewportID id) const noexcept { (void)id; return 0; }
};

}
