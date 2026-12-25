#pragma once

#include <span>

namespace gr::rhi
{

inline constexpr bool kCrashOnVulkanValidationError = false;
inline constexpr bool kEnableVulkanValidationLayers = true;

[[nodiscard]] std::span<const char* const> GetRequiredVulkanInstanceExtensions();
[[nodiscard]] std::span<const char* const> GetRequiredVulkanDeviceExtensions();
[[nodiscard]] std::span<const char* const> GetOptionalVulkanDeviceExtensions();

} // namespace gr::rhi
