#include "DescriptorSets.h"
#include "Buffer.h"
#include "GraphicsPipeline.h"
#include "Texture.h"
#include "VulkanDevice.h"
#include <algorithm>
#include <limits>
#include <map>
#include <stdexcept>

DescriptorSets Device::createDescriptorSets(const GraphicsPipeline& pipeline, std::uint32_t frameCount) const
{
    return DescriptorSets(*this, pipeline, frameCount);
}

DescriptorSets::DescriptorSets(const Device& device, const GraphicsPipeline& pipeline, std::uint32_t frameCount)
    : device(device), pipeline(pipeline)
{
    if (frameCount == 0)
    {
        throw std::invalid_argument("descriptor sets require at least one frame");
    }

    std::map<vk::DescriptorType, std::uint32_t> descriptorCounts;
    for (const auto& binding : pipeline.descriptorBindings)
    {
        auto& total = descriptorCounts[binding.type];
        const auto count = static_cast<std::uint64_t>(binding.count) * frameCount;
        if (count > std::numeric_limits<std::uint32_t>::max() - total)
        {
            throw std::length_error("descriptor pool size exceeds Vulkan's count range");
        }
        total += static_cast<std::uint32_t>(count);
    }

    std::vector<vk::DescriptorPoolSize> poolSizes;
    poolSizes.reserve(descriptorCounts.size());
    for (const auto& [type, count] : descriptorCounts)
    {
        poolSizes.push_back({.type = type, .descriptorCount = count});
    }
    const vk::DescriptorPoolCreateInfo poolInfo{
        .flags = vk::DescriptorPoolCreateFlagBits::eFreeDescriptorSet,
        .maxSets = frameCount,
        .poolSizeCount = static_cast<std::uint32_t>(poolSizes.size()),
        .pPoolSizes = poolSizes.data()
    };
    pool = vk::raii::DescriptorPool(device.Logic(), poolInfo);

    const std::vector<vk::DescriptorSetLayout> layouts(frameCount, pipeline.getDescriptorSetLayout());
    const vk::DescriptorSetAllocateInfo allocation{
        .descriptorPool = *pool,
        .descriptorSetCount = frameCount,
        .pSetLayouts = layouts.data()
    };
    sets = vk::raii::DescriptorSets(device.Logic(), allocation);
}

vk::DescriptorSet DescriptorSets::getSetForWrite(std::uint32_t frameIndex, std::uint32_t binding,
    std::uint32_t arrayElement, vk::DescriptorType type) const
{
    const auto& bindings = pipeline.descriptorBindings;
    const auto entry = std::ranges::find(bindings, binding, &GraphicsPipeline::DescriptorBinding::binding);
    if (entry == bindings.end() || entry->type != type || arrayElement >= entry->count)
    {
        throw std::invalid_argument("descriptor does not match the pipeline binding");
    }
    return *sets.at(frameIndex);
}

void DescriptorSets::setUniformBuffer(std::uint32_t frameIndex, std::uint32_t binding, const Buffer& buffer,
    vk::DeviceSize range, vk::DeviceSize offset, std::uint32_t arrayElement) const
{
    const vk::DescriptorBufferInfo bufferInfo{.buffer = buffer.getBuffer(), .offset = offset, .range = range};
    constexpr auto type = vk::DescriptorType::eUniformBuffer;
    const vk::WriteDescriptorSet write{
        .dstSet = getSetForWrite(frameIndex, binding, arrayElement, type),
        .dstBinding = binding,
        .dstArrayElement = arrayElement,
        .descriptorCount = 1,
        .descriptorType = type,
        .pBufferInfo = &bufferInfo
    };
    device.Logic().updateDescriptorSets(write, {});
}

void DescriptorSets::setTextureSampler(std::uint32_t frameIndex, std::uint32_t binding, const Texture& texture,
    std::uint32_t arrayElement) const
{
    const auto sampler = texture.GetSampler();
    if (!sampler)
    {
        throw std::invalid_argument("texture binding requires a sampler");
    }
    const vk::DescriptorImageInfo imageInfo{
        .sampler = sampler,
        .imageView = texture.GetImageView(),
        .imageLayout = vk::ImageLayout::eShaderReadOnlyOptimal
    };
    constexpr auto type = vk::DescriptorType::eCombinedImageSampler;
    const vk::WriteDescriptorSet write{
        .dstSet = getSetForWrite(frameIndex, binding, arrayElement, type),
        .dstBinding = binding,
        .dstArrayElement = arrayElement,
        .descriptorCount = 1,
        .descriptorType = type,
        .pImageInfo = &imageInfo
    };
    device.Logic().updateDescriptorSets(write, {});
}

void DescriptorSets::bind(const vk::raii::CommandBuffer& commandBuffer, std::uint32_t frameIndex) const
{
    commandBuffer.bindDescriptorSets(vk::PipelineBindPoint::eGraphics, pipeline.getLayout(), 0, *sets.at(frameIndex), {});
}
