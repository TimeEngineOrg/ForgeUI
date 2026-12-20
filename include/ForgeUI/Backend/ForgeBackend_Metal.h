#pragma once

#include "../Render/IForgeBackend.h"
#include "../Core/ForgeTypes.h"

#if defined(__APPLE__) && defined(FORGE_HAS_METAL) && FORGE_HAS_METAL

namespace forge {

class ForgeBackend_Metal : public IForgeBackend {
public:
    ForgeBackend_Metal();
    virtual ~ForgeBackend_Metal();

    // Host supplies an id<MTLDevice> (as void*) and per-frame id<MTLRenderCommandEncoder> (as void*).
    void SetDevice(void* mtlDevice);
    void* GetDevice() const { return m_Device; }

    void SetRenderEncoder(void* mtlRenderCommandEncoder);
    void SetColorPixelFormat(uint32_t mtlPixelFormat);

    void SetDisplayScale(float scaleX, float scaleY);
    void GetDisplayScale(float& outScaleX, float& outScaleY) const { outScaleX = m_ScaleX; outScaleY = m_ScaleY; }

    // Configure font atlas decoding mode: 0 = smooth alpha, 1 = RGB MSDF with pxRange.
    void SetTextMode(int32_t mode, float pxRange = 4.0f, float atlasSize = 256.0f);

    const ForgeBackendStats& GetBackendStats() const { return m_Stats; }

    virtual bool Initialize() override;
    virtual void Shutdown() override;

    virtual void BeginFrame(uint32_t displayWidth, uint32_t displayHeight) override;
    virtual void RenderDrawList(const ForgeDrawList* drawList) override;
    virtual void EndFrame() override;

    virtual uint64_t CreateTexture(uint32_t width, uint32_t height, const uint8_t* pixels, bool isRGBA = true) override;
    virtual void UpdateTexture(uint64_t handle, uint32_t x, uint32_t y, uint32_t width, uint32_t height, const uint8_t* pixels) override;
    virtual void DestroyTexture(uint64_t handle) override;

private:
    bool CreatePipelineObjects();
    void InvalidatePipelineObjects();

    void* m_Device;
    void* m_Encoder;
    void* m_PipelineState;
    void* m_SamplerState;
    void* m_VertexBuffer;
    void* m_IndexBuffer;
    void* m_ClipBuffer;

    uint32_t m_ColorPixelFormat; // MTLPixelFormatBGRA8Unorm = 80
    uint32_t m_VertexBufferCapacity;
    uint32_t m_IndexBufferCapacity;

    uint32_t m_DisplayWidth;
    uint32_t m_DisplayHeight;
    float m_ScaleX;
    float m_ScaleY;

    int32_t m_TextMode;
    float m_PxRange;
    float m_AtlasInvSize;

    ForgeBackendStats m_Stats;
};

} // namespace forge

#else

namespace forge {

class ForgeBackend_Metal : public IForgeBackend {
public:
    ForgeBackend_Metal() {}
    virtual ~ForgeBackend_Metal() {}

    virtual bool Initialize() override { return true; }
    virtual void Shutdown() override {}

    virtual void BeginFrame(uint32_t displayWidth, uint32_t displayHeight) override {
        (void)displayWidth; (void)displayHeight;
    }

    virtual void RenderDrawList(const ForgeDrawList* drawList) override {
        (void)drawList;
    }

    virtual void EndFrame() override {}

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
};

} // namespace forge

#endif
