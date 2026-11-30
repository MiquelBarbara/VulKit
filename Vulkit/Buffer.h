#pragma once
#include "VulkanCommon.h"
#include "VulkanDevice.h"

class Buffer {
public:

	Buffer(Device& device, vk::DeviceSize size, vk::BufferUsageFlags usage, vk::MemoryPropertyFlags properties): device(device)
	{
		vk::BufferCreateInfo   bufferInfo{ .size = size, .usage = usage, .sharingMode = vk::SharingMode::eExclusive };
		this->buffer = vk::raii::Buffer(device.Logic(), bufferInfo);
		vk::MemoryRequirements memRequirements = buffer.getMemoryRequirements();
		vk::MemoryAllocateInfo allocInfo{ .allocationSize = memRequirements.size, .memoryTypeIndex = device.findMemoryType(memRequirements.memoryTypeBits, properties) };
		memory = vk::raii::DeviceMemory(device.Logic(), allocInfo);
		buffer.bindMemory(*memory, 0);
	}

	void* mapMemory(vk::DeviceSize offset, vk::DeviceSize size) {
		return memory.mapMemory(offset, size);
	}

	void unmapMemory() {
		memory.unmapMemory();
	}

	vk::Buffer getBuffer() const {
		return *buffer;
	}

private:
	Device& device;

	vk::raii::DeviceMemory memory = nullptr;
	vk::raii::Buffer buffer = nullptr;
};