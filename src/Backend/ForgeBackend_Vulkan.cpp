#include "ForgeUI/Backend/ForgeBackend_Vulkan.h"

#if defined(FORGE_HAS_VULKAN) && FORGE_HAS_VULKAN

#include <cstdio>
#include <cstring>

namespace forge {

namespace {

struct alignas(16) VulkanPushConstants {
    float proj[16];
    int32_t textMode;
    float pxRange;
    float atlasInvSize[2];
    int32_t isSRGB;
    int32_t pad[3];
};

static_assert(sizeof(VulkanPushConstants) == 96, "VulkanPushConstants must match GLSL 450 push_constant block");

} // namespace

ForgeBackend_Vulkan::ForgeBackend_Vulkan()
    : m_Info{}
    , m_Cmd(VK_NULL_HANDLE)
    , m_FrameIndex(0)
    , m_IsSRGB(false)
    , m_ClipSetLayout(VK_NULL_HANDLE)
    , m_TextureSetLayout(VK_NULL_HANDLE)
    , m_DescriptorPool(VK_NULL_HANDLE)
    , m_PipelineLayout(VK_NULL_HANDLE)
    , m_Pipelines{}
    , m_Sampler(VK_NULL_HANDLE)
    , m_Frames{}
    , m_DisplayWidth(1920)
    , m_DisplayHeight(1080)
    , m_ScaleX(1.0f)
    , m_ScaleY(1.0f)
    , m_TextMode(0)
    , m_PxRange(4.0f)
    , m_AtlasInvSize(1.0f / 256.0f)
    , m_Stats{} {
}

ForgeBackend_Vulkan::~ForgeBackend_Vulkan() {
    Shutdown();
}

void ForgeBackend_Vulkan::SetInitInfo(const ForgeVulkanInitInfo& info) {
    DestroyPipeline();
    m_Info = info;
    m_IsSRGB = info.colorSpaceSRGB;
}

void ForgeBackend_Vulkan::SetCommandBuffer(VkCommandBuffer commandBuffer) {
    m_Cmd = commandBuffer;
}

void ForgeBackend_Vulkan::SetFrameIndex(uint32_t frameIndex) {
    m_FrameIndex = frameIndex % kMaxFramesInFlight;
}

void ForgeBackend_Vulkan::SetColorSpaceSRGB(bool isSRGB) {
    m_IsSRGB = isSRGB;
}

void ForgeBackend_Vulkan::SetDisplayScale(float scaleX, float scaleY) {
    m_ScaleX = (scaleX > 0.0f) ? scaleX : 1.0f;
    m_ScaleY = (scaleY > 0.0f) ? scaleY : 1.0f;
}

void ForgeBackend_Vulkan::SetTextMode(int32_t mode, float pxRange, float atlasSize) {
    m_TextMode = mode;
    m_PxRange = (pxRange > 0.0f) ? pxRange : 4.0f;
    m_AtlasInvSize = (atlasSize > 0.0f) ? (1.0f / atlasSize) : (1.0f / 256.0f);
}

uint32_t ForgeBackend_Vulkan::FindMemoryType(uint32_t typeFilter, VkMemoryPropertyFlags properties) const {
    VkPhysicalDeviceMemoryProperties memProps{};
    vkGetPhysicalDeviceMemoryProperties(m_Info.physicalDevice, &memProps);
    for (uint32_t i = 0; i < memProps.memoryTypeCount; ++i) {
        if ((typeFilter & (1u << i)) && (memProps.memoryTypes[i].propertyFlags & properties) == properties) {
            return i;
        }
    }
    return UINT32_MAX;
}

bool ForgeBackend_Vulkan::CreateBuffer(VkDeviceSize size, VkBufferUsageFlags usage, VkMemoryPropertyFlags properties,
                                       VkBuffer& outBuffer, VkDeviceMemory& outMemory) {
    VkBufferCreateInfo bufInfo{};
    bufInfo.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
    bufInfo.size = size;
    bufInfo.usage = usage;
    bufInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;

    if (vkCreateBuffer(m_Info.device, &bufInfo, nullptr, &outBuffer) != VK_SUCCESS) {
        return false;
    }

    VkMemoryRequirements memReq{};
    vkGetBufferMemoryRequirements(m_Info.device, outBuffer, &memReq);

    uint32_t memType = FindMemoryType(memReq.memoryTypeBits, properties);
    if (memType == UINT32_MAX) {
        vkDestroyBuffer(m_Info.device, outBuffer, nullptr);
        outBuffer = VK_NULL_HANDLE;
        return false;
    }

    VkMemoryAllocateInfo allocInfo{};
    allocInfo.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
    allocInfo.allocationSize = memReq.size;
    allocInfo.memoryTypeIndex = memType;

    if (vkAllocateMemory(m_Info.device, &allocInfo, nullptr, &outMemory) != VK_SUCCESS) {
        vkDestroyBuffer(m_Info.device, outBuffer, nullptr);
        outBuffer = VK_NULL_HANDLE;
        return false;
    }

    vkBindBufferMemory(m_Info.device, outBuffer, outMemory, 0);
    return true;
}

bool ForgeBackend_Vulkan::EnsureFrameBufferCapacity(FrameResources& frame, uint32_t vertexCount, uint32_t indexCount) {
    if (!frame.vertexBuffer || frame.vertexCapacity < vertexCount) {
        if (frame.vertexBuffer) vkDestroyBuffer(m_Info.device, frame.vertexBuffer, nullptr);
        if (frame.vertexMemory) vkFreeMemory(m_Info.device, frame.vertexMemory, nullptr);
        frame.vertexBuffer = VK_NULL_HANDLE;
        frame.vertexMemory = VK_NULL_HANDLE;
        frame.vertexCapacity = vertexCount + 2048;
        VkDeviceSize vbSize = static_cast<VkDeviceSize>(frame.vertexCapacity) * sizeof(ForgeDrawVertex);
        if (!CreateBuffer(vbSize, VK_BUFFER_USAGE_VERTEX_BUFFER_BIT,
                          VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
                          frame.vertexBuffer, frame.vertexMemory)) {
            frame.vertexCapacity = 0;
            return false;
        }
    }

    if (!frame.indexBuffer || frame.indexCapacity < indexCount) {
        if (frame.indexBuffer) vkDestroyBuffer(m_Info.device, frame.indexBuffer, nullptr);
        if (frame.indexMemory) vkFreeMemory(m_Info.device, frame.indexMemory, nullptr);
        frame.indexBuffer = VK_NULL_HANDLE;
        frame.indexMemory = VK_NULL_HANDLE;
        frame.indexCapacity = indexCount + 4096;
        VkDeviceSize ibSize = static_cast<VkDeviceSize>(frame.indexCapacity) * sizeof(uint16_t);
        if (!CreateBuffer(ibSize, VK_BUFFER_USAGE_INDEX_BUFFER_BIT,
                          VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
                          frame.indexBuffer, frame.indexMemory)) {
            frame.indexCapacity = 0;
            return false;
        }
    }

    return true;
}

bool ForgeBackend_Vulkan::CreatePipeline() {
    if (m_Info.device == VK_NULL_HANDLE || m_Info.renderPass == VK_NULL_HANDLE) {
        return true; // Headless mode
    }
    if (!m_Info.vertSpirv || m_Info.vertSpirvSize == 0 || !m_Info.fragSpirv || m_Info.fragSpirvSize == 0) {
        return true; // Host has not supplied compiled SPIR-V yet
    }
    if (m_Pipeline != VK_NULL_HANDLE) return true;

    // set = 0: ForgeUI-owned ClipBlock UBO
    VkDescriptorSetLayoutBinding clipBinding{};
    clipBinding.binding = 0;
    clipBinding.descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
    clipBinding.descriptorCount = 1;
    clipBinding.stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT;

    VkDescriptorSetLayoutCreateInfo clipLayoutInfo{};
    clipLayoutInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
    clipLayoutInfo.bindingCount = 1;
    clipLayoutInfo.pBindings = &clipBinding;
    if (vkCreateDescriptorSetLayout(m_Info.device, &clipLayoutInfo, nullptr, &m_ClipSetLayout) != VK_SUCCESS) {
        return false;
    }

    // set = 1: Host-owned combined image sampler (font atlas / UI textures)
    VkDescriptorSetLayoutBinding texBinding{};
    texBinding.binding = 0;
    texBinding.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    texBinding.descriptorCount = 1;
    texBinding.stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT;

    VkDescriptorSetLayoutCreateInfo texLayoutInfo{};
    texLayoutInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
    texLayoutInfo.bindingCount = 1;
    texLayoutInfo.pBindings = &texBinding;
    if (vkCreateDescriptorSetLayout(m_Info.device, &texLayoutInfo, nullptr, &m_TextureSetLayout) != VK_SUCCESS) {
        DestroyPipeline();
        return false;
    }

    VkDescriptorSetLayout setLayouts[2] = { m_ClipSetLayout, m_TextureSetLayout };

    VkPushConstantRange pcRange{};
    pcRange.stageFlags = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT;
    pcRange.offset = 0;
    pcRange.size = sizeof(VulkanPushConstants);

    VkPipelineLayoutCreateInfo plInfo{};
    plInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
    plInfo.setLayoutCount = 2;
    plInfo.pSetLayouts = setLayouts;
    plInfo.pushConstantRangeCount = 1;
    plInfo.pPushConstantRanges = &pcRange;
    if (vkCreatePipelineLayout(m_Info.device, &plInfo, nullptr, &m_PipelineLayout) != VK_SUCCESS) {
        DestroyPipeline();
        return false;
    }

    VkShaderModuleCreateInfo vsInfo{};
    vsInfo.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
    vsInfo.codeSize = m_Info.vertSpirvSize;
    vsInfo.pCode = m_Info.vertSpirv;

    VkShaderModuleCreateInfo fsInfo{};
    fsInfo.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
    fsInfo.codeSize = m_Info.fragSpirvSize;
    fsInfo.pCode = m_Info.fragSpirv;

    VkShaderModule vsMod = VK_NULL_HANDLE;
    VkShaderModule fsMod = VK_NULL_HANDLE;
    if (vkCreateShaderModule(m_Info.device, &vsInfo, nullptr, &vsMod) != VK_SUCCESS ||
        vkCreateShaderModule(m_Info.device, &fsInfo, nullptr, &fsMod) != VK_SUCCESS) {
        if (vsMod) vkDestroyShaderModule(m_Info.device, vsMod, nullptr);
        if (fsMod) vkDestroyShaderModule(m_Info.device, fsMod, nullptr);
        DestroyPipeline();
        return false;
    }

    VkPipelineShaderStageCreateInfo stages[2]{};
    stages[0].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    stages[0].stage = VK_SHADER_STAGE_VERTEX_BIT;
    stages[0].module = vsMod;
    stages[0].pName = "main";
    stages[1].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    stages[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT;
    stages[1].module = fsMod;
    stages[1].pName = "main";

    VkVertexInputBindingDescription binding{};
    binding.binding = 0;
    binding.stride = sizeof(ForgeDrawVertex);
    binding.inputRate = VK_VERTEX_INPUT_RATE_VERTEX;

    VkVertexInputAttributeDescription attrs[6]{};
    attrs[0] = { 0, 0, VK_FORMAT_R32G32_SFLOAT, static_cast<uint32_t>(offsetof(ForgeDrawVertex, pos)) };
    attrs[1] = { 1, 0, VK_FORMAT_R32G32_SFLOAT, static_cast<uint32_t>(offsetof(ForgeDrawVertex, uv)) };
    attrs[2] = { 2, 0, VK_FORMAT_R32_UINT,      static_cast<uint32_t>(offsetof(ForgeDrawVertex, color)) };
    attrs[3] = { 3, 0, VK_FORMAT_R32_UINT,      static_cast<uint32_t>(offsetof(ForgeDrawVertex, halfSizeQ)) };
    attrs[4] = { 4, 0, VK_FORMAT_R32_UINT,      static_cast<uint32_t>(offsetof(ForgeDrawVertex, shapePacked)) };
    attrs[5] = { 5, 0, VK_FORMAT_R32_UINT,      static_cast<uint32_t>(offsetof(ForgeDrawVertex, clipIndex)) };

    VkPipelineVertexInputStateCreateInfo vi{};
    vi.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;
    vi.vertexBindingDescriptionCount = 1;
    vi.pVertexBindingDescriptions = &binding;
    vi.vertexAttributeDescriptionCount = 6;
    vi.pVertexAttributeDescriptions = attrs;

    VkPipelineInputAssemblyStateCreateInfo ia{};
    ia.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
    ia.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;

    VkPipelineViewportStateCreateInfo vpState{};
    vpState.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO;
    vpState.viewportCount = 1;
    vpState.scissorCount = 1;

    VkPipelineRasterizationStateCreateInfo rs{};
    rs.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
    rs.polygonMode = VK_POLYGON_MODE_FILL;
    rs.cullMode = VK_CULL_MODE_NONE;
    rs.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE;
    rs.lineWidth = 1.0f;

    VkPipelineMultisampleStateCreateInfo ms{};
    ms.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
    ms.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;

    VkPipelineColorBlendAttachmentState blendAtt{};
    blendAtt.blendEnable = VK_TRUE;
    blendAtt.srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA;
    blendAtt.dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
    blendAtt.colorBlendOp = VK_BLEND_OP_ADD;
    blendAtt.srcAlphaBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA;
    blendAtt.dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
    blendAtt.alphaBlendOp = VK_BLEND_OP_ADD;
    blendAtt.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;

    VkPipelineColorBlendStateCreateInfo cb{};
    cb.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
    cb.attachmentCount = 1;
    cb.pAttachments = &blendAtt;

    VkDynamicState dynStates[2] = { VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR };
    VkPipelineDynamicStateCreateInfo dyn{};
    dyn.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO;
    dyn.dynamicStateCount = 2;
    dyn.pDynamicStates = dynStates;

    VkGraphicsPipelineCreateInfo gpInfo{};
    gpInfo.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
    gpInfo.stageCount = 2;
    gpInfo.pStages = stages;
    gpInfo.pVertexInputState = &vi;
    gpInfo.pInputAssemblyState = &ia;
    gpInfo.pViewportState = &vpState;
    gpInfo.pRasterizationState = &rs;
    gpInfo.pMultisampleState = &ms;
    gpInfo.pColorBlendState = &cb;
    gpInfo.pDynamicState = &dyn;
    gpInfo.layout = m_PipelineLayout;
    gpInfo.renderPass = m_Info.renderPass;
    gpInfo.subpass = m_Info.subpass;

    VkResult res = vkCreateGraphicsPipelines(m_Info.device, VK_NULL_HANDLE, 1, &gpInfo, nullptr,
                                             &m_Pipelines[static_cast<size_t>(ForgePipelineType::Unified)]);
    vkDestroyShaderModule(m_Info.device, fsMod, nullptr);
    if (res != VK_SUCCESS) {
        vkDestroyShaderModule(m_Info.device, vsMod, nullptr);
        DestroyPipeline();
        return false;
    }

    for (size_t i = 0; i < static_cast<size_t>(ForgePipelineType::Count); ++i) {
        if (i == static_cast<size_t>(ForgePipelineType::Unified)) continue;
        if (m_Info.fragSpirvPerPipeline[i] && m_Info.fragSpirvSizesPerPipeline[i] > 0) {
            VkShaderModuleCreateInfo subFsInfo{};
            subFsInfo.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
            subFsInfo.codeSize = m_Info.fragSpirvSizesPerPipeline[i];
            subFsInfo.pCode = m_Info.fragSpirvPerPipeline[i];
            VkShaderModule subFsMod = VK_NULL_HANDLE;
            if (vkCreateShaderModule(m_Info.device, &subFsInfo, nullptr, &subFsMod) != VK_SUCCESS) {
                vkDestroyShaderModule(m_Info.device, vsMod, nullptr);
                DestroyPipeline();
                return false;
            }
            stages[1].module = subFsMod;
            VkResult subRes = vkCreateGraphicsPipelines(m_Info.device, VK_NULL_HANDLE, 1, &gpInfo, nullptr, &m_Pipelines[i]);
            vkDestroyShaderModule(m_Info.device, subFsMod, nullptr);
            if (subRes != VK_SUCCESS) {
                vkDestroyShaderModule(m_Info.device, vsMod, nullptr);
                DestroyPipeline();
                return false;
            }
        } else {
            m_Pipelines[i] = VK_NULL_HANDLE;
        }
    }
    vkDestroyShaderModule(m_Info.device, vsMod, nullptr);

    VkSamplerCreateInfo sInfo{};
    sInfo.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
    sInfo.magFilter = VK_FILTER_LINEAR;
    sInfo.minFilter = VK_FILTER_LINEAR;
    sInfo.addressModeU = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    sInfo.addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    sInfo.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    if (vkCreateSampler(m_Info.device, &sInfo, nullptr, &m_Sampler) != VK_SUCCESS) {
        DestroyPipeline();
        return false;
    }

    // Allocate descriptor pool for per-frame ClipBlock UBO sets
    VkDescriptorPoolSize poolSize{};
    poolSize.type = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
    poolSize.descriptorCount = kMaxFramesInFlight;

    VkDescriptorPoolCreateInfo poolInfo{};
    poolInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
    poolInfo.maxSets = kMaxFramesInFlight;
    poolInfo.poolSizeCount = 1;
    poolInfo.pPoolSizes = &poolSize;
    if (vkCreateDescriptorPool(m_Info.device, &poolInfo, nullptr, &m_DescriptorPool) != VK_SUCCESS) {
        DestroyPipeline();
        return false;
    }

    VkDescriptorSetLayout clipLayouts[kMaxFramesInFlight];
    for (uint32_t i = 0; i < kMaxFramesInFlight; ++i) clipLayouts[i] = m_ClipSetLayout;

    VkDescriptorSet sets[kMaxFramesInFlight]{};
    VkDescriptorSetAllocateInfo allocInfo{};
    allocInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
    allocInfo.descriptorPool = m_DescriptorPool;
    allocInfo.descriptorSetCount = kMaxFramesInFlight;
    allocInfo.pSetLayouts = clipLayouts;
    if (vkAllocateDescriptorSets(m_Info.device, &allocInfo, sets) != VK_SUCCESS) {
        DestroyPipeline();
        return false;
    }

    const VkDeviceSize clipBufSize = FORGE_MAX_CLIP_RECTS_PER_BATCH * sizeof(ForgeVec4);
    for (uint32_t i = 0; i < kMaxFramesInFlight; ++i) {
        FrameResources& frame = m_Frames[i];
        frame.clipDescriptorSet = sets[i];
        if (!CreateBuffer(clipBufSize, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT,
                          VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
                          frame.clipBuffer, frame.clipMemory)) {
            DestroyPipeline();
            return false;
        }

        VkDescriptorBufferInfo bufInfo{};
        bufInfo.buffer = frame.clipBuffer;
        bufInfo.offset = 0;
        bufInfo.range = clipBufSize;

        VkWriteDescriptorSet write{};
        write.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        write.dstSet = frame.clipDescriptorSet;
        write.dstBinding = 0;
        write.descriptorCount = 1;
        write.descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
        write.pBufferInfo = &bufInfo;
        vkUpdateDescriptorSets(m_Info.device, 1, &write, 0, nullptr);
    }

    return true;
}

void ForgeBackend_Vulkan::DestroyPipeline() {
    if (m_Info.device == VK_NULL_HANDLE) return;

    for (uint32_t i = 0; i < kMaxFramesInFlight; ++i) {
        FrameResources& frame = m_Frames[i];
        if (frame.clipBuffer) vkDestroyBuffer(m_Info.device, frame.clipBuffer, nullptr);
        if (frame.clipMemory) vkFreeMemory(m_Info.device, frame.clipMemory, nullptr);
        if (frame.vertexBuffer) vkDestroyBuffer(m_Info.device, frame.vertexBuffer, nullptr);
        if (frame.vertexMemory) vkFreeMemory(m_Info.device, frame.vertexMemory, nullptr);
        if (frame.indexBuffer) vkDestroyBuffer(m_Info.device, frame.indexBuffer, nullptr);
        if (frame.indexMemory) vkFreeMemory(m_Info.device, frame.indexMemory, nullptr);
        frame = {};
    }

    if (m_SceneBuffer) { vkDestroyBuffer(m_Info.device, m_SceneBuffer, nullptr); m_SceneBuffer = VK_NULL_HANDLE; }
    if (m_SceneMemory) { vkFreeMemory(m_Info.device, m_SceneMemory, nullptr); m_SceneMemory = VK_NULL_HANDLE; }
    m_SceneCapacity = 0;

    if (m_Sampler) vkDestroySampler(m_Info.device, m_Sampler, nullptr);
    for (size_t i = 0; i < static_cast<size_t>(ForgePipelineType::Count); ++i) {
        if (m_Pipelines[i]) {
            vkDestroyPipeline(m_Info.device, m_Pipelines[i], nullptr);
            m_Pipelines[i] = VK_NULL_HANDLE;
        }
    }
    if (m_PipelineLayout) vkDestroyPipelineLayout(m_Info.device, m_PipelineLayout, nullptr);
    if (m_DescriptorPool) vkDestroyDescriptorPool(m_Info.device, m_DescriptorPool, nullptr);
    if (m_TextureSetLayout) vkDestroyDescriptorSetLayout(m_Info.device, m_TextureSetLayout, nullptr);
    if (m_ClipSetLayout) vkDestroyDescriptorSetLayout(m_Info.device, m_ClipSetLayout, nullptr);

    m_Sampler = VK_NULL_HANDLE;
    m_PipelineLayout = VK_NULL_HANDLE;
    m_DescriptorPool = VK_NULL_HANDLE;
    m_TextureSetLayout = VK_NULL_HANDLE;
    m_ClipSetLayout = VK_NULL_HANDLE;
}

bool ForgeBackend_Vulkan::Initialize() {
    return CreatePipeline();
}

void ForgeBackend_Vulkan::Shutdown() {
    DestroyPipeline();
}

void ForgeBackend_Vulkan::BeginFrame(uint32_t displayWidth, uint32_t displayHeight) {
    m_DisplayWidth = displayWidth;
    m_DisplayHeight = displayHeight;
}

void ForgeBackend_Vulkan::RenderDrawList(const ForgeDrawList* drawList) {
    VkPipeline unifiedPipe = m_Pipelines[static_cast<size_t>(ForgePipelineType::Unified)];
    if (!drawList || drawList->GetCommandCount() == 0 || m_Info.device == VK_NULL_HANDLE ||
        m_Cmd == VK_NULL_HANDLE || unifiedPipe == VK_NULL_HANDLE) {
        return;
    }

    const uint32_t vertexCount = drawList->GetVertexCount();
    const uint32_t indexCount = drawList->GetIndexCount();
    if (vertexCount == 0 || indexCount == 0) return;

    FrameResources& frame = m_Frames[m_FrameIndex];
    if (!EnsureFrameBufferCapacity(frame, vertexCount, indexCount)) return;

    void* mapped = nullptr;
    const size_t vboBytes = static_cast<size_t>(vertexCount) * sizeof(ForgeDrawVertex);
    const size_t iboBytes = static_cast<size_t>(indexCount) * sizeof(uint16_t);
    if (vkMapMemory(m_Info.device, frame.vertexMemory, 0, vboBytes, 0, &mapped) == VK_SUCCESS) {
        std::memcpy(mapped, drawList->GetVertices(), vboBytes);
        vkUnmapMemory(m_Info.device, frame.vertexMemory);
    }
    if (vkMapMemory(m_Info.device, frame.indexMemory, 0, iboBytes, 0, &mapped) == VK_SUCCESS) {
        std::memcpy(mapped, drawList->GetIndices(), iboBytes);
        vkUnmapMemory(m_Info.device, frame.indexMemory);
    }

    m_Stats.drawCallCount = 0;
    m_Stats.vertexCount = vertexCount;
    m_Stats.indexCount = indexCount;
    m_Stats.vboBytes = static_cast<uint32_t>(vboBytes);
    m_Stats.iboBytes = static_cast<uint32_t>(iboBytes);
    m_Stats.vboCapacity = frame.vertexCapacity * static_cast<uint32_t>(sizeof(ForgeDrawVertex));
    m_Stats.iboCapacity = frame.indexCapacity * static_cast<uint32_t>(sizeof(uint16_t));

    const float scaleX = (m_ScaleX > 0.0f) ? m_ScaleX : 1.0f;
    const float scaleY = (m_ScaleY > 0.0f) ? m_ScaleY : 1.0f;
    const float L = 0.0f;
    const float R = static_cast<float>(m_DisplayWidth) / scaleX;
    const float T = 0.0f;
    const float B = static_cast<float>(m_DisplayHeight) / scaleY;

    VulkanPushConstants pc{};
    // Column-major ortho projection with Vulkan Y-down clip space (top-left origin matches GL/DX11/Metal).
    pc.proj[0]  = 2.0f / (R - L);     pc.proj[1]  = 0.0f;              pc.proj[2]  = 0.0f; pc.proj[3]  = 0.0f;
    pc.proj[4]  = 0.0f;               pc.proj[5]  = 2.0f / (B - T);    pc.proj[6]  = 0.0f; pc.proj[7]  = 0.0f;
    pc.proj[8]  = 0.0f;               pc.proj[9]  = 0.0f;              pc.proj[10] = 0.5f; pc.proj[11] = 0.0f;
    pc.proj[12] = (R + L) / (L - R);  pc.proj[13] = (B + T) / (T - B); pc.proj[14] = 0.5f; pc.proj[15] = 1.0f;
    pc.textMode = m_TextMode;
    pc.pxRange = m_PxRange;
    pc.atlasInvSize[0] = m_AtlasInvSize;
    pc.atlasInvSize[1] = m_AtlasInvSize;
    pc.isSRGB = m_IsSRGB ? 1 : 0;

    VkViewport vp{};
    vp.x = 0.0f;
    vp.y = 0.0f;
    vp.width = static_cast<float>(m_DisplayWidth);
    vp.height = static_cast<float>(m_DisplayHeight);
    vp.minDepth = 0.0f;
    vp.maxDepth = 1.0f;
    vkCmdSetViewport(m_Cmd, 0, 1, &vp);

    VkRect2D scissor{};
    scissor.offset = { 0, 0 };
    scissor.extent = { m_DisplayWidth, m_DisplayHeight };
    vkCmdSetScissor(m_Cmd, 0, 1, &scissor);

    vkCmdPushConstants(m_Cmd, m_PipelineLayout, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT,
                       0, sizeof(pc), &pc);

    // Bind ForgeUI-owned ClipBlock UBO at set = 0
    vkCmdBindDescriptorSets(m_Cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, m_PipelineLayout,
                            0, 1, &frame.clipDescriptorSet, 0, nullptr);

    VkDeviceSize offset = 0;
    vkCmdBindVertexBuffers(m_Cmd, 0, 1, &frame.vertexBuffer, &offset);
    vkCmdBindIndexBuffer(m_Cmd, frame.indexBuffer, 0, VK_INDEX_TYPE_UINT16);

    const ForgeVec4* clipRects = drawList->GetClipRects();
    const uint32_t totalClips = drawList->GetClipRectCount();
    uint32_t uploadedClipBase = 0xFFFFFFFFu;
    uint32_t uploadedClipCount = 0;
    uint64_t currentTexture = static_cast<uint64_t>(-1);
    VkPipeline currentPipeline = VK_NULL_HANDLE;

    const uint32_t cmdCount = drawList->GetCommandCount();
    const ForgeDrawCmd* cmds = drawList->GetCommands();

    for (uint32_t i = 0; i < cmdCount; ++i) {
        const ForgeDrawCmd& cmd = cmds[i];
        if (cmd.reserved != 0) {
            drawList->InvokeCallback(cmd);
            currentTexture = static_cast<uint64_t>(-1);
            currentPipeline = VK_NULL_HANDLE;
            continue;
        }
        if (cmd.elemCount == 0) continue;

        uint32_t pipeIdx = static_cast<uint32_t>(cmd.pipeline);
        VkPipeline targetPipe = (pipeIdx < static_cast<uint32_t>(ForgePipelineType::Count) && m_Pipelines[pipeIdx] != VK_NULL_HANDLE)
                                ? m_Pipelines[pipeIdx]
                                : unifiedPipe;
        if (targetPipe != currentPipeline) {
            vkCmdBindPipeline(m_Cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, targetPipe);
            currentPipeline = targetPipe;
        }

        if (clipRects && cmd.clipCount > 0 &&
            (cmd.clipBase != uploadedClipBase || cmd.clipCount != uploadedClipCount)) {
            uint32_t count = cmd.clipCount;
            if (count > FORGE_MAX_CLIP_RECTS_PER_BATCH) count = FORGE_MAX_CLIP_RECTS_PER_BATCH;
            if (cmd.clipBase + count <= totalClips) {
                if (vkMapMemory(m_Info.device, frame.clipMemory, 0, count * sizeof(ForgeVec4), 0, &mapped) == VK_SUCCESS) {
                    std::memcpy(mapped, clipRects + cmd.clipBase, count * sizeof(ForgeVec4));
                    vkUnmapMemory(m_Info.device, frame.clipMemory);
                    uploadedClipBase = cmd.clipBase;
                    uploadedClipCount = count;
                }
            }
        }

        // Bind host-owned texture sampler descriptor set at set = 1
        if (cmd.textureHandle != 0 && cmd.textureHandle != currentTexture) {
            VkDescriptorSet texDS = reinterpret_cast<VkDescriptorSet>(static_cast<uintptr_t>(cmd.textureHandle));
            vkCmdBindDescriptorSets(m_Cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, m_PipelineLayout,
                                    1, 1, &texDS, 0, nullptr);
            currentTexture = cmd.textureHandle;
        }

        vkCmdDrawIndexed(m_Cmd, cmd.elemCount, 1, cmd.elemOffset, static_cast<int32_t>(cmd.baseVertex), 0);
        m_Stats.drawCallCount++;
    }
}

void ForgeBackend_Vulkan::EndFrame() {}

void ForgeBackend_Vulkan::SyncSceneBuffer(const ForgeGpuPrimitive* data, uint32_t count,
                                          const ForgeDirtyRange* dirtyRanges, uint32_t rangeCount) {
    m_Stats.sceneUploadBytes = 0;
    if (m_Info.device == VK_NULL_HANDLE || !data || count == 0) return;

    if (!m_SceneBuffer || count > m_SceneCapacity) {
        if (m_SceneBuffer) { vkDestroyBuffer(m_Info.device, m_SceneBuffer, nullptr); m_SceneBuffer = VK_NULL_HANDLE; }
        if (m_SceneMemory) { vkFreeMemory(m_Info.device, m_SceneMemory, nullptr); m_SceneMemory = VK_NULL_HANDLE; }
        m_SceneCapacity = count + 256u;
        const VkDeviceSize totalSize = static_cast<VkDeviceSize>(m_SceneCapacity) * sizeof(ForgeGpuPrimitive);
        if (!CreateBuffer(totalSize, VK_BUFFER_USAGE_VERTEX_BUFFER_BIT,
                          VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
                          m_SceneBuffer, m_SceneMemory)) {
            m_SceneCapacity = 0;
            return;
        }
        void* mapped = nullptr;
        const VkDeviceSize fullBytes = static_cast<VkDeviceSize>(count) * sizeof(ForgeGpuPrimitive);
        if (vkMapMemory(m_Info.device, m_SceneMemory, 0, fullBytes, 0, &mapped) == VK_SUCCESS) {
            std::memcpy(mapped, data, static_cast<size_t>(fullBytes));
            vkUnmapMemory(m_Info.device, m_SceneMemory);
            m_Stats.sceneUploadBytes = static_cast<uint32_t>(fullBytes);
        }
    } else if (dirtyRanges && rangeCount > 0) {
        void* mapped = nullptr;
        const VkDeviceSize totalSize = static_cast<VkDeviceSize>(m_SceneCapacity) * sizeof(ForgeGpuPrimitive);
        if (vkMapMemory(m_Info.device, m_SceneMemory, 0, totalSize, 0, &mapped) == VK_SUCCESS) {
            auto* dst = static_cast<ForgeGpuPrimitive*>(mapped);
            for (uint32_t i = 0; i < rangeCount; ++i) {
                uint32_t first = dirtyRanges[i].first;
                uint32_t cnt = dirtyRanges[i].count;
                if (first >= count) continue;
                if (first + cnt > count) cnt = count - first;
                const size_t sz = static_cast<size_t>(cnt) * sizeof(ForgeGpuPrimitive);
                std::memcpy(dst + first, data + first, sz);
                m_Stats.sceneUploadBytes += static_cast<uint32_t>(sz);
            }
            vkUnmapMemory(m_Info.device, m_SceneMemory);
        }
    }
}

void ForgeBackend_Vulkan::RenderSceneBuffer(uint32_t count) {
    if (m_Info.device == VK_NULL_HANDLE || m_Cmd == VK_NULL_HANDLE || m_SceneBuffer == VK_NULL_HANDLE || count == 0) {
        return;
    }
    VkDeviceSize offset = 0;
    vkCmdBindVertexBuffers(m_Cmd, 0, 1, &m_SceneBuffer, &offset);
    vkCmdDraw(m_Cmd, 4, count, 0, 0);
    m_Stats.drawCallCount = 1;
    m_Stats.vertexCount = count * 4;
    m_Stats.indexCount = 0;
}

uint64_t ForgeBackend_Vulkan::CreateTexture(uint32_t width, uint32_t height, const uint8_t* pixels, bool isRGBA) {
    (void)width; (void)height; (void)pixels; (void)isRGBA;
    // Host engine supplies a VkDescriptorSet matching GetTextureDescriptorSetLayout() (set = 1, binding = 0).
    return 0;
}

void ForgeBackend_Vulkan::UpdateTexture(uint64_t handle, uint32_t x, uint32_t y, uint32_t width, uint32_t height, const uint8_t* pixels) {
    (void)handle; (void)x; (void)y; (void)width; (void)height; (void)pixels;
}

void ForgeBackend_Vulkan::DestroyTexture(uint64_t handle) {
    (void)handle;
}

} // namespace forge

#endif
