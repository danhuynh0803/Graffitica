#include <volk/volk.h>
#include "vulkan_graphics_pipeline.h"

#include <algorithm>
#include <stdexcept>

#include "util/vulkan_util.h"
#include "vulkan_rhi.h"

namespace gr::rhi
{
using gr::util::CheckVk;
using gr::util::ToVkFormat;

VkDescriptorType ToVkDescriptorType(DescriptorResourceType resourceType)
{
    switch (resourceType)
    {
        case DescriptorResourceType::ConstantBuffer:
            return VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
        case DescriptorResourceType::ShaderResource:
            return VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE;
        case DescriptorResourceType::UnorderedAccess:
            return VK_DESCRIPTOR_TYPE_STORAGE_IMAGE;
        case DescriptorResourceType::Sampler:
            return VK_DESCRIPTOR_TYPE_SAMPLER;
        case DescriptorResourceType::RenderTarget:
        case DescriptorResourceType::DepthStencil:
        case DescriptorResourceType::COUNT:
            break;
    }
    
    throw std::runtime_error("Vulkan: resource type is not a descriptor type");
}

VkShaderStageFlagBits ToVkShaderStageFlagBits(ShaderStageFlagBits stageFlags)
{
    const U32 flags = static_cast<U32>(stageFlags);
    if (flags == ShaderStageFlagBits::ALL)
        return VK_SHADER_STAGE_ALL;
    
    if (flags == ShaderStageFlagBits::ALL_GRAPHICS)
        return VK_SHADER_STAGE_ALL_GRAPHICS;
    
    constexpr U32 knownFlags = VERTEX_BIT | HULL_BIT | DOMAIN_BIT | GEOMETRY_BIT |
    PIXEL_BIT | COMPUTE_BIT | AMPLIFICATION_BIT | MESH_BIT;
    if ((flags & ~knownFlags) != 0)
        throw std::runtime_error("Vulkan: unsupported shader stage flags");
    
    VkShaderStageFlags vkFlags = 0;
    if ((flags & VERTEX_BIT) != 0)         vkFlags |= VK_SHADER_STAGE_VERTEX_BIT;
    if ((flags & HULL_BIT) != 0)           vkFlags |= VK_SHADER_STAGE_TESSELLATION_CONTROL_BIT;
    if ((flags & DOMAIN_BIT) != 0)         vkFlags |= VK_SHADER_STAGE_TESSELLATION_EVALUATION_BIT;
    if ((flags & GEOMETRY_BIT) != 0)       vkFlags |= VK_SHADER_STAGE_GEOMETRY_BIT;
    if ((flags & PIXEL_BIT) != 0)          vkFlags |= VK_SHADER_STAGE_FRAGMENT_BIT;
    if ((flags & COMPUTE_BIT) != 0)        vkFlags |= VK_SHADER_STAGE_COMPUTE_BIT;
    if ((flags & AMPLIFICATION_BIT) != 0)  vkFlags |= VK_SHADER_STAGE_TASK_BIT_EXT;
    if ((flags & MESH_BIT) != 0)           vkFlags |= VK_SHADER_STAGE_MESH_BIT_EXT;
    
    return static_cast<VkShaderStageFlagBits>(vkFlags);
}

VkVertexInputRate ToVkVertexInputRate(InputClass inputClass)
{
    switch (inputClass)
    {
        case InputClass::PER_VERTEX:
            return VK_VERTEX_INPUT_RATE_VERTEX;
        case InputClass::PER_INSTANCE:
            return VK_VERTEX_INPUT_RATE_INSTANCE;
    }
    
    throw std::runtime_error("Vulkan: unsupported input rate");
}

VkPrimitiveTopology ToVkPrimitiveTopology(PrimitiveTopology topology)
{
    switch (topology)
    {
        case PrimitiveTopology::PointList:
            return VK_PRIMITIVE_TOPOLOGY_POINT_LIST;
        case PrimitiveTopology::LineList:
            return VK_PRIMITIVE_TOPOLOGY_LINE_LIST;
        case PrimitiveTopology::LineStrip:
            return VK_PRIMITIVE_TOPOLOGY_LINE_STRIP;
        case PrimitiveTopology::TriangleList:
            return VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
        case PrimitiveTopology::TriangleStrip:
            return VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP;
    }
    
    throw std::runtime_error("Vulkan: unsupported primitive topology");
}

VkPolygonMode ToVkPolygonMode(FILL_MODE fillMode)
{
    switch (fillMode)
    {
        case FILL_MODE::FILL_MODE_WIREFRAME:
            return VK_POLYGON_MODE_LINE;
        case FILL_MODE::FILL_MODE_SOLID:
            return VK_POLYGON_MODE_FILL;
    }
    
    throw std::runtime_error("Vulkan: unsupported fill mode");
}

VkCullModeFlags ToVkCullMode(CULL_MODE cullMode)
{
    switch (cullMode)
    {
        case CULL_MODE::CULL_MODE_NONE:
            return VK_CULL_MODE_NONE;
        case CULL_MODE::CULL_MODE_FRONT:
            return VK_CULL_MODE_FRONT_BIT;
        case CULL_MODE::CULL_MODE_BACK:
            return VK_CULL_MODE_BACK_BIT;
    }
    
    throw std::runtime_error("Vulkan: unsupported cull mode");
}

VkFrontFace ToVkFrontFace(bool frontCounterClockwise)
{
    return frontCounterClockwise ? VK_FRONT_FACE_COUNTER_CLOCKWISE : VK_FRONT_FACE_CLOCKWISE;
}

VkCompareOp ToVkCompareOp(GrComparisonFunc comparisonFunc)
{
    switch (comparisonFunc)
    {
        case GrComparisonFunc::NEVER:        return VK_COMPARE_OP_NEVER;
        case GrComparisonFunc::LESS:         return VK_COMPARE_OP_LESS;
        case GrComparisonFunc::EQUAL:        return VK_COMPARE_OP_EQUAL;
        case GrComparisonFunc::LESS_EQUAL:   return VK_COMPARE_OP_LESS_OR_EQUAL;
        case GrComparisonFunc::GREATER:      return VK_COMPARE_OP_GREATER;
        case GrComparisonFunc::NOT_EQUAL:    return VK_COMPARE_OP_NOT_EQUAL;
        case GrComparisonFunc::GREATER_EQUAL:return VK_COMPARE_OP_GREATER_OR_EQUAL;
        case GrComparisonFunc::ALWAYS:       return VK_COMPARE_OP_ALWAYS;
        case GrComparisonFunc::COUNT:
            break;
    }
    
    throw std::runtime_error("Vulkan: unsupported depth comparison function");
}

VulkanGraphicsPipeline::VulkanGraphicsPipeline(Vulkan_RHI* rhi, const GraphicsPipelineDesc& desc)
: RHIGraphicsPipeline{},
m_RHI(rhi)
{
    m_RhiPipelineLayout = desc.pipelineLayout;
    const auto& vs = desc.VS;
    // For now just use VS and PS
    VkShaderModuleCreateInfo vsCI{
        .sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO,
        .codeSize = desc.VS.byteCodeLength,
        .pCode = static_cast<const U32*>(desc.VS.pShaderByteCode)
    };
    VkShaderModuleCreateInfo psCI{
        .sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO,
        .codeSize = desc.PS.byteCodeLength,
        .pCode = static_cast<const U32*>(desc.PS.pShaderByteCode)
    };
    
    VkShaderModule vsModule, psModule;
    const auto& device = rhi->GetDevice();
    vkCreateShaderModule(device, &vsCI, nullptr, &vsModule);
    vkCreateShaderModule(device, &psCI, nullptr, &psModule);
    // TODO store RHIShader into map with ShaderStage enums to support all stages
    //vkCreateShadersEXT(device,, <#uint32_t createInfoCount#>, <#const VkShaderCreateInfoEXT *pCreateInfos#>, <#const VkAllocationCallbacks *pAllocator#>, VkShaderEXT *pShaders)
    
    VkPipelineShaderStageCreateInfo shaderCI[2] {
        {
            .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
            .stage = ToVkShaderStageFlagBits(desc.VS.stageFlags),
            .module = vsModule,
            .pName = "main" // hardcode for now to test
        },
        {
            .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
            .stage = ToVkShaderStageFlagBits(desc.PS.stageFlags),
            .module = psModule,
            .pName = "main" // hardcode for now to test
        },
    };
    
    std::vector<VkVertexInputBindingDescription> vertexBindings{};
    vertexBindings.reserve(desc.inputLayoutStates.size());
    std::vector<VkVertexInputAttributeDescription> vertexAttributes{};
    vertexAttributes.reserve(desc.inputLayoutStates.size());
    // TODO for now I'm just gonna support separated input streams and no interleaved streams
    // therefore each binding in inputLayoutStates is a separate attribute stream
    for (const auto& binding : desc.inputLayoutStates)
    {
        vertexBindings.emplace_back(binding.inputSlot, FormatToByteSize(binding.format), ToVkVertexInputRate(binding.inputSlotClass));
        
        vertexAttributes.emplace_back(/*location*/ binding.inputSlot, //Separate streams still need different locations and cannot all be location 0
                                      /*binding*/ binding.inputSlot,
                                      /*format*/ ToVkFormat(binding.format));
    }
    
    VkPipelineVertexInputStateCreateInfo vertexInputCI{
        .sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO,
        .vertexBindingDescriptionCount = static_cast<U32>(vertexBindings.size()),
        .pVertexBindingDescriptions = vertexBindings.data(),
        .vertexAttributeDescriptionCount = static_cast<U32>(vertexAttributes.size()),
        .pVertexAttributeDescriptions = vertexAttributes.data()
    };
    
    // Build one Vulkan descriptor set layout for each set index used by the RHI layout.
    const auto& descriptorSetDescs = desc.pipelineLayout.descriptorSets;
    U32 descriptorSetLayoutCount = 0;
    for (const auto& setDesc : descriptorSetDescs)
        descriptorSetLayoutCount = std::max(descriptorSetLayoutCount, setDesc.set + 1);

    std::vector<std::vector<VkDescriptorSetLayoutBinding>> bindingsBySet(descriptorSetLayoutCount);
    for (const auto& setDesc : descriptorSetDescs)
    {
        for (const auto& rhiBinding : setDesc.bindings)
        {
            VkDescriptorSetLayoutBinding binding{
                .binding = rhiBinding.binding,
                .descriptorType = ToVkDescriptorType(rhiBinding.descriptorType),
                .descriptorCount = rhiBinding.descriptorCount,
                .stageFlags = ToVkShaderStageFlagBits(rhiBinding.stageFlags),
                .pImmutableSamplers = nullptr
            };
            bindingsBySet[setDesc.set].emplace_back(binding);
        }
    }

    m_DescriptorSetLayouts.resize(descriptorSetLayoutCount, VK_NULL_HANDLE);
    for (U32 set = 0; set < descriptorSetLayoutCount; ++set)
    {
        VkDescriptorSetLayoutCreateInfo descriptorSetLayoutCI{
            .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
            .bindingCount = static_cast<U32>(bindingsBySet[set].size()),
            .pBindings = bindingsBySet[set].data()
        };
        CheckVk(vkCreateDescriptorSetLayout(
            m_RHI->GetDevice(), &descriptorSetLayoutCI, nullptr, &m_DescriptorSetLayouts[set]),
            "vkCreateDescriptorSetLayout");
    }
    
    VkPushConstantRange pushConstantRange{
        .stageFlags = VK_SHADER_STAGE_ALL_GRAPHICS,
        .offset = 0,
        .size = 128,
    };
    VkPipelineLayoutCreateInfo layoutCI{
        .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
        .setLayoutCount = static_cast<U32>(m_DescriptorSetLayouts.size()),
        .pSetLayouts = m_DescriptorSetLayouts.data(),
        .pushConstantRangeCount = 1,
        .pPushConstantRanges = &pushConstantRange,
    };
    CheckVk(vkCreatePipelineLayout(device, &layoutCI, nullptr, &m_PipelineLayout), "vkCreatePipelineLayout");
    
    VkPipelineInputAssemblyStateCreateInfo IACI{
        .sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO,
        .topology = ToVkPrimitiveTopology(desc.topology)
    };
    
    const auto& rasterState = desc.rasterizerState;
    VkPipelineRasterizationStateCreateInfo rasterCI{
        .sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO,
        .depthClampEnable = VK_FALSE,
        .rasterizerDiscardEnable = VK_FALSE,
        .polygonMode = ToVkPolygonMode(rasterState.fillMode),
        .cullMode = ToVkCullMode(rasterState.cullMode),
        .frontFace = ToVkFrontFace(rasterState.frontCounterClockwise),
        .depthBiasEnable = (rasterState.depthBias != 0 || rasterState.depthBiasClamp != 0.f ||
                            rasterState.slopeScaledDepthBias != 0.f) ? VK_TRUE : VK_FALSE,
        .depthBiasConstantFactor = static_cast<float>(rasterState.depthBias),
        .depthBiasClamp = rasterState.depthBiasClamp,
        .depthBiasSlopeFactor = rasterState.slopeScaledDepthBias,
        .lineWidth = 1.0f,
    };
    
    VkPipelineMultisampleStateCreateInfo msaaCI{
        .sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO,
        .rasterizationSamples = VK_SAMPLE_COUNT_1_BIT,
        .sampleShadingEnable = VK_FALSE,
        .minSampleShading = 1.0f,
        .pSampleMask = nullptr,
        .alphaToCoverageEnable = VK_FALSE,
        .alphaToOneEnable = VK_FALSE,
    };
    
    const auto& dsState = desc.depthStencilState;
    VkPipelineDepthStencilStateCreateInfo depthStencilCI{
        .sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO,
        .pNext = nullptr,
        //.flags,
        .depthTestEnable = dsState.depthEnable,
        .depthWriteEnable = dsState.depthWriteMask == GrDepthWriteMask::WriteAll ? VK_TRUE : VK_FALSE,
        .depthCompareOp = ToVkCompareOp(dsState.depthFunc),
        .depthBoundsTestEnable = VK_FALSE,
        .stencilTestEnable = VK_FALSE,
        .front = {},
        .back = {},
        .minDepthBounds = 0.0f,
        .maxDepthBounds = 1.0f,
    };
    
    VkPipelineViewportStateCreateInfo viewportCI{
        .sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO,
        .viewportCount = 1,
        .pViewports = nullptr,
        .scissorCount = 1,
        .pScissors = nullptr,
    };
    
    const VkDynamicState dynamicStates[] = {VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR};
    VkPipelineDynamicStateCreateInfo dynamicCI{
        .sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO,
        .dynamicStateCount = 2,
        .pDynamicStates = dynamicStates,
    };
    
    // AttachmentState context
    // Pipeline still requires attachment info
    // TODO any extension that can bypass to make usage more similar to D3D12?
    const auto& attachmentState = desc.attachmentState;
    std::vector<VkFormat> colorFormats;
    for (int i = 0; i < attachmentState.colorAttachmentCount; ++i)
    {
        colorFormats.push_back(ToVkFormat(attachmentState.colorFormats[i]));
    }
    VkPipelineRenderingCreateInfo renderingCI{
        .sType = VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO,
        .colorAttachmentCount = attachmentState.colorAttachmentCount,
        .pColorAttachmentFormats = colorFormats.data(),
        .depthAttachmentFormat = ToVkFormat(attachmentState.depthFormat),
        .stencilAttachmentFormat = ToVkFormat(attachmentState.stencilFormat),
    };
    
    std::vector<VkPipelineColorBlendAttachmentState> blendStates{};
    for (int i = 0; i < attachmentState.colorAttachmentCount; ++i) {
        blendStates.push_back({
            .colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT
        });
    }
    VkPipelineColorBlendStateCreateInfo colorBlendCI{
        .sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO,
        .logicOpEnable = VK_FALSE,
        .logicOp = VK_LOGIC_OP_COPY,
        .attachmentCount = attachmentState.colorAttachmentCount,
        .pAttachments = blendStates.data(),
    };
    
    // For now set it all dynamic so that workflow better matches d3d12
    VkGraphicsPipelineCreateInfo pipelineCI{
        .sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO,
        .pNext = &renderingCI,
        .flags = 0,
        .stageCount = 2,
        .pStages = shaderCI,
        .pVertexInputState = &vertexInputCI,
        .pInputAssemblyState = &IACI,
        .pTessellationState = nullptr,
        .pViewportState = &viewportCI,
        .pRasterizationState = &rasterCI,
        .pMultisampleState = &msaaCI,
        .pDepthStencilState = &depthStencilCI,
        .pColorBlendState = &colorBlendCI,
        .pDynamicState = &dynamicCI,
        .layout = m_PipelineLayout,
        .renderPass = VK_NULL_HANDLE,
        .subpass = 0,
        .basePipelineHandle = VK_NULL_HANDLE,
        .basePipelineIndex = -1,
    };
    
    CheckVk(vkCreateGraphicsPipelines(m_RHI->GetDevice(), NULL, 1, &pipelineCI, nullptr, &m_Pipeline), "vkCreateGraphicsPipelines");
}

} // namespace gr::rhi
