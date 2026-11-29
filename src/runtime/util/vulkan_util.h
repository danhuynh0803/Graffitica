#pragma once

#include <algorithm>
#include <cstdint>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

#include <vulkan/vulkan.h>

namespace gr::util
{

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
        std::cerr << "Vulkan validation: " << callbackData->pMessage << '\n';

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
