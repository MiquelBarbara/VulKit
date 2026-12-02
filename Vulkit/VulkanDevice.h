#pragma once
#include "VulkanCommon.h"
#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <span>

class Buffer;
class Mesh;
struct Vertex;

class Device {
public:

    explicit Device(GLFWwindow* window);

    const vk::raii::PhysicalDevice& Physical() const { return physicalDevice; }
    const vk::raii::Device& Logic() const { return device; }

    const vk::raii::Queue& Queue() const { return queue; }
    uint32_t QueueFamilyIndex() const { return queueIndex; }
    vk::SurfaceKHR Surface() const { return *surface; }

    void submitOneTime(const std::function<void(vk::raii::CommandBuffer&)>& recordCommands) const;
    void copyBuffer(vk::Buffer source, vk::Buffer destination, vk::DeviceSize size) const;
    Mesh createMesh(std::span<const Vertex> vertices, std::span<const uint32_t> indices) const;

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
    void createSurface(GLFWwindow* window);
    std::optional<uint32_t> suitableQueueFamily(const vk::raii::PhysicalDevice& candidate) const;
    void pickPhysicalDevice();
    void createLogicalDevice();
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
