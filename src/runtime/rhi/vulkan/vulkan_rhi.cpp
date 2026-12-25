#define VOLK_IMPLEMENTATION
#include <volk/volk.h>

#include <algorithm>
#include <iostream>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include <SDL3/SDL_vulkan.h>

#include "vulkan_rhi.h"
#include "vulkan_config.h"
#include "vulkan_command_list.h"
#include "util/vulkan_util.h"

namespace gr::rhi
{
using gr::util::CheckVk;
using gr::util::HasVulkanInstanceExtension;
using gr::util::HasVulkanInstanceLayer;
#ifndef NDEBUG
using gr::util::CreateVulkanDebugMessengerInfo;
#endif

namespace
{

std::vector<VkExtensionProperties> GetDeviceExtensions(VkPhysicalDevice device)
{
    U32 extensionCount = 0;
    CheckVk(vkEnumerateDeviceExtensionProperties(device, nullptr, &extensionCount, nullptr),
        "vkEnumerateDeviceExtensionProperties");

    std::vector<VkExtensionProperties> extensions(extensionCount);
    CheckVk(vkEnumerateDeviceExtensionProperties(device, nullptr, &extensionCount, extensions.data()),
        "vkEnumerateDeviceExtensionProperties");

    return extensions;
}

bool HasDeviceExtensions(
    const std::vector<VkExtensionProperties>& supportedExtensions,
    std::span<const char* const> requestedExtensions)
{
    return std::all_of(requestedExtensions.begin(), requestedExtensions.end(),
        [&supportedExtensions](const char* requestedExtension)
        {
            return std::any_of(supportedExtensions.begin(), supportedExtensions.end(),
                [requestedExtension](const VkExtensionProperties& supportedExtension)
                {
                    return std::string(supportedExtension.extensionName) == requestedExtension;
                });
        });
}

bool HasSwapchainSupport(VkPhysicalDevice device, VkSurfaceKHR surface)
{
    U32 formatCount = 0;
    U32 presentModeCount = 0;
    if (vkGetPhysicalDeviceSurfaceFormatsKHR(device, surface, &formatCount, nullptr) != VK_SUCCESS || formatCount == 0)
        return false;
    if (vkGetPhysicalDeviceSurfacePresentModesKHR(device, surface, &presentModeCount, nullptr) != VK_SUCCESS || presentModeCount == 0)
        return false;
    return true;
}

} // namespace

Vulkan_RHI::Vulkan_RHI(SDL_Window* window)
{
    volkInitialize();
    
    try
    {
        U32 extensionCount = 0;
        const char* const* extensions = SDL_Vulkan_GetInstanceExtensions(&extensionCount);
        if (!extensions)
            throw std::runtime_error(std::string("Vulkan: SDL could not enumerate instance extensions: ") + SDL_GetError());

        std::vector<const char*> enabledInstanceExtensions(extensions, extensions + extensionCount);
        std::vector<const char*> enabledInstanceLayers;
        VkInstanceCreateFlags instanceFlags = 0;

        // Needed if we want to use moltenVK
#ifdef VK_KHR_PORTABILITY_ENUMERATION_EXTENSION_NAME
        if (HasVulkanInstanceExtension(VK_KHR_PORTABILITY_ENUMERATION_EXTENSION_NAME))
        {
            const bool alreadyEnabled = std::find_if(
                enabledInstanceExtensions.begin(), enabledInstanceExtensions.end(),
                [](const char* extension)
                {
                    return std::string(extension) == VK_KHR_PORTABILITY_ENUMERATION_EXTENSION_NAME;
                }) != enabledInstanceExtensions.end();
            if (!alreadyEnabled)
                enabledInstanceExtensions.push_back(VK_KHR_PORTABILITY_ENUMERATION_EXTENSION_NAME);
            instanceFlags |= VK_INSTANCE_CREATE_ENUMERATE_PORTABILITY_BIT_KHR;
        }
#endif

#ifndef NDEBUG
        const auto& requiredInstanceExtensions = GetRequiredVulkanInstanceExtensions();
        
        for (const auto& ext : requiredInstanceExtensions)
        {
            if (!HasVulkanInstanceExtension(ext))
                throw std::runtime_error(std::string("Vulkan: required instance extensions is unavailable: ") + ext);
            
            enabledInstanceExtensions.push_back(ext);
        }
        
        constexpr const char* validationLayer = "VK_LAYER_KHRONOS_validation";
        if constexpr (kEnableVulkanValidationLayers)
        {
            if (!HasVulkanInstanceLayer(validationLayer))
                throw std::runtime_error(std::string("Vulkan: required debug layer is unavailable: ") + validationLayer);

            enabledInstanceLayers.push_back(validationLayer);
            std::clog << "Vulkan: enabled " << validationLayer << '\n';

            if (!HasVulkanInstanceExtension(VK_EXT_VALIDATION_FEATURES_EXTENSION_NAME, validationLayer))
                throw std::runtime_error("Vulkan: VK_EXT_validation_features is unavailable from the Khronos validation layer");

            enabledInstanceExtensions.push_back(VK_EXT_VALIDATION_FEATURES_EXTENSION_NAME);

            /*
            if (HasVulkanInstanceExtension(VK_EXT_DEBUG_UTILS_EXTENSION_NAME))
                enabledInstanceExtensions.push_back(VK_EXT_DEBUG_UTILS_EXTENSION_NAME);
            else
                std::clog << "Vulkan: VK_EXT_debug_utils is unavailable; debug messenger is disabled\n";
            */
        }
        
        
#endif

        VkApplicationInfo applicationInfo{VK_STRUCTURE_TYPE_APPLICATION_INFO};
        applicationInfo.pApplicationName = "Graffitica";
        applicationInfo.applicationVersion = VK_MAKE_API_VERSION(0, 1, 0, 0);
        applicationInfo.pEngineName = "Graffitica";
        applicationInfo.engineVersion = VK_MAKE_API_VERSION(0, 1, 0, 0);
        applicationInfo.apiVersion = VK_API_VERSION_1_3;

        VkInstanceCreateInfo instanceInfo{VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO};
        instanceInfo.flags = instanceFlags;
        instanceInfo.pApplicationInfo = &applicationInfo;
        instanceInfo.enabledExtensionCount = static_cast<U32>(enabledInstanceExtensions.size());
        instanceInfo.ppEnabledExtensionNames = enabledInstanceExtensions.data();
        instanceInfo.enabledLayerCount = static_cast<U32>(enabledInstanceLayers.size());
        instanceInfo.ppEnabledLayerNames = enabledInstanceLayers.data();

#ifndef NDEBUG
        if constexpr (kEnableVulkanValidationLayers)
        {
            VkDebugUtilsMessengerCreateInfoEXT debugMessengerInfo = CreateVulkanDebugMessengerInfo();
            constexpr VkValidationFeatureEnableEXT enabledValidationFeatures[] = {
                VK_VALIDATION_FEATURE_ENABLE_SYNCHRONIZATION_VALIDATION_EXT
            };
            VkValidationFeaturesEXT validationFeatures{
                VK_STRUCTURE_TYPE_VALIDATION_FEATURES_EXT
            };
            validationFeatures.enabledValidationFeatureCount = 1;
            validationFeatures.pEnabledValidationFeatures = enabledValidationFeatures;
            if (std::find(enabledInstanceExtensions.begin(), enabledInstanceExtensions.end(),
                VK_EXT_DEBUG_UTILS_EXTENSION_NAME) != enabledInstanceExtensions.end())
                validationFeatures.pNext = &debugMessengerInfo;
            instanceInfo.pNext = &validationFeatures;
        }
#endif

        CheckVk(vkCreateInstance(&instanceInfo, nullptr, &m_Instance), "vkCreateInstance");
        volkLoadInstance(m_Instance);
        
#ifndef NDEBUG
        if constexpr (kEnableVulkanValidationLayers)
        {
            if (std::find(enabledInstanceExtensions.begin(), enabledInstanceExtensions.end(),
                VK_EXT_DEBUG_UTILS_EXTENSION_NAME) != enabledInstanceExtensions.end())
            {
                VkDebugUtilsMessengerCreateInfoEXT debugMessengerInfo = CreateVulkanDebugMessengerInfo();
                const auto createDebugMessenger = reinterpret_cast<PFN_vkCreateDebugUtilsMessengerEXT>(
                    vkGetInstanceProcAddr(m_Instance, "vkCreateDebugUtilsMessengerEXT"));
                if (createDebugMessenger)
                    CheckVk(createDebugMessenger(m_Instance, &debugMessengerInfo, nullptr, &m_DebugMessenger),
                        "vkCreateDebugUtilsMessengerEXT");
            }
        }
#endif

        if (!SDL_Vulkan_CreateSurface(window, m_Instance, nullptr, &m_Surface))
            throw std::runtime_error(std::string("Vulkan: SDL surface creation failed: ") + SDL_GetError());

        U32 physicalDeviceCount = 0;
        CheckVk(vkEnumeratePhysicalDevices(m_Instance, &physicalDeviceCount, nullptr),
            "vkEnumeratePhysicalDevices");
        if (physicalDeviceCount == 0)
            throw std::runtime_error("Vulkan: no physical devices were found");

        std::vector<VkPhysicalDevice> physicalDevices(physicalDeviceCount);
        CheckVk(vkEnumeratePhysicalDevices(m_Instance, &physicalDeviceCount, physicalDevices.data()),
            "vkEnumeratePhysicalDevices");

        const std::span<const char* const> deviceExtensionNames = GetRequiredVulkanDeviceExtensions();
        std::vector<const char*> enabledDeviceExtensions;
        bool unifiedImageLayoutsSupported = false;
        bool dynamicRenderingUnusedAttachmentsSupported = false;
        for (VkPhysicalDevice candidate : physicalDevices)
        {
            const std::vector<VkExtensionProperties> supportedExtensions = GetDeviceExtensions(candidate);
            if (!HasDeviceExtensions(supportedExtensions, deviceExtensionNames) ||
                !HasSwapchainSupport(candidate, m_Surface))
                continue;

            VkPhysicalDeviceProperties candidateProperties{};
            vkGetPhysicalDeviceProperties(candidate, &candidateProperties);
            if (candidateProperties.apiVersion < VK_API_VERSION_1_3)
                continue;
            
            // Enable VK Features
            // Start with timeline sempahores, dynamicRendering, and Synch2 for now
            VkPhysicalDeviceVulkan13Features candidateFeatures13{
                VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES
            };
            VkPhysicalDeviceUnifiedImageLayoutsFeaturesKHR candidateUnifiedImageLayouts{
                VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_UNIFIED_IMAGE_LAYOUTS_FEATURES_KHR
            };
            VkPhysicalDeviceDynamicRenderingUnusedAttachmentsFeaturesEXT candidateDynamicRenderingUnusedAttachments{
                VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DYNAMIC_RENDERING_UNUSED_ATTACHMENTS_FEATURES_EXT
            };
            VkPhysicalDeviceVulkan12Features candidateFeatures12{
                VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES
            };
            VkPhysicalDeviceFeatures2 candidateFeatures{
                VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2
            };
            const char* dynamicRenderingUnusedAttachmentsExtension =
                VK_EXT_DYNAMIC_RENDERING_UNUSED_ATTACHMENTS_EXTENSION_NAME;
            const bool candidateHasDynamicRenderingUnusedAttachments = HasDeviceExtensions(
                supportedExtensions,
                std::span<const char* const>(&dynamicRenderingUnusedAttachmentsExtension, 1));
            candidateFeatures.pNext = &candidateFeatures12;
            candidateFeatures12.pNext = &candidateFeatures13;
            candidateFeatures13.pNext = &candidateUnifiedImageLayouts;
            candidateUnifiedImageLayouts.pNext = candidateHasDynamicRenderingUnusedAttachments
                ? &candidateDynamicRenderingUnusedAttachments
                : nullptr;
            vkGetPhysicalDeviceFeatures2(candidate, &candidateFeatures);
            if (!candidateFeatures12.timelineSemaphore ||
                !candidateFeatures12.bufferDeviceAddress ||
                !candidateFeatures12.runtimeDescriptorArray ||
                !candidateFeatures12.shaderSampledImageArrayNonUniformIndexing ||
                !candidateFeatures13.dynamicRendering  ||
                !candidateFeatures13.synchronization2)
                continue;

            U32 queueFamilyCount = 0;
            vkGetPhysicalDeviceQueueFamilyProperties(candidate, &queueFamilyCount, nullptr);
            std::vector<VkQueueFamilyProperties> queueFamilies(queueFamilyCount);
            vkGetPhysicalDeviceQueueFamilyProperties(candidate, &queueFamilyCount, queueFamilies.data());

            std::optional<U32> graphicsFamily;
            std::optional<U32> presentFamily;
            for (U32 i = 0; i < queueFamilyCount; ++i)
            {
                if (queueFamilies[i].queueCount > 0 &&
                    (queueFamilies[i].queueFlags & VK_QUEUE_GRAPHICS_BIT) != 0)
                    graphicsFamily = i;

                VkBool32 supportsPresent = VK_FALSE;
                CheckVk(vkGetPhysicalDeviceSurfaceSupportKHR(candidate, i, m_Surface, &supportsPresent),
                    "vkGetPhysicalDeviceSurfaceSupportKHR");
                if (queueFamilies[i].queueCount > 0 && supportsPresent)
                    presentFamily = i;

                if (graphicsFamily && presentFamily)
                    break;
            }

            if (!graphicsFamily || !presentFamily)
                continue;

            m_PhysicalDevice = candidate;
            m_GraphicsQueueFamilyIndex = *graphicsFamily;
            m_PresentQueueFamilyIndex = *presentFamily;
            unifiedImageLayoutsSupported = candidateUnifiedImageLayouts.unifiedImageLayouts;
            dynamicRenderingUnusedAttachmentsSupported =
                candidateHasDynamicRenderingUnusedAttachments &&
                candidateDynamicRenderingUnusedAttachments.dynamicRenderingUnusedAttachments;

            // TODO create async compute queue later
            enabledDeviceExtensions.insert(enabledDeviceExtensions.end(),
                deviceExtensionNames.begin(), deviceExtensionNames.end());
            for (const char* optionalExtension : GetOptionalVulkanDeviceExtensions())
            {
                const char* presentIdExtension = VK_KHR_PRESENT_ID_EXTENSION_NAME;
                if (std::string(optionalExtension) == VK_KHR_PRESENT_WAIT_EXTENSION_NAME &&
                    !HasDeviceExtensions(supportedExtensions,
                        std::span<const char* const>(&presentIdExtension, 1)))
                    continue;

                if (HasDeviceExtensions(supportedExtensions,
                    std::span<const char* const>(&optionalExtension, 1)))
                    enabledDeviceExtensions.push_back(optionalExtension);
            }

            break;
        }

        if (m_PhysicalDevice == VK_NULL_HANDLE)
            throw std::runtime_error("Vulkan: no device supports graphics, presentation, and all configured device extensions");

        const float queuePriority = 1.0f;
        std::vector<U32> uniqueQueueFamilies{m_GraphicsQueueFamilyIndex};
        if (m_PresentQueueFamilyIndex != m_GraphicsQueueFamilyIndex)
            uniqueQueueFamilies.push_back(m_PresentQueueFamilyIndex);

        std::vector<VkDeviceQueueCreateInfo> queueInfos;
        queueInfos.reserve(uniqueQueueFamilies.size());
        for (U32 queueFamily : uniqueQueueFamilies)
        {
            VkDeviceQueueCreateInfo queueInfo{VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO};
            queueInfo.queueFamilyIndex = queueFamily;
            queueInfo.queueCount = 1;
            queueInfo.pQueuePriorities = &queuePriority;
            queueInfos.push_back(queueInfo);
        }

        VkPhysicalDeviceFeatures features{};
        VkPhysicalDeviceVulkan13Features features13{
            VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES
        };
        features13.dynamicRendering = VK_TRUE;
        features13.synchronization2 = VK_TRUE;
        features13.maintenance4 = VK_TRUE;
        VkPhysicalDeviceUnifiedImageLayoutsFeaturesKHR unifiedImageLayoutsFeatures{
            VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_UNIFIED_IMAGE_LAYOUTS_FEATURES_KHR
        };
        unifiedImageLayoutsFeatures.unifiedImageLayouts = unifiedImageLayoutsSupported ? VK_TRUE : VK_FALSE;
        const bool unifiedImageLayoutsExtensionEnabled = std::any_of(
            enabledDeviceExtensions.begin(), enabledDeviceExtensions.end(),
            [](const char* extensionName)
            {
                return std::string(extensionName) == VK_KHR_UNIFIED_IMAGE_LAYOUTS_EXTENSION_NAME;
            });
        VkPhysicalDeviceDynamicRenderingUnusedAttachmentsFeaturesEXT dynamicRenderingUnusedAttachmentsFeatures{
            VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DYNAMIC_RENDERING_UNUSED_ATTACHMENTS_FEATURES_EXT
        };
        const bool dynamicRenderingUnusedAttachmentsExtensionEnabled = std::any_of(
            enabledDeviceExtensions.begin(), enabledDeviceExtensions.end(),
            [](const char* extensionName)
            {
                return std::string(extensionName) == VK_EXT_DYNAMIC_RENDERING_UNUSED_ATTACHMENTS_EXTENSION_NAME;
            });
        dynamicRenderingUnusedAttachmentsFeatures.dynamicRenderingUnusedAttachments =
            dynamicRenderingUnusedAttachmentsSupported ? VK_TRUE : VK_FALSE;
        if (dynamicRenderingUnusedAttachmentsExtensionEnabled)
            unifiedImageLayoutsFeatures.pNext = &dynamicRenderingUnusedAttachmentsFeatures;
        features13.pNext = unifiedImageLayoutsExtensionEnabled
            ? static_cast<void*>(&unifiedImageLayoutsFeatures)
            : (dynamicRenderingUnusedAttachmentsExtensionEnabled
                ? static_cast<void*>(&dynamicRenderingUnusedAttachmentsFeatures)
                : nullptr);
        VkPhysicalDeviceVulkan12Features features12{
            VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES
        };
        features12.timelineSemaphore = VK_TRUE;
        features12.bufferDeviceAddress = VK_TRUE;
        features12.runtimeDescriptorArray = VK_TRUE;
        features12.descriptorIndexing = VK_TRUE;
        features12.shaderSampledImageArrayNonUniformIndexing = VK_TRUE;
        features12.pNext = &features13;

        VkDeviceCreateInfo deviceInfo{VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO};
        deviceInfo.pNext = &features12;
        deviceInfo.queueCreateInfoCount = static_cast<U32>(queueInfos.size());
        deviceInfo.pQueueCreateInfos = queueInfos.data();
        deviceInfo.pEnabledFeatures = &features;
        deviceInfo.enabledExtensionCount = static_cast<U32>(enabledDeviceExtensions.size());
        deviceInfo.ppEnabledExtensionNames = enabledDeviceExtensions.data();

        CheckVk(vkCreateDevice(m_PhysicalDevice, &deviceInfo, nullptr, &m_Device), "vkCreateDevice");
        volkLoadDevice(m_Device);
        
        vkGetDeviceQueue(m_Device, m_GraphicsQueueFamilyIndex, 0, &m_GraphicsQueue);
        vkGetDeviceQueue(m_Device, m_PresentQueueFamilyIndex, 0, &m_PresentQueue);
        
        // CommandPool Creation
        VkCommandPoolCreateInfo commandPoolCI{};
        commandPoolCI.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
        commandPoolCI.queueFamilyIndex = m_GraphicsQueueFamilyIndex;
        commandPoolCI.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
        CheckVk(vkCreateCommandPool(m_Device, &commandPoolCI, nullptr, &m_CommandPool), "vkCreateCommandPool");

        // Sync Structures Creation (just timeline)
        VkSemaphoreTypeCreateInfo semaphoreTypeCI{};
        semaphoreTypeCI.sType = VK_STRUCTURE_TYPE_SEMAPHORE_TYPE_CREATE_INFO;
        semaphoreTypeCI.initialValue = 0;
        semaphoreTypeCI.semaphoreType = VK_SEMAPHORE_TYPE_TIMELINE;
        
        VkSemaphoreCreateInfo semaphoreCI{};
        semaphoreCI.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;
        semaphoreCI.pNext = &semaphoreTypeCI;
        semaphoreCI.flags = 0;
        
        for (int i = 0; i < m_MaxFramesInFlight; ++i) {
            CheckVk(vkCreateSemaphore(m_Device, &semaphoreCI, nullptr, &m_TimelineSemaphores[i]), "vkCreateSemaphore");
        }
        
        // VMA Allocator Creation
        VmaAllocatorCreateInfo allocatorInfo{};
        allocatorInfo.flags = VMA_ALLOCATOR_CREATE_BUFFER_DEVICE_ADDRESS_BIT;
        allocatorInfo.instance = m_Instance;
        allocatorInfo.physicalDevice = m_PhysicalDevice;
        allocatorInfo.device = m_Device;
        allocatorInfo.vulkanApiVersion = VK_API_VERSION_1_3;
        if (std::any_of(enabledDeviceExtensions.begin(), enabledDeviceExtensions.end(),
            [](const char* extension)
            {
                return std::string(extension) == VK_EXT_MEMORY_BUDGET_EXTENSION_NAME;
            }))
            allocatorInfo.flags |= VMA_ALLOCATOR_CREATE_EXT_MEMORY_BUDGET_BIT;

        VmaVulkanFunctions vulkanFunctions{};
        CheckVk(vmaImportVulkanFunctionsFromVolk(&allocatorInfo, &vulkanFunctions), "vmaImportVulkanFunctionsFromVolk");
        allocatorInfo.pVulkanFunctions = &vulkanFunctions;
        
        CheckVk(vmaCreateAllocator(&allocatorInfo, &m_Allocator), "vmaCreateAllocator");
        m_ResourceManager = std::make_unique<ResourceManagerType>(this);
        m_DescriptorRegistry = std::make_unique<VulkanDescriptorRegistry>(this);
    }
    catch (...)
    {
        Shutdown();
        throw;
    }
}

Vulkan_RHI::~Vulkan_RHI()
{
    Shutdown();
}

void Vulkan_RHI::Shutdown()
{
    if (m_Device != VK_NULL_HANDLE)
    {
        vkDeviceWaitIdle(m_Device);

        // Resources must release their VMA allocations before the allocator/device.
        m_ResourceManager.reset();
        m_DescriptorRegistry.reset();
        if (m_CommandPool != VK_NULL_HANDLE)
        {
            vkDestroyCommandPool(m_Device, m_CommandPool, nullptr);
            m_CommandPool = VK_NULL_HANDLE;
        }
        if (m_Allocator != VK_NULL_HANDLE)
        {
            vmaDestroyAllocator(m_Allocator);
            m_Allocator = VK_NULL_HANDLE;
        }

        vkDestroyDevice(m_Device, nullptr);
        m_Device = VK_NULL_HANDLE;
        m_GraphicsQueue = VK_NULL_HANDLE;
        m_PresentQueue = VK_NULL_HANDLE;
    }

    if (m_Surface != VK_NULL_HANDLE && m_Instance != VK_NULL_HANDLE)
    {
        vkDestroySurfaceKHR(m_Instance, m_Surface, nullptr);
        m_Surface = VK_NULL_HANDLE;
    }

    if (m_DebugMessenger != VK_NULL_HANDLE && m_Instance != VK_NULL_HANDLE)
    {
        const auto destroyDebugMessenger = reinterpret_cast<PFN_vkDestroyDebugUtilsMessengerEXT>(
            vkGetInstanceProcAddr(m_Instance, "vkDestroyDebugUtilsMessengerEXT"));
        if (destroyDebugMessenger)
            destroyDebugMessenger(m_Instance, m_DebugMessenger, nullptr);
        m_DebugMessenger = VK_NULL_HANDLE;
    }

    if (m_Instance != VK_NULL_HANDLE)
    {
        vkDestroyInstance(m_Instance, nullptr);
        m_Instance = VK_NULL_HANDLE;
    }
}

BufferHandle Vulkan_RHI::CreateBuffer(const BufferDesc& desc)
{
    if (!m_ResourceManager)
        throw std::runtime_error("Vulkan: buffer creation requested before device initialization");

    return m_ResourceManager->CreateBuffer(desc);
}

TextureHandle Vulkan_RHI::CreateTexture(const TextureDesc& desc)
{
    if (!m_ResourceManager)
        throw std::runtime_error("Vulkan: texture creation requested before device initialization");

    return m_ResourceManager->CreateTexture(desc);
}

VkSampler Vulkan_RHI::CreateSampler(const SamplerDesc& desc)
{
    if (!m_DescriptorRegistry)
        throw std::runtime_error("Vulkan: sampler creation requested before device initialization");

    return m_DescriptorRegistry->CreateSampler(desc);
}

DescriptorSetHandle Vulkan_RHI::CreateDescriptorSet(
    VkDescriptorSetLayout layout,
    const DescriptorSetLayoutDesc& setDesc,
    const std::vector<DescriptorWriteDesc>& writes)
{
    if (!m_DescriptorRegistry)
        throw std::runtime_error("Vulkan: descriptor set creation requested before device initialization");
    return m_DescriptorRegistry->CreateDescriptorSet(layout, setDesc, writes);
}

VkDescriptorSet Vulkan_RHI::GetNativeDescriptorSet(DescriptorSetHandle handle) const
{
    if (!m_DescriptorRegistry)
        throw std::runtime_error("Vulkan: descriptor set lookup requested before device initialization");
    return m_DescriptorRegistry->GetNativeDescriptorSet(handle);
}

TextureHandle Vulkan_RHI::ImportTexture(VulkanTextureResource&& resource)
{
    if (!m_ResourceManager)
        throw std::runtime_error("Vulkan: texture import requested before device initialization");

    return m_ResourceManager->ImportTexture(std::move(resource));
}

void Vulkan_RHI::ReleaseTexture(TextureHandle handle)
{
    if (!m_ResourceManager)
        return;

    m_ResourceManager->GetTexture(handle).Invalidate();
    m_ResourceManager->FreeTexture(handle);
}

GraphicsPipelineHandle Vulkan_RHI::CreateGraphicsPipeline(
    [[maybe_unused]] const GraphicsPipelineDesc& desc)
{
    if (!m_ResourceManager)
        throw std::runtime_error("Vulkan: pipeline creation requested before device initialization");

    return m_ResourceManager->CreateGraphicsPipeline(desc);
}

ComputePipelineHandle Vulkan_RHI::CreateComputePipeline(
    [[maybe_unused]] const ComputePipelineDesc& desc)
{
    throw std::runtime_error("Vulkan RHI: compute pipelines are not implemented yet");
}

RHIBufferResource* Vulkan_RHI::GetResource(BufferHandle handle)
{
    if (!m_ResourceManager)
        return nullptr;

    return &m_ResourceManager->GetBuffer(handle);
}

RHICommandList Vulkan_RHI::CreateCommandList([[maybe_unused]] CommandListType type)
{
    RHICommandList cmdlist{};
    cmdlist.pNativeCmdList = std::make_unique<VulkanCommandList>(*this, type);
    return cmdlist;
}

void Vulkan_RHI::ExecuteCommandList(const RHICommandList& cmdlist)
{
    auto vkCmdlist = static_cast<VulkanCommandList*>(cmdlist.pNativeCmdList.get());
    const auto vkCmdBuffer = vkCmdlist->GetRawCommandBuffer();
    
    U64 waitValues[1] = {0};
    VkTimelineSemaphoreSubmitInfo timelineSI{};
    timelineSI.sType = VK_STRUCTURE_TYPE_TIMELINE_SEMAPHORE_SUBMIT_INFO;
    timelineSI.pNext = nullptr;
    timelineSI.waitSemaphoreValueCount = 1;
    timelineSI.pWaitSemaphoreValues = waitValues;
    timelineSI.signalSemaphoreValueCount = 1;
    timelineSI.pSignalSemaphoreValues = &m_GraphicsSignalValue;
    
    VkSubmitInfo si{};
    si.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    si.pNext = &timelineSI;
    si.waitSemaphoreCount = 1;
    si.pWaitSemaphores = &m_TimelineSemaphores[0];
    VkPipelineStageFlags waitStage = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    si.pWaitDstStageMask = &waitStage;
    si.signalSemaphoreCount = 1;
    si.pSignalSemaphores = &m_TimelineSemaphores[0];
    si.commandBufferCount = 1;
    si.pCommandBuffers = &vkCmdBuffer;
    CheckVk(vkQueueSubmit(m_GraphicsQueue, 1, &si, nullptr), "vkQueueSubmit");
}

void Vulkan_RHI::Present(ISwapchain* swapchain)
{
    swapchain->Present();
}

void Vulkan_RHI::WaitForQueueCompletion([[maybe_unused]] void* queue,
                                        [[maybe_unused]] void* fence)
{
    if (m_Device != VK_NULL_HANDLE)
        CheckVk(vkDeviceWaitIdle(m_Device), "vkDeviceWaitIdle");
}

} // namespace gr::rhi
