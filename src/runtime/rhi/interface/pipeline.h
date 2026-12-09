#pragma once

#include <variant>
#include <vector>
#include "rhi/rasterizer_state.h"
#include "rhi/resource.h"
#if defined(GRAFFITICA_HAS_SLANG)
#include <slang/slang-gfx.h>
#endif
//#include <wrl.h>

namespace gr::rhi
{

// Note: Reminder to not change to being enum class
// so that it implicitly converts to U32 without casting
enum ShaderStageFlagBits : U32
{
    VERTEX_BIT = BIT(0),
    HULL_BIT = BIT(1),
    DOMAIN_BIT = BIT(2),
    GEOMETRY_BIT = BIT(3),
    PIXEL_BIT = BIT(4),
    COMPUTE_BIT = BIT(5),
    ALL_GRAPHICS = 0x0000001F,
    ALL = 0x7FFFFFFF,
    //RAYGEN_BIT = 0x00000100,
    //ANY_HIT_BIT = 0x00000200,
    //CLOSEST_HIT_BIT = 0x00000400,
    //MISS_BIT = 0x00000800,
    //INTERSECTION_BIT = 0x00001000,
    //CALLABLE_BIT = 0x00002000,
    AMPLIFICATION_BIT = BIT(6), //0x00000040,
    MESH_BIT = BIT(7), //0x00000080,
};

struct RHIShader
{
    RHIShader() = default;
#if defined(GRAFFITICA_HAS_SLANG)
    RHIShader(slang::IBlob* blob, ShaderStageFlagBits _stageFlags)
      : pShaderByteCode(blob->getBufferPointer()), byteCodeLength(blob->getBufferSize()), stageFlags(_stageFlags)
    {}
#endif
    RHIShader(void* pInShaderByteCode, U32 inByteCodeLength, ShaderStageFlagBits _stageFlags)
      : pShaderByteCode(pInShaderByteCode), byteCodeLength(inByteCodeLength), stageFlags(_stageFlags)
    {}

    U32 byteCodeLength = 0;
    const void* pShaderByteCode = nullptr;
    ShaderStageFlagBits stageFlags;
    // On CPU RHI, this will be fn pointer to shader functions
    uintptr_t pShaderFn = 0;
};


struct DescriptorSetBinding
{
    U32 binding;
    DescriptorResourceType descriptorType;
    U32 descriptorCount;
    ShaderStageFlagBits stageFlags;
};

struct DescriptorSetLayoutDesc
{
    U32 set;
    std::vector<DescriptorSetBinding> bindings;
};

struct RHIRootSignature
{
    //RHIRootSignature(const std::vector<DescriptorSetBinding>& descriptorSetBindings)
    //{
    //}

private:
    void* pNativeRootSig;
};

struct PipelineLayout
{
    std::vector<DescriptorSetLayoutDesc> descriptorSets;
};

//=========================================================
// DescriptorSet-related Structs
struct BufferDescriptorDesc
{
    BufferHandle buffer;
    U64 offset = 0;
    U64 range = 0; // zero means the full buffer range
};

struct ImageDescriptorDesc
{
    TextureHandle texture;
};

// Separate Sampler from ImageDescriptor to better match d3d12 workflow
struct SamplerDescriptorDesc
{
    SamplerDesc samplerDesc;
};

using DescriptorResourceVariant = std::variant<BufferDescriptorDesc, ImageDescriptorDesc, SamplerDescriptorDesc>;

struct DescriptorWriteDesc
{
    U32 binding;
    U32 arrayElement = 0;
    DescriptorResourceVariant resource;
};
//=========================================================

enum class PipelineBindPoint
{
    Graphics = 0,
    Compute,
};

// TODO
// Just for VK pipelines - dynamicRenderingInfo needs attachment context
// Would also need to specify viewmask later
struct AttachmentState
{
    U32 colorAttachmentCount {0};
    std::vector<GrFormat> colorFormats;
    GrFormat depthFormat;
    GrFormat stencilFormat;
};

struct GraphicsPipelineDesc
{
    PrimitiveTopology topology = PrimitiveTopology::TriangleList;
    RasterizerState rasterizerState;
    DepthStencilState depthStencilState;
    AttachmentState attachmentState;
    PipelineLayout pipelineLayout;
    std::vector<InputLayoutState> inputLayoutStates;
    SamplerDesc* pSamplerDesc;
    RHIShader VS;
    RHIShader PS;
};

struct ComputePipelineDesc
{
    
    RHIShader CS;
};

struct GraphicsPipelineHandleTag;
struct ComputePipelineHandleTag;
using GraphicsPipelineHandle = RHIHandle<GraphicsPipelineHandleTag>;
using ComputePipelineHandle = RHIHandle<ComputePipelineHandleTag>;

struct DescriptorSetInstanceDesc
{
    GraphicsPipelineHandle pipeline;
    U32 setIndex;
    std::vector<DescriptorWriteDesc> writes;
};

struct RHIGraphicsPipeline
{
    //RHIGraphicsPipeline(void* pNativePipeline) : pNativePipeline(pNativePipeline) {}
//private:
    void* pNativePipeline;
    //friend RHIGraphicsPipelineHandle CreateGraphicsPipeline_CPU(const GraphicsPipelineDesc& desc);
};


struct RHIComputePipeline
{
    void* pNativePipeline;
};

using RHIGraphicsPipelineHandle = RHIGraphicsPipeline*;
using RHIComputePipelineHandle  = RHIComputePipeline*;

} // namespace gr::rhi
