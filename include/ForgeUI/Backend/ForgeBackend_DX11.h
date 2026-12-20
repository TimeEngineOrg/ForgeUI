#pragma once

#include "../Render/IForgeBackend.h"
#include "../Core/ForgeTypes.h"

#if defined(_WIN32) && defined(FORGE_HAS_DX11) && FORGE_HAS_DX11

struct ID3D11Device;
struct ID3D11DeviceContext;
struct ID3D11VertexShader;
struct ID3D11PixelShader;
struct ID3D11InputLayout;
struct ID3D11Buffer;
struct ID3D11BlendState;
struct ID3D11RasterizerState;
struct ID3D11DepthStencilState;
struct ID3D11SamplerState;

namespace forge {

class ForgeBackend_DX11 : public IForgeBackend {
public:
    ForgeBackend_DX11();
    virtual ~ForgeBackend_DX11();

    void SetDevice(ID3D11Device* device, ID3D11DeviceContext* context);
    ID3D11Device* GetDevice() const { return m_Device; }
    ID3D11DeviceContext* GetContext() const { return m_Context; }

    void SetAutoClear(bool enable, const ForgeColor& clearColor = ForgeColor(0.05f, 0.05f, 0.07f, 1.0f));
    bool GetAutoClear() const { return m_AutoClear; }
    const ForgeColor& GetClearColor() const { return m_ClearColor; }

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
    bool CreateDeviceObjects();
    void InvalidateDeviceObjects();
    bool EnsureBufferCapacity(uint32_t vertexCount, uint32_t indexCount);

    ID3D11Device* m_Device;
    ID3D11DeviceContext* m_Context;

    ID3D11VertexShader* m_VertexShader;
    ID3D11PixelShader* m_PixelShader;
    ID3D11InputLayout* m_InputLayout;
    ID3D11Buffer* m_FrameCB;
    ID3D11Buffer* m_ClipCB;
    ID3D11Buffer* m_VertexBuffer;
    ID3D11Buffer* m_IndexBuffer;
    ID3D11BlendState* m_BlendState;
    ID3D11RasterizerState* m_RasterizerState;
    ID3D11DepthStencilState* m_DepthStencilState;
    ID3D11SamplerState* m_SamplerState;

    uint32_t m_VertexBufferCapacity;
    uint32_t m_IndexBufferCapacity;

    uint32_t m_DisplayWidth;
    uint32_t m_DisplayHeight;
    float m_ScaleX;
    float m_ScaleY;

    int32_t m_TextMode;
    float m_PxRange;
    float m_AtlasInvSize;

    bool m_AutoClear;
    ForgeColor m_ClearColor;
    ForgeBackendStats m_Stats;
};

} // namespace forge

#else

namespace forge {

class ForgeBackend_DX11 : public IForgeBackend {
public:
    ForgeBackend_DX11() {}
    virtual ~ForgeBackend_DX11() {}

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
