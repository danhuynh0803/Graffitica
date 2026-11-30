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

    CheckVk(vkAllocateCommandBuffers(rhi.GetDevice(), &ci, &m_CommandBuffer));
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

void VulkanCommandList::BeginRenderPass(const RenderPassDesc&)
{
    VkRenderPassBeginInfo rpInfo{};

    //CheckVk(vkCmdBeginRenderPass2(m_CommandBuffer, <#const VkRenderPassBeginInfo *pRenderPassBegin#>, <#const VkSubpassBeginInfo *pSubpassBeginInfo#>))
}

void VulkanCommandList::EndRenderPass()
{
}

void VulkanCommandList::SetViewport(const ViewportDesc&)
{
}

void VulkanCommandList::SetScissor(const Rect2D&)
{
}

void VulkanCommandList::SetRenderTargets(U32, TextureHandle[], TextureHandle)
{
}

void VulkanCommandList::SetVertexBuffers(U32, BufferHandle[])
{
}

void VulkanCommandList::SetIndexBuffer(BufferHandle)
{
}

void VulkanCommandList::SetPipeline(GraphicsPipelineHandle)
{
}

void VulkanCommandList::SetPipeline(ComputePipelineHandle)
{
}

void VulkanCommandList::SetRootConstants(PipelineBindPoint, void*, size_t, U32, U32)
{
}

void VulkanCommandList::SetDescriptorTable(PipelineBindPoint, BufferHandle, U32)
{
}

void VulkanCommandList::ClearColor(TextureHandle handle, const vec4f& color)
{
    auto& image = m_RHI->GetTexture(handle);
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

void VulkanCommandList::ClearDepth(TextureHandle handle, float depth)
{
    auto& image = m_RHI->GetTexture(handle);
    VkImageSubresourceRange range{
        .aspectMask = VK_IMAGE_ASPECT_DEPTH_BIT, //| VK_IMAGE_ASPECT_STENCIL_BIT,
        .baseMipLevel = 0,
        .levelCount = 1,
        .baseArrayLayer = 0,
        .layerCount = 1
    };
    
    VkClearDepthStencilValue clear{
        .depth = depth,
        .stencil = 0 // TODO convert ClearDepth to ClearDepthStencil later
    };

    vkCmdClearDepthStencilImage(m_CommandBuffer, image.m_Image, image.m_CurrentLayout, &clear, 1, &range);
}

void VulkanCommandList::DrawIndexedInstanced(U32, U32, U32, int, U32)
{
}

void VulkanCommandList::Dispatch(U32, U32, U32)
{
}

void VulkanCommandList::DispatchRays(U32, U32, U32)
{
}

void VulkanCommandList::TransitionResource(TextureHandle handle, ResourceState oldState, ResourceState newState)
{
    auto& resource = m_RHI->GetTexture(handle);
    
    VkImageMemoryBarrier2 outputBarrier {
        .sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2,
        .srcStageMask = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT,
        .srcAccessMask = 0,
        .dstStageMask = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT,
        .dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT,
        .oldLayout = ToVkImageLayout(oldState),
        .newLayout = ToVkImageLayout(newState),
        .image = resource.m_Image,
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
