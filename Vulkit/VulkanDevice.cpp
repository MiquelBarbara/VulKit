#include "VulkanDevice.h"
#include "Mesh.h"
#include "RenderTarget.h"
#include "Shader.h"
#include "Texture.h"
#include "Window.h"
#define GLM_FORCE_DEPTH_ZERO_TO_ONE
#include "Vertex.h"
#include <algorithm>
#include <array>
#include <bit>
#include <cstring>
#include <iostream>
#include <limits>

#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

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

    void generateMipmaps(const vk::raii::CommandBuffer& commandBuffer, vk::Image image,
        int32_t width, int32_t height, uint32_t mipLevels)
    {
        vk::ImageMemoryBarrier barrier{
            .srcQueueFamilyIndex = vk::QueueFamilyIgnored,
            .dstQueueFamilyIndex = vk::QueueFamilyIgnored,
            .image = image,
            .subresourceRange = {.aspectMask = vk::ImageAspectFlagBits::eColor, .levelCount = 1, .layerCount = 1}
        };

        for (uint32_t level = 1; level < mipLevels; ++level)
        {
            barrier.subresourceRange.baseMipLevel = level - 1;
            barrier.oldLayout = vk::ImageLayout::eTransferDstOptimal;
            barrier.newLayout = vk::ImageLayout::eTransferSrcOptimal;
            barrier.srcAccessMask = vk::AccessFlagBits::eTransferWrite;
            barrier.dstAccessMask = vk::AccessFlagBits::eTransferRead;
            commandBuffer.pipelineBarrier(vk::PipelineStageFlagBits::eTransfer, vk::PipelineStageFlagBits::eTransfer, {}, {}, {}, barrier);

            const int32_t nextWidth = std::max(width / 2, 1);
            const int32_t nextHeight = std::max(height / 2, 1);
            const vk::ImageBlit blit{
                .srcSubresource = {.aspectMask = vk::ImageAspectFlagBits::eColor, .mipLevel = level - 1, .layerCount = 1},
                .srcOffsets = std::array<vk::Offset3D, 2>({{}, {width, height, 1}}),
                .dstSubresource = {.aspectMask = vk::ImageAspectFlagBits::eColor, .mipLevel = level, .layerCount = 1},
                .dstOffsets = std::array<vk::Offset3D, 2>({{}, {nextWidth, nextHeight, 1}})
            };
            commandBuffer.blitImage(image, vk::ImageLayout::eTransferSrcOptimal, image, vk::ImageLayout::eTransferDstOptimal, blit, vk::Filter::eLinear);

            barrier.oldLayout = vk::ImageLayout::eTransferSrcOptimal;
            barrier.newLayout = vk::ImageLayout::eShaderReadOnlyOptimal;
            barrier.srcAccessMask = vk::AccessFlagBits::eTransferRead;
            barrier.dstAccessMask = vk::AccessFlagBits::eShaderRead;
            commandBuffer.pipelineBarrier(vk::PipelineStageFlagBits::eTransfer, vk::PipelineStageFlagBits::eFragmentShader, {}, {}, {}, barrier);

            width = nextWidth;
            height = nextHeight;
        }

        barrier.subresourceRange.baseMipLevel = mipLevels - 1;
        barrier.oldLayout = vk::ImageLayout::eTransferDstOptimal;
        barrier.newLayout = vk::ImageLayout::eShaderReadOnlyOptimal;
        barrier.srcAccessMask = vk::AccessFlagBits::eTransferWrite;
        barrier.dstAccessMask = vk::AccessFlagBits::eShaderRead;
        commandBuffer.pipelineBarrier(vk::PipelineStageFlagBits::eTransfer, vk::PipelineStageFlagBits::eFragmentShader, {}, {}, {}, barrier);
    }
}


Device::Device(const Window& window)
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

vk::SampleCountFlagBits Device::getMaxUsableSampleCount() const
{
    const auto limits = physicalDevice.getProperties().limits;
    const auto supported = limits.framebufferColorSampleCounts & limits.framebufferDepthSampleCounts;
    constexpr std::array sampleCounts{
        vk::SampleCountFlagBits::e64, vk::SampleCountFlagBits::e32, vk::SampleCountFlagBits::e16,
        vk::SampleCountFlagBits::e8, vk::SampleCountFlagBits::e4, vk::SampleCountFlagBits::e2
    };
    for (auto sampleCount : sampleCounts)
    {
        if (supported & sampleCount)
        {
            return sampleCount;
        }
    }
    return vk::SampleCountFlagBits::e1;
}

vk::Format Device::findDepthFormat() const
{
    constexpr std::array candidates{
        vk::Format::eD32Sfloat, vk::Format::eD32SfloatS8Uint, vk::Format::eD24UnormS8Uint
    };
    return findSupportedFormat(candidates, vk::ImageTiling::eOptimal,
        vk::FormatFeatureFlagBits::eDepthStencilAttachment);
}

vk::Format Device::findSupportedFormat(std::span<const vk::Format> candidates, vk::ImageTiling tiling,
    vk::FormatFeatureFlags features) const
{
    for (auto format : candidates)
    {
        const auto properties = physicalDevice.getFormatProperties(format);
        if ((tiling == vk::ImageTiling::eLinear && (properties.linearTilingFeatures & features) == features) ||
            (tiling == vk::ImageTiling::eOptimal && (properties.optimalTilingFeatures & features) == features))
        {
            return format;
        }
    }
    throw std::runtime_error("failed to find supported format!");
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

Buffer Device::createStagingBuffer(std::span<const std::byte> data) const
{
    const vk::DeviceSize size = data.size_bytes();
    Buffer stagingBuffer(*this, size, vk::BufferUsageFlagBits::eTransferSrc, vk::MemoryPropertyFlagBits::eHostVisible | vk::MemoryPropertyFlagBits::eHostCoherent);
    void* mappedData = stagingBuffer.mapMemory(0, size);
    std::memcpy(mappedData, data.data(), data.size_bytes());
    stagingBuffer.unmapMemory();
    return stagingBuffer;
}

Buffer Device::uploadMeshBuffer(std::span<const std::byte> data, vk::BufferUsageFlags usage) const
{
    Buffer stagingBuffer = createStagingBuffer(data);
    Buffer buffer(*this, data.size_bytes(), usage | vk::BufferUsageFlagBits::eTransferDst, vk::MemoryPropertyFlagBits::eDeviceLocal);
    copyBuffer(stagingBuffer.getBuffer(), buffer.getBuffer(), data.size_bytes());
    return buffer;
}

Shader Device::createShader(std::span<const uint32_t> spirv) const
{
    constexpr uint32_t spirvMagic = 0x07230203;
    constexpr size_t headerWordCount = 5;
    if (spirv.size() < headerWordCount || spirv.front() != spirvMagic)
    {
        throw std::invalid_argument("invalid SPIR-V header");
    }

    const vk::ShaderModuleCreateInfo createInfo{.codeSize = spirv.size_bytes(), .pCode = spirv.data()};
    return Shader(vk::raii::ShaderModule(device, createInfo));
}

Texture Device::createTexture(std::span<const std::byte> rgbaPixels, uint32_t width, uint32_t height) const
{
    const auto limits = physicalDevice.getProperties().limits;
    if (width == 0 || height == 0 || width > limits.maxImageDimension2D || height > limits.maxImageDimension2D)
    {
        throw std::invalid_argument("invalid texture dimensions");
    }

    constexpr size_t rgbaBytesPerPixel = 4;
    const uint64_t pixelCount = static_cast<uint64_t>(width) * height;
    if (pixelCount > std::numeric_limits<size_t>::max() / rgbaBytesPerPixel ||
        rgbaPixels.size() != pixelCount * rgbaBytesPerPixel)
    {
        throw std::invalid_argument("RGBA8 data size does not match texture dimensions");
    }

    constexpr auto format = vk::Format::eR8G8B8A8Srgb;
    const uint32_t mipLevels = std::bit_width(std::max(width, height));
    auto usage = vk::ImageUsageFlagBits::eTransferDst | vk::ImageUsageFlagBits::eSampled;
    if (mipLevels > 1)
    {
        const auto required = vk::FormatFeatureFlagBits::eBlitSrc | vk::FormatFeatureFlagBits::eBlitDst | vk::FormatFeatureFlagBits::eSampledImageFilterLinear;
        if ((physicalDevice.getFormatProperties(format).optimalTilingFeatures & required) != required)
        {
            throw std::runtime_error("texture image format does not support linear blitting!");
        }
        usage |= vk::ImageUsageFlagBits::eTransferSrc;
    }

    Buffer stagingBuffer = createStagingBuffer(rgbaPixels);
    Image image(*this, width, height, mipLevels, vk::SampleCountFlagBits::e1, format, vk::ImageTiling::eOptimal, usage, vk::MemoryPropertyFlagBits::eDeviceLocal);
    const vk::Image imageHandle = image.getImage();
    submitOneTime([&](vk::raii::CommandBuffer& commandBuffer) {
        const vk::ImageMemoryBarrier barrier{
            .dstAccessMask = vk::AccessFlagBits::eTransferWrite,
            .oldLayout = vk::ImageLayout::eUndefined,
            .newLayout = vk::ImageLayout::eTransferDstOptimal,
            .srcQueueFamilyIndex = vk::QueueFamilyIgnored,
            .dstQueueFamilyIndex = vk::QueueFamilyIgnored,
            .image = imageHandle,
            .subresourceRange = {.aspectMask = vk::ImageAspectFlagBits::eColor, .levelCount = mipLevels, .layerCount = 1}
        };
        commandBuffer.pipelineBarrier(vk::PipelineStageFlagBits::eTopOfPipe, vk::PipelineStageFlagBits::eTransfer, {}, {}, {}, barrier);

        const vk::BufferImageCopy region{
            .imageSubresource = {.aspectMask = vk::ImageAspectFlagBits::eColor, .layerCount = 1},
            .imageExtent = {width, height, 1}
        };
        commandBuffer.copyBufferToImage(stagingBuffer.getBuffer(), imageHandle, vk::ImageLayout::eTransferDstOptimal, region);
        generateMipmaps(commandBuffer, imageHandle, static_cast<int32_t>(width), static_cast<int32_t>(height), mipLevels);
    });

    auto imageView = createImageView(imageHandle, format, vk::ImageAspectFlagBits::eColor, mipLevels);
    const vk::SamplerCreateInfo samplerInfo{
        .magFilter = vk::Filter::eLinear,
        .minFilter = vk::Filter::eLinear,
        .mipmapMode = vk::SamplerMipmapMode::eLinear,
        .addressModeU = vk::SamplerAddressMode::eRepeat,
        .addressModeV = vk::SamplerAddressMode::eRepeat,
        .addressModeW = vk::SamplerAddressMode::eRepeat,
        .anisotropyEnable = vk::True,
        .maxAnisotropy = limits.maxSamplerAnisotropy,
        .compareOp = vk::CompareOp::eAlways,
        .maxLod = vk::LodClampNone
    };
    return Texture(std::move(image), std::move(imageView), vk::raii::Sampler(device, samplerInfo));
}

Texture Device::createColorTexture(vk::Extent2D extent, vk::Format format, vk::SampleCountFlagBits samples) const
{
    Image image(*this, extent.width, extent.height, 1, samples, format, vk::ImageTiling::eOptimal, vk::ImageUsageFlagBits::eTransientAttachment | vk::ImageUsageFlagBits::eColorAttachment, vk::MemoryPropertyFlagBits::eDeviceLocal);
    auto imageView = createImageView(image.getImage(), format, vk::ImageAspectFlagBits::eColor, 1);
    return Texture(std::move(image), std::move(imageView), vk::raii::Sampler(nullptr));
}

Texture Device::createDepthTexture(vk::Extent2D extent, vk::Format format, vk::SampleCountFlagBits samples) const
{
    Image image(*this, extent.width, extent.height, 1, samples, format, vk::ImageTiling::eOptimal, vk::ImageUsageFlagBits::eDepthStencilAttachment, vk::MemoryPropertyFlagBits::eDeviceLocal);
    auto imageView = createImageView(image.getImage(), format, vk::ImageAspectFlagBits::eDepth, 1);
    return Texture(std::move(image), std::move(imageView), vk::raii::Sampler(nullptr));
}

RenderTarget Device::createRenderTarget(vk::Extent2D extent, vk::Format colorFormat, vk::Format depthFormat,
    vk::SampleCountFlagBits samples) const
{
    RenderTarget target{.depth = createDepthTexture(extent, depthFormat, samples)};
    if (samples != vk::SampleCountFlagBits::e1)
    {
        target.multisampledColor.emplace(createColorTexture(extent, colorFormat, samples));
    }
    return target;
}

vk::raii::ImageView Device::createImageView(vk::Image image, vk::Format format,
    vk::ImageAspectFlags aspect, uint32_t mipLevels) const
{
    const vk::ImageViewCreateInfo viewInfo{
        .image = image,
        .viewType = vk::ImageViewType::e2D,
        .format = format,
        .subresourceRange = {.aspectMask = aspect, .levelCount = mipLevels, .layerCount = 1}
    };
    return vk::raii::ImageView(device, viewInfo);
}

std::vector<const char*> Device::getRequiredInstanceExtensions()
{
    uint32_t glfwExtensionCount = 0;
    auto glfwExtensions = glfwGetRequiredInstanceExtensions(&glfwExtensionCount);
    if (!glfwExtensions)
    {
        throw std::runtime_error("GLFW could not provide Vulkan surface extensions");
    }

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

    vk::InstanceCreateInfo createInfo{  .pApplicationInfo = &appInfo,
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

void Device::createSurface(const Window& window)
{
    VkSurfaceKHR surfaceHandle = VK_NULL_HANDLE;
    if (glfwCreateWindowSurface(*instance, window.handle, nullptr, &surfaceHandle) != VK_SUCCESS) {
        throw std::runtime_error("failed to create window surface!");
    }
    surface = vk::raii::SurfaceKHR(instance, surfaceHandle);
}

std::optional<uint32_t> Device::suitableQueueFamily(const vk::raii::PhysicalDevice& candidate) const
{
    if (candidate.getProperties().apiVersion < vk::ApiVersion13)
    {
        return std::nullopt;
    }

    const auto extensions = candidate.enumerateDeviceExtensionProperties();
    if (std::ranges::none_of(extensions, [](const auto& ext) {
        return std::strcmp(ext.extensionName, vk::KHRSwapchainExtensionName) == 0;
    }))
        return std::nullopt;

    const auto features = candidate.getFeatures2<vk::PhysicalDeviceFeatures2, vk::PhysicalDeviceVulkan13Features>();
    const auto& core = features.get<vk::PhysicalDeviceFeatures2>().features;
    const auto& vulkan13 = features.get<vk::PhysicalDeviceVulkan13Features>();
    if (!core.sampleRateShading || !core.samplerAnisotropy || !vulkan13.synchronization2 || !vulkan13.dynamicRendering)
    {
        return std::nullopt;
    }

    if (candidate.getSurfaceFormatsKHR(*surface).empty() || candidate.getSurfacePresentModesKHR(*surface).empty())
    {
        return std::nullopt;
    }

    const auto families = candidate.getQueueFamilyProperties();
    for (uint32_t i = 0; i < families.size(); ++i) {
        if ((families[i].queueFlags & vk::QueueFlagBits::eGraphics) && candidate.getSurfaceSupportKHR(i, *surface))
        {
            return i;
        }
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
