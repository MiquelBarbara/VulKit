#include "Renderer.h"
#include "VulkanDevice.h"
#include "SwapChain.h"
#include "Window.h"
#include <memory>
#include <iostream>
#include <stdexcept>
#include <map>
#include <cstdint> // Necessary for uint32_t
#include <algorithm>
#include <optional>
#include <span>

#define STB_IMAGE_IMPLEMENTATION
#include <stb_image.h>

#define TINYOBJLOADER_IMPLEMENTATION
#include <tiny_obj_loader.h>

constexpr int WIDTH = 800;
constexpr int HEIGHT = 600;
const std::string  MODEL_PATH = "models/viking_room.obj";
const std::string  TEXTURE_PATH = "textures/viking_room.png";

#define GLM_FORCE_DEPTH_ZERO_TO_ONE
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include <chrono>

#include "Vertex.h"
#include "Buffer.h"
#include "Image.h"
#include "Mesh.h"
#include "Texture.h"

struct UniformBufferObject
{
    glm::mat4 model;
    glm::mat4 view;
    glm::mat4 proj;
};

#include <fstream>

static std::vector<char> readFile(const std::string& filename) {
    std::ifstream file(filename, std::ios::ate | std::ios::binary);

    if (!file.is_open()) {
        throw std::runtime_error("failed to open file!");
    }
    std::vector<char> buffer(file.tellg());
    file.seekg(0, std::ios::beg);
    file.read(buffer.data(), static_cast<std::streamsize>(buffer.size()));
    file.close();

    return buffer;
}



class HelloTriangleApplication {

public:
    void run() {
        initVulkan();
        mainLoop();
    }

private:

    vk::SampleCountFlagBits getMaxUsableSampleCount()
    {
        vk::PhysicalDeviceProperties physicalDeviceProperties = gpu.Physical().getProperties();

        vk::SampleCountFlags counts = physicalDeviceProperties.limits.framebufferColorSampleCounts & physicalDeviceProperties.limits.framebufferDepthSampleCounts;
        if (counts & vk::SampleCountFlagBits::e64) { return vk::SampleCountFlagBits::e64; }
        if (counts & vk::SampleCountFlagBits::e32) { return vk::SampleCountFlagBits::e32; }
        if (counts & vk::SampleCountFlagBits::e16) { return vk::SampleCountFlagBits::e16; }
        if (counts & vk::SampleCountFlagBits::e8) { return vk::SampleCountFlagBits::e8; }
        if (counts & vk::SampleCountFlagBits::e4) { return vk::SampleCountFlagBits::e4; }
        if (counts & vk::SampleCountFlagBits::e2) { return vk::SampleCountFlagBits::e2; }

        return vk::SampleCountFlagBits::e1;
    }

    void createSwapChainResources()
    {
        const auto framebufferSize = m_window.getFramebufferSize();
        swapChain.emplace(gpu, vk::Extent2D{framebufferSize.width, framebufferSize.height});
        m_window.consumeFramebufferResize();
    }

    [[nodiscard]] vk::raii::ShaderModule createShaderModule(const std::vector<char>& code) const
    {
        vk::ShaderModuleCreateInfo createInfo{ .codeSize = code.size() * sizeof(char), .pCode = reinterpret_cast<const uint32_t*>(code.data()) };
        vk::raii::ShaderModule shaderModule{ gpu.Logic(), createInfo };
		return shaderModule;
    }

    void createGraphicsPipeline() {
        vk::raii::ShaderModule shaderModule = createShaderModule(readFile("shaders/slang.spv"));
        vk::PipelineShaderStageCreateInfo vertShaderStageInfo{ .stage = vk::ShaderStageFlagBits::eVertex, .module = *shaderModule, .pName = "vertMain" };
        vk::PipelineShaderStageCreateInfo fragShaderStageInfo{ .stage = vk::ShaderStageFlagBits::eFragment, .module = *shaderModule, .pName = "fragMain" };
        vk::PipelineShaderStageCreateInfo shaderStages[] = { vertShaderStageInfo, fragShaderStageInfo };

        auto                                     bindingDescription = Vertex::getBindingDescription();
        auto                                     attributeDescriptions = Vertex::getAttributeDescriptions();
        vk::PipelineVertexInputStateCreateInfo   vertexInputInfo{.vertexBindingDescriptionCount = 1,
                                                                 .pVertexBindingDescriptions = &bindingDescription,
                                                                 .vertexAttributeDescriptionCount = static_cast<uint32_t>(attributeDescriptions.size()),
                                                                 .pVertexAttributeDescriptions = attributeDescriptions.data() };

        vk::PipelineDepthStencilStateCreateInfo depthStencil{.depthTestEnable = vk::True,
                                                             .depthWriteEnable = vk::True,
                                                             .depthCompareOp = vk::CompareOp::eLess,
                                                             .depthBoundsTestEnable = vk::False,
                                                             .stencilTestEnable = vk::False };

        std::vector<vk::DynamicState> dynamicStates = { vk::DynamicState::eViewport, vk::DynamicState::eScissor };

        vk::PipelineDynamicStateCreateInfo dynamicState{ .dynamicStateCount = static_cast<uint32_t>(dynamicStates.size()), .pDynamicStates = dynamicStates.data() };
        vk::PipelineInputAssemblyStateCreateInfo inputAssembly{ .topology = vk::PrimitiveTopology::eTriangleList };
        vk::PipelineViewportStateCreateInfo viewportState{ .viewportCount = 1, .scissorCount = 1 };

        vk::PipelineRasterizationStateCreateInfo rasterizer{.depthClampEnable = vk::False,
                                                            .rasterizerDiscardEnable = vk::False,
                                                            .polygonMode = vk::PolygonMode::eFill,
                                                            .cullMode = vk::CullModeFlagBits::eBack,
                                                            .frontFace = vk::FrontFace::eCounterClockwise,
                                                            .depthBiasEnable = vk::False,
                                                            .lineWidth = 1.0f };

        vk::PipelineMultisampleStateCreateInfo multisampling{
            .rasterizationSamples = msaaSamples,
            .sampleShadingEnable = vk::True,        // enable sample shading in the pipeline
            .minSampleShading = 0.2f             // min fraction for sample shading; closer to one is smoother
        };

        vk::PipelineColorBlendAttachmentState colorBlendAttachment{ .blendEnable = vk::False,
                                                                    .colorWriteMask = vk::ColorComponentFlagBits::eR | vk::ColorComponentFlagBits::eG | vk::ColorComponentFlagBits::eB | vk::ColorComponentFlagBits::eA };


        vk::PipelineColorBlendStateCreateInfo colorBlending{.logicOpEnable = vk::False, .logicOp = vk::LogicOp::eCopy, .attachmentCount = 1, .pAttachments = &colorBlendAttachment };

        vk::PipelineLayoutCreateInfo pipelineLayoutInfo{ .setLayoutCount = 1, .pSetLayouts = &*descriptorSetLayout, .pushConstantRangeCount = 0 };

        pipelineLayout = vk::raii::PipelineLayout(gpu.Logic(), pipelineLayoutInfo);

        const vk::Format colorFormat = swapChain->getSwapChainSurfaceFormat().format;

        vk::StructureChain<vk::GraphicsPipelineCreateInfo, vk::PipelineRenderingCreateInfo> pipelineCreateInfoChain = {
        {
                 .stageCount = 2,
                 .pStages = shaderStages,
                 .pVertexInputState = &vertexInputInfo,
                 .pInputAssemblyState = &inputAssembly,
                 .pViewportState = &viewportState,
                 .pRasterizationState = &rasterizer,
                 .pMultisampleState = &multisampling,
                 .pDepthStencilState = &depthStencil,
                 .pColorBlendState = &colorBlending,
                 .pDynamicState = &dynamicState,
                 .layout = pipelineLayout,
                 .renderPass = nullptr},
                {.colorAttachmentCount = 1, .pColorAttachmentFormats = &colorFormat, .depthAttachmentFormat = depthFormat} };

        graphicsPipeline = vk::raii::Pipeline(gpu.Logic(), nullptr, pipelineCreateInfoChain.get<vk::GraphicsPipelineCreateInfo>());

    }

    static void transition_image_layout(
        const vk::raii::CommandBuffer& commandBuffer,
        vk::Image image,
        vk::ImageLayout         old_layout,
        vk::ImageLayout         new_layout,
        vk::AccessFlags2        src_access_mask,
        vk::AccessFlags2        dst_access_mask,
        vk::PipelineStageFlags2 src_stage_mask,
        vk::PipelineStageFlags2 dst_stage_mask,
        vk::ImageAspectFlags    image_aspect_flags)
    {
        vk::ImageMemoryBarrier2 barrier = {
            .srcStageMask = src_stage_mask,
            .srcAccessMask = src_access_mask,
            .dstStageMask = dst_stage_mask,
            .dstAccessMask = dst_access_mask,
            .oldLayout = old_layout,
            .newLayout = new_layout,
            .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
            .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
            .image = image,
            .subresourceRange = {
                   .aspectMask = image_aspect_flags,
                   .baseMipLevel = 0,
                   .levelCount = 1,
                   .baseArrayLayer = 0,
                   .layerCount = 1} };
        vk::DependencyInfo dependency_info = {
            .dependencyFlags = {},
            .imageMemoryBarrierCount = 1,
            .pImageMemoryBarriers = &barrier };

        commandBuffer.pipelineBarrier2(dependency_info);
    }

    void recordScene(const Renderer::Frame& frame)
    {
        const auto& commandBuffer = frame.commandBuffer;
        const auto swapChainExtent = frame.extent;

        transition_image_layout(
            commandBuffer,
            depthTexture->GetImage(),
            vk::ImageLayout::eUndefined,
            vk::ImageLayout::eDepthAttachmentOptimal,
            vk::AccessFlagBits2::eDepthStencilAttachmentWrite,
            vk::AccessFlagBits2::eDepthStencilAttachmentWrite,
            vk::PipelineStageFlagBits2::eEarlyFragmentTests | vk::PipelineStageFlagBits2::eLateFragmentTests,
            vk::PipelineStageFlagBits2::eEarlyFragmentTests | vk::PipelineStageFlagBits2::eLateFragmentTests,
            vk::ImageAspectFlagBits::eDepth);

        // Transition the multisampled color image to vk::ImageLayout::eColorAttachmentOptimal
        transition_image_layout(
            commandBuffer,
            colorTexture->GetImage(),
            vk::ImageLayout::eUndefined,
            vk::ImageLayout::eColorAttachmentOptimal,
            vk::AccessFlagBits2::eColorAttachmentWrite,
            vk::AccessFlagBits2::eColorAttachmentWrite,
            vk::PipelineStageFlagBits2::eColorAttachmentOutput,
            vk::PipelineStageFlagBits2::eColorAttachmentOutput,
            vk::ImageAspectFlagBits::eColor);

        vk::ClearValue clearColor = vk::ClearColorValue(0.0f, 0.0f, 0.0f, 1.0f);
        vk::ClearValue clearDepth = vk::ClearDepthStencilValue(1.0f, 0);

        // Color attachment (multisampled) with resolve attachment
        vk::RenderingAttachmentInfo colorAttachment = {
            .imageView = colorTexture->GetImageView(),
            .imageLayout = vk::ImageLayout::eColorAttachmentOptimal,
            .resolveMode = vk::ResolveModeFlagBits::eAverage,
            .resolveImageView = frame.swapChainImageView,
            .resolveImageLayout = vk::ImageLayout::eColorAttachmentOptimal,
            .loadOp = vk::AttachmentLoadOp::eClear,
            .storeOp = vk::AttachmentStoreOp::eStore,
            .clearValue = clearColor };

        vk::RenderingAttachmentInfo depthAttachmentInfo = {
            .imageView = depthTexture->GetImageView(),
            .imageLayout = vk::ImageLayout::eDepthAttachmentOptimal,
            .loadOp = vk::AttachmentLoadOp::eClear,
            .storeOp = vk::AttachmentStoreOp::eDontCare,
            .clearValue = clearDepth };

        vk::RenderingInfo renderingInfo = {
            .renderArea = {.offset = {0, 0}, .extent = swapChainExtent},
            .layerCount = 1,
            .colorAttachmentCount = 1,
            .pColorAttachments = &colorAttachment,
            .pDepthAttachment = &depthAttachmentInfo };

        commandBuffer.beginRendering(renderingInfo);

        commandBuffer.bindPipeline(vk::PipelineBindPoint::eGraphics, *graphicsPipeline);
        commandBuffer.setViewport(0, vk::Viewport(0.0f, static_cast<float>(swapChainExtent.height), static_cast<float>(swapChainExtent.width), -static_cast<float>(swapChainExtent.height), 0.0f, 1.0f));
        commandBuffer.setScissor(0, vk::Rect2D(vk::Offset2D(0, 0), swapChainExtent));

        commandBuffer.bindVertexBuffers(0, mesh->getVertexBuffer(), { 0 });
        commandBuffer.bindIndexBuffer(mesh->getIndexBuffer(), 0, mesh->getIndexType());
        commandBuffer.bindDescriptorSets(vk::PipelineBindPoint::eGraphics, pipelineLayout, 0, *descriptorSets[frame.frameIndex], nullptr);

        commandBuffer.drawIndexed(mesh->getIndexCount(), 1, 0, 0, 0);

        commandBuffer.endRendering();
    }

    void createDescriptorSetLayout() {
        std::array<vk::DescriptorSetLayoutBinding, 2> bindings{
            {{.binding = 0, .descriptorType = vk::DescriptorType::eUniformBuffer, .descriptorCount = 1, .stageFlags = vk::ShaderStageFlagBits::eVertex},
             {.binding = 1, .descriptorType = vk::DescriptorType::eCombinedImageSampler, .descriptorCount = 1, .stageFlags = vk::ShaderStageFlagBits::eFragment}} };

        vk::DescriptorSetLayoutCreateInfo layoutInfo{ .bindingCount = static_cast<uint32_t>(bindings.size()), .pBindings = bindings.data() };
         descriptorSetLayout = vk::raii::DescriptorSetLayout(gpu.Logic(), layoutInfo);
    }

    void createUniformBuffers()
    {
        constexpr vk::DeviceSize bufferSize = sizeof(UniformBufferObject);
        for (size_t i = 0; i < Renderer::framesInFlight; i++)
        {
            auto& buffer = uniformBuffers.emplace_back(gpu, bufferSize, vk::BufferUsageFlagBits::eUniformBuffer,
                vk::MemoryPropertyFlagBits::eHostVisible | vk::MemoryPropertyFlagBits::eHostCoherent);
            uniformBuffersMapped.emplace_back(buffer.mapMemory(0, bufferSize));
        }
    }

    void createDescriptorPool()
    {
        std::array<vk::DescriptorPoolSize, 2> poolSize{ {{.type = vk::DescriptorType::eUniformBuffer, .descriptorCount = Renderer::framesInFlight},
                                                 {.type = vk::DescriptorType::eCombinedImageSampler, .descriptorCount = Renderer::framesInFlight}} };
        vk::DescriptorPoolCreateInfo          poolInfo{.flags = vk::DescriptorPoolCreateFlagBits::eFreeDescriptorSet,
                                                       .maxSets = Renderer::framesInFlight,
                                                       .poolSizeCount = static_cast<uint32_t>(poolSize.size()),
                                                       .pPoolSizes = poolSize.data() };
        descriptorPool = vk::raii::DescriptorPool(gpu.Logic(), poolInfo);
    }

    void createDescriptorSets()
    {
        std::vector<vk::DescriptorSetLayout> layouts(Renderer::framesInFlight, *descriptorSetLayout);
        vk::DescriptorSetAllocateInfo        allocInfo{ .descriptorPool = descriptorPool,
                                                       .descriptorSetCount = static_cast<uint32_t>(layouts.size()),
                                                       .pSetLayouts = layouts.data() };
        descriptorSets = vk::raii::DescriptorSets(gpu.Logic(), allocInfo);

        for (size_t i = 0; i < Renderer::framesInFlight; i++)
        {
            vk::DescriptorBufferInfo bufferInfo{ .buffer = uniformBuffers[i].getBuffer(), .offset = 0, .range = sizeof(UniformBufferObject) };
            vk::DescriptorImageInfo imageInfo{ .sampler = texture->GetSampler(),
                                              .imageView = texture->GetImageView(),
                                              .imageLayout = vk::ImageLayout::eShaderReadOnlyOptimal };
            std::array<vk::WriteDescriptorSet, 2> descriptorWrites{ {{.dstSet = descriptorSets[i],
                                                                     .dstBinding = 0,
                                                                     .dstArrayElement = 0,
                                                                     .descriptorCount = 1,
                                                                     .descriptorType = vk::DescriptorType::eUniformBuffer,
                                                                     .pBufferInfo = &bufferInfo},
                                                                    {.dstSet = descriptorSets[i],
                                                                     .dstBinding = 1,
                                                                     .dstArrayElement = 0,
                                                                     .descriptorCount = 1,
                                                                     .descriptorType = vk::DescriptorType::eCombinedImageSampler,
                                                                     .pImageInfo = &imageInfo}} };
            gpu.Logic().updateDescriptorSets(descriptorWrites, {});

        }
    }

    void loadTexture()
    {
        int texWidth = 0;
        int texHeight = 0;
        std::unique_ptr<stbi_uc, decltype(&stbi_image_free)> pixels(
            stbi_load(TEXTURE_PATH.c_str(), &texWidth, &texHeight, nullptr, STBI_rgb_alpha),
            &stbi_image_free);
        if (!pixels || texWidth <= 0 || texHeight <= 0)
        {
            throw std::runtime_error("failed to load texture image: " + TEXTURE_PATH);
        }

        const auto width = static_cast<uint32_t>(texWidth);
        const auto height = static_cast<uint32_t>(texHeight);
        const size_t byteCount = static_cast<size_t>(width) * height * STBI_rgb_alpha;
        texture.emplace(gpu.createTexture(std::as_bytes(std::span(pixels.get(), byteCount)), width, height));
    }

    vk::Format findSupportedFormat(const std::vector<vk::Format>& candidates, vk::ImageTiling tiling, vk::FormatFeatureFlags features)
    {
        for (const auto format : candidates) {
            vk::FormatProperties props = gpu.Physical().getFormatProperties(format);

            if (((tiling == vk::ImageTiling::eLinear) && ((props.linearTilingFeatures & features) == features)) ||
                ((tiling == vk::ImageTiling::eOptimal) && ((props.optimalTilingFeatures & features) == features)))
            {
                return format;
            }
        }
        throw std::runtime_error("failed to find supported format!");
    }

    vk::Format findDepthFormat()
    {
        return findSupportedFormat({ vk::Format::eD32Sfloat, vk::Format::eD32SfloatS8Uint, vk::Format::eD24UnormS8Uint }, vk::ImageTiling::eOptimal,vk::FormatFeatureFlagBits::eDepthStencilAttachment);
    }

    void createColorResources()
    {
        const vk::Extent2D swapChainExtent = swapChain->getSwapChainExtent();
        const vk::Format colorFormat = swapChain->getSwapChainSurfaceFormat().format;

        colorTexture.reset();
        colorTexture.emplace(gpu.createColorTexture(swapChainExtent, colorFormat, msaaSamples));
    }

    void createDepthResources()
    {
        depthTexture.reset();
        depthTexture.emplace(gpu.createDepthTexture(swapChain->getSwapChainExtent(), depthFormat, msaaSamples));
    }

	void loadModel() {
        tinyobj::attrib_t                attrib;
        std::vector<tinyobj::shape_t>    shapes;
        std::vector<tinyobj::material_t> materials;
        std::string                      warn, err;

        if (!tinyobj::LoadObj(&attrib, &shapes, &materials, &warn, &err, MODEL_PATH.c_str()))
        {
            throw std::runtime_error(warn + err);
        }
        std::unordered_map<Vertex, uint32_t> uniqueVertices{};
        std::vector<Vertex> vertices;
        std::vector<uint32_t> indices;

        for (const auto& shape : shapes)
        {
            for (const auto& index : shape.mesh.indices)
            {
                Vertex vertex{};

                vertex.pos = {
                    attrib.vertices[3 * index.vertex_index + 0],
                    attrib.vertices[3 * index.vertex_index + 1],
                    attrib.vertices[3 * index.vertex_index + 2]
                };

                vertex.texCoord = {
                    attrib.texcoords[2 * index.texcoord_index + 0],
                    1.0f - attrib.texcoords[2 * index.texcoord_index + 1]
                };

                vertex.color = { 1.0f, 1.0f, 1.0f };
                
                auto [it, inserted] = uniqueVertices.insert({ vertex, static_cast<uint32_t>(vertices.size()) });
                if (inserted)
                {
                    vertices.push_back(vertex);
                }

                indices.push_back(it->second);
            }
        }

        mesh.emplace(gpu.createMesh(vertices, indices));
	}

    void initVulkan() {
        msaaSamples = getMaxUsableSampleCount();
        createSwapChainResources();
        createDescriptorSetLayout();
        depthFormat = findDepthFormat();
        createGraphicsPipeline();
        createColorResources();
        createDepthResources();
        loadTexture();
        loadModel();
        createUniformBuffers();
        createDescriptorPool();
        createDescriptorSets();
    }

    void updateUniformBuffer(uint32_t frameIndex, vk::Extent2D swapChainExtent)
    {
        static auto startTime = std::chrono::high_resolution_clock::now();

        auto currentTime = std::chrono::high_resolution_clock::now();
        float time = std::chrono::duration<float, std::chrono::seconds::period>(currentTime - startTime).count();
        
        UniformBufferObject ubo{};
        ubo.model = rotate(glm::mat4(1.0f), glm::radians(45.0f), glm::vec3(0.0f, 0.0f, 1.0f));
        ubo.view = lookAt(glm::vec3(2.0f, 2.0f, 2.0f), glm::vec3(0.0f, 0.0f, 0.0f), glm::vec3(0.0f, 0.0f, 1.0f));
        ubo.proj = glm::perspective(glm::radians(45.0f), static_cast<float>(swapChainExtent.width) / static_cast<float>(swapChainExtent.height), 0.1f, 10.0f);

        memcpy(uniformBuffersMapped[frameIndex], &ubo, sizeof(ubo));
    }

    void drawFrame()
    {
        const auto result = renderer.drawFrame(*swapChain, [this](const Renderer::Frame& frame) {
            updateUniformBuffer(frame.frameIndex, frame.extent);
            recordScene(frame);
        });

        if (result == Renderer::FrameResult::RecreateSwapChain || m_window.consumeFramebufferResize())
        {
            recreateSwapChain();
        }
    }

    void recreateSwapChain()
    {
        if (!m_window.waitForFramebuffer()) {
            return;
        }

        gpu.Logic().waitIdle();
        createSwapChainResources();
        createColorResources();
        createDepthResources();
    }

    void mainLoop() {
        while (!m_window.shouldClose()) {
            Window::pollEvents();
            drawFrame();
        }
        gpu.Logic().waitIdle();
    }

    Window m_window{WIDTH, HEIGHT, "Vulkan"};
    Device gpu{m_window};
    vk::SampleCountFlagBits msaaSamples = vk::SampleCountFlagBits::e1;

    // Swap chain related members
    std::optional<SwapChain> swapChain;

    vk::raii::DescriptorSetLayout descriptorSetLayout = nullptr;
    vk::raii::PipelineLayout pipelineLayout = nullptr;
    vk::raii::Pipeline graphicsPipeline = nullptr;

    std::optional<Mesh> mesh;
    std::optional<Texture> texture;

    std::vector<Buffer> uniformBuffers;
    std::vector<void*> uniformBuffersMapped;

    vk::raii::DescriptorPool descriptorPool = nullptr;
    std::vector<vk::raii::DescriptorSet> descriptorSets;

    //Depth 
    vk::Format depthFormat = vk::Format::eUndefined;
    std::optional<Texture> depthTexture;

    //Multisampling
    std::optional<Texture> colorTexture;
    Renderer renderer{gpu};
};

int main()
{
    try
    {
        HelloTriangleApplication app;
        app.run();
    }
    catch (const std::exception& e)
    {
        std::cerr << e.what() << std::endl;
        return EXIT_FAILURE;
    }

    return EXIT_SUCCESS;
}
