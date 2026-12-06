#include "vulkan_buffer.h"

#include <cstring>
#include <stdexcept>
#include <utility>

#include "util/vulkan_util.h"
#include "vulkan_rhi.h"

namespace gr::rhi
{
using gr::util::CheckVk;

VulkanBufferResource::VulkanBufferResource(Vulkan_RHI* rhi, const BufferDesc& desc)
    : m_RHI(rhi),
      m_Buffer(VK_NULL_HANDLE),
      m_Allocation(VK_NULL_HANDLE),
      m_MappedData(nullptr),
      m_Size(desc.sizeInBytes),
      m_StrideInBytes(desc.strideInBytes),
      m_UsageFlags(desc.usageFlags),
      m_ResourceType(desc.eResourceType),
      m_Format(desc.eFormat)
{
    if (!m_RHI || m_RHI->GetAllocator() == VK_NULL_HANDLE)
        throw std::runtime_error("Vulkan: buffer creation requires an initialized VMA allocator");
    if (desc.sizeInBytes == 0)
        throw std::runtime_error("Vulkan: cannot create a zero-sized buffer");

    VkBufferUsageFlags usage = VK_BUFFER_USAGE_TRANSFER_SRC_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT;
    switch (desc.eResourceType)
    {
    case BufferResourceType::VertexBuffer:
        usage |= VK_BUFFER_USAGE_VERTEX_BUFFER_BIT;
        break;
    case BufferResourceType::IndexBuffer:
        usage |= VK_BUFFER_USAGE_INDEX_BUFFER_BIT;
        break;
    case BufferResourceType::ConstantBuffer:
        usage |= VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT;
        break;
    case BufferResourceType::StructuredBuffer:
        usage |= VK_BUFFER_USAGE_STORAGE_BUFFER_BIT;
        break;
    case BufferResourceType::IndirectBuffer:
        usage |= VK_BUFFER_USAGE_INDIRECT_BUFFER_BIT;
        break;
    case BufferResourceType::UploadBuffer:
    	// TODO
    	throw std::runtime_error("Vulkan: shader binding table buffers are not implemented");   
        break;
    case BufferResourceType::ShaderBindingTable:
    	// TODO
        throw std::runtime_error("Vulkan: shader binding table buffers are not implemented");
        break;
    }

    VkBufferCreateInfo bufferInfo{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO};
    bufferInfo.size = desc.sizeInBytes;
    usage |= VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT; // TODO force enable for now
    bufferInfo.usage = usage;
    bufferInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;

    VmaAllocationCreateInfo allocationInfo{};
    allocationInfo.usage = VMA_MEMORY_USAGE_AUTO;
    allocationInfo.flags = VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT |
        VMA_ALLOCATION_CREATE_MAPPED_BIT | VMA_ALLOCATION_CREATE_HOST_ACCESS_ALLOW_TRANSFER_INSTEAD_BIT;

    VmaAllocationInfo vmaInfo{};
    CheckVk(vmaCreateBuffer(m_RHI->GetAllocator(), &bufferInfo, &allocationInfo,
        &m_Buffer, &m_Allocation, &vmaInfo), "vmaCreateBuffer");
    m_MappedData = vmaInfo.pMappedData;

	VkBufferDeviceAddressInfo bdaInfo{
		.sType = VK_STRUCTURE_TYPE_BUFFER_DEVICE_ADDRESS_INFO,
		.buffer = m_Buffer
	};
    m_DeviceAddress = vkGetBufferDeviceAddress(m_RHI->GetDevice(), &bdaInfo);
    
    if (!m_MappedData)
        throw std::runtime_error("Vulkan: VMA did not return mapped buffer memory");

    if (desc.dataSrc)
    {
        std::memcpy(m_MappedData, desc.dataSrc, static_cast<size_t>(m_Size));
        CheckVk(vmaFlushAllocation(m_RHI->GetAllocator(), m_Allocation, 0, m_Size),
            "vmaFlushAllocation(buffer initial data)");
    }
}

VulkanBufferResource::~VulkanBufferResource()
{
    Release();
}

VulkanBufferResource::VulkanBufferResource(VulkanBufferResource&& other) noexcept
    : m_RHI(std::exchange(other.m_RHI, nullptr)),
      m_Buffer(std::exchange(other.m_Buffer, VK_NULL_HANDLE)),
      m_Allocation(std::exchange(other.m_Allocation, VK_NULL_HANDLE)),
      m_MappedData(std::exchange(other.m_MappedData, nullptr)),
      m_Size(std::exchange(other.m_Size, 0)),
      m_StrideInBytes(std::exchange(other.m_StrideInBytes, 0)),
      m_UsageFlags(std::exchange(other.m_UsageFlags, 0)),
      m_ResourceType(std::exchange(other.m_ResourceType, BufferResourceType::VertexBuffer)),
      m_Format(std::exchange(other.m_Format, GrFormat::UNDEFINED))
{
}

VulkanBufferResource& VulkanBufferResource::operator=(VulkanBufferResource&& other) noexcept
{
    if (this != &other)
    {
        Release();
        m_RHI = std::exchange(other.m_RHI, nullptr);
        m_Buffer = std::exchange(other.m_Buffer, VK_NULL_HANDLE);
        m_Allocation = std::exchange(other.m_Allocation, VK_NULL_HANDLE);
        m_MappedData = std::exchange(other.m_MappedData, nullptr);
        m_Size = std::exchange(other.m_Size, 0);
        m_StrideInBytes = std::exchange(other.m_StrideInBytes, 0);
        m_UsageFlags = std::exchange(other.m_UsageFlags, 0);
        m_ResourceType = std::exchange(other.m_ResourceType, BufferResourceType::VertexBuffer);
        m_Format = std::exchange(other.m_Format, GrFormat::UNDEFINED);
    }
    return *this;
}

void VulkanBufferResource::Release() noexcept
{
    if (m_RHI && m_RHI->GetAllocator() && m_Buffer != VK_NULL_HANDLE)
        vmaDestroyBuffer(m_RHI->GetAllocator(), m_Buffer, m_Allocation);
    m_Buffer = VK_NULL_HANDLE;
    m_Allocation = VK_NULL_HANDLE;
    m_MappedData = nullptr;
    m_Size = 0;
    m_StrideInBytes = 0;
    m_UsageFlags = 0;
    m_ResourceType = BufferResourceType::VertexBuffer;
    m_Format = GrFormat::UNDEFINED;
    m_RHI = nullptr;
}

void VulkanBufferResource::SetData(const void* data, size_t size)
{
    if (size > m_Size)
        throw std::out_of_range("Vulkan: buffer update exceeds the allocation size");
    if (size > 0 && (!data || !m_MappedData))
        throw std::runtime_error("Vulkan: buffer update requires non-null source and mapped destination");
    if (size > 0)
    {
        std::memcpy(m_MappedData, data, size);
        CheckVk(vmaFlushAllocation(m_RHI->GetAllocator(), m_Allocation, 0, size),
            "vmaFlushAllocation(buffer update)");
    }
}

} // namespace gr::rhi
