#pragma once

#include <csignal>
#include <cstdlib>
#include <algorithm>
#include <cstdint>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

#if defined(_MSC_VER)
#include <intrin.h>
#endif

#include <vulkan/vulkan.h>

#include "rhi/formats.h"
#include "rhi/vulkan/vulkan_config.h"

namespace gr::util
{

using GrFormat=rhi::GrFormat;

inline VkFormat ToVkFormat(GrFormat format)
{
    switch (format)
    {
    case GrFormat::R8G8B8A8_UNORM:      return VK_FORMAT_R8G8B8A8_UNORM;
    case GrFormat::B8G8R8A8_UNORM:      return VK_FORMAT_B8G8R8A8_UNORM;
    case GrFormat::R8G8B8A8_SRGB:       return VK_FORMAT_R8G8B8A8_SRGB;
    case GrFormat::B8G8R8A8_SRGB:       return VK_FORMAT_B8G8R8A8_SRGB;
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
    case GrFormat::UNDEFINED:           return VK_FORMAT_UNDEFINED;
    case GrFormat::COUNT:
    default:
        throw std::runtime_error("Vulkan: unsupported or undefined resource format");
    }
}

inline GrFormat FromVkFormat(VkFormat format)
{
    switch (format)
    {
    case VK_FORMAT_R8G8B8A8_UNORM:      return GrFormat::R8G8B8A8_UNORM;
    case VK_FORMAT_B8G8R8A8_UNORM:      return GrFormat::B8G8R8A8_UNORM;
    case VK_FORMAT_R8G8B8A8_SRGB:       return GrFormat::R8G8B8A8_SRGB;
    case VK_FORMAT_B8G8R8A8_SRGB:       return GrFormat::B8G8R8A8_SRGB;
    case VK_FORMAT_R8_UNORM:            return GrFormat::R8_UNORM;
    case VK_FORMAT_R8_SNORM:            return GrFormat::R8_SNORM;
    case VK_FORMAT_R16_UINT:            return GrFormat::R16_UINT;
    case VK_FORMAT_R32_UINT:            return GrFormat::R32_UINT;
    case VK_FORMAT_R32G32_SFLOAT:       return GrFormat::R32G32_SFLOAT;
    case VK_FORMAT_R32G32B32_UINT:      return GrFormat::R32G32B32_UINT;
    case VK_FORMAT_R32G32B32_SINT:      return GrFormat::R32G32B32_SINT;
    case VK_FORMAT_R32G32B32_SFLOAT:    return GrFormat::R32G32B32_SFLOAT;
    case VK_FORMAT_R32G32B32A32_UINT:   return GrFormat::R32G32B32A32_UINT;
    case VK_FORMAT_R32G32B32A32_SINT:   return GrFormat::R32G32B32A32_SINT;
    case VK_FORMAT_R32G32B32A32_SFLOAT: return GrFormat::R32G32B32A32_SFLOAT;
    case VK_FORMAT_D32_SFLOAT:          return GrFormat::D32_SFLOAT;
    case VK_FORMAT_UNDEFINED:           return GrFormat::UNDEFINED;
    default:
        throw std::runtime_error("Vulkan: unsupported VkFormat");
    }
}

inline U32 GetFormatSize(GrFormat format)
{
    switch (format)
    {
    case GrFormat::R8G8B8A8_UNORM:
    case GrFormat::B8G8R8A8_UNORM:
    case GrFormat::R8G8B8A8_SRGB:
    case GrFormat::B8G8R8A8_SRGB:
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
        throw std::runtime_error("Vulkan: cannot determine byte size for undefined format");
    }
}

inline void CheckVk(VkResult result, const char* operation = "Vulkan operation")
{
    if (result != VK_SUCCESS)
    {
        throw std::runtime_error(std::string("Vulkan: ") + operation +
            " failed with VkResult " + std::to_string(result));
    }
}

inline bool HasVulkanInstanceLayer(const char* layerName)
{
    uint32_t layerCount = 0;
    CheckVk(vkEnumerateInstanceLayerProperties(&layerCount, nullptr),
        "vkEnumerateInstanceLayerProperties");

    std::vector<VkLayerProperties> layers(layerCount);
    CheckVk(vkEnumerateInstanceLayerProperties(&layerCount, layers.data()),
        "vkEnumerateInstanceLayerProperties");

    return std::any_of(layers.begin(), layers.end(), [layerName](const VkLayerProperties& layer)
    {
        return std::string(layer.layerName) == layerName;
    });
}

inline bool HasVulkanInstanceExtension(const char* extensionName, const char* layerName = nullptr)
{
    uint32_t extensionCount = 0;
    CheckVk(vkEnumerateInstanceExtensionProperties(layerName, &extensionCount, nullptr),
        "vkEnumerateInstanceExtensionProperties");

    std::vector<VkExtensionProperties> extensions(extensionCount);
    CheckVk(vkEnumerateInstanceExtensionProperties(layerName, &extensionCount, extensions.data()),
        "vkEnumerateInstanceExtensionProperties");

    return std::any_of(extensions.begin(), extensions.end(), [extensionName](const VkExtensionProperties& extension)
    {
        return std::string(extension.extensionName) == extensionName;
    });
}

#ifndef NDEBUG
inline VKAPI_ATTR VkBool32 VKAPI_CALL VulkanDebugCallback(
    VkDebugUtilsMessageSeverityFlagBitsEXT severity,
    VkDebugUtilsMessageTypeFlagsEXT,
    const VkDebugUtilsMessengerCallbackDataEXT* callbackData,
    void*)
{
    if (severity >= VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT)
    {
        std::cerr << "Vulkan validation: " << callbackData->pMessage << '\n';

        if (severity >= VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT &&
            gr::rhi::kCrashOnVulkanValidationError)
        {
            std::cerr.flush();
#if defined(_MSC_VER)
            __debugbreak();
#elif defined(SIGTRAP)
            std::raise(SIGTRAP);
#endif
            std::abort();
        }
    }

    return VK_FALSE;
}

inline VkDebugUtilsMessengerCreateInfoEXT CreateVulkanDebugMessengerInfo()
{
    VkDebugUtilsMessengerCreateInfoEXT createInfo{
        VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CREATE_INFO_EXT
    };
    createInfo.messageSeverity = VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT |
        VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT;
    createInfo.messageType = VK_DEBUG_UTILS_MESSAGE_TYPE_GENERAL_BIT_EXT |
        VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT |
        VK_DEBUG_UTILS_MESSAGE_TYPE_PERFORMANCE_BIT_EXT;
    createInfo.pfnUserCallback = VulkanDebugCallback;
    return createInfo;
}
#endif

} // namespace gr::util
