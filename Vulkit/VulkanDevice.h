#pragma once
#include "VulkanCommon.h"
#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <span>

class Buffer;
class DescriptorSets;
class GraphicsPipeline;
struct GraphicsPipelineCreateInfo;
class Mesh;
struct RenderTarget;
class Shader;
class Texture;
struct Vertex;
class Window;

class Device {
public:

    explicit Device(const Window& window);

    const vk::raii::PhysicalDevice& Physical() const { return physicalDevice; }
    const vk::raii::Device& Logic() const { return device; }

    const vk::raii::Queue& Queue() const { return queue; }
    uint32_t QueueFamilyIndex() const { return queueIndex; }
    vk::SurfaceKHR Surface() const { return *surface; }

    vk::SampleCountFlagBits getMaxUsableSampleCount() const;
    vk::Format findDepthFormat() const;

    void submitOneTime(const std::function<void(vk::raii::CommandBuffer&)>& recordCommands) const;
    void copyBuffer(vk::Buffer source, vk::Buffer destination, vk::DeviceSize size) const;
    Mesh createMesh(std::span<const Vertex> vertices, std::span<const uint32_t> indices) const;
    Shader createShader(std::span<const uint32_t> spirv) const;
    GraphicsPipeline createGraphicsPipeline(const GraphicsPipelineCreateInfo& info) const;
    DescriptorSets createDescriptorSets(const GraphicsPipeline& pipeline, std::uint32_t frameCount) const;
    Texture createTexture(std::span<const std::byte> rgbaPixels, uint32_t width, uint32_t height) const;
    Texture createColorTexture(vk::Extent2D extent, vk::Format format, vk::SampleCountFlagBits samples) const;
    Texture createDepthTexture(vk::Extent2D extent, vk::Format format, vk::SampleCountFlagBits samples) const;
    RenderTarget createRenderTarget(vk::Extent2D extent, vk::Format colorFormat, vk::Format depthFormat,
        vk::SampleCountFlagBits samples) const;
    vk::raii::ImageView createImageView(vk::Image image, vk::Format format, vk::ImageAspectFlags aspect, uint32_t mipLevels) const;

    uint32_t findMemoryType(uint32_t typeFilter, vk::MemoryPropertyFlags properties) const {
        vk::PhysicalDeviceMemoryProperties memProperties = physicalDevice.getMemoryProperties();
        for (uint32_t i = 0; i < memProperties.memoryTypeCount; i++)
        {
            if ((typeFilter & (1u << i)) && (memProperties.memoryTypes[i].propertyFlags & properties) == properties)
            {
                return i;
            }
        }

        throw std::runtime_error("failed to find suitable memory type!");
    }
private:

    std::vector<const char*> getRequiredInstanceExtensions();
    void createInstance();
    void setupDebugMessenger();
    void createSurface(const Window& window);
    std::optional<uint32_t> suitableQueueFamily(const vk::raii::PhysicalDevice& candidate) const;
    void pickPhysicalDevice();
    void createLogicalDevice();
    vk::Format findSupportedFormat(std::span<const vk::Format> candidates, vk::ImageTiling tiling,vk::FormatFeatureFlags features) const;
    Buffer createStagingBuffer(std::span<const std::byte> data) const;
    Buffer uploadMeshBuffer(std::span<const std::byte> data, vk::BufferUsageFlags usage) const;

private:
    vk::raii::Context  context;
    vk::raii::Instance instance = nullptr;
    vk::raii::DebugUtilsMessengerEXT debugMessenger = nullptr;
    vk::raii::SurfaceKHR surface = nullptr;
	vk::raii::PhysicalDevice physicalDevice = nullptr;
	vk::raii::Device device = nullptr;
    vk::raii::Queue queue = nullptr;
    vk::raii::CommandPool uploadCommandPool = nullptr;
    uint32_t queueIndex = ~0;
};
