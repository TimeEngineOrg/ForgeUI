#pragma once

#include "../Render/IForgeBackend.h"
#include "../Core/ForgeTypes.h"

#if defined(FORGE_HAS_VULKAN) && FORGE_HAS_VULKAN

#include <vulkan/vulkan.h>

namespace forge {

struct ForgeVulkanInitInfo {
    VkPhysicalDevice physicalDevice = VK_NULL_HANDLE;
    VkDevice device = VK_NULL_HANDLE;
    VkRenderPass renderPass = VK_NULL_HANDLE;
    uint32_t subpass = 0;
    const uint32_t* vertSpirv = nullptr;
    size_t vertSpirvSize = 0;
    const uint32_t* fragSpirv = nullptr;
    size_t fragSpirvSize = 0;
    bool colorSpaceSRGB = false;
};

class ForgeBackend_Vulkan : public IForgeBackend {
public:
    static constexpr uint32_t kMaxFramesInFlight = 3;

    ForgeBackend_Vulkan();
    virtual ~ForgeBackend_Vulkan();

    void SetInitInfo(const ForgeVulkanInitInfo& info);
    void SetCommandBuffer(VkCommandBuffer commandBuffer);
    void SetFrameIndex(uint32_t frameIndex);
    void SetColorSpaceSRGB(bool isSRGB);

    void SetDisplayScale(float scaleX, float scaleY);
    void GetDisplayScale(float& outScaleX, float& outScaleY) const { outScaleX = m_ScaleX; outScaleY = m_ScaleY; }

    // Configure font atlas decoding mode: 0 = smooth alpha, 1 = RGB MSDF with pxRange.
    void SetTextMode(int32_t mode, float pxRange = 4.0f, float atlasSize = 256.0f);

    VkDescriptorSetLayout GetTextureDescriptorSetLayout() const { return m_TextureSetLayout; }
    VkSampler GetSampler() const { return m_Sampler; }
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
    struct FrameResources {
        VkBuffer vertexBuffer = VK_NULL_HANDLE;
        VkDeviceMemory vertexMemory = VK_NULL_HANDLE;
        uint32_t vertexCapacity = 0;

        VkBuffer indexBuffer = VK_NULL_HANDLE;
        VkDeviceMemory indexMemory = VK_NULL_HANDLE;
        uint32_t indexCapacity = 0;

        VkBuffer clipBuffer = VK_NULL_HANDLE;
        VkDeviceMemory clipMemory = VK_NULL_HANDLE;
        VkDescriptorSet clipDescriptorSet = VK_NULL_HANDLE;
    };

    uint32_t FindMemoryType(uint32_t typeFilter, VkMemoryPropertyFlags properties) const;
    bool CreateBuffer(VkDeviceSize size, VkBufferUsageFlags usage, VkMemoryPropertyFlags properties,
                      VkBuffer& outBuffer, VkDeviceMemory& outMemory);
    bool EnsureFrameBufferCapacity(FrameResources& frame, uint32_t vertexCount, uint32_t indexCount);
    bool CreatePipeline();
    void DestroyPipeline();

    ForgeVulkanInitInfo m_Info;
    VkCommandBuffer m_Cmd;
    uint32_t m_FrameIndex;
    bool m_IsSRGB;

    VkDescriptorSetLayout m_ClipSetLayout;     // set = 0, binding = 0 (ClipBlock UBO)
    VkDescriptorSetLayout m_TextureSetLayout;  // set = 1, binding = 0 (combined image sampler)
    VkDescriptorPool m_DescriptorPool;
    VkPipelineLayout m_PipelineLayout;
    VkPipeline m_Pipeline;
    VkSampler m_Sampler;

    FrameResources m_Frames[kMaxFramesInFlight];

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

class ForgeBackend_Vulkan : public IForgeBackend {
public:
    static constexpr uint32_t kMaxFramesInFlight = 3;

    ForgeBackend_Vulkan() {}
    virtual ~ForgeBackend_Vulkan() {}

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
