#pragma once

#include <vulkan/vulkan.h>
#include <vk_mem_alloc.h>

#include "rhi/resource.h"

namespace gr::rhi
{

class Vulkan_RHI;
class VulkanCommandList;

class VulkanBufferResource final : public RHIBufferResource
{
public:
    VulkanBufferResource() = delete;
    VulkanBufferResource(Vulkan_RHI* rhi, const BufferDesc& desc);
    ~VulkanBufferResource() override;

    VulkanBufferResource(const VulkanBufferResource&) = delete;
    VulkanBufferResource& operator=(const VulkanBufferResource&) = delete;
    VulkanBufferResource(VulkanBufferResource&& other) noexcept;
    VulkanBufferResource& operator=(VulkanBufferResource&& other) noexcept;

    void SetData(const void* data, size_t size) override;

    [[nodiscard]] VkBuffer GetNativeBuffer() const { return m_Buffer; }
    [[nodiscard]] VmaAllocation GetAllocation() const { return m_Allocation; }
    [[nodiscard]] VkDeviceSize GetSize() const { return m_Size; }

    friend class Vulkan_RHI;
    friend class VulkanCommandList;

private:
    void Release() noexcept;

    Vulkan_RHI* m_RHI = nullptr;
    VkBuffer m_Buffer = VK_NULL_HANDLE;
    VkDeviceAddress m_DeviceAddress = 0;
    VmaAllocation m_Allocation = VK_NULL_HANDLE;
    void* m_MappedData = nullptr;
    VkDeviceSize m_Size = 0;
    U32 m_StrideInBytes = 0;
    U32 m_UsageFlags = 0;
    BufferResourceType m_ResourceType = BufferResourceType::VertexBuffer;
    GrFormat m_Format = GrFormat::UNDEFINED;
    
    // DescriptorSet Handle
};

} // namespace gr::rhi
