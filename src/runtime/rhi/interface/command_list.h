#pragma once

#include "util/math/vector.h"
#include "core/types.h"
#include "rhi/resource.h"
#include "rhi/interface/pipeline.h"
#include <memory>
#include <stdexcept>

namespace gr::rhi
{

enum class CommandListType : U8
{
    GRAPHICS = 0,
    BUNDLE, // Inherits all GPU state
    COMPUTE,
    COPY
};

class RHITextureResource;

class ICommandList
{
public:
    virtual ~ICommandList() = default;

    virtual void BeginRecording(const char* debugName = "Unnamed") = 0;
    virtual void EndRecording() = 0;

    virtual void BeginRenderPass(const RenderPassDesc& desc) = 0;
    virtual void EndRenderPass() = 0;

    virtual void SetViewport(const ViewportDesc& desc) = 0;
    virtual void SetScissor(const Rect2D& rect) = 0;
    virtual void SetRenderTargets(
        U32 numViews,
        TextureHandle views[],
        TextureHandle depth) = 0;

    virtual void SetVertexBuffers(U32 numViews, BufferHandle views[]) = 0;
    virtual void SetIndexBuffer(BufferHandle indexBuffer) = 0;
    virtual void SetPipeline(GraphicsPipelineHandle handle) = 0;
    virtual void SetPipeline(ComputePipelineHandle handle) = 0;
    // Size and offset are in bytes.
    virtual void SetRootConstants(
        PipelineBindPoint point,
        void* data,
        size_t numBytes,
        U32 bindIndex,
        U32 offset) = 0;
    virtual void SetDescriptorTable(
        PipelineBindPoint point,
        BufferHandle bufferHandle,
        U32 bindIndex) = 0;
    virtual void SetDescriptorTable(
        PipelineBindPoint point,
        DescriptorSetHandle descriptorSetHandle,
        U32 setIndex)
    {
        (void)point;
        (void)descriptorSetHandle;
        (void)setIndex;
        //throw std::runtime_error("Descriptor set binding is not supported by this RHI backend");
    }
    virtual DescriptorSetHandle CreateDescriptorSet(const DescriptorSetInstanceDesc& desc)
    {
        (void)desc;
        //throw std::runtime_error("Descriptor set creation is not supported by this RHI backend");
    }

    virtual void ClearColor(TextureHandle resource, const vec4f& color) = 0;
    virtual void ClearDepth(TextureHandle resource, float clearDepth) = 0;
    virtual void DrawIndexedInstanced(
        U32 indexCount,
        U32 instanceCount,
        U32 startIndexLocation,
        int baseVertexLocation,
        U32 startInstanceLocation) = 0;

    virtual void Dispatch(U32 groupCountX, U32 groupCountY, U32 groupCountZ) = 0;
    virtual void DispatchRays(U32 width, U32 height, U32 depth) = 0;

    virtual void TransitionResource(
        TextureHandle resource,
        ResourceState oldState,
        ResourceState newState) = 0;
};

struct RHICommandList
{
    // contains the real backend commandlist/commandbuffer object,
    // e.g. ID3D12GraphicsCommandList for D3D12, VkCommandBuffer for Vulkan, or a custom CPU command list implementation
    std::unique_ptr<ICommandList> pNativeCmdList;
    ICommandList* operator->() { return pNativeCmdList.get(); }
    const ICommandList* operator->() const { return pNativeCmdList.get(); }
};

} // namespace gr::rhi
