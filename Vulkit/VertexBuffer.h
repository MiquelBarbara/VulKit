#pragma once
#include "VulkanCommon.h"
#include "Vertex.h"



class VertexBuffer {
public:

	uint32_t findMemoryType(uint32_t typeFilter, vk::MemoryPropertyFlags properties) {
		vk::PhysicalDeviceMemoryProperties memProperties = physicalDevice.getMemoryProperties();
		for (uint32_t i = 0; i < memProperties.memoryTypeCount; i++)
		{
			if ((typeFilter & (1 << i)) && (memProperties.memoryTypes[i].propertyFlags & properties) == properties)
			{
				return i;
			}
		}

		throw std::runtime_error("failed to find suitable memory type!");
	}


	VertexBuffer(vk::raii::Device& device, vk::raii::PhysicalDevice& physicalDevice, const std::vector<Vertex>& vertices ): device(device), physicalDevice(physicalDevice)
	{
		vk::BufferCreateInfo bufferInfo{ .size = sizeof(vertices[0]) * vertices.size(),
										.usage = vk::BufferUsageFlagBits::eVertexBuffer,
										.sharingMode = vk::SharingMode::eExclusive };
		vertexBuffer = vk::raii::Buffer(device, bufferInfo);
		vk::MemoryRequirements memRequirements = vertexBuffer.getMemoryRequirements();
		vk::MemoryAllocateInfo memoryAllocateInfo{ .allocationSize = memRequirements.size,
												  .memoryTypeIndex = findMemoryType(memRequirements.memoryTypeBits, vk::MemoryPropertyFlagBits::eHostVisible | vk::MemoryPropertyFlagBits::eHostCoherent) };
		vertexBufferMemory = vk::raii::DeviceMemory(device, memoryAllocateInfo);
		vertexBuffer.bindMemory(*vertexBufferMemory, 0);
		void* data = vertexBufferMemory.mapMemory(0, bufferInfo.size);
		memcpy(data, vertices.data(), bufferInfo.size);
		vertexBufferMemory.unmapMemory();
	}

	vk::raii::Buffer& getBuffer() {
		return vertexBuffer;
	}
	
private:
    vk::raii::Device& device;
	vk::raii::PhysicalDevice& physicalDevice;

    vk::raii::Buffer vertexBuffer = nullptr;
    vk::raii::DeviceMemory vertexBufferMemory = nullptr;
};