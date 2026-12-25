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

    // Persistent GPU-resident scene buffer (32 B/primitive + dirty-slot patching).
    virtual void SyncSceneBuffer(const ForgeGpuPrimitive* data, uint32_t count,
                                 const ForgeDirtyRange* dirtyRanges, uint32_t rangeCount) = 0;
    virtual void RenderSceneBuffer(uint32_t count) = 0;

    // GPU closed-form animation slots & time.
    virtual void SetGpuTime(float timeSeconds) = 0;
    virtual void SyncGpuAnimSlots(const void* slots, uint32_t slotCount) = 0;

    virtual uint64_t CreateTexture(uint32_t width, uint32_t height, const uint8_t* pixels, bool isRGBA = true) = 0;
    virtual void UpdateTexture(uint64_t handle, uint32_t x, uint32_t y, uint32_t width, uint32_t height, const uint8_t* pixels) = 0;
    virtual void DestroyTexture(uint64_t handle) = 0;
};

}
