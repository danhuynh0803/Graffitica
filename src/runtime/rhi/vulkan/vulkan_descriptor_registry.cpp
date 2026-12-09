#include "vulkan_descriptor_registry.h"

#include <algorithm>
#include <stdexcept>

#include "vulkan_buffer.h"
#include "vulkan_graphics_pipeline.h"
#include "vulkan_texture.h"
#include "vulkan_rhi.h"
#include "util/vulkan_util.h"

namespace gr::rhi
{

using gr::util::CheckVk;

bool SamplerDescEqual::operator()(const SamplerDesc& lhs, const SamplerDesc& rhs) const noexcept
{
    if (lhs.filter != rhs.filter || lhs.addressU != rhs.addressU ||
        lhs.addressV != rhs.addressV || lhs.addressW != rhs.addressW ||
        lhs.mipLODBias != rhs.mipLODBias || lhs.maxAnisotropy != rhs.maxAnisotropy ||
        lhs.comparisonFunc != rhs.comparisonFunc || lhs.minLOD != rhs.minLOD ||
        lhs.maxLOD != rhs.maxLOD)
        return false;

    for (U32 i = 0; i < 4; ++i)
    {
        if (lhs.borderColor[i] != rhs.borderColor[i])
            return false;
    }
    return true;
}

VulkanDescriptorRegistry::VulkanDescriptorRegistry(Vulkan_RHI* rhi)
: m_RHIInstance(rhi)
{
    const VkDescriptorPoolSize poolSizes[] = {
        {
            .type = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,
            .descriptorCount = m_MaxDescriptorSets
        },
        {
            .type = VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE,
            .descriptorCount = m_MaxDescriptorSets
        },
        {
            .type = VK_DESCRIPTOR_TYPE_STORAGE_IMAGE,
            .descriptorCount = m_MaxDescriptorSets
        },
        {
            .type = VK_DESCRIPTOR_TYPE_SAMPLER,
            .descriptorCount = m_MaxDescriptorSets
        }
    };

    VkDescriptorPoolCreateInfo poolCI{
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO,
        .maxSets = m_MaxDescriptorSets,
        .poolSizeCount = static_cast<U32>(std::size(poolSizes)),
        .pPoolSizes = poolSizes
    };

    CheckVk(vkCreateDescriptorPool(m_RHIInstance->GetDevice(), &poolCI, nullptr, &m_VkDescriptorPool), "vkCreateDescriptorPool");
}

VulkanDescriptorRegistry::~VulkanDescriptorRegistry()
{
    vkDestroyDescriptorPool(m_RHIInstance->GetDevice(), m_VkDescriptorPool, nullptr);
    for (const auto& [desc, sampler] : m_Samplers)
    {
        (void)desc;
        vkDestroySampler(m_RHIInstance->GetDevice(), sampler, nullptr);
    }
}

// Have the descriptor_registry own the VkSamplers since we'd just reuse a select few
VkSampler VulkanDescriptorRegistry::CreateSampler(const SamplerDesc& desc)
{
    std::lock_guard lock(m_SamplerMutex);
    const auto cached = std::find_if(m_Samplers.begin(), m_Samplers.end(),
        [&desc](const auto& entry) { return SamplerDescEqual{}(entry.first, desc); });
    if (cached != m_Samplers.end())
        return cached->second;

    const auto toFilter = [](GrFilter filter)
    {
        switch (filter)
        {
        case GrFilter::NEAREST: return VK_FILTER_NEAREST;
        case GrFilter::LINEAR: return VK_FILTER_LINEAR;
        case GrFilter::CUBIC:
        case GrFilter::COUNT:
        default:
            throw std::runtime_error("Vulkan: cubic sampler filtering is not enabled");
        }
    };
    const auto toAddressMode = [](GrAddressMode mode)
    {
        switch (mode)
        {
        case GrAddressMode::REPEAT: return VK_SAMPLER_ADDRESS_MODE_REPEAT;
        case GrAddressMode::MIRRORED_REPEAT: return VK_SAMPLER_ADDRESS_MODE_MIRRORED_REPEAT;
        case GrAddressMode::CLAMP_TO_EDGE: return VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
        case GrAddressMode::CLAMP_TO_BORDER: return VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_BORDER;
        case GrAddressMode::MIRROR_CLAMP_TO_EDGE: return VK_SAMPLER_ADDRESS_MODE_MIRROR_CLAMP_TO_EDGE;
        case GrAddressMode::COUNT:
        default:
            throw std::runtime_error("Vulkan: unsupported sampler address mode");
        }
    };
    const auto toCompareOp = [](GrComparisonFunc comparison)
    {
        switch (comparison)
        {
        case GrComparisonFunc::NEVER: return VK_COMPARE_OP_NEVER;
        case GrComparisonFunc::LESS: return VK_COMPARE_OP_LESS;
        case GrComparisonFunc::EQUAL: return VK_COMPARE_OP_EQUAL;
        case GrComparisonFunc::LESS_EQUAL: return VK_COMPARE_OP_LESS_OR_EQUAL;
        case GrComparisonFunc::GREATER: return VK_COMPARE_OP_GREATER;
        case GrComparisonFunc::NOT_EQUAL: return VK_COMPARE_OP_NOT_EQUAL;
        case GrComparisonFunc::GREATER_EQUAL: return VK_COMPARE_OP_GREATER_OR_EQUAL;
        case GrComparisonFunc::ALWAYS: return VK_COMPARE_OP_ALWAYS;
        case GrComparisonFunc::COUNT:
        default:
            throw std::runtime_error("Vulkan: unsupported sampler comparison function");
        }
    };

    VkBorderColor borderColor;
    if (desc.borderColor[0] == 0.0f && desc.borderColor[1] == 0.0f &&
        desc.borderColor[2] == 0.0f && desc.borderColor[3] == 0.0f)
        borderColor = VK_BORDER_COLOR_FLOAT_TRANSPARENT_BLACK;
    else if (desc.borderColor[0] == 0.0f && desc.borderColor[1] == 0.0f &&
        desc.borderColor[2] == 0.0f && desc.borderColor[3] == 1.0f)
        borderColor = VK_BORDER_COLOR_FLOAT_OPAQUE_BLACK;
    else if (desc.borderColor[0] == 1.0f && desc.borderColor[1] == 1.0f &&
        desc.borderColor[2] == 1.0f && desc.borderColor[3] == 1.0f)
        borderColor = VK_BORDER_COLOR_FLOAT_OPAQUE_WHITE;
    else // TODO need to enable the extension later VK_BORDER_COLOR_FLOAT_CUSTOM_EXT / VK_BORDER_COLOR_INT_CUSTOM_EXT
        throw std::runtime_error("Vulkan: custom sampler border colors are not enabled");

    //if (desc.maxAnisotropy > 1)
    //    throw std::runtime_error("Vulkan: sampler anisotropy is not enabled on this device");

    const VkFilter filter = toFilter(desc.filter);
    const bool compareEnable = desc.comparisonFunc != GrComparisonFunc::ALWAYS;
    VkSamplerCreateInfo samplerInfo{
        .sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO,
        .magFilter = filter,
        .minFilter = filter,
        .mipmapMode = filter == VK_FILTER_LINEAR
            ? VK_SAMPLER_MIPMAP_MODE_LINEAR
            : VK_SAMPLER_MIPMAP_MODE_NEAREST,
        .addressModeU = toAddressMode(desc.addressU),
        .addressModeV = toAddressMode(desc.addressV),
        .addressModeW = toAddressMode(desc.addressW),
        .mipLodBias = desc.mipLODBias,
        .anisotropyEnable = VK_FALSE,
        .maxAnisotropy = 1.0f,
        .compareEnable = compareEnable ? VK_TRUE : VK_FALSE,
        .compareOp = toCompareOp(desc.comparisonFunc),
        .minLod = desc.minLOD,
        .maxLod = desc.maxLOD,
        .borderColor = borderColor,
        .unnormalizedCoordinates = VK_FALSE
    };

    VkSampler sampler = VK_NULL_HANDLE;
    CheckVk(vkCreateSampler(m_RHIInstance->GetDevice(), &samplerInfo, nullptr, &sampler), "vkCreateSampler");
    try
    {
        // Add new VkSampler if it doesn't exist
        m_Samplers.emplace_back(desc, sampler);
    }
    catch (...)
    {
        vkDestroySampler(m_RHIInstance->GetDevice(), sampler, nullptr);
        throw;
    }
    return sampler;
}

DescriptorSetHandle VulkanDescriptorRegistry::CreateDescriptorSet(
    VkDescriptorSetLayout layout,
    const DescriptorSetLayoutDesc& setDesc,
    const std::vector<DescriptorWriteDesc>& descriptorWrites)
{
}

VkDescriptorSet VulkanDescriptorRegistry::GetNativeDescriptorSet(DescriptorSetHandle handle) const
{
}

} //namespace gr::rhi
