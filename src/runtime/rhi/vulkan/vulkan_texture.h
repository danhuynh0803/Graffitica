#pragma once

#include <vulkan/vulkan.h>
#include <vk_mem_alloc.h>

#include "rhi/resource.h"

namespace gr::rhi
{

class Vulkan_RHI;
class VulkanCommandList;
class VulkanSwapchain;

[[nodiscard]] VkImageLayout ToVkImageLayout(ResourceState state);

class VulkanTextureResource final
{
public:
    VulkanTextureResource() = delete;
    VulkanTextureResource(Vulkan_RHI* rhi, const TextureDesc& desc);
    VulkanTextureResource(
        Vulkan_RHI* rhi,
        VkImage image,
        VkImageView imageView,
        const TextureDesc& desc);
    ~VulkanTextureResource();

    VulkanTextureResource(const VulkanTextureResource&) = delete;
    VulkanTextureResource& operator=(const VulkanTextureResource&) = delete;
    VulkanTextureResource(VulkanTextureResource&& other) noexcept;
    VulkanTextureResource& operator=(VulkanTextureResource&& other) noexcept;

    [[nodiscard]] VkImage GetNativeImage() const { return m_Image; }
    [[nodiscard]] VkImageView GetImageView() const { return m_ImageView; }
    [[nodiscard]] VmaAllocation GetAllocation() const { return m_Allocation; }

    U32 m_Width = 0;
    U32 m_Height = 0;
    GrFormat m_Format = GrFormat::UNDEFINED;

    friend class Vulkan_RHI;
    friend class VulkanCommandList;
    friend class VulkanSwapchain;

private:
    void Release() noexcept;
    void Invalidate() noexcept;

    Vulkan_RHI* m_RHI = nullptr;
    VkImage m_Image = VK_NULL_HANDLE;
    VkImageView m_ImageView = VK_NULL_HANDLE;
    VmaAllocation m_Allocation = VK_NULL_HANDLE;
    VkImageLayout m_CurrentLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    bool m_OwnsImage = true;
    bool m_OwnsImageView = true;
};

} // namespace gr::rhi
