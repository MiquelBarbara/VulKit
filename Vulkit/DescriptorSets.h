#pragma once
#include "VulkanCommon.h"
#include <cstdint>
#include <vector>

class Buffer;
class Device;
class GraphicsPipeline;
class Texture;

class DescriptorSets {
public:
    // Update a set before its first draw or after the work using that set has finished.
    void setUniformBuffer(std::uint32_t frameIndex, std::uint32_t binding, const Buffer& buffer,
        vk::DeviceSize range, vk::DeviceSize offset = 0, std::uint32_t arrayElement = 0) const;
    void setTextureSampler(std::uint32_t frameIndex, std::uint32_t binding, const Texture& texture,
        std::uint32_t arrayElement = 0) const;
    void bind(const vk::raii::CommandBuffer& commandBuffer, std::uint32_t frameIndex) const;

private:
    friend class Device;

    DescriptorSets(const Device& device, const GraphicsPipeline& pipeline, std::uint32_t frameCount);
    vk::DescriptorSet getSetForWrite(std::uint32_t frameIndex, std::uint32_t binding,
        std::uint32_t arrayElement, vk::DescriptorType type) const;

    const Device& device;
    const GraphicsPipeline& pipeline;
    vk::raii::DescriptorPool pool = nullptr;
    std::vector<vk::raii::DescriptorSet> sets;
};
