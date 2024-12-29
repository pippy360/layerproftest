#include <vulkan/vulkan.h>
#include <vulkan/vk_layer.h>
#include <android/log.h>
#include <string>
#include <unordered_map>

#define LAYER_NAME "VK_LAYER_CUSTOM_MyDebugLayer"
#define LOG_TAG "CustomVulkanLayer"

// Function pointer types
typedef PFN_vkVoidFunction (VKAPI_PTR *PFN_GetInstanceProcAddr)(VkInstance instance, const char* pName);

// Global dispatch tables
static std::unordered_map<void*, PFN_vkGetInstanceProcAddr> instance_dispatch_table;
static std::unordered_map<void*, PFN_vkGetDeviceProcAddr> device_dispatch_table;

// Global function pointers
static PFN_GetInstanceProcAddr g_GetInstanceProcAddr;

// Initialize the layer - this should be called when the library is loaded
extern "C" VK_LAYER_EXPORT VkResult VKAPI_CALL
initializeLayer(PFN_vkGetInstanceProcAddr getInstanceProcAddr) {
    g_GetInstanceProcAddr = getInstanceProcAddr;
    return VK_SUCCESS;
}

// Layer properties
extern "C" VK_LAYER_EXPORT VkResult VKAPI_CALL
vkEnumerateInstanceLayerProperties(uint32_t* pPropertyCount, VkLayerProperties* pProperties) {
    if (pProperties == nullptr) {
        *pPropertyCount = 1;
        return VK_SUCCESS;
    }

    if (*pPropertyCount < 1) {
        return VK_INCOMPLETE;
    }

    VkLayerProperties layerProps = {};
    strcpy(layerProps.layerName, LAYER_NAME);
    strcpy(layerProps.description, "Custom Debug Layer for Android");
    layerProps.implementationVersion = 1;
    layerProps.specVersion = VK_API_VERSION_1_0;
    *pProperties = layerProps;
    *pPropertyCount = 1;

    return VK_SUCCESS;
}

extern "C" VK_LAYER_EXPORT VkResult VKAPI_CALL
vkEnumerateDeviceLayerProperties(VkPhysicalDevice, uint32_t* pPropertyCount,
VkLayerProperties* pProperties) {
    return VK_SUCCESS;
}

// Overload vkEnumerateDeviceExtensionProperties
extern "C" VK_LAYER_EXPORT VkResult VKAPI_CALL
vkEnumerateDeviceExtensionProperties(
        VkPhysicalDevice physicalDevice, const char* pLayerName,
        uint32_t* pPropertyCount, VkExtensionProperties* pProperties) {
    *pPropertyCount = 0;
    return VK_SUCCESS;
}

// Intercept instance creation
extern "C" VK_LAYER_EXPORT VkResult VKAPI_CALL
vkCreateInstance(const VkInstanceCreateInfo* pCreateInfo,
                 const VkAllocationCallbacks* pAllocator,
                 VkInstance* pInstance) {
    // Get the original function pointer using our global getter
    PFN_vkCreateInstance fpCreateInstance =
            (PFN_vkCreateInstance)g_GetInstanceProcAddr(nullptr, "vkCreateInstance");

    if (!fpCreateInstance) {
        return VK_ERROR_INITIALIZATION_FAILED;
    }

    // Call the original function
    VkResult result = fpCreateInstance(pCreateInfo, pAllocator, pInstance);

    if (result == VK_SUCCESS) {
        // Store dispatch table entry
        PFN_vkGetInstanceProcAddr gipa =
                (PFN_vkGetInstanceProcAddr)g_GetInstanceProcAddr(*pInstance, "vkGetInstanceProcAddr");
        instance_dispatch_table[*pInstance] = gipa;

        __android_log_print(ANDROID_LOG_INFO, LOG_TAG, "Instance created successfully");
    }

    return result;
}

// Example of intercepting a command buffer submission
extern "C" VK_LAYER_EXPORT VkResult VKAPI_CALL
vkQueueSubmit(VkQueue queue,
              uint32_t submitCount,
              const VkSubmitInfo* pSubmits,
              VkFence fence) {
    // Get device data and original function pointer
    auto device = (VkDevice)queue; // This is a simplification, in practice you'd want to track the device properly
    if (!device_dispatch_table.count(device)) {
        return VK_ERROR_INITIALIZATION_FAILED;
    }

    PFN_vkQueueSubmit fpQueueSubmit =
            (PFN_vkQueueSubmit)device_dispatch_table[device](device, "vkQueueSubmit");

    if (!fpQueueSubmit) {
        return VK_ERROR_INITIALIZATION_FAILED;
    }

    // Add your custom logic here
    __android_log_print(ANDROID_LOG_INFO, LOG_TAG,
                        "Intercepted queue submit with %d command buffers", submitCount);

    // Call the original function
    return fpQueueSubmit(queue, submitCount, pSubmits, fence);
}

// Layer instance link function
extern "C" VK_LAYER_EXPORT PFN_vkVoidFunction VKAPI_CALL
vkGetInstanceProcAddr(VkInstance instance, const char* pName) {
    // Handle our intercepted functions
    if (strcmp(pName, "vkCreateInstance") == 0)
        return (PFN_vkVoidFunction)vkCreateInstance;
    if (strcmp(pName, "vkEnumerateInstanceLayerProperties") == 0)
        return (PFN_vkVoidFunction)vkEnumerateInstanceLayerProperties;

    // Get the next layer's instance proc addr
    if (instance_dispatch_table.count(instance)) {
        return instance_dispatch_table[instance](instance, pName);
    }

    return nullptr;
}

// On Android this must also be defined, even if we have 0
// layers to expose.
extern "C" VK_LAYER_EXPORT VkResult VKAPI_CALL
vkEnumerateInstanceExtensionProperties(const char* pLayerName,
                                       uint32_t* pPropertyCount,
                                       VkExtensionProperties* pProperties) {
    if (!pLayerName || strcmp(pLayerName, LAYER_NAME))
        return VK_ERROR_LAYER_NOT_PRESENT;

    if (pProperties == nullptr)
        *pPropertyCount = 0;
    return VK_SUCCESS;
}


// Device proc addr function
extern "C" VK_LAYER_EXPORT PFN_vkVoidFunction VKAPI_CALL
vkGetDeviceProcAddr(VkDevice device, const char* pName) {
    // Handle our intercepted device functions
    if (strcmp(pName, "vkQueueSubmit") == 0)
        return (PFN_vkVoidFunction)vkQueueSubmit;

    // Get the next layer's device proc addr
    if (device_dispatch_table.count(device)) {
        return device_dispatch_table[device](device, pName);
    }

    return nullptr;
}