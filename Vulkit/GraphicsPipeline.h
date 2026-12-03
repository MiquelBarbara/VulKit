#pragma once
#include "VulkanCommon.h"
#include <cstdint>
#include <span>
#include <vector>

class DescriptorSets;
class Device;
class Shader;

struct GraphicsPipelineCreateInfo {
    const Shader& vertexShader;
    const Shader& fragmentShader;
    const char* vertexEntryPoint;
    const char* fragmentEntryPoint;
    std::span<const vk::VertexInputBindingDescription> vertexBindings;
    std::span<const vk::VertexInputAttributeDescription> vertexAttributes;
    std::span<const vk::DescriptorSetLayoutBinding> descriptorBindings;
    vk::Format colorFormat;
    vk::Format depthFormat;
    vk::SampleCountFlagBits samples;
};

class GraphicsPipeline {
public:
    vk::Pipeline getPipeline() const { return *pipeline; }
    vk::PipelineLayout getLayout() const { return *layout; }
    vk::DescriptorSetLayout getDescriptorSetLayout() const { return *descriptorSetLayout; }

private:
    friend class DescriptorSets;
    friend class Device;

    struct DescriptorBinding {
        std::uint32_t binding;
        vk::DescriptorType type;
        std::uint32_t count;
    };

    GraphicsPipeline(vk::raii::DescriptorSetLayout&& descriptorSetLayout,
        vk::raii::PipelineLayout&& layout, vk::raii::Pipeline&& pipeline,
        std::span<const vk::DescriptorSetLayoutBinding> bindings);

    std::vector<DescriptorBinding> descriptorBindings;
    vk::raii::DescriptorSetLayout descriptorSetLayout;
    vk::raii::PipelineLayout layout;
    vk::raii::Pipeline pipeline;
};
