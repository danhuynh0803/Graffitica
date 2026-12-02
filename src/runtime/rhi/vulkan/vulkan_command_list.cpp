#include "vulkan_command_list.h"
#include "vulkan_rhi.h"
#include "util/vulkan_util.h"

namespace gr::rhi
{
using gr::util::CheckVk;

VulkanCommandList::VulkanCommandList(Vulkan_RHI& rhi, CommandListType type)
    : m_RHI(&rhi),
      m_Type(type)
{
    VkCommandBufferAllocateInfo ci{};
    ci.commandBufferCount = 1;
    ci.commandPool = rhi.GetCommandPool();
    ci.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    ci.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;

    CheckVk(vkAllocateCommandBuffers(rhi.GetDevice(), &ci, &m_CommandBuffer), "vkAllocateCommandBuffer");
}

VulkanCommandList::~VulkanCommandList() = default;

void VulkanCommandList::BeginRecording()
{
    CheckVk(vkResetCommandBuffer(m_CommandBuffer, 0), "vkResetCommandBuffer");

    VkCommandBufferBeginInfo info{};
    info.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    info.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    info.pInheritanceInfo = nullptr;

    CheckVk(vkBeginCommandBuffer(m_CommandBuffer, &info), "vkBeginCommandBuffer");
}

void VulkanCommandList::EndRecording()
{
    CheckVk(vkEndCommandBuffer(m_CommandBuffer), "vkEndCommandBuffer");
}

void VulkanCommandList::BeginRenderPass([[maybe_unused]] const RenderPassDesc& desc)
{
    VkRenderPassBeginInfo rpInfo{};

    //CheckVk(vkCmdBeginRenderPass2(m_CommandBuffer, <#const VkRenderPassBeginInfo *pRenderPassBegin#>, <#const VkSubpassBeginInfo *pSubpassBeginInfo#>))
}

void VulkanCommandList::EndRenderPass()
{
}

void VulkanCommandList::SetViewport([[maybe_unused]] const ViewportDesc& desc)
{
}

void VulkanCommandList::SetScissor([[maybe_unused]] const Rect2D& rect)
{
}

void VulkanCommandList::SetRenderTargets(
    [[maybe_unused]] U32 numViews,
    [[maybe_unused]] TextureHandle views[],
    [[maybe_unused]] TextureHandle depth)
{
}

void VulkanCommandList::SetVertexBuffers(
    [[maybe_unused]] U32 numViews,
    [[maybe_unused]] BufferHandle views[])
{
}

void VulkanCommandList::SetIndexBuffer([[maybe_unused]] BufferHandle indexBuffer)
{
}

void VulkanCommandList::SetPipeline([[maybe_unused]] GraphicsPipelineHandle handle)
{
}

void VulkanCommandList::SetPipeline([[maybe_unused]] ComputePipelineHandle handle)
{
}

void VulkanCommandList::SetRootConstants(
    [[maybe_unused]] PipelineBindPoint point,
    [[maybe_unused]] void* data,
    [[maybe_unused]] size_t numBytes,
    [[maybe_unused]] U32 bindIndex,
    [[maybe_unused]] U32 offset)
{
}

void VulkanCommandList::SetDescriptorTable(
    [[maybe_unused]] PipelineBindPoint point,
    [[maybe_unused]] BufferHandle bufferHandle,
    [[maybe_unused]] U32 bindIndex)
{
}

void VulkanCommandList::ClearColor(TextureHandle resource, const vec4f& color)
{
    auto& image = m_RHI->GetTexture(resource);
    VkImageSubresourceRange range{
        .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
        .baseMipLevel = 0,
        .levelCount = 1,
        .baseArrayLayer = 0,
        .layerCount = 1
    };
    
    VkClearColorValue clearColor{
        .float32 = {color.r, color.g, color.b, color.a}
    };

    vkCmdClearColorImage(m_CommandBuffer, image.m_Image, image.m_CurrentLayout, &clearColor, 1, &range);
}

void VulkanCommandList::ClearDepth(TextureHandle resource, float clearDepth)
{
    auto& image = m_RHI->GetTexture(resource);
    VkImageSubresourceRange range{
        .aspectMask = VK_IMAGE_ASPECT_DEPTH_BIT, //| VK_IMAGE_ASPECT_STENCIL_BIT,
        .baseMipLevel = 0,
        .levelCount = 1,
        .baseArrayLayer = 0,
        .layerCount = 1
    };
    
    VkClearDepthStencilValue clear{
        .depth = clearDepth,
        .stencil = 0 // TODO convert ClearDepth to ClearDepthStencil later
    };

    vkCmdClearDepthStencilImage(m_CommandBuffer, image.m_Image, image.m_CurrentLayout, &clear, 1, &range);
}

void VulkanCommandList::DrawIndexedInstanced(
    U32 indexCount,
    U32 instanceCount,
    U32 startIndexLocation,
    int baseVertexLocation,
    U32 startInstanceLocation)
{
    vkCmdDrawIndexed(m_CommandBuffer, indexCount, instanceCount, startIndexLocation,
        baseVertexLocation, startInstanceLocation);
}

void VulkanCommandList::Dispatch(
    [[maybe_unused]] U32 groupCountX,
    [[maybe_unused]] U32 groupCountY,
    [[maybe_unused]] U32 groupCountZ)
{

}

void VulkanCommandList::DispatchRays(
    [[maybe_unused]] U32 width,
    [[maybe_unused]] U32 height,
    [[maybe_unused]] U32 depth)
{
}

void VulkanCommandList::TransitionResource(
    TextureHandle resource,
    ResourceState oldState,
    ResourceState newState)
{
    auto& texture = m_RHI->GetTexture(resource);
    
    VkImageMemoryBarrier2 outputBarrier {
        .sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2,
        .srcStageMask = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT,
        .srcAccessMask = 0,
        .dstStageMask = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT,
        .dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT,
        .oldLayout = ToVkImageLayout(oldState),
        .newLayout = ToVkImageLayout(newState),
        .image = texture.m_Image,
        .subresourceRange {.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT, .levelCount = 1, .layerCount = 1}
    };
    
    // TODO for now handle image
    // But overload the func signature later for bufferhandles
    VkDependencyInfo barrierDependencyInfo{
        .sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO,
        .imageMemoryBarrierCount = 1,
        .pImageMemoryBarriers = &outputBarrier
    };
    
    vkCmdPipelineBarrier2(m_CommandBuffer, &barrierDependencyInfo);
}



} // namespace gr::rhi
