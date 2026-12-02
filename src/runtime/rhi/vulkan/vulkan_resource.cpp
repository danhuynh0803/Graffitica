#include "vulkan_resource.h"

#include <cstring>
#include <stdexcept>
#include <utility>

#include "util/vulkan_util.h"
#include "vulkan_rhi.h"

namespace gr::rhi
{
using gr::util::CheckVk;

VkImageLayout ToVkImageLayout(ResourceState state)
{
    switch (state)
    {
    case ResourceState::Common:
    case ResourceState::VertexBuffer:
    case ResourceState::ConstantBuffer:
    case ResourceState::IndexBuffer:
    case ResourceState::UnorderedAccess:
        return VK_IMAGE_LAYOUT_GENERAL;
    case ResourceState::RenderTarget:
        return VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
    case ResourceState::DepthWrite:
        return VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
    case ResourceState::DepthRead:
        return VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL;
    case ResourceState::CopyDest:
        return VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
    case ResourceState::CopySource:
        return VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
    case ResourceState::Present:
        return VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
    }

    throw std::runtime_error("Vulkan: unsupported resource state");
}

namespace
{

VkFormat ToVkFormat(GrFormat format)
{
    switch (format)
    {
    case GrFormat::R8G8B8A8_UNORM:      return VK_FORMAT_R8G8B8A8_UNORM;
    case GrFormat::R8_UNORM:            return VK_FORMAT_R8_UNORM;
    case GrFormat::R8_SNORM:            return VK_FORMAT_R8_SNORM;
    case GrFormat::R16_UINT:            return VK_FORMAT_R16_UINT;
    case GrFormat::R32_UINT:            return VK_FORMAT_R32_UINT;
    case GrFormat::R32G32_SFLOAT:       return VK_FORMAT_R32G32_SFLOAT;
    case GrFormat::R32G32B32_UINT:      return VK_FORMAT_R32G32B32_UINT;
    case GrFormat::R32G32B32_SINT:      return VK_FORMAT_R32G32B32_SINT;
    case GrFormat::R32G32B32_SFLOAT:    return VK_FORMAT_R32G32B32_SFLOAT;
    case GrFormat::R32G32B32A32_UINT:   return VK_FORMAT_R32G32B32A32_UINT;
    case GrFormat::R32G32B32A32_SINT:   return VK_FORMAT_R32G32B32A32_SINT;
    case GrFormat::R32G32B32A32_SFLOAT: return VK_FORMAT_R32G32B32A32_SFLOAT;
    case GrFormat::D32_SFLOAT:          return VK_FORMAT_D32_SFLOAT;
    case GrFormat::UNDEFINED:
    case GrFormat::COUNT:
    default:
        throw std::runtime_error("Vulkan: unsupported or undefined resource format");
    }
}

U32 GetFormatSize(GrFormat format)
{
    switch (format)
    {
    case GrFormat::R8G8B8A8_UNORM:
    case GrFormat::R32_UINT:
    case GrFormat::D32_SFLOAT:
        return 4;
    case GrFormat::R8_UNORM:
    case GrFormat::R8_SNORM:
        return 1;
    case GrFormat::R16_UINT:
        return 2;
    case GrFormat::R32G32_SFLOAT:
        return 8;
    case GrFormat::R32G32B32_UINT:
    case GrFormat::R32G32B32_SINT:
    case GrFormat::R32G32B32_SFLOAT:
        return 12;
    case GrFormat::R32G32B32A32_UINT:
    case GrFormat::R32G32B32A32_SINT:
    case GrFormat::R32G32B32A32_SFLOAT:
        return 16;
    case GrFormat::UNDEFINED:
    case GrFormat::COUNT:
    default:
        throw std::runtime_error("Vulkan: cannot determine byte size for undefined texture format");
    }
}

VkImageLayout GetFinalImageLayout(DescriptorResourceType type)
{
    switch (type)
    {
    case DescriptorResourceType::ShaderResource:
        return VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    case DescriptorResourceType::UnorderedAccess:
        return VK_IMAGE_LAYOUT_GENERAL;
    case DescriptorResourceType::RenderTarget:
        return VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
    case DescriptorResourceType::DepthStencil:
        return VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
    case DescriptorResourceType::ConstantBuffer:
    case DescriptorResourceType::Sampler:
    case DescriptorResourceType::COUNT:
    default:
        throw std::runtime_error("Vulkan: unsupported descriptor type for image resource");
    }
}

VkImageUsageFlags GetImageUsage(DescriptorResourceType type)
{
    switch (type)
    {
    case DescriptorResourceType::ShaderResource:
        return VK_IMAGE_USAGE_SAMPLED_BIT;
    case DescriptorResourceType::UnorderedAccess:
        return VK_IMAGE_USAGE_STORAGE_BIT;
    case DescriptorResourceType::RenderTarget:
        return VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
    case DescriptorResourceType::DepthStencil:
        return VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT;
    case DescriptorResourceType::ConstantBuffer:
    case DescriptorResourceType::Sampler:
    case DescriptorResourceType::COUNT:
    default:
        throw std::runtime_error("Vulkan: unsupported descriptor type for image usage");
    }
}

VkImageAspectFlags GetImageAspect(GrFormat format)
{
    return format == GrFormat::D32_SFLOAT
        ? VK_IMAGE_ASPECT_DEPTH_BIT
        : VK_IMAGE_ASPECT_COLOR_BIT;
}

void UploadTextureData(
    Vulkan_RHI& rhi,
    VkImage image,
    VkImageAspectFlags aspect,
    U32 width,
    U32 height,
    const void* data,
    VkDeviceSize size,
    VkImageLayout finalLayout)
{
    VkBuffer stagingBuffer = VK_NULL_HANDLE;
    VmaAllocation stagingAllocation = VK_NULL_HANDLE;

    VkBufferCreateInfo bufferInfo{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO};
    bufferInfo.size = size;
    bufferInfo.usage = VK_BUFFER_USAGE_TRANSFER_SRC_BIT;
    bufferInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;

    VmaAllocationCreateInfo allocationInfo{};
    allocationInfo.usage = VMA_MEMORY_USAGE_AUTO;
    allocationInfo.flags = VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT |
        VMA_ALLOCATION_CREATE_MAPPED_BIT;

    VmaAllocationInfo stagingInfo{};
    CheckVk(vmaCreateBuffer(rhi.GetAllocator(), &bufferInfo, &allocationInfo,
        &stagingBuffer, &stagingAllocation, &stagingInfo), "vmaCreateBuffer(texture staging)");

    try
    {
        if (!stagingInfo.pMappedData)
            throw std::runtime_error("Vulkan: VMA did not return mapped staging memory");
        std::memcpy(stagingInfo.pMappedData, data, static_cast<size_t>(size));
        CheckVk(vmaFlushAllocation(rhi.GetAllocator(), stagingAllocation, 0, size),
            "vmaFlushAllocation(texture staging)");

        VkCommandBuffer commandBuffer = VK_NULL_HANDLE;
        bool commandBufferAllocated = false;
        VkCommandBufferAllocateInfo commandAllocationInfo{
            VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO
        };
        commandAllocationInfo.commandPool = rhi.GetCommandPool();
        commandAllocationInfo.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
        commandAllocationInfo.commandBufferCount = 1;
        try
        {
            CheckVk(vkAllocateCommandBuffers(rhi.GetDevice(), &commandAllocationInfo, &commandBuffer),
                "vkAllocateCommandBuffers(texture upload)");
            commandBufferAllocated = true;

            VkCommandBufferBeginInfo beginInfo{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
            beginInfo.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
            CheckVk(vkBeginCommandBuffer(commandBuffer, &beginInfo), "vkBeginCommandBuffer(texture upload)");

            VkImageMemoryBarrier2 toTransfer{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2};
            toTransfer.srcStageMask = VK_PIPELINE_STAGE_2_TOP_OF_PIPE_BIT;
            toTransfer.dstStageMask = VK_PIPELINE_STAGE_2_TRANSFER_BIT;
            toTransfer.dstAccessMask = VK_ACCESS_2_TRANSFER_WRITE_BIT;
            toTransfer.oldLayout = VK_IMAGE_LAYOUT_UNDEFINED;
            toTransfer.newLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
            toTransfer.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
            toTransfer.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
            toTransfer.image = image;
            toTransfer.subresourceRange = {aspect, 0, 1, 0, 1};

            VkDependencyInfo beforeCopy{VK_STRUCTURE_TYPE_DEPENDENCY_INFO};
            beforeCopy.imageMemoryBarrierCount = 1;
            beforeCopy.pImageMemoryBarriers = &toTransfer;
            vkCmdPipelineBarrier2(commandBuffer, &beforeCopy);

            VkBufferImageCopy copy{};
            copy.imageSubresource = {aspect, 0, 0, 1};
            copy.imageExtent = {width, height, 1};
            vkCmdCopyBufferToImage(commandBuffer, stagingBuffer, image,
                VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &copy);

            VkImageMemoryBarrier2 toFinal{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2};
            toFinal.srcStageMask = VK_PIPELINE_STAGE_2_TRANSFER_BIT;
            toFinal.srcAccessMask = VK_ACCESS_2_TRANSFER_WRITE_BIT;
            toFinal.dstStageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT;
            toFinal.dstAccessMask = VK_ACCESS_2_MEMORY_READ_BIT | VK_ACCESS_2_MEMORY_WRITE_BIT;
            toFinal.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
            toFinal.newLayout = finalLayout;
            toFinal.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
            toFinal.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
            toFinal.image = image;
            toFinal.subresourceRange = {aspect, 0, 1, 0, 1};

            VkDependencyInfo afterCopy{VK_STRUCTURE_TYPE_DEPENDENCY_INFO};
            afterCopy.imageMemoryBarrierCount = 1;
            afterCopy.pImageMemoryBarriers = &toFinal;
            vkCmdPipelineBarrier2(commandBuffer, &afterCopy);

            CheckVk(vkEndCommandBuffer(commandBuffer), "vkEndCommandBuffer(texture upload)");

            VkCommandBufferSubmitInfo commandSubmitInfo{
                VK_STRUCTURE_TYPE_COMMAND_BUFFER_SUBMIT_INFO
            };
            commandSubmitInfo.commandBuffer = commandBuffer;
            VkSubmitInfo2 submitInfo{VK_STRUCTURE_TYPE_SUBMIT_INFO_2};
            submitInfo.commandBufferInfoCount = 1;
            submitInfo.pCommandBufferInfos = &commandSubmitInfo;
            CheckVk(vkQueueSubmit2(rhi.GetGraphicsQueue(), 1, &submitInfo, VK_NULL_HANDLE),
                "vkQueueSubmit2(texture upload)");
            CheckVk(vkQueueWaitIdle(rhi.GetGraphicsQueue()), "vkQueueWaitIdle(texture upload)");
        }
        catch (...)
        {
            if (commandBufferAllocated)
                vkFreeCommandBuffers(rhi.GetDevice(), rhi.GetCommandPool(), 1, &commandBuffer);
            throw;
        }

        vkFreeCommandBuffers(rhi.GetDevice(), rhi.GetCommandPool(), 1, &commandBuffer);
    }
    catch (...)
    {
        vmaDestroyBuffer(rhi.GetAllocator(), stagingBuffer, stagingAllocation);
        throw;
    }

    vmaDestroyBuffer(rhi.GetAllocator(), stagingBuffer, stagingAllocation);
}

} // namespace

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
        break;
    case BufferResourceType::ShaderBindingTable:
        throw std::runtime_error("Vulkan: shader binding table buffers are not implemented");
    }

    VkBufferCreateInfo bufferInfo{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO};
    bufferInfo.size = desc.sizeInBytes;
    bufferInfo.usage = usage;
    bufferInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;

    VmaAllocationCreateInfo allocationInfo{};
    allocationInfo.usage = VMA_MEMORY_USAGE_AUTO;
    allocationInfo.flags = VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT |
        VMA_ALLOCATION_CREATE_MAPPED_BIT;

    VmaAllocationInfo vmaInfo{};
    CheckVk(vmaCreateBuffer(m_RHI->GetAllocator(), &bufferInfo, &allocationInfo,
        &m_Buffer, &m_Allocation, &vmaInfo), "vmaCreateBuffer");
    m_MappedData = vmaInfo.pMappedData;

    try
    {
        if (!m_MappedData)
            throw std::runtime_error("Vulkan: VMA did not return mapped buffer memory");

        if (desc.dataSrc)
        {
            std::memcpy(m_MappedData, desc.dataSrc, static_cast<size_t>(m_Size));
            CheckVk(vmaFlushAllocation(m_RHI->GetAllocator(), m_Allocation, 0, m_Size),
                "vmaFlushAllocation(buffer initial data)");
        }
    }
    catch (...)
    {
        Release();
        throw;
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

VulkanTextureResource::VulkanTextureResource(Vulkan_RHI* rhi, const TextureDesc& desc)
    : m_Width(desc.width),
      m_Height(desc.height),
      m_Format(desc.eFormat),
      m_RHI(rhi)
{
    if (!m_RHI || m_RHI->GetAllocator() == VK_NULL_HANDLE)
        throw std::runtime_error("Vulkan: texture creation requires an initialized VMA allocator");
    if (m_Width == 0 || m_Height == 0)
        throw std::runtime_error("Vulkan: cannot create a zero-sized texture");

    const VkFormat vkFormat = ToVkFormat(m_Format);
    const VkImageAspectFlags aspect = GetImageAspect(m_Format);
    const VkImageUsageFlags usage = GetImageUsage(desc.eResourceType) |
        VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT;
    const VkImageLayout finalLayout = GetFinalImageLayout(desc.eResourceType);

    VkImageCreateInfo imageInfo{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
    imageInfo.imageType = VK_IMAGE_TYPE_2D;
    imageInfo.format = vkFormat;
    imageInfo.extent = {m_Width, m_Height, 1};
    imageInfo.mipLevels = 1;
    imageInfo.arrayLayers = 1;
    imageInfo.samples = VK_SAMPLE_COUNT_1_BIT;
    imageInfo.tiling = VK_IMAGE_TILING_OPTIMAL;
    imageInfo.usage = usage;
    imageInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
    imageInfo.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;

    VmaAllocationCreateInfo allocationInfo{};
    allocationInfo.usage = VMA_MEMORY_USAGE_AUTO_PREFER_DEVICE;

    try
    {
        CheckVk(vmaCreateImage(m_RHI->GetAllocator(), &imageInfo, &allocationInfo,
            &m_Image, &m_Allocation, nullptr), "vmaCreateImage");

        VkImageViewCreateInfo viewInfo{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
        viewInfo.image = m_Image;
        viewInfo.viewType = VK_IMAGE_VIEW_TYPE_2D;
        viewInfo.format = vkFormat;
        viewInfo.subresourceRange = {aspect, 0, 1, 0, 1};
        CheckVk(vkCreateImageView(m_RHI->GetDevice(), &viewInfo, nullptr, &m_ImageView),
            "vkCreateImageView");

        if (desc.pDataSrc)
        {
            const VkDeviceSize dataSize = static_cast<VkDeviceSize>(m_Width) * m_Height * GetFormatSize(m_Format);
            UploadTextureData(*m_RHI, m_Image, aspect, m_Width, m_Height,
                desc.pDataSrc, dataSize, finalLayout);
            m_CurrentLayout = finalLayout;
        }
    }
    catch (...)
    {
        Release();
        throw;
    }
}

VulkanTextureResource::VulkanTextureResource(
    Vulkan_RHI* rhi,
    VkImage image,
    VkImageView imageView,
    const TextureDesc& desc)
    : m_Width(desc.width),
      m_Height(desc.height),
      m_Format(desc.eFormat),
      m_RHI(rhi),
      m_Image(image),
      m_ImageView(imageView),
      m_OwnsImage(false),
      m_OwnsImageView(false)
{
    if (!m_RHI || image == VK_NULL_HANDLE || imageView == VK_NULL_HANDLE ||
        m_Width == 0 || m_Height == 0)
        throw std::runtime_error("Vulkan: importing a texture requires valid swapchain image resources");
}

VulkanTextureResource::~VulkanTextureResource()
{
    Release();
}

VulkanTextureResource::VulkanTextureResource(VulkanTextureResource&& other) noexcept
    : m_Width(std::exchange(other.m_Width, 0)),
      m_Height(std::exchange(other.m_Height, 0)),
      m_Format(std::exchange(other.m_Format, GrFormat::UNDEFINED)),
      m_RHI(std::exchange(other.m_RHI, nullptr)),
      m_Image(std::exchange(other.m_Image, VK_NULL_HANDLE)),
      m_ImageView(std::exchange(other.m_ImageView, VK_NULL_HANDLE)),
      m_Allocation(std::exchange(other.m_Allocation, VK_NULL_HANDLE)),
      m_CurrentLayout(std::exchange(other.m_CurrentLayout, VK_IMAGE_LAYOUT_UNDEFINED)),
      m_OwnsImage(std::exchange(other.m_OwnsImage, false)),
      m_OwnsImageView(std::exchange(other.m_OwnsImageView, false))
{
}

VulkanTextureResource& VulkanTextureResource::operator=(VulkanTextureResource&& other) noexcept
{
    if (this != &other)
    {
        Release();
        m_Width = std::exchange(other.m_Width, 0);
        m_Height = std::exchange(other.m_Height, 0);
        m_Format = std::exchange(other.m_Format, GrFormat::UNDEFINED);
        m_RHI = std::exchange(other.m_RHI, nullptr);
        m_Image = std::exchange(other.m_Image, VK_NULL_HANDLE);
        m_ImageView = std::exchange(other.m_ImageView, VK_NULL_HANDLE);
        m_Allocation = std::exchange(other.m_Allocation, VK_NULL_HANDLE);
        m_CurrentLayout = std::exchange(other.m_CurrentLayout, VK_IMAGE_LAYOUT_UNDEFINED);
        m_OwnsImage = std::exchange(other.m_OwnsImage, false);
        m_OwnsImageView = std::exchange(other.m_OwnsImageView, false);
    }
    return *this;
}

void VulkanTextureResource::Release() noexcept
{
    if (m_OwnsImageView && m_RHI && m_RHI->GetDevice() != VK_NULL_HANDLE && m_ImageView != VK_NULL_HANDLE)
        vkDestroyImageView(m_RHI->GetDevice(), m_ImageView, nullptr);
    if (m_OwnsImage && m_RHI && m_RHI->GetAllocator() != VK_NULL_HANDLE && m_Image != VK_NULL_HANDLE)
        vmaDestroyImage(m_RHI->GetAllocator(), m_Image, m_Allocation);

    Invalidate();
}

void VulkanTextureResource::Invalidate() noexcept
{
    m_Width = 0;
    m_Height = 0;
    m_Format = GrFormat::UNDEFINED;
    m_RHI = nullptr;
    m_Image = VK_NULL_HANDLE;
    m_ImageView = VK_NULL_HANDLE;
    m_Allocation = VK_NULL_HANDLE;
    m_CurrentLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    m_OwnsImage = false;
    m_OwnsImageView = false;
}

} // namespace gr::rhi
