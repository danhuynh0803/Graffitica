#include "vulkan_descriptor_registry.h"
#include "vulkan_rhi.h"
#include "util/vulkan_util.h"

namespace gr::rhi
{

using gr::util::CheckVk;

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
}

} //namespace gr::rhi
