#include <iostream>
#include <memory>
#include <random>
#include <numbers>
#include <functional>
#include <SDL3/SDL.h>

#include "rhi/resource.h"
#include "rhi/rasterizer_state.h"
#include "rhi/formats.h"
#include "rhi/interface/framebuffer.h"
#include "rhi/interface/graphics_rhi.h"
#include "rhi/shader.h"
#include "rhi/command_buffer.h"
#include "rhi/interface/graphics_context.h"
#include "rhi/interface/pipeline.h"

#include "renderer/camera.h"
#include "renderer/camera_controller.h"
#include "renderer/renderer.h"
#include "renderer/mesh.h"
#include "editor_layer.h"
#include "developer/profiler/profiler.h"

#include "rhi/interface/command_list.h"
#include "rhi/interface/rhi.h"
#include "modules/ShaderCompilerModule.h"
#include "util/image_util.h"
#include "renderer/render_graph_builder.h"

#include "scene/ecs/ecs.h"

namespace gr
{

namespace
{
    rhi::IGraphicsContext* pGfxContext = nullptr;
    rhi::ISwapchain* pSwapchain = nullptr;

    const std::string MODEL_PATH("../../assets/gltf/2.0/");
    std::unique_ptr<Mesh> pBoxModel;
    std::unique_ptr<Mesh> pModel1;

    gr::Camera gCamera({ 0,0,5 }, { 0,0,0 });
    CameraController gCameraController(&gCamera);
    ShaderCompilerModule gShaderCompilerModule {};

    rhi::RHIContext* pRHI;
    std::vector<rhi::RHICommandList> gFrameCommandLists;
    TextureHandle gDepthBufferHndl;
    BufferHandle positionVB;
    BufferHandle colorVB;
    BufferHandle normalVB;
    BufferHandle texcoordVB;

    BufferHandle gIndexBuffer;
    BufferHandle gCameraConstantBuffer;
    rhi::GraphicsPipelineHandle gPipelineHandle;
    DescriptorSetHandle gCameraDescriptorSet, gTextureDescriptorSet;
    RHIBufferResource* pCameraConstantBuffer;

    std::unique_ptr<RenderGraphBuilder> pRenderGraphBuilder;

    struct alignas(256) CameraData
    {
        mat44 view;
        mat44 projection;
        mat44 viewProjection;
    } gCameraData;

    std::unique_ptr<EntityRegistry> pRegistry;
}

namespace Debug
{
    std::vector<vec3f> positions =
    {
        { -0.5f,  0.5f, 0.5f },
        { -0.5f, -0.5f, 0.5f },
        {  0.5f, -0.5f, 0.5f },
        {  0.5f,  0.5f, 0.5f },
    };

    std::vector<vec4f> colors =
    {
        { 1.f, 0.f, 0.f, 1.f },
        { 0.f, 1.f, 0.f, 1.f },
        { 0.f, 0.f, 1.f, 1.f },
        { 0.f, 1.f, 1.f, 1.f },
    };

    std::vector<vec3f> normals =
    {
        { 0.0f, 0.0f, 1.0f },
        { 0.0f, 0.0f, 1.0f },
        { 0.0f, 0.0f, 1.0f },
        { 0.0f, 0.0f, 1.0f },
    };

    std::vector<vec2f> texCoords =
    {
        { 0.0f, 0.0f },
        { 0.0f, 1.0f },
        { 1.0f, 1.0f },
        { 1.0f, 0.0f },
    };

    std::vector<U16> indices =
    {
        0, 1, 2,
        0, 2, 3,
    };

    template <typename TVector>
    BufferDesc CreateBufferDescFromVector(const std::vector<TVector>& vec, BufferResourceType eType)
    {
        return BufferDesc{
            .sizeInBytes = sizeof(vec[0]) * vec.size(),
            .strideInBytes = sizeof(vec[0]),
            .usageFlags = 0,
            .dataSrc = (void*)vec.data(),
            .eResourceType = eType
        };
    }

    BufferDesc indexDesc{
        .sizeInBytes = sizeof(indices[0]) * indices.size(),
        .strideInBytes = sizeof(indices[0]),
        .usageFlags = 0, // TODO
        .dataSrc = (void*)indices.data(),
        .eResourceType = BufferResourceType::IndexBuffer,
        .eFormat = rhi::GrFormat::R16_UINT
    };

    BufferDesc positionDesc = CreateBufferDescFromVector<vec3f>(positions, BufferResourceType::VertexBuffer);
    BufferDesc colorDesc = CreateBufferDescFromVector<vec4f>(colors, BufferResourceType::VertexBuffer);
    BufferDesc normalDesc = CreateBufferDescFromVector<vec3f>(normals, BufferResourceType::VertexBuffer);
    BufferDesc texcoordDesc = CreateBufferDescFromVector<vec2f>(texCoords, BufferResourceType::VertexBuffer);

    BufferHandle positionVB, colorVB, normalVB, texcoordVB, indexBuffer;

    constexpr std::vector<U8> GenerateDebugTextureData(U32 width, U32 height, U32 formatSize)
    {
        const U32 rowPitch = width * formatSize;
        const U32 cellPitch = rowPitch >> 3;
        const U32 cellHeight = width >> 3;
        const U32 textureSize = rowPitch * height;

        std::vector<U8> data(textureSize);
        U8* pData = &data[0];

        for (U32 n = 0; n < textureSize; n += formatSize)
        {
            U32 x = n % rowPitch;
            U32 y = n / rowPitch;
            U32 i = x / cellPitch;
            U32 j = y / cellHeight;

            if (i % 2 == j % 2)
            {
                pData[n] = 0x00;        // R
                pData[n + 1] = 0x00;    // G
                pData[n + 2] = 0x00;    // B
                pData[n + 3] = 0xff;    // A
            }
            else
            {
                pData[n] = 0xff;        // R
                pData[n + 1] = 0xff;    // G
                pData[n + 2] = 0xff;    // B
                pData[n + 3] = 0xff;    // A
            }
        }

        return data;
    }
}

EditorLayer::EditorLayer(const std::string& name)
    : m_Name(name), Layer("Editor", gr::LayerFlags::DEFAULT)
{
    GR_TRACE_START(SYS_GAME);

    // TODO - wrap into a random utility system later
    std::random_device rd;
    std::mt19937 gen(rd());
    std::uniform_real_distribution<float> dis(0.0f, 1.0f);

    pGfxContext = rhi::IGraphicsContext::GetInstance();
    pSwapchain = pGfxContext->GetSwapchain();
    
    pRHI = pGfxContext->GetRHIContext();
    const U32 frameCount = pSwapchain->GetFrameCount();
    gFrameCommandLists.reserve(frameCount);
    for (U32 frame = 0; frame < frameCount; ++frame)
        gFrameCommandLists.push_back(pRHI->CreateCommandList(rhi::CommandListType::GRAPHICS));

    pBoxModel = std::make_unique<Mesh>(MODEL_PATH + "BoxTextured/glTF/BoxTextured.gltf");
    pModel1 = std::make_unique<Mesh>(MODEL_PATH + "DamagedHelmet/glTF/DamagedHelmet.gltf");

    // Debug quad
    Debug::positionVB = pRHI->CreateBuffer(Debug::positionDesc);
    Debug::colorVB = pRHI->CreateBuffer(Debug::colorDesc);
    Debug::normalVB = pRHI->CreateBuffer(Debug::normalDesc);
    Debug::texcoordVB = pRHI->CreateBuffer(Debug::texcoordDesc);
    Debug::indexBuffer = pRHI->CreateBuffer(Debug::indexDesc);


    BufferDesc cbufferDesc{
        .sizeInBytes = sizeof(CameraData),
        .strideInBytes = 0,
        .usageFlags = 0, // TODO
        .dataSrc = nullptr,
        .eResourceType = BufferResourceType::ConstantBuffer,
        // TODO some params are unused for constant buffers, but the struct is shared with other buffer types,
        // so maybe split to specialized BufferDesc for each type later, but for now just leave the unused params as is
        //.eFormat = rhi::GrFormat::R16_UINT 
    };
    // TODO return the buffer reference instead of handle, so that the user can call SetData on it directly
    // to redesign what we can do with the RHIBufferResource later
    gCameraConstantBuffer = pRHI->CreateBuffer(cbufferDesc);
    pCameraConstantBuffer = pRHI->GetResource(gCameraConstantBuffer);

    TextureDesc depthDesc {
        .width = pSwapchain->GetWidth(),
        .height = pSwapchain->GetHeight(),
        .eFormat = rhi::GrFormat::D32_SFLOAT,
        .eResourceType = DescriptorResourceType::DepthStencil
    };
    gDepthBufferHndl = pRHI->CreateTexture(depthDesc);

    // TODO handled by material
    ImageData imageData("../../assets/uv-checker-map.png");
    TextureDesc checkerTexDesc{
        .width = (U32)imageData.width,
        .height = (U32)imageData.height,
        .eFormat = rhi::GrFormat::R8G8B8A8_UNORM,
        .eResourceType = DescriptorResourceType::ShaderResource
    };
    checkerTexDesc.pSamplerDesc = nullptr;
    //auto debugTextureDataVec = Debug::GenerateDebugTextureData(checkerTexDesc.width, checkerTexDesc.height, FormatToByteSize(rhi::GrFormat::R8G8B8A8_UNORM));
    checkerTexDesc.pDataSrc = imageData.pData;
    TextureHandle checkerTexture = pRHI->CreateTexture(checkerTexDesc);


    // Pipeline creation
#if defined(GRAFFITICA_HAS_SLANG)
    const char* executableDir = SDL_GetBasePath();
    if (!executableDir)
        throw std::runtime_error(std::string("Unable to find executable directory for shaders: ") + SDL_GetError());
    const std::string shaderDir = std::string(executableDir) + "shaders/";
    // TODO slang cpu compilation only supports compute
    // maybe look into spirv cross and reflections later to get a true VS/PS shader-style code workflow to work on CPU rhi?
    ShaderOutputs vsOut = (pGfxContext->GetRHIBackend() != RHI_BACKEND::CPU)
        ? gShaderCompilerModule.CompileSlangToBlob(pGfxContext->GetRHIBackend(), (shaderDir + "default.slang").c_str(), "VSMain")
        : gShaderCompilerModule.CompileSlangToBlob(pGfxContext->GetRHIBackend(), (shaderDir + "default.slang").c_str(), "cpu_VSMain");
    
    ShaderOutputs psOut = (pGfxContext->GetRHIBackend() != RHI_BACKEND::CPU)
        ? gShaderCompilerModule.CompileSlangToBlob(pGfxContext->GetRHIBackend(), (shaderDir + "default.slang").c_str(), "PSMain")
        : gShaderCompilerModule.CompileSlangToBlob(pGfxContext->GetRHIBackend(), (shaderDir + "default.slang").c_str(), "cpu_PSMain");
#endif

    rhi::GraphicsPipelineDesc pipelineDesc{};
#if defined(GRAFFITICA_HAS_SLANG)
    pipelineDesc.VS = rhi::RHIShader(vsOut.blob.get(), rhi::ShaderStageFlagBits::VERTEX_BIT);
    pipelineDesc.PS = rhi::RHIShader(psOut.blob.get(), rhi::ShaderStageFlagBits::PIXEL_BIT);
#endif

    // TODO
    // Testing cpu-rasterization path by hard-coding the vertex/pixel ops
    // This will be replaced by slang after getting cpu-rhi back to original functionality
    using pfnVS = rhi::Varyings(*)(const VertexAttributes&);
    pfnVS vs = [](const VertexAttributes& inAttr) -> rhi::Varyings
    {
        rhi::Varyings v2f{};
        v2f.position = vec4f(inAttr.aPos, 1.0f);
        v2f.color = inAttr.aColor;
        v2f.texcoord = inAttr.aTexCoord;
        //v2f.normal = transpose(inverse(M)) * vec4f(attribs.aNormal, 0.0f);
        return v2f;
    };
    pipelineDesc.VS.pShaderFn = reinterpret_cast<uintptr_t>(vs);

    using pfnPS = vec4f(*)(const rhi::Varyings&);
    pfnPS ps = []([[maybe_unused]] const rhi::Varyings& inVarying) -> vec4f
    {
        //vec3f lightDir = vec3f(0, 3, 5);
        //float intensity = std::max(0.0f, dot(vec3f(input.normal.xyz()), lightDir));
        //return input.normal;
        //return vec4f(input.texcoord, 0.0f, 1.0f);
        return vec4f(1.0, 0.0f, 1.0f, 1.0f);
        //return inVarying.color;
    };
    pipelineDesc.PS.pShaderFn = reinterpret_cast<uintptr_t>(ps);
    
    // TODO simplify the input layout state fields
    rhi::InputLayoutState position{
        .eInputType = rhi::InputType::POSITION,
        .semanticIndex = 0,
        .format = rhi::GrFormat::R32G32B32_SFLOAT,
        .inputSlot = 0,
        .alignedByteOffset = 0, //offsetof(Vertex, position),
        .inputSlotClass = rhi::InputClass::PER_VERTEX,
        .instanceDataStepRate = 0
    };

    rhi::InputLayoutState normal{
        .eInputType = rhi::InputType::NORMAL,
        .semanticIndex = 0,
        .format = rhi::GrFormat::R32G32B32_SFLOAT,
        .inputSlot = 1,
        .alignedByteOffset = 0, //offsetof(Vertex, normal),
        .inputSlotClass = rhi::InputClass::PER_VERTEX,
        .instanceDataStepRate = 0
    };

    rhi::InputLayoutState uv{
        .eInputType = rhi::InputType::TEXCOORD,
        .semanticIndex = 0,
        .format = rhi::GrFormat::R32G32_SFLOAT,
        .inputSlot = 2,
        .alignedByteOffset = 0, //offsetof(Vertex, uv),
        .inputSlotClass = rhi::InputClass::PER_VERTEX,
        .instanceDataStepRate = 0
    };

    // Use default linear,repeat sampler
    rhi::SamplerDesc samplerDesc {};
    pipelineDesc.pSamplerDesc = &samplerDesc;

    pipelineDesc.inputLayoutStates = { position, normal, uv };

    // TODO test layout later when textures and cbs are added
    // would prefer to get vk rhi up first to test before the
    // design incurs more tech debt somewhere
    //std::vector<rhi::DescriptorSetBinding> setBindings(3);
    // camera CBV
    rhi::DescriptorSetBinding cameraCBV = rhi::DescriptorSetBinding{
        .binding = 0,
        .descriptorType=DescriptorResourceType::ConstantBuffer,
        .descriptorCount = 1,
        .stageFlags=rhi::ShaderStageFlagBits::ALL_GRAPHICS
    };
    // Bindless SRV/Texture heap
    rhi::DescriptorSetBinding textureSRV = rhi::DescriptorSetBinding{
        .binding = 0,
        .descriptorType = DescriptorResourceType::ShaderResource,
        .descriptorCount = 1,
        .stageFlags = rhi::ShaderStageFlagBits::PIXEL_BIT
    };
    // Linear sampler
    rhi::DescriptorSetBinding sampler = rhi::DescriptorSetBinding{
        .binding = 1,
        .descriptorType = DescriptorResourceType::Sampler,
        .descriptorCount = 1,
        .stageFlags = rhi::ShaderStageFlagBits::PIXEL_BIT
    };
    
    rhi::PipelineLayout pipelineLayout {
        .descriptorSets = {
            { .set = 0, .bindings = { cameraCBV } },
            { .set = 1, .bindings = {textureSRV, sampler}}
        }
    };
    
    rhi::DepthStencilState dsState {};
    dsState.depthEnable = true;
    dsState.depthFunc = rhi::GrComparisonFunc::LESS;
    dsState.depthWriteMask = rhi::GrDepthWriteMask::WriteAll;
    pipelineDesc.depthStencilState = dsState;

    pipelineDesc.pipelineLayout = pipelineLayout;

    rhi::AttachmentState attachmentState {
        .colorAttachmentCount = 1,
        .colorFormats = { pSwapchain->GetSurfaceFormat() },//::GrFormat::B8G8R8A8_UNORM },
        .depthFormat = rhi::GrFormat::D32_SFLOAT,
        .stencilFormat = rhi::GrFormat::UNDEFINED
    };
    pipelineDesc.attachmentState = attachmentState;
    
    gPipelineHandle = pRHI->CreateGraphicsPipeline(pipelineDesc);

    const rhi::DescriptorSetInstanceDesc cameraSetDesc{
        .pipeline = gPipelineHandle,
        .setIndex = 0,
        .writes = {
            {
                .binding = 0,
                .arrayElement = 0,
                .resource = rhi::BufferDescriptorDesc{
                    .buffer = gCameraConstantBuffer,
                    .offset = 0,
                    .range = sizeof(CameraData)
                }
            }
        }
    };
    gCameraDescriptorSet = gFrameCommandLists.front()->CreateDescriptorSet(cameraSetDesc);

    const rhi::DescriptorSetInstanceDesc textureSetDesc{
        .pipeline = gPipelineHandle,
        .setIndex = 1,
        .writes = {
            {
                .binding = 0,
                .arrayElement = 0,
                .resource = rhi::ImageDescriptorDesc{
                    .texture = checkerTexture,
                }
            },
            {
                .binding = 1,
                .arrayElement = 0,
                .resource = rhi::SamplerDescriptorDesc{
                    .samplerDesc = rhi::SamplerDesc{} // default linear
                }
            }
        }
    };
    gTextureDescriptorSet = gFrameCommandLists.front()->CreateDescriptorSet(textureSetDesc);

    // compute rhi pipeline test
    //ShaderOutputs csOut = gShaderCompilerModule.CompileSlangToBlob(pGfxContext->GetRHIBackend(), (shaderDir + "compute.slang").c_str(), "CSMain");
    //rhi::ComputePipelineDesc computeDesc{};
    //computeDesc.CS = rhi::RHIShader(csOut.blob.Get());

    pRenderGraphBuilder = std::make_unique<RenderGraphBuilder>(pRHI);


    // ECS test code
    // Setup test entities, just transform data for now
    pRegistry = std::make_unique<EntityRegistry>();
    //std::vector<EntityHandle> gEntityHandles {};
    //for (int i = 0; i < 10; ++i)
    //{
    //    gEntityHandles.push_back(pRegistry->CreateEntity());
    //    vec3f pos = { -5.0f + (i * 1.1f), 0.f, 0.f };
    //    vec3f rot = { 0.f  , 0.f, 0.f };
    //    vec3f scale = { 1.f  , 1.f, 1.f };
    //    TransformComponent T{ pos, rot, scale };
    //    pRegistry->AddComponent<TransformComponent>(gEntityHandles[i], T);
    //
    //    RenderableComponent rc;
    //    rc.pMesh = pModel.get();
    //    rc.pMaterial = nullptr; //TODO
    //    pRegistry->AddComponent<RenderableComponent>(gEntityHandles[i], rc);
    //}

    {
        auto h = pRegistry->CreateEntity();
        vec3f pos   = { 0.f, 0.f, -5.f };
        vec3f rot   = { 0.f, 0.f, 0.f };
        vec3f scale = { 3.f, 3.f, 3.f };
        TransformComponent T{ pos, rot, scale };
        pRegistry->AddComponent<TransformComponent>(h, T);

        RenderableComponent rc;
        rc.pMesh = pBoxModel.get();
        rc.pMaterial = nullptr; //TODO
        pRegistry->AddComponent<RenderableComponent>(h, rc);
    }

    {
        auto h = pRegistry->CreateEntity();
        vec3f pos   = { 0.f, 0.f, 0.f };
        vec3f rot   = { 0.f, 0.f, 0.f };
        vec3f scale = { .5f, .5f, .5f };
        TransformComponent T{ pos, rot, scale };
        pRegistry->AddComponent<TransformComponent>(h, T);

        RenderableComponent rc;
        rc.pMesh = pModel1.get();
        rc.pMaterial = nullptr; //TODO
        pRegistry->AddComponent<RenderableComponent>(h, rc);
    }
    
    // Transition image resources
    auto& cmdlist = gFrameCommandLists.at(0);
    cmdlist->BeginRecording("Initial Transition Backbuffer States");
    for (int i = 0; i < pSwapchain->GetFrameCount(); ++i)
    {
        auto imageHandle = pSwapchain->GetFrameResourceHandle(i);
        cmdlist->TransitionResource(imageHandle, ResourceState::Undefined, ResourceState::Present);
    }
    cmdlist->EndRecording();
    pRHI->ExecuteCommandList(cmdlist);
    pRHI->WaitForQueueCompletion();

}

void EditorLayer::OnUpdate(double dt)
{
    static float totalTime = 0.f;
    totalTime += dt;

    GR_TRACE_START(SYS_GAME);

    gCameraController.OnUpdate(static_cast<float>(dt));

    mat44 viewMatrix = gCamera.GetView();
    mat44 projectionMatrix = gCamera.GetPerspectiveProjection(
        45, (float)pSwapchain->GetWidth() / pSwapchain->GetHeight(), 0.01, 1000.0f);
    // Flip Y-Axis for vulkan
    if (pGfxContext->GetRHIBackend() == RHI_BACKEND::VULKAN)
        projectionMatrix[1][1] = -projectionMatrix[1][1];
    gCameraData.view = transpose(viewMatrix);
    gCameraData.projection = transpose(projectionMatrix);
    gCameraData.viewProjection = transpose(projectionMatrix * viewMatrix);
    pCameraConstantBuffer->SetData(&gCameraData, sizeof(CameraData));

    const U32 frameSlot = pSwapchain->GetCurrentFrameSlotIndex();
    auto& cmdlist = gFrameCommandLists.at(frameSlot);
    auto backBufferHndl = pSwapchain->GetCurrentFrameResourceHandle();

    ViewportDesc viewportDesc{
        .x = 0.,
        .y = 0.,
        .width = static_cast<float>(pSwapchain->GetWidth()),
        .height = static_cast<float>(pSwapchain->GetHeight()),
        .minDepth = 0.0,
        .maxDepth = 1.0
    };

    Rect2D scissorRect{
        .left = 0,
        .top = 0,
        .right = pSwapchain->GetWidth(),
        .bottom = pSwapchain->GetHeight()
    };

    // TODO later replace with RenderGraph/RenderPass
    cmdlist->BeginRecording("Draw Opaque To BB");

    cmdlist->TransitionResource(backBufferHndl, ResourceState::Present, ResourceState::RenderTarget);
    
    // TODO begin renderpass should handle the clearing
    // but still keep flexibility of separate clear commands
    
    cmdlist->BeginRenderPass(
    {
        .numColorAttachments = 1,
        .colorAttachments = {backBufferHndl},
        .clearColors = { {.4, .5, .7, 1.0 } },
        .depthAttachment = gDepthBufferHndl,
        .width = pSwapchain->GetWidth(),
        .height = pSwapchain->GetHeight()
    });

    cmdlist->SetRenderTargets(1, &backBufferHndl, gDepthBufferHndl);

    // TODO these separate commands were for D3D12, but these cmds should not
    // be called inside an active renderpass instance (for dynamic rendering)
    // Later update D3D12 to also set the clears using BeginRenderPass
    //cmdlist->ClearColor(backBufferHndl, { .4, .5, .7, 1.0 });
    //cmdlist->ClearColor(backBufferHndl, { .7, .7, .7, 1.0 });
    //cmdlist->ClearDepth(gDepthBufferHndl, 1.0f);
    
    // TODO Separate rootsig/pipelinelayout setting from SetPipeline call
    //m_commandList->SetGraphicsRootSignature(m_rootSignature.Get());
    cmdlist->SetViewport(viewportDesc);
    cmdlist->SetScissor(scissorRect);
    cmdlist->SetPipeline(gPipelineHandle);
    cmdlist->SetDescriptorTable(rhi::PipelineBindPoint::Graphics, gCameraDescriptorSet, 0);
    cmdlist->SetDescriptorTable(rhi::PipelineBindPoint::Graphics, gTextureDescriptorSet, 1);
    
    pRegistry->ForEach<TransformComponent, RenderableComponent>([&]
    (TransformComponent& t, const RenderableComponent& r) {
        // translate each instance
        vec3f newPos = t.position + vec3f(sin(totalTime), cos(totalTime), 0.f);
        //std::cout << "Entity position: " << t.position.x << ", " << t.position.y << ", " << t.position.z << std::endl;
        mat44 modelMatrix = Mat44Identity();
        scale(modelMatrix, t.scale);
        translate(modelMatrix, newPos);
        mat44 shaderModelMatrix = transpose(modelMatrix);
        cmdlist->SetRootConstants(rhi::PipelineBindPoint::Graphics, &shaderModelMatrix, sizeof(shaderModelMatrix), 2, 0);

        auto pMesh = r.pMesh;
        auto position = pMesh->GetBuffer(MeshAttribute::POSITION);
        auto normal = pMesh->GetBuffer(MeshAttribute::NORMAL);
        auto texcoord = pMesh->GetBuffer(MeshAttribute::TEXCOORD);
        BufferHandle vertexBuffers[] = { position, normal, texcoord };
        cmdlist->SetVertexBuffers(sizeof(vertexBuffers)/sizeof(vertexBuffers[0]), vertexBuffers);
        cmdlist->SetIndexBuffer(pMesh->GetBuffer(MeshAttribute::INDICES));
        cmdlist->DrawIndexedInstanced(pMesh->GetMeshAttributes().indices.size(), 1, 0, 0, 0);
    });
    
    // Draw debug quad
    mat44 debugModelMatrix = transpose(Mat44Identity());
    cmdlist->SetRootConstants(rhi::PipelineBindPoint::Graphics,
        &debugModelMatrix, sizeof(debugModelMatrix), 2, 0);
    BufferHandle vertexBuffers[] = { Debug::positionVB, Debug::normalVB, Debug::texcoordVB };
    cmdlist->SetVertexBuffers(sizeof(vertexBuffers)/sizeof(vertexBuffers[0]), vertexBuffers);
    cmdlist->SetIndexBuffer(Debug::indexBuffer);
    cmdlist->DrawIndexedInstanced(Debug::indices.size(), 1, 0, 0, 0);
    
    cmdlist->EndRenderPass();

    cmdlist->TransitionResource(backBufferHndl, ResourceState::RenderTarget, ResourceState::Present);

    cmdlist->EndRecording();

    pRHI->ExecuteCommandList(cmdlist);

    //rhi::DispatchRays(*cmdlist, pSwapchain->GetWidth(), pSwapchain->GetHeight(), 1);
    //cmdlist->DrawIndexedInstanced(model.m_MeshData->GetIndices().size(), 1, 0, 0, 0);

    pRHI->Present(pSwapchain);

    // nullparam will use the default fence and queue created in RHI backend
    // eventually the sync objects should be handled/called by the RG
    pRHI->WaitForQueueCompletion();
}

void EditorLayer::OnEvent(Event& event)
{
    GR_TRACE_START(SYS_IO);
    gCameraController.OnEvent(event);
}

} // namespace gr
