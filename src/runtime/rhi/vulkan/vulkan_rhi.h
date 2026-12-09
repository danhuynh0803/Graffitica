#pragma once

#include <SDL3/SDL.h>
#include <vulkan/vulkan.h>
#include <vk_mem_alloc.h>

#include "rhi/interface/rhi.h"
#include "rhi/resource_manager.h"
#include "vulkan_buffer.h"
#include "vulkan_graphics_pipeline.h"
#include "vulkan_compute_pipeline.h"
#include "vulkan_texture.h"
#include "vulkan_descriptor_registry.h"

namespace gr::rhi
{

class Vulkan_RHI final : public RHIContext
{
public:
    using ResourceManagerType = ResourceManager<Vulkan_RHI, VulkanBufferResource,
        VulkanTextureResource, VulkanGraphicsPipeline, VulkanComputePipeline>;

    explicit Vulkan_RHI(SDL_Window* window);
    ~Vulkan_RHI() override;

    Vulkan_RHI(const Vulkan_RHI&) = delete;
    Vulkan_RHI& operator=(const Vulkan_RHI&) = delete;

    [[nodiscard]] VkInstance GetInstance() const { return m_Instance; }
    [[nodiscard]] VkPhysicalDevice GetPhysicalDevice() const { return m_PhysicalDevice; }
    [[nodiscard]] VkDevice GetDevice() const { return m_Device; }
    [[nodiscard]] VkQueue GetGraphicsQueue() const { return m_GraphicsQueue; }
    [[nodiscard]] VkQueue GetPresentQueue() const { return m_PresentQueue; }
    [[nodiscard]] VkSurfaceKHR GetSurface() const { return m_Surface; }
    [[nodiscard]] VkSemaphore GetTimelineSemaphore(int frameIndex) const { return m_TimelineSemaphores[frameIndex]; }
    [[nodiscard]] U32 GetGraphicsQueueFamilyIndex() const { return m_GraphicsQueueFamilyIndex; }
    [[nodiscard]] U32 GetPresentQueueFamilyIndex() const { return m_PresentQueueFamilyIndex; }
    [[nodiscard]] VkCommandPool GetCommandPool() const { return m_CommandPool; }
    [[nodiscard]] VmaAllocator GetAllocator() const { return m_Allocator; }
    [[nodiscard]] VulkanTextureResource& GetTexture(TextureHandle handle)
    {
        return m_ResourceManager->GetTexture(handle);
    }

    [[nodiscard]] VulkanGraphicsPipeline& GetPipeline(GraphicsPipelineHandle handle)
    {
        return m_ResourceManager->GetGraphicsPipeline(handle);
    }
    [[nodiscard]] VulkanComputePipeline& GetPipeline(ComputePipelineHandle handle)
    {
        return m_ResourceManager->GetComputePipeline(handle);
    }
    
    void Shutdown();

    [[nodiscard]] BufferHandle CreateBuffer(const BufferDesc& desc) override;
    [[nodiscard]] TextureHandle CreateTexture(const TextureDesc& desc) override;
    [[nodiscard]] VkSampler CreateSampler(const SamplerDesc& desc);
    [[nodiscard]] DescriptorSetHandle CreateDescriptorSet(VkDescriptorSetLayout layout,
                                                          const DescriptorSetLayoutDesc& setDesc,
                                                          const std::vector<DescriptorWriteDesc>& writes);
    [[nodiscard]] VkDescriptorSet GetNativeDescriptorSet(DescriptorSetHandle handle) const;
    [[nodiscard]] TextureHandle ImportTexture(VulkanTextureResource&& resource);
    void ReleaseTexture(TextureHandle handle);
    [[nodiscard]] GraphicsPipelineHandle CreateGraphicsPipeline(const GraphicsPipelineDesc& desc) override;
    [[nodiscard]] ComputePipelineHandle CreateComputePipeline(const ComputePipelineDesc& desc) override;
    [[nodiscard]] RHIBufferResource* GetResource(BufferHandle handle) override;

    [[nodiscard]] RHICommandList CreateCommandList(CommandListType type) override;
    void ExecuteCommandList(const RHICommandList& cmdlist) override;
    void Present(ISwapchain* swapchain) override;
    void WaitForQueueCompletion(void* queue = nullptr, void* fence = nullptr) override;

private:
    VkInstance m_Instance = VK_NULL_HANDLE;
    VkDebugUtilsMessengerEXT m_DebugMessenger = VK_NULL_HANDLE;
    VkSurfaceKHR m_Surface = VK_NULL_HANDLE;
    VkPhysicalDevice m_PhysicalDevice = VK_NULL_HANDLE;
    VkDevice m_Device = VK_NULL_HANDLE;
    VkQueue m_GraphicsQueue = VK_NULL_HANDLE;
    VkQueue m_PresentQueue = VK_NULL_HANDLE;
    U32 m_GraphicsQueueFamilyIndex = UINT32_MAX;
    U32 m_PresentQueueFamilyIndex = UINT32_MAX;
    VkCommandPool m_CommandPool = VK_NULL_HANDLE;
    VmaAllocator m_Allocator = VK_NULL_HANDLE;

    // Sync structures
    // TODO later move timeline semaphores to more of a rendergraph struct
    // but put into RHI for immediate testing
    static constexpr U32 m_MaxFramesInFlight = 3;
    std::array<VkSemaphore, m_MaxFramesInFlight> m_TimelineSemaphores{ VK_NULL_HANDLE };
    // TODO later move to RenderGraph, but hardcode just to test RHI compatability with d3d12
    static constexpr U64 m_GraphicsSignalValue = 1, m_PresentWaitValue = 1;
    
    std::unique_ptr<ResourceManagerType> m_ResourceManager;
    std::unique_ptr<VulkanDescriptorRegistry> m_DescriptorRegistry;
};

} // namespace gr::rhi
