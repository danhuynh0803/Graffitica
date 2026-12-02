#include "vulkan_graphics_pipeline.h"

#include "vulkan_rhi.h"

namespace gr::rhi
{

VulkanGraphicsPipeline::VulkanGraphicsPipeline(
    Vulkan_RHI* rhi,
    [[maybe_unused]] const GraphicsPipelineDesc& desc)
    : RHIGraphicsPipeline{},
      m_RHI(rhi)
{
}

} // namespace gr::rhi
