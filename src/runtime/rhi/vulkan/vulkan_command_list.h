#pragma once

#include <vulkan/vulkan.h>

#include "rhi/interface/command_list.h"

namespace gr::rhi
{

class Vulkan_RHI;
class VulkanGraphicsPipeline;
class VulkanComputePipeline;

class VulkanCommandList final : public ICommandList
{
public:
    VulkanCommandList(Vulkan_RHI& rhi, CommandListType type);
    ~VulkanCommandList() override;

    VulkanCommandList(const VulkanCommandList&) = delete;
    VulkanCommandList& operator=(const VulkanCommandList&) = delete;

    [[nodiscard]] VkCommandBuffer GetRawCommandBuffer() const { return m_CommandBuffer; }

    void BeginRecording(const char* debugName) override;
    void EndRecording() override;

    void BeginRenderPass(const RenderPassDesc& desc) override;
    void EndRenderPass() override;

    void SetViewport(const ViewportDesc& desc) override;
    void SetScissor(const Rect2D& rect) override;
    void SetRenderTargets(
        U32 numViews,
        TextureHandle views[],
        TextureHandle depth) override;

    void SetVertexBuffers(U32 numViews, BufferHandle views[]) override;
    void SetIndexBuffer(BufferHandle indexBuffer) override;
    void SetPipeline(GraphicsPipelineHandle handle) override;
    void SetPipeline(ComputePipelineHandle handle) override;
    void SetRootConstants(
        PipelineBindPoint point,
        void* data,
        size_t numBytes,
        U32 bindIndex,
        U32 offset) override;
    // TODO later remove, but keep since D3D12RHI is using it atm
    void SetDescriptorTable(
        PipelineBindPoint point,
        BufferHandle bufferHandle,
        U32 bindIndex) override;
    void SetDescriptorTable(
        PipelineBindPoint point,
        DescriptorSetHandle descriptorSetHandle,
        U32 setIndex) override;
    [[nodiscard]] DescriptorSetHandle CreateDescriptorSet(const DescriptorSetInstanceDesc& desc) override;

    void ClearColor(TextureHandle resource, const vec4f& color) override;
    void ClearDepth(TextureHandle resource, float clearDepth) override;
    void DrawIndexedInstanced(
        U32 indexCount,
        U32 instanceCount,
        U32 startIndexLocation,
        int baseVertexLocation,
        U32 startInstanceLocation) override;

    void Dispatch(U32 groupCountX, U32 groupCountY, U32 groupCountZ) override;
    void DispatchRays(U32 width, U32 height, U32 depth) override;

    void TransitionResource(
        TextureHandle resource,
        ResourceState oldState,
        ResourceState newState) override;

private:
    struct BoundPipelineState
    {
        VkPipelineLayout layout = VK_NULL_HANDLE;
        VkShaderStageFlags stageFlags = 0;
        VulkanGraphicsPipeline* graphicsPipeline = nullptr;
        VulkanComputePipeline* computePipeline = nullptr;
    };

    [[nodiscard]] BoundPipelineState GetBoundPipelineLayout(PipelineBindPoint bindPoint);

private:
    Vulkan_RHI* m_RHI = nullptr;
    CommandListType m_Type = CommandListType::GRAPHICS;
    VkCommandBuffer m_CommandBuffer = VK_NULL_HANDLE;
    GraphicsPipelineHandle m_BoundGraphicsPipeline{};
    ComputePipelineHandle m_BoundComputePipeline{};
};

} // namespace gr::rhi
