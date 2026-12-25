#include <volk/volk.h>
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

DescriptorSetHandle VulkanDescriptorRegistry::CreateDescriptorSet(VkDescriptorSetLayout layout,
                                                                  const DescriptorSetLayoutDesc& setDesc,
                                                                  const std::vector<DescriptorWriteDesc>& descriptorWriteDescs)
{
    const auto& device = m_RHIInstance->GetDevice();
    
    // TODO registry needs to be thread-safe so have lockguard when adding/deleting
    // but skip for now just to finally get a working test on VK
    // Added but not tested so note to stress test later when job system impl
    VkDescriptorSetAllocateInfo dsInfo{
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,
        .descriptorPool = m_VkDescriptorPool,
        .descriptorSetCount = 1,
        .pSetLayouts = &layout
    };
    
    VkDescriptorSet newSet = VK_NULL_HANDLE;
    {
        std::lock_guard lk(m_DescriptorPoolMutex);
        CheckVk(vkAllocateDescriptorSets(device, &dsInfo, &newSet), "vkAllocateDescriptorSets");
    }
    
    // Update our newly made descriptorSet with the provided resource handles
    // We dont know how many buffers/images are provided in the writes,
    // so just default construct same size since it's sparsely used
    std::vector<VkDescriptorBufferInfo> descriptorBufferInfos(descriptorWriteDescs.size());
    std::vector<VkDescriptorImageInfo>  descriptorImageInfos (descriptorWriteDescs.size());
    std::vector<VkWriteDescriptorSet>   descriptorWrites;
    descriptorWrites.reserve(descriptorWriteDescs.size());
    
    for (int i = 0; i < descriptorWriteDescs.size(); ++i)
    {
        const auto& writeDesc = descriptorWriteDescs[i];

        // We need to find the binding that matches the one provided in our current writeDesc
        // Otherwise, this would require the writeDesc order to match the descriptorSetLayout's bindings
        // TODO api design notes to revisit:
        // 1) either have descriptorSets owned by layouts that we can then update using the resource handles
        // 2) or make a descriptorSet for each resource to bind more quickly and not have to update at runtime
        const auto binding = std::find_if(setDesc.bindings.begin(), setDesc.bindings.end(),
            [&writeDesc](const DescriptorSetBinding& candidate) {
            return candidate.binding == writeDesc.binding;
        });
        if (binding == setDesc.bindings.end())
            throw std::runtime_error("Vulkan: descriptor write references an unknown binding");

        VkWriteDescriptorSet writeSet{
            .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
            .dstSet = newSet,
            .dstBinding = writeDesc.binding,
            .dstArrayElement = writeDesc.arrayElement,
            .descriptorCount = 1,
            .descriptorType = ToVkDescriptorType(binding->descriptorType)
        };
        
        // Map resource handle back to vulkan type
        // buffer
        if (const auto* bufferDescriptor = std::get_if<BufferDescriptorDesc>(&writeDesc.resource))
        {
            auto* resource = static_cast<VulkanBufferResource*>(m_RHIInstance->GetResource(bufferDescriptor->buffer));
            descriptorBufferInfos[i] = VkDescriptorBufferInfo{
                .buffer = resource->GetNativeBuffer(),
                .offset = bufferDescriptor->offset,
                .range  = bufferDescriptor->range
            };
            writeSet.pBufferInfo = &descriptorBufferInfos[i];
        }
        // texture
        else if (const auto* imageDescriptor = std::get_if<ImageDescriptorDesc>(&writeDesc.resource))
        {
            const auto& resource = m_RHIInstance->GetTexture(imageDescriptor->texture);
            descriptorImageInfos[i] = VkDescriptorImageInfo{
                .sampler = VK_NULL_HANDLE,
                .imageView = resource.GetImageView(),
                // if UAV then set to general but keep as shader read only for all other types
                .imageLayout = (binding->descriptorType == DescriptorResourceType::UnorderedAccess)
                    ? VK_IMAGE_LAYOUT_GENERAL
                    : VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL
            };
            
            writeSet.pImageInfo = &descriptorImageInfos[i];
        }
        // sampler
        else if (const auto* samplerDescriptor = std::get_if<SamplerDescriptorDesc>(&writeDesc.resource))
        {
            if (binding->descriptorType != DescriptorResourceType::Sampler)
                throw std::runtime_error("Vulkan: sampler resource does not match descriptor binding type");
            descriptorImageInfos[i] = VkDescriptorImageInfo{
                .sampler = CreateSampler(samplerDescriptor->samplerDesc),
                .imageView = VK_NULL_HANDLE,
                .imageLayout = VK_IMAGE_LAYOUT_UNDEFINED
            };
            writeSet.pImageInfo = &descriptorImageInfos[i];
        }
        else {
            throw std::runtime_error("Vulkan: no resource provided for CreateDescriptorSet (or type not supported");
        }
        descriptorWrites.push_back(writeSet);
    }
    
    vkUpdateDescriptorSets(device, static_cast<U32>(descriptorWrites.size()), descriptorWrites.data(), 0, nullptr);
    
    std::lock_guard lk(m_DescriptorPoolMutex);
    const DescriptorSetHandle handle { m_DescriptorSets.size() }; // Handle is just index into vec
    // Reminder to not switch ordering
    // emplacing newset will increment size causing handle indexing to no longer match
    // or choose to init handle value to size-1
    m_DescriptorSets.emplace_back(newSet);
    return handle;
}

VkDescriptorSet VulkanDescriptorRegistry::GetNativeDescriptorSet(DescriptorSetHandle handle) const
{
    // Handle value is just an index to the vector list for now
    return m_DescriptorSets.at(handle.Value());
}

} //namespace gr::rhi
