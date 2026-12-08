#pragma once

#include <vulkan/vulkan.h>
#include "core/types.h"

namespace gr::rhi
{

class Vulkan_RHI;

class VulkanDescriptorRegistry
{
public:
    VulkanDescriptorRegistry(Vulkan_RHI* rhi);
    ~VulkanDescriptorRegistry();
    
private:
    Vulkan_RHI* m_RHIInstance = nullptr;
    static constexpr U32 m_MaxDescriptorSets = 1000;
    VkDescriptorPool m_VkDescriptorPool = VK_NULL_HANDLE;
};

}
