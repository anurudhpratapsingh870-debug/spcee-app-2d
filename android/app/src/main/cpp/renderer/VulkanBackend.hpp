#pragma once

#include <string>

namespace orbital {

struct VulkanCapabilities {
    bool supported{false};
    int apiMajor{0};
    int apiMinor{0};
    std::string deviceName;
};

VulkanCapabilities probeVulkanCapabilities();

}  // namespace orbital
