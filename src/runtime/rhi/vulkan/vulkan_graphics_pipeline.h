#pragma once

#include <vulkan/vulkan.h>

#include <vector>

#include "rhi/interface/pipeline.h"

namespace gr::rhi
{

class Vulkan_RHI;

class VulkanGraphicsPipeline final : public RHIGraphicsPipeline
{
public:
    VulkanGraphicsPipeline(Vulkan_RHI* rhi, const GraphicsPipelineDesc& desc);

    [[nodiscard]] VkPipeline GetNativePipeline() const { return m_Pipeline; }
    [[nodiscard]] VkPipelineLayout GetPipelineLayout() const { return m_PipelineLayout; }

private:
    Vulkan_RHI* m_RHI = nullptr;
    VkPipeline m_Pipeline = VK_NULL_HANDLE;
    VkPipelineLayout m_PipelineLayout = VK_NULL_HANDLE;
    std::vector<VkDescriptorSetLayout> m_DescriptorSetLayouts;
    std::vector<VkFormat> m_ColorAttachmentFormats;
    VkFormat m_DepthAttachmentFormat = VK_FORMAT_UNDEFINED;
};

} // namespace gr::rhi
