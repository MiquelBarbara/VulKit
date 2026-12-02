#pragma once
#include "VulkanCommon.h"
#include "VulkanDevice.h"

class Image
{
public:
	Image(const Device& gpu, uint32_t width, uint32_t height, uint32_t mipLevels,
		vk::SampleCountFlagBits numSamples, vk::Format format, vk::ImageTiling tiling,
		vk::ImageUsageFlags usage, vk::MemoryPropertyFlags properties)
	{
		vk::ImageCreateInfo imageInfo{.imageType = vk::ImageType::e2D,
									  .format = format,
									  .extent = {width, height, 1},
									  .mipLevels = mipLevels,
									  .arrayLayers = 1,
									  .samples = numSamples,
									  .tiling = tiling,
									  .usage = usage,
									  .sharingMode = vk::SharingMode::eExclusive };
		image = vk::raii::Image(gpu.Logic(), imageInfo);
		vk::MemoryRequirements memRequirements = image.getMemoryRequirements();
		vk::MemoryAllocateInfo allocInfo{.allocationSize = memRequirements.size,
										 .memoryTypeIndex = gpu.findMemoryType(memRequirements.memoryTypeBits, properties) };
		memory = vk::raii::DeviceMemory(gpu.Logic(), allocInfo);
		image.bindMemory(*memory, 0);
	}

	vk::Image getImage() const { return *image; }

private:
	vk::raii::DeviceMemory memory = nullptr;
	vk::raii::Image image = nullptr;
};
