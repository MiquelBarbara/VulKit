#include "GraphicsPipeline.h"
#include "Shader.h"
#include "VulkanDevice.h"
#include <array>
#include <utility>

GraphicsPipeline::GraphicsPipeline(vk::raii::DescriptorSetLayout&& descriptorSetLayout,
    vk::raii::PipelineLayout&& layout, vk::raii::Pipeline&& pipeline,
    std::span<const vk::DescriptorSetLayoutBinding> bindings)
    : descriptorSetLayout(std::move(descriptorSetLayout)),
      layout(std::move(layout)),
      pipeline(std::move(pipeline))
{
    descriptorBindings.reserve(bindings.size());
    for (const auto& binding : bindings)
    {
        descriptorBindings.push_back({binding.binding, binding.descriptorType, binding.descriptorCount});
    }
}

GraphicsPipeline Device::createGraphicsPipeline(const GraphicsPipelineCreateInfo& info) const
{
    const vk::DescriptorSetLayoutCreateInfo descriptorLayoutInfo{
        .bindingCount = static_cast<uint32_t>(info.descriptorBindings.size()),
        .pBindings = info.descriptorBindings.data()
    };
    vk::raii::DescriptorSetLayout descriptorSetLayout(device, descriptorLayoutInfo);

    const vk::PipelineLayoutCreateInfo layoutInfo{
        .setLayoutCount = 1,
        .pSetLayouts = &*descriptorSetLayout
    };
    vk::raii::PipelineLayout layout(device, layoutInfo);

    const std::array shaderStages{
        vk::PipelineShaderStageCreateInfo{
            .stage = vk::ShaderStageFlagBits::eVertex,
            .module = info.vertexShader.GetShaderModule(),
            .pName = info.vertexEntryPoint
        },
        vk::PipelineShaderStageCreateInfo{
            .stage = vk::ShaderStageFlagBits::eFragment,
            .module = info.fragmentShader.GetShaderModule(),
            .pName = info.fragmentEntryPoint
        }
    };

    const vk::PipelineVertexInputStateCreateInfo vertexInput{
        .vertexBindingDescriptionCount = static_cast<uint32_t>(info.vertexBindings.size()),
        .pVertexBindingDescriptions = info.vertexBindings.data(),
        .vertexAttributeDescriptionCount = static_cast<uint32_t>(info.vertexAttributes.size()),
        .pVertexAttributeDescriptions = info.vertexAttributes.data()
    };
    const vk::PipelineInputAssemblyStateCreateInfo inputAssembly{.topology = vk::PrimitiveTopology::eTriangleList};
    const vk::PipelineViewportStateCreateInfo viewport{.viewportCount = 1, .scissorCount = 1};
    const vk::PipelineRasterizationStateCreateInfo rasterizer{
        .polygonMode = vk::PolygonMode::eFill,
        .cullMode = vk::CullModeFlagBits::eBack,
        .frontFace = vk::FrontFace::eCounterClockwise,
        .lineWidth = 1.0f
    };
    const vk::PipelineMultisampleStateCreateInfo multisampling{
        .rasterizationSamples = info.samples,
        .sampleShadingEnable = vk::True,
        .minSampleShading = 0.2f
    };
    const vk::PipelineDepthStencilStateCreateInfo depthStencil{
        .depthTestEnable = vk::True,
        .depthWriteEnable = vk::True,
        .depthCompareOp = vk::CompareOp::eLess
    };
    const vk::PipelineColorBlendAttachmentState colorAttachment{
        .colorWriteMask = vk::ColorComponentFlagBits::eR | vk::ColorComponentFlagBits::eG
            | vk::ColorComponentFlagBits::eB | vk::ColorComponentFlagBits::eA
    };
    const vk::PipelineColorBlendStateCreateInfo colorBlend{
        .logicOp = vk::LogicOp::eCopy,
        .attachmentCount = 1,
        .pAttachments = &colorAttachment
    };
    constexpr std::array dynamicStates{vk::DynamicState::eViewport, vk::DynamicState::eScissor};
    const vk::PipelineDynamicStateCreateInfo dynamicState{
        .dynamicStateCount = static_cast<uint32_t>(dynamicStates.size()),
        .pDynamicStates = dynamicStates.data()
    };

    const vk::StructureChain<vk::GraphicsPipelineCreateInfo, vk::PipelineRenderingCreateInfo> pipelineInfo{
        vk::GraphicsPipelineCreateInfo{
            .stageCount = static_cast<uint32_t>(shaderStages.size()),
            .pStages = shaderStages.data(),
            .pVertexInputState = &vertexInput,
            .pInputAssemblyState = &inputAssembly,
            .pViewportState = &viewport,
            .pRasterizationState = &rasterizer,
            .pMultisampleState = &multisampling,
            .pDepthStencilState = &depthStencil,
            .pColorBlendState = &colorBlend,
            .pDynamicState = &dynamicState,
            .layout = *layout
        },
        vk::PipelineRenderingCreateInfo{
            .colorAttachmentCount = 1,
            .pColorAttachmentFormats = &info.colorFormat,
            .depthAttachmentFormat = info.depthFormat
        }
    };

    vk::raii::Pipeline pipeline(device, nullptr, pipelineInfo.get<vk::GraphicsPipelineCreateInfo>());
    return GraphicsPipeline(std::move(descriptorSetLayout), std::move(layout), std::move(pipeline), info.descriptorBindings);
}
