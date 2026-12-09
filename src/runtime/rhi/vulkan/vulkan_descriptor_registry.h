#pragma once

#include <vulkan/vulkan.h>
#include <mutex>
#include <utility>
#include <vector>

#include "core/types.h"
#include "rhi/interface/pipeline.h"
#include "rhi/interface/texture.h"

namespace gr::rhi
{

class Vulkan_RHI;

struct SamplerDescEqual
{
    [[nodiscard]] bool operator()(const SamplerDesc& lhs, const SamplerDesc& rhs) const noexcept;
};

class VulkanDescriptorRegistry
{
public:
    VulkanDescriptorRegistry(Vulkan_RHI* rhi);
    ~VulkanDescriptorRegistry();

    [[nodiscard]] VkSampler CreateSampler(const SamplerDesc& desc);
    [[nodiscard]] DescriptorSetHandle CreateDescriptorSet(VkDescriptorSetLayout layout,
                                                          const DescriptorSetLayoutDesc& setDesc,
                                                          const std::vector<DescriptorWriteDesc>& writes);
    [[nodiscard]] VkDescriptorSet GetNativeDescriptorSet(DescriptorSetHandle handle) const;

private:
    Vulkan_RHI* m_RHIInstance = nullptr;
    static constexpr U32 m_MaxDescriptorSets = 1000;
    VkDescriptorPool m_VkDescriptorPool = VK_NULL_HANDLE;
    mutable std::mutex m_DescriptorPoolMutex;
    std::mutex m_SamplerMutex;
    std::vector<std::pair<SamplerDesc, VkSampler>> m_Samplers;
    std::vector<VkDescriptorSet> m_DescriptorSets;
};

}
