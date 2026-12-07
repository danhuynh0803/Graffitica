#pragma once

#include <span>

namespace gr::rhi
{

inline constexpr bool kCrashOnVulkanValidationError = true;

[[nodiscard]] std::span<const char* const> GetRequiredVulkanDeviceExtensions();
[[nodiscard]] std::span<const char* const> GetOptionalVulkanDeviceExtensions();

} // namespace gr::rhi
