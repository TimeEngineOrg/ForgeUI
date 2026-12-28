#pragma once

#include "../Render/IForgeBackend.h"
#include "../Core/ForgeTypes.h"

#if defined(FORGE_HAS_VULKAN) && FORGE_HAS_VULKAN

#if defined(FORGE_VULKAN_USE_VOLK) && FORGE_VULKAN_USE_VOLK
#include <volk.h>
#else
#include <vulkan/vulkan.h>
#endif

namespace forge {

struct ForgeVulkanInitInfo {
    VkInstance instance = VK_NULL_HANDLE;
    VkPhysicalDevice physicalDevice = VK_NULL_HANDLE;
    VkDevice device = VK_NULL_HANDLE;
    VkRenderPass renderPass = VK_NULL_HANDLE;
    uint32_t subpass = 0;
    PFN_vkGetInstanceProcAddr getInstanceProcAddr = nullptr;
    PFN_vkGetDeviceProcAddr getDeviceProcAddr = nullptr;
    const uint32_t* vertSpirv = nullptr;
    size_t vertSpirvSize = 0;
    const uint32_t* fragSpirv = nullptr;
    size_t fragSpirvSize = 0;
    const uint32_t* fragSpirvPerPipeline[static_cast<size_t>(ForgePipelineType::Count)] = {};
    size_t fragSpirvSizesPerPipeline[static_cast<size_t>(ForgePipelineType::Count)] = {};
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

    // Configure MSDF font atlas parameters.
    void SetMSDFParams(float pxRange = 4.0f, float atlasSize = 256.0f);

    VkDescriptorSetLayout GetTextureDescriptorSetLayout() const { return m_TextureSetLayout; }
    VkSampler GetSampler() const { return m_Sampler; }
    const ForgeBackendStats& GetBackendStats() const { return m_Stats; }

    virtual bool Initialize() override;
    virtual void Shutdown() override;

    virtual void BeginFrame(uint32_t displayWidth, uint32_t displayHeight) override;
    virtual void RenderDrawList(const ForgeDrawList* drawList) override;
    virtual void EndFrame() override;

    virtual void SyncSceneBuffer(const ForgeGpuPrimitive* data, uint32_t count,
                                 const ForgeDirtyRange* dirtyRanges, uint32_t rangeCount) override;
    virtual void RenderSceneBuffer(uint32_t count) override;
    virtual void SetGpuTime(float timeSeconds) override { m_GpuTime = timeSeconds; }
    virtual void SyncGpuAnimSlots(const void* slots, uint32_t slotCount) override { (void)slots; (void)slotCount; }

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
    VkPipeline m_Pipelines[static_cast<size_t>(ForgePipelineType::Count)];
    VkSampler m_Sampler;

    VkBuffer m_SceneBuffer = VK_NULL_HANDLE;
    VkDeviceMemory m_SceneMemory = VK_NULL_HANDLE;
    uint32_t m_SceneCapacity = 0;
    float m_GpuTime = 0.0f;

    FrameResources m_Frames[kMaxFramesInFlight];

    uint32_t m_DisplayWidth;
    uint32_t m_DisplayHeight;
    float m_ScaleX;
    float m_ScaleY;

    float m_PxRange;
    float m_AtlasInvSize;

    ForgeBackendStats m_Stats;
};

} // namespace forge

#else
#error "ForgeBackend_Vulkan requires FORGE_ENABLE_VULKAN=ON."
#endif
