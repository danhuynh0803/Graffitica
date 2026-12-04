#pragma once

#include <vulkan/vulkan.h>

#include <vector>

#include "rhi/interface/pipeline.h"

namespace gr::rhi
{

class Vulkan_RHI;

[[nodiscard]] VkDescriptorType ToVkDescriptorType(DescriptorResourceType resourceType);
[[nodiscard]] VkShaderStageFlagBits ToVkShaderStageFlagBits(ShaderStageFlagBits stageFlags);
[[nodiscard]] VkVertexInputRate ToVkVertexInputRate(InputClass inputClass);
[[nodiscard]] VkPrimitiveTopology ToVkPrimitiveTopology(PrimitiveTopology topology);
[[nodiscard]] VkPolygonMode ToVkPolygonMode(FILL_MODE fillMode);
[[nodiscard]] VkCullModeFlags ToVkCullMode(CULL_MODE cullMode);
[[nodiscard]] VkFrontFace ToVkFrontFace(bool frontCounterClockwise);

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
