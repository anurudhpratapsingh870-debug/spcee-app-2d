#include "VulkanBackend.hpp"

#ifdef ORBITAL_HAS_VULKAN
#include <vulkan/vulkan.h>
#include <vector>
#endif

namespace orbital {

VulkanCapabilities probeVulkanCapabilities() {
    VulkanCapabilities caps{};
#ifdef ORBITAL_HAS_VULKAN
    VkApplicationInfo app{};
    app.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO;
    app.pApplicationName = "ORBITAL";
    app.applicationVersion = VK_MAKE_VERSION(1, 0, 0);
    app.pEngineName = "OrbitalCore2D";
    app.engineVersion = VK_MAKE_VERSION(1, 0, 0);
    app.apiVersion = VK_API_VERSION_1_1;

    VkInstanceCreateInfo ci{};
    ci.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
    ci.pApplicationInfo = &app;

    VkInstance inst = VK_NULL_HANDLE;
    if (vkCreateInstance(&ci, nullptr, &inst) == VK_SUCCESS && inst != VK_NULL_HANDLE) {
        uint32_t count = 0;
        if (vkEnumeratePhysicalDevices(inst, &count, nullptr) == VK_SUCCESS && count > 0) {
            std::vector<VkPhysicalDevice> devs(count);
            vkEnumeratePhysicalDevices(inst, &count, devs.data());
            VkPhysicalDeviceProperties props{};
            vkGetPhysicalDeviceProperties(devs[0], &props);
            caps.supported = true;
            caps.deviceName = props.deviceName;
            caps.apiMajor = static_cast<int>(VK_VERSION_MAJOR(props.apiVersion));
            caps.apiMinor = static_cast<int>(VK_VERSION_MINOR(props.apiVersion));
        }
        vkDestroyInstance(inst, nullptr);
    }
#endif
    return caps;
}

}  // namespace orbital
