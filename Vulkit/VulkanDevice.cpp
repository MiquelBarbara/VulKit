#include "VulkanDevice.h"
#include "Mesh.h"
#define GLM_FORCE_DEPTH_ZERO_TO_ONE
#include "Vertex.h"
#include <algorithm>
#include <cstring>
#include <iostream>
#include <limits>

namespace {
    #ifdef NDEBUG
    constexpr bool enableValidationLayers = false;
    #else
    constexpr bool enableValidationLayers = true;
    #endif

    const std::vector<char const*> validationLayers = {
        "VK_LAYER_KHRONOS_validation"
    };

    const std::vector<const char*> requiredDeviceExtension = { vk::KHRSwapchainExtensionName };

    static VKAPI_ATTR vk::Bool32 VKAPI_CALL debugCallback(vk::DebugUtilsMessageSeverityFlagBitsEXT       severity,
        vk::DebugUtilsMessageTypeFlagsEXT              type,
        const vk::DebugUtilsMessengerCallbackDataEXT* pCallbackData,
        void* pUserData)
    {
        if (severity == vk::DebugUtilsMessageSeverityFlagBitsEXT::eWarning || severity == vk::DebugUtilsMessageSeverityFlagBitsEXT::eError) {
            std::cerr << "validation layer: type " << to_string(type) << " msg: " << pCallbackData->pMessage << std::endl;
        }

        return vk::False;
    }
}


Device::Device(GLFWwindow* window)
{
    createInstance();
    setupDebugMessenger();
    createSurface(window);
    pickPhysicalDevice();
    createLogicalDevice();

    vk::CommandPoolCreateInfo poolInfo{ .flags = vk::CommandPoolCreateFlagBits::eTransient,
                                        .queueFamilyIndex = queueIndex };
    uploadCommandPool = vk::raii::CommandPool(device, poolInfo);
}

void Device::submitOneTime(const std::function<void(vk::raii::CommandBuffer&)>& recordCommands) const
{
    vk::CommandBufferAllocateInfo allocInfo{ .commandPool = *uploadCommandPool,
                                            .level = vk::CommandBufferLevel::ePrimary,
                                            .commandBufferCount = 1 };
    vk::raii::CommandBuffers commandBuffers(device, allocInfo);
    auto& commandBuffer = commandBuffers.front();

    vk::CommandBufferBeginInfo beginInfo{ .flags = vk::CommandBufferUsageFlagBits::eOneTimeSubmit };
    commandBuffer.begin(beginInfo);
    recordCommands(commandBuffer);
    commandBuffer.end();

    vk::SubmitInfo submitInfo{ .commandBufferCount = 1, .pCommandBuffers = &*commandBuffer };
    queue.submit(submitInfo, nullptr);
    queue.waitIdle();
}

void Device::copyBuffer(vk::Buffer source, vk::Buffer destination, vk::DeviceSize size) const
{
    submitOneTime([source, destination, size](vk::raii::CommandBuffer& commandBuffer) {
        commandBuffer.copyBuffer(source, destination, vk::BufferCopy{ .size = size });
    });
}

Mesh Device::createMesh(std::span<const Vertex> vertices, std::span<const uint32_t> indices) const
{
    if (vertices.empty() || indices.empty())
    {
        throw std::invalid_argument("mesh requires vertices and indices");
    }

    if (indices.size() > std::numeric_limits<uint32_t>::max())
    {
        throw std::length_error("mesh has too many indices");
    }

    if (std::ranges::any_of(indices, [vertexCount = vertices.size()](uint32_t index) {
            return index >= vertexCount;
        }))
    {
        throw std::invalid_argument("mesh index exceeds the vertex range");
    }

    auto vertexBuffer = uploadMeshBuffer(std::as_bytes(vertices), vk::BufferUsageFlagBits::eVertexBuffer);
    auto indexBuffer = uploadMeshBuffer(std::as_bytes(indices), vk::BufferUsageFlagBits::eIndexBuffer);
    return Mesh(std::move(vertexBuffer), std::move(indexBuffer), static_cast<uint32_t>(indices.size()), vk::IndexType::eUint32);
}

Buffer Device::uploadMeshBuffer(std::span<const std::byte> data, vk::BufferUsageFlags usage) const
{
    const vk::DeviceSize size = data.size_bytes();
    Buffer stagingBuffer(*this, size, vk::BufferUsageFlagBits::eTransferSrc,
        vk::MemoryPropertyFlagBits::eHostVisible | vk::MemoryPropertyFlagBits::eHostCoherent);
    void* mappedData = stagingBuffer.mapMemory(0, size);
    std::memcpy(mappedData, data.data(), data.size_bytes());
    stagingBuffer.unmapMemory();

    Buffer buffer(*this, size, usage | vk::BufferUsageFlagBits::eTransferDst,
        vk::MemoryPropertyFlagBits::eDeviceLocal);
    copyBuffer(stagingBuffer.getBuffer(), buffer.getBuffer(), size);
    return buffer;
}

std::vector<const char*> Device::getRequiredInstanceExtensions()
{
    uint32_t glfwExtensionCount = 0;
    auto glfwExtensions = glfwGetRequiredInstanceExtensions(&glfwExtensionCount);

    std::vector extensions(glfwExtensions, glfwExtensions + glfwExtensionCount);
    if (enableValidationLayers)
    {
        extensions.push_back(vk::EXTDebugUtilsExtensionName);
    }

    return extensions;
}

void Device::createInstance()
{
    constexpr vk::ApplicationInfo appInfo{ .pApplicationName = "Hello Triangle",
                    .applicationVersion = VK_MAKE_VERSION(1, 0, 0),
                    .pEngineName = "No Engine",
                    .engineVersion = VK_MAKE_VERSION(1, 0, 0),
                    .apiVersion = vk::ApiVersion14 };

    // Get the required layers
    std::vector<char const*> requiredLayers;
    if (enableValidationLayers)
    {
        requiredLayers.assign(validationLayers.begin(), validationLayers.end());
    }

    // Check if the required layers are supported by the Vulkan implementation.
    auto layerProperties = context.enumerateInstanceLayerProperties();
    auto unsupportedLayerIt = std::ranges::find_if(requiredLayers,
        [&layerProperties](auto const& requiredLayer) {
            return std::ranges::none_of(layerProperties,
                [requiredLayer](auto const& layerProperty) { return strcmp(layerProperty.layerName, requiredLayer) == 0; });
        });
    if (unsupportedLayerIt != requiredLayers.end())
    {
        throw std::runtime_error("Required layer not supported: " + std::string(*unsupportedLayerIt));
    }

    // Get the required extensions.
    auto requiredExtensions = getRequiredInstanceExtensions();

    // Check if the required extensions are supported by the Vulkan implementation.
    auto extensionProperties = context.enumerateInstanceExtensionProperties();
    auto unsupportedPropertyIt =
        std::ranges::find_if(requiredExtensions,
            [&extensionProperties](auto const& requiredExtension) {
                return std::ranges::none_of(extensionProperties,
                    [requiredExtension](auto const& extensionProperty) { return strcmp(extensionProperty.extensionName, requiredExtension) == 0; });
            });
    if (unsupportedPropertyIt != requiredExtensions.end())
    {
        throw std::runtime_error("Required extension not supported: " + std::string(*unsupportedPropertyIt));
    }

    vk::InstanceCreateInfo createInfo{
        .pApplicationInfo = &appInfo,
        .enabledLayerCount = static_cast<uint32_t>(requiredLayers.size()),
        .ppEnabledLayerNames = requiredLayers.data(),
        .enabledExtensionCount = static_cast<uint32_t>(requiredExtensions.size()),
        .ppEnabledExtensionNames = requiredExtensions.data() };
    instance = vk::raii::Instance(context, createInfo);
}

void Device::setupDebugMessenger()
{
    if (!enableValidationLayers) return;

    vk::DebugUtilsMessageSeverityFlagsEXT severityFlags(vk::DebugUtilsMessageSeverityFlagBitsEXT::eWarning | vk::DebugUtilsMessageSeverityFlagBitsEXT::eError);
    vk::DebugUtilsMessageTypeFlagsEXT messageTypeFlags(vk::DebugUtilsMessageTypeFlagBitsEXT::eGeneral | vk::DebugUtilsMessageTypeFlagBitsEXT::ePerformance | vk::DebugUtilsMessageTypeFlagBitsEXT::eValidation);
    vk::DebugUtilsMessengerCreateInfoEXT debugUtilsMessengerCreateInfoEXT{.messageSeverity = severityFlags,
                                                                          .messageType = messageTypeFlags,
                                                                          .pfnUserCallback = &debugCallback };
    debugMessenger = instance.createDebugUtilsMessengerEXT(debugUtilsMessengerCreateInfoEXT);
}

void Device::createSurface(GLFWwindow* window)
{
    VkSurfaceKHR _surface;
    if (glfwCreateWindowSurface(*instance, window, nullptr, &_surface) != 0) {
        throw std::runtime_error("failed to create window surface!");
    }
    surface = vk::raii::SurfaceKHR(instance, _surface);
}

std::optional<uint32_t> Device::suitableQueueFamily(const vk::raii::PhysicalDevice& candidate) const
{
    if (candidate.getProperties().apiVersion < vk::ApiVersion13)
        return std::nullopt;

    const auto extensions = candidate.enumerateDeviceExtensionProperties();
    if (std::ranges::none_of(extensions, [](const auto& ext) {
        return std::strcmp(ext.extensionName, vk::KHRSwapchainExtensionName) == 0;
    }))
        return std::nullopt;

    const auto features = candidate.getFeatures2<vk::PhysicalDeviceFeatures2, vk::PhysicalDeviceVulkan13Features>();
    const auto& core = features.get<vk::PhysicalDeviceFeatures2>().features;
    const auto& vulkan13 = features.get<vk::PhysicalDeviceVulkan13Features>();
    if (!core.sampleRateShading || !core.samplerAnisotropy || !vulkan13.synchronization2 || !vulkan13.dynamicRendering)
        return std::nullopt;

    if (candidate.getSurfaceFormatsKHR(*surface).empty() || candidate.getSurfacePresentModesKHR(*surface).empty())
        return std::nullopt;

    const auto families = candidate.getQueueFamilyProperties();
    for (uint32_t i = 0; i < families.size(); ++i) {
        if ((families[i].queueFlags & vk::QueueFlagBits::eGraphics) && candidate.getSurfaceSupportKHR(i, *surface))
            return i;
    }
    return std::nullopt;
}

void Device::pickPhysicalDevice()
{
    for (auto& candidate : instance.enumeratePhysicalDevices()) {
        if (auto family = suitableQueueFamily(candidate)) {
            physicalDevice = std::move(candidate);
            queueIndex = *family;
            return;
        }
    }
    throw std::runtime_error("No suitable GPU supports the required rendering features and presentation surface.");
}

void Device::createLogicalDevice()
{
    vk::StructureChain<vk::PhysicalDeviceFeatures2, vk::PhysicalDeviceVulkan13Features> featureChain = {
        {.features = {.sampleRateShading = true, .samplerAnisotropy = true}},
        {.synchronization2 = true, .dynamicRendering = true}
    };
    float                     queuePriority = 0.5f;
    vk::DeviceQueueCreateInfo deviceQueueCreateInfo{ .queueFamilyIndex = queueIndex, .queueCount = 1, .pQueuePriorities = &queuePriority };
    vk::DeviceCreateInfo      deviceCreateInfo{ .pNext = &featureChain.get<vk::PhysicalDeviceFeatures2>(),
                                               .queueCreateInfoCount = 1,
                                               .pQueueCreateInfos = &deviceQueueCreateInfo,
                                               .enabledExtensionCount = static_cast<uint32_t>(requiredDeviceExtension.size()),
                                               .ppEnabledExtensionNames = requiredDeviceExtension.data() };

    device = vk::raii::Device(physicalDevice, deviceCreateInfo);
    queue = vk::raii::Queue(device, queueIndex, 0);
}
