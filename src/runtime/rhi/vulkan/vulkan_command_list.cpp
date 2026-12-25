#include <volk/volk.h>
#include "vulkan_command_list.h"

#include <algorithm>
#include <stdexcept>

#include "vulkan_rhi.h"
#include "vulkan_graphics_pipeline.h"
#include "util/vulkan_util.h"

namespace gr::rhi
{

namespace // helpers
{

void BeginCmdLabel(VkCommandBuffer cmdBuffer, const char* name, const vec4f& color = {1.0, 1.0, 1.0, 1.0})
{
// TODO guard to no-op if not in debug preset
// setup cmake cvar cache vars later
    VkDebugUtilsLabelEXT label{
        .sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_LABEL_EXT,
        .pLabelName = name,
        .color = { color.r, color.g, color.b, color.a }
    };
    
    vkCmdBeginDebugUtilsLabelEXT(cmdBuffer, &label);
}

void EndCmdLabel(VkCommandBuffer cmdBuffer)
{
    vkCmdEndDebugUtilsLabelEXT(cmdBuffer);
}

VkPipelineBindPoint ToVkPipelineBindPoint(gr::rhi::PipelineBindPoint bindPoint)
{
    switch (bindPoint)
    {
        case PipelineBindPoint::Graphics:
            return VK_PIPELINE_BIND_POINT_GRAPHICS;
        case PipelineBindPoint::Compute:
            return VK_PIPELINE_BIND_POINT_COMPUTE;
        default:
            throw std::runtime_error("Vulkan RHI: PipelineBindPoint not supported");
    }
}

} //namepace helpers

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

void VulkanCommandList::BeginRecording(const char* debugName)
{
    CheckVk(vkResetCommandBuffer(m_CommandBuffer, 0), "vkResetCommandBuffer");

    // Reset cached pipeline fields
    m_BoundGraphicsPipeline = GraphicsPipelineHandle{};
    m_BoundComputePipeline = ComputePipelineHandle{};

    VkCommandBufferBeginInfo info{};
    info.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    info.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    info.pInheritanceInfo = nullptr;

    CheckVk(vkBeginCommandBuffer(m_CommandBuffer, &info), "vkBeginCommandBuffer");
    BeginCmdLabel(m_CommandBuffer, debugName);
}

void VulkanCommandList::EndRecording()
{
    EndCmdLabel(m_CommandBuffer);
    CheckVk(vkEndCommandBuffer(m_CommandBuffer), "vkEndCommandBuffer");
}

void VulkanCommandList::BeginRenderPass(const RenderPassDesc& desc)
{
    // TODO reserve space for attachments and buffers in commandlist
    // and avoid dynamically allocating each time
    std::vector<VkRenderingAttachmentInfo> colorAttachmentInfos{};
    colorAttachmentInfos.reserve(desc.numColorAttachments);
    for (int i = 0; i < desc.numColorAttachments; ++i)
    {
        const auto& res = m_RHI->GetTexture(desc.colorAttachments[i]);
        
        VkRenderingAttachmentInfo colorAttachmentInfo{
            .sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO,
            .imageView = res.m_ImageView,
            .imageLayout = VK_IMAGE_LAYOUT_ATTACHMENT_OPTIMAL,
            .loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR,
            .storeOp = VK_ATTACHMENT_STORE_OP_STORE,
            .clearValue = {
                .color = {
                    .float32 = {
                        desc.clearColors[i][0],
                        desc.clearColors[i][1],
                        desc.clearColors[i][2],
                        desc.clearColors[i][3]
                    }
                }
            }
        };
        colorAttachmentInfos.emplace_back(colorAttachmentInfo);
    }

    VkRenderingAttachmentInfo depthAttachmentInfo{
        .sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO,
        .imageView = m_RHI->GetTexture(desc.depthAttachment).m_ImageView,
        .imageLayout = VK_IMAGE_LAYOUT_ATTACHMENT_OPTIMAL,
        .loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR,
        .storeOp = VK_ATTACHMENT_STORE_OP_DONT_CARE,
        .clearValue = {.depthStencil = {1.0f,  0}}
    };
    
    VkRenderingInfo renderingInfo{
        .sType = VK_STRUCTURE_TYPE_RENDERING_INFO,
        .renderArea{.extent{.width = desc.width, .height = desc.height}},
        .layerCount = 1,
        .colorAttachmentCount = static_cast<U32>(colorAttachmentInfos.size()),
        .pColorAttachments = colorAttachmentInfos.data(),
        .pDepthAttachment = &depthAttachmentInfo
    };
    
    vkCmdBeginRendering(m_CommandBuffer, &renderingInfo);
}

void VulkanCommandList::EndRenderPass()
{
    vkCmdEndRendering(m_CommandBuffer);
}

void VulkanCommandList::SetViewport(const ViewportDesc& desc)
{
    VkViewport viewport{
        .x = desc.x,
        .y = desc.y,
        .width = desc.width,
        .height = desc.height,
        .minDepth = desc.minDepth,
        .maxDepth = desc.maxDepth,
    };

    vkCmdSetViewport(m_CommandBuffer, 0, 1, &viewport);
}

void VulkanCommandList::SetScissor(const Rect2D& rect)
{
	VkRect2D scissor{
        .offset {
            .x = 0,
            .y = 0
        },
        .extent {
            .width = static_cast<U32>(rect.right - rect.left),
            .height = static_cast<U32>(rect.bottom - rect.top) // top-left is origin (0,0)
        }
    };
	vkCmdSetScissor(m_CommandBuffer, 0, 1, &scissor);
}

void VulkanCommandList::SetRenderTargets(
    [[maybe_unused]] U32 numViews,
    [[maybe_unused]] TextureHandle views[],
    [[maybe_unused]] TextureHandle depth)
{
    // TODO no equivalent in vk, so this should probably work the same as BeginRenderPass?
    // Maybe cache attachmentInfo from that and no-op this?
    // If not cached, then we'll have this call the BeginRenderPass
    
    // TODO disable as RHI layer uses it but we can opt to use one or the other
    //throw std::runtime_error("Vulkan RHI: setting render targets is not implemented yet");
}

void VulkanCommandList::SetVertexBuffers(U32 numViews, BufferHandle views[])
{
    VkBuffer buffers[numViews];
    VkDeviceSize offsets[numViews];
    // TODO gotta simplify this API on getting back the native api buffer resource
    for (int i = 0; i < numViews; ++i) {
        const auto* resource = static_cast<VulkanBufferResource*>(m_RHI->GetResource(views[i]));
        buffers[i] = resource->GetNativeBuffer();
        offsets[i] = 0;
    }
    
    vkCmdBindVertexBuffers2(m_CommandBuffer, 0, numViews, buffers, offsets, nullptr, nullptr);
}

void VulkanCommandList::SetIndexBuffer(BufferHandle indexBuffer)
{
    const auto resource = static_cast<VulkanBufferResource*>(m_RHI->GetResource(indexBuffer));
    
    // Convert GrFormat to VkIndexType and limit Index formats to just R16/R32
    VkIndexType indexType;
    switch (resource->m_Format)
    {
    case GrFormat::R16_UINT:
        indexType = VK_INDEX_TYPE_UINT16;
        break;
    case GrFormat::R32_UINT:
        indexType = VK_INDEX_TYPE_UINT32;
        break;
    default:
        throw std::runtime_error("Vulkan: index buffer format must be R16_UINT or R32_UINT");
    }

    vkCmdBindIndexBuffer(m_CommandBuffer, resource->GetNativeBuffer(), 0, indexType);
    // TODO V2 throws error, some param invalid? Revisit after finishing vk buffer impl
    //vkCmdBindIndexBuffer2(m_CommandBuffer, resource->GetNativeBuffer(), 0 /*offset*/, resource->GetSize(), indexType);
}

void VulkanCommandList::SetPipeline(GraphicsPipelineHandle handle)
{
    const auto& pipeline = m_RHI->GetPipeline(handle);
    vkCmdBindPipeline(m_CommandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline.GetNativePipeline());
    m_BoundGraphicsPipeline = handle;
}

void VulkanCommandList::SetPipeline([[maybe_unused]] ComputePipelineHandle handle)
{
    throw std::runtime_error("Vulkan RHI: compute pipelines are not implemented yet");
}

VulkanCommandList::BoundPipelineState VulkanCommandList::GetBoundPipelineLayout(PipelineBindPoint bindPoint)
{
    BoundPipelineState state{};
    state.stageFlags = VK_SHADER_STAGE_ALL_GRAPHICS;
    if (bindPoint == PipelineBindPoint::Graphics)
    {
        if (m_BoundGraphicsPipeline == GraphicsPipelineHandle{})
            throw std::runtime_error("Vulkan RHI: set a graphics pipeline before root constants");
        state.graphicsPipeline = &m_RHI->GetPipeline(m_BoundGraphicsPipeline);
        state.layout = state.graphicsPipeline->GetPipelineLayout();
    }
    else
    {
        if (m_BoundComputePipeline == ComputePipelineHandle{})
            throw std::runtime_error("Vulkan RHI: set a compute pipeline before root constants");
        state.computePipeline = &m_RHI->GetPipeline(m_BoundComputePipeline);
        state.layout = state.computePipeline->GetPipelineLayout();
        state.stageFlags = VK_SHADER_STAGE_COMPUTE_BIT;
    }
    return state;
}

void VulkanCommandList::SetRootConstants(PipelineBindPoint point,
                                         void* data,
                                         size_t numBytes,
                                         U32 bindIndex,
                                         U32 offset)
{
    if (!data || numBytes == 0)
        throw std::runtime_error("Vulkan RHI: root constants require non-empty data");

    constexpr U32 maxRootConstantBytes = 128; // Vulkan guarantees at least 128 push-constant bytes.
    if (numBytes > maxRootConstantBytes)
        throw std::runtime_error("Vulkan RHI: root constants exceed the 128-byte push-constant range");

    const BoundPipelineState boundPipeline = GetBoundPipelineLayout(point);

    // TODO gotta update slang for push constants
    vkCmdPushConstants(m_CommandBuffer,
                       boundPipeline.layout,
                       boundPipeline.stageFlags,
                       offset,
                       static_cast<U32>(numBytes),
                       data);
}

void VulkanCommandList::SetDescriptorTable(PipelineBindPoint point,
                                           [[maybe_unused]] BufferHandle bufferHandle,
                                           [[maybe_unused]] U32 bindIndex)
{
    throw std::runtime_error("Vulkan: pass a DescriptorSetHandle to SetDescriptorTable");
}

void VulkanCommandList::SetDescriptorTable(
    PipelineBindPoint point,
    DescriptorSetHandle descriptorSetHandle,
    U32 setIndex)
{
    const BoundPipelineState boundPipeline = GetBoundPipelineLayout(point);
    const VkDescriptorSet descriptorSet = m_RHI->GetNativeDescriptorSet(descriptorSetHandle);
    vkCmdBindDescriptorSets(
        m_CommandBuffer,
        ToVkPipelineBindPoint(point),
        boundPipeline.layout,
        setIndex,
        1,
        &descriptorSet,
        0,
        nullptr);
}

DescriptorSetHandle VulkanCommandList::CreateDescriptorSet(const DescriptorSetInstanceDesc& desc)
{
    const auto& pipeline = m_RHI->GetPipeline(desc.pipeline);
    const auto& rhiLayout = pipeline.GetRhiPipelineLayout();
    // Check that pipeline's descriptor set layout has the desired set index
    const auto setDesc = std::find_if(rhiLayout.descriptorSets.begin(), rhiLayout.descriptorSets.end(),
        [&desc](const DescriptorSetLayoutDesc& layout) { return layout.set == desc.setIndex; });
    if (setDesc == rhiLayout.descriptorSets.end())
        throw std::runtime_error("Vulkan: descriptor set index is absent from the pipeline layout");

    return m_RHI->CreateDescriptorSet(
        pipeline.GetDescriptorSetLayout(desc.setIndex), *setDesc, desc.writes);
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
    throw std::runtime_error("Vulkan RHI: compute dispatch is not implemented yet");
}

void VulkanCommandList::DispatchRays(
    [[maybe_unused]] U32 width,
    [[maybe_unused]] U32 height,
    [[maybe_unused]] U32 depth)
{
    throw std::runtime_error("Vulkan RHI: ray tracing dispatch is not implemented yet");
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
