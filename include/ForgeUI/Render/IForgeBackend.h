#pragma once

#include "ForgeDrawList.h"
#include "ForgeSceneBuffer.h"

namespace forge {

struct ForgeBackendStats {
    uint32_t drawCallCount = 0;
    uint32_t vertexCount = 0;
    uint32_t indexCount = 0;
    uint32_t vboBytes = 0;
    uint32_t iboBytes = 0;
    uint32_t vboCapacity = 0;
    uint32_t iboCapacity = 0;
    uint32_t sceneUploadBytes = 0;
};

class IForgeBackend {
public:
    virtual ~IForgeBackend() {}

    virtual bool Initialize() = 0;
    virtual void Shutdown() = 0;

    virtual void BeginFrame(uint32_t displayWidth, uint32_t displayHeight) = 0;
    virtual void RenderDrawList(const ForgeDrawList* drawList) = 0;
    virtual void EndFrame() = 0;

    // Optional persistent GPU-resident scene buffer (32 B/primitive + dirty-slot patching).
    virtual bool SupportsSceneBuffer() const noexcept { return false; }
    virtual void SyncSceneBuffer(const ForgeGpuPrimitive* data, uint32_t count,
                                 const ForgeDirtyRange* dirtyRanges, uint32_t rangeCount) {
        (void)data; (void)count; (void)dirtyRanges; (void)rangeCount;
    }
    virtual void RenderSceneBuffer(uint32_t count) { (void)count; }

    // Optional GPU closed-form animation slots & time (Phase 4).
    virtual void SetGpuTime(float timeSeconds) { (void)timeSeconds; }
    virtual void SyncGpuAnimSlots(const void* slots, uint32_t slotCount) { (void)slots; (void)slotCount; }

    virtual uint64_t CreateTexture(uint32_t width, uint32_t height, const uint8_t* pixels, bool isRGBA = true) = 0;
    virtual void UpdateTexture(uint64_t handle, uint32_t x, uint32_t y, uint32_t width, uint32_t height, const uint8_t* pixels) = 0;
    virtual void DestroyTexture(uint64_t handle) = 0;
};

}
