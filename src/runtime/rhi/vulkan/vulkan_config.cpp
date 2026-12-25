#include "vulkan_config.h"

#include <vulkan/vulkan.h>

namespace gr::rhi
{
namespace
{

// TODO guard with cmake cache preset vars later
constexpr const char* RequiredInstanceExtensions[] = {
    //VK_EXT_VALIDATION_FEATURES_EXTENSION_NAME, // requires enumerating with validation layer so just add with validation layer logic
    VK_EXT_DEBUG_UTILS_EXTENSION_NAME
};


constexpr const char* RequiredDeviceExtensions[] = {
    VK_KHR_SWAPCHAIN_EXTENSION_NAME
};

// Feature structs must still be queried and enabled before using optional features.
constexpr const char* OptionalDeviceExtensions[] = {
    VK_EXT_MEMORY_BUDGET_EXTENSION_NAME,
    VK_EXT_MEMORY_PRIORITY_EXTENSION_NAME,
    VK_EXT_PAGEABLE_DEVICE_LOCAL_MEMORY_EXTENSION_NAME,
    VK_KHR_PRESENT_ID_EXTENSION_NAME,
    VK_KHR_PRESENT_WAIT_EXTENSION_NAME,
    VK_EXT_DESCRIPTOR_BUFFER_EXTENSION_NAME,
    // Descriptor indexing is core in Vulkan 1.2, but enable the extension name
    // when the implementation still advertises it for older API compatibility.
    VK_EXT_DESCRIPTOR_INDEXING_EXTENSION_NAME,
    VK_EXT_DYNAMIC_RENDERING_UNUSED_ATTACHMENTS_EXTENSION_NAME,
    VK_KHR_UNIFIED_IMAGE_LAYOUTS_EXTENSION_NAME
};

} // namespace

std::span<const char* const> GetRequiredVulkanInstanceExtensions()
{
    return RequiredInstanceExtensions;
}

std::span<const char* const> GetRequiredVulkanDeviceExtensions()
{
    return RequiredDeviceExtensions;
}

std::span<const char* const> GetOptionalVulkanDeviceExtensions()
{
    return OptionalDeviceExtensions;
}

} // namespace gr::rhi
