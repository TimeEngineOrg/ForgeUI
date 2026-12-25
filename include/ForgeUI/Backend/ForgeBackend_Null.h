#pragma once

#include "../Render/IForgeBackend.h"

namespace forge {

class ForgeBackend_Null : public IForgeBackend {
public:
    ForgeBackend_Null() : m_LastCommandCount(0), m_LastVertexCount(0) {}
    virtual ~ForgeBackend_Null() {}

    virtual bool Initialize() override { return true; }
    virtual void Shutdown() override {}

    virtual void BeginFrame(uint32_t displayWidth, uint32_t displayHeight) override {
        (void)displayWidth;
        (void)displayHeight;
    }

    virtual void RenderDrawList(const ForgeDrawList* drawList) override {
        if (drawList) {
            m_LastCommandCount = drawList->GetCommandCount();
            m_LastVertexCount = drawList->GetVertexCount();
        }
    }

    virtual void EndFrame() override {}

    virtual void SyncSceneBuffer(const ForgeGpuPrimitive*, uint32_t, const ForgeDirtyRange*, uint32_t) override {}
    virtual void RenderSceneBuffer(uint32_t) override {}
    virtual void SetGpuTime(float) override {}
    virtual void SyncGpuAnimSlots(const void*, uint32_t) override {}

    virtual uint64_t CreateTexture(uint32_t width, uint32_t height, const uint8_t* pixels, bool isRGBA = true) override {
        (void)width; (void)height; (void)pixels; (void)isRGBA;
        static uint64_t s_Counter = 1;
        return s_Counter++;
    }

    virtual void UpdateTexture(uint64_t handle, uint32_t x, uint32_t y, uint32_t width, uint32_t height, const uint8_t* pixels) override {
        (void)handle; (void)x; (void)y; (void)width; (void)height; (void)pixels;
    }

    virtual void DestroyTexture(uint64_t handle) override {
        (void)handle;
    }

    uint32_t GetLastCommandCount() const { return m_LastCommandCount; }
    uint32_t GetLastVertexCount() const { return m_LastVertexCount; }

private:
    uint32_t m_LastCommandCount;
    uint32_t m_LastVertexCount;
};

}
