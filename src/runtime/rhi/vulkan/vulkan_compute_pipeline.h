#pragma once

#include <vulkan/vulkan.h>

#include <vector>

#include "rhi/interface/pipeline.h"

namespace gr::rhi
{

class Vulkan_RHI;

class VulkanComputePipeline final : public RHIComputePipeline
{
public:
    VulkanComputePipeline(Vulkan_RHI* rhi, const ComputePipelineDesc& desc);

    [[nodiscard]] VkPipeline GetNativePipeline() const { return m_Pipeline; }
    [[nodiscard]] VkPipelineLayout GetPipelineLayout() const { return m_PipelineLayout; }

private:
    Vulkan_RHI* m_RHI = nullptr;
    VkPipeline m_Pipeline = VK_NULL_HANDLE;
    VkPipelineLayout m_PipelineLayout = VK_NULL_HANDLE;
    std::vector<VkDescriptorSetLayout> m_DescriptorSetLayouts;
};

} // namespace gr::rhi
